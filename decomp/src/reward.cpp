/**
 * @file
 * The rewards screen: panels of the songs, coins, new titles and progress. See CRewardTask.
 *
 * How a player title is won:
 * - FindTitles() counts the player's records into a TitleTotals and goes through all titles the player does not have.
 * - Titles of the kinds 12 and 20 to 26 belong to songs. Their rule is in the title's own row, see FindTitles().
 * - Every other title has its rule in IsTitleWon(), one line for each id, such as "at least 30 cleared charts".
 */
#include <windows.h>
#include <stdio.h>
#include "reward.h"
#include "catalog.h"
#ifdef PC_EDITION
namespace pc {
/** Whether a song is a custom one, see `port/pc/ownsongs.hpp`. */
bool isOwn(int song);
}
#endif

#ifdef PC_EDITION
/** Seconds that a time limit loses in this frame. None at home, unless the player wants the limits. */
#define LIMIT_SECONDS() (pc::noTimeLimits() ? 0.0f : AppTimer()->Seconds())
/** Shows the clock of a time limit, if it counts. */
#define SHOW_LIMIT(common) if (!pc::noTimeLimits()) common->time->Show()
#else
/** Seconds that a time limit loses in this frame. */
#define LIMIT_SECONDS() AppTimer()->Seconds()
/** Shows the clock of a time limit. */
#define SHOW_LIMIT(common) common->time->Show()
#endif

/**
 * Sorts titles by kind, then by id. Defined in `custom.cpp`.
 * @param[in,out] titles  The list.
 * @param headings        True puts a heading before each group, for the list on the customize screen.
 * @callers FindTitles()
 */
void SortTitles(std::vector<OwnedChoice>* titles, bool headings);

/** A song of this game and its panel. LoadSongs() makes one for each. */
struct RewardSong {
    CSelectMusicInformation* picture; ///< Its picture sheet. Freed by CRewardTask::Term().
    int song;                      ///< +04 Song id.
    bool shared;                   ///< +08 The same song was played earlier in this game. That row owns the picture.
    bool shown;                    ///< +09 The panel is open, so its pictures are drawn.
};
/** A title won in this game. */
struct NewTitle {
    int id;                        ///< Id of the title.
    bool told;                     ///< +04 NoMoreTitles() has shown its window.
};

/**
 * What the rules of the titles look at. 848 bytes.
 *
 * FindTitles() fills it from the player's records and from the results of this game, IsTitleWon() reads it. Charts are
 * counted over all songs the player can see, the locked ones included. The four difficulties of a song are four charts.
 */
struct TitleTotals {
    unsigned clears;               ///< +00 Charts cleared at least once.
    unsigned noMisses;             ///< Charts with at least one NO MISS.
    unsigned fullChains;           ///< +08 Charts with at least one FULL CHAIN.
    unsigned perfects;             ///< Charts with at least one PERFECT.
    unsigned ranked[4];            ///< +10 Charts with rank S or better, by difficulty: Simple, Normal, Hard, Extra.
    unsigned medals1[4];           ///< +20 Charts with S+ or better, by difficulty. Only ShowTargets() uses it.
    unsigned medals2[4];           ///< +30 Charts with S++, by difficulty. Only ShowTargets() uses it.
    unsigned allRanked;            ///< +40 Songs with S or better on Simple, Normal and Hard.
    unsigned allMedals1;           ///< Songs with S+ or better on Simple, Normal and Hard.
    unsigned allMedals2;           ///< +48 Songs with S++ on Simple, Normal and Hard.
    unsigned maxChain;             ///< +4C Longest chain in one song of this game.
    unsigned noMissRun;            ///< +50 Songs in a row with NO MISS, at the highest point of this game. The run
                                   ///< goes on from one game to the next.
    unsigned freeTaps;             ///< Most free taps in one song of this game, both boosters together.
    unsigned adlibs;               ///< +58 Sum of the best number of AD-LIB hits on every chart.
    unsigned avatars;              ///< Avatars the player owns.
    unsigned localWins;            ///< +60 Opponents beaten in linked games.
    unsigned itemClears;           ///< Songs cleared with any item.
    unsigned itemClears4;          ///< +68 Songs cleared with MIRROR, item 4.
    unsigned itemClears5;          ///< Songs cleared with NO WAY, item 5.
    unsigned itemClears6;          ///< Songs cleared with REVERSE, item 6.
    unsigned itemClears7;          ///< Songs cleared with HIDDEN, item 7.
    unsigned itemClears8;          ///< Songs cleared with SUDDEN, item 8.
    unsigned itemClears9;          ///< Songs cleared with JUST, item 9.
    unsigned itemClears10;         ///< +80 Songs cleared with STEALTH, item 10.
    unsigned itemClears12;         ///< Songs cleared with NOTHING, item 12.
    unsigned itemClears13;         ///< Songs cleared with IMPOSSIBLE, item 13.
    unsigned __int64 regions;      ///< +90 Prefectures of Japan played in. Bit 1 is prefecture 1, bit 47 the last.
    unsigned regionsPlayed;        ///< +98 Number of bits set in #regions, from bit 1 on.
    int machineRegion;             ///< +9C Where the cabinet stands, see RegionFiles::Region(). Not a prefecture.
    unsigned onlineWins;           ///< +A0 Wins in event games, see CNesysCommTask::AddOnlineGame().
    unsigned regionsMet;           ///< +A4 Number of prefectures from which an opponent came.
    unsigned regionsMetOften;      ///< +A8 Number of prefectures from which at least ten opponents came.
    unsigned met[56];              ///< +AC Opponents met in event games, by home. 0 to 46 are the prefectures 1 to 47,
                                   ///< 47 to 55 the other countries with the game.
    unsigned value1C[56];          ///< +18C RegionEntry::value1C by home. Filled, but no rule uses it.
    unsigned value20[56];          ///< +26C RegionEntry::value20 by home. Filled, but no rule uses it.
};

/** The songs of this game in the order played. Made by LoadSongs(). */
// GLOBAL: GC471 0x007fb3f0
static std::vector<RewardSong> songs;
/** The titles won in this game. Filled by FindTitles(). */
// GLOBAL: GC471 0x007fb408
static std::vector<NewTitle> newTitles;
/** The window with a new title is open, so DrawTitle() draws the title in it. */
// GLOBAL: GC471 0x007da703
static bool titleShown;
/** Id of the title in that window. Set by NoMoreTitles(). */
// GLOBAL: GC471 0x007dac6c
static int titleOnScreen;
/** The list of new titles is open, so EventHandler_RenderSprite draws them. */
// GLOBAL: GC471 0x007dac70
static bool titlesShown;
/** The page about coins is open, or opening. WaitLast() then counts `explainTime` down, not `timeLeft`. */
// GLOBAL: GC471 0x007dac71
static bool explaining;
/** Part of the movie is moving. ShowSongs() and WaitLast() wait until CRewardTask::OnFrameLabel() clears it. */
// GLOBAL: GC471 0x007dac72
static bool moving;
/** Charts of all songs the player can see: 3 or 4 a song. The goal of every progress line. */
// GLOBAL: GC471 0x007dac74
static int chartCount;
/** The counts for this player. Also used by ShowTargets(). */
// GLOBAL: GC471 0x007dac78
static TitleTotals totals;
/** Time left for the page about coins, in seconds. All its openings share the 90 seconds. */
// GLOBAL: GC471 0x007dafc8
static float explainTime;
/** Time left for the window of a title, later for the whole screen, in seconds. */
// GLOBAL: GC471 0x007dafcc
static float timeLeft;

/** The end of the script: does nothing until the task goes away. In the original the same table as in `result.cpp`. */
static SeqCommand waitForever[] = {
    SeqDelay(1000.0f),
    SeqSkip(-1),
};

// FUNCTION: GC471 0x0042b140
const char* CRewardTask::ConfigPath()
{
    if (Region() == 0) {
        return "data/task_cfg/reward.cfg";
    } else {
        return "data/task_cfg/reward_eng.cfg";
    }
}

/**
 * A smart pointer of the engine to a Direct3D state block, with which OnDraw() remembers all states of the device.
 *
 * `port/flow/screen.cpp` has our program's copy.
 */
class SavedStates {
public:
    /** Holds nothing. */
    // EXTERN: GC471 0x00448e10
    SavedStates();
    /** Lets go of the block. Does not put the states back. */
    // EXTERN: GC471 0x0040b740
    ~SavedStates();
    /** Where `CreateStateBlock()` puts the new block. */
    // EXTERN: GC471 0x0040b800
    IDirect3DStateBlock9** Out();
    /** The block, or NULL. */
    // EXTERN: GC471 0x0040b760
    IDirect3DStateBlock9* Get();

    IDirect3DStateBlock9* block;   ///< The block, or NULL. One reference belongs to this object.
};

/**
 * Draws the pictures of the songs and the new titles inside the movie.
 *
 * FillScreen() hooks one to the movie's clip `imc_dds`. It is drawn with that clip, so other parts of the movie can
 * cover it. Original name.
 */
class EventHandler_RenderSprite : public Anim::IEventHandler {
public:
    /** Holds nothing. Made by HookClip(). */
    // FUNCTION: GC471 0x0042b5e0
    EventHandler_RenderSprite() throw() {}
    /**
     * Draws a title and a small picture for each open song panel, then up to six new titles in two rows of three.
     * Puts all states of the device back afterwards.
     * @param clip   The hooked clip. Not used.
     * @param place  Where the clip is. Not used, all places are fixed.
     */
    virtual void OnDraw(Anim::Instance* clip, const Anim::DrawPlace* place);
    /**
     * Deletes this object, because the clip goes away.
     * @param clip  The hooked clip.
     */
    // FUNCTION: GC471 0x00444f60
    virtual void OnDrop(Anim::Instance* clip) { delete this; }
};

// FUNCTION: GC471 0x0042b190
void EventHandler_RenderSprite::OnDraw(Anim::Instance* clip, const Anim::DrawPlace* place)
{
    IDirect3DVertexShader9* vertexShaderId;
    IDirect3DPixelShader9* pixelShader;
    GetDevice()->GetVertexShader(&vertexShaderId);
    GetDevice()->GetPixelShader(&pixelShader);
    GetDevice()->SetVertexShader(NULL);
    GetDevice()->SetPixelShader(NULL);
    SavedStates statesNo;
    GetDevice()->CreateStateBlock(D3DSBT_ALL, statesNo.Out());
    BeginSongPicture(GetDevice());
    for (int i = 0; i < (int)songs.size(); i++) {
        if (songs.at(i).shown) {
            songs.at(i).picture->Draw(GetDevice(), 1, 93.0f, i * 76.0f + 166.0f + 24.0f, 1.0f, 1.0f, 1.0f, false);
            songs.at(i).picture->Draw(GetDevice(), 3, 314.0f, i * 76.0f + 160.0f + 17.0f, 1.0f, 1.0f, 1.0f, false);
        }
    }
    EndSongPicture(GetDevice());
    if (titlesShown && newTitles.size() > 0) {
        float places[6][2] = {
            { 76.0f, 508.0f }, { 268.0f, 508.0f }, { 460.0f, 508.0f }, { 76.0f, 540.0f }, { 268.0f, 540.0f }, { 460.0f, 540.0f }
        };
        Begin2D();
        for (int j = 0; j < min((int)newTitles.size(), 6); j++) {
            DrawItem(newTitles.at(j).id, places[j][0] + 128.0f, places[j][1] + 16.0f, 7, 1.0f, 1.0f);
        }
        End2D();
    }
    if (statesNo.Get() != NULL) {
        statesNo.Get()->Apply();
    }
    GetDevice()->SetVertexShader(vertexShaderId);
    GetDevice()->SetPixelShader(pixelShader);
}

