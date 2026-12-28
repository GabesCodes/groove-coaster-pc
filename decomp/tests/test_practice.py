"""Practice (`port/pc/practice.cpp`, `skim.cpp`, `jump.cpp`): a part of a song again and again.

    python decomp/tests/test_practice.py            # all parts, about two minutes
    python decomp/tests/test_practice.py grades     # only this one: grades card pages wild sound
    python decomp/tests/test_practice.py wild --exe build/asanpc/Release/gc471_pc.exe      # another program

Build gc471_pc first and run `test_whole.py` and `test_pc.py` once, whose plays and card are used. Needs no display.

- grades  The same switches in the same frames get the same grades in every round of practice as in the whole song. For
          parts of real charts, with imperfect input. The control: switches that are late have to be noticed.
- card    Practice, from the pause menu and from the song list, changes no byte of the card, and the item comes back. A song
          that is played for real afterwards gives the same result as without practice.
- pages   Skimming to both ends, setting start and end in any order, listening, the lead-in, and parts at the very beginning
          and end of a song, which must never get to a result.
- wild    Somebody who presses anything on the page and in the rounds, in many charts, with every item.
- sound   In real time: the music of each round is at the right place of the song, and it never stops.
"""
import concurrent.futures
import pathlib
import random
import re
import shutil
import struct
import subprocess
import sys
import time

from test_pc import BUILD, OUT, game_data

EXE = BUILD / "Release/gc471_pc.exe"
HERE = OUT / "practice"
STATE = 66 * 4                     # bytes of judge and score in a recorded play, see judge_state.hpp
ROUND = re.compile(r"Practice: round (\d+) of song (\d+) (\d+), (\d+) to (\d+) ms, frames (\d+) to (\d+): (\d+) notes, (\d+) (\d+) (\d+) (\d+), sum (\w+)")
WHOLE = re.compile(r"Part of song (\d+) (\d+), (\d+) to (\d+) ms: (\d+) notes, (\d+) (\d+) (\d+) (\d+), sum (\w+)")


def run(name, *options, sets=(), ini="", timeout=100, quick=True):
    """Runs the game in a folder of its own, without a display. Returns the exit code, the log and the folder."""
    folder = HERE / name
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    shutil.copyfile(OUT / "pc/card.sav", folder / "arcade.sav")
    (folder / "pc.ini").write_text("list.open=1\n" + ini)
    env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")},
               ASAN_OPTIONS="new_delete_type_mismatch=0:alloc_dealloc_mismatch=0")   # as test_arcade.py has it
    try:
        code = subprocess.run([str(EXE), "--headless", *(["--quick"] if quick else []), "--profile", str(folder), *[x for s in sets for x in ("--set", s)], *map(str, options)],
                              env=env, cwd=folder, creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS, timeout=timeout).returncode
    except subprocess.TimeoutExpired:
        code = "timeout"
    log = folder / "arcade.log"
    return code, log.read_text(errors="replace") if log.exists() else "", folder


def fine(code, log):
    """Whether a run has ended as it should."""
    return code == 0 and log.rstrip().endswith("Ended") and "Failed" not in log and "Stopped" not in log


def recorded(path):
    """A play of `test_whole.py`: song, difficulty, item, the time of each note by lane, and the switches of each frame."""
    data, at = pathlib.Path(path).read_bytes(), 0

    def take(fmt):
        """The next values from the file."""
        nonlocal at
        v = struct.unpack_from("<" + fmt, data, at)
        at += struct.calcsize("<" + fmt)
        return v
    _, song, difficulty, item, _ = take("5i")
    tempos = take("i")[0]
    at += 8 * tempos
    lanes = []
    for _ in range(take("i")[0]):
        n = take("i")[0]
        lanes.append([struct.unpack_from("<f", data, at + 0x11C * k + 0xB0)[0] for k in range(n)])
        at += 0x11C * n
    frames = take("i")[0]
    at += STATE
    held = [struct.unpack_from("<i", data, at + (4 + STATE) * f)[0] for f in range(frames)]
    return song, difficulty, item, lanes, held


def quiet(lanes, held, wanted):
    """A time near `wanted` at which a part can begin or end: no note for a while before it, and no switch down.

    Otherwise a press of the whole song could belong to a note before the part, which practice hits by itself."""
    notes = sorted(t for lane in lanes for t in lane)
    for t in sorted((t for t in notes if t > 6000), key=lambda t: abs(t - wanted)):
        before = [n for n in notes if n < t]
        frame = int(t * 60 / 1000)
        if (not before or t - before[-1] > 700) and not any(held[max(0, frame - 40):frame - 12]):
            return int(t) - 1
    return None


