"""The movie player of the port (port/anim_*.cpp) against the original's, on every menu movie.

    python decomp/tests/test_movies.py                     # all movies, about a minute
    python decomp/tests/test_movies.py --all      # every label of every movie, 20 minutes
    python decomp/tests/test_movies.py common result       # some of them
    python decomp/tests/test_movies.py --steps 5000        # longer

Both players get the same orders: the labels of the movie in a random order, and the other calls the
game makes (show, move, fade, texts, clips added by their link name). After every step this compares
the triangles that are drawn, with place, picture, part of the picture, colors, blending and mask, the
labels that are told, the calls to a hook, and the frame of every clip.
"""
import argparse
import collections
import copy
import json
import os
import pathlib
import random
import struct
import subprocess
import sys
import time
import zlib
from concurrent.futures import ProcessPoolExecutor

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "decomp/tools"), str(ROOT / "decomp/tests")]
from anim_original import Draw, Fault, Letters, OriginalPlayer  # noqa: E402
from build_tests import OUT, run  # noqa: E402

PROGRAM = OUT / "trace_movie.exe"


def folders():
    """The data folder of 4.71 and the update to 4.74. After them the data of a whole 4.74 game, if paths.json names
    one with GC474_GAME_DIR. Only this test can use that."""
    paths = json.loads((ROOT / "private/paths.json").read_text(encoding="utf-8"))
    whole = [pathlib.Path(paths["GC474_GAME_DIR"]) / "data"] if paths.get("GC474_GAME_DIR") else []
    return [pathlib.Path(paths["GC471_GAME_DIR"]) / "data", pathlib.Path(paths["GC474_DIFF_DIR"]), *whole]


def movies():
    """Every different movie of both versions. Same bytes count once."""
    seen, out = set(), []
    for number, root in enumerate(folders()):
        for rvb in sorted((root / "2d_boost").rglob("*.rvb")):
            mtx = next((m for m in (rvb.with_suffix(".mtx"), folders()[0] / rvb.relative_to(root).with_suffix(".mtx")) if m.exists()), None)
            if mtx is None:
                print(f"   {rvb.name} of 4.7{1 if not number else 4} has no pictures (.mtx), the game cannot load it either")
                continue
            key = zlib.crc32(rvb.read_bytes()), zlib.crc32(mtx.read_bytes())
            if key not in seen:
                seen.add(key)
                out.append((f"{rvb.stem}{'' if not number else ' (4.74)'}", rvb, mtx))
    return out


# ---- what a movie offers
def chunks(data, at, end):
    """The parts of a movie file from `at` to `end`: (tag, start of its fields, start of its inner parts, its end)."""
    while at < end:
        size, fields = struct.unpack_from("<II", data, at + 4)
        yield data[at:at + 4].decode(), at + 12, at + 12 + fields, at + size
        at += size


def texts(data, at, n):
    """The next `n` texts, each up to its zero."""
    out = []
    for _ in range(n):
        stop = data.index(b"\0", at)
        out.append(data[at:stop])
        at = stop + 1
    return out


class Contents:
    """What a movie has, read from the file itself: `labels` with their clips, `links` for clips to add, `clips` as
    {path: symbol} and `fields` as the paths of the text fields.
    By symbol: `kind` is the tag, `inside` what a clip holds, `own` its labels."""

    def __init__(self, data):
        """`data` is the whole .rvb file."""
        self.labels, self.links, self.kind, self.inside, self.own, root = [], [], {}, {}, {}, []
        (_, a, b, end), = chunks(data, 16, len(data))

        def timeline(a, end):
            """What the frames of one clip place, as (symbol, name), and their labels."""
            placed, labels = [], []
            for tag, f, body, stop in chunks(data, a, end):
                if tag != "FRAM":
                    continue
                labels += [x for x in texts(data, f, 1) if x]
                for t, g, h, k in chunks(data, body, stop):
                    if t == "PLC3":
                        symbol, name = texts(data, g, 2)
                        placed.append((symbol, name or symbol))
            return placed, labels
        for tag, a, b, stop in chunks(data, b, end):
            if tag == "PREP":
                n, = struct.unpack_from("<i", data, a)
                pairs = texts(data, a + 4, 2 * n)
                self.labels = list(zip(pairs[::2], pairs[1::2]))
            elif tag == "TIME":
                root, self.own[b""] = timeline(b, stop)
            elif tag == "EXPG":
                self.links = [texts(data, x, 2)[1] for _, x, _, _ in chunks(data, b, stop)]
            elif tag == "DEFN":
                for t, f, g, h in chunks(data, b, stop):
                    name = texts(data, f, 1)[0]
                    self.kind[name] = t
                    if t == "MOVC":
                        (_, _, x, y), = chunks(data, g, h)
                        self.inside[name], self.own[name] = timeline(x, y)
        self.clips, self.fields = {b"": b""}, []

        def walk(placed, path, level):
            """Follows the clips inside of clips, at most eight levels deep and 3000 clips."""
            for symbol, name in dict.fromkeys(placed):
                here = path + b"/" + name if path else name
                if self.kind.get(symbol) == "MOVC" and here not in self.clips and level < 8 and len(self.clips) < 3000:
                    self.clips[here] = symbol
                    walk(self.inside[symbol], here, level + 1)
                elif self.kind.get(symbol) == "EDF3":
                    self.fields.append(here)
        walk(root, b"", 0)
        self.fields = list(dict.fromkeys(self.fields))


