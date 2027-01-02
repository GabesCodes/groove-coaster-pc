/**
 * @file
 * The screen for the kind of game, and the navigator's figure of all menus. See `selectgame.h`.
 */
/** Keeps newer compilers from warning about sprintf() and the like. */
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include "selectmusic.h"
#include "selectgame.h"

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
// EXTERN: GC471 0x00505785
// _sprintf

// ---- Drawing ----

/// Opens a picture for a menu. ResourceBoostTexture::Request() then starts loading it.
/// @param path        Path of the file.
/// @param[out] error  Gets an error code. NULL if nobody wants it, as here.
/// @param unknown3    Unknown. Always 0 here.
/// @param unknown4    Unknown. Always 0 here.
/// @return The picture. The caller gives it back with `Unknown()`.
/// @callers CSelectGameTask::Update()
// EXTERN: GC471 0x00425bf0
ResourceBoostTexture* OpenPicture(const char* path, int* error, int unknown3, int unknown4);
/**
 * Sets a matrix to the identity.
 * @param[out] matrix  Matrix to set.
 * @callers CSelectGameTask::Draw(), CGameOverTask::Draw(), CNewsTask::Draw()
 */
// EXTERN: GC471 0x00425e50
void SetIdentity(D3DXMATRIX* matrix);
/** A color made from four numbers. The same as in `tune.h`. */
struct DebugColor {
    /**
     * Makes a color.
     * @param red    0 to 255.
     * @param green  0 to 255.
     * @param blue   0 to 255.
     * @param alpha  0 invisible to 255 solid.
     */
    // EXTERN: GC471 0x004045c0
    DebugColor(unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha);
    /** The color in two forms. */
    union {
        D3DCOLOR value;            ///< As Direct3D takes it, `0xAARRGGBB`.
        unsigned char parts[4];    ///< Blue, green, red, alpha.
    };                             ///< The color.
};
/** A rectangle. The unit depends on the use, see QuadCall::rects. */
struct FloatRect {
    float left;                    ///< Left edge.
    float top;                     ///< Upper edge.
    float right;                   ///< Right edge.
    float bottom;                  ///< Lower edge.
};
/** A textured rectangle for the draw list. 128 bytes, the same as in `flow.h`. */
struct __declspec(align(16)) QuadCall {
    /** Sets only #unknown70 and #unknown74 to 0. Ours also starts with a white color and no texture. */
    // EXTERN: GC471 0x0063b730
    QuadCall();
    /** Does nothing. */
    // EXTERN: GC471 0x0063b720
    ~QuadCall();

    int kind;                      ///< 0 here. Other values are not known.
    /** Place on the screen and part of the picture. */
    union {                        // +04
        /** The same as #rects, by name. */
        struct {
            float left;            ///< Left edge on the screen in pixels.
            float top;             ///< Upper edge on the screen in pixels.
            float right;           ///< Right edge on the screen in pixels.
            float bottom;          ///< Lower edge on the screen in pixels.
            float fromX;           ///< Left edge of the part, 0 to 1.
            float fromY;           ///< Upper edge of the part, 0 to 1.
            float toX;             ///< Right edge of the part, 0 to 1.
            float toY;             ///< Lower edge of the part, 0 to 1.
        };                         ///< The same as #rects, by name.
        FloatRect rects[2];        ///< Place on the screen in pixels, then at +14 part of the picture, 0 to 1.
    };                             ///< Place on the screen and part of the picture.
    D3DCOLOR color;                ///< +24 Color and alpha that the picture is multiplied with.
    IDirect3DTexture9* texture;    ///< +28 The picture.
    int unknown2C;                 ///< Unknown. Not set here.
    D3DXMATRIX matrix;             ///< +30 Moves the rectangle. The identity here.
    int unknown70;                 ///< Unknown. Always 0, set by the constructor.
    int unknown74;                 ///< Unknown. Always 0, set by the constructor.
    int unknown78[2];              ///< Unknown. Not set here.
};
/**
 * Puts a textured rectangle on the list of things to draw.
 * @param list   The frame's list.
 * @param depth  Larger numbers are drawn later, so in front.
 * @param quad   The rectangle. The list takes a copy.
 * @callers CSelectGameTask::Draw()
 */
// EXTERN: GC471 0x00425c20
void AddQuad(DrawList* list, float depth, const QuadCall& quad);

/** Width of the screen in pixels, 720. An engine function, our program answers it itself. */
// EXTERN: GC471 0x00452fc0
float ScreenRight();
/** Height of the screen in pixels, 1280. An engine function, our program answers it itself. */
// EXTERN: GC471 0x00452fd0
float ScreenBottom();

/** Turns of the attract loop so far. The body is in `demoloop.cpp`. */
int LoopCount();

// ---- Linked machines and the network. Not decompiled ----

/** The linked game that another cabinet gathers players for. */
struct HallRules {
    char unknown00[0xC];           ///< Unknown. Nothing in this file uses it.
    unsigned short secondsLeft;    ///< +0C Seconds until that game starts.
    unsigned short songs;          ///< +0E Songs in that game.
};
/** The link to other cabinets, the part this screen uses. The same object as LinkPlay in `tune.h`. */
class HallLink {
public:
    /**
     * Whether another cabinet gathers players for a linked game. Our program always answers no.
     * @return 1 for yes. 0 also without a link or with ExpConfig::noSpecialGame.
     * @callers UpdateLink(), Greet()
     */
    // EXTERN: GC471 0x0055f850
    int IsGathering();
    /**
     * The game that is being gathered. Our program gives an empty one.
     * @return Its rules. NULL without a link.
     * @callers UpdateLink()
     */
    // EXTERN: GC471 0x0055ef60
    HallRules* Rules();
    /**
     * Whether online play is possible right now. Our program always answers no.
     * @return 1 for yes, 0 also without a link.
     * @callers CanPlayEvent()
     */
    // EXTERN: GC471 0x0055ee70
    int IsOnline();
};
/** The link to other cabinets. The same function as `Link()`. */
// EXTERN: GC471 0x0063bb10
HallLink* Hall();

// ---- State of the screen ----

/** The cards of the screen, from the top. */
enum Choice {
    CHOICE_SOLO = 0,               ///< A game alone. Can always be chosen.
    CHOICE_LINKED = 1,             ///< A game with linked cabinets.
    CHOICE_EVENT = 2,              ///< The running event.
    CHOICE_TUTORIAL = 3,           ///< The tutorial.
    CHOICE_COUNT = 4               ///< Number of cards.
#ifdef PC_EDITION
    // Two cards have no use without other cabinets and events. They have other pictures here, see `port/pc/cards.cpp`.
    ,
    CHOICE_FREE = CHOICE_LINKED,   ///< Free Play, see `port/pc/free_play.hpp`. For the game #KIND_SOLO.
    CHOICE_OPTIONS = CHOICE_EVENT  ///< The options. Opens them and stays on the screen. Or Link Play, see pc::linkCard().
#endif
};
/** Value of CGameData::controllers for each #Choice. An event for one player is changed in Leave(). */
// GLOBAL: GC471 0x0077df1c
static int choiceKinds[CHOICE_COUNT] = { KIND_SOLO, KIND_LINKED, KIND_EVENT, KIND_TUTORIAL };

/** The event's picture is shown or fades in. False while it fades out. */
// GLOBAL: GC471 0x007f1293
static bool showPicture;
/** Frames left of the event's picture fading in or out, from 9. 0 when it stands still. */
// GLOBAL: GC471 0x007f12e0
static float pictureFrames;
/** Another cabinet gathers players, as last shown by UpdateLink(). */
// GLOBAL: GC471 0x007f12e4
static bool gathering;
/** The cursor is on YES in the question whether to play the tutorial. */
// GLOBAL: GC471 0x007f12e5
static bool playTutorial;
/** Which cards can be chosen, by #Choice. Set by Prepare(). */
// GLOBAL: GC471 0x007f12e8
static bool canChoose[CHOICE_COUNT];
/** Card under the cursor, a #Choice. */
// GLOBAL: GC471 0x007f12ec
static int choice;
/** Time left on the clock, in seconds. Stands still in tournament mode (ScoreRule::alternate). */
// GLOBAL: GC471 0x007f12f0
static float timeLeft;

