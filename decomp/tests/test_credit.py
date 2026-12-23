"""The order of the screens: the original CGameTask::Update (00650E90) in the
emulator against decomp/src/credit.cpp as the arcade EXE compiles it.

    python decomp/tests/test_credit.py                    # 6,000 situations, 10 seconds
    python decomp/tests/test_credit.py --sources <folder> # another copy of decomp/src

Everything around the function is a fake that answers from its own arguments
and the number of the case, the same on both sides (trace_credit.cpp). Compared
are all actions with their arguments and order, the next screen, and what the
function writes into the game's data.
"""
import argparse
import csv
import pathlib
import re
import struct
import subprocess
import sys
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, run  # noqa: E402
from image import BASE, ROOT, Image  # noqa: E402

UPDATE, SIZE = 0x650E90, 11222
STACK, END, FAKES, HEAP = 0x10080000, 0x100F0000, 0x20000000, 0x30000000
SCREENS = ("CStampTask CEventRewardTask CTrophyRewardTask CCustomTask CSelectGameTask CMatchingTask CEventRegulationTask "
           "CSelectMusicTask CDifficultyTask CGameMainTask CResultLocalTask CResultEventSoloTask CResultTask CRewardTask "
           "CUnlockRewardTask CGameOverTask").split()
OBJECTS = ("Options CurrentSession GuideVoice Voice Motors Offers Event Rule LinkUp Avatars Common2D Inputs "
           "NavigatorOfGame").split()
NAMES = ("NO NAME", "", "PLAYER", "no name", "NO NAME2")
REGIONS = (-1, 0, 1, 2, 46, 47, 48, 9999, 10000)


def signed(v):
    """The lower 32 bits of a number, read as signed."""
    v &= 0xFFFFFFFF
    return v - (1 << 32) if v >> 31 else v


