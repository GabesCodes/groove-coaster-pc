/**
 * @file
 * The sound manager and the DirectSound layer under it.
 */
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <shlwapi.h>
#include <algorithm>
#include "voice.h"
#include "sound.h"
#include "catalog.h"
#include <ks.h>
#include <ksmedia.h>

#pragma comment(lib, "dsound.lib")

#if _MSC_VER <= 1500                // the original linker could see that these do not throw
template <> int& std::vector<int>::operator[](size_type) throw();
template <> std::vector<unsigned char>::~vector() throw();
#endif

#if 0                              // library functions this file calls, for match.py
// EXTERN: GC471 0x00507973
int toupper(int c);
// EXTERN: GC471 0x00428fe0 ?strchr@@YAPADPADH@Z
// EXTERN: GC471 0x005079b0 _strchr
// EXTERN: GC471 0x00507078
char* strtok(char* text, const char* marks);
// EXTERN: GC471 0x0051a3a0
__int64 alldiv(__int64 a, __int64 b);
// EXTERN: GC471 0x00509fe0
__int64 allmul(__int64 a, __int64 b);
// EXTERN: GC471 0x00428100
float log10f(float value);
// EXTERN: GC471 0x00504144
HRESULT DirectSoundCreate8(...);
// EXTERN: GC471 0x006bf968
GUID GUID_00000000_0000_0000_0000_000000000000;
// EXTERN: GC471 0x0050591c
errno_t fopen_s(FILE** file, const char* path, const char* mode);
// EXTERN: GC471 0x00505cc7
int atoi(const char* text);
// EXTERN: GC471 0x005077ef
int fgetpos(FILE* file, fpos_t* place);
// EXTERN: GC471 0x0050772f
int strncmp(const char* a, const char* b, size_t size);
// EXTERN: GC471 0x0082e3b4 ?$S1@?1??SoundDevice@@YAPAVCDirectSoundManager@@XZ@4IA
unsigned made;
// EXTERN: GC471 0x0082e3b8 ?device@?1??SoundDevice@@YAPAVCDirectSoundManager@@XZ@4V2@A
CDirectSoundManager device;
// EXTERN: GC471 0x006aa240 ??__Fdevice@?1??SoundDevice@@YAPAVCDirectSoundManager@@XZ@YAXXZ
void End();
#endif

/** Length of a frame in ms, for SoundFade. */
// GLOBAL: GC471 0x006fc0a0
static const float FRAME_MS = 16.666666f;

/**
 * Reports a problem with a sound. Empty in the original. Our program writes it to its log (`port/flow/developer.cpp`).
 * @param format  Text with places for the values that follow, as for `printf`.
 * @callers CSoundManager::LoadVoice(), CSoundManager::LoadMusic(), CSoundManager::Setup(), CCustomTask::Init()
 */
// EXTERN: GC471 0x006314f0
void SoundLog(const char* format, ...);
/** The developers' log, described in `task.h`. Empty in the original. */
// EXTERN: GC471 0x00441fc0
void Log(const char* format, ...);

/**
 * Keeps a volume within 0 and 1. Below 0.01 it becomes 0, above 0.99 it becomes 1.
 * @param[in,out] volume  The volume.
 * @callers ChannelState::Apply() and all functions here that take a volume
 */
void LimitVolume(float* volume);

/** Folder of the lists, effects, menu tunes and voices. */
// GLOBAL: GC471 0x00781964
static const char* SOUND_FOLDER = "data/sound/";
/** Folder of the songs. */
// GLOBAL: GC471 0x00781968
static const char* STAGE_SOUND_FOLDER = "data/stage/sound/";
/** Files of the lists, by #LIST_EFFECT, #LIST_MUSIC and #LIST_VOICE. */
// GLOBAL: GC471 0x0078196c
static const char* LIST_NAMES[LIST_COUNT] = { "SEList.csv", "BGMList.csv", "VoiceList.csv" };
/** Ends of a song's file names, by #Stem. */
// GLOBAL: GC471 0x00781978
static const char* STEM_ENDINGS[STEM_COUNT] = { "_BGM.wav", "_SHOT.wav" };

// The channel used last, for sounds with more than one.
/** 0 or 1, added to #CHANNEL_SYSTEM. */
// GLOBAL: GC471 0x007f2474
static unsigned lastSystem;
/** 0 to 3, added to #CHANNEL_EFFECT. */
// GLOBAL: GC471 0x007f2478
static unsigned lastEffect;
/** 0 or 1, added to #CHANNEL_ADLIB. */
// GLOBAL: GC471 0x007f2484
static unsigned lastAdlib;
/** 0 or 1, added to #CHANNEL_TAP_1. */
// GLOBAL: GC471 0x007f2488
static unsigned lastTap1;
/** 0 or 1, added to #CHANNEL_TAP_2. */
// GLOBAL: GC471 0x007f248c
static unsigned lastTap2;
/** Volume of the ad-lib sound from the lists, 0 to 1. */
// GLOBAL: GC471 0x007f2490
static float adlibVolume;
/** Volume of the right booster's tap sound, 0 to 1. */
// GLOBAL: GC471 0x007f2494
static float tap1Volume;
/** Volume of the left booster's tap sound, 0 to 1. */
// GLOBAL: GC471 0x007f2498
static float tap2Volume;
/** What GuideVoice() returns. NULL before StartSoundManager(). */
// GLOBAL: GC471 0x007f249c
static CSoundManager* manager;

/**
 * Deletes an object and clears the pointer to it.
 * @param[in,out] pointer  The pointer. May be NULL.
 */
template <class T> void SafeDelete(T*& pointer)
{
    delete pointer;
    pointer = NULL;
}

/**
 * @def RELEASE(p)
 * Calls `Release()` of an object, unless there is none, and clears the pointer to it.
 * @param p  The pointer.
 */
#define RELEASE(p) if ((p) != NULL) { (p)->Release(); (p) = NULL; }

// FUNCTION: GC471 0x00427840
bool CDirectSoundManager::Ready()
{
    return ready;
}

// FUNCTION: GC471 0x00427860
void LimitVolume(float* volume)
{
    if (*volume < 0.01f) {
        *volume = 0.0f;
    }
    if (*volume > 0.99f) {
        *volume = 1.0f;
    }
}

// FUNCTION: GC471 0x00428120 ??0SoundEndCall@@QAE@HV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@HHP6A_NPBDHH@Z@Z
SoundEndCall::SoundEndCall(int newChannel, std::string newName, int newList, int newIndex, SoundEnd newCall)
    : channel(newChannel), name(newName), list(newList), index(newIndex), call(newCall)
{
}

// FUNCTION: GC471 0x004281b0
void SoundEndCall::SetChannel(int newChannel)
{
    channel = newChannel;
}

// The linker merged this with other functions that return the first member (0040b760).
unsigned SoundFade::Channel()
{
    return channel;
}

// FUNCTION: GC471 0x004281d0
CDirectSoundManager* SoundDevice()
{
    static CDirectSoundManager device;
    return &device;
}

// FUNCTION: GC471 0x006103b0
void EndSoundManager()
{
    if (manager != NULL) {
        delete manager;
        manager = NULL;
    }
}

// FUNCTION: GC471 0x00610400
CSoundManager* GuideVoice()
{
    return manager;
}

// FUNCTION: GC471 0x00610410
void CSoundManager::VoiceRequested()
{
}

// FUNCTION: GC471 0x00610420
void CSoundManager::MusicRequested()
{
}

// FUNCTION: GC471 0x00610430
void ListedSound::DropFile()
{
    RELEASE(file);
}

/**
 * The channel that a new sound of a kind goes to. Kinds with several channels use them in turn.
 * @param kind          A #SoundKind.
 * @param[out] channel  Channel number. For music that of the first stem.
 * @return False for another kind.
 * @effects Moves lastSystem or lastEffect on.
 * @callers CSoundManager::StartSound()
 */
// FUNCTION: GC471 0x00610460
static bool NextChannel(int kind, unsigned* channel)
{
    bool found = false;
    switch (kind) {
    case SOUND_SYSTEM:
        lastSystem = (lastSystem + 1) % 2;
        *channel = lastSystem;
        found = true;
        break;
    case SOUND_EFFECT:
        lastEffect = (lastEffect + 1) % 4;
        *channel = lastEffect + CHANNEL_EFFECT;
        found = true;
        break;
    case SOUND_MUSIC:
        *channel = CHANNEL_MUSIC;
        found = true;
        break;
    case SOUND_VOICE:
        *channel = CHANNEL_VOICE;
        found = true;
        break;
    }
    return found;
}

/**
 * The kind of sound that a channel is for.
 * @param channel    Channel number.
 * @param[out] kind  A #SoundKind. #SOUND_EFFECT also for the ad-lib and tap sounds.
 * @return False for a channel that does not exist.
 * @callers CSoundManager::SetMasterVolume()
 */
// FUNCTION: GC471 0x00610510
static bool KindOfChannel(unsigned channel, int* kind)
{
    bool found = false;
    if (channel < CHANNEL_EFFECT) {
        *kind = SOUND_SYSTEM;
        found = true;
    } else if (channel < CHANNEL_MUSIC) {
        *kind = SOUND_EFFECT;
        found = true;
    } else if (channel < CHANNEL_VOICE) {
        *kind = SOUND_MUSIC;
        found = true;
    } else if (channel < CHANNEL_COUNT) {
        *kind = SOUND_VOICE;
        found = true;
    }
    return found;
}

