/**
 * @file
 * The movie player for the menus, rewritten from the library `Anim` of the engine GameWare. It plays the `.rvb` files
 * with their pictures in `.mtx` files, and only does what these files and the game need.
 *
 * `port/flow/movies.cpp` gives it the classes that the decompiled screens expect (`decomp/src/anim.h`). `anim_view`
 * and `decomp/tests/trace_movie.cpp` use it directly. It throws `std::runtime_error` for a file with anything that it
 * does not know. Addresses in the comments are where the behavior was read in the original, not source.
 *
 * - Movie::Advance() is one step of 1/60 second: display lists, scripts, label handlers. It also records what is
 *   visible.
 * - Renderer::Draw() replays that recording. It can run any number of times per step.
 *
 * The original does both in one walk (`004cec70`, `004cf540`), so a step here has the same order: a clip's scripts,
 * its labels, its playhead, its children.
 *
 * Words used here, besides those in `anim.h`:
 * - **Instance**: one thing on the screen. **Symbol**: its definition in the file, which many instances can share.
 * - **Depth**: the place of an instance among its neighbors, one instance for each. Larger ones are in front.
 * - **Timeline**: the frames of a clip, counted from 1. **Playhead**: the frame it stands on.
 */
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

struct IDirect3DDevice9;

namespace anim {

constexpr int canvasWidth = 720,    ///< Width of every movie, in pixels.
    canvasHeight = 1280;            ///< Height of every movie, in pixels.

/** Place, size and rotation in the plane: `x' = a*x + c*y + tx`, `y' = b*x + d*y + ty`. Starts as "no change". */
struct Matrix {
    float a = 1,                    ///< What x adds to x.
        b = 0,                      ///< What x adds to y.
        c = 0,                      ///< What y adds to x.
        d = 1,                      ///< What y adds to y.
        tx = 0,                     ///< Move to the right, in pixels.
        ty = 0;                     ///< Move down, in pixels.
};
/**
 * Combines two matrices.
 * @param child   The one that is applied first.
 * @param parent  The one that is applied second.
 * @return Both together.
 */
Matrix operator*(const Matrix& child, const Matrix& parent);
/**
 * Whether a picture with this matrix lies on whole pixels: not scaled and not turned, but it may be mirrored.
 *
 * Such a picture is not smoothed (`004f0c20`). The endings `_sp` and `_sl` of a name ask for one or the other, but the
 * original overrides them with this (`004e2d50`).
 * @param m  The matrix.
 * @return True when all numbers are right within 0.001. A place slightly closer to 0 than a whole number is not.
 */
bool onPixels(const Matrix& m);

/** Changes a color: `result = in * mul + add`. Order red, green, blue, alpha, with 1 as full. Starts as "no change". */
struct ColorTransform {
    float mul[4] = {1, 1, 1, 1};    ///< Factors.
    float add[4] = {};              ///< What is added after that.
};
/**
 * Combines two color changes.
 * @param child   The one that is applied first.
 * @param parent  The one that is applied second.
 * @return Both together.
 */
ColorTransform operator*(const ColorTransform& child, const ColorTransform& parent);
/**
 * Packs a color into 32 bits, as `004d09b0` does.
 * @param rgba  Red, green, blue, alpha. Limited to 0 to 1.
 * @return The color as ARGB, each part rounded to 0 to 255.
 */
std::uint32_t pack(const float (&rgba)[4]);

// ---- what a file contains -------------------------------------------------
/** A picture from the `.mtx` file. */
struct Bitmap {
    unsigned width = 0,             ///< Width in pixels, 1 to 4096.
        height = 0;                 ///< Height in pixels, 1 to 4096.
    std::vector<std::uint8_t> bgra; ///< Blue, green, red, alpha for each pixel, from the top row down.
};

/** Triangles of a shape with the same fill. */
struct ShapePart {
    int image;                      ///< Index in MovieData::images. -1 for a flat color.
    std::uint32_t color;            ///< The flat color as ARGB. White for a picture.
    unsigned first,                 ///< Index of its first corner in ShapeDef::triangles.
        count;                      ///< Number of corners, three for each triangle.
    bool smooth;                    ///< The picture is scaled or turned inside the shape, so it is always smoothed.
};
/** A corner of a triangle. */
struct ShapeVertex {
    float x,                        ///< To the right, in pixels of the shape.
        y,                          ///< Down, in pixels of the shape.
        u,                          ///< Place in the picture, 0 left to 1 right. Means nothing for a flat color.
        v;                          ///< Place in the picture, 0 top to 1 bottom. Means nothing for a flat color.
};
/** A shape, cut into triangles. */
struct ShapeDef {
    std::vector<ShapePart> parts;   ///< Its parts, in drawing order.
    std::vector<ShapeVertex> triangles; ///< The corners of all parts, three for each triangle.
};

/** A font that the movie names. The font itself comes from Windows, see Renderer::addFont(). */
struct FontDef {
    std::string face,               ///< Name of the font, in code page 932.
        charset;                    ///< `Japanese`, `Latin`, or anything else for the default.
    bool bold = false,              ///< Bold letters.
        italic = false;             ///< Slanted letters.
};

/** One way in which a text is drawn. Outlines and shadows are layers of their own, before the text itself. */
struct TextLayer {
    int width = 0,                  ///< Thickness of the outline, in pixels. 0 for the letters themselves.
        blur = 0;                   ///< How far it is blurred to each side, in pixels. 0 for sharp.
    bool gauss = false;             ///< Blurs with weights that are larger in the middle, instead of an even average.
    int x = 0,                      ///< Shift to the right, in pixels.
        y = 0;                      ///< Shift down, in pixels.
    std::uint32_t top = 0,          ///< Color at the top of each letter, as ARGB.
        bottom = 0;                 ///< Color at the bottom of each letter, as ARGB.
    int blend = 0;                  ///< How it is blended, see DrawItem::blend. 0 takes over that of the text field.
};
/** A text field. */
struct EditDef {
    float left = 0,                 ///< Left edge, in pixels of the field. The text begins 2 pixels further inside.
        top = 0,                    ///< Top edge. The text begins 2 pixels further down.
        right = 0,                  ///< Right edge. Lines are broken 2 pixels before it.
        bottom = 0;                 ///< Bottom edge. Nothing reads it, a long text runs over it.
    const FontDef* font = nullptr;  ///< The font, in MovieData::fonts.
    int size = 0,                   ///< Height of the letters, in pixels.
        align = 0,                  ///< 0 left, 1 right, 2 center.
        leading = 0,                ///< Extra space between lines, in points. One is 1.3333 pixels.
        spacing = 0;                ///< Extra space after each letter, in pixels.
    std::string text,               ///< The text at the start, in code page 932.
        options;                    ///< What the author typed as style. Nothing reads it, #layers has the result.
    std::vector<TextLayer> layers;  ///< What is drawn, from back to front.
};

/** One command of a frame's script. */
struct Action {
    /** The commands that the files use. */
    enum Kind : std::uint8_t {
        Play,                       ///< The clip plays on.
        Stop,                       ///< The clip stops at its frame.
        GotoPlay,                   ///< Goes to a frame and plays.
        GotoStop,                   ///< Goes to a frame and stops.
        Tell                        ///< Runs the commands in #body for another clip.
    } kind;                         ///< Which command.
    std::string text;               ///< The label to go to, or the path of the clip for #Tell.
    int frame = 1;                  ///< Number of the frame to go to, when #text is empty.
    std::vector<Action> body;       ///< The commands for the other clip. Only for #Tell.
};
/** A change of the display list: puts something at a depth, changes what is there, or takes it away. */
struct Command {
    bool remove = false,            ///< Takes away what is at #depth. Nothing else counts then.
        replace = false,            ///< Makes a new instance even if the same symbol is there. It takes over the place
                                    ///< and color of the old one.
        move = false,               ///< Keeps place and color of what is there, unless new ones are given. Without it
                                    ///< they go back to "no change" first.
        hasMatrix = false,          ///< #matrix is given.
        hasColor = false;           ///< #color is given.
    int depth = 0,                  ///< The depth that is meant.
        clipDepth = 0;              ///< Makes it a mask for what lies in front of it, below this depth. 0 for none.
    std::string symbol,             ///< What to put there, a key of MovieData::symbols. Empty when only something that
                                    ///< is there changes.
        name;                       ///< Name of the instance. Empty to use the symbol's.
    Matrix matrix;                  ///< New place.
    ColorTransform color;           ///< New color.
};
/** What the file says about one frame. */
struct FrameDef {
    int number = 0;                 ///< Number of the frame, from 1.
    std::vector<std::string> labels; ///< Its labels.
    std::vector<Command> commands;  ///< Changes of the display list.
    std::vector<Action> actions;    ///< Its script.
    bool script = false;            ///< It has a script, even if that has no commands.
};
/** The frames of a clip or of the movie. */
struct Timeline {
    int length = 0;                 ///< Number of frames.
    std::vector<FrameDef> frames;   ///< The frames that the file describes, in the order of the file.
    std::vector<int> at;            ///< Index in #frames by frame number, -1 for a frame without anything. Place 0 is
                                    ///< not used.
    /**
     * What the file says about a frame.
     * @param number  Number of the frame.
     * @return The frame, or null when there is nothing about it or no such frame.
     */
    const FrameDef* find(int number) const {
        return number > 0 && number < int(at.size()) && at[number] >= 0 ? &frames[at[number]] : nullptr;
    }
    /**
     * Index in #frames of the frame whose script and labels are in force, by frame number. -1 for none.
     *
     * A few frames are missing in the files, without the usual mark for an empty stretch, and there the frame before
     * counts once more (`004cec70`, `004cf7b0`).
     */
    std::vector<int> inForce;
    /**
     * The frame whose script and labels are in force, see #inForce.
     * @param number  Number of the frame.
     * @return The frame, or null when there is none.
     */
    const FrameDef* current(int number) const {
        return number > 0 && number < int(inForce.size()) && inForce[number] >= 0 ? &frames[inForce[number]] : nullptr;
    }
    /**
     * Finds a label. Upper and lower case count.
     * @param name  The label.
     * @return Number of the first frame with it, or 0.
     */
    int label(std::string_view name) const;
};
/** A definition of the file, from which instances are made. */
struct Symbol {
    std::string id;                 ///< Its name in the file, unique.
    /** What the instances are. */
    enum Kind {
        ClipKind,                   ///< A Clip, made from #timeline.
        ShapeKind,                  ///< A ShapeInstance, made from #shape.
        EditKind                    ///< An EditField, made from #edit.
    } kind = ClipKind;              ///< What the instances are. Decides which of the next three is filled in.
    Timeline timeline;              ///< Frames of a clip.
    ShapeDef shape;                 ///< Triangles of a shape.
    EditDef edit;                   ///< A text field.
};
/** A movie file that was read. Never changes, so all movies made from it share it. */
struct MovieData : std::enable_shared_from_this<MovieData> {
    std::vector<Bitmap> images;     ///< The pictures, in the order of the `.mtx` file.
    std::map<std::string, Symbol, std::less<>> symbols;         ///< The definitions, by Symbol::id.
    std::map<std::string, std::string, std::less<>> exports;    ///< Name for Movie::Attach() -> symbol.
    std::vector<std::pair<std::string, std::string>> labelPaths; ///< Label -> path of its clip, for Movie::Goto(). The
                                                                ///< first match wins.
    std::map<std::string, FontDef, std::less<>> fonts;          ///< The fonts, by their names in the file.
    Timeline root;                  ///< Frames of the movie itself.
    int fps = 60,                   ///< Frames per second. Always 60, parse() refuses others.
        width = canvasWidth,        ///< Width in pixels. Always #canvasWidth.
        height = canvasHeight;      ///< Height in pixels. Always #canvasHeight.
    /**
     * Reads a movie. All references inside it are checked, so that playing cannot fail.
     * @param rvb  Content of the `.rvb` file.
     * @param mtx  Content of the `.mtx` file with the pictures.
     * @return The movie. Never null: throws `std::runtime_error` with the reason, and often the position in the file.
     */
    static std::shared_ptr<const MovieData> parse(const std::vector<std::uint8_t>& rvb,
                                                  const std::vector<std::uint8_t>& mtx);
};

// ---- instances ------------------------------------------------------------
/**
 * Counted reference to an instance. The last one deletes it.
 * @tparam T  Instance or a class made from it.
 */
template<class T> class Ref {
public:
    /** Holds nothing. */
    Ref() = default;
    /**
     * Holds an instance.
     * @param p  The instance, or null.
     */
    Ref(T* p) : p_(p) { if (p_) p_->AddRef(); }
    /**
     * Holds the same as another reference.
     * @param o  The other one.
     */
    Ref(const Ref& o) : Ref(o.p_) {}
    /**
     * Takes over from another reference.
     * @param o  The other one. Holds nothing afterwards.
     */
    Ref(Ref&& o) noexcept : p_(o.p_) { o.p_ = nullptr; }
    /** Lets go. */
    ~Ref() { if (p_) p_->Release(); }
    /**
     * Changes to what another reference holds.
     * @param o  The other one.
     * @return This reference.
     */
    Ref& operator=(Ref o) noexcept { std::swap(p_, o.p_); return *this; }
    /** The instance, or null. */
    T* get() const { return p_; }
    /** The instance, for a call. Must not be empty. */
    T* operator->() const { return p_; }
    /** Whether it holds something. */
    explicit operator bool() const { return p_ != nullptr; }
    /** The same as get(), as the game's `MoviePtr` spells it. */
    T* Get() const { return p_; }
    /** Whether it holds something, as the game's `MoviePtr` spells it. */
    bool Valid() const { return p_ != nullptr; }
    /** Lets go. The number is not used, the game's `MoviePtr` has it too. */
    void Clear(int) { *this = Ref(); }
private:
    T* p_ = nullptr;                ///< The instance, or null.
};

class Movie;
class Clip;
class Instance;
class Renderer;

/** Where and how a clip is drawn at this moment. For IEventHandler. */
struct HookContext {
    Matrix matrix;                  ///< Place of the clip in the movie, in pixels of the movie. Renderer::Draw() has
                                    ///< not applied `toTarget` to it.
    ColorTransform color;           ///< Its color. IEventHandler::Begin() gets the parent's, without the clip's own.
    Renderer* renderer;             ///< Who draws.
};

/**
 * Hook on one instance. Lets the game draw its own things at a clip's place.
 *
 * Enter() and Label() are called from Movie::Advance(), Begin() and End() from Renderer::Draw() and only for clips.
 * The original keeps it at +1A8 of an instance. Here it has fewer functions than the game's class of the same name.
 */
class IEventHandler {
public:
    /** Does nothing by itself. */
    virtual ~IEventHandler() = default;
    /** The turn of the visible instance begins in this step. Nobody overrides it. */
    virtual void Enter(Instance*) {}
    /** Called before the clip's content is drawn, with the clip and its place. */
    virtual void Begin(Instance*, const HookContext&) {}
    /** Called after the clip's content was drawn, with the clip and its place. */
    virtual void End(Instance*, const HookContext&) {}
    /** The clip passes a label that begins with `tg_` or `se_`. Called before the label handlers. */
    virtual void Label(Instance*, const char*) {}
};

/** What a label handler receives: one label at a time. Lasts only for that call. */
class Frame {
public:
    /**
     * Wraps a label.
     * @param label  The label. Not copied.
     */
    explicit Frame(const char* label) : name(label) {}
    /**
     * One of the labels.
     * @param index  0. There is only one.
     * @return The label, or null for any other index.
     */
    const char* Label(int index) const { return index == 0 ? name : nullptr; }
    /** How many labels there are, always 1. */
    int LabelCount() const { return 1; }
    /**
     * Whether this is the label.
     * @param label  The label to compare. Null never matches.
     * @return True when it is, upper and lower case included.
     */
    bool HasLabel(const char* label) const;
    const char* name;               ///< The label.
};

/** Anything visible in a movie: a clip, a shape or a text. Lives as long as a Ref holds it. */
class Instance {
public:
    /** Counts one more holder. */
    void AddRef() { ++refs_; }
    /** Counts one holder less. The last one deletes the instance. */
    void Release() { if (--refs_ == 0) delete this; }
    /** Whether only one holder is left. */
    bool Alone() const { return refs_ == 1; }
    /** The movie it belongs to. For the movie, itself. */
    Movie* Root() const { return root; }
    /** Whether it is shown. Its parents may be hidden all the same. */
    bool IsVisible() const { return visible; }
    /**
     * Shows or hides it with everything inside. While hidden, its timeline stands still.
     * @param on  True to show it.
     */
    void SetVisible(bool on) { visible = on; }
    /**
     * Moves it, on top of the place the timeline gives. It stays when the timeline moves on (`004dad10`, `004d3210`).
     * @param m  Applied before the timeline's matrix.
     */
    void SetMatrix(const Matrix& m) { extra = m; hasExtra = true; }
    /** Its place inside its parent: the game's matrix, then the timeline's. */
    Matrix Place() const { return hasExtra ? extra * matrix : matrix; }
    /**
     * Sets its own color. Unlike SetMatrix(), the timeline uses the same place and can overwrite it.
     * @param c  The color. Copied. Null for none.
     */
    void SetColor(const ColorTransform* c) { hasColor = c != nullptr; if (c) color = *c; }
    /**
     * Sets its hook.
     * @param h  The hook, or null. Not owned.
     */
    void SetEventHandler(IEventHandler* h) { handler = h; }
    /** Its place in the movie, with all parents, in pixels. */
    Matrix WorldMatrix() const;
    /** Its name, the last part of its path. Empty for the movie, never null. */
    const char* Name() const { return name.c_str(); }
    /** This as a clip, or null for a shape or a text. */
    virtual Clip* AsClip() { return nullptr; }

