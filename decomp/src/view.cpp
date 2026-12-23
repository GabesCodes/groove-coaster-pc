/**
 * @file
 * Clock and camera of the song. The class is described in `view.h`.
 */
#include "view.h"
#include "judge.h"
#include <windows.h>

// FUNCTION: GC471 0x0063f9e0
void CTuneGameManager::UpdateFrame()
{
    float span = 1000.0f / 60.0f;
    int now = (int)((frame + frameOffset) * span);
    int indexId = stage->TempoIndex(now);
    int tempoId = stage->tempos[indexId];
    float length = 60000.0f / tempoId;
    step = span;
    time = (float)now;
    beat = length;
    swing = (float)((int)((now - stage->tempoTimes[indexId]) / length * 2000.0f) % 2000 - 1000);
    swing = abs(swing) / 1000.0f;
    beatPart = (int)((now - stage->tempoTimes[indexId]) / length * 2000.0f) % 2000 / 2000.0f;
    slowPart = (int)((now - stage->tempoTimes[indexId]) / 2 / length * 2000.0f) % 2000 / 2000.0f;
    beatRest = 1.0f - beatPart;
    before = stage->PositionAt(max(0, (int)(time - span)));
    here = stage->PositionAt((int)time);
    view = stage->ViewAt((int)time, true);
    target.Set(view.target);
    ahead.Set(view.target);
    ahead.Subtract(view.eye);
    ahead.Normalize();
    camera.View(view);
    projection = Projection(view, zoom);
    world.Identity();
    screen.Orthographic(0.0f, (float)ScreenWidth(), (float)ScreenHeight(), 0.0f, 0.0f, 1000.0f);
    facing = camera;
    facing.Transpose();
    facing.m[0][3] = 0.0f;
    facing.m[1][3] = 0.0f;
    facing.m[2][3] = 0.0f;
    facing.m[3][0] = 0.0f;
    facing.m[3][1] = 0.0f;
    facing.m[3][2] = 0.0f;
    facing.m[3][3] = 1.0f;
    switch (Options()->itemMode) {
    case 6:
        projection.m[0][1] *= -1.0f;
        projection.m[1][1] *= -1.0f;
        projection.m[2][1] *= -1.0f;
        projection.m[3][1] *= -1.0f;
        screen.m[0][1] *= -1.0f;
        screen.m[1][1] *= -1.0f;
        screen.m[2][1] *= -1.0f;
        screen.m[3][1] *= -1.0f;
    case 4:
        projection.m[0][0] *= -1.0f;
        projection.m[1][0] *= -1.0f;
        projection.m[2][0] *= -1.0f;
        projection.m[3][0] *= -1.0f;
        screen.m[0][0] *= -1.0f;
        screen.m[1][0] *= -1.0f;
        screen.m[2][0] *= -1.0f;
        screen.m[3][0] *= -1.0f;
        break;
    }
}

// FUNCTION: GC471 0x0043b860
ViewPoint& CTuneGameManager::View()
{
    return view;
}

// FUNCTION: GC471 0x0044e8f0
Vec3& CTuneGameManager::Before()
{
    return before;
}

// FUNCTION: GC471 0x0043ccd0
Vec3& CTuneGameManager::Here()
{
    return here;
}
