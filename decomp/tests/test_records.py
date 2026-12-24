"""The records page of the PC edition shows what the card says, and leaves the card alone.

    python decomp/tests/test_records.py             # 15 seconds

Build gc471_pc first. The test writes a card with results on two thirds of all charts, works out by itself what each
view of the page must show, from the card's bytes and the game's list of songs, and compares that with the log.
"""
import concurrent.futures
import json
import pathlib
import random
import re
import struct
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from test_pc import BUILD, OUT, play  # noqa: E402
from image import ROOT  # noqa: E402

CHART, BEST, ROW = 6, 7, 96            # RecordKind in session.h, and the size of a RecordRow
SHOWS = (lambda c: c["plays"] > 0, lambda c: not c["plays"], lambda c: not c["clears"], lambda c: not c["chains"],
         lambda c: c["chains"] > 0, lambda c: c["favorite"], lambda c: True)
SORTS = {0: lambda c: c["when"], 1: lambda c: c["score"], 2: lambda c: -c["score"], 3: lambda c: c["plays"]}  # the first has the most


def catalog():
    """{song: (kind, levels, names of the charts)} from the list of songs that the game uses."""
    paths = json.loads((ROOT / "private/paths.json").read_text())
    files = [pathlib.Path(p) / "data/boot/stage_param.dat" for k, p in paths.items() if k.startswith("GC")]
    data = max((f.read_bytes() for f in files if f.is_file()), key=lambda d: struct.unpack(">H", d[:2])[0])
    at, songs = 2, {}

    def take(n):
        """The next `n` bytes."""
        nonlocal at
        at += n
        return data[at - n:at]

    def text():
        """The next text, which has its length in front."""
        return take(take(1)[0])
    for _ in range(struct.unpack(">H", data[:2])[0]):
        number = struct.unpack(">I", take(4))[0]
        for _ in range(5):
            text()
        take(1)
        text()
        levels = list(take(4))
        text()
        take(21)
        kind = take(1)[0]
        names = [text() for _ in range(14)]
        take(6)
        text()
        take(1)
        songs[number] = kind, levels, names[9:13]
    return songs


def tables(card):
    """[{(song, difficulty): place of the row}] for each RecordKind on a card. saves.cpp writes the format."""
    def number(at):
        """The number of 32 bits at a place, -1 behind the end."""
        return struct.unpack_from("<I", card, at)[0] if at + 4 <= len(card) else -1

    def read(at):
        """The tables from a place on, or None if there are none."""
        found = []
        for _ in range(8):
            count, rows = number(at), {}
            at += 4
            if not 0 < count < 100000:
                return None
            for song in range(count):
                many, size = number(at), number(at + 4)
                at += 8
                if size != ROW or not 0 <= many <= 16:
                    return None
                rows.update({(song, d): at + d * ROW for d in range(many)})
                at += many * ROW
            found.append(rows)
        return found
    for start in range(8, 8000, 4):
        if number(start) == 8:
            found = read(start + 4)
            if found:
                return found
    raise SystemExit("the card has another format")