/**
 * Makes an event handler and hooks it to a clip of a movie.
 *
 * The clip must exist. The handler deletes itself when the clip goes away.
 * @param movie  The movie.
 * @param path   Path of the clip in the movie.
 * @return The new handler.
 * @callers FillScreen()
 */
// FUNCTION: GC471 0x0042b510 ??$HookClip@VEventHandler_RenderSprite@@@@YAPAVEventHandler_RenderSprite@@VMoviePtr@@PBD@Z
template <class T> static T* HookClip(MoviePtr movie, const char* path)
{
    HookRef clip(movie.Get()->FindClip(path));
    T* handler = new T;
    clip.Get()->SetEventHandler(handler);
    return handler;
}

/** Rule for title `id`: the counter TitleTotals::`field` is at least `count`. */
#define NEEDS(id, field, count) case id: if (now->field >= count) { won = true; } break;
/** Rule for title `id`: the value TitleTotals::`field` is exactly `value`. Used for the country of the cabinet. */
#define IS(id, field, value) case id: if (now->field == value) { won = true; } break;
/** Rule for title `id`: the player has played in the prefecture `region`, 1 to 47. */
#define HAS_PLAYED_IN(id, region) case id: bit = 1; bit <<= region; if (now->regions & bit) { won = true; } break;
/**
 * Whether the rule of a title is met. For all titles that do not belong to a song.
 *
 * The ids go up to 3496. There are 918 rules here and one title for everybody, id 0. All other ids are never won here.
 * They belong to songs or are given as rewards on other screens.
 * @param title  The title. Only its id is used.
 * @param now    The player's counts.
 * @return True if the title is due.
 * @callers FindTitles()
 */
