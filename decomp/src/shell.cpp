/**
 * @file
 * The program around the game: memory, the developers' stopwatches, CAppMother and the program's single objects.
 *
 * Our program does not use this file. It takes memory from the C library, has no stopwatches, and `port/flow/main.cpp`
 * does the work of CAppMother without the cabinet's checks. The original's functions around it, such as `MainStep`
 * (`00638EC0`), are not decompiled. What is said about them here was read in the binary.
 */
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "flow.h"
#include "game.h"
#include "draw.h"
#include "selectmusic.h"

// ---- Memory

/** The 16 bytes in front of every block of memory. */
struct MemoryHead {
    int size;                      ///< Size of the block in bytes, without this head.
    BOOL locked;                   ///< +04 Windows keeps the block in memory and never moves it to the disk.
    int unused[2];                 ///< Never set. They only keep the block's address divisible by 16.
};
/** Bytes in use that are locked in memory. Shown among the developers' statistics. */
// GLOBAL: GC471 0x007f23e4
static int lockedBytes;
/** Bytes in use that Windows did not lock. Shown there too. */
// GLOBAL: GC471 0x007f23e8
static int otherBytes;

extern "C" {
/**
 * Takes memory at an address that can be divided by a number. A function of the C library.
 * @param size       Bytes.
 * @param alignment  The number, a power of 2.
 * @return The memory, or NULL.
 */
// EXTERN: GC471 0x005056e9 __aligned_malloc
void* __cdecl _aligned_malloc(size_t size, size_t alignment);
/**
 * Frees memory of `_aligned_malloc`. A function of the C library.
 * @param block  The memory, or NULL.
 */
// EXTERN: GC471 0x005056cf __aligned_free
void __cdecl _aligned_free(void* block);
}

/**
 * Frees a block of TakeMemory().
 * @param block  The block. NULL does nothing.
 */
// FUNCTION: GC471 0x0063bb50
static void FreeMemory(void* block)
{
    MemoryHead* head = (MemoryHead*)block;
    if (head) {
        head--;
        int size = head->size;
        if (head->locked) {
            lockedBytes -= size;
            VirtualUnlock(head, size + sizeof(MemoryHead));
        } else {
            otherBytes -= size;
        }
        _aligned_free(head);
    }
}

/**
 * Takes a block of memory, asks Windows to lock it, and counts its size.
 *
 * All `new` of the original end up here. Blocks of more than 1 MB (`0x100000`) are reported to a debugger.
 * @param size  Bytes.
 * @return The block, at an address that can be divided by 16. NULL when there is no memory.
 */
// FUNCTION: GC471 0x0063bbc0
static void* TakeMemory(size_t size)
{
    if (size > 0x100000) {
        OutputDebugStringA("Big size alloc\n");
    }
    MemoryHead* head = (MemoryHead*)_aligned_malloc(size + sizeof(MemoryHead), 16);
    if (!head) {
        return NULL;
    }
    head->size = size;
    head->locked = VirtualLock(head, size + sizeof(MemoryHead));
    if (head->locked) {
        lockedBytes += size;
    } else {
        otherBytes += size;
    }
    return head + 1;
}

/**
 * Asks Windows to keep 256 MB of the program in memory, which TakeMemory() needs to lock its blocks.
 *
 * The original does this first of all, in `StartProgram` (`0063C360`).
 * @return TRUE if Windows agreed.
 */
// FUNCTION: GC471 0x0063bc50
BOOL KeepInMemory()
{
    BOOL done = FALSE;
    HANDLE process = GetCurrentProcess();
    if (process) {
        SIZE_T theSmallest = 0x10000000;
        SIZE_T biggest = 0x10000000;
        if (SetProcessWorkingSetSize(process, theSmallest, biggest)) {
            done = TRUE;
        }
    }
    if (done) {
        OutputDebugStringA("ChangeWorkingSet succeed!\n");
    } else {
        OutputDebugStringA("ChangeWorkingSet faild!\n");
    }
    return done;
}

/**
 * Frees an array, see FreeMemory().
 * @param block  The memory, or NULL.
 */
// FUNCTION: GC471 0x0063bcc0 ??_V@YAXPAX@Z
void operator delete[](void* block)
{
    FreeMemory(block);
}

