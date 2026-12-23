"""A test player who presses anything, for hours: does the arcade EXE crash, get stuck or grow?

    python decomp/tests/run_wild.py --seeds 1 2 3 --frames 2300000              # about 67 credits each, 10 to 15 minutes
    python decomp/tests/run_wild.py --exe build/asan/Release --seeds 1          # with the address checker, about an hour
    python decomp/tests/run_wild.py --quits 20 --seeds 1 2                      # one card kept through 20 quits each

Works on a copy of the EXE, so that building can go on. Logs are in build/wild. Fails when a run does.
"""
import argparse
import json
import os
import pathlib
import random
import re
import shutil
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / "build/wild"


def play(exe, name, seed, frames, keep=False):
    """One run. Returns whether it was clean, and a line about it."""
    paths = json.loads((ROOT / "private/paths.json").read_text(encoding="utf-8"))
    folder = OUT / name
    if not keep:
        shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, **{k: v for k, v in paths.items() if k.startswith("GC")}, ASAN_OPTIONS=
               "new_delete_type_mismatch=0:alloc_dealloc_mismatch=0:halt_on_error=1:quarantine_size_mb=64")
    env.update({k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
    start = time.time()
    with open(folder / "out.txt", "w") as out:
        code = subprocess.run([str(exe), "--headless", "--fast", "--wild", str(seed), "--frames", str(frames), "--profile", str(folder)],
                              env=env, cwd=folder, stdout=out, stderr=subprocess.STDOUT).returncode
    log = (folder / "arcade.log").read_text(errors="replace")
    memory = [int(x) // 1024 for x in re.findall(r"songs, (\d+) KB", log)]
    faults = re.findall(r"(?:Failed|Stopped|Crash|A screen does not end).*", log)
    faults += re.findall(r"ERROR: AddressSanitizer.*", (folder / "out.txt").read_text(errors="replace"))
    clean = code == 0 and not faults and log.rstrip().endswith("Ended")
    grown = f", memory {memory[0]} MB, middle {memory[len(memory) // 2]} MB, end {memory[-1]} MB" if memory else ""
    return clean, f"{'ok  ' if clean else 'FAIL'} {name}: {frames} frames, {len(memory)} credits{grown}, exit {code}, {time.time() - start:.0f}s {faults[:2] or ''}"


def quits(exe, seed, count):
    """Plays `count` short runs one after the other with one card, each stopped at a random frame.
    Returns the answers of play()."""
    rng, results = random.Random(seed), []
    for i in range(count):
        results.append(play(exe, f"quit{seed}", seed * 1000 + i, rng.randrange(300, 45000), i > 0))
    return results


def main():
    """Runs all seeds side by side. Returns whether one failed."""
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--exe", default="build/Win32/Release", help="folder with gc471_arcade.exe")
    p.add_argument("--seeds", type=int, nargs="+", default=[1, 2, 3])
    p.add_argument("--frames", type=int, default=2300000)
    p.add_argument("--quits", type=int, default=0, help="so many short runs with one card instead")
    p.add_argument("--jobs", type=int, default=4)
    o = p.parse_args()
    source = (ROOT / o.exe).resolve()
    here = OUT / ("exe-" + source.parent.name)
    here.mkdir(parents=True, exist_ok=True)
    for f in [source / "gc471_arcade.exe", *source.glob("clang_rt*.dll")]:
        shutil.copy2(f, here)
    exe, bad = here / "gc471_arcade.exe", 0
    with ThreadPoolExecutor(o.jobs) as pool:
        work = (lambda s: quits(exe, s, o.quits)) if o.quits else (lambda s: [play(exe, f"seed{s}", s, o.frames)])
        for results in pool.map(work, o.seeds):
            for clean, line in results:
                bad += not clean
                print(line, flush=True)
    print(f"{bad} failed")
    return bad > 0


if __name__ == "__main__":
    sys.exit(main())