// FUNCTION: GC471 0x00610580
float CSoundManager::VolumeOf(int sound)
{
    float volume = 0.0f;
    for (unsigned i = 0; i < sounds.size(); i++) {
        for (unsigned k = 0; k < sounds[i].size(); k++) {
            if (sounds[i][k]->sound == sound) {
                volume = sounds[i][k]->volume;
                goto done;
            }
        }
    }
done:
    return volume;
}

// FUNCTION: GC471 0x00610640
int CSoundManager::ListCount(int list)
{
    int count = 0;
    if (ready == true && list < (int)sounds.size()) {
        count = sounds[list].size();
    }
    return count;
}

/**
 * Compares two names without regard to case.
 * @param a  One name.
 * @param b  The other.
 * @return True when they are the same.
 * @callers CSoundManager::FindSound(), CSoundManager::NamedVolume()
 */
// FUNCTION: GC471 0x00610690
static bool SameName(const std::string& a, const std::string& b)
{
    bool same = false;
    if (a.length() == b.length()) {
        same = true;
        for (unsigned i = 0; i < a.length(); i++) {
            if (toupper(a[i]) != toupper(b[i])) {
                same = false;
                break;
            }
        }
    }
    return same;
}

// FUNCTION: GC471 0x00610720
float CSoundManager::NamedVolume(const std::string& name) throw()
{
    float volume = 0.0f;
    if (name.length() > 0) {
        for (unsigned i = 0; i < sounds.size(); i++) {
            for (unsigned k = 0; k < sounds[i].size(); k++) {
                if (SameName(name, sounds[i][k]->name) == true) {
                    volume = sounds[i][k]->volume;
                    goto done;
                }
            }
        }
    }
done:
    return volume;
}

// FUNCTION: GC471 0x00610800
int CSoundManager::FindSound(const std::string& name) throw()
{
    int sound = -1;
    if (name.length() > 0) {
        for (unsigned i = 0; i < sounds.size(); i++) {
            for (unsigned k = 0; k < sounds[i].size(); k++) {
                if (SameName(name, sounds[i][k]->name) == true) {
                    sound = sounds[i][k]->sound;
                    goto done;
                }
            }
        }
    }
done:
    return sound;
}

// FUNCTION: GC471 0x006108e0
ListedSound::~ListedSound()
{
    DropFile();
}

// FUNCTION: GC471 0x00610950
ListedSound::ListedSound() throw()
{
    volume = 0.0f;
    preload = false;
    file = NULL;
    sound = -1;
}

// FUNCTION: GC471 0x006109a0
void CSoundManager::DropLists()
{
    for (unsigned i = 0; i < sounds.size(); i++) {
        for (unsigned k = 0; k < sounds[i].size(); k++) {
            SafeDelete(sounds[i][k]);
        }
        sounds[i].clear();
    }
}

// FUNCTION: GC471 0x00610a40
bool CSoundManager::ReadList(unsigned list, char* text, unsigned size)
{
    bool good = false;
    if (list < LIST_COUNT && text != NULL) {
        char line[256];
        char* at = text;
        good = true;
        while (at < text + size) {
            char* finish = strchr(at, '\n');
            if (finish == NULL) {
                finish = text + size;
            }
            unsigned length = finish - at;
            if (length == 0) {
                break;
            } else if (length >= 256) {
                good = false;
                break;
            }
            if (at[0] == '/' && at[1] == '/') {
                at += length + 1;
                continue;
            }
            for (unsigned i = 0; i < length; i++) {
                if (list != LIST_VOICE) {
                    line[i] = toupper(*at);
                } else {
                    line[i] = *at;
                }
                at++;
            }
            line[length] = 0;
            at++;
            char* work = line;
            int field = 0;
            const char* fileName = NULL;
            int percent = 100;
            bool load = false;
            char* token;
            while ((token = strtok(work, " ,\r\n")) != NULL) {
                work = NULL;
                switch (field) {
                case 0:
                    fileName = token;
                    break;
                case 1:
                    percent = max(0, min(100, atoi(token)));
                    break;
                    break;
                case 3:
                    load = atoi(token) == 1 ? true : false;
                    break;
                }
                field++;
            }
            // The reference keeps one more temporary, as the original has.
            ListedSound* entry = static_cast<ListedSound* const&>(new ListedSound);
            if (entry != NULL) {
                char plain[MAX_PATH] = "";
                for (int i = 0; i < MAX_PATH && fileName[i] != '.' && fileName[i] != 0; i++) {
                    plain[i] = fileName[i];
                }
                entry->path = SOUND_FOLDER;
                entry->path += fileName;
                entry->name = plain;
                entry->volume = percent / 100.0f;
                entry->preload = load;
                entry->file = NULL;
                LimitVolume(&entry->volume);
                sounds[list].push_back(entry);
            } else {
                good = false;
                break;
            }
        }
    }
    return good;
}

// FUNCTION: GC471 0x00610ed0
void CSoundManager::StopTapSounds()
{
    for (unsigned i = CHANNEL_ADLIB; i < CHANNEL_TAP_1; i++) {
        if (SoundDevice()->Usable(i)) {
            SoundDevice()->DropChannel(i);
        }
    }
    for (unsigned k = CHANNEL_TAP_1; k < CHANNEL_TAP_2; k++) {
        if (SoundDevice()->Usable(k)) {
            SoundDevice()->DropChannel(k);
        }
    }
    for (unsigned n = CHANNEL_TAP_2; n < CHANNEL_MUSIC; n++) {
        if (SoundDevice()->Usable(n)) {
            SoundDevice()->DropChannel(n);
        }
    }
}

// FUNCTION: GC471 0x00610fa0
void CSoundManager::SetLaneVolume(int lane, float volume)
{
    if (!ready) {
        return;
    }
    if (lane == 0) {
        int stem = STEM_SHOT;
        float own = stemVolumes[stem] * volume;
        LimitVolume(&own);
        SoundDevice()->SetOwnVolume(stem + CHANNEL_MUSIC, own);
    }
}

// FUNCTION: GC471 0x00611010
bool CSoundManager::IsNamePlaying(const char* name)
{
    if (!ready) {
        return false;
    }
    bool playing = false;
    int sound = FindSound(name);
    if (sound != -1) {
        for (unsigned i = 0; i < CHANNEL_COUNT; i++) {
            int other = SoundDevice()->SoundOf(i);
            if (other == sound && SoundDevice()->IsPlaying(i) == true) {
                playing = true;
                break;
            }
        }
    }
    return playing;
}

// FUNCTION: GC471 0x006110c0
void CSoundManager::Unmute(unsigned lane)
{
    SetLaneVolume(lane, 1.0f);
}

// FUNCTION: GC471 0x006110e0
void CSoundManager::Mute(unsigned lane)
{
    SetLaneVolume(lane, 0.0f);
}

// FUNCTION: GC471 0x00611100
void CSoundManager::SetMasterVolume(float volume)
{
    if (!ready) {
        return;
    }
    LimitVolume(&volume);
    master = volume;
    for (unsigned i = 0; i < CHANNEL_COUNT; i++) {
        int sound = SoundDevice()->SoundOf(i);
        int pKind;
        if (sound != -1 && KindOfChannel(i, &pKind) == true) {
            SoundDevice()->SetVolume(i, master * volumes[pKind]);
        }
    }
}

// FUNCTION: GC471 0x006111b0
void CSoundManager::DropVoice()
{
    if (!ready) {
        return;
    }
    SoundDevice()->SetVolumes(CHANNEL_VOICE, master * volumes[SOUND_VOICE], 0.0f);
    SoundDevice()->DropChannel(CHANNEL_VOICE);
    SoundDevice()->DropSound(ids[ID_VOICE]);
    RELEASE(voiceFile);
    ids[ID_VOICE] = -1;
}

// FUNCTION: GC471 0x00611270
bool CSoundManager::LoadVoice(const char* name)
{
    if (!ready) {
        return false;
    }
    DropVoice();
    float volume = NamedVolume(std::string(name));
    std::string whole(SOUND_FOLDER);
    whole += name;
    whole += ".wav";
    if (0.0f == volume || PathFileExistsA(whole.c_str()) != TRUE) {
        return false;
    } else {
        voiceFile = MakeGameFile(whole.c_str());
        if (voiceFile == NULL) {
            SoundLog("CSoundManager::LoadVoice : CreateResource failed : [%s]\n", whole.c_str());
            return false;
        } else {
            voiceFile->Load();
        }
    }
    voiceVolume = volume;
    return true;
}

// FUNCTION: GC471 0x00611400
void CSoundManager::SeekMusic(int time)
{
    if (!ready) {
        return;
    }
    for (unsigned i = 0; i < STEM_COUNT; i++) {
        if (SoundDevice()->Usable(i + CHANNEL_MUSIC) == true) {
            SoundDevice()->Seek(i + CHANNEL_MUSIC, time);
        }
    }
}

