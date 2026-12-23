/**
 * @file
 * The choice between a solo, a linked and an event game and the tutorial, and the navigator's figure of all menus.
 */
#pragma once
#include <windows.h>
#include <vector>
#include "task.h"
#include "sprite.h"
#include "resource.h"

/** The pictures of one navigator. 80 bytes. NavigatorWindow::Load() makes them. */
struct NavigatorPictures {         // 80 bytes
    /** Sets nothing but the empty textures. NavigatorWindow::Load() fills in the rest. */
    // EXTERN: GC471 0x004451a0
    NavigatorPictures() {}
    /** Frees the textures. The #loader has to be deleted before. */
    // EXTERN: GC471 0x00445150 ??_GNavigatorPictures@@QAEPAXI@Z
    ~NavigatorPictures() {}

    CLoaderNavigatorTexture* loader;                   ///< +00 Loads #textures, a step further whenever it is asked
                                                       ///< whether it is done.
    Texture textures[2];           ///< +04 The figure, then the sheet of eyes and mouths. The sheet is empty for
                                   ///< navigators without NavigatorData::hasFace.
    int id;                        ///< +4C Navigator id.
};

/**
 * The navigator with a speech balloon at the bottom of the menus. 136 bytes, working name.
 *
 * There is one for the whole program, see Talker(). It keeps the pictures of several navigators, because the
 * customize screen shows them in turn. NavigatorState in `flow.h` is the same class with other functions declared.
 */
class NavigatorWindow {            // 136 bytes
public:
    /** Makes a hidden window without navigators. */
    // EXTERN: GC471 0x004451d0 ??_GNavigatorWindow@@QAEPAXI@Z
    NavigatorWindow();
    /** Frees the balloon and the pictures of all navigators. */
    ~NavigatorWindow();
    /** Does nothing. Called by CGameTask::Update() before the choice of the kind of game. */
    void Begin();
    /**
     * Drops the pictures of all navigators and forgets who was chosen. The balloon stays.
     * @callers CCustomTask::Term(), CGameTask::Update()
     * @quirk Leaves #shown alone, so an open window goes on being drawn, but is invisible.
     */
    void Reset();
    /**
     * Makes room for a navigator's pictures. Does nothing if they are there already.
     *
     * Only Choose() and Draw() then really load them, so a navigator who is not chosen costs no time.
     * @param navigator  Navigator id.
     * @return Always true, which does not mean that the pictures are loaded.
     * @callers CSelectGameTask::Update(), BuildLists()
     */
    bool Load(int navigator);
    /**
     * Loads the balloon while the program starts. To be called every frame until it says yes.
     * @return True when the balloon is loaded. Another call would load it again.
     */
    bool LoadBalloon();
    /**
     * Shows a navigator from now on, and begins to load the pictures.
     * @param navigator  Navigator id. Ignored when Load() was not called for it.
     * @param own        True for the player's own navigator. Only that one moves the mouth, see Talk().
     * @return Always false. Nobody reads it.
     * @callers CSelectGameTask::Update(), ShowNavigators(), Decide(), BuildLists()
     */
    bool Choose(int navigator, bool own);
    /**
     * Shows the window, fading in for 10 frames. Every menu screen calls it when it appears.
     * @param balloonOnly  True leaves the navigator's figure out. No decompiled screen does.
     */
    void Open(bool balloonOnly);
    /** Fades the window out for 10 frames, then hides it. Every menu screen calls it at its end. */
    void Close();
    /**
     * Moves fading, blinking and mouth one frame further.
     *
     * The eyes close for 3 frames, 3 to 5 seconds apart, and now and then twice in a row. The mouth opens for
     * 6 frames and closes for 12, with a longer pause after some moves. DrawTalker() calls this while drawing.
     */
    void Update();
    /**
     * Draws balloon, figure and face. Called by DrawTalker().
     *
     * The face is a picture of the eyes and one of the mouth, 180 x 180 pixels each, chosen by #face, #blinking and
     * #mouthClosed. The place of the face is fixed for each navigator, see facePlaces.
     * @quirk At its normal size the balloon is drawn in 48 tiles at a fixed place. So the 16 pixels that it should
     *        sink while it closes never show.
     * @quirk A #face above 5 leaves eyes and mouth unset in the original. Ours shows the normal ones.
     */
    void Draw();
    /** Puts the window on the list of things to draw, behind the screen's movie. Called by the menus' `Draw()`. */
    void QueueDraw();
    /** A voice begins, so the mouth moves if the player's own navigator is shown. Called by CVoiceTask::Talk(). */
    void Talk();
    /** The voice is over. Called by CVoiceTask::StopTalking(). */
    void StopTalking();
    /**
     * Changes the expression.
     * @param newFace  0 to 5, see #face.
     * @callers CVoiceTask::SetFace()
     */
    void SetFace(int newFace);
    /** Whether the window is open, or still fading. Called by DrawTalker(). */
    // EXTERN: GC471 0x00445110
    bool IsShown() { return shown; }