// FUNCTION: GC471 0x005f7f20
static bool IsTitleWon(OwnedChoice* title, TitleTotals* now)
{
    bool won = false;
    unsigned __int64 bit = 1;
    switch (title->id) {
    case 0:
        won = true;
        break;
    NEEDS(20, clears, 5)
    NEEDS(21, clears, 10)
    NEEDS(22, clears, 30)
    NEEDS(23, clears, 50)
    NEEDS(24, clears, 100)
    NEEDS(25, clears, 150)
    NEEDS(26, clears, 200)
    NEEDS(27, clears, 250)
    NEEDS(28, clears, 300)
    NEEDS(29, maxChain, 50)
    NEEDS(30, maxChain, 100)
    NEEDS(31, maxChain, 300)
    NEEDS(32, maxChain, 500)
    NEEDS(33, maxChain, 1000)
    NEEDS(34, maxChain, 1500)
    NEEDS(35, ranked[0], 1)
    NEEDS(36, ranked[0], 5)
    NEEDS(37, ranked[0], 10)
    NEEDS(38, ranked[0], 20)
    NEEDS(39, ranked[0], 30)
    NEEDS(40, ranked[0], 50)
    NEEDS(41, ranked[0], 70)
    NEEDS(42, ranked[0], 90)
    NEEDS(43, ranked[0], 100)
    NEEDS(44, ranked[1], 1)
    NEEDS(45, ranked[1], 5)
    NEEDS(46, ranked[1], 10)
    NEEDS(47, ranked[1], 20)
    NEEDS(48, ranked[1], 30)
    NEEDS(49, ranked[1], 50)
    NEEDS(50, ranked[1], 70)
    NEEDS(51, ranked[1], 90)
    NEEDS(52, ranked[1], 100)
    NEEDS(53, ranked[2], 1)
    NEEDS(54, ranked[2], 5)
    NEEDS(55, ranked[2], 10)
    NEEDS(56, ranked[2], 20)
    NEEDS(57, ranked[2], 30)
    NEEDS(58, ranked[2], 50)
    NEEDS(59, ranked[2], 70)
    NEEDS(60, ranked[2], 90)
    NEEDS(61, ranked[2], 100)
    NEEDS(62, allRanked, 1)
    NEEDS(63, allRanked, 5)
    NEEDS(64, allRanked, 10)
    NEEDS(65, allRanked, 20)
    NEEDS(66, allRanked, 30)
    NEEDS(67, allRanked, 40)
    NEEDS(68, allRanked, 50)
    NEEDS(69, allRanked, 60)
    NEEDS(70, allRanked, 70)
    NEEDS(71, allRanked, 80)
    NEEDS(72, allRanked, 90)
    NEEDS(73, allRanked, 100)
    NEEDS(74, noMisses, 1)
    NEEDS(75, noMisses, 10)
    NEEDS(76, noMisses, 30)
    NEEDS(77, noMisses, 50)
    NEEDS(78, noMisses, 100)
    NEEDS(79, noMisses, 150)
    NEEDS(80, noMisses, 200)
    NEEDS(81, noMisses, 250)
    NEEDS(82, fullChains, 1)
    NEEDS(83, fullChains, 10)
    NEEDS(84, fullChains, 20)
    NEEDS(85, fullChains, 30)
    NEEDS(86, fullChains, 50)
    NEEDS(87, fullChains, 100)
    NEEDS(88, fullChains, 150)
    NEEDS(89, fullChains, 200)
    NEEDS(90, fullChains, 250)
    NEEDS(91, noMissRun, 5)
    NEEDS(92, noMissRun, 10)
    NEEDS(93, noMissRun, 20)
    NEEDS(94, noMissRun, 30)
    NEEDS(95, noMissRun, 40)
    NEEDS(96, noMissRun, 50)
    NEEDS(97, noMissRun, 60)
    NEEDS(98, noMissRun, 70)
    NEEDS(99, noMissRun, 80)
    NEEDS(100, noMissRun, 90)
    NEEDS(101, noMissRun, 100)
    NEEDS(102, freeTaps, 10)
    NEEDS(103, adlibs, 10)
    NEEDS(104, adlibs, 50)
    NEEDS(105, adlibs, 100)
    NEEDS(106, adlibs, 200)
    NEEDS(107, adlibs, 300)
    NEEDS(108, adlibs, 500)
    NEEDS(109, avatars, 5)
    NEEDS(110, avatars, 10)
    NEEDS(111, avatars, 20)
    NEEDS(112, avatars, 30)
    NEEDS(125, itemClears, 1)
    NEEDS(126, itemClears, 10)
    NEEDS(127, itemClears, 50)
    NEEDS(128, itemClears, 100)
    NEEDS(129, itemClears, 200)
    NEEDS(130, itemClears, 300)
    NEEDS(131, itemClears, 400)
    NEEDS(132, itemClears, 500)
    NEEDS(133, itemClears4, 1)
    NEEDS(134, itemClears4, 10)
    NEEDS(135, itemClears4, 30)
    NEEDS(136, itemClears4, 50)
    NEEDS(137, itemClears5, 1)
    NEEDS(138, itemClears5, 10)
    NEEDS(139, itemClears5, 30)
    NEEDS(140, itemClears5, 50)
    NEEDS(141, itemClears6, 1)
    NEEDS(142, itemClears6, 10)
    NEEDS(143, itemClears6, 30)
    NEEDS(144, itemClears6, 50)
    NEEDS(145, itemClears7, 1)
    NEEDS(146, itemClears7, 10)
    NEEDS(147, itemClears7, 30)
    NEEDS(148, itemClears7, 50)
    NEEDS(149, itemClears8, 1)
    NEEDS(150, itemClears8, 10)
    NEEDS(151, itemClears8, 30)
    NEEDS(152, itemClears8, 50)
    NEEDS(153, itemClears9, 1)
    NEEDS(154, itemClears9, 10)
    NEEDS(155, itemClears9, 30)
    NEEDS(156, itemClears9, 50)
    NEEDS(157, itemClears10, 1)
    NEEDS(158, itemClears10, 10)
    NEEDS(159, itemClears10, 30)
    NEEDS(160, itemClears10, 50)
    HAS_PLAYED_IN(171, 1)
    HAS_PLAYED_IN(172, 2)
    HAS_PLAYED_IN(173, 3)
    HAS_PLAYED_IN(174, 4)
    HAS_PLAYED_IN(175, 5)
    HAS_PLAYED_IN(176, 6)
    HAS_PLAYED_IN(177, 7)
    HAS_PLAYED_IN(178, 8)
    HAS_PLAYED_IN(179, 9)
    HAS_PLAYED_IN(180, 10)
    HAS_PLAYED_IN(181, 11)
    HAS_PLAYED_IN(182, 12)
    HAS_PLAYED_IN(183, 13)
    HAS_PLAYED_IN(184, 14)
    HAS_PLAYED_IN(185, 15)
    HAS_PLAYED_IN(186, 16)
    HAS_PLAYED_IN(187, 17)
    HAS_PLAYED_IN(188, 18)
    HAS_PLAYED_IN(189, 19)
    HAS_PLAYED_IN(190, 20)
    HAS_PLAYED_IN(191, 21)
    HAS_PLAYED_IN(192, 22)
    HAS_PLAYED_IN(193, 23)
    HAS_PLAYED_IN(194, 24)
    HAS_PLAYED_IN(195, 25)
    HAS_PLAYED_IN(196, 26)
    HAS_PLAYED_IN(197, 27)
    HAS_PLAYED_IN(198, 28)
    HAS_PLAYED_IN(199, 29)
    HAS_PLAYED_IN(200, 30)
    HAS_PLAYED_IN(201, 31)
    HAS_PLAYED_IN(202, 32)
    HAS_PLAYED_IN(203, 33)
    HAS_PLAYED_IN(204, 34)
    HAS_PLAYED_IN(205, 35)
    HAS_PLAYED_IN(206, 36)
    HAS_PLAYED_IN(207, 37)
    HAS_PLAYED_IN(208, 38)
    HAS_PLAYED_IN(209, 39)
    HAS_PLAYED_IN(210, 40)
    HAS_PLAYED_IN(211, 41)
    HAS_PLAYED_IN(212, 42)
    HAS_PLAYED_IN(213, 43)
    HAS_PLAYED_IN(214, 44)
    HAS_PLAYED_IN(215, 45)
    HAS_PLAYED_IN(216, 46)
    HAS_PLAYED_IN(217, 47)
    NEEDS(219, regionsPlayed, 3)
    NEEDS(220, regionsPlayed, 5)
    NEEDS(221, regionsPlayed, 10)
    NEEDS(222, regionsPlayed, 15)
    NEEDS(223, regionsPlayed, 20)
    NEEDS(224, regionsPlayed, 25)
    NEEDS(225, regionsPlayed, 30)
    NEEDS(226, regionsPlayed, 35)
    NEEDS(227, regionsPlayed, 40)
    NEEDS(228, regionsPlayed, 47)
    IS(229, machineRegion, 0)
    IS(230, machineRegion, 1)
    IS(231, machineRegion, 9)
    IS(232, machineRegion, 5)
    IS(233, machineRegion, 3)
    IS(234, machineRegion, 10)
    IS(235, machineRegion, 11)
    IS(236, machineRegion, 12)
    NEEDS(303, allRanked, 110)
    NEEDS(304, allRanked, 120)
    NEEDS(305, allRanked, 130)
    NEEDS(306, allRanked, 140)
    NEEDS(307, allRanked, 150)
    NEEDS(308, allRanked, 160)
    NEEDS(309, allRanked, 170)
    NEEDS(310, allRanked, 180)
    NEEDS(311, allRanked, 190)
    NEEDS(312, allRanked, 200)
    NEEDS(313, allRanked, 210)
    NEEDS(314, allRanked, 220)
    NEEDS(315, allRanked, 230)
    NEEDS(316, allRanked, 240)
    NEEDS(317, allRanked, 250)
    NEEDS(318, allRanked, 260)
    NEEDS(319, allRanked, 270)
    NEEDS(320, allRanked, 280)
    NEEDS(321, allRanked, 290)
    NEEDS(322, allRanked, 300)
    NEEDS(323, allMedals1, 1)
    NEEDS(324, allMedals1, 10)
    NEEDS(325, allMedals1, 20)
    NEEDS(326, allMedals1, 30)
    NEEDS(327, allMedals1, 40)
    NEEDS(328, allMedals1, 50)
    NEEDS(329, allMedals1, 60)
    NEEDS(330, allMedals1, 70)
    NEEDS(331, allMedals1, 80)
    NEEDS(332, allMedals1, 90)
    NEEDS(333, allMedals1, 100)
    NEEDS(334, allMedals1, 110)
    NEEDS(335, allMedals1, 120)
    NEEDS(336, allMedals1, 130)
    NEEDS(337, allMedals1, 140)
    NEEDS(338, allMedals1, 150)
    NEEDS(339, allMedals1, 160)
    NEEDS(340, allMedals1, 170)
    NEEDS(341, allMedals1, 180)
    NEEDS(342, allMedals1, 190)
    NEEDS(343, allMedals1, 200)
    NEEDS(344, allMedals1, 210)
    NEEDS(345, allMedals1, 220)
    NEEDS(346, allMedals1, 230)
    NEEDS(347, allMedals1, 240)
    NEEDS(348, allMedals1, 250)
    NEEDS(349, allMedals1, 260)
    NEEDS(350, allMedals1, 270)
    NEEDS(351, allMedals1, 280)
    NEEDS(352, allMedals1, 290)
    NEEDS(353, allMedals1, 300)
    NEEDS(354, allMedals2, 1)
    NEEDS(355, allMedals2, 10)
    NEEDS(356, allMedals2, 20)
    NEEDS(357, allMedals2, 30)
    NEEDS(358, allMedals2, 40)
    NEEDS(359, allMedals2, 50)
    NEEDS(360, allMedals2, 60)
    NEEDS(361, allMedals2, 70)
    NEEDS(362, allMedals2, 80)
    NEEDS(363, allMedals2, 90)
    NEEDS(364, allMedals2, 100)
    NEEDS(365, allMedals2, 110)
    NEEDS(366, allMedals2, 120)
    NEEDS(367, allMedals2, 130)
    NEEDS(368, allMedals2, 140)
    NEEDS(369, allMedals2, 150)
    NEEDS(370, allMedals2, 160)
    NEEDS(371, allMedals2, 170)
    NEEDS(372, allMedals2, 180)
    NEEDS(373, allMedals2, 190)
    NEEDS(374, allMedals2, 200)
    NEEDS(375, allMedals2, 210)
    NEEDS(376, allMedals2, 220)
    NEEDS(377, allMedals2, 230)
    NEEDS(378, allMedals2, 240)
    NEEDS(379, allMedals2, 250)
    NEEDS(380, allMedals2, 260)
    NEEDS(381, allMedals2, 270)
    NEEDS(382, allMedals2, 280)
    NEEDS(383, allMedals2, 290)
    NEEDS(384, allMedals2, 300)
    NEEDS(385, adlibs, 700)
    NEEDS(386, adlibs, 1000)
    NEEDS(387, adlibs, 1500)
    NEEDS(388, adlibs, 2000)
    NEEDS(389, adlibs, 2500)
    NEEDS(390, adlibs, 3000)
    NEEDS(391, noMisses, 300)
    NEEDS(392, noMisses, 350)
    NEEDS(393, noMisses, 400)
    NEEDS(394, noMisses, 450)
    NEEDS(395, noMisses, 500)
    NEEDS(396, noMisses, 550)
    NEEDS(397, noMisses, 600)
    NEEDS(398, noMisses, 650)
    NEEDS(399, noMisses, 700)
    NEEDS(400, noMisses, 750)
    NEEDS(401, noMisses, 800)
    NEEDS(402, noMisses, 850)
    NEEDS(403, noMisses, 900)
    NEEDS(404, noMisses, 950)
    NEEDS(405, noMisses, 1000)
    NEEDS(406, fullChains, 300)
    NEEDS(407, fullChains, 350)
    NEEDS(408, fullChains, 400)
    NEEDS(409, fullChains, 450)
    NEEDS(410, fullChains, 500)
    NEEDS(411, fullChains, 550)
    NEEDS(412, fullChains, 600)
    NEEDS(413, fullChains, 650)
    NEEDS(414, fullChains, 700)
    NEEDS(415, fullChains, 750)
    NEEDS(416, fullChains, 800)
    NEEDS(417, fullChains, 850)
    NEEDS(418, fullChains, 900)
    NEEDS(419, fullChains, 950)
    NEEDS(420, fullChains, 1000)
    NEEDS(421, ranked[0], 125)
    NEEDS(422, ranked[0], 150)
    NEEDS(423, ranked[0], 175)
    NEEDS(424, ranked[0], 200)
    NEEDS(425, ranked[0], 225)
    NEEDS(426, ranked[0], 250)
    NEEDS(427, ranked[0], 275)
    NEEDS(428, ranked[0], 300)
    NEEDS(429, ranked[1], 125)
    NEEDS(430, ranked[1], 150)
    NEEDS(431, ranked[1], 175)
    NEEDS(432, ranked[1], 200)
    NEEDS(433, ranked[1], 225)
    NEEDS(434, ranked[1], 250)
    NEEDS(435, ranked[1], 275)
    NEEDS(436, ranked[1], 300)
    NEEDS(437, ranked[2], 125)
    NEEDS(438, ranked[2], 150)
    NEEDS(439, ranked[2], 175)
    NEEDS(440, ranked[2], 200)
    NEEDS(441, ranked[2], 225)
    NEEDS(442, ranked[2], 250)
    NEEDS(443, ranked[2], 275)
    NEEDS(444, ranked[2], 300)
    NEEDS(445, ranked[3], 1)
    NEEDS(446, ranked[3], 5)
    NEEDS(447, ranked[3], 10)
    NEEDS(448, ranked[3], 20)
    NEEDS(449, ranked[3], 30)
    NEEDS(450, ranked[3], 50)
    NEEDS(451, ranked[3], 70)
    NEEDS(452, ranked[3], 90)
    NEEDS(453, ranked[3], 100)
    NEEDS(454, ranked[3], 125)
    NEEDS(455, ranked[3], 150)
    NEEDS(456, ranked[3], 175)
    NEEDS(457, ranked[3], 200)
    NEEDS(458, ranked[3], 225)
    NEEDS(459, ranked[3], 250)
    NEEDS(460, ranked[3], 275)
    NEEDS(461, ranked[3], 300)
    NEEDS(462, itemClears4, 100)
    NEEDS(463, itemClears5, 100)
    NEEDS(464, itemClears6, 100)
    NEEDS(465, itemClears7, 100)
    NEEDS(466, itemClears8, 100)
    NEEDS(467, itemClears9, 100)
    NEEDS(468, itemClears10, 100)
    NEEDS(469, itemClears12, 1)
    NEEDS(470, itemClears12, 10)
    NEEDS(471, itemClears12, 30)
    NEEDS(472, itemClears12, 50)
    NEEDS(473, itemClears12, 100)
    NEEDS(474, itemClears13, 1)
    NEEDS(475, itemClears13, 10)
    NEEDS(476, itemClears13, 30)
    NEEDS(477, itemClears13, 50)
    NEEDS(478, itemClears13, 100)
    NEEDS(570, localWins, 1)
    NEEDS(571, localWins, 10)
    NEEDS(572, localWins, 25)
    NEEDS(573, localWins, 50)
    NEEDS(574, localWins, 75)
    NEEDS(575, localWins, 100)
    NEEDS(576, localWins, 200)
    NEEDS(577, localWins, 300)
    NEEDS(578, localWins, 400)
    NEEDS(579, localWins, 500)
    NEEDS(580, localWins, 1000)
    NEEDS(1999, allRanked, 310)
    NEEDS(2000, allRanked, 320)
    NEEDS(2001, allRanked, 330)
    NEEDS(2002, allRanked, 340)
    NEEDS(2003, allRanked, 350)
    NEEDS(2004, allRanked, 360)
    NEEDS(2005, allRanked, 370)
    NEEDS(2006, allRanked, 380)
    NEEDS(2007, allRanked, 390)
    NEEDS(2008, allRanked, 400)
    NEEDS(2009, allRanked, 410)
    NEEDS(2010, allRanked, 420)
    NEEDS(2011, allRanked, 430)
    NEEDS(2012, allRanked, 440)
    NEEDS(2013, allRanked, 450)
    NEEDS(2014, allRanked, 460)
    NEEDS(2015, allRanked, 470)
    NEEDS(2016, allRanked, 480)
    NEEDS(2017, allRanked, 490)
    NEEDS(2018, allRanked, 500)
    NEEDS(2019, allMedals1, 310)
    NEEDS(2020, allMedals1, 320)
    NEEDS(2021, allMedals1, 330)
    NEEDS(2022, allMedals1, 340)
    NEEDS(2023, allMedals1, 350)
    NEEDS(2024, allMedals1, 360)
    NEEDS(2025, allMedals1, 370)
    NEEDS(2026, allMedals1, 380)
    NEEDS(2027, allMedals1, 390)
    NEEDS(2028, allMedals1, 400)
    NEEDS(2029, allMedals1, 410)
    NEEDS(2030, allMedals1, 420)
    NEEDS(2031, allMedals1, 430)
    NEEDS(2032, allMedals1, 440)
    NEEDS(2033, allMedals1, 450)
    NEEDS(2034, allMedals1, 460)
    NEEDS(2035, allMedals1, 470)
    NEEDS(2036, allMedals1, 480)
    NEEDS(2037, allMedals1, 490)
    NEEDS(2038, allMedals1, 500)
    NEEDS(2039, allMedals2, 310)
    NEEDS(2040, allMedals2, 320)
    NEEDS(2041, allMedals2, 330)
    NEEDS(2042, allMedals2, 340)
    NEEDS(2043, allMedals2, 350)
    NEEDS(2044, allMedals2, 360)
    NEEDS(2045, allMedals2, 370)
    NEEDS(2046, allMedals2, 380)
    NEEDS(2047, allMedals2, 390)
    NEEDS(2048, allMedals2, 400)
    NEEDS(2049, allMedals2, 410)
    NEEDS(2050, allMedals2, 420)
    NEEDS(2051, allMedals2, 430)
    NEEDS(2052, allMedals2, 440)
    NEEDS(2053, allMedals2, 450)
    NEEDS(2054, allMedals2, 460)
    NEEDS(2055, allMedals2, 470)
    NEEDS(2056, allMedals2, 480)
    NEEDS(2057, allMedals2, 490)
    NEEDS(2058, allMedals2, 500)
    NEEDS(2059, noMisses, 1050)
    NEEDS(2060, noMisses, 1100)
    NEEDS(2061, noMisses, 1150)
    NEEDS(2062, noMisses, 1200)
    NEEDS(2063, noMisses, 1250)
    NEEDS(2064, noMisses, 1300)
    NEEDS(2065, noMisses, 1350)
    NEEDS(2066, noMisses, 1400)
    NEEDS(2067, noMisses, 1450)
    NEEDS(2068, noMisses, 1500)
    NEEDS(2069, fullChains, 1050)
    NEEDS(2070, fullChains, 1100)
    NEEDS(2071, fullChains, 1150)
    NEEDS(2072, fullChains, 1200)
    NEEDS(2073, fullChains, 1250)
    NEEDS(2074, fullChains, 1300)
    NEEDS(2075, fullChains, 1350)
    NEEDS(2076, fullChains, 1400)
    NEEDS(2077, fullChains, 1450)
    NEEDS(2078, fullChains, 1500)
    NEEDS(2079, ranked[0], 325)
    NEEDS(2080, ranked[0], 350)
    NEEDS(2081, ranked[0], 375)
    NEEDS(2082, ranked[0], 400)
    NEEDS(2083, ranked[0], 425)
    NEEDS(2084, ranked[0], 450)
    NEEDS(2085, ranked[0], 475)
    NEEDS(2086, ranked[0], 500)
    NEEDS(2087, ranked[1], 325)
    NEEDS(2088, ranked[1], 350)
    NEEDS(2089, ranked[1], 375)
    NEEDS(2090, ranked[1], 400)
    NEEDS(2091, ranked[1], 425)
    NEEDS(2092, ranked[1], 450)
    NEEDS(2093, ranked[1], 475)
    NEEDS(2094, ranked[1], 500)
    NEEDS(2095, ranked[2], 325)
    NEEDS(2096, ranked[2], 350)
    NEEDS(2097, ranked[2], 375)
    NEEDS(2098, ranked[2], 400)
    NEEDS(2099, ranked[2], 425)
    NEEDS(2100, ranked[2], 450)
    NEEDS(2101, ranked[2], 475)
    NEEDS(2102, ranked[2], 500)
    IS(2174, machineRegion, 13)
    NEEDS(2271, perfects, 1)
    NEEDS(2272, perfects, 5)
    NEEDS(2273, perfects, 10)
    NEEDS(2274, perfects, 20)
    NEEDS(2275, perfects, 30)
    NEEDS(2276, perfects, 40)
    NEEDS(2277, perfects, 50)
    NEEDS(2278, perfects, 60)
    NEEDS(2279, perfects, 70)
    NEEDS(2280, perfects, 80)
    NEEDS(2281, perfects, 90)
    NEEDS(2282, perfects, 100)
    NEEDS(2283, perfects, 125)
    NEEDS(2284, perfects, 150)
    NEEDS(2285, perfects, 175)
    NEEDS(2286, perfects, 200)
    NEEDS(2287, perfects, 225)
    NEEDS(2288, perfects, 250)
    NEEDS(2289, perfects, 275)
    NEEDS(2290, perfects, 300)
    NEEDS(2291, perfects, 325)
    NEEDS(2292, perfects, 350)
    NEEDS(2293, perfects, 375)
    NEEDS(2294, perfects, 400)
    NEEDS(2295, perfects, 425)
    NEEDS(2296, perfects, 450)
    NEEDS(2297, perfects, 475)
    NEEDS(2298, perfects, 500)
    NEEDS(2299, perfects, 525)
    NEEDS(2300, perfects, 550)
    NEEDS(2301, perfects, 575)
    NEEDS(2302, perfects, 600)
    NEEDS(2303, perfects, 625)
    NEEDS(2304, perfects, 650)
    NEEDS(2305, perfects, 675)
    NEEDS(2306, perfects, 700)
    NEEDS(2307, perfects, 725)
    NEEDS(2308, perfects, 750)
    NEEDS(2309, perfects, 775)
    NEEDS(2310, perfects, 800)
    NEEDS(2311, perfects, 825)
    NEEDS(2312, perfects, 850)
    NEEDS(2313, perfects, 875)
    NEEDS(2314, perfects, 900)
    NEEDS(2315, perfects, 925)
    NEEDS(2316, perfects, 950)
    NEEDS(2317, perfects, 975)
    NEEDS(2318, perfects, 1000)
    NEEDS(2319, perfects, 1025)
    NEEDS(2320, perfects, 1050)
    NEEDS(2321, perfects, 1075)
    NEEDS(2322, perfects, 1100)
    NEEDS(2323, perfects, 1125)
    NEEDS(2324, perfects, 1150)
    NEEDS(2325, perfects, 1175)
    NEEDS(2326, perfects, 1200)
    NEEDS(2327, perfects, 1225)
    NEEDS(2328, perfects, 1250)
    NEEDS(2329, perfects, 1275)
    NEEDS(2330, perfects, 1300)
    NEEDS(2331, perfects, 1325)
    NEEDS(2332, perfects, 1350)
    NEEDS(2333, perfects, 1375)
    NEEDS(2334, perfects, 1400)
    NEEDS(2335, perfects, 1425)
    NEEDS(2336, perfects, 1450)
    NEEDS(2337, perfects, 1475)
    NEEDS(2338, perfects, 1500)
    NEEDS(2339, onlineWins, 1)
    NEEDS(2340, onlineWins, 10)
    NEEDS(2341, onlineWins, 25)
    NEEDS(2342, onlineWins, 50)
    NEEDS(2343, onlineWins, 75)
    NEEDS(2344, onlineWins, 100)
    NEEDS(2345, onlineWins, 200)
    NEEDS(2346, onlineWins, 300)
    NEEDS(2347, onlineWins, 400)
    NEEDS(2348, onlineWins, 500)
    NEEDS(2349, onlineWins, 600)
    NEEDS(2350, onlineWins, 700)
    NEEDS(2351, onlineWins, 800)
    NEEDS(2352, onlineWins, 900)
    NEEDS(2353, onlineWins, 1000)
    NEEDS(2354, onlineWins, 1500)
    NEEDS(2355, onlineWins, 2000)
    NEEDS(2356, onlineWins, 2500)
    NEEDS(2357, onlineWins, 3000)
    NEEDS(2358, onlineWins, 3500)
    NEEDS(2359, onlineWins, 4000)
    NEEDS(2360, onlineWins, 4500)
    NEEDS(2361, onlineWins, 5000)
    NEEDS(2362, onlineWins, 5500)
    NEEDS(2363, onlineWins, 6000)
    NEEDS(2364, onlineWins, 6500)
    NEEDS(2365, onlineWins, 7000)
    NEEDS(2366, onlineWins, 7500)
    NEEDS(2367, onlineWins, 8000)
    NEEDS(2368, onlineWins, 8500)
    NEEDS(2369, onlineWins, 9000)
    NEEDS(2370, onlineWins, 9500)
    NEEDS(2371, onlineWins, 10000)
    NEEDS(2372, met[0], 1)
    NEEDS(2373, met[1], 1)
    NEEDS(2374, met[2], 1)
    NEEDS(2375, met[3], 1)
    NEEDS(2376, met[4], 1)
    NEEDS(2377, met[5], 1)
    NEEDS(2378, met[6], 1)
    NEEDS(2379, met[7], 1)
    NEEDS(2380, met[8], 1)
    NEEDS(2381, met[9], 1)
    NEEDS(2382, met[10], 1)
    NEEDS(2383, met[11], 1)
    NEEDS(2384, met[12], 1)
    NEEDS(2385, met[13], 1)
    NEEDS(2386, met[14], 1)
    NEEDS(2387, met[15], 1)
    NEEDS(2388, met[16], 1)
    NEEDS(2389, met[17], 1)
    NEEDS(2390, met[18], 1)
    NEEDS(2391, met[19], 1)
    NEEDS(2392, met[20], 1)
    NEEDS(2393, met[21], 1)
    NEEDS(2394, met[22], 1)
    NEEDS(2395, met[23], 1)
    NEEDS(2396, met[24], 1)
    NEEDS(2397, met[25], 1)
    NEEDS(2398, met[26], 1)
    NEEDS(2399, met[27], 1)
    NEEDS(2400, met[28], 1)
    NEEDS(2401, met[29], 1)
    NEEDS(2402, met[30], 1)
    NEEDS(2403, met[31], 1)
    NEEDS(2404, met[32], 1)
    NEEDS(2405, met[33], 1)
    NEEDS(2406, met[34], 1)
    NEEDS(2407, met[35], 1)
    NEEDS(2408, met[36], 1)
    NEEDS(2409, met[37], 1)
    NEEDS(2410, met[38], 1)
    NEEDS(2411, met[39], 1)
    NEEDS(2412, met[40], 1)
    NEEDS(2413, met[41], 1)
    NEEDS(2414, met[42], 1)
    NEEDS(2415, met[43], 1)
    NEEDS(2416, met[44], 1)
    NEEDS(2417, met[45], 1)
    NEEDS(2418, met[46], 1)
    NEEDS(2419, met[47], 1)
    NEEDS(2420, met[48], 1)
    NEEDS(2421, met[49], 1)
    NEEDS(2422, met[50], 1)
    NEEDS(2423, met[51], 1)
    NEEDS(2424, met[52], 1)
    NEEDS(2425, met[53], 1)
    NEEDS(2426, met[54], 1)
    NEEDS(2427, met[0], 10)
    NEEDS(2428, met[1], 10)
    NEEDS(2429, met[2], 10)
    NEEDS(2430, met[3], 10)
    NEEDS(2431, met[4], 10)
    NEEDS(2432, met[5], 10)
    NEEDS(2433, met[6], 10)
    NEEDS(2434, met[7], 10)
    NEEDS(2435, met[8], 10)
    NEEDS(2436, met[9], 10)
    NEEDS(2437, met[10], 10)
    NEEDS(2438, met[11], 10)
    NEEDS(2439, met[12], 10)
    NEEDS(2440, met[13], 10)
    NEEDS(2441, met[14], 10)
    NEEDS(2442, met[15], 10)
    NEEDS(2443, met[16], 10)
    NEEDS(2444, met[17], 10)
    NEEDS(2445, met[18], 10)
    NEEDS(2446, met[19], 10)
    NEEDS(2447, met[20], 10)
    NEEDS(2448, met[21], 10)
    NEEDS(2449, met[22], 10)
    NEEDS(2450, met[23], 10)
    NEEDS(2451, met[24], 10)
    NEEDS(2452, met[25], 10)
    NEEDS(2453, met[26], 10)
    NEEDS(2454, met[27], 10)
    NEEDS(2455, met[28], 10)
    NEEDS(2456, met[29], 10)
    NEEDS(2457, met[30], 10)
    NEEDS(2458, met[31], 10)
    NEEDS(2459, met[32], 10)
    NEEDS(2460, met[33], 10)
    NEEDS(2461, met[34], 10)
    NEEDS(2462, met[35], 10)
    NEEDS(2463, met[36], 10)
    NEEDS(2464, met[37], 10)
    NEEDS(2465, met[38], 10)
    NEEDS(2466, met[39], 10)
    NEEDS(2467, met[40], 10)
    NEEDS(2468, met[41], 10)
    NEEDS(2469, met[42], 10)
    NEEDS(2470, met[43], 10)
    NEEDS(2471, met[44], 10)
    NEEDS(2472, met[45], 10)
    NEEDS(2473, met[46], 10)
    NEEDS(2474, met[47], 10)
    NEEDS(2475, met[48], 10)
    NEEDS(2476, met[49], 10)
    NEEDS(2477, met[50], 10)
    NEEDS(2478, met[51], 10)
    NEEDS(2479, met[52], 10)
    NEEDS(2480, met[53], 10)
    NEEDS(2481, met[54], 10)
    NEEDS(2482, regionsMet, 3)
    NEEDS(2483, regionsMet, 5)
    NEEDS(2484, regionsMet, 10)
    NEEDS(2485, regionsMet, 15)
    NEEDS(2486, regionsMet, 20)
    NEEDS(2487, regionsMet, 25)
    NEEDS(2488, regionsMet, 30)
    NEEDS(2489, regionsMet, 35)
    NEEDS(2490, regionsMet, 40)
    NEEDS(2491, regionsMet, 47)
    NEEDS(2492, regionsMetOften, 3)
    NEEDS(2493, regionsMetOften, 5)
    NEEDS(2494, regionsMetOften, 10)
    NEEDS(2495, regionsMetOften, 15)
    NEEDS(2496, regionsMetOften, 20)
    NEEDS(2497, regionsMetOften, 25)
    NEEDS(2498, regionsMetOften, 30)
    NEEDS(2499, regionsMetOften, 35)
    NEEDS(2500, regionsMetOften, 40)
    NEEDS(2501, regionsMetOften, 47)
    IS(2796, machineRegion, 15)
    NEEDS(2797, met[55], 1)
    NEEDS(2798, met[55], 10)
    NEEDS(3299, allRanked, 510)
    NEEDS(3300, allRanked, 520)
    NEEDS(3301, allRanked, 530)
    NEEDS(3302, allRanked, 540)
    NEEDS(3303, allRanked, 550)
    NEEDS(3304, allRanked, 560)
    NEEDS(3305, allRanked, 570)
    NEEDS(3306, allRanked, 580)
    NEEDS(3307, allRanked, 590)
    NEEDS(3308, allRanked, 600)
    NEEDS(3309, allRanked, 610)
    NEEDS(3310, allRanked, 620)
    NEEDS(3311, allRanked, 630)
    NEEDS(3312, allRanked, 640)
    NEEDS(3313, allRanked, 650)
    NEEDS(3314, allRanked, 660)
    NEEDS(3315, allRanked, 670)
    NEEDS(3316, allRanked, 680)
    NEEDS(3317, allRanked, 690)
    NEEDS(3318, allRanked, 700)
    NEEDS(3319, allRanked, 710)
    NEEDS(3320, allRanked, 720)
    NEEDS(3321, allRanked, 730)
    NEEDS(3322, allRanked, 740)
    NEEDS(3323, allRanked, 750)
    NEEDS(3324, allRanked, 760)
    NEEDS(3325, allRanked, 770)
    NEEDS(3326, allRanked, 780)
    NEEDS(3327, allRanked, 790)
    NEEDS(3328, allRanked, 800)
    NEEDS(3329, allMedals1, 510)
    NEEDS(3330, allMedals1, 520)
    NEEDS(3331, allMedals1, 530)
    NEEDS(3332, allMedals1, 540)
    NEEDS(3333, allMedals1, 550)
    NEEDS(3334, allMedals1, 560)
    NEEDS(3335, allMedals1, 570)
    NEEDS(3336, allMedals1, 580)
    NEEDS(3337, allMedals1, 590)
    NEEDS(3338, allMedals1, 600)
    NEEDS(3339, allMedals1, 610)
    NEEDS(3340, allMedals1, 620)
    NEEDS(3341, allMedals1, 630)
    NEEDS(3342, allMedals1, 640)
    NEEDS(3343, allMedals1, 650)
    NEEDS(3344, allMedals1, 660)
    NEEDS(3345, allMedals1, 670)
    NEEDS(3346, allMedals1, 680)
    NEEDS(3347, allMedals1, 690)
    NEEDS(3348, allMedals1, 700)
    NEEDS(3349, allMedals1, 710)
    NEEDS(3350, allMedals1, 720)
    NEEDS(3351, allMedals1, 730)
    NEEDS(3352, allMedals1, 740)
    NEEDS(3353, allMedals1, 750)
    NEEDS(3354, allMedals1, 760)
    NEEDS(3355, allMedals1, 770)
    NEEDS(3356, allMedals1, 780)
    NEEDS(3357, allMedals1, 790)
    NEEDS(3358, allMedals1, 800)
    NEEDS(3359, allMedals2, 510)
    NEEDS(3360, allMedals2, 520)
    NEEDS(3361, allMedals2, 530)
    NEEDS(3362, allMedals2, 540)
    NEEDS(3363, allMedals2, 550)
    NEEDS(3364, allMedals2, 560)
    NEEDS(3365, allMedals2, 570)
    NEEDS(3366, allMedals2, 580)
    NEEDS(3367, allMedals2, 590)
    NEEDS(3368, allMedals2, 600)
    NEEDS(3369, allMedals2, 610)
    NEEDS(3370, allMedals2, 620)
    NEEDS(3371, allMedals2, 630)
    NEEDS(3372, allMedals2, 640)
    NEEDS(3373, allMedals2, 650)
    NEEDS(3374, allMedals2, 660)
    NEEDS(3375, allMedals2, 670)
    NEEDS(3376, allMedals2, 680)
    NEEDS(3377, allMedals2, 690)
    NEEDS(3378, allMedals2, 700)
    NEEDS(3379, allMedals2, 710)
    NEEDS(3380, allMedals2, 720)
    NEEDS(3381, allMedals2, 730)
    NEEDS(3382, allMedals2, 740)
    NEEDS(3383, allMedals2, 750)
    NEEDS(3384, allMedals2, 760)
    NEEDS(3385, allMedals2, 770)
    NEEDS(3386, allMedals2, 780)
    NEEDS(3387, allMedals2, 790)
    NEEDS(3388, allMedals2, 800)
    NEEDS(3389, perfects, 1525)
    NEEDS(3390, perfects, 1550)
    NEEDS(3391, perfects, 1575)
    NEEDS(3392, perfects, 1600)
    NEEDS(3393, perfects, 1625)
    NEEDS(3394, perfects, 1650)
    NEEDS(3395, perfects, 1675)
    NEEDS(3396, perfects, 1700)
    NEEDS(3397, perfects, 1725)
    NEEDS(3398, perfects, 1750)
    NEEDS(3399, perfects, 1775)
    NEEDS(3400, perfects, 1800)
    NEEDS(3401, perfects, 1825)
    NEEDS(3402, perfects, 1850)
    NEEDS(3403, perfects, 1875)
    NEEDS(3404, perfects, 1900)
    NEEDS(3405, perfects, 1925)
    NEEDS(3406, perfects, 1950)
    NEEDS(3407, perfects, 1975)
    NEEDS(3408, perfects, 2000)
    NEEDS(3409, perfects, 2025)
    NEEDS(3410, perfects, 2050)
    NEEDS(3411, perfects, 2075)
    NEEDS(3412, perfects, 2100)
    NEEDS(3413, perfects, 2125)
    NEEDS(3414, perfects, 2150)
    NEEDS(3415, perfects, 2175)
    NEEDS(3416, perfects, 2200)
    NEEDS(3417, perfects, 2225)
    NEEDS(3418, perfects, 2250)
    NEEDS(3419, perfects, 2275)
    NEEDS(3420, perfects, 2300)
    NEEDS(3421, perfects, 2325)
    NEEDS(3422, perfects, 2350)
    NEEDS(3423, perfects, 2375)
    NEEDS(3424, perfects, 2400)
    NEEDS(3425, ranked[0], 525)
    NEEDS(3426, ranked[0], 550)
    NEEDS(3427, ranked[0], 575)
    NEEDS(3428, ranked[0], 600)
    NEEDS(3429, ranked[0], 625)
    NEEDS(3430, ranked[0], 650)
    NEEDS(3431, ranked[0], 675)
    NEEDS(3432, ranked[0], 700)
    NEEDS(3433, ranked[0], 725)
    NEEDS(3434, ranked[0], 750)
    NEEDS(3435, ranked[0], 775)
    NEEDS(3436, ranked[0], 800)
    NEEDS(3437, ranked[1], 525)
    NEEDS(3438, ranked[1], 550)
    NEEDS(3439, ranked[1], 575)
    NEEDS(3440, ranked[1], 600)
    NEEDS(3441, ranked[1], 625)
    NEEDS(3442, ranked[1], 650)
    NEEDS(3443, ranked[1], 675)
    NEEDS(3444, ranked[1], 700)
    NEEDS(3445, ranked[1], 725)
    NEEDS(3446, ranked[1], 750)
    NEEDS(3447, ranked[1], 775)
    NEEDS(3448, ranked[1], 800)
    NEEDS(3449, ranked[2], 525)
    NEEDS(3450, ranked[2], 550)
    NEEDS(3451, ranked[2], 575)
    NEEDS(3452, ranked[2], 600)
    NEEDS(3453, ranked[2], 625)
    NEEDS(3454, ranked[2], 650)
    NEEDS(3455, ranked[2], 675)
    NEEDS(3456, ranked[2], 700)
    NEEDS(3457, ranked[2], 725)
    NEEDS(3458, ranked[2], 750)
    NEEDS(3459, ranked[2], 775)
    NEEDS(3460, ranked[2], 800)
    NEEDS(3461, noMisses, 1550)
    NEEDS(3462, noMisses, 1600)
    NEEDS(3463, noMisses, 1650)
    NEEDS(3464, noMisses, 1700)
    NEEDS(3465, noMisses, 1750)
    NEEDS(3466, noMisses, 1800)
    NEEDS(3467, noMisses, 1850)
    NEEDS(3468, noMisses, 1900)
    NEEDS(3469, noMisses, 1950)
    NEEDS(3470, noMisses, 2000)
    NEEDS(3471, noMisses, 2050)
    NEEDS(3472, noMisses, 2100)
    NEEDS(3473, noMisses, 2150)
    NEEDS(3474, noMisses, 2200)
    NEEDS(3475, noMisses, 2250)
    NEEDS(3476, noMisses, 2300)
    NEEDS(3477, noMisses, 2350)
    NEEDS(3478, noMisses, 2400)
    NEEDS(3479, fullChains, 1550)
    NEEDS(3480, fullChains, 1600)
    NEEDS(3481, fullChains, 1650)
    NEEDS(3482, fullChains, 1700)
    NEEDS(3483, fullChains, 1750)
    NEEDS(3484, fullChains, 1800)
    NEEDS(3485, fullChains, 1850)
    NEEDS(3486, fullChains, 1900)
    NEEDS(3487, fullChains, 1950)
    NEEDS(3488, fullChains, 2000)
    NEEDS(3489, fullChains, 2050)
    NEEDS(3490, fullChains, 2100)
    NEEDS(3491, fullChains, 2150)
    NEEDS(3492, fullChains, 2200)
    NEEDS(3493, fullChains, 2250)
    NEEDS(3494, fullChains, 2300)
    NEEDS(3495, fullChains, 2350)
    NEEDS(3496, fullChains, 2400)
    }
    return won;
}
#undef NEEDS
#undef IS
#undef HAS_PLAYED_IN

