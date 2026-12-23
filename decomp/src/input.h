/**
 * @file
 * The two boosters: which buttons are down, a history of the last frames, and the questions every screen asks.
 *
 * The way of a button through the program:
 * 1. The engine reads the cabinet's switches once a frame. SwitchDown() and its sisters answer for that frame.
 * 2. After all tasks have run, CInputManager::Update() lets CBooster file the switches in a history, one ButtonMask
 *    per frame.
 * 3. Screens and the judge ask the CInputManager, see Inputs(). They run before step 2, so they see the buttons of
 *    the frame **before**.
 *
 * Words used here:
 * - **Frame**: the number of updates since the last CInputManager::SetFrame(). One frame is 1/60 second.
 * - **Button**: one of #BoosterButton. The four directions of a stick are buttons too, the sticks are not analog.
 * - **Pressed, released**: went down or up since the frame before. **Down**: is held.
 * - **Direction**: a digit of the number pad. 8 is up, 6 right, 5 the middle.
 *
 * Class and member names are working names except CInputDevice and CBooster, which RTTI has kept.
 */
#pragma once
#include <vector>

/**
 * Buttons of a pair of boosters.
 *
 * The first ten are single switches and the bits of a ButtonMask. The others are questions about both boosters.
 */
enum BoosterButton {
    LEFT_UP,                       ///< Left stick up.
    LEFT_DOWN,                     ///< Left stick down.
    LEFT_LEFT,                     ///< Left stick to the left.
    LEFT_RIGHT,                    ///< Left stick to the right.
    LEFT_BUTTON,                   ///< Button on top of the left booster.
    RIGHT_UP,                      ///< Right stick up.
    RIGHT_DOWN,                    ///< Right stick down.
    RIGHT_LEFT,                    ///< Right stick to the left.
    RIGHT_RIGHT,                   ///< Right stick to the right.
    RIGHT_BUTTON,                  ///< Button on top of the right booster.
    EITHER_UP,                     ///< At least one stick up.
    EITHER_DOWN,                   ///< At least one stick down.
    EITHER_LEFT,                   ///< At least one stick to the left.
    EITHER_RIGHT,                  ///< At least one stick to the right.
    EITHER_BUTTON,                 ///< At least one button. The usual "OK" of the menus.
    BOTH_UP,                       ///< Both sticks up.
    BOTH_DOWN,                     ///< Both sticks down.
    BOTH_LEFT,                     ///< Both sticks to the left.
    BOTH_RIGHT,                    ///< Both sticks to the right.
    BOTH_BUTTON,                   ///< Both buttons.
    BUTTON_COUNT                   ///< Number of buttons, 20.
};

/** Which stick a question is about. */
enum {
    STICK_LEFT = 0,                ///< Left booster.
    STICK_RIGHT = 1,               ///< Right booster.
    STICK_EITHER = 2               ///< Both added up. Opposite directions cancel each other.
};

// The cabinet's switches, as wired to the I/O board. All are digital, the sticks too.
//    5 to 9   left booster:  up, down, left, right, button
//   10 to 14  right booster: up, down, left, right, button
//   17        headphones plugged in
//   18        vibration switched on, see HasHeadphones() in game.h
//   19        the cabinet has motors, SWITCH_MOTORS in flow.h
//   the others are test (0), coin (1), service (2), volume and similar switches.
/**
 * Whether a switch is closed in this frame.
 *
 * The original asks the I/O board and also a keyboard key for each switch (table `007830E0`). It knows switches
 * 0 to 19 and answers false for higher numbers. Our program replaces the four functions about switches
 * (`port/flow/controls.cpp`): keyboard and controllers stand for the switches 5 to 14, all others are open.
 * @param number  Number of the switch, see the list above.
 * @return True while it is closed.
 * @callers CBooster::Update(), HasHeadphones(), CGameTask::Update(), and the original's test menu and coin box
 */
// EXTERN: GC471 0x00633620
bool SwitchDown(int number);
/**
 * Whether a switch was closed since the last frame. Replaced by our program, see SwitchDown().
 * @param number  Number of the switch.
 * @return True for the one frame in which it closed.
 * @callers CBooster::Update(), AskName()
 */
// EXTERN: GC471 0x006335b0
bool SwitchPressed(int number);
/**
 * Whether a switch was opened since the last frame. Replaced by our program, see SwitchDown().
 *
 * Only the original's coin box and headphone volume ask. Nothing in the decompiled source does.
 * @param number  Number of the switch.
 * @return True for the one frame in which it opened.
 */
