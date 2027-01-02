/**
 * @file
 * Included in front of every decompiled file of the arcade program by the compiler option `/FI`, and by `flow.hpp`.
 *
 * It brings the headers that the old compiler's library included by itself, and puts our own functions in the place of
 * some that Windows has.
 */
#pragma once
/** Lets the original's `sprintf` and its relatives compile without warnings. */
#define _CRT_SECURE_NO_WARNINGS
/**
 * Switches on the small differences that our programs need. They are marked in `decomp/src`, most of them where the
 * original can crash.
 */
#define PORT_FILES
#include <windows.h>
#include <d3d9.h>
#include <algorithm>
#include <cmath>
#include <deque>
#include <list>
#include <map>
#include <new>
#include <string>
#include <vector>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace std {
/**
 * The original's `std::random_shuffle()`, which the current library no longer has. The order depends on `rand()`, so
 * it is copied exactly.
 * @param first  First element. The iterators need random access.
 * @param last   Behind the last one.
 */
template<class It> void random_shuffle(It first,It last){
    unsigned long index=2;
    for(It next=first;next!=last&&++next!=last;++index){
        unsigned long most=RAND_MAX,random=rand()&RAND_MAX;
        for(;most<index&&most!=~0ul;most=most<<15|RAND_MAX)random=random<<15|RAND_MAX;
        std::iter_swap(next,first+random%index);
    }
}
}
#include <shlwapi.h>
/**
 * `PathFileExistsA()` for the game: looks in our own data folders. In `files.cpp`.
 * @param path  The original's name, `data/...`.
 * @return Not 0 when the file is there.
 */
int gameFileExists(const char* path);
/** Sends the game's question to gameFileExists(). */
#define PathFileExistsA gameFileExists

/**
 * Milliseconds for the game, instead of Windows' own clocks. In `main.cpp`.
 *
 * With `--fast` every frame lasts a sixtieth of a second, however quickly it is done.
 */
unsigned long gameTime();
/** Sends the game's question to gameTime(). */
#define timeGetTime gameTime
/** Sends the game's question to gameTime(). */
#define GetTickCount gameTime

#include <process.h>
/**
 * `_beginthreadex()` for the game: also remembers the thread, because quitting has to wait for it. In `engine.cpp`.
 *
 * `run` is what the thread does.
 * @param security  As for `_beginthreadex()`, like the rest.
 * @param stack     Size of its stack in bytes, 0 for the usual one.
 * @param argument  Given to `run`.
 * @param flags     0 starts it at once.
 * @param[out] id   Its id. May be NULL.
 * @return The thread's handle, which the caller has to close, or 0 when it failed.
 */
uintptr_t startWorker(void* security,unsigned stack,unsigned (__stdcall* run)(void*),void* argument,unsigned flags,unsigned* id);
#ifdef PC_EDITION
#include "../pc/wayback.hpp"
#include "../pc/courses.hpp"
#include "../pc/faces.hpp"
#include "../pc/finder.hpp"
#include "../pc/free_play.hpp"
#include "../pc/missions.hpp"
#include "../pc/choices.hpp"
#include "../pc/quick.hpp"
#include "../pc/song.hpp"
#include "../pc/favorites.hpp"
#include "../pc/sticks.hpp"
#include "../pc/ownlist.hpp"
#endif
#ifndef PORT_FLOW
/** Sends the game's call to startWorker(). Not for our own files: `std::thread` uses the same function. */
#define _beginthreadex startWorker
#endif
/** Tells Windows that the display is in use. In `engine.cpp`. */
void keepDisplayOn();
/**
 * Replaces the original's trick to keep the display on: it presses the space bar at every song. Here that would type
 * into other programs, and space is a button of the game.
 */
#define keybd_event(key,scan,flags,extra) keepDisplayOn()
