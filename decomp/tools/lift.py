"""Turn unoptimized original code into exact statements, as a drafting aid.

    python decomp/tools/lift.py 5d0be0 5d1d50
    python decomp/tools/lift.py 62f6e0 --flat       # jumps instead of blocks

/Od code never keeps values in registers between statements, so following each
register symbolically gives the original expression, its operand order, stack
slots and object pointers. Output is for reading only and is never committed.
"""
import ctypes
import json
import pathlib
import re
import struct
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from capstone import CS_ARCH_X86, CS_MODE_32, Cs  # noqa: E402

from functions import load_scan  # noqa: E402
from image import Image, in_text  # noqa: E402
from match import annotations  # noqa: E402

# Inline helpers read as expressions. {t} is the object, {0} the first argument.
INLINE = {
    0x43D0C0: "{t}[{0}]", 0x414480: "{t}[{0}]", 0x43D3A0: "{t}[{0}]", 0x43CE00: "{t}[{0}]",
    0x4128A0: "{t}.size()", 0x416E50: "{t}.size()", 0x43D380: "{t}.size()", 0x41B850: "{t}.size()",
    0x43B8C0: "{t}.bit({0})", 0x44E220: "{t}.bits()", 0x50A020: "int({f})",
    0x4011E0: "SYS", 0x401220: "CFG", 0x401240: "CFG2", 0x401260: "CFG3", 0x4011D0: "GAME",
    0x43C860: "{t}.done()", 0x43CAB0: "{t}.ready()", 0x43CAD0: "{t}.xa5", 0x43CAF0: "{t}.xa6", 0x43CB30: "{t}.xa7",
    0x42A2E0: "{t}.xa8", 0x43C980: "{t}.x31", 0x43C9A0: "{t}.x32", 0x43C9C0: "{t}.x33", 0x43C9E0: "{t}.has34()",
    0x43B800: "{t}.x38", 0x445110: "{t}.x0", 0x441090: "{t}.x100", 0x43CCB0: "{t}.x50",
    0x43CB90: "{t}.mark({0},{1},{2})", 0x43CC50: "{t}.note({0},{1})", 0x5CE4C0: "Difficulty()",
    0x5E8B80: "isAdlib({0})", 0x5E8F30: "isLong({0},{1})", 0x5E8C30: "isMerry({0},{1})", 0x5E8C70: "isNone({0},{1})",
    0x5E8BA0: "isDual({0},{1})", 0x5E8B60: "isX30({0})", 0x5EF5B0: "merryOffset({0},{1})",
    0x5D09C0: "sides({0},{1})", 0x401340: "STAGES", 0x412250: "{t}.stage({0})", 0x412230: "{t}.current()", 0x40B800: "{t}",
}
CONDITION = {"je": "==", "jne": "!=", "jl": "<", "jge": ">=", "jle": "<=", "jg": ">", "jb": "<u",
             "jae": ">=u", "jbe": "<=u", "ja": ">u", "js": "<0", "jns": ">=0"}
FLIP = {"<": ">=", ">=": "<", ">": "<=", "<=": ">", "==": "!=", "!=": "=="}


def undecorated(symbol):
    """The readable form of a compiled C++ name, without class, struct, std:: and the calling convention."""
    text = ctypes.create_string_buffer(2000)
    ctypes.windll.dbghelp.UnDecorateSymbolName(symbol.encode(), text, 2000, 0x1000 | 0x2 | 0x80)
    out = re.sub(r"class |struct |std::|,?allocator<[^<>]*(?:<[^<>]*>[^<>]*)*> ?", "", text.value.decode())
    return out.replace(" >", ">").replace("__thiscall ", "").replace("__cdecl ", "")


def top(text, choices):
    """Position and text of the first operator outside brackets."""
    depth = k = 0
    while k < len(text):
        c = text[k]
        depth += (c in "([") - (c in ")]")
        if not depth:
            for op in choices:
                if text.startswith(f" {op} ", k):
                    return k, op
        k += 1
    return None


