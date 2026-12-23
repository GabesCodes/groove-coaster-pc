/**
 * @file
 * Files loaded in the background, what the game does with each kind, and the loaders that ask for several at once.
 *
 * How a file gets into the game:
 *
 * 1. A function such as OpenTexture() (`loaders.h`) makes an object for the file and tells it where the result goes.
 *    Nothing is read yet.
 * 2. gw::GWResource::Request() puts it into the queue of the reading thread.
 * 3. When the file is in memory, the engine calls gw::GWResource::Loaded() once, on the main thread. Each class
 *    here makes something different of the data.
 * 4. gw::GWResource::IsLoaded() becomes true, also for a file that could not be read.
 *    gw::GWResource::Waiting() tells the two apart.
 * 5. gw::GWResource::Unknown() lets go of the file. What Loaded() has made stays.
 *
 * A FileLoader does steps 2 to 5 for several files. The classes `CLoader...` say which files belong together.
 *
 * The names of the classes `ResourceBoost...` and `CLoader...` are the original ones. FileLoader, ItemPicture and all
 * members have working names. Sizes and `+offsets` are the original 32-bit layout.
 */
#pragma once
#include <string>
#include <map>
#include <vector>
#include "d3dx.h"
#include "task.h"
#include "sprite.h"
#include "model.h"

namespace gw {
/** Second base of the engine's files, which can tell their name. Our program has its own (`port/flow/files.cpp`). */
class GWInstance {
public:
    /** Does nothing. */
    virtual ~GWInstance();
    /**
     * Writes the name of the object. The game never asks.
     *
     * The original writes `FileName:` and the path. Our program writes an empty text.
     * @param[out] out  The text.
     * @param size      Room in `out`, in bytes.
     */
    virtual void PrintName(char* out, int size);
};

/**
 * One file that is loaded in the background. 76 bytes.
 *
 * Made by OpenFile(). Used as it is for a file whose raw data is wanted: chart and sound. The classes below turn
 * the data into something else.
 *
 * This is the engine's class. Our program replaces it in `port/flow/files.cpp`, with a reading thread of its own.
 */
class GWResource : public GWObject, public GWInstance {
public:
    /** Makes a file without a path. OpenFile() fills that in. */
    // EXTERN: GC471 0x00456d60 ??0GWResource@gw@@QAE@XZ
    GWResource();
    /** Frees the data. The game does not delete a file, it lets go with Unknown() instead. */
    // EXTERN: GC471 0x00456de0 ??1GWResource@gw@@UAE@XZ
    virtual ~GWResource();
    /**
     * Lets go of the file. The last user's call deletes the object. The engine's `Release`.
     *
     * The name comes from the first entry of GWObject, whose purpose was not known. Also safe before the file has
     * been read.
     * @return Nothing useful. Nobody looks at it.
     */
    virtual const char* Unknown();
    /**
     * Called once the file is in memory, on the main thread. Not called when the file could not be read.
     * @param data  The file. Belongs to the engine.
     * @param size  Its size in bytes.
     * @return 1 when done. All classes of the game return that. The engine also knows 2 for bad data, which makes
     *         Waiting() 2, and 0 for "call me again". Our program ignores the result.
     */
    virtual int Loaded(const char* data, unsigned size);
    /** Unknown. Only the engine could call it. The original sets two numbers of its caller to 0. */
    virtual void Resource3();
    /** Unknown. Only the engine could call it. The original does nothing. */
    virtual void Resource4(int, int, int);
    /** Sets the path. Called by OpenFile() only. The original takes the path as a parameter, missing here. */
    virtual void Resource5();
    /** Sets the second path, see OpenFile(). The original takes it as a parameter, missing here. */
    virtual void Resource6();
    /** Whether the reading is over: 1 also when it failed, 0 before that and when Request() was never called. */
    virtual int IsLoaded();
    /** Asked by the engine after Loaded(). A 1 in the result would free the data at once. The original gives 0. */
    virtual void Resource8(int*);
    /** The path, as OpenFile() has put it together. */
    // EXTERN: GC471 0x00456aa0 ?Name@GWResource@gw@@QAEPBDXZ
    const char* Name();
    /** Starts loading, unless that has been done. */
    // EXTERN: GC471 0x00456b30 ?Request@GWResource@gw@@QAEXXZ
    void Request();
    /** The file in memory, valid until the last user lets go. NULL before it is read and when that failed. */
    // EXTERN: GC471 0x00456c30 ?Data@GWResource@gw@@QAEPBDXZ
    const char* Data();
    /** Size of the file in bytes. Only valid with Data(). The original leaves it unset until the file is read. */
    // EXTERN: GC471 0x00456c40 ?Size@GWResource@gw@@QAEIXZ
    unsigned Size();
    /**
     * Why the file is not there. The name is misleading: this is an error code.
     *
     * | Value | Meaning |
     * |---|---|
     * | 0 | It is there, and Loaded() has run |
     * | 1 | It could not be read |
     * | 2 | Loaded() did not like it. No class of the game says so |
     * | 3 | It has not been read yet |
     * | 4 | It was dropped while the reading thread worked on it |
     */
    // EXTERN: GC471 0x00456cc0 ?Waiting@GWResource@gw@@QAEHXZ
    int Waiting();

