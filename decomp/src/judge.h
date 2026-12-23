/**
 * @file
 * Judging: which press belongs to which note, how good it was, and whether the hit audio is heard.
 *
 * The @ref guide_judging "judging guide" explains how the parts work together. Class and member names are working
 * names, because these classes have no RTTI. Sizes and `+offsets` are the original 32-bit layout.
 *
 * Words used here:
 * - **Judging time**: milliseconds since the song's first frame, plus the input correction (Judge::offset). Every
 *   time in this file is judging time unless it says otherwise.
 * - **Lane**: one of the chart's note lists. Lane 1 holds the second note of a pair.
 * - **Side**: a booster, 0 left and 1 right.
 * - **Controller**: a player's half in two-player input. Numbered the other way round: 0 is the right booster.
 * - **Child**: one hit of a spin (#MARK_MERRY). Every other note has only child 0.
 */
#pragma once
#include "game.h"
#include "stage.h"
#include <deque>
#include <vector>

/**
 * @def UNSET(value)
 * A starting value for a local variable that the original leaves unset.
 *
 * The matching build adds nothing and so keeps the original's code. Other builds use `value`, which behaves the
 * same. See "Values the original leaves unset" in `decomp/FINDINGS.md`.
 * @param value  Value for other builds than the matching one.
 */
#if defined(_MSC_VER) && _MSC_VER < 1600
#define UNSET(value)
#else
#define UNSET(value) = value
#endif

/**
 * Which boosters are meant.
 *
 * SplitSide() and the cabinet's lamps also take 2 for both boosters. Nothing in the decompiled judge produces it.
 */
enum Side {
    SIDE_NONE = -1,                ///< No booster.
    SIDE_LEFT = 0,                 ///< Left booster.
    SIDE_RIGHT = 1,                ///< Right booster.
    SIDE_BOTH = 3                  ///< Both boosters together.
};

/**
 * Grades of a note, and what the avatar shows as feedback.
 *
 * Judge::feedback can also be 5, which has no name here: in two-player input, both boosters were GREAT.
 */
enum Result {
    RESULT_MISS = 0,               ///< Missed. Also the grade of a note that is still open, so ask IsDone() first.
    RESULT_GOOD = 1,               ///< Inside the window. Also what a shield makes of a MISS.
    RESULT_COOL = 2,               ///< Inside the middle part of the window.
    RESULT_GREAT = 3,              ///< Inside the innermost part of the window.
    RESULT_TICK = 4                ///< Feedback only: a tick of a sustained note, or a free tap.
};

/** The notes of one lane, in chart order. */
typedef std::vector<Note> NoteList;
/** The notes of a chart, by lane. */
typedef std::vector<NoteList> LaneList;

/**
 * One booster's part in a note. 0x28 bytes.
 *
 * Every note has two, even when one booster is enough. The unused one is missed when the note is settled.
 */
struct Hold {
    int finish;                    ///< +00 When this part was settled, in ms. -1 while it is open.
    int grade;                     ///< +04 #RESULT_MISS to #RESULT_GREAT. Valid once #finish is set.
    int start;                     ///< +08 When the booster began the note, in ms. -1 before that, -2 when
                                   ///< Judge::ExpireChord() gave up waiting for it.
    int last;                      ///< +0C Last input that counted, in ms. -1 before the first. Holds never move it
                                   ///< on from #start. For a beat note the left booster's value is the clock of both.
    std::vector<int> work;         ///< +10 Two numbers, of which only the first is used. Hold and slide hold: frames
                                   ///< the booster may still be off. Scratch: last direction, 10 up, 11 down,
                                   ///< 12 left, 13 right.

    /** Makes an open part, see Clear(). */
    Hold();
    /** Opens the part again: no press, no grade, both #work numbers 0. Called by the constructor. */
    void Clear();
    /** Whether the part is settled, with a grade or a MISS. */
    // EXTERN: GC471 0x0043c860
    bool IsDone();
    /**
     * Settles the part as a MISS.
     *
     * Leaves #start alone, so a press that came too early stays visible as a failed start.
     * @param time  When, in ms. Judge::Resolve() can pass -1, which leaves the part open.
     * @callers Judge::ExpireChord(), Judge::IsTooLate(), Judge::Resolve(), Judge::AutoTap(), Judge::Settle(),
     *          Judge::Update(), Judge::PressTap() and the other functions that read a booster
     */
    // EXTERN: GC471 0x0043c820
    void Miss(int time);
    /**
     * Notes that the booster began the note. Sets #start and #last, and gives no grade.
     * @param time  When, in ms.
     * @callers Judge::AutoSustain(), Judge::AutoTap(), Judge::PressTap() and the other functions that read a booster
     */
    // EXTERN: GC471 0x0043c840
    void Press(int time);
};

/**
 * What has happened to one note, or to one child of a spin. 0x38 bytes.
 *
 * Judge::Setup() makes one for every note and child. Judge::StateAt() finds it again.
 */
struct MarkState {
    int finish;                    ///< +00 When the note was settled, in ms. -1 while it is open.
    int grade;                     ///< +04 Grade of the whole note, made from #sides. 0 while it is open.
    bool placed;                   ///< +08 Judge::PlaceEffect() has set #position.
    float position[3];             ///< +0C Direction in which the hit mark is thrown off, x y z with length 1. All 0
                                   ///< when it stays in place.
    std::vector<Hold> sides;       ///< +18 The boosters' parts: 0 left, 1 right.
    bool chained;                  ///< +30 Two-player input only: another lane had a target too, so
                                   ///< the boosters are not judged apart.
    bool saved;                    ///< +31 A shield turned this MISS into a GOOD.
    bool spent;                    ///< +32 This MISS has been taken off Judge::breaks.
    bool resolved;                 ///< +33 At least one booster missed the note or was not used. Set by
                                   ///< Judge::Resolve(), which a missed dual note does not reach.
    int firstHit;                  ///< +34 When the first booster hit the note, in ms. -1 without a hit, and always
                                   ///< in automatic play.

    /** Makes an open state, see Clear(). */
    // EXTERN: GC471 0x0043c880
    MarkState();
    /** Same as Clear(). Judge::Setup() calls both, after the constructor has already done it. */
    // EXTERN: GC471 0x0043c8e0
    void Init();
    /**
     * Opens the note again and forgets everything about it.
     * @callers Init(), Judge::Setup()
     * @quirk Leaves #resolved unset. Only the matching build does that, other builds set it to false.
     */
    // EXTERN: GC471 0x0043c900
    void Clear();
    /** Whether the note is settled, with a grade or a MISS. */
    // EXTERN: GC471 0x0043c860
    bool IsDone();
    /**
     * Settles the note as a MISS. The boosters' parts are not touched.
     * @param time  When, in ms. -1 leaves the note open.
     * @callers Judge::Resolve()
     */
    // EXTERN: GC471 0x0043c820
    void Miss(int time);
    /** Whether a shield saved the note. */
    // EXTERN: GC471 0x0043c980
    bool IsSaved();
    /** Whether the note's MISS has been counted for the item BREAK. */
    // EXTERN: GC471 0x0043c9a0
    bool IsSpent();
    /** Whether at least one booster missed the note or was not used, see #resolved. */
    // EXTERN: GC471 0x0043c9c0
    bool IsResolved();
    /** Whether a booster has hit the note, even if the note is still open. */
    // EXTERN: GC471 0x0043c9e0
    bool HasHit();
    /** Sets #chained. Called by Judge::Update(). */
    // EXTERN: GC471 0x0043ca00
    void SetChained();
    /** Sets #saved. Called by Judge::Settle(). */
    // EXTERN: GC471 0x0043ca20
    void SetSaved();
    /** Sets #spent. Called by Judge::Settle() and Judge::Update(). */
    // EXTERN: GC471 0x0043ca40
    void SetSpent();
    /** Sets #resolved. Called by Judge::Resolve(). */
    // EXTERN: GC471 0x0043ca60
    void SetResolved();
    /**
     * Notes a booster's hit. Keeps the earliest of all calls.
     * @param time  When the booster's part was settled, in ms.
     * @callers Judge::Settle()
     */
    // EXTERN: GC471 0x0043ca80
    void SetFirstHit(int time);
};

