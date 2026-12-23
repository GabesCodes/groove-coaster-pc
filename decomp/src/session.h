/**
 * @file
 * The player's records, unlocks and settings, and the task that exchanges them with the network.
 *
 * CNesysCommTask is one task that runs from the start of the program to its end. CurrentSession() gives it. It holds
 * everything that belongs to the player of the current game, and the lists of songs that this player can choose from.
 *
 * **How it works in the original**
 * - The start screen reads a NESiCA card. CNesysCommTask::RequestCardSelect() and CNesysCommTask::RequestCardDetail()
 *   ask the server for everything stored under the card's number. The answers fill the tables below.
 * - During the game every change is made in these tables only. A changed row gets #SAVE_CHANGED.
 * - CNesysCommTask::SaveChoices() at the end of the game sends the changed rows back.
 * - A guest has the same tables. They start empty and are never sent.
 *
 * **In our program** there is no server. `port/flow/saves.cpp` keeps the same tables in one file, `arcade.sav`, and
 * answers the requests for the card. `port/flow/requests.cpp` answers the rest. See CNesysCommTask::Process for what
 * each request does.
 *
 * Difficulties are 0 Simple, 1 Normal, 2 Hard, 3 Extra. Names are working names, except CNesysCommTask and its Process.
 * Names in `code type` such as `pcol1` are those of the server's answers. The original has them as texts.
 */
#pragma once
#include <vector>
#include "task.h"
#include "catalog.h"

class CPlayerData;
class CNesysCommTask;
struct PlayResult;

/** What a list of owned things holds. Also the index into CNesysCommTask::owned. */
enum OwnedKind {
    OWN_AVATAR,                    ///< Avatars.
    OWN_SKIN,                      ///< Skins.
    OWN_GOODS,                     ///< Items. The only kind with a count.
    OWN_TITLE,                     ///< Player titles.
    OWN_SOUNDS,                    ///< Sets of tap sounds.
    OWN_NAVIGATOR,                 ///< Navigators.
    OWN_KINDS                      ///< Number of kinds.
};

/** Whether a row has to be written to the card. */
enum SaveState {
    SAVE_NONE,                     ///< Not on the card and not changed.
    SAVE_SENT,                     ///< The same as on the card: it came from there or has been sent.
    SAVE_CHANGED                   ///< Changed. The next save sends it.
};

/** A thing that the player owns or could own. 36 bytes. */
struct OwnedEntry {
    char unknown00[0x14];          ///< Number of the card in the server's answer. Nothing in the decompiled source
                                   ///< uses it.
    int id;                        ///< +14 Id of the thing. The same as the row's index, 0 for a row without a thing.
    unsigned count;                ///< +18 #OWN_GOODS only: how many are left, 99 at most.
    int isNew;                     ///< +1C 1 until it has been used in a song. Menus then show it as new.
    int isOwned;                   ///< +20 1 when the player owns it.
};
/** A row of CNesysCommTask::owned. 40 bytes. */
struct OwnedRow {
    OwnedEntry entry;              ///< The thing.
    int save;                      ///< +24 A #SaveState.
};

/** Row groups of CNesysCommTask::records. The groups up to #REC_EVENT have one row each. */
enum RecordKind {
    REC_CHOICE,                    ///< What the player wears, RecordEntry::choice.
    REC_TOTALS,                    ///< Wins, last navigator and trophies, RecordEntry::totals.
    REC_STREAK,                    ///< Run without a MISS and prefectures, RecordEntry::streak.
    REC_GOODS,                     ///< Songs cleared with items, RecordEntry::goods.
    REC_EVENT,                     ///< The running event, RecordEntry::event.
    REC_SONG,                      ///< A row per song, RecordEntry::tune.
    REC_CHART,                     ///< A row per song and difficulty: counts and best rank, RecordEntry::chart.
    REC_BEST,                      ///< A row per song and difficulty: best score and chain, RecordEntry::best.
    REC_KINDS                      ///< Number of groups.
};

/**
 * One record on the card. 88 bytes.
 *
 * The server knows one kind of row with numbered columns for all of them. What a column means depends on the group.
 */
struct RecordEntry {
    char unknown00[0x14];          ///< Number of the card in the server's answer. Nothing in the decompiled source
                                   ///< uses it.
    int kind;                      ///< +14 Number of the group on the card, see CNesysCommTask::KindOf(). `pcol1`.
    int song;                      ///< +18 Song id, 0 in groups that are not about songs. `pcol2`.
    int difficulty;                ///< +1C Difficulty, 0 in groups without one. `pcol3`.
    /** The values, +20 to +57, by #RecordKind. */
    union {
        /** #REC_CHOICE: what the player wears. */
        struct {
            int avatar;            ///< +20 Avatar id.
            int guide;             ///< +24 Look of the ring around the target, 0 for the usual one. Nothing in the
                                   ///< decompiled source sets it.
            int look;              ///< +28 2 hides the burst at the avatar and the picture for a long chain, 0 and 1
                                   ///< show them. Nothing in the decompiled source sets it.
            int unused2C[9];       ///< Nothing uses it.
            int title;             ///< +50 Title id.
            int sound;             ///< +54 Id of the tap sounds.
        } choice;                  ///< For #REC_CHOICE. What the player wears.
        /** #REC_TOTALS: numbers over all games. */
        struct {
            int navigator;         ///< +20 Navigator of the last game.
            int unused24[2];       ///< Nothing uses it.
            unsigned localWinsNow; ///< +2C Opponents beaten in linked games. The titles count this one.
                                   ///< The program always adds the same to #localWins.
            unsigned localWins;    ///< +30 The same number again. Only CNesysCommTask::AddLocalWins() reads it.
            unsigned onlineWinsNow; ///< +34 Opponents beaten in event games. The titles count this one.
            unsigned onlineWins;   ///< +38 Despite the name all opponents in event games, beaten or not. Only
                                   ///< CNesysCommTask::AddOnlineGame() reads it.
            int unused3C[6];       ///< Nothing uses it.
            unsigned trophiesSeen; ///< +54 Number of trophies at the end of the last game. Rewards for more than these
                                   ///< have not been shown yet.
        } totals;                  ///< For #REC_TOTALS. Numbers over all games.
        /** #REC_STREAK: the run without a MISS, and where the player has been. */
        struct {
            int unused20[2];       ///< Nothing uses it.
            int noMissRun;         ///< +28 Songs in a row with NO MISS, over all games.
            int unused2C[5];       ///< Nothing uses it.
            unsigned __int64 regions; ///< +40 Prefectures of Japan played in. Bit 1 is prefecture 1, bit 47 the last.
        } streak;                  ///< For #REC_STREAK. Run and prefectures.
        /** #REC_GOODS: songs cleared with an item, by item id. */
        struct {
            int clears4;           ///< +20 With MIRROR, item 4.
            int clears5;           ///< With NO WAY, item 5.
            int clears6;           ///< With REVERSE, item 6.
            int clears7;           ///< With HIDDEN, item 7.
            int clears8;           ///< +30 With SUDDEN, item 8.
            int clears9;           ///< With JUST, item 9.
            int clears10;          ///< +38 With STEALTH, item 10.
            int unused3C;          ///< Nothing uses it.
            unsigned __int64 clears; ///< +40 With any item.
            int unused48[2];       ///< Nothing uses it.
            int clears12;          ///< +50 With NOTHING, item 12.
            int clears13;          ///< +54 With IMPOSSIBLE, item 13.
        } goods;                   ///< For #REC_GOODS. Songs cleared with items.
        /** #REC_EVENT: the player's part in the running event. */
        struct {
            int plays;             ///< +20 Games played in the event.
            int unused24[5];       ///< Nothing uses it.
            int points;            ///< +38 Event points.
        } event;                   ///< For #REC_EVENT. The running event.
        /** #REC_SONG: a song. */
        struct {
            int skin;              ///< +20 Skin used the last time.
            int unused24;          ///< Nothing uses it.
            int bought;            ///< +28 1 when the player has won the song, see SongData::price.
            int unused2C[3];       ///< Nothing uses it.
            int isNew;             ///< +38 1 for a new song that the player has not played yet.
            int unused3C[4];       ///< Nothing uses it.
            int mark;              ///< +4C 1 puts the song into the list of marked songs. Nothing in the decompiled
                                   ///< source sets it.
        } tune;                    ///< For #REC_SONG. A song.
        /** #REC_CHART: how often a chart was played, and how well. */
        struct {
            int rank;              ///< +20 Best rank: 0 S, 1 A, 2 B, 3 C, 4 D, 5 E. Also 0 while #plays is 0.
            unsigned plays;        ///< +24 Times played.
            unsigned clears;       ///< +28 Times cleared.
            unsigned noMisses;     ///< +2C Times with NO MISS.
            unsigned fullChains;   ///< +30 Times with FULL CHAIN.
            int medal;             ///< +34 Best result above S: 0 none, 1 S+, 2 S++.
            unsigned perfects;     ///< +38 Times with PERFECT.
        } chart;                   ///< For #REC_CHART. Counts of a chart.
        /** #REC_BEST: best values of a chart, each with the time it was set, in seconds since 1970. */
        struct {
            int unused20;          ///< Nothing uses it.
            unsigned score;        ///< +24 Best score, 1,000,000 at most.
            int scoreTime;         ///< +28 When #score was set.
            unsigned chain;        ///< +2C Longest chain.
            int chainTime;         ///< +30 When #chain was set.
            unsigned secondScore;  ///< +34 The best score again. Nothing shows it.
            int secondTime;        ///< +38 When #secondScore was set.
            int unused3C[4];       ///< Nothing uses it.
            unsigned adlibs;       ///< +4C Most AD-LIBs hit.
            int adlibTime;         ///< +50 When #adlibs was set.
        } best;                    ///< For #REC_BEST. Best values of a chart.
    };                             ///< The values, by #RecordKind.
};
/** A row of CNesysCommTask::records. 96 bytes. */
struct RecordRow {
    RecordEntry entry;             ///< The record.
    int save;                      ///< +58 A #SaveState.
};

/** What the player gets for a place in an event. 72 bytes. The server decides about it. */
struct CardReward {
    char unknown00[0x44];          ///< The card's number, then from +14 numbers: event, two places, award, kind of
                                   ///< ranking, title, avatar, item and how many, coins, song, navigator. Only the
                                   ///< screen for event rewards uses them, which our program leaves out.
    int waiting;                   ///< +44 Not 0 until the player has been shown it.
};

/** A row of CNesysCommTask::eventRewards. 76 bytes. */
struct EventRewardRow : CardReward {
    int save;                      ///< +48 A #SaveState.
};

