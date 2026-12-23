"""Generate decomp/functions.csv and report progress.

    python decomp/tools/functions.py            # rebuild the table
    python decomp/tools/functions.py --check    # fail if it is out of date
    python decomp/tools/functions.py --report   # progress only

Statuses and names set by hand live in decomp/status.json. Everything else is
derived from the executable.
"""
import argparse
import collections
import csv
import io
import json
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from image import ROOT, SHA256, Image, in_text, owner, readable  # noqa: E402

STATUSES = ("matched", "equivalent", "drafted", "stubbed", "library", "unknown")
CACHE = ROOT / "build/scan.json"

# What the functions of decomp/areas.csv belong to, and whether this project decompiles them. Left
# out on purpose: the test menu, the network and the dongle.
AREAS = {
    "name": (True, "name entry of a new card"),
    "trophy": (True, "rewards for trophies"),
    "reward": (True, "reward screen after a game, new titles"),
    "news": (True, "attract: news pictures"),
    "demo": (True, "attract: a song played by itself"),
    "signature": (True, "attract: the logos of Taito and ZUNTATA"),
    "notice": (True, "notice before the attract screens"),
    "shader": (True, "renderers of rings, gauges and lines"),
    "shell": (True, "program class, memory, states for drawing, clocks"),
    "helper": (True, "destructors and small helpers of proven classes, templates they use"),
    "library": (False, "engine and library code among the game's"),
    "server": (False, "screens that need the server: stamps, events, ranking, hit chart, unlock shop"),
    "linked": (False, "screens for linked cabinets"),
    "network": (False, "network service, card server, play between cabinets, uploads"),
    "test": (False, "operator test menu"),
    "hardware": (False, "lamps, coin box, card reader, amplifier, knobs"),
    "dongle": (False, "dongle and encryption"),
    "boot": (False, "checks of the cabinet's computer, shutting it down"),
    "movietex": (False, "movie as a texture, only for the movie demo that never runs"),
    "developer": (False, "debug menu, timers and overlays"),
    "dead": (False, "nothing in the original ever calls it"),
    "false": (False, "not a function: the scan cut it out of another one"),
}

# Link order, read from which classes' virtual methods and which code style sit
# where. `shared` is inline and template code the linker pooled at the front:
# game, engine and STL code mixed, so it is counted on its own.
RANGES = [
    (0x401000, "shared"), (0x452000, "engine"), (0x4C2000, "game"),
    (0x4CE000, "engine"), (0x504B8E, "library"), (0x54E000, "game"),
    (0x66C000, "library"), (0x684000, "initializer"),
]
LIBRARY = re.compile(r"^(C(Modify)?(Base|Renderer|Media|Enum|Pos)\w*(Pin|Allocator|Renderer|"
                     r"Sample|Pins|Types|PassThru|Filter|Object)?|.*Rank(Controller)?|"
                     r"RC5|type_info|.*Controller)$")


def scope_of_class(name):
    """The scope of a class by its RTTI name: "engine", "library" or "game". None when the name does not tell."""
    if "gw::" in name or "@gw@@" in name or name.startswith(("Anim::", "GW")) or "@Anim@@" in name:
        return "engine"
    if "std" in re.split(r"::|@", name):
        return "library"
    if "Controller::" in name or "Rank::" in name or LIBRARY.match(name):
        return "library"
    return "game" if re.match(r"[CIEUFR]\w+", name) else None


def load_scan(image):
    """The functions that scan.py finds, from build/scan.json when that was made from the same executable."""
    if CACHE.exists():
        data = json.loads(CACHE.read_text())
        if data.get("sha256") == SHA256:
            return data
    from scan import scan
    s = scan(image)
    data = {"sha256": SHA256,
            "functions": [[f.start, f.end, f.size, f.why]
                          for f in sorted(s.functions.values(), key=lambda f: f.start)],
            "funclets": len(s.funclets)}
    CACHE.parent.mkdir(exist_ok=True)
    CACHE.write_text(json.dumps(data))
    return data


