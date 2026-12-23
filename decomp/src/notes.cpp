// Note classification and small direction helpers.
#include "judge.h"
#include <cmath>
#include <math.h>

// FUNCTION: GC471 0x005e8b60
bool HasFlag30(const Note* note)
{
    return note->flag30 == true;
}

// FUNCTION: GC471 0x005e8b80
bool IsAdlib(const Note* note)
{
    return note->adlib != 0;
}

// FUNCTION: GC471 0x005e8ba0
bool IsDual(const Note* note, bool original)
{
    int kind = original == true ? note->originalKind : note->kind;
    return kind == MARK_CRITICAL || kind == MARK_DUAL_HOLD;
}

// FUNCTION: GC471 0x005e8bf0
bool IsLongKind(int kind)
{
    return kind == MARK_HOLD || kind == MARK_SCRATCH || kind == MARK_BEAT || kind == MARK_SLIDE_HOLD ||
           kind == MARK_DUAL_HOLD;
}

// FUNCTION: GC471 0x005e8c30
bool IsMerry(const Note* note, bool original)
{
    int kind = original == true ? note->originalKind : note->kind;
    return kind == MARK_MERRY;
}

// FUNCTION: GC471 0x005e8c70
bool IsNone(const Note* note, bool original)
{
    int kind = original == true ? note->originalKind : note->kind;
    return kind == MARK_NONE;
}

// FUNCTION: GC471 0x005e8f30
bool IsLong(const Note* note, bool original)
{
    int kind = original == true ? note->originalKind : note->kind;
    return IsLongKind(kind);
}

// FUNCTION: GC471 0x005ef5b0
float MerryOffset(const Note* note, unsigned child)
{
    float offset = 0.0f;
    if (IsMerry(note, false) == true && child > 0) {
        StageData* stage = Stages()->Current();
        if (stage) {
            int index = stage->TempoIndex((int)note->time);
            int tempoNo = stage->tempos[index];
            float curBeat = 60000.0f / tempoNo;
            offset = child * note->spacing * curBeat;
        }
    }
    return offset;
}

/** The eight directions around the stick as digits of the number pad, against the clock. */
// GLOBAL: GC471 0x006f4b54
static const int kCircle[8] = {1, 2, 3, 6, 9, 8, 7, 4};

// FUNCTION: GC471 0x0062d7a0
int PreviousDirection(int direction)
{
    int result = 5;
    for (int i = 0; i < 8; i++) {
        if (direction == kCircle[i]) {
            result = kCircle[i > 0 ? i - 1 : 7];
            break;
        }
    }
    return result;
}

// FUNCTION: GC471 0x0062d810
int NextDirection(int direction)
{
    int result = 5;
    for (int i = 0; i < 8; i++) {
        if (direction == kCircle[i]) {
            int next = (i + 1) % 8;
            result = kCircle[next];
            break;
        }
    }
    return result;
}

/** A part of the circle that counts as one direction. */
struct Sector {
    float from,                    ///< First angle in degrees, clockwise from up. Belongs to the sector.
        to;                        ///< Angle where it ends. Belongs to the next one.
    float direction;               ///< Digit of the number pad.
};
/** The eight directions, 45 degrees each. Up is there twice, at the beginning and at the end of the circle. */
// GLOBAL: GC471 0x006f4ae8
static const Sector kSectors[9] = {
    {-22.5f, 22.5f, 8.0f},   {22.5f, 67.5f, 9.0f},   {67.5f, 112.5f, 6.0f},  {112.5f, 157.5f, 3.0f}, {157.5f, 202.5f, 2.0f},
    {202.5f, 247.5f, 1.0f},  {247.5f, 292.5f, 4.0f}, {292.5f, 337.5f, 7.0f}, {337.5f, 382.5f, 8.0f},
};

// FUNCTION: GC471 0x0062e1d0
int DirectionFromAngle(float angle)
{
    int result = 5;
    if (angle >= 0)
        angle = fmod(angle, 360.0f);
    else
        angle = 360.0f - fmod(-angle, 360.0f);
    for (int i = 0; i < 9; i++) {
        if (angle >= kSectors[i].from && angle < kSectors[i].to) {
            result = (int)kSectors[i].direction;
            break;
        }
    }
    return result;
}

// FUNCTION: GC471 0x0062e4f0
void SplitSide(Side side, std::vector<Side>& sides)
{
    sides.clear();
    if (side >= 0 && side < 2) {
        sides.push_back(side);
    } else if (side >= 2 && side < 4) {
        for (int i = 0; i < 2; i++)
            sides.push_back((Side)i);
    }
}

// FUNCTION: GC471 0x0062e560
void ButtonSides(int button, std::vector<Side>& sides)
{
    sides.clear();
    if (button >= 0 && button < 10) {
        Side side = button < 5 ? SIDE_LEFT : SIDE_RIGHT;
        sides.push_back(side);
    } else if (button >= 10 && button < 20) {
        for (int i = 0; i < 2; i++)
            sides.push_back((Side)i);
    }
}
