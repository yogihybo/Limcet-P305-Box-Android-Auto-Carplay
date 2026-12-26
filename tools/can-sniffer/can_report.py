#!/usr/bin/env python3
"""Sum up a recording from can_record.py: every message ID, how often it comes, and what changed.

    python3 can_report.py drive.csv            # all IDs, and guesses for the useful ones
    python3 can_report.py drive.csv --id 0B4   # one ID over time, with your notes
"""
import argparse
import collections
import csv

# Where other Toyotas keep these. Guesses for the Prado until they match the notes.
GUESSES = {
    "0AA": ("wheel speeds, km/h", lambda d: [round((d[i] << 8 | d[i + 1]) / 100 - 67.67, 1) for i in (0, 2, 4, 6)]),
    "0B4": ("speed, km/h", lambda d: round((d[5] << 8 | d[6]) / 100, 1)),
    "1C4": ("engine speed, rpm", lambda d: round((d[0] << 8 | d[1]) * 0.78125)),
    "2C4": ("engine speed, rpm", lambda d: round((d[0] << 8 | d[1]) * 0.78125)),
}
KNOWN = {"025": "steering angle", "1D0": "used by the factory firmware, gear or reverse",
         "396": "parking sensors", "622": "lights, body",
         "127": "guess: gear", "3BC": "guess: gear", "611": "guess: odometer, units", "614": "guess: indicators",
         "620": "guess: doors, belts, parking brake"}


def load(path):
    frames, notes = collections.defaultdict(list), []
    with open(path, newline="") as f:
        for r in csv.DictReader(f):
            if r["note"]:
                notes.append((float(r["seconds"]), r["note"]))
            elif not int(r["remote"]):
                frames[r["bus"], r["id"]].append((float(r["seconds"]), bytes.fromhex(r["data"])))
    return frames, notes


def changing(rows):
    size = min(len(d) for _, d in rows)
    return "".join("*" if len({d[i] for _, d in rows}) > 1 else "." for i in range(size))


def guess(ident, data):
    try:
        return GUESSES[ident][1](data)
    except (KeyError, IndexError):
        return None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("file")
    ap.add_argument("--id")
    args = ap.parse_args()
    frames, notes = load(args.file)

    if args.id:
        for (bus, ident), rows in sorted(frames.items()):
            if ident != args.id.upper().zfill(3):
                continue
            events = [(t, "note", n) for t, n in notes]
            last = None
            for t, d in rows:
                if d != last:
                    value = guess(ident, d)
                    events.append((t, "data", d.hex(" ").upper() + (f"   {value}" if value is not None else "")))
                last = d
            print(f"bus {bus}, ID {ident}: changes only")
            for t, kind, text in sorted(events):
                print(f"{t:9.3f}  {'--- ' + text if kind == 'note' else text}")
        return

    print("bus  id        count   per s  changing  last data                meaning")
    for (bus, ident), rows in sorted(frames.items()):
        span = rows[-1][0] - rows[0][0]
        rate = f"{(len(rows) - 1) / span:7.1f}" if span else "      -"
        what = KNOWN.get(ident, "")
        if ident in GUESSES:
            what = f"guess: {GUESSES[ident][0]}: {guess(ident, rows[-1][1])}"
        print(f"{bus:>3}  {ident:<8} {len(rows):>6} {rate}  {changing(rows):<8}  {rows[-1][1].hex(' ').upper():<23}  {what}")
    print(f"\n{len(frames)} IDs, {sum(map(len, frames.values()))} messages, {len(notes)} notes")


if __name__ == "__main__":
    main()
