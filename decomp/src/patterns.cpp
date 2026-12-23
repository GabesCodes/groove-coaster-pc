/**
 * @file
 * The seven moving patterns that a chart can show over the background, see EventKey.
 *
 * All are drawn around the middle of the screen, in pixels. Random numbers come from a fixed formula with the frame
 * number as its start, so a pattern looks the same in every play.
 */
#include <windows.h>
#include "track.h"
#include "judge.h"
#include "signs.h"

/** A point of a pattern, in pixels from its middle. */
struct FlatPoint {
    float x,                       ///< To the right.
          y,                       ///< Downward.
          z;                       ///< Not used. 0, or not set.
};

/** Draws the bars of pattern 3. */
// GLOBAL: GC471 0x007f24f8
WaveRenderer* waveRenderer;

/**
 * Adds one corner of a triangle and moves on to the next one.
 * @param at     Where to put it, a FlatVertex pointer. Goes on by one.
 * @param p      Its place, a FlatPoint.
 * @param paint  Its ARGB color.
 */
#define CORNER(at, p, paint) at->x = (p).x; at->y = (p).y; at->z = (p).z; at->color = paint; at++
/**
 * The same as CORNER() with a depth of 0, whatever the point says.
 * @param at     Where to put it, a FlatVertex pointer. Goes on by one.
 * @param p      Its place, a FlatPoint.
 * @param paint  Its ARGB color.
 */
#define FLAT_CORNER(at, p, paint) at->x = (p).x; at->y = (p).y; at->z = 0.0f; at->color = paint; at++
/**
 * The next number of a simple row of random numbers. Only the high bits are used.
 * @param seed  The number before. Is replaced.
 */
#define NEXT_RANDOM(seed) seed = (seed) * 1103515245 + 12345
/**
 * Frees an array and sets the pointer to NULL.
 * @param p  The pointer.
 */
#define DELETE_ARRAY(p) if (p) { delete[] (p); (p) = NULL; }

/**
 * Draws the 32 rows of bars of background pattern 3.
 *
 * Every row has a height that is random and swings with the beat. The rows move on by one each frame.
 * @param transform  From the field to the screen.
 * @param beat       Length of a beat, in ms.
 * @param beatRest   1 on the beat, falling to 0 before the next.
 * @param frame      Frame of the song.
 * @param color      ARGB color.
 * @callers DrawPattern3()
 */
// FUNCTION: GC471 0x005ca8a0
void DrawWave(const D3DXMATRIX* transform, float beat, float beatRest, int frame, int color)
{
    D3DXHANDLE theHandle;
    D3DXVECTOR4 tint(((color >> 16) & 255) / 255.0f, ((color >> 8) & 255) / 255.0f, (color & 255) / 255.0f, ((color >> 24) & 255) / 255.0f);
    float heights[32];
    for (int i = 0; i < 32; i++) {
        float wave = SineRadians((frame - i) * 104.71973419189453f / beat) + 1.0f;
        unsigned seed = (frame - i) & ~7;
        for (int j = 0; j < ((frame - i) & 7); j++) {
            NEXT_RANDOM(seed);
        }
        heights[i] = ((seed >> 24) + 128) * wave * beatRest;
    }
    theHandle = waveRenderer->constants->GetConstantByName(NULL, "s_color");
    waveRenderer->constants->SetVector(GetDevice(), theHandle, &tint);
    theHandle = waveRenderer->constants->GetConstantByName(NULL, "s_vw");
    waveRenderer->constants->SetFloatArray(GetDevice(), theHandle, heights, 32);
    theHandle = waveRenderer->constants->GetConstantByName(NULL, "s_WVS");
    waveRenderer->constants->SetMatrix(GetDevice(), theHandle, transform);
    GetDevice()->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    GetDevice()->SetVertexDeclaration(waveRenderer->layout);
    GetDevice()->SetVertexShader(waveRenderer->shader);
    GetDevice()->SetStreamSource(0, waveRenderer->corners, 0, 20);
    GetDevice()->DrawPrimitive(D3DPT_TRIANGLELIST, 0, 128);
    GetDevice()->SetVertexShader(NULL);
    GetDevice()->SetVertexDeclaration(NULL);
    GetDevice()->SetStreamSource(0, NULL, 0, 0);
}

/**
 * Background pattern 7: arcs that turn around the middle at different speeds, and four circles.
 *
 * One of the circles shrinks with every beat.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beatRest  1 on the beat, falling to 0 before the next.
 * @callers CTuneGameManager::DrawPattern(), CTuneGameManager::DrawWarmUp()
 */
