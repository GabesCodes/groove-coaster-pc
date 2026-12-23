/**
 * @file
 * Plays a menu movie with the port's player on a Direct3D device that writes down what it is told to draw.
 * `test_movies.py` gives the original player the same orders and compares.
 *
 * `trace_movie movie.rvb movie.mtx fonts-folder < orders > what-was-drawn`
 *
 * Orders, one a line, texts in hex with an x in front: `goto L`, `at CLIP L`, `frame CLIP L`, `number N`, `show CLIP
 * 0/1`, `place CLIP a d x y`, `find FROM PATH`, `fade CLIP alpha`, `text FIELD T`, `attach LINK depth PARENT`, `hook
 * CLIP`, `tree`, `step`.
 */
#include "../../port/anim_movie.hpp"
#include "d3d9_nobody.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fcntl.h>
#include <fstream>
#include <io.h>
#include <iostream>
#include <memory>
#include <sstream>

/** Tells which method is missing in this file and ends the test with 9. */
void nobody(const char* name) { fprintf(stderr, "nobody answers %s\n", name); std::exit(9); }
static std::string out;            ///< What is written, collected.
/** Adds the bytes of a value. */
template<class T> static void put(const T& v) { out.append(reinterpret_cast<const char*>(&v), sizeof v); }
/** Adds a text with its length in front. */
static void put(const std::string& s) { put(int(s.size())); out += s; }

