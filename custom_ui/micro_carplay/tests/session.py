# SPDX-License-Identifier: GPL-3.0-or-later
"""The iPhone's side of a whole CarPlay session, after pairing: clocks, commands, video, sound, microphone."""
import itertools
import os
import plistlib
import random
import re
import socket
import struct
import subprocess
import threading
import time

import numpy as np

import compare
from compare import ChaCha20Poly1305, record

HERE = os.path.dirname(os.path.abspath(__file__))
SCOPE = "%phone0"
TUNNEL = "E9459FD0-BCAD-4C45-820F-1E72447EF2F2"


def key(shared, number, way="Output"):
    return compare.hkdf(shared, f"DataStream-Salt{number}", f"DataStream-{way}-Encryption-Key")


def coded(codec, rate, channels, samples):
    """The packets of a sound."""
    data = subprocess.run([f"{HERE}/../build/sound", codec, str(rate), str(channels)], input=samples.astype("<i2").tobytes(),
                          stdout=subprocess.PIPE, check=True).stdout
    out = []
    while data:
        n = struct.unpack("<I", data[:4])[0]
        out.append(data[4:4 + n])
        data = data[4 + n:]
    return out


def tone(hz, rate, channels, seconds):
    t = np.arange(int(rate * seconds)) / rate
    return np.repeat((9000 * np.sin(2 * np.pi * hz * t))[:, None], channels, 1).round()


def pitch(samples, rate):
    spectrum = np.abs(np.fft.rfft(samples * np.hanning(len(samples))))
    return np.argmax(spectrum) * rate / len(samples)


def clicks(samples, hz, rate):
    """Places where a pure tone isn't smooth."""
    w = 2 * np.cos(2 * np.pi * hz / rate)
    rest = np.abs(samples[2:] - w * samples[1:-1] + samples[:-2])
    bad = np.flatnonzero(rest > 700)
    return 0 if not len(bad) else 1 + np.count_nonzero(np.diff(bad) > 200)


def at(address, port):
    """Python forgets the interface of a link-local address unless it is given as a number."""
    return address, port, 0, socket.if_nametoindex("phone0")


def udp():
    """A socket with the phone's address."""
    text = subprocess.run(["ip", "-6", "-o", "addr", "show", "dev", "phone0", "scope", "link"], check=True, stdout=subprocess.PIPE, text=True).stdout
    s = socket.socket(socket.AF_INET6, socket.SOCK_DGRAM)
    s.bind(at(re.search("inet6 ([^/]+)/", text)[1], 0))
    return s


class Clock:
    """The phone's own time, far from the box's, and both directions of asking for it."""

    def __init__(self, box, drift=0):
        self.ahead, self.box, self.stopped = 7e8 + random.random() * 1e6, box, False
        self.sock = udp()
        self.sock.settimeout(.05)
        self.port, self.box_port = self.sock.getsockname()[1], None
        self.asked = 0
        self.differences = []
        threading.Thread(target=self.run, daemon=True).start()

    def ntp(self):
        return int((time.monotonic() + self.ahead) * 2 ** 32)

    def run(self):
        ask_at = 0
        while not self.stopped:
            if self.box_port and time.monotonic() > ask_at:
                self.sent = self.ntp()
                self.sock.sendto(struct.pack(">BBH4x16xQ", 0x80, 210, 7, self.sent), at(self.box, self.box_port))
                ask_at = time.monotonic() + .5
            try:
                data, peer = self.sock.recvfrom(100)
            except socket.timeout:
                continue
            now = self.ntp()
            assert len(data) == 32 and data[0] == 0x80 and data[2:4] == b"\0\7"
            if data[1] == 210:
                self.asked += 1
                self.sock.sendto(struct.pack(">BBH4xQQQ", 0x80, 211, 7, struct.unpack(">Q", data[24:])[0], now, self.ntp()), peer)
            else:
                t1, t2, t3 = struct.unpack(">QQQ", data[8:])
                assert data[1] == 211 and t1 == self.sent and t2 <= t3
                self.differences.append(((t2 + t3) / 2 - (t1 + now) / 2) / 2 ** 32)

    def stop(self):
        self.stopped = True


