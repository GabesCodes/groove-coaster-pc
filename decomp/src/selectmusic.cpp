/**
 * @file
 * The song list screen: the tabs, the pictures, moving through the list, loading, and the script.
 *
 * selectmusic.h explains how the parts work together. There is only one song list at a time, so its state is in
 * variables of this file. CSelectMusicTask::Init() clears most of them, Load() and CSelectMusicTask::Term() the rest.
 */
#include <windows.h>
#include <process.h>
#include <shlwapi.h>
#include <stdio.h>
#include <algorithm>
#include "selectmusic.h"
#include "selectgame.h"

#ifndef PORT_FILES                 // the original compares two floats with a float power
/**
 * `base` to the power of `power`, the C library's form for `float`.
 * @param base   Number to raise.
 * @param power  Exponent.
 * @return The result.
 * @callers CInstanceItem::Place()
 */
// EXTERN: GC471 0x004141f0
float pow(float base, float power);
#else
#include <math.h>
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

// Library functions this file calls, for match.py.
// EXTERN: GC471 0x00505802 _sprintf_s
// EXTERN: GC471 0x00505820 __snprintf_s
// EXTERN: GC471 0x00507436 __endthreadex
// EXTERN: GC471 0x00507537 __beginthreadex
// EXTERN: GC471 0x006ad404 __imp__PathFileExistsA@4

typedef SongList::const_iterator RowIt; ///< A row of a tab, by its place in the tab.

// ---- Tables ----

/** Size of the list on the screen. */
enum {
    ITEM_COUNT = 12                ///< Lines of the list, from top to bottom. Lines 5 and 6 both hold the focused row.
};
/** What the list is doing. */
enum Move {
    MOVE_NONE = 0,                 ///< It stands still and takes the next button.
    MOVE_UP = 1,                   ///< The focus goes to the row above, so the rows slide down.
    MOVE_DOWN = 2,                 ///< The focus goes to the row below, so the rows slide up.
    MOVE_TAB_LEFT = 3,             ///< The tab to the left slides in from the left.
    MOVE_TAB_RIGHT = 4             ///< The tab to the right slides in from the right.
};
/** Length of a move by #Move, in seconds. Browse() counts it down 3 times as fast, 12 times while `fast` is set. */
// GLOBAL: GC471 0x006df40c
static const float kMoveTimes[5] = { 0.0f, 0.125f, 0.125f, 0.375f, 0.375f };
/** The digit of each tab in the labels of the movie, by #SongSort. It is the tab's place on the screen, from 1. */
// GLOBAL: GC471 0x006df420
static const char kSortLetters[] = "34621857";
/** The tabs in the order in which they stand on the screen. */
// GLOBAL: GC471 0x006df42c
static const int kTabOrder[SORT_COUNT] = { SORT_NEW, SORT_PUSHED, SORT_GENRE, SORT_LEVEL, SORT_SCORE, SORT_TITLE, SORT_MARKED, SORT_RANDOM };
/** Labels of the rank marks, by CNesysCommTask::Badge(): 0 none, 1 E to 6 S by rank, 7 and 8 by medal. */
// GLOBAL: GC471 0x006df458
static const char kBadges[9][32] = {
    "jf_rs_x", "jf_rs_e", "jf_rs_d", "jf_rs_c", "jf_rs_b", "jf_rs_a", "jf_rs_s", "jf_rs_ss", "jf_rs_sss"
};
/** Labels of the ranking marks, by SongRow::place: 0 none, 1 to 10. */
// GLOBAL: GC471 0x006df578
static const char kPlaceTags[11][32] = {
    "jf_tag_noxx", "jf_tag_no01", "jf_tag_no02", "jf_tag_no03", "jf_tag_no04", "jf_tag_no05",
    "jf_tag_no06", "jf_tag_no07", "jf_tag_no08", "jf_tag_no09", "jf_tag_no10"
};
/** Names of the difficulties in the movie's labels. */
// GLOBAL: GC471 0x006df6d8
static const char kDifficulties[4][8] = { "simple", "normal", "hard", "extra" };
/** Names of the difficulties in the movie's clips. */
// GLOBAL: GC471 0x006df6f8
static const char kShortDifficulties[4][8] = { "smpl", "nrml", "hard", "extra" };
/** The row each line of the list shows, counted from the focus. */
// GLOBAL: GC471 0x006df718
static const int kItemRows[ITEM_COUNT] = { -5, -4, -3, -2, -1, 0, 0, 1, 2, 3, 4, 5 };
/** The folder of each genre, by SongData::genre. Genre 0 shares folder 0 with the recommended songs. */
// GLOBAL: GC471 0x006e13b4
static const int kGenreOrder[8] = { 0, 1, 2, 4, 5, 6, 7, 3 };
/** The sheet with the folder names of each tab, by #SongSort. All tabs by genre share one. */
// GLOBAL: GC471 0x006e15d8
static const char kBookmarkFiles[SORT_COUNT][64] = {
    "data/2d_boost/menu/s_j.dds", "data/2d_boost/menu/s_d.dds", "data/2d_boost/menu/s_t.dds", "data/2d_boost/menu/s_j.dds",
    "data/2d_boost/menu/s_j.dds", "data/2d_boost/menu/s_r.dds", "data/2d_boost/menu/s_s.dds", "data/2d_boost/menu/s_j.dds"
};
/** The same sheets for the versions outside Japan. */
// GLOBAL: GC471 0x006e17d8
static const char kBookmarkFilesEnglish[SORT_COUNT][64] = {
    "data/2d_boost/menu/s_j_eng.dds", "data/2d_boost/menu/s_d_eng.dds", "data/2d_boost/menu/s_t_eng.dds", "data/2d_boost/menu/s_j_eng.dds",
    "data/2d_boost/menu/s_j_eng.dds", "data/2d_boost/menu/s_r_eng.dds", "data/2d_boost/menu/s_s_eng.dds", "data/2d_boost/menu/s_j_eng.dds"
};
/** Size of a picture file. */
struct TextureSize {
    float width,                   ///< In pixels.
          height;                  ///< In pixels.
};
/** Sizes of the sheets of `kBookmarkFiles`, by #SongSort. */
// GLOBAL: GC471 0x006e19d8
static const TextureSize kBookmarkSizes[SORT_COUNT] = {
    { 256.0f, 256.0f }, { 1024.0f, 512.0f }, { 256.0f, 512.0f }, { 256.0f, 256.0f },
    { 256.0f, 256.0f }, { 256.0f, 128.0f }, { 256.0f, 512.0f }, { 256.0f, 256.0f }
};
/** A part of a picture, in pixels. */
struct PictureRect {
    float x,                       ///< Left edge.
          y,                       ///< Upper edge.
          width,                   ///< Width.
          height;                  ///< Height.
};
/** Names of the tabs in `sort_anim.dds`, by #SongSort. */
// GLOBAL: GC471 0x0077d8b0
static PictureRect sortNames[SORT_COUNT] = {
    { 0.0f, 164.0f, 400.0f, 80.0f }, { 0.0f, 244.0f, 400.0f, 80.0f }, { 0.0f, 324.0f, 400.0f, 80.0f }, { 400.0f, 164.0f, 400.0f, 80.0f },
    { 400.0f, 244.0f, 400.0f, 80.0f }, { 400.0f, 324.0f, 400.0f, 80.0f }, { 418.0f, 0.0f, 400.0f, 80.0f }, { 418.0f, 80.0f, 400.0f, 80.0f }
};
/** Background of the sign in `sort_anim.dds`. */
// GLOBAL: GC471 0x0077d930
static PictureRect sortBack = { 0.0f, 0.0f, 418.0f, 164.0f };
/** Parts of a song's picture sheet, by #SongPart. */
// GLOBAL: GC471 0x0077d9b8
static PictureRect songParts[8] = {
    { 1.0f, 1.0f, 196.0f, 196.0f }, { 416.0f, 200.0f, 48.0f, 48.0f }, { 376.0f, 208.0f, 32.0f, 32.0f }, { 0.0f, 197.0f, 374.0f, 34.0f },
    { 198.0f, 0.0f, 314.0f, 34.0f }, { 0.0f, 232.0f, 374.0f, 24.0f }, { 198.0f, 180.0f, 314.0f, 16.0f }, { 208.0f, 64.0f, 304.0f, 96.0f }
};
/**
 * One entry of `folderNames`.
 * @param x  Left edge, in pixels.
 * @param y  Upper edge, in pixels.
 */
#define NAME_ROW(x, y) { x, y, 256.0f, 32.0f }
/**
 * 16 entries of `folderNames`, from top to bottom.
 * @param x  Left edge, in pixels.
 */
#define NAME_COLUMN(x) \
    NAME_ROW(x, 0.0f), NAME_ROW(x, 32.0f), NAME_ROW(x, 64.0f), NAME_ROW(x, 96.0f), \
    NAME_ROW(x, 128.0f), NAME_ROW(x, 160.0f), NAME_ROW(x, 192.0f), NAME_ROW(x, 224.0f), \
    NAME_ROW(x, 256.0f), NAME_ROW(x, 288.0f), NAME_ROW(x, 320.0f), NAME_ROW(x, 352.0f), \
    NAME_ROW(x, 384.0f), NAME_ROW(x, 416.0f), NAME_ROW(x, 448.0f), NAME_ROW(x, 480.0f)
/**
 * Places of the folder names on a sheet, by the folder's id minus #FIRST_FOLDER. Four columns of 16.
 *
 * Only #SORT_LEVEL needs more than one column, one for each difficulty.
 */
// GLOBAL: GC471 0x0077dab0
static PictureRect folderNames[64] = { NAME_COLUMN(0.0f), NAME_COLUMN(256.0f), NAME_COLUMN(512.0f), NAME_COLUMN(768.0f) };

// ---- State of the screen. There is only one ----

/** A corner of a picture on the screen. 28 bytes. */
struct ScreenVertex {
    float x,                       ///< In pixels.
          y,                       ///< In pixels.
          z,                       ///< Always 0.
          rhw;                     ///< Always 1.
    D3DCOLOR color;                ///< +10 Alpha, red, green, blue.
    float u,                       ///< Place in the picture, 0 left to 1 right.
          v;                       ///< +14 is where the pair begins. Place in the picture, 0 top to 1 bottom.
};
/** Direct3D's description of ScreenVertex. */
#define SCREEN_VERTEX_FORMAT (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1)
/** Shift of every picture and of its place in the file, in pixels. Keeps the edges of its neighbors out. */
#define TEXEL 0.1f

/** Makes a pause after the first move while up or down is held. 8 bytes. */
struct RepeatGuard {
    /** Ends the pause and waits for the next first move. */
    // FUNCTION: GC471 0x004476a0
    void Reset()
    {
        on = false;
        time = 0.0f;
    }
    /**
     * Counts the pause down. Once per frame.
     * @param held  Up or down is held. False starts over.
     * @callers Browse()
     */
    void Update(bool held);
    /** Whether the list may move, because no pause is running. Asked by Handle(). */
    bool Ready();
    /** Starts the pause of 0.35 seconds, unless the direction has been held since the last one. Called by Handle(). */
    void Start();

    bool on;                       ///< The direction has been held since a first move.
    float time;                    ///< Seconds until the next move.
};

/** `musicselect_icon.dds`: the marks "recommended" and "level 15" on the jacket. 44 bytes. Working name. */
class ListIcons {
public:
    /** Makes an empty picture. */
    ListIcons();
    /** Lets go of the picture and the file. */
    ~ListIcons();
    /**
     * Starts loading.
     * @param path  Name of the file.
     * @return False only without a name.
     * @callers IconsReady()
     */
    bool Load(const char* path);
    /** Whether the picture is there. Lets go of the file then. False also when nothing was asked for. */
    bool Loaded();
    /** Lets go of the picture and the file. */
    void Clear();
    /** The picture. */
    Texture* Picture();
    /**
     * Draws a part of the picture.
     * @param x           Left edge on the screen, in pixels.
     * @param y           Upper edge on the screen, in pixels.
     * @param width       Width on the screen, in pixels.
     * @param height      Height on the screen, in pixels.
     * @param fromX       Left edge in the picture, in pixels.
     * @param fromY       Upper edge in the picture, in pixels.
     * @param fromWidth   Width in the picture, in pixels.
     * @param fromHeight  Height in the picture, in pixels.
     * @return False when it is not loaded.
     * @callers DrawSelectMusic()
     */
    bool Draw(float x, float y, float width, float height, float fromX, float fromY, float fromWidth, float fromHeight);

    bool loaded;                   ///< The picture is there.
    Texture texture;               ///< +04 The picture.
    gw::GWResource* file;          ///< +28 The file while it loads, otherwise NULL.
};

/**
 * One line of the list. 56 bytes.
 *
 * It has a clip for a song and one for a folder and shows one of them. Lines stay where they are: when the focus
 * moves, FillItems() gives each its new row, and it slides from its neighbor's place into its own.
 */
class CInstanceItem {
public:
    /**
     * Makes both clips, hidden.
     * @param index  Line, 0 to 11 from top to bottom. Decides the order of drawing.
     * @param movie  The screen's movie, which owns the clips.
     */
    CInstanceItem(int index, Anim::Movie* movie);
    /** The clips stay with the movie. */
    // EXTERN: GC471 0x00448470 ??_GCInstanceItem@@UAEPAXI@Z
    virtual ~CInstanceItem();
    /**
     * Fills the line. Show() makes it visible.
     * @param newIsSong  False for a folder. The other values are 0 then.
     * @param isNew      Shows the mark for a new song.
     * @param place      1 to 10 in the ranking of songs, 0 none.
     * @param special    Shows the mark for a song with a chart of level 15. Wins over `first`.
     * @param first      Shows the mark for a recommended song.
     * @param keys       Shows that the song gives unlock keys.
     * @param extra      An #ExtraChart: 0 none, 1 there but locked, 2 open.
     * @param badge1     CNesysCommTask::Badge() of Simple.
     * @param badge2     The same of Normal.
     * @param badge3     The same of Hard.
     * @param badge4     The same of Extra. Only used when `extra` is 2.
     * @callers FillItems()
     */
    void Set(bool newIsSong, bool isNew, int place, bool special, bool first, bool keys, int extra, int badge1, int badge2, int badge3, int badge4);
#ifdef PC_EDITION
    /**
     * Shows the star of a favorite.
     * @param on  Whether the song is one.
     * @callers FillItems()
     */
    void SetFavorite(bool on);
#endif
    /**
     * Shows the clip that fits the row, or hides both.
     * @param on  False hides the line.
     */
    void Show(bool on);
    /**
     * Where a clip is while the list moves.
     *
     * Up and down go from the neighbor's place at an even speed. A new tab comes from the side and slows down.
     * @param index  Line, 0 to 11 from top to bottom.
     * @param move   A #Move.
     * @param time   Time left of the move, in the unit of `kMoveTimes`.
     * @param column 0 x of a song, 1 x of a folder, 2 y of a song, 3 y of a folder.
     * @return Pixels.
     */
    float Place(int index, int move, float time, unsigned column);
    /**
     * Left edge of a song's clip, see Place().
     * @param index  Line, 0 to 11 from top to bottom.
     * @param move   A #Move.
     * @param time   Time left of the move, in the unit of `kMoveTimes`.
     * @return Pixels.
     */
    float SongX(int index, int move, float time);
    /**
     * Left edge of a folder's clip, see Place().
     * @param index  Line, 0 to 11 from top to bottom.
     * @param move   A #Move.
     * @param time   Time left of the move, in the unit of `kMoveTimes`.
     * @return Pixels.
     */
    float FolderX(int index, int move, float time);
    /**
     * Upper edge of a song's clip, see Place().
     * @param index  Line, 0 to 11 from top to bottom.
     * @param move   A #Move.
     * @param time   Time left of the move, in the unit of `kMoveTimes`.
     * @return Pixels.
     */
    float SongY(int index, int move, float time);
    /**
     * Upper edge of a folder's clip, see Place().
     * @param index  Line, 0 to 11 from top to bottom.
     * @param move   A #Move.
     * @param time   Time left of the move, in the unit of `kMoveTimes`.
     * @return Pixels.
     */
    float FolderY(int index, int move, float time);
    /**
     * How solid a line is while the list moves.
     *
     * The outer lines fade, the first and the last are invisible. So are lines 5 and 6, because the big panel shows
     * the focused row.
     * @param index  Line, 0 to 11 from top to bottom.
     * @param move   A #Move.
     * @param time   Time left of the move, in the unit of `kMoveTimes`.
     * @return 0 invisible to 1 solid. A change of tab does not change it.
     */
    float Alpha(int index, int move, float time);
    /**
     * Puts both clips where they belong in this frame.
     * @param index  Line, 0 to 11 from top to bottom.
     * @param move   A #Move.
     * @param time   Time left of the move, in the unit of `kMoveTimes`.
     * @callers Browse(), Load()
     */
    void Update(int index, int move, float time);

    bool isSong;                   ///< +04 The line shows a song, not a folder.
    ShownClip* song;               ///< +08 The clip for a song.
    ShownClip* folder;             ///< +0C The clip for a folder.
    ClipColor color;               ///< +10 Only its alpha is used.
};

/** Why Browse() has ended. */
enum ListResult {
    LIST_NONE = 1,                 ///< It has not.
    LIST_OPEN = 2,                 ///< The focused folder is to be opened, by the player, the timer or a decision.
    LIST_CLOSE = 3,                ///< The player closes the open folder.
    LIST_TIME_OUT = 4,             ///< The time is up. The focused song counts.
    LIST_DECIDED = 5,              ///< The player has picked the focused song.
    LIST_HOST_DECIDED = 6          ///< Another linked cabinet has decided.
};

/** The song's picture sheets, by song id. NULL for songs that are not in the list. The screen owns them. */
// GLOBAL: GC471 0x0080f588
static std::vector<CSelectMusicInformation*> pictures;
/** The sheets with the folder names, by #SongSort. The screen owns them. */
// GLOBAL: GC471 0x0080f5a0
static std::vector<CSelectMusicBookmark*> bookmarks;
/** The songs this player may choose. Filled by BuildLists(). */
// GLOBAL: GC471 0x0080f5b8
static std::vector<SongRow> songRows;
/** The tabs, by #SongSort. Empty for a tab that is not shown. Filled by BuildLists(). */
// GLOBAL: GC471 0x0080f5d0
static SongList lists[SORT_COUNT];
/**
 * The rows the player can reach now: all folders of the tab and the songs of the open one.
 *
 * FillVisible() repeats them until there are at least 12, so that the list always fills the screen.
 */
// GLOBAL: GC471 0x0080f690
static std::vector<RowIt> visible;
/** The thread that runs BuildLists(), NULL when there is none. */
// GLOBAL: GC471 0x007f210c
static HANDLE listThread;
/** The movie still shows the decision. DecisionShown() waits for its end. */
// GLOBAL: GC471 0x007f2110
static bool deciding;
/** The scroll bar is shown. False when a short tab had to be repeated to fill the screen. */
// GLOBAL: GC471 0x007f2111
static bool showScrollBar;
/**
 * The list runs, because both boosters were held up or down. No pictures are drawn then.
 *
 * Letting go does not end it. The list stops at the next folder or when `fastMoves` reaches 4.
 */
// GLOBAL: GC471 0x007f2112
static bool fast;
/** DrawSelectMusic() draws `chosenPicture`. */
// GLOBAL: GC471 0x007f2113
static bool showChosen;
/** Seconds left to choose. Does not run while ScoreRule::alternate is set. */
// GLOBAL: GC471 0x007f2114
static float timeLeft;
/** The focused row, counted in `visible`. */
// GLOBAL: GC471 0x007f2118
static int selected;
/** The current tab, a #SongSort. */
// GLOBAL: GC471 0x007f211c
static int sorting;
/** Which tabs there are, by #SongSort. */
// GLOBAL: GC471 0x007f2120
static bool hasTab[SORT_COUNT];
/** The lines of the list, from top to bottom. The screen owns them. */
// GLOBAL: GC471 0x007f2128
static CInstanceItem* items[ITEM_COUNT];
/** The marks on the jacket. NULL until IconsReady() has asked for them. */
// GLOBAL: GC471 0x007f2158
static ListIcons* icons;
/** The sheet of the song that linked cabinets or an event decided on. NULL for a game alone. */
// GLOBAL: GC471 0x007f215c
static CSelectMusicInformation* chosenPicture;
/** The sign for a change of tab. NULL until SortAnimReady() has asked for it. */
// GLOBAL: GC471 0x007f2160
static CSelectMusicSortAnim* sortAnim;
/** The pause after the first move. */
// GLOBAL: GC471 0x007f2164
static RepeatGuard repeat;
/** Id of the open folder, -1 when all are closed. */
// GLOBAL: GC471 0x007f216c
static int openFolder;
/** What Browse() ended with, a #ListResult. */
// GLOBAL: GC471 0x007f2170
static int result;
/** Seconds since the tab changed, for the sign. -1 when no sign is shown. */
// GLOBAL: GC471 0x007f2174
static float sortTime;
/** Moves since the list began to run fast. After 4 of them it stops, and goes on if the direction is still held. */
// GLOBAL: GC471 0x007f2178
static int fastMoves;
/** Time left of the move, in the unit of `kMoveTimes`. */
// GLOBAL: GC471 0x007f217c
static float moveTime;
/** The current move, a #Move. */
// GLOBAL: GC471 0x007f2180
static int moving;
/** DrawSelectMusic() draws the list. */
// GLOBAL: GC471 0x007f2184
static bool showList;
/** Step of Load(), 0 to 7. */
// GLOBAL: GC471 0x007f2188
static int loadStep;
/**
 * The song was meant as its copy in the recommended folder.
 *
 * Only set when the screen loads and when the tab changes, not when the focus moves.
 */
