/**
 * @file
 * Draws the course with line, notes, avatars and the signs of a linked game. See CTuneGameManager::DrawStage().
 */
#include "track.h"
#include "avatar.h"
#include "signs.h"
#include "score.h"

/**
 * Whether a key of the keyboard is held down. From the engine, for the developers.
 * @param key  Windows' number of the key.
 * @return Not 0 when it is. Always 0 in our program.
 * @callers CTuneGameManager::DrawStage()
 */
// EXTERN: GC471 0x00452cc0
int KeyDown(int key);

/** Linked game: difference of two scores from which another avatar does not move further away, in points. */
// GLOBAL: GC471 0x006e8efc
extern const float kGapScore = 100000.0f;
/** Linked game: how far another avatar can be ahead or behind, in ms along the path. */
// GLOBAL: GC471 0x006e8ef8
extern const float kGapTime = 666.0f;
/** Linked game: most that this distance changes in a frame, in ms. */
// GLOBAL: GC471 0x006e8f00
extern const float kGapStep = 4.0f;
/** Linked game: how fast what was left at a cut goes back to 0, in ms per frame. See PlayerGap::slide. */
// GLOBAL: GC471 0x006e8f04
extern const float kSlideStep = 5.0f;
/** Size of the own avatar. */
// GLOBAL: GC471 0x006e8f14
extern const float kOwnSize = 1.0f;
/**
 * Unit for the distance of the avatar's fading copies, in ms. The last copy is up to one of these behind it below a
 * chain of 100, and two to four from there to a chain of 1000.
 */
// GLOBAL: GC471 0x006e8f18
extern const float kTrailStep = 50.0f;
/**
 * The present RouteKey has its own fog. Set by CTuneGameManager::DrawScenery(), so that the line is drawn in fog too.
 */
// GLOBAL: GC471 0x007e1040
bool forceFog;

/**
 * Makes an RGBA color.
 * @param r  Red, 0 to 255.
 * @param g  Green, 0 to 255.
 * @param b  Blue, 0 to 255.
 * @param a  Alpha, 0 to 255.
 */
#define PACK_COLOR(r, g, b, a) (((r) & 255) << 24 | ((g) & 255) << 16 | ((b) & 255) << 8 | ((a) & 255))

