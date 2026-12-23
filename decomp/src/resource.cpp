/**
 * @file
 * The small pictures of avatars, items, skins, titles, messages, tap sounds and navigators, and 2D drawing by pixel.
 *
 * Begin2D() and End2D() stand around every drawing of such a picture. Begin2D() stores the old Direct3D states in the
 * variables of this file, so the two cannot be nested.
 */
#include <windows.h>
#include <stdio.h>
#include "resource.h"
#include "catalog.h"
#include "common2d.h"

/**
 * Opens a picture that owns its texture. Described in `flow.h`.
 *
 * The names of the last three parameters are misleading. In the original they are the last three of OpenFile().
 * @param path      Path of the picture.
 * @param error     Always NULL. Really the folder in front of `path`.
 * @param unknown3  Always 0. Really a second path to try.
 * @param unknown4  Always 0. Really `own`: 0 shares the picture by path.
 * @return The file, not loading yet.
 */
// EXTERN: GC471 0x00425bf0
ResourceBoostTexture* OpenPicture(const char* path, int* error, int unknown3, int unknown4);

// ---- 2D drawing by pixel

/** How Begin2D() found the vertical texture addressing of sampler 0. */
// GLOBAL: GC471 0x007f21e4
static DWORD savedAddressV;
/** The same for the horizontal addressing. */
// GLOBAL: GC471 0x007f22b4
static DWORD savedAddressU;
/** The world matrix before Begin2D(). */
// GLOBAL: GC471 0x007f22b8
static D3DMATRIX savedWorld;
/** The view matrix before Begin2D(). */
// GLOBAL: GC471 0x007f22f8
static D3DMATRIX savedView;
/** The projection matrix before Begin2D(). */
// GLOBAL: GC471 0x007f2338
static D3DMATRIX savedProjection;
/** The blend factor of the background before Begin2D(). */
// GLOBAL: GC471 0x007f2378
static DWORD savedDestBlend;
/** The blend factor of what is drawn before Begin2D(). */
// GLOBAL: GC471 0x007f237c
static DWORD savedSourceBlend;
/** Whether blending was on before Begin2D(). */
// GLOBAL: GC471 0x007f2380
static DWORD savedBlendEnable;

// FUNCTION: GC471 0x00566ab0
void End2D()
{
    GetDevice()->SetRenderState(D3DRS_ALPHABLENDENABLE, savedBlendEnable);
    GetDevice()->SetRenderState(D3DRS_SRCBLEND, savedSourceBlend);
    GetDevice()->SetRenderState(D3DRS_DESTBLEND, savedDestBlend);
    GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSU, savedAddressU);
    GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSV, savedAddressV);
    GetDevice()->SetTransform(D3DTS_PROJECTION, &savedProjection);
    GetDevice()->SetTransform(D3DTS_VIEW, &savedView);
    GetDevice()->SetTransform(D3DTS_WORLD, &savedWorld);
}

// FUNCTION: GC471 0x00566bd0 ??1ItemPicture@@QAE@XZ
ItemPicture::~ItemPicture()
{
    if (file) {
        file->Unknown();           // the engine's Release
    }
}

// FUNCTION: GC471 0x00566c00 ??0ItemPicture@@QAE@XZ
ItemPicture::ItemPicture()
{
    file = NULL;
    requested = false;
}

