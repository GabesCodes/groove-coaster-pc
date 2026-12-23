/**
 * @file
 * Entering a name for a new card: a board of letters, the question whether the name is right, and storing the card.
 *
 * The start screen runs `nameEntryScript` as a part of its own script, see start.cpp. Most functions here are steps of
 * that script. A name has 1 to 8 letters of the board. The movie is the start screen's.
 *
 * `nameEntryScript` in the order of its labels:
 * - `:Start`: the board, EnterName(). An empty name leads back here. A name that is refused is emptied first.
 * - The question, `askNameScript`. "No" leads back to the board and keeps the name.
 * - `:Save`: stores a new card. `:Save_TakeOver` stores a renewed card, see #nameTakenOver.
 * - `:Timeout`: shows an error when the 99.9 seconds are over. Board and question share them.
 * - `:End`: clears up. The start screen then looks at the countdown and at #nameEntryFailed.
 */
#include <mbstring.h>
#include <stdio.h>
#include "start.h"
#include "selectmusic.h"

/** A counted reference to a clip. 4 bytes. The same functions as MoviePtr, for a ShownClip. */
// EXTERN: GC471 0x00507d5c __mbslen
// EXTERN: GC471 0x00507cee __mbsstr

class ClipRef {
public:
    /**
     * Makes a reference to nothing.
     * @param none  Always 0.
     */
    // EXTERN: GC471 0x00432420 ??0ClipRef@@QAE@H@Z
    ClipRef(int none);
    /** Gives the clip back. */
    // EXTERN: GC471 0x004330a0
    ~ClipRef();
    /**
     * Refers to another clip and gives the old one back.
     * @param newClip  The clip, or NULL.
     * @return This reference.
     */
    // EXTERN: GC471 0x004497c0
    ClipRef& operator=(ShownClip* newClip);
    /**
     * Gives the clip back and refers to nothing.
     * @param unused  Not used. The callers pass 0.
     * @return This reference.
     */
    // EXTERN: GC471 0x0040cc30
    ClipRef& Clear(int unused);
    /** The clip, or NULL. */
    // EXTERN: GC471 0x0040b760
    ShownClip* Get();

    ShownClip* clip;               ///< The clip, or NULL.
};

/** Sizes of the board and the name. */
enum {
    BOARD_ROWS = 10,               ///< Rows of letters.
    BOARD_COLUMNS = 10,            ///< Fields in a row.
    NAME_SIZE = 8                  ///< Letters of the longest name.
};

/** Text of an empty field. The hand passes over it. */
// GLOBAL: GC471 0x0077ca24
static const char* letterNone = "SKIP";
/** Text of the field that takes the last letter away. */
// GLOBAL: GC471 0x0077ca28
static const char* letterBack = "BS";
/** Text of the field that ends the entry. */
// GLOBAL: GC471 0x0077ca2c
static const char* letterEnter = "ENTER";
/** Text of the field for a space. */
// GLOBAL: GC471 0x0077ca30
static const char* letterSpace = " ";

/**
 * The board of letters, by row and column.
 *
 * A field with more than one letter is a special one. SPACE, BS and ENTER fill two columns each, and the hand treats
 * these as one place.
 */
// GLOBAL: GC471 0x00783578
static const char* board[BOARD_ROWS][BOARD_COLUMNS] = {
    { "A", "B", "C", "D", "E", "F", "G", "H", "I", "J" },
    { "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T" },
    { "U", "V", "W", "X", "Y", "Z", letterNone, letterNone, letterNone, letterNone },
    { "a", "b", "c", "d", "e", "f", "g", "h", "i", "j" },
    { "k", "l", "m", "n", "o", "p", "q", "r", "s", "t" },
    { "u", "v", "w", "x", "y", "z", letterNone, letterNone, letterNone, letterNone },
    { "1", "2", "3", "4", "5", "6", "7", "8", "9", "0" },
    { "!", "?", ",", ".", "/", "-", "+", ":", "<", ">" },
    { "_", "\\", "@", "*", "#", "&", "=", letterNone, "(", ")" },
    { letterSpace, letterSpace, letterBack, letterBack, letterNone, letterNone, letterNone, letterNone, letterEnter, letterEnter },
};
/** Height of the small hand for the first nine rows, in the movie's pixels. The last row has only special fields. */
// GLOBAL: GC471 0x006dcbec
static const float rowPlaces[BOARD_ROWS - 1] = { 382.0f, 422.0f, 462.0f, 510.0f, 550.0f, 590.0f, 638.0f, 686.0f, 726.0f };

/** The question whether the name is right has been answered with a button. */
// GLOBAL: GC471 0x007f2196
static bool answered;
/** The answer that is chosen now. The question begins with no. */
// GLOBAL: GC471 0x007f2197
static bool answerYes;
/** Letters entered so far, 0 to 8. */
// GLOBAL: GC471 0x007f21d0
static int nameLength;
/** The name being entered, filled up with zero bytes. */
// GLOBAL: GC471 0x007f21d4
static char newName[NAME_SIZE + 1];
/** Column of the hand on the board, 0 to 9. */
// GLOBAL: GC471 0x007f2528
static int column;
/** Row of the hand on the board, 0 to 9. */
// GLOBAL: GC471 0x007f252c
static int row;
/** Column of the first ENTER field, looked up by BeginEntry(). */
// GLOBAL: GC471 0x007f2530
static int enterColumn;
/** Row of the ENTER fields. */
// GLOBAL: GC471 0x007f2534
static int enterRow;
/** The frame around one letter of the board. */
// GLOBAL: GC471 0x00811d98
static ClipRef smallHand(0);
/** The wide frame around SPACE and BS. ENTER has a mark of its own in the movie. */
// GLOBAL: GC471 0x00811d9c
static ClipRef wideHand(0);

/**
 * Counts the letters of a text. A letter of two bytes counts once.
 * @param text  Text in the computer's code page.
 * @return Number of letters.
 * @callers BeginEntry()
 */
// FUNCTION: GC471 0x00449820
inline unsigned TextLength(const char* text)
{
    return _mbslen((const unsigned char*)text);
}

