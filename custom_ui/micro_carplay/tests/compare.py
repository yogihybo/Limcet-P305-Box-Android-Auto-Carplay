#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests micro_carplay's protocol code without a phone.

    compare.py ASK              our code: known answers, and a simulated iPhone that pairs with it
    compare.py ASK REFERENCE    also asks LIVI's own code the same random questions; every answer must be equal

ASK is built by the Makefile, REFERENCE by setup_reference.sh. --seed N repeats a run, --rounds N makes it longer.
"""
import argparse
import hashlib
import hmac
import os
import plistlib
import random
import select
import struct
import subprocess
import sys
import tempfile
import time

from cryptography.exceptions import InvalidTag
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey, Ed25519PublicKey
from cryptography.hazmat.primitives.asymmetric.x25519 import X25519PrivateKey, X25519PublicKey
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF

R = random.Random()
RAW = (serialization.Encoding.Raw, serialization.PublicFormat.Raw)
BOX_ID = b"11111111-2222-4333-8444-555555555555"


class Program:
    PATIENCE = 3  # seconds for one answer; normal ones take far less than one

    def __init__(self, path):
        self.dir = tempfile.TemporaryDirectory()
        self.log = tempfile.TemporaryFile()
        self.path = path
        self.start()

    def start(self):
        self.p = subprocess.Popen([self.path, self.dir.name], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=self.log)
        self.heard = b""

    def line(self, until):
        """The next line, b"" if the program ended, None if it takes too long."""
        while b"\n" not in self.heard:
            if not select.select([self.p.stdout], [], [], max(0, until - time.monotonic()))[0]:
                return None
            more = os.read(self.p.stdout.fileno(), 1 << 20)
            if not more:
                return b""
            self.heard += more
        line, self.heard = self.heard.split(b"\n", 1)
        return line + b"\n"

    def ask(self, *words):
        """The answer, or None if there was none in time. The program is then started again."""
        try:
            self.p.stdin.write((" ".join(words) + "\n").encode())
            self.p.stdin.flush()
        except BrokenPipeError:
            pass
        until = time.monotonic() + self.PATIENCE
        while line := self.line(until):
            if line.startswith(b"= "):
                return line[2:].decode().strip()
        if line is None:
            self.p.kill()
            self.p.wait()
            self.start()
            return None
        self.log.seek(0)
        sys.exit(f"{self.path} stopped at: {' '.join(words)[:300]}\n{self.log.read().decode()[-3000:]}")


def h(b):
    return bytes(b).hex() or "."


def noise(low, high):
    return R.randbytes(R.randint(low, high))


# --- Questions for both programs ---

def tlv_enc():
    def item():
        n = R.choice([0, 1, 3, 254, 255, 256, 509, 510, 511, 700])
        return f"{R.randint(1, 12)}:{h(R.randbytes(n))}"
    return ["tlv_enc", *[item() for _ in range(R.randint(1, 6))]]


def tlv_dec():
    b = b""
    for _ in range(R.randint(1, 8)):
        n = R.choice([0, 1, 5, 255, 255])
        b += bytes([R.randint(1, 4), n]) + R.randbytes(n)
    return ["tlv_dec", h(b[:R.randint(0, len(b))] if R.random() < .3 else b)]


def random_value(depth=0):
    kinds = ["bool", "int", "real", "text", "wide", "data"] + ["list", "dict"] * (2 if depth < 3 else 0)
    kind = R.choice(kinds) if depth else "dict"
    count = R.choice([0, 1, 2, 5, 14, 15, 16, 40]) if depth < 2 else R.randint(0, 3)
    if kind == "bool":
        return R.random() < .5
    if kind == "int":
        return R.choice([0, 1, 255, 256, 65535, 65536, 2**32 - 1, 2**32, 2**63 - 1, R.randrange(2**63)])
    if kind == "real":
        return R.choice([0.0, -1.0, 0.5, 1e300, R.random()])
    if kind == "text":
        return "".join(chr(R.randint(32, 126)) for _ in range(R.choice([0, 1, 14, 15, 300])))
    if kind == "wide":
        return "".join(R.choice("aé漢🚗ü") for _ in range(R.randint(1, 20))) + "é"
    if kind == "data":
        return noise(0, 300)
    if kind == "list":
        return [random_value(depth + 1) for _ in range(count)]
    return {f"key{i}": random_value(depth + 1) for i in range(count)}


def plist():
    b = bytearray(plistlib.dumps(random_value(), fmt=plistlib.FMT_BINARY, sort_keys=False))
    if R.random() < .4:  # damaged, but not in ways where only one of them gives up early
        for _ in range(R.randint(1, 3)):
            b[R.randrange(len(b))] = R.randrange(256)
    if R.random() < .1:
        b = b[:R.randrange(len(b))]
    return ["plist", h(b)]


def no_width(question):
    """Whether a damaged list says that its numbers are 0 bytes wide. We refuse it, for LIVI they are all 0."""
    return 0 in bytes.fromhex(question[1])[-26:-24]


def odd_names(ours, theirs):
    """Whether two answers only differ in names that weren't text in the damaged list: LIVI makes text of
    them, we leave them empty."""
    def same(a, b):
        if isinstance(a, dict) and isinstance(b, dict):
            return (a.keys() == b.keys() or "" in a) and all(k == "" or k in b and same(v, b[k]) for k, v in a.items())
        if isinstance(a, list) and isinstance(b, list):
            return len(a) == len(b) and all(map(same, a, b))
        return a == b or a != a and b != b  # not-a-number isn't equal to itself
    try:
        return same(plistlib.loads(bytes.fromhex(ours)), plistlib.loads(bytes.fromhex(theirs)))
    except ValueError:
        return False


def rtsp():
    b = b""
    for _ in range(R.randint(1, 3)):
        body = noise(0, 60)
        lines = [R.choice([b"GET /info RTSP/1.0", b"POST /pair-setup RTSP/1.0", b"SETUP rtsp://x/1 RTSP/1.0", b"OPTIONS *", b""])]
        fields = [b"CSeq: %d" % R.randrange(100), b"X-Test:  some words \t", b"x-test:b", b"no colon", b": empty", b"X-Test:"]
        lines += R.sample(fields, R.randint(0, 4))
        length = R.choice([b"Content-Length: %d", b"content-length:%d", b"CONTENT-LENGTH : %d x"]) % len(body)
        if R.random() < .1:
            length = b"Content-Length: 99999999"
        b += b"\r\n".join(lines + [length]) + b"\r\n\r\n" + body
    if R.random() < .3:
        b = b[:R.randrange(len(b))]
    return ["rtsp", h(b), str(R.choice([200, 400, 404, 470, 500, 403])), h(noise(0, 20))]


def info():
    def area():
        return ",".join(str(R.randint(0, 60)) for _ in range(4)) if R.random() < .5 else "-"
    sizes = R.choice([(800, 480), (1280, 720), (1280, 480), (R.randint(1, 5000), R.randint(1, 5000))])
    f = dict(name="Prado", w=sizes[0], h=sizes[1], fps=R.choice([30, 60]), wmm=R.choice([0, 154]), hmm=R.choice([0, 87]),
             input=R.choice([1, 3]), view=area(), safe=area(), outside=R.randint(0, 1), rate=R.choice([44100, 48000]),
             rhd=R.randint(0, 1), night=R.randint(0, 1), setting=R.randint(0, 2), icon=h(noise(0, 400)))
    return ["info", *[f"{k}={v}" for k, v in f.items()]]


def seals():
    return ["seals", h(R.randbytes(32)), h(R.randbytes(32)),
            *[h(R.randbytes(R.choice([0, 1, 100, 0x3fff, 0x4000, 0x4001, 0x8000]))) for _ in range(R.randint(1, 3))]]


def record(key, count, data):
    head = struct.pack("<H", len(data))
    return head + ChaCha20Poly1305(key).encrypt(struct.pack("<4xQ", count), data, head)


def opens():
    key = R.randbytes(32)
    b = bytearray(b"".join(record(key, i, noise(0, 500)) for i in range(R.randint(1, 5))))
    if R.random() < .3:
        b[R.randrange(len(b))] ^= 1 << R.randrange(8)
    cuts = sorted({0, len(b), *[R.randrange(len(b)) for _ in range(R.randint(0, 5))]})
    return ["opens", h(key), h(R.randbytes(32)), *[h(b[i:j]) for i, j in zip(cuts, cuts[1:])]]


def sealed():
    key, nonce, text, aad = R.randbytes(32), R.randbytes(12), noise(0, 200), noise(0, 20)
    b = bytearray(ChaCha20Poly1305(key).encrypt(nonce, text, aad))
    if R.random() < .5:
        b[R.randrange(len(b))] ^= 1
    if R.random() < .2:
        b = b[:R.randrange(17)]
    return ["open", h(key), h(nonce), h(b), h(aad)]


def signature():
    key = Ed25519PrivateKey.generate()
    text = noise(0, 200)
    parts = [bytearray(key.public_key().public_bytes(*RAW)), bytearray(text), bytearray(key.sign(text))]
    bad = R.randrange(4)
    if bad < 3 and parts[bad]:
        if R.random() < .5:
            parts[bad][R.randrange(len(parts[bad]))] ^= 1
        else:
            parts[bad].pop()
    return ["check", *map(h, parts)]


def numbers():
    return R.choice([
        ["hkdf", h(noise(1, 200)), "Some-Salt", "Some-Info"],
        ["sha", h(noise(0, 300))],
        ["seal", h(R.randbytes(32)), h(R.randbytes(12)), h(noise(0, 300)), h(noise(0, 20))],
        ["ctr", h(R.randbytes(16)), h(R.randbytes(16)), h(noise(0, 300))],
        ["sign", h(R.randbytes(32)), h(noise(0, 300))],
        ["nonce", str(R.randrange(2**64)), "PV-Msg02"],
        ["keys", h(R.randbytes(32)), str(R.randrange(2**64))],
        ["mac", "".join(R.choice("0123456789abcdef-") for _ in range(36))],
        ["touch", *[str(v) for _ in range(R.randint(1, 3)) for v in (R.randint(-9, 70000), R.randint(-9, 900), R.randint(0, 1))]],
        ["knob", *[str(R.randint(0, 1)) for _ in range(3)], *[str(R.randint(-300, 300)) for _ in range(3)]],
    ])


# --- The password proof, the phone's side ---

N = int("FFFFFFFFFFFFFFFFC90FDAA22168C234C4C6628B80DC1CD129024E088A67CC74020BBEA63B139B22514A08798E3404DDEF9519B3CD3A431B302B"
        "0A6DF25F14374FE1356D6D51C245E485B576625E7EC6F44C42E9A637ED6B0BFF5CB6F406B7EDEE386BFB5A899FA5AE9F24117C4B1FE649286651"
        "ECE45B3DC2007CB8A163BF0598DA48361C55D39A69163FA8FD24CF5F83655D23DCA3AD961C62F356208552BB9ED529077096966D670C354E4ABC"
        "9804F1746C08CA18217C32905E462E36CE3BE39E772C180E86039B2783A2EC07A28FB5C55DF06F4C52C9DE2BCBF6955817183995497CEA956AE5"
        "15D2261898FA051015728E5A8AAAC42DAD33170D04507A33A85521ABDF1CBA64ECFB850458DBEF0A8AEA71575D060C7DB3970F85A6E1E4C7ABF5"
        "AE8CDB0933D71E8C94E04A25619DCEE3D2261AD2EE6BF12FFA06D98A0864D87602733EC86A64521F2B18177B200CBBE117577A615D6C770988C0"
        "BAD946E208E24FA074E5AB3143DB5BFCE0FD108E4B82D120A93AD2CAFFFFFFFFFFFFFFFF", 16)


def sha512(*parts):
    return hashlib.sha512(b"".join(parts)).digest()


def big(b):
    return int.from_bytes(b, "big")


def small(n):
    return n.to_bytes(max(1, (n.bit_length() + 7) // 8), "big")


def pad(n):
    return n.to_bytes(384, "big")


def srp_client(salt, box_pub, code=b"3939"):
    """The phone's key, its proof, the session key and the proof it expects back."""
    a, box = big(R.randbytes(32)), big(box_pub)
    pub = pow(5, a, N)
    x = big(sha512(salt, sha512(b"Pair-Setup:" + code)))
    k = big(sha512(small(N), pad(5)))
    u = big(sha512(pad(pub), pad(box)))
    session = sha512(small(pow((box - k * pow(5, x, N)) % N, a + u * x, N)))
    group = bytes(p ^ q for p, q in zip(sha512(small(N)), sha512(small(5))))
    proof = sha512(group, sha512(b"Pair-Setup"), salt, pad(pub), pad(box), session)
    return pad(pub), proof, session, sha512(pad(pub), proof, session)


