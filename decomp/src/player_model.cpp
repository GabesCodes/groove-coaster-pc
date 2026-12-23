// Loading of a player's avatar (CTunePlayerModel). Drawing is in avatar.cpp.
#include <stdio.h>
#include "avatar.h"
#include "loaders.h"

/**
 * Frees an array and sets its pointer to NULL. NULL is allowed.
 * @param p  The pointer, made with `new[]`.
 */
#define DELETE_ARRAY(p) if (p) { delete[] (p); (p) = NULL; }

/** A SpritePage that can be given its picture. Adds only a function, so any page can be used as one. */
struct PagePicture : SpritePage {
    /**
     * Sets the picture that the page cuts its parts from.
     * @param newTexture  The picture, not owned.
     * @callers Avatar::TakeFirst()
     */
    void Use(Texture* newTexture);
};

// FUNCTION: GC471 0x0043c260
void PagePicture::Use(Texture* newTexture)
{
    texture = newTexture;
}

// FUNCTION: GC471 0x005d9080
void Avatar::TakeSecond(FileLoader* loader, ItemData* info)
{
}

// FUNCTION: GC471 0x005d90a0
void Avatar::TakeFirst(FileLoader* loader, ItemData* info)
{
    if (info->unknown14 == 0) {
        static_cast<PagePicture*>(&page)->Use(&texture);
        sprite.models = (char*)&texture;
        sprite.pages = &page;
    }
}

// FUNCTION: GC471 0x005d90f0
bool Avatar::LoadCallback::Take(FileLoader* loader, int step)
{
    if (step == 0) {
        owner->TakeFirst(loader, info);
        return true;
    } else {
        owner->TakeSecond(loader, info);
        return false;
    }
}

// FUNCTION: GC471 0x005d9140
int Avatar::Load(ItemData info)
{
    kind = info.unknown14;
    return loader.Step(&LoadCallback(this, &info));
}

// FUNCTION: GC471 0x0043c280 ??0LoadCallback@Avatar@@QAE@PAV1@PAUItemData@@@Z
Avatar::LoadCallback::LoadCallback(Avatar* newOwner, ItemData* newInfo)
{
    owner = newOwner;
    info = newInfo;
}

// FUNCTION: GC471 0x005d9220
void Avatar::Free()
{
    texture.Release();
    page.Release();
    DELETE_ARRAY(models);
    if (sprite.data != NULL) {
        if (sprite.data != NULL) {
            delete[] sprite.data;
            sprite.data = NULL;
        }
    }
    sprite.Reset();
    model.Release();
    figure.Release();
    moves.Release();
}

// FUNCTION: GC471 0x005d92e0
Avatar::~Avatar()
{
    Free();
}

// The picture with its parts and animation, or the model with its motion. Files are in data/model.
// FUNCTION: GC471 0x005d9910
void Avatar::AskFirst(FileLoader* loader, ItemData* info)
{
    char path[260];
    if (info->unknown14 == 0) {
        sprintf_s(path, 260, "data/model/%s", info->text18);
        loader->Add(OpenModelTexture(path, &texture, info->look, 1));
        sprintf_s(path, 260, "data/model/%s", info->text1C);
        loader->Add(OpenModelPages(path, &page));
        sprintf_s(path, 260, "data/model/%s", info->text20);
        loader->Add(OpenModelEffect(path, &sprite));
    } else if (info->unknown14 == 1) {
        sprintf_s(path, 260, "data/model/%s", info->text1C);
        loader->Add(OpenModel(path, &figure, &model));
        sprintf_s(path, 260, "data/model/%s", info->text20);
        loader->Add(OpenModelScene(path, &moves, &model));
    }
}

// FUNCTION: GC471 0x005d9ad0
Avatar::Avatar()
{
    kind = 0;
    texture.Release();
    page.Init();
    models = NULL;
    sprite.Clear();
    figure.Clear();
    moves.Clear();
    model.Reset();
}

// The model names its textures, so they come second.
// FUNCTION: GC471 0x005d9bc0
void Avatar::AskSecond(FileLoader* loader, ItemData* info)
{
    if (info->unknown14 == 1) {
        static_cast<LoadedModel*>(&figure)->AskTextures(loader);
    }
}

// FUNCTION: GC471 0x005d9bf0
void Avatar::LoadCallback::Ask(FileLoader* loader, int step)
{
    if (step == 0) {
        owner->AskFirst(loader, info);
    } else {
        owner->AskSecond(loader, info);
    }
}
