#include "score.h"
#include <cmath>
#include <math.h>
#include <stdlib.h>

// The compiled comparisons show that the original used these.
#undef max
#undef min
/** The larger value, as in windows.h. Works out its arguments twice. */
#define max(a, b) (((a) > (b)) ? (a) : (b))
/** The smaller value, as in windows.h. Works out its arguments twice. */
#define min(a, b) (((a) < (b)) ? (a) : (b))

// Most tables have a second one for the operator's alternate rules (ScoreRule::alternate), which are off.

/** Gauge in percent from which a song counts as cleared. */
// GLOBAL: GC471 0x006e7760
static const float kClearLine = 70.0f;
/** Points of a note by #MarkKind, in units that ScoreState::PointValue() turns into points. The last one is the AD-LIB. */
// GLOBAL: GC471 0x006e7780
static const float kWeight[17] = {0, 1, 2, 0.5f, 1, 1, 1, 0, 0, 2, 1, 1, 2, 2, 2, 1, 0.5f};
/** The same for the alternate rules. */
// GLOBAL: GC471 0x006e77d0
static const float kWeightAlternate[17] = {0, 1, 1.5f, 0.5f, 0.5f, 0.5f, 1, 0, 0, 2, 0.5f, 1, 2, 2, 2, 0.5f, 0.25f};
/** Lowest gauge in percent. */
// GLOBAL: GC471 0x006e7814
static const float kGaugeMin = 0.0f;
/** Points of one tick by #MarkKind, in the units of #kWeight. */
// GLOBAL: GC471 0x006e7818
static const float kTickWeight[17] = {0, 0, 0, 0.1f, 0.2f, 0.2f, 0, 0, 0, 0, 0.2f, 0.2f, 0, 0.2f, 0, 0.2f, 0};
/** The same for the alternate rules. */
// GLOBAL: GC471 0x006e7868
static const float kTickWeightAlternate[17] = {0, 0, 0, 0.1f, 0.1f, 0.1f, 0, 0, 0, 0, 0.1f, 0.2f, 0, 0.2f, 0, 0.1f, 0};
/** What a hit adds to the chain by #MarkKind, before it is multiplied. The last one is the AD-LIB. */
// GLOBAL: GC471 0x006e78b8
static const int kChain[17] = {0, 1, 1, 1, 1, 1, 1, 0, 0, 2, 1, 1, 1, 1, 1, 2, 1};
/** What a tick adds to the chain by #MarkKind. Never multiplied. */
// GLOBAL: GC471 0x006e7908
static const int kTickChain[16] = {0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 1, 1, 0, 1, 0, 2};
/** Part of a note's points for each grade, from MISS to GREAT. */
// GLOBAL: GC471 0x006e7948
static const float kResultRate[4] = {0, 0.5f, 0.75f, 1};
/** The same for the alternate rules. */
// GLOBAL: GC471 0x006e7958
static const float kResultRateAlternate[4] = {0, 0.25f, 0.5f, 1};
/** Points for all notes together, by difficulty. */
// GLOBAL: GC471 0x006e7968
static const float kBaseLimit[4] = {850000, 850000, 850000, 850000};
/** The same for the alternate rules. */
// GLOBAL: GC471 0x006e7978
static const float kBaseLimitAlternate[4] = {1000000, 1000000, 1000000, 1000000};
/** Points for the longest possible chain, by difficulty. */
// GLOBAL: GC471 0x006e7988
static const float kChainLimit[4] = {100000, 100000, 100000, 100000};
/** The same for the alternate rules, which give none. */
// GLOBAL: GC471 0x006e7998
static const float kChainLimitAlternate[4] = {0, 0, 0, 0};
/** Points for clearing a song, by difficulty. */
// GLOBAL: GC471 0x006e79a8
static const float kClearBonus[4] = {50000, 50000, 50000, 50000};
/** The same for the alternate rules, which give none. */
// GLOBAL: GC471 0x006e79b8
static const float kClearBonusAlternate[4] = {0, 0, 0, 0};
/** Gauge at the start in percent, by difficulty. */
// GLOBAL: GC471 0x006e79c8
static const float kStartGauge[4] = {30, 20, 10, 10};
/**
 * What a result adds to the gauge, before it is scaled to the length of the song.
 *
 * By difficulty, then by the gauge so far (70 percent and more, 50 and more, less), then by result from MISS to tick.
 */