/** Gives both hands back at the end of the name entry. */
// FUNCTION: GC471 0x005a4eb0
static void DropHands(CSeq_Base* script)
{
    smallHand.Clear(0);
    wideHand.Clear(0);
}

/** Whether the name is empty. */
// FUNCTION: GC471 0x005a4ed0
static int NoName(CSeq_Base* script)
{
    return nameLength == 0;
}

/**
 * Hands the entered name to the movie, for the question whether it is right.
 * @param script    The script that asks.
 * @param[out] out  The name. Room for 64 bytes.
 * @return Always NULL, which means that the text is in `out`.
 */
// FUNCTION: GC471 0x005a4ef0
static const char* EnteredName(CSeq_Base* script, char* out)
{
    strcpy_s(out, 64, newName);
    return NULL;
}

/** Whether the chosen answer is yes. */
// FUNCTION: GC471 0x005a4f10
static int SaidYes(CSeq_Base* script)
{
    return answerYes;
}

/** Whether the question was answered, and not only the choice moved. */
// FUNCTION: GC471 0x005a4f20
static int HasAnswered(CSeq_Base* script)
{
    return answered;
}

/** Begins the question anew, with no as the choice. */
// FUNCTION: GC471 0x005a4f30
static void ForgetAnswer(CSeq_Base* script)
{
    answerYes = false;
    answered = false;
}

/** Whether the card is from an earlier version and keeps its records. */
// FUNCTION: GC471 0x005a4f50
static int TakesOver(CSeq_Base* script)
{
    return nameTakenOver ? 1 : 0;
}

/**
 * The text of a field of the board.
 * @param atColumn  Column, from 0.
 * @param atRow     Row, from 0.
 * @return A letter or one of the special texts. `SKIP` outside the board.
 * @callers BeginEntry(), HasMoved(), PressLetter(), MoveDown(), MoveUp(), MoveLeft(), MoveRight(), EnterName()
 */
// FUNCTION: GC471 0x005a4f70
static const char* LetterAt(int atColumn, int atRow)
{
    if (atColumn < ARRAYSIZE(board[0]) && atRow < ARRAYSIZE(board)) {
        return board[atRow][atColumn];
    }
    return letterNone;
}

/**
 * Writes one letter of the name into the movie.
 * @param movie   The start screen's movie.
 * @param place   Place in the name, from 0.
 * @param letter  The letter. 0 or a space empties the place.
 * @callers ShowName(), EnterName()
 */
// FUNCTION: GC471 0x005a4fa0
static void ShowLetter(MoviePtr movie, int place, char letter)
{
    char where[] = "/imc_name/imc_name_entry/imc_name_entry_anim*/imc_name_entry_text/txt_name_entry";
    char letters[2];
    letters[0] = letter;
    letters[1] = 0;
    where[44] = (char)('1' + place);
    movie.Get()->SetText(where, letters);
}

/** Empties the name in the question and hides both hands, after the time ran out. */
// FUNCTION: GC471 0x005a5040
static void EndEntry(CSeq_Base* script)
{
    MoviePtr movie(script->Movie());
    if (movie.Valid()) {
        movie.Get()->SetText("/imc_name/imc_name_text/txt_name", "");
    }
    wideHand.Get()->SetVisible(false);
    smallHand.Get()->SetVisible(false);
}

bool IsForbiddenName(const char* name);
bool IsTakenName(const char* name);

/** Whether the name contains a forbidden word, see IsForbiddenName(). */
// FUNCTION: GC471 0x005a5110
static int ForbiddenName(CSeq_Base* script)
{
    return IsForbiddenName(newName);
}

/** Whether the name is one that the game uses itself, see IsTakenName(). */
// FUNCTION: GC471 0x005a5130
static int TakenName(CSeq_Base* script)
{
    return IsTakenName(newName);
}

/**
 * Shows the whole name: the letters, and which place is next.
 * @param movie  The start screen's movie.
 * @callers BeginEntry(), ClearName(), PressLetter()
 * @quirk With all 8 letters entered it marks a ninth place as the next one.
 */
// FUNCTION: GC471 0x005a5150
static void ShowName(MoviePtr movie)
{
    char where[] = "/imc_name/imc_name_entry/imc_name_entry_anim*";
    int i;
    for (i = 0; i < NAME_SIZE; i++) {
        ShowLetter(movie, i, newName[i]);
    }
    for (i = 0; i < nameLength; i++) {
        where[44] = (char)('1' + i);
        movie.Get()->GotoAt(where, "jf_nmentry_dec");
    }
    where[44] = (char)('1' + i);
    movie.Get()->GotoAt(where, "jf_nmentry_on");
    i++;
    for (; i < NAME_SIZE; i++) {
        where[44] = (char)('1' + i);
        movie.Get()->GotoAt(where, "jf_nmentry_off");
    }
}

/** Hides the booster guide at the bottom. */
// FUNCTION: GC471 0x005a52a0
static void HideHelp(CSeq_Base* script)
{
    CCommon2DTask* common = Common2D();
    if (common != NULL) {
        common->HideControls();
    }
}

/** Waits until the renewed card is stored, request 3. A failure sets #nameEntryFailed. */
// FUNCTION: GC471 0x005a52c0
static int WaitReissue(CSeq_Base* script)
{
    Session* session = CurrentSession();
    if (session != NULL) {
        int request = session->RequestState(3);
        if (request == 3) {
            nameEntryFailed = true;
        } else if (request == 4 && !session->IsBusy()) {
            return 1;
        }
    }
    return 0;
}

/** Waits until the new card is stored, request 1. A failure sets #nameEntryFailed. */
// FUNCTION: GC471 0x005a5320
static int WaitInsert(CSeq_Base* script)
{
    Session* session = CurrentSession();
    if (session != NULL) {
        int request = session->RequestState(1);
        if (request == 3) {
            nameEntryFailed = true;
        } else if (request == 4 && !session->IsBusy()) {
            return 1;
        }
    }
    return 0;
}

/**
 * Begins the entry: 99.9 seconds, the two hands, and the name from #nameEntered.
 *
 * The hand begins at A. If there is a name already, it begins at ENTER.
 */
