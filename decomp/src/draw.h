/**
 * @file
 * Shared drawing helpers: world matrix stack, lines, rings, numbers, the gauge and colors.
 *
 * The shapes with a shader of their own have a **renderer**: an object with the shader, its constants and the corners.
 * `renderers.cpp` makes them once when the program starts, only the gauge's comes and goes with the panel. The
 * functions that draw with them are spread over `draw.cpp`, `panel.cpp` and `patterns.cpp`.
 *
 * Colors come in two orders, both as one number:
 * - **RRGGBBAA**, red in the highest byte. Charts and most of the game's own code use it.
 * - **ARGB**, alpha in the highest byte, as Direct3D has it (D3DCOLOR).
 *
 * Most functions here leave the device without shader, vertex layout and corners.
 */
#pragma once
#include "d3dx.h"

/** A color as hue, saturation and value, for making it darker or paler. Used on the stack, for one color at a time. */
struct HsvColor {
    /**
     * Takes a color and works out #hue, #saturation and #value.
     * @param newR  Red, 0 to 255.
     * @param newG  Green, 0 to 255.
     * @param newB  Blue, 0 to 255.
     * @callers Unpack(), Dim(), CTuneGameManager::DrawProps(), CTuneGameManager::DrawNotes(),
     *          CTuneGameManager::DrawStage()
     */
    void FromRgb(int newR, int newG, int newB);
    /**
     * Works out #r, #g and #b from the other three, with whole numbers.
     * @callers Dim(), CTuneGameManager::DrawProps(), CTuneGameManager::DrawNotes(), CTuneGameManager::DrawStage()
     * @quirk Brings the result into 0 to 255 only for real colors. A gray (#saturation 0) can be above 255.
     */
    void ToRgb();
    /**
     * FromRgb() for a packed color.
     * @param rgba  RRGGBBAA. The alpha is lost.
     * @callers CTuneGameManager::DrawNotes()
     */
    // EXTERN: GC471 0x0043b6f0
    void Unpack(int rgba);
    /** The color of #r, #g and #b as RRGGBBAA with alpha 0. Callers add the alpha. */
    // EXTERN: GC471 0x0043b730
    int Pack();

    float hue;                     ///< Degrees, 0 to 360: 0 red, 120 green, 240 blue. 0 for grays.
    float saturation;              ///< 0 to 255, 0 is gray.
    float value;                   ///< Brightness, 0 to 255. The largest of red, green and blue.
    int r,                         ///< Red, 0 to 255.
        g,                         ///< Green, 0 to 255.
        b;                         ///< +0C Blue, 0 to 255. The offset is that of #r, the first of the three.
};
/**
 * Mixes two colors, each of the four bytes on its own.
 * @param from  Color for 0.
 * @param to    Color for 1, in the same order of bytes.
 * @param part  Share of `to`, 0 to 1.
 * @return The mixed color, in the same order.
 * @callers CTuneGameManager::DrawStage()
 */
int BlendColors(int from, int to, float part);

/**
 * Makes the device's world matrix the base for everything until PopWorld().
 *
 * There is room for 128 of them, which nothing checks. The game needs one.
 * @param device  The device to draw with, GetDevice().
 * @callers Avatar::Draw(), Sprite::Draw(), CTuneGameManager::DrawStage()
 */
void PushWorld(IDirect3DDevice9* device);
/**
 * Ends the last PushWorld() and sets the base before it as the world matrix.
 * @param device  The device to draw with, GetDevice().
 * @callers Avatar::Draw(), Sprite::Draw(), CTuneGameManager::DrawStage()
 * @quirk The matrix that the device had before PushWorld() does not come back. After the outermost pair the world matrix
 *        is always the unit matrix.
 */
void PopWorld(IDirect3DDevice9* device);
/**
 * The base set by the last PushWorld(), not the matrix that the device has now.
 * @param[out] matrix  The base. The unit matrix without PushWorld().
 * @callers SpriteManager::Flush(), CTuneGameManager::DrawRibbon(), CTuneGameManager::DrawBand(),
 *          CTuneGameManager::DrawPair(), DrawPattern3()
 */