def srp():
    salt, secret = R.randbytes(16), R.randbytes(32)
    x = big(sha512(salt, sha512(b"Pair-Setup:3939")))
    k = big(sha512(small(N), pad(5)))
    box = (k * pow(5, x, N) + pow(5, big(secret), N)) % N
    pub, proof, _, _ = srp_client(salt, pad(box), R.choice([b"3939", b"3939", b"0000"]))
    if R.random() < .15:
        pub = R.choice([pad(0), pad(N), b""])
    return ["srp", h(salt), h(secret), h(pub), h(proof)]


# --- iAP2 ---

MARKER = bytes.fromhex("ff550200ee10")


def minus(b):
    return -sum(b) & 0xff


def packet(control, number, ack, session=0, data=None):
    head = struct.pack(">HHBBBB", 0xff5a, 9 + (len(data) + 1 if data is not None else 0), control, number, ack, session)
    return head + bytes([minus(head)]) + (data + bytes([minus(data)]) if data is not None else b"")


def link():
    """A made-up conversation. The simulated phone sometimes loses, repeats, swaps or damages packets."""
    t = 1000
    if R.random() < .05:  # a phone that says nothing, or nothing after the marker
        steps = [f"s@{t}"] + ([f"f@{t}:" + h(MARKER[:3]), f"f@{t}:" + h(MARKER[3:])] if R.random() < .5 else [])
        return ["link", *steps, *[f"t@{t + i * R.choice([500, 1000])}" for i in range(1, 70)]]
    window, retries = R.choice([1, 4, 4, 30, 0, 200]), R.choice([0, 3, 5, 5])
    syn = struct.pack(">BBHHHBB", 1, window, R.choice([5, 11, 40, 2048, 65535]), R.choice([0, 1000, 1500]) if not retries else 1500,
                      R.choice([0, 23, 100]), retries, R.choice([0, 1, 2, 3])) + bytes.fromhex("0a00010c0102")
    steps = [f"s@{t}"]
    number = R.randrange(256)
    steps.append(f"f@{t}:" + h(MARKER if R.random() < .97 else b"nonsense"))
    steps.append(f"f@{t}:" + h(packet(0xc0 if R.random() < .8 else 0x80, number, 0, 0, syn)))
    if R.random() < .9:
        steps.append(f"f@{t}:" + h(packet(0x40, number, 0)))
    sent = 0
    for _ in range(R.randint(5, 40)):
        t += R.choice([1, 10, 60, 120, 700, 1600])
        what = R.random()
        if what < .45:
            waiting = []
            for _ in range(R.randint(1, 4)):
                number = (number + 1) % 256
                waiting.append(packet(0x40, number, max(0, sent - R.randint(0, 1)), R.choice([10, 10, 10, 12, 11, 3]), noise(1, 30)))
            if R.random() < .2:
                R.shuffle(waiting)
            if R.random() < .1:
                waiting.pop(R.randrange(len(waiting)))
            if R.random() < .1 and waiting:
                waiting.append(R.choice(waiting))
            b = bytearray(b"".join(waiting))
            if R.random() < .1 and b:
                b[R.randrange(len(b))] ^= 1 << R.randrange(8)
            if R.random() < .1:
                b = noise(1, 10) + b
            if not b:
                continue
            cut = R.randrange(len(b)) if R.random() < .4 else 0
            for part in (b[:cut], b[cut:]):
                if part:
                    steps.append(f"f@{t}:" + h(part))
        elif what < .7:
            data = noise(1, 100)
            sent += 1
            steps.append(f"x@{t}:{R.choice([10, 10, 12])}:" + h(data))
        elif what < .8:
            steps.append(f"f@{t}:" + h(packet(0x40, number, R.randint(0, sent + 1))))
        elif what < .85:
            steps.append(f"f@{t}:" + h(packet(0x60, number, max(0, sent - 2), 0, bytes(R.sample(range(sent + 3), R.randint(1, 2))))))
        elif what < .87:
            steps.append(f"f@{t}:" + h(packet(R.choice([0x80, 0xc0]), number, sent, 0, syn)))
        elif what < .88:
            steps.append(f"{R.choice(['e', 'f'])}@{t}" + (":" + h(packet(0x10, 0, 0)) if steps else ""))
        steps.append(f"t@{t}")
    return ["link", *steps]


