"""Custom songs: the editor, what it writes, the game that plays it, the live picture, and scores.

    python decomp/tests/test_custom.py            # 3 minutes
    python decomp/tests/test_custom.py --seen     # the live picture on the graphics card too

Build gc471_pc, gc471_arcade, gc471_editor, gc471_songcheck and gc471_songmake first, and run `test_pc.py` once, whose card is used. All music is made here.

1. Tempo: clicks at known times are found. Notes come 4.5 ms before them, as in the arcade's own songs (`kPulseLate`), to within 2 ms.
2. Random songs: every chart passes the game's check, and is read again as it was written.
3. Damaged songs: each one opens or is refused, in the editor and in the check, and the game leaves out the bad ones and plays on.
4. The editor by a script: placing, moving, copying, undo, drafts, sections, recording, saving, opening, and the copy of a song that was not saved.
5. A robot plays what the editor has made, with the game's own judge: every note GREAT. Control: five frames late, hardly any.
6. Scores follow the song and not its number, the card stays as it is, and a damaged `custom.sav` is set aside. Their folder in the song list, and that they
   unlock nothing.
7. A song whose parts are known: the editor finds them and the chorus, and leaves the first seconds free. The easier levels have no empty bar and no long note
   that goes over a bar line. Bars of silence before the music take everything along.
8. An AI program that works in the editor by MCP, with the protocol of 2026-07-28 and older ones: every tool, mistakes, two programs at once, broken lines, the switch.
9. Harmful songs: well formed, but the game would write where it must not. Music that cannot be read.
10. `--seen`, the live picture: any moment, another chart, and it ends with the editor. Also for an AI program.
"""
import concurrent.futures
import json
import math
import mmap
import os
import pathlib
import random
import re
import shutil
import struct
import subprocess
import sys
import time
import wave
import zipfile

from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from test_pc import BUILD, OUT, game_data  # noqa: E402
from test_switch_pack import SONG, choices, small_pack  # noqa: E402

BIN, WORK = BUILD / "Release", OUT / "custom"
U, D, L, R, B = 1, 2, 4, 8, 16                                          # what is held on a booster
STICK = {0: R, 1: R | U, 2: U, 3: U | L, 4: L, 5: L | D, 6: D, 7: D | R}
faults = 0


def ok(good, what):
    """Says how a check went, and counts the faults."""
    global faults
    faults += not good
    print("ok  " if good else "FAIL", what, flush=True)


def call(program, *args, timeout=170, **more):
    """Runs one of the tools. Returns its exit code and what it has said."""
    r = subprocess.run([str(BIN / program), *map(str, args)], capture_output=True, encoding="utf-8", errors="replace", timeout=timeout,
                       env=dict(game_data(), **more))
    return r.returncode, r.stdout


