// Small methods of the judging data. Several share one compiled body in the
// original because the linker folds identical functions.
#include "judge.h"
#include "score.h"

// FUNCTION: GC471 0x0043c820
void Hold::Miss(int time)
{
    grade = 0;
    finish = time;
}

// FUNCTION: GC471 0x0043c840
void Hold::Press(int time)
{
    start = time;
    last = time;
}

// FUNCTION: GC471 0x0043c860
bool Hold::IsDone()
{
    return finish > -1 ? true : false;
}

// FOLDED: GC471 0x0043c820
void MarkState::Miss(int time)
{
    grade = 0;
    finish = time;
}

// FOLDED: GC471 0x0043c860
bool MarkState::IsDone()
{
    return finish > -1;
}

// FUNCTION: GC471 0x0043c7d0
void Hold::Clear()
{
    finish = -1;
    grade = 0;
    start = -1;
    last = -1;
    work.clear();
    work.resize(2, 0);
}

// FUNCTION: GC471 0x0043c770 ??0Hold@@QAE@XZ
Hold::Hold()
{
    Clear();
}

// FUNCTION: GC471 0x0043c880
MarkState::MarkState()
{
    Init();
}

// FUNCTION: GC471 0x0043c8e0
void MarkState::Init()
{
    Clear();
}

// The original also leaves `resolved` unset here.
// FUNCTION: GC471 0x0043c900
void MarkState::Clear()
{
    sides.clear();
    sides.resize(2);
    finish = -1;
    grade = 0;
    placed = false;
    ((Vec3*)position)->Place(0.0f, 0.0f, 0.0f);
    chained = false;
    saved = false;
    spent = false;
#if !defined(_MSC_VER) || _MSC_VER >= 1600
    resolved = false;
#endif
    firstHit = -1;
}

// FUNCTION: GC471 0x0043c980
bool MarkState::IsSaved()
{
    return saved;
}

// FUNCTION: GC471 0x0043c9a0
bool MarkState::IsSpent()
{
    return spent;
}

// FUNCTION: GC471 0x0043c9c0
bool MarkState::IsResolved()
{
    return resolved;
}

// FUNCTION: GC471 0x0043c9e0
bool MarkState::HasHit()
{
    return firstHit != -1;
}

// FUNCTION: GC471 0x0043ca00
void MarkState::SetChained()
{
    chained = true;
}

// FUNCTION: GC471 0x0043ca20
void MarkState::SetSaved()
{
    saved = true;
}

// FUNCTION: GC471 0x0043ca40
void MarkState::SetSpent()
{
    spent = true;
}

// FUNCTION: GC471 0x0043ca60
void MarkState::SetResolved()
{
    resolved = true;
}

// FUNCTION: GC471 0x0043ca80
void MarkState::SetFirstHit(int time)
{
    if (firstHit == -1 || time < firstHit)
        firstHit = time;
}

// FUNCTION: GC471 0x0043cab0
bool Judge::IsReady()
{
    return ready;
}

// FUNCTION: GC471 0x0043cad0
bool Judge::IsAuto()
{
    return automatic;
}

// FUNCTION: GC471 0x0043caf0
bool Judge::AutoAdlib()
{
    return autoAdlib;
}

// FUNCTION: GC471 0x0043cb10
void Judge::ClearAutoCool()
{
    autoCool = false;
}

// FUNCTION: GC471 0x0043cb30
bool Judge::AutoCool()
{
    return autoCool;
}

// FUNCTION: GC471 0x0043cb50
void Judge::ClearAutoMiss()
{
    autoMiss = false;
}

// FUNCTION: GC471 0x0042a2e0
bool Judge::AutoMiss()
{
    return autoMiss;
}

// FUNCTION: GC471 0x0043cb70
void Judge::SetGreatFloor(unsigned milliseconds)
{
    greatFloor = milliseconds;
}

// FUNCTION: GC471 0x0043cb90
MarkState* Judge::StateAt(unsigned lane, unsigned index, unsigned child)
{
    MarkState* result = 0;
    if (lane < states.size() && index < states[lane].size() && states[lane][index] != 0 &&
        child < states[lane][index]->size())
        result = states[lane][index]->at(child);
    return result;
}

// FUNCTION: GC471 0x0043cc50
Note* Judge::NoteAt(unsigned lane, unsigned index)
{
    Note* result = 0;
    if (lane < lanes.size() && index < lanes[lane].size())
        result = &lanes[lane][index];
    return result;
}

// FUNCTION: GC471 0x0043b800
unsigned Judge::Controllers()
{
    return controllers;
}

// FUNCTION: GC471 0x00441090
int Judge::Offset()
{
    return offset;
}

// FUNCTION: GC471 0x0040b800
LaneList& Judge::Lanes()
{
    return lanes;
}

// FUNCTION: GC471 0x00445110
bool ScoreState::IsReady()
{
    return ready;
}

// FUNCTION: GC471 0x0043ccb0
float ScoreState::Gauge()
{
    return gauge;
}

// FUNCTION: GC471 0x00437de0
void Judge::SetAuto()
{
    automatic = true;
}

// FUNCTION: GC471 0x0043bd60
void Judge::ClearAuto()
{
    automatic = false;
}

// FUNCTION: GC471 0x00437e60
int Judge::FreeTaps(int side)
{
    int count = 0;
    if (side >= 0 && (unsigned)side < 2)
        count = sideFreeTaps[side];
    return count;
}

// FUNCTION: GC471 0x00437e20
int Judge::SideHits(int side)
{
    int count = 0;
    if (side >= 0 && (unsigned)side < 2)
        count = sideHits[side];
    return count;
}

// FUNCTION: GC471 0x00437fc0
void ScoreState::SetBase(float points)
{
    base = points;
}

// FUNCTION: GC471 0x00437fe0
void ScoreState::SetChainBonus(float points)
{
    chainBonus = points;
}

// FUNCTION: GC471 0x004380a0
void ScoreState::SetPlace(int newPlace)
{
    place = newPlace;
}

// FUNCTION: GC471 0x00438000
unsigned ScoreState::AllChain()
{
    return maxChain;
}

// FUNCTION: GC471 0x00438020
unsigned ScoreState::MaxChain()
{
    return best;
}

// FUNCTION: GC471 0x0044e600
unsigned ScoreState::AdlibTotal()
{
    return adlibTotal;
}

// FUNCTION: GC471 0x0044e660
unsigned ScoreState::AdlibHits()
{
    return adlibHit;
}

// FUNCTION: GC471 0x00421cd0
int ScoreState::Misses()
{
    return counts[0];
}

// FUNCTION: GC471 0x00438060
void ScoreState::SetMisses(int count)
{
    counts[0] = count;
}