def grades():
    """Practice against whole songs."""
    jobs = []
    for path in sorted((OUT / "traces").glob("*-0.trace")):
        song, difficulty, _, lanes, held = recorded(path)
        last = max((lane[-1] for lane in lanes if lane), default=0)
        start, end = quiet(lanes, held, last * .35), quiet(lanes, held, last * .6)
        if start and end and end - start > 3000:
            jobs.append((song, difficulty, start, end, held))
    HERE.mkdir(parents=True, exist_ok=True)

    def one(job, late=0):
        """One chart: the whole song, and practice of its part. Returns what is different, the rounds and the notes."""
        song, difficulty, start, end, held = job
        name = f"grades-{song}-{difficulty}-{late}"
        file = HERE / (name + ".txt")
        file.write_text(" ".join(map(str, held)))
        slow = HERE / (name + "-late.txt")
        slow.write_text(" ".join(map(str, [0] * late + held)))
        both = f"test.song={song}:{difficulty}", "--fast", "--auto", "--list", "." * 900
        length = int((end - start) * .06) + 200
        whole = run(name + "-whole", *both[1:], "--frames", 3700 + int(end * .06), sets=(both[0], f"test.input={file}", f"test.part={start} {end}"))
        some = run(name, *both[1:], "--panel", "DB", "--frames", 3700 + 4 * length, ini=f"practice.{song}-{difficulty}={start} {end}\n",
                   sets=(both[0], "test.practice=1", f"test.input={slow}"))
        want, rounds = WHOLE.findall(whole[1]), ROUND.findall(some[1])
        if not fine(*whole[:2]) or not fine(*some[:2]) or len(want) != 1 or len(rounds) < 3:
            return f"{song} {difficulty}: exit codes {whole[0]} {some[0]}, {len(want)} times whole, {len(rounds)} rounds", 0, 0
        wrong = [r for r in rounds if r[7:] != want[0][4:]]
        return f"{song} {difficulty}, {start} to {end} ms: {want[0][4:]} in the song, {wrong[0][7:]} in round {wrong[0][0]}" if wrong else None, len(rounds), int(want[0][4])
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        out = list(pool.map(one, jobs))
        control = list(pool.map(lambda j: one(j, 3), jobs[:4]))
    wrong = [r[0] for r in out if r[0]]
    noticed = sum(1 for r in control if r[0] and "in round" in r[0])
    if noticed < 3:
        wrong.append(f"the control: only {noticed} of {len(control)} late players were noticed")
    if len(jobs) < 12:
        wrong.append(f"only {len(jobs)} charts have such a part")
    return f"{len(jobs)} parts, {sum(r[1] for r in out)} rounds, {sum(r[2] for r in out)} notes, the same as in the whole song; {noticed} of {len(control)} controls noticed", wrong


LIST = ("--fast", "--auto", "--list", "." * 900)      # waits in the song list until the test takes a song, and after it
SONG = "411:2"


def menu_key(*frames):
    """Presses the key for the menu so many frames after a song's screen has opened."""
    return [x for f in frames for x in ("--repeat", f"CGameMainTask+{f}-{f + 3}:90000:1024")]


