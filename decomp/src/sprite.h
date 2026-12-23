/**
 * @file
 * Animated sprites: textures, animation data and the lists drawn each frame.
 *
 * Everything that flies, blinks or pops up during a song is a Sprite: note symbols, hit marks, results, hints. The
 * menus do not use them, they play movies.
 *
 * How the parts work together:
 * 1. The files are loaded: textures, pages (SpritePage, which part of a texture is which picture) and animations.
 * 2. SpriteManager gets them as **banks**. Bank 0 is `data/effect/game/efcdata.dat` with the results and texts,
 *    bank 1 is `data/effect/game/effect.dat` with the notes and hits, drawn with the pictures of the skin.
 * 3. SpriteManager::Make() makes the sprites of a song before it starts. CTuneGameManager::MakeSprites() does most
 *    of that.
 * 4. In each frame the drawing code picks a sprite, sets its frame, place, size and color, and calls
 *    SpriteManager::Add(). SpriteManager::DrawList() then draws a whole list.
 *
 * ## Files
 * All numbers are big-endian. A frame is 1/60 second.
 *
 * | Animation file | Bytes | Content |
 * |---|---|---|
 * | Start | 4 | Not read |
 * | Count | 2 | Number of animations |
 * | Offsets | 4 each | Where each animation begins |
 *
 * The file of an avatar holds a single animation without this head.
 *
 * | Animation | Bytes | Content |
 * |---|---|---|
 * | Length | 2 | Frames |
 * | Layers | 1 | Number of layers. They are drawn in this order |
 * | Offsets | 2 each | Where each layer begins, from the start of the animation |
 *
 * | Layer | Bytes | Content |
 * |---|---|---|
 * | +00 | 1 | Kind, see below |
 * | +01 | 2 | Kind 2: number of the page, -1 for none. Kind 5: number of the other animation |
 * | +03 | 1 | Blend: 1 adds light, others cover what is behind |
 * | +04 | 1 | 0: stands alone. Others: moves with the last layer before it that has a 0 here |
 * | +05 | 2 each | Offsets of the five channels, from the start of the layer |
 *
 * | Channel | Values |
 * |---|---|
 * | 0 | Depends on the kind of layer |
 * | 1 | Position x y z. z is not used |
 * | 2 | Color as alpha, red, green, blue, 0 to 1 |
 * | 3 | Size x y, 1 is normal |
 * | 4 | Angle in degrees |
 *
 * | Kind | What it draws | Values of channel 0 |
 * |---|---|---|
 * | 0 | Nothing. Carries the layers that follow it | How far Sprite::shift moves them, 0 to 1 |
 * | 1 | Nothing | None |
 * | 2 | A picture of a page | Number, width, height (negative: its own size), cut and center in x, the same in y |
 * | 3 | Nothing | Four, of which the second and third are a size |
 * | 4 | Nothing | 13, not known |
 * | 5 | Another animation, a child | 0 while it is visible, its first frame, the frame of this animation at which it began |
 * | 6 | Nothing | Two, the second is a whole number |
 *
 * A channel begins with its number of keys, loop start and loop end (2 bytes each). Then come the keys: frame (2),
 * blend (1: 0 holds the values, 1 slides evenly to the next key), then the values as floats (4 each). A layer is
 * visible from the first key of its channel 0 on, and also if that channel has no keys.
 */
#pragma once
#include <vector>
#include "vector.h"
#include "draw.h"

/**
 * A picture on the graphics card. 36 bytes.
 *
 * LoadedTexture in `loaders.h` is the same object with the functions that fill it.
 */
