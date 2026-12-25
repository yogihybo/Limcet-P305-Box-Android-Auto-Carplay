#!/usr/bin/env python3
"""Shows what used the processor, from a development image's recording.

    tools/cpu-report.py boot-log/1/cpu.log [MINIMUM_PERCENT]
"""
import re
import sys

limit = float(sys.argv[2]) if len(sys.argv) > 2 else 5
samples = []
for line in open(sys.argv[1], errors="replace"):
    if re.fullmatch(r"\d+\.\d+ \d+\.\d+\s*", line):
        samples.append({"t": float(line.split()[0]), "p": {}, "tty": {}})
    elif not samples:
        continue
    elif line.startswith("cpu "):
        samples[-1]["cpu"] = [int(x) for x in line.split()[1:9]]
    elif m := re.match(r"(\d+) \((.*)\) \S (.*)", line):
        f = m[3].split()
        # field 22, the start time, tells a reused process number apart; kernel threads change their names
        samples[-1]["p"][m[1], f[18]] = (int(f[10]) + int(f[11]), m[2])
    elif m := re.match(r"(\d+): .*?tx:(\d+) rx:(\d+)", line):
        samples[-1]["tty"].setdefault(m[1], (int(m[2]), int(m[3])))

print("seconds  busy  programs at %g%% or more" % limit)
for a, b in zip(samples, samples[1:]):
    if "cpu" not in a or "cpu" not in b:
        continue
    d = [y - x for x, y in zip(a["cpu"], b["cpu"])]
    total = sum(d) or 1
    use = sorted(((v - a["p"].get(k, (0,))[0]) * 100 / total, name) for k, (v, name) in b["p"].items())
    names = ", ".join("%s %.0f" % (n, u) for u, n in reversed(use) if u >= limit)
    print("%7.0f  %3.0f%%  %s" % (b["t"], 100 - (d[3] + d[4]) * 100 / total, names))
for k, (tx, rx) in (samples[-1]["tty"] if samples else {}).items():
    print("serial port %s: sent %d, received %d characters" % (k, tx, rx))