void GetWorld(D3DXMATRIX* matrix);
/**
 * Sets the device's world matrix.
 * @param device  The device to draw with, GetDevice().
 * @param matrix  Combined with the base of PushWorld(): base times matrix. NULL sets the base alone.
 * @param unused  Not used. Always 0.
 * @callers PopWorld(), Avatar::Draw(), SpriteDraw::Draw(), SpriteManager::Flush(), Sprite::Draw() and the drawing
 *          functions of CTuneGameManager
 */
void SetWorld(IDirect3DDevice9* device, const D3DXMATRIX* matrix, int unused);

/** One corner of a line or ribbon. 16 bytes. */
struct LineVertex {
    float x,                       ///< Place in the scene.
        y,                         ///< Place in the scene.
        z;                         ///< Place in the scene.
    float part;                    ///< Mixes the two colors of DrawLines(): 0 takes the first one, 1 the second.
};

/**
 * Draws the track, its ribbons and the lines of the linked players. See lineRenderer.
 *
 * It has ten buffers and changes to the next one after each drawing, so the graphics card is not disturbed while it
 * still reads the last one.
 */
struct LineRenderer {
    /** Makes the buffers and compiles the shader. Without a shader the four handles stay unset. */
    LineRenderer();
    /** Frees everything. */
    ~LineRenderer();

    IDirect3DVertexBuffer9* buffers[10];                      ///< Room for #kMaxLineVertices corners each.
    int current;                   ///< +28 Buffer for the next line, 0 to 9.
    IDirect3DVertexShader9* shader;                           ///< The compiled lineCode.
    ID3DXConstantTable* constants;                            ///< Sets the shader's constants.
    IDirect3DVertexDeclaration9* layout;                      ///< lineLayout.
    D3DXHANDLE first;              ///< +38 Constant `s_startColor`, the color for LineVertex::part 0.
    D3DXHANDLE second;             ///< Constant `s_endColor`, the color for LineVertex::part 1.
    D3DXHANDLE shift;              ///< Constant `s_offset`, added to every corner.
    D3DXHANDLE transform;          ///< +44 Constant `s_WVS`, from the scene to the screen.
};
/** The renderer for DrawLines(). Made by MakeLineRenderer(). */
// GLOBAL: GC471 0x007f105c
extern LineRenderer* lineRenderer;

/** Most corners that a line can have. */
const int kMaxLineVertices = 4096;
/**
 * Opens the current buffer of lineRenderer for writing. UnlockLines() must follow, then DrawLines().
 * @return Room for #kMaxLineVertices corners.
 * @callers DrawSavedLine(), CTuneGameManager::DrawRibbon(), CTuneGameManager::DrawBand(), CTuneGameManager::DrawPair()
 */
LineVertex* LockLines();
/** Ends the writing that LockLines() began. */
void UnlockLines();
/**
 * Draws what was written since LockLines() and moves on to the next buffer.
 * @param transform  From the scene to the screen: world, view and projection.
 * @param first      Color for LineVertex::part 0, RRGGBBAA.
 * @param second     Color for LineVertex::part 1, RRGGBBAA.
 * @param x          Added to every corner. Linked players' lines run beside the path this way.
 * @param y          The same for y.
 * @param z          The same for z.
 * @param width      -1 for a line of one pixel through the corners. Any other number for a ribbon (triangle strip),
 *                   whose real width the corners already have.
 * @param count      Number of corners.
 * @callers DrawSavedLine(), CTuneGameManager::DrawRibbon(), CTuneGameManager::DrawBand(), CTuneGameManager::DrawPair()
 */
void DrawLines(const D3DXMATRIX* transform, int first, int second, float x, float y, float z, float width, int count);

/** Draws circles and polygons as lines. See ringRenderer. */
struct RingRenderer {
    /** Makes the 64 corners and compiles the shader. Without a shader the three handles stay unset. */
    RingRenderer();
    /** Frees everything. */
    ~RingRenderer();

