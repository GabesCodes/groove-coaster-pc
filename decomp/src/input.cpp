/**
 * @file
 * The boosters, their history and the manager that screens ask. See input.h.
 */
#include <windows.h>
#include <stdlib.h>
#include "input.h"
#include "game.h"

/**
 * The next direction around the stick, described in judge.h.
 * @param direction  Digit of the number pad.
 * @return The neighbor in the order 1 2 3 6 9 8 7 4, or 5 for the middle.
 */
// EXTERN: GC471 0x0062d810
int NextDirection(int direction);
/**
 * The previous direction around the stick, described in judge.h.
 * @param direction  Digit of the number pad.
 * @return The neighbor on the other side, or 5 for the middle.
 */
// EXTERN: GC471 0x0062d7a0
int PreviousDirection(int direction);

/** The switch of each button from #LEFT_UP to #RIGHT_BUTTON, for SwitchDown(). Used by CBooster::Update(). */
// GLOBAL: GC471 0x006f4a44
static const int kSwitches[10] = {5, 6, 7, 8, 9, 10, 11, 12, 13, 14};

/** The left and right button of an EITHER or BOTH button, in the order up, down, left, right, button. */
// GLOBAL: GC471 0x006f4a6c
static const int kPairs[5][2] = {{0, 5}, {1, 6}, {2, 7}, {3, 8}, {4, 9}};

/** Position of a stick. */
struct StickOffset {
    float x,                       ///< -1 left, 0 middle, 1 right.
        y;                         ///< -1 up, 0 middle, 1 down.
};
/** The position of the stick for each direction, a digit of the number pad. Entry 0 is the middle, like 5. */
// GLOBAL: GC471 0x006f4a98
static const StickOffset kOffsets[10] = {
    {0.0f, 0.0f}, {-1.0f, 1.0f}, {0.0f, 1.0f},   {1.0f, 1.0f},  {-1.0f, 0.0f},
    {0.0f, 0.0f}, {1.0f, 0.0f},  {-1.0f, -1.0f}, {0.0f, -1.0f}, {1.0f, -1.0f},
};

/**
 * Moves the left stick in demo mode, see CInputDevice::demo. The last decimal digit is the direction.
 *
 * Grows by 1 in about every 8th frame, so the stick goes through the directions in the order of the number pad.
 */
// GLOBAL: GC471 0x0082e3ac
static int demoLeft;
/** The same as #demoLeft for the right stick. */
// GLOBAL: GC471 0x0082e3b0
static int demoRight;

/** Updates a button must have been down before CInputManager::IsMenuPressed() repeats it. */
// GLOBAL: GC471 0x00782ce8
static unsigned repeatDelay = 16;
/** Frames between two repeats in CInputManager::IsMenuPressed(). */
// GLOBAL: GC471 0x00782cec
static unsigned repeatEvery = 3;

/** Numbers of the history. */
enum {
    HISTORY_FRAMES = 20,           ///< Frames a CBooster keeps while no song has asked for more.
    BOTH_WITHIN = 4                ///< Frames the two halves of a BOTH button may be apart.
};

// FUNCTION: GC471 0x00410570
int ButtonBit(int button)
{
    return 1 << button;
}

// FUNCTION: GC471 0x0062d880
int StickToDirection(float x, float y)
{
    int result = 5;
    for (int i = 1; i < 10; i++) {
        if (x == kOffsets[i].x && y == kOffsets[i].y) {
            result = i;
            break;
        }
    }
    return result;
}

// FUNCTION: GC471 0x0062d8e0
void DirectionToStick(int direction, float* x, float* y)
{
    *x = 0;
    *y = 0;
    if (direction < 10) {
        *x = kOffsets[direction].x;
        *y = kOffsets[direction].y;
    }
}

// FUNCTION: GC471 0x0062d960 ??0ButtonMask@@QAE@XZ
ButtonMask::ButtonMask() : bits(0)
{
}

// FUNCTION: GC471 0x0062dc30 ??0ButtonMask@@QAE@ABV0@@Z
ButtonMask::ButtonMask(const ButtonMask& other) : bits(0)
{
    bits = ((ButtonMask&)other).Bits();
}

// FUNCTION: GC471 0x00410580
unsigned short ButtonMask::Bits()
{
    return bits;
}

// FUNCTION: GC471 0x0062d940
void ButtonMask::Set(unsigned short newBits)
{
    bits = newBits;
}

