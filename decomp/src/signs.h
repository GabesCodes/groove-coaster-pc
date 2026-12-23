/**
 * @file
 * The display around the course: score panel, song title, help page, signs of a linked game, and the staff roll.
 *
 * SignSet (`tunehud.cpp`, `panel.cpp`, `signs.cpp`) has everything but the staff roll, which is SubtitleSet
 * (`staffroll.cpp`, `panel.cpp`). The screen is 720 x 1280 pixels. A linked game is one of several cabinets.
 */
#pragma once
#include "sprite.h"
#include "stage.h"
#include "common2d.h"
#include "text.h"
#include "resource.h"

/** A corner of a picture in space, for DrawShape() with #kSignFormat. */
struct SignVertex {
    float x,                       ///< Place in space, or in pixels.
          y,                       ///< The same upward, or downward in pixels.
          z;                       ///< The same in depth.
    int color;                     ///< ARGB color, multiplied with the picture. -1 leaves the picture as it is.
    float u,                       ///< Place in the picture from the left, 0 to 1.
          v;                       ///< Place in the picture from the top, 0 to 1.
};
/** What a SignVertex holds, for Direct3D. */
const DWORD kSignFormat = D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1;

/**
 * Draws points, lines or triangles from memory.
 * @param device    The Direct3D device.
 * @param stride    Bytes from one vertex to the next.
 * @param format    What a vertex holds, such as #kSignFormat.
 * @param kind      How the vertices are joined.
 * @param count     Number of vertices, not of shapes.
 * @param vertices  The vertices.
 * @param texture   The picture, or NULL for none.
 * @callers The signs of SignSet, the background patterns, CTuneGameManager::DrawBurst() and some menus
 */
void DrawShape(IDirect3DDevice9* device, int stride, DWORD format, D3DPRIMITIVETYPE kind, int count, const void* vertices, Texture* texture);

/** A part of a texture at a fixed place on the screen. 44 bytes, `CTuneSprite` in the original. Lengths in pixels. */
struct Picture {
    /** Makes a hidden picture. Set() must follow. */
    Picture();
    /** Does nothing. */
    virtual ~Picture();
    /**
     * Sets everything.
     * @param newTexture     The texture. Kept, not owned.
     * @param newX           Place from the left.
     * @param newY           Place from the top.
     * @param newWidth       Width on the screen.
     * @param newHeight      Height on the screen.
     * @param newFromX       Where the part begins in the texture, from the left.
     * @param newFromY       The same from the top.
     * @param newFromWidth   Width of the part. Below 0 mirrors it.
     * @param newFromHeight  Height of the part.
     * @param newShown       False hides it.
     * @callers The other Set(), SignSet::DrawHelpBack()
     */
    void Set(Texture* newTexture, float newX, float newY, float newWidth, float newHeight,
             float newFromX, float newFromY, float newFromWidth, float newFromHeight, bool newShown);
    /**
     * Sets everything, for a picture that is drawn at its own size.
     * @param newTexture  The texture. Kept, not owned.
     * @param newX        Place from the left.
     * @param newY        Place from the top.
     * @param newWidth    Width, on the screen and in the texture.
     * @param newHeight   Height, on the screen and in the texture.
     * @param newFromX    Where the part begins in the texture, from the left.
     * @param newFromY    The same from the top.
     * @param newShown    False hides it.
     * @callers SignSet::Load(), SignSet::DrawHelp()
     */
    void Set(Texture* newTexture, float newX, float newY, float newWidth, float newHeight, float newFromX, float newFromY, bool newShown);
    /**
     * Draws it, if it is not hidden. The texture must be bound already.
     * @param device  The Direct3D device.
     * @param color   ARGB color, multiplied with the picture. -1 leaves it as it is.
     * @callers SignSet::DrawPanel(), SignSet::DrawHelp(), SignSet::DrawHelpBack()
     */
    void Draw(IDirect3DDevice9* device, int color);

    bool shown;                    ///< +04 False hides it.
    Texture* texture;              ///< The texture. Not owned.
    float x,                       ///< Place from the left.
          y,                       ///< Place from the top.
          width,                   ///< Width on the screen.
          height;                  ///< +0C Height on the screen. The offset is that of #x, the first of the four.
    float fromX,                   ///< Where the part begins in the texture, from the left.
          fromY,                   ///< The same from the top.
          fromWidth,               ///< Width of the part in the texture.
          fromHeight;              ///< Height of the part in the texture.
};

