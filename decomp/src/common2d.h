/**
 * @file
 * What all menus share on the screen: the common movie with header, footer, timer, coin prompt and pop-ups.
 *
 * CCommon2DTask runs all the time and owns one movie, `common.rvb`. Every part of it is a clip that waits hidden
 * until somebody plays a label such as `jf_head_fi`. The parts with a memory of their own are panels, see
 * CCommonPanel. Everything else is a pair of functions such as CCommon2DTask::ShowFoot() and
 * CCommon2DTask::HideFoot().
 *
 * This file also has the how-to-play movie, the movie manager and the draw list, because the original kept them
 * close together.
 *
 * Words used here:
 * - **Label**: a named frame of a movie. Playing one means that its clip goes there and runs on. Names that begin
 *   with `jf_` are for the program to play, names that begin with `tg_` tell the program that the clip got there.
 * - **Depth**: order in the draw list. Larger numbers are drawn later, so they are in front. The song has 500, the
 *   tunnel 600, the navigator 1200, the movies of the screens 1300, their pictures 1400, the common movie 1800 and
 *   the pictures on its panels 1900.
 */
#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include "text.h"
#include "anim.h"
#include "task.h"
#include "game.h"
#include "d3dx.h"
#include "sprite.h"

/**
 * An object that deletes itself when nobody holds it any more. 8 bytes.
 *
 * Only the panels are made this way. Ref counts for them.
 */
class CRefCountObj {
public:
    /** Starts with a count of 0. The first Ref makes it 1. */
    CRefCountObj();
    /** Does nothing itself. Virtual, so that Release() frees the whole panel. */
    virtual ~CRefCountObj();
    /** Counts one more holder. Called by Ref. */
    void AddRef();
    /** Counts one holder less, and deletes the object when none is left. Called by Ref. */
    void Release();

    int count;                     ///< +04 Number of holders.
};

/**
 * Counted reference to a CRefCountObj. 4 bytes.
 *
 * CCommon2DTask holds its panels with it.
 * @tparam T  The class it points to.
 */
template <class T> class Ref {
public:
    /** Holds nothing. */
    Ref() throw() : object(0) {}
    /**
     * Holds nothing. This is what `credit = 0` uses.
     * @param none  Always 0.
     */
    Ref(int none) : object(0) {}
    /**
     * Holds an object and counts itself.
     * @param newObject  The object, or NULL.
     */
    Ref(T* newObject) : object(newObject)
    {
        if (object) {
            object->AddRef();
        }
    }
    /** Lets go. Deletes the object if this was its last holder. */
    ~Ref()
    {
        if (object) {
            object->Release();
        }
    }
    /**
     * Lets go of the old object and holds the other's.
     * @param other  Where the new object comes from.
     * @return This reference.
     */
    Ref& operator=(const Ref& other)
    {
        if (object) {
            object->Release();
            object = 0;
        }
        object = other.object;
        if (object) {
            object->AddRef();
        }
        return *this;
    }
    /** The object, or NULL. */
    T* operator->() const { return object; }

    T* object;                     ///< The object, or NULL.
};

/**
 * A text field of a movie, `Anim::EditField` in the library.
 *
 * TextFieldPtr also uses this type for plain clips. Then SetText() must not be called.
 */
class TextField : public Anim::Instance {
public:
    /**
     * Changes the text. Our program answers with its own movie player, `port/flow/movies.cpp`.
     * @param text  New text in Shift-JIS, copied. NULL empties the field.
     */
    // EXTERN: GC471 0x004dbfe0
    void SetText(const char* text);
};

/**
 * Counted reference to a clip or text field of a movie. 4 bytes.
 *
 * The same code as MoviePtr and HookRef, which is why they share addresses.
 */
class TextFieldPtr {
public:
    /** Holds nothing. */
    // EXTERN: GC471 0x00432440 ??0TextFieldPtr@@QAE@XZ
    TextFieldPtr() throw();
    /**
     * Holds a field and counts itself.
     * @param newField  The field, or NULL.
     */
    // EXTERN: GC471 0x004345e0 ??0TextFieldPtr@@QAE@PAVTextField@@@Z
    TextFieldPtr(TextField* newField);
    /** Lets go of the field. */
    // EXTERN: GC471 0x004330a0
    ~TextFieldPtr();
    /**
     * Lets go of the old field and holds another.
     * @param newField  The field, or NULL.
     * @return This reference.
     * @callers CPanel_Credit::Setup(), CPanel_Headphone::Setup(), CPanel_Time::Setup(), BeginEntry()
     */
    // EXTERN: GC471 0x004497c0
    TextFieldPtr& operator=(TextField* newField);
    /** The field, or NULL. */
    // EXTERN: GC471 0x0040b760
    TextField* Get();
    /** Whether it holds a field. False when the movie had none at the path that was asked for. */
    // EXTERN: GC471 0x00405b00
    bool Valid();

    TextField* field;              ///< The field, or NULL.
};

/**
 * One part of the common movie that needs a memory of its own. 76 bytes.
 *
 * CCommon2DTask::Init() makes one object of each kind, CCommon2DTask::Update() calls Setup() once the movie is loaded.
 * From then on the task passes on Update(), Draw() and every label of every movie. The parts outside this class call
 * Show() and Hide(), for example `Common2D()->time->Show()`.
 *
 * This class only plays one label to show the part and one to hide it.
 */
class CCommonPanel : public CRefCountObj, public Anim::IFrameLabelHandler {
public:                            // 76 bytes
    /** Makes a hidden panel without a movie. */
    CCommonPanel();
    /** Lets go of the movie. */
    virtual ~CCommonPanel();
    /**
     * Connects the panel with the loaded movie. The panel counts as hidden afterwards.
     * @param newMovie      The common movie.
     * @param newShowLabel  Label that Show() plays. NULL for a panel that plays its labels itself.
     * @param newHideLabel  Label that Hide() plays, or NULL.
     */
    virtual void Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel);
    /** Called in every frame, also while hidden. Does nothing here. */
    // EXTERN: GC471 0x0040c9b0 ?Update@CCommonPanel@@UAEXXZ
    virtual void Update();
    /** Called in every frame, also while hidden, to add pictures that the movie does not have. Does nothing here. */
    // EXTERN: GC471 0x0040c9b0 ?Draw@CCommonPanel@@UAEXXZ
    virtual void Draw();
    /** Plays the show label, unless the panel is already shown. */
    virtual void Show();
    /** Plays the hide label, unless the panel is already hidden. */
    virtual void Hide();
    /** Whether Show() was called and Hide() was not. The clip may still be moving. */
    virtual bool IsShown();
    /**
     * Hears that a clip has reached a label. Does nothing here.
     * @param clip   The clip.
     * @param frame  The frame with the label. Anim::Frame::name is its first label.
     */
    // EXTERN: GC471 0x0042b090 ?OnFrameLabel@CCommonPanel@@UAEXPAVInstance@Anim@@PAVFrame@3@@Z
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    MoviePtr movie;                ///< +0C The common movie. Empty before Setup().
    std::string showLabel;         ///< +10 Label that Show() plays. Empty for none.
    std::string hideLabel;         ///< +2C Label that Hide() plays. Empty for none.
    bool shown;                    ///< +48 The panel is shown.
};