    char unknown08[0x44];          ///< The engine's own. In the original +24 path, +28 second path, +34 state,
                                   ///< +38 data, +3C size, +40 error. Our program keeps a pointer to its own record.
};
}

/**
 * A picture that owns its texture: pictures of items, news, event. 88 bytes.
 *
 * Made by OpenPicture(). The texture goes away with the file.
 */
class ResourceBoostTexture : public gw::GWResource {
public:
    /** Makes a picture without a texture. */
    ResourceBoostTexture();
    /** Releases the texture. */
    virtual ~ResourceBoostTexture();
    /**
     * Makes the texture and notes its size.
     * @param data  The picture file, such as `.dds` or `.png`.
     * @param size  Its size in bytes.
     * @return Always 1.
     * @quirk Does not look whether the texture could be made. A damaged picture crashes here.
     */
    virtual int Loaded(const char* data, unsigned size);
    /**
     * The texture and its size.
     * @param[out] newWidth   Width of the texture in pixels, 0 before it is loaded. NULL when not wanted.
     * @param[out] newHeight  Height, in the same way.
     * @return The texture, or NULL as long as it is not loaded. Still belongs to this object.
     * @callers ItemTexture(), CSelectGameTask::Draw(), CGameOverTask::Draw(), CNewsTask::Draw()
     */
    IDirect3DTexture9* Get(float* newWidth, float* newHeight);

    IDirect3DTexture9* texture;    ///< +4C The texture. NULL until it is loaded.
    float width;                   ///< +50 Its width in pixels. Can be more than the picture's, see
                                   ///< LoadedTexture::Create().
    float height;                  ///< +54 Its height in pixels.
};

/**
 * A picture that goes into textures owned by others. 136 bytes.
 *
 * Made by OpenTexture(). Users of one path share the object, so it keeps lists of the places that wait for the
 * picture. Each place gets a texture of its own.
 */
class ResourceBoostTextureExternalPointer : public gw::GWResource {
public:
    /** Makes a file that nobody waits for. Leaves #texture and #half unset until Into(). */
    ResourceBoostTextureExternalPointer();
    /** Frees the lists. The textures belong to others. */
    virtual ~ResourceBoostTextureExternalPointer();
    /**
     * Fills all places that wait and empties both lists. Holds #textureLock.
     * @param data  Not used. Fill() asks for the data itself.
     * @param size  Not used.
     * @return Always 1.
     */
    virtual int Loaded(const char* data, unsigned size);
    /**
     * Says that a texture wants the picture. Fills it at once if the file is there already.
     * @param newTexture  Gets the picture. Must exist until then.
     * @param newHalf     True for a picture in double size, see Texture::half.
     * @callers OpenTexture()
     * @quirk There is only one #half for all textures that wait. The last call decides for all of them.
     */
    void Into(Texture* newTexture, bool newHalf);
    /**
     * The same for a plain Direct3D texture.
     * @param newDirect  Place of the pointer. Must exist until the file is loaded.
     * @callers OpenTexture()
     */
    void Into(IDirect3DTexture9** newDirect);
    /**
     * Makes the texture from the loaded file. The picture is stretched to a power of two.
     * @param[out] out  Gets the picture and #half. NULL does nothing.
     * @callers Loaded(), Into()
     */
    void Fill(Texture* out);
    /**
     * Makes the texture from the loaded file. The picture is not stretched.
     * @param[out] out  Gets a new texture. An old one is not released. NULL does nothing.
     * @callers Loaded(), Into()
     */
    void Fill(IDirect3DTexture9** out);