class Texture {
public:
    /** Makes an empty texture with linear #filter. */
    Texture();
    /** Calls Release(). */
    virtual ~Texture();
    /** Frees the picture, unless it is #shared, and sets everything back as in a new texture. */
    void Release();
    /** Width in pixels, half of the stored one with #half. 0 without a picture. */
    int Width();
    /** Height in pixels, half of the stored one with #half. 0 without a picture. */
    int Height();
    /**
     * Makes this the texture of the following drawing and sets the filter for smaller and larger.
     * @param device  The device to draw with, GetDevice().
     */
    void Bind(IDirect3DDevice9* device);
    /**
     * Takes the texture away from the device again. The filter stays.
     * @param device  The device to draw with, GetDevice().
     */
    void Unbind(IDirect3DDevice9* device);
    /** The Direct3D texture, NULL when nothing is loaded. The caller does not own it. */
    // EXTERN: GC471 0x004367f0
    IDirect3DTexture9* Data();

    bool shared;                   ///< +04 #texture belongs to somebody else and is not freed.
    IDirect3DTexture9* texture;    ///< +08 The picture, NULL for none.
    IUnknown* unknown0C;           ///< Surface that TargetTexture::UseTarget() draws into. Nothing in the
                                   ///< decompiled source fills this and the next three.
    IUnknown* unknown10;           ///< Surface that TargetTexture::RestoreTarget() goes back to.
    IUnknown* unknown14;           ///< Depth buffer that belongs to #unknown0C.
    IUnknown* unknown18;           ///< Depth buffer that belongs to #unknown10.
    int filter;                    ///< +1C How it is made smaller or larger: 0 point, 1 linear. Bind() leaves the
                                   ///< device alone for other numbers.
    bool half;                     ///< +20 Draw at half the stored size: the file has twice the resolution.
};
/**
 * Draws a part of a texture as an upright rectangle, in the current world matrix.
 * @param device      The device to draw with, GetDevice().
 * @param texture     The texture. It must be loaded, because its size is needed.
 * @param x           Left edge.
 * @param y           Top edge, if y points down.
 * @param width       Width of the rectangle.
 * @param height      Height of the rectangle.
 * @param fromX       Left edge of the part, in pixels as Texture::Width() counts them.
 * @param fromY       Top edge of the part, in pixels.
 * @param fromWidth   Width of the part, in pixels.
 * @param fromHeight  Height of the part, in pixels.
 * @param color       Multiplies the picture, as a Direct3D color (ARGB).
 * @param bound       True when the caller has already bound the texture. False binds it only for this rectangle.
 * @callers SignSet::DrawOnce(), Picture::Draw(), SignSet::DrawPlayer(), SpriteDraw::Draw(), Sprite::Draw(),
 *          CTuneGameManager::DrawWarmUp()
 */
void DrawImage(IDirect3DDevice9* device, Texture* texture, float x, float y, float width, float height,
               float fromX, float fromY, float fromWidth, float fromHeight, int color, bool bound);
/**
 * Draws a straight line, one pixel wide. The stems between notes and their targets.
 * @param device  The device to draw with, GetDevice().
 * @param from    Where it begins.
 * @param to      Where it ends.
 * @param color1  Color at the beginning, as a Direct3D color (ARGB).
 * @param color2  Color at the end.
 * @callers CTuneGameManager::DrawNotes()
 */
void DrawSegment(IDirect3DDevice9* device, D3DXVECTOR3 from, D3DXVECTOR3 to, int color1, int color2);

/** One picture's place in a texture, in pixels. */
struct SpriteRect {
    int x,                         ///< Left edge.
        y,                         ///< Top edge.
        width,                     ///< Width.
        height;                    ///< Height.
};

/**
 * The pictures of one texture. 16 bytes.
 *
 * CTuneGameManager::pages has 128 of them. The effects fill 0 to 15, then the skin those from 15 on, so its first page
 * replaces the last one of the effects. An avatar has a page of its own.
 */