// FUNCTION: GC471 0x0065baf0
void DrawPattern7(int color, float time, float beatRest)
{
    int arcCountId = 4;
    int circleCountId = 3;
    int unusedData = 20;
    float arcWidthData = 25.0f;
    float circleWidth = 3.0f;
    D3DCOLOR arcColor = D3DCOLOR_ARGB(color & 255, (color >> 24) & 255, (color >> 16) & 255, (color >> 8) & 255);
    D3DCOLOR circleColor = arcColor;
    unsigned char alphaData = (unsigned char)((arcColor >> 24) & 0xff);
    alphaData = (unsigned char)(alphaData * (beatRest * 0.5f + 0.5f));
    arcColor = ((alphaData & 0xff) << 24) | (arcColor & 0xffffff);
    alphaData = (unsigned char)(alphaData * 0.5f);
    circleColor = ((alphaData & 0xff) << 24) | (circleColor & 0xffffff);
    float radiiRef[4] = {50.0f, 90.0f, 160.0f, 200.0f};
    float circles[3] = {70.0f, 140.0f, 220.0f};
    float startsValue[4] = {100.0f, 225.0f, 305.0f, 445.0f};
    float speeds[5] = {1.45f, 1.55f, 1.5f, 1.35f, 1.5f};
    float degreesPerSecond = 60.0f;
    float seconds = time / 1000.0f;
    for (int i = 0; i < 4; i++) {
        D3DXMATRIX turnNo;
        D3DXMATRIX move;
        D3DXMATRIX world;
        D3DXMatrixRotationZ(&turnNo, (seconds * degreesPerSecond + startsValue[i]) * 0.01745329238474369f);
        D3DXMatrixTranslation(&move, ScreenWidth() / 2.0f, ScreenHeight() / 2.0f, 0.0f);
        world = turnNo * move;
        GetDevice()->SetTransform(D3DTS_WORLD, &world);
        DrawArc(GetDevice(), D3DXVECTOR3(0.0f, 0.0f, 0.0f), radiiRef[i], 0.0f, 3.1415927410125732f, arcColor, 20, arcWidthData, true);
        D3DXMatrixRotationZ(&turnNo, (startsValue[i] + 90.0f + seconds * degreesPerSecond * speeds[i]) * 0.01745329238474369f);
        D3DXMatrixTranslation(&move, ScreenWidth() / 2.0f, ScreenHeight() / 2.0f, 0.0f);
        world = turnNo * move;
        GetDevice()->SetTransform(D3DTS_WORLD, &world);
        if (i != 0 && i != 2) {
            DrawArc(GetDevice(), D3DXVECTOR3(0.0f, 0.0f, 0.0f), radiiRef[i], 0.0f, 1.5707963705062866f, arcColor, 20, arcWidthData, true);
        }
    }
    {
        D3DXMATRIX center;
        D3DXMatrixTranslation(&center, ScreenWidth() / 2.0f, ScreenHeight() / 2.0f, 0.0f);
        GetDevice()->SetTransform(D3DTS_WORLD, &center);
        for (int k = 0; k < 3; k++) {
            DrawCircle(GetDevice(), D3DXVECTOR3(0.0f, 0.0f, 0.0f), circles[k], circleColor, 40, circleWidth);
        }
        DrawCircle(GetDevice(), D3DXVECTOR3(0.0f, 0.0f, 0.0f), circles[2] * beatRest, circleColor, 40, circleWidth);
    }
}

/**
 * Background pattern 6: a disk of drifting random colors, mixed with the given one, and a white glow in the middle.
 *
 * The colors change within 64 frames. The disk is added to the background, unlike the other patterns.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @callers CTuneGameManager::DrawPattern(), CTuneGameManager::DrawWarmUp()
 */
