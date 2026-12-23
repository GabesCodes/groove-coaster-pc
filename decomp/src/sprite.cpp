// Animated sprites: textures, animation data and the list drawn each frame.
// The top of sprite.h describes the files.
#include "sprite.h"
#include "reader.h"

/** A corner of a picture, for DrawImage(). 24 bytes. */
struct ImageVertex {
    float x,                       ///< Place, in the current world matrix.
        y,                         ///< Place, in the current world matrix.
        z;                         ///< Always 0.
    DWORD color;                   ///< ARGB.
    float u,                       ///< Place in the texture, 0 left to 1 right.
        v;                         ///< Place in the texture, 0 top to 1 bottom.
};

/** An end of a line, for DrawSegment(). 16 bytes. */
struct SegmentVertex {
    float x,                       ///< Place in the scene.
        y,                         ///< Place in the scene.
        z;                         ///< Place in the scene.
    DWORD color;                   ///< ARGB.
};

/** Turns sprites by 180 degrees around their y axis, as spritesMirrored does around x. Always false, nothing sets it. */
// GLOBAL: GC471 0x007f24c0
bool spritesFlipped;
// GLOBAL: GC471 0x007f24c1
bool spritesMirrored;
/** How often SpriteManager::Take() found no unused sprite. Nothing reads it. */
// GLOBAL: GC471 0x007f24c4
int missingSprites;
/** How many SpriteDraw objects were handed out since the program started. Nothing reads it. */
// GLOBAL: GC471 0x007f24c8
int takenDraws;
/** Axis for spritesMirrored. */
// GLOBAL: GC471 0x007fc600
Vec3 mirrorAxis = {1.0f, 0.0f, 0.0f};            // set at startup by 006910E0
/** Axis for spritesFlipped. */
// GLOBAL: GC471 0x007fc60c
Vec3 flipAxis = {0.0f, 1.0f, 0.0f};              // 00691100
/** All SpriteDraw objects. SpriteManager::freeDraws has the ones that are free. */
// GLOBAL: GC471 0x007fc618
SpriteDraw spriteDraws[512];

/**
 * Bytes of a key of channel 0, by kind of layer: 3 and 4 for each float.
 *
 * Kind 4 does not fit: its 13 floats of #kKindValueCounts would need 55 bytes. So the last ones are read from the next
 * key. That has no effect, because layers of this kind are never drawn.
 */
// GLOBAL: GC471 0x006e93f4
const int kKindKeySizes[7] = {7, 3, 31, 19, 45, 15, 11};
/** Bytes of a key, by channel. The first is not used, see #kKindKeySizes. */
// GLOBAL: GC471 0x006e9410
const int kKeySizes[5] = {0, 15, 19, 11, 7};
/** Floats in a key of channel 0, by kind of layer. */
// GLOBAL: GC471 0x006e9424
const int kKindValueCounts[7] = {1, 0, 7, 4, 13, 3, 2};
/** Floats in a key, by channel. The first is not used, see #kKindValueCounts. */
// GLOBAL: GC471 0x006e9440
const int kValueCounts[5] = {0, 3, 4, 2, 1};

float PeekFloat(const char* data, int at);
int PackColor(int r, int g, int b, int a);
int PackColor(float r, float g, float b, float a);

/** Red of an RRGGBBAA color, 0 to 255. */
#define RED_OF(c) (((c) & 0xff000000) >> 24)
/** Green of an RRGGBBAA color. */
#define GREEN_OF(c) (((c) & 0xff0000) >> 16)
/** Blue of an RRGGBBAA color. */
#define BLUE_OF(c) (((c) & 0xff00) >> 8)
/** Alpha of an RRGGBBAA color. */
#define ALPHA_OF(c) ((c) & 0xff)
/** An RRGGBBAA color as ARGB for Direct3D. */
#define DEVICE_COLOR(c) D3DCOLOR_ARGB(ALPHA_OF(c), RED_OF(c), GREEN_OF(c), BLUE_OF(c))

/**
 * Reads a big-endian float.
 * @param data  The file.
 * @param at    Where it is, in bytes.
 * @return The number.
 * @callers Sprite::Evaluate()
 */
// FUNCTION: GC471 0x005d8100
float PeekFloat(const char* data, int at)
{
    int bits = ((data + at)[0] << 24 & 0xff000000) | ((data + at)[1] << 16 & 0xff0000) | ((data + at)[2] << 8 & 0xff00) | ((data + at)[3] & 0xff);
    float value = *(float*)&bits;
    return value;
}

/**
 * Packs a color of whole numbers. Of each, only the lowest byte counts.
 * @param r  Red, 0 to 255.
 * @param g  Green, 0 to 255.
 * @param b  Blue, 0 to 255.
 * @param a  Alpha, 0 to 255.
 * @return RRGGBBAA.
 */
// FUNCTION: GC471 0x005d84f0 ?PackColor@@YAHHHHH@Z
int PackColor(int r, int g, int b, int a)
{
    return ((r & 255) << 24) | ((g & 255) << 16) | ((b & 255) << 8) | (a & 255);
}

/**
 * Packs a color of floats.
 * @param r  Red, 0 to 1. Larger numbers are not cut off but start over from dark, in all four.
 * @param g  Green, 0 to 1.
 * @param b  Blue, 0 to 1.
 * @param a  Alpha, 0 to 1.
 * @return RRGGBBAA.
 * @callers Sprite::Draw()
 */
