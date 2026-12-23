/**
 * @file
 * Judges a frame and starts the sounds and sprites that answer the player. See CTuneGameManager::UpdateFeedback().
 *
 * The small functions at the top belong to StageData and Judge.
 */
#include <stdlib.h>
#include <windows.h>
#include "track.h"
#include "sprite.h"
#include "judge.h"
#include "score.h"
#include "avatar.h"
#include "voice.h"

/**
 * Index of the path point to use for a trail.
 *
 * On a sustained note's exact first millisecond Note::PathIndex() gives -1, and the original reads the entry before the
 * path. That can crash, so our program takes the first one.
 * @param key  Index from Note::PathIndex(), -1 for none.
 */
#ifdef PORT_FILES
#define FIRST_KEY(key) max(0, key)
#else
#define FIRST_KEY(key) key
#endif

// FUNCTION: GC471 0x0043bd80
int StageData::NoteIndex(unsigned lane, int time)
{
    if (lane < noteCounts.size()) {
        return KeyIndex(time, noteTimes[lane], noteCounts[lane]);
    }
    return -1;
}

// FUNCTION: GC471 0x0043bde0
bool Judge::HasHitAdlib()
{
    return hitAdlib && !fullShotToo;
}

// FUNCTION: GC471 0x0043be60
bool Judge::LeftFreeTap()
{
    return freeTapSide[0];
}

// FUNCTION: GC471 0x0043be80
bool Judge::RightFreeTap()
{
    return freeTapSide[1];
}

// FUNCTION: GC471 0x00645080
void CTuneGameManager::PlaceBefore(unsigned player, Vec3* place)
{
    if (player < (unsigned)Options()->players) {
        *place = places[player];
        *place -= here;
        *place += before;
    }
}

// FUNCTION: GC471 0x006450e0
void CTuneGameManager::PlaceOf(unsigned player, Vec3* place)
{
    if (player < (unsigned)Options()->players) {
        *place = places[player];
    }
}

