/**
 * @file
 * The notes of a chart while a song runs.
 *
 * Offsets are the original 32-bit layout. Times are milliseconds of song time, places are in the units of the path.
 * StageData::LoadNotes() reads the first part of a Note from the chart file, StageData::Prepare() works out the rest.
 */
#pragma once
#include "vector.h"
#include <vector>

/**
 * Kinds of note. The numbers are those of the chart file.
 *
 * The @ref guide_judging "judging guide" says how each is played.
 */
enum MarkKind {
    MARK_NONE = 0,                 ///< Taken out of play, or no note at all.
    MARK_TAP = 1,                  ///< HIT: press one button. Every AD-LIB is loaded as this kind.
    MARK_SLIDE = 2,                ///< SLIDE: flick one stick.
    MARK_HOLD = 3,                 ///< HOLD: keep one button down.
    MARK_SCRATCH = 4,              ///< SCRATCH: keep changing the stick's direction.
    MARK_BEAT = 5,                 ///< BEAT: press again and again.
    MARK_MERRY = 6,                ///< Spin: several hits that circle around one point, see Note::children.
    MARK_7 = 7,                    ///< Judged like a tap, but worth no points and no chain.
    MARK_8 = 8,                    ///< The same as #MARK_7.
    MARK_CRITICAL = 9,             ///< CRITICAL: press both buttons.
    MARK_SLIDE_HOLD = 10,          ///< SLIDE HOLD: flick and keep the direction.
    MARK_11 = 11,                  ///< Only in files. StageData::Prepare() turns it into #MARK_SLIDE_HOLD.
    MARK_12 = 12,                  ///< Only in files. Becomes #MARK_CRITICAL.
    MARK_13 = 13,                  ///< Only in files. Becomes #MARK_SCRATCH.
    MARK_14 = 14,                  ///< Only in files. Becomes #MARK_CRITICAL.
    MARK_DUAL_HOLD = 15,           ///< Keep both buttons down.
    MARK_ADLIB = 16                ///< Never the kind of a note. Stands for AD-LIBs in the tables of the score, and for
                                   ///< bright taps in the counts of the control hints.
};

/** One of the evenly spaced points along a sustained note. 16 bytes. */
struct PathPoint {
    Vec3 position;                 ///< Place on the path.
    float time;                    ///< When the avatar passes it, in ms.
};

