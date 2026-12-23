#include "judge.h"
#include <cmath>
#include <math.h>
#include <stdlib.h>

/** Part of a note's window for each grade, in percent. MISS has no limit. */
// GLOBAL: GC471 0x006e7bd0
static const float kGradePercent[4] = {100000.0f, 100.0f, 50.0f, 25.0f};
/** Part of a sustained note that must be held for each grade, in percent. */
// GLOBAL: GC471 0x006e7be0
static const float kSustainPercent[4] = {0.0f, 40.0f, 60.0f, 80.0f};
/** Part of a sustained note that is needed for GREAT, in percent. Judge::GradeSustain() helps if the rest is short. */
// GLOBAL: GC471 0x006e7bec
static const float kSustainCover = 80.0f;
/** How early a sustained note can be let go at least and still be GREAT, in ms. */
// GLOBAL: GC471 0x006e7bf0
static const float kReleaseGrace = 1000.0f / 15.0f;
/** Turns a part into percent. */
// GLOBAL: GC471 0x006e7bfc
static const float kPercent = 100.0f;

/** Booster of each controller: the first has the right one, the second the left one. */
// GLOBAL: GC471 0x006e7bc8
static const int kControllerSide[2] = {1, 0};
/** How far a flick may be off, in degrees to either side. */
// GLOBAL: GC471 0x006e7bf4
static const float kFlickSpread = 20.0f;
/** Longest time that a switch of the stick may be closed for a new flick, in frames. */
// GLOBAL: GC471 0x006e7bf8
static const float kFlickFrames = 4.0f;

/** Direction for direction, left and right exchanged. For the item MIRROR. Digits of the number pad. */
// GLOBAL: GC471 0x00785980
static int kMirrored[10] = {0, 3, 2, 1, 6, 5, 4, 9, 8, 7};
/** Direction for direction, turned by 180 degrees. For the item REVERSE. */
// GLOBAL: GC471 0x007859a8
static int kReversed[10] = {0, 9, 8, 7, 6, 5, 4, 3, 2, 1};

// The compiled comparisons show that the original used these.
/** The larger value, as in windows.h. Works out its arguments twice. */
#define max(a, b) (((a) > (b)) ? (a) : (b))
/** The smaller value, as in windows.h. Works out its arguments twice. */
#define min(a, b) (((a) < (b)) ? (a) : (b))

/** Booster that automatic play used last. Shared by all judges. */
// GLOBAL: GC471 0x007f24dc
static unsigned gAutoSide;
/** Switches on the original's debug display (TestConfig::showJudge). Set, but our program has no such display. */
// GLOBAL: GC471 0x007f24c2
static bool gShowJudge;
/** A flick in a wrong direction is a MISS (TestConfig::missOnWrongFlick). Off. */
// GLOBAL: GC471 0x007f24c3
static bool gMissOnWrongFlick;
/** How long after a judgement free taps are silent, in ms. The constructor reads it from `system.cfg`. */
// GLOBAL: GC471 0x0077f30c
static int gFreeTapDelay = 200;
/** Free taps are silent after a MISS as well. The working name sounds like the opposite. */
// GLOBAL: GC471 0x0077e5c5
static bool gFreeTapAfterMiss = true;

// FUNCTION: GC471 0x005d0450
bool Judge::UsesDirection(MarkKind kind)
{
    bool result = false;
    switch (kind) {
    case MARK_SLIDE:
    case MARK_SCRATCH:
    case MARK_SLIDE_HOLD:
        result = true;
        break;
    }
    return result;
}

// FUNCTION: GC471 0x005d0490
bool Judge::UsesButton(MarkKind kind)
{
    bool result = false;
    switch (kind) {
    case MARK_TAP:
    case MARK_HOLD:
    case MARK_BEAT:
    case MARK_MERRY:
    case MARK_7:
    case MARK_8:
    case MARK_CRITICAL:
    case MARK_DUAL_HOLD:
        result = true;
        break;
    }
    return result;
}

// FUNCTION: GC471 0x005d04f0
int Judge::GradeSustain(const Note* note, float pressed, float released)
{
    int markTime = (int)note->time;
    int judge = 0;
    float start = max(pressed, markTime);
    float end = min(released, note->late);
    float held = end - start;
    float noteLength = note->late - markTime;
    float rest = noteLength - noteLength * kSustainCover / kPercent;
    if (rest < kReleaseGrace)
        held = kReleaseGrace - rest + held;
    float rate = held / noteLength * kPercent;
    for (int i = 3; i > 0; i--) {
        float limit = kSustainPercent[i];
        if (rate >= limit) {
            judge = i;
            break;
        }
    }
    if (strict == 1 && judge != 3)
        judge = 0;
    return judge;
}

// FUNCTION: GC471 0x005d0620
void Judge::CloseHold(const Note* note, Hold* hold, int now, int safe)
{
    int& pressTime = hold->start;
    int& latest = hold->last;
    int& judge = hold->grade;
    int& finish = hold->finish;
    if (now >= note->late) {
        if (pressTime > -1 && note->late - latest < safe)
            judge = GradeSustain(note, (float)pressTime, note->late);
        finish = now;
    } else if (pressTime > -1 && latest != -1 && now - latest > safe) {
        judge = GradeSustain(note, (float)pressTime, (float)latest);
        finish = now;
    }
}

// FUNCTION: GC471 0x005d0750
unsigned Judge::ControllerSide(unsigned controller)
{
    int side = -1;
    if (controller < 2)
        side = kControllerSide[controller];
    return side;
}

// FUNCTION: GC471 0x005d0780
void Judge::SetFeedback(int result, int time, bool adlib)
{
    feedback = result;
    feedbackTime = time;
    feedbackAngle = rand() % 360;
    feedbackAdlib = adlib;
}

// FUNCTION: GC471 0x005d07d0
void Judge::NoteFlags(const Note* note)
{
    if (HasFlag30(note) == true)
        hitFlag30 = true;
    if (IsAdlib(note) == true)
        hitAdlib = true;
}

// FUNCTION: GC471 0x005d0820
void Judge::SetLane(unsigned lane, int index, int child, MarkKind kind, Side sides, bool restart)
{
    if (lane < laneKind.size()) {
        laneKind[lane] = kind;
        laneSides[lane] = sides;
        laneIndex[lane] = index;
        laneChild[lane] = child;
        if (restart == true)
            laneCount[lane] = 1;
        else
            laneCount[lane]++;
    }
}

