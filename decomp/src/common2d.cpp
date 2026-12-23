/**
 * @file
 * The movie shared by every menu screen, its panels, the tutorial's movie, running texts and the movie manager.
 *
 * What a panel draws over the movie is done by a plain function without arguments, called from the draw list. That is
 * why the state for it lies in variables of this file and not in the panel.
 */
#include <windows.h>
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/** Makes the string functions of `tchar.h` know letters of two bytes. */
#define _MBCS
#include <tchar.h>
#include <time.h>
#include "common2d.h"
#include "avatar.h"
#include "game.h"
#include "input.h"
#include "params.h"
#include "voice.h"
#include "timer.h"
#include "coin.h"
#undef FindText

/**
 * Writes a formatted text into a field of a movie.
 * @param movie   The movie.
 * @param field   Path of the field, such as `/imc_foot/imc_foot_ver/ifoot_ver_text/txt_foot_ver`.
 * @param format  As for `printf`. The result must have less than 512 bytes, which nothing checks.
 * @return True when the field exists. Nobody looks at it.
 * @callers CCommon2DTask::ShowError(), CCommon2DTask::UpdateInsert(), CCommon2DTask::Update()
 */
bool SetMovieText(MoviePtr movie, const char* field, const char* format, ...);

/** Movie calls that `anim.h` does not have. The same object as Anim::Movie, never made by itself. */
class PanelMovie : public Anim::Movie {
public:
    /**
     * Looks for any clip or field.
     * @param path  Path such as `a/b`.
     * @return The clip, although the type says TextField, or NULL.
     */
    // EXTERN: GC471 0x004dafa0
    TextField* Find(const char* path);
    /**
     * Looks for a text field.
     * @param path  Path such as `/a/b`.
     * @return The field, or NULL.
     * @callers CPanel_Credit::Setup(), CPanel_Time::Setup(), CPanel_NewEntryBonus::Show(), CPanel_Present::Show(),
     *          CPanel_Roulette::Reset()
     */
    // EXTERN: GC471 0x004d7270
    TextField* FindText(const char* path);
    /**
     * Moves the whole movie to a frame.
     * @param frame  Number of the frame. The first is 1, and smaller numbers mean 1 too.
     * @return Not used here.
     */
    // EXTERN: GC471 0x004dea30
    int GotoNumber(__int64 frame);
};

/** A 4 by 4 matrix of the movie library. 64 bytes, on an address divisible by 16. */
struct __declspec(align(16)) MovieMatrix {
    /** Leaves the numbers unset. */
    MovieMatrix() {}
    /**
     * Copies a matrix.
     * @param other  The matrix.
     */
    MovieMatrix(const MovieMatrix& other) { memcpy(this, &other, sizeof(*this)); }
    float m[4][4];                 ///< The numbers, by row. The last row is the movement.
};
/**
 * Makes a matrix that only moves. Our program answers in `port/flow/movies.cpp`.
 * @param x  Pixels to the right.
 * @param y  Pixels down.
 * @param z  0 in this file.
 * @return The matrix.
 */
// EXTERN: GC471 0x0042a740
MovieMatrix MovieTranslation(float x, float y, float z);

/**
 * Five virtual functions without a meaning, to reach the right place in a virtual table.
 * @param n  Letter to name them by.
 */
#define FIVE(n) virtual void n##0(); virtual void n##1(); virtual void n##2(); virtual void n##3(); virtual void n##4();
/**
 * A clip whose place can be set, the same object as Anim::Instance.
 *
 * Declares slot 63 of the virtual table once more, with the matrix type of this file. Only CPanel_Headphone::Update()
 * uses it.
 */
class MovedClip {
public:
    /** 60 functions that this file does not use. */
    FIVE(A) FIVE(B) FIVE(C) FIVE(D) FIVE(E) FIVE(F) FIVE(G) FIVE(H) FIVE(I) FIVE(J) FIVE(K) FIVE(L)
    virtual void M0();             ///< Not used here.
    virtual void M1();             ///< Not used here.
    virtual void M2();             ///< Not used here.
    /**
     * Sets where the clip is, relative to its parent. At +FC of the virtual table.
     * @param place  The matrix. Copied.
     */
    virtual void SetTransform(const MovieMatrix* place);
};
#undef FIVE

/** The group of linked cabinets. LinkRoom in `flow.h` is the same. */
struct RoomInfo {
    int unknown00;                 ///< Unknown. Nothing in the decompiled source uses it.
    int self;                      ///< +04 This cabinet's player number, from 0.
    int count;                     ///< +08 Number of players in the group.
};
/**
 * The connection between cabinets, as far as this file needs it.
 *
 * Not decompiled. Our program plays alone: `port/flow/offline.cpp` answers that there is nobody else.
 */
class LinkPlay {
public:
    /** The group. NULL without a connection in the original, an empty one in our program. */
    // EXTERN: GC471 0x0055ef30
    RoomInfo* Room();
    /**
     * Whether a player has sent a message that was not cleared yet. This cabinet's own messages count too.
     * @param player  Player number, from 0. Others are allowed.
     * @return 1 or 0.
     * @callers CPanel_Message::Update()
     */
    // EXTERN: GC471 0x0055f080
    int HasMessage(int player);
    /**
     * The message that a player sent last. Stays until ClearMessage().
     * @param player  Player number, from 0.
     * @return Id of the message. 0 for none, and for numbers that are not a player.
     * @callers CPanel_Message::Update()
     */
    // EXTERN: GC471 0x0055f0b0
    int TakeMessage(int player);
    /**
     * Marks a player's message as seen.
     * @param player  Player number, from 0. -1 clears all.
     * @callers CPanel_Message::Hide(), CPanel_Message::Update()
     */
    // EXTERN: GC471 0x0055f3c0
    void ClearMessage(int player);
    /**
     * Sends a message to the other cabinets, and files it as this player's own.
     * @param message  Id of the message.
     * @return 1, or 0 without a connection. Not used.
     * @callers CPanel_Message::Update()
     */
    // EXTERN: GC471 0x0055f6a0
    int SendMessageId(int message);
    /**
     * Whether another cabinet of the hall gathers players, whom one could join.
     *
     * The name misleads: it does not mean that a game is linked. LinkSetup::InTournament() and HallLink::IsGathering()
     * are the same function. Always 0 with the switch ExpConfig::noSpecialGame.
     */
    // EXTERN: GC471 0x0055f850
    int IsLinked();
};
// EXTERN: GC471 0x0063bb10
LinkPlay* Link();

/** The cabinet's identity in the network, declared in `tune.h` too. Not decompiled. */
struct Machine {
    /** Name of the cabinet in letters. Our program has the empty text. */
    // EXTERN: GC471 0x00424e70
    const char* Name();
};
// EXTERN: GC471 0x0063bb20
Machine* ThisMachine();

/** CNesysCommTask, with the one function that this file needs. CurrentSession() gives it. */
class PanelSession {
public:
    /**
     * Lists the messages that the player can send, CNesysCommTask::ListMessages().
     * @param[out] out  Emptied, then filled with at most 10 ids.
     * @callers CPanel_Message::Reset()
     */
    // EXTERN: GC471 0x00623ad0
    void OwnedMessages(std::vector<int>* out);
};

/** CPlayerData, with the one function that this file needs. PlayerOf() gives it. */
class PanelPlayer {
public:
    /** The player's name in Shift-JIS. Called by CPanel_Roulette::Reset(). */
    // EXTERN: GC471 0x00448650
    const char* Name();
};

/** The version numbers of JudgeConfig, `data/system.cfg`. A second view of the same object. */
struct VersionConfig {
    char unknown00[0xE0];          ///< The other settings, see JudgeConfig.
    int major;                     ///< +E0 First number of the version. JudgeConfig::version.
    int minor;                     ///< Second number. JudgeConfig::revision.
    int revision;                  ///< Third number. JudgeConfig::subVersion.
};
/** The version numbers of the program. */
#define VERSION ((VersionConfig*)Config())
/** What this file needs of ScoreRule, the operator's settings. A second view of the same object. */
struct CoinConfig {
    char unknown00[0x28];          ///< Not used here.
    char revision[4];              ///< +28 Letters behind the version number on the error screen.
    int coinsPerCredit;            ///< +2C Coins for a credit. ScoreRule::coinsPerPlay.
    char unknown30[0x5C];          ///< Not used here.
    int tournament;                ///< +8C Not 0 in the tournament mode. ScoreRule::alternate.
};
/** The operator's settings. */
#define COINS ((CoinConfig*)Rule())

/**
 * The texts of the operator's test menu, of the error screen and of the running texts.
 *
 * The original reads them from `data/TestModeLaungage/Laungage_jpn_sjis.csv` or `Laungage_eng_sjis.csv`. Our program
 * leaves these screens out: all its texts are empty, except for the name of the font.
 */
class TextTable {
public:
    /**
     * The texts of one group.
     * @param row         Number of the group. 48 has the font and the running texts, 49 the error screen.
     * @param[out] count  Number of texts, or NULL if nobody asks.
     * @return The texts, one pointer each.
     */
    // EXTERN: GC471 0x005762c0
    const char** Row(int row, int* count);
};
/** The one table of texts. */
// EXTERN: GC471 0x005768f0
TextTable* Texts();

/**
 * Whether the volume of the headphones changed in this frame, or the player is at the knob.
 *
 * Not decompiled, a part of the cabinet's hardware. Our program has no knob and answers false.
 */
// EXTERN: GC471 0x00633230
bool HeadphoneChanged();
/**
 * Switches an output of the NESiCA card reader on. Called by CPanel_NetOut::Update() while online.
 *
 * The names of this and the next two are wrong: all three are about the engine's card reader (`NESiCAReader`), not
 * about the network. The test menu's page for the card reader calls them too. Our program has no reader, so
 * they do nothing.
 * @unsure What hangs on the output. The reader has one, sent with the JVS command 0x32, so probably its lamp.
 */
// EXTERN: GC471 0x004b33e0
void OnlineAgain();
/**
 * Breaks off reading a card, by setting the reader's time limit to 0 ms. Called by CPanel_NetOut::Update() while
 * offline, in every frame.
 */
// EXTERN: GC471 0x004b3440
void OnlineLost();
/** Switches the card reader's output off, see OnlineAgain(). Called by CPanel_NetOut::Update() while offline. */
// EXTERN: GC471 0x004b3410
void OnlineLost2();
/**
 * Whether a song is running, that is, whether there is a CGameMainTask. Despite the name, nothing else covers a text.
 * @callers RunningText::Draw(), and the original's coin box
 */
// EXTERN: GC471 0x0060e310
bool TextCovered();

void DrawItem(int item, float x, float y, int size, float scale, float alpha);

/**
 * Sets up drawing for song pictures, and remembers the old states. BeginSongPicture() in `selectmusic.h`.
 * @param device  The device.
 */
// EXTERN: GC471 0x005b2720
void BeginJackets(IDirect3DDevice9* device);
/**
 * Puts back the states that BeginJackets() remembered. EndSongPicture() in `selectmusic.h`.
 * @param device  The device.
 */