/** CRC-32 of some bytes. `c` is the sum of those before. */
static unsigned crc(const void* data, size_t n, unsigned c = 0) {
    static const auto table = [] {
        std::vector<unsigned> t(256);
        for (unsigned i = 0; i < 256; ++i) { unsigned v = i; for (int k = 0; k < 8; ++k) v = v & 1 ? v >> 1 ^ 0xedb88320u : v >> 1; t[i] = v; }
        return t;
    }();
    c = ~c;
    for (auto p = static_cast<const unsigned char*>(data); n--; ++p) c = table[(c ^ *p) & 255] ^ c >> 8;
    return ~c;
}
/** A picture's dots, shared by a texture and its surfaces. */
struct Picture {
    unsigned width,                ///< Width in dots.
        height;                    ///< Height in dots.
    std::vector<unsigned> pixels;  ///< Dots, blue in the lowest byte.
    bool target = false,           ///< Whether it can be drawn into. The device only writes this down, it never
                                   ///< draws.
        changing = false;          ///< A page of letters: parts of it change while the movie plays.
    unsigned key = 0;              ///< Sum of its dots. 0 until it is needed, and after a change.
    int number = 0;                ///< Number of a page of letters. 0 until its present dots were written.
};
/** A surface that knows its picture. */
struct Surface : NoDirect3DSurface9 {
    std::shared_ptr<Picture> picture; ///< The picture.
    /** Tells size and format. */
    HRESULT __stdcall GetDesc(D3DSURFACE_DESC* d) override { *d = {}; d->Width = picture->width; d->Height = picture->height; d->Format = D3DFMT_A8R8G8B8; return 0; }
};
/** A texture with one level. */
struct Texture : NoDirect3DTexture9 {
    std::shared_ptr<Picture> picture; ///< The picture.
    /** Gives the dots. A lock of only a part makes the picture a page of letters. */
    HRESULT __stdcall LockRect(UINT, D3DLOCKED_RECT* r, const RECT* at, DWORD) override {
        r->Pitch = int(picture->width * 4);
        r->pBits = picture->pixels.data() + (at ? at->top * picture->width + at->left : 0);
        if (at) picture->changing = true;
        return 0;
    }
    /** Notes that the dots have changed. */
    HRESULT __stdcall UnlockRect(UINT) override { picture->key = 0; picture->number = 0; return 0; }
    /** Gives a new surface of the picture. The caller releases it. */
    HRESULT __stdcall GetSurfaceLevel(UINT, IDirect3DSurface9** o) override { auto s = new Surface; s->picture = picture; *o = s; return 0; }
};
struct VertexShader : NoDirect3DVertexShader9 {}; ///< A vertex shader. It does nothing.
/** A pixel shader. It only has a number. */
struct PixelShader : NoDirect3DPixelShader9 {
    int number = 0;                ///< Its place in the order in which they were made. It tells the ways of drawing
                                   ///< apart.
};
struct Layout : NoDirect3DVertexDeclaration9 {}; ///< A vertex layout. It does nothing.
/** Saved state. It saves nothing, the comparison looks at the drawing only. */
struct Block : NoDirect3DStateBlock9 {
    /** Does nothing. */
    HRESULT __stdcall Capture() override { return 0; }
    /** Does nothing. */
    HRESULT __stdcall Apply() override { return 0; }
};
/** Direct3D device that writes down every clearing and drawing instead of doing it. */
struct Device : NoDirect3DDevice9 {
    DWORD states[256]{},           ///< Render states, by their number.
        samplers[2][16]{};         ///< Sampler states of two textures.
    Texture* textures[2]{};        ///< Textures in use.
    PixelShader* pixel = nullptr;  ///< Pixel shader in use.
    int shaders = 0;               ///< Pixel shaders made so far.
    std::shared_ptr<Picture> target; ///< Picture that is drawn into.
    float constants[4]{};          ///< The first vertex shader constant.
    D3DVIEWPORT9 view{};           ///< Part of the picture that is drawn into.
    /** Makes a texture with one level. */
    HRESULT __stdcall CreateTexture(UINT w, UINT h, UINT, DWORD use, D3DFORMAT, D3DPOOL, IDirect3DTexture9** o, HANDLE*) override {
        auto t = new Texture;
        t->picture = std::make_shared<Picture>(w, h, std::vector<unsigned>(size_t(w) * h), use != 0);
        *o = t;
        return 0;
    }
    /** Makes a shader without looking at the code. */
    HRESULT __stdcall CreateVertexShader(const DWORD*, IDirect3DVertexShader9** o) override { *o = new VertexShader; return 0; }
    /** Makes a shader without looking at the code. It gets the next number. */
    HRESULT __stdcall CreatePixelShader(const DWORD*, IDirect3DPixelShader9** o) override { auto p = new PixelShader; p->number = shaders++; *o = p; return 0; }
    /** Makes a layout without looking at it. */
    HRESULT __stdcall CreateVertexDeclaration(const D3DVERTEXELEMENT9*, IDirect3DVertexDeclaration9** o) override { *o = new Layout; return 0; }
    /** Makes a saved state. */
    HRESULT __stdcall CreateStateBlock(D3DSTATEBLOCKTYPE, IDirect3DStateBlock9** o) override { *o = new Block; return 0; }
    /** Remembers the value. */
    HRESULT __stdcall SetRenderState(D3DRENDERSTATETYPE s, DWORD v) override { states[s] = v; return 0; }
    /** Remembers the value. */
    HRESULT __stdcall SetSamplerState(DWORD i, D3DSAMPLERSTATETYPE s, DWORD v) override { samplers[i][s] = v; return 0; }
    /** Remembers the texture. */
    HRESULT __stdcall SetTexture(DWORD i, IDirect3DBaseTexture9* t) override { textures[i] = static_cast<Texture*>(static_cast<IDirect3DTexture9*>(t)); return 0; }
    /** Does nothing. */
    HRESULT __stdcall SetVertexShader(IDirect3DVertexShader9*) override { return 0; }
    /** Remembers the shader. */
    HRESULT __stdcall SetPixelShader(IDirect3DPixelShader9* p) override { pixel = static_cast<PixelShader*>(p); return 0; }
    /** Does nothing. */
    HRESULT __stdcall SetVertexDeclaration(IDirect3DVertexDeclaration9*) override { return 0; }
    /** Remembers the first constant. The place is not looked at. */
    HRESULT __stdcall SetVertexShaderConstantF(UINT, const float* v, UINT) override { memcpy(constants, v, sizeof constants); return 0; }
    /** Changes the picture and sets the viewport to all of it. */
    HRESULT __stdcall SetRenderTarget(DWORD, IDirect3DSurface9* s) override { target = static_cast<Surface*>(s)->picture; view = {0, 0, target->width, target->height, 0, 1}; return 0; }
    /** Gives a new surface of the picture. The caller releases it. */
    HRESULT __stdcall GetRenderTarget(DWORD, IDirect3DSurface9** o) override { auto s = new Surface; s->picture = target; *o = s; return 0; }
    /** Does nothing. There is no depth buffer. */
    HRESULT __stdcall SetDepthStencilSurface(IDirect3DSurface9*) override { return 0; }
    /** Says that there is none. */
    HRESULT __stdcall GetDepthStencilSurface(IDirect3DSurface9** o) override { *o = nullptr; return D3DERR_NOTFOUND; }
    /** Remembers the viewport. */
    HRESULT __stdcall SetViewport(const D3DVIEWPORT9* v) override { view = *v; return 0; }
    /** Gives the viewport. */
    HRESULT __stdcall GetViewport(D3DVIEWPORT9* v) override { *v = view; return 0; }
    /** Does nothing. */
    HRESULT __stdcall SetScissorRect(const RECT*) override { return 0; }
    /**
     * Writes down that a picture is cleared: whether it is a texture to draw into, what is cleared, and the color.
     */
    HRESULT __stdcall Clear(DWORD, const D3DRECT*, DWORD flags, D3DCOLOR color, float, DWORD) override {
        out += 'C'; put(int(target->target)); put(int(flags)); put(int(color));
        return 0;
    }
    /**
     * Writes down triangles: their number, shader, blending, filters, picture and corners. A new page of letters is
     * followed by its dots.
     */
    HRESULT __stdcall DrawPrimitiveUP(D3DPRIMITIVETYPE kind, UINT count, const void* data, UINT stride) override {
        if (kind != D3DPT_TRIANGLELIST || stride != 28) nobody("this kind of triangles");
        auto& p = *textures[0]->picture;
        if (!p.key && !p.changing) p.key = crc(p.pixels.data(), p.pixels.size() * 4);
        out += p.changing ? 'G' : 'D';
        for (int v : {int(count * 3), pixel->number, int(target->target), int(states[D3DRS_ALPHABLENDENABLE]), int(states[D3DRS_SRCBLEND]),
                      int(states[D3DRS_DESTBLEND]), int(samplers[0][D3DSAMP_MINFILTER]), int(samplers[0][D3DSAMP_MAGFILTER]),
                      int(samplers[0][D3DSAMP_ADDRESSU]), int(samplers[0][D3DSAMP_ADDRESSV]), int(p.width), int(p.height), int(p.key)}) put(v);
        out.append(static_cast<const char*>(data), size_t(count) * 3 * stride);
        if (p.changing) {               // a page of letters: its dots once, then only its number
            static int pages = 0;
            const bool fresh = !p.number;
            if (fresh) p.number = ++pages;
            put(p.number);
            std::string dots;
            if (fresh) for (unsigned dot : p.pixels) dots += char(dot >> 24);
            put(dots);
        }
        return 0;
    }
};

