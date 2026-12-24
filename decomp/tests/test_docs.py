"""Can docs.py be fooled? Every mistake put into the documentation here must be reported.

    python decomp/tests/test_docs.py         # 35 seconds, needs docs.py --setup once

The mistakes go into copies of decomp/src and docs/guide, a few copies side by side. The unchanged copy must be without
a fault, and each other copy must report exactly the faults expected of it.
"""
import concurrent.futures
import os
import pathlib
import re
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
WORK = ROOT / "build/docs-test"

# Copy, file, old text, new text, what the report must contain, one text or several. Mistakes that touch one another are in different copies.
MISTAKES = [
    ("one", "judge.h", "    /** Shields left of the items SAFE and SUPER SAFE. Read by CTuneGameManager::DrawHud(). */\n", "",
     "Judge::Shields is not described"),
    ("one", "judge.h", "     * @param now   When the booster was pressed,", "     * @param when  When the booster was pressed,",
     ("Judge::Grade: there is no parameter when", "Judge::Grade: parameter now is not described")),
    ("one", "judge.h", "     * @param first  When the first booster pressed, in ms. Nothing happens for -1.\n", "",
     "Judge::ExpireChord: parameter first is not described"),
    ("one", "judge.h", "     * @return Always -1, for no limit.\n", "", "Judge::HiddenLimit: the return value is not described"),
    ("one", "judge.h", "///< +0A4 Setup() has run.", "// +0A4", "Judge::ready is not described"),
    ("one", "judge.h", "///< Right booster.", "// right", "SIDE_RIGHT is not described"),
    ("one", "judge.h", "/** The notes of a chart, by lane. */\n", "", "LaneList is not described"),
    ("one", "judge.h", "     * @callers UpdateMark(), UpdateDualHold()\n", "     * @callers UpdateMark(), UpdateBeat()\n",
     "Judge::UpdateHold: UpdateBeat() does not call it in the original"),
    ("one", "judge.h", "     * @callers IsFlicked()\n     */\n    int MapDirection", "     * @callers IsFlickered()\n     */\n    int MapDirection",
     "Judge::MapDirection: no function IsFlickered() exists"),
    ("one", "judging.md", "in `judge.h`.\n\n[TOC]", "in `judge.h`. See @ref guide_judgement.\n\n[TOC]", "guide_judgement"),
    ("two", "judge.h", "The @ref guide_judging \"judging guide\"", "The @ref guide_judge \"judging guide\"", "guide_judge"),
    ("two", "game.md", "which goes through #TuneStep:", "which goes through [steps](steps.html):", "broken link to steps.html"),
    ("two", "game.md", "The original begins at `0063C360`.", "The original begins at [there](class_judge.html#nowhere).", "no such place on the page"),
    ("two", "game.md", "## A screen\n", "## A screen\n\n<img src=\"https://example.com/a.png\" alt=\"\">\n", "from the internet"),
    ("two", "judge.h", "    /**\n     * Decides whether a note is finished, and applies", "    /*\n     * Decides whether a note is finished, and applies",
     "Judge::Settle is not described"),
    ("two", "judge.cpp", "/** Turns a part into percent. */\n", "", "kPercent is not described"),
    ("two", "score.cpp", " * @param kind  A #MarkKind.\n * @return Units of points, 0 for a kind without ticks.\n", " * @return Units of points, 0 for a kind without ticks.\n",
     "TickWeight: parameter kind is not described"),
    ("two", "judging.ja.md", "GREAT ではターゲットの得点がすべて入り、COOL では 75 %", "GREAT ではターゲットの得点がすべて入り、COOL では 57 %", 'judging.ja.md: "Points" lacks 75'),
    ("two", "judging.ja.md", "`JudgTimeOffset`", "`JudgeTimeOffset`", 'judging.ja.md: "The clock" lacks JudgTimeOffset'),
    ("two", "judging.ja.md", "| Judge::IsFlicked() |", "| IsFlicked() |", "guide_judging.html in Japanese lacks the link to Judge::IsFlicked()"),
    ("two", "game.ja.md", "## 画面\n", "", "game.ja.md: has 10 chapters"),
    ("two", "main.ja.md", "[Files](../files.html)", "[Files](../filez.html)", ('main.ja.md: "Where to go next" lacks files', "ja/index.html: broken link to ../filez.html")),
    ("two", "gamefiles.ja.md", "@ref guide_working \"", "@ref guide_work \"", ('gamefiles.ja.md: "Version 4.71" lacks guide_working', "unable to resolve reference to 'guide_work'")),
]