// EXTERN: GC471 0x005b2690
void EndJackets(IDirect3DDevice9* device);
/** The picture sheet of a song, CSelectMusicInformation in `selectmusic.h` under another name. */
class JacketPicture {
public:
    /**
     * Draws a part of the sheet.
     * @param device  The device.
     * @param part    Which part. 0 is the jacket, 196 x 196 pixels.
     * @param x       Center, in pixels.
     * @param y       Center, in pixels.
     * @param scaleX  Width, 1 is the picture's own size.
     * @param scaleY  Height, 1 is the picture's own size.
     * @param alpha   0 invisible to 1 solid.
     * @param dark    True draws it at half brightness.
     */
    // EXTERN: GC471 0x005b2c30
    void Draw(IDirect3DDevice9* device, int part, float x, float y, float scaleX, float scaleY, float alpha, bool dark);
    /**
     * Draws a part of the sheet, but only once it is loaded.
     * @param device   The device.
     * @param part     Which part. 0 is the jacket, 196 x 196 pixels.
     * @param x        Center, in pixels.
     * @param y        Center, in pixels.
     * @param scaleX   Width, 1 is the picture's own size.
     * @param scaleY   Height, 1 is the picture's own size.
     * @param alpha    0 invisible to 1 solid.
     * @param unknown  Really the switch `dark` of Draw(). 0 here.
     * @callers DrawRoulette()
     */
    // EXTERN: GC471 0x005b2f80
    void DrawReady(IDirect3DDevice9* device, int part, float x, float y, float scaleX, float scaleY, float alpha, int unknown);
};

extern "C" {
/**
 * Sets the seed of `rand()`. The C library's own function, declared here to get the original's kind of call.
 * @param seed  The seed.
 */
// EXTERN: GC471 0x00505700
void __cdecl srand(unsigned seed);
}

// EXTERN: GC471 0x00453110
HWND GameWindow();

/** The one common movie task, see Common2D(). */
// GLOBAL: GC471 0x007f24b4
static CCommon2DTask* common2D;
/** The one movie manager, see MovieManager(). */
// GLOBAL: GC471 0x007f24b8
static CMovieManager* movieManager;
/** The tutorial's movie task while there is one, see Tutorial2D(). */
// GLOBAL: GC471 0x007f24bc
static CTutorial2DTask* tutorial2D;
// EXTERN: GC471 0x0040f200 ??1IFrameLabelHandler@Anim@@UAE@XZ
namespace Anim { class IFrameLabelHandler; }


// ---- Counted objects

// FUNCTION: GC471 0x00432300
void CRefCountObj::AddRef()
{
    count++;
}

// FUNCTION: GC471 0x00432400 ??1?$Ref@VIPanel_Credit@@@@QAE@XZ
class IPanel_Credit;

// FUNCTION: GC471 0x00432420 ??0?$Ref@VIPanel_Credit@@@@QAE@H@Z
class IPanel_Credit;

// FUNCTION: GC471 0x00432460 ??0?$Ref@VIPanel_Credit@@@@QAE@PAVIPanel_Credit@@@Z
class IPanel_Credit;

// FUNCTION: GC471 0x00432490 ??4?$Ref@VIPanel_Credit@@@@QAEAAV0@ABV0@@Z
class IPanel_Credit;

// FUNCTION: GC471 0x00432600
void CRefCountObj::Release()
{
    --count;
    if (count <= 0) {
        delete this;
    }
}

// FUNCTION: GC471 0x004326c0 ??1CRefCountObj@@UAE@XZ
CRefCountObj::~CRefCountObj()
{
}

// FUNCTION: GC471 0x00432710 ??0CRefCountObj@@QAE@XZ
CRefCountObj::CRefCountObj()
{
    count = 0;
}

// ---- The small panels

// FUNCTION: GC471 0x00432a40
void CPanel_Credit::Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel)
{
    CCommonPanel::Setup(newMovie, newShowLabel, newHideLabel);
    field = ((PanelMovie*)newMovie.Get())->FindText("/imc_foot/imc_foot_credit/ifoot_credit_text/txt_foot_credit");
    strcpy(last, "");
    hides = false;
    wait = -1.0f;
}

// FUNCTION: GC471 0x00432b00
void CPanel_Credit::Update()
{
    CCommonPanel::Update();
    if (Coin() != NULL && CompareText(last, Coin()->Text()) != 0) {
        field.Get()->SetText(Coin()->Text());
        strcpy(last, Coin()->Text());
        if (hides) {
            Common2D()->ShowFoot();
            ShowFor(3.5f);
        }
    }
    if (-1.0f != wait) {
        wait -= AppTimer()->Seconds();
        if (wait <= 0.0f) {
            if (hides) {
                Common2D()->HideFoot();
            } else {
                Common2D()->ShowFoot();
            }
            wait = -1.0f;
        }
    }
}

// FUNCTION: GC471 0x00432c60
void CPanel_Credit::ShowFor(float seconds)
{
    hides = true;
    wait = seconds;
}

// FUNCTION: GC471 0x00432c90
void CPanel_Credit::HideFor(float seconds)
{
    hides = false;
    wait = seconds;
}

// FUNCTION: GC471 0x00432d00 ??0IPanel_Credit@@QAE@XZ
class IPanel_Credit;

// FUNCTION: GC471 0x00432cc0 ??0CPanel_Credit@@QAE@XZ
CPanel_Credit::CPanel_Credit()
{
}

// FUNCTION: GC471 0x00432d50
void CPanel_Headphone::Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel)
{
    CCommonPanel::Setup(newMovie, newShowLabel, newHideLabel);
    mask = ((PanelMovie*)movie.Get())->Find("imc_hp/imc_hp_anim/imc_hp_mask");
    wait = -1.0f;
    int volume = HeadphoneVolume();
    if (volume != 0) {
        movie.Get()->Goto("jf_hp_on");
    } else {
        movie.Get()->Goto("jf_hp_off");
    }
}

// FUNCTION: GC471 0x00432e30
void CPanel_Headphone::Update()
{
    CCommonPanel::Update();
    if (HeadphoneChanged()) {
        int volume = HeadphoneVolume();
        if (volume != 0) {
            movie.Get()->Goto("jf_hp_on");
        } else {
            movie.Get()->Goto("jf_hp_off");
        }
        MovieMatrix place = MovieTranslation(0.0f, -volume * 2.0f - (volume == 0 ? 0.0f : 1.0f), 0.0f);
        ((MovedClip*)mask.Get())->SetTransform(&place);
        if (wait < 0.0f) {
            movie.Get()->Goto("jf_hp_fi");
        }
        wait = 3.5f;
    }
    if (-1.0f != wait) {
        wait -= AppTimer()->Seconds();
        if (wait <= 0.0f) {
            movie.Get()->Goto("jf_hp_fo");
            wait = -1.0f;
        }
    }
}

// FUNCTION: GC471 0x00433010 ??0IPanel_Headphone@@QAE@XZ
class IPanel_Headphone;

// FUNCTION: GC471 0x00432fa0 ??0CPanel_Headphone@@QAE@XZ
CPanel_Headphone::CPanel_Headphone()
{
}

/** Seconds between sending a message and the next choice. */
// GLOBAL: GC471 0x006ea068
static const float kMessageWait = 1.0f;
/** Seconds that a player's message stays on the screen. */
// GLOBAL: GC471 0x006ea06c
static const float kMessageShown = 3.0f;
/** Ids of the messages the players sent last, by place on the screen. The first is this cabinet's player. */
// GLOBAL: GC471 0x007dafd4
static int playerMessage[4];
/** Whether each place's message is drawn. Set when its place in the movie is open. */
// GLOBAL: GC471 0x007dafe4
static bool playerMessageOn[4];
/** Id of the message in the middle of the chooser, the one a button would send. */
// GLOBAL: GC471 0x007dafe8
static int chosenMessage;
/** Whether the chooser is at rest: lever and buttons count, and the chosen message is drawn. */
// GLOBAL: GC471 0x007dafec
static bool choosing;
/** Whether the chooser is the one of the result screen, see IPanel_Message::Reset(). */
// GLOBAL: GC471 0x007dafed
static bool onResult;

// FUNCTION: GC471 0x004330f0
void CPanel_Message::Show()
{
    if (count < 1) {
        return;
    }
    if (!shown) {
        UpdateNames();
        if (!onResult) {
            movie.Get()->Goto("jf_msg_matching_start");
        } else {
            movie.Get()->Goto("jf_msg_result_start");
        }
        shown = true;
    }
    selected = 0;
}

// FUNCTION: GC471 0x00433170
void CPanel_Message::Hide()
{
    if (shown) {
        Link()->ClearMessage(-1);
        movie.Get()->GotoAt("imc_message/imc_message_send_pl1", "jf_send_end");
        movie.Get()->GotoAt("imc_message/imc_message_send_pl2", "jf_send_end");
        movie.Get()->GotoAt("imc_message/imc_message_send_pl3", "jf_send_end");
        movie.Get()->GotoAt("imc_message/imc_message_send_pl4", "jf_send_end");
        if (!onResult) {
            movie.Get()->Goto("jf_msg_matching_end");
        } else {
            movie.Get()->Goto("jf_msg_result_end");
        }
        shown = false;
    }
}

// FUNCTION: GC471 0x00433250
void CPanel_Message::Update()
{
    if (IsShown()) {
        if (stay > 0.0f) {
            stay = max(stay - AppTimer()->Seconds(), 0.0f);
            if (0.0f == stay) {
                movie.Get()->Goto("jf_msg_stay");
            }
        }
        if (choosing && Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) {
            movie.Get()->Goto("jf_msg_dec");
            choosing = false;
            stay = kMessageWait;
            Link()->SendMessageId(chosenMessage);
        } else if (choosing && Inputs()->IsMenuPressed(10)) {
            movie.Get()->Goto("jf_msg_up");
            selected = (count + selected - 1) % count;
            choosing = false;
            chosenMessage = messages[selected];
        } else if (choosing && Inputs()->IsMenuPressed(11)) {
            movie.Get()->Goto("jf_msg_down");
            selected = (selected + 1) % count;
            choosing = false;
            chosenMessage = messages[selected];
        }
        // This machine's player comes first.
        int order[4];
        order[0] = order[1] = order[2] = order[3] = -1;
        order[0] = Link()->Room()->self;
        for (int player = 0; player < Link()->Room()->count; player++) {
            for (int place = 0; place < 4; place++) {
                if (player == order[place]) {
                    break;
                } else if (order[place] == -1) {
                    order[place] = player;
                    break;
                }
            }
        }
        for (int i = 0; i < 4; i++) {
            if (shownFor[i] > 0.0f) {
                shownFor[i] = max(shownFor[i] - AppTimer()->Seconds(), 0.0f);
                if (0.0f == shownFor[i]) {
                    if (i == 0) {
                        movie.Get()->GotoAt("imc_message/imc_message_send_pl1", "jf_send_end");
                    } else if (i == 1) {
                        movie.Get()->GotoAt("imc_message/imc_message_send_pl2", "jf_send_end");
                    } else if (i == 2) {
                        movie.Get()->GotoAt("imc_message/imc_message_send_pl3", "jf_send_end");
                    } else if (i == 3) {
                        movie.Get()->GotoAt("imc_message/imc_message_send_pl4", "jf_send_end");
                    }
                    playerMessageOn[i] = false;
                }
            }
            if (Link()->HasMessage(order[i])) {
                playerMessage[i] = Link()->TakeMessage(order[i]);
                if (playerMessage[i] != 0) {
                    if (i == 0) {
                        movie.Get()->GotoAt("imc_message/imc_message_send_pl1", "jf_send_start");
                    } else if (i == 1) {
                        movie.Get()->GotoAt("imc_message/imc_message_send_pl2", "jf_send_start");
                    } else if (i == 2) {
                        movie.Get()->GotoAt("imc_message/imc_message_send_pl3", "jf_send_start");
                    } else if (i == 3) {
                        movie.Get()->GotoAt("imc_message/imc_message_send_pl4", "jf_send_start");
                    }
                    playerMessageOn[i] = false;
                    shownFor[i] = kMessageShown;
                }
                Link()->ClearMessage(order[i]);
            }
        }
    }
}

