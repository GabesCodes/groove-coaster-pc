/**
 * @file
 * Draws what the screens have put into the draw list.
 *
 * While the tasks draw, they only add commands to a DrawList, each with a depth. At the end of the frame
 * CLoopLastTask::Draw() has the engine sort them and calls DrawFrame(). A command is a number for its kind and a
 * structure:
 *
 * | Kind | Structure | Added by |
 * |---|---|---|
 * | 0 | QuadCall | AddQuad(): pictures that CNewsTask, CSelectGameTask and CGameOverTask fade in |
 * | 1 | SpriteCall | Nobody |
 * | 2 | TextCall | CTextGW::Print(), for notices of the system |
 * | 3 | StatesCall | CLoopLastTask::Draw() |
 * | 4 | MovieDraw | CMovieManager::Draw() |
 * | 5 | DrawCall | AddDrawCall(): the song and everything else |
 *
 * Every kind has three functions: Make... at the start of the program, Draw... for each command and Drop... at the end.
 *
 * Our program does not use this file. The draw list of `port/flow/engine.cpp` replaces the engine's.
 */
#include <windows.h>
#include "common2d.h"
#include "common3d.h"
#include "text.h"

/** A rectangle, in pixels or as a part of a texture. */
struct FloatRect {
    float left;                    ///< Left edge.
    float top;                     ///< Upper edge.
    float right;                   ///< Right edge.
    float bottom;                  ///< Lower edge.
};
/** A color that is not set by itself. */
struct QuadColor {
    /** Leaves the color unset. */
    // EXTERN: GC471 0x0040b800
    QuadColor() {}
    D3DCOLOR value;                ///< ARGB.
};
/** A matrix at an address that can be divided by 16. */
struct __declspec(align(16)) D3DXMATRIXA16 : D3DXMATRIX {
    /** Leaves the numbers unset. */
    // EXTERN: GC471 0x00406ec0
    D3DXMATRIXA16() {}
};
/** A picture on the screen, command 0. The same as QuadCall in `flow.h`. 128 bytes. */
struct __declspec(align(16)) QuadCall {
    /** Sets #add and #clamp to 0 and leaves the rest unset. */
    QuadCall();
    /** Does nothing. The texture is not owned. */
    ~QuadCall();

    int kind;                      ///< Second number for GWQuad::SetRect(). Always 0, for pixels of the screen.
    FloatRect place;               ///< +04 Where on the screen.
    FloatRect part;                ///< +14 Which part of the texture, 0 to 1.
    QuadColor color;               ///< +24 Multiplies the picture, ARGB.
    IDirect3DTexture9* texture;    ///< +28 The picture. It must stay until the frame is drawn.
    int unknown2C;                 ///< Unknown. Nothing in the decompiled source uses it.
    D3DXMATRIXA16 matrix;          ///< +30 Moves the picture. The unit matrix in the game.
    int add;                       ///< +70 1 adds the picture to what is behind, without looking at its alpha.
    int clamp;                     ///< +74 1 scales with linear filtering, otherwise the nearest pixel. The name is
                                   ///< wrong. Always 0.
};

// Shapes of the engine.
/** A rectangle of the engine, `GWQuad`. Only the functions with a name are used here. */
class GWQuad {
public:
    /** Not used here. */
    virtual void Unknown00();
    /**
     * Sets the place. +04
     * @param rect     Left, upper, right and lower edge.
     * @param unknown  QuadCall::kind, 0 for pixels of the screen.
     */
    virtual void SetRect(const FloatRect& rect, int unknown);
    /** Not used here. */
    virtual void Unknown08();
    /**
     * Sets which part of the texture is shown. +0C
     * @param part  Edges, 0 to 1.
     */
    virtual void SetPart(const FloatRect& part);
    /** Not used here. */
    virtual void Unknown10();
    /** Not used here. */
    virtual void Unknown14();
    /**
     * Sets the color of all corners. +18
     * @param color  ARGB.
     */
    virtual void SetColor(D3DCOLOR color);
    /** Not used here. */
    virtual void Unknown1C();
    /** Not used here. */
    virtual void Unknown20();
    /**
     * Sets the matrix. +24
     * @param matrix   Moves the rectangle.
     * @param unknown  Always 1.
     */
    virtual void SetMatrix(const D3DXMATRIX& matrix, int unknown);
    /** Not used here. */
    virtual void Unknown28();
    /** Not used here. */
    virtual void Unknown2C();
    /** Not used here. */
    virtual void Unknown30();
    /** Not used here. */
    virtual void Unknown34();
    /** Not used here. */
    virtual void Unknown38();
    /**
     * Draws the rectangle. +3C
     * @param unknown  Always 0.
     */
    virtual void Draw(int unknown);
    /** Frees the rectangle. +40 */
    virtual void Delete();
};
/**
 * Makes a rectangle. From the engine.
 * @param kind     4 in the game. The engine makes a larger object from 8 on.
 * @param unknown  Always 0.
 * @return The rectangle. GWQuad::Delete() frees it.
 * @callers MakeQuad()
 */