struct SpritePage {
    /**
     * A picture's place in the texture.
     * @param index  Number of the picture. Not checked against #count.
     * @return The entry of #rects.
     * @callers Sprite::Draw()
     */
    // EXTERN: GC471 0x00436030
    SpriteRect* Rect(int index);
    /** Makes the page empty without freeing anything. For new memory. */
    void Init();
    /** Frees #rects and makes the page empty. The texture belongs to somebody else. */
    void Release();
    /**
     * Reads the pictures from a file in memory.
     *
     * The entry has the number of the image, the number of pictures, then x, y, width and height of each. All of them
     * have two bytes.
     * @param data  The file.
     * @param at    Where the page begins, in bytes.
     * @return Always true.
     * @callers ResourceBoostModelUVList::Loaded(), LoadPages()
     */
    bool Load(const char* data, int at);

    int count;                     ///< +00 Number of pictures.
    int image;                     ///< +04 Number of the texture in its file. -1 for none.
    SpriteRect* rects;             ///< The pictures. Owned.
    Texture* texture;              ///< The texture they are in. Not owned, NULL for none.
};

/**
 * Reads all pages of a `uvdata.dat` or `uv.dat`.
 *
 * The file has 4 bytes that are not read, the number of pages (2) and their offsets (4 each).
 * @param pages         Where the pages go. There must be enough of them.
 * @param first         Number of the first page to fill.
 * @param data          The file.
 * @param textures      The textures of the file.
 * @param firstTexture  Added to SpritePage::image to find a page's texture.
 * @return Number of pages read.
 * @callers ResourceBoostUVDat::Loaded(), with 0 for both numbers
 */
int LoadPages(SpritePage* pages, int first, const char* data, Texture* textures, int firstTexture);

/**
 * Bits of Sprite::flags.
 *
 * The game makes its sprites with #kSpriteOnce or without any flag. It never sets the other three that a caller could.
 */
enum {
    kSpriteDone = 0x1,             ///< The animation is over. Set by Sprite::Advance().
    kSpriteLoops = 0x2,            ///< Starts over at the end and never leaves the list.
    kSpriteStays = 0x1000,         ///< Stays in the list after the end.
    kSpriteHidden = 0x2000,        ///< Stands still and is not drawn, but stays in the list.
    kSpriteOnce = 0x4000           ///< Leaves the list after one drawing. The caller adds it again in each frame and
                                   ///< sets Sprite::frame itself.
};

class SpriteManager;

/**
 * One animated picture. 220 bytes.
 *
 * SpriteManager owns 6,000 of them and hands them out for a song. Avatar has one more without a manager. That one
 * draws itself at once and cannot have children.
 */