// FUNCTION: GC471 0x0062d920
void ButtonMask::Add(unsigned short moreBits)
{
    bits |= moreBits;
}

// FUNCTION: GC471 0x0062db50
bool ButtonMask::IsDown(int button)
{
    bool result = false;
    if (button >= 0 && button < 10) {
        if (bits & ButtonBit(button)) {
            result = true;
        }
    } else if (button >= 10 && button < 15) {
        if ((bits & ButtonBit(kPairs[button - 10][0])) || (bits & ButtonBit(kPairs[button - 10][1]))) {
            result = true;
        }
    } else if (button >= 15 && button < 20) {
        if ((bits & ButtonBit(kPairs[button - 15][0])) && (bits & ButtonBit(kPairs[button - 15][1]))) {
            result = true;
        }
    }
    return result;
}

// FUNCTION: GC471 0x0062e290
void ButtonMask::Stick(int stick, float* x, float* y)
{
    *x = 0;
    *y = 0;
    switch (stick) {
    case STICK_LEFT:
        if (IsDown(LEFT_UP) == true) {
            *y -= 1.0f;
        } else if (IsDown(LEFT_DOWN) == true) {
            *y += 1.0f;
        }
        if (IsDown(LEFT_LEFT) == true) {
            *x -= 1.0f;
        } else if (IsDown(LEFT_RIGHT) == true) {
            *x += 1.0f;
        }
        break;
    case STICK_RIGHT:
        if (IsDown(RIGHT_UP) == true) {
            *y -= 1.0f;
        } else if (IsDown(RIGHT_DOWN) == true) {
            *y += 1.0f;
        }
        if (IsDown(RIGHT_LEFT) == true) {
            *x -= 1.0f;
        } else if (IsDown(RIGHT_RIGHT) == true) {
            *x += 1.0f;
        }
        break;
    case STICK_EITHER:
        if (IsDown(EITHER_UP) == true) {
            *y -= 1.0f;
        }
        if (IsDown(EITHER_DOWN) == true) {
            *y += 1.0f;
        }
        if (IsDown(EITHER_LEFT) == true) {
            *x -= 1.0f;
        }
        if (IsDown(EITHER_RIGHT) == true) {
            *x += 1.0f;
        }
        break;
    }
}

// FUNCTION: GC471 0x0062e600
CInputDevice::CInputDevice() : opened(false), delay(0), demo(false), guard(false)
{
    CInputDevice::Clear();
    held.resize(BUTTON_COUNT, 0);
    blocked.resize(2);
    for (unsigned i = 0; i < 2; i++) {
        blocked[i].resize(10, 0);
    }
}

// FUNCTION: GC471 0x004105a0
CInputDevice::~CInputDevice() throw()
{
}

// FUNCTION: GC471 0x0040f500
bool CInputDevice::Opened()
{
    return opened;
}

// FUNCTION: GC471 0x0044e940
int CInputDevice::Delay()
{
    return delay;
}

// FUNCTION: GC471 0x0040f520
void CInputDevice::SetDelay(int milliseconds)
{
    delay = milliseconds;
}

// FUNCTION: GC471 0x0044f100
void CInputDevice::SetMusicDelay(int milliseconds)
{
    musicDelay = milliseconds;
}

// FUNCTION: GC471 0x0062d670
int CInputDevice::Slot(int frame, int back)
{
    int result = -1;
    int size = history.size();
    if (size > 0) {
        back %= size;
        if (back < 0) {
            back += size;
        }
        result = (frame + back) % size;
    }
    return result;
}

// FUNCTION: GC471 0x0062d6d0
void CInputDevice::GuardOff()
{
    guard = false;
    for (unsigned i = 0; i < 2; i++) {
        for (unsigned j = 0; j < 10; j++) {
            blocked[i][j] = 0;
        }
    }
}

// FUNCTION: GC471 0x0062d740
void CInputDevice::GuardOn()
{
    guard = true;
}

// FUNCTION: GC471 0x0062d760
void CInputDevice::DemoOff()
{
    demo = false;
}

// FUNCTION: GC471 0x0062d780
void CInputDevice::DemoOn()
{
    demo = true;
}

