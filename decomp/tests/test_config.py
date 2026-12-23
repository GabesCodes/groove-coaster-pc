"""The *.cfg reader: the original in the emulator against decomp/src/config.cpp.

    python decomp/tests/test_config.py               # every file of the game and 4,000 made-up ones, half a minute
    python decomp/tests/test_config.py --cases 20000

The original was linked with link-time code generation here, and its reader is
not matched byte for byte yet. Its own parser, number conversion and search
run on the same bytes, and everything it keeps must be the same: names, kinds,
texts, both numbers, tables, and what a search finds. When a file is closed,
the same blocks must be freed in the same order, each of them once. For every
function that counts as `equivalent` because of this test, it lists each branch
direction that was not taken.
"""
import argparse
import collections
import csv
import json
import pathlib
import random
import re
import struct
import subprocess
import sys
import time
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, run  # noqa: E402
from image import BASE, ROOT, Image  # noqa: E402

STACK, END, HEAP, HEAP_SIZE = 0x10080000, 0x100F0000, 0x20000000, 0x400000
with (ROOT / "decomp/functions.csv").open(encoding="utf-8") as table:       # all that rely on this test
    PARSER = [(int(r["address"], 16), int(r["size"])) for r in csv.DictReader(table) if "test_config.py" in r["proof"]]

# Why a direction is never taken. One that is not here makes the test fail.
MEMORY, CPT = "operator new never returns nothing", "only for encrypted *.cpt files, which the game does not have and which are left out on purpose"
SPACE = "after a quote no space is waiting any more, so inside of quotes this cannot happen"
IMPOSSIBLE = {gap: why for why, gaps in {
    MEMORY: "0044f6cc taken, 004500f5 taken, 00450cf9 taken",
    CPT: "0044fdc3 not taken, 00450160 taken, 004501c5 not taken, 004501d4 taken, 004501d4 not taken, "
        "004501e5 taken, 004501e5 not taken, 0045022a taken, 0045022a not taken",
    "the file was there a moment ago": "00450178 not taken",
    "there are only six states": "00450634 taken",
    "the same letter was compared just before": "00450662 taken",
    "a quote is no letter, digit, _ or .": "00450698 taken, 0045069e taken, 004506a2 not taken",
    SPACE: "00450739 not taken, 00450749 taken, 00450749 not taken, 0045074f taken, 0045074f not taken, "
        "00450753 taken, 00450753 not taken, 0045076b not taken, 00450792 not taken, 004507a2 taken, "
        "004507a2 not taken, 004507a8 taken, 004507a8 not taken, 004507ac taken, 004507ac not taken, "
        "004507da not taken, 004507e8 taken, 004507e8 not taken, 00450800 not taken, 0045080e taken, "
        "0045080e not taken, 00450826 not taken, 00450834 taken, 00450834 not taken, "
        "0045084c not taken, 0045085a taken, 0045085a not taken, 0045086f not taken, 0045087d taken, "
        "0045087d not taken",
    "the loop ends at the end of the text": "00450899 taken",
    "the end is no letter": "004508e7 not taken",
    "the last of three states, the others were compared before": "00450932 taken",
}.items() for gap in gaps.split(", ")}

# What chance finds only now and then. A first byte of a Japanese letter hides the quote behind it from the
# function that takes out spaces, but not from the one that reads the value.
RARE = (b'a="\x83"  b=1"', b'g{a="\x83"}  b=1"}', b'a="\x83"b=  5"', b'a="x\\', b"a=5 _b=1 .c=2", b"a=5&b c=x&y d=&&e", b'a="x"&y b=&"z"', b'a="\xfd\xff"', b"a=",
        b"")

raise_later = []