def message(number, *params):
    body = b"".join(struct.pack(">HH", len(v) + 4, i) + v for i, v in params)
    return struct.pack(">HHH", 0x4040, len(body) + 6, number) + body


def session():
    """How a phone goes through the steps, and what happens when it leaves the path."""
    m = [message(0x1d00)]
    dropped = R.sample([20, 21, 22], R.choice([0, 0, 1, 2, 3]))
    while dropped:
        some = [dropped.pop() for _ in range(R.randint(1, len(dropped)))]
        m.append(message(0x1d03, *[(i, b"") for i in sorted(some)], *([(0, b"")] if R.random() < .2 else [])))
    if R.random() < .05:
        m.append(message(0x1d03, (R.choice([0, 17, 24, 30]), b"")))
    m += [message(0x1d02), message(0xaa00), message(0xaa02, (0, R.randbytes(R.choice([20, 32])))), message(0xaa05)]
    offer = message(0x4300, (1, struct.pack(">HHB", 5, 0, 1) + struct.pack(">HH", 22, 1) + b"44:55:66:77:88:99\0"))
    m += R.sample([message(0x5702), offer, message(0x4e0d, (0, b"\1")), message(0x4e0e, (0, b"a\0"), (1, b"b\0"))], 4)
    if R.random() < .3:
        i = R.randrange(len(m))
        m[i:i + 1] = R.choice([[], [m[i], m[i]], [message(R.choice([0xaa04, 0x1d02, 0x5702]))]])
    return ["session", *map(h, m)]


