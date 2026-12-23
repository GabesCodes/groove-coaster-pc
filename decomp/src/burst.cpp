/**
 * @file
 * The cloud of sparks around the avatar from a chain of 10 on. See CTuneGameManager::DrawBurst().
 */
#include <windows.h>
#include "track.h"
#include "judge.h"
#include "signs.h"
#include "score.h"

/**
 * The next number of a simple row of random numbers. Only the high bits are used.
 * @param seed  The number before. Is replaced.
 */
#define NEXT_RANDOM(seed) seed = (seed) * 1103515245 + 12345
/**
 * Adds one corner of a triangle and moves on to the next one.
 * @param at     Where to put it, a SignVertex pointer. Goes on by one.
 * @param p      Its place, a Vec3.
 * @param paint  Its ARGB color.
 * @param left   Its place in the texture from the left, 0 to 1.
 * @param top    The same from the top.
 */
#define CORNER(at, p, paint, left, top) at->x = (p).x; at->y = (p).y; at->z = (p).z; at->color = paint; at->u = left; at->v = top; at++

// FUNCTION: GC471 0x00645120
void CTuneGameManager::DrawBurst()
{
    GetDevice()->SetTransform(D3DTS_VIEW, (const D3DXMATRIX*)&camera);
    GetDevice()->SetTransform(D3DTS_PROJECTION, (const D3DXMATRIX*)&projection);
    SetWorld(GetDevice(), NULL, 0);
    if (bonusFrame != 0) {
        int thePlayer = Options()->localPlayer;
        int tmpLevel = Score(thePlayer)->ChainLevel();
        int myAge = bonusFrame;
        Matrix spinsNow[2];               // now and two frames ago
        for (int i = 0; i < 2; i++) {
            int theFrames = myAge - i * 2;
            float tilt = theFrames * 0.02f;
            Vec3 axisInfo;
            axisInfo.x = 0.0f;
            axisInfo.y = tilt;
            axisInfo.z = 1.0f;
            axisInfo.Normalize();
            spinsNow[i].Rotate(axisInfo, theFrames * 4.0f);
            float grown = (float)((theFrames > 90) ? 90 : theFrames);
            float mySize = (32400.0f - (180.0f - grown) * (180.0f - grown)) * 1.953125e-06f;
            Matrix myGrow;
            myGrow.Scaling(mySize, mySize, mySize, 1.0f);
            spinsNow[i].Multiply(myGrow);
        }
        int alpha = 160;
        float aPart = (myAge * 0.0055555556f > 1.0f) ? 1.0f : myAge * 0.0055555556f;
        float theRest = 1.0f - aPart;
        Matrix placeNow;
        placeNow.Translation(here.x * theRest + (10.0f * ahead.x + view.eye.x) * aPart, here.y * theRest + (10.0f * ahead.y + view.eye.y) * aPart, here.z * theRest + (10.0f * ahead.z + view.eye.z) * aPart);
        placeNow.Multiply(facing);
        SetWorld(GetDevice(), (const D3DXMATRIX*)&placeNow, 0);
        SignVertex* theVertices = new SignVertex[160 * 6];
        SignVertex* atData = theVertices;
        float leftData;
        float rightNo;
        float top;
        float bottom;
        if (tmpLevel == 1) {
            leftData = 0.25f;
            rightNo = 0.375f;
            top = 0.9375f;
            bottom = 1.0f;
        } else {
            leftData = 0.5f;
            rightNo = 0.625f;
            top = 0.1875f;
            bottom = 0.25f;
        }
        unsigned curSeed = 555;
        int curCount = 0;
        for (int kId = 0; kId < 160; kId++) {
            NEXT_RANDOM(curSeed);
            int x = (curSeed >> 23) - 256;
            NEXT_RANDOM(curSeed);
            int y = (curSeed >> 23) - 256;
            NEXT_RANDOM(curSeed);
            int zValue = (curSeed >> 23) - 256;
            int distance = x * x + y * y + zValue * zValue;
            if (distance < 224 * 224 || distance >= 256 * 256) {
                continue;
            }
            int r;
            int g;
            int b;
            if (1) {
                NEXT_RANDOM(curSeed);
                r = curSeed >> 24;
                NEXT_RANDOM(curSeed);
                g = curSeed >> 24;
                NEXT_RANDOM(curSeed);
                b = curSeed >> 24;
            } else {
                NEXT_RANDOM(curSeed);
                r = g = b = curSeed >> 24;
                NEXT_RANDOM(curSeed);
                NEXT_RANDOM(curSeed);
                b = min((int)(curSeed >> 25) + b, 255);
            }
            float theWidth;
            if (tmpLevel == 1) {
                theWidth = 0.3f;
            } else {
                theWidth = 0.6f;
            }
            Vec3 nowItem;
            nowItem.x = (float)x;
            nowItem.y = (float)y;
            nowItem.z = (float)zValue;
            nowItem.Transform(spinsNow[0]);
            Vec3 pLast;
            pLast.x = (float)x;
            pLast.y = (float)y;
            pLast.z = (float)zValue;
            pLast.Transform(spinsNow[1]);
            float pWayX = nowItem.x - pLast.x;
            float wayYNow = nowItem.y - pLast.y;
            float theLength = pWayX * pWayX + wayYNow * wayYNow;
            if (theLength == 0.0f) {
                pWayX = theWidth;
            } else {
                theLength = theWidth / sqrt(theLength);
                pWayX *= theLength;
                wayYNow *= theLength;
            }
            Vec3 pP[4];
            pP[0].x = pLast.x - pWayX + wayYNow;
            pP[0].y = pLast.y - wayYNow - pWayX;
            pP[0].z = pLast.z;
            pP[1].x = nowItem.x + pWayX + wayYNow;
            pP[1].y = nowItem.y + wayYNow - pWayX;
            pP[1].z = nowItem.z;
            pP[2].x = nowItem.x + pWayX - wayYNow;
            pP[2].y = nowItem.y + wayYNow + pWayX;
            pP[2].z = nowItem.z;
            pP[3].x = pLast.x - pWayX - wayYNow;
            pP[3].y = pLast.y - wayYNow + pWayX;
            pP[3].z = pLast.z;
            CORNER(atData, pP[0], D3DCOLOR_ARGB(alpha, r, g, b), leftData, top);
            CORNER(atData, pP[1], D3DCOLOR_ARGB(alpha, r, g, b), rightNo, top);
            CORNER(atData, pP[2], D3DCOLOR_ARGB(alpha, r, g, b), rightNo, bottom);
            CORNER(atData, pP[2], D3DCOLOR_ARGB(alpha, r, g, b), rightNo, bottom);
            CORNER(atData, pP[3], D3DCOLOR_ARGB(alpha, r, g, b), leftData, bottom);
            CORNER(atData, pP[0], D3DCOLOR_ARGB(alpha, r, g, b), leftData, top);
            curCount += 6;
        }
        SetStates(6, 4, 1);
        if (tmpLevel == 1) {
            DrawShape(GetDevice(), sizeof(SignVertex), kSignFormat, D3DPT_TRIANGLELIST, curCount, theVertices, &textures[15]);
        } else {
            DrawShape(GetDevice(), sizeof(SignVertex), kSignFormat, D3DPT_TRIANGLELIST, curCount, theVertices, &textures[16]);
        }
        SetStates(6, 4, 5);
        if (theVertices) {
            delete[] theVertices;
            theVertices = NULL;
        }
    }
}
