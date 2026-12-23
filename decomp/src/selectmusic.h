/**
 * @file
 * The song list: folders, sorting, the picture sheets of the songs, and the task that runs the screen.
 *
 * How the parts work together:
 * - BuildRows() lists the songs this player may choose, as SongRow. BuildList() makes a tab from them, as ListRow:
 *   sorted, with a row for each folder in front of its songs. A thread of its own does both while the screen loads.
 * - The screen shows the folders of one tab and the songs of at most one open folder. The focus stays in the middle
 *   and the list moves around it, without an end.
 * - Clips of the movie show marks, levels and scores. Titles, jackets and folder names are pictures, drawn over it.
 *
 * Difficulties are 0 Simple, 1 Normal, 2 Hard, 3 Extra. Places on the screen are pixels from its upper left corner.
 */
#pragma once
#include <windows.h>
#include <stddef.h>
#include <string.h>
#include <vector>
#include "task.h"
#include "game.h"
#include "session.h"
#include "sprite.h"
#include "resource.h"
#include "loaders.h"
#include "common2d.h"
#include "common3d.h"
#include "input.h"
#include "timer.h"
#include "signs.h"
#include "soundtasks.h"

/** The kind of game, CGameData::controllers. Other values are 2, which nothing sets, and 6, the demo. */
enum {
    KIND_SOLO = 0,                 ///< One player at one cabinet. The whole song list.
    KIND_LINKED = 1,               ///< Linked cabinets play one song together. The first decision counts for all.
    KIND_EVENT = 3,                ///< An event against others: only its songs, and a draw decides whose is played.
    KIND_EVENT_ALONE = 4,          ///< An event played alone: only its songs.
    KIND_TUTORIAL = 5              ///< The tutorial. It has a fixed song and skips this screen.
};

// ---- Parts of the Anim movie player that anim.h does not name yet ----

/**
 * A color transform of the movie player. 40 bytes.
 *
 * These screens only use it to make clips transparent. Our program puts its own movie player in the place of the
 * original's, see `port/flow/movies.cpp`.
 */
struct ClipColor {
    /** Changes nothing yet. */
    // EXTERN: GC471 0x004d5e30
    ClipColor();
    /** Library code. Ours does nothing. */
    // EXTERN: GC471 0x004d2f00
    ~ClipColor();
    /**
     * Sets how solid the clip is.
     * @param newAlpha  0 invisible to 1 solid.
     * @callers CInstanceItem::Update()
     */
    // EXTERN: GC471 0x004494b0
    void SetAlpha(float newAlpha);

    char unknown00[0x1C];          ///< Unknown. By the place of #alpha, the factors and additions of the other colors.
    float alpha;                   ///< +1C Factor for the clip's alpha, 0 to 1.
    char unknown20[4];             ///< Unknown. Nothing in the decompiled source uses it.
    int changes;                   ///< +24 A bit for each value that has been set, 8 for #alpha.
};
/** Place, turn and size of a clip. 64 bytes. Our program has its own code for it in `port/flow/movies.cpp`. */
struct __declspec(align(16)) ClipMatrix {
    /** Leaves the values unset. */
    // EXTERN: GC471 0x0042a850
    ClipMatrix() {}
    /**
     * Copies all values.
     * @param other  Matrix to copy.
     * @return This matrix.
     */
    // EXTERN: GC471 0x0042a830
    ClipMatrix& operator=(const ClipMatrix& other);

    float m[4][4];                 ///< Rows of the matrix. The last one holds the movement in pixels.
};
/**
 * A matrix that only moves. Our program answers it in `port/flow/movies.cpp`.
 * @param x  To the right, in pixels.
 * @param y  Down, in pixels.
 * @param z  Always 0 on these screens.
 * @return The matrix.
 * @callers CInstanceItem::Update(), ShowScrollBar() and the other menus with bars and rows
 */
// EXTERN: GC471 0x0042a740
ClipMatrix MoveMatrix(float x, float y, float z);