// FUNCTION: GC471 0x0062d980
void CInputDevice::Repeat(int frame, int lastFrame)
{
    if (Opened() == true) {
        if (frame < lastFrame) {
            int slot = Slot(frame, 0);
            if (slot != -1) {
                unsigned short mask = history[slot].Bits();
                for (int i = frame + 1; i <= lastFrame; i++) {
                    slot = Slot(i, 0);
                    if (slot != -1) {
                        history[slot].Set(mask);
                    }
                }
            }
        }
    }
}

// FUNCTION: GC471 0x0062da30
int CInputDevice::Direction(int stick, int frame)
{
    float x, y;
    Stick(stick, &x, &y, frame);
    return StickToDirection(x, y);
}

// FUNCTION: GC471 0x0062da80
void CInputDevice::Clear()
{
    history.clear();
}

// FUNCTION: GC471 0x0062daa0
int CInputDevice::HeldFrames(int button)
{
    int result = 0;
    if (Opened() == true) {
        if (button >= 0 && button < BUTTON_COUNT) {
            result = held[button];
        }
    }
    return result;
}

// FUNCTION: GC471 0x0062daf0
unsigned short CInputDevice::Mask(int frame)
{
    unsigned short result = 0;
    if (Opened() == true) {
        int slot = Slot(frame, 0);
        if (slot != -1) {
            result = history[slot].Bits();
        }
    }
    return result;
}

// FUNCTION: GC471 0x0062dc60
void CInputDevice::CountHeld(int frame)
{
    if (Opened() == true) {
        int slot = Slot(frame, 0);
        if (slot != -1) {
            unsigned short mask = history[slot].Bits();
            for (int i = 0; i < BUTTON_COUNT; i++) {
                if (history[slot].IsDown(i) == true) {
                    held[i]++;
                } else {
                    held[i] = 0;
                }
            }
        }
    }
}