/** Closes the navigator's window and the tunnel. */
// FUNCTION: GC471 0x00600b70
static int CloseScreen(CSeq_Base* script)
{
    Talker()->Close();
    Common3D()->Close();
    return 1;
}

/** Stops drawing the title in the window. */
// FUNCTION: GC471 0x00600ba0
static int HideTitle(CSeq_Base* script)
{
    titleShown = false;
    return 1;
}

/** Draws the new title in the window that has just opened. */
// FUNCTION: GC471 0x00600bc0
static int ShowTitle(CSeq_Base* script)
{
    titleShown = true;
    return 1;
}

/**
 * Starts the last wait of the screen, 15 seconds. In a player's first game it opens the page about coins instead.
 */
// FUNCTION: GC471 0x00600be0
static int StartLastWait(CSeq_Base* script)
{
    Session* session = CurrentSession();
    timeLeft = 15.9f;
    explainTime = 90.9f;
#ifdef PC_EDITION                  // the page about coins only tells of the official web site
    explainTime = 0.0f;
    if (true) {
#else
    if (session->GamesStarted() > 1) {
#endif
        Common2D()->time->Set((int)timeLeft, true, 5);
        SHOW_LIMIT(Common2D());
#ifdef PC_EDITION
        Common2D()->ShowControls(1, 13, GUIDE_NONE, GUIDE_NONE, false);
#else
        Common2D()->ShowControls(2, 13, 9, GUIDE_NONE, false);
#endif
        explaining = false;
    } else {
        script->Movie()->Goto("jf_gmexp_start");
        explaining = true;
        moving = true;
    }
    return 1;
}

/** Starts the wait of 5 seconds for the window of a title. */
// FUNCTION: GC471 0x00600cb0
static int StartTitleWait(CSeq_Base* script)
{
    timeLeft = 5.9f;
    Common2D()->time->Set((int)timeLeft, false, 5);
    SHOW_LIMIT(Common2D());
    Common2D()->ShowControls(4, 13, GUIDE_NONE, GUIDE_NONE, false);
    return 1;
}

/**
 * Opens the list of new titles, or says that there are none.
 *
 * The list has room for six. With more titles the movie shows its part `jf_title_and_start` as well.
 */
// FUNCTION: GC471 0x00600d40
static int ShowTitles(CSeq_Base* script)
{
    titlesShown = true;
    if (newTitles.size() > 6) {
        script->Movie()->Goto("jf_title_and_start");
    } else if (newTitles.size() == 0) {
        script->Movie()->Goto("jf_notitle_start");
    }
    return 1;
}

// FUNCTION: GC471 0x00600da0
void CRewardTask::Close()
{
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x00600dc0
CRewardTask::~CRewardTask()
{
}

// FUNCTION: GC471 0x00600df0
int CRewardTask::NoChildren()
{
    for (int i = 0; i < (int)songs.size(); i++) {
        if (!songs.at(i).shared && !songs.at(i).picture->Loaded()) {
            return 0;
        }
    }
    return CSeqTaskBase::NoChildren();
}

/**
 * Asks whether every new title has had its window. If not, it writes the next one into the window.
 *
 * The window shows the title's TitleData::text14, and TitleData::note as the next goal if the title has one.
 * @quirk Only the first six new titles get a window. The player owns the others too, but is not told which they are.
 */
// FUNCTION: GC471 0x00600e60
static int NoMoreTitles(CSeq_Base* script)
{
    for (unsigned i = 0; i < min(newTitles.size(), 6); i++) {
        if (!newTitles.at(i).told) {
            char text[256];
            TextField* fieldNo;
            TitleData* title = Avatars()->Title(newTitles.at(i).id);
            ConvertText(title->text14, -1, text, 256);
            fieldNo = script->Movie()->FindField("imc_leff_w/imc_leff_text/txt_leff");
            fieldNo->SetText(text);
            if (title->note[0] != 0) {
                script->Movie()->Goto("jf_nexttarget_on");
                ConvertText(title->note, -1, text, 256);
                fieldNo = script->Movie()->FindField("imc_leff_w/imc_leff_text/txt_leff_next");
                fieldNo->SetText(text);
            } else {
                script->Movie()->Goto("jf_nexttarget_off");
            }
            newTitles.at(i).told = true;
            titleOnScreen = newTitles.at(i).id;
            return 0;
        }
    }
    return 1;
}

// FUNCTION: GC471 0x00601030
void CRewardTask::Init()
{
    CSeqTaskBase::Init();
    CVarArray* row = config->Table("MovieList")->At(0)->Row();
    ConvertText(row->Text(0), -1, movieFile, 128);
    loading = 0;
    titlesShown = false;
    titleShown = false;
}

// FUNCTION: GC471 0x006010b0
CRewardTask::CRewardTask()
{
}

/** Draws the title that the open window tells about. Queued by CRewardTask::Draw() on top of the movie. */
// FUNCTION: GC471 0x006010f0
static void DrawTitle()
{
    if (titleShown) {
        Begin2D();
        DrawItem(titleOnScreen, 396.0f, 506.0f, 7, 1.0f, 1.0f);
        End2D();
    }
}

// FUNCTION: GC471 0x00601140
void CRewardTask::Draw()
{
    DrawList* listNo;
    Lists()->Take(&listNo);
    DrawCall call;
    call.draw = DrawTitle;
    AddDrawCall(listNo, 1400.0f, call);
    Lists()->Give(listNo);
    if (state == TASK_RUNNING) {
        Talker()->QueueDraw();
    }
    CSeqTaskBase::Draw();
}

// FUNCTION: GC471 0x00601210
void CRewardTask::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    if (CompareText(frame->name, "tg_m1_start") == 0) {
        songs.at(0).shown = true;
        moving = false;
    } else if (CompareText(frame->name, "tg_m2_start") == 0) {
        songs.at(1).shown = true;
        moving = false;
    } else if (CompareText(frame->name, "tg_m3_start") == 0) {
        songs.at(2).shown = true;
        moving = false;
    } else if (CompareText(frame->name, "tg_m4_start") == 0) {
        songs.at(3).shown = true;
        moving = false;
    } else if (CompareText(frame->name, "tg_gmexp_start") == 0) {
        Common2D()->time->Set((int)explainTime, true, 5);
        SHOW_LIMIT(Common2D());
        Common2D()->ShowControls(4, 15, GUIDE_NONE, GUIDE_NONE, false);
        moving = false;
    } else if (CompareText(frame->name, "tg_gmexp_end") == 0) {
        Common2D()->time->Set((int)timeLeft, true, 5);
        SHOW_LIMIT(Common2D());
        Common2D()->ShowControls(2, 13, 9, GUIDE_NONE, false);
        moving = false;
    }
    CSeqTaskBase::OnFrameLabel(clip, frame);
}

static int LoadSongs(CSeq_Base* script);
static int FillScreen(CSeq_Base* script);
static int SayBegin(CSeq_Base* script);
static int ShowSongs(CSeq_Base* script);
static int WaitTitle(CSeq_Base* script);
static int ShowTargets(CSeq_Base* script);
static int WaitLast(CSeq_Base* script);

/**
 * The script of CRewardTask.
 *
 * The panels of the songs, the coins, the list of new titles, a window for each of them, the progress, and a last wait.
 * Then the screen closes.
 */
// GLOBAL: GC471 0x007fb420
static SeqCommand rewardScript[] = {
    SeqWait(LoadSongs),
    SeqWait(FillScreen),
    SeqPlay("jf_reward_start"),
    SeqWaitLabel("tg_reward_start"),
    SeqWait(SayBegin),
    SeqWait(ShowSongs),
    SeqPlay("jf_total_start"),
    SeqWaitLabel("tg_total_start"),
    SeqDelay(0.5f),
    SeqPlay("jf_title_start"),
    SeqWaitLabel("tg_title_start"),
    SeqWait(ShowTitles),
    SeqDelay(0.5f),
    SeqIfSkip(NoMoreTitles, 11),
    SeqPlay("jf_w_start"),
    SeqWaitLabel("tg_w_start"),
    SeqWait(ShowTitle),
    SeqWait(StartTitleWait),
    SeqWait(WaitTitle),
    SeqWait(HideTitle),
    SeqPlay("jf_w_end"),
    SeqWaitLabel("tg_w_end"),
    SeqDelay(0.5f),
    SeqSkip(-10),
    SeqPlay("jf_target_start"),
    SeqWaitLabel("tg_target_start"),
    SeqDelay(0.5f),
    SeqIfSkip(ShowTargets, 2),
    SeqDelay(0.5f),
    SeqWait(StartLastWait),
    SeqWait(WaitLast),
    SeqPlay("jf_reward_end"),
    SeqWaitLabel("tg_reward_end"),
    SeqWait(CloseScreen),
    SeqDelay(1.0f),
    SeqDo(CloseTask),
    SeqGo(waitForever),
};

// FUNCTION: GC471 0x00601420
void CRewardTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        switch (loading) {
        case 0:
            loading = 2;
            break;
        case 1:
            break;
        case 2:
            {
                SeqSetup setup = { rewardScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, movieFile, "", 0 };
                CSeq_Base* script = new CSeq_Base;
                script->Setup(this, &setup);
                scripts.push_back(script);
            }
            state = TASK_RUNNING;
            break;
        }
        break;
    }
    CSeqTaskBase::Update();
}