def negated(text):
    """The opposite of a condition. Comparisons of floats are turned around too, which is not exact for NaN."""
    if m := top(text, ("&&", "||")):
        return negated(text[:m[0]]) + (" || " if m[1] == "&&" else " && ") + negated(text[m[0] + 4:])
    if text.startswith("!(") and text.endswith(")"):
        return text[2:-1]
    ops = {"==": "!=", "!=": "==", "<": ">=", ">=": "<", ">": "<=", "<=": ">", "<u": ">=u", ">=u": "<u", ">u": "<=u", "<=u": ">u"}
    m = top(text, sorted(ops, key=len, reverse=True))
    if m and not re.search(r"\df\b|float|\.\d|sqrt|\bf_|v\w+ [<>]", text) or m and m[1] in ("==", "!="):
        return f"{text[:m[0]]} {ops[m[1]]} {text[m[0] + len(m[1]) + 2:]}"
    if m:
        return f"{text[:m[0]]} {ops[m[1]]} {text[m[0] + len(m[1]) + 2:]}"
    return f"!({text})"


def inlined(lines):
    """Put a call result used once into the line after it."""
    text = "\n".join(lines)
    uses = {}
    for name in re.findall(r"\br\d+\b", text):
        uses[name] = uses.get(name, 0) + 1
    out = []
    for line in lines:
        while out and (m := re.match(r"  (r\d+) = (.*)$", out[-1])) and uses[m[1]] == 2 and re.search(rf"\b{m[1]}\b", line) \
                and len(line) + len(m[2]) < 260:
            line = re.sub(rf"\b{m[1]}\b", lambda _: m[2], line)
            out.pop()
        out.append(line)
    uses = {}
    for name in re.findall(r"\br\d+\b", "\n".join(out)):
        uses[name] = uses.get(name, 0) + 1
    return [re.sub(r"^  (r\d+) = ", lambda m: "  " if uses[m[1]] == 1 else m[0], x) for x in out]