class Original:
    """The original's reader in the emulator. The C library around it is answered here."""

    def __init__(self, fault=None):
        """`fault` is an address and the bytes to write there, for the control."""
        from unicorn import UC_ARCH_X86, UC_HOOK_BLOCK, UC_HOOK_CODE, UC_MODE_32, Uc
        image = Image()
        mu = self.mu = Uc(UC_ARCH_X86, UC_MODE_32)
        mu.mem_map(BASE, (len(image.mem) + 0xFFF) & ~0xFFF)
        mu.mem_write(BASE, image.mem)
        mu.mem_map(0, 0x1000)
        mu.mem_map(0x10000000, 0x100000)
        mu.mem_map(HEAP, HEAP_SIZE)
        mu.mem_write(0x5118C8, b"\xb8\x00\x00\x0d\x10\xc3")         # __getptd_noexit: this thread's data
        mu.mem_write(0x100D0068, bytes(mu.mem_read(0x77A078, 4)) + bytes(mu.mem_read(0x77A258, 4)))   # with the program's locale
        self.natives = {0x505905: self.fopen, 0x505AF2: lambda a: 0, 0x50647D: lambda a: 0, 0x50669F: lambda a: len(self.raw),
                        0x506E96: self.fread, 0x63BD20: self.new, 0x63BD00: self.delete, 0x505785: self.sprintf, 0x50BEE5: self.split}
        for address in self.natives:
            mu.mem_write(address, b"\xc3")
            mu.hook_add(UC_HOOK_CODE, self.native, begin=address, end=address)
        if fault:
            mu.mem_write(*fault)
        mu.hook_add(UC_HOOK_CODE, self.table_end, begin=0x450B51, end=0x450B51)
        self.seen = set()
        self.last = 0
        for start, size in PARSER:
            mu.hook_add(UC_HOOK_BLOCK, self.block, begin=start, end=start + size)

    def block(self, mu, at, size, _):
        """Called for each piece of code without a jump. Notes from where to where the program went."""
        self.seen.add((self.last, at))
        self.last = at + size

    def table_end(self, mu, address, size, _):
        """The end of 00450B20 steps over the ")". Without one, it goes on behind the end of the file."""
        from unicorn.x86_const import UC_X86_REG_EDI, UC_X86_REG_ESI
        if mu.mem_read(mu.reg_read(UC_X86_REG_EDI) + mu.reg_read(UC_X86_REG_ESI), 1) == b"\0":
            raise_later.append(True)

    def words(self, at, n=1):
        """`n` unsigned numbers of 32 bits from `at`, as a tuple."""
        return struct.unpack(f"<{n}I", self.mu.mem_read(at, 4 * n))

    def string(self, at):
        """The bytes of a text up to its zero."""
        out = b""
        while b"\0" not in out:
            out += bytes(self.mu.mem_read(at + len(out), 64))
        return out.partition(b"\0")[0]

    def native(self, mu, address, size, _):
        """Called at the start of a replaced function. Answers it with the method in `natives`."""
        from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_ESP
        args = self.words(mu.reg_read(UC_X86_REG_ESP) + 4, 8)
        mu.reg_write(UC_X86_REG_EAX, self.natives[address](args) & 0xFFFFFFFF)

    def fopen(self, a):
        """Every file can be opened."""
        return 0x1234

    def fread(self, a):
        """Gives the whole file at once, as Windows does in text mode: up to the first 1A, with single line ends."""
        data = self.raw.partition(b"\x1a")[0].replace(b"\r\n", b"\n")   # text mode
        self.mu.mem_write(a[0], data)
        return len(data)

    def delete(self, a):
        """Notes the size of the block that is freed, or -1 when it was freed before."""
        if a[0]:
            self.order.append(-1 if a[0] in self.freed else self.made[a[0]])
            self.freed.add(a[0])
        return 0

    def new(self, a):
        """Gives a new block. Nothing is used twice."""
        at = self.top
        self.made[at] = a[0]
        self.top += (a[0] + 31) & ~15
        if self.top >= HEAP + HEAP_SIZE:
            raise MemoryError
        return at

    def sprintf(self, a):
        """Knows %s, %d with a width, and %%."""
        form, k = self.string(a[1]).decode("latin1"), [2]
        extra = self.words(self.stack_args(), 12)

        def put(m):
            """The text for one place in the format."""
            if m[0] == "%%":
                return "%"
            v = extra[k[0]]
            k[0] += 1
            return self.string(v).decode("latin1") if m[2] == "s" else ("%" + m[1] + "d") % (v - (1 << 32) if v >> 31 else v)
        text = re.sub(r"%(0?\d*)([sd])|%%", put, form).encode("latin1")
        self.mu.mem_write(a[0], text + b"\0")
        return len(text)

    def stack_args(self):
        """Where the arguments of the call are that is being answered."""
        from unicorn.x86_const import UC_X86_REG_ESP
        return self.mu.reg_read(UC_X86_REG_ESP) + 4

    def split(self, a):
        """_splitpath: drive, folder, name and extension. The parts that nobody wants are left out."""
        path = self.string(a[0]).decode("latin1")
        m = re.fullmatch(r"(.:)?(.*[/\\])?(.*?)(\.[^.]*)?", path, re.S)
        for at, part in zip(a[1:5], m.groups()):
            if at:
                self.mu.mem_write(at, (part or "").encode("latin1") + b"\0")
        return 0

    def call(self, address, args=(), **registers):
        """Runs a function and returns eax. `registers` are set by name, because this code takes arguments in them."""
        from unicorn import x86_const as x
        mu, top = self.mu, STACK - 4 * len(args) - 4
        mu.mem_write(top, struct.pack(f"<{len(args) + 1}I", END, *args))
        mu.reg_write(x.UC_X86_REG_ESP, top)
        mu.reg_write(x.UC_X86_REG_FPCW, 0x7F)
        for name, value in registers.items():
            mu.reg_write(getattr(x, "UC_X86_REG_" + name.upper()), value)
        mu.emu_start(address, END, count=20_000_000)
        if mu.reg_read(x.UC_X86_REG_EIP) != END:
            raise RuntimeError(f"{address:08x} did not end")
        return mu.reg_read(x.UC_X86_REG_EAX)

    def table(self, at):
        """The entries of a table, read with the original's own functions."""
        count, _, grown, items, texts, numbers, integers = self.words(at + 8, 7)
        out = []
        if count and grown & 0xFF:
            self.call(0x450D90, ecx=at)
        assert self.call(0x450B10, eax=at) == count
        if count:
            assert self.call(0x450B90, ecx=at) == texts
        for i in range(count):
            item = self.call(0x450B80, eax=at, edx=i)
            out.append((self.value(item), self.string(self.call(0x450B60, eax=at, edx=i)), self.call(0x450B70, eax=at, edx=i),
                        self.string(self.words(texts + 4 * i)[0]), self.words(integers + 4 * i)[0],
                        self.words(numbers + 4 * i)[0]))
        return out

    def value(self, at):
        """A value with everything it keeps: name, kind, text, both numbers and its table."""
        name, kind, text, number, integer = self.words(at + 4, 5)
        text, integer = self.call(0x44FC00, (0,), eax=at), self.call(0x44FC40, (0,), eax=at)
        return self.string(name), kind, self.string(text), number, integer, self.table(self.call(0x44FBF0, eax=at))

    def read(self, path, raw, probes):
        """Reads one file and closes it. `probes` are the names and kinds to search for.
        Returns the file's names and values, what each search found, and the sizes of the freed blocks in order.
        Raises EOFError when the original reads behind the end of the file."""
        self.raw, self.top, self.made, self.freed, self.order = raw, HEAP + 0x1000, {}, set(), []
        self.mu.mem_write(HEAP, path + b"\0")
        raise_later.clear()
        file = self.call(0x44F700, ecx=HEAP)
        if raise_later:
            raise EOFError("a table without its end")
        full, title, folder, values, _, count = self.words(file + 4, 6)
        slots = self.words(values, count) if count else ()
        out = [self.string(full), self.string(title), self.string(folder), [self.value(v) for v in slots]]
        answers = []
        for name, kind in probes:
            self.mu.mem_write(HEAP + 0x400, name + b"\0")
            found = self.call(0x44FEE0, (HEAP + 0x400, kind), edi=file)
            has = [self.call(0x450000, (HEAP + 0x400, flag), esi=file) & 0xFF for flag in (0, 1)]
            group, _, last = name.rpartition(b".")
            self.mu.mem_write(HEAP + 0x500, group + b"\0")
            self.mu.mem_write(HEAP + 0x600, last + b"\0")
            within = self.call(0x44FE80, (HEAP + 0x500,), edx=file, ecx=HEAP + 0x600, esi=kind)
            lists = [self.call(0x44FF60, (HEAP + 0x500 if group or len(last) % 2 == 0 else 0,), edx=file, ecx=HEAP + 0x600), self.call(0x44FFE0, eax=HEAP + 0x400, edi=file)]
            place = lambda v: slots.index(v) if v else -1                # noqa: E731
            answers.append((place(within), *(place(v and v - 0x18) for v in lists), place(found), *has))
        self.order = []
        self.call(0x44F790, ecx=file)
        if self.freed != self.made.keys():
            raise AssertionError(f"{len(self.made.keys() - self.freed)} blocks left")
        return out, answers, self.order

    def bare(self):
        """The same odd objects as in dump_config.cpp: what cleaning them up frees."""
        out, at, name = [], HEAP + 0x800, HEAP
        self.raw, self.top, self.made, self.freed = b"", HEAP + 0x1000, {}, set()

        def without(address, *fields):
            """Clears some fields of an object."""
            for f in fields:
                self.mu.mem_write(address + f, b"\0\0\0\0")
        self.mu.mem_write(name, b"t\0")

        def container():
            """Makes an empty value."""
            self.call(0x44FC60, (0,), esi=at)
        for make, spoil, end in (
                (container, lambda: None, 0x44FDF0),
                (lambda: self.call(0x450A10, edi=name, esi=at), lambda: self.call(0x450D90, ecx=at), 0x450A70),
                (lambda: self.call(0x44F7A0, (at,), eax=name), lambda: without(at, 4, 12, 0x1C), 0x44F820),
                (lambda: (self.call(0x450A10, edi=name, esi=at), self.call(0x450BA0, esi=at)),
                 lambda: self.mu.mem_write(self.words(at + 0x14)[0], b"\0\0\0\0"), 0x450A70),
                (container, lambda: without(at, 4, 8, 12), 0x44FDF0),
                (container, lambda: without(at, 16), 0x44FDF0),
                (container, lambda: (without(self.words(at + 16)[0], 0), self.mu.mem_write(at + 0x18, b"\1")), 0x44FDF0),
                (lambda: (self.call(0x450A10, edi=name, esi=at), self.call(0x450BA0, esi=at)), lambda: without(at, 8), 0x450A70)):
            self.mu.mem_write(at, b"\xCC" * 0x80)
            self.order = []
            make()
            spoil()
            self.call(end, (0,), ecx=at)                    # 0: the object itself is not freed
            out.append(self.order)
        return out

    def files(self):
        """The list of all files: what it finds under which name."""
        self.raw, self.top, self.made, self.freed, self.order, manager = b"a = 1", HEAP + 0x1000, {}, set(), [], HEAP + 0x800
        self.call(0x44F280, eax=manager)
        self.mu.mem_write(HEAP, b"data/a.cfg\0")
        nobody = self.call(0x44F340, (HEAP,), edi=manager)
        for path in (b"data/a.cfg", b"data/dir/b.cfg", b"C:\\x\\c.cfg"):
            self.mu.mem_write(HEAP, path + b"\0")
            self.call(0x44F640, (HEAP,), edi=manager)
        slots, out = self.words(self.words(manager + 4)[0], 3), [int(nobody != 0)]
        for path in (b"data/a.cfg", b"DATA/A.CFG", b"data/dir/../a.cfg", b"data/dir\\../a.cfg", b"data/x/y/../../dir/b.cfg", b"c:\\X\\C.cfg", b"data/none.cfg", b"data//../a.cfg",
                     b"data/x\\y\\../../a.cfg"):
            self.mu.mem_write(HEAP, path + b"\0")
            found = self.call(0x44F340, (HEAP,), edi=manager)
            out.append(slots.index(found) if found else -1)
        return out + [self.string(self.call(0x44FC00, (1,), eax=0)), self.call(0x44FC40, (1,), eax=0)]