/** One number of the chain display, made by CTuneGameManager::DrawHud() for SignSet::DrawPanel(). */
struct ChainSign {
    int count;                     ///< The chain. Below 2 nothing is shown.
    float size;                    ///< 0 to 1 in the 150 ms after a change. The number shrinks from 1.4 times its size
                                   ///< to its own meanwhile.
};

/** What the panel showed last for a chain. */
struct ChainMemory {
    unsigned flash;                ///< Frames left of the flash for a new hundred, 30 to 0.
    int count;                     ///< The chain in the last frame.
};

/**
 * Pictures and drawing of the display. 1684 bytes, `CTuneHudManager` in the original. There is one, see Signs().
 */
class SignSet {
public:
    /** Makes the object without setting its fields. Zero() must follow. */
    SignSet();
    /** Does nothing of its own. Free() has already freed the song's pictures. */
    virtual ~SignSet();
    /**
     * Draws the panel: song title, number of the song, difficulty, gauge, score, chain, item and place.
     *
     * The gauge pulses from 70 percent on, where the song counts as cleared. From chains of 100, 500 and 1000 on the
     * number glows more and more. Each new hundred gives a flash of 30 frames over the whole screen.
     *
     * The tutorial leaves out number and difficulty. The demo shows only the title and the song's picture.
     * @param beatRest  1 on the beat, falling to 0 before the next.
     * @param gauges    Gauge of each player in percent. Only that of the player of this machine is read.
     * @param scores    Score of each player, in the same way.
     * @param chains    One to three chains: right controller, left controller, both. With one controller only the
     *                  first.
     * @param shields   Shields left, shown with SAFE and SUPER SAFE.
     * @param breaks    MISSes left, shown with BREAK.
     * @effects Counts #chainMemory. So the flash depends on the frame being drawn once.
     * @callers CTuneGameManager::DrawHud()
     */
    void DrawPanel(float beatRest, const float* gauges, const int* scores, const std::vector<ChainSign>& chains, int shields, int breaks);
    /**
     * Draws the player's name and title at the top. Not in the tutorial or the demo.
     * @param frame  Not used.
     * @callers CTuneGameManager::DrawHud()
     */
    void DrawPlayer(int frame);
    /**
     * Draws the picture with the song's title over the course, in the frames 30 to 240.
     * @param frame  Frame of the song.
     * @callers CTuneGameManager::DrawHud()
     */
    void DrawTitle(int frame);
    /**
     * Draws the list of players over the course, with name, title and item, up to frame 270. The heading comes at frame
     * 60, the players at 120. Not in the tutorial or the demo.
     * @param frame  Frame of the song.
     * @callers CTuneGameManager::DrawHud()
     */
    void DrawNames(int frame);
    /**
     * Linked game: draws the player's place, 1st to 4th, at the avatar.
     * @param device  The Direct3D device.
     * @param place   Where the avatar is.
     * @param x       How far to the right of it, in the unit of space.
     * @param y       How far above it.
     * @param rank    0 for the first to 3. Others show another picture.
     * @param size    1 is 0.48 wide and 0.24 high.
     * @callers CTuneGameManager::DrawStage()
     */
    void DrawPlace(IDirect3DDevice9* device, D3DXVECTOR3 place, float x, float y, int rank, float size);
    /**
     * Linked game: draws the name of another player at that player's avatar.
     * @param device  The Direct3D device.
     * @param place   Where the avatar is.
     * @param x       How far to the right of it, in the unit of space.
     * @param y       How far above it.
     * @param player  Player number.
     * @param size    Not used. `BattleNameScale` of `score.cfg` decides.
     * @callers CTuneGameManager::DrawStage()
     */
    void DrawName(IDirect3DDevice9* device, D3DXVECTOR3 place, float x, float y, int player, float size);
    /**
     * Linked game: draws the sign for having passed others at the avatar. It has three parts that come one after
     * another.
     * @param device  The Direct3D device.
     * @param place   Where the avatar is.
     * @param x       How far to the right of it, in the unit of space.
     * @param y       How far above it.
     * @param frame   Frames since it happened. Only 0 to 49 draw anything.
     * @param size    Not used. `BattleUpDownScale` of `score.cfg` decides.
     * @callers CTuneGameManager::DrawStage()
     */
    void DrawPassed(IDirect3DDevice9* device, D3DXVECTOR3 place, float x, float y, int frame, float size);
    /**
     * Linked game: draws the sign for having been overtaken, in two parts.
     * @param device  The Direct3D device.
     * @param place   Where the avatar is.
     * @param x       How far to the right of it, in the unit of space.
     * @param y       How far above it.
     * @param frame   Frames since it happened. Only 0 to 49 draw anything.
     * @param size    Not used. `BattleUpDownScale` of `score.cfg` decides.
     * @callers CTuneGameManager::DrawStage()
     */
    void DrawOvertaken(IDirect3DDevice9* device, D3DXVECTOR3 place, float x, float y, int frame, float size);

