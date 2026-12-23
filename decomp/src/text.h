/**
 * @file
 * Text on the screen that does not come from a movie, in two ways.
 *
 * - CFontTexture draws a line of text once into a texture, with a Windows font. The names over the players, the running
 *   messages and the staff roll use it.
 * - CTextGW shows notices with a bitmap font of the engine. The boot screens and the test menu use it, no game screen.
 *   Our program has neither of these screens and does not load that font.
 *
 * `text.cpp` also holds the conversions of text and numbers that are declared in `task.h` and `game.h`.
 */
#pragma once
#include <windows.h>
#include <d3d9.h>

/**
 * A line of text in a texture. 28 bytes, original name.
 *
 * Made once, then drawn like any other picture.
 */
class CFontTexture {
public:
    /** Makes an empty one, without a texture. */
    CFontTexture();
    /** Frees the texture. */
    virtual ~CFontTexture();
    /**
     * Draws a line of text into a new texture, which is just as large as the text.
     *
     * The text is drawn with Windows on a bitmap, `samples` times too large, then every pixel becomes the average of
     * `samples` x `samples`. On the bitmap the background is blue, the outline green and the glyphs are red. So the
     * three colors say how much of a pixel belongs to each. The old texture is freed first.
     * @param window        Window whose screen the bitmap is made for.
     * @param device        Direct3D device that makes the texture.
     * @param text          The text.
     * @param font          Name of the Windows font.
     * @param charset       Character set for Windows, such as `DEFAULT_CHARSET` (1).
     * @param size          Height of the line in pixels, without the outline.
     * @param weight        Weight for Windows, 0 for the font's own, 700 for bold.
     * @param outline       Width of the pen that draws around each glyph, in pixels. Half of it lies outside the glyph.
     *                      0 still draws the thinnest line possible.
     * @param outlineColor  Color of the outline, ARGB.
     * @param fillColor     Color of the glyphs, ARGB.
     * @param samples       Smoothing. 0 and less count as 1.
     * @return True when the texture is there. False without a window, device, text or font, for an empty text and when
     *         Windows cannot draw it.
     * @callers Subtitle::Subtitle(), SignSet::Load(), RunningText::Setup()
     * @quirk The first line and column lose the outer half of the outline, because the text begins at the very edge.
     *        There is no kerning: each glyph takes its cell's width plus the outline.
     * @quirk The rows of the texture are written as if they had no padding between them.
     */
    bool Make(HWND window, IDirect3DDevice9* device, const wchar_t* text, const wchar_t* font, int charset, int size,
              int weight, int outline, D3DCOLOR outlineColor, D3DCOLOR fillColor, int samples);
    /** Frees the texture. The sizes keep their old values. */
    void Release();
    /** Same as Release(). */
    void Drop();
    /** The texture, NULL without one. It stays the property of this object. */
    // EXTERN: GC471 0x00440d50
    IDirect3DTexture9* Data();
    /** Height of the texture in pixels. */
    // EXTERN: GC471 0x004367f0
    int Height();
    /** Width of the texture in pixels. */
    // EXTERN: GC471 0x00421b30
    int Width();

    IDirect3DTexture9* texture;    ///< +04 The texture, NULL without one.
    int height;                    ///< +08 Its height in pixels, with the outline.
    int width;                     ///< +0C Its width in pixels.
    int size;                      ///< +10 The height of the line that was asked for. Nothing in the source reads it.
    bool ready;                    ///< +14 The texture is complete.
    int unknown18;                 ///< Always 0. Nothing in the decompiled source reads it.
};

/** A rectangle on the screen, in pixels. */
struct TextRect {
    float left,                    ///< Left edge.
        top,                       ///< Upper edge.
        right,                     ///< Right edge.
        bottom;                    ///< Lower edge.
};

/**
 * A text of the engine, drawn with a font file of bitmaps.
 *
 * An interface of the engine, of which only the functions used here have names. `drawlist.cpp` knows one more, the one
 * that draws. Made by CreateText().
 */
class GWText {
public:
    /** Lets go of the text. */
    virtual void Release() = 0;
    /** Never called from here. */
    virtual ~GWText() {}
    virtual void Unknown08() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Unknown0C() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Unknown10() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Slot +14. Sets the text.
     * @param text  Single byte or Shift-JIS.
     */
    virtual void SetText(const char* text) = 0;
    virtual void Unknown18() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Unknown1C() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Unknown20() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Slot +24. Sets the color.
     * @param color  ARGB.
     */
    virtual void SetColor(const D3DCOLOR& color) = 0;
    virtual void Unknown28() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Slot +2C. Sets the width of the characters.
     * @param width  Width of a full width character, in pixels.
     */
    virtual void SetWidth(float width) = 0;
    virtual void Unknown30() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Slot +34. Sets the height of the characters.
     * @param height  In pixels.
     */
    virtual void SetHeight(float height) = 0;
    virtual void Unknown38() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Unknown3C() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Unknown40() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Slot +44. Sets where the text stands in its rectangle.
     * @param align  A #TextAlign.
     */
    virtual void SetAlign(int align) = 0;
    virtual void Unknown48() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Unknown4C() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Unknown50() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Unknown54() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Slot +58. Sets the rectangle for the text.
     * @param rect  In screen pixels.
     */
    virtual void SetRect(const TextRect& rect) = 0;
};

