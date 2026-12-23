/**
 * @file
 * The DirectSound layer: sound data, streams from the disk and channels.
 *
 * CSoundManager (`voice.h`) decides what is played. It calls CDirectSoundManager here, which owns two lists:
 * - **Sounds**: the samples of a file, held in memory or read from the disk while they play. A sound is named by its
 *   number, -1 for none.
 * - **Channels**: one DirectSound buffer each, with a copy of a sound. A sound that may overlap itself is put into
 *   several channels. What each channel is for is in #SoundChannel.
 *
 * Volumes are parts of 1 and are multiplied, see ChannelState::Apply(). All of this runs in the main thread.
 *
 * Many functions that return `bool` always return false, because the original never sets the result. Nobody asks.
 */
#pragma once
#include "judge.h"
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <dsound.h>
#include <stdio.h>
#include <list>
#include <string>
#include <vector>

/**
 * A file that loads in the background.
 *
 * The same class as gw::GWResource, seen from the sound code. It belongs to the engine. Our program supplies its own
 * (`port/flow/files.cpp`). Made by MakeGameFile().
 */
class GameFile {
public:
    /** Lets go of the file. The last user's call deletes the object. The entry of gw::GWResource::Unknown(). */
    virtual void Release();
    /** Never called directly, see Release(). */
    virtual ~GameFile();
    /** Unknown here. The entry of gw::GWResource::Loaded(). Nothing in the sound code uses it. */
    virtual void Unknown08();
    /** Unknown here. The entry of gw::GWResource::Resource3(). Nothing in the sound code uses it. */
    virtual void Unknown0C();
    /** Unknown here. The entry of gw::GWResource::Resource4(). Nothing in the sound code uses it. */
    virtual void Unknown10();
    /** Unknown here. The entry of gw::GWResource::Resource5(). Nothing in the sound code uses it. */
    virtual void Unknown14();
    /** Unknown here. The entry of gw::GWResource::Resource6(). Nothing in the sound code uses it. */
    virtual void Unknown18();
    /** +1C Whether the reading is over: 1 also when it failed, see Error(). 0 while it runs. */
    virtual int Done();
    /** Unknown here. The entry of gw::GWResource::Resource8(). Nothing in the sound code uses it. */
    virtual void Unknown20();

    /** Starts reading, unless that has been done. */
    // EXTERN: GC471 0x00456b30
    void Load();
    /** Why there is no data: 0 for no error, 1 when it could not be read. All codes: gw::GWResource::Waiting(). */
    // EXTERN: GC471 0x00456cc0
    int Error();
    /** The file in memory. NULL before it is read. Valid until Release(). */
    // EXTERN: GC471 0x00456c30
    void* Data();
    /** Size of the file in bytes. */
    // EXTERN: GC471 0x00456c40
    unsigned Size();
    /** The path that MakeGameFile() was given. */
    // EXTERN: GC471 0x00456aa0
    const char* Name();
};
/**
 * Makes a file object. Nothing is read before GameFile::Load().
 *
 * The same function as OpenResource() for a plain file. The sound code never passes the last three.
 * @param path      Path of the file, such as `data/sound/SEList.csv`.
 * @param unknown1  The `folder` of OpenFile(). Always 0.
 * @param unknown2  The `name` of OpenFile(). Always 0.
 * @param unknown3  The `own` of OpenFile(). Always 0, so users of one path share the file.
 * @return The file. The caller releases it. Callers also check for NULL.
 * @callers CSoundManager::Setup(), CSoundManager::LoadMusic(), CSoundManager::LoadVoice()
 */
// EXTERN: GC471 0x00428d60
GameFile* MakeGameFile(const char* path, int unknown1 = 0, int unknown2 = 0, int unknown3 = 0);

/** A stretch of music during which the motors run. 8 bytes, a line of a `_VIB.csv`. */
struct VibrationRow {
    int unknown00[2];              ///< Begin and end in ms of the music, moved by JudgeConfig::vibrationStart
                                   ///< and JudgeConfig::vibrationEnd and not below 0.
};
/**
 * Runs the cabinet's vibration motors along with a piece of music, from its `_VIB.csv`. 28 bytes.
 *
 * Made by CSoundManager::MusicLoading() if the music has such a file. Our program has no motors: its versions of the
 * functions do nothing (`port/flow/cabinet.cpp`).
 */