    IDirect3DTexture9** direct;    ///< +4C Place of the last Into(). Nothing reads it.
    Texture* texture;              ///< +50 Texture of the last Into(). Nothing reads it.
    bool half;                     ///< +54 Whether the picture is in double size, see Texture::half.
    std::vector<IDirect3DTexture9**> directs;                  ///< +58 Places that wait for the file.
    std::vector<Texture*> textures;                            ///< +70 Textures that wait for the file.
};

/**
 * The cut-out rectangles of several sprite sheets: `uvdata.dat` and `uv.dat`.
 *
 * Made by OpenPages(). The file is shared by path, but there is only one place for the result.
 */
class ResourceBoostUVDat : public gw::GWResource {
public:
    /** Makes a file without a destination. */
    ResourceBoostUVDat();
    /** Does nothing. */
    virtual ~ResourceBoostUVDat();
    /**
     * Fills #pages with LoadPages().
     * @param data  The file.
     * @param size  Not used.
     * @return Always 1.
     */
    virtual int Loaded(const char* data, unsigned size);
    /**
     * Says where the result goes. Must happen before the file is loaded.
     * @param newPages     First of as many pages as the file has.
     * @param newTextures  First of the textures that the pages refer to by number.
     * @callers OpenPages()
     */
    void Into(SpritePage* newPages, Texture* newTextures);

    SpritePage* pages;             ///< +4C First page to fill.
    Texture* textures;             ///< +50 Texture of image number 0.
};

/**
 * Several pictures in one file: `img.dat`.
 *
 * Made by OpenTextures(). The file is shared by path, but there is only one place for the result.
 */
class ResourceBoostTextureDat : public gw::GWResource {
public:
    /** Makes a file without a destination. Leaves #first and #half unset until Into(). */
    ResourceBoostTextureDat();
    /** Does nothing. */
    virtual ~ResourceBoostTextureDat();
    /**
     * Makes the textures from number #first on.
     *
     * All numbers in the file are big-endian: at 4 the number of pictures as 2 bytes, from 6 on the start of each
     * picture as 4 bytes, and one more start for the end of the last.
     * @param data  The file.
     * @param size  Not used.
     * @return Always 1.
     */
    virtual int Loaded(const char* data, unsigned size);
    /**
     * Says where the pictures go. Must happen before the file is loaded.
     * @param newTextures  Texture of picture 0.
     * @param newFirst     Number of the first picture to use. Those before it are left out.
     * @param newHalf      True for pictures in double size, see Texture::half.
     * @callers OpenTextures()
     */
    void Into(Texture* newTextures, int newFirst, bool newHalf);

    Texture* textures;             ///< +4C Texture of picture 0, even if that one is left out.
    int first;                     ///< +50 First picture to use.
    bool half;                     ///< +54 Whether the pictures are in double size, see Texture::half.
};

/** A model of the scenery, `.tumo`, which goes into the store Models(). Made by OpenStageModel(). */
class ResourceBoostStageModelData : public gw::GWResource {
public:
    /** Makes a file without a destination. */
    ResourceBoostStageModelData();
    /** Does nothing. The store owns the model. */
    virtual ~ResourceBoostStageModelData();
    /**
     * Adds the model to the store, under the path of the file.
     * @param data  The model file.
     * @param size  Not used.
     * @return Always 1, also when the store is full. ModelName::model is NULL then.
     */
    virtual int Loaded(const char* data, unsigned size);
    /**
     * Says which entry of the chart gets the model.
     * @param newPlace  Its ModelName::model is set.
     * @callers OpenStageModel()
     */
    void Into(ModelName* newPlace);

    ModelName* place;              ///< +4C The chart's entry that gets the model.
};

/** The cut-out rectangles of an avatar's sprite sheet, `.uvb`. Made by OpenModelPages(). */
class ResourceBoostModelUVList : public gw::GWResource {
public:
    /** Makes a file without a destination. */
    ResourceBoostModelUVList();
    /** Does nothing. */
    virtual ~ResourceBoostModelUVList();
    /**
     * Fills the page, see SpritePage::Load().
     * @param data  The file.
     * @param size  Not used.
     * @return Always 1.
     */
    virtual int Loaded(const char* data, unsigned size);
    /**
     * Says which page to fill.
     * @param newPage  The page.
     * @callers OpenModelPages()
     */
    void Into(SpritePage* newPage);

