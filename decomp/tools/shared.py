"""Prove the standard library's templates and other shared functions that proven code calls.

    python decomp/tools/shared.py            # rebuild decomp/shared.csv, about 40 seconds
    python decomp/tools/shared.py --check    # fail if it is out of date

The compiler makes a copy of every template and inline function the game uses, and match.py only learns where
the original has it. Here every address in proven code is a claim: "this symbol is at that place". A claim holds
when the source names the place, when our own copy of the symbol has the same bytes there, or when the function
in Microsoft's libcmt.lib or libcpmt.lib of the same compiler has. The addresses in those bytes are claims in
turn. One that fails takes everything with it that relies on it, so nothing is taken on trust.

The range checks of the library are compiled in two ways: with an empty loop when windows.h came before the
library's header, without it when it came after (specstrings_strict.h changes __analysis_assume). The original
has both, depending on the file a copy was taken from. So both orders are compiled, and one has to fit.
"""
import argparse
import collections
import csv
import io
import re
import struct
import sys

import match
from image import ROOT, in_text
from match import RUNTIME, TEMPLATES, plain

TABLE = ROOT / "decomp/shared.csv"
# Called only by functions that are `equivalent`, whose fields do not line up, or by startup code.
SEEDS = [("??0?$map@HPAUItemPicture@@U?$less@H@std@@V?$allocator@U?$pair@$$CBHPAUItemPicture@@@std@@@3@@std@@QAE@XZ", 0x405AB0),
         ("?clear@?$vector@UHold@@V?$allocator@UHold@@@std@@@std@@QAEXXZ", 0x43CE30),
         ("?resize@?$vector@UHold@@V?$allocator@UHold@@@std@@@std@@QAEXI@Z", 0x43CDD0)]
ORDERS = {"windows": "#include <windows.h>\n",
          "library": "#include <algorithm>\n#include <deque>\n#include <list>\n#include <map>\n#include <string>\n#include <vector>\n"}

# Functions out of scope that matched code calls. Each is replaced in port/ or belongs to the engine. Anything
# else that turns up here was put into the wrong area.
BOUNDARY = {
    0x4048A0: "engine: base class for a lost display", 0x4064B0: "engine: the same, constructor", 0x406DB0: "engine: the draw list", 0x40B740: "engine: a smart pointer", 0x425EF0: "play between cabinets: always ready",
    0x576680: "hardware: whether stored data are written", 0x576A00: "hardware: notes an error", 0x576C20: "hardware: stops it",
    0x576C80: "hardware: the driver of the battery memory", 0x58D780: "network: where the cabinet stands",
}


def beyond(m, rows, area):
    """Unknown functions that matched code calls or that stand in its virtual tables: {address: who}."""
    tables, out = m.image.vtables(), {}
    for x in list(m.found):
        hard, refs = claims(m, x)
        if hard:
            continue
        for _, goal, _ in refs:
            goals = [goal]
            if goal in tables:
                goals = [m.image.u32(goal)]
                while in_text(m.image.u32(goal + 4 * len(goals))) and goal + 4 * len(goals) not in tables:
                    goals.append(m.image.u32(goal + 4 * len(goals)))
            for g in goals:
                if g in rows and rows[g]["status"] == "unknown" and rows[g]["scope"] != "initializer" and area.get(g) != "false" and g not in BOUNDARY:
                    out.setdefault(g, rows[x]["name"])
    return out


# A template that the source only declares, because the game's compiler knew that it throws nothing, and the same
# template for another pointer, which has code here.
SAME = {"?back@?$vector@PAVJudge@@V?$allocator@PAVJudge@@@std@@@std@@QAEAAPAVJudge@@XZ":
        "?back@?$vector@PAUSpriteDraw@@V?$allocator@PAUSpriteDraw@@@std@@@std@@QAEAAPAUSpriteDraw@@XZ"}


# Functions of the C library that the game has in another edition than the kit. The part of atof that puts the
# digits together multiplies two numbers with the registers the other way round, instruction by instruction the same sum.
EDITIONS = {("___strgtold12_l", 0x51BB86)}


def compile_orders():
    """Three times the whole source: as it is, windows.h first everywhere, the library first everywhere."""
    flags, out, made = match.FLAGS, match.OUT, [match.Matcher()]
    for name, text in ORDERS.items():
        header = ROOT / f"build/order-{name}.h"
        if not header.exists() or header.read_text() != text:
            header.write_text(text)
        match.FLAGS, match.OUT = f"{flags} /FI{header.as_posix()}", out.with_name(f"{out.name}-{name}")
        made.append(match.Matcher(match.FLAGS))
    match.FLAGS, match.OUT = flags, out
    return made