// FUNCTION: GC471 0x00566c20
void Begin2D()
{
    GetDevice()->GetRenderState(D3DRS_ALPHABLENDENABLE, &savedBlendEnable);
    GetDevice()->GetRenderState(D3DRS_SRCBLEND, &savedSourceBlend);
    GetDevice()->GetRenderState(D3DRS_DESTBLEND, &savedDestBlend);
    GetDevice()->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    GetDevice()->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    GetDevice()->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    GetDevice()->GetSamplerState(0, D3DSAMP_ADDRESSU, &savedAddressU);
    GetDevice()->GetSamplerState(0, D3DSAMP_ADDRESSV, &savedAddressV);
    GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    GetDevice()->GetTransform(D3DTS_PROJECTION, &savedProjection);
    GetDevice()->GetTransform(D3DTS_VIEW, &savedView);
    GetDevice()->GetTransform(D3DTS_WORLD, &savedWorld);
    Matrix projection;
    D3DXMATRIX identity;
    D3DXMatrixIdentity(&identity);
    projection.Orthographic(0.0f, (float)ScreenWidth(), (float)ScreenHeight(), 0.0f, 0.0f, 1000.0f);
    GetDevice()->SetTransform(D3DTS_PROJECTION, (D3DMATRIX*)&projection);
    GetDevice()->SetTransform(D3DTS_VIEW, &identity);
    GetDevice()->SetTransform(D3DTS_WORLD, &identity);
}

// ---- Pictures by id

/** Pictures of the avatars, by id. MakeItemPictures() fills this and the next six. */
// GLOBAL: GC471 0x0082e1f0
static ItemPictures avatarPictures;
/** Pictures of the items. */
// GLOBAL: GC471 0x0082e210
static ItemPictures itemPictures;
/** Pictures of the skins. */
// GLOBAL: GC471 0x0082e230
static ItemPictures skinPictures;
/** Pictures of the titles. */
// GLOBAL: GC471 0x0082e250
static ItemPictures titlePictures;
/** Pictures of the messages. */
// GLOBAL: GC471 0x0082e270
static ItemPictures messagePictures;
/** Pictures of the tap sound sets. */
// GLOBAL: GC471 0x0082e290
static ItemPictures soundPictures;
/** Pictures of the navigators. */
// GLOBAL: GC471 0x0082e2b0
static ItemPictures navigatorPictures;

// FUNCTION: GC471 0x00566f20
bool ItemPicturesLoaded()
{
    for (ItemPictures::iterator it = avatarPictures.begin(); it != avatarPictures.end(); ++it) {
        if ((*it).second->requested) {
            if (!(*it).second->file->IsLoaded()) {
                return false;
            }
        }
    }
    for (ItemPictures::iterator it = itemPictures.begin(); it != itemPictures.end(); ++it) {
        if ((*it).second->requested) {
            if (!(*it).second->file->IsLoaded()) {
                return false;
            }
        }
    }
    for (ItemPictures::iterator it = skinPictures.begin(); it != skinPictures.end(); ++it) {
        if ((*it).second->requested) {
            if (!(*it).second->file->IsLoaded()) {
                return false;
            }
        }
    }
    for (ItemPictures::iterator it = titlePictures.begin(); it != titlePictures.end(); ++it) {
        if ((*it).second->requested) {
            if (!(*it).second->file->IsLoaded()) {
                return false;
            }
        }
    }
    for (ItemPictures::iterator it = messagePictures.begin(); it != messagePictures.end(); ++it) {
        if ((*it).second->requested) {
            if (!(*it).second->file->IsLoaded()) {
                return false;
            }
        }
    }
    for (ItemPictures::iterator it = soundPictures.begin(); it != soundPictures.end(); ++it) {
        if ((*it).second->requested) {
            if (!(*it).second->file->IsLoaded()) {
                return false;
            }
        }
    }
    for (ItemPictures::iterator it = navigatorPictures.begin(); it != navigatorPictures.end(); ++it) {
        if ((*it).second->requested) {
            if (!(*it).second->file->IsLoaded()) {
                return false;
            }
        }
    }
    return true;
}