/**
 * The credit text in the footer, as others see it. The panel itself is CPanel_Credit.
 *
 * The two functions move the whole footer, not only the text.
 */
class IPanel_Credit : public CCommonPanel {
public:
    /**
     * Hides the footer after a wait. From then on it only appears for 3.5 seconds when the credit text changes.
     *
     * CGameTotalTask::Update() calls it with 0 when a game starts.
     * @param seconds  How long the footer still stays, in seconds. 0 hides it in the next frame.
     */
    virtual void ShowFor(float seconds) = 0;
    /**
     * Shows the footer after a wait, and leaves it there.
     *
     * CGameTotalTask::Update() calls it with 0 when a game is over.
     * @param seconds  How long to wait, in seconds. 0 shows it in the next frame.
     */
    virtual void HideFor(float seconds) = 0;
};
/** The timer in the header, as others see it. The panel itself is CPanel_Time. It does not count by itself. */
class IPanel_Time : public CCommonPanel {
public:
    /**
     * Puts a number on the timer. The screens call it in every frame with their own time left.
     * @param seconds   Whole seconds left, shown with two digits.
     * @param sound     Whether the last seconds tick.
     * @param loudFrom  From this number down to 0, every new number plays `SE_TIME_FIX`. Most screens give 5,
     *                  song select gives 10.
     */
    virtual void Set(int seconds, bool sound, int loudFrom) = 0;
    /** Empties the timer. */
    virtual void Clear() = 0;
    /** The number last given to Set(), 0 after Clear(). Nothing in the decompiled source calls it. */
    virtual int Seconds() = 0;
};
/** The icon that tells whether the online service answers. The panel itself is CPanel_NetOut. */
class IPanel_NetOut : public CCommonPanel {
};
/** The icon that tells whether other cabinets are connected. The panel itself is CPanel_NetIn. */
class IPanel_NetIn : public CCommonPanel {
};
/** The volume display of the headphones. The panel itself is CPanel_Headphone. */
class IPanel_Headphone : public CCommonPanel {
};
/**
 * The window "You got a new ...", as others see it. The panel itself is CPanel_Present.
 *
 * Call one of the three Set functions first, then Show().
 */
class IPanel_Present : public CCommonPanel {
public:
    /**
     * Chooses something the player now owns.
     * @param kind  1 avatar, 2 player title, 3 navigator. Other numbers change neither text nor picture.
     * @param id    Its id.
     */
    virtual void SetItem(int kind, int id) = 0;
    /**
     * Chooses the text "EXTRA mode is unlocked", with the jacket of the song.
     * @param id  Not an id: a pointer to the song's CSelectMusicInformation, as a number. Kept, not owned. 0 draws no
     *            jacket.
     */
    virtual void SetExtra(int id) = 0;
    /**
     * Chooses the text "difficulty ... is unlocked", without a picture.
     * @param level  The new highest level, up to 15.
     */
    virtual void SetDifficulty(int level) = 0;
    /** Whether the window is open and may be closed again. */
    virtual bool Ready() = 0;
};
/** The window with the presents of a new card, as others see it. The panel itself is CPanel_NewEntryBonus. */
class IPanel_NewEntryBonus : public CCommonPanel {
public:
    /**
     * Chooses the present. Call it before Show().
     * @param kind   0 coins (GC, the game's own money), 1 a song.
     * @param id     Not an id: a pointer to the loaded picture, as a number. MenuPicture for coins,
     *               CSelectMusicInformation for a song. Kept, not owned.
     * @param value  Number of coins, or the id of the song.
     */
    virtual void SetBonus(int kind, int id, int value) = 0;
    /** Whether the window is open and may be closed again. */
    virtual bool Ready() = 0;
};
/**
 * The chooser for short messages between linked cabinets, as others see it. The panel itself is CPanel_Message.
 *
 * Shown while players gather and on their result screen. Our program plays alone and never shows it.
 */
class IPanel_Message : public CCommonPanel {
public:
    /**
     * Forgets all messages and reads which ones the player owns. Call it before Show().
     * @param result  True for the places of the result screen, false for those of the screen where players gather.
     */
    virtual void Reset(bool result) = 0;
    /**
     * Writes the texts above and below the chosen message, its two neighbors in the list.
     *
     * The chosen one is a picture, see CPanel_Message::Draw(). Despite the name, no player's name is involved.
     */
    virtual void UpdateNames() = 0;
    /**
     * Copies a text and shortens it if it is longer than 26 bytes.
     *
     * A long one keeps at most 24 bytes, never half a character, and gets two dots.
     * @param[out] out  Room for the whole text, not only for the short one.
     * @param text      Text in Shift-JIS.
     */
    virtual void CutText(char* out, const char* text) = 0;
};
/**
 * Draws lots for whose song is played, as others see it. The panel itself is CPanel_Roulette.
 *
 * Only for linked cabinets. In song select the order is Reset(), Show(), SetJacket(), Start(), then Hide() once
 * Finished() says so.
 */
class IPanel_Roulette : public CCommonPanel {
public:
    /**
     * Decides the winner and puts the players' names on the panel.
     *
     * All cabinets get the same winner because they share the seed. The order is made of five rounds, and in each round
     * every player has one turn. The number of the current song picks the place in that order.
     * @param seed  The seed that the linked cabinets share.
     * @return Number of the winning player, from 0. Always 0 after the last of the five rounds.
     * @effects Sets the seed of `rand()`, and sets it again from the clock at the end.
     */
    virtual int Reset(unsigned seed) = 0;
    /**
     * Gives a player's wish its picture.
     * @param player  Player number, 0 to 3. Others are ignored.
     * @param jacket  Not a Texture: the song's CSelectMusicInformation. Kept, not owned. NULL draws none.
     */
    virtual void SetJacket(int player, Texture* jacket) = 0;
    /** Starts the lights. Does nothing while the panel is hidden. */
    virtual void Start() = 0;
    /** Whether the winner has been shown for a second. Also true while the panel is hidden. */
    virtual bool Finished() = 0;
    /** Whether the panel is open, so that Start() may be called. False while it is hidden. */
    virtual bool Ready() = 0;
};

/**
 * The credit text in the footer. 152 bytes.
 *
 * Also moves the footer in and out: always there while nobody plays, and in a game only when a coin falls.
 *
 * Nothing calls Show() or Hide(), and the panel has no labels.
 */
