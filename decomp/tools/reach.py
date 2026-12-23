"""Which functions the original can ever reach, from its entry point and its startup functions.

    python decomp/tools/reach.py             # about 10 seconds, checks the area "dead" of areas.csv
    python decomp/tools/reach.py 619150      # who leads to a function

Follows calls, jumps, addresses in code, tables of code addresses (virtual tables, scripts filled in by startup
functions) and cleanup code. An address made up at run time would be missed, so "not reachable" needs this check:
no proven function may come out unreachable.
"""
import bisect
import collections
import csv
import json
import re
import struct
import sys

from capstone import CS_ARCH_X86, CS_MODE_32, Cs
from image import BASE, RDATA, ROOT, Image, in_text

STARTUP = (0x6AD000, 0x6AE800)         # the runtime's lists of functions to call at the start and end


def leads(image, md, spans, starts, a):
    """Where the function at `a` can lead to: calls, addresses it takes, tables of addresses, its cleanup code."""
    end, out = spans[a], set()

    def table(v):
        """Adds the functions of a table of code addresses that begins at `v`."""
        for _ in range(4000):
            if not (RDATA[0] <= v < 0x830000 and in_text(image.u32(v))):
                break
            out.add(image.u32(v))
            v += 4
    code = image.bytes(a, min(end - a, 60000))
    for i in md.disasm(code, a):
        for x in re.findall(r"0x[0-9a-f]{6}\b", i.op_str):
            v = int(x, 16)
            if in_text(v) and not a <= v < end:
                out.add(starts[bisect.bisect_right(starts, v) - 1])
            elif RDATA[0] <= v < 0x830000:
                table(v)
    frame = re.search(rb"\x6a\xff\x68(....)\x64\xa1", code[:24], re.S)
    if frame:                               # what runs when an exception passes through
        stub = image.bytes(struct.unpack("<I", frame[1])[0], 60)
        info = struct.unpack_from("<I", stub, stub.find(b"\xb8") + 1)[0]
        if RDATA[0] <= info < 0x830000 and image.u32(info) in range(0x19930520, 0x19930523):
            for k in range(image.u32(info + 4)):
                action = image.u32(image.u32(info + 8) + 8 * k + 4)
                for i in md.disasm(image.bytes(action, 40), action) if action else []:
                    if i.mnemonic in ("call", "jmp") and i.op_str.startswith("0x"):
                        out.add(int(i.op_str, 16))
                    if i.mnemonic in ("jmp", "ret"):
                        break
    return {t for t in out if t in spans and t != a}


def main():
    """Prints who leads to the given functions, or what is never reached.
    Returns 1 when a proven function is not reachable or a "dead" one is, else 0."""
    image, md = Image(), Cs(CS_ARCH_X86, CS_MODE_32)
    md.skipdata = True
    spans = {f[0]: f[1] for f in json.loads((ROOT / "build/scan.json").read_text())["functions"]}
    starts = sorted(spans)
    graph = {a: leads(image, md, spans, starts, a) for a in spans}
    table = {int(r["address"], 16): r for r in csv.DictReader((ROOT / "decomp/functions.csv").open(encoding="utf-8"))}
    if len(sys.argv) > 1:
        for x in sys.argv[1:]:
            for a in sorted(a for a, to in graph.items() if int(x, 16) in to):
                print(f"{x} <- {a:08x} {table[a]['status']} {table[a]['name']}")
        return 0
    entry = image.pe.OPTIONAL_HEADER.AddressOfEntryPoint + BASE
    todo = [starts[bisect.bisect_right(starts, entry) - 1]] + [image.u32(a) for a in range(*STARTUP, 4) if image.u32(a) in spans]
    seen = set(todo)
    while todo:
        new = graph[todo.pop()] - seen
        seen |= new
        todo += new
    never = {a for a in table if a not in seen}
    print(f"{len(seen)} of {len(spans)} functions are reachable. Not reachable:",
          dict(collections.Counter(f"{table[a]['scope']} {table[a]['status']}" for a in never)))
    proven = [a for a in never if table[a]["status"] in ("matched", "equivalent")]
    areas = {int(r["address"], 16): r["area"] for r in csv.DictReader((ROOT / "decomp/areas.csv").open(encoding="utf-8"))}
    # 00686570 fills in the script of the movie demo when the program starts: two steps and a function that gives a variable
    # to it. Only 00619CB0 plays that script, and nothing reaches it.
    if 0x619CB0 not in never:
        raise SystemExit("the movie demo can be reached")
    wrong = [a for a, area in areas.items() if area == "dead" and a not in never | {0x618FF0, 0x619000, 0x619EE0}]
    print(f"proven but not reachable: {len(proven)}; dead in areas.csv but reachable: {len(wrong)} {[f'{a:08x}' for a in wrong[:9]]}")
    return int(bool(proven or wrong))


if __name__ == "__main__":
    raise SystemExit(main())