// EXTERN: GC471 0x00633540
bool SwitchReleased(int number);
/**
 * Whether a switch was closed since the last frame, or has been held long enough to count again.
 *
 * A held switch counts again after 16 frames and then every 8. CInputManager::IsMenuPressed() repeats faster.
 * Replaced by our program, see SwitchDown().
 * @param number  Number of the switch.
 * @return True in the frames that count.
 * @callers EnterName()
 */
// EXTERN: GC471 0x006334d0
bool SwitchRepeated(int number);

/** Numbers of switches for SwitchDown() and its sisters. */
enum {
    SWITCH_LEFT = 5,               ///< First of the left booster's five, in the order of #BoosterButton.
    SWITCH_RIGHT = 10,             ///< First of the right booster's five.
    SWITCH_HEADPHONE = 18          ///< The vibration is switched on. The name is wrong, headphones are switch 17.
};

/**
 * The bit of a button in ButtonMask::bits.
 * @param button  #LEFT_UP to #RIGHT_BUTTON. The EITHER and BOTH buttons have no bit.
 * @return 1 shifted by the number.
 * @callers ButtonMask::IsDown()
 */
int ButtonBit(int button);

/**
 * Turns a direction into the position of the stick.
 * @param direction  Digit of the number pad, 0 to 9. 0, 5 and numbers from 10 give the middle.
 * @param[out] x     -1 left, 0 middle, 1 right.
 * @param[out] y     -1 up, 0 middle, 1 down.
 * @callers CBooster::Update()
 */
void DirectionToStick(int direction, float* x, float* y);
/**
 * Turns the position of a stick into a direction, the reverse of DirectionToStick().
 * @param x  -1 left, 0 middle, 1 right.
 * @param y  -1 up, 0 middle, 1 down.
 * @return Digit of the number pad, 1 to 9. 5 for the middle and for any other values.
 * @callers CInputDevice::Direction(), CInputManager::Direction(), CInputManager::AnyDirection(), CBooster::Update()
 */
int StickToDirection(float x, float y);

/** The ten switches of both boosters in one frame. 2 bytes. CInputDevice::history holds one per frame. */
class ButtonMask {
public:
    /** Makes a mask with nothing down. */
    ButtonMask();
    /**
     * Copies a mask.
     * @param other  Mask to copy.
     */
    ButtonMask(const ButtonMask& other);
    /** The ten bits, see #bits. */
    unsigned short Bits();
    /**
     * Replaces the bits.
     * @param newBits  One bit per button, #LEFT_UP to #RIGHT_BUTTON.
     * @callers CBooster::Update(), CInputDevice::Repeat()
     */
    void Set(unsigned short newBits);
    /**
     * Adds bits and keeps the others.
     * @param moreBits  Bits to set.
     * @callers CBooster::Update()
     */
    void Add(unsigned short moreBits);
    /**
     * Whether a button is down.
     * @param button  Any #BoosterButton. An EITHER button needs one of its two halves, a BOTH button needs both.
     * @return True if so. False for other numbers.
     * @callers Stick(), CInputDevice::IsDown(), CInputDevice::IsPressed(), CInputDevice::IsReleased(),
     *          CInputDevice::CountHeld()
     */
    bool IsDown(int button);
    /**
     * The position of a stick.
     *
     * If a single stick reports two opposite directions, up wins over down and left over right. For #STICK_EITHER
     * they cancel each other.
     * @param stick   #STICK_LEFT, #STICK_RIGHT or #STICK_EITHER.
     * @param[out] x  -1 left, 0 middle, 1 right.
     * @param[out] y  -1 up, 0 middle, 1 down.
     * @callers CInputDevice::Stick()
     */
    void Stick(int stick, float* x, float* y);

    unsigned short bits;           ///< Bit 0 is #LEFT_UP, bit 9 #RIGHT_BUTTON.
};

/**
 * A pair of boosters with the button states of the last frames. 100 bytes.
 *
 * The base class keeps the history and answers questions about it. CBooster, the only kind left in the program,
 * fills it. CInputManager owns the one object.
 *
 * The history is a ring: a frame is kept at its number modulo the size. A question about a frame that has already
 * been overwritten gets the newer state, without a warning. All questions answer "nothing" while the device is closed.
 */