def mdns():
    def name(*labels):
        return b"".join(bytes([len(x)]) + x for x in labels) + b"\0"
    names = [name(b"_airplay", b"_tcp", b"local"), name(b"LIVI", b"_airplay", b"_tcp", b"local"), name(b"LIVI", b"local"),
             name(b"_AirPlay", b"_TCP", b"Local"), name(b"_raop", b"_tcp", b"local"), name(b"Livi", b"LOCAL")]
    count = R.randint(1, 3)
    b = bytearray(struct.pack(">6H", 0, R.choice([0, 0, 0, 0x8400]), count, 0, 0, 0))
    for i in range(count):
        if i and R.random() < .4:  # the same name again, or its end
            b += R.choice([b"\xc0\x0c", b"\x04LIVI\xc0\x0c", b"\xc0" + bytes([len(b)])])
        else:
            b += R.choice(names)
        b += struct.pack(">HH", R.choice([12, 12, 16, 33, 28, 1, 255]), R.choice([1, 1, 0x8001, 255]))
    if R.random() < .2:
        b[R.randrange(len(b))] = R.randrange(256)
    if R.random() < .1:
        b = b[:R.randrange(len(b))]
    return ["mdns", str(R.randrange(65536)), "AA:BB:CC:DD:EE:FF", "950.7.1", BOX_ID.decode(), R.randbytes(32).hex(), "fe80::12:34ff:fe56:789a", h(b)]


