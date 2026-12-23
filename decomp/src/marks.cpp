/**
 * @file
 * Draws the notes: symbols, lines, rings and the marks for MISS, AD-LIB and so on. See `view.h`.
 */
#include "track.h"
#include "sprite.h"
#include "judge.h"
#include "voice.h"

// FUNCTION: GC471 0x00644cc0
void CTuneGameManager::ShowChain(const Vec3* place, int side, int time)
{
    int startNo = time;
    int end = (int)(startNo + beat * 2.0f);
    if (end >= this->time) {
        float part = (this->time - startNo) / (end - startNo);
        Sprite* sprite = NextChain(side);
        if (sprite != NULL) {
            Sprites()->Add(sprite);
            sprite->frame = (int)(sprite->FrameCount() * part);
            sprite->MoveTo(place->x, place->y, place->z);
            sprite->scale.Place(0.04f, 0.04f, 1.0f);
        }
    }
}

// FUNCTION: GC471 0x00644db0
void CTuneGameManager::ShowSaved(const Vec3* place, int side, int time)
{
    int startNo = time;
    int end = (int)(startNo + beat * 2.0f);
    if (end >= this->time) {
        float part = (this->time - startNo) / (end - startNo);
        Sprite* sprite = NextSaved(side);
        if (sprite != NULL) {
            Sprites()->Add(sprite);
            sprite->frame = (int)(sprite->FrameCount() * part);
            sprite->MoveTo(place->x, place->y, place->z);
            sprite->scale.Place(0.04f, 0.04f, 1.0f);
        }
    }
}

// FUNCTION: GC471 0x00644ea0
void CTuneGameManager::ShowMiss(const Vec3* place, int side, int time)
{
    int startNo = time;
    int end = (int)(startNo + beat * 2.0f);
    if (end >= this->time) {
        float part = (this->time - startNo) / (end - startNo);
        Sprite* sprite = NextMiss(side);
        if (sprite != NULL) {
            Sprites()->Add(sprite);
            sprite->frame = (int)(sprite->FrameCount() * part);
            sprite->MoveTo(place->x, place->y, place->z);
            sprite->scale.Place(0.04f, 0.04f, 1.0f);
        }
    }
}

// FUNCTION: GC471 0x00644f90
void CTuneGameManager::ShowAdlib(const Vec3* place, int side, int time)
{
    int startNo = time;
    int end = (int)(startNo + beat * 2.0f);
    if (end >= this->time) {
        float part = (this->time - startNo) / (end - startNo);
        Sprite* sprite = NextAdlib(side);
        if (sprite != NULL) {
            Sprites()->Add(sprite);
            sprite->frame = (int)(sprite->FrameCount() * part);
            sprite->MoveTo(place->x, place->y, place->z);
            sprite->scale.Place(0.04f, 0.04f, 1.0f);
        }
    }
}

// FUNCTION: GC471 0x00645f60
void CTuneGameManager::ShowPairResult(Judge* judge, Note* note, const Vec3* place, bool done, int grade, int finish, int late, bool showMiss, unsigned lane, unsigned index, unsigned child)
{
    if (judge != NULL) {
        unsigned count = judge->Controllers();
        if (count > 1) {
            for (unsigned booster = 0; booster < count; booster++) {
                bool chained = judge->IsChained(lane, index, child);
                int controllerNo = chained == true ? -1 : booster;
                if (judge->IsDone(lane, index, child, controllerNo) == true) {
                    int result = judge->GradeOf(lane, index, child, controllerNo);
                    if (result != RESULT_MISS) {
                        if (IsAdlib(note) == true)
                            ShowAdlib(place, booster, judge->FinishTime(lane, index, child, false, controllerNo));
                        else if (chained != true && done == true && grade != 0 && judge->IsResolved(lane, index, child) == true)
                            ShowChain(place, booster, judge->FinishTime(lane, index, child, false, controllerNo));
                    } else if (IsAdlib(note) != true) {
                        if (chained != true && done == true && grade != 0)
                            ShowSaved(place, booster, judge->FinishTime(lane, index, child, false, controllerNo));
                        else if (showMiss == true)
                            ShowMiss(place, booster, judge->FinishTime(lane, index, child, false, controllerNo));
                    }
                }
            }
        }
    }
}