/** The bytes of a file. Empty if it cannot be read. */
static std::vector<std::uint8_t> read(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
/** A text from its hex form. */
static std::string plain(const std::string& hex) {
    std::string s;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) s += char(std::stoi(hex.substr(i, 2), nullptr, 16));
    return s;
}
/** Listens to the movie's labels. */
struct Listener final : anim::IFrameLabelHandler {
    /** Writes down the clip and the label. */
    void OnFrameLabel(anim::Instance* clip, anim::Frame* frame) override { out += 'L'; put(std::string(clip->Name())); put(std::string(frame->name)); }
};
/** Hangs on a clip, as the game does to draw something of its own in its place. */
struct Hook final : anim::IEventHandler {
    /** Writes down a call: B or E, the clip, its matrix and its opacity. All 0 without a place. */
    void say(char what, anim::Instance* i, const anim::HookContext* at) {
        out += 'H'; out += what; put(std::string(i->Name()));
        for (float v : at ? std::vector<float>{at->matrix.a, at->matrix.b, at->matrix.c, at->matrix.d, at->matrix.tx, at->matrix.ty, at->color.mul[3], at->color.add[3]}
                          : std::vector<float>(8)) put(v);
    }
    /** Called before the clip is drawn. */
    void Begin(anim::Instance* i, const anim::HookContext& at) override { say('B', i, &at); }
    /** Called after the clip was drawn. */
    void End(anim::Instance* i, const anim::HookContext& at) override { say('E', i, &at); }
};
/** Writes down a clip and all in it: depth, name, frame, whether it runs and is visible. */
static void tree(anim::Clip& clip, int level) {
    out += 'T'; put(level); put(clip.depth); put(std::string(clip.Name())); put(clip.frame); put(int(clip.playing)); put(int(clip.visible));
    for (auto& c : clip.children) {
        if (auto k = c->AsClip()) tree(*k, level + 1);
        else { out += 'T'; put(level + 1); put(c->depth); put(std::string(c->Name())); put(0); put(0); put(int(c->visible)); }
    }
}