    SpritePage* page;              ///< +4C The page to fill.
};

/** The sprite sheet of an avatar. Made by OpenModelTexture(). */
class ResourceBoostModelTexture : public gw::GWResource {
public:
    /** Makes a file without a destination. Leaves #full unset until Into(). */
    ResourceBoostModelTexture();
    /** Does nothing. */
    virtual ~ResourceBoostModelTexture();
    /**
     * Makes the texture. Turns off its filter if #look says so.
     * @param data  The picture file.
     * @param size  Its size in bytes.
     * @return Always 1.
     */
    virtual int Loaded(const char* data, unsigned size);
    /**
     * Says which texture to fill, and how.
     * @param newTexture  The texture.
     * @param newLook     ItemData::look of the avatar. Only 0x10 counts here.
     * @param newFull     1 keeps the picture's pixels as they are, 0 stretches it to a power of two.
     * @callers OpenModelTexture()
     */
    void Into(Texture* newTexture, int newLook, int newFull);

    Texture* texture;              ///< +4C The texture to fill.
    int look;                      ///< +50 ItemData::look. 0x10 draws without filtering.
    int full;                      ///< +54 1 does not stretch the picture, 0 does. The only caller passes 1.
};

/** The motion of an avatar's model, `.tusc`. Made by OpenModelScene(). */
class ResourceBoostModelScene : public gw::GWResource {
public:
    /** Makes a file without a destination. */
    ResourceBoostModelScene();
    /** Does nothing. */
    virtual ~ResourceBoostModelScene();
    /**
     * Reads the motion, gives it to #pose and puts that into the position at time 0.
     * @param data  The motion file.
     * @param size  Not used.
     * @return Always 1.
     */
    virtual int Loaded(const char* data, unsigned size);
    /**
     * Says where the motion goes.
     * @param newMotion  Is filled.
     * @param newPose    Uses it from then on.
     * @callers OpenModelScene()
     */
    void Into(Motion* newMotion, ModelPose* newPose);

    Motion* motion;                ///< +4C The motion to fill.
    ModelPose* pose;               ///< +50 The posed model that uses it.
};

/** The animation of an avatar's sprite, `.efcb2`. Made by OpenModelEffect(). */
class ResourceBoostModelEffect : public gw::GWResource {
public:
    /** Makes a file without a destination. */
    ResourceBoostModelEffect();
    /** Does nothing. */
    virtual ~ResourceBoostModelEffect();
    /**
     * Copies the file into Sprite::data. Avatar::Free() frees the copy.
     * @param data  The animation file.
     * @param size  Its size in bytes.
     * @return Always 1.
     */
    virtual int Loaded(const char* data, unsigned size);
    /**
     * Says which sprite gets the animation.
     * @param newSprite  The sprite.
     * @callers OpenModelEffect()
     */
    void Into(Sprite* newSprite);

    Sprite* sprite;                ///< +4C The sprite whose Sprite::data is set.
};

/** The model of an avatar, `.tumo`. Made by OpenModel(). */
class ResourceBoostModelData : public gw::GWResource {
public:
    /** Makes a file without a destination. */
    ResourceBoostModelData();
    /** Does nothing. */
    virtual ~ResourceBoostModelData();
    /**
     * Reads the model and gives it to #pose. Its textures are not loaded yet, see LoadedModel::AskTextures().
     * @param data  The model file.
     * @param size  Not used.
     * @return Always 1.
     */
    virtual int Loaded(const char* data, unsigned size);
    /**
     * Says where the model goes.
     * @param newModel  Is filled.
     * @param newPose   Uses it from then on.
     * @callers OpenModel()
     */
    void Into(Model* newModel, ModelPose* newPose);

    Model* model;                  ///< +4C The model to fill.
    ModelPose* pose;               ///< +50 The posed model that uses it.
};

/**
 * Sprite animations of the song's effects: `efcdata.dat` and `effect.dat`.
 *
 * Made by OpenEffect(). The file is shared by path, but there is only one place for the result.
 */
class ResourceBoostEffect : public gw::GWResource {
public:
    /** Makes a file without a destination. */
    ResourceBoostEffect();
    /** Does nothing. */
    virtual ~ResourceBoostEffect();
    /**
     * Copies the file to where Into() said. The owner of that pointer frees the copy with `delete[]`.
     * @param data  The file.
     * @param size  Its size in bytes.
     * @return Always 1.
     */
    virtual int Loaded(const char* data, unsigned size);
    /**
     * Says where the copy goes. Must happen before the file is loaded.
     * @param newData  Gets a pointer to the copy.
     * @callers OpenEffect()
     */
    void Into(char** newData);