/** The player's coins, GrooveCoin. 32 bytes. */
struct CoinRow {
    char unknown00[0x14];          ///< Number of the card in the server's answer. Nothing in the decompiled source
                                   ///< uses it.
    int balance;                   ///< +14 Coins to spend. `current`.
    unsigned earned;               ///< +18 Coins ever earned. `total`.
    unsigned total;                ///< +1C Despite the name the coins of this month, `monthly`. The program only adds
                                   ///< to it, so the server has to set it back.
};

/** The player's trophies. 28 bytes. */
struct TrophyRow {
    char unknown00[0x14];          ///< Number of the card in the server's answer. Nothing in the decompiled source
                                   ///< uses it.
    int count;                     ///< +14 Number of trophies. Only the server gives them. Our program counts one for
                                   ///< every chart that has been cleared.
    int unknown18;                 ///< #SAVE_SENT after the server's answer. Nothing reads it.
};

/** A message that the player owns, for linked games. 32 bytes. */
struct MessageRow {
    char unknown00[0x18];          ///< Number of the card, and at +14 the place in the player's list.
    int id;                        ///< +18 Message id, see MessageData.
    int unknown1C;                 ///< #SAVE_SENT after the server's answer. Nothing reads it.
};

/** Opponents from one region that the player has met in event games. 36 bytes. */
struct RegionEntry {
    char unknown00[0x14];          ///< Number of the card in the server's answer. Nothing in the decompiled source
                                   ///< uses it.
    int region;                    ///< +14 0 to 46 are the prefectures 1 to 47, 47 to 55 other countries. `cond_id`.
    int met;                       ///< +18 Opponents met. `value_i1`.
    int value1C;                   ///< +1C `value_i2`. The titles read it, but no rule uses it.
    int value20;                   ///< +20 `value_i3`. The titles read it, but no rule uses it.
};
/** A row of CNesysCommTask::regions. 40 bytes. */
struct RegionRow {
    RegionEntry entry;             ///< The region.
    int save;                      ///< +24 A #SaveState.
};

/**
 * Keys that the player has put into a reward of the unlock shop. 48 bytes.
 *
 * Only the shop uses these rows, which our program leaves out. The names of the fields are misleading.
 */
struct UnlockRow {
    char unknown00[0x14];          ///< Number of the card in the server's answer. Nothing in the decompiled source
                                   ///< uses it.
    int song;                      ///< +14 Despite the name the id of the reward, UnlockRewardRow. `reward_id`.
    int keys;                      ///< +18 Keys put in so far. `key_num`.
    int value;                     ///< +1C How often the player has got the reward. `reward_count`.
    int unknown20;                 ///< `expired_flag`. Nothing in the decompiled source uses it.
    int isOpen;                    ///< +24 1 when the reward was withdrawn and the keys were given back. `cash_flag`.
    int unknown28;                 ///< `use_flag`. Nothing in the decompiled source uses it.
    int save;                      ///< +2C A #SaveState.
};

/** What the network says about a song. 696 bytes. */
struct MusicEntry {
    int id;                        ///< Song id in the server's answer. 0 in CNesysCommTask::music, where the index is
                                   ///< the id.
    char unknown004[0x2A8];        ///< Texts in the server's answer: title, artist, first and last day. Not copied
                                   ///< to CNesysCommTask::music.
    int isNew;                     ///< +2AC Not 0 for a new song. `new_flag`.
    int isOpen;                    ///< +2B0 Not 0 when the song can be played. `use_flag`.
    int isPushed;                  ///< +2B4 Not 0 for a recommended song. `calc_flag`.
};

/** A row of CNesysCommTask::music. 704 bytes. */
struct MusicRow {
    MusicEntry entry;              ///< What the network says.
    bool hasExtra;                 ///< +2B8 The song's Extra chart is released. From the list `music_extra`.
    bool isEarly;                  ///< +2B9 The song can be played although it is not open yet. From the list
                                   ///< `music_aou`.
    int isListed;                  ///< +2BC 1 when the server's answer names the song. Nothing reads it.
};

/** Whether a song has an Extra chart to play. */
enum ExtraChart {
    EXTRA_NONE,                    ///< No Extra chart, or not released.
    EXTRA_LOCKED,                  ///< There is one. It needs S on Simple, Normal and Hard first.
    EXTRA_OPEN                     ///< It can be played.
};

/** A song offered in the song list. 8 bytes. */
struct SongChoice {
    int id;                        ///< Song id.
    bool isNew;                    ///< +4 Shown as new.
    bool isPushed;                 ///< +5 Recommended by the network.
    bool isMarked;                 ///< +6 In the list of marked songs, see CNesysCommTask::SongMark().
};

/** An owned thing offered in a menu. 12 bytes. */
struct OwnedChoice {
    int id;                        ///< Id of the thing.
    int count;                     ///< +4 Items only: how many are left. 0 for everything else.
    bool isNew;                    ///< +8 Shown as new.
};

/** A player's place in a ranking. 240 bytes. */
struct RankingRow {
    int place;                     ///< +00 Place, from 1. 0 for none.
    char unknown04[236];           ///< The rest of the answer, such as +19 name, +48 score (64 bits), +5C shop and
                                   ///< +80 prefecture. Only the ranking screen uses it, which our program leaves out.
};
/**
 * A song's place in the ranking of the most played songs. 672 bytes.
 *
 * It has nothing to do with regions. `selectmusic.cpp` calls the same row SongRanking, with the song's id at +008.
 */
struct RegionRankingRow {
    char unknown00[672];           ///< The whole row, see above.
};
/**
 * What a ranking is about. 84 bytes.
 *
 * Only the ranking screen uses it, which our program leaves out.
 */
struct RankingInfo {
    char unknown00[84];            ///< Name of the table, +21 first and +35 last day as texts, +4C state, +50 number of
                                   ///< rows.
};

/**
 * A reward of the unlock shop. 124 bytes. The player gets it for keys.
 *
 * Only the shop uses it, which our program leaves out.
 */
struct UnlockRewardRow {
    char unknown00[124];           ///< id, +04 kind, +08 to +57 first and last day as texts, +58 id and +5C number
                                   ///< of what one gets, +60 keys needed, +64 still offered, +68 shown, +6C limited,
                                   ///< +70 and +74 first and last second since 1970, +78 #SaveState.
};

/** A chart played in this game. 8 bytes. The server counts them for its ranking of songs. */
struct StagePlayed {
    int song;                      ///< Song id.
    int difficulty;                ///< Difficulty.
};

/** Name and account of a card. 1136 bytes. */
struct CardData {
    char card[17];                 ///< +000 Number of the card: 16 characters and a zero.
    char name[33];                 ///< +011 The player's name, in UTF-8. `NO NAME` without a player.
    char unknown032[2];            ///< Fills up to the next number.
    int unknown034;                ///< `score_i1`. 0 for a card made by this game. Nothing reads it.
    char unknown038[0x404];        ///< A text of up to 1024 characters, `achieve_status`. Nothing uses it.
    int unknown43C;                ///< `fcol1`. 0 for a card made by this game. Nothing reads it.
    int unknown440;                ///< `fcol2`. 0 for a card made by this game. Nothing reads it.
    unsigned version;              ///< +444 The game's version at the last visit, see JudgeConfig::VersionNumber().
    char unknown448[0x28];         ///< When the card was made and changed last, two texts. Nothing in the
                                   ///< decompiled source uses it.
};

/**
 * What the card did in another game that has a campaign together with this one. 32 bytes.
 *
 * Only GivePresents() uses it, and only while the operator runs such a campaign.
 */
struct CardEvent {
    int value00[2];                ///< The first is not 0 when the card was used in that game. The second is not
                                   ///< copied from the server's answer.
    int value08;                   ///< Comes from the server. Nothing in the decompiled source reads it.
    int value0C;                   ///< Compared with Campaign::version, which must not be higher.
    char unknown10[16];            ///< Unknown. Nothing in the decompiled source uses it.
};

/** Where the song list was left. 6 bytes. */
struct SongPlace {
    unsigned short folder;         ///< Despite the name the tab of the song list, a #SongSort.
    unsigned short song;           ///< Song id, 65535 for none. In the random list the id of the row.
    unsigned short difficulty;     ///< Difficulty.
};

/** The player's stamp card. 16 bytes. Only the stamp screen uses it, which our program leaves out. */
struct Stamps {
    int value[4];                  ///< The first two are the time of the last stamp as a `FILETIME`, in local time. The
                                   ///< third is the number of stamps. Nothing uses the fourth.
};

/**
 * Small values that the card stores as one block. 280 bytes.
 *
 * CNesysCommTask::PackExtra() writes them, CNesysCommTask::TakeExtra() reads them.
 */
struct CardExtra {
    SongPlace place;               ///< +000 Where the song list was left.
    unsigned hits[17];             ///< +008 Notes hit, by #MarkKind. #MARK_ADLIB counts bright taps, see IsBrightTap().
                                   ///< The hints in the song stop at 10. 99,999,999 at most.
    unsigned plays;                ///< +04C Games started, this one included.
    unsigned volume;               ///< +050 Volume of the headphones, in percent.
    int vibration;                 ///< +054 Strength of the boosters' motors, 0 to 3. -1 takes ScoreRule::vibration.
    int vibrationChanges;          ///< +058 How often the player has set it. Nothing but the counting reads it.
    int sorting;                   ///< +05C Despite the name whether the song was chosen in the recommended folder of
                                   ///< the first tab: 1 yes, 0 no.
    int unknown060;                ///< Is stored and read, but nothing uses it.
    int recent[40];                ///< +064 Ids of the last songs played, the newest first. 0 for none. Nothing but
                                   ///< CNesysCommTask::AddRecent() reads it.
    int unknown104;                ///< Unknown. Not stored on the card. Nothing in the decompiled source uses it.
    Stamps stamps;                 ///< +108 The stamp card.
};

/**
 * An event game against others, for the server. 84 bytes.
 *
 * CNesysCommTask::LogGame() fills it. It is sent when the game ends.
 */
struct PlayLog {
    char title[20];                ///< +00 Despite the name the number of the card.
    int kind;                      ///< +14 Despite the name the id of the event. -1 for no game to send.
    int value18;                   ///< Number of the match, LinkSetup::EventGame(). `matching_id`.
    int value1C;                   ///< Always 0. `class_id`.
    int value20;                   ///< CGameData::unknownD2C. `group_id`.
    unsigned score;                ///< +24 Score of all songs together.
    int unknown28;                 ///< +28 Sum of PlayResult::unknown6C, the points in the match. `result_star`.
    int unknown2C;                 ///< +2C PlayResult::unknown74 of the last song: opponents ahead, so 0 is first.
                                   ///< `result_rank`.
    int song[3];                   ///< +30 Songs in the order played.
    int difficulty[3];             ///< +3C Their difficulties.
    int item[3];                   ///< +48 The items used.
};

