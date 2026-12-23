/**
 * @file
 * Background loading: what happens to a file of each kind, and the loaders that ask for several.
 *
 * The classes are described in `resource.h`, the functions that open a file in `loaders.h`. The bodies of Texture's
 * constructor and destructor are here too, because the original has them next to LoadedTexture.
 */
#include <windows.h>
#include <stdio.h>
#include <stdexcept>
#include "loaders.h"
#include "params.h"
#include "avatar.h"

int PeekInt(const char* data, int at);
int PeekShort(const char* data, int at);
#ifdef PORT_FILES
/**
 * Ends our program with a message about a damaged chart. In `port/flow/files.cpp`.
 * @param name  Path of the chart file.
 */
void ChartCutShort(const char* name);
#endif
extern "C" {
/**
 * Makes a texture from a picture file in memory. The picture is stretched to a power of two.
 *
 * A function of the library D3DX 9. Our program replaces it (`port/flow/screen.cpp`).
 * @param device    The device.
 * @param data      The picture file.
 * @param size      Its size in bytes.
 * @param[out] out  Gets the texture.
 * @return `D3D_OK`, or an error.
 */
// EXTERN: GC471 0x00504bd0
HRESULT __stdcall D3DXCreateTextureFromFileInMemory(IDirect3DDevice9* device, const void* data, UINT size, IDirect3DTexture9** out);
/**
 * The same with all options. The game always passes the same ones, given below.
 *
 * Our program looks only at `filter`, see `port/flow/screen.cpp`.
 * @param device       The device.
 * @param data         The picture file.
 * @param size         Its size in bytes.
 * @param width        0 takes the picture's width, rounded up to a power of two.
 * @param height       0, the same for the height.
 * @param levels       0 makes room for all smaller copies of the picture.
 * @param usage        0, nothing special.
 * @param format       `D3DFMT_UNKNOWN` takes the format of the file.
 * @param pool         `D3DPOOL_MANAGED`: survives a lost device.
 * @param filter       1 does not stretch the picture. The rest of the texture stays empty.
 * @param levelFilter  1 does not fill the smaller copies.
 * @param colorKey     0, no color becomes transparent.
 * @param info         NULL, no information about the file is wanted.
 * @param palette      NULL.
 * @param[out] out     Gets the texture.
 * @return `D3D_OK`, or an error.
 */
// EXTERN: GC471 0x00504bd6
HRESULT __stdcall D3DXCreateTextureFromFileInMemoryEx(IDirect3DDevice9* device, const void* data, UINT size, UINT width, UINT height,
    UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, DWORD filter, DWORD levelFilter, D3DCOLOR colorKey, void* info,
    PALETTEENTRY* palette, IDirect3DTexture9** out);
}

// FUNCTION: GC471 0x0057afa0
void LoadedTexture::SetHalf(bool newHalf)
{
    half = newHalf;
}

// FUNCTION: GC471 0x0057afc0
void LoadedTexture::SetFilter(int newFilter)
{
    filter = newFilter;
}

// FUNCTION: GC471 0x0057b2d0
bool LoadedTexture::Share(IDirect3DTexture9* other)
{
    Release();
    texture = other;
    shared = true;
    return true;
}

// FUNCTION: GC471 0x0057b390
Texture::~Texture()
{
    Release();
}

// FUNCTION: GC471 0x0057b3b0
Texture::Texture()
{
    shared = false;
    texture = NULL;
    unknown0C = NULL;
    unknown10 = NULL;
    unknown14 = NULL;
    unknown18 = NULL;
    Release();
}

// FUNCTION: GC471 0x0057b300
bool LoadedTexture::Create(IDirect3DDevice9* device, const void* data, unsigned size, bool scaled)
{
    Release();
    if (data != NULL) {
        if (scaled) {
            if (D3DXCreateTextureFromFileInMemory(device, data, size, &texture) != D3D_OK) {
                return false;
            }
        } else {
            if (D3DXCreateTextureFromFileInMemoryEx(device, data, size, 0, 0, 0, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, 1, 1, 0, NULL, NULL, &texture) != D3D_OK) {
                return false;
            }
        }
    } else {
        return false;
    }
    return true;
}

// FUNCTION: GC471 0x005c7980
void ResourceBoostUVDat::Into(SpritePage* newPages, Texture* newTextures)
{
    pages = newPages;
    textures = newTextures;
}