/**
 * A clip of a movie, seen as these screens use it.
 *
 * The same object as Anim::Clip, whose places in the virtual table are named here as far as they are needed. The
 * bodies are library code. Our program has its own movie player, `port/anim_movie.cpp`.
 */
class ShownClip : public Anim::AnyAnim {
public:
    virtual void Slot28() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot29() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot30() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot31() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot32() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot33() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot34() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot35() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot36() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot37() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot38() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot39() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot40() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot41() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot42() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot43() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot44() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot45() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot46() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Shows or hides the clip. Place +BC of the table.
     * @param visible  False hides it with everything in it.
     */
    virtual void SetVisible(bool visible) = 0;
    virtual void Slot48() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Sets the clip's color transform. Place +C4 of the table.
     * @param color  Copied. Our movie player only reads its alpha.
     */
    virtual void SetColor(const ClipColor& color) = 0;
    virtual void Slot50() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot51() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot52() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot53() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot54() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot55() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot56() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot57() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot58() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot59() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot60() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Finds a text field below the clip. Place +F4 of the table.
     * @param path  Names from here down, such as `a/b`.
     * @return The field, or NULL.
     */
    virtual TextField* FindText(const char* path) = 0;
    /**
     * Finds a clip below this one. Place +F8 of the table.
     * @param path  Names from here down, such as `a/b`.
     * @return The clip, or NULL.
     */
    virtual ShownClip* FindClip(const char* path) = 0;
    /**
     * Puts the clip somewhere else in its parent. Place +FC of the table.
     * @param matrix  Copied.
     */
    virtual void SetMatrix(const ClipMatrix& matrix) = 0;
    virtual void Slot64() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot65() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Slot66() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Goes to a label of the clip and plays on from there. Place +10C of the table.
     * @param label  Name of the label.
     * @param now    True in every call here. Our movie player ignores it.
     * @return False when the clip has no such label.
     */
    virtual bool GotoFrame(const char* label, bool now) = 0;
};
/** A movie, seen as these screens use it. The same object as Anim::Movie. */
class ShownMovie : public ShownClip {
public:
    /**
     * Finds a clip anywhere in the movie. Library code, ours is in `port/flow/movies.cpp`.
     * @param path  Names from the top, such as `imc_scroll/imc_scroll_bar`.
     * @return The clip, or NULL.
     */
    // EXTERN: GC471 0x004dafa0
    ShownClip* Find(const char* path);
    /**
     * Makes a clip from the movie's library and puts it into another one. Library code, ours is in
     * `port/flow/movies.cpp`.
     * @param library  Name under which the movie exports the clip.
     * @param depth    Order of drawing in the parent. Higher ones lie on top.
     * @param parent   Path of the clip that gets it.
     * @return The new clip, which belongs to the movie. Ours gives NULL when the name or the parent is missing.
     * @callers CInstanceItem::CInstanceItem()
     */
    // EXTERN: GC471 0x004df7b0
    ShownClip* Attach(const char* library, int depth, const char* parent);
};

/**
 * A MoviePtr made from a plain pointer.
 *
 * It keeps the movie alive while it exists. Functions that take one can be handed CSeq_Base::Movie() directly.
 */
class MovieRef : public MoviePtr {
public:
    /**
     * Holds a movie.
     * @param newMovie  The movie, or NULL.
     */
    // EXTERN: GC471 0x004345e0
    MovieRef(Anim::Movie* newMovie);
    /** Lets go of the movie. */
    // EXTERN: GC471 0x004330a0
    ~MovieRef();
};

// ---- Linked machines. Network code, not decompiled ----

/**
 * The linked cabinets, as far as the song list needs them.
 *
 * The same object as LinkPlay. All of it is network code that is not decompiled. Our program plays alone and gives
 * fixed answers in `port/flow/offline.cpp`. A "chart set" here has bit 0 for Simple to bit 3 for Extra.
 */