// FUNCTION: GC471 0x00646170
void CTuneGameManager::ShowResult(Judge* judge, Note* note, const Vec3* place, bool done, int grade, int finish, int late, bool showMiss, unsigned lane, unsigned index, unsigned child)
{
    if (judge != NULL && judge->Controllers() == 1 && done == true) {
        if (grade != 0) {
            bool saved = false;
            if (IsAdlib(note)) {
                ShowAdlib(place, 0, finish);
            } else if (judge->IsSaved(lane, index, child) == true) {
                ShowSaved(place, 0, finish);
                saved = true;
            }
        } else if (IsAdlib(note) != true && showMiss == true) {
            ShowMiss(place, 0, finish);
        }
    }
}

// FUNCTION: GC471 0x0064a5d0
void CTuneGameManager::DrawNotes(const D3DXMATRIX* turn, float glow)
{
    float flash = beatRest;
    const Vec3* avatarNo = &here;
    int playerNo = Options()->localPlayer;
    unsigned laneCountId = Stages()->Current()->noteCounts.size();
    Judge* judge = ((StageSet*)this)->Find(playerNo);
    for (unsigned laneInfo = 0; laneInfo < laneCountId; laneInfo++) {
        int lastIndexNo;
        int lastChildNo;
        if (judge->LastHit(laneInfo, &lastIndexNo, &lastChildNo) && judge->GradeOf(laneInfo, lastIndexNo, lastChildNo, -1)) {
            hitIndex[laneInfo] = lastIndexNo;
            hitChild[laneInfo] = lastChildNo;
        }
        int count = stage->noteCounts[laneInfo];
        const int* timesData = stage->noteTimes[laneInfo];
        Note* notesId = stage->notes[laneInfo];
        int* myFirstIndex = &firstNote[laneInfo];
        bool drawn = false;
        for (int i = *myFirstIndex; i < count; i++) {
            Note* note = &notesId[i];
            int now = frame;
            float startWork = (float)timesData[i];
            float startFrameData = startWork / step;
            bool headShown = true;
            if (Options()->itemMode == 8 && time + 500.0f < startWork)
                headShown = false;
            if (Options()->itemMode == 7 && time + 200.0f > startWork)
                headShown = false;
            if (Options()->itemMode == 10 || Options()->itemMode == 12 || Options()->itemMode == 13)
                headShown = false;
            bool curTailShown = true;
            if (Options()->itemMode == 8 && time + 500.0f < note->endTime)
                curTailShown = false;
            if (Options()->itemMode == 7 && time + 200.0f > note->endTime)
                curTailShown = false;
            if (Options()->itemMode == 10 || Options()->itemMode == 12 || Options()->itemMode == 13)
                curTailShown = false;
            if (IsNone(note, false) == true) {
                continue;
            } else if (note->kind != MARK_MERRY) {
                int finishFrame = note->finishFrame;
                int appearFrameNo = note->appearFrame;
                bool openingData = false;
                int openLength = 0;
                if (note->animation >= 0 && now < appearFrameNo) {
                    openLength = Sprites()->FrameCount(1, note->animation);
                    if (appearFrameNo - now <= openLength)
                        openingData = true;
                }
                if (frame < max(0, appearFrameNo - 119))
                    break;
                if ((frame >= appearFrameNo && frame <= finishFrame) || openingData) {
                    bool doneInfo = judge->IsDone(laneInfo, i, 0, -1);
                    int gradeId = judge->GradeOf(laneInfo, i, 0, -1);
                    int finishId = judge->FinishTime(laneInfo, i, 0, false, -1);
                    if (judge->Controllers() > 1 && IsDual(note, false) != true && judge->HasHit(laneInfo, i, 0) == true) {
                        doneInfo = true;
                        gradeId = 1;
                        finishId = judge->FirstHit(laneInfo, i, 0);
                    }
                    Vec3 place;
                    judge->EffectPlace(laneInfo, i, 0, place);
                    int myGrowStart = max(0, (int)(appearFrameNo + note->growStart * beat / step));
                    int growEndId = max(0, (int)(startFrameData - note->growEnd * beat / step));
                    int growLengthWork = growEndId - myGrowStart;
                    Color theColor;
                    Color burstNo;
                    theColor.Unpack(note->color);
                    burstNo.Unpack(note->burstColor);
                    float fadeNo = 1.0f;
                    if (beat / 2.0f + note->appearTime > time)
                        fadeNo = (time - note->appearTime) / (beat / 2.0f);
                    else if (note->finishTime - beat / 2.0f < time)
                        fadeNo = (note->finishTime - time) / (beat / 2.0f);
                    float fullFadeNow = fadeNo;
                    if (!headShown)
                        fadeNo = 0.0f;
                    if (doneInfo == true)
                        now = (int)(finishId / step);
                    float myGrown = 0.0f;
                    if (!note->bright || note->kind == MARK_SLIDE_HOLD) {
                        myGrown = 1.0f;
                    } else if (note->kind == MARK_SLIDE && (float)timesData[i] < time) {
                        myGrown = (growLengthWork - (time - timesData[i]) / step) / growLengthWork;
                        if (myGrown <= 0.0f)
                            continue;
                    } else if (now <= myGrowStart) {
                        myGrown = 0.0f;
                    } else if (now >= growEndId) {
                        myGrown = 1.0f;
                    } else {
                        myGrown = (float)(now - myGrowStart) / growLengthWork;
                    }
                    Vec3 offsetNo = note->offset;
                    float sizeId = 1.0f;
                    Vec3 fromNo;
                    Vec3 tipId;
                    Vec3 curTarget;
                    note->Ends(myGrown, fromNo, tipId, curTarget);
                    if (IsLong(note, false)) {
                        if (doneInfo != true && time < note->endTime && note->symbol >= 0) {
                            Sprite* tail = NULL;
                            switch (note->kind) {
                            case MARK_HOLD: {
                                int lineColor;
                                int noteColorNo = note->color;
                                float pulseNo = flash / 2.0f * 0.75f + 0.25f;
                                HsvColor paintNo;
                                paintNo.Unpack(noteColorNo);
                                paintNo.value *= pulseNo;
                                paintNo.ToRgb();
                                lineColor = paintNo.Pack() | 255;
                                float curWidth = 0.1f * flash + kLineWidth;
                                SetStates(6, 4, 1);
                                float from = max(time, startWork);
                                float toId = note->endTime;
                                if (Options()->itemMode == 8) {
                                    toId = min(toId, time + 500.0f);
                                } else if (Options()->itemMode == 7) {
                                    from = max(from, time + 200.0f);
                                } else if (Options()->itemMode == 10 || Options()->itemMode == 12 || Options()->itemMode == 13) {
                                    from = toId = 0.0f;
                                }
                                if (from < toId)
                                    DrawTrack(from, toId, lineColor, lineColor, 0.0f, 0.0f, 0.0f, curWidth);
                                SetStates(6, 4, 5);
                                if (curTailShown)
                                    tail = note->sprites[3];
                                break;
                            }
                            case MARK_SCRATCH:
                                if (time < note->path[note->pathCount - 2].time && Options()->itemMode != 10 && Options()->itemMode != 12 && Options()->itemMode != 13) {
                                    int firstPointNo = 0;
                                    float fromNo = time;
                                    if (Options()->itemMode == 7)
                                        fromNo += 200.0f;
                                    for (firstPointNo = 0; firstPointNo < note->pathCount; firstPointNo++) {
                                        if (note->path[firstPointNo].time > fromNo)
                                            break;
                                    }
                                    int lastPoint = note->pathCount;
                                    if (Options()->itemMode == 8) {
                                        for (lastPoint = 0; lastPoint < note->pathCount; lastPoint++) {
                                            if (note->path[lastPoint].time > time + 500.0f)
                                                break;
                                        }
                                    }
                                    int pointCountInfo = lastPoint - firstPointNo;
                                    if (pointCountInfo < 2)
                                        break;
                                    int ribbonCountNo = 2;
                                    for (int jNo = 0; jNo < ribbonCountNo; jNo++) {
                                        float beatFlashId = jNo % 2 == 0 ? flash : 1.0f - flash;
                                        float thePulse = beatFlashId / 2.0f * 0.75f + 0.25f;
                                        HsvColor paintNo;
                                        paintNo.Unpack(note->color);
                                        paintNo.value *= thePulse;
                                        paintNo.ToRgb();
                                        D3DXVECTOR3* points = new D3DXVECTOR3[pointCountInfo];
                                        D3DXVECTOR3* pointNo = points;
                                        const float* sourceId = &note->ribbon[jNo][firstPointNo * 3];
                                        int lineColor = (paintNo.r & 255) << 24 | (paintNo.g & 255) << 16 | (paintNo.b & 255) << 8 | 255;
                                        for (int k = 0; k < pointCountInfo; k++) {
                                            pointNo->x = *sourceId;
                                            sourceId++;
                                            pointNo->y = *sourceId;
                                            sourceId++;
                                            pointNo->z = *sourceId;
                                            sourceId++;
                                            pointNo++;
                                        }
                                        DrawRibbon(points, pointCountInfo, lineColor);
                                        if (points != NULL) {
                                            delete[] points;
                                            points = NULL;
                                        }
                                    }
                                }
                                if (curTailShown)
                                    tail = note->sprites[3];
                                break;
                            case MARK_BEAT: {
                                int pointCount = note->pathCount;
                                const PathPoint* points = note->path;
                                for (int jData = 0; jData < pointCount; jData++) {
                                    const PathPoint* pointNo = &points[jData];
                                    if (pointNo->time < time)
                                        continue;
                                    if (Options()->itemMode == 8 && time + 500.0f < pointNo->time)
                                        continue;
                                    if (Options()->itemMode == 7 && time + 200.0f > pointNo->time)
                                        continue;
                                    if (Options()->itemMode == 10 || Options()->itemMode == 12 || Options()->itemMode == 13)
                                        continue;
                                    Sprite* dot = note->sprites[jData + 3];
                                    if (dot != NULL) {
                                        Sprites()->Add(dot);
                                        dot->MoveTo(pointNo->position.x, pointNo->position.y, pointNo->position.z);
                                        dot->frame = (int)(dot->FrameCount() * flash) + jData * 2;
                                        dot->color = theColor;
                                    }
                                }
                                break;
                            }
                            case MARK_SLIDE_HOLD: {
                                float theFlyTime = beat / 4.0f;
                                Rotation angleNo(note->angle);
                                Vec3 pFly = {0.0f, 0.0f, 0.0f};
                                float alphaNo = 1.0f;
                                float thisY;
                                float pulseNo = flash / 2.0f * 0.75f + 0.25f;
                                HsvColor paintNo;
                                paintNo.Unpack(note->color);
                                paintNo.value *= pulseNo;
                                paintNo.ToRgb();
                                int tmpLineColor = paintNo.Pack() | 255;
                                float width = 2.75f;
                                Vec3 across;
                                across.Set(view.up);
                                across.Normalize();
                                Matrix matrix;
                                matrix.Identity();
                                matrix.Rotate(ahead, angleNo.yaw);
                                across.Transform(matrix);
                                across.Scale(width);
                                SetStates(6, 4, 1);
                                float oneFrom = max(time, startWork);
                                float myTo = note->endTime;
                                if (Options()->itemMode == 8) {
                                    myTo = min(myTo, time + 500.0f);
                                } else if (Options()->itemMode == 7) {
                                    oneFrom = max(oneFrom, time + 200.0f);
                                } else if (Options()->itemMode == 10 || Options()->itemMode == 12 || Options()->itemMode == 13) {
                                    oneFrom = myTo = 0.0f;
                                }
                                if (oneFrom < myTo)
                                    DrawBand(oneFrom, myTo, tmpLineColor, tmpLineColor, 0.0f, 0.0f, 0.0f, &across);
                                SetStates(6, 4, 5);
                                if (judge->IsStarted(laneInfo, i, 0, false, -1) == true) {
                                    float passed = time - judge->StartTime(laneInfo, i, 0, true, -1);
                                    float partId = min(theFlyTime, passed) / theFlyTime;
                                    Matrix turned = angleNo.ToMatrix();
                                    if (partId == 1.0)
                                        alphaNo = 1.0f - (passed - theFlyTime) * 2.0f / 1000.0f;
                                    pFly.Place(0.0f, 0.0f, 128.0f * partId);
                                    pFly.Transform(turned);
                                    thisY = pFly.y;
                                    pFly.y = -pFly.z;
                                    pFly.z = thisY;
                                }
                                if (alphaNo > 0.0f) {
                                    if (headShown) {
                                        Sprite* arrow = note->sprites[3];
                                        if (arrow != NULL) {
                                            Sprites()->Add(arrow);
                                            arrow->MoveTo(curTarget.x, curTarget.y, curTarget.z);
                                            arrow->frame = (int)(arrow->FrameCount() * beatPart);
                                            arrow->angle = angleNo.yaw;
                                            arrow->color = theColor;
                                            arrow->color.a *= alphaNo;
                                        }
                                    }
                                    if (doneInfo != true && note->symbol >= 0 && !IsAdlib(note) && headShown) {
                                        Sprite* head = note->sprites[0];
                                        if (head != NULL) {
                                            Sprites()->Add(head);
                                            head->offset = pFly;
                                            head->color = theColor;
                                            float part = flash;
                                            if (doneInfo == true)
                                                head->frame = (int)((frame * step - (finishId + beat / 4.0f)) / step);
                                            else
                                                head->frame = (int)(head->FrameCount() * part);
                                            head->MoveTo(curTarget.x, curTarget.y, curTarget.z);
                                            if (gradeId != 0)
                                                head->shift = place;
                                            head->color.a = fadeNo * alphaNo * head->color.a;
                                        }
                                    }
                                }
                                break;
                            }
                            case MARK_DUAL_HOLD: {
                                int lineColor;
                                int noteColorNo = note->color;
                                float pulseNo = flash / 2.0f * 0.75f + 0.25f;
                                HsvColor paintNo;
                                paintNo.Unpack(noteColorNo);
                                paintNo.value *= pulseNo;
                                paintNo.ToRgb();
                                lineColor = paintNo.Pack() | 255;
                                SetStates(6, 4, 1);
                                float from = max(time, startWork);
                                float toId = note->endTime;
                                if (Options()->itemMode == 8) {
                                    toId = min(toId, time + 500.0f);
                                } else if (Options()->itemMode == 7) {
                                    from = max(from, time + 200.0f);
                                } else if (Options()->itemMode == 10 || Options()->itemMode == 12 || Options()->itemMode == 13) {
                                    from = toId = 0.0f;
                                }
                                if (from < toId)
                                    DrawPair(from, toId, lineColor, lineColor);
                                SetStates(6, 4, 5);
                                if (curTailShown)
                                    tail = note->sprites[3];
                                break;
                            }
                            }
                            if (tail != NULL) {
                                Sprites()->Add(tail);
                                tail->frame = (int)(tail->FrameCount() * flash);
                                tail->color = theColor;
                                tail->MoveTo(note->tailPosition.x, note->tailPosition.y, note->tailPosition.z);
                            }
                        }
                        if (doneInfo == true)
                            curTarget = stage->PositionAt(finishId);
                        else if (time > note->tail)
                            curTarget = stage->PositionAt((int)note->tail);
                    }
                    bool visibleValue = fadeNo > 0.0f;
                    bool adlibsShownData = Test()->showAdlibs != 0 || Options()->itemMode == 21;
                    if ((visibleValue || (IsAdlib(note) && adlibsShownData)) && doneInfo != true && time < startWork && (!IsAdlib(note) || adlibsShownData)) {
                        float rest = min(1.0f, (note->late - time) / ((note->late - note->early) * 2.0f));
                        if (rest > 0.0f) {
                            D3DXMATRIX ring;
                            D3DXMatrixIdentity(&ring);
                            D3DXMatrixTranslation(&ring, curTarget.x, curTarget.y, curTarget.z);
                            D3DXMatrixMultiply(&ring, turn, &ring);
                            D3DXMatrixMultiply(&ring, &ring, (D3DXMATRIX*)&camera);
                            D3DXMatrixMultiply(&ring, &ring, (D3DXMATRIX*)&projection);
                            SetStates(6, 4, 1);
                            DrawRing(&ring, rest * 0.5f + 0.11f, 0x80ffffff, 24);
                            SetStates(6, 4, 5);
                        }
                    }
                    if (Options()->itemMode == 18 && IsAdlib(note) && frame == note->frame)
                        GuideVoice()->Play(0);
                    Sprite* pSymbol = NULL;
                    int result2 = -1;
                    int lateId = (int)note->late;
                    float tmpFlyTime = step * 3.0f;
                    if (note->kind != MARK_SLIDE && note->kind != MARK_SLIDE_HOLD) {
                        if (gradeId == 0) {
                            if (doneInfo != true) {
                                if (note->stem && !IsAdlib(note)) {
                                    HsvColor paint;
                                    paint.FromRgb(note->color >> 24 & 255, note->color >> 16 & 255, note->color >> 8 & 255);
                                    paint.value *= glow;
                                    paint.ToRgb();
                                    SetStates(6, 4, 1);
                                    DrawSegment(GetDevice(), D3DXVECTOR3(fromNo.x, fromNo.y, fromNo.z), D3DXVECTOR3(tipId.x, tipId.y, tipId.z), D3DCOLOR_ARGB(176, paint.r, paint.g, paint.b), D3DCOLOR_ARGB(176, paint.r, paint.g, paint.b));
                                    SetStates(6, 4, 5);
                                }
                                if (!IsLong(note, false) || (IsLong(note, false) && time < startWork)) {
                                    if (note->symbol >= 0 && !IsAdlib(note)) {
                                        pSymbol = note->sprites[0];
                                        if (pSymbol != NULL) {
                                            Sprites()->Add(pSymbol);
                                            pSymbol->color = theColor;
                                        }
                                    }
                                }
                            } else if (!IsAdlib(note)) {
                                pSymbol = note->sprites[1];
                                if (pSymbol != NULL)
                                    Sprites()->Add(pSymbol);
                                result2 = 0;
                            }
                        } else {
                            pSymbol = note->sprites[2];
                            if (pSymbol != NULL) {
                                Sprites()->Add(pSymbol);
                                pSymbol->color = burstNo;
                            }
                            result2 = gradeId;
                            lateId = finishId;
                        }
                    } else if (note->kind == MARK_SLIDE || note->kind == MARK_SLIDE_HOLD) {
                        if (note->kind == MARK_SLIDE_HOLD) {
                            fromNo = stage->PositionAt((int)note->endTime);
                            tipId.Set(fromNo);
                            fromNo.Add(note->offset);
                            curTarget.Set(fromNo);
                            curTarget.Subtract(offsetNo);
                        }
                        Rotation angleNo(note->angle);
                        Vec3 arrowPlace = curTarget;
                        Vec3 fly;
                        fly.Place(0.0f, 0.0f, 0.0f);
                        if (gradeId != 0) {
                            float part = min(tmpFlyTime, time - finishId) / tmpFlyTime;
                            Matrix turned = angleNo.ToMatrix();
                            fly.Place(0.0f, 0.0f, 128.0f * part);
                            fly.Transform(turned);
                            float y = fly.y;
                            fly.y = -fly.z;
                            fly.z = y;
                        }
                        if (gradeId == 0 || (gradeId != 0 && finishId + tmpFlyTime > time)) {
                            bool missed = gradeId == 0 && doneInfo == true ? true : false;
                            if (!missed) {
                                Sprite* arrow = NULL;
                                if (headShown && !doneInfo) {
                                    if (note->kind == MARK_SLIDE)
                                        arrow = note->sprites[3];
                                    else
                                        arrow = note->sprites[5];
                                    if (arrow != NULL) {
                                        Sprites()->Add(arrow);
                                        arrow->MoveTo(arrowPlace.x, arrowPlace.y, arrowPlace.z);
                                        arrow->frame = (int)(arrow->FrameCount() * beatPart);
                                        arrow->angle = angleNo.yaw;
                                        arrow->color = theColor;
                                    }
                                }
                                if (note->kind == MARK_SLIDE && note->stem && !IsAdlib(note)) {
                                    HsvColor paint;
                                    paint.FromRgb(note->color >> 24 & 255, note->color >> 16 & 255, note->color >> 8 & 255);
                                    paint.value *= glow;
                                    paint.ToRgb();
                                    DrawSegment(GetDevice(), D3DXVECTOR3(fromNo.x, fromNo.y, fromNo.z), D3DXVECTOR3(tipId.x, tipId.y, tipId.z), D3DCOLOR_ARGB(176, paint.r, paint.g, paint.b), D3DCOLOR_ARGB(176, paint.r, paint.g, paint.b));
                                }
                                if (note->symbol >= 0 && !IsAdlib(note) && headShown) {
                                    if (note->kind == MARK_SLIDE)
                                        pSymbol = note->sprites[0];
                                    else
                                        pSymbol = note->sprites[4];
                                    if (pSymbol != NULL) {
                                        Sprites()->Add(pSymbol);
                                        pSymbol->offset = fly;
                                        pSymbol->color = theColor;
                                    }
                                }
                            } else if (!IsAdlib(note)) {
                                pSymbol = note->sprites[1];
                                if (pSymbol != NULL)
                                    Sprites()->Add(pSymbol);
                                result2 = 0;
                            }
                        } else {
                            pSymbol = note->sprites[2];
                            if (pSymbol != NULL) {
                                Sprites()->Add(pSymbol);
                                pSymbol->color = burstNo;
                                pSymbol->offset = fly;
                            }
                            result2 = gradeId;
                            lateId = finishId;
                        }
                    }
                    if (pSymbol != NULL) {
                        float part = flash;
                        if (doneInfo == true) {
                            if (note->kind != MARK_SLIDE) {
                                pSymbol->frame = (int)((frame * step - finishId) / step);
                            } else {
                                pSymbol->frame = (int)((frame * step - finishId - tmpFlyTime) / step);
                                if (pSymbol->frame < 0)
                                    pSymbol->frame = 0;
                            }
                        } else {
                            pSymbol->frame = (int)(pSymbol->FrameCount() * part);
                        }
                        pSymbol->MoveTo(curTarget.x, curTarget.y, curTarget.z);
                        pSymbol->scale.Place(0.025f * sizeId, 0.025f * sizeId, 1.0f);
                        if (gradeId != 0)
                            pSymbol->shift = place;
                        if (doneInfo)
                            pSymbol->color.a *= fullFadeNow;
                        else
                            pSymbol->color.a *= fadeNo;
                        ShowResult(judge, note, avatarNo, doneInfo, gradeId, finishId, lateId, Config()->hideSettled == 0 || hitIndex[laneInfo] < i, laneInfo, i, 0);
                    }
                    ShowPairResult(judge, note, avatarNo, doneInfo, gradeId, finishId, lateId, true, laneInfo, i, 0);
                    drawn = true;
                }
                if (drawn != true && frame > finishFrame)
                    *myFirstIndex = i;
            } else if (note->kind == MARK_MERRY) {
                int theChildCount = note->children;
                float spacingId = note->spacing;
                float pulseNo = flash / 2.0f * 0.75f + 0.25f;
                HsvColor onePaint;
                onePaint.Unpack(note->color);
                onePaint.value *= pulseNo;
                onePaint.ToRgb();
                float fade = 1.0f;
                if (beat / 2.0f + note->appearTime > time)
                    fade = (time - note->appearTime) / (beat / 2.0f);
                else if (note->finishTime - beat / 2.0f < time)
                    fade = (note->finishTime - time) / (beat / 2.0f);
                float myFullFade = fade;
                if (!headShown)
                    fade = 0.0f;
                Color theColor;
                Color burstNo;
                theColor.Unpack(note->color);
                burstNo.Unpack(note->burstColor);
                int finishFrame = note->finishFrame;
                int appearFrame = note->appearFrame;
                if (frame < max(0, appearFrame - 119))
                    break;
                if (frame >= appearFrame && frame <= finishFrame) {
                    Vec3 offset = note->offset;
                    Vec3 centerNo = note->position;
                    centerNo.Add(offset);
                    ViewPoint eye = stage->ViewAt((int)startWork, true);
                    Vec3 axis = note->orbitAxis;
                    for (int theChild = 0; theChild < theChildCount; theChild++) {
                        bool curDone = judge->IsDone(laneInfo, i, theChild, -1);
                        int curGrade = judge->GradeOf(laneInfo, i, theChild, -1);
                        int finishNo = judge->FinishTime(laneInfo, i, theChild, false, -1);
                        Vec3 placeValue;
                        judge->EffectPlace(laneInfo, i, theChild, placeValue);
                        float childOffset = MerryOffset(note, theChild);
                        float earlyData = note->early + childOffset;
                        float childTimeNo = startWork + childOffset;
                        Vec3 onPathPtr = stage->PositionAt((int)childTimeNo);
                        Vec3 arm = onPathPtr;
                        arm.Subtract(centerNo);
                        float beats = (time - childTimeNo) / beat;
                        Vec3 turned = arm;
                        Matrix newMatrix;
                        newMatrix.Rotate(axis, beats * note->orbitSpeed);
                        turned.Transform(newMatrix);
                        Vec3 curTarget;
                        curTarget.Set(centerNo);
                        curTarget.Add(turned);
                        if (note->stem && !IsAdlib(note))
                            DrawSegment(GetDevice(), D3DXVECTOR3(centerNo.x, centerNo.y, centerNo.z), D3DXVECTOR3(curTarget.x, curTarget.y, curTarget.z), D3DCOLOR_ARGB(255, onePaint.r, onePaint.g, onePaint.b), D3DCOLOR_ARGB(255, onePaint.r, onePaint.g, onePaint.b));
                        bool oneVisible = fade > 0.0f;
                        bool oneAdlibsShown = Test()->showAdlibs != 0 || Options()->itemMode == 21;
                        if ((oneVisible || (IsAdlib(note) && oneAdlibsShown)) && curDone != true && time < childTimeNo) {
                            float rest = min(1.0f, (childTimeNo - time) / ((childTimeNo - earlyData) * 2.0f));
                            if (rest > 0.0f) {
                                D3DXMATRIX ring;
                                D3DXMatrixIdentity(&ring);
                                D3DXMatrixTranslation(&ring, curTarget.x, curTarget.y, curTarget.z);
                                D3DXMatrixMultiply(&ring, turn, &ring);
                                D3DXMatrixMultiply(&ring, &ring, (D3DXMATRIX*)&camera);
                                D3DXMatrixMultiply(&ring, &ring, (D3DXMATRIX*)&projection);
                                SetStates(6, 4, 1);
                                DrawRing(&ring, rest * 0.5f + 0.11f, 0x80ffffff, 24);
                                SetStates(6, 4, 5);
                            }
                        }
                        if (Options()->itemMode == 18 && IsAdlib(note) && frame == note->frame)
                            GuideVoice()->Play(0);
                        Sprite* oneSymbol = NULL;
                        int output = -1;
                        int late = (int)(note->late + childOffset);
                        if (curGrade == 0) {
                            if (curDone != true) {
                                oneSymbol = note->sprites[theChild * 3];
                                if (oneSymbol != NULL) {
                                    Sprites()->Add(oneSymbol);
                                    oneSymbol->color = theColor;
                                }
                            } else if (!IsAdlib(note)) {
                                oneSymbol = note->sprites[theChild * 3 + 1];
                                if (oneSymbol != NULL)
                                    Sprites()->Add(oneSymbol);
                                output = 0;
                            }
                        } else {
                            oneSymbol = note->sprites[theChild * 3 + 2];
                            if (oneSymbol != NULL) {
                                Sprites()->Add(oneSymbol);
                                oneSymbol->color = burstNo;
                            }
                            output = curGrade;
                            late = finishNo;
                        }
                        if (oneSymbol != NULL) {
                            float part = flash;
                            if (curDone == true)
                                oneSymbol->frame = (int)((frame * step - finishNo) / step);
                            else
                                oneSymbol->frame = (int)(oneSymbol->FrameCount() * part);
                            oneSymbol->MoveTo(curTarget.x, curTarget.y, curTarget.z);
                            oneSymbol->scale.Place(0.025f, 0.025f, 1.0f);
                            if (curGrade != 0)
                                oneSymbol->shift = placeValue;
                            if (curDone)
                                oneSymbol->color.a *= myFullFade;
                            else
                                oneSymbol->color.a *= fade;
                            ShowResult(judge, note, avatarNo, curDone, curGrade, finishNo, late, Config()->hideSettled == 0 || hitIndex[laneInfo] < i || (hitIndex[laneInfo] == i && hitChild[laneInfo] < theChild), laneInfo, i, theChild);
                        }
                        ShowPairResult(judge, note, avatarNo, curDone, curGrade, finishNo, late, true, laneInfo, i, theChild);
                    }
                    drawn = true;
                }
                if (drawn != true && frame > finishFrame)
                    *myFirstIndex = i;
            }
        }
    }
}

