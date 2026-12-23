/**
 * @file
 * The game's sound: named effects, music in two stems and the navigator's voice. Also the cabinet's lamps.
 *
 * CSoundManager plays everything the game is heard with, see GuideVoice(). It uses the DirectSound layer in `sound.h`.
 *
 * Words used here:
 * - **Kind**: a #SoundKind. Each has its own volume and its own channels.
 * - **Stem**: one of the two files of a song, which play together. `_BGM.wav` is the music, `_SHOT.wav` the hits of
 *   the chart. The gate of the hit audio (Judge::GateShot()) silences only the second.
 * - **Lists**: `SEList.csv`, `BGMList.csv` and `VoiceList.csv` in `data/sound`. They name the sounds and give each
 *   its volume in percent. Case does not matter in names.
 *
 * The lamps (CabinetLights) are here because earlier notes took their class for an announcer. They make no sound.
 */
#pragma once

#include "note.h"
#include <list>
#include <string>
#include <vector>

class GameFile;
class SoundStream;
class Vibration;

/** Kinds of sound. Each has its own volume, set by the operator, and its own channels. */
enum SoundKind {
    SOUND_SYSTEM = 0,              ///< Coin and error sounds, and the one that ends the attract loop.
    SOUND_EFFECT = 1,              ///< Sounds of the menus. The tap sounds have its volume too.
    SOUND_MUSIC = 2,               ///< Songs, previews and menu tunes.
    SOUND_VOICE = 3,               ///< The navigator.
    SOUND_KINDS = 4                ///< Number of kinds.
};

/** The channels of CDirectSoundManager. Each entry is the first of a group, which ends where the next begins. */
enum SoundChannel {
    CHANNEL_SYSTEM = 0,            ///< Two for #SOUND_SYSTEM, used in turn.
    CHANNEL_EFFECT = 2,            ///< Four for #SOUND_EFFECT, used in turn.
    CHANNEL_ADLIB = 6,             ///< Two with the ad-lib sound, used in turn.
    CHANNEL_TAP_1 = 8,             ///< Two with the tap sound of the right booster, used in turn.
    CHANNEL_TAP_2 = 10,            ///< Two with the tap sound of the left booster, used in turn.
    CHANNEL_MUSIC = 12,            ///< Two for the music, one per #Stem.
    CHANNEL_VOICE = 14,            ///< One for the navigator.
    CHANNEL_COUNT = 15             ///< Number of channels.
};

/** The two files of a song that play together. Music from the lists has only the first. */
enum Stem {
    STEM_BGM = 0,                  ///< The music, `_BGM.wav`.
    STEM_SHOT = 1,                 ///< The hits of the chart, `_SHOT.wav`. Muted after a MISS.
    STEM_COUNT = 2                 ///< Number of stems.
};

/** Indexes of CSoundManager::ids. */
enum {
    ID_ADLIB,                      ///< The ad-lib sound.
    ID_TAP_1,                      ///< The tap sound of the right booster.
    ID_TAP_2,                      ///< The tap sound of the left booster.
    ID_MUSIC,                      ///< The first #Stem. The second is at 4.
    ID_VOICE = 5,                  ///< The navigator's line.
    ID_COUNT = 6                   ///< Number of entries.
};

/** The lists of sounds, as indexes of CSoundManager::sounds. */
enum {
    LIST_EFFECT,                   ///< `SEList.csv`
    LIST_MUSIC,                    ///< `BGMList.csv`
    LIST_VOICE,                    ///< `VoiceList.csv`
    LIST_COUNT                     ///< Number of lists. Also stands for "no list", see SoundEndCall::list.
};

/** A row of the sound lists. 72 bytes. Owned by CSoundManager::sounds. */
struct ListedSound {
    /** Makes an empty row. */
    ListedSound() throw();
    /** Releases the file. */
    ~ListedSound();
    /** Releases the file, if there is one. */
    void DropFile();