/** Path of the clip with the four cards. */
#define EVON "imc_select/imc_select_evon"
/** Path of the clip with the question about the tutorial. */
#define TUTORIAL_CARD EVON "/imc_tutorial_yn/imc_card_02_yn"

/**
 * The next card that can be chosen, further down.
 * @param from  A #Choice.
 * @return A #Choice, or -1 when there is none.
 * @callers ShowArrows(), CSelectGameTask::OnFrameLabel(), Choose(), Greet()
 */
// FUNCTION: GC471 0x005b3a70
static int NextChoice(int from)
{
    int next = -1;
    for (int i = from + 1; i < CHOICE_COUNT; i++) {
        if (canChoose[i]) {
            next = i;
            break;
        }
    }
    return next;
}

/**
 * The next card that can be chosen, further up.
 * @param from  A #Choice.
 * @return A #Choice, or -1 when there is none.
 * @callers ShowArrows(), CSelectGameTask::OnFrameLabel(), Choose(), Greet()
 */
// FUNCTION: GC471 0x005b3ac0
static int LastChoice(int from)
{
    int last = -1;
    for (int i = from - 1; i >= 0; i--) {
        if (canChoose[i]) {
            last = i;
            break;
        }
    }
    return last;
}

/**
 * Shows the arrows up and down where there is another card.
 * @param script  The screen's script.
 * @callers Choose(), Prepare()
 */
// FUNCTION: GC471 0x005b3bf0
static void ShowArrows(CSeq_Base* script)
{
    if (LastChoice(choice) != -1) {
        script->Movie()->GotoAt(EVON "/imc_tri_top", "jf_tri_on");
    } else {
        script->Movie()->GotoAt(EVON "/imc_tri_top", "jf_tri_off");
    }
    if (NextChoice(choice) != -1) {
        script->Movie()->GotoAt(EVON "/imc_tri_btm", "jf_tri_on");
    } else {
        script->Movie()->GotoAt(EVON "/imc_tri_btm", "jf_tri_off");
    }
}

/**
 * Whether an event is running and online play is possible.
 * @return False in our program, which has no events.
 * @callers CanPlayEvent(), Prepare()
 */
// FUNCTION: GC471 0x005b4540
static bool IsEventOn()
{
    CNesysCommTask* session = CurrentSession();
    return Options()->online && Event()->IsActive();
}

/**
 * Whether this player can play the event now.
 *
 * It must be within its hours, the player needs a card and must have games left (EventInfo::tries, 0 for no limit). An
 * event with EventInfo::playMode 0 also needs a connection for online play.
 * @return True when all that is so.
 * @callers CSelectGameTask::Update(), Greet(), Prepare()
 */
// FUNCTION: GC471 0x005b4d00
static bool CanPlayEvent()
{
    CNesysCommTask* session = CurrentSession();
    if (!IsEventOn()) {
        return false;
    }
    if (!Event()->IsOpen()) {
        return false;
    }
    if (!session->SignedIn()) {
        return false;
    }
    if (Event()->tries != 0 && Event()->tries <= session->EventPlays()) {
        return false;
    }
    if (Event()->playMode == 0 && Hall()->IsOnline() != 1) {
        return false;
    }
    if (Event()->playMode != 0 && Event()->playMode != 1) {
        return false;
    }
    return true;
}

/**
 * Shows on the card of the linked game when another cabinet gathers players: number of songs and seconds left.
 * @param script  The screen's script.
 * @callers AskTutorial(), Choose()
 */
// FUNCTION: GC471 0x005b4260
static void UpdateLink(CSeq_Base* script)
{
    char text[128];
    if (canChoose[CHOICE_LINKED]) {
        TextField* fieldNo;
        bool now = Hall()->IsGathering() == 1;
        if (gathering != now) {
            gathering = now;
            if (gathering) {
                sprintf(text, "jf_msc%d", Hall()->Rules()->songs);
                script->Movie()->GotoAt(EVON "/imc_local/imc_msc", text);
                sprintf(text, "%d", Hall()->Rules()->songs);
                fieldNo = ((ShownMovie*)script->Movie())->FindText(EVON "/imc_local/imc_msc/imc_music_text/txt_music");
                fieldNo->SetText(text);
                if (Rule()->alternate == 0) {
                    script->Movie()->GotoAt(EVON "/imc_local/imc_local_t", "jf_lctimer_on");
                    script->Movie()->GotoAt(EVON "/imc_local_n_anim/imc_local_n/imc_local_t", "jf_lctimer_on");
                } else {
                    script->Movie()->GotoAt(EVON "/imc_local/imc_local_t", "jf_taikai_lctimer_on");
                    script->Movie()->GotoAt(EVON "/imc_local_n_anim/imc_local_n/imc_local_t", "jf_taikai_lctimer_on");
                }
            } else {
                sprintf(text, "jf_msc%d", Rule()->stages);
                script->Movie()->GotoAt(EVON "/imc_local/imc_msc", text);
                sprintf(text, "%d", Rule()->stages);
                fieldNo = ((ShownMovie*)script->Movie())->FindText(EVON "/imc_local/imc_msc/imc_music_text/txt_music");
                fieldNo->SetText(text);
                script->Movie()->GotoAt(EVON "/imc_local/imc_local_t", "jf_lctimer_off");
                script->Movie()->GotoAt(EVON "/imc_local_n_anim/imc_local_n/imc_local_t", "jf_lctimer_off");
            }
        }
        if (gathering && Rule()->alternate == 0) {
            sprintf(text, "%d", Hall()->Rules()->secondsLeft);
            script->Movie()->SetText(EVON "/imc_local_n_anim/imc_local_n/imc_local_t/imc_local_t_text/txt_local_t", text);
            script->Movie()->SetText(EVON "/imc_local/imc_local_t/imc_local_t_text/txt_local_t", text);
        }
    }
}

// ---- The script's functions ----

/**
 * Finds out which cards can be chosen, fills them in and opens navigator and background. Never waits.
 *
 * The cursor begins on the tutorial in a player's first game, otherwise on solo. There is no tutorial in tournament
 * mode or directly after the tutorial.
 * @quirk The label `jf_s_vent` is misspelled, so an event that gives unlock keys does not get its card opened for the
 *        number.
 */