// GLOBAL: GC471 0x007f12e6
static bool inFirstFolder;
/** The player has not moved yet, so the first folder he opens puts the focus on the song of the last visit. */
// GLOBAL: GC471 0x007f12e7
static bool keepSong;
/** Songs played in this game, in order, -1 for a free place. See AddDrawn(). */
// GLOBAL: GC471 0x007f1bac
static int drawnSongs[3];

// ---- Folders and sorting ----

/**
 * Draws a part of a picture. The same as DrawImage(), in another copy.
 * @param device      The Direct3D device.
 * @param texture     The picture. Its size in the file is used, not an assumed one.
 * @param x           Left edge on the screen, in pixels.
 * @param y           Upper edge on the screen, in pixels.
 * @param width       Width on the screen, in pixels.
 * @param height      Height on the screen, in pixels.
 * @param fromX       Left edge in the picture, in pixels.
 * @param fromY       Upper edge in the picture, in pixels.
 * @param fromWidth   Width in the picture, in pixels.
 * @param fromHeight  Height in the picture, in pixels.
 * @param color       Alpha, red, green, blue. -1 changes nothing.
 * @param bound       True when the caller has set the texture already.
 */
// EXTERN: GC471 0x0057ab00
void DrawPicture(IDirect3DDevice9* device, Texture* texture, float x, float y, float width, float height,
                 float fromX, float fromY, float fromWidth, float fromHeight, int color, bool bound);

// FUNCTION: GC471 0x005b0200
bool IsDrawn(int song)
{
    for (int i = 0; i < 3; i++) {
        if (song == drawnSongs[i]) {
            return true;
        }
    }
    return false;
}

// FUNCTION: GC471 0x005b0240
void AddDrawn(int song)
{
    for (int i = 0; i < 3; i++) {
        if (drawnSongs[i] == -1) {
            drawnSongs[i] = song;
            break;
        }
    }
}

// FUNCTION: GC471 0x005b0280
void ClearDrawn()
{
    for (int i = 0; i < 3; i++) {
        drawnSongs[i] = -1;
    }
}

// FUNCTION: GC471 0x005b02b0
int FolderOf(const ListRow& row, int sort, int unused)
{
    int curFolder = -1;
    const SongData* song = row.song->song;
    switch (sort) {
    case SORT_GENRE:
    case SORT_PUSHED:
    case SORT_NEW:
    case SORT_MARKED:
        if (sort == SORT_GENRE && row.isFirst) {
            curFolder = 0;
#ifdef PC_EDITION
        } else if (pc::isOwn(song->id)) {          // custom songs have a folder of their own
            curFolder = pc::kOwnFolder;
#endif
        } else if (song->genre < 8) {
            curFolder = kGenreOrder[song->genre];
        } else {
            curFolder = 0;
        }
        break;
    case SORT_LEVEL:
        if (song->level[row.difficulty] == 0) {
            curFolder = 0;
        } else {
            curFolder = min(song->level[row.difficulty], 15) + row.difficulty * 16 - 1;
        }
        break;
    case SORT_TITLE:               // digits, letters, then the lines of the Japanese syllables in Shift-JIS half width
        if (song->sortKey[0] >= '0' && song->sortKey[0] <= '9') {
            curFolder = 0;
        }
        if (song->sortKey[0] >= 'a' && song->sortKey[0] <= 'e') {
            curFolder = 1;
        }
        if (song->sortKey[0] >= 'f' && song->sortKey[0] <= 'j') {
            curFolder = 2;
        }
        if (song->sortKey[0] >= 'k' && song->sortKey[0] <= 'o') {
            curFolder = 3;
        }
        if (song->sortKey[0] >= 'p' && song->sortKey[0] <= 't') {
            curFolder = 4;
        }
        if (song->sortKey[0] >= 'u' && song->sortKey[0] <= 'z') {
            curFolder = 5;
        }
        if (song->sortKey[0] >= '\xB1' && song->sortKey[0] <= '\xB5') {
            curFolder = 6;
        }
        if (song->sortKey[0] >= '\xB6' && song->sortKey[0] <= '\xBA') {
            curFolder = 7;
        }
        if (song->sortKey[0] >= '\xBB' && song->sortKey[0] <= '\xBF') {
            curFolder = 8;
        }
        if (song->sortKey[0] >= '\xC0' && song->sortKey[0] <= '\xC4') {
            curFolder = 9;
        }
        if (song->sortKey[0] >= '\xC5' && song->sortKey[0] <= '\xC9') {
            curFolder = 10;
        }
        if (song->sortKey[0] >= '\xCA' && song->sortKey[0] <= '\xCE') {
            curFolder = 11;
        }
        if (song->sortKey[0] >= '\xCF' && song->sortKey[0] <= '\xD3') {
            curFolder = 12;
        }
        if (song->sortKey[0] >= '\xD4' && song->sortKey[0] <= '\xD6') {
            curFolder = 13;
        }
        if (song->sortKey[0] >= '\xD7' && song->sortKey[0] <= '\xDB') {
            curFolder = 14;
        }
        if (song->sortKey[0] >= '\xDC' && song->sortKey[0] <= '\xDD') {
            curFolder = 15;
        }
        break;
    case SORT_SCORE:
        if (1000000.0f <= row.song->average) {
            curFolder = 0;
        }
        if (990000.0f <= row.song->average && row.song->average < 1000000.0f) {
            curFolder = 1;
        }
        if (950000.0f <= row.song->average && row.song->average < 990000.0f) {
            curFolder = 2;
        }
        if (900000.0f <= row.song->average && row.song->average < 950000.0f) {
            curFolder = 3;
        }
        if (850000.0f <= row.song->average && row.song->average < 900000.0f) {
            curFolder = 4;
        }
        if (800000.0f <= row.song->average && row.song->average < 850000.0f) {
            curFolder = 5;
        }
        if (750000.0f <= row.song->average && row.song->average < 800000.0f) {
            curFolder = 6;
        }
        if (700000.0f <= row.song->average && row.song->average < 750000.0f) {
            curFolder = 7;
        }
        if (500000.0f <= row.song->average && row.song->average < 700000.0f) {
            curFolder = 8;
        }
        if (300000.0f <= row.song->average && row.song->average < 500000.0f) {
            curFolder = 9;
        }
        if (0.0f <= row.song->average && row.song->average < 300000.0f) {
            curFolder = 10;
        }
        break;
    case SORT_RANDOM:
        switch (song->id) {
        case 900:
            curFolder = 0;
            break;
        case 901: case 902: case 903: case 904: case 905: case 919: case 920:
            curFolder = 1;
            break;
        case 906: case 907: case 908: case 909: case 910: case 911: case 912: case 913: case 914: case 915:
        case 916: case 917: case 918: case 921: case 922: case 923: case 924: case 925:
            curFolder = 2;
            break;
        }
        break;
    }
    return curFolder == -1 ? -1 : curFolder + FIRST_FOLDER;
}

/**
 * Order of #SORT_SCORE: best average first, then by song id.
 * @param a  A row with a song.
 * @param b  Another one.
 * @return Whether `a` may stand before `b`. Also true for equal rows, unlike what `std::sort` expects.
 * @callers BuildList()
 */
// FUNCTION: GC471 0x005b0870
static bool ByScore(const ListRow& a, const ListRow& b)
{
    const SongData* theSongA = a.song->song;
    const SongData* songB = b.song->song;
    return !(a.song->average < b.song->average) && !(a.song->average == b.song->average && theSongA->id > songB->id);
}

/**
 * Order of #SORT_TITLE: by SongData::sortKey, then by song id.
 * @param a  A row with a song.
 * @param b  Another one.
 * @return Whether `a` may stand before `b`. Also true for equal rows, unlike what `std::sort` expects.
 * @callers ByRandomTitle(), BuildList()
 */
// FUNCTION: GC471 0x005b08e0
static bool ByTitle(const ListRow& a, const ListRow& b)
{
    const SongData* theSongA = a.song->song;
    const SongData* songB = b.song->song;
    return !(strcmp(theSongA->sortKey, songB->sortKey) > 0) && !(strcmp(theSongA->sortKey, songB->sortKey) == 0 && theSongA->id > songB->id);
}

/**
 * Order of #SORT_LEVEL: by level, then by difficulty, then by song id. Levels above 15 count as 15.
 * @param a  A row with a song.
 * @param b  Another one.
 * @return Whether `a` may stand before `b`. Also true for equal rows, unlike what `std::sort` expects.
 * @callers BuildList()
 */
// FUNCTION: GC471 0x005b09f0
static bool ByLevel(const ListRow& a, const ListRow& b)
{
    const SongData* theSongA = a.song->song;
    const SongData* songB = b.song->song;
    int difficultyANo = a.difficulty;
    int difficultyBId = b.difficulty;
    return !(min(theSongA->level[difficultyANo], 15) > min(songB->level[difficultyBId], 15))
        && !(min(theSongA->level[difficultyANo], 15) == min(songB->level[difficultyBId], 15) && difficultyANo > difficultyBId)
        && !(min(theSongA->level[difficultyANo], 15) == min(songB->level[difficultyBId], 15) && difficultyANo == difficultyBId && theSongA->id > songB->id);
}

/**
 * Folder of a song's genre.
 * @param song  A SongData.
 */
#ifdef PC_EDITION                  // custom songs stand behind the others
#define ORDER(song) (pc::isOwn((song)->id) ? pc::kOwnFolder : kGenreOrder[(song)->genre])
#else
#define ORDER(song) kGenreOrder[(song)->genre]
#endif
/**
 * Order of the tabs by genre: by folder, then by the levels of Simple, Normal, Hard and Extra, then by song id.
 * @param a  A row with a song.
 * @param b  Another one.
 * @return Whether `a` may stand before `b`. Also true for equal rows, unlike what `std::sort` expects.
 * @callers BuildList()
 * @quirk The branches for rows of the recommended folder are never reached, because BuildList() sorts those with
 *        ByLevels() and leaves them out here.
 */
// FUNCTION: GC471 0x005b0b40
static bool ByGenre(const ListRow& a, const ListRow& b)
{
    const SongData* theSongA = a.song->song;
    const SongData* songB = b.song->song;
    if ((a.isFirst & b.isFirst) == 0) {
        return !(ORDER(theSongA) > ORDER(songB))
            && !(ORDER(theSongA) == ORDER(songB) && theSongA->level[0] > songB->level[0])
            && !(ORDER(theSongA) == ORDER(songB) && theSongA->level[0] == songB->level[0] && theSongA->level[1] > songB->level[1])
            && !(ORDER(theSongA) == ORDER(songB) && theSongA->level[0] == songB->level[0] && theSongA->level[1] == songB->level[1]
                 && theSongA->level[2] > songB->level[2])
            && !(ORDER(theSongA) == ORDER(songB) && theSongA->level[0] == songB->level[0] && theSongA->level[1] == songB->level[1]
                 && theSongA->level[2] == songB->level[2] && theSongA->level[3] > songB->level[3])
            && !(ORDER(theSongA) == ORDER(songB) && theSongA->level[0] == songB->level[0] && theSongA->level[1] == songB->level[1]
                 && theSongA->level[2] == songB->level[2] && theSongA->level[3] == songB->level[3] && theSongA->id > songB->id);
    } else if ((a.isFirst & b.isFirst) == 1) {
        return !(theSongA->level[0] > songB->level[0])
            && !(theSongA->level[0] == songB->level[0] && theSongA->level[1] > songB->level[1])
            && !(theSongA->level[0] == songB->level[0] && theSongA->level[1] == songB->level[1] && theSongA->level[2] > songB->level[2])
            && !(theSongA->level[0] == songB->level[0] && theSongA->level[1] == songB->level[1] && theSongA->level[2] == songB->level[2]
                 && theSongA->id > songB->id);
    } else if (!a.isFirst) {
        return false;
    } else {
        return true;
    }
    return false;
}

/**
 * Order of the recommended folder: by the levels of Simple, Normal and Hard, then by song id.
 * @param a  A row with a song.
 * @param b  Another one.
 * @return Whether `a` may stand before `b`. Also true for equal rows, unlike what `std::sort` expects.
 * @callers BuildList()
 */
// FUNCTION: GC471 0x005b0df0
static bool ByLevels(const ListRow& a, const ListRow& b)
{
    const SongData* theSongA = a.song->song;
    const SongData* songB = b.song->song;
    return !(theSongA->level[0] > songB->level[0])
        && !(theSongA->level[0] == songB->level[0] && theSongA->level[1] > songB->level[1])
        && !(theSongA->level[0] == songB->level[0] && theSongA->level[1] == songB->level[1] && theSongA->level[2] > songB->level[2])
        && !(theSongA->level[0] == songB->level[0] && theSongA->level[1] == songB->level[1] && theSongA->level[2] == songB->level[2]
             && theSongA->id > songB->id);
}

/**
 * Order of #SORT_RANDOM, the same as ByTitle().
 * @param a  A row with a song.
 * @param b  Another one.
 * @return Whether `a` may stand before `b`. Also true for equal rows, unlike what `std::sort` expects.
 * @callers BuildList()
 */
// FUNCTION: GC471 0x005b0eb0
static bool ByRandomTitle(const ListRow& a, const ListRow& b)
{
    return ByTitle(a, b);
}

/**
 * @def SORT_BY(compare)
 * The function to sort with. The original uses the comparison itself, our program Strict().
 * @param compare  One of the comparisons above.
 */
#ifdef PORT_FILES
/**
 * Makes one of the comparisons fit for today's `std::sort`, which wants false for equal rows. Not in the original.
 * @tparam Before  The original's comparison.
 * @param a        A row.
 * @param b        Another one.
 * @return Whether `a` has to stand before `b`.
 */
template <bool (*Before)(const ListRow&, const ListRow&)> static bool Strict(const ListRow& a, const ListRow& b)
{
    return !Before(b, a);
}
#define SORT_BY(compare) Strict<compare>
#else
#define SORT_BY(compare) compare
#endif

/** Limit of DrawLot(). */
enum {
    MAX_LOTS = 1024                ///< Lots it collects before it stops looking.
};
// FUNCTION: GC471 0x005b0ed0
std::vector<SongRow>::const_iterator DrawLot(const std::vector<SongRow>& rows, int id, int* difficulty)
{
    std::vector<SongRow>::const_iterator theIt;
#ifdef PORT_FILES                  // the original can write 3 behind the end
    int lots[MAX_LOTS + 3] = { 0 };
#else
    int lots[MAX_LOTS] = { 0 };    // difficulty in the upper half, index of the row in the lower
#endif
    int count = 0;
    int lowNo;
    int high;
    int genre;
    if (id >= 906 && id <= 915) {
        lowNo = high = id - 905;
    } else if (id >= 921 && id <= 925) {
        lowNo = high = id - 910;
    } else if (id == 916) {
        lowNo = 1;
        high = 5;
    } else if (id == 917) {
        lowNo = 6;
        high = 10;
    } else if (id == 918) {
        lowNo = 11;
        high = 15;
    } else {
        lowNo = high = -1;
    }
    switch (id) {
    case 900: genre = 0; break;
    case 901: genre = 1; break;
    case 902: genre = 2; break;
    case 903: genre = 4; break;
    case 904: genre = 5; break;
    case 905: genre = 6; break;
    case 919: genre = 3; break;
    case 920: genre = 7; break;
    default: genre = 0; break;
    }
    theIt = rows.begin();
    while (theIt != rows.end()) {
        if (theIt->song->kind == KIND_RANDOM) {
            ++theIt;
            continue;
        }
#ifdef PC_EDITION
        if (pc::isOwn(theIt->song->id)) {  // a draw is about the songs of the arcade
            ++theIt;
            continue;
        }
#endif
        if (IsDrawn(theIt->song->id)) {
            ++theIt;
            continue;
        }
        if ((id >= 906 && id <= 918) || (id >= 921 && id <= 925)) {
            for (int i = 0; i < 4; i++) {
                if (theIt->playable[i]) {
                    if (lowNo <= min(theIt->song->level[i], 15) && min(theIt->song->level[i], 15) <= high) {
                        WORD index = (WORD)std::distance(rows.begin(), theIt);
                        lots[count] = (DWORD)(WORD)i << 16 | index;
                        count++;
                    }
                }
            }
        } else if (genre == 0 || genre == theIt->song->genre) {
            lots[count] = std::distance(rows.begin(), theIt);
            count++;
        }
        if (count >= MAX_LOTS) {
            break;
        }
        ++theIt;
    }
    if (count == 0) {
        theIt = rows.begin();
        *difficulty = 0;
    } else {
        int lot = lots[(RandomNumber() & 0xFFFF) % count];
        if ((lot & 0xFFFF) == 0) {
            theIt = rows.begin();
            *difficulty = 0;       // also for a harder chart of the first row
        } else {
            theIt = rows.begin();
            for (int i = 0; theIt != rows.end() && i < (lot & 0xFFFF); i++) {
                ++theIt;
            }
            *difficulty = lot >> 16;
        }
    }
    return theIt;
}

// FUNCTION: GC471 0x005b13d0
void InsertFolders(SongList* list, int sort)
{
    int folder = -1;
    int last = -1;
    SongList::iterator theIt = list->begin();
    while (theIt != list->end()) {
        if (theIt->song != NULL) {
            folder = FolderOf(*theIt, sort, 0);
            if (last != folder) {
                ListRow row = { NULL, folder, 0, false };
                theIt = list->insert(theIt, row);
                last = folder;
            }
        }
        ++theIt;
    }
}

/** A comparison of two rows, such as ByTitle(). */
typedef bool (*RowCompare)(const ListRow& a, const ListRow& b);
/** The comparison that BuildList() sorts with. */
// GLOBAL: GC471 0x0082ff14
static RowCompare compare;

/**
 * Whether a song stands for a draw.
 * @param song  A SongData.
 */
#define IS_RANDOM(song) ((song)->kind == KIND_RANDOM && (song)->id >= FIRST_RANDOM && (song)->id <= LAST_RANDOM)
/** What a random row can draw. */
struct LotCount {
    int row;                       ///< Place of the random song in the rows of BuildRows().
    int count;                     ///< Songs, or charts for a draw by level. A row with 0 is not shown.
};
// FUNCTION: GC471 0x005b14a0
void BuildList(const std::vector<SongRow>& rows, SongList* list, bool eventOnly, int sort, bool noFirst)
{
    list->clear();
    if (eventOnly) {
        list->reserve(rows.size() + 60);
        for (int i = 0; i < (int)rows.size(); i++) {
            ListRow row = { &rows.at(i), rows.at(i).song->id, 0, false };
            list->push_back(row);
        }
        std::sort(list->begin(), list->end(), SORT_BY(ByGenre));
        InsertFolders(list, SORT_GENRE);
    } else {
#ifdef PORT_FILES                  // fewer than 5 songs
        list->reserve(rows.size() * 4);
#else
        list->reserve(rows.size() * 4 - 18);
#endif
        if (sort == SORT_RANDOM) {
            LotCount lots[LAST_RANDOM - FIRST_RANDOM + 1] = { 0 };
            for (int i = 0; i < (int)rows.size(); i++) {
                const SongData* song = rows.at(i).song;
                if (IS_RANDOM(song)) {
                    lots[song->id - FIRST_RANDOM].row = i;
                }
            }
            for (int i = 0; i < (int)rows.size(); i++) {
                const SongData* song = rows.at(i).song;
                if (IS_RANDOM(song)) {
                    continue;
                }
#ifdef PC_EDITION
                if (pc::isOwn(song->id)) {
                    continue;
                }
#endif
                lots[0].count++;
                switch (song->genre) {
                case 1: lots[1].count++; break;
                case 2: lots[2].count++; break;
                case 3: lots[19].count++; break;
                case 4: lots[3].count++; break;
                case 5: lots[4].count++; break;
                case 6: lots[5].count++; break;
                case 7: lots[20].count++; break;
                }
                for (int j = 0; j < 4; j++) {
                    if (rows.at(i).playable[j]) {
                        switch (min(song->level[j], 15)) {
                        case 1: lots[6].count++; lots[16].count++; break;
                        case 2: lots[7].count++; lots[16].count++; break;
                        case 3: lots[8].count++; lots[16].count++; break;
                        case 4: lots[9].count++; lots[16].count++; break;
                        case 5: lots[10].count++; lots[16].count++; break;
                        case 6: lots[11].count++; lots[17].count++; break;
                        case 7: lots[12].count++; lots[17].count++; break;
                        case 8: lots[13].count++; lots[17].count++; break;
                        case 9: lots[14].count++; lots[17].count++; break;
                        case 10: lots[15].count++; lots[17].count++; break;
                        case 11: lots[21].count++; lots[18].count++; break;
                        case 12: lots[22].count++; lots[18].count++; break;
                        case 13: lots[23].count++; lots[18].count++; break;
                        case 14: lots[24].count++; lots[18].count++; break;
                        case 15: lots[25].count++; lots[18].count++; break;
                        }
                    }
                }
            }
            for (int i = 0; i < LAST_RANDOM - FIRST_RANDOM + 1; i++) {
                if (lots[i].count > 0) {
                    ListRow row = { &rows.at(lots[i].row), i + FIRST_RANDOM, 0, false };
                    list->push_back(row);
                }
            }
        } else {
            if (sort == SORT_GENRE && !noFirst) {
                for (int i = 0; i < (int)rows.size(); i++) {
                    const SongData* song = rows.at(i).song;
                    if (IS_RANDOM(song)) {
                        continue;
                    }
                    if (rows.at(i).song->firstInGenre != 0) {
                        ListRow row = { &rows.at(i), song->id, 0, true };
                        list->push_back(row);
                    }
                }
                std::sort(list->begin(), list->end(), SORT_BY(ByLevels));
            }
            for (int i = 0; i < (int)rows.size(); i++) {
                const SongData* song = rows.at(i).song;
                if (IS_RANDOM(song)) {
                    continue;
                }
                switch (sort) {
                case SORT_GENRE: {
                    ListRow row = { &rows.at(i), song->id, 0, false };
                    list->push_back(row);
                    break;
                }
                case SORT_LEVEL:
                    for (int j = 0; j < 4; j++) {
                        if (rows.at(i).playable[j]) {
                            ListRow row = { &rows.at(i), song->id, j, false };
                            list->push_back(row);
                        }
                    }
                    break;
                case SORT_NEW:
                    if (rows.at(i).isNew == true) {
                        ListRow row = { &rows.at(i), song->id, 0, false };
                        list->push_back(row);
                    }
                    break;
                case SORT_PUSHED:
                    if (rows.at(i).isPushed == true) {
                        ListRow row = { &rows.at(i), song->id, 0, false };
                        list->push_back(row);
                    }
                    break;
                case SORT_MARKED:
                    if (rows.at(i).isMarked == true) {
                        ListRow row = { &rows.at(i), song->id, 0, false };
                        list->push_back(row);
                    }
                    break;
                case SORT_TITLE:
                case SORT_SCORE: {
                    ListRow row = { &rows.at(i), song->id, 0, false };
                    list->push_back(row);
                    break;
                }
                }
            }
        }
        switch (sort) {
        case SORT_GENRE: compare = SORT_BY(ByGenre); break;
        case SORT_LEVEL: compare = SORT_BY(ByLevel); break;
        case SORT_NEW: compare = SORT_BY(ByGenre); break;
        case SORT_PUSHED: compare = SORT_BY(ByGenre); break;
        case SORT_MARKED: compare = SORT_BY(ByGenre); break;
        case SORT_TITLE: compare = SORT_BY(ByTitle); break;
        case SORT_SCORE: compare = SORT_BY(ByScore); break;
        case SORT_RANDOM: compare = SORT_BY(ByRandomTitle); break;
        }
        SongList::iterator it = list->begin();
        if (sort == SORT_GENRE) {
            while (it != list->end() && it->isFirst) {
                ++it;
            }
        }
        std::sort(it, list->end(), compare);
        InsertFolders(list, sort);
    }
}