class Sprite {
public:
    /** Sets nothing but the empty list of #children. Clear() must follow. */
    // EXTERN: GC471 0x00436170
    Sprite();
    /** Frees the memory of #children, not the children. */
    // EXTERN: GC471 0x00436150
    ~Sprite();
    /**
     * Sets everything back: no animation, no flags, size 1, white, speed 1. Gives up the children.
     * @callers Reset(), Avatar::Avatar(), SpriteManager::Setup(), SpriteManager::Destroy(), SpriteManager::Restart()
     * @quirk DropChildren() comes after #manager is set to NULL. So the children are forgotten and never go back to
     *        the manager's store. No harm is done, because all sprites are thrown away after a song.
     */
    void Clear();
    /** Same as Clear(). Called by Avatar::Free(). */
    void Reset();
    /** Gives the children back to #manager and empties #children. Without a manager they are only forgotten. */
    void DropChildren();
    /**
     * Makes a child for each layer of kind 5, with this sprite's flags, pages and color.
     *
     * Children have no children of their own and are in no list. Draw() sets their frame and draws them. Without a
     * manager no child is made.
     * @callers SpriteManager::Setup()
     * @quirk The child gets #color as it is now, which is white: the callers set a color only after
     *        SpriteManager::Make(). So a sprite's color and transparency never reach its children.
     */
    void MakeChildren();
    /**
     * Moves the animation on by one frame. Sets #kSpriteDone when the frame shown so far was past the end.
     * @callers SpriteManager::Advance()
     */
    void Advance();
    /**
     * Draws all visible layers, or queues them with SpriteManager::Queue() if there is a #manager.
     *
     * From outside to inside: #position (with #shift), `facing`, spritesMirrored, #angle, #scale, then the group
     * layer and the layer itself. #offset is added to the position of the outer one of these two, #turn to the angle of
     * the layer.
     * @param facing  Turns the sprite toward the camera. NULL for none, as on the flat screen.
     * @effects Without a manager it changes the world matrix and the blending of the device.
     * @callers SpriteManager::DrawList(), Avatar::Draw()
     * @quirk A picture that is partly cut off (values 3 and 5 of kind 2) is not drawn at all. The code works out two
     *        rectangles for it and then does nothing with them.
     * @quirk The layers of kinds 3, 4 and 6 are read, but never drawn.
     */
    void Draw(const Matrix* facing);
    /** Length of the animation in frames, at speed 1. */
    int FrameCount();
    /**
     * Sets #position.
     * @param x  In the scene, or pixels from the left on the flat screen.
     * @param y  The same for y.
     * @param z  The same for z, 0 on the flat screen.
     * @callers The drawing functions of CTuneGameManager, in many places
     */
    // EXTERN: GC471 0x0043b7d0
    void MoveTo(float x, float y, float z);

private:
    /**
     * How a layer mixes with what is behind it.
     * @param layer  Number of the layer.
     * @return 1 to add light. Others cover, by the picture's transparency.
     */
    int LayerBlend(int layer);
    /**
     * Applies the loop of a channel to a frame number.
     * @param layer    Number of the layer.
     * @param channel  Number of the channel, 0 to 4.
     * @param frame    Frame of the animation.
     * @return The same frame, or one between loop start and loop end if there is a loop and it has begun.
     * @callers Evaluate(), Draw()
     */
    int ChannelFrame(int layer, int channel, int frame);
    /**
     * Size of one key.
     * @param layer    Number of the layer. Its kind matters only for channel 0.
     * @param channel  Number of the channel, 0 to 4.
     * @return Bytes.
     * @callers FindKey(), Evaluate()
     */
    int KeySize(int layer, int channel);
    /**
     * How many values a key has.
     * @param layer    Number of the layer. Its kind matters only for channel 0.
     * @param channel  Number of the channel, 0 to 4.
     * @return Number of floats.
     * @callers Draw()
     */
    int ValueCount(int layer, int channel);
    /**
     * Finds the key that is in force at a frame.
     * @param layer    Number of the layer.
     * @param channel  Number of the channel, 0 to 4.
     * @param frame    Frame after ChannelFrame().
     * @return Index of the last key at or before the frame. -1 before the first key.
     * @callers Evaluate()
     */
    int FindKey(int layer, int channel, int frame);
    /**
     * Works out the values of a channel at a frame.
     *
     * Before the first key these are the values of the first one, after the last key those of the last one. A key
     * with a blend other than 0 and 1 leaves `values` alone.
     * @param layer        Number of the layer.
     * @param channel      Number of the channel, 0 to 4. It must have at least one key.
     * @param frame        Frame of the animation, without the channel's loop.
     * @param[out] values  The values.
     * @param count        How many, from ValueCount().
     * @return False before the first key. For channel 0 this hides the layer.
     * @callers Draw()
     */
    bool Evaluate(int layer, int channel, int frame, float* values, int count);

public:
    bool listed;                   ///< +00 It is in one of the manager's lists.
    int order;                     ///< +04 Which list, 0 to 6. See SpriteManager::DrawList().
    int frame;                     ///< +08 Frames since the start, before #speed. Drawing code sets it directly.
    int flags;                     ///< +0C Bits #kSpriteDone to #kSpriteOnce.
    float speed;                   ///< +10 Frames of the animation per frame, 1 is normal. Trails and sparks from hits
                                   ///< use 0.5 to 1.48.
    const char* data;              ///< +14 The animation, see the top of this file. Belongs to the manager's bank, or
                                   ///< to the Avatar.
    Vec3 position;                 ///< +18 Place in the scene, or pixels on the flat screen.
    Vec3 scale;                    ///< +24 Size of one picture pixel in the units of #position. Notes use 0.025.
    float angle;                   ///< +30 Rotation around the line of sight, in degrees.
    Vec3 shift;                    ///< +34 Way that the animation goes, in the units of #position and not turned with
                                   ///< the sprite. Layers of kind 0 say how much of it, 0 to 1.
    Color color;                   ///< +40 Multiplies the color of all layers.
    Vec3 offset;                   ///< +50 Moves the pictures inside the sprite, in picture pixels.
    float turn;                    ///< +5C Added to every layer's own angle, in degrees. Always 0, nothing sets it.
    bool isChild;                  ///< +60 Drawn by a layer of another sprite, inside #parent.
    int unknown64;                 ///< Set to 0. Nothing in the decompiled source reads it.
    bool unknown68;                ///< Set to false. Nothing in the decompiled source reads it.
    char* models;                  ///< +6C First texture of the bank, 36 bytes each. The name is wrong: every caller
                                   ///< passes Texture objects. Nothing reads it, #pages lead to their textures.
    SpritePage* pages;             ///< +70 First page. The layers' page numbers count from here. NULL for none.
    SpriteManager* manager;        ///< +74 Whose sprite this is, NULL for an avatar's.
    int bank;                      ///< +78 Bank of #data. Clear() leaves it alone.
    Sprite* before;                ///< +7C Previous one in the list, NULL for the first.
    Sprite* after;                 ///< +80 Next one in the list. In the store of unused sprites the next of those.
    std::vector<Sprite*> children; ///< +84 One entry per layer, NULL for layers that have no child.
    Matrix parent;                 ///< +9C For a child: the matrix of the layer that draws it.
};

