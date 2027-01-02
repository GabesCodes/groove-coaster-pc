"""Puts a custom song for the PC edition into one file, `<name>.gcsong`.

    python decomp/tools/custom_song.py SONG.json OUT.gcsong

SONG.json is the `song.json` of the file, see `port/custom/package.hpp`, with one more entry, `files`: where the music, the cover and the charts are, by their
names in the file, such as `"music": "cut.wav"` and `"hard": "hard.dat"`. Paths count from the folder of SONG.json. A WAV is packed as Opus (needs the
package `av`) unless `"opus": 0`. `SongCheck.exe` says whether the game will take the file.
"""
import io
import json
import pathlib
import re
import sys
import zipfile

LEVELS = ("simple", "normal", "hard", "extra")
DAY = (2026, 1, 1, 0, 0, 0)                                            # the same content gives the same file


def opus(path, rate):
    """A WAV file as Opus in Ogg. Opus has 48,000 samples a second, and the encoder says how many at the start are not music."""
    import av
    out = io.BytesIO()
    with av.open(str(path)) as source, av.open(out, "w", format="ogg") as target:
        stream = target.add_stream("libopus", rate=48000, layout="stereo")
        stream.codec_context.bit_rate = rate * 1000
        change = av.AudioResampler(format="s16", layout="stereo", rate=48000)
        frames = [f for frame in source.decode(audio=0) for f in change.resample(frame)] + change.resample(None)
        for frame in frames:
            frame.pts = None
            target.mux(stream.encode(frame))
        target.mux(stream.encode(None))
    return out.getvalue()


def pack(about, folder, target):
    """Writes the file. Returns its size in bytes."""
    about = dict(about)
    files, rate = {k: folder / v for k, v in about.pop("files").items()}, about.pop("opus", 192)
    music = files["music"]
    parts = {"song.json": json.dumps({"format": 1, **about}, ensure_ascii=False, indent=1).encode("utf-8")}
    if music.suffix.lower() == ".wav" and rate:
        parts["music.opus"] = opus(music, rate)
    else:
        parts["music" + music.suffix.lower()] = music.read_bytes()
    if "cover" in files:
        parts["cover" + re.sub("jpeg$", "jpg", files["cover"].suffix.lower())] = files["cover"].read_bytes()
    if "title" in files:
        parts["title.png"] = files["title"].read_bytes()
    for level in LEVELS:
        for end in ("", "_ext"):
            if level + end in files:
                parts[f"{level}{end}.dat"] = files[level + end].read_bytes()
    with zipfile.ZipFile(target, "w") as out:
        for name, data in parts.items():
            way = zipfile.ZIP_STORED if name.startswith(("music.opus", "cover", "title")) else zipfile.ZIP_DEFLATED
            entry = zipfile.ZipInfo(name, DAY)
            entry.compress_type = way
            out.writestr(entry, data, way, 9 if way == zipfile.ZIP_DEFLATED else None)
    return pathlib.Path(target).stat().st_size


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    source = pathlib.Path(sys.argv[1])
    print(sys.argv[2], pack(json.loads(source.read_text(encoding="utf-8")), source.parent, pathlib.Path(sys.argv[2])), "bytes")
