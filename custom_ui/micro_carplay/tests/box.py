#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Runs the whole program on a PC: unshare -Urn box.py PROGRAM

It gets a network of its own, a D-Bus of its own with a stand-in for BlueZ, and a pretended Apple chip.
A simulated iPhone then connects over "Bluetooth", is told where CarPlay listens, finds the announcement,
connects over IPv6, pairs, and runs a session with video, sound, microphone and touches (session.py). Needs root in a network namespace, which unshare gives without being root.
"""
import ctypes
import os
import plistlib
import random
import re
import shutil
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

import dbus
import dbus.mainloop.glib
import dbus.service
from gi.repository import GLib

sys.dont_write_bytecode = True
import compare
import session
from compare import MARKER, message, packet, record

UUIDS = {"00000000-deca-fade-deca-deafdecacaff", "ec884348-cd41-40a2-9727-575d50bf1fd3"}
CLIENT = "00000000-deca-fade-deca-deafdecacafe"
PROGRAM = os.path.abspath(sys.argv[1])
PASSPHRASE = "a secret of this box"


def sh(command):
    subprocess.run(command, shell=True, check=True)


# --- BlueZ, pretended ---

class Adapter(dbus.service.Object):
    def __init__(self, bus):
        self.profiles, self.refuse = {}, False
        super().__init__(bus, "/org/bluez/hci0")

    @dbus.service.method("org.freedesktop.DBus.Properties", "ss", "v")
    def Get(self, _interface, name):
        if name == "Address":
            return "11:22:33:AA:BB:CC"
        assert name == "UUIDs"
        return dbus.Array([u.upper() for u, p in self.profiles.items() if p["options"]["Role"] == "server"], "s")


class Manager(dbus.service.Object):
    def __init__(self, bus, adapter):
        self.adapter = adapter
        super().__init__(bus, "/org/bluez")

    @dbus.service.method("org.bluez.ProfileManager1", "osa{sv}", "", sender_keyword="sender")
    def RegisterProfile(self, path, uuid, options, sender=None):
        if self.adapter.refuse:
            raise dbus.DBusException("UUID already registered", name="org.bluez.Error.NotPermitted")
        self.adapter.profiles[str(uuid)] = {"path": path, "options": options, "sender": sender}


class Device(dbus.service.Object):
    def __init__(self, bus, box):
        self.box = box
        super().__init__(bus, "/org/bluez/hci0/dev_44_55_66_77_88_99")

    @dbus.service.method("org.bluez.Device1", "", "")
    def Disconnect(self):
        self.box.disconnected.append(self._object_path)


class Box:
    """One run of the program, with everything it needs."""

    def __init__(self):
        self.dir = tempfile.mkdtemp(prefix="carplay-test-")
        with open(f"{self.dir}/hostapd.conf", "w") as f:
            f.write(f"# ssid=wrong\nssid=Limcet Auto\nhw_mode=a\nchannel=36\nssid2=no\n\nwpa_passphrase={PASSPHRASE}\n")
        with open(f"{self.dir}/bus.conf", "w") as f:
            f.write(f'<busconfig><type>system</type><listen>unix:path={self.dir}/bus</listen><policy context="default">'
                    '<allow send_destination="*" eavesdrop="true"/><allow own="*"/><allow user="*"/>'
                    '<allow receive_sender="*" eavesdrop="true"/></policy></busconfig>')
        self.daemon = subprocess.Popen(["dbus-daemon", f"--config-file={self.dir}/bus.conf", "--nofork"],
                                       stdout=subprocess.DEVNULL, preexec_fn=lambda: ctypes.CDLL(None).prctl(1, signal.SIGKILL))
        wait(lambda: os.path.exists(f"{self.dir}/bus"), "dbus-daemon")
        dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
        dbus.mainloop.glib.threads_init()
        self.bus = dbus.bus.BusConnection(f"unix:path={self.dir}/bus")
        self.adapter = Adapter(self.bus)
        self.manager = Manager(self.bus, self.adapter)
        self.disconnected, self.device = [], Device(self.bus, self)
        self.name = dbus.service.BusName("org.bluez", self.bus)
        self.bus.add_signal_receiver(self.gone, "NameOwnerChanged", "org.freedesktop.DBus")
        self.loop = GLib.MainLoop()
        threading.Thread(target=self.loop.run, daemon=True).start()

    def gone(self, name, _old, new):
        if not new:  # like BlueZ, forget the services of a program that has left
            self.adapter.profiles = {u: p for u, p in self.adapter.profiles.items() if p["sender"] != name}

    def start(self, *options, **env):
        self.log = open(f"{self.dir}/log", "w+")
        self.p = subprocess.Popen([PROGRAM, "--interface", "box0", "--wifi", f"{self.dir}/hostapd.conf", "--data",
                                   f"{self.dir}/data", "--socket", f"{self.dir}/ui",
                                   "--mark", f"{self.dir}/mark", *options], stdout=self.log, stderr=self.log,
                                  env={**os.environ, "DBUS_SYSTEM_BUS_ADDRESS": f"unix:path={self.dir}/bus", "FAKE_SOUND": self.dir,
                                       "FAKE_VIDEO": f"{self.dir}/video", "ASAN_OPTIONS": "detect_leaks=1", **env})

    def output(self):
        with open(f"{self.dir}/log") as f:
            return f.read()

    def said(self, text):
        wait(lambda: text in self.output() or self.p.poll() is not None, text)
        assert text in self.output(), f"expected: {text}\n{self.output()}"

    def stop(self, sig=signal.SIGTERM):
        self.p.send_signal(sig)
        return self.p.wait(10)

    def phone(self):
        """A phone connects over Bluetooth: BlueZ hands over the socket."""
        ours, theirs = socket.socketpair()
        ours.settimeout(8)
        profile = self.adapter.profiles["00000000-deca-fade-deca-deafdecacaff"]
        self.bus.call_blocking(profile["sender"], profile["path"], "org.bluez.Profile1", "NewConnection", "oha{sv}",
                               ("/org/bluez/hci0/dev_44_55_66_77_88_99", dbus.types.UnixFd(theirs), {"Version": dbus.UInt16(1)}))
        theirs.close()
        return ours


def wait(ready, what, seconds=12):
    end = time.monotonic() + seconds
    while not ready():
        assert time.monotonic() < end, f"waited too long for: {what}"
        time.sleep(.02)


# --- The iPhone ---

class Link:
    """iAP2 as the phone does it, for one message at a time."""

    def __init__(self, sock):
        self.sock, self.buf, self.messages, self.files = sock, b"", b"", []
        assert self.take(6) == MARKER
        sock.sendall(MARKER)
        control, self.theirs, _, _, data = self.packet()
        assert control == 0x80 and data[0] == 1 and data[10:] == bytes.fromhex("0a00020b02010c0102")
        self.sent = random.randrange(256)
        sock.sendall(packet(0xc0, self.sent, self.theirs, 0, struct.pack(">BBHHHBB", 1, 4, 500, 1500, 20, 5, 1) + data[10:]))
        assert self.packet()[0] == 0x40

    def take(self, n):
        while len(self.buf) < n:
            more = self.sock.recv(4096)
            if not more:
                raise EOFError
            self.buf += more
        out, self.buf = self.buf[:n], self.buf[n:]
        return out

    def packet(self):
        head = self.take(9)
        assert head[:2] == b"\xff\x5a" and not sum(head) & 0xff
        size = struct.unpack(">H", head[2:4])[0]
        body = self.take(size - 9)
        assert not sum(body) & 0xff and size <= 500 or not body
        return head[4], head[5], head[6], head[7], body[:-1]

    def send(self, data, session=10):
        self.sent = (self.sent + 1) % 256
        self.sock.sendall(packet(0x40, self.sent, self.theirs, session, data))

    def pump(self):
        control, number, _, session, data = self.packet()
        if not data:
            return
        assert number == (self.theirs + 1) % 256, "in order"
        self.theirs = number
        self.sock.sendall(packet(0x40, self.sent, number))
        if session == 10:
            self.messages += data
        else:
            self.files.append(data)

    def expect(self, *ids):
        """The next messages, which must be these. Returns the parameters of the last one."""
        for wanted in ids:
            while len(self.messages) < 6 or len(self.messages) < struct.unpack(">H", self.messages[2:4])[0]:
                self.pump()
            size, number = struct.unpack(">HH", self.messages[2:6])
            assert self.messages[:2] == b"@@" and number == wanted, f"got {number:04x} instead of {wanted:04x}"
            body, self.messages = self.messages[6:size], self.messages[size:]
        return parameters(body)


def parameters(body):
    out = {}
    while body:
        size, number = struct.unpack(">HH", body[:4])
        out[number], body = body[4:size], body[size:]
    return out


def signed(certificate, challenge, signature):
    """Whether the owner of the certificate signed the SHA-1 digest."""
    from cryptography.hazmat.primitives import hashes
    from cryptography.hazmat.primitives.asymmetric import padding, utils
    from cryptography.hazmat.primitives.serialization import pkcs7
    key = pkcs7.load_der_pkcs7_certificates(certificate)[0].public_key()
    key.verify(signature, challenge, padding.PKCS1v15(), utils.Prehashed(hashes.SHA1()))


def bring_up(box):
    """The whole Bluetooth part. Returns the phone's side of the link and what it was told."""
    link = Link(box.phone())
    return link, identify(link)