class LinkSelect {
public:
    /**
     * The song that linked cabinets have agreed on.
     * @return Song id, or -1 before anybody decided. Ours: always -1.
     * @callers Browse(), TakeDecision(), HasDecision()
     * @unsure Which decision counts when two cabinets decide at once. The answer is in the network code.
     */
    // EXTERN: GC471 0x0055f050
    int DecidedSong();
    /** Chart set the deciding player may play, see Decide(). Read by TakeDecision(). Ours: always 0. */
    // EXTERN: GC471 0x0055f020
    int DecidedCharts();
    /**
     * Tells the other cabinets that this player has decided. Ours does nothing.
     * @param song     Song id.
     * @param charts   Chart set this player may play.
     * @param unknown  Unknown. Always -1.
     * @callers SendDecision()
     */
    // EXTERN: GC471 0x0055f650
    void Decide(int song, int charts, int unknown);
    /**
     * Sends the song this player would like in an event. Ours does nothing.
     * @param song     Song id.
     * @param charts   Chart set this player may play.
     * @param unknown  Unknown. Always -1.
     * @callers SendWish()
     */
    // EXTERN: GC471 0x0055f5f0
    void Wish(int song, int charts, int unknown);
    /**
     * The song another player would like.
     * @param player  0 to 3.
     * @return Points at the song id, -1 before one came. Ours: always -1.
     * @callers WaitWishes()
     */
    // EXTERN: GC471 0x0055eff0
    int* WishOf(int player);
    /** Whether every player's wish has arrived. Asked by WaitWishes(). Ours: never. */
    // EXTERN: GC471 0x0055f390
    int AllWished();
    /**
     * How a player's connection is.
     * @param player  0 to 3.
     * @return 2 makes WaitWishes() put in a song for the player, so it probably means that he left. Ours: always 0.
     * @callers WaitWishes()
     * @unsure The other values.
     */
    // EXTERN: GC471 0x0055ee40
    int StateOf(int player);
    /** Start value for a draw, the same number on every cabinet. Used by SendWish(). Ours: the clock. */
    // EXTERN: GC471 0x0042a280
    unsigned Seed();
};
/** The linked cabinets. The same object as Link(). */
// EXTERN: GC471 0x0063bb10
LinkSelect* LinkedGame();

// ---- Other functions ----

/** The next random number, any 32-bit value. Not the one of `rand()`. */
// EXTERN: GC471 0x005568b0
unsigned RandomNumber();
/**
 * Whether a navigator has a voice of its own in this version of the game.
 *
 * The working name is misleading. NavigatorData::voice decides: 0 never, 1 only in Japan, 2 everywhere.
 * @param navigator  Navigator id.
 * @return False also for an unknown id. The screens then use the system's voice.
 * @callers Greet(), WaitWishes() and the other menus
 */
bool SpeaksAbroad(int navigator);

// ---- Builders for script tables. The numbers are the operations of SeqOp ----

/**
 * Makes a row of a script. The functions below are shorter forms for the usual rows.
 * @param op     A #SeqOp.
 * @param call   Function to call, or the row to go to.
 * @param count  Its meaning depends on `op`. For #SEQ_SKIP, how many rows to move.
 * @param skip   How many rows to move when a test says yes.
 * @param time   Seconds.
 * @param text   A label of the movie. Copied.
 * @return The row.
 */
inline SeqCommand SeqMake(int op, void* call = 0, int count = 0, int skip = 0, float time = 0.0f, const char* text = "")
{
    SeqCommand command;
    memset(&command, 0, offsetof(SeqCommand, text));
    command.op = op;
    command.call = call;
    command.count = count;
    command.skip = skip;
    command.time = time;
    command.text = text;
    return command;
}
/**
 * A row that calls a function once.
 * @param call  The function.
 * @return The row.
 */
inline SeqCommand SeqDo(SeqCall call) { return SeqMake(SEQ_CALL, (void*)call); }
/**
 * A row that calls a function every frame until it answers something else than 0.
 * @param test  The function.
 * @return The row.
 */