// FUNCTION: GC471 0x005d8d70 ?PackColor@@YAHMMMM@Z
int PackColor(float r, float g, float b, float a)
{
    return PackColor((int)(r * 255.0f), (int)(g * 255.0f), (int)(b * 255.0f), (int)(a * 255.0f));
}

// FUNCTION: GC471 0x0057aa50
void DrawSegment(IDirect3DDevice9* device, D3DXVECTOR3 from, D3DXVECTOR3 to, int color1, int color2)
{
    device->SetFVF(D3DFVF_XYZ | D3DFVF_DIFFUSE);
    SegmentVertex vertices[2] = {
        {from.x, from.y, from.z, color1},
        {to.x, to.y, to.z, color2},
    };
    device->DrawPrimitiveUP(D3DPT_LINELIST, 1, vertices, sizeof(SegmentVertex));
}

// FUNCTION: GC471 0x0057ac60
void DrawImage(IDirect3DDevice9* device, Texture* texture, float x, float y, float width, float height,
               float fromX, float fromY, float fromWidth, float fromHeight, int color, bool bound)
{
    device->SetFVF(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    int w = texture->Width();
    int h = texture->Height();
    fromX /= w;
    fromY /= h;
    fromWidth /= w;
    fromHeight /= h;
    ImageVertex vertices[4] = {
        {x, y, 0.0f, color, fromX, fromY},
        {x + width, y, 0.0f, color, fromX + fromWidth, fromY},
        {x, y + height, 0.0f, color, fromX, fromY + fromHeight},
        {x + width, y + height, 0.0f, color, fromX + fromWidth, fromY + fromHeight},
    };
    if (!bound)
        texture->Bind(device);
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(ImageVertex));
    if (!bound)
        texture->Unbind(device);
}

// FUNCTION: GC471 0x0057afe0
int Texture::Height()
{
    if (texture == NULL)
        return 0;
    D3DSURFACE_DESC desc;
    texture->GetLevelDesc(0, &desc);
    if (half)
        return desc.Height / 2;
    else
        return desc.Height;
}

// FUNCTION: GC471 0x0057b030
int Texture::Width()
{
    if (texture == NULL)
        return 0;
    D3DSURFACE_DESC desc;
    texture->GetLevelDesc(0, &desc);
    if (half)
        return desc.Width / 2;
    else
        return desc.Width;
}

// FUNCTION: GC471 0x0057b080
void Texture::Unbind(IDirect3DDevice9* device)
{
    device->SetTexture(0, NULL);
}

// FUNCTION: GC471 0x0057b0b0
void Texture::Bind(IDirect3DDevice9* device)
{
    device->SetTexture(0, texture);
    switch (filter) {
    case 0:
        device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        break;
    case 1:
        device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        break;
    }
}

// FUNCTION: GC471 0x0057b1d0
void Texture::Release()
{
    if (texture != NULL) {
        if (!shared)
            texture->Release();
        texture = NULL;
    }
    if (unknown0C != NULL) {
        unknown0C->Release();
        unknown0C = NULL;
    }
    if (unknown10 != NULL) {
        unknown10->Release();
        unknown10 = NULL;
    }
    if (unknown14 != NULL) {
        unknown14->Release();
        unknown14 = NULL;
    }
    if (unknown18 != NULL) {
        unknown18->Release();
        unknown18 = NULL;
    }
    filter = 1;
    half = false;
    shared = false;
}

// FUNCTION: GC471 0x005f03b0
int SpriteManager::DataOffset(int bank, int index)
{
    if (bank < 0 || bank >= bankCount)
        return -1;
    if (data[bank] == NULL)
        return -1;
    const char* start = data[bank];
    int atId = 0;
    int theCount = PeekShort(start, atId + 4);
    atId += 6;
    if (index < 0 || index >= theCount)
        return -1;
    int offsetId = PeekInt(start, atId + index * 4);
    return offsetId;
}

// FUNCTION: GC471 0x005f0450
int SpriteManager::FrameCount(int bank, int index)
{
    int offset = DataOffset(bank, index);
    const char* startNo = data[bank];
    if (offset < 0)
        return -1;
    return PeekShort(startNo, offset) & 0xffff;
}

// FUNCTION: GC471 0x005f04b0
void SpriteManager::Recycle(Sprite* sprite)
{
    sprite->before = NULL;
    sprite->after = unused;
    unused = sprite;
}

// FUNCTION: GC471 0x005f04e0
Sprite* SpriteManager::Take()
{
    if (unused == NULL) {
        missingSprites++;
        return NULL;
    }
    Sprite* sprite = unused;
    unused = sprite->after;
    sprite->after = NULL;
    sprite->listed = true;
    usedCount++;
    return sprite;
}

// FUNCTION: GC471 0x005f0550
void SpriteManager::SetPages(int bank, SpritePage* newPages, int first)
{
    if (bank >= 0 && bank < bankCount) {
        pages[bank] = newPages;
        firstPages[bank] = first;
    }
}

// FUNCTION: GC471 0x005f0590
void SpriteManager::SetModels(int bank, char* newModels, int first)
{
    if (bank >= 0 && bank < bankCount) {
        models[bank] = newModels;
        firstModels[bank] = first;
    }
}