/**
 * The player's records, unlocks and settings, and the task that exchanges them with the network. 3008 bytes.
 *
 * Made at the start of the program, never removed. In most files it is called Session. The @ref session.h "file's page"
 * explains how the data moves.
 *
 * It also draws the **saving sign**, a small movie that tells the player that data is being sent. Only the save at the
 * end of a game shows it, see SaveChoices().
 *
 * Most functions here read or write one value of one row. They all behave the same way:
 * - A getter gives 0 while the task is not ready and for a song, chart or thing that does not exist.
 * - A setter does nothing in these cases. If it belongs to #records, it also marks the row with #SAVE_CHANGED. The
 *   setters for #owned do not, their callers use OwnedChanged().
 */
class CNesysCommTask : public gw::GWTask, public Anim::IFrameLabelHandler {
public:
    /**
     * One request to the network. 24 bytes, more in the derived classes.
     *
     * CNesysCommTask keeps them in a queue and works on the first one only, see StepRequests(). The original has a
     * class for each kind. None of them is decompiled. The numbers are those that RequestState() takes:
     *
     * | #id | Original class | Sent by | What it does | Our program |
     * |---|---|---|---|---|
     * | 0 | `ProcessCardSelect` | RequestCardSelect() | Looks the card up and locks it | Reads `arcade.sav` |
     * | 1 | `ProcessCardInsert` | RequestCardInsert() | Stores a new card | Writes `arcade.sav` |
     * | 2 | `ProcessCardReissue` | RequestCardUnlock() | Moves the records to a replaced card | Nothing |
     * | 3 | `ProcessCardUpdate` | RequestCardReissue() | Stores name and version of the card | Writes `arcade.sav` |
     * | 4 | `ProcessCardLock` | RequestCardUpdate() | Renews the lock during a game | Writes `arcade.sav` |
     * | 5 | `ProcessCardUnlock` | RequestCardLock() | Frees the card for other cabinets | Nothing |
     * | 6 | `ProcessRankingSelectAll` | RequestRankings() | Gets the rankings | Refused |
     * | 7 | `ProcessUnlockRewardSelectAll` | RequestUnlockRewards() | Gets the rewards of the shop | Refused |
     * | 8 | `ProcessStartGame` | StartGame() | Reports that a game starts | Nothing, ProcessGameStart |
     * | 9 | `ProcessSendSelectGameType` | ChooseGame() | Reports the kind of game | Nothing, ProcessGameKind |
     * | 10 | `ProcessSavePlayerData` | SaveChoices() | Sends all changed rows | Nothing, ProcessGameEnd |
     * | 11 | `ProcessFinishGame` | RequestFinish() | Frees the card and forgets the player | Writes `arcade.sav` |
     * | 12 | `ProcessMusicSelectAll` | RequestMusic() | Gets the list of open songs | Refused |
     * | 13 | `ProcessReceiveCardDetail` | RequestCardDetail() | Gets all records of the card | Nothing |
     */
    class Process {
    public:
        /** Leaves everything unset. Only the original's own request classes need it. */
        // EXTERN: GC471 0x006212a0 ??0Process@CNesysCommTask@@QAE@XZ
        Process();
        /**
         * Fills in the values. #state starts at 0, and the original's request classes then set it to 1.
         * @param newId        Number of the request, #id.
         * @param newResult    Which text the sign ends with, #result.
         * @param newShowBusy  Whether the saving sign appears, #showBusy.
         * @param newShowEnd   #showEnd, which has no effect.
         */
        // EXTERN: GC471 0x006212c0 ??0Process@CNesysCommTask@@QAE@HH_N0@Z
        Process(int newId, int newResult, bool newShowBusy, bool newShowEnd);
        /** Nothing to do here. The derived classes have their own data. */
        // EXTERN: GC471 0x00421ac0 ??_GProcess@CNesysCommTask@@UAEPAXI@Z
        virtual ~Process();
        /**
         * Does the next step. StepRequests() calls it once per frame.
         *
         * The original's requests send a message, wait up to 45 seconds for the answer and put it into the tables.
         * @param owner  The task with the player's data.
         * @return Not 0 to go on in the next frame, 0 when it is over. #state then says how it ended.
         */
        virtual int Step(CNesysCommTask* owner) = 0;
        /** Number of the request, #id. */
        int Id();
        /** Which text the sign ends with, #result. */
        int Result();
        /** Whether the saving sign appears for this request. */
        bool ShowsBusy();
        /** #showEnd, which has no effect. */
        bool ShowsEnd();
        /** How far it is, #state. */
        int State();

        int id;                    ///< +04 Number of the request, 0 to 13. See the table above. Our program does not
                                   ///< always use the original's numbers.
        int result;                ///< +08 Not a result, but the group of texts for the sign: 0 for storing, 1 for
                                   ///< reading. Fixed for each class.
        bool showBusy;             ///< +0C The saving sign appears.
        bool showEnd;              ///< +0D True only for the save at the end of a game. StartSign() ignores it.
        int state;                 ///< +10 0 not begun, 1 at work, 2 done, 3 failed.
        float timeLeft;            ///< +14 Seconds left for an answer, from 45 on. The request fails at 0. Our program
                                   ///< leaves it at 0.
    };

    /** Makes the task without a player. It is not ready before Reset(). */
    CNesysCommTask();
    /** Nothing to do by hand. Requests that are left are not deleted. */
    // EXTERN: GC471 0x00414dc0 ??_GCNesysCommTask@@UAEPAXI@Z
    virtual ~CNesysCommTask();
    /** Begins to load the movie of the saving sign, for Region() 0 the Japanese one, otherwise the English one. */
    virtual void Init();
    /** Makes the saving sign when its movie is loaded. After that it works on the requests, see StepRequests(). */
    virtual void Update();
    /** Draws the saving sign over everything else, at order 1700. */
    virtual void Draw();
    /** Gives the sign's movie back. */
    virtual void Term();
    /**
     * Shows the current text when the sign has opened, at the label `tg_save_start` of its movie.
     * @param clip   The movie that reached a label. Not used.
     * @param frame  The frame with the label's name.
     * @quirk Any movie with this label would do it. The label `tg_save_end` is looked for as well, without any effect.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    // The session. For a guest it is ready too, but nothing is stored on a card.
    /** Whether the tables can be used. True from the first Reset() on, also for a guest. */
    // EXTERN: GC471 0x00414da0
    bool IsReady();
    /**
     * Whether somebody plays with a card. False for a guest.
     *
     * In the original it becomes true for every card that the server accepts, also for a new one. Our program does that
     * only for a card with a save.
     */
    // EXTERN: GC471 0x00416b50
    bool SignedIn();
    /** Whether the server has opened a session for the card, so that it can be used on this cabinet. */
    // EXTERN: GC471 0x004498a0
    bool IsAllowed();
    /** Whether the server does not know the card yet, so that the player has to enter a name. */
    // EXTERN: GC471 0x00416b70
    bool IsCardNew();
    /**
     * Despite the name: whether the card replaces an older one, whose records have to be moved to it first.
     *
     * RequestCardUnlock() does that. Never true in our program.
     */
    // EXTERN: GC471 0x00416b90
    bool IsCardLocked();
    /** Whether the server has accepted the card. DropCard() then has to free it with RequestCardLock(). */
    // EXTERN: GC471 0x00416bb0
    bool HasCardData();
    /** Whether the card had no record at all. The first game is then free, and the player gets coins and items. */
    // EXTERN: GC471 0x0041a0e0
    bool IsFirstVisit();
    /**
     * Drops all requests, forgets the player and all lists of the network, and makes the task ready.
     * @return Always true.
     * @effects Deletes the requests. The start of the program calls it once, after the first tasks are made.
     */
    bool Reset();
    /**
     * Forgets the player: all tables are then those of an empty guest.
     *
     * The lists of songs stay as they are until ListSongs().
     * @param withCard  False keeps the card's number and #hasCardData, so that RequestCardLock() still works.
     * @callers The start screen's Begin() and DropCard(), Reset()
     */
    void Forget(bool withCard);
    /**
     * Empties name and version in #card. The name becomes `NO NAME`.
     * @param withCard  True also forgets the card's number and #hasCardData.
     * @callers Forget()
     */
    void Clear(bool withCard);
    /** Whether the saving sign still shows a text. Screens wait until it is gone. */
    bool IsBusy();
    /**
     * How far a request is.
     *
     * A finished request stays in the queue for one frame only. So 2 and 3 have to be caught in that frame, and most
     * screens wait for 4.
     * @param id  Number of the request, Process::id.
     * @return Process::state of the first such request: 1 at work, 2 done, 3 failed. 4 if there is none, also when it
     *         has ended or was never sent.
     * @callers GameStarted(), RequestDone(), WaitInsert(), WaitReissue(), ChoicesSaved(), WaitGoodbye(),
     *          CGameTask::Update()
     */
    int RequestState(int id);
    /** Whether the network is there, CGameData::online. Our program always says yes, because it answers itself. */
    bool IsOnline();

