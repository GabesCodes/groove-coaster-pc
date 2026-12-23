/**
 * @file
 * Draws what Movie::Advance() recorded, with Direct3D 9: pictures, flat colors, texts, masks and hooks.
 *
 * Rewritten from the original's behavior. Letters come from Windows (GDI), get their outline and blur here and are kept
 * in textures. Numbers such as `004d0a40` name the function of the original where the behavior was read.
 */
#include "anim_movie.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <tuple>
#include <unordered_map>
#ifndef NOMINMAX
/** Keeps `windows.h` from defining `min` and `max`. */
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d9.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

namespace anim {
using Microsoft::WRL::ComPtr;

/** A text with the places of its letters. Made by makeRun(), filled in by the renderer when it is first drawn. */
struct TextRun {
    /** A letter: a rectangle on the screen and one in a texture. */
    struct Quad {
        float x0,                       ///< Left edge, in pixels of the movie's text field.
            y0,                         ///< Top edge.
            x1,                         ///< Right edge.
            y1,                         ///< Bottom edge.
            u0,                         ///< Left edge in the texture, 0 to 1.
            v0,                         ///< Top edge in the texture.
            u1,                         ///< Right edge in the texture.
            v1;                         ///< Bottom edge in the texture.
    };
    /** Letters of the same layer in the same texture. */
    struct Part {
        int page = 0,                   ///< Index of the texture in Renderer::Impl::pages.
            blend = 0;                  ///< TextLayer::blend of the layer. 0 takes over that of the text field.
        std::uint32_t top = 0,          ///< Color at the top of each letter, as ARGB.
            bottom = 0;                 ///< Color at the bottom of each letter, as ARGB.
        std::vector<Quad> quads;        ///< The letters.
    };
    const EditDef* def = nullptr;       ///< The text field.
    std::wstring text;                  ///< The text, at most 255 letters.
    std::vector<Part> parts;            ///< What to draw, from back to front.
    unsigned atlas = 0;                 ///< Renderer::Impl::generation that #parts belong to. 0 before the first time.
};
std::shared_ptr<TextRun> makeRun(const EditDef& def, const std::string& text) {
    auto run = std::make_shared<TextRun>();
    run->def = &def;
    int n = MultiByteToWideChar(932, 0, text.data(), int(text.size()), nullptr, 0);
    run->text.resize(size_t(n));
    MultiByteToWideChar(932, 0, text.data(), int(text.size()), run->text.data(), n);
    if (run->text.size() > 255) run->text.resize(255);
    return run;
}

namespace {

/**
 * Throws `std::runtime_error` if a call of Direct3D failed.
 * @param hr    Its result.
 * @param what  What was to be done, for the message.
 */
void require(HRESULT hr, const char* what) {
    if (FAILED(hr)) throw std::runtime_error(std::string(what) + " failed");
}

/** A corner as the shader gets it. */
struct Vertex {
    float x,                            ///< To the right, in pixels of the render target.
        y,                              ///< Down, in pixels of the render target.
        u,                              ///< Place in the texture, 0 left to 1 right.
        v;                              ///< Place in the texture, 0 top to 1 bottom.
    std::uint32_t tint,                 ///< Color of the letter, multiplied with the texture. ARGB, like the next two.
        mul,                            ///< Factors of the color, applied after that.
        add;                            ///< What is added at the end.
};

/**
 * The shaders, one `vertex` and the pixel shaders of the list below.
 *
 * The original's formula: color = mul * (texture * color of the corner) + add. A mask scales alpha by what was drawn
 * into it.
 */
constexpr char shader[] = R"(
float4 target : register(c0);       // 2/width, -2/height, 1/width, 1/height
sampler2D image : register(s0);
sampler2D cover : register(s1);
struct Data { float2 uv : TEXCOORD0; float2 screen : TEXCOORD1;
              float4 tint : TEXCOORD2; float4 mul : TEXCOORD3; float4 add : TEXCOORD4; };
Data vertex(float2 at : POSITION, float2 uv : TEXCOORD0, float4 tint : COLOR0, float4 mul : COLOR1,
            float4 add : COLOR2, out float4 pos : POSITION) {
    Data o;
    pos = float4((at - 0.5) * target.xy + float2(-1, 1), 0, 1);
    o.uv = uv; o.screen = at * target.zw; o.tint = tint; o.mul = mul; o.add = add;
    return o;
}
float4 color(Data i) { return saturate(i.mul * (tex2D(image, i.uv) * i.tint) + i.add); }
float4 plain(Data i) : COLOR0 { return color(i); }
float4 masked(Data i) : COLOR0 { float4 c = color(i); c.a *= tex2D(cover, i.screen).r; return c; }
float4 screened(Data i) : COLOR0 { float4 c = color(i); c.rgb *= c.a; return c; }
float4 screenedMasked(Data i) : COLOR0 {
    float4 c = color(i); c.a *= tex2D(cover, i.screen).r; c.rgb *= c.a; return c; }
float4 intoMask(Data i) : COLOR0 { return float4(1, 1, 1, color(i).a); }
)";
/** Pixel shaders, as an index of Renderer::Impl::ps. */
enum {
    Plain,                              ///< The color as it is.
    MaskedPixel,                        ///< Alpha is scaled by the mask.
    Screened,                           ///< The color is multiplied with alpha first, for DrawItem::blend 6.
    ScreenedMasked,                     ///< Both.
    IntoMaskPixel,                      ///< White with the alpha of the color, for the mask itself.
    PixelShaders                        ///< How many there are.
};

// ---- text -----------------------------------------------------------------
/**
 * How much of each pixel a letter covers, with its outline and blur. The original's functions at `004e5xxx` make the
 * same images through GDI.
 */
struct Image {
    int w = 0,                          ///< Width in pixels. 0 for a letter that shows nothing.
        h = 0;                          ///< Height in pixels.
    std::vector<std::uint8_t> a;        ///< 0 to 255 for each pixel, from the top row down.
};

/**
 * Makes a letter thicker.
 * @param g      The letter.
 * @param width  How much to each side, in pixels.
 * @return The thicker letter, 2 * `width` + 1 pixels wider and higher. With `width` 0 a copy.
 */
Image outlined(const Image& g, int width) {
    if (!width) return g;
    int n = 2 * width + 1;
    std::vector<std::pair<int, int>> offsets;
    for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) {
        int x = i, y = j;
        if (width > 4) {                // big ones only use the rim
            float dx = float(i - width), dy = float(j - width), r = std::sqrt(dx * dx + dy * dy);
            if (r != 0) {
                x = int(dx / r * width + .5f) + width;
                y = int(dy / r * width + .5f) + width;
            }
        }
        offsets.emplace_back(x, y);
    }
    std::sort(offsets.begin(), offsets.end());
    offsets.erase(std::unique(offsets.begin(), offsets.end()), offsets.end());
    Image out{g.w + n, g.h + n, {}};
    out.a.assign(size_t(out.w) * out.h, 0);
    for (auto [ox, oy] : offsets)
        for (int y = 0; y < g.h; ++y) {
            auto from = &g.a[size_t(y) * g.w];
            auto to = &out.a[size_t(y + oy) * out.w + ox];
            for (int x = 0; x < g.w; ++x) to[x] = std::max(to[x], from[x]);
        }
    return out;
}
/**
 * Blurs a letter, first along the rows and then along the columns.
 * @param g      The letter.
 * @param blur   How far to each side, in pixels.
 * @param gauss  Uses weights that are larger in the middle, instead of an even average.
 * @return The blurred letter, 2 * `blur` pixels wider and higher. With `blur` 0 a copy.
 */