/**
 * Draws the pictures of the messages over the movie: the chosen one, and what each player sent last.
 *
 * Queued by CPanel_Message::Draw().
 */
// FUNCTION: GC471 0x006695f0
static void DrawMessages()
{
    Begin2D();
    if (choosing) {
        if (!onResult) {
            DrawItem(chosenMessage, 512.0f, 344.0f, 8, 1.0f, 1.0f);
        } else {
            DrawItem(chosenMessage, 520.0f, 321.0f, 8, 1.0f, 1.0f);
        }
    }
    float matching[4][2] = { { 94.0f, 312.0f }, { 332.0f, 496.0f }, { 332.0f, 640.0f }, { 332.0f, 784.0f } };
    float value[4][2] = { { 100.0f, 414.0f }, { 400.0f, 483.0f }, { 400.0f, 629.0f }, { 400.0f, 775.0f } };
    for (int i = 0; i < 4; i++) {
        if (playerMessageOn[i]) {
            if (!onResult) {
                DrawItem(playerMessage[i], matching[i][0] + 128.0f, matching[i][1] + 32.0f, 8, 1.0f, 1.0f);
            } else {
                DrawItem(playerMessage[i], value[i][0] + 128.0f, value[i][1] + 32.0f, 8, 1.0f, 1.0f);
            }
        }
    }
    End2D();
}

// FUNCTION: GC471 0x00433710
void CPanel_Message::Draw()
{
    if (IsShown()) {
        DrawList* list;
        Lists()->Take(&list);
        DrawCall command;
        command.draw = DrawMessages;
        AddDrawCall(list, 1900.0f, command);
        Lists()->Give(list);
    }
}

// FUNCTION: GC471 0x004337d0
void CPanel_Message::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    if (CompareText(frame->name, "tg_msg_start") == 0 || CompareText(frame->name, "tg_msg_up") == 0 ||
        CompareText(frame->name, "tg_msg_down") == 0 || CompareText(frame->name, "tg_msg_stay") == 0) {
        choosing = true;
        UpdateNames();
    } else if (CompareText(frame->name, "tg_send_start_pl1") == 0) {
        playerMessageOn[0] = true;
    } else if (CompareText(frame->name, "tg_send_start_pl2") == 0) {
        playerMessageOn[1] = true;
    } else if (CompareText(frame->name, "tg_send_start_pl3") == 0) {
        playerMessageOn[2] = true;
    } else if (CompareText(frame->name, "tg_send_start_pl4") == 0) {
        playerMessageOn[3] = true;
    }
}

// FUNCTION: GC471 0x004338e0
void CPanel_Message::Reset(bool newResult)
{
    PanelSession* session = (PanelSession*)CurrentSession();
    selected = 0;
    session->OwnedMessages(&messages);
    count = messages.size();
    stay = 0.0f;
    memset(shownFor, 0, sizeof(shownFor));
    onResult = newResult;
    choosing = false;
    chosenMessage = messages[selected];
    memset(playerMessageOn, 0, sizeof(playerMessageOn));
    memset(playerMessage, 0, sizeof(playerMessage));
}

// FUNCTION: GC471 0x00433990
int CPanel_Message::IsLeadByte(unsigned char c)
{
    if ((c >= 0x81 && c <= 0x9f) || (c >= 0xe0 && c <= 0xfc)) {
        return 1;
    } else {
        return 0;
    }
}

// FUNCTION: GC471 0x004339e0
void CPanel_Message::CutText(char* out, const char* text)
{
    strcpy(out, text);
    int at = 0;
    while (1) {
        if (out[at] == 0) {
            break;
        }
        if (IsLeadByte(out[at]) == 1) {
            at += 2;
        } else {
            at++;
        }
    }
    if (at > 26) {
        at = 0;
        while (1) {
            if (IsLeadByte(out[at]) == 1) {
                if (at + 2 > 24) {
                    out[at] = '.';
                    out[at + 1] = '.';
                    out[at + 2] = 0;
                    return;
                }
                at += 2;
            } else {
                if (at + 1 > 24) {
                    out[at] = '.';
                    out[at + 1] = '.';
                    out[at + 2] = 0;
                    return;
                }
                at++;
            }
        }
    }
}

// FUNCTION: GC471 0x00433b20
void CPanel_Message::UpdateNames()
{
    char text[64];
    int other = (count + selected - 1) % count;
    MessageData* data = Avatars()->Message(messages[other]);
    if (data != NULL) {
        CutText(text, data->text);
        movie.Get()->SetText("imc_message/imc_message_anim/imc_msgtp_text/txt_msg", text);
    }
    other = (selected + 1) % count;
    Avatars()->Message(messages[other]);
    data = Avatars()->Message(messages[other]);
    if (data != NULL) {
        CutText(text, data->text);
        movie.Get()->SetText("imc_message/imc_message_anim/imc_msgbt_text/txt_msg", text);
    }
}

// FUNCTION: GC471 0x004357e0 ??1IPanel_Message@@UAE@XZ
// FUNCTION: GC471 0x00433ce0 ??0IPanel_Message@@QAE@XZ
class IPanel_Message;

// FUNCTION: GC471 0x00433c40 ??0CPanel_Message@@QAE@XZ
CPanel_Message::CPanel_Message()
{
}

// FUNCTION: GC471 0x00433d40
void CPanel_NetOut::Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel)
{
    CCommonPanel::Setup(newMovie, newShowLabel, newHideLabel);
    online = false;
    const char** row = Texts()->Row(48, NULL);
    message = Common2D()->AddAnnouncement(4, row[3], row[0], 24, 0, 1.0f, 0xffffffff, 0x7f000000);
}

// FUNCTION: GC471 0x00433e00
void CPanel_NetOut::Update()
{
    CCommonPanel::Update();
    if (shown) {
        bool now = Options()->online;
        if (now != online) {
            if (now) {
                movie.Get()->Goto("jf_nesys_on");
            } else {
                movie.Get()->Goto("jf_nesys_off");
            }
        }
        online = now;
        if (now) {
            Common2D()->HideAnnouncement(message);
            OnlineAgain();
        } else {
            Common2D()->ShowAnnouncement(message);
            OnlineLost();
            OnlineLost2();
        }
    }
}

// FUNCTION: GC471 0x00433ed0
void CPanel_NetOut::Show()
{
    CCommonPanel::Show();
    online = Options()->online;
    if (online) {
        movie.Get()->Goto("jf_nesys_on");
    } else {
        movie.Get()->Goto("jf_nesys_off");
    }
}

// FUNCTION: GC471 0x00433f60 ??0IPanel_NetOut@@QAE@XZ
class IPanel_NetOut;

// FUNCTION: GC471 0x00433f30 ??0CPanel_NetOut@@QAE@XZ
CPanel_NetOut::CPanel_NetOut()
{
}

// FUNCTION: GC471 0x00433f90
void CPanel_NetIn::Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel)
{
    CCommonPanel::Setup(newMovie, newShowLabel, newHideLabel);
    online = false;
}

// FUNCTION: GC471 0x00434010
void CPanel_NetIn::Update()
{
    CCommonPanel::Update();
    if (shown) {
        bool now = Options()->linked;
        if (now != online) {
            if (now) {
                movie.Get()->Goto("jf_local_on");
            } else {
                movie.Get()->Goto("jf_local_off");
            }
        }
        online = now;
    }
}

// FUNCTION: GC471 0x00434090
void CPanel_NetIn::Show()
{
    CCommonPanel::Show();
    online = Options()->linked;
    if (online) {
        movie.Get()->Goto("jf_local_on");
    } else {
        movie.Get()->Goto("jf_local_off");
    }
}

// FUNCTION: GC471 0x00434120 ??0IPanel_NetIn@@QAE@XZ
class IPanel_NetIn;

// FUNCTION: GC471 0x004340f0 ??0CPanel_NetIn@@QAE@XZ
CPanel_NetIn::CPanel_NetIn()
{
}

/** Whether the window of the new card's presents is open, so that its picture is drawn. */
// GLOBAL: GC471 0x007dafee
static bool bonusOpen;
/** What the window of the new card's presents shows. 16 bytes. Filled by CPanel_NewEntryBonus::SetBonus(). */
struct EntryBonus {
    int value;                     ///< +00 Number of coins, or the id of the song.
    int coinId;                    ///< +04 For coins: pointer to their MenuPicture, as a number. Not an id, not owned.
    int songId;                    ///< +08 For a song: pointer to its CSelectMusicInformation, as a number.
    int kind;                      ///< +0C 0 coins, 1 a song.
};
/** The present in the window. */
// GLOBAL: GC471 0x007daff0
static EntryBonus bonus;

// FUNCTION: GC471 0x00434150
void CPanel_NewEntryBonus::Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel)
{
    CCommonPanel::Setup(newMovie, newShowLabel, newHideLabel);
    bonus.value = 0;
    bonus.kind = 0;
    bonus.songId = 0;
    bonus.coinId = 0;
    bonusOpen = false;
}

/** A single picture, declared in `custom.h` too. CCustomTask loads the one of the coins. */
class MenuPicture {
public:
    /**
     * Draws the picture.
     * @param x      Center, in pixels.
     * @param y      Center, in pixels.
     * @param scale  1 is the picture's own size.
     * @param alpha  0 invisible to 1 solid.
     * @return False when it is not loaded yet. Then nothing is drawn.
     * @callers DrawEntryBonus()
     */
    // EXTERN: GC471 0x00631b90
    bool Draw(float x, float y, float scale, float alpha);
};
/** Sets up drawing for a MenuPicture, and remembers the old states. Called by DrawEntryBonus(). */
// EXTERN: GC471 0x006318d0
void BeginPictures();
/** Puts back the states that BeginPictures() remembered. Called by DrawEntryBonus(). */
// EXTERN: GC471 0x00631810
void EndPictures();

/** Draws the coins or the jacket into the window. Queued by CPanel_NewEntryBonus::Draw(). */
// FUNCTION: GC471 0x00665070
static void DrawEntryBonus()
{
    switch (bonus.kind) {
    case 0:
        BeginPictures();
        ((MenuPicture*)bonus.coinId)->Draw(360.0f, 534.0f, 1.0f, 1.0f);
        EndPictures();
        break;
    case 1:
        BeginJackets(GetDevice());
        ((JacketPicture*)bonus.songId)->Draw(GetDevice(), 0, 360.5f, 533.5f, 0.75f, 0.75f, 1.0f, false);
        EndJackets(GetDevice());
        break;
    }
}

// FUNCTION: GC471 0x004341f0
void CPanel_NewEntryBonus::Draw()
{
    CCommonPanel::Draw();
    if (!shown) {
        bonusOpen = false;
    }
    if (bonusOpen) {
        DrawList* list;
        Lists()->Take(&list);
        DrawCall command;
        command.draw = DrawEntryBonus;
        AddDrawCall(list, 1900.0f, command);
        Lists()->Give(list);
    }
}

// FUNCTION: GC471 0x004342c0
void CPanel_NewEntryBonus::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    CCommonPanel::OnFrameLabel(clip, frame);
    if (CompareText(frame->name, "tg_prsnnew_start") == 0) {
        bonusOpen = true;
    }
}

