/**
 * @file
 * The movie player as the game sees it. The menus are movies: clips on a timeline, made with a tool like Flash.
 *
 * It is the library `Anim` of the engine GameWare and is not decompiled. This file only declares what the game calls.
 * The virtual tables have their original order, so most of their places are unknown. In our program
 * `port/anim_movie.cpp` plays the movies, and `port/flow/movies.cpp` gives it the classes declared here. `common2d.h`
 * declares more of the library.
 *
 * Words used here:
 * - **Movie**: one `.rvb` file with its pictures in a `.mtx` file. It is 720 by 1280 pixels large and has 60 frames per
 *   second. It moves on by one frame each time it is drawn, so a movie that is hidden or not drawn stands still.
 * - **Clip**: a part of a movie with frames of its own. Clips lie inside each other.
 * - **Path**: the names of clips from the outside in, such as `/imc_card_02/imc_card_player`.
 * - **Label**: a name on a frame. Labels that begin with `jf_` are places to jump to. The player reports those with
 *   `tg_` (a moment to wait for) and `se_` (a sound) when a clip passes them.
 */
#pragma once
#include <string>
#include <vector>

class TextField;
/** The movie library. */
namespace Anim {

class Clip;

/** Base of everything in a movie, `AcAnim` in the library. 28 virtual functions. */
struct AnyAnim {
    virtual void Any00() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any01() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any02() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any03() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any04() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any05() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any06() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Whether the thing is completely loaded. Place +1C of the table. The game does not ask, only the library.
     * @return True when it is.
     */
    virtual bool IsLoaded() = 0;
    virtual void Any08() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any09() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any10() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any11() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any12() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any13() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any14() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any15() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any16() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any17() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any18() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any19() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any20() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any21() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any22() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    /** Counts one more holder. Place +5C of the table. */
    virtual void AddRef() = 0;
    /** Counts one holder less. The last one deletes the thing. Place +60 of the table. */
    virtual void Release() = 0;
    virtual void Any25() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any26() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Any27() = 0;      ///< Unknown. Nothing in the decompiled source uses it.
};

/** The labels of a frame that a clip has just passed. What a label handler receives. Lasts only for that call. */
class Frame : public AnyAnim {
public:
    /**
     * One of the labels. Place +70 of the table.
     * @param index  From 0 to LabelCount() - 1.
     * @return The label, or NULL.
     */
    virtual const char* Label(int index) = 0;
    /** How many labels there are. The player reports one at a time, so 1. Place +74 of the table. */
    virtual int LabelCount() = 0;
    virtual void Frame30() = 0;    ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Frame31() = 0;    ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Whether a label is among them. Place +80 of the table.
     * @param label  The label to look for.
     * @return True when it is.
     */
    virtual bool HasLabel(const char* label) = 0;
    virtual void Frame33() = 0;    ///< Unknown. Nothing in the decompiled source uses it.

