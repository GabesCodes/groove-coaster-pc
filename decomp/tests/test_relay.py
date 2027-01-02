"""The open port of a room for the internet, attacked for half a minute while two players talk to each other.

    python decomp/tests/test_relay.py

Uses port/pc/relay.cpp alone, built with the compiler's check of memory. Everything stays on this computer. Eight attackers at once send
requests that are damaged, cut or endless, frames with wrong sizes and kinds, pieces that never end, floods, and more connections than fit.
The two players must get every message of each other all the time, in order, and the program must not use more and more memory.
"""
import base64
import ctypes
import os
import pathlib
import random
import shutil
import socket
import struct
import subprocess
import sys
import threading
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, run, vcvars  # noqa: E402
from image import ROOT  # noqa: E402

ROOM, SECONDS = os.urandom(16).hex(), 30


class Talker:
    """A connection that follows the rules, or can break them."""

    def __init__(self, port, room=ROOM, key=None, more="", timeout=5.0):
        """Connects."""
        self.s = socket.create_connection(("127.0.0.1", port), timeout)
        self.s.settimeout(timeout)
        self.s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.got = b""
        self.s.sendall(f"GET /v1/{room}?key={key or os.urandom(16).hex()}{more} HTTP/1.1\r\nSec-WebSocket-Key: {base64.b64encode(os.urandom(16)).decode()}\r\n\r\n".encode())
        while b"\r\n\r\n" not in self.got:
            data = self.s.recv(4096)
            if not data:
                break
            self.got += data
        head, _, self.got = self.got.partition(b"\r\n\r\n")
        self.status = int(head.split()[1]) if head else 0

    def frame(self, data, first=0x82):
        """Sends a frame."""
        size = bytes([128 | len(data)]) if len(data) < 126 else b"\xfe" + struct.pack(">H", len(data))
        mask = os.urandom(4)
        self.s.sendall(bytes([first]) + size + mask + bytes(b ^ mask[i & 3] for i, b in enumerate(data)))

    def read(self):
        """The next message, None at the end."""
        while True:
            if len(self.got) >= 2:
                size, head = self.got[1] & 127, 2
                if size == 126 and len(self.got) >= 4:
                    size, head = int.from_bytes(self.got[2:4], "big"), 4
                if (size != 126 or head == 4) and len(self.got) >= head + size:
                    out, self.got = (self.got[0] & 15, self.got[head:head + size]), self.got[head + size:]
                    return out
            data = self.s.recv(65536)
            if not data:
                return None
            self.got += data


def attack(port, dice, until, count):
    """One attacker."""
    while time.time() < until:
        kind = dice.randrange(10)
        count[kind] += 1
        try:
            if kind < 3:
                with socket.create_connection(("127.0.0.1", port), 3) as s:
                    s.settimeout(.2)
                    if kind == 0:
                        s.sendall(bytes(dice.randrange(256) for _ in range(dice.randrange(1, 3000))))
                    elif kind == 1:
                        s.sendall(b"GET /v1/" + dice.choice([b"A" * 9000, ROOM.encode()[:dice.randrange(33)], b"?key=&&&&=?", b"%00%ff"]) + dice.choice([b"\r\n\r\n", b" HTTP/1.1\r\n\r\n", b"\r\n:\r\n: \r\n\r\n", b""]))
                    else:
                        time.sleep(dice.random() * .3)
                continue
            t = Talker(port, dice.choice([ROOM, ROOM, ROOM, "0" * 32]), more=dice.choice(["", "", "&host=1", "&host=", "&key=2", "&" * 500]), timeout=3)
            if t.status != 101:
                continue
            if kind == 3:
                for _ in range(dice.randrange(1, 60)):
                    t.frame(bytes(dice.randrange(256) for _ in range(dice.randrange(200))), dice.randrange(256))
            elif kind == 4:                                            # sizes that are not true
                t.s.sendall(bytes([0x82, dice.choice([0xff, 0xfe, 0x7e, 0x05, 0x80])]) + os.urandom(dice.randrange(300)))
            elif kind == 5:                                            # pieces without an end
                t.frame(b"A" + os.urandom(100), 0x02)
                for _ in range(300):
                    t.frame(os.urandom(120), 0x00)
            elif kind == 6:                                            # a flood of the largest messages
                for _ in range(400):
                    t.frame(b"A" + bytes(16000))
            elif kind == 7:                                            # orders to seats that do not exist
                for _ in range(100):
                    t.frame(dice.choice([b"T", b"T" + bytes([dice.randrange(256)]), b"X", b"A", b"", b"Z"]) + os.urandom(dice.randrange(4)))
            elif kind == 9:                                            # takes nothing any more, says goodbye, and talks on and on
                t.s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1024)
                for _ in range(3000):
                    t.frame(os.urandom(120), 0x89)
                t.frame(b"", 0x88)
                for _ in range(1500):
                    t.s.sendall(bytes(65536))
            else:                                                      # takes nothing any more, but asks for answers
                for _ in range(500):
                    t.frame(os.urandom(120), 0x89)
            t.s.close()
        except OSError:
            pass


