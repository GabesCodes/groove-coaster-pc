/**
 * @file
 * The start screen, see start.h. Labels in the script are the original's.
 *
 * Most functions here are steps of `startScript` at the end of the file: SeqDo() calls one, SeqIf() asks one and jumps
 * to a label when it answers 1, SeqWait() asks one in every frame until it answers 1.
 *
 * Talking to the network always takes two steps. A Request function sends the question, and a second one waits for the
 * answer. `failed` tells whether something went wrong in between. In our program (`port/flow/saves.cpp`) the card is a
 * file and the answers are there at once.
 */
#include <stdio.h>
#include "start.h"
#include "coin.h"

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

// GLOBAL: GC471 0x007f21c4
char nameEntered[9];
// GLOBAL: GC471 0x007f21cd
bool nameTakenOver;
// GLOBAL: GC471 0x007f24e2
bool nameEntryFailed;
/** Whether the network was there when this screen began, or began again. */
// GLOBAL: GC471 0x007f24e3
static bool wasOnline;
/** The last request to the network could not be sent or has failed. */
// GLOBAL: GC471 0x007f2538
static bool failed;
/** Coins towards the next credit when TimedOut() last looked, to notice a new one. */
// GLOBAL: GC471 0x007f253c
static int lastCoins;
/** Credits when TimedOut() last looked. */
// GLOBAL: GC471 0x007f2540
static int lastCredits;
/** Answer of the current yes or no question: 1 yes, 0 no. Every question begins with yes. */
// GLOBAL: GC471 0x007f2544
static int answer;

/** Time for the card and for each question, in seconds. The panel shows 30 at first. */
// GLOBAL: GC471 0x006dabe4
static const float kAnswerTime = 30.9f;
/** How long the message about the free first game stays, in seconds. */
// GLOBAL: GC471 0x006dabe8
static const float kShortTime = 10.9f;

// ---- Countdown

// FUNCTION: GC471 0x005a34f0
void StartCountdown::Restart()
{
    left = total;
    over = 0;
}

// FUNCTION: GC471 0x005a3510
int StartCountdown::IsOver()
{
    return over;
}

// FUNCTION: GC471 0x005a3530
int StartCountdown::CheckOver()
{
    if (left <= 0.0f) {
        over = 1;
    } else {
        over = 0;
    }
    return over;
}

// FUNCTION: GC471 0x005a3570
StartCountdown::StartCountdown() throw()
{
    left = -1.0f;
    total = -1.0f;
    loudFrom = -1;
    over = 0;
}

// GLOBAL: GC471 0x0082fedc ?$S1@?1??Countdown@@YAPAVStartCountdown@@XZ@4IA
// GLOBAL: GC471 0x0082fecc ?countdown@?1??Countdown@@YAPAVStartCountdown@@XZ@4V2@A
// FUNCTION: GC471 0x005a35b0
StartCountdown* Countdown()
{
    static StartCountdown countdown;
    return &countdown;
}

// FUNCTION: GC471 0x005a35e0
void StartCountdown::Pass(float seconds)
{
    if (left >= 0.0f) {
        left -= seconds;
        if (left <= 0.0f) {
            left = 0.0f;
        }
        if (loudFrom == -1) {
            Common2D()->time->Set((int)left, true, 5);
        } else if (loudFrom == 0) {
            Common2D()->time->Set((int)left, false, 5);
        } else {
            Common2D()->time->Set((int)left, true, loudFrom);
        }
    }
}

// FUNCTION: GC471 0x005a36d0
void StartCountdown::Set(float seconds, int newLoudFrom)
{
    left = seconds;
    total = seconds;
    loudFrom = newLoudFrom;
    over = 0;
    if (loudFrom == -1) {
        Common2D()->time->Set((int)left, true, 5);
    } else if (loudFrom == 0) {
        Common2D()->time->Set((int)left, false, 5);
    } else {
        Common2D()->time->Set((int)left, true, loudFrom);
    }
}

// ---- Tests and steps of the script

/** Whether the countdown ran out in the last step that looked. Does not look itself. */
// FUNCTION: GC471 0x005a37b0
int HasTimedOut(CSeq_Base* script)
{
    return Countdown()->IsOver();
}

// FUNCTION: GC471 0x005a37d0
void StartCountdown::Step()
{
#ifdef PC_EDITION
    if (loudFrom == 0) {               // the welcome has no button and ends by itself
        Pass(AppTimer()->Seconds());
        return;
    }
#endif
    Pass(LIMIT_SECONDS());
}

/** Empties the name for the name entry of a new card. */
// FUNCTION: GC471 0x005a3800
static void ClearName(CSeq_Base* script)
{
    nameTakenOver = false;
    memset(nameEntered, 0, sizeof(nameEntered));
}

/** Whether the last request to the network has failed. */
// FUNCTION: GC471 0x005a3820
static int HasFailed(CSeq_Base* script)
{
    return failed == true ? 1 : 0;
}

/** Whether the answer is yes. */
// FUNCTION: GC471 0x005a3840
static int IsYes(CSeq_Base* script)
{
    return answer == 1;
}

/** Sets the answer to yes, as each question begins. */
// FUNCTION: GC471 0x005a3860
static void AnswerYes(CSeq_Base* script)
{
    answer = 1;
}

/** Whether the network was there when the screen began, see OnlineChanged(). */
// FUNCTION: GC471 0x005a3870
static int WasOnline(CSeq_Base* script)
{
    return wasOnline == true ? 1 : 0;
}

/** Starts the 10.9 seconds for the message about the free first game, without beeps. */
// FUNCTION: GC471 0x005a3890
static void StartShortTime(CSeq_Base* script)
{
    Countdown()->Set(kShortTime, 0);
}

/** Gives the player the full 30.9 seconds again, after the name entry and after the records were moved. */
// FUNCTION: GC471 0x005a38b0
static void RestartTime(CSeq_Base* script)
{
    Countdown()->Set(kAnswerTime, -1);
}

/** Decides on a game with the card, #START_CARD. */
// FUNCTION: GC471 0x005a38d0
static void PlayWithCard(CSeq_Base* script)
{
    CStartTask* task = (CStartTask*)script->task;
    if (task != NULL) {
        task->SetResult(START_CARD);
    }
}

/** Decides on a game without a card, #START_GUEST. */
// FUNCTION: GC471 0x005a3900
static void PlayAsGuest(CSeq_Base* script)
{
    CStartTask* task = (CStartTask*)script->task;
    if (task != NULL) {
        task->SetResult(START_GUEST);
    }
}

/** Whether the card may play on this machine. Otherwise the screen says that it cannot be used here. */
// FUNCTION: GC471 0x005a3930
static int CardAllowed(CSeq_Base* script)
{
    int result = 0;
    Session* theSession = CurrentSession();
    if (theSession != NULL && theSession->IsAllowed() == true) {
        result = 1;
    }
    return result;
}

/**
 * Despite the name whether the card replaces an older one. The screen then offers to move the records to it.
 *
 * The script's labels say `REISSUE`, see CNesysCommTask::IsCardLocked().
 */
// FUNCTION: GC471 0x005a3970
static int CardLocked(CSeq_Base* script)
{
    int result = 0;
    Session* theSession = CurrentSession();
    if (theSession != NULL && theSession->IsCardLocked() == true) {
        result = 1;
    }
    return result;
}