class Dump:
    """What the recovered reader wrote."""

    def __init__(self, data):
        """`data` is the whole output of dump_config.exe."""
        self.d, self.at = data, 0

    def number(self):
        """The next number, unsigned."""
        self.at += 4
        return struct.unpack_from("<I", self.d, self.at - 4)[0]

    def text(self):
        """The next text."""
        n = self.number()
        self.at += n
        return self.d[self.at - n:self.at]

    def value(self):
        """The next value, as Original.value() returns it."""
        return self.text(), self.number(), self.text(), self.number(), self.number(), self.table()

    def table(self):
        """The next table, as Original.table() returns it."""
        return [(self.value(), self.text(), self.number(), self.text(), self.number(), self.number()) for _ in range(self.number())]

    def case(self, probes):
        """The next file, as Original.read() returns it. `probes` is how many searches there were."""
        out = [self.text(), self.text(), self.text(), [self.value() for _ in range(self.number())]]
        signed = lambda v: v - (1 << 32) if v >> 31 else v                # noqa: E731
        return out, [tuple(signed(self.number()) for _ in range(6)) for _ in range(probes)], self.freed()

    def freed(self):
        """The sizes of the freed blocks, -1 for one that was freed twice."""
        return [struct.unpack("<i", struct.pack("<I", self.number()))[0] for _ in range(self.number())]


