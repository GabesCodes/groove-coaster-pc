"""Choose local variable names so VC++ 2008 places them where the original did.

    python decomp/tools/rename.py judge.cpp            # every function that only differs in slots
    python decomp/tools/rename.py judge.cpp 5d1110     # chosen functions

Only touches functions whose instructions already match. Names stay as they are
where possible and otherwise come from a list of plain alternatives.
"""
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from image import ROOT  # noqa: E402
from match import FLAGS, SOURCES, Matcher, compile_all, plain  # noqa: E402
from slots import buckets  # noqa: E402

WORDS = {
    "state": "state mark entry status record markState current target info data work",
    "note": "note target mark item source object data entry theNote curNote",
    "hold": "hold part press input record entry body booster branch work",
    "result": "result ret answer value done success flag output accepted ok",
    "i": "i j k n m p q index idx count no num cnt loop it",
    "side": "side which part booster hand index sideNo sideId pick",
    "sides": "sides hands used list boosters need request parts wanted",
    "now": "now",
    "thread": "thread line track lane strand runner row slot stack part current",
    "call": "call write fill show print ask get make text",
}
GENERIC = ["{0}No", "{0}Id", "cur{1}", "the{1}", "my{1}", "{0}Data", "{0}Value", "one{1}", "p{1}", "{0}Info", "{0}Now",
           "new{1}", "tmp{1}", "{0}Work", "this{1}", "{0}Ref", "a{1}", "{0}Local", "{0}Item", "{0}2", "{0}3", "{0}Ptr"]
DECLARE = re.compile(r"^\s*(?:for \()?(?:const |static )*(?:unsigned char|unsigned|__int64|int|bool|float|double|char|std::vector<.*>(?:::(?:const_)?iterator)?|"
                     r"std::(?:list|map|deque)<.*>(?:::(?:const_)?iterator)?|[A-Z]\w+(?:::iterator)?)(?: int)?(?:\s*[*&]+\s*|\s+)(\w+)(?:\[\w+\])*\s*(?:=|;|\(|UNSET)")


def locals_of(body):
    """[(name, scope path, order)] from this project's regular formatting."""
    out, stack, serial, order, pending = [], [0], 0, 0, None
    for line in body.splitlines()[1:]:
        text = line.split("//")[0]
        loop = re.match(r"\s*for \((?!;)", text)
        if text.strip().startswith("}"):
            stack.pop()
        if loop:
            serial += 1
            m = DECLARE.match(text)
            if m:
                out.append((m[1], tuple(stack[1:]) + (serial,), order))
                order += 1
            pending = serial
        else:
            m = DECLARE.match(text)
            if m and not re.match(r"\s*(return|else|delete|new|case)\b", text):
                scope = tuple(stack[1:]) + ((pending,) if pending and not text.rstrip().endswith("{") else ())
                out.append((m[1], scope, order))
                order += 1
        if text.rstrip().endswith("{"):
            if not (loop or pending):
                serial += 1
            stack.append(pending if pending else serial)
            pending = None
        elif not loop:
            pending = None
    return out


def alternatives(name):
    """The names a variable may get, the present one first and the best ones early."""
    words = [name] + WORDS.get(name, "").split()
    cap = name[0].upper() + name[1:]
    words += [g.format(name, cap) for g in GENERIC]
    return list(dict.fromkeys(words))


def frame(source, symbol_name):
    """{local name: offset} lists from the compiler's own listing."""
    (_, obj), = compile_all(FLAGS + " /FAs", [source])[0]
    text = obj.with_suffix(".asm").read_text(errors="replace")
    block = text[:text.index(f"{symbol_name} PROC")]
    block = block[block.rindex("_TEXT\tSEGMENT"):]
    return [(m[1], -int(m[2])) for m in re.finditer(r"^_(\w+?)\$(?:\d+)? = (-?\d+)", block, re.M) if int(m[2]) < 0]


