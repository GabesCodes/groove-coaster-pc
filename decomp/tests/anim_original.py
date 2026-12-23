"""The original's movie player in the emulator, with a fake graphics device that writes down what it is told to draw.

Used by test_movies.py. The whole library runs as it is in the binary: reading the movie file, the
playhead, scripts, labels, text layout and the drawing code. Only Windows, Direct3D and the shader
file around it are fakes. What comes out is a list of triangles for every step, with the place on the
canvas, the part of the picture, the colors and the blending.
"""
import ctypes
import functools
import pathlib
import struct
import sys
import zlib

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "decomp/tools"))
from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_MEM_INVALID, UC_MODE_32, Uc, UcError  # noqa: E402
from unicorn.x86_const import (UC_X86_REG_EAX, UC_X86_REG_EBP, UC_X86_REG_ECX, UC_X86_REG_EIP,  # noqa: E402
                               UC_X86_REG_ESP, UC_X86_REG_FPCW, UC_X86_REG_MXCSR, UC_X86_REG_ST0)

from emulator import GAME_FPCW  # noqa: E402
from image import BASE, Image  # noqa: E402

STACK, RETURN, HEAP, HEAP_SIZE, STUBS, SCRATCH = 0x100F0000, 0x100FF000, 0x20000000, 0x10000000, 0x60000000, 0x10100000
WIDTH, HEIGHT = 720, 1280

# The methods of IDirect3DDevice9 in order, with the number of their arguments and `this`.
DEVICE = """QueryInterface/3 AddRef/1 Release/1 TestCooperativeLevel/1 GetAvailableTextureMem/1 EvictManagedResources/1 GetDirect3D/2
GetDeviceCaps/2 GetDisplayMode/3 GetCreationParameters/2 SetCursorProperties/4 SetCursorPosition/4 ShowCursor/2
CreateAdditionalSwapChain/3 GetSwapChain/3 GetNumberOfSwapChains/1 Reset/2 Present/5 GetBackBuffer/5 GetRasterStatus/3
SetDialogBoxMode/2 SetGammaRamp/4 GetGammaRamp/3 CreateTexture/9 CreateVolumeTexture/10 CreateCubeTexture/8 CreateVertexBuffer/7
CreateIndexBuffer/7 CreateRenderTarget/9 CreateDepthStencilSurface/9 UpdateSurface/5 UpdateTexture/3 GetRenderTargetData/3
GetFrontBufferData/3 StretchRect/6 ColorFill/4 CreateOffscreenPlainSurface/7 SetRenderTarget/3 GetRenderTarget/3
SetDepthStencilSurface/2 GetDepthStencilSurface/2 BeginScene/1 EndScene/1 Clear/7 SetTransform/3 GetTransform/3 MultiplyTransform/3
SetViewport/2 GetViewport/2 SetMaterial/2 GetMaterial/2 SetLight/3 GetLight/3 LightEnable/3 GetLightEnable/3 SetClipPlane/3
GetClipPlane/3 SetRenderState/3 GetRenderState/3 CreateStateBlock/3 BeginStateBlock/1 EndStateBlock/2 SetClipStatus/2
GetClipStatus/2 GetTexture/3 SetTexture/3 GetTextureStageState/4 SetTextureStageState/4 GetSamplerState/4 SetSamplerState/4
ValidateDevice/2 SetPaletteEntries/3 GetPaletteEntries/3 SetCurrentTexturePalette/2 GetCurrentTexturePalette/2 SetScissorRect/2
GetScissorRect/2 SetSoftwareVertexProcessing/2 GetSoftwareVertexProcessing/1 SetNPatchMode/2 GetNPatchMode/1 DrawPrimitive/4
DrawIndexedPrimitive/7 DrawPrimitiveUP/5 DrawIndexedPrimitiveUP/9 ProcessVertices/7 CreateVertexDeclaration/3
SetVertexDeclaration/2 GetVertexDeclaration/2 SetFVF/2 GetFVF/2 CreateVertexShader/3 SetVertexShader/2 GetVertexShader/2
SetVertexShaderConstantF/4 GetVertexShaderConstantF/4 SetVertexShaderConstantI/4 GetVertexShaderConstantI/4
SetVertexShaderConstantB/4 GetVertexShaderConstantB/4 SetStreamSource/5 GetStreamSource/5 SetStreamSourceFreq/3
GetStreamSourceFreq/3 SetIndices/2 GetIndices/2 CreatePixelShader/3 SetPixelShader/2 GetPixelShader/2 SetPixelShaderConstantF/4
GetPixelShaderConstantF/4 SetPixelShaderConstantI/4 GetPixelShaderConstantI/4 SetPixelShaderConstantB/4 GetPixelShaderConstantB/4
DrawRectPatch/4 DrawTriPatch/4 DeletePatch/2 CreateQuery/3"""
RESOURCE = "QueryInterface/3 AddRef/1 Release/1 GetDevice/2 SetPrivateData/5 GetPrivateData/4 FreePrivateData/2 SetPriority/2 GetPriority/1 PreLoad/1 GetType/1"
TEXTURE = RESOURCE + (" SetLOD/2 GetLOD/1 GetLevelCount/1 SetAutoGenFilterType/2 GetAutoGenFilterType/1 GenerateMipSubLevels/1 GetLevelDesc/3"
                      " GetSurfaceLevel/3 LockRect/5 UnlockRect/2 AddDirtyRect/2")