// GLOBAL: GC471 0x006e79d8
static const float kGaugeStep[4][3][5] = {
    {{-2.0f, 0.5f, 1.0f, 2.0f, 0.1f}, {-1.0f, 0.5f, 2.0f, 3.0f, 0.1f}, {-0.5f, 1.0f, 3.0f, 4.0f, 0.1f}},
    {{-6.0f, 0.2f, 0.7f, 1.0f, 0.1f}, {-3.0f, 0.2f, 1.0f, 1.5f, 0.1f}, {-1.0f, 0.5f, 2.0f, 3.0f, 0.1f}},
    {{-15.0f, 0.1f, 0.5f, 1.0f, 0.1f}, {-10.0f, 0.1f, 1.0f, 1.5f, 0.1f}, {-5.0f, 0.3f, 2.0f, 3.0f, 0.1f}},
    {{-15.0f, 0.1f, 0.5f, 1.0f, 0.1f}, {-10.0f, 0.1f, 1.0f, 1.5f, 0.1f}, {-5.0f, 0.3f, 2.0f, 3.0f, 0.1f}},
};

// FUNCTION: GC471 0x005cd670
int ScoreState::LevelOf(int chain)
{
    int level = 0;
    if (chain >= 100)
        level = 2;
    else if (chain >= 10)
        level = 1;
    return level;
}

// FUNCTION: GC471 0x005cd6b0
float ScoreState::ClearLine()
{
    return kClearLine;
}

// FUNCTION: GC471 0x005cd6d0
int ScoreState::ChainLevel()
{
    return LevelOf(chain);
}

// FUNCTION: GC471 0x005cd790
int ScoreState::WeightKind(const Note* note, bool original)
{
    int kind = IsAdlib(note) == true ? MARK_ADLIB : original == true ? note->originalKind : note->kind;
    return kind;
}

// FUNCTION: GC471 0x005cd7f0
unsigned ScoreState::PartCount()
{
    unsigned count = 0;
    if (IsReady() == true) {
        count = parts.size();
        if (count == 0)
            count = 1;
    }
    return count;
}

// FUNCTION: GC471 0x005cd840
bool ScoreState::IsClear()
{
    bool result = false;
    if (IsReady() == true && Gauge() >= ClearLine())
        result = true;
    return result;
}

// FUNCTION: GC471 0x005cd890
int ScoreState::DiffAt(int slot)
{
    int result = 0;
    if (IsReady() == true && slot >= 0 && slot < 2)
        result = lastDiff[slot];
    return result;
}

// FUNCTION: GC471 0x005cd8e0
bool ScoreState::SavedAt(int slot)
{
    bool result = false;
    if (IsReady() == true && slot >= 0 && slot < 2)
        result = lastSaved[slot];
    return result;
}

// FUNCTION: GC471 0x005cd930
int ScoreState::LevelAt(int slot)
{
    int result = 0;
    if (IsReady() == true && slot >= 0 && slot < 2)
        result = lastLevel[slot];
    return result;
}

// FUNCTION: GC471 0x005cd980
int ScoreState::TimeAt(int slot)
{
    int result = 0;
    if (IsReady() == true && slot >= 0 && slot < 2 && lastTime[slot] > 0)
        result = lastTime[slot] + offset;
    return result;
}

// FUNCTION: GC471 0x005cd9e0
int ScoreState::ResultAt(int slot)
{
    int result = 0;
    if (IsReady() == true && slot >= 0 && slot < 2)
        result = lastResult[slot];
    return result;
}

// FUNCTION: GC471 0x005cda30
int ScoreState::CountOf(int index)
{
    int result = 0;
    if (IsReady() == true && index < 4)
        result = counts[index];
    return result;
}

// FUNCTION: GC471 0x005cda70
int ScoreState::BonusTime()
{
    int result = -1;
    if (IsReady() == true && bonusAt != -1)
        result = bonusAt + offset;
    return result;
}

// FUNCTION: GC471 0x005cdac0
int ScoreState::BreakTime()
{
    int result = -1;
    if (IsReady() == true && brokenAt != -1)
        result = brokenAt + offset;
    return result;
}

