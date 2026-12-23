/**
 * @file
 * The version of the game by country, and the code page of its texts.
 *
 * The lists that need both are in `catalog.h`. `params.cpp` loads them.
 */
#pragma once
#include "catalog.h"

/**
 * The version of the game: 0 Japan, 1 the "rtm" version, 2 the "gc2" version.
 *
 * Every version but Japan is in English and has only the songs with SongData::overseas. The names of 1 and 2 come
 * from their files, such as `data/staffroll2_gc2.cfg`. The original reads the number from the registry value
 * `Country` of the cabinet when it starts. Our program always answers 2 (`port/flow/views.cpp`).
 */
// EXTERN: GC471 0x0063bb40
int Region();
/**
 * Converts a text from UTF-8 to #kCodePage.
 * @param text  The text, made with `new[]`. Freed here, so do not use it again.
 * @return The converted text, made with `new[]`. The caller frees it.
 * @callers CTuneGameParamManager::Load()
 */
char* LocalText(char* text);

/**
 * The code page of texts in memory, which are not UTF-8.
 *
 * The original takes whatever Windows is set to, 0 (`CP_ACP`). A cabinet has a Japanese Windows, so our program always
 * takes Shift-JIS, 932.
 */
#ifdef PORT_FILES
const unsigned kCodePage = 932;    // the arcade machine runs a Japanese Windows
#else
const unsigned kCodePage = 0;      // CP_ACP
#endif