    std::string path;              ///< +00 The file, such as `data/sound/SE_MOVE.WAV`. In capitals, except voices.
    std::string name;              ///< +1C The file's name up to the first dot, by which the game asks for it.
    float volume;                  ///< +38 0 to 1.
    bool preload;                  ///< +3C Kept in memory from the start. Other sounds cannot be played by name.
    GameFile* file;                ///< +40 The file while it loads, else NULL. Owned.
    int sound;                     ///< +44 Number in CDirectSoundManager::sounds. -1 when it is not loaded.
};

/**
 * Called when a sound has ended. Returns true to be dropped, false to be asked again in the next frame.
 *
 * Gets the name (empty for a sound started by number), the list (#LIST_COUNT for one started by name) and the index in
 * it. Nothing in the decompiled source passes such a function.
 */
typedef bool (*SoundEnd)(const char* name, int list, int index);

/** A call that is due when a sound has ended. 44 bytes. Owned by CSoundManager::endCalls. */
struct SoundEndCall {
    /**
     * Notes a call.
     * @param newChannel  Channel to watch. Callers pass 0 and set it later.
     * @param newName     Name of the sound, or empty.
     * @param newList     Its list, or #LIST_COUNT.
     * @param newIndex    Its index in the list.
     * @param newCall     The function.
     */
    SoundEndCall(int newChannel, std::string newName, int newList, int newIndex, SoundEnd newCall);
    /**
     * Sets the channel to watch, once it is known.
     * @param newChannel  Channel number.
     * @callers CSoundManager::StartSound()
     */
    void SetChannel(int newChannel);
    /** Makes the call if the channel is silent. True when this object is no longer needed. */
    bool Update();

    unsigned channel;              ///< Channel to watch.
    std::string name;              ///< +04 First value for the function.
    int list;                      ///< +20 Second value.
    int index;                     ///< +24 Third value.
    SoundEnd call;                 ///< +28 The function.
};

/** Directions of a fade. */
enum {
    FADE_IN = 0,                   ///< From silence to full volume.
    FADE_OUT = 1                   ///< From the present volume to silence, then the channel is stopped.
};
/** A running fade of one channel. 20 bytes. Owned by CSoundManager::fades. */
struct SoundFade {
    /**
     * Begins a fade at the channel's present volume.
     * @param newChannel    Channel number.
     * @param newMode       #FADE_IN or #FADE_OUT.
     * @param milliseconds  How long it takes.
     */
    SoundFade(unsigned newChannel, int newMode, unsigned milliseconds);
    /** The channel. */
    // EXTERN: GC471 0x0040b760
    unsigned Channel();
    /** Moves the fade on by a frame. True when it is over, for #FADE_OUT also when the sound has ended by itself. */
    bool Update();

    unsigned channel;              ///< Channel number.
    int mode;                      ///< +04 #FADE_IN or #FADE_OUT.
    float from;                    ///< +08 Volume at the start, 0 to 1. A #FADE_IN ignores it and starts at 0.
    unsigned frames;               ///< +0C Length in frames.
    unsigned at;                   ///< +10 Frames done.
};

/**
 * Plays all sounds of the game. 236 bytes. There is one, see GuideVoice().
 *
 * Until Setup() is done all functions do nothing and return the empty value. Volumes are 0 to 1, everything below
 * 0.01 counts as 0.
 */
class CSoundManager {
public:
    /** Makes a manager that cannot play yet, with all volumes at 1. */
    CSoundManager();
    /** Same as Clear(). */
    virtual ~CSoundManager();

    /**
     * Opens the sound device, reads the lists and loads the sounds that stay in memory. One step per call.
     * @return True when all is ready. False while it works, and after an error, when it starts over with the next call.
     * @callers StartSoundManager()
     * @quirk If a sound that stays in memory is missing or damaged, this waits for it for ever.
     */
    bool Setup();
    /** Stops everything, drops all sounds and lists and closes the sound device. Setup() can start again. */
    void Clear();
    /** Once per frame: calls for ended sounds, fades, motors and streams. Called by CLoopLastTask::Update(). */
    void Update();

