/**
 * @file
 * Timing for the player's own screen and loudspeakers.
 *
 * The cabinet has two settings for that in `system.cfg`: how far the music runs ahead of the chart (`GameTimeOffset`),
 * and how far the judge's clock is from it (`JudgTimeOffset`). The PC edition moves these two and nothing else. Windows,
 * scores and the chart stay the same. With both delays at 0, as at first, the values are exactly the arcade's.
 */
#pragma once
#include <vector>
namespace pc {
/** What the player has measured or set, in milliseconds. */
struct Delays {
    int sound,                     ///< From the moment a sound is played to the press of somebody who follows it.
        picture;                   ///< The same for the picture.
};
constexpr int kMostDelay=300;      ///< The largest delay that can be set.
/** The delays as they are set. */
Delays delays();
/** Sets and keeps the delays. They count from the next song on. */
void setDelays(Delays d);
/** Gives the game its two settings. Once after `system.cfg` was read, and after every change. */
void applyDelays();
/** What some presses say about a delay. */
struct Verdict {
    bool clear;                    ///< Enough presses, and close enough together.
    int delay,                     ///< The delay in milliseconds, 0 to #kMostDelay.
        spread;                    ///< Half of the presses are at most this far from it.
};
/**
 * Works out the delay from presses that follow a beat: the median, so that a few bad ones do not matter.
 * @param presses  How far each press was behind the nearest beat, in milliseconds. Negative before it.
 * @return The answer.
 */
Verdict judgeDelay(std::vector<double> presses);
/** Opens the page with the two delays. */
void openTiming();
}