class Vibration {
public:
    /** Makes an empty list. */
    // EXTERN: GC471 0x0065a8c0
    Vibration();
    /** Stops the motors. */
    // EXTERN: GC471 0x0065a860
    ~Vibration();
    /**
     * Reads the lines `begin,end` of a file into #rows. Drops a line whose end is not after its begin.
     * @param data  The file, plain text with times in ms.
     * @param size  Its size in bytes.
     * @callers CSoundManager::MusicLoading()
     */
    // EXTERN: GC471 0x0065a8f0
    void Read(const void* data, unsigned size);
    /**
     * Switches the motors on or off for the present place in the music.
     *
     * The original keeps them off unless HasHeadphones() says yes.
     * @param frame  Place in the music, in frames of 1/60 second.
     * @return 1 inside one of the #rows, else 0. Always 0 in our program. Nobody looks at it.
     * @callers CSoundManager::UpdateMusic()
     */
    // EXTERN: GC471 0x0065a730
    int Update(int frame);

    int unknown00;                 ///< Index into #rows of the stretch that Update() looked at last.
    std::vector<VibrationRow> rows;                    ///< +04 The stretches, in the order of the file.
};
/** Switches the vibration motors off. Does nothing in our program. */
// EXTERN: GC471 0x00633410
void StopVibration();
/** The game's window. DirectSound wants to know it. */
// EXTERN: GC471 0x00453110
HWND GameWindow();

/**
 * Plays a file from the disk through a buffer of 3 seconds. 88 bytes.
 *
 * The buffer runs in a circle. Every 11 frames Update() replaces what has been played by the next part of the file.
 * In the decompiled source only song previews are streamed, see CStageBgmTask. The music of a song that is played is
 * held in memory.
 */
class SoundStream {
public:
    /** Makes a stream without file and buffer. */
    SoundStream();
    /** Closes the file. */
    ~SoundStream();
    /** Closes the file, if one is open. */
    void Close() throw();
    /**
     * Takes a new, empty buffer and starts over. The file is not wound back.
     * @param newBuffer  The channel's buffer. Not owned.
     * @param unused     Its format. Only NULL makes a difference: nothing happens then.
     * @return False when a parameter is NULL or DirectSound does not tell the size.
     * @callers CDirectSoundManager::SetSound()
     */
    bool Attach(IDirectSoundBuffer* newBuffer, void* unused);
    /**
     * Moves the next part of the file into the buffer. The first call after Attach() or Seek() fills all of it.
     *
     * When the file is over, silence follows until the rest has been played. Then the buffer is stopped, or the file
     * begins again if #loop is set.
     * @return True when something was copied.
     * @callers Update(), Seek(), CDirectSoundManager::Copy()
     * @quirk Reads up to the end of the file, not to the end of its samples (#total). What a file has after its
     *        samples is played as noise.
     */
    bool Fill();
    /** Counts frames and calls Fill() in every 11th while it plays. Called by CDirectSoundManager::Update(). */
    void Update();
    /**
     * Goes to another place in the file and fills the buffer from there.
     * @param position  Bytes from the first sample.
     * @return False when nothing could be read, and always while it plays: then nothing happens.
     * @callers CDirectSoundManager::Seek()
     */
    bool Seek(unsigned position);
    /** How far it has played, in bytes from the first sample. Starts again at 0 with each round of a loop. */
    unsigned Position();
    /** Whether the buffer is running. */
    bool Playing();
    /**
     * The way from one place in the buffer to another, forward and around its end.
     * @param to    Place in bytes.
     * @param from  Place in bytes.
     * @return Bytes. 0 for the same place.
     * @callers Position(), Fill()
     */
    unsigned Distance(unsigned to, unsigned from);