def solve(source, matcher, address):
    """Chooses names for one function and writes them into the source, if there are any that fit.
    Returns what happened. It begins with "renamed" only when the source was changed."""
    name, coff, symbol, _ = matcher.found[address]
    table = matcher.slots(address)
    if not table:
        return "instructions differ" if table is None else "nothing to do"
    text = source.read_text(encoding="utf-8")
    start = text.index(f"// FUNCTION: GC471 0x{address:08x}")
    start = text.index("\n", start) + 1
    end = text.index("\n}\n", start) + 3
    body = text[start:end]
    listed = frame(source, symbol)
    declared = locals_of(body)
    found, used = [], {}
    for n, scope, order in declared:
        offsets = [o for m, o in listed if m == n]
        k = used.get(n, 0)
        used[n] = k + 1
        if k >= len(offsets):
            return f"cannot place {n}"
        found.append([n, scope, order, offsets, k])
    # Same name in several scopes: pair by the compiler's outer-to-inner order.
    for n in {f[0] for f in found}:
        group = sorted((f for f in found if f[0] == n), key=lambda f: f[1])
        for f, o in zip(group, sorted(group[0][3])):
            f.append(table.get(o, o))
    scopes = {}
    for n, scope, order, _, _, goal in found:
        scopes.setdefault(scope, []).append((goal, order, n))
    taken, changes = set(), []
    pool = buckets(sorted({w for f in found for w in alternatives(f[0])}))
    reserved = set(re.findall(r"\b\w+\b", body))
    for scope in sorted(scopes):
        items = sorted(scopes[scope])
        best = {(): (0, [])}
        states = [(0, -1, 99999, [])]
        for goal, order, n in items:
            step = {}
            for cost, bucket, last, names in states:
                for rank, w in enumerate(alternatives(n)):
                    b = pool.get(w)
                    if b is None or w in names or (w != n and w in reserved) or (w, scope) in taken:
                        continue
                    if b < bucket or (b == bucket and order > last):
                        continue
                    key = (b, order)
                    price = cost + (0 if w == n else 10 + rank)
                    if key not in step or price < step[key][0]:
                        step[key] = (price, b, order, names + [w])
            states = list(step.values())
            if not states:
                return f"no names fit in scope {scope}: {[i[2] for i in items]}"
        cost, _, _, names = min(states)
        for (goal, order, n), w in zip(items, names):
            if w != n:
                changes.append((n, w, scope, order))
    if not changes:
        return "names already fit, so the difference is elsewhere"
    # Apply inside the scope's own lines only.
    lines = body.splitlines(keepends=True)
    spans = scope_lines(body)
    for n, w, scope, order in sorted(changes, key=lambda c: -len(c[2])):
        first, last = spans[(n, order)]
        inner = [spans[(m, o)] for m, s, o in declared if m == n and o != order and len(s) > len(scope) and
                 s[:len(scope)] == scope]
        pointer = re.search(rf"(\w+) {n} = \(\1\)", lines[first])     # a function to call
        for i in range(first, last + 1):
            if any(a <= i <= b for a, b in inner):
                continue
            code, mark, note = lines[i].partition("//")
            call = "" if i == first or pointer else r"(?!\()"  # the declaration may call a constructor
            parts = re.split(r'("(?:[^"\\\\]|\\\\.)*")', code)      # texts stay as they are
            parts[::2] = [re.sub(rf"(?<![\w.>:]){n}\b{call}", w, p) for p in parts[::2]]
            lines[i] = "".join(parts) + mark + note
    new = text[:start] + "".join(lines) + text[end:]
    source.write_text(new, encoding="utf-8", newline="\n")
    return "renamed " + ", ".join(f"{n}->{w}" for n, w, _, _ in changes)


def scope_lines(body):
    """{(name, order): (first line, last line)} where the declaration is visible."""
    lines, out = body.splitlines(), {}
    order = 0
    for n, scope, o in locals_of(body):
        seen = -1
        for k, line in enumerate(lines[1:], 1):
            m = DECLARE.match(line.split("//")[0])
            if m and not re.match(r"\s*(return|else|delete|new|case)\b", line):
                seen += 1
                if seen == o:
                    break
        indent = len(lines[k]) - len(lines[k].lstrip())
        last = k
        for j in range(k + 1, len(lines)):
            t = lines[j]
            if t.startswith("#"):
                continue
            depth = len(t) - len(t.lstrip())
            if t.strip() and (depth < indent or depth == indent and re.match(r"\s*for \(", lines[k])):
                last = j if depth == indent and t.strip().startswith("}") else j - 1
                break
            last = j
        out[(n, o)] = (k, last)
        order += 1
    return out


def main():
    """Goes through the functions of one file.
    Takes a change back when the function still differs, unless --keep is given."""
    source = SOURCES / sys.argv[1]
    chosen = [int(x, 16) for x in sys.argv[2:] if x != "--keep"]
    m = Matcher(FLAGS, [source])
    for address in sorted(chosen or m.found):
        problems = m.compare(address)[0]
        if not problems or (not chosen and m.slots(address) is None):
            continue
        before = source.read_text(encoding="utf-8")
        what = solve(source, m, address)
        if what.startswith("renamed"):
            check = Matcher(FLAGS, [source])
            left = check.compare(address)[0]
            if left:
                if "--keep" not in sys.argv:       # to look at what is left, or when only a new template address is
                    source.write_text(before, encoding="utf-8", newline="\n")
                what = f"tried, still differs ({left[0]}): {what}"
            else:
                m = check
                what = "MATCH, " + what
        print(f"{address:08x} {m.found[address][0]}: {what}")


if __name__ == "__main__":
    main()
