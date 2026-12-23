"""Can match.py be fooled? Every change here must be reported.

    python decomp/tests/test_match.py        # about 40 seconds

  source   mistakes put into a copy of decomp/src: constants, called functions, texts, variables,
           tables, cleanup code. Each changed function or variable must stop matching, and no other
  dates    the copy is put back with older dates than its object files, and must match again
  fields   every address in every matched function is replaced by others: near ones, and ones
           of the same kind elsewhere. What passes must be equal in content
  bytes    one bit is changed in every matched function of the original
"""
import collections
import os
import pathlib
import random
import re
import shutil
import struct
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
COPY = ROOT / "build/match-mutants/src"

# (file, old text, new text, address that must be reported, what kind of mistake)
MISTAKES = [
    ("options.cpp", "seconds = passed / 1000.0f;", "seconds = passed / 1001.0f;", 0x6350E0, "decimal constant"),
    ("options.cpp", "if (knob >= 0xFF00)", "if (knob >= 0xFF01)", 0x6331C0, "whole constant"),
    ("options.cpp", "return SwitchDown(18);", "return SwitchPressed(18);", 0x633690, "called function"),
    ("options.cpp", "last = start;\n    now = last;", "last = start;\n    now = start;", 0x635160, "order of values"),
    ("options.cpp", "static unsigned knob = 0xFFFFFFFF;", "static unsigned knob = 0;", 0x783130, "starting value"),
    ("staffroll.cpp", 'L"InfinityFont_midiam_dot"', 'L"InfinityFont_midiam_do"', 0x5C7620, "end of a wide text"),
    ("tunehud.cpp", 'L"Player"', 'L"Plbyer"', None, "middle of a wide text"),
    ("difficulty.cpp", '"jf_mk_%s", kModeNames[i]', '"jf_mk_%d", kModeNames[i]', None, "end of a text"),
    ("difficulty.cpp", '{ "smpl", "nrml", "hard", "extra" }', '{ "smpl", "nrml", "hard", "extrb" }', 0x6E3F98, "text in a table"),
    ("difficulty.cpp", "5000, 500, 300, 0 }", "5000, 500, 301, 0 }", 0x6E3FB8, "number in a table"),
    ("judge.cpp", "{0, 9, 8, 7, 6, 5, 4, 3, 2, 1}", "{0, 9, 8, 7, 6, 5, 4, 3, 2, 2}", 0x7859A8, "last number of a table"),
    ("selectmusic.cpp", "        selected = 0;", "        sorting = 0;", None, "variable of the file"),
    ("difficulty.cpp", "            return index;\n        }\n    }\n    return 0;\n}", "            return index;\n        }\n    }\n    return 1;\n}",
     0x442060, "returned value"),
    ("gamedata.cpp", 'OpenConfig("data/expconfig.cfg")', 'OpenConfig("data/expconfig.cfh")', 0x6698E0, "text"),
    ("custom.cpp", "            return index;\n        }\n    }\n    return 1;\n}", "            return index;\n        }\n    }\n    return 0;\n}",
     0x4420D0, "returned value"),
    ("demoloop.cpp", "SeqEachFrame(WaitNews)", "SeqEachFrame(WaitTitle)", None, "function in a table"),
    ("avatar.cpp", "Vec3 playerSpread = {1.05f,", "Vec3 playerSpread = {1.04f,", None, "variable with a starting value"),
    ("session.cpp", '"EVENT_SOLO"', '"EVENT_SOLP"', None, "text a table points to"),
    ("common2d.h", "Ref<IPanel_Message> message; ", "Ref<IPanel_Time> message2; Ref<IPanel_Message> message; ", None, "layout of a class"),
]


def child(run, tables=False):
    """The addresses that match.py, and test_tables.py if asked, report for the copy."""
    env = dict(os.environ, GC_SOURCES=str(COPY), GC_MATCH="mutants")
    done = subprocess.run([sys.executable, str(ROOT / "decomp/tools/match.py")], env=env, capture_output=True, text=True, errors="replace")
    lines = done.stdout.splitlines()
    if not re.match(r"\d+ of \d+ match", lines[-1] if lines else ""):
        raise SystemExit(f"{run}: " + "\n".join(x for x in (done.stdout + done.stderr).splitlines() if "rror" in x))
    found = {int(x[:8], 16) for x in lines if re.match(r"[0-9a-f]{8} +\d+ (slots|differs)", x)}
    if tables:
        done = subprocess.run([sys.executable, str(ROOT / "decomp/tests/test_tables.py")], env=env, capture_output=True, text=True, errors="replace")
        found |= {int(x, 16) for x in re.findall(r"^   \w+ \w+ ([0-9a-f]{8})", done.stdout, re.M)}
    return found | {int(x[:8], 16) for x in lines if re.match(r"[0-9a-f]{8} variable", x)}


def owner(text, at):
    """The annotated address in front of a place in a source file."""
    return int(re.findall(r"// (?:FUNCTION|GLOBAL): GC471 0x([0-9a-f]{8})", text[:at])[-1], 16)