// FUNCTION: GC471 0x005c79a0
ResourceBoostUVDat::~ResourceBoostUVDat()
{
}

// FUNCTION: GC471 0x005c79d0
ResourceBoostUVDat::ResourceBoostUVDat()
{
    pages = NULL;
    textures = NULL;
}

// FUNCTION: GC471 0x005c7a10
int ResourceBoostUVDat::Loaded(const char* data, unsigned size)
{
    LoadPages(pages, 0, data, textures, 0);
    return 1;
}

// FUNCTION: GC471 0x005c7a40 ?Fill@ResourceBoostTextureExternalPointer@@QAEXPAVTexture@@@Z
void ResourceBoostTextureExternalPointer::Fill(Texture* out)
{
    if (out != NULL) {
        static_cast<LoadedTexture*>(out)->Create(GetDevice(), Data(), Size(), true);
        static_cast<LoadedTexture*>(out)->SetHalf(half);
    }
}

// FUNCTION: GC471 0x005c7a90 ?Fill@ResourceBoostTextureExternalPointer@@QAEXPAPAUIDirect3DTexture9@@@Z
void ResourceBoostTextureExternalPointer::Fill(IDirect3DTexture9** out)
{
    if (out != NULL) {
        D3DXCreateTextureFromFileInMemoryEx(GetDevice(), Data(), Size(), 0, 0, 0, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, 1, 1, 0, NULL, NULL, out);
    }
}

// FUNCTION: GC471 0x005c7ae0
int ResourceBoostTextureExternalPointer::Loaded(const char* data, unsigned size)
{
    LockGuard guard(&textureLock);
    for (unsigned i = 0; i < directs.size(); i++) {
        Fill(directs[i]);
    }
    directs.clear();
    for (unsigned i = 0; i < textures.size(); i++) {
        Fill(textures[i]);
    }
    textures.clear();
    return 1;
}

// FUNCTION: GC471 0x005c7be0 ??1ResourceBoostTextureExternalPointer@@UAE@XZ
ResourceBoostTextureExternalPointer::~ResourceBoostTextureExternalPointer()
{
}

// FUNCTION: GC471 0x005c7c20 ?Into@ResourceBoostTextureExternalPointer@@QAEXPAVTexture@@_N@Z
void ResourceBoostTextureExternalPointer::Into(Texture* newTexture, bool newHalf)
{
    LockGuard guard(&textureLock);
    direct = NULL;
    texture = newTexture;
    half = newHalf;
    if (Waiting() == 0) {
        Fill(newTexture);
    } else {
        textures.push_back(newTexture);
    }
}

// FUNCTION: GC471 0x005c7cd0 ?Into@ResourceBoostTextureExternalPointer@@QAEXPAPAUIDirect3DTexture9@@@Z
void ResourceBoostTextureExternalPointer::Into(IDirect3DTexture9** newDirect)
{
    LockGuard guard(&textureLock);
    direct = newDirect;
    texture = NULL;
    if (Waiting() == 0) {
        Fill(newDirect);
    } else {
        directs.push_back(newDirect);
    }
}

// FUNCTION: GC471 0x005c7d70
ResourceBoostTextureExternalPointer::ResourceBoostTextureExternalPointer() : direct(NULL)
{
}

// FUNCTION: GC471 0x005c7e00
void ResourceBoostTextureDat::Into(Texture* newTextures, int newFirst, bool newHalf)
{
    textures = newTextures;
    first = newFirst;
    half = newHalf;
}

// FUNCTION: GC471 0x005c7e30
ResourceBoostTextureDat::~ResourceBoostTextureDat()
{
}

// FUNCTION: GC471 0x005c7e60
ResourceBoostTextureDat::ResourceBoostTextureDat()
{
    textures = NULL;
}

// FUNCTION: GC471 0x005c7ea0
int ResourceBoostTextureDat::Loaded(const char* data, unsigned size)
{
    int at = 0;
    int count = PeekShort(data, at + 4);
    at += 6;
    for (int i = first; i < count; i++) {
        int start = PeekInt(data, at + i * 4);
        int length = PeekInt(data, at + i * 4 + 4) - start;
        static_cast<LoadedTexture*>(&textures[i])->Create(GetDevice(), data + start, length, true);
        static_cast<LoadedTexture*>(&textures[i])->SetHalf(half);
    }
    return 1;
}

