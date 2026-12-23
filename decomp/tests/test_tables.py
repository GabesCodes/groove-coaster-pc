"""The tables that both programs fill in while they start, above all the scripts of the screens.

    python decomp/tests/test_tables.py       # about 20 seconds

match.py compares variables that lie ready in the file. A script table has texts in it, so a function
fills it in at startup, and the original's compiler wrote that function in another way than flow.h does.
Here the function runs in the emulator on both sides, and the filled tables are compared field by field.
Startup functions without a script are compared byte for byte.
"""
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "decomp/tools"))
from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_MODE_32, Uc  # noqa: E402
from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_EIP, UC_X86_REG_ESP, UC_X86_REG_FPCW  # noqa: E402

from emulator import GAME_FPCW  # noqa: E402
from image import BASE  # noqa: E402
from match import RUNTIME, Matcher, annotations, plain  # noqa: E402

SIZE = 88                              # of one command


class Program:
    """One of the two programs, able to run its startup functions."""

    def __init__(self, memory, base, places):
        """`memory` is the program as it lies at `base`, `places` {name: address} of the runtime functions it has."""
        self.memory, self.base, self.heap = memory, base, 0x70000000
        mu = self.mu = Uc(UC_ARCH_X86, UC_MODE_32)
        mu.mem_map(base, (len(memory) + 0xFFFF) & ~0xFFF)
        mu.mem_write(base, memory)
        mu.mem_map(0x60000000, 0x40000)
        mu.mem_map(self.heap, 0x100000)
        mu.mem_map(0, 0x1000)                   # fs:[0] of the exception frames
        self.runtime = {places[n]: n for n in places if places[n]}
        for address in self.runtime:
            mu.hook_add(UC_HOOK_CODE, self.serve, begin=address, end=address)

    def serve(self, mu, address, size, data):
        """The runtime functions, which the linked file does not have."""
        name, stack = self.runtime[address], mu.reg_read(UC_X86_REG_ESP)
        back, a, b, c, d = struct.unpack("<5I", mu.mem_read(stack, 20))
        value = 0
        if name == "new":
            value, self.heap = self.heap, self.heap + ((a + 15) & ~15)
        elif name == "memcpy":
            mu.mem_write(a, bytes(mu.mem_read(b, c)))
            value = a
        elif name in ("memcpy_s", "memmove_s"):
            mu.mem_write(a, bytes(mu.mem_read(c, d)))
        elif name == "memset":
            mu.mem_write(a, bytes([b & 255]) * c)
            value = a
        mu.reg_write(UC_X86_REG_EAX, value)
        mu.reg_write(UC_X86_REG_ESP, stack + 4)
        mu.reg_write(UC_X86_REG_EIP, back)

    def run(self, address, this=0, arguments=b""):
        """Runs a function with `this` in ecx and the bytes of its arguments on the stack."""
        self.mu.mem_write(0x60030000, struct.pack("<I", 0x60038000) + arguments)
        self.mu.reg_write(UC_X86_REG_ESP, 0x60030000)
        self.mu.reg_write(UC_X86_REG_ECX, this)
        self.mu.reg_write(UC_X86_REG_FPCW, GAME_FPCW)
        self.mu.emu_start(address, 0x60038000, count=2000000)

    def text(self, at):
        """A std::string, or None when none was made there."""
        size, room = struct.unpack("<II", self.mu.mem_read(at + 20, 8))
        if room < 15 or size > room or size > 500:
            return None
        where = at + 4 if room < 16 else struct.unpack("<I", self.mu.mem_read(at + 4, 4))[0]
        return bytes(self.mu.mem_read(where, size)).decode("ascii", "replace")

    def command(self, at):
        """One step of a script: operation, function, count, value, seconds, 12 unknown bytes and both texts."""
        op, call, count, value, time = struct.unpack("<IIIIf", self.mu.mem_read(at, 20))
        return op, call, count, value, time, bytes(self.mu.mem_read(at + 20, 12)), self.text(at + 32), self.text(at + 60)


def programs(m):
    """Mine and the original, ready to run."""
    world = next(iter(m.linked.values())).world
    names = {"new": "??2@YAPAXI@Z", "delete": "??3@YAXPAX@Z", "memcpy": "_memcpy", "memset": "_memset", "memcpy_s": "_memcpy_s",
             "memmove_s": "_memmove_s", "atexit": "_atexit"}
    here = {k: world.base + next(iter(world.places[n])) for k, n in names.items() if n in world.places}
    there = {k: RUNTIME.get(n, RUNTIME.get(plain(n))) for k, n in names.items()}
    return Program(world.memory, world.base, here), Program(m.image.mem, BASE, there)