// FUNCTION: GC471 0x005f05d0
void SpriteManager::SetData(int bank, const char* newData)
{
    if (bank >= 0 && bank < bankCount)
        data[bank] = newData;
}

// FUNCTION: GC471 0x005f0600
void SpriteDraw::Draw()
{
    if (texture != NULL) {
        SetWorld(GetDevice(), (D3DXMATRIX*)&world, 0);
        DrawImage(GetDevice(), texture, x, y, width, height, fromX, fromY, fromWidth, fromHeight, color, bound);
    }
}

// FUNCTION: GC471 0x005f06b0
void SpriteManager::Remove(Sprite* sprite)
{
    if (sprite != NULL) {
        if (sprite->order < (int)firsts.size()) {
            if (sprite == lasts[sprite->order])
                lasts[sprite->order] = sprite->before;
            if (sprite == firsts[sprite->order])
                firsts[sprite->order] = sprite->after;
        }
        if (sprite->before != NULL)
            sprite->before->after = sprite->after;
        if (sprite->after != NULL)
            sprite->after->before = sprite->before;
        sprite->before = NULL;
        sprite->after = NULL;
        sprite->listed = false;
    }
}

// FUNCTION: GC471 0x005f07a0
void SpriteManager::Add(Sprite* sprite)
{
    if (sprite != NULL && sprite->order < (int)firsts.size()) {
        if (sprite->listed == true)
            Remove(sprite);
        if (firsts[sprite->order] == NULL) {
            firsts[sprite->order] = sprite;
            lasts[sprite->order] = sprite;
            sprite->before = NULL;
        } else {
            lasts[sprite->order]->after = sprite;
            sprite->before = lasts[sprite->order];
            lasts[sprite->order] = sprite;
        }
        sprite->flags &= ~kSpriteDone;
        sprite->listed = true;
    }
}

// FUNCTION: GC471 0x005f08a0
void SpriteManager::Advance()
{
    Sprite* next;
    Sprite* sprite;
    unsigned j;
    for (j = 0; j < firsts.size(); j++) {
        for (sprite = firsts[j]; sprite != NULL; sprite = next) {
            next = sprite->after;
            if (sprite->listed && !(sprite->flags & kSpriteHidden)) {
                if (sprite->flags & kSpriteOnce) {
                } else if (!(sprite->flags & kSpriteDone) || (sprite->flags & kSpriteLoops))
                    sprite->Advance();
                else if (!(sprite->flags & kSpriteStays))
                    Remove(sprite);
            }
        }
    }
}

// FUNCTION: GC471 0x005f0970
void SpriteManager::Destroy(Sprite* sprite)
{
    for (unsigned i = 0; i < lasts.size(); i++) {
        if (sprite == lasts[i])
            lasts[i] = sprite->before;
    }
    for (unsigned j = 0; j < firsts.size(); j++) {
        if (sprite == firsts[j])
            firsts[j] = sprite->after;
    }
    if (sprite->before != NULL)
        sprite->before->after = sprite->after;
    if (sprite->after != NULL)
        sprite->after->before = sprite->before;
    sprite->Clear();
    Recycle(sprite);
    usedCount--;
}

// FUNCTION: GC471 0x005f0a90
SpriteDraw* SpriteManager::TakeDraw()
{
    SpriteDraw* draw = NULL;
    if (freeDraws.size() <= 0) {
    } else {
        draw = freeDraws.back();
        freeDraws.pop_back();
        if (draw != NULL)
            takenDraws++;
    }
    return draw;
}

// FUNCTION: GC471 0x005f0b00
void SpriteManager::Queue(Texture* texture, const Matrix& world, int blend, float x, float y, float width, float height,
                          float fromX, float fromY, float fromWidth, float fromHeight, int color, bool unused)
{
    IDirect3DTexture9* imageId = texture->Data();
    unsigned i;
    for (i = 0; i < batches.size(); i++) {
        if (batches[i].used != true) {
            batches[i].texture = imageId;
            batches[i].used = true;
            break;
        } else if (imageId == batches[i].texture) {
            break;
        }
    }
    if (i >= batches.size())
        return;
    SpriteDraw* drawNo = TakeDraw();
    if (drawNo != NULL) {
        drawNo->texture = texture;
        drawNo->x = x;
        drawNo->y = y;
        drawNo->width = width;
        drawNo->height = height;
        drawNo->fromX = fromX;
        drawNo->fromY = fromY;
        drawNo->fromWidth = fromWidth;
        drawNo->fromHeight = fromHeight;
        drawNo->color = color;
        drawNo->bound = true;
        drawNo->blend = blend;
        drawNo->before = NULL;
        drawNo->after = NULL;
        drawNo->world.Copy(world);
        if (firstDraws[i] == NULL) {
            firstDraws[i] = drawNo;
            lastDraws[i] = drawNo;
            drawNo->before = NULL;
        } else {
            lastDraws[i]->after = drawNo;
            drawNo->before = lastDraws[i];
            lastDraws[i] = drawNo;
        }
    }
}

