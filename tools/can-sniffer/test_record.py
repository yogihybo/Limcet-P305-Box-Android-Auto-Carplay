"""Checks the PC side with the ring that test_recorder.c left behind."""
import sys

import can_record as rec
import can_report as rep

SENT = 5000
raw = open(sys.argv[1], "rb").read()
skipped, parts = rec.ranges(SENT - 3000, SENT)
assert skipped == 0 and [n for _, n in parts] == [3 * 1024 + 512 - (SENT - 3000), SENT - rec.FRAMES], parts
frames = [rec.parse_frame(raw[(s + i) * 16:(s + i) * 16 + 16]) for s, n in parts for i in range(n)]
for i, f in enumerate(frames, SENT - 3000):
    if i % 3:
        assert (f["bus"], f["id"], f["data"]) == (1, "0B4", (i.to_bytes(4, "little") + (~i & 0xFFFFFFFF).to_bytes(4, "little")).hex().upper()), (i, f)
    else:
        assert (f["bus"], f["id"], f["data"]) == (2, "18DAF110", i.to_bytes(4, "little").hex().upper()), (i, f)
assert rec.ranges(0, 10000)[0] == 10000 - (rec.FRAMES - 512)
assert rec.ranges(5, 5) == (0, [])
assert rep.guess("0B4", bytes([0, 0, 0, 0, 0, 0x17, 0x70, 0])) == 60.0
assert rep.guess("0B4", b"\0") is None
print("PC side: ok")