// FUNCTION: GC471 0x005b53c0
static int Prepare(CSeq_Base* script)
{
    char text[128];
    TextField* field;
    CNesysCommTask* sessionNo = CurrentSession();
    if (Options()->controllers != KIND_TUTORIAL) {
        if (sessionNo->GamesStarted() > 1 || Rule()->alternate != 0 || Exp()->noTutorial) {
            choice = CHOICE_SOLO;
        } else {
            choice = CHOICE_TUTORIAL;
        }
    } else {
        choice = CHOICE_SOLO;
    }
    canChoose[CHOICE_SOLO] = true;
    if (!Exp()->noSpecialGame) {
        canChoose[CHOICE_LINKED] = Options()->linked;
        canChoose[CHOICE_EVENT] = CanPlayEvent() && Rule()->alternate == 0;
    } else {
        canChoose[CHOICE_LINKED] = false;
        canChoose[CHOICE_EVENT] = false;
    }
    canChoose[CHOICE_TUTORIAL] = Options()->controllers != KIND_TUTORIAL && Rule()->alternate == 0 && !Exp()->noTutorial;
#ifdef PC_EDITION
    canChoose[CHOICE_FREE] = pc::freePlayOffered() && Rule()->alternate == 0;
    canChoose[CHOICE_OPTIONS] = pc::freePlayOffered();
#endif
    script->Movie()->Goto("jf_evon");
    if (canChoose[CHOICE_SOLO]) {
        script->Movie()->GotoAt(EVON "/imc_solo_n_anim/imc_solo_n", "jf_solo_no");
    } else {
        script->Movie()->GotoAt(EVON "/imc_solo_n_anim/imc_solo_n", "jf_solo_xx");
    }
    if (canChoose[CHOICE_LINKED]) {
        script->Movie()->GotoAt(EVON "/imc_local_n_anim/imc_local_n", "jf_local_no");
    } else {
        script->Movie()->GotoAt(EVON "/imc_local_n_anim/imc_local_n", "jf_local_xx");
    }
    if (canChoose[CHOICE_EVENT]) {
        script->Movie()->GotoAt(EVON "/imc_event_n_anim/imc_event_n", "jf_event_no");
    } else if (IsEventOn()) {
        script->Movie()->GotoAt(EVON "/imc_event_n_anim/imc_event_n", "jf_event_xx");
    } else {
        script->Movie()->GotoAt(EVON "/imc_event_n_anim/imc_event_n", "jf_event_xx2");
    }
    if (canChoose[CHOICE_TUTORIAL]) {
        script->Movie()->GotoAt(EVON "/imc_tutorial_n_anim/imc_tutorial_n", "jf_tutorial_no");
    } else {
        script->Movie()->GotoAt(EVON "/imc_tutorial_n_anim/imc_tutorial_n", "jf_tutorial_xx");
    }
    if (Rule()->alternate == 0) {
        if (Offers()->HasSoloBonus()) {
            script->Movie()->GotoAt(EVON "/imc_solo/imc_grcup", "jf_gup_on");
            script->Movie()->GotoAt(EVON "/imc_solo_n_anim/imc_solo_n/imc_grcup", "jf_gup_on");
        }
        if (Offers()->HasLinkBonus()) {
            script->Movie()->GotoAt(EVON "/imc_local/imc_grcup", "jf_gup_on");
            script->Movie()->GotoAt(EVON "/imc_local_n_anim/imc_local_n/imc_grcup", "jf_gup_on");
        }
        if (Offers()->HasEventBonus()) {
            script->Movie()->GotoAt(EVON "/imc_event/imc_grcup", "jf_gup_on");
            script->Movie()->GotoAt(EVON "/imc_event_n_anim/imc_event_n/imc_grcup", "jf_gup_on");
        }
    }
    sprintf(text, "jf_msc%d", Rule()->stages);
    script->Movie()->GotoAt(EVON "/imc_solo/imc_msc", text);
    script->Movie()->GotoAt(EVON "/imc_local/imc_msc", text);
    sprintf(text, "jf_msc%d", 3);
    script->Movie()->GotoAt(EVON "/imc_event/imc_msc", text);
    sprintf(text, "%d", Rule()->stages);
    field = ((ShownMovie*)script->Movie())->FindText(EVON "/imc_solo/imc_msc/imc_music_text/txt_music");
    field->SetText(text);
    field = ((ShownMovie*)script->Movie())->FindText(EVON "/imc_local/imc_msc/imc_music_text/txt_music");
    field->SetText(text);
    sprintf(text, "%d", 3);
    field = ((ShownMovie*)script->Movie())->FindText(EVON "/imc_event/imc_msc/imc_music_text/txt_music");
    field->SetText(text);
    if (sessionNo->SignedIn() && Rule()->alternate == 0) {
        if (Offers()->soloKeys > 0) {
            script->Movie()->GotoAt(EVON, "jf_s_solo");
            script->Movie()->GotoAt(EVON "/imc_solo", "lf_solo_focus");
#ifndef PC_EDITION                 // unlock keys are for the server's shop
            script->Movie()->GotoAt(EVON "/imc_solo/imc_key", "lf_mc_mckey_on");
#endif
            sprintf(text, "%d", Offers()->soloKeys);
            field = ((ShownMovie*)script->Movie())->FindText(EVON "/imc_solo/imc_key/imc_txt_key_num");
            if (field != NULL) {
                field->SetText(text);
            }
        }
#ifndef PC_EDITION                 // these two cards are others here
        if (Offers()->linkKeys > 0) {
            script->Movie()->GotoAt(EVON, "jf_s_local");
            script->Movie()->GotoAt(EVON "/imc_local", "lf_local_focus");
            script->Movie()->GotoAt(EVON "/imc_local/imc_key", "lf_mc_mckey_on");
            sprintf(text, "%d", Offers()->linkKeys);
            field = ((ShownMovie*)script->Movie())->FindText(EVON "/imc_local/imc_key/imc_txt_key_num");
            if (field != NULL) {
                field->SetText(text);
            }
        }
        if (Offers()->eventKeys > 0) {
            script->Movie()->GotoAt(EVON, "jf_s_vent");          // sic, there is no such label
            script->Movie()->GotoAt(EVON "/imc_event", "lf_event_focus");
            script->Movie()->GotoAt(EVON "/imc_event/imc_key", "lf_mc_mckey_on");
            sprintf(text, "%d", Offers()->eventKeys);
            field = ((ShownMovie*)script->Movie())->FindText(EVON "/imc_event/imc_key/imc_txt_key_num");
            if (field != NULL) {
                field->SetText(text);
            }
        }
#endif
    }
    if (CanPlayEvent() && !Exp()->noSpecialGame) {
        if (Event()->tries != 0 && sessionNo->EventPlays() < Event()->tries) {
            sprintf(text, "%d", Event()->tries - sessionNo->EventPlays());
            script->Movie()->GotoAt(EVON "/imc_event/imc_event_info", "jf_event_info_b");
            field = ((ShownMovie*)script->Movie())->FindText(EVON "/imc_event/imc_event_info/imc_event_text/txt_event");
            field->SetText(text);
            script->Movie()->GotoAt(EVON "/imc_event_n_anim/imc_event_n/imc_event_info", "jf_event_info_b");
            field = ((ShownMovie*)script->Movie())->FindText(EVON "/imc_event_n_anim/imc_event_n/imc_event_info/imc_event_text/txt_event");
            field->SetText(text);
        } else if (Event()->tries == 0) {
            script->Movie()->GotoAt(EVON "/imc_event/imc_event_info", "jf_event_info_ini");
            script->Movie()->GotoAt(EVON "/imc_event_n_anim/imc_event_n/imc_event_info", "jf_event_info_ini");
        }
        if (Event()->playMode == 0) {
            script->Movie()->Goto("jf_eve_sh_online");
            script->Movie()->GotoAt(EVON "/imc_event_n_anim/imc_event_n/imc_sh_s", "jf_eve_sh_s_online");
        } else if (Event()->playMode == 1) {
            script->Movie()->Goto("jf_eve_sh_ep");
            script->Movie()->GotoAt(EVON "/imc_event_n_anim/imc_event_n/imc_sh_s", "jf_eve_sh_s_ep");
        } else {
            script->Movie()->GotoAt(EVON "/imc_event_n_anim/imc_event_n/imc_sh_s", "jf_eve_sh_s_xxx");
        }
        field = ((ShownMovie*)script->Movie())->FindText(EVON "/imc_event/imc_event_reg/imc_event_req_sh/imc_event_ep_text/txt_event_ep");
        FormatNumber(text, sessionNo->EventPoints(), true, 0);
        field->SetText(text);
        int place = 0;
        RankingRow* own = sessionNo->OwnEventRank();
        if (own != NULL) {
            place = own->place;
        }
        field = ((ShownMovie*)script->Movie())->FindText(EVON "/imc_event/imc_event_reg/imc_event_req_sh/imc_event_rank_text/txt_event_rank");
        if (place != 0) {
            FormatNumber(text, place, true, 0);
        } else {
            sprintf(text, "---");
        }
        field->SetText(text);
        field = ((ShownMovie*)script->Movie())->FindText(EVON "/imc_event/imc_event_reg/imc_event_update_text/txt_event_update");
        if (place != 0) {
            char curDate[128];
            RankingInfo* info = sessionNo->EventRankInfo();
            strcpy(curDate, info->unknown00 + 0x35);
            curDate[16] = '\0';       // without the seconds
            char* c = curDate;
            while (*c != '\0') {
                if (*c == '-') {
                    *c = '/';
                }
                c++;
            }
            ConvertText(curDate, -1, text, sizeof(text));
            if (Region() != 0) {
#ifdef PORT_FILES
                strcat(text, "(GMT+9)");
#else
                sprintf(text, "%s(GMT+9)", text);
#endif
            }
        } else {
            sprintf(text, "---");
        }
        field->SetText(text);
    }
    ShowArrows(script);
    gathering = false;
    Talker()->Open(false);
    Common3D()->Open(1);
    if (choice == CHOICE_TUTORIAL) {
        script->Movie()->GotoAt(EVON, "jf_s_tutorial");
    } else {
        script->Movie()->GotoAt(EVON, "jf_s_solo");
    }
    return 1;
}