// FUNCTION: GC471 0x005a5380
static void BeginEntry(CSeq_Base* script)
{
    MoviePtr movie(script->Movie());
    smallHand = ((ShownMovie*)movie.Get())->Attach("mc_name_cursor_s_link", 0, "/imc_name/imc_name_blank");
    wideHand = ((ShownMovie*)movie.Get())->Attach("mc_name_cursor_m_link", 1, "/imc_name/imc_name_blank");
    Countdown()->Set(99.9f, 10);
    memcpy(newName, nameEntered, sizeof(newName));
    nameLength = TextLength(newName);
    column = 0;
    row = 0;
    enterColumn = 0;
    enterRow = 0;
    nameEntryFailed = false;
    for (int i = 0; i < ARRAYSIZE(board[0]); i++) {
        for (int j = 0; j < ARRAYSIZE(board); j++) {
            if (CompareText(LetterAt(i, j), letterEnter) == 0) {
                enterColumn = i;
                enterRow = j;
                goto found;
            }
        }
    }
found:
    if (nameLength > 0) {
        column = enterColumn;
        row = enterRow;
        movie.Get()->Goto("jf_name_ok_on");
    }
    ShowName(movie);
}

/** Empties the name after it was refused. */
// FUNCTION: GC471 0x005a5560
static void ClearName(CSeq_Base* script)
{
    MoviePtr movie(script->Movie());
    memset(newName, 0, sizeof(newName));
    nameLength = 0;
    ShowName(movie);
}

/** Plays the sound of an opening window. */
// FUNCTION: GC471 0x005a55f0
static void PlayWindow(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "SE_WIN_OPEN", false, 0, 0, NULL);
}

/** Plays the sound for a name that is refused and for network errors. */
// FUNCTION: GC471 0x005a5610
static void PlayError(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "NES_ERROR_FIX", false, 0, 0, NULL);
}

/** Plays the sound for a card that was stored. */
// FUNCTION: GC471 0x005a5630
static void PlayStored(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "NES_READ_FIX", false, 0, 0, NULL);
}

/** Plays the sound for "no" and for the time running out. */
// FUNCTION: GC471 0x005a5650
static void PlayCancel(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "SE_CANCEL", false, 0, 0, NULL);
}

/** Plays the sound for a letter and for "yes". */
// FUNCTION: GC471 0x005a5670
static void PlayDecide(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
}

/** Plays the sound for moving the hand or the choice. */
// FUNCTION: GC471 0x005a5690
static void PlayMove(CSeq_Base* script)
{
    GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
}

/**
 * Whether the hand has reached another place, after a Move function has taken one step.
 *
 * Fields that are empty or say the same as before do not count, so the hand goes on over them.
 * @param movie   The start screen's movie. Its mark for ENTER is switched on or off.
 * @param before  Text of the field where the move began.
 * @return True when the hand can stay here.
 * @effects Plays the sound for a move.
 * @callers MoveDown(), MoveUp(), MoveLeft(), MoveRight()
 */
// FUNCTION: GC471 0x005a56b0
static bool HasMoved(MoviePtr movie, const char* before)
{
    bool moved = false;
    if (before != NULL) {
        const char* letter = LetterAt(column, row);
        if (CompareText(letter, letterNone) != 0 && CompareText(letter, before) != 0) {
            PlayMove(NULL);
            moved = true;
            if (movie.Valid()) {
                if (CompareText(before, letterEnter) == 0) {
                    movie.Get()->Goto("jf_name_ok_off");
                } else if (CompareText(letter, letterEnter) == 0) {
                    movie.Get()->Goto("jf_name_ok_on");
                }
            }
        }
    }
    return moved;
}

/**
 * Presses the field under the hand.
 *
 * A letter is added. After the eighth the hand jumps to ENTER, and further letters do nothing. BS takes the last letter
 * away. ENTER checks the name.
 * @param movie  The start screen's movie.
 * @return 1 after ENTER, also when the name is empty or not allowed. The script finds out which. Otherwise 0.
 * @callers EnterName()
 */
// FUNCTION: GC471 0x005a57d0
static int PressLetter(MoviePtr movie)
{
    const char* letter = LetterAt(column, row);
    if (CompareText(letter, letterBack) == 0) {
        if (nameLength > 0) {
            nameLength--;
            newName[nameLength] = 0;
        }
        ShowName(movie);
        PlayDecide(NULL);
    } else if (CompareText(letter, letterEnter) == 0) {
        if (NoName(NULL) == 1 || TakenName(NULL) == 1 || ForbiddenName(NULL) == 1) {
            PlayError(NULL);
        } else {
            PlayDecide(NULL);
        }
        return 1;
    } else if (CompareText(letter, letterNone) == 0) {
    } else if (nameLength < NAME_SIZE) {
        newName[nameLength] = letter[0];
        nameLength++;
        if (nameLength == NAME_SIZE) {
            column = enterColumn;
            row = enterRow;
            movie.Get()->Goto("jf_name_ok_on");
        }
        ShowName(movie);
        PlayDecide(NULL);
    }
    return 0;
}

/** Shows the booster guide for the board and lets the navigator speak, `card_00`. */
// FUNCTION: GC471 0x005a59c0
static void HelpBoard(CSeq_Base* script)
{
    CCommon2DTask* common = Common2D();
    if (common != NULL) {
        common->ShowControls(5, 2, 11, GUIDE_NONE, false);
    }
    VoiceTask()->Say(VOICE_NAVIGATOR, GuestNavigator(), 5, 0, 0, true, -1, NULL);
}

/** Shows the booster guide for the question and lets the navigator speak, `card_01`. */
// FUNCTION: GC471 0x005a5a10
static void HelpQuestion(CSeq_Base* script)
{
    CCommon2DTask* common = Common2D();
    if (common != NULL) {
        common->ShowControls(5, 1, 12, GUIDE_NONE, false);
    }
    VoiceTask()->Say(VOICE_NAVIGATOR, GuestNavigator(), 5, 1, 0, true, -1, NULL);
}

/** Sends the name of a renewed card to the network. Sets #nameEntryFailed when that is not possible. */
// FUNCTION: GC471 0x005a5a60
static void SendReissue(CSeq_Base* script)
{
    nameEntryFailed = true;
    Session* session = CurrentSession();
    if (session != NULL) {
        char text[256];
        CopyText(newName, text, 256);
        if (session->RequestCardReissue(text, 0, 0, Config()->VersionNumber()) == true) {
            nameEntryFailed = false;
        }
    }
}

