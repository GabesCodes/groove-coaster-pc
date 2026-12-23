"""Song select and difficulty select: whole visits in the original program, in the emulator, against
decomp/src/selectmusic.cpp and difficulty.cpp as the arcade EXE compiles them.

    python decomp/tests/test_select.py                 # 120 visits to song select and 600 to difficulty select, 2 minutes
    python decomp/tests/test_select.py --show 17 select    # what both did in one case, up to the first difference

Everything around the screens is a fake that answers from its own arguments and the number of the case, the same
on both sides (select_fakes.hpp). Songs, levels, records, locks, marks, buttons and the length of a frame differ
from case to case, and every 20th case has the game's own songs. After every step the test compares the lists with their folders, the focus, the timer, the
choices, and every call to a movie, the sounds, the voice and the other tasks, in their order.
"""
import argparse
import collections
import csv
import json
import pathlib
import re
import struct
import subprocess
import sys
import time
import zlib
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, run  # noqa: E402
from image import BASE, ROOT, Image  # noqa: E402

STACK, END, FAKES, HEAP, HEAP_SIZE = 0x100F0000, 0x100FF000, 0x20000000, 0x30000000, 0x4000000
SLOTS = FAKES + 0x80000                # what the fake virtual tables point to
CLIP, PANEL = SLOTS, SLOTS + 0x1000
FIRST = b"059aejkpuz\xB1\xB5\xB6\xBB\xC0\xC4\xC5\xCA\xCF\xD3\xD4\xD7\xDC\xDD"
SPACES = ("Inputs", "Options", "Exp", "Rule", "Avatars", "AppTimer", "Common2D", "Session", "VoiceTask", "GuideVoice", "StageBgmTask",
          "Common3D", "Event", "Talker", "Link", "Script")
NAN = 0x7FC00000


def signed(v):
    """The lower 32 bits of a number, read as signed."""
    v &= 0xFFFFFFFF
    return v - (1 << 32) if v >> 31 else v


def bits(v):
    """A float as the 32 bits that the game keeps."""
    return struct.unpack("<I", struct.pack("<f", v))[0]


def game_songs():
    """stage_param.dat: only what these screens read."""
    data = (pathlib.Path(json.loads((ROOT / "private/paths.json").read_text())["GC471_GAME_DIR"]) / "data/boot/stage_param.dat").read_bytes()
    at, songs = 2, []

    def take(n):
        """The next `n` bytes."""
        nonlocal at
        at += n
        return data[at - n:at]

    def text():
        """The next text, which has its length in front."""
        return take(take(1)[0])
    for _ in range(struct.unpack(">H", data[:2])[0]):
        s = {"id": struct.unpack(">I", take(4))[0]}
        for _ in range(4):
            text()
        s["key"], s["genre"] = text().decode("utf-8").encode("cp932").replace(b" ", b"_"), take(1)[0]    # as 005D8E40 converts it
        text()
        s["level"], s["tempo"] = list(take(4)), text().replace(b" ", b"_")
        take(21)
        s["kind"] = take(1)[0]
        for _ in range(14):
            text()
        take(6)
        text()
        s["first"] = take(1)[0]
        songs.append(s)
    return sorted(songs, key=lambda s: s["id"])


class Hangs(Exception):
    """A function of the original does not come to its end."""

    pass