// FUNCTION: GC471 0x0065c120
void DrawPattern6(int color, float time)
{
    int countNoId = 0;
    unsigned char r = (unsigned char)((color >> 24) & 255);
    unsigned char g = (unsigned char)((color >> 16) & 255);
    unsigned char b = (unsigned char)((color >> 8) & 255);
    unsigned char aData = (unsigned char)(color & 255);
    int parts = 32;
    int ringsNo = 2;
    int strideNo = parts + 1;
    int frame = (int)(time * 60.0f / 1000.0f);
    FlatPoint* pointsNo = new FlatPoint[(parts + 1) * (ringsNo + 1)];
    int* curTints = new int[(parts + 1) * (ringsNo + 1) * 3];
    Matrix newWorld;
    newWorld.Translation(ScreenWidth() / 2.0f, ScreenHeight() / 2.0f, 0.0f);
    SetWorld(GetDevice(), (const D3DXMATRIX*)&newWorld, 0);
    FlatVertex* verticesData = new FlatVertex[parts * ringsNo * 6 * 2];
    FlatVertex* pAt = verticesData;
    unsigned curSeed = frame & ~63;
    unsigned curNextSeed = (frame & ~63) + 64;
    int blend = (frame & 63) * 4;
    int keepRef = 256 - blend;
    for (int i = 0; i <= parts; i++) {
        float angle = ((parts - 1) & i) * 6.283184051513672f / parts;
        float sineNo = SineRadians(angle);
        float cosine = CosineRadians(angle);
        for (int jData = 0; jData <= ringsNo; jData++) {
            float radius = (jData * jData) * 200.0f;
            int index = jData * strideNo + i;
            pointsNo[index].x = cosine * radius;
            pointsNo[index].y = sineNo * radius;
            pointsNo[index].z = 0.0f;
        }
    }
    for (int i1 = 0; i1 < parts; i1 += parts / 4) {
        for (int j1 = 0; j1 < 3; j1++) {
            NEXT_RANDOM(curSeed);
            NEXT_RANDOM(curNextSeed);
            curTints[i1 * 3 + j1] = (((curSeed >> 24) * keepRef + (curNextSeed >> 24) * blend) >> 8) - 64;
        }
    }
    curTints[parts * 3 + 0] = curTints[0];
    curTints[parts * 3 + 1] = curTints[1];
    curTints[parts * 3 + 2] = curTints[2];
    for (int step = parts / 4; step != 1; step >>= 1) {
        for (int left = 0; left < parts; left += step) {
            int middle = left + (step >> 1);
            int theRight = left + step;
            for (int j2No = 0; j2No < 3; j2No++) {
                NEXT_RANDOM(curSeed);
                NEXT_RANDOM(curNextSeed);
                int noise = ((curSeed >> 24) * keepRef + (curNextSeed >> 24) * blend) >> 8;
                curTints[middle * 3 + j2No] = ((curTints[left * 3 + j2No] + curTints[theRight * 3 + j2No]) >> 1) + ((noise - 128) * step << 3) / parts;
            }
        }
    }
    for (int oneI2 = 0; oneI2 < strideNo * 3; oneI2 += 3) {
        int gray = (curTints[oneI2] + curTints[oneI2 + 1] + curTints[oneI2 + 2]) / 3;
        curTints[oneI2 + 0] = curTints[oneI2 + 0] / 4 + r * gray / 256;
        curTints[oneI2 + 1] = curTints[oneI2 + 1] / 4 + g * gray / 256;
        curTints[oneI2 + 2] = curTints[oneI2 + 2] / 4 + b * gray / 256;
    }
    for (int i3 = 0; i3 < strideNo * 3; i3++) {
        int levelData = aData * curTints[i3] >> 8;
        if (levelData < 0) {
            levelData = 0;
        }
        if (levelData > 255) {
            levelData = 255;
        }
        curTints[i3 + strideNo * 3] = curTints[i3 + strideNo * 6] = curTints[i3] = levelData;
    }
    for (int theRing = 0; theRing < ringsNo; theRing++) {
        FlatPoint* pP = &pointsNo[theRing * strideNo];
        int* tint = &curTints[theRing * strideNo * 3];
        int tintStride = strideNo * 3;
        for (int i4 = 0; i4 < parts; i4++, pP++, tint += 3) {
            CORNER(pAt, pP[0], D3DCOLOR_XRGB(tint[0], tint[1], tint[2]));
            CORNER(pAt, pP[1], D3DCOLOR_XRGB(tint[3 + 0], tint[3 + 1], tint[3 + 2]));
            CORNER(pAt, pP[strideNo + 1], D3DCOLOR_XRGB(tint[tintStride + 3 + 0], tint[tintStride + 3 + 1], tint[tintStride + 3 + 2]));
            CORNER(pAt, pP[strideNo + 1], D3DCOLOR_XRGB(tint[tintStride + 3 + 0], tint[tintStride + 3 + 1], tint[tintStride + 3 + 2]));
            CORNER(pAt, pP[strideNo], D3DCOLOR_XRGB(tint[tintStride + 0], tint[tintStride + 1], tint[tintStride + 2]));
            CORNER(pAt, pP[0], D3DCOLOR_XRGB(tint[0], tint[1], tint[2]));
            countNoId += 6;
        }
    }
    DELETE_ARRAY(pointsNo);
    DELETE_ARRAY(curTints);
    parts = 8;
    ringsNo = 8;
    strideNo = parts + 1;
    pointsNo = new FlatPoint[(parts + 1) * (ringsNo + 1)];
    curTints = new int[ringsNo + 1];
    for (int i5No = 0; i5No <= parts; i5No++) {
        float angle1 = ((parts - 1) & i5No) * 6.283184051513672f / parts;
        float curSine1 = SineRadians(angle1);
        float cosine1 = CosineRadians(angle1);
        for (int j3Data = 0; j3Data <= ringsNo; j3Data++) {
            float radius1 = j3Data * 30.0f;
            int index1 = j3Data * strideNo + i5No;
            pointsNo[index1].x = cosine1 * radius1;
            pointsNo[index1].y = curSine1 * radius1;
            pointsNo[index1].z = 0.0f;
        }
    }
    for (int i6 = 0; i6 < ringsNo; i6++) {
        curTints[i6] = aData >> i6;
    }
    curTints[ringsNo] = 0;
    for (int ring1Value = 0; ring1Value < ringsNo; ring1Value++) {
        FlatPoint* p1 = &pointsNo[ring1Value * strideNo];
        int* shade = &curTints[ring1Value];
        for (int i7 = 0; i7 < parts; i7++, p1++) {
            CORNER(pAt, p1[0], D3DCOLOR_ARGB(shade[0], 255, 255, 255));
            CORNER(pAt, p1[1], D3DCOLOR_ARGB(shade[0], 255, 255, 255));
            CORNER(pAt, p1[strideNo + 1], D3DCOLOR_ARGB(shade[1], 255, 255, 255));
            CORNER(pAt, p1[strideNo + 1], D3DCOLOR_ARGB(shade[1], 255, 255, 255));
            CORNER(pAt, p1[strideNo], D3DCOLOR_ARGB(shade[1], 255, 255, 255));
            CORNER(pAt, p1[0], D3DCOLOR_ARGB(shade[0], 255, 255, 255));
            countNoId += 6;
        }
    }
    DELETE_ARRAY(pointsNo);
    DELETE_ARRAY(curTints);
    SetStates(6, 4, 1);
    DrawShape(GetDevice(), sizeof(FlatVertex), kFlatFormat, D3DPT_TRIANGLELIST, countNoId, verticesData, NULL);
    SetStates(6, 4, 5);
    DELETE_ARRAY(verticesData);
}