    char unknown04[0x18];          ///< Data of the library. The game does not touch it.
    const char* name;              ///< +1C The first label. The screens mostly compare this one.
};

class Movie;

/** Anything visible in a movie: a clip, a shape or a text. `IInstance` in the library, 66 virtual functions. */
class Instance : public AnyAnim {
public:
    virtual void Inst28() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst29() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst30() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst31() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst32() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst33() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst34() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst35() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst36() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst37() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst38() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst39() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst40() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst41() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst42() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst43() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst44() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    /** The movie it belongs to. Place +B4 of the table. */
    virtual Movie* Root() = 0;
    /** Whether it is shown. Its parents may be hidden all the same. Place +B8 of the table. */
    virtual bool IsVisible() = 0;
    /**
     * Shows or hides it with everything inside. While hidden, its timeline stands still. Place +BC of the table.
     * @param visible  True to show it.
     */
    virtual void SetVisible(bool visible) = 0;
    virtual void Inst48() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Sets the color that it is multiplied with. Place +C4 of the table.
     * @param color  A ClipColor of `selectmusic.h`. Copied. Our player only follows its alpha.
     */
    virtual void SetColor(const void* color) = 0;
    virtual void Inst50() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst51() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst52() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst53() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst54() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst55() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst56() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst57() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst58() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst59() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst60() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Finds a text field. The search starts inside this clip. Place +F4 of the table.
     * @param path  Path such as `a/b`.
     * @return The field, or NULL.
     */
    virtual TextField* FindField(const char* path) = 0;
    /**
     * Finds a clip. The search starts inside this clip. Place +F8 of the table.
     * @param path  Path such as `a/b`.
     * @return The clip, or NULL.
     */
    virtual Clip* FindClip(const char* path) = 0;
    /**
     * Moves it, on top of the place that the timeline gives it. The timeline does not undo that. Place +FC of the
     * table.
     * @param matrix  4 by 4 floats, in pixels, row by row. Copied.
     */
    virtual void SetMatrix(const void* matrix) = 0;
    virtual void Inst64() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Inst65() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
};

/** A clip: it has frames, and other things inside. `IInstanceHasChild` in the library, 85 virtual functions. */
class Clip : public Instance {
public:
    virtual void Clip66() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    /**
     * Goes to a label of this clip and plays from there. Place +10C of the table.
     * @param label  The label.
     * @param now    True in every call of the game. Our player makes no difference.
     * @return False when the clip has no such label.
     */
    virtual bool GotoFrame(const char* label, bool now) = 0;
    virtual void Clip68() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Clip69() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Clip70() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Clip71() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Clip72() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Clip73() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Clip74() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Clip75() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Clip76() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Clip77() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Clip78() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Clip79() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Clip80() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Clip81() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    virtual void Clip82() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
    /** The movie it belongs to. Place +14C of the table. Nothing in the decompiled source uses it. */
    virtual Movie* RootMovie() = 0;
    virtual void Clip84() = 0;     ///< Unknown. Nothing in the decompiled source uses it.
};

/** A whole movie, the outermost clip. Made by MovieCache::Make(). */
class Movie : public Clip {
public:
    /**
     * Goes to a label anywhere in the movie and plays from there.
     *
     * The movie file has a list of its labels with the clip that each belongs to. Only that clip jumps.
     * @param label  The label.
     * @return False when the list does not have it.
     * @callers CSeq_Base::Goto(), CPanel_Message::Show(), CPanel_Headphone::Update() and the other panels
     */
    // EXTERN: GC471 0x004daf20 ?Goto@Movie@Anim@@QAE_NPBD@Z
    bool Goto(const char* label);
    /**
     * Goes to a label of one clip and plays from there.
     * @param clip   Path of the clip.
     * @param label  The label.
     * @return False when there is no such clip or label.
     * @callers CSeq_Base::Goto() and the functions of the screens, in many places
     */
    // EXTERN: GC471 0x004daf60 ?GotoAt@Movie@Anim@@QAE_NPBD0@Z
    bool GotoAt(const char* clip, const char* label);
    /**
     * Changes the text of a field.
     * @param field  Path of the text field.
     * @param text   The text in Shift-JIS. Copied. NULL empties the field.
     * @return False when there is no such field.
     * @callers CSeq_Base::Step() and the functions of the screens, in many places
     */
    // EXTERN: GC471 0x004dc330 ?SetText@Movie@Anim@@QAE_NPBD0@Z
    bool SetText(const char* field, const char* text);
};

/** Somebody who wants to hear about the labels that begin with `tg_` or `se_`. See MovieSystem::AddHandler(). */
class IFrameLabelHandler {
public:
    /** Does nothing by itself. */
    // EXTERN: GC471 0x0040d130 ??0IFrameLabelHandler@Anim@@QAE@XZ
    virtual ~IFrameLabelHandler() {}
    /**
     * Called when a clip of any movie passes such a label, while the movie is drawn. So the screens learn of it in
     * their next Update().
     * @param clip   The clip with the label.
     * @param frame  The label.
     */
    virtual void OnFrameLabel(Instance* clip, Frame* frame) = 0;
};

/** Where and how a clip is drawn at this moment. For the hooks around a clip, IEventHandler. */
struct DrawPlace {
    const float* matrix;           ///< 4 by 4 floats, row by row. 12 and 13 are x and y in pixels of the movie.
    const float* color;            ///< Factors and additions for blue, green, red and alpha, 0 to 1. Each color has a
                                   ///< row of four, with the factor first. So 12 is the alpha.
    void* player;                  ///< The player that draws. Nothing in the decompiled source uses it, and in our
                                   ///< program it is NULL.
};
/**
 * A hook on one clip: gets a call when the clip is drawn, so that the game can draw something there.
 *
 * SetItemPicture() uses one for pictures of things. The names are working names, and the functions here do nothing.
 * Our program only calls OnDraw() and OnDrop().
 */
class IEventHandler {
public:
    /** Makes a hook without a clip. */
    // EXTERN: GC471 0x0042aff0 ??0IEventHandler@Anim@@QAE@XZ
    IEventHandler() {}
    /** Does nothing by itself. */
    virtual ~IEventHandler() {}
    /**
     * Before everything else of the clip. Place +04 of the table.
     * @param clip  The clip.
     */
    virtual void OnClip(Instance* clip) {}
    /**
     * Before the clip's content is drawn.
     * @param clip   The clip.
     * @param place  Where, still without the clip's own color.
     */
    virtual void OnBegin(Instance* clip, const DrawPlace* place) {}
    /**
     * Tells where the clip is.
     * @param clip    The clip.
     * @param matrix  4 by 4 floats, as in DrawPlace.
     */
    virtual void OnMatrix(Instance* clip, const float* matrix) {}
    /**
     * After the clip's content was drawn. Here the game draws. Place +10 of the table.
     * @param clip   The clip.
     * @param place  Where and in which color.
     */
    virtual void OnDraw(Instance* clip, const DrawPlace* place) {}
    /**
     * Unknown. Nothing in the decompiled source uses it.
     * @param clip   The clip.
     * @param place  Where.
     */
    virtual void OnUnknown14(Instance* clip, const DrawPlace* place) {}
    /**
     * The clip goes away, or the hook could not be set. Hooks delete themselves here. Place +18 of the table.
     * @param clip  The clip. NULL in our program.
     */
    virtual void OnDrop(Instance* clip) = 0;
    /**
     * The clip passes a label that begins with `tg_` or `se_`. Called before the label handlers.
     * @param clip   The clip.
     * @param label  The label.
     */
    virtual void OnLabel(Instance* clip, const char* label) {}
    /**
     * Unknown. Nothing in the decompiled source uses it.
     * @param clip   The clip.
     * @param label  Probably a text like in OnLabel().
     */
    virtual void OnUnknown20(Instance* clip, const char* label) {}
    /**
     * Unknown. Nothing in the decompiled source uses it.
     * @param clip  The clip.
     */
    virtual void OnUnknown24(Instance* clip) {}
    /** Unknown. Nothing in the decompiled source uses it. */
    virtual void OnUnknown28() {}
    /** Unknown. Nothing in the decompiled source uses it. */
    virtual void OnUnknown2C() {}
};

/** A clip, seen only as something that can have a hook. The same object as Clip. */
class HookedClip {
public:
    /**
     * Sets the clip's hook. One that was there before is forgotten and not told.
     * @param handler  The hook. It has to delete itself in IEventHandler::OnDrop().
     * @callers SetItemPicture(), HookClip()
     */
    // EXTERN: GC471 0x004d1650 ?SetEventHandler@HookedClip@Anim@@QAEXPAVIEventHandler@2@@Z
    void SetEventHandler(IEventHandler* handler);
};

}