// EXTERN: GC471 0x004b8050
GWQuad* CreateQuad(int kind, int unknown);
/** More of the engine's GWText in `text.h`: the functions behind those. */
class DrawnText : public GWText {
public:
    /** Not used here. */
    virtual void Unknown5C() = 0;
    /** Not used here. */
    virtual void Unknown60() = 0;
    /** Draws the text. +64 */
    virtual void Draw() = 0;
};
/** A text of the system, command 2. The same as TextCall in `text.cpp`. 8 bytes. */
struct TextCall {
    /** Sets nothing. */
    TextCall();
    /** Does nothing. The text is not owned. */
    ~TextCall();

    DrawnText* text;               ///< One of CTextGW::texts.
    int unknown04;                 ///< Unknown. Nothing in the decompiled source uses it.
};
/** A shape of the engine with its picture, command 1. 16 bytes. The game itself adds none. */
struct SpriteCall {
    GWQuad* shape;                 ///< The shape, with its place already set.
    IDirect3DTexture9* texture;    ///< The picture.
    int add;                       ///< +08 1 adds the picture to what is behind, as QuadCall::add.
    int clamp;                     ///< +0C 1 scales with linear filtering, as QuadCall::clamp.
};
/** Sets render states for all commands with a larger depth, command 3. The same as StatesCall in `demoloop.cpp`. */
struct StatesCall {
    gw::IGWRenderStateSet* states; ///< The states. Not owned.
    bool apply;                    ///< +04 True sets them, false puts back what was there before.
    int unknown08;                 ///< Unknown. Nothing in the decompiled source uses it.
};
/** The movie player of the engine, MoviePlayerFull in `common2d.h`, with its function for drawing. */
class MovieCanvas {
public:
    /**
     * Moves a movie on by one frame and draws it. From the engine.
     * @param movie  The movie. The type is only a stand-in for its real class.
     * @callers DrawMovie()
     */
    // EXTERN: GC471 0x004d06b0
    void Draw(MovieCache* movie);
};
/** A Texture that can be drawn into. The same as TargetTexture in `common3d.cpp`. */
struct TargetTexture : Texture {
    /**
     * Goes back to the picture and depth buffer in Texture::unknown10 and Texture::unknown18.
     * @param device  The device to draw with, GetDevice().
     * @callers DrawMovie()
     */
    void RestoreTarget(IDirect3DDevice9* device);
    /**
     * Lets all drawing go into this texture, with Texture::unknown0C and Texture::unknown14.
     * @param device  The device to draw with, GetDevice().
     * @callers DrawMovie()
     */
    void UseTarget(IDirect3DDevice9* device);
};
/** A movie, command 4. The same as MovieDraw in `common2d.cpp`, which has the destructor. 20 bytes. */
struct MovieDraw {
    /** Makes empty references. */
    MovieDraw();

    MoviePlayerPtr player;         ///< Draws the movie.
    MovieRendererPtr renderer;     ///< The renderer that the player uses. Not used here.
    MoviePtr movie;                ///< The movie. This one does not keep it alive, see DrawMovie().
    TargetTexture* target;         ///< Texture to draw into. NULL for the screen, as in the whole game.
    int unknown10;                 ///< Unknown. Nothing in the decompiled source uses it.
};
/**
 * Sets a sampler state of the device through the engine's cache.
 * @param stage   Texture stage. 0 in the game.
 * @param state   Number of the engine, #GWSS_ADDRESS or #GWSS_FILTER.
 * @param first   First value. For the filter when a picture gets smaller: 1 nearest pixel, 2 linear.
 * @param second  Second value, for larger pictures.
 * @param third   Third value, between the sizes of a texture.
 * @return 0 for an unknown stage or state. Nobody asks.
 * @callers DrawQuad(), DrawSprite()
 */
