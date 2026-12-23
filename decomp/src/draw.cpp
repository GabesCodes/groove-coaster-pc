// Shared drawing helpers: world matrix stack, line buffer and colors.
#include "draw.h"
#include <windows.h>

/** The larger value. Works out its arguments twice. */
#define MAX_OF(a, b) ((a) >= (b) ? (a) : (b))
/** `x`, but not below `low`. */
#define AT_LEAST(x, low) ((x) <= (low) ? (low) : (x))
/** `x`, but not above `high`. */
#define AT_MOST(x, high) ((x) >= (high) ? (high) : (x))
/** The smaller value. Works out its arguments twice. */
#define MIN_OF(a, b) ((a) <= (b) ? (a) : (b))

/** Index of the last entry of #worldStack. -1 when PushWorld() is not in force. */
// GLOBAL: GC471 0x0077c898
int worldDepth = -1;
/** The world matrices that PushWorld() has kept. */
// GLOBAL: GC471 0x0081e870
D3DXMATRIX worldStack[128];
LineRenderer* lineRenderer;

// FUNCTION: GC471 0x0057aac0
void PushWorld(IDirect3DDevice9* device)
{
    worldDepth++;
    device->GetTransform(D3DTS_WORLD, &worldStack[worldDepth]);
}

// FUNCTION: GC471 0x0057ae90
void GetWorld(D3DXMATRIX* matrix)
{
    if (worldDepth > -1)
        *matrix = worldStack[worldDepth];
    else
        D3DXMatrixIdentity(matrix);
}

// FUNCTION: GC471 0x0057aed0
void SetWorld(IDirect3DDevice9* device, const D3DXMATRIX* matrix, int unused)
{
    D3DXMATRIX world;
    if (matrix == NULL) {
        if (worldDepth > -1)
            world = worldStack[worldDepth];
        else
            D3DXMatrixIdentity(&world);
    } else {
        if (worldDepth > -1)
            D3DXMatrixMultiply(&world, &worldStack[worldDepth], matrix);
        else
            world = *matrix;
    }
    device->SetTransform(D3DTS_WORLD, &world);
}

// FUNCTION: GC471 0x0057af70
void PopWorld(IDirect3DDevice9* device)
{
    if (worldDepth > -1)
        worldDepth--;
    SetWorld(device, NULL, 0);
}

// FUNCTION: GC471 0x005c9c40
void UnlockLines()
{
    lineRenderer->buffers[lineRenderer->current]->Unlock();
}

// FUNCTION: GC471 0x005c9c70
LineVertex* LockLines()
{
    LineVertex* vertices;
    lineRenderer->buffers[lineRenderer->current]->Lock(0, 0x10000, (void**)&vertices, 0);
    return vertices;
}

// FUNCTION: GC471 0x005c9f60
void DrawLines(const D3DXMATRIX* transform, int first, int second, float x, float y, float z, float width, int count)
{
    D3DXVECTOR4 firstColorNo(((first >> 24) & 255) / 255.0f, ((first >> 16) & 255) / 255.0f, ((first >> 8) & 255) / 255.0f, (first & 255) / 255.0f);
    lineRenderer->constants->SetVector(GetDevice(), lineRenderer->first, &firstColorNo);
    D3DXVECTOR4 secondColor(((second >> 24) & 255) / 255.0f, ((second >> 16) & 255) / 255.0f, ((second >> 8) & 255) / 255.0f, (second & 255) / 255.0f);
    lineRenderer->constants->SetVector(GetDevice(), lineRenderer->second, &secondColor);
    D3DXVECTOR4 curShift(x, y, z, 0.0f);
    lineRenderer->constants->SetVector(GetDevice(), lineRenderer->shift, &curShift);
    lineRenderer->constants->SetMatrix(GetDevice(), lineRenderer->transform, transform);
    GetDevice()->SetVertexShader(lineRenderer->shader);
    GetDevice()->SetVertexDeclaration(lineRenderer->layout);
    GetDevice()->SetStreamSource(0, lineRenderer->buffers[lineRenderer->current], 0, sizeof(LineVertex));
    if (-1.0f == width)
        GetDevice()->DrawPrimitive(D3DPT_LINESTRIP, 0, count - 1);
    else
        GetDevice()->DrawPrimitive(D3DPT_TRIANGLESTRIP, 0, count - 2);
    GetDevice()->SetVertexShader(NULL);
    GetDevice()->SetVertexDeclaration(NULL);
    GetDevice()->SetStreamSource(0, NULL, 0, 0);
    lineRenderer->current = (lineRenderer->current + 1) % 10;
}

// FUNCTION: GC471 0x005d8700
int BlendColors(int from, int to, float part)
{
    float fromR = (float)((from >> 24) & 255);
    float fromGId = (float)((from >> 16) & 255);
    float fromBValue = (float)((from >> 8) & 255);
    float myFromA = (float)(from & 255);
    float toRNo = (float)((to >> 24) & 255);
    float thisToG = (float)((to >> 16) & 255);
    float toBId = (float)((to >> 8) & 255);
    float toANo = (float)(to & 255);
    int r = min(255, (int)((toRNo - fromR) * part + fromR));
    int g = min(255, (int)((thisToG - fromGId) * part + fromGId));
    int b = min(255, (int)((toBId - fromBValue) * part + fromBValue));
    int a = min(255, (int)((toANo - myFromA) * part + myFromA));
    return (r << 24) | (g << 16) | (b << 8) | a;
}

