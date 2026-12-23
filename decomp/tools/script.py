"""The commands of an original screen's script, which a startup function fills in.

    python decomp/tools/script.py 69a3e0 699b60      # name entry
    python decomp/tools/script.py 699000             # trophies. The others are listed in STATE

Runs the startup function in the emulator. A startup function that fills several tables prints them in a row.
Labels and clips are the original's names in the movie, addresses are the functions of each step.
"""
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "decomp/tools"), str(ROOT / "decomp/tests")]
from image import in_text  # noqa: E402
from match import Matcher  # noqa: E402
from test_tables import SIZE, programs  # noqa: E402


def main():
    """Prints the script that each startup function on the command line fills in."""
    m = Matcher()
    original = programs(m)[1]
    names, number = {}, 0
    listed = re.search(r"enum SeqOp\s*\{[^}]*?\bSEQ_[^}]*\}", (ROOT / "decomp/src/task.h").read_text(encoding="utf-8"))[0]
    for name, value in re.findall(r"\bSEQ_(\w+)\s*(?:=\s*(0x[0-9A-Fa-f]+|\d+))?", re.sub(r"//.*", "", listed)):
        number = int(value, 0) if value else number
        names[number] = name
        number += 1
    for x in sys.argv[1:]:
        start = int(x, 16)
        code = m.image.bytes(start, 200)
        table, = struct.unpack_from("<I", code, code.index(b"\xc7\x05") + 2)
        original.run(start)
        print(f"{start:08x} fills {table:08x}")
        for k in range(1000):
            op, call, count, value, time, _, text, more = original.command(table + SIZE * k)
            if text is None or more is None:
                break
            where = m.found.get(call, ("",))[0]
            parts = [f"{call:08x} {where}".strip() if in_text(call) else f"table {call:08x}" if call > 0x700000 else f"{call}" if call else "",
                     f"count {count}" if count else "", f"value {value}" if value else "", f"{time:g} s" if time else "",
                     f'"{text}"' if text else "", f'in "{more}"' if more else ""]
            print(f"  {k:3} {names.get(op, op)} {' '.join(p for p in parts if p)}")


if __name__ == "__main__":
    main()
