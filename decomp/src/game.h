/**
 * @file
 * The current game: its kind, its choices, its results, and all settings that every screen can ask for.
 *
 * There is one CGameData, see Options(). It holds everything of this file. Where the settings come from:
 *
 * | Where | Type | Shortcut | Set by |
 * |---|---|---|---|
 * | `data/system.cfg` | JudgeConfig | Config() | Developers: window, timing, windows of the notes, version |
 * | `data/expconfig.cfg` | ExpConfig | Exp() | Developers: switches for trade shows and location tests |
 * | `data/debug.cfg` | TestConfig | Test() | Developers: tests and debug displays |
 * | `data/score.cfg` | DisplayConfig | Display() | Developers: how the other players look in a game against others |
 * | Battery memory | ScoreRule | Rule() | The operator, in the cabinet's test menu |
 * | Files from the server | EventInfo, Campaign, NavigatorTargets | Event(), Offers(), Targets() | Taito |
 *
 * The four files are read once at the start. Every setting must be in its file: for a missing one the original asks a
 * value that is not there and crashes. Our program reads 0 instead, see CVar::Integer(). The text of a field gives the
 * name of the setting in the file in backticks. The Japanese comments in the files are worked in.
 *
 * All names are working names except CBackupData, CPlayerData and CGameData. Sizes and `+offsets` are the original
 * 32-bit layout.
 *
 * @quirk The original has a trap for cabinets that run with developers' settings. Its main step (`00638EC0`) checks
 *        seven of them in every frame: `ShowVersion`, `DebugVar`, `ForceExtraListNum`, `ForceNewListNum`,
 *        `ForceEnabledCustomize`, `ForceEnabledDifficulty` and `DoNotDisplayTelop`. If one is not 0, it draws a small
 *        sign in changing colors into the top left corner. From time to time, by chance (IsUnlucky()), it also reports
 *        an error of the cabinet that does not exist. Our program does not have this.
 */
#pragma once
#include <vector>
#include "vector.h"
#include "catalog.h"
#include "session.h"

/**
 * The settings of `data/system.cfg`. 248 bytes, see Config().
 *
 * The working name comes from the judge, which was decompiled first. Display and program settings are here too. Our
 * program has a window of its own (`port/flow`) and does not use the first eight.
 */
struct JudgeConfig {
    /** Leaves everything unset. Load() fills it in. */
    // EXTERN: GC471 0x0040b800 ??0JudgeConfig@@QAE@XZ
    JudgeConfig() throw() {}
    /**
     * Reads `data/system.cfg`.
     *
     * Three settings can also be given on the command line, which wins over the file: `-window_mode`, `-debug_mode` and
     * `-show_version`, each followed by a number.
     */
    void Load();
    /**
     * The game's version as one number, 47100 for 4.71.00.
     * @return 10000 times #version, plus 100 times #revision, plus #subVersion.
     * @callers CNesysCommTask::SaveChoices(), and the start screen when it checks, makes or renews a card
     */
    int VersionNumber();

    int windowMode;                ///< +00 `WindowMode`: 0 full screen, 1 window.
    int windowWidth;               ///< +04 `WindowSize`, first number: width in pixels.
    int windowHeight;              ///< +08 `WindowSize`, second number: height in pixels.
    int windowResize;              ///< +0C `WindowResize`: 1 lets the window change its size.
    int showCursor;                ///< +10 `MouseCorsorDisp`: 1 shows the mouse pointer.
    int checkDevice;               ///< +14 `CheckDeviceLost`: 1 keeps textures in managed memory, so that they survive
                                   ///< a lost Direct3D device. 0 uses the default memory.
    int intervalMode;              ///< +18 `IntervalMode`: 0 waits for 60 frames per second, 1 does not wait.
    int samples;                   ///< +1C `MultiSampleType`: samples per pixel for smooth edges, 0 for none, up to 16.
    int debugMode;                 ///< +20 `DebugMode`: 1 was to begin with a debug menu. Nothing reads it, not even in
                                   ///< the original.
    int showVersion;               ///< +24 `ShowVersion`: 1 was to unlock everything. The decompiled source does not
                                   ///< read it. In the original it only sets off the trap described in `game.h`.
    int inputDelay;                ///< +28 `JudgTimeOffset`: ms added to the song's time before a press is judged.
                                   ///< Above 0 the judge's clock runs ahead of the song's. See Judge::offset.
    int musicDelay;                ///< +2C `GameTimeOffset`: song's clock minus the music's position, in ms. It is -24,
                                   ///< so the music runs 24 ms ahead of the clock. See CTuneGameManager::SyncMusic().
    unsigned greatFloor;           ///< +30 `GreatMinTime`: least half width of the GREAT window, in ms. See
                                   ///< Judge::SetGreatFloor().
    int musicDrift;                ///< +34 `SkipMargin`: when clock and music are more ms apart than this, the music
                                   ///< jumps to the right place.
    int musicDriftDebug;           ///< +38 `SkipMarginDebug`: the same for the developers' build. Nothing reads it
                                   ///< here.
    int musicSyncFrames;           ///< +3C `SkipInterval`: the music is also set anew every so many frames, even if it
                                   ///< has not drifted. 0 or less turns that off.
    int hideSettled;               ///< +40 `MissMarkOverride`: 1 shows no MISS at a note once a later note of its lane
                                   ///< has been hit.
    int spreadPlayers;             ///< +44 `ChangePlayerPosition`: not 0 moves the players apart along the path by
                                   ///< their scores, up to 666 ms ahead of or behind the own one. 0 draws all at one
                                   ///< place.
    int smoothProps;               ///< +48 `LineAntiarias`: 0 draws the lines of the scenery's models without
                                   ///< smoothing.
    int leverChatter;              ///< +4C `LeverChatteringTime`: ms for which the opposite directions are ignored
                                   ///< after a stick pointed somewhere. Only in menus, see CBooster::Update().
    float missZoneBeats;           ///< +50 `MarkMissTime`: beats before a note from where on a press is a MISS, see
                                   ///< Note::earlyStart. Above 0 it replaces #earlyStart and the chart's own.
    int freeTapDelay;              ///< +54 `FreeTapDisableTimeAfterMark`: ms after a judgement for which free taps are
                                   ///< silent.
    int freeTapAfterMiss;          ///< +58 `FreeTapDisableAfterMissMark`: 1 keeps them silent after a MISS too. The
                                   ///< working name sounds like the opposite.
    int scratchSafe;               ///< +5C `ScratchEnableTime`: longest gap between two inputs of a scratch, in ms.
    int beatSafe;                  ///< +60 `BeatEnableTime`: longest gap between two inputs of a beat note, in ms.
    int holdSafeFrames;            ///< +64 `HoldSafeFrame`: frames for which the button of a hold may be up. 0 for
                                   ///< none.
    int slideHoldSafeFrames;       ///< +68 `SlideHoldSafeFrame`: the same for the stick of a slide hold.
    float tickStart;               ///< +6C `LongshotJudgetimeOffsetRate`: when the ticks of a sustained note begin to
                                   ///< count: this part of its early window after the note's time. See
                                   ///< ScoreState::Advance().
    int vibrationStart;            ///< +70 `VibStartOfs`: ms added to the start of each vibration. Only the original's
                                   ///< motor code (`0065A8F0`) reads it, which our program does not have.
    int vibrationEnd;              ///< +74 `VibEndOfs`: the same for its end.
    int themeColor[3];             ///< +78 `ThemeColor`: red, green, blue, 0 to 255. Nothing reads it, not even in the
                                   ///< original.
    int themeLight[3];             ///< +84 `ThemeLEDColor`: the same for the cabinet's lamps. Only the original's lamp
                                   ///< code (`0062CA90`) reads it, which our program does not have.
    int fadeColor[3];              ///< +90 `BGColor`: background color, red, green, blue, 0 to 255. Songs also fade in
                                   ///< from it.
    int earlyStart[4];             ///< +9C `MissTimingOverride`: ms from Note::earlyStart to the note, by difficulty. 0
                                   ///< uses the chart's own. Without effect while #missZoneBeats is above 0.
    int early[4];                  ///< +AC `UnmuteTimingOverride`: ms from Note::early to the note, by difficulty. 0
                                   ///< uses the chart's own.
    int late[4];                   ///< +BC `LimitTimingOverride`: ms from the note to Note::late, by difficulty. 0 uses
                                   ///< the chart's own. Not for sustained notes.
    int lateEnd[4];                ///< +CC `MuteTimingOverride`: ms from the note, or its end, to Note::lateEnd, by
                                   ///< difficulty. 0 uses the chart's own.
    int slideExtra;                ///< +DC `SlideOffsetTimingOverride`: ms by which the window of a slide is wider on
                                   ///< each side. 0 for a fifth of a beat.
    int version;                   ///< +E0 `GameVersion`: the 4 of 4.71.00.
    int revision;                  ///< +E4 `GameRevision`: the 71 of 4.71.00.
    int subVersion;                ///< +E8 `GameSubVersion`: the last number of 4.71.00.
    int baseVersion;               ///< +EC `BaseGameVersion`: with the next two the oldest version whose cards and
                                   ///< event files need no special treatment. The start screen lets the player of an
                                   ///< older card change the name, and EventInfo::Load() ignores older files.
    int baseRevision;              ///< +F0 `BaseGameRevision`, see #baseVersion.
    int baseSubVersion;            ///< +F4 `BaseGameSubVersion`, see #baseVersion.
};