def fill(card, songs):
    """Writes results into a card. Returns the new card."""
    card, rows, dice = bytearray(card), tables(card), random.Random(471)
    times = dice.sample(range(1_600_000_000, 1_790_000_000), 5000)
    scores = dice.sample(range(300_000, 1_000_000), 5000)
    plays = dice.sample(range(1, 20_000), 5000)
    for n, ((song, d), at) in enumerate(sorted(rows[CHART].items())):
        if song not in songs:
            continue
        count = plays[n] if dice.random() < .66 else 0
        clears = dice.randint(0, count) if dice.random() < .8 else 0
        clean = dice.randint(0, clears) if dice.random() < .5 else 0
        chains = dice.randint(0, clean) if dice.random() < .5 else 0
        medal = dice.choice((0, 0, 1, 2)) if chains else 0
        struct.pack_into("<i4Ii I", card, at + 0x20, (0 if medal else dice.randint(0, 5)) if count else 0, count, clears, clean, chains, medal, chains // 9)
        if count:
            struct.pack_into("<IiIi", card, rows[BEST][song, d] + 0x24, scores[n], times[n], dice.randint(20, 900), times[n])
    return bytes(card)


def charts(card, songs, left_out):
    """What the card says about every chart that can be played."""
    rows, out = tables(card), []
    for (song, d), at in rows[CHART].items():
        if song not in songs or songs[song][0] == 3 or not songs[song][2][d] or (song, "") in left_out or (d == 3 and (song, "Extra ") in left_out):
            continue
        _, plays, clears, _, chains = struct.unpack_from("<i4I", card, at + 0x20)
        score, when = struct.unpack_from("<II", card, rows[BEST][song, d] + 0x24)
        mark = struct.unpack_from("<i", card, rows[5][song, 0] + 0x4C)[0]
        out.append({"song": song, "difficulty": d, "level": min(max(songs[song][1][d], 1), 15), "plays": plays, "clears": clears,
                    "chains": chains, "score": score, "when": when, "favorite": mark == 1})
    return out


def main():
    """Runs the test. Exit code 1 with a fault."""
    exe, faults, songs = str(BUILD / "Release/gc471_pc.exe"), 0, catalog()
    _, code, _, _ = play(("records-new", exe, 30000, ["--free", "1"], None))
    new, full = OUT / "pc/records-new/arcade.sav", OUT / "pc/records-full.sav"
    full.write_bytes(fill(new.read_bytes(), songs))
    key = ["--repeat", "CSelectMusicTask+30-33:9000:1024"]         # the key for the menu, once
    many = ["--quick", "--auto", "--list", "U" * 60]
    # Records, twice to the right for the list, then every choice in turn, a chart, its song, and there.
    walk = "DDB" "RR" "D" "RRRRRRR" "D" "RRRRR" "D" "RRRL" "LL" "D" "RRR" "RRR" "D" "RD" "BB"
    jobs = [("records", exe, 10800, [*many, *key, "--panel", walk], full),
            ("records-control", exe, 10800, many, full),
            ("records-first", exe, 20000, [*many, *key, "--panel", "DDBRRDRMM"], new),
            ("records-early", exe, 20000, ["--auto", "--repeat", "CSelectGameTask+30-33:9000:1024", "--panel", "DBRRDDDDDBBMM"], full),
            ("records-guest", exe, 9000, ["--auto-guest", "--repeat", "CSelectGameTask+30-33:9000:1024", "--panel", "DBMM"], None)]
    with concurrent.futures.ThreadPoolExecutor(5) as pool:
        runs = {r[0]: r for r in pool.map(play, jobs)}

    def expect(true, what):
        """Notes a fault unless `true`."""
        nonlocal faults
        print(f"{'ok  ' if true else 'FAIL'} {what}")
        faults += not true

    expect(code == 0 and all(r[1] == 0 and r[3].rstrip().endswith("Ended") for r in runs.values()), f"all runs end cleanly: {[r[1] for r in runs.values()]}")
    totals = re.compile(r"Records: (\d+) songs, (\d+) charts, (\d+) played, (\d+) cleared, (\d+) full chains, (\d+) plays, (\d+) points")
    for name, card in (("records", full), ("records-early", full), ("records-first", new)):
        text = runs[name][3]
        left_out = {(int(a), b) for a, b in re.findall(r"Song (\d+) (Extra )?is left out", text)}
        have = charts(card.read_bytes(), songs, left_out)
        want = [len({c["song"] for c in have}), len(have), *(sum(c[k] > 0 for c in have) for k in ("plays", "clears", "chains")),
                *(sum(c[k] for c in have) for k in ("plays", "score"))]
        shown = totals.search(text)
        expect(shown and [int(x) for x in shown.groups()] == want, f"{name}: the sums of the card, {want}, shown {shown and shown[0]}")
        views = [[int(x) for x in v] for v in re.findall(r"Records: view (\d+) (-?\d+) (\d+) (\d+), (\d+) charts, first (-?\d+) (-?\d+)", text)]
        wrong = []
        for show, difficulty, level, sort, count, song, d in views:
            fit = [c for c in have if SHOWS[show](c) and difficulty in (-1, c["difficulty"]) and level in (0, c["level"])]
            good = count == len(fit)
            if good and fit and sort in SORTS:
                first = [c for c in fit if (c["song"], c["difficulty"]) == (song, d)]
                good = bool(first) and SORTS[sort](first[0]) == max(map(SORTS[sort], fit))
            elif good and fit and sort == 4:
                good = max(c["level"] for c in fit) == songs[song][1][d] or max(c["level"] for c in fit) == 15
            if not good:
                wrong.append((show, difficulty, level, sort, count, len(fit)))
        least = {"records": 25, "records-early": 1, "records-first": 2}[name]
        expect(len(views) >= least and not wrong, f"{name}: {len(views)} lists of charts, wrong: {wrong}")
        if name == "records":
            expect({v[0] for v in views} == set(range(7)) and {v[1] for v in views} == set(range(-1, 4)) and {v[3] for v in views} == set(range(6)),
                   "every filter, difficulty and order was looked at")
            broken = [dict(c, plays=c["plays"] + (k == 0)) for k, c in enumerate(have)]
            expect(sum(c["plays"] for c in broken) != want[5], "control: one play more would be noticed")
    row = re.search(r"Records: view .*", runs["records"][3])
    after = re.findall(r"List: tab \d+, row (\d+)", runs["records"][3][row.end():]) if row else []
    text = runs["records"][3]
    have = charts(full.read_bytes(), songs, {(int(a), b) for a, b in re.findall(r"Song (\d+) (Extra )?is left out", text)})
    chosen = sorted((c for c in have if c["plays"]), key=lambda c: -c["when"])[10]["song"]  # nine and one further than the first
    expect(after and int(after[0]) == chosen, f"the list goes to the chosen song, {chosen}: {after[:1]}")
    expect(runs["records"][3].count("Records:") > 1 and (OUT / "pc/records/arcade.sav").read_bytes() == (OUT / "pc/records-control/arcade.sav").read_bytes(),
           "the card is the same with and without a look at the page")
    screens = [s for _, s in runs["records-early"][2]]
    expect("CSelectMusicTask" in screens, f"from the choice of the game it goes on afterwards: {screens[-1]}")
    expect("CSelectGameTask" in [s for _, s in runs["records-guest"][2]] and "Records:" not in runs["records-guest"][3], "a guest has no records")
    print(f"{faults} faults")
    raise SystemExit(bool(faults))


if __name__ == "__main__":
    main()