/** Whether the server does not know the card yet. The screen then asks whether to register it. */
// FUNCTION: GC471 0x005a39b0
static int CardNew(CSeq_Base* script)
{
    int result = 0;
    Session* theSession = CurrentSession();
    if (theSession != NULL && theSession->IsCardNew() == true) {
        result = 1;
    }
    return result;
}

/** Whether the server knows the card. If it is neither a replacement, new nor known, it is invalid. */
// FUNCTION: GC471 0x005a39f0
static int CardKnown(CSeq_Base* script)
{
    int result = 0;
    Session* theSession = CurrentSession();
    if (theSession != NULL && theSession->SignedIn() == true) {
        result = 1;
    }
    return result;
}

/** Hands the card's old name to the name entry, for a card from an earlier version. */
// FUNCTION: GC471 0x005a3a30
static void KeepName(CSeq_Base* script)
{
    nameTakenOver = true;
    memset(nameEntered, 0, sizeof(nameEntered));
    Session* session = CurrentSession();
    if (session != NULL) {
        ConvertText(session->Name(), -1, nameEntered, 9);
    }
}

/** Hides the booster guide at the bottom. */
// FUNCTION: GC471 0x005a3a80
static void HideGuide(CSeq_Base* script)
{
    CCommon2DTask* common = Common2D();
    if (common != NULL) {
        common->HideControls();
    }
}

/** Counts the message about the free first game down. True when its time is over. No button ends it earlier. */
// FUNCTION: GC471 0x005a3aa0
static int BonusTimedOut(CSeq_Base* script)
{
    Countdown()->Step();
    return Countdown()->CheckOver();
}

/** Counts the time to answer down. True when it is over. A new coin or credit gives the full time back. */
// FUNCTION: GC471 0x005a3ac0
static int TimedOut(CSeq_Base* script)
{
    Countdown()->Step();
    CCoin* coin = Coin();
    if (coin != NULL) {
        int coins = coin->Coins();
        int creditsId = coin->Credits();
        if (lastCoins != coins || lastCredits != creditsId) {
            if (lastCoins < coins || lastCredits < creditsId) {
                Countdown()->Restart();
            }
            lastCoins = coins;
            lastCredits = creditsId;
        }
    }
    return Countdown()->CheckOver();
}

// FUNCTION: GC471 0x005a3b50
void CStartTask::Close()
{
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x005a3b70
void CStartTask::Draw()
{
    CSeqTaskBase::Draw();
}

/** Shows the booster guide for "use this card?" and for "play without a card?": layout 5, texts 1 and 11. */
// FUNCTION: GC471 0x005a3b90
static void GuideUseCard(CSeq_Base* script)
{
    CCommon2DTask* common = Common2D();
    if (common != NULL) {
        common->ShowControls(5, 1, 11, 0, false);
    }
}

/** Shows the booster guide for the other questions about a card: layout 5, texts 1 and 12. */
// FUNCTION: GC471 0x005a3bc0
static void GuideAnswer(CSeq_Base* script)
{
    CCommon2DTask* common = Common2D();
    if (common != NULL) {
        common->ShowControls(5, 1, 12, 0, false);
    }
}

/** Shows the booster guide while there is no network: layout 4, text 11. */
// FUNCTION: GC471 0x005a3bf0
static void GuideOffline(CSeq_Base* script)
{
    CCommon2DTask* common = Common2D();
    if (common != NULL) {
        common->ShowControls(4, 11, 0, 0, false);
    }
}

/** Shows the booster guide while the screen waits for a card: layout 4, text 12. */
// FUNCTION: GC471 0x005a3c20
static void GuideNoCard(CSeq_Base* script)
{
    CCommon2DTask* common = Common2D();
    if (common != NULL) {
        common->ShowControls(4, 12, 0, 0, false);
    }
}

/**
 * Waits until the network has been told about the game, request 8.
 *
 * A failure counts too, because a request that has ended leaves the list and is then reported as 4. So it is when
 * nothing was sent.
 */
// FUNCTION: GC471 0x005a3c50
static int GameStarted(CSeq_Base* script)
{
    int result = 0;
    Session* theSession = CurrentSession();
    if (theSession != NULL && theSession->RequestState(8) == 4 && !theSession->IsBusy()) {
        result = 1;
    }
    return result;
}

/**
 * Whether a request to the network is done and the sign that shows it is gone.
 * @param request  Number of the request: 0 look up a card, 1 store a new card, 2 move the records of a replaced card,
 *                 3 store name and version, 5 free the card, 8 start a game, 13 the player's records.
 * @return 1 when Session::RequestState() is 4, which means that the request has left the list, and nothing is shown
 *         any more. Otherwise 0.
 * @effects Sets #failed when the state is 3 or there is no session.
 * @callers CardSelected(), CardUnlocked(), ForgetDone(), DetailReceived()
 */
// FUNCTION: GC471 0x005a3ca0
static int RequestDone(int request)
{
    int result = 0;
    Session* theSession = CurrentSession();
    if (theSession != NULL) {
        int state = theSession->RequestState(request);
        if (state == 3) {
            failed = true;
        } else if (state == 4 && !theSession->IsBusy()) {
            result = 1;
        }
    } else {
        failed = true;
    }
    return result;
}

/** Waits for the player's records, request 13. */
// FUNCTION: GC471 0x005a3d10
static int DetailReceived(CSeq_Base* script)
{
    return RequestDone(13);
}

/** Despite the name waits until the records are moved to a replaced card, request 2. */
// FUNCTION: GC471 0x005a3d20
static int CardUnlocked(CSeq_Base* script)
{
    return RequestDone(2);
}

/** Waits until the server has looked the card up, request 0. */
// FUNCTION: GC471 0x005a3d30
static int CardSelected(CSeq_Base* script)
{
    return RequestDone(0);
}

/** Waits until the card that was put away is free for other cabinets, request 5. Goes on at once if there was none. */
// FUNCTION: GC471 0x005a3d40
static int ForgetDone(CSeq_Base* script)
{
    return RequestDone(5);
}

// FUNCTION: GC471 0x005a3d50
CStartTask::~CStartTask()
{
}

/**
 * Fills the card on the screen: name, places in both rankings, avatar and title.
 *
 * A place of 0 is shown as `---`. An avatar or title that the game no longer offers is replaced by number 0.
 */
// FUNCTION: GC471 0x005a3d80
static void ShowPlayer(CSeq_Base* script)
{
    char curName[9];
    MovieRef movie(script->Movie());
    int worldPlace = 0;
    char theText[256];
    int regionPlace = 0;
    int avatarId = 0;
    int titleInfo = 0;
    Session* theSession = CurrentSession();
    if (theSession != NULL) {
        theSession->CopyName(curName);
        RankingRow* world = theSession->OwnRank1();
        if (world != NULL) {
            worldPlace = world->place;
        }
        RankingRow* region = theSession->OwnRank2();
        if (region != NULL) {
            regionPlace = region->place;
        }
        theSession->DropDisabledAvatar();
        theSession->DropDisabledTitle();
        avatarId = theSession->AvatarId();
        titleInfo = theSession->TitleId();
    }
    ConvertText(curName, 9, theText, 256);
    movie.Get()->SetText("/imc_card_02/imc_card_player/imc_card_name_text/txt_card_name", theText);
    if (worldPlace == 0) {
        sprintf_s(theText, 256, "---");
    } else {
        FormatNumber(theText, worldPlace, true, 0);
    }
    movie.Get()->SetText("/imc_card_02/imc_card_player/imc_card_rank_wld_text/txt_card_level", theText);
    if (regionPlace == 0) {
        sprintf_s(theText, 256, "---");
    } else {
        FormatNumber(theText, regionPlace, true, 0);
    }
    movie.Get()->SetText("/imc_card_02/imc_card_player/imc_card_rank_rkt_text/txt_card_level", theText);
    SetItemPicture(movie, "/imc_card_02/imc_card_player/imc_card_avatar_shape", avatarId, 0);
    SetItemPicture(movie, "/imc_card_02/imc_card_player/imc_card_title_shape", titleInfo, 7);
}

// FUNCTION: GC471 0x005a4010
CStartTask::CStartTask()
{
}

// FUNCTION: GC471 0x005a4050
void CStartTask::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    CSeqTaskBase::OnFrameLabel(clip, frame);
}

