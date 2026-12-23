/**
 * @file
 * CabinetLights, the lamps of the cabinet. Our program has none and does not use this file.
 *
 * The lamps of a booster, counted from #LAMPS_LEFT or #LAMPS_RIGHT:
 *
 * | Number | Lamp |
 * |---|---|
 * | 0 | In the big button. White, all others have colors |
 * | 1 to 8 | Around the button, the innermost ring |
 * | 9 to 40 | 8 rows of 4 that run outwards. The same place in all rows makes one of the rings 1 to 4 |
 */
#include <math.h>
#include <string.h>
#include <windows.h>
#include "voice.h"
#include "game.h"
#include "judge.h"
#include "input.h"
#include "stage.h"

/** Numbers of the lamps, as indexes of CabinetLights::lamps. Each is the first of a group. */
enum {
    LAMPS_LEFT = 0,                ///< The 41 lamps of the left booster, see the top of this file.
    LAMPS_RIGHT = 41,              ///< The 41 lamps of the right booster.
    LAMPS_BESIDE = 82,             ///< 12 lamps beside the screen.
    LAMPS_ABOVE = 94,              ///< 12 lamps above it.
    LAMPS_BELOW = 106,             ///< 12 lamps below it.
    LAMP_COUNT = 118,              ///< Number of lamps.
};
/** A mode of CLedDevice. */
enum {
    LAMP_FREE = 5                  ///< No animation runs, so the lamp shows what is set in each frame.
};
/** The rings of lamps on a booster. */
enum {
    RING_COUNT = 5,                ///< Rings of a booster.
    RING_LAMPS = 8                 ///< Lamps of a ring.
};