Image blurred(const Image& g, int blur, bool gauss) {
    if (!blur) return g;
    int n = 2 * blur + 1;
    std::vector<float> kernel(static_cast<size_t>(n));
    float total = 0;
    for (int i = 0; i < n; ++i) {
        float t = float(i) / (2 * blur) - .5f;
        total += kernel[i] = std::exp(-.5f * t * t);
    }
    for (float& k : kernel) k /= total;
    auto pass = [&](const std::vector<std::uint8_t>& in, int w, int h, int stepIn, int lineIn,
                    std::vector<std::uint8_t>& out, int stepOut, int lineOut) {
        for (int y = 0; y < h; ++y) for (int x = 0; x < w + 2 * blur; ++x) {
            int sum = 0;
            for (int i = 0; i < n; ++i) {
                int s = x - i;
                if (s < 0 || s >= w) continue;
                int v = in[size_t(y) * lineIn + size_t(s) * stepIn];
                sum += gauss ? int(v * kernel[i] + .5f) : v;
            }
            out[size_t(y) * lineOut + size_t(x) * stepOut] = std::uint8_t(std::min(255, gauss ? sum : sum / n));
        }
    };
    Image wide{g.w + 2 * blur, g.h, {}}, out{g.w + 2 * blur, g.h + 2 * blur, {}};
    wide.a.resize(size_t(wide.w) * wide.h);
    out.a.resize(size_t(out.w) * out.h);
    pass(g.a, g.w, g.h, 1, g.w, wide.a, 1, wide.w);
    pass(wide.a, wide.h, wide.w, wide.w, 1, out.a, out.w, 1);
    return out;
}