// FUNCTION: GC471 0x005a4070
void CStartTask::Term()
{
    GuideVoice()->Stop(SOUND_MUSIC, 200);
    CSeqTaskBase::Term();
}

/** Whether the network is there. Without it no card can be used. */
// FUNCTION: GC471 0x005a4210
static int IsOnline(CSeq_Base* script)
{
    int result = 0;
    if (Options()->online == true) {
        result = 1;
    }
    return result;
}

/** Plays the sound for leaving to the menus. Called by Leave(). */
// FUNCTION: GC471 0x005a4240
static void PlayMenuIn(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "SE_MENU_IN", false, 0, 0, NULL);
}

/** Plays the sound of a closing window. */
// FUNCTION: GC471 0x005a4260
static void PlayClose(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "SE_WIN_CLOSE", false, 0, 0, NULL);
}

/** Plays the sound of an opening window. */
// FUNCTION: GC471 0x005a4280
static void PlayOpen(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "SE_WIN_OPEN", false, 0, 0, NULL);
}

/** Plays the sound for a card that cannot be used and for network errors. */
// FUNCTION: GC471 0x005a42a0
static void PlayError(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "NES_ERROR_FIX", false, 0, 0, NULL);
}

/** Plays the sound for a card that was read. */
// FUNCTION: GC471 0x005a42c0
static void PlayRead(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "NES_READ_FIX", false, 0, 0, NULL);
}

/** Plays the sound for "no". */
// FUNCTION: GC471 0x005a42e0
static void PlayCancel(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "SE_CANCEL", false, 0, 0, NULL);
}

/** Plays the sound for "yes". */
// FUNCTION: GC471 0x005a4300
static void PlayDecide(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
}

/** Plays the sound for moving between yes and no. */
// FUNCTION: GC471 0x005a4320
static void PlayMove(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
}

/**
 * Whether the card is here for the first time, so that its first game is free. Never in tournament mode.
 *
 * The script then skips PayGame(). The presents themselves come later, in the customize screen.
 */
// FUNCTION: GC471 0x005a4340
static int GetsBonus(CSeq_Base* script)
{
    int result = 0;
    Session* theSession = CurrentSession();
    if (theSession != NULL && theSession->IsFirstVisit() && Rule()->alternate == 0) {
        result = 1;
    }
    return result;
}

/**
 * Whether the card was last used on a version before the base version of `system.cfg`, which is 4.60.
 *
 * The screen then asks whether to take the card over, and lets the player confirm or change the name.
 */
// FUNCTION: GC471 0x005a4390
static int CardFromOldVersion(CSeq_Base* script)
{
    int result = 0;
    Session* theSession = CurrentSession();
    if (theSession != NULL && theSession->SavedVersion() < Config()->baseVersion * 10000 + Config()->baseRevision * 100 + Config()->baseSubVersion) {
        result = 1;
    }
    return result;
}

/** Whether the card was last used on a later version than this program. It is then treated as invalid. */
// FUNCTION: GC471 0x005a4400
static int CardTooNew(CSeq_Base* script)
{
    int result = 0;
    Session* theSession = CurrentSession();
    if (theSession != NULL && theSession->SavedVersion() > Config()->VersionNumber()) {
        result = 1;
    }
    return result;
}

/** Writes the coins into the movie as "in the machine / needed for a game". */
// FUNCTION: GC471 0x005a4450
static void ShowCoins(CSeq_Base* script)
{
    MovieRef movie(script->Movie());
    CCoin* coin = Coin();
    ScoreRule* theRule = Rule();
    char text[256];
    if (coin != NULL && theRule != NULL) {
        sprintf_s(text, 256, "%d / %d", coin->Coins(), theRule->coinsPerPlay);
        movie.Get()->SetText("/imc_card_02/imc_coin_dtx_text/txt_coin_dtx", text);
    }
}

/**
 * Asks for one of the buttons of a yes or no question. The script sets with SeqSet() which one.
 *
 * 1 is the button of either booster, which decides. 2 is up for yes, 3 down for no, and both only count when they
 * change the answer. Plays the sound that fits.
 */
// FUNCTION: GC471 0x005a4540
static int Choose(CSeq_Base* script)
{
    int result = 0;
    switch (ScriptNumber()) {
    case 1:
        if (Inputs()->IsAnyPressed(EITHER_BUTTON, -1) == true) {
            if (IsYes(script) == 1) {
                PlayDecide(NULL);
            } else {
                PlayCancel(NULL);
            }
            result = 1;
        }
        break;
    case 2:
        if (answer != 1 && Inputs()->IsAnyPressed(EITHER_UP, -1) == true) {
            answer = 1;
            PlayMove(NULL);
            result = 1;
        }
        break;
    case 3:
        if (answer != 0 && Inputs()->IsAnyPressed(EITHER_DOWN, -1) == true) {
            answer = 0;
            PlayMove(NULL);
            result = 1;
        }
        break;
    }
    return result;
}

/** Whether the reader has a card. If it has given up, it is told to wait for one again. */
// FUNCTION: GC471 0x005a4640
static int CardRead(CSeq_Base* script)
{
    int result = 0;
    if (IsOnline(script) == 1) {
        CardReader* cards = Cards();
        if (cards != NULL) {
            switch (cards->State()) {
            case CARD_READ:
                result = 1;
                break;
            case CARD_OVER:
                if (cards->CanStart(0) == true) {
                    cards->Start();
                }
                break;
            }
        }
    }
    return result;
}

/** Whether the network has come or gone since the screen began. The screen then starts again. */
// FUNCTION: GC471 0x005a46b0
static int OnlineChanged(CSeq_Base* script)
{
    int before = wasOnline == true ? 1 : 0;
    return IsOnline(script) != before;
}

/** Notes whether the network is there, for OnlineChanged() and WasOnline(). */
// FUNCTION: GC471 0x005a46f0
static void RememberOnline(CSeq_Base* script)
{
    wasOnline = false;
    if (IsOnline(script) == 1) {
        wasOnline = true;
    }
}

/** Fades out what the voice is saying. */
// FUNCTION: GC471 0x005a4720
static void StopVoice(CSeq_Base* script)
{
    VoiceTask()->Stop();
}

/** Says the second line about the free first game, `card_06`, after the first. */
// FUNCTION: GC471 0x005a4740
static void SayBonus2(CSeq_Base* script)
{
    VoiceTask()->Say(VOICE_NAVIGATOR, GuestNavigator(), 5, 6, 0, false, -1, NULL);
}

