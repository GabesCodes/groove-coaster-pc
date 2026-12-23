/**
 * @file
 * The panel over the course: numbers, gauge, chains, names, song title and staff roll. See `signs.h` and `draw.h`.
 */
#include <windows.h>
#include <math.h>
#include "signs.h"
#include "judge.h"
#include "score.h"

/**
 * A check that release builds leave out. It still shifts the compiler's choice of registers.
 * @param x  What should be true. Nothing happens if it is not.
 */
#define CHECK(x) (void)((x) || false)
/**
 * Frees an array and sets the pointer to NULL.
 * @param p  The pointer.
 */
#define DELETE_ARRAY(p) if (p) { delete[] (p); (p) = NULL; }

/** Draws numbers, for DrawNumber(). */
// GLOBAL: GC471 0x007f24ec
NumberRenderer* numberRenderer;
/** Draws the gauge, for DrawGauge(). Exists only during a song. */
// GLOBAL: GC471 0x007f24e8
GaugeRenderer* gaugeRenderer;

/** Where a digit is in the texture `game.dds`. */
struct NumberCell {
    float u,                       ///< Left edge, 0 to 1.
          v;                       ///< Top edge, 0 to 1.
};
/** The large digits 0 to 9. They have no comma: the last entry is empty. */
// GLOBAL: GC471 0x0077f940
static NumberCell kLargeCells[11] = {
    {0.671875f, 0.1875f}, {0.703125f, 0.1875f}, {0.734375f, 0.1875f}, {0.765625f, 0.1875f}, {0.796875f, 0.1875f}, {0.828125f, 0.1875f},
    {0.859375f, 0.1875f}, {0.890625f, 0.1875f}, {0.921875f, 0.1875f}, {0.953125f, 0.1875f}, {0.0f, 0.0f},
};
/** The small digits 0 to 9 and the comma. */
// GLOBAL: GC471 0x0077f998
static NumberCell kSmallCells[11] = {
    {0.671875f, 0.0f}, {0.6875f, 0.0f}, {0.703125f, 0.0f}, {0.71875f, 0.0f}, {0.734375f, 0.0f}, {0.75f, 0.0f},
    {0.765625f, 0.0f}, {0.78125f, 0.0f}, {0.796875f, 0.0f}, {0.8125f, 0.0f}, {0.828125f, 0.09375f},
};

/** Size of an item picture on the screen, in pixels. */
struct ItemPlace {
    float width,                   ///< Width.
          height;                  ///< Height.
};
/** Size for each kind of picture, by the `kind` of ItemTexture(). */
// GLOBAL: GC471 0x006cf628
static const ItemPlace kItemSizes[13] = {
    {128.0f, 128.0f}, {60.0f, 60.0f}, {32.0f, 32.0f}, {128.0f, 128.0f}, {32.0f, 32.0f}, {128.0f, 128.0f}, {64.0f, 32.0f},
    {256.0f, 32.0f}, {256.0f, 64.0f}, {128.0f, 128.0f}, {32.0f, 32.0f}, {84.0f, 40.0f}, {106.0f, 32.0f},
};
/** The part of an item file that is one picture. Many files hold a large and a small one. 0 to 1 each. */
struct ItemPart {
    float left,                    ///< Left edge.
          top,                     ///< Top edge.
          right,                   ///< Right edge.
          bottom;                  ///< Bottom edge.
};
/** Which part each kind of picture is, by the `kind` of ItemTexture(). */
// GLOBAL: GC471 0x006cf690
static const ItemPart kItemParts[13] = {
    {0.0f, 0.0f, 0.5f, 1.0f}, {0.5f, 0.25f, 0.734375f, 0.71875f}, {0.5f, 0.0f, 0.625f, 0.25f}, {0.0f, 0.0f, 0.5f, 1.0f},
    {0.5f, 0.0f, 0.625f, 0.25f}, {0.0f, 0.0f, 0.5f, 1.0f}, {0.5f, 0.0f, 0.75f, 0.25f}, {0.0f, 0.0f, 1.0f, 1.0f},
    {0.0f, 0.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.5f, 1.0f}, {0.5f, 0.0f, 0.625f, 0.25f}, {0.0f, 0.0f, 0.671875f, 0.328125f},
    {0.0f, 0.3203125f, 0.84375f, 0.5859375f},
};

/** A place on the screen, in pixels. */
struct ChainPlace {
    float x,                       ///< From the left.
          y;                       ///< From the top.
};
/**
 * Where the chains are shown: that of the right controller, of the left one, and of both. With one controller the
 * first.
 */
