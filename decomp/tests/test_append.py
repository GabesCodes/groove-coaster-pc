"""The three string functions 00409F40, 00425A10 and 00428BD0 (std::string::append) against the original.

    python decomp/tests/test_append.py       # about 20 seconds

They come from the library's header and are the same instruction by instruction, except that the game's linker
wrote the number npos (-1) into them where ours reads the constant. That is more than another address, so they
count as `equivalent` and not as `matched`. Here both run on the same strings: their own characters or somebody
else's, parts of the string itself, short ones inside the object and long ones on the heap. What must be the same:
the string, its size and room, what is returned, how much memory was asked for, and whether an error was raised.
"""
import pathlib
import random
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "decomp/tools"), str(ROOT / "decomp/tests")]
from unicorn import UC_HOOK_CODE  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_EIP, UC_X86_REG_ESP  # noqa: E402

from emulator import Coverage  # noqa: E402
from match import Matcher  # noqa: E402
from test_tables import programs  # noqa: E402

STRING = "?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@"
CASES = (("count, letter", 0x409F40, f"?append@{STRING}QAEAAV12@ID@Z"),
         ("part of a string", 0x425A10, f"?append@{STRING}QAEAAV12@ABV12@II@Z"),
         ("letters", 0x428BD0, f"?append@{STRING}QAEAAV12@PBDI@Z"))
# What the library does when a string gets too long or a place lies outside of it. The object is left as it is.
RAISE = {"too long": (0x504150, "?_Xlen@_String_base@std@@SAXXZ"), "outside": (0x504188, "?_Xran@_String_base@std@@SAXXZ")}
ONE, TWO, LETTERS, FAR = 0x60001000, 0x60002000, 0x60003000, 0x60008000
NPOS = 0xFFFFFFFF


class Raised(Exception):
    """Not used. An error is noted in `raised` of the program instead."""

    pass


def prepare(program, places):
    """Makes a program stop when it raises an error. `places` is {address: what the error is called}."""
    program.raised = None

    def stop(mu, address, size, _):
        """Notes the error and stops the emulator."""
        program.raised = places[address]
        mu.emu_stop()
    for address in places:
        program.mu.hook_add(UC_HOOK_CODE, stop, begin=address, end=address)


def put(program, at, text, room, heap):
    """A std::string as the library keeps it: the object, then 16 letters or a pointer, the size, the room."""
    if room < 16:
        inside = text.ljust(16, b"\0")
    else:
        program.mu.mem_write(heap, text + b"\0")
        inside = struct.pack("<I", heap).ljust(16, b"\0")
    program.mu.mem_write(at, struct.pack("<I", 0) + inside + struct.pack("<II", len(text), room))


def get(program, at):
    """The size, the room and the letters of a std::string, with the byte behind the last one."""
    data = bytes(program.mu.mem_read(at, 28))
    size, room = struct.unpack_from("<II", data, 20)
    where = at + 4 if room < 16 else struct.unpack_from("<I", data, 4)[0]
    return size, room, bytes(program.mu.mem_read(where, min(size, 4000) + 1))