// FUNCTION: GC471 0x00434300
void CPanel_NewEntryBonus::Show()
{
    CCommonPanel::Show();
    char text[256] = "";
    TextFieldPtr field(((PanelMovie*)movie.Get())->FindText("/imc_prsn/imc_prsn_text_sel/imc_prsn_text/txt_prsn"));
    switch (bonus.kind) {
    case 0:
        if (Region() == 0) {
            // "You got %d GC (gluco) of the game's money."
            _snprintf_s(text, 256, _TRUNCATE, "\x83Q\x81[\x83\x80\x93\xe0\x92\xca\x89\xdd %d \x82""f\x82""b\x81i\x83O\x83\x8b\x83R\x81j\x82\xf0\x8al\x93\xbe\x82\xb5\x82\xdc\x82\xb5\x82\xbd\x81""B", bonus.value);
        } else {
            _snprintf_s(text, 256, _TRUNCATE, "You got a %d GC.", bonus.value);
        }
        break;
    case 1: {
        SongData* tune = Avatars()->Song(bonus.value);
        char lineFeed[2] = { 10, 0 };
        if (Region() == 0) {
            // "You got a new song."
            _snprintf_s(text, 256, _TRUNCATE, "\x90V\x82\xbd\x82\xc8\x8ay\x8b\xc8\x82\xf0\x8al\x93\xbe\x82\xb5\x82\xdc\x82\xb5\x82\xbd\x81""B%s%s", lineFeed, tune->title);
        } else {
            _snprintf_s(text, 256, _TRUNCATE, "You got a new song.%s%s", lineFeed, tune->title);
        }
        break;
    }
    default:
        return;
    }
    field.Get()->SetText(text);
}

// FUNCTION: GC471 0x004344f0
void CPanel_NewEntryBonus::SetBonus(int kind, int id, int value)
{
    bonus.kind = kind;
    switch (bonus.kind) {
    case 0:
        bonus.coinId = id;
        break;
    case 1:
        bonus.songId = id;
        break;
    }
    bonus.value = value;
}

// FUNCTION: GC471 0x00434540
bool CPanel_NewEntryBonus::Ready()
{
    return shown && bonusOpen;
}

// FUNCTION: GC471 0x004345b0 ??0IPanel_NewEntryBonus@@QAE@XZ
class IPanel_NewEntryBonus;

// FUNCTION: GC471 0x00434580 ??0CPanel_NewEntryBonus@@QAE@XZ
CPanel_NewEntryBonus::CPanel_NewEntryBonus()
{
}

/** Whether the window "You got a new ..." is open, so that its picture is drawn. */
// GLOBAL: GC471 0x007dafef
static bool presentOpen;
/** What the window "You got a new ..." shows. 20 bytes. Filled by the Set functions of CPanel_Present. */
struct PresentItem {
    int difficulty;                ///< +00 New highest level, for #sort 3.
    int extra;                     ///< +04 Pointer to the song's CSelectMusicInformation as a number, for #sort 2.
    int id;                        ///< +08 Id of the avatar, title or navigator, for #sort 1.
    int kind;                      ///< +0C For #sort 1: 1 avatar, 2 player title, 3 navigator.
    int sort;                      ///< +10 1 something to own, 2 EXTRA mode, 3 a new level, 0 nothing yet.
};
/** The present in the window. */
// GLOBAL: GC471 0x007db000
static PresentItem presentItem;

// FUNCTION: GC471 0x00434610
void CPanel_Present::Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel)
{
    CCommonPanel::Setup(newMovie, newShowLabel, newHideLabel);
    presentItem.sort = 0;
    presentItem.kind = 0;
    presentItem.id = 0;
    presentItem.extra = 0;
    presentItem.difficulty = 0;
    presentOpen = false;
}

// EXTERN: GC471 0x00566c20
void Begin2D();
// EXTERN: GC471 0x00566ab0
void End2D();

/**
 * Draws the avatar, title, navigator or jacket into the window. A new level has no picture.
 *
 * Queued by CPanel_Present::Draw().
 */
// FUNCTION: GC471 0x00669310
static void DrawPresent()
{
    if (presentItem.sort == 1) {
        if (presentItem.kind == 1) {
            Begin2D();
            DrawItem(presentItem.id, 360.0f, 534.0f, 0, 1.0f, 1.0f);
            End2D();
        } else if (presentItem.kind == 2) {
            Begin2D();
            DrawItem(presentItem.id, 396.0f, 534.0f, 7, 1.0f, 1.0f);
            End2D();
        } else if (presentItem.kind == 3) {
            Begin2D();
            DrawItem(presentItem.id, 396.0f, 534.0f, 11, 1.0f, 1.0f);
            End2D();
        }
    } else if (presentItem.sort == 2) {
        if (presentItem.extra != 0) {
            BeginJackets(GetDevice());
            ((JacketPicture*)presentItem.extra)->Draw(GetDevice(), 0, 360.5f, 533.5f, 0.75f, 0.75f, 1.0f, false);
            EndJackets(GetDevice());
        }
    }
}

// FUNCTION: GC471 0x004346c0
void CPanel_Present::Draw()
{
    CCommonPanel::Draw();
    if (!shown) {
        presentOpen = false;
    }
    if (presentOpen) {
        DrawList* list;
        Lists()->Take(&list);
        DrawCall command;
        command.draw = DrawPresent;
        AddDrawCall(list, 1900.0f, command);
        Lists()->Give(list);
    }
}

// FUNCTION: GC471 0x00434790
void CPanel_Present::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    CCommonPanel::OnFrameLabel(clip, frame);
    if (CompareText(frame->name, "tg_prsn_start") == 0) {
        presentOpen = true;
    }
}

// FUNCTION: GC471 0x004347d0
void CPanel_Present::Show()
{
    CCommonPanel::Show();
    if (presentItem.sort == 1) {
        if (presentItem.kind == 1) {
            TextFieldPtr field(((PanelMovie*)movie.Get())->FindText("/imc_prsn/imc_prsn_text_sel/imc_prsn_text/txt_prsn"));
            if (field.Valid()) {
                movie.Get()->Goto("jf_prsn_sel_ex");
                if (Region() == 0) {
                    // "You got a new avatar"
                    field.Get()->SetText("\x90V\x82\xbd\x82\xc8\x83""A\x83o\x83^\x81[\x82\xf0\x8al\x93\xbe\x82\xb5\x82\xdc\x82\xb5\x82\xbd");
                } else {
                    field.Get()->SetText("You got a new avater");
                }
            }
        } else if (presentItem.kind == 2) {
            TextFieldPtr field(((PanelMovie*)movie.Get())->FindText("/imc_prsn/imc_prsn_text_sel/imc_prsn_text/txt_prsn"));
            if (field.Valid()) {
                movie.Get()->Goto("jf_prsn_sel_ex");
                if (Region() == 0) {
                    // "You got a new title"
                    field.Get()->SetText("\x90V\x82\xbd\x82\xc8\x8f\xcc\x8d\x86\x82\xf0\x8al\x93\xbe\x82\xb5\x82\xdc\x82\xb5\x82\xbd");
                } else {
                    field.Get()->SetText("You got a new title");
                }
            }
        } else if (presentItem.kind == 3) {
            TextFieldPtr field(((PanelMovie*)movie.Get())->FindText("/imc_prsn/imc_prsn_text_sel/imc_prsn_text/txt_prsn"));
            if (field.Valid()) {
                movie.Get()->Goto("jf_prsn_sel_ex");
                if (Region() == 0) {
                    // "You got a new navigator"
                    field.Get()->SetText("\x90V\x82\xbd\x82\xc8\x83i\x83r\x83Q\x81[\x83^\x81[\x82\xf0\x8al\x93\xbe\x82\xb5\x82\xdc\x82\xb5\x82\xbd");
                } else {
                    field.Get()->SetText("You got a new navigator");
                }
            }
        }
    } else if (presentItem.sort == 2) {
        TextFieldPtr field(((PanelMovie*)movie.Get())->FindText("/imc_prsn/imc_prsn_text_sel/imc_prsn_text/txt_prsn"));
        if (field.Valid()) {
            movie.Get()->Goto("jf_prsn_sel_ex");
            if (Region() == 0) {
                // "EXTRA mode is unlocked"
                field.Get()->SetText("EXTRA\x83\x82\x81[\x83h\x82\xf0\x89\xf0\x8b\xd6\x82\xb5\x82\xdc\x82\xb5\x82\xbd");
            } else {
                field.Get()->SetText("Unlocked EXTRA Mode");
            }
        }
    } else if (presentItem.sort == 3) {
        TextFieldPtr field(((PanelMovie*)movie.Get())->FindText("/imc_prsn/imc_prsn_text_sel/imc_prsn_text/txt_prsn"));
        if (field.Valid()) {
            movie.Get()->Goto("jf_prsn_sel_diff");
            char newLine[2] = { 10, 0 };
            char message[256];
            memset(message, 0, sizeof(message));
            if (Region() == 0) {
                // "Difficulty %d is unlocked. It can be played in every song."
                _snprintf_s(message, 256, _TRUNCATE, "\x93\xef\x88\xd5\x93x%d\x82\xf0\x89\xf0\x8b\xd6\x82\xb5\x82\xdc\x82\xb5\x82\xbd\x81""B%s\x91S\x82\xc4\x82\xcc\x8b\xc8\x82\xc5\x93\xef\x88\xd5\x93x%d\x82\xaa\x83v\x83\x8c\x83""C\x89\xc2\x94\\\x82\xc9\x82\xc8\x82\xe8\x82\xdc\x82\xb7\x81""B", presentItem.difficulty, newLine, presentItem.difficulty);
            } else {
                _snprintf_s(message, 256, _TRUNCATE, "Difficulty level %d is unlocked.%sYou can select difficulty level %d in all music.", presentItem.difficulty, newLine, presentItem.difficulty);
            }
            field.Get()->SetText(message);
        }
    }
}

// FUNCTION: GC471 0x00434be0
void CPanel_Present::SetItem(int kind, int id)
{
    presentItem.sort = 1;
    presentItem.kind = kind;
    presentItem.id = id;
}

// FUNCTION: GC471 0x00434c10
void CPanel_Present::SetExtra(int id)
{
    presentItem.sort = 2;
    presentItem.extra = id;
}

// FUNCTION: GC471 0x00434c30
void CPanel_Present::SetDifficulty(int level)
{
    presentItem.sort = 3;
    presentItem.difficulty = level;
}

// FUNCTION: GC471 0x00434c50
bool CPanel_Present::Ready()
{
    return shown && presentOpen;
}

// FUNCTION: GC471 0x00434cc0 ??0IPanel_Present@@QAE@XZ
class IPanel_Present;

// FUNCTION: GC471 0x00434c90 ??0CPanel_Present@@QAE@XZ
CPanel_Present::CPanel_Present()
{
}

/** Jackets of the players' wishes, by player. NULL while a player has not decided. */
// GLOBAL: GC471 0x007db014
static JacketPicture* rouletteJackets[4];
/** How solid each jacket is, 0 to 1. -1 until the panel is open, which CPanel_Roulette::Ready() waits for. */
// GLOBAL: GC471 0x007db024
static float rouletteAlpha[4];

// FUNCTION: GC471 0x00434cf0
void CPanel_Roulette::Update()
{
    if (IsShown()) {
        if (step == 0) {
        } else if (step == 1) {
            if (time > 0.5f) {
                movie.Get()->Goto("jf_mselect_rlt");
                time = 0.0f;
                step++;
            } else {
                time += AppTimer()->Seconds();
            }
        } else if (step == 2) {
            if (time > 0.5f) {
                Light(turns % Options()->players);
                time = 0.0f;
                step++;
            } else {
                time += AppTimer()->Seconds();
            }
        } else if (step == 3) {
            if (time > 0.05f) {
                turns++;
                Light(turns % Options()->players);
                GuideVoice()->Start(1, "SE_SELECT_MOVE", 0, 0, 0, 0);
                time = 0.0f;
                if (turns > 20 && winner == turns % Options()->players) {
                    step++;
                }
            } else {
                time += AppTimer()->Seconds();
            }
        } else if (step == 4) {
            if (time > 0.5f) {
                char label[128];
                if (winner == Options()->localPlayer) {
                    sprintf(label, "jf_dec_%dp_you", winner + 1);
                } else {
                    sprintf(label, "jf_dec_%dp_guest", winner + 1);
                }
                movie.Get()->Goto(label);
                time = 0.0f;
                step++;
            } else {
                time += AppTimer()->Seconds();
            }
        } else if (step == 5) {
            if (time > 1.0f) {
                time = 0.0f;
                step++;
            } else {
                time += AppTimer()->Seconds();
            }
        }
    }
}