// FUNCTION: GC471 0x005f0cf0
void SpriteManager::Zero()
{
    bankCount = 0;
    spriteCount = 0;
    data = NULL;
    unknown10 = NULL;
    models = NULL;
    firstModels = NULL;
    pages = NULL;
    firstPages = NULL;
    sprites = NULL;
    unknown28 = 0;
    unknown2C = 0;
    unused = NULL;
    usedCount = 0;
    firsts.clear();
    lasts.clear();
    batches.clear();
    firstDraws.clear();
    lastDraws.clear();
    freeDraws.clear();
}

// FUNCTION: GC471 0x005f0dd0
void SpriteManager::Free()
{
    if (data != NULL) {
        delete[] data;
        data = NULL;
    }
    if (unknown10 != NULL) {
        delete[] unknown10;
        unknown10 = NULL;
    }
    if (models != NULL) {
        delete[] models;
        models = NULL;
    }
    if (firstModels != NULL) {
        delete[] firstModels;
        firstModels = NULL;
    }
    if (pages != NULL) {
        delete[] pages;
        pages = NULL;
    }
    if (firstPages != NULL) {
        delete[] firstPages;
        firstPages = NULL;
    }
    if (sprites != NULL) {
        delete[] sprites;
        sprites = NULL;
    }
    Zero();
}

// FUNCTION: GC471 0x005f0f30
void SpriteManager::ReturnDraw(SpriteDraw* draw)
{
    if (draw != NULL)
        freeDraws.push_back(draw);
}

// FUNCTION: GC471 0x005f0f60
void SpriteManager::Flush()
{
    bool bound = false;
    int blend = 0;
    D3DXMATRIX worldData;
    GetWorld(&worldData);
    GetDevice()->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    GetDevice()->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    for (unsigned i = 0; i < batches.size(); i++) {
        if (!batches[i].used)
            break;
        if (firstDraws[i] != NULL) {
            SpriteDraw* next = NULL;
            GetDevice()->SetTexture(0, batches[i].texture);
            bound = true;
            for (SpriteDraw* draw = firstDraws[i]; draw != NULL; draw = next) {
                next = draw->after;
                if (draw->blend != blend) {
                    blend = draw->blend;
                    if (blend == 1)
                        SetStates(6, 4, 1);
                    else
                        SetStates(6, 4, 5);
                }
                draw->Draw();
                draw->before = NULL;
                draw->after = NULL;
                ReturnDraw(draw);
            }
        }
        firstDraws[i] = NULL;
        lastDraws[i] = NULL;
    }
    if (blend == 1)
        SetStates(6, 4, 5);
    if (bound == true)
        GetDevice()->SetTexture(0, NULL);
    SetWorld(GetDevice(), &worldData, 0);
}

// FUNCTION: GC471 0x005f1180
void SpriteManager::DrawList(int order, const Matrix* facing)
{
    if (order >= (int)firsts.size())
        return;
    Sprite* next;
    for (Sprite* sprite = firsts[order]; sprite != NULL; sprite = next) {
        next = sprite->after;
        if (sprite->listed && !(sprite->flags & kSpriteHidden)) {
            sprite->Draw(facing);
            if (sprite->flags & kSpriteOnce)
                Remove(sprite);
        }
    }
    Flush();
}

// FUNCTION: GC471 0x005f1220
void SpriteManager::Setup(Sprite* sprite, int offset, int bank, int index, int flags, int order, int model, int page, bool children)
{
    if (sprite != NULL && offset >= 0) {
        sprite->Clear();
        sprite->flags |= flags;
        sprite->order = order;
        sprite->data = data[bank] + offset;
        sprite->manager = this;
        sprite->bank = bank;
        if (models[bank] != NULL)
            sprite->models = models[bank] + firstModels[bank] * sizeof(Texture) + model * sizeof(Texture);
        if (pages[bank] != NULL)
            sprite->pages = pages[bank] + firstPages[bank] + page;
        if (children == true)
            sprite->MakeChildren();
    }
}

// FUNCTION: GC471 0x005f1310
Sprite* SpriteManager::Make(int bank, int index, int flags, int order, int model, int page, bool children)
{
    Sprite* sprite = NULL;
    int offsetId = DataOffset(bank, index);
    if (offsetId >= 0) {
        sprite = Take();
        if (sprite != NULL)
            Setup(sprite, offsetId, bank, index, flags, order, model, page, children);
    }
    return sprite;
}

// FUNCTION: GC471 0x005f1380
void SpriteManager::Restart()
{
    unknown28 = 0;
    unknown2C = 0;
    unused = NULL;
    int i;
    for (i = 0; i < spriteCount; i++) {
        sprites[i].Clear();
        Recycle(&sprites[i]);
    }
    firsts.clear();
    firsts.resize(7, NULL);
    lasts.clear();
    lasts.resize(7, NULL);
    batches.clear();
    SpriteBatch none;
    none.used = false;
    none.texture = NULL;
    batches.resize(128, none);
    firstDraws.clear();
    firstDraws.resize(128, NULL);
    lastDraws.clear();
    lastDraws.resize(128, NULL);
    freeDraws.clear();
    freeDraws.reserve(512);
    for (unsigned j = 0; j < 512; j++)
        freeDraws.push_back(&spriteDraws[j]);
    usedCount = 0;
}

