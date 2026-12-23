/**
 * @file
 * The players' avatars and the models they are made of.
 *
 * An avatar is either an animated picture or a textured model. Avatar loads and draws one of the two.
 * `player_model.cpp` has the loading, `avatar.cpp` the drawing. The second half of this file draws models in general:
 * the scenery of the charts uses it too.
 */
#pragma once
#include "sprite.h"
#include "judge.h"
#include "model.h"
#include "resource.h"

/** A posed model, as Avatar uses it. */
typedef ModelPose AvatarModel;

/** Flags of ItemData::look, which change how Avatar::Draw() places an avatar. */
enum AvatarLook {
    LOOK_FACE_CAMERA = 0x1,        ///< Always turned to the camera.
    LOOK_FOLLOW_PATH = 0x2,        ///< A model points in the direction of flight. No effect on a picture.
    LOOK_MIRRORED = 0x4,           ///< A picture is mirrored. No effect on a model.
    LOOK_BACKWARD = 0x8,           ///< With #LOOK_FOLLOW_PATH: points backward instead.
    LOOK_UPRIGHT = 0x20,           ///< A model is tipped by 90 degrees first.
    LOOK_40 = 0x40                 ///< Avatar::Draw() reads it and does nothing with it.
};

/**
 * One player's avatar in the song. 436 bytes, `CTunePlayerModel` in the original.
 *
 * CTuneGameManager::Start() makes one per player, CTuneGameManager::AvatarsLoaded() loads them.
 */
class Avatar {
public:
    /** Tells the FileLoader which files an avatar needs, and gives them to the avatar when they have arrived. */
    class LoadCallback : public CResourceLoadCallback {
    public:
        /**
         * Makes one for a single call of FileLoader::Step().
         * @param newOwner  The avatar to load.
         * @param newInfo   Its row in the list of avatars. Kept, not copied.
         */
        LoadCallback(Avatar* newOwner, ItemData* newInfo);
        /**
         * Asks for the files of a step, see Avatar::AskFirst() and Avatar::AskSecond().
         * @param loader  Takes the files.
         * @param step    0 for the first step, else the second.
         */
        virtual void Ask(FileLoader* loader, int step);
        /**
         * Uses the files of a step, see Avatar::TakeFirst() and Avatar::TakeSecond().
         * @param loader  Has the files.
         * @param step    0 for the first step, else the second.
         * @return True after the first step, because another one follows.
         */
        virtual bool Take(FileLoader* loader, int step);

        Avatar* owner;             ///< +04 The avatar to load.
        ItemData* info;            ///< +08 Its row in the list of avatars.
    };

    /** Makes an empty avatar. Load() must follow. */
    Avatar();
    /** Frees everything, see Free(). */
    virtual ~Avatar();
    /**
     * Loads the picture or the model. Call every frame until it returns 2.
     * @param info  The avatar's row, as a copy. Must be the same in every call.
     * @return 1 while loading, 2 when finished.
     * @callers CTuneGameManager::AvatarsLoaded()
     */
    int Load(ItemData info);
    /** Frees picture, animation and model. Called by the destructor. */
    void Free();
    /**
     * Draws the avatar.
     * @param info        The avatar's row, for ItemData::size and ItemData::look.
     * @param facing      Turns a flat picture to the camera.
     * @param place       Where it is.
     * @param from        Where it was a little earlier. Its heading is the way from there.
     * @param size        1 is the size given in `info`.
     * @param red         0 to 1.
     * @param green       0 to 1.
     * @param blue        0 to 1.
     * @param alpha       0 to 1.
     * @param view        From the world to the camera. Only for a model.
     * @param projection  From the camera to the screen. Only for a model.
     * @param angle       Turns it further, in radians: a picture in its plane, a model around its upright axis.
     * @callers CTuneGameManager::DrawAvatar()
     */
    void Draw(ItemData info, Matrix facing, Vec3 place, Vec3 from, float size, float red, float green, float blue,
              float alpha, const D3DXMATRIX* view, const D3DXMATRIX* projection, float angle);

