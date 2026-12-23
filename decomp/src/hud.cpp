/**
 * @file
 * Draws everything over the course: results, control hints, the timing guide and the end of the song. See `view.h`.
 */
#include <windows.h>
#include "track.h"
#include "judge.h"
#include "score.h"
#include "signs.h"
#include "voice.h"

/** A place on the screen, in pixels. */
struct ScreenPlace {
    float x,                       ///< From the left.
          y;                       ///< From the top.
};
/** Where the last result is shown, per controller: 0 is the right one, and the only one in the real game. */
// GLOBAL: GC471 0x006e8ee4
static const ScreenPlace kResultPlaces[2] = {{720.0f, 380.0f}, {324.0f, 380.0f}};
/** How long before Note::earlyFrame a control hint appears, in ms. */
// GLOBAL: GC471 0x006e8ef4
static const float kHintLead = 1000.0f;

#ifndef PORT_FILES
/**
 * A power of a number, as the compiler's own header has it.
 * @param base   The number.
 * @param power  The power.
 * @return The result.
 */
// EXTERN: GC471 0x004141f0
float pow(float base, float power);
#endif

// FUNCTION: GC471 0x00437ec0
bool ScoreState::IsFullChain()
{
    return HasNoMiss() && (HasAllAdlib() || !SeenAdlibs());
}

// FUNCTION: GC471 0x00644aa0
void CTuneGameManager::DrawGuide(const Vec3& place, unsigned side, int kind)
{
    int tmpPlayer = Options()->localPlayer;
    ScoreState* scoreId = Score(tmpPlayer);
    int startNo = 0;
    int diff = 0;
    if (scoreId->TimeAt(0) == 0 || scoreId->ResultAt(0) == 3 || scoreId->SavedAt(0)) {
        if (guideTime == 0) {
            return;
        }
    } else {
        guideTime = scoreId->TimeAt(0);
        guideDiff = scoreId->DiffAt(0);
    }
    startNo = guideTime;
    diff = guideDiff;
    int end = (int)(startNo + beat * 2.0f);
    if (end >= time) {
        float part = (time - startNo) / (end - startNo);
        Sprite* sprite = SlideSprite(side, diff, kind);
        if (sprite != NULL) {
            Sprites()->Add(sprite);
            sprite->frame = (int)(sprite->FrameCount() * part);
            if (kind == 1) {
                sprite->MoveTo(place.x, place.y, place.z);
                sprite->scale.Place(0.04f, 0.04f, 1.0f);
            } else if (kind == 2) {
                sprite->MoveTo(kResultPlaces[side].x - 15.0f, kResultPlaces[side].y - 15.0f, 0.0f);
                sprite->scale.Place(2.0f, 2.0f, 1.0f);
            }
        }
    } else {
        guideTime = 0;
        guideDiff = 0;
    }
}