    const Symbol* symbol = nullptr; ///< Its definition. Null for the movie itself.
    std::string name;               ///< Its name, or the symbol's if the author gave none.
    int depth = 0,                  ///< Its depth in the parent.
        clipDepth = 0;              ///< It is a mask for what lies in front of it, below this depth. 0 for no mask.
    int blend = 0;                  ///< How it is blended, from the end of its name, see DrawItem::blend. 0 inherits.
    bool visible = true,            ///< It is shown.
        active = true,              ///< For Clip::seek() going back: the frames up to the target have it. The others
                                    ///< are taken away.
        hasColor = false;           ///< #color counts.
    bool attached = false;          ///< Added by the game: a jump back does not take it away (`004d1790`, `004d17a0`).
    Matrix matrix,                  ///< The place that the timeline gives.
        extra;                      ///< The place that the game gives, see SetMatrix().
    bool hasExtra = false;          ///< #extra counts.
    ColorTransform color;           ///< Its own color, from the timeline or the game.
    Clip* parent = nullptr;         ///< The clip it lies in. Null for the movie, and once it was taken away.
    Movie* root = nullptr;          ///< The movie. Not counted, so an instance must not outlive its movie.
    IEventHandler* handler = nullptr; ///< Its hook, or null. Not owned.
protected:
    /** Only Release() deletes an instance. */
    virtual ~Instance() = default;
private:
    int refs_ = 0;                  ///< Number of holders.
};

/** A shape. All it needs is in its symbol. */
class ShapeInstance final : public Instance {};

struct TextRun;
/**
 * Prepares a text for drawing. The letters get their places when the renderer first draws it. In `anim_draw.cpp`.
 * @param def   The text field. Must outlive the result.
 * @param text  The text in code page 932. Only the first 255 letters count.
 * @return The text, never null.
 */
std::shared_ptr<TextRun> makeRun(const EditDef& def, const std::string& text);
/** A text field on the screen. */
class EditField final : public Instance {
public:
    /**
     * Changes the text.
     * @param text  The text in code page 932. Copied. Null means empty.
     */
    void SetText(const char* text);
    /** The text, in code page 932. */
    const std::string& Text() const { return text_; }
    std::shared_ptr<TextRun> run;   ///< The text with the places of its letters. Null until the field is first visible
                                    ///< and after each change of the text.
private:
    std::string text_;              ///< The text.
};

/** An instance with a timeline and other instances inside. */
class Clip : public Instance {
public:
    /** Lets go of everything inside. Children that somebody else holds have no parent afterwards. */
    ~Clip() override;
    /** This clip. */
    Clip* AsClip() override { return this; }
    /**
     * Goes to a label of this clip and plays from there. Labels and scripts on the way are left out.
     * @param label  The label.
     * @param now    Not used. The original's function has it too.
     * @return False when the clip has no such label. Nothing happens then.
     */
    bool GotoFrame(const char* label, bool now = false);
    /**
     * Goes to a frame and plays from there.
     * @param frame  Number of the frame. Limited to those that the clip has.
     * @return Always true.
     */
    bool GotoFrame(int frame);
    /**
     * Goes to a frame, and neither starts nor stops the clip (`004dea30`).
     * @param number  Number of the frame. Limited to those that the clip has.
     * @return Always true.
     */
    bool Seek(int number) { seek(number); return true; }
    /**
     * Goes to a label of this clip and stops there.
     * @param label  The label.
     * @return False when the clip has no such label. Nothing happens then.
     */
    bool GotoAndStop(const char* label);
    /**
     * Goes to a frame and stops there.
     * @param frame  Number of the frame. Limited to those that the clip has.
     * @return Always true.
     */
    bool GotoAndStop(int frame);
    /** Lets the clip play on from where it is. */
    void Play() { playing = true; }
    /** Stops the clip where it is. The clips inside it play on. */
    void Stop() { playing = false; }
    /** Whether it plays. */
    bool IsPlaying() const { return playing; }
    /** Number of the frame that the next step shows, from 1. While the clip plays, not the visible one, see #frame. */
    int CurrentFrame() const { return frame; }
    /** Number of its frames. */
    int FrameCount() const { return timeline->length; }
    /**
     * Finds a clip. The search starts by matching this clip's own name, like the original (`004da550`, `004d7290`).
     *
     * So `a/b` works from the movie, whose name is empty, and `../a` from a clip directly inside it. A clip without a
     * name goes by its symbol (`004dd2d6`).
     * @param path  Path such as `/a/b`, `a/b` or `../a`.
     * @return The clip, or null. Can be this clip.
     */
    Clip* Find(const char* path);
    /**
     * Finds a text field. The search starts by matching this clip's own name, as in Find() (`004d43d0`).
     * @param path  Path such as `/a/b`. `..` is not understood.
     * @return The field, or null.
     */
    EditField* FindField(const char* path);
    /**
     * Finds a clip. The same as Find(), but the search starts at the clips inside this one (`004da650`).
     * @param path  Path such as `a/b`.
     * @return The clip, or null. Never the movie itself.
     */
    Clip* FindClip(const char* path);
    /**
     * Finds a text field. The same as FindField(), but the search starts inside this clip (`004d7400`).
     * @param path  Path such as `a/b`.
     * @return The field, or null.
     */
    EditField* FindEditField(const char* path);
    /**
     * What is at a depth of this clip.
     * @param depth  The depth.
     * @return The instance, or null.
     */
    Instance* ChildAt(int depth) const;
    /** The same as Root(). */
    Movie* RootMovie() const { return root; }