/**
 * Background pattern 4: three thin rings that spread with every beat, and a disk that is brightest in the middle.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beatRest  1 on the beat, falling to 0 before the next.
 * @callers CTuneGameManager::DrawPattern(), CTuneGameManager::DrawWarmUp()
 */
// FUNCTION: GC471 0x0065d230
void DrawPattern4(int color, float time, float beatRest)
{
    int curCount = 0;
    unsigned char r = (unsigned char)((color >> 24) & 255);
    unsigned char g = (unsigned char)((color >> 16) & 255);
    unsigned char b = (unsigned char)((color >> 8) & 255);
    unsigned char a = (unsigned char)(color & 255);
    int hands = 32;
    int ringsValue = 3;
    int stride3 = hands + 1;
    FlatPoint* myPoints = new FlatPoint[(hands + 1) * 2];
    Matrix world;
    world.Translation(ScreenWidth() / 2.0f, ScreenHeight() / 2.0f, 0.0f);
    SetWorld(GetDevice(), (const D3DXMATRIX*)&world, 0);
    FlatVertex* verticesData = new FlatVertex[hands * (ringsValue + 1) * 6];
    FlatVertex* atData = verticesData;
    int pInner = 0;
    int outerId = (int)(a * SineRadians(beatRest * 1.570796012878418f));
    for (int theRing = 0; theRing < ringsValue; theRing++) {
        FlatPoint* pP;
        float base = theRing * 32 + (1.0f - beatRest) * 128.0f;
        for (int i = 0; i <= hands; i++) {
            float angle = ((hands - 1) & i) * 6.283184051513672f / hands;
            float sineNo = SineRadians(angle);
            float cosine = CosineRadians(angle);
            for (int jData = 0; jData < 2; jData++) {
                float radius = (jData * 8 + base) * 1.75f;
                int index = jData * stride3 + i;
                myPoints[index].x = cosine * radius;
                myPoints[index].y = sineNo * radius;
                myPoints[index].z = 0.0f;
            }
        }
        pP = myPoints;
        for (int k = 0; k < hands; k++, pP++) {
            CORNER(atData, pP[0], D3DCOLOR_ARGB(pInner, r, g, b));
            CORNER(atData, pP[1], D3DCOLOR_ARGB(pInner, r, g, b));
            CORNER(atData, pP[stride3 + 1], D3DCOLOR_ARGB(outerId, r, g, b));
            CORNER(atData, pP[stride3 + 1], D3DCOLOR_ARGB(outerId, r, g, b));
            CORNER(atData, pP[stride3], D3DCOLOR_ARGB(outerId, r, g, b));
            CORNER(atData, pP[0], D3DCOLOR_ARGB(pInner, r, g, b));
            curCount += 6;
        }
    }
    {
        FlatPoint* p1;
        for (int i1 = 0; i1 <= hands; i1++) {
            float angle1 = ((hands - 1) & i1) * 6.283184051513672f / hands;
            float curSine1 = SineRadians(angle1);
            float cosine1 = CosineRadians(angle1);
            for (int curJ1 = 0; curJ1 < 2; curJ1++) {
                float radius1 = (1 - curJ1) * 256.0f;
                int index1 = curJ1 * stride3 + i1;
                myPoints[index1].x = cosine1 * radius1;
                myPoints[index1].y = curSine1 * radius1;
                myPoints[index1].z = 0.0f;
            }
        }
        p1 = myPoints;
        for (int k1 = 0; k1 < hands; k1++, p1++) {
            CORNER(atData, p1[0], D3DCOLOR_ARGB(pInner, r, g, b));
            CORNER(atData, p1[1], D3DCOLOR_ARGB(pInner, r, g, b));
            CORNER(atData, p1[stride3 + 1], D3DCOLOR_ARGB(outerId, r, g, b));
            CORNER(atData, p1[stride3 + 1], D3DCOLOR_ARGB(outerId, r, g, b));
            CORNER(atData, p1[stride3], D3DCOLOR_ARGB(outerId, r, g, b));
            CORNER(atData, p1[0], D3DCOLOR_ARGB(pInner, r, g, b));
            curCount += 6;
        }
    }
    DELETE_ARRAY(myPoints);
    DrawShape(GetDevice(), sizeof(FlatVertex), kFlatFormat, D3DPT_TRIANGLELIST, curCount, verticesData, NULL);
    DELETE_ARRAY(verticesData);
}