// FUNCTION: GC471 0x005f1510
void SpriteManager::Create(int newBankCount, int unused)
{
    bankCount = newBankCount;
    spriteCount = 6000;
    missingSprites = 0;
    data = new const char*[newBankCount];
    models = new char*[newBankCount];
    firstModels = new int[newBankCount];
    pages = new SpritePage*[newBankCount];
    firstPages = new int[newBankCount];
    for (int i = 0; i < newBankCount; i++) {
        data[i] = NULL;
        models[i] = NULL;
        firstModels[i] = -1;
        pages[i] = NULL;
        firstPages[i] = -1;
    }
    sprites = new Sprite[spriteCount];
    Restart();
}

// FUNCTION: GC471 0x005f1740
void Sprite::Advance()
{
    int now = (int)(frame * speed);
    if (now >= (PeekShort(data, 0) & 0xffff))
        flags |= kSpriteDone;
    frame++;
}

// FUNCTION: GC471 0x005f17a0
int Sprite::ChannelFrame(int layer, int channel, int frame)
{
    int theStart = PeekShort(data, 3 + layer * 2) & 0xffff;
    int curAt = (PeekShort(data, theStart + 5 + channel * 2) & 0xffff) + theStart;
    int firstId = PeekShort(data, curAt + 2) & 0xffff;
    int lastNo = PeekShort(data, curAt + 4) & 0xffff;
    int length = lastNo - firstId;
    if (length > 0 && frame >= firstId)
        frame = (frame - firstId) % length + firstId;
    return frame;
}

// FUNCTION: GC471 0x005f1860
int Sprite::KeySize(int layer, int channel)
{
    int start = PeekShort(data, 3 + layer * 2) & 0xffff;
    if (channel == 0) {
        int kind = (unsigned char)(data[start] & 0xff);
        return kKindKeySizes[kind];
    }
    return kKeySizes[channel];
}

// FUNCTION: GC471 0x005f18d0
int Sprite::ValueCount(int layer, int channel)
{
    int start = PeekShort(data, 3 + layer * 2) & 0xffff;
    if (channel == 0) {
        int kind = (unsigned char)(data[start] & 0xff);
        return kKindValueCounts[kind];
    }
    return kValueCounts[channel];
}

// FUNCTION: GC471 0x005f1940
int Sprite::LayerBlend(int layer)
{
    int start = PeekShort(data, 3 + layer * 2) & 0xffff;
    return (unsigned char)(data[start + 3] & 0xff);
}

// FUNCTION: GC471 0x005f1990
int Sprite::FrameCount()
{
    return PeekShort(data, 0) & 0xffff;
}

// FUNCTION: GC471 0x005f19c0
int Sprite::FindKey(int layer, int channel, int frame)
{
    int startNo = PeekShort(data, 3 + layer * 2) & 0xffff;
    int atId = (PeekShort(data, startNo + 5 + channel * 2) & 0xffff) + startNo;
    int keysNo = atId + 6;
    int size = KeySize(layer, channel);
    int low = 0;
    int theHigh = PeekShort(data, atId) & 0xffff;
    while (theHigh > low) {
        int middle = (low + theHigh) / 2;
        int order = (PeekShort(data, keysNo + middle * size) & 0xffff) - frame;
        if (order == 0)
            return middle;
        else if (order > 0)
            theHigh = middle;
        else
            low = middle + 1;
    }
    return low - 1;
}

// FUNCTION: GC471 0x005f1ac0
void Sprite::DropChildren()
{
    for (unsigned i = 0; i < children.size(); i++) {
        if (children[i] != NULL) {
            if (manager != NULL)
                manager->Destroy(children[i]);
            children[i] = NULL;
        }
    }
    children.clear();
}

// FUNCTION: GC471 0x005f1b60
bool Sprite::Evaluate(int layer, int channel, int frame, float* values, int count)
{
    int now = ChannelFrame(layer, channel, frame);
    int startNo = PeekShort(data, 3 + layer * 2) & 0xffff;
    int pAt = (PeekShort(data, startNo + 5 + channel * 2) & 0xffff) + startNo;
    int keys = pAt + 6;
    int curSize = KeySize(layer, channel);
    int keyCountInfo = PeekShort(data, pAt) & 0xffff;
    int theIndex = FindKey(layer, channel, now);
    int key = keys + theIndex * curSize;
    int nextData = key + curSize;
    if (theIndex < 0) {
        for (int i = 0; i < count; i++)
            values[i] = PeekFloat(data, nextData + 3 + i * 4);
    } else if (theIndex >= keyCountInfo - 1) {
        for (int i = 0; i < count; i++)
            values[i] = PeekFloat(data, key + 3 + i * 4);
    } else {
        int blend = (unsigned char)(data[key + 2] & 0xff);
        if (blend == 0) {
            for (int i = 0; i < count; i++)
                values[i] = PeekFloat(data, key + 3 + i * 4);
        } else if (blend == 1) {
            int passedNo = now - (PeekShort(data, key) & 0xffff);
            int length = (PeekShort(data, nextData) & 0xffff) - (PeekShort(data, key) & 0xffff);
            for (int i = 0; i < count; i++) {
                float from = PeekFloat(data, key + 3 + i * 4);
                float toId = PeekFloat(data, nextData + 3 + i * 4);
                values[i] = (toId - from) * passedNo / length + from;
            }
        }
    }
    return theIndex >= 0 ? true : false;
}