def blocks(lines):
    """Rebuild if, for, while and switch from /Od code, which keeps source order."""
    items = []
    for line in lines:
        if m := re.match(r"(L\w+):$", line):
            items.append(["label", m[1]])
        elif m := re.match(r"  if \((.*)\) goto (L\w+)$", line):
            items.append(["if", m[1], m[2]])
        elif m := re.match(r"  goto (L\w+)$", line):
            items.append(["goto", m[1]])
        else:
            items.append(["text", line.strip()])
    changed = True
    while changed:                      # a || b
        changed = False
        for k in range(len(items) - 2):
            a, b, c = items[k:k + 3]
            if a[0] == b[0] == "if" and c == ["label", a[2]] and b[2] != a[2]:
                items[k:k + 2] = [["if", f"{negated(a[1])} && {b[1]}", b[2]]]
                changed = True
                break
    place = {x[1]: k for k, x in enumerate(items) if x[0] == "label"}
    wanted = set(re.findall(r"L[0-9a-f]+", " ".join(x[1] for x in items if x[0] == "text" and x[1].startswith("switch"))))

    def region(i, j, end, again):
        """Items `i` to `j` as nested nodes. `end` and `again` are the labels that mean `break` and `continue` there."""
        out = []
        while i < j:
            x = items[i]
            if x[0] == "label":
                back = [k for k in range(i + 1, j) if items[k] == ["goto", x[1]]]
                until = [k for k in range(i + 1, j) if items[k][0] == "if" and items[k][2] == x[1]]
                if back and (not until or back[-1] > until[-1]):
                    q = back[-1]
                    after = items[q + 1][1] if q + 1 < len(items) and items[q + 1][0] == "label" else None
                    first = i + 1
                    if items[first][0] == "if" and items[first][2] == after:
                        out.append(["while (" + negated(items[first][1]) + ")", region(first + 1, q, after, x[1])])
                    else:
                        out.append(["while (true)", region(first, q, after, x[1])])
                    i = q + 1
                    continue
                if until:
                    q = until[-1]
                    after = items[q + 1][1] if q + 1 < len(items) and items[q + 1][0] == "label" else None
                    out.append(["do", region(i + 1, q, after, None), f"while ({items[q][1]})"])
                    i = q + 1
                    continue
                if x[1] in wanted:
                    out.append(f"{x[1]}:")
                i += 1
            elif x[0] == "goto":
                c = place.get(x[1], -1)
                if i + 1 < j and items[i + 1][0] == "label" and i < c < j:
                    step, k = items[i + 1][1], c + 1
                    while k < j and items[k][0] == "text":
                        k += 1
                    if k < j and items[k][0] == "if":
                        e = place.get(items[k][2], -1)
                        if k < e and items[e - 1] == ["goto", step]:
                            pre = "; ".join(y[1] for y in items[c + 1:k])
                            head = f"for (; {pre + ' ; ' if pre else ''}{negated(items[k][1])}; " + ", ".join(
                                y[1] for y in items[i + 2:c] if y[0] == "text") + ")"
                            out.append([head, region(k + 1, e - 1, items[k][2], step)])
                            i = e
                            continue
                out.append("break" if x[1] == end else "continue" if x[1] == again else f"goto {x[1]}")
                i += 1
            elif x[0] == "if":
                t = place.get(x[2], -1)
                t = t if i < t <= j else j if x[2] in (end, again) else -1
                if t < 0:
                    out.append([f"if ({x[1]})", [f"goto {x[2]}"]])
                    i += 1
                    continue
                last = items[t - 1]
                if last[0] == "goto" and t - 1 > i and t < j and last[1] not in (end, again) and t < place.get(last[1], -1) <= j:
                    e = place[last[1]]
                    out.append([f"if ({negated(x[1])})", region(i + 1, t - 1, end, again)])
                    out.append(["else", region(t, e, end, again)])
                    i = e
                    continue
                body = region(i + 1, t, end, again)
                if len(body) == 1 and isinstance(body[0], list) and body[0][0].startswith("if ("):
                    out.append([f"if ({negated(x[1])} && {body[0][0][4:-1]})", body[0][1]])
                else:
                    out.append([f"if ({negated(x[1])})", body])
                i = t
            else:
                out.append(x[1])
                i += 1
        return out

    def write(nodes, depth):
        """The nodes as indented lines. A node is a line, or a head with the nodes inside it."""
        pad, out = "  " * depth, []
        for n in nodes:
            if isinstance(n, str):
                out.append(pad + n)
            else:
                out.append(pad + n[0] + " {")
                out += write(n[1], depth + 1)
                out.append(pad + "}" + (" " + n[2] if len(n) > 2 else ""))
        return out
    return write(region(0, len(items), None, None), 1)