/**
 * The settings of `data/expconfig.cfg`: switches for trade shows and location tests. 412 bytes, see Exp().
 *
 * Every `bool` is false for 0 in the file, which is the normal game. The switches +02 to +13 leave out parts of what
 * is saved to the card. Only the original's saving request reads them, `CNesysCommTask::ProcessSavePlayerData`, which
 * our program does not have.
 *
 * @quirk Many settings that the file explains are read by nobody, not even in the original: #logStages, #skipRewards,
 *        #difficultyThreshold, #forceExtraNew and all lists from #avatarList to #newList except #demoSongs.
 *        #forceCustomize, #forceDifficulty and #noTelop only set off the trap described in `game.h`.
 */
struct ExpConfig {
    /** Makes empty lists. Everything else is unset until Load(). */
    ExpConfig();
    /** Frees the lists. */
    ~ExpConfig();
    /**
     * Reads `data/expconfig.cfg`.
     *
     * Some values are corrected. If every screen of the attract loop is switched off, the title is switched on again.
     * An empty #demoSongs gets song 1. For avatars, titles, navigators, items, skins and tap sounds a count of 0
     * becomes one entry, id 0. Their count -1 stands for "all" and leaves the list empty.
     */
    void Load();

    bool logStages;                ///< +00 `OutputStageInputData`: was to write the input of each song to a file.
                                   ///< Nothing reads it.
    bool noNetwork;                ///< +01 `ForceDisabledNesys`: always offline. Only the original's
                                   ///< NetworkManager::IsOnline() reads it.
    bool noCardSave;               ///< +02 `DoNotSaveCardData`: saves nothing. Cards can still be read, made and
                                   ///< renewed.
    bool noCardTable;              ///< +03 `DoNotSaveCardTable`: leaves out the card itself.
    bool noDetailPlayer;           ///< +04 `DoNotSaveCardDetailTable_Player`: leaves out rows about the player.
    bool noDetailRequirements;     ///< +05 `DoNotSaveCardDetailTable_Requirements`: leaves out rows about requirements.
    bool noDetailEvent;            ///< +06 `DoNotSaveCardDetailTable_Event`: leaves out rows about events.
    bool noDetailMusic;            ///< +07 `DoNotSaveCardDetailTable_Music`: leaves out rows per song.
    bool noDetailCharts;           ///< +08 `DoNotSaveCardDetailTable_MusicDifficulty`: leaves out rows per song and
                                   ///< difficulty.
    bool noCardExtra;              ///< +09 `DoNotSaveCardBDataTable`: leaves out the block of small values, CardExtra.
    bool noAvatars;                ///< +0A `DoNotSaveAvatarTable`: leaves out owned avatars.
    bool noItems;                  ///< +0B `DoNotSaveItemTable`: leaves out owned items.
    bool noSkins;                  ///< +0C `DoNotSaveSkinTable`: leaves out owned skins.
    bool noTitles;                 ///< +0D `DoNotSaveTitleTable`: leaves out owned player titles.
    bool noSounds;                 ///< +0E `DoNotSaveSoundEffectTable`: leaves out owned tap sounds.
    bool noNavigators;             ///< +0F `DoNotSaveNavigatorTable`: leaves out owned navigators.
    bool noEventRewards;           ///< +10 `DoNotSaveEventRewardTable`: leaves out rewards of events.
    bool noCoins;                  ///< +11 `DoNotSaveGrooveCoinTable`: leaves out the player's coins.
    bool noRegions;                ///< +12 `DoNotSaveCondTable`: leaves out a table that the original calls "cond".
    bool noUnlockKeys;             ///< +13 `DoNotSaveUnlockKeyNumTable`: leaves out the unlock keys.
    bool noTelop;                  ///< +14 `DoNotDisplayTelop`: was to hide the text that runs across the top. It does
                                   ///< not.
    bool noSignature;              ///< +15 `DoNotDisplaySignature`: no logos in the attract loop, except the first
                                   ///< time.
    bool noNews;                   ///< +16 `DoNotDisplayNews`: no news pictures in the attract loop.
    bool noTitle;                  ///< +17 `DoNotDisplayTitle`: no title in the attract loop, except the first time.
    bool noHitChart;               ///< +18 `DoNotDisplayHitChart`: no list of popular songs in the attract loop.
    bool noDemo;                   ///< +19 `DoNotDisplayDemo`: no demo play in the attract loop.
    bool noRanking;                ///< +1A `DoNotDisplayRanking`: no ranking in the attract loop.
    bool noFolderJacket;           ///< +1B `DoNotDisplayFolderJacket`: no pictures on the folders of the song list.
    bool noRecommendFolder;        ///< +1C `DoNotDisplayRecommendFolder`: no folder of songs for beginners.
    bool noRecommendIcon;          ///< +1D `DoNotDisplayRecommendIcon`: no marks on songs for beginners, nor on songs
                                   ///< with a chart of level 15.
    bool noSpecialGame;            ///< +1E `DoNotSelectSpecialGame`: no games with linked cabinets and no events. Hides
                                   ///< the news about them too.
    bool noTutorial;               ///< +1F `DoNotSelectTutorial`: no tutorial.
    bool forceCustomize;           ///< +20 `ForceEnabledCustomize`: was to let guests customize. It does not.
    bool forceDifficulty;          ///< +21 `ForceEnabledDifficulty`: was to let guests use all song settings. It does
                                   ///< not.
    bool skipRewards;              ///< +22 `ForceSkipReward`: was to leave out the reward screen. Nothing reads it.
    int difficultyThreshold;       ///< +24 `DifficultyNumValidThreshold`: was the highest open level. Nothing reads it.
    int demoSongCount;             ///< +28 `DemoPlayStageListNum`: entries of #demoSongs, at least 1.
    std::vector<int> demoSongs;    ///< `DemoPlayStageList`: song ids for the demo in the attract loop, played in turn.
    int avatarCount;               ///< +44 `AvatarListNum`: entries of #avatarList, -1 for all avatars.
    std::vector<int> avatarList;   ///< `AvatarList`: was what a new player has, ids. Nothing reads it.
    int titleCount;                ///< +60 `TitleListNum`: entries of #titleList, -1 for all player titles.
    std::vector<int> titleList;    ///< `TitleList`: the same for player titles. Nothing reads it.
    int navigatorCount;            ///< +7C `NavigatorListNum`: entries of #navigatorList, -1 for all navigators.
    std::vector<int> navigatorList;                    ///< `NavigatorList`: the same for navigators. Nothing reads it.
    int itemCount;                 ///< +98 `ItemListNum`: entries of #itemList, -1 for all items.
    std::vector<int> itemList;     ///< `ItemList`: the same for items. Nothing reads it.
    int skinCount;                 ///< +B4 `SkinListNum`: entries of #skinList, -1 for all skins.
    std::vector<int> skinList;     ///< `SkinList`: the same for skins. Nothing reads it.
    int soundCount;                ///< +D0 `SeListNum`: entries of #soundList, -1 for all tap sounds.
    std::vector<int> soundList;    ///< `SeList`: the same for tap sounds. Nothing reads it.
    int forceExtraNew;             ///< +EC `ForceExtraNewControl`: was where Extra charts and the mark NEW come from: 0
                                   ///< the server, 1 the two lists below, 2 both. Nothing reads it.
    int extraCount;                ///< +F0 `ForceExtraListNum`: entries of #extraList, -1 for all songs. Its only
                                   ///< effect is the trap described in `game.h`.
    std::vector<int> extraList;    ///< `ForceExtraList`: was the songs whose Extra chart is open, ids. Nothing reads
                                   ///< it.
    int newCount;                  ///< +10C `ForceNewListNum`: entries of #newList. Its only effect is the same trap.
    std::vector<int> newList;      ///< `ForceNewList`: was the songs marked as new, ids. Nothing reads it.
    int contestCount1;             ///< +128 `TenkaichiStageListNum1`: entries of #contestSongs1, 0 or more.
    std::vector<int> contestSongs1;                    ///< `TenkaichiStageList1`: songs of the first contest "Tenkaichi
                                                       ///< Challenger", ids. Playing one can earn a player title, see
                                                       ///< `reward.cpp`.
    int contestCount2;             ///< +144 `TenkaichiStageListNum2`: entries of #contestSongs2.
    std::vector<int> contestSongs2;                    ///< `TenkaichiStageList2`: the same for the second contest.
    int contestCount3;             ///< +160 `TenkaichiStageListNum3`: entries of #contestSongs3.
    std::vector<int> contestSongs3;                    ///< `TenkaichiStageList3`: the same for the third contest.
    int bonusCount;                ///< +17C `NewEntryBonusNum_stg`: entries of #bonusSongs.
    std::vector<int> bonusSongs;   ///< `NewEntryBonusList_stg`: songs given to a new card at the first visit, ids.
    int bonusCoins;                ///< +198 `NewEntryBonusGC`: coins given to a new card at the first visit. 0 for
                                   ///< none.
};