/** Draws the jackets on the players' panels, fading in within 0.2 seconds. Queued by CPanel_Roulette::Draw(). */
static void DrawRoulette();

// FUNCTION: GC471 0x00435090
void CPanel_Roulette::Draw()
{
    if (IsShown()) {
        DrawList* list;
        Lists()->Take(&list);
        DrawCall command;
        command.draw = DrawRoulette;
        AddDrawCall(list, 1900.0f, command);
        Lists()->Give(list);
    }
}

// FUNCTION: GC471 0x00435150
void CPanel_Roulette::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    if (CompareText(frame->name, "tg_mselect_start") == 0) {
        rouletteAlpha[0] = rouletteAlpha[1] = rouletteAlpha[2] = rouletteAlpha[3] = 0.0f;
    }
}

// FUNCTION: GC471 0x004351b0
int CPanel_Roulette::Reset(unsigned seed)
{
    winner = 0;
    step = 0;
    time = 0.0f;
    turns = 0;
    rouletteAlpha[0] = rouletteAlpha[1] = rouletteAlpha[2] = rouletteAlpha[3] = -1.0f;
    memset(rouletteJackets, 0, sizeof(rouletteJackets));
    movie.Get()->Goto("jf_rlt_ini");
    char label[128];
    char name[128];
    for (int player = 0; player < 4; player++) {
        if (player < Options()->players) {
            if (player == Options()->localPlayer) {
                sprintf(label, "jf_rlt_panel_%dp_you", player + 1);
                sprintf(name, "imc_rlt/imc_rlt_panel/imc_rlt_panel_%dp/imc_rlt_name_you_text/txt_rlt_name_you", player + 1);
            } else {
                sprintf(label, "jf_rlt_panel_%dp_guest", player + 1);
                sprintf(name, "imc_rlt/imc_rlt_panel/imc_rlt_panel_%dp/imc_rlt_name_guest_text/txt_rlt_name_guest", player + 1);
            }
            movie.Get()->Goto(label);
            ((PanelMovie*)movie.Get())->FindText(name)->SetText(((PanelPlayer*)PlayerOf(player))->Name());
        } else {
            sprintf(label, "jf_%dp_xxx", player + 1);
            movie.Get()->Goto(label);
        }
    }
    srand(seed);
    std::vector<int> sequence;
    std::vector<int> round;
    for (int i = 0; i < 5; i++) {
        for (int player = 0; player < Options()->players; player++) {
            round.push_back(player);
        }
        std::random_shuffle(round.begin(), round.end());
        sequence.insert(sequence.end(), round.begin(), round.end());
        round.clear();
    }
    srand((unsigned)::time(NULL));
    if (Options()->StageCount() - Options()->StagesLeft() < (int)sequence.size()) {
        winner = sequence.at(Options()->StageCount() - Options()->StagesLeft());
    } else {
        winner = 0;
    }
    return winner;
}

// FUNCTION: GC471 0x004355e0
void CPanel_Roulette::SetJacket(int player, Texture* jacket)
{
    if (player >= 0 && player < 4) {
        rouletteJackets[player] = (JacketPicture*)jacket;
    }
}

// FUNCTION: GC471 0x00435610
void CPanel_Roulette::Start()
{
    if (IsShown()) {
        step = 1;
    }
}

// FUNCTION: GC471 0x00435640
bool CPanel_Roulette::Finished()
{
    if (IsShown()) {
        return step > 5;
    }
    return true;
}

// FUNCTION: GC471 0x00435670
bool CPanel_Roulette::Ready()
{
    if (IsShown()) {
        return rouletteAlpha[0] >= 0.0f && rouletteAlpha[1] >= 0.0f && rouletteAlpha[2] >= 0.0f && rouletteAlpha[3] >= 0.0f;
    }
    return false;
}

// FUNCTION: GC471 0x004356f0
void CPanel_Roulette::Light(int player)
{
    char label[128];
    sprintf(label, "jf_rlt_board_%d", player + 1);
    movie.Get()->Goto(label);
}

// FUNCTION: GC471 0x004357b0 ??0IPanel_Roulette@@QAE@XZ
class IPanel_Roulette;

// FUNCTION: GC471 0x00435750 ??0CPanel_Roulette@@QAE@XZ
CPanel_Roulette::CPanel_Roulette()
{
}

// FUNCTION: GC471 0x00435d40
void CPanel_Time::Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel)
{
    CCommonPanel::Setup(newMovie, newShowLabel, newHideLabel);
    field = ((PanelMovie*)movie.Get())->FindText("/imc_head/imc_head_time/ihead_time_text/txt_head_time");
    Clear();
}

// FUNCTION: GC471 0x00435df0
void CPanel_Time::Set(int newSeconds, bool sound, int loudFrom)
{
    if (seconds == newSeconds) {
        return;
    }
    seconds = newSeconds;
    if (newSeconds >= 0 && newSeconds <= loudFrom && sound) {
        GuideVoice()->Start(1, "SE_TIME_FIX", 0, 0, 0, 0);
    }
    char text[64];
    sprintf(text, "%02d", newSeconds);
    field.Get()->SetText(text);
}

// FUNCTION: GC471 0x00435e90
void CPanel_Time::Clear()
{
    field.Get()->SetText("");
    seconds = 0;
}

// FUNCTION: GC471 0x00435ec0
int CPanel_Time::Seconds()
{
    return seconds;
}

// FUNCTION: GC471 0x00435f20 ??0IPanel_Time@@QAE@XZ
class IPanel_Time;

// FUNCTION: GC471 0x00435ee0 ??0CPanel_Time@@QAE@XZ
CPanel_Time::CPanel_Time()
{
}

/** Makes the CPanel_NewEntryBonus. Called by CCommon2DTask::Init(). */
// FUNCTION: GC471 0x00665130
static IPanel_NewEntryBonus* MakeNewEntryBonus()
{
    return new CPanel_NewEntryBonus;
}

/** Makes the CPanel_Time. Called by CCommon2DTask::Init(). */
// FUNCTION: GC471 0x00669210
static IPanel_Time* MakeTime()
{
    return new CPanel_Time;
}

/** Makes the CPanel_Present. Called by CCommon2DTask::Init(). */
// FUNCTION: GC471 0x00669290
static IPanel_Present* MakePresent()
{
    return new CPanel_Present;
}

/** Makes the CPanel_NetIn. Called by CCommon2DTask::Init(). */
// FUNCTION: GC471 0x00669470
static IPanel_NetIn* MakeNetIn()
{
    return new CPanel_NetIn;
}

/** Makes the CPanel_NetOut. Called by CCommon2DTask::Init(). */
// FUNCTION: GC471 0x006694f0
static IPanel_NetOut* MakeNetOut()
{
    return new CPanel_NetOut;
}

/** Makes the CPanel_Message. Called by CCommon2DTask::Init(). */
// FUNCTION: GC471 0x00669570
static IPanel_Message* MakeMessage()
{
    return new CPanel_Message;
}

/** Makes the CPanel_Headphone. Called by CCommon2DTask::Init(). */
// FUNCTION: GC471 0x006697e0
static IPanel_Headphone* MakeHeadphone()
{
    return new CPanel_Headphone;
}

/** Makes the CPanel_Credit. Called by CCommon2DTask::Init(). */
// FUNCTION: GC471 0x00669860
static IPanel_Credit* MakeCredit()
{
    return new CPanel_Credit;
}

// ---- The how-to-play movie

/** The two files of a movie. */
struct MovieFiles {
    const char* rvb;               ///< The movie itself. Its path is also the movie's name in the cache.
    const char* mtx;               ///< The pictures of the movie.
};
/** The tutorial's movie for Japan. */
// GLOBAL: GC471 0x00780f28
static MovieFiles tutorialFiles = { "data/2d_boost/tutorial.rvb", "data/2d_boost/tutorial.mtx" };
/** The tutorial's movie for all other regions. */
// GLOBAL: GC471 0x00780f30
static MovieFiles tutorialFilesEnglish = { "data/2d_boost/tutorial_eng.rvb", "data/2d_boost/tutorial_eng.mtx" };
/**
 * Labels of the tutorial's movie, for CTutorial2DTask::Goto().
 *
 * First a pair for each page, to open and to close it. Then the sign about automatic play: the program plays, now you
 * play, no sign. The last entry is not used.
 */
// GLOBAL: GC471 0x006e94d0
static const char kTutorialLabels[][64] = {
    "jf_00_tutorial_start", "jf_00_tutorial_end",
    "jf_hit_start", "jf_hit_end",
    "jf_critical_start", "jf_critical_end",
    "jf_slide_start", "jf_slide_end",
    "jf_hit2_start", "jf_hit2_end",
    "jf_hold_start", "jf_hold_end",
    "jf_gage_start", "jf_gage_end",
    "jf_11_other_start", "jf_11_other_end",
    "jf_t_auto", "jf_t_lets", "jf_t_off", "NONE"
};

// FUNCTION: GC471 0x005f3520
void CTutorial2DTask::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
}

// FUNCTION: GC471 0x005f3530
int CTutorial2DTask::State()
{
    return state;
}

// FUNCTION: GC471 0x005f3550
bool CTutorial2DTask::Loaded()
{
    return state != COMMON_LOADING;
}

// FUNCTION: GC471 0x005f3570
CTutorial2DTask* Tutorial2D()
{
    return tutorial2D;
}

// FUNCTION: GC471 0x005f3580
void CTutorial2DTask::Goto(int label)
{
    if (state == COMMON_READY) {
        movie.Get()->Goto(kTutorialLabels[label]);
    }
}

// FUNCTION: GC471 0x005f35c0
void CTutorial2DTask::Term()
{
    if (Region() == 0) {
        Movies()->cache.Get()->Drop(tutorialFiles.rvb);
    } else {
        Movies()->cache.Get()->Drop(tutorialFilesEnglish.rvb);
    }
    Movies()->RemoveHandler(this);
}

// FUNCTION: GC471 0x005f3640 ??1CTutorial2DTask@@UAE@XZ
CTutorial2DTask::~CTutorial2DTask()
{
    tutorial2D = NULL;
}

// FUNCTION: GC471 0x005f36d0 ??0CTutorial2DTask@@QAE@XZ
CTutorial2DTask::CTutorial2DTask()
{
    tutorial2D = this;
    state = 0;
}

// FUNCTION: GC471 0x005f3730
void CTutorial2DTask::Update()
{
    switch (state) {
    case COMMON_LOADING:
        if (Movies()->cache.Get()->Loaded()) {
            if (Region() == 0) {
                movie = Movies()->cache.Get()->Make(tutorialFiles.rvb);
            } else {
                movie = Movies()->cache.Get()->Make(tutorialFilesEnglish.rvb);
            }
            state = COMMON_READY;
        }
        break;
    }
}