    // Requests to the network. Not decompiled. The original's return false when they could not be sent, for instance
    // offline. Those for the card are answered by port/flow/saves.cpp, the others by port/flow/requests.cpp.
    /**
     * Asks for all records of the card: tables, small values, and the place in a running event.
     *
     * Our program has them already.
     * @return True when the request is on its way. False without a card.
     * @callers RequestDetail()
     */
    // EXTERN: GC471 0x00627f80
    bool RequestCardDetail();
    /**
     * Despite the name locks the card again, so that no other cabinet can use it (`ProcessCardLock`).
     *
     * Our program takes the chance to write the save file.
     * @return True when the request is on its way, in our program when the file was written. False without a card.
     * @callers AddResult(), after every song
     */
    // EXTERN: GC471 0x00628080
    bool RequestCardUpdate();
    /**
     * Despite the name only stores a new name for a known card (`ProcessCardUpdate`).
     *
     * Our program does the same as RequestCardInsert() and so starts the card over. It never gets here, because
     * IsCardLocked() is always false.
     * @param newName  The name, in UTF-8.
     * @param b        For CardData::unknown034. Always 0.
     * @param c        For CardData::unknown43C. Always 0.
     * @param d        The game's version, for CardData::version.
     * @return True when the request is on its way. False without a card.
     * @callers SendReissue()
     */
    // EXTERN: GC471 0x00628180
    bool RequestCardReissue(const char* newName, int b, int c, int d);
    /**
     * Despite the name has the server move the records to a card that replaces an older one (`ProcessCardReissue`).
     *
     * Our program does nothing and says yes.
     * @return True when the request is on its way. False unless IsCardLocked().
     * @callers RequestUnlock()
     */
    // EXTERN: GC471 0x00628290
    bool RequestCardUnlock();
    /**
     * Stores a new card with its name.
     *
     * Our program makes a card that owns everything and writes it to the save file.
     * @param newName  The name, in UTF-8. NULL is refused.
     * @param b        For CardData::unknown034. Always 0.
     * @param c        For CardData::unknown43C. Always 0.
     * @param d        The game's version, for CardData::version. Our program ignores it.
     * @return True when the request is on its way. The original also refuses unless IsCardNew().
     * @callers SendInsert()
     */
    // EXTERN: GC471 0x006283a0
    bool RequestCardInsert(const char* newName, int b, int c, int d);
    /**
     * Looks a card up.
     *
     * The answer sets #cardNew, #cardLocked, #hasCardData, #signedIn and #unknown060. For a known card it also brings
     * the name, the places in two rankings, what the player wears and the totals. It ends with a lock on the card.
     *
     * Our program reads the save file at once. Without one it sets only #cardNew. A file that cannot be read is
     * renamed, and the card is a new one.
     * @param newCard  Number of the card, 16 characters. NULL is refused.
     * @return True when the request is on its way.
     * @callers RequestCard()
     */
    // EXTERN: GC471 0x006284d0
    bool RequestCardSelect(const char* newCard);
    /**
     * Despite the name frees the card, so that other cabinets can use it (`ProcessCardUnlock`).
     *
     * If nothing is locked, the original calls Forget() instead. Our program does nothing and says yes.
     * @return True, even if the request could not be sent. False only while the task is not ready.
     * @callers DropCard()
     */
    // EXTERN: GC471 0x006286c0
    bool RequestCardLock();
    /**
     * Ends the player's visit. The original reports it, frees the card and then forgets the player.
     *
     * Our program only writes the save file. The player is forgotten when the next start screen begins.
     * @return True when the request is on its way, also for a guest. In our program true when the file was written, and
     *         false for a guest.
     * @callers EndSession()
     */
    // EXTERN: GC471 0x00658210
    bool RequestFinish();
    /**
     * Asks for the rewards of the unlock shop, unless the last answer is less than 15 minutes old.
     * @return True when the request is on its way or not needed. Our program always says false.
     * @callers BeginLoop()
     */
    // EXTERN: GC471 0x00656960
    bool RequestUnlockRewards();
    /**
     * Asks for all rankings, unless the last answer is less than an hour old.
     * @return True when the request is on its way or not needed. Our program always says false.
     * @callers BeginLoop()
     */
    // EXTERN: GC471 0x00656df0
    bool RequestRankings();
    /**
     * Asks which songs are open, unless the last answer is less than 11 minutes old.
     *
     * The answer replaces #music as a whole: a song it does not name is closed.
     * @return True when the request is on its way or not needed. Our program always says false. It opens every song
     *         whose files are there, see ListSongs().
     * @callers BeginLoop()
     */
    // EXTERN: GC471 0x00657290
    bool RequestMusic();
    /**
     * Counts the game in CardExtra::plays, then reports it to the network.
     * @return True when the report is on its way.
     * @callers StartGame(), a step of the start screen
     */
    bool StartGame();
    /**
     * Keeps what the player chose and sends all changed rows, request 10.
     *
     * With a card and outside the tournament mode this shows the saving sign.
     * @param avatar     Avatar id.
     * @param title      Title id.
     * @param navigator  Navigator id.
     * @param place      Where the song list was left. Ignored in an event game.
     * @param sorting    For CardExtra::sorting. Ignored in an event game.
     * @return True when the save is on its way.
     * @effects Also stores the game's version and the number of trophies the player has now seen.
     * @callers SaveChoices(), a step of the game over screen
     */
    bool SaveChoices(int avatar, int title, int navigator, const SongPlace* place, int sorting);
    /**
     * Lists the songs for this player, then reports the kind of game to the network, request 9.
     *
     * The tutorial and the demo need neither.
     * @param kind  CGameData::controllers, 0 to 6.
     * @return True when the report is on its way or not needed. False for 7 and more.
     * @callers CGameTask::Update()
     */
    bool ChooseGame(int kind);

    // The player
    /** The player's name in UTF-8, `NO NAME` for a guest. */
    const char* Name();
    /**
     * Copies the first 8 bytes of the name.
     * @param[out] out  9 bytes. Left as it is for a guest.
     * @callers ShowPlayer()
     */
    void CopyName(char* out);
    /**
     * Copies the number of the card.
     * @param[out] out  17 bytes. Empty for a guest. NULL copies nothing.
     * @return Whether somebody plays with a card.
     * @callers CGameTask::Update()
     */
    bool CopyCard(char* out);
    /** The game's version at the card's last visit, major * 10000 + minor * 100 + sub. 0 for a guest. */
    unsigned SavedVersion();
    /**
     * Sets the version on the card. Called by SaveChoices().
     * @param version  The version, as SavedVersion() gives it.
     */
    void SetSavedVersion(unsigned version);
    /**
     * Copies name, avatar and title of the card to a player of this game.
     * @param[out] player  The player. Unchanged for a guest.
     * @return True with a card.
     * @callers CPlayerData::FillFromSession()
     */
    bool Describe(CPlayerData* player);
    /**
     * One of four entries about the card in games that have a campaign together with this one, see CardEvent.
     * @param index  0 to 3. The program only asks for 0.
     * @return The entry, or NULL for another index.
     * @callers GivePresents()
     */
    CardEvent* EventOf(int index);

    // What is worn. Setters also mark the row for saving
    /** Avatar id on the card. */
    int AvatarId();
    /** Title id on the card. */
    int TitleId();
    /** Look of the ring around the target, RecordEntry::guide. CTuneGameManager::DrawHud() takes 3 for 0. */
    int GuideKind();
    /**
     * Whether the song shows its bursts, RecordEntry::look: 2 no, 0 and 1 yes.
     * @callers CTuneGameManager::Draw(), CTuneGameManager::DrawHud()
     * @quirk Both callers leave a variable unset for any other value.
     */
    int Kind();
    /** Tap sounds used last. */
    int SoundId();
    /**
     * Sets the avatar on the card.
     * @param id  Avatar id.
     */
    void SetAvatarId(int id);
    /**
     * Sets the title on the card.
     * @param id  Title id.
     */
    void SetTitleId(int id);
    /**
     * Sets the tap sounds on the card. Called by AddResult().
     * @param id  Id of the set.
     */
    void SetSoundId(int id);
    /** Puts title 0 on the card if this version of the game does not have the title it wears. */
    void DropDisabledTitle();
    /** Puts avatar 0 on the card if this version of the game does not have the avatar it wears. */
    void DropDisabledAvatar();

    // Totals
    /** Navigator of the last game. */
    int LastNavigator();
    /** Opponents beaten in linked games. Counts for titles. */
    unsigned LocalWinsNow();
    /** The same number again, see RecordEntry::localWins. */
    unsigned LocalWins();
    /** Opponents beaten in event games. Counts for titles. */
    unsigned OnlineWinsNow();
    /** Despite the name all opponents in event games. */
    unsigned OnlineWins();
    /** Trophies at the end of the last game. Rewards beyond them are still to be given. */
    unsigned TrophiesSeen();
    /**
     * Sets the navigator of the last game.
     * @param id  Navigator id.
     */
    void SetLastNavigator(int id);
    /**
     * Sets the opponents beaten in linked games.
     * @param value  The number, cut to 999,999,999.
     */
    void SetLocalWinsNow(unsigned value);
    /**
     * Sets the second copy of that number.
     * @param value  The number, cut to 999,999,999.
     */
    void SetLocalWins(unsigned value);
    /**
     * Sets the opponents beaten in event games.
     * @param value  The number, cut to 999,999,999.
     */
    void SetOnlineWinsNow(unsigned value);
    /**
     * Sets the number of all opponents in event games.
     * @param value  The number, cut to 999,999,999.
     */
    void SetOnlineWins(unsigned value);
    /**
     * Sets the trophies whose rewards the player has seen.
     * @param value  The number, cut to 999,999,999.
     */
    void SetTrophiesSeen(unsigned value);
    /** Songs in a row with NO MISS. A song starts counting from here. */
    int NoMissRun();
    /**
     * Sets the run of songs with NO MISS.
     * @param value  The number.
     */
    void SetNoMissRun(int value);
    /** Prefectures of Japan played in, a bit for each. Bit 1 is prefecture 1. */
    unsigned __int64 Regions();
    /**
     * Sets the prefectures played in.
     * @param bits  All prefectures so far, as Regions() gives them.
     */
    void SetRegions(unsigned __int64 bits);
    /** Songs cleared with any item. */
    int ItemClears();
    /** Songs cleared with MIRROR, item 4. */
    int ItemClears4();
    /** Songs cleared with NO WAY, item 5. */
    int ItemClears5();
    /** Songs cleared with REVERSE, item 6. */
    int ItemClears6();
    /** Songs cleared with HIDDEN, item 7. */
    int ItemClears7();
    /** Songs cleared with SUDDEN, item 8. */
    int ItemClears8();
    /** Songs cleared with JUST, item 9. */
    int ItemClears9();
    /** Songs cleared with STEALTH, item 10. */
    int ItemClears10();
    /** Songs cleared with NOTHING, item 12. */
    int ItemClears12();
    /** Songs cleared with IMPOSSIBLE, item 13. */
    int ItemClears13();
    /**
     * Sets the songs cleared with any item.
     * @param value  The number.
     */
    void SetItemClears(unsigned value);
    /**
     * Sets the songs cleared with MIRROR.
     * @param value  The number.
     */
    void SetItemClears4(int value);
    /**
     * Sets the songs cleared with NO WAY.
     * @param value  The number.
     */
    void SetItemClears5(int value);
    /**
     * Sets the songs cleared with REVERSE.
     * @param value  The number.
     */
    void SetItemClears6(int value);
    /**
     * Sets the songs cleared with HIDDEN.
     * @param value  The number.
     */
    void SetItemClears7(int value);
    /**
     * Sets the songs cleared with SUDDEN.
     * @param value  The number.
     */
    void SetItemClears8(int value);
    /**
     * Sets the songs cleared with JUST.
     * @param value  The number.
     */
    void SetItemClears9(int value);
    /**
     * Sets the songs cleared with STEALTH.
     * @param value  The number.
     */
    void SetItemClears10(int value);
    /**
     * Sets the songs cleared with NOTHING.
     * @param value  The number.
     */
    void SetItemClears12(int value);
    /**
     * Sets the songs cleared with IMPOSSIBLE.
     * @param value  The number.
     */
    void SetItemClears13(int value);
    /** Games the player has played in the running event. */
    int EventPlays();
    /** The player's points in the running event. */
    unsigned EventPoints();
    /**
     * Sets the games played in the event.
     * @param value  The number.
     */
    void SetEventPlays(int value);
    /**
     * Sets the points in the event.
     * @param value  The number.
     */
    void SetEventPoints(int value);