/**
 * One progress line for ShowTargets(). If `count` is higher than before this game, it is shown.
 *
 * The line then plays its part `jf_target_re`.
 *
 * `field` and `text` are scratch variables, `better` is set to true. `before` is the member of CGameData with the count
 * at the start of the game, `number` the line's number in the movie, as a string.
 */
#define SHOW_TARGET(field, text, better, count, before, number)                                                        \
    if (count > Options()->before) {                                                                                   \
        field = script->Movie()->FindField("imc_target/imc_tx_current" number "/current/txt_current");                 \
        sprintf(text, "%d", count);                                                                                    \
        field->SetText(text);                                                                                          \
        script->Movie()->GotoAt("imc_target/imc_tx_current" number, "jf_target_re");                                   \
        better = true;                                                                                                 \
    }
/** Sum of a TitleTotals counter over the four difficulties. */
#define SUM(field) (totals.field[0] + totals.field[1] + totals.field[2] + totals.field[3])
/**
 * Shows which progress lines have grown in this game, and asks whether none has.
 *
 * The lines are clears, NO MISS, FULL CHAIN, PERFECT, S, S+ and S++. A sound plays if one has grown.
 */
// FUNCTION: GC471 0x006015d0
static int ShowTargets(CSeq_Base* script)
{
    TextField* field;
    char textData[128];
    bool curBetter = false;
    SHOW_TARGET(field, textData, curBetter, totals.clears, clearsBefore, "1")
    SHOW_TARGET(field, textData, curBetter, totals.noMisses, noMissesBefore, "2")
    SHOW_TARGET(field, textData, curBetter, totals.fullChains, fullChainsBefore, "3")
    SHOW_TARGET(field, textData, curBetter, totals.perfects, perfectsBefore, "7")
    SHOW_TARGET(field, textData, curBetter, SUM(ranked), ranksBefore, "4")
    SHOW_TARGET(field, textData, curBetter, SUM(medals1), medals1Before, "5")
    SHOW_TARGET(field, textData, curBetter, SUM(medals2), medals2Before, "6")
    if (curBetter) {
        GuideVoice()->Start(SOUND_EFFECT, "SE_VS_STAR", false, 0, 0, NULL);
    }
    return curBetter ? 0 : 1;
}