    IDirect3DVertexBuffer9* corners;                          ///< The numbers 0 to 63. The shader turns them into places.
    IDirect3DVertexShader9* shader;                           ///< The compiled ringCode.
    ID3DXConstantTable* constants;                            ///< Sets the shader's constants.
    IDirect3DVertexDeclaration9* layout;                      ///< ringLayout.
    D3DXHANDLE color;              ///< +10 Constant `s_color`.
    D3DXHANDLE shape;              ///< +14 Constant `s_rad`: angle of one side in radians, then the radius.
    D3DXHANDLE transform;          ///< +18 Constant `s_WVS`, from the ring's plane to the screen.
};
/** The renderer for DrawRing(). Made by MakeRingRenderer(). */
// GLOBAL: GC471 0x007f24e4
extern RingRenderer* ringRenderer;
/**
 * Draws a ring, one pixel wide. The circle that closes in on a target.
 * @param transform  From the ring's own plane, with the center at 0, to the screen.
 * @param size       Radius, in the units of `transform`.
 * @param color      ARGB.
 * @param sides      Number of sides, at most 63. The game uses 24.
 * @callers CTuneGameManager::DrawNotes()
 */
void DrawRing(const D3DXMATRIX* transform, float size, int color, int sides);

/** A corner in one color, for shapes without a shader. 16 bytes. */
struct FlatVertex {
    float x,                       ///< Place, in the current world matrix.
        y,                         ///< Place, in the current world matrix.
        z;                         ///< Place, in the current world matrix.
    D3DCOLOR color;                ///< ARGB.
};
/** The layout of FlatVertex for Direct3D. */
const DWORD kFlatFormat = D3DFVF_XYZ | D3DFVF_DIFFUSE;

/**
 * The level bars of background pattern 3. See waveRenderer.
 *
 * 32 bars lie on top of each other, each solid in the middle and clear at both ends.
 */
struct WaveRenderer {
    /** Makes the corners and compiles the shader. */
    WaveRenderer();
    /** Frees everything. */
    ~WaveRenderer();

    IDirect3DVertexBuffer9* corners;                          ///< 32 bars of 12 WaveVertex.
    IDirect3DVertexShader9* shader;                           ///< The compiled waveCode.
    ID3DXConstantTable* constants;                            ///< Sets the shader's constants.
    IDirect3DVertexDeclaration9* layout;                      ///< waveLayout.
};
/** The renderer for DrawWave(). Made by MakeWaveRenderer(). */
// GLOBAL: GC471 0x007f24f8
extern WaveRenderer* waveRenderer;

/** Draws the gauge of the panel. See gaugeRenderer. */
struct GaugeRenderer {
    /**
     * Compiles the shader and makes the five rectangles.
     * @quirk If the shader does not compile, #corners and #layout stay unset, and the destructor then frees random
     *        addresses.
     */
    GaugeRenderer();
    /** Frees everything. */
    ~GaugeRenderer();

    IDirect3DVertexShader9* shader;                           ///< The compiled gaugeCode.
    ID3DXConstantTable* constants;                            ///< Sets the shader's constants.
    IDirect3DVertexBuffer9* corners;                          ///< Frame, bar, bright bar, clear line and glow, 6
                                                              ///< GaugeVertex each.
    IDirect3DVertexDeclaration9* layout;                      ///< gaugeLayout.
    D3DXHANDLE transform;          ///< +10 Constant `s_WVS`, from pixels to the screen.
};
/** The renderer for DrawGauge(). Made by MakeGaugeRenderer(). */
// GLOBAL: GC471 0x007f24e8
extern GaugeRenderer* gaugeRenderer;

/** Draws numbers with digits from a texture. See numberRenderer. */
struct NumberRenderer {
    /**
     * Compiles the shader and makes the corners.
     * @quirk If the shader does not compile, #corners stays unset, and the destructor then frees a random address.
     */
    NumberRenderer();
    /** Frees everything. */
    ~NumberRenderer();

