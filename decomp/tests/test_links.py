"""What match.py takes on trust, and what the arcade EXE joins together.

    python decomp/tests/test_links.py        # about 40 seconds

  aliases     every pair in port/flow/aliases.cpp is one place in the original
  tables      the virtual tables matched functions use, entry by entry
  learned     standard library and template functions recorded in templates.json
  layouts     classes that several files of the arcade EXE declare in different ways
"""
import collections
import concurrent.futures
import pathlib
import re
import shutil
import struct
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "decomp/tools"))
import match  # noqa: E402
from build_tests import vcvars  # noqa: E402
from image import Image, in_text  # noqa: E402
from match import RUNTIME, TEMPLATES, plain  # noqa: E402

# Classes a file declares only as far as it needs them. Only pointers to them cross between these files.
PARTIAL = {"CAppTimerSystem", "CNoticeTask", "CSelectGameTask", "EntryBonus", "HallRules", "LinkItems", "MenuPicture", "MovingPoint",
           "NavigatorWindow", "RoomInfo"}
# Learned library functions whose code is another edition of the same function: the original's checks its range
# with one more instruction pair, or asks first whether the pointer is null. Read side by side on 2026-12-22.
VARIANTS = {0x4410D0, 0x429000, 0x43D0C0, 0x43CE00, 0x438890, 0x43D3A0, 0x436260, 0x436FA0, 0x414480, 0x4316F0}
faults = []


def fault(text):
    """Notes a fault and prints it."""
    faults.append(text)
    print("  ", text)


def same(image, code, relocs, address):
    """Whether the original has the same code at `address`, apart from the addresses in it."""
    old, new = bytearray(image.bytes(address, len(code))), bytearray(code)
    for at, *_ in relocs:
        if at + 4 <= len(new):
            old[at:at + 4] = new[at:at + 4] = b"\0\0\0\0"
    return old == new


def check_aliases(places):
    """Every pair of names that the EXE joins must be one place in the original. `places` is {name: addresses}."""
    text = (ROOT / "port/flow/aliases.cpp").read_text(encoding="utf-8")
    pairs = re.findall(r'^SAME\("([^"]+)","([^"]+)"\)', text, re.M)
    for one, other in pairs:
        a, b = (places.get(x) or places.get(plain(x)) or set() for x in (one, other))
        if not a or a != b:
            fault(f"alias {plain(one)} {sorted(map(hex, a))} is not {plain(other)} {sorted(map(hex, b))}")
    print(f"aliases: {len(pairs)} pairs")


def check_tables(m, good, known):
    """Every entry of a virtual table must be what the original has there. `good` are the matched functions."""
    image, slots, alike, open_, seen = m.image, 0, 0, collections.Counter(), set()
    objects = list({id(f[1]): f[1] for f in m.found.values()}.values())
    for address in good:
        for at, (name, *_), _ in m.found[address][1].code(m.found[address][2])[1]:
            if not name.startswith("??_7") or name in seen:
                continue
            coff = next((f[1] for f in m.found.values() if any(s[0] == name and s[2] > 0 for s in f[1].symbols.values())), None)
            if not coff:
                continue                       # its own file does not make this table
            seen.add(name)
            start = next(s for s in coff.symbols.values() if s[0] == name and s[2] > 0)
            for x, i, _ in coff.sections[start[2] - 1][1]:
                if x < start[1]:
                    continue
                have, want = image.u32(image.u32(address + at) + x - start[1]), known(coff.symbols[i][0])
                slots += 1
                if not want:
                    symbol = coff.symbols[i][0]
                    body = next((o for o in objects if symbol in o.functions), None)
                    code, relocs = body.code(symbol) if body else (b"", [])
                    if not body or symbol.startswith("__purecall"):
                        open_[plain(symbol)] += 1
                    elif same(image, code.rstrip(b"\xcc"), relocs, have):
                        alike += 1
                    else:
                        fault(f"{name} entry {(x - start[1]) // 4}: {symbol} is not what is at {have:08x}")
                elif have not in want:
                    fault(f"{name} entry {(x - start[1]) // 4}: {plain(coff.symbols[i][0])} {sorted(map(hex, want))}, the original has {have:08x}")
    print(f"tables: {len(seen)}, {slots} entries, {alike} without a known address but with the same code, {sum(open_.values())} without code here")