# The same for --check, which also compares with Git: file, old text, new text, what it must report.
QUICK = [
    ("judge.h", "int NextDirection(int direction);", "int NextDirection(int directions);", ("judge.h: the code is not the same", "no parameter direction", "parameter directions is not described")),
    ("note.h", "///< +B0 When the note", "///< +B4 When the note", ("field time was at +B0",)),
    ("score.h", "    // EXTERN: GC471 0x00445110\n    bool IsReady();", "    // EXTERN: GC471 0x00445110\n    /** Again. */\n    bool IsReady();",
     ("score.h: the line under an address note is not the same",)),
    ("score.cpp", "static const float kGaugeMin = 0.0f;", "static const float kGaugeMin = 0.5f;", ("score.cpp: the code is not the same", "score.cpp: the line under an address note")),
    ("port/library.hpp", "/** The folder with the update to 4.74, or an empty path without one. */\n", "", ("library::updatePath is not described",)),
    ("port/library.hpp", " * @param limit  Largest size allowed, in bytes.\n", "", ("library::read: parameter limit is not described",)),
    ("port/library.cpp", "UCHAR digest[20]{};", "UCHAR digest[21]{};", ("port/library.cpp: the code is not the same",)),
    ("decomp/tools/reach.py", "for _ in range(4000):", "for _ in range(4001):", ("decomp/tools/reach.py: the code is not the same",)),
    ("decomp/tools/slots.py", "def main():\n    \"\"\"", "def main():\n    pass\n    \"\"\"", ("main is not described", "decomp/tools/slots.py: the code is not the same")),
]


def run(name, mistakes):
    """Makes a copy with these mistakes, builds its site and returns the faults that docs.py reports, line by line."""
    folder = WORK / name
    shutil.rmtree(folder, ignore_errors=True)
    shutil.copytree(ROOT / "decomp/src", folder / "src")
    shutil.copytree(ROOT / "docs/guide", folder / "guide")
    for _, file, old, new, _ in mistakes:
        path = folder / ("guide" if file.endswith(".md") else "src") / file
        text = path.read_text(encoding="utf-8")
        if text.count(old) != 1:
            raise SystemExit(f"{file} contains this {text.count(old)} times, not once: {old!r}")
        path.write_text(text.replace(old, new), encoding="utf-8", newline="\n")
    env = dict(os.environ, GC_SOURCES=str(folder / "src"), GC_GUIDE=str(folder / "guide"), GC_DOCS=str(folder / "site"))
    done = subprocess.run([sys.executable, str(ROOT / "decomp/tools/docs.py")], env=env, capture_output=True, text=True, errors="replace")
    lines = done.stdout.splitlines()
    if not lines or not re.match(r"\d+ faults", lines[-1]):
        raise SystemExit(f"{name}: docs.py did not finish\n{done.stdout[-2000:]}\n{done.stderr[-2000:]}")
    if (done.returncode != 0) != (int(lines[-1].split()[0]) > 0):
        raise SystemExit(f"{name}: the exit code does not fit the report")
    return lines[:-3]


def main():
    """Checks that the unchanged copy has no fault and that the others report what was put in, no more and no less.
    Returns 1 when something is wrong, else 0."""
    groups = {"unchanged": [], **{n: [m for m in MISTAKES if m[0] == n] for n in dict.fromkeys(m[0] for m in MISTAKES)}}
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        reports = dict(zip(groups, pool.map(lambda g: run(*g), groups.items())))
    bad = len(reports["unchanged"])
    for line in reports["unchanged"]:
        print(f"unchanged copy: {line}")
    for name, mistakes in groups.items():
        expected = [(m[1], e) for m in mistakes for e in ([m[4]] if isinstance(m[4], str) else m[4])]
        for file, e in expected:
            if not any(e in x for x in reports[name]):
                bad += 1
                print(f"Not noticed: {e} ({file})")
        for line in reports[name]:
            if not any(e in line for _, e in expected) and name != "unchanged":
                bad += 1
                print(f"Not expected: {line}")
    folder = WORK / "quick"
    shutil.rmtree(folder, ignore_errors=True)
    shutil.copytree(ROOT / "decomp/src", folder / "game")
    for name in ("port", "decomp/tools"):
        shutil.copytree(ROOT / name, folder / "rest" / name)
    for file, old, new, expected in QUICK:
        path = folder / ("rest" if "/" in file else "game") / file
        text = path.read_text(encoding="utf-8")
        assert text.count(old) == 1, old
        path.write_text(text.replace(old, new), encoding="utf-8", newline="\n")
        done = subprocess.run([sys.executable, str(ROOT / "decomp/tools/docs.py"), "--check", file], env=dict(os.environ, GC_SOURCES=str(folder / "game"), GC_OTHERS=str(folder / "rest")),
                              capture_output=True, text=True, errors="replace")
        path.write_text(text, encoding="utf-8", newline="\n")
        lines = done.stdout.splitlines()
        for e in expected:
            if not any(e in x for x in lines) or not done.returncode:
                bad += 1
                print(f"Not noticed by --check: {e} ({file})")
        for line in lines[:-2]:
            if not any(e in line for e in expected):
                bad += 1
                print(f"Not expected from --check: {line}")
    print(f"{len(MISTAKES) + len(QUICK)} mistakes, {bad} problems")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