// GLOBAL: GC471 0x006e86d0
static const ChainPlace kChainPlaces[3] = {{470.0f, 467.0f}, {74.0f, 467.0f}, {240.0f, 179.0f}};
/** Size of a chain number right after it has changed. It shrinks to 1. */
// GLOBAL: GC471 0x006e8700
static const float kChainSize = 1.4f;
/** How much larger the flash of a new hundred begins, for each hundred up to 1000. */
// GLOBAL: GC471 0x006e8704
static const float kFlashGrow = 0.3f;
/** A glow around a long chain, in time with the beat. */
struct ChainGlow {
    float count;                   ///< From this chain on.
    float grow;                    ///< How much larger than the number it gets before the next beat.
    float alpha;                   ///< How strong it is on the beat, 0 to 1.
};
/** The three glows. They add up, so that a chain of 1000 has all of them. */
// GLOBAL: GC471 0x006e8708
static const ChainGlow kChainGlows[3] = {{100.0f, 0.2f, 0.6f}, {500.0f, 0.4f, 0.4f}, {1000.0f, 0.5f, 0.2f}};

/**
 * The picture of an item, avatar, title and so on, see the description in `resource.h`.
 * @param item  Id in its list.
 * @param size  Kind of picture, 0 to 12, despite the name.
 * @return The texture, or NULL until it is loaded.
 * @callers DrawItem(), SignSet::Load()
 */
// EXTERN: GC471 0x00567e90
IDirect3DTexture9* ItemTexture(unsigned item, int size);

/** A corner of a picture. */
struct QuadVertex {
    float x,                       ///< To the right, in pixels.
          y,                       ///< Downward, in pixels.
          z;                       ///< Always 0.
    D3DCOLOR color;                ///< ARGB color, multiplied with the picture.
    float u,                       ///< Place in the texture from the left, 0 to 1.
          v;                       ///< The same from the top.
};

// FUNCTION: GC471 0x005cc060
void DrawNumber(int value, int digits, float x, float y, const D3DXVECTOR4* color, int flags, float scaleX, float scaleY)
{
    D3DXHANDLE sizeHandleNo = numberRenderer->constants->GetConstantByName(NULL, "s_fontsize");
    D3DXHANDLE curOffsetHandle = numberRenderer->constants->GetConstantByName(NULL, "s_offset");
    D3DXHANDLE colorHandleNo = numberRenderer->constants->GetConstantByName(NULL, "s_color");
    D3DXHANDLE numberHandleNow = numberRenderer->constants->GetConstantByName(NULL, "s_number");
    D3DXHANDLE myCellHandle = numberRenderer->constants->GetConstantByName(NULL, "s_uvconst");
    D3DXHANDLE cellsHandleId = numberRenderer->constants->GetConstantByName(NULL, "s_uvarray");
    int shapesValue = 0;
    int myZeros = flags & kNumberZeros;
    // From right to left, so the last digit is the first entry.
    float numbers[10];
    float* myAt = numbers;
    for (int i = 0; i < digits && myAt < &numbers[10]; i++) {
        if ((flags & kNumberCommas) && i != 0 && i % 3 == 0 && (value != 0 || myZeros)) {
            if (myAt == &numbers[9])
                break;
            *myAt = 10.0f;
            shapesValue += 2;
            myAt++;
        }
        if (value != 0) {
            *myAt = (float)(value % 10);
            value /= 10;
            shapesValue += 2;
            myAt++;
        } else if (myZeros || i == 0) {
            *myAt = 0.0f;
            shapesValue += 2;
            myAt++;
        } else {
            *myAt = -1.0f;
            myAt++;
        }
    }
    float cellWidthId = 0.0f;
    float cellHeightValue = 0.0f;
    numberRenderer->constants->SetVector(GetDevice(), colorHandleNo, color);
    numberRenderer->constants->SetFloatArray(GetDevice(), numberHandleNow, numbers, 10);
    if (flags & kNumberLarge) {
        cellWidthId = 30.0f;
        cellHeightValue = 32.0f;
        numberRenderer->constants->SetVector(GetDevice(), sizeHandleNo, &D3DXVECTOR4(cellWidthId * scaleX, cellHeightValue * scaleY, 0.0f, 0.0f));
        numberRenderer->constants->SetVector(GetDevice(), myCellHandle, &D3DXVECTOR4(0.03125f, 0.0625f, 0.0f, 0.0f));
        numberRenderer->constants->SetFloatArray(GetDevice(), cellsHandleId, (const float*)kLargeCells, 22);
    } else {
        cellWidthId = 14.0f;
        cellHeightValue = 16.0f;
        numberRenderer->constants->SetVector(GetDevice(), sizeHandleNo, &D3DXVECTOR4(cellWidthId * scaleX, cellHeightValue * scaleY, 0.0f, 0.0f));
        numberRenderer->constants->SetVector(GetDevice(), myCellHandle, &D3DXVECTOR4(0.015625f, 0.03125f, 0.0f, 0.0f));
        numberRenderer->constants->SetFloatArray(GetDevice(), cellsHandleId, (const float*)kSmallCells, 22);
    }
    if (myZeros) {
        x -= (10 - shapesValue / 2) * cellWidthId;
    } else {
        x -= (10 - shapesValue / 2) * cellWidthId;
        x += (digits - shapesValue / 2) * cellWidthId;
    }
    if (flags & kNumberCentered) {
        float extraX = cellWidthId * scaleX - cellWidthId;
        float extraYNo = cellHeightValue * scaleY - cellHeightValue;
        float left = x - extraX * 10.0f + shapesValue / 2 * extraX / 2.0f;
        float topId = y - extraYNo / 2.0f;
        numberRenderer->constants->SetVector(GetDevice(), curOffsetHandle, &D3DXVECTOR4(left - 0.5f, topId - 0.5f, 0.0f, 0.0f));
    } else {
        numberRenderer->constants->SetVector(GetDevice(), curOffsetHandle, &D3DXVECTOR4(x - 0.5f, y - 0.5f, 0.0f, 0.0f));
    }
    D3DXMATRIX worldRef;
    D3DXMATRIX viewItem;
    D3DXMATRIX curProjection;
    D3DXMATRIX curAll;
    GetDevice()->GetTransform(D3DTS_PROJECTION, &curProjection);
    GetDevice()->GetTransform(D3DTS_VIEW, &viewItem);
    GetDevice()->GetTransform(D3DTS_WORLD, &worldRef);
    curAll = worldRef * viewItem * curProjection;
    numberRenderer->constants->SetMatrix(GetDevice(), numberRenderer->transform, &curAll);
    GetDevice()->SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);
    GetDevice()->SetPixelShader(NULL);
    GetDevice()->SetStreamSource(0, numberRenderer->corners, 0, 20);
    GetDevice()->SetVertexShader(numberRenderer->shader);
    GetDevice()->DrawPrimitive(D3DPT_TRIANGLELIST, 0, shapesValue);
    GetDevice()->SetStreamSource(0, NULL, 0, 0);
    GetDevice()->SetVertexShader(NULL);
}