/** A font in one size, with the letters that were needed so far. */
class FontFace {
public:
    /**
     * Opens a font of Windows, which takes a similar one if there is none with that name. Throws if it fails.
     * @param dc    Where to draw letters. Must outlive this.
     * @param def   Name and style.
     * @param size  Height of the letters, in pixels.
     */
    FontFace(HDC dc, const FontDef& def, int size) : dc_(dc) {
        LOGFONTW f{};
        f.lfHeight = -size;
        f.lfWeight = def.bold ? FW_BOLD : FW_NORMAL;
        f.lfItalic = def.italic;
        f.lfCharSet = BYTE(def.charset == "Japanese" ? SHIFTJIS_CHARSET : def.charset == "Latin" ? ANSI_CHARSET : DEFAULT_CHARSET);
        f.lfQuality = CLEARTYPE_NATURAL_QUALITY;
        MultiByteToWideChar(932, 0, def.face.c_str(), -1, f.lfFaceName, LF_FACESIZE - 1);
        font_ = CreateFontIndirectW(&f);
        if (!font_) throw std::runtime_error("Cannot create a font");
        auto old = SelectObject(dc_, font_);
        TEXTMETRICW m{};
        GetTextMetricsW(dc_, &m);
        ascent = m.tmAscent;
        SelectObject(dc_, old);
    }
    /** Closes the font. */
    ~FontFace() { DeleteObject(font_); }
    /** Cannot be copied. */
    FontFace(const FontFace&) = delete;
    /** Cannot be copied. */
    FontFace& operator=(const FontFace&) = delete;
    /** A letter without outline or blur. */
    struct Glyph {
        int x = 0,                      ///< From the pen to the left edge of #image, in pixels.
            y = 0,                      ///< From the baseline up to the top edge of #image, in pixels.
            advance = 0;                ///< How far the pen moves on, in pixels.
        Image image;                    ///< The picture. Empty for a space.
    };
    /**
     * Gives a letter, drawn when it is first needed.
     * @param c  The letter.
     * @return The letter. Valid as long as the font.
     */
    const Glyph& glyph(wchar_t c) {
        auto [it, fresh] = glyphs_.try_emplace(c);
        if (!fresh) return it->second;
        auto& g = it->second;
        static const auto gamma = [] {  // GDI's 65 levels, brightened
            std::vector<std::uint8_t> t;
            for (int i = 0; i <= 64; ++i) t.push_back(std::uint8_t((int(std::pow(i / 64., .4545454) * 64 + .5) * 255) >> 6));
            return t;
        }();
        const MAT2 identity{{0, 1}, {0, 0}, {0, 0}, {0, 1}};
        GLYPHMETRICS m{};
        auto old = SelectObject(dc_, font_);
        auto size = GetGlyphOutlineW(dc_, c, GGO_GRAY8_BITMAP, &m, 0, nullptr, &identity);
        if (size == GDI_ERROR) {
            GetGlyphOutlineW(dc_, c, GGO_METRICS, &m, 0, nullptr, &identity);
            size = 0;
        }
        g.x = m.gmptGlyphOrigin.x;
        g.y = m.gmptGlyphOrigin.y;
        g.advance = m.gmCellIncX;
        if (size) {
            std::vector<std::uint8_t> bits(size);
            GetGlyphOutlineW(dc_, c, GGO_GRAY8_BITMAP, &m, size, bits.data(), &identity);
            int w = int(m.gmBlackBoxX), h = int(m.gmBlackBoxY), pitch = (w + 3) & ~3;
            // Windows sometimes gives one more row than it says, and the original takes it (005013e0).
            if (pitch) h = std::max(h, int(size) / pitch);
            if (size_t(pitch) * h <= bits.size()) {
                g.image = {w, h, std::vector<std::uint8_t>(size_t(w) * h)};
                for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
                    g.image.a[size_t(y) * w + x] = gamma[std::min<int>(bits[size_t(y) * pitch + x], 64)];
            }
        }
        SelectObject(dc_, old);
        return g;
    }
    int ascent = 0;                     ///< From the top of a line to its baseline, in pixels.
private:
    HDC dc_;                            ///< Where letters are drawn. Not owned.
    HFONT font_ = nullptr;              ///< The font.
    std::unordered_map<wchar_t, Glyph> glyphs_; ///< The letters so far.
};

} // namespace