/** Says the first line about the free first game, `card_05`. */
// FUNCTION: GC471 0x005a4770
static void SayBonus(CSeq_Base* script)
{
    VoiceTask()->Say(VOICE_NAVIGATOR, GuestNavigator(), 5, 5, 0, true, -1, NULL);
}

/** Speaks when the records were moved to a replaced card, `card_03`. */
// FUNCTION: GC471 0x005a47a0
static void SayUnlocked(CSeq_Base* script)
{
    VoiceTask()->Say(VOICE_NAVIGATOR, GuestNavigator(), 5, 3, 0, true, -1, NULL);
}

/** Speaks with the question about a replaced card, `card_02`. */
// FUNCTION: GC471 0x005a47d0
static void SayLocked(CSeq_Base* script)
{
    VoiceTask()->Say(VOICE_NAVIGATOR, GuestNavigator(), 5, 2, 0, true, -1, NULL);
}

/** Speaks with the question whether to use this card, `start_07`. */
// FUNCTION: GC471 0x005a4800
static void SayUseCard(CSeq_Base* script)
{
    VoiceTask()->Say(VOICE_SYSTEM, GuestNavigator(), 7, 7, 0, true, -1, NULL);
}

/** Speaks when a card cannot be used, `start_06`. */
// FUNCTION: GC471 0x005a4830
static void SayBadCard(CSeq_Base* script)
{
    VoiceTask()->Say(VOICE_SYSTEM, GuestNavigator(), 7, 6, 0, true, -1, NULL);
}

/** Speaks when a coin is missing, `start_05`. */
// FUNCTION: GC471 0x005a4860
static void SayInsertCoin(CSeq_Base* script)
{
    VoiceTask()->Say(VOICE_SYSTEM, GuestNavigator(), 7, 5, 0, true, -1, NULL);
}

/** Speaks when the network is not there, `start_04`. */
// FUNCTION: GC471 0x005a4890
static void SayOffline(CSeq_Base* script)
{
    VoiceTask()->Say(VOICE_SYSTEM, GuestNavigator(), 7, 4, 0, true, -1, NULL);
}

/** Speaks when the screen begins to wait for a card, `start_02`. */
// FUNCTION: GC471 0x005a48c0
static void SayInsertCard(CSeq_Base* script)
{
    VoiceTask()->Say(VOICE_SYSTEM, GuestNavigator(), 7, 2, 0, true, -1, NULL);
}

// FUNCTION: GC471 0x005a48f0
void CStartTask::Init()
{
    CSeqTaskBase::Init();
    CVarArray* row = config->Table("MovieList")->At(0)->Row();
    ConvertText(row->Text(0), -1, movieFile, 128);
    GuideVoice()->Start(SOUND_MUSIC, "REBOOST_TITLE", true, 0, 0, NULL);
    Voice()->Idle(0);
    SetResult(START_NONE);
}

/** Asks the network for the player's records. Sets #failed when that is not possible. */
// FUNCTION: GC471 0x005a4980
static int RequestDetail(CSeq_Base* script)
{
    int result = 0;
    failed = true;
    Session* theSession = CurrentSession();
    if (theSession != NULL && theSession->RequestCardDetail() == true) {
        failed = false;
        result = 1;
    }
    return result;
}

/** Despite the name asks the network to move the records to a replaced card. Sets #failed when that is not possible. */
// FUNCTION: GC471 0x005a49d0
static int RequestUnlock(CSeq_Base* script)
{
    int result = 0;
    failed = true;
    Session* theSession = CurrentSession();
    if (theSession != NULL && theSession->RequestCardUnlock() == true) {
        failed = false;
        result = 1;
    }
    return result;
}