// FUNCTION: GC471 0x00601a70
void CRewardTask::Term()
{
    VoiceTask()->Stop();
    for (int i = 0; i < (int)songs.size(); i++) {
        if (!songs.at(i).shared && songs.at(i).picture != NULL) {
            delete songs.at(i).picture;
            songs.at(i).picture = NULL;
        }
    }
    std::vector<RewardSong>().swap(songs);
    std::vector<NewTitle>().swap(newTitles);
    VoiceTask()->SetMovie(MoviePtr(0));
    CSeqTaskBase::Term();
}

/**
 * Waits for a button or the end of the time limit. Left or right opens the page about coins as often as wanted.
 *
 * The time limit stands still while the page is open. The page has 90 seconds of its own for all openings together.
 * At the end the pictures of songs and titles are taken off the screen.
 */
// FUNCTION: GC471 0x00601be0
static int WaitLast(CSeq_Base* script)
{
    bool done = false;
    if (!moving) {
        if (!explaining) {
            if (timeLeft > 0.0f) {
                timeLeft = max(timeLeft - LIMIT_SECONDS(), 0.0f);
                Common2D()->time->Set((int)timeLeft, true, 5);
                if (timeLeft <= 0.0f) {
                    done = true;
                }
            }
            if (Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) {
                done = true;
            }
            if (done) {
                GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
                Common2D()->time->Clear();
                Common2D()->time->Hide();
                for (int i = 0; i < (int)songs.size(); i++) {
                    songs.at(i).shown = false;
                }
                newTitles.clear();
                Common2D()->HideControls();
                return 1;
            } else if (explainTime > 0.0f) {
                if (Inputs()->IsAnyPressed(EITHER_RIGHT, -1) || Inputs()->IsAnyPressed(EITHER_LEFT, -1)) {
                    GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
                    Common2D()->time->Clear();
                    Common2D()->time->Hide();
                    Common2D()->HideControls();
                    script->Movie()->Goto("jf_gmexp_start");
                    explaining = true;
                    moving = true;
                }
            }
        } else {
            if (explainTime > 0.0f) {
                explainTime = max(explainTime - LIMIT_SECONDS(), 0.0f);
                Common2D()->time->Set((int)explainTime, true, 5);
                if (explainTime <= 0.0f) {
                    done = true;
                }
            }
            if (Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) {
                done = true;
            }
            if (done) {
                GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
                Common2D()->time->Clear();
                Common2D()->time->Hide();
                Common2D()->HideControls();
                script->Movie()->Goto("jf_gmexp_end");
                explaining = false;
                moving = true;
            }
        }
    }
    return 0;
}