def identify(link):
    link.send(message(0x1d00))
    identity = link.expect(0x1d01)
    assert identity[0] == b"Limcet Auto\0" and parameters(identity[17])[3] == bytes.fromhex("112233aabbcc")
    link.send(message(0x1d03, (20, b"")))  # we don't like the vehicle part
    assert 20 not in link.expect(0x1d01)
    link.send(message(0x1d02))
    link.send(message(0xaa00))
    certificate = link.expect(0xaa01)[0]
    challenge = random.randbytes(20)
    link.send(message(0xaa02, (0, challenge)))
    signed(certificate, challenge, link.expect(0xaa03)[0])
    link.send(message(0xaa05))
    link.expect(0x5000, 0x5200, 0xae00, 0x4157, 0x4154)
    link.send(message(0x5702))
    wifi = link.expect(0x5703)
    assert wifi[1] == b"Limcet Auto\0" and wifi[2] == PASSPHRASE.encode() + b"\0" and wifi[4] == b"\x24"
    link.send(b"\x07\x04" + bytes(8), 12)  # a picture
    link.send(b"\x07\x80abc", 12)
    link.send(b"\x07\x40def", 12)
    while len(link.files) < 2:
        link.pump()
    assert link.files == [b"\x07\x01", b"\x07\x05"]
    link.send(message(0x4300, (1, struct.pack(">HHB", 5, 0, 1))))
    return link.expect(0x4301)