/**
 * Whether any song is marked by the player, so that the tab #SORT_MARKED is shown.
 * @param session  The player's records.
 * @return True when there is one.
 * @callers Load()
 */
// FUNCTION: GC471 0x005b1fa0
static bool HasMarkedSongs(CNesysCommTask* session)
{
    const std::vector<SongChoice> songs(*session->Songs());
    for (int i = 0; i < Avatars()->songCount; i++) {
        int id = Avatars()->songs[i].id;
        for (int j = 0; j < (int)songs.size(); j++) {
            if (id == songs.at(j).id && songs.at(j).isMarked) {
                return true;
            }
        }
    }
    return false;
}

/**
 * Whether any song is promoted by the network, so that the tab #SORT_PUSHED is shown.
 * @param session  The player's records.
 * @return True when there is one.
 * @callers Load()
 */
// FUNCTION: GC471 0x005b20a0
static bool HasPushedSongs(CNesysCommTask* session)
{
    const std::vector<SongChoice> songs(*session->Songs());
    for (int i = 0; i < Avatars()->songCount; i++) {
        int id = Avatars()->songs[i].id;
        for (int j = 0; j < (int)songs.size(); j++) {
            if (id == songs.at(j).id && songs.at(j).isPushed) {
                return true;
            }
        }
    }
    return false;
}

/**
 * Whether any song is new to this player, so that the tab #SORT_NEW is shown.
 * @param session  The player's records.
 * @return True when there is one.
 * @callers Load()
 */
// FUNCTION: GC471 0x005b21a0
static bool HasNewSongs(CNesysCommTask* session)
{
    const std::vector<SongChoice> songs(*session->Songs());
    for (int i = 0; i < Avatars()->songCount; i++) {
        int id = Avatars()->songs[i].id;
        for (int j = 0; j < (int)songs.size(); j++) {
            if (id == songs.at(j).id && songs.at(j).isNew) {
                return true;
            }
        }
    }
    return false;
}

/**
 * The first song of the catalog that belongs to the running event. Song id, or 0 without one. Used by WaitWishes().
 */
// FUNCTION: GC471 0x005b22a0
static int FirstEventSong()
{
    for (int i = 0; i < Avatars()->songCount; i++) {
        int id = Avatars()->songs[i].id;
        for (int j = 0; j < Event()->songCount; j++) {
            if (id == Event()->songs[j]) {
                return id;
            }
        }
    }
    return 0;
}

/** A song in the network's ranking of songs. 672 bytes. The same as RegionRankingRow. */
struct SongRanking {
    char unknown000[8];            ///< Unknown. Nothing in the decompiled source uses it.
    int song;                      ///< +008 Song id.
    char unknown00C[0x294];        ///< Unknown. Nothing in the decompiled source uses it.
};
/** The network's ranking of songs, best first. */
typedef std::vector<SongRanking> SongRankings;
/**
 * The network's ranking of songs, NULL without one.
 * @param session  The player's records.
 */
#define RANKING(session) ((SongRankings*)(session)->Ranking4())

// FUNCTION: GC471 0x005b2330
void BuildRows(std::vector<SongRow>* rows, CNesysCommTask* session, bool eventOnly)
{
    rows->clear();
    if (eventOnly) {
        rows->reserve(Event()->songCount);
    } else {
        rows->reserve(session->Songs()->size() + LAST_RANDOM - FIRST_RANDOM + 1);
    }
    for (int i = 0; i < Avatars()->songCount; i++) {
        SongRow rowId = { 0 };
        int total = 0;
        int charts = 0;
        const SongData* song = &Avatars()->songs[i];
        rowId.song = NULL;
        rowId.isNew = false;
        rowId.isPushed = false;
        rowId.isMarked = false;
        if (eventOnly) {
            for (int j = 0; j < Event()->songCount; j++) {
                if (song->id == Event()->songs[j]) {
                    rowId.song = song;
                    rowId.isNew = session->IsMusicNew(song->id, 0);
                    break;
                }
            }
        } else if (song->kind == KIND_RANDOM) {
            rowId.song = song;
        } else {
            for (int j = 0; j < (int)session->Songs()->size(); j++) {
                if (song->id == session->Songs()->at(j).id) {
                    rowId.song = song;
                    rowId.isNew = session->Songs()->at(j).isNew;
                    rowId.isPushed = session->Songs()->at(j).isPushed;
                    rowId.isMarked = session->Songs()->at(j).isMarked;
                    break;
                }
            }
        }
        if (rowId.song == NULL) {
            continue;
        }
        rowId.isFirst = false;
        if (song->firstInGenre != 0) {
            rowId.isFirst = true;
        }
        rowId.place = 0;
        if (RANKING(session) != NULL) {
            for (int j = 0; j < ((int)RANKING(session)->size() > 10 ? 10 : (int)RANKING(session)->size()); j++) {
                if (song->id == RANKING(session)->at(j).song) {
                    rowId.place = j + 1;
                    break;
                }
            }
        }
        for (int j = 0; j < 4; j++) {
            if (j != 3) {
                if (song->level[j] <= session->LevelLimit()) {
                    rowId.playable[j] = true;
                    charts++;
                    total += session->BestScore(song->id, j);
                }
            } else if (session->ExtraState(song->id) == 2) {
                if (song->level[j] <= session->LevelLimit()) {
                    rowId.playable[j] = true;
                    charts++;
                    total += session->BestScore(song->id, j);
                }
            }
        }
#ifdef PC_EDITION
        if (pc::isOwn(song->id)) {     // nothing of a custom song has to be earned
            charts = total = 0;
            for (int j = 0; j < 4; j++) {
                rowId.playable[j] = song->level[j] > 0;
                if (rowId.playable[j]) {
                    charts++;
                    total += session->BestScore(song->id, j);
                }
            }
        }
#endif
        rowId.average = 0.0f;
        rowId.average = (float)total / charts;           // not a number without a playable chart
        rows->push_back(rowId);
    }
}

// ---- Pictures ----

/**
 * Writes the six corners of a picture, two triangles.
 * @param[out] out  Room for six corners. NULL does nothing.
 * @param x         Left edge, in pixels.
 * @param y         Upper edge, in pixels.
 * @param width     In pixels.
 * @param height    In pixels.
 * @param u         Left edge in the picture file, 0 to 1.
 * @param v         Upper edge in the picture file, 0 to 1.
 * @param uSize     Width in the picture file, 0 to 1.
 * @param vSize     Height in the picture file, 0 to 1.
 * @param color     Alpha, red, green, blue.
 * @callers AddSongPart()
 */
// FUNCTION: GC471 0x005b2a50
static void AddSongQuad(ScreenVertex* out, float x, float y, float width, float height, float u, float v, float uSize,
                                 float vSize, D3DCOLOR color)
{
    if (out == NULL) {
        return;
    }
    out->x = x;
    out->y = y + height;
    out->z = 0.0f;
    out->u = u;
    out->v = v + vSize;
    out->rhw = 1.0f;
    out->color = color;
    out++;
    out->x = x;
    out->y = y;
    out->z = 0.0f;
    out->u = u;
    out->v = v;
    out->rhw = 1.0f;
    out->color = color;
    out++;
    out->x = x + width;
    out->y = y;
    out->z = 0.0f;
    out->u = u + uSize;
    out->v = v;
    out->rhw = 1.0f;
    out->color = color;
    out++;
    out->x = x + width;
    out->y = y + height;
    out->z = 0.0f;
    out->u = u + uSize;
    out->v = v + vSize;
    out->rhw = 1.0f;
    out->color = color;
    out++;
    out->x = x;
    out->y = y + height;
    out->z = 0.0f;
    out->u = u;
    out->v = v + vSize;
    out->rhw = 1.0f;
    out->color = color;
    out++;
    out->x = x + width;
    out->y = y;
    out->z = 0.0f;
    out->u = u + uSize;
    out->v = v;
    out->rhw = 1.0f;
    out->color = color;
    out++;
}

/** Room for the pictures that are drawn in one call, 6 corners each. */
enum {
    MAX_SONG_VERTICES = 48,        ///< 8 parts of a song's sheet.
    MAX_NAME_VERTICES = 78         ///< 13 folder names: every line and the focus.
};
/** Corners in `songVertices`. */
// GLOBAL: GC471 0x007f1ba8
static int songVertexCount;
/** The parts that AddSongPart() has collected for CSelectMusicInformation::DrawBatch(). */
// GLOBAL: GC471 0x007f1bb8
static ScreenVertex songVertices[MAX_SONG_VERTICES];
/** Alpha blending before BeginSongPicture(). */
// GLOBAL: GC471 0x007f1ba4
static DWORD songBlend;
/** Source factor of the blending before BeginSongPicture(). */
// GLOBAL: GC471 0x007f1ba0
static DWORD songSource;
/** Target factor of the blending before BeginSongPicture(). */
// GLOBAL: GC471 0x007f1b9c
static DWORD songDestination;
/** Repeating to the side before BeginSongPicture(). */
// GLOBAL: GC471 0x007f1b98
static DWORD songAddressU;
/** Repeating up and down before BeginSongPicture(). */
// GLOBAL: GC471 0x007f130c
static DWORD songAddressV;

// FUNCTION: GC471 0x005b2690
void EndSongPicture(IDirect3DDevice9* device)
{
    device->SetRenderState(D3DRS_ALPHABLENDENABLE, songBlend);
    device->SetRenderState(D3DRS_SRCBLEND, songSource);
    device->SetRenderState(D3DRS_DESTBLEND, songDestination);
    device->SetSamplerState(0, D3DSAMP_ADDRESSU, songAddressU);
    device->SetSamplerState(0, D3DSAMP_ADDRESSV, songAddressV);
}

// FUNCTION: GC471 0x005b2720
void BeginSongPicture(IDirect3DDevice9* device)
{
    device->GetRenderState(D3DRS_ALPHABLENDENABLE, &songBlend);
    device->GetRenderState(D3DRS_SRCBLEND, &songSource);
    device->GetRenderState(D3DRS_DESTBLEND, &songDestination);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    device->GetSamplerState(0, D3DSAMP_ADDRESSU, &songAddressU);
    device->GetSamplerState(0, D3DSAMP_ADDRESSV, &songAddressV);
    device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
}

/** Forgets the collected parts. Called by CSelectMusicInformation::Clear() and DrawSelectMusic(). */
// FUNCTION: GC471 0x005b2810
static void ClearSongParts()
{
    memset(songVertices, 0, sizeof(songVertices));
    songVertexCount = 0;
}

/**
 * Collects a part of a song's sheet for CSelectMusicInformation::DrawBatch(). Does nothing when there is no more room.
 * @param part   A #SongPart.
 * @param x      Left edge, in pixels. CSelectMusicInformation::Draw() takes the middle instead.
 * @param y      Upper edge, in pixels.
 * @param alpha  0 invisible to 1 solid.
 * @callers DrawSelectMusic()
 */
// FUNCTION: GC471 0x005b2d80
static void AddSongPart(int part, float x, float y, float alpha)
{
    if (songVertexCount + 6 > MAX_SONG_VERTICES) {
        return;
    }
    float widthNo = songParts[part].width;
    float heightNo = songParts[part].height;
    float left = x;
    float newTop = y;
    float sheetWidth = 512.0f;
    float sheetHeight = 256.0f;
    D3DCOLOR theColor = ((DWORD)(alpha * 255.0f) << 24) | 0xFFFFFF;
    AddSongQuad(&songVertices[songVertexCount], left - TEXEL, newTop - TEXEL, widthNo, heightNo, (songParts[part].x + TEXEL) / sheetWidth,
                (songParts[part].y + TEXEL) / sheetHeight, widthNo / sheetWidth, heightNo / sheetHeight, theColor);
    songVertexCount += 6;
}

// FUNCTION: GC471 0x005b2840
bool CSelectMusicInformation::Finish()
{
    if (state != 3) {
        if (state != 2 || (file != NULL && !file->IsLoaded())) {
            return false;
        }
    }
    if (file != NULL) {
        file->Unknown();
        file = NULL;
    }
    state = 3;
    return true;
}

// FUNCTION: GC471 0x005b28c0
bool CSelectMusicInformation::Request()
{
    if (state != 1 || file == NULL) {
        return false;
    }
    file->Request();
    state = 2;
    return true;
}

// FUNCTION: GC471 0x005b2900
void CSelectMusicInformation::Clear()
{
    texture.Release();
    if (file != NULL) {
        file->Unknown();
        file = NULL;
    }
    state = 0;
    ClearSongParts();
}

// FUNCTION: GC471 0x005b2950
bool CSelectMusicInformation::Loaded()
{
    if (file != NULL && !file->IsLoaded()) {
        return false;
    }
    if (file != NULL) {
        file->Unknown();
        file = NULL;
    }
    return true;
}

// FUNCTION: GC471 0x005b29b0
CSelectMusicInformation::~CSelectMusicInformation()
{
    Clear();
}

// FUNCTION: GC471 0x005b2a10
CSelectMusicInformation::CSelectMusicInformation() : file(NULL), state(0)
{
}

// FUNCTION: GC471 0x005b2c30
void CSelectMusicInformation::Draw(IDirect3DDevice9* device, int part, float x, float y, float scaleX, float scaleY, float alpha, bool dark)
{
    if (1.0f == scaleX && 1.0f == scaleY) {
        ((LoadedTexture*)&texture)->SetFilter(0);
    } else {
        ((LoadedTexture*)&texture)->SetFilter(1);
    }
    D3DCOLOR colorId;
    if (dark) {
        colorId = 0x808080;
    } else {
        colorId = 0xFFFFFF;
    }
    colorId = ((int)(alpha * 255.0f) << 24) | colorId;
    float widthNo = songParts[part].width * scaleX;
    float height = songParts[part].height * scaleY;
    float leftNo = x - widthNo / 2.0f;
    float top = y - height / 2.0f;
    DrawPicture(device, &texture, leftNo - TEXEL, top - TEXEL, widthNo, height, songParts[part].x + TEXEL, songParts[part].y + TEXEL,
              songParts[part].width, songParts[part].height, colorId, false);
}

// FUNCTION: GC471 0x005b2ea0
bool CSelectMusicInformation::Idle()
{
    if (state != 2) {
        return true;
    }
    return Finish();
}

// FUNCTION: GC471 0x005b2ec0
bool CSelectMusicInformation::Ready()
{
    switch (state) {
        break;
    case 2:
        Finish();
        return false;
    case 1:
        Request();
        return false;
    case 0:
        return false;
    }
    return true;
}

// FUNCTION: GC471 0x005b2f10
void CSelectMusicInformation::DrawBatch(IDirect3DDevice9* device)
{
    if (!Ready()) {
        return;
    }
    if (songVertexCount != 0) {
        const int format = SCREEN_VERTEX_FORMAT;
        ((LoadedTexture*)&texture)->SetFilter(0);
        DrawShape(device, sizeof(ScreenVertex), format, D3DPT_TRIANGLELIST, songVertexCount, songVertices, &texture);
    }
}

// FUNCTION: GC471 0x005b2f80
void CSelectMusicInformation::DrawReady(IDirect3DDevice9* device, int part, float x, float y, float scaleX, float scaleY, float alpha, bool dark)
{
    if (!Ready()) {
        return;
    }
    if (1.0f == scaleX && 1.0f == scaleY) {
        ((LoadedTexture*)&texture)->SetFilter(0);
    } else {
        ((LoadedTexture*)&texture)->SetFilter(1);
    }
    D3DCOLOR colorId;
    if (dark) {
        colorId = 0x808080;
    } else {
        colorId = 0xFFFFFF;
    }
    colorId = ((int)(alpha * 255.0f) << 24) | colorId;
    float widthNo = songParts[part].width * scaleX;
    float height = songParts[part].height * scaleY;
    float leftNo = x - widthNo / 2.0f;
    float top = y - height / 2.0f;
    DrawPicture(device, &texture, leftNo - TEXEL, top - TEXEL, widthNo, height, songParts[part].x + TEXEL, songParts[part].y + TEXEL,
              songParts[part].width, songParts[part].height, colorId, false);
}

// FUNCTION: GC471 0x005b30e0
bool CSelectMusicInformation::Prepare(const SongData* song)
{
    if (state != 0 || file != NULL) {
        return false;
    }
    Clear();
    char path[260];
    if (Region() == 0) {
        sprintf_s(path, 260, "%s%s%s", "data/stage/2d/", song->art, "_menu.dds");
    } else {
        sprintf_s(path, 260, "%s%s%s", "data/stage/2d/eng/", song->art, "_menu.dds");
        if (PathFileExistsA(path) != TRUE) {
            sprintf_s(path, 260, "%s%s%s", "data/stage/2d/", song->art, "_menu.dds");
        }
    }
    file = OpenTexture(path, &texture, false);
    state = 1;
    return true;
}

// FUNCTION: GC471 0x005b3210
bool CSelectMusicInformation::Load(SongData* song)
{
    if (file != NULL) {
        return false;
    }
    Clear();
    char path[260];
    if (Region() == 0) {
        sprintf_s(path, 260, "%s%s%s", "data/stage/2d/", song->art, "_menu.dds");
    } else {
        sprintf_s(path, 260, "%s%s%s", "data/stage/2d/eng/", song->art, "_menu.dds");
        if (PathFileExistsA(path) != TRUE) {
            sprintf_s(path, 260, "%s%s%s", "data/stage/2d/", song->art, "_menu.dds");
        }
    }
    file = OpenTexture(path, &texture, false);
    file->Request();
    return true;
}

/** Corners in `nameVertices`. */
// GLOBAL: GC471 0x007f1308
static int nameVertexCount;
/** The names that AddFolderName() has collected for CSelectMusicBookmark::DrawBatch(). */
// GLOBAL: GC471 0x007f1310
static ScreenVertex nameVertices[MAX_NAME_VERTICES];
/** Alpha blending before BeginFolderNames(). */
// GLOBAL: GC471 0x007f1304
static DWORD nameBlend;
/** Source factor of the blending before BeginFolderNames(). */
// GLOBAL: GC471 0x007f1300
static DWORD nameSource;
/** Target factor of the blending before BeginFolderNames(). */
// GLOBAL: GC471 0x007f12fc
static DWORD nameDestination;
/** Repeating to the side before BeginFolderNames(). */
// GLOBAL: GC471 0x007f12f8
static DWORD nameAddressU;
/** Repeating up and down before BeginFolderNames(). */
// GLOBAL: GC471 0x007f12f4
static DWORD nameAddressV;

/**
 * Puts back the settings from before BeginFolderNames().
 * @param device  The Direct3D device.
 * @callers DrawSelectMusic()
 */
// FUNCTION: GC471 0x005b3330
static void EndFolderNames(IDirect3DDevice9* device)
{
    device->SetRenderState(D3DRS_ALPHABLENDENABLE, nameBlend);
    device->SetRenderState(D3DRS_SRCBLEND, nameSource);
    device->SetRenderState(D3DRS_DESTBLEND, nameDestination);
    device->SetSamplerState(0, D3DSAMP_ADDRESSU, nameAddressU);
    device->SetSamplerState(0, D3DSAMP_ADDRESSV, nameAddressV);
}