/** A font file, loaded in the background. An interface of the engine, as GWText. Made by OpenTextFont(). */
class GWTextFont {
public:
    /** Lets go of the font. */
    virtual void Release() = 0;
    /** Never called from here. */
    virtual ~GWTextFont() {}
    virtual void Unknown08() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Unknown0C() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Unknown10() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Unknown14() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Unknown18() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    /** Slot +1C. Whether the file is loaded, 0 for not yet. */
    virtual int Ready() = 0;
    virtual void Unknown20() = 0;                      ///< Unknown. Nothing in the decompiled source uses it.
    /** Slot +24. The loaded font, for CreateText(). */
    virtual void* Data() = 0;
    /** Starts to load the file. Ready() tells when it is there. */
    // EXTERN: GC471 0x00456b30
    void Load();
};
/**
 * Opens a font file, without loading it yet. Part of the engine. Our program answers NULL and never calls it.
 * @param path  Path of the file.
 * @return The font. The caller lets go of it with `Release()`.
 * @callers CTextGW::Load()
 */
// EXTERN: GC471 0x004b9910
GWTextFont* OpenTextFont(const char* path);
/**
 * Makes an empty text. Part of the engine. Our program answers NULL and never calls it.
 * @param unknown  Always 0 here.
 * @param font     The font, from GWTextFont::Data().
 * @return The text. The caller lets go of it with `Release()`.
 * @callers CTextGW::Load(), CTextGW::Rebuild()
 */
// EXTERN: GC471 0x004ba470
GWText* CreateText(int unknown, void* font);

/** What the position given to CTextGW::Print() means. */
enum TextAlign {
    ALIGN_LEFT = 0,                ///< It is the left end of the text.
    ALIGN_CENTER = 1,              ///< It is the middle of the text.
    ALIGN_RIGHT = 2                ///< It is the right end of the text.
};

/**
 * Notices in single byte or Shift-JIS text, up to 32 in a frame. 144 bytes, original name.
 *
 * There is one, SystemText(). The boot screens and the test menu of the original print with it, no game screen.
 */
class CTextGW {
public:
    /** Makes an empty one. Load() does the work. */
    CTextGW() throw();
    /** Does nothing, so Close() must have been called. */
    virtual ~CTextGW() throw();
    /**
     * Loads the font `data/font/Font.mtf` and makes the 32 texts. Must be called until it returns true.
     *
     * Called by the original's `BootStep()`, which our program replaces without this step.
     */
    bool Load();
    /** Lets go of the texts and the font. Called at the end of the original program. */
    void Close();
    /** Makes all 32 texts new and empty. False before the font is loaded. Called by the original's `MainStep()`. */
    bool Rebuild();
    /** Makes all 32 texts free for the next frame. Called by CLoopLastTask::Draw(). */
    void NewFrame();
    /**
     * Shows a line of text in this frame, in front of the menus.
     *
     * Does nothing before the font is loaded and after 32 lines in one frame.
     * @param text    Single byte or Shift-JIS text.
     * @param x       Position in pixels. See `align`.
     * @param y       Upper edge in pixels.
     * @param width   Width of a full width character in pixels. A single byte takes half of it.
     * @param height  Height of a character in pixels.
     * @param color   ARGB.
     * @param align   A #TextAlign. Every caller in the game uses #ALIGN_LEFT.
     * @quirk The box for centered and right aligned text is too wide, because `x` is counted into its width.
     */
    void Print(const char* text, int x, int y, int width, int height, D3DCOLOR color, int align);
    /** The font, NULL before the first Load(). Asked for by the original's `MainStep()`. */
    GWTextFont* Font();

    bool ready;                    ///< +04 The font is loaded and the texts are made.
    GWTextFont* font;              ///< +08 The font. NULL before Load() and after Close().
    int count;                     ///< +0C Lines printed in this frame.
    GWText* texts[32];             ///< +10 The texts, used from the first on in each frame. NULL before Load().
};
/** The one CTextGW, made on the first call. */
CTextGW* SystemText();