class Judge;
class ScoreState;
/**
 * The running song, as judging and scoring see it.
 *
 * This is the same object as CTuneGameManager, reduced to what these two need. It has no data of its own here.
 */
struct StageSet {
    /**
     * A player's judge.
     * @param player  Player number, from 0.
     * @return The judge, or NULL when there is no such player.
     * @callers All functions of ScoreState that need the notes, CTuneGameManager::Run(),
     *          CTuneGameManager::UpdateFeedback(), the drawing functions, CabinetLights::ShowNotes()
     */
    // EXTERN: GC471 0x00412250
    Judge* Find(unsigned player);
    /**
     * A player's score.
     * @param player  Player number, from 0.
     * @return The score, or NULL when there is no such player.
     * @callers CTuneGameManager::Run(), CTuneGameManager::UpdateFeedback(), the drawing functions,
     *          SignSet::DrawPanel()
     */
    // EXTERN: GC471 0x004380e0
    ScoreState* Score(unsigned player);
    /** The loaded chart. */
    // EXTERN: GC471 0x00412230
    StageData* Current();
    /** The camera of the current frame. */
    // EXTERN: GC471 0x0043b860
    ViewPoint& View();
    /** The avatar's place on the path one frame earlier. */
    // EXTERN: GC471 0x0044e8f0
    Vec3& Before();
    /** The avatar's place on the path now. */
    // EXTERN: GC471 0x0043ccd0
    Vec3& Here();
};

/** The running song. The same object as Tune(). */
// EXTERN: GC471 0x00401340
StageSet* Stages();
/** The chosen difficulty: 0 Simple, 1 Normal, 2 Hard, 3 Extra. Only the scoring asks. */
// EXTERN: GC471 0x005ce4c0
int Difficulty();
/**
 * Whether a note is a tap whose target comes flying to the path.
 *
 * True for a #MARK_TAP with Note::bright whose target does not start on the path. The control hints count these
 * apart from other taps.
 * @param note  Note to look at.
 * @return True for such a tap.
 * @callers Judge::CountHit(), CTuneGameManager::DrawHud()
 */
// EXTERN: GC471 0x005e8b00
bool IsBrightTap(const Note* note);

// notes.cpp
/**
 * The stick direction nearest to an angle.
 * @param angle  Degrees clockwise, 0 is up. Any size, also negative.
 * @return Digit of the number pad: 8 up, 9 up right, 6 right and so on. 5 only for an angle that is not a number.
 * @callers Judge::MarkDirection(), Judge::IsFlicked()
 */
int DirectionFromAngle(float angle);
/**
 * Whether a note is an AD-LIB, a hidden note that costs nothing when it is missed.
 * @param note  Note to look at.
 * @return True for both kinds of AD-LIB, see Note::adlib.
 * @callers Judging, scoring and drawing, in many places
 */
bool IsAdlib(const Note* note);
/**
 * Whether a note needs both boosters: #MARK_CRITICAL or #MARK_DUAL_HOLD.
 * @param note      Note to look at.
 * @param original  True asks about Note::originalKind, the kind before items changed it and before two taps at one
 *                  time were joined into a CRITICAL.
 * @return True when both boosters are needed.
 * @callers Judge::AutoSustain(), Judge::AutoTap(), Judge::Settle(), Judge::GateShot(), ScoreState::Advance(),
 *          CTuneGameManager::UpdateFeedback(), CTuneGameManager::DrawNotes()
 */
bool IsDual(const Note* note, bool original);
/**
 * Whether a kind of note lasts: hold, scratch, beat, slide hold or dual hold.
 * @param kind  A #MarkKind.
 * @return True for a sustained kind.
 * @callers IsLong()
 */
bool IsLongKind(int kind);
/**
 * Whether a note lasts, see IsLongKind().
 * @param note      Note to look at.
 * @param original  True asks about Note::originalKind, as in IsDual().
 * @return True for a sustained note.
 * @callers Judge::Settle(), Judge::UpdateShot(), Judge::FindTargets(), ScoreState::Advance(),
 *          ScoreState::PointValue(), ScoreState::Setup(), StageData::Prepare(), CTuneGameManager::DrawNotes()
 */
bool IsLong(const Note* note, bool original);
/**
 * Whether a note is a spin, #MARK_MERRY, whose children are hit one after the other.
 * @param note      Note to look at.
 * @param original  True asks about Note::originalKind, as in IsDual().
 * @return True for a spin.
 * @callers MerryOffset(), Judge::Setup(), Judge::Update(), Judge::FindTargets(), Judge::GateShot(),
 *          ScoreState::Advance(), ScoreState::PointValue(), ScoreState::Setup()
 */
bool IsMerry(const Note* note, bool original);
/**
 * Whether a note has been taken out of play.
 *
 * StageData::Prepare() empties the second of two taps that it joins into a CRITICAL, and the second note of a pair
 * under the item ONE HAND.
 * @param note      Note to look at.
 * @param original  True asks about Note::originalKind, as in IsDual().
 * @return True for #MARK_NONE.
 * @callers Judge::PreviousNote(), Judge::NextNote(), Judge::FindTargets(), ScoreState::Advance(),
 *          ScoreState::PointValue(), StageData::Prepare(), CTuneGameManager::DrawNotes()
 */
bool IsNone(const Note* note, bool original);
/**
 * The chart's flag Note::flag30.
 * @param note  Note to look at.
 * @return The flag.
 * @callers Judge::NoteFlags()
 * @unsure What the flag means. It only reaches Judge::hitFlag30, which nothing in the decompiled source reads.
 */
bool HasFlag30(const Note* note);
/**
 * How much later than its note a child of a spin comes.
 * @param note   The spin.
 * @param child  Number of the child, from 0.
 * @return Milliseconds, from Note::spacing and the tempo at the note's start. 0 for child 0, for other kinds of
 *         note and without a chart.
 * @callers Judge::Update(), Judge::FindTargets(), Judge::SettleMark(), Judge::UpdateMerry(), Judge::GateShot(),
 *          ScoreState::Advance(), ScoreState::Setup(), CTuneGameManager::DrawNotes()
 */
float MerryOffset(const Note* note, unsigned child);
/**
 * The boosters a button number stands for.
 * @param button      A #BoosterButton: 0 to 4 left, 5 to 9 right, 10 to 19 both.
 * @param[out] sides  Emptied, then filled. Stays empty for other numbers.
 * @callers Judge::PressTap(), Judge::UpdateFreeTap(), Judge::UpdateBeat(), Judge::UpdateScratch(),
 *          Judge::UpdateHold()
 */
void ButtonSides(int button, std::vector<Side>& sides);
/**
 * Lists the single boosters of a #Side.
 * @param side        0 or 1 gives that booster, 2 and #SIDE_BOTH give both.
 * @param[out] sides  Emptied, then filled. Stays empty for #SIDE_NONE.
 * @callers Judge::IsBusy()
 */