/** The settings of `data/debug.cfg`: tests and debug displays. 128 bytes, see Test(). */
struct TestConfig {
    /** Leaves everything unset. Load() fills it in. */
    // EXTERN: GC471 0x0040b800 ??0TestConfig@@QAE@XZ
    TestConfig() throw() {}
    /** Reads `data/debug.cfg`. */
    void Load();
    int showMemory;                ///< +00 `DebugMemory`: not 0 writes the memory in use to the log when the customize
                                   ///< screen begins.
    int unknown04;                 ///< `DebugLogFile`: was to write a log file. Nothing reads it.
    int unknown08;                 ///< `DebugProfiler`: 0 off, 1 the build for the halls, 2 the developers' build. Not
                                   ///< 0 lets the original send a service log of every song, see Logger().
    int unknown0C;                 ///< `DebugDrawScore`: 1 was to show scoring numbers. ScoreState::ScoreState() stores
                                   ///< it in a variable that nothing reads.
    int showJudge;                 ///< +10 `DebugDrawMarkTime`: not 0 shows the judge's times. The display is left out
                                   ///< of our source, see Judge::Update().
    char unknown14[0x48];          ///< Three settings that nothing reads: `DebugDrawLed` at +14 and `DebugJudg` at +18,
                                   ///< both numbers, and `DebugCardID` from +1C, the number of a card to pretend, as
                                   ///< text.
    int hideHud;                   ///< +5C `NotRenderHud`: not 0 draws no score, gauge and so on during a song.
    int hideBurst;                 ///< +60 `NotRenderFeverEffect`: not 0 leaves out the cloud of sparks around the
                                   ///< avatar, see CTuneGameManager::DrawBurst().
    int noMissZone;                ///< +64 `DeleteMarkMissTime`: 1 moves Note::earlyStart of a sustained note to
                                   ///< Note::early, so that no press is too early for it. The file says that the iOS
                                   ///< game does the same.
    int missOnWrongFlick;          ///< +68 `SetMissFlickDiffDirection`: 1 makes a slide in a wrong direction a MISS.
    int agingMode;                 ///< +6C `AgingMode`: 1 lets the original press buttons at random, see
                                   ///< CInputManager::DemoOn(). With free play the machine then plays on its own, to
                                   ///< test it for days. Our program does not do that.
    int cheatCoins;                ///< +70 `GMCheat`: the coins for a song are multiplied by this. 1 for the normal
                                   ///< game.
    int showAdlibs;                ///< +74 `AdlibVisible`: not 0 shows the hidden AD-LIB notes, as item 21 does.
    int unknown78[2];              ///< First `DebugVar`: not 0 keeps the customize screen on the tab of the last
                                   ///< decision, see Choosing(). In the original it also sets off the trap described in
                                   ///< `game.h`. Second `AnalogStickInputThreshold`, in percent. The original passes it
                                   ///< to an empty function.
};

/**
 * The settings of `data/score.cfg`: a game against others. 220 bytes, see Display().
 *
 * The working name comes from the part that is used, the looks of the players. Our program has no games against others,
 * so nothing of it shows there.
 */