class CPanel_Credit : public IPanel_Credit {
public:
    /** Makes a panel that is not connected yet, see Setup(). */
    CPanel_Credit();
    /**
     * Finds the text field.
     * @param newMovie      The common movie.
     * @param newShowLabel  NULL.
     * @param newHideLabel  NULL.
     */
    virtual void Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel);
    /**
     * Writes CCoin::Text() into the footer when it has changed, and moves the footer when #wait is over.
     *
     * A new text also brings the footer back for 3.5 seconds if #hides is set.
     */
    virtual void Update();
    /**
     * Sets #hides and starts the wait, see IPanel_Credit::ShowFor().
     * @param seconds  Seconds until the footer goes away.
     */
    virtual void ShowFor(float seconds);
    /**
     * Clears #hides and starts the wait, see IPanel_Credit::HideFor().
     * @param seconds  Seconds until the footer appears.
     */
    virtual void HideFor(float seconds);

    TextFieldPtr field;            ///< +4C Field for the text, `txt_foot_credit`.
    char last[64];                 ///< +50 Text that is shown now. Empty at first.
    bool hides;                    ///< +90 After the wait the footer hides, otherwise it appears.
    float wait;                    ///< +94 Seconds until the footer moves. -1 when nothing is planned.
};

/**
 * The volume display of the headphones. 84 bytes.
 *
 * Appears by itself and stays for 3.5 seconds. Our program has no volume knob, so it never appears there.
 */
class CPanel_Headphone : public IPanel_Headphone {
public:
    /** Makes a panel that is not connected yet, see Setup(). */
    CPanel_Headphone();
    /**
     * Finds the bar and chooses the icon with or without sound.
     * @param newMovie      The common movie.
     * @param newShowLabel  NULL.
     * @param newHideLabel  NULL.
     */
    virtual void Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel);
    /**
     * Shows the volume for 3.5 seconds after the knob was used, see HeadphoneChanged().
     *
     * The bar rises 2 pixels per percent, plus 1 pixel if the volume is not 0.
     */
    virtual void Update();

    TextFieldPtr mask;             ///< +4C The clip that covers the bar, `imc_hp_mask`. Moved up to show more of it.
    float wait;                    ///< +50 Seconds the display still stays. -1 when hidden.
};

/**
 * The chooser for short messages between linked cabinets. 128 bytes.
 *
 * The lever moves through the player's messages, a button sends one. Below it, each player's last message shows for 3
 * seconds. What the pictures need is not in the object but in variables of `common2d.cpp`, because the draw function
 * gets no argument.
 */
class CPanel_Message : public IPanel_Message {
public:
    /** Leaves everything unset. Reset() must come before Show(). */
    CPanel_Message();
    /**
     * Reads lever and buttons, sends the chosen message, and collects the messages of all players.
     *
     * Input counts only after the movie has come to rest. After a message was sent, that takes a second.
     * This machine's player always has the first place, the others follow in their order. Nothing happens while hidden.
     */
    virtual void Update();
    /** Has the pictures of the messages drawn over the movie, at depth 1900. */
    virtual void Draw();
    /** Opens the chooser with the first message chosen. Stays closed if the player owns no message. */
    virtual void Show();
    /** Closes the chooser and throws away the messages of all players. */
    virtual void Hide();
    /**
     * Allows input when the movie has come to rest, and shows a player's message once its place is open.
     * @param clip   The clip. Not used.
     * @param frame  The frame with the label, `tg_msg_...` or `tg_send_start_pl1` to `tg_send_start_pl4`.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);
    /**
     * Starts afresh with the messages that the player owns, see IPanel_Message::Reset().
     *
     * Takes for granted that there is at least one. CNesysCommTask::ListMessages() falls back to the messages that
     * everybody has.
     * @param newResult  True on the result screen.
     */
    virtual void Reset(bool newResult);
    /** Writes the texts above and below the chosen message. */
    virtual void UpdateNames();
    /**
     * Copies a text and shortens a long one, see IPanel_Message::CutText().
     * @param[out] out  Room for the whole text.
     * @param text      Text in Shift-JIS.
     */
    virtual void CutText(char* out, const char* text);
    /**
     * Whether a byte is the first of a Shift-JIS character of two bytes.
     * @param c  The byte.
     * @return 1 for 0x81 to 0x9F and 0xE0 to 0xFC, otherwise 0.
     * @callers CutText()
     */
    int IsLeadByte(unsigned char c);

    int selected;                  ///< +4C Place of the chosen message in #messages.
    int count;                     ///< +50 Number of #messages.
    std::vector<int> messages;     ///< +54 Ids of the messages the player owns, at most 10.
    float stay;                    ///< +6C Seconds until the next message can be sent. 0 when free.
    float shownFor[4];             ///< +70 Seconds each message still stays, by place on the screen. 0 for none.
};

/**
 * The icon that tells whether the online service answers, NESYS in the original's labels. 84 bytes.
 *
 * While offline it also runs a line of text across the screen and keeps the card reader off. Our program plays the
 * server itself, so it is always online.
 */
class CPanel_NetOut : public IPanel_NetOut {
public:
    /** Makes a panel that is not connected yet, see Setup(). */
    CPanel_NetOut();
    /**
     * Prepares the offline text as an announcement of rank 4.
     * @param newMovie      The common movie.
     * @param newShowLabel  `jf_nesys_off`.
     * @param newHideLabel  `jf_nesys_xxx`, no icon.
     */
    virtual void Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel);
    /**
     * Follows CGameData::online with the icon, the announcement and the card reader. Does nothing while hidden.
     * @effects While offline, breaks off the reading of a card in every frame. So no card can be used then.
     */
    virtual void Update();
    /** Shows the icon in its present state. Called by CNoticeTask::Init(), and it stays from then on. */
    virtual void Show();

    bool online;                   ///< +4C State that the icon shows.
    int message;                   ///< +50 Number of the offline text, from CCommon2DTask::AddAnnouncement().
};

/**
 * The icon that tells whether other cabinets are connected. 80 bytes.
 *
 * In our program there are none, so it always shows "off".
 */
class CPanel_NetIn : public IPanel_NetIn {
public:
    /** Makes a panel that is not connected yet, see Setup(). */
    CPanel_NetIn();
    /**
     * Connects the panel with the movie.
     * @param newMovie      The common movie.
     * @param newShowLabel  `jf_local_off`.
     * @param newHideLabel  `jf_local_xxx`, no icon.
     */
    virtual void Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel);
    /** Follows CGameData::linked. Nothing while hidden. */
    virtual void Update();
    /** Shows the icon in its present state. Called by CNoticeTask::Init(), and it stays from then on. */
    virtual void Show();

    bool online;                   ///< +4C State that the icon shows: other cabinets are connected.
};

/**
 * The window with the presents of a new card: coins and songs. 76 bytes.
 *
 * CCustomTask shows one after the other. What is shown lies in `bonus` in `common2d.cpp`, not in the object.
 */
