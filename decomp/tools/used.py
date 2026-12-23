"""List what the arcade EXE contains that is not a proven match.

    python decomp/tools/used.py            # half a minute, after changes to decomp/src or port/flow
    python decomp/tools/used.py --stubs    # also mark the stand-ins in status.json
    python decomp/tools/used.py --check    # fail if decomp/used.csv is out of date

Builds the arcade EXE a second time without inlining (build/used), so that the
linker map names every function the program can reach, and looks up the exact
symbols match.py compares. Writes decomp/used.csv:

  drafted, equivalent   in_exe says whether the linker kept it
  matched               only those whose code in the EXE differs from the matched one (PORT_FILES)
  stubbed               original functions that port/ replaces, with the reason

A function is a stand-in when decomp/src only declares it (EXTERN) and it is
game code, or shared code that the EXE takes from a file of port/, or when it
is in REWRITTEN.  Destructors are left out: the compiler
writes those wrappers.
"""
import concurrent.futures
import csv
import io
import json
import os
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "decomp/tools"))
SOURCE = ROOT / "decomp/src"
MARK = re.compile(r"// (FUNCTION): GC471 0x([0-9a-fA-F]{8})")
ANY = re.compile(r"// (FUNCTION|EXTERN): GC471 0x([0-9a-fA-F]{8})")
# Where the original keeps it, and why it is replaced. The first range that fits counts.
REASONS = (
    (0x004CBA40, 0x004CBA40, "movie player: which renderer a movie draws with. The port has only one, so port/flow/movies.cpp does nothing here"),
    (0x00591F30, 0x00591F30, "network: yes, because port/flow/saves.cpp answers for the server"),
    (0x0055EE00, 0x0055FFFF, "play between cabinets: offline"),
    (0x00576680, 0x00576680, "hardware: whether the cabinet's stored data are fully written. The working name is wrong. port/flow has no battery memory"),
    (0x00576A00, 0x00576A00, "hardware: adds an error to the cabinet's stored list of the last 20. The callers, CCheckDeviceLost::Lost and the main step, are not in the EXE"),
    (0x00576A50, 0x00576A50, "operator statistics: notes when a play began (00575570) and fetches the changed texts (005766B0). Neither exists here"),
    (0x00576C20, 0x00576C20, "hardware: stops the drivers of the cabinet at the end"),
    (0x00576C80, 0x00576C80, "hardware: closes the driver of the battery memory, called by CBackupData::Close"),
    (0x005766B0, 0x005766B0, "texts the network changed: none, so it returns 0"),
    (0x005771A0, 0x005771A0, "operator statistics: adds up how long a play lasted (00575A60) and fetches the changed texts (005766B0). Neither exists here"),
    (0x005762C0, 0x005771FF, "texts of the test menu and the error screens: empty, those screens are left out"),
    (0x0058D780, 0x0058D780, "network: the country of the machine, 0 for Japan. Always unknown (-1), so titles for a country are not given"),
    (0x0058CDA0, 0x0058D7FF, "news and files from the network: none"),
    (0x005A7CC0, 0x005A7CC0, "stamp card, kept by the server: the screen ends at once"),
    (0x005B83D0, 0x005B83D0, "search for players in other shops, needs the server: the screen ends at once"),
    (0x005BA530, 0x005BA530, "rewards of an event, given out by the server: the screen ends at once"),
    (0x005BB6A0, 0x005BB6A0, "rules of an event the server announced: the screen ends at once"),
    (0x005D61A0, 0x005D61A0, "service log of a play: not written"),
    (0x005F7920, 0x005F7920, "songs unlocked by the server's shop: the screen ends at once"),
    (0x00606AF0, 0x00606AF0, "result of a play with a second cabinet: the screen ends at once"),
    (0x0060ACB0, 0x0060ACB0, "result of an event, with places from the server: the screen ends at once"),
    (0x0060E450, 0x0060E450, "song picker of the test menu: not reachable"),
    (0x00616C20, 0x00618AFF, "attract screen with the ranking of the server: ends at once"),
    (0x0061C930, 0x0061CCFF, "service log: not written"),
    (0x0061CD00, 0x00628FFF, "network requests and the card's record: port/flow/saves.cpp and offline answers"),
    (0x00629710, 0x00629710, "cabinet lamps: none"),
    (0x0062C830, 0x0062C830, "cabinet lamps: none"),
    (0x006314F0, 0x006314F0, "empty in the original too, writes to the log here"),
    (0x00633230, 0x00633410, "headphone knob and vibration motors: none"),
    (0x006334D0, 0x0063362F, "booster switches: port/flow/controls.cpp, with the engine's rule for held buttons (00455C80, test_buttons.py)"),
    (0x00634D10, 0x00634D10, "card reader: whether a card may be read. One local card, so the original's rule for a second try in state 2 has no use"),
    (0x00634D70, 0x00634D70, "card reader: stops reading. port/flow/saves.cpp puts the local card away"),
    (0x00634020, 0x00634CFF, "coin box: always free play"),
    (0x00634DB0, 0x00635000, "card reader: one local card"),
    (0x006388D0, 0x006388D0, "battery memory with the operator's settings. port/flow/cabinet.cpp sets them on purpose: free play, 3 songs, volume 100. A cabinet fresh from the factory has 1 coin and 2 songs (0044BC20)"),
    (0x00636D80, 0x00637FFF, "files the network sends: none, so the values are those after Clear()"),
    (0x0063B1D0, 0x0063BBFF, "draw list and window handling of the engine: port/flow/screen.cpp"),
    (0x00653FD0, 0x00653FD0, "attract screen for when a linked cabinet of the hall gathers players: there is none, ends at once"),
    (0x00654AE0, 0x006582FF, "network requests: offline answers"),
    (0x00659F20, 0x0065ABFF, "vibration motors: none"),
    (0x00665AF0, 0x00667300, "attract screen with the hit chart of the server: ends at once"),
)
# Functions port/ writes again by hand without a declaration in decomp/src.
REWRITTEN = {
    "00406e10": ("MovieRendererPtr::~MovieRendererPtr", "movies.cpp", "handles of the movie player: port/flow/movies.cpp"),
    "004328b0": ("MovieCacheOwner::~MovieCacheOwner", "movies.cpp", "handles of the movie player: port/flow/movies.cpp"),
    "0042a830": ("ClipMatrix::operator=", "movies.cpp", "copies a matrix of the movie player: port/flow/movies.cpp has the port's own matrix"),
    "0042a850": ("ClipMatrix::ClipMatrix", "movies.cpp", "makes an empty matrix of the movie player: port/flow/movies.cpp has the port's own matrix"),
    "004cbcb0": ("MaskClips", "anim_movie.cpp", "movie player: which clips a mask covers. Written again in port/anim_movie.cpp where it goes through the clips, compared by test_movies.py"),
    "00638ec0": ("MainStep", "main.cpp", "steps between booting and the game. Left out: checks of display, coins, card reader, motors, clock and network, error screens, test menu. "
                 "Kept in the same order in port/flow/main.cpp: the two common tasks, the session, head and foot, CGameTotalTask. Not tested against the original"),
    "0063c360": ("StartProgram", "main.cpp", "start of the program. Left out: checks of the cabinet's computer in the registry, the engine's window and devices. Kept in port/flow/main.cpp: the settings files, in the same order"),
    "0063c5b0": ("StopProgram", "main.cpp", "end of the program. Left out: network and motors. port/flow/main.cpp ends tasks, tune, item pictures, songs, movies, files and screen instead"),
    "0063c860": ("BootStep", "main.cpp", "loading at the start. Left out: motors, boosters, the engine's texts and the progress shown for them. Kept in the same order in port/flow/main.cpp: sound, "
                 "loop tasks, session, settings and volume, songs, guide voices, item pictures, balloon"),
    "0063cd60": ("StartGame", "main.cpp", "makes the managers. Left out: network, debug menus, the engine's devices. Kept in port/flow/main.cpp: fonts, movies, talker, inputs and delays. "
                 "Renderers and render states are in port/flow/screen.cpp"),
}
# Why a file of port/ has functions of the scope `shared`. A file without an entry stops this tool.
SHARED = {
    "movies": "handles of the movie player: port/flow/movies.cpp",
    "offline": "play between cabinets, network: port/flow/offline.cpp",
    "requests": "network: port/flow/requests.cpp",
    "cabinet": "cabinet lamps: none",
    "saves": "card reader: one local card",
    "developer": "developer logs and markers: port/flow/developer.cpp",
    "engine": "draw list of the engine: port/flow/engine.cpp",
    "files": "files of the engine: port/flow/files.cpp",
    "screen": "pictures of the engine: port/flow/screen.cpp",
    "main": "starts a task: port/flow/engine.cpp",
    "views": "small class of the engine: port/flow/views.cpp",
    "system": "small class of the engine: port/flow/system.cpp",
}
# Files of decomp/src that match but are not in the EXE, with what does their work there. CMakeLists.txt leaves them out.
ELSEWHERE = {
    "announcer.cpp": "cabinet lamps: none",
    "drawlist.cpp": "the engine's draw list: port/flow/engine.cpp, screen.cpp and movies.cpp",
    "shell.cpp": "program class, memory and developers' stopwatches: port/flow/main.cpp and the C library",
}
CITED = re.compile(r"(?<![0-9A-Za-z_])(?:0x)?(00[4-6][0-9A-Fa-f]{5})(?![0-9A-Za-z_])")


