"""The tool that makes packs of HD pictures leaves out whatever does not belong to the game's files, and says why.

    python decomp/tests/test_hd_pack.py         # half a minute

Makes small artwork of its own under `build/`, out of the game's pictures in four times the size, with one fault in each piece.
Then an older kind of artwork: with the shorter list of menu graphics and without titles. Then pictures for the optional Switch songs, with
a small folder made of the game's files. No real artwork is needed or touched.
"""
import hashlib
import json
import pathlib
import shutil
import subprocess
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, game_data  # noqa: E402
import hd_pack  # noqa: E402

HERE = OUT / "hd-pack"
MOVIE, TITLE = "2d_boost/gameover_eng.mtx", "2d_boost/title/{}.dds"


def sha(data):
    """SHA-256 of bytes."""
    return hashlib.sha256(data).hexdigest()


class Artwork:
    """Artwork made of the game's pictures."""

    def __init__(self, folder, game):
        """Nothing is in it yet."""
        self.folder, self.game, self.lists, self.details = folder, game, {"menus": [], "titles": []}, []
        shutil.rmtree(folder, ignore_errors=True)

    def add(self, kind, key, source, index, png, pixels=None, by=4, mode="RGBA", but=None):
        """A picture with a right line in the list, except for what `but` says otherwise."""
        data = self.game.path(source).read_bytes()
        found = hd_pack.movie_pictures(data)[index] if index is not None else hd_pack.sheet(data)
        file = self.folder / ("titles" if kind == "titles" else "") / png
        file.parent.mkdir(parents=True, exist_ok=True)
        large = np.ascontiguousarray(found if pixels is None else pixels).repeat(by, 0).repeat(by, 1)
        Image.fromarray(large).convert(mode).save(file, compress_level=1)
        line = dict(key=key, source=source, index=index, path=png, w=found.shape[1], h=found.shape[0], pick="hat", sha256=sha(file.read_bytes()),
                    sourceSHA256=sha(data), sourceBGRA=sha(np.ascontiguousarray(found[:, :, [2, 1, 0, 3]]).tobytes()))
        line.update(but or {})
        self.lists[kind].append(line)
        return file

    def write(self, name="menu-graphics-pc19.json"):
        """Writes the lists."""
        (self.folder / name).write_text(json.dumps({"images": self.lists["menus"]}), encoding="utf-8")
        (self.folder / "menus3/pack").mkdir(parents=True, exist_ok=True)
        (self.folder / "menus3/pack/manifest.json").write_text(json.dumps({"images": self.details}), encoding="utf-8")
        if self.lists["titles"]:
            (self.folder / "titles/pack").mkdir(parents=True, exist_ok=True)
            (self.folder / "titles/pack/manifest.json").write_text(json.dumps({"images": self.lists["titles"]}), encoding="utf-8")