// FUNCTION: GC471 0x006401e0
void CTuneGameManager::UpdateFeedback()
{
    float frameLengthData = 1000.0f / 60.0f;
    int now = (int)((frame + frameOffset) * frameLengthData);
    int me = Options()->localPlayer;
    if (frameOffset > 0) {
        int local = Options()->localPlayer;
        for (int i = 1; i <= frameOffset; i++) {
            int at = frame + i;
            int theWhen = (int)(at * frameLengthData);
            judges[local]->Update(theWhen, at);
            scores[local]->Update(theWhen);
        }
    }
    if (Score(me)->BonusTime() != -1) {
        bonusFrame = (int)((now - Score(me)->BonusTime()) / frameLengthData);
    } else {
        bonusFrame = 0;
    }
    if (Find(me)->LeftFreeTap() == true) {
        GuideVoice()->PlayFreeTap(0, false);
    }
    if (Find(me)->RightFreeTap() == true) {
        GuideVoice()->PlayFreeTap(1, false);
    }
    if (Find(me)->HasHitAdlib() == true) {
        GuideVoice()->Play(0);
    }
    for (unsigned side = 0; side < 2; side++) {
        if (Find(me)->IsMuted(side)) {
            GuideVoice()->Mute(side);
        } else {
            GuideVoice()->Unmute(side);
        }
    }
    for (int lane = 0; lane < (int)stage->noteCounts.size(); lane++) {
        int indexValue = stage->NoteIndex(lane, now);
        if (indexValue >= 0) {
            int count = stage->noteCounts[lane];
            Note* notesNo = stage->notes[lane];
            while (indexValue > 0 && (now <= notesNo[indexValue].missTime || IsAdlib(&notesNo[indexValue]))) {
                indexValue--;
            }
            while (indexValue < count && now >= notesNo[indexValue].early) {
                if (Find(me)->IsDone(lane, indexValue, 0, -1) != true) {
                    Note* note = &notesNo[indexValue];
                    int start = Find(me)->StartTime(lane, indexValue, 0, false, -1);
                    Color color;
                    color.Unpack(note->burstColor);
                    switch (note->kind) {
                    case MARK_SCRATCH:
                        if (start >= note->early && now < note->late && note->unknown20 >= 0 && note->unknown24 >= 0 && frame % 6 == 0) {
                            Sprite* sprite = FindMarkSprite(note->unknown20, note->unknown24);
                            if (sprite != NULL) {
                                Sprites()->Add(sprite);
                                sprite->frame = 0;
                                int part = note->PathIndex((int)time);
                                int oneKey = FIRST_KEY(min(note->pathCount - 2, part));
                                Vec3 along = note->path[oneKey + 1].position;
                                along -= note->path[oneKey].position;
                                Vec3 across;
                                across.Place(4.0f, 0.0f, 0.0f);
                                Rotation rotationId;
                                rotationId.FromDirection(along);
                                Matrix oneMatrix = rotationId.ToMatrix();
                                across.Transform(oneMatrix);
                                along.Normalize();
                                Matrix spinValue;
                                spinValue.Rotate(along, part * 45.0f);
                                across.Transform(spinValue);
                                along *= -4.0f;
                                across.Add(along);
                                Vec3 placeNo = here;
                                sprite->MoveTo(placeNo.x, placeNo.y, placeNo.z);
                                sprite->scale.Place(0.025f, 0.025f, 1.0f);
                                sprite->shift.Set(across);
                                sprite->color = color;
                            }
                        }
                        break;
                    case MARK_BEAT:
                        if (start >= note->early && now < note->late && note->unknown20 >= 0 && note->unknown24 >= 0 && frame % 5 == 0) {
                            for (int jNo = 0; jNo < 2; jNo++) {
                                Sprite* spark = FindMarkSprite(note->unknown20, note->unknown24);
                                if (spark != NULL) {
                                    Sprites()->Add(spark);
                                    spark->frame = 0;
                                    float speed = (rand() % 50 + 75) / 100.0f;
                                    float offsetXId = (rand() % 500 + 200) / 1000.0f;
                                    float curOffsetZ = (rand() % 800 - 400) / 1000.0f;
                                    float sizeValue = (rand() % 50 + 75) / 100.0f * 0.025f;
                                    if (jNo % 2 == 1) {
                                        offsetXId = -offsetXId;
                                    }
                                    int thePart2 = note->PathIndex((int)time);
                                    int key2 = FIRST_KEY(min(note->pathCount - 2, thePart2));
                                    Vec3 tmpAlong2 = note->path[key2 + 1].position;
                                    tmpAlong2 -= note->path[key2].position;
                                    Vec3 offset;
                                    offset.Place(offsetXId, 0.0f, curOffsetZ);
                                    Rotation rotation2Id;
                                    rotation2Id.FromDirection(tmpAlong2);
                                    Matrix matrix2Id = rotation2Id.ToMatrix();
                                    offset.Transform(matrix2Id);
                                    spark->speed = speed;
                                    spark->MoveTo(here.x + offset.x, here.y + offset.y, here.z + offset.z);
                                    spark->scale.Place(sizeValue, sizeValue, 1.0f);
                                    spark->shift.Set(offset);
                                    spark->shift.Subtract(tmpAlong2);
                                    spark->shift.Normalize();
                                    spark->color = color;
                                }
                            }
                        }
                        break;
                    case MARK_DUAL_HOLD:
                        if (Find(me)->IsStarted(lane, indexValue, 0, true, -1) != true) {
                            break;
                        }
                    case MARK_HOLD:
                    case MARK_SLIDE_HOLD:
                        if (start >= note->early && now < note->late && note->unknown20 >= 0 && note->unknown24 >= 0 && frame % 4 == 0) {
                            Sprite* trail = FindMarkSprite(note->unknown20, note->unknown24);
                            if (trail != NULL) {
                                Sprites()->Add(trail);
                                trail->frame = 0;
                                int curPart3 = note->PathIndex((int)time);
                                int key3 = FIRST_KEY(min(note->pathCount - 2, curPart3));
                                Vec3 back = note->path[key3].position;
                                back -= note->path[key3 + 1].position;
                                back.Normalize();
                                back.Scale(4.0f);
                                Vec3 place3 = here;
                                trail->MoveTo(place3.x, place3.y, place3.z);
                                trail->scale.Place(0.025f, 0.025f, 1.0f);
                                trail->shift.Set(back);
                                trail->color = color;
                            }
                        }
                        break;
                    }
                }
                indexValue++;
            }
        }
    }
    for (int rowNo = 0; rowNo < (int)stage->noteCounts.size(); rowNo++) {
        int totalNo = stage->noteCounts[rowNo];
        int* curTimes = stage->noteTimes[rowNo];
        Note* list = stage->notes[rowNo];
        int* firstId = &firstOpen[rowNo];
        bool blocked = false;
        for (int kId = *firstId; kId < totalNo; kId++) {
            Note* mark = &list[kId];
            int appear = mark->appearFrame;
            int finishInfo = mark->finishFrame;
            if (frame < appear) {
                continue;
            }
            bool oneDone = Find(me)->IsDone(rowNo, kId, 0, -1);
            int gradeNo = Find(me)->GradeOf(rowNo, kId, 0, -1);
            int hitTimeData = Find(me)->FinishTime(rowNo, kId, 0, false, -1);
            if (Find(me)->Controllers() > 1 && IsDual(mark, false) != true) {
                if (Find(me)->HasHit(rowNo, kId, 0) == true) {
                    oneDone = true;
                    gradeNo = 1;
                    hitTimeData = Find(me)->FirstHit(rowNo, kId, 0);
                }
            }
            if (oneDone != true) {
                break;
            }
            if (gradeNo == 0 || frame > finishInfo) {
                if (blocked != true) {
                    *firstId = kId;
                }
                continue;
            }
            Color burstNo;
            burstNo.Unpack(mark->burstColor);
            switch (mark->kind) {
            case MARK_SLIDE:
                break;
            default:
                if (blocked != true) {
                    *firstId = kId;
                }
                break;
            }
        }
    }
    for (int player = 0; player < Options()->players; player++) {
        if (player == me) {
            int level = Score(player)->ChainLevel();
            if ((frame + player) % 16 == 0 || (level == 1 && (frame + player) % 16 == 0) || (level == 2 && (frame + player) % 8 == 0)) {
                Sprite* hit = NextHit(player, rand() % 2);
                if (hit != NULL) {
                    Sprites()->Add(hit);
                    hit->frame = 0;
                    float theSpreadX;
                    float spreadYId;
                    float spreadZItem;
                    PlayerSpread(player, &theSpreadX, &spreadYId, &spreadZItem);
                    Vec3 currentId;
                    PlaceOf(player, &currentId);
                    Vec3 lastInfo;
                    PlaceBefore(player, &lastInfo);
                    currentId.x += theSpreadX;
                    currentId.y += spreadYId;
                    currentId.z += spreadZItem;
                    lastInfo.x += theSpreadX;
                    lastInfo.y += spreadYId;
                    lastInfo.z += spreadZItem;
                    float shrink = (player == me) ? 1.0f : 0.5f;
                    Vec3 originData = currentId;
                    Vec3 awayId = lastInfo;
                    awayId -= currentId;
                    originData += awayId;
                    awayId.Normalize();
                    Rotation theHeading;
                    theHeading.FromDirection(awayId);
                    Matrix turn = theHeading.ToMatrix();
                    Vec3 oneUp;
                    oneUp.Place(0.0f, 1.0f, 0.0f);
                    oneUp.Transform(turn);
                    oneUp.Normalize();
                    oneUp.Divide((rand() % 100 + 50) / 100.0f);
                    Vec3 axis = awayId;
                    awayId.Add(oneUp);
                    awayId.Normalize();
                    Matrix rollNo;
                    rollNo.Rotate(axis, (float)(rand() % 360));
                    awayId.Transform(rollNo);
                    hit->MoveTo(originData.x, originData.y, originData.z);
                    hit->angle = (float)(rand() % 360);
                    if (level == 2) {
                        awayId.Scale(stage->routeBeats);
                        hit->speed = (rand() % 50) / 50.0f + 0.5f;
                        hit->scale.Place(0.025f * shrink, 0.025f * shrink, 1.0f);
                    } else if (level == 1) {
                        awayId.Scale(stage->routeBeats / 2.0f);
                        hit->speed = (rand() % 50) / 50.0f + 0.5f;
                        hit->scale.Place(0.025f * shrink, 0.025f * shrink, 1.0f);
                    } else {
                        awayId.Scale(stage->routeBeats / 4.0f);
                        hit->speed = (rand() % 50) / 50.0f + 0.5f;
                        hit->scale.Place(0.0125f * shrink, 0.0125f * shrink, 1.0f);
                    }
                    hit->shift.Set(awayId);
                }
            }
        }
    }
}
