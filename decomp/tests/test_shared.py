"""Can shared.py be fooled? One call in every function it relies on is sent somewhere else.

    python decomp/tests/test_shared.py       # about a minute

Two wrong places are tried for each call: the judge, which is nothing like the function that belongs there, and
another library function of another size. shared.py has to turn down every one of them. It also has to notice when
the three string functions with a written-out npos (see test_append.py) call something else.
"""
import collections
import csv
import os
import pathlib
import struct
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "decomp/tools"))
JUDGE, NPOS, PARTS = 0x5D0E00, {0x409F40, 0x425A10, 0x428BD0}, 4


def tables():
    """The rows of functions.csv by address, and the addresses in shared.csv."""
    rows = {int(r["address"], 16): r for r in csv.DictReader((ROOT / "decomp/functions.csv").open(encoding="utf-8"))}
    copies = {int(r["address"], 16) for r in csv.DictReader((ROOT / "decomp/shared.csv").open(encoding="utf-8"))}
    return rows, copies


def part(number):
    """Each function takes its turn in one part. The call is another one in each part, too."""
    import shared
    rows, copies = tables()
    wanted = {a for a, r in rows.items() if r["scope"] in ("shared", "initializer") and (r["status"] == "unknown" or r["proof"].startswith("shared.py"))}
    orders = shared.compile_orders()
    m = orders[0]
    sizes = sorted((a, int(rows[a]["size"])) for a in copies)
    checked = sorted(copies | {a for a in m.found if not m.compare(a)[0]})
    truth, spots = m.original, {}
    for k, a in enumerate(checked):
        if k % PARTS != number and a not in NPOS:
            continue
        calls = [i for i in m.md.disasm(truth(a, int(rows[a]["size"])), a) if i.mnemonic == "call" and i.bytes[0] == 0xE8]
        if not calls:
            continue
        i = calls[(k // PARTS) % len(calls)]
        right = int(i.op_str, 16)
        size = int(rows[right]["size"]) if right in rows else 0
        other = next(x for x, n in sizes[k % len(sizes):] + sizes if n != size)
        spots[a] = i.address, right, JUDGE if number % 2 and right != JUDGE else other

    def changed(address, size):
        """Stands in for Matcher.original: the same bytes with the wrong calls in them."""
        data = bytearray(truth(address, size))
        if address in spots and spots[address][0] + 5 <= address + size:
            struct.pack_into("<i", data, spots[address][0] - address + 1, spots[address][2] - spots[address][0] - 5)
        return bytes(data)
    m.original = changed
    proven, why, loose, by_step, _ = shared.prove(wanted, orders)
    doubted = {x for x, *_ in loose}
    fooled = [a for a in spots if a in proven or a in m.found and a not in doubted and not m.compare(a)[0]]
    print(f"part {number}: {len(spots)} wrong calls, {len(fooled)} accepted")
    for a in fooled:
        print(f"  {a:08x} {rows[a]['name'][:80]}: {spots[a][0]:08x} calls {spots[a][2]:08x} instead of {spots[a][1]:08x}")
    return int(bool(fooled) or not NPOS <= spots.keys())


def main():
    """Runs the parts side by side, or the one named on the command line.
    Returns 1 when a wrong call was accepted, else 0."""
    if len(sys.argv) > 1:
        return part(int(sys.argv[1]))
    runs = [subprocess.Popen([sys.executable, "-B", __file__, str(k)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                             env=dict(os.environ, GC_MATCH=f"{os.environ.get('GC_MATCH', 'shared')}{k}")) for k in range(PARTS)]
    print("".join(r.communicate()[0] for r in runs), end="")
    codes = collections.Counter(r.returncode for r in runs)
    print("shared.py cannot be fooled by them" if set(codes) == {0} else "FAILED")
    return int(set(codes) != {0})


if __name__ == "__main__":
    raise SystemExit(main())