/** Sends the name of a new card to the network. Sets #nameEntryFailed when that is not possible. */
// FUNCTION: GC471 0x005a5ae0
static void SendInsert(CSeq_Base* script)
{
    nameEntryFailed = true;
    Session* session = CurrentSession();
    if (session != NULL) {
        char text[256];
        CopyText(newName, text, 256);
        if (session->RequestCardInsert(text, 0, 0, Config()->VersionNumber()) == true) {
            nameEntryFailed = false;
        }
    }
}

/**
 * Moves the hand down to the next other field. Goes on at the top after the last row.
 * @param movie  The start screen's movie.
 * @callers EnterName()
 */
// FUNCTION: GC471 0x005a5b60
static void MoveDown(MoviePtr movie)
{
    const char* before = LetterAt(column, row);
    for (int i = 0; i < ARRAYSIZE(board); i++) {
        row = (row + 1) % ARRAYSIZE(board);
        if (HasMoved(movie, before) == true) {
            break;
        }
    }
}

/**
 * Moves the hand up to the next other field. Goes on at the bottom after the first row.
 * @param movie  The start screen's movie.
 * @callers EnterName()
 */
// FUNCTION: GC471 0x005a5c20
static void MoveUp(MoviePtr movie)
{
    const char* before = LetterAt(column, row);
    for (int i = 0; i < ARRAYSIZE(board); i++) {
        row = row > 0 ? row - 1 : ARRAYSIZE(board) - 1;
        if (HasMoved(movie, before) == true) {
            break;
        }
    }
}

/**
 * Moves the hand left to the next other field. Goes on at the right end of the row.
 * @param movie  The start screen's movie.
 * @callers EnterName()
 */
// FUNCTION: GC471 0x005a5cf0
static void MoveLeft(MoviePtr movie)
{
    const char* before = LetterAt(column, row);
    for (int i = 0; i < ARRAYSIZE(board[0]); i++) {
        column = column > 0 ? column - 1 : ARRAYSIZE(board[0]) - 1;
        if (HasMoved(movie, before) == true) {
            break;
        }
    }
}

/**
 * Moves the hand right to the next other field. Goes on at the left end of the row.
 * @param movie  The start screen's movie.
 * @callers EnterName()
 */
// FUNCTION: GC471 0x005a5dc0
static void MoveRight(MoviePtr movie)
{
    const char* before = LetterAt(column, row);
    for (int i = 0; i < ARRAYSIZE(board[0]); i++) {
        column = (column + 1) % ARRAYSIZE(board[0]);
        if (HasMoved(movie, before) == true) {
            break;
        }
    }
}

/**
 * One frame of the question whether the name is right. Goes on when the choice moved, was made, or time is over.
 *
 * @quirk Asks the switches of the sticks directly instead of the CInputManager, so it sees them one frame earlier than
 *        other screens. EnterName() does the same.
 */
// FUNCTION: GC471 0x005a5e80
static int AskName(CSeq_Base* script)
{
    Countdown()->Step();
    if (Countdown()->CheckOver()) {
        PlayCancel(NULL);
        return 1;
    } else if (SwitchPressed(6) || SwitchPressed(11)) {
        if (answerYes == true) {
            PlayMove(NULL);
            answerYes = false;
            return 1;
        }
    } else if (SwitchPressed(5) || SwitchPressed(10)) {
        if (answerYes != true) {
            PlayMove(NULL);
            answerYes = true;
            return 1;
        }
    } else if (AnyButtonPressed()) {
        if (answerYes == true) {
            PlayDecide(NULL);
        } else {
            PlayCancel(NULL);
        }
        answered = true;
        return 1;
    }
    return 0;
}

/**
 * One frame of the board: moves the hand, presses a field and shows both. Goes on after ENTER and when time is over.
 *
 * A held stick repeats after 16 frames and then every 8, see SwitchRepeated(). The letter under the hand is shown at
 * the next place of the name.
 */
// FUNCTION: GC471 0x005a5f90
static int EnterName(CSeq_Base* script)
{
    MoviePtr movie(script->Movie());
    int done = 0;
    Countdown()->Step();
    if (Countdown()->CheckOver()) {
        return 1;
    } else if (AnyButtonPressed()) {
        if (PressLetter(movie)) {
            done = 1;
        }
        movie.Get()->Goto("jf_name_error_ini");
    } else {
        if (SwitchRepeated(8) || SwitchRepeated(13)) {
            MoveRight(movie);
        } else if (SwitchRepeated(7) || SwitchRepeated(12)) {
            MoveLeft(movie);
        }
        if (SwitchRepeated(5) || SwitchRepeated(10)) {
            MoveUp(movie);
        } else if (SwitchRepeated(6) || SwitchRepeated(11)) {
            MoveDown(movie);
        }
    }
    const char* letter = LetterAt(column, row);
    if (CompareText(letter, letterSpace) == 0) {
        ClipMatrix matrix = MoveMatrix(109.0f, 773.0f, 0.0f);
        wideHand.Get()->SetMatrix(matrix);
        wideHand.Get()->SetVisible(true);
        smallHand.Get()->SetVisible(false);
        ShowLetter(movie, nameLength, letterSpace[0]);
    } else if (CompareText(letter, letterBack) == 0) {
        ClipMatrix matrix = MoveMatrix(205.0f, 773.0f, 0.0f);
        wideHand.Get()->SetMatrix(matrix);
        wideHand.Get()->SetVisible(true);
        smallHand.Get()->SetVisible(false);
        ShowLetter(movie, nameLength, letterSpace[0]);
    } else if (CompareText(letter, letterEnter) == 0) {
        wideHand.Get()->SetVisible(false);
        smallHand.Get()->SetVisible(false);
        ShowLetter(movie, nameLength, letterSpace[0]);
    } else if (column < ARRAYSIZE(board[0]) && row < ARRAYSIZE(board)) {
        float x = column * 48.0f + 110.0f;
        float y = rowPlaces[row];
        ClipMatrix matrix = MoveMatrix(x, y, 0.0f);
        smallHand.Get()->SetMatrix(matrix);
        wideHand.Get()->SetVisible(false);
        smallHand.Get()->SetVisible(true);
        ShowLetter(movie, nameLength, letter[0]);
    } else {
        ShowLetter(movie, nameLength, letterSpace[0]);
    }
    return done;
}

