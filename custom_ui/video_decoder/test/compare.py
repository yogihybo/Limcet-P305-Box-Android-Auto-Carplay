#!/usr/bin/env python3
"""Compares ../h264.c with FFmpeg: slice headers, and the reference pictures after each picture.

    compare.py H264_DUMP FFMPEG FILE.h264..."""
import re
import subprocess
import sys

MARKING = ("no_output_of_prior_pics_flag", "long_term_reference_flag",
           "adaptive_ref_pic_marking_mode_flag", "memory_management_control_operation",
           "difference_of_pic_nums_minus1", "long_term_pic_num", "long_term_frame_idx",
           "max_long_term_frame_idx_plus1")


def run(*a):
    r = subprocess.run(a, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    return r.stdout.decode(errors="replace")


def dedup(seq):
    out = []
    for x in seq:
        if x and (not out or out[-1] != x):
            out.append(x)
    return out


def ours(dump, f):
    heads, states = [], []
    for line in run(dump, f).splitlines():
        m = re.match(r"PIC fn=(\d+) idr=(\d) ref=\d lsb=(\d+) marking=(\d+) .*after=(.*)", line)
        if m:
            heads.append(tuple(map(int, m.groups()[:4])))
            states.append(frozenset(m[5].split()))
        elif not re.match(r"[SP]PS 1", line):
            sys.exit("%s: %s" % (f, line))
    return heads, states


def ffmpeg_heads(ff, f):
    heads, cur = [], None
    for line in run(ff, "-v", "trace", "-i", f, "-c", "copy", "-bsf:v", "trace_headers", "-f",
                    "null", "-").splitlines():
        line = line.split("] ", 1)[-1]
        if line.startswith("Slice Header"):
            cur = {"marking": 0}
            heads.append(cur)
        m = re.match(r"\d+\s+(\w+)(?:\[\d+\])?\s+([01]+) = (-?\d+)", line)
        if m and cur is not None:
            if m[1] in MARKING:
                cur["marking"] += len(m[2])
            cur.setdefault(m[1], int(m[3]))
        elif not m and not line.startswith("Slice Header"):
            cur = None
    return [(h["frame_num"], int(h["nal_unit_type"] == 5), h.get("pic_order_cnt_lsb", 0),
             h["marking"]) for h in heads if h["first_mb_in_slice"] == 0]


def ffmpeg_states(ff, f):
    text = run(ff, "-v", "debug", "-debug", "mmco", "-threads", "1", "-i", f, "-f", "null", "-")
    text = text.split("After avformat_find_stream_info()", 1)[1]
    states, cur, kind = [], None, None
    for line in text.splitlines():
        line = line.split("] ", 1)[-1]
        if line.startswith("short term list"):
            cur, kind = set(), ""
        elif line.startswith("long term list"):
            kind = "L"
        elif cur is not None and re.match(r"\d+ fn:", line):
            m = re.match(r"(\d+) fn:(\d+) poc:(-?\d+)", line)
            cur.add("%s%s:%d" % (kind, m[1] if kind else m[2], int(m[3]) - (65536 if int(m[3]) > 32768 else 0)))
        elif cur is not None:
            states.append(frozenset(cur))
            cur = None
    return states


def first_missing(few, many):
    """The first of `few` that isn't in `many`, in the same order; None if all are."""
    rest = iter(many)
    for i, x in enumerate(few):
        if x not in rest:
            return i
    return None


def main():
    dump, ff, bad = sys.argv[1], sys.argv[2], 0
    for f in sys.argv[3:]:
        heads, states = ours(dump, f)
        fheads, fstates = ffmpeg_heads(ff, f), ffmpeg_states(ff, f)
        strip = lambda s: dedup(frozenset(e.split(":")[0] for e in x) for x in s)
        a, b = dedup(states), dedup(fstates)
        # FFmpeg also lists the steps in between while it puts in stand-ins for skipped pictures,
        # gives those another order count, and shows a reset picture's from before the reset. So
        # its list may have more states than ours, but must have all of ours in the same order.
        same = first_missing(a, b) is None
        nums = first_missing(strip(states), strip(fstates)) is None
        ok = heads == fheads and (same or nums)
        bad += not ok
        print("%s %s: %d pictures, headers %s, references %s" % (
            "ok  " if ok else "FAIL", f.split("/")[-1], len(heads),
            "same" if heads == fheads else "DIFFER",
            "same" if same else "same, except order counts" if nums else "DIFFER"))
        if not ok:
            for i, (x, y) in enumerate(zip(heads, fheads)):
                if x != y:
                    print("   picture", i, x, y); break
            i = first_missing(strip(states), strip(fstates))
            if i is not None:
                print("   state", i, sorted(strip(states)[i]), "is missing, after",
                      sorted(strip(states)[i - 1]) if i else "the start")
    sys.exit(bad > 0)


main()