// FUNCTION: GC471 0x00611470
void CSoundManager::DropMusic()
{
    if (!ready) {
        return;
    }
    for (unsigned i = CHANNEL_MUSIC; i < CHANNEL_VOICE; i++) {
        SoundDevice()->SetVolumes(i, master * volumes[SOUND_MUSIC], 0.0f);
        SoundDevice()->DropChannel(i);
    }
    for (unsigned k = 0; k < STEM_COUNT; k++) {
        SoundDevice()->DropSound(ids[k + ID_MUSIC]);
        RELEASE(stemFiles[k]);
        ids[k + ID_MUSIC] = -1;
    }
    RELEASE(vibrationFile);
    if (vibration != NULL) {
        delete vibration;
        vibration = NULL;
    }
}

// FUNCTION: GC471 0x00611610
void CSoundManager::PlayFreeTap(bool right, int silent)
{
    if (!ready) {
        return;
    }
    // The test looks at the other side's sound. Both are always set together.
    int sound = right == true ? ids[ID_TAP_2] : ids[ID_TAP_1];
    if (sound != -1) {
        float own;
        unsigned channel;
        if (right == true) {
            lastTap1 = (lastTap1 + 1) % 2;
            own = tap1Volume;
            channel = lastTap1 + CHANNEL_TAP_1;
        } else {
            lastTap2 = (lastTap2 + 1) % 2;
            own = tap2Volume;
            channel = lastTap2 + CHANNEL_TAP_2;
        }
        if (silent) {
            SoundDevice()->SetVolumes(channel, 0.0f, 0.0f);
        } else {
            SoundDevice()->SetVolumes(channel, master * volumes[SOUND_EFFECT], own);
        }
        SoundDevice()->SetFade(channel, 1.0f);
        SoundDevice()->Play(channel, false, true, false);
    }
}

// FUNCTION: GC471 0x00611760
void CSoundManager::Play(int silent)
{
    if (!ready) {
        return;
    }
    if (ids[ID_ADLIB] != -1) {
        lastAdlib = (lastAdlib + 1) % 2;
        unsigned channel = lastAdlib + CHANNEL_ADLIB;
        if (silent) {
            SoundDevice()->SetVolumes(channel, 0.0f, 0.0f);
        } else {
            SoundDevice()->SetVolumes(channel, master * volumes[SOUND_EFFECT], adlibVolume);
        }
        SoundDevice()->SetFade(channel, 1.0f);
        SoundDevice()->Play(channel, false, true, false);
    }
}

// FUNCTION: GC471 0x00611840
void CSoundManager::Clear()
{
    DropMusic();
    std::list<SoundEndCall*>::iterator it = endCalls.begin();
    while (it != endCalls.end()) {
        SafeDelete(*it);
        it = endCalls.erase(it);
    }
    std::list<SoundFade*>::iterator at = fades.begin();
    while (at != fades.end()) {
        SafeDelete(*at);
        at = fades.erase(at);
    }
    for (unsigned i = 0; i < listFiles.size(); i++) {
        RELEASE(listFiles[i]);
    }
    listFiles.clear();
    DropLists();
    SoundDevice()->Release();
    ready = false;
}

// FUNCTION: GC471 0x006119e0
CSoundManager::~CSoundManager()
{
    Clear();
}

// FUNCTION: GC471 0x00611ac0
bool SoundFade::Update()
{
    bool over = false;
    float fadeNo = 1.0f;
    if (at >= frames) {
        over = true;
    }
    switch (mode) {
    case FADE_IN:
        if (over == true) {
            fadeNo = 1.0f;
        } else {
            fadeNo = (float)at / (float)frames;
        }
        break;
    case FADE_OUT:
        if (SoundDevice()->IsPlaying(channel) != true) {
            over = true;
            fadeNo = 0.0f;
        } else if (over == true) {
            fadeNo = 0.0f;
            SoundDevice()->Stop(channel);
        } else {
            fadeNo = 1.0f - (float)at / (float)frames;
            fadeNo = fadeNo * from;
        }
        break;
    default:
        over = true;
        break;
    }
    if (mode != FADE_OUT || over != true) {
        SoundDevice()->SetFade(channel, fadeNo);
    }
    if (at < frames) {
        at++;
    }
    return over;
}

// FUNCTION: GC471 0x00611c20
SoundFade::SoundFade(unsigned newChannel, int newMode, unsigned milliseconds)
{
    channel = newChannel;
    mode = newMode;
    frames = 0;
    at = 0;
    from = SoundDevice()->Fade(newChannel);
    frames = (unsigned)((float)milliseconds / FRAME_MS);
}

// FUNCTION: GC471 0x00611cb0
bool SoundEndCall::Update()
{
    bool over = false;
    if (call == NULL) {
        over = true;
    } else if (SoundDevice()->IsPlaying(channel) != true) {
        over = call(name.c_str(), list, index);
    }
    return over;
}

/**
 * All channels of a kind.
 * @param kind           A #SoundKind. #SOUND_EFFECT leaves out the ad-lib and tap sounds.
 * @param[out] channels  Emptied, then filled with channel numbers.
 * @return False for another kind.
 * @callers CSoundManager::Position(), CSoundManager::IsPlaying(), CSoundManager::SetVolume(), CSoundManager::Stop()
 */
// FUNCTION: GC471 0x00611d20
static bool ChannelsOf(int kind, std::vector<unsigned>* channels)
{
    bool found = false;
    channels->clear();
    switch (kind) {
    case SOUND_SYSTEM:
        for (unsigned i = CHANNEL_SYSTEM; i < CHANNEL_EFFECT; i++) {
            channels->push_back(i);
        }
        found = true;
        break;
    case SOUND_EFFECT:             // not the hit sounds
        for (unsigned i = CHANNEL_EFFECT; i < CHANNEL_ADLIB; i++) {
            channels->push_back(i);
        }
        found = true;
        break;
    case SOUND_MUSIC:
        for (unsigned i = CHANNEL_MUSIC; i < CHANNEL_VOICE; i++) {
            channels->push_back(i);
        }
        found = true;
        break;
    case SOUND_VOICE:
        for (unsigned i = CHANNEL_VOICE; i < CHANNEL_COUNT; i++) {
            channels->push_back(i);
        }
        found = true;
        break;
    }
    return found;
}

// FUNCTION: GC471 0x00611e20
void CSoundManager::LoadTapSounds()
{
    if (ids[ID_ADLIB] != -1) {
        for (unsigned i = CHANNEL_ADLIB; i < CHANNEL_TAP_1; i++) {
            SoundDevice()->SetSound(i, ids[ID_ADLIB]);
        }
        adlibVolume = VolumeOf(ids[ID_ADLIB]);
    }
    if (ids[ID_TAP_1] != -1) {
        for (unsigned k = CHANNEL_TAP_1; k < CHANNEL_TAP_2; k++) {
            SoundDevice()->SetSound(k, ids[ID_TAP_1]);
        }
        tap1Volume = VolumeOf(ids[ID_TAP_1]);
    }
    if (ids[ID_TAP_2] != -1) {
        for (unsigned n = CHANNEL_TAP_2; n < CHANNEL_MUSIC; n++) {
            SoundDevice()->SetSound(n, ids[ID_TAP_2]);
        }
        tap2Volume = VolumeOf(ids[ID_TAP_2]);
    }
}

// FUNCTION: GC471 0x00611f70
void CSoundManager::Fade(unsigned channel, int mode, unsigned time)
{
    if (mode < 2) {
        std::list<SoundFade*>::iterator it = fades.begin();
        while (it != fades.end()) {
            if ((*it)->Channel() == channel) {
                SafeDelete(*it);
                it = fades.erase(it);
            } else {
                it++;
            }
        }
        if (mode == FADE_OUT && SoundDevice()->IsPlaying(channel) != true) {
            return;
        }
        if (time > 0) {
            SoundFade* fade = new SoundFade(channel, mode, time);
            if (fade != NULL) {
                fade->Update();
                fades.push_back(fade);
            }
        } else {
            switch (mode) {
            case FADE_IN:
                SoundDevice()->SetFade(channel, 1.0f);
                break;
            case FADE_OUT:
                if (SoundDevice()->IsPlaying(channel) == true) {
                    SoundDevice()->SetFade(channel, 0.0f);
                    SoundDevice()->Stop(channel);
                }
                break;
            }
        }
    }
}

// FUNCTION: GC471 0x00612160
void CSoundManager::StartSound(int kind, int sound, bool loop, int from, unsigned fade, SoundEndCall* end)
{
    bool started = false;
    if (kind < SOUND_KINDS && sound != -1) {
        unsigned channel = 0;
        if (NextChannel(kind, &channel) == true) {
            float own = VolumeOf(sound);
            SoundDevice()->SetSound(channel, sound);
            if (from != 0) {
                SoundDevice()->Seek(channel, from);
            }
            SoundDevice()->SetVolumes(channel, master * volumes[kind], own);
            Fade(channel, FADE_IN, fade);
            SoundDevice()->Play(channel, loop, false, false);
            if (end != NULL) {
                end->SetChannel(channel);
                endCalls.push_back(end);
            }
            started = true;
        }
    }
    if (started != true && end != NULL) {
        delete end;
        end = NULL;
    }
}