/**
 * Loads fonts and movie, carries out the orders and writes the result. Returns 1 on an error, 2 if arguments are
 * missing, 3 for an unknown order.
 */
int main(int argc, char** argv) try {
    if (argc != 4) return 2;
    _setmode(_fileno(stdout), _O_BINARY);
    for (auto& f : std::filesystem::directory_iterator(argv[3]))
        if (f.path().extension() == ".ttf" || f.path().extension() == ".TTF") anim::Renderer::addFont(f.path().wstring());
    auto device = new Device;
    device->target = std::make_shared<Picture>(anim::canvasWidth, anim::canvasHeight);
    device->view = {0, 0, anim::canvasWidth, anim::canvasHeight, 0, 1};
    anim::Renderer renderer(device);
    auto movie = anim::Movie::create(anim::MovieData::parse(read(argv[1]), read(argv[2])));
    anim::MoviePlayer player;
    Listener listener;
    Hook hook;
    player.AddHandler(&listener);
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string what, a, b, c;
        in >> what;
        auto text = [&] { std::string s; in >> s; return plain(s.substr(1)); };   // an x in front, so that an empty one is seen
        int answer = -1;
        auto clip = [&] { return movie->FindClip(text().c_str()); };
        if (what == "step") {
            movie->Advance(player);
            renderer.Draw(*movie.get(), anim::Matrix{});
        } else if (what == "tree") tree(*movie.get(), 0);
        else if (what == "goto") answer = movie->Goto(text().c_str());
        else if (what == "at") { a = text(); answer = movie->GotoAt(a.c_str(), text().c_str()); }
        else if (what == "frame") { auto i = clip(); a = text(); answer = i && i->GotoFrame(a.c_str(), true); }
        else if (what == "show") { auto i = clip(); int on; in >> on; if (i) i->SetVisible(on != 0); answer = i != nullptr; }
        else if (what == "place") { auto i = clip(); anim::Matrix m; in >> m.a >> m.d >> m.tx >> m.ty; if (i) i->SetMatrix(m); answer = i != nullptr; }
        else if (what == "fade") { auto i = clip(); anim::ColorTransform t; in >> t.mul[3]; if (i) i->SetColor(&t); answer = i != nullptr; }
        else if (what == "number") { int n; in >> n; answer = movie->Seek(n); }
        else if (what == "find") {             // the four ways to look for something, from the movie and from a clip in it
            anim::Clip* from = movie->Find(text().c_str());
            a = text();
            if (!from) answer = 0;
            else {
                anim::Instance* found[] = {from->Find(a.c_str()), from->FindClip(a.c_str()), from->FindField(a.c_str()), from->FindEditField(a.c_str())};
                for (auto* i : found) { out += 'F'; put(std::string(i ? i->Name() : "nothing")); put(i ? i->depth : 0); }
                answer = 1;
            }
        }
        else if (what == "text") { a = text(); answer = movie->SetText(a.c_str(), text().c_str()); }
        else if (what == "hook") { auto i = clip(); if (i) i->SetEventHandler(&hook); answer = i != nullptr; }
        else if (what == "attach") { a = text(); int depth; in >> depth; answer = movie->Attach(a.c_str(), depth, text().c_str()) != nullptr; }
        else { fprintf(stderr, "What is %s?\n", what.c_str()); return 3; }
        if (answer >= 0) { out += 'A'; put(answer); }
        out += '.';
        if (out.size() > 1 << 20) { fwrite(out.data(), 1, out.size(), stdout); out.clear(); }
    }
    fwrite(out.data(), 1, out.size(), stdout);
    fflush(stdout);
    std::_Exit(0);
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