    /**
     * Forgets all files and chains, without freeing anything. Called by the constructor of CTuneGameManager and Free().
     */
    void Zero();
    /**
     * Loads the pictures of a song and lays out the panel. Call every frame.
     *
     * Outside Japan it takes the English files in `data/stage/2d/eng` where they exist.
     * @param name        Start of the picture's file name, SongData::art.
     * @param difficulty  0 to 3, for the sign of the difficulty.
     * @return True when all is ready.
     * @effects Asks for the item and title pictures of the players, see ItemTexture().
     * @callers CTuneGameManager::Run()
     */
    bool Load(const char* name, int difficulty);
    /** Draws every picture once, small and nearly invisible. Called by CTuneGameManager::DrawWarmUp(). */
    void DrawOnce();
    /**
     * Draws the stripes at both edges of the help page. They have another color for a song from level 15 on.
     * @callers CTuneGameManager::DrawLoading()
     */
    void DrawHelpBack();
    /**
     * Draws the help page: a picture for each kind of note in the song, a heading and one of five tips.
     *
     * A spin shares the picture of the tap. The tip changes after every song.
     * @param kinds  The kinds, from Judge::KindsUsed().
     * @param pairs  True adds the picture for two slides at a time.
     * @callers CTuneGameManager::DrawLoading()
     */
    void DrawHelp(std::vector<MarkKind>& kinds, bool& pairs);
    /** Frees the picture of the help page. Called by CTuneGameManager::Run() when the introduction is over. */
    void DropHelp();
    /** Frees all pictures, and chooses the next tip for DrawHelp(). Called by CTuneGameManager::Free(). */
    void Free();

    float unknown04;               ///< Set to 328. Nothing in the decompiled source reads it.
    int loading;                   ///< +08 Step of Load(): 0 asks for the files, 1 waits for them, 2 lays out, 3 done.
    gw::GWResource* files[4];      ///< +0C The files of #sheets while they are loaded, else NULL.
    Texture sheets[4];             ///< +01C 0 `game.dds` for the panel and the signs, 1 the song's title for
                                   ///< DrawTitle(), 2 the song's title and picture for the panel, 3 the help page.
    Picture parts[20];             ///< +0AC The panel: 0 number of the song, 1 difficulty, 2 score, 3 to 5 chain, 6
                                   ///< never drawn, 7 song title, 8 song picture and 9 a line for the demo, 10 place,
                                   ///< 11 to 14 number of players, 15 to 18 the place itself, 19 the sign at the
                                   ///< shields.
    CFontTexture readyText;           ///< +41C The word "Player", drawn with a font.
    Texture ready;                 ///< +438 The same as a picture, the heading of DrawNames(). The name misleads.
    CFontTexture nameTexts[4];        ///< +45C The players' names, drawn with a font.
    Texture names[4];              ///< +4CC The same as pictures.
    Texture ranks[4];              ///< +55C Pictures of the players' titles. They have nothing to do with ranks.
    Texture marks[4];              ///< +5EC Pictures of the players' items. Empty without an item.
    std::vector<ChainMemory> chainMemory;  ///< +67C What DrawPanel() showed last, for each of three chains.
};
/** The display, the only object of its kind. */
// EXTERN: GC471 0x00438150
SignSet* Signs();

/**
 * A group of lines in the staff roll, which open together, stay and shrink away. `CStaffRollGroup` in the original.
 *
 * It stands for a table `group0`, `group1` and so on in one of the `staffroll` files.
 */