SAMPLES = ["PLAYER", "GROOVE", "0123456789", "", "ABC\nDEF", "ＣＯＡＳＴＥＲ", "あいうえお　漢字", "a b c d e f g h i j k l m n o p q r s t u v w x y z", "1", "100%", "ﾃｽﾄ"]


LABELS = 40                            # in one list of --all


def every_label(data, steps, k):
    """The k-th 40 labels of a movie, each at its own clip, and what plays from there on."""
    out = [("step",)] * 3
    for i, (label, path) in list(enumerate(Contents(data).labels))[k * LABELS:(k + 1) * LABELS]:
        out += [("goto", label), ("at", path, label)] + [("step",)] * (steps * 6 if i % 12 == 5 else steps) + [("tree",)]
    return out


def orders(name, data, steps, part=0):
    """The same list every time for the same movie."""
    if isinstance(part, tuple):
        return every_label(data, steps, *part)
    rng, c, out = random.Random(f"{name}{part or ''}"), Contents(data), []
    clips, labels = [k for k in c.clips if k], [x for x, _ in c.labels]

    def play(n):
        """Lets the movie run for `n` steps and then compares all clips."""
        nonlocal steps
        for _ in range(n):
            out.append(("step",))
            steps -= 1
        out.append(("tree",))
    play(3)
    if clips:
        out.append(("hook", rng.choice(clips)))
    for f in c.fields[:200]:
        if rng.random() < .5:
            out.append(("text", f, rng.choice(SAMPLES).encode("cp932")))
    todo = []
    while steps > 0:
        for _ in range(rng.choice([1, 1, 1, 2, 5])):
            r = rng.random()
            if labels and r < .6:
                todo = todo or rng.sample(labels, len(labels))
                out.append(("goto", todo.pop()))
            elif labels and r < .72:
                label, path = rng.choice(c.labels)
                out.append(("at", path, label))
            elif not clips:
                out.append(("goto", b"nothing"))
            elif r < .78:
                clip = rng.choice(clips)
                out.append(("frame", clip, rng.choice(c.own[c.clips[clip]] or [b"nothing"])))
            elif r < .84:
                out.append(("show", rng.choice(clips), rng.choice([0, 1, 1, 1])))
            elif r < .88:
                out.append(("place", rng.choice(clips), rng.choice([1, 1, .5, 2]), rng.choice([1, 1, .25, 3]), rng.choice([0, 360, 100.5]), rng.choice([0, 640, -20.25])))
            elif r < .92:
                out.append(("fade", rng.choice(clips), rng.choice([0, 1, .5, .3])))
            elif r < .93:
                out.append(("number", rng.choice([0, 1, 2, 3, 10, 57, 100000, -1])))
            elif r < .94:
                name = rng.choice(clips + c.fields)
                parts = name.split(b"/")
                cut = rng.randrange(len(parts) + 1)
                out.append(("find", b"/".join(parts[:cut]), rng.choice([b"/".join(parts[cut:]), b"/" + b"/".join(parts[cut:]), b"", b"/", b"..", b"../" + parts[-1],
                                                                   name, b"/" + name, parts[-1] + b"x", parts[-1][:-1], b"/".join(parts[max(0, cut - 1):])])))
            elif r < .96 and c.fields:
                out.append(("text", rng.choice(c.fields), rng.choice(SAMPLES).encode("cp932")))
            elif c.links:
                out.append(("attach", rng.choice(c.links), rng.randrange(1, 60), rng.choice(clips)))
        play(rng.choice([1, 1, 2, 5, 20, 45]))
    if not part:                                # up from every level, and further up than there is anything
        for clip in [b"", *clips]:
            out += [("find", clip, up) for up in (b"..", b"../..", b"../../..", b"../", b"..//x", b"../" + clip, b"../../" + clip)]
    if not part:                                # the bars beside the lists, moved like 005C1E60 does it
        for bar in [k for k in clips if k.endswith(b"/imc_scr_bar")]:
            box = bar.rpartition(b"/")[0]
            for chosen in (0, 1, 7, 12):
                out.append(("at", box, b"jf_scr_on"))
                out.append(("place", bar, 1, 1, 0, chosen / 12 * 370))
                play(2)
            out.append(("at", box, b"jf_scr_off"))
            play(2)
    return out


