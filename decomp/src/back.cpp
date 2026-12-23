/**
 * @file
 * Draws the background colors of a chart. See `view.h`.
 */
#include <windows.h>
#include "track.h"
#include "judge.h"
#include "signs.h"

/**
 * Red of an RGBA color, 0 to 255.
 * @param c  The color.
 */
#define RED_OF(c) (((c) >> 24) & 255)
/**
 * Green of an RGBA color, 0 to 255.
 * @param c  The color.
 */
#define GREEN_OF(c) (((c) >> 16) & 255)
/**
 * Blue of an RGBA color, 0 to 255.
 * @param c  The color.
 */
#define BLUE_OF(c) (((c) >> 8) & 255)
/**
 * Alpha of an RGBA color, 0 to 255.
 * @param c  The color.
 */
#define ALPHA_OF(c) ((c) & 255)
/**
 * An RGBA color as an ARGB color for Direct3D, with full alpha.
 * @param c  The color.
 */
#define SOLID(c) D3DCOLOR_XRGB(RED_OF(c), GREEN_OF(c), BLUE_OF(c))
/**
 * An RGBA color as an ARGB color for Direct3D.
 * @param c  The color.
 */
#define ARGB_OF(c) D3DCOLOR_ARGB(ALPHA_OF(c), RED_OF(c), GREEN_OF(c), BLUE_OF(c))

/** Width of the screen in pixels, 720. From the engine. */
// EXTERN: GC471 0x00452fc0
float ScreenRight();
/** Height of the screen in pixels, 1280. From the engine. */
// EXTERN: GC471 0x00452fd0
float ScreenBottom();

// FUNCTION: GC471 0x005796f0
void DrawRect(IDirect3DDevice9* device, D3DXVECTOR3 place, float width, float height, D3DCOLOR first, D3DCOLOR second, D3DCOLOR third, D3DCOLOR fourth)
{
    device->SetFVF(kFlatFormat);
    FlatVertex corners[4] = {
        {place.x, place.y, place.z, first},
        {place.x + width, place.y, place.z, second},
        {place.x, place.y + height, place.z, third},
        {place.x + width, place.y + height, place.z, fourth}
    };
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(FlatVertex));
}

/**
 * Draws a four-sided area whose corners have their own colors, as two triangles a b c and b c d.
 * @param device  The Direct3D device.
 * @param a       First corner.
 * @param b       Second corner.
 * @param c       Third corner, next to the first.
 * @param d       Fourth corner, next to the second.
 * @param first   ARGB color of `a`.
 * @param second  ARGB color of `b`.
 * @param third   ARGB color of `c`.
 * @param fourth  ARGB color of `d`.
 * @callers CTuneGameManager::DrawBackground()
 */
// FUNCTION: GC471 0x0057a9b0
void DrawQuad(IDirect3DDevice9* device, D3DXVECTOR3 a, D3DXVECTOR3 b, D3DXVECTOR3 c, D3DXVECTOR3 d, D3DCOLOR first, D3DCOLOR second, D3DCOLOR third, D3DCOLOR fourth)
{
    device->SetFVF(kFlatFormat);
    FlatVertex corners[4] = {
        {a.x, a.y, a.z, first},
        {b.x, b.y, b.z, second},
        {c.x, c.y, c.z, third},
        {d.x, d.y, d.z, fourth}
    };
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(FlatVertex));
}

/**
 * Goes from one color to another. The old one is gone before the new one is fully there.
 * @param from  RGBA color at 0.
 * @param to    RGBA color at 1.
 * @param part  How far it is, 0 to 1.
 * @param hold  By how much earlier the old color is gone. The callers pass 0.25.
 * @return RGBA color.
 * @callers CTuneGameManager::DrawBackground()
 * @quirk The two shares do not add up to 1 in between, so the color gets darker on the way: with 0.25 the old one is
 *        gone at 0.75, where the new one has only three quarters of its strength.
 */
// FUNCTION: GC471 0x005d8530
int BlendHeld(int from, int to, float part, float hold)
{
    float restInfo = max(0.0f, 1.0f - part - hold) / (1.0f - hold);
    float fromR = RED_OF(from) * restInfo;
    float fromGId = GREEN_OF(from) * restInfo;
    float fromBValue = BLUE_OF(from) * restInfo;
    float myFromA = ALPHA_OF(from) * restInfo;
    float toRNo = RED_OF(to) * part;
    float thisToG = GREEN_OF(to) * part;
    float toBId = BLUE_OF(to) * part;
    float toANo = ALPHA_OF(to) * part;
    int r = min(255, (int)(fromR + toRNo));
    int g = min(255, (int)(fromGId + thisToG));
    int b = min(255, (int)(fromBValue + toBId));
    int a = min(255, (int)(myFromA + toANo));
    return (r << 24) | (g << 16) | (b << 8) | a;
}