// FUNCTION: GC471 0x0065fb30
Sprite* CTuneGameManager::NextChain(unsigned side)
{
    Sprite* sprite = NULL;
    if (side < nextChain.size()) {
        nextChain[side] = (nextChain[side] + 1) % 4u;
        sprite = effects[(side != 0 ? 85 : 81) + nextChain[side]];
    }
    return sprite;
}

// FUNCTION: GC471 0x0065fbd0
Sprite* CTuneGameManager::NextSaved(unsigned side)
{
    Sprite* sprite = NULL;
    if (side < nextSaved.size()) {
        nextSaved[side] = (nextSaved[side] + 1) % 4u;
        sprite = effects[(side != 0 ? 77 : 73) + nextSaved[side]];
    }
    return sprite;
}

// FUNCTION: GC471 0x0065fc70
Sprite* CTuneGameManager::NextMiss(unsigned side)
{
    Sprite* sprite = NULL;
    if (side < nextMiss.size()) {
        nextMiss[side] = (nextMiss[side] + 1) % 4u;
        sprite = effects[(side != 0 ? 69 : 65) + nextMiss[side]];
    }
    return sprite;
}

// FUNCTION: GC471 0x0065fd10
Sprite* CTuneGameManager::NextAdlib(unsigned side)
{
    Sprite* sprite = NULL;
    if (side < nextAdlib.size()) {
        nextAdlib[side] = (nextAdlib[side] + 1) % 4u;
        sprite = effects[(side != 0 ? 61 : 57) + nextAdlib[side]];
    }
    return sprite;
}
