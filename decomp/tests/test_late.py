"""Timing of the PC edition: does a delay that is set make up for a player who is late by as much?

    python decomp/tests/test_whole.py               # first, records the plays
    python decomp/tests/test_late.py                # a minute

The PC edition plays every recorded play twice in the running game: once as it is, and once with everything pressed 6
frames later, which is exactly 100 ms, while the picture's delay is set to 100 ms. Each play has to end with the same
score, gauge, longest chain and number of each grade. Times may differ by a millisecond, because the game rounds them.

The control: the same late player without the setting has to end differently.
"""
import os
import pathlib
import struct
import sys
import time
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import test_whole as whole  # noqa: E402

RESULT = [whole.NAMES.index(n) for n in "base chainBonus gauge maxChain miss good cool great noMiss allGreat adlibHit".split()]


def last(path):
    """The state of judge and score at the end of a recorded play, and its number of frames."""
    data, at = pathlib.Path(path).read_bytes(), 20
    at += 4 + 8 * struct.unpack_from("<i", data, at)[0]            # tempos
    lanes = struct.unpack_from("<i", data, at)[0]
    at += 4
    for _ in range(lanes):
        at += 4 + 0x11C * struct.unpack_from("<i", data, at)[0]
    frames = struct.unpack_from("<i", data, at)[0]
    size = 4 * whole.STATE
    at += 4 + size + (frames - 1) * (4 + size) + 4
    state = struct.unpack_from(f"<9I{whole.STATE - 9}i", data, at)
    return [state[i] for i in RESULT], frames


def record(pool, exe, traces, name, more):
    """Has the PC edition play everything. Returns the ends by the play's name, and what went wrong."""
    folder = whole.OUT / f"late-{name}-{os.getpid()}"
    folder.mkdir(parents=True)
    env = whole.game_data()
    runs = list(pool.map(play, [(exe, folder, k, traces[k::8], env, more) for k in range(8)]))
    return {p.name: last(p) for p in folder.glob("*.trace")}, [r for r in runs if r[0] or r[1]]


def play(job):
    """One of eight runs side by side, see test_whole.play_arcade()."""
    exe, folder, *rest = job
    whole.ARCADE = folder
    return whole.play_arcade((exe, *rest))


def main():
    """Returns 1 when a play ends differently, or when the control does not."""
    clock = time.time()
    exe = str(pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else whole.ROOT / "build/Win32/Release/gc471_pc.exe").resolve())
    traces = sorted(map(str, whole.FOLDER.glob("*.trace")), key=lambda t: -os.path.getsize(t))
    if not traces:
        raise SystemExit("Run test_whole.py first")
    late = ["--free", "99", "--late", "6"]
    with ProcessPoolExecutor(8) as pool:
        plain, a = record(pool, exe, traces, "plain", late[:2])
        shifted, b = record(pool, exe, traces, "set", late + ["--set", "delay.picture=100", "--set", "delay.sound=60"])
        control, c = record(pool, exe, traces, "control", late)
    differ = [n for n in plain if n not in shifted or shifted[n][0] != plain[n][0]]
    noticed = [n for n in plain if n in control and control[n][0] != plain[n][0]]
    broken = a + b + c
    print(f"{len(plain)} plays, {sum(v[1] for v in plain.values())} frames, {len(differ)} end differently with the delay set, "
          f"{len(noticed)} without it (the control), {len(broken)} runs failed; {time.time() - clock:.0f}s")
    for n in differ[:8]:
        print("  ", n, plain[n], shifted.get(n))
    return int(bool(differ or broken or len(plain) != len(traces) or len(noticed) < len(plain) // 2))


if __name__ == "__main__":
    sys.exit(main())