def made_up(rng, real):
    """Odd but short files: pieces of the syntax in any order, or a real file with small damage."""
    if rng.random() < 0.35:
        text = bytearray(rng.choice(real)[:rng.randrange(40, 900)])
        for _ in range(rng.randrange(1, 5)):
            k = rng.randrange(len(text))
            text[k:k + rng.randrange(3)] = rng.choice([b"", b"}", b"{", b"=", b'"', b"/", b"*", b" ", b"\n", b"\\", b"(", b")", b",", b"5", b"\x83"])
        return bytes(text)
    names = [b"a", b"b_1", b"Long.Name", b"a", b"group0", b"x"]
    word = lambda: rng.choice([b"5", b"-12", b"0.45", b"1.", b".5", b"007", b"99999999999", b"0x10", b"12abc", b"text", b"1e2", b"1d2", b"-0x1", b"inf", b"nan", b"-.e", b"1e", b"9e99", b"1.17549435e-38", b"0.1", b"33554433.5", b"&label", b"&./file", b"&../file", b"#", b"&", b"a.b", b"-", b"3.7.1",
                               b"[1-3]", b"f[01-04].png", b"f[3]", b"[2-x]", b"[09-11]", b"[4]x", b"[-3]", b"a]b[", b"[3", b"f[5-2]z", b"p[1-3]&", b"+4", b"16777217", b"4294967295",
                               b"x[]y", b"f[\x83\x41]", b"f[3]-z", b"[1]-2"])   # noqa: E731
    quoted = lambda: b'"' + rng.choice([b"", b"two words", b"a//b", b"\x83\x5c\x83\x41", b"x\\ny\\t\\\\z\\'", b"\\q", b"./here", b"../up", b"#", b"f[1-3].dds",
                                        b"1,2)", b"5.5", b"\x82\xa0}", b"/* no */", b"it\\'s", b"end\\\n here", b'say \\"', b"\n", b"[1-2]", b"n[8-10].x", b"n[].x", b"n[\x83\x41]", b"n[2]-5", b"&no", b"\x83", b"\xe0\x40", b"\xfd\xff"]) + b'"'                                             # noqa: E731
    space = lambda: rng.choice([b"", b"", b" ", b"  ", b"\t", b"\n", b"\r\n", b" // note\n", b"/* c\n */", b"\\\n"])                      # noqa: E731

    def value(depth=0):
        """A list in brackets, a text in quotes or a single word."""
        k = rng.random()
        if k < 0.3 and depth < 3:
            return b"(" + b",".join(space() + value(depth + 1) + space() for _ in range(rng.randrange(0, 5))) + b")"
        return quoted() if k < 0.6 else word()

    def block(depth=0):
        """Some settings and groups, up to four levels deep."""
        out = b""
        for _ in range(rng.randrange(1, 6)):
            out += space()
            if rng.random() < 0.25 and depth < 3:
                out += rng.choice(names) + space() + rng.choice([b"", b"="]) + space() + b"{" + block(depth + 1) + space() + b"}"
            else:
                out += rng.choice(names) + space() + b"=" + space() + value()
            out += rng.choice([b"\n", b" ", b"\r\n", b"\n", b"\n", b";\n"]) if rng.random() < 0.9 else b""
        return out
    text = block()
    end = rng.random()
    if end < 0.05:
        text = text[:rng.randrange(len(text) + 1)]                       # cut off anywhere
    elif end < 0.1:
        text += rng.choice([b"}", b" }", b"/", b"/*", b"//", b"\\", b"a", b"a =", b'a="', b"a=(", b"a={", b"{", b"\x1a rest = 1", b"\\x"])
    return text