// FUNCTION: GC471 0x005cdb10
void ScoreState::SmoothGauge()
{
    if (shownGauge != gauge) {
        float step = (gauge - shownGauge) / 15.0f;
        if (abs(step) <= 0.01f)
            shownGauge = gauge;
        else
            shownGauge += step;
    }
}

// FUNCTION: GC471 0x005cdb80
ScoreState* ScoreState::Part(unsigned index)
{
    ScoreState* result = 0;
    if (IsReady() == true) {
        if (parts.size() == 0)
            result = this;
        else if (index < parts.size())
            result = parts[index];
    }
    return result;
}

/**
 * Deletes an object and clears the pointer to it.
 * @param[in,out] pointer  The object, may be NULL. NULL afterwards.
 */
template <class T> void SafeDelete(T*& pointer)
{
    delete pointer;
    pointer = 0;
}

// FUNCTION: GC471 0x005cdbf0
void ScoreState::DeleteParts()
{
    for (std::vector<ScoreState*>::iterator i = parts.begin(); i != parts.end(); ++i)
        SafeDelete(*i);
    parts.clear();
}

// FUNCTION: GC471 0x005cdc60
ScoreState::~ScoreState()
{
    DeleteParts();
}

// Two-player input only: how closely the controllers agree.
// FUNCTION: GC471 0x005cdd00
void ScoreState::CompareParts(Judge* judge, unsigned lane, unsigned index, unsigned child)
{
    if (judge && controller == -1) {
        if (PartCount() > 1) {
            if (judge->IsDone(lane, index, child, -1) == true) {
                if (judge->GradeOf(lane, index, child, -1) == 0) {
                    apart = true;
                } else {
                    unsigned gap = 0;
                    if (judge->IsChained(lane, index, child) != true) {
                        std::vector<int> grades;
                        grades.resize(PartCount(), 0);
                        for (unsigned i = 0; i < PartCount(); i++)
                            grades[i] = judge->GradeOf(lane, index, child, i);
                        for (unsigned i = 0; i < PartCount(); i++) {
                            for (unsigned j = i + 1; j < PartCount(); j++)
                                gap += abs(grades[i] - grades[j]);
                        }
                    }
                    double shareId = 100.0f / markTotal;
                    for (unsigned i = 0; i < gap; i++)
                        shareId = shareId / 2.0;
                    together += shareId;
                    if (gap != 0)
                        apart = true;
                }
            }
        }
    }
}

// FUNCTION: GC471 0x005cdf20
float ClearBonus(int difficulty)
{
    if (Rule()->alternate == 0)
        return kClearBonus[difficulty];
    else
        return kClearBonusAlternate[difficulty];
}

// FUNCTION: GC471 0x00437f10
bool ScoreState::IsPerfect()
{
    return Base() + ChainBonus() + (IsClear() ? ClearBonus(0) : 0.0f) == 1000000.0f;
}

/**
 * The most points the chain can give.
 * @param difficulty  0 to 3. Makes no difference with the values of 4.71.
 * @return 100,000, or 0 with the alternate rules.
 */
// FUNCTION: GC471 0x005cdf50
float ChainLimit(int difficulty)
{
    if (Rule()->alternate == 0)
        return kChainLimit[difficulty];
    else
        return kChainLimitAlternate[difficulty];
}

/**
 * The most points the notes can give together.
 * @param difficulty  0 to 3. Makes no difference with the values of 4.71.
 * @return 850,000, or 1,000,000 with the alternate rules.
 */
// FUNCTION: GC471 0x005cdf80
float BaseLimit(int difficulty)
{
    if (Rule()->alternate == 0)
        return kBaseLimit[difficulty];
    else
        return kBaseLimitAlternate[difficulty];
}

/**
 * How much of its points a note gives for a grade.
 * @param result  #RESULT_MISS to #RESULT_GREAT.
 * @return 0 to 1: nothing for a MISS, 0.5 for GOOD, 0.75 for COOL, 1 for GREAT.
 */
// FUNCTION: GC471 0x005cdfb0
float ResultRate(int result)
{
    if (Rule()->alternate == 0)
        return kResultRate[result];
    else
        return kResultRateAlternate[result];
}

/**
 * What one tick of a sustained note is worth.
 * @param kind  A #MarkKind.
 * @return Units of points, 0 for a kind without ticks.
 */
