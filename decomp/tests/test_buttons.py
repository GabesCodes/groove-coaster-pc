"""Pressed, released and repeating buttons: the engine's 00455C80 in the emulator against port/flow/buttons.hpp.

    python decomp/tests/test_buttons.py      # a few seconds

The name entry moves its hand with buttons that repeat while they are held.
"""
import pathlib
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, run  # noqa: E402
from image import BASE, ROOT, Image  # noqa: E402

FRAMES, DATA, STACK, END = 60000, 0x20000000, 0x100F000, 0x100FF00


def frames(rng):
    """Buttons held for short and long times, several at once."""
    left, bits = [0] * 32, 0
    for _ in range(FRAMES):
        for i in range(32):
            left[i] -= 1
            if left[i] <= 0:
                bits ^= 1 << i
                left[i] = rng.choice([1, 2, 5, 15, 16, 17, 18, 24, 25, 33, 60, 200])
        yield bits


def main():
    """Compares pressed, released and repeated buttons of every frame.
    Returns 1 when one differs or nothing repeated, else 0."""
    from unicorn import UC_ARCH_X86, UC_MODE_32, Uc
    from unicorn.x86_const import UC_X86_REG_ESP
    run("32", f'cl /nologo /std:c++20 /O2 /MT /EHsc "{ROOT}\\decomp\\tests\\trace_buttons.cpp" /Fe:trace_buttons.exe')
    held = list(frames(random.Random(471)))
    mine = subprocess.run([str(OUT / "trace_buttons.exe")], input=struct.pack(f"<{FRAMES}I", *held), capture_output=True, check=True).stdout
    image, mu = Image(), Uc(UC_ARCH_X86, UC_MODE_32)
    mu.mem_map(BASE, (len(image.mem) + 0xFFF) & ~0xFFF)
    mu.mem_write(BASE, image.mem)
    mu.mem_map(DATA, 0x1000)
    mu.mem_map(0x1000000 & ~0xFFF, 0x10000)
    # held, pressed, released, repeated, what was held before, 32 counters
    places = [DATA + 4 * k for k in range(5)] + [DATA + 0x40]
    wrong, repeats = 0, 0
    for k, bits in enumerate(held):
        mu.mem_write(DATA, struct.pack("<I", bits))
        mu.mem_write(STACK, struct.pack("<7I", END, *places))
        mu.reg_write(UC_X86_REG_ESP, STACK)
        mu.emu_start(0x455C80, END)
        theirs = struct.unpack("<3I", mu.mem_read(DATA + 4, 12))
        ours = struct.unpack_from("<3I", mine, 12 * k)
        repeats += (theirs[2] & ~theirs[0]).bit_count()
        if theirs != ours:
            wrong += 1
            if wrong < 5:
                print(f"frame {k}: the original " + " ".join(f"{v:08x}" for v in theirs) + ", ours " + " ".join(f"{v:08x}" for v in ours))
    print(f"{FRAMES} frames of 32 buttons, {repeats} repeats: {wrong} frames differ")
    return int(bool(wrong) or not repeats)


if __name__ == "__main__":
    raise SystemExit(main())