    int wait;                      ///< +00 Frames since the last fill.
    bool loop;                     ///< +04 Start again at the end. Set by CDirectSoundManager::Play().
    FILE* file;                    ///< +08 The open file. Owned. NULL for none.
    fpos_t start;                  ///< +10 Place of the first sample in the file.
    unsigned total;                ///< +18 Bytes of samples. Nothing reads it.
    unsigned played;               ///< +1C Bytes played up to #lastPlay. Before the first fill, where to begin.
    unsigned lastPlay;             ///< +20 Place in the buffer that was playing at the last fill, in bytes.
    unsigned left;                 ///< +24 Bytes still to play after the end of the file was read. 0 before that.
    unsigned size;                 ///< +28 Size of the buffer in bytes.
    unsigned unknown2C;            ///< Unknown. Set to 0 and never used.
    unsigned write;                ///< +30 Place in the buffer where the next part goes, in bytes.
    bool filled;                   ///< +34 The buffer has content that is to be continued.
    std::vector<char> block;       ///< +38 Room for reading, as large as the buffer.
    IDirectSoundBuffer* buffer;    ///< +50 The channel's buffer. Not owned.
};

/**
 * A sound: its format and either its samples or the stream that reads them. 96 bytes.
 *
 * Owned by CDirectSoundManager::sounds. After Drop() it stays there and is used for the next sound.
 */
struct SoundData {
    /** Makes an empty, unused sound. */
    SoundData();
    /** Deletes the stream. */
    ~SoundData();
    /** Deletes the stream and marks the sound as unused. The samples' memory is kept for the next sound. */
    void Drop() throw();

    bool used;                     ///< +00 Holds a sound. Else CDirectSoundManager::FreeSound() may give it away.
    DSBUFFERDESC layout;           ///< +04 How DirectSound shall make a buffer for it. Points to #format. The size is
                                   ///< that of the samples, or 3 seconds for a stream.
    std::vector<unsigned char> format;                        ///< +28 A WAVEFORMATEX, or the extensible one for more
                                                              ///< than two channels.
    std::vector<unsigned char> samples;                       ///< +40 The samples. May be longer than the sound: its
                                                              ///< size is in #layout. Not used by a stream.
    bool streamed;                 ///< +58 Played from the disk.
    SoundStream* stream;           ///< +5C The stream, else NULL. Owned.
};

/** A channel: the buffer it plays and its volumes. 20 bytes. */
struct ChannelState {
    /** Makes a channel without a sound, at full volume. */
    ChannelState() throw();
    /** Releases the buffer. */
    ~ChannelState();
    /** Releases the buffer, which also stops it, and forgets the sound. Keeps the volumes. */
    void Release();
    /**
     * Gives the buffer its volume: #volume, #own and #fade multiplied.
     *
     * Half of 1 becomes -10 decibels, which sounds about half as loud.
     * @return Always false.
     * @callers CDirectSoundManager::SetFade(), CDirectSoundManager::SetVolumes(), CDirectSoundManager::SetOwnVolume(),
     *          CDirectSoundManager::SetVolume()
     */
    bool Apply();

    IDirectSoundBuffer* buffer;    ///< The DirectSound buffer. Owned. NULL without a sound.
    int sound;                     ///< +04 Number of the sound, -1 for none.
    float volume;                  ///< +08 Volume of the kind of sound times the master volume, 0 to 1.
    float own;                     ///< +0C Volume of this sound or stem, 0 to 1. 0 mutes a stem.
    float fade;                    ///< +10 Volume of a running fade, 0 to 1.
};

/**
 * The sound device with its sounds and channels. 92 bytes. There is one, see SoundDevice().
 *
 * Functions about a channel do nothing and return the empty value when the device is not ready or the channel has no
 * sound.
 */
class CDirectSoundManager {
public:
    /** Makes an object without a device, see Create(). */
    CDirectSoundManager();
    /** Releases everything, at the end of the program. */
    virtual ~CDirectSoundManager();
    /**
     * Opens the sound device and has it mix at 44100 Hz, 16 bit, stereo.
     * @param window  The game's window.
     * @return True when the device is open, also from an earlier call.
     * @callers CSoundManager::Setup()
     */
    bool Create(HWND window);
    /** Deletes all channels and sounds and closes the device. */
    void Release();
    /**
     * Makes room for channels. They stay empty until SetSound().
     * @param count  Number of channels. Fewer than there are changes nothing.
     * @callers CSoundManager::Setup()
     */
    void MakeChannels(unsigned count);
    /** Refills the streams that are playing and forgets those that have ended. Called by CSoundManager::Update(). */
    void Update();
    /** Whether the device is open. */
    bool Ready();