/** One picture that waits to be drawn. 120 bytes. There are 512, see spriteDraws. */
struct SpriteDraw {
    /** Draws the picture with DrawImage(). Changes the device's world matrix. Called by SpriteManager::Flush(). */
    void Draw();

    Texture* texture;              ///< Its texture. Nothing is drawn without one.
    float x,                       ///< Left edge, in the units of #world.
        y,                         ///< Top edge.
        width,                     ///< Width.
        height;                    ///< Height.
    float fromX,                   ///< Left edge of the picture in the texture, in pixels.
        fromY,                     ///< Top edge in the texture.
        fromWidth,                 ///< Width in the texture.
        fromHeight;                ///< Height in the texture.
    int color;                     ///< +24 Multiplies the picture, as a Direct3D color (ARGB).
    bool bound;                    ///< +28 The texture is already bound. Always true, SpriteManager::Flush() does it.
    Matrix world;                  ///< +2C Its place in the scene.
    int blend;                     ///< +6C 1 adds light, others cover.
    SpriteDraw* before;            ///< Previous one with the same texture.
    SpriteDraw* after;             ///< Next one with the same texture.
};

/** A texture whose pictures are drawn together. */
struct SpriteBatch {
    bool used;                     ///< The slot has a texture. Stays so until SpriteManager::Restart().
    IDirect3DTexture9* texture;    ///< The texture, for comparing and binding only.
};

/**
 * Owns the sprites of a song, their lists and their animation data.
 *
 * There is one, Sprites(). CTuneGameManager::LoadBoost() creates it for each song and CTuneGameManager::Free() empties
 * it.
 *
 * | List | Content | Camera |
 * |---|---|---|
 * | 0 | Symbols, rings and tails of the notes. The only one with a depth test | Scene |
 * | 1 | Texts at the notes: chain, saved, MISS, AD-LIB, early or late | Scene |
 * | 2 | Hits, trails, bursts and sparks | Scene |
 * | 3 | Target and feedback around the avatars | Scene |
 * | 4 | Hits of the linked players | Scene |
 * | 5 | The picture that celebrates a chain of 10 or 100 | Screen |
 * | 6 | Results, hints and the end of the song. Over the panel | Screen |
 *
 * They are drawn in the order 2, 0, 1, 3, 4, 5, 6.
 */