    bool shown;                    ///< +00 The window is open, or still fading.
    bool hideFigure;               ///< +01 Only the balloon is shown. Always false in the decompiled screens.
    CLoaderSpeechBalloonTexture* loader;               ///< +04 Loads the balloon. NULL before and after.
    Texture balloon;               ///< +08 The speech balloon.
    float x;                       ///< +2C Left edge of the balloon in pixels. Always 0.
    float y;                       ///< +30 Upper edge of the balloon in pixels, from 1000. Only counts while #scale is
                                   ///< not 1.
    float alpha;                   ///< +34 0 invisible to 1 solid. Only used while #scale is not 1, but always the same
                                   ///< as #figureAlpha.
    float scale;                   ///< +38 Size of the balloon. Shrinks from 1.05 to 1 while it opens.
    int current;                   ///< +3C Navigator that is shown. -1 for none.
    int own;                       ///< +40 The player's own navigator. -1 for none.
    std::vector<NavigatorPictures*> pictures;          ///< +44 The navigators given to Load(). Owned.
    float figureAlpha;             ///< +5C 0 invisible to 1 solid, for the figure and the balloon at rest.
    int fade;                      ///< +60 0 none, 1 opening, 2 closing.
    int frame;                     ///< +64 Frames since #fade began, up to 10.
    int face;                      ///< +68 Expression, 0 to 5. 0 is the normal one. Only 0 and 3 blink.
    bool talking;                  ///< +6C A voice is playing.
    int blinkWait;                 ///< +70 Frames until the eyes close or open.
    bool blinking;                 ///< +74 The eyes are closed.
    int blinks;                    ///< +78 Counts up to the next double blink, which comes at 4.
    int mouthWait;                 ///< +7C Frames until the mouth opens or closes. Runs on without a voice.
    bool mouthClosed;              ///< +80 The mouth is closed.
    int mouthMoves;                ///< +84 Counts up to the next longer pause, which comes above 5.
};
/** The program's only navigator window, or NULL before CreateTalker(). NavigatorOfGame() is the same function. */
NavigatorWindow* Talker();
/** Makes the navigator window. Called once when the program starts. */
void CreateTalker();
/** Frees the navigator window. Called when the program ends. */
void DeleteTalker();

/**
 * Lists the navigators who speak as long as the player has not chosen one.
 *
 * The catalog marks them in NavigatorData::gift: 1 for Japan only, 2 for every region. Called once when the program
 * starts.
 * @quirk The list has 8 places, and the original writes past its end if there are more. Ours stops.
 */
void ListGuides();
/**
 * A random one of the navigators from ListGuides().
 * @return Navigator id. 1 when the list is empty.
 * @callers SayWelcome()
 */
int RandomGuide();
/**
 * The navigator who speaks when the player has not chosen one.
 *
 * It is the next one of ListGuides() after each turn of the attract loop, in Japan beginning with navigator 33.
 * @return Navigator id. 1 when the list is empty.
 */
int GuestNavigator();
/**
 * Whether a navigator has a voice in this region.
 *
 * Without one the screens only have the common lines said, #VOICE_SYSTEM. The working name is misleading: the answer
 * can be yes in Japan too.
 * @param navigator  Navigator id.
 * @return False also for an unknown id.
 */
bool SpeaksAbroad(int navigator);

/**
 * The screen for the kind of game. 300 bytes.
 *
 * It has four cards one above the other: solo, linked cabinets, event and tutorial. The result is
 * CGameData::controllers. CGameTask starts it after the customize screen, and again after the tutorial. The cards for
 * linked and event games need a second cabinet or the server, so in our program they stay closed.
 */
class CSelectGameTask : public CSeqTaskBase {
public:                            // 300 bytes
    /** Sets nothing up, that is done by Init(). */
    CSelectGameTask();
    /** Does nothing, that is done by Term(). */
    // EXTERN: GC471 0x004452a0 ??_GCSelectGameTask@@UAEPAXI@Z
    virtual ~CSelectGameTask();
    /** Requests the movie of the settings file. */
    virtual void Init();
    /**
     * Prepares the player's navigator and the event's picture, then runs the script.
     *
     * Waits for the event's picture, but not for the navigator's.
     */
    virtual void Update();
    /**
     * Draws the movie, the event's picture in front of it and the navigator behind it.
     *
     * The event's picture appears in 9 frames. When the screen closes it moves out to the left in the same time.
     */
    virtual void Draw();
    /** Stops the navigator's voice and drops the event's picture. */
    virtual void Term();
    /**
     * Whether the finished task can be removed.
     * @return 1 when it has no child task and the event's picture is not being loaded, otherwise 0.
     */
    virtual int NoChildren();
    /** Ends the screen, same as CSeqTaskBase::Close(). */
    virtual void Close();
    /** Settings file of the screen: `selectgame.cfg` in Japan, `selectgame_eng.cfg` elsewhere. */
    virtual const char* ConfigPath();
    /**
     * Brings the booster guide back when the question about the tutorial has closed.
     * @param clip   Clip that reached the label.
     * @param frame  Frame with the label.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    char movieFile[128];           ///< +A4 Path of the movie, from the first row of `MovieList`.
    int step;                      ///< +124 Step of Update() before the script starts: 0 navigator, 2 begin with the
                                   ///< event's picture, 3 wait for it, 4 start the script. 1 is not used.
    ResourceBoostTexture* eventPicture;                ///< +128 EventInfo::background, shown while the cursor is on the
                                                       ///< event. NULL without an event that can be played.
};