class CPanel_NewEntryBonus : public IPanel_NewEntryBonus {
public:
    /** Makes a panel that is not connected yet, see Setup(). */
    CPanel_NewEntryBonus();
    /**
     * Connects the panel with the movie and forgets the present.
     * @param newMovie      The common movie.
     * @param newShowLabel  `jf_prsnnew_start`.
     * @param newHideLabel  `jf_prsnnew_end`.
     */
    virtual void Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel);
    /** Has the picture drawn over the movie, at depth 1900, while the window is open. */
    virtual void Draw();
    /** Opens the window and writes its text, in Japanese or English, see Region(). */
    virtual void Show();
    /**
     * Notes that the window is open.
     * @param clip   The clip. Not used.
     * @param frame  The frame with the label. `tg_prsnnew_start` is the one that counts.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);
    /**
     * Chooses the present, see IPanel_NewEntryBonus::SetBonus().
     * @param kind   0 coins, 1 a song.
     * @param id     Pointer to the picture, as a number.
     * @param value  Number of coins, or the id of the song.
     */
    virtual void SetBonus(int kind, int id, int value);
    /** Whether the window is open and may be closed again. */
    virtual bool Ready();
};

/**
 * The window "You got a new ...": an avatar, title or navigator, the EXTRA chart of a song, or a higher level. 76 bytes.
 *
 * CCustomTask shows it for presents, CResultTask for EXTRA and for levels. What is shown lies in `presentItem` in
 * `common2d.cpp`, not in the object.
 */
class CPanel_Present : public IPanel_Present {
public:
    /** Makes a panel that is not connected yet, see Setup(). */
    CPanel_Present();
    /**
     * Connects the panel with the movie and forgets the present.
     * @param newMovie      The common movie.
     * @param newShowLabel  `jf_prsn_start`.
     * @param newHideLabel  `jf_prsn_end`.
     */
    virtual void Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel);
    /** Has the picture drawn over the movie, at depth 1900, while the window is open. */
    virtual void Draw();
    /**
     * Opens the window and writes its text, in Japanese or English, see Region().
     * @quirk The English text for an avatar has a spelling mistake: "You got a new avater".
     */
    virtual void Show();
    /**
     * Notes that the window is open.
     * @param clip   The clip. Not used.
     * @param frame  The frame with the label. `tg_prsn_start` is the one that counts.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);
    /**
     * Chooses something the player now owns.
     * @param kind  1 avatar, 2 player title, 3 navigator.
     * @param id    Its id.
     */
    virtual void SetItem(int kind, int id);
    /**
     * Chooses the text about the EXTRA chart, see IPanel_Present::SetExtra().
     * @param id  Pointer to the song's CSelectMusicInformation, as a number. 0 draws no jacket.
     */
    virtual void SetExtra(int id);
    /**
     * Chooses the text about a new highest level.
     * @param level  The level.
     */
    virtual void SetDifficulty(int level);
    /** Whether the window is open and may be closed again. */
    virtual bool Ready();
};

/**
 * Draws lots for whose song is played, between linked cabinets. 92 bytes.
 *
 * A light runs over the players' panels and stops at the winner. The winner is already decided in Reset(), the light
 * only leads there.
 */
class CPanel_Roulette : public IPanel_Roulette {
public:
    /** Leaves everything unset. Reset() must come before Show(). */
    CPanel_Roulette();
    /**
     * Moves the light, see #step. Nothing happens while hidden.
     * @effects Plays `SE_SELECT_MOVE` for every move of the light.
     */
    virtual void Update();
    /** Has the jackets drawn over the movie, at depth 1900. */
    virtual void Draw();
    /**
     * Lets the jackets fade in when the panel is open.
     * @param clip   The clip. Not used.
     * @param frame  The frame with the label. `tg_mselect_start` is the one that counts.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);
    /**
     * Decides the winner and writes the players' names, see IPanel_Roulette::Reset().
     * @param seed  The seed that the linked cabinets share.
     * @return Number of the winning player, from 0.
     */
    virtual int Reset(unsigned seed);
    /**
     * Gives a player's wish its picture.
     * @param player  Player number, 0 to 3.
     * @param jacket  Really the song's CSelectMusicInformation, see IPanel_Roulette::SetJacket().
     */
    virtual void SetJacket(int player, Texture* jacket);
    /** Starts the lights. Does nothing while the panel is hidden. */
    virtual void Start();
    /** Whether the winner has been shown for a second. Also true while the panel is hidden. */
    virtual bool Finished();
    /** Whether the panel is open. False while it is hidden. */
    virtual bool Ready();
    /**
     * Lights one player's panel.
     * @param player  Player number, from 0.
     * @callers Update()
     */
    void Light(int player);

    int winner;                    ///< +4C Number of the player whose song is played, from 0.
    int step;                      ///< +50 0 waits for Start(), 1 and 2 wait half a second each, 3 moves the light, 4
                                   ///< waits half a second before the winner is shown, 5 shows it for a second, 6
                                   ///< finished.
    float time;                    ///< +54 Seconds since the step or the last move of the light began.
    int turns;                     ///< +58 Moves of the light so far, one every 0.05 seconds. It stops at the winner
                                   ///< after more than 20.
};

/**
 * The timer in the header. 84 bytes.
 *
 * Only shows a number. Each screen counts down for itself.
 */
class CPanel_Time : public IPanel_Time {
public:
    /** Makes a panel that is not connected yet, see Setup(). */
    CPanel_Time();
    /**
     * Finds the text field and empties it.
     * @param newMovie      The common movie.
     * @param newShowLabel  `jf_time_on`.
     * @param newHideLabel  `jf_time_off`.
     */
    virtual void Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel);
    /**
     * Puts a number on the timer, see IPanel_Time::Set(). Does nothing if it is the number already there.
     * @param newSeconds  Whole seconds left.
     * @param sound       Whether the last seconds tick.
     * @param loudFrom    First number that ticks.
     * @quirk Right after Clear() a 0 is not shown and does not tick, because Clear() leaves #seconds at 0.
     */
    virtual void Set(int newSeconds, bool sound, int loudFrom);
    /** Empties the timer. */
    virtual void Clear();
    /** The number last given to Set(), 0 after Clear(). */
    virtual int Seconds();

    TextFieldPtr field;            ///< +4C Field for the number, `txt_head_time`.
    int seconds;                   ///< +50 Number that is shown. 0 also when the timer is empty.
};

/**
 * A line of text that runs across the screen from right to left. 52 bytes.
 *
 * CCommon2DTask makes one for every announcement.
 */