// FUNCTION: GC471 0x006122b0
int CSoundManager::Position(int kind)
{
    int time = -1;
    if (ready == true && kind < SOUND_KINDS) {
        std::vector<unsigned> channels;
        if (ChannelsOf(kind, &channels) == true) {
            for (unsigned i = 0; i < channels.size(); i++) {
                if (SoundDevice()->Position(channels[i], &time) == true) {
                    break;
                }
            }
        }
    }
    return time;
}

// FUNCTION: GC471 0x00612390
bool CSoundManager::IsPlaying(int kind)
{
    if (!ready) {
        return false;
    }
    bool playing = false;
    if (kind < SOUND_KINDS) {
        std::vector<unsigned> channels;
        if (ChannelsOf(kind, &channels) == true) {
            for (unsigned i = 0; i < channels.size(); i++) {
                if (SoundDevice()->IsPlaying(channels[i]) == true) {
                    playing = true;
                }
            }
        }
    }
    return playing;
}

// FUNCTION: GC471 0x00612470
void CSoundManager::SetVolume(int kind, float volume)
{
    if (!ready) {
        return;
    }
    if (kind < SOUND_KINDS) {
        LimitVolume(&volume);
        volumes[kind] = volume;
        std::vector<unsigned> channels;
        if (ChannelsOf(kind, &channels) == true) {
            for (unsigned i = 0; i < channels.size(); i++) {
                int sound = SoundDevice()->SoundOf(channels[i]);
                if (sound != -1) {
                    SoundDevice()->SetVolume(channels[i], master * volumes[kind]);
                }
            }
        }
    }
}

// FUNCTION: GC471 0x006125a0
void CSoundManager::Stop(int kind, unsigned fade)
{
    if (!ready) {
        return;
    }
    if (kind < SOUND_KINDS) {
        std::vector<unsigned> channels;
        if (ChannelsOf(kind, &channels) == true) {
            for (unsigned i = 0; i < channels.size(); i++) {
                Fade(channels[i], FADE_OUT, fade);
            }
        }
    }
}

// FUNCTION: GC471 0x00612660
void CSoundManager::StartVoice()
{
    if (!ready) {
        return;
    }
    SoundDevice()->SetVolumes(CHANNEL_VOICE, master * volumes[SOUND_VOICE], voiceVolume);
    Fade(CHANNEL_VOICE, FADE_IN, 0);
    SoundDevice()->Play(CHANNEL_VOICE, false, false, false);
}

// FUNCTION: GC471 0x006126d0
void CSoundManager::StartMusic(unsigned fade, bool loop)
{
    if (!ready) {
        return;
    }
    for (unsigned i = 0; i < STEM_COUNT; i++) {
        SoundDevice()->SetVolumes(i + CHANNEL_MUSIC, master * volumes[SOUND_MUSIC], stemVolumes[i]);
        Fade(i + CHANNEL_MUSIC, FADE_IN, fade);
        SoundDevice()->Play(i + CHANNEL_MUSIC, loop, false, streamed);
    }
    musicStarted = true;
}

// FUNCTION: GC471 0x006127a0
void CSoundManager::StartListed(int kind, int list, unsigned index, bool loop, int from, unsigned fade, SoundEnd call)
{
    if (!ready) {
        return;
    }
    if (kind < SOUND_KINDS && list < (int)sounds.size() && index < sounds[list].size()) {
        SoundEndCall* endNo = call == NULL ? NULL : new SoundEndCall(0, "", list, index, call);
        int sound = sounds[list][index]->sound;
        StartSound(kind, sound, loop, from, fade, endNo);
    }
}

// FUNCTION: GC471 0x006128f0
void CSoundManager::Start(int kind, const char* name, bool loop, int from, unsigned fade, SoundEnd call)
{
    if (!ready) {
        return;
    }
    Log("play : %s\n", name);
    if (kind < SOUND_KINDS) {
        SoundEndCall* endNo = call == NULL ? NULL : new SoundEndCall(0, name, LIST_COUNT, 0, call);
        int sound = FindSound(name);
        StartSound(kind, sound, loop, from, fade, endNo);
    }
}

// FUNCTION: GC471 0x00612a20
CSoundManager::CSoundManager() : ready(false), step(0), master(1.0f), musicStarted(false), streamed(false)
{
    volumes.resize(SOUND_KINDS, 1.0f);
    ids.resize(ID_COUNT, -1);
    stemFiles.resize(STEM_COUNT, NULL);
    stemVolumes.resize(STEM_COUNT, 1.0f);
    voiceFile = NULL;
    voiceVolume = 1.0f;
    SetMasterVolume(1.0f);
    for (unsigned i = 0; i < SOUND_KINDS; i++) {
        SetVolume(i, 1.0f);
    }
    vibrationFile = NULL;
    vibration = NULL;
}

// FUNCTION: GC471 0x00612bd0
void CSoundManager::SetTapSound(int id)
{
    SoundSetData* row = Avatars()->SoundSet(id);
    if (row != NULL) {
        ids[ID_ADLIB] = FindSound(row->files[3]);
        ids[ID_TAP_1] = FindSound(row->files[4]);
        ids[ID_TAP_2] = FindSound(row->files[5]);
        StopTapSounds();
        LoadTapSounds();
    }
}

// FUNCTION: GC471 0x00612cb0
void CSoundManager::DefaultTapSound()
{
    ids[ID_ADLIB] = FindSound("SE_ARRANGE");
    ids[ID_TAP_1] = FindSound("TAP_SE1");
    ids[ID_TAP_2] = FindSound("TAP_SE2");
    StopTapSounds();
    LoadTapSounds();
}

// FUNCTION: GC471 0x00612d70
void CSoundManager::UpdateMusic()
{
    if (!ready) {
        return;
    }
    if (musicStarted == true) {
        if (SoundDevice()->IsPlaying(CHANNEL_MUSIC) != true) {
            for (unsigned i = 0; i < STEM_COUNT; i++) {
                SoundDevice()->SetVolumes(i + CHANNEL_MUSIC, master * volumes[SOUND_MUSIC], 0.0f);
            }
            StopVibration();
            musicStarted = false;
        } else {
            int frame = (int)(Position(SOUND_MUSIC) * 60.0f / 1000.0f + 0.5f);
            if (vibration != NULL) {
                vibration->Update(frame);
            }
        }
    }
}

// FUNCTION: GC471 0x00612e60
void CSoundManager::StopAll(bool system, unsigned fade)
{
    for (int i = 0; i < SOUND_KINDS; i++) {
        if (system != true && i == SOUND_SYSTEM) {
            continue;
        }
        Stop(i, fade);
    }
}

// FUNCTION: GC471 0x00612eb0
bool CSoundManager::LoadMusic(const char* song, const char* bgm, const char* shot, float bgmVolume, float shotVolume, bool stream)
{
    bool good = false;
    if (!ready) {
        return good;
    }
    DropMusic();
    good = true;
    std::string folder(STAGE_SOUND_FOLDER);
    for (unsigned i = 0; i < STEM_COUNT; i++) {
        std::string path(folder);
        path += song;
        if (i == STEM_BGM) {
            path += bgm;
        } else if (i == STEM_SHOT) {
            path += shot;
        }
        path += STEM_ENDINGS[i];
        if (PathFileExistsA(path.c_str()) != TRUE) {
            stemFiles[i] = NULL;
            SoundLog("CSoundManager::LoadStageBGM : ExistsFile failed : [%s]\n", path.c_str());
            good = false;
            break;
        } else {
            if (stream == true) {
                ids[i + ID_MUSIC] = SoundDevice()->AddStream(path);
                stemFiles[i] = NULL;
            } else {
                stemFiles[i] = MakeGameFile(path.c_str());
                if (stemFiles[i] == NULL) {
                    SoundLog("CSoundManager::LoadStageBGM : CreateResource failed : [%s]\n", path.c_str());
                    good = false;
                    break;
                }
                stemFiles[i]->Load();
            }
        }
    }
    if (!good) {
        folder = SOUND_FOLDER;
        std::string path(folder);
        path += song;
        path += ".wav";
        if (PathFileExistsA(path.c_str()) != TRUE) {
            SoundLog("CSoundManager::LoadStageBGM : ExistsFile failed : [%s]\n", path.c_str());
        } else {
            if (stream == true) {
                ids[ID_MUSIC] = SoundDevice()->AddStream(path);
                stemFiles[STEM_BGM] = NULL;
            } else {
                stemFiles[STEM_BGM] = MakeGameFile(path.c_str());
                if (stemFiles[STEM_BGM] == NULL) {
                    SoundLog("CSoundManager::LoadStageBGM : CreateResource failed : [%s]\n", path.c_str());
                    good = false;
                } else {
                    stemFiles[STEM_BGM]->Load();
                    stemFiles[STEM_SHOT] = NULL;
                    good = true;
                }
            }
        }
    }
    if (good) {
        if (vibration != NULL) {
            delete vibration;
            vibration = NULL;
        }
        std::string path(folder);
        path += song;
        path += "_VIB.csv";
        if (PathFileExistsA(path.c_str()) == TRUE) {
            vibrationFile = MakeGameFile(path.c_str());
            if (vibrationFile != NULL) {
                vibrationFile->Load();
            }
        }
    }
    stemVolumes[STEM_BGM] = bgmVolume;
    stemVolumes[STEM_SHOT] = shotVolume;
    musicStarted = false;
    streamed = stream;
    return good;
}