/**
 * Prepares the device for the folder names, like BeginSongPicture().
 * @param device  The Direct3D device.
 * @callers DrawSelectMusic()
 */
// FUNCTION: GC471 0x005b33c0
static void BeginFolderNames(IDirect3DDevice9* device)
{
    device->GetRenderState(D3DRS_ALPHABLENDENABLE, &nameBlend);
    device->GetRenderState(D3DRS_SRCBLEND, &nameSource);
    device->GetRenderState(D3DRS_DESTBLEND, &nameDestination);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    device->GetSamplerState(0, D3DSAMP_ADDRESSU, &nameAddressU);
    device->GetSamplerState(0, D3DSAMP_ADDRESSV, &nameAddressV);
    device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
}

/** Forgets the collected names. Called by CSelectMusicBookmark::Clear() and DrawSelectMusic(). */
// FUNCTION: GC471 0x005b34b0
static void ClearFolderNames()
{
    memset(nameVertices, 0, sizeof(nameVertices));
    nameVertexCount = 0;
}

// FUNCTION: GC471 0x005b34e0
void CSelectMusicBookmark::Clear()
{
    texture.Release();
    if (file != NULL) {
        file->Unknown();
        file = NULL;
    }
    ClearFolderNames();
}

// FUNCTION: GC471 0x005b3520
bool CSelectMusicBookmark::Loaded()
{
    if (file != NULL && !file->IsLoaded()) {
        return false;
    }
    if (file != NULL) {
        file->Unknown();
        file = NULL;
    }
    return true;
}

// FUNCTION: GC471 0x005b3580
CSelectMusicBookmark::~CSelectMusicBookmark()
{
    Clear();
}

// FUNCTION: GC471 0x005b35e0
CSelectMusicBookmark::CSelectMusicBookmark() : file(NULL)
{
}

/**
 * Writes the six corners of a picture, two triangles.
 * @param[out] out  Room for six corners. NULL does nothing.
 * @param x         Left edge, in pixels.
 * @param y         Upper edge, in pixels.
 * @param width     In pixels.
 * @param height    In pixels.
 * @param u         Left edge in the picture file, 0 to 1.
 * @param v         Upper edge in the picture file, 0 to 1.
 * @param uSize     Width in the picture file, 0 to 1.
 * @param vSize     Height in the picture file, 0 to 1.
 * @param color     Alpha, red, green, blue.
 * @callers AddFolderName()
 */
// FUNCTION: GC471 0x005b3610
static void AddNameQuad(ScreenVertex* out, float x, float y, float width, float height, float u, float v, float uSize,
                                 float vSize, D3DCOLOR color)
{
    if (out == NULL) {
        return;
    }
    out->x = x;
    out->y = y + height;
    out->z = 0.0f;
    out->u = u;
    out->v = v + vSize;
    out->rhw = 1.0f;
    out->color = color;
    out++;
    out->x = x;
    out->y = y;
    out->z = 0.0f;
    out->u = u;
    out->v = v;
    out->rhw = 1.0f;
    out->color = color;
    out++;
    out->x = x + width;
    out->y = y;
    out->z = 0.0f;
    out->u = u + uSize;
    out->v = v;
    out->rhw = 1.0f;
    out->color = color;
    out++;
    out->x = x + width;
    out->y = y + height;
    out->z = 0.0f;
    out->u = u + uSize;
    out->v = v + vSize;
    out->rhw = 1.0f;
    out->color = color;
    out++;
    out->x = x;
    out->y = y + height;
    out->z = 0.0f;
    out->u = u;
    out->v = v + vSize;
    out->rhw = 1.0f;
    out->color = color;
    out++;
    out->x = x + width;
    out->y = y;
    out->z = 0.0f;
    out->u = u + uSize;
    out->v = v;
    out->rhw = 1.0f;
    out->color = color;
    out++;
}

// FUNCTION: GC471 0x005b37f0
void CSelectMusicBookmark::DrawBatch(IDirect3DDevice9* device)
{
    if (nameVertexCount != 0) {
        const int format = SCREEN_VERTEX_FORMAT;
        ((LoadedTexture*)&texture)->SetFilter(0);
        DrawShape(device, sizeof(ScreenVertex), format, D3DPT_TRIANGLELIST, nameVertexCount, nameVertices, &texture);
    }
}
#ifdef PC_EDITION

/** Corners of the names of the folder with custom songs. They have a picture of their own, so DrawOwnNames() draws them after the others. */
static ScreenVertex ownVertices[MAX_NAME_VERTICES];
/** Corners in `ownVertices`. */
static int ownVertexCount;

/**
 * Draws the collected names of the folder with custom songs, and forgets them.
 * @param device  The Direct3D device.
 * @param names   The picture, or NULL before it is there.
 * @callers DrawSelectMusic()
 */
static void DrawOwnNames(IDirect3DDevice9* device, CSelectMusicBookmark* names)
{
    if (ownVertexCount != 0 && names != NULL) {
        memcpy(nameVertices, ownVertices, sizeof(nameVertices));
        nameVertexCount = ownVertexCount;
        names->DrawBatch(device);
    }
    ownVertexCount = 0;
}
#endif

/**
 * Collects the name of a folder for CSelectMusicBookmark::DrawBatch(). Does nothing when there is no more room.
 * @param sort    The tab, a #SongSort.
 * @param folder  Id of the folder, #FIRST_FOLDER and more.
 * @param x       Left edge, in pixels.
 * @param y       Upper edge, in pixels.
 * @param alpha   0 invisible to 1 solid.
 * @callers DrawSelectMusic()
 */
// FUNCTION: GC471 0x005b3850
static void AddFolderName(int sort, int folder, float x, float y, float alpha)
{
    if (nameVertexCount + 6 > MAX_NAME_VERTICES) {
        return;
    }
#ifdef PC_EDITION
    if (folder == FIRST_FOLDER + pc::kOwnFolder && (sort == SORT_GENRE || sort == SORT_PUSHED || sort == SORT_NEW || sort == SORT_MARKED)) {
        if (ownVertexCount + 6 <= MAX_NAME_VERTICES) {
            AddNameQuad(&ownVertices[ownVertexCount], x - TEXEL, y - TEXEL, 256.0f, 32.0f, TEXEL / 256.0f, TEXEL / 32.0f, 1.0f, 1.0f,
                        ((DWORD)(alpha * 255.0f) << 24) | 0xFFFFFF);
            ownVertexCount += 6;
        }
        return;
    }
#endif
    const PictureRect& rectId = folderNames[folder - FIRST_FOLDER];
    float widthNo = rectId.width;
    float heightNo = rectId.height;
    float left = x;
    float newTop = y;
    float sheetWidth = kBookmarkSizes[sort].width;
    float sheetHeight = kBookmarkSizes[sort].height;
    D3DCOLOR theColor = ((DWORD)(alpha * 255.0f) << 24) | 0xFFFFFF;
    AddNameQuad(&nameVertices[nameVertexCount], left - TEXEL, newTop - TEXEL, widthNo, heightNo, (rectId.x + TEXEL) / sheetWidth,
                (rectId.y + TEXEL) / sheetHeight, widthNo / sheetWidth, heightNo / sheetHeight, theColor);
    nameVertexCount += 6;
}

// FUNCTION: GC471 0x005b3980
bool CSelectMusicBookmark::Load(int sort)
{
    if (file != NULL) {
        return false;
    }
    Clear();
#ifdef PC_EDITION
    if (sort == SORT_COUNT) {
        file = OpenTexture(pc::kOwnFolderName, &texture, false);
        file->Request();
        return true;
    }
#endif
    if (Region() == 0) {
        file = OpenTexture(kBookmarkFiles[sort], &texture, false);
    } else {
        file = OpenTexture(kBookmarkFilesEnglish[sort], &texture, false);
    }
    file->Request();
    return true;
}

/** Alpha blending before BeginSortAnim(). */
// GLOBAL: GC471 0x007f2108
static DWORD sortBlend;
/** Source factor of the blending before BeginSortAnim(). */
// GLOBAL: GC471 0x007f2104
static DWORD sortSource;
/** Target factor of the blending before BeginSortAnim(). */
// GLOBAL: GC471 0x007f2100
static DWORD sortDestination;
/** Repeating to the side before BeginSortAnim(). */
// GLOBAL: GC471 0x007f20fc
static DWORD sortAddressU;
/** Repeating up and down before BeginSortAnim(). */
// GLOBAL: GC471 0x007f20f8
static DWORD sortAddressV;

/**
 * Puts back the settings from before BeginSortAnim().
 * @param device  The Direct3D device.
 * @callers DrawSelectMusic()
 */
// FUNCTION: GC471 0x005afcb0
static void EndSortAnim(IDirect3DDevice9* device)
{
    device->SetRenderState(D3DRS_ALPHABLENDENABLE, sortBlend);
    device->SetRenderState(D3DRS_SRCBLEND, sortSource);
    device->SetRenderState(D3DRS_DESTBLEND, sortDestination);
    device->SetSamplerState(0, D3DSAMP_ADDRESSU, sortAddressU);
    device->SetSamplerState(0, D3DSAMP_ADDRESSV, sortAddressV);
}

/**
 * Prepares the device for the sign of the tab, like BeginSongPicture().
 * @param device  The Direct3D device.
 * @callers DrawSelectMusic()
 */
// FUNCTION: GC471 0x005afd40
static void BeginSortAnim(IDirect3DDevice9* device)
{
    device->GetRenderState(D3DRS_ALPHABLENDENABLE, &sortBlend);
    device->GetRenderState(D3DRS_SRCBLEND, &sortSource);
    device->GetRenderState(D3DRS_DESTBLEND, &sortDestination);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    device->GetSamplerState(0, D3DSAMP_ADDRESSU, &sortAddressU);
    device->GetSamplerState(0, D3DSAMP_ADDRESSV, &sortAddressV);
    device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
}

// FUNCTION: GC471 0x005afe30
void CSelectMusicSortAnim::Clear()
{
    texture.Release();
    if (file != NULL) {
        file->Unknown();
        file = NULL;
    }
}

// FUNCTION: GC471 0x005afe70
bool CSelectMusicSortAnim::Loaded()
{
    if (file != NULL && !file->IsLoaded()) {
        return false;
    }
    if (file != NULL) {
        file->Unknown();
        file = NULL;
    }
    return true;
}

// FUNCTION: GC471 0x005afed0
CSelectMusicSortAnim::~CSelectMusicSortAnim()
{
    Clear();
}

// FUNCTION: GC471 0x005aff30
CSelectMusicSortAnim::CSelectMusicSortAnim() : file(NULL)
{
}

// FUNCTION: GC471 0x005aff60
bool CSelectMusicSortAnim::Draw(IDirect3DDevice9* device, int sort, float time)
{
    if (time < 1.0f) {
        float slide = 0.0f;
        float alpha = 1.0f;
        if (time <= 0.2f) {
            slide = (1.0f - time / 0.2f) * -80.0f;
            alpha = time / 0.2f;
        } else if (time >= 0.8f) {
            slide = (time - 0.8f) / 0.2f * -80.0f;
            alpha = 1.0f - (time - 0.8f) / 0.2f;
        }
        ((LoadedTexture*)&texture)->SetFilter(0);
        D3DCOLOR color = ((int)(alpha * 255.0f) << 24) | 0xFFFFFF;
        {
            float curX = 0.0f + slide;
            float yData = 195.0f;
            float widthNo = sortBack.width;
            float height = sortBack.height;
            DrawPicture(device, &texture, curX - TEXEL, yData - TEXEL, widthNo, height, sortBack.x + TEXEL, sortBack.y + TEXEL, sortBack.width,
                      sortBack.height, color, false);
        }
        {
            float curX = 2.0f + slide;
            float yData = 235.0f;
            float widthNo = sortNames[sort].width;
            float height = sortNames[sort].height;
            DrawPicture(device, &texture, curX - TEXEL, yData - TEXEL, widthNo, height, sortNames[sort].x + TEXEL, sortNames[sort].y + TEXEL,
                      sortNames[sort].width, sortNames[sort].height, color, false);
        }
        return true;
    } else {
        return false;
    }
}

// FUNCTION: GC471 0x005b0190
bool CSelectMusicSortAnim::Load()
{
    if (file != NULL) {
        return false;
    }
    Clear();
    if (Region() == 0) {
        file = OpenTexture("data/2d_boost/menu/sort_anim.dds", &texture, false);
    } else {
        file = OpenTexture("data/2d_boost/menu/sort_anim_eng.dds", &texture, false);
    }
    file->Request();
    return true;
}

// FUNCTION: GC471 0x004484a0
ListIcons::ListIcons() : file(NULL)
{
    loaded = false;
}

// FUNCTION: GC471 0x004484d0
ListIcons::~ListIcons()
{
    Clear();
}

// FUNCTION: GC471 0x00448530
bool ListIcons::Load(const char* path)
{
    if (path == NULL) {
        return false;
    }
    if (file != NULL || loaded) {
        return true;
    }
    file = OpenTexture(path, &texture, false);
    file->Request();
    return true;
}

// FUNCTION: GC471 0x00448590
bool ListIcons::Loaded()
{
    if (loaded) {
        return true;
    }
    if (file == NULL) {
        return false;
    }
    if (!file->IsLoaded()) {
        return false;
    }
    if (file != NULL) {
        file->Unknown();
        file = NULL;
    }
    loaded = true;
    return true;
}

// FUNCTION: GC471 0x00448600
void ListIcons::Clear()
{
    texture.Release();
    if (file != NULL) {
        file->Unknown();
        file = NULL;
    }
    loaded = false;
}

// EXTERN: GC471 0x00448650
inline Texture* ListIcons::Picture()
{
    return &texture;
}

// FUNCTION: GC471 0x00448670
bool ListIcons::Draw(float x, float y, float width, float height, float fromX, float fromY, float fromWidth, float fromHeight)
{
    if (!loaded) {
        return false;
    }
    ((LoadedTexture*)Picture())->SetFilter(0);
    DrawPicture(GetDevice(), Picture(), x - TEXEL, y - TEXEL, width, height, fromX + TEXEL, fromY + TEXEL, fromWidth, fromHeight, -1, false);
    return true;
}

// ---- Moving through the list ----

// FUNCTION: GC471 0x004476c0
void RepeatGuard::Update(bool held)
{
    if (on) {
        if (held) {
            time = max(time - AppTimer()->Seconds(), 0.0f);
        } else {
            Reset();
        }
    }
}

// FUNCTION: GC471 0x00447730
bool RepeatGuard::Ready()
{
    return time <= 0.0f;
}

// FUNCTION: GC471 0x00447760
void RepeatGuard::Start()
{
    if (!on) {
        on = true;
        time = 0.35f;
    }
}

// FUNCTION: GC471 0x00447790
CInstanceItem::CInstanceItem(int index, Anim::Movie* movie)
{
    song = ((ShownMovie*)movie)->Attach("mc_music_link", index + 10000, "imc_scroll_dds");
    folder = ((ShownMovie*)movie)->Attach("mc_index_link", index + 20000, "imc_scroll_dds");
    Set(true, false, 0, false, false, false, 0, 0, 0, 0, 0);
    Show(false);
}

// FUNCTION: GC471 0x00447860
CInstanceItem::~CInstanceItem()
{
}

// FUNCTION: GC471 0x00447880
void CInstanceItem::Set(bool newIsSong, bool isNew, int place, bool special, bool first, bool keys, int extra, int badge1, int badge2, int badge3, int badge4)
{
    isSong = newIsSong;
    if (extra == 2) {
        song->GotoFrame("jf_music_exon", true);
        song->FindClip("imc_tag_first_s/imc_music_ex")->GotoFrame("jf_tag_ex_on", true);
    } else if (extra == 1) {
        song->GotoFrame("jf_music_exoff", true);
        song->FindClip("imc_tag_first_s/imc_music_ex")->GotoFrame("jf_tag_ex_on", true);
    } else {
        song->GotoFrame("jf_music_exoff", true);
        song->FindClip("imc_tag_first_s/imc_music_ex")->GotoFrame("jf_tag_ex_off", true);
    }
    if (isNew) {
        song->FindClip("imc_tag_first_s/imc_music_new")->GotoFrame("jf_tag_new_on", true);
    } else {
        song->FindClip("imc_tag_first_s/imc_music_new")->GotoFrame("jf_tag_new_off", true);
    }
    song->FindClip("imc_tag_first_s/imc_music_no")->GotoFrame(kPlaceTags[place], true);
    if (special) {
        song->FindClip("imc_tag_first_s")->GotoFrame("jf_tag_first_super", true);
    } else if (first) {
        song->FindClip("imc_tag_first_s")->GotoFrame("jf_tag_first_on", true);
    } else {
        song->FindClip("imc_tag_first_s")->GotoFrame("jf_tag_first_off", true);
    }
    if (keys) {
        song->FindClip("imc_unlock_key_small")->GotoFrame("jf_keysmall_on", true);
    } else {
        song->FindClip("imc_unlock_key_small")->GotoFrame("jf_keysmall_off", true);
    }
    song->FindClip("imc_rate_smpl")->GotoFrame(kBadges[badge1], true);
    song->FindClip("imc_rate_nrml")->GotoFrame(kBadges[badge2], true);
    song->FindClip("imc_rate_hard")->GotoFrame(kBadges[badge3], true);
    if (extra == 2) {
        song->FindClip("imc_rate_extra")->GotoFrame(kBadges[badge4], true);
    }
}

#ifdef PC_EDITION
void CInstanceItem::SetFavorite(bool on)
{
    if (song->FindClip("imc_pc_favorite")) {
        song->FindClip("imc_pc_favorite")->GotoFrame(on ? "jf_pc_favorite_on" : "jf_pc_favorite_off", true);
    }
}
#endif

// FUNCTION: GC471 0x00447c80
void CInstanceItem::Show(bool on)
{
    if (on) {
        if (isSong) {
            song->SetVisible(true);
            folder->SetVisible(false);
        } else {
            song->SetVisible(false);
            folder->SetVisible(true);
        }
    } else {
        song->SetVisible(false);
        folder->SetVisible(false);
    }
}

// FUNCTION: GC471 0x00447d40
float CInstanceItem::Place(int index, int move, float time, unsigned column)
{
    float places[ITEM_COUNT][4] = {
        { 8.0f, 88.0f, 175.0f, 189.0f }, { 8.0f, 88.0f, 228.0f, 242.0f }, { 8.0f, 88.0f, 281.0f, 295.0f }, { 8.0f, 88.0f, 334.0f, 348.0f },
        { 8.0f, 88.0f, 387.0f, 401.0f }, { 8.0f, 88.0f, 440.0f, 454.0f }, { 8.0f, 88.0f, 701.0f, 715.0f }, { 8.0f, 88.0f, 754.0f, 768.0f },
        { 8.0f, 88.0f, 807.0f, 821.0f }, { 8.0f, 88.0f, 860.0f, 874.0f }, { 8.0f, 88.0f, 913.0f, 927.0f }, { 8.0f, 88.0f, 966.0f, 980.0f }
    };
    float place = places[index][column];
    if (move == MOVE_UP) {
        if (index > 0) {
            float part = 1.0f - time / kMoveTimes[move];
            place = places[index - 1][column] + (places[index][column] - places[index - 1][column]) * part;
        }
    } else if (move == MOVE_DOWN) {
        if (index < ITEM_COUNT - 1) {
            float part = 1.0f - time / kMoveTimes[move];
            place = places[index + 1][column] + (places[index][column] - places[index + 1][column]) * part;
        }
    } else if (move == MOVE_TAB_LEFT) {
        if (column >= 0 && column < 2) {
            float part = time / kMoveTimes[move];
            place = places[index][column] - ScreenWidth() * pow(part, 4.0f);
        }
    } else if (move == MOVE_TAB_RIGHT) {
        if (column >= 0 && column < 2) {
            float part = time / kMoveTimes[move];
            place = places[index][column] + ScreenWidth() * pow(part, 4.0f);
        }
    }
    return place;
}

// FUNCTION: GC471 0x00448130
float CInstanceItem::SongX(int index, int move, float time)
{
    return Place(index, move, time, 0);
}

// FUNCTION: GC471 0x00448160
float CInstanceItem::FolderX(int index, int move, float time)
{
    return Place(index, move, time, 1);
}

// FUNCTION: GC471 0x00448190
float CInstanceItem::SongY(int index, int move, float time)
{
    return Place(index, move, time, 2);
}

// FUNCTION: GC471 0x004481c0
float CInstanceItem::FolderY(int index, int move, float time)
{
    return Place(index, move, time, 3);
}

// FUNCTION: GC471 0x004481f0
float CInstanceItem::Alpha(int index, int move, float time)
{
    float alphas[ITEM_COUNT] = { 0.0f, 0.7f, 0.8f, 0.9f, 1.0f, 0.0f, 0.0f, 1.0f, 0.9f, 0.8f, 0.7f, 0.0f };
    float alpha = alphas[index];
    if (move == MOVE_UP) {
        if (index > 0) {
            float part = 1.0f - time / kMoveTimes[move];
            alpha = alphas[index - 1] + (alphas[index] - alphas[index - 1]) * part;
        }
    } else if (move == MOVE_DOWN) {
        if (index < ITEM_COUNT - 1) {
            float part = 1.0f - time / kMoveTimes[move];
            alpha = alphas[index + 1] + (alphas[index] - alphas[index + 1]) * part;
        }
    }
    return alpha;
}

