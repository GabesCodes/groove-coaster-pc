"""How VC++ 2008 /Od places locals: 16 buckets by a hash of the name.

Inside one scope, variables are placed bucket by bucket, nearest the frame
pointer first. In the same bucket the later declaration comes first. Inner
scopes follow outer ones.

    python decomp/tools/slots.py time range result        # show buckets
    python decomp/tools/slots.py "limits@4 range|span@3 result|grade@2 time@1"
        # one word per place, nearest EBP first, @ gives declaration order
"""
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from capstone import CS_ARCH_X86, CS_MODE_32, Cs  # noqa: E402

from match import FLAGS, OUT, Obj, compile_all  # noqa: E402

FILL = """i j k n t time result start end from to late early length percent rate count index value diff delta
limit range flag note hold last base ret pos size max min x y z a b c d e f g h m o p q r s u v w item stage lanes
step band bonus cover spare covered cool floored distance player data info list num id type kind mode work ptr""".split()


def order(names):
    """The names as the compiler places them when they are declared in this order, nearest the frame pointer first."""
    OUT.mkdir(parents=True, exist_ok=True)
    source = OUT / "slots.cpp"
    source.write_text("int F(int*source_){" + "".join(f"int {n}=source_[{1000 + k}];" for k, n in enumerate(names))
                      + "return " + "+".join(names) + ";}")
    ((_, path),), _ = compile_all(FLAGS, [source])
    coff = Obj(path)
    slot, last = {}, None
    for i in Cs(CS_ARCH_X86, CS_MODE_32).disasm(coff.code(next(iter(coff.functions)))[0], 0):
        m = re.search(r"\[e\w\w \+ (0x\w+)\]", i.op_str)
        if m and int(m[1], 16) >= 4000:
            last = (int(m[1], 16) - 4000) // 4
        elif last is not None and "[ebp - " in i.op_str:
            slot[names[last]] = int(re.search(r"- (\w+)\]", i.op_str)[1], 0)
            last = None
    return sorted(slot, key=slot.get)


def buckets(names):
    """{name: number of its bucket}, counted from the frame pointer. Only buckets that hold a name count."""
    pool = list(dict.fromkeys([*names, *FILL]))
    one, two = order(pool), order(pool[::-1])
    place = {n: k for k, n in enumerate(two)}
    out, bucket = {one[0]: 0}, 0
    for a, b in zip(one, one[1:]):
        bucket += place[a] < place[b]      # still in order after reversing: different bucket
        out[b] = bucket
    return out


def main():
    """Prints the bucket of each name, or the combinations of names that fit the given places."""
    words = []
    for w in " ".join(sys.argv[1:]).split():
        names, _, turn = w.partition("@")
        words.append((names.split("|"), int(turn or 0)))
    table = buckets([n for names, _ in words for n in names])
    if all(len(names) == 1 for names, _ in words):
        print("  ".join(f"{names[0]}:{table[names[0]]}" for names, _ in words))
        return
    turns = [t for _, t in words]
    fits = [[]]
    for k, (names, turn) in enumerate(words):
        fits = [f + [n] for f in fits for n in names if n not in f and (
            not f or table[f[-1]] < table[n] or table[f[-1]] == table[n] and turns[k - 1] > turn)][:4000]
    print(len(fits), "fit")
    for c in fits[::max(1, len(fits) // 14)]:
        print(" ", " ".join(c))


if __name__ == "__main__":
    main()
