"""How far each function that does not match is from the original, furthest first.

    python decomp/tools/drafts.py            # half a minute
    python decomp/tools/drafts.py difficulty # only files whose name contains this

Counts the lines that differ between the two listings, with stack slots and
unknown addresses evened out. The work list for proving drafts.
"""
import contextlib
import csv
import io
import re
import sys

import match
from image import ROOT


def main():
    """Prints the counts of three groups, then each function whose instructions differ, furthest first."""
    only = sys.argv[1] if len(sys.argv) > 1 else ""
    table = {int(r["address"], 16): r for r in csv.DictReader((ROOT / "decomp/functions.csv").open(encoding="utf-8"))}
    where = {}
    for f in (ROOT / "decomp/src").glob("*.cpp"):
        for a in re.findall(r"// FUNCTION: GC471 0x([0-9a-fA-F]{8})", f.read_text(encoding="utf-8")):
            where[int(a, 16)] = f.name
    m, rows = match.Matcher(), []
    for a, (name, _, symbol, _) in m.found.items():
        if table[a]["status"] != "drafted" or not symbol or only not in where[a]:
            continue
        problems, code, _ = m.compare(a)
        slots = m.slots(a) is not None and not [p for p in problems if "bytes differ" not in p]
        text = io.StringIO()
        with contextlib.redirect_stdout(text):
            m.show(a)
        lines = sum(x[:1] in "+-" and x[:3] not in ("---", "+++") for x in text.getvalue().splitlines() if x)
        count = sum(1 for _ in m.md.disasm(bytes(code), a))
        rows.append((lines, a, name, int(table[a]["size"]), count, slots, where[a]))
    groups = {"only stack slots or nothing": [r for r in rows if r[5] or not r[0]]}
    rest = [r for r in rows if not r[5] and r[0]]
    groups["up to a quarter of the lines"] = [r for r in rest if r[0] <= r[4] / 2]
    groups["more"] = [r for r in rest if r[0] > r[4] / 2]
    for name, group in groups.items():
        print(f"{name}: {len(group)} functions, {sum(r[3] for r in group)} bytes")
    for lines, a, name, size, count, slots, file in sorted(rest, reverse=True):
        print(f"{a:08x} {size:6} bytes {count:5} instructions {lines:5} lines differ  {file:16} {name}")


if __name__ == "__main__":
    main()