// EXTERN: GC471 0x00455430
int SetSampler(int stage, int state, int first, int second, int third);
/**
 * Makes the engine's draw lists. The engine also starts two threads of its own for them.
 * @param count  Number of lists. 8 in the game.
 * @param size   Bytes per list on average, 10000. A command takes 12 bytes more than its structure. The first list gets
 *               `count` times this, the later ones less.
 * @return The lists. DrawLists::Release() frees them.
 * @callers MakeDrawLists()
 */
// EXTERN: GC471 0x004b71a0
DrawLists* CreateDrawLists(int count, int size);
/** A sorted DrawList, for reading. */
class DrawListReader {
public:
    /**
     * Gets a command.
     * @param index         Its number, 0 for the smallest depth.
     * @param[out] kind     Its kind, 0 to 5.
     * @param[out] command  Its structure, which stays in the list.
     * @return 0 behind the last command, otherwise 1.
     * @callers DrawFrame()
     */
    // EXTERN: GC471 0x00406db0
    int Get(int index, unsigned* kind, const void** command);
};

/** The engine's draw lists. NULL before MakeDrawLists(). */
// GLOBAL: GC471 0x007f2418
static DrawLists* drawLists;
/** The rectangle that draws every QuadCall. */
// GLOBAL: GC471 0x007f241c
static GWQuad* quadShape;
/** Render states for QuadCall: no depth, covers by its alpha. */
// GLOBAL: GC471 0x007f2420
static gw::IGWRenderStateSet* quadStates;
/** Texture states for QuadCall: nearest pixel, no repeating. */
// GLOBAL: GC471 0x007f2424
static gw::IGWSamplerStateSet* quadSampler;
/** Render states for SpriteCall, the same as #quadStates. */
// GLOBAL: GC471 0x007f2428
static gw::IGWRenderStateSet* spriteStates;
/** Texture states for SpriteCall, the same as #quadSampler. */
// GLOBAL: GC471 0x007f242c
static gw::IGWSamplerStateSet* spriteSampler;
/** Render states for TextCall, the same as #quadStates. */
// GLOBAL: GC471 0x007f2430
static gw::IGWRenderStateSet* textStates;
/** Texture states for TextCall: linear filtering, no repeating. */
// GLOBAL: GC471 0x007f2434
static gw::IGWSamplerStateSet* textSampler;

/** Releases a state set or the lists and forgets the pointer. NULL does nothing. */
#define RELEASE(p) if (p) { (p)->Release(); (p) = NULL; }

// ---- Text

/** Frees the states for texts. */
// FUNCTION: GC471 0x0063aff0
static void DropText()
{
    RELEASE(textStates);
    RELEASE(textSampler);
}

/**
 * Draws a text of the system.
 * @param data  A TextCall.
 */
// FUNCTION: GC471 0x0063b040
static void DrawTextCall(const void* data)
{
    const TextCall* call = (const TextCall*)data;
    textStates->Apply();
    textSampler->Apply();
    call->text->Draw();
    textStates->Restore();
    textSampler->Restore();
}

/** Makes the states for texts. */
// FUNCTION: GC471 0x0063b0b0
static void MakeText()
{
    textStates = CreateRenderStateSet(8);
    textStates->Add1(GWRS_ZENABLE, 0);
    textStates->Add1(GWRS_ZWRITE, 0);
    textStates->Add1(GWRS_CULL, 0);
    textStates->Add1(GWRS_ALPHATEST, 1);
    textStates->Add2(GWRS_ALPHAFUNC, 4, 0);
    textStates->Add1(GWRS_BLENDENABLE, 1);
    textStates->Add1(GWRS_BLENDOP, 0);
    textStates->Add2(GWRS_BLEND, 4, 5);
    textSampler = CreateSamplerStateSet(2);
    textSampler->Add(0, GWSS_FILTER, 2, 2, 2);
    textSampler->Add(0, GWSS_ADDRESS, 2, 2, 2);
}

// FUNCTION: GC471 0x0063b1d0
TextCall::~TextCall()
{
}

// FUNCTION: GC471 0x0063b1e0
TextCall::TextCall()
{
}

// ---- Shapes made by somebody else

/** Frees the states for shapes. */
// FUNCTION: GC471 0x0063b1f0
static void DropSprite()
{
    RELEASE(spriteStates);
    RELEASE(spriteSampler);
}