// FUNCTION: GC471 0x005f3850
void CTutorial2DTask::Init()
{
    state = COMMON_LOADING;
    movie.Clear(0);
    Movies()->AddHandler(this);
    if (Region() == 0) {
        Movies()->cache.Get()->Request(tutorialFiles.rvb, tutorialFiles.mtx);
    } else {
        Movies()->cache.Get()->Request(tutorialFilesEnglish.rvb, tutorialFilesEnglish.mtx);
    }
    Movies()->cache.Get()->StartLoading();
}

// FUNCTION: GC471 0x005f3910
void CTutorial2DTask::Draw()
{
    if (state == COMMON_READY) {
        Movies()->Draw(movie, 1300.0f, 0);
    }
}

// ---- Running text

// FUNCTION: GC471 0x005f3960
void RunningText::Restart()
{
    x = (float)ScreenWidth();
}

/** A corner of a picture in screen pixels, for RunningText::Draw(). 28 bytes. */
struct ScreenVertex {
    float x,                       ///< Pixels from the left.
          y,                       ///< Pixels from the top.
          z,                       ///< Always 0.
          w;                       ///< Always 1.
    D3DCOLOR color;                ///< Color to multiply the picture with, ARGB.
    float u,                       ///< Place in the picture, 0 left to 1 right.
          v;                       ///< Place in the picture, 0 top to 1 bottom.
};
/** The fields of a ScreenVertex, for Direct3D. */
const DWORD kScreenFormat = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;

// FUNCTION: GC471 0x005f3980
void RunningText::Draw()
{
    if (ready && !TextCovered()) {
        IDirect3DTexture9* texture = image.Data();
        if (texture != NULL) {
            float textWidth = (float)image.Width();
            float textHeight = (float)image.Height();
            GetDevice()->SetFVF(kScreenFormat);
            DWORD blend, oldSource, dest, magFilter, minify, addressU, addressV, unusedMode, unused2;
            GetDevice()->GetRenderState(D3DRS_ALPHABLENDENABLE, &blend);
            GetDevice()->GetRenderState(D3DRS_SRCBLEND, &oldSource);
            GetDevice()->GetRenderState(D3DRS_DESTBLEND, &dest);
            GetDevice()->GetSamplerState(0, D3DSAMP_MAGFILTER, &magFilter);
            GetDevice()->GetSamplerState(0, D3DSAMP_MINFILTER, &minify);
            GetDevice()->GetSamplerState(0, D3DSAMP_ADDRESSU, &addressU);
            GetDevice()->GetSamplerState(0, D3DSAMP_ADDRESSV, &addressV);
            GetDevice()->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            GetDevice()->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            GetDevice()->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            GetDevice()->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            GetDevice()->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            if ((back & 0xff000000) != 0) {
                GetDevice()->SetTexture(0, NULL);
                ScreenVertex band[4] = {
                    { 0.0f, y, 0.0f, 1.0f, back, 0.0f, 0.0f },
                    { 0.0f + ScreenWidth(), y, 0.0f, 1.0f, back, 0.0f, 0.0f },
                    { 0.0f, y + textHeight, 0.0f, 1.0f, back, 0.0f, 0.0f },
                    { 0.0f + ScreenWidth(), y + textHeight, 0.0f, 1.0f, back, 0.0f, 0.0f }
                };
                GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, band, sizeof(ScreenVertex));
            }
            GetDevice()->SetTexture(0, texture);
            ScreenVertex savedVertices[4] = {
                { x, y, 0.0f, 1.0f, color, 0.0f, 0.0f },
                { x + textWidth, y, 0.0f, 1.0f, color, 1.0f, 0.0f },
                { x, y + textHeight, 0.0f, 1.0f, color, 0.0f, 1.0f },
                { x + textWidth, y + textHeight, 0.0f, 1.0f, color, 1.0f, 1.0f }
            };
            GetDevice()->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, savedVertices, sizeof(ScreenVertex));
            GetDevice()->SetTexture(0, NULL);
            GetDevice()->SetRenderState(D3DRS_ALPHABLENDENABLE, blend);
            GetDevice()->SetRenderState(D3DRS_SRCBLEND, oldSource);
            GetDevice()->SetRenderState(D3DRS_DESTBLEND, dest);
            GetDevice()->SetSamplerState(0, D3DSAMP_MAGFILTER, magFilter);
            GetDevice()->SetSamplerState(0, D3DSAMP_MINFILTER, minify);
            GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSU, addressU);
            GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSV, addressV);
        }
        x -= speed;
        if (x < -image.Width()) {
            Restart();
        }
    }
}

// FUNCTION: GC471 0x005f4120 ??1RunningText@@QAE@XZ
RunningText::~RunningText()
{
}

// FUNCTION: GC471 0x005f4140 ??0RunningText@@QAE@XZ
RunningText::RunningText()
{
    ready = false;
}

// FUNCTION: GC471 0x005f4160
void RunningText::Setup(const wchar_t* text, const wchar_t* font, int size, int newY, float newSpeed, D3DCOLOR newColor, D3DCOLOR newBack)
{
    ready = image.Make(GameWindow(), GetDevice(), text, font, 1, size, 0, 1, -1, -1, 2);
    if (ready) {
        x = (float)ScreenWidth();
        y = (float)newY;
        color = newColor;
        back = newBack;
        speed = newSpeed;
    }
}

/** Makes the CPanel_Roulette. Called by CCommon2DTask::Init(). */
// FUNCTION: GC471 0x005f4210
static IPanel_Roulette* MakeRoulette()
{
    return new CPanel_Roulette;
}

// FUNCTION: GC471 0x005f4290
static void DrawRoulette()
{
    float mine[4][2] = { { 109.0f, 308.0f }, { 417.0f, 308.0f }, { 109.0f, 628.0f }, { 417.0f, 628.0f } };
    float command[4][2] = { { 119.0f, 315.0f }, { 407.0f, 315.0f }, { 119.0f, 621.0f }, { 407.0f, 621.0f } };
    BeginJackets(GetDevice());
    for (int i = 0; i < 4; i++) {
        if (rouletteAlpha[i] >= 0.0f && rouletteJackets[i] != NULL) {
            rouletteAlpha[i] = AppTimer()->Seconds() * 5.0f + rouletteAlpha[i] > 1.0f ? 1.0f : AppTimer()->Seconds() * 5.0f + rouletteAlpha[i];
            if (i == Options()->localPlayer) {
                rouletteJackets[i]->DrawReady(GetDevice(), 0, mine[i][0] + 98.0f, mine[i][1] + 98.0f, 1.0f, 1.0f, rouletteAlpha[i], 0);
            } else {
                rouletteJackets[i]->DrawReady(GetDevice(), 0, command[i][0] + 98.0f, command[i][1] + 98.0f, 1.0f, 1.0f, rouletteAlpha[i], 0);
            }
        }
    }
    EndJackets(GetDevice());
}

// ---- The movie system

/**
 * The draw list's command for a movie. 20 bytes.
 *
 * Made by CMovieManager::Draw() and carried out in `drawlist.cpp`, or in `port/flow/movies.cpp` in our program. The
 * copy in the draw list does not count as a holder of the three objects.
 */
struct MovieDraw {
    /** Holds nothing. Leaves #target and #unknown10 unset. */
    // EXTERN: GC471 0x0063b920
    MovieDraw();
    /** Lets go of movie, renderer and player. */
    // EXTERN: GC471 0x0063b8b0
    ~MovieDraw();

    MoviePlayerPtr player;         ///< +00 Player that moves the movie on and draws it.
    MovieRendererPtr renderer;     ///< +04 What it is drawn with. The original's draw function does not look at it.
    MoviePtr movie;                ///< +08 The movie.
    Texture* target;               ///< +0C Texture to draw into, or NULL for the screen.
    int unknown10;                 ///< Unknown. Nothing in the decompiled source uses it.
};
/** Kinds of commands in a DrawList that this file adds, see DrawList::Add(). */
enum {
    DRAW_MOVIE = 4,                ///< A MovieDraw.
    DRAW_CALL = 5                  ///< A DrawCall.
};

/** The kind of a MovieDraw, always #DRAW_MOVIE. Called by AddMovieDraw(). */
// FUNCTION: GC471 0x00432740
static unsigned MovieDrawKind()
{
    return DRAW_MOVIE;
}

/**
 * Adds a movie to a draw list.
 * @param list     A list from DrawLists::Take().
 * @param depth    Place in the order. Larger numbers are in front.
 * @param command  The movie. Copied byte by byte.
 * @return True, or false when the list is full.
 * @callers CMovieManager::Draw()
 */
// FUNCTION: GC471 0x00432980
static bool AddMovieDraw(DrawList* list, float depth, const MovieDraw& command)
{
    return list->Add(MovieDrawKind(), depth, &command, sizeof(command));
}

/** The kind of a DrawCall, always #DRAW_CALL. Called by AddDrawCall(). */
// FUNCTION: GC471 0x004253c0
static unsigned DrawCallKind()
{
    return DRAW_CALL;
}

// FUNCTION: GC471 0x00425610
bool AddDrawCall(DrawList* list, float depth, const DrawCall& command)
{
    return list->Add(DrawCallKind(), depth, &command, sizeof(command));
}

// FUNCTION: GC471 0x005f44b0
void EndMovieManager()
{
    if (movieManager != NULL) {
        delete movieManager;
        movieManager = NULL;
    }
}

// FUNCTION: GC471 0x005f4500
CMovieManager* MovieManager()
{
    return movieManager;
}

// FUNCTION: GC471 0x005f4510
int CMovieManager::RemoveHandler(Anim::IFrameLabelHandler* handler)
{
    return player.Get()->RemoveHandler(handler);
}

// FUNCTION: GC471 0x005f4540
int CMovieManager::AddHandler(Anim::IFrameLabelHandler* handler)
{
    return player.Get()->AddHandler(handler);
}

// FUNCTION: GC471 0x005f4570 ??1CMovieManager@@UAE@XZ
CMovieManager::~CMovieManager()
{
}

// FUNCTION: GC471 0x005f45f0 ??0CMovieManager@@QAE@XZ
CMovieManager::CMovieManager()
{
    player.Make();
    renderer = (&factory)->Renderer();
    player.Get()->SetRenderer(renderer.Get());
    player.Get()->SetUnknown(0);
    cache.Make();
    cache.Get()->SetRenderer(renderer.Get());
    cache.Get()->SetFactory(&factory);
}

// FUNCTION: GC471 0x005f4740
void StartMovieManager()
{
    if (movieManager == NULL) {
        movieManager = new CMovieManager;
    }
}

// FUNCTION: GC471 0x005f47d0
void CMovieManager::Draw(MoviePtr movie, float depth, Texture* target)
{
    DrawList* list;
    Lists()->Take(&list);
    MovieDraw command;
    command.player = player;
    command.renderer = renderer;
    command.movie = movie;
    command.target = target;
    AddMovieDraw(list, depth, command);
    Lists()->Give(list);
}

// ---- The common part of the panels

// FUNCTION: GC471 0x005f48b0
bool CCommonPanel::IsShown()
{
    return shown;
}

// FUNCTION: GC471 0x005f48d0
void CCommonPanel::Hide()
{
    if (shown) {
        if ("" != hideLabel) {
            movie.Get()->Goto(hideLabel.c_str());
        }
        shown = false;
    }
}

// FUNCTION: GC471 0x005f4930
void CCommonPanel::Show()
{
    if (!shown) {
        if ("" != showLabel) {
            movie.Get()->Goto(showLabel.c_str());
        }
        shown = true;
    }
}

// FUNCTION: GC471 0x005f4990 ??1CCommonPanel@@UAE@XZ
CCommonPanel::~CCommonPanel()
{
    movie.Clear(0);
}

