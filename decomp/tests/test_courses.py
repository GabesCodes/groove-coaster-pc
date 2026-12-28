"""The courses of the PC edition: the right songs, one after the other, with the right total, and nothing lost on the way.

    python decomp/tests/test_courses.py             # 1 minute

Build gc471_pc and gc471_arcade first. The songs of the ready-made courses are drawn here once more from the game's list
of songs, and the scores are compared with the card's bytes.
"""
import concurrent.futures
import pathlib
import re
import shutil
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from test_pc import BUILD, OUT, play  # noqa: E402
from test_missions import kept, left_out, read  # noqa: E402
from test_records import catalog  # noqa: E402

DAYS = 20270101, 20270102
DAY_LEVELS = (0, (2, 3, 3, 4)), (1, (4, 5, 6, 7)), (2, (8, 9, 10, 11)), (2, (12, 12, 13, 14))   # difficulty and levels
SONGS = (65, 1), (3, 0)                # the course of the test: song and difficulty
PAGE = "DDDDB"                         # from the menu in the song list to the page of courses
OWN = PAGE + "LDB"                     # to the first course of the player
BIT = 0xFFFFFFFF


def lot(text):
    """The number that decides which songs a course has, see lot() in courses.cpp."""
    h = 2166136261
    for c in text.encode():
        h = (h ^ c) * 16777619 & BIT
    h = (h ^ h >> 16) * 0x85EBCA6B & BIT
    h = (h ^ h >> 13) * 0xC2B2AE35 & BIT
    return h ^ h >> 16


def draw(charts, seed, levels, used, only=None):
    """The songs of a ready-made course, of any difficulty or only one."""
    out = []
    for level in levels:
        song, d = min((k for k in charts[max(1, level)] if k[0] not in used and only in (None, k[1])), key=lambda k: lot(f"{seed}:{len(out)}:{k[0]}:{k[1]}"))
        out.append((song, d))
        used.add(song)
    return out