// FUNCTION: GC471 0x005cdfe0
float TickWeight(int kind)
{
    if (Rule()->alternate == 0)
        return kTickWeight[kind];
    else
        return kTickWeightAlternate[kind];
}

/**
 * What a note is worth.
 * @param kind  A #MarkKind, or #MARK_ADLIB for an AD-LIB.
 * @return Units of points, 0 for a kind that cannot be played.
 */
// FUNCTION: GC471 0x005ce010
float KindWeight(int kind)
{
    if (Rule()->alternate == 0)
        return kWeight[kind];
    else
        return kWeightAlternate[kind];
}

// FUNCTION: GC471 0x005ce040
float ScoreState::WeightOf(int kind)
{
    float weight = KindWeight(kind);
    return weight;
}

/** Copies of numbers from `score.cfg` (DisplayConfig::value). Nothing reads them. */
// GLOBAL: GC471 0x007f104c
static float gDisplay[25];
/** A switch of `debug.cfg` (TestConfig::unknown0C). Set, but nothing in the decompiled source reads it. */
// GLOBAL: GC471 0x007f24e0
static bool gScoreTest;

// FUNCTION: GC471 0x005ce070
ScoreState::ScoreState(int player_, int controller_)
    : ready(false), player(player_), controller(controller_), perfectScore(0), maxChain(0), base(0), chainBonus(0),
      chain(0), lastChain(0), brokenChain(0), brokenAt(0), best(0), startGauge(0), shownGauge(0), gauge(0), units(0),
      totalUnits(0), gaugeScale(0), noMiss(false), allGreat(false), allAdlib(false), finishedAt(-1), adlibTotal(0),
      adlibSeen(0), adlibHit(0), bonusAt(0), offset(0), possible(0), point(0), markTotal(0), together(0), apart(false),
      place(0)
{
    next.resize(2, 0);
    nextChild.resize(2, 0);
    ticks.resize(2, 0);
    for (int i = 0; i < 4; i++)
        counts[i] = 0;
    for (int i = 0; i < 2; i++) {
        lastResult[i] = 0;
        lastTime[i] = 0;
        lastLevel[i] = 0;
        lastSaved[i] = false;
        lastDiff[i] = 0;
    }
    for (int i = 0; i < 17; i++)
        kinds[i] = 0;
    tickCounts.clear();
    if (player_ == 0) {
        if (Test()->unknown0C == 1)
            gScoreTest = true;
        else
            gScoreTest = false;
    }
    // Nothing in 4.71 reads these copies back.
    gDisplay[24] = Display()->value[0];
    gDisplay[23] = Display()->value[1];
    gDisplay[22] = Display()->value[2];
    gDisplay[21] = Display()->value[3];
    gDisplay[5] = 0;
    gDisplay[6] = 0;
    gDisplay[7] = 0;
    gDisplay[8] = 0;
    gDisplay[9] = Display()->value[11];
    gDisplay[10] = Display()->value[12];
    gDisplay[11] = 0;
    gDisplay[12] = 0;
    gDisplay[13] = Display()->value[8];
    gDisplay[14] = Display()->value[9];
    gDisplay[15] = Display()->value[10];
    gDisplay[16] = 0;
    gDisplay[17] = Display()->value[4];
    gDisplay[18] = Display()->value[5];
    gDisplay[19] = Display()->value[6];
    gDisplay[20] = Display()->value[7];
    gDisplay[0] = Display()->value[16];
    gDisplay[1] = Display()->value[17];
    gDisplay[2] = Display()->value[18];
    gDisplay[3] = Display()->value[19];
}

// FUNCTION: GC471 0x005ce4e0
void ScoreState::AddGauge(unsigned lane, unsigned index, float scale, int result, int count)
{
    ItemData* itemParam = FindItem(player);
    Judge* stage = Stages()->Find(player);
    if (stage && itemParam) {
        LaneList& lanes = stage->Lanes();
        Note* note = &lanes[lane][index];
        (void)note;
        for (int i = 0; i < count; i++) {
            int band = 0;
            if (gauge < 50.0f)
                band = 2;
            else if (gauge < 70.0f)
                band = 1;
            float step = scale * kGaugeStep[Difficulty()][band][result];
            if (step > 0) {
                float bonus = 1.0f;
                step = itemParam->gaugePercent * step / 100.0f * bonus;
            }
            gauge += step;
            gauge = min(max(kGaugeMin, gauge), itemParam->gaugeLimit);
        }
    }
}

