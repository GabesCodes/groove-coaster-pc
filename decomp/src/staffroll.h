/**
 * @file
 * The staff roll: groups of text lines that appear over some songs. SubtitleSet and Subtitle are declared in `signs.h`.
 *
 * SongData::kind says whether a song has one: 2, 4, 8, 9 and 10 have the staff rolls 1 to 5. CTuneGameManager::Run()
 * passes that number to SubtitleSet::Start(). The texts are in `data/staffroll.cfg`, `staffroll2.cfg` and so on, with
 * other files for some versions outside Japan.
 *
 * A file begins with two numbers: `enable` (0 switches the staff roll off) and `line_space` (pixels between lines).
 * Then follow the tables `group0`, `group1` and so on without a gap. The first number that is missing ends the list.
 *
 * | Value in a group | Meaning |
 * |---|---|
 * | `type` | Subtitle::kind. Every type is drawn the same way |
 * | `start_time`, `end_time` | When the lines appear and vanish, in ms of song time |
 * | `center_pos` | Middle of the whole group on the screen, x and y in pixels |
 * | `font_height` | Height of a line in pixels |
 * | `font_color` | Red, green and blue, 0 to 255 |
 * | `strings` | The lines. An empty one is left out, one with a space leaves room |
 *
 * The files are read with `config.h`, where a value can be a table of values.
 */
#pragma once
#include "signs.h"
#include "config.h"