/** One note of a chart. 0x11C bytes. */
struct Note {
    MarkKind kind;                 ///< +00 What the player has to do.
    MarkKind originalKind;         ///< +04 The kind before EASY TARGET, ONE HAND and the joining of two taps changed it.
                                   ///< The score shares out the points by this one.
    int adlib;                     ///< +08 0 for a normal note, 1 or 2 for an AD-LIB. For the difference see
                                   ///< Judge::GateShot().
    int symbol;                    ///< +0C Picture of the target, counted from 1. Below 0 for none.
    int burst;                     ///< +10 Picture of the hit effect, counted from 14. Below 0 for no effect.
    int unknown14;                 ///< Animation of the hit effect if #effect is below 0.
    int effect;                    ///< +18 Animation of the hit effect, below 0 to use #unknown14.
    int animation;                 ///< +1C An animation that would open the target. Only its length is used: the note is
                                   ///< drawn that many frames before #appearFrame. Below 0 for none.
    int unknown20;                 ///< Picture of the trail while a sustained note is held, counted from 14. Below 0 for
                                   ///< no trail.
    int unknown24;                 ///< Animation of that trail. Below 0 for no trail.
    int unknown28;                 ///< Where the hit mark flies, see Judge::PlaceEffect(): 1 anywhere, 2 to the side.
    int unknown2C;                 ///< Read from the chart. Nothing in the decompiled source uses it.
    bool flag30;                   ///< +30 Only reaches Judge::hitFlag30, which nothing reads.
    float distance;                ///< +34 From the path to the target. A slide has at least 1.
    Rotation direction;            ///< +38 Of the target seen from the path, in degrees.
    bool bright;                   ///< +44 The target starts at #offset and comes to the path. Without it, it waits on the
                                   ///< path. The working name does not fit.
    bool stem;                     ///< +45 A line joins path and target.
    float lead;                    ///< +48 How many beats before the note it appears.
    float growStart;               ///< +4C Beats after appearing until the target starts to move.
    float growEnd;                 ///< +50 Beats before the note at which the target arrives.
    float length;                  ///< +54 Length of a sustained note, in beats.
    float endTime;                 ///< +58 End of a sustained note, in ms. Not set for others.
    unsigned color;                ///< +5C Color of the target: red, green, blue, alpha from the highest byte down.
    unsigned burstColor;           ///< +60 Color of the hit effect and the trail, in the same order.
    int arc;                       ///< +64 The target swings to and fro this many times on its way. 0 for a straight one.
    float arcSize;                 ///< +68 Part of the way that the swing covers. From 1 to 2 it counts back down.
    int children;                  ///< +6C Number of hits of a spin.
    float spacing;                 ///< +70 Beats between two hits of a spin.
    float orbitSpeed;              ///< +74 How far a spin turns in a beat, in degrees.
    Vec3 orbitAxis;                ///< +78 Axis a spin turns around.
    int unknown84;                 ///< Read from the chart. Nothing in the decompiled source uses it.
    int pathCount;                 ///< +88 Number of points in #path.
    PathPoint* path;               ///< +8C Points along a sustained note, NULL for others. Freed by StageData::Clear().
    float* ribbon[2];              ///< +90 The two strands of a scratch, #pathCount points of x, y, z each. NULL for others.
    float earlyStart;              ///< +98 A press from here to #early is a MISS. Before it the note does not react.
    float early;                   ///< +9C From here on a press is graded.
    float late;                    ///< +A0 End of the window. For a sustained note the end of the note.
    float lateEnd;                 ///< +A4 Until here the hit audio stays open after a hit.
    float missTime;                ///< +A8 #lateEnd, for a spin that of a hit after the last one.
    float tail;                    ///< +AC #late, for a spin that of a hit after the last one.
    float time;                    ///< +B0 When the note must be hit. Always a whole number.
    int frame;                     ///< +B4 #time as a frame number.
    int earlyFrame;                ///< +B8 Frame halfway between #early and #time. The control hints begin here.
    float appearTime;              ///< +BC When the target appears, never below 0.
    int appearFrame;               ///< +C0 #appearTime as a frame number.
    float finishTime;              ///< +C4 Four beats after #tail. After that it is not drawn.
    int finishFrame;               ///< +C8 #finishTime as a frame number.
    Vec3 position;                 ///< +CC Place on the path at #time.
    Vec3 offset;                   ///< +D8 From there to where the target starts.
    Vec3 tailPosition;             ///< +E4 Place on the path at #tail. For a note that does not last, #position.
    Rotation angle;                ///< +F0 Slides only: direction on the screen in degrees, yaw is the one to flick.
    float arcSpan;                 ///< +FC #arcSize brought into 0 to 1.
    float arcTurn;                 ///< +100 The whole swing as an angle in radians.
    /** +104 Pictures: 0 target, 1 MISS, 2 hit, from 3 on parts of the kind. A spin has three for every hit. */
    std::vector<class Sprite*> sprites;

    /** Makes a note without values. StageData::LoadNotes() fills it. The second address is the copy. */
    // EXTERN: GC471 0x00436e70 ??0Note@@QAE@XZ
    // EXTERN: GC471 0x004248c0 ??0Note@@QAE@ABU0@@Z
    Note();
    /** Frees the list of sprites, neither the sprites nor #path and #ribbon. */
    // EXTERN: GC471 0x00424c50
    ~Note();
    /**
     * The last point of #path that the song has passed.
     * @param now  Song time in ms.
     * @return Index of the point, -1 before the first one is passed.
     * @callers CTuneGameManager::UpdateFeedback()
     * @quirk The original uses -1 without a check. Our program takes the first point instead.
     */
    int PathIndex(int now) const;
    /**
     * Where the target and its line are.
     * @param part    How far the target has come: 0 at its start, 1 on the path.
     * @param[out] a  Where the target starts.
     * @param[out] b  Other end of the line: the place on the path, or the target itself if it swings.
     * @param[out] c  Where the target is now.
     * @callers StageData::Prepare(), CTuneGameManager::DrawNotes()
     */
    void Ends(float part, Vec3& a, Vec3& b, Vec3& c) const;
};