// ---- Names that are not allowed

/** Where a forbidden word counts. The values can be added up, 15 is all four. */
enum {
    WORD_AT_START = 1,             ///< When the name begins with it.
    WORD_AT_END = 2,               ///< When the name ends with it.
    WORD_ANYWHERE = 4,             ///< Anywhere in the name.
    WORD_ALONE = 8                 ///< When it is the whole name.
};
/** A word that is not allowed in a name. 8 bytes. */
struct ForbiddenWord {
    const char* text;              ///< The word in capitals.
    int kind;                      ///< Where it counts, a sum of #WORD_AT_START and the others.
};
/**
 * Words that a name must not contain, in capitals. Used by IsForbiddenName().
 *
 * @quirk 95 of the 323 words have more than 8 letters. A name has at most 8, so these can never be found.
 */
// GLOBAL: GC471 0x0077ca40
static ForbiddenWord forbiddenWords[323] = {
    { "AINU", 8 }, { "AINOKO", 8 }, { "ASS", 8 }, { "ASSHOLE", 15 }, { "ANAL", 8 }, { "ANUS", 9 }, { "AMEKO", 8 },
    { "AMEKOH", 8 }, { "AMEKOU", 8 }, { "ISARI", 8 }, { "IZARI", 8 }, { "ITAKO", 8 }, { "ITAKOH", 8 },
    { "ITAKOU", 8 }, { "IMEKURA", 8 }, { "INKOH", 8 }, { "INKOU", 8 }, { "INKO", 8 }, { "INKEI", 8 }, { "INSHIN", 8 },
    { "INSIN", 8 }, { "INBAI", 8 }, { "IMPO", 8 }, { "INPO", 8 }, { "IMPOTENZ", 15 }, { "INMO", 8 }, { "INMOH", 8 },
    { "INMOU", 8 }, { "VAGINA", 15 }, { "WAGINA", 15 }, { "USUNORO", 15 }, { "UTSU", 8 }, { "UTU", 8 }, { "UNKO", 8 },
    { "UNCO", 8 }, { "UNCHI", 8 }, { "UNTI", 8 }, { "ETA", 8 }, { "ERO", 8 }, { "ELO", 8 }, { "ENKO", 8 },
    { "ENKOH", 8 }, { "ENKOU", 8 }, { "ENJOKOHSAI", 15 }, { "ENJOKOUSAI", 15 }, { "ENJOKOSAI", 15 }, { "OKASU", 8 },
    { "OKASITE", 8 }, { "OKASARE", 8 }, { "OKASOU", 8 }, { "OKASOH", 8 }, { "OKASO", 8 }, { "OSI", 8 },
    { "ONANI", 9 }, { "OMECO", 8 }, { "OMEKO", 8 }, { "OWAIYA", 8 }, { "GAKI", 8 }, { "KATAWA", 8 },
    { "GACHAME", 15 }, { "GANSYA", 8 }, { "KITI", 8 }, { "KICHI", 8 }, { "KITIGAI", 15 }, { "KICHIGAI", 15 },
    { "KITTYGUY", 15 }, { "GITTYO", 8 }, { "KINTAMA", 15 }, { "KIMTAMA", 15 }, { "KIJIRUSI", 8 }, { "KIZIRUSHI", 8 },
    { "KIZIRUSI", 8 }, { "KUSO", 8 }, { "KUSOGAKI", 15 }, { "CLITORIS", 15 }, { "KURONBO", 8 }, { "KETOH", 8 },
    { "KETOU", 8 }, { "KETO", 8 }, { "GOKAN", 8 }, { "GOHKAN", 8 }, { "GOUKAN", 8 }, { "KOMAN", 8 }, { "KOHMAN", 8 },
    { "KOUMAN", 8 }, { "COMAN", 8 }, { "COHMAN", 8 }, { "COUMAN", 8 }, { "KOKUZIN", 9 }, { "KOKUJIN", 9 },
    { "KOKE", 8 }, { "KODIKI", 9 }, { "KOZIKI", 9 }, { "KOJIKI", 8 }, { "KOROSU", 8 }, { "KOLOSU", 8 },
    { "ZAMEN", 9 }, { "SINA", 8 }, { "SHINA", 8 }, { "SINAHA", 8 }, { "SINAJIN", 15 }, { "SINAZIN", 15 },
    { "SINADIN", 15 }, { "SHINAJIN", 15 }, { "SHINAZIN", 15 }, { "SHINADIN", 15 }, { "SHI", 8 }, { "SI", 8 },
    { "SINOUKOUSYOU", 8 }, { "SINOUKOUSYOH", 8 }, { "SINOUKOUSYO", 8 }, { "SINOUKOHSYOU", 8 }, { "SINOUKOHSYOH", 8 },
    { "SINOUKOHSYO", 8 }, { "SINOUKOSYOU", 8 }, { "SINOUKOSYOH", 8 }, { "SINOUKOSYO", 8 }, { "SINOHKOUSYOU", 8 },
    { "SINOHKOUSYOH", 8 }, { "SINOHKOUSYO", 8 }, { "SINOHKOHSYOU", 8 }, { "SINOHKOHSYOH", 8 }, { "SINOHKOHSYO", 8 },
    { "SINOHKOSYOU", 8 }, { "SINOHKOSYOH", 8 }, { "SINOHKOSYO", 8 }, { "SINOKOUSYOU", 8 }, { "SINOKOUSYOH", 8 },
    { "SINOKOUSYO", 8 }, { "SINOKOHSYOU", 8 }, { "SINOKOHSYOH", 8 }, { "SINOKOHSYO", 8 }, { "SINOKOSYOU", 8 },
    { "SINOKOSYOH", 8 }, { "SINOKOSYO", 8 }, { "SHINOUKOUSYOU", 8 }, { "SHINOUKOUSYOH", 8 }, { "SHINOUKOUSYO", 8 },
    { "SHINOUKOHSYOU", 8 }, { "SHINOUKOHSYOH", 8 }, { "SHINOUKOHSYO", 8 }, { "SHINOUKOSYOU", 8 },
    { "SHINOUKOSYOH", 8 }, { "SHINOUKOSYO", 8 }, { "SHINOHKOUSYOU", 8 }, { "SHINOHKOUSYOH", 8 },
    { "SHINOHKOUSYO", 8 }, { "SHINOHKOHSYOU", 8 }, { "SHINOHKOHSYOH", 8 }, { "SHINOHKOHSYO", 8 },
    { "SHINOHKOSYOU", 8 }, { "SHINOHKOSYOH", 8 }, { "SHINOHKOSYO", 8 }, { "SHINOKOUSYOU", 8 }, { "SHINOKOUSYOH", 8 },
    { "SHINOKOUSYO", 8 }, { "SHINOKOHSYOU", 8 }, { "SHINOKOHSYOH", 8 }, { "SHINOKOHSYO", 8 }, { "SHINOKOSYOU", 8 },
    { "SHINOKOSYOH", 8 }, { "SHINOKOSYO", 8 }, { "JAP", 8 }, { "SHOKUBUTUNINGEN", 15 }, { "SHOKUBUTSUNINGEN", 15 },
    { "SYOKUBUTUNINGEN", 15 }, { "SYOKUBUTSUNINGEN", 15 }, { "SHOBEN", 15 }, { "SHOHBEN", 15 }, { "SHOUBEN", 9 },
    { "SIRAKKO", 8 }, { "SIRACCO", 8 }, { "SHIRAKKO", 8 }, { "SHIRACCO", 8 }, { "SCATOLOGY", 15 }, { "SCATORO", 15 },
    { "SCATOLO", 15 }, { "SEIEKI", 9 }, { "SEX", 15 }, { "SEMUSI", 8 }, { "SEMUSHI", 8 }, { "DAIBEN", 15 },
    { "DAPPUN", 15 }, { "TIEOKURE", 15 }, { "CHIEOKURE", 15 }, { "TITU", 8 }, { "TITSU", 8 }, { "CHITU", 8 },
    { "CHITSU", 8 }, { "CHANKOLO", 15 }, { "CHANKORO", 15 }, { "TYANKOLO", 15 }, { "TYANKORO", 15 }, { "SENJIN", 8 },
    { "SENZIN", 8 }, { "SENDIN", 8 }, { "TYON", 8 }, { "CHON", 8 }, { "TYONHA", 9 }, { "CHONHA", 8 },
    { "TINKASU", 15 }, { "CHINKASU", 15 }, { "TINGE", 15 }, { "CHINGE", 15 }, { "TINKO", 15 }, { "CHINKO", 15 },
    { "TINCO", 15 }, { "CHINCO", 15 }, { "CHINCHIN", 15 }, { "TINTIN", 15 }, { "TINBA", 8 }, { "CHINBA", 8 },
    { "TINPO", 15 }, { "CHINPO", 15 }, { "CHINPOKO", 15 }, { "CHINPOCO", 15 }, { "TINPOCO", 15 }, { "TINPOKO", 15 },
    { "TUNBO", 9 }, { "TSUNBO", 9 }, { "DOKATA", 9 }, { "DOKATIN", 9 }, { "DOKACHIN", 8 }, { "TOKUSYUBURAKU", 9 },
    { "DODIN", 9 }, { "DOZIN", 9 }, { "DOJIN", 9 }, { "DOMORI", 9 }, { "TORUKOJOH", 9 }, { "TORUKOJOU", 9 },
    { "TORUKOJO", 9 }, { "TORUKOBURO", 9 }, { "NAKADASI", 9 }, { "NAKADASHI", 9 }, { "NIGGER", 15 }, { "NIGRO", 9 },
    { "PAIPAN", 9 }, { "BAKA", 8 }, { "BAKATYON", 1 }, { "BAKACHON", 1 }, { "HAKUTI", 8 }, { "HAKUCHI", 8 },
    { "HANTOUJIN", 9 }, { "HANTOUZIN", 9 }, { "HANTOUDIN", 9 }, { "HANTOHJIN", 9 }, { "HANTOHZIN", 9 },
    { "HANTOHDIN", 9 }, { "HANTOJIN", 9 }, { "HANTOZIN", 9 }, { "HANTODIN", 9 }, { "PANPAN", 8 }, { "PANSUKE", 9 },
    { "BICCO", 9 }, { "BIKKO", 9 }, { "BITCH", 1 }, { "HININ", 12 }, { "FUCK", 1 }, { "HUZOKU", 8 }, { "FELLA", 9 },
    { "FELLATIO", 15 }, { "HUJINOYAMAI", 15 }, { "HUDINOYAMAI", 15 }, { "HUCINOYAMAI", 15 }, { "HUCHINOYAMAI", 15 },
    { "FUJINOYAMAI", 15 }, { "FUDINOYAMAI", 15 }, { "FUCINOYAMAI", 15 }, { "FUCHINOYAMAI", 15 }, { "BURAKU", 8 },
    { "PETTING", 9 }, { "BETTYO", 9 }, { "BECCHO", 9 }, { "POA", 12 }, { "HOUKEI", 9 }, { "BOKE", 8 },
    { "POKOTIN", 15 }, { "POKOCHIN", 15 }, { "POCOCHIN", 15 }, { "POCOTIN", 15 }, { "POKOPEN", 15 },
    { "POCOPEN", 15 }, { "BOKKI", 9 }, { "MARA", 8 }, { "MALA", 8 }, { "MANGE", 8 }, { "MANCO", 15 }, { "MANKO", 15 },
    { "MITUKUTI", 15 }, { "MITUKUCHI", 15 }, { "MITSUKUTI", 15 }, { "MITSUKUCHI", 15 }, { "MEKURA", 9 },
    { "MEKKATI", 9 }, { "MEKKACHI", 9 }, { "RAIBYOH", 9 }, { "RAIBYOU", 9 }, { "RAIBYO", 9 }, { "RUMPEN", 9 },
    { "RUNPEN", 9 }, { "ROSUKE", 9 }, { "LOSUKE", 9 }, { "LONPARI", 9 }, { "RAPE", 9 }, { "KOUMOUJIN", 9 },
    { "KOUMOUZIN", 9 }, { "KOUMOUDIN", 9 }, { "KOUMOHJIN", 9 }, { "KOUMOHZIN", 9 }, { "KOUMOHDIN", 9 },
    { "KOUMOJIN", 9 }, { "KOUMOZIN", 9 }, { "KOUMODIN", 9 }, { "BOBO", 8 }, { "KILL", 8 }, { "SHIT", 9 },
    { "KKK", 15 }, { "KKKK", 15 }, { "SUCK", 11 }, { "XXX", 15 }, { "DOYOUWANNAGETHIGH", 15 },
    { "GIVEMEYOURJOINT", 15 }, { "SHALLWESMOKE", 15 },
};