class Lifter:
    """Follows the registers of one function after the other. Knows the names of all annotated functions."""

    def __init__(self):
        """Reads the program, the functions that scan.py found and the names from decomp/src and templates.json."""
        self.im = Image()
        self.md = Cs(CS_ARCH_X86, CS_MODE_32)
        scan = load_scan(self.im)
        self.ends = {f[0]: f[1] for f in scan["functions"]}
        self.names = {0x43C820: "miss", 0x43C840: "press", 0x5D0820: "setInfo", 0x441C00: "vec()", 0x43CFE0: "~vec",
                      0x44AA30: "~vec", 0x427A30: "push_back", 0x43CF60: "push_back", 0x428320: "resize"}
        root = pathlib.Path(__file__).parents[1]
        for symbol, a in json.loads((root / "templates.json").read_text()).items():
            self.names.setdefault(int(a, 16), undecorated(symbol))
        for source in (root / "src").glob("*.cpp"):
            self.names.update({a: undecorated(n) if n[0] == "?" else n for n, a in annotations(source)[1].items()})
        self.tables = self.im.vtables()
        self.small = {}

    def pops(self, address):
        """Bytes the callee removes, from its ret."""
        n = 0
        for i in self.md.disasm(self.im.bytes(address, self.ends.get(address, address + 64) - address), address):
            if i.mnemonic == "ret":
                n = int(i.op_str, 0) if i.op_str else 0
        return n

    def usesthis(self, address):
        """Whether a function takes `this`: it stores ecx, or pushes it, before it sets or loses it."""
        for i in list(self.md.disasm(self.im.bytes(address, 160), address))[:45]:
            if re.match(r"mov dword ptr \[ebp - \w+\], ecx$", f"{i.mnemonic} {i.op_str}") or i.op_str == "ecx" and i.mnemonic == "push":
                return True
            if i.mnemonic == "call":
                break
            if re.match(r"(mov|lea|xor) ecx,", f"{i.mnemonic} {i.op_str}"):
                return False
        return False

    def string(self, address):
        """The text at an address as a quoted literal.
        None when it is shorter than two bytes or not readable as Japanese text."""
        raw = self.im.bytes(address, 80).split(b"\0")[0]
        if len(raw) < 2 or any(c < 32 and c not in (9, 10, 13) for c in raw):
            return None
        try:
            return json.dumps(raw.decode("cp932"), ensure_ascii=False)
        except UnicodeDecodeError:
            return None

    def lift(self, start):
        """The statements of a function as lines, with a label line in front of each jump target.
        Afterwards `used` lists the functions without a name that it calls."""
        code = list(self.md.disasm(self.im.bytes(start, self.ends[start] - start), start))
        targets = {int(i.op_str, 16) for i in code if i.mnemonic[0] == "j" and i.op_str.startswith("0x")}
        r, stack, fpu, out, flags, serial = {}, [], [], [], ("?", "?"), 0
        self.used = []
        jumps = {}
        for k, i in enumerate(code):        # jump tables sit behind the code
            if i.mnemonic == "jmp" and (m := re.search(r"\*4 \+ (0x\w+)\]", i.op_str)):
                at, count = int(m[1], 16), 0
                small = next((c for c in code[max(0, k - 4):k] if c.mnemonic == "movzx" and " + 0x" in c.op_str and "ebp" not in c.op_str), None)
                size = next((int(c.op_str.split(",")[1], 0) + 1 for c in reversed(code[max(0, k - 8):k]) if c.mnemonic == "cmp"), 0)
                index = range(size)
                if small:
                    index = self.im.bytes(int(re.search(r"\+ (0x\w+)", small.op_str)[1], 16), size)
                jumps[i.address] = [self.im.u32(at + 4 * n) for n in index]
                targets.update(jumps[i.address])
        if jumps:
            first = min(int(re.search(r"\*4 \+ (0x\w+)\]", c.op_str)[1], 16) for c in code if c.address in jumps)
            code = [c for c in code if c.address < first]
        leave = set()
        for t in targets:
            tail = [c for c in code if c.address >= t][:16]
            n = next((k for k, c in enumerate(tail) if c.mnemonic == "ret"), None)
            if n is not None and all(c.mnemonic != "call" or c.op_str == "0x504ff9" for c in tail[:n]) \
                    and not any(c.mnemonic[0] in "jf" for c in tail[:n]) and any(c.op_str in ("esp, ebp",) for c in tail[:n]) \
                    and not any(re.match(r"(eax|al|ax), ", c.op_str) for c in tail[:n]):
                leave.add(t)
        this = next((i.op_str.split("]")[0].split("[")[1] for i in code[:40]
                     if re.match(r"dword ptr \[ebp - \w+\], ecx$", i.op_str) and i.mnemonic == "mov"), None)

        def memory(text):
            """Names a place in memory: `this`, a1 for an argument, v8 for a local at ebp - 8, an import, a member."""
            inside = text[text.index("[") + 1:text.index("]")]
            m = re.fullmatch(r"ebp ([+-]) (\w+)", inside)
            if m:
                if inside == this:
                    return "this"
                n = int(m[2], 0)
                return f"a{(n - 8) // 4 + 1}" if m[1] == "+" else f"v{n:x}"
            m = re.fullmatch(r"ebp \+ (\w+)\*4 - (\w+)", inside)
            if m:
                return f"v{int(m[2], 0):x}[{value(m[1])}]"
            if re.fullmatch(r"0x\w+", inside):
                a = int(inside, 0)
                if a in self.im.imports:
                    return self.im.imports[a]
                if text.startswith(("dword", "qword")) and 0x6E0000 <= a < 0x72F000:
                    return f"[{a:x}={self.im.f32(a):g}f]"
                return self.names.get(a, f"[{a:x}]")
            m = re.fullmatch(r"(\w+)(?: \+ (0x\w+|\d+))?", inside)
            if m:
                base = value(m[1])
                return f"{base}->x{int(m[2], 0):x}" if m[2] else f"*{base}"
            return "[" + re.sub(r"\be[a-ds]\w\b", lambda q: value(q[0]), inside) + "]"

        def value(op):
            """What an operand holds now: the expression in a register, a place in memory, a text or a number."""
            op = op.strip()
            low = {"al": "eax", "cl": "ecx", "dl": "edx", "ax": "eax", "cx": "ecx", "dx": "edx"}
            if op in low:
                return r.get(low[op], op)
            if "[" in op:
                return memory(op)
            if re.fullmatch(r"-?(0x\w+|\d+)", op):
                n = int(op, 0)
                if n in self.tables:
                    return f"vtable<{self.tables[n]}>"
                if 0x6AD000 <= n < 0x7C0000 and (t := self.string(n)):
                    return t
                if in_text(n) and n in self.names:
                    return self.names[n]
                return "-1" if n == 0xFFFFFFFF else str(n) if n < 0x10000 else f"0x{n:x}"
            return r.get(op, op)

        def emit(text):
            """Adds a statement."""
            out.append(f"  {text}")

        for k, i in enumerate(code):
            op, args = i.mnemonic, [a.strip() for a in i.op_str.split(",")] if i.op_str else []
            if i.address in targets:
                out.append(f"L{i.address - start:x}:")
            if op == "int3" or op == "nop":
                continue
            if op in ("mov", "movzx", "movsx"):
                if args[0].startswith(("dword", "byte", "word")):
                    if args[0].endswith("], ecx") or args[1] == "ecx" and args[0].endswith(f"[{this}]"):
                        continue
                    if "fs:" not in args[0]:
                        emit(f"{memory(args[0])} = {value(args[1])}")
                    elif args[0].endswith("fs:[0]"):
                        stack.clear()
                else:
                    r[{"al": "eax", "cl": "ecx", "dl": "edx"}.get(args[0], args[0])] = value(args[1])
            elif op == "lea":
                m = memory(args[1])
                r[args[0]] = "&" + m if not m.startswith("[") else m[1:-1]
            elif op in ("add", "sub", "and", "or", "xor", "imul", "shl", "sar", "shr"):
                if args[0] == "esp":
                    continue
                if op == "xor" and args[0] == args[1]:
                    r[args[0]] = "0"
                    continue
                sign = {"add": "+", "sub": "-", "and": "&", "or": "|", "xor": "^", "imul": "*",
                        "shl": "<<", "sar": ">>", "shr": ">>u"}[op]
                text = f"({value(args[-2])} {sign} {value(args[-1])})"
                if op == "add" and re.fullmatch(r"this|v\w+|a\d|r\d+", value(args[0])) and re.fullmatch(r"\d+", value(args[1])):
                    text = f"{value(args[0])}.o{int(value(args[1])):x}"
                if args[0] in ("eax", "ecx", "edx", "esi", "edi", "ebx"):
                    r[args[0]] = text
                flags = (text, "0")
            elif op in ("neg", "not", "inc", "dec"):
                r[args[0]] = f"{op}({value(args[0])})"
            elif op == "sbb":
                r["eax" if args[0] == "eax" else args[0]] = f"mask({value(args[0])})"
            elif op == "cdq":
                r["edx"] = "sign"
            elif op == "idiv":
                a = r.get("eax", "?")
                r["eax"], r["edx"] = f"({a} / {value(args[0])})", f"({a} % {value(args[0])})"
            elif op in ("cmp", "test"):
                a, b = value(args[0]), value(args[1])
                if op == "test" and args[0] == "ah":
                    flags = ("fpu", int(args[1], 0), flags)
                else:
                    flags = (a, "0" if op == "test" else b)
            elif op.startswith("set"):
                r["ecx" if args[0] == "cl" else "eax"] = f"({flags[0]} {CONDITION.get('j' + op[3:], op)} {flags[1]})"
            elif op == "push":
                if args[0] in ("ebp",) or (args[0] in ("esi", "edi", "ebx") and k < 30):
                    continue
                stack.append(value(args[0]) if args[0] != "ecx" or k + 1 >= len(code) else value("ecx"))
            elif op == "call":
                if not args[0].startswith("0x"):
                    name, pop = value(args[0]), None
                    t = None
                else:
                    t = int(args[0], 16)
                    name, pop = self.names.get(t, f"f_{t:x}"), self.pops(t)
                follow = code[k + 1] if k + 1 < len(code) else None
                if not pop and follow is not None and follow.mnemonic == "add" and follow.op_str.startswith("esp"):
                    pop = int(follow.op_str.split(",")[1], 0)
                n = (pop or 0) // 4
                if pop is None:
                    n = len(stack)
                given = [stack.pop() for _ in range(min(n, len(stack)))]
                object_ = r.get("ecx", "?")
                if t in INLINE:
                    top = fpu.pop() if t == 0x50A020 and fpu else "?"
                    text = INLINE[t].replace("{t}", object_.strip("&")).replace("{f}", top)
                    for j, g in enumerate(given):
                        text = text.replace("{%d}" % j, g)
                    r["eax"] = ("&" if INLINE[t].startswith(("{t}[", "{t}.bit(")) else "") + text
                    if t == 0x5EF5B0:
                        fpu.append(text)
                    continue
                given = [g for g in given]
                if t and t not in self.names:
                    self.used.append(t)
                before = code[k - 1].op_str if k else ""
                if t and (self.usesthis(t) or before.startswith("ecx, ")):
                    text = f"{object_}.{name}({', '.join(given)})"
                else:
                    text = f"{name}({', '.join(given)})"
                serial += 1
                emit(f"r{serial} = {text}")
                r = {"eax": f"r{serial}", "esi": r.get("esi", "?")}
                if follow is not None and any(c.mnemonic.startswith(("fst", "fadd", "fmul", "fdiv", "fcom", "fsub", "fimul"))
                                              for c in code[k + 1:k + 3]):
                    fpu.append(f"r{serial}")
            elif op in ("fld", "fild"):
                v = value(args[0])
                fpu.append(f"float({v})" if op == "fild" else v)
            elif op in ("fldz", "fld1"):
                fpu.append("0.0" if op == "fldz" else "1.0")
            elif op in ("fst", "fstp"):
                v = fpu[-1] if fpu else "?"
                if op == "fstp" and fpu:
                    fpu.pop()
                if args[0] == "dword ptr [esp]" and stack:
                    stack[-1] = v
                elif args[0] != "st(0)":
                    emit(f"{memory(args[0])} = {v}")
            elif op in ("fchs", "fabs"):
                fpu.append(f"{op}({fpu.pop() if fpu else '?'})")
            elif op in ("fadd", "fsub", "fsubr", "fmul", "fdiv", "fdivr", "fimul", "fidiv", "fiadd", "fisub", "faddp",
                        "fdivp", "fmulp", "fsubp", "fdivrp", "fsubrp"):
                sign = {"a": "+", "s": "-", "m": "*", "d": "/"}[op.lstrip("fi")[0] if op != "fidiv" else "d"]
                top = fpu.pop() if fpu else "?"
                if op.endswith("p"):
                    other = fpu.pop() if fpu else "?"
                    fpu.append(f"({top} {sign} {other})" if op in ("fdivrp", "fsubrp") else f"({other} {sign} {top})")
                else:
                    b = value(args[0]) if args else "?"
                    b = f"float({b})" if op.startswith("fi") else b
                    fpu.append(f"({b} {sign} {top})" if op in ("fsubr", "fdivr") else f"({top} {sign} {b})")
            elif op in ("fcom", "fcomp", "fcompp", "fucompp", "ficomp"):
                a = fpu.pop() if fpu else "?"
                b = (fpu.pop() if fpu else "?") if op.endswith("pp") else value(args[0])
                flags = (a, b)
            elif op == "fnstsw":
                pass
            elif op == "jmp":
                if args[0].startswith("0x"):
                    t = int(args[0], 16)
                    before = code[k - 1]
                    if t in leave:
                        given = r.get("eax", "?") if re.match(r"(eax|al), ", before.op_str) else fpu.pop() if fpu else ""
                        emit(f"return {given}")
                    else:
                        emit(f"goto L{t - start:x}")
                elif i.address in jumps:
                    where = {}
                    for n, t in enumerate(jumps[i.address]):
                        where.setdefault(t, []).append(n)
                    emit("switch " + (stack and "" or "") + " ".join(f"{','.join(map(str, v))}:L{t - start:x}" for t, v in where.items()))
                else:
                    emit(f"jump {args[0]}")
            elif op[0] == "j":
                t = int(args[0], 16)
                if flags[0] == "fpu":
                    a, b = flags[2][0], flags[2][1]
                    test = {(0x41, "jne"): f"!({a} > {b})", (0x41, "je"): f"{a} > {b}", (5, "jp"): f"!({a} < {b})",
                            (5, "jnp"): f"{a} < {b}", (1, "jne"): f"!({a} >= {b})", (1, "je"): f"{a} >= {b}",
                            (0x41, "jp"): f"!({a} <= {b})", (0x41, "jnp"): f"{a} <= {b}",
                            (0x44, "jp"): f"{a} != {b}", (0x44, "jnp"): f"{a} == {b}"}.get((flags[1], op), f"?{flags[1]:x} {op} {a},{b}")
                else:
                    test = f"{flags[0]} {CONDITION.get(op, op)} {flags[1]}"
                emit(f"if ({test}) goto L{t - start:x}")
            elif op == "ret":
                emit(f"return {r.get('eax', '')}{' / ' + fpu[-1] if fpu else ''}")
                fpu = []
            elif op in ("leave", "pop", "fnop"):
                pass
            else:
                emit(f"?? {op} {i.op_str}")
        return out