class SpriteManager {
public:
    /** Makes empty lists only. Zero() must follow. */
    // EXTERN: GC471 0x00436840
    SpriteManager();
    /** Does nothing beyond the lists' memory. Free() must have been called before. */
    virtual ~SpriteManager() {}
    /** Forgets everything without freeing it. Called by Free() and by CTuneGameManager::CTuneGameManager(). */
    void Zero();
    /** Frees the sprites and the tables. The animations, pages and textures belong to CTuneGameManager. */
    void Free();
    /**
     * Makes 6,000 sprites and empty banks.
     * @param bankCount  Number of banks. Always 2.
     * @param unused     Not used. The caller passes 256.
     * @callers CTuneGameManager::LoadBoost()
     * @quirk Does not free what was there, so Free() must come first.
     */
    void Create(int bankCount, int unused);
    /** Takes all sprites back and empties all lists and batches. Keeps the banks. Called by Create(). */
    void Restart();
    /**
     * Finds an animation in its file.
     * @param bank   Number of the bank.
     * @param index  Number of the animation.
     * @return Offset in the file, in bytes. -1 without such a bank or animation.
     * @callers FrameCount(), Make()
     */
    int DataOffset(int bank, int index);
    /**
     * Length of an animation.
     * @param bank   Number of the bank. It must exist, although the answer looks as if it could be missing.
     * @param index  Number of the animation.
     * @return Frames, or -1 without such an animation.
     * @callers CTuneGameManager::DrawFeedback(), CTuneGameManager::DrawHud(), CTuneGameManager::DrawNotes()
     */
    int FrameCount(int bank, int index);
    /**
     * Puts a sprite back among the unused ones.
     * @param sprite  The sprite. It must be out of its list already.
     * @callers Destroy(), Restart()
     */
    void Recycle(Sprite* sprite);
    /**
     * Takes an unused sprite.
     * @return The sprite, still with its old content. NULL when all are taken, which missingSprites counts.
     * @callers Make()
     */
    Sprite* Take();
    /**
     * Sets the pictures of a bank. Ignored without such a bank.
     * @param bank   Number of the bank.
     * @param pages  All pages of the song. Not owned.
     * @param first  Number of the bank's first page: 0 for bank 0, 15 for the skin.
     * @callers CTuneGameManager::LoadBoost(), CTuneGameManager::LoadSkin()
     */
    void SetPages(int bank, SpritePage* pages, int first);
    /**
     * Sets the textures of a bank. Ignored without such a bank.
     *
     * Has no effect on the picture, see Sprite::models.
     * @param bank    Number of the bank.
     * @param models  All textures of the song, as bytes. Not owned.
     * @param first   Number of the bank's first texture, as in SetPages().
     * @callers CTuneGameManager::LoadBoost(), CTuneGameManager::LoadSkin()
     */
    void SetModels(int bank, char* models, int first);
    /**
     * Sets the animations of a bank. Ignored without such a bank.
     * @param bank  Number of the bank.
     * @param data  The file. Not owned, and it must stay in memory.
     * @callers CTuneGameManager::LoadBoost()
     */
    void SetData(int bank, const char* data);
    /**
     * Takes a sprite out of its list. It can be added again later.
     * @param sprite  The sprite. NULL does nothing.
     * @callers Add(), Advance(), DrawList()
     */
    void Remove(Sprite* sprite);
    /**
     * Puts a sprite at the end of its list, Sprite::order, and clears #kSpriteDone.
     *
     * One that is listed already moves to the end.
     * @param sprite  The sprite. NULL does nothing.
     * @callers All code that shows a sprite, in many places
     */
    void Add(Sprite* sprite);
    /**
     * Moves the listed sprites on by one frame and removes those that are over.
     *
     * Leaves sprites with #kSpriteHidden or #kSpriteOnce alone. A sprite is still drawn in the frame in which it gets
     * #kSpriteDone, and leaves with the next call.
     * @callers CTuneGameManager::Run()
     */
    void Advance();
    /**
     * Takes a sprite out of its list for good and puts it back among the unused ones.
     * @param sprite  The sprite.
     * @callers Sprite::DropChildren()
     */
    void Destroy(Sprite* sprite);
    /**
     * Takes a free SpriteDraw.
     * @return The object, or NULL when all 512 wait to be drawn.
     * @callers Queue()
     */
    SpriteDraw* TakeDraw();
    /**
     * Notes a picture for the next Flush().
     * @param texture     The texture.
     * @param world       Its place in the scene. Copied.
     * @param blend       1 adds light, others cover.
     * @param x           Left edge, in the units of `world`.
     * @param y           Top edge.
     * @param width       Width.
     * @param height      Height.
     * @param fromX       Left edge in the texture, in pixels.
     * @param fromY       Top edge in the texture.
     * @param fromWidth   Width in the texture.
     * @param fromHeight  Height in the texture.
     * @param color       Multiplies the picture, as a Direct3D color (ARGB).
     * @param unused      Not used.
     * @callers Sprite::Draw()
     * @quirk The picture is lost without a word after 512 pictures in one list, or after 128 different textures in one
     *        song.
     */
    void Queue(Texture* texture, const Matrix& world, int blend, float x, float y, float width, float height,
               float fromX, float fromY, float fromWidth, float fromHeight, int color, bool unused);
    /**
     * Gives a SpriteDraw back.
     * @param draw  The object. NULL does nothing.
     * @callers Flush()
     */
    void ReturnDraw(SpriteDraw* draw);
    /**
     * Draws everything that Queue() has noted, texture by texture, with linear filtering.
     *
     * Afterwards no texture is bound and the blending is the normal one.
     * @callers DrawList()
     * @quirk The textures come in the order in which the song first used them, whatever their lists or the order of
     *        the sprites. So a later sprite of a list covers an earlier one only if both have the same texture.
     * @quirk Puts the world matrix back with GetWorld() and SetWorld(), which applies the matrix of PushWorld() twice.
     *        It does not matter, because no caller is between PushWorld() and PopWorld().
     */
    void Flush();
    /**
     * Draws the sprites of a list. Those with #kSpriteOnce leave it.
     * @param order   Number of the list, 0 to 6. Larger numbers do nothing.
     * @param facing  Turns the sprites toward the camera, see Sprite::Draw(). NULL for the flat screen.
     * @callers CTuneGameManager::DrawStage(), CTuneGameManager::DrawHud()
     */
    void DrawList(int order, const Matrix* facing);
    /**
     * Gives a sprite its animation. Does nothing without a sprite or with a negative offset.
     * @param sprite    The sprite. Its old content is cleared.
     * @param offset    From DataOffset().
     * @param bank      Number of the bank.
     * @param index     Number of the animation. Not used.
     * @param flags     Bits for Sprite::flags.
     * @param order     Its list, 0 to 6.
     * @param model     Texture for Sprite::models, counted from the bank's first. Always 0.
     * @param page      Added to the page numbers of the animation. Notes choose their symbol with it.
     * @param children  True makes the children too.
     * @callers Make()
     */
    void Setup(Sprite* sprite, int offset, int bank, int index, int flags, int order, int model, int page, bool children);
    /**
     * Makes a sprite. It is not listed yet, see Add().
     * @param bank      Number of the bank: 0 results and texts, 1 notes and hits.
     * @param index     Number of the animation.
     * @param flags     Bits for Sprite::flags, #kSpriteOnce or 0.
     * @param order     Its list, 0 to 6.
     * @param model     Always 0, see Setup().
     * @param page      Added to the page numbers of the animation.
     * @param children  False only for sprites that are children themselves.
     * @return The sprite, white, size 1 and at 0. NULL without such an animation, or when all sprites are taken. It
     *         stays the manager's.
     * @callers CTuneGameManager::MakeSprites(), CTuneGameManager::MakeMarkSprites(), MarkSprites::MarkSprites(),
     *          SparkSet::Create(), Sprite::MakeChildren()
     */
    Sprite* Make(int bank, int index, int flags, int order, int model, int page, bool children);

