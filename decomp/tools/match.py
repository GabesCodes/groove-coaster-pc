"""Compile decomp/src with VC++ 2008 SP1 and compare each function with the original.

    python decomp/tools/match.py              # summary
    python decomp/tools/match.py 5d0e00       # side by side difference
    python decomp/tools/match.py --flags "/Od /Oy-"   # try other flags

A function matches when every byte outside relocated fields is the same, and
every relocated field points to the place the annotations and constants require.
Texts, tables and starting values are compared as well. decomp/tests/test_match.py
puts mistakes into a copy of the source and checks that each one is reported.

The original was built with link-time code generation, so all files are linked
at once and compared after the link. The linker's code generator knows which
calls cannot throw and which arguments the optimized config reader (READER)
takes in registers. Functions that are not decompiled are empty in the link.
"""
import argparse
import bisect
import difflib
import hashlib
import json
import os
import pathlib
import re
import struct
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import pefile  # noqa: E402
from capstone import CS_ARCH_X86, CS_MODE_32, Cs  # noqa: E402

from image import ROOT, Image, in_text  # noqa: E402

KIT = ROOT / "build/vc9/unpacked/Microsoft/Visual C++ for Python/9.0"
# Several people can work at once when each sets GC_MATCH to a name of their own.
OUT = ROOT / "build" / ("match" + "-" * ("GC_MATCH" in os.environ) + os.environ.get("GC_MATCH", ""))
SOURCES = pathlib.Path(os.environ.get("GC_SOURCES", ROOT / "decomp/src"))     # another folder for test_match.py
FLAGS = "/Od /Oi /fp:fast /GS /EHsc /MT /Gy /Z7"
SEPARATE = os.environ.get("GC_SEPARATE", "").split()
READER = "config"                       # optimized, unlike the game
NOTE = re.compile(r"//\s*(FUNCTION|GLOBAL|EXTERN):\s*GC471\s+0x([0-9a-f]+)(?:\s+([?_]\S+))?", re.I)


def compile_all(flags, sources=None):
    """Compiles `sources`, or all of decomp/src, each file alone.
    Returns [(source, object file)] and the compiler's warnings. Ends the program when a file does not compile."""
    folder = OUT / (sources[0].stem if sources else "all")
    folder.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, INCLUDE=f"{KIT}/VC/include;{KIT}/WinSDK/Include", LIB="",
               PATH=f"{KIT}/VC/bin;{os.environ['PATH']}")
    sources = sources or sorted((SOURCES).glob("*.cpp"))
    done = subprocess.run([str(KIT / "VC/bin/cl.exe"), "/nologo", "/c", "/W3", "/MP", *flags.split(),
                           *map(str, sources)], cwd=folder, env=env, capture_output=True, text=True)
    if done.returncode:
        raise SystemExit(done.stdout + done.stderr)
    warnings = [x for x in done.stdout.splitlines() if "warning" in x]
    return [(s, folder / (s.stem + ".obj")) for s in sources], warnings


class Obj:
    """The parts of a COFF object the comparison needs."""

    def __init__(self, path):
        """Reads all sections and symbols. `path` needs only a method read_bytes."""
        d = self.data = path.read_bytes()
        _, count, _, symbols, total, _, _ = struct.unpack_from("<HHIIIHH", d, 0)
        strings = symbols + total * 18

        def name(raw):
            """A symbol's name, which is in the table of texts when it is longer than 8 bytes."""
            if raw[:4] == b"\0\0\0\0":
                at = strings + struct.unpack("<I", raw[4:])[0]
                return d[at:d.index(b"\0", at)].decode()
            return raw.rstrip(b"\0").decode()

        self.sections = []
        for k in range(count):
            h = struct.unpack_from("<8sIIIIIIHHI", d, 20 + 40 * k)
            size, raw, rel, nrel = h[3], h[4], h[5], h[7]
            self.sections.append((d[raw:raw + size] if raw else b"\0" * size,
                                  [struct.unpack_from("<IIH", d, rel + 10 * j) for j in range(nrel)]))
        self.symbols, k = {}, 0
        while k < total:
            raw, value, section, kind, storage, aux = struct.unpack_from("<8sIhHBB", d, symbols + 18 * k)
            self.symbols[k] = (name(raw), value, section, kind, storage)
            k += 1 + aux
        self.functions = {n: (v, s) for n, v, s, kind, st in self.symbols.values()
                          if s > 0 and kind == 0x20}
        self.within, self.known = {}, {}
        for v, s in self.functions.values():
            self.within.setdefault(s, []).append(v)

    def constant(self, section, value):
        """A text or a table without a name, up to where the next one begins."""
        data = self.sections[section - 1][0]
        end = min((v for _, v, s, _, _ in self.symbols.values() if s == section and v > value), default=len(data))
        return whole(data[value:end])

    def code(self, name):
        """(bytes, [(offset, symbol, kind of relocation)]) of a function, with its padding. Read once and kept."""
        if name not in self.known:
            self.known[name] = self.read(name)
        return self.known[name]

    def read(self, name):
        """What `code` returns, read from the file: everything up to the next function of the section."""
        start, section = self.functions[name]
        data, relocs = self.sections[section - 1]
        end = min((v for v in self.within[section] if v > start), default=len(data))
        return data[start:end], [(a - start, self.symbols[i], t) for a, i, t in relocs if start <= a < end]