class Events:
    """The connection on which the box sends its commands."""

    def __init__(self, box, port, shared):
        self.sock = socket.create_connection((box + SCOPE, port), 5)
        self.sock.settimeout(.05)
        self.read, self.write = (compare.hkdf(shared, "Events-Salt", f"Events-{x}-Encryption-Key") for x in ("Write", "Read"))
        self.received = self.sent = 0
        self.commands, self.answers, self.iap, self.stopped, self.closed = [], [], [], False, False
        self.lock = threading.Lock()
        threading.Thread(target=self.run, daemon=True).start()

    def send(self, data):
        with self.lock:
            self.sock.sendall(record(self.write, self.sent, data))
            self.sent += 1

    def run(self):
        sealed = plain = b""
        number = 0
        while not self.stopped:
            try:
                more = self.sock.recv(65536)
            except socket.timeout:
                continue
            except OSError:
                more = b""
            if not more:
                self.closed = True
                return
            sealed += more
            while len(sealed) >= 2 and len(sealed) >= 18 + struct.unpack("<H", sealed[:2])[0]:
                n = struct.unpack("<H", sealed[:2])[0]
                plain += ChaCha20Poly1305(self.read).decrypt(struct.pack("<4xQ", self.received), sealed[2:18 + n], sealed[:2])
                self.received += 1
                sealed = sealed[18 + n:]
            while b"\r\n\r\n" in plain:
                head, rest = plain.split(b"\r\n\r\n", 1)
                size = int(re.search(rb"Content-Length: (\d+)", head)[1])
                if len(rest) < size:
                    break
                body, plain = rest[:size], rest[size:]
                if head.startswith(b"RTSP/"):
                    self.answers.append(head)
                    continue
                number += 1
                assert head.startswith(b"POST /command RTSP/1.0\r\n") and b"CSeq: %d" % number in head, head
                command = plistlib.loads(body)
                try:
                    self.send(b"RTSP/1.0 200 OK\r\nContent-Length: 0\r\nCSeq: %d\r\n\r\n" % number)
                except OSError:  # the box has just closed it
                    self.closed = True
                    return
                if command["type"] == "iAPSendMessage":
                    self.iap.append(command["params"]["data"])
                else:
                    self.commands.append(command)

    def take(self, count, seconds=5):
        end = time.monotonic() + seconds
        while len(self.commands) < count and time.monotonic() < end:
            time.sleep(.01)
        out, self.commands = self.commands, []
        assert len(out) == count, out
        return out

    def stop(self):
        self.stopped = True
        self.sock.close()


class Tunnel:
    """iAP2 inside the session, for box.Link: like a socket."""

    def __init__(self, box, port, shared, seed, events):
        self.sock = socket.create_connection((box + SCOPE, port), 5)
        self.key, self.count, self.events = key(shared, seed), 0, events

    def sendall(self, data):
        for body, kind in ((b"not for us", b"cmnd"), (data, b"comm")):
            package = struct.pack(">I4s8x4sQ4x", 32 + len(body), b"asyn", kind, 0) + body
            sealed = record(self.key, self.count, package)
            self.count += 1
            self.sock.sendall(sealed[:9])
            self.sock.sendall(sealed[9:])

    def recv(self, _n):
        end = time.monotonic() + 8
        while not self.events.iap:
            assert time.monotonic() < end, "no iAP2 from the box"
            time.sleep(.002)
        return self.events.iap.pop(0)


class Sound:
    """One sound stream, sent at the speed of the sound."""

    def __init__(self, box, answer, shared, number, packets, samples, rate, resend_port=None):
        self.address = at(box, answer["dataPort"])
        self.key, self.packets, self.samples, self.rate = key(shared, number), packets, samples, rate
        self.sock = resend_port or udp()
        self.first, self.sample = random.randrange(65536), random.randrange(2 ** 32)
        self.nonce, self.kept, self.asked, self.stopped = 0, {}, 0, False
        self.sent_at = None
        self.place = 0
        if resend_port:
            resend_port.settimeout(.05)
            threading.Thread(target=self.resend, daemon=True).start()

    def packet(self, i):
        head = struct.pack(">BBHII", 0x80, 0x60, (self.first + i) % 65536, (self.sample + i * self.samples) % 2 ** 32, 0)
        nonce = struct.pack("<Q", self.nonce)
        self.nonce += 1
        return head + ChaCha20Poly1305(self.key).encrypt(bytes(4) + nonce, self.packets[i], head[4:]) + nonce

    def resend(self):
        while not self.stopped:
            try:
                data, peer = self.sock.recvfrom(100)
            except socket.timeout:
                continue
            except OSError:
                return
            assert data[:4] == b"\x80\xd5\0\1", data
            first, count = struct.unpack(">HH", data[4:])
            for i in range(count):
                self.asked += 1
                p = self.kept.get((first + i) % 65536)
                if p:
                    self.sock.sendto(b"\x80\xd6\0\1" + p, peer)

    def send(self, begin, end, lose=(), lose_for_good=(), swap=(), jitter=0):
        """Packets begin to end."""
        start = time.monotonic()
        order = list(range(begin, end))
        for i in swap:
            order[i - begin], order[i - begin + 1] = order[i - begin + 1], order[i - begin]
        for place, i in enumerate(order):
            due = start + place * self.samples / self.rate + random.random() * jitter
            time.sleep(max(0, due - time.monotonic()))
            p = self.packet(i)
            self.place = place
            if i in lose_for_good:
                continue
            self.kept[(self.first + i) % 65536] = p
            if i not in lose:
                self.sent_at = self.sent_at or time.monotonic()
                self.sock.sendto(p, self.address)

    def sounding(self, latency, now):
        """The sample that should be heard then."""
        return (self.sample + int(max(0, now - self.sent_at - latency) * self.rate)) % 2 ** 32