def main():
    """Runs the test. Exit code 1 with a fault."""
    faults, game = 0, hd_pack.Game()

    def expect(true, what):
        """Notes a fault unless `true`."""
        nonlocal faults
        print(f"{'ok  ' if true else 'FAIL'} {what}", flush=True)
        faults += not true
    art = Artwork(HERE / "new", game)
    wrong = {}

    def bad(key, why):
        """The reason that is expected for a picture."""
        wrong[key] = why
        return key
    other = "made for another picture"
    art.add("menus", "right", MOVIE, 2, "menus3/pack/gameover_eng/002.png")
    art.add("menus", "group", MOVIE, 3, "menus3/pack/gameover_eng/003.png")
    art.details += [{"path": "gameover_eng/002.png", "sequence": 1}, {"path": "gameover_eng/003.png", "sequence": 1}]
    art.add("menus", bad("ordinal", other), MOVIE, 4, "menus3/pack/gameover_eng/004.png", but={"index": 5})
    art.add("menus", bad("beyond", "no such picture in that file"), MOVIE, 5, "menus3/pack/gameover_eng/005.png", but={"index": 99})
    art.add("menus", bad("below", "no such picture in that file"), MOVIE, 5, "menus3/pack/gameover_eng/005b.png", but={"index": -1})
    art.add("menus", bad("pixels", other), MOVIE, 6, "menus3/pack/gameover_eng/006.png", but={"sourceBGRA": "0" * 64})
    art.add("menus", bad("version", "made for another version of that file"), MOVIE, 7, "menus3/pack/gameover_eng/007.png", but={"sourceSHA256": "0" * 64})
    file = art.add("menus", bad("damaged", "the picture is not the selected one"), MOVIE, 8, "menus3/pack/gameover_eng/008.png")
    file.write_bytes(file.read_bytes()[:-40] + bytes(40))
    art.add("menus", bad("small", "not RGBA in four times the size"), MOVIE, 9, "menus3/pack/gameover_eng/009.png", by=2)
    art.add("menus", bad("solid", "not RGBA in four times the size"), MOVIE, 10, "menus3/pack/gameover_eng/010.png", mode="RGB")
    art.add("menus", bad("lost", "no picture"), MOVIE, 0, "menus3/pack/gameover_eng/000.png").unlink()
    art.add("titles", "t-right", TITLE.format("s001"), None, "pack/S001.png")
    art.add("titles", "t-again", TITLE.format("s5206"), None, "pack/S5206.png")
    art.add("titles", "t-twin", TITLE.format("s5259"), None, "pack/S5259.png")
    art.add("titles", bad("t-pixels", other), TITLE.format("s002"), None, "pack/S002.png", but={"sourceBGRA": "0" * 64})
    art.add("titles", bad("t-version", "made for another version of that file"), TITLE.format("s003"), None, "pack/S003.png", but={"sourceSHA256": "0" * 64})
    art.add("titles", bad("t-file", "made for another version of that file"), TITLE.format("s004"), None, "pack/S004.png", but={"source": TITLE.format("s005")})
    art.add("titles", bad("t-place", "the game has no such file"), TITLE.format("s006"), None, "pack/S006.png", but={"source": "2d_boost/skin/s006.dds"})
    file = art.add("titles", bad("t-damaged", "the picture is not the selected one"), TITLE.format("s007"), None, "pack/S007.png")
    file.write_bytes(file.read_bytes()[:200])
    art.add("titles", bad("t-small", "not RGBA in four times the size"), TITLE.format("s008"), None, "pack/S008.png", by=2)
    art.write()
    make = hd_pack.Maker(game, art.folder, HERE / "pack")
    hd_pack.menus(make)
    hd_pack.titles(make)
    said = {r[1]: r[5] for r in make.report}
    expect({k: v for k, v in said.items() if v} == wrong, f"{len(wrong)} pictures with a fault are left out, each for its own reason "
           f"{ {k: (said.get(k), wrong.get(k)) for k in said.keys() | wrong.keys() if (said.get(k) or None) != wrong.get(k)} or ''}")
    lines = make.lines["menus"]
    expect([line[0] for line in lines] == [f"data/{MOVIE}#2", f"data/{MOVIE}#3"] and {line[10] for line in lines} == {"s1"}, "the right ones are there, as one group")
    lines = make.lines["titles"]
    expect([line[0].split("/")[-1] for line in lines] == ["s001.dds", "s5206.dds", "s5259.dds"] and lines[1][6] == lines[2][6] and lines[1][1] == lines[2][1]
           and len([k for k in make.files if k[0] == "titles"]) == 2, "two titles that are the same picture have a line each and one file")

    # Artwork from before there were titles
    old = Artwork(HERE / "old", game)
    old.add("menus", "right", MOVIE, 2, "menus/pack/gameover_eng/002.png")
    old.write("menu-graphics-combined.json")
    done = subprocess.run([sys.executable, str(pathlib.Path(hd_pack.__file__)), str(old.folder), str(HERE / "pack"), "--only", "menus", "titles"],
                          capture_output=True, text=True, env=dict(game_data()), encoding="utf-8")
    index = (HERE / "pack/menus/index.tsv").read_text(encoding="utf-8").splitlines() if (HERE / "pack/menus/index.tsv").exists() else []
    expect(done.returncode == 0 and len(index) == 2 and not (HERE / "pack/titles").exists() and "the pack goes without" in done.stdout and "is not there, so only" in done.stdout,
           f"older artwork makes a pack of what it has, and says what is missing {done.stderr[-300:]}")

    # Pictures for the Switch songs: the same rules, whatever kind they are
    folder, pack = HERE / "switch", HERE / "switch-art/switch/pack"
    for old_folder in (folder, HERE / "switch-art"):
        shutil.rmtree(old_folder, ignore_errors=True)
    kinds = {"typography": ("stage/2d/ww_a_menu.dds", "stage/2d/street_menu.dds", (0, 197, 374, 34)),
             "navigators": ("2d_boost/navigator/1001_ww_a/base.dds", "2d_boost/navigator/001_yume/base.dds", (0, 0, 512, 512)),
             "menus": ("2d_boost/navigator/ww_000.dds", "2d_boost/navigator/nv001.dds", (0, 0, 128, 128)),
             "avatars": ("2d_boost/avatar/ww_a.dds", "2d_boost/avatar/bird.dds", (0, 0, 128, 128))}
    table, face = [], (342, 100, 118, 126)
    for kind, (name, source, (x, y, w, h)) in kinds.items():
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(game.path(source), folder / name)
        part = hd_pack.sheet((folder / name).read_bytes())[y:y + h, x:x + w].copy()
        if kind == "navigators":
            part[face[1]:face[1] + face[3], face[0]:face[0] + face[2]] = (255, 0, 0, 255)      # the game's file has no face there, the picture has
        (pack / kind).mkdir(parents=True)
        Image.fromarray(part.repeat(4, 0).repeat(4, 1)).save(pack / kind / "right.png")
        Image.fromarray((255 - part).repeat(4, 0).repeat(4, 1)).save(pack / kind / "wrong.png")
        table += [(kind, name, x, y, w, h, f"{kind}/{file}.png", "smooth", "") for file in ("right", "wrong", "none")]
        table.append((kind, name.replace("ww_", "ww_x"), x, y, w, h, f"{kind}/right.png", "smooth", ""))
    table.append(("navigators", kinds["navigators"][0], *face, "navigators/right.png", "smooth", "e1m1"))
    (pack / "index.tsv").write_text("")
    (pack / "pictures.tsv").write_text("".join("\t".join(map(str, line)) + "\n" for line in table))
    make = hd_pack.Maker(hd_pack.Game(folder), HERE / "switch-art", HERE / "pack")
    hd_pack.switch_songs(make, list(kinds))
    said = [(r[0], r[1].split("/")[-1], r[5]) for r in make.report]
    want = [(k, *one) for k in kinds for one in (("right.png", ""), ("wrong.png", "made for another version of that file"), ("none.png", "no picture"),
                                                 ("right.png", "the game has no such file"))] + [("navigators", "right.png", "")]
    expect(said == want and make.lines["navigators"][-1][10] == "e1m1" and make.lines["avatars"][0][6] == "switch/right.png",
           f"pictures for the Switch songs: only the right ones, and a face with its name {[x for x in said if x not in want]}")
    print(f"{faults} faults")
    return int(bool(faults))


if __name__ == "__main__":
    sys.exit(main())
