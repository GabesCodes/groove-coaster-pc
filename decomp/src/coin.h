/**
 * @file
 * Credits and opening hours.
 *
 * The coin side belongs to the cabinet and is not decompiled. Our program replaces it (`port/flow/cabinet.cpp`): play
 * is always free. The opening hours are the original's.
 */
#pragma once

/**
 * The coin box and the hall's opening hours. Working name. There is one, see Coin().
 *
 * The original object also counts coins from the coin switches or the I/O board, plays their sound and draws the signs
 * "closing soon" and "closed". It holds at most 9 credits. None of its data is declared here.
 */
class CCoin {
public:
    /** The text for the credit panel. Our program says `FREE PLAY`. Called by CPanel_Credit::Update(). */
    // EXTERN: GC471 0x00634020
    const char* Text();
    /**
     * Coins put in towards the next credit. Always 0 in our program.
     * @callers TimedOut(), ShowCoins(), Begin(), CDemoLoopTask::Init(), CDemoLoopTask::Update(),
     *          CCommon2DTask::UpdateInsert()
     */
    // EXTERN: GC471 0x006340f0
    int Coins();
    /**
     * Credits that are paid and not used, 0 to 9. Always 0 in our program.
     * @callers TimedOut(), Begin(), CDemoLoopTask::Init(), CDemoLoopTask::Update(), CCommon2DTask::UpdateInsert()
     */
    // EXTERN: GC471 0x00634120
    int Credits();
    /**
     * Takes one credit for a game.
     * @return True when the game is paid: a credit was there, or play is free. Always true in our program.
     * @callers PayGame()
     */
    // EXTERN: GC471 0x00634c60
    bool UseCredit();
    /**
     * Whether a game can begin: play is free or a credit is there, and the hall is open. Always true in our program.
     * @callers CDemoLoopTask::Update(), CCommon2DTask::UpdateInsert()
     */
    // EXTERN: GC471 0x00634cc0
    bool CanStart();
    /** Whether the operator has set free play, ScoreRule::coinsPerPlay 0. */
    bool IsFreePlay();
    /**
     * Time left until closing time, from the operator's settings and the computer's clock.
     *
     * With ScoreRule::weekly each day has its own hours. Hours that go past midnight belong to the day they began.
     * @return Minutes. 0 while closed, 1440 when the hall is always open, which means that opening and closing time
     *         are the same.
     * @callers CDemoLoopTask::Update(), CCommon2DTask::UpdateInsert(), and the original's CanStart
     */
    int MinutesOpen();
    /**
     * Closing time of the current day. Only the original's closing sign asks. Nothing in the decompiled source does.
     * @return Minutes after midnight. After midnight, but before last night's closing time, that one is still
     *         returned. 0 without settings, and with weekly hours also on a day that is always open.
     */
    int ClosingTime();
};
/** The coin box. Our program replaces it by one that needs no coins. */
// EXTERN: GC471 0x006340e0
CCoin* Coin();