class CInputDevice {
public:
    /** Makes a closed device without a history. #leftPresses, #rightPresses and #musicDelay are left unset. */
    CInputDevice();
    /** Frees the history. */
    virtual ~CInputDevice() throw();
    /** Starts to accept input. */
    virtual void Open() = 0;
    /** Stops accepting input. */
    virtual void Close() throw() = 0;
    /**
     * Reads the buttons into the history. Called by CInputManager::Update().
     * @param frame  Number of the frame.
     */
    virtual void Update(int frame) = 0;
    /** Drops the history, also its size. CBooster::Clear() makes a new one. */
    virtual void Clear();
    /**
     * The buttons of a frame as bits. Nothing in the decompiled source calls it.
     * @param frame  Number of the frame.
     * @return See ButtonMask::bits. 0 while closed or without a history.
     */
    virtual unsigned short Mask(int frame);
    /**
     * Whether a button went down in a frame.
     *
     * An EITHER button counts when one of its halves was pressed, even if the other was already held. A BOTH button
     * counts when the halves were pressed up to 4 frames apart, in the frame of the second.
     * @param button  Any #BoosterButton.
     * @param frame   Number of the frame.
     * @return True for that one frame.
     * @quirk A BOTH button does not ask whether the first half is still down. Two short taps up to 4 frames apart are
     *        a press of both.
     */
    virtual bool IsPressed(int button, int frame);
    /**
     * Whether a button is down in a frame, see ButtonMask::IsDown().
     * @param button  Any #BoosterButton.
     * @param frame   Number of the frame.
     * @return True if so.
     */
    virtual bool IsDown(int button, int frame);
    /**
     * Whether a button went up in a frame.
     *
     * An EITHER button counts when one of its halves was let go, even if the other is still held. A BOTH button
     * counts when the halves were let go up to 4 frames apart, in the frame of the second.
     * @param button  Any #BoosterButton.
     * @param frame   Number of the frame.
     * @return True for that one frame.
     */
    virtual bool IsReleased(int button, int frame);
    /**
     * The position of a stick in a frame, see ButtonMask::Stick().
     * @param stick   #STICK_LEFT, #STICK_RIGHT or #STICK_EITHER.
     * @param[out] x  -1 left, 0 middle, 1 right.
     * @param[out] y  -1 up, 0 middle, 1 down.
     * @param frame   Number of the frame.
     */
    virtual void Stick(int stick, float* x, float* y, int frame);
    /**
     * How long a button has been down, up to the last update.
     * @param button  Any #BoosterButton.
     * @return Frames, 1 in the frame of the press. 0 while it is up.
     */
    virtual int HeldFrames(int button);

    /** Whether the device accepts input. */
    // EXTERN: GC471 0x0040f500
    bool Opened();
    /** How much later than the song input is judged, in ms, see #delay. Read by CInputManager::Offset(). */
    // EXTERN: GC471 0x0044e940
    int Delay();
    /**
     * Sets #delay.
     * @param milliseconds  Milliseconds, also negative.
     * @callers CInputManager::SetDelay()
     */
    // EXTERN: GC471 0x0040f520
    void SetDelay(int milliseconds);
    /**
     * Sets #musicDelay, which nobody reads.
     * @param milliseconds  Milliseconds, also negative.
     * @callers CInputManager::SetMusicDelay()
     */
    // EXTERN: GC471 0x0044f100
    void SetMusicDelay(int milliseconds);
    /**
     * Where a frame is kept in #history.
     * @param frame  Number of the frame, from 0.
     * @param back   Frames to go back from there, as 0 or a negative number.
     * @return Index into #history, or -1 when there is no history.
     * @callers All functions of this class that read the history, CBooster::Update()
     */
    int Slot(int frame, int back);
    /**
     * Copies the buttons of a frame to the frames after it.
     * @param frame      Number of the frame to copy.
     * @param lastFrame  Last frame to fill. Nothing happens when it is not later than `frame`.
     * @callers CInputManager::SetFrame()
     */
    void Repeat(int frame, int lastFrame);
    /**
     * The direction of a stick in a frame.
     * @param stick  #STICK_LEFT, #STICK_RIGHT or #STICK_EITHER.
     * @param frame  Number of the frame.
     * @return Digit of the number pad, 5 for the middle.
     * @callers CInputManager::Direction(), CInputManager::AnyDirection()
     */
    int Direction(int stick, int frame);
    /**
     * Forgets everything and gives the history another size.
     * @param size  Frames to keep. For a song: its whole length.
     * @callers InputRecorder::InputRecorder()
     */
    void Restart(int size);
    /**
     * Brings #held up to date.
     * @param frame  Number of the frame that was just read.
     * @callers CBooster::Update()
     */
    void CountHeld(int frame);
    /** Switches #guard off and forgets all blocked directions. */
    void GuardOff();
    /** Switches #guard on. */
    void GuardOn();
    /** Switches #demo off. */
    void DemoOff();
    /** Switches #demo on. */
    void DemoOn();

