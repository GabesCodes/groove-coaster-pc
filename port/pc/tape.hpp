/**
 * @file
 * Records what the game draws in a frame, and draws it again: larger, or a part of a frame later.
 *
 * The game draws its 60 pictures a second as always, on the device that it gets from recordOn(). That device passes
 * everything on and notes each draw call with all that it depends on. play() repeats the notes on another target.
 *
 * For a moment between two frames, play() moves the scene of a song on. Camera and player are where the song itself puts
 * them at that time, because both only depend on it. Everything else keeps its place in the world, unless it was found in
 * the frame before without a doubt and moves steadily. What is flat never moves on: menus, texts, and the song's display.
 * The game takes no part in that and knows nothing of it: not its clock, its judge, or its random numbers.
 */
#pragma once
#include "../flow/flow.hpp"
#include <functional>
#include <utility>
#include <vector>
#include <wrl/client.h>
namespace pc {
/** Draws triangles in another way, see quietDevice(): the device, its first picture, the triangles and the bytes of a corner. */
using DrawInstead=bool(*)(IDirect3DDevice9* real,IDirect3DBaseTexture9* picture,D3DPRIMITIVETYPE type,UINT shapes,const void* data,UINT stride);
/**
 * Puts the recorder in front of a device.
 * @param real  The device. The recorder takes over its reference.
 * @return The recorder, for everybody who draws.
 */
IDirect3DDevice9* recordOn(IDirect3DDevice9* real);
/** The device behind the recorder. NULL without one. */
IDirect3DDevice9* realDevice();
/**
 * Makes a device for code of the game that draws a second time. It notes nothing, but as in the recorder managed memory
 * becomes another kind where Direct3D has none, see flipMemory(). NULL without a recorder.
 * @param instead  Is asked at each DrawPrimitiveUP(), when there is one, and returns whether it has drawn that itself.
 */
Microsoft::WRL::ComPtr<IDirect3DDevice9> quietDevice(DrawInstead instead=nullptr);
/** Notes the draw calls from now on, or not. Switching it off forgets the notes. */
void record(bool on);
/** The frame is complete: its notes can be played, and the next one begins. */
void endTape();
/**
 * Forgets the frame that is being drawn, because it will not be shown. Without this or endTape() the notes of all frames
 * would pile up until the memory is full.
 */
void forgetTape();
/** Forgets everything that belongs to the device, before it is reset or freed. */
void dropTape();
/** Whether there is a frame to play. */
bool hasTape();
/**
 * Draws the last frame again. Between `BeginScene()` and `EndScene()` of the real device, whose state it leaves changed.
 * @param to     Target, in the place of the screen. At least `scale` times as large, plus `scale` pixels on each side.
 * @param depth  Its depth buffer, with a stencil.
 * @param scale  Pixels for each pixel of the game, in both directions.
 * @param part   How far to go on from this frame to the next, 0 not at all to 1.
 * @return False when a call has failed.
 */
bool play(IDirect3DSurface9* to,IDirect3DSurface9* depth,int scale,float part);
/** What the last endTape() found, for tests. */
struct TapeReport {
    int calls,                     ///< Draw calls.
        things,                    ///< Things in their scenes.
        moving;                    ///< Those of them that go on moving in play().
    double usual,                  ///< Milliseconds that it takes to find them, on average.
        longest;                   ///< The longest time.
};
/** The report of the last frame. */
TapeReport tapeReport();

// ---- for a wider picture, see wide.hpp
/** What a draw call belongs to in a song. */
enum TapePart {
    PART_OTHER,                    ///< Outside of a song: menus, loading.
    PART_BACK,                     ///< The colors of the background.
    PART_PATTERN,                  ///< The moving pattern on them.
    PART_SCENERY,                  ///< The models.
    PART_SPARK,                    ///< The chart's sparks, which drift through the scene.
    PART_FRONT                     ///< Everything that belongs to playing: track, notes, avatar, hits, display. And what comes after it.
};
/** From the game's screen to a wider one: both go from -1 to 1, y upwards. */
struct Lens {
    double scaleX,                 ///< Factor for x.
        moveX,                     ///< Added after that.
        scaleY,                    ///< Factor for y.
        moveY;                     ///< Added after that.
};
/** A plain rectangle over the whole screen, or a part of a song's background. */
struct Cover {
    TapePart part=PART_OTHER;      ///< What it belongs to.
    float left=-1,                 ///< Its edges on the game's screen, -1 to 1.
        right=1,                   ///< See #left.
        top=1,                     ///< The upper one.
        bottom=-1;                 ///< The lower one.
    D3DCOLOR colors[4]{};          ///< Colors of the corners: left and right above, left and right below.
    bool blend=true;               ///< It is mixed with what is there.
    DWORD source=D3DBLEND_SRCALPHA, ///< Factor for it.
        destination=D3DBLEND_INVSRCALPHA; ///< Factor for what is there.
};
/** Whether there is a frame of a song that can be drawn wider. Also while the song is held in a menu. */
bool hasScene();
/** Whether that song is held in a menu. */
bool sceneHeld();
/**
 * The camera of that frame.
 * @param part             How far to go on to the next frame, see play().
 * @param[out] view        From the world to the camera.
 * @param[out] projection  From there to the game's screen.
 * @param[out] time        Time in the song in ms.
 * @return False without such a frame.
 */
bool sceneCamera(float part,D3DMATRIX& view,D3DMATRIX& projection,float& time);
/** The song's fog: color, density and kind, as render states. False when unknown. */
bool sceneFog(DWORD (&fog)[4]);
/** Number of the pattern in the background, 1 to 7, or 0. */
int scenePattern();
/** What covers the whole screen in that frame, in order. It can go on beyond the edges without telling anything about the song. */
std::vector<Cover> sceneCovers();
/**
 * Draws parts of the frame of hasScene() on a wider screen. Target, viewport and depth buffer are those that are set.
 * @param parts   A bit for each #TapePart.
 * @param to      Where the game's screen is on the wider one.
 * @param part    How far to go on to the next frame, see play().
 * @param shiftX  Moves everything to the right, in widths of the game's screen.
 * @param shiftY  Moves everything down, in its heights.
 * @param change  Called for each draw call with its corners, the bytes of one, and its place on the game's screen from 0 to
 *                1. May change the corners. When it returns false, nothing is drawn. May be empty.
 * @return False when a call has failed.
 */
bool playWide(unsigned parts,const Lens& to,float part,double shiftX=0,double shiftY=0,
              const std::function<bool(std::vector<char>&,UINT,const float*)>& change={});

// ---- for menus in another arrangement, see menus.hpp
/** Where a part of the game's screen goes in the window: `x' = x * scaleX + x`, in pixels, and the same downwards. */
struct Placement {
    float scaleX=1,                ///< Width of one of the game's pixels.
        scaleY=1,                  ///< Its height.
        x=0,                       ///< Where the game's left edge would be.
        y=0,                       ///< Where its upper edge would be.
        alpha=1;                   ///< Factor for the alpha.
    bool hidden=false,             ///< It is not drawn at all.
        cut=false;                 ///< What was beyond the edges of the game's screen stays invisible. Only for movies.
    unsigned paint=0;              ///< ARGB color in the place of its own one, of which only the alpha counts. 0 for none.
                                   ///< Only for the movies' texts.
};
/** A rectangle in a draw call: two triangles. */
struct Quad {
    float left=1e9f,               ///< Left edge on the game's screen, in its pixels.
        top=1e9f,                  ///< Upper edge.
        right=-1e9f,               ///< Right edge.
        bottom=-1e9f,              ///< Lower edge.
        u=1e9f,                    ///< Its left edge in the picture, 0 to 1.
        v=1e9f;                    ///< Its upper edge in the picture.
    float alpha=0;                 ///< The largest alpha of its corners, 0 to 1.
};
/** A draw call of the last frame, as far as one has to know it to arrange it. */
struct FlatCall {
    bool clears=false,             ///< It empties the screen, with #color.
        flat=false;                ///< Its corners are pixels of the screen.
    D3DCOLOR color=0;              ///< See #clears.
    float left=0,                  ///< What it covers on the game's screen, in its pixels. For meshes with a shader all four
                                   ///< are the place of its middle.
        top=0,                     ///< See #left.
        right=0,                   ///< See #left.
        bottom=0,                  ///< See #left.
        u=0,                       ///< Smallest place in the picture, 0 to 1.
        v=0;                       ///< See #u.
    IDirect3DBaseTexture9* picture=nullptr; ///< The picture, or NULL. Not owned.
    UINT width=0,                  ///< Its size.
        height=0;                  ///< See #width.
    int shapes=0;                  ///< Lines or triangles.
    std::vector<Quad> quads;       ///< Its rectangles, when it is #flat and made of triangles.
};
/** How many calls were noted in the frame that is being drawn. */
int tapeLength();
/** How many calls the last complete frame has. */
int tapeCalls();
/** Tells about one of these. */
FlatCall tapeCall(int index);
/**
 * Draws one of them again at another place, on the target that is set. With the better pictures of `hd.hpp`, if there are any.
 * @param index   Its number.
 * @param to      Where.
 * @param window  Size of the target.
 * @param only    For calls with several pictures: the first and the last triangle that are drawn. All when empty.
 */
void playAt(int index,const Placement& to,SIZE window,std::pair<int,int> only={});
/**
 * Draws what a picture over the whole screen has at its left and right edge once more, from there to the edges of the
 * window.
 * @param index   Number of the call. It has to be #FlatCall::flat with one rectangle.
 * @param to      Where the picture is.
 * @param window  Size of the target.
 */
void playEdges(int index,const Placement& to,SIZE window);
}