def spoiled(data):
    """The movie with one place moved by three pixels, to see that the test notices."""
    out, at = bytearray(data), [m for m in range(len(data) - 48) if data[m:m + 4] == b"TRN2"]
    for m in at:
        if struct.unpack_from("<I", data, m + 36)[0] & 16:
            struct.pack_into("<f", out, m + 28, struct.unpack_from("<f", data, m + 28)[0] + 3)
    return bytes(out)


# ---- the port
def port(rvb, mtx, todo):
    """Gives the orders to our player. Returns what trace_movie.exe wrote."""
    lines = []
    for o in todo:
        lines.append(" ".join("x" + x.hex() if isinstance(x, bytes) else str(x) for x in o))
    done = subprocess.run([str(PROGRAM), str(rvb), str(mtx), str(folders()[0] / "font")], input="\n".join(lines).encode() + b"\n", capture_output=True)
    if done.returncode:
        raise Fault("the port: " + done.stderr.decode(errors="replace").strip())
    return done.stdout


class Answers:
    """Reads what trace_movie.cpp wrote, one order at a time."""
    BLENDS = {0: "tex", 1: "tex_mask", 2: "tex_a", 3: "tex_mask_a", 4: "mask_tec"}

    def __init__(self, data):
        """`data` is the output of trace_movie.exe. `pages` collects the textures with letters."""
        self.data, self.at, self.pages = data, 0, {}

    def ints(self, n):
        """The next `n` numbers as a tuple, or the number itself for one."""
        v = struct.unpack_from(f"<{n}i", self.data, self.at)
        self.at += 4 * n
        return v if n > 1 else v[0]

    def text(self):
        """The next text."""
        n = self.ints(1)
        self.at += n
        return self.data[self.at - n:self.at]

    def next(self):
        """The answer to the next order, with the same keys as compare() makes them for the original."""
        a = {"draws": [], "labels": [], "hooks": [], "tree": [], "found": [], "answer": None}
        while True:
            what = self.data[self.at:self.at + 1]
            self.at += 1
            if what == b".":
                return a
            if what == b"A":
                a["answer"] = self.ints(1)
            elif what == b"F":
                a["found"].append((self.text(), self.ints(1)))
            elif what == b"L":
                a["labels"].append((self.text(), self.text()))
            elif what == b"T":
                level, depth = self.ints(2)
                a["tree"].append((level, depth, self.text(), *self.ints(3)))
            elif what == b"H":
                kind = self.data[self.at:self.at + 1].decode()
                self.at += 1
                name = self.text()
                a["hooks"].append((kind, name, struct.unpack_from("<8f", self.data, self.at)))
                self.at += 32
            elif what == b"C":
                target, flags, color = self.ints(3)
                a["draws"].append(("clear", bool(target), flags, color))
            elif what in (b"D", b"G"):
                n, shader, target, on, source, dest, smaller, larger, _, _, w, h, key = self.ints(13)
                raw = np.frombuffer(self.data, np.uint8, 28 * n, self.at).reshape(n, 28)
                self.at += 28 * n
                f = raw[:, :16].copy().view("<f4").astype(float)
                tint, mul, add = raw[:, 16:].copy().view("<u4").T
                picture = (w, h, key & 0xFFFFFFFF)
                if what == b"G":
                    number, dots = self.ints(1), self.text()
                    if dots:
                        self.pages[number] = Letters(np.frombuffer(dots, np.uint8).reshape(h, w))
                    picture = self.pages[number]
                # The port puts shapes with different colors into one call.
                cut = np.flatnonzero((np.diff(mul.astype(np.int64)) != 0) | (np.diff(add.astype(np.int64)) != 0)) + 1
                for i, j in zip([0, *cut], [*cut, n]):
                    a["draws"].append(Draw(f[i:j, :2] - .5, f[i:j, 2:], tint[i:j], int(mul[i]), int(add[i]), self.BLENDS[shader],
                                           (source, dest) if on else None, smaller, larger, bool(target), picture))
            else:
                raise Fault(f"unknown answer {what} at {self.at}")