# --- A simulated iPhone ---

def video():
    key, count, data = R.randbytes(32), 0, b""
    for _ in range(R.randint(1, 6)):
        if R.random() < .3:
            sets = [[R.randbytes(R.randint(1, 30)) for _ in range(R.randint(1, 2))] for _ in range(2)]
            body = b"\1\x42\0\x1e\xff" + b"".join(bytes([len(x) | (0 if i else 0xe0)]) + b"".join(struct.pack(">H", len(p)) + p for p in x)
                                                 for i, x in enumerate(sets))
            if R.random() < .8:  # in its atom, perhaps after others
                body = R.randbytes(R.randint(4, 40)) + b"avcC" + body
            data += struct.pack("<IB", len(body), 1) + R.randbytes(123) + body
            continue
        body = b"".join(struct.pack(">I", len(p)) + p for p in (R.randbytes(R.randint(1, 200)) for _ in range(R.randint(1, 4))))
        if len(body) < 16:  # LIVI hands on such short ones even if they came without encryption
            body += struct.pack(">I", 20) + R.randbytes(20)
        kind = R.choice((0, 0, 0, 0, 2, 5))
        head = struct.pack("<IB", len(body) + 16, kind) + R.randbytes(123)
        sealed = ChaCha20Poly1305(key).encrypt(struct.pack("<4xQ", count), body, head)
        if R.random() < .1:  # forged
            sealed = sealed[:-1] + bytes([sealed[-1] ^ 1])
        elif kind == 0:
            count += 1
        data += head + sealed
    if R.random() < .1:
        data += struct.pack("<I", R.randrange(8 * 2 ** 20 + 1, 2 ** 32)) + bytes(200)
    if R.random() < .1:
        data += struct.pack("<I124x", 5) + b"short"
    cuts = sorted(R.randrange(len(data)) for _ in range(R.randint(0, 5)))
    return ["video", key.hex()] + [data[a:b].hex() for a, b in zip([0] + cuts, cuts + [len(data)]) if a != b]


