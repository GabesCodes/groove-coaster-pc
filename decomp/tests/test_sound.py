"""The PC edition's own ways to the loudspeakers (`port/pc/speakers.cpp`): the music is what the file has.

    python decomp/tests/test_sound.py

Build gc471_pc and run test_pc.py first, whose card is used. Nothing can be heard. Takes a minute, because a song has
to run in real time.

1. A song with the modern way. Everything that is mixed is saved and compared with the two music files: both parts at
   the same place and as loud as each other, no jump, no gap, nothing else below 18 kHz. Without the effects.
2. The control: a hundredth of a second is cut out, and one part is moved by a few samples. Both have to be noticed.
4. A computer without loudspeakers: a copy of the program that finds no DirectSound plays a song in every way of the sound.
3. The menu: every way is chosen while the song list plays its music, and the warning before "Exclusive" is refused once.

How late the sound is, `port/delays.cpp` measures. Whether loudspeakers accept the exclusive way only they can say.
"""
import concurrent.futures
import pathlib
import re
import shutil
import struct
import subprocess
import sys

import numpy as np

import test_link
import test_pc
import test_records
from test_pc import BUILD, OUT, game_data

HERTZ, SONG, CHART, FRAMES = 48000, "bgm_b-058_Poly", b"ac_poly_normal", 6600     # its music, its chart, and frames of the run


def music(name):
    """A music file in the rate of the loudspeakers, as exactly as it can be. The first 40 seconds, left channel."""
    data, at = (pathlib.Path(game_data()["GC471_GAME_DIR"]) / "data/stage/sound" / name).read_bytes(), 12
    while data[at:at + 4] != b"data":
        if data[at:at + 4] == b"fmt ":
            _, channels, rate = struct.unpack_from("<HHI", data, at + 8)
        at += 8 + struct.unpack_from("<I", data, at + 4)[0]
    samples = np.frombuffer(data, "<i2", rate * 40 * channels, at + 8)[::channels] / 32768
    return np.fft.irfft(np.fft.rfft(samples), HERTZ * 40) * HERTZ / rate


def low(signal):
    """Without everything above 18 kHz, where the filter of the mixer begins to fade out."""
    parts = np.fft.rfft(signal)
    parts[int(18000 / HERTZ * len(signal)):] = 0
    return np.fft.irfft(parts, len(signal))