/**
 * Background pattern 2: a round net of sparkling cells that runs outward, 8 rings of 16 cells.
 *
 * The brightness of a cell is random and swings with the beat.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beat      Length of a beat, in ms.
 * @callers CTuneGameManager::DrawPattern(), CTuneGameManager::DrawWarmUp()
 */
// FUNCTION: GC471 0x0065dce0
void DrawPattern2(int color, float time, float beat)
{
    int countNo = 0;
    unsigned char r = (unsigned char)((color >> 24) & 255);
    unsigned char theG = (unsigned char)((color >> 16) & 255);
    unsigned char bInfo = (unsigned char)((color >> 8) & 255);
    unsigned char aData = (unsigned char)(color & 255);
    int parts = 16;
    int ringsNo = 8;
    int strideNo = parts + 1;
    int frame = (int)(time * 60.0f / 1000.0f);
    FlatPoint* pointsNo = new FlatPoint[(parts + 1) * (ringsNo + 1)];
    int* theShades = new int[(parts + 1) * (ringsNo + 1)];
    float curScale = 200.0f / ringsNo;
    Matrix worldNo;
    worldNo.Translation(ScreenWidth() / 2.0f, ScreenHeight() / 2.0f, 0.0f);
    Matrix growData;
    growData.Scaling(curScale, curScale, 1.0f, 1.0f);
    worldNo.Multiply(growData);
    SetWorld(GetDevice(), (const D3DXMATRIX*)&worldNo, 0);
    FlatVertex* vertices = new FlatVertex[parts * ringsNo * 6];
    FlatVertex* myAt = vertices;
    for (int i = 0; i <= parts; i++) {
        float angle = ((parts - 1) & i) * 6.283184051513672f / parts;
        float sineNo = SineRadians(angle);
        float cosine = CosineRadians(angle);
        for (int jData = 0; jData <= ringsNo; jData++) {
            float radius = jData * 4.0f + (frame & 3);
            int index = jData * strideNo + i;
            pointsNo[index].x = cosine * radius;
            pointsNo[index].y = sineNo * radius;
            pointsNo[index].z = 0.0f;
        }
    }
    for (int ringNo = 0; ringNo <= ringsNo; ringNo++) {
        unsigned seed = frame / 4 - ringNo;
        int curLevel = (int)((SineRadians(seed * 418.8789367675781f / beat) * 0.5f + 0.5f) * aData);
        for (int k = 0; k < parts; k++) {
            NEXT_RANDOM(seed);
            theShades[ringNo * strideNo + k] = (seed >> 24) * curLevel >> 8;
        }
        theShades[ringNo * strideNo + parts] = theShades[ringNo * strideNo];
    }
    for (int k1 = 0; k1 < strideNo; k1++) {
        theShades[k1] = 0;
    }
    for (int ring1 = 0; ring1 < ringsNo; ring1++) {
        FlatPoint* theP = &pointsNo[ring1 * strideNo];
        int* shadeNo = &theShades[ring1 * strideNo];
        for (int k2 = 0; k2 < parts; k2++, theP++, shadeNo++) {
            CORNER(myAt, theP[0], D3DCOLOR_ARGB(shadeNo[0], r, theG, bInfo));
            CORNER(myAt, theP[1], D3DCOLOR_ARGB(shadeNo[1], r, theG, bInfo));
            CORNER(myAt, theP[strideNo + 1], D3DCOLOR_ARGB(shadeNo[strideNo + 1], r, theG, bInfo));
            CORNER(myAt, theP[strideNo + 1], D3DCOLOR_ARGB(shadeNo[strideNo + 1], r, theG, bInfo));
            CORNER(myAt, theP[strideNo], D3DCOLOR_ARGB(shadeNo[strideNo], r, theG, bInfo));
            CORNER(myAt, theP[0], D3DCOLOR_ARGB(shadeNo[0], r, theG, bInfo));
            countNo += 6;
        }
    }
    DELETE_ARRAY(pointsNo);
    DELETE_ARRAY(theShades);
    DrawShape(GetDevice(), sizeof(FlatVertex), kFlatFormat, D3DPT_TRIANGLELIST, countNo, vertices, NULL);
    DELETE_ARRAY(vertices);
}