// FUNCTION: GC471 0x006133c0
void CSoundManager::Update()
{
    if (!ready) {
        return;
    }
    std::list<SoundEndCall*>::iterator it = endCalls.begin();
    while (it != endCalls.end()) {
        if ((*it)->Update() == true) {
            SafeDelete(*it);
            it = endCalls.erase(it);
        } else {
            it++;
        }
    }
    std::list<SoundFade*>::iterator at = fades.begin();
    while (at != fades.end()) {
        if ((*at)->Update() == true) {
            SafeDelete(*at);
            at = fades.erase(at);
        } else {
            at++;
        }
    }
    UpdateMusic();
    SoundDevice()->Update();
}

/**
 * Turns a file into a sound as soon as it is loaded. To be called every frame until it says yes.
 * @param file        The file. NULL counts as done. The caller releases it.
 * @param[out] sound  Number of the sound at the device. -1 when the file is not a sound. Unchanged while it loads.
 * @param unused      Not used. Always 1.
 * @param reserve     Bytes to set aside, see CDirectSoundManager::AddSound(): 2 MB for a voice, 35 MB for a stem.
 * @return True when the sound is there. False while the file loads, and for ever if it is missing or not a sound.
 * @callers CSoundManager::Setup(), CSoundManager::MusicLoading(), CSoundManager::VoiceLoading()
 */
// FUNCTION: GC471 0x00613540
static bool TakeSound(GameFile* file, int* sound, int unused, int reserve)
{
    bool done = true;
    if (file != NULL) {
        done = false;
        if (file->Done() == 1) {
            *sound = -1;
            if (file->Error() != 0) {
            } else {
                *sound = SoundDevice()->AddSound((const char*)file->Data(), file->Size(), reserve);
                if (*sound == -1) {
                } else {
                    done = true;
                }
            }
        }
    }
    return done;
}

// FUNCTION: GC471 0x006135c0
bool CSoundManager::VoiceLoading()
{
    bool loading = false;
    if (!ready) {
        return loading;
    }
    if (TakeSound(voiceFile, &ids[ID_VOICE], 1, 0x200000) == true) {
        RELEASE(voiceFile);
    } else {
        loading = true;
    }
    if (loading != true) {
        if (SoundDevice()->SetSound(CHANNEL_VOICE, ids[ID_VOICE]) != true) {
            loading = true;
        }
    }
    return loading;
}

// FUNCTION: GC471 0x00613690
bool CSoundManager::LoadListedMusic(unsigned index, bool stream)
{
    bool good = false;
    if (index < sounds[LIST_MUSIC].size()) {
        good = LoadMusic(sounds[LIST_MUSIC][index]->name.c_str(), "", "", sounds[LIST_MUSIC][index]->volume,
                         sounds[LIST_MUSIC][index]->volume, stream);
    }
    return good;
}

// FUNCTION: GC471 0x00613740
bool CSoundManager::Setup()
{
    if (ready) {
        return true;
    }
    switch (step) {
    case 0:
        if (SoundDevice()->Ready() == true) {
            SoundDevice()->MakeChannels(CHANNEL_COUNT);
            step++;
        } else if (SoundDevice()->Create(GameWindow()) != true) {
            goto failed;
        }
        break;
    case 1:
        if (listFiles.size() < LIST_COUNT) {
            listFiles.resize(LIST_COUNT, NULL);
        }
        for (unsigned i = 0; i < LIST_COUNT; i++) {
            if (listFiles[i] == NULL) {
                std::string path(SOUND_FOLDER);
                path += LIST_NAMES[i];
                listFiles[i] = MakeGameFile(path.c_str());
                if (listFiles[i] == NULL) {
                    goto failed;
                }
                listFiles[i]->Load();
            }
        }
        DropLists();
        step++;
        break;
    case 2: {
        bool all = true;
        if (sounds.size() < LIST_COUNT) {
            sounds.resize(LIST_COUNT);
        }
        for (unsigned i = 0; i < LIST_COUNT; i++) {
            if (listFiles[i] != NULL) {
                if (listFiles[i]->Done() == 1) {
                    switch (listFiles[i]->Error()) {
                    case 0:
                        if (ReadList(i, (char*)listFiles[i]->Data(), listFiles[i]->Size()) == true) {
                            for (unsigned k = 0; k < sounds[i].size(); k++) {
                                if (sounds[i][k]->preload) {
                                    sounds[i][k]->file = MakeGameFile(sounds[i][k]->path.c_str());
                                    if (sounds[i][k]->file == NULL) {
                                        goto failed;
                                    }
                                    sounds[i][k]->file->Load();
                                }
                            }
                            RELEASE(listFiles[i]);
                        } else {
                            goto failed;
                        }
                        break;
                    case 1:        // the list does not exist
                        // "The sound list file does not exist."
                        SoundLog("CSoundManager::Init : \203T\203E\203\223\203h\203\212\203X\203g\203t\203@\203C\203\213\202\252\221\266\215\335\202\265\202\334\202\271\202\361\201B- %s\012", listFiles[i]->Name());
                        RELEASE(listFiles[i]);
                        break;
                    default:
                        goto failed;
                    }
                } else {
                    all = false;
                }
            }
        }
        if (all == true) {
            step++;
        }
        break;
    }
    case 3: {
        bool all = true;
        for (unsigned i = 0; i < LIST_COUNT; i++) {
            for (unsigned k = 0; k < sounds[i].size(); k++) {
                if (sounds[i][k]->preload) {
                    if (TakeSound(sounds[i][k]->file, &sounds[i][k]->sound, 1, -1) == true) {
                        RELEASE(sounds[i][k]->file);
                    } else {
                        all = false;
                        break;
                    }
                }
            }
        }
        if (all == true) {
            DefaultTapSound();
            step++;
        }
        break;
    }
    case 4:
        ready = true;
        break;
    case 5:
        ready = false;
        break;
    default:
        goto failed;
    }
    return ready;
failed:
    SoundLog("CSoundManager::Init() Error : Status = %d\n", step);
    Clear();
    step = 0;
    return false;
}

// FUNCTION: GC471 0x00613dd0
bool StartSoundManager()
{
    if (manager == NULL) {
        manager = new CSoundManager;
    }
    return manager->Setup();
}

// FUNCTION: GC471 0x00613e60
bool CSoundManager::MusicLoading()
{
    bool loading = false;
    if (!ready) {
        return loading;
    }
    if (streamed != true) {
        for (unsigned i = 0; i < STEM_COUNT; i++) {
            if (TakeSound(stemFiles[i], &ids[i + ID_MUSIC], 1, 0x2300000) == true) {
                RELEASE(stemFiles[i]);
            } else {
                loading = true;
                break;
            }
        }
    }
    if (!loading && vibrationFile != NULL) {
        if (vibrationFile->Done() == 1) {
            if (vibrationFile->Error() == 0) {
                vibration = new Vibration;
                if (vibration != NULL) {
                    vibration->Read(vibrationFile->Data(), vibrationFile->Size());
                }
            }
            RELEASE(vibrationFile);
        } else {
            loading = true;
        }
    }
    if (loading != true) {
        for (unsigned i = 0; i < STEM_COUNT; i++) {
            if (ids[i + ID_MUSIC] == -1) {
                continue;
            }
            if (SoundDevice()->SetSound(i + CHANNEL_MUSIC, ids[i + ID_MUSIC]) != true) {
                loading = true;
                break;
            }
        }
        SeekMusic(0);
    }
    return loading;
}

// ---- DirectSound ----

// FUNCTION: GC471 0x00614100
void ChannelState::Release()
{
    RELEASE(buffer);
    sound = -1;
}

// FUNCTION: GC471 0x00614140
ChannelState::~ChannelState()
{
    Release();
}

// FUNCTION: GC471 0x00614160
ChannelState::ChannelState() throw()
{
    buffer = NULL;
    sound = -1;
    volume = 1.0f;
    own = 1.0f;
    fade = 1.0f;
}

// FUNCTION: GC471 0x006141a0
unsigned SoundStream::Distance(unsigned to, unsigned from)
{
    unsigned distance = 0;
    if (to >= from) {
        distance = to - from;
    } else {
        distance = size - from + to;
    }
    return distance;
}

// FUNCTION: GC471 0x006141e0
unsigned SoundStream::Position()
{
    unsigned position = 0;
    if (buffer != NULL) {
        DWORD play = 0;
        DWORD safe = 0;
        buffer->GetCurrentPosition(&play, &safe);
        position = Distance(play, lastPlay) + played;
    }
    return position;
}

// FUNCTION: GC471 0x00614250
bool SoundStream::Playing()
{
    bool playing = false;
    if (buffer != NULL) {
        DWORD status;
        HRESULT result = buffer->GetStatus(&status);
        if (FAILED(result) != TRUE && (status & DSBSTATUS_PLAYING)) {
            playing = true;
        }
    }
    return playing;
}

// FUNCTION: GC471 0x006142b0
void SoundStream::Close() throw()
{
    if (file != NULL) {
        fclose(file);
        file = NULL;
    }
}

