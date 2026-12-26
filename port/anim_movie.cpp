/**
 * @file
 * Reads the menu movies and plays them: files, display lists, scripts, labels and the cache. See anim_movie.hpp.
 *
 * Numbers such as `004dea30` name the function of the original where the behavior was read.
 */
#include "anim_movie.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <future>
#include <set>
#include <stdexcept>

namespace anim {
namespace {

/**
 * Gives up reading a file: throws `std::runtime_error`.
 * @param why  The reason.
 */
[[noreturn]] void fail(const std::string& why) { throw std::runtime_error(why); }

// ---- file reading ---------------------------------------------------------
/** Reads numbers and texts from a piece of a file, one after the other. Every function fails at its end. */
class Reader {
public:
    /**
     * Begins to read a piece. Nothing is copied.
     * @param begin  Its first byte.
     * @param end    The byte behind it.
     * @param base   First byte of the whole file, for the positions in error messages.
     */
    Reader(const std::uint8_t* begin, const std::uint8_t* end, const std::uint8_t* base)
        : p_(begin), end_(end), base_(base) {}
    /** How many bytes are left. */
    size_t left() const { return size_t(end_ - p_); }
    /**
     * Passes over some bytes.
     * @param n  How many.
     * @return The first of them.
     */
    const std::uint8_t* take(size_t n) {
        if (n > left()) fail("Truncated movie at " + std::to_string(p_ - base_));
        auto r = p_;
        p_ += n;
        return r;
    }
    /**
     * Reads a value as it lies in memory.
     * @return The value.
     */
    template<class T> T get() { T v; std::memcpy(&v, take(sizeof v), sizeof v); return v; }
    /** Reads a number with sign, 4 bytes. */
    int i32() { return get<std::int32_t>(); }
    /** Reads a number without sign, 4 bytes. */
    std::uint32_t u32() { return get<std::uint32_t>(); }
    /** Reads a float. Fails if it is infinite or not a number. */
    float f32() {
        float v = get<float>();
        if (!std::isfinite(v)) fail("Bad number at " + std::to_string(p_ - base_));
        return v;
    }
    /** Reads a count or a frame number, 8 bytes in the file. Fails outside 0 to 1,000,000. */
    int count() {
        auto v = get<std::int64_t>();
        if (v < 0 || v > 1000000) fail("Bad count at " + std::to_string(p_ - base_));
        return int(v);
    }
    /** Reads a text that ends with a zero. */
    std::string str() {
        auto z = static_cast<const std::uint8_t*>(std::memchr(p_, 0, left()));
        if (!z) fail("Unterminated string at " + std::to_string(p_ - base_));
        std::string s(reinterpret_cast<const char*>(p_), size_t(z - p_));
        p_ = z + 1;
        return s;
    }
    /** First byte of the whole file. */
    const std::uint8_t* base() const { return base_; }
private:
    const std::uint8_t *p_,     ///< The next byte.
        *end_,                  ///< The byte behind the piece.
        *base_;                 ///< First byte of the whole file.
};

/**
 * A piece of a `.rvb` file.
 *
 * In the file: tag (4 letters), size with these 12 bytes, size of the fields, the fields, then more chunks.
 */
struct Chunk {
    char tag[5] = {};           ///< What it is, such as `FRAM`, with a zero behind it.
    Reader fields,              ///< Its own values.
        body;                   ///< The chunks inside it.
    size_t at;                  ///< Where it begins in the file, in bytes.
    /**
     * Compares the tag.
     * @param t  Four letters.
     * @return True when it is this kind of chunk.
     */
    bool is(const char* t) const { return !std::memcmp(tag, t, 4); }
    /** Gives up because nobody knows this chunk here. Throws. */
    [[noreturn]] void unknown() const {
        fail("Unknown chunk " + std::string(tag) + " at " + std::to_string(at));
    }
};
/**
 * Reads the next chunk and passes over it. Fails if its sizes do not fit.
 * @param r  Where to read.
 * @return The chunk.
 */
Chunk next(Reader& r) {
    auto head = r.take(12);
    std::uint32_t size, fields;
    std::memcpy(&size, head + 4, 4);
    std::memcpy(&fields, head + 8, 4);
    if (size < 12 || fields > size - 12) fail("Bad chunk at " + std::to_string(head - r.base()));
    auto rest = r.take(size - 12);
    Chunk c{{}, {rest, rest + fields, r.base()}, {rest + fields, rest + (size - 12), r.base()},
            size_t(head - r.base())};
    std::memcpy(c.tag, head, 4);
    return c;
}

/**
 * Reads a matrix, chunk `TRN2`. Parts without their flag keep the default.
 * @param r  Fields of the chunk.
 * @return The matrix.
 */
Matrix readMatrix(Reader r) {
    float v[6];
    for (float& f : v) f = r.f32();
    auto flags = r.u32();
    Matrix m;
    if (flags & 1) m.a = v[0];
    if (flags & 2) m.d = v[1];
    if (flags & 4) m.b = v[2];
    if (flags & 8) m.c = v[3];
    if (flags & 16) m.tx = v[4];
    if (flags & 32) m.ty = v[5];
    return m;
}

// ---- scripts --------------------------------------------------------------
/**
 * Turns the text of a script into commands.
 *
 * The files use `play`, `stop`, `gotoAndPlay`, `gotoAndStop` and `tellTarget`. An unknown word is an error that the
 * original skips (`004ee1b0`). Here only `start` is skipped, which some files have, and any other one fails. A frame
 * given without quotes and not as a number is a variable in the original, which is never set and reads as 0. That
 * leads to frame 1, as here.
 */
class ScriptParser {
public:
    /**
     * Begins to read a script.
     * @param s  The text. Not copied.
     */
    explicit ScriptParser(std::string_view s) : s_(s) {}
    /**
     * Reads commands up to the end of the block or script.
     * @param nested  True behind a `{`, so that a `}` has to follow.
     * @return The commands.
     */
    std::vector<Action> block(bool nested) {
        std::vector<Action> out;
        for (;;) {
            space();
            if (at_ >= s_.size() || s_[at_] == 0) {
                if (nested) fail("Unclosed script block");
                return out;
            }
            if (s_[at_] == '}') {
                if (!nested) fail("Stray } in script");
                ++at_;
                return out;
            }
            auto w = word();
            if (w.empty()) { ++at_; continue; }
            if (w == "play") out.push_back({Action::Play, {}, 1, {}});
            else if (w == "stop") out.push_back({Action::Stop, {}, 1, {}});
            else if (w == "gotoAndPlay" || w == "gotoAndStop") {
                Action a{w == "gotoAndPlay" ? Action::GotoPlay : Action::GotoStop, {}, 1, {}};
                argument(a);
                out.push_back(std::move(a));
            } else if (w == "tellTarget") {
                Action a{Action::Tell, {}, 1, {}};
                argument(a);
                expect('{');
                a.body = block(true);
                out.push_back(std::move(a));
            } else if (w != "start") fail("Unknown script word " + std::string(w));
        }
    }
private:
    /** Passes over spaces and line ends. */
    void space() { while (at_ < s_.size() && std::strchr(" \t\r\n", s_[at_]) && s_[at_]) ++at_; }
    /** Reads letters, digits and underscores. Empty when something else comes next. */
    std::string_view word() {
        auto from = at_;
        while (at_ < s_.size() && (std::isalnum(static_cast<unsigned char>(s_[at_])) || s_[at_] == '_')) ++at_;
        return s_.substr(from, at_ - from);
    }
    /**
     * Passes over a sign that has to come next. Fails if it does not.
     * @param c  The sign.
     */
    void expect(char c) {
        space();
        if (at_ >= s_.size() || s_[at_] != c) fail(std::string("Script needs ") + c);
        ++at_;
    }
    /**
     * Reads what a command has in brackets: a text in quotes, a number or a variable.
     * @param[out] a  Gets Action::text or Action::frame. A variable changes nothing.
     */
    void argument(Action& a) {
        expect('(');
        space();
        if (at_ < s_.size() && s_[at_] == '"') {
            auto end = s_.find('"', ++at_);
            if (end == s_.npos) fail("Unclosed script string");
            a.text = s_.substr(at_, end - at_);
            at_ = end + 1;
        } else {
            auto w = word();
            if (w.empty()) fail("Script argument missing");
            if (std::isdigit(static_cast<unsigned char>(w[0]))) a.frame = std::atoi(std::string(w).c_str());
        }
        expect(')');
    }
    std::string_view s_;        ///< The script.
    size_t at_ = 0;             ///< Index of the next letter in it.
};

// ---- chunks ---------------------------------------------------------------
/**
 * Reads a command that puts something on the display list, chunk `PLC3`.
 * @param c  The chunk.
 * @return The command.
 */
Command readPlace(Chunk& c) {
    Command out;
    out.symbol = c.fields.str();
    out.name = c.fields.str();
    c.fields.u32();
    out.depth = c.fields.i32();
    out.replace = c.fields.get<std::uint8_t>() != 0;
    out.move = c.fields.get<std::uint8_t>() != 0;
    out.clipDepth = c.fields.i32();
    while (c.body.left()) {
        auto k = next(c.body);
        if (k.is("TRN2")) {
            out.matrix = readMatrix(k.fields);
            out.hasMatrix = true;
        } else if (k.is("COLT")) {
            auto flags = k.fields.u32();
            for (float& f : out.color.mul) f = k.fields.f32();
            for (float& f : out.color.add) f = k.fields.get<std::uint8_t>() / 255.f;
            if (!flags) out.color = {};
            out.hasColor = true;
        } else k.unknown();
    }
    return out;
}

/**
 * Reads the frames of a clip or of the movie, chunk `TIME`.
 * @param c  The chunk.
 * @return The frames.
 */
Timeline readTimeline(Chunk& c) {
    Timeline t;
    t.length = c.fields.count();
    t.at.assign(size_t(t.length) + 1, -1);
    t.inForce = t.at;
    int written = 0;                // up to which frame the file says something
    auto hold = [&](int to, int index) { while (written < to && written < t.length) t.inForce[size_t(++written)] = index; };
    while (c.body.left()) {
        auto k = next(c.body);
        if (k.is("EFRM")) {             // a stretch without anything
            hold(written + k.fields.count(), -1);
            continue;
        }
        if (!k.is("FRAM")) k.unknown();
        FrameDef f;
        auto label = k.fields.str();
        if (!label.empty()) f.labels.push_back(std::move(label));
        f.number = k.fields.count();
        if (k.fields.left()) {
            for (int n = k.fields.i32(); n > 0; --n) {
                auto extra = k.fields.str();
                if (!extra.empty()) f.labels.push_back(std::move(extra));
            }
        }
        if (f.number < 1 || f.number > t.length) fail("Frame number out of range");
        while (k.body.left()) {
            auto e = next(k.body);
            if (e.is("PLC3")) f.commands.push_back(readPlace(e));
            else if (e.is("RMOV")) {
                Command r;
                r.remove = true;
                r.symbol = e.fields.str();
                r.depth = e.fields.i32();
                if (!r.symbol.empty()) fail("Removal by symbol is not supported");
                f.commands.push_back(std::move(r));
            } else if (e.is("ASRC")) {
                auto text = e.fields.str();
                f.actions = ScriptParser(text).block(false);
                f.script = true;
            } else e.unknown();
        }
        hold(f.number - 1, int(t.frames.size()) - 1);
        hold(f.number, int(t.frames.size()));
        t.at[f.number] = int(t.frames.size());
        t.frames.push_back(std::move(f));
    }
    hold(t.length, int(t.frames.size()) - 1);
    return t;
}

/** What fills a shape. */
struct Fill {
    int image = -1;                     ///< Index of the picture, -1 for a flat color.
    std::uint32_t color = 0xffffffff;   ///< The flat color as ARGB.
    bool visible = true;                ///< False for a picture without a name: nothing is drawn.
    Matrix texture;                     ///< From pixels of the picture to pixels of the shape.
};

/**
 * Reads a fill, chunk `COLF` for a flat color and `IMGF` for a picture.
 * @param c       The chunk.
 * @param images  The pictures of the movie.
 * @return The fill.
 */
Fill readFill(Chunk& c, const std::vector<Bitmap>& images) {
    Fill f;
    if (c.is("COLF")) {
        f.color = c.fields.u32();
        c.fields.u32();
        float alpha = std::clamp(c.fields.f32(), 0.f, 1.f);
        f.color = (f.color & 0xffffff) | std::uint32_t(int(alpha * 255 + .5f)) << 24;
        return f;
    }
    c.fields.get<std::uint8_t>();
    auto name = c.fields.str();
    c.fields.u32();                     // 1 repeat, 2 clamp in the author's tool; not read by the game
    f.visible = !name.empty();
    if (f.visible) {
        int n = name.rfind("Image", 0) == 0 ? std::atoi(name.c_str() + 5) : 0;
        if (n < 1 || n > int(images.size())) fail("Fill names a missing image: " + name);
        f.image = n - 1;
    }
    while (c.body.left()) {
        auto k = next(c.body);
        if (!k.is("TRN2")) k.unknown();
        f.texture = readMatrix(k.fields);
    }
    if (f.visible) {                    // the offset is in image sizes
        f.texture.tx *= float(images[f.image].width);
        f.texture.ty *= float(images[f.image].height);
    }
    return f;
}

/**
 * Reads a shape, chunk `SHAP`, and cuts its outlines into triangles. An outline can have a fill on each side.
 * @param c       The chunk, behind its name.
 * @param images  The pictures of the movie.
 * @return The shape.
 */
ShapeDef readShape(Chunk& c, const std::vector<Bitmap>& images) {
    ShapeDef out;
    std::vector<Fill> fills;
    std::vector<std::pair<float, float>> path;
    int current[2] = {};
    auto close = [&] {
        for (int side = 0; side < 2; ++side) {
            int index = current[side];
            if (index <= 0 || path.size() < 3) continue;
            if (index > int(fills.size())) fail("Fill index out of range");
            const Fill& f = fills[size_t(index) - 1];
            if (!f.visible) continue;
            float w = 1, h = 1, det = f.texture.a * f.texture.d - f.texture.b * f.texture.c;
            if (f.image >= 0) { w = float(images[f.image].width); h = float(images[f.image].height); }
            if (det == 0) fail("Fill without area");
            auto vertex = [&](std::pair<float, float> p) {
                float x = p.first - f.texture.tx, y = p.second - f.texture.ty;
                return ShapeVertex{p.first, p.second, (x * f.texture.d - y * f.texture.c) / det / w,
                                   (y * f.texture.a - x * f.texture.b) / det / h};
            };
            size_t n = path.size();
            if (path.front() == path.back()) --n;
            // Every outline in the files is convex, so a fan is enough.
            float turn = 0;
            for (size_t i = 0; i < n; ++i) {
                auto &a = path[i], &b = path[(i + 1) % n], &d = path[(i + 2) % n];
                float z = (b.first - a.first) * (d.second - b.second) - (b.second - a.second) * (d.first - b.first);
                if (z * turn < 0) fail("Concave outline is not supported");
                if (z != 0) turn = z;
            }
            ShapePart part{f.image, f.color, unsigned(out.triangles.size()), 0, f.image >= 0 && !onPixels(f.texture)}; // 004d6c10
            for (size_t i = 1; i + 1 < n; ++i)
                for (auto& p : {path[0], path[i], path[i + 1]}) out.triangles.push_back(vertex(p));
            part.count = unsigned(out.triangles.size()) - part.first;
            out.parts.push_back(part);
        }
        path.clear();
    };
    while (c.body.left()) {
        auto k = next(c.body);
        if (k.is("ANIM")) { if (k.body.left()) k.unknown(); }
        else if (k.is("FILS")) {
            while (k.body.left()) {
                auto f = next(k.body);
                if (!f.is("IMGF") && !f.is("COLF")) f.unknown();
                fills.push_back(readFill(f, images));
            }
        } else if (k.is("EDGE")) {
            bool list = false;          // fills in the middle of the edges replace the set
            std::pair<float, float> pen{0.f, 0.f};
            while (k.body.left()) {
                auto e = next(k.body);
                bool fill = e.is("IMGF") || e.is("COLF");
                if (fill) {
                    close();
                    if (!list) fills.clear();
                    fills.push_back(readFill(e, images));
                } else if (e.is("MOVE")) {
                    close();
                    pen.first = e.fields.f32();
                    pen.second = e.fields.f32();
                } else if (e.is("SSTY")) {
                    close();
                    e.fields.i32();
                    for (int& s : current) { int v = e.fields.i32(); if (v >= 0) s = v; }
                } else if (e.is("LINE")) {
                    if (path.empty()) path.push_back(pen);
                    pen.first = e.fields.f32();
                    pen.second = e.fields.f32();
                    path.push_back(pen);
                } else e.unknown();
                list = fill;
            }
            close();
        } else k.unknown();
    }
    return out;
}

/**
 * Reads a text field, chunk `EDF3`. Its style comes in two forms: with `IFO3` the text itself is added behind the
 * shadow and the outlines, with `IFO5` the file lists all layers.
 * @param r      Fields of the chunk, behind its name.
 * @param fonts  The fonts of the movie. The result points into it.
 * @return The text field.
 */
EditDef readEdit(Reader& r, const std::map<std::string, FontDef, std::less<>>& fonts) {
    EditDef e;
    e.left = r.f32(); e.top = r.f32(); e.right = r.f32(); e.bottom = r.f32();
    auto font = fonts.find(r.str());
    if (font == fonts.end()) fail("Text field names a missing font");
    e.font = &font->second;
    e.size = int(r.f32() + .5f);
    r.take(12);
    e.align = r.i32();
    auto color = r.u32();
    r.f32();
    e.text = r.str();
    e.leading = r.i32();
    r.i32();
    e.options = r.str();                // what the author typed; already compiled into the layers
    r.f32();
    r.take(12);
    TextLayer own;
    own.top = own.bottom = color;
    auto kind = r.u32();
    if (kind == 0x334f4649) {           // IFO3
        r.take(8);
        auto shadow = r.u32();
        int offset = r.i32(), blur = r.i32();
        r.u32();
        if (shadow || offset || blur) {
            TextLayer s;
            s.top = s.bottom = shadow | 0xff000000;
            s.x = s.y = offset;
            s.blur = blur;
            e.layers.push_back(s);
        }
        for (int n = r.i32(); n > 0; --n) {
            TextLayer o;
            o.width = r.i32();
            o.blur = r.i32();
            o.gauss = r.i32() == 1;
            o.top = o.bottom = r.u32() | 0xff000000;
            e.layers.push_back(o);
        }
        e.layers.push_back(own);
    } else if (kind == 0x354f4649) {    // IFO5
        r.take(8);
        for (int n = r.i32(); n > 0; --n) {
            TextLayer o;
            o.width = r.i32();
            o.blur = r.i32();
            o.gauss = r.i32() == 1;
            o.top = r.u32();
            o.bottom = r.u32();
            o.blend = r.i32();
            o.x = r.i32();
            o.y = r.i32();
            e.layers.push_back(o);
        }
        e.spacing = r.i32();
    } else fail("Unknown text style");
    if (r.left()) fail("Text field has unread data");
    for (auto& l : e.layers)
        if (l.width < 0 || l.width > 64 || l.blur < 0 || l.blur > 64) fail("Unlikely text style");
    return e;
}

/**
 * Reads the pictures.
 * @param mtx  Content of the `.mtx` file.
 * @return The pictures, in the order of the file.
 */
std::vector<Bitmap> readImages(const std::vector<std::uint8_t>& mtx) {
    Reader r(mtx.data(), mtx.data() + mtx.size(), mtx.data());
    if (std::memcmp(r.take(4), "MTX\0", 4)) fail("Not an MTX file");
    r.take(12);
    auto count = r.u32();
    r.take(12);
    if (count > 4096) fail("Too many images");
    std::vector<std::uint32_t> sizes;
    for (std::uint32_t i = 0; i < count; ++i) { sizes.push_back(r.u32()); r.take(12); }
    std::vector<Bitmap> out;
    out.reserve(count);
    for (auto size : sizes) {           // each one is an uncompressed A8R8G8B8 DDS file
        auto file = r.take(size);
        std::uint32_t h[32];
        if (size < sizeof h) fail("Image too small");
        std::memcpy(h, file, sizeof h);
        Bitmap b;
        b.height = h[3];
        b.width = h[4];
        if (h[0] != 0x20534444 && h[0] != 0x20000000) fail("Image is not a DDS file");
        if (h[22] != 32 || h[23] != 0xff0000 || h[24] != 0xff00 || h[25] != 0xff || h[26] != 0xff000000 ||
            !b.width || !b.height || b.width > 4096 || b.height > 4096 || size < 128 + b.width * b.height * 4)
            fail("Unsupported image format");
        b.bgra.assign(file + 128, file + 128 + size_t(b.width) * b.height * 4);
        out.push_back(std::move(b));
    }
    return out;
}

/**
 * Matches the first part of a path with a name (`004d1480`).
 * @param path  The path. Slashes at its start are passed over.
 * @param name  The name. An empty one always matches.
 * @return What is left of the path, or null when it does not match. A name that is only the beginning of the part also
 *         matches, and the rest is then compared with the children.
 * @quirk So `ab` finds a clip `b` inside a clip `a`.
 */
const char* match(const char* path, const char* name) {
    while (*path == '/') ++path;
    while (*name) {
        if (!*path || *path != *name) return nullptr;
        ++path; ++name;
        if (*path == '/') return *name ? nullptr : path;
    }
    return path;
}

} // namespace

// ---- basics ---------------------------------------------------------------
std::uint32_t pack(const float (&c)[4]) {   // 004d09b0
    auto b = [](float v) { return std::uint32_t(int(std::clamp(v, 0.f, 1.f) * 255 + .5f)); };
    return b(c[3]) << 24 | b(c[0]) << 16 | b(c[1]) << 8 | b(c[2]);
}

Matrix operator*(const Matrix& m, const Matrix& p) {
    return {m.a * p.a + m.b * p.c, m.a * p.b + m.b * p.d, m.c * p.a + m.d * p.c, m.c * p.b + m.d * p.d,
            m.tx * p.a + m.ty * p.c + p.tx, m.tx * p.b + m.ty * p.d + p.ty};
}
ColorTransform operator*(const ColorTransform& c, const ColorTransform& p) {
    ColorTransform r;
    for (int i = 0; i < 4; ++i) {
        r.mul[i] = c.mul[i] * p.mul[i];
        r.add[i] = c.add[i] * p.mul[i] + p.add[i];
    }
    return r;
}
bool onPixels(const Matrix& m) {
    auto size = [](float v) { return v < 0 ? -v : v; };
    auto zero = [&](float v) { return size(v) < .001f; };
    return zero(m.b) && zero(m.c) && zero(size(m.a) - 1) && zero(size(m.d) - 1) && zero(m.tx - float(int(m.tx))) &&
           zero(m.ty - float(int(m.ty)));
}
Matrix fitCanvas(int w, int h, bool rotated) {
    if (rotated) {
        float s = std::min(float(w) / canvasHeight, float(h) / canvasWidth);
        return {0, -s, s, 0, (w - s * canvasHeight) / 2, (h + s * canvasWidth) / 2};
    }
    float s = std::min(float(w) / canvasWidth, float(h) / canvasHeight);
    return {s, 0, 0, s, (w - s * canvasWidth) / 2, (h - s * canvasHeight) / 2};
}
int Timeline::label(std::string_view name) const {
    for (auto& f : frames) for (auto& l : f.labels) if (l == name) return f.number;
    return 0;
}

std::shared_ptr<const MovieData> MovieData::parse(const std::vector<std::uint8_t>& rvb,
                                                  const std::vector<std::uint8_t>& mtx) {
    auto out = std::make_shared<MovieData>();
    out->images = readImages(mtx);
    Reader r(rvb.data(), rvb.data() + rvb.size(), rvb.data());
    if (std::memcmp(r.take(4), "RVB_", 4)) fail("Not an RVB file");
    if (r.u32() != rvb.size()) fail("Movie size does not match its header");
    r.take(8);
    auto movie = next(r);
    if (!movie.is("MOVI") || r.left()) fail("Movie chunk missing");
    movie.fields.get<std::uint8_t>();
    out->fps = movie.fields.i32();
    movie.fields.i32();
    movie.fields.str();
    movie.fields.u32();                 // background colour, which the game does not draw
    out->height = movie.fields.i32();
    out->width = movie.fields.i32();
    if (out->fps != 60 || out->width != canvasWidth || out->height != canvasHeight) fail("Unexpected movie size or rate");
    bool haveRoot = false;
    std::vector<Chunk> definitions;
    while (movie.body.left()) {
        auto c = next(movie.body);
        if (c.is("PREP")) {
            for (int n = c.fields.i32(); n > 0; --n) {
                auto label = c.fields.str();
                auto path = c.fields.str();
                out->labelPaths.emplace_back(std::move(label), std::move(path));
            }
            if (c.fields.left()) fail("Label table has unread data");
        } else if (c.is("REPO")) {
            while (c.body.left()) {
                auto k = next(c.body);
                if (k.is("IMAG")) continue; // names only; the MTX file has the pictures in this order
                if (!k.is("FONT")) k.unknown();
                auto id = k.fields.str();
                FontDef f;
                f.face = k.fields.str();
                k.fields.str();             // .fdt file, never shipped
                auto flags = k.fields.u32();
                f.bold = (flags & 2) != 0;
                f.italic = (flags & 4) != 0;
                f.charset = k.fields.str();
                out->fonts.emplace(std::move(id), std::move(f));
            }
        } else if (c.is("DEFN")) {
            while (c.body.left()) definitions.push_back(next(c.body));
        } else if (c.is("TIME")) {
            out->root = readTimeline(c);
            haveRoot = true;
        } else if (c.is("EXPG")) {
            while (c.body.left()) {
                auto k = next(c.body);
                if (!k.is("EXPS")) k.unknown();
                auto id = k.fields.str();
                out->exports.emplace(k.fields.str(), std::move(id));
            }
        } else c.unknown();
    }
    if (!haveRoot || out->root.length < 1) fail("Movie has no timeline");
    for (auto& c : definitions) {
        Symbol s;
        s.id = c.fields.str();
        if (c.is("MOVC")) {
            auto t = next(c.body);
            if (!t.is("TIME") || c.body.left()) t.unknown();
            s.timeline = readTimeline(t);
        } else if (c.is("SHAP")) {
            s.kind = Symbol::ShapeKind;
            s.shape = readShape(c, out->images);
        } else if (c.is("EDF3")) {
            s.kind = Symbol::EditKind;
            s.edit = readEdit(c.fields, out->fonts);
        } else c.unknown();
        auto id = s.id;
        if (!out->symbols.emplace(std::move(id), std::move(s)).second) fail("Symbol defined twice");
    }
    // References are checked once here, so that playing cannot fail.
    auto check = [&](const Timeline& t) {
        for (auto& f : t.frames) for (auto& c : f.commands)
            if (!c.symbol.empty() && !out->symbols.contains(c.symbol)) fail("Missing symbol " + c.symbol);
    };
    check(out->root);
    for (auto& [id, s] : out->symbols) check(s.timeline);
    for (auto& [link, id] : out->exports) if (!out->symbols.contains(id)) fail("Missing export " + link);
    return out;
}

// ---- instances ------------------------------------------------------------
bool Frame::HasLabel(const char* label) const { return label && !std::strcmp(name, label); }

Matrix Instance::WorldMatrix() const {
    Matrix m = Place();
    for (auto p = parent; p; p = p->parent) m = m * p->Place();
    return m;
}

namespace {
/**
 * Sets Instance::blend from the end of the name (`004d3c40`), for example `imc_flash_ca` or `imc_x_sl_ca`.
 *
 * Looks at the last ending and at the one before it, because `_sl` or `_sp` can follow. The last one wins.
 * @param i  The instance.
 */
void readSuffix(Instance& i) {
    auto one = [&](const char* s) {
        static const char* const blends[] = {"_cn", "_ca", "_cs", "_cm", "_ci", "_cp"};
        for (int b = 0; b < 6; ++b) if (!std::strncmp(s, blends[b], 3)) i.blend = b + 1;
    };
    auto n = i.name.size();
    if (n >= 6) one(i.name.c_str() + n - 6);
    if (n >= 3) one(i.name.c_str() + n - 3);
}
/**
 * Makes an instance that is not in any clip yet.
 * @param s  Its definition.
 * @return The instance, without a holder. Its symbol, name and parent are left to the caller.
 */
Instance* create(const Symbol& s) {
    switch (s.kind) {
    case Symbol::ShapeKind: return new ShapeInstance;
    case Symbol::EditKind: {
        auto e = new EditField;
        e->SetText(s.edit.text.c_str());
        return e;
    }
    default: {
        auto c = new Clip;
        c->timeline = &s.timeline;
        return c;
    }
    }
}
} // namespace

void EditField::SetText(const char* text) {
    if (!text) text = "";
    if (text_ == text) return;
    text_ = text;
    run.reset();
}

Clip::~Clip() { for (auto& c : children) c->parent = nullptr; }

Instance* Clip::ChildAt(int d) const {
    for (auto& c : children) if (c->depth == d) return c.get();
    return nullptr;
}
void Clip::remove(int d) {
    for (size_t i = 0; i < children.size(); ++i) {
        if (children[i]->depth != d) continue;
        children[i]->parent = nullptr;
        children.erase(children.begin() + std::ptrdiff_t(i));
        return;
    }
}
void Clip::sort() {             // stable, nearly always sorted already
    for (size_t i = 1; i < children.size(); ++i)
        for (size_t j = i; j > 0 && children[j]->depth < children[j - 1]->depth; --j) std::swap(children[j], children[j - 1]);
}

Instance* Clip::place(const Command& c) {
    Instance* old = ChildAt(c.depth);
    if (old && !c.replace) {
        const std::string* id = old->symbol ? &old->symbol->id : nullptr;
        if (c.symbol.empty() || (id && *id == c.symbol)) {
            if (!c.move) {
                old->matrix = {};
                old->SetColor(nullptr);
            }
            old->active = true;
            return old;
        }
        remove(c.depth);
        old = nullptr;
    }
    auto s = root->data_->symbols.find(c.symbol);
    if (s == root->data_->symbols.end()) return nullptr;
    Ref<Instance> made(create(s->second));
    made->symbol = &s->second;
    made->name = c.name.empty() ? c.symbol : c.name;
    made->depth = c.depth;
    made->clipDepth = c.clipDepth;
    made->parent = this;
    made->root = root;
    readSuffix(*made.get());
    if (old) {                  // a replacement takes over the position, not the playhead
        made->matrix = old->matrix;
        made->color = old->color;
        made->hasColor = old->hasColor;
        remove(c.depth);
    }
    children.push_back(made);
    // ChildPlace, 004d7240: a new clip gets what its first frame holds at once.
    // No script runs and no label is announced before its own turn.
    if (auto k = made->AsClip()) if (auto f = k->timeline->find(1)) {
        for (auto& first : f->commands) {
            if (first.remove) { k->remove(first.depth); continue; }
            auto i = k->place(first);
            if (!i) continue;
            if (first.hasMatrix) i->matrix = first.matrix;
            if (first.hasColor) i->SetColor(&first.color);
        }
        k->sort();
    }
    return made.get();
}

namespace {
/** What Clip::seek() has to do at one depth: the changes of all frames on the way, put together. */
struct Pending {
    int depth;                  ///< The depth.
    bool remove;                ///< What was there before the jump goes away first.
    const Command *put,         ///< Last command that puts something there, or null.
        *move,                  ///< Last command that keeps place and color (Command::move), or null.
        *matrix,                ///< Last command with a matrix, or null.
        *color;                 ///< Last command with a color, or null.
};

/**
 * Adds the commands of a frame to those of the frames before it.
 * @param[in,out] list  One entry for each depth, sorted by depth.
 * @param f             The frame. Null does nothing.
 */
void collect(std::vector<Pending>& list, const FrameDef* f) {
    if (!f) return;
    for (auto& c : f->commands) {
        auto it = std::lower_bound(list.begin(), list.end(), c.depth, [](const Pending& p, int d) { return p.depth < d; });
        if (it == list.end() || it->depth != c.depth) it = list.insert(it, Pending{c.depth, false, nullptr, nullptr, nullptr, nullptr});
        if (c.remove) { *it = {c.depth, true, nullptr, nullptr, nullptr, nullptr}; continue; }
        (c.move ? it->move : it->put) = &c;
        if (c.hasMatrix) it->matrix = &c;
        if (c.hasColor) it->color = &c;
    }
}
} // namespace

void Clip::seek(int target) {
    target = std::max(target, 1);
    if (target != frame) {
        static thread_local std::vector<Pending> list;
        list.clear();
        bool back = target < frame;
        if (back) {
            for (auto& c : children) c->active = false;
            frame = 1;
        }
        target = std::min(target, std::max(timeline->length, 1));
        collect(list, timeline->find(frame));
        while (frame < target) collect(list, timeline->find(++frame));
        for (auto& p : list) if (p.remove) remove(p.depth);
        for (auto& p : list) {
            auto c = p.put ? p.put : p.move;
            auto i = c ? place(*c) : nullptr;
            if (!i) continue;
            if (p.matrix) i->matrix = p.matrix->matrix;
            if (p.color) i->SetColor(&p.color->color);
        }
        if (back) {
            for (size_t i = children.size(); i-- > 0;) {
                if (children[i]->active || children[i]->attached) continue;
                children[i]->parent = nullptr;
                children.erase(children.begin() + std::ptrdiff_t(i));
            }
        }
        sort();
    }
    lastAction_ = lastLabel_ = 0;
    jumped_ = true;
}
bool Clip::GotoFrame(int f) { seek(f); Play(); return true; }
bool Clip::GotoAndStop(int f) { seek(f); Stop(); return true; }
bool Clip::GotoFrame(const char* label, bool) {
    int f = label ? timeline->label(label) : 0;
    return f && GotoFrame(f);
}
bool Clip::GotoAndStop(const char* label) {
    int f = label ? timeline->label(label) : 0;
    return f && GotoAndStop(f);
}

namespace {
/**
 * Finds a clip, beginning with a clip's own name (`004d7290`).
 * @param c     Where to begin.
 * @param path  The path. May begin with `..` for the parent. The movie is its own parent.
 * @return The clip, or null.
 */
Clip* findClip(Clip* c, const char* path) {
    if (auto rest = match(path, "..")) {
        path = rest;
        if (!*rest) return c->parent ? c->parent : c;
        if (c->parent) if (auto found = findClip(c->parent, rest)) return found;
    }
    auto rest = match(path, c->Name());
    if (!rest) return nullptr;
    if (!*rest) return c;
    for (auto& child : c->children)
        if (auto k = child->AsClip()) if (auto found = findClip(k, rest)) return found;
    return nullptr;
}
EditField* findField(Clip* c, const char* path);
/**
 * Finds a text field inside a clip.
 * @param c     The clip.
 * @param rest  Path without the clip's own name.
 * @return The field, or null.
 */
EditField* fieldBelow(Clip* c, const char* rest) {
    for (auto& child : c->children) {
        if (auto k = child->AsClip()) {
            if (auto found = findField(k, rest)) return found;
        } else if (child->symbol->kind == Symbol::EditKind) {
            auto end = match(rest, child->Name());
            if (end && !*end) return static_cast<EditField*>(child.get());
        }
    }
    return nullptr;
}
/**
 * Finds a text field, beginning with a clip's own name (`004d74d0`).
 * @param c     Where to begin.
 * @param path  The path.
 * @return The field, or null.
 */
EditField* findField(Clip* c, const char* path) {
    auto rest = match(path, c->Name());
    return rest ? fieldBelow(c, rest) : nullptr;
}
} // namespace
Clip* Clip::Find(const char* path) { return path ? findClip(this, path) : nullptr; }
EditField* Clip::FindField(const char* path) { return path ? findField(this, path) : nullptr; }
Clip* Clip::FindClip(const char* path) {      // 004da650, then 004da7e0 casts: the movie itself is not a clip there
    if (path) for (auto& child : children)
        if (auto k = child->AsClip()) if (auto found = findClip(k, path)) return found == static_cast<Clip*>(root) ? nullptr : found;
    return nullptr;
}
EditField* Clip::FindEditField(const char* path) { return path ? fieldBelow(this, path) : nullptr; }

// ---- movie ----------------------------------------------------------------
Ref<Movie> Movie::create(std::shared_ptr<const MovieData> data) {
    Ref<Movie> m(new Movie);
    m->data_ = std::move(data);
    m->timeline = &m->data_->root;
    m->root = m.get();
    m->list_.reserve(256);
    return m;
}
bool Movie::Goto(const char* label) {
    if (!label) return false;
    for (auto& [known, path] : data_->labelPaths) {
        if (known != label) continue;
        auto c = Find(path.c_str());
        return c && c->GotoFrame(label);
    }
    return false;
}
bool Movie::GotoAt(const char* path, const char* label) {
    auto c = Find(path);
    return c && c->GotoFrame(label);
}
bool Movie::SetText(const char* path, const char* text) {
    auto f = FindField(path);
    if (f) f->SetText(text);
    return f != nullptr;
}
Instance* Movie::Attach(const char* link, int at, const char* parentPath, const char* newName) {
    auto s = link ? data_->exports.find(std::string_view(link)) : data_->exports.end();
    auto parentClip = Find(parentPath);
    if (s == data_->exports.end() || !parentClip) return nullptr;
    Command c;
    c.symbol = s->second;
    c.name = newName ? newName : "";
    c.depth = at;
    auto made = parentClip->place(c);
    if (made) made->attached = true;
    parentClip->sort();
    return made;
}

void Movie::run(Clip& clip, const std::vector<Action>& actions) {
    for (auto& a : actions) {
        switch (a.kind) {
        case Action::Play: clip.Play(); break;
        case Action::Stop: clip.Stop(); break;
        case Action::GotoPlay: a.text.empty() ? clip.GotoFrame(a.frame) : clip.GotoFrame(a.text.c_str()); break;
        case Action::GotoStop: a.text.empty() ? clip.GotoAndStop(a.frame) : clip.GotoAndStop(a.text.c_str()); break;
        case Action::Tell: {            // 004eb2d0
            auto path = a.text.c_str();
            Clip* from = &clip;
            if (*path == '/') from = this;
            else if (path[0] == '.' && path[1] == '/') path += 2;
            if (Ref<Clip> target = findClip(from, path))   // 004da550 starts at the clip itself
                run(*target.get(), a.body);
            break;
        }
        }
    }
}

void Movie::step(Clip& clip, const State& state, int& mask, MoviePlayer& player) {
    if (auto f = clip.timeline->find(clip.frame)) {
        // A frame's commands run on every step the playhead stands on it. While
        // it is stopped there, removals are left out.
        for (auto& c : f->commands) {
            if (c.remove) { if (clip.playing) clip.remove(c.depth); continue; }
            auto i = clip.place(c);
            if (!i) continue;
            if (c.hasMatrix) i->matrix = c.matrix;
            if (c.hasColor) i->SetColor(&c.color);
        }
    }
    clip.sort();
    clip.jumped_ = false;
    if (auto f = clip.timeline->current(clip.frame)) {
        if (f->script && clip.lastAction_ != clip.frame) {
            clip.lastAction_ = clip.frame;
            run(clip, f->actions);
        }
        if (!f->labels.empty() && clip.lastLabel_ != clip.frame) {
            clip.lastLabel_ = clip.frame;
            player.dispatch(&clip, *f);
        }
    }
    // The playhead moves before the children are drawn; what is drawn is still
    // this frame, except that the last frame goes back to the first at once.
    if (!clip.jumped_ && clip.playing) {
        if (clip.frame < clip.timeline->length) ++clip.frame;
        else if (clip.timeline->length > 1) clip.seek(1);
    }
    clip.order_ = clip.children;        // scripts further down may change the list
    for (auto& c : clip.order_) visit(*c.get(), state, mask, player);
    clip.order_.clear();
}

#ifdef PC_EDITION
std::vector<const Instance*> recorded;
#endif
void Movie::visit(Instance& i, const State& parentState, int& parentMask, MoviePlayer& player) {
    if (!i.visible) return;
    if (++nesting_ > 64) { --nesting_; return; }
    if (i.handler) i.handler->Enter(&i);
    // 004cbcb0. A mask covers the depths below its clip depth. State: 0 or a
    // clip depth, -1 inside the mask itself, -2 masked.
    int mask = parentMask;
    auto mode = DrawItem::Normal;
    if (mask >= 0 && i.clipDepth > 0) {
        list_.push_back({.kind = DrawItem::ClearMask});
#ifdef PC_EDITION
        recorded.push_back(nullptr);
#endif
        mask = -1;
        parentMask = i.clipDepth;
    }
    if (mask == -1) mode = DrawItem::IntoMask;
    else if (mask >= 0 && mask <= i.depth) mask = 0;
    else { mode = DrawItem::Masked; mask = -2; }

    State s;
    s.matrix = i.Place() * parentState.matrix;
    s.color = i.hasColor ? i.color * parentState.color : parentState.color;
    s.blend = i.blend ? i.blend : parentState.blend;
    auto add = [&](DrawItem::Kind kind) -> DrawItem& {
        auto& d = list_.emplace_back();
#ifdef PC_EDITION
        recorded.push_back(&i);
#endif
        d.kind = kind;
        d.mode = mode;
        d.blend = std::uint8_t(s.blend);
        d.matrix = s.matrix;
        return d;
    };
    if (auto clip = i.AsClip()) {
        if (i.handler) {
            auto& d = add(DrawItem::HookBegin);
            d.instance = &i;
            d.color = parentState.color;        // the clip's own color comes after this call
        }
        step(*clip, s, mask, player);
        if (i.handler) {
            auto& d = add(DrawItem::HookEnd);
            d.instance = &i;
            d.color = s.color;
        }
    } else {
        auto mul = pack(s.color.mul), plus = pack(s.color.add);
        if ((mul >> 24) + (plus >> 24) != 0) {
            if (i.symbol->kind == Symbol::ShapeKind) {
                auto& d = add(DrawItem::Shape);
                d.mul = mul;
                d.add = plus;
                d.shape = &i.symbol->shape;
                d.color = s.color;
            } else {
                auto& e = static_cast<EditField&>(i);
                if (!e.Text().empty()) {
                    if (!e.run) e.run = makeRun(i.symbol->edit, e.Text());
                    auto& d = add(DrawItem::Text);
                    d.mul = mul;
                    d.add = plus;
                    d.text = e.run;
                }
            }
        }
    }
    --nesting_;
}

void Movie::Advance(MoviePlayer& player) {
    list_.clear();
#ifdef PC_EDITION
    recorded.clear();
#endif
    int mask = 0;
    nesting_ = 0;
    visit(*this, {}, mask, player);
}

// ---- label handlers -------------------------------------------------------
int MoviePlayer::AddHandler(IFrameLabelHandler* h) {
    if (std::find(handlers_.begin(), handlers_.end(), h) != handlers_.end()) return 0;
    handlers_.push_back(h);
    return 1;
}
int MoviePlayer::RemoveHandler(IFrameLabelHandler* h) {
    auto it = std::find(handlers_.begin(), handlers_.end(), h);
    if (it == handlers_.end()) return 0;
    handlers_.erase(it);
    return 1;
}
void MoviePlayer::dispatch(Instance* clip, const FrameDef& f) {
    for (auto& l : f.labels) {
        bool sound = !l.compare(0, 3, "se_");
        if (!sound && l.compare(0, 3, "tg_")) continue; // jump targets are not announced
        if (clip->handler) clip->handler->Label(clip, l.c_str());
        Frame one(l.c_str());
        for (size_t i = 0; i < handlers_.size(); ++i) handlers_[i]->OnFrameLabel(clip, &one);
        if (sound && playSound) playSound(l.c_str() + 3);
    }
}

// ---- cache ----------------------------------------------------------------
/** A movie that was asked for. */
struct MovieCache::Entry {
    std::string mtx;            ///< File with its pictures.
    std::future<std::shared_ptr<const MovieData>> work; ///< The thread that reads it, once #started.
    MoviePtr movie;             ///< The movie. Empty before #finished, and when it failed.
    bool started = false,       ///< StartLoading() has begun to read it.
        finished = false;       ///< Loaded() has seen that it is done or failed.
};
MovieCache::MovieCache(ReadFile read) : read_(std::move(read)) {}
MovieCache::~MovieCache() = default;
int MovieCache::Request(const char* rvb, const char* mtx) {
    if (!entries_.contains(std::string_view(rvb))) {
        auto e = std::make_unique<Entry>();
        e->mtx = mtx;
        entries_.emplace(rvb, std::move(e));
    }
    return 1;
}
int MovieCache::StartLoading() {
    for (auto& [rvb, e] : entries_) {
        if (e->started) continue;
        e->started = true;
#ifdef PC_EDITION
        e->work = std::async(std::launch::async, [read = read_, change = change, rvb = rvb, mtx = e->mtx] {
            auto movie = MovieData::parse(read(rvb), read(mtx));
            if (change) change(rvb, const_cast<MovieData&>(*movie));   // nobody else has it yet
            return movie;
        });
#else
        e->work = std::async(std::launch::async, [read = read_, rvb = rvb, mtx = e->mtx] {
            return MovieData::parse(read(rvb), read(mtx));
        });
#endif
    }
    return 1;
}
void MovieCache::Wait() {
    for (auto& [rvb, e] : entries_)
        if (e->started && !e->finished) e->work.wait();
}
bool MovieCache::Loaded() {
    bool all = true;
    for (auto& [rvb, e] : entries_) {
        if (e->finished) continue;
        if (!e->started || e->work.wait_for(std::chrono::seconds(0)) != std::future_status::ready) { all = false; continue; }
        e->finished = true;
        try { e->movie = Movie::create(e->work.get()); }
        catch (const std::exception& x) { error_ = rvb + ": " + x.what(); }
    }
    return all;
}
MoviePtr MovieCache::Make(const char* rvb) {
    auto it = entries_.find(std::string_view(rvb));
    return it == entries_.end() ? MoviePtr() : it->second->movie;
}
int MovieCache::Drop(const char* rvb) {
    auto it = entries_.find(std::string_view(rvb));
    if (it != entries_.end()) entries_.erase(it);
    return 1;
}

} // namespace anim