// FUNCTION: GC471 0x005cce40
void DrawGauge(float part, float beatRest, float glow)
{
    D3DXHANDLE handle = gaugeRenderer->constants->GetConstantByName(NULL, "s_pow");
    gaugeRenderer->constants->SetVector(GetDevice(), handle, &D3DXVECTOR4(part * 560.0f, part * 0.546875f, beatRest, glow));
    D3DXMATRIX world;
    D3DXMATRIX view;
    D3DXMATRIX projection;
    D3DXMATRIX theAll;
    GetDevice()->GetTransform(D3DTS_PROJECTION, &projection);
    GetDevice()->GetTransform(D3DTS_VIEW, &view);
    GetDevice()->GetTransform(D3DTS_WORLD, &world);
    theAll = world * view * projection;
    gaugeRenderer->constants->SetMatrix(GetDevice(), gaugeRenderer->transform, &theAll);
    GetDevice()->SetVertexShader(gaugeRenderer->shader);
    GetDevice()->SetStreamSource(0, gaugeRenderer->corners, 0, 32);
    GetDevice()->SetVertexDeclaration(gaugeRenderer->layout);
    GetDevice()->DrawPrimitive(D3DPT_TRIANGLELIST, 0, 10);
    GetDevice()->SetStreamSource(0, NULL, 0, 0);
    GetDevice()->SetVertexShader(NULL);
    GetDevice()->SetVertexDeclaration(NULL);
}

// FUNCTION: GC471 0x00579ce0
void DrawLineList(IDirect3DDevice9* device, int count, const D3DXVECTOR3* from, const D3DXVECTOR3* to, D3DCOLOR first, D3DCOLOR second)
{
    device->SetFVF(kFlatFormat);
    FlatVertex* vertices = new FlatVertex[count * 2];
    for (int i = 0; i < count; i++) {
        vertices[i * 2].x = from[i].x;
        vertices[i * 2].y = from[i].y;
        vertices[i * 2].z = from[i].z;
        vertices[i * 2].color = first;
        vertices[i * 2 + 1].x = to[i].x;
        vertices[i * 2 + 1].y = to[i].y;
        vertices[i * 2 + 1].z = to[i].z;
        vertices[i * 2 + 1].color = second;
    }
    device->DrawPrimitiveUP(D3DPT_LINELIST, count, vertices, sizeof(FlatVertex));
    DELETE_ARRAY(vertices);
}