def main():
    """Prints the functions named on the command line, then what the tiny helpers do that they call."""
    lifter = Lifter()
    flat = "--flat" in sys.argv
    skip = re.compile(r"^  (\?\?|v[48c] = 0x67|v\w+ = -?\w+$(?<=v4 = -1)|.*779394|r\d+ = .*f_504ff9)")
    small = {}

    def text_of(a):
        """The lines of a function without its frame, its stack check and other steps that say nothing."""
        return inlined([x for x in lifter.lift(a) if not skip.match(x)])

    for text in [t for t in sys.argv[1:] if t[0] != "-"]:
        a = int(text, 16)
        print(f"==== {a:08x} {lifter.names.get(a, '')} ret {lifter.pops(a)}")
        lines = text_of(a)
        used = list(dict.fromkeys(lifter.used))
        try:
            lines = lines if flat else blocks(lines)
        except RecursionError:
            pass
        print("\n".join(lines))
        for t in used:              # say what tiny helpers do
            if t in lifter.ends and lifter.ends[t] - t < 70:
                small.setdefault(t, None)
    for t in sorted(small):
        body = text_of(t)
        if len(body) <= 4:
            print(f"  -- {t:x}(ret {lifter.pops(t)}): " + "; ".join(x.strip() for x in body))


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    assert in_text(0x401000)
    main()