    const Timeline* timeline = nullptr; ///< Its frames, in the MovieData.
    std::vector<Ref<Instance>> children; ///< What is inside, by depth from back to front.
    int frame = 1;                  ///< Playhead: the frame that the next step shows. A step moves it on after the
                                    ///< scripts and before the children, from the last frame to the first.
    bool playing = true;            ///< It plays. A new clip does.
private:
    friend class Movie;             ///< Runs the timelines.
    /**
     * Moves the playhead and rebuilds the display list from the difference (`004dea30`).
     *
     * Nothing on the way runs: no scripts, no labels. The target frame's own ones run in the next step, also when the
     * clip is there already. Going back, it takes away what the frames up to the target do not have.
     * @param target  Number of the frame. Limited to those that the clip has.
     */
    void seek(int target);
    /**
     * Carries out a command that puts or changes something (`004dc4b0`). Its matrix and color are left to the caller.
     *
     * A new clip gets what its first frame holds at once.
     * @param c  The command, not a removal.
     * @return The instance at that depth, new or old. Null when there is nothing and no such symbol.
     */
    Instance* place(const Command& c);
    /**
     * Takes away what is at a depth. Does nothing if that is empty.
     * @param depth  The depth.
     */
    void remove(int depth);
    /** Sorts #children by depth. */
    void sort();
    int lastAction_ = 0,            ///< Frame whose script ran last, so that it runs once. 0 after a jump.
        lastLabel_ = 0;             ///< Frame whose labels were told last, so that they are told once. 0 after a jump.
    bool jumped_ = false;           ///< seek() was called in this step, so the playhead stays where it is.
    std::vector<Ref<Instance>> order_; ///< Copy of #children while a step goes through them. Empty otherwise.
};

/** Somebody who wants to hear about the labels that begin with `tg_` or `se_`. */
class IFrameLabelHandler {
public:
    /** Does nothing by itself. */
    virtual ~IFrameLabelHandler() = default;
    /**
     * Called when a clip of any movie passes such a label, in Movie::Advance().
     * @param clip   The clip with the label.
     * @param frame  The label. Lasts only for this call.
     */
    virtual void OnFrameLabel(Instance* clip, Frame* frame) = 0;
};

/** The list of those who are told about labels (`004cf540`). In spite of the name, Movie::Advance() plays. */
class MoviePlayer {
public:
    /**
     * Adds somebody to the list (`004d0210`).
     * @param handler  Who. Not owned.
     * @return 1, or 0 when it is in the list already.
     */
    int AddHandler(IFrameLabelHandler* handler);
    /**
     * Takes somebody off the list (`004cf9b0`).
     * @param handler  Who.
     * @return 1, or 0 when it was not in the list.
     */
    int RemoveHandler(IFrameLabelHandler* handler);
    std::function<void(const char* name)> playSound; ///< Called for `se_` labels with the rest of the label, after the
                                                     ///< handlers. May be empty, and nobody sets it.
private:
    friend class Movie;             ///< Reports the labels.
    /**
     * Tells the clip's hook and then all handlers about the labels of a frame. Only `tg_` and `se_` count, the others
     * are places to jump to.
     * @param clip   The clip.
     * @param frame  The frame.
     */
    void dispatch(Instance* clip, const FrameDef& frame);
    std::vector<IFrameLabelHandler*> handlers_; ///< Who is told, in this order. Not owned.
};

/** One visible thing of the recording that Movie::Advance() makes, in drawing order. */
struct DrawItem {
    /** What to do. */
    enum Kind : std::uint8_t {
        Shape,                      ///< Draw #shape.
        Text,                       ///< Draw #text.
        HookBegin,                  ///< Call IEventHandler::Begin() of #instance.
        HookEnd,                    ///< Call IEventHandler::End() of #instance.
        ClearMask                   ///< Empty the mask, a new one begins. Nothing else is set.
    } kind;                         ///< What to do.
    /** What it has to do with a mask. */
    enum Mode : std::uint8_t {
        Normal,                     ///< Nothing.
        IntoMask,                   ///< It is part of the mask itself and is not seen.
        Masked                      ///< It is seen only where the mask is.
    } mode = Normal;                ///< What it has to do with a mask.
    /**
     * How it is blended, with the ending of the name that asks for it.
     *
     * 0 and 1 (`_cn`) normal, 2 (`_ca`) added, 3 (`_cs`) darkens by its alpha, 4 (`_cm`) multiplied, 5 (`_ci`)
     * multiplied with the reverse of the background, 6 (`_cp`) screen, 7 replaces the background. Only a text layer
     * can have 7.
     */
    std::uint8_t blend = 0;
    std::uint32_t mul = 0xffffffff, ///< Factors of the color as ARGB, rounded like the original. Shapes and texts only.
        add = 0;                    ///< What is added after that, as ARGB.
    Matrix matrix;                  ///< Its place in the movie, in pixels.
    const ShapeDef* shape = nullptr; ///< The shape, or null.
    std::shared_ptr<TextRun> text;  ///< The text, or null.
    Ref<Instance> instance;         ///< The clip with the hook. Hooks only.
    ColorTransform color;           ///< The color before rounding. Hooks and shapes only.
};

/** A whole movie, the outermost clip. Its name is empty. */
class Movie : public Clip {
public:
    /**
     * Makes a movie that stands before its first step, with nothing in it yet.
     * @param data  The file. Kept as long as the movie lives.
     * @return The movie.
     */
    static Ref<Movie> create(std::shared_ptr<const MovieData> data);
    /**
     * Goes to a label anywhere in the movie and plays from there (`004daf20`). Only the clip with the label jumps.
     * @param label  The label. Looked up in MovieData::labelPaths.
     * @return False when the list does not have it, or its clip is not on the display list now.
     */
    bool Goto(const char* label);
    /**
     * Goes to a label of one clip and plays from there (`004daf60`).
     * @param clip   Path of the clip.
     * @param label  The label.
     * @return False when there is no such clip or label.
     */
    bool GotoAt(const char* clip, const char* label);
    /**
     * Changes the text of a field (`004dc330`).
     * @param field  Path of the text field.
     * @param text   The text in code page 932. Copied. Null means empty.
     * @return False when there is no such field.
     */
    bool SetText(const char* field, const char* text);
    /**
     * Creates an exported symbol inside a clip (`004df7b0`). A jump back of that clip does not take it away.
     * @param link        Name in MovieData::exports.
     * @param depth       Its depth. The same symbol there is used again with its place and color set back, another one
     *                    is replaced.
     * @param parentPath  Path of the clip that gets it.
     * @param name        Name of the instance. Empty or null to use the symbol's.
     * @return The instance, owned by the clip. Null when there is no such export or clip.
     */
    Instance* Attach(const char* link, int depth, const char* parentPath, const char* name = "");
    /**
     * Plays one step of 1/60 second and records what is visible. A hidden movie stands still and records nothing.
     * @param player  Who is told about labels.
     */
    void Advance(MoviePlayer& player);
    /** What the last step recorded, in drawing order. */
    const std::vector<DrawItem>& drawList() const { return list_; }
#ifdef PC_EDITION
    /** The same, to draw it in another arrangement. Whoever changes it puts it back. */
    std::vector<DrawItem>& arrangement() { return list_; }
#endif
    /** The file. */
    const MovieData& data() const { return *data_; }
private:
    friend class Clip;              ///< Needs the symbols.
    /** What an instance hands down to those inside it. */
    struct State {
        Matrix matrix;              ///< Place in the movie.
        ColorTransform color;       ///< Color with that of all parents.
        int blend = 0;              ///< How to blend, see DrawItem::blend.
    };
    /**
     * An instance's turn in a step: records it, and for a clip runs step(). Left out when it is hidden or more than 64
     * levels deep. Something fully transparent is not recorded, but a transparent clip plays on.
     * @param instance            The instance.
     * @param parent              Place, color and blending of the parent.
     * @param[in,out] parentMask  State of the parent's mask (`004cbcb0`): 0 none, above 0 the clip depth of the last
     *                            mask, -1 inside the mask itself, -2 masked. A new mask changes it.
     * @param player              Who is told about labels.
     */
    void visit(Instance& instance, const State& parent, int& parentMask, MoviePlayer& player);
    /**
     * A clip's turn in a step (`004cec70`): commands, script, labels, playhead, children.
     * @param clip          The clip.
     * @param state         Its place, color and blending.
     * @param[in,out] mask  State of the mask for its children, see visit().
     * @param player        Who is told about labels.
     * @quirk A playing clip on its last frame goes back to the first before its children are drawn. So what only the
     *        last frame holds is never seen, and the first frame is seen twice.
     */
    void step(Clip& clip, const State& state, int& mask, MoviePlayer& player);
    /**
     * Runs a script. A clip that Action::Tell does not find is skipped with its commands.
     * @param clip     The clip that the commands are for.
     * @param actions  The commands.
     */
    void run(Clip& clip, const std::vector<Action>& actions);
    std::shared_ptr<const MovieData> data_; ///< The file.
    std::vector<DrawItem> list_;    ///< The recording of the last step.
    int nesting_ = 0;               ///< How deep visit() is at this moment.
};

/** Counted reference to a movie. */
using MoviePtr = Ref<Movie>;
#ifdef PC_EDITION
/**
 * Is told for each new entry of a recording what it belongs to, at that very moment. Null where a mask begins. Later the instance
 * may be gone: a script further down can remove it in the same step. Null for nobody.
 */
extern void (*recorder)(const Instance* i);
#endif

/** Loads movies on worker threads and keeps one instance per file name. */
class MovieCache {
public:
    /** Reads a whole file. Called on several threads at once. May throw. */
    using ReadFile = std::function<std::vector<std::uint8_t>(const std::string& path)>;
    /**
     * Makes an empty cache.
     * @param read  How to read a file.
     */
    explicit MovieCache(ReadFile read);
    /** Lets go of all movies. Waits for those that are being loaded. */
    ~MovieCache();
    /**
     * Asks for a movie (`004e2280`). Does nothing if its file was asked for already.
     * @param rvb  File with the movie. It also is the name for Make() and Drop().
     * @param mtx  File with its pictures.
     * @return Always 1.
     */
    int Request(const char* rvb, const char* mtx);
    /** Begins to load all files that were asked for, one thread for each. Always 1 (`004e1700`). */
    int StartLoading();
    /** Waits until everything that was started is loaded. For tests that run faster than the disk. */
    void Wait();
    /**
     * Whether all files that were asked for are done (`004e1b30`). Makes the movies out of those that are.
     *
     * False also for a file without StartLoading(). A file that failed counts as done, see error().
     */
    bool Loaded();
    /**
     * Gives a loaded movie, the same one each time (`004e1bc0`).
     * @param rvb  The file name given to Request().
     * @return The movie. Empty when it was not asked for, failed, or Loaded() has not seen it done yet.
     */
    MoviePtr Make(const char* rvb);
    /**
     * Forgets a movie (`004e2050`). Those who hold it can still use it. Waits if it is being loaded.
     * @param rvb  The file name given to Request(). An unknown one does nothing.
     * @return Always 1.
     */
    int Drop(const char* rvb);
    /** Name of the last file that failed, with the reason. Empty when none did. */
    std::string error() const { return error_; }
#ifdef PC_EDITION
    std::function<void(const std::string& path, MovieData& movie)> change; ///< Called for each movie that was read,
                                    ///< with the path of its `.rvb` file, to add something. On the thread that loads it.
#endif
private:
    struct Entry;
    ReadFile read_;                 ///< How to read a file.
    std::map<std::string, std::unique_ptr<Entry>, std::less<>> entries_; ///< The files, by the name of the `.rvb` file.
    std::string error_;             ///< See error().
};

// ---- drawing --------------------------------------------------------------
/** Draws movies with Direct3D 9. Keeps their pictures and the letters of their texts as textures. */
class Renderer {
public:
    /**
     * Makes the shaders and an empty store of letters. Throws `std::runtime_error` if that fails.
     * @param device  The device. Kept.
     */
    explicit Renderer(IDirect3DDevice9* device);
    /** Frees the textures and fonts. */
    ~Renderer();
    /** Cannot be copied. */
    Renderer(const Renderer&) = delete;
    /** Cannot be copied. */
    Renderer& operator=(const Renderer&) = delete;
    /**
     * Makes a font file known to this program only, for the names in FontDef. Call before the first text is drawn.
     * @param file  Path of the font file.
     * @return Number of fonts that were added, 0 if it failed.
     */
    static int addFont(const std::wstring& file);
    /**
     * Draws what the last step of a movie recorded, into the current render target. Nothing shows outside the movie's
     * 720 by 1280 pixels. The states of the device are the same afterwards. Can throw `std::runtime_error`.
     * @param movie     The movie.
     * @param toTarget  From pixels of the movie to pixels of the render target. The viewport does not count.
     */
    void Draw(const Movie& movie, const Matrix& toTarget);
    /** Frees what a lost device would keep. Call before `IDirect3DDevice9::Reset`. */
    void OnLostDevice();
    /** The device. */
    IDirect3DDevice9* device() const;
    /** Counts what the last Draw() did. */
    struct Stats {
        int calls = 0,              ///< Batches that were drawn.
            triangles = 0,          ///< Triangles in them.
            textures = 0,           ///< Pictures that were copied into new textures.
            glyphs = 0;             ///< Letters that were copied into a texture.
    } stats;                        ///< Counts of the last Draw().
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;    ///< Everything else, in `anim_draw.cpp`.
};

/**
 * The largest centered movie inside a target. Used by `anim_view` only.
 * @param targetWidth   Width of the target, in pixels.
 * @param targetHeight  Height of the target, in pixels.
 * @param rotated       Turns the movie a quarter to the left, for a target that is wider than high.
 * @return The matrix for Renderer::Draw().
 */
Matrix fitCanvas(int targetWidth, int targetHeight, bool rotated = false);

} // namespace anim
