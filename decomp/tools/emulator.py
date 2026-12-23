"""Run original and drafted functions side by side in one emulated 32-bit CPU.

Nothing here starts the game. Single functions run on prepared memory.
"""
import struct

import pefile
from capstone import CS_ARCH_X86, CS_MODE_32, Cs
from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_MODE_32, Uc
from unicorn.x86_const import (UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_ESP,
                               UC_X86_REG_FPCW)

from image import BASE, Image

GAME_FPCW = 0x007F       # 24-bit precision, see decomp/FINDINGS.md
STACK, RETURN, HEAP = 0x10018000, 0x1001F000, 0x11000000


class Machine:
    """One emulated CPU with the original at its address, a DLL of drafts, a stack and 64 KiB of free memory at HEAP."""

    def __init__(self, drafts):
        """`drafts` is the path of the DLL. It exports each draft as f and its original address."""
        self.image = Image()
        mu = self.mu = Uc(UC_ARCH_X86, UC_MODE_32)
        size = (len(self.image.mem) + 0xFFF) & ~0xFFF
        mu.mem_map(BASE, size)
        mu.mem_write(BASE, self.image.mem)
        dll = pefile.PE(str(drafts))
        code = bytes(dll.get_memory_mapped_image())
        at = dll.OPTIONAL_HEADER.ImageBase
        mu.mem_map(at, (len(code) + 0xFFFF) & ~0xFFF)
        mu.mem_write(at, code)
        self.drafts = {e.name.decode(): at + e.address for e in dll.DIRECTORY_ENTRY_EXPORT.symbols}
        mu.mem_map(0x10000000, 0x20000)
        mu.mem_map(HEAP, 0x10000)

    def write(self, address, fmt, *values):
        """Writes values in the format of `struct`, always little-endian."""
        self.mu.mem_write(address, struct.pack("<" + fmt, *values))

    def read(self, address, fmt):
        """Reads values in the format of `struct`, as a tuple."""
        return struct.unpack("<" + fmt, self.mu.mem_read(address, struct.calcsize("<" + fmt)))

    def returns(self, address, value, pop=0):
        """Replace a function with one that returns a prepared value."""
        self.mu.mem_write(address, b"\xb8" + struct.pack("<I", value) + b"\xc2" + struct.pack("<H", pop))
        self.mu.ctl_flush_tb()      # the emulator may have cached the old code

    def call(self, address, this, fmt, *args, fpcw=GAME_FPCW):
        """Call a thiscall function that pops its own arguments."""
        data = struct.pack("<I" + fmt, RETURN, *args)
        mu = self.mu
        mu.mem_write(STACK, data)
        mu.reg_write(UC_X86_REG_ESP, STACK)
        mu.reg_write(UC_X86_REG_ECX, this)
        mu.reg_write(UC_X86_REG_FPCW, fpcw)
        mu.emu_start(address, RETURN, count=200000)
        if mu.reg_read(UC_X86_REG_ESP) != STACK + len(data):
            raise RuntimeError(f"{address:08x} did not return cleanly")
        if mu.reg_read(UC_X86_REG_FPCW) != fpcw:
            raise RuntimeError(f"{address:08x} changed the FPU control word")
        v = mu.reg_read(UC_X86_REG_EAX)
        return v - (1 << 32) if v >> 31 else v

    def original(self, address):
        """The address of an original function: the address itself. The counterpart of `draft`."""
        return address

    def draft(self, address):
        """Where the draft of the original function at `address` is."""
        return self.drafts[f"f{address:08x}"]


class Coverage:
    """Which way each conditional jump of an original function went."""

    def __init__(self, machine, start, size):
        """Finds the conditional jumps in the `size` bytes from `start`. They are watched only inside a `with` block."""
        self.mu, self.seen, self.last = machine.mu, set(), None
        self.jumps = {}
        for i in Cs(CS_ARCH_X86, CS_MODE_32).disasm(machine.image.bytes(start, size), start):
            if i.mnemonic[0] == "j" and i.mnemonic != "jmp":
                self.jumps[i.address] = (int(i.op_str, 16), i.address + i.size)
        self.range = (start, start + size)

    def __enter__(self):
        """Starts watching."""
        self.hook = self.mu.hook_add(UC_HOOK_CODE, self.step, begin=self.range[0], end=self.range[1])
        self.mu.ctl_flush_tb()      # cached code would run without the hook
        return self

    def __exit__(self, *_):
        """Stops watching. What was seen stays."""
        self.mu.hook_del(self.hook)

    def step(self, mu, address, size, data):
        """Called by the emulator before each instruction. Notes where the jump before it went."""
        if self.last in self.jumps:
            self.seen.add((self.last, address))
        self.last = address

    def missed(self):
        """A line for each way of a conditional jump that was never gone. Empty when every branch was reached."""
        return [f"{a:08x} {'taken' if t == j[0] else 'not taken'}"
                for a, j in sorted(self.jumps.items()) for t in j if (a, t) not in self.seen]
