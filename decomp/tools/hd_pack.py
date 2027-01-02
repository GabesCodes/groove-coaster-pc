"""Makes a pack of HD pictures for the PC edition from prepared artwork.

    python decomp/tools/hd_pack.py <artwork> <pack>
    python decomp/tools/hd_pack.py <artwork> <pack> --only jackets navigators
    python decomp/tools/hd_pack.py <artwork> <pack> --report coverage.csv
    python decomp/tools/hd_pack.py <artwork> <pack> --switch <folder>     # also covers for the optional Switch songs

`<artwork>` has the six prepared collections: `remaster/pack` (jackets), `typography/pack`, `navigators/pack`,
`avatars/pack`, those that `menu-graphics-pc19.json` names (menus), and `titles/pack` (titles of the player). Artwork from before
there were titles, and with the shorter list `menu-graphics-combined.json`, makes a pack without what it does not have, and says so.
`<pack>` becomes the folder `HD` that is put beside `Play.exe`. The artwork is only read, and its files are copied as they are. Needs the folders of the game, like the tests: every picture is compared with the file of the
game that it replaces, and one that does not belong to it is left out and named.

With `--switch` and the folder with the Switch songs, the pictures of `switch/pack` come along: jackets by its `index.tsv`, and
lettering, navigators, their heads and avatars by its `pictures.tsv`. The game itself uses the covers in full size of that folder,
`HD/jackets` in it, wherever the pack has none. The marks are those of the files in the folder, so a pack fits to folders with the same sheets.

A pack has a folder for each category, each with an `index.tsv`. Its first line is `gc-hd`, the version, and the name
of the category, with tabs between them. Each other line is a picture that takes the place of a rectangle of a file of
the game:

    file of the game, its mark, left, top, width and height of the rectangle in it,
    picture, its width and height, `smooth` or `nearest`, name

The mark tells the picture of the game by its content, `512x256-06f6742f`: width, height, and the CRC-32 of every fourth
row, from the second one on, blue first. No two different pictures in the folders of the originals may have the same one,
and this tool looks after that. A few files are the same picture under two names. The name is empty, or tells which one it
is of several for the same rectangle, such as `e0m1` for a navigator's eyes and mouth.

The category `menus` is also about pictures inside the movies of the menus. There the file is `data/2d_boost/common_eng.mtx#7`
with the number of the picture, from 0 on, the rectangle is all of it, and the mark counts every row and not each fourth. In
this category the name is that of a group: its pictures are shown together or not at all, like the frames of a small animation.
The category `titles` replaces whole files of `data/2d_boost/title`. See `docs/guide/port.md`.
"""
import argparse
import collections
import csv
import hashlib
import json
import pathlib
import re
import shutil
import struct
import sys
import zlib

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tests"))
from build_tests import game_data  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2]
VERSION = 1
SOURCES = {"jackets": "remaster/pack", "typography": "typography/pack", "navigators": "navigators/pack", "avatars": "avatars/pack",
           "menus": ".", "titles": "titles"}
MENUS = ("menu-graphics-pc19.json", "menu-graphics-combined.json")     # name every selected picture of the menus. The first one that is there counts
TITLES = "pack/manifest.json"
JACKET = (1, 1, 196, 196)               # PART_JACKET of selectmusic.h
SWITCH_MOST = {"jackets": 8, "navigators": 6, "avatars": 8, "menus": 8}  # how far a Switch picture may be from its place, see unlike(). Lettering has same_letters()