# --- Video ---

SPS, PPS = b"\x67\x42\0\x1e" + b"sps", b"\x68" + b"pps"
AVCC = b"\1\x42\0\x1e\xff\xe1" + struct.pack(">H", len(SPS)) + SPS + b"\1" + struct.pack(">H", len(PPS)) + PPS
START = b"\0\0\0\1"


class Video:
    def __init__(self, box, port, shared, number):
        self.sock = socket.create_connection((box + SCOPE, port), 5)
        self.key, self.count, self.expected = key(shared, number), 0, b""

    def settings(self):
        body = bytes(8) + struct.pack(">I", 8 + len(AVCC)) + b"avcC" + AVCC
        self.sock.sendall(struct.pack("<IB123x", len(body), 1) + body)
        self.expected += START + SPS + START + PPS

    def picture(self, parts, pieces=1, forged=False):
        head = struct.pack("<IB", sum(map(len, parts)) + 4 * len(parts) + 16, 0) + os.urandom(123)
        body = b"".join(struct.pack(">I", len(p)) + p for p in parts)
        sealed = ChaCha20Poly1305(self.key).encrypt(struct.pack("<4xQ", self.count), body, head)
        if forged:
            sealed = sealed[:-1] + bytes([sealed[-1] ^ 1])
        else:
            self.count += 1
            self.expected += b"".join(START + p for p in parts)
        data = head + sealed
        for i in range(pieces):
            self.sock.sendall(data[i * len(data) // pieces:(i + 1) * len(data) // pieces])
            time.sleep(.002 if pieces > 1 else 0)


def ask(control, method, path, body=None, status=200):
    got, answer = control.request(method, path, plistlib.dumps(body, fmt=plistlib.FMT_BINARY) if body is not None else b"")
    assert got == status, (method, path, got)
    return plistlib.loads(answer) if answer else None


# --- The tests. `t` is what box.py knows: box, control, shared, address, link_class ---

def begin(t):
    """The first SETUP. Returns the clock and the commands' connection."""
    c = t.control
    clock = Clock(t.address)
    answer = ask(c, "SETUP", "/s", {"name": "A phone", "deviceID": "44:55:66:77:88:99", "macAddress": "02:00:00:00:00:01", "model": "iPhone",
                                    "timingPort": clock.port, "keepAliveLowPower": True, "features": ["iAPChannel", "viewAreas"]})
    assert set(answer) == {"timingPort", "eventPort", "keepAlivePort", "enabledFeatures"}, answer
    assert answer["enabledFeatures"] == ["iAPChannel", "viewAreas"]
    clock.box_port = answer["timingPort"]
    return clock, Events(t.address, answer["eventPort"], t.shared), answer


def whole_session(t):
    c, box, wait = t.control, t.box, t.wait
    assert c.request("SETUP", "/s", b"no list")[0] == 400
    clock, events, _ = begin(t)
    wait(lambda: len(clock.differences) > 3 and clock.asked > 2, "the clocks")
    ui = t.ui()
    assert ui("STATUS").startswith("STATE Connecting") and not os.path.exists(t.dir + "/mark")

    assert ask(c, "POST", "/feedback") is None
    resend, mic = udp(), udp()
    mic.settimeout(5)
    big = 2 ** 63 + 12345
    streams = ask(c, "SETUP", "/s", {"streams": [
        {"type": 110, "streamConnectionID": 77},
        {"type": 102, "streamConnectionID": big, "audioFormat": 0x800000, "audioType": "media", "audioLatencyMs": 500,
         "controlPort": resend.getsockname()[1]},
        {"type": 999},
        {"type": 130, "clientTypeUUID": "00000000-0000-0000-0000-000000000000", "seed": 1},
        {"type": 130, "clientTypeUUID": TUNNEL, "seed": 4242}]})["streams"]
    assert [s["type"] for s in streams] == [110, 102, 130] and streams[2]["streamID"] == 1 and streams[1]["streamConnectionID"] % 2 ** 64 == big
    ask(c, "RECORD", "/s")
    assert [x["type"] for x in events.take(2)] == ["uiAppearanceUpdate", "setNightMode"]
    assert ui("STATUS").startswith("STATE Connected") and open(t.dir + "/mark").read() == "1\n"

    # iAP2 again, inside the session
    link = t.link_class(Tunnel(t.address, streams[2]["dataPort"], t.shared, 4242, events))
    t.identify(link)
    ask(c, "POST", "/command", {"type": "iAPSendMessage", "params": {"data": b""}})

    # video
    video = Video(t.address, streams[0]["dataPort"], t.shared, 77)
    video.settings()
    for i in range(40):
        video.picture([b"\x65" + os.urandom(random.choice((5, 3000, 90000))) for _ in range(random.randint(1, 3))], pieces=random.randint(1, 4))
        if i == 20:
            video.picture([b"\x65forged"], forged=True)
    shown = lambda: open(t.dir + "/video", "rb").read() if os.path.exists(t.dir + "/video") else b""
    wait(lambda: len(shown()) >= len(video.expected), "the video")
    assert shown() == video.expected

    # sound: music for seven seconds with lost, late and missing packets
    rate = 48000
    music = coded("aac", rate, 2, tone(440, rate, 2, 8.2))
    sound = Sound(t.address, streams[1], t.shared, big, music, 1024, rate, resend)
    count = 7 * rate // 1024
    lost = {30, 31, 32, 60, 90, 150}
    gone = {120, 121}
    player = threading.Thread(target=sound.send, args=(0, count + 47, lost, gone, (45, 70), .015))
    player.start()

    # speech and the microphone at the same time, in Opus
    answer = ask(c, "SETUP", "/s", {"streams": [
        {"type": 100, "streamConnectionID": 5, "audioFormat": 0x10000000, "audioType": "speechRecognition", "audioLatencyMs": 120,
         "dataPort": mic.getsockname()[1], "framesPerPacket": 320},
        {"type": 101, "streamConnectionID": 6, "audioFormat": 0x20, "audioType": "alert", "audioLatencyMs": 100}]})["streams"]
    said = Sound(t.address, answer[0], t.shared, 5, coded("opus", 48000, 1, tone(600, 48000, 1, 2)), 960, 48000)
    speaker = threading.Thread(target=said.send, args=(0, 95))
    speaker.start()
    beep = tone(1200, 16000, 2, 1).astype(">i2").tobytes()
    beeps = Sound(t.address, answer[1], t.shared, 6, [beep[i:i + 1280] for i in range(0, len(beep), 1280)], 320, 16000)
    beeper = threading.Thread(target=beeps.send, args=(0, 50))
    beeper.start()
    heard, mic_key = [], ChaCha20Poly1305(key(t.shared, 5, "Input"))
    for i in range(60):
        data, _ = mic.recvfrom(2000)
        head, nonce = data[:12], data[-8:]
        kind, number, stamp, zero = struct.unpack(">xBHII", head)
        assert head[0] == 0x80 and kind == 100 and number == i and stamp == 320 * i and zero == 0 and nonce == struct.pack("<Q", i)
        heard.append(mic_key.decrypt(bytes(4) + nonce, data[12:-8], head[4:]))
    back = np.frombuffer(subprocess.run([f"{HERE}/../build/sound", "opus-back", "16000", "1"], stdout=subprocess.PIPE, check=True,
                                        input=b"".join(struct.pack("<I", len(x)) + x for x in heard)).stdout, "<i2").astype(float)
    assert abs(pitch(back, 16000) - 1000) < 5 and np.abs(back).max() > 5000, "the microphone's tone"

    # the clock and what is heard now
    wrong, trips = [], []
    for _ in range(5):
        before = time.monotonic()
        got = {s["type"]: s for s in ask(c, "POST", "/feedback")["streams"]}
        after = time.monotonic()
        middle, trips = (before + after) / 2, trips + [after - before]
        assert set(got) == {100, 101, 102} and got[102]["streamConnectionID"] % 2 ** 64 == big and got[102]["sampleRate"] == rate
        wrong.append((struct.unpack("<i", struct.pack("<I", (got[102]["sampleTime"] - sound.sounding(.5, middle)) % 2 ** 32))[0] / rate,
                      got[102]["timestamp"] % 2 ** 64 / 2 ** 32 - (middle + clock.ahead)))
        time.sleep(.1)
    print("  sound position off by up to %.1f ms, the clock by %.2f ms, asking took up to %.1f ms" %
          (*(1000 * max(abs(w[i]) for w in wrong) for i in (0, 1)), 1000 * max(trips)))
    assert all(abs(a) < .01 + trip / 2 and abs(b) < .005 + trip / 2 for (a, b), trip in zip(wrong, trips)), (wrong, trips)

    # touches and buttons
    ui("TOUCH 300 200 DOWN", False)
    ui("TOUCH 310 210 MOVE", False)
    ui("TOUCH 310 210 UP", False)
    reports = events.take(3)
    assert [(r["uuid"], r["hidReport"][:6]) for r in reports] == [("2a2a2a2a", struct.pack("<BBHH", 0, d, x, y)) for d, x, y in
                                                                  ((1, 300, 200), (1, 310, 210), (0, 310, 210))], reports
    for line, device, report in (("KEY 87", "2a2a2a2c", b"\4"), ("KEY 88", "2a2a2a2c", b"\5"), ("KEY 5", "2a2a2a2d", b"\1"), ("KEY 6", "2a2a2a2d", b"\3"),
                                 ("KEY 3", "2a2a2a2b", b"\2\0\0\0"), ("KEY 23", "2a2a2a2b", b"\1\0\0\0"), ("ROTARY -2", "2a2a2a2b", b"\0\0\0\xfe")):
        ui(line, False)
        press, release = events.take(2)
        assert (press["type"], press["uuid"], press["hidReport"]) == ("hidSendReport", device, report) and release["hidReport"] == bytes(len(report)), line
    ui("KEY 231", False)
    assert [x["params"]["siriAction"] for x in events.take(2)] == [2, 3]
    ui("KEY 65538", False)
    assert events.take(1)[0] == {"type": "requestUI", "params": {"url": "maps:"}}
    ui("KEY 9999", False)
    assert ui("NIGHT 1") == "OK\n" and events.take(2)[1]["params"] == {"nightMode": True}
    ui("NIGHT 1")
    ui("AUDIOFOCUS 0")
    assert events.take(1)[0]["params"]["resources"][0]["transferType"] == 1
    ui("KEY 85", False)  # playing again gives the sound back
    assert events.take(1)[0]["params"]["resources"][0]["transferType"] == 2
    ui("AUDIOFOCUS 1")
    assert events.take(1)[0]["params"]["resources"] == [{"resourceID": 2, "transferType": 2}]
    assert ui("EQ 1 2 3 0") == "OK\n"

    # the phone's commands
    events.send(b"POST /something RTSP/1.0\r\nCSeq: 9\r\nContent-Length: 2\r\n\r\nhi")
    wait(lambda: events.answers and b"200" in events.answers[0] and b"CSeq: 9" in events.answers[0], "an answer to the phone")
    ask(c, "POST", "/command", {"type": "requestUI", "params": {"url": "oem:"}})
    assert ui("FOCUS") == "NATIVE\n"
    wait(lambda: open(t.dir + "/video.log").read().endswith("hide\n"), "the video to hide")
    ui("RESUME")
    assert ui("FOCUS") == "PROJECTED\n"
    wait(lambda: open(t.dir + "/video.log").read().endswith("show\n"), "the video to come back")
    ask(c, "POST", "/command", {"type": "disableBluetooth", "params": {"deviceID": "44:55:66:77:88:99"}})
    wait(lambda: box.disconnected == ["/org/bluez/hci0/dev_44_55_66_77_88_99"], "the end of Bluetooth")
    ask(c, "POST", "/command", {"type": "modesChanged", "params": {"resources": [], "appStates": []}})
    ask(c, "POST", "/command", {"type": "disableBluetooth", "params": {"deviceID": "../../x"}})
    ask(c, "POST", "/command")
    ask(c, "GET", "/unknown")

    for thread in (beeper, speaker):
        thread.join()
    time.sleep(.3)
    ask(c, "TEARDOWN", "/s", {"streams": [{"type": 100}, {"type": 101}]})
    assert sound.place < count, "this took too long, the music is over"
    wait(lambda: sound.place >= count, "the music")
    ask(c, "POST", "/command", {"type": "duckAudio", "params": {"durationMs": 100, "volume": -20.0}})
    wait(lambda: sound.place >= count + 25, "the music")
    ask(c, "POST", "/command", {"type": "unduckAudio", "params": {"durationMs": 100}})
    player.join()
    time.sleep(.8)

    # the decoder dies: it's started again, and the phone asked for a whole picture
    video.picture([b"\x65CRASH"])
    video.picture([b"\x65" + b"a" * 50])
    video.picture([b"\x65" + b"b" * 50])
    assert events.take(1)[0]["type"] == "forceKeyFrame"

    with open(f"/proc/{box.p.pid}/status") as f:
        status = f.read()
    print("  memory", re.search(r"VmRSS:\s+(\d+)", status)[1], "kB,", re.search(r"Threads:\s+(\d+)", status)[1], "threads")
    ask(c, "TEARDOWN", "/s")
    wait(lambda: events.closed, "the commands' connection to close")
    assert ui("STATUS").startswith("STATE Connecting") and not os.path.exists(t.dir + "/mark")
    clock.stop()
    sound.stopped = True

    # what was played
    played = np.frombuffer(open(t.dir + "/softvol2.raw", "rb").read(), "<i2").reshape(-1, 2)[:, 0].astype(float)
    log = open(t.dir + "/softvol2.log").read()
    part = played[rate:4 * rate]
    late = float(re.search(r"(\S+) start", log)[1]) - sound.sent_at - .5
    print(f"  music started {1000 * late:.1f} ms late")
    assert -.003 < late < .02
    print(f"  music: {len(played) / rate:.2f} s, pitch {pitch(part, rate):.1f} Hz, {sound.asked} packets asked for again, "
          f"device ran empty {log.count('empty')} times")
    assert abs(pitch(part, rate) - 440) < 1
    assert log.count("empty") <= 1 and log.count("open") == 1, log
    whole = (count + 47) * 1024
    assert abs(len(played) - whole) < 2500, (len(played), whole)
    # The two packets that never came leave one hole; each of the servo's single samples is too small to count.
    quiet = np.convolve(np.abs(played[2000:count * 1024 - 2000]) < 20, np.ones(400), "valid") >= 400
    holes = np.count_nonzero(np.diff(quiet.astype(int)) == 1)
    assert holes == 1, holes
    loud = lambda a, b: np.abs(played[int(a):int(b)]).max()
    ducked = loud((count - 4) * 1024, (count + 4) * 1024)  # it was still waiting when the phone asked for it
    assert loud(rate, 2 * rate) > 8000 and loud(len(played) - 9000, len(played) - 4000) > 8000, "loud again"
    level = np.abs(played[:len(played) // 1024 * 1024]).reshape(-1, 1024).max(1)
    assert 800 < ducked < 1000, (count, [(int(i), int(x)) for i, x in enumerate(level) if i > 50 and x < 8500], log)
    print(f"  ducked from {loud(rate, 2 * rate):.0f} to {ducked:.0f}")
    speech = np.frombuffer(open(t.dir + "/softvol1.raw", "rb").read(), "<i2").astype(float)
    assert abs(pitch(speech[4800:-4800], 48000) - 600) < 2 and abs(len(speech) - 95 * 960) < 400, len(speech)
    alert = np.frombuffer(open(t.dir + "/softvol4.raw", "rb").read(), "<i2").reshape(-1, 2)[:, 1].astype(float)
    changed = abs(len(alert) - 16000)  # each sample more or less changes the pitch a little
    assert changed < 200 and abs(pitch(alert, 16000) - 1200) < 2 + 1200 * changed / 16000, (changed, pitch(alert, 16000))


def broken_input(t):
    """Nothing a phone sends may stop the program."""
    c = t.control
    clock, events, answer = begin(t)
    values = [None, 0, -1, 2 ** 64 - 1, 1e300, float("nan"), "", "x" * 300, b"\0" * 70, [], [[]], {}, {"type": 1}, True]
    values = [v for v in values if v is not None]
    names = ["type", "streamConnectionID", "audioFormat", "audioType", "audioLatencyMs", "dataPort", "controlPort", "framesPerPacket", "seed", "clientTypeUUID"]
    random.seed(5)
    for _ in range(60):
        stream = {n: random.choice(values) for n in random.sample(names, 5)}
        stream["type"] = random.choice([100, 101, 102, 110, 130, random.choice(values)])
        c.request("SETUP", "/s", plistlib.dumps({"streams": [stream]}, fmt=plistlib.FMT_BINARY))
        kind = random.choice(["duckAudio", "iAPSendMessage", "disableBluetooth", "requestUI", "modesChanged", random.choice(values)])
        params = {n: random.choice(values) for n in ("durationMs", "volume", "data", "deviceID", "url")}
        ask(c, "POST", "/command", {"type": kind, "params": random.choice([params, random.choice(values)])})
        c.request("POST", "/feedback")
        c.request("TEARDOWN", "/s", plistlib.dumps({"streams": [{"type": random.choice(values)}, random.choice(values)]}, fmt=plistlib.FMT_BINARY))
        c.request("SETUP", "/s", os.urandom(30))
    streams = ask(c, "SETUP", "/s", {"streams": [{"type": 110}, {"type": 102, "audioFormat": 0x400000, "streamConnectionID": 1.0},
                                                 {"type": 130, "clientTypeUUID": TUNNEL.lower(), "seed": "s"}]})["streams"]
    noise = udp()
    good = Sound(t.address, streams[1], t.shared, 1, [os.urandom(random.randrange(1, 900)) for _ in range(60)], 1024, 44100)
    good.send(0, 60)  # really from the phone, but not AAC
    for port in (streams[1]["dataPort"], streams[1]["controlPort"], answer["timingPort"], answer["keepAlivePort"]):
        for size in (0, 1, 11, 12, 35, 36, 40, 500):
            noise.sendto(os.urandom(size), at(t.address, port))
    for port, data in ((streams[0]["dataPort"], b"\xff" * 200), (streams[0]["dataPort"], struct.pack("<IB123x", 3, 1) + b"abc"),
                       (streams[0]["dataPort"], struct.pack("<IB123x", 10, 0) + b"abcdefghij"), (streams[2]["dataPort"], b"\5\0" + b"x" * 30)):
        s = socket.create_connection((t.address + SCOPE, port), 5)
        s.sendall(data)
        time.sleep(.05)
        s.close()
    sealed = record(key(t.shared, "s"), 0, struct.pack(">I", 7) + bytes(40))
    s = socket.create_connection((t.address + SCOPE, streams[2]["dataPort"]), 5)
    s.sendall(sealed)
    s.close()
    ui = t.ui()
    for line in ("", "TOUCH", "TOUCH a b c", "KEY", "KEY -5", "TOUCH 99999999 -5 UP", "x" * 100, "ROTARY 100000", "STATUS now"):
        ui(line, None)
    assert t.ui()("STATUS").startswith("STATE"), "still there"
    events.sock.sendall(b"\3\0" + bytes(19))
    t.wait(lambda: events.closed, "forged commands")
    clock.stop()


def silence(t):
    """The phone is gone without a word: the session ends after ten seconds."""
    clock, events, _ = begin(t)
    ask(t.control, "RECORD", "/s")
    events.take(2)
    t.wait(lambda: clock.asked > 1, "the clocks")
    clock.stop()
    start = time.monotonic()
    t.control.sock.settimeout(15)
    assert t.control.sock.recv(10) == b""
    took = time.monotonic() - start
    assert 9 < took < 12.5, took
    t.wait(lambda: not os.path.exists(t.dir + "/mark"), "the mark to go")


# --- The same session with our program and with LIVI ---

def without_ports(v):
    if isinstance(v, dict):
        return {k: "port" if k.endswith("Port") else "time" if k in ("timestamp", "timestampRawNs", "sampleTime") else without_ports(x)
                for k, x in v.items()}
    return [without_ports(x) for x in v] if isinstance(v, list) else v


USER = {"touch 20 30 1": ["TOUCH 20 30 DOWN"], "touch 799 479 0": ["TOUCH 799 479 UP"], "knob 0 1 0 0": ["KEY 3"], "knob 0 0 1 0": ["KEY 4"],
        "knob 1 0 0 0": ["KEY 23"], "knob 0 0 0 3": ["ROTARY 3"], "knob 0 0 0 -1": ["KEY 280"], "media 4": ["KEY 87"], "media 5": ["KEY 88"],
        "media 3": ["KEY 85"], "media 2": ["KEY 127"], "phone 1": ["KEY 5"], "phone 3": ["KEY 6"], "siri": ["KEY 231"], "ui maps:": ["KEY 65538"],
        "night 1": ["NIGHT 1"], "night 0": ["NIGHT 0"]}


def story(t, user, seed):
    """Asks and does the same things each time. Returns all that came back, without what is different by nature."""
    rng, out = random.Random(seed), []

    def request(method, path, body=None):
        raw = body if isinstance(body, bytes) else plistlib.dumps(body, fmt=plistlib.FMT_BINARY) if body is not None else b""
        status, answer = t.control.request(method, path, raw)
        out.append((method, path, status, without_ports(plistlib.loads(answer)) if answer else None))
        return plistlib.loads(answer) if answer else {}
    clock = Clock(t.address)
    request("GET", "/unknown")
    request("SETUP", "/1", b"nothing")
    first = {"name": "Phone", "deviceID": "44:55:66:77:88:99", "macAddress": "02:00:00:00:00:01", "timingPort": clock.port,
             "features": ["iAPChannel"]}
    if rng.random() < .5:
        first["keepAliveLowPower"] = rng.choice([True, False, 1, 0, 1.0, "yes"])
    answer = request("SETUP", "/1", first)
    clock.box_port = answer["timingPort"]
    events = Events(t.address, answer["eventPort"], t.shared)
    time.sleep(.05)
    request("RECORD", "/1")
    out.append(events.take(2))
    sounds = 0
    for _ in range(12):
        kind = rng.choice([100, 101, 102, 110, 100, 102, 130, 120, 0])
        s = {"type": rng.choice([kind, kind, float(kind)]), "streamConnectionID": rng.choice([rng.randrange(2 ** 63), rng.randrange(100), 5.0, "id"])}
        if kind in (100, 101, 102):
            s["audioFormat"] = rng.choice([1 << rng.randrange(2, 31), 0x400000, 0x800000, 0x10000000, 0x20000000, 0x40000000, 0])
            for name, values in (("audioType", ["media", "telephony", "speechRecognition", "alert", "default", ""]), ("audioLatencyMs", [0, 80, 750, 120.7]),
                                 ("dataPort", [0, 6000]), ("controlPort", [0, 7000]), ("framesPerPacket", [0, 320, 480, 960, 1024])):
                if rng.random() < .7:
                    s[name] = rng.choice(values)
        if kind == 130:
            s.update(clientTypeUUID=rng.choice([TUNNEL, TUNNEL.lower(), "x"]), seed=rng.randrange(2 ** 40))
        if rng.random() < .1:
            s.pop("streamConnectionID")
        got = request("SETUP", "/1", {"streams": [s]})
        sounds = [x for x in got.get("streams", []) if x["type"] in (100, 101, 102)]
        if sounds and t.sends:  # LIVI's stand-in pretends that the sound has started
            number = s.get("streamConnectionID", "undefined")
            Sound(t.address, sounds[0], t.shared, int(number) if isinstance(number, float) else number, [b"\0" * 960], 480, 48000).send(0, 1)
        if sounds:
            time.sleep(.06)
            request("POST", "/feedback")
        request("TEARDOWN", "/1", {"streams": [{"type": kind}]})
        out.append(t.opened())
    request("POST", "/command", {"type": "modesChanged", "params": {"resources": [{"resourceID": 2, "entity": 1}]}})
    for line in rng.sample(sorted(USER), len(USER)):
        user(line)
        wanted = 1 if line.startswith(("touch", "ui")) else 2 if line != "night 0" else None
        out.append((line, events.take(wanted) if wanted else None))
        if not wanted:
            time.sleep(.1)
            events.commands.clear()  # we don't repeat what the phone knows
    for command in ({"type": "duckAudio", "params": {"durationMs": 5, "volume": -10.0}}, {"type": "unduckAudio"}, {"type": "suggestUI"}, {}, {"type": 5}):
        request("POST", "/command", command)
    request("POST", "/feedback")
    request("TEARDOWN", "/1")
    t.wait(lambda: t.livi or events.closed, "the end")
    clock.stop()
    events.stop()
    return out