    int leftPresses;               ///< +04 Presses of the left booster's switches since CBooster::Clear(). Counted,
                                   ///< but nothing in the decompiled source reads it.
    int rightPresses;              ///< +08 The same for the right booster.
    bool opened;                   ///< +0C The device accepts input.
    int musicDelay;                ///< +10 JudgeConfig::musicDelay in ms. Kept but never asked for.
    int delay;                     ///< +14 Added to the song's time to get the judging time, in ms. Set for each
                                   ///< song by CTuneGameManager::Start().
    std::vector<ButtonMask> history;                   ///< +18 The ring of frames, see Slot(). 20 frames at first.
                                   ///< Each song gives it its own length, which stays until the next song.
    std::vector<int> held;         ///< +30 Frames that each #BoosterButton has been down, 0 while it is up.
    bool demo;                     ///< +48 Plays random input while nobody touches the boosters. For the machine's
                                   ///< endurance test, TestConfig::agingMode, not for the attract loop's demo.
    bool guard;                    ///< +49 Ignores a stick that springs back, see CBooster::Update(). On in the
                                   ///< menus, off during a song.
    std::vector<std::vector<unsigned> > blocked;       ///< +4C Frames for which a direction is still ignored, by
                                   ///< stick (0 left, 1 right) and digit of the number pad.
};

/** The cabinet's boosters, read from the switches. 104 bytes. Made by CInputManager::CreateDevice(). */
class CBooster : public CInputDevice {
public:
    /** Makes a closed device with 20 frames of history. */
    CBooster();
    /** Closes the device. */
    virtual ~CBooster() throw();
    /** Starts to accept input. The switches themselves need no opening. */
    virtual void Open();
    /** Stops accepting input. */
    virtual void Close() throw();
    /**
     * Reads the switches into the history and counts how long they are held.
     *
     * Two things can change what the switches say:
     * - CInputDevice::demo makes the sticks wander and presses the buttons at random while nothing is touched.
     * - CInputDevice::guard filters a stick that is let go and swings past the middle. While a stick points somewhere,
     *   the opposite direction and its two neighbors are ignored, and for almost JudgeConfig::leverChatter ms after
     *   that. The game's `system.cfg` says 100, which makes 5 frames.
     * @param frame  Number of the frame. If it is not later than #lastFrame, the buttons are added to what is there.
     *               That happens in the first frame after the count went back to 0.
     * @effects Uses `rand()` in demo mode.
     * @quirk The guard blocks single switches, and the neighbors are diagonals of two switches. So a stick held
     *        straight up blocks left and right too, and cannot move on to a diagonal or to the side without a pause.
     */
    virtual void Update(int frame);
    /** Empties the history, back to 20 frames, and counts the presses from 0. */
    virtual void Clear();

    int lastFrame;                 ///< +64 Last frame that was read, -1 before the first.
};

/** Kinds of InputRecorder. */
enum RecorderKind {
    RECORDER_NONE = 0,             ///< Has no device.
    RECORDER_LOCAL = 1             ///< Uses the boosters of this machine.
};

/**
 * Connects a player to a device. 12 bytes.
 *
 * CTuneGameManager::LoadStage() has one made for the player of this machine, see CInputManager::Record(). It records
 * nothing by itself: the device's history, made as long as the song, is the record. The empty cases in its functions
 * show that there once were other kinds.
 */
class InputRecorder {
public:
    /**
     * Connects a player and empties the device's history.
     * @param newPlayer  Player number, from 0.
     * @param size       Frames of history to keep.
     * @param newKind    #RECORDER_LOCAL. Anything else makes a recorder without a device.
     * @callers CInputManager::Record()
     */
    InputRecorder(int newPlayer, int size, int newKind);
    /** Calls Stop(). The device belongs to the CInputManager and stays. */
    ~InputRecorder();
    /** Does nothing for the kinds that are left. */
    void Stop();
    /**
     * Does nothing for the kinds that are left.
     * @param frame  Number of the frame.
     * @callers CInputManager::Update()
     */
    void Update(int frame);
    /** Whether the recorder can be used: true for #RECORDER_LOCAL. */
    bool Ready();
    /** Number of the player it belongs to. */
    // EXTERN: GC471 0x0040b760
    int Player();
    /** A #RecorderKind. */
    // EXTERN: GC471 0x00440d50
    int Kind();
    /** The player's device, or NULL for #RECORDER_NONE. */
    // EXTERN: GC471 0x004367f0
    CInputDevice* Device();