/**
 * Takes memory for an array, see TakeMemory().
 * @param size  Bytes.
 * @return The memory. NULL when there is none, where the standard would throw.
 */
// FUNCTION: GC471 0x0063bce0 ??_U@YAPAXI@Z
void* operator new[](size_t size)
{
    return TakeMemory(size);
}

/**
 * Frees an object, see FreeMemory().
 * @param block  The memory, or NULL.
 */
// FUNCTION: GC471 0x0063bd00 ??3@YAXPAX@Z
void operator delete(void* block)
{
    FreeMemory(block);
}

/**
 * Takes memory for an object, see TakeMemory().
 * @param size  Bytes.
 * @return The memory. NULL when there is none, where the standard would throw.
 */
// FUNCTION: GC471 0x0063bd20 ??2@YAPAXI@Z
void* operator new(size_t size)
{
    return TakeMemory(size);
}

// ---- Stopwatches, for the developers' statistics

/**
 * A clock made of Windows' performance counter. 48 bytes.
 *
 * Counter and frequency are both divided by 1000 before use, so a time is exact to 1000 ticks of the counter, 0.1 ms on
 * most computers.
 */
class CMwTimerFrequency {
public:
    /** Starts at 0. */
    CMwTimerFrequency();
    /** Does nothing. */
    virtual ~CMwTimerFrequency();
    /** Starts at 0 again. */
    void Restart();
    /** Seconds since the start. */
    float Now();

    LARGE_INTEGER frequency;       ///< +08 Ticks of the counter in a second, divided by 1000.
    LARGE_INTEGER start;           ///< +10 Counter at the start, divided by 1000.
    LARGE_INTEGER last;            ///< +18 The same as #start. Nothing reads it.
    LARGE_INTEGER now;             ///< +20 The same as #start. Nothing reads it.
    float seconds;                 ///< +28 Always 0. Nothing reads it.
    float total;                   ///< +2C Always 0. Nothing reads it.
};

// FUNCTION: GC471 0x00579ec0
float CMwTimerFrequency::Now()
{
    LARGE_INTEGER time;
    QueryPerformanceCounter(&time);
    time.QuadPart /= 1000;
    double result = (double)(time.QuadPart - start.QuadPart) / frequency.QuadPart;
    return (float)result;
}

// FUNCTION: GC471 0x00579f20
void CMwTimerFrequency::Restart()
{
    QueryPerformanceFrequency(&frequency);
    frequency.QuadPart /= 1000;
    QueryPerformanceCounter(&start);
    start.QuadPart /= 1000;
    now = start;
    last = now;
    seconds = 0.0f;
    total = 0.0f;
}

// FUNCTION: GC471 0x00579fc0
CMwTimerFrequency::~CMwTimerFrequency()
{
}

// FUNCTION: GC471 0x00579fe0
CMwTimerFrequency::CMwTimerFrequency()
{
    Restart();
}

/** The clock of all stopwatches. Starts again in every frame, with CMwProfiler::Restart(). */
// GLOBAL: GC471 0x00820870
static CMwTimerFrequency stopwatch;

/** The time one part of the program took in this frame. 56 bytes. Made by StartProfile(). */
struct ProfileEntry {
    bool used;                     ///< The entry is in use. The first unused one ends the list.
    char name[32];                 ///< +01 Name of the part.
    int open;                      ///< +24 Started and not ended yet. Nothing in the decompiled source reads it.
    int count;                     ///< +28 Times it was started. Nothing in the decompiled source reads it.
    float start;                   ///< +2C When it was last started, in seconds of the stopwatch.
    float time;                    ///< +30 Time it took so far, in seconds.
    unsigned char color[4];        ///< +34 Red, green, blue and alpha. Nothing in the decompiled source reads it.
};
/**
 * The developers' statistics: how long the parts of a frame take.
 *
 * Only works with `DebugProfiler` in `debug.cfg` (TestConfig::unknown08). At the beginning of each frame the original
 * then writes the times into the log and starts over (`0063BD40`).
 */
