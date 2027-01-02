/**
 * @file
 * The memory that the editor of custom songs shares with a hidden copy of the game, `gc471_pc.exe --live NAME`. The copy shows the song that is
 * being made at any moment that the editor asks for, with the game's own code, and puts the picture into this memory. See `port/pc/live.hpp`.
 */
#pragma once
#include <windows.h>
namespace custom {
constexpr LONG kLiveMark=0x3156494c;   ///< Value of Live::mark.
constexpr int kLiveWide=720,           ///< Width of the picture.
    kLiveHigh=1280;                    ///< Its height.
/** What the copy does. */
enum LiveState {LIVE_STARTS,           ///< It starts, or loads a chart. The last picture stays.
    LIVE_SHOWS,                        ///< It shows the chart Live::loaded.
    LIVE_FAILED                        ///< The chart cannot be shown.
};
/** The shared memory. */
struct Live {
    LONG mark,                         ///< #kLiveMark.
        size;                          ///< Size of this struct, so that programs of different builds do not misunderstand each other.
    // ---- The editor writes
    volatile LONG stop,                ///< The copy ends.
        wanted,                        ///< Number of the chart that is in the file. One more for each change.
        level,                         ///< Its difficulty.
        frame,                         ///< Frame of the song that is to be seen, 60 a second.
        plays;                         ///< The song is running, so notes are hit and sparks fly.
    // ---- The copy writes
    volatile LONG state,               ///< A #LiveState.
        loaded,                        ///< Number of the chart that it has read.
        shown,                         ///< Frame that #picture shows.
        picture,                       ///< Count of pictures. The last one is in pixels[picture % 3]. 0 before the first.
        last;                          ///< The last frame of the song.
    LONG spare[20];                    ///< For later.
    unsigned pixels[3][kLiveWide*kLiveHigh]; ///< Pictures, blue first, from top to bottom.
};
}