/**
 * Draws a shape that somebody else has made.
 * @param data  A SpriteCall.
 */
// FUNCTION: GC471 0x0063b240
static void DrawSprite(const void* data)
{
    const SpriteCall* call = (const SpriteCall*)data;
    GetDevice()->SetTexture(0, call->texture);
    spriteStates->Apply();
    spriteSampler->Apply();
    if (call->add == 1) {
        SetStates(GWRS_BLEND, 1, 1);
    }
    if (call->clamp == 1) {
        SetSampler(0, GWSS_FILTER, 2, 2, 2);
    }
    call->shape->Draw(0);
    spriteStates->Restore();
    spriteSampler->Restore();
}

/** Makes the states for shapes. */
// FUNCTION: GC471 0x0063b310
static void MakeSprite()
{
    spriteStates = CreateRenderStateSet(8);
    spriteStates->Add1(GWRS_ZENABLE, 0);
    spriteStates->Add1(GWRS_ZWRITE, 0);
    spriteStates->Add1(GWRS_CULL, 0);
    spriteStates->Add1(GWRS_ALPHATEST, 1);
    spriteStates->Add2(GWRS_ALPHAFUNC, 4, 0);
    spriteStates->Add1(GWRS_BLENDENABLE, 1);
    spriteStates->Add1(GWRS_BLENDOP, 0);
    spriteStates->Add2(GWRS_BLEND, 4, 5);
    spriteSampler = CreateSamplerStateSet(2);
    spriteSampler->Add(0, GWSS_FILTER, 1, 1, 1);
    spriteSampler->Add(0, GWSS_ADDRESS, 2, 2, 2);
}

// ---- Rectangles

/** Frees the rectangle and its states. */
// FUNCTION: GC471 0x0063b430
static void DropQuad()
{
    if (quadShape) {
        quadShape->Delete();
        quadShape = NULL;
    }
    RELEASE(quadStates);
    RELEASE(quadSampler);
}

/**
 * Draws a picture with the one rectangle in #quadShape.
 * @param data  A QuadCall.
 */
// FUNCTION: GC471 0x0063b4b0
static void DrawQuad(const void* data)
{
    const QuadCall* call = (const QuadCall*)data;
    GetDevice()->SetTexture(0, call->texture);
    quadStates->Apply();
    quadSampler->Apply();
    if (call->add == 1) {
        SetStates(GWRS_BLEND, 1, 1);
    }
    if (call->clamp == 1) {
        SetSampler(0, GWSS_FILTER, 2, 2, 2);
    }
    quadShape->SetRect(call->place, call->kind);
    quadShape->SetPart(call->part);
    quadShape->SetMatrix(call->matrix, 1);
    quadShape->SetColor(call->color.value);
    quadShape->Draw(0);
    quadStates->Restore();
    quadSampler->Restore();
}

/** Makes the rectangle and its states. */
// FUNCTION: GC471 0x0063b5f0
static void MakeQuad()
{
    quadShape = CreateQuad(4, 0);
    quadStates = CreateRenderStateSet(8);
    quadStates->Add1(GWRS_ZENABLE, 0);
    quadStates->Add1(GWRS_ZWRITE, 0);
    quadStates->Add1(GWRS_CULL, 0);
    quadStates->Add1(GWRS_ALPHATEST, 1);
    quadStates->Add2(GWRS_ALPHAFUNC, 4, 0);
    quadStates->Add1(GWRS_BLENDENABLE, 1);
    quadStates->Add1(GWRS_BLENDOP, 0);
    quadStates->Add2(GWRS_BLEND, 4, 5);
    quadSampler = CreateSamplerStateSet(2);
    quadSampler->Add(0, GWSS_FILTER, 1, 1, 1);
    quadSampler->Add(0, GWSS_ADDRESS, 2, 2, 2);
}

// FUNCTION: GC471 0x0063b720
QuadCall::~QuadCall()
{
}

// FUNCTION: GC471 0x0063b730
QuadCall::QuadCall() : add(0), clamp(0)
{
}

// ---- Render states for what follows

/** Nothing to free for render states. */
// FUNCTION: GC471 0x0063b770
static void DropStates()
{
}

/**
 * Sets render states or puts the old ones back.
 * @param data  A StatesCall.
 */
// FUNCTION: GC471 0x0063b780
static void DrawStates(const void* data)
{
    const StatesCall* call = (const StatesCall*)data;
    if (call->apply) {
        call->states->Apply();
    } else {
        call->states->Restore();
    }
}