inline SeqCommand SeqWait(SeqTest test) { return SeqMake(SEQ_WAIT, (void*)test); }
/**
 * A row that jumps when a function does not answer 0.
 * @param test  The function.
 * @param skip  Where to, counted in rows from this one. 1 is the next row.
 * @return The row.
 */
inline SeqCommand SeqIfSkip(SeqTest test, int skip) { return SeqMake(SEQ_IF_SKIP, (void*)test, 0, skip); }
/**
 * A row that goes on in another table.
 * @param to  The row to go to.
 * @return The row.
 */
inline SeqCommand SeqGo(SeqCommand* to) { return SeqMake(SEQ_GO, to); }
/**
 * A row that always jumps.
 * @param count  Where to, counted in rows from this one. Below 0 goes back.
 * @return The row.
 */
inline SeqCommand SeqSkip(int count) { return SeqMake(SEQ_SKIP, 0, count); }
/**
 * A row that waits for some time.
 * @param seconds  How long.
 * @return The row.
 */
inline SeqCommand SeqDelay(float seconds) { return SeqMake(SEQ_TIME, 0, 0, 0, seconds); }
/**
 * A row that plays the movie from a label. The script goes on at once.
 * @param label  Name of the label.
 * @return The row.
 */
inline SeqCommand SeqPlay(const char* label) { return SeqMake(SEQ_PLAY, 0, 0, 0, 0.0f, label); }
/**
 * A row that waits until the movie reaches a label.
 * @param label  Name of the label.
 * @return The row.
 */
inline SeqCommand SeqWaitLabel(const char* label) { return SeqMake(SEQ_WAIT_LABEL, 0, 0, 0, 0.0f, label); }

// ---- The song list ----

/** The tabs. On the screen they stand in the order 4, 3, 0, 1, 6, 2, 7, 5. */
enum SongSort {
    SORT_GENRE = 0,                ///< Folders by genre, with the recommended songs in front. Always there.
    SORT_LEVEL = 1,                ///< Folders by difficulty and level. Every chart has its own row. Always there.
    SORT_TITLE = 2,                ///< Folders by the first letter of SongData::sortKey. Always there.
    SORT_PUSHED = 3,               ///< Only songs with SongRow::isPushed, by genre.
    SORT_NEW = 4,                  ///< Only new songs, by genre.
    SORT_RANDOM = 5,               ///< Rows that draw a song. Always there.
    SORT_SCORE = 6,                ///< Folders by average best score. Only with a card.
    SORT_MARKED = 7,               ///< Only songs with SongRow::isMarked, by genre.
    SORT_COUNT = 8                 ///< Number of tabs.
};
/** Where the ids of folders begin. */
enum {
    FIRST_FOLDER = 50000           ///< Ids from here on are folders, below are songs. See FolderOf().
};
/** Songs that stand for a draw. The catalog holds them as songs with their own pictures. */
enum {
    FIRST_RANDOM = 900,            ///< Draws from every song.
    LAST_RANDOM = 925,             ///< The last draw. DrawLot() lists what each draws from.
    KIND_RANDOM = 3                ///< SongData::kind of all of them.
};

