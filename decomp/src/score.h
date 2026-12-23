/**
 * @file
 * Scoring: points, chain and gauge of a song.
 *
 * The @ref guide_judging "judging guide" explains the rules. Member names are working names. Offsets are the original
 * 32-bit layout. Times are judging time as in judge.h, in milliseconds.
 */
#pragma once
#include "judge.h"

/**
 * One player's score. 0x170 bytes.
 *
 * CTuneGameManager::LoadStage() makes one per player and calls Setup(). CTuneGameManager::UpdateFeedback() calls
 * Update() after the Judge in every frame. The class keeps a place in each lane and counts the notes that the judge has
 * settled since the last frame.
 *
 * The scores of linked players do not count anything. CTuneGameManager::Run() fills them in from the network.
 *
 * With two-player input a score has one more for each controller, see #parts. Nothing in the program reaches that, see
 * Judge::Judge().
 */
class ScoreState {
public:
    /**
     * Makes a score that is not ready yet. Setup() must follow.
     * @param player      Player number, from 0.
     * @param controller  0 or 1 for the score of one controller, -1 for the player's own.
     * @callers CTuneGameManager::LoadStage(), Setup()
     */
    ScoreState(int player, int controller);
    /** Frees the scores of the controllers. */
    ~ScoreState();
    /**
     * Starts a new song. The player's Judge must have been set up before.
     *
     * Plays the chart once with GREAT on every note to learn the longest possible chain, the number of AD-LIBs and the
     * size of a step of the gauge. Then sets everything back to the beginning.
     * @effects Sets the judge's feedback back. With two controllers, makes a score for each.
     * @callers CTuneGameManager::LoadStage(), Setup() for the scores of the controllers
     */
    void Setup();
    /**
     * Counts what the judge has settled since the last call. Stops for good at #finishedAt.
     * @param now  Song time in ms. The judge's input correction is added here.
     * @effects Ticks change the judge's feedback.
     * @callers CTuneGameManager::UpdateFeedback()
     */
    void Update(int now);