void SplitSide(Side side, std::vector<Side>& sides);
/**
 * The next direction around the stick, against the clock.
 * @param direction  Digit of the number pad.
 * @return The neighbor in the order 1 2 3 6 9 8 7 4, or 5 for the middle and for other numbers.
 * @callers Judge::IsFlicked(), CBooster::Update()
 */
int NextDirection(int direction);
/**
 * The previous direction around the stick, with the clock. The opposite of NextDirection().
 * @param direction  Digit of the number pad.
 * @return The neighbor, or 5 for the middle and for other numbers.
 * @callers Judge::IsFlicked(), CBooster::Update()
 */
int PreviousDirection(int direction);

/**
 * Judges one player's presses against the notes of the song. 0x1BC bytes.
 *
 * CTuneGameManager::LoadStage() makes one per player and calls Setup(). CTuneGameManager::UpdateFeedback() then
 * calls Update() 60 times per second of song, only for the player of this machine. The judges of linked players
 * never run: CTuneGameManager::Run() fills in their feedback from the network.
 *
 * ScoreState asks this class what happened and turns it into points. The drawing code asks what to show.
 *
 * The public functions that take `lane`, `index` and `child` accept any numbers. Without such a note they return the
 * value given below and do no harm.
 */
class Judge {
public:
    /**
     * Makes a judge that is not ready yet. Setup() must follow.
     *
     * @param player       Player number, from 0. Options()->localPlayer is the player of this machine.
     * @param controllers  1 when both boosters belong together, 2 to judge them apart. Brought into 1 to 2.
     * @effects Reads settings into variables shared by all judges: the debug display (only for the player of this
     *          machine), whether a wrong flick is a MISS, and the two free tap settings.
     * @callers CTuneGameManager::LoadStage(), always with 1 for `controllers`
     * @quirk The game kind 2 (Options()->controllers) forces two controllers. No code of the game sets that kind:
     *        the only values written to it are 0, 1, 3, 4, 5 and 6. So two-player input is complete but unreachable.
     * @quirk Leaves the frame number, the feedback and the free tap flags unset until Setup() or Update().
     */
    Judge(int player, unsigned controllers);
    /** Frees every MarkState. */
    ~Judge();
    /**
     * Copies the notes, opens all of them and applies the item in play.
     *
     * | Item | Effect |
     * |---|---|
     * | 1 SAFE, 11 SUPER SAFE | #shields is 10 or 20 |
     * | 3 MUSIC PLAYER | #fullShot |
     * | 9 JUST, 13 IMPOSSIBLE | #strict |
     * | 18 PERFECT PLAYER | #fullShotToo |
     * | 20 BREAK | #breaks is 10 |
     *
     * Does nothing without `input`.
     * @param notes   First note of each lane. Copied, so later changes to the chart are not seen.
     * @param counts  Number of notes in each lane. As many entries as `notes`.
     * @param input   Where Update() reads the boosters. Kept, not owned.
     * @effects Frees the states of an earlier song and makes new ones. Sets #ready.
     * @callers CTuneGameManager::LoadStage()
     */
    void Setup(std::vector<Note*> notes, std::vector<int> counts, InputSet* input);
    /**
     * Judges one frame, 1/60 second. Nothing happens before Setup().
     *
     * 1. Clears what is only true for one frame, and adds the input correction to the time. Stops here while the
     *    result is below 0.
     * 2. Lets each booster try its targets, see FindTargets(). The left one starts with the earliest, the right one
     *    with the last. The first note that takes the input ends the booster's turn.
     * 3. Settles the notes whose boosters are done or too late, see SettleMark().
     * 4. Slides of two lanes at the same time stand or fall together, slide holds too: one MISS makes both a MISS,
     *    and a finished one is opened again until the other is finished.
     * 5. Reports the finished notes: SetFeedback(), PlaceEffect(), CountHit().
     * 6. Looks for free taps if only AD-LIBs are open, see UpdateFreeTap().
     * 7. Opens or closes each lane's hit audio, see GateShot().
     *
     * @param now    Song time in ms. The caller passes `frame * 1000 / 60`, cut to a whole number.
     * @param frame  Frame number, for asking #input.
     * @effects Uses rand() for every finished note.
     * @callers CTuneGameManager::UpdateFeedback()
     * @quirk A window that ends uses up the press of that same frame. It does not reach the next note.
     * @quirk #hitChild is not updated for a spin. So LastHit() names child 0 whichever child was settled, and has no
     *        answer at all if the lane has had no other note yet.
     * @quirk The original can draw a debug display at the end. It is off by default and left out here, which is why
     *        this function has the status `equivalent`.
     */
    void Update(int now, int frame);

    /**
     * Which child of a spin a lane is busy with.
     * @param lane  Lane number.
     * @return Number of the child, 0 for other notes. 0 without such a lane, -1 before the lane's first note.
     * @callers CabinetLights::ShowNotes()
     */
    int ChildOf(unsigned lane);
    /**
     * Which note a lane is busy with.
     *
     * The answer stays after the note is over. Only KindOf() tells whether the lane is busy.
     * @param lane  Lane number.
     * @return Index of the note. 0 without such a lane, -1 before the lane's first note.
     * @callers CabinetLights::ShowNotes()
     */
    int IndexOf(unsigned lane);
    /**
     * Which boosters are committed to a lane.
     * @param lane  Lane number.
     * @return A #Side. #SIDE_NONE when the lane is idle or does not exist.
     * @callers CabinetLights::ShowNotes()
     */
    int SidesOf(unsigned lane);
    /**
     * What kind of note a lane is busy with.
     * @param lane  Lane number.
     * @return A #MarkKind. #MARK_NONE when the lane is idle or does not exist.
     * @callers CabinetLights::ShowNotes()
     */
    int KindOf(unsigned lane);
    /**
     * When the feedback shown at the avatar began.
     * @param shifted  True adds the input correction, see the quirk of StartTime(). Every caller passes false.
     * @return Milliseconds, or -1 before Setup(). Also -1 while there has been no feedback.
     * @callers CTuneGameManager::DrawFeedback(), CTuneGameManager::Run()
     */
    int FeedbackTime(bool shifted);
    /**
     * The first note of a lane that is not settled.
     * @param lane  Lane number.
     * @return Index of the note, as of the last Update(). Stays at the last note once all are settled, so ask
     *         IsDone() too. 0 without such a lane.
     * @callers CTuneGameManager::DrawHud(), for the control hints
     */
    int CurrentIndex(unsigned lane);
    /**
     * The note of a lane that was settled last.
     *
     * Despite the name it can be a MISS. Callers ask GradeOf() as well.
     * @param lane        Lane number.
     * @param[out] index  Index of the note, -1 when there is none.
     * @param[out] child  Its child, -1 when there is none. For a spin see the quirk of Update().
     * @return True when there is one. False without such a lane, and then both numbers are left alone.
     * @callers CTuneGameManager::DrawHud(), CTuneGameManager::DrawNotes()
     */
    bool LastHit(unsigned lane, int* index, int* child);
    /**
     * The direction a slide asks for.
     *
     * From Note::angle, without the items MIRROR and REVERSE.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @return Digit of the number pad. 5 without such a note.
     * @callers CabinetLights::ShowArrow()
     */
    int MarkDirection(unsigned lane, unsigned index);