def bodies(m):
    """{symbol: object file that has its code} of a Matcher."""
    found = {}
    for o in {id(f[1]): f[1] for f in m.found.values()}.values():
        for s in o.functions:
            found.setdefault(s, o)
    return found


def folded(m, address):
    """The original's linker knew that npos is -1 and wrote the number where mine reads the variable. Steps are
    compared one by one then: [(symbol, where the original's step points to)], or None when they differ."""
    _, coff, symbol, _ = m.found[address]
    code, relocs = coff.code(symbol)
    code = code.rstrip(b"\xcc")
    if not any(t[0].startswith("?npos@") for _, t, _ in relocs):
        return None
    mine = list(m.md.disasm(bytes(code), address))
    theirs = [i for i in m.md.disasm(m.original(address, m.ends[address] - address), address)]
    while theirs and theirs[-1].mnemonic in ("int3", "nop"):
        theirs.pop()
    if len(mine) != len(theirs):
        return None
    order = [{i.address: k for k, i in enumerate(x)} for x in (mine, theirs)]
    places, out = {at: (t[0], how) for at, t, how in relocs}, []
    for a, b in zip(mine, theirs):
        at = next((k for k in places if a.address - address <= k < a.address - address + a.size), None)
        target, how = places.get(at, ("", 0))
        if target.startswith("?npos@"):
            if (a.mnemonic, b.mnemonic, b.op_str) != ("mov", "or", a.op_str.split(",")[0] + ", 0xffffffff"):
                return None
        elif target:
            if a.mnemonic != b.mnemonic or a.size != b.size:
                return None
            goal = struct.unpack_from("<I", b.bytes, a.size - 4)[0] + (b.address + b.size if how == 0x14 else 0)
            out.append((target, goal & 0xFFFFFFFF))
        elif a.mnemonic[0] == "j":
            if a.mnemonic != b.mnemonic or order[0].get(int(a.op_str, 16)) != order[1].get(int(b.op_str, 16)):
                return None
        elif (a.mnemonic, a.op_str) != (b.mnemonic, b.op_str):
            return None
    return out


def thrown(image, at):
    """The first type of a ThrowInfo record: what a throw statement throws."""
    kinds = image.u32(at + 12)
    first = image.u32(kinds + 4)
    return image.bytes(image.u32(first + 4) + 8, 100).split(b"\0")[0].decode()


def known(m, target, goal):
    """Data that only the library has, read in the original."""
    if not 0x6AD000 <= goal < 0x831000:         # code that does not line up points anywhere
        return False
    if t := re.match(r"__TI\d(\?A\w+@std@@)$", target):
        return thrown(m.image, goal) == "." + t[1]
    return target.startswith("?npos@") and m.image.u32(goal) == 0xFFFFFFFF


def claims(m, address):
    """(what differs in a function, [(symbol, place, whether the source names that place)] of every address in it,
    also in the code that cleans up)"""
    refs, check = [], m.check

    def noting(target, goal, *rest):
        """Stands in for Matcher.check and notes every address that is right or that nothing is known about."""
        wrong = check(target, goal, *rest)
        trust = wrong == "no known address" or target in TEMPLATES or plain(target) in RUNTIME or target in RUNTIME
        if wrong == "no known address" and (in_text(goal) or known(m, target, goal)):
            wrong = ""                          # not wrong: a claim, to be proven by itself
        if not wrong and not target.startswith(("$", "__ehhandler")):
            refs.append((target, goal, not trust))
        return wrong
    m.check = noting
    try:
        return m.compare(address)[0], refs
    finally:
        del m.check