/** Nothing to make for render states. */
// FUNCTION: GC471 0x0063b7c0
static void MakeStates()
{
}

// ---- Movies

/** Nothing to free for movies. */
// FUNCTION: GC471 0x0063b7f0
static void DropMovie()
{
}

/**
 * Draws a movie, on the screen or into a texture. Leaves the device without shaders.
 * @param data  A MovieDraw.
 * @quirk The command does not keep the movie alive. DrawList::Add() copies the bytes, and CMovieManager::Draw() then
 *        gives up its own references. A movie that is freed later in the same frame would be drawn from freed memory.
 *        Our program keeps it alive until then (`keepMovie` in `port/flow/movies.cpp`).
 */
// FUNCTION: GC471 0x0063b800
static void DrawMovie(void* data)
{
    MovieDraw* call = (MovieDraw*)data;
    if (call->target) {
        call->target->UseTarget(GetDevice());
    }
    ((MovieCanvas*)((MovieCachePtr*)&call->player)->Get())->Draw(((MovieCachePtr*)&call->movie)->Get());
    if (call->target) {
        call->target->RestoreTarget(GetDevice());
    }
    GetDevice()->SetVertexShader(NULL);
    GetDevice()->SetPixelShader(NULL);
}

/** Nothing to make for movies. */
// FUNCTION: GC471 0x0063b8a0
static void MakeMovie()
{
}

// FUNCTION: GC471 0x0063b920
MovieDraw::MovieDraw()
{
}

// ---- Functions

/** Nothing to free for functions. */
// FUNCTION: GC471 0x0063b950
static void DropCall()
{
}

/**
 * Calls the function of a command.
 * @param data  A DrawCall.
 */
// FUNCTION: GC471 0x0063b960
static void DrawFunction(const void* data)
{
    const DrawCall* call = (const DrawCall*)data;
    call->draw();
}

/** Nothing to make for functions. */
// FUNCTION: GC471 0x0063b980
static void MakeCall()
{
}

// ---- The list

/** The three functions of a kind of command. */
struct DrawKind {
    void (*make)();                ///< Prepares it at the start of the program.
    void (*draw)(const void* command);                        ///< Draws one command.
    void (*drop)();                ///< Frees what `make` has made.
};
/** The six kinds of commands by their number, see the top of this file. */
// GLOBAL: GC471 0x007834b0
static DrawKind drawKinds[] = {
    { MakeQuad, DrawQuad, DropQuad },
    { MakeSprite, DrawSprite, DropSprite },
    { MakeText, DrawTextCall, DropText },
    { MakeStates, DrawStates, DropStates },
    { MakeMovie, (void (*)(const void*))DrawMovie, DropMovie },
    { MakeCall, DrawFunction, DropCall },
};

// FUNCTION: GC471 0x0063b9b0
DrawLists* Lists()
{
    return drawLists;
}

/** Frees what all kinds have made. Called by DropDrawLists(). */
// FUNCTION: GC471 0x0063b9c0
static void DropKinds()
{
    for (unsigned i = 0; i < 6; i++) {
        drawKinds[i].drop();
    }
}

/**
 * Draws all commands of a frame, one after the other.
 * @param list  The sorted DrawList, from FrameLists::Finished().
 * @callers CLoopLastTask::Draw()
 */
// FUNCTION: GC471 0x0063b9f0
void DrawFrame(void* list)
{
    unsigned kind;
    const void* command;
    for (int i = 0;; i++) {
        if (!((DrawListReader*)list)->Get(i, &kind, &command)) {
            break;
        }
        drawKinds[kind].draw(command);
    }
}

/** Prepares all kinds. Called by MakeDrawLists(). */
// FUNCTION: GC471 0x0063ba40
static void MakeKinds()
{
    for (unsigned i = 0; i < 6; i++) {
        drawKinds[i].make();
    }
}

/** Frees the draw lists and everything for drawing them, at the end of the program. */
// FUNCTION: GC471 0x0063ba70
void DropDrawLists()
{
    if (drawLists) {
        DropKinds();
        RELEASE(drawLists);
    }
}

/** Makes the draw lists at the start of the program, unless they exist. */
// FUNCTION: GC471 0x0063bab0
void MakeDrawLists()
{
    if (!drawLists) {
        drawLists = CreateDrawLists(8, 10000);
        MakeKinds();
    }
}