struct DisplayConfig {
    /** Leaves everything unset. Load() fills it in. */
    // EXTERN: GC471 0x0040b800 ??0DisplayConfig@@QAE@XZ
    DisplayConfig() throw() {}
    /** Reads `data/score.cfg`. */
    void Load();
    /**
     * Rules for scores in a game against others. They have no effect.
     *
     * | Index | Settings | Meaning, from the file |
     * |---|---|---|
     * | 0 to 3 | `BattleWeight_GREAT`, `COOL`, `GOOD`, `MISS` | Factor for each grade |
     * | 4 to 7 | `BattleAdjust_1_4` to `4_4` | Taken off for places 1 to 4 of four players |
     * | 8 to 10 | `BattleAdjust_1_3` to `3_3` | The same for three players |
     * | 11 and 12 | `BattleAdjust_1_2` and `2_2` | The same for two players |
     * | 13 to 15 | `BattleBoostLimit1` to `3` | Limits between the next four |
     * | 16 to 19 | `BattleBoostAdjust__1` to `3__` | Added by the gap between the scores |
     *
     * @quirk ScoreState::ScoreState() copies all but 13 to 15 into variables that nothing reads. So versus play has no
     *        rules of its own in 4.71.
     */
    float value[20];
    char unknown50[4];             ///< `BattleDiffLimit`, a `float`: largest gap between two scores. Nothing reads it.
    float playerColor[4][3];       ///< +54 `BattleAvatar1R` to `4B`: colors of the players, 0 to 255 each. See
                                   ///< PlayerColor().
    float hitColor[4][3];          ///< +84 `BattleAvatarMiss1R` to `4B`: the same while a player's MISS shows. The
                                   ///< "hits" of this and the next names are misses.
    float otherAlpha;              ///< +B4 `BattleAvatarAlpha`: how solid the other players are, 0 invisible to 1.
    float otherSize;               ///< +B8 `BattleAvatarScale`: size of the other players, 1 is the own one's.
    int grayHits;                  ///< +BC `BattleAvatarWhite`: not 0 draws the other players white, and gray while a
                                   ///< MISS shows, instead of in their colors.
    int hitEffect;                 ///< +C0 `BattleBatsuDisp`: 1 shows a cross at another player who has a MISS.
    int hitFrames;                 ///< +C4 `BattleSpinFrames`: how long a player's MISS shows, in frames.
    int hitTurns;                  ///< +C8 `BattleSpinTimes`: turns that the avatar makes in that time.
    float nameSize;                ///< +CC `BattleNameScale`: size of the players' names, a factor.
    float signSize;                ///< +D0 `BattleUpDownScale`: size of the signs for overtaking, a factor.
    float otherTargetSize;         ///< +D4 `BattleBackLightScale`: size of the ring behind the other players, on top of
                                   ///< #otherSize.
    float otherFeedbackSize;       ///< +D8 `BattleRankLightScale`: size of their GREAT, COOL and so on, on top of
                                   ///< #otherSize.
};

/** What an event gives at a number of points. 28 bytes. Ids, 0 for nothing. Comes from a group `reward0` and up. */
struct EventReward {
    int points;                    ///< +00 `end`: event points needed.
    int title;                     ///< +04 `title`: player title.
    int avatar;                    ///< +08 `avatar`: avatar.
    int item;                      ///< +0C `item`: item.
    int itemCount;                 ///< +10 `item_num`: how many of it.
    int song;                      ///< +14 `music`: song.
    int navigator;                 ///< +18 `navigator`: navigator.
};

/**
 * The event that is running. 1652 bytes, see Event().
 *
 * In an event a player collects points against others or alone, with a card, and gets rewards for them. The data comes
 * in a file from the server. Our program has no server, so there is never an event and #active stays false.
 */
class EventInfo {
public:
    /** Makes an inactive event, see Clear(). */
    // EXTERN: GC471 0x00408110 ??0EventInfo@@QAE@XZ
    EventInfo();
    /**
     * Forgets the event.
     * @callers EventInfo::EventInfo(), and the original's Load
     * @quirk Leaves #playMode as it is.
     */
    void Clear();
    /**
     * Reads the event's file and its two pictures. Replaced by our program, which only calls Clear().
     *
     * The original (`00637C80`) takes the file only when its `ver` lies between JudgeConfig::baseVersion and the game's
     * version, or when it names none. Of the groups `reward0` to `reward29` it takes those with `type` 10, points and
     * something to give, and sorts them by points.
     * @return Always false in our program. The one caller, at the start of the attract loop, ignores it.
     */
    // EXTERN: GC471 0x00637c80
    bool Load();
    /** Whether there is an event. */
    bool IsActive();
    /**
     * Whether the event can be played at this time of day.
     *
     * Uses #dailyOpen, #dailyClose and the computer's clock. Hours may go past midnight. The same time for both means
     * the whole day.
     * @return False also without an event.
     */
    bool IsOpen();
    /**
     * Whether a song belongs to the event.
     * @param song  Song id.
     * @return False also without an event.
     */
    bool HasSong(int song);
    /**
     * How far a player has come from the last reward to the next.
     * @param points  The player's event points.
     * @return 0 to just under 1, or -1 when all rewards are reached or there is no event. Only the original's result
     *         screens for events ask.
     */
    float Progress(int points);
    /**
     * Finds the rewards that a player should get now.
     *
     * These are the rewards between two numbers of points. Rewards reached before count again when the player does not
     * have the title, avatar, navigator or song. Items are not checked that way.
     * @param[out] out  Emptied, then filled with the rewards in the order of points. Can be NULL.
     * @param before    Event points before the game.
     * @param after     Event points now.
     * @param session   The player's records. NULL gives false and leaves `out` alone.
     * @return True when there is at least one.
     * @callers CGameTask::Update(), and the original's screen for the rewards
     */
    bool NewRewards(std::vector<EventReward>* out, int before, int after, Session* session);

    bool active;                   ///< +000 There is an event.
    char banner[128];              ///< +001 Path of the event's first picture. Used by the original's page with the
                                   ///< rules.
    char background[128];          ///< +081 Path of the picture behind the choice of the game. Empty for none.
    char unknown101[3];            ///< Unknown, probably only alignment. Nothing in the decompiled source uses it.
    int id;                        ///< +104 `event_id`: number of the event. The player's records for it are kept under
                                   ///< this plus 100.
    char title[64];                ///< +108 `title`: name. Nothing in the decompiled source reads it.
    char comment[256];             ///< +148 `comment`: a text. Nothing in the decompiled source reads it.
    int begin[3];                  ///< +248 `open_date`: first day, three numbers. Nothing in the decompiled source
                                   ///< reads it, nor the next three.
    int beginTime[3];              ///< `close_date`: last day, three numbers. The working name is wrong.
    int end[3];                    ///< `open_time`: time of the beginning, three numbers. The working name is wrong.
    int endTime[3];                ///< `close_time`: time of the end, three numbers.
    int dailyOpen[3];              ///< +278 `play_open_time`: from when it can be played each day: hour, minute,
                                   ///< second.
    int dailyClose[3];             ///< +284 `play_close_time`: until when, in the same way.
    char unknown290[16];           ///< Unknown. Only Clear() touches it, and sets the first byte to 0.
    int kind;                      ///< +2A0 `type`. Nothing reads it.
    int tries;                     ///< +2A4 `challenge_num`: how many games a player may play, compared with
                                   ///< CNesysCommTask::EventPlays(). 0 for no limit.
    int playMode;                  ///< +2A8 `play_mode`: 0 against others over the network, 1 alone. With other values
                                   ///< nobody can play.
    int songCount;                 ///< +2AC Entries of #songs, 30 at most.
    int songs[30];                 ///< +2B0 `select_music_data`: the songs of the event, ids. The song list offers only
                                   ///< these.
    int rewardCount;               ///< +328 Entries of #rewards.
    EventReward rewards[30];       ///< +32C What the event gives, fewest points first.
};

/**
 * What Taito changed over the network for a while: coins, unlock keys, stamps and presents. 308 bytes, see Offers().
 *
 * Comes in a file from the server. Our program has none and keeps the usual values of Clear().
 */