class CMwProfiler {
public:
    /** Leaves #entries unset. The only object is a global one, where that is NULL. */
    // EXTERN: GC471 0x004046a0
    CMwProfiler() {}
    /** Does nothing. Close() frees the entries. */
    // EXTERN: GC471 0x004046f0
    virtual ~CMwProfiler() {}
    /** The 16 entries, or NULL while the statistics are off. */
    ProfileEntry* Entries();
    /** How many entries are in use, 0 to 16. */
    int Count();
    /** Empties the entries and starts the stopwatch at 0. */
    void Restart();
    /** Switches the statistics off. Called at the end of the program. */
    void Close();
    /** Switches the statistics on. Called at the start of the program. */
    void Open();

    ProfileEntry* entries;         ///< +04 The 16 entries, or NULL.
};
/** The program's CMwProfiler. */
// FUNCTION: GC471 0x00404710
inline CMwProfiler* Profiler()
{
    // EXTERN: GC471 0x007da688 ??_B?1??Profiler@@YAPAVCMwProfiler@@XZ@51
    static CMwProfiler
        // EXTERN: GC471 0x007da68c ?profiler@?1??Profiler@@YAPAVCMwProfiler@@XZ@4V2@A
        profiler;
    // EXTERN: GC471 0x006a9f40 ??__Fprofiler@?1??Profiler@@YAPAVCMwProfiler@@XZ@YAXXZ
    return &profiler;
}

// FUNCTION: GC471 0x0057a330
ProfileEntry* CMwProfiler::Entries()
{
    return entries;
}

// FUNCTION: GC471 0x0057a350
int CMwProfiler::Count()
{
    int count = 0;
    if (entries) {
        while (count < 16 && entries[count].used) {
            count++;
        }
    }
    return count;
}

// FUNCTION: GC471 0x0057a3a0
void CMwProfiler::Restart()
{
    if (entries) {
        for (int i = 0; i < 16; i++) {
            entries[i].used = false;
        }
    }
    stopwatch.Restart();
}

// FUNCTION: GC471 0x0057a3f0
void CMwProfiler::Close()
{
    if (entries) {
        delete[] entries;
        entries = NULL;
    }
}

// FUNCTION: GC471 0x0057a430
void CMwProfiler::Open()
{
    entries = new ProfileEntry[16];
    Restart();
}

/**
 * Ends the time of a part and adds it to its entry. Does nothing for an unknown name or while the statistics are off.
 * @param name  Name given to StartProfile().
 * @callers CMwProfile::~CMwProfile()
 */
// FUNCTION: GC471 0x0057a460
void EndProfile(const char* name)
{
    ProfileEntry* entries = Profiler()->Entries();
    if (entries) {
        int i = 0;
        while (i < 16 && entries[i].used) {
            if (strcmp(entries[i].name, name) == 0) {
                float now = stopwatch.Now();
                entries[i].open--;
                entries[i].time += now - entries[i].start;
                return;
            }
            i++;
        }
    }
}

/**
 * Starts the time of a part. Does nothing while the statistics are off.
 * @param name   Name of the part, up to 31 characters. The first use in a frame makes an entry.
 * @param red    Color of the entry, 0 to 255. Only the first use counts.
 * @param green  0 to 255.
 * @param blue   0 to 255.
 * @param alpha  0 to 255.
 * @callers CMwProfile::CMwProfile()
 * @quirk A 17th name in one frame is written behind the 16 entries.
 */
// FUNCTION: GC471 0x0057a580
void StartProfile(const char* name, unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha)
{
    ProfileEntry* entries = Profiler()->Entries();
    if (entries) {
        int i = 0;
        while (i < 16 && entries[i].used) {
            if (strcmp(entries[i].name, name) == 0) {
                ++entries[i].open;
                ++entries[i].count;
                entries[i].start = stopwatch.Now();
                return;
            }
            ++i;
        }
        entries[i].used = true;
        strcpy_s(entries[i].name, 32, name);
        entries[i].open = 1;
        entries[i].count = 1;
        entries[i].start = stopwatch.Now();
        entries[i].time = 0.0f;
        entries[i].color[0] = red;
        entries[i].color[1] = green;
        entries[i].color[2] = blue;
        entries[i].color[3] = alpha;
    }
}