def card():
    """Nothing counts, and a song that is played for real afterwards is the usual one."""
    HERE.mkdir(parents=True, exist_ok=True)
    held = HERE / "card.txt"
    dice = random.Random(5)
    held.write_text(" ".join(str(1 << dice.choice((4, 9)) if n % 12 < 4 else 0) for n in range(9000)))
    given = f"test.song={SONG}", f"test.input={held}", "link.record=1"
    item = "--repeat", "CDifficultyTask+60-63:900:8", "--repeat", "CDifficultyTask+90-93:900:2"
    jobs = {"pause": (given, [*item, *menu_key(1100, 2600), "--panel", "DDB" ">BRRRRRRE" "DB" "DDDDB", "--frames", 7000]),
            "list": ((*given, "test.practice=1"), [*item, *menu_key(2200), "--panel", ">BRRRRRRRE" "DB" "DDDDB", "--frames", 7000]),
            "real": ((*given, "test.practice=1"), [*menu_key(2200), "--panel", ">BRRRRRRRE" "DB" "DDDB", "--frames", 14000]),
            "usual": (given, ["--frames", 11000]),
            # An ordinary game of three songs, and with recorded friends switched on, who stay away.
            "game": ((*given, "test.practice=1"), ["--auto", *menu_key(2200), "--panel", ">BRRRRRRRE" "DB" "DDDDB", "--frames", 16000]),
            "friends": ((*given, "test.practice=1", "link.play=1"), [*menu_key(2200), "--panel", ">BRRRRRRRE" "DB" "DDDDB", "--frames", 7000])}
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        runs = dict(zip(jobs, pool.map(lambda n: run("card-" + n, *LIST, *jobs[n][1], sets=jobs[n][0], quick=n != "game"), jobs)))
    wrong = [f"{n}: exit code {r[0]}" for n, r in runs.items() if not fine(*r[:2])]
    before = (OUT / "pc/card.sav").read_bytes()
    for n in ("pause", "list", "game", "friends"):
        code, log, folder = runs[n]
        if n in ("game", "friends"):                           # without an item, as nobody presses for one
            log += "\nItem"
        if len(ROUND.findall(log)) < 2 or "the card is as before" not in log or "Item" not in log or (folder / "arcade.sav").read_bytes() != before:
            wrong.append(f"{n}: {len(ROUND.findall(log))} rounds, " + ", ".join(re.findall(r"the card is \S+ ?\S*|Item \d+ is used up", log)))
        if "CResultTask" in log or "Play kept" in log or not re.search(r"is over[\s\S]*Start CSelectMusicTask", log):
            wrong.append(f"{n}: a result, a kept play, or no way back to the list")
    kept = {n: re.findall(r"Play kept: \S+ (\d+ frames), \d+ bytes, (\d+ points)", runs[n][1])[:1] for n in ("real", "usual")}
    if kept["real"] != kept["usual"] or not kept["usual"] or len(ROUND.findall(runs["real"][1])) < 2 or runs["real"][1].count("Start CResultTask") < 1:
        wrong.append(f"for real: {kept}")
    return f"left twice with the card as before, then {' '.join(kept['usual'][0]) if kept['usual'] else 'nothing'} with and without practice before", wrong


def pages():
    """What the player does on the page."""
    # Each: letters, what the settings have afterwards, and how many rounds there are at least. The end of this song is at 94,6 s.
    jobs = {"ends": (">>>>>E" "DB", None, 1),                       # start as it was at first, 0, and the end of the song
            "last": (">>>>>LLLLLLLLB" "DB", None, 3),               # only the last eight beats, with the end of the song
            "first": ("RRRRRRE" "LLLLLLLLLB" "DB", None, 3),        # begins with the first frame
            "turned": (">BRRRRRRRREB" "DB", None, 2),               # a start where the end is: that moves on
            "refused": ("<<EDB", None, 1),                          # an end at the beginning is no part
            "listens": (">U" + "." * 40 + "BU" + "RRRRRRRRE" "DB", None, 2),
            "lead": (">>BRRRRRRE" "DDRRUB", 3, 2)}
    with concurrent.futures.ThreadPoolExecutor(7) as pool:
        runs = dict(zip(jobs, pool.map(lambda n: run("pages-" + n, *LIST, "--panel", jobs[n][0], "--frames", 10500 if n in ("ends", "refused") else 6500,
                                                     sets=(f"test.song={SONG}", "test.practice=1")), jobs)))
    wrong, parts = [], {}
    for n, (code, log, folder) in runs.items():
        rounds = ROUND.findall(log)
        ini = dict(x.split("=", 1) for x in (folder / "pc.ini").read_text().splitlines() if "=" in x)
        if not fine(code, log) or len(rounds) < jobs[n][2] or "CResultTask" in log:
            wrong.append(f"{n}: exit code {code}, {len(rounds)} rounds, {'a' if 'CResultTask' in log else 'no'} result")
            continue
        parts[n] = tuple(map(int, rounds[0][3:7]))
        if ini.get("practice." + SONG.replace(":", "-")) != "%d %d" % parts[n][:2] or ini.get("practice.lead") != (str(jobs[n][1]) if jobs[n][1] else None):
            wrong.append(f"{n}: {ini}")
        if len({r[3:8] for r in rounds}) > 1:
            wrong.append(f"{n}: the rounds are not alike")
    if not wrong:
        end = parts["ends"][1]
        for n, true in (("ends", parts["ends"][0] == 0 and end > 90000 and parts["ends"] == parts["refused"]), ("last", parts["last"][1] == end and 3000 < end - parts["last"][0] < 4500),
                        ("first", parts["first"][0] == 0 and parts["first"][2] == 1 and 1500 < parts["first"][1] < 4000),
                        ("turned", parts["turned"][0] > 0 and parts["turned"][1] - parts["turned"][0] > 5000), ("listens", parts["listens"][0] > 4000),
                        ("lead", parts["lead"][0] * .06 - parts["lead"][2] > 300)):
            if not true:
                wrong.append(f"{n}: {parts[n]}")
    return f"{len(jobs)} ways to set a part, {sum(len(ROUND.findall(r[1])) for r in runs.values())} rounds", wrong