def stand_ins(status, objects):
    """{address: (name, file, reason)} of the original functions that port/ replaces.
    `status` are the rows of functions.csv, `objects` the {plain name: files} of the EXE.
    Ends when a file has no reason in SHARED."""
    port = {p.stem for p in (ROOT / "port").rglob("*.cpp")}
    here, declared = set(), {}
    for file in [*SOURCE.glob("*.cpp"), *SOURCE.glob("*.h")]:
        lines = file.read_text(encoding="utf-8").split("\n")
        scope = ""
        for i, line in enumerate(lines):
            if head := re.match(r"(?:struct|class) (\w+)[^;]*$", line):
                scope = head[1] + "::"
            elif line.startswith("}"):
                scope = ""
            mark = ANY.search(line)
            if not mark:
                continue
            address = mark[2].lower()
            if mark[1] == "FUNCTION":
                here.add(address)
                continue
            text = next((t.strip() for t in lines[i + 1:i + 4] if t.strip() and not t.strip().startswith("//")), "")
            declared.setdefault(address, (text.split(";")[0].split(" //")[0], file.name, scope))
    out = {}
    for address, (text, file, scope) in sorted(declared.items()):
        row = status.get(address)
        if address in here or not row or row["scope"] not in ("game", "shared") or "~" in text:
            continue
        if row["status"] in ("matched", "equivalent", "drafted"):
            continue
        reason = next((r for first, last, r in REASONS if first <= int(address, 16) <= last), "provided by port/flow")
        name = re.sub(r"^(static |virtual |const |unsigned )*", "", text).split("(")[0].split(" ")[-1].lstrip("*&")
        if row["scope"] == "shared":       # library templates and inline functions are not from port/
            files = objects.get(scope + name, set()) & port
            if not files or "??" in text:
                continue
            unknown = files - SHARED.keys()
            if unknown:
                raise SystemExit(f"{address} {name}: say in SHARED why {unknown} has it")
            file = min(files)
            reason = SHARED[file]
            file += ".cpp"
        out[address] = (name, file, reason)
    return out