    // Songs
    /**
     * Skin used last for a song.
     * @param song  Song id.
     * @return Skin id, 0 for the default.
     */
    int SongSkin(int song);
    /**
     * Whether the player has won the song. Only songs with a SongData::price need it.
     * @param song  Song id.
     * @return 1 or 0.
     */
    int IsSongBought(int song);
    /**
     * Whether a song is new and the player has not played it yet.
     * @param song  Song id.
     * @return 1 or 0.
     */
    int IsSongNew(int song);
    /**
     * Whether the song belongs into the list of marked songs. Only the server can set it.
     * @param song  Song id.
     * @return 1 for a marked song.
     */
    int SongMark(int song);
    /**
     * Sets the skin used last for a song.
     * @param song  Song id.
     * @param skin  Skin id.
     */
    void SetSongSkin(int song, int skin);
    /**
     * Notes whether the player has won a song.
     * @param song   Song id.
     * @param value  1 or 0.
     */
    void SetSongBought(int song, int value);
    /**
     * Notes whether a song is new for the player.
     * @param song   Song id.
     * @param value  1 or 0.
     */
    void SetSongNew(int song, int value);
    /**
     * Gives the player a song for good and marks it as new. Takes no coins, despite the name.
     * @param song  Song id. Nothing happens if the player has it already.
     * @callers GiveEntryBonus()
     */
    void BuySong(int song);

    // Charts, by song and difficulty
    /**
     * Best rank of a chart.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @return 0 S, 1 A, 2 B, 3 C, 4 D, 5 E, and 6 when it was never played.
     */
    int BestRank(int song, int difficulty);
    /**
     * How often a chart was played.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @return Number of times.
     */
    unsigned PlayCount(int song, int difficulty);
    /**
     * How often a chart was cleared.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @return Number of times.
     */
    unsigned ClearCount(int song, int difficulty);
    /**
     * How often a chart was played with NO MISS.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @return Number of times.
     */
    unsigned NoMissCount(int song, int difficulty);
    /**
     * How often a chart was played with a FULL CHAIN.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @return Number of times.
     */
    unsigned FullChainCount(int song, int difficulty);
    /**
     * How often a chart was played with a PERFECT.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @return Number of times.
     */
    unsigned PerfectCount(int song, int difficulty);
    /**
     * Best result of a chart above S, see PlayResult::medal.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @return 0 none, 1 S+, 2 S++.
     */
    int BestMedal(int song, int difficulty);
    /**
     * Best score of a chart.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @return 0 to 1,000,000.
     */
    unsigned BestScore(int song, int difficulty);
    /**
     * Longest chain on a chart.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @return Number of hits.
     */
    unsigned BestChain(int song, int difficulty);
    /**
     * A second copy of the best score. Only AddResult() reads it, to keep it up to date.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @return 0 to 1,000,000.
     */
    unsigned SecondScore(int song, int difficulty);
    /**
     * Most AD-LIBs hit on a chart.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @return Number of AD-LIBs.
     */
    unsigned BestAdlibs(int song, int difficulty);
    /**
     * Sets the best rank of a chart.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @param value       0 S to 5 E.
     */
    void SetBestRank(int song, int difficulty, int value);
    /**
     * Sets how often a chart was played.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @param value       The number, cut to 999,999,999.
     */
    void SetPlayCount(int song, int difficulty, unsigned value);
    /**
     * Sets how often a chart was cleared.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @param value       The number, cut to 999,999,999.
     */
    void SetClearCount(int song, int difficulty, unsigned value);
    /**
     * Sets how often a chart was played with NO MISS.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @param value       The number, cut to 999,999,999.
     */
    void SetNoMissCount(int song, int difficulty, unsigned value);
    /**
     * Sets how often a chart was played with a FULL CHAIN.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @param value       The number, cut to 999,999,999.
     */
    void SetFullChainCount(int song, int difficulty, unsigned value);
    /**
     * Sets how often a chart was played with a PERFECT.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @param value       The number, cut to 999,999,999.
     */
    void SetPerfectCount(int song, int difficulty, unsigned value);
    /**
     * Sets the best result above S.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @param value       0 none, 1 S+, 2 S++.
     */
    void SetBestMedal(int song, int difficulty, int value);
    /**
     * Sets the best score, and the time.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @param value       The score, cut to 1,000,000.
     */
    void SetBestScore(int song, int difficulty, unsigned value);
    /**
     * Sets the longest chain, and the time.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @param value       The chain, cut to 999,999,999.
     */
    void SetBestChain(int song, int difficulty, unsigned value);
    /**
     * Sets the second copy of the best score, and the time.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @param value       The score, cut to 1,000,000.
     */
    void SetSecondScore(int song, int difficulty, unsigned value);
    /**
     * Sets the most AD-LIBs hit, and the time.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @param value       The number, cut to 999,999,999.
     */
    void SetBestAdlibs(int song, int difficulty, unsigned value);
    /**
     * The rank picture that the menus show for a chart.
     * @param song        Song id.
     * @param difficulty  Difficulty.
     * @return 0 none or not played, 1 E, 2 D, 3 C, 4 B, 5 A, 6 S, 7 S+, 8 S++.
     * @callers ShowOther(), FillItems(), ShowFocus(), SetupScreen()
     */
    int Badge(int song, int difficulty);

    // Which songs can be played
    /**
     * What the network says about a song.
     * @param song  Song id.
     * @return The row, or NULL for an id above the last one.
     * @callers IsMusicPushed(), IsMusicOpen(), IsMusicNew()
     */
    MusicRow* Music(unsigned song);
    /**
     * Whether the network has opened a song, MusicEntry::isOpen.
     * @param song  Song id.
     * @return True for an open song.
     */
    bool IsMusicOpen(unsigned song);
    /**
     * Whether the network recommends a song, MusicEntry::isPushed.
     * @param song  Song id.
     * @return True for a recommended song. Unlike IsMusicNew() also offline.
     */
    bool IsMusicPushed(unsigned song);
    /**
     * Whether the network calls a song new. False when offline.
     * @param song    Song id.
     * @param unused  Not used. Callers pass 0 or 1.
     * @return True for a new song.
     * @callers BuildRows(), ListSongs()
     */
    bool IsMusicNew(unsigned song, int unused);
    /**
     * Whether a song's Extra chart is released, MusicRow::hasExtra. False when offline.
     * @param song  Song id.
     * @return True when it is released.
     */
    bool HasExtra(unsigned song);
    /**
     * Whether a song can be played before it is open, MusicRow::isEarly.
     * @param song  Song id.
     * @return True for such a song.
     */
    bool IsMusicEarly(unsigned song);
    /**
     * Works out which songs, Extra charts and levels this player can choose. Fills #songs, #lockedSongs, #extraStates,
     * #keysFor and #levelLimit.
     *
     * Online, a song that is open goes into #songs if its SongData::price is 0 or the player has won it. With a price
     * below 0 it goes into #lockedSongs, for a player with a card only. With a price above 0 it is left out.
     *
     * An S on a chart opens the next level: the limit starts at 10 and becomes the highest such level plus 1, up to 15.
     * An S on Simple, Normal and Hard opens the Extra chart. In tournament mode all levels and Extra charts are open.
     *
     * Offline, only songs with SongData::offline are listed.
     *
     * Our program first opens every song whose files are there and counts it as won. Afterwards it opens all Extra
     * charts and all levels.
     * @effects Marks new songs that were never played, SetSongNew().
     * @callers ChooseGame()
     * @quirk Offline no Extra chart can be played, although the code means to offer it: HasExtra() is false offline.
     */
    void ListSongs();
    /**
     * Forgets what the network said about songs. Only songs with SongData::offline stay open.
     * @effects Also empties the lists that ListSongs() fills.
     * @callers Reset()
     */
    void ResetMusic();
    /** The songs that the player can choose, by id. */
    // EXTERN: GC471 0x004070a0
    const std::vector<SongChoice>* Songs();
    /** Ids of the songs that are shown as locked, because they have to be won first. */
    // EXTERN: GC471 0x0042a300
    std::vector<int>* LockedSongs();
    /**
     * Unlock keys that the player gets for playing a song, from the campaigns. Choosing it adds them to
     * CGameData::keysEarned.
     * @param song  Song id.
     * @return Number of keys, 0 for none.
     * @callers Leave(), FillItems(), ShowFocus()
     * @quirk The test for a wrong id is one off. The first id after the last song is read from behind the list.
     */
    int KeysFor(unsigned song);
    /**
     * Whether a song's Extra chart can be played.
     * @param song  Song id.
     * @return An #ExtraChart, #EXTRA_NONE for a wrong id.
     * @callers CanPlay(), LockReason(), BuildRows(), ShowFocus() and others in the song list and the song settings
     * @quirk The same wrong test as in KeysFor().
     */
    ExtraChart ExtraState(unsigned song);
    /**
     * Opens or closes a song's Extra chart for the rest of the game.
     * @param song   Song id.
     * @param value  The new state.
     * @callers NoNewExtra()
     * @quirk The same wrong test as in KeysFor().
     */
    void SetExtraState(unsigned song, ExtraChart value);
    /** Highest level that the player may choose, 10 to 15. */
    // EXTERN: GC471 0x0042a4e0
    int LevelLimit();
    /**
     * Sets the highest level. The result screen raises it after an S.
     * @param level  The level, 10 to 15.
     */
    // EXTERN: GC471 0x0042a500
    void SetLevelLimit(int level);