/** Counted reference to a clip that is to get a hook. 4 bytes, the same code as MoviePtr. */
class HookRef {
public:
    /**
     * Holds a clip. Our program does not count here.
     * @param newClip  The clip, or NULL.
     */
    // EXTERN: GC471 0x004345e0 ??0HookRef@@QAE@PAVClip@Anim@@@Z
    HookRef(Anim::Clip* newClip);
    /** Lets go of the clip. */
    // EXTERN: GC471 0x004330a0
    ~HookRef();
    /** The clip, or NULL. */
    // EXTERN: GC471 0x0040b760
    Anim::HookedClip* Get();
    /** Whether there is a clip. */
    // EXTERN: GC471 0x00405b00
    bool Valid();

    Anim::HookedClip* clip;        ///< The clip, or NULL.
};

/** Counted reference to a movie. 4 bytes. The movie is deleted when the last one lets go. */
class MoviePtr {
public:
    /** Holds nothing. */
    // EXTERN: GC471 0x00432440 ??0MoviePtr@@QAE@XZ
    MoviePtr() throw();
    /**
     * Holds nothing. For places where a 0 is given as "no movie".
     * @param none  Not used.
     */
    // EXTERN: GC471 0x00432420 ??0MoviePtr@@QAE@H@Z
    MoviePtr(int none);
    /**
     * Holds a movie.
     * @param newMovie  The movie, or NULL.
     */
    // EXTERN: GC471 0x004345e0 ??0MoviePtr@@QAE@PAVMovie@Anim@@@Z
    MoviePtr(Anim::Movie* newMovie);
    /**
     * Holds the same movie as another reference.
     * @param other  The other one.
     */
    // EXTERN: GC471 0x0040e420 ??0MoviePtr@@QAE@ABV0@@Z
    MoviePtr(const MoviePtr& other);
    /** Lets go of the movie. */
    // EXTERN: GC471 0x004330a0
    ~MoviePtr();
    /**
     * Changes to the movie of another reference.
     * @param other  The other one. May be the same object.
     * @return This reference.
     */
    // EXTERN: GC471 0x0040cbe0 ??4MoviePtr@@QAEAAV0@ABV0@@Z
    MoviePtr& operator=(const MoviePtr& other);
    /**
     * Lets go of the movie and holds nothing.
     * @param unused  Not used, 0 in all calls.
     * @return This reference.
     */
    // EXTERN: GC471 0x0040cc30
    MoviePtr& Clear(int unused);
    /** Whether there is a movie. */
    // EXTERN: GC471 0x00405b00
    bool Valid();
    /** The movie, or NULL. */
    // EXTERN: GC471 0x0040b760
    Anim::Movie* Get() const;

