/**
 * @file
 * The functions that open a file of each kind for background loading, and what else only the loading needs.
 *
 * The classes are in `resource.h`, where @ref resource.h "the start of the page" explains the way of a file. Every
 * `Open...` function here makes the file object and says where the result goes. It reads nothing: the caller adds the
 * file to a FileLoader, or calls gw::GWResource::Request() itself.
 *
 * What the original's engine does and our program has to supply (`port/flow/files.cpp`):
 *
 * | Function | Must do |
 * |---|---|
 * | OpenFile() | Finds an open file or makes a new one. Files opened with `own` 0 are shared by path and counted |
 * | gw::GWResource::Request() | Starts reading, once, on another thread |
 * | gw::GWResource::Loaded() | Is called outside of drawing when a file is in memory |
 * | gw::GWResource::IsLoaded() | Is not 0 once Loaded() has run or the reading has failed |
 * | gw::GWResource::Waiting() | 3 before the file is read, 0 when it is there, else why it failed |
 * | gw::GWResource::Data(), gw::GWResource::Size() | The file, valid until the last user lets go of it |
 * | gw::GWResource::Unknown() | Lets go of the file |
 */
#pragma once
#include "resource.h"

/** Makes a file object of one class, see MakeResource(). The number is not used by any class of the game. */
typedef gw::GWResource* (*ResourceMaker)(int);
/**
 * Finds an open file or makes a new one. Nothing is read before gw::GWResource::Request().
 *
 * A function of the engine, which our program replaces (`port/flow/files.cpp`). Every caller has to let go of the
 * file with gw::GWResource::Unknown(), also of a shared one.
 * @param path       Path of the file, such as `data/skin/common/common.png`.
 * @param make       Makes the object if there is none yet.
 * @param makeValue  Number for `make`. Always 0.
 * @param folder     Put in front of `path`, or NULL. The game always passes NULL, and our program ignores it.
 * @param name       A second path, which the original tries when the first cannot be read, or NULL. The name is
 *                   misleading. The game always passes NULL, and our program ignores it.
 * @param own        0 shares one object between all users of a path, 1 always makes a new one.
 * @return The file. Its class is that of whoever opened it first.
 * @callers `OpenPicture` (`flow.h`), and by way of `OpenResource` all functions below
 */
// EXTERN: GC471 0x00458300
gw::GWResource* OpenFile(const char* path, ResourceMaker make, int makeValue, const char* folder, const char* name, int own);

/**
 * Makes an empty file object of the class `T`, as a function that OpenFile() can call.
 * @return The new object.
 */
template <class T> gw::GWResource* MakeResource(int)
{
    return new T;
}
/**
 * OpenFile() for a file of the class `T`.
 * @param path    Path of the file.
 * @param folder  NULL, see OpenFile().
 * @param name    NULL, see OpenFile().
 * @param own     0 shares the object between all users of the path, 1 makes a new one.
 * @return The file. If it is shared, whoever opened it first must have used the same class.
 */
template <class T> T* OpenResource(const char* path, const char* folder, const char* name, int own)
{
    return (T*)OpenFile(path, MakeResource<T>, 0, folder, name, own);
}

// Where the compiled copies are.
// EXTERN: GC471 0x0040c8d0 ??$OpenResource@VResourceBoostTextureExternalPointer@@@@YAPAVResourceBoostTextureExternalPointer@@PBD00H@Z
class ResourceBoostTextureExternalPointer;
// EXTERN: GC471 0x0043c3e0 ??$OpenResource@VResourceBoostModelData@@@@YAPAVResourceBoostModelData@@PBD00H@Z
class ResourceBoostModelData;
// EXTERN: GC471 0x0043c410 ??$OpenResource@VResourceBoostModelScene@@@@YAPAVResourceBoostModelScene@@PBD00H@Z
class ResourceBoostModelScene;
// EXTERN: GC471 0x0043c440 ??$OpenResource@VResourceBoostModelTexture@@@@YAPAVResourceBoostModelTexture@@PBD00H@Z
class ResourceBoostModelTexture;
// EXTERN: GC471 0x0043c470 ??$OpenResource@VResourceBoostModelUVList@@@@YAPAVResourceBoostModelUVList@@PBD00H@Z
class ResourceBoostModelUVList;
// EXTERN: GC471 0x0043c4a0 ??$OpenResource@VResourceBoostModelEffect@@@@YAPAVResourceBoostModelEffect@@PBD00H@Z
class ResourceBoostModelEffect;
// EXTERN: GC471 0x004414f0 ??$OpenResource@VResourceBoostEffect@@@@YAPAVResourceBoostEffect@@PBD00H@Z
class ResourceBoostEffect;
// EXTERN: GC471 0x00441520 ??$OpenResource@VResourceBoostUVDat@@@@YAPAVResourceBoostUVDat@@PBD00H@Z
class ResourceBoostUVDat;
// EXTERN: GC471 0x00441690 ??$OpenResource@VResourceBoostTextureDat@@@@YAPAVResourceBoostTextureDat@@PBD00H@Z
class ResourceBoostTextureDat;
// EXTERN: GC471 0x00441770 ??$OpenResource@VResourceBoostStageModelData@@@@YAPAVResourceBoostStageModelData@@PBD00H@Z
class ResourceBoostStageModelData;
// EXTERN: GC471 0x00428d60 ??$OpenResource@VGWResource@gw@@@@YAPAVGWResource@gw@@PBD00H@Z
namespace gw { class GWResource; }