    int bankCount;                 ///< +04 Number of banks, 2.
    int spriteCount;               ///< +08 Number of #sprites, 6000.
    const char** data;             ///< +0C Animation file of each bank. The files are not owned.
    Sprite* unknown10;             ///< An array of sprites that Free() would free. Always NULL.
    char** models;                 ///< +14 All textures of the song for each bank, see Sprite::models.
    int* firstModels;              ///< +18 Number of the first texture of each bank. -1 before SetModels().
    SpritePage** pages;            ///< +1C All pages of the song for each bank. Not owned.
    int* firstPages;               ///< +20 Number of the first page of each bank. -1 before SetPages().
    Sprite* sprites;               ///< +24 All sprites. Owned.
    int unknown28;                 ///< Set to 0. Nothing in the decompiled source reads it.
    int unknown2C;                 ///< Set to 0. Nothing in the decompiled source reads it.
    Sprite* unused;                ///< +30 First free sprite. Sprite::after leads to the next.
    int usedCount;                 ///< +34 Number of sprites taken. Nothing reads it.
    std::vector<Sprite*> firsts;   ///< +38 First sprite of each of the 7 lists, NULL for an empty one.
    std::vector<Sprite*> lasts;    ///< +50 Last sprite of each list.
    std::vector<SpriteBatch> batches;                         ///< +68 The textures in use, up to 128.
    std::vector<SpriteDraw*> firstDraws;                      ///< +80 First waiting picture of each batch, NULL for none.
    std::vector<SpriteDraw*> lastDraws;                       ///< +98 Last waiting picture of each batch.
    std::vector<SpriteDraw*> freeDraws;                       ///< +B0 The free ones of the 512 SpriteDraw objects.
};