    char** data;                   ///< +4C Place of the pointer to the copy.
};

/** One file of a FileLoader. 8 bytes. */
struct WantedFile {
    gw::GWResource* file;          ///< The file. The FileLoader lets go of it.
    bool failed;                   ///< It could not be read. Set by FileLoader::Step().
};
class FileLoader;

/** What a FileLoader loads, and what happens with it. Each loader has a class of its own for this. */
class CResourceLoadCallback {
public:
    /** Does nothing. */
    // EXTERN: GC471 0x0043c2c0
    CResourceLoadCallback();
    /**
     * Asks for the files of a step with FileLoader::Add(). No file at all is fine too.
     * @param loader  Gets the files.
     * @param step    Number of the step, from 0.
     */
    virtual void Ask(FileLoader* loader, int step) = 0;
    /**
     * Uses the files of a step. Each has been loaded or has failed, see FileLoader::Failed().
     * @param loader  Has the files, for the last time.
     * @param step    Number of the step, from 0.
     * @return True if there is another step.
     */
    virtual bool Take(FileLoader* loader, int step) = 0;
};

/**
 * Loads files in steps, each waiting for the one before. 32 bytes.
 *
 * The owner calls Step() once per frame until it returns 2. The original name is not known, because this base has
 * no RTTI.
 */
class FileLoader {
public:
    /** Makes a loader at the start of step 0. */
    FileLoader();
    /** Lets go of all files, also of those that are still being read. */
    ~FileLoader();
    /** Lets go of all files and goes back to the start of step 0. */
    void Clear();
    /**
     * Goes on with the loading. Call it once per frame.
     *
     * The first call asks for the files of step 0. Later calls look whether all of them are finished, and then let
     * `callback` use them. The files of the last step stay in memory until Clear() or the destructor.
     * @param callback  Says what to load. The same in every call.
     * @return 1 while it works, 2 when everything is loaded. A file that failed does not stop it.
     * @callers Avatar::Load(), CLoaderCommonTexture::Done(), CLoaderCommonEffect::Done(), CLoaderSkin::Done(),
     *          CLoaderStage::Done(), CLoaderNavigatorTexture::Done(), CLoaderSpeechBalloonTexture::Done()
     */
    int Step(CResourceLoadCallback* callback);
    /**
     * Adds a file to the running step and starts reading it.
     * @param file  From now on the loader's own.
     * @callers Avatar::AskFirst(), LoadedModel::AskTextures() and every `Ask` of the classes below
     */
    void Add(gw::GWResource* file);
    /**
     * Whether a file of the running step could not be read. Only right inside CResourceLoadCallback::Take().
     * @param index  Number of the file, in the order of Add(), from 0.
     * @return True for a failed file. False for a loaded one and for a number without a file.
     * @callers The `Take` of CLoaderCommonTexture, CLoaderSkin and CLoaderNavigatorTexture
     */
    bool Failed(int index);

    int state;                     ///< +00 0 has to ask for files, 1 waits for them, 2 finished.
    std::vector<WantedFile> files; ///< +04 Files of the running step.
    int step;                      ///< +1C Number of the running step, from 0.
};

/**
 * Loads the pictures of the hit effects: textures 11 to 13 of CTuneGameManager.
 *
 * Step 0 asks for `img_big11.png` to `img_big13.png` in `data/effect/game`, in double size. Step 1 takes the small
 * `img11.png` to `img13.png` for those that are missing. Outside Japan the names with 13 end in `_eng`.
 */
class CLoaderCommonTexture : public FileLoader {
public:
    /** The files of CLoaderCommonTexture. */
    class CMyResourceLoadCallback : public CResourceLoadCallback {
    public:
        /**
         * Keeps the destination.
         * @param newTextures  Texture 0 of the song. 11 to 13 are filled.
         */
        CMyResourceLoadCallback(Texture* newTextures) throw();
        /**
         * Asks for the large pictures, or for the small ones in place of missing ones.
         * @param loader  Gets the files.
         * @param step    0 large, 1 small.
         */
        virtual void Ask(FileLoader* loader, int step);
        /**
         * Notes in step 0 which large pictures are missing.
         * @param loader  Has the files.
         * @param step    Number of the step.
         * @return True after step 0.
         */
        virtual bool Take(FileLoader* loader, int step);