// FUNCTION: GC471 0x00579860
void DrawArc(IDirect3DDevice9* device, D3DXVECTOR3 place, float radius, float start, float sweep, D3DCOLOR color, int sides, float width, bool fade)
{
    CHECK(sides < 256);
    device->SetFVF(kFlatFormat);
    FlatVertex verticesNo[512];
    float angle = start;
    float stepId = (sweep - start) / sides;
    for (int i = 0; i < sides + 1; i++) {
        D3DCOLOR shadeNo = color;
        if (fade) {
            unsigned char alpha = (unsigned char)((shadeNo >> 24) & 0xff);
            alpha = (unsigned char)((float)alpha * (i + 1) / (sides + 1));
            shadeNo = ((alpha & 0xff) << 24) | (shadeNo & 0xffffff);
        }
        verticesNo[i * 2].x = cos(angle) * (radius + width / 2.0f) + place.x;
        verticesNo[i * 2].y = sin(angle) * (radius + width / 2.0f) + place.y;
        verticesNo[i * 2].z = place.z;
        verticesNo[i * 2].color = shadeNo;
        verticesNo[i * 2 + 1].x = cos(angle) * (radius - width / 2.0f) + place.x;
        verticesNo[i * 2 + 1].y = sin(angle) * (radius - width / 2.0f) + place.y;
        verticesNo[i * 2 + 1].z = place.z;
        verticesNo[i * 2 + 1].color = shadeNo;
        angle += stepId;
    }
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, sides * 2, verticesNo, sizeof(FlatVertex));
}

// FUNCTION: GC471 0x00579b00
void DrawCircle(IDirect3DDevice9* device, D3DXVECTOR3 place, float radius, D3DCOLOR color, int sides, float width)
{
    CHECK(sides < 256);
    device->SetFVF(kFlatFormat);
    FlatVertex verticesNo[512];
    float angle = 0.0f;
    float stepId = 360.0f / sides * 0.01745329238474369f;
    for (int i = 0; i < sides + 1; i++) {
        verticesNo[i * 2].x = cos(angle) * (radius - width / 2.0f) + place.x;
        verticesNo[i * 2].y = sin(angle) * (radius - width / 2.0f) + place.y;
        verticesNo[i * 2].z = place.z;
        verticesNo[i * 2].color = color;
        verticesNo[i * 2 + 1].x = cos(angle) * (radius + width / 2.0f) + place.x;
        verticesNo[i * 2 + 1].y = sin(angle) * (radius + width / 2.0f) + place.y;
        verticesNo[i * 2 + 1].z = place.z;
        verticesNo[i * 2 + 1].color = color;
        angle -= stepId;
    }
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, sides * 2, verticesNo, sizeof(FlatVertex));
}

// FUNCTION: GC471 0x00568580
void DrawItem(int item, float x, float y, int size, float scale, float alpha)
{
    IDirect3DTexture9* texture = ItemTexture(item, size);
    if (texture != NULL) {
        float widthNo = kItemSizes[size].width * scale;
        float heightNo = kItemSizes[size].height * scale;
        x -= widthNo * 0.5f - 0.1f;
        y -= heightNo * 0.5f - 0.1f;
        D3DSURFACE_DESC desc;
        texture->GetLevelDesc(0, &desc);
        float shiftUId = 1.0f / desc.Width * 0.1f;
        float shiftVNo = 1.0f / desc.Height * 0.1f;
        GetDevice()->SetFVF(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        D3DCOLOR theColor = ((int)(alpha * 255.0f) << 24) | 0xffffff;
        QuadVertex vertices[4] = {
            {x, y, 0.0f, theColor, kItemParts[size].left + shiftUId, kItemParts[size].top + shiftVNo},
            {x + widthNo, y, 0.0f, theColor, kItemParts[size].right + shiftUId, kItemParts[size].top + shiftVNo},
            {x, y + heightNo, 0.0f, theColor, kItemParts[size].left + shiftUId, kItemParts[size].bottom + shiftVNo},
            {x + widthNo, y + heightNo, 0.0f, theColor, kItemParts[size].right + shiftUId, kItemParts[size].bottom + shiftVNo},
        };
        GetDevice()->SetTexture(0, texture);
        if (1.0f == scale) {
            GetDevice()->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
            GetDevice()->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        } else {
            GetDevice()->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            GetDevice()->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        }
        GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(QuadVertex));
        GetDevice()->SetTexture(0, NULL);
    }
}