/** The one manager. Made at the first call. */
// EXTERN: GC471 0x00436950
SpriteManager* Sprites();
/**
 * Turns sprites by 180 degrees around their x axis, so the picture is upside down.
 *
 * True while CTuneGameManager::DrawStage() draws the lists 2, 0 and 1, and while Avatar::Draw() draws an avatar with
 * #LOOK_MIRRORED. Children are not turned again.
 */
// GLOBAL: GC471 0x007f24c1
extern bool spritesMirrored;

// The engine's render state cache.
/**
 * Sets a render state of the device, if it is not set already.
 *
 * Belongs to the engine. Our program has its own version in `port/flow/screen.cpp`.
 * @param state  A number of the engine, not of Direct3D: #GWRS_ZENABLE to #GWRS_ZWRITE. The game uses 0 and 9.
 * @param value  The new value, 0 or 1 for these two.
 * @return 0 for an unknown state, otherwise not 0 when it worked. Nobody asks.
 * @callers CTuneGameManager::DrawStage(), CTuneGameManager::DrawScenery(), Avatar::Draw()
 */
// EXTERN: GC471 0x00454b60
int SetState(int state, int value);
/**
 * Sets a render state that has two values. The same as SetState() otherwise.
 * @param state   Number of the engine. The game uses only 6, #GWRS_BLEND.
 * @param value   First value. For the blending what the picture is multiplied by: 4 its alpha, 1 nothing.
 * @param second  Second value. What the background is multiplied by: 5 one minus alpha, 1 nothing.
 * @return As SetState().
 * @callers SpriteManager::Flush(), Sprite::Draw(), CTuneGameManager::DrawBurst(), CTuneGameManager::DrawNotes(),
 *          CTuneGameManager::DrawStage(), DrawPattern6()
 */
// EXTERN: GC471 0x00454bb0
int SetStates(int state, int value, int second);