def work(job):
    """Reads some files with the original.
    Returns the answers, a text for a file on which it failed, and the ways the code took."""
    cases, fault = job
    o = Original(fault)
    out = []
    for path, raw, probes in cases:
        try:
            out.append(o.read(path, raw, probes))
        except Exception as e:                                           # the original can run off the end on some of these
            out.append(f"{type(e).__name__}: {e}")
    if not fault:                           # each process does the few things that are not files once, for the branches
        o.files()
        o.bare()
    return out, o.seen


def missed(seen):
    """How many ways the conditional jumps have, and {function: [ways that no file took]}."""
    from capstone import CS_ARCH_X86, CS_MODE_32, Cs
    image, total, out = Image(), 0, {}
    for start, size in PARSER:
        out[start] = []
        for i in Cs(CS_ARCH_X86, CS_MODE_32).disasm(image.bytes(start, size), start):
            if i.mnemonic[0] == "j" and i.mnemonic != "jmp":
                end = i.address + i.size
                total += 2
                out[start] += [f"{i.address:08x} {name}" for name, to in (("taken", int(i.op_str, 16)), ("not taken", end)) if (end, to) not in seen]
    return total, out


def first_difference(old, new, at=""):
    """Where two results are different for the first time, as a line of text."""
    if isinstance(old, (list, tuple)) and isinstance(new, (list, tuple)):
        for k, (x, y) in enumerate(zip(old, new)):
            if x != y:
                return first_difference(x, y, f"{at}/{x[0].decode('latin1') if isinstance(x, tuple) and isinstance(x[0], bytes) else k}")
        return f"{at}: {len(old)} entries in the original, {len(new)} here"
    return f"{at}: original {old!r}, new {new!r}"