// FUNCTION: GC471 0x005f1e10
void Sprite::Clear()
{
    listed = false;
    order = 0;
    frame = 0;
    flags = 0;
    speed = 1.0f;
    data = NULL;
    position.Place(0.0f, 0.0f, 0.0f);
    scale.Place(1.0f, 1.0f, 1.0f);
    angle = 0.0f;
    color.Place(1.0f, 1.0f, 1.0f, 1.0f);
    shift.Place(0.0f, 0.0f, 0.0f);
    offset.Place(0.0f, 0.0f, 0.0f);
    turn = 0.0f;
    isChild = false;
    unknown64 = 0;
    unknown68 = false;
    models = NULL;
    pages = NULL;
    manager = NULL;
    before = NULL;
    after = NULL;
    DropChildren();
}

// FUNCTION: GC471 0x005f1f50
void Sprite::Reset()
{
    Clear();
}

// FUNCTION: GC471 0x005f1f70
void Sprite::Draw(const Matrix* facing)
{
    bool curShifted = false;
    int nowId = (int)(frame * speed);
    if (flags & kSpriteLoops) {
        int count = PeekShort(data, 0) & 0xffff;
        nowId %= count;
    }
    Vec3 axis;
    axis.Place(0.0f, 0.0f, 1.0f);
    if (manager == NULL)
        PushWorld(GetDevice());
    float valuesData[5][8];
    float group[5][8];
    Vec3 move;
    int tmpLayerCount = (unsigned char)(data[2] & 0xff);
    for (int curLayer = 0; curLayer < tmpLayerCount; curLayer++) {
        int theStart = PeekShort(data, 3 + curLayer * 2) & 0xffff;
        int kindInfo = (unsigned char)(data[theStart] & 0xff);
        int imageNo = PeekShort(data, theStart + 1);
        bool visibleNo = true;
        for (int channel = 0; channel < 5; channel++) {
            int at = (PeekShort(data, theStart + 5 + channel * 2) & 0xffff) + theStart;
            int tmpKeyCount = PeekShort(data, at) & 0xffff;
            float* out = valuesData[channel];
            if (tmpKeyCount > 0) {
                bool found = Evaluate(curLayer, channel, nowId, out, ValueCount(curLayer, channel));
                if (channel == 0)
                    visibleNo = found;
            } else {
                switch (channel) {
                case 0:
                    for (int i = 0; i < 8; i++)
                        out[i] = 0.0f;
                    break;
                case 1:
                    out[0] = 0.0f;
                    out[1] = 0.0f;
                    out[2] = 0.0f;
                    break;
                case 2:
                    out[0] = 1.0f;
                    out[1] = 1.0f;
                    out[2] = 1.0f;
                    out[3] = 1.0f;
                    break;
                case 3:
                    out[0] = 1.0f;
                    out[1] = 1.0f;
                    break;
                case 4:
                    out[0] = 0.0f;
                    break;
                }
            }
        }
        if ((unsigned char)(data[theStart + 4] & 0xff) == 0) {
            memcpy(group, valuesData, sizeof(group));
            move.Place(0.0f, 0.0f, 0.0f);
            curShifted = false;
        }
        if (kindInfo == 0) {
            float part = valuesData[0][0];
            if (part != 0.0f && shift.x != 0.0f || shift.y != 0.0f || shift.z != 0.0f) {
                move = shift;
                move.Scale(part);
                curShifted = true;
            }
        }
        if (kindInfo == 0 || !visibleNo)
            continue;
        Matrix matrixValue;
        if (curShifted && curLayer > 0 && (unsigned char)(data[theStart + 4] & 0xff) != 0)
            matrixValue.Translation(position.x + move.x, position.y + move.y, position.z + move.z);
        else
            matrixValue.Translation(position.x, position.y, position.z);
        if (facing != NULL)
            matrixValue.Multiply(*facing);
        if (spritesMirrored && !isChild)
            matrixValue.Turn(mirrorAxis, 180.0f);
        if (spritesFlipped && !isChild)
            matrixValue.Turn(flipAxis, 180.0f);
        matrixValue.Turn(axis, angle);
        matrixValue.Stretch(scale.x, scale.y, scale.z, 1.0f);
        bool grouped = false;
        {
            float alpha = valuesData[2][0];
            float red = valuesData[2][1];
            float green = valuesData[2][2];
            float blue = valuesData[2][3];
            if (curLayer > 0 && (unsigned char)(data[theStart + 4] & 0xff) != 0) {
                grouped = true;
                float groupX = group[1][0];
                float oneGroupY = group[1][1];
                matrixValue.Move(groupX, oneGroupY, 0.0f);
                if (offset.x != 0.0f || offset.y != 0.0f || offset.z != 0.0f)
                    matrixValue.Move(offset.x, offset.y, offset.z);
                float groupAlpha = group[2][0];
                float groupRed = group[2][1];
                float theGroupGreen = group[2][2];
                float groupBlueNo = group[2][3];
                alpha = groupAlpha * alpha;
                red = groupRed * red;
                green = theGroupGreen * green;
                blue = groupBlueNo * blue;
                float groupWidth = group[3][0];
                float theGroupHeight = group[3][1];
                matrixValue.Stretch(groupWidth, theGroupHeight, 1.0f, 1.0f);
                float oneGroupAngle = group[4][0];
                matrixValue.Turn(axis, oneGroupAngle);
            }
            red *= color.r;
            green *= color.g;
            blue *= color.b;
            alpha *= color.a;
            float xData = valuesData[1][0];
            float y = valuesData[1][1];
            matrixValue.Move(xData, y, 0.0f);
            if (!grouped && (offset.x != 0.0f || offset.y != 0.0f || offset.z != 0.0f))
                matrixValue.Move(offset.x, offset.y, offset.z);
            float widthNo = valuesData[3][0];
            float heightNo = valuesData[3][1];
            matrixValue.Stretch(widthNo, heightNo, 1.0f, 1.0f);
            float theLayerAngle = valuesData[4][0];
            matrixValue.Turn(axis, theLayerAngle + turn);
            if (manager == NULL)
                SetWorld(GetDevice(), (D3DXMATRIX*)&matrixValue, 0);
            int pBlend = LayerBlend(curLayer);
            if (manager == NULL && pBlend == 1)
                SetStates(6, 4, 1);
            switch (kindInfo) {
            case 0:
                break;
            case 1:
                break;
            case 2: {
                int rectIndex = (int)valuesData[0][0];
                int rectWidth = (int)valuesData[0][1];
                int rectHeight = (int)valuesData[0][2];
                float hideXId = valuesData[0][3];
                float centerXNo = valuesData[0][4];
                float hideYId = valuesData[0][5];
                float centerYId = valuesData[0][6];
                if (imageNo >= 0 && pages != NULL) {
                    SpritePage* pageNo = &pages[imageNo];
                    Texture* sheet = pageNo->texture;
                    if (sheet != NULL) {
                        SpriteRect* rect = &pageNo->rects[rectIndex];
                        if (rectWidth < 0 || rectHeight < 0) {
                            rectWidth = rect->width;
                            rectHeight = rect->height;
                        }
                        if (hideXId == 0.0f && hideYId == 0.0f) {
                            Texture* textureId = pages[imageNo].texture;
                            SpriteRect* from = pages[imageNo].Rect(rectIndex);
                            int rgba = PackColor(red, green, blue, alpha);
                            if (manager == NULL) {
                                DrawImage(GetDevice(), textureId, -rectWidth / 2.0f, -rectHeight / 2.0f, (float)rectWidth, (float)rectHeight, (float)from->x, (float)from->y, (float)from->width, (float)from->height, DEVICE_COLOR(rgba), false);
                            } else {
                                if (isChild == true) {
                                    Matrix whole;
                                    whole.Copy(parent);
                                    whole.Multiply(matrixValue);
                                    matrixValue.Copy(whole);
                                }
                                manager->Queue(textureId, matrixValue, pBlend, -rectWidth / 2.0f, -rectHeight / 2.0f, (float)rectWidth, (float)rectHeight, (float)from->x, (float)from->y, (float)from->width, (float)from->height, DEVICE_COLOR(rgba), false);
                            }
                        } else {
                            // Worked out but never drawn in 4.71.
                            float leftId = -rectWidth / 2.0f;
                            float aTop = -rectHeight / 2.0f;
                            float fullWidthId = (float)rectWidth;
                            float fullHeight = (float)rectHeight;
                            float middleXId = fullWidthId * centerXNo;
                            float hiddenXValue = (1.0f - abs(hideXId)) * fullWidthId;
                            float pHiddenU = rect->width * (1.0f - abs(hideXId));
                            float theX1 = leftId;
                            float width1 = fullWidthId;
                            float myU1 = (float)rect->x;
                            float myX2 = leftId;
                            float newWidth2 = fullWidthId;
                            float u2 = (float)rect->x;
                            float uWidthData = (float)rect->width;
                            if (hideXId > 0.0f) {
                                theX1 = leftId + fullWidthId - middleXId;
                                width1 = middleXId - hiddenXValue;
                                myU1 = rect->x + pHiddenU;
                                myX2 = fullWidthId - hiddenXValue + leftId;
                                newWidth2 = hiddenXValue;
                                u2 = rect->x + (rect->width - pHiddenU);
                                uWidthData = pHiddenU;
                            } else if (hideXId < 0.0f) {
                                theX1 = leftId + hiddenXValue;
                                width1 = middleXId - hiddenXValue;
                                myU1 = rect->x + pHiddenU;
                                myX2 = leftId;
                                newWidth2 = hiddenXValue;
                                u2 = (float)rect->x;
                                uWidthData = pHiddenU;
                            }
                            float pMiddleY = fullHeight * centerYId;
                            float hiddenYNow = (1.0f - abs(hideYId)) * fullHeight;
                            float oneHiddenV = rect->height * (1.0f - abs(hideYId));
                            float y1 = aTop;
                            float myHeight1 = fullHeight;
                            float curV1 = (float)rect->y;
                            float y2Info = aTop;
                            float myHeight2 = fullHeight;
                            float v2Ref = (float)rect->y;
                            float theVHeight = (float)rect->height;
                            if (hideYId > 0.0f) {
                                y1 = aTop + fullHeight - pMiddleY;
                                myHeight1 = pMiddleY - hiddenYNow;
                                curV1 = rect->y + oneHiddenV;
                                y2Info = fullHeight - hiddenYNow + aTop;
                                myHeight2 = hiddenYNow;
                                v2Ref = rect->y + (rect->height - oneHiddenV);
                                theVHeight = oneHiddenV;
                            } else if (hideYId < 0.0f) {
                                y1 = aTop + hiddenYNow;
                                myHeight1 = pMiddleY - hiddenYNow;
                                curV1 = rect->y + oneHiddenV;
                                y2Info = aTop;
                                myHeight2 = hiddenYNow;
                                v2Ref = (float)rect->y;
                                theVHeight = oneHiddenV;
                            }
                            if (hideXId != 0.0f || hideYId != 0.0f) {
                                float cornerUNo = (float)(hideXId != 0.0f ? 0 : rect->width);
                                float cornerV = (float)(hideYId != 0.0f ? 0 : rect->height);
                            }
                        }
                    }
                }
                break;
            }
            case 3: {
                int sizeX = (int)valuesData[0][1];
                int curSizeY = (int)valuesData[0][2];
                break;
            }
            case 4:
                break;
            case 5:
                if (valuesData[0][0] == 0.0f && curLayer < (int)children.size() && children[curLayer] != NULL) {
                    int childNow = ChannelFrame(curLayer, 0, nowId);
                    children[curLayer]->frame = (int)(childNow - valuesData[0][2] + valuesData[0][1]);
                    if (manager != NULL)
                        children[curLayer]->parent.Copy(matrixValue);
                    children[curLayer]->Draw(NULL);
                }
                break;
            case 6: {
                float unknownNo = valuesData[0][0];
                int number = (int)valuesData[0][1];
                break;
            }
            }
            if (manager == NULL && pBlend == 1)
                SetStates(6, 4, 5);
        }
    }
    if (manager == NULL)
        PopWorld(GetDevice());
}

