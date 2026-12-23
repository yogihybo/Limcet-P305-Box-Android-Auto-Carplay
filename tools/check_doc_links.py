#!/usr/bin/env python3
"""Check that relative links and anchors in the tracked Markdown files resolve.

Usage: tools/check_doc_links.py      (exits 1 if anything is broken)
"""
import os
import re
import subprocess
import sys
from urllib.parse import unquote

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SKIP = ("third_party/", "firmware_dumps/", "tools/bluetoothctl/src/")


def anchors(path):
    """GitHub-style heading anchors, plus explicit HTML ids."""
    out, seen, fence = set(), {}, False
    text = open(path, encoding="utf-8").read()
    for line in text.splitlines():
        if line.lstrip().startswith("```"):
            fence = not fence
        m = None if fence else re.match(r"#{1,6}\s+(.*)", line)
        if m:
            t = re.sub(r"\[([^]]*)\]\([^)]*\)", r"\1", m[1].strip().rstrip("#").strip())
            t = re.sub(r"[^\w\- ]", "", t.lower()).replace(" ", "-")
            n = seen.get(t, 0)
            seen[t] = n + 1
            out.add(f"{t}-{n}" if n else t)
    out.update(re.findall(r'(?:id|name)="([^"]+)"', text))
    return out


def main():
    files = subprocess.run(["git", "ls-files", "-z", "*.md"], cwd=ROOT, check=True,
                           capture_output=True, text=True).stdout.split("\0")[:-1]
    cache, bad, count = {}, 0, 0
    for f in files:
        full = os.path.join(ROOT, f)
        if any(s in f for s in SKIP) or not os.path.isfile(full):
            continue
        text = re.sub(r"```.*?```", "", open(full, encoding="utf-8").read(), flags=re.S)
        for target in re.findall(r"\]\(<?([^)\s>]+)", text):
            if re.match(r"[a-zA-Z][a-zA-Z+.-]*:", target):
                if not target.startswith("file:"):
                    continue
            count += 1
            path, _, anchor = target.partition("#")
            dest = os.path.normpath(os.path.join(os.path.dirname(full), unquote(path))) if path else full
            ok = os.path.exists(dest)
            if ok and anchor and dest.endswith(".md"):
                ok = anchor in cache.setdefault(dest, anchors(dest))
            if not ok:
                bad += 1
                print(f"{f}: {target}")
    print(f"{count} links checked, {bad} broken")
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())