def main():
    """Proves that both programs fill in the same tables. Returns 1 for a fault, else 0."""
    m = Matcher()
    m.pending = {}
    world = next(iter(m.linked.values())).world
    mine, theirs = programs(m)
    filled = []
    faults, tables, commands, equal, startup = 0, 0, 0, 0, 0
    pointers = [m.image.u32(a) for a in range(0x6AD000, 0x6AE000, 4)]
    starters = [a for a in pointers if 0x684000 <= a < 0x6AA9BC]
    for source, coff in sorted(m.linked.items()):
        places = {**m.places, **annotations(source)[1]}
        variables = {}
        for name, value, section, *_ in coff.symbols.values():
            if section > 0:
                variables[plain(name)] = name
        for symbol in coff.functions:
            if not symbol.startswith("??__E") or coff.at.get(symbol) is None:
                continue
            startup += 1
            label = re.match(r"\?\?__E(\w+?)@@", symbol)
            code, relocs = coff.code(symbol)
            code = code.rstrip(b"\xcc")
            label = label[1] if label else symbol
            address = places.get(label)
            if address is None:
                faults += 1
                print(f"   {source.stem} {symbol}: no known address")
                continue
            # A table with ready texts in front is only filled from some place on.
            inside = [struct.unpack_from("<I", code, at)[0] for at, (target, *_), how in relocs if target == variables.get(label) and how == 6]
            pattern = struct.pack("<I", address + (inside[0] if inside else 0))
            real = [s for s in starters if pattern in m.image.bytes(s, len(code) * 3 + 100)]
            script = any(t[0].startswith("?Seq") for _, t, _ in relocs)
            if not script:
                best = ["no startup function like it"]
                for s in starters:
                    old, new, wrong = bytearray(m.image.bytes(s, len(code))), bytearray(code), []
                    for at, (target, value, section, *_), how in relocs:
                        goal = struct.unpack_from("<i", old, at)[0] - struct.unpack_from("<i", new, at)[0]
                        goal = (goal + (s + at + 4 if how == 0x14 else 0)) & 0xFFFFFFFF
                        bad = m.check(target, goal, places, coff, section, value, s, symbol)
                        if bad and not target.startswith("??__F"):      # what atexit calls has no name to look up
                            wrong.append(f"{target} -> {goal:08x}, {bad}")
                        old[at:at + 4] = new[at:at + 4] = b"\0\0\0\0"
                    if old == new and pattern in m.image.bytes(s, len(code)) and (not wrong or best[0].startswith("no startup")):
                        best = wrong
                equal += not best
                faults += bool(best)
                if best:
                    print(f"   {source.stem} {label} {address:08x}: {best[0][:200]}")
                continue
            tables += 1
            # The function that writes the first field of this table.
            first = b"\xc7\x05" + pattern
            begin = [s for s in starters if first in m.image.bytes(s, 60) ]
            if len(begin) != 1:
                faults += 1
                print(f"   {source.stem} {label} {address:08x}: {len(begin)} startup functions")
                continue
            mine.run(world.base + coff.at[symbol])
            theirs.run(begin[0])
            targets = [struct.unpack_from("<I", world.memory, r)[0] - world.base for r in world.fields
                       if coff.at[symbol] <= r < coff.at[symbol] + len(code)]
            field = world.base + next(x for x in targets if x > world.readonly[1] and world.names.get(x, label).find(label) >= 0)     # the first one written
            size = next((min((v for n, v, s, *_ in coff.symbols.values() if s == sec and v > value), default=len(coff.sections[sec - 1][0])) - value)
                        for n, value, sec, *_ in coff.symbols.values() if n == variables.get(label))
            filled.append((source, label, places, field, address, size))
    for source, label, places, field, address, size in filled:
        for k in range(size // SIZE):
            commands += 1
            a, b = mine.command(field + SIZE * k), theirs.command(address + SIZE * k)
            wrong = []
            for n, x, y in zip(("op", "call", "count", "value", "time", "unknown", "text", "more"), a, b):
                if n in ("call", "value") and world.base < x < world.base + len(world.memory):        # an address: which function or table is it?
                    name = world.names.get(x - world.base)
                    want = places.get(name, places.get(plain(name or "")))
                    # A place in one of the tables. Variables of a file are not in the linker's list.
                    want = next((a + x - f for _, _, _, f, a, s in filled if f <= x < f + s), want)
                    x = want if want is not None else f"{name or hex(x)} without a known address"
                if x != y:
                    wrong.append(f"{n} is {x:08x}, not {y:08x}" if isinstance(x, int) and isinstance(y, int) else f"{n} is {x!r}, not {y!r}")
            if wrong:
                faults += 1
                print(f"   {source.stem} {label} {address:08x} [{k}]: " + "; ".join(wrong)[:260])
    print(f"startup functions: {startup}, {equal} without a script are equal")
    print(f"scripts: {tables} tables, {commands} commands compared, {faults} faults")
    return int(bool(faults))


if __name__ == "__main__":
    raise SystemExit(main())