// Count one finished note. Returns its value before the grade is applied.
// FUNCTION: GC471 0x005ce680
float ScoreState::AddResult(unsigned lane, unsigned index, unsigned child, int now, int finish, int limit, int result,
                            float scale, int* chainNow, int time, int start, bool perfect)
{
    float value = 0.0f;
    Judge* judge = Stages()->Find(player);
    if (judge) {
        LaneList& lanesId = judge->Lanes();
        Note* note = &lanesId[lane][index];
        units += 1.0f;
        int kind = WeightKind(note, perfect);
        float myWeight = WeightOf(kind);
        value = myWeight * point;
        if (result != 0) {
            int step = kChain[kind];
            if (*chainNow >= 100)
                step *= 4;
            else if (*chainNow >= 10)
                step *= 2;
            *chainNow += step;
            counts[result]++;
            for (int i = 1; i > 0; i--) {
                lastResult[i] = lastResult[i - 1];
                lastTime[i] = lastTime[i - 1];
                lastLevel[i] = lastLevel[i - 1];
                lastSaved[i] = lastSaved[i - 1];
                lastDiff[i] = lastDiff[i - 1];
            }
            lastResult[0] = result;
            lastTime[0] = finish;
            lastLevel[0] = LevelOf(*chainNow);
            lastSaved[0] = judge->IsSaved(lane, index, child);
            lastDiff[0] = start - time;
            if (kind != MARK_ADLIB)
                AddGauge(lane, index, scale, result, 1);
        } else if (finish >= 0 || now >= limit) {
            if (IsAdlib(note) != true) {
                counts[0]++;
                *chainNow = 0;
                AddGauge(lane, index, scale, RESULT_MISS, 1);
                for (int i = 0; i < 2; i++) {
                    lastResult[i] = 0;
                    lastTime[i] = 0;
                    lastLevel[i] = 0;
                    lastSaved[i] = false;
                    lastDiff[i] = -1;
                }
            } else {
                value = 0.0f;
            }
        }
        if (*chainNow > best)
            best = *chainNow;
    }
    return value;
}