def pairs(text):
    """The songs that a line of the log names."""
    return [tuple(map(int, p.split(":"))) for p in text.split()]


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
        with concurrent.futures.ThreadPoolExecutor(6) as pool:
            done = {r[0]: r for r in pool.map(play, jobs)}
        bad = [(n, r[1]) for n, r in done.items() if r[1] != 0 or not r[3].rstrip().endswith("Ended") or "Failed" in r[3]]
        expect(not bad, f"{len(done)} runs end cleanly {bad or ''}")
        return {n: r[3] for n, r in done.items()}

    text = run([("courses-new", exe, 15500, ["--free", "1"], None)])["courses-new"]
    card = OUT / "pc/courses.sav"
    shutil.copyfile(OUT / "pc/courses-new/arcade.sav", card)
    gone = left_out(text)
    before = read(card.read_bytes(), songs, gone)

    menu = ["--repeat", "CSelectMusicTask+30-33:9000:1024"]
    base = f"missions.test={DAYS[0]}\nlist.place=0 65 0\n"
    own = base + "course.own-1=" + " ".join(f"{s}:{d}" for s, d in SONGS) + " |Test\n"

    def job(name, frames, letters, *more, ini=own, start=card, songs_after=2):
        """A run that opens the menu in the song list of Free Play and follows the letters."""
        return name, exe, frames, ["--quick", "--free", str(songs_after), "--list", "U" * 60, *menu, "--panel", letters, *more], start, ini

    def screen(name):
        """Opens the menu on a screen, a second after it has come for the first time."""
        return ["--repeat", f"{name}+60-63:9000:1024"]
    logs = run([job("courses-whole", 27500, OWN + "BB"),
                job("courses-list", 12000, PAGE + "RDB"),
                job("courses-tomorrow", 9000, PAGE, ini=own.replace(str(DAYS[0]), str(DAYS[1]))),
                job("courses-stop-before", 9500, OWN + "BDB", *screen("CDifficultyTask")),
                job("courses-stop-in", 11500, OWN + "B", "--leave", "500"),
                job("courses-stop-after", 17000, OWN + "BDB", *screen("CResultTask")),
                job("courses-again", 30000, OWN + "BDBB", "--repeat", "CGameMainTask+1500-1503:9000:1024"),
                job("courses-other-difficulty", 9500, OWN + "B", "--repeat", "CDifficultyTask+60-63:9000:2", "--repeat", "CDifficultyTask+90-93:9000:1"),
                job("courses-build", 9500, PAGE + "LDB" "Uneu" "DBBLLLB" "DBURRRBDBDDB" "RDDB", ini=base),
                job("courses-damaged", 9500, OWN + "B", ini=base + "course.own-1=99999:1 3:9 65:1 x |\ncourse.own-2=|\ncourse.best.own-1=1 2\n"),
                job("courses-short", 9500, OWN + "B", ini=base + "course.own-1=65:1 |One\n"),
                ("courses-solo", exe, 9500, ["--auto", *menu, "--panel", OWN + "B"], card, own),
                ("courses-guest", exe, 9000, ["--auto-guest", *menu, "--panel", PAGE], None, own)])

    # ---- The songs of the ready-made courses.
    charts = {n: [] for n in range(1, 16)}
    for song, (kind, levels, names) in songs.items():
        for d in range(3):
            if kind == 0 and names[d] and (song, "") not in gone:
                charts[min(max(levels[d], 1), 15)].append((song, d))
    for name, day in zip(("courses-whole", "courses-tomorrow"), DAYS):
        used, want = set(), {}
        for n, (difficulty, levels) in enumerate(DAY_LEVELS, 1):
            want[n] = draw(charts, f"day:{day}:{n}", levels, used, difficulty)
        got = {int(n): pairs(p) for n, p in re.findall(rf"Courses: day {day}, (\d): (.*)", logs[name])}
        expect(got == want and sum(map(len, want.values())) == 16 == len(used), f"the four courses of {day}: {got}")
        expect([{d for _, d in got[n]} for n in (1, 2, 3, 4)] == [{0}, {1}, {2}, {2}], "each has only charts of the difficulty in its name")
    want = {}
    for level in range(1, 16):
        used = set()
        for s in "ab":
            want[f"level-{level}-{s}"] = draw(charts, f"level-{level}-{s}", (level - 1, level, level, level), used)
    got = {k: pairs(p) for k, p in re.findall(r"Courses: (level-\d+-[ab]): (.*)", logs["courses-list"])}
    expect(got == want and len(got) == 30, f"{len(got)} courses by level have the right songs")

    # ---- A whole course.
    log, now = logs["courses-whole"], read((OUT / "pc/courses-whole/arcade.sav").read_bytes(), songs, gone)
    results = [tuple(map(int, r)) for r in re.findall(r"Course: result \d+, song (\d+) (\d+), (\d+) points", log)]
    expect([r[:2] for r in results] == list(SONGS), f"both songs with the course's difficulty: {results}")
    expect(all(now[s, d]["score"] == p and now[s, d]["plays"] == before[s, d]["plays"] + 1 for s, d, p in results), "the card has the same scores, each song played once")
    total = sum(r[2] for r in results)
    best = kept("courses-whole")["course.best.own-1"].split()
    expect(best[1:3] == [str(total), "1"] and f"over, {total} points" in log, f"the total is kept: {best}")
    at = log.index("Course: own-1 begins")
    order = re.findall(r"Start (C(?:SelectMusic|Difficulty|GameMain|Result|Reward)Task)", log[at:])
    expect(order[:7] == ["CDifficultyTask", "CGameMainTask", "CResultTask"] * 2 + ["CSelectMusicTask"] and "CRewardTask" in order[7:],
           "no song list between the songs, and Free Play goes on to its end")
    expect("Free Play ends after 2 songs" in log, "both count as songs of Free Play")
    log = logs["courses-again"]
    expect(log.count("begins again") == 1 and "Course: own-1 is over" in log[log.index("begins again"):] and log.count("Course: result") == 2, "a course can begin again from inside a song, and then ends")

    # ---- Stopping.
    old = card.read_bytes()
    for name, counted in (("courses-stop-before", 0), ("courses-stop-in", 0), ("courses-stop-after", 1)):
        log = logs[name]
        after = log[log.index("is stopped"):] if "is stopped" in log else ""
        then = re.findall(r"Start (C(?:SelectMusic|Difficulty|GameMain|Result)Task)", after)
        new = read((OUT / "pc" / name / "arcade.sav").read_bytes(), songs, gone)
        plays = sum(c["plays"] for c in new.values()) - sum(c["plays"] for c in before.values())
        expect(after and then[:1] == ["CSelectMusicTask"] and plays == counted and "course.best.own-1" not in kept(name),
               f"{name}: the song list follows, {plays} songs on the card, no result of the course")
    expect("the card is as before" in logs["courses-stop-in"], "a song that was left gives everything back")
    expect("Item" not in logs["courses-stop-before"].split("is stopped")[-1], "nothing is used up when the course stops before the song")

    # ---- The choices of the player.
    expect("Start CGameMainTask" in logs["courses-other-difficulty"] and "Course: song 1 of 2, 65 1" in logs["courses-other-difficulty"], "the song starts after pushes up and down")
    built = kept("courses-build").get("course.own-1", "")
    expect(re.fullmatch(r"(\d+):0 (?!\1:)\d+:1 \|My course 1neu", built) is not None, f"a course can be put together: {built}")
    for name, why in (("courses-damaged", "one with a single good song"), ("courses-short", "one with one song"), ("courses-solo", "one in an ordinary game")):
        expect("Course: own-1 begins" not in logs[name], f"{why} does not start")
    expect("Course" not in logs["courses-guest"] and "CSelectMusicTask" in logs["courses-guest"], "a guest has no courses")

    # ---- A trophy for the first clear, the best result, another card, F5.
    first = f"course.best.own-1={best[0]} {total + 1} 3 1 0\n"
    second = f"course.best.own-1={best[0]} {total - 1} 3 0 0\n"
    logs = run([job("courses-worse", 27500, OWN + "B", ini=own + first), job("courses-better", 27500, OWN + "B", ini=own + second + "courses.pretend=1\n"),
                job("courses-changed", 27500, OWN + "B", ini=own + f"course.best.own-1={int(best[0]) ^ 1} 1900000 9 1 1\n"),
                job("courses-trophy", 50000, PAGE + "RDBB", ini=own + "courses.pretend=1\n", songs_after=4),
                ("courses-arcade", arcade, 9000, ["--auto"], OUT / "pc/courses-whole/arcade.sav")])
    for name, wish in (("courses-worse", [best[0], str(total + 1), "4", "1", "0"]), ("courses-better", [best[0], str(total), "4", "1", "1"]),
                       ("courses-changed", [best[0], str(total), "1", best[3], best[4]])):
        have = kept(name)["course.best.own-1"].split()
        expect(have == wish, f"{name}: {have}")
    trophy = kept("courses-trophy")
    expect(trophy.get("missions.trophies") is not None and "Course: level-1-a is over" in logs["courses-trophy"] and trophy["course.best.level-1-a"].split()[3] == "1",
           f"a ready-made course is cleared: {trophy.get('course.best.level-1-a')}")
    # The missions of the day earn trophies too, so the difference between the two runs is what counts.
    done = [int(m[1]) for m in re.finditer(r"(\d+) earned$", logs["courses-trophy"], re.M)]
    expect(int(trophy["missions.trophies"]) == done[-1] + 1, f"1 trophy for it, on top of {done[-1]} for missions")
    expect(int(kept("courses-better").get("missions.trophies", 0)) == int((re.findall(r"(\d+) earned$", logs["courses-better"], re.M) or [0])[-1]), "none for a course of the player's own")
    logs = run([job("courses-twice", 50000, PAGE + "RDBB", ini=own + "courses.pretend=1\n" + f"course.best.level-1-a={trophy['course.best.level-1-a']}\n", songs_after=4),
                ("courses-new-card", exe, 9000, ["--auto"], None, own + first + "missions.day=1\n")])
    done = [int(m[1]) for m in re.finditer(r"(\d+) earned$", logs["courses-twice"], re.M)]
    expect(int(kept("courses-twice")["missions.trophies"]) == done[-1] and kept("courses-twice")["course.best.level-1-a"].split()[2] == "2", "and none the second time")
    new = kept("courses-new-card")
    expect(new["course.best.own-1"] == "" and new["course.own-1"].endswith("|Test"), "another card has no results, but the player's courses stay")
    expect(old == card.read_bytes(), "the card of the test was only read")
    print(f"{faults} faults")
    raise SystemExit(bool(faults))


if __name__ == "__main__":
    main()