    // Keys put into rewards of the unlock shop. Only the shop uses them, which our program leaves out. The parameter
    // "song" is the id of a reward, not of a song.
    /**
     * Whether a reward was withdrawn and its keys were given back.
     * @param song  Id of the reward.
     * @return 1 when they were given back. 0 if not, and without a row.
     */
    int IsUnlocked(int song);
    /**
     * How often the player has got a reward.
     * @param song  Id of the reward.
     * @return The number, 0 without a row.
     */
    int UnlockValue(int song);
    /**
     * Keys the player has put into a reward.
     * @param song  Id of the reward.
     * @return The number, 0 without a row.
     */
    int KeysUsed(int song);
    /**
     * Adds a row for a reward and marks it for saving.
     * @param song    Id of the reward.
     * @param keys    Keys put in.
     * @param value   How often the player has got it.
     * @param isOpen  1 when the keys were given back.
     * @callers SetUnlocked(), SetUnlockValue(), SetKeysUsed()
     */
    void AddUnlock(int song, int keys, int value, int isOpen);
    /**
     * Notes that a reward was withdrawn and its keys were given back.
     * @param song    Id of the reward. Gets a row if it has none.
     * @param isOpen  1 when they were given back.
     * @quirk If the row already has this value, a second row is added for the same reward. The getters only see the
     *        first one.
     */
    void SetUnlocked(int song, int isOpen);
    /**
     * Sets how often the player has got a reward.
     * @param song   Id of the reward. Gets a row if it has none.
     * @param value  The number.
     * @quirk Adds a second row if nothing changes, like SetUnlocked().
     */
    void SetUnlockValue(int song, int value);
    /**
     * Sets the keys that the player has put into a reward.
     * @param song  Id of the reward. Gets a row if it has none.
     * @param keys  All keys so far.
     * @quirk Adds a second row if nothing changes, like SetUnlocked().
     */
    void SetKeysUsed(int song, int keys);

    // Owned things, by OwnedKind and id
    /**
     * Whether a thing is still shown as new.
     * @param kind  An #OwnedKind.
     * @param id    Id of the thing.
     * @return True until it has been used in a song.
     */
    bool IsNew(int kind, int id);
    /**
     * Whether the player owns a thing. Does not ask if this version of the game has it.
     * @param kind  An #OwnedKind.
     * @param id    Id of the thing.
     * @return True when the player owns it.
     */
    bool IsOwned(int kind, int id);
    /**
     * Notes whether a thing is new. Does not mark the row for saving.
     * @param kind   An #OwnedKind.
     * @param id     Id of the thing.
     * @param value  1 or 0.
     */
    void SetNew(int kind, int id, int value);
    /**
     * Notes whether the player owns a thing. Does not mark the row for saving.
     * @param kind   An #OwnedKind.
     * @param id     Id of the thing.
     * @param value  1 or 0.
     */
    void SetOwned(int kind, int id, int value);
    /**
     * How many of an item the player has.
     * @param id  Item id.
     * @return 0 to 99.
     */
    unsigned GoodsCount(int id);
    /**
     * Sets how many of an item the player has. Does not mark the row for saving.
     * @param id     Item id.
     * @param count  The number, cut to 99.
     */
    void SetGoodsCount(int id, unsigned count);
    /**
     * Uses up one item.
     * @param id  Item id.
     * @return False when there was none left.
     * @callers Finish(), when the song settings are left
     */
    bool UseGoods(int id);
    /**
     * Gives the player some of an item.
     * @param id     Item id.
     * @param count  How many. More than 99 in all are lost.
     * @callers GiveReward(), Decide(), GiveEntryBonus()
     * @quirk Would mark an item as new the first time, but ResetGoods() makes every item owned from the start. So it
     *        only does that if the server says that the player does not own it.
     */
    void GiveGoods(int id, int count);
    /**
     * Gives the player a navigator and marks it as new.
     * @param id  Navigator id.
     */
    void GiveNavigator(int id);
    /**
     * Gives the player a title and marks it as new.
     * @param id  Title id.
     */
    void GiveTitle(int id);
    /**
     * Gives the player an avatar and marks it as new.
     * @param id  Avatar id.
     */
    void GiveAvatar(int id);
    /**
     * Whether the player owns a navigator that this version of the game has.
     * @param id  Navigator id.
     * @return True when both are the case.
     */
    bool HasNavigator(int id);
    /**
     * Whether the player owns a title that this version of the game has.
     * @param id  Title id.
     * @return True when both are the case.
     */
    bool HasTitle(int id);
    /**
     * Whether the player owns an avatar that this version of the game has.
     * @param id  Avatar id.
     * @return True when both are the case.
     */
    bool HasAvatar(int id);
    /**
     * Id in a row of the navigators.
     * @param index  Index of the row.
     * @return The same as the index. 0 for a row without a navigator, and for no row.
     */
    int NavigatorAt(int index);
    /**
     * Id in a row of the tap sounds.
     * @param index  Index of the row.
     * @return The same as the index. 0 for a row without a set, and for no row.
     */
    int SoundsAt(int index);
    /**
     * Id in a row of the titles.
     * @param index  Index of the row.
     * @return The same as the index. 0 for a row without a title, and for no row.
     */
    int TitleAt(int index);
    /**
     * Id in a row of the skins.
     * @param index  Index of the row.
     * @return The same as the index. 0 for a row without a skin, and for no row.
     */
    int SkinAt(int index);
    /**
     * Id in a row of the items.
     * @param index  Index of the row.
     * @return The same as the index. 0 for a row without an item, and for no row.
     */
    int GoodsAt(int index);
    /**
     * Id in a row of the avatars.
     * @param index  Index of the row.
     * @return The same as the index. 0 for a row without an avatar, and for no row.
     */
    int AvatarAt(int index);
    /**
     * Sets the id in a row of the navigators.
     * @param index  Index of the row.
     * @param id     The id.
     */
    void SetNavigatorAt(int index, int id);
    /**
     * Sets the id in a row of the tap sounds.
     * @param index  Index of the row.
     * @param id     The id.
     */
    void SetSoundsAt(int index, int id);
    /**
     * Sets the id in a row of the titles.
     * @param index  Index of the row.
     * @param id     The id.
     */
    void SetTitleAt(int index, int id);
    /**
     * Sets the id in a row of the skins.
     * @param index  Index of the row.
     * @param id     The id.
     */
    void SetSkinAt(int index, int id);
    /**
     * Sets the id in a row of the items.
     * @param index  Index of the row.
     * @param id     The id.
     */
    void SetGoodsAt(int index, int id);
    /**
     * Sets the id in a row of the avatars.
     * @param index  Index of the row.
     * @param id     The id.
     */
    void SetAvatarAt(int index, int id);
    // These fill a list for a menu.
    /**
     * Lists the navigators the player owns and the game has.
     * @param[out] out  Emptied, then filled by id.
     */
    void ListNavigators(std::vector<OwnedChoice>* out);
    /**
     * Lists the tap sounds the player owns and the game has.
     * @param[out] out  Emptied, then filled by id.
     */
    void ListSounds(std::vector<OwnedChoice>* out);
    /**
     * Lists the titles that the game has and the player does not own. Called by FindTitles().
     * @param[out] out  Emptied, then filled by id.
     */
    void ListMissingTitles(std::vector<OwnedChoice>* out);
    /**
     * Lists the titles the player owns and the game has.
     * @param[out] out  Emptied, then filled by id.
     */
    void ListTitles(std::vector<OwnedChoice>* out);
    /**
     * Lists the skins the player owns and the game has.
     * @param[out] out  Emptied, then filled by id.
     */
    void ListSkins(std::vector<OwnedChoice>* out);
    /**
     * Lists the avatars the player owns and the game has.
     * @param[out] out  Emptied, then filled by id.
     */
    void ListAvatars(std::vector<OwnedChoice>* out);
    /**
     * Lists the items that can be chosen for the next song.
     *
     * - Item 0, no item, is always there.
     * - Item 16 is only for linked and event games against others, item 20 (BREAK) only for a solo game. In tournament
     *   mode there are neither, nor the items 14 and 15.
     * - A guest sees only items of which some are left. A player with a card also sees those with a count of 0.
     *
     * Unlike the other lists it does not ask whether this version of the game has the item.
     * @param[out] out  Emptied, then filled by id.
     * @callers SetupScreen()
     * @quirk Every id without an item counts as item 0. A gap in the ids of the items would show "no item" again.
     */
    void ListGoods(std::vector<OwnedChoice>* out);
    /**
     * Lists the messages that the player can send in a linked game.
     * @param[out] out  Emptied, then filled with at most 10 ids. Without own messages those with
     *                  MessageData::isDefault.
     * @callers CPanel_Message::Reset()
     * @quirk Looks at the first 10 rows only, in both lists. Rows that this version of the game does not have use up a
     *        place.
     */
    void ListMessages(std::vector<int>* out);

    // Rewards and counters
    /** The player's coins. */
    CoinRow* Coins();
    /** The player's trophies. */
    TrophyRow* Trophies();
    /** Coins to spend. */
    int CoinBalance();
    /** Coins ever earned. */
    unsigned CoinsEarned();
    /** Despite the name the coins earned this month, see CoinRow::total. */
    unsigned CoinsTotal();
    /** Number of trophies. */
    int TrophyCount();
    /**
     * Sets the coins to spend. Does not mark them for saving.
     * @param value  The number, cut to 0 to 999,999,999.
     */
    void SetCoinBalance(int value);
    /**
     * Sets the coins ever earned. Does not mark them for saving.
     * @param value  The number, cut to 999,999,999.
     */
    void SetCoinsEarned(unsigned value);
    /**
     * Sets the coins earned this month. Does not mark them for saving.
     * @param value  The number, cut to 999,999,999.
     */
    void SetCoinsTotal(unsigned value);
    /**
     * Gives or takes coins and marks them for saving.
     * @param amount  Number of coins, not negative.
     * @param spend   False adds them, also to the coins earned. True takes them away. The balance stops at 0.
     * @return True, unless the task is not ready. Also if there were not enough coins.
     * @callers FillScreen(), AddResult()
     */
    bool ChangeCoins(int amount, bool spend);
    /**
     * The rewards for places in events that the player has not been shown yet.
     * @return Copies of the rows. Always empty in our program.
     * @callers CGameTask::Update()
     */
    std::vector<CardReward> WaitingRewards() const;
    /** Marks all rewards for events as shown. Our program leaves out the only screen that uses it. */
    void ClearWaitingRewards();
    /**
     * RegionEntry::value20 of a region. No title uses it.
     * @param region  0 to 55, see RegionEntry::region.
     * @return The value, 0 for another region.
     */
    int RegionValue20(int region);
    /**
     * RegionEntry::value1C of a region. No title uses it.
     * @param region  0 to 55, see RegionEntry::region.
     * @return The value, 0 for another region.
     */
    int RegionValue1C(int region);
    /**
     * Opponents from a region that the player has met in event games.
     * @param region  0 to 55, see RegionEntry::region.
     * @return The number, 0 for another region.
     */
    int RegionMet(int region);
    /**
     * Sets how many opponents from a region the player has met.
     * @param region  0 to 55, see RegionEntry::region.
     * @param count   The number.
     * @callers CGameTask::Update()
     */
    void SetRegionMet(int region, int count);