// FUNCTION: GC471 0x0062dd30
bool CInputDevice::IsReleased(int button, int frame)
{
    bool result = false;
    if (Opened() == true) {
        int slot = Slot(frame, 0);
        int beforeNo = Slot(frame, -1);
        if (slot != -1 && beforeNo != -1) {
            if (button >= 0 && button < 10) {
                if (history[slot].IsDown(button) != true && history[beforeNo].IsDown(button) == true) {
                    result = true;
                }
            } else if (button >= 10 && button < 15) {
                int pair = button - 10;
                bool hit[2];
                hit[0] = IsReleased(kPairs[pair][0], frame);
                hit[1] = IsReleased(kPairs[pair][1], frame);
                if (hit[0] == true || hit[1] == true) {
                    result = true;
                }
            } else if (button >= 15 && button < 20) {
                int pair = button - 15;
                bool hit[2];
                hit[0] = IsReleased(kPairs[pair][0], frame);
                hit[1] = IsReleased(kPairs[pair][1], frame);
                if (hit[0] == true && hit[1] == true) {
                    result = true;
                } else if (hit[0] == true || hit[1] == true) {
                    int other = hit[0] == true ? 1 : 0;
                    for (int i = 1; i <= BOTH_WITHIN; i++) {
                        if (i > frame) {
                            break;
                        }
                        if (IsReleased(kPairs[pair][other], frame - i) == true) {
                            result = true;
                            break;
                        }
                    }
                }
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x0062df50
bool CInputDevice::IsDown(int button, int frame)
{
    bool result = false;
    if (Opened() == true) {
        int slot = Slot(frame, 0);
        if (slot != -1) {
            result = history[slot].IsDown(button);
        }
    }
    return result;
}

// FUNCTION: GC471 0x0062dfb0
bool CInputDevice::IsPressed(int button, int frame)
{
    bool result = false;
    if (Opened() == true) {
        int slot = Slot(frame, 0);
        int beforeNo = Slot(frame, -1);
        if (slot != -1 && beforeNo != -1) {
            if (button >= 0 && button < 10) {
                if (history[slot].IsDown(button) == true && history[beforeNo].IsDown(button) != true) {
                    result = true;
                }
            } else if (button >= 10 && button < 15) {
                int pair = button - 10;
                bool hit[2];
                hit[0] = IsPressed(kPairs[pair][0], frame);
                hit[1] = IsPressed(kPairs[pair][1], frame);
                if (hit[0] == true || hit[1] == true) {
                    result = true;
                }
            } else if (button >= 15 && button < 20) {
                int pair = button - 15;
                bool hit[2];
                hit[0] = IsPressed(kPairs[pair][0], frame);
                hit[1] = IsPressed(kPairs[pair][1], frame);
                if (hit[0] == true && hit[1] == true) {
                    result = true;
                } else if (hit[0] == true || hit[1] == true) {
                    int other = hit[0] == true ? 1 : 0;
                    for (int i = 1; i <= BOTH_WITHIN; i++) {
                        if (i > frame) {
                            break;
                        }
                        if (IsPressed(kPairs[pair][other], frame - i) == true) {
                            result = true;
                            break;
                        }
                    }
                }
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x0062e480
void CInputDevice::Stick(int stick, float* x, float* y, int frame)
{
    *x = 0;
    *y = 0;
    if (Opened() == true) {
        int slot = Slot(frame, 0);
        if (slot != -1) {
            history[slot].Stick(stick, x, y);
        }
    }
}

// FUNCTION: GC471 0x0062e5d0
void CInputDevice::Restart(int size)
{
    Clear();
    history.resize(size);
}

// FUNCTION: GC471 0x0062cf40
CBooster::CBooster()
{
    history.resize(HISTORY_FRAMES);
    lastFrame = -1;
}

// FUNCTION: GC471 0x0062ced0
CBooster::~CBooster() throw()
{
    CBooster::Close();
}

// FUNCTION: GC471 0x0062ceb0
void CBooster::Open()
{
    opened = true;
}

// FUNCTION: GC471 0x0062ce90
void CBooster::Close() throw()
{
    opened = false;
}

// FUNCTION: GC471 0x0062cf00
void CBooster::Clear()
{
    history.clear();
    history.resize(HISTORY_FRAMES);
    rightPresses = 0;
    leftPresses = 0;
}

// FUNCTION: GC471 0x0062cfb0
void CBooster::Update(int frame)
{
    if (Opened() == true) {
        unsigned short mask = 0;
        for (int i = 0; i < 10; i++) {
            if (SwitchDown(kSwitches[i]) == true) {
                mask |= 1 << i;
            }
            if (SwitchPressed(kSwitches[i]) == true) {
                if (i >= 0 && i < 5) {
                    leftPresses++;
                } else if (i >= 5 && i < 10) {
                    rightPresses++;
                }
            }
        }

        if (mask == 0 && demo == true) {
            float x1, y1;            // left stick
            float x2, y2;            // right stick
            DirectionToStick(demoLeft % 10, &x1, &y1);
            DirectionToStick(demoRight % 10, &x2, &y2);
            for (int i = 0; i < 10; i++) {
                switch (i) {
                case LEFT_UP:
                    if (y1 < 0) {
                        mask |= 1 << i;
                    }
                    break;
                case LEFT_DOWN:
                    if (y1 > 0) {
                        mask |= 1 << i;
                    }
                    break;
                case LEFT_LEFT:
                    if (x1 < 0) {
                        mask |= 1 << i;
                    }
                    break;
                case LEFT_RIGHT:
                    if (x1 > 0) {
                        mask |= 1 << i;
                    }
                    break;
                case RIGHT_UP:
                    if (y2 < 0) {
                        mask |= 1 << i;
                    }
                    break;
                case RIGHT_DOWN:
                    if (y2 > 0) {
                        mask |= 1 << i;
                    }
                    break;
                case RIGHT_LEFT:
                    if (x2 < 0) {
                        mask |= 1 << i;
                    }
                    break;
                case RIGHT_RIGHT:
                    if (x2 > 0) {
                        mask |= 1 << i;
                    }
                    break;
                case LEFT_BUTTON:
                case RIGHT_BUTTON:
                    if (rand() % 300 == 0) {
                        mask |= 1 << i;
                    }
                    break;
                }
            }
            if (rand() % 8 == 0) {
                demoLeft++;
            }
            if (rand() % 8 == 0) {
                demoRight++;
            }
        }

        int slot = Slot(frame, 0);
        if (slot != -1) {
            if (guard == true) {
                // A stick that is let go swings past the middle. While it points somewhere, the three
                // opposite directions are ignored, and for a few frames after.
                int milliseconds = Config()->leverChatter;
                unsigned frames = (unsigned)(milliseconds / (1000.0f / 60.0f));
                if (frames > 0) {
                    for (unsigned i = 0; i < 2; i++) {
                        int base = i != 0 ? 5 : 0;
                        unsigned short thisBit;
                        float blockX = 0;
                        float blockY = 0;
                        for (unsigned j = 0; j < 10; j++) {
                            if (blocked[i][j] > 0) {
                                blocked[i][j]--;
                            }
                            if (blocked[i][j] > 0) {
                                DirectionToStick(j, &blockX, &blockY);
                                if (blockX > 0) {
                                    thisBit = 1 << (base + 3);
                                    mask &= ~thisBit;
                                }
                                if (blockX < 0) {
                                    thisBit = 1 << (base + 2);
                                    mask &= ~thisBit;
                                }
                                if (blockY > 0) {
                                    thisBit = 1 << (base + 1);
                                    mask &= ~thisBit;
                                }
                                if (blockY < 0) {
                                    thisBit = 1 << base;
                                    mask &= ~thisBit;
                                }
                            }
                        }
                        {
                            float stickX = 0;
                            float stickY = 0;
                            thisBit = 1 << base;
                            if (mask & thisBit) {
                                stickY = -1.0f;
                            }
                            thisBit = 1 << (base + 1);
                            if (mask & thisBit) {
                                stickY = 1.0f;
                            }
                            thisBit = 1 << (base + 2);
                            if (mask & thisBit) {
                                stickX = -1.0f;
                            }
                            thisBit = 1 << (base + 3);
                            if (mask & thisBit) {
                                stickX = 1.0f;
                            }
                            int direction = StickToDirection(stickX, stickY);
                            if (direction != 5) {
                                int center = direction;
                                for (unsigned k = 0; k < 4; k++) {
                                    center = NextDirection(center);
                                }
                                int prev = PreviousDirection(center);
                                int next = NextDirection(center);
                                blocked[i][center] = frames;
                                blocked[i][prev] = frames;
                                blocked[i][next] = frames;
                            }
                        }
                    }
                }
            }
            if (frame > lastFrame) {
                history[slot].Set(mask);
            } else {
                history[slot].Add(mask);
            }
            lastFrame = frame;
        }
        CountHeld(frame);
    }
}

// FUNCTION: GC471 0x0040f540
InputRecorder::InputRecorder(int newPlayer, int size, int newKind) : player(newPlayer), kind(RECORDER_NONE), device(0)
{
    switch (newKind) {
    case RECORDER_LOCAL:
        device = Inputs()->Device();
        break;
    }
    if (device) {
        kind = newKind;
        device->Restart(size);
    }
}

// FUNCTION: GC471 0x0040f5b0
InputRecorder::~InputRecorder()
{
    Stop();
    switch (kind) {
    case RECORDER_LOCAL:
        break;
    }
}

// FUNCTION: GC471 0x0040f5d0
void InputRecorder::Stop()
{
    switch (kind) {
    case RECORDER_LOCAL:
        break;
    }
}

// FUNCTION: GC471 0x0040f5f0
void InputRecorder::Update(int frame)
{
    switch (kind) {
    case RECORDER_LOCAL:
        break;
    }
}

// FUNCTION: GC471 0x0040f610
bool InputRecorder::Ready()
{
    bool result = false;
    switch (kind) {
    case RECORDER_LOCAL:
        result = true;
        break;
    }
    return result;
}

// FUNCTION: GC471 0x0040b760
int InputRecorder::Player()
{
    return player;
}

// FUNCTION: GC471 0x00440d50
int InputRecorder::Kind()
{
    return kind;
}

// FUNCTION: GC471 0x004367f0
CInputDevice* InputRecorder::Device()
{
    return device;
}

// GLOBAL: GC471 0x007d981c ?$S1@?1??Inputs@@YAPAVCInputManager@@XZ@4IA
// (made on the first call)
// GLOBAL: GC471 0x007d9820 ?inputs@?1??Inputs@@YAPAVCInputManager@@XZ@4V2@A
// (the only one)
// EXTERN: GC471 0x006a9ed0 ??__Finputs@?1??Inputs@@YAPAVCInputManager@@XZ@YAXXZ
// (its destructor at exit)
// FUNCTION: GC471 0x00401040
CInputManager* Inputs()
{
    static CInputManager inputs;
    if (inputs.Opened() != true) {
        inputs.Open();
    }
    return &inputs;
}

// FUNCTION: GC471 0x004010d0
bool CInputManager::Opened()
{
    return opened;
}

// FUNCTION: GC471 0x00440d50
CInputDevice* CInputManager::Device()
{
    return device;
}

// FUNCTION: GC471 0x00659110
bool CInputManager::IsMenuPressed(int button)
{
    bool result = false;
    if (Opened() == true) {
        if (device) {
            unsigned frames = device->HeldFrames(button);
            if (device->IsPressed(button, frame) == true) {
                result = true;
            } else if (frames > repeatDelay) {
                frames -= repeatDelay;
                if (frames % repeatEvery == 0) {
                    result = true;
                }
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x006591b0
void CInputManager::GuardOff()
{
    if (Opened() == true) {
        if (device) {
            device->GuardOff();
        }
    }
}

// FUNCTION: GC471 0x006591e0
void CInputManager::GuardOn()
{
    if (Opened() == true) {
        if (device) {
            device->GuardOn();
        }
    }
}

// FUNCTION: GC471 0x00659210
void CInputManager::DemoOff()
{
    if (Opened() == true) {
        if (device) {
            device->DemoOff();
        }
    }
}

// FUNCTION: GC471 0x00659240
void CInputManager::DemoOn()
{
    if (Opened() == true) {
        if (device) {
            device->DemoOn();
        }
    }
}

// FUNCTION: GC471 0x00659270
int CInputManager::Offset(int player)
{
    int result = 0;
    if (Opened() == true) {
        for (unsigned i = 0; i < recorders.size(); i++) {
            if (recorders[i]->Player() == player) {
                CInputDevice* source = recorders[i]->Device();
                if (source) {
                    result = source->Delay();
                }
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x00659310
void CInputManager::SetDelay(int milliseconds)
{
    if (Opened() == true) {
        if (device) {
            device->SetDelay(milliseconds);
        }
    }
}

// FUNCTION: GC471 0x00659350
void CInputManager::SetMusicDelay(int milliseconds)
{
    if (Opened() == true) {
        if (device) {
            device->SetMusicDelay(milliseconds);
        }
    }
}

// FUNCTION: GC471 0x00659390
int CInputManager::Direction(int player, int stick, int atFrame)
{
    if (Opened() == true) {
        for (unsigned i = 0; i < recorders.size(); i++) {
            if (recorders[i]->Player() == player) {
                CInputDevice* source = recorders[i]->Device();
                if (source) {
                    int when = atFrame == -1 ? frame : atFrame;
                    return source->Direction(stick, when);
                }
            }
        }
    }
    return StickToDirection(0, 0);
}

// FUNCTION: GC471 0x00659460
int CInputManager::AnyDirection(int stick, int atFrame)
{
    if (Opened() == true) {
        if (device) {
            int when = atFrame == -1 ? frame : atFrame;
            return device->Direction(stick, when);
        }
    }
    return StickToDirection(0, 0);
}

// FUNCTION: GC471 0x006594d0
unsigned CInputManager::HeldFrames(int player, unsigned button, int atFrame)
{
    unsigned result = 0;
    if (Opened() == true) {
        for (unsigned i = 0; i < recorders.size(); i++) {
            if (recorders[i]->Player() == player) {
                CInputDevice* source = recorders[i]->Device();
                if (source) {
                    result = source->HeldFrames(button);
                }
                break;
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x00659570
bool CInputManager::IsDown(int player, unsigned button, int atFrame)
{
    bool result = false;
    if (Opened() == true) {
        for (unsigned i = 0; i < recorders.size(); i++) {
            if (recorders[i]->Player() == player) {
                CInputDevice* source = recorders[i]->Device();
                if (source) {
                    int when = atFrame == -1 ? frame : atFrame;
                    result = source->IsDown(button, when);
                }
                break;
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x00659640
bool CInputManager::IsPressed(int player, unsigned button, int atFrame)
{
    bool result = false;
    if (Opened() == true) {
        for (unsigned i = 0; i < recorders.size(); i++) {
            if (recorders[i]->Player() == player) {
                CInputDevice* source = recorders[i]->Device();
                if (source) {
                    int when = atFrame == -1 ? frame : atFrame;
                    result = source->IsPressed(button, when);
                }
                break;
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x00659710
bool CInputManager::IsAnyReleased(int button, int atFrame)
{
    bool result = false;
    if (Opened() == true) {
        if (device) {
            int when = atFrame == -1 ? frame : atFrame;
            result = device->IsReleased(button, when);
        }
    }
    return result;
}

// FUNCTION: GC471 0x00659780
bool CInputManager::IsAnyDown(int button, int atFrame)
{
    bool result = false;
    if (Opened() == true) {
        if (device) {
            int when = atFrame == -1 ? frame : atFrame;
            result = device->IsDown(button, when);
        }
    }
    return result;
}

// FUNCTION: GC471 0x006597f0
bool CInputManager::IsAnyPressed(int button, int atFrame)
{
    bool result = false;
    if (Opened() == true) {
        if (device) {
            int when = atFrame == -1 ? frame : atFrame;
            result = device->IsPressed(button, when);
        }
    }
    return result;
}

// FUNCTION: GC471 0x00659860
void CInputManager::SetFrame(int newFrame)
{
    if (Opened() == true) {
        if (newFrame > frame) {
            if (device) {
                device->Repeat(frame, newFrame);
            }
        }
    }
    frame = newFrame;
}

// FUNCTION: GC471 0x006598b0
bool CInputManager::StartRecorders()
{
    bool result = false;
    if (Opened() == true) {
        for (unsigned i = 0; i < recorders.size(); i++) {
            if (recorders[i]->Ready() != true) {
                result = false;
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x00659920
void CInputManager::Update()
{
    if (Opened() == true) {
        frame++;
        device->Update(frame);
        for (unsigned i = 0; i < recorders.size(); i++) {
            recorders[i]->Update(frame);
        }
    }
}

// FUNCTION: GC471 0x006599b0
void CInputManager::Clear()
{
    Update();
    SetFrame(0);
    if (device) {
        device->Clear();
    }
    for (unsigned i = 0; i < recorders.size(); i++) {
        CInputDevice* source = recorders[i]->Device();
        if (source) {
            source->Clear();
        }
    }
}

// FUNCTION: GC471 0x00659a40
void CInputManager::Close()
{
    for (unsigned i = 0; i < recorders.size(); i++) {
        recorders[i]->Stop();
    }
    if (device) {
        device->Close();
    }
    opened = false;
}

// FUNCTION: GC471 0x00659ab0
void CInputManager::Open()
{
    if (device) {
        device->Open();
        opened = true;
        Clear();
    }
}

// FUNCTION: GC471 0x00659af0
void CInputManager::DropRecorders()
{
    for (unsigned i = 0; i < recorders.size(); i++) {
        if (recorders[i]) {
            delete recorders[i];
            recorders[i] = 0;
        }
    }
    recorders.clear();
}

// FUNCTION: GC471 0x00659b90
CInputManager::~CInputManager()
{
    Close();
    DropRecorders();
    if (device) {
        delete device;
        device = 0;
    }
}

// FUNCTION: GC471 0x00659c40
void CInputManager::CreateDevice(CInputDevice** out)
{
    if (out) {
        if (*out) {
            if ((*out)->Opened() == true) {
                (*out)->Close();
            }
            if (*out) {
                delete *out;
                *out = 0;
            }
        }
        *out = new CBooster;
        if (*out) {
            (*out)->Open();
        } else {
            opened = false;
        }
    }
}

// FUNCTION: GC471 0x00659d60
bool CInputManager::Create()
{
    if (device == 0) {
        CreateDevice(&device);
        if (device) {
            device->Clear();
            device->Update(0);
        }
    }
    return Opened();
}

// FUNCTION: GC471 0x00659dc0
CInputManager::CInputManager() : frame(0), device(0), opened(false)
{
    Create();
}

// FUNCTION: GC471 0x00659e40
bool CInputManager::Record(int player, int frames)
{
    bool result = false;
    if (Opened() == true) {
        InputRecorder* recorder = new InputRecorder(player, frames, RECORDER_LOCAL);
        if (recorder) {
            recorders.push_back(recorder);
            if (recorders.back()->Kind() == RECORDER_LOCAL) {
                result = true;
            } else {
                recorders.pop_back();
            }
        }
    }
    return result;
}

// FUNCTION: GC471 0x00633a00
bool AnyButtonPressed()
{
    bool result = false;
    if (Inputs()->IsAnyPressed(LEFT_BUTTON, -1) == true || Inputs()->IsAnyPressed(RIGHT_BUTTON, -1) == true) {
        result = true;
    }
    return result;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x004105e0 ??_GCInputDevice@@UAEPAXI@Z
// FUNCTION: GC471 0x00412160 ??_GCBooster@@UAEPAXI@Z