def sources():
    """The parts "source" and "dates".
    Returns how many mistakes were missed and how many functions differ after the undoing."""
    shutil.rmtree(COPY, ignore_errors=True)
    shutil.copytree(ROOT / "decomp/src", COPY)
    missed, before = 0, child("unchanged copy")
    expected, whole = {}, {}
    for name, old, new, address, kind in MISTAKES:
        path = COPY / name
        text = path.read_text(encoding="utf-8")
        whole.setdefault(name, text)
        at = text.find(old)
        if at < 0:
            raise SystemExit(f"{name} has no {old!r} any more, choose another")
        if address is None and name.endswith(".cpp"):
            address = owner(text, at)
        path.write_text(text[:at] + new + text[at + len(old):], encoding="utf-8", newline="\n")
        expected[address or name] = kind
        if name.endswith(".h"):             # changes too much to be combined with the others
            path.write_text(text, encoding="utf-8", newline="\n")
    after = child("mistakes", True) - before
    for address, kind in expected.items():
        if isinstance(address, int):
            hit = address in after
            missed += not hit
            print(f"   {address:08x} {kind}: {'reported' if hit else 'NOT REPORTED'}")
    extra = after - expected.keys()
    print(f"source: {len(expected) - 1} mistakes, {missed} missed, {len(extra)} other functions also reported {[f'{x:08x}' for x in sorted(extra)]}")
    for name in whole:                      # older than the object files made from the mistakes
        shutil.copy2(ROOT / "decomp/src" / name, COPY / name)
        os.utime(COPY / name, (1, 1))
    left = child("put back") ^ before
    print(f"dates: {len(left)} functions differ after the mistakes were undone")
    for name, old, new, address, kind in MISTAKES:
        if name.endswith(".h"):
            text = (COPY / name).read_text(encoding="utf-8")
            (COPY / name).write_text(text.replace(old, new, 1), encoding="utf-8", newline="\n")
            hits = len(child(kind) - before)
            print(f"   {name} {kind}: {hits} functions reported")
            missed += not hits
    return missed + len(left)


def fields():
    """The parts "fields" and "bytes". Returns how many wrong addresses and changed bits were accepted."""
    sys.path.insert(0, str(ROOT / "decomp/tools"))
    from match import Linked, Matcher, TEMPLATES, whole
    random.seed(471)
    m = Matcher()
    good = [a for a in sorted(m.found) if not m.compare(a)[0]]
    places, pool = [], collections.defaultdict(set)
    for a in good:
        name, coff, symbol, known = m.found[a]
        code, relocs = coff.code(symbol)
        code, original = code.rstrip(b"\xcc"), m.original(a, len(code.rstrip(b"\xcc")))
        for at, (target, value, section, *_), how in relocs:
            if at + 4 <= len(code):
                goal = struct.unpack_from("<i", original, at)[0] - struct.unpack_from("<i", code, at)[0]
                goal = (goal + (a + at + 4 if how == 0x14 else 0)) & 0xFFFFFFFF
                kind = target[:4] if target.startswith(("$", "??_", "__")) else "learned" if target in TEMPLATES else "name"
                pool[kind].add(goal)
                places.append((a, at, target, value, section, goal, kind))
    pool = {k: sorted(v) for k, v in pool.items()}
    tried, passed, wrong = 0, 0, 0
    for a, at, target, value, section, goal, kind in places:
        name, coff, symbol, known = m.found[a]
        for other in {goal + 1, goal - 1, goal + 4, goal - 4} | set(random.sample(pool[kind], min(6, len(pool[kind])))):
            if other == goal:
                continue
            tried += 1
            bad = m.check(target, other, known, coff, section, value, a, symbol)
            if not bad and target.startswith("__ehhandler$") and isinstance(coff, Linked):
                bad = m.cleanup(coff, target, other, known, a, symbol)
            if bad:
                continue
            passed += 1
            if target.startswith("$SG"):
                size = len(coff.constant(section, value))
            elif target.startswith("__real@"):
                size = (len(target) - 7) // 2
            elif target.startswith("__ehhandler$"):
                size = 0                    # equal tables, compared by content just now
            else:
                size = None
            if size is None or m.image.bytes(goal, size) != m.image.bytes(other, size):
                wrong += 1
                print(f"   {a:08x} {name} +{at:x}: {target} accepts {other:08x} for {goal:08x}")
    print(f"fields: {len(places)} addresses, {tried} replacements, {passed} passed because the content is equal, {wrong} passed wrongly")
    real, flips = m.original, 0
    for a in good:
        code, relocs = m.found[a][1].code(m.found[a][2])
        taken = {at + k for at, *_ in relocs for k in range(4)}
        spot = a + random.choice([k for k in range(len(code.rstrip(b"\xcc"))) if k not in taken])

        def changed(address, size):
            """Stands in for Matcher.original: the same bytes with one bit changed."""
            out = bytearray(real(address, size))
            if address <= spot < address + size:
                out[spot - address] ^= 1
            return bytes(out)
        m.original = changed
        flips += not m.compare(a)[0]
    print(f"bytes: {len(good)} functions with one changed bit, {flips} not reported")
    return wrong + flips


def main():
    """Runs both halves side by side. Returns 1 when something was missed, else 0."""
    sys.stdout.reconfigure(line_buffering=True)
    if "--fields" in sys.argv:
        return int(bool(fields()))
    other = subprocess.Popen([sys.executable, __file__, "--fields"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    faults = sources()
    text = other.communicate()[0]
    print(text, end="")
    return int(bool(faults) or other.returncode != 0)


if __name__ == "__main__":
    raise SystemExit(main())