    /**
     * Plays a sound by its name in the lists. Without such a sound in memory nothing happens.
     *
     * Music started this way is only one file and has nothing to do with LoadMusic().
     * @param kind  A #SoundKind. Decides about channel and volume.
     * @param name  Name in the lists without the ending, such as `SE_MOVE`.
     * @param loop  Plays again and again.
     * @param from  Where to begin, in ms.
     * @param fade  Fades in over that many ms. 0 starts at full volume.
     * @param call  Called when the sound has ended, or NULL.
     * @callers The screens, in many places
     */
    void Start(int kind, const char* name, bool loop, int from, unsigned fade, SoundEnd call);
    /**
     * Plays a sound by its place in a list. Only the original's test menu does.
     * @param kind   A #SoundKind.
     * @param list   #LIST_EFFECT, #LIST_MUSIC or #LIST_VOICE.
     * @param index  Row of the list, from 0.
     * @param loop   Plays again and again.
     * @param from   Where to begin, in ms.
     * @param fade   Fades in over that many ms.
     * @param call   Called when the sound has ended, or NULL.
     */
    void StartListed(int kind, int list, unsigned index, bool loop, int from, unsigned fade, SoundEnd call);
    /**
     * Stops all sounds of a kind. The tap sounds are not touched.
     * @param kind  A #SoundKind.
     * @param fade  Fades out over that many ms. 0 stops now.
     * @callers Screens and the tasks for preview and voice, in many places
     */
    void Stop(int kind, unsigned fade);
    /**
     * Stops all kinds.
     * @param system  False lets the coin and error sounds play on.
     * @param fade    Fades out over that many ms. 0 stops now.
     * @callers The original's main program (`00638EC0`)
     */
    void StopAll(bool system, unsigned fade);
    /**
     * Whether any sound of a kind is playing. The tap sounds do not count.
     * @param kind  A #SoundKind.
     * @return True while one plays, also when it is muted or fading out.
     * @callers CVoiceTask::Update(), CStageBgmTask::Update(), CTuneGameManager::SyncMusic()
     */
    bool IsPlaying(int kind);
    /**
     * Whether a sound is playing. Only the original's test menu asks.
     * @param name  Name in the lists.
     * @return True while it plays.
     */
    bool IsNamePlaying(const char* name);
    /**
     * How far a sound has played. For music this is the first stem, `_BGM.wav`.
     * @param kind  A #SoundKind. Its first channel that has a sound is asked.
     * @return Milliseconds, -1 when there is no sound.
     * @callers CTuneGameManager::SyncMusic(), CStageBgmTask::Update(), UpdateMusic()
     */
    int Position(int kind);
    /**
     * Sets the volume of a kind, also for what is playing. #SOUND_EFFECT does not reach a tap sound until its next
     * start.
     * @param kind    A #SoundKind.
     * @param volume  0 to 1.
     * @callers CGameTotalTask::Update(), CDemoLoopTask::Init()
     */
    void SetVolume(int kind, float volume);
    /**
     * Sets the volume of everything.
     * @param volume  0 to 1.
     * @callers CSoundManager::CSoundManager()
     * @quirk Only the constructor calls it, and there it does nothing, because the manager is not ready. So #master is
     *        always 1.
     */
    void SetMasterVolume(float volume);
    /**
     * Length of a list. Only the original's test menu asks.
     * @param list  #LIST_EFFECT, #LIST_MUSIC or #LIST_VOICE.
     * @return Number of rows.
     */
    int ListCount(int list);