class Library:
    """The C and C++ library that came with the compiler."""

    def __init__(self):
        """Reads the lists of symbols in both libraries of the kit."""
        self.where, self.members = {}, {}
        for name in ("libcmt.lib", "libcpmt.lib"):
            data = (match.KIT / "VC/lib" / name).read_bytes()
            count = struct.unpack_from(">I", data, 68)[0]
            places = struct.unpack_from(f">{count}I", data, 72)
            for symbol, at in zip(data[72 + 4 * count:].split(b"\0"), places):
                self.where.setdefault(symbol.decode(), (data, at))

    def member(self, symbol):
        """The object file inside a library that defines a symbol."""
        data, at = self.where[symbol]
        if (id(data), at) not in self.members:
            size = int(data[at + 48:at + 58])
            self.members[id(data), at] = match.Obj(io_path(data[at + 60:at + 60 + size]))
        return self.members[id(data), at]

    def compare(self, m, symbol, goal, coff):
        """(what differs, [(symbol, place, the object that names it)])"""
        if symbol not in coff.functions:        # assembler code does not say that it is a function
            section = next(((v, s) for n, v, s, *_ in coff.symbols.values() if n == symbol and s > 0), None)
            if not section:
                return f"{symbol} has no code in the library", []
            coff.functions[symbol] = section
            coff.within.setdefault(section[1], []).append(section[0])
        start, own = coff.functions[symbol]
        code, relocs = coff.code(symbol)
        new = bytearray(code.rstrip(b"\xcc"))
        old, refs = bytearray(m.original(goal, len(new))), []
        for at, (target, value, section, _, storage), how in relocs:
            if at + 4 > len(new):
                continue
            to = struct.unpack_from("<i", old, at)[0] - struct.unpack_from("<i", new, at)[0] + (goal + at + 4 if how == 0x14 else 0)
            to &= 0xFFFFFFFF
            old[at:at + 4] = new[at:at + 4] = b"\0\0\0\0"
            if section == own:
                if to != goal + value - start:
                    return f"+{at:x}: {target} is elsewhere", []
            elif in_text(to):
                refs.append((target, to, coff if section > 0 and storage == 3 else None))
            elif section > 0 and 0x6AD000 <= to < 0x72F000:      # its constants
                here = coff.sections[section - 1]
                want = here[0][value:value + 16]
                if not here[1] and m.image.bytes(to, len(want)) != want:
                    return f"+{at:x}: another constant, {target}", []
        return ("" if old == new else f"differs from the library's {symbol}"), refs


def io_path(data):
    """What match.Obj reads: something with read_bytes."""
    return type("Bytes", (), {"read_bytes": lambda self: data})()


def prove(wanted, orders=None):
    """{address: symbol} of the functions that are equal, {address: why not} of those that were tried,
    the claims in matched functions that do not hold, the addresses that are equal except for npos."""
    orders = orders or compile_orders()
    m, have = orders[0], [bodies(o) for o in orders]
    library, by_step, where = Library(), set(), {}
    # Names that only their own file can see: every file has its own copy.
    private = {n for o in {id(f[1]): f[1] for f in m.found.values()}.values() for n, _, s, _, kind in o.symbols.values() if s > 0 and kind == 3}
    stated, unproven = set(), {}
    support, nodes = {}, collections.deque()     # claim: what it relies on, or why it is wrong

    def ask(target, goal, coff=None, named=False):
        """Puts a claim on the list, once. `named` means that the source says where the symbol is. Returns the claim."""
        if (target, goal, coff) not in support:
            support[target, goal, coff] = None
            nodes.append((target, goal, coff))
        if named:
            stated.add((target, goal, coff))
        return target, goal, coff

    def study(target, goal, coff):
        """What a claim relies on, as a list of claims, or a text that says why it does not hold."""
        if (target, goal, coff) in stated and goal not in wanted:
            return []
        if (target, goal) in EDITIONS:
            return []
        if coff:                                # a name that only one object of the library knows
            wrong, refs = library.compare(m, target, goal, coff)
            return f"{target} at {goal:08x}: {wrong}" if wrong else [ask(*r) for r in refs]
        if not in_text(goal):
            return []
        if target.startswith("??_E") and target not in have[0]:
            return [ask("??_G" + target[4:], goal)]          # there is no array form: the same function
        if where.setdefault(target, goal) != goal and target not in private and (target, goal, coff) not in stated:
            return f"{target} is at {where[target]:08x} and at {goal:08x}"
        why, kept = "", m.found.get(goal)
        target = SAME.get(target, target)
        for found in have:
            if target not in found:
                continue
            m.found[goal] = (target, found[target], target, m.places)
            hard, refs = claims(m, goal)
            steps = folded(m, goal) if hard else None
            if steps is not None:
                by_step.add(goal)
                hard, refs = [], steps
            why = why or (hard[0] if hard else "")
            if not hard:
                why = None
                break
        if kept:
            m.found[goal] = kept
        else:
            m.found.pop(goal, None)
        if why is None:
            return [ask(t, g, None, *named) for t, g, *named in refs]
        if not why and target in library.where:
            wrong, refs = library.compare(m, target, goal, library.member(target))
            return f"{target} at {goal:08x}: {wrong}" if wrong else [ask(*r) for r in refs]
        if m.original(goal, 2) == b"\xff\x25":     # a jump to a function of Windows, by its import name
            if re.sub(r"^_(\w+?)(@\d+)?$", r"\1", target) == m.image.imports.get(struct.unpack("<I", m.original(goal + 2, 4))[0]):
                return []
        return f"{target} at {goal:08x}: {why or 'no body to compare'}"

    users = {}
    for address in sorted(m.found):
        hard, refs = claims(m, address)
        if not hard:
            users[address] = [ask(t, g, None, named) for t, g, named in refs]
    for target, goal in SEEDS:
        ask(target, goal)
    while nodes:
        claim = nodes.popleft()
        support[claim] = study(*claim)
        if isinstance(support[claim], str) and claim in stated:      # the source says where it is, that is enough for its users
            unproven[claim], support[claim] = support[claim], []
    # What relies on something wrong is not proven either.
    relied = collections.defaultdict(list)
    for claim, on in support.items():
        for x in on if isinstance(on, list) else []:
            relied[x].append(claim)
    todo = collections.deque(c for c, on in support.items() if isinstance(on, str))
    while todo:
        bad = todo.popleft()
        for claim in relied[bad]:
            if isinstance(support[claim], list):
                support[claim] = support[bad]
                todo.append(claim)
    proven, why = {}, {}
    for (target, goal, coff), on in support.items():
        if goal in wanted and not coff and not (target.startswith("??_E") and target not in have[0]):
            if (target, goal, coff) in unproven:
                why.setdefault(goal, unproven[target, goal, coff])
            elif isinstance(on, list):
                proven.setdefault(goal, target)
            else:
                why.setdefault(goal, on)
    loose = {(x, t, g, support[t, g, c]) for x, refs in users.items() for t, g, c in refs if isinstance(support[t, g, c], str)}
    return proven, {a: w for a, w in why.items() if a not in proven}, loose, by_step & proven.keys(), m