// FUNCTION: GC471 0x005c7f70
IDirect3DTexture9* ResourceBoostTexture::Get(float* newWidth, float* newHeight)
{
    if (newWidth != NULL) {
        *newWidth = width;
    }
    if (newHeight != NULL) {
        *newHeight = height;
    }
    return texture;
}

// FUNCTION: GC471 0x005c7fb0
int ResourceBoostTexture::Loaded(const char* data, unsigned size)
{
    D3DXCreateTextureFromFileInMemory(GetDevice(), data, size, &texture);
    D3DSURFACE_DESC desc;
    texture->GetLevelDesc(0, &desc);
    width = (float)desc.Width;
    height = (float)desc.Height;
    return 1;
}

// FUNCTION: GC471 0x005c8030
ResourceBoostTexture::~ResourceBoostTexture()
{
    if (texture != NULL) {
        texture->Release();
    }
}

// FUNCTION: GC471 0x005c80b0
ResourceBoostTexture::ResourceBoostTexture()
{
    texture = NULL;
    width = 0.0f;
    height = 0.0f;
}

// FUNCTION: GC471 0x005c8100
void ResourceBoostStageModelData::Into(ModelName* newPlace)
{
    place = newPlace;
}

// FUNCTION: GC471 0x005c8120
ResourceBoostStageModelData::~ResourceBoostStageModelData()
{
}

// FUNCTION: GC471 0x005c8150
ResourceBoostStageModelData::ResourceBoostStageModelData()
{
    place = NULL;
}

// FUNCTION: GC471 0x005c8190
int ResourceBoostStageModelData::Loaded(const char* data, unsigned size)
{
    place->model = Models()->AddModel(Name(), data);
    return 1;
}

// FUNCTION: GC471 0x005c81d0
void ResourceBoostModelUVList::Into(SpritePage* newPage)
{
    page = newPage;
}

// FUNCTION: GC471 0x005c81f0
ResourceBoostModelUVList::~ResourceBoostModelUVList()
{
}

// FUNCTION: GC471 0x005c8220
ResourceBoostModelUVList::ResourceBoostModelUVList()
{
    page = NULL;
}

// FUNCTION: GC471 0x005c8260
int ResourceBoostModelUVList::Loaded(const char* data, unsigned size)
{
    page->Load(data, 0);
    return 1;
}

// FUNCTION: GC471 0x005c82f0
void ResourceBoostModelTexture::Into(Texture* newTexture, int newLook, int newFull)
{
    texture = newTexture;
    look = newLook;
    full = newFull;
}

// FUNCTION: GC471 0x005c8320
ResourceBoostModelTexture::~ResourceBoostModelTexture()
{
}

// FUNCTION: GC471 0x005c8350
ResourceBoostModelTexture::ResourceBoostModelTexture()
{
    texture = NULL;
    look = 0;
}

// FUNCTION: GC471 0x005c8290
int ResourceBoostModelTexture::Loaded(const char* data, unsigned size)
{
    static_cast<LoadedTexture*>(texture)->Create(GetDevice(), data, size, (unsigned char)(int)!full);
    if (look & 0x10) {
        static_cast<LoadedTexture*>(texture)->SetFilter(0);
    }
    return 1;
}

// FUNCTION: GC471 0x005c8390
void ResourceBoostModelScene::Into(Motion* newMotion, ModelPose* newPose)
{
    motion = newMotion;
    pose = newPose;
}

// FUNCTION: GC471 0x005c83b0
ResourceBoostModelScene::~ResourceBoostModelScene()
{
}

// FUNCTION: GC471 0x005c83e0
ResourceBoostModelScene::ResourceBoostModelScene()
{
    motion = NULL;
    pose = NULL;
}

// FUNCTION: GC471 0x005c8420
int ResourceBoostModelScene::Loaded(const char* data, unsigned size)
{
    motion->Parse(data);
    pose->SetMotion(motion);
    pose->Update(0.0f);
    pose->Skin(0);
    return 1;
}

// FUNCTION: GC471 0x005c8480
void ResourceBoostModelEffect::Into(Sprite* newSprite)
{
    sprite = newSprite;
}

// FUNCTION: GC471 0x005c84a0
ResourceBoostModelEffect::~ResourceBoostModelEffect()
{
}