// FUNCTION: GC471 0x00648d40
void CTuneGameManager::DrawHud(bool show)
{
    float widthNo = (float)ScreenWidth();
    int player = Options()->localPlayer;
    ScoreState* score = Score(player);
    GetDevice()->SetTransform(D3DTS_VIEW, (const D3DXMATRIX*)&world);
    GetDevice()->SetTransform(D3DTS_PROJECTION, (const D3DXMATRIX*)&screen);
    SetWorld(GetDevice(), NULL, 0);
    bool showBonusValue;
    switch (CurrentSession()->Kind()) {
    case 1:
        showBonusValue = true;
        break;
    case 2:
        showBonusValue = false;
        break;
    case 0:
        showBonusValue = true;
        break;
    }
    if (show && showBonusValue && score->FinishedAt() == -1) {
        int bonusTime = score->BonusTime();
        int oneBonusLevel = score->ChainLevel();
        int bonusFramesNo = (oneBonusLevel == 1) ? Sprites()->FrameCount(0, 6) : Sprites()->FrameCount(0, 7);
        if (bonusTime != -1 && bonusTime <= time && bonusTime + bonusFramesNo * step >= time) {
            Sprite* bonusSprite = (oneBonusLevel == 1) ? effects[0] : effects[1];
            if (bonusSprite != NULL) {
                Sprites()->Add(bonusSprite);
                bonusSprite->frame = (int)((time - bonusTime) / step);
                bonusSprite->MoveTo(ScreenWidth() / 2.0f, ScreenHeight() / 2.0f, 0.0f);
                bonusSprite->scale.Place(1.35f, 1.35f, 1.0f);
            }
        }
    }
    if (show) {
        Sprites()->DrawList(5, NULL);
    }
    if (show && Options()->controllers != 6) {
        unsigned partCountNo = score->PartCount();
        unsigned shownParts = min(partCountNo, 2u);
        for (unsigned partNo = 0; partNo < shownParts; partNo++) {
            ScoreState* partScore = (partCountNo == 1) ? score : score->Part(partNo);
            for (int slotId = 1; slotId >= 0; slotId--) {
                int value = partScore->ResultAt(slotId);
                if (value == 0) {
                    continue;
                }
                int resultTime = partScore->TimeAt(slotId);
                int resultFramesId = Sprites()->FrameCount(0, value + 8);
                if (resultTime > time && resultTime + resultFramesId * step < time) {
                    continue;
                }
                int myLevel = partScore->LevelAt(slotId);
                int chainData = partScore->Chain();
                if (chainData == 10) {
                    myLevel = 0;
                } else if (chainData == 100) {
                    myLevel = 1;
                }
                myLevel = 0;
                Sprite* resultSprite = effects[9 + partNo * 24 + slotId * 12 + value * 3 + myLevel];
                if (resultSprite != NULL) {
                    Sprites()->Add(resultSprite);
                    float resultFrame = (time - resultTime) / step;
                    resultSprite->frame = (int)resultFrame;
                    resultSprite->MoveTo(kResultPlaces[partNo].x, kResultPlaces[partNo].y, 0.0f);
                    resultSprite->scale.Place(2.25f, 2.25f, 1.0f);
                    resultSprite->shift.Place(0.0f, slotId * 12.0f + 32.0f, 0.0f);
                    if (slotId > 0) {
                        resultSprite->color.a = 0.5f / slotId;
                    }
                }
            }
        }
        int guide = CurrentSession()->GuideKind();
        if (guide == 0) {
            guide = 3;
        }
        DrawGuide(here, 0, guide);
    }
    if (show) {
        // How to play the next note, until the player has done it ten times.
        Session* theSession = CurrentSession();
        Judge* judge = Find(player);
        int lanesNo = Stages()->Current()->noteCounts.size();
        for (int lane = 0; lane < lanesNo; lane++) {
            int indexValue = judge->CurrentIndex(lane);
            if (indexValue >= 0) {
                if (judge->IsDone(lane, indexValue, 0, -1) != true) {
                    Vec3 hintPlace;
                    int hintNo = -1;
                    float turn;
                    int ageValue = -1;
                    Vec3 shiftNo;
                    int lead = (int)(kHintLead / step);
                    if (Options()->controllers == 6) {
                        hintPlace.Place(580.0f, 700.0f, 0.0f);
                    } else {
                        hintPlace.Place(580.0f, 788.0f, 0.0f);
                    }
                    shiftNo.Place(0.0f, 0.0f, 0.0f);
                    turn = 0.0f;
                    for (int i = indexValue; i < stage->noteCounts[lane]; i++) {
                        if (i != indexValue) {
                            break;
                        }
                        Note* note = &stage->notes[lane][i];
                        Judge* unusedJudgeId = Find(player);
                        int kindId = 0;
                        if (frame < note->earlyFrame - 1 - lead) {
                            break;
                        }
                        if (note->adlib != 0) {
                            continue;
                        }
                        if (Options()->controllers != 5 && Options()->controllers != 6 && theSession != NULL) {
                            if (IsBrightTap(note) == true) {
                                kindId = MARK_ADLIB;
                            } else {
                                kindId = note->kind;
                            }
                            if (theSession->HitCount(kindId) >= 10) {
                                continue;
                            }
                        }
                        ageValue = max(0, frame - (note->earlyFrame - 1));
                        if (hintLane != lane || hintNote != indexValue) {
                            ageValue = 0;
                            hintLane = lane;
                            hintNote = indexValue;
                        }
                        switch (note->kind) {
                        case MARK_TAP:
                            if (ageValue < Sprites()->FrameCount(0, 61)) {
                                hintNo = 61;
                            }
                            break;
                        case MARK_SLIDE:
                            if (ageValue < Sprites()->FrameCount(0, 66)) {
                                turn = note->angle.yaw - 90.0f;
                                float radians = turn * 0.01745329238474369f;
                                shiftNo.x = CosineRadians(radians);
                                shiftNo.y = SineRadians(radians);
                                shiftNo *= 100.0f;
                                hintNo = 66;
                            }
                            break;
                        case MARK_HOLD:
                            if (time < note->tail) {
                                hintNo = 62;
                            }
                            break;
                        case MARK_SCRATCH:
                            if (time < note->tail) {
                                hintNo = 63;
                                shiftNo.Place(100.0f, 0.0f, 0.0f);
                            }
                            break;
                        case MARK_BEAT:
                            if (time < note->tail) {
                                hintNo = 64;
                            }
                            break;
                        case MARK_MERRY:
                            break;
                        case MARK_CRITICAL:
                            if (ageValue < Sprites()->FrameCount(0, 65)) {
                                hintNo = 65;
                            }
                            break;
                        case MARK_SLIDE_HOLD:
                            if (time < note->tail) {
                                turn = note->angle.yaw - 90.0f;
                                float holdRadians = turn * 0.01745329238474369f;
                                shiftNo.x = CosineRadians(holdRadians);
                                shiftNo.y = SineRadians(holdRadians);
                                shiftNo *= 100.0f;
                                hintNo = 69;
                            }
                            break;
                        case MARK_DUAL_HOLD:
                            if (time < note->tail) {
                                hintNo = 68;
                            }
                            break;
                        }
                        if (hintNo >= 0) {
                            hintNo = note->kind + 177;
                        }
                        if (frame <= note->frame) {
                            break;
                        }
                    }
                    if (hintNo >= 0) {
                        Sprite* hintSprite = effects[hintNo];
                        if (hintSprite != NULL) {
                            Sprites()->Add(hintSprite);
                            hintSprite->frame = ageValue;
                            hintSprite->position = hintPlace;
                            hintSprite->shift = shiftNo;
                            hintSprite->scale.Place(1.3f, 1.3f, 1.0f);
                        }
                        if (hintNo == 179 || hintNo == 187) {
                            hintSprite = effects[185];
                            if (hintSprite != NULL) {
                                Sprites()->Add(hintSprite);
                                hintSprite->frame = ageValue;
                                hintSprite->position = hintPlace;
                                hintSprite->angle = turn;
                                hintSprite->scale.Place(1.3f, 1.3f, 1.0f);
                            }
                        }
                    }
                }
            }
        }
    }
    if (endFrame >= 0 && show) {
        Sprite* endSprite = effects[6];
        if (endSprite != NULL) {
            Sprites()->Add(endSprite);
            endSprite->frame = max(120 - endFrame, 0);
            endSprite->MoveTo(ScreenWidth() / 2.0f, ScreenHeight() / 2.0f, 0.0f);
        }
    }
    if (endFrame < 0 && score->FinishedAt() != -1) {
        if (show) {
            Sprite* clearSprite = NULL;
            if (score->IsPerfect()) {
                clearSprite = effects[5];
            } else if (score->IsFullChain()) {
                clearSprite = effects[4];
            } else if (score->HasNoMiss()) {
                clearSprite = effects[3];
            } else if (score->IsClear()) {
                clearSprite = effects[2];
            }
            if (clearSprite != NULL) {
                Sprites()->Add(clearSprite);
                clearSprite->frame = (int)((time - score->FinishedAt()) / step);
                clearSprite->MoveTo(ScreenWidth() / 2.0f, ScreenHeight() / 2.0f, 0.0f);
            }
        }
        if (endVoicePlayed != true) {
            bool lastHit = true;
            Judge* endJudgeNo = Find(player);
            if (endJudgeNo != NULL) {
                unsigned laneCountId = Stages()->Current()->noteCounts.size();
                std::deque<bool> hitsId;
                std::vector<int> times;
                hitsId.resize(laneCountId, true);
                times.resize(laneCountId, -1);
                for (unsigned jNo = 0; jNo < laneCountId; jNo++) {
                    int lastIndexId;
                    int lastChild;
                    if (endJudgeNo->LastHit(jNo, &lastIndexId, &lastChild) == true) {
                        hitsId[jNo] = endJudgeNo->GradeOf(jNo, lastIndexId, lastChild, -1) == 0 ? true : false;
                        times[jNo] = endJudgeNo->FinishTime(jNo, lastIndexId, lastChild, false, -1);
                    }
                }
                bool anyHit = false;
                for (unsigned k = 0; k < laneCountId; k++) {
                    if (hitsId[k] == true) {
                        anyHit = true;
                        break;
                    }
                }
                if (anyHit != true) {
                    lastHit = false;
                } else {
                    int latest = -1;
                    for (unsigned m = 0; m < laneCountId; m++) {
                        if (latest == -1 || latest != -1 && times[m] > latest) {
                            latest = times[m];
                            lastHit = hitsId[m];
                        }
                    }
                }
            }
            if (lastHit == true) {
                Voice()->PlayClear();
            } else {
                Voice()->PlayFail();
            }
            endVoicePlayed = true;
        }
    }
    if (show) {
        float gauges[4];
        int scoresNo[4];
        for (int n = 0; n < Options()->players; n++) {
            gauges[n] = Score(n)->ShownGauge();
        }
        for (int q = 0; q < Options()->players; q++) {
            scoresNo[q] = (int)Score(q)->Base();
        }
        std::vector<ChainSign> chains;
        {
            unsigned chainParts = score->PartCount();
            unsigned chainCount = chainParts;
            if (chainParts > 1) {
                chainCount++;
            }
            for (unsigned oneC = 0; oneC < chainCount; oneC++) {
                ScoreState* theChainScore = (chainParts != 1 && oneC != chainParts) ? score->Part(oneC) : score;
                int countNo = theChainScore->Chain();
                int brokenId = theChainScore->BrokenChain();
                int theBrokenTime = theChainScore->BreakTime();
                int shown = 0;
                float size = 1.0f;
                if (countNo >= 2 || countNo == 0 && brokenId >= 2 && time - theBrokenTime <= 500.0f) {
                    if (countNo >= 2) {
                        shown = countNo;
                        if (time - theBrokenTime <= 150.0f) {
                            size = pow((time - theBrokenTime) / 150.0f, 3.0f);
                        }
                    } else if ((int)((time - theBrokenTime) / step) / 2 % 2 == 0) {
                        shown = brokenId;
                    } else {
                        shown = 0;
                    }
                }
                ChainSign sign = {shown, size};
                chains.push_back(sign);
            }
        }
        Signs()->DrawPanel(beatRest, gauges, scoresNo, chains, Find(player)->Shields(), Find(player)->Breaks());
        Signs()->DrawPlayer(frame);
        Signs()->DrawTitle(frame);
        Signs()->DrawNames(frame);
    }
    if (show) {
        Sprites()->DrawList(6, NULL);
    }
    if (show) {
        Subtitles()->Draw((int)time);
    }
    {
        float frameLength = 0.016666668f;
        float seconds = frame * frameLength;
        float dark = 0.0f;
        if (seconds < 0.25f) {
            dark = 1.0f - seconds / 0.25f;
        } else if (endFrame >= 0) {
            if (endFrame * frameLength < 0.25f) {
                dark = 1.0f - max(endFrame * frameLength, 0.0f) / 0.25f;
            }
        } else if (stage->duration - seconds < 0.25f) {
            dark = 1.0f - max(stage->duration - seconds, 0.0f) / 0.25f;
        }
        if (dark > 0.0f) {
            D3DCOLOR color = D3DCOLOR_ARGB((unsigned char)(dark * 255.0f), Config()->fadeColor[0], Config()->fadeColor[1], Config()->fadeColor[2]);
            DrawRect(GetDevice(), D3DXVECTOR3(-0.1f, -0.1f, 0.0f), (float)ScreenWidth(), (float)ScreenHeight(), color, color, color, color);
        }
    }
}