    int player;                    ///< Player number, from 0.
    int kind;                      ///< +04 A #RecorderKind.
    CInputDevice* device;          ///< +08 The boosters. Not owned.
};

/**
 * The program's input. 36 bytes. There is one, see Inputs().
 *
 * There are two sets of questions. Those with a player go through that player's InputRecorder. Only the judge uses
 * them, and they find nothing outside a song. The others, with "Any" in the name, go straight to the boosters and
 * serve the menus. In both, frame -1 means the current one.
 *
 * Other files know this class as `InputSet`.
 */
class CInputManager {
public:
    /** Makes the boosters, see Create(). */
    CInputManager();
    /** Closes everything and deletes recorders and boosters. */
    ~CInputManager();

    /**
     * How much later than the song a player's input is judged, see CInputDevice::delay.
     * @param player  Player number, from 0.
     * @return Milliseconds, 0 for a player without a recorder.
     * @callers Judge::Update()
     */
    int Offset(int player);
    /**
     * The direction of a player's stick.
     * @param player   Player number, from 0.
     * @param stick    #STICK_LEFT, #STICK_RIGHT or #STICK_EITHER.
     * @param atFrame  Number of the frame, -1 for the current one.
     * @return Digit of the number pad. 5 for the middle and for a player without a recorder.
     * @callers Judge::IsFlicked()
     */
    int Direction(int player, int stick, int atFrame);
    /**
     * How long a player's button has been down.
     * @param player   Player number, from 0.
     * @param button   Any #BoosterButton.
     * @param atFrame  Not used. The answer is always for the last update.
     * @return Frames, 1 in the frame of the press. 0 while it is up.
     * @callers Judge::IsFlicked()
     */
    unsigned HeldFrames(int player, unsigned button, int atFrame);
    /**
     * Whether a player's button is down.
     * @param player   Player number, from 0.
     * @param button   Any #BoosterButton.
     * @param atFrame  Number of the frame, -1 for the current one.
     * @return True if so. False for a player without a recorder.
     * @callers Judge::IsFlicked(), Judge::UpdateHold()
     */
    bool IsDown(int player, unsigned button, int atFrame);
    /**
     * Whether a player's button went down, see CInputDevice::IsPressed().
     * @param player   Player number, from 0.
     * @param button   Any #BoosterButton.
     * @param atFrame  Number of the frame, -1 for the current one.
     * @return True for the one frame of the press. False for a player without a recorder.
     * @callers Judge::PressTap(), Judge::UpdateFreeTap(), Judge::UpdateBeat(), Judge::UpdateScratch(),
     *          Judge::UpdateHold()
     */
    bool IsPressed(int player, unsigned button, int atFrame);