class RunningText {
public:
    /** Makes an empty line. Setup() must follow. */
    RunningText();
    /** Frees the picture of the text. */
    ~RunningText();
    /**
     * Draws the text into a picture and puts it just outside the right edge.
     * @param text      The text.
     * @param font      Name of the font in Windows.
     * @param size      Height of the letters, in pixels.
     * @param newY      Upper edge, in pixels.
     * @param newSpeed  Pixels per frame.
     * @param newColor  Color of the text and its outline, ARGB.
     * @param newBack   Color of the band behind the text, ARGB. Alpha 0 draws none.
     * @effects Sets #ready if the picture could be made. If not, nothing is ever drawn.
     * @callers CCommon2DTask::SetAnnouncementWide(), CCommon2DTask::AddAnnouncementWide()
     */
    void Setup(const wchar_t* text, const wchar_t* font, int size, int newY, float newSpeed, D3DCOLOR newColor, D3DCOLOR newBack);
    /**
     * Puts the text back outside the right edge.
     * @callers Draw(), CCommon2DTask::Update()
     */
    void Restart();
    /**
     * Draws the text and its band and moves it on. Starts again when it has left the screen on the left.
     *
     * Draws at once, not through the draw list. Neither draws nor moves during a song, see TextCovered().
     * @callers CCommon2DTask::Update()
     */
    void Draw();

    CFontTexture image;            ///< Picture of the text.
    bool ready;                    ///< +1C The picture could be made.
    float x;                       ///< +20 Left edge of the text, in pixels.
    float y;                       ///< +24 Upper edge of text and band, in pixels.
    float speed;                   ///< +28 Pixels per frame, to the left.
    D3DCOLOR color;                ///< +2C Color of the text, ARGB.
    D3DCOLOR back;                 ///< +30 Color of the band behind the text, as wide as the screen. Alpha 0 for none.
};

/** Special number for the texts of CCommon2DTask::ShowControls(). */
enum {
    GUIDE_NONE = 0                 ///< Leaves this part of the guide as it is.
};

/**
 * One entry in the list of running texts. 12 bytes.
 *
 * Its place in CCommon2DTask::announcements is its number. An entry is never removed from the list, only emptied.
 */
struct Announcement {
    int rank;                      ///< Importance. Of all that are switched on, the lowest is shown. In use: 1 closed,
                                   ///< 2 closing soon, 3 state of the network, 4 offline, 5 news from the server.
    int on;                        ///< +04 1 when it wants to be shown.
    RunningText* text;             ///< +08 The text, owned. NULL after CCommon2DTask::DropAnnouncement().
};

/** States of CCommon2DTask and CTutorial2DTask. 0 before Init(). */
enum {
    COMMON_LOADING = 1,            ///< The movie is being loaded.
    COMMON_READY = 2               ///< The movie is there. Only now do the functions of the task do anything.
};

/**
 * Owns the common movie: header, footer, coin prompt, booster guide, signs and the panels. 164 bytes.
 *
 * Runs from startup to the end of the program, with priority 800, after all screens. Common2D() finds it.
 *
 * The Show and Hide functions only play a label and note the state, so calling one twice does no harm. Before
 * #COMMON_READY they do nothing at all. The original's error screen (`MainStep`) hides everything first.
 */
class CCommon2DTask : public gw::GWTask, public Anim::IFrameLabelHandler {
public:                            // 164 bytes
    /** Makes the task known to Common2D(). */
    CCommon2DTask();
    /** Makes Common2D() return NULL again. */
    virtual ~CCommon2DTask();
    /** Makes all panels, starts to load the movie, and asks the movie manager for the labels of all movies. */
    virtual void Init();
    /**
     * Connects the panels once the movie is loaded. After that, updates them, the coin prompt and the running text.
     *
     * Of the announcements that are switched on, the one with the lowest Announcement::rank runs. With equal ranks it
     * is the older one. Another one begins at the right edge, the same one goes on where it was.
     *
     * @quirk The running text is drawn here and not in Draw(), straight to the device.
     */
    virtual void Update();
    /** Puts the movie into the draw list at depth 1800, and lets the panels add their pictures. */
    virtual void Draw();
    /** Frees panels, movie and announcements. */
    virtual void Term();
    /**
     * Passes a label on to every panel.
     * @param clip   The clip that reached it. Of any movie, not only the common one.
     * @param frame  The frame with the label.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    /** #COMMON_LOADING or #COMMON_READY, 0 before Init(). Startup waits for it. */
    int State();
    /** Moves the header in and switches the line on, see LineOn(). Called once, at the end of startup. */
    void ShowHead();
    /** Moves the header out. Only the original's error screen does that. */
    void HideHead();
    /**
     * Switches the line on (`jf_line_on`).
     *
     * Only the attract loop's movie player needs it by itself, which is not decompiled. It switches the line off
     * while it plays.
     * @unsure Which line this is. The source only has the names of the labels.
     */
    void LineOn();
    /** Switches the line off (`jf_line_off`), see LineOn(). */
    void LineOff();
    /** Moves the footer in, with credits and version number. */
    void ShowFoot();
    /** Moves the footer out. */
    void HideFoot();
    /** Shows the sign "now loading". */
    void ShowNowLoading();
    /** Hides the sign "now loading". */
    void HideNowLoading();
    /** Shows the sign that says to wait for the other cabinets. */
    void ShowVersusWait();
    /** Hides the sign that says to wait for the other cabinets. */
    void HideVersusWait();
    /**
     * Would hide a second waiting sign, for online play.
     * @callers The original's error screen, `MainStep`
     * @quirk Never does anything: nothing in the original sets #onlineShown.
     */
    void EndOnlineWait();
    /**
     * Opens the booster guide, the pictures at the bottom that say what the boosters do.
     *
     * | Text | Label | Where it is used |
     * |---|---|---|
     * | 1 | `jf_ctrl_tx01a` | First part in most menus |
     * | 2 | `jf_ctrl_tx01b` | First part in the name entry |
     * | 3 | `jf_ctrl_tx02` | First part in the song list and the list of titles |
     * | 4 | `jf_ctrl_tx03` | |
     * | 5 | `jf_ctrl_tx04` | Middle part in the customize and song settings screens |
     * | 6 | `jf_ctrl_tx05` | Middle part in the song list |
     * | 7 | `jf_ctrl_tx06` | |
     * | 8 | `jf_ctrl_tx07` | |
     * | 9 | `jf_ctrl_tx13` | Second part in the rewards |
     * | 10 | `jf_ctrl_tx14b` | |
     * | 11 | `jf_ctrl_tx08` | Last or only part in most menus |
     * | 12 | `jf_ctrl_tx09` | Last or only part in the questions of the start screen and the name entry |
     * | 13 | `jf_ctrl_tx10` | Where a button goes on: before a song, results, rewards |
     * | 14 | `jf_ctrl_tx11` | |
     * | 15 | `jf_ctrl_tx14` | Alone, in the explanations of the rewards |
     *
     * @param layout  How many texts there are: 0 none, 1 to 3 that many, 4 to 6 also one to three but in the
     *                arrangement that the original calls "alone".
     * @param left    First text. #GUIDE_NONE leaves the old picture there.
     * @param middle  Second text, or #GUIDE_NONE.
     * @param right   Third text, or #GUIDE_NONE.
     * @param force   False does nothing while a guide is shown. True replaces it.
     * @unsure What the pictures say, and how "alone" looks. The source only has the names of the labels. Texts without
     *         a place in the table and layout 6 are used by no decompiled screen.
     */
    void ShowControls(int layout, int left, int middle, int right, bool force);
    /** Closes the booster guide. */
    void HideControls();
    /** Shows the sign for a demo. Called by WaitDemoSong() when the demo's song has begun. */
    void ShowDemo();
    /** Hides the sign for a demo. */
    void HideDemo();
    /**
     * Opens the coin prompt of the attract loop, unless it is open. UpdateInsert() decides what it says.
     * @param kind  Which arrangement: 0 for the title, 1 for the ranking, anything else for the other screens. The
     *              callers use 2.
     */
    void ShowInsert(int kind);
    /** Closes the coin prompt. */
    void HideInsert();
    /**
     * Brings the coin prompt up to date: play, insert coins with the number that is already in, or nothing outside
     * the opening hours.
     *
     * Also switches the tournament's text, in every frame. It shows if the operator has set the tournament mode
     * and no other cabinet is gathering players.
     * @param force  True writes it even if credits, coins and opening hours are as before.
     * @callers ShowInsert(), Update()
     */
    void UpdateInsert(bool force);
    /**
     * Shows the error screen, unless one is shown. Our program never does that, because it checks no hardware.
     *
     * Says the code, three lines about the error, the two values, the version, and on request the cabinet's name.
     * @param code    Error code, shown with three hexadecimal digits. Bits 8 to 11 are the kind and choose the text.
     * @param value   First value. `MainStep` gives the number of credits.
     * @param extra   Second value. `MainStep` gives the number of coins.
     * @param withId  Whether Machine::Name() stands behind the code, as 12 characters in a scrambled order.
     * @effects Plays `SE_ERROR_FIX`.
     * @callers `MainStep`, the original's main loop, which our program replaces
     */
    void ShowError(int code, int value, int extra, bool withId);
    /** Closes the error screen. `MainStep` does that when an operator's switch is pressed. */
    void HideError();