class Game:
    """The files of the game, found as in `port/flow/files.cpp`."""

    def __init__(self, switch=None):
        """Reads the list of the 4.74 songs. `switch` is the folder with the Switch songs."""
        self.switch = switch
        env = game_data()
        self.installed = pathlib.Path(env["GC471_GAME_DIR"]) / "data"
        self.update = pathlib.Path(env["GC474_DIFF_DIR"]) if env.get("GC474_DIFF_DIR") else None
        text = (ROOT / "port/index474.inc").read_text(encoding="latin-1")
        self.listed = {m[3]: (m[1], m[2]) for m in re.finditer(r'"([DUBA])([0-9a-f]{40})(.*?)",', text)}
        self.kept = {}

    def path(self, name):
        """Where a file is, or None. Songs come from the list of 4.74 first, everything else from the 4.71 data."""
        def from_list():
            """The file in the list of the 4.74 songs."""
            if name.lower() in self.listed:
                kind, sha1 = self.listed[name.lower()]
                misspelled = self.installed / "2d_boost/avater" / pathlib.Path(name).name
                for place in {"D": [self.installed / name], "U": [self.update / name] if self.update else [], "A": [misspelled]}.get(
                        kind, [self.installed / name, *([self.update / name] if self.update else [])]):
                    if place.exists() and hashlib.sha1(place.read_bytes()).hexdigest() == sha1:
                        return place
            return None
        plain = self.installed / name
        if re.search(r"/(\d{4}_)?ww_", name):                         # no file or folder of the game begins like that
            return self.switch / name if self.switch and (self.switch / name).exists() else None
        if name.startswith(("stage/", "model/")):
            return from_list() or (plain if plain.exists() else None)
        return plain if plain.exists() else from_list()

    def picture(self, name):
        """Mark of a DDS file and its pixels as RGBA, or None."""
        if name not in self.kept:
            found = self.path(name)
            pixels = found and sheet(found.read_bytes())
            if pixels is None:
                return None
            self.kept = {name: (mark(pixels), pixels)}                 # one is enough, they come in order
        return self.kept[name]


def sheet(data):
    """The pixels of a DDS file as RGBA, only its largest level, or None."""
    if data[:4] != b"DDS " or struct.unpack_from("<I", data, 88)[0] != 32:
        return None
    height, width = struct.unpack_from("<II", data, 12)
    pixels = np.frombuffer(data, np.uint8, width * height * 4, 128).reshape(height, width, 4)
    return pixels[:, :, [2, 1, 0, 3]] if struct.unpack_from("<I", data, 92)[0] == 0xFF0000 else pixels     # blue first


def mark(pixels):
    """How the game's program knows a picture, see above."""
    height, width = pixels.shape[:2]
    return f"{width}x{height}-{zlib.crc32(pixels[1::4, :, [2, 1, 0, 3]].tobytes()):08x}"


def whole_mark(pixels):
    """The mark of a picture inside a movie: of every row."""
    height, width = pixels.shape[:2]
    return f"{width}x{height}-{zlib.crc32(pixels[:, :, [2, 1, 0, 3]].tobytes()):08x}"


def movie_pictures(data):
    """The pictures of an `.mtx` file as RGBA, in their order. The same as readImages() in `port/anim_movie.cpp`."""
    if data[:4] != b"MTX\0":
        raise ValueError("no MTX file")
    count, = struct.unpack_from("<I", data, 16)
    at, out = 32 + 16 * count, []
    for size, in (struct.unpack_from("<I", data, 32 + 16 * k) for k in range(count)):
        height, width = struct.unpack_from("<II", data, at + 12)
        if struct.unpack_from("<5I", data, at + 88) != (32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000) or size < 128 + width * height * 4:
            raise ValueError("another kind of picture")
        out.append(np.frombuffer(data, np.uint8, width * height * 4, at + 128).reshape(height, width, 4)[:, :, [2, 1, 0, 3]])
        at += size
    return out


def rows(path):
    """The lines of a headerless table."""
    return [line.split("\t") for line in path.read_text(encoding="utf-8").splitlines() if line]


def digest(pixels):
    """SHA-256 of pixels."""
    return hashlib.sha256(np.ascontiguousarray(pixels).tobytes()).hexdigest()


def size_of(path):
    """Width and height of a PNG file."""
    head = path.read_bytes()[:24] if path.stat().st_size < 1 << 16 else open(path, "rb").read(24)
    if head[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"{path.name} is no PNG file")
    return struct.unpack(">II", head[16:24])


def unlike(small, path):
    """How far a picture is from what it replaces: both seen as over grey, the large one shrunk. 0 to 255."""
    from PIL import Image
    with Image.open(path) as picture:
        large = np.asarray(picture.convert("RGBA")).astype(np.float32)
    h, w = small.shape[:2]

    def seen(pixels):
        """The colors as strong as they are seen."""
        return np.concatenate((pixels[:, :, :3] * (pixels[:, :, 3:] / 255), pixels[:, :, 3:]), 2)
    if large.shape[1] % w or large.shape[0] % h:
        with Image.open(path) as picture:
            large = seen(np.asarray(picture.convert("RGBA").resize((w, h), Image.BOX)).astype(np.float32))
    else:
        a, b = large.shape[0] // h, large.shape[1] // w
        large = seen(large).reshape(h, a, w, b, 4).mean((1, 3))
    small = seen(small.astype(np.float32))
    return float(np.abs(small.astype(np.float32) - large).mean())