def main():
    """Proves that both readers do the same with every file.
    Returns 1 when one differs, a branch is missed without a reason, or a control notices nothing, else 0."""
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cases", type=int, default=4000)
    p.add_argument("--seed", type=int, default=471)
    p.add_argument("--jobs", type=int, default=12)
    a = p.parse_args()
    clock = time.time()
    run("32", f'cl /nologo /std:c++20 /O2 /MT /EHsc /utf-8 /permissive /W3 /wd4996 "{ROOT}\\decomp\\tests\\dump_config.cpp" /Fe:dump_config.exe')
    data = pathlib.Path(json.loads((ROOT / "private/paths.json").read_text())["GC471_GAME_DIR"]) / "data"
    files = sorted(data.rglob("*.cfg"))
    rng = random.Random(a.seed)
    asked = sorted({(m[1].encode(), int(m[2] or 3)) for f in (ROOT / "decomp/src").glob("*.cpp")
                    for m in re.finditer(r'(?:Find|Integer)\((?:file, )?"(\w+)"(?:, (\d))?', f.read_text(encoding="utf-8"))})
    cases = [(b"data/" + str(f.relative_to(data)).replace("\\", "/").encode(), f.read_bytes(),
              asked + [(b"group0", 0), (b"trophy_reward_0", 0), (b"MovieList", 5), (b"group1.strings", 5)]) for f in files]
    real = [c[1] for c in cases]
    for raw in RARE:
        cases.append((b"data/x.cfg", raw, [(b"a", 0), (b"b", 0), (b"_b", 0), (b"g.a", 0)]))
    for k in range(a.cases):
        probes = [(rng.choice([b"a", b"b_1", b"x", b"group0", b"group0.a", b"Long.Name", b"b_1.group0.x", b"Name"]), rng.randrange(6)) for _ in range(4)]
        cases.append((rng.choice([b"data/x.cfg", b"data/dir/name.two.cfg", b"plain", b"c:\\d\\e.cfg"]), made_up(rng, real), probes))
    text = lambda b: struct.pack("<I", len(b)) + b                       # noqa: E731
    (OUT / "config.cases").write_bytes(struct.pack("<I", len(cases)) + b"".join(
        text(path) + text(raw) + struct.pack("<I", len(probes)) + b"".join(text(n) + struct.pack("<I", k) for n, k in probes) for path, raw, probes in cases))
    done = subprocess.run([str(OUT / "dump_config.exe"), str(OUT / "config.cases"), str(OUT / "config.out")])
    if done.returncode:
        raise SystemExit(f"dump_config returned {done.returncode:#x}")
    dump = Dump((OUT / "config.out").read_bytes())
    mine = [dump.case(len(c[2])) for c in cases]
    odd = [dump.freed() for _ in range(8)]
    if odd != Original().bare():
        raise SystemExit(f"cleaning up odd objects: {odd}, original {Original().bare()}")
    listed = [struct.unpack("<i", struct.pack("<I", dump.number()))[0] for _ in range(10)] + [dump.text(), dump.number()]
    if listed != Original().files():
        raise SystemExit(f"the list of files: {listed}, original {Original().files()}")
    jobs = [(cases[k::a.jobs * 2], None) for k in range(a.jobs * 2)]
    # Negative control: decimal points no longer make a number a decimal one.
    jobs.append((cases[:len(files)], (0x44F870 + 0xC4 + 3, b"\x2F")))
    with ProcessPoolExecutor(a.jobs) as pool:
        results = list(pool.map(work, jobs))
    control = results.pop()[0]
    original, seen = [None] * len(cases), set()
    for k, (part, edges) in enumerate(results):
        original[k::a.jobs * 2] = part
        seen |= edges
    broken = [i for i, r in enumerate(original) if isinstance(r, str)]
    wrong = [i for i, r in enumerate(original) if not isinstance(r, str) and r != mine[i]]
    values = sum(len(r[0][3]) for r in original[:len(files)] if not isinstance(r, str))
    print(f"{len(files)} files of the game with {values} values and {a.cases} made-up ones: {len(wrong)} differ")
    print(f"the original itself failed on {len(broken)}: {dict(collections.Counter(original[i][:60] for i in broken).most_common(4))}")
    total, left = missed(seen)
    print(f"{len(PARSER)} functions, {total - sum(map(len, left.values()))} of {total} branch directions taken. Not taken:")
    for start, gaps in left.items():
        if gaps:
            print(f"   {start:08x}: {', '.join(gaps)}")
    strange = [g for gaps in left.values() for g in gaps if g not in IMPOSSIBLE]
    if strange:
        print("not explained: " + ", ".join(strange))
    print("why: " + "; ".join(f"{why} ({n})" for why, n in collections.Counter(
        IMPOSSIBLE.get(g, "NOT EXPLAINED") for gaps in left.values() for g in gaps).items()))
    # Negative control: one block of every file is forgotten.
    if subprocess.run([str(OUT / "dump_config.exe"), str(OUT / "config.cases"), str(OUT / "leaky.out"), "3"]).returncode:
        raise SystemExit("dump_config did not end with a forgotten block")
    leaky = Dump((OUT / "leaky.out").read_bytes())
    leaks = sum(leaky.case(len(c[2])) != m for c, m in zip(cases, mine))
    noticed = sum(c != m for c, m in zip(control, mine))
    print(f"control: {noticed} of {len(files)} files noticed the changed code, {leaks} of {len(cases)} a block that is not freed; {time.time() - clock:.0f}s")
    for i in wrong[:8]:
        print("  ", cases[i][0].decode(), len(cases[i][1]), "bytes:", first_difference([*original[i][0], *original[i][1:]], [*mine[i][0], *mine[i][1:]]))
    blocks = sum(len(m[2]) for m in mine)
    print(f"cleaning up: {blocks} blocks freed in the same order" if not wrong else "cleaning up: see above")
    return int(bool(wrong or strange) or any(i < len(files) for i in broken) or not noticed or not leaks)


if __name__ == "__main__":
    raise SystemExit(main())