/**
 * Copies samples into a buffer, around its end if necessary.
 * @param buffer   The buffer. NULL copies nothing.
 * @param samples  The samples. NULL copies nothing.
 * @param at       Place in the buffer in bytes.
 * @param size     Number of bytes.
 * @return Bytes copied. 0 when DirectSound refuses.
 * @callers SoundStream::Fill(), CDirectSoundManager::Copy()
 */
// FUNCTION: GC471 0x006142e0
static unsigned CopySamples(IDirectSoundBuffer* buffer, const void* samples, unsigned at, unsigned size)
{
    unsigned copied = 0;
    if (buffer != NULL && samples != NULL) {
        void* blocks[2];
        DWORD sizes[2];
        HRESULT code = buffer->Lock(at, size, &blocks[0], &sizes[0], &blocks[1], &sizes[1], 0);
        if (FAILED(code) != TRUE) {
            for (unsigned i = 0; i < 2; i++) {
                if (blocks[i] != NULL && sizes[i] > 0) {
                    memcpy_s(blocks[i], sizes[i], (const char*)samples + copied, sizes[i]);
                    copied += sizes[i];
                }
            }
            code = buffer->Unlock(blocks[0], sizes[0], blocks[1], sizes[1]);
        }
    }
    return copied;
}

// FUNCTION: GC471 0x006143d0
int CDirectSoundManager::SoundOf(unsigned channel)
{
    int sound = -1;
    if (Ready() == true && channel < channels.size() && channels[channel] != NULL) {
        sound = channels[channel]->sound;
    }
    return sound;
}

// FUNCTION: GC471 0x00614440
bool CDirectSoundManager::IsPlaying(unsigned channel)
{
    bool playing = false;
    if (Ready() == true && channel < channels.size() && channels[channel] != NULL) {
        IDirectSoundBuffer* buffer = channels[channel]->buffer;
        if (buffer != NULL) {
            DWORD status;
            HRESULT result = buffer->GetStatus(&status);
            if (FAILED(result) != TRUE && (status & DSBSTATUS_PLAYING)) {
                playing = true;
            }
        }
    }
    return playing;
}

// FUNCTION: GC471 0x006144e0
float CDirectSoundManager::Fade(unsigned channel)
{
    float fade = 0.0f;
    if (Ready() == true && channel < channels.size() && channels[channel] != NULL) {
        fade = channels[channel]->fade;
    }
    return fade;
}

// FUNCTION: GC471 0x00614550
bool CDirectSoundManager::Position(unsigned channel, int* time)
{
    bool good = false;
    if (Ready() == true && channel < channels.size() && channels[channel] != NULL) {
        IDirectSoundBuffer* bufferNo = channels[channel]->buffer;
        int sound = channels[channel]->sound;
        if (bufferNo != NULL && sound != -1 && sound < (int)sounds.size()) {
            SoundData* data = sounds[sound];
            if (data != NULL) {
                DWORD position = 0;
                if (data->streamed == true && data->stream != NULL) {
                    position = data->stream->Position();
                    good = true;
                } else {
                    HRESULT result = bufferNo->GetCurrentPosition(&position, NULL);
                    if (FAILED(result) != TRUE) {
                        good = true;
                    }
                }
                if (good == true) {
                    *time = (int)((__int64)position * 1000 / data->layout.lpwfxFormat->nAvgBytesPerSec);
                }
            }
        }
    }
    return good;
}

// FUNCTION: GC471 0x006146a0
bool CDirectSoundManager::Stop(unsigned channel)
{
    bool good = true;
    if (Ready() == true && channel < channels.size() && channels[channel] != NULL) {
        IDirectSoundBuffer* buffer = channels[channel]->buffer;
        if (buffer != NULL) {
            HRESULT result = buffer->Stop();
            if (FAILED(result) == TRUE) {
                good = false;
            }
        }
    }
    return good;
}

// FUNCTION: GC471 0x00614730
bool ChannelState::Apply()
{
    bool good = false;             // the original never sets it
    if (buffer != NULL) {
        float all = volume * own * fade;
        LimitVolume(&all);
        long level;
        if (all <= 0.0f) {
            level = DSBVOLUME_MIN;
        } else if (all >= 1.0f) {
            level = DSBVOLUME_MAX;
        } else {
            level = max(DSBVOLUME_MIN, min(DSBVOLUME_MAX, (int)(log10f(all) * 33.2f * 100.0f)));
        }
        HRESULT result = buffer->SetVolume(level);
        if (FAILED(result) == TRUE) {
            good = false;
        }
    }
    return good;
}

// FUNCTION: GC471 0x00614890
bool CDirectSoundManager::SetFade(unsigned channel, float fade)
{
    bool good = false;
    if (Ready() == true && channel < channels.size() && channels[channel] != NULL) {
        LimitVolume(&fade);
        channels[channel]->fade = fade;
        good = channels[channel]->Apply();
    }
    return good;
}

// FUNCTION: GC471 0x00614920
bool CDirectSoundManager::SetVolumes(unsigned channel, float volume, float own)
{
    bool good = false;
    if (Ready() == true && channel < channels.size() && channels[channel] != NULL) {
        LimitVolume(&volume);
        LimitVolume(&own);
        channels[channel]->volume = volume;
        channels[channel]->own = own;
        good = channels[channel]->Apply();
    }
    return good;
}

// FUNCTION: GC471 0x006149d0
bool CDirectSoundManager::SetOwnVolume(unsigned channel, float own)
{
    bool good = false;
    if (Ready() == true && channel < channels.size() && channels[channel] != NULL) {
        LimitVolume(&own);
        channels[channel]->own = own;
        good = channels[channel]->Apply();
    }
    return good;
}

// FUNCTION: GC471 0x00614a60
bool CDirectSoundManager::SetVolume(unsigned channel, float volume)
{
    bool good = false;
    if (Ready() == true && channel < channels.size() && channels[channel] != NULL) {
        LimitVolume(&volume);
        channels[channel]->volume = volume;
        good = channels[channel]->Apply();
    }
    return good;
}

// FUNCTION: GC471 0x00614af0
bool CDirectSoundManager::DropChannel(unsigned channel)
{
    bool good = false;             // the original never sets it
    if (channel < channels.size()) {
        SafeDelete(channels[channel]);
    }
    return good;
}

// FUNCTION: GC471 0x00614b30
bool SoundStream::Fill()
{
    bool good = false;
    if (file != NULL && buffer != NULL) {
        DWORD play = 0;
        DWORD safe = 0;
        unsigned finished = 0;
        bool fresh = false;
        buffer->GetCurrentPosition(&play, &safe);
        for (unsigned i = 0; i < 2; i++) {
            unsigned count = 0;
            unsigned done UNSET(0);
            bool ended UNSET(false);
            if (left > 0) {
                if (loop == true) {
                    left = 0;
                    played = 0;
                    fseek(file, (long)start, SEEK_SET);
                } else if (Playing() == true) {
                    done = Distance(play, lastPlay);
                    if (done >= left) {
                        buffer->Stop();
                        left = 0;
                        break;
                    } else {
                        left -= done;
                    }
                }
            }
            if (filled != true) {
                fseek(file, (long)(start + played), SEEK_SET);
                if (Playing() == true) {
                    count = Distance(play, write);
                } else {
                    count = size;
                }
                fresh = true;
            } else {
                if (play > write) {
                    count = play - write;
                } else if (play < write) {
                    count = size - write + play;
                }
                if (finished > size) {
                    count = size;
                }
            }
            ended = false;
            if (left > 0) {
                memset(&block[0], 0, count);
            } else {
                unsigned got = fread(&block[0], 1, count, file);
                if (got < count) {
                    count = got;
                    ended = true;
                }
            }
            count = CopySamples(buffer, &block[0], write, count);
            if (fresh == true) {
                buffer->SetCurrentPosition(write);
                play = write;
                lastPlay = write;
            } else {
                played = Distance(play, lastPlay) + played;
                lastPlay = play;
            }
            if (count > 0) {
                write = (write + count) % size;
                filled = true;
                wait = 0;
                good = true;
            }
            if (ended == true) {
                left = Distance(write, play);
            }
            finished += count;
            if (finished >= size) {
                break;
            }
            if (fresh == true) {
                break;
            }
        }
    }
    return good;
}

// FUNCTION: GC471 0x00614e80
void SoundStream::Update()
{
    if (wait >= 10u) {
        if (file != NULL && buffer != NULL) {
            if (Playing() == true) {
                Fill();
            } else {
                wait = 0;
            }
        }
        return;
    }
    wait++;
}

// FUNCTION: GC471 0x00614ee0
void CDirectSoundManager::Update()
{
    std::list<unsigned>::iterator it = streams.begin();
    while (it != streams.end()) {
        bool over = true;
        if (*it < channels.size() && channels[*it] != NULL && channels[*it]->sound != -1) {
            int sound = channels[*it]->sound;
            if (sounds[sound] != NULL && sounds[sound]->streamed == true && sounds[sound]->stream != NULL) {
                if (sounds[sound]->stream->Playing() == true) {
                    sounds[sound]->stream->Update();
                    over = false;
                }
            }
        }
        if (over == true) {
            it = streams.erase(it);
        } else {
            it++;
        }
    }
}

// FUNCTION: GC471 0x00615070
bool SoundStream::Seek(unsigned position)
{
    bool good = false;
    if (Playing() != true) {
        played = position;
        filled = false;
        good = Fill();
    }
    return good;
}