// FUNCTION: GC471 0x004482e0
void CInstanceItem::Update(int index, int move, float time)
{
    float songX = SongX(index, move, time);
    float folderX = FolderX(index, move, time);
    float songY = SongY(index, move, time);
    float folderY = FolderY(index, move, time);
    float alpha = Alpha(index, move, time);
    ClipMatrix matrix;
    matrix = MoveMatrix(songX, songY, 0.0f);
    song->SetMatrix(matrix);
    matrix = MoveMatrix(folderX, folderY, 0.0f);
    folder->SetMatrix(matrix);
    color.SetAlpha(alpha);
    song->SetColor(color);
    folder->SetColor(color);
}

/** SongData with one more function. */
struct SongLevels : SongData {
    /**
     * Whether the song has a chart of at least some level.
     * @param withExtra  True looks at Extra too.
     * @param least      The level.
     * @return True when there is one.
     * @callers FillItems(), DrawSelectMusic()
     */
    bool HasLevel(bool withExtra, int least) const;
};
// FUNCTION: GC471 0x00447610
bool SongLevels::HasLevel(bool withExtra, int least) const
{
    for (int i = 0; i <= (withExtra ? 1 : 0) + 2; i++) {
        if (least <= level[i]) {
            return true;
        }
    }
    return false;
}

/** The next tab to the right that is shown. A #SongSort, -1 at the end. Used by ShowTabArrows() and Handle(). */
// FUNCTION: GC471 0x005a9340
static int NextTab()
{
    int next = -1;
    int atNo = -1;
    for (int i = 0; i < SORT_COUNT; i++) {
        if (sorting == kTabOrder[i]) {
            atNo = i;
            break;
        }
    }
    if (atNo != -1) {
        for (int i = atNo + 1; i < SORT_COUNT; i++) {
            if (hasTab[kTabOrder[i]]) {
                next = kTabOrder[i];
                break;
            }
        }
    }
    return next;
}

/** The next tab to the left that is shown. A #SongSort, -1 at the end. Used by ShowTabArrows() and Handle(). */
// FUNCTION: GC471 0x005a93e0
static int LastTab()
{
    int last = -1;
    int atNo = -1;
    for (int i = 0; i < SORT_COUNT; i++) {
        if (sorting == kTabOrder[i]) {
            atNo = i;
            break;
        }
    }
    if (atNo != -1) {
        for (int i = atNo - 1; i >= 0; i--) {
            if (hasTab[kTabOrder[i]]) {
                last = kTabOrder[i];
                break;
            }
        }
    }
    return last;
}

/**
 * Finds a row by its distance from the focus. The list has no end, so it starts again behind the last row.
 * @param fromFocus  Rows below the focus, negative above it.
 * @return Place in `visible`.
 * @callers SongAt(), IdAt() and the other functions that read a row
 */
// FUNCTION: GC471 0x005a9480
static int VisibleIndex(int fromFocus)
{
    int count = visible.size();
    fromFocus %= count;
    if (fromFocus < 0) {
        fromFocus += count;
    }
    return (selected + fromFocus) % count;
}

/**
 * A whole power of a whole number.
 * @param base   Number to raise.
 * @param power  0 or more.
 * @return The result.
 * @callers FillVisible()
 */
// FUNCTION: GC471 0x005a94c0
static int Power(int base, int power)
{
    int value = 1;
    for (int i = 0; i < power; i++) {
        value *= base;
    }
    return value;
}

/**
 * The song of a row.
 * @param fromFocus  Rows below the focus, negative above it.
 * @return The song, NULL for a folder.
 * @callers FillItems(), ShowFocus(), Decide(), DrawSelectMusic()
 */
// FUNCTION: GC471 0x005a9f00
static const SongData* SongAt(int fromFocus)
{
    if (visible.at(VisibleIndex(fromFocus))->song != NULL) {
        return visible.at(VisibleIndex(fromFocus))->song->song;
    }
    return NULL;
}

/**
 * The place of a row's song in the network's ranking.
 * @param fromFocus  Rows below the focus, negative above it.
 * @return 1 to 10, 0 for none and for a folder.
 * @callers FillItems(), ShowFocus()
 */
// FUNCTION: GC471 0x005a9f50
static int PlaceAt(int fromFocus)
{
    if (visible.at(VisibleIndex(fromFocus))->song != NULL) {
        return visible.at(VisibleIndex(fromFocus))->song->place;
    }
    return 0;
}

/**
 * Whether a row is a song in the recommended folder.
 * @param fromFocus  Rows below the focus, negative above it.
 * @return False also for a folder.
 * @callers Decide(), Handle()
 */
// FUNCTION: GC471 0x005a9fa0
static bool IsFirstAt(int fromFocus)
{
    return visible.at(VisibleIndex(fromFocus))->isFirst;
}

/**
 * Whether a row's song is new.
 * @param fromFocus  Rows below the focus, negative above it.
 * @return False also for a folder.
 * @callers FillItems(), ShowFocus()
 */
// FUNCTION: GC471 0x005a9fd0
static bool IsNewAt(int fromFocus)
{
    if (visible.at(VisibleIndex(fromFocus))->song != NULL) {
        return visible.at(VisibleIndex(fromFocus))->song->isNew;
    }
    return false;
}

/**
 * The difficulty of a row.
 * @param fromFocus  Rows below the focus, negative above it.
 * @return 0 to 3. Only says something in #SORT_LEVEL, otherwise 0.
 * @callers Decide(), ShowFocus()
 */
// FUNCTION: GC471 0x005aa020
static int DifficultyAt(int fromFocus)
{
    return visible.at(VisibleIndex(fromFocus))->difficulty;
}

/**
 * The id of a row.
 * @param fromFocus  Rows below the focus, negative above it.
 * @return Song id, or #FIRST_FOLDER and more for a folder.
 * @callers Nearly every function of the screen, in many places
 */
// FUNCTION: GC471 0x005aa050
static int IdAt(int fromFocus)
{
    return visible.at(VisibleIndex(fromFocus))->id;
}

/**
 * Puts the focus on a song or a folder.
 * @param id  Its id. -1 for the first row.
 * @return False when `visible` does not have it. The focus is on the first row then.
 * @effects Clears `keepSong` when the row is not there.
 * @callers SwitchFolder(), Handle(), Load()
 */
// FUNCTION: GC471 0x005a9820
static bool Select(int id)
{
    selected = -1;
    if (id == -1 || id == -1) {
    } else {
        std::vector<RowIt>::const_iterator it = visible.begin();
        while (it != visible.end()) {
            if ((*it)->id == id) {
                selected = std::distance((std::vector<RowIt>::const_iterator)visible.begin(), it);
                break;
            }
            ++it;
        }
    }
    if (selected == -1) {
        selected = 0;
        keepSong = false;
        return false;
    }
    return true;
}

/**
 * Finds the folder that holds a song.
 * @param list        The tab. It has to be the current one, because `sorting` is looked at too.
 * @param difficulty  Only for #SORT_LEVEL: the chart whose folder is wanted. Without it any folder with the song.
 * @param first       Only for #SORT_GENRE: true takes the recommended folder if the song is there.
 * @param id          Song id. A folder's id gives that folder, -1 the first folder.
 * @return Id of the folder. The first folder when the song is not there, -1 when the tab has no folder.
 * @effects Clears `keepSong` when nothing was found.
 * @callers SwitchFolder(), Handle(), Load()
 */
// FUNCTION: GC471 0x005a9900
static int FolderWith(const SongList& list, int difficulty, bool first, int id)
{
    int found = -1;
    RowIt it = list.begin();
    if (id == -1) {
        while (it != list.end()) {
            if (it->id >= FIRST_FOLDER) {
                found = it->id;
                break;
            }
            ++it;
        }
    } else if (id >= FIRST_FOLDER) {
        while (it != list.end()) {
            if (id == it->id) {
                found = it->id;
                break;
            }
            ++it;
        }
    } else {
        int folder = -1;
        while (it != list.end()) {
            if (it->id >= FIRST_FOLDER) {
                folder = it->id;
            } else if (id == it->id) {
                if (sorting == SORT_GENRE) {
                    if (first) {
                        if (it->isFirst) {
                            found = folder;
                            break;
                        } else if (!it->isFirst) {
                            found = folder;
                            break;
                        }
                    } else if (!first && !it->isFirst) {
                        found = folder;
                        break;
                    }
                } else if (sorting == SORT_LEVEL) {
                    found = folder;
                    if (difficulty == it->difficulty) {
                        break;
                    }
                } else {
                    found = folder;
                    break;
                }
            }
            ++it;
        }
    }
    if (found == -1) {
        it = list.begin();
        while (it != list.end()) {
            if (it->id >= FIRST_FOLDER) {
                found = it->id;
                break;
            }
            ++it;
        }
        keepSong = false;
    }
    return found;
}

/**
 * Lists the rows the player can reach, and repeats them until they fill the screen.
 * @param list      The tab.
 * @param open      Id of the open folder, whose songs are listed too. -1 for none.
 * @param[out] out  Emptied, then filled. Points into `list`.
 * @effects Sets `showScrollBar`: only a list that is not repeated has one.
 * @callers SwitchFolder(), Handle(), Load()
 * @quirk The original never returns from a tab without a folder. Ours gives an empty list.
 */
// FUNCTION: GC471 0x005aa1d0
static void FillVisible(const SongList& list, int open, std::vector<RowIt>* out)
{
    RowIt at;
    int count = 0;
    int doublings = 0;
    out->clear();
    if (open == -1) {
        at = list.begin();
        while (at != list.end()) {
            if (at->id >= FIRST_FOLDER) {
                count++;
            }
            ++at;
        }
        while (Power(2, doublings) * count < ITEM_COUNT) {
#ifdef PORT_FILES                  // the original never ends without a row
            if (count == 0) {
                break;
            }
#endif
            doublings++;
        }
        out->reserve(Power(2, doublings) * count);
        at = list.begin();
        while (at != list.end()) {
            if (at->id >= FIRST_FOLDER) {
                out->push_back(at);
            }
            ++at;
        }
    } else {
        at = list.begin();
        while (at != list.end()) {
            if (at->id == open) {
                count++;
                ++at;
                while (at != list.end()) {
                    if (at->id < FIRST_FOLDER) {
                        count++;
                    } else {
                        break;
                    }
                    ++at;
                }
                continue;
            } else if (at->id >= FIRST_FOLDER) {
                count++;
            }
            ++at;
        }
        while (Power(2, doublings) * count < ITEM_COUNT) {
#ifdef PORT_FILES
            if (count == 0) {
                break;
            }
#endif
            doublings++;
        }
        out->reserve(Power(2, doublings) * count);
        at = list.begin();
        while (at != list.end()) {
            if (at->id == open) {
                out->push_back(at);
                ++at;
                while (at != list.end()) {
                    if (at->id < FIRST_FOLDER) {
                        out->push_back(at);
                    } else {
                        break;
                    }
                    ++at;
                }
                continue;
            } else if (at->id >= FIRST_FOLDER) {
                out->push_back(at);
            }
            ++at;
        }
    }
    showScrollBar = doublings == 0 ? true : false;
    for (int i = 0; i < doublings; i++) {
        out->insert(out->end(), out->begin(), out->end());
    }
}

/**
 * Whether this player may play a chart.
 * @param song        Song id.
 * @param difficulty  0 to 3.
 * @return True when its level is within the player's limit, and for Extra when it is open too.
 * @callers ShowOther(), SendDecision(), SendWish(), ShowFocus()
 */
// FUNCTION: GC471 0x005a9e40
static bool CanPlay(int song, int difficulty)
{
    bool can = false;
#ifdef PC_EDITION
    if (pc::isOwn(song)) {             // the levels that the player has earned are about the songs of the arcade
        return difficulty >= 0 && difficulty <= 3 && Avatars()->Song(song)->level[difficulty] > 0;
    }
#endif
    if (difficulty >= 0 && difficulty <= 2) {
        if (Avatars()->Song(song)->level[difficulty] <= CurrentSession()->LevelLimit()) {
            can = true;
        }
    } else if (difficulty == 3) {
        if (CurrentSession()->ExtraState(song) == 2) {
            if (Avatars()->Song(song)->level[difficulty] <= CurrentSession()->LevelLimit()) {
                can = true;
            }
        }
    }
    return can;
}

/**
 * Explains why a chart cannot be played. Call it only for a chart that CanPlay() refuses.
 *
 * The labels: `jf_lock_nesica` needs a card, `jf_lock_diff` is above the player's level, `jf_lock_ex1` is an Extra
 * chart that is not open, `jf_lock_ex2` is that and above the level.
 * @param song        Song id.
 * @param difficulty  0 to 3.
 * @param[out] label  Label for the clip of the lock.
 * @param labelSize   Room in `label`, in bytes.
 * @param[out] text   The level that has to be mastered first, one below the chart's. Empty for other reasons.
 * @param textSize    Room in `text`, in bytes.
 * @callers ShowOther(), ShowFocus()
 */
// FUNCTION: GC471 0x005a9b30
static void DescribeLock(int song, int difficulty, char* label, int labelSize, char* text, int textSize)
{
    char forms[4][32] = { "jf_lock_ex1", "jf_lock_ex2", "jf_lock_diff", "jf_lock_nesica" };
    if (!CurrentSession()->SignedIn()) {
        _snprintf_s(label, labelSize, _TRUNCATE, forms[3]);
        _snprintf_s(text, textSize, _TRUNCATE, "");
        return;
    }
    if (difficulty >= 0 && difficulty <= 2) {
        if (CurrentSession()->LevelLimit() < Avatars()->Song(song)->level[difficulty]) {
            _snprintf_s(label, labelSize, _TRUNCATE, forms[2]);
            _snprintf_s(text, textSize, _TRUNCATE, "%d", Avatars()->Song(song)->level[difficulty] - 1);
        }
    } else if (difficulty == 3) {
        if (CurrentSession()->ExtraState(song) == 2) {
            if (CurrentSession()->LevelLimit() < Avatars()->Song(song)->level[difficulty]) {
                _snprintf_s(label, labelSize, _TRUNCATE, forms[2]);
                _snprintf_s(text, textSize, _TRUNCATE, "%d", Avatars()->Song(song)->level[difficulty] - 1);
            }
        } else if (CurrentSession()->ExtraState(song) == 1) {
            if (CurrentSession()->LevelLimit() < Avatars()->Song(song)->level[difficulty]) {
                _snprintf_s(label, labelSize, _TRUNCATE, forms[1]);
                _snprintf_s(text, textSize, _TRUNCATE, "%d", Avatars()->Song(song)->level[difficulty] - 1);
            } else {
                _snprintf_s(label, labelSize, _TRUNCATE, forms[0]);
                _snprintf_s(text, textSize, _TRUNCATE, "");
            }
        }
    }
}

/** Asks whether this is any game but an event played alone. Used by HasAllSongs(). */
// FUNCTION: GC471 0x005abdf0
static int IsNotEventAlone(CSeq_Base* script)
{
    return Options()->controllers != KIND_EVENT_ALONE;
}

/** Asks whether this is any game but an event against others. */
// FUNCTION: GC471 0x005abe10
static int IsNotEvent(CSeq_Base* script)
{
    return Options()->controllers != KIND_EVENT;
}

/** Asks whether this is any game but one of linked cabinets. */
// FUNCTION: GC471 0x005abe30
static int IsNotLinked(CSeq_Base* script)
{
    return Options()->controllers != KIND_LINKED;
}

/** Asks whether the whole song list is offered. Only events have their own list. Many functions here ask it. */
// FUNCTION: GC471 0x005ace00
static int HasAllSongs(CSeq_Base* script)
{
    return IsNotEvent(script) && IsNotEventAlone(script);
}

/** Asks whether the player decides alone. Yes also for an event played alone. */
// FUNCTION: GC471 0x005ace40
static int HasNoHost(CSeq_Base* script)
{
    return IsNotLinked(script) && IsNotEvent(script);
}

/**
 * Plays the preview of a song, or the menu tune for a folder.
 * @param song   Song id. A folder's id and -1 mean the menu tune.
 * @param again  True starts it over even if it is playing already.
 * @callers Handle(), Browse(), SwitchFolder(), Decide(), LoadChosen(), Load()
 */
// FUNCTION: GC471 0x005a9670
static void PlayPreview(int song, bool again)
{
    int wanted = song;
    if (song >= FIRST_FOLDER || song == -1 || song == -1) {
        wanted = FIRST_FOLDER;
    }
    StageBgmTask()->Request(wanted, again, false, true);
}

/** Fades the preview out within a second. Used by Browse() while the list runs fast. */
// FUNCTION: GC471 0x005acde0
static void StopPreview()
{
    StageBgmTask()->Stop();
}

/**
 * Shows the arrows beside the tabs, where there is another tab.
 * @param movie  The screen's movie.
 * @callers Handle(), Load()
 */
// FUNCTION: GC471 0x005a95a0
static void ShowTabArrows(MovieRef movie)
{
    if (LastTab() == -1) {
        movie.Get()->GotoAt("imc_sort/imc_sort_tri_set_left", "jf_sort_tri_off");
    } else {
        movie.Get()->GotoAt("imc_sort/imc_sort_tri_set_left", "jf_sort_tri_on");
    }
    if (NextTab() == -1) {
        movie.Get()->GotoAt("imc_sort/imc_sort_tri_set_right", "jf_sort_tri_off");
    } else {
        movie.Get()->GotoAt("imc_sort/imc_sort_tri_set_right", "jf_sort_tri_on");
    }
}

/**
 * Shows and moves the scroll bar. It travels 370 pixels from the first row to the last.
 * @param movie  The screen's movie.
 * @callers SwitchFolder(), Handle(), Load()
 */
// FUNCTION: GC471 0x005a96c0
static void ShowScrollBar(MovieRef movie)
{
    ShownClip* clip = ((ShownMovie*)movie.Get())->Find("imc_scroll");
    if (clip != NULL) {
        if (!showScrollBar) {
            clip->SetVisible(false);
        } else {
            clip->SetVisible(true);
        }
    }
    clip = ((ShownMovie*)movie.Get())->Find("imc_scroll/imc_scroll_bar");
    if (clip != NULL) {
        float y = (float)selected / (visible.size() - 1.0f) * 370.0f;
        ClipMatrix place = MoveMatrix(0.0f, y, 0.0f);
        clip->SetMatrix(place);
    }
}

/** Gives every line of the list the row that belongs there. Called when the focus, the folder or the tab changes. */
// FUNCTION: GC471 0x005acbe0
static void FillItems()
{
    for (int i = 0; i < ITEM_COUNT; i++) {
        if (IdAt(kItemRows[i]) >= FIRST_FOLDER) {
            items[i]->Set(false, false, 0, false, false, false, 0, 0, 0, 0, 0);
        } else {
            CNesysCommTask* sessionData = CurrentSession();
            int id = IdAt(kItemRows[i]);
            const SongData* song = SongAt(kItemRows[i]);
            int extra = sessionData->ExtraState(id);
            bool specialNo = sorting == SORT_GENRE && ((const SongLevels*)song)->HasLevel(extra != 0, 15) && !Exp()->noRecommendIcon;
            bool firstNo = sorting == SORT_GENRE && song->firstInGenre != 0 && !Exp()->noRecommendIcon;
            bool keysInfo = sessionData->SignedIn() && sessionData->KeysFor(id) > 0 && Rule()->alternate == 0;
            items[i]->Set(true, IsNewAt(kItemRows[i]), PlaceAt(kItemRows[i]), specialNo, firstNo, keysInfo, extra, sessionData->Badge(id, 0),
                          sessionData->Badge(id, 1), sessionData->Badge(id, 2), sessionData->Badge(id, 3));
#ifdef PC_EDITION
            items[i]->SetFavorite(song->kind != KIND_RANDOM && pc::isFavorite(id));
#endif
        }
    }
}

/**
 * Shows the best a player has done in a chart: PERFECT, full chain, no MISS, cleared, failed or not played.
 * @param session     The player's records.
 * @param movie       The screen's movie, a MovieRef.
 * @param clip        Path of the clip for it.
 * @param song        Song id.
 * @param difficulty  0 to 3.
 */
#define SHOW_MARK(session, movie, clip, song, difficulty) \
    if (session->PerfectCount(song, difficulty) > 0) { \
        movie.Get()->GotoAt(clip, "jf_mk_perfect"); \
    } else if (session->FullChainCount(song, difficulty) > 0) { \
        movie.Get()->GotoAt(clip, "jf_mk_full"); \
    } else if (session->NoMissCount(song, difficulty) > 0) { \
        movie.Get()->GotoAt(clip, "jf_mk_nomiss"); \
    } else if (session->ClearCount(song, difficulty) > 0) { \
        movie.Get()->GotoAt(clip, "jf_mk_clear"); \
    } else if (session->PlayCount(song, difficulty) > 0) { \
        movie.Get()->GotoAt(clip, "jf_mk_fail"); \
    } else { \
        movie.Get()->GotoAt(clip, "jf_mk_xxx"); \
    }
/**
 * Shows the level of a chart. Levels above 15 are shown as 15.
 * @param movie       The screen's movie, a MovieRef.
 * @param field       Path of the text field.
 * @param text        Room for 64 characters.
 * @param song        A SongData.
 * @param difficulty  0 to 3.
 */
#define SHOW_LEVEL(movie, field, text, song, difficulty) \
    _snprintf_s(text, 64, _TRUNCATE, "%d", min(song->level[difficulty], 15)); \
    movie.Get()->SetText(field, text);
