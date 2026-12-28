"""Rooms on the internet: the encryption, the invitation, and the port on the router.

    python decomp/tests/test_seal.py        # half a minute

Needs the package `cryptography`. It does the same as port/pc/seal.cpp, written here once more from the description in seal.hpp, and each
side has to read what the other one writes. Then messages and invitations are damaged in many ways. The router is `fake_router.py`, on this
computer. The real router is never asked.
"""
import base64
import hashlib
import hmac
import os
import pathlib
import socket
import subprocess
import sys
import time

from cryptography.exceptions import InvalidTag
from cryptography.hazmat.primitives.ciphers.aead import AESGCM

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, run  # noqa: E402
from fake_router import Router  # noqa: E402
from image import ROOT  # noqa: E402

LETTERS = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"


def mac(key, data):
    """HMAC-SHA256."""
    return hmac.new(key, data, hashlib.sha256).digest()


class Seal:
    """What seal.hpp describes."""

    def __init__(self, secret):
        """A player in the room with this secret."""
        self.key, self.room, self.salt, self.count = mac(secret, b"GC4MAX seal 1"), mac(secret, b"GC4MAX room 1")[:16].hex(), os.urandom(16), 0

    def close(self, seat, to, plain, salt=None, count=None):
        """Seals a message."""
        self.count += 1
        salt, count = salt or self.salt, (count or self.count).to_bytes(8, "big")
        who = bytes([255 if to < 0 else to])
        return salt + count + who + AESGCM(mac(self.key, salt)).encrypt(bytes(4) + count, plain, b"GC4MAX" + bytes([seat]) + who)

    def open(self, seat, sealed):
        """Opens one. None when it is not genuine."""
        try:
            return AESGCM(mac(self.key, sealed[:16])).decrypt(bytes(4) + sealed[16:24], sealed[25:], b"GC4MAX" + bytes([seat]) + sealed[24:25])
        except InvalidTag:
            return None


def invitation(secret, places):
    """Writes an invitation. A place is an address and a port."""
    body = b"\1" + secret + bytes([len(places)])
    for host, port in places:
        try:
            part = b"\4" + socket.inet_pton(socket.AF_INET, host)
        except OSError:
            try:
                part = b"\6" + socket.inet_pton(socket.AF_INET6, host)
            except OSError:
                part = bytes([128 + len(host)]) + host.encode()
        body += part + port.to_bytes(2, "big")
    body += hashlib.sha256(body).digest()[:4]
    usual = base64.b32encode(body).decode().rstrip("=")
    return "GC4MAX" + usual.translate(str.maketrans("ABCDEFGHIJKLMNOPQRSTUVWXYZ234567", LETTERS))