/**
 * Background pattern 1: two opposite fans of bars around the middle, like level meters. They run outward.
 *
 * 16 rings. How many bars a ring has changes at random and swings with the beat.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beat      Length of a beat, in ms.
 * @callers CTuneGameManager::DrawPattern(), CTuneGameManager::DrawWarmUp()
 */
// FUNCTION: GC471 0x0065e5a0
void DrawPattern1(int color, float time, float beat)
{
    int curCount = 0;
    unsigned char r = (unsigned char)((color >> 24) & 255);
    unsigned char g = (unsigned char)((color >> 16) & 255);
    unsigned char b = (unsigned char)((color >> 8) & 255);
    unsigned char a = (unsigned char)(color & 255);
    int hands = 16;
    int ringsValue = 16;
    int frame = (int)(time * 60.0f / 1000.0f);
    float scale = 200.0f / ringsValue;
    Matrix world;
    world.Translation(ScreenWidth() / 2.0f, ScreenHeight() / 2.0f, 0.0f);
    Matrix growData;
    growData.Scaling(scale, scale, 1.0f, 1.0f);
    world.Multiply(growData);
    SetWorld(GetDevice(), (const D3DXMATRIX*)&world, 0);
    FlatVertex* verticesData = new FlatVertex[hands * ringsValue * 6];
    FlatVertex* atData = verticesData;
    for (int theRing = 0; theRing < ringsValue; theRing++) {
        float innerWidthNo = 0.4000000059604645f;
        float outerWidth = 0.4000000059604645f;
        float innerRadiusInfo = theRing * 4.0f + (frame & 3);
        float curOuterRadius = innerRadiusInfo + 4.0f;
        int pInner = 0;
        int outerId = a;
        float waveNo = SineRadians((frame / 4 - theRing) * 418.8789367675781f / beat);
        unsigned seed = (frame / 4 - theRing) & ~7;
        for (int k = 0; k < ((frame / 4 - theRing) & 7); k++) {
            NEXT_RANDOM(seed);
        }
        int halfNo = (int)((seed >> 27) * waveNo);
        int firstId = (-halfNo + 1 >= -hands / 4) ? -halfNo + 1 : -hands / 4;
        int pLast = (halfNo <= hands / 4) ? halfNo : hands / 4;
        for (int i = firstId; i < pLast; i++) {
            for (int curJ = 0; curJ < 2; curJ++) {
                FlatPoint pValue[4];
                float angle = (((hands - 1) & i) + (frame / 4 - theRing) * 0.5f) * 6.283184051513672f / hands + curJ * 3.141592025756836f;
                float sineNo = SineRadians(angle);
                float cosine = CosineRadians(angle);
                pValue[0].x = -innerWidthNo * -sineNo + innerRadiusInfo * cosine;
                pValue[0].y = -innerWidthNo * cosine + innerRadiusInfo * sineNo;
                pValue[0].z = 0.0f;
                pValue[1].x = -sineNo * innerWidthNo + innerRadiusInfo * cosine;
                pValue[1].y = innerWidthNo * cosine + innerRadiusInfo * sineNo;
                pValue[1].z = 0.0f;
                pValue[2].x = -outerWidth * -sineNo + curOuterRadius * cosine;
                pValue[2].y = -outerWidth * cosine + curOuterRadius * sineNo;
                pValue[2].z = 0.0f;
                pValue[3].x = -sineNo * outerWidth + curOuterRadius * cosine;
                pValue[3].y = outerWidth * cosine + curOuterRadius * sineNo;
                pValue[3].z = 0.0f;
                CORNER(atData, pValue[0], D3DCOLOR_ARGB(pInner, r, g, b));
                CORNER(atData, pValue[1], D3DCOLOR_ARGB(pInner, r, g, b));
                CORNER(atData, pValue[3], D3DCOLOR_ARGB(outerId, r, g, b));
                CORNER(atData, pValue[3], D3DCOLOR_ARGB(outerId, r, g, b));
                CORNER(atData, pValue[2], D3DCOLOR_ARGB(outerId, r, g, b));
                CORNER(atData, pValue[0], D3DCOLOR_ARGB(pInner, r, g, b));
                curCount += 6;
            }
        }
    }
    DrawShape(GetDevice(), sizeof(FlatVertex), kFlatFormat, D3DPT_TRIANGLELIST, curCount, verticesData, NULL);
    DELETE_ARRAY(verticesData);
}

