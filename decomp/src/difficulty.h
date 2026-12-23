/**
 * @file
 * The song settings: difficulty, item, skin and tap sounds. Also the movie calls that other menus with lists need.
 */
#pragma once
#include <vector>
#include "result.h"
#undef FindText

/** Place, turn and size of a clip, as a 4 by 4 matrix. 64 bytes. ClipMatrix in `selectmusic.h` is the same. */
struct __declspec(align(16)) AcMatrix {
    /** Leaves the numbers unset in the original. Ours sets the identity. */
    // EXTERN: GC471 0x0042a850
    AcMatrix();
    /**
     * Copies a matrix.
     * @param other  Matrix to copy.
     * @return This matrix.
     */
    // EXTERN: GC471 0x0042a830
    AcMatrix& operator=(const AcMatrix& other);

    float m[4][4];                 ///< Numbers by row. The last row is the place, x y z 1.
};
/**
 * A matrix that only moves. A library function, ours is in `port/flow/movies.cpp`.
 * @param x  To the right, in pixels.
 * @param y  Down, in pixels.
 * @param z  0 in all menus.
 * @return The matrix.
 */
// EXTERN: GC471 0x0042a740
AcMatrix Translation(float x, float y, float z);

// A clip that a script attached to its movie, with the calls that Anim::Clip in anim.h does not name.
// The port gives these functions bodies instead of using the original's virtual table.
#ifdef PORT_FILES
class ListClip : public Anim::Clip {
public:
    TextField* FindText(const char* path);
    ListClip* FindClip(const char* path);
    void SetMatrix(const AcMatrix* matrix);
};
#else
/**
 * Five virtual functions that the game never calls, so that the ones after them have the right place in the table.
 * @param n  Start of their names.
 */
#define FIVE(n) virtual void n##0(); virtual void n##1(); virtual void n##2(); virtual void n##3(); virtual void n##4();
/**
 * A clip of a menu's movie, such as a row of a list.
 *
 * The movie player's Anim::Clip under another name, with only those functions that the lists use. The movie owns it.
 * The numbers with `+` are places in the table of virtual functions.
 */
class ListClip {
public:
    /** Not used by the game. */
    FIVE(A) FIVE(B) FIVE(C) FIVE(D) FIVE(E) FIVE(F) FIVE(G) FIVE(H) FIVE(I)
    virtual void J0();
    /** Not used by the game. */
    virtual void J1();
    /**
     * Shows or hides the clip. At +BC.
     * @param visible  True shows it.
     */
    virtual void SetVisible(bool visible);
    /** Not used by the game. */
    FIVE(K) FIVE(L)
    virtual void M0();
    /** Not used by the game. */
    virtual void M1();
    /** Not used by the game. */
    virtual void M2();
    /**
     * Finds a text field inside the clip. At +F4.
     * @param path  Names of the clips on the way and of the field, such as `a/b`.
     * @return The field, or NULL when there is none.
     */
    virtual TextField* FindText(const char* path);
    /**
     * Finds a clip inside this one. At +F8.
     * @param path  Names of the clips on the way, such as `a/b`.
     * @return The clip, or NULL when there is none.
     */
    virtual ListClip* FindClip(const char* path);
    /**
     * Places the clip inside its parent. At +FC.
     * @param matrix  New place. The clip takes a copy.
     */
    virtual void SetMatrix(const AcMatrix* matrix);
    /** Not used by the game. */
    virtual void N0();
    /** Not used by the game. */
    virtual void N1();
    /** Not used by the game. */
    virtual void N2();
    /**
     * Moves the clip to a label and lets it play from there. At +10C.
     * @param label  Name of the label.
     * @param now    Always true here.
     * @return False when there is no such label. Nobody here reads it.
     */
    virtual bool GotoFrame(const char* label, bool now);
};
#undef FIVE
#endif