// FUNCTION: GC471 0x00567270
void DropItemPictures()
{
    for (ItemPictures::iterator it = avatarPictures.begin(); it != avatarPictures.end(); ++it) {
        delete it->second;
    }
    avatarPictures.clear();
    for (ItemPictures::iterator it = itemPictures.begin(); it != itemPictures.end(); ++it) {
        delete it->second;
    }
    itemPictures.clear();
    for (ItemPictures::iterator it = skinPictures.begin(); it != skinPictures.end(); ++it) {
        delete it->second;
    }
    skinPictures.clear();
    for (ItemPictures::iterator it = titlePictures.begin(); it != titlePictures.end(); ++it) {
        delete it->second;
    }
    titlePictures.clear();
    for (ItemPictures::iterator it = messagePictures.begin(); it != messagePictures.end(); ++it) {
        delete it->second;
    }
    messagePictures.clear();
    for (ItemPictures::iterator it = soundPictures.begin(); it != soundPictures.end(); ++it) {
        delete it->second;
    }
    soundPictures.clear();
    for (ItemPictures::iterator it = navigatorPictures.begin(); it != navigatorPictures.end(); ++it) {
        delete it->second;
    }
    navigatorPictures.clear();
}

// FUNCTION: GC471 0x00567600
void MakeItemPictures()
{
    for (int i = 0; i < Avatars()->count; i++) {
        char path[260];
        sprintf_s(path, 260, "data/2d_boost/avatar/%s.dds", Avatars()->items[i].key);
        ResourceBoostTexture* file = OpenPicture(path, NULL, 0, 0);
        ItemPicture* picture = new ItemPicture;
        picture->file = file;
        avatarPictures.insert(std::pair<int, ItemPicture*>(Avatars()->items[i].id, picture));
    }
    for (int i = 0; i < Avatars()->goodsCount; i++) {
        char path[260];
        sprintf_s(path, 260, "data/2d_boost/item/%s.dds", Avatars()->goods[i].name);
        ResourceBoostTexture* file = OpenPicture(path, NULL, 0, 0);
        ItemPicture* picture = new ItemPicture;
        picture->file = file;
        itemPictures.insert(std::pair<int, ItemPicture*>(Avatars()->goods[i].id, picture));
    }
    for (int i = 0; i < Avatars()->skinCount; i++) {
        char path[260];
        sprintf_s(path, 260, "data/2d_boost/skin/%s.dds", Avatars()->skins[i].name);
        ResourceBoostTexture* file = OpenPicture(path, NULL, 0, 0);
        ItemPicture* picture = new ItemPicture;
        picture->file = file;
        skinPictures.insert(std::pair<int, ItemPicture*>(Avatars()->skins[i].id, picture));
    }
    for (int i = 0; i < Avatars()->titleCount; i++) {
        char path[260];
        if (Region() == 0) {
            sprintf_s(path, 260, "data/2d_boost/title/%s.dds", Avatars()->titles[i].name);
        } else {
            sprintf_s(path, 260, "data/2d_boost/title/%s%s.dds", Avatars()->titles[i].name, Avatars()->titles[i].text08);
        }
        ResourceBoostTexture* file = OpenPicture(path, NULL, 0, 0);
        ItemPicture* picture = new ItemPicture;
        picture->file = file;
        titlePictures.insert(std::pair<int, ItemPicture*>(Avatars()->titles[i].id, picture));
    }
    for (int i = 0; i < Avatars()->messageCount; i++) {
        char path[260];
        if (Region() == 0) {
            sprintf_s(path, 260, "data/2d_boost/message/%s.dds", Avatars()->messages[i].name);
        } else {
            sprintf_s(path, 260, "data/2d_boost/message/%s%s.dds", Avatars()->messages[i].name, Avatars()->messages[i].text08);
        }
        ResourceBoostTexture* file = OpenPicture(path, NULL, 0, 0);
        ItemPicture* picture = new ItemPicture;
        picture->file = file;
        messagePictures.insert(std::pair<int, ItemPicture*>(Avatars()->messages[i].id, picture));
    }
    for (int i = 0; i < Avatars()->soundSetCount; i++) {
        char path[260];
        sprintf_s(path, 260, "data/2d_boost/se/%s.dds", Avatars()->soundSets[i].name);
        ResourceBoostTexture* file = OpenPicture(path, NULL, 0, 0);
        ItemPicture* picture = new ItemPicture;
        picture->file = file;
        soundPictures.insert(std::pair<int, ItemPicture*>(Avatars()->soundSets[i].id, picture));
    }
    for (int i = 0; i < Avatars()->navigatorCount; i++) {
        char path[260];
        sprintf_s(path, 260, "data/2d_boost/navigator/%s.dds", Avatars()->navigators[i].icon);
        ResourceBoostTexture* file = OpenPicture(path, NULL, 0, 0);
        ItemPicture* picture = new ItemPicture;
        picture->file = file;
        navigatorPictures.insert(std::pair<int, ItemPicture*>(Avatars()->navigators[i].id, picture));
    }
}