// FUNCTION: GC471 0x005d88b0
void HsvColor::ToRgb()
{
    int theHigh;
    int lowId;
    int angle;
    int redId;
    int green;
    int blue;
    if (saturation == 0.0f) {
        int gray = AT_LEAST((int)value, 0);
        r = gray;
        g = gray;
        b = gray;
    } else {
        theHigh = (int)value;
        lowId = theHigh - (int)saturation * theHigh / 255;
        angle = (int)hue;
        if (angle < 60) {
            redId = theHigh;
            green = angle * (theHigh - lowId) / 60 + lowId;
            blue = lowId;
        } else if (angle < 120) {
            redId = theHigh - (angle - 60) * (theHigh - lowId) / 60;
            green = theHigh;
            blue = lowId;
        } else if (angle < 180) {
            redId = lowId;
            green = theHigh;
            blue = (angle - 120) * (theHigh - lowId) / 60 + lowId;
        } else if (angle < 240) {
            redId = lowId;
            green = theHigh - (angle - 180) * (theHigh - lowId) / 60;
            blue = theHigh;
        } else if (angle < 300) {
            redId = (angle - 240) * (theHigh - lowId) / 60 + lowId;
            green = lowId;
            blue = theHigh;
        } else {
            redId = theHigh;
            green = lowId;
            blue = theHigh - (angle - 300) * (theHigh - lowId) / 60;
        }
        r = AT_MOST(AT_LEAST(redId, 0), 255);
        g = AT_MOST(AT_LEAST(green, 0), 255);
        b = AT_MOST(AT_LEAST(blue, 0), 255);
    }
}

// FUNCTION: GC471 0x005d8b40
void HsvColor::FromRgb(int newR, int newG, int newB)
{
    int theHigh = MAX_OF(MAX_OF(newR, newG), newB);
    int low = MIN_OF(MIN_OF(newR, newG), newB);
    r = newR;
    g = newG;
    b = newB;
    if (theHigh == low) {
        hue = 0.0f;
    } else if (newG == theHigh) {
        if (newB == low)
            hue = (float)(theHigh - newR) / (theHigh - low) * 60.0f + 60.0f;
        else
            hue = (float)(newB - low) / (theHigh - low) * 60.0f + 120.0f;
    } else if (newB == theHigh) {
        if (newR == low)
            hue = (float)(theHigh - newG) / (theHigh - low) * 60.0f + 180.0f;
        else
            hue = (float)(newR - low) / (theHigh - low) * 60.0f + 240.0f;
    } else {
        if (newB == low)
            hue = (float)(newG - low) / (theHigh - low) * 60.0f;
        else
            hue = (float)(theHigh - newB) / (theHigh - low) * 60.0f + 300.0f;
    }
    if (theHigh == 0)
        saturation = 0.0f;
    else
        saturation = (theHigh - low) * 255.0f / theHigh;
    value = (float)theHigh;
}

// GLOBAL: GC471 0x007f24e4
RingRenderer* ringRenderer;

// FUNCTION: GC471 0x005cd370
void DrawRing(const D3DXMATRIX* transform, float size, int color, int sides)
{
    D3DXVECTOR4 paint((color >> 16 & 255) / 255.0f, (color >> 8 & 255) / 255.0f, (color & 255) / 255.0f, (color >> 24 & 255) / 255.0f);
    D3DXVECTOR4 shapeNo(360.0f / sides * 0.0174532925f, size, 0.0f, 0.0f);
    ringRenderer->constants->SetVector(GetDevice(), ringRenderer->color, &paint);
    ringRenderer->constants->SetVector(GetDevice(), ringRenderer->shape, &shapeNo);
    ringRenderer->constants->SetMatrix(GetDevice(), ringRenderer->transform, transform);
    GetDevice()->SetVertexDeclaration(ringRenderer->layout);
    GetDevice()->SetVertexShader(ringRenderer->shader);
    GetDevice()->SetStreamSource(0, ringRenderer->corners, 0, 4);
    GetDevice()->DrawPrimitive(D3DPT_LINESTRIP, 0, sides);
    GetDevice()->SetVertexShader(NULL);
    GetDevice()->SetVertexDeclaration(NULL);
    GetDevice()->SetStreamSource(0, NULL, 0, 0);
}

// FUNCTION: GC471 0x0043b6f0
void HsvColor::Unpack(int rgba)
{
    FromRgb(rgba >> 24 & 255, rgba >> 16 & 255, rgba >> 8 & 255);
}

// FUNCTION: GC471 0x0043b730
int HsvColor::Pack()
{
    return (r & 255) << 24 | (g & 255) << 16 | (b & 255) << 8;
}