class Campaign {
public:
    /** Makes the usual values, see Clear(). */
    // EXTERN: GC471 0x00408130 ??0Campaign@@QAE@XZ
    Campaign();
    /** Frees #keySongs. */
    // EXTERN: GC471 0x004082b0 ??1Campaign@@QAE@XZ
    ~Campaign();
    /**
     * Sets the usual values: all coin rates 1, 1 key for a solo game and 2 for the others, no presents, no songs for
     * keys, and the usual stamp card.
     * @callers Campaign::Campaign(), and the original's Load
     */
    void Clear();
    /**
     * Reads the campaign's file. Replaced by our program, which only calls Clear().
     *
     * The original (`00637400`) begins with Clear() too, so what the file does not name stays as usual.
     * @return Always false in our program. The one caller, at the start of the attract loop, ignores it.
     */
    // EXTERN: GC471 0x00637400
    bool Load();
    /** Whether there is a stamp card. True in our program. Asked by CGameTask::Update() at the start of a game. */
    bool HasStamps();
    /** Whether a collaboration gives presents. False in our program. */
    bool HasCollaboration();
    /** Whether events give more coins than usual. False in our program. */
    bool HasEventBonus();
    /** Whether games with linked cabinets give more coins than usual. False in our program. */
    bool HasLinkBonus();
    /** Whether solo games give more coins than usual. False in our program. */
    bool HasSoloBonus();

    float soloRate;                ///< +00 `gm_ratio_solo`: factor for the coins of a solo game, 1 to 20. See
                                   ///< RewardOf().
    float linkRate;                ///< +04 `gm_ratio_local`: the same for games with linked cabinets.
    float eventRate;               ///< +08 `gm_ratio_event`: the same for events.
    bool collaboration;            ///< +0C `collabo_enable`: there are presents for players of another game.
    int gameId;                    ///< +10 `collabo_game_id`: number of that game. Below 0 gives the presents to
                                   ///< everybody with a card.
    int version;                   ///< +14 `collabo_timestamp_start`: only who played it at or after this time gets
                                   ///< presents. Compared with CardEvent::value0C. The working name is wrong.
    int presentKind[8];            ///< +18 `type` of `collabo_present0` to `7`: 0 nothing, 1 avatar, 2 player title, 3
                                   ///< navigator.
    int presentId[8];              ///< +38 `id` of the same: which one.
    bool stamps;                   ///< +58 `stamp_enable`: there is a stamp card. True without a file.
    bool defaultStamps;            ///< +59 `use_default`: keep the usual stamp card. Only the original's Load reads it.
    int stampKind[10];             ///< +5C `type` of `stamp_present0` to `9`, what each stamp gives: 0 nothing, 1 item,
                                   ///< 2 coins, 3 song, 4 avatar, 5 player title. This and the next two are only read
                                   ///< by the original's stamp screen, which our program does not have.
    int stampId[10];               ///< +84 `id` of the same: which one. 0 for coins.
    int stampCount[10];            ///< +AC `num` of the same: how many items or coins.
    int soloKeys;                  ///< +D4 `unlock_key_solo_num`: unlock keys for a solo game. Usually 1.
    int linkKeys;                  ///< +D8 `unlock_key_local_num`: the same for games with linked cabinets. Usually 2.
    int eventKeys;                 ///< +DC `unlock_key_event_num`: the same for events. Usually 2.
    int keyOption[3];              ///< +E0 `key_num` of `unlock_key_option0` to `2`: extra keys for playing a song of
                                   ///< #keySongs. 0 for none. See CNesysCommTask::KeysFor().
    std::vector<int> keySongs[3];  ///< +EC `id` of the same: the songs, ids.
};

/**
 * Navigators the server wants to know about. 44 bytes, see Targets().
 *
 * Comes in a file from the server. Our program has none. Only #logged is ever read.
 */
class NavigatorTargets {
public:
    /** Makes an empty list, see Clear(). */
    // EXTERN: GC471 0x004081a0 ??0NavigatorTargets@@QAE@XZ
    NavigatorTargets();
    /** Sets no navigators and no log. */
    void Clear();
    /**
     * Reads the file. Replaced by our program, which only calls Clear().
     * @return Always false in our program. The one caller, at the start of the attract loop, ignores it.
     */
    // EXTERN: GC471 0x00636d80
    bool Load();
    /** Whether the judge's log of a song is sent too, see TuneLog::SaveMarks(). Read by CTuneGameManager::Run(). */
    // EXTERN: GC471 0x004380c0
    bool Logged();

    unsigned char id[4];           ///< +00 `id` of the groups `target_navigator_1` to `4`: navigators, 255 for none.
                                   ///< Nothing reads it.
    __int64 begin[4];              ///< +08 `begin` of the same groups. Nothing reads it, so its unit is unknown.
    bool logged;                   ///< +28 `log_enable`, see Logged().
};

/**
 * The operator's settings, made in the cabinet's test menu. 364 bytes, see Rule().
 *
 * The cabinet keeps them in battery memory, see CBackupData. Our program has no test menu and uses fixed values
 * (`port/flow/cabinet.cpp`): free play, 3 songs, full volume, always open, no tournament.
 */
struct ScoreRule {
    char unknown00[0x2C];          ///< Texts from the factory: the maker's name, from +08 the game's, and from +28 the
                                   ///< letter behind the version on error screens (CCommon2DTask::ShowError()).
    int coinsPerPlay;              ///< +2C Coins for a credit, 1 from the factory. 0 is free play.
    int unknown30[4];              ///< First the credits given for #coinsPerPlay coins, only read by the original's
                                   ///< coin box. Then three volumes in percent: music, all other sounds, and how much
                                   ///< of both is left in the attract loop.
    int vibration;                 ///< +40 Strength of the vibration, 0 to 3, for guests and for players who did not
                                   ///< choose one. 0 from the factory.
    int unknown44[4];              ///< First the strength while nobody plays, set by the game over screen. Unknown for
                                   ///< the others, nothing in the decompiled source uses them.
    int stages;                    ///< +54 Songs in a solo game. 2 from the factory, 3 in our program.
    int openHour;                  ///< +58 Opening time of the hall, 0 to 23. The same as the closing time for a hall
                                   ///< that never closes. See CCoin::MinutesOpen().
    int openMinute;                ///< +5C Its minute.
    int closeHour;                 ///< +60 Closing time, 0 to 23.
    int closeMinute;               ///< +64 Its minute.
    int unknown68;                 ///< Unknown, 1 from the factory. Nothing in the decompiled source uses it.
    int weekly;                    ///< +6C 0 has the same hours every day. Otherwise #hours counts.
    char hours[7][4];              ///< +70 Hours by day of the week, Monday first: opening hour and minute, closing
                                   ///< hour and minute.
    int alternate;                 ///< +8C Tournament mode, 0 for off. The movies call it `taikai`, which means
                                   ///< tournament. The menus have no time limits, everybody gets 99 of each item, and
                                   ///< nobody gets rewards. The score has no points for chain and clear, see
                                   ///< `score.cpp`.
    char unknown90[0xDC];          ///< 0 from the factory. Nothing in the decompiled source uses it.
};

/**
 * Loads the operator's settings from the machine's battery memory. 372 bytes.
 *
 * CGameData::CreateSettings() makes the one object at the start of the program.
 */
class CBackupData {
public:
    /** Makes empty settings, see Clear(). */
    CBackupData() throw();
    /** Calls Close(). */
    // EXTERN: GC471 0x00407070 ??_GCBackupData@@UAEPAXI@Z
    virtual ~CBackupData();
    /**
     * Loads a little. To be called in every frame until it is done.
     *
     * Replaced by our program, which sets the fixed values described at ScoreRule. The original waits for the memory's
     * driver, copies the settings and waits once more.
     * @return 1 when the settings are there, 0 before that. Always 1 in our program.
     * @callers CGameData::LoadSettings()
     */
    // EXTERN: GC471 0x006388d0
    int Step();
    /** Sets all settings to 0 and begins again. Called by the constructor. */
    void Clear();
    /** Closes the driver of the battery memory. Called by the destructor. */
    void Close();
    /** The settings, valid once Step() has returned 1. Read by CGameData::Settings(). */
    // EXTERN: GC471 0x00448650
    ScoreRule* Settings();