    IDirect3DVertexShader9* shader;                           ///< The compiled numberCode.
    ID3DXConstantTable* constants;                            ///< Sets the shader's constants.
    IDirect3DVertexBuffer9* corners;                          ///< Ten characters of 6 NumberVertex, the last digit first.
    D3DXHANDLE transform;          ///< +0C Constant `s_WVS`, from pixels to the screen.
};
/** The renderer for DrawNumber(). Made by MakeNumberRenderer(). */
// GLOBAL: GC471 0x007f24ec
extern NumberRenderer* numberRenderer;
/** Makes the renderer for the words 1ST to 4TH at the start of the program. Nothing draws with it. Always true. */
bool MakeRankRenderer();
/** Frees that renderer at the end of the program. Always true. */
bool DropRankRenderer();
/** Makes the renderer for a shader over the whole screen, unless it exists. Nothing draws with it. */
void MakeScreenRenderer();
/** Frees that renderer at the end of the program. */
void DropScreenRenderer();
/** Makes lineRenderer at the start of the program. Always true. */
bool MakeLineRenderer();
/** Frees lineRenderer at the end of the program. Always true. */
bool DropLineRenderer();
/** Makes ringRenderer at the start of the program. Always true. */
bool MakeRingRenderer();
/** Frees ringRenderer at the end of the program. Always true. */
bool DropRingRenderer();
/** Makes waveRenderer at the start of the program, unless it exists. */
void MakeWaveRenderer();
/** Frees waveRenderer at the end of the program. */
void DropWaveRenderer();
/** Makes gaugeRenderer. Called by SignSet::Load() for each song. Always true. */
bool MakeGaugeRenderer();
/** Frees gaugeRenderer. Called by SignSet::Free() after each song. Always true. */
bool DropGaugeRenderer();
/** Makes numberRenderer at the start of the program. Always true. */
bool MakeNumberRenderer();
/** Frees numberRenderer at the end of the program. Always true. */
bool DropNumberRenderer();

/** Bits for the look of a number, see DrawNumber(). */
enum {
    kNumberLarge = 1,              ///< Digits of 30 x 32 pixels, otherwise 14 x 16.
    kNumberZeros = 2,              ///< Fills up with zeros in front.
    kNumberCommas = 4,             ///< A comma after every three digits, counted from the right.
    kNumberCentered = 8            ///< Grows and shrinks around the middle of the number.
};
/**
 * Draws a number with the digits of the panel's texture, which the caller must have bound.
 * @param value   The number, not negative.
 * @param digits  Number of digits. More are cut off on the left. Digits and commas together fill at most 10 places.
 * @param x       Left edge of a field for `digits` characters, in pixels. The number stands at its right end, with
 *                #kNumberZeros at its left end.
 * @param y       Top edge, in pixels.
 * @param color   Red, green, blue and alpha, 0 to 1. Multiplies the digits.
 * @param flags   Bits #kNumberLarge to #kNumberCentered.
 * @param scaleX  Size in x, 1 is normal. Other sizes keep their place only with #kNumberCentered.
 * @param scaleY  Size in y.
 * @callers SignSet::DrawPanel()
 */
void DrawNumber(int value, int digits, float x, float y, const D3DXVECTOR4* color, int flags, float scaleX, float scaleY);
/**
 * Draws the gauge with the panel's texture, which the caller must have bound.
 *
 * The place on the screen is fixed. The clear line is part of the picture at 70 percent.
 * @param part      How full it is, 0 to 1.
 * @param beatRest  Brightness of the glow around the frame, 0 to 1. 0 below 70 percent, from there on it pulses with
 *                  the beat.
 * @param glow      How much the bright bar covers the normal one. 0 below 70 percent, then 1, and at 100 percent it
 *                  pulses with the beat.
 * @callers SignSet::DrawPanel()
 */