/** A menu's movie, with two calls that `anim.h` does not have. The object is an Anim::Movie. */
class ListMovie : public Anim::Movie {
public:
    /**
     * Finds a clip of the movie. A library function, ours is in `port/flow/movies.cpp`.
     * @param path  Names of the clips on the way, such as `a/b`.
     * @return The clip, or NULL when there is none.
     */
    // EXTERN: GC471 0x004dafa0
    ListClip* Find(const char* path);
    /**
     * Makes a clip from the movie's library and puts it into another clip.
     *
     * A library function, ours is in `port/flow/movies.cpp`.
     * @param symbol  Exported name of the clip in the library.
     * @param depth   Order among the clips of the parent. Larger numbers are in front.
     * @param parent  Name of the clip it is put into.
     * @return The new clip, owned by the movie.
     * @callers SetupScreen(), BuildLists()
     */
    // EXTERN: GC471 0x004df7b0
    ListClip* Attach(const char* symbol, int depth, const char* parent);
};

/** Things the player owns, as the rows of a menu. CNesysCommTask fills it, for example with ListAvatars(). */
class OwnedList : public std::vector<OwnedChoice> {
public:
    /**
     * Row of a thing.
     * @param id  Its id in the catalog.
     * @return Index into the list. 0 when it is not there, so the first one is taken.
     * @callers SetupScreen(), BuildLists()
     */
    int IndexOf(int id) const;
};

/** The link to other cabinets, the part this screen uses. The same object as LinkPlay in `tune.h`. */
class LinkChoices {
public:
    /** This cabinet's part in a linked game, 0 when it plays alone. Our program always answers 0. */
    // EXTERN: GC471 0x0043b4c0
    int Role();
    /**
     * Tells the other cabinets what this player has chosen. Does nothing in our program.
     * @param difficulty  0 Simple to 3 Extra.
     * @param item        Item id, 0 for none.
     * @return 1, or 0 without a link. Nobody reads it.
     * @callers Finish()
     */
    // EXTERN: GC471 0x0055f590
    int Send(int difficulty, int item);
};
/** The link to other cabinets. The same function as `Link()`. */
// EXTERN: GC471 0x0063bb10
LinkChoices* LinkedMachines();

/**
 * The screen for the settings of the chosen song. 296 bytes.
 *
 * The result is CGameData::difficulty, CGameData::itemMode, CGameData::skinId and CGameData::soundId. CGameTask starts
 * it after the song list, and the song follows. Lists and cursors are variables of `difficulty.cpp`.
 */
class CDifficultyTask : public CSeqTaskBase {
public:                            // 296 bytes
    /** Sets nothing up, that is done by Init(). */
    CDifficultyTask();
    /** Does nothing, that is done by Term(). */
    virtual ~CDifficultyTask();
    /** Requests the movie of the settings file and makes the player for the tap sounds. */
    virtual void Init();
    /** Starts the screen's script once the movie is loaded, a frame later, then runs it a frame further. */
    virtual void Update();
    /** Draws the movie, the song's and the items' pictures in front of it and the navigator behind it. */
    virtual void Draw();
    /** Frees lists and pictures and stops the navigator's voice. */
    virtual void Term();
    /**
     * Whether the finished task can be removed.
     * @return 1 when it has no child task and the song's picture is not being loaded, otherwise 0.
     */
    virtual int NoChildren();
    /** Ends the screen, same as CSeqTaskBase::Close(). */
    virtual void Close();
    /** Settings file of the screen: `difficulty.cfg` in Japan, `difficulty_eng.cfg` elsewhere. */
    virtual const char* ConfigPath();
    /**
     * Reacts to the end of the movie's animations.
     *
     * Shows the list of the opened tab, opens and closes the shop window and notes a finished decision. A decision on
     * the difficulty ends the choosing. On the other tabs it leads back to the difficulties.
     * @param clip   Clip that reached the label.
     * @param frame  Frame with the label.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    char movieFile[128];           ///< +A4 Path of the movie, from the first row of `MovieList`.
    int step;                      ///< +124 Step of Update() before the script starts: 0, then 2. 1 is not used.
};