/** Sends the number of the card in the reader to the network. Sets #failed when there is none. */
// FUNCTION: GC471 0x005a4a20
static int RequestCard(CSeq_Base* script)
{
    int result = 0;
    failed = true;
    Session* theSession = CurrentSession();
    if (theSession != NULL && CardRead(script) == 1) {
        CardReader* cards = Cards();
        if (cards != NULL) {
            char number[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
            if (cards->Number(number) == true && theSession->RequestCardSelect(number) == true) {
                failed = false;
                result = 1;
            }
        }
    }
    return result;
}

/** Starts to wait for a card, unless there is one already or the network is missing. Also sets the answer to yes. */
// FUNCTION: GC471 0x005a4b00
static void StartReading(CSeq_Base* script)
{
    AnswerYes(script);
    if (IsOnline(script) == 1 && CardRead(script) != 1) {
        CardReader* cards = Cards();
        if (cards != NULL && cards->CanStart(0) == true) {
            cards->Start();
        }
    }
}

/** Begins the screen: forgets the last player and all choices, starts the countdown and the moving background. */
// FUNCTION: GC471 0x005a4b60
static void Begin(CSeq_Base* script)
{
    CCoin* coins2 = Coin();
    if (coins2 != NULL) {
        lastCoins = coins2->Coins();
        lastCredits = coins2->Credits();
    } else {
        lastCoins = 0;
        lastCredits = 0;
    }
    Session* theSession = CurrentSession();
    if (theSession != NULL) {
        theSession->Forget(true);
    }
    Options()->Reset();
    Countdown()->Set(kAnswerTime, -1);
    CCommon2DTask* commonNo = Common2D();
    if (commonNo != NULL) {
        SHOW_LIMIT(commonNo);
    }
    CCommon3DTask* back = Common3D();
    if (back != NULL) {
        back->Open(0);
    }
    SetScriptNumber(0);
}

/** Takes a credit for the game. True when there was one or play is free. Also refreshes the coins on the screen. */
// FUNCTION: GC471 0x005a4c40
static int PayGame(CSeq_Base* script)
{
    int result = 0;
    if (Coin()->UseCredit()) {
        result = 1;
    }
    ShowCoins(script);
    return result;
}

/**
 * Forgets the player, lets the network free the card for other cabinets and stops the reader.
 *
 * @quirk The card's number is kept, so every further call asks for that again. A start that ends in the attract
 *        loop calls this twice, in ReturnToDemo() and in Leave().
 */
// FUNCTION: GC471 0x005a4c80
static void DropCard(CSeq_Base* script)
{
    Session* theSession = CurrentSession();
    if (theSession != NULL) {
        theSession->Forget(false);
        if (theSession->HasCardData() == true) {
            theSession->RequestCardLock();
        }
    }
    CardReader* cards = Cards();
    if (cards != NULL) {
        cards->Stop();
    }
}

/** Puts the card away and decides on the attract loop, #START_DEMO. */
// FUNCTION: GC471 0x005a4cd0
static void ReturnToDemo(CSeq_Base* script)
{
    DropCard(script);
    CStartTask* task = (CStartTask*)script->task;
    if (task != NULL) {
        task->SetResult(START_DEMO);
    }
}

/** Puts the card away, before the screen starts again. */
// FUNCTION: GC471 0x005a4d00
static void ForgetCard(CSeq_Base* script)
{
    DropCard(script);
}

/**
 * Counts the game and tells the network. A guest's card is put away first.
 *
 * Also notes the player's coins in CGameData::coinsBefore. The script ignores the result.
 * @quirk Uses the session without a check at the end, although the lines before allow for there being none.
 */
// FUNCTION: GC471 0x005a4d20
static int StartGame(CSeq_Base* script)
{
    int result = 0;
    CStartTask* task = (CStartTask*)script->task;
    if (task != NULL && task->Result() != START_CARD) {
        DropCard(script);
    }
    Session* theSession = CurrentSession();
    if (theSession != NULL && theSession->StartGame() == true) {
        result = 1;
    }
    Options()->coinsBefore = theSession->CoinBalance();
    return result;
}

/**
 * Leaves the screen: hides countdown and guide, closes the background and puts away a card that is not used.
 *
 * If a game follows, it also plays the sound for that and says `start_00`, in the "rtm" version `start_01`.
 */
// FUNCTION: GC471 0x005a4da0
static void Leave(CSeq_Base* script)
{
    CStartTask* taskNo = (CStartTask*)script->task;
    if (taskNo != NULL && taskNo->Result() != START_CARD) {
        DropCard(script);
    }
    CCommon2DTask* commonNo = Common2D();
    if (commonNo != NULL) {
        commonNo->time->Hide();
        commonNo->HideControls();
    }
    CCommon3DTask* back = Common3D();
    if (back != NULL) {
        back->Close();
        if (taskNo != NULL && taskNo->Result() != START_DEMO) {
            back->EndPulse();
            int line = 0;                              // "let's go"
            if (Region() == 1) {
                line = 1;
            }
            VoiceTask()->Say(VOICE_SYSTEM, GuestNavigator(), 7, line, 0, true, -1, NULL);
        }
    }
    if (taskNo != NULL && taskNo->Result() != START_DEMO) {
        PlayMenuIn(NULL);
    }
}

/** Whether the name entry could not store the card. */
// FUNCTION: GC471 0x005a4e90
int NameEntryFailed(CSeq_Base* script)
{
    return nameEntryFailed == true ? 1 : 0;
}

// FUNCTION: GC471 0x00449840
const char* CStartTask::ConfigPath()
{
    if (Region() == 0) {
        return "data/task_cfg/start.cfg";
    } else if (Region() == 1) {
        return "data/task_cfg/start_eng_rtm.cfg";
    } else {
        return "data/task_cfg/start_eng.cfg";
    }
}

// FUNCTION: GC471 0x00449880
void CStartTask::SetResult(int newResult)
{
    result = newResult;
}

// FUNCTION: GC471 0x0042a440
int CStartTask::Result()
{
    return result;
}

/** Waits without end. Closing the task ends this wait. */
static SeqCommand waitForever[] = {
    SeqDelay(1000.0f),
    SeqSkip(-1),
};

/**
 * The start screen, from the card to the start of the game. CStartTask::Update() runs it.
 *
 * In the order of its labels:
 * - `START`, `WAIT_READ_CARD`: waits for a card, or for a button to play without one. Starts again when the network
 *   comes or goes.
 * - `START_CARD_SELECT`, `CHECK_CARD_STATUS`: looks the card up and decides what it is: a replacement, new, known or
 *   invalid.
 * - `SELECT_CARD_INSERT`: asks whether to register a new card, then runs `nameEntryScript` and looks it up again.
 * - `SELECT_CARD_REISSUE`: asks whether to move the records to a replaced card, then looks it up again.
 * - `SELECT_CARD_TAKEOVER`: asks whether to take over a card from an earlier version, then runs `nameEntryScript`.
 * - `SELECT_USE_CARD`: shows the player and asks whether to use the card, then loads the player's records.
 * - `SELECT_NOCARD`: asks whether to play without a card. Not asked when there is no network.
 * - `CHECK_CREDIT`: takes a credit, or waits for a coin. A card's first game goes to `NEW_ENTRY_BONUS` instead.
 * - `WAIT_START_GAME`, `FINISH`: starts the game and closes the task after 2.75 seconds.
 *
 * "No" and errors lead to `RETURN_START`, which puts the card away and begins again. A countdown that ran out and a
 * failed name entry lead to `RETURN_DEMO`, back to the attract loop.
 */
// GLOBAL: GC471 0x00814cb8
static SeqCommand startScript[] = {
    SeqBegin(),
    SeqDo(Begin),

    SeqAt("START"),
    SeqDo(PlayOpen),
    SeqDo(RememberOnline),
    SeqIf(IsOnline, "START_ONLINE"),
    SeqDo(GuideOffline),
    SeqPlay("jf_card_01"),
    SeqWaitLabel("tg_card_01"),
    SeqPlay("jf_card_01off_start"),
    SeqWaitLabel("tg_card_01off_start"),
    SeqDo(SayOffline),
    SeqGoTo("WAIT_READ_CARD_INIT"),

    SeqAt("START_ONLINE"),
    SeqIf(CardRead, "START_ONLINE_READ_CARD"),
    SeqDo(GuideNoCard),
    SeqPlay("jf_card_01"),
    SeqWaitLabel("tg_card_01"),
    SeqPlay("jf_card_01_start"),
    SeqWaitLabel("tg_card_01_start"),
    SeqDo(SayInsertCard),
    SeqGoTo("WAIT_READ_CARD_INIT"),

    SeqAt("START_ONLINE_READ_CARD"),
    SeqPlay("jf_card_02"),
    SeqWaitLabel("tg_card_load_start"),
    SeqGoTo("START_CARD_SELECT"),

    SeqAt("WAIT_READ_CARD_INIT"),
    SeqDo(StartReading),

    SeqAt("WAIT_READ_CARD"),
    SeqIf(OnlineChanged, "WAIT_READ_CARD_CHANGE"),
    SeqIf(CardRead, "WAIT_READ_CARD_READ_CARD"),
    SeqSet(1),
    SeqIf(Choose, "SELECT_NOCARD_INIT"),
    SeqIf(TimedOut, "WAIT_READ_CARD_TIMEOUT"),
    SeqFrames(1),
    SeqGoTo("WAIT_READ_CARD"),

    SeqAt("WAIT_READ_CARD_CHANGE"),
    SeqIf(WasOnline, "WAIT_READ_CARD_CHANGE_ONLINE"),
    SeqPlay("jf_card_01off_end"),
    SeqWaitLabel("tg_card_01off_end"),
    SeqGoTo("WAIT_READ_CARD_CHANGE_RETURN_START"),

    SeqAt("WAIT_READ_CARD_CHANGE_ONLINE"),
    SeqPlay("jf_card_01_end"),
    SeqWaitLabel("tg_card_01_end"),
    SeqGoTo("WAIT_READ_CARD_CHANGE_RETURN_START"),

    SeqAt("WAIT_READ_CARD_CHANGE_RETURN_START"),
    SeqGoTo("RETURN_START"),

    SeqAt("WAIT_READ_CARD_TIMEOUT"),
    SeqPlay("jf_card_01_timeout"),
    SeqWaitLabel("tg_card_01_timeout"),
    SeqGoTo("RETURN_DEMO"),

    SeqAt("WAIT_READ_CARD_READ_CARD"),
    SeqDo(StopVoice),
    SeqDo(HideGuide),
    SeqDo(PlayDecide),
    SeqPlayAt("jf_decision_card", "imc_card_01/imc_decision_n"),
    SeqWaitLabel("tg_decision_card"),
    SeqPlay("jf_card_01_end"),
    SeqWaitLabel("tg_card_01_end"),
    SeqDo(PlayOpen),
    SeqPlay("jf_card_02a"),
    SeqWaitLabel("tg_card_load_start"),
    SeqGoTo("START_CARD_SELECT"),

    SeqAt("START_CARD_SELECT"),
    SeqRun(RequestCard),

    SeqAt("WAIT_CARD_SELECT"),
    SeqIf(HasFailed, "WAIT_CARD_SELECT_ERROR"),
    SeqIf(CardSelected, "CHECK_CARD_STATUS"),
    SeqFrames(1),
    SeqGoTo("WAIT_CARD_SELECT"),

    SeqAt("WAIT_CARD_SELECT_ERROR"),
    SeqDo(PlayError),
    SeqPlay("jf_card_load_error"),
    SeqWaitLabel("tg_card_load_error"),
    SeqDelay(3.0f),
    SeqPlay("jf_card_load_error_end"),
    SeqWaitLabel("tg_card_load_error_end"),
    SeqGoTo("RETURN_START"),

    SeqAt("CHECK_CARD_STATUS"),
    SeqIf(CardLocked, "SELECT_CARD_REISSUE_INIT"),
    SeqIf(CardNew, "SELECT_CARD_INSERT_INIT"),
    SeqIf(CardKnown, "CHECK_CARD_STATUS_ENABLE"),

    SeqAt("INVALID_CARD"),
    SeqDo(PlayError),
    SeqPlay("jf_card_ng1_start"),
    SeqWaitLabel("tg_card_ng1_start"),
    SeqDo(SayBadCard),
    SeqDelay(3.0f),
    SeqPlay("jf_card_ng1_end"),
    SeqWaitLabel("tg_card_ng1_end"),
    SeqGoTo("RETURN_START"),

    SeqAt("CHECK_CARD_STATUS_ENABLE"),
    SeqIf(CardAllowed, "CHECK_CARD_VERSION"),
    SeqDo(PlayError),
    SeqPlay("jf_card_ng2_start"),
    SeqWaitLabel("tg_card_ng2_start"),
    SeqDo(SayBadCard),
    SeqDelay(3.0f),
    SeqPlay("jf_card_ng2_end"),
    SeqWaitLabel("tg_card_ng2_end"),
    SeqGoTo("RETURN_START"),

    SeqAt("CHECK_CARD_VERSION"),
    SeqIf(CardTooNew, "INVALID_CARD"),
    SeqIf(CardFromOldVersion, "SELECT_CARD_TAKEOVER_INIT"),
    SeqGoTo("SELECT_USE_CARD_INIT"),

    SeqAt("SELECT_CARD_INSERT_INIT"),
    SeqDo(GuideAnswer),
    SeqDo(PlayRead),
    SeqPlayAt("jf_card_yes", "imc_card_02/imc_card_02_yn"),
    SeqPlay("jf_card_new_start"),
    SeqWaitLabel("tg_card_new_start"),
    SeqDo(AnswerYes),

    SeqAt("SELECT_CARD_INSERT"),
    SeqIf(TimedOut, "SELECT_CARD_INSERT_TIMEOUT"),
    SeqSet(1),
    SeqIf(Choose, "SELECT_CARD_INSERT_DECIDE"),
    SeqSet(2),
    SeqIf(Choose, "SELECT_CARD_INSERT_YES"),
    SeqSet(3),
    SeqIf(Choose, "SELECT_CARD_INSERT_NO"),
    SeqFrames(1),
    SeqGoTo("SELECT_CARD_INSERT"),

    SeqAt("SELECT_CARD_INSERT_YES"),
    SeqPlayAt("jf_card_yes", "imc_card_02/imc_card_02_yn"),
    SeqFrames(0),
    SeqFrames(1),
    SeqGoTo("SELECT_CARD_INSERT"),

    SeqAt("SELECT_CARD_INSERT_NO"),
    SeqPlayAt("jf_card_no", "imc_card_02/imc_card_02_yn"),
    SeqFrames(0),
    SeqFrames(1),
    SeqGoTo("SELECT_CARD_INSERT"),

    SeqAt("SELECT_CARD_INSERT_TIMEOUT"),
    SeqPlay("jf_card_new_end"),
    SeqWaitLabel("tg_card_new_end"),
    SeqGoTo("RETURN_DEMO"),

    SeqAt("SELECT_CARD_INSERT_DECIDE"),
    SeqDo(HideGuide),
    SeqPlayAt("jf_yn_decision", "imc_card_02/imc_card_02_yn/imc_yn_light"),
    SeqWaitLabel("tg_yn_decision"),
    SeqPlay("jf_card_new_end"),
    SeqWaitLabel("tg_card_new_end"),
    SeqIf(IsYes, "START_NAME_ENTRY"),
    SeqGoTo("RETURN_START"),

    SeqAt("START_NAME_ENTRY"),
    SeqDo(ClearName),
    SeqSub(nameEntryScript),
    SeqIf(HasTimedOut, "START_NAME_ENTRY_ERROR"),
    SeqIf(NameEntryFailed, "START_NAME_ENTRY_ERROR"),
    SeqDo(PlayOpen),
    SeqPlay("jf_card_02"),
    SeqWaitLabel("tg_card_load_start"),
    SeqDo(RestartTime),
    SeqGoTo("START_CARD_SELECT"),

    SeqAt("START_NAME_ENTRY_ERROR"),
    SeqGoTo("RETURN_DEMO"),

    SeqAt("SELECT_CARD_REISSUE_INIT"),
    SeqDo(GuideAnswer),
    SeqDo(PlayRead),
    SeqPlayAt("jf_card_yes", "imc_card_02/imc_card_02_yn"),
    SeqPlay("jf_card_iss_start"),
    SeqWaitLabel("tg_card_iss_start"),
    SeqDo(SayLocked),
    SeqDo(AnswerYes),

    SeqAt("SELECT_CARD_REISSUE"),
    SeqIf(TimedOut, "SELECT_CARD_REISSUE_TIMEOUT"),
    SeqSet(1),
    SeqIf(Choose, "SELECT_CARD_REISSUE_DECIDE"),
    SeqSet(2),
    SeqIf(Choose, "SELECT_CARD_REISSUE_YES"),
    SeqSet(3),
    SeqIf(Choose, "SELECT_CARD_REISSUE_NO"),
    SeqFrames(1),
    SeqGoTo("SELECT_CARD_REISSUE"),

    SeqAt("SELECT_CARD_REISSUE_YES"),
    SeqPlayAt("jf_card_yes", "imc_card_02/imc_card_02_yn"),
    SeqFrames(0),
    SeqFrames(1),
    SeqGoTo("SELECT_CARD_REISSUE"),

    SeqAt("SELECT_CARD_REISSUE_NO"),
    SeqPlayAt("jf_card_no", "imc_card_02/imc_card_02_yn"),
    SeqFrames(0),
    SeqFrames(1),
    SeqGoTo("SELECT_CARD_REISSUE"),

    SeqAt("SELECT_CARD_REISSUE_TIMEOUT"),
    SeqPlay("jf_card_iss_end"),
    SeqWaitLabel("tg_card_iss_end"),
    SeqGoTo("RETURN_DEMO"),

    SeqAt("SELECT_CARD_REISSUE_DECIDE"),
    SeqDo(HideGuide),
    SeqPlayAt("jf_yn_decision", "imc_card_02/imc_card_02_yn/imc_yn_light"),
    SeqWaitLabel("tg_yn_decision"),
    SeqIf(IsYes, "START_CARD_REISSUE"),
    SeqPlay("jf_card_iss_end"),
    SeqWaitLabel("tg_card_iss_end"),
    SeqGoTo("RETURN_START"),

    SeqAt("START_CARD_REISSUE"),
    SeqRun(RequestUnlock),
    SeqIf(HasFailed, "WAIT_CARD_REISSUE_ERROR"),
    SeqPlay("jf_card_02a"),
    SeqWaitLabel("tg_card_load_start"),

    SeqAt("WAIT_CARD_REISSUE"),
    SeqIf(HasFailed, "WAIT_CARD_REISSUE_ERROR"),
    SeqIf(CardUnlocked, "WAIT_CARD_REISSUE_SUCCESS"),
    SeqFrames(1),
    SeqGoTo("WAIT_CARD_REISSUE"),

    SeqAt("WAIT_CARD_REISSUE_SUCCESS"),
    SeqDo(PlayRead),
    SeqPlay("jf_iss_ok"),
    SeqWaitLabel("tg_iss_ok"),
    SeqDo(SayUnlocked),
    SeqDelay(3.0f),
    SeqPlay("jf_iss_ok_end"),
    SeqWaitLabel("tg_iss_ok_end"),
    SeqPlay("jf_card_02a"),
    SeqWaitLabel("tg_card_load_start"),
    SeqDo(RestartTime),
    SeqGoTo("START_CARD_SELECT"),

    SeqAt("WAIT_CARD_REISSUE_ERROR"),
    SeqDo(PlayError),
    SeqPlay("jf_iss_ng"),
    SeqWaitLabel("tg_iss_ng"),
    SeqDelay(3.0f),
    SeqPlay("jf_iss_ng_end"),
    SeqWaitLabel("tg_iss_ng_end"),
    SeqGoTo("RETURN_START"),

    SeqAt("SELECT_CARD_TAKEOVER_INIT"),
    SeqDo(GuideAnswer),
    SeqDo(PlayRead),
    SeqPlayAt("jf_card_yes", "imc_card_02/imc_card_02_yn"),
    SeqPlay("jf_card_take"),
    SeqWaitLabel("tg_coin_take"),
    SeqDo(AnswerYes),

    SeqAt("SELECT_CARD_TAKEOVER"),
    SeqIf(TimedOut, "SELECT_CARD_TAKEOVER_TIMEOUT"),
    SeqSet(1),
    SeqIf(Choose, "SELECT_CARD_TAKEOVER_DECIDE"),
    SeqSet(2),
    SeqIf(Choose, "SELECT_CARD_TAKEOVER_YES"),
    SeqSet(3),
    SeqIf(Choose, "SELECT_CARD_TAKEOVER_NO"),
    SeqFrames(1),
    SeqGoTo("SELECT_CARD_TAKEOVER"),

    SeqAt("SELECT_CARD_TAKEOVER_YES"),
    SeqPlayAt("jf_card_yes", "imc_card_02/imc_card_02_yn"),
    SeqFrames(0),
    SeqFrames(1),
    SeqGoTo("SELECT_CARD_TAKEOVER"),

    SeqAt("SELECT_CARD_TAKEOVER_NO"),
    SeqPlayAt("jf_card_no", "imc_card_02/imc_card_02_yn"),
    SeqFrames(0),
    SeqFrames(1),
    SeqGoTo("SELECT_CARD_TAKEOVER"),

    SeqAt("SELECT_CARD_TAKEOVER_TIMEOUT"),
    SeqPlay("jf_card_take_end"),
    SeqWaitLabel("tg_card_take_end"),
    SeqGoTo("RETURN_DEMO"),

    SeqAt("SELECT_CARD_TAKEOVER_DECIDE"),
    SeqDo(HideGuide),
    SeqPlayAt("jf_yn_decision", "imc_card_02/imc_card_02_yn/imc_yn_light"),
    SeqWaitLabel("tg_yn_decision"),
    SeqPlay("jf_card_take_end"),
    SeqWaitLabel("tg_card_take_end"),
    SeqIf(IsYes, "START_NAME_ENTRY_TAKEOVER"),
    SeqGoTo("RETURN_START"),

    SeqAt("START_NAME_ENTRY_TAKEOVER"),
    SeqDo(KeepName),
    SeqSub(nameEntryScript),
    SeqIf(HasTimedOut, "START_NAME_ENTRY_TAKEOVER_ERROR"),
    SeqIf(NameEntryFailed, "START_NAME_ENTRY_TAKEOVER_ERROR"),
    SeqDo(PlayOpen),
    SeqPlay("jf_card_02"),
    SeqWaitLabel("tg_card_load_start"),
    SeqDo(RestartTime),
    SeqGoTo("START_CARD_SELECT"),

    SeqAt("START_NAME_ENTRY_TAKEOVER_ERROR"),
    SeqGoTo("RETURN_DEMO"),

    SeqAt("SELECT_USE_CARD_INIT"),
    SeqDo(GuideUseCard),
    SeqDo(PlayRead),
    SeqDo(ShowPlayer),
    SeqPlayAt("jf_card_yes", "imc_card_02/imc_card_02_yn"),
    SeqPlay("jf_card_player_start"),
    SeqWaitLabel("tg_card_player_start"),
    SeqDo(SayUseCard),
    SeqDo(AnswerYes),

    SeqAt("SELECT_USE_CARD"),
    SeqIf(TimedOut, "SELECT_USE_CARD_TIMEOUT"),
    SeqSet(1),
    SeqIf(Choose, "SELECT_USE_CARD_DECIDE"),
    SeqSet(2),
    SeqIf(Choose, "SELECT_USE_CARD_YES"),
    SeqSet(3),
    SeqIf(Choose, "SELECT_USE_CARD_NO"),
    SeqFrames(1),
    SeqGoTo("SELECT_USE_CARD"),

    SeqAt("SELECT_USE_CARD_YES"),
    SeqPlayAt("jf_card_yes", "imc_card_02/imc_card_02_yn"),
    SeqFrames(0),
    SeqFrames(1),
    SeqGoTo("SELECT_USE_CARD"),

    SeqAt("SELECT_USE_CARD_NO"),
    SeqPlayAt("jf_card_no", "imc_card_02/imc_card_02_yn"),
    SeqFrames(0),
    SeqFrames(1),
    SeqGoTo("SELECT_USE_CARD"),

    SeqAt("SELECT_USE_CARD_TIMEOUT"),
    SeqPlay("jf_card_player_end"),
    SeqWaitLabel("tg_card_player_end"),
    SeqGoTo("RETURN_DEMO"),

    SeqAt("SELECT_USE_CARD_DECIDE"),
    SeqDo(HideGuide),
    SeqPlayAt("jf_yn_decision", "imc_card_02/imc_card_02_yn/imc_yn_light"),
    SeqWaitLabel("tg_yn_decision"),
    SeqIf(IsYes, "START_RECEIVE_CARD_DETAIL"),
    SeqPlay("jf_card_player_end"),
    SeqWaitLabel("tg_card_player_end"),
    SeqGoTo("RETURN_START"),

    SeqAt("START_RECEIVE_CARD_DETAIL"),
    SeqRun(RequestDetail),
    SeqIf(HasFailed, "WAIT_RECEIVE_CARD_DETAIL_ERROR"),
    SeqPlay("jf_card_02a"),
    SeqWaitLabel("tg_card_load_start"),

    SeqAt("WAIT_RECEIVE_CARD_DETAIL"),
    SeqIf(HasFailed, "WAIT_RECEIVE_CARD_DETAIL_ERROR"),
    SeqIf(DetailReceived, "WAIT_RECEIVE_CARD_DETAIL_SUCCESS"),
    SeqFrames(1),
    SeqGoTo("WAIT_RECEIVE_CARD_DETAIL"),

    SeqAt("WAIT_RECEIVE_CARD_DETAIL_SUCCESS"),
    SeqPlay("jf_title_gamestart_fo"),
    SeqWaitLabel("tg_title_gamestart_fo"),
    SeqGoTo("START_USE_CARD"),

    SeqAt("WAIT_RECEIVE_CARD_DETAIL_ERROR"),
    SeqDo(PlayError),
    SeqPlay("jf_card_load_error"),
    SeqWaitLabel("tg_card_load_error"),
    SeqDelay(3.0f),
    SeqPlay("jf_card_load_error_end"),
    SeqWaitLabel("tg_card_load_error_end"),
    SeqGoTo("RETURN_START"),

    SeqAt("START_USE_CARD"),
    SeqDo(PlayWithCard),
    SeqPlay("jf_card_load_end"),
    SeqWaitLabel("tg_card_load_end"),
    SeqIf(GetsBonus, "NEW_ENTRY_BONUS_INIT"),
    SeqGoTo("CHECK_CREDIT_INIT"),

    SeqAt("SELECT_NOCARD_INIT"),
    SeqDo(StopVoice),
    SeqDo(HideGuide),
    SeqPlayAt("jf_decision_card", "imc_card_01/imc_decision_b"),
    SeqWaitLabel("tg_decision_card"),
    SeqIf(IsOnline, "SELECT_NOCARD_INIT2"),
    SeqPlay("jf_card_01off_end"),
    SeqWaitLabel("tg_card_01off_end"),
    SeqGoTo("START_NOCARD"),

    SeqAt("SELECT_NOCARD_INIT2"),
    SeqDo(GuideUseCard),
    SeqDo(PlayOpen),
    SeqPlayAt("jf_card_yes", "imc_card_01/imc_card_02_yn"),
    SeqPlay("jf_card_01_05"),
    SeqWaitLabel("tg_card_01_05"),
    SeqDo(AnswerYes),

    SeqAt("SELECT_NOCARD"),
    SeqIf(TimedOut, "SELECT_NOCARD_TIMEOUT"),
    SeqSet(1),
    SeqIf(Choose, "SELECT_NOCARD_DECIDE"),
    SeqSet(2),
    SeqIf(Choose, "SELECT_NOCARD_YES"),
    SeqSet(3),
    SeqIf(Choose, "SELECT_NOCARD_NO"),
    SeqFrames(1),
    SeqGoTo("SELECT_NOCARD"),

    SeqAt("SELECT_NOCARD_YES"),
    SeqPlayAt("jf_card_yes", "imc_card_01/imc_card_02_yn"),
    SeqFrames(0),
    SeqFrames(1),
    SeqGoTo("SELECT_NOCARD"),

    SeqAt("SELECT_NOCARD_NO"),
    SeqPlayAt("jf_card_no", "imc_card_01/imc_card_02_yn"),
    SeqFrames(0),
    SeqFrames(1),
    SeqGoTo("SELECT_NOCARD"),

    SeqAt("SELECT_NOCARD_TIMEOUT"),
    SeqPlay("jf_card_01_timeout"),
    SeqWaitLabel("tg_card_01_timeout"),
    SeqGoTo("RETURN_DEMO"),

    SeqAt("SELECT_NOCARD_DECIDE"),
    SeqDo(HideGuide),
    SeqPlayAt("jf_yn_decision", "imc_card_01/imc_card_02_yn/imc_yn_light"),
    SeqWaitLabel("tg_yn_decision"),
    SeqPlay("jf_card_01_05_yes"),
    SeqWaitLabel("tg_card_01_05_yes"),
    SeqIf(IsYes, "START_NOCARD"),
    SeqGoTo("RETURN_START"),

    SeqAt("START_NOCARD"),
    SeqDo(PlayAsGuest),
    SeqGoTo("CHECK_CREDIT_INIT"),

    SeqAt("CHECK_CREDIT_INIT"),
    SeqDo(HideGuide),
    SeqIf(PayGame, "WAIT_START_GAME_INIT"),
    SeqDo(PlayOpen),
    SeqPlay("jf_coin_start"),
    SeqWaitLabel("tg_coin_start"),
    SeqDo(SayInsertCoin),

    SeqAt("CHECK_CREDIT"),
    SeqIf(PayGame, "CHECK_CREDIT_FINISH"),
    SeqIf(TimedOut, "CHECK_CREDIT_TIMEOUT"),
    SeqFrames(1),
    SeqGoTo("CHECK_CREDIT"),

    SeqAt("CHECK_CREDIT_FINISH"),
    SeqPlay("jf_coin_end"),
    SeqWaitLabel("tg_coin_end"),
    SeqGoTo("WAIT_START_GAME_INIT"),

    SeqAt("CHECK_CREDIT_TIMEOUT"),
    SeqPlay("jf_coin_end"),
    SeqWaitLabel("tg_coin_end"),
    SeqGoTo("RETURN_DEMO"),

    SeqAt("NEW_ENTRY_BONUS_INIT"),
    SeqDo(HideGuide),
    SeqPlay("jf_card_free_start"),
    SeqWaitLabel("tg_card_free_start"),
    SeqDo(SayBonus),
    SeqDo(SayBonus2),
    SeqDo(StartShortTime),

    SeqAt("WAIT_NEW_ENTRY_BONUS"),
    SeqIf(BonusTimedOut, "CHECK_NEW_ENTRY_BONUS_FINISH"),
    SeqFrames(1),
    SeqGoTo("WAIT_NEW_ENTRY_BONUS"),

    SeqAt("CHECK_NEW_ENTRY_BONUS_FINISH"),
    SeqPlay("jf_card_free_end"),
    SeqWaitLabel("tg_card_free_end"),
    SeqGoTo("WAIT_START_GAME_INIT"),

    SeqAt("WAIT_START_GAME_INIT"),
    SeqRun(StartGame),

    SeqAt("WAIT_START_GAME"),
    SeqIf(GameStarted, "FINISH"),
    SeqFrames(1),
    SeqGoTo("WAIT_START_GAME"),

    SeqAt("RETURN_START"),
    SeqDo(HideGuide),
    SeqDo(ForgetCard),
    SeqWait(ForgetDone),
    SeqGoTo("START"),

    SeqAt("RETURN_DEMO"),
    SeqDo(PlayClose),
    SeqDo(ReturnToDemo),

    SeqAt("FINISH"),
    SeqDo(Leave),
    SeqWait(ForgetDone),
    SeqDelay(2.75f),
    SeqDo(CloseTask),
    SeqGo(waitForever),
    SeqFinish(),
};

// FUNCTION: GC471 0x005a40a0
void CStartTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        {
            SeqSetup setup = { startScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, movieFile, "", 0 };
            CSeq_Base* script = new CSeq_Base;
            script->Setup(this, &setup);
            scripts.push_back(script);
        }
        state = TASK_RUNNING;
        break;
    }
    CSeqTaskBase::Update();
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x004498c0 ??_GCStartTask@@UAEPAXI@Z
// FUNCTION: GC471 0x004498f0 ??_ECStartTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x00449900 ??_ECStartTask@@WEI@AEPAXI@Z