    /**
     * When the first booster hit a note.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param child  Child of a spin, else 0.
     * @return Milliseconds, or -1 without a hit.
     * @callers CTuneGameManager::UpdateFeedback(), CTuneGameManager::DrawNotes(), both only for two-player input
     */
    int FirstHit(unsigned lane, unsigned index, unsigned child);
    /**
     * Whether a booster has hit a note, even if the note is still open.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param child  Child of a spin, else 0.
     * @return False also without such a note, and always in automatic play.
     * @callers CTuneGameManager::UpdateFeedback(), CTuneGameManager::DrawNotes(), both only for two-player input
     */
    bool HasHit(unsigned lane, unsigned index, unsigned child);
    /**
     * Whether at least one booster missed a note or was not used, see MarkState::resolved.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param child  Child of a spin, else 0.
     * @return False also without such a note.
     * @callers CTuneGameManager::ShowPairResult()
     */
    bool IsResolved(unsigned lane, unsigned index, unsigned child);
    /**
     * Whether a shield turned a note's MISS into a GOOD.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param child  Child of a spin, else 0.
     * @return False also without such a note.
     * @callers ScoreState::AddResult(), CTuneGameManager::ShowResult()
     */
    bool IsSaved(unsigned lane, unsigned index, unsigned child);
    /**
     * Whether two-player input treats a note as one for both, see MarkState::chained.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param child  Child of a spin, else 0.
     * @return False also without such a note, and always with one controller.
     * @callers ScoreState::Advance(), ScoreState::CompareParts(), CTuneGameManager::ShowPairResult()
     */
    bool IsChained(unsigned lane, unsigned index, unsigned child);
    /**
     * When a note was begun.
     *
     * Boosters that failed do not count. With two boosters the earlier press is taken.
     * @param lane        Lane number.
     * @param index       Index of the note.
     * @param child       Child of a spin, else 0.
     * @param shifted     True adds the input correction.
     * @param controller  0 or 1 for one controller, -1 for both boosters.
     * @return Milliseconds, or -1 when nobody has begun it.
     * @callers ScoreState::Advance(), UpdateShot(), CTuneGameManager::UpdateFeedback(),
     *          CTuneGameManager::DrawNotes(), CabinetLights::ShowNotes()
     * @quirk The stored time already contains the correction, because Update() adds it before judging. So `shifted`
     *        adds it a second time. Only CTuneGameManager::DrawNotes() asks for it, for an animation.
     * @unsure Whether adding it, not taking it off, is a mistake of the original. The correction is 0 in the installed
     *         `system.cfg`, so nothing shows it. The `system.cfg` of another copy of 4.71 says -32.
     */
    int StartTime(unsigned lane, unsigned index, unsigned child, bool shifted, int controller);
    /**
     * Whether a note was begun, even if that failed later.
     * @param lane        Lane number.
     * @param index       Index of the note.
     * @param child       Child of a spin, else 0.
     * @param all         True asks for both boosters, false for either. Ignored for a single controller.
     * @param controller  0 or 1 for one controller, -1 for both boosters.
     * @return False also without such a note.
     * @callers ScoreState::Advance(), UpdateShot(), CTuneGameManager::UpdateFeedback(),
     *          CTuneGameManager::DrawNotes()
     */
    bool IsStarted(unsigned lane, unsigned index, unsigned child, bool all, int controller);
    /**
     * When a note was settled.
     * @param lane        Lane number.
     * @param index       Index of the note.
     * @param child       Child of a spin, else 0.
     * @param shifted     True adds the input correction, see the quirk of StartTime(). Every caller passes false.
     * @param controller  0 or 1 for one controller, -1 for the whole note.
     * @return Milliseconds, -1 while the note is open. 0, not -1, without such a note.
     * @callers ScoreState::Advance(), CTuneGameManager::UpdateFeedback(), CTuneGameManager::ShowPairResult(),
     *          CTuneGameManager::DrawHud(), CTuneGameManager::DrawNotes()
     */
    int FinishTime(unsigned lane, unsigned index, unsigned child, bool shifted, int controller);
    /**
     * The grade of a note.
     * @param lane        Lane number.
     * @param index       Index of the note.
     * @param child       Child of a spin, else 0.
     * @param controller  0 or 1 for one controller, -1 for the whole note.
     * @return #RESULT_MISS to #RESULT_GREAT. An open note gives #RESULT_MISS too, so ask IsDone() as well.
     * @callers ScoreState::Advance(), ScoreState::CompareParts(), CTuneGameManager::UpdateFeedback(),
     *          CTuneGameManager::ShowPairResult(), CTuneGameManager::DrawHud(), CTuneGameManager::DrawNotes(),
     *          CabinetLights::ShowNotes()
     */
    int GradeOf(unsigned lane, unsigned index, unsigned child, int controller);
    /**
     * Whether a note is settled, with a grade or a MISS.
     * @param lane        Lane number.
     * @param index       Index of the note.
     * @param child       Child of a spin, else 0.
     * @param controller  0 or 1 for one controller, -1 for the whole note.
     * @return False also without such a note.
     * @callers ScoreState::Advance(), ScoreState::CompareParts(), CTuneGameManager::UpdateFeedback(),
     *          CTuneGameManager::ShowPairResult(), CTuneGameManager::DrawHud(), CTuneGameManager::DrawNotes(),
     *          CabinetLights::ShowNotes()
     */
    bool IsDone(unsigned lane, unsigned index, unsigned child, int controller);
    /**
     * The direction in which a note's hit mark is thrown off, see PlaceEffect().
     * @param lane        Lane number.
     * @param index       Index of the note.
     * @param child       Child of a spin, else 0.
     * @param[out] place  A direction of length 1. All 0 when the mark stays in place, and without such a note.
     * @return True when the note exists.
     * @callers CTuneGameManager::DrawNotes(), which ignores the answer
     */
    bool EffectPlace(unsigned lane, unsigned index, unsigned child, Vec3& place);
    /**
     * Sets what the avatar shows.
     * @param result  A #Result, or 5 when both controllers were GREAT.
     * @param time    When it began, in ms. -1 for never.
     * @param adlib   True when it comes from an AD-LIB. Then a MISS does not hold back free taps.
     * @effects Turns the picture by a random angle, from rand().
     * @callers Update(), UpdateFreeTap(), ScoreState::Advance() for ticks, CTuneGameManager::Run() for linked players
     */
    void SetFeedback(int result, int time, bool adlib);