// FUNCTION: GC471 0x005f4a40
void CCommonPanel::Setup(MoviePtr newMovie, const char* newShowLabel, const char* newHideLabel)
{
    movie = newMovie;
    if (newShowLabel != NULL) {
        showLabel = newShowLabel;
    }
    if (newHideLabel != NULL) {
        hideLabel = newHideLabel;
    }
    shown = false;
}

// FUNCTION: GC471 0x005f4ad0 ??0CCommonPanel@@QAE@XZ
CCommonPanel::CCommonPanel()
{
    movie.Clear(0);
    showLabel = "";
    hideLabel = "";
    shown = false;
}

// ---- The common movie

/** The common movie for Japan. */
// GLOBAL: GC471 0x00781280
static MovieFiles commonFiles = { "data/2d_boost/common.rvb", "data/2d_boost/common.mtx" };
/** The common movie for all other regions. */
// GLOBAL: GC471 0x00781288
static MovieFiles commonFilesEnglish = { "data/2d_boost/common_eng.rvb", "data/2d_boost/common_eng.mtx" };

// FUNCTION: GC471 0x005f4bb0
int CCommon2DTask::State()
{
    return state;
}

// FUNCTION: GC471 0x005f4bd0
CCommon2DTask* Common2D()
{
    return common2D;
}

// FUNCTION: GC471 0x005f4be0
void CCommon2DTask::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    credit->OnFrameLabel(clip, frame);
    time->OnFrameLabel(clip, frame);
    netOut->OnFrameLabel(clip, frame);
    netIn->OnFrameLabel(clip, frame);
    headphone->OnFrameLabel(clip, frame);
    present->OnFrameLabel(clip, frame);
    newEntryBonus->OnFrameLabel(clip, frame);
    message->OnFrameLabel(clip, frame);
    roulette->OnFrameLabel(clip, frame);
}

// FUNCTION: GC471 0x005f4d50
void CCommon2DTask::HideError()
{
    if (state == COMMON_READY && errorShown != 0) {
        movie.Get()->Goto("jf_error_fo");
        errorShown = 0;
    }
}

// FUNCTION: GC471 0x005f4d90
void CCommon2DTask::HideAnnouncement(int index)
{
    if (state == COMMON_READY && index < (int)announcements.size()) {
        announcements[index].on = 0;
    }
}

// FUNCTION: GC471 0x005f4dd0
void CCommon2DTask::ShowAnnouncement(int index)
{
    if (state == COMMON_READY && index < (int)announcements.size()) {
        announcements[index].on = 1;
    }
}

// FUNCTION: GC471 0x005f4e10
void CCommon2DTask::HideInsert()
{
    if (state == COMMON_READY && insertShown != 0) {
        movie.Get()->Goto("jf_insert_end");
        insertShown = 0;
    }
}

// FUNCTION: GC471 0x005f4e50
void CCommon2DTask::HideDemo()
{
    if (state == COMMON_READY && demoShown != 0) {
        movie.Get()->Goto("jf_demo_end");
        demoShown = 0;
    }
}

// FUNCTION: GC471 0x005f4e90
void CCommon2DTask::ShowDemo()
{
    if (state == COMMON_READY && demoShown == 0) {
        movie.Get()->Goto("jf_demo_start");
        demoShown = 1;
    }
}

// FUNCTION: GC471 0x005f4ed0
void CCommon2DTask::HideControls()
{
    if (state == COMMON_READY && controlsShown != 0) {
        movie.Get()->Goto("jf_ctrl_end");
        controlsShown = 0;
    }
}

/**
 * Shows one text of the booster guide.
 * @param movie  The common movie.
 * @param part   Which of the three places, from 1.
 * @param text   Number of the text, 1 to 15, see the table at CCommon2DTask::ShowControls(). #GUIDE_NONE and other
 *               numbers leave the old text.
 * @callers CCommon2DTask::ShowControls()
 */
// FUNCTION: GC471 0x005f4f10
static void SetControlText(MoviePtr movie, int part, int text)
{
    if (text == GUIDE_NONE) {
        return;
    }
    char clip[64];
    sprintf(clip, "imc_ctrl_anim/imc_ctrl/imc_ctrl_label%d", part);
    switch (text) {
    case 1:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx01a");
        break;
    case 2:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx01b");
        break;
    case 3:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx02");
        break;
    case 4:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx03");
        break;
    case 5:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx04");
        break;
    case 6:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx05");
        break;
    case 7:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx06");
        break;
    case 8:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx07");
        break;
    case 9:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx13");
        break;
    case 10:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx14b");
        break;
    case 11:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx08");
        break;
    case 12:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx09");
        break;
    case 13:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx10");
        break;
    case 14:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx11");
        break;
    case 15:
        movie.Get()->GotoAt(clip, "jf_ctrl_tx14");
        break;
    }
}

// FUNCTION: GC471 0x005f51a0
void CCommon2DTask::EndOnlineWait()
{
    if (state == COMMON_READY && onlineShown != 0) {
        movie.Get()->Goto("jf_vsw_online_end");
        onlineShown = 0;
    }
}

// FUNCTION: GC471 0x005f51e0
void CCommon2DTask::HideVersusWait()
{
    if (state == COMMON_READY && versusShown != 0) {
        movie.Get()->Goto("jf_vsw_off");
        versusShown = 0;
    }
}

// FUNCTION: GC471 0x005f5220
void CCommon2DTask::ShowVersusWait()
{
    if (state == COMMON_READY && versusShown == 0) {
        movie.Get()->Goto("jf_vsw_on");
        versusShown = 1;
    }
}

// FUNCTION: GC471 0x005f5260
void CCommon2DTask::HideNowLoading()
{
    if (state == COMMON_READY && loadingShown != 0) {
        movie.Get()->Goto("jf_now_off");
        loadingShown = 0;
    }
}

// FUNCTION: GC471 0x005f52a0
void CCommon2DTask::ShowNowLoading()
{
    if (state == COMMON_READY && loadingShown == 0) {
        movie.Get()->Goto("jf_now_on");
        loadingShown = 1;
    }
}

// FUNCTION: GC471 0x005f52e0
void CCommon2DTask::HideFoot()
{
    if (state == COMMON_READY && footShown != 0) {
        movie.Get()->Goto("jf_foot_fo");
        footShown = 0;
    }
}

// FUNCTION: GC471 0x005f5320
void CCommon2DTask::ShowFoot()
{
    if (state == COMMON_READY && footShown == 0) {
        movie.Get()->Goto("jf_foot_fi");
        footShown = 1;
    }
}

// FUNCTION: GC471 0x005f5360
void CCommon2DTask::LineOff()
{
    if (state == COMMON_READY) {
        movie.Get()->Goto("jf_line_off");
    }
}

// FUNCTION: GC471 0x005f5390
void CCommon2DTask::LineOn()
{
    if (state == COMMON_READY) {
        movie.Get()->Goto("jf_line_on");
    }
}

// FUNCTION: GC471 0x005f53c0
void CCommon2DTask::HideHead()
{
    if (state == COMMON_READY && headShown != 0) {
        movie.Get()->Goto("jf_head_fo");
        headShown = 0;
    }
}

// FUNCTION: GC471 0x005f5400
void CCommon2DTask::ShowHead()
{
    if (state == COMMON_READY && headShown == 0) {
        movie.Get()->Goto("jf_head_fi");
        movie.Get()->Goto("jf_line_on");
        headShown = 1;
    }
}

// FUNCTION: GC471 0x005f5460
void CCommon2DTask::HideAnnouncements()
{
    if (state == COMMON_READY) {
        for (std::vector<Announcement>::iterator it = announcements.begin(); it != announcements.end(); ++it) {
            (*it).on = 0;
        }
    }
}

// FUNCTION: GC471 0x005f54c0
void CCommon2DTask::ShowControls(int layout, int left, int middle, int right, bool force)
{
    if (state == COMMON_READY && (force || controlsShown == 0)) {
        switch (layout) {
        case 0:
            movie.Get()->Goto("jf_ctrl_xxx");
            break;
        case 1:
            movie.Get()->Goto("jf_ctrl_1");
            break;
        case 2:
            movie.Get()->Goto("jf_ctrl_2");
            break;
        case 3:
            movie.Get()->Goto("jf_ctrl_3");
            break;
        case 4:
            movie.Get()->Goto("jf_ctrl_alone");
            break;
        case 5:
            movie.Get()->Goto("jf_ctrl_alone2");
            break;
        case 6:
            movie.Get()->Goto("jf_ctrl_alone3");
            break;
        }
        SetControlText(movie, 1, left);
        SetControlText(movie, 2, middle);
        SetControlText(movie, 3, right);
        movie.Get()->Goto("jf_ctrl_start");
        controlsShown = 1;
    }
}

// FUNCTION: GC471 0x005f5670
void CCommon2DTask::Draw()
{
    if (state == COMMON_READY) {
        Movies()->Draw(movie, 1800.0f, 0);
        credit->Draw();
        time->Draw();
        netOut->Draw();
        netIn->Draw();
        headphone->Draw();
        present->Draw();
        newEntryBonus->Draw();
        message->Draw();
        roulette->Draw();
    }
}

// FUNCTION: GC471 0x005f57d0
void CCommon2DTask::DropAnnouncement(int index)
{
    if (index < (int)announcements.size()) {
        if (announcements[index].text != NULL) {
            delete announcements[index].text;
            announcements[index].text = NULL;
            announcements[index].on = 0;
        }
    }
}

// FUNCTION: GC471 0x005f5870
void CCommon2DTask::Term()
{
    credit = 0;
    time = 0;
    netOut = 0;
    netIn = 0;
    headphone = 0;
    present = 0;
    newEntryBonus = 0;
    message = 0;
    roulette = 0;
    if (Region() == 0) {
        Movies()->cache.Get()->Drop(commonFiles.rvb);
    } else {
        Movies()->cache.Get()->Drop(commonFilesEnglish.rvb);
    }
    Movies()->RemoveHandler(this);
    for (std::vector<Announcement>::iterator it = announcements.begin(); it != announcements.end(); ++it) {
        if ((*it).text != NULL) {
            delete (*it).text;
        }
    }
    announcements.clear();
    current = -1;
}

// FUNCTION: GC471 0x005f5b70 ??1CCommon2DTask@@UAE@XZ
CCommon2DTask::~CCommon2DTask()
{
    common2D = NULL;
}

// FUNCTION: GC471 0x005f5cb0 ??0CCommon2DTask@@QAE@XZ
CCommon2DTask::CCommon2DTask()
{
    common2D = this;
    announcements.clear();
    state = 0;
}

// FUNCTION: GC471 0x005f5de0
void CCommon2DTask::Init()
{
    state = COMMON_LOADING;
    headShown = 0;
    footShown = 0;
    loadingShown = 0;
    versusShown = 0;
    onlineShown = 0;
    controlsShown = 0;
    demoShown = 0;
    insertShown = 0;
    errorShown = 0;
    movie.Clear(0);
    Movies()->AddHandler(this);
    if (Region() == 0) {
        Movies()->cache.Get()->Request(commonFiles.rvb, commonFiles.mtx);
    } else {
        Movies()->cache.Get()->Request(commonFilesEnglish.rvb, commonFilesEnglish.mtx);
    }
    Movies()->cache.Get()->StartLoading();
    credit = MakeCredit();
    time = MakeTime();
    netOut = MakeNetOut();
    netIn = MakeNetIn();
    headphone = MakeHeadphone();
    present = MakePresent();
    newEntryBonus = MakeNewEntryBonus();
    message = MakeMessage();
    roulette = MakeRoulette();
    for (std::vector<Announcement>::iterator it = announcements.begin(); it != announcements.end(); ++it) {
        if ((*it).text != NULL) {
            delete (*it).text;
        }
    }
    announcements.clear();
    current = -1;
    lastCredits = -1;
    lastCoins = -1;
    lastOpen = false;
}