def game(name, folder, *settings, frames=7000, exe="gc471_pc.exe", args=("--quick", "--free", "1"), keep=False, switch=None):
    """Plays in the regular game with a folder of songs, and with one of Switch songs if `switch` names it. Returns its folder, exit code and log."""
    f = WORK / name
    if not keep:
        shutil.rmtree(f, ignore_errors=True)
    f.mkdir(parents=True, exist_ok=True)
    if not (f / "arcade.sav").exists():
        shutil.copyfile(OUT / "pc/card.sav", f / "arcade.sav")
    (f / "pc.ini").write_text("\n".join(("test.seed=471", *settings)) + "\n")
    env = dict(game_data(), **{k: str(f) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")}, GC_CUSTOM_DIR=str(folder), GC_SWITCH_DIR=str(switch or ""))
    code = subprocess.run([str(BIN / exe), "--headless", "--fast", *args, "--profile", str(f), "--frames", str(frames)], env=env, cwd=f, timeout=300).returncode
    return f, code, (f / "arcade.log").read_text(errors="replace")


def edit(name, script, keep=False):
    """Runs the editor with a script, in a folder of its own. Returns that folder, the exit code and what it has said."""
    f = WORK / name
    if not keep:
        shutil.rmtree(f, ignore_errors=True)
    f.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(BIN / "Editor.exe", f / "Editor.exe")               # without the game beside it: no live picture
    (f / "script.txt").write_text(script.replace("{F}", f.as_posix()).replace("{W}", WORK.as_posix()), encoding="utf-8")
    code = subprocess.run([str(f / "Editor.exe"), "--script", str(f / "script.txt")], env=game_data(), cwd=f, timeout=170).returncode
    return f, code, (f / "script.txt.log").read_text(encoding="utf-8", errors="replace")


def robot(song, d, late=0):
    """What two hands have to hold in every frame of a difficulty, from the notes that the editor keeps in the file."""
    about = json.loads(zipfile.ZipFile(song).read("editor/song.json"))
    beat, notes = 60000 / about["tempo"], []
    for word in about["notes"][d].split():
        at, kind, length, way = re.match(r"(\d+)([a-zA-Z])(\d*)(?:/(\d))?", word).groups()
        notes.append((int(at), kind, int(length or 0), int(way or 0)))
    out, hand = [0] * (int(about["end"] * 60) + 400), 0

    def frame(at):
        """The frame of a place."""
        return round(at / 48 * beat * .06) + late

    def hold(first, last, what):
        """Holds something for some frames."""
        for n in range(first, min(last, len(out))):
            out[n] |= what
    for k, (at, kind, length, way) in enumerate(notes):
        f, after = frame(at), frame(notes[k + 1][0]) if k + 1 < len(notes) else frame(at) + 30
        end, short, side = frame(at + length), f + min(4, max(2, after - f - 2)), 5 * hand
        if kind in "oa":
            hold(f, short, B << side)
        elif kind == "x":
            hold(f, short, B | B << 5)
        elif kind == "S":
            hold(f, short, STICK[way] << side)
        elif kind == "D":
            hold(f, short, U | U << 5 if way == 2 else L | R << 5 if way == 0 else R | L << 5)
        elif kind == "H":
            hold(f, end + 2, B << side)
        elif kind == "C":
            hold(f, end + 2, B | B << 5)
        elif kind == "V":
            hold(f, end + 2, STICK[way] << side)
        elif kind == "W":
            for i, g in enumerate(range(f, end + 1, 4)):
                hold(g, min(g + 4, end + 2), (L if i % 2 else R) << side)
        elif kind == "B":
            for i, g in enumerate(range(f, end + 1, 5)):
                hold(g, g + 3, B << 5 * (i % 2))
        if kind in "oaSHVW":
            hand ^= 1
    return " ".join(map(str, out))


def tempo():
    """Part 1. Returns the music for the others."""
    for bpm, first in ((150, .8), (128, .5), (174, 1.234), (87.5, .3)):
        file = WORK / f"clicks-{bpm}.wav"
        call("SongMake.exe", "--clicks", bpm, first, file)
        _, said = call("SongMake.exe", "--pulse", file)
        _, found, start, _ = said.splitlines()[0].split("\t")
        beat = 60 / float(found)
        away = ((float(start) - first + beat / 2) % beat - beat / 2) * 1000
        ok(min(abs(float(found) / bpm - k) for k in (1, 2)) < 1e-3 and abs(away + 4.5) < 2, f"clicks at {bpm} BPM: {found}, notes {-away:.1f} ms before them")
    return WORK / "clicks-150.wav"


def wild():
    """Part 2."""
    (WORK / "wild").mkdir(exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        for code, said in pool.map(lambda n: call("SongMake.exe", "--wild", n, 60, *([WORK / "wild"] if n == 1 else [])), range(1, 5)):
            ok(code == 0 and "all fine" in said, "60 random songs: " + said.splitlines()[0])


def damaged(song):
    """Part 3."""
    with zipfile.ZipFile(song) as z:
        whole = {n: z.read(n) for n in z.namelist() if not n.startswith("editor/source")}
    dice, folder, files = random.Random(7), WORK / "damaged", []
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir()
    for i in range(240):
        parts = dict(whole)
        name = dice.choice(sorted(parts))
        b = bytearray(parts[name])
        if i % 4 == 0:
            b = b[:dice.randrange(len(b))]
        else:
            for _ in range(dice.choice((1, 3, 30))):
                b[dice.randrange(len(b))] = dice.choice((0, 255, 127, 128, dice.randrange(256)))
        parts[name] = bytes(b)
        about = json.loads(parts["song.json"]) if name != "song.json" else None
        if about:                                                      # an id for each, or the game takes only the first one
            parts["song.json"] = json.dumps(dict(about, id=f"damaged-{i:04d}")).encode()
        files.append(folder / f"{i:03d}.gcsong")
        with zipfile.ZipFile(files[-1], "w") as z:
            for n, data in parts.items():
                z.writestr(n, data)
    (folder / "list.txt").write_text("\n".join(map(str, files)), encoding="utf-8")
    code, said = call("SongMake.exe", "--look", folder / "list.txt")
    ok(code == 0 and "refused" in said, "the editor looks at 240 damaged songs: " + next((x for x in said.splitlines() if "refused" in x), said[-200:]))
    code, said = call("SongCheck.exe", *files)
    good, bad = said.count("ok\t"), said.count("no\t")
    ok(code in (0, 1) and good + bad == 240 and bad > 20, f"the check says something about each: {good} good, {bad} not")
    _, code, log = game("game-damaged", folder, frames=5000)
    silent = len(re.findall(r"\tthe music (?!is missing)", said))       # the game plays those without music
    twice = log.count("the same song is there twice")                  # two whose song.json was hit and is still good have the same id
    ok(code == 0 and log.count("is left out") == bad - silent + twice and f"Custom songs: {good + silent - twice} of 240" in log, "the game leaves out the same ones, and goes on")


def editor(music):
    """Part 4. Returns a song that it has made."""
    f, code, said = edit("editor", f"""
open "{music.as_posix()}"
expect tempo 150
expect page 1
there "Tap the beat"
turn 2
go 0
lane note 192
expect text 192o
press Critical
lane note 240
expect text 240x
key 5
lanedrag note 288 360
expect text 288H72
key 3
lanedrag note 408 408 up
expect text 408S/2
laneright note 240
expect notes 3
ctrl Z
expect notes 4
press "Redo (Ctrl+Y)"
expect notes 3
press "Undo (Ctrl+Z)"
lane note 192
lanedrag note 192 216
expect text 216o
ctrl Z
lanedrag note 170 430 frame
expect chosen 4
ctrl C
go 6.4
ctrl V
expect notes 8
expect text 768o
ctrl A
key M
key 46
expect notes 0
ctrl Z
expect notes 8
key 1
lane note 306
expect problems 1
ctrl Z
expect problems 0
ctrl A
key 46
press Simple
go 8
key R
wait 300
keydown 32
wait 40
keyup 32
wait 400
keydown D
wait 700
keyup D
wait 200
key 27
expect notes 2
ctrl A
key 46
press Extra
press "Draft from the music"
press Hard
press "Draft from the music"
expect problems 0
press "Make the easier levels"
level 0
expect problems 0
level 1
expect problems 0
turn 3
ctrl 0
press "New stage"
press "Out of the arcade"
press "New stage"
press "A mix of both"
press "New stage"
press Sceneries
lane section 300
expect section 0
go 12.8
press Stage
press "Split the section at the playhead"
lanedrag section 1536 1920
press "search1"
type "knife"
key 13
press "Knife storm"
press "Shuffle"
press "Energy: Wild"
press "How it begins"
press Shatter
press Arcade
press "search2"
type "invade"
press "Invade You"
press "Colors: Mine"
press Gold
press Objects
press "search3"
type "skull"
key 13
press Skull
press Where
press "Ride through it"
press Size
press Huge
press Rainbow
press Effects
press "Effects for the whole song"
expect dialog 1
press Replace
expect dialog 0
ctrl Z
press Stage
press "Remove all effects"
expect effects 0
go 9.6
press "Zoom punch"
press Flash
lane effect 1920
expect effects 3
lanedrag effect 1930 2122
press Kind
press Text
press words
ctrl A
type "HELLO|WORLD 1"
key 13
ctrl C
go 20
ctrl V
expect effects 4
key 39
press "Duplicate after it"
expect effects 5
key 46
expect effects 4
press Song
press "÷ 2"
expect tempo 75
press "× 2"
expect tempo 150
press title
ctrl A
type "Clicks"
key 13
press Checks
there "Put into the game"
saveas "{{F}}/song.gcsong"
expect dirty 0
open "{{F}}/song.gcsong"
expect tempo 150
say
project
""".replace("{{F}}", "{F}"))
    ok(code == 0 and said.rstrip().endswith("END"), "the editor does what a script wants" + "".join("\n     " + x for x in said.splitlines() if x.startswith("FAIL")))
    song = f / "song.gcsong"
    kept = json.loads(zipfile.ZipFile(song).read("editor/song.json"))
    look = kept["sections"][1]
    texts = [x["object"] for x in kept["moments"] if x["kind"] == 15]
    ok(look.get("from", "").startswith("ac_"), f"a section has a stage of the arcade: {look.get('from')}")
    ok(any(x["object"] == "Skull" and x["size"] == 4 for x in look.get("extra", [])) and "HELLO|WORLD 1" in texts, "a section has an added object, and an effect has words")
    counts = [len([w for w in n.split() if "a" not in w]) for n in kept["notes"]]
    ok(all(c > 15 for c in counts) and counts[0] < counts[1] < counts[2] <= counts[3] * 1.2, f"the drafts have {counts} notes")
    code, said = call("SongCheck.exe", song)
    ok(code == 0, "the check takes the song")
    again = f / "again.gcsong"
    call("SongMake.exe", "--again", song, again)
    with zipfile.ZipFile(song) as a, zipfile.ZipFile(again) as b:
        ok(all(a.read(n) == b.read(n) for n in a.namelist()) and a.namelist() == b.namelist(), "opened and saved again it is the same, byte for byte")
    with concurrent.futures.ThreadPoolExecutor(4) as pool:             # somebody who presses anything, and what comes of it has to be a song
        def presses(seed):
            """One of them, by a number."""
            f, code, said = edit(f"monkey-{seed}", f'open "{music.as_posix()}"\nturn 2\npress "Draft from the music"\nmonkey {seed} 500\nkey 27\nkey 27\nsaveas "{{F}}/song.gcsong"\nopen "{{F}}/song.gcsong"\n')
            return code, said, *call("SongMake.exe", "--again", f / "song.gcsong", f / "again.gcsong")
        for code, said, code2, said2 in pool.map(presses, range(1, 9)):
            ok(code == 0 and "END" in said and code2 == 0, "500 random clicks and keys" + "".join("\n     " + x for x in (said + said2).splitlines() if x.startswith("FAIL") or "WRONG" in x))
    edit("rescue", f'open "{music.as_posix()}"\nturn 2\npress "Draft from the music"\nguard\nwait 4000\n')
    f, code, said = edit("rescue", "wait 300\nexpect dialog 1\nkey 13\nexpect dirty 1\nexpect problems 0\nexpect page 2\n", keep=True)
    ok(code == 0 and "FAIL" not in said, "a song that was not saved is offered the next time")
    shutil.rmtree(f)
    edit("rescue", f'open "{music.as_posix()}"\nturn 2\npress "Draft from the music"\nguard\nwait 4000\n')
    copies = f / "MySongs/recovery"
    first = [p.name for p in copies.glob("*.gcsong")]
    _, code, said = edit("rescue", f'wait 300\nexpect dialog 1\npress "Later"\nopen "{song.as_posix()}"\nsaveas "{{F}}/other.gcsong"\nwait 300\nguard\n', keep=True)
    _, code2, said2 = edit("rescue", "wait 300\nexpect dialog 1\n", keep=True)
    ok(code == code2 == 0 and "FAIL" not in said + said2 and len(first) == 1 and (copies / first[0]).exists(), "it stays when the player says later, saves another song and closes the editor")
    _, code, said = edit("rescue", 'wait 300\npress "Open it"\nwait 1500\nsaveas "{F}/rescued.gcsong"\nwait 500\n', keep=True)
    ok(code == 0 and not list(copies.glob("*.gcsong")) and (f / "rescued.gcsong").exists(), "and it goes when its song was saved")
    # A song of the editor whose sections are gone.
    with zipfile.ZipFile(song) as z, zipfile.ZipFile(WORK / "bare.gcsong", "w") as out:
        for n in z.namelist():
            data = z.read(n)
            out.writestr(n, json.dumps(dict(json.loads(data), sections=[], kept=0)) if n == "editor/song.json" else data)
    _, code, said = edit("bare", f'open "{(WORK / "bare.gcsong").as_posix()}"\nturn 3\npress "Scenes"\npress "Arcade"\nthere\nlane section 96\nsaveas "{{F}}/bare.gcsong"\n')
    ok(code == 0 and "END" in said, "a song without sections opens with one")
    return song


def harmful(song):
    """Part 9. Charts that are well formed, and would make the game write where it must not. The check has to see what the game makes of them."""
    with zipfile.ZipFile(song) as z:
        whole = {n: z.read(n) for n in z.namelist() if not n.startswith("editor/")}
    hard, folder = whole["hard.dat"], WORK / "harmful"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir()

    def word(n):
        """A number as charts have it."""
        return struct.pack(">i", n)

    def at(k):
        """Where a section begins."""
        return struct.unpack_from(">I", hard, k * 4)[0]
    slots = [k for k in range(at(0) // 4) if not (k == 10 and at(0) == 52) and k != 12]
    notes = [(at(3) + 8 + i * 99, *struct.unpack_from(">iBB", hard, at(3) + 8 + i * 99)) for i in range(struct.unpack_from(">i", hard, at(3) + 4)[0])]

    def grown(place, more, count=None, by=0, half=False, base=None):
        """The chart with more bytes at a place, and a count that goes with them."""
        base = base or hard
        out = bytearray(base[:place] + more + base[place:])
        for k in slots:
            if at(k) >= place:
                struct.pack_into(">I", out, k * 4, at(k) + len(more))
        if count is not None:
            form = ">h" if half else ">i"
            struct.pack_into(form, out, count, struct.unpack_from(form, hard, count)[0] + by)
        return bytes(out)

    def kind(n):
        """A usual note becomes one of another kind."""
        out = bytearray(hard)
        out[next(p for p, _, k, free in notes if k == 1 and not free) + 4] = n
        return bytes(out)
    held = next((p, ms) for p, ms, k, free in notes if k == 1 and not free)
    hard = bytearray(hard)                                             # a usual note is held for two beats from here on
    hard[held[0] + 4] = 3
    struct.pack_into(">f", hard, held[0] + 51, 2)
    hard = bytes(hard)
    slow = bytearray(hard)
    struct.pack_into(">f", slow, held[0] + 51, 5)
    size, corners = 16, struct.unpack_from(">i", hard, at(2))[0]
    path = [struct.unpack_from(">ifff", hard, at(2) + 4 + i * size) for i in range(corners)]
    jump = max(i for i in range(1, corners - 1) if path[i][0] <= held[1] + 60)
    far = b"".join(struct.pack(">ifff", path[jump][0], path[jump][1] + 900 * (q % 2 == 0), *path[jump][2:]) for q in range(8))
    # The tempo of the note twice at the same time: the game takes another one of them than a quick look would.
    tempos = at(0) + 12
    twice = bytearray(grown(tempos + 2 + 8, word(held[1]) + word(10) + word(held[1]) + word(1000), tempos, 2, True, bytes(slow)))
    models = at(9) + 4
    for _ in range(struct.unpack_from(">i", hard, at(9))[0]):
        models += 1 + hard[models]
    moves = next((pathlib.Path(game_data()["GC471_GAME_DIR"]) / "data/model").glob("*.tusc")).stem.encode()
    motion = bytearray(grown(models + 4, bytes([len(moves)]) + moves, models, 1))
    struct.pack_into(">ii", motion, models + 4 + 1 + len(moves) + 4, 0, 0)  # the first object gets the first model and the first motion
    many = len(notes)
    flood = hard[held[0]:held[0] + 99]
    flood = flood[:51] + struct.pack(">f", 60) + flood[55:]
    size_, first = 59, at(4) + 4                                       # cameras: each has to ask the one before
    cameras = struct.unpack_from(">i", hard, at(4))[0]
    last = hard[first + (cameras - 1) * size_:first + cameras * size_]
    end = struct.unpack_from(">i", last)[0]
    row = b"".join(word(end + 1 + k) + b"\x02" + last[5:] for k in range(50000))
    # A note whose end lies within one millisecond in which the route goes very far: the last digit decides how many points that are.
    fine = bytearray(hard)
    struct.pack_into(">ff", fine, at(0), 410, 410)
    struct.pack_into(">i", fine, tempos + 2 + 4, 24)
    final = notes[-1][0]
    struct.pack_into(">i", fine, final, 318480)
    fine[final + 4:final + 6] = b"\x03\x00"
    struct.pack_into(">f", fine, final + 51, 13.446818351745605)
    x, y, z = path[-1][1:]
    fine = grown(at(2) + 4 + corners * size, b"".join(struct.pack(">ifff", t, p, y, z) for t, p in ((352097, x), (352098, x + 9600), (420000, x + 9600))), at(2), 3, base=bytes(fine))
    early = bytearray(hard)                                            # all corners in the second half come at the same moment
    for i in range(corners // 2, corners):
        struct.pack_into(">i", early, at(2) + 4 + i * size, path[corners // 2][0])
    early = bytes(early)
    cases = {"nothing": {"hard.dat": hard}, "a size that overflows": {"hard_ext.dat": b"\x03\x7f\xff\xff\xff" + word(99999) + b"\x02" + word(200) + b"\xff" + b"\x7f" * 199},
             "a row of cameras": {"hard.dat": grown(first + cameras * size_, row, at(4), 50000)}, "the last digit": {"hard.dat": fine}, "behind the end": {"hard_ext.dat": b"\x03" + word(0) + word(99999) + b"\x02" + word(200) + b"\xff" + b"\x7f" * 199}, "kind 7": {"hard.dat": kind(7)}, "kind 8": {"hard.dat": kind(8)}, "kind 11": {"hard.dat": kind(11)}, "kind 13": {"hard.dat": kind(13)}, "a route that ends early": {"hard.dat": early},
             "a jump of the route": {"hard.dat": grown(at(2) + 4 + (jump + 1) * size, far, at(2), 8)}, "two tempos": {"hard.dat": bytes(twice)}, "a motion": {"hard.dat": bytes(motion)},
             "a flood of long notes": {"hard.dat": grown(held[0], flood * (19000 - many), at(3) + 4, 19000 - many)}}
    files = []
    for i, (name, change) in enumerate(cases.items()):
        parts = {**whole, **change}
        parts["song.json"] = json.dumps(dict(json.loads(whole["song.json"]), id=f"harmful-{i:04d}")).encode()
        files.append(folder / f"{i}.gcsong")
        with zipfile.ZipFile(files[-1], "w", zipfile.ZIP_DEFLATED) as z:
            for n, data in parts.items():
                z.writestr(n, data)
    began = time.time()
    said = {n: call("SongCheck.exe", f)[1].strip().split("\t")[-1] for n, f in zip(cases, files)}
    wanted = {"nothing": "sum", "a size that overflows": "behind its end", "a row of cameras": "cameras in a row", "the last digit": "longer part of the route", "behind the end": "behind its end", "kind 7": "kind of note", "kind 8": "kind of note", "kind 11": "kind of note", "kind 13": "kind of note", "a route that ends early": "route ends before", "a jump of the route": "longer part of the route", "two tempos": "longer part of the route", "a motion": "a motion", "a flood of long notes": "o"}
    ok(all(wanted[n] in s and ("level" in s) == (n == "nothing") for n, s in said.items()) and time.time() - began < 30, f"{len(cases) - 1} harmful songs are refused, and the one that they are made of is not, in {time.time() - began:.1f} s: {said}")
    _, code, log = game("game-harmful", folder, frames=5000)
    ok(code == 0 and log.count("is left out") == len(cases) - 1, "and the game leaves all of them out")
    # Music that cannot be read: Play.exe says so, and in the game it is silent. The game goes on.
    silent = WORK / "songs-silent"
    shutil.rmtree(silent, ignore_errors=True)
    silent.mkdir()
    name = next(n for n in whole if n.startswith("music."))
    with zipfile.ZipFile(silent / "a.gcsong", "w") as z:
        for n, data in whole.items():
            z.writestr(n, b"\0" * 16 + data[16:] if n == name else data)
    code, said = call("SongCheck.exe", silent / "a.gcsong")
    _, code2, log = game("game-silent", silent, "test.song=2000:2", frames=9000)
    ok(code == 1 and "music" in said and code2 == 0 and "the music is damaged" in log and "Start CResultTask" in log and "Failed" not in log, f"damaged music is found, and the game plays the song without it: {said.strip()[-60:]}")


def played(song):
    """Part 5."""
    folder = WORK / "songs-one"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir()
    shutil.copyfile(song, folder / "b.gcsong")

    def one(what):
        """One run of the robot."""
        d, late = what
        held = WORK / f"held-{d}-{late}.txt"
        held.write_text(robot(song, d, late))
        _, code, log = game(f"game-robot-{d}-{late}", folder, f"test.song=2000:{d}", f"test.input={held}", "test.part=0 60000", frames=9000)
        m = re.search(r"Part of song.*: (\d+) notes, (\d+) (\d+) (\d+) (\d+),", log)
        return d, late, code, [int(x) for x in m.groups()] if m else None
    with concurrent.futures.ThreadPoolExecutor(5) as pool:
        for d, late, code, found in pool.map(one, [(0, 0), (1, 0), (2, 0), (3, 0), (2, 5)]):
            if late:
                ok(found and found[4] < found[0] / 10, f"control, {late} frames late: {found}")
            else:
                ok(code == 0 and found and found[0] == found[4] > 15, f"the robot plays difficulty {d}: notes, MISS, GOOD, COOL, GREAT {found}")
    return folder


def records(f):
    """What is in `custom.sav`: {(song, kind, difficulty, sum of the chart): record}."""
    file = f / "custom.sav"
    if not file.exists():
        return None
    data = file.read_bytes()
    assert data[:8] == data[-8:] == b"GCCUS001"
    size, count = struct.unpack_from("<II", data, 8)
    at, out = 16, {}
    for _ in range(count):
        n = data[at]
        name = data[at + 1:at + 1 + n].decode()
        at += 1 + n
        key = struct.unpack_from("<iiI", data, at)
        out[(name, *key)] = struct.unpack_from("<6i", data, at + 12 + 0x20)
        at += 12 + size
    return out


def both(folder, empty):
    """Part 6 too: one card with a custom song and a song of the folder with Switch songs. Each has its own file, and the card has neither."""
    pack = WORK / "switch"
    shutil.rmtree(pack, ignore_errors=True)
    small_pack(pack)
    own, size = ("test.song=2000:2", f"test.input={WORK / 'held-2-0.txt'}"), (OUT / "pc/card.sav").stat().st_size
    f, code, log = game("game-both", folder, *own, frames=9000, switch=pack)
    first = records(f)
    ok(code == 0 and "1 songs, 1 avatars, 1 navigators" in log and "Custom songs: 1 of 1" in log and first, "a custom song with the folder of Switch songs there")
    f, code, _ = game("game-both", folder, f"list.place=0 {SONG} 1", "list.open=1", frames=30000, keep=True, switch=pack)
    then = choices(f)
    ok(code == 0 and then["songs"] == {SONG} and records(f) == first, f"then a Switch song: each score is in its own file {then}")
    ok((f / "arcade.sav").stat().st_size == size, "and the card has the same size as before")
    for what, songs, there in (("custom songs", empty, pack), ("Switch songs", folder, None), ("both", empty, None)):
        f, code, log = game("game-both", songs, args=("--free", "0"), keep=True, switch=there)
        ok(code == 0 and "cannot be read" not in log and "The first visit" not in log and records(f) == first and choices(f)["songs"] == {SONG} and
           (f / "arcade.sav").stat().st_size == size, f"without {what} the card goes on, and both scores are kept")
    f, code, _ = game("game-both", folder, *own, frames=9000, keep=True, switch=pack)
    last = records(f)
    ok(code == 0 and set(last) == set(first) and last != first and choices(f)["songs"] == {SONG}, "with both again the custom song goes on counting")


def scores(song, folder):
    """Part 6."""
    held = WORK / "held-2-0.txt"

    def go(songs, number, keep=True):
        """Plays the HARD chart once more."""
        return game("game-scores", songs, f"test.song={number}:2", f"test.input={held}", frames=9000, keep=keep)
    f, code, _ = go(folder, 2000, False)
    first = records(f)
    ok(code == 0 and first and any(k[1] == 6 and k[2] == 2 for k in first), "the score is in custom.sav")
    ok((f / "arcade.sav").stat().st_size == (OUT / "pc/card.sav").stat().st_size, "the card has the same size as before")
    two = WORK / "songs-two"
    shutil.rmtree(two, ignore_errors=True)
    two.mkdir()
    shutil.copyfile(song, two / "z renamed.gcsong")
    shutil.copyfile(WORK / "wild/wild-0.gcsong", two / "a.gcsong")
    f, code, _ = go(two, 2001)
    then = records(f)
    ok(code == 0 and set(first) <= set(then) and any(then[k] != v for k, v in first.items()), "under another name and number the same records go on")
    empty = WORK / "songs-none"
    empty.mkdir(exist_ok=True)
    f, code, _ = game("game-scores", empty, keep=True)
    ok(code == 0 and records(f) == then, "without the songs custom.sav stays as it is")
    f, code, log = game("game-scores", empty, exe="gc471_arcade.exe", args=("--auto",), keep=True)
    ok(code == 0 and "cannot be read" not in log, "the arcade program reads the card")
    (f / "custom.sav").write_bytes((f / "custom.sav").read_bytes()[:200])
    f, code, _ = go(folder, 2000)
    ok(code == 0 and (f / "custom.sav.unreadable").exists() and records(f), "a damaged custom.sav is set aside")
    both(folder, empty)
    # ---- Their folder in the song list: behind those of the arcade, with them alone. They are in no folder of the arcade, and no draw takes them.
    look = ("list.open=0", "list.place=0 65 0")
    _, code, log = game("game-folder", folder, *look, args=("--quick", "--auto", "--list", "..UBD" + "." * 40))
    rows = [int(n) for n in re.findall(r"List: tab 0, row (\d+)", log)][:6]
    ok(code == 0 and rows[2:5] == [50000, 50008, 50008] and 2000 in rows, f"a folder of their own, with the song in it: {rows}")
    _, code, log = game("game-folder-none", empty, *look, args=("--quick", "--auto", "--list", "." + "U." * 9 + "." * 40))
    rows = {int(n) for n in re.findall(r"List: tab 0, row (\d+)", log)}
    ok(code == 0 and len(rows) > 7 and 50008 not in rows, f"no such folder without custom songs: {sorted(rows)}")
    # ---- A card that earns its songs: rank S on a custom song of level 15 opens nothing, and all of its own levels are open.
    hard = WORK / "songs-hard"
    shutil.rmtree(hard, ignore_errors=True)
    hard.mkdir()
    with zipfile.ZipFile(song) as z, zipfile.ZipFile(hard / "b.gcsong", "w") as out:
        for n in z.namelist():
            data = z.read(n)
            if n == "song.json":
                about = json.loads(data)
                about["levels"] = [15 if x else 0 for x in about["levels"]] if isinstance(about["levels"], list) else dict.fromkeys(about["levels"], 15)
                data = json.dumps(about).encode()
            out.writestr(n, data)
    shutil.rmtree(WORK / "game-unlock", ignore_errors=True)
    (WORK / "game-unlock").mkdir()
    (WORK / "game-unlock/card.ini").write_text("card.earn=1\n")
    f, code, log = game("game-unlock", hard, "test.song=2000:2", f"test.input={held}", frames=9000, keep=True)
    best = [v for k, v in (records(f) or {}).items() if k[1] == 6 and k[2] == 2]
    own = dict(x.split("=", 1) for x in (f / "card.ini").read_text().splitlines() if "=" in x)
    ok(code == 0 and best and best[0][0] == 0 and "card.keys" not in own and "card.finished" not in own, f"rank S at level 15 on a card that earns its songs, and no step to a key: {best} {own}")
    f, code, log = game("game-unlock", hard, args=("--quick", "--auto", "--list", "." * 60, "--repeat", "CSelectMusicTask+30-33:9000:1024", "--panel", "DDB"), keep=True)
    found = re.search(r"(\d+) songs are locked, levels up to (\d+), (\d+) Extra", log)
    ok(code == 0 and found and found[1] == "49" and found[2] == "10", f"and it opens no level of the arcade: {found and found.groups()}")
    f, code, log = game("game-trial", folder, args=("--try", "2:6000"))
    ok(code == 0 and "Test play of difficulty 2" in log and not (f / "custom.sav").exists(), "a test play goes through the song and keeps nothing")


def known():
    """Part 7."""
    rate, beat = 44100, .4                                             # 150 BPM: 4 bars of an intro, then twice verse and chorus with 8 each, and an end
    dice = random.Random(3)
    hiss = [dice.uniform(-1, 1) for _ in range(rate)]

    def bar(chord, drums, strong, first):
        """A bar: a chord, bass drum on 1 and 3, snare on 2 and 4, and cymbals when it is strong."""
        out = []
        for i in range(round(4 * beat * rate)):
            t = i / rate
            at, b = t % beat, int(t / beat) % 4
            v = sum(math.sin(2 * math.pi * 110 * 2 ** (k / 12) * t) for k in chord) * (.10 if strong else .05)
            if drums:
                v += .5 * math.exp(-at * 25) * (math.sin(2 * math.pi * 60 * at) if b % 2 == 0 else hiss[i % rate] * .5)
            if strong:
                v += .12 * math.exp(-(t % (beat / 2)) * 20) * hiss[(i * 7) % rate]
            if first:
                v += .25 * math.exp(-t * 3) * hiss[(i * 3) % rate]
            out.append(int(max(-1, min(1, v)) * 30000))
        return struct.pack(f"<{2 * len(out)}h", *(x for x in out for _ in (0, 1)))
    verse, chorus = [(0, 3, 7), (8, 12, 15)], [(5, 9, 12), (7, 11, 14)]
    made = {(c, d, g, f): bar(c, d, g, f) for chords, d, g in (((verse[:1]), False, False), (verse, True, False), (chorus, True, True)) for c in chords for f in (False, True)}
    plan = [(verse[0], False, False, False)] * 4
    for _ in range(2):
        plan += [(verse[i % 2], True, False, i == 0) for i in range(8)] + [(chorus[i % 2], True, True, i == 0) for i in range(8)]
    plan += [(verse[0], False, False, i == 0) for i in range(4)]
    file = WORK / "known.wav"
    with wave.open(str(file), "wb") as w:
        w.setparams((2, 2, rate, 0, "NONE", ""))
        w.writeframes(b"".join(made[x] for x in plan))
    _, said = call("SongMake.exe", "--parts", file, 150, 0)
    found = [(int(x.split(":")[0]), x[-1]) for x in said.splitlines()[0].split()]
    ok([b for b, _ in found] == [0, 4, 12, 20, 28, 36] and [b for b, k in found if k == "c"] == [12, 28], f"the parts of a song that is known: {said.splitlines()[0]}")

    # bars that only have notes beside the beat, long notes up to the next bar, and a pause
    hard = []
    for b in range(4, 38):
        if b == 10:
            continue
        at = b * 192
        hard += [f"{at + k}o" for k in (24, 72, 120, 168)] if b % 4 == 1 else [f"{at}x", f"{at + 48}o", f"{at + 96}H84"] if b % 4 == 3 else [f"{at}x"] + [f"{at + k}o" for k in (36, 48, 96, 132, 144)]
    (WORK / "known.txt").write_text(" ".join(hard))
    call("SongMake.exe", "--easier", file, 150, WORK / "known.txt", WORK / "known-out.txt")
    for name, line in zip(("SIMPLE", "NORMAL"), (WORK / "known-out.txt").read_text().splitlines()):
        notes = [(int(a), k, int(m or 0)) for a, k, m in re.findall(r"(\d+)([a-zA-Z])(\d*)\S*", line)]
        bars = {a // 192 for a, k, _ in notes if k != "a"}
        ok(bars == {b for b in range(4, 38) if b != 10}, f"{name}: no bar is empty, and a pause stays one")
        ok(all(a // 192 == (a + m) // 192 for a, _, m in notes), f"{name}: no long note goes over a bar line")
        ok(all(any(a == b * 192 for a, _, _ in notes) for b in range(4, 38) if b % 4 != 1 and b != 10), f"{name}: every bar that began with a note still does")

    f, code, said = edit("lead", f"""
open "{file.as_posix()}"
turn 2
level 2
press "Draft from the music"
expect hints 0
notes
turn 1
press "A bar of silence more"
say
turn 2
notes
turn 1
press "A bar of silence less"
turn 2
notes
ctrl A
key 46
go 0
press Hit
lane note 240
expect hints 1
expect problems 0
saveas "{{F}}/song.gcsong"
""")
    texts = [[int(x) for x in re.findall(r"(\d+)[a-zA-Z]", line)] for line in said.splitlines() if line.startswith("notes ")]
    shifts = [float(x) for x in re.findall(r"shift ([\d.]+)", said)]
    ok(code == 0 and "FAIL" not in said and len(texts) == 3 and texts[0][0] / 48 * beat >= 4.65, f"a draft begins after the title, at {texts[0][0] / 48 * beat:.1f} s")
    ok(len(texts) == 3 and texts[1][0] - texts[0][0] == 192 and len(texts[1]) == len(texts[0]) and texts[2] == texts[0], f"a bar more before the music and back: the notes move along, music from {shifts[0]:.2f} s")
    quiet, noise, short = WORK / "odd-quiet.wav", WORK / "odd-noise.wav", WORK / "odd-short.wav"
    for target, samples in ((quiet, [0] * rate * 12), (noise, [int(v * 9000) for v in hiss] * 20), (short, [int(v * 9000) for v in hiss] * 6)):
        with wave.open(str(target), "wb") as w:
            w.setparams((1, 2, rate, 0, "NONE", ""))
            w.writeframes(struct.pack(f"<{len(samples)}h", *samples))
    codes = [call("SongMake.exe", "--parts", file, tempo, shift)[0] for file in (quiet, noise, short) for tempo in (20, 40, 150, 400, 999) for shift in (0, 1.3, 9)]
    ok(set(codes) == {0}, f"silence, noise and 6 seconds at five tempos: {len(codes)} runs without a crash")


def live(song):
    """Part 8. The same memory as in `port/custom/live.hpp`."""
    head, size = 128, 128 + 3 * 720 * 1280 * 4
    folder = WORK / "live"
    shutil.rmtree(folder, ignore_errors=True)
    (folder / "songs").mkdir(parents=True)
    shutil.copyfile(song, folder / "songs/live.gcsong")
    name = f"Local\\GC-Test-{os.getpid()}"
    board = mmap.mmap(-1, size, tagname=name)

    def put(at, value):
        """Writes a field."""
        struct.pack_into("<i", board, at, value)

    def get(at):
        """Reads a field."""
        return struct.unpack_from("<i", board, at)[0]
    for at, value in ((0, 0x3156494C), (4, size), (16, 2), (20, 600), (12, 1)):
        put(at, value)
    run = subprocess.Popen([str(BIN / "gc471_pc.exe"), "--live", name, "--profile", str(folder / "p")], env=dict(game_data(), GC_CUSTOM_DIR=str(folder / "songs")))

    def until(what, seconds=40):
        """Waits for something. Returns how long that took."""
        began = time.time()
        while not what():
            if run.poll() is not None or time.time() - began > seconds:
                return None
            time.sleep(.001)
        return time.time() - began
    started = until(lambda: get(36) == 600 and get(28) == 1)
    ok(started is not None, f"the live picture is there after {started or 0:.1f} s")
    jumps = []
    for frame in (1200, 300, 1900, 901):
        put(20, frame)
        jumps.append(until(lambda: get(36) == frame, 5))
    ok(None not in jumps, "any moment, after " + ", ".join(f"{(j or 0) * 1000:.0f}" for j in jumps) + " ms")
    picture = bytes(board[head + get(40) % 3 * 720 * 1280 * 4:][:720 * 1280 * 4])
    ok(len(set(picture[::997])) > 20, "there is something in the picture")
    put(16, 0)
    put(12, 2)
    ok((t := until(lambda: get(32) == 2 and get(28) == 1)) is not None, f"another chart after {t or 0:.1f} s")
    put(8, 1)
    try:
        ok(run.wait(60) == 0, "it ends when the editor says so")
    except subprocess.TimeoutExpired:
        run.kill()
        ok(False, "it does not end")


class Ai:
    """An AI program: starts `Editor.exe --mcp` and talks with it."""
    def __init__(self, f, *words):
        """Starts it in a folder."""
        self.p = subprocess.Popen([str(f / "Editor.exe"), "--mcp", *words], stdin=subprocess.PIPE, stdout=subprocess.PIPE, cwd=f, env=game_data())
        self.n = 0

    def line(self, text):
        """Sends a line and reads the answer."""
        self.p.stdin.write(text.encode() + b"\n")
        self.p.stdin.flush()
        return json.loads(self.p.stdout.readline())

    def ask(self, method, modern=True, **params):
        """A request."""
        self.n += 1
        if modern:
            params["_meta"] = {"io.modelcontextprotocol/protocolVersion": "2026-07-28", "io.modelcontextprotocol/clientCapabilities": {}}
        return self.line(json.dumps({"jsonrpc": "2.0", "id": self.n, "method": method, "params": params}, ensure_ascii=False))

    def tool(self, which, **words):
        """Calls a tool. Returns whether it went well, its text, and its pictures."""
        said = self.ask("tools/call", name=which, arguments=words)["result"]
        return not said.get("isError"), said["content"][0]["text"], [x["data"] for x in said["content"][1:]]

    def end(self):
        """Closes the line, as such a program does at its end."""
        self.p.stdin.close()
        return self.p.wait(20)


def helper(music, seen, song):
    """Part 8."""
    f = WORK / "ai"
    shutil.rmtree(f, ignore_errors=True)
    f.mkdir()
    shutil.copyfile(BIN / "Editor.exe", f / "Editor.exe")
    if seen:
        shutil.copyfile(BIN / "gc471_pc.exe", f / "gc471_pc.exe")
    stop = f / "stop"

    def script(more=""):
        """What the hidden editor does: it waits for the test."""
        (f / "script.txt").write_text(f'{more}until "{stop.as_posix()}"\n', encoding="utf-8")
        return "--script", str(f / "script.txt")
    a = Ai(f, *script())
    try:
        new, old = a.ask("server/discover")["result"], a.ask("initialize", False, protocolVersion="2025-06-18", capabilities={})["result"]
        ok("2026-07-28" in new["supportedVersions"] and new["resultType"] == "complete" and old["protocolVersion"] == "2025-06-18" and "resultType" not in old, "both ways of the protocol")
        tools = a.ask("tools/list")["result"]
        ok(len(tools["tools"]) == 19 and all(x["inputSchema"]["type"] == "object" and x["description"] for x in tools["tools"]) and not a.tool("list_songs")[1].startswith("No"), "19 tools, and the editor is opened by the first call")
        bad = [a.line("{oh")["error"]["code"], a.line('{"jsonrpc":"2.0","id":"q\\"","method":"x"}')["error"]["code"], a.ask("tools/call", name="rm")["error"]["code"],
               a.line('{"id":1,"method":"ping","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"1900-01-01"}}}')["error"]["code"]]
        ok(bad == [-32700, -32601, -32602, -32022], f"what is no request gets the right errors: {bad}")
        ok(not a.tool("get_song")[0], "without a song it says so")
        good, said, _ = a.tool("open_song", file=str(music))
        ok(good and json.loads(said)["tempo"] == 150, "a new song from a music file")
        lines = "5: 0x 48o 96S/2 144H36\n6-9: 0o 48o! 96D/0 144V24/4"
        good, _, _ = a.tool("set_notes", difficulty="Hard", notes=lines)
        ok(good and a.tool("get_notes", difficulty="Hard", from_bar=5, to_bar=6)[1] == "5: 0x 48o 96S/2 144H36\n6: 0o 48o! 96D/0 144V24/4", "notes are read as they were written")
        before = a.tool("get_song")[1]
        wrong = [("set_notes", {"difficulty": "Hard", "notes": n}) for n in ("5: 0q", "5: 48H", "5: 0S", "5: 200o", "5: 0o 0x", "0: 0o", "999: 0o", "oh", "", "5: 0D/3", "9-5: 0o")] + [
            ("set_sections", {"sections": []}), ("set_sections", {"sections": [{"bar": 2}]}), ("set_sections", {"sections": [{"bar": 1}, {"bar": 1}]}), ("edit_section", {"bar": 3, "scene": "Nix"}), ("edit_section", {"bar": 3, "objects": [{"object": "Nix"}]}),
            ("edit_section", {"bar": 999}), ("edit_section", {}), ("set_effects", {"from_bar": 1, "to_bar": 2, "effects": [{"bar": 3, "beat": 1, "kind": "Flash"}]}), ("set_effects", {"from_bar": 1, "to_bar": 2, "effects": [{"bar": 1, "beat": 9, "kind": "Flash"}]}),
            ("set_song", {"tempo": 5}), ("set_song", {"title": "Nix", "cover_file": "C:/nix.png"}), ("set_song", {"end_seconds": "nan"}), ("hear", {"from_bar": 9, "to_bar": 2}), ("open_song", {"file": str(music)}), ("open_song", {"file": "nix.mp3", "discard_changes": True}),
            ("put_into_game", {}), ("make_easier", {"from": "Simple"}), ("look", {"places": []}), ("search_library", {"kind": "Nix"}), ("propose_stage", {"style": "Nix"})]
        missed = [w for w in wrong if a.tool(w[0], **w[1])[0]]
        ok(not missed and a.tool("get_song")[1] == before, f"{len(wrong)} impossible calls are refused and change nothing {missed or ''}")
        good, _, _ = a.tool("set_sections", sections=[{"bar": 1, "scene": "Moonlight"}, {"bar": 8, "arcade": "Invade You", "arcade_colors": "Mine", "colors": "Gold", "begins": "Shatter", "objects": [{"object": "Star", "where": "Both sides", "size": "Large"}]}])
        good2, said, _ = a.tool("edit_section", bar=12, name="Fight", colors="Embers")
        part = json.loads(said)
        ok(good and good2 and part["bar"] == 8 and part["colors"] == "Embers" and part["arcade"] == "Invade You" and part["objects"][0]["size"] == "Large", "sections, and a change of one keeps the rest")
        good, said, _ = a.tool("set_effects", from_bar=1, to_bar=25, effects=[{"bar": 8, "beat": 2.5, "kind": "Text", "text": "HI|AI"}, {"bar": 9, "beat": 1, "kind": "Giant object", "object": "skull", "beats": 2}])
        now = json.loads(a.tool("get_song")[1])
        ok(good and [(x["bar"], x["beat"]) for x in now["effects"][:2]] == [(8, 2.5), (9, 1)] and now["effects"][1]["object"] == "Skull", "effects are where they belong")
        found = {k: a.tool("search_library", kind=k, query=q)[1].split()[0] for k, q in (("Scenes", ""), ("Objects", ""), ("Arcade", ""))}
        ok(found == {"Scenes": "79", "Objects": "282", "Arcade": "898"}, f"the whole library: {found}")
        a.tool("draft_notes", difficulty="Extra")
        a.tool("draft_notes", difficulty="Hard")
        a.tool("make_easier", **{"from": "Hard"})
        a.tool("propose_stage", style="Mix", effects=True)
        a.tool("set_song", title="ゴゴゴ \"AI\"", levels={"Hard": 9})
        b = Ai(f)                                                      # another program at the same time
        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            both = list(pool.map(lambda x: [x.tool("hear", from_bar=1, to_bar=20)[0] for _ in range(30)], (a, b)))
        b.end()
        ok(all(map(all, both)), "two programs at once, 30 calls each")
        good, said, _ = a.tool("save_song")
        code, check = call("SongCheck.exe", said.split("Saved: ")[1])
        ok(good and code == 0, "what it has made is a song")
        again = [a.tool("put_into_game")[0], a.tool("put_into_game")[0], a.tool("put_into_game", replace=True)[0]]
        ok(again == [True, False, True], "into the game, and over an older one only when that is said")
        undone = json.loads(a.tool("undo", steps=50)[0] * a.tool("get_song")[1])
        ok(undone["difficulties"][2]["notes"] == 0 and a.tool("undo", steps=50, redo=True)[0], "everything can be undone")
        def saved():
            """Saves the song and reads what the file has: its names, title, and the bytes of the cover."""
            said = a.tool("save_song")[1]
            with zipfile.ZipFile(said.split("Saved: ")[1]) as z:
                return said.split("Saved: ")[1], json.loads(z.read("song.json"))["title"], next((z.read(n) for n in z.namelist() if n.startswith("cover.")), b"")
        pictures = []
        for color in ((200, 30, 30), (30, 30, 200)):
            pictures.append(f / f"cover{len(pictures)}.png")
            Image.new("RGB", (300, 300), color).save(pictures[-1])
        a.tool("set_song", cover_file=str(pictures[0]))
        _, _, one = saved()
        a.tool("set_song", cover_file=str(pictures[1]))
        _, _, two = saved()
        a.tool("undo", steps=1)
        _, _, back = saved()
        ok(one and two and one != two and back == one, "the cover before comes back with undo")
        a.tool("set_song", title="あ" * 150, artist="é" * 300)
        file, title, _ = saved()
        code, check = call("SongCheck.exe", file)
        ok(code == 0 and title == "あ" * 66, "a title that is too long is cut between two letters, and the file can be opened")
        far = [a.tool("open_song", file=p, discard_changes=True) for p in ("\\\\127.0.0.1\\nix\\a.gcsong", "//127.0.0.1/nix/a.wav", "\\\\?\\C:\\a.gcsong", "a.gcsong")] + [a.tool("set_song", cover_file="\\\\127.0.0.1\\nix\\a.png")]
        ok(not any(x[0] for x in far) and all("on this computer" in x[1] for x in far), "files on other computers are refused")
        old = pathlib.Path(file).read_bytes()
        good = a.tool("open_song", file=file, discard_changes=True)[0]
        a.tool("set_song", artist="AI")
        saved()
        ok(good and pathlib.Path(file + ".bak").read_bytes() == old, "before an AI program saves over a file that it has opened, the old one is kept")
        a.tool("open_song", file=str(song), discard_changes=True)
        if seen:
            good, said, pictures = a.tool("look", places=[{"bar": n} for n in (4, 9, 14)])
            one = a.tool("look", places=[{"bar": 9, "beat": 2}])[2]
            ok(good and len(pictures) == len(one) == 1 and len(pictures[0]) > 30000 < len(one[0]), f"pictures of the game, {len(pictures[0]) * 3 // 4096} and {len(one[0]) * 3 // 4096} KB")
        else:
            ok(not a.tool("look", places=[{"bar": 4}])[0], "without the game there is no picture, and it says so")
        dice = random.Random(5)
        whole = json.dumps({"jsonrpc": "2.0", "id": 1, "method": "tools/call", "params": {"name": "set_notes", "arguments": {"difficulty": "Hard", "notes": lines}}})
        many = []
        for _ in range(400):
            broken = list(whole)
            for _ in range(dice.choice((1, 2, 8))):
                broken[dice.randrange(len(broken))] = dice.choice('{}[]",:\\ 0x')
            many.append("".join(broken))
        ok(drained(a, many), "400 broken lines, and it still answers")
        stop.write_text("")
        time.sleep(3)
        stop.unlink()
        (f / "editor-view.ini").write_text("zoom=1\nagents=0\n")
        ok("switched this off" in a.tool("get_song")[1], "an editor that was closed is opened again, and the switch keeps programs out")
    finally:
        stop.write_text("")
    ok(a.end() == 0, "it ends with the program that began it")


def drained(a, lines):
    """Sends many lines and reads the answers at the same time, until the one to a last ping comes."""
    def send():
        """Sends them."""
        a.p.stdin.write("".join(x + "\n" for x in [*lines, '{"jsonrpc":"2.0","id":"last","method":"ping"}']).encode())
        a.p.stdin.flush()
    with concurrent.futures.ThreadPoolExecutor(1) as pool:
        sent = pool.submit(send)
        found = any(json.loads(a.p.stdout.readline()).get("id") == "last" for _ in range(len(lines) + 1))
        sent.result()
    return found


def main():
    """All parts."""
    WORK.mkdir(parents=True, exist_ok=True)
    music = tempo()
    wild()
    song = editor(music)
    damaged(song)
    harmful(song)
    folder = played(song)
    scores(song, folder)
    known()
    helper(music, "--seen" in sys.argv, song)
    if "--seen" in sys.argv:
        live(song)
    print(f"{faults} faults")
    sys.exit(faults > 0)


if __name__ == "__main__":
    main()