    ScoreRule settings;            ///< +004 The settings.
    int state;                     ///< +170 Step of the original's Step(), 0 to 3, where 3 is done.
};

/**
 * What a player has reached in one song. 120 bytes.
 *
 * CTuneGameManager::Run() makes one per player when a song ends, but not in the tutorial and the demo. For players on
 * other cabinets it is empty. The original's result screen fills it in from the network.
 */
struct PlayResult {
    int skin;                      ///< +00 Chosen skin, id. 0 for the song's own.
    int sound;                     ///< Chosen tap sounds, id.
    int navigator;                 ///< Chosen navigator, id.
    int item;                      ///< Item used, id. 0 for none.
    int stage;                     ///< +10 Song id.
    int difficulty;                ///< 0 Simple, 1 Normal, 2 Hard, 3 Extra.
    bool clear;                    ///< +18 The gauge was high enough at the end. This and the next three are false when
                                   ///< the item BREAK ended the song.
    bool noMiss;                   ///< No MISS, see ScoreState::HasNoMiss().
    bool fullChain;                ///< No MISS, and every AD-LIB was hit or there was none.
    bool perfect;                  ///< Full score, see ScoreState::IsPerfect().
    unsigned base;                 ///< +1C Points for the notes, up to 850,000.
    unsigned chainBonus;           ///< Points for the longest chain, up to 100,000.
    unsigned clearBonus;           ///< 50,000 for a clear, else 0. The score is the sum of these three.
    int counts[4];                 ///< +28 Notes by grade: MISS, GOOD, COOL, GREAT.
    unsigned maxChain;             ///< +38 The longest chain.
    unsigned chainPercent;         ///< The same in percent of the longest possible one.
    unsigned adlibs;               ///< +40 AD-LIBs hit.
    unsigned adlibPercent;         ///< The same in percent of all. 0 when the chart has none.
    int rank;                      ///< +48 0 best to 5, see RankOf().
    int medal;                     ///< +4C 0 to 2, see GoalOf().
    int reward;                    ///< +50 Coins for the song, see RewardOf().
    int noMissRun;                 ///< +54 Songs in a row without a MISS, with this one. 0 after a MISS.
    int freeTaps[2];               ///< +58 Free taps by booster: left, right.
    int hits[2];                   ///< +60 Inputs that counted by booster: left, right. See Judge::SideHits().
    int firstPlay;                 ///< +68 1 when a player with a card has played this chart for the first time.
    int unknown6C;                 ///< Event points won with the song. Filled in by the original's result screens for
                                   ///< games against others and events. Always 0 in our program, like the next two.
    int bonusCoins;                ///< +70 Coins for the place in a game against others, on top of #reward.
    int unknown74;                 ///< Place by event points so far, 0 best. Filled in for games against others only.
};

/**
 * A player of this game: name, looks and results. 52 bytes, the original's name.
 *
 * CGameData has four. A game alone uses only the first. The others are for players on linked cabinets. See PlayerOf().
 */
class CPlayerData {
public:
    /** Makes a player without a name, see Clear(). */
    CPlayerData() throw();
    /** Frees #results. */
    // EXTERN: GC471 0x00408240 ??_GCPlayerData@@UAEPAXI@Z
    virtual ~CPlayerData();
    /** Forgets the player: name "NO NAME", avatar 0, title 0 and no results. */
    void Clear() throw();
    /**
     * Takes name, avatar and title from the card.
     *
     * Without a card nothing changes. The caller then sets avatar and title to those of this game.
     * @callers CGameTask::Update()
     */
    void FillFromSession();
    /**
     * Sets the name.
     * @param newName  At most 8 bytes, a longer one stops the program. NULL changes nothing.
     * @callers CGameTask::Update(), CNesysCommTask::Describe()
     */
    void SetName(const char* newName);
    /** Id of the avatar. */
    // EXTERN: GC471 0x004013c0 ?AvatarId@CPlayerData@@QAEHXZ
    int AvatarId();
    /** The name, for the signs beside the avatars. */
    // EXTERN: GC471 0x00448650
    const char* Name();
    /** Id of the player title. */
    // EXTERN: GC471 0x0044e940
    int TitleId();
    /**
     * Sets the avatar.
     * @param id  Id from the list of avatars.
     * @callers CGameTask::Update(), CNesysCommTask::Describe()
     */
    void SetAvatarId(int id);
    /**
     * Sets the player title.
     * @param id  Id from the list of titles.
     * @callers CGameTask::Update(), CNesysCommTask::Describe()
     */
    void SetTitleId(int id);
    /**
     * Sets #unknown18.
     * @param value  LinkMember::unknown24 of a player on a linked cabinet.
     * @callers CGameTask::Update()
     */
    void SetThird(int value);

    /** Number of songs this player has finished in this game. */
    unsigned ResultCount();
    /** Forgets all results. Called by Clear(), and by the original when a player has left an event. */
    void ClearResults();
    /**
     * Adds the result of a song.
     * @param result  The result. It is copied.
     * @callers CTuneGameManager::Run()
     */
    void AddResult(const PlayResult& result);
    /**
     * Puts another result in the place of the last one. Only the original's result screens for games against others and
     * events do that.
     * @param result  The new result.
     * @return False when there is no result yet.
     */
    bool ReplaceLast(PlayResult result);
    /**
     * Reads the result of a song.
     * @param index     Number of the song in this game, from 0.
     * @param[out] out  The result. Without such a song all 0, except for song id 1 and the worst rank, 5.
     * @return False when there is no such song.
     */
    bool GetResult(unsigned index, PlayResult* out);
    /**
     * Reads the result of the last song. Asked by the result screen in many places.
     * @param[out] out  The result, see GetResult().
     * @return False when no song is finished yet.
     */
    bool GetLast(PlayResult* out);

    char name[9];                  ///< +04 Name, up to 8 bytes in code page 932.
    int avatarId;                  ///< +10 Id of the avatar.
    int titleId;                   ///< +14 Id of the player title.
    int unknown18;                 ///< +18 Unknown, a number from a linked cabinet, see SetThird(). Nothing in the
                                   ///< decompiled source reads it.
    std::vector<PlayResult> results;                 ///< +1C The songs of this game in the order they were played.
};

/**
 * Everything about the current game that more than one screen needs. 3380 bytes, the original's name.
 *
 * There is one, see Options(). The menus write the choices, the song reads them. Reset() begins a new game. The
 * settings from files are kept here too and stay.
 */