// FUNCTION: GC471 0x00567e90
IDirect3DTexture9* ItemTexture(unsigned id, int kind)
{
    IDirect3DTexture9* texture = NULL;
    if (kind == 0 || kind == 1 || kind == 2) {
        ItemPictures::const_iterator it = avatarPictures.find(id);
        if (avatarPictures.end() != it) {
            texture = avatarPictures[id]->file->Get(NULL, NULL);
            if (texture == NULL) {
                if (!avatarPictures[id]->requested) {
                    avatarPictures[id]->file->Request();
                    avatarPictures[id]->requested = true;
                }
            }
        }
    } else if (kind == 3 || kind == 4) {
        ItemPictures::const_iterator it = itemPictures.find(id);
        if (itemPictures.end() != it) {
            texture = itemPictures[id]->file->Get(NULL, NULL);
            if (texture == NULL) {
                if (!itemPictures[id]->requested) {
                    itemPictures[id]->file->Request();
                    itemPictures[id]->requested = true;
                }
            }
        }
    } else if (kind == 5 || kind == 6) {
        ItemPictures::const_iterator it = skinPictures.find(id);
        if (skinPictures.end() != it) {
            texture = skinPictures[id]->file->Get(NULL, NULL);
            if (texture == NULL) {
                if (!skinPictures[id]->requested) {
                    skinPictures[id]->file->Request();
                    skinPictures[id]->requested = true;
                }
            }
        }
    } else if (kind == 7) {
        ItemPictures::const_iterator it = titlePictures.find(id);
        if (titlePictures.end() != it) {
            texture = titlePictures[id]->file->Get(NULL, NULL);
            if (texture == NULL) {
                if (!titlePictures[id]->requested) {
                    titlePictures[id]->file->Request();
                    titlePictures[id]->requested = true;
                }
            }
        }
    } else if (kind == 8) {
        ItemPictures::const_iterator it = messagePictures.find(id);
        if (messagePictures.end() != it) {
            texture = messagePictures[id]->file->Get(NULL, NULL);
            if (texture == NULL) {
                if (!messagePictures[id]->requested) {
                    messagePictures[id]->file->Request();
                    messagePictures[id]->requested = true;
                }
            }
        }
    } else if (kind == 9 || kind == 10) {
        ItemPictures::const_iterator it = soundPictures.find(id);
        if (soundPictures.end() != it) {
            texture = soundPictures[id]->file->Get(NULL, NULL);
            if (texture == NULL) {
                if (!soundPictures[id]->requested) {
                    soundPictures[id]->file->Request();
                    soundPictures[id]->requested = true;
                }
            }
        }
    } else if (kind == 11 || kind == 12) {
        ItemPictures::const_iterator it = navigatorPictures.find(id);
        if (navigatorPictures.end() != it) {
            texture = navigatorPictures[id]->file->Get(NULL, NULL);
            if (texture == NULL) {
                if (!navigatorPictures[id]->requested) {
                    navigatorPictures[id]->file->Request();
                    navigatorPictures[id]->requested = true;
                }
            }
        }
    }
    return texture;
}

// FUNCTION: GC471 0x00568550
bool ReloadItemPictures()
{
    if (ItemPicturesLoaded()) {
        DropItemPictures();
        MakeItemPictures();
        return true;
    } else {
        return false;
    }
}