/** Measures a part of the program for as long as the object exists. 36 bytes. The same as DrawMarker in `draw.h`. */
class CMwProfile {
public:
    /**
     * Starts the time, see StartProfile().
     * @param newName  Name of the part, up to 31 characters.
     * @param red      Color of the entry, 0 to 255.
     * @param green    0 to 255.
     * @param blue     0 to 255.
     * @param alpha    0 to 255.
     * @callers CTuneGameManager::Run(), CTuneGameManager::Draw()
     */
    CMwProfile(const char* newName, unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha);
    /** Ends the time, see EndProfile(). */
    virtual ~CMwProfile();

    char name[32];                 ///< +04 Name of the part.
};

// FUNCTION: GC471 0x0057a750
CMwProfile::~CMwProfile()
{
    EndProfile(name);
}

// FUNCTION: GC471 0x0057a780
CMwProfile::CMwProfile(const char* newName, unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha)
{
    strcpy_s(name, 32, newName);
    StartProfile(name, red, green, blue, alpha);
}

// ---- Tells the engine what to do while the display is lost

/** Somebody whom the engine tells when Direct3D has lost the display. `gw::GWSystemEventDXReset`, not decompiled. */
class DeviceLostHandler {
public:
    /**
     * Enters itself in the engine's list.
     * @param order  Place in the list, low numbers first.
     */
    // EXTERN: GC471 0x004064b0
    DeviceLostHandler(int order);
    /**
     * Called when the display is lost.
     * @param device  The Direct3D device.
     */
    virtual void Lost(void* device) = 0;
    /** Leaves the engine's list. */
    // EXTERN: GC471 0x004048a0
    virtual ~DeviceLostHandler();
};
/** Records a lost display in the cabinet's list of errors. There is one. */
class CCheckDeviceLost : public DeviceLostHandler {
public:
    /** Enters itself in the engine's list, in front. */
    CCheckDeviceLost() : DeviceLostHandler(0) {}
    /**
     * Records error `0x800` and waits until it is stored. The program stands still meanwhile.
     * @param device  Not used.
     */
    virtual void Lost(void* device);
    /** Leaves the engine's list. */
    // EXTERN: GC471 0x00401410
    virtual ~CCheckDeviceLost() {}
};
/**
 * Records an error with date and time in the cabinet's list of the last 20, and begins to store the list.
 *
 * The working name is wrong: nothing is shown. The operator finds the list in the test mode. Not decompiled, and our
 * program does nothing here.
 * @param error  Number of the error, such as `0x302`.
 * @callers CCheckDeviceLost::Lost()
 */
// EXTERN: GC471 0x00576a00
void ShowError(int error);
/**
 * Whether the cabinet's stored data have been written completely.
 *
 * The working name is wrong: it has nothing to do with the display. The test mode asks the same after storing its
 * settings. Not decompiled.
 * @return Not 0 when nothing is being written any more.
 * @callers CCheckDeviceLost::Lost()
 */
// EXTERN: GC471 0x00576680
int DisplayIsBack();

/** The program's only CCheckDeviceLost. */
// GLOBAL: GC471 0x007f25bc
static CCheckDeviceLost deviceLost;

// FUNCTION: GC471 0x0065aba0
void CCheckDeviceLost::Lost(void* device)
{
    ShowError(0x800);
    while (!DisplayIsBack()) {
        Sleep(0);
    }
    OutputDebugStringA("DeviceLost\n");
}

// ---- The program

/** Any object of which this file only needs to know that it can be deleted. */
class Deletable {
public:
    /** Deletes the object. */
    virtual ~Deletable();
};
/**
 * The program as the cabinet sees it: start, game, error screen and test mode. 140 bytes. There is one.
 *
 * `MainStep` (`00638EC0`) runs it once per frame. It is not decompiled, so most fields are only set to 0 here. In our
 * program `port/flow/main.cpp` starts the same tasks in the same order, without error screen and test mode.
 *
 * | Phase | What happens |
 * |---|---|
 * | 0 | Checks the cabinet, starts CCommon2DTask, CCommon3DTask and CGameTotalTask |
 * | 2 | The game runs. Looks for errors and for the test switch |
 * | 3 | An error was found. The game is over, and after 30 frames the error screen comes |
 * | 4 | The test switch was pressed. The game is over, 45 frames "please wait" |
 * | 5 | The test mode |
 * | 6 | Reads the operator's settings again. Then End() and everything from the beginning |
 */