def same_letters(small, path):
    """How much the letters of a line lie where they are in the game's file, 0 to 1. Their edges may be wider or softer, so only what
    is not white counts."""
    from PIL import Image
    h, w = small.shape[:2]
    with Image.open(path) as picture:
        large = np.asarray(picture.convert("RGBA").resize((w, h), Image.BOX))
    a, b = ((255 - p[:, :, 1].astype(np.float32)) * p[:, :, 3] for p in (small, large))
    return float((a * b).sum() / max(np.linalg.norm(a) * np.linalg.norm(b), 1))


class Maker:
    """Collects the lines and the files of a pack."""

    def __init__(self, game, artwork, out):
        """Collects for a folder, from artwork that fits a game."""
        self.game, self.artwork, self.out = game, artwork, out
        self.report, self.lines, self.files = [], collections.defaultdict(list), {}

    def add(self, category, what, source, rect, png, method, name="", check=None, file=None):
        """Adds a picture after check(pixels of the file of the game) has said that it belongs there. `file` is where it is, if not at `png`."""
        file = file or self.artwork / SOURCES[category] / png
        found = self.game.picture(source)
        why = ""
        if not found:
            why = "the game has no such file"
        elif not file.exists():
            why = "no picture"
        elif found[1].shape[0] & (found[1].shape[0] - 1) or found[1].shape[1] & (found[1].shape[1] - 1):
            why = "the game stretches that file"
        elif check and not check(found[1]):
            why = "made for another version of that file"
        if not why:
            width, height = size_of(file)
            self.lines[category].append(("data/" + source, found[0], *rect, png, width, height,
                                         "nearest" if method in ("nearest", "pixel") else "smooth", name))
            self.files[category, png] = file
        self.report.append((category, what, source, png, method, why))
        return not why

    def unique(self):
        """Names two different files of the game with the same mark, or None. Looks at every file that a pack could be about."""
        seen = {}
        for folder in ("stage/2d", "stage/2d/eng", "2d_boost"):
            for root in filter(None, (self.game.installed, self.game.update)):
                for path in (root / folder).rglob("*.dds"):
                    data = path.read_bytes()
                    if len(data) < 128 or struct.unpack_from("<I", data, 88)[0] != 32:
                        continue
                    height, width = struct.unpack_from("<II", data, 12)
                    pixels = np.frombuffer(data, np.uint8, width * height * 4, 128).reshape(height, width, 4)
                    pixels = pixels[:, :, [2, 1, 0, 3]] if struct.unpack_from("<I", data, 92)[0] == 0xFF0000 else pixels
                    whole = hashlib.sha1(pixels.tobytes()).digest()
                    if seen.setdefault(mark(pixels), (whole, path))[0] != whole:
                        return path, seen[mark(pixels)][1]
        self.looked = len(seen)
        return None

    def write(self, only):
        """Writes the folders of the categories. What was there before goes."""
        for category in only:
            folder = self.out / category
            if folder.exists():
                if not (folder / "index.tsv").exists():
                    raise SystemExit(f"{folder} is no category of a pack, so it is left alone")
                shutil.rmtree(folder)
            folder.mkdir(parents=True)
            for (kind, png), file in self.files.items():
                if kind == category:
                    (folder / png).parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(file, folder / png)
            text = "\n".join("\t".join(map(str, line)) for line in [("gc-hd", VERSION, category), *self.lines[category]])
            (folder / "index.tsv").write_text(text + "\n", encoding="utf-8", newline="\n")