# ---- comparing
FLAT = (1, 1, zlib.crc32(b"\xff" * 4))


def flat(draws):
    """All triangles of a step in order, without empty ones: numbers, and the things that must be the same."""
    numbers, same = [], []
    for d in draws:
        if isinstance(d, tuple):
            numbers.append(np.zeros((1, 3, 4)))
            same.append([d])
            continue
        picture = None if d.picture == FLAT else d.picture
        xy, uv = d.xy.reshape(-1, 3, 2), d.uv.reshape(-1, 3, 2)
        tint = d.tint.reshape(-1, 3)
        if isinstance(picture, Letters):
            got = letters(xy, uv, picture, tint)
            numbers += [np.array(x[0]).reshape(1, 2, 4).repeat(2, 1)[:, :3] for x in got]
            same += [[("letter", x[1], x[2], d.mul, d.add, d.blend, d.mask, d.smaller, d.larger, d.technique)] for x in got]
            continue
        a, b = xy[:, 1] - xy[:, 0], xy[:, 2] - xy[:, 0]
        full = np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]) > 1e-6
        key = (picture, d.mul, d.add, d.blend, d.mask, (d.smaller, d.larger) if picture else None, d.technique.replace("notex_", "").replace("notex", "tex"))
        numbers.append(np.concatenate([xy, uv if picture else uv * 0], 2)[full])
        same.append([key + tuple(int(x) for x in t) for t in tint[full]])     # the color of each corner
    return (np.concatenate(numbers) if numbers else np.zeros((0, 3, 4))), [x for s in same for x in s]


def letters(xy, uv, picture, tint):
    """The letters among the triangles: the places of its first and last dot, a checksum of the dots, and its colors.
    Letters without a dot are left out."""
    out = []
    h, w = picture.pixels.shape[:2]
    a, b = xy[:, 1] - xy[:, 0], xy[:, 2] - xy[:, 0]
    full = np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]) > 1e-6
    xy, uv, tint = xy[full], uv[full], tint[full]
    for k in range(0, len(xy) - 1, 2):
        corner = np.concatenate([xy[k:k + 2].reshape(-1, 2), uv[k:k + 2].reshape(-1, 2) * (w, h)], 1)
        low, high = corner.min(0), corner.max(0)
        u0, v0, u1, v1 = (int(round(x)) for x in (low[2], low[3], high[2], high[3]))
        part = picture.pixels[v0:v1, u0:u1]
        rows, columns = np.flatnonzero(part.any(1)), np.flatnonzero(part.any(0))
        if not len(rows):
            continue
        # Where the first and last dot of the letter lie on the canvas.
        spots = [(columns[0] + u0, rows[0] + v0), (columns[-1] + 1 + u0, rows[-1] + 1 + v0)]
        frame = np.linalg.lstsq(np.column_stack([corner[:, 2:], np.ones(6)]), corner[:, :2], rcond=None)[0]
        place = np.column_stack([np.array(spots, float), np.ones(2)]) @ frame
        out.append((np.concatenate([place, np.zeros((2, 2))], 1), zlib.crc32(part[rows[0]:rows[-1] + 1, columns[0]:columns[-1] + 1].tobytes()),
                    tuple(sorted({(bool(v > corner[:, 3].mean()), int(t)) for v, t in zip(corner[:, 3], tint[k:k + 2].ravel())}))))
    return out