/**
 * Shows the best score of a chart, `-----` when it was never played.
 * @param session     The player's records.
 * @param movie       The screen's movie, a MovieRef.
 * @param field       Path of the text field.
 * @param text        Room for 64 characters.
 * @param song        Song id.
 * @param difficulty  0 to 3.
 */
#define SHOW_SCORE(session, movie, field, text, song, difficulty) \
    if (session->PlayCount(song, difficulty) > 0) { \
        FormatNumber(text, session->BestScore(song, difficulty), true, 0); \
    } else { \
        _snprintf_s(text, 64, _TRUNCATE, "-----"); \
    } \
    movie.Get()->SetText(field, text);

/**
 * Fills the big panel of the focused row: levels, scores, marks, locks and tempo of a song, or a folder's jacket.
 *
 * In #SORT_LEVEL the other difficulties are dimmed. A row that stands for a draw shows nothing about its charts.
 * @param movie  The screen's movie.
 * @callers SwitchFolder(), Handle(), Load()
 */
// FUNCTION: GC471 0x005ad440
static void ShowFocus(MovieRef movie)
{
    char myText[64] = "";
    bool lockedId;
    char labelNo[32];
    const SongData* curSong = SongAt(0);
    CNesysCommTask* sessionData = CurrentSession();
    int id = IdAt(0);
    if (Options()->online) {
        movie.Get()->Goto("jf_fd_jacket_on");
        _snprintf_s(myText, 64, _TRUNCATE, "imc_focus/imc_fd_jacket_anim/imc_fd_jacket_%s", "on");
    } else {
        movie.Get()->Goto("jf_fd_jacket_off");
        _snprintf_s(myText, 64, _TRUNCATE, "imc_focus/imc_fd_jacket_anim/imc_fd_jacket_%s", "off");
    }
    if (id >= FIRST_FOLDER) {
        if (id == openFolder) {
            movie.Get()->Goto("jf_focus_fd_move");
        } else {
            movie.Get()->Goto("tg_focus_fd_in");
        }
        if (HasAllSongs(0) && sorting == SORT_GENRE && id != openFolder && !Exp()->noFolderJacket) {
            char jacket[64] = "";
            switch (id - FIRST_FOLDER) {
            case 0: _snprintf_s(jacket, 64, _TRUNCATE, "%s", "jf_jacket_first"); break;
            case 1: _snprintf_s(jacket, 64, _TRUNCATE, "%s", "jf_jacket_anipop"); break;
            case 2: _snprintf_s(jacket, 64, _TRUNCATE, "%s", "jf_jacket_vocaloid"); break;
            case 3: _snprintf_s(jacket, 64, _TRUNCATE, "%s", "jf_jacket_toho"); break;
            case 4: _snprintf_s(jacket, 64, _TRUNCATE, "%s", "jf_jacket_gamemusic"); break;
            case 5: _snprintf_s(jacket, 64, _TRUNCATE, "%s", "jf_jacket_game"); break;
            case 6: _snprintf_s(jacket, 64, _TRUNCATE, "%s", "jf_jacket_variety"); break;
            case 7: _snprintf_s(jacket, 64, _TRUNCATE, "%s", "jf_jacket_original"); break;
#ifdef PC_EDITION
            case pc::kOwnFolder: _snprintf_s(jacket, 64, _TRUNCATE, "%s", "jf_jacket_pc_own"); break;
#endif
            default: _snprintf_s(jacket, 64, _TRUNCATE, "%s", "jf_jacket_xxx"); break;
            }
            movie.Get()->GotoAt(myText, jacket);
        } else {
            movie.Get()->GotoAt(myText, "jf_jacket_xxx");
        }
        movie.Get()->Goto("jf_diff_exoff");
        movie.Get()->Goto("jf_simple_xx");
        movie.Get()->Goto("jf_normal_xx");
        movie.Get()->Goto("jf_hard_xx");
        movie.Get()->Goto("jf_extra_xx");
        _snprintf_s(myText, 64, _TRUNCATE, "");
        movie.Get()->SetText("imc_focus/imc_focus_bpm_text/txt_focus_bpm", myText);
        movie.Get()->Goto("jf_tag_new_off");
        movie.Get()->Goto("jf_tag_noxx");
#ifdef PC_EDITION
        movie.Get()->GotoAt("imc_focus/imc_pc_favorite", "jf_pc_favorite_off");
#endif
        movie.Get()->Goto("jf_tag_ex_off");
        movie.Get()->Goto("jf_total_off");
        movie.Get()->Goto("jf_keystar_off");
        return;
    } else {
        movie.Get()->Goto("jf_focus_mc");
        movie.Get()->GotoAt(myText, "jf_jacket_xxx");
    }
    int extra = sessionData->ExtraState(id);
    if (extra != 0) {
        movie.Get()->Goto("jf_diff_exon");
    } else {
        movie.Get()->Goto("jf_diff_exoff");
    }
    bool hidden = curSong->kind == KIND_RANDOM;           // a draw says nothing about its song
    bool keys = sessionData->SignedIn() && sessionData->KeysFor(id) > 0 && Rule()->alternate == 0;
    bool earlyId = sessionData->IsMusicEarly(id);
    for (int i = 0; i < 4; i++) {
        lockedId = false;
        memset(labelNo, 0, sizeof(labelNo));
        if (hidden || (i == 3 && extra == 0)) {
            _snprintf_s(labelNo, 32, _TRUNCATE, "jf_%s_xx", kDifficulties[i]);
        } else if (sorting != SORT_LEVEL) {
            if (!CanPlay(id, i)) {
                lockedId = true;
                _snprintf_s(labelNo, 32, _TRUNCATE, "jf_%s_not", kDifficulties[i]);
            } else {
                _snprintf_s(labelNo, 32, _TRUNCATE, "jf_%s_on", kDifficulties[i]);
            }
        } else if (DifficultyAt(0) != i) {
            if (!CanPlay(id, i)) {
                lockedId = true;
                _snprintf_s(labelNo, 32, _TRUNCATE, "jf_%s_not_off", kDifficulties[i]);
            } else {
                _snprintf_s(labelNo, 32, _TRUNCATE, "jf_%s_off", kDifficulties[i]);
            }
        } else {
            if (!CanPlay(id, i)) {
                lockedId = true;
                _snprintf_s(labelNo, 32, _TRUNCATE, "jf_%s_not", kDifficulties[i]);
            } else {
                _snprintf_s(labelNo, 32, _TRUNCATE, "jf_%s_on", kDifficulties[i]);
            }
        }
        movie.Get()->Goto(labelNo);
        if (lockedId) {
            char lockLabel[32];
            memset(lockLabel, 0, sizeof(lockLabel));
            char myLockText[32];
            memset(myLockText, 0, sizeof(myLockText));
            DescribeLock(id, i, lockLabel, 32, myLockText, 32);
            char path[128];
            memset(path, 0, sizeof(path));
            _snprintf_s(path, 128, _TRUNCATE, "imc_focus/imc_diff/imc_n_%s/imc_lock/imc_lock_text/txt_lock", kShortDifficulties[i]);
            movie.Get()->SetText(path, myLockText);
            memset(path, 0, sizeof(path));
            _snprintf_s(path, 128, _TRUNCATE, "imc_focus/imc_diff/imc_n_%s/imc_lock", kShortDifficulties[i]);
            movie.Get()->GotoAt(path, lockLabel);
        }
    }
    if (!hidden) {
        _snprintf_s(myText, 64, _TRUNCATE, "BPM %s", curSong->tempo);
    } else {
        _snprintf_s(myText, 64, _TRUNCATE, "");
    }
    movie.Get()->SetText("imc_focus/imc_focus_bpm_text/txt_focus_bpm", myText);
    if (!hidden && IsNewAt(0)) {
        movie.Get()->Goto("jf_tag_new_on");
    } else {
        movie.Get()->Goto("jf_tag_new_off");
    }
    if (!hidden) {
        movie.Get()->Goto(kPlaceTags[PlaceAt(0)]);
    } else {
        movie.Get()->Goto("jf_tag_noxx");
    }
#ifdef PC_EDITION
    movie.Get()->GotoAt("imc_focus/imc_pc_favorite", !hidden && pc::isFavorite(id) ? "jf_pc_favorite_on" : "jf_pc_favorite_off");
#endif
    if (!hidden && keys) {
        movie.Get()->Goto("jf_keystar_on");
    } else {
        movie.Get()->Goto("jf_keystar_off");
    }
    if (extra != 0) {
        movie.Get()->Goto("jf_tag_ex_on");
    } else {
        movie.Get()->Goto("jf_tag_ex_off");
    }
    if (!hidden && earlyId) {
        movie.Get()->Goto("jf_total_on");
    } else {
        movie.Get()->Goto("jf_total_off");
    }
    SHOW_LEVEL(movie, "imc_focus/imc_diff/imc_n_smpl/imc_number_text/txt_number", myText, curSong, 0)
    SHOW_LEVEL(movie, "imc_focus/imc_diff/imc_n_nrml/imc_number_text/txt_number", myText, curSong, 1)
    SHOW_LEVEL(movie, "imc_focus/imc_diff/imc_n_hard/imc_number_text/txt_number", myText, curSong, 2)
    if (extra == 2) {
        SHOW_LEVEL(movie, "imc_focus/imc_diff/imc_n_extra/imc_number_text/txt_number", myText, curSong, 3)
    }
    SHOW_MARK(sessionData, movie, "imc_focus/imc_diff/imc_n_smpl/imc_mk", id, 0)
    SHOW_MARK(sessionData, movie, "imc_focus/imc_diff/imc_n_nrml/imc_mk", id, 1)
    SHOW_MARK(sessionData, movie, "imc_focus/imc_diff/imc_n_hard/imc_mk", id, 2)
    if (extra == 2) {
        SHOW_MARK(sessionData, movie, "imc_focus/imc_diff/imc_n_extra/imc_mk", id, 3)
    }
    movie.Get()->GotoAt("imc_focus/imc_diff/imc_n_smpl/imc_rs", kBadges[sessionData->Badge(id, 0)]);
    movie.Get()->GotoAt("imc_focus/imc_diff/imc_n_nrml/imc_rs", kBadges[sessionData->Badge(id, 1)]);
    movie.Get()->GotoAt("imc_focus/imc_diff/imc_n_hard/imc_rs", kBadges[sessionData->Badge(id, 2)]);
    if (extra == 2) {
        movie.Get()->GotoAt("imc_focus/imc_diff/imc_n_extra/imc_rs", kBadges[sessionData->Badge(id, 3)]);
    }
    SHOW_SCORE(sessionData, movie, "imc_focus/imc_diff/imc_n_smpl/imc_score_text/txt_score", myText, id, 0)
    SHOW_SCORE(sessionData, movie, "imc_focus/imc_diff/imc_n_nrml/imc_score_text/txt_score", myText, id, 1)
    SHOW_SCORE(sessionData, movie, "imc_focus/imc_diff/imc_n_hard/imc_score_text/txt_score", myText, id, 2)
    if (extra == 2) {
        SHOW_SCORE(sessionData, movie, "imc_focus/imc_diff/imc_n_extra/imc_score_text/txt_score", myText, id, 3)
    }
}

#ifdef PC_EDITION
/** Asks whether a stick changes the tab. A single stick waits a moment for the other one, see `port/pc/sticks.hpp`. */
#define TAB_HELD(button) pc::tabStick(button)
/** The favorites have changed while their tab was open. It keeps its rows until the player leaves it. */
static bool favoritesChanged;

/**
 * Fills the tab of favorites again, and shows or hides it.
 *
 * Not while it is open: `visible` points at its rows.
 * @param movie  The screen's movie.
 * @callers ToggleFavorite(), Handle()
 */
static void RefreshFavorites(MovieRef movie)
{
    favoritesChanged = false;
    for (int i = 0; i < (int)songRows.size(); i++) {
        songRows.at(i).isMarked = pc::isFavorite(songRows.at(i).song->id);
    }
    hasTab[SORT_MARKED] = HasMarkedSongs(CurrentSession());
    lists[SORT_MARKED].clear();
    if (hasTab[SORT_MARKED]) {
        BuildList(songRows, &lists[SORT_MARKED], false, SORT_MARKED, Exp()->noRecommendFolder != 0);
    }
    movie.Get()->Goto(hasTab[SORT_MARKED] ? "jf_sort7_on" : "jf_sort7_off");
    ShowTabArrows(movie);
}

/**
 * Makes the focused song a favorite or takes that back. Not for folders and for songs that stand for a draw.
 * @param script  The screen's script.
 * @callers Browse()
 */
static void ToggleFavorite(CSeq_Base* script)
{
    if (IdAt(0) >= FIRST_FOLDER || SongAt(0)->kind == KIND_RANDOM || !HasAllSongs(script)) {
        return;
    }
    bool on = pc::toggleFavorite(IdAt(0));
    GuideVoice()->Start(SOUND_EFFECT, on ? "SE_VS_STAR" : "SE_CANCEL", false, 0, 0, NULL);
    ShowFocus(script->Movie());
    FillItems();
    if (sorting == SORT_MARKED) {
        favoritesChanged = true;
    } else {
        RefreshFavorites(script->Movie());
    }
}

/**
 * Goes to a song that the player has found, see `port/pc/finder.hpp`: opens its folder and puts the focus on it.
 *
 * Stays in the tab if the song is there, otherwise changes to the one by genre. The rest is as in Handle().
 * @param script  The screen's script.
 * @param song    Song id.
 * @callers Browse()
 */
static void GoToSong(CSeq_Base* script, int song)
{
    bool here = false;
    if (sorting != SORT_RANDOM) {
        for (RowIt it = lists[sorting].begin(); it != lists[sorting].end(); ++it) {
            here = here || it->id == song;
        }
    }
    if (!here) {
        sorting = SORT_GENRE;
        sortTime = 0.0f;
        char label[64] = "";
        _snprintf_s(label, 64, _TRUNCATE, "jf_sort%c", kSortLetters[sorting]);
        script->Movie()->Goto(label);
        ShowTabArrows(script->Movie());
    }
    keepSong = false;
    inFirstFolder = false;
    openFolder = FolderWith(lists[sorting], Options()->difficulty, false, song);
    FillVisible(lists[sorting], openFolder, &visible);
    Select(song);
    PlayPreview(song, false);
    ShowFocus(script->Movie());
    FillItems();
    for (int i = 0; i < ITEM_COUNT; i++) {
        items[i]->Show(true);
    }
    ShowScrollBar(script->Movie());
    if (favoritesChanged && sorting != SORT_MARKED) {
        RefreshFavorites(script->Movie());
    }
}
#else
/** Asks whether a stick changes the tab. */
#define TAB_HELD(button) Inputs()->IsAnyDown(button, -1)
#endif

/**
 * Reacts to a button while the list stands still: moves the focus or changes the tab.
 *
 * The new row or tab counts at once. `moving` and `moveTime` only make it slide there. After a change of tab the focus
 * stays on the same song if the new tab has it, otherwise all folders are closed.
 * @param script  The screen's script.
 * @param button  -1 asks the boosters. #EITHER_UP and the others act as that button, without the sound of a move.
 * @return True for the decision button, with which nothing is done here.
 * @effects Clears `keepSong`, changes the preview, the movie and the lines, plays a sound.
 * @callers Browse()
 */
// FUNCTION: GC471 0x005ae770
static bool Handle(CSeq_Base* script, int button)
{
    if ((button == -1 && Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) || button == EITHER_BUTTON) {
        return true;
    } else if ((repeat.Ready() && button == -1 && Inputs()->IsAnyDown(EITHER_UP, -1)) || button == EITHER_UP) {
        moving = MOVE_UP;
        moveTime = kMoveTimes[moving];
        repeat.Start();
    } else if ((repeat.Ready() && button == -1 && Inputs()->IsAnyDown(EITHER_DOWN, -1)) || button == EITHER_DOWN) {
        moving = MOVE_DOWN;
        moveTime = kMoveTimes[moving];
        repeat.Start();
    } else if ((button == -1 && TAB_HELD(EITHER_LEFT)) || button == EITHER_LEFT) {
        moving = MOVE_TAB_LEFT;
        moveTime = kMoveTimes[moving];
    } else if ((button == -1 && TAB_HELD(EITHER_RIGHT)) || button == EITHER_RIGHT) {
        moving = MOVE_TAB_RIGHT;
        moveTime = kMoveTimes[moving];
    } else {
        return false;
    }
    keepSong = false;
    if (moving == MOVE_UP || moving == MOVE_DOWN) {
        if (fast) {
            fastMoves++;
        }
        if (moving == MOVE_UP) {
            selected = (selected + visible.size() - 1) % visible.size();
        } else {
            selected = (selected + 1) % visible.size();
        }
        PlayPreview(IdAt(0), false);
        ShowFocus(script->Movie());
        FillItems();
        for (int i = 0; i < ITEM_COUNT; i++) {
            items[i]->Show(true);
        }
        ShowScrollBar(script->Movie());
        if (button == -1) {
            GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
        }
    } else if (moving == MOVE_TAB_LEFT || moving == MOVE_TAB_RIGHT) {
        int tab;
        if (moving == MOVE_TAB_LEFT) {
            tab = LastTab();
        } else {
            tab = NextTab();
        }
        if (tab == -1) {
            moving = MOVE_NONE;
            moveTime = 0.0f;
        } else {
            bool unused = false;
            bool drop = false;     // the song is not in the new tab
            if (sorting == SORT_GENRE) {
                inFirstFolder = IsFirstAt(0);
            }
            int id = IdAt(0);
            if (sorting == SORT_RANDOM) {
                drop = true;
            }
            sorting = tab;
            sortTime = 0.0f;
            if (sorting == SORT_RANDOM) {
                drop = true;
            } else if ((sorting == SORT_PUSHED || sorting == SORT_NEW || sorting == SORT_MARKED) && id < FIRST_FOLDER) {
                RowIt it;
                bool foundId = false;
                it = lists[sorting].begin();
                while (it != lists[sorting].end()) {
                    if (id == it->id) {
                        foundId = true;
                        break;
                    }
                    ++it;
                }
                if (!foundId) {
                    drop = true;
                }
            }
            if (id >= FIRST_FOLDER || drop) {
                id = -1;
            }
            char label[64] = "";
            _snprintf_s(label, 64, _TRUNCATE, "jf_sort%c", kSortLetters[sorting]);
            script->Movie()->Goto(label);
            ShowTabArrows(script->Movie());
            if (id == -1) {
                openFolder = -1;
            } else {
                openFolder = FolderWith(lists[sorting], Options()->difficulty, sorting != SORT_GENRE ? false : inFirstFolder, id);
            }
            FillVisible(lists[sorting], openFolder, &visible);
            Select(id);
            PlayPreview(id, false);
            if (sorting == SORT_GENRE) {
                inFirstFolder = IsFirstAt(0);
            }
            ShowFocus(script->Movie());
            FillItems();
            for (int i = 0; i < ITEM_COUNT; i++) {
                items[i]->Show(true);
            }
            ShowScrollBar(script->Movie());
            GuideVoice()->Start(SOUND_EFFECT, "SE_TAB", false, 0, 0, NULL);
#ifdef PC_EDITION
            if (favoritesChanged && sorting != SORT_MARKED) {
                RefreshFavorites(script->Movie());
            }
#endif
        }
    }
    return false;
}

// ---- Loading ----

/**
 * Builds the rows and the tabs and opens the songs' pictures. Runs in a thread of its own, beside the game.
 * @param unused  Not used.
 * @return Never returns. The thread ends itself with exit code 1.
 */
// FUNCTION: GC471 0x005aed70
static unsigned __stdcall BuildLists(void* unused)
{
    CNesysCommTask* session = CurrentSession();
    BuildRows(&songRows, session, HasAllSongs(0) == 0);
    for (int i = 0; i < (int)songRows.size(); i++) {
        const SongData* song = songRows.at(i).song;
        pictures.at(song->id) = new CSelectMusicInformation;
        pictures.at(song->id)->Prepare(song);
    }
    for (int i = 0; i < SORT_COUNT; i++) {
        lists[i].clear();
        if (hasTab[i]) {
            BuildList(songRows, &lists[i], HasAllSongs(0) == 0, i, Exp()->noRecommendFolder);
        }
    }
    _endthreadex(1);
    return 0;
}

/** Runs BuildLists() in a thread of lowest priority. Load() asks it every frame until it is true, once. */
// FUNCTION: GC471 0x005af360
static bool ListsReady()
{
    bool ready = false;
    if (listThread == NULL) {
        listThread = (HANDLE)_beginthreadex(NULL, 0, BuildLists, NULL, CREATE_SUSPENDED, NULL);
        SetThreadPriority(listThread, THREAD_PRIORITY_LOWEST);
        ResumeThread(listThread);
    }
    DWORD codeNo = 0;
    if (GetExitCodeThread(listThread, &codeNo) && codeNo != STILL_ACTIVE) {
        CloseHandle(listThread);
        listThread = NULL;
        ready = true;
    }
    return ready;
}

/** Whether the marks on the jacket are loaded. Starts that at the first call. Asked by Load(). */
// FUNCTION: GC471 0x005aa550
static bool IconsReady()
{
    bool ready = true;
    if (icons == NULL) {
        char path[260] = "";
        if (Region() == 0) {
            _snprintf_s(path, 260, _TRUNCATE, "data/2d_boost/menu/%s", "musicselect_icon.dds");
        } else {
            _snprintf_s(path, 260, _TRUNCATE, "data/2d_boost/menu/%s", "musicselect_icon_eng.dds");
        }
        icons = new ListIcons;
        icons->Load(path);
    }
    ready = icons->Loaded();
    return ready;
}