def songs(make, only):
    """Jackets and lettering: both are parts of the menu sheets of the songs."""
    lettering = json.loads((make.artwork / SOURCES["typography"] / "manifest.json").read_text(encoding="utf-8"))
    jackets = json.loads((make.artwork / SOURCES["jackets"] / "manifest.json").read_text(encoding="utf-8"))["byArt"]

    def jacket_of(pixels, key):
        """Whether a sheet has the very jacket from which the picture was made. The artwork keeps it in `original`."""
        from PIL import Image
        file = make.artwork / "original" / f"{key}.png"
        x, y, w, h = JACKET
        if key not in jackets or not file.exists() or hashlib.sha256(file.read_bytes()).hexdigest() != jackets[key]["arcade_sha256"]:
            return False
        with Image.open(file) as picture:
            return np.array_equal(np.asarray(picture.convert("RGB")), pixels[y:y + h, x:x + w, :3])
    keys = {int(i): key for i, key, _ in rows(make.artwork / SOURCES["jackets"] / "index.tsv")}
    for track in lettering["tracks"]:
        # The PC edition runs with the English menus, so it opens the English sheet if there is one.
        names = [n for n in (f"stage/2d/eng/{track['sheet']}", f"stage/2d/{track['sheet']}") if make.game.path(n)]
        for source in names:
            what = f"song {track['id']}"
            if "jackets" in only:
                key = keys.get(track["id"])
                make.add("jackets", what, source, JACKET, f"art/{key}.png", "smooth", "", lambda p, k=key: jacket_of(p, k))
            if "typography" in only:
                for field, picture in track["fields"].items():
                    left, top, right, bottom = lettering["rectsLTRB"][field]
                    make.add("typography", f"{what} {field}", source, (left, top, right - left, bottom - top), picture["path"], "smooth", "",
                             lambda p, t=track: digest(p) == t["sheetPixelsSha256"])


def switch_songs(make, only):
    """Pictures for the optional Switch songs. Their artwork names the file and the place of each, and has to look like what is there."""
    folder = make.artwork / "switch/pack"
    lines = [("jackets", source, *JACKET, png, "smooth", "") for source, png in rows(folder / "index.tsv")]
    if (folder / "pictures.tsv").is_file():
        lines += rows(folder / "pictures.tsv")
    for category, source, x, y, w, h, png, method, name in lines:
        if category not in only:
            continue
        x, y, w, h = map(int, (x, y, w, h))
        file, most = folder / png, SWITCH_MOST.get(category)
        # The file of the game has no face where a navigator's moves, so the figure is compared without it, and a face not at all.
        moves = [tuple(map(int, line[2:6])) for line in lines if line[1] == source and line[8]] if category == "navigators" else []

        def same(pixels, box=(x, y, w, h), file=file, most=most, face=moves[:1], name=name):
            """Whether the picture looks like the place in the file of the game."""
            if name:
                return True
            left, top, width, height = box
            part = pixels[top:top + height, left:left + width].copy()
            if part.shape[:2] != (height, width):
                return False
            for u, v, across, down in face:
                from PIL import Image
                with Image.open(file) as picture:
                    part[v:v + down, u:u + across] = np.asarray(picture.convert("RGBA").resize((width, height), Image.BOX))[v:v + down, u:u + across]
            return unlike(part, file) < most if most else same_letters(part, file) > .5
        make.add(category, f"switch {pathlib.PurePosixPath(source).name} {png}", source, (x, y, w, h),
                 f"switch/{png.split('/', 1)[1]}", method, name, same, file)