// Score everything judged since the last call. A perfect run simulates GREAT
// on every note to find the maximum chain and gauge total.
// FUNCTION: GC471 0x005ce990
float ScoreState::Advance(int now, bool perfect)
{
    Judge* judge = Stages()->Find(player);
    float gained = 0.0f;
    if (judge) {
        LaneList& curLanes = judge->Lanes();
        int chainNow = chain;
        int seenNo = adlibSeen;
        int hitId = adlibHit;
        float scaleId = gaugeScale;
        for (unsigned oneLane = 0; oneLane < curLanes.size(); oneLane++) {
            NoteList& listNo = curLanes[oneLane];
            int& cursorNo = next[oneLane];
            int& child = nextChild[oneLane];
            int& tick = ticks[oneLane];
            for (unsigned myIndex = cursorNo; myIndex < listNo.size(); myIndex++) {
                Note* theNote = &listNo[myIndex];
                bool dual = IsDual(theNote, perfect);
                bool chained = judge->IsChained(oneLane, cursorNo, child);
                int part = (dual == true || chained == true) ? -1 : controller;
                if (IsNone(theNote, perfect) == true) {
                    cursorNo++;
                } else if (IsMerry(theNote, perfect) == true && child < theNote->children) {
                    tick = 0;
                    for (int i = child; i < theNote->children; i++) {
                        float shiftData = MerryOffset(theNote, i);
                        int tmpLimit = (int)(theNote->late + shiftData);
                        int earlyId = (int)(theNote->early + shiftData);
                        bool doneId = judge->IsDone(oneLane, myIndex, i, part);
                        int ret = judge->GradeOf(oneLane, myIndex, i, part);
                        int start = judge->StartTime(oneLane, myIndex, i, false, part);
                        int theTime = (int)(theNote->time + shiftData);
                        if (perfect == true) {
                            if (now >= theTime) {
                                doneId = true;
                                ret = RESULT_GREAT;
                            }
                            start = theTime;
                        }
                        if (doneId != true) {
                            break;
                        } else {
                            float value = AddResult(oneLane, myIndex, i, now, judge->FinishTime(oneLane, myIndex, i, false, part),
                                                    tmpLimit, ret, scaleId, &chainNow, theTime, start, perfect);
                            gained += ResultRate(ret) * value;
                            if (ret == 0)
                                noMiss = false;
                            else if (ret != RESULT_GREAT)
                                allGreat = false;
                            child = i + 1;
                            CompareParts(judge, oneLane, myIndex, i);
                        }
                    }
                    if (child < theNote->children) {
                        break;
                    } else {
                        cursorNo++;
                        tick = 0;
                    }
                } else {
                    bool curDone = judge->IsDone(oneLane, myIndex, 0, part);
                    int ret = judge->GradeOf(oneLane, myIndex, 0, part);
                    int start = judge->StartTime(oneLane, myIndex, 0, false, part);
                    int theTime = (int)theNote->time;
                    int kindId = theNote->kind;
                    if (perfect == true) {
                        if (now >= theTime) {
                            curDone = true;
                            ret = RESULT_GREAT;
                        }
                        start = theTime;
                        kindId = theNote->originalKind;
                    }
                    child = 0;
                    if (IsLong(theNote, perfect) != true) {
                        tick = 0;
                    } else {
                        if (perfect == true && now < (int)theNote->late) {
                            curDone = false;
                            ret = 0;
                        }
                        if (judge->IsStarted(oneLane, myIndex, 0, dual, part) == true || perfect == true) {
                            int pressed = judge->StartTime(oneLane, myIndex, 0, false, part);
                            int firstId = (int)((theTime - theNote->early) * Config()->tickStart) + theTime;
                            if (perfect == true)
                                pressed = firstId;
                            if (pressed >= theNote->early && pressed <= theNote->late) {
                                int from = max(pressed, firstId);
                                int toId;
                                if (judge->IsDone(oneLane, myIndex, 0, part) == true)
                                    toId = min(judge->FinishTime(oneLane, myIndex, 0, false, part), (int)theNote->late);
                                else
                                    toId = min(now, (int)theNote->late);
                                int total = max(0, (toId - from) / 100);
                                int addedId = max(0, total - tick);
                                if (addedId > 0) {
                                    int step = kTickChain[kindId] * addedId;
                                    chainNow += step;
                                    gained += TickWeight(kindId) * point * addedId;
                                    for (int i = tick + 1; i <= total; i++) {
                                        if (i % 2 == 0)
                                            units += 0.1f;
                                    }
                                    tick = total;
                                    AddGauge(oneLane, myIndex, scaleId, RESULT_TICK, addedId);
                                    judge->SetFeedback(RESULT_TICK, now, false);
                                }
                            }
                        }
                    }
                    if (curDone != true) {
                        break;
                    } else {
                        float value = AddResult(oneLane, myIndex, 0, now, judge->FinishTime(oneLane, myIndex, 0, false, part),
                                                (int)theNote->tail, ret, scaleId, &chainNow, theTime, start, perfect);
                        gained += ResultRate(ret) * value;
                        if (IsAdlib(theNote)) {
                            seenNo++;
                            if (ret == 0)
                                allAdlib = false;
                            else
                                hitId++;
                        } else if (ret == 0) {
                            noMiss = false;
                        } else if (ret != RESULT_GREAT) {
                            allGreat = false;
                        }
                        cursorNo++;
                        tick = 0;
                    }
                    CompareParts(judge, oneLane, myIndex, 0);
                }
            }
        }
        base = min(base + gained, BaseLimit(Difficulty()));
        chainBonus = min(ChainLimit(Difficulty()) * best / maxChain, ChainLimit(Difficulty()));
        chain = chainNow;
        adlibSeen = seenNo;
        adlibHit = hitId;
        bool complete = true;
        for (unsigned lane = 0; lane < curLanes.size(); lane++) {
            if (next[lane] < (int)curLanes[lane].size()) {
                complete = false;
                break;
            }
        }
        if (complete == true) {
            if (perfect == true) {
                judge->SetFeedback(RESULT_MISS, -1, false);
            } else {
                if (PartCount() > 1 && apart != true)
                    together = 100.0;
            }
            if (adlibSeen == 0)
                allAdlib = false;
            if (allGreat == true) {
                for (int i = 0; i < 4; i++) {
                    if (i != RESULT_GREAT && counts[i] > 0) {
                        allGreat = false;
                        break;
                    }
                }
                StageData* stage = Stages()->Current();
                if (stage && stage->changed) {
                } else if (allGreat == true && best >= maxChain && (adlibSeen == 0 || allAdlib == true)) {
                    float limit = BaseLimit(Difficulty());
                    if (base != limit)
                        base = limit;
                }
            }
            if (best == maxChain)
                chainBonus = ChainLimit(Difficulty());
            finishedAt = now;
        }
    }
    return base;
}

