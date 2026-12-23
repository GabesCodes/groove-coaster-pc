"""The reference executable, read only, plus the small lookups every tool needs."""
import bisect
import hashlib
import json
import pathlib
import re
import struct

import pefile

SHA256 = "fead3bd4d0e0985f101965edc417dd2b96522f8716ff789d84618feb0d7a2522"
ROOT = pathlib.Path(__file__).resolve().parents[2]
BASE = 0x400000
TEXT = (0x401000, 0x6AA9BC)      # .text virtual range
CRYPT = (0x6AB000, 0x6AC9E9)     # PTLCRYPT, out of bounds for this project
RDATA = (0x6AD000, 0x72E67A)
DATA = (0x72F000, 0x8310C0)


def default_exe():
    """The path of game471.exe in the game folder that private/paths.json names."""
    paths = json.loads((ROOT / "private/paths.json").read_text(encoding="utf-8"))
    return pathlib.Path(paths["GC471_GAME_DIR"]) / "game471.exe"


class Image:
    """The program as it lies in memory. All addresses are those of the running program, from BASE on."""

    def __init__(self, exe=None):
        """Reads `exe`, or the one of private/paths.json. Ends the program when it is not the reference file."""
        raw = pathlib.Path(exe or default_exe()).read_bytes()
        if hashlib.sha256(raw).hexdigest() != SHA256:
            raise SystemExit("This is not the reference game471.exe")
        self.pe = pefile.PE(data=raw)
        self.mem = bytes(self.pe.get_memory_mapped_image())
        self.imports = {i.address: (i.name or b"ordinal").decode()
                        for d in self.pe.DIRECTORY_ENTRY_IMPORT for i in d.imports}

    def bytes(self, address, size):
        """`size` bytes from `address`, fewer at the end of the program."""
        return self.mem[address - BASE:address - BASE + size]

    def u32(self, address):
        """The unsigned number of 32 bits at `address`."""
        return struct.unpack_from("<I", self.mem, address - BASE)[0]

    def f32(self, address):
        """The float at `address`."""
        return struct.unpack_from("<f", self.mem, address - BASE)[0]

    def vtables(self):
        """{vtable address: (class, offset in object)} from the surviving RTTI."""
        found = {}
        end = len(self.mem) + BASE
        for a in range(RDATA[0], RDATA[1] - 8, 4):
            col = self.u32(a)
            if not (RDATA[0] <= col < DATA[1] - 20 and in_text(self.u32(a + 4))):
                continue
            kind = self.u32(col + 12)
            if self.u32(col) != 0 or not DATA[0] <= kind < end - 100:
                continue
            name = self.bytes(kind + 8, 200).split(b"\0")[0]
            if name.startswith(b".?A"):
                found[a + 4] = (name.decode("ascii", "replace")[4:], self.u32(col + 4))
        return found


def in_text(a):
    """Whether an address lies in the program's code. It need not be the start of a function."""
    return TEXT[0] <= a < TEXT[1]


def readable(mangled):
    """Turns `CGameTask@@` or `GWTask@gw@@` into CGameTask or gw::GWTask."""
    if re.fullmatch(r"(?:\w+@)+@", mangled):
        return "::".join(reversed(mangled.rstrip("@").split("@")))
    return mangled


def owner(sorted_starts, address):
    """The last start at or before `address`, None when it lies before all of them. `sorted_starts` must be sorted."""
    i = bisect.bisect_right(sorted_starts, address) - 1
    return sorted_starts[i] if i >= 0 else None