SURFACE = RESOURCE.replace("PreLoad/1 GetType/1", "PreLoad/1 GetType/1 GetContainer/3 GetDesc/2 LockRect/4 UnlockRect/1 GetDC/2 ReleaseDC/2")
BUFFER = RESOURCE + " Lock/5 Unlock/1 GetDesc/2"
OTHER = "QueryInterface/3 AddRef/1 Release/1"
# ID3DXEffect, only what the library calls: byte offset, name, arguments.
EFFECT = {0: "QueryInterface/3", 4: "AddRef/1", 8: "Release/1", 0x24: "GetParameterByName/3", 0x34: "GetTechniqueByName/2",
          0x88: "SetVector/3", 0x98: "SetMatrix/3", 0xE8: "SetTechnique/2", 0xFC: "Begin/3", 0x100: "BeginPass/2",
          0x104: "CommitChanges/1", 0x108: "EndPass/1", 0x10C: "End/1", 0x114: "OnLostDevice/1", 0x118: "OnResetDevice/1"}


def signed(v):
    """A number of 32 bits read as signed."""
    return v - (1 << 32) if v >> 31 else v


class Fault(Exception):
    """Something in the emulator that the test does not expect. The text says what and where."""

    pass


class Emulator:
    """The binary with a heap and imports that are answered here."""

    image = None

    def __init__(self):
        """Loads the program and answers its imports, its memory functions and the runtime's data of a thread."""
        Emulator.image = Emulator.image or Image()
        mu = self.mu = Uc(UC_ARCH_X86, UC_MODE_32)
        mu.mem_map(BASE, (len(self.image.mem) + 0xFFF) & ~0xFFF)
        mu.mem_write(BASE, self.image.mem)
        mu.mem_map(0, 0x1000)                   # fs:[0] of the exception frames
        mu.mem_map(0x10000000, 0x200000)
        mu.mem_map(HEAP, HEAP_SIZE)
        mu.mem_map(STUBS, 0x10000)
        mu.mem_write(STUBS, b"\xcc" * 0x10000)
        self.top, self.free, self.sizes = HEAP + 16, {}, {}
        self.stubs, self.known = [], {}
        for at, name in self.image.imports.items():
            self.u32(at, self.stub("import " + name, functools.partial(self.imported, name)))
        mu.hook_add(UC_HOOK_CODE, self.serve, begin=STUBS, end=STUBS + 0x10000)
        mu.hook_add(UC_HOOK_MEM_INVALID, self.invalid)
        mu.reg_write(UC_X86_REG_MXCSR, 0x1F80)
        self.fault = None
        for address in (0x5055E7, 0x5055F7):    # checks of the library, never right
            self.replace(address, self.broken)
        # The runtime's own memory functions, which take their arguments from the caller's stack.
        for address, answer in {0x507188: self.alloc, 0x5056E9: self.alloc, 0x505B6E: self.release, 0x5056CF: self.release,
                                0x508CD5: self.realloc, 0x63BD20: self.alloc, 0x63BCE0: self.alloc,
                                0x63BD00: self.release, 0x63BCC0: self.release}.items():
            self.replace(address, lambda f=answer, n=2 if address == 0x508CD5 else 1: (f(*self.args(n)) or 0, 0))

        # The runtime's data of the only thread.
        for address in (0x51163D, 0x5116B8):    # hides pointers
            self.replace(address, lambda: (self.args(1)[0], 0))
        for address in (0x513A3E, 0x50512F):    # locks, atexit
            self.replace(address, lambda: (0, 0))
        thread = self.alloc(0x214)
        self.mu.mem_write(thread, b"\0" * 0x214)
        self.call(0x5117E1, 0, thread, 0)
        for address in (0x5118C8, 0x511941):
            self.replace(address, lambda: (thread, 0))

    # ---- memory
    def read(self, at, n):
        """`n` bytes from `at`."""
        return bytes(self.mu.mem_read(at, n))

    def u32(self, at, value=None):
        """Reads the unsigned number at `at`, or writes `value` there and returns None."""
        if value is None:
            return struct.unpack("<I", self.mu.mem_read(at, 4))[0]
        self.mu.mem_write(at, struct.pack("<I", value & 0xFFFFFFFF))

    def string(self, at, wide=False):
        """The text at `at` up to its zero: bytes, or str when it is `wide`."""
        out, step = b"", 2 if wide else 1
        while True:
            piece = self.read(at, 64)
            for k in range(0, 64, step):
                if piece[k:k + step] == b"\0" * step:
                    out += piece[:k]
                    return out.decode("utf-16le") if wide else out
            out += piece
            at += 64

    def alloc(self, size):
        """The address of a new block of at least `size` bytes, not cleared."""
        size = max(16, (size + 15) & ~15)
        free = self.free.get(size)
        if free:
            at = free.pop()
        else:
            at, self.top = self.top, self.top + size + 16
            if self.top > HEAP + HEAP_SIZE:
                raise MemoryError
        self.sizes[at] = size
        return at

    def place(self, data):
        """The address of a new block with `data` and a zero behind it."""
        at = self.alloc(len(data) + 1)
        self.mu.mem_write(at, data + b"\0")
        return at

    def release(self, at):
        """Gives a block back. Addresses that are not blocks are ignored."""
        size = self.sizes.pop(at, None)
        if size is not None:
            self.free.setdefault(size, []).append(at)

    def realloc(self, at, size):
        """Makes a block bigger, which may move it. 0 for `at` asks for a new one."""
        return self.win_HeapReAlloc(0, 0, at, size) if at else self.alloc(size)

    # ---- fakes
    def stub(self, name, answer):
        """An address that, when the program calls it, runs `answer`.
        `answer` returns (value for eax or None to leave it, number of arguments to take from the stack)."""
        self.stubs.append((name, answer))
        return STUBS + 16 * (len(self.stubs) - 1)

    def replace(self, address, answer):
        """A function of the binary answered here."""
        to = self.stub(f"{address:08x}", answer)
        self.mu.mem_write(address, b"\xe9" + struct.pack("<i", to - address - 5))

    def args(self, n, skip=0):
        """The `n` arguments of the call that is being answered, after the first `skip`, as unsigned numbers."""
        return struct.unpack(f"<{n}I", self.mu.mem_read(self.mu.reg_read(UC_X86_REG_ESP) + 4 + 4 * skip, 4 * n)) if n else ()

    def serve(self, mu, address, size, data):
        """Called by the emulator when the program reaches a stub: answers and returns to the caller."""
        name, answer = self.stubs[(address - STUBS) // 16]
        try:
            value, pop = answer()
        except Exception as e:                  # an exception cannot pass through the emulator
            self.fault = self.fault or Fault(f"{name}: {type(e).__name__} {e}, called from {self.u32(mu.reg_read(UC_X86_REG_ESP)):08x}")
            mu.emu_stop()
            return
        stack = mu.reg_read(UC_X86_REG_ESP)
        back = struct.unpack("<I", mu.mem_read(stack, 4))[0]
        if value is not None:
            mu.reg_write(UC_X86_REG_EAX, value & 0xFFFFFFFF)
        mu.reg_write(UC_X86_REG_ESP, stack + 4 + 4 * pop)
        mu.reg_write(UC_X86_REG_EIP, back)

    def invalid(self, mu, access, address, size, value, data):
        """Called by the emulator for memory that does not exist. Notes the place and stops."""
        self.fault = self.fault or Fault(f"memory {address:08x} touched at {mu.reg_read(UC_X86_REG_EIP):08x}, frame {mu.reg_read(UC_X86_REG_EBP):08x}")
        return False

    def broken(self):
        """The answer for calls that must never happen: fails."""
        raise Fault("a check of the library failed")

    def imported(self, name):
        """Answers a function of Windows with the method `win_` and its name, whose parameters are the arguments."""
        method = getattr(self, "win_" + name, None)
        if method is None:
            raise Fault("nobody answers " + name)
        n = method.__code__.co_argcount - 1
        value = method(*self.args(n))
        return (0 if value is None else value), n

    def object(self, name, methods, answer):
        """A COM object: its methods come here as answer(method, arguments)."""
        if isinstance(methods, str):
            methods = {4 * k: m for k, m in enumerate(methods.split())}
        if name not in self.known:
            table = self.alloc(4 * 128)
            unknown = self.stub(name + " unknown method", self.broken)
            for k in range(128):
                self.u32(table + 4 * k, unknown)
            for offset, method in methods.items():
                called, n = method.split("/")

                def reply(called=called, n=int(n), answer=answer):
                    """Takes the method's arguments from the stack and asks `answer`. None counts as 0."""
                    a = self.args(n)
                    value = answer(called, a)
                    return (0 if value is None else value), n
                self.u32(table + offset, self.stub(f"{name}::{called}", reply))
            self.known[name] = table
        at = self.alloc(32)
        self.u32(at, self.known[name])
        return at

    def call(self, address, this=0, *args):
        """Runs a function of the binary until it returns. Python floats are passed as floats.
        Returns eax, unsigned. Raises Fault when anything goes wrong on the way."""
        mu = self.mu
        self.fault = None
        stack = mu.reg_read(UC_X86_REG_ESP)
        stack = STACK if not 0x10000000 < stack <= STACK else stack - 0x400
        words = [struct.unpack("<I", struct.pack("<f", a))[0] if isinstance(a, float) else a & 0xFFFFFFFF for a in args]
        mu.mem_write(stack, struct.pack(f"<{len(words) + 1}I", RETURN, *words))
        mu.reg_write(UC_X86_REG_ESP, stack)
        mu.reg_write(UC_X86_REG_ECX, this)
        mu.reg_write(UC_X86_REG_FPCW, GAME_FPCW)
        try:
            mu.emu_start(address, RETURN)
        except UcError as e:
            raise self.fault or Fault(f"{e} at {mu.reg_read(UC_X86_REG_EIP):08x}") from None
        if self.fault:
            raise self.fault
        mu.reg_write(UC_X86_REG_ESP, STACK)
        return mu.reg_read(UC_X86_REG_EAX)

    # ---- Windows
    def win_HeapAlloc(self, heap, flags, size):
        """A new block. Flag 8 asks for zeros in it."""
        at = self.alloc(size)
        if flags & 8:
            self.mu.mem_write(at, b"\0" * size)
        return at

    def win_HeapFree(self, heap, flags, at):
        """Gives a block back, always with success."""
        self.release(at)
        return 1

    def win_HeapSize(self, heap, flags, at):
        """The size of a block, rounded up as it was given out."""
        return self.sizes[at]

    def win_HeapReAlloc(self, heap, flags, at, size):
        """Makes a block bigger, which may move it. Never makes it smaller."""
        old = self.sizes[at]
        if size <= old:
            return at
        new = self.alloc(size)
        self.mu.mem_write(new, self.read(at, old))
        self.release(at)
        return new

    def nothing(self):
        """An answer of 0."""
        return 0

    def win_EnterCriticalSection(self, at):
        """There is only one thread, so nothing to do."""
        return 0

    def win_LeaveCriticalSection(self, at):
        """There is only one thread, so nothing to do."""
        return 0

    def win_InitializeCriticalSection(self, at):
        """There is only one thread, so nothing to do."""
        return 0

    def win_DeleteCriticalSection(self, at):
        """There is only one thread, so nothing to do."""
        return 0

    def win_GetLastError(self):
        """Never an error."""
        return 0

    def win_SetLastError(self, code):
        """Forgotten."""
        return 0

    def win_GetCurrentThreadId(self):
        """Always thread 1."""
        return 1

    def win_GetModuleHandleW(self, name):
        """The same handle for every module."""
        return 1

    def win_GetModuleHandleA(self, name):
        """The same handle for every module."""
        return 1

    def win_GetProcAddress(self, module, name):
        """No module has the function, so the runtime takes its own way."""
        return 0

    def win_OutputDebugStringA(self, text):
        """Messages for a debugger are dropped."""
        return 0

    def win_InterlockedIncrement(self, at):
        """Adds 1 and returns the new number."""
        value = self.u32(at) + 1
        self.u32(at, value)
        return value

    def win_InterlockedDecrement(self, at):
        """Subtracts 1 and returns the new number."""
        value = self.u32(at) - 1
        self.u32(at, value)
        return value

    def win_QueryPerformanceCounter(self, at):
        """The clock stands still at one second."""
        self.mu.mem_write(at, struct.pack("<Q", 1000))
        return 1

    def win_QueryPerformanceFrequency(self, at):
        """1000 ticks per second."""
        self.mu.mem_write(at, struct.pack("<Q", 1000))
        return 1

    def win_GetModuleFileNameA(self, module, at, room):
        """An invented path of the program."""
        self.mu.mem_write(at, b"C:\\game.exe\0")
        return 11

    def win_MultiByteToWideChar(self, page, flags, at, n, out, room):
        """The real function, always with the Japanese code page. Returns 0 when the room is too small."""
        # Page 0 is the machine's own, and the cabinet runs a Japanese Windows.
        data = self.string(at) + b"\0" if signed(n) < 0 else self.read(at, n)
        size = ctypes.windll.kernel32.MultiByteToWideChar(932, 0, data, len(data), None, 0)
        text = ctypes.create_string_buffer(2 * size)
        ctypes.windll.kernel32.MultiByteToWideChar(932, 0, data, len(data), text, size)
        if room:
            if size > room:
                return 0
            self.mu.mem_write(out, text.raw)
        return size

    # The fonts are drawn by the real Windows.
    gdi = ctypes.windll.gdi32
    for _name in ("CreateFontIndirectW", "CreateCompatibleDC", "SelectObject"):
        getattr(gdi, _name).restype = ctypes.c_void_p
    gdi.SelectObject.argtypes = [ctypes.c_void_p] * 2
    gdi.DeleteObject.argtypes = gdi.DeleteDC.argtypes = [ctypes.c_void_p]
    gdi.GetTextMetricsW.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
    gdi.GetGlyphOutlineW.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_uint, ctypes.c_void_p, ctypes.c_uint, ctypes.c_void_p, ctypes.c_void_p]
    gdi.GetGlyphOutlineW.restype = ctypes.c_uint

    def win_CreateFontIndirectW(self, at):
        """The real function. The handle is cut to 32 bits."""
        return (self.gdi.CreateFontIndirectW(self.read(at, 92)) or 0) & 0xFFFFFFFF

    def win_CreateCompatibleDC(self, dc):
        """The real function, always for the screen."""
        return (self.gdi.CreateCompatibleDC(None) or 0) & 0xFFFFFFFF

    def win_DeleteDC(self, dc):
        """The real function."""
        return self.gdi.DeleteDC(ctypes.c_void_p(signed(dc)))

    def win_DeleteObject(self, what):
        """The real function."""
        return self.gdi.DeleteObject(ctypes.c_void_p(signed(what)))

    def win_SelectObject(self, dc, what):
        """The real function. Returns what was selected before."""
        return (self.gdi.SelectObject(ctypes.c_void_p(signed(dc)), ctypes.c_void_p(signed(what))) or 0) & 0xFFFFFFFF

    def win_GetTextMetricsW(self, dc, at):
        """The real function, its answer copied into the emulator."""
        room = ctypes.create_string_buffer(64)
        value = self.gdi.GetTextMetricsW(ctypes.c_void_p(signed(dc)), room)
        self.mu.mem_write(at, room.raw[:60])
        return value

    def win_GetGlyphOutlineW(self, dc, char, form, metrics, size, out, matrix):
        """The real function, with the picture of the letter copied into the emulator."""
        m, room = ctypes.create_string_buffer(20), ctypes.create_string_buffer(size) if size and out else None
        value = self.gdi.GetGlyphOutlineW(ctypes.c_void_p(signed(dc)), char, form, m, size if room else 0, room, self.read(matrix, 16))
        self.mu.mem_write(metrics, m.raw)
        if room and value != 0xFFFFFFFF:
            self.mu.mem_write(out, room.raw)
        return value


