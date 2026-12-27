"""The missions of the PC edition count what was played, and their trophies become the game's own rewards.

    python decomp/tests/test_missions.py            # 1 minute

Build gc471_pc and gc471_arcade first. What a song is worth for each kind of mission, and all totals, are worked out here
from the card's bytes before and after it, and compared with what the program has counted.
"""
import concurrent.futures
import pathlib
import re
import shutil
import struct
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from test_pc import BUILD, OUT, play  # noqa: E402
from test_records import BEST, CHART, catalog, fill, tables  # noqa: E402

DAY = 20270101                         # the day that the program is told
FINISH, CLEAR, NEW, ADLIB, GREAT, FAVORITE, SCORE, LEVEL, NO_MISS, BEAT, FIRST, SONG, RANK, CHAIN = range(14)
LADDERS = ((10, 25, 50, 100, 200, 300, 500, 750, 1000, 1500, 2000, 2500), (10, 25, 50, 100, 200, 300, 400, 500, 600, 700, 800),
           (10, 50, 100, 250, 500, 1000, 2500, 5000, 10000), (1, 10, 25, 50, 100, 200, 300, 500, 750), (1, 5, 10, 25, 50, 75, 100),
           (3, 5, 7, 9, 10, 11, 12, 13, 14, 15), *[(1, 5, 10, 25, 50, 100, 250, 500, 1000)] * 3, (1, 3, 5, 10, 25, 50, 100))


def ini(*missions, trophies=0, day=DAY, more=""):
    """The content of pc.ini with these missions."""
    lines = [f"missions.test={DAY}", f"missions.day={day}", f"missions.trophies={trophies}"]
    return "\n".join(lines + [f"missions.{n + 1}={m if isinstance(m, str) else ' '.join(map(str, m))}" for n, m in enumerate(missions)]) + "\n" + more


def kept(name):
    """What a run has left in pc.ini."""
    return dict(line.split("=", 1) for line in (OUT / "pc" / name / "pc.ini").read_text().splitlines() if "=" in line)


def have(name):
    """What a run has counted for its three missions."""
    return [int(kept(name)[f"missions.{n}"].split()[4]) for n in (1, 2, 3)]


def read(card, songs, left_out=()):
    """{(song, difficulty): results} of a card, by its bytes."""
    rows, out = tables(card), {}
    for (song, d), at in rows[CHART].items():
        if song not in songs:
            continue
        rank, plays, clears, clean, chains, medal, perfects = struct.unpack_from("<i4IiI", card, at + 0x20)
        score, _, chain = struct.unpack_from("<IiI", card, rows[BEST][song, d] + 0x24)
        adlibs = struct.unpack_from("<I", card, rows[BEST][song, d] + 0x4C)[0]
        there = songs[song][0] != 3 and songs[song][2][d] and (song, "") not in left_out and not (d == 3 and (song, "Extra ") in left_out)
        out[song, d] = dict(plays=plays, clears=clears, clean=clean, chains=chains, perfects=perfects, score=score, chain=chain, adlibs=adlibs,
                            rank=plays and (medal > 0 or rank == 0), level=min(max(songs[song][1][d], 1), 15), there=bool(there))
    return out


def totals(card):
    """What the long missions count."""
    there = {k: c for k, c in card.items() if c["there"]}
    cleared = [(k, c) for k, c in there.items() if c["clears"]]
    return [len(cleared), len({k[0] for k, c in there.items() if c["plays"]}), sum(c["plays"] for c in there.values()),
            sum(k[1] == 2 for k, _ in cleared), sum(k[1] == 3 for k, _ in cleared), max([c["level"] for _, c in cleared], default=0),
            *(sum(c[w] > 0 for c in there.values()) for w in ("rank", "clean", "chains", "perfects"))]


def steps(counts):
    """Steps of the long missions that are done."""
    return [sum(n >= s for s in ladder) for n, ladder in zip(counts, LADDERS)]


def left_out(text):
    """Charts without files, by the log."""
    return {(int(a), b) for a, b in re.findall(r"Song (\d+) (Extra )?is left out", text)}