    /**
     * Adds a running text to the list, switched off.
     * @param rank   Importance, see Announcement::rank.
     * @param text   The text.
     * @param font   Name of the font in Windows.
     * @param size   Height of the letters, in pixels.
     * @param y      Upper edge, in pixels.
     * @param speed  Pixels per frame.
     * @param color  Color of the text, ARGB.
     * @param back   Color of the band behind it, ARGB. Alpha 0 draws none.
     * @return Its number, for the other functions. The original also has -1 for a lack of memory.
     * @callers AddAnnouncement()
     */
    int AddAnnouncementWide(int rank, const wchar_t* text, const wchar_t* font, int size, int y, float speed, D3DCOLOR color, D3DCOLOR back);
    /**
     * Adds a running text to the list, switched off.
     * @param rank   Importance, see Announcement::rank.
     * @param text   The text, in the code page of Windows. At most 1023 characters.
     * @param font   Name of the font in Windows.
     * @param size   Height of the letters, in pixels.
     * @param y      Upper edge, in pixels.
     * @param speed  Pixels per frame.
     * @param color  Color of the text, ARGB.
     * @param back   Color of the band behind it, ARGB. Alpha 0 draws none.
     * @return Its number, for the other functions.
     * @callers CPanel_NetOut::Setup(), BeginLoop(), and in the original also the coin box and `MainStep`
     * @quirk Tells Windows that its two buffers hold 2048 characters. They hold 1024, so a longer text writes behind
     *        them.
     */
    int AddAnnouncement(int rank, const char* text, const char* font, int size, int y, float speed, D3DCOLOR color, D3DCOLOR back);
    /**
     * Replaces a running text. It begins again at the right edge, and stays switched on or off as it was.
     * @param index  Its number. Must not be negative.
     * @param rank   Importance, see Announcement::rank.
     * @param text   The text.
     * @param font   Name of the font in Windows.
     * @param size   Height of the letters, in pixels.
     * @param y      Upper edge, in pixels.
     * @param speed  Pixels per frame.
     * @param color  Color of the text, ARGB.
     * @param back   Color of the band behind it, ARGB. Alpha 0 draws none.
     * @return 1, or 0 when there is no such number.
     * @callers SetAnnouncement()
     */
    int SetAnnouncementWide(int index, int rank, const wchar_t* text, const wchar_t* font, int size, int y, float speed, D3DCOLOR color, D3DCOLOR back);
    /**
     * Replaces a running text, see SetAnnouncementWide().
     * @param index  Its number. Must not be negative.
     * @param rank   Importance, see Announcement::rank.
     * @param text   The text, in the code page of Windows. At most 1023 characters, see the quirk of AddAnnouncement().
     * @param font   Name of the font in Windows.
     * @param size   Height of the letters, in pixels.
     * @param y      Upper edge, in pixels.
     * @param speed  Pixels per frame.
     * @param color  Color of the text, ARGB.
     * @param back   Color of the band behind it, ARGB. Alpha 0 draws none.
     * @return 1, or 0 when there is no such number.
     * @callers BeginLoop(), and in the original also the coin box
     */
    int SetAnnouncement(int index, int rank, const char* text, const char* font, int size, int y, float speed, D3DCOLOR color, D3DCOLOR back);
    /**
     * Frees a running text. Its number stays taken, so the other numbers stay as they are.
     * @param index  Its number. Must not be negative. Numbers past the end are ignored.
     * @callers CDemoLoopTask::~CDemoLoopTask(), BeginLoop()
     */
    void DropAnnouncement(int index);
    /**
     * Switches a running text on. Whether it is seen depends on its rank, see Update().
     * @param index  Its number. Must not be negative. Numbers past the end are ignored.
     */
    void ShowAnnouncement(int index);
    /**
     * Switches a running text off.
     * @param index  Its number. Must not be negative. Numbers past the end are ignored.
     */
    void HideAnnouncement(int index);
    /** Switches all running texts off. Only the original's error screen does that. */
    void HideAnnouncements();