// FUNCTION: GC471 0x006150c0
bool CDirectSoundManager::Seek(unsigned channel, int time)
{
    bool good = false;
    if (Ready() == true && channel < channels.size() && channels[channel] != NULL) {
        IDirectSoundBuffer* bufferNo = channels[channel]->buffer;
        int sound = channels[channel]->sound;
        if (bufferNo != NULL && sound != -1 && sound < (int)sounds.size()) {
            SoundData* data = sounds[sound];
            if (data != NULL) {
                __int64 rate = data->layout.lpwfxFormat->nAvgBytesPerSec;
                DWORD position = (DWORD)(rate * time / 1000);
                if (data->streamed == true && data->stream != NULL) {
                    good = data->stream->Seek(position);
                } else {
                    HRESULT result = bufferNo->SetCurrentPosition(position);
                    if (FAILED(result) != TRUE) {
                        good = true;
                    }
                }
            }
        }
    }
    return good;
}

// FUNCTION: GC471 0x00615210
SoundStream::~SoundStream()
{
    Close();
}

// FUNCTION: GC471 0x00615230
void SoundData::Drop() throw()
{
    SafeDelete(stream);
    used = false;
}

// FUNCTION: GC471 0x00615250
SoundData::~SoundData()
{
    Drop();
}

// FUNCTION: GC471 0x00615280
bool CDirectSoundManager::DropSound(int sound)
{
    bool good = false;             // the original never sets it
    if (sound != -1 && sound < (int)sounds.size() && sounds[sound] != NULL) {
        sounds[sound]->Drop();
    }
    return good;
}

// FUNCTION: GC471 0x006152e0
bool CDirectSoundManager::DeleteSound(int sound)
{
    bool good = false;             // the original never sets it
    if (sound != -1 && sound < (int)sounds.size()) {
        SafeDelete(sounds[sound]);
    }
    return good;
}

// FUNCTION: GC471 0x00615330
void CDirectSoundManager::Release()
{
    ready = false;
    for (unsigned i = 0; i < channels.size(); i++) {
        DropChannel(i);
    }
    channels.clear();
    for (unsigned k = 0; k < sounds.size(); k++) {
        DeleteSound(k);
    }
    sounds.clear();
    RELEASE(primary);
    RELEASE(device);
}

// FUNCTION: GC471 0x00615410
bool CDirectSoundManager::Create(HWND window)
{
    if (ready != true) {
        HRESULT result = DirectSoundCreate8(NULL, &device, NULL);
        if (FAILED(result) != TRUE) {
            result = device->SetCooperativeLevel(window, DSSCL_PRIORITY);
            if (FAILED(result) != TRUE) {
                DSBUFFERDESC layout = {};
                layout.dwSize = sizeof(layout);
                layout.dwFlags = DSBCAPS_PRIMARYBUFFER;
                layout.dwBufferBytes = 0;
                layout.lpwfxFormat = NULL;
                result = device->CreateSoundBuffer(&layout, &primary, NULL);
                if (FAILED(result) != TRUE) {
                    WAVEFORMATEX format;
                    format.cbSize = sizeof(format);
                    format.wFormatTag = WAVE_FORMAT_PCM;
                    format.nChannels = 2;
                    format.nSamplesPerSec = 44100;
                    format.wBitsPerSample = 16;
                    format.nBlockAlign = format.nChannels * format.wBitsPerSample / 8;
                    format.nAvgBytesPerSec = format.nBlockAlign * format.nSamplesPerSec;
                    result = primary->SetFormat(&format);
                    if (FAILED(result) != TRUE) {
                        ready = true;
                    }
                }
            }
        }
        channels.clear();
        sounds.clear();
        if (ready != true) {
            Release();
        }
    }
    return ready;
}

// FUNCTION: GC471 0x006155b0
CDirectSoundManager::~CDirectSoundManager()
{
    Release();
}

// FUNCTION: GC471 0x00615630
void CDirectSoundManager::MakeChannels(unsigned count)
{
    if (count > channels.size()) {
        channels.resize(count, NULL);
    }
}

// FUNCTION: GC471 0x00615660
CDirectSoundManager::CDirectSoundManager() : device(NULL), primary(NULL), ready(false)
{
}

/** Which speakers a sound with 0 to 8 channels goes to, as Windows wants it. 0 leaves it to Windows. */
// GLOBAL: GC471 0x006ef028
static const DWORD SPEAKERS[9] = {
    0, KSAUDIO_SPEAKER_MONO, KSAUDIO_SPEAKER_STEREO, KSAUDIO_SPEAKER_STEREO | SPEAKER_LOW_FREQUENCY,
    KSAUDIO_SPEAKER_SURROUND, KSAUDIO_SPEAKER_QUAD | SPEAKER_LOW_FREQUENCY, KSAUDIO_SPEAKER_5POINT1, 0, KSAUDIO_SPEAKER_7POINT1
};
/** The code of plain PCM in the extensible format. */
// GLOBAL: GC471 0x006f893c
static const GUID PCM_FORMAT = { 1, 0, 0x10, { 0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71 } };

// FUNCTION: GC471 0x006156f0
bool CDirectSoundManager::SetFormat(SoundData* sound, const void* data, unsigned size)
{
    bool good = false;
    if (sound != NULL && data != NULL && size > 0) {
        if (size > sizeof(WAVEFORMATEX)) {
            size = sizeof(WAVEFORMATEX);
        }
        sound->format.resize(max(size, sizeof(WAVEFORMATEX)));
        memcpy_s(&sound->format.at(0), size, data, size);
        WAVEFORMATEX* format = (WAVEFORMATEX*)&sound->format.at(0);
        if (format->wFormatTag == WAVE_FORMAT_PCM) {
            if (format->nChannels > 2 && format->nChannels < 9) {
                WAVEFORMATEXTENSIBLE more = {};
                more.Format.cbSize = sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX);
                more.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
                more.Format.nChannels = format->nChannels;
                more.Format.nSamplesPerSec = format->nSamplesPerSec;
                more.Format.wBitsPerSample = format->wBitsPerSample;
                more.Format.nBlockAlign = more.Format.nChannels * more.Format.wBitsPerSample / 8;
                more.Format.nAvgBytesPerSec = more.Format.nBlockAlign * more.Format.nSamplesPerSec;
                more.Samples.wValidBitsPerSample = more.Format.wBitsPerSample;
                more.dwChannelMask = SPEAKERS[format->nChannels];
                more.SubFormat = PCM_FORMAT;
                sound->format.resize(sizeof(more));
                memcpy_s(&sound->format.at(0), sizeof(more), &more, sizeof(more));
                format = (WAVEFORMATEX*)&sound->format.at(0);
            }
            sound->layout.lpwfxFormat = format;
            good = true;
        } else {
            sound->format.clear();
        }
    }
    return good;
}

// FUNCTION: GC471 0x006158d0
bool CDirectSoundManager::Copy(unsigned channel, int sound)
{
    bool good = false;
    if (Ready() == true && channel < channels.size() && sound != -1 && sound < (int)sounds.size()) {
        ChannelState* record = channels[channel];
        SoundData* data = sounds[sound];
        if (record != NULL && data != NULL && record->buffer != NULL) {
            if (data->streamed == true) {
                if (data->stream->Fill() == true) {
                    record->sound = sound;
                    good = true;
                }
            } else {
                if (CopySamples(record->buffer, &data->samples.at(0), 0, data->layout.dwBufferBytes) > 0) {
                    record->sound = sound;
                    good = true;
                }
            }
        }
    }
    return good;
}

// FUNCTION: GC471 0x006159d0
bool CDirectSoundManager::Restore(unsigned channel)
{
    bool good = false;
    if (Ready() == true && channel < channels.size() && channels[channel] != NULL) {
        IDirectSoundBuffer* bufferNo = channels[channel]->buffer;
        int sound = channels[channel]->sound;
        if (bufferNo != NULL && sound != -1 && (unsigned)sound < sounds.size()) {
            DWORD status;
            HRESULT result = bufferNo->GetStatus(&status);
            if (FAILED(result) != TRUE) {
                if (status & DSBSTATUS_BUFFERLOST) {
                    result = bufferNo->Restore();
                    if (FAILED(result) != TRUE) {
                        good = Copy(channel, sound);
                    }
                } else {
                    good = true;
                }
            }
        }
    }
    return good;
}

// FUNCTION: GC471 0x00615ae0
bool CDirectSoundManager::Usable(unsigned channel)
{
    bool good = false;
    if (Ready() == true && channel < channels.size() && channels[channel] != NULL) {
        IDirectSoundBuffer* buffer = channels[channel]->buffer;
        if (buffer != NULL) {
            DWORD status;
            HRESULT result = buffer->GetStatus(&status);
            if (FAILED(result) != TRUE) {
                if (status & DSBSTATUS_BUFFERLOST) {
                    if (Restore(channel) == true) {
                        good = true;
                    }
                } else {
                    good = true;
                }
            }
        }
    }
    return good;
}