        Texture* textures;         ///< +04 Texture 0 of the song. The numbers in the file names are indexes in here.
        bool missing[3];           ///< +08 The large version of picture 11, 12 or 13 is missing. Set after step 0.
    };
    /**
     * Makes the loader. Done() does the work.
     * @param textures  CTuneGameManager::textures.
     * @callers CTuneGameManager::LoadTextures()
     */
    CLoaderCommonTexture(Texture* textures);
    /** Goes on loading, once per frame. True when all is there. */
    bool Done();

    CMyResourceLoadCallback callback;                  ///< +20 Which files, and where they go.
};

/**
 * Loads the animations of the hit effects: `uvdata.dat`, `efcdata.dat` and `effect.dat` in `data/effect/game`.
 *
 * One step without fallback. A missing file is not reported.
 */
class CLoaderCommonEffect : public FileLoader {
public:
    /** The files of CLoaderCommonEffect. */
    class CMyResourceLoadCallback : public CResourceLoadCallback {
    public:
        /**
         * Keeps the destinations.
         * @param newTextures  Texture 0 of the song, for the pages.
         * @param newPages     Page 0 of the song.
         * @param newData      Two pointers for the animations.
         */
        CMyResourceLoadCallback(Texture* newTextures, SpritePage* newPages, char** newData) throw();
        /**
         * Asks for the three files.
         * @param loader  Gets the files.
         * @param step    Always 0.
         */
        virtual void Ask(FileLoader* loader, int step);
        /**
         * Has nothing to do.
         * @param loader  Not used.
         * @param step    Always 0.
         * @return Always false: there is only one step.
         */
        virtual bool Take(FileLoader* loader, int step);

        Texture* textures;         ///< +04 Texture of image number 0 in `uvdata.dat`.
        SpritePage* pages;         ///< +08 First page that `uvdata.dat` fills.
        char** data;               ///< +0C Copies of the animations: 0 `efcdata.dat`, 1 `effect.dat`.
    };
    /**
     * Makes the loader. Done() does the work.
     * @param textures  CTuneGameManager::textures.
     * @param pages     CTuneGameManager::pages.
     * @param data      CTuneGameManager::spriteData. That class frees the copies.
     * @callers CTuneGameManager::LoadBoost()
     */
    CLoaderCommonEffect(Texture* textures, SpritePage* pages, char** data);
    /** Goes on loading, once per frame. True when all is there. */
    bool Done();

    CMyResourceLoadCallback callback;                  ///< +20 Which files, and where they go.
};

/**
 * Loads the pictures of a note skin: textures and pages from 15 on.
 *
 * 1. Step 0: `common_big.png` and `common2_big.png` in `data/skin/common`, in double size, for the textures 15 and
 *    16, and `img.dat` of the skin from its picture 2 on, for the textures from 17 on.
 * 2. Step 1: `common.png` and `common2.png` in place of missing ones.
 * 3. Step 2: `uv.dat` of the skin, for the pages.
 */
class CLoaderSkin : public FileLoader {
public:
    /** The files of CLoaderSkin. */
    class CMyResourceLoadCallback : public CResourceLoadCallback {
    public:
        /**
         * Keeps the destinations.
         * @param newTextures  Texture 0 of the song.
         * @param newPages     Page 0 of the song.
         * @param newSkin      Skin id. Must be in the list, or Ask() crashes.
         */
        CMyResourceLoadCallback(Texture* newTextures, SpritePage* newPages, int newSkin) throw();
        /**
         * Asks for the files of a step.
         * @param loader  Gets the files.
         * @param step    0 to 2, see CLoaderSkin.
         * @quirk Step 2 looks whether the skin's `img.dat` was missing, and then does nothing about it.
         */
        virtual void Ask(FileLoader* loader, int step);
        /**
         * Notes in step 0 what is missing.
         * @param loader  Has the files.
         * @param step    Number of the step.
         * @return True after the steps 0 and 1.
         */
        virtual bool Take(FileLoader* loader, int step);