class Picture:
    """A texture. `memory` is where its pixels are and `surface` its first level, both 0 until somebody asks for them.
    `key` names the pixels for the comparison. None means that they have to be looked at."""

    def __init__(self, width, height):
        """A texture of this size in pixels that nobody has filled."""
        self.width, self.height, self.memory, self.surface, self.key = width, height, 0, 0, None


class Letters:
    """The coverage in a texture with letters. They are compared, not where they lie in it."""

    def __init__(self, pixels):
        """`pixels` is the coverage as rows of bytes."""
        self.pixels = pixels


class OriginalPlayer(Emulator):
    """CMovieManager with its cache, player and renderer."""

    def __init__(self, fonts):
        """Makes the fakes and lets the original create its manager. `fonts` is the folder of the game's fonts."""
        super().__init__()
        for f in pathlib.Path(fonts).glob("*.tt?"):
            self.gdi.AddFontResourceExW(str(f), 0x10, None)
        self.pictures, self.buffers, self.surfaces, self.layouts = {}, {}, {}, {}
        self.states, self.samplers, self.textures, self.matrices = {}, {}, {}, {}
        self.streams, self.indices, self.layout = {}, 0, 0
        self.names, self.values, self.technique = [], {}, None
        self.draws, self.labels, self.unknown, self.found = [], [], set(), []
        self.screen = self.surface(WIDTH, HEIGHT)
        self.target, self.depth = self.screen, 0
        self.device = self.object("Device", DEVICE, self.on_device)
        self.mu.mem_write(0x45AD50, b"\xb8" + struct.pack("<I", self.device) + b"\xc3")
        self.replace(0x458300, lambda: (self.resource(self.args(1)[0]), 0))          # opens the .rvb
        self.replace(0x49DBE0, lambda: (self.resource(self.args(1)[0]), 0))          # opens the .mtx
        self.replace(0x456B30, lambda: (1, 0))                                       # starts reading it
        # A shape whose outline has no start reads a local variable that was never set (004DF0D0). The files
        # mean 0, 0. What the cabinet had there is unknown, so the test clears the stack below that call.
        self.mu.hook_add(UC_HOOK_CODE, lambda mu, *_: mu.mem_write(mu.reg_read(UC_X86_REG_ESP) - 0x100, b"\0" * 0x100), begin=0x4DF0D0, end=0x4DF0D0)
        self.files, self.movies = {}, {}
        self.manager = self.alloc(64)
        self.call(0x5F45F0, self.manager)
        self.player, self.renderer, self.cache = (self.u32(self.manager + k) for k in (0x10, 0x14, 0x18))
        handler = self.object("Handler", {0: "Delete/1", 4: "OnFrameLabel/3"}, self.on_label)
        # The label handler is a C++ object: `this` is in ecx, not among the arguments.
        self.u32(self.u32(handler) + 4, self.stub("Handler::OnFrameLabel", self.on_label))
        self.call(0x4D0210, self.player, handler)
        self.hook, self.hooks = self.alloc(4), []
        table = self.alloc(48)                  # IEventHandler
        self.u32(self.hook, table)
        for k in range(12):
            what = {1: ".", 2: "B", 3: "m", 4: "E", 7: "l"}.get(k)
            self.u32(table + 4 * k, self.stub("hook", functools.partial(self.on_hook, what)) if what else self.stub("hook", self.broken))

    # ---- files
    def resource(self, name):
        """What the original gets for a file of `files`: an object with the loaded data and its pictures."""
        name = self.string(name).decode("cp932")
        data = self.files[name]
        at = self.alloc(0x80)
        table = self.alloc(0x100)
        for k in range(64):
            self.u32(table + 4 * k, self.stub("resource method", self.broken))
        self.u32(table + 0x1C, self.stub("IsLoaded", lambda: (1, 0)))
        images = {}

        def image():
            """GetTexture(index): the picture as an object, made at the first call."""
            k = self.args(1)[0]
            if k not in images:
                at = images[k] = self.object("Image", {}, self.broken)
                self.u32(self.u32(at) + 0x40, self.stub("Image::Set", self.set_image))
                self.pictures[images[k]] = self.image_of(data, k)
            return images[k], 1
        self.u32(table + 0x28, self.stub("GetTexture", image))
        self.mu.mem_write(at, b"\0" * 0x80)
        self.u32(at, table)
        self.u32(at + 0x38, self.place(data))
        self.u32(at + 0x3C, len(data))
        return at

    def set_image(self):
        """Image::Set(stage): puts the picture into a texture stage."""
        self.textures[self.args(1)[0]] = self.mu.reg_read(UC_X86_REG_ECX)
        return 0, 1

    @staticmethod
    def image_of(data, k):
        """Picture k of an .mtx file: a table of sizes, then one uncompressed DDS file after the other."""
        count = struct.unpack_from("<I", data, 16)[0]
        sizes = [struct.unpack_from("<I", data, 32 + 16 * i)[0] for i in range(count)]
        at = 32 + 16 * count + sum(sizes[:k])
        height, width = struct.unpack_from("<II", data, at + 12)
        p = Picture(width, height)
        p.key = zlib.crc32(data[at + 128:at + 128 + 4 * width * height])
        return p

    def load(self, name, rvb, mtx):
        """Loads a movie from the bytes of its .rvb and .mtx file. Returns the address of the original's movie."""
        self.files = {name + ".rvb": rvb, name + ".mtx": mtx}
        a, b = self.place((name + ".rvb").encode()), self.place((name + ".mtx").encode())
        self.call(0x4E2280, self.cache, a, b)
        self.call(0x4E1700, self.cache)
        if self.call(0x4E1B30, self.cache) & 255 != 1:
            raise Fault("the movie does not load")
        out = self.alloc(4)
        self.call(0x4E1BC0, self.cache, out, a)
        self.movies[name] = self.u32(out)
        return self.u32(out)

    # ---- what the game calls
    def text(self, value):
        """The address of a copy of a text, 0 for None."""
        return 0 if value is None else self.place(value)

    def draw(self, movie):
        """One step: moves the movie and draws it. Returns the triangles."""
        self.draws, self.labels, self.hooks = [], [], []
        self.call(0x4D06B0, self.player, movie)
        return self.draws

    def order(self, movie, what, *a):
        """One of the calls the game makes. Returns its answer, or None."""
        self.found = []

        def method(this, slot, *args):
            """Calls the virtual method at byte `slot` of an object's table."""
            return self.call(self.u32(self.u32(this) + slot), this, *args)

        def clip(path):
            """The clip at a path inside the movie, 0 when there is none."""
            return method(movie, 0xF8, self.text(path))
        if what == "goto":
            return self.call(0x4DAF20, movie, self.text(a[0])) & 255
        if what == "at":
            return self.call(0x4DAF60, movie, self.text(a[0]), self.text(a[1])) & 255
        if what == "text":
            return self.call(0x4DC330, movie, self.text(a[0]), self.text(a[1])) & 255
        if what == "attach":
            return self.call(0x4DF7B0, movie, self.text(a[0]), a[1], self.text(a[2])) != 0
        if what == "number":
            return self.call(0x4DEA30, movie, a[0], a[0] >> 31) & 255
        if what == "find":
            start = self.call(0x4DAFA0, movie, self.text(a[0]))
            if not start:
                return 0
            path = self.text(a[1])
            for i in (self.call(0x4DAFA0, start, path), method(start, 0xF8, path), self.call(0x4D7270, start, path), method(start, 0xF4, path)):
                self.found.append((self.path(i), signed(self.u32(i + 0x124))) if i else (b"nothing", 0))
            return 1
        i = clip(a[0])
        if not i:
            return 0
        if what == "frame":
            return method(i, 0x10C, self.text(a[1]), 1) & 255
        if what == "show":
            method(i, 0xBC, a[1])
        elif what == "place":
            method(i, 0xFC, self.place(struct.pack("<16f", a[1], 0, 0, 0, 0, a[2], 0, 0, 0, 0, 1, 0, a[3], a[4], 0, 1)))
        elif what == "fade":
            color = self.alloc(48)
            self.call(0x4D5E30, color)
            self.call(0x4494B0, color, float(a[1]))
            method(i, 0xC4, color)
        elif what == "hook":
            self.u32(i + 0x1A8, self.hook)
        return 1

    def on_hook(self, what):
        """Answers the handler that a clip can have.
        Notes beginning ("B") and end ("E") of drawing with the clip's path, matrix and the last row of its color."""
        a = self.args(2)
        if what in "BE":
            matrix, color = struct.unpack("<II", self.read(a[1], 8))
            m, c = struct.unpack("<16f", self.read(matrix, 64)), struct.unpack("<16f", self.read(color, 64))
            self.hooks.append((what, self.path(a[0]), (m[0], m[1], m[4], m[5], m[12], m[13], c[12], c[13])))
        return 0, 1 if what == "." else 2

    def tree(self, clip, level=0):
        """The display list: level, depth, name, frame, playing, visible."""
        is_clip = self.u32(self.u32(clip)) not in (0x4DAD60, 0x4DD040)
        out = [(level, struct.unpack("<i", self.read(clip + 0x124, 4))[0], self.path(clip), self.u32(clip + 0x178) if is_clip else 0,
                int(is_clip and self.u32(clip + 0x11C) == 0), self.read(clip + 0x134, 1)[0])]
        if is_clip:
            first, count = self.u32(clip + 0x160), self.u32(clip + 0x164)
            for child in struct.unpack(f"<{count}I", self.read(first, 4 * count)) if count else ():
                out += self.tree(child, level + 1)
        return out

    def on_label(self):
        """Answers the label handler: notes the clip and the label that its playhead reached."""
        clip, frame = self.args(2)
        self.labels.append((self.path(clip), self.string(self.u32(frame + 0x1C))))
        return 0, 2

    def path(self, clip):
        """The path of a clip as bytes, empty when it has none."""
        return self.string(self.u32(clip + 0x120)) if self.u32(clip + 0x120) else b""

    # ---- Direct3D
    def surface(self, width, height):
        """A new fake surface that belongs to no texture."""
        at = self.object("Surface", SURFACE, self.on_surface)
        self.surfaces[at] = (width, height, 0)
        return at

    def on_surface(self, method, a):
        """Answers the methods of a surface."""
        if method == "GetDesc":
            w, h, _ = self.surfaces[a[0]]
            self.mu.mem_write(a[1], struct.pack("<8I", 21, 1, 1, 0, 0, 0, w, h))
        elif method not in ("AddRef", "Release"):
            raise Fault(method)

    def on_other(self, method, a):
        """Answers the methods of objects that are only counted."""
        if method == "QueryInterface":
            raise Fault(method)
        return 1

    def on_texture(self, method, a):
        """Answers the methods of a texture. Locked pixels get a new name for the comparison."""
        p = self.pictures[a[0]]
        if method == "GetSurfaceLevel":
            if not p.surface:
                p.surface = self.surface(p.width, p.height)
                self.surfaces[p.surface] = (p.width, p.height, a[0])
            self.u32(a[2], p.surface)
        elif method == "LockRect":
            if not p.memory:
                p.memory = self.alloc(4 * p.width * p.height)
            left, top = struct.unpack("<ii", self.read(a[3], 8)) if a[3] else (0, 0)
            self.mu.mem_write(a[2], struct.pack("<II", 4 * p.width, p.memory + 4 * (p.width * top + left)))
            p.key = None
        elif method == "GetLevelDesc":
            self.mu.mem_write(a[2], struct.pack("<8I", 21, 3, 0, 1, 0, 0, p.width, p.height))
        elif method == "GetLevelCount":
            return 1
        elif method not in ("AddRef", "Release", "UnlockRect", "AddDirtyRect"):
            raise Fault(method)

    def on_buffer(self, method, a):
        """Answers the methods of a buffer of vertices or indices."""
        if method == "Lock":
            self.u32(a[3], self.buffers[a[0]] + a[1])
        elif method not in ("AddRef", "Release", "Unlock"):
            raise Fault(method)

    def on_effect(self, method, a):
        """Answers the methods of the shader file: remembers the technique and the values set.
        A handle is a number in `names`, from 1 on."""
        if method in ("GetParameterByName", "GetTechniqueByName"):
            self.names.append(self.string(a[-1]).decode())
            return len(self.names)
        if method == "SetTechnique":
            self.technique = self.names[a[1] - 1]
        elif method == "SetMatrix":
            self.values[self.names[a[1] - 1]] = np.frombuffer(self.read(a[2], 64), "<f4").reshape(4, 4)
        elif method == "SetVector":
            self.values[self.names[a[1] - 1]] = np.frombuffer(self.read(a[2], 16), "<f4")
        elif method == "Begin" and a[1]:
            self.u32(a[1], 1)

    def win_D3DXCreateEffectFromFileA(self, device, name, defines, include, flags, pool, out, errors):
        """Any shader file loads and becomes the fake one."""
        self.u32(out, self.object("Effect", EFFECT, self.on_effect))
        return 0

    def on_device(self, method, a):
        """Answers the methods of the graphics device: remembers all states, creates fakes, notes what is drawn."""
        a = a[1:]
        if method == "SetRenderState":
            self.states[a[0]] = a[1]
        elif method == "GetRenderState":
            self.u32(a[1], self.states.get(a[0], 0))
        elif method == "SetSamplerState":
            self.samplers[a[0], a[1]] = a[2]
        elif method == "GetSamplerState":
            self.u32(a[2], self.samplers.get((a[0], a[1]), 0))
        elif method == "SetTexture":
            self.textures[a[0]] = a[1]
        elif method == "GetTexture":
            self.u32(a[1], self.textures.get(a[0], 0))
        elif method == "SetTransform":
            self.matrices[a[0]] = self.read(a[1], 64)
        elif method == "GetTransform":
            self.mu.mem_write(a[1], self.matrices.get(a[0], struct.pack("<16f", *np.eye(4).ravel())))
        elif method == "SetTextureStageState":
            self.states[a[0], a[1]] = a[2]
        elif method == "GetTextureStageState":
            self.u32(a[2], self.states.get((a[0], a[1]), 0))
        elif method in ("SetViewport", "SetScissorRect"):
            self.states[method] = self.read(a[0], 24 if method == "SetViewport" else 16)
        elif method == "GetViewport":
            w, h, _ = self.surfaces[self.target]
            self.mu.mem_write(a[0], self.states.get("SetViewport", struct.pack("<4Iff", 0, 0, w, h, 0, 1)))
        elif method == "CreateTexture":
            at = self.object("Texture", TEXTURE, self.on_texture)
            self.pictures[at] = Picture(a[0], a[1])
            self.u32(a[6], at)
        elif method in ("CreateVertexBuffer", "CreateIndexBuffer"):
            at = self.object("Buffer", BUFFER, self.on_buffer)
            self.buffers[at] = self.alloc(a[0])
            self.u32(a[4], at)
        elif method == "CreateVertexDeclaration":
            at, items = self.object("Layout", OTHER, self.on_other), []
            while (e := struct.unpack("<HHBBBB", self.read(a[0] + 8 * len(items), 8)))[0] != 0xFF:
                items.append(e)
            self.layouts[at] = items
            self.u32(a[1], at)
        elif method == "CreateStateBlock":
            self.u32(a[1], self.object("StateBlock", "QueryInterface/3 AddRef/1 Release/1 GetDevice/2 Capture/1 Apply/1", lambda m, a: 0))
        elif method == "SetVertexDeclaration":
            self.layout = a[0]
        elif method == "SetFVF":
            self.layout = a[0]
        elif method == "SetStreamSource":
            self.streams[a[0]] = a[1:]
        elif method == "SetIndices":
            self.indices = a[0]
        elif method == "SetRenderTarget":
            if not a[1]:                        # the library does this once per frame, Direct3D refuses
                return 0x8876086C
            self.target = a[1]
        elif method == "GetRenderTarget":
            self.u32(a[1], self.target)
        elif method == "SetDepthStencilSurface":
            self.depth = a[0]
        elif method == "GetDepthStencilSurface":
            self.u32(a[0], self.depth)
        elif method == "Clear":
            self.draws.append(("clear", self.surfaces[self.target][2] != 0, a[2], a[3]))
        elif method.startswith("Draw"):
            self.triangles(method, a)
        elif method not in ("AddRef", "Release", "SetVertexShader", "SetPixelShader", "SetStreamSourceFreq"):
            raise Fault(method)

    def picture(self, at):
        """What a texture holds, as a name both sides agree on."""
        p = self.pictures[at]
        if p.key is None:
            p.key = zlib.crc32(self.read(p.memory, 4 * p.width * p.height)) if p.memory else "target"
        return p.width, p.height, p.key

    def triangles(self, method, a):
        """Turns a call that draws into a Draw: single triangles, with places in pixels of the canvas."""
        items = self.layouts.get(self.layout)
        if method == "DrawPrimitiveUP":
            kind, count, data, stride = a
        elif method == "DrawPrimitive":
            kind, start, count = a
            buffer, offset, stride = self.streams[0]
            data = self.buffers[buffer] + offset + start * stride
        elif method == "DrawIndexedPrimitive":
            kind, first, low, number, start, count = a
            buffer, offset, stride = self.streams[0]
            data = self.buffers[buffer] + offset + signed(first) * stride
        else:
            raise Fault(method)
        n = {4: 3 * count, 5: count + 2, 6: count + 2}[kind]
        order = np.arange(n)
        if method == "DrawIndexedPrimitive":
            order = np.frombuffer(self.read(self.buffers[self.indices] + 2 * start, 2 * n), "<u2").astype(int)
        raw = np.frombuffer(self.read(data, stride * (int(order.max()) + 1)), np.uint8).reshape(-1, stride)[order]
        if kind == 5:
            raw = raw[np.array([[k, k + 1 + k % 2, k + 2 - k % 2] for k in range(count)]).ravel()]
        elif kind == 6:
            raw = raw[np.array([[0, k + 1, k + 2] for k in range(count)]).ravel()]
        assert [e[1:3] for e in items] == [(0, 2), (12, 4), (16, 1)], items      # place, color, part of the picture
        place = np.ones((len(raw), 4))
        place[:, :3] = raw[:, :12].copy().view("<f4")
        place = place @ self.values["g_world_view_proj_matrix"].astype(float)
        xy = np.stack([(place[:, 0] / place[:, 3] + 1) / 2 * WIDTH, (1 - place[:, 1] / place[:, 3]) / 2 * HEIGHT], 1)
        target = self.surfaces[self.target][2] != 0
        if target:                              # its pixels are those of the canvas, in the corner of a bigger picture
            w, h, _ = self.surfaces[self.target]
            xy = xy * (w / WIDTH, h / HEIGHT)
        state, sampler, technique = self.states.get, self.samplers.get, self.technique
        if "mask" in technique and not target:  # where the mask is read: the same pixel of the canvas
            at = place_in_mask(raw, self.values["g_mask_matrix"])
            w, h = self.pictures[self.textures[2]].width, self.pictures[self.textures[2]].height
            spots = at * (w, h) - .5 - xy
            spots -= (w, h) * np.round(spots / (w, h))      # the picture repeats
            if np.abs(spots).max() > .02:
                self.unknown.add(f"mask read off by {np.abs(spots).max():.3f}")
        picture = None
        if self.textures.get(0) and "notex" not in technique:
            p = self.pictures[self.textures[0]]
            if p.memory and p.key is None:      # a page of letters
                p.key = Letters(np.frombuffer(self.read(p.memory, 4 * p.width * p.height), np.uint8).reshape(p.height, p.width, 4)[:, :, 3])
            picture = p.key if p.memory else self.picture(self.textures[0])
        self.draws.append(Draw(xy, raw[:, 16:24].copy().view("<f4").astype(float), raw[:, 12:16].copy().view("<u4")[:, 0],
                               packed(self.values["g_mul_color"]), packed(self.values["g_add_color"]), technique,
                               (state(19), state(20)) if state(27) else None, sampler((0, 6)), sampler((0, 5)), target, picture))