// FUNCTION: GC471 0x00615ba0
bool CDirectSoundManager::Play(unsigned channel, bool loop, bool rewind, bool stream)
{
    bool good = false;
    if (Ready() == true && Usable(channel) == true) {
        DWORD flags = loop == true ? DSBPLAY_LOOPING : 0;
        if (rewind == true) {
            channels[channel]->buffer->SetCurrentPosition(0);
        }
        if (channels[channel]->sound != -1 && channels[channel]->sound < (int)sounds.size() &&
            sounds[channels[channel]->sound]->streamed == true) {
            flags |= DSBPLAY_LOOPING;      // the buffer turns, the stream ends the sound
        }
        HRESULT value = channels[channel]->buffer->Play(0, 0, flags);
        if (FAILED(value) != TRUE) {
            if (stream == true) {
                std::list<unsigned>::iterator it = std::find(streams.begin(), streams.end(), channel);
                if (it == streams.end()) {
                    streams.push_back(channel);
                }
                sounds[channels[channel]->sound]->stream->loop = loop;
            }
            good = true;
        }
    }
    return good;
}

// FUNCTION: GC471 0x00615d80
bool SoundStream::Attach(IDirectSoundBuffer* newBuffer, void* unused)
{
    bool good = false;
    if (newBuffer != NULL && unused != NULL) {
        DSBCAPS caps = {};
        caps.dwSize = sizeof(caps);
        HRESULT result = newBuffer->GetCaps(&caps);
        if (FAILED(result) != TRUE) {
            size = caps.dwBufferBytes;
            played = 0;
            lastPlay = 0;
            left = 0;
            write = 0;
            filled = false;
            buffer = newBuffer;
            block.resize(size, 0);
            buffer->SetCurrentPosition(0);
            good = true;
        }
    }
    return good;
}

// FUNCTION: GC471 0x00615e60
bool CDirectSoundManager::SetSound(unsigned channel, int sound)
{
    bool good = false;
    if (Ready() == true && sound != -1 && sound < (int)sounds.size() && sounds[sound] != NULL) {
        while (channel >= channels.size()) {
            channels.push_back(NULL);
        }
        if (channel < channels.size()) {
            ChannelState* state = channels[channel];
            if (state == NULL) {
                // The reference keeps one more temporary, as the original has.
                state = static_cast<ChannelState* const&>(new ChannelState);
                channels[channel] = state;
            } else {
                state->Release();
            }
            if (state != NULL) {
                sounds[sound]->layout.dwFlags = sounds[sound]->streamed == true ?
                    DSBCAPS_LOCDEFER | DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLPOSITIONNOTIFY | DSBCAPS_CTRLVOLUME | DSBCAPS_STATIC :
                    DSBCAPS_LOCDEFER | DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLVOLUME | DSBCAPS_STATIC;
                HRESULT result = device->CreateSoundBuffer(&sounds[sound]->layout, &state->buffer, NULL);
                if (FAILED(result) != TRUE) {
                    if (sounds[sound]->streamed == true) {
                        if (sounds[sound]->stream->Attach(state->buffer, &sounds[sound]->format.at(0)) == true) {
                            good = Copy(channel, sound);
                        }
                    } else {
                        good = Copy(channel, sound);
                    }
                }
            }
        }
    }
    return good;
}

// FUNCTION: GC471 0x00616080
SoundData::SoundData() : used(false), streamed(false), stream(NULL)
{
    memset(&layout, 0, sizeof(layout));
    layout.dwSize = sizeof(layout);
    layout.dwFlags = DSBCAPS_LOCDEFER | DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLVOLUME | DSBCAPS_STATIC;
    layout.guid3DAlgorithm = GUID_NULL;
}

// FUNCTION: GC471 0x00616150
SoundStream::SoundStream() : wait(0), loop(false), file(NULL), start(0), played(0), lastPlay(0), left(0), size(0),
                             unknown2C(0), write(0), filled(false), buffer(NULL)
{
}

// FUNCTION: GC471 0x006161f0
SoundData* CDirectSoundManager::FreeSound(int* sound)
{
    SoundData* data = NULL;
    if (Ready() == true) {
        for (unsigned i = 0; i < sounds.size(); i++) {
            if (sounds[i] == NULL) {
                sounds[i] = new SoundData;
                if (sounds[i] != NULL) {
                    *sound = i;
                    data = sounds[i];
                    break;
                }
            } else if (sounds[i]->used != true) {
                *sound = i;
                data = sounds[i];
                break;
            }
        }
        if (data == NULL) {
            data = new SoundData;
            if (data != NULL) {
                sounds.push_back(data);
                *sound = sounds.size() - 1;
            }
        }
    }
    return data;
}

#ifdef PORT_FILES                  // our program looks files up in its own data folders
/**
 * Opens a file that is played from the disk (`port/flow/files.cpp`).
 * @param[out] file  The open file.
 * @param path       Path as in the original.
 * @return False when there is no such file.
 */
bool OpenStreamFile(FILE** file, const char* path);
#endif

// FUNCTION: GC471 0x006163c0
int CDirectSoundManager::AddStream(const std::string& path)
{
    int number = -1;
    if (Ready() == true) {
        FILE* file = NULL;
#ifdef PORT_FILES
        if (OpenStreamFile(&file, path.c_str())) {
#else
        if (fopen_s(&file, path.c_str(), "rb") == 0) {
#endif
            std::vector<char> head;
            unsigned size = 12;
            head.resize(size, 0);
            if (fread(&head[0], 1, size, file) == size && strncmp(&head[0], "RIFF", 4) == 0 && strncmp(&head[8], "WAVE", 4) == 0) {
                bool gotFormat = false;
                bool samplesFound = false;
                fpos_t first = 0;
                unsigned total = 0;
                int freeSlot = 0;
                SoundData* loaded = FreeSound(&freeSlot);
                if (loaded != NULL) {
                    while (true) {
                        size = 8;
                        head.resize(size, 0);
                        if (fread(&head[0], 1, size, file) != size) {
                            break;
                        } else {
                            memcpy_s(&size, 4, &head[4], 4);
                            if (size > 0) {
                                if (gotFormat != true && strncmp(&head[0], "fmt ", 4) == 0) {
                                    std::vector<char> format;
                                    format.resize(size, 0);
                                    if (fread(&format[0], 1, size, file) == size) {
                                        gotFormat = SetFormat(loaded, &format[0], size);
                                    }
                                } else if (samplesFound != true && strncmp(&head[0], "data", 4) == 0) {
                                    if (fgetpos(file, &first) == 0) {
                                        total = size;
                                        samplesFound = true;
                                    }
                                    fseek(file, size, SEEK_CUR);
                                } else {
                                    fseek(file, size, SEEK_CUR);
                                }
                            }
                        }
                        if (gotFormat == true && samplesFound == true) {
                            break;
                        }
                    }
                    if (gotFormat == true && samplesFound == true) {
                        if (loaded->stream == NULL) {
                            loaded->stream = new SoundStream;
                        }
                        if (loaded->stream != NULL) {
                            number = freeSlot;
                            loaded->layout.dwBufferBytes = (DWORD)(loaded->layout.lpwfxFormat->nAvgBytesPerSec * 3.0f);
                            loaded->streamed = true;
                            loaded->stream->Close();
                            loaded->stream->file = file;
                            loaded->stream->start = first;
                            loaded->stream->total = total;
                            loaded->used = true;
                            fseek(file, (long)first, SEEK_SET);
                        }
                    } else {
                        fclose(file);
                    }
                }
            }
        }
    }
    return number;
}

// FUNCTION: GC471 0x006167d0
int CDirectSoundManager::AddSound(const char* data, unsigned size, int reserve)
{
    int number = -1;
    if (Ready() == true && data != NULL && size >= 12 && strncmp(data, "RIFF", 4) == 0 && strncmp(data + 8, "WAVE", 4) == 0) {
        unsigned atId = 12;
        bool hasFormat = false;
        bool hasSamples = false;
        int theFree = 0;
        SoundData* soundNo = FreeSound(&theFree);
        if (soundNo != NULL) {
            while (atId + 8 < size) {
                unsigned length = 0;
                memcpy_s(&length, 4, data + atId + 4, 4);
                if (length > 0 && atId + length + 8 <= size) {
                    if (hasFormat != true && strncmp(data + atId, "fmt ", 4) == 0) {
                        hasFormat = SetFormat(soundNo, data + atId + 8, length);
                    } else if (hasSamples != true && strncmp(data + atId, "data", 4) == 0) {
                        if (reserve > 0 && soundNo->samples.capacity() < reserve) {
                            soundNo->samples.reserve(reserve);
                        }
                        if (soundNo->samples.size() < length) {
                            soundNo->samples.resize(length);
                        }
                        memcpy_s(&soundNo->samples.at(0), length, data + atId + 8, length);
                        soundNo->layout.dwBufferBytes = length;
                        hasSamples = true;
                    }
                }
                atId += length + 8;
                if (hasFormat == true && hasSamples == true) {
                    break;
                }
            }
            if (hasFormat == true && hasSamples == true) {
                number = theFree;
                soundNo->streamed = false;
                soundNo->used = true;
            }
        }
    }
    return number;
}

// FUNCTION: GC471 0x0065a860
Vibration::~Vibration()
{
    StopVibration();
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x004278a0 ??_GCDirectSoundManager@@UAEPAXI@Z
// FUNCTION: GC471 0x00428250 ??_GCSoundManager@@UAEPAXI@Z
