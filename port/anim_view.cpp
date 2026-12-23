/**
 * @file
 * The tool `anim_view`: plays menu movies without a visible window. For checking `anim_movie` and `anim_draw`.
 *
 * @verbatim
   anim_view movie.rvb [movie.mtx] step...
     list            labels, exports, fonts and text fields
     run=N           N steps of 1/60 s
     go=LABEL        Movie::Goto       at=CLIP:LABEL   Movie::GotoAt
     text=FIELD:X    Movie::SetText    hide=CLIP / show=CLIP
     mark=CLIP       print where the clip is drawn, through its event handler
     tree            instances on the display list
     size=WxH        target size, default 720x1280      turn   draw rotated
     fonts=FOLDER    private fonts     back=RRGGBB
     save=FILE.png
   anim_view --all [size=WxH] FOLDER...  parse and play everything
   @endverbatim
 */
#include "anim_movie.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>
#ifndef NOMINMAX
/** Keeps `windows.h` from defining `min` and `max`. */
#define NOMINMAX
#endif
#include <windows.h>
#include <objidl.h>
#include <d3d9.h>
#include <wrl/client.h>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>

using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;
/** For measuring how long things take. */
using Clock = std::chrono::steady_clock;

/**
 * Changes a time to milliseconds.
 * @param d  The time.
 * @return The same in ms.
 */
static double ms(Clock::duration d) { return std::chrono::duration<double, std::milli>(d).count(); }
/**
 * Reads a whole file. Throws if it cannot be opened.
 * @param p  The file.
 * @return Its content.
 */
static std::vector<std::uint8_t> read(const fs::path& p) {
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    if (!f) throw std::runtime_error("Cannot read " + p.string());
    std::vector<std::uint8_t> b(size_t(f.tellg()));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(b.data()), std::streamsize(b.size()));
    return b;
}