class Original:
    """The original CGameTask::Update() with fakes around it.
    A method with __ in its name answers the function of that name, one with free_ a function without a class.
    `t` is `this`, `a` the arguments, unsigned."""

    def __init__(self):
        """Loads the program and puts a fake in the place of every function that the task calls."""
        from capstone import CS_ARCH_X86, CS_MODE_32, Cs
        from unicorn import UC_ARCH_X86, UC_HOOK_BLOCK, UC_HOOK_CODE, UC_MODE_32, Uc
        image = Image()
        mu = self.mu = Uc(UC_ARCH_X86, UC_MODE_32)
        mu.mem_map(BASE, (len(image.mem) + 0xFFF) & ~0xFFF)
        mu.mem_write(BASE, image.mem)
        for at, size in ((0, 0x1000), (0x10000000, 0x100000), (FAKES, 0x100000), (HEAP, 0x100000)):
            mu.mem_map(at, size)
        self.md = Cs(CS_ARCH_X86, CS_MODE_32)
        self.table = next(a for a, (name, offset) in image.vtables().items() if name == "CGameTask@@" and not offset)
        self.object = {n: FAKES + 0x2000 * k for k, n in enumerate(OBJECTS)}
        self.at = {n: FAKES + 0x40000 + 0x2000 * k for k, n in enumerate(
            "task child players member room rules rank songs locked list numbers catalog text".split())}
        rows = list(csv.DictReader((ROOT / "decomp/functions.csv").open(encoding="utf-8")))
        known = {r["name"]: (int(r["address"], 16), int(r["size"])) for r in rows if r["name"]}
        sizes = {int(r["address"], 16): int(r["size"]) for r in rows}
        text = "".join((ROOT / "decomp/src" / f).read_text(encoding="utf-8") for f in ("credit.h", "flow.h", "selectgame.h"))
        for a, name in re.findall(r"// EXTERN: GC471 0x(\w+)\n\s+(\w+)\(\);", text):
            known.setdefault(f"{name}::{name}", (int(a, 16), sizes[int(a, 16)]))
        self.names = {}
        fakes = {n: lambda t, a, n=n: self.object[n] for n in OBJECTS}
        fakes |= {f"{s}::{s}": lambda t, a, s=s: self.do("new " + s) and 0 or t for s in SCREENS}
        fakes |= {k.replace("__", "::"): getattr(self, k) for k in dir(self) if "__" in k.strip("_") and k[0] != "_"}
        fakes |= {k[5:]: getattr(self, k) for k in dir(self) if k.startswith("free_")}
        extra = {"new": 0x63BD20, "delete": 0x63BD00, "sprintf": 0x505785, "Offers": 0x41A220, "Event": 0x416B30,
                 "Rule": 0x401260, "LinkUp": 0x63BB10, "Motors": 0x65A6D0, "Voice": 0x406EE0, "Avatars": 0x401300,
                 "NavigatorOfGame": 0x5B6040, "SwitchDown": 0x633620, "Region": 0x63BB40, "TrophyRewards": 0x669000,
                 "CompareText": 0x40CE30, "PlayerOf": 0x424FF0, "Options": 0x4011D0, "CurrentSession": 0x63BB00,
                 "CVibrationCtrl::Setup": 0x659F60, "NavigatorState::Begin": 0x5B6600, "NavigatorState::Reset": 0x5B78A0,
                 "LinkSetup::Enter": 0x55F0E0, "LinkSetup::OpenLocal": 0x55F420, "LinkSetup::OpenOnline": 0x55F780,
                 "LinkSetup::Leave": 0x55F750, "LinkSetup::Reach": 0x55F710, "LinkSetup::AllReached": 0x55F6E0,
                 "LinkSetup::Member": 0x55EF00, "LinkSetup::Room": 0x55EF30, "LinkSetup::Rules": 0x55EF60,
                 "TaskPlace::Start": 0x453A10}
        for name, fake in fakes.items():
            a = extra.get(name) or known.get(name, (None,))[0]
            if a is None:
                raise SystemExit(f"no address for {name}")
            pop = 0
            for i in self.md.disasm(image.bytes(a, sizes[a]), a):
                if i.mnemonic == "ret":
                    pop = int(i.op_str or "0", 0)
            self.names[a] = (fake, pop)
            mu.mem_write(a, b"\xc2" + struct.pack("<H", pop) if pop else b"\xc3")
            mu.hook_add(UC_HOOK_CODE, self.fake, begin=a, end=a)
        self.jumps = {i.address + i.size: (i.address, int(i.op_str, 16)) for i in self.md.disasm(image.bytes(UPDATE, 0x2BD6), UPDATE)
                      if i.mnemonic[0] == "j" and i.mnemonic != "jmp"}
        self.seen, self.last = set(), 0
        mu.hook_add(UC_HOOK_BLOCK, self.block, begin=UPDATE, end=UPDATE + SIZE)

    def block(self, mu, at, size, _):
        """Called for each piece of code without a jump. Notes which way a conditional jump went."""
        if self.last in self.jumps:
            self.seen.add((self.last, at))
        self.last = at + size

    def fake(self, mu, at, size, _):
        """Called at the start of a replaced function. Answers it. An error is kept for case()."""
        from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_ESP
        run_, pop = self.names[at]
        stack = struct.unpack("<12I", mu.mem_read(mu.reg_read(UC_X86_REG_ESP) + 4, 48))
        try:
            answer = run_(mu.reg_read(UC_X86_REG_ECX), stack)
        except Exception as e:                      # not to be lost inside the emulator
            self.error = self.error or e
            answer = 0
        self.last = 0
        mu.reg_write(UC_X86_REG_EAX, int(answer or 0) & 0xFFFFFFFF)

    # ---- the fakes, as in trace_credit.cpp
    def ask(self, text):
        """The answer to a question: a number made from its text and the number of the case."""
        h = 2166136261 ^ self.number * 2654435761 & 0xFFFFFFFF
        for c in text.encode():
            h = (h ^ c) * 16777619 & 0xFFFFFFFF
        h ^= h >> 15
        h = h * 0x85EBCA6B & 0xFFFFFFFF
        return h ^ h >> 13

    def do(self, text):
        """Notes an action and returns a number for it."""
        self.out.append(text)
        return self.ask(text)

    def text(self, at):
        """The text at an address, "-" for none."""
        return bytes(self.mu.mem_read(at, 200)).split(b"\0")[0].decode("latin1") if at else "-"

    def put(self, at, *values):
        """Writes numbers of 32 bits one after the other."""
        self.mu.mem_write(at, struct.pack(f"<{len(values)}I", *(v & 0xFFFFFFFF for v in values)))

    def get(self, at):
        """The signed number at an address."""
        return signed(struct.unpack("<I", self.mu.mem_read(at, 4))[0])

    def free_new(self, t, a):
        """A new block of memory."""
        self.heap += a[0] + 15 & ~15
        return self.heap - (a[0] + 15 & ~15)

    def free_delete(self, t, a):
        """Freed memory is not used again."""
        pass

    def free_sprintf(self, t, a):
        """Formats one text or one number, all that the function needs."""
        form = self.text(a[1])
        self.mu.mem_write(a[0], (form % (self.text(a[2]) if "s" in form else signed(a[2]))).encode("latin1") + b"\0")

    def free_CompareText(self, t, a):
        """-1, 0 or 1, by the letters."""
        x, y = self.text(a[0]), self.text(a[1])
        return (x > y) - (x < y)

    def free_SwitchDown(self, t, a):
        """Whether a switch is down, in half of the cases."""
        return self.ask(f"SwitchDown {signed(a[0])}") % 2

    def free_Region(self, t, a):
        """The version of the game, 0 to 3."""
        return self.ask("Region") % 4

    def free_PlayerOf(self, t, a):
        """One of the players in the game's data, 64 bytes apart."""
        return self.at["players"] + 64 * signed(a[0])

    def free_TrophyRewards(self, t, a):
        """Whether there are rewards for trophies, in half of the cases."""
        return self.ask(f"TrophyRewards {int(a[0] != 0)} {signed(a[1])} {signed(a[2])} {int(a[3] == self.object['CurrentSession'])}") % 2

    def Campaign__HasStamps(self, t, a):
        """Whether there are stamps, in half of the cases."""
        return self.ask("HasStamps") % 2

    def EventInfo__NewRewards(self, t, a):
        """Whether there are rewards of an event, in half of the cases."""
        return self.ask(f"NewRewards {int(a[0] != 0)} {signed(a[1])} {signed(a[2])} {int(a[3] == self.object['CurrentSession'])}") % 2

    def CNesysCommTask__SignedIn(self, t, a):
        """A card in three of four cases, else a guest."""
        return self.ask("SignedIn") % 4 != 0

    def CNesysCommTask__Vibration(self, t, a):
        """The strength saved with the card, -1 to 2."""
        return self.ask("Vibration") % 4 - 1

    def CNesysCommTask__TrophiesSeen(self, t, a):
        """0 to 4 trophies at the last game."""
        return self.ask("TrophiesSeen") % 5

    def CNesysCommTask__TrophyCount(self, t, a):
        """0 to 4 trophies now."""
        return self.ask("TrophyCount") % 5

    def vector(self, at, count, size, items):
        """Writes a std::vector with `count` items of `size` bytes that are already at `items`. Returns its address."""
        self.put(at, 0, 0, 0, items, items + count * size, items + count * size)
        return at

    def CNesysCommTask__WaitingRewards(self, t, a):
        """Up to two rewards, with nothing in them."""
        n = self.ask("WaitingRewards") % 3
        return self.vector(a[0], n, 72, self.free_new(0, (72 * n,)))

    def CNesysCommTask__EventPoints(self, t, a):
        """Points below 100,000, in one of eight cases any number."""
        v = self.ask("EventPoints")
        return v if self.ask("EventPoints big") % 8 == 0 else v % 100000

    def CNesysCommTask__Name(self, t, a):
        """The name on the card, always PLAYER."""
        self.mu.mem_write(self.at["text"], b"PLAYER\0")
        return self.at["text"]

    def CNesysCommTask__CopyCard(self, t, a):
        """Writes always the same number of the card and says yes."""
        self.mu.mem_write(a[0], b"0123456789ABCDEF\0")
        return 1

    def CNesysCommTask__OwnEventRank(self, t, a):
        """The player's place in the event, below 1000. None in half of the cases."""
        self.put(self.at["rank"], self.ask("place") % 1000)
        return self.at["rank"] if self.ask("OwnEventRank") % 2 else 0

    def CNesysCommTask__RequestState(self, t, a):
        """4, no such request any more, or in one of five cases 3, failed."""
        return 4 if self.ask(f"RequestState {signed(a[0])}") % 5 else 3

    def CNesysCommTask__IsBusy(self, t, a):
        """Yes in one of five cases."""
        return self.ask("IsBusy") % 5 == 0

    def CNesysCommTask__Songs(self, t, a):
        """Up to three songs that the player may choose."""
        n = self.ask("Songs") % 4
        for i in range(n):
            self.put(self.at["list"] + 8 * i, self.ask(f"Songs {i}") % 900, 0)
        return self.vector(self.at["songs"], n, 8, self.at["list"])

    def CNesysCommTask__LockedSongs(self, t, a):
        """Up to three songs that are still locked."""
        n = self.ask("LockedSongs") % 4
        for i in range(n):
            self.put(self.at["numbers"] + 4 * i, self.ask(f"LockedSongs {i}") % 900)
        return self.vector(self.at["locked"], n, 4, self.at["numbers"])

    def count(self, name, a):
        """A number for a song and a difficulty."""
        return self.ask(f"{name} {signed(a[0])} {signed(a[1])}")

    def CNesysCommTask__ClearCount(self, t, a):
        """0 to 2."""
        return self.count("ClearCount", a) % 3

    def CNesysCommTask__NoMissCount(self, t, a):
        """0 to 2."""
        return self.count("NoMissCount", a) % 3

    def CNesysCommTask__FullChainCount(self, t, a):
        """0 to 2."""
        return self.count("FullChainCount", a) % 3

    def CNesysCommTask__PerfectCount(self, t, a):
        """0 to 2."""
        return self.count("PerfectCount", a) % 3

    def CNesysCommTask__BestRank(self, t, a):
        """-1 for none, else up to 2."""
        return self.count("BestRank", a) % 4 - 1

    def CNesysCommTask__BestMedal(self, t, a):
        """-1 for none, else up to 3."""
        return self.count("BestMedal", a) % 5 - 1

    def CNesysCommTask__RegionMet(self, t, a):
        """How often players of a region were met, 0 to 8."""
        return self.ask(f"RegionMet {signed(a[0])}") % 9

    def LinkSetup__AllReached(self, t, a):
        """Whether all cabinets are at a point, in half of the cases."""
        return self.ask(f"AllReached {signed(a[0])}") % 2

    def LinkSetup__Room(self, t, a):
        """The room of the linked cabinets: the own place, 0 to 3, and 0 to 4 members."""
        self.put(self.at["room"], 0, self.ask("own") % 4, self.ask("members") % 5)
        return self.at["room"]

    def LinkSetup__Rules(self, t, a):
        """The rules of the room, with any number of songs."""
        self.mu.mem_write(self.at["rules"] + 0xE, struct.pack("<H", self.ask("stages") % 65536))
        return self.at["rules"]

    def LinkSetup__Member(self, t, a):
        """One of the other players: avatar, title, region, third number and a name of NAMES."""
        m, i = self.at["member"], signed(a[0])
        place = self.ask(f"region {i}") % 27
        self.put(m, self.ask(f"avatar {i}"), self.ask(f"title {i}"))
        self.put(m + 0x1C, REGIONS[place] if place < 9 else 10000 + place - 9, 0, self.ask(f"third {i}"))
        self.mu.mem_write(m + 0x44, NAMES[self.ask(f"name {i}") % 5].encode() + b"\0")
        return m

    def CGameData__IsEvent(self, t, a):
        """Whether it is an event game, in half of the cases."""
        return self.ask("IsEvent") % 2

    def CGameData__StagesLeft(self, t, a):
        """-1 to 2 songs left."""
        return self.ask("StagesLeft") % 4 - 1

    def CSeqTaskBase__ChildCount(self, t, a):
        """0 or 1 screen is open."""
        return self.ask("ChildCount") % 2

    def CSeqTaskBase__HasChild(self, t, a):
        """Yes in one of three cases."""
        return self.ask(f"HasChild {a[0]}") % 3 == 0

    def CSeqTaskBase__Child(self, t, a):
        """The open screen, none in one of three cases."""
        return self.at["child"] if self.ask(f"Child {a[0]}") % 3 else 0

    def CVibrationCtrl__Setup(self, t, a):
        """Notes the call and answers with 13, -1, 0 or 5."""
        return (13, -1, 0, 5)[self.do(f"Motors {signed(a[0])}") % 4]

    def CSoundManager__LoadListedMusic(self, t, a):
        """Notes the call. It works in half of the cases."""
        return self.do(f"LoadListedMusic {a[0]} {a[1] & 255}") % 2

    def CSoundManager__MusicRequested(self, t, a):
        """Notes the question and gives no answer, which reads as 0."""
        self.do("MusicRequested")

    def CSoundManager__MusicLoading(self, t, a):
        """Notes the question. Yes in half of the cases."""
        return self.do("MusicLoading") % 2

    def CSoundManager__SeekMusic(self, t, a):
        """Notes the place in the music."""
        self.do(f"SeekMusic {signed(a[0])}")

    def CSoundManager__StartMusic(self, t, a):
        """Notes the start."""
        self.do(f"StartMusic {signed(a[0])} {a[1] & 255}")

    def CSoundManager__Stop(self, t, a):
        """Notes the stop."""
        self.do(f"Stop {signed(a[0])} {signed(a[1])}")

    def CSoundManager__DropMusic(self, t, a):
        """Notes that the music is dropped."""
        self.do("DropMusic")

    def CabinetLights__Idle(self, t, a):
        """Notes the lights."""
        self.do(f"Idle {a[0]}")

    def NavigatorState__Begin(self, t, a):
        """Notes the beginning."""
        self.do("Navigator begin")

    def NavigatorState__Reset(self, t, a):
        """Notes the reset."""
        self.do("Navigator reset")

    def LinkSetup__Enter(self, t, a):
        """Notes how the player enters a linked game: card, name, numbers and points."""
        points = struct.unpack("<q", struct.pack("<II", a[9], a[10]))[0]
        self.do(f"Link enter {self.text(a[0])} {signed(a[1])} {signed(a[2])} {signed(a[3])} {self.text(a[4])} "
                f"{signed(a[5])} {signed(a[6])} {signed(a[7])} {signed(a[8])} {points}")

    def LinkSetup__OpenLocal(self, t, a):
        """Notes that a room in the hall is opened. Any number is the answer."""
        return self.do("Link local")

    def LinkSetup__OpenOnline(self, t, a):
        """Notes that a room in the network is opened. Any number is the answer."""
        return self.do("Link online")

    def LinkSetup__Leave(self, t, a):
        """Notes the end of the linked game."""
        self.do("Link leave")

    def LinkSetup__Reach(self, t, a):
        """Notes the point that this cabinet has reached. Any number is the answer."""
        return self.do(f"Link reach {signed(a[0])}")

    def CCommon2DTask__ShowVersusWait(self, t, a):
        """Notes that the waiting sign appears."""
        self.do("ShowVersusWait")

    def CCommon2DTask__HideVersusWait(self, t, a):
        """Notes that the waiting sign goes away."""
        self.do("HideVersusWait")

    def CInputManager__GuardOn(self, t, a):
        """Notes that buttons are ignored from now on."""
        self.do("GuardOn")

    def CInputManager__GuardOff(self, t, a):
        """Notes that buttons count again."""
        self.do("GuardOff")

    def CNesysCommTask__ChooseGame(self, t, a):
        """Notes the kind of game. The answer is 0 or 1."""
        return self.do(f"ChooseGame {signed(a[0])}") % 2

    def CNesysCommTask__SetRegionMet(self, t, a):
        """Notes the new number for a region."""
        self.do(f"SetRegionMet {signed(a[0])} {signed(a[1])}")

    def player(self, t):
        """The name in the log for a player at an address."""
        return f"Player {(t - self.at['players']) // 64}"

    def CPlayerData__FillFromSession(self, t, a):
        """Notes that a player gets the data of the card."""
        self.do(f"{self.player(t)} fill")

    def CPlayerData__SetName(self, t, a):
        """Notes the name."""
        self.do(f"{self.player(t)} name '{self.text(a[0])}'")

    def CPlayerData__SetAvatarId(self, t, a):
        """Notes the avatar."""
        self.do(f"{self.player(t)} avatar {signed(a[0])}")

    def CPlayerData__SetTitleId(self, t, a):
        """Notes the title."""
        self.do(f"{self.player(t)} title {signed(a[0])}")

    def CPlayerData__SetThird(self, t, a):
        """Notes the third number."""
        self.do(f"{self.player(t)} third {signed(a[0])}")

    def CGameData__AddStages(self, t, a):
        """Notes how many songs are added."""
        self.do(f"AddStages {signed(a[0])}")

    def CGameData__SetStageCount(self, t, a):
        """Notes the number of songs."""
        self.do(f"SetStageCount {signed(a[0])}")

    def CGameData__UseStages(self, t, a):
        """Notes how many songs are used up. The answer is 0 or 1."""
        return self.do(f"UseStages {signed(a[0])}") % 2

    def TaskPlace__Start(self, t, a):
        """Notes the start of a screen with its place and name. It fails in one of four cases."""
        return a[0] if self.do(f"Start {self.get(t)} {self.get(t + 4)} {self.text(self.get(t + 8))}") % 4 else 0

    def CSeqTaskBase__Join(self, t, a):
        """Notes the call."""
        self.do("Join")

    def CSeqTaskBase__Update(self, t, a):
        """Notes the call."""
        self.do("Update")

    def CSeqTaskBase__Close(self, t, a):
        """Notes the call."""
        self.do("Close")

    def case(self, number):
        """Makes one situation and runs the function once in it.
        Returns the actions as lines, then a line with the next screen and what stands in the game's data."""
        from unicorn.x86_const import UC_X86_REG_EBP, UC_X86_REG_ECX, UC_X86_REG_EIP, UC_X86_REG_ESP
        self.number, self.out, self.error, self.heap, self.last = number, [], None, HEAP, 0
        ask, task, game = self.ask, self.at["task"], self.object["Options"]
        self.put(task, self.table)
        self.put(task + 0xA4, 14 if number % 2 else number // 2 % 27,
                 3 if number % 2 else 2 if ask("step") % 9 == 0 else 1 if ask("step") % 2 else 3)
        self.put(game + 0xCB0, 7, 7, ask("controllers") % 7, ask("avatarId"), ask("titleId"), 0, 77, 0, 77)
        self.put(game + 0xD00, 5, 5, 5, 5, 5, 5, 5)
        self.put(game + 0xD28, ask("keysEarned") % 100, 9, ask("eventPointsBefore") % 1000)
        self.put(self.object["Offers"] + 0xD4, ask("soloKeys") % 50, ask("linkKeys") % 50, ask("eventKeys") % 50)
        self.put(self.object["Rule"] + 0x40, ask("rule vibration") % 9)
        self.put(self.object["Rule"] + 0x54, ask("rule stages") % 9)
        self.put(self.object["Rule"] + 0x8C, ask("alternate") % 3 == 0)
        self.put(self.object["Event"] + 0x104, ask("event"))
        self.put(self.object["Avatars"] + 8, ask("songCount") % 5, self.at["catalog"])
        for i in range(4):
            self.put(self.at["catalog"] + 180 * i, 100 + i)
            self.put(self.at["catalog"] + 180 * i + 0x64, 4 + ask(f"kind {i}") % 5)
        mu = self.mu
        self.put(STACK, END)
        for register, value in ((UC_X86_REG_ESP, STACK), (UC_X86_REG_ECX, task), (UC_X86_REG_EBP, 0)):
            mu.reg_write(register, value)
        mu.emu_start(UPDATE, END, count=3000000)
        if self.error:
            raise self.error
        if mu.reg_read(UC_X86_REG_EIP) != END or mu.reg_read(UC_X86_REG_ESP) != STACK + 4:
            raise RuntimeError(f"case {number} did not return cleanly")
        g = [self.get(game + o) for o in (0xCC8, 0xCD0, 0xCB0, 0xCB4, 0xD28, 0xD2C, 0xD30, 0xD00, 0xD04, 0xD08, 0xD0C, 0xD10, 0xD14, 0xD18)]
        return [*self.out, "= {} {}, {} {} {} {}, {} {} {}, {} {} {} {} {} {} {}".format(
            self.get(task + 0xA4), self.get(task + 0xA8), *g)]


