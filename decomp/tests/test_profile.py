"""0057A580, which starts a developer's stopwatch, against the original.

    python decomp/tests/test_profile.py        # about 30 seconds

It does the same with other registers, so it does not match. Both programs run in the emulator with the
same clock and the same 16 entries. The table of entries must be the same after every call.
"""
import pathlib
import random
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "decomp/tools"), str(ROOT / "decomp/tests")]
from unicorn import UC_HOOK_CODE  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EIP, UC_X86_REG_ESP  # noqa: E402

from emulator import Coverage  # noqa: E402
from match import Matcher  # noqa: E402
from test_tables import programs  # noqa: E402

ORIGINAL, SIZE = 0x57A580, 0x1C5
ENTRIES, NAME, CLOCK, STUB = (0x60000000 + 0x1000 * k for k in range(4))
WORDS = [b"", b"cpu", b"total", b"total2", b"totaX", b"a", b"GameMain", b"x" * 31, b"y" * 30, b"z" * 31, *(b"t%d" % k for k in range(20))]


def prepare(p, now, copy, guard, profiler):
    """Gives a program the clock at CLOCK and a text function, and says that its stopwatches exist.
    The other parameters are the addresses of the clock, the text function, the flag and the object."""
    mu = p.mu
    mu.mem_write(STUB, b"\xd9\x05" + struct.pack("<I", CLOCK) + b"\xc3")           # fld [CLOCK]; ret
    mu.hook_add(UC_HOOK_CODE, lambda mu, *_: mu.reg_write(UC_X86_REG_EIP, STUB), begin=now, end=now)

    def copied(mu, *_):
        """Answers strcpy_s."""
        stack = mu.reg_read(UC_X86_REG_ESP)
        back, to, size, text = struct.unpack("<4I", mu.mem_read(stack, 16))
        word = bytes(mu.mem_read(text, 64)).split(b"\0")[0] + b"\0"
        assert len(word) <= size
        mu.mem_write(to, word)
        mu.reg_write(UC_X86_REG_ESP, stack + 4)
        mu.reg_write(UC_X86_REG_EIP, back)
    mu.hook_add(UC_HOOK_CODE, copied, begin=copy, end=copy)
    mu.mem_write(guard, struct.pack("<I", 1))                  # the object exists
    p.pointer = profiler + 4


def main():
    """Proves that both functions leave the same table behind.
    Returns 1 when they do not or the control fails, else 0."""
    m = Matcher()
    mine, theirs = programs(m)
    _, coff, symbol, _ = m.found[ORIGINAL]
    world = coff.world

    def place(n):
        """The address of a symbol in our linked program."""
        return world.base + next(iter(world.places[n]))
    prepare(mine, place("?Now@CMwTimerFrequency@@QAEMXZ"), place("_strcpy_s"), place("??_B?1??Profiler@@YAPAVCMwProfiler@@XZ@51"),
            place("?profiler@?1??Profiler@@YAPAVCMwProfiler@@XZ@4V2@A"))
    prepare(theirs, 0x579EC0, 0x505E0E, 0x7DA688, 0x7DA68C)
    theirs.image = m.image
    rng, wrong, calls, filled, spoiled = random.Random(471), 0, 0, 0, 0
    with Coverage(theirs, ORIGINAL, SIZE) as seen:
        for case in range(300):
            start = bytes(rng.randrange(256) for _ in range(17 * 56)) if case % 3 else bytes(17 * 56)
            start = bytearray(start)
            for k in range(17):
                start[k * 56] = 0
            words = rng.sample(WORDS, rng.choice([1, 3, 16, 20]))
            for p in (mine, theirs):
                p.mu.mem_write(ENTRIES, bytes(start))
                p.mu.mem_write(p.pointer, struct.pack("<I", ENTRIES if case % 50 else 0))
            for _ in range(rng.choice([1, 5, 30])):
                word, colors = rng.choice(words), [rng.getrandbits(32) for _ in range(4)]
                clock = struct.pack("<f", rng.choice([0.0, 1.5, rng.uniform(0, 1e7), -3.25]))
                for p in (mine, theirs):
                    p.mu.mem_write(NAME, word + b"\0")
                    p.mu.mem_write(CLOCK, clock)
                arguments = struct.pack("<5I", NAME, *colors)
                mine.run(world.base + coff.at[symbol], 0, arguments)
                theirs.run(ORIGINAL, 0, arguments)
                calls += 1
                a, b = (bytes(p.mu.mem_read(ENTRIES, len(start))) for p in (mine, theirs))
                wrong += a != b
                filled = max(filled, sum(b[k * 56] for k in range(17)))
            if case % 50:                    # the test must notice another clock
                mine.mu.mem_write(CLOCK, struct.pack("<f", 12345.0))
                mine.run(world.base + coff.at[symbol], 0, arguments)
                theirs.run(ORIGINAL, 0, arguments)
                spoiled += mine.mu.mem_read(ENTRIES, len(start)) == theirs.mu.mem_read(ENTRIES, len(start))
    missed = seen.missed()
    print(f"{calls} calls, up to {filled} entries in use, {wrong} differ")
    print(f"spoiled clocks that were not noticed: {spoiled}")
    print(f"branch directions: {2 * len(seen.jumps) - len(missed)} of {2 * len(seen.jumps)}, not taken: {', '.join(missed) or 'none'}")
    print("not covered: names of 32 letters and more, the clock itself (it matches)")
    return int(bool(wrong or spoiled or filled < 16))


if __name__ == "__main__":
    raise SystemExit(main())