// FUNCTION: GC471 0x005e15b0
void Picture::Draw(IDirect3DDevice9* device, int color)
{
    if (shown)
        DrawImage(device, texture, x, y, width, height, fromX, fromY, fromWidth, fromHeight, color, true);
}

// FUNCTION: GC471 0x005e3ec0
void SignSet::DrawPanel(float beatRest, const float* gauges, const int* scores, const std::vector<ChainSign>& chains, int shields, int breaks)
{
    int player = Options()->localPlayer;
    if (Options()->itemMode != 0) {
        if (Options()->itemMode == 1 || Options()->itemMode == 11 || Options()->itemMode == 20)
            DrawItem(Options()->itemMode, 394.0f, 130.0f, 4, 1.0f, 1.0f);
        else
            DrawItem(Options()->itemMode, 440.0f, 130.0f, 4, 1.0f, 1.0f);
    }
    sheets[2].Bind(GetDevice());
    parts[7].Draw(GetDevice(), -1);
    if (Options()->controllers == 6)
        parts[8].Draw(GetDevice(), -1);
    sheets[2].Unbind(GetDevice());
    sheets[0].Bind(GetDevice());
    if (Options()->controllers == 6)
        parts[9].Draw(GetDevice(), -1);
    if (Options()->controllers != 5 && Options()->controllers != 6) {
        parts[0].Draw(GetDevice(), -1);
        DrawNumber(Options()->StageCount() - Options()->StagesLeft() + 1, 1, 80.0f, 79.0f, &D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f), kNumberLarge, 1.0f, 1.0f);
        DrawNumber(Options()->StageCount(), 1, 117.0f, 93.0f, &D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f), 0, 1.0f, 1.0f);
    }
    if (Options()->controllers != 6) {
        float myPulse = 0.0f;
        float glow = 0.0f;
        if (gauges[player] >= 70.0f) {
            myPulse = beatRest;
            glow = 1.0f;
            if (gauges[player] >= 100.0f)
                glow = myPulse;
        }
        DrawGauge(gauges[player] / 100.0f, myPulse, glow);
    }
    if (Options()->controllers != 5 && Options()->controllers != 6)
        parts[1].Draw(GetDevice(), -1);
    if (Options()->controllers != 6) {
        parts[2].Draw(GetDevice(), -1);
        DrawNumber(scores[player], 7, 562.0f, 123.0f, &D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f), kNumberZeros | kNumberCommas, 1.0f, 1.0f);
    }
    if (Options()->itemMode == 1 || Options()->itemMode == 11) {
        parts[19].Draw(GetDevice(), -1);
        DrawNumber(shields, 2, 424.0f, 123.0f, &D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f), kNumberZeros, 1.0f, 1.0f);
    }
    if (Options()->itemMode == 20) {
        parts[19].Draw(GetDevice(), -1);
        DrawNumber(breaks, 2, 424.0f, 123.0f, &D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f), kNumberZeros, 1.0f, 1.0f);
    }
    if (Options()->controllers != 6) {
        unsigned count = min(min(chainMemory.size(), chains.size()), 3);
        for (unsigned i = 0; i < count; i++) {
            unsigned* flash = &chainMemory[i].flash;
            int* thisLast = &chainMemory[i].count;
            int chain = chains[i].count;
            float fade = chains[i].size;
            if (chain >= 2) {
                float size = kChainSize - (kChainSize - 1.0f) * fade;
                float xId = kChainPlaces[i].x;
                float yData = kChainPlaces[i].y;
                parts[i + 3].Draw(GetDevice(), -1);
                DrawNumber(chain, 4, xId, yData, &D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f), kNumberLarge | kNumberCentered, size, size);
                for (unsigned j = 0; j < 3; j++) {
                    if (chain >= kChainGlows[j].count) {
                        float alpha;
                        float glowSize = (1.0f + kChainGlows[j].grow * (1.0f - beatRest * beatRest)) * size;
                        alpha = kChainGlows[j].alpha * beatRest;
                        DrawNumber(chain, 4, xId, yData, &D3DXVECTOR4(1.0f, 1.0f, 1.0f, alpha), kNumberLarge | kNumberCentered, glowSize, glowSize);
                    }
                }
                if (chain > *thisLast && *thisLast > 0 && chain / 100 != *thisLast / 100)
                    *flash = 30;
                if (*flash > 0) {
                    float flashAlphaNo;
                    int curHundred;
                    float flashSizeLocal;
                    unsigned curLevel = min(10, chain / 100);
                    float middleYId;
                    curHundred = chain / 100 * 100;
                    flashSizeLocal = (1.0f + curLevel * kFlashGrow * *flash / 30.0f) * kChainSize;
                    flashAlphaNo = 1.0f * (*flash / 30.0f);
                    DrawNumber(curHundred, 4, xId, yData, &D3DXVECTOR4(1.0f, 1.0f, 1.0f, flashAlphaNo), kNumberLarge | kNumberCentered, flashSizeLocal, flashSizeLocal);
                    sheets[0].Unbind(GetDevice());
                    float part = 1.0f - *flash / 30.0f;
                    float middleXValue = ScreenWidth() / 2.0f;
                    middleYId = ScreenHeight() / 2.0f;
                    D3DXVECTOR3 fromRef[12];
                    D3DXVECTOR3 curTo[12];
                    for (int k = 0; k < 3; k++) {
                        fromRef[k * 4] = curTo[k * 4 + 3] = D3DXVECTOR3(middleXValue - middleYId * 1.75f * part, middleYId - middleYId * part, 0.0f);
                        curTo[k * 4] = fromRef[k * 4 + 1] = D3DXVECTOR3(middleXValue + middleYId * 1.75f * part, middleYId - middleYId * part, 0.0f);
                        curTo[k * 4 + 1] = fromRef[k * 4 + 2] = D3DXVECTOR3(middleXValue + middleYId * 1.75f * part, middleYId + middleYId * part, 0.0f);
                        curTo[k * 4 + 2] = fromRef[k * 4 + 3] = D3DXVECTOR3(middleXValue - middleYId * 1.75f * part, middleYId + middleYId * part, 0.0f);
                        part += 0.1f;
                    }
                    DrawLineList(GetDevice(), 4, &fromRef[0], &curTo[0], 0x80ffffff, 0x80ffffff);
                    DrawLineList(GetDevice(), 4, &fromRef[4], &curTo[4], 0xb0ffffff, 0xb0ffffff);
                    DrawLineList(GetDevice(), 4, &fromRef[8], &curTo[8], 0xffffffff, 0xffffffff);
                    sheets[0].Bind(GetDevice());
                    (*flash)--;
                }
            } else {
                *flash = 0;
            }
            *thisLast = chain;
        }
    }
    if (Options()->controllers == 1 || Options()->controllers == 3) {
        parts[10].Draw(GetDevice(), -1);
        int others;
        if ((others = Options()->players - 1) < 0)
            others = 0;
        parts[others + 11].Draw(GetDevice(), -1);
        int meNo = Options()->localPlayer;
        int place = Stages()->Score(meNo)->Place();
        parts[place + 15].Draw(GetDevice(), -1);
    }
    sheets[0].Unbind(GetDevice());
}