        int skin;                  ///< +04 Skin id, see SkinData.
        bool missing[3];           ///< +08 Missing after step 0: 0 `common_big.png`, 1 `common2_big.png`, 2 `img.dat`.
        Texture* textures;         ///< +0C Texture 0 of the song. The skin begins at 15.
        SpritePage* pages;         ///< +10 Page 0 of the song. The skin begins at 15.
    };
    /**
     * Makes the loader. Done() does the work.
     * @param textures  CTuneGameManager::textures.
     * @param pages     CTuneGameManager::pages.
     * @param skin      Skin id. The caller has replaced 0 by the song's own skin.
     * @callers CTuneGameManager::LoadSkin()
     */
    CLoaderSkin(Texture* textures, SpritePage* pages, int skin);
    /** Goes on loading, once per frame. True when all is there. */
    bool Done();

    CMyResourceLoadCallback callback;                  ///< +20 Which files, and where they go.
};

/**
 * Loads a chart and the models of its scenery.
 *
 * Step 0 loads `<name>.dat`, `<name>_ext.dat` and `<name>_clip.dat` from `data/stage` and gives them to
 * StageData::Load(). The last two may be missing. The chart names its models, which are step 1. The motions come
 * later, in StageData::Prepare().
 */
class CLoaderStage : public FileLoader {
public:
    /** The files of CLoaderStage. */
    class CMyResourceLoadCallback : public CResourceLoadCallback {
    public:
        /**
         * Keeps the destination. Leaves the three files unset until Ask().
         * @param newStage  Gets the chart.
         * @param newName   Name of the chart. Not copied.
         */
        CMyResourceLoadCallback(StageData* newStage, const char* newName) throw();
        /**
         * Asks for the chart, then for the models that are not in the store Models() yet.
         * @param loader  Gets the files.
         * @param step    0 chart, 1 models.
         */
        virtual void Ask(FileLoader* loader, int step);
        /**
         * Reads the chart in step 0.
         *
         * The original has no check: a missing chart crashes it, and one that is cut short is read past its end. Our
         * program ends with a message instead.
         * @param loader  Not used.
         * @param step    Number of the step.
         * @return True after step 0.
         */
        virtual bool Take(FileLoader* loader, int step);

        gw::GWResource* chart;     ///< +04 `<name>.dat`. The loader owns all three, so they are gone after step 0.
        gw::GWResource* extra;     ///< +08 `<name>_ext.dat`: second lane, cuts, values of props.
        gw::GWResource* clip;      ///< +0C `<name>_clip.dat`: what is visible when.
        StageData* stage;          ///< +10 The chart to fill.
        const char* name;          ///< +14 Name of the chart. Only the first call of Done() reads it.
    };
    /**
     * Makes the loader. Done() does the work.
     * @param stage  Gets the chart.
     * @param name   Name of the chart, SongData::chart. Has to exist until Done() was called once.
     * @callers CTuneGameManager::LoadStage()
     */
    CLoaderStage(StageData* stage, const char* name);
    /** Goes on loading, once per frame. True when all is there. */
    bool Done();

    CMyResourceLoadCallback callback;                  ///< +20 Which files, and where they go.
};

/**
 * Loads the pictures of a navigator: `base.dds` and, if there is one, `face.dds`.
 *
 * The folder is `data/2d_boost/navigator/<number>_<key>`. The number is the id plus 1, with three digits.
 */
class CLoaderNavigatorTexture : public FileLoader {
public:
    /** The files of CLoaderNavigatorTexture. */
    class CMyResourceLoadCallback : public CResourceLoadCallback {
    public:
        /**
         * Keeps the destination.
         * @param newTextures   Two textures: body and face.
         * @param newNavigator  Navigator id. Must be in the list, or Ask() crashes.
         */
        CMyResourceLoadCallback(Texture* newTextures, int newNavigator) throw();
        /**
         * Asks for the body, and for the face if NavigatorData::hasFace is set.
         * @param loader  Gets the files.
         * @param step    Always 0.
         */
        virtual void Ask(FileLoader* loader, int step);
        /**
         * Notes what is missing.
         * @param loader  Has the files.
         * @param step    Always 0.
         * @return Always false: there is only one step.
         */
        virtual bool Take(FileLoader* loader, int step);

        Texture* textures;         ///< +04 0 body, 1 face: a sheet of eyes and mouths.
        int navigator;             ///< +08 Navigator id, see NavigatorData.
        int count;                 ///< +0C Files asked for, 1 or 2.
        bool missing[2];           ///< +10 The body or the face could not be read. Nothing reads it.
    };
    /**
     * Makes the loader. Done() does the work.
     * @param textures   Two textures: body and face.
     * @param navigator  Navigator id.
     * @callers NavigatorWindow::Load()
     */
    CLoaderNavigatorTexture(Texture* textures, int navigator);
    /** Goes on loading, once per frame. True when all is there. NavigatorWindow ignores the answer. */
    bool Done();