def rtp():
    key, first, steps, now, lost = R.randbytes(32), R.choice((0, 65530, R.randrange(65536))), [], 0, []

    def sealed(i):
        head = struct.pack(">BBHII", 0x80, 0x60, (first + i) % 65536, 1024 * i, 0)
        nonce = struct.pack("<Q", R.randrange(2 ** 64))
        p = head + ChaCha20Poly1305(key).encrypt(bytes(4) + nonce, R.randbytes(R.randint(0, 60)), head[4:]) + nonce
        if R.random() < .05:
            p = p[:20] + bytes([p[20] ^ 1]) + p[21:]
        return p[:R.randrange(len(p))] if R.random() < .03 else p
    i = 0
    for _ in range(R.randint(1, 40)):
        what = R.random()
        if what < .6:
            steps.append("p:" + sealed(i).hex())
            i += 1
        elif what < .75:
            n = R.choice((1, 1, 2, 5, 70)) if len(lost) < 150 else 1  # we remember 256 at most
            lost += range(i, i + n)
            i += n
        elif what < .85 and lost:
            again = sealed(lost.pop(R.randrange(len(lost))))
            steps.append(R.choice(("r:0000", "p:" + again[:2].hex())) + again[2:].hex())
        else:
            now += R.randrange(120)
            steps.append(f"a:{now}")
    return ["rtp", key.hex()] + [s for s in steps if len(s) > 2]


def hkdf(key, salt, use):
    return HKDF(hashes.SHA512(), 32, salt.encode(), use.encode()).derive(key)


def tlv(*items):
    out = b""
    for t, v in items:
        for i in range(0, max(len(v), 1), 255):
            out += bytes([t, len(v[i:i + 255])]) + v[i:i + 255]
    return out


def untlv(b):
    out, last = {}, None
    while b:
        t, n = b[0], b[1]
        out[t] = (out[t] if last == (t, 255) else b"") + b[2:2 + n]
        last, b = (t, n), b[2 + n:]
    return out


class Phone:
    def __init__(self, box):
        self.box = box
        self.key = Ed25519PrivateKey.generate()
        self.id = b"%08X-1234-4234-8234-123456789ABC" % R.randrange(2**32)
        self.box_secret = R.randbytes(32)
        self.box_id = BOX_ID

    def post(self, what, *items):
        return untlv(bytes.fromhex(self.box.ask(what, h(self.box_secret), h(tlv(*items)))))

    def pair(self, code=b"3939", forge=False):
        m2 = self.post("pair_setup", (6, b"\1"), (0, b"\0"))
        assert m2[6] == b"\2" and len(m2[3]) == 384 and len(m2[2]) == 16
        pub, proof, session, expected = srp_client(m2[2], m2[3], code)
        m4 = self.post("pair_setup", (6, b"\3"), (3, pub), (4, proof))
        if code != b"3939":
            return m4 == {6: b"\4", 7: b"\2"}
        assert m4 == {6: b"\4", 4: expected}, "the box must prove that it knows the code"
        seal = hkdf(session, "Pair-Setup-Encrypt-Salt", "Pair-Setup-Encrypt-Info")
        ours = self.key.public_key().public_bytes(*RAW)
        text = hkdf(session, "Pair-Setup-Controller-Sign-Salt", "Pair-Setup-Controller-Sign-Info") + self.id + ours
        sig = self.key.sign(text + b"!" * forge)
        inner = ChaCha20Poly1305(seal).encrypt(b"\0\0\0\0PS-Msg05", tlv((1, self.id), (3, ours), (10, sig)), None)
        m6 = self.post("pair_setup", (6, b"\5"), (5, inner))
        if forge:
            return m6 == {6: b"\6", 7: b"\2"}
        assert m6[6] == b"\6"
        box = untlv(ChaCha20Poly1305(seal).decrypt(b"\0\0\0\0PS-Msg06", m6[5], None))
        self.box_id = self.box_id or box[1]  # if it wasn't known, this is it
        assert box[1] == self.box_id
        text = hkdf(session, "Pair-Setup-Accessory-Sign-Salt", "Pair-Setup-Accessory-Sign-Info") + self.box_id + box[3]
        Ed25519PublicKey.from_public_bytes(box[3]).verify(box[10], text)
        self.box_key = Ed25519PublicKey.from_public_bytes(box[3])
        return True

    def verify(self, forge=False):
        eph = X25519PrivateKey.generate()
        ours = eph.public_key().public_bytes(*RAW)
        m2 = self.post("pair_verify", (6, b"\1"), (3, ours))
        shared = eph.exchange(X25519PublicKey.from_public_bytes(m2[3]))
        seal = hkdf(shared, "Pair-Verify-Encrypt-Salt", "Pair-Verify-Encrypt-Info")
        box = untlv(ChaCha20Poly1305(seal).decrypt(b"\0\0\0\0PV-Msg02", m2[5], None))
        assert box[1] == self.box_id
        if hasattr(self, "box_key"):
            self.box_key.verify(box[10], m2[3] + self.box_id + ours)
        sig = self.key.sign(ours + self.id + m2[3] + b"!" * forge)
        inner = ChaCha20Poly1305(seal).encrypt(b"\0\0\0\0PV-Msg03", tlv((1, self.id), (10, sig)), None)
        return self.post("pair_verify", (6, b"\3"), (5, inner)) == {6: b"\4"}