/** Whether the sign for a change of tab is loaded. Starts that at the first call. Asked by Load(). */
// FUNCTION: GC471 0x005aa690
static bool SortAnimReady()
{
    bool ready = true;
    if (sortAnim == NULL) {
        sortAnim = new CSelectMusicSortAnim;
        sortAnim->Load();
    }
    ready = sortAnim->Loaded();
    return ready;
}

/** Whether the folder names of all tabs are loaded. Starts what is missing, also for tabs that are not shown. */
// FUNCTION: GC471 0x005aa740
static bool BookmarksReady()
{
    bool ready = true;
#ifdef PC_EDITION
    for (int i = 0; i < SORT_COUNT + (pc::hasOwnSongs() ? 1 : 0); i++) { // the last one is the folder with custom songs
#else
    for (int i = 0; i < SORT_COUNT; i++) {
#endif
        if (bookmarks.at(i) != NULL) {
            if (bookmarks.at(i)->Loaded()) {
            } else {
                ready = false;
                break;
            }
        } else {
            bookmarks.at(i) = new CSelectMusicBookmark;
            bookmarks.at(i)->Load(i);
            ready = false;
        }
    }
    return ready;
}

// ---- The script's functions ----

/**
 * Loads the screen in steps, one or more frames each, and ends when it can be shown.
 *
 * It takes tab, song and difficulty of the last song or, for the first song of a game, of the player's last visit. All
 * folders are closed at first and the focus is on the one with that song. An event only has the tab by genre.
 */
// FUNCTION: GC471 0x005af3f0
static int Load(CSeq_Base* script)
{
    if (loadStep == 0) {
        Common2D()->ShowNowLoading();
        loadStep++;
    } else if (loadStep == 1) {
        keepSong = true;
        result = 0;
        listThread = NULL;
        pictures.resize(Avatars()->lastSong + 1, NULL);
#ifdef PC_EDITION
        bookmarks.resize(SORT_COUNT + 1, NULL);
#else
        bookmarks.resize(SORT_COUNT, NULL);
#endif
        CNesysCommTask* theSession = CurrentSession();
        SongPlace place = *theSession->LastPlace();
#ifdef PC_EDITION                  // the card only learns the place when a game is over
        pc::lastPlace(&place.folder, &place.song, &place.difficulty);
#endif
        if (HasAllSongs(script)) {
            if (Options()->stageId == -1 && place.song != 0xFFFF) {
                Options()->stageId = place.song;
            }
            if (Options()->unknownCCC == -1) {
                Options()->unknownCCC = place.folder;
            } else if (Options()->unknownCCC == SORT_RANDOM) {
                Options()->stageId = Options()->unknownCE8;
            }
            if (Options()->difficulty == -1) {
                Options()->difficulty = place.difficulty;
            }
            if (Options()->unknownCD4 == -1) {
                if (Options()->unknownCCC == SORT_GENRE && !Exp()->noRecommendFolder) {
                    Options()->unknownCD4 = theSession->LastSorting();
                } else {
                    Options()->unknownCD4 = 0;
                }
            }
        } else if (IsNotEvent(script)) {
            Options()->unknownCCC = SORT_GENRE;
            if (Options()->difficulty == -1) {
                Options()->difficulty = 0;
            }
            Options()->unknownCD4 = 0;
        } else {
            Options()->stageId = Options()->unknownCEC[Options()->localPlayer];
            Options()->unknownCCC = SORT_GENRE;
            if (Options()->difficulty == -1) {
                Options()->difficulty = 0;
            }
            Options()->unknownCD4 = 0;
        }
        if (HasAllSongs(script)) {
            for (int i = 0; i < SORT_COUNT; i++) {
                switch (i) {
                case SORT_NEW: hasTab[i] = HasNewSongs(theSession) ? 1 : 0; break;
                case SORT_PUSHED: hasTab[i] = HasPushedSongs(theSession) ? 1 : 0; break;
                case SORT_SCORE: hasTab[i] = theSession->SignedIn() ? 1 : 0; break;
                case SORT_MARKED: hasTab[i] = HasMarkedSongs(theSession) ? 1 : 0; break;
                case SORT_GENRE:
                case SORT_LEVEL:
                case SORT_TITLE:
                case SORT_RANDOM:
                    hasTab[i] = true;
                    break;
                }
            }
        } else {
            for (int i = 0; i < SORT_COUNT; i++) {
                if (i == SORT_GENRE) {
                    hasTab[i] = true;
                } else {
                    hasTab[i] = false;
                }
            }
        }
        if (HasAllSongs(script)) {
            sorting = Options()->unknownCCC;
            if (sorting == SORT_NEW && !HasNewSongs(theSession)) {
                sorting = SORT_GENRE;
            } else if (sorting == SORT_PUSHED && !HasPushedSongs(theSession)) {
                sorting = SORT_GENRE;
            } else if (sorting == SORT_MARKED && !HasMarkedSongs(theSession)) {
                sorting = SORT_GENRE;
            }
        } else {
            sorting = SORT_GENRE;
        }
        Options()->unknownCE4 = 0;
        inFirstFolder = Options()->unknownCD4 != 0 ? true : false;
        loadStep++;
    } else if (loadStep == 2) {
        if (ListsReady()) {
            loadStep++;
        }
    } else if (loadStep == 3) {
        if (BookmarksReady()) {
            loadStep++;
        }
    } else if (loadStep == 4) {
        if (SortAnimReady()) {
            loadStep++;
        }
    } else if (loadStep == 5) {
        if (IconsReady()) {
            loadStep++;
        }
    } else if (loadStep == 6) {
        loadStep++;
    } else if (loadStep == 7) {
        char textNo[64] = "";
        openFolder = -1;
        int folder = FolderWith(lists[sorting], Options()->difficulty, sorting != SORT_GENRE ? false : inFirstFolder, Options()->stageId);
        FillVisible(lists[sorting], openFolder, &visible);
        Select(folder);
        ShowFocus(script->Movie());
        for (int i = 0; i < ITEM_COUNT; i++) {
            items[i] = new CInstanceItem(i, script->Movie());
        }
        FillItems();
        for (int i = 0; i < ITEM_COUNT; i++) {
            items[i]->Update(i, moving, moveTime);
        }
        for (int i = 0; i < SORT_COUNT; i++) {
            _snprintf_s(textNo, 64, _TRUNCATE, "jf_sort%c_%s", kSortLetters[i], !hasTab[i] ? "off" : "on");
            script->Movie()->Goto(textNo);
        }
        script->Movie()->Goto("jf_sort_new_off");
        _snprintf_s(textNo, 64, _TRUNCATE, "jf_sort%c_ini", kSortLetters[sorting]);
        script->Movie()->Goto(textNo);
        ShowTabArrows(script->Movie());
        _snprintf_s(textNo, 64, _TRUNCATE, "%d", Options()->StageCount() - Options()->StagesLeft() + 1);
        script->Movie()->SetText("imc_tune/imc_tune_n_text/txt_tune_n", textNo);
        _snprintf_s(textNo, 64, _TRUNCATE, "%d", Options()->StageCount());
#ifdef PC_EDITION
        if (pc::freePlay()) {
            _snprintf_s(textNo, 64, _TRUNCATE, "-");
        }
        script->Movie()->GotoAt("imc_navi/imc_pc_hint", pc::listHint());
        favoritesChanged = false;
        if (HasAllSongs(script)) {
            std::vector<int> songs;
            for (int i = 0; i < (int)songRows.size(); i++) {
                songs.push_back(songRows.at(i).song->id);
            }
            pc::listOpened(songs);
        }
#endif
        script->Movie()->SetText("imc_tune/imc_tune_a_text/txt_tune_a", textNo);
        ShowScrollBar(script->Movie());
        result = LIST_NONE;
        PlayPreview(openFolder, false);
        Talker()->Open(false);
        Common3D()->Open(1);
        Common2D()->HideNowLoading();
        return 1;
    }
    return 0;
}

/** Shows the lines and pictures of the list. */
// FUNCTION: GC471 0x005a9560
static int ShowList(CSeq_Base* script)
{
    for (int i = 0; i < ITEM_COUNT; i++) {
        items[i]->Show(true);
    }
    showList = true;
    return 1;
}

/** Hides the lines and pictures of the list. */
// FUNCTION: GC471 0x005a9520
static int HideList(CSeq_Base* script)
{
    for (int i = 0; i < ITEM_COUNT; i++) {
        items[i]->Show(false);
    }
    showList = false;
    return 1;
}

/**
 * Starts the timer, shows the help for the boosters and lets the navigator speak.
 *
 * There are 90 seconds, or 30 in an event, and no limit while ScoreRule::alternate is set.
 */
// FUNCTION: GC471 0x005ad1e0
static int Greet(CSeq_Base* script)
{
    if (HasAllSongs(script)) {
        if (Rule()->alternate == 0) {
            timeLeft = 90.9f;
            Common2D()->time->Set((int)timeLeft, true, 10);
            SHOW_LIMIT(Common2D());
        }
        Common2D()->ShowControls(3, 3, 6, 11, false);
        if (SpeaksAbroad(Options()->navigatorId)) {
            VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 10, 4, 0, true, -1, NULL);
            if (sorting == SORT_GENRE) {
                VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 10, 5, 0, false, -1, NULL);
            }
            if (hasTab[SORT_NEW]) {
                VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 10, 1, 0, false, -1, NULL);
            }
        }
    } else {
        if (Rule()->alternate == 0) {
            timeLeft = 30.9f;
            Common2D()->time->Set((int)timeLeft, true, 10);
            SHOW_LIMIT(Common2D());
        }
        Common2D()->ShowControls(2, 3, 11, 0, false);
        if (SpeaksAbroad(Options()->navigatorId)) {
            VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 10, 4, 0, true, -1, NULL);
        }
    }
    if (!SpeaksAbroad(Options()->navigatorId)) {
        VoiceTask()->Say(VOICE_SYSTEM, Options()->navigatorId, 10, 0, 0, true, -1, NULL);
    }
    return 1;
}

/**
 * Runs the list for one frame. Goes on when a folder or a song has been picked, see #ListResult.
 *
 * When the time is up or another cabinet has decided, it goes to a song by itself: it opens the focused folder, or goes
 * down one row if that is open already. While both boosters are held the same way, the list runs four times as fast,
 * without preview and pictures. It stops for a moment after a few songs and at every folder.
 */
// FUNCTION: GC471 0x005aef00
static int Browse(CSeq_Base* script)
{
    Rule();
    result = LIST_NONE;
    repeat.Update(Inputs()->IsAnyDown(EITHER_UP, -1) || Inputs()->IsAnyDown(EITHER_DOWN, -1));
#ifdef PC_EDITION
    pc::readSticks();
    pc::listShows(sorting, IdAt(0), hasTab[SORT_MARKED] ? (int)lists[SORT_MARKED].size() : 0);
    if (moving == MOVE_NONE) {
        pc::listReady();
        if (pc::favoritesTouched()) {  // in the page that finds songs
            ShowFocus(script->Movie());
            FillItems();
            if (sorting == SORT_MARKED) {
                favoritesChanged = true;
            } else {
                RefreshFavorites(script->Movie());
            }
        }
        int found = pc::foundSong();
        if (found != -1) {
            GoToSong(script, found);
        } else if (keepSong && pc::opensLastFolder() && Options()->stageId != -1 && IdAt(0) >= FIRST_FOLDER) {
            result = LIST_OPEN;        // as if the player had opened the folder: the focus goes to the last song
            return 1;
        }
    }
    if (pc::favoriteSign() && moving == MOVE_NONE) {
        ToggleFavorite(script);
    }
    if (pc::courseBegins() || (pc::freePlay() && pc::watchForStop())) {
        result = LIST_DECIDED;         // for the script the same as a song, see Decide()
        return 1;
    }
    if (!pc::freePlay())               // that has no time limit
#endif
    if (Rule()->alternate == 0 && timeLeft > 0.0f) {
        timeLeft = max(timeLeft - LIMIT_SECONDS(), 0.0f);
        Common2D()->time->Set((int)timeLeft, true, 10);
    }
    bool hostDecided = !IsNotLinked(script) && LinkedGame()->DecidedSong() != -1;
    bool timeOut = timeLeft <= 0.0f && Rule()->alternate == 0;
    if (moving == MOVE_NONE) {
        fastMoves = 0;
        if (hostDecided) {
            if (IdAt(0) >= FIRST_FOLDER) {
                if (IdAt(0) == openFolder) {
                    Handle(script, EITHER_DOWN);
                } else {
                    result = LIST_OPEN;
                }
            } else {
                result = LIST_HOST_DECIDED;
            }
        } else if (timeOut) {
            if (IdAt(0) >= FIRST_FOLDER) {
                if (IdAt(0) == openFolder) {
                    Handle(script, EITHER_DOWN);
                } else {
                    result = LIST_OPEN;
                }
            } else {
                result = LIST_TIME_OUT;
            }
        } else if (Handle(script, -1)) {
            if (IdAt(0) >= FIRST_FOLDER) {
                if (IdAt(0) == openFolder) {
                    result = LIST_CLOSE;
                } else {
                    result = LIST_OPEN;
                }
            } else {
                result = LIST_DECIDED;
            }
        }
    }
    if (moving != MOVE_NONE) {
        float speed = 3.0f;
        if ((moving == MOVE_UP && Inputs()->IsAnyDown(BOTH_UP, -1)) || (moving == MOVE_DOWN && Inputs()->IsAnyDown(BOTH_DOWN, -1))) {
            fast = true;
            StopPreview();
        }
        if (fast) {
            speed = 12.0f;
        }
        moveTime = max(moveTime - AppTimer()->Seconds() * speed, 0.0f);
        if (moveTime <= 0.0f) {
            if (moving == MOVE_TAB_LEFT || moving == MOVE_TAB_RIGHT || hostDecided == true || timeOut == true || IdAt(0) >= FIRST_FOLDER
                || fastMoves >= 4 || !fast) {
                moving = MOVE_NONE;
                moveTime = 0.0f;
                if (result == LIST_NONE && fast) {
                    PlayPreview(IdAt(0), true);
                }
                fast = false;
                fastMoves = 0;
            } else if (moving == MOVE_UP) {
                Handle(script, EITHER_UP);
            } else {
                Handle(script, EITHER_DOWN);
            }
        }
    }
    for (int i = 0; i < ITEM_COUNT; i++) {
        items[i]->Update(i, moving, moveTime);
    }
    if (result != LIST_NONE) {
        return 1;
    }
    return 0;
}

/** Asks whether Browse() ended with a song. */
// FUNCTION: GC471 0x005a9310
static int IsSongPicked(CSeq_Base* script)
{
    if (result == LIST_TIME_OUT || result == LIST_DECIDED || result == LIST_HOST_DECIDED) {
        return 1;
    }
    return 0;
}

/** Plays the sound of a folder. */
// FUNCTION: GC471 0x005abdc0
static int PlayFolderSound(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "SE_TAB", false, 0, 0, NULL);
    return 1;
}

/** Asks whether Browse() ended with a folder to open. No means one to close. */
// FUNCTION: GC471 0x005a92f0
static int IsFolderOpened(CSeq_Base* script)
{
    if (result == LIST_OPEN) {
        return 1;
    }
    return 0;
}

/**
 * Asks whether the opened folder shall be shown the ordinary way. No means that the player has not moved yet.
 *
 * SwitchFolder() then puts the focus on the song of the last visit, and the movie has its own way to show that.
 */
// FUNCTION: GC471 0x005a92d0
static int IsNotFirstTime(CSeq_Base* script)
{
    if (!keepSong) {
        return 1;
    }
    return 0;
}

/** Opens or closes the focused folder. The focus stays on it, or goes to the song of the last visit. */
// FUNCTION: GC471 0x005ae620
static int SwitchFolder(CSeq_Base* script)
{
    int id = IdAt(0);
    if (result == LIST_CLOSE) {
        openFolder = -1;
    } else {
        openFolder = FolderWith(lists[sorting], Options()->difficulty, inFirstFolder, id);
    }
    FillVisible(lists[sorting], openFolder, &visible);
    if (keepSong) {
        id = Options()->stageId;
        keepSong = false;
    }
    if (Select(id)) {
        PlayPreview(id, false);
    } else {
        PlayPreview(-1, false);
    }
    ShowFocus(script->Movie());
    FillItems();
    for (int i = 0; i < ITEM_COUNT; i++) {
        items[i]->Show(true);
    }
    ShowScrollBar(script->Movie());
    return 1;
}

/**
 * Keeps the picked song in CGameData for the screens that follow, and starts the movie's part for the decision.
 *
 * A row that stands for a draw draws its song here. Only a draw and #SORT_LEVEL also set the difficulty.
 */
// FUNCTION: GC471 0x005ac9e0
static int Decide(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
    if (Rule()->alternate == 0) {
        Common2D()->time->Clear();
        Common2D()->time->Hide();
    }
    Common2D()->HideControls();
    VoiceTask()->Stop();
#ifdef PC_EDITION
    pc::listClosed();
    if (pc::freePlayStopped() || pc::courseBegins()) { // no song: the script goes on to the end of the screen
        deciding = false;
        return 1;
    }
#endif
    if (result != LIST_HOST_DECIDED) {
        deciding = true;
        script->Movie()->Goto("jf_decision");
    } else {
        deciding = false;
    }
    if (SongAt(0)->kind == KIND_RANDOM) {
        int difficulty = 0;
        std::vector<SongRow>::const_iterator it = DrawLot(songRows, IdAt(0), &difficulty);
        Options()->stageId = it->song->id;
        Options()->unknownCCC = sorting;
        Options()->difficulty = difficulty;
        Options()->unknownCD4 = 0;
        Options()->unknownCE8 = IdAt(0);
        PlayPreview(Options()->stageId, false);
    } else {
        Options()->stageId = IdAt(0);
        Options()->unknownCCC = sorting;
        if (sorting == SORT_LEVEL) {
            Options()->difficulty = DifficultyAt(0);
        }
        if (result == LIST_DECIDED && IsFirstAt(0)) {
            Options()->unknownCD4 = 1;
        } else {
            Options()->unknownCD4 = 0;
        }
    }
#ifdef PC_EDITION
    pc::rememberPlace(sorting, Options()->stageId, Options()->difficulty);
#endif
    return 1;
}

/** Waits until the movie has shown the decision. Does not wait if another cabinet decided. */
// FUNCTION: GC471 0x005a92b0
static int DecisionShown(CSeq_Base* script)
{
    return !deciding;
}

/** Event: sends the other cabinets this player's song and starts the display for the draw between them. */
// FUNCTION: GC471 0x005abc50
static int SendWish(CSeq_Base* script)
{
    int i;
    Options()->unknownCD4 = 0;
    for (i = 0; i < 4; i++) {
        Options()->unknownCEC[i] = -1;
    }
    int song = Options()->stageId;
    int charts = 0;
    for (int i = 0; i < 4; i++) {
        if (CanPlay(song, i)) {
            charts |= 1 << i;
        }
    }
    LinkedGame()->Wish(song, charts, -1);
    if (Options()->players > 1) {
        Options()->unknownCFC = Common2D()->roulette->Reset(LinkedGame()->Seed());
        Common2D()->roulette->Show();
    } else {
        Options()->unknownCEC[Options()->localPlayer] = Options()->stageId;
        Options()->unknownCFC = Options()->localPlayer;
    }
    return 1;
}

/**
 * Event: waits until every player's song is there, then starts the draw.
 *
 * The winner is known already, from the common start value. For a player who has left, the event's first song counts.
 * Without other players it does not wait.
 */
// FUNCTION: GC471 0x005acf50
static int WaitWishes(CSeq_Base* script)
{
    if (Options()->players > 1) {
        for (int i = 0; i < 4; i++) {
            int* wish = LinkedGame()->WishOf(i);
            if (*wish != -1) {
                Common2D()->roulette->SetJacket(i, (Texture*)pictures.at(*wish));
            }
        }
        if (Common2D()->roulette->Ready() && LinkedGame()->AllWished()) {
            for (int i = 0; i < 4; i++) {
                int* wish = LinkedGame()->WishOf(i);
                if (*wish != -1) {
                    Common2D()->roulette->SetJacket(i, (Texture*)pictures.at(*wish));
                    Options()->unknownCEC[i] = *wish;
                    if (i == Options()->unknownCFC) {
                        Options()->stageId = *wish;
                    }
                }
            }
            for (int i = 0; i < 4; i++) {
                if (LinkedGame()->StateOf(i) == 2) {
                    int song = FirstEventSong();
                    Common2D()->roulette->SetJacket(i, (Texture*)pictures.at(song));
                    Options()->unknownCEC[i] = song;
                    if (i == Options()->unknownCFC) {
                        Options()->stageId = song;
                    }
                }
            }
            Common2D()->roulette->Start();
            if (SpeaksAbroad(Options()->navigatorId)) {
                VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 18, 3, 0, true, -1, NULL);
            }
            return 1;
        }
    } else {
        return 1;
    }
    return 0;
}

/** Event: waits until the draw has been shown. Without other players it does not wait. */
// FUNCTION: GC471 0x005abbd0
static int WaitRoulette(CSeq_Base* script)
{
    if (Options()->players > 1) {
        if (Common2D()->roulette->Finished()) {
            Common2D()->roulette->Hide();
            return 1;
        }
    } else {
        return 1;
    }
    return 0;
}

/** Linked cabinets: tells the others which song this player has picked, and which charts he may play. */
// FUNCTION: GC471 0x005abb40
static int SendDecision(CSeq_Base* script)
{
    Options()->unknownCD4 = 0;
    int song = Options()->stageId;
    int charts = 0;
    for (int i = 0; i < 4; i++) {
        if (CanPlay(song, i)) {
            charts |= 1 << i;
        }
    }
    LinkedGame()->Decide(song, charts, -1);
    return 1;
}

