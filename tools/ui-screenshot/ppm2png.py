#!/usr/bin/env python3
"""ppm2png.py IN.ppm OUT.png: write a P6 picture as a PNG, with nothing but Python itself."""
import struct
import sys
import zlib

data = open(sys.argv[1], "rb").read()
magic, size, _, pixels = data.split(b"\n", 3)
assert magic == b"P6"
width, height = map(int, size.split())
row = width * 3
raw = b"".join(b"\0" + pixels[y * row:(y + 1) * row] for y in range(height))


def chunk(name, body):
    return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))


with open(sys.argv[2], "wb") as out:
    out.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">2I5B", width, height, 8, 2, 0, 0, 0))
              + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))