// Weigh every note as authored and return the points per unit of weight.
// FUNCTION: GC471 0x005cf5e0
float ScoreState::PointValue()
{
    possible = 0.0f;
    markTotal = 0;
    together = 0.0;
    apart = false;
    for (int i = 0; i < 17; i++)
        kinds[i] = 0;
    tickCounts.clear();
    Judge* judge = Stages()->Find(player);
    if (judge) {
        LaneList& lanes = judge->Lanes();
        tickCounts.resize(lanes.size());
        for (unsigned laneNo = 0; laneNo < lanes.size(); laneNo++) {
            NoteList& list = lanes[laneNo];
            tickCounts[laneNo].resize(list.size(), 0);
            for (unsigned index = 0; index < list.size(); index++) {
                Note* note = &list[index];
                if (note->originalKind < 16) {
                    float weight = 0.0f;
                    int countNo = IsMerry(note, true) == true ? note->children : 1;
                    int kindId = WeightKind(note, true);
                    weight += WeightOf(kindId);
                    kinds[kindId] += countNo;
                    possible += countNo * weight;
                    if (IsLong(note, true) == true) {
                        int firstId = (int)((note->time - note->early) * Config()->tickStart + note->time);
                        int total = max(0, (int)((note->late - firstId) / 100.0f));
                        tickCounts[laneNo][index] = total;
                        possible += total * TickWeight(kindId);
                    }
                    if (IsMerry(note, false) == true)
                        markTotal += note->children;
                    else if (IsNone(note, false) != true)
                        markTotal++;
                }
            }
        }
    }
    return possible <= 0 ? 0.0f : BaseLimit(Difficulty()) / possible;
}

// FUNCTION: GC471 0x005cf930
void ScoreState::Update(int now)
{
    Judge* judge = Stages()->Find(player);
    if (IsReady() == true && judge) {
        for (unsigned i = 0; i < parts.size(); i++) {
            if (parts[i])
                parts[i]->Update(now);
        }
        offset = judge->Offset();
        now += offset;
        if (finishedAt == -1) {
            lastChain = chain;
            Advance(now, false);
            if (lastChain != chain && chain != 1) {
                brokenChain = lastChain;
                brokenAt = now;
            }
            if (chain < 10)
                bonusAt = -1;
            if ((chain >= 10 && lastChain < 10) || (chain >= 100 && lastChain < 100))
                bonusAt = now;
        }
        SmoothGauge();
    }
}