    // ---- Music. LoadMusic starts loading, MusicLoading returns false when it can start.
    /**
     * Drops the music there is and begins to load another.
     *
     * Looks for `data/stage/sound/<song><bgm>_BGM.wav` and `<song><shot>_SHOT.wav`. If one of them is missing, it takes
     * `data/sound/<song>.wav` as the only stem. A `<song>_VIB.csv` in the same folder goes to the motors.
     * @param song        Start of the files' names, SongData::folder or a name from `BGMList.csv`.
     * @param bgm         What the difficulty adds to the first name, SongData::music.
     * @param shot        What it adds to the second, SongData::shots.
     * @param bgmVolume   Volume of the first stem, 0 to 1.
     * @param shotVolume  Volume of the second.
     * @param stream      True plays from the disk, false loads all of it into memory.
     * @return False when the files are missing. Then there is nothing to wait for.
     * @callers CTuneGameManager::Run(), CStageBgmTask::Update(), LoadListedMusic()
     * @quirk With `stream`, music from `data/sound` gives false although it was opened. The game never streams it.
     */
    bool LoadMusic(const char* song, const char* bgm, const char* shot, float bgmVolume, float shotVolume, bool stream);
    /**
     * LoadMusic() for a row of `BGMList.csv`, with the volume from there.
     * @param index   Row, from 0: 0 is the tune of the menus, 2 that of the result.
     * @param stream  True plays from the disk. The game always passes false.
     * @return False when there is no such row or file.
     * @callers CGameTask::Update(), CStageBgmTask::Update()
     */
    bool LoadListedMusic(unsigned index, bool stream);
    /** Does nothing. Called after each LoadMusic() that worked. */
    void MusicRequested();
    /**
     * Goes on with loading. To be called every frame after LoadMusic() until it returns false.
     * @return True while it loads. False when StartMusic() may be called.
     * @callers CTuneGameManager::Run(), CStageBgmTask::Update(), CGameTask::Update()
     * @quirk For a file that is not a sound it returns true for ever, and the game waits.
     */
    bool MusicLoading();
    /**
     * Starts both stems from where they stand, one directly after the other.
     * @param fade  Fades in over that many ms. 0 starts at full volume.
     * @param loop  Plays again and again.
     * @callers CTuneGameManager::Run(), CStageBgmTask::Update(), CGameTask::Update()
     */
    void StartMusic(unsigned fade, bool loop);
    /**
     * Moves both stems to another place. Music from the disk moves only while it is stopped.
     * @param time  Milliseconds from the start.
     * @callers CTuneGameManager::SyncMusic(), CStageBgmTask::Update(), CGameTask::Update(), MusicLoading()
     */
    void SeekMusic(int time);
    /** Stops the music at once and drops both stems and the list for the motors. */
    void DropMusic();

    // ---- The navigator's voice, in the same way. Only CVoiceTask uses it.
    /**
     * Drops the line there is and begins to load another.
     * @param name  Path below `data/sound` without the ending. Must be in `VoiceList.csv` with a volume above 0.
     * @return False when it is not in the list or the file is missing. Do not call VoiceLoading() then.
     * @callers CVoiceTask::Update()
     */
    bool LoadVoice(const char* name);
    /** Does nothing. Called after each LoadVoice() that worked. */
    void VoiceRequested();
    /**
     * Goes on with loading. To be called every frame after LoadVoice() until it returns false.
     * @return True while it loads. False when StartVoice() may be called. True for ever without a line to load, and for
     *         a file that is not a sound.
     */
    bool VoiceLoading();
    /** Plays the line once. Called by CVoiceTask::Update(). */
    void StartVoice();
    /** Stops the line at once and drops it. */
    void DropVoice();