// FUNCTION: GC471 0x005c84d0
ResourceBoostModelEffect::ResourceBoostModelEffect()
{
    sprite = NULL;
}

// FUNCTION: GC471 0x005c8510
int ResourceBoostModelEffect::Loaded(const char* data, unsigned size)
{
    sprite->data = new char[size];
    memcpy((void*)sprite->data, data, size);
    return 1;
}

// FUNCTION: GC471 0x005c8560
void ResourceBoostModelData::Into(Model* newModel, ModelPose* newPose)
{
    pose = newPose;
    model = newModel;
}

// FUNCTION: GC471 0x005c8580
ResourceBoostModelData::~ResourceBoostModelData()
{
}

// FUNCTION: GC471 0x005c85b0
ResourceBoostModelData::ResourceBoostModelData()
{
    model = NULL;
    pose = NULL;
}

// FUNCTION: GC471 0x005c85f0
int ResourceBoostModelData::Loaded(const char* data, unsigned size)
{
    model->Parse(data);
    pose->SetModel(model);
    return 1;
}

// FUNCTION: GC471 0x005c8630
void ResourceBoostEffect::Into(char** newData)
{
    data = newData;
}

// FUNCTION: GC471 0x005c8650
ResourceBoostEffect::~ResourceBoostEffect()
{
}

// FUNCTION: GC471 0x005c8680
ResourceBoostEffect::ResourceBoostEffect()
{
    this->data = NULL;
}

// FUNCTION: GC471 0x005c86c0
int ResourceBoostEffect::Loaded(const char* data, unsigned size)
{
    *this->data = new char[size];
    memcpy(*this->data, data, size);
    return 1;
}

// FUNCTION: GC471 0x0040c890 ?OpenTexture@@YAPAVGWResource@gw@@PBDPAVTexture@@_N@Z
gw::GWResource* OpenTexture(const char* path, Texture* texture, bool half)
{
    ResourceBoostTextureExternalPointer* file = OpenResource<ResourceBoostTextureExternalPointer>(path, NULL, NULL, 0);
    file->Into(texture, half);
    return file;
}

// FUNCTION: GC471 0x0043c1d0 ?OpenTexture@@YAPAVGWResource@gw@@PBDPAPAUIDirect3DTexture9@@@Z
gw::GWResource* OpenTexture(const char* path, IDirect3DTexture9** texture)
{
    ResourceBoostTextureExternalPointer* file = OpenResource<ResourceBoostTextureExternalPointer>(path, NULL, NULL, 0);
    file->Into(texture);
    return file;
}

// FUNCTION: GC471 0x00441650
gw::GWResource* OpenTextures(const char* path, Texture* textures, int first, bool half)
{
    ResourceBoostTextureDat* file = OpenResource<ResourceBoostTextureDat>(path, NULL, NULL, 0);
    file->Into(textures, first, half);
    return file;
}

// FUNCTION: GC471 0x004414c0
gw::GWResource* OpenPages(const char* path, SpritePage* pages, Texture* textures)
{
    ResourceBoostUVDat* file = OpenResource<ResourceBoostUVDat>(path, NULL, NULL, 0);
    file->Into(pages, textures);
    return file;
}

// FUNCTION: GC471 0x00441490
gw::GWResource* OpenEffect(const char* path, char** data)
{
    ResourceBoostEffect* file = OpenResource<ResourceBoostEffect>(path, NULL, NULL, 0);
    file->Into(data);
    return file;
}

// FUNCTION: GC471 0x00441740
gw::GWResource* OpenStageModel(const char* path, ModelName* place)
{
    ResourceBoostStageModelData* file = OpenResource<ResourceBoostStageModelData>(path, NULL, NULL, 1);
    file->Into(place);
    return file;
}

// FUNCTION: GC471 0x0043c2e0
gw::GWResource* OpenModel(const char* path, Model* model, ModelPose* pose)
{
    ResourceBoostModelData* file = OpenResource<ResourceBoostModelData>(path, NULL, NULL, 1);
    file->Into(model, pose);
    return file;
}

// FUNCTION: GC471 0x0043c310
gw::GWResource* OpenModelScene(const char* path, Motion* motion, ModelPose* pose)
{
    ResourceBoostModelScene* file = OpenResource<ResourceBoostModelScene>(path, NULL, NULL, 1);
    file->Into(motion, pose);
    return file;
}