/**
 * Changes the brightness of a color.
 * @param color  RGBA color.
 * @param by     Factor for the brightness.
 * @return RGBA color with the old alpha.
 * @callers CTuneGameManager::DrawBackground()
 */
// FUNCTION: GC471 0x005d8dc0
int Dim(int color, float by)
{
    HsvColor hsv;
    hsv.FromRgb(RED_OF(color), GREEN_OF(color), BLUE_OF(color));
    hsv.value *= by;
    hsv.ToRgb();
    return ((hsv.r & 255) << 24) | ((hsv.g & 255) << 16) | ((hsv.b & 255) << 8) | (color & 255);
}

// FUNCTION: GC471 0x00641de0
void CTuneGameManager::DrawBackground(float time, float swing)
{
    int index = stage->BackIndex((int)time);
    if (index < 0) {
        return;
    }
    BackKey* curKey = &stage->backKeys[index];
    float light = swing / 2.0f * 0.5f + 0.5f;
    if (curKey->extended == true) {
        int curTopLeft = curKey->color[0];
        int theTopRight = curKey->color[1];
        int bottomLeft = curKey->color[2];
        int pBottomRight = curKey->color[3];
        int centerNo = curKey->more[0];
        int top = curKey->more[1];
        int bottomItem = curKey->more[2];
        int oneLeft = curKey->more[3];
        int curRight = curKey->more[4];
        if (curKey->pulse != 0) {
            curTopLeft = Dim(curTopLeft, light);
            theTopRight = Dim(theTopRight, light);
            bottomLeft = Dim(bottomLeft, light);
            pBottomRight = Dim(pBottomRight, light);
            centerNo = Dim(centerNo, light);
            top = Dim(top, light);
            bottomItem = Dim(bottomItem, light);
            oneLeft = Dim(oneLeft, light);
            curRight = Dim(curRight, light);
        }
        if (curKey->blend != 0 && index < stage->backCount - 1) {
            BackKey* nextValue = &stage->backKeys[index + 1];
            int lengthNo = max(1, stage->backTimes[index + 1] - stage->backTimes[index]);
            float curPart = (time - stage->backTimes[index]) / lengthNo;
            int myNextTopLeft = nextValue->color[0];
            int nextTopRightNo = nextValue->color[1];
            int nextBottomLeftId = nextValue->color[2];
            int curNextBottomRight = nextValue->color[3];
            int nextCenterId = nextValue->more[0];
            int nextTop = nextValue->more[1];
            int curNextBottom = nextValue->more[2];
            int nextLeft = nextValue->more[3];
            int nextRightNow = nextValue->more[4];
            if (curKey->pulse != 0) {
                myNextTopLeft = Dim(myNextTopLeft, light);
                nextTopRightNo = Dim(nextTopRightNo, light);
                nextBottomLeftId = Dim(nextBottomLeftId, light);
                curNextBottomRight = Dim(curNextBottomRight, light);
                nextCenterId = Dim(nextCenterId, light);
                nextTop = Dim(nextTop, light);
                curNextBottom = Dim(curNextBottom, light);
                nextLeft = Dim(nextLeft, light);
                nextRightNow = Dim(nextRightNow, light);
            }
            curTopLeft = BlendHeld(curTopLeft, myNextTopLeft, curPart, 0.25f);
            theTopRight = BlendHeld(theTopRight, nextTopRightNo, curPart, 0.25f);
            bottomLeft = BlendHeld(bottomLeft, nextBottomLeftId, curPart, 0.25f);
            pBottomRight = BlendHeld(pBottomRight, curNextBottomRight, curPart, 0.25f);
            centerNo = BlendHeld(centerNo, nextCenterId, curPart, 0.25f);
            top = BlendHeld(top, nextTop, curPart, 0.25f);
            bottomItem = BlendHeld(bottomItem, curNextBottom, curPart, 0.25f);
            oneLeft = BlendHeld(oneLeft, nextLeft, curPart, 0.25f);
            curRight = BlendHeld(curRight, nextRightNow, curPart, 0.25f);
        }
        float tmpWidth = ScreenRight();
        float heightRef = ScreenBottom();
        float middleX = tmpWidth / 2.0f;
        float curMiddleY = heightRef / 2.0f;
        D3DXVECTOR3 pData[4];
        curTopLeft = SOLID(curTopLeft);
        theTopRight = SOLID(theTopRight);
        bottomLeft = SOLID(bottomLeft);
        pBottomRight = SOLID(pBottomRight);
        centerNo = SOLID(centerNo);
        top = SOLID(top);
        bottomItem = SOLID(bottomItem);
        oneLeft = SOLID(oneLeft);
        curRight = SOLID(curRight);
        pData[0].x = -0.1f;
        pData[0].y = curMiddleY - 0.1f;
        pData[0].z = 0.0f;
        pData[1].x = -0.1f;
        pData[1].y = -0.1f;
        pData[1].z = 0.0f;
        pData[2].x = middleX - 0.1f;
        pData[2].y = curMiddleY - 0.1f;
        pData[2].z = 0.0f;
        pData[3].x = middleX - 0.1f;
        pData[3].y = -0.1f;
        pData[3].z = 0.0f;
        DrawQuad(GetDevice(), pData[0], pData[1], pData[2], pData[3], oneLeft, curTopLeft, centerNo, top);
        pData[0].x = middleX - 0.1f;
        pData[0].y = -0.1f;
        pData[0].z = 0.0f;
        pData[1].x = middleX - 0.1f;
        pData[1].y = curMiddleY - 0.1f;
        pData[1].z = 0.0f;
        pData[2].x = tmpWidth - 0.1f + 1.0f;
        pData[2].y = -0.1f;
        pData[2].z = 0.0f;
        pData[3].x = tmpWidth - 0.1f + 1.0f;
        pData[3].y = curMiddleY - 0.1f;
        pData[3].z = 0.0f;
        DrawQuad(GetDevice(), pData[0], pData[1], pData[2], pData[3], top, centerNo, theTopRight, curRight);
        pData[0].x = -0.1f;
        pData[0].y = curMiddleY - 0.1f;
        pData[0].z = 0.0f;
        pData[1].x = -0.1f;
        pData[1].y = heightRef - 0.1f + 1.0f;
        pData[1].z = 0.0f;
        pData[2].x = middleX - 0.1f;
        pData[2].y = curMiddleY - 0.1f;
        pData[2].z = 0.0f;
        pData[3].x = middleX - 0.1f;
        pData[3].y = heightRef - 0.1f + 1.0f;
        pData[3].z = 0.0f;
        DrawQuad(GetDevice(), pData[0], pData[1], pData[2], pData[3], oneLeft, bottomLeft, centerNo, bottomItem);
        pData[0].x = middleX - 0.1f;
        pData[0].y = heightRef - 0.1f + 1.0f;
        pData[0].z = 0.0f;
        pData[1].x = middleX - 0.1f;
        pData[1].y = curMiddleY - 0.1f;
        pData[1].z = 0.0f;
        pData[2].x = tmpWidth - 0.1f + 1.0f;
        pData[2].y = heightRef - 0.1f + 1.0f;
        pData[2].z = 0.0f;
        pData[3].x = tmpWidth - 0.1f + 1.0f;
        pData[3].y = curMiddleY - 0.1f;
        pData[3].z = 0.0f;
        DrawQuad(GetDevice(), pData[0], pData[1], pData[2], pData[3], bottomItem, centerNo, pBottomRight, curRight);
    } else {
        int firstId = curKey->color[0];
        int second = curKey->color[1];
        int third = curKey->color[2];
        int fourthNo = curKey->color[3];
        if (curKey->pulse != 0) {
            firstId = Dim(firstId, light);
            second = Dim(second, light);
            third = Dim(third, light);
            fourthNo = Dim(fourthNo, light);
        }
        if (curKey->blend != 0 && index < stage->backCount - 1) {
            BackKey* curAfter = &stage->backKeys[index + 1];
            int curSpan = max(1, stage->backTimes[index + 1] - stage->backTimes[index]);
            float passedValue = (time - stage->backTimes[index]) / curSpan;
            int nextFirst = curAfter->color[0];
            int nextSecondInfo = curAfter->color[1];
            int nextThird = curAfter->color[2];
            int nextFourth = curAfter->color[3];
            if (curKey->pulse != 0) {
                nextFirst = Dim(nextFirst, light);
                nextSecondInfo = Dim(nextSecondInfo, light);
                nextThird = Dim(nextThird, light);
                nextFourth = Dim(nextFourth, light);
            }
            firstId = BlendHeld(firstId, nextFirst, passedValue, 0.25f);
            second = BlendHeld(second, nextSecondInfo, passedValue, 0.25f);
            third = BlendHeld(third, nextThird, passedValue, 0.25f);
            fourthNo = BlendHeld(fourthNo, nextFourth, passedValue, 0.25f);
        }
        DrawRect(GetDevice(), D3DXVECTOR3(-0.1f, -0.1f, 0.0f), ScreenRight() + 1.0f, ScreenBottom() + 1.0f, ARGB_OF(firstId | 255), ARGB_OF(second | 255), ARGB_OF(third | 255), ARGB_OF(fourthNo | 255));
    }
}
