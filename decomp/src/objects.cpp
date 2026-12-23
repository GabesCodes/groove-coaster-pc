/**
 * @file
 * Objects the program has only one of, small functions of classes that have no file of their own, and random numbers.
 *
 * Tune(), Models(), Signs(), Subtitles() and Sparks() make their object when they are first called and delete it when
 * the program ends.
 */
#include <windows.h>
#include <d3d9.h>
#include <time.h>
#include "tune.h"
#include "judge.h"
#include "game.h"
#include "signs.h"
#include "setup.h"
#include "resource.h"
#include "d3dx.h"

// FUNCTION: GC471 0x00401340
CTuneGameManager* Tune()
{
    // EXTERN: GC471 0x007d7970 ?$S1@?1??Tune@@YAPAVCTuneGameManager@@XZ@4IA
    static CTuneGameManager
        // EXTERN: GC471 0x007d7978 ?manager@?1??Tune@@YAPAVCTuneGameManager@@XZ@4V2@A
        manager;
    // EXTERN: GC471 0x006a9f10 ??__Fmanager@?1??Tune@@YAPAVCTuneGameManager@@XZ@YAXXZ
    return &manager;
}

// FUNCTION: GC471 0x00412230
StageData* StageSet::Current()
{
    return ((CTuneGameManager*)this)->stage;
}

// FUNCTION: GC471 0x00412250
Judge* CTuneGameManager::Find(unsigned player)
{
    if (player < judges.size()) {
        return judges[player];
    }
    return NULL;
}

// FUNCTION: GC471 0x004380e0
ScoreState* CTuneGameManager::Score(unsigned player)
{
    if (player < scores.size()) {
        return scores[player];
    }
    return NULL;
}

// FUNCTION: GC471 0x004410b0
int CTuneGameManager::Difficulty()
{
    return Options()->difficulty;
}

// FUNCTION: GC471 0x005ce4c0
int Difficulty()
{
    return Tune()->Difficulty();
}

// The avatar a player has chosen.
// FUNCTION: GC471 0x005ce490
ItemData* FindItem(int player)
{
    return Avatars()->Find(PlayerOf(player)->AvatarId());
}

// FUNCTION: GC471 0x004385a0 ??1MarkSprites@@QAE@XZ
MarkSprites::~MarkSprites()
{
}

// FUNCTION: GC471 0x00436cc0
ModelStore* Models()
{
    // EXTERN: GC471 0x0082e508 ?$S2@?1??Models@@YAPAVModelStore@@XZ@4IA
    static ModelStore
        // EXTERN: GC471 0x0082e50c ?store@?1??Models@@YAPAVModelStore@@XZ@4V2@A
        store;
    // EXTERN: GC471 0x006aa3e0 ??__Fstore@?1??Models@@YAPAVModelStore@@XZ@YAXXZ
    return &store;
}

// FUNCTION: GC471 0x00436e10
Prop::Prop()
{
}

// FUNCTION: GC471 0x00438150
SignSet* Signs()
{
    // EXTERN: GC471 0x0082e530 ?$S3@?1??Signs@@YAPAVSignSet@@XZ@4IA
    static SignSet
        // EXTERN: GC471 0x0082e538 ?signs@?1??Signs@@YAPAVSignSet@@XZ@4V2@A
        signs;
    // EXTERN: GC471 0x006aa3f0 ??__Fsigns@?1??Signs@@YAPAVSignSet@@XZ@YAXXZ
    return &signs;
}

// FUNCTION: GC471 0x004381d0
SubtitleSet* Subtitles()
{
    // EXTERN: GC471 0x0082ebcc ?$S4@?1??Subtitles@@YAPAVSubtitleSet@@XZ@4IA
    static SubtitleSet
        // EXTERN: GC471 0x0082ebd0 ?texts@?1??Subtitles@@YAPAVSubtitleSet@@XZ@4V2@A
        texts;
    // EXTERN: GC471 0x006aa400 ??__Ftexts@?1??Subtitles@@YAPAVSubtitleSet@@XZ@YAXXZ
    return &texts;
}

// FUNCTION: GC471 0x00438250
SparkSet::SparkSet()
{
}

// FUNCTION: GC471 0x004382c0
SparkSet* Sparks()
{
    // EXTERN: GC471 0x0082ebf8 ?$S5@?1??Sparks@@YAPAVSparkSet@@XZ@4IA
    static SparkSet
        // EXTERN: GC471 0x0082ec00 ?all@?1??Sparks@@YAPAVSparkSet@@XZ@4V2@A
        all;
    // EXTERN: GC471 0x006aa410 ??__Fall@?1??Sparks@@YAPAVSparkSet@@XZ@YAXXZ
    return &all;
}

// FUNCTION: GC471 0x00438370 ??0Spark@@QAE@XZ
Spark::Spark()
{
}

// FUNCTION: GC471 0x0043c2c0
CResourceLoadCallback::CResourceLoadCallback()
{
}

// FUNCTION: GC471 0x00425b00
D3DXMATRIX D3DXMATRIX::operator*(const D3DXMATRIX& other) const
{
    D3DXMATRIX result;
    D3DXMatrixMultiply(&result, this, &other);
    return result;
}

// Blue first, as Direct3D keeps a color.
// FUNCTION: GC471 0x004045c0
DebugColor::DebugColor(unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha)
{
    parts[0] = blue;
    parts[1] = green;
    parts[2] = red;
    parts[3] = alpha;
}

// ---- Random numbers. The rand of the library is used as well ----

/** State of RandomNumber(): its last four results. All 0 before SeedRandom(), and then every result is 0 too. */
// GLOBAL: GC471 0x007f23cc
static unsigned randomState[4];

// The library's own, which the compiler put next to this.
// FUNCTION: GC471 0x005566d0 _time

// FUNCTION: GC471 0x005568b0
unsigned RandomNumber()
{
    unsigned mixed = randomState[0] ^ (randomState[0] << 11);
    randomState[0] = randomState[1];
    randomState[1] = randomState[2];
    randomState[2] = randomState[3];
    randomState[3] = (randomState[3] ^ (randomState[3] >> 19)) ^ (mixed ^ (mixed >> 8));
    return randomState[3];
}

/**
 * Starts the random numbers of RandomNumber(). The `rand()` of the library is seeded elsewhere.
 *
 * Called once at the start of the program. The clock goes in too, so the same seed does not repeat the same numbers.
 * @param seed  Any number. The original makes it from the network address of the machine. Our program takes the
 *              time since Windows started.
 * @quirk First fills the state with four constants of the xorshift method, and then replaces all of them.
 */
// FUNCTION: GC471 0x00556910
void SeedRandom(unsigned seed)
{
    randomState[0] = 123456789;
    randomState[1] = 362436069;
    randomState[2] = 521288629;
    randomState[3] = 88675123;
    for (int i = 1; i <= 4; i++) {
        randomState[i - 1] = seed = 1812433253U * (seed ^ (seed >> 30)) + i + (time(NULL) & 15);
    }
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00436d00 ??_GModelStore@@UAEPAXI@Z
// FUNCTION: GC471 0x00436ca0 ??1ModelStore@@UAE@XZ
// FUNCTION: GC471 0x00438340 ??_GSparkSet@@UAEPAXI@Z
// FUNCTION: GC471 0x00438290 ??1SparkSet@@UAE@XZ