// FUNCTION: GC471 0x0043c340
gw::GWResource* OpenModelTexture(const char* path, Texture* texture, int look, int full)
{
    ResourceBoostModelTexture* file = OpenResource<ResourceBoostModelTexture>(path, NULL, NULL, 1);
    file->Into(texture, look, full);
    return file;
}

// FUNCTION: GC471 0x0043c380
gw::GWResource* OpenModelPages(const char* path, SpritePage* page)
{
    ResourceBoostModelUVList* file = OpenResource<ResourceBoostModelUVList>(path, NULL, NULL, 1);
    file->Into(page);
    return file;
}

// FUNCTION: GC471 0x0043c3b0
gw::GWResource* OpenModelEffect(const char* path, Sprite* sprite)
{
    ResourceBoostModelEffect* file = OpenResource<ResourceBoostModelEffect>(path, NULL, NULL, 1);
    file->Into(sprite);
    return file;
}

// FUNCTION: GC471 0x005dce60
bool LoadedModel::AskTextures(FileLoader* loader)
{
    char path[260];
    for (int i = 0; i < groupCount; i++) {
        MeshGroup* group = &groups[i];
        for (int j = 0; j < group->textureCount; j++) {
            sprintf_s(path, 260, "data/model/%s.png", group->textureNames[j]);
            loader->Add(OpenTexture(path, &group->textures[j]));
        }
    }
    return true;
}

// FUNCTION: GC471 0x0065bac0
FileLoader::FileLoader() : state(0), step(0)
{
}

// FUNCTION: GC471 0x0065ba90
void FileLoader::Add(gw::GWResource* file)
{
    WantedFile wanted = {file, false};
    files.push_back(wanted);
    file->Request();
}

// FUNCTION: GC471 0x0065ba00
bool FileLoader::Failed(int index)
{
    bool failed = false;
    try {
        failed = files.at(index).failed;
    } catch (const std::out_of_range& error) {
    }
    return failed;
}

// FUNCTION: GC471 0x0065b950
FileLoader::~FileLoader()
{
    for (std::vector<WantedFile>::iterator it = files.begin(); it != files.end(); ++it) {
        (*it).file->Unknown();
    }
}

// FUNCTION: GC471 0x0065b780
void FileLoader::Clear()
{
    for (std::vector<WantedFile>::iterator it = files.begin(); it != files.end(); ++it) {
        (*it).file->Unknown();
    }
    files.clear();
    state = 0;
    step = 0;
}

// FUNCTION: GC471 0x0065b800
int FileLoader::Step(CResourceLoadCallback* callback)
{
    switch (state) {
    case 0:
        callback->Ask(this, step);
        state = 1;
        break;
    case 1: {
        state = 2;
        int i = 0;
        for (std::vector<WantedFile>::iterator it = files.begin(); it != files.end(); ++it, i++) {
            if (!(*it).file->IsLoaded()) {
                state = 1;
            } else if ((*it).file->Waiting() != 0) {
                (*it).failed = true;
            }
        }
        if (state == 2) {
            if (callback->Take(this, step)) {
                int next = step + 1;
                Clear();
                step = next;
                return 1;
            } else {
                return 2;
            }
        }
        break;
    }
    }
    return state;
}

// FUNCTION: GC471 0x005c8a00
bool CLoaderCommonEffect::CMyResourceLoadCallback::Take(FileLoader* loader, int step)
{
    return false;
}

// FUNCTION: GC471 0x005c8a10
CLoaderCommonEffect::CMyResourceLoadCallback::CMyResourceLoadCallback(Texture* newTextures, SpritePage* newPages, char** newData) throw()
{
    textures = newTextures;
    pages = newPages;
    data = newData;
}

// FUNCTION: GC471 0x005c8a50
bool CLoaderCommonEffect::Done()
{
    return Step(&callback) == 2;
}

// FUNCTION: GC471 0x005c8a80
void CLoaderCommonEffect::CMyResourceLoadCallback::Ask(FileLoader* loader, int step)
{
    loader->Add(OpenPages("data/effect/game/uvdata.dat", pages, textures));
    loader->Add(OpenEffect("data/effect/game/efcdata.dat", &data[0]));
    loader->Add(OpenEffect("data/effect/game/effect.dat", &data[1]));
}

