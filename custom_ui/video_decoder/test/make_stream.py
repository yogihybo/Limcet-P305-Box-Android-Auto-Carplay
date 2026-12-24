#!/usr/bin/env python3
"""Writes a small valid H.264 stream with random reference commands.

    make_stream.py SEED OUT.h264

48x32 pixels. The first picture is uncompressed, the others repeat what came before, so all that
matters is in the headers: long-term references, resets, skipped frame numbers and the three
kinds of picture order count."""
import random
import sys

W, H = 3, 2


class Bits:
    def __init__(self):
        self.b = []

    def u(self, n, v):
        self.b += [(v >> i) & 1 for i in range(n - 1, -1, -1)]

    def ue(self, v):
        n = (v + 1).bit_length()
        self.u(2 * n - 1, v + 1)

    def se(self, v):
        self.ue(2 * v - 1 if v > 0 else -2 * v)

    def nal(self, head):
        self.b.append(1)
        while len(self.b) % 8:
            self.b.append(0)
        raw = bytes(int("".join(map(str, self.b[i:i + 8])), 2) for i in range(0, len(self.b), 8))
        out, zeros = bytearray(), 0
        for x in raw:
            if zeros >= 2 and x <= 3:
                out.append(3)
                zeros = 0
            zeros = zeros + 1 if x == 0 else 0
            out.append(x)
        return b"\0\0\0\1" + bytes([head]) + bytes(out)


def main():
    rnd = random.Random(int(sys.argv[1]))
    poc_type, max_refs, log2_fn = rnd.choice([0, 1, 2]), rnd.randint(1, 5), rnd.choice([4, 5, 8])
    max_long = min(3, max_refs)
    gaps, max_fn = rnd.random() < .5, 1 << log2_fn
    bottom = rnd.random() < .5 and poc_type != 2
    s = Bits()
    s.u(8, 66); s.u(8, 0); s.u(8, 30); s.ue(0); s.ue(log2_fn - 4); s.ue(poc_type)
    if poc_type == 0:
        s.ue(2)
    elif poc_type == 1:
        s.u(1, 0); s.se(-1); s.se(1); s.ue(2); s.se(2); s.se(4)
    s.ue(max_refs); s.u(1, gaps); s.ue(W - 1); s.ue(H - 1); s.u(1, 1); s.u(1, 1); s.u(1, 0); s.u(1, 0)
    p = Bits()
    p.ue(0); p.ue(0); p.u(1, 0); p.u(1, bottom); p.ue(0); p.ue(0); p.ue(0); p.u(1, 0); p.u(2, 0)
    p.se(0); p.se(0); p.se(0); p.u(1, 1); p.u(1, 0); p.u(1, 0)
    out = s.nal(0x67) + p.nal(0x68)

    short, long_ = [], {}  # frame numbers, oldest first; index -> True
    fn = prev_ref = 0
    lsb, idr_id = 0, 0
    prev_was_ref = True
    for n in range(80):
        idr = n == 0 or rnd.random() < .04
        ref = idr or rnd.random() < .75
        if idr:
            fn, lsb, idr_id = 0, 0, (idr_id + 1) % 4
            short, long_ = [], {}
        else:
            lsb = (lsb + 2) % 64
            fn = (prev_ref + 1) % max_fn
            if gaps and rnd.random() < .1 and prev_was_ref:
                skip = rnd.randint(1, 3)
                for _ in range(skip):
                    while len(short) + len(long_) >= max_refs and short:
                        short.pop(0)
                    if len(short) + len(long_) < max_refs:
                        short.append(fn)
                    prev_ref = fn
                    fn = (fn + 1) % max_fn
            # Two unreferenced pictures in a row can't be told apart with these two kinds.
            if (not short and not long_) or (poc_type and not prev_was_ref):
                ref = True
        prev_was_ref = ref
        x = Bits()
        x.ue(0); x.ue(7 if idr else 5); x.ue(0); x.u(log2_fn, fn)
        if idr:
            x.ue(idr_id)
        if poc_type == 0:
            x.u(6, lsb)
            if bottom:
                x.se(rnd.randint(-1, 1))
        elif poc_type == 1:
            x.se(0)
            if bottom:
                x.se(rnd.randint(-1, 1))
        if not idr:
            x.u(1, 0)
            x.u(1, 0)
        reset = False
        if ref and idr:
            lt = rnd.random() < .3
            x.u(1, 0); x.u(1, lt)
            if lt:
                long_[0] = True
            else:
                short.append(0)
        elif ref:
            ops, cur_long = [], None
            full = len(short) + len(long_) >= max_refs
            # A window full of long-term pictures can't slide, so commands must make room.
            if rnd.random() < .35 or (full and not short):
                num = lambda f: f - max_fn if f > fn else f
                if rnd.random() < .12:
                    ops.append((5,)); reset = True
                    short, long_ = [], {}
                else:
                    if short and rnd.random() < .5:
                        f = short.pop(rnd.randrange(len(short)))
                        i = rnd.randrange(max_long)
                        if rnd.random() < .5 and max_refs > 1:
                            ops += [(4, max_long), (3, fn - num(f) - 1, i)]
                            long_[i] = True
                        else:
                            ops.append((1, fn - num(f) - 1))
                    if long_ and rnd.random() < .3:
                        i = rnd.choice(list(long_))
                        ops.append((2, i)); del long_[i]
                    if rnd.random() < .2 and max_refs > 1:
                        i = rnd.randrange(max_long)
                        ops += [(4, max_long), (6, i)] if not any(o[0] == 4 for o in ops) else [(6, i)]
                        long_.pop(i, None)
                        cur_long = i
                    while len(short) + len(long_) >= max_refs:
                        if short:
                            ops.insert(-1 if cur_long is not None else len(ops),
                                       (1, fn - num(short.pop(0)) - 1))
                        else:
                            i = next(iter(long_)); del long_[i]
                            ops.insert(-1 if cur_long is not None else len(ops), (2, i))
                x.u(1, 1)
                for o in ops:
                    for v in o:
                        x.ue(v)
                x.ue(0)
            else:
                x.u(1, 0)
                if full:
                    short.pop(0)
            if cur_long is None:
                short.append(0 if reset else fn)
            else:
                long_[cur_long] = True
        if ref:
            prev_ref = 0 if reset else fn
            if reset:
                lsb = 0
        x.se(0); x.ue(1)
        if idr:
            for _ in range(W * H):
                x.ue(25)
                while len(x.b) % 8:
                    x.b.append(0)
                x.b += [0, 1, 1, 0, 1, 0, 0, 1] * 384
        else:
            x.ue(W * H)
        out += x.nal((3 if ref else 0) << 5 | (5 if idr else 1))
    open(sys.argv[2], "wb").write(out)


main()