def differs(theirs, mine, order, close):
    """Why two answers are not the same, or None."""
    if order[0] == "tree":
        if theirs["tree"] != mine["tree"]:
            k = next((i for i, (a, b) in enumerate(zip(theirs["tree"], mine["tree"])) if a != b), min(len(theirs["tree"]), len(mine["tree"])))
            return "tree", f"clip {k}: original {theirs['tree'][k:k + 1]}, port {mine['tree'][k:k + 1]}"
        return None
    if order[0] == "find" and theirs["found"] != mine["found"]:
        return "find", f"original {theirs['found']}, port {mine['found']}"
    if order[0] != "step":
        return None if bool(theirs["answer"]) == bool(mine["answer"]) else ("answer", f"original {theirs['answer']}, port {mine['answer']}")
    if theirs["labels"] != mine["labels"]:
        return "labels", f"original {theirs['labels'][:4]}, port {mine['labels'][:4]}"
    if [h[:2] for h in theirs["hooks"]] != [h[:2] for h in mine["hooks"]]:
        return "hooks", f"original {theirs['hooks'][:2]}, port {mine['hooks'][:2]}"
    for a, b in zip(theirs["hooks"], mine["hooks"]):
        if np.abs(np.subtract(a[2], b[2])).max() > close * 5:
            return "hook place", f"{a} {b}"
    (n, s), (m, t) = flat(theirs["draws"]), flat(mine["draws"])
    if len(n) != len(m):
        k = next((i for i, (a, b) in enumerate(zip(s, t)) if a != b), min(len(s), len(t)))
        return "count", f"original {len(n)} triangles, port {len(m)}, first other one is {k}: {s[k:k + 1]}, {t[k:k + 1]}"
    for k, (a, b) in enumerate(zip(s, t)):
        if a != b:
            return "look", f"triangle {k} of {len(s)}: original {a}, port {b}"
    if len(n):
        off = np.abs(n - m)
        off[:, :, 2:] *= 50                     # parts of the picture
        if off.max() > close:
            k = int(off.max((1, 2)).argmax())
            return "place", f"triangle {k}, off by {off.max():.4f}: original {n[k].round(4).tolist()}, port {m[k].round(4).tolist()}"
    return None