def wild():
    """Presses anything."""
    charts = [(p.stem.split("-")[0], p.stem.split("-")[1]) for p in sorted((OUT / "traces").glob("*.trace"))]

    def one(n):
        """One chart."""
        dice = random.Random(n)
        letters = "".join(dice.choices("LRUDBE<>M.", (6, 6, 2, 5, 5, 3, 3, 3, 1, 1), k=900))
        item = [x for k in range(dice.randrange(12)) for x in ("--repeat", f"CDifficultyTask+{50 + 12 * k}-{53 + 12 * k}:9000:{8 if k < 1 else 2}")]
        keys = "--repeat", f"CGameMainTask+700-90000:{dice.randrange(150, 500)}:1024"
        code, log, _ = run(f"wild-{n}", *LIST, *item, *keys, "--panel", letters, "--frames", 14000, sets=("test.song=%s:%s" % charts[n], "test.practice=1"))
        return code, log, len(ROUND.findall(log))
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        runs = list(pool.map(one, range(len(charts))))
    wrong = [f"{charts[n]}: exit code {r[0]}" for n, r in enumerate(runs) if not fine(*r[:2]) or "different" in r[1]]
    if sum(r[2] for r in runs) < 30:
        wrong.append("hardly any rounds")
    return f"{len(runs)} charts, {sum(r[2] for r in runs)} rounds", wrong


def sound():
    """The music of the rounds, in real time."""
    import numpy as np
    import test_records
    import test_sound
    number = next(n for n, (_, _, charts) in test_records.catalog().items() if charts[1] == test_sound.CHART)
    tape = HERE / "tape.raw"
    code, log, _ = run("sound", "--auto", "--list", "." * 900, "--panel", "DB", "--frames", 6600, ini=f"practice.{number}-1=10000 16000\n",
                       sets=(f"test.song={number}:1", "test.practice=1", "sound.way=1", f"sound.tape={tape}", "volume.effects=0"))
    rounds = ROUND.findall(log)
    if not fine(code, log) or len(rounds) < 3:
        return f"exit code {code}, {len(rounds)} rounds", ["it does not run"]
    first, final = int(rounds[0][5]), int(rounds[0][6])
    mixed = np.fromfile(tape, "<f4").reshape(-1, 2)[:, 0].astype(float)
    tape.unlink()
    rate, size, n = 48000, 9600, 1 << 22
    whole = test_sound.music(test_sound.SONG + "_BGM.wav") + test_sound.music(test_sound.SONG + "_SHOT.wav")
    parts, places = np.fft.rfft(whole, n), []
    for at in range(len(mixed) - (final - first) * 4 * rate // 60, len(mixed) - 4 * size, size):
        piece = mixed[at:at + size]
        found = np.fft.irfft(parts * np.conj(np.fft.rfft(piece, n)), n)[:len(whole) - size]
        k = int(found.argmax())
        likeness = found[k] / np.sqrt((piece ** 2).sum() * (whole[k:k + size] ** 2).sum() + 1e-9)
        if likeness > .8:                                      # not while it fades
            places.append((at / rate, k / rate))
    # Where the song would have begun, if it had not gone back: it is earlier or later by a whole number of rounds.
    length = (final - first) / 60
    begun = np.array([a - b for a, b in places])
    off = (begun - begun[0]) / length
    late = np.abs(off - np.round(off)) * length * 1000
    wrong = [] if len(places) > 40 and late.max() < 20 and len(set(np.round(off))) >= 3 else [f"{len(places)} places, up to {late.max():.0f} ms away, {sorted(set(np.round(off)))}"]
    silent = max(map(len, "".join("1" if abs(v) < 1e-5 else "0" for v in mixed[-int(length * 3 * rate)::8]).split("0"))) * 8 / 48
    if silent > 60:
        wrong.append(f"silent for {silent:.0f} ms")
    return f"{len(rounds)} rounds, {len(places)} pieces of music within {late.max():.0f} ms of their place, never silent for more than {silent:.0f} ms", wrong


PARTS = {"grades": grades, "card": card, "pages": pages, "wild": wild, "sound": sound}


def main():
    """Runs the parts. Returns 1 when something is wrong."""
    global EXE
    faults, names = 0, sys.argv[1:]
    if "--exe" in names:
        at = names.index("--exe")
        EXE = pathlib.Path(names[at + 1]).resolve()
        del names[at:at + 2]
    for name in names or PARTS:
        clock = time.time()
        told, wrong = PARTS[name]()
        print(f"{'FAIL' if wrong else 'ok  '} {name}: {told}, {time.time() - clock:.0f} s", flush=True)
        for w in wrong[:12]:
            print("    ", w)
        faults += len(wrong)
    return int(bool(faults))


if __name__ == "__main__":
    sys.exit(main())