def place_in_mask(raw, matrix):
    """Flash.fx, getMaskMatrix."""
    place = np.ones((len(raw), 4))
    place[:, :3] = raw[:, :12].copy().view("<f4")
    at = place @ matrix.astype(float)
    return at[:, :2] / at[:, 3:] * (1, -1)


def packed(color):
    """Four floats, red to alpha, as one number 0xAARRGGBB."""
    r, g, b, a = (int(round(float(c) * 255)) for c in color)
    return a << 24 | r << 16 | g << 8 | b


class Draw:
    """Triangles with everything that decides how they look."""

    def __init__(self, xy, uv, tint, mul, add, technique, blend, smaller, larger, mask, picture):
        """`xy` and `uv` have a row for each corner, `tint` a color for each.
        `mask` is true for drawing into the mask."""
        self.xy, self.uv, self.tint, self.mul, self.add, self.technique = xy, uv, tint, mul, add, technique
        self.blend, self.smaller, self.larger, self.mask, self.picture = blend, smaller, larger, mask, picture

    def __repr__(self):
        """One line for the message about a difference."""
        return (f"{len(self.xy) // 3} triangles at {self.xy.min(0).round(2)}..{self.xy.max(0).round(2)}, picture {self.picture}, "
                f"{self.technique}, blend {self.blend}, filter {self.smaller}/{self.larger}, times {self.mul:08x} plus {self.add:08x}, tint {self.tint[0]:08x}"
                + (", into the mask" if self.mask else ""))