/**
 * Opens a picture for a texture. Shared by path, but every texture gets its own copy of the picture.
 *
 * If the file is loaded already, the texture is filled at once.
 * @param path     The picture, `.dds` or `.png`.
 * @param texture  Gets the picture. Must exist until the file is loaded.
 * @param half     True for a picture in double size, see Texture::half.
 * @return The file, for the caller to load and to let go of.
 * @callers The menus and loaders, in many places
 */
gw::GWResource* OpenTexture(const char* path, Texture* texture, bool half);
/**
 * Opens a picture for a plain Direct3D texture. Shared by path, as above.
 *
 * Unlike above, the picture is not stretched to a power of two.
 * @param path     The picture.
 * @param texture  Gets a new texture, which the owner of the pointer has to release.
 * @return The file, for the caller to load and to let go of.
 * @callers LoadedModel::AskTextures()
 */
gw::GWResource* OpenTexture(const char* path, IDirect3DTexture9** texture);
/**
 * Opens a file with several pictures, `img.dat`.
 * @param path      The file.
 * @param textures  Texture of picture 0.
 * @param first     First picture to use. The textures before it stay as they are.
 * @param half      True for pictures in double size, see Texture::half.
 * @return The file, for the caller to load and to let go of.
 * @callers The loader of the note skin, CLoaderSkin
 * @quirk Shared by path, but with a single destination. If the file were open already, only the last destination
 *        would be filled, or none after loading. OpenPages() and OpenEffect() are the same. It never happens,
 *        because only one song is loaded at a time.
 */
gw::GWResource* OpenTextures(const char* path, Texture* textures, int first, bool half);
/**
 * Opens the cut-out rectangles of sprite sheets, `uvdata.dat` or `uv.dat`.
 * @param path      The file.
 * @param pages     First page to fill.
 * @param textures  Texture of image number 0 in the file.
 * @return The file, for the caller to load and to let go of.
 * @callers The loaders CLoaderCommonEffect and CLoaderSkin
 */
gw::GWResource* OpenPages(const char* path, SpritePage* pages, Texture* textures);
/**
 * Opens a file of sprite animations.
 * @param path  The file.
 * @param data  Gets a copy of the file, made with `new[]`. The owner of the pointer frees it.
 * @return The file, for the caller to load and to let go of.
 * @callers The loader of the hit effects, CLoaderCommonEffect
 */
gw::GWResource* OpenEffect(const char* path, char** data);
/**
 * Opens a model of the scenery. It goes into the store Models(), under `path`.
 * @param path   The model, `.tumo`.
 * @param place  The chart's entry that gets the model.
 * @return The file, for the caller to load and to let go of.
 * @callers The loader of the chart, CLoaderStage
 */
gw::GWResource* OpenStageModel(const char* path, ModelName* place);
/**
 * Opens the model of an avatar.
 * @param path   The model, `.tumo`.
 * @param model  Is filled.
 * @param pose   Gets the model.
 * @return The file, for the caller to load and to let go of.
 * @callers Avatar::AskFirst()
 */
gw::GWResource* OpenModel(const char* path, Model* model, ModelPose* pose);
/**
 * Opens the motion of an avatar.
 * @param path    The motion, `.tusc`.
 * @param motion  Is filled.
 * @param pose    Gets the motion and its first position.
 * @return The file, for the caller to load and to let go of.
 * @callers Avatar::AskFirst()
 */