    // ---- Hit sounds
    /**
     * Chooses the player's tap sounds. Without such a set nothing changes.
     * @param id  Id of a set in `se.dat`, see SoundSetData.
     * @callers CTuneGameManager::Run(), CAuditionGameSE::Start()
     */
    void SetTapSound(int id);
    /** Chooses `SE_ARRANGE`, `TAP_SE1` and `TAP_SE2`. Called by Setup(). */
    void DefaultTapSound();
    /**
     * Plays the ad-lib sound. The name is misleading: it plays nothing else.
     * @param silent  Not 0 plays it muted, which has the sound ready before a song.
     * @callers CTuneGameManager::UpdateFeedback(), CTuneGameManager::DrawNotes(), CTuneGameManager::Run(),
     *          CAuditionGameSE::Update()
     */
    void Play(int silent);
    /**
     * Plays the sound of a press that no note asked for.
     * @param right   True for the right booster (#ID_TAP_1), false for the left one (#ID_TAP_2).
     * @param silent  Not 0 plays it muted, see Play().
     * @callers CTuneGameManager::UpdateFeedback(), CTuneGameManager::Run(), CAuditionGameSE::Update()
     * @quirk Looks at the sound of the other booster to see whether there is one. Both are always set together.
     */
    void PlayFreeTap(bool right, int silent);
    /**
     * Silences the hit audio, the second #Stem. It plays on without being heard.
     * @param lane  Lane number. Only lane 0 does anything.
     * @callers CTuneGameManager::UpdateFeedback(), in every frame while the gate is closed
     */
    void Mute(unsigned lane);
    /**
     * Makes the hit audio heard again.
     * @param lane  Lane number. Only lane 0 does anything.
     * @callers CTuneGameManager::UpdateFeedback(), in every frame while the gate is open
     */
    void Unmute(unsigned lane);

private:
    /** Deletes all rows of the lists. The sounds themselves stay with the device. */
    void DropLists();
    /**
     * Adds the lines `name.wav,volume,unused,preload` of a file to a list. The volume is in percent.
     * @param list  #LIST_EFFECT, #LIST_MUSIC or #LIST_VOICE.
     * @param text  The file. Lines that begin with `//` are skipped.
     * @param size  Its size in bytes.
     * @return False when a line has 256 characters or more. The rows before it have been added.
     * @callers Setup()
     * @quirk An empty line ends the list, or crashes the program if it still has its carriage return. The header in the
     *        files calls the third number "loop", but it is ignored.
     */
    bool ReadList(unsigned list, char* text, unsigned size);
    /**
     * The volume that the lists give a sound.
     * @param sound  Number of the sound at the device.
     * @return 0 to 1. 0 when no list has it.
     * @callers StartSound(), LoadTapSounds()
     */
    float VolumeOf(int sound);
    /**
     * The volume that the lists give a name.
     * @param name  Name without the ending.
     * @return 0 to 1. 0 when no list has it.
     * @callers LoadVoice()
     */
    float NamedVolume(const std::string& name) throw();
    /**
     * Finds a sound by its name.
     * @param name  Name without the ending.
     * @return Number at the device. -1 when no list has it or it is not in memory.
     * @callers Start(), IsNamePlaying(), SetTapSound(), DefaultTapSound()
     */
    int FindSound(const std::string& name) throw();
    /** Empties the channels of the ad-lib and tap sounds. */
    void StopTapSounds();
    /** Puts the ad-lib and tap sounds of #ids into their channels, so that they start without delay. */
    void LoadTapSounds();
    /**
     * Sets the volume of the hit audio.
     * @param lane    Lane number. Only lane 0 has a sound to change, the second #Stem.
     * @param volume  Part of its normal volume, 0 to 1.
     * @callers Mute(), Unmute()
     */
    void SetLaneVolume(int lane, float volume);
    /**
     * Begins a fade and ends any other of the channel.
     * @param channel  Channel number.
     * @param mode     #FADE_IN or #FADE_OUT.
     * @param time     Length in ms. 0 has the effect at once.
     * @callers StartSound(), StartMusic(), StartVoice(), Stop()
     */
    void Fade(unsigned channel, int mode, unsigned time);
    /**
     * Puts a sound into the next channel of its kind and plays it.
     * @param kind   A #SoundKind.
     * @param sound  Number at the device. -1 plays nothing.
     * @param loop   Plays again and again.
     * @param from   Where to begin, in ms.
     * @param fade   Fades in over that many ms.
     * @param end    Call for the end of the sound, or NULL. Owned from here on, and deleted if nothing plays.
     * @callers Start(), StartListed()
     */
    void StartSound(int kind, int sound, bool loop, int from, unsigned fade, SoundEndCall* end);
    /**
     * Moves the motors with the music. When the first stem has ended, it mutes both and stops the motors.
     * @callers Update()
     */
    void UpdateMusic();

public:
    bool ready;                    ///< +04 Setup() is done.
    int step;                      ///< +08 Step of Setup(): 0 device, 1 open lists, 2 read them, 3 load sounds, 4 done.
    float master;                  ///< +0C Volume of everything, always 1.
    std::vector<GameFile*> listFiles;                         ///< +10 The lists while they load. Owned.
    std::vector<std::vector<ListedSound*> > sounds;           ///< +28 The rows of each list. Owned.
    std::vector<float> volumes;                               ///< +40 Volume of each #SoundKind, 0 to 1.
    std::vector<int> ids;                                     ///< +58 Numbers of the sounds in fixed channels, by
                                                              ///< #ID_ADLIB to #ID_VOICE. -1 for none.
    std::vector<GameFile*> stemFiles;                         ///< +70 The stems' files while they load. Owned.
    std::vector<float> stemVolumes;                           ///< +88 Volume of each #Stem, 0 to 1.
    GameFile* voiceFile;           ///< +A0 The navigator's line while it loads. Owned.
    float voiceVolume;             ///< +A4 Its volume, 0 to 1.
    std::list<SoundEndCall*> endCalls;                        ///< +A8 Calls for the end of sounds. Owned.
    std::list<SoundFade*> fades;                              ///< +C4 Running fades, one per channel at most. Owned.
    bool musicStarted;             ///< +E0 StartMusic() was called and the music has not ended.
    bool streamed;                 ///< +E1 The music plays from the disk.
    GameFile* vibrationFile;       ///< +E4 The list for the motors while it loads, else NULL. Owned.
    Vibration* vibration;          ///< +E8 Moves the motors with the music. NULL without a list. Owned.
};