class Control:
    """The connection over Wi-Fi, which is encrypted once the phone is verified."""

    def __init__(self, address, port):
        self.sock = socket.create_connection((f"{address}%phone0", port), 5)
        self.keys, self.count, self.buf = None, 0, b""

    def fill(self):
        more = self.sock.recv(65536)
        if not more:
            raise EOFError
        self.buf += more

    def request(self, method, path, body=b"", pieces=1):
        ask = b"%s %s RTSP/1.0\r\nCSeq: 7\r\nContent-Length: %d\r\n\r\n" % (method.encode(), path.encode(), len(body)) + body
        if self.keys:
            ask = record(self.keys[0], self.count, ask)
        for i in range(pieces):
            self.sock.sendall(ask[i * len(ask) // pieces:(i + 1) * len(ask) // pieces])
            time.sleep(.01 if pieces > 1 else 0)
        plain = b""
        while True:
            head, found, rest = plain.partition(b"\r\n\r\n") if self.keys else self.buf.partition(b"\r\n\r\n")
            size = int(re.search(rb"Content-Length: (\d+)", head)[1]) if found else 0
            if found and len(rest) >= size:
                break
            if not self.keys:
                self.fill()
                continue
            while len(self.buf) < 2 or len(self.buf) < 18 + struct.unpack("<H", self.buf[:2])[0]:
                self.fill()
            n = struct.unpack("<H", self.buf[:2])[0]
            plain += compare.ChaCha20Poly1305(self.keys[1]).decrypt(struct.pack("<4xQ", self.received), self.buf[2:18 + n], self.buf[:2])
            self.received += 1
            self.buf = self.buf[18 + n:]
        self.buf = self.buf if self.keys else rest[size:]
        self.count += bool(self.keys)
        assert b"CSeq: 7" in head
        return int(head.split()[1]), rest[:size]

    def encrypt(self, shared):
        self.keys = [compare.hkdf(shared, "Control-Salt", f"Control-{way}-Encryption-Key") for way in ("Write", "Read")]
        self.count = self.received = 0


class Iphone(compare.Phone):
    """The pairing phone of compare.py, over a real connection."""

    def __init__(self):
        super().__init__(None)
        self.box_id = None

    def post(self, what, *items):
        status, body = self.control.request("POST", "/" + what.replace("_", "-"), compare.tlv(*items), pieces=3)
        assert status == 200
        return compare.untlv(body)


# --- Finding CarPlay on the network, like a phone does ---

def name(*labels):
    return b"".join(bytes([len(x)]) + x for x in labels) + b"\0"


def find(unicast):
    """Asks for CarPlay, and returns the packet of the answer."""
    index = socket.if_nametoindex("phone0")
    s = socket.socket(socket.AF_INET6, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_BINDTODEVICE, b"phone0")
    s.bind(("::", 5353))
    group = socket.inet_pton(socket.AF_INET6, "ff02::fb")
    if not unicast:
        s.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_JOIN_GROUP, group + struct.pack("@I", index))
    s.settimeout(3)
    ask = struct.pack(">6H", 0, 0, 1, 0, 0, 0) + name(b"_AirPlay", b"_tcp", b"local") + struct.pack(">HH", 12, 0x8001 if unicast else 1)
    s.sendto(ask, ("ff02::fb", 5353, 0, index))
    while True:
        data, _ = s.recvfrom(1500)
        if data[2] & 0x80:
            return data


# --- The tests ---

def test_self_test(box):
    box.start("--check")
    code = box.p.wait(30)
    print(box.output())
    assert code == 0 and "carplay-check: PASSED" in box.output() and PASSPHRASE not in box.output()
    wait(lambda: not box.adapter.profiles, "the services to be gone")

    failures = [({"FAKE_CHIP": "silent"}, "the Apple chip answers"), ({"FAKE_CHIP": "liar"}, "the signature belongs to the certificate"),
                ({"FAKE_CHIP": "stuck"}, "it signs"), ({"DBUS_SYSTEM_BUS_ADDRESS": "unix:path=/nowhere"}, "Bluetooth answers")]
    for env, what in failures:
        box.start("--check", **env)
        assert box.p.wait(30) == 1 and re.search(re.escape(what) + r" +FAILED", box.output()), what
    box.adapter.refuse = True
    box.start("--check")
    assert box.p.wait(30) == 1 and re.search("BlueZ takes our CarPlay services +FAILED", box.output())
    box.adapter.refuse = False

    # IPv6 is left as it was found: off, as today's access point script has it
    switch = "/proc/sys/net/ipv6/conf/box0/disable_ipv6"
    with open(switch, "w") as f:
        f.write("1")
    box.start("--check")
    assert box.p.wait(30) == 0, box.output()
    with open(switch) as f:
        assert f.read() == "1\n"


def test_iphone(box):
    box.start()  # with IPv6 still off
    box.said("ready")
    profiles = box.adapter.profiles
    assert set(profiles) == UUIDS | {CLIENT} and profiles[CLIENT]["options"]["Role"] == "client"
    for uuid in UUIDS:
        import xml.etree.ElementTree
        assert uuid in xml.etree.ElementTree.fromstring(profiles[uuid]["options"]["ServiceRecord"]).find(".//uuid").get("value")

    link, start = bring_up(box)
    wifi = parameters(start[1])
    address, port = wifi[3][:-1].decode(), struct.unpack(">I", start[2])[0]
    device, public = start[3][:-1], start[4][:-1]
    assert wifi[0] == b"Limcet Auto\0" and wifi[1] == PASSPHRASE.encode() + b"\0" and address.startswith("fe80::") and port == 7000

    for unicast in (True, False):
        found = find(unicast)
        for part in (b"deviceid=" + device, b"pk=" + public, b"features=0x44540380,0x61", struct.pack(">H", port),
                     socket.inet_pton(socket.AF_INET6, address)):
            assert part in found, part

    phone = Iphone()
    phone.control = c = Control(address, port)
    assert c.request("GET", "/info")[0] == 200
    assert c.request("SETUP", "/x")[0] == 470, "not before pairing"
    announced = re.search(rb"pi=([0-9a-f-]{36})", found)[1]
    phone.box_id = announced
    assert phone.pair() and phone.box_key.public_bytes(*compare.RAW).hex().encode() == public
    verify(phone)
    status, body = c.request("GET", "/info", pieces=4)
    info = plistlib.loads(body)
    assert status == 200 and info["deviceID"].encode() == device, info
    ours = compare.X25519PrivateKey.generate().public_key().public_bytes(*compare.RAW)
    status, body = c.request("POST", "/auth-setup", b"\1" + ours)
    assert status == 200 and len(body) > 128
    assert c.request("POST", "/auth-setup", b"\2" + ours)[0] == 400
    assert c.request("POST", "/feedback") == (200, b"")
    c.sock.sendall(b"\x05\x00" + bytes(21))  # forged
    try:
        assert not c.sock.recv(100)
    except ConnectionResetError:
        pass

    # the paired phone comes back, without pairing
    phone.control = Control(address, port)
    assert phone.verify()

    # many connections at once: some are turned away, and the program goes on
    crowd = [socket.create_connection((f"{address}%phone0", port), 5) for _ in range(12)]
    time.sleep(.2)
    for s in crowd:
        s.close()
    time.sleep(.2)
    assert Control(address, port).request("GET", "/info")[0] == 200

    # a second Bluetooth connection replaces the first
    again, _ = bring_up(box)
    try:
        while link.sock.recv(4096):
            pass
    except ConnectionResetError:
        pass
    again.sock.close()
    box.said("the phone's Bluetooth connection ended")
    bring_up(box)[0].sock.close()

    with open(f"/proc/{box.p.pid}/status") as f:
        print("  processor time", round(sum(map(int, open(f"/proc/{box.p.pid}/stat").read().split()[13:15])) / os.sysconf("SC_CLK_TCK"), 2), "s")
    log = box.output()
    assert PASSPHRASE not in log and "44:55:66" not in log, "nothing private in the log"
    assert box.stop() == 0, box.output()
    wait(lambda: not box.adapter.profiles, "the services to be gone")


def verify(phone):
    """pair-verify, keeping the secret for the encryption."""
    secrets, original = [], compare.hkdf
    compare.hkdf = lambda key, *rest: (secrets.append(key), original(key, *rest))[1]
    assert phone.verify()
    compare.hkdf = original
    phone.control.encrypt(secrets[-1])
    return secrets[-1]


class Test:
    """What session.py needs to know."""

    def __init__(self, box, phone, address, port=7000):
        self.box, self.address, self.dir, self.port = box, address, box.dir, port
        self.wait, self.link_class, self.identify = wait, Link, identify
        self.phone = phone
        self.connect()

    def connect(self):
        self.phone.control = self.control = Control(self.address, self.port)
        self.shared = verify(self.phone)

    def ui(self):
        s = socket.socket(socket.AF_UNIX)
        s.connect(f"{self.dir}/ui")
        s.settimeout(5)

        def say(line, answer=True):
            s.sendall(line.encode() + b"\n")
            if answer:
                got = b""
                while not got.endswith(b"\n"):
                    got += s.recv(200)
                return got.decode().split("\n")[-2] + "\n"
        return say


def test_session(box):
    open(f"{box.dir}/mark", "w").close()  # left behind by a crash
    box.start(FAKE_SOUND_PPM="800")
    box.said("ready")
    address = cp_address()
    phone = Iphone()
    phone.control = Control(address, 7000)
    phone.box_id = re.search(rb"pi=([0-9a-f-]{36})", find(True))[1]
    assert phone.pair()
    t = Test(box, phone, address)
    fds = lambda: len(os.listdir(f"/proc/{box.p.pid}/fd"))
    before = fds()
    for part in (session.whole_session, session.broken_input):
        begin = time.monotonic()
        part(t)
        print(f"  {part.__name__}: ok, {time.monotonic() - begin:.1f} s", flush=True)
        t.control.sock.close()
        t.connect()
    session.silence(t)
    time.sleep(.3)
    assert fds() <= before, "everything is closed"
    assert box.stop() == 0 and "ERROR" not in box.output(), box.output()


def test_custom_ui(box):
    """custom_ui's own client: it starts the programs, changes between them, and uses CarPlay's."""
    folder = tempfile.mkdtemp(prefix="carplay-ui-")
    os.mkdir(f"{folder}/real")
    shutil.copy(f"{os.path.dirname(os.path.abspath(PROGRAM))}/ui-client", folder)
    for name in ("carplay-sidecar", "androidauto-sidecar"):  # for Android Auto we only need something with its name and socket
        os.symlink(os.path.abspath(PROGRAM), f"{folder}/real/{name}")
        with open(f"{folder}/{name}", "w") as f:
            f.write(f"#!/bin/sh\nexec {folder}/real/{name} --interface box0 --wifi {box.dir}/hostapd.conf --data {box.dir}/data"
                    f" --socket /tmp/{name}.sock" + (f" --mark {box.dir}/aa-mark" if name[0] == "a" else "") + "\n")
        os.chmod(f"{folder}/{name}", 0o755)
    box.log = open(f"{box.dir}/log", "w+")
    box.p = ui = subprocess.Popen([f"{folder}/ui-client"], stdin=subprocess.PIPE, stdout=box.log, stderr=box.log, env={
        **os.environ, "DBUS_SYSTEM_BUS_ADDRESS": f"unix:path={box.dir}/bus", "FAKE_SOUND": box.dir, "FAKE_VIDEO": f"{box.dir}/video"})

    def say(line, expect=None):
        seen = len(box.output())
        ui.stdin.write(line.encode() + b"\n")
        ui.stdin.flush()
        if expect:
            wait(lambda: re.search(expect, box.output()[seen:]), expect)

    def becomes(text, seconds=12):
        def asked():
            say("status", "status .*\n")
            return re.findall("status (.*)", box.output())[-1] == text
        wait(asked, text, seconds)

    running = lambda name: subprocess.run(["pgrep", "-f", f"^{folder}/real/{name}"], stdout=subprocess.PIPE).stdout.split()
    try:
        becomes("Android Auto STATE Idle Waiting for phone")
        say("select 1")
        becomes("CarPlay STATE Idle Waiting for phone")
        assert not running("androidauto-sidecar") and len(running("carplay-sidecar")) == 1
        assert "Switching Wi-Fi on" in box.output()
        phone = Iphone()
        phone.control = Control(cp_address(), 7000)
        phone.box_id = None
        assert phone.pair()
        t = Test(box, phone, cp_address())
        clock, events, _ = session.begin(t)
        becomes("CarPlay STATE Connecting CarPlay")
        assert "navigate" not in box.output()
        session.ask(t.control, "RECORD", "/s")
        events.take(2)
        becomes("CarPlay STATE Connected CarPlay")
        wait(lambda: box.output().count("navigate\n") == 1, "custom_ui to open the screen")
        say("running", "running 1")
        for i in range(3):
            say(f"touch {i} 5", "touched")
        assert len(events.take(30)) == 30
        say("visible 0", "visible 0")
        session.ask(t.control, "POST", "/command", {"type": "requestUI"})  # the phone wants our menu
        say("visible 0", "visible 1")
        say("visible 1", "visible 0")
        events.commands.clear()

        os.kill(int(running("carplay-sidecar")[0]), signal.SIGKILL)
        wait(lambda: events.closed, "the end of the session")
        clock.stop()
        becomes("CarPlay ERR sidecar unreachable")
        becomes("CarPlay STATE Idle Waiting for phone", 15)  # started again
        say("running", "running 0")
        for choice in (0, 1, 0, 1, 0):  # an undecided user
            say(f"select {choice}")
        becomes("Android Auto STATE Idle Waiting for phone")
        time.sleep(1.5)
        assert not running("carplay-sidecar") and len(running("androidauto-sidecar")) == 1
        assert box.output().count("navigate\n") == 1
    finally:
        for name in ("carplay-sidecar", "androidauto-sidecar"):
            for pid in running(name):
                os.kill(int(pid), signal.SIGTERM)
        ui.kill()
        ui.wait()
        shutil.rmtree(folder)
        for name in ("carplay-sidecar", "androidauto-sidecar"):
            if os.path.exists(f"/tmp/{name}.sock"):
                os.unlink(f"/tmp/{name}.sock")


def opened_by_us(box):
    """What the program says it opened, since the last time."""
    seen = [0]

    def news():
        text, codecs, out = box.output(), {"AAC": "AacLc", "Opus": "Opus", "PCM": "Pcm"}, []
        for m in re.finditer(r"(?m)sound stream (\d+): (\w+), (\d+) Hz, (\d) channels, for .*, (\d+) ms later, asks again on port (\d+)$"
                             r"|with the microphone: (\d+) Hz, (\d) channels, (\d+) ms, (\d+) bit/s to port (\d+)$", text[seen[0]:]):
            g = m.groups()
            out.append(" ".join(["sound", g[0], codecs[g[1]], *g[2:6]]) if g[0] else " ".join(["mic", *g[6:]]))
        seen[0] = len(text)
        return out
    return news


def test_livi(box):
    """The same sessions with LIVI's code, tests/setup_reference.sh builds it."""
    folder = tempfile.mkdtemp(prefix="carplay-livi-")
    log = open(f"{folder}/log", "wb")
    livi = subprocess.Popen([os.environ["REFERENCE"], folder, "--serve"], stdin=subprocess.PIPE, stdout=log, stderr=log)
    text = lambda: open(f"{folder}/log").read()
    box.start()
    box.said("ready")
    wait(lambda: "= port" in text(), "LIVI")
    address = cp_address()
    ports = {True: int(re.search(r"= port (\d+)", text())[1]), False: 7000}
    seen = [len(text())]

    def opened_by_livi():
        news = [x[2:] for x in text()[seen[0]:].splitlines() if re.match("= (sound|mic) ", x)]
        seen[0] = len(text())
        return [re.sub("^mic (true|false)", "mic", x) for x in news]

    try:
        phones = {}
        for with_livi, port in ports.items():
            phones[with_livi] = phone = Iphone()
            phone.control = Control(address, port)
            assert phone.pair()
        streams = []
        for seed in range(int(os.environ.get("ROUNDS", 6))):
            results = []
            for with_livi, port in ports.items():
                t = Test(box, phones[with_livi], address, port)
                t.livi, t.sends = with_livi, not with_livi
                if with_livi:
                    user, t.opened = lambda line: (livi.stdin.write(line.encode() + b"\n"), livi.stdin.flush()), opened_by_livi
                else:
                    say, t.opened = t.ui(), opened_by_us(box)
                    say("NIGHT 0")
                    user = lambda line: [say(x, x.startswith("NIGHT")) for x in session.USER[line]]
                    t.opened()
                results.append(session.story(t, user, seed))
                t.control.sock.close()
            for theirs, ours in zip(*results):
                assert theirs == ours, f"seed {seed}\n  LIVI {theirs}\n  ours {ours}"
            assert len(results[0]) == len(results[1])
            streams += [x for part in results[0] if isinstance(part, list) for x in part if isinstance(x, str)]
        print(f"  {seed + 1} sessions with {len(results[0])} answers each: the same as LIVI's, among them "
              f"{sum(x.startswith('sound') for x in streams)} sound and {sum(x.startswith('mic') for x in streams)} microphone streams")
        assert len(streams) > 10
    finally:
        livi.kill()
        shutil.rmtree(folder)
    assert box.stop() == 0


def cp_address():
    text = subprocess.run("ip -6 -o addr show dev box0 scope link", shell=True, check=True, stdout=subprocess.PIPE, text=True).stdout
    return re.search("inet6 ([^/]+)/", text)[1]


def test_losses(box):
    box.start()
    box.said("ready")
    sh("ip link set box0 down")
    assert box.p.wait(20) == 1 and "the Wi-Fi network is gone" in box.output(), box.output()
    sh("ip link set box0 up")
    box.start()
    box.said("ready")
    box.daemon.kill()
    assert box.p.wait(20) == 1 and "Bluetooth is gone" in box.output(), box.output()


def main():
    sh("ip link set lo up; ip link add box0 type veth peer name phone0; ip link set box0 up; ip link set phone0 up")
    wait(lambda: b"fe80" in subprocess.run("ip -6 -o addr show dev phone0 -tentative", shell=True, stdout=subprocess.PIPE).stdout, "the network")
    box = Box()
    with open(PROGRAM, "rb") as f:
        emulated = f.read(2) == b"#!"  # test_custom_ui needs programs with the right names
    try:
        tests = (test_self_test, test_iphone, test_session, test_losses, test_custom_ui) + ((test_livi,) if "REFERENCE" in os.environ else ())
        for test in [t for t in tests if not (emulated and t is test_custom_ui) and not sys.argv[2:] or t.__name__[5:] in sys.argv[2:]]:
            begin = time.monotonic()
            test(box)
            print(f"{test.__name__}: ok, {time.monotonic() - begin:.1f} s", flush=True)
    except BaseException:
        print("--- the program's output:\n" + box.output(), file=sys.stderr)
        raise
    finally:
        box.p.kill()
        box.daemon.kill()
        shutil.rmtree(box.dir)
    print("all ok")


if __name__ == "__main__":
    main()