// FUNCTION: GC471 0x005f3360
void Sprite::MakeChildren()
{
    int layerCount = (unsigned char)(data[2] & 0xff);
    DropChildren();
    children.resize(layerCount, NULL);
    for (int i = 0; i < layerCount; i++) {
        int start = PeekShort(data, 3 + i * 2) & 0xffff;
        int pKind = (unsigned char)(data[start] & 0xff);
        int indexId = PeekShort(data, start + 1);
        switch (pKind) {
        default:
            break;
            break;
        case 5:
            if (manager != NULL) {
                children[i] = manager->Make(bank, indexId, flags, 0, 0, 0, false);
                if (children[i] != NULL) {
                    children[i]->isChild = true;
                    children[i]->frame = 0;
                    children[i]->models = models;
                    children[i]->pages = pages;
                    children[i]->color.Set(color);
                }
            }
            break;
        }
    }
}

// FUNCTION: GC471 0x00436030
SpriteRect* SpritePage::Rect(int index)
{
    return &rects[index];
}

// FUNCTION: GC471 0x00436150
Sprite::~Sprite()
{
}

// FUNCTION: GC471 0x00436170
Sprite::Sprite()
{
}

// FUNCTION: GC471 0x004367f0
IDirect3DTexture9* Texture::Data()
{
    return texture;
}