// Reset, then play the chart perfectly to learn its totals, then reset again.
// FUNCTION: GC471 0x005cfa90
void ScoreState::Setup()
{
    lastChain = 0;
    brokenChain = 0;
    brokenAt = -1;
    startGauge = kStartGauge[Difficulty()];
    shownGauge = startGauge;
    bonusAt = -1;
    perfectScore = 0.0f;
    maxChain = 0;
    base = 0.0f;
    chainBonus = 0.0f;
    chain = 0;
    best = 0;
    gauge = startGauge;
    units = 0.0f;
    gaugeScale = 0.0f;
    noMiss = true;
    allGreat = true;
    allAdlib = true;
    finishedAt = -1;
    adlibTotal = 0;
    adlibSeen = 0;
    adlibHit = 0;
    place = 0;
    for (unsigned i = 0; i < 2; i++) {
        next[i] = 0;
        nextChild[i] = 0;
        ticks[i] = 0;
    }
    for (int i = 0; i < 4; i++)
        counts[i] = 0;
    for (int i = 0; i < 2; i++) {
        lastResult[i] = 0;
        lastTime[i] = 0;
        lastLevel[i] = 0;
        lastSaved[i] = false;
        lastDiff[i] = 0;
    }
    DeleteParts();
    Judge* judge = Stages()->Find(player);
    if (judge) {
        if (controller == -1) {
            unsigned count = judge->Controllers();
            if (count > 1) {
                parts.resize(count, 0);
                for (unsigned i = 0; i < count; i++) {
                    ScoreState* part = new ScoreState(player, i);
                    if (part) {
                        part->Setup();
                        parts[i] = part;
                    }
                }
            }
        }
        point = PointValue();
        {
            LaneList& lanes = judge->Lanes();
            while (true) {
                std::vector<int> order;
                std::vector<float> times;
                order.reserve(lanes.size());
                times.resize(lanes.size(), 0.0f);
                for (unsigned lane = 0; lane < lanes.size(); lane++) {
                    int& cursorNo = next[lane];
                    int& curChild = nextChild[lane];
                    if (cursorNo < (int)lanes[lane].size()) {
                        float shift = 0.0f;
                        if (IsMerry(&lanes[lane][cursorNo], true) == true)
                            shift = MerryOffset(&lanes[lane][cursorNo], curChild);
                        order.push_back(lane);
                        if (IsLong(&lanes[lane][cursorNo], true) == true)
                            times[lane] = lanes[lane][cursorNo].late;
                        else
                            times[lane] = lanes[lane][cursorNo].time + shift;
                    }
                }
                if (order.size() == 0)
                    break;
                for (unsigned i = 0; i < order.size(); i++) {
                    int firstId = order[i];
                    for (unsigned jData = i + 1; jData < order.size(); jData++) {
                        int second = order[jData];
                        if (times[second] < times[firstId])
                            std::swap(order[firstId], order[second]);
                    }
                }
                for (unsigned i = 0; i < order.size(); i++) {
                    int lane = order[i];
                    int& cursor = next[lane];
                    int& curChild = nextChild[lane];
                    perfectScore = Advance((int)times[lane], true);
                    break;
                }
            }
        }
        maxChain = best;
        totalUnits = units;
        gaugeScale = 0.0f;
        if (totalUnits > 0)
            gaugeScale = 100.0f / (totalUnits - adlibSeen);
        adlibTotal = adlibSeen;
        base = 0.0f;
        chainBonus = 0.0f;
        chain = 0;
        best = 0;
        gauge = startGauge;
        units = 0.0f;
        noMiss = true;
        allGreat = true;
        allAdlib = true;
        finishedAt = -1;
        adlibSeen = 0;
        adlibHit = 0;
        place = 0;
        together = 0.0;
        apart = false;
        for (unsigned i = 0; i < 2; i++) {
            next[i] = 0;
            nextChild[i] = 0;
            ticks[i] = 0;
        }
        for (int i = 0; i < 4; i++)
            counts[i] = 0;
        for (int i = 0; i < 2; i++) {
            lastResult[i] = 0;
            lastTime[i] = 0;
            lastLevel[i] = 0;
            lastSaved[i] = false;
            lastDiff[i] = 0;
        }
        ready = true;
    }
}

// FUNCTION: GC471 0x00437f80
bool ScoreState::HasAllAdlib()
{
    return allAdlib;
}

// FUNCTION: GC471 0x004498a0
bool ScoreState::HasNoMiss()
{
    return noMiss;
}

// FUNCTION: GC471 0x0043b840
float ScoreState::ShownGauge()
{
    return shownGauge;
}

// FUNCTION: GC471 0x00437fa0
float ScoreState::Base()
{
    return base;
}

// FUNCTION: GC471 0x00431bb0
float ScoreState::ChainBonus()
{
    return chainBonus;
}

// FUNCTION: GC471 0x0040f2b0
int ScoreState::Chain()
{
    return chain;
}

// FUNCTION: GC471 0x004499d0
int ScoreState::BrokenChain()
{
    return brokenChain;
}

// FUNCTION: GC471 0x00422b60
int ScoreState::FinishedAt()
{
    return finishedAt;
}

// FUNCTION: GC471 0x00438040
int ScoreState::SeenAdlibs()
{
    return adlibSeen;
}

// FUNCTION: GC471 0x00438080
int ScoreState::Place()
{
    return place;
}