/** A song the player may choose. 20 bytes. BuildRows() makes them, every tab points at them. */
struct SongRow {
    const SongData* song;          ///< The song in the catalog.
    int place;                     ///< +04 1 to 10 in the network's ranking of songs, 0 none.
    bool playable[4];              ///< +08 By difficulty: open and not above CNesysCommTask::LevelLimit().
    bool isNew;                    ///< +0C New to this player.
    bool isPushed;                 ///< +0D Promoted by the network, see CNesysCommTask::IsMusicPushed().
    bool isMarked;                 ///< +0E The player's own mark, see CNesysCommTask::SongMark().
    bool isFirst;                  ///< +0F Recommended, see SongData::firstInGenre. Nothing reads this copy.
    float average;                 ///< +10 Best score, averaged over the playable charts. A chart without a score
                                   ///< counts as 0. Not a number without a playable chart.
};
/** A row of a tab: a song or a folder. 16 bytes. Rows between two folders belong to the first one. */
struct ListRow {
    const SongRow* song;           ///< The song, NULL for a folder.
    int id;                        ///< +04 Song id, or #FIRST_FOLDER and more for a folder.
    int difficulty;                ///< +08 Only in #SORT_LEVEL, where every difficulty has its row. Otherwise 0.
    bool isFirst;                  ///< +0C This is the song's second row, in the recommended folder.
};
/** The rows of a tab, in order. */
typedef std::vector<ListRow> SongList;

/**
 * Lists the songs this player may choose, in the order of the catalog.
 *
 * Marks, ranking and scores come with them. The songs that stand for a draw are included, except in an event.
 * @param[out] rows  Emptied, then filled.
 * @param session    The player's records.
 * @param eventOnly  True lists only the songs of the running event.
 * @callers BuildLists()
 */
void BuildRows(std::vector<SongRow>* rows, CNesysCommTask* session, bool eventOnly);
/**
 * Makes a tab: picks its songs, sorts them and puts in the folders.
 * @param rows       The songs. They must stay where they are, because the tab points at them.
 * @param[out] list  Emptied, then filled. Stays empty when no song belongs to the tab.
 * @param eventOnly  True takes all songs by genre and ignores `sort`.
 * @param sort       A #SongSort.
 * @param noFirst    True leaves out the recommended folder of #SORT_GENRE.
 * @callers BuildLists()
 * @quirk With fewer than 5 rows the original reserves a negative number, which the library refuses with an exception.
 *        Ours reserves enough. The game's catalog always has more.
 */
void BuildList(const std::vector<SongRow>& rows, SongList* list, bool eventOnly, int sort, bool noFirst);
/**
 * The folder a song belongs to.
 *
 * Numbers from #FIRST_FOLDER on, also the places of the names on the sheets of CSelectMusicBookmark. "By genre" are
 * #SORT_GENRE, #SORT_PUSHED, #SORT_NEW and #SORT_MARKED.
 *
 * | Tab | Folders |
 * |---|---|
 * | By genre | 0 recommended, 1 anime and pop, 2 Vocaloid, 3 Touhou, 4 game music, 5 game, 6 variety, 7 original |
 * | #SORT_LEVEL | Difficulty times 16, plus level minus 1. Levels above 15 count as 15 |
 * | #SORT_TITLE | 0 digits, 1 to 5 letters, 6 to 15 the lines of the Japanese syllables |
 * | #SORT_SCORE | 0 to 10: from 1000000, 990000, 950000, 900000, 850000, 800000, 750000, 700000, 500000, 300000, 0 |
 * | #SORT_RANDOM | 0 from all songs, 1 by genre, 2 by level |
 * @param row     A row with a song.
 * @param sort    A #SongSort.
 * @param unused  Not used.
 * @return Id of the folder, or -1 when none fits, for example for a title that begins with a sign.
 * @callers InsertFolders()
 */
int FolderOf(const ListRow& row, int sort, int unused);
/**
 * Puts a row for each folder in front of its first song.
 * @param[in,out] list  Sorted rows, without folders so far.
 * @param sort          A #SongSort.
 * @callers BuildList()
 */
