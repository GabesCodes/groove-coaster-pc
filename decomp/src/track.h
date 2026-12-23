/**
 * @file
 * Lines and bands along the course.
 *
 * All of them go through the line buffer of `draw.h`, which holds 4096 points. Times are song times in ms, colors RGBA
 * with red in the highest byte. The color runs from `first` at the start time to `second` at the end time.
 */
#pragma once
#include "view.h"
#include "draw.h"

/**
 * How far a time is between two others.
 * @param time   The time.
 * @param start  Gives 0, and so does everything before it.
 * @param end    Gives 1, and so does everything after it.
 * @return 0 to 1.
 * @callers DrawPath(), SaveLine(), CTuneGameManager::DrawPair(), CTuneGameManager::DrawBand()
 */
float PartOf(float time, float start, float end);
/**
 * Draws a part of the path, as a line of one pixel or as a band turned to the camera.
 *
 * A band that needs 4096 points or more is not drawn at all. A line is cut off there.
 * @param stage       The chart. NULL draws nothing.
 * @param ahead       Not used.
 * @param camera      From the world to the camera.
 * @param projection  From the camera to the screen.
 * @param start       Beginning, in ms.
 * @param end         End, in ms.
 * @param first       RGBA color at the beginning.
 * @param second      RGBA color at the end.
 * @param x           Added to every point.
 * @param y           Added to every point.
 * @param z           Added to every point.
 * @param width       Width of the band, or -1 for a line.
 * @callers CTuneGameManager::DrawTrack()
 */
void DrawPath(StageData* stage, const Vec3* ahead, const D3DXMATRIX* camera, const D3DXMATRIX* projection, float start, float end, int first, int second, float x, float y, float z, float width);
// The line between two times, kept for drawing it more than once.
/**
 * Works out a part of the path and keeps it for DrawSavedLine(). For the lines of the other players of a linked game.
 * @param stage  The chart. NULL keeps what was there.
 * @param ahead  Direction in which the camera looks. Only for a band.
 * @param start  Beginning, in ms.
 * @param end    End, in ms.
 * @param width  Width of a band, or -1 for a line of one pixel. The only caller passes -1.
 * @callers CTuneGameManager::DrawStage()
 */
void SaveLine(StageData* stage, const Vec3* ahead, float start, float end, float width);
/**
 * Draws what SaveLine() has kept.
 * @param stage   The chart. NULL draws nothing.
 * @param matrix  From the world to the screen.
 * @param first   RGBA color at the beginning.
 * @param second  RGBA color at the end.
 * @param x       Added to every point.
 * @param y       Added to every point.
 * @param z       Added to every point.
 * @param width   Must be the same as for SaveLine().
 * @callers CTuneGameManager::DrawStage()
 */
void DrawSavedLine(StageData* stage, const D3DXMATRIX* matrix, int first, int second, float x, float y, float z, float width);

// Widths used by the bright sustained lines.
/** Width of the line of a hold, 0.25. It gets 0.1 wider on the beat. */
// GLOBAL: GC471 0x006e8f08
extern const float kLineWidth;
/** Where the two bands of a dual hold begin, 0.2 from the path. */
// GLOBAL: GC471 0x006e8f0c
extern const float kPairInner;
/** Where they end, 0.5 from the path. */
// GLOBAL: GC471 0x006e8f10
extern const float kPairOuter;