class CGameData {
public:
    /** Makes a game without settings. Everything is off, see Reset(). */
    CGameData();
    /** Frees #settings. */
    virtual ~CGameData();
    /**
     * Forgets the choices, players and results. The settings from files and the operator's stay.
     * @effects Calls ClearDrawn().
     * @callers CGameData::CGameData(), CGameTask::Term(), CDemoPlayTask::Term(), and the start screen at its beginning
     */
    void Reset();
    /**
     * Updates #online and #linked.
     *
     * Always works on the one object of Options().
     * @param force  False can only switch #online off. So a connection that is lost during a game does not come back
     *               before the next attract loop.
     * @callers CGameTotalTask::Update(), in every frame, with true in the notice and the attract loop
     */
    void CheckNetwork(bool force);
    /** Makes #settings, if there are none. Done once at the start. LoadSettings() must follow. */
    void CreateSettings();
    /** Frees #settings. Only the original calls it, at the end of the program. */
    void FreeSettings();
    /**
     * Loads the operator's settings, a step per call. To be called in every frame until it is done.
     * @return 1 when they are there, 0 before that, -1 without CreateSettings().
     */
    int LoadSettings();
    /** The operator's settings. NULL before CreateSettings(). Used through Rule(). */
    ScoreRule* Settings();
    /** Settings of `debug.cfg`. Used through Test(). */
    // EXTERN: GC471 0x00401190
    TestConfig* Tests();
    /** Settings of `score.cfg`. Used through Display(). */
    // EXTERN: GC471 0x004011b0
    DisplayConfig* Screen();
    /** Settings of `system.cfg`. Used through Config(). */
    // EXTERN: GC471 0x00401170
    JudgeConfig* System();
    /** Settings of `expconfig.cfg`. Used through the function of the same name outside this class. */
    // EXTERN: GC471 0x00422c70
    ExpConfig* Exp();
    /** The running event. Used through the function of the same name outside this class. */
    // EXTERN: GC471 0x00416b10
    EventInfo* Event();
    /** The campaign. Used through the function of the same name outside this class. */
    // EXTERN: GC471 0x0041a200
    Campaign* Offers();
    /** The server's list of navigators. Used through the function of the same name outside this class. */
    // EXTERN: GC471 0x00424ed0
    NavigatorTargets* Targets();
    /**
     * A player of this game. Used through PlayerOf().
     * @param index  0 to 3. Not checked.
     * @return The player.
     * @callers PlayerOf()
     */
    // EXTERN: GC471 0x00424fd0
    CPlayerData* Player(int index);
    /** Whether this is an event, against others or alone. */
    bool IsEvent();
    /** Number of the current song in this game, from 1. Only the original's result screens for events ask. */
    int StageNumber();
    /**
     * Sets how many songs this game has.
     * @param count  Number of songs. AddStages() must get the same.
     * @callers CGameTask::Update()
     */
    void SetStageCount(int count);
    /** How many songs this game has. */
    // EXTERN: GC471 0x006362c0
    int StageCount();
    /**
     * Takes finished songs off the number that is left.
     * @param count  Number of songs, 1 after each song. At the end of a game all that are left.
     * @return False when fewer are left. Then nothing changes.
     * @callers CGameTask::Update()
     */
    bool UseStages(int count);
    /**
     * Adds songs to the number that is left.
     * @param count  Number of songs.
     * @callers CGameTask::Update()
     */
    void AddStages(int count);
    /** How many songs are left, with the current one, which counts until its result screen is over. */
    // EXTERN: GC471 0x00636350
    int StagesLeft();

    JudgeConfig system;            ///< +008 Settings of `system.cfg`.
    ExpConfig exp;                 ///< +100 Settings of `expconfig.cfg`.
    TestConfig test;               ///< +29C Settings of `debug.cfg`.
    DisplayConfig display;         ///< +31C Settings of `score.cfg`.
    EventInfo event;               ///< +3F8 The running event.
    Campaign offers;               ///< +A6C The campaign.
    NavigatorTargets targets;      ///< +BA0 The server's list of navigators.
    CBackupData* settings;         ///< +BD0 The operator's settings. Owned. NULL before CreateSettings().
    CPlayerData playerData[4];     ///< +BD4 The players, see PlayerOf().
    int stagesLeft;                ///< +CA4 See StagesLeft().
    int stageCount;                ///< +CA8 See StageCount().
    bool online;                   ///< +CAC The server can be reached, see CheckNetwork(). Always false in our program.
    bool linked;                   ///< +CAD At least one more cabinet is linked. Always false in our program.
    bool unknownCAE;               ///< The attract loop comes after a game. It then begins with the ranking, if there
                                   ///< is one.
    int players;                   ///< +CB0 Number of players, 1 to 4. 0 before the game has been chosen.
    int localPlayer;               ///< +CB4 Which of #playerData plays at this cabinet. 0 in a game alone.
    int controllers;               ///< +CB8 Kind of game, a #GameMode: 0 solo, 1 linked, 3 event, 4 event alone, 5
                                   ///< tutorial, 6 demo. 2 is two-player input, which nothing in the game sets. The
                                   ///< working name comes from that.
    int avatarId;                  ///< +CBC Avatar chosen on the customize screen, id.
    int titleId;                   ///< +CC0 Player title chosen there, id.
    int navigatorId;               ///< +CC4 Navigator chosen there, id.
    int stageId;                   ///< +CC8 Chosen song, id. -1 for none yet.
    int unknownCCC;                ///< Tab of the song list on which the last song was chosen, `SORT_GENRE` and so on.
                                   ///< -1 before the list opens for the first time.
    int difficulty;                ///< +CD0 0 Simple, 1 Normal, 2 Hard, 3 Extra. -1 for none yet.
    int unknownCD4;                ///< 1 when the last song was chosen in the folder for beginners, which has it a
                                   ///< second time. 0 otherwise, -1 before the list opens for the first time. Saved
                                   ///< with the player's place in the list.
    int itemMode;                  ///< +CD8 Chosen item, id. 0 for none.
    int skinId;                    ///< +CDC Chosen skin, id. 0 for the song's own.
    int soundId;                   ///< +CE0 Chosen tap sounds, id.
    int unknownCE4;                ///< Linked cabinets: difficulties that the player who chose the song may play, bit 0
                                   ///< Simple to bit 3 Extra. They are open for everybody. 0 in other games.
    int unknownCE8;                ///< Id of the row on the random tab that drew the last song. The list opens there
                                   ///< again, and it is saved instead of the song.
    int unknownCEC[4];             ///< Event against others: the song each player wants, ids. -1 for none.
    int unknownCFC;                ///< The same: number of the player whose song was drawn. -1 for none yet.
    int clearsBefore;              ///< +D00 What the player had when the game began, counted over all songs and
                                   ///< difficulties: charts that were cleared at least once. This and the next six are
                                   ///< set once in CGameTask::Update(), for the progress on the reward screen.
    int noMissesBefore;            ///< +D04 The same: charts played without a MISS.
    int fullChainsBefore;          ///< +D08 The same: charts with a full chain.
    int perfectsBefore;            ///< +D0C The same: perfect charts.
    int ranksBefore;               ///< +D10 The same: charts with rank S or better.
    int medals1Before;             ///< +D14 The same: charts with S+ or better, PlayResult::medal 1.
    int medals2Before;             ///< +D18 The same: charts with S++, PlayResult::medal 2.
    int unknownD1C;                ///< Coins won in this game apart from the songs: the bonus of a new card and rewards
                                   ///< for trophies and stamps. The reward screen puts them on the card.
    int coinsBefore;               ///< +D20 Coins on the card when the game began.
    int unknownD24;                ///< Coins spent on items in this game. The reward screen takes them off the card.
    int keysEarned;                ///< +D28 Unlock keys won in this game: those for the kind of game,
                                   ///< Campaign::soloKeys and so on, and those for each song. Only the original's
                                   ///< unlock screen reads it, which our program does not have.
    int unknownD2C;                ///< +D2C Always 0. For LinkSetup::Enter() and CNesysCommTask::LogGame() in an event
                                   ///< against others. The server gets it as `group_id`.
    int eventPointsBefore;         ///< +D30 Event points when the game began. The rewards since then are given after
                                   ///< it.
};
/** Another name for CGameData, used by the code that was decompiled first. */
typedef CGameData PlayOptions;
/** The current game. Made at the first call. The same object as Options(), which everybody else uses. */
CGameData* GameData();