/**
 * Background pattern 3: a field of level bars that lies across the path, see DrawWave().
 *
 * It turns with the direction in which the avatar flies on the screen.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beat      Length of a beat, in ms.
 * @param beatRest  1 on the beat, falling to 0 before the next.
 * @param stage     The chart, for the direction of the path.
 * @param camera    From the world to the camera.
 * @param screen    From pixels to the screen.
 * @param world     Changes nothing, CTuneGameManager::world.
 * @callers CTuneGameManager::DrawPattern(), CTuneGameManager::DrawWarmUp()
 */
// FUNCTION: GC471 0x0065edd0
void DrawPattern3(int color, float time, float beat, float beatRest, StageData* stage, Matrix camera, Matrix screen, Matrix world)
{
    int countId = 0;
    unsigned char rId = (unsigned char)((color >> 24) & 255);
    unsigned char gData = (unsigned char)((color >> 16) & 255);
    unsigned char curB = (unsigned char)((color >> 8) & 255);
    unsigned char a = (unsigned char)(color & 255);
    int unusedRowsValue = 2;
    int unusedColumnsValue = 32;
    int frameItem = (int)(time * 60.0f / 1000.0f);
    Matrix placeNo;
    placeNo.Translation(ScreenWidth() / 2.0f, ScreenHeight() / 2.0f, 0.0f);
    float startNo = max(0.0f, min(time, stage->pathEnd * 1000.0f) - beat / 2.0f);
    float end = min(startNo + beat / 2.0f, stage->pathEnd * 1000.0f);
    Vec3 fromInfo = stage->PositionAt((int)startNo);
    Vec3 to = stage->PositionAt((int)end);
    fromInfo.Transform(camera);
    to.Transform(camera);
    Vec3 oneWay = to;
    oneWay -= fromInfo;
    oneWay.z = 0.0f;
    oneWay.Normalize();
    float newX = oneWay.x;
    float tmpY = oneWay.y;
    Matrix curTurn = {
        tmpY, newX, 0.0f, 0.0f,
        -newX, tmpY, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };
    placeNo.Multiply(curTurn);
    Matrix curPart;
    curPart.Translation(0.0f, -800.0f, 0.0f);
    placeNo.Multiply(curPart);
    curPart.Scaling(0.75f, 50.0f, 1.0f, 1.0f);
    placeNo.Multiply(curPart);
    D3DXMATRIX newTransform;
    GetWorld(&newTransform);
    D3DXMatrixMultiply(&newTransform, &newTransform, (const D3DXMATRIX*)&placeNo);
    D3DXMatrixMultiply(&newTransform, &newTransform, (const D3DXMATRIX*)&world);
    D3DXMatrixMultiply(&newTransform, &newTransform, (const D3DXMATRIX*)&screen);
    DrawWave(&newTransform, beat, beatRest, frameItem, D3DCOLOR_ARGB(a, rId, gData, curB));
}