/** Waits until a button is pressed or the 5 seconds of a title's window are over. */
// FUNCTION: GC471 0x00601fb0
static int WaitTitle(CSeq_Base* script)
{
    bool done = false;
    if (timeLeft > 0.0f) {
        timeLeft = max(timeLeft - LIMIT_SECONDS(), 0.0f);
        Common2D()->time->Set((int)timeLeft, false, 5);
        if (timeLeft <= 0.0f) {
            done = true;
        }
    }
    if (Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) {
        done = true;
    }
    if (done) {
        GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
        Common2D()->time->Clear();
        Common2D()->time->Hide();
        Common2D()->HideControls();
        return 1;
    }
    return 0;
}

/**
 * Opens the panels of the songs one after the other, then lets the navigator speak about new titles.
 *
 * With the full set of lines the navigator speaks in any case, otherwise only if there are new titles.
 */
// FUNCTION: GC471 0x006020f0
static int ShowSongs(CSeq_Base* script)
{
    if (!moving) {
        for (int i = 0; i < (int)songs.size(); i++) {
            if (!songs.at(i).shown) {
                char text[64];
                sprintf(text, "jf_m%d_start", i + 1);
                script->Movie()->Goto(text);
                moving = true;
                return 0;
            }
        }
        if (SpeaksAbroad(Options()->navigatorId)) {
            VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 17, 0, 0, true, -1, NULL);
            if (newTitles.empty()) {
#ifdef PC_EDITION                  // she would speak of the official web site
                if (false) {
#else
                if (Region() == 0 || Options()->navigatorId != 1) {
#endif
                    VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 17, 1, 0, false, -1, NULL);
                }
            } else {
                VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 17, 2, 1, false, -1, NULL);
            }
        } else if (!newTitles.empty()) {
            VoiceTask()->Say(VOICE_SYSTEM, Options()->navigatorId, 17, 6, 0, false, -1, NULL);
        }
        return 1;
    }
    return 0;
}

/** Lets a navigator without the full set of lines say a common one. The others speak in ShowSongs(). */
// FUNCTION: GC471 0x00602290
static int SayBegin(CSeq_Base* script)
{
    if (!SpeaksAbroad(Options()->navigatorId)) {
        VoiceTask()->Say(VOICE_SYSTEM, Options()->navigatorId, 17, 0, 0, true, -1, NULL);
    }
    return 1;
}

/** Makes a row for each song of this game and starts to load its pictures, once for each song. */
// FUNCTION: GC471 0x006022e0
static int LoadSongs(CSeq_Base* script)
{
#ifdef PC_EDITION                  // Free Play: only the last songs, a panel that the movie lacks would never open
    const int firstSong = pc::songsNotShown((int)PlayerOf(Options()->localPlayer)->ResultCount());
    songs.resize(PlayerOf(Options()->localPlayer)->ResultCount() - firstSong);
#else
    songs.resize(PlayerOf(Options()->localPlayer)->ResultCount());
#endif
    for (int i = 0; i < (int)songs.size(); i++) {
        PlayResult result;
#ifdef PC_EDITION
        PlayerOf(Options()->localPlayer)->GetResult(i + firstSong, &result);
#else
        PlayerOf(Options()->localPlayer)->GetResult(i, &result);
#endif
        songs.at(i).picture = NULL;
        songs.at(i).song = result.stage;
        songs.at(i).shared = false;
        songs.at(i).shown = false;
        for (int j = 0; j < i; j++) {
            if (songs.at(i).song == songs.at(j).song) {
                songs.at(i).picture = songs.at(j).picture;
                songs.at(i).shared = true;
                break;
            }
        }
        if (!songs.at(i).shared) {
            SongData* song = Avatars()->Song(songs.at(i).song);
            songs.at(i).picture = new CSelectMusicInformation;
            songs.at(i).picture->Load(song);
        }
    }
    return 1;
}

/**
 * Rule for a contest title: sets `won` if a song of this game is on the contest's list.
 *
 * `count` and `list` are members of ExpConfig. The lists are in `expconfig.cfg` (`TenkaichiStageList1` to `3`).
 */
#define PLAYED_CONTEST(count, list)                                                                                    \
    for (unsigned k = 0; k < PlayerOf(Options()->localPlayer)->ResultCount(); k++) {                                   \
        PlayResult result;                                                                                             \
        PlayerOf(Options()->localPlayer)->GetResult(k, &result);                                                       \
        for (int n = 0; n < Exp()->count; n++) {                                                                       \
            if (Exp()->list.at(n) == result.stage) {                                                                   \
                won = true;                                                                                            \
                break;                                                                                                 \
            }                                                                                                          \
        }                                                                                                              \
        if (won) {                                                                                                     \
            break;                                                                                                     \
        }                                                                                                              \
    }
/** Adds the charts of `song` for which the session's count `test` is above 0 to the counter `field`. */
#define COUNT_CHARTS(field, test)                                                                                      \
    if (save->test(song, 0) > 0) { totals.field++; }                                                                \
    if (save->test(song, 1) > 0) { totals.field++; }                                                                \
    if (save->test(song, 2) > 0) { totals.field++; }                                                                \
    if (save->test(song, 3) > 0) { totals.field++; }
/** Adds the charts of `song` with at least the goal `medal` to the counter `field` of their difficulty. */
#define COUNT_MEDALS(field, medal)                                                                                     \
    if (save->BestMedal(song, 0) >= medal) { totals.field[0]++; }                                                   \
    if (save->BestMedal(song, 1) >= medal) { totals.field[1]++; }                                                   \
    if (save->BestMedal(song, 2) >= medal) { totals.field[2]++; }                                                   \
    if (save->BestMedal(song, 3) >= medal) { totals.field[3]++; }

/** The network service, the same object as NetFiles(), with one more function. */
class RegionFiles {
public:
    /**
     * In which country the cabinet stands: 0 Japan, others by number, -1 unknown.
     *
     * The original makes it from the network's region code. 1 to 47 are the prefectures and all give 0, codes from
     * 10001 on give the code minus 10000. Our program always answers -1, so no title for a country is given.
     */
    // EXTERN: GC471 0x0058d780
    int Region();
};

/**
 * Counts the player's records into `totals`, then gives every title that is due and lists it in `newTitles`.
 *
 * Titles of the kinds 20 to 26 belong to a song. TitleData::unknown20 is its id, TitleData::unknown24 the rule:
 *
 * | Rule | Needs |
 * |---|---|
 * | 1 | 100 plays of the song, all difficulties together |
 * | 2 | S or better on Simple, Normal and Hard |
 * | 3 | S++ on those three |
 * | 4 | 1,000,000 points on those three |
 * | 5 to 7 | Any song of contest 1 to 3 played in this game |
 *
 * For 1 to 4 the song must also have been played in this game. Titles of kind 12 know the rules 5 to 7 only. All others
 * go through IsTitleWon().
 * @effects The titles go to the player's records.
 * @callers FillScreen()
 */
