/**
 * @file
 * One song without the rest of the program: the decompiled chart loader, judge and score, for tests that compare them
 * with the original in the emulator. `trace_judge.cpp` and `trace_stage.cpp` use it.
 *
 * The game's classes stand in the namespace `original`. The standard headers come first: when the game's files include
 * them again inside the namespace, nothing happens. What the classes ask of the rest of the game is answered by
 * original::Context.
 */
#pragma once
/** Switches on the small differences that a program of today needs. They are marked in `decomp/src`. */
#define PORT_FILES
/** Only the song itself: input and settings come from `song.cpp`. */
#define SONG_ONLY
/** Keeps `min` and `max` of `windows.h` away. */
#define NOMINMAX
#include <windows.h>
#include <d3d9.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <deque>
#include <list>
#include <map>
#include <math.h>
#include <memory>
#include <new>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "../../port/library.hpp"
/** The decompiled classes, and what takes the place of the rest of the game. */
namespace original {
#include "../src/score.h"

/**
 * The boosters as the judge asks for them, in the place of the game's input class.
 *
 * The original keeps many frames. The judge only asks for this frame and for two frames earlier (`005D2E50`).
 */
struct Buttons:InputSet {
    unsigned level=0,              ///< What is held: bit 0 to 4 up, down, left, right and button of the left booster,
                                   ///< 5 to 9 those of the right one.
        pressed=0;                 ///< What was newly pressed in this frame, by the same bits.
    int frame=-100000;             ///< The frame that #level belongs to. Far below 0 before the first.
    std::array<std::pair<int,unsigned>,2> past{{{-200000,0},{-200000,0}}}; ///< The two frames before: number and #level.
    std::array<int,10> began{};    ///< Frame in which each button was last pressed, by bit.
    /** What was held in a frame. 0 for one that is too long ago. */
    unsigned at(int when)const;
    /** Goes on to the next frame, in which `next` is held. */
    void set(int when,unsigned next);
};
/** What the global functions of the game, such as `Options()` and `Config()`, answer for a Song. */
struct Context {
    std::unique_ptr<StageData> stage; ///< The chart.
    std::unique_ptr<Judge> judge;  ///< The judge.
    std::unique_ptr<ScoreState> score; ///< The score and the gauge.
    StageSet stages{};             ///< For `Stages()`. Has no content, its functions look here.
    PlayOptions options{};         ///< The current game: difficulty and item. The rest is 0.
    JudgeConfig config;            ///< The settings of `system.cfg`. Only those that count for a song are set, else 0.
    TestConfig test;               ///< The settings of `debug.cfg`, in the same way.
    ScoreRule rule{};              ///< The operator's settings. All 0.
    ItemData item{};               ///< The avatar's row. Only its two numbers for the gauge are set, 100 percent each.
    DisplayConfig display;         ///< The settings of `score.cfg`. All 0.
    int difficulty=0;              ///< 0 Simple, 1 Normal, 2 Hard, 3 Extra.
    ViewPoint view{};              ///< The camera, all 0. Only effects read it.
    Vec3 before{},                 ///< The avatar's place one frame ago, in the same way.
        here{};                    ///< The avatar's place.
};
}

/** The three files of a chart. The second and third are empty when the song has none. */
struct ChartFiles {
    library::Bytes chart,          ///< `<name>.dat`.
        extension,                 ///< `<name>_ext.dat`, the second lane.
        clip;                      ///< `<name>_clip.dat`.
};
/** One chart of the song list. */
struct Chart {
    int song,                      ///< Song id.
        difficulty;                ///< 0 to 3.
    std::string name;              ///< Name of its files in `stage`.
    /** Reads its files. Throws `std::runtime_error` if the chart itself is missing. */
    ChartFiles files()const;
};
/** All charts of the installed `boot/stage_param.dat`, by song id and difficulty. Throws if it is damaged. */
std::vector<Chart> charts();

/** One song. There can be only one at a time. */
class Song {
public:
    /** Loads a chart and prepares its notes. Throws `std::runtime_error` if the chart is cut short. */
    Song(const ChartFiles& files,int difficulty,int item);
    /** Frees it. */
    ~Song();
    /** Makes judge and score, before the first step(). */
    void begin();
    /** Judges one frame, 60 a second. `level` is what is held, as Buttons::level, `now` the song's time in ms. */
    void step(int now,int frame,unsigned level);
    original::Context context;     ///< The chart, and judge and score after begin().
private:
    original::Buttons buttons;     ///< The boosters.
};