// FUNCTION: GC471 0x005c8af0
CLoaderCommonEffect::CLoaderCommonEffect(Texture* textures, SpritePage* pages, char** data) : callback(textures, pages, data)
{
}

// FUNCTION: GC471 0x005c8f50
void ClearModelBatches()
{
    for (unsigned i = 0; i < 4; i++) {
        ModelBatch* batch = &modelRenderer->batches[i];
        batch->vertices = NULL;
        batch->indices = NULL;
    }
}

// FUNCTION: GC471 0x005c8710
bool CLoaderSpeechBalloonTexture::CMyResourceLoadCallback::Take(FileLoader* loader, int step)
{
    return false;
}

// FUNCTION: GC471 0x005c8720
CLoaderSpeechBalloonTexture::CMyResourceLoadCallback::CMyResourceLoadCallback(Texture* newTexture) throw()
{
    texture = newTexture;
}

// FUNCTION: GC471 0x005c8750
CLoaderNavigatorTexture::CMyResourceLoadCallback::CMyResourceLoadCallback(Texture* newTextures, int newNavigator) throw()
{
    textures = newTextures;
    navigator = newNavigator;
    count = 0;
}

// FUNCTION: GC471 0x005c8790
bool CLoaderSpeechBalloonTexture::Done()
{
    return Step(&callback) == 2;
}

// FUNCTION: GC471 0x005c87c0
bool CLoaderNavigatorTexture::Done()
{
    return Step(&callback) == 2;
}

// FUNCTION: GC471 0x005c87f0
CLoaderSpeechBalloonTexture::CLoaderSpeechBalloonTexture(Texture* texture) : callback(texture)
{
}

// FUNCTION: GC471 0x005c8820
bool CLoaderNavigatorTexture::CMyResourceLoadCallback::Take(FileLoader* loader, int step)
{
    for (int i = 0; i < count; i++) {
        missing[i] = loader->Failed(i);
    }
    return false;
}

// FUNCTION: GC471 0x005c8870
CLoaderNavigatorTexture::CLoaderNavigatorTexture(Texture* textures, int navigator) : callback(textures, navigator)
{
}

// FUNCTION: GC471 0x005c88a0
void CLoaderSpeechBalloonTexture::CMyResourceLoadCallback::Ask(FileLoader* loader, int step)
{
    loader->Add(OpenTexture("data/2d_boost/menu/balloon.dds", texture, false));
}

// FUNCTION: GC471 0x005c88d0
void CLoaderNavigatorTexture::CMyResourceLoadCallback::Ask(FileLoader* loader, int step)
{
    NavigatorData* info = Avatars()->Navigator(navigator);
    char path[260];
    _snprintf_s(path, 260, _TRUNCATE, "%s/%03d_%s/base.dds", "data/2d_boost/navigator", info->id + 1, info->key);
    loader->Add(OpenTexture(path, &textures[0], false));
    count++;
    if (info->hasFace) {
        _snprintf_s(path, 260, _TRUNCATE, "%s/%03d_%s/face.dds", "data/2d_boost/navigator", info->id + 1, info->key);
        loader->Add(OpenTexture(path, &textures[1], false));
        count++;
    }
}

// FUNCTION: GC471 0x0063e450
CLoaderStage::CMyResourceLoadCallback::CMyResourceLoadCallback(StageData* newStage, const char* newName) throw()
{
    stage = newStage;
    name = newName;
}

// FUNCTION: GC471 0x0063e490
bool CLoaderStage::Done()
{
    return Step(&callback) == 2;
}

// FUNCTION: GC471 0x0063e4c0
void CLoaderStage::CMyResourceLoadCallback::Ask(FileLoader* loader, int step)
{
    char path[260];
    switch (step) {
    case 0:
        sprintf_s(path, 260, "data/stage/%s.dat", name);
        chart = OpenResource<gw::GWResource>(path, NULL, NULL, 0);
        loader->Add(chart);
        sprintf_s(path, 260, "data/stage/%s_ext.dat", name);
        extra = OpenResource<gw::GWResource>(path, NULL, NULL, 0);
        loader->Add(extra);
        sprintf_s(path, 260, "data/stage/%s_clip.dat", name);
        clip = OpenResource<gw::GWResource>(path, NULL, NULL, 0);
        loader->Add(clip);
        break;
    case 1: {
        int count = stage->modelCount;
        for (int i = 0; i < count; i++) {
            ModelName* placeNo = &stage->models[i];
            char file[260];
            sprintf_s(file, 260, "data/model/%s.tumo", placeNo->name);
            placeNo->model = Models()->FindModel(file);
            if (placeNo->model == NULL) {
                loader->Add(OpenStageModel(file, placeNo));
            }
        }
        break;
    }
    }
}