/** The inside of a Renderer. */
struct Renderer::Impl {
    static constexpr int pageSize = 1024, ///< Width and height of a texture with letters, in pixels.
        maxPages = 6;                   ///< How many of those there can be. Then all letters start over.
    ComPtr<IDirect3DDevice9> device;    ///< The device.
    ComPtr<IDirect3DVertexShader9> vs;  ///< The vertex shader.
    ComPtr<IDirect3DPixelShader9> ps[PixelShaders]; ///< The pixel shaders.
    ComPtr<IDirect3DVertexDeclaration9> layout; ///< The fields of Vertex.
    ComPtr<IDirect3DTexture9> white,    ///< One white pixel, for flat colors.
        maskTexture;                    ///< The mask: white where it is, with the size of the render target. Null until
                                        ///< a movie has one.
    ComPtr<IDirect3DSurface9> maskSurface, ///< #maskTexture as a render target.
        target,                         ///< Render target of the caller. Only during Draw().
        depth;                          ///< Depth buffer of the caller, or null. Only during Draw().
    ComPtr<IDirect3DStateBlock9> before; ///< States of the device before Draw().
    UINT maskWidth = 0,                 ///< Width of #maskTexture, in pixels.
        maskHeight = 0;                 ///< Height of #maskTexture, in pixels.
    D3DSURFACE_DESC size{};             ///< Size of #target.
    RECT clip{};                        ///< The movie's area in the target, in pixels. Nothing is drawn outside.
    /** The textures of a movie file. */
    struct Pictures {
        std::weak_ptr<const MovieData> owner; ///< The file. The textures go when it is gone.
        std::vector<ComPtr<IDirect3DTexture9>> images; ///< By index in MovieData::images. Null until first drawn.
    };
    std::unordered_map<const MovieData*, Pictures> pictures; ///< The textures of all movie files.

    // text
    HDC dc = nullptr;                   ///< Where Windows draws letters.
    /** Name, character set, size in pixels, bold, italic. */
    using FontKey = std::tuple<std::string, std::string, int, bool, bool>;
    std::map<FontKey, std::unique_ptr<FontFace>> fonts; ///< The fonts so far.
    /** Where a letter is in the textures. */
    struct Placed {
        int page = -1,                  ///< Index in #pages. -1 for a letter that shows nothing or is too large.
            x = 0,                      ///< Left edge, in pixels.
            y = 0,                      ///< Top edge, in pixels.
            w = 0,                      ///< Width, in pixels.
            h = 0;                      ///< Height, in pixels.
    };
    /** Font, letter, TextLayer::width, TextLayer::blur, TextLayer::gauss. */
    using GlyphKey = std::tuple<const FontFace*, wchar_t, int, int, bool>;
    std::map<GlyphKey, Placed> placed;  ///< The letters in the textures.
    std::vector<ComPtr<IDirect3DTexture9>> pages; ///< The textures with letters. Only the last one has room.
    int penX = 0,                       ///< Where the next letter goes in the last texture, in pixels.
        penY = 0,                       ///< Top of the row that is being filled, in pixels.
        rowHeight = 0;                  ///< Height of the highest letter in that row, in pixels.
    unsigned generation = 1;            ///< Counts up when all letters start over, see TextRun::atlas.

    // current batch
    std::vector<Vertex> batch;          ///< Triangles that are not drawn yet.
    /** What all triangles of a batch have in common. */
    struct Key {
        IDirect3DTexture9* texture = nullptr; ///< The texture.
        int blend = 0;                  ///< How it is blended, see DrawItem::blend.
        bool smooth = true;             ///< Smooths the texture.
        DrawItem::Mode mode = DrawItem::Normal; ///< What it has to do with a mask.
        /** Whether both are the same. */
        bool operator==(const Key&) const = default;
    } key;                              ///< Of the triangles in #batch.
    bool intoMask = false;              ///< The mask is the render target now.
    Stats* stats = nullptr;             ///< Where Draw() counts. Null outside of it.

    /**
     * Makes the shaders and what the texts need. Throws `std::runtime_error` if something fails.
     * @param d  The device.
     */
    explicit Impl(IDirect3DDevice9* d) : device(d) {
        auto compile = [](const char* entry, const char* model) {
            ComPtr<ID3DBlob> code, errors;
            if (FAILED(D3DCompile(shader, sizeof shader - 1, nullptr, nullptr, nullptr, entry, model,
                                  D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors)))
                throw std::runtime_error(std::string("Movie shader ") + entry + ": " +
                                         (errors ? static_cast<const char*>(errors->GetBufferPointer()) : "error"));
            return code;
        };
        auto words = [](const ComPtr<ID3DBlob>& b) { return static_cast<const DWORD*>(b->GetBufferPointer()); };
        require(d->CreateVertexShader(words(compile("vertex", "vs_2_0")), &vs), "Movie vertex shader");
        const char* names[] = {"plain", "masked", "screened", "screenedMasked", "intoMask"};
        for (int i = 0; i < PixelShaders; ++i)
            require(d->CreatePixelShader(words(compile(names[i], "ps_2_0")), &ps[i]), "Movie pixel shader");
        const D3DVERTEXELEMENT9 e[] = {
            {0, 0, D3DDECLTYPE_FLOAT2, 0, D3DDECLUSAGE_POSITION, 0},
            {0, 8, D3DDECLTYPE_FLOAT2, 0, D3DDECLUSAGE_TEXCOORD, 0},
            {0, 16, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_COLOR, 0},
            {0, 20, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_COLOR, 1},
            {0, 24, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_COLOR, 2},
            D3DDECL_END()};
        require(d->CreateVertexDeclaration(e, &layout), "Movie vertex layout");
        const std::uint8_t one[4] = {255, 255, 255, 255};
        white = texture(1, 1, one);
        dc = CreateCompatibleDC(nullptr);
        if (!dc) throw std::runtime_error("Cannot create a text device context");
        batch.reserve(4096);
    }
    /** Closes the fonts before the device context that they use. */
    ~Impl() {
        fonts.clear();
        if (dc) DeleteDC(dc);
    }