def whole(data):
    """Without the padding behind it, but with the zeros that end a text, wide or not."""
    kept = len(data.rstrip(b"\0"))
    return data[:kept + 1 if b"\0" not in data[:kept] else kept + 3]


def stubs(path, names):
    """An object file with an empty function for every name."""
    text, table, strings = b"\xc3" + b"\xcc" * 15, b"", b""
    for k, n in enumerate(names):
        table += struct.pack("<IIIhHBB", 0, 4 + len(strings), 16 * k, 1, 0x20, 2, 0)
        strings += n.encode() + b"\0"
    head = struct.pack("<HHIIIHH", 0x14C, 1, 0, 60 + len(text) * len(names), len(names), 0, 0)
    head += struct.pack("<8sIIIIIIHHI", b".text", 0, 0, len(text) * len(names), 60, 0, 0, 0, 0, 0x60500020)
    path.write_bytes(head + text * len(names) + table + struct.pack("<I", 4 + len(strings)) + strings)


EXCEPTIONS = ("__ehhandler$", "___security_cookie")


class World:
    """All of decomp/src linked at once with link-time code generation."""

    def __init__(self):
        """Compiles the files that changed, for themselves and for the link, and links again if there were any.
        Keeps everything in build/match. Reads the linked DLL and its map."""
        folder = OUT / "world"
        folder.mkdir(parents=True, exist_ok=True)
        env = dict(os.environ, INCLUDE=f"{KIT}/VC/include;{KIT}/WinSDK/Include", LIB="",
                   PATH=f"{KIT}/VC/bin;{os.environ['PATH']}")

        def run(tool, *arguments):
            """Runs a tool of the kit. Ends the program with its output when it fails, or hangs four times."""
            # A file, not a pipe: a helper the tools leave running would keep a pipe open.
            # The linker hangs now and then without using the processor, so it gets another try.
            for _ in range(4):
                with (folder / "output.txt").open("w") as output:
                    try:
                        code = subprocess.run([str(KIT / "VC/bin" / tool), "/nologo", *arguments], cwd=folder, env=env,
                                              stdout=output, stderr=output, timeout=20 if tool == "link.exe" else 200).returncode
                        break
                    except subprocess.TimeoutExpired:
                        code = -1
            if code:
                raise SystemExit((folder / "output.txt").read_text(errors="replace") + f"{tool} returned {code}")
        here = SOURCES
        # The reader comes last: a shared helper is taken from the first file that has it, and its copies are optimized.
        self.sources = sorted(here.glob("*.cpp"), key=lambda s: (s.stem == READER, s.stem))
        made = folder / "linked.dll"
        # By content, not by date: an undone change can have an older date than the object file.
        shared = b"".join(h.name.encode() + h.read_bytes() for h in sorted(here.glob("*.h"))) + FLAGS.encode()
        order = hashlib.sha256(" ".join(s.stem for s in self.sources).encode()).hexdigest()
        if not (folder / "order.txt").exists() or (folder / "order.txt").read_text() != order:
            made.unlink(missing_ok=True)
            (folder / "order.txt").write_text(order)

        def stamp(source):
            """A hash of everything an object file depends on: the source, all headers and the flags."""
            return hashlib.sha256(shared + source.read_bytes()).hexdigest()

        def old(source, kind):
            """Whether an object file is missing or made from another state of the source."""
            obj, mark = folder / kind / (source.stem + ".obj"), folder / kind / (source.stem + ".sha")
            return not obj.exists() or not mark.exists() or mark.read_text() != stamp(source)
        for kind, extra in (("plain", []), ("whole", ["/GL"])):
            (folder / kind).mkdir(exist_ok=True)
            for reader in (False, True):
                stale = [str(s) for s in self.sources if (s.stem == READER) == reader and old(s, kind)]
                if stale:
                    flags = FLAGS.replace("/Od /Oi", "/O2") if reader and extra else FLAGS
                    marks = {folder / kind / (pathlib.Path(s).stem + ".sha"): stamp(pathlib.Path(s)) for s in stale}
                    made.unlink(missing_ok=True)
                    run("cl.exe", "/c", "/W3", "/MP", *extra, *flags.split(), f"/Fo{kind}\\", *stale)
                    for mark, value in marks.items():
                        mark.write_text(value)
        objects = [Obj(folder / "plain" / (s.stem + ".obj")) for s in self.sources]
        # Who defines a name that only its own file can see. The linker keeps the order of the files.
        self.private = {}
        for s, o in zip(self.sources, objects):
            for n, _, section, _, kind in o.symbols.values():
                if section > 0 and kind == 3:
                    self.private.setdefault(n, []).append(s)
        if not made.exists():
            defined = {n for o in objects for n, _, s, _, kind in o.symbols.values() if s > 0 and kind == 2}
            missing = {n for o in objects for n, v, s, _, kind in o.symbols.values() if s == 0 and v == 0 and kind == 2}
            stubs(folder / "stubs.obj", sorted((missing | {"_memcpy", "_memset", "__fltused"}) - defined))
            run("link.exe", "/LTCG", "/DLL", "/NOENTRY", "/OPT:NOREF", "/OPT:NOICF", "/NODEFAULTLIB", "/MAP:linked.map",
                "/OUT:made.dll", "/INCREMENTAL:NO", *[f"whole\\{s.stem}.obj" for s in self.sources], "stubs.obj")
            (folder / "made.dll").replace(made)     # never leaves half a file behind
        self.pe = pefile.PE(data=made.read_bytes(), fast_load=True)
        self.pe.parse_data_directories([pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_BASERELOC"]])
        self.memory = bytes(self.pe.get_memory_mapped_image())
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.readonly = next((x.VirtualAddress, x.VirtualAddress + x.Misc_VirtualSize)
                             for x in self.pe.sections if x.Name.startswith(b".rdata"))
        self.fields = sorted(e.rva for b in self.pe.DIRECTORY_ENTRY_BASERELOC for e in b.entries if e.type == 3)
        self.places, self.names, self.starts = {}, {}, set()
        for n, a, code in re.findall(r"^ [0-9a-f]{4}:[0-9a-f]{8} +(\S+) +([0-9a-f]{8})( f)?", (folder / "linked.map").read_text(), re.M):
            a = int(a, 16) - self.base
            self.places.setdefault(n, set()).add(a)
            self.names.setdefault(a, n)
            if code and not n.startswith(("__catch$", "__tryend$")):        # these are parts of a function
                self.starts.add(a)
        self.ends = sorted(self.starts | {self.readonly[0]})
        # Where something begins in the read-only data, to know how long a text or a table is.
        targets = {struct.unpack_from("<I", self.memory, f)[0] - self.base for f in self.fields} | self.names.keys()
        targets |= {a - 4 for a, n in self.names.items() if n.startswith("??_7")}       # a pointer in front of the table
        self.pieces = sorted(x for x in targets | {self.readonly[1]} if self.readonly[0] <= x <= self.readonly[1])


class Linked(Obj):
    """An object file whose functions come from the link of all files."""

    def __init__(self, source, path, world):
        """`path` is the object file that was compiled alone. It tells the names that the link has lost."""
        super().__init__(path)
        self.world, self.variables, self.at, self.plain = world, {}, {}, (None,)
        self.memory, self.base, self.readonly, self.names = world.memory, world.base, world.readonly, world.names
        for n, places in world.places.items():
            if len(places) == 1:
                self.at[n] = next(iter(places))
            elif n in world.private and source in world.private[n] and len(world.private[n]) == len(places):
                self.at[n] = sorted(places)[world.private[n].index(source)]
            elif "$" in n:                      # exception code of functions with the same name
                self.at.setdefault(n, None)
        self.sections.append((self.memory, []))             # texts are looked up here

    def constant(self, section, value):
        """As in Obj. The number of an extra last section stands for the memory of the linked DLL."""
        if section != len(self.sections):
            return super().constant(section, value)
        pieces = self.world.pieces
        return whole(self.memory[value:pieces[bisect.bisect_right(pieces, value)]])

    def part(self, table):
        """Which part of the object a virtual table is for, from the type information in front of it."""
        at = next(iter(self.world.places.get(table, ())), None)
        if at is None:
            return None
        info = struct.unpack_from("<I", self.memory, at - 4)[0] - self.base
        return struct.unpack_from("<I", self.memory, info + 4)[0] if self.readonly[0] <= info < self.readonly[1] else None

    def variable(self, name, k, count, to):
        """The name of a variable at `to`, from the same place in the ordinary object."""
        if self.plain[0] != name:
            self.plain = name, *(super().read(name) if name in self.functions else (b"", []))
        _, code, relocs = self.plain
        # Exception code can be on one side only.
        relocs = [r for r in relocs if r[2] == 6 and not r[1][0].startswith(EXCEPTIONS)]
        plain_ = [t for _, t, how in relocs]
        self.addend = 0
        if len(plain_) == count and plain_[k][2] > 0 and not plain_[k][0].startswith("$"):
            pass
        elif len(plain_) == count and plain_[k][2] == 0 and plain_[k][0] in self.world.places and relocs[k][0] is not None:
            # A part of a variable that another file has.
            at = struct.unpack_from("<i", code, relocs[k][0])[0]
            if to - at not in self.world.places[plain_[k][0]]:
                return "a variable without a name"
            self.addend = at
            return plain_[k][0]
        elif self.readonly[0] <= to < self.readonly[1]:
            return "$SG"
        else:
            return "a variable without a name"
        # An element of an array: the variable itself starts earlier.
        self.addend = struct.unpack_from("<i", code, relocs[k][0])[0]
        to -= self.addend
        if self.variables.setdefault(to, plain_[k][0]) != plain_[k][0]:
            return f"two variables, {plain_[k][0]} and {self.variables[to]}"
        return plain_[k][0]

    def read(self, name):
        """As in Obj, but the function comes from the link, turned back into what an object file would hold: the
        parts of variables in the fields and a symbol for each.
        A function that the linker dropped is read from the file compiled alone."""
        if self.at.get(name) is None:           # the linker had no use for it
            return super().read(name)
        start = self.at[name]
        end = self.world.ends[bisect.bisect_right(self.world.ends, start)]
        fields = self.world.fields[bisect.bisect_left(self.world.fields, start):bisect.bisect_left(self.world.fields, end)]
        data, relocs = bytearray(self.memory[start:end]), []
        own = [r for r in fields if not self.names.get(struct.unpack_from("<I", self.memory, r)[0] - self.base, "").startswith(EXCEPTIONS)]
        base, section = self.functions.get(name, (0, 0))    # cleanup code is only in the map
        for rva in fields:
            self.addend = 0
            to = struct.unpack_from("<I", self.memory, rva)[0] - self.base
            if start < to < end:
                target = ("$LN", base + to - start, section, 0, 3)
            elif to in self.names and self.names[to].startswith("??_C@"):     # a text
                target = ("$SG", to, len(self.sections), 0, 3)
            elif to in self.names:
                target = (self.names[to], 0, 0, 0, 2)
            else:                               # the map leaves out variables of the file and texts
                target = (self.variable(name, own.index(rva), len(own), to), 0, 0, 0, 2)
                if target[0].startswith("$SG"):
                    target = ("$SG", to, len(self.sections), 0, 3)
            struct.pack_into("<i", data, rva - start, self.addend)
            relocs.append((rva - start, target, 6))
        last = max((i.address + i.size for i in Cs(CS_ARCH_X86, CS_MODE_32).disasm(bytes(data), 0) if i.mnemonic == "ret"),
                   default=len(data))           # cleanup code ends with a jump
        for i in Cs(CS_ARCH_X86, CS_MODE_32).disasm(bytes(data[:last]), 0):
            if i.mnemonic in ("call", "jmp") and i.size == 5 and not 0 <= int(i.op_str, 16) < end - start:
                struct.pack_into("<i", data, i.address + 1, 0)
                relocs.append((i.address + 1, (self.names.get((start + int(i.op_str, 16)) & 0xFFFFFFFF, "code without a name"), 0, 0, 0, 2), 0x14))
        return bytes(data), sorted(relocs, key=lambda r: r[0])


def annotations(source):
    """{address: qualified name} for functions, {name: address} for everything.
    Overloads give their exact compiled symbol after the address."""
    functions, places = {}, {}
    texts = [source.read_text(encoding="utf-8")]
    seen, k = set(), 0
    while k < len(texts):               # headers include headers
        for h in re.findall(r'#include "([^"]+)"', texts[k]):
            if h not in seen and (source.parent / h).exists():
                seen.add(h)
                texts.append((source.parent / h).read_text(encoding="utf-8"))
        k += 1
    for k, t in enumerate(texts):
        scope = pending = None
        for line in t.splitlines():
            if m := re.match(r"(?:struct|class) (?:__declspec\(\w+\(\d+\)\) )?(\w+)[^;]*$", line):
                scope = m[1]
            elif line.startswith("}"):
                scope = None
            if m := NOTE.match(line.strip()):
                pending = None if m[3] else m
                if m[3]:                   # the compiler's own name says it all
                    places[m[3]] = int(m[2], 16)
                    if m[1].upper() == "FUNCTION" and k == 0:
                        functions[int(m[2], 16)] = m[3]
                continue
            if not pending or not line.strip() or line.strip().startswith("//"):
                continue
            kind, address, pending = pending[1].upper(), int(pending[2], 16), None
            head = re.split(r"[(\[=;]", line, maxsplit=1)[0].split()
            name = head[-1].lstrip("*&")
            if op := re.search(r"([\w:]*operator[^\s(]+)\(", line):
                name = op[1]
            if scope and "::" not in name:
                name = f"{scope}::{name}"
            places[name] = address
            if kind == "FUNCTION" and k == 0:
                functions[address] = name
    return functions, places


def plain(symbol):
    """The readable name of a compiled symbol: `?Grade@Judge@@QAEH...` gives `Judge::Grade`, `_abs` gives `abs`."""
    if m := re.match(r"\?\?([4XYZDGH])(\w+)@@", symbol):
        return f"{m[2]}::operator" + {"4": "=", "X": "*=", "Y": "+=", "Z": "-=",
                                       "D": "*", "G": "-", "H": "+"}[m[1]]
    m = re.match(r"\?(\?0|\?1)?(\w+)((?:@\w+)*)@@", symbol)
    if not m:
        return symbol.lstrip("_").split("@")[0]
    parts = [m[2]] + [p for p in m[3].split("@") if p]
    names = list(reversed(parts))
    if m[1]:
        cls = names[-1]
        names.append(cls if m[1] == "?0" else "~" + cls)
    return "::".join(names)


RUNTIME = {"GetProcessMemoryInfo": 0x50414A, "rand": 0x505712, "sprintf": 0x505785, "strstr": 0x506B70, "fopen": 0x505905, "fclose": 0x505AF2, "splitpath": 0x50BEE5, "strncmp": 0x50772F, "atof": 0x50A58E,
           "argc": 0x7D6EA0, "argv": 0x7D6EA4, "fmodf": 0x40BB90, "?fmod@@YAMMM@Z": 0x40BBB0, "??2@YAPAXI@Z": 0x63BD20, "??3@YAXPAX@Z": 0x63BD00,
           "ftol2_sse": 0x50A020, "ftol2": 0x50A056, "_time": 0x505734, "__time64": 0x505734, "allshl": 0x50A0D0, "security_cookie": 0x779394, "@__security_check_cookie@4": 0x504FF9,
           "abs": 0x4360C0, "??_U@YAPAXI@Z": 0x63BCE0, "??_V@YAXPAX@Z": 0x63BCC0, "memcpy": 0x509C40, "memset": 0x509BC0, "memcpy_s": 0x505146,
           "??_H@YGXPAXIHP6EPAX0@Z@Z": 0x40BC20, "??_L@YGXPAXIHP6EX0@Z1@Z": 0x505CE8,
           # float overloads and inline functions of the VC9 math.h
           "sqrt": 0x43BB60, "atan2": 0x43C020, "cos": 0x43C040, "sin": 0x43C080, "sqrtf": 0x40C7D0, "??_7StageData@@6B@": 0x6FA628, "??_7SpriteManager@@6B@": 0x6FA620,
           "?$S1@?1??Sprites@@YAPAVSpriteManager@@XZ@4IA": 0x82E438,
           "?manager@?1??Sprites@@YAPAVSpriteManager@@XZ@4V2@A": 0x82E440, "atexit": 0x50512F, "___RTDynamicCast": 0x50C810,
           "??__Fmanager@?1??Sprites@@YAPAVSpriteManager@@XZ@YAXXZ": 0x6AA3D0, "asinf": 0x40C7B0}


TABLE = ROOT / "decomp/templates.json"
TEMPLATES = {k: int(v, 16) for k, v in json.loads(TABLE.read_text()).items()} if TABLE.exists() else {}


# Variables with the number of bytes that count. The executable is a memory dump of a program that had
# started, so two of them were already loaded from the settings. The others only have a gap behind them.
COUNTED = {0x77F30C: 0, 0x77E5C6: 0, 0x77DFDC: 40, 0x6E94D0: 19 * 64, 0x6E7818: 68, 0x6E7868: 68, 0x6E78B8: 68, 0x6E9040: 12, 0x77CA30: 4,
           0x77E488: 317, 0x77EE9C: 56, 0x77F11C: 24, 0x77F2EC: 32}


class Matcher:
    """Compares every annotated function of decomp/src with the original.
    `found` is {address: (name, object, symbol, places)}.
    With `jumps` and `exact`, show() keeps the targets of jumps and the real stack offsets."""

    jumps = exact = False
    def __init__(self, flags=FLAGS, sources=None):
        """Compiles. The link of all files is only made with the usual flags. `sources` limits what is compared."""
        self.image = Image()
        self.md = Cs(CS_ARCH_X86, CS_MODE_32)
        self.tables_by_class = self.image.vtables()
        self.objects, self.warnings = compile_all(flags, sources)
        self.found, everything, self.unplaced, self.linked = {}, {}, {}, {}
        for source in (SOURCES).glob("*.cpp"):
            everything.update(annotations(source)[1])
        if flags == FLAGS:
            world = World()
            self.linked = {s: Linked(s, o, world) for s, o in self.objects if s.stem not in SEPARATE}
        # Two functions with one name, overloads, need their exact symbols in the annotations.
        self.places = everything
        aliases = (ROOT / "port/flow/aliases.cpp").read_text(encoding="utf-8")
        self.aliases = {x for pair in re.findall(r'^SAME\("([^"]+)","([^"]+)"\)', aliases, re.M) for x in pair}
        self.reached, scan = {}, ROOT / "build/scan.json"
        self.ends = {f[0]: f[1] for f in json.loads(scan.read_text())["functions"]} if scan.exists() else {}
        for source, obj in self.objects:
            functions, places = annotations(source)
            places = {**everything, **places}
            coff = self.linked.get(source) or Obj(obj)
            names = {}
            for s in coff.functions:
                names.setdefault(plain(s), []).append(s)
                names[s] = [s]
            for address, name in functions.items():
                options = names.get(name, [])
                self.found[address] = (name, coff, options[0] if len(options) == 1 else None, places)

    def original(self, address, size):
        """`size` bytes of the original from `address`."""
        return self.image.bytes(address, size)

    def compare(self, address):
        """(problems, new code, relocations)"""
        name, coff, symbol, places = self.found[address]
        if symbol is None:
            return [f"no single compiled symbol for {name}"], b"", []
        code, relocs = coff.code(symbol)
        code = code.rstrip(b"\xcc")
        self.pending = {}
        old = bytearray(self.original(address, len(code)))
        new, problems = bytearray(code), []
        for at, (target, value, section, kind, storage), how in relocs:
            if at + 4 > len(code):
                continue
            field = struct.unpack_from("<i", old, at)[0]
            addend = struct.unpack_from("<i", new, at)[0]
            goal = field - addend + (address + at + 4 if how == 0x14 else 0)
            goal &= 0xFFFFFFFF
            wrong = self.check(target, goal, places, coff, section, value, address, symbol)
            if not wrong and target.startswith("__ehhandler$") and isinstance(coff, Linked):
                wrong = self.cleanup(coff, target, goal, places, address, symbol)
            if wrong:
                problems.append(f"+{at:x}: {target} -> {goal:08x}, {wrong}")
            old[at:at + 4] = new[at:at + 4] = b"\0\0\0\0"
        if bytes(old) != bytes(new):
            first = next(i for i in range(len(new)) if old[i] != new[i])
            if not self.slots(address, True):
                self.pending = {}
            problems.insert(0, f"{sum(a != b for a, b in zip(old, new))} of {len(new)} bytes differ, first at +{first:x}")
        for k, v in self.pending.items():       # only trust code that lines up
            self.unplaced.setdefault(k, set()).update(v)
        after = self.original(address + len(code), 1)
        if (address + len(code)) % 16 and after != b"\xcc" or self.ends.get(address, 0) > address + len(code):
            problems.append("original continues past the compiled end")
        if self.ends and address not in self.ends:
            problems.append("no function starts here in the original")
        return problems, code, relocs

    def cleanup(self, coff, handler, there, places, address, symbol):
        """What differs in the code that runs for each state of a function when an exception passes through it."""
        image, marks = self.image, range(0x19930520, 0x19930523)

        def number(at):
            """The unsigned number of 32 bits at a place in the linked DLL."""
            return struct.unpack_from("<I", coff.memory, at)[0]

        def table(at, read, base, room):         # the handler loads its table into eax
            """The exception table that a handler loads, or None. `read`, `base` and `room` say in which program."""
            return next((x for k in range(43) if read(at + k) & 0xFF == 0xB8 for x in [read(at + k + 1) - base]
                         if room[0] <= x < room[1] and read(x) in marks), None)
        mine = table(coff.at[handler], number, coff.base, (0, len(coff.memory) - 16))
        theirs = table(there, image.u32, 0, (0x6AD000, 0x831000))
        if mine is None or theirs is None:
            return "no exception table"
        tries = number(mine + 12)
        if tries != image.u32(theirs + 12):
            return f"{tries} try blocks, the original has {image.u32(theirs + 12)}"
        for k in range(tries):
            own, real = number(mine + 16) - coff.base + 20 * k, image.u32(theirs + 16) + 20 * k
            if coff.memory[own:own + 16] != image.bytes(real, 16):
                return f"try block {k} covers other states"
            for h in range(number(own + 12)):            # what it catches, where that lies on the stack, its code
                flags, kind, place, code = struct.unpack_from("<4I", coff.memory, number(own + 16) - coff.base + 16 * h)
                want = struct.unpack("<4I", image.bytes(image.u32(real + 16) + 16 * h, 16))
                name = coff.memory[kind - coff.base + 8:].split(b"\0")[0][:200] if kind else b""
                if (flags, place) != (want[0], want[2]) or name != (image.bytes(want[1] + 8, 200).split(b"\0")[0] if want[1] else b""):
                    return f"try block {k} catches something else"
                if code - coff.base - coff.at[symbol] != want[3] - address:
                    return f"try block {k} goes on elsewhere"
        states = number(mine + 4)
        if states != image.u32(theirs + 4):
            return f"{states} cleanup states, the original has {image.u32(theirs + 4)}"
        for k in range(states):
            to, action = struct.unpack_from("<iI", coff.memory, number(mine + 8) - coff.base + 8 * k)
            want, real = struct.unpack("<iI", image.bytes(image.u32(theirs + 8) + 8 * k, 8))
            if to != want or bool(action) != bool(real):
                return f"cleanup state {k} is another"
            if not action:
                continue
            code, relocs = coff.code(coff.names[action - coff.base])
            new = bytearray(code.rstrip(b"\xcc"))
            old = bytearray(image.bytes(real, len(new)))
            for at, (target, value, section, *_), how in relocs:
                if at + 4 <= len(new):
                    goal = struct.unpack_from("<i", old, at)[0] - struct.unpack_from("<i", new, at)[0]
                    goal = (goal + (real + at + 4 if how == 0x14 else 0)) & 0xFFFFFFFF
                    bad = self.check(target, goal, places, coff, section, value, real, target)
                    if bad:
                        return f"cleanup {k}: {target} -> {goal:08x}, {bad}"
                    old[at:at + 4] = new[at:at + 4] = b"\0\0\0\0"
            if old != new:
                return f"cleanup code {k} differs"
        return ""

    def check(self, target, goal, places, coff, section, value, address, symbol):
        """What is wrong when the original has the address `goal` where our code has the symbol `target`.
        "" when it is right, "no known address" when nothing says where the symbol should be."""
        if target.startswith("??_E") and "@@U" in target and target not in places:
            target = "??_G" + target[4:]        # the same function: the object files say ??_E when there is no array form
        name = target if target in places else plain(target)
        if target in TEMPLATES:
            return "" if TEMPLATES[target] == goal else f"expected {TEMPLATES[target]:08x}"
        if target.startswith("__ehhandler$"):
            # The stub checks the cookie, loads FuncInfo and jumps to the runtime.
            if in_text(goal):
                stub = self.image.bytes(goal, 48)
                for k in range(len(stub) - 5):
                    if stub[k] == 0xB8:
                        info = struct.unpack_from("<I", stub, k + 1)[0]
                        if 0x6AD000 <= info < 0x831000 and self.image.u32(info) in range(0x19930520, 0x19930523):
                            return ""
            return "not an exception handler"
        if name in places:
            if name != target and target not in self.aliases and self.reached.setdefault((name, goal), target) != target:
                return f"the same name as {self.reached[name, goal]}"
            return "" if places[name] == goal else f"expected {places[name]:08x}"
        real = re.match(r"__real@([0-9a-f]{8}|[0-9a-f]{16})$", target)
        if real:
            want = bytes.fromhex(real[1])[::-1]
            return "" if self.image.bytes(goal, len(want)) == want else "different constant"
        if target.startswith("$SG"):
            text = coff.constant(section, value)
            return "" if self.image.bytes(goal, len(text)) == text else "different text"
        used = re.match(r"__imp__(\w+)@\d+$", target)
        if used:                                # a Windows function, by its import name
            have = self.image.imports.get(goal, "nothing")
            return "" if have == used[1] else f"import {have}"
        fixed = RUNTIME.get(target, RUNTIME.get(name))
        if fixed is None and target.startswith("??_7"):
            kind = self.tables_by_class.get(goal, ("", 0))[0].split("@?A0x")[0]
            if not kind or not target[4:].startswith(kind):
                return f"vtable of {kind or 'nothing'}"
            # A class with several bases has several tables. Theirs and mine belong to the same part of the object.
            part = coff.part(target) if isinstance(coff, Linked) else None
            return "" if part in (None, self.tables_by_class[goal][1]) else f"the table for the part at {self.tables_by_class[goal][1]}"
        if target.startswith("??_R0?AV"):      # type descriptor
            return "" if self.image.bytes(goal + 8, 200).split(b"\0")[0] == b"." + target[5:-2].encode() else "different class"
        if fixed is not None:
            return "" if fixed == goal else f"expected {fixed:08x}"
        if target.startswith("$LN") or (symbol in coff.functions and section == coff.functions[symbol][1]):
            return "" if goal == address + value - coff.functions[symbol][0] else "different jump target"
        if "@std@@" in target or "?$" in target or target.startswith(("??_G", "??_E", "??$SafeDelete")):
            self.pending.setdefault(target, set()).add(goal)
        return "no known address"

    def variables(self):
        """[(address, name, what differs)] of every variable with a known address: starting values and tables."""
        out, seen = [], set()
        for source, path in self.objects:
            coff, places, spots = self.linked.get(source) or Obj(path), {**self.places, **annotations(source)[1]}, {}
            code = {s for _, s in coff.functions.values()}
            for name, value, section, *_ in coff.symbols.values():
                if section > 0 and section not in code and not name.startswith("."):
                    spots.setdefault(section, []).append((value, name))
            for section, here in spots.items():
                data, relocs = coff.sections[section - 1]
                for value, name in here:
                    address = places.get(name, places.get(plain(name)))
                    if address is None or name.startswith(("$", "??_", "__")) or (address, name) in seen:
                        continue
                    seen.add((address, name))
                    end = min(min((v for v, _ in here if v > value), default=len(data)), value + COUNTED.get(address, len(data)))
                    new, wrong = bytearray(data[value:end]), []
                    old = bytearray(self.original(address, len(new)))
                    for at, i, _ in relocs:
                        if value <= at < end:
                            target, k = coff.symbols[i], at - value
                            goal = (struct.unpack_from("<I", old, k)[0] - struct.unpack_from("<I", new, k)[0]) & 0xFFFFFFFF
                            bad = self.check(target[0], goal, places, coff, target[2], target[1], address, name)
                            wrong += [f"+{k:x}: {target[0]} -> {goal:08x}, {bad}"] if bad else []
                            old[k:k + 4] = new[k:k + 4] = b"\0\0\0\0"
                    # What the program itself writes at the start is empty here. test_tables.py compares the code that writes it.
                    for starter in [n for n in coff.functions if n.startswith(f"??__E{plain(name)}@@")]:
                        body, fields = coff.code(starter)
                        for at, (target, *_), how in fields:
                            k = struct.unpack_from("<i", body, at)[0]
                            if target == name and how == 6 and 0 <= k <= len(new) - 4 and not any(new[k:k + 4]):
                                old[k:k + 4] = new[k:k + 4]
                    if old != new:
                        k = next(k for k in range(len(new)) if old[k] != new[k])
                        wrong.append(f"+{k:x}: {new[k:k + 8].hex()} here, {old[k:k + 8].hex()} in the original")
                    out.append((address, plain(name), "; ".join(wrong)))
        return out

    def resolved(self, address):
        """My code with known addresses filled in, and the places still unknown."""
        name, coff, symbol, places = self.found[address]
        code, relocs = coff.code(symbol)
        code = bytearray(code.rstrip(b"\xcc"))
        spots = {}
        for at, (target, value, section, kind, storage), how in relocs:
            if at + 4 > len(code):
                continue
            known = TEMPLATES.get(target, places.get(target, places.get(plain(target), RUNTIME.get(plain(target)))))
            if known is None:
                spots[at] = plain(target)
            else:               # write the final value, so both listings read alike
                addend = struct.unpack_from("<i", code, at)[0]
                field = known + addend - (address + at + 4 if how == 0x14 else 0)
                code[at:at + 4] = struct.pack("<I", field & 0xFFFFFFFF)
        return code, spots

    def tables(self, address):
        """Where the jump tables after the code start, if there are any."""
        name, coff, symbol, places = self.found[address]
        code, relocs = coff.code(symbol)
        start = coff.functions[symbol][0]
        ends = [value - start for at, (target, value, *_), how in relocs if target.startswith("$LN") and how == 6
                and code[at - 3:at - 1] in (b"\xff\x24", b"\x0f\xb6") or target.startswith("$LN") and how == 6
                and code[at - 2:at - 1] == b"\xb6"]
        if not ends:
            return len(code.rstrip(b"\xcc"))
        last = [i for i in self.md.disasm(bytes(code[:min(ends)]), 0) if i.mnemonic == "ret"][-1]
        return last.address + last.size

    def slots(self, address, aligned=False):
        """{my stack offset: original offset} if the code only differs in where
        its locals sit, otherwise None."""
        code, spots = self.resolved(address)
        new = list(self.md.disasm(bytes(code[:self.tables(address)]), address))
        old = list(self.md.disasm(self.original(address, len(code) + 1024), address))[:len(new)]
        if len(new) != len(old) or aligned and any(a.address != b.address for a, b in zip(new, old)):
            return None
        table = {}
        local = re.compile(r"\[ebp((?: \+ \w+(?:\*\d)?)?) - (0x[0-9a-f]+|\d+)\]")
        for a, b in zip(new, old):
            if a.mnemonic != b.mnemonic:
                return None
            if a.mnemonic[0] == "j" or a.mnemonic == "sub" and a.op_str.startswith("esp"):
                continue
            k = a.address - address
            if k < 8 and a.mnemonic == "mov" and a.op_str.startswith("eax, 0x"):     # the size of a large frame
                continue
            if any(k <= at < k + a.size for at in spots):
                continue
            x, y = local.search(a.op_str), local.search(b.op_str)
            if a.op_str == b.op_str and not x:
                continue
            if not x or not y or local.sub("L", a.op_str) != local.sub("L", b.op_str):
                return None
            m, o = int(x[2], 0), int(y[2], 0)
            if table.setdefault(m, o) != o:
                return None
        return table if len(set(table.values())) == len(table) else None

    def show(self, address):
        """Prints the difference between the original's listing and ours."""
        code, spots = self.resolved(address)

        def listing(data, mine):
            """One line for each instruction. Locals are numbered by first use, places not known yet get their name."""
            out, order = [], {}
            for i in self.md.disasm(bytes(data), address):
                text = f"{i.mnemonic} {i.op_str}".replace("dword ptr ", "")
                if i.mnemonic[0] == "j" and i.op_str.startswith("0x"):
                    text = f"{i.mnemonic} +{int(i.op_str, 16) - address:x}" if self.jumps else i.mnemonic
                else:           # a place not known yet reads the same on both sides
                    k = i.address - address
                    hit = next((n for at, n in spots.items() if k <= at < k + i.size), None)
                    text = f"{re.split(r'0x|-?[0-9]+$|- ', text)[0]} <{hit}>" if hit else text
                if not self.exact:      # number locals by first use
                    text = re.sub(r"(ebp(?: \+ \w+(?:\*\d)?)?) - (0x[0-9a-f]+|\d+)",
                                  lambda q: f"{q[1]} L{order.setdefault(q[2], len(order))}", text)
                    text = "sub esp" if text.startswith("sub esp") else text
                out.append(text)
            return out
        size = max(len(code), 1)
        old, new = listing(self.original(address, size), False), listing(code, True)
        while old and old[-1].startswith(("int3", "nop")):
            old.pop()
        for line in difflib.unified_diff(old, new, "original", "compiled", lineterm="", n=2):
            print(line)


def main():
    """Compares everything and prints the result. Returns 1 when a function or a variable differs, else 0."""
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("address", nargs="*")
    p.add_argument("--flags", default=FLAGS)
    p.add_argument("--exact", action="store_true", help="show real stack offsets")
    p.add_argument("--record", action="store_true", help="write matches to decomp/status.json")
    p.add_argument("--quiet", action="store_true", help="list only real differences")
    p.add_argument("--learn", action="store_true", help="record where template code calls go")
    p.add_argument("--source", help="only this file in decomp/src")
    a = p.parse_args()
    m = Matcher(a.flags, [SOURCES / a.source] if a.source else None)
    m.exact = m.jumps = a.exact
    for w in m.warnings * (not a.quiet):
        print(w)
    good, slots = 0, 0
    wanted = [int(x, 16) for x in a.address]
    for address in sorted(m.found):
        problems, code, _ = m.compare(address)
        good += not problems
        moved = m.slots(address) if problems and m.found[address][2] else None
        only = [x for x in problems if "bytes differ" not in x]
        kind = "MATCH" if not problems else "slots" if moved and not only else "differs"
        slots += kind == "slots"
        if not a.quiet or kind == "differs":
            print(f"{address:08x} {len(code):5} {kind:8}{m.found[address][0]}")
            for x in (problems if address in wanted else [] if kind == "slots" else problems[:3]):
                print("     ", x[:230])
        if address in wanted and problems:
            m.show(address)
    values = m.variables() if a.flags == FLAGS else []
    for address, name, wrong in values:
        if wrong:
            print(f"{address:08x} variable {name}: {wrong[:200]}")
    if m.linked:
        alone = sum(1 for _, coff, symbol, _ in m.found.values() if symbol and coff.at.get(symbol) is None)
        print(f"{alone} of {len(m.found)} compared from a file compiled alone, the rest from the link of all files")
        print(f"{len(values)} variables compared, {sum(bool(x[2]) for x in values)} differ")
    print(f"{good} of {len(m.found)} match, {slots} more differ only in local stack slots, with {a.flags}")
    if a.record:
        path = ROOT / "decomp/status.json"
        table = json.loads(path.read_text())
        for address in m.found:
            key, matched = f"{address:08x}", not m.compare(address)[0]
            if matched:
                table[key] = {"status": "matched", "name": m.found[address][0], "proof": "match.py"}
            elif table.get(key, {}).get("status") in (None, "matched"):
                table[key] = {"status": "drafted", "name": m.found[address][0], "proof": ""}
        path.write_text(json.dumps(dict(sorted(table.items())), indent=1) + "\n", newline="\n")
    if a.learn:
        now = {k: int(v, 16) for k, v in json.loads(TABLE.read_text()).items()}
        learned = {**now, **{k: next(iter(v)) for k, v in m.unplaced.items() if len(v) == 1}}
        TABLE.write_text(json.dumps({k: f"{v:08x}" for k, v in sorted(learned.items())}, indent=1) + "\n")
        print({k: [f"{x:08x}" for x in v] for k, v in m.unplaced.items() if len(v) != 1})
    return int(good != len(m.found) or any(x[2] for x in values))


if __name__ == "__main__":
    raise SystemExit(main())