    /** Step of the current chain: 0 below 10, 1 below 100, else 2. The avatar and its burst show it. */
    int ChainLevel();
    /** Number of scores to show: 1, or one for each controller. 0 before Setup(). */
    unsigned PartCount();
    /** Whether the gauge is at 70 percent or more. */
    bool IsClear();
    /**
     * How early or late one of the last two hits was.
     * @param slot  0 for the last hit, 1 for the one before.
     * @return Milliseconds, below 0 for early. 0 for other slots. After a MISS -1 in both.
     * @callers CTuneGameManager::DrawGuide()
     */
    int DiffAt(int slot);
    /**
     * Whether a shield made one of the last two hits out of a MISS.
     * @param slot  0 for the last hit, 1 for the one before.
     * @return False also for other slots.
     * @callers CTuneGameManager::DrawGuide()
     */
    bool SavedAt(int slot);
    /**
     * Step of the chain at one of the last two hits.
     * @param slot  0 for the last hit, 1 for the one before.
     * @return 0 to 2 as in ChainLevel(), 0 for other slots.
     * @callers CTuneGameManager::DrawHud()
     * @quirk DrawHud() works out which picture belongs to it, and then sets the number to 0 before using it.
     */
    int LevelAt(int slot);
    /**
     * When one of the last two hits was.
     * @param slot  0 for the last hit, 1 for the one before.
     * @return Milliseconds, 0 for none.
     * @callers CTuneGameManager::DrawGuide(), CTuneGameManager::DrawHud()
     * @quirk Adds the input correction to a time that already contains it, as Judge::StartTime() can.
     */
    int TimeAt(int slot);
    /**
     * Grade of one of the last two hits.
     * @param slot  0 for the last hit, 1 for the one before.
     * @return #RESULT_GOOD to #RESULT_GREAT, or 0 for none. A MISS empties both slots.
     * @callers CTuneGameManager::DrawGuide(), CTuneGameManager::DrawHud()
     */
    int ResultAt(int slot);
    /**
     * How often a grade was given.
     * @param result  #RESULT_MISS to #RESULT_GREAT.
     * @return The count, 0 for higher numbers. Missed AD-LIBs are not counted, hit ones are.
     * @callers CTuneGameManager::Run()
     * @quirk A number below 0 is not caught and reads memory in front of the counters.
     */
    int CountOf(int result);
    /** When the chain reached 10 or 100, in ms. -1 without a chain of 10. For the picture that celebrates it. */
    int BonusTime();
    /** When the chain changed last, in ms, see #brokenAt. -1 for never. */
    int BreakTime();
    /**
     * The score of one controller.
     * @param controller  0 or 1.
     * @return That score, or this one if the controllers are not judged apart. NULL before Setup() and for other numbers.
     * @callers CTuneGameManager::DrawHud()
     */
    ScoreState* Part(unsigned controller);
    /** Whether Setup() has run. */
    // EXTERN: GC471 0x00445110
    bool IsReady();
    /** The gauge in percent, up to the avatar's limit. */
    // EXTERN: GC471 0x0043ccb0
    float Gauge();
    /** Points for the notes, up to 850,000. The number on the screen. */
    // EXTERN: GC471 0x00437fa0
    float Base();
    /** The current chain. */
    // EXTERN: GC471 0x0040f2b0
    int Chain();
    /** Place among the players of a linked game, 0 for the first. */
    // EXTERN: GC471 0x00438080
    int Place();
    /** When the last note was counted, in ms. -1 while there are more. */
    // EXTERN: GC471 0x00422b60
    int FinishedAt();
    /** The gauge as it is drawn, in percent. It follows the real one slowly. */
    // EXTERN: GC471 0x0043b840
    float ShownGauge();
    /** The chain before its last change, see #brokenChain. */
    // EXTERN: GC471 0x004499d0
    int BrokenChain();
    /** Whether there has been no MISS. Missed AD-LIBs do not count, and neither do misses that a shield saved. */
    // EXTERN: GC471 0x004498a0
    bool HasNoMiss();
    /** Whether no AD-LIB has been missed. At the end false if the song has none. */
    // EXTERN: GC471 0x00437f80
    bool HasAllAdlib();
    /** Number of AD-LIBs that have passed, hit or not. */
    // EXTERN: GC471 0x00438040
    int SeenAdlibs();
    /** Points for the longest chain, up to 100,000. */
    // EXTERN: GC471 0x00431bb0
    float ChainBonus();
    /** Whether the award "full chain" is earned: no MISS, and every AD-LIB was hit or there was none. */
    bool IsFullChain();
    /** Whether all points together are exactly 1,000,000. */
    bool IsPerfect();
    /**
     * Sets the points for the notes of a linked player.
     * @param points  Points from the network.
     * @callers CTuneGameManager::Run()
     */
    // EXTERN: GC471 0x00437fc0
    void SetBase(float points);
    /**
     * Sets the points for the chain of a linked player.
     * @param points  Points from the network.
     * @callers CTuneGameManager::Run()
     */
    // EXTERN: GC471 0x00437fe0
    void SetChainBonus(float points);
    /**
     * Sets the place in a linked game.
     * @param newPlace  0 for the first.
     * @callers CTuneGameManager::Run()
     */
    // EXTERN: GC471 0x004380a0
    void SetPlace(int newPlace);
    /** The longest chain that is possible in this chart. */
    // EXTERN: GC471 0x00438000
    unsigned AllChain();
    /** The longest chain the player has had. Not #maxChain, which is the possible one. */
    // EXTERN: GC471 0x00438020
    unsigned MaxChain();
    /** Number of AD-LIBs in the chart. */
    // EXTERN: GC471 0x0044e600
    unsigned AdlibTotal();
    /** Number of AD-LIBs that were hit. */
    // EXTERN: GC471 0x0044e660
    unsigned AdlibHits();
    /** Number of misses. Sent to the linked machines, and used there to show that a player was hit. */
    // EXTERN: GC471 0x00421cd0
    int Misses();
    /**
     * Sets the number of misses of a linked player.
     * @param count  Number from the network.
     * @callers CTuneGameManager::Run()
     */
    // EXTERN: GC471 0x00438060
    void SetMisses(int count);