// FUNCTION: GC471 0x005e1fa0
void SignSet::DrawPlayer(int frame)
{
    if (Options()->controllers != 5 && Options()->controllers != 6) {
        int player = Options()->localPlayer;
        if (sheets[0].Data() != NULL)
            DrawImage(GetDevice(), &sheets[0], 249.0f, 38.0f, 208.0f, 16.0f, 288.0f, 272.0f, 208.0f, 16.0f, -1, false);
        float shown = 1.0f;
        if (names[player].Data() != NULL)
            DrawImage(GetDevice(), &names[player], 260.0f, 57.0f, names[player].Width() * 0.5f, names[player].Height() * shown * 0.5f, 0.0f, names[player].Height() * (1.0f - shown), (float)names[player].Width(), names[player].Height() * shown, -1, false);
        if (ranks[player].Data() != NULL)
            DrawImage(GetDevice(), &ranks[player], 363.0f, 54.0f, ranks[player].Width() * 0.5f, ranks[player].Height() * shown * 0.5f, 0.0f, ranks[player].Height() * (1.0f - shown), (float)ranks[player].Width(), ranks[player].Height() * shown, -1, false);
    }
}

/**
 * Draws a picture that opens from the left in 20 percent of its time, stays for 60, and closes to the right in 20.
 *
 * While it opens, its edge is stretched to a line to the right side of the screen. While it closes, one runs in from
 * the left side.
 * @param texture  The texture.
 * @param length   How long all of it takes, in frames.
 * @param now      Frames since it began.
 * @param x        Place from the left, in pixels.
 * @param y        Place from the top.
 * @param width    Width, on the screen and in the texture.
 * @param height   Height, on the screen and in the texture.
 * @param fromX    Where the picture begins in the texture, from the left.
 * @param fromY    The same from the top.
 * @callers DrawIntro()
 */