def compare(tape, parts):
    """Compares half seconds. Returns for each: its place in the music in samples, and for its tenths the loudness of both
    parts, what is left in dB, and whether the second part has anything to say. The game mutes that one after a miss."""
    size, out = HERTZ // 2, []
    bgm = parts[0]
    near = None
    for at in range(len(tape) - 24 * HERTZ, len(tape) - 2 * size, size):
        piece = tape[at - size // 2:at + size * 3 // 2]
        if near is None:                                           # anywhere in the music, then close to the last place
            n = 1 << 22
            near = int(np.argmax(np.fft.irfft(np.fft.rfft(bgm, n) * np.conj(np.fft.rfft(piece, n)), n)[:len(bgm) - size * 3]))
        begin = near - 2000
        n = 1 << 17
        found = np.fft.irfft(np.fft.rfft(bgm[begin:begin + len(piece) + 4000], n) * np.conj(np.fft.rfft(piece, n)), n)[:4000]
        place, best = begin + int(np.argmax(found)), None
        turn = 2j * np.pi * np.fft.rfftfreq(len(piece))
        middle = slice(size // 2, size * 3 // 2)
        wanted = low(piece)[middle]
        step, part = 1.0, 0.0
        while step > .004:
            tries = []
            for k in range(-2, 3):
                shift = part + k * step
                both = [np.fft.irfft(np.fft.rfft(p[place:place + len(piece)]) * np.exp(turn * shift), len(piece)) for p in parts]
                x = np.stack([low(b)[middle] for b in both], 1)
                loud = np.linalg.lstsq(x, wanted, rcond=None)[0]
                tries.append((float(np.mean((wanted - x @ loud) ** 2) / np.mean(wanted ** 2)), shift, x))
            best = min(tries, key=lambda t: t[0])
            part, step = best[1], step / 3
        tenths = []
        for w, x in zip(np.split(wanted, 10), np.split(best[2], 10)):
            loud = np.linalg.lstsq(x, w, rcond=None)[0]
            tenths.append((loud, 10 * np.log10(np.mean((w - x @ loud) ** 2) / np.mean(w ** 2) + 1e-12), np.mean(x[:, 1] ** 2) > 1e-4))
        out.append((place + part - at, tenths))
        near = place + size
    return out


def faults(found):
    """What is wrong with the half seconds that compare() has found."""
    wrong = []
    places = np.array([f[0] for f in found])
    if np.ptp(places) > 1:
        wrong.append(f"the music jumps by {np.ptp(places):.1f} samples")
    tenths = [t for f in found for t in f[1]]
    noisy = [t for t in tenths if t[1] > -35]                      # while the second part comes or goes it is a little more
    if len(noisy) > len(tenths) * .1:
        wrong.append(f"something else is heard in {len(noisy)} of {len(tenths)} pieces")
    if any(abs(t[0][0] - tenths[-1][0][0]) > .02 for t in tenths if t[1] <= -35):
        wrong.append("the music changes its loudness")
    both = [t[0][1] / t[0][0] for t in tenths if t[2] and t[1] <= -35]
    if len(both) < 50 or not all(-.02 < v < 1.02 for v in both) or sum(v > .98 for v in both) < len(both) / 3:
        wrong.append("the two parts are not equally loud")
    return wrong


def song():
    """Plays the song in real time, by its number: which one the list has first depends on the day. Returns the exit code, the log and
    everything that was mixed, left channel."""
    number = next(n for n, (_, _, charts) in test_records.catalog().items() if charts[1] == CHART)
    start, sets = test_link.song(f"{number}:1", FRAMES)
    folder = OUT / "sound"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    shutil.copyfile(OUT / "pc/card.sav", folder / "arcade.sav")
    env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
    tape = folder / "tape.raw"
    code = subprocess.run([str(BUILD / "Release/gc471_pc.exe"), "--headless", *map(str, start), "--profile", str(folder), *[x for s in sets for x in ("--set", s)],
                           "--frames", str(FRAMES), "--set", "sound.way=1", "--set", f"sound.tape={tape}", "--set", "volume.effects=0"],
                          env=env, timeout=110).returncode
    mixed = np.fromfile(tape, "<f4").reshape(-1, 2)[:, 0].astype(float)
    tape.unlink()
    return code, (folder / "arcade.log").read_text(errors="replace"), mixed


def deaf(way):
    """Plays a song without DirectSound. Returns what was wrong, or nothing."""
    folder, name = OUT / "sound-none", "dsound.dll".encode("utf-16le")
    folder.mkdir(parents=True, exist_ok=True)
    program = (BUILD / "Release/gc471_pc.exe").read_bytes()
    if program.count(name) != 1:
        return "The program does not name dsound.dll once"
    exe = folder / f"none-{way}.exe"
    exe.write_bytes(program.replace(name, "nosnd1.dll".encode("utf-16le")))
    _, code, screens, log = test_pc.play((f"sound-none-{way}", str(exe), 15500, ["--quick", "--free", "1"], OUT / "pc/card.sav", f"sound.way={way}\n"))[:4]
    fine = not code and any(s[1] == "CResultTask" for s in screens) and ("DirectSound does not open" in log) == (way == 0)
    return "" if fine else f"Without loudspeakers, way {way}: exit code {code}, {log[-300:]}"


def main():
    """Returns 1 when something is wrong."""
    walk = "DDDDDDDB" "DDDDDB" "DB" "DBB" "BDB" "UB" "UB" "MMM"
    menu = ("sound-menu", str(BUILD / "Release/gc471_pc.exe"), 6000, ["--quick", "--auto", "--list", "U" * 60, "--repeat",
            "CSelectMusicTask+30-33:9000:1024", "--panel", walk], OUT / "pc/card.sav")
    wrong = []
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        wrong += [w for w in pool.map(deaf, (0, 1)) if w]
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        running, files = pool.submit(song), [pool.submit(music, SONG + e) for e in ("_BGM.wav", "_SHOT.wav")]
        _, code, _, log = pool.submit(test_pc.play, menu).result()[:4]
        ways = re.findall(r"Sound goes way (\d) now", log)
        if code or ways != ["1", "2", "1", "0"]:
            wrong.append(f"The menu: exit code {code}, ways {ways}")
        code, log, tape = running.result()
        parts = [f.result() for f in files]
    if code or "Sound closed" not in log and "Sound:" in log:
        wrong.append(f"The song: exit code {code}")
    found = compare(tape, parts)
    wrong += ["The song: " + f for f in faults(found)]
    middle = len(tape) - 10 * HERTZ
    cut = np.delete(tape, slice(middle, middle + HERTZ // 100))
    if not faults(compare(cut, parts)):
        wrong.append("The control: a cut was not noticed")
    if not faults(compare(tape, [parts[0], np.roll(parts[1], 5)])):
        wrong.append("The control: a moved part was not noticed")
    print(f"{len(found)} half seconds of a song, the music stays within {np.ptp([f[0] for f in found]):.2f} samples, "
          f"the rest is {-np.median([t[1] for f in found for t in f[1]]):.0f} dB below it; {len(ways)} changes in the menu; {len(wrong)} faults")
    for w in wrong:
        print("  ", w)
    return int(bool(wrong))


if __name__ == "__main__":
    sys.exit(main())