/**
 * The game's one sound manager, for all sounds. The name is misleading: the navigator is only one of them.
 *
 * NULL before StartSoundManager().
 */
CSoundManager* GuideVoice();
/** Makes the sound manager at the first call, then goes on with its Setup(). True when all sounds are ready. */
bool StartSoundManager();
/** Deletes the sound manager, at the end of the program. */
void EndSoundManager();

/** The color of a lamp: red, green, blue, 0 to 255 each. A white lamp has one number. Also other lists of bytes. */
typedef std::vector<unsigned char> LampColor;
/**
 * One lamp group of the cabinet. 308 bytes.
 *
 * Two classes that are not decompiled do the work: `CLedFullColor`, and `CLedSimpleColor` for the white lamps in the
 * two big buttons. Our program makes none.
 *
 * | Mode | The lamp |
 * |---|---|
 * | 0 | Is off |
 * | 1 | Stays as it is |
 * | 2 | Shows the start colors in turn, for ever |
 * | 3 | Fades through all turns once, then changes to mode 1 |
 * | 4 | Fades through all turns, for ever |
 * | 5, 6 | Shows what SetColor() and SetLevel() say. 5 is used during a song |
 */
class CLedDevice {
public:
    /**
     * Sets the brightness.
     * @param level  0 off to 255. The color is multiplied by it.
     * @callers The functions of CabinetLights
     */
    // EXTERN: GC471 0x00629710
    void SetLevel(unsigned char level);
    /** Has the next Send() leave out the animation once, so that it shows what was just set. Clears #resting. */
    // EXTERN: GC471 0x00412340
    void Wake();
    /** The brightness, 0 to 255. */
    // EXTERN: GC471 0x00412360
    unsigned char Level();
    /** The color without the brightness. Still belongs to the lamp. */
    // EXTERN: GC471 0x00412380
    LampColor* Colors();
    /** The mode, see the table above. */
    // EXTERN: GC471 0x00440d50 ?Mode@CLedDevice@@QAEHXZ
    int Mode();

    /** Deletes the lamp. */
    virtual ~CLedDevice();
    /** Moves the animation on by a frame and sends color times brightness to the cabinet. */
    virtual void Send();
    /**
     * Sets the color.
     * @param red    0 to 255. A white lamp takes this one alone.
     * @param green  0 to 255.
     * @param blue   0 to 255.
     */
    virtual void SetColor(unsigned char red, unsigned char green, unsigned char blue);
    /**
     * Sets the mode and, for the modes 2 to 4, what is shown.
     *
     * Such an animation is a row of turns. Each fades from a start to an end and then rests. Without the first three
     * lists only the modes 0, 1, 5 and 6 can be set, others are ignored.
     * @param mode         0 to 6, see the table above.
     * @param turns        Length of each turn's fade in frames.
     * @param starts       Color at the start of each turn.
     * @param ends         Color at its end.
     * @param startLevels  Brightness at the start of each turn, 0 to 255.
     * @param endLevels    Brightness at its end.
     * @param waits        Rest after each turn in frames. NULL for none.
     * @param unused1      Not unused, despite its name: the frame of the turn to begin with. The game always passes 0.
     * @param unused2      Not unused either: the turn to begin with. The game always passes 0.
     */
    virtual void Animate(int mode, std::vector<unsigned>* turns, std::vector<LampColor>* starts, std::vector<LampColor>* ends,
                         LampColor* startLevels, LampColor* endLevels, std::vector<unsigned>* waits, int unused1, int unused2);