/** Starts the clock at 20.9 seconds, shows the booster guide and has the navigator speak. Never waits. */
// FUNCTION: GC471 0x005b50c0
static int Greet(CSeq_Base* script)
{
    if (Rule()->alternate == 0) {
        script->Movie()->Goto("jf_taikai_off");
    } else {
        script->Movie()->Goto("jf_taikai_on");
    }
    CNesysCommTask* session = CurrentSession();
    if (Rule()->alternate == 0) {
        timeLeft = 20.9f;
        Common2D()->time->Set((int)timeLeft, true, 5);
        SHOW_LIMIT(Common2D());
    }
    if (LastChoice(choice) != -1 || NextChoice(choice) != -1) {
        Common2D()->ShowControls(2, 1, 11, 0, false);
    } else {
        Common2D()->ShowControls(1, 11, 0, 0, false);
    }
    if (SpeaksAbroad(Options()->navigatorId)) {
        VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 9, 0, 0, true, -1, NULL);
        if (Rule()->alternate == 0) {
            if (session->GamesStarted() <= 1 && Options()->controllers != KIND_TUTORIAL) {
                VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 9, 10, 0, false, -1, NULL);
            } else if (!Exp()->noSpecialGame) {
                if (Hall()->IsGathering() == 1) {
                    VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 9, 8, 0, false, -1, NULL);
                } else if (CanPlayEvent()) {
                    if (Event()->playMode == 0) {
                        VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 9, 15, 0, false, -1, NULL);
                    } else if (Event()->playMode == 1) {
                        VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 9, 14, 0, false, -1, NULL);
                    }
                } else if (Offers()->HasSoloBonus() || Offers()->HasLinkBonus() || Offers()->HasEventBonus()) {
                    VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 9, 5, 0, false, -1, NULL);
                }
            }
        }
    } else {
        VoiceTask()->Say(VOICE_SYSTEM, Options()->navigatorId, 9, 0, 0, true, -1, NULL);
    }
    return 1;
}

/**
 * Waits for the choice of a card. Up and down move the cursor, a button or the end of the clock decides.
 *
 * On the tutorial the clock goes on, because a question follows.
 */
// FUNCTION: GC471 0x005b4820
static int Choose(CSeq_Base* script)
{
    UpdateLink(script);
    bool decided = false;
    if (Rule()->alternate == 0 && timeLeft > 0.0f) {
        timeLeft = max(timeLeft - LIMIT_SECONDS(), 0.0f);
        Common2D()->time->Set((int)timeLeft, true, 5);
        if (timeLeft <= 0.0f) {
            decided = true;
        }
    }
    if (Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) {
        decided = true;
    }
#ifdef PC_EDITION
    if (decided && choice == CHOICE_OPTIONS && pc::linkCard()) {   // the song list of Free Play, where its page opens
        pc::askLink();
    } else if (decided && choice == CHOICE_OPTIONS) {
        if (Rule()->alternate == 0 && timeLeft <= 0.0f) {
            choice = CHOICE_SOLO;      // nobody is there to choose an option
            script->Movie()->GotoAt(EVON, "jf_s_solo");
        } else {
            GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
            pc::askOptions();
            return 0;
        }
    }
#endif
    if (decided) {
        GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
        if (choice != CHOICE_TUTORIAL) {
            if (Rule()->alternate == 0) {
                Common2D()->time->Clear();
                Common2D()->time->Hide();
            }
            Common2D()->HideControls();
            VoiceTask()->Stop();
        }
        char cards[CHOICE_COUNT][64] = {
            EVON "/imc_solo/imc_focus", EVON "/imc_local/imc_focus", EVON "/imc_event/imc_focus", EVON "/imc_tutorial/imc_focus"
        };
        script->Movie()->GotoAt(cards[choice], "jf_focus_decs");
        if (Rule()->alternate != 0) {
            script->Movie()->Goto("jf_taikai_off");
        }
        return 1;
    } else if (Inputs()->IsMenuPressed(EITHER_UP) || Inputs()->IsMenuPressed(EITHER_DOWN)) {
        int next = -1;
        if (Inputs()->IsMenuPressed(EITHER_UP)) {
            next = LastChoice(choice);
        } else {
            next = NextChoice(choice);
        }
        if (next != -1) {
            choice = next;
            GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
            char labels[CHOICE_COUNT][64] = { "jf_s_solo", "jf_s_local", "jf_s_event", "jf_s_tutorial" };
            script->Movie()->GotoAt(EVON, labels[choice]);
            ShowArrows(script);
#ifdef PC_EDITION
            if (choice == CHOICE_OPTIONS) {    // it has no picture of an event
            } else
#endif
            if (choice == CHOICE_EVENT) {
                showPicture = true;
                pictureFrames = 9.0f;
            } else if (showPicture) {
                showPicture = false;
                pictureFrames = 0.0f;
            }
        }
    }
    return 0;
}

/** Skips the question about the tutorial for the other cards. For the tutorial it puts the cursor on YES. */
// FUNCTION: GC471 0x005b3b80
static int IsNotTutorial(CSeq_Base* script)
{
    if (choice == CHOICE_TUTORIAL) {
        playTutorial = true;
        script->Movie()->GotoAt(TUTORIAL_CARD "/imc_yn_light", "jf_yn_focus");
        script->Movie()->GotoAt(TUTORIAL_CARD, "jf_card_yes");
        Common2D()->HideControls();
        script->Movie()->Goto("jf_tx_yn");
        return 0;
    }
    return 1;
}

/** Opens the question whether to play the tutorial. Never waits. */
// FUNCTION: GC471 0x005b3cb0
static int OpenQuestion(CSeq_Base* script)
{
    Common2D()->ShowControls(5, 1, 11, 0, false);
    script->Movie()->GotoAt(EVON "/imc_tutorial_yn", "jf_ttyn_start");
    return 1;
}

/**
 * Waits for the answer whether to play the tutorial, begins on YES.
 * @quirk The end of the clock always means YES, even with the cursor on NO.
 */
// FUNCTION: GC471 0x005b4590
static int AskTutorial(CSeq_Base* script)
{
    UpdateLink(script);
    bool decided = false;
    if (Rule()->alternate == 0 && timeLeft >= 0.0f) {
        timeLeft = max(timeLeft - LIMIT_SECONDS(), 0.0f);
        Common2D()->time->Set((int)timeLeft, true, 5);
        if (timeLeft <= 0.0f) {
            if (!playTutorial) {
                playTutorial = true;
                script->Movie()->GotoAt(TUTORIAL_CARD, "jf_card_yes");
            }
            decided = true;
        }
    }
    if (Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) {
        decided = true;
    }
    if (decided) {
        GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
        script->Movie()->GotoAt(TUTORIAL_CARD "/imc_yn_light", "jf_yn_decision");
        if (playTutorial) {
            if (Rule()->alternate == 0) {
                Common2D()->time->Clear();
                Common2D()->time->Hide();
            }
            VoiceTask()->Stop();
        }
        Common2D()->HideControls();
        return 1;
    } else if (Inputs()->IsMenuPressed(EITHER_UP)) {
        if (!playTutorial) {
            playTutorial = true;
            GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
            script->Movie()->GotoAt(TUTORIAL_CARD, "jf_card_yes");
        }
    } else if (Inputs()->IsMenuPressed(EITHER_DOWN)) {
        if (playTutorial) {
            playTutorial = false;
            GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
            script->Movie()->GotoAt(TUTORIAL_CARD, "jf_card_no");
        }
    }
    return 0;
}

/** Closes the question about the tutorial. Never waits. */
// FUNCTION: GC471 0x005b3b50
static int CloseQuestion(CSeq_Base* script)
{
    script->Movie()->GotoAt(EVON "/imc_tutorial_yn", "jf_ttyn_end");
    return 1;
}

/** Whether the answer was NO. The script then goes back to Choose(). */
// FUNCTION: GC471 0x005b3a50
static int IsRefused(CSeq_Base* script)
{
    return !playTutorial;
}

/** Fades the event's picture out if it is shown. Never waits. */
// FUNCTION: GC471 0x005b3a10
static int HidePicture(CSeq_Base* script)
{
    if (choice == CHOICE_EVENT && showPicture) {
        showPicture = false;
        pictureFrames = 9.0f;
    }
    return 1;
}