class Program:
    """trace_seal.exe."""

    def __init__(self):
        """Starts it."""
        self.p = subprocess.Popen([OUT / "trace_seal.exe"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def __call__(self, *words):
        """Gives an order and returns the answer."""
        self.p.stdin.write(" ".join(map(str, words)) + "\n")
        self.p.stdin.flush()
        return self.p.stdout.readline().strip()

    def close(self):
        """Ends it. The exit code."""
        self.p.stdin.close()
        return self.p.wait(20)


def main():
    """Runs all parts. Returns 1 with a fault."""
    clock, faults = time.time(), 0
    source = ROOT / "port/pc"
    run("32", f'cl /nologo /std:c++20 /O2 /MT /EHsc /utf-8 /W4 /permissive- /DNOMINMAX "{ROOT}\\decomp\\tests\\trace_seal.cpp" "{source}\\seal.cpp" "{source}\\router.cpp" '
              "/Fe:trace_seal.exe /link bcrypt.lib ws2_32.lib iphlpapi.lib winhttp.lib")

    def expect(true, what):
        """Notes a fault unless `true`."""
        nonlocal faults
        print(f"{'ok  ' if true else 'FAIL'} {what}", flush=True)
        faults += not true
    ask, secret = Program(), os.urandom(16)
    other = Seal(secret)
    expect(ask("begin", secret.hex()) == other.room and ask("begin", "-") == "off" and ask("begin", secret[:15].hex()) == "off", "the room's name is the same, and no secret is no encryption")
    ask("begin", secret.hex())
    good, seen = True, set()
    for n in range(300):
        plain, seat, to = os.urandom(n * 27 % 8100), n % 4, n % 5 - 1
        sealed = bytes.fromhex(ask("close", seat, to, plain.hex() or "-"))
        good &= other.open(seat, sealed) == plain and other.open(seat ^ 1, sealed) is None and Seal(os.urandom(16)).open(seat, sealed) is None and len(sealed) == len(plain) + 41
        seen.add(sealed[:24])
        back = other.close(seat, to, plain)
        good &= ask("open", seat, max(to, 0), back.hex()) == (plain.hex() or "-") and ask("open", seat, max(to, 0), back.hex()) == "no"
    expect(good and len(seen) == 300, "300 messages: each side reads the other's, nobody without the secret does, none counts twice, and no nonce repeats")
    late = [other.close(1, -1, b"%d" % n) for n in range(3)]
    expect([ask("open", 1, 0, late[n].hex()) for n in (2, 0, 1)] == [b"2".hex(), "no", "no"], "an older message after a newer one does not count")
    expect(ask("open", 1, 0, other.close(1, -1, b"x", salt=os.urandom(16), count=5).hex()) == b"x".hex() and ask("open", 1, 0, other.close(1, -1, b"x", salt=os.urandom(16), count=2**64 - 1).hex()) != "no",
           "another player's numbers are his own")
    mine = ask("close", 0, -1, b"mine".hex())
    expect(ask("open", 2, 0, mine) == "no" and ask("open", 0, 0, mine) == "no", "the player's own messages, sent back to him, do not count")
    lists = [[("203.0.113.5", 47147)], [("203.0.113.5", 47148), ("192.168.1.20", 47147), ("2001:db8::7", 1), ("my-home.example", 65535)]]
    good = True
    for places in lists:
        theirs, ours = ask("write", secret.hex(), *(x for p in places for x in p)), invitation(secret, places)
        read = " ".join([secret.hex(), *(str(x) for p in places for x in p)])
        good &= theirs == ours and all(ask("read", t) == read for t in (ours, ours.lower(), f"come on: {ours}, now", f"GC4MAX is fun {ours}"))
    expect(good, f"invitations are written the same and read in every surrounding, {len(invitation(secret, lists[0]))} letters for one address")
    bad = [invitation(secret, [("a/b?c", 80)]), invitation(secret, [("x\ny", 80)]), invitation(secret, []), invitation(secret, [("1.2.3.4", 0)]), invitation(secret, [("1.2.3.4", 9)] * 9), "GC4MAX", "", "ABCDEF"]
    expect(all(ask("read", b.replace("\n", " ")) == "none" for b in bad), "strange names, no address, port 0, too many, and nothing at all are no invitation")
    expect(ask("damage", 30000) == "0", "30,000 messages and invitations with changes: none counts")
    table = {"203.0.113.5": 1, "8.8.8.8": 1, "100.63.255.255": 1, "100.64.0.1": 0, "100.127.9.9": 0, "100.128.0.1": 1, "10.1.2.3": 0, "172.15.0.1": 1, "172.16.0.1": 0, "172.31.9.9": 0, "172.32.0.1": 1,
             "192.168.0.1": 0, "169.254.1.1": 0, "127.0.0.1": 0, "0.0.0.0": 0, "224.0.0.1": 0, "255.255.255.255": 0, "": 0, "x": 0}
    expect(all(ask("public", a) == str(v) for a, v in table.items()), "which addresses can be reached from the internet")

    def router(what, want, check=lambda r: True, **more):
        """Asks a router that behaves like this."""
        r = Router(**more)
        ask("router", 47147, r.ask)
        state = ask("state")
        fine = state == want and check(r)
        ask("shut")
        until = time.time() + 3
        while r.open and time.time() < until:
            time.sleep(.05)
        expect(fine and not r.open, f"router, {what}: {state}, {len(r.orders)} orders" + ("" if fine else f" {r.orders}, wanted {want}") + (", port left open!" if r.open else ""))
        r.close()
    router("a usual one", "1 203.0.113.5 47147", lambda r: r.open == {47147: ("127.0.0.1", 47147, 3600)})
    router("ports only for ever", "1 203.0.113.5 47147", lambda r: r.open[47147][2] == 0, permanent=True)
    router("two ports are taken", "1 203.0.113.5 47149", lambda r: r.open == {47149: ("127.0.0.1", 47147, 3600)}, taken=(47147, 47148))
    router("a path without a slash", "1 203.0.113.5 47147", path="ctl")
    router("it refuses", "3 - 0", error=606)
    router("its address is shared", "4 - 0", lambda r: not any(o[1] == "AddPortMapping" for o in r.orders), address="100.70.1.2")
    router("behind another router", "4 - 0", address="192.168.0.7")
    router("no address", "4 - 0", address="")
    router("it points to another computer", "2 - 0", lambda r: not r.orders, elsewhere="http://127.0.0.2:80/desc.xml")
    router("it points to a file", "2 - 0", lambda r: not r.orders, elsewhere="file:///c:/x")
    router("noise", "2 - 0", lambda r: not r.orders, junk=True)
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as nobody:
        nobody.bind(("127.0.0.1", 0))
        ask("router", 47147, f"127.0.0.1:{nobody.getsockname()[1]}")
        expect(ask("state") == "2 - 0", "nobody answers")
    ask("shut")
    print("     this computer has", ask("home").replace(" ", " addresses at home, and one of its own on the internet: "))
    expect(ask.close() == 0, "it ends well")
    print(f"{faults} faults; {time.time() - clock:.0f}s")
    return int(bool(faults))


if __name__ == "__main__":
    raise SystemExit(main())