    int unknown04;                 ///< The mode. Read by Mode().
    unsigned char level;           ///< +08 Brightness, 0 to 255.
    int unknown0C;                 ///< Unknown. Nothing in the decompiled source uses it.
    LampColor colors;              ///< +10 The color: three numbers, or one for a white lamp.
    char unknown28[0x108];         ///< The rest of the lamp: what is sent, the wiring and the running animation. Not
                                   ///< used in the decompiled source.
    bool resting;                  ///< +130 Misleading: true when Send() is to run the animation. After a false it sets
                                   ///< this to true again.
};

/**
 * The 118 lamp groups of the cabinet: 41 in each of the two boosters and 36 around the screen.
 *
 * There is one, see Voice(). Earlier notes called it the announcer, but it makes no sound.
 *
 * Outside a song the screens start an animation, mostly Idle(). During a song a function that is not decompiled
 * (`0062CDD0`) calls FollowStage(), ShowNotes() and Beat() once per frame and then sends all lamps.
 *
 * Our program has no lamps. Its versions of all these functions are empty (`port/flow/cabinet.cpp`).
 */
class CabinetLights {
public:
    /** Makes the lamps (`0062CA90`). Ours makes an object without lamps. */
    CabinetLights();
    /** Switches the lamps off, see Drop(). */
    ~CabinetLights();
    /**
     * Fades every lamp from its present color to black, in 64 frames.
     *
     * The name is misleading. At the end of a song this is shown when the last note was a MISS, else PlayFail().
     * @callers CTuneGameManager::DrawHud(), CGameOverTask::Term()
     */
    void PlayClear();
    /**
     * Flashes every lamp white and fades it to black, in 96 frames.
     *
     * The name is misleading. This is shown when the last note of a song was hit, see PlayClear().
     * @callers CTuneGameManager::DrawHud()
     */
    void PlayFail();
    /**
     * Lets all lamps breathe in the theme color of `system.cfg`, down to a third and back, until something else comes.
     * @param tempo  Beats per minute: one breath per beat. 0 takes 4 seconds for a breath.
     * @callers CTitleTask::Init(), CNoticeTask::Init(), CNewsTask::Init(), CStartTask::Init(), CGameTask::Update(),
     *          CGameOverTask::Init()
     */
    void Idle(unsigned tempo);
    /** Does nothing. Called by CLoopLastTask::Draw() at the end of every frame. */
    void Nothing();
    /** Switches all lamps off. Called by CTuneGameManager::Run() after a song and by CTuneGameManager::Free(). */
    void AllOff();
    /**
     * Sets the mode of a lamp. Only the original's test menu does.
     * @param lamp  Lamp number, 0 to 117.
     * @param mode  0, 1, 5 or 6, see CLedDevice. Others are ignored.
     */
    void Animate(unsigned lamp, unsigned mode);
    /**
     * Sets color and brightness of a lamp. Only the original's test menu does.
     * @param lamp   Lamp number, 0 to 117.
     * @param red    0 to 255.
     * @param green  0 to 255.
     * @param blue   0 to 255.
     * @param level  Brightness, 0 to 255.
     */
    void Set(unsigned lamp, unsigned char red, unsigned char green, unsigned char blue, unsigned char level);
    /** Switches all lamps off at once and deletes them. */
    void Drop();
    /**
     * Prepares the lamps for a song: mode 5 for all, and the color of the chart's first background.
     * @callers CTuneGameManager::Run()
     */
    // EXTERN: GC471 0x0062c830
    void StartStage();
    /**
     * Tells the lamps where the song is.
     * @param newFrame  Frame of the song.
     * @callers CTuneGameManager::Run()
     */
    // EXTERN: GC471 0x00438390
    void SetFrame(int newFrame);
    /**
     * Moves the color to that of the chart's background within 60 frames.
     *
     * The mean of the background's four corners, made as bright as possible. A black background changes nothing.
     */
    void FollowStage();
    /**
     * Shows the notes that are being played on the lamps of the boosters, in the color of each note.
     *
     * A note appears when its booster begins it, and not when it was missed. Taps run outwards as a ring, slides
     * as an arrow, and notes that last have a pattern of their own. Everything else shows the background's color in
     * the beat. A big button is white while it is pressed.
     */
    void ShowNotes();
    /** Lets the 36 lamps around the screen pulse with the beat in the background's color. */
    void Beat();

private:
    /**
     * Gives one lamp the background's color, as bright as the beat says. Only in mode 5.
     * @param lamp  Lamp number, 0 to 117.
     * @callers Beat()
     */
    void Pulse(unsigned lamp);
    /**
     * The present color of the background.
     * @param[out] red    0 to 255.
     * @param[out] green  0 to 255.
     * @param[out] blue   0 to 255.
     * @callers ShowNotes()
     */
    void GetColor(unsigned char* red, unsigned char* green, unsigned char* blue);
    /**
     * The 8 lamps of a ring of one booster.
     * @param side      0 left, 1 right. Others give nothing.
     * @param ring      0 for the lamps around the button, up to 4 for the outermost.
     * @param[out] out  Emptied, then filled with lamp numbers, not colors.
     * @callers ShowNotes(), ShowPattern()
     */
    void RingLamps(unsigned side, unsigned ring, LampColor* out);
    /**
     * Shows the direction of a slide.
     *
     * The lamps around the button light up and fade, brightest on the side of the arrow. Next to it a wave starts and
     * runs around both sides of the booster to the opposite one.
     * @param judge   The player's judge.
     * @param side    Booster, 0 left or 1 right. Its note in #lanes and #notes is used.
     * @param time    Milliseconds since the note was begun.
     * @param color   Color of the note.
     * @param repeat  Starts over every 300 ms, for a slide hold.
     * @return Number of lamps set. 0 when it is over.
     * @callers ShowNotes()
     */
    int ShowArrow(class Judge* judge, unsigned side, float time, LampColor* color, bool repeat);
    /**
     * Shows a row of pictures again and again on the five rings of a booster.
     * @param side       0 left, 1 right.
     * @param time       Milliseconds since the note was begun.
     * @param unused     Not unused, despite its name: the number of pictures.
     * @param frameTime  How long each picture is shown, in ms.
     * @param color      Color of the note.
     * @param pattern    Brightness of 5 rings of 8 lamps for each picture. NULL shows nothing.
     * @callers ShowNotes()
     */
    void ShowPattern(unsigned side, float time, int unused, float frameTime, LampColor* color, const unsigned char* pattern);

public:
    bool ready;                    ///< +00 The lamps have been made. Always false in our program.
    int frame;                     ///< +04 Frame of the song.
    int backIndex;                 ///< +08 Index into StageData::backKeys of the background that is shown.
    int backFrames;                ///< +0C Frames since the background changed, up to 60.
    unsigned char red;             ///< +10 Color of the background, moving towards #backIndex.
    unsigned char green;           ///< +11 Its green.
    unsigned char blue;            ///< +12 Its blue.
    unsigned char pulse;           ///< +13 The beat: 255 on it, 0 half way to the next.
    std::vector<MarkKind> kinds;   ///< +14 Note shown on each booster, 0 left and 1 right. #MARK_NONE for none.
    std::vector<int> lanes;        ///< +2C Lane of that note.
    std::vector<int> notes;        ///< +44 Its index in the lane.
    std::vector<int> children;     ///< +5C Its child of a spin, else 0.
    std::vector<CLedDevice*> lamps;                           ///< +74 The lamps, numbered as in `announcer.cpp`. Owned.
};
/** The cabinet's lamps. The name is misleading, see CabinetLights. */
// EXTERN: GC471 0x00406ee0
CabinetLights* Voice();