/**
 * Linked cabinets: waits for the common decision and takes it over.
 *
 * CGameData::unknownCE4 gets the charts the deciding player may play. The song settings then open them for everybody.
 */
// FUNCTION: GC471 0x005abae0
static int TakeDecision(CSeq_Base* script)
{
    int song = LinkedGame()->DecidedSong();
    int charts = LinkedGame()->DecidedCharts();
    if (song != -1) {
        Options()->stageId = song;
        Options()->unknownCE4 = charts;
        return 1;
    }
    return 0;
}

/** Linked cabinets: waits for the common decision. TakeDecision() has already done that. */
// FUNCTION: GC471 0x005a9500
static int HasDecision(CSeq_Base* script)
{
    if (LinkedGame()->DecidedSong() != -1) {
        return 1;
    }
    return 0;
}

/** Waits until no picture is loading, drops them all, and starts loading the sheet of the decided song. */
// FUNCTION: GC471 0x005ab910
static int LoadChosen(CSeq_Base* script)
{
    for (int i = 0; i < (int)pictures.size(); i++) {
        while (pictures.at(i) != NULL && !pictures.at(i)->Idle()) {
            return 0;
        }
        if (pictures.at(i) != NULL) {
            delete pictures.at(i);
            pictures.at(i) = NULL;
        }
    }
    std::vector<CSelectMusicInformation*>().swap(pictures);
    Options()->unknownCD4 = 0;
    SongData* song = Avatars()->Song(Options()->stageId);
    chosenPicture = new CSelectMusicInformation;
    chosenPicture->Load(song);
    PlayPreview(Options()->stageId, false);
    return 1;
}

/**
 * Waits for the decided song's sheet, then fills the panel for it.
 *
 * A chart is open here if this player or the one who decided may play it.
 */
// FUNCTION: GC471 0x005aabc0
static int ShowOther(CSeq_Base* script)
{
    if (!chosenPicture->Loaded()) {
        return 0;
    }
    char myText[64] = "";
    bool lockedId;
    char clipId[128];
    char labelNo[32];
    int id = Options()->stageId;
    int chartsId = Options()->unknownCE4;
    SongData* curSong = Avatars()->Song(id);
    MovieRef movie(script->Movie());
    CNesysCommTask* sessionData = CurrentSession();
    int extra = sessionData->ExtraState(id);
    if (extra != 0) {
        movie.Get()->GotoAt("imc_other/imc_focus_o/imc_diff", "jf_diff_exon");
    } else {
        movie.Get()->GotoAt("imc_other/imc_focus_o/imc_diff", "jf_diff_exoff");
    }
    for (int i = 0; i < 4; i++) {
        lockedId = false;
        memset(clipId, 0, sizeof(clipId));
        memset(labelNo, 0, sizeof(labelNo));
        if (i == 3 && extra == 0) {
            _snprintf_s(labelNo, 32, _TRUNCATE, "jf_%s_xx", kDifficulties[i]);
        } else if (!CanPlay(id, i) && ((1 << i) & chartsId) == 0) {
            lockedId = true;
            _snprintf_s(labelNo, 32, _TRUNCATE, "jf_%s_not", kDifficulties[i]);
        } else {
            _snprintf_s(labelNo, 32, _TRUNCATE, "jf_%s_on", kDifficulties[i]);
        }
        _snprintf_s(clipId, 128, _TRUNCATE, "imc_other/imc_focus_o/imc_diff/imc_n_%s", kShortDifficulties[i]);
        movie.Get()->GotoAt(clipId, labelNo);
        if (lockedId) {
            char lockLabel[32];
            memset(lockLabel, 0, sizeof(lockLabel));
            char myLockText[32];
            memset(myLockText, 0, sizeof(myLockText));
            DescribeLock(id, i, lockLabel, 32, myLockText, 32);
            char path[128];
            memset(path, 0, sizeof(path));
            _snprintf_s(path, 128, _TRUNCATE, "imc_other/imc_focus_o/imc_diff/imc_n_%s/imc_lock/imc_lock_text/txt_lock", kShortDifficulties[i]);
            movie.Get()->SetText(path, myLockText);
            memset(path, 0, sizeof(path));
            _snprintf_s(path, 128, _TRUNCATE, "imc_other/imc_focus_o/imc_diff/imc_n_%s/imc_lock", kShortDifficulties[i]);
            movie.Get()->GotoAt(path, lockLabel);
        }
    }
    _snprintf_s(myText, 64, _TRUNCATE, "BPM %s", curSong->tempo);
    movie.Get()->SetText("imc_other/imc_focus_o/imc_focus_bpm_text/txt_focus_bpm", myText);
    SHOW_LEVEL(movie, "imc_other/imc_focus_o/imc_diff/imc_n_smpl/imc_number_text/txt_number", myText, curSong, 0)
    SHOW_LEVEL(movie, "imc_other/imc_focus_o/imc_diff/imc_n_nrml/imc_number_text/txt_number", myText, curSong, 1)
    SHOW_LEVEL(movie, "imc_other/imc_focus_o/imc_diff/imc_n_hard/imc_number_text/txt_number", myText, curSong, 2)
    if (extra == 2 || (chartsId & 8) != 0) {
        SHOW_LEVEL(movie, "imc_other/imc_focus_o/imc_diff/imc_n_extra/imc_number_text/txt_number", myText, curSong, 3)
    }
    SHOW_MARK(sessionData, movie, "imc_other/imc_focus_o/imc_diff/imc_n_smpl/imc_mk", id, 0)
    SHOW_MARK(sessionData, movie, "imc_other/imc_focus_o/imc_diff/imc_n_nrml/imc_mk", id, 1)
    SHOW_MARK(sessionData, movie, "imc_other/imc_focus_o/imc_diff/imc_n_hard/imc_mk", id, 2)
    if (extra == 2 || (chartsId & 8) != 0) {
        SHOW_MARK(sessionData, movie, "imc_other/imc_focus_o/imc_diff/imc_n_extra/imc_mk", id, 3)
    }
    movie.Get()->GotoAt("imc_other/imc_focus_o/imc_diff/imc_n_smpl/imc_rs", kBadges[sessionData->Badge(id, 0)]);
    movie.Get()->GotoAt("imc_other/imc_focus_o/imc_diff/imc_n_nrml/imc_rs", kBadges[sessionData->Badge(id, 1)]);
    movie.Get()->GotoAt("imc_other/imc_focus_o/imc_diff/imc_n_hard/imc_rs", kBadges[sessionData->Badge(id, 2)]);
    if (extra == 2 || (chartsId & 8) != 0) {
        movie.Get()->GotoAt("imc_other/imc_focus_o/imc_diff/imc_n_extra/imc_rs", kBadges[sessionData->Badge(id, 3)]);
    }
    SHOW_SCORE(sessionData, movie, "imc_other/imc_focus_o/imc_diff/imc_n_smpl/imc_score_text/txt_score", myText, id, 0)
    SHOW_SCORE(sessionData, movie, "imc_other/imc_focus_o/imc_diff/imc_n_nrml/imc_score_text/txt_score", myText, id, 1)
    SHOW_SCORE(sessionData, movie, "imc_other/imc_focus_o/imc_diff/imc_n_hard/imc_score_text/txt_score", myText, id, 2)
    if (extra == 2 || (chartsId & 8) != 0) {
        SHOW_SCORE(sessionData, movie, "imc_other/imc_focus_o/imc_diff/imc_n_extra/imc_score_text/txt_score", myText, id, 3)
    }
    return 1;
}

/** Shows the pictures of the decided song. */
// FUNCTION: GC471 0x005a9290
static int ShowChosen(CSeq_Base* script)
{
    showChosen = true;
    return 1;
}

/** Hides the pictures of the decided song. */
// FUNCTION: GC471 0x005a9270
static int HideChosen(CSeq_Base* script)
{
    showChosen = false;
    return 1;
}

/** Adds the unlock keys the song gives, notes the song for AddDrawn(), and lets navigator and background go. */
// FUNCTION: GC471 0x005aab50
static int Leave(CSeq_Base* script)
{
#ifdef PC_EDITION
    if (!pc::freePlayStopped() && !pc::courseBegins()) {
#endif
    Options()->keysEarned += CurrentSession()->KeysFor(Options()->stageId);
    AddDrawn(Options()->stageId);
#ifdef PC_EDITION
    }
#endif
    Talker()->Close();
    Common3D()->Close();
    return 1;
}

/** The end of a task's script: waits until the closed task is gone. All tasks share it in the original. */
// GLOBAL: GC471 0x007f2a80
static SeqCommand waitForever[] = {
    SeqDelay(1000.0f),
    SeqSkip(-1),
};

/**
 * The script of the song list screen.
 *
 * Rows 0 to 8 load, greet and browse. Rows 9 to 24 open or close a folder and go back to row 8. From row 25 on a song
 * is picked: an event draws between the players' songs (30 to 34), linked cabinets agree on one (37 to 39), both
 * show it (40 to 48), and the screen ends (49).
 */
// GLOBAL: GC471 0x0080f6a8
static SeqCommand selectScript[] = {
    SeqWait(Load),
    SeqPlay("tg_focus_fd_dds"),
    SeqWaitLabel("tg_focus_fd_in"),
    SeqPlay("jf_slmusic_start"),
    SeqWaitLabel("tg_slmusic_start"),
    SeqWait(ShowList),
    SeqDelay(0.75f),
    SeqWait(Greet),
    SeqWait(Browse),               // 8
    SeqWait(HideList),
    SeqIfSkip(IsSongPicked, 15),
    SeqWait(PlayFolderSound),
    SeqIfSkip(IsFolderOpened, 4),
    SeqPlay("jf_focus_fd_in"),
    SeqWaitLabel("tg_focus_fd_in"),
    SeqSkip(7),
    SeqIfSkip(IsNotFirstTime, 4),
    SeqPlay("jf_focus_fd_out_m"),
    SeqWaitLabel("tg_focus_fd_out_m"),
    SeqSkip(3),
    SeqPlay("jf_focus_fd_out"),
    SeqWaitLabel("tg_focus_fd_out"),
    SeqWait(SwitchFolder),
    SeqWait(ShowList),
    SeqSkip(-16),
    SeqWait(Decide),               // 25
    SeqWait(ShowList),
    SeqWait(DecisionShown),
    SeqWait(HideList),
    SeqIfSkip(IsNotEvent, 6),
    SeqPlay("jf_focus_off"),
    SeqWait(SendWish),
    SeqWait(WaitWishes),
    SeqWait(WaitRoulette),
    SeqDelay(0.5f),
    SeqIfSkip(HasNoHost, 14),      // 35
    SeqIfSkip(IsNotLinked, 4),
    SeqWait(SendDecision),
    SeqWait(TakeDecision),
    SeqWait(HasDecision),
    SeqWait(LoadChosen),
    SeqWait(ShowOther),
    SeqPlay("jf_focus_off"),
    SeqPlay("jf_g_dec"),
    SeqWaitLabel("tg_g_dec"),
    SeqWait(ShowChosen),
    SeqDelay(2.5f),
    SeqWait(HideChosen),
    SeqPlay("jf_g_end"),
    SeqPlay("jf_slmusic_end"),     // 49
    SeqWaitLabel("tg_slmusic_end"),
    SeqWait(Leave),
    SeqDelay(1.0f),
    SeqDo(CloseTask),
    SeqGo(waitForever),
};

// ---- The task ----

// FUNCTION: GC471 0x005aa190
CSelectMusicTask::CSelectMusicTask()
{
}

// FUNCTION: GC471 0x005a9ed0
CSelectMusicTask::~CSelectMusicTask()
{
}

// FUNCTION: GC471 0x005aa080
void CSelectMusicTask::Init()
{
    CSeqTaskBase::Init();
    ConfigRow* row = config->Table("MovieList")->At(0)->Row();
    ConvertText(row->Text(0), -1, movieFile, sizeof(movieFile));
    step = 0;
    loadStep = 0;
    showList = false;
    showChosen = false;
    moving = MOVE_NONE;
    moveTime = 0.0f;
    fast = false;
    fastMoves = 0;
    sortTime = -1.0f;
    repeat.Reset();
    sortAnim = NULL;
    chosenPicture = NULL;
    for (int i = 0; i < ITEM_COUNT; i++) {
        items[i] = NULL;
    }
    icons = NULL;
}

// FUNCTION: GC471 0x005aa9a0
void CSelectMusicTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        switch (step) {
        case 0:
            step = 2;
            break;
            break;
        case 2: {
            SeqSetup setup = { selectScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, movieFile, "", 0 };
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

// FUNCTION: GC471 0x005aa840
int CSelectMusicTask::NoChildren()
{
    if (listThread != NULL) {
        DWORD code = 0;
        if (GetExitCodeThread(listThread, &code) && code == STILL_ACTIVE) {
            return 0;
        }
    }
    for (int i = 0; i < (int)pictures.size(); i++) {
        if (pictures.at(i) != NULL && !pictures.at(i)->Idle()) {
            return 0;
        }
    }
    if (bookmarks.size() > 0 && !BookmarksReady()) {
        return 0;
    }
    if (sortAnim != NULL && !sortAnim->Loaded()) {
        return 0;
    }
    if (chosenPicture != NULL && !chosenPicture->Loaded()) {
        return 0;
    }
    if (icons != NULL && !icons->Loaded()) {
        return 0;
    }
    return CSeqTaskBase::NoChildren();
}

// FUNCTION: GC471 0x005a9800
void CSelectMusicTask::Close()
{
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x005abe50
void CSelectMusicTask::Term()
{
    VoiceTask()->Stop();
    if (listThread != NULL) {
        DWORD code = 0;
        if (GetExitCodeThread(listThread, &code) && code != STILL_ACTIVE) {
            CloseHandle(listThread);
            listThread = NULL;
        }
    }
    for (int i = 0; i < (int)pictures.size(); i++) {
        if (pictures.at(i) != NULL) {
            delete pictures.at(i);
            pictures.at(i) = NULL;
        }
    }
    std::vector<CSelectMusicInformation*>().swap(pictures);
    for (int i = 0; i < (int)bookmarks.size(); i++) {
        if (bookmarks[i] != NULL) {
            delete bookmarks[i];
            bookmarks[i] = NULL;
        }
    }
    std::vector<CSelectMusicBookmark*>().swap(bookmarks);
    if (sortAnim != NULL) {
        delete sortAnim;
        sortAnim = NULL;
    }
    if (chosenPicture != NULL) {
        delete chosenPicture;
        chosenPicture = NULL;
    }
    for (int i = 0; i < ITEM_COUNT; i++) {
        if (items[i] != NULL) {
            delete items[i];
            items[i] = NULL;
        }
    }
    if (icons != NULL) {
        delete icons;
        icons = NULL;
    }
    std::vector<SongRow>().swap(songRows);
    for (int i = 0; i < SORT_COUNT; i++) {
        SongList().swap(lists[i]);
    }
    std::vector<RowIt>().swap(visible);
    VoiceTask()->SetMovie(MoviePtr(0));
    CSeqTaskBase::Term();
}

/**
 * Draws the pictures over the movie: jacket and titles, marks, folder names, the sign of the tab, the decided song.
 *
 * Nothing of the list is drawn while it runs fast. Pictures of songs that are not loaded yet are asked for here.
 * @effects Moves `sortTime` on.
 */
// FUNCTION: GC471 0x005ac2d0
static void DrawSelectMusic()
{
    if (showList) {
        if (fast) {
        } else {
            BeginSongPicture(GetDevice());
            if (IdAt(0) < FIRST_FOLDER) {
                const SongData* song = SongAt(0);
                ClearSongParts();
                AddSongPart(PART_JACKET, 39.0f, 497.0f, 1.0f);
                AddSongPart(PART_TITLE, 251.0f, 467.0f, 1.0f);
                AddSongPart(PART_ARTIST, 262.0f, 500.0f, 1.0f);
                AddSongPart(PART_SOURCE, 262.0f, 522.0f, 1.0f);
                if (song != NULL && song->kind == KIND_RANDOM) {
                    AddSongPart(PART_RANDOM, 330.0f, 594.0f, 1.0f);
                }
                pictures.at(IdAt(0))->DrawBatch(GetDevice());
                bool specialNo = false;
                bool firstData = sorting == SORT_GENRE && song->firstInGenre != 0 && !Exp()->noRecommendIcon;
                CNesysCommTask* theSession = CurrentSession();
                int extra = theSession->ExtraState(IdAt(0));
                specialNo = sorting == SORT_GENRE && ((const SongLevels*)song)->HasLevel(extra != 0, 15) && !Exp()->noRecommendIcon;
                if (specialNo) {
                    icons->Draw(20.0f, 438.0f, 96.0f, 112.0f, 96.0f, 0.0f, 96.0f, 112.0f);
                } else if (firstData) {
                    icons->Draw(20.0f, 438.0f, 96.0f, 112.0f, 0.0f, 0.0f, 96.0f, 112.0f);
                }
            }
            for (int i = 0; i < ITEM_COUNT; i++) {
                if (IdAt(kItemRows[i]) < FIRST_FOLDER) {
                    float x = items[i]->SongX(i, moving, moveTime);
                    float y = items[i]->SongY(i, moving, moveTime);
                    float alpha = items[i]->Alpha(i, moving, moveTime);
                    pictures.at(IdAt(kItemRows[i]))->DrawReady(GetDevice(), PART_TITLE, x + 6.0f + 187.0f, y + 17.0f + 17.0f, 1.0f, 1.0f, alpha, false);
                }
            }
            EndSongPicture(GetDevice());
            BeginFolderNames(GetDevice());
            ClearFolderNames();
            if (IdAt(0) >= FIRST_FOLDER) {
                if (IdAt(0) == openFolder) {
                } else if (Region() == 0) {
                    AddFolderName(sorting, IdAt(0), 304.0f, 510.0f, 1.0f);
                } else {
                    AddFolderName(sorting, IdAt(0), 330.0f, 536.0f, 1.0f);
                }
            }
            for (int i = 0; i < ITEM_COUNT; i++) {
                if (IdAt(kItemRows[i]) >= FIRST_FOLDER) {
                    float x = items[i]->FolderX(i, moving, moveTime);
                    float y = items[i]->FolderY(i, moving, moveTime);
                    float alpha = items[i]->Alpha(i, moving, moveTime);
                    AddFolderName(sorting, IdAt(kItemRows[i]), x + 53.0f, y + 2.0f, alpha);
                }
            }
            bookmarks[sorting]->DrawBatch(GetDevice());
#ifdef PC_EDITION
            DrawOwnNames(GetDevice(), bookmarks[SORT_COUNT]);
#endif
            EndFolderNames(GetDevice());
        }
        if (-1.0f != sortTime) {
            sortTime = AppTimer()->Seconds() + sortTime;
            BeginSortAnim(GetDevice());
            if (!sortAnim->Draw(GetDevice(), sorting, sortTime)) {
                sortTime = -1.0f;
            }
            EndSortAnim(GetDevice());
        }
    }
    if (showChosen) {
        chosenPicture->Draw(GetDevice(), PART_JACKET, 137.0f, 595.0f, 1.0f, 1.0f, 1.0f, false);
        chosenPicture->Draw(GetDevice(), PART_TITLE, 438.0f, 484.0f, 1.0f, 1.0f, 1.0f, false);
        chosenPicture->Draw(GetDevice(), PART_ARTIST, 449.0f, 512.0f, 1.0f, 1.0f, 1.0f, false);
        chosenPicture->Draw(GetDevice(), PART_SOURCE, 419.0f, 530.0f, 1.0f, 1.0f, 1.0f, false);
    }
}

// FUNCTION: GC471 0x005ace80
void CSelectMusicTask::Draw()
{
    DrawList* list;
    Lists()->Take(&list);
    DrawCall callNo;
    callNo.draw = DrawSelectMusic;
    AddDrawCall(list, 1400.0f, callNo);
    Lists()->Give(list);
    if (state == TASK_RUNNING) {
        Talker()->QueueDraw();
    }
    CSeqTaskBase::Draw();
}

// FUNCTION: GC471 0x005aa960
void CSelectMusicTask::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    if (CompareText(frame->name, "tg_decision") == 0) {
        deciding = false;
    }
    CSeqTaskBase::OnFrameLabel(clip, frame);
}

// FUNCTION: GC471 0x004475e0
const char* CSelectMusicTask::ConfigPath()
{
    if (Region() == 0) {
        return "data/task_cfg/selectmusic.cfg";
    } else {
        return "data/task_cfg/selectmusic_eng.cfg";
    }
}

// FUNCTION: GC471 0x004494b0
void ClipColor::SetAlpha(float newAlpha)
{
    changes |= 8;
    alpha = newAlpha;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x004452f0 ??_GCSelectMusicBookmark@@UAEPAXI@Z
// FUNCTION: GC471 0x00445320 ??_GCSelectMusicInformation@@UAEPAXI@Z
// FUNCTION: GC471 0x004475b0 ??_GCSelectMusicSortAnim@@UAEPAXI@Z
// FUNCTION: GC471 0x00448470 ??_GCInstanceItem@@UAEPAXI@Z
// FUNCTION: GC471 0x00448710 ??_GCSelectMusicTask@@UAEPAXI@Z
// FUNCTION: GC471 0x00449490 ??_ECSelectMusicTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x004494a0 ??_ECSelectMusicTask@@WEI@AEPAXI@Z