def main():
    """Proves that the three functions do the same on 3000 calls each.
    Returns 1 when one differs or a control fails, else 0."""
    m = Matcher()
    mine, theirs = programs(m)
    world = next(iter(m.linked.values())).world
    theirs.image = m.image
    prepare(theirs, {a: k for k, (a, _) in RAISE.items()})
    prepare(mine, {world.base + next(iter(world.places[n])): k for k, (_, n) in RAISE.items()})
    rng, bad = random.Random(471), 0
    for name, address, symbol in CASES:
        here = world.base + next(iter(world.places[symbol]))
        wrong = raised = grown = unnoticed = 0
        with Coverage(theirs, address, m.ends[address] - address) as seen:
            for case in range(3000):
                size = rng.choice([0, 1, 7, 14, 15, 16, 31, 32, rng.randrange(60)])
                room = rng.choice([max(size, 15) | 15, (size + rng.randrange(1, 90)) | 15])
                text = bytes(rng.randrange(1, 256) for _ in range(size))
                other = bytes(rng.randrange(1, 256) for _ in range(rng.choice([0, 3, 15, 16, 40])))
                n = rng.choice([0, 1, 2, 5, 15, 16, 33, NPOS, NPOS - 1, NPOS - size, 0x7FFFFFFF]) if case % 3 else rng.randrange(20)
                if name == "count, letter":
                    # What is just short of the limit asks for four billion letters, which no computer of that time had.
                    n = n if n < 100 or n >= NPOS - size else 3
                    arguments = struct.pack("<II", n, rng.randrange(256))
                elif name == "letters":
                    # Its own letters, or somebody else's. A count near npos must raise before anything is read.
                    n = n if n >= NPOS - size else min(n, 50)
                    source = ("own", rng.randrange(size + 1)) if case % 2 and size else ("far", 0)
                    if source[0] == "own":
                        n = min(n, size - source[1])
                    arguments = None
                else:
                    arguments = struct.pack("<III", ONE if case % 4 == 0 else TWO, rng.choice([0, 1, len(other), len(other) + 1, size]), n)
                result = []
                for p, start in ((mine, here), (theirs, address)):
                    p.raised, p.heap = None, 0x70000000
                    p.mu.mem_write(0x70000000, bytes(0x400))
                    p.mu.mem_write(FAR, bytes(range(1, 101)))
                    put(p, ONE, text, room, LETTERS)
                    put(p, TWO, other, 15 if len(other) < 16 else 47, LETTERS + 0x800)
                    if name == "letters":
                        at = FAR if source[0] == "far" else source[1] + (ONE + 4 if room < 16 else LETTERS)
                        arguments = struct.pack("<II", at, n)
                    p.run(start, ONE, arguments)
                    done = p.raised or (p.mu.reg_read(UC_X86_REG_EAX), p.mu.reg_read(UC_X86_REG_ESP))
                    result.append((done, get(p, ONE), get(p, TWO), p.heap))
                wrong += result[0] != result[1]
                raised += isinstance(result[1][0], str)
                grown += result[1][3] != 0x70000000
                if result[0] != result[1] and wrong < 4:
                    print(f"   {name} {text!r} room {room}, {arguments.hex()}: {result[0]}, the original {result[1]}")
        # Another npos: a limit that is too low has to show.
        cell = world.base + next(iter(world.places[f"?npos@{STRING}2IB"]))
        kept = bytes(mine.mu.mem_read(cell, 4))
        mine.mu.mem_write(cell, struct.pack("<I", 20))
        for size in range(16, 30):
            result = []
            for p, start in ((mine, here), (theirs, address)):
                p.raised, p.heap = None, 0x70000000
                p.mu.mem_write(FAR, bytes(range(1, 101)))
                put(p, ONE, b"x" * size, 47, LETTERS)
                put(p, TWO, b"y" * 9, 15, LETTERS)
                p.run(start, ONE, struct.pack("<III", *{"count, letter": (9, 65, 0), "letters": (FAR, 9, 0)}.get(name, (TWO, 0, 9)))[:12 if name[0] == "p" else 8])
                result.append((p.raised, get(p, ONE)))
            unnoticed += result[0] == result[1]
        mine.mu.mem_write(cell, kept)
        missed = seen.missed()
        print(f"{address:08x} append {name}: 3000 calls, {wrong} differ; {raised} raised an error, {grown} asked for memory; "
              f"branch directions {2 * len(seen.jumps) - len(missed)} of {2 * len(seen.jumps)}, not taken: {', '.join(missed) or 'none'}; "
              f"another npos: {14 - unnoticed} of 14 noticed")
        bad += bool(wrong or not raised or not grown or kept != b"\xff" * 4 or unnoticed == 14)
    return int(bool(bad))


if __name__ == "__main__":
    raise SystemExit(main())