// FUNCTION: GC471 0x0063edb0
void DrawSlide(Texture* texture, int length, int now, float x, float y, float width, float height, float fromX, float fromY)
{
    int opens = 0;
    int stays = (int)(length * 0.2f) + opens;
    int closesNo = (int)(length * 0.6f) + stays;
    if (now < stays) {
        float part = (float)(now - opens) / stays;
        DrawImage(GetDevice(), texture, x - 0.1f, y - 0.1f, width * part, height, fromX + 0.1f, fromY + 0.1f, width * part, height, -1, false);
        DrawImage(GetDevice(), texture, x + width * part - 0.1f, y - 0.1f, 720.0f - (x + width * part), height, fromX + width * part + 0.1f, fromY + 0.1f, 1.0f, height, -1, false);
    } else if (now < closesNo) {
        DrawImage(GetDevice(), texture, x - 0.1f, y - 0.1f, width, height, fromX + 0.1f, fromY + 0.1f, width, height, -1, false);
    } else {
        float rest = (float)(now - closesNo) / (length - closesNo);
        DrawImage(GetDevice(), texture, x + width * rest - 0.1f, y - 0.1f, width * (1.0f - rest), height, fromX + width * rest + 0.1f, fromY + 0.1f, width * (1.0f - rest), height, -1, false);
        DrawImage(GetDevice(), texture, -0.1f, y - 0.1f, x + width * rest, height, fromX + width * rest - 1.0f + 0.1f, fromY + 0.1f, 1.0f, height, -1, false);
    }
}

/**
 * Draws a picture of the introduction at its fixed place, see DrawSlide(). Nothing before and after its time.
 * @param kind     0 the song's title, 1 the heading "Player", 2 to 5 the players' names, 6 to 9 their titles, 10 to 13
 *                 their items. Others draw nothing.
 * @param texture  The texture. An empty one draws nothing.
 * @param start    First frame.
 * @param end      Last frame.
 * @param frame    Frame of the song.
 * @callers SignSet::DrawTitle(), SignSet::DrawNames()
 */
// FUNCTION: GC471 0x0063f080
void DrawIntro(int kind, Texture* texture, int start, int end, int frame)
{
    if (texture->Data() == NULL)
        return;
    if (start <= frame && end >= frame) {
        int lengthNo = end - start;
        int now = frame - start;
        switch (kind) {
        case 0:
            DrawSlide(texture, lengthNo, now, 40.0f, 512.0f, 640.0f, 256.0f, 0.0f, 0.0f);
            break;
        case 1:
            DrawSlide(texture, lengthNo, now, 102.0f, 808.0f, (float)texture->Width(), (float)texture->Height(), 0.0f, 0.0f);
            break;
        case 2:
            DrawSlide(texture, lengthNo, now, 234.0f, 806.0f, (float)texture->Width(), (float)texture->Height(), 0.0f, 0.0f);
            break;
        case 3:
            DrawSlide(texture, lengthNo, now, 234.0f, 846.0f, (float)texture->Width(), (float)texture->Height(), 0.0f, 0.0f);
            break;
        case 4:
            DrawSlide(texture, lengthNo, now, 234.0f, 886.0f, (float)texture->Width(), (float)texture->Height(), 0.0f, 0.0f);
            break;
        case 5:
            DrawSlide(texture, lengthNo, now, 234.0f, 926.0f, (float)texture->Width(), (float)texture->Height(), 0.0f, 0.0f);
            break;
        case 6:
            DrawSlide(texture, lengthNo, now, 445.0f, 799.0f, (float)texture->Width(), (float)texture->Height(), 0.0f, 0.0f);
            break;
        case 7:
            DrawSlide(texture, lengthNo, now, 445.0f, 839.0f, (float)texture->Width(), (float)texture->Height(), 0.0f, 0.0f);
            break;
        case 8:
            DrawSlide(texture, lengthNo, now, 445.0f, 879.0f, (float)texture->Width(), (float)texture->Height(), 0.0f, 0.0f);
            break;
        case 9:
            DrawSlide(texture, lengthNo, now, 445.0f, 919.0f, (float)texture->Width(), (float)texture->Height(), 0.0f, 0.0f);
            break;
        case 10:
            DrawSlide(texture, lengthNo, now, 637.0f, 799.0f, 32.0f, 32.0f, 128.0f, 0.0f);
            break;
        case 11:
            DrawSlide(texture, lengthNo, now, 637.0f, 839.0f, 32.0f, 32.0f, 128.0f, 0.0f);
            break;
        case 12:
            DrawSlide(texture, lengthNo, now, 637.0f, 879.0f, 32.0f, 32.0f, 128.0f, 0.0f);
            break;
        case 13:
            DrawSlide(texture, lengthNo, now, 637.0f, 919.0f, 32.0f, 32.0f, 128.0f, 0.0f);
            break;
        }
    }
}