def changed():
    """{address: remark} for functions with other code in the EXE."""
    out = {}
    for file in sorted(SOURCE.glob("*.cpp")):
        current = None
        for line in file.read_text(encoding="utf-8").split("\n"):
            if mark := MARK.search(line):
                current = mark[2].lower()
            elif line.startswith("}"):
                current = None
            elif current and re.match(r"\s*#\s*if.*(PORT_FILES|_MSC_VER)", line):
                out.setdefault(current, line.partition("//")[2].strip() or "small change, see the source")
    return out


def linked():
    """The symbols in the EXE, from a build that inlines nothing."""
    build = ROOT / "build/used"
    env = dict(os.environ, CL="/MP8")
    log = build.with_suffix(".log")
    with log.open("w") as out:
        for line in (["cmake", "-S", str(ROOT), "-B", str(build), "-G", "Visual Studio 17 2022", "-A", "Win32", "-DBUILD_TESTING=OFF",
                      "-DCMAKE_CXX_FLAGS_RELEASE=/O2 /Ob0 /DNDEBUG"],
                     ["cmake", "--build", str(build), "--config", "Release", "--target", "gc471_arcade", "--parallel", "4"]):
            if subprocess.run(line, env=env, stdout=out, stderr=out).returncode:
                raise SystemExit(f"The build failed, see {log}")
    names = {}
    for line in (build / "Release/gc471_arcade.map").read_text(errors="replace").splitlines():
        if found := re.match(r"\s*\d{4}:[0-9a-f]{8}\s+(\S+)\s+[0-9a-f]{8}\s.*?(\S*)$", line):
            names.setdefault(found[1], set()).add(pathlib.Path(found[2].split(":")[-1]).stem)
    return names


