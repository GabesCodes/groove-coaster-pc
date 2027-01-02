"""Reads and writes rows of the game's lists of songs, avatars and navigators, for tests that make a small folder with more of them."""
import re
import struct
import unicodedata

FIRST = 1000                            # kPackFirst of port/pc/pack.hpp
MARK = "ww_"                            # in front of names, so that none is one of the game's
RATE = 44100                            # of all songs of the game
PC_SONG = ("id:i title:s art:s artist:s source:s sort:s genre:b time:s level:b4 tempo:s music_volume:b4 shot_volume:b4 delay:i start:i end:i "
           "skin:b kind:b folder:s music:s4 shots:s4 chart:s4 ending:s price:i offline:b overseas:b text:s first:b")
PC_AVATAR = "id:i key:s names:s3 names_en:s3 kind:b files:s3 size:i color:b4 look:b gauge:i4 enabled:b note:s note_en:s order:i"
PC_NAVIGATOR = "id:i icon:s key:s names:s4 names_en:s4 flags:b4 unused:b8 gift:b voice:b face:b note:s note_en:s"


class Reader:
    """Goes through a list of either game. Numbers are big-endian, a text has its length in one byte in front."""

    def __init__(self, data):
        """Begins at the start of `data`."""
        self.data, self.at = data, 0

    def number(self, size):
        """An unsigned number of `size` bytes."""
        value = self.data[self.at:self.at + size]
        if len(value) != size:
            raise EOFError("a list ends too early")
        self.at += size
        return int.from_bytes(value, "big")

    def text(self):
        """A text."""
        size = self.number(1)
        value = self.data[self.at:self.at + size]
        if len(value) != size:
            raise EOFError("a list ends too early")
        self.at += size
        return value.decode("utf-8")

    def row(self, form):
        """The fields that `form` names: `name:kind`, where kind is i (4 bytes), b (1 byte) or s (text), and a number
        behind it for several of them."""
        out = {}
        for field in form.split():
            name, kind = field.split(":")
            read = {"i": lambda: self.number(4), "b": lambda: self.number(1), "s": self.text}[kind[0]]
            out[name] = [read() for _ in range(int(kind[1:]))] if kind[1:] else read()
        return out


def table(path, *forms):
    """All rows of a list. What follows the last one is ignored, as in both games. With several forms the first counts
    that gives sense: ids that are not double, and no text that is none."""
    fault = None
    for form in forms:
        reader = Reader(path.read_bytes())
        try:
            rows = [reader.row(form) for _ in range(reader.number(2))]
        except (EOFError, UnicodeDecodeError) as error:
            fault = error
            continue
        if len({r["id"] for r in rows}) == len(rows):
            return rows
    raise SystemExit(f"{path} cannot be read: {fault}")


def text(value, limit=255):
    """A text for a list of this game, which turns it into Shift-JIS later. Letters that are not in there are replaced
    or left out."""
    for old, new in (("\u200c", ""), ("\u2013", "-"), ("\u2014", "-"), ("\u2661", "\u2665"), ("\xa0", " ")):
        value = value.replace(old, new)
    value = "".join(c for c in value if c in "\n" or c.encode("cp932", "ignore")).strip()
    while len(value.encode("utf-8")) > limit:
        value = value[:-1]
    data = value.encode("utf-8")
    return bytes([len(data)]) + data


def plain(value):
    """A name that this game shows as it is, without turning it into Shift-JIS: only ASCII."""
    return re.sub(r"\s+", " ", unicodedata.normalize("NFKC", value).encode("ascii", "ignore").decode()).strip() or "?"


def two_lines(name, most=13):
    """A name in one or two lines. No name of the game has more than 13 letters in a line."""
    if len(name) <= most:
        return name, ""
    places = [i for i, c in enumerate(name) if c in " (" and 0 < i]
    if not places:
        return name, ""
    at = min(places, key=lambda i: max(i, len(name) - i))
    return name[:at].strip(), name[at:].strip()


def number(*values):
    """4 bytes for each number."""
    return b"".join(v.to_bytes(4, "big") for v in values)


def song_row(x):
    """A song for `stage_param.dat`. The order of the fields is that of `PC_SONG`."""
    charts = [MARK + c[3:] if c else "" for c in x["chart"]]
    return (number(FIRST + x["id"]) + text(x["title"]) + text(MARK + x["art"]) + text(" ".join(filter(None, (x["artist"], x["guest"])))) +
            text(x["source"]) + text(x["sort"]) + bytes([x["genre"]]) + text(x["time"]) + bytes(x["level"]) + text(x["tempo"]) +
            bytes(x["music_volume"]) + bytes(x["shot_volume"]) + number(0, x["start"], x["end"]) + bytes([x["skin"], 0]) +
            text(MARK) + text(x["folder"] + x["variant"]) * 4 + text("silence") * 4 + b"".join(map(text, charts)) + text("") +
            number(0) + bytes([1, 1]) + text("") + bytes([0]))


def avatar_row(x):
    """An avatar for `player.dat`."""
    name = plain(x["name_en"])
    names = b"".join(map(text, (name, *two_lines(name))))
    return (number(FIRST + x["id"]) + text(MARK + x["key"]) + names * 2 + bytes([x["kind"]]) +
            b"".join(text(MARK + f if f else "") for f in x["files"]) + number(x["size"]) + bytes([*x["color"], x["look"]]) +
            number(*x["gauge"]) + bytes([1]) + text(x["note"]) + text(x["note_en"]) + number(5000 + x["order"]))


def navigator_row(x, voice):
    """A navigator for `navigator.dat`. She stands behind the game's own in the list."""
    name = plain(x["name_en"])
    japanese = b"".join(text(v) for v in (x["name"], x["name"], "", x["artist"]))
    english = b"".join(text(v) for v in (name, *two_lines(name), x["artist_en"]))
    return (number(FIRST + x["id"]) + text(f"{MARK}{x['id']:03d}") + text(MARK + x["key"]) + japanese + english +
            bytes([9, x["id"] % 256, 1, 0]) + bytes(8) + bytes([0, 2 if voice else 0, x["face"]]) + text(x["note"]) + text(x["note_en"]))


def wav(samples, channels):
    """A WAV file, 16 bits."""
    return (b"RIFF" + struct.pack("<I", 36 + len(samples)) + b"WAVEfmt " +
            struct.pack("<IHHIIHH", 16, 1, channels, RATE, RATE * 2 * channels, 2 * channels, 16) + b"data" + struct.pack("<I", len(samples)) + samples)