def memory(pid):
    """Megabytes that a program uses."""
    class Counters(ctypes.Structure):
        """What Windows tells."""
        _fields_ = [("cb", ctypes.c_uint32), ("faults", ctypes.c_uint32), *[(f"n{i}", ctypes.c_size_t) for i in range(8)]]
    k = ctypes.WinDLL("kernel32")
    k.OpenProcess.restype = ctypes.c_void_p
    h, c = k.OpenProcess(0x1000, False, pid), Counters(cb=ctypes.sizeof(Counters))
    k.K32GetProcessMemoryInfo(ctypes.c_void_p(h), ctypes.byref(c), c.cb)
    k.CloseHandle(ctypes.c_void_p(h))
    return c.n6 / 2**20


def main():
    """Runs it. Returns 1 with a fault."""
    folder = OUT / "relay"
    folder.mkdir(parents=True, exist_ok=True)
    run("32", f'cl /nologo /std:c++20 /O1 /Zi /MD /EHsc /utf-8 /W4 /permissive- /DNOMINMAX /fsanitize=address "{ROOT}\\decomp\\tests\\trace_relay.cpp" "{ROOT}\\port\\pc\\relay.cpp" '
              f'/Fo"{folder}\\\\" /Fd"{folder}\\\\" /Fe:trace_relay.exe /link bcrypt.lib ws2_32.lib')
    tools = max((vcvars("vcvars32.bat").parents[2] / "Tools/MSVC").iterdir())
    shutil.copy2(tools / "bin/Hostx86/x86/clang_rt.asan_dynamic-i386.dll", OUT)
    key, faults = os.urandom(16).hex(), 0
    p = subprocess.Popen([OUT / "trace_relay.exe", ROOM, key, "48600"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    port = int(p.stdout.readline())
    pair = [Talker(port, key=key, more="&host=1"), Talker(port)]
    pair[1].frame(b"A-")
    dice, count, until = random.Random(471), [0] * 10, time.time() + SECONDS
    got, wrong = [0, 0], [0, 0]

    def listen(me):
        """Reads what the other one says. Strangers in other seats may talk too."""
        nonlocal got, wrong
        try:
            while (m := pair[me].read()) is not None:
                if m[0] == 2 and m[1][:2] == b"M" + bytes([1 - me]) and m[1][2:7] == b"play ":
                    wrong[me] += int(m[1][7:]) != got[me]
                    got[me] += 1
        except (OSError, ValueError):
            pass
    listeners = [threading.Thread(target=listen, args=(n,), daemon=True) for n in (0, 1)]
    attackers = [threading.Thread(target=attack, args=(port, random.Random(n), until, count), daemon=True) for n in range(8)]
    for t in listeners + attackers:
        t.start()
    before, sent, fine, peak = memory(p.pid), 0, True, 0
    try:
        while time.time() < until:
            for t in pair:
                t.frame(b"Aplay %d" % sent)
                t.frame(b"ping", 0x81)
            sent += 1
            if not sent % 10:
                peak = max(peak, memory(p.pid))
            time.sleep(.1)
    except OSError:
        fine = False
    time.sleep(1.5)
    after = memory(p.pid)
    for t in attackers:
        t.join(10)
    alive = p.poll() is None

    def expect(true, what):
        """Notes a fault unless `true`."""
        nonlocal faults
        print(f"{'ok  ' if true else 'FAIL'} {what}", flush=True)
        faults += not true
    expect(alive and fine and got == [sent, sent] and wrong == [0, 0], f"{sum(count)} attacks, {count} of each kind; two players sent each other {sent} messages, {got} arrived, {sum(wrong)} out of order")
    expect(after < before + 200, f"memory: {before:.0f} MB before, {after:.0f} MB after")
    expect(peak < before + 400, f"and {peak:.0f} MB at most")
    for t in pair:
        t.s.close()
    p.stdin.close()
    try:
        code = p.wait(20)
    except subprocess.TimeoutExpired:
        p.kill()
        code = "timeout"
    said = p.stderr.read()
    expect(code == 0 and "Sanitizer" not in said, f"exit code {code}, the check of memory says {'nothing' if 'Sanitizer' not in said else said[:1500]}")
    print(f"{faults} faults")
    return int(bool(faults))


if __name__ == "__main__":
    raise SystemExit(main())