/** Puts the choice into CGameData::controllers and closes navigator, booster guide and background. Never waits. */
// FUNCTION: GC471 0x005b41e0
static int Leave(CSeq_Base* script)
{
    Options()->controllers = choiceKinds[choice];
#ifdef PC_EDITION
    bool linkNo = choice == CHOICE_OPTIONS && pc::linkCard();
    pc::chooseFreePlay(choice == CHOICE_FREE || linkNo);
    if (choice == CHOICE_FREE || linkNo) {
        Options()->controllers = KIND_SOLO;
    }
#endif
    if (Options()->controllers == KIND_EVENT && Event()->playMode == 1) {
        Options()->controllers = KIND_EVENT_ALONE;
    }
    Talker()->Close();
    Common2D()->HideControls();
    Common3D()->Close();
    return 1;
}

/** The end of every screen's script: waits for ever. Closing the task ends it. */
// GLOBAL: GC471 0x007f2a80
static SeqCommand waitForever[] = {
    SeqDelay(1000.0f),
    SeqSkip(-1),
};

/**
 * The screen's script: choose a card, for the tutorial also answer a question, then close.
 *
 * NO in that question leads back to the choice. The numbers beside some rows are their places in the table.
 */
// GLOBAL: GC471 0x0080ee50
static SeqCommand gameScript[] = {
    SeqWait(Prepare),
    SeqPlay("jf_slgame_start"),
    SeqWaitLabel("tg_slgame_start"),
    SeqWait(Greet),
    SeqWait(Choose),               // 4
    SeqWaitLabel("tg_focus_decs"),
    SeqIfSkip(IsNotTutorial, 8),
    SeqWait(OpenQuestion),
    SeqWaitLabel("tg_ttyn_start"),
    SeqWait(AskTutorial),
    SeqWaitLabel("tg_yn_decision"),
    SeqWait(CloseQuestion),
    SeqWaitLabel("tg_ttyn_end"),
    SeqIfSkip(IsRefused, -9),
    SeqPlay("jf_slgame_end"),      // 14
    SeqWait(HidePicture),
    SeqWaitLabel("tg_slgame_end"),
    SeqWait(Leave),
    SeqDelay(1.0f),
    SeqDo(CloseTask),
    SeqGo(waitForever),
};

// ---- The task ----

// FUNCTION: GC471 0x005b4080
CSelectGameTask::CSelectGameTask()
{
}

// FUNCTION: GC471 0x005b3fc0
CSelectGameTask::~CSelectGameTask()
{
}

// FUNCTION: GC471 0x005b3ff0
void CSelectGameTask::Init()
{
    CSeqTaskBase::Init();
    ConfigRow* row = config->Table("MovieList")->At(0)->Row();
    ConvertText(row->Text(0), -1, movieFile, sizeof(movieFile));
    step = 0;
    eventPicture = NULL;
    showPicture = false;
    pictureFrames = 0.0f;
}

// FUNCTION: GC471 0x005b4dc0
void CSelectGameTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        switch (step) {
        case 0:
            if (Talker()->Load(Options()->navigatorId)) {
                Talker()->Choose(Options()->navigatorId, true);
                step = 2;
            }
            break;
        case 2:
            if (CanPlayEvent() && strlen(Event()->background) != 0 && !Exp()->noSpecialGame) {
                eventPicture = OpenPicture(Event()->background, NULL, 0, 0);
                eventPicture->Request();
                step++;
            } else {
                step = 4;
            }
            break;
        case 3:
            if (eventPicture->IsLoaded()) {
                step++;
            }
            break;
        case 4: {
            SeqSetup setup = { gameScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, movieFile, "", 0 };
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

// FUNCTION: GC471 0x005b3b10
int CSelectGameTask::NoChildren()
{
    if (eventPicture != NULL) {
        if (!eventPicture->IsLoaded()) {
            return 0;
        }
    }
    return CSeqTaskBase::NoChildren();
}

// FUNCTION: GC471 0x005b3c90
void CSelectGameTask::Close()
{
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x005b4170
void CSelectGameTask::Term()
{
    VoiceTask()->Stop();
    if (eventPicture != NULL) {
        eventPicture->Unknown();
        eventPicture = NULL;
    }
    VoiceTask()->SetMovie(MoviePtr(0));
    CSeqTaskBase::Term();
}

// FUNCTION: GC471 0x005b3cf0
void CSelectGameTask::Draw()
{
    if (state == TASK_RUNNING) {
        if (eventPicture != NULL) {
            float alpha = 0.0f;
            float slide = 0.0f;
            if (pictureFrames > 0.0f) {
                alpha = pictureFrames / 9.0f;
                if (showPicture) {
                    alpha = 1.0f - alpha;
                } else {
                    slide = (1.0f - alpha) * -24.0f;
                }
                pictureFrames -= 1.0f;
            } else if (showPicture) {
                alpha = 1.0f;
            }
            if (alpha > 0.0f) {
                DrawList* list;
                Lists()->Take(&list);
                float halfX = 0.1f / 512.0f;
                float halfY = 0.1f / 256.0f;
                FloatRect place;
                place.left = 192.0f + slide - 0.1f;
                place.top = 645.0f - 0.1f;
                place.right = 192.0f + slide + 512.0f - 0.1f;
                place.bottom = 645.0f + 256.0f - 0.1f;
                FloatRect part;
                part.left = 0.0f + halfX;
                part.top = 0.0f + halfY;
                part.right = 1.0f + halfX;
                part.bottom = 1.0f + halfY;
                QuadCall quad;
                quad.kind = 0;
                quad.rects[0] = place;
                quad.rects[1] = part;
                quad.color = DebugColor(255, 255, 255, (unsigned char)(alpha * 255.0f)).value;
                quad.texture = eventPicture->Get(NULL, NULL);
                SetIdentity(&quad.matrix);
                AddQuad(list, 1400.0f, quad);
                Lists()->Give(list);
            }
        }
        Talker()->QueueDraw();
    }
    CSeqTaskBase::Draw();
}

// FUNCTION: GC471 0x005b40c0
void CSelectGameTask::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    if (CompareText(frame->name, "tg_ttyn_end") == 0) {
        if (LastChoice(choice) != -1 || NextChoice(choice) != -1) {
            Common2D()->ShowControls(2, 1, 11, 0, false);
        } else {
            Common2D()->ShowControls(1, 11, 0, 0, false);
        }
        clip->Root()->Goto("jf_tx_ini");
    }
    CSeqTaskBase::OnFrameLabel(clip, frame);
}

// FUNCTION: GC471 0x00445270
const char* CSelectGameTask::ConfigPath()
{
    if (Region() == 0) {
        return "data/task_cfg/selectgame.cfg";
    } else {
        return "data/task_cfg/selectgame_eng.cfg";
    }
}

// ---- The navigator ----

/** A point in pixels. */
struct Point2 {
    float x,                       ///< To the right.
          y;                       ///< Down.
};
/** Upper left corner of the balloon on the screen. */
// GLOBAL: GC471 0x0077dfa4
static Point2 windowPlace = { 0.0f, 1000.0f };
/**
 * Places of the eyes on the sheet of a navigator's face, each 180 x 180 pixels.
 *
 * 0 is closed, 5 the normal open ones. NavigatorWindow::Draw() has which expression uses which.
 */
// GLOBAL: GC471 0x0077dfac
static Point2 eyePlaces[6] = {
    { 0.0f, 0.0f }, { 180.0f, 0.0f }, { 360.0f, 0.0f }, { 540.0f, 0.0f }, { 720.0f, 0.0f }, { 0.0f, 360.0f }
};
/** Places of the mouths on the sheet of a navigator's face, each 180 x 180 pixels. 1 is the normal closed one. */
// GLOBAL: GC471 0x0077dfdc
static Point2 mouthPlaces[5] = {
    { 0.0f, 180.0f }, { 180.0f, 180.0f }, { 360.0f, 180.0f }, { 540.0f, 180.0f }, { 720.0f, 180.0f }
};
/** Size of facePlaces. */
enum {
    FACE_COUNT = 15                ///< Navigators whose face moves.
};
/** Upper left corner of the navigators' faces on the screen, by FaceIndex(). */
// GLOBAL: GC471 0x0077e010
static Point2 facePlaces[FACE_COUNT] = {
    { 483.0f, 806.0f }, { 445.0f, 812.0f }, { 526.0f, 845.0f }, { 493.0f, 829.0f }, { 477.0f, 802.0f },
    { 493.0f, 805.0f }, { 469.0f, 813.0f }, { 461.0f, 813.0f }, { 492.0f, 796.0f }, { 492.0f, 796.0f },
    { 476.0f, 812.0f }, { 492.0f, 796.0f }, { 528.0f, 848.0f }, { 528.0f, 848.0f }, { 513.0f, 779.0f }
};

/** Size of guides. */
enum {
    MAX_GUIDES = 8                 ///< Places for navigators.
};
/** Navigators who speak when the player has not chosen one, by id. See ListGuides(). */
// GLOBAL: GC471 0x007f2504
static int guides[MAX_GUIDES];
/** The program's only navigator window, see Talker(). */
// GLOBAL: GC471 0x007f2524
static NavigatorWindow* talker;
/** Number of entries in guides. */
// GLOBAL: GC471 0x007f12d8
static int guideCount;
/** Place of navigator 33 in guides, who speaks first. 0 outside Japan. */
// GLOBAL: GC471 0x007f12dc
static int firstGuide;

/** Whether blending was on before BeginFigure(). */
// GLOBAL: GC471 0x007f12d4
static DWORD oldBlend;
/** Source blend factor before BeginFigure(). */
// GLOBAL: GC471 0x007f12d0
static DWORD oldSource;
/** Destination blend factor before BeginFigure(). */
// GLOBAL: GC471 0x007f12cc
static DWORD oldDestination;
/** Texture addressing before BeginFigure(), horizontal. */
// GLOBAL: GC471 0x007f12c8
static DWORD oldAddressU;
/** Texture addressing before BeginFigure(), vertical. */
// GLOBAL: GC471 0x007f12c4
static DWORD oldAddressV;

/** A corner of a triangle in screen pixels, for the balloon and the face. 28 bytes. */
struct FigureVertex {              // 28 bytes
    float x,                       ///< To the right, in pixels.
          y,                       ///< Down, in pixels.
          z,                       ///< Depth, always 0.
          rhw;                     ///< Always 1: the corner is not projected.
    D3DCOLOR color;                ///< +10 White with the window's alpha.
    float u,                       ///< Horizontal place in the texture, 0 to 1.
          v;                       ///< +14 Vertical place in the texture, 0 to 1. #u is the first of the two.
};

// FUNCTION: GC471 0x005b6010
int RandomGuide()
{
    if (guideCount == 0) {
        return 1;
    }
    return guides[RandomNumber() % (unsigned)guideCount];
}

// FUNCTION: GC471 0x005b6040
NavigatorWindow* Talker()
{
    return talker;
}

// FUNCTION: GC471 0x005b6050
void NavigatorWindow::Close()
{
    frame = 0;
    fade = 2;
    face = 0;
    talking = false;
}

// FUNCTION: GC471 0x005b6080
void NavigatorWindow::Open(bool balloonOnly)
{
    shown = true;
    hideFigure = balloonOnly;
    frame = 0;
    fade = 1;
    face = 0;
    talking = false;
    blinkWait = 180;
    blinking = false;
    blinks = 0;
    mouthWait = 0;
    mouthClosed = true;
    mouthMoves = 0;
}

/** Puts back the render states that BeginFigure() has saved. Called by DrawTalker(). */
// FUNCTION: GC471 0x005b6100
static void EndFigure()
{
    GetDevice()->SetRenderState(D3DRS_ALPHABLENDENABLE, oldBlend);
    GetDevice()->SetRenderState(D3DRS_SRCBLEND, oldSource);
    GetDevice()->SetRenderState(D3DRS_DESTBLEND, oldDestination);
    GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSU, oldAddressU);
    GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSV, oldAddressV);
}