// FUNCTION: GC471 0x0063e6e0
CLoaderStage::CLoaderStage(StageData* stage, const char* name) : callback(stage, name)
{
}

// FUNCTION: GC471 0x0063e710
bool CLoaderStage::CMyResourceLoadCallback::Take(FileLoader* loader, int step)
{
    switch (step) {
    case 0:
#ifdef PORT_FILES                  // the original always says that it worked
        if (!stage->Load(chart->Data(), chart->Size(), extra->Data(), extra->Size(), clip->Data(), clip->Size()))
            ChartCutShort(chart->Name());
        return true;
#endif
        stage->Load(chart->Data(), chart->Size(), extra->Data(), extra->Size(), clip->Data(), clip->Size());
        return true;
    }
    return false;
}

// FUNCTION: GC471 0x0063e790
CLoaderSkin::CMyResourceLoadCallback::CMyResourceLoadCallback(Texture* newTextures, SpritePage* newPages, int newSkin) throw()
{
    skin = newSkin;
    textures = newTextures;
    pages = newPages;
}

// FUNCTION: GC471 0x0063e7d0
bool CLoaderSkin::Done()
{
    return Step(&callback) == 2;
}

// FUNCTION: GC471 0x0063e800
bool CLoaderSkin::CMyResourceLoadCallback::Take(FileLoader* loader, int step)
{
    switch (step) {
    case 0:
        for (int i = 0; i < 3; i++) {
            missing[i] = loader->Failed(i);
        }
        return true;
    case 1:
        return true;
    }
    return false;
}

// FUNCTION: GC471 0x0063e860
CLoaderSkin::CLoaderSkin(Texture* textures, SpritePage* pages, int skin) : callback(textures, pages, skin)
{
}

// FUNCTION: GC471 0x0063e890
void CLoaderSkin::CMyResourceLoadCallback::Ask(FileLoader* loader, int step)
{
    SkinData* infoInfo = Avatars()->Skin(skin);
    char* folder = infoInfo->text0C;
    char path[260];
    switch (step) {
    case 0:
        loader->Add(OpenTexture("data/skin/common/common_big.png", &textures[15], true));
        loader->Add(OpenTexture("data/skin/common/common2_big.png", &textures[16], true));
        sprintf_s(path, 260, "data/skin/%s/%s", folder, "img.dat");
        loader->Add(OpenTextures(path, &textures[15], 2, false));
        break;
    case 1:
        if (missing[0]) {
            loader->Add(OpenTexture("data/skin/common/common.png", &textures[15], false));
        }
        if (missing[1]) {
            loader->Add(OpenTexture("data/skin/common/common2.png", &textures[16], false));
        }
        break;
    case 2:
        if (missing[2]) {
        }
        sprintf_s(path, 260, "data/skin/%s/%s", folder, "uv.dat");
        loader->Add(OpenPages(path, &pages[15], &textures[15]));
        break;
    }
}

// FUNCTION: GC471 0x0063ea80
CLoaderCommonTexture::CMyResourceLoadCallback::CMyResourceLoadCallback(Texture* newTextures) throw()
{
    textures = newTextures;
}

// FUNCTION: GC471 0x0063eab0
bool CLoaderCommonTexture::Done()
{
    return Step(&callback) == 2;
}

// FUNCTION: GC471 0x0063eae0
bool CLoaderCommonTexture::CMyResourceLoadCallback::Take(FileLoader* loader, int step)
{
    if (step == 0) {
        for (int i = 0; i < 3; i++) {
            missing[i] = loader->Failed(i);
        }
        return true;
    } else {
        return false;
    }
}

// FUNCTION: GC471 0x0063eb30
CLoaderCommonTexture::CLoaderCommonTexture(Texture* textures) : callback(textures)
{
}