class Original:
    """The original's functions with fakes around them."""
    FLOAT = FAKES + 0x63000
    OWN = ""                           # the source file whose functions run

    def __init__(self):
        """Loads the program and puts a fake in the place of everything around the screen."""
        from capstone import CS_ARCH_X86, CS_MODE_32, Cs
        from unicorn import UC_ARCH_X86, UC_HOOK_BLOCK, UC_HOOK_CODE, UC_MODE_32, Uc
        image = self.image = Image()
        mu = self.mu = Uc(UC_ARCH_X86, UC_MODE_32)
        mu.mem_map(BASE, (len(image.mem) + 0xFFF) & ~0xFFF)
        mu.mem_write(BASE, image.mem)
        for at, size in ((0, 0x1000), (0x10000000, 0x100000), (FAKES, 0x100000), (HEAP, HEAP_SIZE)):
            mu.mem_map(at, size)
        self.md = Cs(CS_ARCH_X86, CS_MODE_32)
        self.sizes = {int(r["address"], 16): int(r["size"]) for r in csv.DictReader((ROOT / "decomp/functions.csv").open(encoding="utf-8"))}
        self.object = {n: FAKES + 0x2000 * k for k, n in enumerate(SPACES)}
        self.fakes = {}
        for address, name in self.functions().items():
            method = getattr(self, "f_" + re.sub(r"\W", "_", name), None)
            if name in self.object:
                method = lambda t, a, n=name: self.object[n]             # noqa: E731
            pop = 0
            for i in self.md.disasm(image.bytes(address, self.sizes[address]), address):
                if i.mnemonic == "ret":
                    pop = int(i.op_str or "0", 0)
            self.hook(address, method, pop)
        mu.mem_write(0x6350C0, b"\xd9\x05" + struct.pack("<I", self.FLOAT) + b"\xc3")
        for slot, method, pop in ((0xBC, self.clip_visible, 4), (0xC4, self.clip_color, 4), (0xF4, self.clip_find, 4), (0xF8, self.clip_find, 4),
                                  (0xFC, self.clip_matrix, 4), (0x10C, self.clip_goto, 8)):
            self.hook(CLIP + slot, method, pop)
        for slot, text in ((0x10, "time show"), (0x14, "time hide"), (0x20, "time clear")):
            self.hook(PANEL + slot, lambda t, a, x=text: self.do(x) and 0, 0)
        self.hook(PANEL + 0x1C, lambda t, a: self.do(f"time {signed(a[0])} {int(a[1] & 255 != 0)} {signed(a[2])}") and 0, 12)
        for k in range(90):
            self.put(FAKES + 0x60000 + 4 * k, CLIP + 4 * k)
            self.put(FAKES + 0x61000 + 4 * k, PANEL + 4 * k)
        self.put(FAKES + 0x62000, FAKES + 0x61000)                       # the panel
        self.jumps, self.seen, self.last = {}, set(), 0
        for address in self.own():
            size = self.sizes[address]
            for i in self.md.disasm(image.bytes(address, size), address):
                if i.mnemonic[0] == "j" and i.mnemonic != "jmp":
                    self.jumps[i.address + i.size] = (i.address, int(i.op_str, 16))
            mu.hook_add(UC_HOOK_BLOCK, self.block, begin=address, end=address + size)
        self.error = None

    def own(self):
        """The addresses of the functions that run for real."""
        source = (ROOT / "decomp/src" / self.OWN).read_text(encoding="utf-8")
        return [int(a, 16) for a in re.findall(r"// FUNCTION: GC471 0x(\w{8})", source)]

    def functions(self):
        """{address: name} of everything that is a fake."""
        return {0x401040: "Inputs", 0x4011D0: "Options", 0x401200: "Exp", 0x401260: "Rule", 0x401300: "Avatars", 0x404580: "AppTimer",
                0x5F4BD0: "Common2D", 0x63BB00: "Session", 0x60F240: "VoiceTask", 0x610400: "GuideVoice", 0x60FEA0: "StageBgmTask",
                0x577830: "Common3D", 0x5B6040: "Talker", 0x63BB10: "Link",
                0x40CE30: "CompareText", 0x416B50: "SignedIn", 0x42A4E0: "LevelLimit", 0x42A740: "MoveMatrix",
                0x4DAF20: "Goto", 0x4DAF60: "GotoAt", 0x4DAFA0: "Find", 0x4DC330: "SetText", 0x4DF7B0: "Attach", 0x62FFF0: "Movie",
                0x5B6050: "TalkerClose", 0x5B6080: "TalkerOpen", 0x5B6AE0: "SpeaksAbroad", 0x5E5CD0: "Song", 0x5F4ED0: "HideControls",
                0x5F54C0: "ShowControls", 0x60F660: "VoiceStop", 0x60F780: "Say", 0x60FEB0: "BgmStop", 0x6128F0: "Sound",
                0x577610: "Close3D", 0x577630: "Open3D", 0x6219A0: "ExtraState", 0x6266F0: "BestScore", 0x6267D0: "PerfectCount",
                0x626840: "FullChainCount", 0x6268B0: "NoMissCount", 0x626920: "ClearCount", 0x626990: "PlayCount", 0x658000: "Badge",
                0x633D70: "FormatNumber", 0x6350C0: "Seconds", 0x6362C0: "StageCount", 0x636350: "StagesLeft", 0x63BB40: "Region",
                0x63BD20: "new", 0x63BD00: "delete", 0x6597F0: "IsAnyPressed", 0x505802: "sprintf_s", 0x505820: "snprintf_s", 0x505785: "sprintf"}

    # ---- the machine
    def hook(self, address, method, pop):
        """Puts a fake at an address. `pop` is how many bytes of arguments the function takes from the stack."""
        from unicorn import UC_HOOK_CODE
        if method is None:
            raise SystemExit(f"no fake for {address:08x}")
        self.fakes[address] = method
        self.mu.mem_write(address, b"\xc2" + struct.pack("<H", pop) if pop else b"\xc3")
        self.mu.hook_add(UC_HOOK_CODE, self.fake, begin=address, end=address)

    def block(self, mu, at, size, _):
        """Called for each piece of code without a jump. Notes which way a conditional jump went."""
        if self.last in self.jumps:
            self.seen.add((self.last, at))
        self.last = at + size

    def fake(self, mu, at, size, _):
        """Called at the start of a replaced function. Asks its method, which gets `this` and twelve arguments.
        None leaves eax as it is. An error stops the emulator and is kept for call()."""
        from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_ESP
        stack = struct.unpack("<12I", mu.mem_read(mu.reg_read(UC_X86_REG_ESP) + 4, 48))
        self.last = 0
        try:
            answer = self.fakes[at](mu.reg_read(UC_X86_REG_ECX), stack)
        except Exception as e:                      # not to be lost inside the emulator
            self.error = self.error or e
            mu.emu_stop()
            return
        if answer is not None:
            mu.reg_write(UC_X86_REG_EAX, int(answer) & 0xFFFFFFFF)

    def call(self, address, *args, this=0, count=2_000_000_000):
        """Runs a function and returns eax. Raises Hangs when it does not end after `count` instructions."""
        from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_EIP, UC_X86_REG_ESP, UC_X86_REG_FPCW
        mu, self.last = self.mu, 0
        mu.mem_write(STACK, struct.pack(f"<{len(args) + 1}I", END, *(a & 0xFFFFFFFF for a in args)))
        mu.reg_write(UC_X86_REG_ESP, STACK)
        mu.reg_write(UC_X86_REG_ECX, this)
        mu.reg_write(UC_X86_REG_FPCW, 0x7F)
        mu.emu_start(address, END, count=count)
        if self.error:
            raise self.error
        if mu.reg_read(UC_X86_REG_EIP) != END:
            raise Hangs(f"{address:08x} does not end")
        return mu.reg_read(UC_X86_REG_EAX)

    def put(self, at, *values):
        """Writes numbers of 32 bits one after the other."""
        self.mu.mem_write(at, struct.pack(f"<{len(values)}I", *(v & 0xFFFFFFFF for v in values)))

    def u32(self, at, n=0):
        """The unsigned number at an address, or `n` of them as a tuple."""
        got = struct.unpack(f"<{n or 1}I", self.mu.mem_read(at, 4 * (n or 1)))
        return got if n else got[0]

    def i32(self, at):
        """The signed number at an address."""
        return signed(self.u32(at))

    def u8(self, at):
        """The byte at an address."""
        return self.mu.mem_read(at, 1)[0]

    def byte(self, at, value):
        """Writes one byte."""
        self.mu.mem_write(at, bytes([int(value)]))

    def text(self, at):
        """The text at an address."""
        out = b""
        while b"\0" not in out:
            out += bytes(self.mu.mem_read(at + len(out), 64))
        return out.partition(b"\0")[0].decode("latin1")

    def make(self, size):
        """A new block of memory. Nothing is used twice within a case."""
        self.heap += size + 15 & ~15
        if self.heap > HEAP + HEAP_SIZE:
            raise MemoryError
        return self.heap - (size + 15 & ~15)

    def string(self, text):
        """The address of a new copy of a text."""
        at = self.make(len(text) + 1)
        self.mu.mem_write(at, text + b"\0")
        return at

    def vector(self, at, items=b"", count=0):
        """A std::vector as the game's own constructor leaves it, with these items."""
        self.call(0x441C00, this=at)
        if items:
            first = self.make(len(items))
            self.mu.mem_write(first, items)
            self.put(at + 12, first, first + len(items), first + len(items))
        return at

    def items(self, at, size):
        """The items of a std::vector as bytes, `size` for each."""
        first, last = self.u32(at + 12, 2)
        data = bytes(self.mu.mem_read(first, last - first)) if last > first else b""
        return [data[k:k + size] for k in range(0, len(data), size)]

    # ---- as in select_fakes.hpp
    def ask(self, text):
        """The answer to a question: a number made from its text and the number of the case."""
        h = self.seed
        for c in text.encode("latin1"):
            h = (h ^ c) * 16777619 & 0xFFFFFFFF
        h ^= h >> 15
        h = h * 0x85EBCA6B & 0xFFFFFFFF
        return h ^ h >> 13

    def do(self, text):
        """Notes an action and returns a number for it."""
        self.out.append(text)
        return self.ask(text)

    def f_new(self, t, a):
        """A new block of memory."""
        return self.make(a[0])

    def f_delete(self, t, a):
        """Freed memory is not used again."""
        pass

    def format(self, form, values):
        """What printf makes of a format and its values. Knows %s, %d with a width, %c and %%."""
        text, k = self.text(form), 0

        def one(m):
            """The text for one place in the format."""
            nonlocal k
            if m[0] == "%%":
                return "%"
            k += 1
            v = values[k - 1]
            return self.text(v) if m[2] == "s" else chr(v & 255) if m[2] == "c" else ("%" + m[1] + "d") % signed(v)
        return re.sub(r"%(0?\d*)([sdc])|%%", one, text)

    def f_sprintf(self, t, a):
        """Writes the formatted text."""
        self.mu.mem_write(a[0], self.format(a[1], a[2:]).encode("latin1") + b"\0")

    def f_sprintf_s(self, t, a):
        """Writes the formatted text. The size of the room is not looked at."""
        self.mu.mem_write(a[0], self.format(a[2], a[3:]).encode("latin1") + b"\0")

    def f_snprintf_s(self, t, a):
        """Writes the formatted text, cut to the room."""
        self.mu.mem_write(a[0], self.format(a[3], a[4:])[:a[1] - 1].encode("latin1") + b"\0")

    def clip_of(self, name):
        """The clip with this name in the log, made when it is asked for the first time."""
        if name not in self.clips:
            self.clips[name] = at = self.make(8)
            self.put(at, FAKES + 0x60000)
            self.names[at] = name
        return self.clips[name]

    def f_Movie(self, t, a):
        """The movie of the screen."""
        return self.clip_of("movie")

    def f_Goto(self, t, a):
        """Notes the label. It is always there."""
        self.do(f"goto {self.text(a[0])}")
        return 1

    def f_GotoAt(self, t, a):
        """Notes the clip and the label. They are always there."""
        self.do(f"goto {self.text(a[0])} {self.text(a[1])}")
        return 1

    def f_SetText(self, t, a):
        """Notes the field and its text."""
        self.do(f"text {self.text(a[0])} '{self.text(a[1])}'")
        return 1

    def f_Find(self, t, a):
        """The clip at a path. One of eight paths does not exist."""
        path = self.text(a[0])
        return self.clip_of(path) if self.ask(f"find {path}") % 8 else 0

    def f_Attach(self, t, a):
        """Notes which clip is added, at which depth and where. Returns the new clip."""
        library = self.text(a[0])
        self.do(f"attach {library} {signed(a[1])} {self.text(a[2])}")
        return self.clip_of(f"{library} {signed(a[1])}")

    def f_MoveMatrix(self, t, a):
        """Writes a matrix that holds only the three numbers of the place."""
        self.mu.mem_write(a[0], struct.pack("<3I", *a[1:4]) + bytes(52))
        return a[0]

    def clip_visible(self, t, a):
        """Notes whether a clip is shown."""
        self.do(f"{self.names[t]} visible {int(a[0] & 255 != 0)}")

    def clip_color(self, t, a):
        """Notes how opaque a clip is."""
        self.do(f"{self.names[t]} color {self.u32(a[0] + 0x1C):08x}")

    def clip_find(self, t, a):
        """The clip at a path inside of this one. It always exists."""
        return self.clip_of(f"{self.names[t]}/{self.text(a[0])}")

    def clip_matrix(self, t, a):
        """Notes where a clip is put."""
        self.do(f"{self.names[t]} at " + " ".join(f"{v:08x}" for v in self.u32(a[0], 3)))

    def clip_goto(self, t, a):
        """Notes the label a clip goes to, and whether it plays on."""
        self.do(f"{self.names[t]} goto {self.text(a[0])} {int(a[1] & 255 != 0)}")
        return 1

    def f_Seconds(self, t, a):
        """The length of this frame, mostly 1/60 s. In one of six cases always 1.7 s."""
        lengths = (1 / 60, 1 / 60, .016, .017, 1 / 30, 0, .1, .125)
        v = 1.7 if self.ask("slow") % 6 == 0 else lengths[self.ask(f"seconds {self.tick}") % 8]
        self.put(self.FLOAT, bits(v))           # the code at that place loads it and returns

    def held(self):
        """The direction that is held in this frame, the same for up to 25 frames: 0 to 3 on one booster, 5 to 8 on
        both, 9 for none."""
        length = 1 + self.ask("length") % 25
        kind = self.ask(f"held {self.tick // length}") % 14
        return (kind - 10) % 2 if kind > 9 else 9 if kind == 4 else kind

    def f_IsAnyDown(self, t, a):
        """Whether a direction is held: buttons 10 to 14 for either booster, 15 to 19 for both."""
        h = self.held()
        return int(h != 9 and (h % 5 == a[0] - 10 if a[0] < 15 else h == a[0] - 10))       # 10 to 14 either booster, 15 to 19 both

    def f_IsAnyPressed(self, t, a):
        """Whether a button was pressed in this frame. Some cases have an eager player, others a slow one."""
        return int(self.ask(f"press {self.tick}") % (3 + self.ask("eager") % 60) == 0)

    def f_IsMenuPressed(self, t, a):
        """Exactly one of the buttons 10 to 14 is pressed in each frame."""
        return int(self.ask(f"menu {self.tick}") % 5 == a[0] - 10)

    def f_Region(self, t, a):
        """The version of the game, 0 to 3."""
        return self.ask("Region") % 4

    def f_CompareText(self, t, a):
        """-1, 0 or 1, by the letters."""
        x, y = self.text(a[0]), self.text(a[1])
        return (x > y) - (x < y)

    def f_SpeaksAbroad(self, t, a):
        """Whether a navigator speaks, for half of them."""
        return self.ask(f"SpeaksAbroad {signed(a[0])}") % 2

    def f_SignedIn(self, t, a):
        """A card in three of four cases, else a guest."""
        return int(self.ask("SignedIn") % 4 != 0)

    def f_LevelLimit(self, t, a):
        """The highest level that can be chosen, 10 to 15."""
        return (15, 15, 15, 10, 10, 11, 13, 12, 14)[self.ask("LevelLimit") % 9]

    def f_ExtraState(self, t, a):
        """Whether the Extra chart of a song can be played, an answer from 0 to 2."""
        return self.ask(f"ExtraState {a[0]}") % 3

    def count(self, name, a):
        """A number for a song and a difficulty."""
        return self.ask(f"{name} {signed(a[0])} {signed(a[1])}")

    def f_Badge(self, t, a):
        """The rank picture of a chart, 0 for none, up to 8."""
        return self.count("Badge", a) % 9

    def f_PerfectCount(self, t, a):
        """0 to 2."""
        return self.count("PerfectCount", a) % 3

    def f_FullChainCount(self, t, a):
        """0 to 2."""
        return self.count("FullChainCount", a) % 3

    def f_NoMissCount(self, t, a):
        """0 to 2."""
        return self.count("NoMissCount", a) % 3

    def f_ClearCount(self, t, a):
        """0 to 2."""
        return self.count("ClearCount", a) % 3

    def f_PlayCount(self, t, a):
        """0 to 2."""
        return self.count("PlayCount", a) % 3

    def f_BestScore(self, t, a):
        """Any score up to a million. For one of three charts a round one, so that scores can be equal."""
        v = self.count("BestScore", a)
        return (0, 0, 1000000, 990000, 950000, 300000, 300000)[v // 3 % 7] if v % 3 == 0 else v // 3 % 1000001

    def f_FormatNumber(self, t, a):
        """Writes the arguments instead of the number as the game would show it."""
        self.mu.mem_write(a[0], f"{signed(a[1])}/{a[2] & 255}/{signed(a[3])}".encode() + b"\0")

    def f_StageCount(self, t, a):
        """A game of 3 to 5 songs."""
        return 3 + self.ask("StageCount") % 3

    def f_StagesLeft(self, t, a):
        """0 to 3 songs left."""
        return self.ask("StagesLeft") % 4

    def f_Song(self, t, a):
        """The song with an ID, the first one of the catalog when there is none."""
        return self.by_id.get(signed(a[0]), self.catalog_at)

    def f_ShowControls(self, t, a):
        """Notes the call with its arguments."""
        self.do("ShowControls " + " ".join(str(signed(v)) for v in a[:4]) + f" {a[4] & 255}")

    def f_HideControls(self, t, a):
        """Notes the call."""
        self.do("HideControls")

    def f_Say(self, t, a):
        """Notes what the navigator says."""
        self.do("Say " + " ".join(str(signed(v)) for v in a[:5]) + f" {a[5] & 255} {signed(a[6])} {int(a[7] != 0)}")

    def f_VoiceStop(self, t, a):
        """Notes the call."""
        self.do("Voice stop")

    def f_BgmStop(self, t, a):
        """Notes the call."""
        self.do("Bgm stop")

    def f_Open3D(self, t, a):
        """Notes the call."""
        self.do(f"3D open {signed(a[0])}")

    def f_Close3D(self, t, a):
        """Notes the call."""
        self.do("3D close")

    def f_TalkerOpen(self, t, a):
        """Notes the call."""
        self.do(f"Talker open {a[0] & 255}")

    def f_TalkerClose(self, t, a):
        """Notes the call."""
        self.do("Talker close")

    def f_Sound(self, t, a):
        """Notes the sound. Returns 1."""
        self.do(f"Sound {signed(a[0])} {self.text(a[1])} {int(a[2] & 255 != 0)} {signed(a[3])} {int(a[5] != 0)}")
        return 1

    # ---- a case
    def run(self, number):
        """All steps of a case, as (name, what was noted). A function that hangs is the last step."""
        try:
            return self.case(number)
        except Hangs as e:
            self.step(f"hang {e}")
            return self.steps

    def begin(self, number):
        """Forgets the last case and clears all fake objects."""
        self.number, self.seed = number, 2166136261 ^ number * 2654435761 & 0xFFFFFFFF
        self.out, self.heap, self.clips, self.names, self.tick, self.error = [], HEAP, {}, {}, 0, None
        self.steps = []
        for at in self.object.values():
            self.mu.mem_write(at, bytes(0x2000))

    def step(self, name):
        """Ends a step: everything noted since the last one belongs to it."""
        self.steps.append((name, "".join(x + "\n" for x in self.out)))
        self.out = []

    def catalog(self, count, lots):
        """Made-up songs, or without a count the game's own."""
        real = [] if count else game_songs()
        self.songs, at = [], self.make(180 * (count + 26 + len(real)))
        self.catalog_at, self.by_id, number = at, {}, 0
        for i in range(len(real) or count + (26 if lots else 0)):
            words = [0] * 45
            if real:
                r = real[i]
                words[0], words[6], words[25], words[44], words[8:12] = r["id"], r["genre"], r["kind"], r["first"], r["level"]
                words[5], words[12] = self.string(r["key"]), self.string(r["tempo"])
            elif i < count:
                number += 1 + (self.ask(f"gap {i}") % 7 if count < 400 else 0)
                k = self.ask(f"key {i}")
                words[0] = number + 100 if number >= 900 else number
                key = bytes([FIRST[k % len(FIRST)], FIRST[k // 64 % len(FIRST)]]) + str(k // 5000 % 3).encode()
                words[5], words[12] = self.string(key), self.string(str(60 + self.ask(f"tempo {i}") % 200).encode())
                words[6] = self.ask(f"genre {i}") % 8
                words[8] = self.ask(f"level {i}") % 7
                for j in range(1, 4):
                    words[8 + j] = words[7 + j] + self.ask(f"level {i} {j}") % 5
                words[25] = self.ask(f"kind {i}") % 3
                words[44] = int(self.ask(f"first {i}") % 6 == 0)
            else:
                words[0], words[5], words[12], words[25] = 900 + i - count, self.string(b"R%d" % (i - count)), self.string(b"0"), 3
            self.put(at + 180 * i, *words)
            self.by_id[words[0]] = at + 180 * i
            self.songs.append(words)
        self.put(self.object["Avatars"] + 8, len(self.songs), at, 2000)


class Select(Original):
    """Visits to song select, up to three in one case."""

    OWN = "selectmusic.cpp"
    PICTURES, BOOKMARKS, ROWS, LISTS, VISIBLE = 0x80F588, 0x80F5A0, 0x80F5B8, 0x80F5D0, 0x80F690
    LOAD, BUILD_ROWS, BUILD_LIST, SHOW, HIDE, GREET, BROWSE = 0x5AF3F0, 0x5B2330, 0x5B14A0, 0x5A9560, 0x5A9520, 0x5AD1E0, 0x5AEF00

    def functions(self):
        """As in Original, with what only song select calls."""
        return super().functions() | {
            0x416B30: "Event", 0x4345E0: "MovieRef", 0x4330A0: "NoMovieRef", 0x42A280: "Unused", 0x447660: "LastPlace", 0x447680: "LastSorting",
            0x452FA0: "ScreenWidth", 0x4D2F00: "NoClipColor", 0x4D5E30: "ClipColor", 0x5568B0: "RandomNumber", 0x4141F0: "pow", 0x55F020: "DecidedCharts",
            0x55F050: "DecidedSong", 0x55F650: "Decide", 0x5F5260: "HideNowLoading", 0x5F52A0: "ShowNowLoading", 0x60FD80: "Request",
            0x621AE0: "KeysFor", 0x656F40: "IsMusicEarly", 0x657450: "IsMusicNew", 0x659780: "IsAnyDown"} | self.lists()

    def __init__(self):
        """Also lets pow() return what f_pow() calculates."""
        super().__init__()
        self.mu.mem_write(0x4141F0, b"\xd9\x05" + struct.pack("<I", self.FLOAT) + b"\xc3")

    def f_pow(self, t, a):
        """The game's library calculates this at 24 bits and is off by the last digit in 4 of 100 cases. It only
        places the lines of the list while a tab slides in, a millionth of a pixel apart, so both sides use the exact one."""
        base, power = struct.unpack("<2f", struct.pack("<2I", *a[:2]))
        self.put(self.FLOAT, bits(base ** power))

    def lists(self):
        """The two functions whose addresses functions.csv knows by name."""
        rows = {r["name"]: int(r["address"], 16) for r in csv.DictReader((ROOT / "decomp/functions.csv").open(encoding="utf-8"))}
        return {rows["CNesysCommTask::Songs"]: "Songs", rows["CNesysCommTask::Ranking4"]: "Ranking4"}

    def f_Songs(self, t, a):
        """The songs that the player may choose."""
        return self.choices

    def f_Ranking4(self, t, a):
        """The songs of the ranking, none in one of three cases."""
        return self.rankings if self.ask("Ranking4") % 3 else 0

    def f_Unused(self, t, a):
        """Must not be called."""
        raise RuntimeError("not expected")

    def f_MovieRef(self, t, a):
        """The constructor of a pointer to a movie."""
        self.put(t, a[0])
        return t

    def f_NoMovieRef(self, t, a):
        """A destructor or a constructor with nothing to do."""
        pass
    f_NoClipColor = f_NoMovieRef

    def f_ClipColor(self, t, a):
        """The constructor of a color, all zero."""
        self.mu.mem_write(t, bytes(40))
        return t

    def f_LastPlace(self, t, a):
        """Where the player was in the last visit: folder, song and difficulty. No song in one of four cases.
        A guest is never in folder 6."""
        folder, song = self.ask("place folder") % 8, self.ask("place song")
        if folder == 6 and not self.f_SignedIn(0, 0):
            folder = 0
        at = self.object["Session"] + 0x1000
        self.mu.mem_write(at, struct.pack("<3H", folder, self.songs[song // 4 % len(self.songs)][0] if song % 4 else 0xFFFF,
                                          self.ask("place difficulty") % 4))
        return at

    def f_LastSorting(self, t, a):
        """How the list was sorted, 0 or 1."""
        return self.ask("LastSorting") % 2

    def f_ScreenWidth(self, t, a):
        """720 pixels."""
        return 720

    def f_RandomNumber(self, t, a):
        """The next number of a row that is the same on both sides."""
        self.drawn += 1
        return self.ask(f"random {self.drawn - 1}")

    def f_DecidedCharts(self, t, a):
        """Which charts the linked cabinets decided on, one bit for each difficulty."""
        return self.ask("charts") % 16

    def f_DecidedSong(self, t, a):
        """The song that the linked cabinets decided on, -1 until some frames have passed."""
        return self.ask("decided song") % 900 if self.tick > 20 + self.ask("decided") % 100 else -1

    def f_Decide(self, t, a):
        """Notes the decision that is sent to the other cabinets."""
        self.do("Decide " + " ".join(str(signed(v)) for v in a[:3]))

    def f_HideNowLoading(self, t, a):
        """Notes the call."""
        self.do("HideNowLoading")

    def f_ShowNowLoading(self, t, a):
        """Notes the call."""
        self.do("ShowNowLoading")

    def f_Request(self, t, a):
        """Notes the music that is asked for."""
        self.do(f"Bgm {signed(a[0])} {a[1] & 255} {a[2] & 255} {a[3] & 255}")

    def f_KeysFor(self, t, a):
        """Keys for a song, -2 to 2."""
        return self.ask(f"KeysFor {a[0]}") % 5 - 2

    def f_IsMusicEarly(self, t, a):
        """Whether a song can be played before it is open, one of four."""
        return int(self.ask(f"IsMusicEarly {a[0]}") % 4 == 0)

    def f_IsMusicNew(self, t, a):
        """Whether a song is new, one of four."""
        return int(self.ask(f"IsMusicNew {a[0]} {signed(a[1])}") % 4 == 0)

    def state(self):
        """Notes the variables of the screen, the choices in the game's data and the rows that can be seen."""
        g = self.object["Options"]
        d, b = self.i32, self.u8
        self.do("= {} {} {} {} {} {:08x} {:08x}, {} {} {} {} {} {} {:08x}, {} {} {} {} {} {}".format(
            d(0x7F2170), d(0x7F211C), d(0x7F2118), d(0x7F216C), d(0x7F2180), self.u32(0x7F217C), self.u32(0x7F2114), b(0x7F2112), d(0x7F2178),
            b(0x7F12E7), b(0x7F12E6), b(0x7F2111), b(0x7F2184), self.u32(0x7F2174), d(g + 0xCC8), d(g + 0xCCC), d(g + 0xCD0), d(g + 0xCD4),
            d(g + 0xCE8), d(g + 0xD28)))
        line = "visible"
        rows = [struct.unpack_from("<I", x, 4)[0] for x in self.items(self.VISIBLE, 8)]
        known = {}
        for at in rows:
            if at not in known:
                _, song, difficulty, first = self.u32(at, 4)
                known[at] = f" {signed(song)}{'f' if first & 255 else ''}:{signed(difficulty)}"
            line += known[at]
        self.out.append(line)

    def case(self, number):
        """One player: makes songs, records and settings, then visits the screen with up to 300 frames each time.
        Returns the steps.
        Ends early when a list has no folder, because the original would wait for ever for a row there."""
        self.begin(number)
        ask, script = self.ask, self.object["Script"]
        self.catalog(0 if number % 20 == 19 else (1, 2, 3, 5, 9, 14, 20, 33, 60, 120)[ask("songs") % 10], True)
        choices = b""
        for w in self.songs:
            if w[25] != 3 and (not choices or (ask(f"owned {w[0]}") % 8 == 0 if len(self.songs) > 400 else ask(f"owned {w[0]}") % 5)):
                choices += struct.pack("<I4B", w[0], *(int(ask(f"{n} {w[0]}") % 5 == 0 and ask(m) % 2) for n, m in (
                    ("new", "news"), ("pushed", "pushes"), ("marked", "marks"))), 0)
        self.choices = self.vector(self.make(24), choices)
        ranks = b"".join(struct.pack("<8xI", self.songs[ask(f"ranking {i}") % len(self.songs)][0]).ljust(672, b"\0") for i in range(ask("rankings") % 14))
        self.rankings = self.vector(self.make(24), ranks)
        exp, game = self.object["Exp"], self.object["Options"]
        self.byte(exp + 0x1C, ask("noRecommendFolder") % 5 == 0)
        self.byte(exp + 0x1D, ask("noRecommendIcon") % 5 == 0)
        self.byte(exp + 0x1B, ask("noFolderJacket") % 5 == 0)
        self.put(self.object["Rule"] + 0x8C, int(ask("alternate") % 8 == 0))
        self.put(self.object["Common2D"] + 0x84, FAKES + 0x62000)
        self.byte(game + 0xCAC, ask("online") % 2)
        kind = ask("controllers")
        self.put(game + 0xCB4, ask("player") % 4, 1 + kind // 8 % 4 if kind % 8 == 0 else 0)
        self.put(game + 0xCC4, ask("navigator") % 5, -1, -1, -1, -1)
        self.put(game + 0xCE8, -1, *(self.songs[ask(f"wish {i}") % len(self.songs)][0] for i in range(4)))
        self.put(game + 0xD28, 0)
        event = self.object["Event"]
        count = 1 + ask("event songs") % 6
        self.put(event + 0x2AC, count, *(self.songs[ask(f"event song {i}") % len(self.songs)][0] for i in range(count)))
        for at in (self.PICTURES, self.BOOKMARKS, self.ROWS, self.VISIBLE, *(self.LISTS + 24 * i for i in range(8))):
            self.vector(at)
        self.put(0x7F1BAC, -1, -1, -1)
        self.drawn = 0
        self.put(0x7F2114, 0)
        for visit in range(1 if len(self.songs) > 400 else 3):
            self.put(0x7F2188, 0)
            for at in (0x7F2184, 0x7F2113, 0x7F2112, 0x7F2164):
                self.byte(at, 0)
            self.put(0x7F2180, 0)
            self.put(0x7F217C, 0)
            self.put(0x7F2178, 0)
            self.put(0x7F2174, bits(-1.0))
            self.put(0x7F2168, 0)
            self.call(self.LOAD, script)
            self.call(self.LOAD, script)
            alone = int(self.call(0x5ACE00, 0) == 0)
            self.call(self.BUILD_ROWS, self.ROWS, self.object["Session"], alone)
            ids = {}
            for r in self.items(self.ROWS, 20):
                song, place, a, b, c, d, n, p, m, f, average = struct.unpack("<II8BI", r)
                nan = average & 0x7F800000 == 0x7F800000 and average & 0x7FFFFF
                self.do(f"{self.u32(song)} {place} {a}{b}{c}{d} {n}{p}{m}{f} {NAN if nan else average:08x}")
            self.step("rows")
            stuck = False
            for i in range(8):
                at = self.LISTS + 24 * i
                has = self.u8(0x7F2120 + i)
                self.vector(at)
                if has:
                    self.call(self.BUILD_LIST, self.ROWS, at, alone, i, self.u8(exp + 0x1C))
                line = ""
                for r in self.items(at, 16):
                    _, song, difficulty, first = struct.unpack("<IiiI", r)
                    line += f"{song}:{difficulty}{'f' if first & 255 else ''} "
                self.out.append(line)
                self.step(f"list {i}")
                stuck |= bool(has) and "5000" not in line and "5001" not in line
            if stuck:
                break
            self.put(0x7F2188, 7)
            self.call(self.LOAD, script)
            self.state()
            self.step("load")
            self.call(self.SHOW, script)
            self.call(self.GREET, script)
            self.state()
            self.step("greet")
            for _ in range(300):
                self.tick += 1
                over = self.call(self.BROWSE, script)
                self.state()
                self.step("browse")
                if not over:
                    continue
                self.call(self.HIDE, script)
                if self.call(0x5A9310, script):
                    self.call(0x5AC9E0, script)
                    self.call(self.SHOW, script)
                    self.call(self.HIDE, script)
                    if not self.call(0x5ABE30, script):
                        self.call(0x5ABB40, script)
                    self.call(0x5AAB50, script)
                    self.state()
                    self.step("decide")
                    break
                self.call(0x5ABDC0, script)
                self.do(f"folder {self.call(0x5A92F0, script)} {self.call(0x5A92D0, script)}")
                self.call(0x5AE620, script)
                self.call(self.SHOW, script)
                self.state()
                self.step("folder")
            self.vector(self.ROWS)
        return self.steps


class Difficulty(Original):
    """One visit to difficulty select in each case."""

    OWN = "difficulty.cpp"
    LABELS = (("tg_mode_fi", "tg_item_fi", "tg_skin_fi", "tg_adlib_fi"), ("tg_mode_decision", "tg_item_dec", "tg_skin_dec", "tg_adlib_dec"))
    MORE = ("tg_buyw_open", "tg_decision", "tg_buyw_close")
    GOODS, SKINS, SOUNDS = 0x80CB60, 0x80CB78, 0x80CB90

    def functions(self):
        """As in Original, with what only difficulty select calls."""
        rows = {r["name"]: int(r["address"], 16) for r in csv.DictReader((ROOT / "decomp/functions.csv").open(encoding="utf-8"))}
        return super().functions() | {rows[f"CNesysCommTask::List{n}"]: f"List{n}" for n in ("Goods", "Skins", "Sounds")} | {
            0x43B4C0: "Role", 0x452FC0: "ScreenRight", 0x452FD0: "ScreenBottom", 0x453120: "GetDevice", 0x4DBFE0: "FieldText", 0x55F590: "Send",
            0x566AB0: "End2D", 0x566C20: "Begin2D", 0x568580: "DrawItem", 0x5B2690: "EndPicture", 0x5B2720: "BeginPicture", 0x5B2950: "Loaded",
            0x5B2A10: "NewPicture", 0x5B2C30: "DrawPart", 0x5B3210: "LoadPicture", 0x5E5A90: "SoundSet", 0x5E5BB0: "Goods", 0x5E5C10: "Skin",
            0x616A60: "Audition", 0x616B50: "AuditionStart", 0x6221C0: "UseGoods", 0x622210: "GiveGoods", 0x626680: "BestChain",
            0x626BA0: "SongSkin", 0x627260: "SoundId", 0x62F980: "BaseLabel", 0x633A80: "ConvertText", 0x659110: "IsMenuPressed"}

    def __init__(self):
        """Also sets the size of the canvas, and the clip above every clip, which is the movie."""
        super().__init__()
        self.hook(CLIP + 0xB4, lambda t, a: self.clip_of("movie"), 0)
        for k, (address, value) in enumerate(((0x452FC0, 720.0), (0x452FD0, 1280.0))):
            self.mu.mem_write(address, b"\xd9\x05" + struct.pack("<I", self.FLOAT + 8 + 4 * k) + b"\xc3")
            self.put(self.FLOAT + 8 + 4 * k, bits(value))

    def f_ScreenRight(self, t, a):
        """Nothing to do: the code at that place loads the number and returns."""
        pass
    f_ScreenBottom = f_ScreenRight

    def f_GetDevice(self, t, a):
        """There is no graphics device."""
        return 0

    def f_NewPicture(self, t, a):
        """The constructor of a picture."""
        return t

    def f_Role(self, t, a):
        """This cabinet's part in a linked game, 1 in one of four cases, else 0."""
        return int(self.ask("Role") % 4 == 0)

    def f_FieldText(self, t, a):
        """Notes the text of a field."""
        self.do(f"{self.names[t]} text '{self.text(a[0])}'")

    def f_Send(self, t, a):
        """Notes what is sent to the other cabinets. Any number is the answer."""
        return self.do(f"Send {signed(a[0])} {signed(a[1])}")

    def f_End2D(self, t, a):
        """Notes the call."""
        self.do("end 2D")

    def f_Begin2D(self, t, a):
        """Notes the call."""
        self.do("begin 2D")

    def f_EndPicture(self, t, a):
        """Notes the call."""
        self.do("end picture")

    def f_BeginPicture(self, t, a):
        """Notes the call."""
        self.do("begin picture")

    def f_DrawItem(self, t, a):
        """Notes the item and where it is drawn."""
        self.do(f"item {signed(a[0])} {a[1]:08x} {a[2]:08x} {signed(a[3])} {a[4]:08x} {a[5]:08x}")

    def f_DrawPart(self, t, a):
        """Notes the part of the picture and where it is drawn."""
        self.do(f"part {signed(a[1])} " + " ".join(f"{v:08x}" for v in a[2:7]) + f" {a[7] & 255}")

    def f_LoadPicture(self, t, a):
        """Notes which picture is asked for. It can always be asked for."""
        self.do(f"picture {self.u32(a[0])}")
        return 1

    def f_Loaded(self, t, a):
        """Whether the picture is there. One of three questions gets a yes."""
        self.asked += 1
        return int(self.ask(f"loaded {self.asked - 1}") % 3 == 0)

    def f_SoundSet(self, t, a):
        """A made-up tap sound. Half of them have a name of two lines."""
        at, n = self.make(40), signed(a[0])
        second = b"sound second %d" % n if self.ask(f"two lines {n}") % 2 else b""
        self.put(at, n, 0, self.string(b"sound %d" % n), self.string(b"sound first %d" % n), self.string(second), 0, 0, 0, 1,
                 self.string(b"sound note %d" % n))
        return at

    def f_Goods(self, t, a):
        """A made-up item."""
        at, n = self.make(20), signed(a[0])
        self.put(at, n, 0, self.string(b"goods %d" % n), 1, self.string(b"goods note %d" % n))
        return at

    def f_Skin(self, t, a):
        """A made-up skin."""
        at, n = self.make(24), signed(a[0])
        self.put(at, n, 0, self.string(b"skin %d" % n), 0, 1, self.string(b"skin note %d" % n))
        return at

    def f_Audition(self, t, a):
        """Notes a frame of the sample."""
        self.do("audition")

    def f_AuditionStart(self, t, a):
        """Notes which sample is started."""
        self.do(f"audition {signed(a[0])}")

    def f_UseGoods(self, t, a):
        """Notes the item that is used up. It works in half of the cases."""
        return self.do(f"UseGoods {signed(a[0])}") % 2

    def f_GiveGoods(self, t, a):
        """Notes the item that was bought, and how many."""
        self.do(f"GiveGoods {signed(a[0])} {signed(a[1])}")

    def f_BestChain(self, t, a):
        """The longest chain in a chart, below 2000."""
        return self.count("BestChain", a) % 2000

    def f_SongSkin(self, t, a):
        """The skin used last for a song, below 40."""
        return self.ask(f"SongSkin {signed(a[0])}") % 40

    def f_SoundId(self, t, a):
        """The tap sound used last, below 60."""
        return self.ask("SoundId") % 60

    def f_BaseLabel(self, t, a):
        """Notes that a label also goes to the common part of all screens."""
        self.do("label")

    def f_ConvertText(self, t, a):
        """Copies the text as it is."""
        self.mu.mem_write(a[2], self.text(a[0]).encode("latin1") + b"\0")

    def owned(self, at, what, most, step):
        """Fills a list of owned things: an ID for each, how many, and whether it is new.
        At most `most`, with IDs about `step` apart."""
        n = self.ask(f"{what} size")
        n = 1 + n // 3 % (3 if n % 3 == 0 else most)
        self.vector(at, b"".join(struct.pack("<iiI", i if step == 1 else i * step + self.ask(f"{what} {i}") % step, self.ask(f"{what} count {i}") % 3,
                                             int(self.ask(f"{what} new {i}") % 3 == 0)) for i in range(n)))

    def f_ListGoods(self, t, a):
        """Nothing to do: case() has filled the list."""
        pass
    f_ListSkins = f_ListSounds = f_ListGoods

    def state(self):
        """Notes the variables of the screen, the choices in the game's data and the goods that are left."""
        d, b, g = self.i32, self.u8, self.object["Options"]
        self.do("= tab {}, {} {} {} {}, chosen {} {} {}, first {} {} {}, buying {} {} {}{}{}{}, open {}{}{}{}, {:08x} {}{}{}{} {}{}{}{}, {} {} {} {} {}".format(
            d(0x7F1274), *(d(0x7F1264 + 4 * i) for i in range(4)), d(0x7F1250), d(0x7F1214), d(0x7F11DC), d(0x7F124C), d(0x7F1210), d(0x7F11D8),
            b(0x7F119F), d(0x7F1220), *(b(0x7F121C + i) for i in range(4)), *(b(0x7F1258 + i) for i in range(4)), self.u32(0x7F1278),
            *(b(0x7F127C + i) for i in range(8)), d(g + 0xCD0), d(g + 0xCD8), d(g + 0xCDC), d(g + 0xCE0), d(g + 0xD24)))
        self.out.append("goods" + "".join(" {}:{}".format(*struct.unpack_from("<ii", x)) for x in self.items(self.GOODS, 12)))

    def case(self, number):
        """One visit of at most 400 frames, with labels of the movie told now and then. Returns the steps."""
        self.begin(number)
        self.asked = 0
        ask, script, game = self.ask, self.object["Script"], self.object["Options"]
        self.catalog(5, False)
        self.put(self.object["Rule"] + 0x8C, int(ask("alternate") % 8 == 0))
        self.put(self.object["Common2D"] + 0x84, FAKES + 0x62000)
        opened = ask("opened")
        self.put(game + 0xCC4, ask("navigator") % 5, self.songs[ask("stage") % 5][0], 0, ask("difficulty") % 4, 0, -1, -1, -1,
                 opened // 3 % 16 if opened % 3 == 0 else 0)
        self.put(game + 0xD1C, ask("coins earned") % 3 * 200, ask("coins") % 4 * 1500, 0)
        self.put(0x7F11A8, self.object["Script"] + 0x1000)               # the audition
        self.put(0x7F1280, 0)
        self.put(0x7F1278, 0)
        # The lists are made here and not inside of the call: a call within a call is not possible.
        for at, what, most, step in ((self.GOODS, "goods", 22, 1), (self.SKINS, "skins", 30, 2), (self.SOUNDS, "sounds", 40, 3)):
            self.owned(at, what, most, step)
        self.call(0x5BD9B0, script)
        while not self.call(0x5BFCF0, script):
            pass
        self.state()
        self.step("setup")
        self.call(0x5BE620, script)
        self.state()
        self.step("start")
        frame = self.make(64)
        for _ in range(400):
            self.tick += 1
            over = self.call(0x5C1700, script)
            if self.tick % 10 == 0:
                self.call(0x5BC020)
            label = ask(f"label {self.tick}") % 6
            if self.u8(0x7F127F) and label < 5:
                name = self.LABELS[label][self.i32(0x7F1274)] if label < 2 else self.MORE[label - 2]
                self.put(frame + 0x1C, self.string(name.encode()))
                self.call(0x5BF5F0, self.clip_of("label"), frame, this=self.object["Script"] + 0x1100)
            self.state()
            self.step("choose")
            if over:
                break
        self.call(0x5BE520, script)
        self.state()
        self.step("finish")
        return self.steps


SCREENS = {"select": (Select, "trace_select"), "difficulty": (Difficulty, "trace_difficulty")}


def program(name, *arguments):
    """The output of one of our programs. Ends the test when it crashes."""
    done = subprocess.run([str(OUT / f"{name}.exe"), *map(str, arguments)], cwd=OUT, capture_output=True, text=True, encoding="latin1")
    if done.returncode:
        raise SystemExit(f"{name} {arguments} stopped with {done.returncode & 0xFFFFFFFF:08x}")
    return done.stdout


# One number of the original's changed: how long a move takes, and the price of the second item.
SPOIL = {"select": (0x6DF410, struct.pack("<f", 0.13)), "difficulty": (0x6E3FBC, struct.pack("<I", 0))}


def part(job):
    """Compares some cases of one screen. With a fourth entry in `job` the original gets a wrong number first.
    Returns screen, number of cases, steps by name, [(case, step, its name)] that differ, ways taken, all jumps."""
    screen, first, count, *spoil = job
    kind, name = SCREENS[screen]
    mine = [x.split("\n")[1:-1] for x in program(name, first, count).split("case ")[1:]]
    original, different, names = kind(), [], collections.Counter()
    if spoil:
        original.mu.mem_write(*SPOIL[screen])
    for k, theirs in enumerate(mine):
        want = [f"{n} {zlib.crc32(t.encode('latin1')):08x}" for n, t in original.run(first + k)]
        names.update(x.split(" ")[0] for x in want)
        if want != theirs:
            line = next((i for i, (a, b) in enumerate(zip(want, theirs)) if a != b), min(len(want), len(theirs)))
            different.append((first + k, line, (want + ["nothing"])[line].split(" ")[0]))
    return screen, len(mine), names, different, original.seen, original.jumps


def show(number, screen):
    """Prints the first step of a case that differs. Returns 1 when there is one, else 0."""
    kind, name = SCREENS[screen]
    mine = [x.split("\n", 1) for x in program(name, number, 1, 1).split("-- ")[1:]]
    for k, ((a, x), (b, y)) in enumerate(zip(kind().run(number), mine)):
        if (a, x) != (b, y):
            print(f"step {k}, {a} / {b}")
            for p, q in zip(x.split("\n"), y.split("\n")):
                if p != q:
                    print(f"  original: {p}\n  ours:     {q}")
            return 1
    print("the same")
    return 0


def main():
    """Proves that both screens do the same on every visit. Returns how many checks failed."""
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cases", type=int, default=120)
    p.add_argument("--first", type=int, default=0)
    p.add_argument("--jobs", type=int, default=12)
    p.add_argument("--show", nargs=2)
    p.add_argument("--screen", choices=SCREENS)
    a = p.parse_args()
    # An underscore in front, so that an empty text is a word too. No text has a space or a line in it that is compared.
    (OUT / "songs.txt").write_bytes(b"".join(b"%d %d %d %d %d %d %d %d _%s _%s\n" % (
        s["id"], s["genre"], *s["level"], s["kind"], s["first"], s["key"], s["tempo"]) for s in game_songs()))
    for _, name in SCREENS.values():
        run("32", f'cl /nologo /std:c++20 /permissive /fp:strict /EHsc /utf-8 /bigobj /W0 /MT /O2 /Fo:{name}.obj /FI"{ROOT}\\port\\flow\\prefix.h" '
                  f'"{ROOT}\\decomp\\tests\\{name}.cpp" /Fe:{name}.exe /link /FORCE:UNRESOLVED /IGNORE:4006 user32.lib')
    if a.show:
        return show(int(a.show[0]), a.show[1])
    clock, size, bad = time.time(), 5, 0
    screens = [a.screen] if a.screen else list(SCREENS)
    jobs = [(s, k, min(size, a.first + n - k)) for s in screens for n in [a.cases * (5 if s == "difficulty" else 1)]
            for k in range(a.first, a.first + n, size)]
    with ProcessPoolExecutor(a.jobs) as pool:
        parts = list(pool.map(part, jobs))
        controls = list(pool.map(part, [(s, k, 4, True) for s in screens for k in range(0, 40, 4)]))
    for screen in screens:
        own = [x for x in parts if x[0] == screen]
        names = sum((x[2] for x in own), collections.Counter())
        different = [d for x in own for d in x[3]]
        seen, jumps = set().union(*(x[4] for x in own)), own[0][5]
        noticed = sum(len(x[3]) for x in controls if x[0] == screen)
        original = SCREENS[screen][0]
        starts = sorted(int(x, 16) for x in re.findall(r"// FUNCTION: GC471 0x(\w{8})", (ROOT / "decomp/src" / original.OWN).read_text(encoding="utf-8")))
        gaps = collections.defaultdict(list)
        for end, (at, target) in sorted(jumps.items()):
            gaps[max(x for x in starts if x <= at)] += [f"{at:08x} {'taken' if to == target else 'not taken'}" for to in (target, end) if (end, to) not in seen]
        whole = collections.Counter(max(x for x in starts if x <= at) for at, _ in jumps.values())
        never = [f for f in gaps if len(gaps[f]) == 2 * whole[f]]
        print(f"{screen}: {sum(x[1] for x in own)} visits, {dict(names)}, {len(different)} different; a wrong number noticed in {noticed} of 40")
        for number, line, step in different[:8]:
            print(f"  case {number}, step {line} ({step}): --show {number} {screen}")
        print(f"  not run, {len(never)} functions (loading, pictures, linked cabinets, the task around it): " + " ".join(f"{f:08x}" for f in never))
        print(f"  in the {len(whole) - len(never)} others, not taken: " + ", ".join(g for f in gaps if f not in never for g in gaps[f]))
        bad += not noticed
        bad += bool(different)
    print(f"{time.time() - clock:.0f}s")
    return bad


if __name__ == "__main__":
    raise SystemExit(main())