    /**
     * Copies a sound out of a RIFF WAVE file in memory. Only plain PCM is accepted.
     * @param data     The file.
     * @param size     Its size in bytes.
     * @param reserve  Bytes of memory to set aside for the samples, so that a longer sound later needs no new memory.
     *                 -1 takes only what is needed.
     * @return Number of the sound, or -1 when the file is not such a sound.
     * @callers TakeSound()
     * @quirk Does not skip the filling byte that follows a part of odd length in such files, and then usually
     *        finds nothing after it. AddStream() is the same.
     */
    int AddSound(const char* data, unsigned size, int reserve);
    /**
     * Opens a RIFF WAVE file that will be played from the disk.
     * @param path  Path of the file.
     * @return Number of the sound, or -1 when the file is missing or not such a sound.
     * @callers CSoundManager::LoadMusic()
     * @quirk A file that is not RIFF WAVE at all stays open for ever.
     */
    int AddStream(const std::string& path);
    /**
     * Marks a sound as unused and closes its stream. Its channels are not touched, so callers drop those first.
     * @param sound  Number of the sound. -1 is ignored.
     * @return Always false.
     * @callers CSoundManager::DropMusic(), CSoundManager::DropVoice()
     */
    bool DropSound(int sound);
    /**
     * Deletes a sound with its memory.
     * @param sound  Number of the sound. -1 is ignored.
     * @return Always false.
     * @callers Release()
     */
    bool DeleteSound(int sound);