/** A picture in memory to draw on, with a Direct3D device and a window that is never shown. */
struct Screen {
    ComPtr<IDirect3D9> d3d;             ///< Direct3D.
    ComPtr<IDirect3DDevice9> device;    ///< The device.
    ComPtr<IDirect3DSurface9> target,   ///< What is drawn on.
        copy;                           ///< The same size in main memory, for reading the pixels.
    std::unique_ptr<anim::Renderer> renderer; ///< Draws the movies.
    int w = 720,                        ///< Width of the picture, in pixels. resize() must follow a change.
        h = 1280;                       ///< Height of the picture, in pixels.
    bool turn = false;                  ///< Draws movies turned a quarter to the left.
    unsigned back = 0x202028;           ///< Color behind the movie, as RRGGBB.
    /** Opens the device. Throws if there is none. */
    Screen() {
        HWND window = CreateWindowW(L"STATIC", L"anim_view", WS_OVERLAPPED, 0, 0, 16, 16, nullptr, nullptr, nullptr, nullptr);
        d3d.Attach(Direct3DCreate9(D3D_SDK_VERSION));
        D3DPRESENT_PARAMETERS p{};
        p.Windowed = TRUE;
        p.SwapEffect = D3DSWAPEFFECT_DISCARD;
        p.BackBufferWidth = p.BackBufferHeight = 16;
        p.hDeviceWindow = window;
        if (!d3d) throw std::runtime_error("No Direct3D 9");
        HRESULT hr = d3d->CreateDevice(0, D3DDEVTYPE_HAL, window, D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &p, &device);
        if (FAILED(hr)) throw std::runtime_error("No Direct3D 9 device, error " + std::to_string(hr));
        renderer = std::make_unique<anim::Renderer>(device.Get());
        resize();
    }
    /** Makes the picture again with the size that is set. Throws if that fails. */
    void resize() {
        target.Reset();
        copy.Reset();
        if (FAILED(device->CreateRenderTarget(UINT(w), UINT(h), D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &target, nullptr)) ||
            FAILED(device->CreateOffscreenPlainSurface(UINT(w), UINT(h), D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &copy, nullptr)))
            throw std::runtime_error("No render target");
    }
    /**
     * Clears the picture and draws a movie, as large as fits.
     * @param m  The movie.
     */
    void draw(const anim::Movie& m) {
        device->BeginScene();
        device->SetRenderTarget(0, target.Get());
        device->Clear(0, nullptr, D3DCLEAR_TARGET, back, 1, 0);
        renderer->Draw(m, anim::fitCanvas(w, h, turn));
        device->EndScene();
    }
    /** Waits for the graphics card and gives the pixels, 4 bytes each. #copy has to be unlocked afterwards. */
    D3DLOCKED_RECT pixels() {
        D3DLOCKED_RECT r{};
        if (FAILED(device->GetRenderTargetData(target.Get(), copy.Get())) || FAILED(copy->LockRect(&r, nullptr, D3DLOCK_READONLY)))
            throw std::runtime_error("Cannot read the picture");
        return r;
    }
    /**
     * Writes the picture as PNG. Throws if that fails.
     * @param file  The file.
     */
    void save(const std::wstring& file) {
        auto r = pixels();
        {
            Gdiplus::Bitmap b(w, h, r.Pitch, PixelFormat32bppRGB, static_cast<BYTE*>(r.pBits));
            const CLSID png{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
            if (b.Save(file.c_str(), &png) != Gdiplus::Ok) throw std::runtime_error("Cannot write the picture");
        }
        copy->UnlockRect();
    }
};

/** Counts the labels that the clips pass. */
struct Labels : anim::IFrameLabelHandler {
    bool print = false;                 ///< Prints each one.
    int count = 0;                      ///< How many so far.
    std::set<std::string> seen;         ///< The different ones. Nothing reads it.
    /**
     * Counts a label.
     * @param clip   The clip that passes it.
     * @param frame  The label.
     */
    void OnFrameLabel(anim::Instance* clip, anim::Frame* frame) override {
        ++count;
        seen.insert(frame->name);
        if (print) std::printf("  label %s in %s\n", frame->name, clip->Name());
    }
};

/** Prints when and where a clip is drawn, for the step `mark`. */
struct Mark : anim::IEventHandler {
    /**
     * Prints the place of the clip and the alpha of its parents.
     * @param i  The clip.
     * @param c  Where and how it is drawn.
     */
    void Begin(anim::Instance* i, const anim::HookContext& c) override {
        std::printf("  begin %s at %.1f,%.1f alpha %.2f\n", i->Name(), c.matrix.tx, c.matrix.ty, c.color.mul[3]);
    }
    /**
     * Prints that the clip's content is drawn.
     * @param i  The clip.
     */
    void End(anim::Instance* i, const anim::HookContext&) override { std::printf("  end %s\n", i->Name()); }
    /**
     * Prints a label of the clip.
     * @param i      The clip.
     * @param label  The label.
     */
    void Label(anim::Instance* i, const char* label) override { std::printf("  own label %s in %s\n", label, i->Name()); }
};

/**
 * Prints an instance and everything inside it.
 * @param i      The instance.
 * @param level  How deep it lies, for the indent.
 */
static void tree(const anim::Instance& i, int level) {
    auto c = const_cast<anim::Instance&>(i).AsClip();
    std::printf("%*s%d %s%s", level * 2, "", i.depth, i.Name(), i.visible ? "" : " (hidden)");
    if (i.clipDepth) std::printf(" mask<%d", i.clipDepth);
    if (i.hasColor) std::printf(" a=%.2f", i.color.mul[3]);
    if (c) std::printf(" %d/%d%s", c->frame, c->FrameCount(), c->playing ? "" : " stopped");
    else if (i.symbol->kind == anim::Symbol::EditKind) std::printf(" \"%s\"", static_cast<const anim::EditField&>(i).Text().c_str());
    std::printf(" @%.0f,%.0f\n", i.matrix.tx, i.matrix.ty);
    if (c) for (auto& k : c->children) tree(*k.get(), level + 1);
}
/**
 * Prints what a movie file contains.
 * @param d  The file.
 */
static void list(const anim::MovieData& d) {
    std::printf("%d frames, %zu images, %zu symbols\n", d.root.length, d.images.size(), d.symbols.size());
    for (auto& [l, p] : d.labelPaths) std::printf("label  %-32s %s\n", l.c_str(), p.c_str());
    for (auto& [l, id] : d.exports) std::printf("export %-32s %s\n", l.c_str(), id.c_str());
    for (auto& [id, f] : d.fonts) std::printf("font   %-32s %s %s%s\n", id.c_str(), f.face.c_str(), f.charset.c_str(), f.bold ? " bold" : "");
    std::set<std::string> done;
    auto fields = [&](const anim::Timeline& t, const std::string& where) {
        for (auto& f : t.frames) for (auto& c : f.commands) {
            if (c.symbol.empty()) continue;
            auto& s = d.symbols.find(c.symbol)->second;
            if (s.kind == anim::Symbol::EditKind && done.insert(where + "/" + c.name).second)
                std::printf("field  %-32s in %s  size %d  \"%s\"\n", c.name.c_str(), where.c_str(), s.edit.size, s.edit.text.c_str());
        }
    };
    fields(d.root, "/");
    for (auto& [id, s] : d.symbols) fields(s.timeline, id);
}
/**
 * Reads a movie. Throws if that fails.
 * @param rvb  File with the movie.
 * @param mtx  File with its pictures.
 * @return The movie.
 */
static std::shared_ptr<const anim::MovieData> load(const fs::path& rvb, const fs::path& mtx) {
    return anim::MovieData::parse(read(rvb), read(mtx));
}

/**
 * Plays all movies in some folders with every label, and prints errors and times.
 * @param screen   Where to draw.
 * @param folders  The folders. Folders inside them count too.
 * @return 0, or 1 when a movie failed. Labels that were not found do not count.
 */
static int all(Screen& screen, const std::vector<fs::path>& folders) {
    int movies = 0, bad = 0, missing = 0, steps = 0, draws = 0;
    double parse = 0, advance = 0, draw = 0, worstAdvance = 0, worstDraw = 0;
    std::string slowest;
    size_t longest = 0;
    float uv = 0;
    for (auto& folder : folders) for (auto& e : fs::recursive_directory_iterator(folder)) {
        auto rvb = e.path();
        if (rvb.extension() != ".rvb") continue;
        auto mtx = rvb;
        mtx.replace_extension(".mtx");
        if (!fs::exists(mtx)) { std::printf("no mtx   %s\n", rvb.string().c_str()); continue; }
        ++movies;
        try {
            auto t0 = Clock::now();
            auto data = load(rvb, mtx);
            parse += ms(Clock::now() - t0);
            for (auto& [id, s] : data->symbols) for (auto& part : s.shape.parts) for (unsigned i = 0; i < part.count; ++i) {
                auto& v = s.shape.triangles[part.first + i];
                if (part.image >= 0) uv = std::max({uv, -v.u, -v.v, v.u - 1, v.v - 1});
            }
            anim::MoviePlayer player;
            Labels labels;
            player.AddHandler(&labels);
            auto play = [&](anim::Movie& m, int count) {
                for (int i = 0; i < count; ++i) {
                    auto a = Clock::now();
                    m.Advance(player);
                    double t = ms(Clock::now() - a);
                    advance += t;
                    if (t > worstAdvance) { worstAdvance = t; slowest = rvb.filename().string(); }
                    longest = std::max(longest, m.drawList().size());
                    ++steps;
                    if (i % 15) continue;
                    a = Clock::now();
                    screen.draw(m);
                    t = ms(Clock::now() - a);
                    draw += t;
                    if (!screen.renderer->stats.textures && !screen.renderer->stats.glyphs) worstDraw = std::max(worstDraw, t);
                    ++draws;
                }
            };
            auto movie = anim::Movie::create(data);
            play(*movie.get(), 180);
            // Every label twice: as the game reaches it, and from a fresh start.
            int unreachable = 0;
            for (auto& [label, path] : data->labelPaths) {
                bool ok = movie->Goto(label.c_str());
                play(*movie.get(), 45);
                if (!ok) {
                    auto fresh = anim::Movie::create(data);
                    play(*fresh.get(), 2);
                    ok = fresh->Goto(label.c_str());
                    play(*fresh.get(), 20);
                }
                if (!ok) { ++unreachable; std::printf("  %s: %s not on screen at %s\n", rvb.filename().string().c_str(), label.c_str(), path.c_str()); }
            }
            missing += unreachable;
            D3DLOCKED_RECT r = screen.pixels(); // waits for the card, so nothing piles up
            (void)r;
            screen.copy->UnlockRect();
            std::printf("ok       %s: %zu labels, %d label events\n", rvb.string().c_str(), data->labelPaths.size(), labels.count);
            std::fflush(stdout);
        } catch (const std::exception& x) {
            ++bad;
            std::printf("FAILED   %s: %s\n", rvb.string().c_str(), x.what());
        }
    }
    std::printf("%d movies, %d failed, %d labels not found. Parse %.1f ms each.\n", movies, bad, missing, parse / std::max(movies, 1));
    std::printf("%d steps, %.4f ms each, worst %.2f (%s). %d draws, %.3f ms each, worst without uploads %.2f.\n",
                steps, advance / std::max(steps, 1), worstAdvance, slowest.c_str(), draws, draw / std::max(draws, 1), worstDraw);
    std::printf("Longest draw list %zu. Texture coordinates leave the image by at most %.4f.\n", longest, uv);
    return bad != 0;
}

/**
 * Carries out the command line. Throws for an unknown step and for all errors.
 * @param argc  Number of words, with the name of the program.
 * @param argv  The words.
 * @return Exit code: 0, 1 when a movie failed with `--all`, 2 when there are no words.
 */
static int run(int argc, wchar_t** argv) {
    if (argc < 2) { std::puts("anim_view movie.rvb [movie.mtx] step... | --all folder..."); return 2; }
    SetConsoleOutputCP(932);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR token;
    Gdiplus::GdiplusStartup(&token, &in, nullptr);
    Screen screen;
    auto fonts = [](const fs::path& folder) {
        if (fs::is_directory(folder)) for (auto& e : fs::directory_iterator(folder))
            if (e.path().extension() == ".ttf") anim::Renderer::addFont(e.path().wstring());
    };
    if (!std::wcscmp(argv[1], L"--all")) {
        std::vector<fs::path> folders;
        for (int i = 2; i < argc; ++i)
            if (swscanf_s(argv[i], L"size=%dx%d", &screen.w, &screen.h) == 2) screen.resize();
            else folders.emplace_back(argv[i]);
        for (auto& f : folders) fonts(f / "font");
        return all(screen, folders);
    }
    fs::path rvb = argv[1], mtx = rvb;
    mtx.replace_extension(".mtx");
    int at = 2;
    if (argc > 2 && fs::path(argv[2]).extension() == ".mtx") { mtx = argv[2]; at = 3; }
    fonts(rvb.parent_path().parent_path() / "font");
    // The same way the game gets one.
    anim::MovieCache cache([](const std::string& name) { return read(name); });
    auto name = rvb.string();
    cache.Request(name.c_str(), mtx.string().c_str());
    cache.StartLoading();
    while (!cache.Loaded()) Sleep(1);
    auto movie = cache.Make(name.c_str());
    if (!movie) throw std::runtime_error(cache.error());
    anim::MoviePlayer player;
    Labels labels;
    Mark mark;
    labels.print = true;
    player.AddHandler(&labels);
    movie->Advance(player);
    auto narrow = [](const std::wstring& s) {
        std::string o(size_t(WideCharToMultiByte(932, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr)), 0);
        WideCharToMultiByte(932, 0, s.data(), int(s.size()), o.data(), int(o.size()), nullptr, nullptr);
        return o;
    };
    for (; at < argc; ++at) {
        std::wstring arg = argv[at];
        auto eq = arg.find(L'=');
        auto what = arg.substr(0, eq), value = eq == arg.npos ? L"" : arg.substr(eq + 1);
        auto v = narrow(value);
        auto colon = v.find(':');
        auto first = v.substr(0, colon), second = colon == v.npos ? std::string() : v.substr(colon + 1);
        auto told = [&](bool ok) { std::printf("%s %s\n", narrow(arg).c_str(), ok ? "ok" : "NOT FOUND"); };
        if (what == L"list") list(movie->data());
        else if (what == L"tree") tree(*movie.get(), 0);
        else if (what == L"run") for (int i = std::stoi(value); i > 0; --i) movie->Advance(player);
        else if (what == L"go") told(movie->Goto(v.c_str()));
        else if (what == L"at") told(movie->GotoAt(first.c_str(), second.c_str()));
        else if (what == L"text") told(movie->SetText(first.c_str(), second.c_str()));
        else if (what == L"hide" || what == L"show") {
            auto c = movie->FindClip(v.c_str());
            if (c) c->SetVisible(what == L"show");
            told(c != nullptr);
        } else if (what == L"mark") {
            auto c = movie->FindClip(v.c_str());
            if (c) c->SetEventHandler(&mark);
            told(c != nullptr);
        } else if (what == L"size") {
            if (swscanf_s(value.c_str(), L"%dx%d", &screen.w, &screen.h) != 2) throw std::runtime_error("size=WxH");
            screen.resize();
        } else if (what == L"turn") screen.turn = true;
        else if (what == L"fonts") fonts(value);
        else if (what == L"back") screen.back = std::stoul(value, nullptr, 16);
        else if (what == L"save") {
            screen.draw(*movie.get());
            screen.save(value);
            auto& s = screen.renderer->stats;
            std::printf("saved: %d calls, %d triangles, %zu items\n", s.calls, s.triangles, movie->drawList().size());
        } else throw std::runtime_error("Unknown step " + narrow(arg));
    }
    return 0;
}

/**
 * Runs the tool and prints what went wrong.
 * @param argc  Number of words, with the name of the program.
 * @param argv  The words.
 * @return Exit code of run(), or 1 after an error.
 */
int wmain(int argc, wchar_t** argv) {
    try { return run(argc, argv); }
    catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
}
