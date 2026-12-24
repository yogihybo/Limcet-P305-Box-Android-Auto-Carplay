#!/usr/bin/env python3
"""Feeds H.264 files, one picture per message like a phone, to a video-decoder made for the PC.

    play.py VIDEO_DECODER FILE.h264..."""
import re
import socket
import struct
import subprocess
import sys


def pieces(data):
    """Splits a file into pictures; headers go with the picture after them."""
    nals = [m.start() for m in re.finditer(rb"\x00?\x00\x00\x01", data)] + [len(data)]
    out, cur, has_picture = [], b"", False
    for a, b in zip(nals, nals[1:]):
        nal = data[a:b]
        body = nal.split(b"\0\0\1", 1)[1]
        kind = body[0] & 31 if body else 0
        first = kind not in (1, 5) or (len(body) > 1 and body[1] & 0x80)  # first_mb_in_slice is 0
        if has_picture and first:
            out.append(cur)
            cur, has_picture = b"", False
        cur += nal
        has_picture |= kind in (1, 5)
    return out + [cur]


def main():
    bad = 0
    for f in sys.argv[2:]:
        ours, theirs = socket.socketpair()
        ours.settimeout(20)
        p = subprocess.Popen([sys.argv[1]], stdin=theirs, stdout=subprocess.DEVNULL,
                             stderr=subprocess.PIPE)
        theirs.close()
        answers, sent = [], 0
        try:
            answers.append(ours.recv(1))
            for i, piece in enumerate(pieces(open(f, "rb").read())):
                if i % 50 == 20:
                    ours.sendall(struct.pack("=II", 3, 0))
                if i % 50 == 25:
                    ours.sendall(struct.pack("=II", 2, 0))
                ours.sendall(struct.pack("=II", 1, len(piece)) + piece)
                sent += 1
                answers.append(ours.recv(1))
        except OSError as e:
            answers.append(str(e).encode())
        ours.close()
        text = p.stderr.read().decode(errors="replace")
        code = p.wait()
        failed = sum(a not in (b"\1", b"\2") for a in answers)
        ok = code == 0 and not failed and "ERROR" not in text and "runtime error" not in text
        bad += not ok
        if not ok or len(sys.argv) < 8:
            print("ok  " if ok else "FAIL", f.split("/")[-1], "%d sent, %d shown, %d failed," % (
                sent, answers.count(b"\2"), failed), "exit", code, "|", text.strip()[-600:])
    print("%d files, %d bad" % (len(sys.argv) - 2, bad))
    sys.exit(bad > 0)


main()