// FUNCTION: GC471 0x00602530
static void FindTitles()
{
    memset(&totals, 0, sizeof(totals));
    totals.machineRegion = -1;
    Session* save = CurrentSession();
    std::vector<int> ids;
    const std::vector<SongChoice> openSongs(*save->Songs());
    const std::vector<int> withKeys(*save->LockedSongs());
    for (unsigned a = 0; a < openSongs.size(); a++) {
        ids.push_back(openSongs.at(a).id);
    }
    for (unsigned b = 0; b < withKeys.size(); b++) {
        ids.push_back(withKeys.at(b));
    }
#ifdef PC_EDITION                  // custom songs win no titles
    ids.erase(std::remove_if(ids.begin(), ids.end(), pc::isOwn), ids.end());
#endif
    chartCount = 0;
    for (unsigned c = 0; c < ids.size(); c++) {
        int song = ids.at(c);
        SongData* data = Avatars()->Song(song);
        if (data != NULL) {
            if (data->chart[3][0] != 0 && save->HasExtra(song)) {
                chartCount += 4;
            } else {
                chartCount += 3;
            }
        }
    }
    for (unsigned d = 0; d < ids.size(); d++) {
        int song = ids.at(d);
        COUNT_CHARTS(clears, ClearCount)
        COUNT_CHARTS(noMisses, NoMissCount)
        COUNT_CHARTS(fullChains, FullChainCount)
        COUNT_CHARTS(perfects, PerfectCount)
        if (save->BestRank(song, 0) == 0) { totals.ranked[0]++; }
        if (save->BestRank(song, 1) == 0) { totals.ranked[1]++; }
        if (save->BestRank(song, 2) == 0) { totals.ranked[2]++; }
        if (save->BestRank(song, 3) == 0) { totals.ranked[3]++; }
        COUNT_MEDALS(medals1, 1)
        COUNT_MEDALS(medals2, 2)
        if (save->BestRank(song, 0) == 0 && save->BestRank(song, 1) == 0 && save->BestRank(song, 2) == 0) {
            totals.allRanked++;
        }
        if (save->BestMedal(song, 0) >= 1 && save->BestMedal(song, 1) >= 1 && save->BestMedal(song, 2) >= 1) {
            totals.allMedals1++;
        }
        if (save->BestMedal(song, 0) >= 2 && save->BestMedal(song, 1) >= 2 && save->BestMedal(song, 2) >= 2) {
            totals.allMedals2++;
        }
        totals.adlibs += save->BestAdlibs(song, 0);
        totals.adlibs += save->BestAdlibs(song, 1);
        totals.adlibs += save->BestAdlibs(song, 2);
        totals.adlibs += save->BestAdlibs(song, 3);
    }
    for (unsigned e = 0; e < PlayerOf(Options()->localPlayer)->ResultCount(); e++) {
        PlayResult result;
        PlayerOf(Options()->localPlayer)->GetResult(e, &result);
#ifdef PC_EDITION
        if (pc::isOwn(result.stage))
            continue;
#endif
        totals.maxChain = max(totals.maxChain, result.maxChain);
        totals.freeTaps = max(totals.freeTaps, (unsigned)(result.freeTaps[0] + result.freeTaps[1]));
        totals.noMissRun = max(totals.noMissRun, (unsigned)result.noMissRun);
    }
    totals.localWins = save->LocalWinsNow();
    std::vector<OwnedChoice> owned;
    save->ListAvatars(&owned);
    totals.avatars = owned.size();
    totals.itemClears = save->ItemClears();
    totals.itemClears4 = save->ItemClears4();
    totals.itemClears5 = save->ItemClears5();
    totals.itemClears6 = save->ItemClears6();
    totals.itemClears7 = save->ItemClears7();
    totals.itemClears8 = save->ItemClears8();
    totals.itemClears9 = save->ItemClears9();
    totals.itemClears10 = save->ItemClears10();
    totals.itemClears12 = save->ItemClears12();
    totals.itemClears13 = save->ItemClears13();
    totals.regions = save->Regions();
    for (int f = 1; f < 64; f++) {
        unsigned __int64 bit = 1;
        bit <<= f;
        if (totals.regions & bit) {
            totals.regionsPlayed++;
        }
    }
    totals.machineRegion = ((RegionFiles*)NetFiles())->Region();
    totals.onlineWins = save->OnlineWinsNow();
    for (int g = 0; g < 56; g++) {
        totals.met[g] = save->RegionMet(g);
        totals.value1C[g] = save->RegionValue1C(g);
        totals.value20[g] = save->RegionValue20(g);
        if (g <= 46) {
            if (totals.met[g] >= 1) {
                totals.regionsMet++;
            }
            if (totals.met[g] >= 10) {
                totals.regionsMetOften++;
            }
        }
    }
    {
        std::vector<OwnedChoice> missing;
        save->ListMissingTitles(&missing);
        SortTitles(&missing, false);
        for (int h = 0; h < (int)missing.size(); h++) {
            bool won = false;
            TitleData* titleData = Avatars()->Title(missing.at(h).id);
            if ((titleData->kind >= 20 && titleData->kind <= 26) ? true : false) {
                int song = titleData->unknown20;
                int rule = titleData->unknown24;
                if (rule == 5) {
                    PLAYED_CONTEST(contestCount1, contestSongs1)
                } else if (rule == 6) {
                    PLAYED_CONTEST(contestCount2, contestSongs2)
                } else if (rule == 7) {
                    PLAYED_CONTEST(contestCount3, contestSongs3)
                } else {
                    bool played = false;
                    for (unsigned k = 0; k < PlayerOf(Options()->localPlayer)->ResultCount(); k++) {
                        PlayResult result;
                        PlayerOf(Options()->localPlayer)->GetResult(k, &result);
                        if (song == result.stage) {
                            played = true;
                        }
                    }
                    if (played) {
                        if (rule == 1) {
                            if (save->PlayCount(song, 0) + save->PlayCount(song, 1) + save->PlayCount(song, 2) + save->PlayCount(song, 3) >= 100) {
                                won = true;
                            }
                        } else if (rule == 2) {
                            if (save->BestRank(song, 0) == 0 && save->BestRank(song, 1) == 0 && save->BestRank(song, 2) == 0) {
                                won = true;
                            }
                        } else if (rule == 3) {
                            if (save->BestMedal(song, 0) >= 2 && save->BestMedal(song, 1) >= 2 && save->BestMedal(song, 2) >= 2) {
                                won = true;
                            }
                        } else if (rule == 4) {
                            if (save->BestScore(song, 0) >= 1000000 && save->BestScore(song, 1) >= 1000000 && save->BestScore(song, 2) >= 1000000) {
                                won = true;
                            }
                        }
                    }
                }
            } else if (titleData->kind == 12) {
                int song = titleData->unknown20;
                int rule = titleData->unknown24;
                if (rule == 5) {
                    PLAYED_CONTEST(contestCount1, contestSongs1)
                } else if (rule == 6) {
                    PLAYED_CONTEST(contestCount2, contestSongs2)
                } else if (rule == 7) {
                    PLAYED_CONTEST(contestCount3, contestSongs3)
                }
            } else if (IsTitleWon(&missing.at(h), &totals)) {
                won = true;
            }
            if (won) {
                NewTitle entry;
                entry.id = missing.at(h).id;
                entry.told = false;
                save->GiveTitle(entry.id);
                newTitles.push_back(entry);
            }
        }
    }
}

/** Writes the number `value` into the text field at `path` of the movie. `field` and `text` are scratch variables. */
#define FIELD_TEXT(field, text, path, value)                                                                          \
    field = script->Movie()->FindField(path);                                                                          \
    sprintf(text, "%d", value);                                                                                        \
    field->SetText(text);
/**
 * Waits for the song pictures, then finds the new titles and fills in songs, coins and progress.
 *
 * The total shows the coins of the songs only. Their coins are already on the card. This step adds what the player got
 * besides (CGameData::unknownD1C) and takes off what was spent on items (CGameData::unknownD24).
 */
// FUNCTION: GC471 0x00603920
static int FillScreen(CSeq_Base* script)
{
    for (int i = 0; i < (int)songs.size(); i++) {
        if (!songs.at(i).shared && !songs.at(i).picture->Loaded()) {
            return 0;
        }
    }
    Session* theSession = CurrentSession();
    FindTitles();
    char badgesId[9][32] = {
        "jf_rank_x", "jf_rank_e", "jf_rank_d", "jf_rank_c", "jf_rank_b", "jf_rank_a", "jf_rank_s", "jf_rank_ss", "jf_rank_sss"
    };
    char text[128];
    TextField* fieldNo;
    int sumId = 0;
#ifdef PC_EDITION                  // the total has the coins of all songs
    const int firstSong = (int)PlayerOf(Options()->localPlayer)->ResultCount() - (int)songs.size();
    for (int i = 0; i < firstSong; i++) {
        PlayResult result;
        PlayerOf(Options()->localPlayer)->GetResult(i, &result);
        sumId += result.reward + result.bonusCoins;
    }
#endif
    for (int jNo = 0; jNo < (int)songs.size(); jNo++) {
        PlayResult result;
#ifdef PC_EDITION
        PlayerOf(Options()->localPlayer)->GetResult(jNo + firstSong, &result);
#else
        PlayerOf(Options()->localPlayer)->GetResult(jNo, &result);
#endif
        sprintf(text, "imc_music/imc_music_info%d", jNo + 1);
        if (result.difficulty == 0) {
            script->Movie()->GotoAt(text, "jf_info_simple");
        } else if (result.difficulty == 1) {
            script->Movie()->GotoAt(text, "jf_info_normal");
        } else if (result.difficulty == 2) {
            script->Movie()->GotoAt(text, "jf_info_hard");
        } else if (result.difficulty == 3) {
            script->Movie()->GotoAt(text, "jf_info_extra");
        }
        sprintf(text, "imc_music/imc_music_info%d/imc_info_tune_text/txt_info_tune", jNo + 1);
        fieldNo = script->Movie()->FindField(text);
#ifdef PC_EDITION
        sprintf(text, "%d", jNo + firstSong + 1);
#else
        sprintf(text, "%d", jNo + 1);
#endif
        fieldNo->SetText(text);
        sprintf(text, "imc_music/imc_music_info%d/imc_info_result", jNo + 1);
        if (result.perfect) {
            script->Movie()->GotoAt(text, "jf_result_perfect");
        } else if (result.fullChain) {
            script->Movie()->GotoAt(text, "jf_result_fullchain");
        } else if (result.noMiss) {
            script->Movie()->GotoAt(text, "jf_result_nomiss");
        } else if (result.clear) {
            script->Movie()->GotoAt(text, "jf_result_clear");
        } else {
            script->Movie()->GotoAt(text, "jf_result_failed");
        }
        sprintf(text, "imc_music/imc_music_info%d/imc_info_rank", jNo + 1);
        script->Movie()->GotoAt(text, badgesId[BadgeOf(result.rank, result.medal)]);
        if (result.item == 14 || result.item == 15) {
            sprintf(text, "imc_music/imc_music_info%d/imc_info_gm", jNo + 1);
            script->Movie()->GotoAt(text, "jf_gm_item");
        }
        sprintf(text, "imc_music/imc_music_info%d/imc_info_gm/imc_info_gm_text/txt_info_gm", jNo + 1);
        fieldNo = script->Movie()->FindField(text);
        FormatNumber(text, result.reward + result.bonusCoins, true, 0);
        fieldNo->SetText(text);
        sumId += result.reward + result.bonusCoins;
    }
    unsigned oneWon = max(0, Options()->unknownD1C);
    if (oneWon > 0) {
        theSession->ChangeCoins(oneWon, false);
    }
    unsigned spent = max(0, Options()->unknownD24);
    if (spent > 0) {
        theSession->ChangeCoins(spent, true);
    }
    fieldNo = script->Movie()->FindField("imc_total/imc_total_text/txt_total");
    FormatNumber(text, sumId, true, 0);
    fieldNo->SetText(text);
    fieldNo = script->Movie()->FindField("imc_total/imc_grccrd_text/txt_grccrd");
    FormatNumber(text, theSession->CoinBalance(), true, 0);
    fieldNo->SetText(text);
    FIELD_TEXT(fieldNo, text, "imc_target/txt_target1/txt_target", chartCount)
    FIELD_TEXT(fieldNo, text, "imc_target/imc_tx_current1/current/txt_current", Options()->clearsBefore)
    FIELD_TEXT(fieldNo, text, "imc_target/txt_target2/txt_target", chartCount)
    FIELD_TEXT(fieldNo, text, "imc_target/imc_tx_current2/current/txt_current", Options()->noMissesBefore)
    FIELD_TEXT(fieldNo, text, "imc_target/txt_target3/txt_target", chartCount)
    FIELD_TEXT(fieldNo, text, "imc_target/imc_tx_current3/current/txt_current", Options()->fullChainsBefore)
    FIELD_TEXT(fieldNo, text, "imc_target/txt_target7/txt_target", chartCount)
    FIELD_TEXT(fieldNo, text, "imc_target/imc_tx_current7/current/txt_current", Options()->perfectsBefore)
    FIELD_TEXT(fieldNo, text, "imc_target/txt_target4/txt_target", chartCount)
    FIELD_TEXT(fieldNo, text, "imc_target/imc_tx_current4/current/txt_current", Options()->ranksBefore)
    FIELD_TEXT(fieldNo, text, "imc_target/txt_target5/txt_target", chartCount)
    FIELD_TEXT(fieldNo, text, "imc_target/imc_tx_current5/current/txt_current", Options()->medals1Before)
    FIELD_TEXT(fieldNo, text, "imc_target/txt_target6/txt_target", chartCount)
    FIELD_TEXT(fieldNo, text, "imc_target/imc_tx_current6/current/txt_current", Options()->medals2Before)
    HookClip<EventHandler_RenderSprite>(MoviePtr(script->Movie()), "imc_dds");
    moving = false;
    Talker()->Open(false);
    Common3D()->Open(2);
    return 1;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x0042b600 ??_GCRewardTask@@UAEPAXI@Z
// FUNCTION: GC471 0x0042c3e0 ??_ECRewardTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x0042c3f0 ??_ECRewardTask@@WEI@AEPAXI@Z
