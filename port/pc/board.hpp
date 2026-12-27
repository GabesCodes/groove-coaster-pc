/**
 * @file
 * What a running game and its hidden copies tell each other: a piece of memory that both see, one for each copy.
 *
 * Every number has one writer. The running game never waits for a copy: it writes how far its own song is, and takes the picture of
 * the frame that it wants, or the one before. A copy that is late, hangs or has crashed only means that no newer picture comes.
 */
#pragma once
#include <windows.h>
namespace pc {
/** What a copy is doing. */
enum CopyState {COPY_STARTING,     ///< The program starts.
    COPY_READY,                    ///< It waits for a song.
    COPY_LOADING,                  ///< It loads a song.
    COPY_PLAYING,                  ///< The song runs.
    COPY_DONE,                     ///< The song is over, or was stopped.
    COPY_FAILED                    ///< It cannot play this, see the copy's log.
};
constexpr int kPictures=6,         ///< Places for pictures: one is looked at, one is drawn, one is spare, and #kAhead wait for their turn.
    kAhead=3,                      ///< Frames that a copy works ahead, so that every frame has its picture in time.
    kStreamRoom=256*1024;          ///< Bytes for the play. The longest song with a change in every frame needs less.
/** The memory. Only whole numbers, which arrive whole. */
struct Board {
    unsigned mark;                 ///< #kBoardMark.
    LONG size;                     ///< Its size, so that two versions of the program do not mistake each other.
    // ---- written by the running game
    volatile LONG order,           ///< Counts the songs. 0 before the first one.
        stop,                      ///< This song shall stop, or an earlier one.
        song,                      ///< The song, for the player of the demo. A play has its own.
        difficulty,                ///< See #song.
        demo,                      ///< Not 0: there is no play, and the game's own demo player plays.
        frame,                     ///< The frame that the running game's song has reached. -1 before it begins.
        behind,                    ///< So many frames the friend is shown behind that.
        width,                     ///< Size of the picture that is wanted. 0 for none.
        height,                    ///< See #width.
        pixels,                    ///< Not 0: pictures shall go through memory in any case.
        inUse,                     ///< The picture that is being shown now. -1 for none.
        written,                   ///< Bytes of #stream that are there.
        complete;                  ///< Not 0: no more will come.
    // ---- written by the copy
    volatile LONG state,           ///< A #CopyState.
        about,                     ///< The #order that this and the following are about.
        reached,                   ///< The frame that its song has reached.
        shows[kPictures],          ///< The frame that each picture shows. -1 for one that is not finished.
        made,                      ///< Counts the sets of pictures: a new one for every other size.
        madeWidth,                 ///< Size of the pictures.
        madeHeight,                ///< See #madeWidth.
        shared,                    ///< Not 0: they lie on the graphics card, see #handles. 0: in the memory with `-pictures` in its name.
        handles[kPictures],        ///< Direct3D's names for them.
        wrong,                     ///< Checks of the play that did not agree.
        right;                     ///< And those that did.
    volatile BYTE stream[kStreamRoom]; ///< The play, see `plays.hpp`.
};
constexpr unsigned kBoardMark=0x4c504347; ///< The first number of a Board.
}