class Subtitle {
public:
    /**
     * Makes the pictures of the lines. The line "YOU" becomes the name of the player, if there is a card.
     * @param kind    #kind.
     * @param start   When the first line opens, in ms of song time.
     * @param end     When all lines begin to close, in ms.
     * @param x       Middle of the lines, in pixels from the left.
     * @param y       Middle of the group, in pixels from the top.
     * @param height  Height of the font, in pixels.
     * @param red     0 to 255.
     * @param green   0 to 255.
     * @param blue    0 to 255.
     * @param texts   The lines. Empty ones are left out.
     * @param count   Number of lines.
     * @param gap     Pixels between two lines.
     * @callers SubtitleSet::Loaded()
     * @quirk The original allows 512 characters for a line but has room for 256. Our program allows 256.
     */
    Subtitle(int kind, int start, int end, int x, int y, int height, int red, int green, int blue,
             const char** texts, int count, int gap);
    /** Frees the lines. */
    virtual ~Subtitle();
    /**
     * Draws the group. Every #kind goes to DrawLines().
     * @param time  Song time in ms.
     * @param gap   Pixels between two lines.
     * @callers SubtitleSet::Draw()
     */
    void Draw(int time, int gap);
    /**
     * Draws the lines. Each opens within 250 ms and 100 ms after the one above it. All close together within 100 ms.
     * @param time  Song time in ms.
     * @param gap   Pixels between two lines.
     * @callers Draw()
     */
    void DrawLines(int time, int gap);
    /**
     * Draws a part of a texture.
     * @param x           Place from the left, in pixels.
     * @param y           Place from the top.
     * @param width       Width on the screen.
     * @param height      Height on the screen.
     * @param fromX       Where the part begins in the texture from the left, 0 to 1.
     * @param fromY       The same from the top.
     * @param fromWidth   Width of the part, 0 to 1.
     * @param fromHeight  Height of the part, 0 to 1.
     * @param color       ARGB color, multiplied with the texture.
     * @param texture     The texture.
     * @param linear      True smooths it when its size is changed. The only caller passes false.
     * @callers DrawLines()
     */
    void DrawQuad(float x, float y, float width, float height, float fromX, float fromY, float fromWidth, float fromHeight,
                  D3DCOLOR color, IDirect3DTexture9* texture, bool linear);

    int kind;                      ///< +04 `type` in the file. All are drawn the same way.
    int start;                     ///< +08 When the first line opens, in ms of song time.
    int end;                       ///< When all lines begin to close, in ms.
    int x,                         ///< Middle of the lines, in pixels from the left.
        y;                         ///< +10 Middle of the group, in pixels from the top. The offset is that of #x.
    std::vector<CFontTexture*> lines;  ///< +18 The lines as pictures. Owned.
    int baseX,                     ///< Half the width of the longest line.
        baseY;                     ///< +30 Half the height of the group. The offset is that of #baseX.
};

/** The staff roll of a song. 40 bytes, `CStaffRollManager` in the original. There is one, see Subtitles(). */
class SubtitleSet {
public:
    /** Makes the object without setting its fields. Zero() must follow. */
    SubtitleSet();
    /** Does nothing of its own. Free() has already freed the groups. */
    virtual ~SubtitleSet();
    /**
     * Draws the groups that are to be seen.
     * @param time  Song time in ms.
     * @callers CTuneGameManager::DrawHud()
     */
    void Draw(int time);
    /** Marks the song as one without a staff roll. Called by the constructor of CTuneGameManager and Free(). */
    void Zero();
    /** Frees the groups. Called by CTuneGameManager::Free(). */
    void Free();
    /**
     * Opens a staff roll file. Loaded() then makes the groups.
     * @param number  1 to 5, for `staffroll.cfg`, `staffroll2.cfg` and so on. This is not SongData::kind: the caller
     *                passes 1 for the kind 2, 2 for 4, 3 for 8, 4 for 9 and 5 for 10. Other versions than the Japanese
     *                have some files of their own.
     * @callers CTuneGameManager::Run()
     */
    void Start(int number);
    /**
     * Makes one group of lines. Call every frame.
     * @return True when all are made, and when the file switches the staff roll off.
     * @callers CTuneGameManager::Run()
     */
    bool Loaded();

    CVarContainer* file;              ///< +04 The open file. Not owned.
    int shown;                     ///< +08 `enable` in the file. 0 for no staff roll.
    int gap;                       ///< `line_space` in the file: pixels between two lines.
    std::vector<Subtitle*> list;   ///< +10 The groups. Owned.
};
/** The staff roll, the only object of its kind. */
// EXTERN: GC471 0x004381d0
SubtitleSet* Subtitles();