void InsertFolders(SongList* list, int sort);
/**
 * Draws a song for one of the random rows. Songs of this game that AddDrawn() has noted are left out.
 *
 * | Id | Draws from |
 * |---|---|
 * | 900 | All songs |
 * | 901 to 905, 919, 920 | Genre 1, 2, 4, 5, 6, 3, 7 |
 * | 906 to 915, 921 to 925 | Level 1 to 10, 11 to 15 |
 * | 916, 917, 918 | Levels 1 to 5, 6 to 10, 11 to 15 |
 *
 * A draw by level draws a chart, so a song with two fitting charts has two chances.
 * @param rows             The songs of BuildRows().
 * @param id               #FIRST_RANDOM to #LAST_RANDOM.
 * @param[out] difficulty  The chart drawn. 0 for a draw by genre or from all songs.
 * @return The row of the song. The first row when nothing fits.
 * @effects Takes one RandomNumber() when something fits.
 * @callers Decide()
 * @quirk When a harder chart of the very first row is drawn, the difficulty is 0 all the same.
 * @quirk The original can write up to 3 numbers behind its table of 1,024 lots. Ours has room for them.
 */
std::vector<SongRow>::const_iterator DrawLot(const std::vector<SongRow>& rows, int id, int* difficulty);
/**
 * Whether a song has been noted by AddDrawn().
 * @param song  Song id.
 * @return True when DrawLot() must not draw it.
 * @callers DrawLot()
 */
bool IsDrawn(int song);
/**
 * Notes a song that is about to be played, drawn or not, so that DrawLot() leaves it out for the rest of the game.
 * @param song  Song id.
 * @callers Leave()
 * @quirk There is room for three songs. From the fourth song of a game on, nothing is noted.
 */
void AddDrawn(int song);
/** Forgets the songs of AddDrawn(). Called by CGameData::Reset(), so also at the end of each game. */
void ClearDrawn();

/** Parts of a song's picture sheet, 512 by 256 pixels. `songParts` has their places. */
enum SongPart {
    PART_JACKET = 0,               ///< The jacket, 196 by 196 pixels.
    PART_SMALL_1 = 1,              ///< 48 by 48 pixels. The list of new songs on the reward screen draws it.
    PART_SMALL_2 = 2,              ///< 32 by 32 pixels. Nothing in the decompiled source draws it.
    PART_TITLE = 3,                ///< The title, 374 by 34 pixels.
    PART_TITLE_4 = 4,              ///< 314 by 34 pixels. Nothing in the decompiled source draws it.
    PART_ARTIST = 5,               ///< The artist, 374 by 24 pixels.
    PART_SOURCE = 6,               ///< The game or label the song comes from, 314 by 16 pixels.
    PART_RANDOM = 7                ///< 304 by 96 pixels. Only drawn for the songs that stand for a draw, where other
                                   ///< songs show their charts.
};
/**
 * The picture sheet of a song. 48 bytes.
 *
 * The file is `data/stage/2d/<art>_menu.dds` with SongData::art. Outside Japan `data/stage/2d/eng` is looked at
 * first. There are two ways to use it, which do not mix:
 * - Prepare() only opens the file. Ready(), DrawReady() and DrawBatch() load it when it is needed. The song list
 *   does this, because it has hundreds of sheets.
 * - Load() starts loading at once, then ask Loaded() and use Draw(). #state stays 0, so DrawReady() would never draw.
 */