/**
 * Background pattern 5: 32 rays in a ring that jump outward on the beat, each at random. The ring turns by 10 degrees
 * per second.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beatRest  1 on the beat, falling to 0 before the next.
 * @callers CTuneGameManager::DrawPattern(), CTuneGameManager::DrawWarmUp()
 */
// FUNCTION: GC471 0x0065f210
void DrawPattern5(int color, float time, float beatRest)
{
    int curCount = 0;
    unsigned char r = (unsigned char)((color >> 24) & 255);
    unsigned char g = (unsigned char)((color >> 16) & 255);
    unsigned char b = (unsigned char)((color >> 8) & 255);
    unsigned char theA = (unsigned char)(color & 255);
    int hands = 32;
    int parts = 3;
    int frame = (int)(time * 60.0f / 1000.0f);
    Matrix world;
    world.Translation(ScreenWidth() / 2.0f, ScreenHeight() / 2.0f, 0.0f);
    Vec3 curAxis = {0.0f, 0.0f, 1.0f};
    Matrix curTurn;
    curTurn.Rotate(curAxis, time * 0.01f);
    world.Multiply(curTurn);
    SetWorld(GetDevice(), (const D3DXMATRIX*)&world, 0);
    FlatVertex* verticesData = new FlatVertex[hands * parts * 6];
    FlatVertex* atData = verticesData;
    int shades3[4] = {0, theA, theA, 0};
    unsigned seed = frame;
    for (int it = 0; it < hands; it++) {
        int* shade;
        FlatPoint* theQ;
        FlatPoint oneP[8];
        NEXT_RANDOM(seed);
        float pJump = (float)((int)((seed >> 24) * beatRest) & ~15);
        float widthsData[4] = {4.5f, 9.0f, 0.046875f * pJump + 9.0f, 0.046875f * pJump + 13.5f};
        float radii[4] = {40.0f, 80.0f, 0.625f * pJump + 80.0f, 0.625f * pJump + 120.0f};
        float angle = it * 6.283184051513672f / hands;
        float sineInfo = SineRadians(angle);
        float cosine = CosineRadians(angle);
        for (int j = 0; j < 4; j++) {
            oneP[j * 2].x = -widthsData[j] * -sineInfo + radii[j] * cosine * 1.5f;
            oneP[j * 2].y = -widthsData[j] * cosine + radii[j] * sineInfo * 1.5f;
            oneP[j * 2 + 1].x = -sineInfo * widthsData[j] + radii[j] * cosine * 1.5f;
            oneP[j * 2 + 1].y = widthsData[j] * cosine + radii[j] * sineInfo * 1.5f;
        }
        theQ = oneP;
        shade = shades3;
        for (int k = 0; k < 3; k++, theQ += 2, shade++) {
            FLAT_CORNER(atData, theQ[0], D3DCOLOR_ARGB(shade[0], r, g, b));
            FLAT_CORNER(atData, theQ[1], D3DCOLOR_ARGB(shade[0], r, g, b));
            FLAT_CORNER(atData, theQ[3], D3DCOLOR_ARGB(shade[1], r, g, b));
            FLAT_CORNER(atData, theQ[3], D3DCOLOR_ARGB(shade[1], r, g, b));
            FLAT_CORNER(atData, theQ[2], D3DCOLOR_ARGB(shade[1], r, g, b));
            FLAT_CORNER(atData, theQ[0], D3DCOLOR_ARGB(shade[0], r, g, b));
            curCount += 6;
        }
    }
    DrawShape(GetDevice(), sizeof(FlatVertex), kFlatFormat, D3DPT_TRIANGLELIST, curCount, verticesData, NULL);
    DELETE_ARRAY(verticesData);
}