    /**
     * Sets the pose for a moment of the beat.
     * @param unused   Not used. Always 0.
     * @param part     0 to 1 over two beats, CTuneGameManager::slowPart. A picture runs through its animation once per
     *                 beat. A model takes the number as seconds of its motion.
     * @param animate  False leaves a model as it is. That is so for the other players' models.
     * @param first    True poses a model in any case. For the first call.
     * @callers CTuneGameManager::AvatarsLoaded(), CTuneGameManager::Run()
     */
    void Advance(int unused, float part, bool animate, bool first);

    /**
     * Asks for the first files, in `data/model`: picture, parts and animation, or model and motion.
     * @param loader  Takes the files.
     * @param info    The avatar's row.
     * @callers Avatar::LoadCallback::Ask()
     */
    void AskFirst(FileLoader* loader, ItemData* info);
    /**
     * Asks for the textures of a model. They come second because the model names them. Nothing for a picture.
     * @param loader  Takes the files.
     * @param info    The avatar's row.
     * @callers Avatar::LoadCallback::Ask()
     */
    void AskSecond(FileLoader* loader, ItemData* info);
    /**
     * Joins picture, parts and animation. Nothing for a model.
     * @param loader  Not used.
     * @param info    The avatar's row.
     * @callers Avatar::LoadCallback::Take()
     */
    void TakeFirst(FileLoader* loader, ItemData* info);
    /**
     * Does nothing.
     * @param loader  Not used.
     * @param info    Not used.
     * @callers Avatar::LoadCallback::Take()
     */
    void TakeSecond(FileLoader* loader, ItemData* info);

    int kind;                      ///< +04 0 picture, 1 model. From ItemData::unknown14, set by Load().
    Texture texture;               ///< +08 The picture.
    SpritePage page;               ///< +2C Where the parts of the picture are.
    char* models;                  ///< +3C Always NULL. Only set to NULL and freed.
    Sprite sprite;                 ///< +40 The animated picture. It belongs to no list of the SpriteManager.
    Model figure;                  ///< +11C The model.
    Motion moves;                  ///< +12C The model's motion.
    AvatarModel model;             ///< +148 The model in its present pose.
    FileLoader loader;             ///< +194 Loads the files.
};

/**
 * A player's color in a linked game, `BattleAvatar1R` and so on in `score.cfg`.
 * @param player      Player number, brought into 0 to 3.
 * @param[out] red    0 to 255.
 * @param[out] green  0 to 255.
 * @param[out] blue   0 to 255.
 * @callers CTuneGameManager::DrawStage()
 */
void PlayerColor(int player, int* red, int* green, int* blue);
/**
 * The color of another player's avatar while it spins after a MISS, `BattleAvatarMiss1R` and so on in `score.cfg`.
 *
 * It has nothing to do with hits, despite the name.
 * @param player      Player number, brought into 0 to 3.
 * @param[out] red    0 to 255.
 * @param[out] green  0 to 255.
 * @param[out] blue   0 to 255.
 * @callers CTuneGameManager::DrawStage()
 */
void HitColor(int player, int* red, int* green, int* blue);
/**
 * How far a player's avatar and line are drawn beside the path, so that they do not hide each other.
 * @param player  Player number, brought into 0 to 3. The player of this machine gets 0, 0, 0.
 * @param[out] x  1.05 for each number that the player is above the own one, less for one below.
 * @param[out] y  -0.1875 for each.
 * @param[out] z  -0.3 for each.
 * @callers CTuneGameManager::UpdateFeedback(), CTuneGameManager::DrawStage()
 */
void PlayerSpread(int player, float* x, float* y, float* z);

/** One copy of a model in a ModelBatch. 80 bytes, the layout of the vertex shader's second stream. */
struct ModelInstance {
    D3DXMATRIX world;              ///< From the model to the screen, not only to the world.
    Color color;                   ///< Color of the whole model.
};

/** Up to 64 copies of one mesh that are drawn with one call. 24 bytes. */
struct ModelBatch {
    IDirect3DVertexBuffer9* vertices;      ///< The mesh. NULL when the batch is empty. Not owned.
    IDirect3DIndexBuffer9* indices;        ///< Its indices, or NULL to draw the vertices in order. Not owned.
    IDirect3DVertexBuffer9* instances;     ///< Room for 64 ModelInstance. Owned by the ModelRenderer.
    unsigned used;                 ///< +0C Copies collected so far.
    int kind;                      ///< +10 `D3DPT_LINELIST` or `D3DPT_TRIANGLELIST`.
    unsigned count;                ///< +14 Indices of the mesh, or vertices without indices.
};