class CSelectMusicInformation {
public:
    /** Makes an empty sheet. */
    CSelectMusicInformation();
    /** Lets go of the picture and the file, see Clear(). */
    // EXTERN: GC471 0x00445320 ??_GCSelectMusicInformation@@UAEPAXI@Z
    virtual ~CSelectMusicInformation();
    /**
     * Lets go of the picture and the file.
     * @effects Also drops the parts that the song list has collected for DrawBatch(), whichever sheet they are for.
     */
    void Clear();
    /**
     * Opens the file without loading it.
     * @param song  The song.
     * @return False when the sheet was already in use. A missing file is not noticed.
     * @callers BuildLists()
     */
    bool Prepare(const SongData* song);
    /**
     * Starts loading the sheet. Ask Loaded() afterwards.
     * @param song  The song.
     * @return False when Loaded() has not finished an earlier file yet.
     * @callers LoadChosen() and the later screens
     */
    bool Load(SongData* song);
    /**
     * Whether nothing is left to load after Load(). Lets go of the file when it is done.
     * @return True also for an empty sheet.
     */
    bool Loaded();
    /**
     * Starts loading after Prepare().
     * @return False when the sheet is in any other state than 1.
     * @callers Ready()
     */
    bool Request();
    /**
     * Finishes loading after Request().
     * @return True when the picture is there, false while it loads or when nobody asked for it.
     * @callers Idle(), Ready()
     */
    bool Finish();
    /**
     * Whether the sheet can be deleted now, because it is not in the middle of loading.
     * @return True. False only while a file requested by Request() loads.
     * @callers LoadChosen(), CSelectMusicTask::NoChildren()
     */
    bool Idle();
    /**
     * Whether the picture can be drawn. Otherwise does one step of loading it, so ask again every frame.
     * @return False also in the frame in which loading is finished.
     * @callers DrawReady(), DrawBatch()
     */
    bool Ready();
    /**
     * Draws the parts that AddSongPart() has collected, once this sheet is loaded.
     * @param device  The Direct3D device.
     * @callers DrawSelectMusic()
     */
    void DrawBatch(IDirect3DDevice9* device);
    /**
     * Draws a part like Draw(), after loading the sheet. Draws nothing until it is there.
     * @param device  The Direct3D device.
     * @param part    A #SongPart.
     * @param x       Middle of the picture, in pixels.
     * @param y       Middle of the picture, in pixels.
     * @param scaleX  Width, 1 for its own size.
     * @param scaleY  Height, 1 for its own size.
     * @param alpha   0 invisible to 1 solid.
     * @param dark    True draws it at half brightness.
     * @callers DrawSelectMusic(), DrawRoulette()
     */
    void DrawReady(IDirect3DDevice9* device, int part, float x, float y, float scaleX, float scaleY, float alpha, bool dark);
    /**
     * Draws a part of a loaded sheet. Call BeginSongPicture() before.
     * @param device  The Direct3D device.
     * @param part    A #SongPart.
     * @param x       Middle of the picture, in pixels.
     * @param y       Middle of the picture, in pixels.
     * @param scaleX  Width, 1 for its own size.
     * @param scaleY  Height, 1 for its own size. Other sizes are drawn smoothed.
     * @param alpha   0 invisible to 1 solid.
     * @param dark    True draws it at half brightness.
     * @callers DrawSelectMusic() and the drawing functions of the later screens
     */
    void Draw(IDirect3DDevice9* device, int part, float x, float y, float scaleX, float scaleY, float alpha, bool dark);

    Texture texture;               ///< +04 The picture.
    gw::GWResource* file;          ///< +28 The file while it is open or loading, otherwise NULL.
    int state;                     ///< +2C After Prepare(): 1 open, 2 loading, 3 ready. 0 empty, or in use by Load().
};
/**
 * Prepares the device for a song's pictures: blending by alpha, and no repeating at the edges.
 *
 * Keeps the settings from before in one place, so pairs with EndSongPicture() must not be nested.
 * @param device  The Direct3D device.
 * @callers DrawSelectMusic(), DrawRoulette() and the drawing functions of the later screens
 */
void BeginSongPicture(IDirect3DDevice9* device);
/**
 * Puts back the settings from before BeginSongPicture().
 * @param device  The Direct3D device.
 * @callers DrawSelectMusic(), DrawRoulette() and the drawing functions of the later screens
 */
void EndSongPicture(IDirect3DDevice9* device);

/** The picture sheet with the names of a tab's folders. 44 bytes. The screen has one for each tab. */
class CSelectMusicBookmark {
public:
    /** Makes an empty sheet. */
    CSelectMusicBookmark();
    /** Lets go of the picture and the file, see Clear(). */
    // EXTERN: GC471 0x004452f0 ??_GCSelectMusicBookmark@@UAEPAXI@Z
    virtual ~CSelectMusicBookmark();
    /** Lets go of the picture and the file. Also drops the names collected for DrawBatch(), for whatever tab. */
    void Clear();
    /**
     * Starts loading the sheet of a tab.
     * @param sort  A #SongSort.
     * @return False when a file is still loading.
     * @callers BookmarksReady()
     */
    bool Load(int sort);
    /**
     * Whether nothing is left to load. Lets go of the file when it is done.
     * @return True also for an empty sheet.
     * @callers BookmarksReady()
     */
    bool Loaded();
    /**
     * Draws the names that AddFolderName() has collected.
     * @param device  The Direct3D device.
     * @callers DrawSelectMusic()
     */
    void DrawBatch(IDirect3DDevice9* device);