// FUNCTION: GC471 0x00436840
SpriteManager::SpriteManager()
{
}

// FUNCTION: GC471 0x00436950
SpriteManager* Sprites()
{
    static SpriteManager manager;
    return &manager;
}

// FUNCTION: GC471 0x0043b7d0
void Sprite::MoveTo(float x, float y, float z)
{
    position.x = x;
    position.y = y;
    position.z = z;
}

// FUNCTION: GC471 0x005d7e40
void SpritePage::Init()
{
    count = 0;
    image = -1;
    rects = NULL;
    texture = NULL;
}

// FUNCTION: GC471 0x005d7e80
void SpritePage::Release()
{
    count = 0;
    image = -1;
    if (rects != NULL) {
        if (rects != NULL) {
            delete[] rects;
            rects = NULL;
        }
        rects = NULL;
    }
    texture = NULL;
}

// FUNCTION: GC471 0x005d7ef0
bool SpritePage::Load(const char* data, int at)
{
    Release();
    const char* pFrom = data;
    int here = at;
    image = PeekShort(pFrom, here);
    count = PeekShort(pFrom, here + 2);
    here += 4;
    rects = new SpriteRect[count];
    for (int i = 0; i < count; i++) {
        rects[i].x = PeekShort(pFrom, here);
        rects[i].y = PeekShort(pFrom, here + 2);
        rects[i].width = PeekShort(pFrom, here + 4);
        rects[i].height = PeekShort(pFrom, here + 6);
        here += 8;
    }
    return true;
}

// FUNCTION: GC471 0x005d8030
int LoadPages(SpritePage* pages, int first, const char* data, Texture* textures, int firstTexture)
{
    int loaded = 0;
    int at = 0;
    int count = PeekShort(data, at + 4);
    at += 6;
    for (int i = 0; i < count; i++) {
        int start = PeekInt(data, at + i * 4);
        SpritePage* page = &pages[first + i];
        page->Load(data, start);
        if (page->image >= 0)
            page->texture = &textures[firstTexture + page->image];
        loaded++;
    }
    return loaded;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x004369d0 ??_GSpriteManager@@UAEPAXI@Z
// FUNCTION: GC471 0x004368f0 ??1SpriteManager@@UAE@XZ
