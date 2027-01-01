"""The way back from the screen for difficulty and items to the song list, in the PC edition.

    python decomp/tests/test_back.py                # 1 minute

Build gc471_pc and gc471_arcade first, and run test_pc.py once, whose card is used. The arcade program is the control: it gets the same
presses and has to play the song.
"""
import concurrent.futures
import re
import sys

from test_pc import BUILD, OUT, play
from test_records import CHART, tables

SCREEN = "CDifficultyTask"
DOWN, RIGHT, BUTTON = 2, 8, 16         # of the left booster
APART = 4 | 8 * 32                     # the left stick to the left, the right one to the right
MENU = 1024                            # the key for the menu


def press(first, bits):
    """Presses something for three frames, so many frames after the screen has opened for the first time."""
    return ["--repeat", f"{SCREEN}+{first}-{first + 3}:90000:{bits}"]


def hold(first, last, bits):
    """Holds something from one frame of that screen to another, also when the next screen is there by then."""
    return ["--repeat", f"{SCREEN}+{first}-{last}:3:{bits}"]


def row(data, song, d):
    """The results of a chart on a card, by its bytes."""
    at = tables(data)[CHART][song, d]
    return data[at + 0x20:at + 0x3C]


def main():
    """Runs the test. Exit code 1 with a fault."""
    exe, arcade, card, faults = str(BUILD / "Release/gc471_pc.exe"), str(BUILD / "Release/gc471_arcade.exe"), OUT / "pc/card.sav", 0

    def expect(true, what):
        """Notes a fault unless `true`."""
        nonlocal faults
        print(f"{'ok  ' if true else 'FAIL'} {what}", flush=True)
        faults += not true

    free = ["--quick", "--auto", "--list", "BDDB"]
    goods = [f"test.goods={n}\n" for n in (0, 7)]
    jobs = [("key", exe, 6000, [*free, *press(60, MENU)], card),
            ("early", exe, 6000, [*free, *press(1, MENU)], card),          # while the screen comes in
            ("late", exe, 6000, [*free, *press(126, MENU)], card),         # the difficulty is confirmed: the menu opens, and the song comes
            ("off", exe, 6000, [*free, *press(60, MENU)], card, "list.open=0\n"),
            ("never", exe, 6000, free, card),
            ("item", exe, 20000, ["--quick", "--free", "1", "--list", "BDDB", *press(50, RIGHT), *press(80, DOWN), *press(95, BUTTON), *press(160, MENU)], card, goods[1]),
            ("shop", exe, 6000, [*free, *press(50, RIGHT), *press(80, DOWN), *press(95, BUTTON), *press(130, MENU), *press(170, MENU)], card, goods[0]),
            ("apart", exe, 6000, [*free, *hold(50, 90, APART)], card),
            ("short", exe, 6000, [*free, *hold(50, 70, APART)], card),
            ("kept", exe, 6000, [*free, *hold(50, 700, APART)], card),   # never lets go: that must not end Free Play
            ("tab", exe, 6000, [*free, *hold(50, 51, RIGHT * 32)], card),
            ("own", exe, 6000, [*free, "--set", f"test.hold={SCREEN}+50-130:L.Button9", "--set", "test.shortcuts=Stop=L.Button9"], card),
            ("solo", exe, 9000, ["--auto", *press(60, MENU)], card, "menu.limits=1\n"),
            ("guest", exe, 9000, ["--auto-guest", *press(60, MENU)], None),
            ("arcade", arcade, 9000, ["--auto", *press(60, MENU)], card)]
    with concurrent.futures.ThreadPoolExecutor(5) as pool:
        runs = {r[0][5:]: r for r in pool.map(play, [("back-" + j[0], *j[1:]) for j in jobs])}
    bad = [(n, r[1]) for n, r in runs.items() if r[1] != 0 or not r[3].rstrip().endswith("Ended") or "Failed" in r[3]]
    expect(not bad, f"{len(runs)} runs end cleanly {bad or ''}")
    logs = {n: r[3] for n, r in runs.items()}
    expect(not any("stays as it is" in t for t in logs.values()), "the guide has its picture for the way back, and the screen its hint")
    way = {n: "".join({"CSelectMusicTask": "L", SCREEN: "D", "CGameMainTask": "S"}.get(s, "") for _, s in r[2]) for n, r in runs.items()}
    left = {n: [int(s) for s in re.findall(r"Back to the song list, song (\d+)", t)] for n, t in logs.items()}

    expect(way["arcade"].startswith("LDS") and way["never"].startswith("LDS"), f"the control: without a way back the song follows: {way['arcade']}, {way['never']}")
    back = ("key", "early", "off", "item", "shop", "apart", "kept", "own", "solo", "guest")
    for name in back:
        expect(way[name].startswith("LDL") and len(left[name]) == 1, f"{name}: list, settings and the list again: {way[name]}")
    for name in ("late", "short", "tab"):
        expect(way[name].startswith("LDS") and not left[name], f"{name}: the song comes as always: {way[name]}")
    expect("Free Play ends" not in logs["kept"], "sticks that stay apart do not end Free Play in the song list")
    for name in ("key", "early", "item", "shop", "apart"):             # the song list stands on the song that was left
        rest = logs[name][logs[name].index("Back to the song list"):]
        shown = [int(n) for n in re.findall(r"List: tab \d+, row (\d+)", rest)]
        expect(shown[:1] == left[name], f"{name}: the list stands on that song: {shown[:1]}, {left[name]}")
    tabs = {n: re.findall(r"play : (SE_\w+)", logs[n][logs[n].index("Start " + SCREEN):])[:4] for n in ("tab", "apart", "never", "shop")}
    expect(tabs["tab"][1:2] == ["SE_MOVE"], f"a short push of one stick still turns the tab: {tabs['tab']}")
    expect(tabs["apart"][1:2] == ["SE_CANCEL"], f"the sign turns none on its way: {tabs['apart']}")
    expect(tabs["shop"][1:] == ["SE_MOVE", "SE_MOVE", "SE_KETTEI"] and logs["shop"].count("play : SE_CANCEL") == 2, "an open shop window is closed first")

    # ---- Nothing is used up. The song that was left has no play, and the item is there for the next one.
    before, after = card.read_bytes(), (OUT / "pc/back-item/arcade.sav").read_bytes()
    charts = [k for k, at in tables(after)[CHART].items() if row(after, *k) != row(before, *k)]
    expect(len(charts) == 1 and "Free Play ends after 1 songs" in logs["item"], f"one song was played after it, and counts: {charts}")
    expect("is used up" not in logs["item"], "the item that was confirmed before going back is not used up")
    print(f"{faults} faults")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