void DrawGauge(float part, float beatRest, float glow);
/**
 * Draws separate straight lines, one pixel wide. The frames that fly out at every hundred of the chain.
 * @param device  The device to draw with, GetDevice().
 * @param count   Number of lines.
 * @param from    Beginning of each line.
 * @param to      End of each line.
 * @param first   Color at all beginnings, ARGB.
 * @param second  Color at all ends, ARGB.
 * @callers SignSet::DrawPanel()
 */
void DrawLineList(IDirect3DDevice9* device, int count, const D3DXVECTOR3* from, const D3DXVECTOR3* to, D3DCOLOR first, D3DCOLOR second);

/**
 * Draws a part of a ring.
 * @param device  The device to draw with, GetDevice().
 * @param place   Center.
 * @param radius  Radius to the middle of the line.
 * @param start   Angle where it begins, in radians from the x axis toward the y axis.
 * @param sweep   Angle where it **ends**, not how far it goes. The same as long as `start` is 0, as in all calls.
 * @param color   ARGB.
 * @param sides   Number of straight pieces, at most 255. More would overrun the memory for the corners.
 * @param width   Width of the line.
 * @param fade    True lets it begin almost clear and reach the full alpha at its end.
 * @callers DrawPattern7()
 */
void DrawArc(IDirect3DDevice9* device, D3DXVECTOR3 place, float radius, float start, float sweep, D3DCOLOR color, int sides, float width, bool fade);
/**
 * Draws a whole ring.
 * @param device  The device to draw with, GetDevice().
 * @param place   Center.
 * @param radius  Radius to the middle of the line.
 * @param color   ARGB.
 * @param sides   Number of sides, at most 255 as in DrawArc().
 * @param width   Width of the line.
 * @callers DrawPattern7()
 */
void DrawCircle(IDirect3DDevice9* device, D3DXVECTOR3 place, float radius, D3DCOLOR color, int sides, float width);

/**
 * Draws a filled rectangle with a color in each corner.
 * @param device  The device to draw with, GetDevice().
 * @param place   Upper left corner, if y points down.
 * @param width   Width.
 * @param height  Height.
 * @param first   Color of the upper left corner, ARGB.
 * @param second  Upper right corner.
 * @param third   Lower left corner.
 * @param fourth  Lower right corner.
 * @callers CTuneGameManager::DrawBackground(), CTuneGameManager::DrawHud(), CTuneGameManager::DrawWarmUp()
 */
void DrawRect(IDirect3DDevice9* device, D3DXVECTOR3 place, float width, float height, D3DCOLOR first, D3DCOLOR second, D3DCOLOR third, D3DCOLOR fourth);

/**
 * Measures how long a part of the program takes, from its creation to its end.
 *
 * The same object as CMwProfile in `shell.cpp`, the developers' stopwatch. In our program it does nothing
 * (`port/flow/developer.cpp`).
 */
class DrawMarker {
public:
    /**
     * Starts the time under a name.
     * @param name  Name of the entry, at most 31 characters. The game uses `tune_run` and `tune_render`.
     * @param r     Red of the entry's color, 0 to 255.
     * @param g     Green.
     * @param b     Blue.
     * @param a     Alpha.
     * @callers CTuneGameManager::Run(), CTuneGameManager::Draw()
     */
    // EXTERN: GC471 0x0057a780
    DrawMarker(const char* name, int r, int g, int b, int a);
    /** Stops the time and adds it to the entry. */
    // EXTERN: GC471 0x0057a750
    virtual ~DrawMarker();

    char name[0x20];               ///< Name of the entry.
};

/**
 * The log of a play. The name is wrong, this has nothing to do with a window.
 *
 * The same object as TuneLog in `tune.h`, seen from the drawing code.
 */
struct MainWindow {
    char unknown00[0x1C];          ///< The log's own data.
    bool ready;                    ///< +1C TuneLog::running. CTuneGameManager::Draw() sets it when plays are recorded.
};
/** The log of a play, the same object as Logger(). Used by CTuneGameManager::Draw(). */
// EXTERN: GC471 0x0063bb30
MainWindow* Window();