    /**
     * Makes a texture. Throws if it fails.
     * @param w     Width in pixels.
     * @param h     Height in pixels.
     * @param bgra  Its content as in Bitmap::bgra. Null for white with alpha 0.
     * @return The texture.
     */
    ComPtr<IDirect3DTexture9> texture(int w, int h, const std::uint8_t* bgra) {
        ComPtr<IDirect3DTexture9> t;
        require(device->CreateTexture(UINT(w), UINT(h), 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &t, nullptr), "Movie texture");
        D3DLOCKED_RECT r;
        require(t->LockRect(0, &r, nullptr, 0), "Movie texture lock");
        for (int y = 0; y < h; ++y) {
            auto to = static_cast<std::uint8_t*>(r.pBits) + ptrdiff_t(r.Pitch) * y;
            if (bgra) std::memcpy(to, bgra + size_t(w) * 4 * y, size_t(w) * 4);
            else for (int x = 0; x < w; ++x) std::memcpy(to + x * 4, "\xff\xff\xff\0", 4);
        }
        t->UnlockRect(0);
        return t;
    }

    // ---- text layout ------------------------------------------------------
    /**
     * Gives a font, opened when it is first needed.
     * @param def  Name and style.
     * @param px   Height of the letters, in pixels.
     * @return The font. Kept until the end.
     */
    FontFace& font(const FontDef& def, int px) {
        auto& f = fonts[FontKey{def.face, def.charset, px, def.bold, def.italic}];
        if (!f) f = std::make_unique<FontFace>(dc, def, px);
        return *f;
    }
    /**
     * Gives a letter's place in the textures. Draws it there when it is first needed.
     * @param f  The font.
     * @param c  The letter.
     * @param l  The layer, for outline and blur.
     * @return The place, or null when all textures are full.
     */
    const Placed* place(FontFace& f, wchar_t c, const TextLayer& l) {
        GlyphKey k{&f, c, l.width, l.blur, l.gauss && l.blur};
        if (auto it = placed.find(k); it != placed.end()) return &it->second;
        Placed p;
        auto& g = f.glyph(c);
        if (g.image.w) {
            auto image = blurred(outlined(g.image, l.width), l.blur, l.gauss);
            p.w = image.w;
            p.h = image.h;
            if (p.w + 2 > pageSize || p.h + 2 > pageSize) return &(placed[k] = {}); // absurdly large
            if (pages.empty() || penX + p.w + 2 > pageSize) { penX = 0; penY += rowHeight; rowHeight = 0; }
            if (pages.empty() || penY + p.h + 2 > pageSize) {
                if (int(pages.size()) == maxPages) return nullptr;
                pages.push_back(texture(pageSize, pageSize, nullptr));
                penX = penY = rowHeight = 0;
            }
            p.page = int(pages.size()) - 1;
            p.x = penX + 1;
            p.y = penY + 1;
            penX += p.w + 2;
            rowHeight = std::max(rowHeight, p.h + 2);
            RECT r{p.x, p.y, p.x + p.w, p.y + p.h};
            D3DLOCKED_RECT lock;
            require(pages.back()->LockRect(0, &lock, &r, 0), "Glyph upload");
            for (int y = 0; y < p.h; ++y) {
                auto to = static_cast<std::uint8_t*>(lock.pBits) + ptrdiff_t(lock.Pitch) * y;
                for (int x = 0; x < p.w; ++x) to[x * 4 + 3] = image.a[size_t(y) * p.w + x];
            }
            pages.back()->UnlockRect(0);
            if (stats) ++stats->glyphs;
        }
        return &(placed[k] = p);
    }
    /**
     * Breaks a text into lines and gives every letter of every layer its place.
     * @param[in,out] run  The text. Gets new TextRun::parts.
     * @return False when the textures are full. Then the text is not complete.
     */
    bool layoutRun(TextRun& run) {
        auto& d = *run.def;
        auto& f = font(*d.font, d.size);
        run.parts.clear();
        int left = int(d.left) + 2, top = int(d.top) + 2, width = int(d.right) - 2 - left;
        struct Line { size_t from, to; int width; };
        std::vector<Line> lines{{0, 0, 0}};
        for (size_t i = 0; i < run.text.size(); ++i) {
            wchar_t c = run.text[i];
            if (c == L'\r') continue;
            if (c == L'\n') { lines.back().to = i; lines.push_back({i + 1, i + 1, 0}); continue; }
            int advance = f.glyph(c).advance + d.spacing;
            if (lines.back().width + advance > width && lines.back().width) {
                lines.back().to = i;
                lines.push_back({i, i, 0});
            }
            lines.back().width += advance;
            lines.back().to = i + 1;
        }
        for (auto& l : d.layers) {
            size_t first = run.parts.size();
            int baseline = top + f.ascent, grow = l.width + l.blur;
            for (auto& line : lines) {
                int x = left + (d.align == 2 ? (width - line.width) / 2 : d.align == 1 ? width - line.width : 0);
                for (size_t i = line.from; i < line.to; ++i) {
                    wchar_t c = run.text[i];
                    if (c == L'\r') continue;
                    auto p = place(f, c, l);
                    if (!p) return false;
                    auto& g = f.glyph(c);
                    if (p->page >= 0) {
                        if (run.parts.size() == first || run.parts.back().page != p->page)
                            run.parts.push_back({p->page, l.blend, l.top, l.bottom, {}});
                        float qx = float(x + g.x - grow + l.x), qy = float(baseline - g.y - grow + l.y);
                        constexpr float s = 1.f / pageSize;
                        run.parts.back().quads.push_back({qx, qy, qx + p->w, qy + p->h, p->x * s, p->y * s,
                                                          (p->x + p->w) * s, (p->y + p->h) * s});
                    }
                    x += g.advance + d.spacing;
                }
                baseline += int(f.ascent + d.leading * 1.3333f);
            }
        }
        run.atlas = generation;
        return true;
    }
    /**
     * Makes a text ready to be drawn. When the textures are full, it throws all letters away and starts over.
     * @param run  The text. Stays incomplete if it does not fit even then.
     */
    void prepare(TextRun& run) {
        if (run.atlas == generation || layoutRun(run)) return;
        flush();                        // start over; texts on screen come back as they are drawn
        placed.clear();
        pages.clear();
        penX = penY = rowHeight = 0;
        ++generation;
        if (!layoutRun(run)) run.atlas = generation;
    }