def navigators(make):
    """Navigators: the figure, and the face for each pair of eyes and mouth."""
    pack = json.loads((make.artwork / SOURCES["navigators"] / "manifest.json").read_text(encoding="utf-8"))
    scale = pack["scale"]
    for n in pack["navigators"]:
        source = f"2d_boost/navigator/{n['key']}/base.dds"
        width, height = (v // scale for v in n["canvas_px"])
        base = make.artwork / SOURCES["navigators"] / n["key"] / "base.png"

        def same(pixels, n=n, base=base, size=(height, width)):
            """The figure without its face, which the file of the game does not have, looks the same."""
            if pixels.shape[:2] != size:
                return False
            pixels = pixels.copy()
            if n["patch_xywh"]:
                from PIL import Image
                x, y, w, h = (v // scale for v in n["patch_xywh"])
                with Image.open(base) as picture:
                    pixels[y:y + h, x:x + w] = np.asarray(picture.convert("RGBA").resize((width, height), Image.BOX))[y:y + h, x:x + w]
            return unlike(pixels, base) < 6
        if make.add("navigators", n["key"], source, (0, 0, width, height), f"{n['key']}/base.png", n["method"], "", same) and n["poses"]:
            x, y, w, h = (v // scale for v in n["patch_xywh"])
            for pose, stem in n["poses"].items():
                if stem != "base":
                    make.add("navigators", f"{n['key']} {pose}", source, (x, y, w, h), f"{n['key']}/{stem}.png", n["method"], pose)


def avatars(make):
    """Avatars: the three pictures of the menus. Those of the songs are left out."""
    pack = json.loads((make.artwork / SOURCES["avatars"] / "manifest.json").read_text(encoding="utf-8"))
    for a in pack["avatars"]:
        for field in a["fields"]:
            if not field["source"].startswith("2d_boost/avatar/"):
                continue
            x, y, w, h = field["sourceXYWH"]
            make.add("avatars", f"{a['id']} {a['key']} {field['code']}", field["source"], (x, y, w, h), field["path"], field["method"], "",
                     lambda p, f=field, r=(x, y, w, h): digest(p[r[1]:r[1] + r[3], r[0]:r[0] + r[2]]) == f["sourceRGBASha256"])


def menus(make):
    """Graphics of the menus: pictures inside movies, and whole sheets. Everything that the artwork says about them is checked."""
    listed = next(n for n in MENUS if (make.artwork / n).is_file())
    images = json.loads((make.artwork / listed).read_text(encoding="utf-8"))["images"]
    if listed != MENUS[0]:
        print(f"menus: {MENUS[0]} is not there, so only the {len(images)} pictures of {listed}")
    more = {}                                                          # details that the common list does not have
    for folder in ("menus/pack", "menus2/pack", "menus3/pack"):
        path = make.artwork / folder / "manifest.json"
        if not path.is_file():
            continue                                                   # its pictures are missing too, and named below
        listed = json.loads(path.read_text(encoding="utf-8"))
        for one in listed["images"] if isinstance(listed, dict) else listed:
            more[f"{folder}/{one['path']}"] = one
    archives, first, names = {}, {}, {}
    for one in images:
        source, index, size = one["source"], one["index"], (one["w"], one["h"])
        png, why, pixels = make.artwork / one["path"], "", None
        if source not in archives:
            found = make.game.path(source)
            data = found.read_bytes() if found else b""
            archives[source] = (hashlib.sha256(data).hexdigest(), movie_pictures(data) if source.endswith(".mtx") and data else
                                [make.game.picture(source)[1]] if data else [])
        whole, pictures = archives[source]
        if not pictures:
            why = "the game has no such file"
        elif whole != one["sourceSHA256"]:
            why = "made for another version of that file"
        elif (index is None) == source.endswith(".mtx") or not 0 <= (index or 0) < len(pictures):
            why = "no such picture in that file"
        else:
            pixels = pictures[index or 0]
            if (pixels.shape[1], pixels.shape[0]) != size or digest(pixels[:, :, [2, 1, 0, 3]]) != one["sourceBGRA"]:
                why = "made for another picture"
            elif not png.is_file():
                why = "no picture"
            elif hashlib.sha256(png.read_bytes()).hexdigest() != one["sha256"]:
                why = "the picture is not the selected one"
            elif size_of(png) != (4 * size[0], 4 * size[1]) or png.read_bytes()[24:26] != b"\x08\x06":
                why = "not RGBA in four times the size"
        # The same picture for several places is there once.
        file = first.setdefault(one["sha256"], one["path"].split("/pack/", 1)[-1])
        if not why and names.setdefault(file, one["sha256"]) != one["sha256"]:
            raise SystemExit(f"Two pictures want to be {file}")
        if not why:
            detail = more.get(one["path"], {})
            group = f"s{detail['sequence']}" if detail.get("sequence") else ""
            # The small jackets are never pixel by pixel, also those that are pixel art: they are seen smaller than they are.
            how = "nearest" if one["pick"] == "nearest" and not detail.get("artKey") else "smooth"
            name = f"data/{source}" + ("" if index is None else f"#{index}")
            make.lines["menus"].append((name, mark(pixels) if index is None else whole_mark(pixels), 0, 0, *size, file, 4 * size[0], 4 * size[1], how, group))
            make.files["menus", file] = png
        make.report.append(("menus", one["key"], source + ("" if index is None else f"#{index}"), one["path"], one["pick"], why))
    seen = collections.Counter(pathlib.PurePosixPath(r[2].split("#")[0]).parent.name if ".dds" in r[2] else r[2].split("#")[0].split("/")[-1]
                               for r in make.report if r[0] == "menus" and not r[5])
    print("menus: " + ", ".join(f"{n} of {k}" for k, n in sorted(seen.items())))


def titles(make):
    """The titles of the player: a sheet for each. Its number in the artwork has nothing to do with that of a menu graphic.

    A few titles look different in the update with the 4.74 songs. The game goes on with those of 4.71, see locate() in
    `port/flow/files.cpp`. A picture for the other version is in the pack with the mark of that version, so it is never drawn over
    the wrong one."""
    first, others = {}, []
    for one in json.loads((make.artwork / SOURCES["titles"] / TITLES).read_text(encoding="utf-8"))["images"]:
        source, size, png, why = one["source"], (one["w"], one["h"]), make.artwork / SOURCES["titles"] / one["path"], ""
        usual = make.game.path(source)
        versions = [p for p in (usual, make.game.update and make.game.update / source) if p and p.is_file()]
        data = next((d for d in (p.read_bytes() for p in versions) if hashlib.sha256(d).hexdigest() == one["sourceSHA256"]), None)
        pixels = data and sheet(data)
        if not source.startswith("2d_boost/title/") or not versions:
            why = "the game has no such file"
        elif pixels is None:
            why = "made for another version of that file"
        elif (pixels.shape[1], pixels.shape[0]) != size or digest(pixels[:, :, [2, 1, 0, 3]]) != one["sourceBGRA"]:
            why = "made for another picture"
        elif not png.is_file():
            why = "no picture"
        elif hashlib.sha256(png.read_bytes()).hexdigest() != one["sha256"]:
            why = "the picture is not the selected one"
        elif size_of(png) != (4 * size[0], 4 * size[1]) or png.read_bytes()[24:26] != b"\x08\x06":
            why = "not RGBA in four times the size"
        if not why:
            file = first.setdefault(one["sha256"], png.name)           # a few are the same picture
            if data != usual.read_bytes():
                others.append(one["key"])
            make.lines["titles"].append((f"data/{source}", mark(pixels), 0, 0, *size, file, 4 * size[0], 4 * size[1],
                                         "nearest" if one["pick"] == "nearest" else "smooth", ""))
            make.files["titles", file] = png
        make.report.append(("titles", one["key"], source, one["path"], one["pick"], why))
    if others:
        print(f"titles: {len(others)} are for the file of the update, which this game does not show: {' '.join(others)}")


def main():
    """Makes the pack. Exit code 1 when a picture had to be left out."""
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("artwork", type=pathlib.Path)
    parser.add_argument("pack", type=pathlib.Path)
    parser.add_argument("--only", nargs="+", choices=list(SOURCES), default=list(SOURCES))
    parser.add_argument("--report", type=pathlib.Path)
    parser.add_argument("--switch", type=pathlib.Path)
    a = parser.parse_args()
    if a.artwork.resolve() == a.pack.resolve() or a.artwork.resolve() in a.pack.resolve().parents:
        raise SystemExit("The pack must be outside of the artwork, which is only read")
    if "titles" in a.only and not (a.artwork / SOURCES["titles"] / TITLES).is_file():
        print("titles: the artwork has none, so the pack goes without")
        a.only = [c for c in a.only if c != "titles"]
    make = Maker(Game(a.switch), a.artwork, a.pack)
    if {"jackets", "typography"} & set(a.only):
        songs(make, a.only)
    if "navigators" in a.only:
        navigators(make)
    if "avatars" in a.only:
        avatars(make)
    if "menus" in a.only:
        menus(make)
    if "titles" in a.only:
        titles(make)
    if a.switch:
        switch_songs(make, a.only)
    if twins := make.unique():
        raise SystemExit(f"{twins[0]} and {twins[1]} have the same mark")
    print(f"{make.looked} different pictures of the game, each with a mark of its own")
    make.write(a.only)
    if a.report:
        with open(a.report, "w", newline="", encoding="utf-8") as out:
            csv.writer(out).writerows([("category", "what", "file of the game", "picture", "method", "left out because"), *make.report])
    for category in a.only:
        mine = [r for r in make.report if r[0] == category]
        out = [r for r in mine if r[5]]
        print(f"{category}: {len(mine) - len(out)} of {len(mine)} mapped, {len({k for k in make.files if k[0] == category})} pictures")
        for why, count in collections.Counter(r[5] for r in out).items():
            print(f"  {count} left out: {why}, such as {next(r[1] for r in out if r[5] == why)}")
    return int(any(r[5] for r in make.report))


if __name__ == "__main__":
    sys.exit(main())