    // Rankings. NULL when there are none
    /** Whether the rankings have been received. Never in our program. */
    // EXTERN: GC471 0x00421630
    bool HasRankings();
    /** Dates of the ranking of the running event, NULL without rankings. */
    RankingInfo* RankingInfo5();
    /** Dates of the monthly ranking, NULL without rankings. */
    RankingInfo* RankingInfo3();
    /** Dates of the ranking of this shop, NULL without rankings. */
    RankingInfo* RankingInfo2();
    /** Dates of the ranking of all players, NULL without rankings. */
    RankingInfo* RankingInfo1();
    /** Best players of the running event, NULL without rankings. */
    std::vector<RankingRow>* Ranking5();
    /** The most played songs, NULL without rankings. The song list and the demo use it. */
    std::vector<RegionRankingRow>* Ranking4();
    /** Best players of the month, NULL without rankings. */
    std::vector<RankingRow>* Ranking3();
    /** Best players of this shop, NULL without rankings. */
    std::vector<RankingRow>* Ranking2();
    /** Best players of all, NULL without rankings. */
    std::vector<RankingRow>* Ranking1();
    /** Forgets all rankings. Called by Reset(). */
    void ClearRankings();
    /** The player's place in the running event, NULL without one. Always NULL in our program. */
    RankingRow* OwnEventRank();
    /** The player's place among the players of this shop, NULL without one. Always NULL in our program. */
    RankingRow* OwnRank2();
    /** The player's place among all players, NULL without one. Always NULL in our program. */
    RankingRow* OwnRank1();
    /** Dates of the ranking that OwnEventRank() belongs to. All 0 without an answer. */
    RankingInfo* EventRankInfo();
    /**
     * A reward of the unlock shop.
     * @param index  Index from 0. A negative one is not caught.
     * @return The reward, or NULL after the last one.
     */
    UnlockRewardRow* UnlockReward(int index);
    /** Forgets the rewards of the unlock shop. Called by Reset(). */
    void ClearUnlockRewards();

    // Playing
    /**
     * Counts a note that was hit, see CardExtra::hits.
     * @param kind  A #MarkKind. Numbers above 16 do nothing.
     * @callers Judge::CountHit()
     */
    void CountHit(int kind);
    /**
     * How many notes of a kind the player has hit, see CardExtra::hits.
     * @param kind  A #MarkKind.
     * @return 0 to 99,999,999. 0 for a number above 16.
     */
    unsigned HitCount(int kind);
    /**
     * Puts the result of a song into every record.
     *
     * Best values only change when they are beaten. The new marks go off for the song and for everything that was used.
     * A clear with an item counts for the titles. The coins are added.
     * @param result  The result.
     * @return True, unless the task is not ready.
     * @effects Notes the chart in #played, and the prefecture of the arcade. Calls RequestCardUpdate(), so our program
     *          writes the save file after each song.
     * @callers SaveResult()
     */
    bool AddResult(PlayResult* result);
    /**
     * Counts an event game after its last song.
     * @param points  Event points won.
     * @param wins    Opponents beaten.
     * @param beaten  Despite the name the number of all opponents.
     * @return True, unless the task is not ready. Also when it was no event game, which changes nothing.
     */
    bool AddOnlineGame(int points, int wins, int beaten);
    /**
     * Counts a linked game after its last song.
     * @param beaten  Opponents beaten.
     * @return True, unless the task is not ready. Also when it was no linked game, which changes nothing.
     */
    bool AddLocalWins(unsigned beaten);
    /**
     * Notes an event game for the server, see PlayLog.
     * @param title   Number of the card, 17 bytes.
     * @param a       Id of the event.
     * @param b       CGameData::unknownD2C, the number of the group.
     * @param c       Number of the match.
     * @param player  The player with the results. Only the first three songs are noted one by one, the sums are over
     *                all.
     * @return True, unless the task is not ready.
     * @effects Fills #log. The game over screen calls it right before SaveChoices().
     */
    bool LogGame(const char* title, int a, int b, int c, CPlayerData* player);
    /**
     * Puts a song at the front of CardExtra::recent. An older entry of the same song goes.
     * @param song  Song id.
     * @callers AddResult()
     */
    void AddRecent(int song);
    /** Games started, this one included. Some hints are only for the first ones. */
    // EXTERN: GC471 0x0042b170
    unsigned GamesStarted();
    /** Volume of the headphones in percent. Use HeadphoneVolume(). */
    // EXTERN: GC471 0x0040a020
    unsigned Volume();
    /**
     * Sets the volume of the headphones. Use SetHeadphoneVolume().
     * @param percent  0 to 100.
     */
    // EXTERN: GC471 0x0040a040
    void SetVolume(unsigned percent);
    /** Strength of the boosters' motors, 0 to 3. -1 without a choice, then ScoreRule::vibration counts. */
    // EXTERN: GC471 0x0042a320
    int Vibration();
    /**
     * Sets the strength of the boosters' motors.
     * @param strength  0 to 3.
     */
    // EXTERN: GC471 0x00442000
    void SetVibration(int strength);
    /** How often the player has set the strength. Only KeepChoices() asks, to add 1. */
    // EXTERN: GC471 0x00442020
    int VibrationChanges();
    /**
     * Sets how often the player has set the strength.
     * @param count  The number.
     */
    // EXTERN: GC471 0x00442040
    void SetVibrationChanges(int count);
    /** Where the song list was left at the last visit. Never NULL. */
    // EXTERN: GC471 0x00447660
    SongPlace* LastPlace();
    /** Despite the name 1 when that song was chosen in the recommended folder, see CardExtra::sorting. */
    // EXTERN: GC471 0x00447680
    int LastSorting();
    /** The stamp card. Only the stamp screen asks, which our program leaves out. */
    // EXTERN: GC471 0x00449510
    Stamps LastStamps();
    /**
     * Sets the stamp card.
     * @param newStamps  The new one.
     */
    // EXTERN: GC471 0x00449550
    void SetStamps(Stamps newStamps);

    // Tables
    /** Name and account of the card. Never NULL. */
    // EXTERN: GC471 0x00624460
    CardData* Card();
    /** Marks name and version for saving. */
    void CardChanged();
    /** Marks the coins for saving. */
    void CoinsChanged();
    /**
     * Finds a row of #records.
     * @param kind        A #RecordKind.
     * @param song        Song id, 0 for the groups up to #REC_EVENT.
     * @param difficulty  Difficulty, 0 for groups without one.
     * @return The row, or NULL if there is none.
     * @callers BestRecord(), ChartRecord(), SongRecord() and the other functions for one group, ResetRecords()
     */
    RecordRow* Record(unsigned kind, unsigned song, unsigned difficulty);
    /**
     * Marks a row of #records for saving. Does nothing if there is no such row.
     * @param kind        A #RecordKind.
     * @param song        Song id, 0 for the groups up to #REC_EVENT.
     * @param difficulty  Difficulty, 0 for groups without one.
     * @callers BestChanged(), ChartChanged(), SongChanged() and the other functions for one group, ResetRecords()
     */
    void RecordChanged(unsigned kind, unsigned song, unsigned difficulty);
    /**
     * The best values of a chart, #REC_BEST.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @return The row, or NULL if there is no such chart.
     */
    RecordRow* BestRecord(int song, int difficulty);
    /**
     * The counts of a chart, #REC_CHART.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     * @return The row, or NULL if there is no such chart.
     */
    RecordRow* ChartRecord(int song, int difficulty);
    /**
     * The row of a song, #REC_SONG.
     * @param song  Song id.
     * @return The row, or NULL if there is no such song.
     */
    RecordRow* SongRecord(int song);
    /** The row of the running event, #REC_EVENT. */
    RecordRow* EventRecord();
    /** The songs cleared with items, #REC_GOODS. */
    RecordRow* GoodsRecord();
    /** The run without a MISS and the prefectures, #REC_STREAK. */
    RecordRow* StreakRecord();
    /** Wins, navigator and trophies, #REC_TOTALS. */
    RecordRow* TotalsRecord();
    /** What the player wears, #REC_CHOICE. */
    RecordRow* ChoiceRecord();
    /**
     * Marks the best values of a chart for saving.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     */
    void BestChanged(int song, int difficulty);
    /**
     * Marks the counts of a chart for saving.
     * @param song        Song id.
     * @param difficulty  Difficulty, 0 to 3.
     */
    void ChartChanged(int song, int difficulty);
    /**
     * Marks the row of a song for saving.
     * @param song  Song id.
     */
    void SongChanged(int song);
    /** Marks the row of the event for saving. */
    void EventChanged();
    /** Marks the songs cleared with items for saving. */
    void GoodsChanged();
    /** Marks run and prefectures for saving. */
    void StreakChanged();
    /** Marks wins, navigator and trophies for saving. */
    void TotalsChanged();
    /** Marks what the player wears for saving. */
    void ChoiceChanged();
    /**
     * Finds a row of #owned. Same as FindOwned().
     * @param kind  An #OwnedKind.
     * @param id    Id of the thing.
     * @return The row, or NULL if there is none.
     */
    OwnedRow* Owned(unsigned kind, unsigned id);
    /**
     * Finds a row of #owned.
     * @param kind  An #OwnedKind.
     * @param id    Id of the thing.
     * @return The row, or NULL if there is none.
     */
    OwnedRow* FindOwned(unsigned kind, unsigned id);
    /**
     * Marks a row of #owned for saving.
     * @param kind  An #OwnedKind.
     * @param id    Id of the thing.
     */
    void OwnedChanged(unsigned kind, unsigned id);
    /**
     * A row of #unlocks. Same as FindUnlock(). Only the original's save calls it.
     * @param index  Index of the row.
     * @return The row, or NULL after the last one.
     */
    UnlockRow* Unlock(unsigned index);
    /**
     * A row of #unlocks.
     * @param index  Index of the row.
     * @return The row, or NULL after the last one.
     */
    UnlockRow* FindUnlock(unsigned index);
    /**
     * Marks a row of #unlocks for saving.
     * @param index  Index of the row.
     */
    void UnlockChanged(unsigned index);
    /**
     * A row of #regions. Same as FindRegion(). Only the original's save calls it.
     * @param index  Index of the row.
     * @return The row, or NULL after the last one.
     */
    RegionRow* RegionAt(unsigned index);
    /**
     * A row of #regions.
     * @param index  Index of the row.
     * @return The row, or NULL after the last one.
     */
    RegionRow* FindRegion(unsigned index);
    /**
     * Marks a row of #regions for saving.
     * @param index  Index of the row.
     */
    void RegionChanged(unsigned index);
    /**
     * A row of #eventRewards. Same as FindEventReward().
     * @param index  Index of the row.
     * @return The row, or NULL after the last one.
     */
    EventRewardRow* EventReward(unsigned index);
    /**
     * A row of #eventRewards.
     * @param index  Index of the row.
     * @return The row, or NULL after the last one.
     */
    EventRewardRow* FindEventReward(unsigned index);
    /**
     * Marks a row of #eventRewards for saving.
     * @param index  Index of the row.
     */
    void EventRewardChanged(unsigned index);
    /**
     * Sets CardReward::waiting of a row. Called by ClearWaitingRewards().
     * @param index  Index of the row.
     * @param value  0 when the player has seen it.
     */
    void SetRewardWaiting(unsigned index, int value);
    /** Gives an empty player the navigators 0, 1 and 33. */
    void ResetNavigators();
    /** Gives an empty player the tap sounds 0. */
    void ResetSounds();
    /** Gives an empty player the title 0. */
    void ResetTitles();
    /**
     * Gives an empty player every item, with none left of any.
     * @callers ResetOwned()
     * @quirk The list of first items, `kFirstGoods`, only decides that item 0 is marked for saving. All others are owned
     *        as well. For every other kind of thing they would not be.
     */
    void ResetGoods();
    /** Gives an empty player the skin 0. */
    void ResetSkins();
    /** Gives an empty player the avatars 0, 1, 3, 5, 18, 21, 61 and 158. */
    void ResetAvatars();
    /** Makes the 56 rows of #regions, with nobody met. */
    void ResetRegions();
    /** Makes #owned for an empty player. Also clears regions, coins, trophies, rewards, messages and keys. */
    void ResetOwned();
    /**
     * Makes #records for an empty player: all values 0, and avatar 0.
     * @effects Marks the first four groups for saving. Sets the group number of #REC_EVENT to 100 plus the id of
     *          the running event.
     * @callers Forget()
     */
    void ResetRecords();
    /** Sets #extra to its starting values: everything 0, no song, and no strength of the motors chosen. */
    void ResetExtra();
    /**
     * The number of a row group on the card.
     * @param group  A #RecordKind.
     * @return 0, 1, 30, 31, 100 plus the id of the event, 10, 20 or 21.
     */
    int KindOf(int group);
    /**
     * Sets RecordEntry::difficulty. Called by ResetRecords().
     * @param row         The row. NULL does nothing.
     * @param difficulty  Difficulty, 0 to 3.
     */
    static void SetRowDifficulty(RecordRow* row, int difficulty);
    /**
     * Sets RecordEntry::song. Called by ResetRecords().
     * @param row   The row. NULL does nothing.
     * @param song  Song id.
     */
    static void SetRowSong(RecordRow* row, int song);
    /**
     * Sets RecordEntry::kind. Called by ResetRecords().
     * @param row   The row. NULL does nothing.
     * @param kind  Number of the group, see KindOf().
     */
    static void SetRowKind(RecordRow* row, int kind);
    /**
     * Writes #extra in the form that the card stores: for each value a number, its size and its bytes.
     *
     * Not decompiled. Our program does not need it, because `saves.cpp` writes #extra as it is.
     * @param[out] out  16,404 bytes: 17 unused, up to 16,384 of data, and at the end the size. NULL is allowed.
     * @return True when everything fits.
     */
    // EXTERN: GC471 0x00624970
    bool PackExtra(void* out);
    // From the network's answers. Not decompiled, and not needed by our program
    /**
     * Copies owned things, rewards, coins, trophies, messages, regions and keys from the server's answer.
     * @param answer  The answered message.
     */
    // EXTERN: GC471 0x00623bf0
    void TakeOwned(void* answer);
    /**
     * Copies the rows of #records from the server's answer. If it has none, this is the card's first visit.
     * @param answer  The answered message.
     */
    // EXTERN: GC471 0x00625340
    void TakeRecords(void* answer);
    /**
     * Reads what PackExtra() has written, and #cardEvents. If the block is damaged, #extra stays as it is.
     *
     * A place in the song list that does not exist is ignored, and so is a stamp from the future.
     * @param answer  The answered message.
     */
    // EXTERN: GC471 0x00627450
    void TakeExtra(void* answer);