class CAppMother {
public:
    /** Sets everything to 0 and reads whether the machine is to play alone, see `agingMode`. */
    CAppMother();
    /** Does nothing. */
    virtual ~CAppMother();
    /**
     * Ends the game with all its tasks and starts over at phase 0.
     *
     * Used when the test mode is left and at the end of the program.
     */
    void End();

    int phase;                     ///< +04 See the table above. 1 does not exist.
    int step;                      ///< +08 Step within the phase, from 1.
    int errors;                    ///< +0C Errors that are not shown yet. Bit n belongs to number n of #errorCodes.
    int errorCodes[9];             ///< +10 Numbers for the error screen, such as `0x302`. 0 for none.
    int wait;                      ///< +34 Frames left to wait in phases 3 to 5.
    int tries;                     ///< +38 Frames in which the test switch has been closed. 3 in a row open the test
                                   ///< mode. The working name is wrong.
    bool restart;                  ///< +3C An error was made up, see IsUnlucky(). The error screen then also shows the
                                   ///< cabinet's id. The working name is wrong.
    Deletable* screen;             ///< +40 The coin box, a CCoin. The working name is wrong.
    gw::GWTask* common2D;          ///< +44 CCommon2DTask, NULL before it is started and in the test mode.
    gw::GWTask* common3D;          ///< +48 CCommon3DTask, the same.
    CSeqTaskBase* game;            ///< +4C CGameTotalTask, NULL while no game runs.
    int unknown50;                 ///< The test mode's main object, freed by StopHardware(). Not used here.
    Deletable* checks[5];          ///< +54 What the test mode works with: text, pictures, input, effects and music.
                                   ///< NULL outside of it.
    int warning;                   ///< +68 On the error screen and in the test mode, while the I/O board does not
                                   ///< answer: frames until the card reader is started again, 180 each time. The
                                   ///< working name is wrong.
    const char** texts;            ///< +6C Font and texts for #announcements.
    int announcements[6];          ///< +70 Numbers of running texts about the network's state, from
                                   ///< CCommon2DTask::AddAnnouncement(). At most one is shown. -1 before they are made.
    Deletable* loader;             ///< +88 Sends the cabinet's settings to the server, a `CNesysUploadConfig`. Only
                                   ///< exists during phase 0.
};
/** The machine plays on its own, to test it for days. From `AgingMode` in `debug.cfg`. */
// GLOBAL: GC471 0x007f2438
static BOOLEAN agingMode;

// FUNCTION: GC471 0x006389c0
CAppMother::~CAppMother()
{
}

/** For IsUnlucky(): chances in 268,435,456 (2 to the power of 28), by level. */
// GLOBAL: GC471 0x006f7768
static const unsigned kOdds[11] = { 0, 0, 0, 256, 384, 512, 640, 768, 1024, 2048, 4096 };

/**
 * Decides whether to make up an error, as a protection against forgotten switches of the developers.
 *
 * `MainStep` asks in every frame of the game if one of seven settings is not 0. They are listed in `game.h`. A yes
 * shows one of six errors as if the hardware had failed. In our program this does not exist.
 * @param time  A number that the cabinet's bookkeeping keeps. Up to 191 the answer is always no. From 640 on it is yes
 *              once in 65,536 frames, about 18 minutes.
 * @return True for an error.
 * @unsure What `time` counts. It is the field at +C0 of the bookkeeping, read by `00576650`.
 */
// FUNCTION: GC471 0x006389e0
bool IsUnlucky(int time)
{
    int level;
    if (time >> 6 < 10) {
        level = time >> 6;
    } else {
        level = 10;
    }
    if ((RandomNumber() & 0xfffffff) < kOdds[level]) {
        return true;
    }
    return false;
}