def part(first, count, program):
    """Compares `count` cases from `first` on. `program` is the path of trace_credit.exe.
    Returns the number of cases, of actions, [(case, line of the original, our line)], the ways taken and all jumps."""
    done = subprocess.run([program, str(first), str(count)], capture_output=True, text=True, encoding="latin1")
    if done.returncode:
        raise SystemExit(f"{program} stopped with {done.returncode & 0xFFFFFFFF:08x}")
    theirs = [x.split("\n")[1:-1] for x in done.stdout.split("case ")[1:]]
    original, different, actions = Original(), [], 0
    for k, mine in enumerate(theirs):
        want = original.case(first + k)
        actions += len(want) - 1
        if want != mine:
            line = next((i for i, (a, b) in enumerate(zip(want, mine)) if a != b), min(len(want), len(mine)))
            different.append((first + k, (want + ["nothing"])[line], (mine + ["nothing"])[line]))
    return len(theirs), actions, different, original.seen, original.jumps


def main():
    """Proves that both sides do the same in every situation. Returns 1 when one differs, else 0."""
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cases", type=int, default=6000)
    p.add_argument("--sources", default=str(ROOT / "decomp/src"))
    p.add_argument("--jobs", type=int, default=6)
    a = p.parse_args()
    folder = pathlib.Path(a.sources).resolve()
    name = "trace_credit" if folder == ROOT / "decomp/src" else "trace_credit_other"
    work = OUT / name                       # the fakes include the headers of the same folder
    (work / "tests").mkdir(parents=True, exist_ok=True)
    test = (ROOT / "decomp/tests/trace_credit.cpp").read_text(encoding="utf-8").replace('"../src/', f'"{folder.as_posix()}/')
    (work / "trace_credit.cpp").write_text(test, encoding="utf-8")
    old = "/DOLD_LINK " if "int unknown11)" in (folder / "flow.h").read_text(encoding="utf-8") else ""
    run("32", f'cl /nologo /std:c++20 /permissive /fp:strict /EHsc /utf-8 /bigobj /W0 /MT /O2 {old}/Fo:"{work}\\\\" '
              f'/FI"{ROOT}\\port\\flow\\prefix.h" "{work}\\trace_credit.cpp" "{folder}\\credit.cpp" /Fe:{name}.exe')
    step = -(-a.cases // a.jobs)
    with ProcessPoolExecutor(a.jobs) as pool:
        parts = list(pool.map(part, range(0, a.cases, step), [step] * a.jobs, [str(OUT / (name + ".exe"))] * a.jobs))
    cases, actions = sum(x[0] for x in parts), sum(x[1] for x in parts)
    different = [d for x in parts for d in x[2]]
    seen, jumps = set().union(*(x[3] for x in parts)), parts[0][4]
    missed = [f"{at:08x} {'taken' if to == target else 'not taken'}"
              for end, (at, target) in sorted(jumps.items()) for to in (target, end) if (end, to) not in seen]
    print(f"{cases} cases, {actions} actions, {len(different)} different")
    for number, want, have in different[:8]:
        print(f"  case {number}: the original does \"{want}\", this build \"{have}\"")
    print(f"branches: {2 * len(jumps) - len(missed)} of {2 * len(jumps)} directions, missed: {', '.join(missed) or 'none'}")
    return int(bool(different))


if __name__ == "__main__":
    raise SystemExit(main())
