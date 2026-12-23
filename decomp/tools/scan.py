"""Find every function in the reference executable without outside tools.

Recursive descent from the entry point, call targets, code pointers and the
exception tables. What is left between functions is then examined, so code that
nothing refers to is still listed. Exception funclets belong to their parent
function and are reported separately.
"""
import collections
import re
import struct

from capstone import CS_ARCH_X86, CS_MODE_32, Cs

from image import BASE, CRYPT, DATA, RDATA, TEXT, Image, in_text

ENDS = {"ret", "retf", "int3", "ud2", "hlt"}


class Function:
    """One function that was found.
    `why` says how, `blocks` are its pieces, `tails` the functions it jumps to at its end."""

    __slots__ = ("start", "blocks", "why", "calls", "tails", "parent")

    def __init__(self, start, why):
        """A function without any code yet."""
        self.start, self.why = start, why
        self.blocks = {}           # block start -> end
        self.calls, self.tails = set(), set()
        self.parent = None

    @property
    def end(self):
        """Behind its last piece. Another function can lie between two pieces."""
        return max(self.blocks.values(), default=self.start)

    @property
    def size(self):
        """The bytes of its pieces, without gaps between them."""
        return sum(e - s for s, e in self.blocks.items())


class Scanner:
    """Finds the functions of a program. run() does everything, `functions` then has the result."""

    def __init__(self, image):
        """Prepares the scan of an Image. Nothing is searched yet."""
        self.im = image
        self.md = Cs(CS_ARCH_X86, CS_MODE_32)
        self.functions = {}
        self.funclets = {}         # address -> 'unwind' | 'handler' | 'catch'
        self.used = bytearray(TEXT[1] - TEXT[0])   # 1 code, 2 jump table
        self.pointers = set()      # code addresses taken as immediates

    def table(self, at):
        """Targets of a jump table that starts at `at`."""
        out = []
        while in_text(at) and len(out) < 2048:
            t = self.im.u32(at)
            if not in_text(t) or abs(t - at) > 0x20000:
                break
            out.append(t)
            at += 4
        return out

    def walk(self, start, why):
        """Trace one function. Direct calls are returned as new starts."""
        fn = Function(start, why)
        todo, seen, tables = [start], set(), {}
        while todo:
            a = todo.pop()
            if a in seen or not in_text(a):
                continue
            block = a
            stop = False
            while not stop:
                chunk = self.im.bytes(a, 256)
                before = a
                for addr, size, op, args in self.md.disasm_lite(chunk, a):
                    if addr in seen or addr in tables:
                        stop = True
                        break
                    seen.add(addr)
                    a = addr + size
                    if op == "call":
                        if args.startswith("0x"):
                            t = int(args, 16)
                            if in_text(t):
                                fn.calls.add(t)
                    elif op[0] == "j" or op.startswith("loop"):
                        if args.startswith("0x"):
                            t = int(args, 16)
                            if op == "jmp" and (t in self.functions or
                                                self.leaves(t, start, a)):
                                fn.tails.add(t)
                            else:
                                todo.append(t)
                        else:
                            m = re.search(r"\[e\w\w\*4 \+ (0x\w+)\]", args)
                            if m and in_text(int(m[1], 16)):
                                at = int(m[1], 16)
                                targets = self.table(at)
                                for k in range(len(targets)):
                                    tables[at + 4 * k] = 1
                                todo.extend(targets)
                        if op == "jmp":
                            stop = True
                            break
                    elif op in ENDS:
                        stop = True
                        break
                    for m in re.finditer(r"0x([4-6][0-9a-f]{5})\b", args):
                        t = int(m[1], 16)
                        if in_text(t) and not args.startswith("0x4") or op == "push":
                            if in_text(t):
                                self.pointers.add(t)
                if a == before:
                    break
            if a > block:
                fn.blocks[block] = max(a, fn.blocks.get(block, 0))
        for s, e in fn.blocks.items():
            self.used[s - TEXT[0]:e - TEXT[0]] = b"\1" * (e - s)
        for t in tables:
            self.used[t - TEXT[0]:t - TEXT[0] + 4] = b"\2" * 4
        return fn

    def leaves(self, target, start, here):
        """A jump is a tail call if it goes backwards out of the function or
        crosses padding into something that begins like a function."""
        if start <= target <= here:
            return False
        if target < start:
            return True
        gap = self.im.bytes(here, max(0, min(target - here, 0x4000)))
        return target - here >= 0x4000 or (target % 16 == 0 and b"\xcc" in gap[-1:])

    def add(self, address, why):
        """Trace from `address` and everything it calls."""
        todo = [(address, why)]
        while todo:
            a, w = todo.pop()
            if a in self.functions or a in self.funclets or not in_text(a):
                continue
            fn = self.functions[a] = Function(a, w)
            self.functions[a] = fn = self.walk(a, w)
            todo.extend((t, "call") for t in fn.calls | fn.tails)

    def exceptions(self):
        """Parse every FuncInfo record to find funclets and their parents."""
        im, parents = self.im, {}
        for m in re.finditer(rb"[\x20-\x22]\x05\x93\x19", im.mem):
            info = m.start() + BASE
            if info % 4 or not RDATA[0] <= info < DATA[1] - 36:
                continue
            states, unwind, tries, trymap = struct.unpack_from("<4I", im.mem, info - BASE + 4)
            mine = {}
            if states < 5000 and RDATA[0] <= unwind < DATA[1]:
                for k in range(states):
                    f = im.u32(unwind + 8 * k + 4)
                    if in_text(f):
                        mine[f] = "unwind"
            if tries < 500 and RDATA[0] <= trymap < DATA[1]:
                for k in range(tries):
                    count, handlers = im.u32(trymap + 20 * k + 12), im.u32(trymap + 20 * k + 16)
                    if count < 50 and RDATA[0] <= handlers < DATA[1]:
                        for j in range(count):
                            f = im.u32(handlers + 16 * j + 12)
                            if in_text(f):
                                mine[f] = "catch"
            # The registration stub is "mov eax, FuncInfo; jmp handler", possibly
            # after a stack cookie check. The parent pushes the stub's address.
            for s in re.finditer(re.escape(b"\xb8" + struct.pack("<I", info)), im.mem):
                parents[s.start() + BASE] = mine
        return parents

    def run(self):
        """The whole search: entry point, exception tables, virtual tables, pointers, then what is left.
        Returns itself."""
        im = self.im
        tables = self.exceptions()
        for funcs in tables.values():
            self.funclets.update(funcs)
        self.stubs = tables
        self.add(im.pe.OPTIONAL_HEADER.AddressOfEntryPoint + BASE, "entry")
        for vt in im.vtables():
            at = vt
            while in_text(im.u32(at)) and (at == vt or im.u32(at - 4) and at not in self.vt_starts()):
                self.add(im.u32(at), "virtual")
                at += 4
        # Code pointers in data, then immediates seen in code. Only accept a
        # target that is untouched and begins right after padding or a return.
        for lo, hi in (RDATA, (DATA[0], 0x787000)):
            for a in range(lo, hi - 3, 4):
                self.maybe(im.u32(a), "pointer")
        done = set()
        while self.pointers - done:
            t = (self.pointers - done).pop()
            done.add(t)
            self.maybe(t, "immediate")
        self.gaps()
        self.link_funclets()
        return self

    def vt_starts(self):
        """The addresses of all virtual tables, looked up once."""
        if not hasattr(self, "_vt"):
            self._vt = set(self.im.vtables())
        return self._vt

    def maybe(self, a, why):
        """Traces from `a` if no known code is there and it looks like the start of a function."""
        if not in_text(a) or a in self.functions or a in self.funclets or a in self.stubs:
            return
        if self.used[a - TEXT[0]]:
            return
        if a % 16 == 0 and self.im.bytes(a - 1, 1) in (b"\xcc", b"\xc3", b"\x90", b"\0") or \
           self.im.bytes(a, 3) in (b"\x55\x8b\xec", b"\x8b\xff\x55"):
            self.add(a, why)

    def gaps(self):
        """Look at untouched bytes. Aligned runs that decode cleanly to a return
        or a jump are functions nothing refers to."""
        stubs = {s for s in self.stubs}
        a = TEXT[0]
        while a < TEXT[1]:
            i = a - TEXT[0]
            if self.used[i]:
                a += 1
                continue
            b = self.im.mem[a - BASE]
            if b in (0xCC, 0x90, 0x00) or a in self.funclets or a in stubs:
                a += 1
                continue
            prev = self.im.mem[a - 1 - BASE]
            crt = 0x504B8E <= a < 0x52C400 or a >= 0x66C000
            if (a % 16 == 0 and (prev in (0xCC, 0xC3, 0x90) or self.used[i - 1])) or \
               (crt and self.im.bytes(a, 5) == b"\x8b\xff\x55\x8b\xec"):
                if self.decodes(a):
                    self.add(a, "unreferenced")
                    if self.used[i]:
                        continue
            a += 1

    def decodes(self, a):
        """Whether the bytes from `a` on lead to a return or a jump before an instruction that no compiler writes."""
        n = 0
        for addr, size, op, args in self.md.disasm_lite(self.im.bytes(a, 0x4000), a):
            n += 1
            if op in ("ret", "jmp"):
                return True
            if op in ("int3", "hlt", "in", "out", "insb", "outsb", "arpl", "les", "lds",
                      "into", "aaa", "aas", "daa", "das", "retf", "iretd", "bound"):
                return False
        return False

    def link_funclets(self):
        """Parent = the function whose prologue pushes the registration stub."""
        self.parent = {}
        lookup = {}
        for f in self.functions.values():
            for m in re.finditer(rb"\x68(....)", self.im.bytes(f.start, 24), re.S):
                lookup[struct.unpack("<I", m[1])[0]] = f.start
        for stub, funcs in self.stubs.items():
            # The stub may start a few bytes earlier with a cookie check.
            for back in range(0, 40):
                if stub - back in lookup:
                    p = lookup[stub - back]
                    self.parent.update({f: p for f in funcs})
                    self.parent[stub - back] = p
                    break
        for a in list(self.functions):
            if a in self.funclets or a in self.parent:
                del self.functions[a]


def scan(image=None):
    """A finished Scanner for the reference executable or for `image`."""
    return Scanner(image or Image()).run()


if __name__ == "__main__":
    import time
    t = time.time()
    s = scan()
    why = collections.Counter(f.why for f in s.functions.values())
    print(len(s.functions), "functions", dict(why))
    print(len(s.funclets), "exception funclets,", len(s.stubs), "registration stubs")
    left = sum(1 for i, u in enumerate(s.used) if not u and
               s.im.mem[TEXT[0] - BASE + i] not in (0xCC, 0x90, 0))
    print("text bytes not explained:", left, "of", TEXT[1] - TEXT[0], f"({time.time()-t:.0f}s)")