// FUNCTION: GC471 0x0063eb60
void CLoaderCommonTexture::CMyResourceLoadCallback::Ask(FileLoader* loader, int step)
{
    char path[260];
    if (step == 0) {
        sprintf_s(path, 260, "data/effect/game/img_big%d.png", 11);
        loader->Add(OpenTexture(path, &textures[11], true));
        sprintf_s(path, 260, "data/effect/game/img_big%d.png", 12);
        loader->Add(OpenTexture(path, &textures[12], true));
        if (Region() == 0) {
            sprintf_s(path, 260, "data/effect/game/img_big%d.png", 13);
        } else {
            sprintf_s(path, 260, "data/effect/game/img_big%d_eng.png", 13);
        }
        loader->Add(OpenTexture(path, &textures[13], true));
    } else {
        if (missing[0]) {
            sprintf_s(path, 260, "data/effect/game/img%d.png", 11);
            loader->Add(OpenTexture(path, &textures[11], false));
        }
        if (missing[1]) {
            sprintf_s(path, 260, "data/effect/game/img%d.png", 12);
            loader->Add(OpenTexture(path, &textures[12], false));
        }
        if (missing[2]) {
            if (Region() == 0) {
                sprintf_s(path, 260, "data/effect/game/img%d.png", 13);
            } else {
                sprintf_s(path, 260, "data/effect/game/img%d_eng.png", 13);
            }
            loader->Add(OpenTexture(path, &textures[13], false));
        }
    }
}

// FUNCTION: GC471 0x00429060
LockGuard::LockGuard(EngineLock* newLock)
{
    lock = newLock;
    if (lock != NULL) {
        lock->Enter();
    }
}

// FUNCTION: GC471 0x004290a0
LockGuard::~LockGuard()
{
    if (lock != NULL) {
        lock->Leave();
    }
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00441820 ??_GResourceBoostEffect@@UAEPAXI@Z
// FUNCTION: GC471 0x00441850 ??_EResourceBoostEffect@@W3AEPAXI@Z
// FUNCTION: GC471 0x00441860 ??_GResourceBoostModelData@@UAEPAXI@Z
// FUNCTION: GC471 0x00441890 ??_EResourceBoostModelData@@W3AEPAXI@Z
// FUNCTION: GC471 0x004418a0 ??_GResourceBoostModelEffect@@UAEPAXI@Z
// FUNCTION: GC471 0x004418d0 ??_EResourceBoostModelEffect@@W3AEPAXI@Z
// FUNCTION: GC471 0x004418e0 ??_GResourceBoostModelScene@@UAEPAXI@Z
// FUNCTION: GC471 0x00441910 ??_EResourceBoostModelScene@@W3AEPAXI@Z
// FUNCTION: GC471 0x00441920 ??_GResourceBoostModelTexture@@UAEPAXI@Z
// FUNCTION: GC471 0x00441950 ??_EResourceBoostModelTexture@@W3AEPAXI@Z
// FUNCTION: GC471 0x00441960 ??_GResourceBoostModelUVList@@UAEPAXI@Z
// FUNCTION: GC471 0x00441990 ??_EResourceBoostModelUVList@@W3AEPAXI@Z
// FUNCTION: GC471 0x004419a0 ??_GResourceBoostStageModelData@@UAEPAXI@Z
// FUNCTION: GC471 0x004419d0 ??_EResourceBoostStageModelData@@W3AEPAXI@Z
// FUNCTION: GC471 0x004419e0 ??_GResourceBoostTexture@@UAEPAXI@Z
// FUNCTION: GC471 0x00441a10 ??_EResourceBoostTexture@@W3AEPAXI@Z
// FUNCTION: GC471 0x00441a20 ??_GResourceBoostTextureDat@@UAEPAXI@Z
// FUNCTION: GC471 0x00441a50 ??_EResourceBoostTextureDat@@W3AEPAXI@Z
// FUNCTION: GC471 0x00441a60 ??_GResourceBoostTextureExternalPointer@@UAEPAXI@Z
// FUNCTION: GC471 0x00441a90 ??_EResourceBoostTextureExternalPointer@@W3AEPAXI@Z
// FUNCTION: GC471 0x00441aa0 ??_GResourceBoostUVDat@@UAEPAXI@Z
// FUNCTION: GC471 0x00441ad0 ??_EResourceBoostUVDat@@W3AEPAXI@Z
// FUNCTION: GC471 0x00449e00 ??_GTexture@@UAEPAXI@Z