    /**
     * The direction of a stick, without asking for a player.
     *
     * Only the original's debug display in Judge::Update() asks, which our source leaves out.
     * @param stick    #STICK_LEFT, #STICK_RIGHT or #STICK_EITHER.
     * @param atFrame  Number of the frame, -1 for the current one.
     * @return Digit of the number pad, 5 for the middle.
     * @callers Judge::Update()
     */
    int AnyDirection(int stick, int atFrame);
    /**
     * Whether a button went down, see CInputDevice::IsPressed(). The usual question of the menus.
     * @param button   Any #BoosterButton.
     * @param atFrame  Number of the frame, -1 for the current one.
     * @return True for the one frame of the press.
     * @callers The menus, in many places
     */
    bool IsAnyPressed(int button, int atFrame);
    /**
     * Whether a button is down.
     * @param button   Any #BoosterButton.
     * @param atFrame  Number of the frame, -1 for the current one.
     * @return True if so.
     * @callers The song list, CabinetLights::ShowNotes(), and the original's test menu
     */
    bool IsAnyDown(int button, int atFrame);
    /**
     * Whether a button went up, see CInputDevice::IsReleased().
     *
     * Only the original's debug display in Judge::Update() asks, which our source leaves out.
     * @param button   Any #BoosterButton.
     * @param atFrame  Number of the frame, -1 for the current one.
     * @return True for the one frame of the release.
     * @callers Judge::Update()
     */
    bool IsAnyReleased(int button, int atFrame);
    /**
     * Whether a button went down or repeats because it is held. For moving through lists.
     *
     * A held button repeats 18 frames after the press and then every 3 frames.
     * @param button  Any #BoosterButton.
     * @return True in the frames that count.
     * @callers The menus, CPanel_Message::Update()
     */
    bool IsMenuPressed(int button);
    /** Lets every movement of the sticks through. Called by CGameTask::Update() when a song starts. */
    void GuardOff();
    /**
     * Ignores sticks that spring back, see CBooster::Update().
     * @callers CGameTotalTask::Update() when the attract loop, the start screen or a game begins, CGameTask::Update()
     *          after a song
     */
    void GuardOn();
    /** Ends the random input. The original's main step (`00638EC0`) calls it in every frame without the test. */
    void DemoOff();
    /**
     * Starts random input, see CInputDevice::demo.
     *
     * The original's main step (`00638EC0`) calls it in every frame while TestConfig::agingMode is 1. Our program
     * leaves that out, so nothing calls it.
     */
    void DemoOn();
    /**
     * Sets how much later than the song input is judged.
     * @param milliseconds  JudgeConfig::inputDelay, plus a correction of the song's own.
     * @callers CTuneGameManager::Start(), and once at startup
     */
    void SetDelay(int milliseconds);
    /**
     * Hands over JudgeConfig::musicDelay, which nobody asks for again. Called once at startup.
     * @param milliseconds  Milliseconds, also negative.
     */
    void SetMusicDelay(int milliseconds);

    /**
     * Sets the number of the current frame.
     *
     * CTuneGameManager::Run() sets it to 0 when a song starts, and in each step to the song's own frame number.
     * Frames that are skipped get the buttons of the last one.
     * @param newFrame  New number.
     * @callers Clear(), CTuneGameManager::Run()
     */
    void SetFrame(int newFrame);
    /**
     * Asks all recorders whether they are ready, and forgets the answer.
     * @return Always false. CTuneGameManager::Run() ignores it.
     * @quirk The result starts as false and nothing ever makes it true.
     */
    bool StartRecorders();
    /**
     * Counts one frame and files the switches under its number.
     *
     * Called once a frame, after all tasks. So they see a press one frame after the switch closed.
     */
    void Update();
    /** Reads once more, sets the frame to 0 and empties the history. Called by Open(). */
    void Clear();
    /** Closes the boosters. Called by the destructor. */
    void Close();
    /** Opens the boosters and empties the history. Called by Inputs() when the manager is closed. */
    void Open();
    /**
     * Deletes all recorders, so that no player has input any more.
     * @callers CTuneGameManager::LoadStage(), CTuneGameManager::Run() after a song, CTuneGameManager::Free(), and
     *          the destructor
     */
    void DropRecorders();
    /**
     * Lets a player use the boosters and starts a new history.
     * @param player  Player number, from 0.
     * @param frames  Frames of history to keep.
     * @return True when the player has a recorder now. False while the manager is closed.
     * @callers CTuneGameManager::LoadStage()
     */
    bool Record(int player, int frames);
    /**
     * Makes a new CBooster and opens it.
     * @param[in,out] out  The device. An old one is closed and deleted. NULL does nothing.
     * @callers Create()
     */
    void CreateDevice(CInputDevice** out);
    /**
     * Makes the boosters if there are none.
     * @return Whether the manager is open. Always false when the constructor calls it, because only Open() sets
     *         that. The constructor ignores it.
     * @callers CInputManager()
     */
    bool Create();
    /** Whether input is accepted, see #opened. */
    // EXTERN: GC471 0x004010d0
    bool Opened();
    /** The boosters. */
    // EXTERN: GC471 0x00440d50
    CInputDevice* Device();

    int frame;                     ///< Number of the current frame. During a song: frames since its start.
    CInputDevice* device;          ///< +04 The boosters. Owned.
    std::vector<InputRecorder*> recorders;             ///< +08 One for each player who uses this machine's boosters.
                                   ///< Owned. Empty outside a song.
    bool opened;                   ///< +20 Input is accepted. Everything else answers "nothing" while it is false.
};
/** The program's input. The first call makes it, and every call opens it if it is closed. */
CInputManager* Inputs();