def compare(job):
    """Plays one list of orders in both players. Stops after `show` differences.
    Returns a name, what was counted, number and first example of each kind of difference, and the seconds it took."""
    name, rvb, mtx, steps, close, show, part = job
    spoil = part == "spoiled"
    part = 0 if spoil else part
    started = time.time()
    count = collections.Counter()
    faults, first = collections.Counter(), {}
    try:
        data = rvb.read_bytes()
        todo = orders(name, data, steps, part)
        copy = OUT / f"movie32/{rvb.stem}.rvb"
        if spoil:
            copy.write_bytes(spoiled(data))
        mine = Answers(port(copy if spoil else rvb, mtx, todo))
        player = OriginalPlayer(folders()[0] / "font")
        movie = player.load("movie", data, mtx.read_bytes())
        for k, order in enumerate(todo):
            theirs = {"draws": [], "labels": [], "hooks": [], "tree": [], "found": [], "answer": None}
            if order[0] == "step":
                player.draw(movie)
                theirs.update(draws=player.draws, labels=player.labels, hooks=player.hooks)
                count["steps"] += 1
                count["triangles"] += sum(len(d.xy) // 3 for d in player.draws if not isinstance(d, tuple))
                count["labels"] += len(player.labels)
            elif order[0] == "tree":
                theirs["tree"] = player.tree(movie)
                count["clips"] += len(theirs["tree"])
            else:
                theirs["answer"] = player.order(movie, *order)
                theirs["found"] = player.found
                count["calls"] += 1
            why = differs(theirs, mine.next(), order, close)
            if why:
                faults[why[0]] += 1
                first.setdefault(why[0], f"order {k} {order}: {why[1]}")
                if sum(faults.values()) >= show:
                    break
    except Exception as e:
        faults["failed"] += 1
        first["failed"] = f"{type(e).__name__} {e}"
    if faults.get("failed") is None and player.unknown:
        faults["mask"] = len(player.unknown)
        first["mask"] = str(sorted(player.unknown)[:3])
    return f"{name}, list {part}", count, faults, first, time.time() - started


def corners(movie, close):
    """Another color in each corner of a drawn triangle, one at a time: (how many, how many differs() did not see)."""
    tried = blind = 0
    todo = orders(movie[0], movie[1].read_bytes(), 30, 0)
    steps = Answers(port(movie[1], movie[2], todo))
    for order in todo:
        good = steps.next()
        for d, draw in enumerate(good["draws"]):
            if isinstance(draw, tuple) or isinstance(draw.picture, Letters) or tried >= 60:
                continue
            for k in range(min(len(draw.tint), 6)):
                bad = copy.deepcopy(good)
                bad["draws"][d].tint = draw.tint.copy()
                bad["draws"][d].tint[k] ^= 0xFF000000
                if flat(good["draws"])[0].shape[0]:
                    tried += 1
                    blind += differs(good, bad, ("step",), close) is None
    return tried, blind


def build():
    """Compiles our player with the program that takes the orders."""
    (OUT / "movie32").mkdir(parents=True, exist_ok=True)
    run("32", f'cl /nologo /std:c++20 /O2 /MD /EHsc /utf-8 /W3 /wd4100 /MP "{ROOT}\\decomp\\tests\\trace_movie.cpp" "{ROOT}\\port\\anim_movie.cpp" '
              f'"{ROOT}\\port\\anim_draw.cpp" /Fo:movie32\\ /Fe:trace_movie.exe /link d3dcompiler.lib gdi32.lib user32.lib')


def main():
    """Proves that both players draw the same for every movie.
    Returns 1 when one differs or a control notices nothing, else 0."""
    arguments = argparse.ArgumentParser()
    arguments.add_argument("names", nargs="*")
    arguments.add_argument("--steps", type=int, default=170, help="in each part")
    arguments.add_argument("--parts", type=int, default=2, help="so many different lists of orders for each movie, side by side")
    arguments.add_argument("--close", type=float, default=.02, help="pixels of the canvas")
    arguments.add_argument("--show", type=int, default=20, help="stop a movie after so many differences")
    arguments.add_argument("--all", action="store_true", help="every label of every movie, 20 minutes")
    o = arguments.parse_args()
    build()
    found = [m for m in movies() if not o.names or m[0] in o.names]
    todo = [(*m, o.steps, o.close, o.show, part) for m in found for part in range(o.parts)]
    if o.all:
        todo = [(*m, 24, o.close, o.show, (k,)) for m in found for k in range(-(-len(Contents(m[1].read_bytes()).labels) // LABELS) or 1)]
    control = [(*m, 150, o.close, 5, "spoiled") for m in found if 20000 < m[1].stat().st_size < 400000][:12]
    todo.sort(key=lambda m: -m[1].stat().st_size)       # the long ones first, so that none is left at the end
    total, bad, kinds = collections.Counter(), 0, collections.Counter()
    with ProcessPoolExecutor(max(1, (os.cpu_count() or 1) - 3)) as pool:
        for name, count, faults, first, seconds in pool.map(compare, todo):
            total.update(count)
            kinds.update(faults.keys())
            bad += bool(faults)
            if faults:
                print(f"{name}: {dict(faults)}")
                for kind, text in first.items():
                    print(f"   {kind}: {text[:600]}")
    # Spoiled movies: a difference has to show, and it must not be the test itself that fails. Some draw nothing at all.
    with ProcessPoolExecutor(6) as pool:
        tried = list(pool.map(compare, control))
    empty = [r[0] for r in tried if not r[2] and not r[1]["triangles"]]
    unseen = [r[0] for r in tried if not r[2] and r[1]["triangles"] or "failed" in r[2]]
    seen = len(tried) - len(empty) - len(unseen)
    print(f"{len(control)} spoiled movies: {seen} noticed, {unseen or 'none'} missed, {empty or 'none'} without a picture, which say nothing")
    colors, blind = map(sum, zip(*[corners(m, o.close) for m in sorted(found, key=lambda m: m[1].stat().st_size)[-5:]]))
    print(f"another color in one corner of a triangle: {colors} tried, {blind} not noticed")
    unseen += [""] * (blind or not colors or seen < min(6, len(control)))
    print(f"{len(found)} movies, " + ", ".join(f"{v} {k}" for k, v in total.items()) + f": {bad} of {len(todo)} lists differ {dict(kinds) or ''}")
    return int(bool(bad or unseen))


if __name__ == "__main__":
    raise SystemExit(main())