/** Saves the render states and sets normal alpha blending for the navigator. Called by DrawTalker(). */
// FUNCTION: GC471 0x005b61c0
static void BeginFigure()
{
    GetDevice()->GetRenderState(D3DRS_ALPHABLENDENABLE, &oldBlend);
    GetDevice()->GetRenderState(D3DRS_SRCBLEND, &oldSource);
    GetDevice()->GetRenderState(D3DRS_DESTBLEND, &oldDestination);
    GetDevice()->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    GetDevice()->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    GetDevice()->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    GetDevice()->GetSamplerState(0, D3DSAMP_ADDRESSU, &oldAddressU);
    GetDevice()->GetSamplerState(0, D3DSAMP_ADDRESSV, &oldAddressV);
    GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
}

/** Length of the navigator's fading in and out, in frames. */
#define FADE_FRAMES 10.0f
// FUNCTION: GC471 0x005b6310
void NavigatorWindow::Update()
{
    switch (fade) {
    case 1:
        if (frame < 10) {
            frame++;
            alpha = 1.0f * ((float)frame / FADE_FRAMES);
            scale = 1.05f - (float)frame / FADE_FRAMES * (1.05f - 1.0f);
            x = windowPlace.x;
            y = windowPlace.y;
            figureAlpha = 1.0f * ((float)frame / FADE_FRAMES);
            if (frame >= 10) {
                fade = 0;
                frame = 0;
                alpha = 1.0f;
                scale = 1.0f;
                x = windowPlace.x;
                y = windowPlace.y;
                figureAlpha = 1.0f;
            }
        }
        break;
    case 2:
        if (frame < 10) {
            frame++;
            alpha = 1.0f - 1.0f * ((float)frame / FADE_FRAMES);
            scale = 1.0f;
            x = windowPlace.x;
            y = (float)frame * 16.0f / FADE_FRAMES + windowPlace.y;
            figureAlpha = 1.0f - 1.0f * ((float)frame / FADE_FRAMES);
            if (frame >= 10) {
                fade = 0;
                frame = 0;
                alpha = 0.0f;
                scale = 1.0f;
                x = windowPlace.x;
                y = windowPlace.y;
                figureAlpha = 0.0f;
                shown = false;
                hideFigure = false;
            }
        }
        break;
    }
    if (blinkWait == 0) {
        if (!blinking) {
            blinkWait = 2;
            blinking = true;
        } else {
            if (blinks == 4) {
                blinkWait = 30;
                blinks = RandomNumber() & 1;
            } else {
                blinkWait = (RandomNumber() & 127) + 180;
                blinks++;
            }
            blinking = false;
        }
    } else {
        blinkWait--;
    }
    if (mouthWait == 0) {
        if (!mouthClosed) {
            if (mouthMoves > 5) {
                mouthWait = 17;
                mouthMoves = RandomNumber() & 3;
            } else {
                mouthWait = 11;
                mouthMoves++;
            }
            mouthClosed = true;
        } else {
            mouthWait = 5;
            mouthClosed = false;
        }
        return;
    }
    mouthWait--;
}

// FUNCTION: GC471 0x005b6600
void NavigatorWindow::Begin()
{
}

/**
 * Writes a rectangle as two triangles.
 * @param[out] out  Six corners. Nothing happens with NULL.
 * @param x         Left edge in pixels.
 * @param y         Upper edge in pixels.
 * @param width     Width in pixels.
 * @param height    Height in pixels.
 * @param u         Left edge of the part, 0 to 1.
 * @param v         Upper edge of the part, 0 to 1.
 * @param uSize     Width of the part, 0 to 1.
 * @param vSize     Height of the part, 0 to 1.
 * @param color     Color and alpha that the picture is multiplied with, `0xAARRGGBB`.
 * @callers NavigatorWindow::Draw()
 */