def check_phone(box):
    for _ in range(5):
        box.ask("pair_reset")
        phone, stranger = Phone(box), Phone(box)
        stranger.box_secret = phone.box_secret
        assert phone.post("pair_setup", (6, b"\3"), (3, b"x"), (4, b"y")) == {6: b"\4", 7: b"\2"}, "steps out of order"
        assert phone.post("pair_setup", (6, b"\5"), (5, bytes(40))) == {6: b"\6", 7: b"\2"}
        assert phone.post("pair_verify", (6, b"\3"), (5, bytes(40))) == {6: b"\4", 7: b"\2"}
        assert phone.post("pair_verify", (6, b"\1"), (3, bytes(32))) == {6: b"\1", 7: b"\2"}, "a key that gives no secret"
        assert phone.post("pair_verify", (6, b"\1")) == {6: b"\2", 7: b"\2"}
        assert phone.pair(code=b"1234"), "a wrong code must be refused"
        assert phone.pair(forge=True), "a forged signature must be refused"
        assert not phone.verify(), "not paired yet"
        assert phone.pair() and phone.verify()
        assert not phone.verify(forge=True)
        assert not stranger.verify()
        assert stranger.pair() and phone.verify() and stranger.verify(), "both phones are remembered"


# --- Our code only ---

def check_ours(ask):
    known = {  # from LIVI's file of known answers, which it took from the program it was before
        ("ctr", "01" * 16, "02" * 16, h(b"a signature of some length here")):
            "76f6679a1ec754e4029b30579257e2794ce0e84294f7f092a0b12643958912",
        ("touch", "101", "719", "1", "3", "4", "0"): "00016500cf02010003000400",
        ("knob", "1", "0", "0", "-200", "4", "-1"): "018104ff",
        ("features",): "0x44540380,0x61",
    }
    for question, expected in known.items():
        assert ask.ask(*question) == expected, question

    # auth-setup: decrypt the signature like a phone, and see that the right digest went to the chip
    cert = bytes(i % 251 for i in range(908))
    for major, digest in ((2, hashlib.sha1), (3, hashlib.sha256)):
        eph = X25519PrivateKey.generate()
        ours = eph.public_key().public_bytes(*RAW)
        result, answer = ask.ask("auth_setup", str(major), h(b"\1" + ours)).split()
        answer = bytes.fromhex(answer)
        assert result == "0" and answer[32:36] == struct.pack(">I", 908) and answer[36:944] == cert
        shared = eph.exchange(X25519PublicKey.from_public_bytes(answer[:32]))
        key, iv = (hashlib.sha1(label + shared).digest()[:16] for label in (b"AES-KEY", b"AES-IV"))
        want = digest(answer[:32] + ours).digest()[::-1]
        sig = Cipher(algorithms.AES(key), modes.CTR(iv)).decryptor().update(answer[948:])
        assert sig == want and answer[944:948] == struct.pack(">I", len(want))
    assert ask.ask("auth_setup", "2", h(b"\2" + bytes(32))) == "1"
    assert ask.ask("auth_setup", "2", h(b"\1" + bytes(31))) == "1"
    assert ask.ask("auth_setup", "2", h(b"\1" + bytes(32))) == "1", "a key that gives no secret"
    assert ask.ask("auth_setup", "-1", h(b"\1" + b"\7" * 32)) == "2", "no chip"

    # what is kept in files
    first = ask.ask("identity")
    assert first.startswith("1 ") and ask.ask("identity") == first
    folder = ask.dir.name
    assert os.stat(f"{folder}/identity").st_mode & 0o777 == 0o600 and os.stat(f"{folder}/phones").st_mode & 0o777 == 0o600
    with open(f"{folder}/identity", "w") as f:
        f.write("damaged\n")
    second = ask.ask("identity")
    assert second.startswith("1 ") and second != first and ask.ask("identity") == second
    assert ask.ask("phone_save", "A", "01" * 32) == ask.ask("phone_save", "B", "02" * 32) == "1"
    assert ask.ask("phone_save", "A", "03" * 32) == "1"
    assert ask.ask("phone_find", "A") == "03" * 32 and ask.ask("phone_find", "B") == "02" * 32
    assert ask.ask("phone_find", "C") == "" and ask.ask("phone_save", "x" * 65, "01" * 32) == "0"

    # LIVI takes a senseless length for 0, and then the body for the next request
    for length in (b"x", b"-1", b"9" * 30):
        assert ask.ask("rtsp", h(b"POST / RTSP/1.0\r\nContent-Length: " + length + b"\r\n\r\nabc"), "200", ".") == "refused", length

    # a small file that would unfold into 10^9 values
    objects = [b"\xaa" + bytes([i + 1] * 10) for i in range(9)] + [b"\x09"]
    b = b"bplist00"
    table = b""
    for o in objects:
        table += bytes([len(b)])
        b += o
    b += table + struct.pack(">6xBBQQQ", 1, 1, len(objects), 0, len(b))
    assert ask.ask("plist", h(b)) == "refused"