    // The saving sign
    /**
     * Lets the sign close after some time.
     * @param show     False does nothing.
     * @param seconds  The time, in seconds.
     */
    void SetSignTime(bool show, float seconds);
    /**
     * Ends the text of the sign, so that IsBusy() becomes false.
     * @param saved  True plays the end of the sign.
     * @param fresh  True hides the sign at once. Goes before `saved`.
     * @callers StepRequests(), Reset()
     */
    void StopSign(bool saved, bool fresh);
    /**
     * Shows a text on the sign.
     * @param show   False does nothing.
     * @param label  Index into `signLabels`: 1 at work, 2 stored, 3 read, 4 not stored, 5 not read.
     * @callers OnFrameLabel(), ShowSignResult(), StepRequests()
     */
    void ShowSign(bool show, int label);
    /**
     * Opens the sign with an empty name on it.
     * @param show    False does nothing.
     * @param unused  Process::showEnd. Not used.
     * @callers StepRequests()
     */
    void StartSign(bool show, bool unused);
    /**
     * Shows that a request went well.
     * @param result  Process::result: 0 for the text of stored data, anything else for that of read data.
     * @param show    False does nothing.
     * @callers StepRequests()
     */
    void ShowSignResult(int result, bool show);
    /**
     * Works on the first request of the queue, one step per frame, and closes the sign when its time is over.
     *
     * When the request ends, the sign shows how it went for 2 seconds, or 5 after a failure. The request is deleted and
     * the next one has its turn in the next frame.
     * @callers Update()
     */
    void StepRequests();

    std::vector<Process*> requests;                  ///< +02C The queue, first one at work. The task owns them.
    Process* current;              ///< +044 The request at work, NULL for none.
    bool ready;                    ///< +048 The tables can be used, see IsReady().
    int signState;                 ///< +04C State of the sign's movie: 0 none, 1 loading, 2 loaded. Update() knows 3,
                                   ///< closing, but nothing sets it.
    float signTime;                ///< +050 Seconds until the sign closes, 0 when it does not count.
    MoviePtr sign;                 ///< +054 The sign's movie.
    const char* signLabel;         ///< +058 Label of the text on the sign, one of `signLabels`. NULL for none.
    bool signedIn;                 ///< +05C See SignedIn().
    bool cardNew;                  ///< +05D See IsCardNew().
    bool cardLocked;               ///< +05E See IsCardLocked().
    bool hasCardData;              ///< +05F See HasCardData().
    bool unknown060;               ///< The server has opened a session for the card, see IsAllowed().
    CardData card;                 ///< +064 Name and account.
    int cardSave;                  ///< +4D4 #SaveState of #card.
    std::vector<RankingRow> ownRank1;                ///< +4D8 The player's place among all players, 0 or 1 row.
    RankingInfo ownInfo1;          ///< What #ownRank1 is about. Nothing reads it.
    std::vector<RankingRow> ownRank2;                ///< +544 The player's place in this shop, 0 or 1 row.
    RankingInfo ownInfo2;          ///< What #ownRank2 is about. Nothing reads it.
    std::vector<RankingRow> ownEventRank;            ///< +5B0 The player's place in the running event, 0 or 1 row.
    RankingInfo eventInfo;         ///< +5C8 What #ownEventRank is about.
    std::vector<std::vector<std::vector<RecordRow> > > records; ///< +61C All records, by #RecordKind, song and
                                                                ///< difficulty.
    std::vector<std::vector<OwnedRow> > owned;       ///< +634 Things, owned or not, by #OwnedKind and id.
    std::vector<EventRewardRow> eventRewards;        ///< +64C Rewards for places in events. Empty in our program.
    CoinRow coins;                 ///< +664 The player's coins.
    int coinSave;                  ///< +684 #SaveState of #coins.
    TrophyRow trophies;            ///< +688 The player's trophies.
    std::vector<MessageRow> messages;                ///< +6A4 Messages the player owns. Empty in our program.
    std::vector<RegionRow> regions;                  ///< +6BC Opponents met, 56 rows.
    std::vector<UnlockRow> unlocks;                  ///< +6D4 Keys put into rewards. Empty in our program.
    CardEvent cardEvents[4];       ///< +6EC The card in other games. All 0 in our program.
    bool musicLoaded;              ///< +76C #music comes from the network.
    unsigned musicTime;            ///< +770 When it came, in ms (`timeGetTime`).
    std::vector<MusicRow> music;   ///< +774 What the network says about each song, by song id.
    std::vector<int> keysFor;      ///< +78C Keys for playing a song, by song id. See KeysFor().
    std::vector<SongChoice> songs; ///< +7A4 Songs the player can choose. Filled by ListSongs().
    std::vector<int> lockedSongs;  ///< +7BC Songs shown as locked. Filled by ListSongs().
    std::vector<ExtraChart> extraStates;             ///< +7D4 Whether the Extra chart is open, by song id.
    bool rankingsLoaded;           ///< +7EC The rankings below are there.
    unsigned rankingTime;          ///< +7F0 When they came, in ms (`timeGetTime`).
    std::vector<RankingRow> ranking1;                ///< +7F4 Best players of all.
    RankingInfo info1;             ///< What #ranking1 is about.
    std::vector<RankingRow> ranking2;                ///< +860 Best players of this shop.
    RankingInfo info2;             ///< What #ranking2 is about.
    std::vector<RankingRow> ranking3;                ///< +8CC Best players of the month.
    RankingInfo info3;             ///< What #ranking3 is about.
    std::vector<RegionRankingRow> ranking4;          ///< +938 The most played songs.
    RankingInfo info4;             ///< What #ranking4 is about. Nothing reads it.
    std::vector<RankingRow> ranking5;                ///< +9A4 Best players of the running event.
    RankingInfo info5;             ///< What #ranking5 is about.
    bool rewardsLoaded;            ///< +A10 #unlockRewards is there.
    unsigned rewardTime;           ///< +A14 When it came, in ms (`timeGetTime`).
    std::vector<UnlockRewardRow> unlockRewards;      ///< +A18 Rewards of the unlock shop. Empty in our program.
    std::vector<StagePlayed> played;                 ///< +A30 Charts played in this game, still to be sent.
    CardExtra extra;               ///< +A48 Small values of the card.
    PlayLog log;                   ///< +B60 The event game to be sent.
    bool firstVisit;               ///< +BB4 See IsFirstVisit().
    int levelLimit;                ///< +BB8 See LevelLimit(). Not set before the first ListSongs().
};
/** The usual name of CNesysCommTask in the other files. */
typedef CNesysCommTask Session;
/** The one CNesysCommTask. NULL only while the program starts. */
// EXTERN: GC471 0x0063bb00
Session* CurrentSession();