    CMyResourceLoadCallback callback;                  ///< +20 Which files, and where they go.
};

/** Loads the navigator's speech balloon, `data/2d_boost/menu/balloon.dds`. Once, at the start of the program. */
class CLoaderSpeechBalloonTexture : public FileLoader {
public:
    /** The file of CLoaderSpeechBalloonTexture. */
    class CMyResourceLoadCallback : public CResourceLoadCallback {
    public:
        /**
         * Keeps the destination.
         * @param newTexture  Gets the picture.
         */
        CMyResourceLoadCallback(Texture* newTexture) throw();
        /**
         * Asks for the picture.
         * @param loader  Gets the file.
         * @param step    Always 0.
         */
        virtual void Ask(FileLoader* loader, int step);
        /**
         * Has nothing to do.
         * @param loader  Not used.
         * @param step    Always 0.
         * @return Always false: there is only one step.
         */
        virtual bool Take(FileLoader* loader, int step);

        Texture* texture;          ///< +04 Gets the picture.
    };
    /**
     * Makes the loader. Done() does the work.
     * @param texture  Gets the picture.
     * @callers NavigatorWindow::LoadBalloon()
     */
    CLoaderSpeechBalloonTexture(Texture* texture);
    /** Goes on loading, once per frame. True when it is there. */
    bool Done();

    CMyResourceLoadCallback callback;                  ///< +20 Which file, and where it goes.
};

// ---- Small pictures of things a player can own

/**
 * A small picture of an avatar, item, skin, title, message, tap sound or navigator.
 *
 * MakeItemPictures() makes one for every row of the lists. The file is only read when ItemTexture() asks for it.
 */
struct ItemPicture {
    /** Makes an entry without a file. */
    ItemPicture();
    /** Lets go of the file, and so of the texture. */
    ~ItemPicture();

    ResourceBoostTexture* file;    ///< The picture file. Opened from the start.
    bool requested;                ///< ItemTexture() has started loading it.
};
/** Pictures of one list, by id. */
typedef std::map<int, ItemPicture*> ItemPictures;

/**
 * The picture of a thing. Loads it the first time it is asked for, so ask again each frame.
 *
 * Several kinds use the same file. DrawItem() cuts a different part out for each: large and small icon.
 *
 * | Kind | List | Folder in `data/2d_boost` |
 * |---|---|---|
 * | 0, 1, 2 | Avatars | `avatar` |
 * | 3, 4 | Items | `item` |
 * | 5, 6 | Skins | `skin` |
 * | 7 | Titles | `title` |
 * | 8 | Messages | `message` |
 * | 9, 10 | Tap sounds | `se` |
 * | 11, 12 | Navigators | `navigator` |
 *
 * @param id    Id in its list.
 * @param kind  0 to 12, see above.
 * @return The texture, not for the caller to release. NULL until it is loaded, and always for an unknown id or kind.
 * @callers DrawItem(), SignSet::Load()
 * @quirk A picture whose file is missing stays NULL for ever. SignSet::Load() waits for the pictures of the
 *        player's title and item without a limit, so such a song never starts.
 */
IDirect3DTexture9* ItemTexture(unsigned id, int kind);
/** Whether no picture is still being loaded. Pictures nobody has asked for do not count. */
bool ItemPicturesLoaded();
/** Deletes all pictures and their textures. Called by ReloadItemPictures() and at the end of the program. */
void DropItemPictures();
/**
 * Names the picture file of every row in the lists. Reads none of them. The lists must be loaded.
 *
 * Outside Japan the files of titles and messages have an ending of their own, TitleData::text08.
 */
void MakeItemPictures();
/**
 * Starts over with a fresh set of pictures, once nothing is loading.
 *
 * Runs at the start of every song and every turn of the attract loop, which frees what the menus have loaded. Both
 * callers know it as `CheckDevice()`, but it does nothing about a lost device. Neither looks at the result.
 * @return True if it has done so. False while a picture is loading: nothing has changed then.
 * @callers CTuneGameManager::Start()
 */
bool ReloadItemPictures();