    // ---- states -----------------------------------------------------------
    /** Sets all states of the device that drawing needs. At the start and after each hook. */
    void setup() {
        auto d = device.Get();
        d->SetVertexShader(vs.Get());
        d->SetVertexDeclaration(layout.Get());
        const float c[4] = {2.f / float(size.Width), -2.f / float(size.Height), 1.f / float(size.Width), 1.f / float(size.Height)};
        d->SetVertexShaderConstantF(0, c, 1);
        const std::pair<D3DRENDERSTATETYPE, DWORD> states[] = {
            {D3DRS_ZENABLE, FALSE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_CULLMODE, D3DCULL_NONE},
            {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE},
            {D3DRS_FOGENABLE, FALSE}, {D3DRS_COLORWRITEENABLE, 15}, {D3DRS_BLENDOP, D3DBLENDOP_ADD},
            {D3DRS_SEPARATEALPHABLENDENABLE, FALSE}, {D3DRS_SRGBWRITEENABLE, FALSE}, {D3DRS_CLIPPLANEENABLE, 0},
            {D3DRS_CLIPPING, TRUE}, {D3DRS_SCISSORTESTENABLE, TRUE}};
        for (auto [s, v] : states) d->SetRenderState(s, v);
        for (DWORD i = 0; i < 2; ++i) {
            d->SetSamplerState(i, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            d->SetSamplerState(i, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            d->SetSamplerState(i, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
            d->SetSamplerState(i, D3DSAMP_SRGBTEXTURE, FALSE);
            d->SetSamplerState(i, D3DSAMP_MINFILTER, i ? D3DTEXF_POINT : D3DTEXF_LINEAR);
            d->SetSamplerState(i, D3DSAMP_MAGFILTER, i ? D3DTEXF_POINT : D3DTEXF_LINEAR);
        }
        d->SetTexture(1, intoMask ? nullptr : maskTexture.Get());
        d->SetScissorRect(&clip);
    }
    /**
     * Changes the render target if needed.
     * @param mask  True for the mask, false for the caller's target.
     */
    void select(bool mask) {
        if (mask == intoMask) return;
        auto d = device.Get();
        intoMask = mask;
        if (mask) d->SetTexture(1, nullptr);
        d->SetDepthStencilSurface(mask ? nullptr : depth.Get());
        d->SetRenderTarget(0, mask ? maskSurface.Get() : target.Get());
        if (!mask) d->SetTexture(1, maskTexture.Get());
        d->SetScissorRect(&clip);       // a new target resets nothing but the viewport, but be sure
    }
    /** Begins a new mask: makes it if there is none of the right size, empties it and makes it the render target. */
    void clearMask() {
        flush();
        if (!maskSurface || maskWidth != size.Width || maskHeight != size.Height) {
            device->SetTexture(1, nullptr);
            maskSurface.Reset();
            maskTexture.Reset();
            require(device->CreateTexture(size.Width, size.Height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
                                          D3DPOOL_DEFAULT, &maskTexture, nullptr), "Mask texture");
            require(maskTexture->GetSurfaceLevel(0, &maskSurface), "Mask surface");
            maskWidth = size.Width;
            maskHeight = size.Height;
        }
        intoMask = false;
        select(true);
        device->Clear(0, nullptr, D3DCLEAR_TARGET, 0, 1, 0);
    }
    /** Draws the batch and empties it. */
    void flush() {
        if (batch.empty()) return;
        auto d = device.Get();
        select(key.mode == DrawItem::IntoMask);
        d->SetTexture(0, key.texture);
        DWORD filter = key.smooth ? D3DTEXF_LINEAR : D3DTEXF_POINT;
        d->SetSamplerState(0, D3DSAMP_MINFILTER, filter);
        d->SetSamplerState(0, D3DSAMP_MAGFILTER, filter);
        struct Blend { D3DBLEND src, dst; };
        static constexpr Blend blends[] = {
            {D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA}, {D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA},
            {D3DBLEND_SRCALPHA, D3DBLEND_ONE}, {D3DBLEND_ZERO, D3DBLEND_INVSRCALPHA},
            {D3DBLEND_DESTCOLOR, D3DBLEND_INVSRCALPHA}, {D3DBLEND_INVDESTCOLOR, D3DBLEND_INVSRCALPHA},
            {D3DBLEND_ONE, D3DBLEND_INVSRCCOLOR}, {D3DBLEND_ONE, D3DBLEND_ZERO}};
        int b = key.mode == DrawItem::IntoMask || key.blend < 0 || key.blend > 7 ? 0 : key.blend;
        d->SetRenderState(D3DRS_ALPHABLENDENABLE, b != 7);
        d->SetRenderState(D3DRS_SRCBLEND, DWORD(blends[b].src));
        d->SetRenderState(D3DRS_DESTBLEND, DWORD(blends[b].dst));
        bool masked = key.mode == DrawItem::Masked;
        int p = key.mode == DrawItem::IntoMask ? IntoMaskPixel : b == 6 ? (masked ? ScreenedMasked : Screened) : masked ? MaskedPixel : Plain;
        d->SetPixelShader(ps[p].Get());
        for (size_t at = 0; at < batch.size(); at += 30000)
            d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, UINT(std::min<size_t>(30000, batch.size() - at) / 3), &batch[at], sizeof(Vertex));
        if (stats) { ++stats->calls; stats->triangles += int(batch.size() / 3); }
        batch.clear();
    }
    /**
     * Prepares for more triangles. Draws the batch if they do not go together with it.
     * @param k  What the new triangles need.
     */
    void begin(const Key& k) {
        if (k == key) return;
        flush();
        key = k;
    }

    /**
     * Gives the textures of a movie file. Frees those of files that are gone.
     * @param data  The file.
     * @return A place for each picture. Null for those that were not drawn yet.
     */
    std::vector<ComPtr<IDirect3DTexture9>>& imagesOf(const MovieData& data) {
        std::erase_if(pictures, [](auto& p) { return p.second.owner.expired(); });
        auto& p = pictures[&data];
        if (p.images.empty()) {
            p.owner = data.weak_from_this();
            p.images.resize(data.images.size());
        }
        return p.images;
    }
    /**
     * Calls a clip's hook with the states that the device had before Draw(). Does nothing if the clip has none now.
     *
     * The viewport is among those states. So the caller's viewport, not the whole target, is in force after a hook.
     * @param i  DrawItem::HookBegin or DrawItem::HookEnd.
     */
    void hook(const DrawItem& i) {
        flush();
        select(i.mode == DrawItem::IntoMask);
        if (!i.instance->handler) return;
        before->Apply();
        HookContext c{i.matrix, i.color, nullptr};
        c.renderer = owner;
        i.kind == DrawItem::HookBegin ? i.instance->handler->Begin(i.instance.get(), c)
                                      : i.instance->handler->End(i.instance.get(), c);
        setup();
    }
    Renderer* owner = nullptr;          ///< The renderer that this belongs to.
};

Renderer::Renderer(IDirect3DDevice9* d) : impl_(std::make_unique<Impl>(d)) { impl_->owner = this; }
Renderer::~Renderer() = default;
IDirect3DDevice9* Renderer::device() const { return impl_->device.Get(); }
int Renderer::addFont(const std::wstring& file) { return AddFontResourceExW(file.c_str(), FR_PRIVATE, nullptr); }
void Renderer::OnLostDevice() {
    impl_->maskSurface.Reset();
    impl_->maskTexture.Reset();
    impl_->before.Reset();
}

void Renderer::Draw(const Movie& movie, const Matrix& toTarget) {
    auto& r = *impl_;
    auto d = r.device.Get();
    stats = {};
    r.stats = &stats;
    if (!r.before) require(d->CreateStateBlock(D3DSBT_ALL, &r.before), "Movie state block");
    else r.before->Capture();
    require(d->GetRenderTarget(0, &r.target), "Movie target");
    d->GetDepthStencilSurface(&r.depth);
    r.target->GetDesc(&r.size);
    D3DVIEWPORT9 viewport;
    d->GetViewport(&viewport);
    D3DVIEWPORT9 whole{0, 0, r.size.Width, r.size.Height, 0, 1};
    d->SetViewport(&whole);

    // Nothing shows outside the canvas.
    float cx[2] = {toTarget.tx, toTarget.a * canvasWidth + toTarget.c * canvasHeight + toTarget.tx};
    float cy[2] = {toTarget.ty, toTarget.b * canvasWidth + toTarget.d * canvasHeight + toTarget.ty};
    auto edge = [](float v, UINT limit) { return LONG(std::clamp(std::lround(v), 0l, long(limit))); };
    r.clip = {edge(std::min(cx[0], cx[1]), r.size.Width), edge(std::min(cy[0], cy[1]), r.size.Height),
              edge(std::max(cx[0], cx[1]), r.size.Width), edge(std::max(cy[0], cy[1]), r.size.Height)};
    r.setup();

    auto& images = r.imagesOf(movie.data());
    bool smooth = false;                // of the last picture. Letters keep it, the original never resets it for them (004cbe40)
    for (auto& item : movie.drawList()) {
        const float shift = item.mode == DrawItem::IntoMask ? .5f : 0;  // the original aims a mask at the pixels' corners, letters too
        switch (item.kind) {
        case DrawItem::ClearMask: r.clearMask(); break;
        case DrawItem::HookBegin:
        case DrawItem::HookEnd: r.hook(item); break;
        case DrawItem::Shape: {
            Matrix m = item.matrix * toTarget;
            smooth = false;
            for (auto& part : item.shape->parts) {
                if (part.image >= 0) smooth = part.smooth;
                IDirect3DTexture9* t = r.white.Get();
                if (part.image >= 0) {
                    auto& image = images[size_t(part.image)];
                    if (!image) {
                        auto& b = movie.data().images[size_t(part.image)];
                        image = r.texture(int(b.width), int(b.height), b.bgra.data());
                        ++stats.textures;
                    }
                    t = image.Get();
                }
                r.begin({t, item.blend, smooth || !onPixels(m), item.mode});
                std::uint32_t tint = part.color, mul = item.mul;
                if (part.image < 0) {           // 004d0a40: a flat color goes into the factor
                    const float c[4] = {float(tint >> 16 & 255) / 255 * item.color.mul[0], float(tint >> 8 & 255) / 255 * item.color.mul[1],
                                        float(tint & 255) / 255 * item.color.mul[2], float(tint >> 24) / 255 * item.color.mul[3]};
                    mul = pack(c);
                    tint = 0xffffffff;
                }
                for (unsigned i = 0; i < part.count; ++i) {
                    auto& v = item.shape->triangles[part.first + i];
                    r.batch.push_back({v.x * m.a + v.y * m.c + m.tx + shift, v.x * m.b + v.y * m.d + m.ty + shift, v.u, v.v,
                                       tint, mul, item.add});
                }
            }
            break;
        }
        case DrawItem::Text: {
            Matrix m = item.matrix * toTarget;
            r.prepare(*item.text);
            for (auto& part : item.text->parts) {
                r.begin({r.pages[size_t(part.page)].Get(), part.blend ? part.blend : item.blend, smooth || !onPixels(m), item.mode});
                for (auto& q : part.quads) {
                    auto corner = [&](float x, float y, float u, float v, std::uint32_t c) {
                        return Vertex{x * m.a + y * m.c + m.tx + shift, x * m.b + y * m.d + m.ty + shift, u, v, c, item.mul, item.add};
                    };
                    Vertex a = corner(q.x0, q.y0, q.u0, q.v0, part.top), b = corner(q.x1, q.y0, q.u1, q.v0, part.top),
                           c = corner(q.x1, q.y1, q.u1, q.v1, part.bottom), e = corner(q.x0, q.y1, q.u0, q.v1, part.bottom);
                    for (auto& v : {a, b, c, a, c, e}) r.batch.push_back(v);
                }
            }
            break;
        }
        }
    }
    r.flush();
    r.select(false);
    d->SetTexture(1, nullptr);
    r.before->Apply();
    d->SetViewport(&viewport);
    r.key = {};
    r.target.Reset();
    r.depth.Reset();
    r.stats = nullptr;
}

} // namespace anim