// FUNCTION: GC471 0x005f61b0
int CCommon2DTask::SetAnnouncementWide(int index, int rank, const wchar_t* text, const wchar_t* font, int size, int y, float speed, D3DCOLOR color, D3DCOLOR back)
{
    int made = 0;
    if (index < (int)announcements.size()) {
        if (announcements[index].text != NULL) {
            delete announcements[index].text;
        }
        announcements[index].text = new RunningText;
        if (announcements[index].text != NULL) {
            announcements[index].text->Setup(text, font, size, y, speed, color, back);
            announcements[index].rank = rank;
            made = 1;
        }
    }
    return made;
}

// FUNCTION: GC471 0x005f62e0
int CCommon2DTask::AddAnnouncementWide(int rank, const wchar_t* text, const wchar_t* font, int size, int y, float speed, D3DCOLOR color, D3DCOLOR back)
{
    int index = announcements.size();
    Announcement entry;
    entry.rank = rank;
    entry.on = 0;
    entry.text = new RunningText;
    if (entry.text != NULL) {
        entry.text->Setup(text, font, size, y, speed, color, back);
        announcements.push_back(entry);
    } else {
        index = -1;
    }
    return index;
}

// FUNCTION: GC471 0x005f6390
int CCommon2DTask::SetAnnouncement(int index, int rank, const char* text, const char* font, int size, int y, float speed, D3DCOLOR color, D3DCOLOR back)
{
    wchar_t wideText[1024];
    wchar_t wideFont[1024];
    MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, text, -1, wideText, 2048);
    MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, font, -1, wideFont, 2048);
    return SetAnnouncementWide(index, rank, wideText, wideFont, size, y, speed, color, back);
}

// FUNCTION: GC471 0x005f6430
int CCommon2DTask::AddAnnouncement(int rank, const char* text, const char* font, int size, int y, float speed, D3DCOLOR color, D3DCOLOR back)
{
    wchar_t wideText[1024];
    wchar_t wideFont[1024];
    MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, text, -1, wideText, 2048);
    MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, font, -1, wideFont, 2048);
    return AddAnnouncementWide(rank, wideText, wideFont, size, y, speed, color, back);
}

// FUNCTION: GC471 0x005f64d0
void CCommon2DTask::ShowError(int code, int value, int extra, bool withId)
{
    if (state == COMMON_READY && errorShown == 0) {
        int kind = (code >> 8) & 15;
        const char** row = Texts()->Row(49, NULL);
        char parts[8][256];              // title, place, code, three lines, names of the two values
        strcpy(parts[0], row[kind * 4 + 4]);
        strcpy(parts[1], row[0]);
        strcpy(parts[2], row[1]);
        strcpy(parts[3], row[kind * 4 + 5]);
        strcpy(parts[4], row[kind * 4 + 6]);
        strcpy(parts[5], row[kind * 4 + 7]);
        strcpy(parts[6], row[2]);
        strcpy(parts[7], row[3]);
        SetMovieText(movie, "/imc_error/imc_err_title/imc_err_title_text/txt_err_title", parts[0]);
        SetMovieText(movie, "/imc_error/imc_err_base/imc_err_sub_text/txt_err_sub", parts[1]);
        char whole[1024];
        if (!withId) {
            sprintf(whole, "\n%s%03X\n\n%s\n%s\n%s\n\n%s %d\n%s %d\n\n\n%d.%02d.%02d%s", parts[2], code, parts[3], parts[4], parts[5], parts[6], value,
                    parts[7], extra, VERSION->major, VERSION->minor, VERSION->revision, COINS->revision);
        } else {
            char id[32];
            _tcsncpy_s(id, sizeof(id), ThisMachine()->Name(), _TRUNCATE);
            sprintf(whole, "\n%s%03X, %c %c %c%c%c %c%c%c %c%c%c %c\n\n%s\n%s\n%s\n\n%s %d\n%s %d\n\n\n%d.%02d.%02d%s", parts[2], code,
                    id[4], id[8], id[2], id[3], id[0], id[7], id[10], id[1], id[5], id[11], id[6], id[9], parts[3], parts[4], parts[5],
                    parts[6], value, parts[7], extra, VERSION->major, VERSION->minor, VERSION->revision, COINS->revision);
        }
        SetMovieText(movie, "/imc_error/imc_err_base/imc_err_base_text/txt_err_base", whole);
        movie.Get()->Goto("jf_error_fi");
        errorShown = 1;
        GuideVoice()->Start(0, "SE_ERROR_FIX", 0, 0, 0, 0);
    }
}

// FUNCTION: GC471 0x005f6b00
void CCommon2DTask::UpdateInsert(bool force)
{
    if (state == COMMON_READY) {
        if (Link()->IsLinked() != 0 || COINS->tournament == 0) {
            movie.Get()->Goto("jf_taikai_txt_off");
        } else {
            movie.Get()->Goto("jf_taikai_txt_Dn_on");
        }
        bool open = Coin()->MinutesOpen() != 0;
        if (force || (insertShown != 0 && (lastCredits != Coin()->Credits() || lastCoins != Coin()->Coins() || lastOpen != open))) {
            if (Coin()->CanStart()) {
                movie.Get()->Goto("jf_istb_play");
            } else if (!open) {
                movie.Get()->Goto("jf_istb_xxx");
            } else {
                movie.Get()->Goto("jf_istb_insert");
                SetMovieText(movie, "/imc_insert/imc_insert_tb/imc_insert_text/txt_insert", "%d/%d", Coin()->Coins(), COINS->coinsPerCredit);
            }
            lastCredits = Coin()->Credits();
            lastCoins = Coin()->Coins();
            lastOpen = open;
        }
    }
}

// FUNCTION: GC471 0x005f6ca0
void CCommon2DTask::ShowInsert(int kind)
{
    if (state == COMMON_READY && insertShown == 0) {
        if (kind == 0) {
            movie.Get()->Goto("jf_com_title");
        } else if (kind == 1) {
            movie.Get()->Goto("jf_com_ranking");
        } else {
            movie.Get()->Goto("jf_com_all");
        }
        UpdateInsert(true);
        movie.Get()->Goto("jf_insert_start");
        insertShown = 1;
    }
}

// FUNCTION: GC471 0x005f6d50
void CCommon2DTask::Update()
{
    switch (state) {
    case COMMON_LOADING:
        if (Movies()->cache.Get()->Loaded()) {
            if (Region() == 0) {
                movie = Movies()->cache.Get()->Make(commonFiles.rvb);
            } else {
                movie = Movies()->cache.Get()->Make(commonFilesEnglish.rvb);
            }
            ((PanelMovie*)movie.Get())->GotoNumber(2);
            movie.Get()->Goto("jf_com_all");
            SetMovieText(movie, "/imc_foot/imc_foot_ver/ifoot_ver_text/txt_foot_ver", "VER %d.%02d", VERSION->major, VERSION->minor);
            credit->Setup(movie, 0, 0);
            time->Setup(movie, "jf_time_on", "jf_time_off");
            movie.Get()->Goto("jf_time_off");
            netOut->Setup(movie, "jf_nesys_off", "jf_nesys_xxx");
            netIn->Setup(movie, "jf_local_off", "jf_local_xxx");
            headphone->Setup(movie, 0, 0);
            present->Setup(movie, "jf_prsn_start", "jf_prsn_end");
            newEntryBonus->Setup(movie, "jf_prsnnew_start", "jf_prsnnew_end");
            message->Setup(movie, 0, 0);
            roulette->Setup(movie, "jf_mselect_start", "jf_mselect_end");
            state = COMMON_READY;
        }
        break;
    case COMMON_READY:
        UpdateInsert(false);
        credit->Update();
        time->Update();
        netOut->Update();
        netIn->Update();
        headphone->Update();
        present->Update();
        newEntryBonus->Update();
        message->Update();
        roulette->Update();
        int best = -1;
        int lowest = 999999;
        for (int i = 0; i < (int)announcements.size(); i++) {
            if (announcements[i].text != NULL && announcements[i].on && announcements[i].rank < lowest) {
                best = i;
                lowest = announcements[i].rank;
            }
        }
        if (best >= 0) {
            if (best != current) {
                current = best;
                announcements[current].text->Restart();
            }
            announcements[current].text->Draw();
        }
        break;
    }
}

// ---- What a panel does unless its class says otherwise ----

// FUNCTION: GC471 0x0040c9b0 ?Update@CCommonPanel@@UAEXXZ
void CCommonPanel::Update()
{
}

// FUNCTION: GC471 0x0042b090 ?OnFrameLabel@CCommonPanel@@UAEXPAVInstance@Anim@@PAVFrame@3@@Z
void CCommonPanel::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
}

// FUNCTION: GC471 0x0063b8b0
MovieDraw::~MovieDraw()
{
}

// FUNCTION: GC471 0x0063b990
DrawCall::~DrawCall()
{
}

// FUNCTION: GC471 0x0063b9a0
DrawCall::DrawCall()
{
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00432380 ??_GCCommon2DTask@@UAEPAXI@Z
// FUNCTION: GC471 0x004325f0 ??_ECCommon2DTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x00432680 ??_GCCommonPanel@@UAEPAXI@Z
// FUNCTION: GC471 0x004326b0 ??_ECCommonPanel@@W7AEPAXI@Z
// FUNCTION: GC471 0x004326e0 ??_GCRefCountObj@@UAEPAXI@Z
// FUNCTION: GC471 0x00432750 ??_GCMovieManager@@UAEPAXI@Z
// FUNCTION: GC471 0x00432fe0 ??_GCPanel_Credit@@UAEPAXI@Z
// FUNCTION: GC471 0x004330e0 ??_ECPanel_Credit@@W7AEPAXI@Z
// FUNCTION: GC471 0x00433cb0 ??_GCPanel_Message@@UAEPAXI@Z
// FUNCTION: GC471 0x00433d30 ??_ECPanel_Message@@W7AEPAXI@Z
// FUNCTION: GC471 0x00435780 ??_GCPanel_NetIn@@UAEPAXI@Z
// FUNCTION: GC471 0x00435d30 ??_ECPanel_NetIn@@W7AEPAXI@Z
// FUNCTION: GC471 0x00435f50 ??_GCTutorial2DTask@@UAEPAXI@Z
// FUNCTION: GC471 0x00435f80 ??_ECTutorial2DTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x00433040 ??1CPanel_Credit@@UAE@XZ
// FUNCTION: GC471 0x00433d10 ??1CPanel_Message@@UAE@XZ
// FUNCTION: GC471 0x00435800 ??1CPanel_NetIn@@UAE@XZ
// FUNCTION: GC471 0x00435820 ??_GIPanel_Credit@@UAEPAXI@Z
// FUNCTION: GC471 0x00435d20 ??_EIPanel_Credit@@W7AEPAXI@Z
// FUNCTION: GC471 0x004357e0 ??1IPanel_Credit@@UAE@XZ
// EXTERN: GC471 0x004357e0 ??1IPanel_NetIn@@UAE@XZ

// A function in a header of the C library, in every file that calls it.
// FUNCTION: GC471 0x00432660 __tcsncpy_s
// FUNCTION: GC471 0x005f41f0 _time

// FUNCTION: GC471 0x00650cb0
bool SetMovieText(MoviePtr movie, const char* field, const char* format, ...)
{
    va_list list;
    va_start(list, format);
    {
        char text[512];
        vsprintf(text, format, list);
        va_end(list);
        return movie.Get()->SetText(field, text);
    }
}