    Texture texture;               ///< +04 The picture.
    gw::GWResource* file;          ///< +28 The file while it loads, otherwise NULL.
};

/** The sign with the name of the tab, which slides in from the left when the tab changes. 44 bytes. */
class CSelectMusicSortAnim {
public:
    /** Makes an empty sign. */
    CSelectMusicSortAnim();
    /** Lets go of the picture and the file, see Clear(). */
    // EXTERN: GC471 0x004475b0 ??_GCSelectMusicSortAnim@@UAEPAXI@Z
    virtual ~CSelectMusicSortAnim();
    /** Lets go of the picture and the file. */
    void Clear();
    /**
     * Starts loading `sort_anim.dds`, or its English version outside Japan.
     * @return False when it is still loading.
     */
    bool Load();
    /**
     * Whether nothing is left to load. Lets go of the file when it is done.
     * @return True also for an empty sign.
     */
    bool Loaded();
    /**
     * Draws the sign. It slides in for 0.2 seconds, stays, and slides out from 0.8 to 1 second.
     * @param device  The Direct3D device.
     * @param sort    The tab to name, a #SongSort.
     * @param time    Seconds since the tab changed.
     * @return False when it is over. Nothing is drawn then.
     * @callers DrawSelectMusic()
     */
    bool Draw(IDirect3DDevice9* device, int sort, float time);

    Texture texture;               ///< +04 The picture: a background and the names of all tabs.
    gw::GWResource* file;          ///< +28 The file while it loads, otherwise NULL.
};

/**
 * The song list screen. 296 bytes. CGameTask starts it before every song and waits until it is gone.
 *
 * The task is only the shell. What the screen knows is in the variables of `selectmusic.cpp`, and what it does is in
 * the script `selectScript` there. The result is CGameData::stageId, for some choices also CGameData::difficulty.
 */
class CSelectMusicTask : public CSeqTaskBase {
public:
    /** Does nothing. Init() prepares the screen. */
    CSelectMusicTask();
    /** Does nothing. Term() has cleaned up before. */
    // EXTERN: GC471 0x00448710 ??_GCSelectMusicTask@@UAEPAXI@Z
    virtual ~CSelectMusicTask();
    /** Reads the movie's name from the settings file and clears the state of the screen. */
    virtual void Init();
    /** Starts the script one frame after the movie is loaded, then runs it. */
    virtual void Update();
    /** Queues DrawSelectMusic() at depth 1400, over the movie, and the navigator. */
    virtual void Draw();
    /** Stops the voice and lets go of every list, picture and clip. */
    virtual void Term();
    /**
     * Whether the task may end: no child is left, the thread of BuildLists() is over, and no picture is loading.
     * @return 0 while something still runs, otherwise 1.
     * @quirk If the screen closes early, this starts loading the folder names that were not asked for yet, and waits
     *        for them.
     */
    virtual int NoChildren();
    /** Ends the screen like any other. */
    virtual void Close();
    /** The settings file, `data/task_cfg/selectmusic.cfg` or `selectmusic_eng.cfg` outside Japan. */
    virtual const char* ConfigPath();
    /**
     * Ends the wait of DecisionShown() when the movie reaches `tg_decision`.
     * @param clip   The clip that reached a label.
     * @param frame  Its frame.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    char movieFile[128];           ///< +A4 Name of the movie, from the settings file.
    int step;                      ///< +124 0 at first, 2 when the script can start.
};