def check_learned(m, good, known):
    """Every address in templates.json that matched code uses must have the code or the import it is named after."""
    image, count = m.image, collections.Counter()
    used = {t[0] for a in good for _, t, _ in m.found[a][1].code(m.found[a][2])[1]} & TEMPLATES.keys()
    used |= {n for n in TEMPLATES if n.startswith(("??1", "??0"))}         # called by cleanup and startup code
    objects = {id(f[1]): f[1] for f in m.found.values()}.values()
    for name in used:
        goal = TEMPLATES[name]
        if name.startswith("__imp__"):
            ok = image.imports.get(goal) == re.sub(r"^__imp__(\w+?)(@\d+)?$", r"\1", name)
            count["imports by name" if ok else "imports with another name"] += 1
            if not ok:
                fault(f"{name} is learned as {goal:08x}, {image.imports.get(goal)}")
            continue
        coff = next((o for o in objects if name in o.functions), None)
        if not coff:
            count["without a body here"] += 1
        elif not in_text(goal):
            fault(f"{name} is learned as {goal:08x}, outside the code")
        else:
            code, relocs = coff.code(name)
            equal = same(image, code.rstrip(b"\xcc"), relocs, goal)
            count["bodies equal" if equal else "other editions of library functions"] += 1
            for at, (target, *_), how in relocs if equal else []:      # and what it calls in turn
                want = known(target)
                there = image.u32(goal + at) - struct.unpack_from("<I", code, at)[0] + (goal + at + 4 if how == 0x14 else 0)
                count["calls inside checked" if want else "calls inside unknown"] += 1
                if want and there & 0xFFFFFFFF not in want:
                    fault(f"{name} at {goal:08x} calls {target}, {sorted(map(hex, want))}, the original calls {there & 0xFFFFFFFF:08x}")
            if not equal and goal not in VARIANTS:
                fault(f"{name} is learned as {goal:08x}, but the code there is another")
    print("learned:", dict(count))


def layouts():
    """Compiles every file of the arcade EXE and collects how each class of ours lies in memory.
    Returns {class: {(size, places of its members): [files]}}."""
    folder = ROOT / "build/decomp/layouts"
    folder.mkdir(parents=True, exist_ok=True)
    lines = subprocess.run(f'call "{vcvars("vcvars32.bat")}" >nul && set', shell=True, capture_output=True, text=True).stdout.splitlines()
    env = dict(x.split("=", 1) for x in lines if "=" in x)
    compiler = shutil.which("cl", path=env.get("Path") or env.get("PATH"))
    sources = [f for f in (ROOT / "decomp/src").glob("*.cpp") if f.name != "announcer.cpp"] + list((ROOT / "port/flow").glob("*.cpp"))
    names = set()
    for f in [*(ROOT / "decomp/src").glob("*.*"), *(ROOT / "port/flow").glob("*.*")]:
        names |= set(re.findall(r"^\s*(?:class|struct)\s+(\w+)[^;]*$", f.read_text(encoding="utf-8"), re.M))

    def one(f):
        """The compiler's report for one file: (its name, exit code, the text)."""
        line = [compiler, "/nologo", "/Zs", "/std:c++20", "/EHsc", "/utf-8", "/bigobj", "/MT", "/w", "/d1reportAllClassLayout",
                f"/I{ROOT}/include", *(("/permissive", f"/FI{ROOT}/port/flow/prefix.h") if f.parent.name == "src" else ("/permissive-",)), str(f)]
        done = subprocess.run(line, env=env, cwd=folder, capture_output=True, text=True, errors="replace")
        return f.name, done.returncode, done.stdout
    found = collections.defaultdict(lambda: collections.defaultdict(list))
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        for name, code, text in pool.map(one, sources):
            if code:
                fault(f"{name} does not compile")
            for block in re.split(r"\n(?=class )", text):
                head = re.match(r"class (\S+)\s+size\((\d+)\):\s*\n", block)
                if head and head[1] in names:
                    places = tuple(int(x) for x in re.findall(r"^\s*(\d+)\s*\|", block.split("::$vftable@")[0], re.M))
                    found[head[1]][int(head[2]), places].append(name)
    return found


def main():
    """Runs all four checks. Returns 1 when there is a fault, else 0."""
    with concurrent.futures.ThreadPoolExecutor(1) as pool:
        waiting = pool.submit(layouts)
        m = match.Matcher()
        places = collections.defaultdict(set)
        for source in (ROOT / "decomp/src").glob("*.cpp"):
            for name, address in match.annotations(source)[1].items():
                places[name].add(address)
        good = [a for a in sorted(m.found) if not m.compare(a)[0]]
        print(f"{len(good)} matched functions")

        def known(symbol):
            """The addresses where a symbol may be, None when nobody knows."""
            if symbol in TEMPLATES:
                return {TEMPLATES[symbol]}
            here = places.get(symbol) or places.get(plain(symbol))
            fixed = RUNTIME.get(symbol, RUNTIME.get(plain(symbol)))
            return here or ({fixed} if fixed else None)
        check_aliases(places)
        check_tables(m, good, known)
        check_learned(m, good, known)
        found = waiting.result()
    split = {k for k, v in found.items() if len(v) > 1}
    for name in sorted(split - PARTIAL):
        fault(f"class {name} has several layouts: " + " | ".join(f"{size} bytes in {', '.join(f[:4])}" for (size, _), f in found[name].items()))
    print(f"layouts: {len(found)} classes, {len(split)} declared in different ways, {len(split & PARTIAL)} of them known partial declarations")
    print(f"{len(faults)} faults")
    return int(bool(faults))


if __name__ == "__main__":
    raise SystemExit(main())