// FUNCTION: GC471 0x005b6610
static void AddFigureQuad(FigureVertex* out, float x, float y, float width, float height, float u, float v, float uSize,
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

/**
 * Place of a navigator in facePlaces.
 * @param navigator  Navigator id.
 * @return Index, or -1 for a navigator without a known place.
 * @callers FaceY(), FaceX()
 */
// FUNCTION: GC471 0x005b67f0
static int FaceIndex(int navigator)
{
    switch (navigator) {
    case 0: return 0;
    case 1: return 1;
    case 11: return 2;
    case 22: return 3;
    case 26: return 4;
    case 33: return 5;
    case 38: return 6;
    case 51: return 7;
    case 71: return 8;
    case 72: return 9;
    case 75: return 10;
    case 76: return 11;
    case 89: return 12;
    case 90: return 13;
    case 91: return 14;
    default: return -1;
    }
}

// FUNCTION: GC471 0x005b6920
int GuestNavigator()
{
    if (guideCount == 0) {
        return 1;
    }
    return guides[(LoopCount() + firstGuide) % (unsigned)guideCount];
}

/**
 * Upper edge of a navigator's face.
 * @param navigator  Navigator id.
 * @return Pixels. 0 for a navigator without a known place.
 * @callers NavigatorWindow::Draw()
 */
// FUNCTION: GC471 0x005b6950
static float FaceY(int navigator)
{
    int index = FaceIndex(navigator);
    if (index == -1) {
        return 0.0f;
    }
    return facePlaces[index].y;
}

/**
 * Left edge of a navigator's face.
 * @param navigator  Navigator id.
 * @return Pixels. 0 for a navigator without a known place.
 * @callers NavigatorWindow::Draw()
 */
// FUNCTION: GC471 0x005b6980
static float FaceX(int navigator)
{
    int index = FaceIndex(navigator);
    if (index == -1) {
        return 0.0f;
    }
    return facePlaces[index].x;
}

// FUNCTION: GC471 0x005b69b0
void ListGuides()
{
    firstGuide = 0;
    guideCount = 0;
    for (int i = 0; i < Avatars()->navigatorCount; i++) {
#ifdef PORT_FILES                  // the original writes past the list
        if (guideCount == MAX_GUIDES) {
            break;
        }
#endif
        if (Avatars()->navigators[i].enabled == 1) {
            if (Avatars()->navigators[i].gift == 1) {
                if (Region() == 0) {
                    if (Avatars()->navigators[i].id == 33) {
                        firstGuide = guideCount;
                    }
                    guides[guideCount] = Avatars()->navigators[i].id;
                    guideCount++;
                }
            } else if (Avatars()->navigators[i].gift == 2) {
                if (Region() == 0 || Region() == 1 || Region() == 2) {
                    guides[guideCount] = Avatars()->navigators[i].id;
                    guideCount++;
                }
            }
        }
    }
}

// FUNCTION: GC471 0x005b6ae0
bool SpeaksAbroad(int navigator)
{
    NavigatorData* dataNo = Avatars()->Navigator(navigator);
    bool speaks = false;
    if (dataNo != NULL) {
        if (dataNo->voice == 0) {
        } else if (dataNo->voice == 1) {
            if (Region() == 0) {
                speaks = true;
            }
        } else if (dataNo->voice == 2) {
            if (Region() == 0 || Region() == 1 || Region() == 2) {
                speaks = true;
            }
        }
    }
    return speaks;
}

/**
 * Draws a part of a texture to a place on the screen. The body is in `common3d.cpp`.
 * @param device      Direct3D device.
 * @param texture     Texture to draw from.
 * @param x           Left edge in pixels.
 * @param y           Upper edge in pixels.
 * @param width       Width on the screen in pixels.
 * @param height      Height on the screen in pixels.
 * @param fromX       Left edge of the part, in pixels of the texture.
 * @param fromY       Upper edge of the part, in pixels of the texture.
 * @param fromWidth   Width of the part, in pixels of the texture.
 * @param fromHeight  Height of the part, in pixels of the texture.
 * @param color       Color and alpha that the picture is multiplied with, `0xAARRGGBB`.
 * @param bound       True when the texture is already set, so that it is neither set nor taken away here.
 */
// EXTERN: GC471 0x0057ab00
void DrawPicture(IDirect3DDevice9* device, Texture* texture, float x, float y, float width, float height,
                 float fromX, float fromY, float fromWidth, float fromHeight, int color, bool bound);
/** Goes through NavigatorWindow::pictures. */
typedef std::vector<NavigatorPictures*>::iterator PictureIt;

// FUNCTION: GC471 0x005b6b60
bool NavigatorWindow::Choose(int navigator, bool newOwn)
{
    bool ready = false;
    blinkWait = 180;
    blinking = false;
    blinks = 0;
    mouthWait = 0;
    mouthClosed = true;
    mouthMoves = 0;
    for (PictureIt it = pictures.begin(); it != pictures.end(); ++it) {
        if ((*it)->id == navigator) {
            current = navigator;
            if (newOwn) {
                own = navigator;
            }
            (*it)->loader->Done();
        }
    }
    return ready;
}

/** Pixels by which pictures are moved, so that the edges of their neighbors on the sheet do not show. */
#define EDGE 0.1f
/**
 * White with an alpha, as Direct3D takes it.
 * @param value  0 invisible to 1 solid.
 */
#define ALPHA(value) (((DWORD)((value) * 255.0f) << 24) | 0xFFFFFF)
/**
 * Picks the picture of the mouth. For NavigatorWindow::Draw() only.
 * @param mouth  Variable that gets the number, an index into mouthPlaces.
 * @param moves  Whether the navigator is speaking.
 * @param shut   Number of the closed mouth, also used without speaking.
 * @param open   Number of the open mouth.
 */
#define MOUTH(mouth, moves, shut, open) \
    if (!moves) { \
        mouth = shut; \
    } else if (mouthClosed) { \
        mouth = shut; \
    } else { \
        mouth = open; \
    }

// FUNCTION: GC471 0x005b6c30
void NavigatorWindow::Draw()
{
    Texture* texture = &balloon;
    if (texture->Data() != NULL) {
        if (scale == 1.0f) {
            FigureVertex theVertices[288];
            D3DSURFACE_DESC desc;
            float widthNo = 64.0f;
            float heightNo = 64.0f;
            float left = 0.0f;
            float newTop = 1000.0f;
            texture->Data()->GetLevelDesc(0, &desc);
            float sheetWidth = (float)desc.Width;
            float sheetHeight = (float)desc.Height;
            D3DCOLOR theColor = ALPHA(figureAlpha);
            int countNo = 0;
            for (int row = 0; row < 4; row++) {
                for (int column = 0; column < 12; column++) {
                    AddFigureQuad(&theVertices[countNo], column * widthNo + left - EDGE, row * heightNo + newTop - EDGE, widthNo, heightNo,
                                  (column * widthNo + EDGE) / sheetWidth, (row * heightNo + EDGE) / sheetHeight, widthNo / sheetWidth,
                                  heightNo / sheetHeight, theColor);
                    countNo += 6;
                }
            }
            const int newFormat = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;
            ((LoadedTexture*)texture)->SetFilter(0);
            DrawShape(GetDevice(), sizeof(FigureVertex), newFormat, D3DPT_TRIANGLELIST, countNo, theVertices, texture);
        } else {
            float widthNo = 720.0f * scale;
            float heightNo = 232.0f * scale;
            float leftNo = x + 360.0f - widthNo / 2.0f;
            float top = y + 116.0f - heightNo / 2.0f;
            D3DCOLOR theColor = ALPHA(alpha);
            ((LoadedTexture*)texture)->SetFilter(1);
            DrawPicture(GetDevice(), texture, leftNo, top, widthNo, heightNo, 0.0f, 0.0f, 720.0f, 232.0f, theColor, false);
        }
    }
    if (!hideFigure) {
        NavigatorPictures* figure = NULL;
        for (PictureIt it = pictures.begin(); it != pictures.end(); ++it) {
            if ((*it)->id == current) {
                figure = *it;
                break;
            }
        }
        if (figure == NULL || !figure->loader->Done()) {
            return;
        }
        texture = &figure->textures[0];
        if (texture->Data() != NULL) {
            D3DSURFACE_DESC descNow;
            texture->Data()->GetLevelDesc(0, &descNow);
            float widthNo = (float)descNow.Width;
            float height = (float)descNow.Height;
            D3DCOLOR colorId = ALPHA(figureAlpha);
            ((LoadedTexture*)texture)->SetFilter(0);
            DrawPicture(GetDevice(), texture, ScreenRight() - widthNo, ScreenBottom() - height, widthNo, height, 0.0f, 0.0f, widthNo, height, colorId, false);
        }
        texture = &figure->textures[1];
        NavigatorData* dataNo = Avatars()->Navigator(figure->id);
        if (dataNo != NULL && dataNo->hasFace && texture->Data() != NULL) {
            FigureVertex theVertices[12];
            D3DSURFACE_DESC desc;
            float widthNo = 180.0f;
            float heightNo = 180.0f;
            float left = FaceX(figure->id);
            float newTop = FaceY(figure->id);
#ifdef PC_EDITION
            pc::packedFace(figure->id, &left, &newTop);        // the places above are only known for the game's own
#endif
            texture->Data()->GetLevelDesc(0, &desc);
            float sheetWidth = (float)desc.Width;
            float sheetHeight = (float)desc.Height;
            D3DCOLOR theColor = ALPHA(figureAlpha);
            int aEyes;
            int mouthNo;
            bool movesValue = talking && current == own;
#ifdef PORT_FILES                  // not set for a face above 5 in the original
            aEyes = 5;
            mouthNo = 1;
#endif
            switch (face) {
            case 0:
                if (!blinking) {
                    aEyes = 5;
                } else {
                    aEyes = 0;
                }
                MOUTH(mouthNo, movesValue, 1, 0)
                break;
            case 1:
                if (!blinking) {
                    aEyes = 1;
                } else {
                    aEyes = 1;
                }
                MOUTH(mouthNo, movesValue, 1, 0)
                break;
            case 2:
                if (!blinking) {
                    aEyes = 1;
                } else {
                    aEyes = 1;
                }
                MOUTH(mouthNo, movesValue, 1, 4)
                break;
            case 3:
                if (!blinking) {
                    aEyes = 2;
                } else {
                    aEyes = 0;
                }
                if (!movesValue) {
                    mouthNo = 3;
                } else if (mouthClosed) {
                    mouthNo = 2;
                } else {
                    mouthNo = 3;
                }
                break;
            case 4:
                if (!blinking) {
                    aEyes = 3;
                } else {
                    aEyes = 3;
                }
                MOUTH(mouthNo, movesValue, 2, 3)
                break;
            case 5:
                if (!blinking) {
                    aEyes = 4;
                } else {
                    aEyes = 4;
                }
                MOUTH(mouthNo, movesValue, 1, 4)
                break;
            }
            AddFigureQuad(&theVertices[0], left - EDGE, newTop - EDGE, widthNo, heightNo, (eyePlaces[aEyes].x + EDGE) / sheetWidth,
                          (eyePlaces[aEyes].y + EDGE) / sheetHeight, widthNo / sheetWidth, heightNo / sheetHeight, theColor);
            AddFigureQuad(&theVertices[6], left - EDGE, newTop - EDGE, widthNo, heightNo, (mouthPlaces[mouthNo].x + EDGE) / sheetWidth,
                          (mouthPlaces[mouthNo].y + EDGE) / sheetHeight, widthNo / sheetWidth, heightNo / sheetHeight, theColor);
            const int newFormat = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;
            ((LoadedTexture*)texture)->SetFilter(0);
            DrawShape(GetDevice(), sizeof(FigureVertex), newFormat, D3DPT_TRIANGLELIST, 12, theVertices, texture);
        }
    }
}

/** Moves the navigator a frame further and draws it if it is shown. The draw list calls it. */
// FUNCTION: GC471 0x005b77b0
static void DrawTalker()
{
    if (Talker()->IsShown()) {
        Talker()->Update();
        BeginFigure();
        Talker()->Draw();
        EndFigure();
    }
}

// FUNCTION: GC471 0x005b77f0
void NavigatorWindow::QueueDraw()
{
    DrawList* list;
    Lists()->Take(&list);
    DrawCall callNo;
    callNo.draw = DrawTalker;
    AddDrawCall(list, 1200.0f, callNo);
    Lists()->Give(list);
}

/** Frees the pictures and loaders of all navigators and empties NavigatorWindow::pictures. */
#define DROP_PICTURES() \
    for (PictureIt it = pictures.begin(); it != pictures.end(); ++it) { \
        for (int i = 0; i < 2; i++) { \
            (*it)->textures[i].Release(); \
        } \
        (*it)->id = 0; \
        if ((*it)->loader != NULL) { \
            delete (*it)->loader; \
            (*it)->loader = NULL; \
        } \
        if (*it != NULL) { \
            delete *it; \
            *it = NULL; \
        } \
    } \
    pictures.clear(); \
    std::vector<NavigatorPictures*>().swap(pictures);

// FUNCTION: GC471 0x005b78a0
void NavigatorWindow::Reset()
{
    fade = 0;
    frame = 0;
    alpha = 0.0f;
    scale = 1.0f;
    x = windowPlace.x;
    y = windowPlace.y;
    figureAlpha = 0.0f;
    face = 0;
    talking = false;
    blinkWait = 0;
    blinking = false;
    blinks = 0;
    mouthWait = 0;
    mouthClosed = true;
    mouthMoves = 0;
    current = -1;
    own = -1;
    DROP_PICTURES()
}

// FUNCTION: GC471 0x005b7ae0
NavigatorWindow::~NavigatorWindow()
{
    if (loader != NULL) {
        delete loader;
        loader = NULL;
    }
    balloon.Release();
    DROP_PICTURES()
}

// FUNCTION: GC471 0x005b7cf0
NavigatorWindow::NavigatorWindow()
{
    shown = false;
    hideFigure = false;
    loader = NULL;
    fade = 0;
    frame = 0;
    alpha = 0.0f;
    scale = 1.0f;
    x = windowPlace.x;
    y = windowPlace.y;
    current = -1;
    own = -1;
    pictures.clear();
    figureAlpha = 0.0f;
    face = 0;
    talking = false;
    blinkWait = 0;
    blinking = false;
    blinks = 0;
    mouthWait = 0;
    mouthClosed = true;
    mouthMoves = 0;
}

// FUNCTION: GC471 0x005b7e20
void DeleteTalker()
{
    if (talker != NULL) {
        delete talker;
        talker = NULL;
    }
}

// FUNCTION: GC471 0x005b7e70
void CreateTalker()
{
    if (talker == NULL) {
        talker = new NavigatorWindow;
    }
}

// FUNCTION: GC471 0x005b7f00
bool NavigatorWindow::Load(int navigator)
{
    for (PictureIt it = pictures.begin(); it != pictures.end(); ++it) {
        if ((*it)->id == navigator) {
            return true;
        }
    }
    NavigatorPictures* figure = new NavigatorPictures;
    figure->loader = new CLoaderNavigatorTexture(figure->textures, navigator);
    figure->id = navigator;
    pictures.push_back(figure);
    return true;
}

// FUNCTION: GC471 0x005b8040
bool NavigatorWindow::LoadBalloon()
{
    if (loader == NULL) {
        loader = new CLoaderSpeechBalloonTexture(&balloon);
    }
    if (!loader->Done()) {
        return false;
    }
    if (loader != NULL) {
        delete loader;
        loader = NULL;
    }
    return true;
}

// FUNCTION: GC471 0x004290d0
void NavigatorWindow::Talk()
{
    talking = true;
}

// FUNCTION: GC471 0x004290f0
void NavigatorWindow::StopTalking()
{
    talking = false;
}

// FUNCTION: GC471 0x0044e620
void NavigatorWindow::SetFace(int newFace)
{
    face = newFace;
}

// FUNCTION: GC471 0x00425e50
void SetIdentity(D3DXMATRIX* matrix)
{
    D3DXMatrixIdentity(matrix);
}

/** Kind of command in the draw list for a QuadCall, 0. Called by AddQuad(). */
// FUNCTION: GC471 0x00437960
static unsigned QuadKind()
{
    return 0;
}

// FUNCTION: GC471 0x00425c20
void AddQuad(DrawList* list, float depth, const QuadCall& quad)
{
    list->Add(QuadKind(), depth, &quad, sizeof(quad));
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x004452a0 ??_GCSelectGameTask@@UAEPAXI@Z
// FUNCTION: GC471 0x004452d0 ??_ECSelectGameTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x004452e0 ??_ECSelectGameTask@@WEI@AEPAXI@Z