    Anim::Movie* movie;            ///< The movie, or NULL.
};

/**
 * Loads movies in the background and keeps them by file name.
 *
 * A screen asks for its files, starts the loading, waits for Loaded() and gets the movies with Make(). Nothing counts
 * who asked for a file, so two screens that need the same one at once would take it away from each other.
 */
class MovieCache {
public:
    /**
     * Asks for a movie. Does nothing if its file was asked for already.
     * @param rvb  File with the movie. It also is the name for Make() and Drop().
     * @param mtx  File with its pictures.
     * @return Always true in the original.
     * @callers CSeqTaskBase::Init(), CCommon2DTask::Init(), CTutorial2DTask::Init(), CNesysCommTask::Init()
     */
    // EXTERN: GC471 0x004e2280
    bool Request(const char* rvb, const char* mtx);
    /**
     * Begins to load all files that were asked for.
     * @return Always true in the original.
     * @callers CSeqTaskBase::Init(), CCommon2DTask::Init(), CTutorial2DTask::Init(), CNesysCommTask::Init()
     */
    // EXTERN: GC471 0x004e1700
    bool StartLoading();
    /**
     * Whether all files that were asked for are loaded. Also makes the movies out of those that are.
     * @return False while anything is missing, whoever asked for it.
     * @callers CSeqTaskBase::Loaded(), CCommon2DTask::Update(), CTutorial2DTask::Update(), CNesysCommTask::Update()
     */
    // EXTERN: GC471 0x004e1b30
    bool Loaded();
    /**
     * Gives a loaded movie. The working name is misleading: it is the same movie in every call.
     * @param rvb  The file name given to Request().
     * @return The movie, or an empty reference when it was not asked for or is not loaded yet.
     * @callers CSeqTaskBase::Update(), CSeq_Base::SetMovie(), CCommon2DTask::Update(), CTutorial2DTask::Update(),
     *          CNesysCommTask::Update()
     */
    // EXTERN: GC471 0x004e1bc0
    MoviePtr Make(const char* rvb);
    /**
     * Forgets a movie. Those who hold it can still use it.
     * @param rvb  The file name given to Request(). An unknown one does nothing.
     * @return Always 1 in the original.
     * @callers CSeqTaskBase::Term(), CCommon2DTask::Term(), CTutorial2DTask::Term(), CNesysCommTask::Term()
     */
    // EXTERN: GC471 0x004e2050
    int Drop(const char* rvb);
};
/** Plays the movies and tells the handlers about the labels they pass. MoviePlayerFull in `common2d.h` has more. */
class MoviePlayer {
public:
    /**
     * Adds somebody to the list of those who hear about labels.
     * @param handler  Who. Kept, not owned.
     * @return 1, or 0 when it is in the list already.
     * @callers CMovieManager::AddHandler()
     */
    // EXTERN: GC471 0x004d0210
    int AddHandler(Anim::IFrameLabelHandler* handler);
    /**
     * Takes somebody off that list.
     * @param handler  Who. Does nothing if it is not in the list.
     * @return Nothing useful in the original, which returns no value.
     * @callers CMovieManager::RemoveHandler()
     */
    // EXTERN: GC471 0x004cf9b0
    int RemoveHandler(Anim::IFrameLabelHandler* handler);
};