def virtuals(image):
    """{function: [(class, slot)]}"""
    tables, out = image.vtables(), collections.defaultdict(list)
    for vt, (name, offset) in sorted(tables.items()):
        at = vt
        while in_text(image.u32(at)) and (at == vt or at not in tables):
            out[image.u32(at)].append((readable(name), (at - vt) // 4, offset))
            at += 4
    return out


def build(image):
    """Puts scan, classes, status.json and shared.csv together.
    Returns the rows of functions.csv and the number of exception funclets."""
    scan = load_scan(image)
    starts = [f[0] for f in scan["functions"]]
    ends = {f[0]: f[1] for f in scan["functions"]}
    bounds = [r[0] for r in RANGES]
    kinds = dict(RANGES)
    virtual = virtuals(image)
    by_hand = json.loads((ROOT / "decomp/status.json").read_text(encoding="utf-8"))
    by_hand = {int(k, 16): v for k, v in by_hand.items()}
    # Copies of the library's templates and inline functions, compared by shared.py.
    with (ROOT / "decomp/shared.csv").open(encoding="utf-8") as f:
        copies = {int(r["address"], 16): r for r in csv.DictReader(f)}
    missing = [hex(a) for a in by_hand if a not in ends]
    if missing:
        raise SystemExit(f"status.json names addresses that are not functions: {missing}")

    rows = []
    for start, end, size, why in scan["functions"]:
        methods = virtual.get(start, [])
        scopes = {scope_of_class(n) for n, _, _ in methods} - {None}
        place = kinds[owner(bounds, start)]
        scope, basis = place, "range"
        if len(scopes) == 1 and not (place == "library" and start < 0x52C000):
            scope, basis = scopes.pop(), "class"
        names = sorted({f"{n}::vf{s:02d}" + (f"+{o}" if o else "") for n, s, o in methods})
        name = names[0] if len(names) == 1 else f"{names[0]} (+{len(names)-1})" if names else ""
        status = "library" if scope in ("engine", "library") else "unknown"
        note = ""
        if start in by_hand:
            h = by_hand[start]
            status, name = h["status"], h.get("name", name)
            scope, note = h.get("scope", scope), h.get("proof", "")
        elif start in copies:
            same = copies[start]["how"] == "same"
            status, name, note = "matched" if same else "equivalent", copies[start]["symbol"], "shared.py" if same else (
                "shared.py: the same instructions, but the game's linker wrote the number npos where ours reads it; test_append.py")
        if status not in STATUSES:
            raise SystemExit(f"{start:08x}: bad status {status}")
        rows.append([f"{start:08x}", size, status, scope, basis, name, why, note])
    return rows, scan["funclets"]


def text(header, rows):
    """The table as the text of a CSV file."""
    out = io.StringIO()
    w = csv.writer(out, lineterminator="\n")
    w.writerow(header)
    w.writerows(rows)
    return out.getvalue()


def report(rows, funclets):
    """Prints the progress. Ends the program when an unknown function of the game has no area in areas.csv."""
    table = collections.defaultdict(collections.Counter)
    for r in rows:
        table[r[3]][r[2]] += 1
        table[r[3]]["bytes"] += r[1]
    print(f"{'scope':12}{'total':>7}{'KiB':>7}" + "".join(f"{s:>12}" for s in STATUSES))
    for scope in ("game", "shared", "initializer", "engine", "library"):
        c = table[scope]
        n = sum(c[s] for s in STATUSES)
        print(f"{scope:12}{n:7}{c['bytes']//1024:7}" + "".join(f"{c[s]:12}" for s in STATUSES))
    game = [r for r in rows if r[3] == "game"]
    done = sum(r[2] in ("matched", "equivalent") for r in game)
    with (ROOT / "decomp/areas.csv").open(encoding="utf-8") as f:
        areas = {r["address"]: r["area"] for r in csv.DictReader(f)}
    left = [r for r in rows if r[3] in ("game", "shared") and r[2] == "unknown"]
    if bad := [r[0] for r in left if areas.get(r[0]) not in AREAS]:
        raise SystemExit(f"{len(bad)} unknown functions have no area in areas.csv: {bad[:8]}")
    print(f"\nNot decompiled, by area:{'game':>21}{'bytes':>9}{'shared':>9}{'bytes':>9}")
    outside = []
    for area, (wanted, what) in AREAS.items():
        own, shared = ([r[1] for r in left if areas[r[0]] == area and r[3] == s] for s in ("game", "shared"))
        outside += [] if wanted else own
        print(f"  {'to do' if wanted else 'out  '} {area:12}{len(own):25}{sum(own):9}{len(shared):9}{sum(shared):9}  {what}")
    stubbed = sum(r[2] == "stubbed" for r in game)
    size = sum(r[1] for r in game if r[2] in ("matched", "equivalent"))
    print(f"\nIn scope: {len(game) - len(outside)} of {len(game)} game functions. {done} proven, {stubbed} replaced for a reason, "
          f"{len(game) - len(outside) - done - stubbed} to do\n({size} bytes proven, "
          f"{sum(r[1] for r in game if r[2] == 'unknown') - sum(outside)} to do).")
    shared = [r for r in rows if r[3] == "shared"]
    left = sum(r[2] == "unknown" and AREAS[areas[r[0]]][0] for r in shared)
    print(f"Shared functions, templates and inline code of headers: {sum(r[2] in ('matched', 'equivalent') for r in shared)} of {len(shared)} proven "
          f"({sum(r[2] == 'equivalent' for r in shared)} of them by tests), {sum(r[2] == 'stubbed' for r in shared)} replaced, {left} that the game code needs are to do.")
    print(f"\nProven game functions: {done} of {len(game)}. Excludes shared, initializer, engine and "
          f"library rows\nand {funclets} exception funclets, which belong to their parent functions.")


def main():
    """Writes the table and prints the report. Returns 1 when --check finds it out of date, else 0."""
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--check", action="store_true")
    p.add_argument("--report", action="store_true")
    a = p.parse_args()
    rows, funclets = build(Image())
    new = text(["address", "size", "status", "scope", "scope_basis", "name", "found_by", "proof"], rows)
    table = ROOT / "decomp/functions.csv"
    stale = not table.exists() or table.read_text(encoding="utf-8") != new
    if a.check:
        print("decomp/functions.csv is out of date" if stale else "decomp/functions.csv is current")
    elif not a.report:
        table.write_text(new, encoding="utf-8", newline="\n")
    report(rows, funclets)
    return int(a.check and stale)


if __name__ == "__main__":
    raise SystemExit(main())