    /**
     * Moves the gauge for a result.
     *
     * The step depends on the difficulty, the gauge so far and the result. The avatar changes steps upwards by its
     * ItemData::gaugePercent and sets the upper limit, ItemData::gaugeLimit.
     * @param lane    Lane number.
     * @param note    Index of the note. Looked up, but not used.
     * @param scale   Factor for the length of the song, #gaugeScale.
     * @param result  #RESULT_MISS to #RESULT_TICK.
     * @param count   How often to do it, for several ticks at once.
     * @callers AddResult(), Advance()
     */
    void AddGauge(unsigned lane, unsigned note, float scale, int result, int count);

private:
    /** Gauge in percent from which a song is cleared: 70. */
    float ClearLine();
    /**
     * Step of a chain.
     * @param chain  Length of the chain.
     * @return 0 below 10, 1 below 100, else 2.
     * @callers ChainLevel(), AddResult()
     */
    int LevelOf(int chain);
    /**
     * The row of the point tables that a note belongs to.
     * @param note      The note.
     * @param original  True takes the kind before items changed it, see IsDual().
     * @return A #MarkKind, #MARK_ADLIB for every AD-LIB.
     * @callers AddResult(), PointValue()
     */
    int WeightKind(const Note* note, bool original);
    /**
     * What a note is worth.
     * @param kind  Answer of WeightKind().
     * @return Units of points. #point turns them into points.
     * @callers AddResult(), PointValue()
     */
    float WeightOf(int kind);
    /** Moves #shownGauge a fifteenth of the way to #gauge, and all the way for the last 0.01 percent. */
    void SmoothGauge();
    /** Frees the scores of the controllers. */
    void DeleteParts();
    /**
     * Measures how well the two controllers agree on a settled note. Two-player input only.
     *
     * Each note has an equal part of 100 percent. Every step between the two grades halves the part.
     * @param judge  The player's judge. NULL does nothing.
     * @param lane   Lane number.
     * @param index  Index of the note.
     * @param child  Child of a spin, else 0.
     * @effects Adds to #together. Sets #apart for a MISS or different grades.
     * @callers Advance()
     */
    void CompareParts(Judge* judge, unsigned lane, unsigned index, unsigned child);
    /**
     * Counts one settled note: grade, chain, gauge and the last two hits.
     * @param lane    Lane number.
     * @param index   Index of the note.
     * @param child   Child of a spin, else 0.
     * @param now     Judging time in ms.
     * @param finish  When the note was settled, in ms. -1 if it was not.
     * @param limit   When the note is over in any case, in ms.
     * @param result  Its grade.
     * @param scale   Factor for the gauge, see AddGauge().
     * @param[in,out] chain  The chain so far. A hit adds to it, a MISS sets it to 0, a missed AD-LIB leaves it.
     * @param time    When the note should have been hit, in ms.
     * @param start   When it was pressed, in ms.
     * @param perfect  True while Setup() plays the chart.
     * @return Points for a GREAT. The caller multiplies them for the grade. 0 for a missed AD-LIB.
     * @callers Advance()
     */
    float AddResult(unsigned lane, unsigned index, unsigned child, int now, int finish, int limit, int result,
                    float scale, int* chain, int time, int start, bool perfect);
    /**
     * Counts all notes and ticks since the last call, and ends the song when no note is left.
     *
     * At the end a play with only GREAT, the longest chain and every AD-LIB gets exactly the highest points. Adding up
     * many small parts would miss them by a little. Not if an item changed the notes, see StageData::changed.
     * @param now      Judging time in ms.
     * @param perfect  True plays GREAT for every note up to `now` instead of asking the judge.
     * @return The points for the notes, #base.
     * @callers Update(), Setup()
     */
    float Advance(int now, bool perfect);
    /**
     * Adds up what all notes and ticks of the chart are worth, by their kinds before items changed them.
     * @return Points for one unit, 0 for a chart without notes.
     * @effects Sets #possible, #kinds, #tickCounts and #markTotal, and clears #together and #apart.
     * @callers Setup()
     */
    float PointValue();

public:
    bool ready;                                 ///< +000 Setup() has run.
    int player;                                 ///< +004 Player number, from 0.
    int controller;                             ///< +008 0 or 1 for one controller, -1 for the player's own score.
    std::vector<ScoreState*> parts;             ///< +00C One per controller in two-player input, else empty. Owned.
    float perfectScore;                         ///< +024 Points for the notes that Setup() reached. Never read.
    int maxChain;                               ///< +028 Longest possible chain of the chart.
    float base;                                 ///< +02C Points for the notes, up to 850,000.
    float chainBonus;                           ///< +030 Points for the longest chain, up to 100,000.
    int chain;                                  ///< +034 Current chain.
    int lastChain;                              ///< +038 Chain at the start of the current Update().
    int brokenChain;                            ///< +03C Chain before its last change, also when it grew. Only after a
                                                ///< MISS is it the broken one.
    int brokenAt;                               ///< +040 When the chain changed last, in ms, except from 0 to 1. -1 for
                                                ///< never. The number on the screen grows and blinks by it.
    int best;                                   ///< +044 Longest chain so far.
    float startGauge;                           ///< +048 Gauge at the start in percent: 30, 20, 10, 10 by difficulty.
    float shownGauge;                           ///< +04C Gauge as it is drawn, in percent.
    float gauge;                                ///< +050 Gauge in percent.
    float units;                                ///< +054 Notes counted so far. Every second tick adds 0.1.
    float totalUnits;                           ///< +058 #units of the whole chart.
    float gaugeScale;                           ///< +05C 100 divided by #totalUnits without the AD-LIBs.
    bool noMiss;                                ///< +060 No MISS so far, apart from AD-LIBs.
    bool allGreat;                              ///< +061 Every note so far was GREAT.
    bool allAdlib;                              ///< +062 No AD-LIB missed so far. False at the end if there was none.
    int finishedAt;                             ///< +064 When the last note was counted, in ms. -1 before.
    int adlibTotal;                             ///< +068 AD-LIBs in the chart.
    int adlibSeen;                              ///< +06C AD-LIBs that have passed.
    int adlibHit;                               ///< +070 AD-LIBs that were hit.
    int bonusAt;                                ///< +074 When the chain reached 10 or 100, in ms. -1 below 10.
    int counts[4];                              ///< +078 How often each grade was given, from MISS to GREAT.
    int lastResult[2];                          ///< +088 Grades of the last two hits, newest first. 0 for none.
    int lastTime[2];                            ///< +090 When they were settled, in ms.
    int lastLevel[2];                           ///< +098 Step of the chain after them, 0 to 2.
    bool lastSaved[2];                          ///< +0A0 A shield made them out of a MISS.
    int lastDiff[2];                            ///< +0A4 How early (below 0) or late they were, in ms.
    int offset;                                 ///< +0AC Input correction in ms, from Judge::Offset().
    std::vector<int> next;                      ///< +0B0 Per lane: first note that is not counted.
    std::vector<int> nextChild;                 ///< +0C8 Per lane: first child of a spin that is not counted.
    std::vector<int> ticks;                     ///< +0E0 Per lane: ticks of the current sustained note so far.
    float possible;                             ///< +0F8 Units that all notes and ticks are worth.
    int kinds[17];                              ///< +0FC Number of notes of each #MarkKind. Never read.
    std::vector<std::vector<int> > tickCounts;  ///< +140 Per lane and note: number of ticks it has. Never read.
    float point;                                ///< +158 Points for one unit.
    int markTotal;                              ///< +15C Number of notes to play, every hit of a spin apart.
    double together;                            ///< +160 How well two controllers agree, in percent. Never read.
    bool apart;                                 ///< +168 Two controllers did not always agree.
    int place;                                  ///< +16C Place in a linked game, 0 for the first.
};