/** Counted reference to the movie cache. MovieCacheOwner in `common2d.h` is the same class. */
class MovieCachePtr {
public:
    /** The cache. */
    // EXTERN: GC471 0x0040b760
    MovieCache* Get();
    MovieCache* cache;             ///< The cache.
};
/** The program's movies. The same class as CMovieManager in `common2d.h`, with only what the screens need. */
class MovieSystem {
public:
    /**
     * Has somebody told about the labels of all movies.
     * @param handler  Who. Kept, not owned, so RemoveHandler() must follow.
     * @return False when it is in the list already. Nobody uses it.
     * @callers CSeqTaskBase::Init(), CCommon2DTask::Init(), CTutorial2DTask::Init(), CNesysCommTask::Init()
     */
    // EXTERN: GC471 0x005f4540
    bool AddHandler(Anim::IFrameLabelHandler* handler);
    /**
     * Stops telling somebody about labels.
     * @param handler  Who.
     * @return Nothing useful, see MoviePlayer::RemoveHandler().
     * @callers CSeqTaskBase::Term(), CCommon2DTask::Term(), CTutorial2DTask::Term(), CNesysCommTask::Term()
     */
    // EXTERN: GC471 0x005f4510
    int RemoveHandler(Anim::IFrameLabelHandler* handler);
    /**
     * Puts a movie into the draw list of this frame. When the list is drawn, the movie also moves on by a frame.
     * @param movie    The movie.
     * @param depth    Larger numbers are in front. Screens use 1300.
     * @param unknown  A texture to draw into, 0 for the screen. Always 0 here.
     * @callers CSeqTaskBase::Draw(), CCommon2DTask::Draw(), CTutorial2DTask::Draw(), CNesysCommTask::Draw()
     */
    // EXTERN: GC471 0x005f47d0
    void Draw(MoviePtr movie, float depth, int unknown);

    char unknown00[0x18];          ///< The other parts of CMovieManager: virtual table, factory, player and renderer.
    MovieCachePtr cache;           ///< +18 The movie cache.
};
/** The program's movies. The same function as MovieManager(). */
// EXTERN: GC471 0x005f4500
MovieSystem* Movies() throw();     // the original compiler could see that it does not throw
