"""0062AE50, which shows a light pattern on the rings, against the original.

    python decomp/tests/test_lamps.py        # about 30 seconds

It is the only drafted game function that does not match: the compiler adds the start of the table one
instruction later there. Both programs run in the emulator with the same lamps and tables. What they tell
each lamp must be the same, in the same order.
"""
import math
import pathlib
import random
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "decomp/tools"), str(ROOT / "decomp/tests")]
from unicorn import UC_HOOK_CODE  # noqa: E402
from unicorn.x86_const import UC_X86_REG_ECX, UC_X86_REG_EIP, UC_X86_REG_ESP  # noqa: E402

from emulator import Coverage  # noqa: E402
from match import Matcher  # noqa: E402
from test_tables import programs  # noqa: E402

THIS, LAMPS, LIST, COLOR, COLORS, TABLE, CALLS = (0x60000000 + 0x1000 * k for k in range(7))
ORIGINAL, SIZE, SET_LEVEL = 0x62AE50, 0x166, 0x629710


def prepare(program, set_level):
    """What the lamps are told goes to program.told."""
    program.told = []

    def lamp(mu, address, size, data):
        """Answers a call to a lamp: notes the lamp and its one or three values, and returns to the caller."""
        stack = mu.reg_read(UC_X86_REG_ESP)
        count = 1 if address == set_level else 3
        back, *said = struct.unpack(f"<{count + 1}I", mu.mem_read(stack, 4 * count + 4))
        program.told.append((mu.reg_read(UC_X86_REG_ECX), *[x & 255 for x in said]))
        mu.reg_write(UC_X86_REG_ESP, stack + 4 * count + 4)
        mu.reg_write(UC_X86_REG_EIP, back)
    program.mu.hook_add(UC_HOOK_CODE, lamp, begin=set_level, end=set_level)
    program.mu.hook_add(UC_HOOK_CODE, lamp, begin=CALLS, end=CALLS)


def main():
    """Proves that both functions tell the lamps the same. Returns 1 when they do not or the control fails, else 0."""
    m = Matcher()
    mine, theirs = programs(m)
    name, coff, symbol, _ = m.found[ORIGINAL]
    world = coff.world

    def place(n):
        """The address of a symbol in our linked program."""
        return world.base + next(iter(world.places[n]))
    prepare(mine, place("?SetLevel@CLedDevice@@QAEXE@Z"))
    prepare(theirs, SET_LEVEL)
    theirs.image = m.image
    rng, wrong, said, spoiled = random.Random(471), 0, 0, 0
    with Coverage(theirs, ORIGINAL, SIZE) as seen:
        for case in range(1500):
            pictures = rng.choice([1, 2, 3, 4, 7])
            length = rng.choice([100.0, 16.6, 300.0, 1.0])
            time = rng.choice([0.0, length, length * pictures, rng.uniform(0, 5000), rng.uniform(-300, 0), 4e9, 1e12, math.inf, math.nan])
            side = rng.choice([0, 1, 0, 1, 2, 7])
            table = bytes(rng.randrange(256) for _ in range(40 * pictures))
            pointer = 0 if case % 50 == 0 else TABLE
            missing = {rng.randrange(120) for _ in range(rng.choice([0, 1, 40]))}
            lamps = b"".join(struct.pack("<I", 0 if k in missing else LAMPS + 8 * k) for k in range(120))
            for p in (mine, theirs):
                p.told, p.heap = [], 0x70000000
                p.mu.mem_write(TABLE, table)
                p.mu.mem_write(COLORS, bytes([case & 255, 100, 200, 0]))
                p.mu.mem_write(COLOR, struct.pack("<6I", 0, 0, 0, COLORS, COLORS + 3, COLORS + 4))
                p.mu.mem_write(LIST, lamps)
                p.mu.mem_write(THIS + 0x74, struct.pack("<6I", 0, 0, 0, LIST, LIST + 480, LIST + 480))
                p.mu.mem_write(CALLS + 0x100, struct.pack("<4I", CALLS, CALLS, CALLS, CALLS))
                p.mu.mem_write(LAMPS, struct.pack("<II", CALLS + 0x100, 0) * 120)
            arguments = struct.pack("<IfIfII", side, time, pictures, length, COLOR, pointer)
            mine.run(world.base + coff.at[symbol], THIS, arguments)
            theirs.run(ORIGINAL, THIS, arguments)
            said += len(theirs.told)
            if mine.told != theirs.told:
                wrong += 1
                if wrong < 6:
                    print(f"   side {side}, time {time}, {pictures} pictures of {length}: {mine.told[:4]}, the original {theirs.told[:4]}")
            if pointer and case % 10 == 0:           # the test must notice another table
                mine.told, mine.heap = [], 0x70000000
                mine.mu.mem_write(TABLE, bytes(255 - x for x in table))
                mine.run(world.base + coff.at[symbol], THIS, arguments)
                spoiled += bool(theirs.told) and mine.told == theirs.told
    missed = seen.missed()
    print(f"1500 calls, lamps were told {said} things, {wrong} calls differ")
    print(f"spoiled tables that were not noticed: {spoiled}")
    print(f"branch directions: {2 * len(seen.jumps) - len(missed)} of {2 * len(seen.jumps)}, not taken: {', '.join(missed) or 'none'}")
    return int(bool(wrong or spoiled or not said))


if __name__ == "__main__":
    raise SystemExit(main())