    /**
     * Puts a sound into a channel: makes a new buffer and copies the sound. What the channel played before ends.
     *
     * The buffer is not made with DSBCAPS_GLOBALFOCUS, so Windows silences it while another window is in front.
     * @param channel  Channel number. Missing channels are added.
     * @param sound    Number of the sound.
     * @return False when there is no such sound or DirectSound refuses.
     * @callers CSoundManager::StartSound(), CSoundManager::LoadTapSounds(), CSoundManager::MusicLoading(),
     *          CSoundManager::VoiceLoading()
     */
    bool SetSound(unsigned channel, int sound);
    /**
     * The sound in a channel.
     * @param channel  Channel number.
     * @return Number of the sound, -1 for none.
     * @callers CSoundManager::IsNamePlaying(), CSoundManager::SetMasterVolume(), CSoundManager::SetVolume()
     */
    int SoundOf(unsigned channel);
    /**
     * Stops and deletes a channel. SetSound() makes it again.
     * @param channel  Channel number.
     * @return Always false.
     * @callers CSoundManager::StopTapSounds(), CSoundManager::DropVoice(), CSoundManager::DropMusic(), Release()
     */
    bool DropChannel(unsigned channel);
    /**
     * Fills a channel's buffer again if Windows has taken its memory away.
     * @param channel  Channel number.
     * @return True when the buffer is in order now, or was.
     * @callers Usable()
     */
    bool Restore(unsigned channel);
    /**
     * Whether a channel can play. Restores a lost buffer first.
     * @param channel  Channel number.
     * @return False without a buffer or when it could not be restored.
     * @callers Play(), CSoundManager::StopTapSounds(), CSoundManager::SeekMusic()
     */
    bool Usable(unsigned channel);
    /**
     * Starts a channel.
     * @param channel  Channel number.
     * @param loop     Plays again and again.
     * @param rewind   Starts from the beginning. False goes on where the buffer stands.
     * @param stream   The sound is streamed and has to be refilled by Update(). Must not be true for another sound.
     * @return True when it plays.
     * @callers CSoundManager::StartSound(), CSoundManager::StartMusic(), CSoundManager::StartVoice(),
     *          CSoundManager::Play(), CSoundManager::PlayFreeTap()
     */
    bool Play(unsigned channel, bool loop, bool rewind, bool stream);
    /**
     * Stops a channel at once. It keeps its place and its sound.
     * @param channel  Channel number.
     * @return False only when DirectSound refuses.
     * @callers SoundFade::Update(), CSoundManager::Fade()
     */
    bool Stop(unsigned channel);
    /**
     * Whether a channel is playing.
     * @param channel  Channel number.
     * @return True while it plays, also when it is muted.
     * @callers CSoundManager::IsPlaying(), CSoundManager::UpdateMusic(), CSoundManager::Fade(), SoundFade::Update(),
     *          SoundEndCall::Update()
     */
    bool IsPlaying(unsigned channel);
    /**
     * How far a channel has played, from the play cursor of DirectSound.
     * @param channel    Channel number.
     * @param[out] time  Milliseconds from the start of the sound. Left alone when the result is false.
     * @return False without a sound. True also for one that has been stopped.
     * @callers CSoundManager::Position()
     */
    bool Position(unsigned channel, int* time);
    /**
     * Moves a channel to another place in its sound.
     * @param channel  Channel number.
     * @param time     Milliseconds from the start of the sound.
     * @return False when that is not possible, which is always so for a stream that is playing.
     * @callers CSoundManager::SeekMusic(), CSoundManager::StartSound()
     */
    bool Seek(unsigned channel, int time);
    /**
     * The volume of a channel's fade.
     * @param channel  Channel number.
     * @return 0 to 1. 0 without a sound.
     * @callers SoundFade::SoundFade()
     */
    float Fade(unsigned channel);
    /**
     * Sets the volume of a channel's fade.
     * @param channel  Channel number.
     * @param fade     0 to 1.
     * @return Always false.
     * @callers SoundFade::Update(), CSoundManager::Fade(), CSoundManager::Play(), CSoundManager::PlayFreeTap()
     */
    bool SetFade(unsigned channel, float fade);
    /**
     * Sets two of a channel's volumes, see ChannelState.
     * @param channel  Channel number.
     * @param volume   Volume of the kind of sound times the master volume, 0 to 1.
     * @param own      Volume of the sound itself, 0 to 1.
     * @return Always false.
     * @callers The functions of CSoundManager that start or drop a sound
     */
    bool SetVolumes(unsigned channel, float volume, float own);
    /**
     * Sets only the volume of the sound itself. This is how the hit audio is muted.
     * @param channel  Channel number.
     * @param own      0 to 1.
     * @return Always false.
     * @callers CSoundManager::SetLaneVolume()
     */
    bool SetOwnVolume(unsigned channel, float own);
    /**
     * Sets only the volume of the kind of sound.
     * @param channel  Channel number.
     * @param volume   Volume of the kind of sound times the master volume, 0 to 1.
     * @return Always false.
     * @callers CSoundManager::SetVolume(), CSoundManager::SetMasterVolume()
     */
    bool SetVolume(unsigned channel, float volume);

private:
    /**
     * Takes over the format of a file.
     * @param[in,out] sound  The sound. SoundData::format and SoundData::layout are set.
     * @param data           The part "fmt " of the file.
     * @param size           Its size in bytes. More than 18 are cut off.
     * @return True for plain PCM, the only format that is accepted.
     * @callers AddSound(), AddStream()
     */
    bool SetFormat(SoundData* sound, const void* data, unsigned size);
    /**
     * Copies a sound into the buffer of a channel and notes its number there. A stream gets its first 3 seconds.
     * @param channel  Channel number. Must have a buffer.
     * @param sound    Number of the sound.
     * @return True when something was copied.
     * @callers SetSound(), Restore()
     */
    bool Copy(unsigned channel, int sound);
    /**
     * Finds a place for a new sound: the first that is not used, else a new one at the end.
     *
     * The caller has to set SoundData::used, or the place is given away again.
     * @param[out] sound  Number of the sound.
     * @return The place. NULL when the device is not open.
     * @callers AddSound(), AddStream()
     */
    SoundData* FreeSound(int* sound);

public:
    IDirectSound8* device;         ///< +04 The DirectSound device, NULL before Create().
    IDirectSoundBuffer* primary;   ///< +08 The buffer everything is mixed into. Only its format is set.
    std::vector<ChannelState*> channels;                      ///< +0C By channel number. NULL for an empty one. Owned.
    std::vector<SoundData*> sounds;                           ///< +24 By number of the sound. Owned.
    std::list<unsigned> streams;   ///< +3C Channels that play a stream, for Update().
    bool ready;                    ///< +58 The device is open.
};
/** The one sound device. Made at the first call. */
CDirectSoundManager* SoundDevice();