    /**
     * What has happened to a note.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param child  Child of a spin, else 0.
     * @return The state, owned by the judge, or NULL without such a note or child.
     * @callers Nearly every function of this class
     */
    // EXTERN: GC471 0x0043cb90
    MarkState* StateAt(unsigned lane, unsigned index, unsigned child);
    /**
     * A note of the judge's own copy.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @return The note, owned by the judge, or NULL without such a note.
     * @callers The functions of this class that judge a note
     */
    // EXTERN: GC471 0x0043cc50
    Note* NoteAt(unsigned lane, unsigned index);
    /** Whether Setup() has run. */
    // EXTERN: GC471 0x0043cab0
    bool IsReady();
    /** Whether the game plays by itself, in the demo and in parts of the tutorial. */
    // EXTERN: GC471 0x0043cad0
    bool IsAuto();
    /** Whether automatic play also hits AD-LIBs. Nothing in the program turns this on. */
    // EXTERN: GC471 0x0043caf0
    bool AutoAdlib();
    /** Whether automatic play gives the next tap only COOL. Nothing in the program turns this on. */
    // EXTERN: GC471 0x0043cb30
    bool AutoCool();
    /** Clears #autoCool. Called by AutoTap() after that tap. */
    // EXTERN: GC471 0x0043cb10
    void ClearAutoCool();
    /** Whether automatic play misses the next tap. Nothing in the program turns this on. */
    // EXTERN: GC471 0x0042a2e0
    bool AutoMiss();
    /** Clears #autoMiss. Called by AutoTap() after that tap. */
    // EXTERN: GC471 0x0043cb50
    void ClearAutoMiss();
    /** Starts automatic play. Called by CTuneGameManager::LoadStage() for the demo and by the tutorial. */
    // EXTERN: GC471 0x00437de0
    void SetAuto();
    /** Ends automatic play. Called by CTuneGameManager::UpdateTutorial(). */
    // EXTERN: GC471 0x0043bd60
    void ClearAuto();
    /**
     * How many free taps a booster has made in this song.
     * @param side  0 left, 1 right.
     * @return The count, also of taps that stayed silent, see UpdateFreeTap(). 0 for other sides.
     * @callers CTuneGameManager::Run(), for the result
     */
    // EXTERN: GC471 0x00437e60
    int FreeTaps(int side);
    /**
     * How many inputs of a booster have counted in this song.
     * @param side  0 left, 1 right.
     * @return Presses that were graded, and sustained notes that ended above MISS. 0 for other sides.
     * @callers CTuneGameManager::Run(), for the result
     */
    // EXTERN: GC471 0x00437e20
    int SideHits(int side);
    /**
     * Lists the kinds of note in the song, for the help shown before it starts.
     * @param[out] kinds  Emptied, then each #MarkKind below 16 once, in the order in which they appear.
     * @param[out] pairs  True when a lane after the first has a slide, so slides come in pairs.
     * @callers CTuneGameManager::DrawLoading()
     */
    void KindsUsed(std::vector<MarkKind>& kinds, bool* pairs);
    /**
     * Writes a log of the play for the operator. Replaced by an empty function in our program.
     * @param text          Buffer to write to.
     * @param[in,out] used  Characters in the buffer so far.
     * @param size          Size of the buffer in characters.
     * @callers CTuneGameManager::Run(), only with a developer switch (TestConfig::unknown08)
     * @unsure The contents. According to Ghidra's pseudocode, which nobody has checked: version, card, player, song,
     *         difficulty and one line per note.
     */
    // EXTERN: GC471 0x005d61a0
    void WriteLog(char* text, int* used, int size);
    /**
     * Sets how wide GREAT is at least, see Grade().
     * @param milliseconds  Half of that width, one side of the note.
     * @callers Setup(), with `GreatMinTime` of `system.cfg`, which is 32
     */
    // EXTERN: GC471 0x0043cb70
    void SetGreatFloor(unsigned milliseconds);
    /** 1 when both boosters belong together, 2 for two-player input. In this program always 1, see Judge(). */
    // EXTERN: GC471 0x0043b800
    unsigned Controllers();
    /**
     * Whether an AD-LIB was hit in this frame, so its sound must play.
     *
     * Always false with PERFECT PLAYER. There CTuneGameManager::DrawNotes() plays the sound of every AD-LIB at its time.
     */
    bool HasHitAdlib();
    /** Whether the left booster made a free tap in this frame, so its sound must play. */
    bool LeftFreeTap();
    /** Whether the right booster made a free tap in this frame, so its sound must play. */
    bool RightFreeTap();
    /**
     * Whether a lane's hit audio must be silent now, see GateShot().
     * @param lane  Lane number.
     * @return True for silence, also without such a lane.
     * @callers CTuneGameManager::UpdateFeedback(). The sound code then ignores every lane but the first
     */
    // EXTERN: GC471 0x0043be20
    bool IsMuted(unsigned lane);
    /** What the avatar shows, see #feedback. Read by CTuneGameManager::DrawFeedback() and CTuneGameManager::Run(). */
    // EXTERN: GC471 0x00437e00
    int Feedback();
    /** Angle of that picture, 0 to 359 degrees. Read by CTuneGameManager::DrawFeedback(). */
    // EXTERN: GC471 0x00422c30
    int FeedbackAngle();
    /** Input correction in ms, as of the last Update(). Read by ScoreState::Update(). */
    // EXTERN: GC471 0x00441090
    int Offset();
    /** The judge's own copy of the notes, by lane. Read by the functions of ScoreState. */
    // EXTERN: GC471 0x0040b800
    LaneList& Lanes();
    /** Shields left of the items SAFE and SUPER SAFE. Read by CTuneGameManager::DrawHud(). */
    // EXTERN: GC471 0x0043b820
    unsigned Shields();
    /** Misses left with the item BREAK. At 0 CTuneGameManager::Run() ends the song. Also read by DrawHud(). */
    // EXTERN: GC471 0x00437ea0
    unsigned Breaks();