/**
 * Whether a name is one that the game uses itself: `NO NAME` for a player without a card, and `1P` to `4P`.
 *
 * Spaces at both ends do not count. Capitals do, so `no name` is allowed.
 * @param name  The name.
 * @return True when it is refused. Also for a name of nothing but spaces.
 * @callers TakenName()
 */
// FUNCTION: GC471 0x0063e050
bool IsTakenName(const char* name)
{
    const char* start = name;
    char textNo[64];
    for (int i = 0; i < (int)strlen(name); i++) {
        if (name[i] == ' ') {
            start++;
        } else {
            break;
        }
    }
    strcpy(textNo, start);
    for (int j = strlen(textNo) - 1; j >= 0; j--) {
        if (textNo[j] == ' ') {
            textNo[j] = 0;
        } else {
            break;
        }
    }
    if (textNo[0] == 0) {
        return true;
    } else if (CompareText("NO NAME", textNo) == 0) {
        return true;
    } else if (CompareText("1P", textNo) == 0) {
        return true;
    } else if (CompareText("2P", textNo) == 0) {
        return true;
    } else if (CompareText("3P", textNo) == 0) {
        return true;
    } else if (CompareText("4P", textNo) == 0) {
        return true;
    }
    return false;
}

/**
 * Finds a text in another. Knows letters of two bytes.
 * @param text  Text to search.
 * @param part  Text to find.
 * @return Its first place in `text`, or NULL.
 * @callers FindPart()
 */