    int state;                     ///< +2C #COMMON_LOADING or #COMMON_READY, 0 before Init().
    int headShown;                 ///< +30 1 while the header is shown.
    int footShown;                 ///< 1 while the footer is shown.
    int loadingShown;              ///< +38 1 while "now loading" is shown.
    int versusShown;               ///< +3C 1 while the sign about the other cabinets is shown.
    int onlineShown;               ///< +40 Meant for a second waiting sign. Always 0, see EndOnlineWait().
    int controlsShown;             ///< +44 1 while the booster guide is shown.
    int demoShown;                 ///< +48 1 while the demo sign is shown.
    int insertShown;               ///< +4C 1 while the coin prompt is shown.
    int errorShown;                ///< +50 1 while the error screen is shown.
    MoviePtr movie;                ///< +54 The common movie, `common.rvb` or outside Japan `common_eng.rvb`.
    std::vector<Announcement> announcements;           ///< +58 Running texts. The place in the list is the number.
    int current;                   ///< +70 Number of the running text that was shown last. -1 before the first.
    int lastCredits;               ///< +74 Credits in the coin prompt. -1 before the first look.
    int lastCoins;                 ///< +78 Coins in the coin prompt, towards the next credit. -1 before the first look.
    bool lastOpen;                 ///< +7C Whether it was within the opening hours when the prompt was written.
    Ref<IPanel_Credit> credit;     ///< +80 Credit text, and the footer's movements.
    Ref<IPanel_Time> time;         ///< +84 Timer in the header.
    Ref<IPanel_NetOut> netOut;     ///< +88 Icon of the online service.
    Ref<IPanel_NetIn> netIn;       ///< +8C Icon of the linked cabinets.
    Ref<IPanel_Headphone> headphone;                   ///< +90 Volume of the headphones.
    Ref<IPanel_Present> present;   ///< +94 Window "You got a new ...".
    Ref<IPanel_NewEntryBonus> newEntryBonus;           ///< +98 Window with the presents of a new card.
    Ref<IPanel_Message> message;   ///< +9C Messages between linked cabinets.
    Ref<IPanel_Roulette> roulette; ///< +A0 Lots for whose song is played.
};
/** The one CCommon2DTask, or NULL before startup has made it. Used by nearly every screen. */
CCommon2DTask* Common2D();

/**
 * The movie with the explanations of the tutorial song. 52 bytes.
 *
 * CGameMainTask::Update() starts it for the tutorial and ends it with the song. CTuneGameManager::UpdateTutorial()
 * turns the pages, by a fixed table of times.
 */
class CTutorial2DTask : public gw::GWTask, public Anim::IFrameLabelHandler {
public:                            // 52 bytes
    /** Makes the task known to Tutorial2D(). */
    CTutorial2DTask();
    /** Makes Tutorial2D() return NULL again. */
    virtual ~CTutorial2DTask();
    /** Starts to load the movie. */
    virtual void Init();
    /** Waits for the movie. Does nothing after that. */
    virtual void Update();
    /** Puts the movie into the draw list at depth 1300. */
    virtual void Draw();
    /** Frees the movie. */
    virtual void Term();
    /**
     * Ignores all labels.
     * @param clip   Not used.
     * @param frame  Not used.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    /** #COMMON_LOADING or #COMMON_READY, 0 before Init(). CGameMainTask::Update() begins the song at #COMMON_READY. */
    int State();
    /** Whether nothing is being loaded, so that the task may end. Called by CGameMainTask::NoChildren(). */
    bool Loaded();
    /**
     * Plays a label. Does nothing before the movie is loaded.
     * @param label  Place in `kTutorialLabels`, 0 to 18. Up to 15, an even number opens a page and the odd one behind
     *               it closes that page. 16 to 18 change the sign that tells whether the program or the player plays.
     * @callers CTuneGameManager::UpdateTutorial()
     */
    void Goto(int label);

    int state;                     ///< +2C #COMMON_LOADING or #COMMON_READY, 0 before Init().
    MoviePtr movie;                ///< +30 The movie, `tutorial.rvb` or outside Japan `tutorial_eng.rvb`.
};
/** The CTutorial2DTask, or NULL outside the tutorial. Called by CTuneGameManager::UpdateTutorial(). */
CTutorial2DTask* Tutorial2D();

/** Draws movies with Direct3D. A class of the movie library that is not decompiled. */
class MovieRenderer;
/** The movie player with two more functions of the library, see MoviePlayer. Only CMovieManager calls them. */
class MoviePlayerFull : public MoviePlayer {
public:
    /**
     * Tells the player what to draw with. Our program has only one renderer and does nothing here.
     * @param renderer  The renderer.
     * @callers CMovieManager::CMovieManager()
     */
    // EXTERN: GC471 0x004cba40
    void SetRenderer(MovieRenderer* renderer);
    /**
     * Sets a switch at +0C of the player. Our program does nothing here.
     * @param value  0 in the game.
     * @callers CMovieManager::CMovieManager()
     * @unsure What the switch does.
     */
    // EXTERN: GC471 0x00432a20
    void SetUnknown(int value);
};
/** Counted reference to the movie player. 4 bytes. Our program has one player and counts nothing. */
class MoviePlayerPtr {
public:
    /** Holds nothing. */
    // EXTERN: GC471 0x00432440
    MoviePlayerPtr() throw();
    /** Lets go of the player. */
    // EXTERN: GC471 0x004328b0
    ~MoviePlayerPtr();
    /**
     * Holds the other's player.
     * @param other  Where the player comes from.
     * @return This reference.
     * @callers CMovieManager::Draw()
     */
    // EXTERN: GC471 0x00432780
    MoviePlayerPtr& operator=(const MoviePlayerPtr& other);
    /** Makes a player and holds it. Returns it too. Called by CMovieManager::CMovieManager(). */
    // EXTERN: GC471 0x004327d0
    MoviePlayerFull* Make();
    /** The player. */
    // EXTERN: GC471 0x0040b760
    MoviePlayerFull* Get();
    MoviePlayerFull* player;       ///< The player, or NULL.
};
/** Counted reference to a MovieRenderer. 4 bytes. Always empty in our program. */
class MovieRendererPtr {
public:
    /** Holds nothing. */
    // EXTERN: GC471 0x00432440
    MovieRendererPtr() throw();
    /** Lets go of the renderer. */
    // EXTERN: GC471 0x00406e10
    ~MovieRendererPtr();
    /**
     * Holds the other's renderer.
     * @param other  Where the renderer comes from.
     * @return This reference.
     * @callers CMovieManager::CMovieManager(), CMovieManager::Draw()
     */
    // EXTERN: GC471 0x00432860
    MovieRendererPtr& operator=(const MovieRendererPtr& other);
    /** The renderer, or NULL. */
    // EXTERN: GC471 0x0040b760
    MovieRenderer* Get();
    MovieRenderer* renderer;       ///< The renderer, or NULL.
};
/**
 * Makes what the movies need from Direct3D, `Anim::GWFactory` in the library. 12 bytes.
 *
 * CMovieManager has one. Our program replaces it and only needs its name.
 */
class MovieFactory {
public:
    /** Makes a factory without a renderer. */
    // EXTERN: GC471 0x004e56d0
    MovieFactory();
    /** Frees nothing. */
    // EXTERN: GC471 0x004e3560
    virtual ~MovieFactory();
    /** Makes a font, `Anim::GWFont`. The game does not call it. */
    virtual void Unknown04();
    /** Unknown. The game does not call it. */
    virtual void Unknown08();
    /** Unknown. The game does not call it. */
    virtual void Unknown0C();
    /** Unknown. The game does not call it. */
    virtual void Unknown10();
    /** Makes the renderer. Called by CMovieManager::CMovieManager(). At +14 of the virtual table. */
    virtual MovieRendererPtr Renderer();

