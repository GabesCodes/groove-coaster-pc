"""Every chart in the EXE: loads each one the way the game does and plays its beginning.

    python decomp/tests/test_tour.py                  # all charts, 5 to 20 minutes, depending on the disk
    python decomp/tests/test_tour.py --parts 1/8      # the first of eight parts

Without a display. Fails when a chart is missing from the log, has no notes, or a file that a song needs cannot be
read. Shows that the charts load and start, not that they look right.
"""
import argparse
import re
import shutil
import subprocess
import sys
import time
import pathlib
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, game_data  # noqa: E402
from image import ROOT  # noqa: E402

FRAMES = 45


def tour(job):
    """Plays one part of the charts. Returns what went wrong, the charts that were played, how many there were to play,
    and the number of all charts and of notes."""
    exe, part, parts = job
    folder = OUT / "tour" / str(part)
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    done = subprocess.run([exe, "--headless", "--fast", "--profile", str(folder), "--tour", str(part), str(parts), str(FRAMES)],
                          env=game_data(), cwd=folder)
    log = (folder / "arcade.log").read_text(errors="replace")
    faults = [line.strip() for line in log.splitlines() if re.search(r"Failed|Stopped|Crash|Cannot read", line)]
    if done.returncode:
        faults.append(f"part {part}: exit code {done.returncode}")
    charts = re.findall(r"Tour: song (\d+) difficulty (\d), (\d+) notes", log)
    faults += [f"song {s} difficulty {d} has no notes" for s, d, n in charts if n == "0"]
    planned = re.search(r"Tour: (\d+) of (\d+) charts", log)
    here, everywhere = map(int, planned.groups()) if planned else (0, 0)
    if len(charts) != here or not planned:
        faults.append(f"part {part}: {len(charts)} of {here} charts played")
    return faults, [(int(s), int(d)) for s, d, _ in charts], everywhere, sum(int(n) for *_, n in charts)


def main():
    """Plays the parts side by side. Returns 1 when something went wrong, else 0."""
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--jobs", type=int, default=12)
    p.add_argument("--parts", default="", help="N/M: only the N-th of M parts")
    p.add_argument("--exe", default=str(ROOT / "build/Win32/Release/gc471_arcade.exe"))
    a = p.parse_args()
    clock = time.time()
    pieces = a.jobs * 4
    wanted = range(pieces)
    if a.parts:
        n, m = map(int, a.parts.split("/"))
        wanted = range(n - 1, pieces, m)
    with ThreadPoolExecutor(a.jobs) as pool:
        results = list(pool.map(tour, [(a.exe, k, pieces) for k in wanted]))
    faults = [f for r in results for f in r[0]]
    charts = {c for r in results for c in r[1]}
    everywhere = max(r[2] for r in results)
    if not a.parts and len(charts) != everywhere:
        faults.append(f"{len(charts)} different charts of {everywhere}")
    for f in faults[:12]:
        print(f)
    print(f"{len(charts)} of {everywhere} charts of {len({s for s, _ in charts})} songs played, {sum(r[3] for r in results)} notes, "
          f"{len(faults)} faults, {time.time() - clock:.0f}s")
    return int(bool(faults) or not charts)


if __name__ == "__main__":
    sys.exit(main())