    /**
     * Grades a sustained note by the part of its length that was held.
     *
     * 80 percent is GREAT, 60 COOL, 40 GOOD. Time before the note's start and after its end does not count.
     * @param note   The sustained note.
     * @param start  When the booster began, in ms.
     * @param end    When it stopped, in ms.
     * @return #RESULT_MISS to #RESULT_GREAT. With #strict everything below GREAT is #RESULT_MISS.
     * @callers CloseHold(), UpdateHold(), UpdateSlideHold(), UpdateBeat(), UpdateScratch(), UpdateDualHold()
     * @quirk Short notes get help: letting go up to 66.7 ms early must be possible for GREAT. When the last 20
     *        percent of the note are shorter than that, the difference is added to the time held.
     */
    int GradeSustain(const Note* note, float start, float end);
    /**
     * Ends a sustained part when the note is over or the input has stopped for too long.
     *
     * At the end of the note it is graded to the end if the last input is less than `safe` ago, else it is a MISS.
     * Before the end it is graded up to the last input once that is more than `safe` ago.
     * @param note        The sustained note.
     * @param[in,out] hold  The booster's part. Settled when one of the two is true.
     * @param now         Judging time in ms.
     * @param safe        Longest time without input, in ms. Every caller passes the time from Note::early to
     *                    Note::lateEnd, which is longer than the note, so only the end of the note matters.
     * @callers UpdateHold(), UpdateSlideHold(), UpdateBeat(), UpdateScratch()
     */
    void CloseHold(const Note* note, Hold* hold, int now, int safe);
    /**
     * Grades a press by its distance from the note.
     *
     * The window before the note and the one after it are measured apart. Within half of the window it is COOL,
     * within a quarter GREAT, else GOOD. The borders themselves belong to the worse grade.
     *
     * GREAT is never narrower than #greatFloor. If that widens it, COOL ends after a third of the way from GREAT to
     * the end of the window.
     * @param note  The note. Note::time, Note::early and Note::late are used.
     * @param now   When the booster was pressed, in ms. For a child of a spin without its MerryOffset().
     * @return #RESULT_GOOD to #RESULT_GREAT, or #RESULT_MISS outside the window. With #strict everything below GREAT
     *         is #RESULT_MISS.
     * @callers PressTap(), UpdateSlide()
     */
    int Grade(const Note* note, int now);
    /**
     * Turns a stick direction round for the items MIRROR (left and right) and REVERSE (up and down too).
     * @param direction  Digit of the number pad, 0 to 9. Not checked.
     * @return The digit the note asks for. Unchanged with other items.
     * @callers IsFlicked()
     */
    int MapDirection(int direction);

private:
    /**
     * Whether a kind of note is played with the stick: slide, scratch or slide hold.
     * @param kind  Kind of note.
     * @return True for the stick.
     * @callers IsBusy()
     */
    bool UsesDirection(MarkKind kind);
    /**
     * Whether a kind of note is played with the big button: every kind up to 10 without a direction, and dual hold.
     * @param kind  Kind of note.
     * @return True for the button.
     * @callers IsBusy()
     */
    bool UsesButton(MarkKind kind);
    /**
     * The booster of a controller.
     * @param controller  0 or 1.
     * @return 1 (right) for controller 0, 0 (left) for controller 1. For other numbers -1 as an unsigned number.
     * @callers StartTime(), IsStarted(), FinishTime(), GradeOf(), IsDone()
     */
    unsigned ControllerSide(unsigned controller);
    /**
     * Notes for this frame that a hit note was an AD-LIB or has Note::flag30.
     * @param note  The note that was hit.
     * @effects Sets #hitAdlib and #hitFlag30.
     * @callers Update()
     */
    void NoteFlags(const Note* note);
    /**
     * Notes what a lane is busy with. Update() clears it when the lane goes on to another note.
     * @param lane     Lane number. Nothing happens without such a lane.
     * @param index    Index of the note.
     * @param child    Child of a spin, else 0.
     * @param kind     Kind of the note.
     * @param sides    Boosters committed to it.
     * @param restart  True starts #laneCount at 1, false counts it up.
     * @effects Sets #laneKind, #laneSides, #laneIndex, #laneChild and #laneCount. IsBusy() and the lamps read them.
     * @callers AutoSustain(), AutoTap(), Settle(), UpdateTap(), UpdateMerry(), UpdateSlide(), UpdateSlideHold(),
     *          UpdateBeat(), UpdateScratch(), UpdateHold()
     */
    void SetLane(unsigned lane, int index, int child, MarkKind kind, Side sides, bool restart);
    /**
     * The note before another one, passing over notes that were taken out of play.
     * @param list   The lane's notes.
     * @param index  Index to start from.
     * @return Index of the note, or `index` itself when there is none.
     * @callers GateShot()
     */
    int PreviousNote(NoteList& list, int index);
    /**
     * The note after another one, passing over notes that were taken out of play.
     * @param list   The lane's notes.
     * @param index  Index to start from.
     * @return Index of the note, or `index` itself when there is none.
     * @callers GateShot(), HiddenLimit()
     */
    int NextNote(NoteList& list, int index);
    /**
     * The boosters that have begun a note.
     * @param state     The note's state.
     * @param openOnly  True leaves out boosters that are already settled.
     * @return #SIDE_NONE, #SIDE_LEFT, #SIDE_RIGHT or #SIDE_BOTH.
     * @callers AutoSustain(), AutoTap(), Settle(), UpdateTap(), UpdateMerry(), UpdateSlide(), UpdateSlideHold(),
     *          UpdateBeat(), UpdateScratch(), UpdateHold()
     */
    Side SidesHeld(MarkState* state, bool openOnly);
    /**
     * Gives up waiting for the second booster, 66 ms after the first.
     *
     * Update() reads both boosters before this runs. So a second press in the very frame in which the 66 ms run out
     * still counts.
     * @param state  The note's state.
     * @param now    Judging time in ms.
     * @param first  When the first booster pressed, in ms. Nothing happens for -1.
     * @effects A booster that has not begun is missed, and its Hold::start becomes -2.
     * @callers Settle()
     */
    void ExpireChord(MarkState* state, int now, int first);
    /**
     * A second time limit for IsTooLate() that never applies.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @return Always -1, for no limit.
     * @callers IsTooLate()
     * @quirk The original asks whether this note and the next one are AD-LIBs, and then does nothing with the answer.
     */
    int HiddenLimit(unsigned lane, int index);
    /**
     * Misses a part whose window is over.
     * @param[in,out] hold  The booster's part. Missed when it is too late.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param now    Judging time in ms.
     * @param limit  End of the window in ms. This millisecond itself is already too late.
     * @return True when it was too late. The caller then ignores a press of the same frame.
     * @callers PressTap(), UpdateSlide(), UpdateSlideHold(), UpdateBeat(), UpdateScratch(), UpdateHold()
     */
    bool IsTooLate(Hold* hold, unsigned lane, int index, int now, int limit);
    /**
     * Makes the note's grade from the boosters' parts, and misses the parts that are still open.
     * @param lane    Lane number.
     * @param[in,out] state  The note's state.
     * @param lowest  True takes the **best** grade, false the worst. The working name says the opposite.
     * @return True when the note was hit.
     * @effects Sets #hits for the lane, and MarkState::resolved when a booster missed or was not used.
     * @callers AutoSustain(), AutoTap(), Settle(). True for notes that one booster can play, false for dual notes
     * @quirk AutoSustain() calls this while no part is settled. Everything is then missed at the time -1, which
     *        means that it stays open.
     */
    bool Resolve(unsigned lane, MarkState* state, bool lowest);
    /**
     * Whether a booster is already committed to a note, in any lane.
     * @param sides       Boosters to ask about. One busy booster is enough.
     * @param buttons     True looks at notes played with the button.
     * @param directions  True looks at notes played with the stick.
     * @param lane        The asking note's lane.
     * @param skipLane    True leaves out that lane.
     * @param skipPairs   True leaves out notes that hold both boosters. False counts them as busy.
     * @return True when one is busy, so its input is not for the asking note.
     * @callers PressTap(), UpdateFreeTap(), IsFlicked(), UpdateBeat(), UpdateScratch(), UpdateHold()
     */
    bool IsBusy(std::vector<Side>& sides, bool buttons, bool directions, unsigned lane, bool skipLane, bool skipPairs);
    /**
     * Plays a sustained note by itself. Does nothing unless IsAuto().
     *
     * Begins at the note's time with one booster, the other one than for the last note, and ends at its end with
     * GREAT.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param now    Judging time in ms.
     * @return True in the frame in which the note is finished.
     * @callers Settle()
     */
    bool AutoSustain(unsigned lane, int index, int now);
    /**
     * Plays any other note by itself. Does nothing unless IsAuto().
     *
     * Presses at the note's time with GREAT, using the boosters in turn.
     * @param lane        Lane number.
     * @param index       Index of the note.
     * @param child       Child of a spin, else 0.
     * @param now         Judging time in ms.
     * @param offset      Delay of the child in ms, see MerryOffset().
     * @param hideAdlibs  True misses AD-LIBs unless AutoAdlib(). Always true.
     * @return True in the frame in which the note is hit.
     * @effects Uses up #autoCool and #autoMiss.
     * @callers Settle()
     */
    bool AutoTap(unsigned lane, int index, int child, int now, float offset, bool hideAdlibs);
    /**
     * Decides whether a note is finished, and applies the items SAFE, SUPER SAFE and BREAK.
     *
     * - A note for one booster is finished with the first settled part, and its best grade counts. Hold, scratch and
     *   slide hold wait for both parts, but only 66 ms for the second to begin, see ExpireChord().
     * - A dual note needs both. The worse grade counts, and one MISS makes the whole note a MISS.
     * - A MISS that is not an AD-LIB takes a shield, if there is one, and becomes a GOOD. With BREAK it takes one off
     *   #breaks.
     *
     * @param lane    Lane number.
     * @param index   Index of the note. It must exist.
     * @param child   Child of a spin, else 0.
     * @param now     Judging time in ms.
     * @param offset  Delay of the child in ms, see MerryOffset().
     * @return True when the note was hit in this frame, or saved by a shield.
     * @callers SettleMark()
     * @quirk The last part reads the state without the check for NULL that the first part has.
     */
    bool Settle(unsigned lane, int index, int child, int now, float offset);
    /**
     * Reads a booster's button for a note that needs one press.
     *
     * A press between Note::earlyStart and Note::early is too early and misses the part. Notes that hold both
     * boosters do not block it, other notes do, see IsBusy().
     * @param lane    Lane number.
     * @param index   Index of the note.
     * @param child   Child of a spin, else 0.
     * @param side    Booster, 0 left or 1 right.
     * @param now     Judging time in ms.
     * @param offset  Delay of the child in ms, see MerryOffset().
     * @return True when a press was graded, even with a MISS under #strict. False for one that was too early.
     * @effects Settles the booster's part, also when its window is over.
     * @callers UpdateTap(), UpdateCritical(), UpdateMerry()
     */
    bool PressTap(unsigned lane, int index, int child, unsigned side, int now, float offset);
    /**
     * Reads a booster for a CRITICAL. The lane counts as busy only once Settle() has both boosters.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param side   Booster, 0 left or 1 right.
     * @param now    Judging time in ms.
     * @return As PressTap().
     * @callers UpdateMark()
     */
    bool UpdateCritical(unsigned lane, int index, unsigned side, int now);
    /**
     * Reads a booster for a tap.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param side   Booster, 0 left or 1 right.
     * @param now    Judging time in ms.
     * @return As PressTap().
     * @effects Marks the lane as busy after a graded press, see SetLane().
     * @callers UpdateMark()
     */
    bool UpdateTap(unsigned lane, int index, unsigned side, int now);
    /**
     * Looks for free taps: button presses that no note asks for. They only make a sound and a picture.
     *
     * A tap stays silent for 200 ms after a judgement (`FreeTapDisableTimeAfterMark`). That also holds after a MISS
     * (`FreeTapDisableAfterMissMark`), but not after a missed AD-LIB or while #RESULT_TICK is shown.
     * @param now  Judging time in ms.
     * @effects Sets #freeTap and #freeTapSide, counts #sideFreeTaps, and shows #RESULT_TICK as feedback.
     * @callers Update(), only while no other note than an AD-LIB is within reach
     * @quirk Taps that stay silent are still counted.
     * @quirk Setup() leaves a MISS at -1 ms as the first feedback. So free taps are silent for the first 199 ms.
     */
    void UpdateFreeTap(int now);
    /**
     * Corrects a lane's hit audio while its next note is a sustained one. Other notes change nothing.
     *
     * A note that was begun in time opens the audio. From the note's own time on, one that was not begun, or was
     * begun too early, closes it. A dual hold must be begun with both boosters.
     * @param[in,out] shot  The lane's entry of #muted: true for silence.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param list   The lane's notes.
     * @param now    Judging time in ms.
     * @callers GateShot()
     */
    void UpdateShot(bool* shot, unsigned lane, int index, NoteList& list, int now);
    /** Frees every MarkState. Called by Setup() and the destructor. */
    void DeleteStates();
    /**
     * Whether a stick is pushed in a slide's direction.
     *
     * A new flick needs a switch that closed in this very frame and was open two frames ago. No switch of the stick
     * may have been closed for more than 4 frames, counting this one.
     *
     * The direction fits when it is the note's, or the nearest one to 20 degrees on either side of the note's angle.
     * For up, down, left and right the diagonals beside it fit too, if the switch of the wanted direction is new or
     * `held` is true.
     * @param lane            The note's lane. Another note in it does not make the stick busy.
     * @param note            The slide. Its Note::angle is used.
     * @param[in,out] stick   In: asked about in IsBusy(), callers leave it unset. Out: the stick that fits,
     *                        #SIDE_BOTH for two. Unchanged when none fits.
     * @param[out] wrong      True when a stick was pushed in a wrong direction and that is a MISS.
     * @param left            True looks at the left stick.
     * @param right           True looks at the right stick.
     * @param held            True accepts a stick that is being held, for the rest of a slide hold.
     * @return True for a direction that fits, or for a wrong one that is a MISS.
     * @callers UpdateSlide(), UpdateSlideHold(). Always for one stick at a time
     * @quirk A wrong direction is ignored, and the player can try again. `SetMissFlickDiffDirection` of `debug.cfg`
     *        would make it a MISS, but is 0.
     */
    bool IsFlicked(unsigned lane, const Note* note, Side* stick, bool* wrong, bool left, bool right, bool held);
    /**
     * Reads a booster's stick for a slide.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param side   Booster, 0 left or 1 right.
     * @param now    Judging time in ms.
     * @return True when a flick was graded, even with a MISS under #strict. False for one that was too early.
     * @effects Settles the booster's part, also when its window is over. Marks the lane as busy after a graded flick.
     * @callers UpdateMark()
     */
    bool UpdateSlide(unsigned lane, int index, unsigned side, int now);
    /**
     * Counts a hit for the player's card, by kind of note.
     *
     * CTuneGameManager::DrawHud() stops explaining a kind after 10 hits. Bright taps are counted under #MARK_ADLIB,
     * see IsBrightTap(). AD-LIBs are not counted.
     * @param state  The note's state. Nothing happens unless it was hit.
     * @param note   The note.
     * @effects Calls Session::CountHit(), only for the player of this machine.
     * @callers Update()
     */
    void CountHit(MarkState* state, Note* note);
    /**
     * Reads a booster's stick for a slide hold: a flick, then holding the direction.
     *
     * The stick may be off for `SlideHoldSafeFrame` frames, which is 0. After that the part is graded by the length
     * held.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param side   Booster, 0 left or 1 right.
     * @param now    Judging time in ms.
     * @return True in the frame in which the part ends above MISS.
     * @effects Begins or settles the booster's part. Marks the lane as busy while it is held.
     * @callers UpdateMark()
     */
    bool UpdateSlideHold(unsigned lane, int index, unsigned side, int now);
    /**
     * Reads a booster's button for a beat note, which is hit again and again.
     *
     * Both boosters share one clock, the left part's Hold::last. A press of either moves it on. After
     * `BeatEnableTime` (200 ms) without a press, every booster that took part is graded up to the last one.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param side   Booster, 0 left or 1 right.
     * @param now    Judging time in ms.
     * @return True in the frame in which the part ends above MISS.
     * @effects Begins or settles the booster's part. Marks the lane as busy, and sets #hits for every press.
     * @callers UpdateMark()
     */
    bool UpdateBeat(unsigned lane, int index, unsigned side, int now);
    /**
     * Reads a booster's stick for a scratch, which wants a new direction again and again.
     *
     * Pushing the same direction twice does not count. After `ScratchEnableTime` (250 ms) without a new one the part
     * is graded up to the last. When several switches close in one frame, the order in which they are tried depends
     * on the last direction.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param side   Booster, 0 left or 1 right.
     * @param now    Judging time in ms.
     * @return True in the frame in which the part ends above MISS.
     * @effects Begins or settles the booster's part. Marks the lane as busy while it goes on.
     * @callers UpdateMark()
     */
    bool UpdateScratch(unsigned lane, int index, unsigned side, int now);
    /**
     * Reads a booster's button for a hold.
     *
     * The button may be off for `HoldSafeFrame` frames, which is 0. After that the part is graded by the length held.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param side   Booster, 0 left or 1 right.
     * @param now    Judging time in ms.
     * @return True in the frame in which the part ends above MISS.
     * @effects Begins or settles the booster's part. Marks the lane as busy while it is held.
     * @callers UpdateMark(), UpdateDualHold()
     */
    bool UpdateHold(unsigned lane, int index, unsigned side, int now);
    /**
     * Finds the notes that can be played now: at most one per lane, the first that is still open.
     *
     * The first note in time decides. If it is sustained, notes that start before its end stay in the list. Else only
     * notes at the same time do.
     * @param side           Booster whose open parts are looked for, or -1 for whole notes.
     * @param[out] order     Emptied, then the lanes with a target, earliest first.
     * @param[out] children  By lane: the child of a spin. Entries of lanes without a spin are left as they were.
     * @param now            Not used.
     * @effects Moves #pending of the booster, or #current for -1, on to the notes found.
     * @callers Update()
     * @quirk The sorting swaps the entries with the lanes' numbers instead of the two it compares. With two lanes,
     *        which is all the game has, the result is still right.
     */
    void FindTargets(int side, std::vector<int>& order, std::vector<int>& children, int now);
    /**
     * Calls Settle() with the right delay for the note's kind.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param child  Child of a spin, else 0.
     * @param now    Judging time in ms.
     * @return As Settle(). False for a kind that cannot be played.
     * @callers Update()
     */
    bool SettleMark(unsigned lane, int index, int child, int now);
    /**
     * Reads a booster's button for a dual hold.
     *
     * As UpdateHold(), but when one booster is settled the other one ends in the same frame: graded by the length it
     * held, or missed if it never began.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param side   Booster, 0 left or 1 right.
     * @param now    Judging time in ms.
     * @return As UpdateHold(). An end that the other booster caused is not reported.
     * @effects Begins or settles the booster's part.
     * @callers UpdateMark()
     */
    bool UpdateDualHold(unsigned lane, int index, unsigned side, int now);
    /**
     * Reads a booster's button for one child of a spin.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param child  Number of the child.
     * @param side   Booster, 0 left or 1 right.
     * @param now    Judging time in ms.
     * @return As PressTap().
     * @effects Marks the lane as busy after a graded press.
     * @callers UpdateMark()
     * @quirk The boosters it notes for the lane are always those of child 0, not of this child.
     */
    bool UpdateMerry(unsigned lane, int index, int child, unsigned side, int now);
    /**
     * Lets a booster try a note: calls the function for the note's kind.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param child  Child of a spin, else 0.
     * @param side   Booster, 0 left or 1 right.
     * @param now    Judging time in ms.
     * @return True when the input counted, which ends the booster's turn for this frame.
     * @callers Update()
     */
    bool UpdateMark(unsigned lane, int index, int child, unsigned side, int now);
    /**
     * Decides whether a lane's hit audio is heard in this frame.
     *
     * The hit audio is a sound file of the song that contains the hits of the chart. The last settled note and the
     * next one decide:
     * - At the start of the song, and after a hit, it is open until the next note's Note::lateEnd.
     * - After a MISS it is silent until the next note is hit.
     * - An open sustained note decides by itself, see UpdateShot().
     * - With the items MUSIC PLAYER and PERFECT PLAYER it is always open.
     *
     * AD-LIBs whose Note::adlib is not 1 are passed over in this search. Those with 1 are looked at, but missing one
     * does not close the audio. After a MISS one opens it as soon as its window begins.
     * @param lane  Lane number.
     * @param list  The lane's notes.
     * @param now   Judging time in ms.
     * @effects Sets #muted for the lane.
     * @callers Update()
     * @unsure What the two kinds of AD-LIB are for. Nothing else in judging tells them apart.
     */
    void GateShot(unsigned lane, NoteList& list, int now);
    /**
     * Picks the direction in which a note's hit mark is thrown off. Only the first call for a state counts.
     *
     * The chart decides, with Note::unknown28. 1 is a random direction, 45 to 314 degrees away from the path as the
     * camera sees it. 2 is straight to the side of the path. Others leave the mark in place.
     * @param lane   Lane number. The lane's #current note is used.
     * @param state  The note's state. NULL does nothing.
     * @effects Sets MarkState::position and MarkState::placed. The first kind uses rand().
     * @callers Update()
     */
    void PlaceEffect(unsigned lane, MarkState* state);

public:                            // read by the score class and the drawing code
    LaneList lanes;                                           ///< +000 Own copy of the notes, by lane.
    /** +018 What has happened to each note: by lane, note and child. Owned, see DeleteStates(). */
    std::vector<std::vector<std::vector<MarkState*>*> > states;
    InputSet* input;                                          ///< +030 The boosters. Not owned.
    int player;                                               ///< +034 Player number, from 0.
    unsigned controllers;                                     ///< +038 1, or 2 for two-player input, see Judge().
    std::vector<int> current;                                 ///< +03C Per lane: first note that is not settled.
    /** +054 Per booster and lane: first note whose part of this booster is not settled. */
    std::vector<std::vector<int> > pending;
    std::vector<int> hitIndex;                                ///< +06C Per lane: note settled last, -1 for none.
    std::vector<int> hitChild;                                ///< +084 Per lane: its child, -1 for none.
    float frameLength;                                        ///< +09C Length of a frame, 16.67 ms. Never read.
    int frame;                                                ///< +0A0 Frame number of the current Update().
    bool ready;                                               ///< +0A4 Setup() has run.
    bool automatic;                                           ///< +0A5 The game plays by itself.
    bool autoAdlib;                                           ///< +0A6 It hits AD-LIBs too. Never set.
    bool autoCool;                                            ///< +0A7 Its next tap is COOL. Never set.
    bool autoMiss;                                            ///< +0A8 Its next tap is a MISS. Never set.
    /** +0A9 A note with Note::flag30 was hit in this frame. Nothing in the decompiled source reads it. */
    bool hitFlag30;
    bool hitAdlib;                                            ///< +0AA An AD-LIB was hit in this frame.
    /** +0AC Per lane: input counted in this frame. Nothing in the decompiled source reads it. */
    std::deque<bool> hits;
    std::deque<bool> muted;                                   ///< +0CC Per lane: the hit audio is silent.
    bool freeTap;                                             ///< +0EC A free tap in this frame, either booster.
    bool freeTapSide[2];                                      ///< +0ED The same per booster: 0 left, 1 right.
    int feedback;                                             ///< +0F0 What the avatar shows: a #Result, or 5.
    int feedbackTime;                                         ///< +0F4 When that began, in ms. -1 for never.
    int feedbackAngle;                                        ///< +0F8 Angle of the picture, 0 to 359 degrees.
    bool feedbackAdlib;                                       ///< +0FC It came from an AD-LIB.
    /** +100 Input correction in ms: `JudgTimeOffset` of `system.cfg` plus the song's own. Both are 0 here. */
    int offset;
    unsigned greatFloor;                                      ///< +104 Least half width of GREAT in ms.
    std::vector<MarkKind> laneKind;                           ///< +108 Per lane: kind it is busy with, or none.
    std::vector<Side> laneSides;                              ///< +120 Per lane: boosters committed to it.
    /** +138 Per lane: frames the current note has been going on. Nothing in the decompiled source reads it. */
    std::vector<int> laneCount;
    std::vector<int> laneIndex;                               ///< +150 Per lane: note it is or was busy with.
    std::vector<int> laneChild;                               ///< +168 Per lane: child of that note.
    unsigned shields;                                         ///< +180 Misses that still become a GOOD.
    unsigned breaks;                                          ///< +184 Misses left with the item BREAK.
    bool fullShot;                                            ///< +188 MUSIC PLAYER: hit audio always open.
    bool fullShotToo;                                         ///< +189 PERFECT PLAYER: the same.
    bool strict;                                              ///< +18A Anything below GREAT is a MISS.
    std::vector<int> sideHits;                                ///< +18C Per booster: see SideHits().
    std::vector<int> sideFreeTaps;                            ///< +1A4 Per booster: see FreeTaps().
};