def song_of(before, after):
    """The one chart that was played between two cards."""
    played = [k for k in after if after[k]["plays"] != before[k]["plays"]]
    return played[0] if len(played) == 1 else None


def worth(kind, a, b, key, before, after):
    """What a song counts for a mission. The score is that of the card, so it must be a new best one."""
    old, new, (song, d) = before[key], after[key], key
    clear = new["clears"] - old["clears"]
    return {FINISH: 1, CLEAR: clear, NEW: not any(before[song, n]["plays"] for n in range(4) if (song, n) in before), ADLIB: new["adlibs"],
            SCORE: d == b and new["score"] >= a, LEVEL: clear and new["level"] >= a, NO_MISS: new["clean"] - old["clean"],
            BEAT: old["plays"] > 0 and new["score"] > old["score"], FIRST: clear and not old["clears"], SONG: clear and key == (a, b),
            RANK: new["rank"], CHAIN: new["chains"] - old["chains"]}[kind] + 0


def main():
    """Runs the test. Exit code 1 with a fault."""
    exe, arcade, faults, songs = str(BUILD / "Release/gc471_pc.exe"), str(BUILD / "Release/gc471_arcade.exe"), 0, catalog()

    def expect(true, what):
        """Notes a fault unless `true`."""
        nonlocal faults
        print(f"{'ok  ' if true else 'FAIL'} {what}", flush=True)
        faults += not true

    def run(jobs):
        """Runs programs side by side. Returns {name: log}."""
        with concurrent.futures.ThreadPoolExecutor(5) as pool:
            done = {r[0]: r for r in pool.map(play, jobs)}
        bad = [(n, r[1]) for n, r in done.items() if r[1] != 0 or not r[3].rstrip().endswith("Ended")]
        expect(not bad, f"{len(done)} runs end cleanly {bad or ''}")
        return {n: r[3] for n, r in done.items()}

    # ---- A new card: a day is chosen, and one song is counted.
    # He begins at a place of the list where he clears the next two songs. The test needs one that is cleared.
    text = run([("missions-new", exe, 15500, ["--free", "1", "--set", f"missions.test={DAY}", "--set", "list.place=0 65 0"], None)])["missions-new"]
    first, card, weaker, empty = (OUT / f"pc/missions-{n}.sav" for n in ("before", "one", "weaker", "empty"))
    shutil.copyfile(OUT / "pc/missions-new/arcade.sav", first)
    gone = left_out(text)
    before = read(first.read_bytes(), songs, gone)
    played = [k for k, c in before.items() if c["plays"]]
    chosen = re.findall(rf"day {DAY}, new: (\d+) (\d+) (\d+) (\d+)", text)
    expect(len(played) == 1 and len(chosen) == 3 and kept("missions-new")["missions.day"] == str(DAY), f"a new card has missions of the day: {chosen}")
    # The next song of the list, which the test player takes from here on.
    row = f"list.place=0 {played[0][0]} {played[0][1]}\n"
    run([("missions-next", exe, 12500, ["--quick", "--free", "1", "--list", "DB"], first, ini((FINISH, 9, 0, 0, 0), (CLEAR, 9, 0, 0, 0), (NEW, 9, 0, 0, 0), more=row))])
    shutil.copyfile(OUT / "pc/missions-next/arcade.sav", card)
    after = read(card.read_bytes(), songs, gone)
    key = song_of(before, after)
    expect(key and key != played[0], f"the song of the test: {key}, {after.get(key)}")

    def change(source, target, *changes):
        """Copies a card with other results: (table, chart, first column, values)."""
        data, rows = bytearray(source.read_bytes()), tables(source.read_bytes())
        for table, chart, at, values in changes:
            struct.pack_into(f"<{len(values)}I", data, rows[table][chart] + 0x20 + at, *values)
        target.write_bytes(data)
    change(first, empty, (CHART, played[0], 0, [0] * 7), (BEST, played[0], 0, [0] * 13))
    score, full = after[key]["score"], OUT / "pc/missions-full.sav"
    change(card, weaker, (BEST, key, 4, [score - 1]))
    full.write_bytes(fill(card.read_bytes(), songs))

    # ---- Every kind, on a card without and with that chart. Large amounts show what a song is worth.
    level = after[key]["level"]
    groups = {"a": ((FINISH, 9, 0, 0, 0), (CLEAR, 9, 0, 0, 0), (NEW, 9, 0, 0, 0)), "b": ((ADLIB, 9999, 0, 0, 0), (GREAT, 9999, 0, 0, 0), (BEAT, 9, 0, 0, 0)),
              "c": ((SCORE, 9, score, key[1], 0), (SCORE, 9, score + 1, key[1], 0), (LEVEL, 9, level, 0, 0)),
              "d": ((LEVEL, 9, level + 1, 0, 0), (NO_MISS, 9, 0, 0, 0), (FIRST, 9, 0, 0, 0)),
              "e": ((SONG, 9, *key, 0), (SONG, 9, key[0], (key[1] + 1) % 3, 0), (RANK, 9, 0, 0, 0)),
              "f": ((CHAIN, 9, 0, 0, 0), (SCORE, 9, 1, (key[1] + 1) % 3, 0), (FAVORITE, 9, 0, 0, 0))}
    jobs = [(f"missions-{g}-{n}", exe, 12500, ["--quick", "--free", "1", "--list", "DB"], c, ini(*m, more=row)) for g, m in groups.items() for n, c in (("first", first), ("again", weaker if g == "b" else card))]
    logs = run(jobs)
    seen = set()
    for name, _, _, _, start, _ in jobs:
        old, new = read(start.read_bytes(), songs, gone), read((OUT / "pc" / name / "arcade.sav").read_bytes(), songs, gone)
        now, wanted, counted = song_of(old, new), groups[name.split("-")[1]], have(name)
        if now != key:
            expect(False, f"{name}: another song than expected, {now}")
            continue
        for mission, got in zip(wanted, counted):
            kind, _, a, b, _ = mission
            if kind == GREAT:
                right = 0 < got <= 9999
            elif kind == FAVORITE:
                right = got == 0
            else:
                right = got == worth(kind, a, b, key, old, new)
            seen.add((kind, got > 0))
            if not right:
                expect(False, f"{name}: mission {mission} counts {got}")
    expect({k for k, _ in seen} == set(range(14)) and {k for k, v in seen if v} >= {FINISH, CLEAR, NEW, ADLIB, GREAT, SCORE, LEVEL, FIRST, SONG, BEAT},
           f"all 14 kinds were compared, with something to count: {sorted(k for k, v in seen if v)}, without: {sorted(k for k, v in seen if not v)}")
    expect((SCORE, False) in seen and (NEW, False) in seen and (FIRST, False) in seen, "control: one point more, or a song played before, counts nothing")

    # ---- Rewards, messages, the page, other days, damaged settings, another card, a guest.
    menu = ["--repeat", "CSelectMusicTask+30-33:9000:1024"]
    done = ((FINISH, 1, 0, 0, 0), (GREAT, 1, 0, 0, 0), (FINISH, 2, 0, 0, 1))
    other = max((k for k in after if after[k]["there"] and k[1] == 2), key=lambda k: k[0])
    walk = ["--quick", "--auto", "--list", "U" * 60, *menu]
    # He waits in the song list, so that all messages have the time to come.
    jobs = [("missions-done", exe, 13500, ["--quick", "--free", "1", "--list", "DB", "--idle", "400"], card, ini(*done, trophies=7, more=row)),
            ("missions-quiet", exe, 13500, ["--quick", "--free", "1", "--list", "DB", "--idle", "400"], card, ini(*done, trophies=7, more=row + "missions.notices=0\n")),
            ("missions-page", exe, 10800, [*walk, "--panel", "DDDBRLDDDB"], full, ini(*done[:2], (SONG, 1, *other, 0), trophies=30)),
            ("missions-other-day", exe, 7000, walk, full, ini(*done, trophies=30, day=DAY - 1)),
            ("missions-damaged", exe, 7000, walk, card, ini("99 1 0 0 0", "x", "11 1 99999 7 0", trophies=5)),
            ("missions-favorite", exe, 12500, ["--quick", "--free", "1", "--list", "DTB"], card, ini((FAVORITE, 9, 0, 0, 0), *done[:2], more=row)),
            ("missions-good", exe, 12500, ["--quick", "--free", "1", "--list", "DB"], card,
             ini((NO_MISS, 1, 0, 0, 0), (RANK, 9, 0, 0, 0), (CHAIN, 9, 0, 0, 0), more=row + "missions.pretend=1\n")),
            ("missions-new-card", exe, 9000, ["--auto"], empty, ini(*done, trophies=500)),
            ("missions-preview", exe, 7000, [*walk, "--set", "missions.preview=300"], full, ini(*done)),
            ("missions-preview-one", exe, 7000, [*walk, "--set", "missions.preview=300"], card, ini(*done)),
            ("missions-guest", exe, 9000, ["--auto-guest", "--repeat", "CSelectGameTask+30-33:9000:1024", "--panel", "MMMM"], None, ini(*done))]
    logs = run(jobs)
    after_done = kept("missions-done")
    expect(have("missions-done") == [1, 1, 2] and after_done["missions.trophies"] == "12" and after_done["missions.days"] == "1",
           f"three missions done are 3 trophies and 2 more: 7 before, {after_done['missions.trophies']} after")
    expect(logs["missions-done"].count("Missions: message") >= 4 and "Missions: message" not in logs["missions-quiet"] and
           have("missions-quiet") == [1, 1, 2], f"{logs['missions-done'].count('Missions: message')} messages, and none when they are off")
    signed = re.compile(r"the card has (\d+) trophies, (\d+) for charts, (\d+) for days, (\d+) for long missions, (\d+) seen")
    page = re.search(r"Missions: page, (\d+) trophies, (\d+) earned, long (\d+), day (\d+)", logs["missions-page"])
    line = re.search(r"Missions: long((?: \d+/\d+)+)", logs["missions-page"])
    everything = read(full.read_bytes(), songs, gone)
    want = totals(everything)
    shown = [tuple(map(int, p.split("/"))) for p in line[1].split()] if line else []
    expect(shown == list(zip(want, steps(want))), f"the page has the long missions of the card: {shown}")
    broken = dict(everything, **{})
    broken[key] = dict(everything[key], plays=everything[key]["plays"] + 1)
    expect(totals(broken) != want, "control: one play more would be noticed")
    for name, start, earned in (("missions-page", full, 30), ("missions-done", card, 7), ("missions-new-card", empty, 0)):
        now = read(start.read_bytes(), songs, gone)
        parts = [sum(c["clears"] > 0 for c in now.values()), earned, 2 * sum(steps(totals(now)))]
        got = signed.search(logs[name])
        expect(got and [int(x) for x in got.groups()[1:4]] == parts and int(got[1]) == max(sum(parts), int(got[1]) if name == "missions-new-card" else 0),
               f"{name}: trophies {got and got.groups()}, from the card {parts}")
    expect(page and int(page[1]) == int(signed.search(logs["missions-page"])[1]), "the page shows the same number")
    went = re.search(r"Missions: to song (\d+)", logs["missions-page"])
    rows_after = re.findall(r"List: tab \d+, row (\d+)", logs["missions-page"][went.end():]) if went else []
    expect(went and rows_after and int(rows_after[0]) == other[0], f"the button on the song's mission goes there, {other[0]}: {rows_after[:1]}")
    expect("a new card, they begin again" in logs["missions-new-card"] and kept("missions-new-card")["missions.trophies"] == "0", "another card does not get the old trophies")
    for name, trophies in (("missions-other-day", "30"), ("missions-damaged", "5")):
        expect(logs[name].count(f"day {DAY}, new:") == 3 and kept(name)["missions.trophies"] == trophies, f"{name}: three new missions, the trophies stay")
    expect(have("missions-good") == [1, 1, 1], "no miss, rank S and full chain count when the result has them")
    expect(have("missions-favorite")[0] == 1, "a favorite counts")
    expect("Missions" not in logs["missions-guest"] and "CSelectGameTask" in logs["missions-guest"], "a guest has no missions")
    for name, start in (("missions-preview", full), ("missions-preview-one", card)):
        now = read(start.read_bytes(), songs, gone)
        days = [tuple(map(int, m)) for m in re.findall(r"day \d{1,3}, new: (\d+) (\d+) (\d+) (\d+)", logs[name])]
        plays = [sum(c["plays"] for k, c in now.items() if k[1] == d and c["there"]) for d in range(4)]
        usual = max(range(4), key=lambda d: (plays[d], d))
        cleared = [sum(1 for c in now.values() if c["there"] and c["clears"] and c["level"] == n) for n in range(16)]
        top = max([n for n in range(16) if cleared[n] > 1], default=max([n for n in range(16) if cleared[n]], default=3))
        picks = [m for m in days if m[0] == SONG]
        odd = [m for m in picks if not now[m[2], m[3]]["there"] or m[3] != usual or now[m[2], m[3]]["level"] > top]
        kinds = {m[0] for m in days}
        expect(len(days) == 900 and len(picks) == 300 and len({m[2] for m in picks}) > (20 if top > 4 else 3) and not odd,
               f"{name}: 300 days, {len({m[2] for m in picks})} different songs on difficulty {usual} up to level {top}, not suited: {odd[:3]}, kinds {sorted(kinds)}")

    # ---- The next start hands out the rewards, once. The arcade program reads the same card.
    second = OUT / "pc/missions-second.sav"
    shutil.copyfile(OUT / "pc/missions-done/arcade.sav", second)
    settings = (OUT / "pc/missions-done/pc.ini").read_text()
    logs = run([("missions-reward", exe, 40000, ["--free", "0"], second, settings), ("missions-arcade", arcade, 9000, ["--auto"], second)])
    got = signed.search(logs["missions-reward"])
    now = read(second.read_bytes(), songs, gone)
    expect(got and int(got[1]) == sum(c["clears"] > 0 for c in now.values()) + 12 + 2 * sum(steps(totals(now))), f"the next start has the new trophies: {got and got.groups()}")
    expect(got and int(got[1]) >= 10 > int(got[5]) and "CTrophyRewardTask" in logs["missions-reward"], "and the game's own screen hands out the reward")
    third = OUT / "pc/missions-third.sav"
    shutil.copyfile(OUT / "pc/missions-reward/arcade.sav", third)
    logs2 = run([("missions-after", exe, 9000, ["--auto"], third, settings)])
    expect("CTrophyRewardTask" not in logs2["missions-after"] and "CSelectGameTask" in logs2["missions-after"], "only once")
    # The same when the player quits right after the rewards, 60 trophies with two times 5,000 coins, and after a whole game.
    rich = ini(*done[:2], (FINISH, 9, 0, 0, 0), trophies=60)
    run([("missions-quits", exe, 4600, ["--auto"], card, rich)])
    quits = OUT / "pc/missions-quits.sav"
    shutil.copyfile(OUT / "pc/missions-quits/arcade.sav", quits)
    logs3 = run([("missions-returns", exe, 15000, ["--free", "0"], quits, rich)])
    ended = (OUT / "pc/missions-returns/arcade.sav").read_bytes()
    old, new = card.read_bytes(), quits.read_bytes()
    raised = [i for i in range(8, 2000, 4) if struct.unpack_from("<i", new, i)[0] - struct.unpack_from("<i", old, i)[0] == 10000]
    expect(len(raised) == 3 and all(ended[i:i + 4] == new[i:i + 4] for i in raised), f"10,000 coins are on the card, once: {len(raised)} numbers of the card")
    expect("CTrophyRewardTask" not in logs3["missions-returns"] and "CGameOverTask" in logs3["missions-returns"], "a player who quits does not get them again")
    expect("CSelectGameTask" in logs["missions-arcade"], "the arcade program reads the card")
    print(f"{faults} faults")
    raise SystemExit(bool(faults))


if __name__ == "__main__":
    main()
