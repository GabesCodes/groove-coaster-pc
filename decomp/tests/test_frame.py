"""The order of one frame: the original's main loop in the emulator against the arcade EXE.

    python decomp/tests/test_frame.py        # 20 seconds, needs the Win32 arcade EXE

The original's own functions run one pass (00458B70, 00458BB0, 00458A50, in the order 00458C10 gives them). Its input
object and its task system are made by their own constructors, so they stand in the list of events where they belong.
Only what they call at the end is noted: reading the devices, a task's Update and Draw, the button history, the card
reader, the scene and the display. The EXE writes the order of one of its frames into its log.
"""
import argparse
import json
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "decomp/tools"))
from build_tests import OUT  # noqa: E402
from image import BASE, Image  # noqa: E402

STACK, END, HEAP, FAKE = 0x100F0000, 0x100FF000, 0x20000000, 0x30000000
# What the original does and what the log of the EXE calls it.
NAMES = {0x456360: "devices", 0x659920: "buttons", 0x634E20: "card", 0x62CDD0: "lamps", 0x638EF3: "step"}
MISSING = {"lamps"}                        # the cabinet's lamps: no such thing here


class Machine:
    """The original with fakes that write down the order in which they are called."""

    def __init__(self):
        """Loads the program and replaces what a frame calls in the end."""
        from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_MODE_32, Uc
        image = Image()
        mu = self.mu = Uc(UC_ARCH_X86, UC_MODE_32)
        mu.mem_map(BASE, (len(image.mem) + 0xFFF) & ~0xFFF)
        mu.mem_write(BASE, image.mem)
        for at, size in ((0, 0x1000), (0x10000000, 0x100000), (HEAP, 0x100000), (FAKE, 0x10000)):
            mu.mem_map(at, size)
        self.top, self.order = HEAP, []
        for address, method in ((0x63BD20, self.new), (0x63BD00, None), (0x441FC0, None), (0x50512F, None), (0x57A460, None), (0x57A580, None),
                                (0x63BD40, None), (0x4595F0, None), (0x459970, None), (0x453D30, None), (0x45ED70, None),
                                # the objects behind the button history, the lamps and the card reader, and the headphone knob
                                (0x401040, None), (0x406EE0, None), (0x406F60, None), (0x6336A0, None)):
            mu.mem_write(address, b"\xc3")
            if method:
                mu.hook_add(UC_HOOK_CODE, method, begin=address, end=address)
        for address in NAMES:
            if address != 0x638EF3:
                mu.mem_write(address, b"\xc2\x04\x00" if address == 0x456360 else b"\xc3")
            mu.hook_add(UC_HOOK_CODE, lambda mu, at, size, _: self.order.append(NAMES[at]), begin=address, end=address)
        # Objects whose virtual functions only say that they were called.
        self.task = self.object(0x100, {0x0C: ("tasks", 0), 0x10: ("draw", 0)})
        self.program = self.object(0x800, {0x0C: (None, 0), 0x10: ("begin scene", 0), 0x14: ("end scene", 0), 0x20: ("show", 0), 0x24: (None, 0),
                                           0x2C: (None, 0)})

    def object(self, at, slots):
        """Makes an object at FAKE + `at` whose virtual functions return 1.
        `slots` is {offset in its table: (name to write down or None, a number that is not used)}.
        Returns its address."""
        from unicorn import UC_HOOK_CODE
        at += FAKE
        self.mu.mem_write(at, struct.pack("<I", at + 0x100))
        for slot, (name, pop) in slots.items():
            code = at + 0x400 + 0x10 * (slot // 4)
            self.mu.mem_write(code, b"\xb8\x01\x00\x00\x00\xc3")         # returns 1
            self.mu.mem_write(at + 0x100 + slot, struct.pack("<I", code))
            if name:
                self.mu.hook_add(UC_HOOK_CODE, lambda mu, a, s, _, n=name: self.order.append(n), begin=code, end=code)
        return at

    def new(self, mu, at, size, _):
        """Answers operator new with memory that is never used again."""
        from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_ESP
        n, = struct.unpack("<I", mu.mem_read(mu.reg_read(UC_X86_REG_ESP) + 4, 4))
        mu.reg_write(UC_X86_REG_EAX, self.top)
        self.top += n + 31 & ~15

    def put(self, at, value):
        """Writes a number of 32 bits."""
        self.mu.mem_write(at, struct.pack("<I", value))

    def call(self, address, *args, this=0):
        """Runs a function to its end and returns eax. Ends the program when it does not come back."""
        from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_EIP, UC_X86_REG_ESP
        self.mu.mem_write(STACK, struct.pack(f"<{len(args) + 1}I", END, *args))
        self.mu.reg_write(UC_X86_REG_ESP, STACK)
        self.mu.reg_write(UC_X86_REG_ECX, this)
        self.mu.emu_start(address, END, count=2_000_000)
        if self.mu.reg_read(UC_X86_REG_EIP) != END:
            raise SystemExit(f"{address:08x} did not end")
        return self.mu.reg_read(UC_X86_REG_EAX)


def original(tasks_first=False):
    """What the original does in one frame, in order. `tasks_first` makes the task system before the input object."""
    m = Machine()
    for at in (0x786FA0, 0x786FA4, 0x789404, 0x789408, 0x789418):       # the lists of events and tasks, empty
        m.put(at, 0)
    steps = [lambda: m.call(0x4566B0, this=HEAP + 0x80000),               # GWInputXio
             lambda: m.call(0x45C4B0, HEAP + 0x90000, 500, 1, HEAP + 0x90100)]     # the first task makes the task system
    m.put(HEAP + 0x90004, m.task)                                         # what 0045C1A0 and 0045C1B0 look at
    for s in reversed(steps) if tasks_first else steps:
        s()
    m.put(HEAP + 0x90004, m.task)
    m.mu.mem_write(0x638EF3, b"\x31\xc0\x8b\xe5\x5d\xc3")                 # 00638EC0 ends where its steps begin
    m.put(0x7F2414, 8)                                                    # 0063C860 has loaded everything
    m.order.clear()
    for phase in (0x458B70, 0x458BB0, 0x458A50):
        m.call(phase, this=m.program)
    return m.order


def main():
    """Compares the order with that in the log of the EXE. Returns 1 when it is another, else 0."""
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--exe", default=str(ROOT / "build/Win32/Release/gc471_arcade.exe"))
    a = p.parse_args()
    theirs = original()
    print("the original:", ", ".join(theirs))
    other = original(True)
    print("made in the other order:", "the same" if other == theirs else ", ".join(other))
    here = OUT / "frame"
    shutil.rmtree(here, ignore_errors=True)
    here.mkdir(parents=True)
    paths = json.loads((ROOT / "private/paths.json").read_text())
    env = {k: v for k, v in os.environ.items() if not k.startswith(("GC471", "GC474"))} | {k: v for k, v in paths.items() if k.startswith("GC")}
    subprocess.run([str(pathlib.Path(a.exe).resolve()), "--headless", "--fast", "--frames", "600", "--profile", str(here)], env=env, timeout=120)
    found = re.search(r"One frame: (.*)", (here / "arcade.log").read_text(errors="replace"))
    if not found:
        print("the EXE does not say how its frame goes")
        return 1
    words = found[1].split()
    mine = words[words.index("devices"):] if "devices" in words else words
    print("the EXE:     ", ", ".join(mine))
    want = [x for x in theirs if x not in MISSING and "scene" not in x]
    print("the same order" if want == mine else f"DIFFERENT, wanted {', '.join(want)}")
    return int(want != mine or other != theirs)


if __name__ == "__main__":
    raise SystemExit(main())