// The program's input, see CInputManager in input.h, which is the same object.
// Buttons are 5 to a booster: 0 up, 1 down, 2 left, 3 right, 4 button.
#ifdef SONG_ONLY                   // decomp/tests/song.cpp supplies what the song asks for
class InputSet {
public:
    // EXTERN: GC471 0x00659270
    int Offset(int player);
    // EXTERN: GC471 0x00659390
    int Direction(int player, int stick, int frame);
    // EXTERN: GC471 0x006594d0
    unsigned HeldFrames(int player, unsigned button, int frame);
    // EXTERN: GC471 0x00659570
    bool IsDown(int player, unsigned button, int frame);
    // EXTERN: GC471 0x00659640
    bool IsPressed(int player, unsigned button, int frame);
};
#else
#include "input.h"
/** Another name for CInputManager, used by the song and the judge. */
typedef CInputManager InputSet;
#endif

/**
 * The avatar a player has chosen.
 * @param player  Player number, from 0.
 * @return Its row in the list of avatars, see CTuneGameParamManager::Find().
 * @callers ScoreState::AddGauge()
 */
// EXTERN: GC471 0x005ce490
ItemData* FindItem(int player);
/** The current game with all its settings. Called everywhere. */
// EXTERN: GC471 0x004011d0
PlayOptions* Options();
/** The settings of `system.cfg`. Called in many places. */
// EXTERN: GC471 0x004011e0
JudgeConfig* Config();
/** The settings of `expconfig.cfg`. Called in many places. */
// EXTERN: GC471 0x00401200
ExpConfig* Exp();
/** The settings of `debug.cfg`. Called in many places. */
// EXTERN: GC471 0x00401220
TestConfig* Test();
/** The operator's settings. NULL before CGameData::CreateSettings(). Called in many places. */
// EXTERN: GC471 0x00401260
ScoreRule* Rule();
/** The settings of `score.cfg`. Called by the code that draws the players of a game. */
// EXTERN: GC471 0x00401240
DisplayConfig* Display();
/** The running event. Never NULL, ask EventInfo::IsActive(). Called by the menus. */
// EXTERN: GC471 0x00416b30
EventInfo* Event();
/** The campaign: coin rates, unlock keys, stamps and presents. Called by the menus. */
// EXTERN: GC471 0x0041a220
Campaign* Offers();
/** The server's list of navigators. Called by the attract loop and CTuneGameManager::Run(). */
// EXTERN: GC471 0x00424ef0
NavigatorTargets* Targets();
/** Another name for CPlayerData. */
typedef CPlayerData PlayerData;
/**
 * A player of the current game.
 * @param player  0 to 3, not checked. CGameData::localPlayer is the one at this cabinet.
 * @return The player.
 * @callers The song and the result and reward screens, in many places
 */
// EXTERN: GC471 0x00424ff0
PlayerData* PlayerOf(int player);

/**
 * Finds the rewards for trophies that a player should get now.
 *
 * Goes through the groups `trophy_reward_0` and up of `data/trophy_reword.cfg`, which stand in the order of trophies.
 * These are the rewards between the two numbers of trophies. An avatar or player title reached before counts again when
 * the player does not have it.
 * @param[out] out  Emptied, then filled. Can be NULL.
 * @param before    Trophies when rewards were last shown.
 * @param now       Trophies now.
 * @param session   The player's records. NULL gives false and leaves `out` alone.
 * @return True when there is at least one. False also without the file.
 * @callers CGameTask::Update(), and the trophy screen
 */
// EXTERN: GC471 0x00669000
bool TrophyRewards(std::vector<struct TrophyReward>* out, int before, int now, Session* session);
/** A reward for trophies, a group of `data/trophy_reword.cfg`. 20 bytes. */
struct TrophyReward {
    int trophies;                  ///< +00 `trophy_num`: trophies needed.
    int next;                      ///< +04 Trophies needed for the reward after this one. 0 for the last, and for one
                                   ///< that was reached before.
    int kind;                      ///< +08 `reward_type`: 0 avatar, 1 player title, 2 item, 3 coins.
    int id;                        ///< +0C `reward_id`: which one. 0 for coins.
    int count;                     ///< +10 `reward_num`: how many items or coins. 0 for avatars and titles.
};

// Common helpers. None needs a frame or a stage.
/**
 * Which version of the game this is.
 *
 * Decides language, pictures, `.cfg` files and some songs. The original reads it at the start from `Country` in the
 * registry of the cabinet. Our program always says 2 (`port/flow/views.cpp`).
 * @return 0 Japan. 1 abroad under the name "Rhythmvaders", with files that end in `rtm`. 2 abroad under the usual name,
 *         with files that end in `gc2`.
 * @callers CTitleTask::ConfigPath() and the other screens, in many places
 */
// EXTERN: GC471 0x0063bb40
int Region();
/**
 * Whether the vibration is switched on, switch 18 of the cabinet. False in our program.
 *
 * The working name is wrong. Headphones are switch 17: the original's volume code (`006336A0`) and its sound test ask
 * that one. By switch 18 the original starts the motors (`0065A730`), and the test menu shows the settings for their
 * strength.
 * @return True while the switch is closed.
 * @callers The customize screen, which then has a tab for the strength of the vibration
 */
// EXTERN: GC471 0x00633690
bool HasHeadphones();
/** Whether the button of a booster was pressed in this frame. The sticks do not count. */
// EXTERN: GC471 0x00633a00
bool AnyButtonPressed();
/**
 * Keeps the volume of the headphones in the player's records. Only the original's volume code calls it.
 * @param percent  0 to 100. More counts as 100.
 */
// EXTERN: GC471 0x00633470
void SetHeadphoneVolume(unsigned percent);
/** Volume of the headphones in percent, 0 to 100, from the player's records. Read by CPanel_Headphone. */
// EXTERN: GC471 0x006334a0
unsigned HeadphoneVolume();
/**
 * Writes a number as text.
 * @param[out] out  The text. Must have room for it, nothing is checked.
 * @param value     The number.
 * @param commas    True puts a comma after every three digits.
 * @param digits    Least number of digits, filled up with zeros. 0 or less for no zeros.
 * @callers The menus, in many places
 * @quirk With commas a minus sign counts as a digit. So -100 becomes `-,100`.
 */
// EXTERN: GC471 0x00633d70
void FormatNumber(char* out, int value, bool commas, int digits);
/**
 * The same as FormatNumber() for 64 bits. Only screens that our program does not have call it.
 * @param[out] out  The text. Must have room for it, nothing is checked.
 * @param value     The number.
 * @param commas    True puts a comma after every three digits.
 * @param digits    Least number of digits, filled up with zeros. 0 or less for no zeros.
 */
// EXTERN: GC471 0x00633ab0
void FormatNumber64(char* out, __int64 value, bool commas, int digits);
/**
 * The size of the pile of coins to show. Only screens that our program does not have call it.
 * @param coins  Number of coins.
 * @return 1 up to 100 coins, 2 up to 250, 3 up to 500, 4 up to 1000. 0 for none.
 * @quirk 0 also for more than 1000 coins.
 */
// EXTERN: GC471 0x00635b70
int CoinLevel(int coins);