// FUNCTION: GC471 0x00638ab0
CAppMother::CAppMother()
    : phase(0), step(1), errors(0)
{
    for (int i = 0; i < 9; i++) {
        errorCodes[i] = 0;
    }
    wait = 0;
    tries = 0;
    restart = false;
    screen = NULL;
    common2D = NULL;
    common3D = NULL;
    game = NULL;
    unknown50 = 0;
    checks[0] = NULL;
    checks[1] = NULL;
    checks[2] = NULL;
    checks[3] = NULL;
    checks[4] = NULL;
    warning = 0;
    for (int j = 0; j < 6; j++) {
        announcements[j] = -1;
    }
    loader = NULL;
    agingMode = Test()->agingMode == 1;
}

/** Turns the cabinet's lamps off and frees them, see CabinetLights::Drop(), and clears an output of the I/O board. */
// EXTERN: GC471 0x0066cb40
void StopCabinet();
/** Frees the main object of the test mode, if there is one. The working name is misleading. Not decompiled. */
// EXTERN: GC471 0x00576c20
void StopHardware();

/**
 * Ends a task and forgets it. NULL does nothing.
 * @param task  Variable with the task.
 */
#define REMOVE_TASK(task) if (task) { (task)->Remove(); EndTask(task); } (task) = NULL;
/**
 * Deletes an object and forgets it. NULL does nothing.
 * @param p  Variable with the object.
 */
#define DELETE(p) if (p) { delete (p); (p) = NULL; }

// FUNCTION: GC471 0x00638be0
void CAppMother::End()
{
    StopCabinet();
    if (game) {
        game->Kill();
    }
    game = NULL;
    REMOVE_TASK(common3D);
    REMOVE_TASK(common2D);
    DELETE(screen);
    StopHardware();
    DELETE(checks[0]);
    DELETE(checks[1]);
    DELETE(checks[2]);
    DELETE(checks[3]);
    DELETE(checks[4]);
    phase = 0;
    step = 1;
    errors = 0;
    for (int i = 0; i < 9; i++) {
        errorCodes[i] = 0;
    }
    wait = 0;
    tries = 0;
    restart = false;
    warning = 0;
    DELETE(loader);
}

// ---- The objects of the program

// FUNCTION: GC471 0x0063bae0 _time

/// Starts `rand()` with the clock. SeedRandom() starts the other random numbers.
///
/// In the original this is a part of `StartProgram` (`0063C360`). It only stands here for the library's `time()`.
void StartRandom()
{
    srand((unsigned)time(NULL));
}

/** The version of the game, see Region(). `StartProgram` sets it from the registry value `Country`. */
// GLOBAL: GC471 0x007f23ec
static int region;
/** The developers' log, see Window(). Not a window, in spite of the name. NULL without `DebugProfiler`. */
// GLOBAL: GC471 0x007f23f0
static MainWindow* window;
struct Machine;
/** The network service, see ThisMachine(). Made by `StartGame` (`0063CD60`). */
// GLOBAL: GC471 0x007f2400
static Machine* machine;
class LinkPlay;
/** The link to other cabinets, see Link(). Made by `StartGame`. */
// GLOBAL: GC471 0x007f2404
static LinkPlay* linkPlay;
/** The player's records and the network, a CNesysCommTask. See CurrentSession(). */
// GLOBAL: GC471 0x007f2410
static Session* session;

// FUNCTION: GC471 0x0063bb00
Session* CurrentSession()
{
    return session;
}

// FUNCTION: GC471 0x0063bb10
LinkPlay* Link()
{
    return linkPlay;
}

// FUNCTION: GC471 0x0063bb20
Machine* ThisMachine()
{
    return machine;
}

// FUNCTION: GC471 0x0063bb30
MainWindow* Window()
{
    return window;
}

// FUNCTION: GC471 0x0063bb40
int Region()
{
    return region;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00401430 ??_GCCheckDeviceLost@@UAEPAXI@Z
// FUNCTION: GC471 0x00406fc0 ??_GCAppMother@@UAEPAXI@Z
// FUNCTION: GC471 0x0044a220 ??_GCMwTimerFrequency@@UAEPAXI@Z
// FUNCTION: GC471 0x0044a1c0 ??_GCMwProfile@@UAEPAXI@Z
// FUNCTION: GC471 0x004046c0 ??_GCMwProfiler@@UAEPAXI@Z
// FUNCTION: GC471 0x004013e0 ??0CCheckDeviceLost@@QAE@XZ