def main():
    """Writes shared.csv and prints what is left.
    Returns 1 when --check finds it out of date or something is not proven, else 0."""
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--check", action="store_true")
    p.add_argument("--why", action="store_true", help="list what could not be proven")
    a = p.parse_args()
    from functions import AREAS
    with (ROOT / "decomp/areas.csv").open(encoding="utf-8") as f:
        area = {int(r["address"], 16): r["area"] for r in csv.DictReader(f)}
    with (ROOT / "decomp/functions.csv").open(encoding="utf-8") as f:
        rows = {int(r["address"], 16): r for r in csv.DictReader(f)}
    wanted = {x for x, r in rows.items() if r["scope"] in ("shared", "initializer") and (r["status"] == "unknown" or r["proof"].startswith("shared.py"))}
    proven, why, loose, by_step, m = prove(wanted)
    inside = {x for x in wanted if AREAS.get(area.get(x), (False,))[0]}
    print(f"shared functions: {len(wanted)} unproven by match.py, {len(proven)} equal here, "
          f"{len(inside - proven.keys())} in scope are left ({sum(int(rows[x]['size']) for x in inside - proven.keys())} bytes)")
    reasons = collections.Counter(w for *_, w in loose)
    print(f"addresses in matched functions that do not hold: {len(loose)}" + "".join(
        f"\n  {n} because of {w[:400]}" for w, n in reasons.most_common()))
    print("equal except for the number npos, see test_append.py: " + " ".join(f"{x:08x}" for x in sorted(by_step)))
    if a.why:
        for x in sorted(inside - proven.keys()):
            print(f"  {x:08x} {rows[x]['size']:>5} {area[x]:10}", why.get(x, 'nothing proven calls it')[:900])
    lost = {x: who for x, who in beyond(m, rows, area).items() if x not in proven}
    print(f"called by matched functions and out of scope: {len(BOUNDARY)} known boundaries, {len(lost)} others" +
          "".join(f"\n  {x:08x} {area.get(x)} by {who}" for x, who in sorted(lost.items())))
    out = io.StringIO()
    w = csv.writer(out, lineterminator="\n")
    w.writerow(["address", "symbol", "how"])
    w.writerows([f"{x:08x}", s, "npos" if x in by_step else "same"] for x, s in sorted(proven.items()))
    if a.check:
        old = TABLE.read_text(encoding="utf-8") if TABLE.exists() else ""
        print("shared.csv is current" if old == out.getvalue() else "shared.csv is out of date")
        return int(old != out.getvalue() or bool(lost or loose))
    TABLE.write_text(out.getvalue(), encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