// FUNCTION: GC471 0x005e16a0
void SignSet::DrawTitle(int frame)
{
    DrawIntro(0, &sheets[1], 30, 240, frame);
}

// FUNCTION: GC471 0x005e24d0
void SignSet::DrawNames(int frame)
{
    if (Options()->controllers != 5 && Options()->controllers != 6) {
        DrawIntro(1, &ready, 60, 270, frame);
        for (int i = 0; i < Options()->players; i++) {
            DrawIntro(i + 2, &names[i], 120, 270, frame);
            DrawIntro(i + 6, &ranks[i], 120, 270, frame);
            DrawIntro(i + 10, &marks[i], 120, 270, frame);
        }
    }
}

// FUNCTION: GC471 0x005c6f90
void Subtitle::DrawQuad(float x, float y, float width, float height, float fromX, float fromY, float fromWidth, float fromHeight,
                        D3DCOLOR color, IDirect3DTexture9* texture, bool linear)
{
    GetDevice()->SetFVF(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    QuadVertex vertices[4] = {
        {x, y, 0.0f, color, fromX, fromY},
        {x + width, y, 0.0f, color, fromX + fromWidth, fromY},
        {x, y + height, 0.0f, color, fromX, fromY + fromHeight},
        {x + width, y + height, 0.0f, color, fromX + fromWidth, fromY + fromHeight},
    };
    GetDevice()->SetTexture(0, texture);
    if (linear) {
        GetDevice()->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        GetDevice()->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    } else {
        GetDevice()->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        GetDevice()->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
    }
    GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(QuadVertex));
    GetDevice()->SetTexture(0, NULL);
}

// FUNCTION: GC471 0x005c7160
void Subtitle::DrawLines(int time, int gap)
{
    const int lineDelay = 100;
    const int openTimeNo = 250;
    const int closeTime = 100;
    for (unsigned i = 0; i < lines.size(); i++) {
        if (time >= start + (int)i * lineDelay && time < end + closeTime) {
            IDirect3DTexture9* texture = lines[i]->Data();
            if (texture == NULL)
                continue;
            D3DSURFACE_DESC descItem;
            texture->GetLevelDesc(0, &descItem);
            float theW = (float)descItem.Width;
            float curH = (float)descItem.Height;
            float curLeft = (float)x - baseX;
            curLeft += baseX - theW / 2.0f;
            float top = (float)y - baseY;
            top += i * (gap + curH);
            float widthNo = theW;
            float height = curH;
            float fromXNo = 0.0f;
            float fromY = 0.0f;
            float myFromWidth = 1.0f;
            float fromHeightNo = 1.0f;
            if (time >= end) {
                float closing = (time - end) / 100.0f;
                DrawQuad(curLeft - widthNo * closing * closing * 0.75f - 0.1f, top + height * closing * 0.5f - 0.1f, widthNo + widthNo * closing * closing * 1.5f, height * (1.0f - closing), fromXNo + 0.1f / theW, fromY + 0.1f / curH, myFromWidth, fromHeightNo, 0xffffffff, texture, false);
            } else if (time < start + (int)i * lineDelay + openTimeNo) {
                float opening = (time - (start + (int)i * lineDelay)) / 250.0f;
                DrawQuad(curLeft - 0.1f, top - 0.1f, widthNo * opening, height, fromXNo + 0.1f / theW, fromY + 0.1f / curH, myFromWidth * opening, fromHeightNo, 0xffffffff, texture, false);
                DrawQuad(curLeft + widthNo * opening - 0.1f, top - 0.1f, 720.0f - (curLeft + widthNo * opening), height, myFromWidth * opening + 0.1f / theW, fromY + 0.1f / curH, 1.0f / theW, fromHeightNo, 0xffffffff, texture, false);
            } else {
                DrawQuad(curLeft - 0.1f, top - 0.1f, widthNo, height, fromXNo + 0.1f / theW, fromY + 0.1f / curH, myFromWidth, fromHeightNo, 0xffffffff, texture, false);
            }
        }
    }
}

// FUNCTION: GC471 0x005c7510
void Subtitle::Draw(int time, int gap)
{
    switch (kind) {
    default:
        DrawLines(time, gap);
        break;
    }
}

// FUNCTION: GC471 0x005c6980
void SubtitleSet::Draw(int time)
{
    if (shown == 0)
        return;
    for (unsigned i = 0; i < list.size(); i++)
        list[i]->Draw(time, gap);
}