// FUNCTION: GC471 0x00449780 ?FindPart@@YAPBDPBD0@Z
inline const char* FindPart(const char* text, const char* part)
{
    return (const char*)_mbsstr((const unsigned char*)text, (const unsigned char*)part);
}
/**
 * The same for a text that may be changed.
 * @param text  Text to search.
 * @param part  Text to find.
 * @return Its first place in `text`, or NULL.
 * @callers IsForbiddenName()
 */
// FUNCTION: GC471 0x004497a0 ?FindPart@@YAPADPADPBD@Z
inline char* FindPart(char* text, const char* part)
{
    return (char*)FindPart((const char*)text, part);
}

/**
 * Whether a name contains a forbidden word.
 *
 * Small letters count as capitals and the digits 1, 5, 6 and 0 as I, S, G and O. Spaces and marks are left out, so they
 * cannot hide a word.
 * @param name  The name, less than 64 letters.
 * @return True when it is refused.
 * @callers ForbiddenName()
 */
// FUNCTION: GC471 0x0063e210
bool IsForbiddenName(const char* name)
{
    char text[64];
    int length = 0;
    const char* at = name;
    while (*at) {
        char letter = *at;
        switch (letter) {
        case ' ': case '!': case '#': case '&': case '(': case ')': case '*': case '+': case ',': case '-': case '.':
        case '/': case ':': case '<': case '=': case '>': case '?': case '@': case '\\': case '_':
            break;
        default:
            switch (letter) {
            case '1':
                letter = 'I';
                break;
            case '5':
                letter = 'S';
                break;
            case '6':
                letter = 'G';
                break;
            case '0':
                letter = 'O';
                break;
            }
            text[length] = toupper(letter);
            length++;
        }
        at++;
    }
    text[length] = 0;
    for (int i = 0; i < 323; i++) {
        ForbiddenWord* word = &forbiddenWords[i];
        char* found = FindPart(text, word->text);
        if (found == NULL) {
            continue;
        }
        if (word->kind & WORD_ANYWHERE) {
            return true;
        }
        if ((word->kind & WORD_ALONE) && CompareText(text, word->text) == 0) {
            return true;
        }
        if ((word->kind & WORD_AT_START) && CompareText(text, found) == 0) {
            return true;
        }
        if (word->kind & WORD_AT_END) {
            int size = strlen(word->text);
            if (found + size >= text + length) {
                return true;
            }
        }
    }
    return false;
}

// ---- The scripts

/** Whether the countdown ran out, see start.cpp. */
int HasTimedOut(CSeq_Base* script);                    // start.cpp
/** Whether the card could not be stored, see start.cpp. */
int NameEntryFailed(CSeq_Base* script);

/**
 * Script command that fills a text of the movie with what a function gives.
 * @param call   Function that gives the text.
 * @param field  Path of the text in the movie.
 * @return The command, a SEQ_TEXT_CALL.
 */
inline SeqCommand SeqTextFrom(SeqText call, const char* field) { return SeqMake(SEQ_TEXT_CALL, (void*)call, 0, 0, 0.0f, field); }

/**
 * The question whether the name is right. Runs as a part of `nameEntryScript`.
 *
 * "Yes" is the upper answer, "No" the lower one and the first choice. After each move of the choice the question rests
 * for 15 frames, and so does the countdown.
 */
// GLOBAL: GC471 0x00811da0
static SeqCommand askNameScript[] = {
    SeqBegin(),
    SeqDo(ForgetAnswer),
    SeqDo(HelpQuestion),
    SeqAt(":Start"),
    SeqWait(AskName),
    SeqIf(HasTimedOut, ":SelectDecide"),
    SeqIf(HasAnswered, ":SelectDecide"),
    SeqIf(SaidYes, ":SelectYes"),
    SeqPlayAt("jf_card_no", "/imc_name/imc_card_name_yn"),
    SeqFrames(15),
    SeqGoTo(":Start"),
    SeqAt(":SelectYes"),
    SeqPlayAt("jf_card_yes", "/imc_name/imc_card_name_yn"),
    SeqFrames(15),
    SeqGoTo(":Start"),
    SeqAt(":SelectDecide"),
    SeqDo(HideHelp),
    SeqReturn(),
    SeqFinish(),
};