gw::GWResource* OpenModelScene(const char* path, Motion* motion, ModelPose* pose);
/**
 * Opens the sprite sheet of an avatar.
 * @param path     The picture.
 * @param texture  Gets the picture.
 * @param look     ItemData::look. 0x10 turns off the filter.
 * @param full     1 does not stretch the picture to a power of two, 0 does. Always 1.
 * @return The file, for the caller to load and to let go of.
 * @callers Avatar::AskFirst()
 */
gw::GWResource* OpenModelTexture(const char* path, Texture* texture, int look, int full);
/**
 * Opens the cut-out rectangles of an avatar's sprite sheet.
 * @param path  The file, `.uvb`.
 * @param page  Is filled.
 * @return The file, for the caller to load and to let go of.
 * @callers Avatar::AskFirst()
 */
gw::GWResource* OpenModelPages(const char* path, SpritePage* page);
/**
 * Opens the animation of an avatar's sprite.
 * @param path    The file, `.efcb2`.
 * @param sprite  Its Sprite::data gets a copy of the file, made with `new[]`.
 * @return The file, for the caller to load and to let go of.
 * @callers Avatar::AskFirst()
 */
gw::GWResource* OpenModelEffect(const char* path, Sprite* sprite);

/**
 * More functions of Texture, for the files that load pictures.
 *
 * In the original this is one class with Texture. Callers cast a Texture to it.
 */
struct LoadedTexture : Texture {
    /**
     * Uses a texture that belongs to somebody else. Release() will not touch it then.
     * @param other  The texture. May be NULL.
     * @return Always true.
     * @effects Releases what the object had before.
     * @callers SignSet::Load()
     */
    bool Share(IDirect3DTexture9* other);
    /**
     * Makes the texture from a picture file in memory.
     *
     * Direct3D gets a texture whose sides are powers of two in both cases.
     * @param device  The device.
     * @param data    The picture file, such as `.dds` or `.png`. NULL fails.
     * @param size    Its size in bytes.
     * @param scaled  True stretches the picture over the whole texture. False keeps its pixels as they are and leaves
     *                the rest of the texture empty.
     * @return True if there is a texture now.
     * @effects Releases what the object had before, and sets Texture::half and Texture::filter back.
     * @callers ResourceBoostTextureExternalPointer::Fill(), ResourceBoostTextureDat::Loaded(),
     *          ResourceBoostModelTexture::Loaded(). None of them looks at the result.
     */
    bool Create(IDirect3DDevice9* device, const void* data, unsigned size, bool scaled);
    /**
     * Sets Texture::half.
     * @param newHalf  True for a picture stored in double size.
     */
    void SetHalf(bool newHalf);
    /**
     * Sets Texture::filter.
     * @param newFilter  0 takes the nearest pixel, 1 blends between pixels.
     */
    void SetFilter(int newFilter);
};
/** One more function of Model, which only the avatars use. */
struct LoadedModel : Model {
    /**
     * Asks for all textures that the model names: `data/model/<name>.png`.
     * @param loader  Gets the files.
     * @return Always true.
     * @callers Avatar::AskSecond()
     */
    bool AskTextures(FileLoader* loader);
};

/** A lock between threads. A class of the engine, which our program replaces (`port/flow/cabinet.cpp`). */
struct EngineLock {
    /** Unknown. First entry of the engine's table. Nothing in the decompiled source calls it. */
    virtual void Lock0();
    /** Waits until no other thread holds the lock, and takes it. */
    virtual void Enter();
    /** Gives the lock back. */
    virtual void Leave();
};
/** Holds an EngineLock as long as the object exists. */
class LockGuard {
public:
    /**
     * Takes a lock.
     * @param newLock  The lock. NULL does nothing.
     */
    // EXTERN: GC471 0x00429060
    LockGuard(EngineLock* newLock);
    /** Gives the lock back. */
    // EXTERN: GC471 0x004290a0
    ~LockGuard();

    EngineLock* lock;              ///< The lock that is held, or NULL.
};
/**
 * Guards the lists of ResourceBoostTextureExternalPointer. Song select opens its pictures from a second thread.
 */
// GLOBAL: GC471 0x0080b7e0
extern EngineLock textureLock;

/**
 * Empties the four batches of models that DrawInstance() has collected, without drawing them.
 *
 * Their vertices belong to models that are about to be deleted.
 * @callers CTuneGameManager::Free()
 */
void ClearModelBatches();