/** Length of a frame in ms. */
// GLOBAL: GC471 0x006f4604
static const float LIGHT_FRAME_MS = 16.666666f;
/** How much later than the ring inside it a ring lights up after a hit, in ms. */
// GLOBAL: GC471 0x006f4608
static const float RING_TIME = 20.0f;
/** How long each picture of HOLD_LEVELS is shown, in ms. */
// GLOBAL: GC471 0x006f460c
static const float HOLD_TIME = 100.0f;
/** Lamps of a booster during a hold: brightness in 3 pictures of 5 rings of 8 lamps. Rings that run outwards. */
// GLOBAL: GC471 0x006f4610
static const unsigned char HOLD_LEVELS[3][RING_COUNT][RING_LAMPS] = {
    {
        { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
        { 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20 },
        { 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40 },
        { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
        { 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20 },
    },
    {
        { 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40 },
        { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
        { 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20 },
        { 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40 },
        { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
    },
    {
        { 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20 },
        { 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40 },
        { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
        { 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20 },
        { 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40 },
    },
};
/** How long each picture of BEAT_LEVELS is shown, in ms. */
// GLOBAL: GC471 0x006f4688
static const float BEAT_TIME = 100.0f;
/** How long each picture of SCRATCH_LEVELS is shown, in ms. */
// GLOBAL: GC471 0x006f468c
static const float SCRATCH_TIME = 100.0f;
/** Lamps of a booster during a beat note: 2 pictures as in HOLD_LEVELS. The bright lamps change places. */
// GLOBAL: GC471 0x006f4690
static const unsigned char BEAT_LEVELS[2][RING_COUNT][RING_LAMPS] = {
    {
        { 0xFF, 0xFF, 0x40, 0x40, 0xFF, 0xFF, 0x40, 0x40 },
        { 0xFF, 0x40, 0xFF, 0x40, 0xFF, 0x40, 0xFF, 0x40 },
        { 0x40, 0xFF, 0x40, 0xFF, 0x40, 0xFF, 0x40, 0xFF },
        { 0xFF, 0x40, 0xFF, 0x40, 0xFF, 0x40, 0xFF, 0x40 },
        { 0x40, 0xFF, 0x40, 0xFF, 0x40, 0xFF, 0x40, 0xFF },
    },
    {
        { 0x40, 0x40, 0xFF, 0xFF, 0x40, 0x40, 0xFF, 0xFF },
        { 0x40, 0xFF, 0x40, 0xFF, 0x40, 0xFF, 0x40, 0xFF },
        { 0xFF, 0x40, 0xFF, 0x40, 0xFF, 0x40, 0xFF, 0x40 },
        { 0x40, 0xFF, 0x40, 0xFF, 0x40, 0xFF, 0x40, 0xFF },
        { 0xFF, 0x40, 0xFF, 0x40, 0xFF, 0x40, 0xFF, 0x40 },
    },
};
/** Lamps of a booster during a scratch: 4 pictures as in HOLD_LEVELS. A pattern that turns. */
// GLOBAL: GC471 0x006f46e0
static const unsigned char SCRATCH_LEVELS[4][RING_COUNT][RING_LAMPS] = {
    {
        { 0xFF, 0xFF, 0x80, 0x80, 0x40, 0x40, 0x20, 0x20 },
        { 0xFF, 0x80, 0x40, 0x20, 0xFF, 0x80, 0x40, 0x20 },
        { 0x80, 0xFF, 0x20, 0x40, 0x80, 0xFF, 0x20, 0x40 },
        { 0xFF, 0x80, 0x40, 0x20, 0xFF, 0x80, 0x40, 0x20 },
        { 0x80, 0xFF, 0x20, 0x40, 0x80, 0xFF, 0x20, 0x40 },
    },
    {
        { 0x80, 0x80, 0x40, 0x40, 0x20, 0x20, 0xFF, 0xFF },
        { 0x80, 0x40, 0x20, 0xFF, 0x80, 0x40, 0x20, 0xFF },
        { 0x40, 0x80, 0xFF, 0x20, 0x40, 0x80, 0xFF, 0x20 },
        { 0x80, 0x40, 0x20, 0xFF, 0x80, 0x40, 0x20, 0xFF },
        { 0x40, 0x80, 0xFF, 0x20, 0x40, 0x80, 0xFF, 0x20 },
    },
    {
        { 0x40, 0x40, 0x20, 0x20, 0xFF, 0xFF, 0x80, 0x80 },
        { 0x40, 0x20, 0xFF, 0x80, 0x40, 0x20, 0xFF, 0x80 },
        { 0x20, 0x40, 0x80, 0xFF, 0x20, 0x40, 0x80, 0xFF },
        { 0x40, 0x20, 0xFF, 0x80, 0x40, 0x20, 0xFF, 0x80 },
        { 0x20, 0x40, 0x80, 0xFF, 0x20, 0x40, 0x80, 0xFF },
    },
    {
        { 0x20, 0x20, 0xFF, 0xFF, 0x80, 0x80, 0x40, 0x40 },
        { 0x20, 0xFF, 0x80, 0x40, 0x20, 0xFF, 0x80, 0x40 },
        { 0xFF, 0x20, 0x40, 0x80, 0xFF, 0x20, 0x40, 0x80 },
        { 0x20, 0xFF, 0x80, 0x40, 0x20, 0xFF, 0x80, 0x40 },
        { 0xFF, 0x20, 0x40, 0x80, 0xFF, 0x20, 0x40, 0x80 },
    },
};
/**
 * The lamps around the button for each direction of a slide: first those on the arrow's side, then the others.
 *
 * By digit of the number pad. Numbers from 0 to 7 in the innermost ring, -1 ends a list.
 */
// GLOBAL: GC471 0x006f4780
static const int ARROW_LAMPS[10][2][4] = {
    { { -1, -1, -1, -1 }, { -1, -1, -1, -1 } }, { { 0, 1, -1, -1 }, { 2, 3, 6, 7 } }, { { 0, 1, 2, 3 }, { 4, 5, 6, 7 } },
    { { 2, 3, -1, -1 }, { 0, 1, 4, 5 } },       { { 6, 7, 0, 1 }, { 2, 3, 4, 5 } },   { { -1, -1, -1, -1 }, { -1, -1, -1, -1 } },
    { { 2, 3, 4, 5 }, { 6, 7, 0, 1 } },         { { 6, 7, -1, -1 }, { 0, 1, 4, 5 } }, { { 4, 5, 6, 7 }, { 0, 1, 2, 3 } },
    { { 4, 5, -1, -1 }, { 2, 3, 6, 7 } },
};
/** The two rows of 4 lamps beside the arrow, 0 to 7, by digit of the number pad. -1 for none. */
// GLOBAL: GC471 0x006f48c0
static const int ARROW_ROWS[10][2] = {
    { -1, -1 }, { 4, 5 }, { 3, 4 }, { 2, 3 }, { 5, 6 }, { -1, -1 }, { 1, 2 }, { 6, 7 }, { 7, 0 }, { 0, 1 },
};
/** How long the arrow of a slide is shown, in ms. */
// GLOBAL: GC471 0x006f4910
static const float ARROW_TIME = 300.0f;
/** How long a ring takes to go out after a hit, 100 ms. Never changed. */
// GLOBAL: GC471 0x007f2ba0
static float ringFade = RING_TIME * 5.0f;
/** Time between two steps of the wave beside an arrow, 75 ms. Never changed. */
// GLOBAL: GC471 0x007f2ba4
static float arrowStep = ARROW_TIME / 4.0f;

/**
 * Red of the color for CabinetLights::Idle(), 0 to 255.
 *
 * All three come from JudgeConfig::themeLight (`ThemeLEDColor` of `system.cfg`) when the lamps are made. 0 in the dump.
 */
// GLOBAL: GC471 0x007f244a
extern unsigned char idleRed;
/** Green, see idleRed. */
// GLOBAL: GC471 0x007f244b
extern unsigned char idleGreen;
/** Blue, see idleRed. */
// GLOBAL: GC471 0x007f2464
extern unsigned char idleBlue;

// Functions of classes that belong to other files.
/** The running song, reduced to what the lamps ask it. */
struct LightClock : StageSet {
    /**
     * The length of a beat in ms, CTuneGameManager::beat. The name is misleading: it is not the time in the song.
     *
     * ShowNotes() asks for it and does not use the answer.
     */
    // EXTERN: GC471 0x004121f0
    float SongTime();
};
/** A judge with the one function that only the lamps need. */
class LightJudge : public Judge {
public:
    /**
     * The controller of a booster, the reverse of Judge::ControllerSide().
     * @param side  0 left, 1 right.
     * @return 1 for the left booster, 0 for the right one, -1 for other numbers.
     * @callers CabinetLights::ShowNotes()
     */
    int ControllerOf(unsigned side);
};

#ifndef PORT_FILES
#endif
#if 0                              // library functions this file calls, for match.py
// EXTERN: GC471 0x004360c0
float fabs(float value);
// EXTERN: GC471 0x00505dab ??_M@YGXPAXIHP6EX0@Z@Z
void _stdcall eh_vector_destructor(...);
#endif

#ifndef PORT_FILES
/**
 * The library's power function for `float`.
 * @param base   The number.
 * @param power  The exponent.
 * @return `base` to the power of `power`.
 */
// EXTERN: GC471 0x004141f0
float pow(float base, float power);
#endif

/**
 * Deletes a lamp and clears the pointer to it.
 * @param[in,out] lamp  The pointer. May point to NULL.
 */
template <class T> void DeleteLamp(T** lamp)
{
    delete *lamp;
    *lamp = NULL;
}

/** The booster of each controller. The same table as in `judge.cpp`. */
// GLOBAL: GC471 0x006e7bc8 (as in judge.cpp)
static const int kControllerSide[2] = {1, 0};

// FUNCTION: GC471 0x005d0700
int LightJudge::ControllerOf(unsigned side)
{
    int found = -1;
    for (unsigned i = 0; i < 2; i++) {
        if (kControllerSide[i] == (int)side) {
            found = i;
        }
    }
    return found;
}

// FUNCTION: GC471 0x00412340
inline void CLedDevice::Wake()
{
    resting = false;
}

// FUNCTION: GC471 0x00412360
inline unsigned char CLedDevice::Level()
{
    return level;
}

// FUNCTION: GC471 0x00412380
inline LampColor* CLedDevice::Colors()
{
    return &colors;
}

// FUNCTION: GC471 0x004121f0
inline float LightClock::SongTime()
{
    return *(const float*)((const char*)this + 0x20);  // CTuneGameManager::beat
}

/** Brightness of a lamp that follows the beat, from CabinetLights::pulse: 32 between the beats to 127 on them. */
#define BEAT_LEVEL ((unsigned char)(min(255, pulse * 3 / 4 + 64) / 2))

// FUNCTION: GC471 0x0062a460
void CabinetLights::GetColor(unsigned char* outRed, unsigned char* outGreen, unsigned char* outBlue)
{
    *outRed = red;
    *outGreen = green;
    *outBlue = blue;
}

// FUNCTION: GC471 0x0062a490
void CabinetLights::Nothing()
{
}

// FUNCTION: GC471 0x0062a4a0
void CabinetLights::Pulse(unsigned number)
{
    if (number < LAMP_COUNT) {
        CLedDevice* lamp = lamps[number];
        if (lamp != NULL) {
            switch (lamp->Mode()) {
            case LAMP_FREE:
                lamp->SetColor(red, green, blue);
                unsigned char level = BEAT_LEVEL;
                lamp->SetLevel(level);
                break;
            }
        }
    }
}

// FUNCTION: GC471 0x0062a570
void CabinetLights::Beat()
{
    for (unsigned i = 0; i < 12; i++) {
        Pulse(i + LAMPS_BESIDE);
    }
    for (unsigned k = 0; k < 12; k++) {
        Pulse(k + LAMPS_ABOVE);
        Pulse(k + LAMPS_BELOW);
    }
}

// FUNCTION: GC471 0x0062a5e0
void CabinetLights::AllOff()
{
    for (int i = 0; i < LAMP_COUNT; i++) {
        CLedDevice* lamp = lamps[i];
        if (lamp != NULL) {
            lamp->Animate(0, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0);
        }
    }
}

// FUNCTION: GC471 0x0062a640
void CabinetLights::Animate(unsigned number, unsigned mode)
{
    if (number < LAMP_COUNT && mode < 7) {
        CLedDevice* lamp = lamps[number];
        if (lamp != NULL) {
            lamp->Animate(mode, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0);
        }
    }
}

// FUNCTION: GC471 0x0062a6a0
void CabinetLights::Set(unsigned number, unsigned char newRed, unsigned char newGreen, unsigned char newBlue, unsigned char level)
{
    if (number < LAMP_COUNT) {
        CLedDevice* lamp = lamps[number];
        if (lamp != NULL) {
            lamp->SetColor(newRed, newGreen, newBlue);
            lamp->SetLevel(level);
        }
    }
}

// FUNCTION: GC471 0x0062a700
void CabinetLights::Drop()
{
    for (unsigned i = 0; i < lamps.size(); i++) {
        if (lamps[i] != NULL) {
            lamps[i]->SetColor(0, 0, 0);
            lamps[i]->SetLevel(0);
            lamps[i]->Animate(0, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0);
            lamps[i]->Send();
        }
    }
    for (unsigned k = 0; k < lamps.size(); k++) {
        DeleteLamp(&lamps[k]);
    }
    ready = false;
}

// FUNCTION: GC471 0x0062a830
int CabinetLights::ShowArrow(Judge* judge, unsigned side, float time, LampColor* color, bool repeat)
{
    int countNo = 0;
    unsigned direction = judge->MarkDirection(lanes[side], notes[side]);
    bool repeated = false;
    if (repeat == true && time >= ARROW_TIME) {
        time = fmodf(time, ARROW_TIME);
        repeated = true;
    }
    if (time < ARROW_TIME && direction < 10) {
        unsigned char level = 255 - (unsigned char)(255.0f * time / ARROW_TIME);
        for (unsigned i = 0; i < 2; i++) {
            unsigned char part = i == 0 ? level : level / (i * 2);
            if (part) {
                for (unsigned kNo = 0; kNo < 4; kNo++) {
                    int number = ARROW_LAMPS[direction][i][kNo];
                    if (number == -1) {
                        break;
                    }
                    number = (side != 0 ? LAMPS_RIGHT + 1 : LAMPS_LEFT + 1) + number;
                    CLedDevice* lamp = lamps[number];
                    if (lamp != NULL) {
                        lamp->SetColor((*color)[0], (*color)[1], (*color)[2]);
                        lamp->SetLevel(part);
                        countNo++;
                    }
                }
            }
        }
    }
    if (direction < 10) {
        unsigned char levelsData[4] = {};
        unsigned step = (unsigned)(time / arrowStep);
        unsigned char curLevel = 255 - (unsigned char)(255.0f * time / ARROW_TIME);
        for (unsigned i = 0; i < 4; i++) {
            int place = step - i;
            while (place < 0) {
                place += 4;
            }
            if ((unsigned)place < 4) {
                levelsData[place] = i == 0 ? curLevel : (unsigned char)(curLevel / pow(2.0f, (float)i));
            }
            if (repeated != true && i == step) {
                break;
            }
        }
        for (unsigned kNo = 0; kNo < 2; kNo++) {
            unsigned row = ARROW_ROWS[direction][kNo];
            if (row != -1) {
                for (unsigned i = 0; i < 4; i++) {
                    if (levelsData[i]) {
                        for (unsigned n = 0; n < 4; n++) {
                            unsigned number = side == 0 ? row * 4 + n + LAMPS_LEFT + 9 : row * 4 + n + LAMPS_RIGHT + 9;
                            CLedDevice* lamp = lamps[number];
                            if (lamp != NULL) {
                                lamp->SetColor((*color)[0], (*color)[1], (*color)[2]);
                                lamp->SetLevel(levelsData[i]);
                                countNo++;
                            }
                        }
                        if (kNo == 0) {
                            row = (int)row <= 0 ? 7 : row - 1;
                        } else {
                            row = (row + 1) % 8;
                        }
                    }
                }
            }
        }
    }
    return countNo;
}

// FUNCTION: GC471 0x0062acf0
CabinetLights::~CabinetLights()
{
    Drop();
}

// FUNCTION: GC471 0x0062ad90
void CabinetLights::RingLamps(unsigned side, unsigned ring, LampColor* out)
{
    out->clear();
    if (side < 2) {
        if (ring == 0) {
            int first = (side != 0 ? LAMPS_RIGHT : LAMPS_LEFT) + 1;
            for (unsigned i = 0; i < RING_LAMPS; i++) {
                out->push_back((unsigned char)(first + i));
            }
        } else if (ring < RING_COUNT) {
            for (unsigned i = 0; i < RING_LAMPS; i++) {
                int first = (side != 0 ? LAMPS_RIGHT : LAMPS_LEFT) + 9;
                out->push_back((unsigned char)(first + i * 4 + ring - 1));
            }
        }
    }
}

// FUNCTION: GC471 0x0062ae50
void CabinetLights::ShowPattern(unsigned side, float time, int pictures, float pictureTime, LampColor* color,
                                const unsigned char* pattern)
{
    if (pattern != NULL) {
        unsigned picture = (unsigned)(time / pictureTime) % (unsigned)pictures;
        for (unsigned i = 0; i < RING_COUNT; i++) {
            LampColor ring;
            RingLamps(side, i, &ring);
            for (unsigned k = 0; k < ring.size(); k++) {
                CLedDevice* lamp = lamps[ring[k]];
                if (lamp != NULL) {
                    lamp->SetColor((*color)[0], (*color)[1], (*color)[2]);
                    lamp->SetLevel(pattern[k + picture * RING_LAMPS * RING_COUNT + i * RING_LAMPS]);
                }
            }
        }
    }
}

// FUNCTION: GC471 0x0062afc0
void CabinetLights::PlayClear()
{
    std::vector<unsigned> times;
    std::vector<unsigned> waits;
    times.push_back(64);
    waits.push_back(0);
    for (int i = 0; i < LAMP_COUNT; i++) {
        CLedDevice* lamp = lamps[i];
        if (lamp != NULL) {
            LampColor* color = lamp->Colors();
            std::vector<LampColor> colors;
            LampColor starts;
            LampColor endsNow;
            colors.push_back(*color);
            starts.push_back(lamp->Level());
            endsNow.push_back(0);
            lamp->Animate(3, &times, &colors, &colors, &starts, &endsNow, &waits, 0, 0);
        }
    }
}

// FUNCTION: GC471 0x0062b170
void CabinetLights::PlayFail()
{
    LampColor color[2];            // for the lamps in colors, and the white button lamps
    std::vector<LampColor> colors[2];
    LampColor theStarts;
    LampColor endsNo;
    std::vector<unsigned> times;
    std::vector<unsigned> oneWaits;
    color[0].push_back(255);
    color[0].push_back(255);
    color[0].push_back(255);
    color[1].push_back(255);
    colors[0].push_back(color[0]);
    colors[1].push_back(color[1]);
    theStarts.push_back(255);
    endsNo.push_back(0);
    times.push_back(96);
    oneWaits.push_back(0);
    for (int i = 0; i < LAMP_COUNT; i++) {
        CLedDevice* lamp = lamps[i];
        if (lamp != NULL) {
            if (i == LAMPS_LEFT || i == LAMPS_RIGHT) {
                lamp->Animate(3, &times, &colors[1], &colors[1], &theStarts, &endsNo, &oneWaits, 0, 0);
            } else {
                lamp->Animate(3, &times, &colors[0], &colors[0], &theStarts, &endsNo, &oneWaits, 0, 0);
            }
        }
    }
}

// FUNCTION: GC471 0x0062b450
void CabinetLights::Idle(unsigned tempo)
{
    LampColor color[2];
    std::vector<LampColor> pColors[2];
    LampColor theStarts[2];
    LampColor endsNo[2];
    std::vector<unsigned> times;
    std::vector<unsigned> waits;
    unsigned turnNo = 120;
    unsigned theWait = 0;
    if (tempo != 0) {
        float beat = fabs(3600.0f / tempo / 4.0f);
        turnNo = (unsigned)beat;
        theWait = (unsigned)(beat * 2.0f);
    }
    color[0].push_back(idleRed);
    color[0].push_back(idleGreen);
    color[0].push_back(idleBlue);
    color[1].push_back(255);
    pColors[0].push_back(color[0]);
    pColors[0].push_back(color[0]);
    pColors[1].push_back(color[1]);
    pColors[1].push_back(color[1]);
    theStarts[0].push_back(255);
    theStarts[0].push_back(85);
    endsNo[0].push_back(85);
    endsNo[0].push_back(255);
    theStarts[1].push_back(16);
    theStarts[1].push_back(5);
    endsNo[1].push_back(5);
    endsNo[1].push_back(16);
    times.push_back(turnNo);
    times.push_back(turnNo);
    waits.push_back(theWait);
    waits.push_back(0);
    for (int i = 0; i < LAMP_COUNT; i++) {
        CLedDevice* lamp = lamps[i];
        if (lamp != NULL) {
            if (i == LAMPS_LEFT || i == LAMPS_RIGHT) {
                lamp->Animate(4, &times, &pColors[1], &pColors[1], &theStarts[1], &endsNo[1], &waits, 0, 0);
            } else {
                lamp->Animate(4, &times, &pColors[0], &pColors[0], &theStarts[0], &endsNo[0], &waits, 0, 0);
            }
        }
    }
}

// FUNCTION: GC471 0x0062b8e0
void CabinetLights::FollowStage()
{
    int theNewRed = red;
    int newGreen = green;
    int newBlueNo = blue;
    StageData* stage = Stages()->Current();
    if (stage != NULL) {
        int timeNo = (int)(frame * LIGHT_FRAME_MS);
        int index = stage->BackIndex(timeNo);
        if (index >= 0) {
            BackKey* key = &stage->backKeys[index];
            int sumRedNo = ((key->color[0] & 0xFF000000) >> 24) + ((key->color[1] & 0xFF000000) >> 24) +
                         ((key->color[2] & 0xFF000000) >> 24) + ((key->color[3] & 0xFF000000) >> 24);
            int sumGreen = ((key->color[0] & 0xFF0000) >> 16) + ((key->color[1] & 0xFF0000) >> 16) +
                           ((key->color[2] & 0xFF0000) >> 16) + ((key->color[3] & 0xFF0000) >> 16);
            int curSumBlue = ((key->color[0] & 0xFF00) >> 8) + ((key->color[1] & 0xFF00) >> 8) +
                          ((key->color[2] & 0xFF00) >> 8) + ((key->color[3] & 0xFF00) >> 8);
            if (sumRedNo != 0 || sumGreen != 0 || curSumBlue != 0) {
                if (index != backIndex) {
                    backIndex = index;
                    backFrames = 0;
                } else if (backFrames < 60) {
                    backFrames++;
                }
                int highest = max(sumRedNo, max(sumGreen, curSumBlue));
                float theScale = 255.0f / highest;
                float oldNo = (60.0f - backFrames) / 60.0f;
                float now = 1.0f - oldNo;
                theNewRed = (unsigned char)(red * oldNo + sumRedNo * theScale * now);
                newGreen = (unsigned char)(green * oldNo + sumGreen * theScale * now);
                newBlueNo = (unsigned char)(blue * oldNo + curSumBlue * theScale * now);
            }
        }
    }
    red = theNewRed;
    green = newGreen;
    blue = newBlueNo;
}

// FUNCTION: GC471 0x0062bbc0
void CabinetLights::ShowNotes()
{
    LampColor backNo;
    backNo.resize(3, 0);
    GetColor(&backNo[0], &backNo[1], &backNo[2]);
    for (int i = 0; i < LAMPS_BESIDE; i++) {
        CLedDevice* lamp = lamps[i];
        if (lamp != NULL) {
            if (i == LAMPS_LEFT || i == LAMPS_RIGHT) {
                switch (lamp->Mode()) {
                case LAMP_FREE:
                    unsigned char level = BEAT_LEVEL;
                    level = (unsigned char)(level * (16.0f / 255.0f));
                    lamp->SetColor(255, 255, 255);
                    lamp->SetLevel(level);
                    break;
                }
                int button = i != 0 ? 9 : 4;
                if (Inputs()->IsAnyDown(button, -1) == true) {
                    lamp->SetColor(255, 255, 255);
                    lamp->SetLevel(255);
                    lamp->Wake();
                }
            } else {
                switch (lamp->Mode()) {
                case LAMP_FREE:
                    unsigned char level = BEAT_LEVEL;
                    lamp->SetColor(backNo[0], backNo[1], backNo[2]);
                    lamp->SetLevel(level);
                    break;
                }
            }
        }
    }
    {                              // the original has a scope of its own here
        int curPlayer = Options()->localPlayer;
        Judge* judge = Stages()->Find(curPlayer);
        float timeId = frame * LIGHT_FRAME_MS;
        float songTimeNo = static_cast<LightClock*>(Stages())->SongTime();
        float songFrame = songTimeNo / LIGHT_FRAME_MS;
        for (unsigned i = 0; i < 2; i++) {
            switch (kinds[i]) {
            case MARK_HOLD:
            case MARK_SCRATCH:
            case MARK_BEAT:
            case MARK_SLIDE_HOLD:
            case MARK_DUAL_HOLD:
                kinds[i] = MARK_NONE;
                break;
            }
        }
        if (judge != NULL) {
            for (unsigned lane = 0; lane < 2; lane++) {
                int pKind = judge->KindOf(lane);
                if (pKind != MARK_NONE) {
                    int index = judge->IndexOf(lane);
                    int childNo = judge->ChildOf(lane);
                    if (judge->StartTime(lane, index, childNo, false, -1) != -1 &&
                        (judge->IsDone(lane, index, childNo, -1) != true || judge->GradeOf(lane, index, childNo, -1) != 0)) {
                        int sides = judge->SidesOf(lane);
                        if (sides >= 0 && sides < 2) {
                            unsigned side = sides;
                            if (side < 2) {
                                kinds[side] = (MarkKind)pKind;
                                lanes[side] = lane;
                                notes[side] = index;
                                children[side] = childNo;
                            }
                        } else if (sides == 2 || sides == SIDE_BOTH) {
                            for (unsigned k = 0; k < 2; k++) {
                                unsigned side = k;
                                if (side < 2) {
                                    kinds[side] = (MarkKind)pKind;
                                    lanes[side] = lane;
                                    notes[side] = index;
                                    children[side] = childNo;
                                }
                            }
                        }
                    }
                }
            }
            for (unsigned side = 0; side < 2; side++) {
                if (kinds[side] != MARK_NONE) {
                    int start = -1;
                    if (kinds[side] == MARK_BEAT) {
                        start = judge->StartTime(lanes[side], notes[side], children[side], false, static_cast<LightJudge*>(judge)->ControllerOf(side));
                    } else {
                        start = judge->StartTime(lanes[side], notes[side], children[side], false, -1);
                    }
                    if (start != -1) {
                        float since = max(0.0f, timeId - start);
                        MarkKind* kind = &kinds[side];
                        LampColor color;
                        color.resize(3, 0);
                        StageData* stage = Stages()->Current();
                        if (stage != NULL) {
                            Note* curList = stage->notes[lanes[side]];
                            Color tint;
                            tint.Unpack(curList[notes[side]].color);
                            color[0] = (unsigned char)(255.0f * tint.r);
                            color[1] = (unsigned char)(255.0f * tint.g);
                            color[2] = (unsigned char)(255.0f * tint.b);
                        }
                        switch (*kind) {
                        case MARK_TAP:
                        case MARK_MERRY:
                        case MARK_7:
                        case MARK_8:
                        case MARK_CRITICAL: {
                            int count = 0;
                            for (unsigned i = 0; i < RING_COUNT; i++) {
                                float openNo = i * RING_TIME;
                                if (since >= openNo && since < openNo + ringFade) {
                                    unsigned char level = since < openNo + RING_TIME ? 255 :
                                        255 - (unsigned char)((since - openNo) * 255.0f / ringFade);
                                    if (level) {
                                        LampColor ring;
                                        RingLamps(side, i, &ring);
                                        for (unsigned kNo = 0; kNo < ring.size(); kNo++) {
                                            CLedDevice* lamp = lamps[ring[kNo]];
                                            if (lamp != NULL) {
                                                lamp->SetColor(color[0], color[1], color[2]);
                                                lamp->SetLevel(level);
                                                count++;
                                            }
                                        }
                                    }
                                }
                            }
                            if (count == 0) {
                                kinds[side] = MARK_NONE;
                            }
                            break;
                        }
                        case MARK_SLIDE: {
                            int count = ShowArrow(judge, side, since, &color, false);
                            if (count == 0) {
                                kinds[side] = MARK_NONE;
                            }
                            break;
                        }
                        case MARK_HOLD:
                        case MARK_DUAL_HOLD:
                            ShowPattern(side, since, 3, HOLD_TIME, &color, HOLD_LEVELS[0][0]);
                            break;
                        case MARK_BEAT:
                            ShowPattern(side, since, 2, BEAT_TIME, &color, BEAT_LEVELS[0][0]);
                            break;
                        case MARK_SCRATCH:
                            ShowPattern(side, since, 4, SCRATCH_TIME, &color, SCRATCH_LEVELS[0][0]);
                            break;
                        case MARK_SLIDE_HOLD:
                            ShowArrow(judge, side, since, &color, true);
                            break;
                        }
                    }
                }
            }
        }
    }
}

// FUNCTION: GC471 0x00413740 ??$DeleteLamp@VCLedDevice@@@@YAXPAPAVCLedDevice@@@Z