/** Draws models without textures in one color. There is one, #modelRenderer. */
struct ModelRenderer {
    /** Compiles the shaders and makes the buffers. Errors go to the debugger, and the rest stays NULL. */
    ModelRenderer();
    /** Releases shaders and buffers. */
    ~ModelRenderer();

    IDirect3DVertexShader9* shader;        ///< For a single model, DrawIndexed().
    IDirect3DPixelShader9* pixels;         ///< Used with #shader only.
    ID3DXConstantTable* constants;         ///< Names in #shader: `s_color` and `s_WVS`.
    IDirect3DVertexShader9* batchShader;                      ///< +0C For the batches.
    ID3DXConstantTable* batchConstants;    ///< Names in #batchShader.
    IDirect3DVertexDeclaration9* layout;                      ///< +14 Both streams of a batch.
    ModelBatch batches[4];                                    ///< +18 Meshes being collected.
};
/** Draws models with textures. There is one, #texturedRenderer. */
struct TexturedRenderer {
    /** Compiles the shader. Errors go to the debugger, and #shader stays NULL. */
    TexturedRenderer();
    /** Releases the shader. */
    ~TexturedRenderer();

    IDirect3DVertexShader9* shader;        ///< The vertex shader.
    ID3DXConstantTable* constants;         ///< Its names: `s_color` and `s_WVS`.
};
/** The renderer for models without textures. */
// GLOBAL: GC471 0x007f24fc
extern ModelRenderer* modelRenderer;
/** The renderer for models with textures. */
// GLOBAL: GC471 0x007f24f4
extern TexturedRenderer* texturedRenderer;
/** Makes #modelRenderer at the start of the program. True unless memory ran out, even if a shader is missing. */
bool MakeModelRenderer();
/** Deletes #modelRenderer at the end of the program. Always true. */
bool DropModelRenderer();
/** Makes #texturedRenderer at the start of the program. True unless memory ran out, even if the shader is missing. */
bool MakeTexturedRenderer();
/** Deletes #texturedRenderer at the end of the program. Always true. */
bool DropTexturedRenderer();

/**
 * Adds a mesh to a batch, so that copies of it are drawn together later.
 *
 * Four different meshes can be collected at a time. A fifth one draws the batch with the fewest copies and takes its
 * place. A batch is also drawn when it has 64 copies. FlushModels() draws the rest.
 * @param world     From the model to the screen. Copied.
 * @param vertices  The mesh, three floats each. Kept until it is drawn.
 * @param indices   Its indices, or NULL.
 * @param count     Number of indices, or of vertices without indices.
 * @param color     Color of the model. Copied.
 * @param kind      `D3DPT_LINELIST` or `D3DPT_TRIANGLELIST`. Others are never drawn.
 * @callers ModelPose::Draw(), ModelPose::DrawInstances()
 */
void DrawInstance(const D3DXMATRIX* world, IDirect3DVertexBuffer9* vertices, IDirect3DIndexBuffer9* indices,
                  unsigned count, const D3DCOLORVALUE* color, int kind);
/**
 * Draws a mesh without texture at once.
 * @param world     From the model to the screen.
 * @param vertices  The mesh, three floats each.
 * @param indices   Its indices, or NULL.
 * @param count     Number of indices, or of vertices without indices.
 * @param color     Color of the model.
 * @param kind      `D3DPT_LINELIST` or `D3DPT_TRIANGLELIST`. Others draw nothing.
 * @callers DrawPlain(), ModelPose::DrawInstances(), CCommon3DTask::DrawScene()
 */
void DrawIndexed(const D3DXMATRIX* world, IDirect3DVertexBuffer9* vertices, IDirect3DIndexBuffer9* indices,
               unsigned count, const Color* color, D3DPRIMITIVETYPE kind);
/**
 * Draws all meshes that DrawInstance() has collected.
 * @callers CTuneGameManager::DrawProps(), CTuneGameManager::Draw(), CTuneGameManager::DrawWarmUp()
 */
void FlushModels();