    int unknown04[2];              ///< Library data. The first number is set by Renderer(). The game does not touch them.
};
/** The movie cache with two more functions of the library, see MovieCache. Only CMovieManager calls them. */
class MovieCacheFull : public MovieCache {
public:
    /**
     * Tells the cache which renderer the movies are for. Our program does nothing here.
     * @param renderer  The renderer.
     * @callers CMovieManager::CMovieManager()
     */
    // EXTERN: GC471 0x00547c20
    void SetRenderer(MovieRenderer* renderer);
    /**
     * Tells the cache who makes pictures and fonts. Our program does nothing here.
     * @param factory  The factory. Kept, not owned.
     * @callers CMovieManager::CMovieManager()
     */
    // EXTERN: GC471 0x00547080
    void SetFactory(MovieFactory* factory);
};
/** Counted reference to the movie cache. 4 bytes. Our program has one cache and counts nothing. */
class MovieCacheOwner {
public:
    /** Holds nothing. */
    // EXTERN: GC471 0x00432440
    MovieCacheOwner();
    /** Lets go of the cache. */
    // EXTERN: GC471 0x004328b0
    ~MovieCacheOwner();
    /** Makes a cache and holds it. Returns it too. Called by CMovieManager::CMovieManager(). */
    // EXTERN: GC471 0x004328f0
    MovieCacheFull* Make();
    /** The cache. */
    // EXTERN: GC471 0x0040b760
    MovieCacheFull* Get();
    MovieCacheFull* cache;         ///< The cache, or NULL.
};

/**
 * Loads, plays and draws all movies. 28 bytes.
 *
 * There is one for the whole program, see StartMovieManager(). MovieSystem in `anim.h` is the same class under a
 * shorter description, and Movies() the same function as MovieManager().
 */
class CMovieManager {
public:
    /** Makes the renderer, the player and the cache, and tells them about each other. */
    CMovieManager();
    /** Lets go of cache, renderer and player. */
    virtual ~CMovieManager();
    /**
     * Has somebody told about the labels of all movies.
     * @param handler  Who wants to know. Kept, not owned, so RemoveHandler() must follow.
     * @return The player's answer. Nobody uses it.
     * @callers CCommon2DTask::Init(), CTutorial2DTask::Init(), CSeqTaskBase::Init(), CNesysCommTask::Init()
     */
    int AddHandler(Anim::IFrameLabelHandler* handler);
    /**
     * Stops telling somebody about labels.
     * @param handler  The one given to AddHandler().
     * @return The player's answer. Nobody uses it.
     * @callers CCommon2DTask::Term(), CTutorial2DTask::Term(), CSeqTaskBase::Term(), CNesysCommTask::Term()
     */
    int RemoveHandler(Anim::IFrameLabelHandler* handler);
    /**
     * Puts a movie into the draw list of this frame. It also moves on by a frame when it is drawn.
     *
     * The draw list keeps only a plain copy that does not count as a holder. The caller must keep the movie until
     * the frame is drawn.
     * @param movie   The movie.
     * @param depth   Place in the draw list. Larger numbers are in front.
     * @param target  Texture to draw into, or NULL for the screen.
     * @callers CCommon2DTask::Draw(), CTutorial2DTask::Draw(), CSeqTaskBase::Draw(), CNesysCommTask::Draw()
     */
    void Draw(MoviePtr movie, float depth, Texture* target);

    MovieFactory factory;          ///< +04 Makes the renderer and the movies' pictures.
    MoviePlayerPtr player;         ///< +10 Plays the movies and reports labels.
    MovieRendererPtr renderer;     ///< +14 Draws the movies.
    MovieCacheOwner cache;         ///< +18 Loads the movie files and keeps them by name.
};
/** The one CMovieManager, or NULL before StartMovieManager(). */
CMovieManager* MovieManager();
/** Makes the movie manager, if there is none. Called by the original's start function (`StartGame`) and by ours. */
void StartMovieManager();
/** Frees the movie manager at the end of the original program. Our program does not call it. */
void EndMovieManager();

/**
 * What the screens want drawn in this frame, sorted by depth. A class of the engine.
 *
 * Smaller depths are drawn first, so larger ones end up in front. DrawFrame() goes through it at the end of the frame.
 * Our program has its own list in `port/flow/engine.cpp`.
 */
class DrawList {
public:
    /**
     * Adds a command.
     * @param kind     What it is, a place in `drawKinds` of `drawlist.cpp`: 0 rectangle, 1 shape, 2 text, 3 render
     *                 states, 4 movie, 5 function.
     * @param depth    Place in the order.
     * @param command  The command. Its bytes are copied, so whatever it points to must live until the frame is drawn.
     * @param size     Size of the command, in bytes.
     * @return True, or false when the list is full. Then the command is lost.
     */
    // EXTERN: GC471 0x0040ca10
    bool Add(unsigned kind, float depth, const void* command, unsigned size);
};
/**
 * The engine's draw lists, `gw::GWMTFwCommandBufferManager<float>`, one of which is being filled.
 *
 * The original has several, so that threads can fill and draw at the same time. Our program has one.
 */
class DrawLists {
public:
    /** Deletes the object. */
    virtual void Release();
    /** Frees the lists. */
    virtual ~DrawLists();
    /** Unknown. Nothing in the decompiled source uses it. */
    virtual void Unknown08();
    /**
     * Borrows a list to add commands to. Give() must follow. At +0C of the virtual table.
     * @param[out] list  The list, or NULL when none is free.
     * @return 0, or an error code of the engine. The callers do not look at it.
     */
    virtual int Take(DrawList** list);
    /**
     * Gives a list back. At +10 of the virtual table.
     * @param list  The list from Take().
     * @return 0, or an error code of the engine. The callers do not look at it.
     */
    virtual int Give(DrawList* list);
};
/** The draw lists of the program. Every Draw() that adds something begins with it. */
// EXTERN: GC471 0x0063b9b0
DrawLists* Lists();

/** A command in the draw list that calls a function. 8 bytes. For everything that is neither movie nor rectangle. */
struct DrawCall {
    /** Leaves both fields unset. */
    // EXTERN: GC471 0x0063b9a0
    DrawCall();
    /** Does nothing. */
    // EXTERN: GC471 0x0063b990
    ~DrawCall();

    char unknown00;                ///< Unknown. Nothing in the decompiled source uses it.
    void (*draw)();                ///< Called when its turn comes. Draws with the device. At +04.
};
/**
 * Adds a function to a draw list.
 * @param list     A list from DrawLists::Take().
 * @param depth    Place in the order. Larger numbers are in front.
 * @param command  The function. Copied.
 * @return True, or false when the list is full.
 * @callers The panels here and most screens, when they draw
 */
bool AddDrawCall(DrawList* list, float depth, const DrawCall& command);

/**
 * Sets up plain drawing in screen pixels, with see-through pictures, for a function in the draw list.
 *
 * Remembers the old states in variables, so End2D() must follow before the next Begin2D().
 */
void Begin2D();
/** Puts back the states that Begin2D() remembered. */
void End2D();