// GLOBAL: GC471 0x00812428
SeqCommand nameEntryScript[] = {
    SeqBegin(),
    SeqPlay("jf_card_03_start"),
    SeqDo(BeginEntry),
    SeqWaitLabel("tg_card_03_start"),
    SeqDo(PlayWindow),
    SeqAt(":Start"),
    SeqDo(HelpBoard),
    SeqWait(EnterName),
    SeqIf(HasTimedOut, ":Timeout"),
    SeqIf(NoName, ":Error_NoName"),
    SeqIf(TakenName, ":Error_RegisteredName"),
    SeqIf(ForbiddenName, ":Error_IlligalName"),
    SeqPlay("jf_name_ok"),
    SeqWaitLabel("tg_name_ok"),
    SeqPlay("jf_name_ok_off"),
    SeqDo(HideHelp),
    SeqDo(PlayWindow),
    SeqTextFrom(EnteredName, "/imc_name/imc_name_text/txt_name"),
    SeqPlayAt("jf_card_no", "/imc_name/imc_card_name_yn"),
    SeqPlay("jf_name_w_start"),
    SeqWaitLabel("tg_name_w_start"),
    SeqSub(askNameScript),
    SeqIf(HasTimedOut, ":Timeout"),
    SeqIf(SaidYes, ":Save"),
    SeqPlayAt("jf_yn_decision", "imc_name/imc_card_name_yn/imc_yn_light"),
    SeqWaitLabel("tg_yn_decision"),
    SeqPlay("jf_name_w_end"),
    SeqWaitLabel("tg_name_w_end"),
    SeqPlay("jf_name"),
    SeqPlay("jf_name_ok_on"),
    SeqDelay(0.032f),
    SeqGoTo(":Start"),
    SeqAt(":Error_NoName"),
    SeqPlay("jf_name_error_2"),
    SeqWaitLabel("tg_name_error_2"),
    SeqGoTo(":Start"),
    SeqAt(":Error_RegisteredName"),
    SeqPlay("jf_name_error_3"),
    SeqWaitLabel("tg_name_error_3"),
    SeqDo(ClearName),
    SeqGoTo(":Start"),
    SeqAt(":Error_IlligalName"),
    SeqPlay("jf_name_error_1"),
    SeqWaitLabel("tg_name_error_1"),
    SeqDo(ClearName),
    SeqGoTo(":Start"),
    SeqAt(":Save"),
    SeqIf(TakesOver, ":Save_TakeOver"),
    SeqPlayAt("jf_yn_decision", "imc_name/imc_card_name_yn/imc_yn_light"),
    SeqWaitLabel("tg_yn_decision"),
    SeqPlay("jf_nd_save"),
    SeqWaitLabel("tg_nd_save"),
    SeqDo(SendInsert),
    SeqIf(NameEntryFailed, ":SaveError"),
    SeqWait(WaitInsert),
    SeqIf(NameEntryFailed, ":SaveError"),
    SeqDo(PlayStored),
    SeqPlay("jf_nd_ok"),
    SeqWaitLabel("tg_nd_ok"),
    SeqDelay(3.0f),
    SeqPlay("jf_nd_end"),
    SeqWaitLabel("tg_nd_end"),
    SeqGoTo(":End"),
    SeqAt(":SaveError"),
    SeqDo(PlayError),
    SeqPlay("jf_nd_ng"),
    SeqWaitLabel("tg_nd_ng"),
    SeqDelay(3.0f),
    SeqPlay("jf_nd_end"),
    SeqWaitLabel("tg_nd_end"),
    SeqGoTo(":End"),
    SeqAt(":Timeout"),
    SeqIf(TakesOver, ":Timeout_TakeOver"),
    SeqDo(PlayCancel),
    SeqDo(EndEntry),
    SeqPlay("jf_nd_ng"),
    SeqWaitLabel("tg_nd_ng"),
    SeqDelay(3.0f),
    SeqPlay("jf_nd_end"),
    SeqWaitLabel("tg_nd_end"),
    SeqGoTo(":End"),
    SeqAt(":Save_TakeOver"),
    SeqPlayAt("jf_yn_decision", "imc_name/imc_card_name_yn/imc_yn_light"),
    SeqWaitLabel("tg_yn_decision"),
    SeqPlay("jf_nd_save"),
    SeqWaitLabel("tg_nd_save"),
    SeqDo(SendReissue),
    SeqIf(NameEntryFailed, ":SaveError_TakeOver"),
    SeqWait(WaitReissue),
    SeqIf(NameEntryFailed, ":SaveError_TakeOver"),
    SeqDo(PlayStored),
    SeqPlay("jf_nd_ok2"),
    SeqWaitLabel("tg_nd_ok2"),
    SeqDelay(3.0f),
    SeqPlay("jf_nd_end"),
    SeqWaitLabel("tg_nd_end"),
    SeqGoTo(":End"),
    SeqAt(":SaveError_TakeOver"),
    SeqDo(PlayError),
    SeqPlay("jf_nd_ng2"),
    SeqWaitLabel("tg_nd_ng2"),
    SeqDelay(3.0f),
    SeqPlay("jf_nd_end"),
    SeqWaitLabel("tg_nd_end"),
    SeqGoTo(":End"),
    SeqAt(":Timeout_TakeOver"),
    SeqDo(PlayCancel),
    SeqDo(EndEntry),
    SeqPlay("jf_nd_ng2"),
    SeqWaitLabel("tg_nd_ng2"),
    SeqDelay(3.0f),
    SeqPlay("jf_nd_end"),
    SeqWaitLabel("tg_nd_end"),
    SeqGoTo(":End"),
    SeqAt(":End"),
    SeqDo(HideHelp),
    SeqDo(DropHands),
    SeqFinish(),
};