// FUNCTION: GC471 0x0064da90
void CTuneGameManager::DrawStage()
{
    int red[4];
    int greenNo[4];
    int curBlue[4];
    for (int i = 0; i < 4; i++) {
        PlayerColor(i, &red[i], &greenNo[i], &curBlue[i]);
        PlayerSpread(i, &spread[i].x, &spread[i].y, &spread[i].z);
    }
    int players = Options()->players;
    int local = Options()->localPlayer;
    StageData* current = Stages()->Current();
    int cutIndexNo = current == NULL ? 0 : current->CutIndex((int)time);
    if (cutIndexNo != cut) {
        for (int i = 0; i < 4; i++) {
            gaps[i].slide += gaps[i].ahead;
            gaps[i].ahead = 0.0f;
        }
        cut = cutIndexNo;
    }
    float theTimes[4];
    float scores[4];
    if (Config()->spreadPlayers != 0) {
        for (int i = 0; i < players; i++)
            scores[i] = Score(i)->Base();
        for (int i = 0; i < players; i++) {
            float lead = max(-kGapScore, min(kGapScore, scores[i] - scores[local]));
            float goalId = lead / kGapScore * kGapTime;
            float shiftData = gaps[i].ahead;
            if (goalId > gaps[i].ahead) {
                gaps[i].ahead += min(kGapStep, goalId - gaps[i].ahead);
                shiftData = gaps[i].ahead;
            } else if (goalId < gaps[i].ahead) {
                gaps[i].ahead -= min(kGapStep, gaps[i].ahead - goalId);
                shiftData = gaps[i].ahead;
            }
            if (gaps[i].slide > 0.0f) {
                float by = min(kSlideStep, gaps[i].slide);
                gaps[i].slide -= by;
            } else if (gaps[i].slide < 0.0f) {
                float by = max(-kSlideStep, gaps[i].slide);
                gaps[i].slide -= by;
            }
            shiftData += gaps[i].slide;
            float when = max(0.0f, time + shiftData);
            places[i] = stage->PositionAt((int)when);
            theTimes[i] = when;
        }
    } else {
        for (int i = 0; i < players; i++) {
            places[i] = here;
            theTimes[i] = time;
        }
    }
    GetDevice()->SetTransform(D3DTS_VIEW, (const D3DXMATRIX*)&camera);
    GetDevice()->SetTransform(D3DTS_PROJECTION, (const D3DXMATRIX*)&projection);
    SetWorld(GetDevice(), NULL, 0);
    if (forceFog || stage->fog)
        GetDevice()->SetRenderState(D3DRS_FOGENABLE, TRUE);
    {
        float myBeats = (float)stage->routeSpan;
        RouteKey* routeNo = NULL;
        int routeIndex = stage->RouteIndex((int)time);
        if (routeIndex >= 0 && stage->routeTimes[routeIndex] <= time) {
            routeNo = &stage->routeKeys[routeIndex];
            myBeats = routeNo->beats;
        }
        int lastBeat = (int)(time / (int)beat * beat);
        int pFrom = (int)max(0.0f, lastBeat - max(beat * myBeats, beat));
        int curTo = (int)min(lastBeat + beat * myBeats, stage->pathEnd * 1000.0f);
        float thisLight = swing * 0.6f + 0.4f;
        HsvColor frontId;
        frontId.FromRgb(stage->routeAhead >> 24 & 255, stage->routeAhead >> 16 & 255, stage->routeAhead >> 8 & 255);
        frontId.ToRgb();
        HsvColor thisBack;
        thisBack.FromRgb(stage->routeBehind >> 24 & 255, stage->routeBehind >> 16 & 255, stage->routeBehind >> 8 & 255);
        thisBack.ToRgb();
        int frontNearNo = PACK_COLOR(frontId.r, frontId.g, frontId.b, (int)(thisLight * 255.0f));
        int frontFarWork = PACK_COLOR(frontId.r, frontId.g, frontId.b, (int)(thisLight * 255.0f * 0.5f));
        int backNear = PACK_COLOR(thisBack.r, thisBack.g, thisBack.b, (int)(thisLight * 255.0f));
        int backDim = PACK_COLOR(thisBack.r, thisBack.g, thisBack.b, (int)(thisLight * 255.0f * 0.25f));
        int backFar = BlendColors(backNear, backDim, 0.4f);
        SetStates(6, 4, 1);
        PushWorld(GetDevice());
        if (Options()->itemMode != 5 && Options()->itemMode != 12) {
            if (stage->finish * 1000.0f > time) {
                if (Options()->itemMode != 16 && Options()->itemMode != 19 && Rule()->alternate == 0) {
                    if (KeyDown(37) == 0) {
                        if (players > 1) {
                            D3DXMATRIX flat;
                            D3DXMatrixIdentity(&flat);
                            D3DXMatrixMultiply(&flat, &flat, (const D3DXMATRIX*)&camera);
                            D3DXMatrixMultiply(&flat, &flat, (const D3DXMATRIX*)&projection);
                            float edge = pFrom + (time - pFrom) / 3.0f;
                            SaveLine(stage, &ahead, edge, time, -1.0f);
                            for (int i = 0; i < players; i++) {
                                if (i != local) {
                                    int color = PACK_COLOR(red[i], greenNo[i], curBlue[i], (int)(thisLight * 72.0f));
                                    float when = theTimes[i];
                                    DrawSavedLine(stage, &flat, color, color, spread[i].x, spread[i].y, spread[i].z, -1.0f);
                                }
                            }
                            edge = (curTo - time) / 3.0f + time;
                            SaveLine(stage, &ahead, time, edge, -1.0f);
                            for (int i = 0; i < players; i++) {
                                if (i != local) {
                                    int color = PACK_COLOR(red[i], greenNo[i], curBlue[i], (int)(thisLight * 72.0f));
                                    float when = theTimes[i];
                                    DrawSavedLine(stage, &flat, color, color, spread[i].x, spread[i].y, spread[i].z, -1.0f);
                                }
                            }
                        }
                    } else {
                        for (int i = 0; i < players; i++) {
                            if (i != local) {
                                int color = PACK_COLOR(red[i], greenNo[i], curBlue[i], (int)(thisLight * 72.0f));
                                float when = theTimes[i];
                                DrawTrack((float)pFrom, time, color, color, spread[i].x, spread[i].y, spread[i].z, -1.0f);
                                DrawTrack(time, (float)curTo, color, color, spread[i].x, spread[i].y, spread[i].z, -1.0f);
                            }
                        }
                    }
                }
                DrawTrack((float)pFrom, time, backFar, backNear, 0.0f, 0.0f, 0.0f, -1.0f);
                DrawTrack(time, (float)curTo, frontNearNo, frontFarWork, 0.0f, 0.0f, 0.0f, -1.0f);
            } else {
                float startNo = 0.0f;
                float end = stage->pathEnd * 1000.0f;
                float part = (time - stage->finish * 1000.0f) / 100.0f;
                part = max(0.0f, min(1.0f, part));
                Color curFade;
                curFade.Unpack(backFar);
                curFade.a *= part;
                int color = curFade.Pack();
                DrawTrack(startNo, end, color, color, 0.0f, 0.0f, 0.0f, -1.0f);
            }
        }
        PopWorld(GetDevice());
        SetStates(6, 4, 5);
        if (forceFog || stage->fog)
            GetDevice()->SetRenderState(D3DRS_FOGENABLE, FALSE);
    }
    if (Options()->controllers == 1 || Options()->controllers == 3) {
        for (int i = 0; i < players; i++) {
            if (hitFrames[i] != 0) {
                if (Options()->itemMode != 16 && Options()->itemMode != 19 && Rule()->alternate == 0 && i != local && Display()->hitEffect == 1) {
                    Sprite* sprite = effects[i + 193];
                    if (sprite != NULL) {
                        int shown = Display()->hitFrames - hitFrames[i];
                        if (shown > sprite->FrameCount())
                            shown = sprite->FrameCount();
                        Sprites()->Add(sprite);
                        sprite->frame = shown;
                        sprite->color.r = red[i] / 255.0f;
                        sprite->color.g = greenNo[i] / 255.0f;
                        sprite->color.b = curBlue[i] / 255.0f;
                        sprite->color.a = 1.0f;
                        sprite->position.x = places[i].x + spread[i].x;
                        sprite->position.y = places[i].y + spread[i].y;
                        sprite->position.z = places[i].z + spread[i].z;
                        sprite->scale.Place(0.015f, 0.015f, 1.0f);
                    }
                }
                hitFrames[i]--;
            }
        }
    }
    {
        float glow = swing / 2.0f * 0.7f + 0.3f;
        DrawNotes((const D3DXMATRIX*)&facing, glow);
        spritesMirrored = true;
        Sprites()->DrawList(2, &facing);
        SetState(0, 1);
        SetState(9, 1);
        Sprites()->DrawList(0, &facing);
        SetState(0, 0);
        SetState(9, 0);
        Sprites()->DrawList(1, &facing);
        spritesMirrored = false;
    }
    {
        if (Options()->itemMode != 16 && Options()->itemMode != 19 && Rule()->alternate == 0) {
            for (int i = 0; i < players; i++) {
                if (i != local) {
                    ItemData* look = Avatars()->Find(PlayerOf(i)->AvatarId());
                    int rNo;
                    int g;
                    int bNo;
                    if (Options()->controllers == 1 || Options()->controllers == 3) {
                        PlayerColor(i, &rNo, &g, &bNo);
                    } else {
                        rNo = (int)(look->color.r * 255.0f);
                        g = (int)(look->color.g * 255.0f);
                        bNo = (int)(look->color.b * 255.0f);
                    }
                    int aId = (int)(look->color.a * 255.0f * 0.5f);
                    DrawTarget(i, rNo, g, bNo, aId);
                    DrawFeedback(i, rNo, g, bNo, aId);
                }
            }
        }
        ItemData* avatar = Avatars()->Find(PlayerOf(local)->AvatarId());
        int ownRed;
        int ownGreenNo;
        int ownBlueNow;
        if (Options()->controllers == 1 || Options()->controllers == 3) {
            PlayerColor(local, &ownRed, &ownGreenNo, &ownBlueNow);
        } else {
            ownRed = (int)(avatar->color.r * 255.0f);
            ownGreenNo = (int)(avatar->color.g * 255.0f);
            ownBlueNow = (int)(avatar->color.b * 255.0f);
        }
        int ownAlphaNo = (int)(avatar->color.a * 255.0f);
        DrawTarget(local, ownRed, ownGreenNo, ownBlueNow, ownAlphaNo);
        DrawFeedback(local, ownRed, ownGreenNo, ownBlueNow, ownAlphaNo);
        Sprites()->DrawList(3, &facing);
        Vec3 drawnNo[4];
        int theOwn = Options()->localPlayer;
        if (Options()->itemMode != 16 && Options()->itemMode != 19 && Rule()->alternate == 0) {
            for (int i = 0; i < players; i++) {
                if (i != theOwn) {
                    float atData = min(theTimes[i], stage->pathEnd * 1000.0f);
                    float myBefore = max(0.0f, min(atData - beat / 2.0f, stage->pathEnd * 1000.0f));
                    Vec3 placeNo = stage->PositionAt((int)atData);
                    Vec3 last = stage->PositionAt((int)myBefore);
                    drawnNo[i] = placeNo;
                    int r = red[i];
                    int g = greenNo[i];
                    int bId = curBlue[i];
                    float alpha = Display()->otherAlpha;
                    float sizeNo = Display()->otherSize;
                    float curAngle = Display()->hitTurns * 6.28f * hitFrames[i] / Display()->hitFrames;
                    if (Display()->grayHits != 0) {
                        if (hitFrames[i] != 0)
                            r = g = bId = 127;
                        else
                            r = g = bId = 255;
                    } else if (hitFrames[i] != 0) {
                        HitColor(i, &r, &g, &bId);
                    }
                    DrawAvatar(i, r, g, bId, alpha, sizeNo, &placeNo, &last, curAngle);
                }
            }
        }
        Sprites()->DrawList(4, &facing);
        {
            float atData = min(time, stage->pathEnd * 1000.0f);
            float myBefore = max(0.0f, min(atData - beat / 2.0f, stage->pathEnd * 1000.0f));
            Vec3 placeNow = stage->PositionAt((int)atData);
            Vec3 last = stage->PositionAt((int)myBefore);
            drawnNo[theOwn] = placeNow;
            float curAngle = 0.0f;
            int r = 255;
            int g = 255;
            int curB = 255;
            float alphaNo = 1.0f;
            int curKeyIndex = stage->RouteIndex((int)time);
            if (curKeyIndex >= 0 && stage->routeTimes[curKeyIndex] <= time) {
                RouteKey* key = &stage->routeKeys[curKeyIndex];
                Color colorId;
                colorId.Unpack(key->color);
                if (key->blend == true && curKeyIndex + 1 < stage->routeCount) {
                    RouteKey* nextData = &stage->routeKeys[curKeyIndex + 1];
                    int theLength = stage->routeTimes[curKeyIndex + 1] - stage->routeTimes[curKeyIndex];
                    int passed = (int)(time - stage->routeTimes[curKeyIndex]);
                    float part = (float)passed / theLength;
                    Color myGoal;
                    myGoal.Unpack(nextData->color);
                    colorId.r = (myGoal.r - colorId.r) * part + colorId.r;
                    colorId.g = (myGoal.g - colorId.g) * part + colorId.g;
                    colorId.b = (myGoal.b - colorId.b) * part + colorId.b;
                    colorId.a = (myGoal.a - colorId.a) * part + colorId.a;
                }
                r = (int)(colorId.r * 255.0f);
                g = (int)(colorId.g * 255.0f);
                curB = (int)(colorId.b * 255.0f);
                alphaNo = colorId.a;
            }
            if (Options()->controllers == 1 || Options()->controllers == 3)
                curAngle = Display()->hitTurns * 6.28f * hitFrames[theOwn] / Display()->hitFrames;
            Vec3 curOwnPlace;
            Vec3 ownLastValue;
            if (avatar->unknown14 == 0) {
                curOwnPlace = placeNow;
                ownLastValue = last;
            } else {
                DrawAvatar(theOwn, r, g, curB, 1.0f, kOwnSize, &placeNow, &last, curAngle);
            }
            {
                ScoreState* score = Score(theOwn);
                if (score != NULL) {
                    int level = score->ChainLevel();
                    if (level == 0) {
                        if (trailPart >= 0.0f) {
                            trailPart = -1.0f;
                            for (unsigned i = 0; i < 4; i++)
                                trailShown[i] = false;
                        }
                    } else if (level < 3) {
                        int theFull = level == 1 ? 100 : 1000;
                        int chainInfo = min(theFull, score->Chain());
                        float thisSizeStart = level == 1 ? 1.0f : 1.5f;
                        float pSizeGrowth = level == 1 ? 0.0f : 1.0f;
                        float theSpanStart = level == 1 ? 0.0f : 2.0f;
                        float spanGrowth = level == 1 ? 1.0f : 2.0f;
                        float thisNow = beatPart;
                        float theTrailSize = chainInfo * pSizeGrowth / theFull + thisSizeStart;
                        float span = chainInfo * spanGrowth / theFull + theSpanStart;
                        float copiesNo = 0.0f;
                        if (chainInfo > 500)
                            copiesNo = 4.0f;
                        else if (chainInfo > 100)
                            copiesNo = 3.0f;
                        else if (chainInfo > 50)
                            copiesNo = 2.0f;
                        else
                            copiesNo = 1.0f;
                        bool showsId = false;
                        if (trailShown[0] != true) {
                            if (trailPart > thisNow)
                                showsId = true;
                        } else {
                            showsId = true;
                        }
                        if (showsId == true) {
                            for (unsigned i = 0; i < copiesNo; i++) {
                                float phase = thisNow - 1.0f / copiesNo * i;
                                if (phase < 0.0f && trailShown[i] == true) {
                                    while (phase < 0.0f)
                                        phase += 1.0f;
                                }
                                if (phase > 0.0f) {
                                    trailShown[i] = true;
                                    float reach = kTrailStep * span;
                                    float when = atData >= stage->pathEnd * 1000.0f ? atData : max(0.0f, atData - phase * phase * reach);
                                    float faintNo = (1.0f - phase) * 0.5f;
                                    float sizeNo = 1.0f + (kOwnSize * theTrailSize - 1.0f) * phase;
                                    PlayerData* playerNo = PlayerOf(theOwn);
                                    if (playerNo != NULL && playerNo->AvatarId() == 8)
                                        faintNo /= 2.0f;
                                    myBefore = max(0.0f, min(when - beat / 2.0f, stage->pathEnd * 1000.0f));
                                    placeNow = stage->PositionAt((int)when);
                                    last = stage->PositionAt((int)myBefore);
                                    DrawAvatar(theOwn, r, g, curB, faintNo * alphaNo, sizeNo, &placeNow, &last, 0.0f);
                                }
                            }
                        }
                        trailPart = thisNow;
                    }
                }
            }
            if (avatar->unknown14 == 0)
                DrawAvatar(theOwn, r, g, curB, 1.0f, kOwnSize, &curOwnPlace, &ownLastValue, curAngle);
            if (Options()->controllers == 1 || Options()->controllers == 3) {
                if (Options()->itemMode != 16 && Options()->itemMode != 19 && Rule()->alternate == 0) {
                    float size = 1.5f;
                    float x = 0.0f;
                    float y = -0.5f;
                    int mySelf = Options()->localPlayer;
                    int myPoints = (int)Score(mySelf)->Base();
                    int nearest = 999999;
                    for (int i = 0; i < Options()->players; i++) {
                        if (i == mySelf)
                            continue;
                        int gap = abs(myPoints - (int)Score(i)->Base());
                        if (gap < nearest)
                            nearest = gap;
                    }
                    int rank = Score(theOwn)->Place();
                    if (myPoints == 0 && nearest == 0) {
                        Sprite* sprite = effects[8];
                        if (sprite != NULL) {
                            Sprites()->Add(sprite);
                            sprite->MoveTo(drawnNo[theOwn].x + spread[theOwn].x, drawnNo[theOwn].y + spread[theOwn].y, drawnNo[theOwn].z + spread[theOwn].z);
                            sprite->frame = frame % sprite->FrameCount();
                            size = 0.04f;
                            sprite->scale.Place(size, size, 1.0f);
                        }
                    } else {
                        if (signTime > 0 && time - signTime < 180.0f)
                            size += 2.0f * SineRadians((time - signTime) * 3.14f / 180.0f);
                        if (nearest <= 10000)
                            size += 1.5f;
                        else if (nearest <= 100000)
                            size += (100000 - nearest) * 1.5f / 90000.0f;
                        size = size * 0.8f + size * 0.2f * swing;
                        Signs()->DrawPlace(GetDevice(), D3DXVECTOR3(drawnNo[theOwn].x + spread[theOwn].x, drawnNo[theOwn].y + spread[theOwn].y, drawnNo[theOwn].z + spread[theOwn].z), x, y, rank, size);
                    }
                }
            }
            if (Options()->controllers == 1 || Options()->controllers == 3) {
                if (Options()->itemMode != 16 && Options()->itemMode != 19 && Rule()->alternate == 0) {
                    for (int i = 0; i < Options()->players; i++) {
                        if (i != theOwn)
                            Signs()->DrawName(GetDevice(), D3DXVECTOR3(drawnNo[i].x + spread[i].x, drawnNo[i].y + spread[i].y, drawnNo[i].z + spread[i].z), 0.0f, -0.3f, i, 1.0f);
                    }
                    if (signTime > 0) {
                        int shown = (int)((time - signTime) / step);
                        if (shown < 50) {
                            if (signKind < 0)
                                Signs()->DrawPassed(GetDevice(), D3DXVECTOR3(drawnNo[theOwn].x + spread[theOwn].x, drawnNo[theOwn].y + spread[theOwn].y, drawnNo[theOwn].z + spread[theOwn].z), 0.0f, -0.5f, shown, 1.0f);
                            else
                                Signs()->DrawOvertaken(GetDevice(), D3DXVECTOR3(drawnNo[theOwn].x + spread[theOwn].x, drawnNo[theOwn].y + spread[theOwn].y, drawnNo[theOwn].z + spread[theOwn].z), 0.0f, -0.5f, shown, 1.0f);
                        }
                    }
                }
            }
        }
    }
}