SUITES = [(tlv_enc, 3), (tlv_dec, 3), (plist, 6), (rtsp, 5), (info, 3), (seals, 1), (opens, 2), (sealed, 2),
          (signature, 2), (numbers, 6), (srp, .2), (link, 6), (session, 3), (mdns, 5),
          (video, 3), (rtp, 6)]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("ask")
    p.add_argument("reference", nargs="?")
    p.add_argument("--seed", type=int, default=random.SystemRandom().randrange(10**9))
    p.add_argument("--rounds", type=int, default=100)
    args = p.parse_args()
    R.seed(args.seed)
    print(f"seed {args.seed}")

    ours = Program(args.ask)
    check_phone(ours)
    print("a simulated iPhone pairs with our code: ok")
    check_ours(ours)
    print("our code alone: ok")
    livi = Program(args.reference) if args.reference else None
    if livi:
        check_phone(livi)
        print("the same simulated iPhone pairs with LIVI: ok")
    failed = 0
    for suite, weight in SUITES:
        count, different, refused, stuck, odd, start = int(args.rounds * weight), 0, 0, 0, 0, time.monotonic()
        for _ in range(count):
            question = suite()
            answer = ours.ask(*question)
            if answer is None:
                sys.exit(f"our code gave no answer in time to: {' '.join(question)}")
            refused += "refused" in answer or answer.startswith("failed")
            theirs = livi.ask(*question) if livi else answer
            # Some damaged property lists unfold without end. We refuse them, LIVI never finishes.
            if theirs is None and suite is plist and answer == "refused":
                stuck += 1
            elif theirs != answer and suite is plist and (
                    no_width(question) if answer == "refused" else odd_names(answer, str(theirs))):
                odd += 1
            elif theirs != answer:
                different += 1
                if different <= 2:
                    print(f"DIFFERENT {' '.join(question)[:1500]}\n  ours {answer[:1500]}\n  LIVI {str(theirs)[:1500]}")
        failed += different
        print(f"{suite.__name__}: {count} questions in {time.monotonic() - start:.1f} s, {refused} refused" + (f", {different} answers differ from LIVI's" if livi else "")
              + (f", {stuck} where LIVI got stuck" if stuck else "")
              + (f", {odd} that LIVI reads more loosely" if odd else ""), flush=True)
    ours.p.stdin.close()
    if ours.p.wait():
        ours.log.seek(0)
        sys.exit(ours.log.read().decode()[-3000:])
    print("FAILED" if failed else "all ok")
    sys.exit(bool(failed))


if __name__ == "__main__":
    main()