def main():
    """Writes used.csv and prints a summary. Returns 1 when --check finds it out of date, else 0."""
    import match
    with concurrent.futures.ThreadPoolExecutor(1) as pool:
        waiting = pool.submit(linked)
        symbols = match.Matcher().found
        names = waiting.result()
    plain = {}
    for n, places in names.items():
        if n.startswith("?"):
            plain.setdefault(match.plain(n), set()).update(places)

    def inside(address, name):
        """Whether the EXE has the function, by the symbol that match.py compares or else by its name."""
        symbol = symbols.get(int(address, 16), (0, 0, None))[2]
        if symbol and "_Vector_const_iterator" in symbol:   # this library names its iterators in another way
            return any(n.startswith(symbol.split("@@")[0] + "@@") for n in names)
        return symbol in names if symbol else name in plain    # defined in a header: by its name
    match_here = inside
    status = {row["address"].lower(): row for row in csv.DictReader((ROOT / "decomp/functions.csv").open(encoding="utf-8"))}
    where = {}
    for file in [*SOURCE.glob("*.h"), *SOURCE.glob("*.cpp")]:
        for mark in MARK.finditer(file.read_text(encoding="utf-8")):
            where[mark[2].lower()] = file.name
    def inside(address, name):
        """The same, but never for a function of a file that is left out of the EXE."""
        return where.get(address) not in ELSEWHERE and match_here(address, name)
    out, other = [], changed()
    for address, row in status.items():
        if row["status"] in ("drafted", "equivalent"):
            out.append((address, row["status"], row["name"], where.get(address, "a header"), "yes" if inside(address, row["name"]) else "no",
                        other.get(address, "")))
        elif row["status"] == "matched" and where.get(address) in ELSEWHERE:
            out.append((address, "matched", row["name"], where[address], "replaced", ELSEWHERE[where[address]]))
        elif row["status"] == "matched" and address in other and inside(address, row["name"]):
            out.append((address, "matched", row["name"], where[address], "changed", other[address]))
    stubs = {**stand_ins(status, plain), **REWRITTEN}
    out += [(a, "stubbed", name, file, "port", reason) for a, (name, file, reason) in stubs.items()]
    # Whatever port/ cites as an original function must be accounted for.
    lost = {}
    for file in [*(ROOT / "port").rglob("*.cpp"), *(ROOT / "port").rglob("*.hpp")]:
        for found in CITED.finditer(file.read_text(encoding="utf-8")):
            address = found[1].lower()
            if address in status and status[address]["status"] == "unknown" and address not in stubs:
                lost[address] = file.name
    if lost:
        raise SystemExit(f"port/ rewrites functions without an entry in REWRITTEN: {lost}")
    if "--stubs" in sys.argv:
        table = ROOT / "decomp/status.json"
        known = json.loads(table.read_text(encoding="utf-8"))
        known = {k: v for k, v in known.items() if v["status"] != "stubbed"}
        known.update({a: {"status": "stubbed", "name": n, "proof": r} for a, (n, _, r) in stubs.items()})
        table.write_text(json.dumps(dict(sorted(known.items())), indent=1) + "\n", encoding="utf-8", newline="\n")
        subprocess.check_call([sys.executable, ROOT / "decomp/tools/functions.py"])
    text = io.StringIO()
    w = csv.writer(text, lineterminator="\n")
    w.writerow(["address", "status", "name", "file", "in_exe", "reason"])
    w.writerows(sorted(out))
    target = ROOT / "decomp/used.csv"
    stale = target.read_text(encoding="utf-8") != text.getvalue()
    if "--check" not in sys.argv:
        target.write_text(text.getvalue(), encoding="utf-8", newline="\n")
    size = lambda a: int(status[a]["size"])                              # noqa: E731
    apart = [r for r in out if r[4] == "replaced"]
    print(f"matched, but port/ does their work in the EXE: {len(apart)}, {sum(size(r[0]) for r in apart)} original bytes")
    exact = [a for a, r in status.items() if r["status"] == "matched" and r["scope"] == "game" and inside(a, r["name"])]
    print(f"in the EXE: {len(exact)} matched game functions, {sum(map(size, exact))} original bytes, "
          f"{sum(r[4] == 'changed' for r in out)} functions of all scopes with other code")
    for state in ("equivalent", "drafted", "stubbed"):
        rows = [r for r in out if r[1] == state and r[4] != "no"]
        print(f"{state}: {len(rows)}, {sum(size(r[0]) for r in rows)} original bytes")
    if "--check" in sys.argv:
        print("decomp/used.csv is out of date" if stale else "decomp/used.csv is current")
        return int(stale)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