// FUNCTION: GC471 0x005d08f0
int Judge::PreviousNote(NoteList& list, int index)
{
    int result = index;
    for (int i = index - 1; i >= 0; i--) {
        if (IsNone(&list[i], false) != true) {
            result = i;
            break;
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d0950
int Judge::NextNote(NoteList& list, int index)
{
    int result = index;
    for (unsigned i = index + 1; i < list.size(); i++) {
        if (IsNone(&list[i], false) != true) {
            result = i;
            break;
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d09c0
Side Judge::SidesHeld(MarkState* state, bool openOnly)
{
    Side value;
    bool left = state->sides[0].start > -1 && (openOnly != true || state->sides[0].IsDone() != true);
    bool right = state->sides[1].start > -1 && (openOnly != true || state->sides[1].IsDone() != true);
    if (left == true && right == true)
        value = SIDE_BOTH;
    else if (left == true)
        value = SIDE_LEFT;
    else if (right == true)
        value = SIDE_RIGHT;
    else
        value = SIDE_NONE;
    return value;
}

// The second booster of a chord has 66 ms after the first.
// FUNCTION: GC471 0x005d0ac0
void Judge::ExpireChord(MarkState* state, int now, int first)
{
    if (first > -1 && now >= first + 66) {
        for (unsigned i = 0; i < state->sides.size(); i++) {
            Hold* hold = &state->sides[i];
            if (hold->start == -1 && hold->IsDone() != true) {
                hold->Miss(now);
                hold->start = -2;
            }
        }
    }
}

// Always -1. The original looks at the following AD-LIB and discards the answer.
// FUNCTION: GC471 0x005d0b50
int Judge::HiddenLimit(unsigned lane, int index)
{
    int result = -1;
    if (lane < lanes.size()) {
        NoteList& list = lanes[lane];
        int next = NextNote(list, index);
        if (next != index) {
            if (IsAdlib(&list[index]) == true)
                IsAdlib(&list[next]);
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d0be0
bool Judge::IsTooLate(Hold* hold, unsigned lane, int index, int now, int limit)
{
    bool result = false;
    int hidden = HiddenLimit(lane, index);
    if (limit <= now || (hidden != -1 && hidden <= now)) {
        hold->Miss(now);
        result = true;
    }
    return result;
}

// FUNCTION: GC471 0x005d0c30
int Judge::ChildOf(unsigned lane)
{
    int result = 0;
    if (IsReady() == true && lane < laneChild.size())
        result = laneChild[lane];
    return result;
}

// FUNCTION: GC471 0x005d0c90
int Judge::IndexOf(unsigned lane)
{
    int result = 0;
    if (IsReady() == true && lane < laneIndex.size())
        result = laneIndex[lane];
    return result;
}

// FUNCTION: GC471 0x005d0cf0
int Judge::SidesOf(unsigned lane)
{
    int result = -1;
    if (IsReady() == true && lane < laneSides.size())
        result = laneSides[lane];
    return result;
}

// FUNCTION: GC471 0x005d0d50
int Judge::KindOf(unsigned lane)
{
    int result = 0;
    if (IsReady() == true && lane < laneKind.size())
        result = laneKind[lane];
    return result;
}

// FUNCTION: GC471 0x005d0db0
int Judge::FeedbackTime(bool shifted)
{
    if (IsReady() == true) {
        if (shifted == true)
            return feedbackTime + offset;
        return feedbackTime;
    }
    return -1;
}

// FUNCTION: GC471 0x005d0e00
int Judge::Grade(const Note* note, int now)
{
    int markTime = (int)note->time;
    int diff = abs(now - markTime);
    int judge = 0;
    int range = (int)abs((now > markTime ? note->late : note->early) - markTime);
    bool clamped = false;
    float limits[4];
    for (int i = 0; i < 4; i++) {
        limits[i] = range * kGradePercent[i] / kPercent;
        if (i == 3 && greatFloor > limits[i]) {
            limits[i] = (float)greatFloor;
            clamped = true;
        }
    }
    if (clamped == true) {
        float cool = (limits[1] - limits[3]) * kGradePercent[2] / (kGradePercent[2] + kGradePercent[1]) + limits[3];
        limits[2] = min(cool, limits[1]);
    }
    for (int i = 3; i > 0; i--) {
        if (diff < limits[i]) {
            judge = i;
            break;
        }
    }
    if (strict == 1 && judge != 3)
        judge = 0;
    return judge;
}

// FUNCTION: GC471 0x005d0f90
int Judge::CurrentIndex(unsigned lane)
{
    int result = 0;
    if (IsReady() == true && lane < current.size())
        result = current[lane];
    return result;
}

// FUNCTION: GC471 0x005d0fe0
bool Judge::LastHit(unsigned lane, int* index, int* child)
{
    bool result = false;
    if (IsReady() == true && lane < hitIndex.size()) {
        if (hitIndex[lane] == -1 || hitChild[lane] == -1) {
            *index = -1;
            *child = -1;
        } else {
            *index = hitIndex[lane];
            *child = hitChild[lane];
            result = true;
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d1090
int Judge::MarkDirection(unsigned lane, unsigned index)
{
    int result = 5;
    if (IsReady() == true && lane < lanes.size()) {
        NoteList& list = lanes[lane];
        if (index < list.size()) {
            Note* note = &list[index];
            result = DirectionFromAngle(note->angle.yaw);
        }
    }
    return result;
}

// Combine the boosters' grades into the note's grade.
// FUNCTION: GC471 0x005d1110
bool Judge::Resolve(unsigned lane, MarkState* state, bool lowest)
{
    bool result = false;
    unsigned chosenInfo = 2;
    int latestNo = -1;
    bool failed = false;
    for (unsigned i = 0; i < state->sides.size(); i++) {
        if (state->sides[i].IsDone() == true) {
            bool take = false;
            if (state->sides[i].grade == 0)
                failed = true;
            if (lowest == true) {
                if (state->grade < state->sides[i].grade)
                    take = true;
            } else if (state->IsDone() != true) {
                take = true;
            } else if (state->grade > state->sides[i].grade) {
                take = true;
            }
            if (take == true) {
                state->grade = state->sides[i].grade;
                state->finish = state->sides[i].finish;
                chosenInfo = i;
            }
            if (latestNo == -1 || latestNo < state->sides[i].finish)
                latestNo = state->sides[i].finish;
        }
    }
    if (state->finish == -1)
        state->Miss(latestNo);
    if (state->grade != 0) {
        if (lane < hits.size())
            hits[lane] = true;
        result = true;
    }
    for (unsigned i = 0; i < state->sides.size(); i++) {
        if (state->sides[i].IsDone() != true) {
            state->sides[i].Miss(state->finish);
            failed = true;
        }
    }
    if (failed == true)
        state->SetResolved();
    return result;
}

// Whether a booster is already committed to a note in some lane.
// FUNCTION: GC471 0x005d1330
bool Judge::IsBusy(std::vector<Side>& sides, bool buttons, bool directions, unsigned lane, bool skipLane, bool skipPairs)
{
    for (unsigned i = 0; i < sides.size(); i++) {
        for (unsigned j = 0; j < laneKind.size(); j++) {
            if (skipLane == true && j == lane)
                continue;
            bool button = buttons != true ? false : UsesButton(laneKind[j]);
            bool direction = directions != true ? false : UsesDirection(laneKind[j]);
            if (button == true || direction == true) {
                if (laneSides[j] == SIDE_BOTH) {
                    if (skipPairs == true) {
                    } else {
                        return true;
                    }
                } else {
                    std::vector<Side> used;
                    SplitSide(laneSides[j], used);
                    for (unsigned k = 0; k < used.size(); k++) {
                        if (used[k] == sides[i])
                            return true;
                    }
                }
            }
        }
    }
    return false;
}

// FUNCTION: GC471 0x005d1520
bool Judge::AutoSustain(unsigned lane, int index, int now)
{
    bool result = false;
    if (IsAuto() == true) {
        MarkState* record = StateAt(lane, index, 0);
        Note* note = NoteAt(lane, index);
        if (record && note) {
            int time = (int)note->time;
            if (now >= time) {
                int side = min(1, lane);
                bool curFound = false;
                for (unsigned i = 0; i < record->sides.size(); i++) {
                    if (record->sides[i].start > -1) {
                        side = i;
                        curFound = true;
                        break;
                    }
                }
                if (curFound != true) {
                    gAutoSide = (gAutoSide + 1) % 2;
                    side = gAutoSide;
                }
                Hold* hold = &record->sides[side];
                if (hold->start == -1) {
                    if (IsDual(note, false) == true) {
                        for (unsigned i = 0; i < record->sides.size(); i++)
                            record->sides[i].Press(time);
                    } else {
                        hold->Press(time);
                    }
                } else if (now >= note->late) {
                    hold->grade = RESULT_GREAT;
                    hold->finish = now;
                }
                result = Resolve(lane, record, true);
                SetLane(lane, index, 0, note->kind, SidesHeld(record, true), false);
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d1720
bool Judge::AutoTap(unsigned lane, int index, int child, int now, float shift, bool hideAdlibs)
{
    bool result = false;
    if (IsAuto() == true) {
        MarkState* record = StateAt(lane, index, child);
        Note* note = NoteAt(lane, index);
        if (record && note) {
            int time = (int)(note->time + shift);
            if (now >= time) {
                gAutoSide = (gAutoSide + 1) % record->sides.size();
                int side = gAutoSide;
                Hold* hold = &record->sides[side];
                if (hideAdlibs == true && IsAdlib(note) == true && AutoAdlib() != true) {
                    hold->Miss(now);
                } else if (AutoMiss() == true) {
                    hold->Miss(now);
                    ClearAutoMiss();
                } else {
                    if (IsDual(note, false) == true) {
                        for (unsigned i = 0; i < record->sides.size(); i++)
                            record->sides[i].Press(time);
                    } else {
                        hold->Press(time);
                    }
                    if (AutoCool() == true) {
                        hold->grade = RESULT_COOL;
                        ClearAutoCool();
                    } else {
                        hold->grade = RESULT_GREAT;
                    }
                    hold->finish = time;
                }
                result = Resolve(lane, record, true);
                SetLane(lane, index, child, note->kind, SidesHeld(record, false), true);
            }
        }
    }
    return result;
}

// Decide whether a note is finished, and apply shields.
// FUNCTION: GC471 0x005d1930
bool Judge::Settle(unsigned lane, int index, int child, int now, float shift)
{
    bool result = false;
    MarkState* record = StateAt(lane, index, child);
    Note* note = NoteAt(lane, index);
    if (record && note) {
        result = IsLong(note, false) == true ? AutoSustain(lane, index, now)
                                             : AutoTap(lane, index, child, now, shift, true);
        if (IsAuto() != true && record->IsDone() != true) {
            unsigned chosenNo = 0;
            bool dualInfo = IsDual(note, false);
            int firstData = -1;
            int finish = -1;
            bool allData = true;
            bool failed = false;
            for (unsigned i = 0; i < record->sides.size(); i++) {
                Hold* hold = &record->sides[i];
                if (hold->start > -1 && (firstData == -1 || hold->start < firstData))
                    firstData = hold->start;
                if (hold->IsDone() == true) {
                    if (finish == -1) {
                        finish = hold->finish;
                        chosenNo = i;
                    } else if (finish > hold->finish) {
                        finish = hold->finish;
                    } else {
                        chosenNo = i;
                    }
                    if (hold->grade == 0)
                        failed = true;
                    else
                        record->SetFirstHit(hold->finish);
                } else {
                    allData = false;
                }
            }
            if (allData != true && dualInfo == true && failed == true) {
                for (unsigned i = 0; i < record->sides.size(); i++) {
                    Hold* hold = &record->sides[i];
                    if (hold->IsDone() != true) {
                        hold->Miss(now);
                        chosenNo = i;
                    }
                }
                allData = true;
            }
            if (allData == true) {
                if (dualInfo == true) {
                    if (failed == true) {
                        record->grade = 0;
                    } else {
                        result = Resolve(lane, record, false);
                        if (result == true)
                            SetLane(lane, index, child, note->kind, SidesHeld(record, false), true);
                    }
                } else {
                    result = Resolve(lane, record, true);
                }
                record->finish = record->sides[chosenNo].finish;
            } else if (controllers == 1 || record->chained == true) {
                if (dualInfo == true || note->kind == MARK_HOLD || note->kind == MARK_SCRATCH ||
                    note->kind == MARK_SLIDE_HOLD)
                    ExpireChord(record, now, firstData);
                else if (finish != -1)
                    result = Resolve(lane, record, true);
            }
        }
    }
    if (record->IsDone() == true && record->grade == 0 && IsAdlib(note) != true) {
        if (record->IsSaved() == false && shields > 0) {
            record->SetSaved();
            record->grade = RESULT_GOOD;
            result = true;
            shields--;
        } else if (record->IsSaved() != false) {
            record->grade = RESULT_GOOD;
            result = true;
        }
        if (record->IsSpent() == false && breaks > 0) {
            record->SetSpent();
            breaks--;
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d1d50
bool Judge::PressTap(unsigned lane, int index, int child, unsigned side, int now, float shift)
{
    bool result = false;
    MarkState* record = StateAt(lane, index, child);
    Note* note = NoteAt(lane, index);
    if (record && note && IsAuto() != true && record->IsDone() != true && side < record->sides.size()) {
        Hold* hold = &record->sides[side];
        if (hold->IsDone() != true && IsTooLate(hold, lane, index, now, (int)(note->late + shift)) != true) {
            int button = (side ? 5 : 0) + 4;
            std::vector<Side> sides;
            ButtonSides(button, sides);
            if (IsBusy(sides, true, false, lane, false, true) != true &&
                input->IsPressed(player, button, frame) == true) {
                hold->Press(now);
                if (note->earlyStart + shift <= now && now < note->early + shift) {
                    hold->Miss(now);
                } else {
                    hold->grade = Grade(note, (int)(now - shift));
                    hold->finish = now;
                    result = true;
                }
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d1f70
bool Judge::UpdateCritical(unsigned lane, int index, unsigned side, int now)
{
    return PressTap(lane, index, 0, side, now, 0.0f);
}

// FUNCTION: GC471 0x005d1fa0
bool Judge::UpdateTap(unsigned lane, int index, unsigned side, int now)
{
    bool result = PressTap(lane, index, 0, side, now, 0.0f);
    if (result == true) {
        MarkState* record = StateAt(lane, index, 0);
        Note* note = NoteAt(lane, index);
        if (record && note)
            SetLane(lane, index, 0, note->kind, SidesHeld(record, false), true);
    }
    return result;
}

// FUNCTION: GC471 0x005d2040
void Judge::UpdateFreeTap(int now)
{
    if (IsAuto() != true) {
        std::vector<Side> sides;
        bool tapped = false;
        ButtonSides(4, sides);
        if (sides.size() > 0 && IsBusy(sides, true, true, 0, false, false) != true &&
            input->IsPressed(player, 4, frame) == true) {
            freeTap = true;
            freeTapSide[0] = true;
            sideFreeTaps[0]++;
            tapped = true;
        }
        ButtonSides(9, sides);
        if (sides.size() > 0 && IsBusy(sides, true, true, 0, false, false) != true &&
            input->IsPressed(player, 9, frame) == true) {
            freeTap = true;
            freeTapSide[1] = true;
            sideFreeTaps[1]++;
            tapped = true;
        }
        if (tapped == true && feedback >= 0 && feedback != RESULT_TICK) {
            if (feedbackAdlib == true && feedback == RESULT_MISS) {
            } else if (gFreeTapAfterMiss != true && feedback == RESULT_MISS) {
            } else if (now >= feedbackTime && now < feedbackTime + gFreeTapDelay) {
                freeTap = false;
                freeTapSide[0] = false;
                freeTapSide[1] = false;
                tapped = false;
            }
        }
        if (tapped == true)
            SetFeedback(RESULT_TICK, now, false);
    }
}

// FUNCTION: GC471 0x005d22a0
int Judge::FirstHit(unsigned lane, unsigned index, unsigned child)
{
    int result = -1;
    if (IsReady() == true) {
        MarkState* state = StateAt(lane, index, child);
        if (state && state->HasHit() == true)
            result = state->firstHit;
    }
    return result;
}

// FUNCTION: GC471 0x005d2300
bool Judge::HasHit(unsigned lane, unsigned index, unsigned child)
{
    bool result = false;
    if (IsReady() == true) {
        MarkState* state = StateAt(lane, index, child);
        if (state)
            result = state->HasHit();
    }
    return result;
}

// FUNCTION: GC471 0x005d2350
bool Judge::IsResolved(unsigned lane, unsigned index, unsigned child)
{
    bool result = false;
    if (IsReady() == true) {
        MarkState* state = StateAt(lane, index, child);
        if (state)
            result = state->IsResolved();
    }
    return result;
}

// FUNCTION: GC471 0x005d23a0
bool Judge::IsSaved(unsigned lane, unsigned index, unsigned child)
{
    bool result = false;
    if (IsReady() == true) {
        MarkState* state = StateAt(lane, index, child);
        if (state)
            result = state->IsSaved();
    }
    return result;
}

// FUNCTION: GC471 0x005d23f0
bool Judge::IsChained(unsigned lane, unsigned index, unsigned child)
{
    bool result = false;
    if (IsReady() == true) {
        MarkState* state = StateAt(lane, index, child);
        if (state)
            result = state->chained;
    }
    return result;
}

// FUNCTION: GC471 0x005d24b0
int Judge::StartTime(unsigned lane, unsigned index, unsigned child, bool shifted, int controller)
{
    int result = -1;
    if (IsReady() == true) {
        MarkState* state = StateAt(lane, index, child);
        if (state) {
            for (unsigned i = 0; i < state->sides.size(); i++) {
                if (controller == -1 || i == ControllerSide(controller)) {
                    if (state->sides[i].start > -1 &&
                        (state->sides[i].IsDone() != true || state->sides[i].grade != 0)) {
                        int start = state->sides[i].start;
                        if (shifted == true)
                            start += offset;
                        if (result == -1 || result > start)
                            result = start;
                    }
                }
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d25d0
bool Judge::IsStarted(unsigned lane, unsigned index, unsigned child, bool all, int controller)
{
    bool result = false;
    if (IsReady() == true) {
        MarkState* state = StateAt(lane, index, child);
        if (state) {
            if (controller != -1)
                all = false;
            if (all == true)
                result = true;
            for (unsigned i = 0; i < state->sides.size(); i++) {
                if (controller == -1) {
                    if (all == true) {
                        if (state->sides[i].start <= -1) {
                            result = false;
                            break;
                        }
                    } else if (state->sides[i].start > -1) {
                        result = true;
                        break;
                    }
                } else if (i == ControllerSide(controller)) {
                    if (state->sides[i].start > -1)
                        result = true;
                    break;
                }
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d26d0
int Judge::FinishTime(unsigned lane, unsigned index, unsigned child, bool shifted, int controller)
{
    int result = 0;
    if (IsReady() == true) {
        MarkState* state = StateAt(lane, index, child);
        if (state) {
            if (controller == -1) {
                result = state->finish;
            } else {
                int side = ControllerSide(controller);
                if (side != -1 && side < (int)state->sides.size())
                    result = state->sides[side].finish;
            }
            if (shifted == true)
                result += offset;
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d2780
int Judge::GradeOf(unsigned lane, unsigned index, unsigned child, int controller)
{
    int result = 0;
    if (IsReady() == true) {
        MarkState* state = StateAt(lane, index, child);
        if (state) {
            if (controller == -1) {
                result = state->grade;
            } else {
                int side = ControllerSide(controller);
                if (side != -1 && side < (int)state->sides.size())
                    result = state->sides[side].grade;
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d2820
bool Judge::IsDone(unsigned lane, unsigned index, unsigned child, int controller)
{
    bool result = false;
    if (IsReady() == true) {
        MarkState* state = StateAt(lane, index, child);
        if (state) {
            if (controller == -1) {
                result = state->IsDone();
            } else {
                int side = ControllerSide(controller);
                if (side != -1 && side < (int)state->sides.size())
                    result = state->sides[side].IsDone();
            }
        }
    }
    return result;
}

// Hit audio around an unfinished sustained note.
// FUNCTION: GC471 0x005d2a00
void Judge::UpdateShot(bool* open, unsigned lane, int index, NoteList& list, int now)
{
    bool unused = false;
    if (IsLong(&list[index], false) == true) {
        MarkState* state = StateAt(lane, index, 0);
        if (state) {
            int start = StartTime(lane, index, 0, false, -1);
            bool startedNo = list[index].kind == MARK_DUAL_HOLD ? IsStarted(lane, index, 0, true, -1)
                                                              : IsStarted(lane, index, 0, false, -1);
            if (*open == true) {
                if (startedNo == true && start >= list[index].early)
                    *open = false;
            } else if (now >= list[index].time) {
                if (startedNo != true)
                    *open = true;
                else if (start < list[index].early)
                    *open = true;
            }
        }
    }
}

// FUNCTION: GC471 0x005d2b60
void Judge::DeleteStates()
{
    for (std::vector<std::vector<std::vector<MarkState*>*> >::iterator i = states.begin(); i != states.end(); ++i) {
        for (std::vector<std::vector<MarkState*>*>::iterator j = (*i).begin(); j != (*i).end(); ++j) {
            for (std::vector<MarkState*>::iterator k = (**j).begin(); k != (**j).end(); ++k)
                delete *k;
            delete *j;
        }
    }
    states.clear();
}

// FUNCTION: GC471 0x005d2cb0
Judge::~Judge()
{
    DeleteStates();
}

// FUNCTION: GC471 0x005d2e00
int Judge::MapDirection(int direction)
{
    switch (Options()->itemMode) {
    case 4:
        return kMirrored[direction];
    case 6:
        return kReversed[direction];
    default:
        return direction;
    }
}
// A flick is a stick direction no older than one frame, with every held
// component at most four frames old and not already held two frames ago.
// FUNCTION: GC471 0x005d2e50
bool Judge::IsFlicked(unsigned lane, const Note* note, Side* stick, bool* wrong, bool left, bool right, bool held)
{
    bool result = false;
    *wrong = false;
    for (int i = 0; i < 2; i++) {
        std::vector<Side> used;
        used.push_back(*stick);
        if (IsBusy(used, false, true, lane, true, true) != true) {
            bool curActive = false;
            bool enabled = i == 0 ? left : right;
            unsigned firstData = i ? 5 : 0;
            unsigned lastId = (i ? 5 : 0) + 4;
            std::vector<int> theFresh;
            if (enabled == true) {
                bool any = false;
                bool downNo = false;
                unsigned oldest = 0;
                for (unsigned button = firstData; button < lastId; button++) {
                    if (input->IsDown(player, button, frame) == true) {
                        unsigned frames = input->HeldFrames(player, button, frame);
                        downNo = true;
                        oldest = max(oldest, frames);
                        if (frames <= 1) {
                            if (held) {
                                any = true;
                            } else if (input->IsDown(player, button, frame - 2) != true) {
                                if (button == 0 || button == 5)
                                    theFresh.push_back(8);
                                else if (button == 1 || button == 6)
                                    theFresh.push_back(2);
                                else if (button == 2 || button == 7)
                                    theFresh.push_back(4);
                                else if (button == 3 || button == 8)
                                    theFresh.push_back(6);
                                any = true;
                            }
                        }
                    }
                }
                if (held == true) {
                    if (downNo == true)
                        curActive = true;
                } else if (any == true && oldest <= kFlickFrames) {
                    curActive = true;
                }
            }
            if (curActive == true) {
                bool match = false;
                int direction = input->Direction(player, i, frame);
                float angle = note->angle.yaw;
                int wanted = DirectionFromAngle(angle);
                int above = DirectionFromAngle(angle + kFlickSpread);
                int theBelow = DirectionFromAngle(angle - kFlickSpread);
                direction = MapDirection(direction);
                if (direction == wanted || direction == above || direction == theBelow) {
                    match = true;
                } else if (wanted == 2 || wanted == 4 || wanted == 6 || wanted == 8) {
                    for (int k = 0; k < (int)theFresh.size(); k++) {
                        if (MapDirection(theFresh[k]) == wanted) {
                            held = true;
                            break;
                        }
                    }
                    if (held) {
                        int next = NextDirection(wanted);
                        int previous = PreviousDirection(wanted);
                        if (direction == next || direction == previous)
                            match = true;
                    }
                }
                if (match == true) {
                    if (*stick == -1)
                        *stick = (Side)i;
                    else if (*stick != i)
                        *stick = SIDE_BOTH;
                    result = true;
                } else if (gMissOnWrongFlick == true) {
                    *wrong = true;
                    result = true;
                }
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d3320
bool Judge::UpdateSlide(unsigned lane, int index, unsigned side, int now)
{
    bool result = false;
    MarkState* record = StateAt(lane, index, 0);
    Note* note = NoteAt(lane, index);
    if (record && note && IsAuto() != true && record->IsDone() != true) {
        bool missed = false;
        if (side < record->sides.size()) {
            Hold* press = &record->sides[side];
            bool flicked;
            if (press->IsDone() != true && IsTooLate(press, lane, index, now, (int)note->late) != true) {
                Side stick UNSET(SIDE_NONE);
                bool wrongNo = false;
                flicked = side == 0 ? IsFlicked(lane, note, &stick, &wrongNo, true, false, false)
                                         : IsFlicked(lane, note, &stick, &wrongNo, false, true, false);
                if (flicked == true) {
                    press->Press(now);
                    if (wrongNo == true) {
                        press->Miss(now);
                        missed = true;
                    } else if (now >= note->earlyStart && now < note->early) {
                        press->Miss(now);
                    } else {
                        press->grade = Grade(note, now);
                        press->finish = now;
                        result = true;
                    }
                }
            }
            if (result == true)
                SetLane(lane, index, 0, note->kind, SidesHeld(record, false), true);
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d3520
void Judge::CountHit(MarkState* state, Note* note)
{
    if (state && player == Options()->localPlayer && state->IsDone() == true && state->grade != 0 &&
        IsAdlib(note) != true) {
        Session* session = CurrentSession();
        if (session) {
            if (IsBrightTap(note) == true)
                session->CountHit(MARK_ADLIB);
            else
                session->CountHit(note->kind);
        }
    }
}

// FUNCTION: GC471 0x005d35c0
bool Judge::UpdateSlideHold(unsigned lane, int index, unsigned side, int now)
{
    bool result = false;
    MarkState* record = StateAt(lane, index, 0);
    Note* note = NoteAt(lane, index);
    if (record && note && IsAuto() != true && record->IsDone() != true) {
        bool missed = false;
        if (side < record->sides.size()) {
            Hold* press = &record->sides[side];
            bool flicked;
            if (press->IsDone() != true) {
                if (press->start == -1) {
                    if (IsTooLate(press, lane, index, now, (int)note->late) != true) {
                        Side stick UNSET(SIDE_NONE);
                        bool wrongNo = false;
                        flicked = side == 0 ? IsFlicked(lane, note, &stick, &wrongNo, true, false, false)
                                                 : IsFlicked(lane, note, &stick, &wrongNo, false, true, false);
                        if (flicked == true) {
                            press->work[0] = Config()->slideHoldSafeFrames;
                            press->Press(now);
                            if (wrongNo == true) {
                                press->Miss(now);
                                missed = true;
                            } else if (now >= note->earlyStart && now < note->early) {
                                press->Miss(now);
                            }
                        }
                    }
                } else {
                    Side stickId UNSET(SIDE_NONE);
                    bool wrong = false;
                    bool keptId = side == 0 ? IsFlicked(lane, note, &stickId, &wrong, true, false, true)
                                          : IsFlicked(lane, note, &stickId, &wrong, false, true, true);
                    if (keptId != true) {
                        if (press->work[0] != 0) {
                            press->work[0]--;
                        } else if (press->start <= note->tail) {
                            press->grade = GradeSustain(note, (float)press->start, (float)now);
                            press->finish = now;
                        }
                    } else {
                        press->work[0] = Config()->slideHoldSafeFrames;
                    }
                    if (press->IsDone() != true)
                        CloseHold(note, press, now, (int)(note->lateEnd - note->early));
                    if (press->IsDone() == true && press->grade != 0)
                        result = true;
                }
            }
            if (result == true || (press->IsDone() != true && press->start > -1))
                SetLane(lane, index, 0, note->kind, SidesHeld(record, true), false);
        }
    }
    return result;
}

// Both boosters share one pulse clock, kept in the left booster's record.
// FUNCTION: GC471 0x005d3920
bool Judge::UpdateBeat(unsigned lane, int index, unsigned side, int now)
{
    bool result = false;
    MarkState* record = StateAt(lane, index, 0);
    Note* note = NoteAt(lane, index);
    if (record && note && IsAuto() != true && record->IsDone() != true && side < record->sides.size()) {
        Hold* sharedNo = &record->sides[0];
        Hold* hold = &record->sides[side];
        if (hold->IsDone() != true) {
            int button = (side ? 5 : 0) + 4;
            bool pressed = input->IsPressed(player, button, frame);
            if (hold->start == -1) {
                if (IsTooLate(hold, lane, index, now, (int)note->late) != true) {
                    std::vector<Side> sides;
                    ButtonSides(button, sides);
                    if (IsBusy(sides, true, false, lane, true, true) != true && pressed == true) {
                        hold->Press(now);
                        if (now >= note->earlyStart && now < note->early)
                            hold->Miss(now);
                        else if (sharedNo->last < now)
                            sharedNo->last = now;
                    }
                }
            } else {
                if (pressed == true) {
                    if (sharedNo->last < now)
                        sharedNo->last = now;
                    hits[lane] = true;
                }
                hold->last = sharedNo->last;
                if (now - hold->last > Config()->beatSafe) {
                    hold->grade = GradeSustain(note, (float)hold->start, (float)hold->last);
                    hold->finish = now;
                }
                if (hold->IsDone() != true)
                    CloseHold(note, hold, now, (int)(note->lateEnd - note->early));
                if (hold->IsDone() == true && hold->grade != 0)
                    result = true;
            }
        }
        if (result == true || (hold->IsDone() != true && hold->start > -1))
            SetLane(lane, index, 0, note->kind, SidesHeld(record, true), false);
    }
    return result;
}

// The last direction is 10 up, 11 down, 12 left, 13 right. A move must change
// it, and simultaneous moves are tried in an order that depends on it.
// FUNCTION: GC471 0x005d3c60
bool Judge::UpdateScratch(unsigned lane, int index, unsigned side, int now)
{
    bool result = false;
    MarkState* record = StateAt(lane, index, 0);
    Note* note = NoteAt(lane, index);
    if (record && note && IsAuto() != true && record->IsDone() != true && side < record->sides.size()) {
        Hold* hold = &record->sides[side];
        if (hold->IsDone() != true) {
            int theLeftButton = (side ? 5 : 0) + 2;
            int rightButton = (side ? 5 : 0) + 3;
            int newUpButton = side ? 5 : 0;
            int downButton = (side ? 5 : 0) + 1;
            bool left = input->IsPressed(player, theLeftButton, frame);
            bool right = input->IsPressed(player, rightButton, frame);
            bool upData = input->IsPressed(player, newUpButton, frame);
            bool downNo = input->IsPressed(player, downButton, frame);
            if (hold->start == -1) {
                if (IsTooLate(hold, lane, index, now, (int)note->late) != true) {
                    std::vector<Side> sides;
                    ButtonSides(theLeftButton, sides);
                    if (IsBusy(sides, false, true, lane, false, true) != true &&
                        (left == true || right == true || upData == true || downNo == true)) {
                        hold->Press(now);
                        if (now >= note->earlyStart && now < note->early)
                            hold->Miss(now);
                        else if (left == true)
                            hold->work[0] = 12;
                        else if (right == true)
                            hold->work[0] = 13;
                        else if (upData == true)
                            hold->work[0] = 10;
                        else if (downNo == true)
                            hold->work[0] = 11;
                    }
                }
            } else {
                if (now > note->lateEnd || now - hold->last > Config()->scratchSafe) {
                    hold->grade = GradeSustain(note, (float)hold->start, (float)hold->last);
                    hold->finish = now;
                } else {
                    int move = -1;
                    switch (hold->work[0]) {
                    case 12:
                        if (upData)
                            move = 10;
                        else if (right)
                            move = 13;
                        else if (downNo)
                            move = 11;
                        break;
                    case 13:
                        if (downNo)
                            move = 11;
                        else if (left)
                            move = 12;
                        else if (upData)
                            move = 10;
                        break;
                    case 10:
                        if (right)
                            move = 13;
                        else if (downNo)
                            move = 11;
                        else if (left)
                            move = 12;
                        break;
                    case 11:
                        if (left)
                            move = 12;
                        else if (upData)
                            move = 10;
                        else if (right)
                            move = 13;
                        break;
                    }
                    if (move != -1) {
                        hold->last = now;
                        hold->work[0] = move;
                    }
                }
                if (hold->IsDone() != true)
                    CloseHold(note, hold, now, (int)(note->lateEnd - note->early));
                if (hold->IsDone() == true && hold->grade != 0)
                    result = true;
            }
        }
        if (result == true || (hold->IsDone() != true && hold->start > -1))
            SetLane(lane, index, 0, note->kind, SidesHeld(record, true), false);
    }
    return result;
}

// FUNCTION: GC471 0x005d41b0
bool Judge::UpdateHold(unsigned lane, int index, unsigned side, int now)
{
    bool result = false;
    MarkState* record = StateAt(lane, index, 0);
    Note* note = NoteAt(lane, index);
    if (record && note && IsAuto() != true && record->IsDone() != true && side < record->sides.size()) {
        Hold* hold = &record->sides[side];
        if (hold->IsDone() != true) {
            int button = (side ? 5 : 0) + 4;
            if (hold->start == -1) {
                if (IsTooLate(hold, lane, index, now, (int)note->late) != true) {
                    std::vector<Side> sides;
                    ButtonSides(button, sides);
                    if (IsBusy(sides, true, false, lane, false, true) != true &&
                        input->IsPressed(player, button, frame) == true) {
                        hold->Press(now);
                        hold->work[0] = Config()->holdSafeFrames;
                        if (now >= note->earlyStart && now < note->early)
                            hold->Miss(now);
                    }
                }
            } else {
                if (input->IsDown(player, button, frame) != true) {
                    if (hold->work[0] != 0) {
                        hold->work[0]--;
                    } else if (hold->start <= note->tail) {
                        hold->grade = GradeSustain(note, (float)hold->start, (float)now);
                        hold->finish = now;
                    }
                } else {
                    hold->work[0] = Config()->holdSafeFrames;
                }
                if (hold->IsDone() != true)
                    CloseHold(note, hold, now, (int)(note->lateEnd - note->early));
                if (hold->IsDone() == true && hold->grade != 0)
                    result = true;
            }
        }
        if (result == true || (hold->IsDone() != true && hold->start > -1))
            SetLane(lane, index, 0, note->kind, SidesHeld(record, true), false);
    }
    return result;
}

// FUNCTION: GC471 0x005d4510
void Judge::Setup(std::vector<Note*> notes, std::vector<int> counts, InputSet* source)
{
    if (source) {
        shields = 0;
        breaks = 0;
        fullShot = false;
        fullShotToo = false;
        strict = false;
        switch (Options()->itemMode) {
        case 1:
            shields = 10;
            break;
        case 3:
            fullShot = true;
            break;
        case 9:
        case 13:
            strict = true;
            break;
        case 11:
            shields = 20;
            break;
        case 18:
            fullShotToo = true;
            break;
        case 20:
            breaks = 10;
            break;
        }
        input = source;
        frameLength = 1000.0f / 60.0f;
        feedback = 0;
        feedbackTime = -1;
        feedbackAngle = 0;
        feedbackAdlib = false;
        lanes.clear();
        lanes.resize(notes.size());
        for (unsigned i = 0; i < notes.size(); i++) {
            int count = counts[i];
            lanes[i].reserve(count);
            for (int j = 0; j < count; j++)
                lanes[i].push_back(notes[i][j]);
        }
        unsigned size = lanes.size();
        current.clear();
        current.resize(size, 0);
        sideHits.clear();
        sideHits.resize(2, 0);
        sideFreeTaps.clear();
        sideFreeTaps.resize(2, 0);
        pending.clear();
        pending.resize(2);
        for (unsigned i = 0; i < pending.size(); i++)
            pending[i].resize(size, 0);
        hitIndex.clear();
        hitIndex.resize(size, -1);
        hitChild.clear();
        hitChild.resize(size, -1);
        hits.clear();
        hits.resize(size, false);
        muted.clear();
        muted.resize(size, true);
        laneKind.clear();
        laneKind.resize(size, MARK_NONE);
        laneSides.clear();
        laneSides.resize(size, SIDE_NONE);
        laneCount.clear();
        laneCount.resize(size, 0);
        laneIndex.clear();
        laneIndex.resize(size, -1);
        laneChild.clear();
        laneChild.resize(size, -1);
        DeleteStates();
        states.resize(size);
        for (unsigned i = 0; i < size; i++) {
            states[i].reserve(lanes[i].size());
            for (unsigned j = 0; j < lanes[i].size(); j++) {
                Note* note = &lanes[i][j];
                states[i].push_back(new std::vector<MarkState*>);
                if (IsMerry(note, false) == true) {
                    for (int k = 0; k < note->children; k++) {
                        MarkState* state = new MarkState;
                        state->Init();
                        state->Clear();
                        states[i][j]->push_back(state);
                    }
                } else {
                    MarkState* state = new MarkState;
                    state->Init();
                    state->Clear();
                    states[i][j]->push_back(state);
                }
            }
        }
        SetGreatFloor(Config()->greatFloor);
        ready = true;
    }
}

// FUNCTION: GC471 0x005d4b80
Judge::Judge(int player_, unsigned controllers_)
    : input(0), player(player_), controllers(controllers_), ready(false), automatic(false), autoAdlib(false),
      autoCool(false), autoMiss(false), hitFlag30(false), hitAdlib(false), offset(0), greatFloor(0), shields(0),
      breaks(0), fullShot(false), fullShotToo(false), strict(false)
{
#if !defined(_MSC_VER) || _MSC_VER >= 1600
    // Left unset by the original until the first update.
    frameLength = 0;
    frame = feedback = feedbackTime = feedbackAngle = 0;
    feedbackAdlib = freeTap = freeTapSide[0] = freeTapSide[1] = false;
#endif
    if (player_ == Options()->localPlayer)
        gShowJudge = Test()->showJudge != 0 ? true : false;
    if (controllers > 2)
        controllers = 2;
    if (controllers < 1)
        controllers = 1;
    if (Options()->controllers == 2)
        controllers = 2;
    gMissOnWrongFlick = Test()->missOnWrongFlick == 1 ? true : false;
    gFreeTapDelay = Config()->freeTapDelay;
    gFreeTapAfterMiss = Config()->freeTapAfterMiss == 1 ? true : false;
}

// List each lane's next open note, earliest first. A lane whose note starts
// after the first lane's note has closed is dropped.
// FUNCTION: GC471 0x005d4e70
void Judge::FindTargets(int side, std::vector<int>& order, std::vector<int>& children, int now)
{
    std::vector<Note*> curFound;
    std::vector<float> times;
    order.clear();
    order.reserve(lanes.size());
    children.resize(lanes.size(), 0);
    curFound.resize(lanes.size(), 0);
    times.resize(lanes.size(), 0.0f);
    for (unsigned lane = 0; lane < lanes.size(); lane++) {
        int& cursorId = side == -1 ? current[lane] : pending[side][lane];
        MarkState* status = StateAt(lane, cursorId, 0);
        NoteList& listNo = lanes[lane];
        if (status) {
            for (unsigned i = cursorId; i < listNo.size(); i++) {
                if (IsNone(&listNo[i], false) != true) {
                    status = StateAt(lane, i, 0);
                    curFound[lane] = &listNo[i];
                    times[lane] = listNo[i].time;
                    if (IsMerry(&listNo[i], false) == true) {
                        for (int jNo = 0; jNo < listNo[i].children; jNo++) {
                            MarkState* part = StateAt(lane, i, jNo);
                            if (part) {
                                bool done = side == -1 ? part->IsDone() : part->sides[side].IsDone();
                                if (done != true) {
                                    status = part;
                                    children[lane] = jNo;
                                    times[lane] += MerryOffset(&listNo[i], jNo);
                                    break;
                                }
                            }
                        }
                    }
                    {
                        bool done = side == -1 ? status->IsDone() : status->sides[side].IsDone();
                        if (done != true) {
                            order.push_back(lane);
                            cursorId = i;
                            break;
                        }
                    }
                }
            }
        }
    }
    for (unsigned i = 0; i < order.size(); i++) {
        int firstId = order[i];
        if (curFound[firstId] != 0) {
            for (unsigned jData = i + 1; jData < order.size(); jData++) {
                int second = order[jData];
                if (curFound[second] != 0) {
                    // The original indexes the order list by lane number here.
                    if (times[second] < times[firstId])
                        std::swap(order[firstId], order[second]);
                }
            }
        }
    }
    for (unsigned i = 0; i < order.size(); i++) {
        int firstId = order[i];
        if (curFound[firstId] != 0) {
            if (IsLong(curFound[firstId], false) == true) {
                for (unsigned jData = i + 1; jData < order.size(); jData++) {
                    int second = order[jData];
                    if (curFound[second] != 0) {
                        if (times[second] > curFound[firstId]->late) {
                            order.resize(jData);
                            break;
                        }
                    }
                }
            } else {
                for (unsigned jData = i + 1; jData < order.size(); jData++) {
                    int second = order[jData];
                    if (curFound[second] != 0) {
                        if (times[second] > times[firstId]) {
                            order.resize(jData);
                            break;
                        }
                    }
                }
            }
        }
    }
}

// FUNCTION: GC471 0x005d5470
bool Judge::SettleMark(unsigned lane, int index, int child, int now)
{
    bool result = false;
    Note* note = NoteAt(lane, index);
    if (note) {
        switch (note->kind) {
        case MARK_TAP:
        case MARK_SLIDE:
        case MARK_HOLD:
        case MARK_SCRATCH:
        case MARK_BEAT:
        case MARK_7:
        case MARK_8:
        case MARK_CRITICAL:
        case MARK_SLIDE_HOLD:
        case MARK_DUAL_HOLD:
            result = Settle(lane, index, 0, now, 0.0f);
            break;
        case MARK_MERRY: {
            float shift = MerryOffset(note, child);
            result = Settle(lane, index, child, now, shift);
            break;
        }
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d5540
bool Judge::UpdateDualHold(unsigned lane, int index, unsigned side, int now)
{
    bool result = UpdateHold(lane, index, side, now);
    MarkState* record = StateAt(lane, index, 0);
    Note* note = NoteAt(lane, index);
    if (record && note) {
        Hold* hold = &record->sides[side];
        if (hold->IsDone() != true) {
            for (unsigned i = 0; i < record->sides.size(); i++) {
                if (i != side && record->sides[i].IsDone() == true) {
                    if (hold->start > -1) {
                        hold->grade = GradeSustain(note, (float)hold->start, (float)now);
                        hold->finish = now;
                    } else {
                        hold->Miss(now);
                    }
                    break;
                }
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x005d5660
bool Judge::UpdateMerry(unsigned lane, int index, int child, unsigned side, int now)
{
    bool result = false;
    MarkState* record = StateAt(lane, index, 0);
    Note* note = NoteAt(lane, index);
    if (record && note) {
        float shift = MerryOffset(note, child);
        result = PressTap(lane, index, child, side, now, shift);
        if (result == true)
            SetLane(lane, index, child, note->kind, SidesHeld(record, false), true);
    }
    return result;
}

// FUNCTION: GC471 0x005d5720
bool Judge::UpdateMark(unsigned lane, int index, int child, unsigned side, int now)
{
    bool result = false;
    Note* note = NoteAt(lane, index);
    if (note) {
        switch (note->kind) {
        case MARK_TAP:
        case MARK_7:
        case MARK_8:
            result = UpdateTap(lane, index, side, now);
            break;
        case MARK_SLIDE:
            result = UpdateSlide(lane, index, side, now);
            break;
        case MARK_HOLD:
            result = UpdateHold(lane, index, side, now);
            break;
        case MARK_SCRATCH:
            result = UpdateScratch(lane, index, side, now);
            break;
        case MARK_BEAT:
            result = UpdateBeat(lane, index, side, now);
            break;
        case MARK_MERRY:
            result = UpdateMerry(lane, index, child, side, now);
            break;
        case MARK_CRITICAL:
            result = UpdateCritical(lane, index, side, now);
            break;
        case MARK_SLIDE_HOLD:
            result = UpdateSlideHold(lane, index, side, now);
            break;
        case MARK_DUAL_HOLD:
            result = UpdateDualHold(lane, index, side, now);
            break;
        }
    }
    return result;
}

// Decide whether this lane's hit audio is audible now.
// FUNCTION: GC471 0x005d58d0
void Judge::GateShot(unsigned lane, NoteList& list, int now)
{
    bool& open = muted[lane];
    if (fullShot == true || fullShotToo == true) {
        open = false;
    } else {
        open = true;
        int cursor = current[lane];
        int curPrevious = -1;
        int next = -1;
        MarkState* curState = StateAt(lane, cursor, 0);
        if (curState) {
            if (curState->IsDone() == true) {
                curPrevious = cursor;
                next = NextNote(list, cursor);
            } else {
                if (Controllers() > 1 && IsDual(&list[cursor], false) != true && curState->HasHit() == true) {
                    curPrevious = cursor;
                    next = NextNote(list, cursor);
                }
                if (curPrevious == -1) {
                    if (cursor == 0) {
                        open = false;
                        UpdateShot(&open, lane, cursor, list, now);
                        return;
                    }
                    curPrevious = PreviousNote(list, cursor);
                    next = cursor;
                }
            }
            float closes = list[curPrevious].lateEnd;
            while (IsAdlib(&list[curPrevious]) == true && list[curPrevious].adlib != 1) {
                int before = PreviousNote(list, curPrevious);
                if (before == curPrevious)
                    break;
                curPrevious = before;
            }
            while (IsAdlib(&list[next]) == true && list[next].adlib != 1) {
                int after = NextNote(list, next);
                if (after == next)
                    break;
                next = after;
            }
            curState = StateAt(lane, curPrevious, 0);
            if (curState) {
                float opens = list[next].early;
                int theGrade = curState->grade;
                bool complete = true;
                if (IsMerry(&list[curPrevious], false) == true) {
                    for (int i = 0; i < list[curPrevious].children; i++) {
                        curState = StateAt(lane, curPrevious, i);
                        if (curState) {
                            float shift = MerryOffset(&list[curPrevious], i);
                            if (curState->IsDone() == true) {
                                closes = list[curPrevious].lateEnd + shift;
                                theGrade = curState->grade;
                            } else {
                                complete = false;
                                if (Controllers() > 1 && curState->HasHit() == true) {
                                    closes = list[curPrevious].lateEnd + shift;
                                    theGrade = RESULT_GOOD;
                                    complete = true;
                                }
                                if (complete != true) {
                                    opens = list[curPrevious].early + shift;
                                    break;
                                }
                            }
                        }
                    }
                } else if (curState->IsDone() != true) {
                    if (Controllers() > 1 && IsDual(&list[cursor], false) != true && curState->HasHit() == true)
                        theGrade = RESULT_GOOD;
                }
                if (theGrade == 0 && (IsAdlib(&list[curPrevious]) != true || list[curPrevious].adlib != 1)) {
                    if (now >= opens) {
                        if (IsAdlib(&list[next]) == true && list[next].adlib == 1)
                            open = false;
                        else
                            open = true;
                    } else {
                        open = true;
                    }
                } else {
                    if (now < closes || (curPrevious == next && complete == true))
                        open = false;
                    else if (IsAdlib(&list[next]) == true)
                        open = false;
                    else if (now < list[next].lateEnd)
                        open = false;
                }
            }
            if (curPrevious != next)
                UpdateShot(&open, lane, next, list, now);
        }
    }
}

// One 60 Hz step. The on-screen judge display at the end is left out.
// FUNCTION: GC471 0x005d68e0
void Judge::Update(int now, int frame_)
{
    if (IsReady() == true) {
        hitFlag30 = false;
        hitAdlib = false;
        freeTap = false;
        freeTapSide[0] = false;
        freeTapSide[1] = false;
        for (unsigned i = 0; i < hits.size(); i++)
            hits[i] = false;
        for (unsigned i = 0; i < muted.size(); i++)
            muted[i] = true;
        int shift = input->Offset(player);
        now += shift;
        offset = shift;
        frame = frame_;
        if (now >= 0) {
            std::vector<int> order;
            std::vector<int> children;
            std::vector<int> unused;
            for (unsigned side = 0; side < pending.size(); side++) {
                FindTargets(side, order, children, now);
                unsigned count = order.size();
                int at = 0;
                int step = 1;
                if (side & 1) {
                    at = count - 1;
                    step = -1;
                }
                for (unsigned i = 0; i < count; i++) {
                    int lane = order[at];
                    at += step;
                    int& cursor = pending[side][lane];
                    int child = children[lane];
                    MarkState* state = StateAt(lane, cursor, child);
                    Note* note = NoteAt(lane, cursor);
                    if (state && note && now > note->earlyStart && state->sides[side].IsDone() != true) {
                        if (UpdateMark(lane, cursor, child, side, now) == true) {
                            sideHits[side]++;
                            if (controllers > 1) {
                                NoteFlags(note);
                                if (state->sides[side].IsDone() == true)
                                    PlaceEffect(lane, state);
                            }
                            break;
                        }
                    }
                }
            }
            FindTargets(-1, order, children, now);
            std::deque<bool> finished;
            std::deque<bool> accepted;
            finished.resize(lanes.size(), false);
            accepted.resize(lanes.size(), false);
            if (controllers > 1 && order.size() > 1) {
                for (unsigned i = 0; i < order.size(); i++) {
                    int lane = order[i];
                    MarkState* state = StateAt(lane, current[lane], 0);
                    if (state)
                        state->SetChained();
                }
            }
            for (unsigned i = 0; i < order.size(); i++) {
                int lane = order[i];
                int& cursor = current[lane];
                int child = children[lane];
                MarkState* state = StateAt(lane, cursor, child);
                Note* note = NoteAt(lane, cursor);
                if (state && note && now > note->earlyStart && state->IsDone() != true) {
                    accepted[lane] = SettleMark(lane, cursor, child, now);
                    if (state->IsDone() == true)
                        finished[lane] = true;
                }
            }
            // Slides that share a time stand or fall together.
            if (order.size() > 1) {
                for (unsigned i = 0; i < order.size(); i++) {
                    int lane = order[i];
                    MarkState* state = StateAt(lane, current[lane], 0);
                    Note* note = NoteAt(lane, current[lane]);
                    if (state && note) {
                        float shift = MerryOffset(note, children[lane]);
                        for (unsigned j = i + 1; j < order.size(); j++) {
                            int other = order[j];
                            MarkState* otherState = StateAt(other, current[other], 0);
                            Note* otherNote = NoteAt(other, current[other]);
                            if (otherState && otherNote) {
                                float otherShift = MerryOffset(otherNote, children[other]);
                                if (note->time + shift == otherNote->time + otherShift &&
                                    ((note->kind == MARK_SLIDE && otherNote->kind == MARK_SLIDE) ||
                                     (note->kind == MARK_SLIDE_HOLD && otherNote->kind == MARK_SLIDE_HOLD))) {
                                    if (state->IsDone() == true && otherState->IsDone() == true) {
                                        if (state->grade == 0 || otherState->grade == 0) {
                                            if (state->IsSpent() == false && breaks > 0) {
                                                state->SetSpent();
                                                breaks--;
                                            }
                                            if (otherState->IsSpent() == false && breaks > 0) {
                                                otherState->SetSpent();
                                                breaks--;
                                            }
                                            state->grade = 0;
                                            otherState->grade = 0;
                                            accepted[lane] = false;
                                            accepted[other] = false;
                                            for (unsigned k = 0; k < 2; k++) {
                                                MarkState* one = k == 0 ? state : otherState;
                                                for (unsigned m = 0; m < one->sides.size(); m++)
                                                    one->sides[m].Miss(now);
                                            }
                                        }
                                    } else {
                                        state->grade = 0;
                                        otherState->grade = 0;
                                        state->finish = -1;
                                        otherState->finish = -1;
                                        finished[lane] = false;
                                        finished[other] = false;
                                        accepted[lane] = false;
                                        accepted[other] = false;
                                    }
                                }
                            }
                        }
                    }
                }
            }
            bool onlyAdlibs = true;
            for (unsigned i = 0; i < order.size(); i++) {
                int lane = order[i];
                int& cursor = current[lane];
                int child = children[lane];
                MarkState* state = StateAt(lane, cursor, child);
                NoteList& list = lanes[lane];
                if (state && cursor < (int)list.size() && now > list[cursor].earlyStart) {
                    if (accepted[lane] == true && controllers == 1)
                        NoteFlags(&list[cursor]);
                    if (finished[lane] == true) {
                        hitIndex[lane] = cursor;
                        if (IsMerry(&list[cursor], false) != true)
                            hitChild[lane] = 0;
                        PlaceEffect(lane, state);
                        CountHit(state, &list[cursor]);
                        int result = state->grade;
                        if (Controllers() > 1) {
                            result = 5;
                            for (unsigned k = 0; k < state->sides.size(); k++) {
                                if (state->sides[k].grade != RESULT_GREAT) {
                                    result = state->grade;
                                    break;
                                }
                            }
                        }
                        SetFeedback(result, state->finish, IsAdlib(&list[cursor]));
                    }
                    if (IsAdlib(&list[cursor]) != true)
                        onlyAdlibs = false;
                }
            }
            if (onlyAdlibs == true)
                UpdateFreeTap(now);
            for (unsigned lane = 0; lane < lanes.size(); lane++) {
                int& cursor = current[lane];
                int child = children[lane];
                MarkState* state = StateAt(lane, cursor, child);
                NoteList& list = lanes[lane];
                if (state && laneKind[lane] != MARK_NONE &&
                    (laneIndex[lane] != cursor || laneChild[lane] != child ||
                     (cursor == (int)list.size() - 1 && state->IsDone() == true))) {
                    laneKind[lane] = MARK_NONE;
                    laneSides[lane] = SIDE_NONE;
                    laneCount[lane] = 0;
                }
                GateShot(lane, list, now);
            }
        }
    }
}

// FUNCTION: GC471 0x005d2440
bool Judge::EffectPlace(unsigned lane, unsigned index, unsigned child, Vec3& place)
{
    if (IsReady() == true) {
        MarkState* state = StateAt(lane, index, child);
        if (state != NULL) {
            place = *(Vec3*)state->position;
            return true;
        }
    }
    place.Place(0.0f, 0.0f, 0.0f);
    return false;
}

// FUNCTION: GC471 0x005d28c0
void Judge::KindsUsed(std::vector<MarkKind>& kinds, bool* pairs)
{
    kinds.clear();
    *pairs = false;
    if (IsReady() == true) {
        std::deque<bool> seen;
        seen.resize(16, false);
        for (unsigned i = 0; i < lanes.size(); i++) {
            NoteList& list = lanes[i];
            for (unsigned j = 0; j < list.size(); j++) {
                MarkKind kind = list[j].kind;
                if (kind < 16) {
                    if (seen[kind] != true) {
                        kinds.push_back(kind);
                        seen[kind] = true;
                    }
                    if (i > 0 && kind == 2)
                        *pairs = true;
                }
            }
        }
    }
}
