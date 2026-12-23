/**
 * @file
 * Draws a frame of the song: the background patterns, the models in fog, and the order of everything. See `view.h`.
 *
 * The small functions at the top belong to classes of `vector.h` and `stage.h`.
 */
#include <math.h>
#include <windows.h>
#include "track.h"
#include "avatar.h"
#include "judge.h"
#include "setup.h"

/**
 * The present RouteKey has its own fog. Set by CTuneGameManager::DrawScenery(), read by CTuneGameManager::DrawStage().
 */
extern bool forceFog;

/**
 * An RGBA color of a chart as an ARGB color for Direct3D.
 * @param c  The color.
 */
#define ARGB_OF(c) D3DCOLOR_ARGB((c) & 0xff, ((c) & 0xff000000) >> 24, ((c) & 0xff0000) >> 16, ((c) & 0xff00) >> 8)

/**
 * Draws background pattern 7, see `patterns.cpp`.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beatRest  1 on the beat, falling to 0 before the next.
 */
void DrawPattern7(int color, float time, float beatRest);
/**
 * Draws background pattern 6, see `patterns.cpp`.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 */
void DrawPattern6(int color, float time);
/**
 * Draws background pattern 4, see `patterns.cpp`.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beatRest  1 on the beat, falling to 0 before the next.
 */
void DrawPattern4(int color, float time, float beatRest);
/**
 * Draws background pattern 2, see `patterns.cpp`.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beat      Length of a beat, in ms.
 */
void DrawPattern2(int color, float time, float beat);
/**
 * Draws background pattern 1, see `patterns.cpp`.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beat      Length of a beat, in ms.
 */
void DrawPattern1(int color, float time, float beat);
/**
 * Draws background pattern 3, see `patterns.cpp`.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beat      Length of a beat, in ms.
 * @param beatRest  1 on the beat, falling to 0 before the next.
 * @param stage     The chart, for the direction of the path.
 * @param camera    From the world to the camera.
 * @param screen    From pixels to the screen.
 * @param world     Changes nothing, CTuneGameManager::world.
 */
void DrawPattern3(int color, float time, float beat, float beatRest, StageData* stage, Matrix camera, Matrix screen, Matrix world);
/**
 * Draws background pattern 5, see `patterns.cpp`.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beatRest  1 on the beat, falling to 0 before the next.
 */
void DrawPattern5(int color, float time, float beatRest);

// FUNCTION: GC471 0x0043b500
void Matrix::PlaceAt(const Vec3& by)
{
    Translation(by.x, by.y, by.z);
}

// FUNCTION: GC471 0x0043b540
void Matrix::ScaleTo(const Vec3& by)
{
    Scaling(by.x, by.y, by.z, 1.0f);
}

// FUNCTION: GC471 0x0043b580
void Color::Tint(const Color& other)
{
    r *= other.r;
    g *= other.g;
    b *= other.b;
    a *= other.a;
}

// FUNCTION: GC471 0x005dcf60
void ModelPose::DrawInstances(const D3DXMATRIX* world)
{
    if (model == NULL) {
        return;
    }
    for (int i = 0; i < model->groupCount; i++) {
        GroupBuffers* buffers = &groupBuffers[i];
        unsigned* countsNo = (unsigned*)buffers->linePoints;
        MeshGroup* group = &model->groups[i];
        if (buffers->lineCount == 0) {
            // no lines
        } else if (group->jointCount > 0) {
            DrawIndexed(world, buffers->lineVertices, buffers->lineIndices, buffers->lineCount, &color, D3DPT_LINELIST);
        } else {
            IDirect3DVertexBuffer9* vertices;
            IDirect3DIndexBuffer9* indices;
            int countNo = model->Instance(i, &vertices, &indices);
            DrawInstance(world, vertices, indices, countNo, (const D3DCOLORVALUE*)&color, D3DPT_LINELIST);
        }
    }
}

// FUNCTION: GC471 0x005df050
Rotation& Rotation::operator*=(float by)
{
    yaw *= by;
    pitch *= by;
    roll *= by;
    return *this;
}

// FUNCTION: GC471 0x005df090
Rotation& Rotation::operator-=(const Rotation& other)
{
    yaw -= other.yaw;
    pitch -= other.pitch;
    roll -= other.roll;
    return *this;
}

// FUNCTION: GC471 0x005df130
Rotation& Rotation::operator=(const Rotation& other)
{
    yaw = other.yaw;
    pitch = other.pitch;
    roll = other.roll;
    return *this;
}

// FUNCTION: GC471 0x005df0e0
Rotation& Rotation::operator+=(const Rotation& other)
{
    yaw += other.yaw;
    pitch += other.pitch;
    roll += other.roll;
    return *this;
}

// FUNCTION: GC471 0x00643440
bool CTuneGameManager::OnScreen(const Vec3& point, const Matrix& matrix, float limit, Vec3* projected)
{
    Vec4 thePlace;
    thePlace.Place(point.x, point.y, point.z, 1.0f);
    thePlace.Transform(matrix);
    float depthNo = abs(thePlace.w);
    thePlace.x /= depthNo;
    thePlace.y /= depthNo;
    thePlace.z /= depthNo;
    bool inXId = (abs(thePlace.x) <= limit) ? true : false;
    bool curInY = (abs(thePlace.y) <= limit) ? true : false;
    bool inZ = (thePlace.w >= 1.0f && thePlace.w <= 1000.0f) ? true : false;
    if (projected != NULL) {
        projected->Take(thePlace);
    }
    return (inXId && curInY && inZ) ? true : false;
}

// FUNCTION: GC471 0x00643570
void CTuneGameManager::PropMatrix(Matrix* matrix, Prop* prop, float time)
{
    Vec3 positionId = prop->position;
    Vec3 size = prop->size;
    Rotation angleNo(prop->angle);
    Matrix move;
    move.PlaceAt(positionId);
    matrix->Copy(move);
    {
        float movePartNo = 0.0f;
        int moveIndex = stage->PropIndex((int)time, prop->moveCount, prop->moveTimes, &movePartNo);
        if (moveIndex >= 0) {
            Vec3 offset = prop->moves[moveIndex];
            if (movePartNo > 0.0f && moveIndex + 1 < prop->moveCount) {
                Vec3 nextOffset = prop->moves[moveIndex + 1];
                nextOffset -= prop->moves[moveIndex];
                nextOffset *= movePartNo;
                offset += nextOffset;
            }
            move.PlaceAt(offset);
            matrix->Multiply(move);
        }
    }
    Matrix curTurn;
    if (angleNo.yaw != 0.0f || angleNo.pitch != 0.0f || angleNo.roll != 0.0f) {
        curTurn = angleNo.ToMatrix();
        matrix->Multiply(curTurn);
    }
    {
        float turnPart = 0.0f;
        int tmpTurnIndex = stage->PropIndex((int)time, prop->turnCount, prop->turnTimes, &turnPart);
        if (tmpTurnIndex >= 0.0f) {
            angleNo.Set(prop->turns[tmpTurnIndex]);
            if (turnPart > 0.0f && tmpTurnIndex + 1 < prop->turnCount) {
                Rotation nextAngle(prop->turns[tmpTurnIndex + 1]);
                nextAngle -= prop->turns[tmpTurnIndex];
                nextAngle *= turnPart;
                angleNo += nextAngle;
            }
            curTurn = angleNo.ToMatrix();
            matrix->Multiply(curTurn);
        }
    }
    Matrix grow;
    if (size.x != 0.0f || size.y != 0.0f || size.z != 0.0f) {
        grow.ScaleTo(size);
        matrix->Multiply(grow);
    }
    {
        float scalePart = 0.0f;
        int scaleIndexNo = stage->PropIndex((int)time, prop->scaleCount, prop->scaleTimes, &scalePart);
        if (scaleIndexNo >= 0) {
            Vec3 scale = prop->scales[scaleIndexNo];
            if (scalePart > 0.0f && scaleIndexNo + 1 < prop->scaleCount) {
                Vec3 nextScale = prop->scales[scaleIndexNo + 1];
                nextScale -= prop->scales[scaleIndexNo];
                nextScale *= scalePart;
                scale += nextScale;
            }
            grow.ScaleTo(scale);
            matrix->Multiply(grow);
        }
    }
}

// FUNCTION: GC471 0x00643a20
void CTuneGameManager::PropColor(Color* color, Prop* prop, float time)
{
    *color = prop->tint;
    float partNo = 0.0f;
    int index = stage->PropIndex((int)time, prop->colorCount, prop->colorTimes, &partNo);
    if (index >= 0) {
        *color = prop->colors[index];
        if (partNo > 0.0f && index + 1 < prop->colorCount) {
            Color next(prop->colors[index + 1]);
            next -= prop->colors[index];
            next *= partNo;
            *color += next;
        }
    }
}

// FUNCTION: GC471 0x00643be0
bool CTuneGameManager::BoxOnScreen(const Vec3& low, const Vec3& high, const Matrix& matrix)
{
    Vec3 corners[8] = {
        {high.x, high.y, high.z}, {low.x, high.y, high.z}, {high.x, low.y, high.z}, {low.x, low.y, high.z},
        {high.x, high.y, low.z}, {low.x, high.y, low.z}, {high.x, low.y, low.z}, {low.x, low.y, low.z}
    };
    float minX = 3.40282e38f;
    float maxX = -3.40282e38f;
    float minY = 3.40282e38f;
    float maxY = -3.40282e38f;
    float minZ = 3.40282e38f;
    float maxZ = -3.40282e38f;
    for (int i = 0; i < 8; i++) {
        Vec3 theCorner = corners[i];
        Vec3 pointNo;
        if (OnScreen(theCorner, matrix, 1.0f, &pointNo)) {
            return true;
        }
        minX = min(minX, pointNo.x);
        maxX = max(maxX, pointNo.x);
        minY = min(minY, pointNo.y);
        maxY = max(maxY, pointNo.y);
        minZ = min(minZ, pointNo.z);
        maxZ = max(maxZ, pointNo.z);
    }
    if ((minZ >= 0.0f && maxZ >= 0.0f) || minZ * maxZ < 0.0f) {
        float leftNo = abs(minX);
        float right = abs(maxX);
        if (minX * maxX < 0.0f || (leftNo < 1.0f && right < 1.0f) || ((leftNo <= 1.0f || right <= 1.0f) && (leftNo >= 1.0f || right >= 1.0f))) {
            float bottom = abs(minY);
            float topId = abs(maxY);
            if (minY * maxY < 0.0f || (bottom < 1.0f && topId < 1.0f) || ((bottom <= 1.0f || topId <= 1.0f) && (bottom >= 1.0f || topId >= 1.0f))) {
                return true;
            }
        }
    }
    return false;
}

// FUNCTION: GC471 0x00644000
void CTuneGameManager::DrawProps(float time)
{
    int drawn = 0;
    unsigned column = (unsigned)(time / step);
    Vec3 towardNo = view.eye;
    towardNo -= view.target;
    towardNo.Normalize();
    towardNo *= 0.01f;
    float fadeId = 1.0f;
    if (stage->finish * 1000.0f < this->time) {
        float ending = (this->time - stage->finish * 1000.0f) / 100.0f;
        ending = max(0.0f, min(1.0f, 1.0f - ending));
        fadeId *= ending;
    }
    for (int i = 0; i < stage->propCount; i++) {
        Prop* prop = &stage->props[i];
        bool listedNo = false;
        if (stage->hasFlags == true && column < (unsigned)stage->flagColumns) {
            if (stage->flags[i][column] == 0) {
                continue;
            }
            listedNo = true;
        }
        if (prop->HasModel()) {
            float showFadeId = 1.0f;
            float thePart = 0.0f;
            int showId = stage->PropIndex((int)time, prop->showCount, prop->showTimes, &thePart);
            if (showId >= 0) {
                bool shown = prop->shows[showId];
                if (showId + 1 < prop->showCount && shown != prop->shows[showId + 1] && prop->showTimes[showId + 1].blend) {
                    PropTime* next = &prop->showTimes[showId + 1];
                    if (time + 250.0f >= next->time) {
                        shown = true;
                        showFadeId = max(0.0f, (next->time - time) / 250.0f);
                        if (prop->shows[showId + 1]) {
                            showFadeId = 1.0f - showFadeId;
                        }
                    }
                }
                if (!shown) {
                    continue;
                }
            }
            bool oneVisible = false;
            Color color;
            Color theOwn;
            if (prop->parent != NULL) {
                PropColor(&color, prop->parent, time);
                PropColor(&theOwn, prop, time);
                color.Tint(theOwn);
            } else {
                PropColor(&color, prop, time);
            }
            if (!prop->staysAtEnd) {
                color.a *= fadeId;
            }
            color.a *= showFadeId;
            if (color.a <= 0.0f) {
                continue;
            }
            Matrix place;
            Matrix ownPlace;
            if (prop->parent != NULL) {
                PropMatrix(&place, prop->parent, time);
                PropMatrix(&ownPlace, prop, time);
                place.Multiply(ownPlace);
            } else {
                PropMatrix(&place, prop, time);
            }
            Matrix whole = projection;
            whole.Multiply(camera);
            whole.Multiply(place);
            if (listedNo != true) {
                if (BoxOnScreen(prop->low, prop->high, whole)) {
                    oneVisible = true;
                }
                if (!oneVisible) {
                    continue;
                }
            }
            SetWorld(GetDevice(), (const D3DXMATRIX*)&place, 0);
            D3DXMATRIX transformId;
            D3DXMatrixMultiply(&transformId, (const D3DXMATRIX*)&place, (const D3DXMATRIX*)&camera);
            D3DXMatrixMultiply(&transformId, &transformId, (const D3DXMATRIX*)&projection);
            prop->color.Set(color);
            if (prop->pulses) {
                HsvColor hsv;
                hsv.FromRgb((int)(color.r * 255.0f), (int)(color.g * 255.0f), (int)(color.b * 255.0f));
                hsv.saturation = hsv.saturation * swing * 0.5f + hsv.saturation * 0.5f;
                hsv.value = hsv.value * 0.6f + hsv.value * swing * 0.4f;
                hsv.ToRgb();
                prop->color.Place(hsv.r / 255.0f, hsv.g / 255.0f, hsv.b / 255.0f, color.a);
            }
            if (!prop->instanced) {
                prop->Draw(&transformId);
            } else {
                prop->DrawInstances(&transformId);
            }
            drawn++;
        }
    }
    FlushModels();
}

// FUNCTION: GC471 0x00644710
void CTuneGameManager::DrawPattern(int kind, int color)
{
    switch (kind) {
    case 1:
        DrawPattern1(color, time, beat);
        break;
    case 2:
        DrawPattern2(color, time, beat);
        break;
    case 3:
        DrawPattern3(color, time, beat, beatRest, stage, camera, screen, world);
        break;
    case 4:
        DrawPattern4(color, time, beatRest);
        break;
    case 5:
        DrawPattern5(color, time, beatRest);
        break;
    case 6:
        DrawPattern6(color, time);
        break;
    case 7:
        DrawPattern7(color, time, beatRest);
        break;
    }
}

// FUNCTION: GC471 0x006448a0
void CTuneGameManager::DrawPatterns(float time)
{
    int index = stage->EventIndex((int)time);
    if (index < 0) {
        return;
    }
    EventKey* key = &stage->eventKeys[index];
    int curKind = key->kind;
    int color = key->color;
    int alpha = color & 0xff;
    float fadeInfo = beat;
    if (this->time - stage->eventTimes[index] < fadeInfo) {
        alpha = (int)(alpha * ((this->time - stage->eventTimes[index]) / fadeInfo));
    } else if (index < stage->eventCount - 2 && stage->eventTimes[index + 1] - this->time < fadeInfo) {
        alpha = (int)(alpha * ((stage->eventTimes[index + 1] - this->time) / fadeInfo));
    }
    if (alpha <= 0) {
        return;
    }
    DrawPattern(curKind, (color & 0xffffff00) | alpha);
}

// FUNCTION: GC471 0x006449f0
void CTuneGameManager::DrawBehind()
{
    GetDevice()->SetTransform(D3DTS_VIEW, (const D3DMATRIX*)&world);
    GetDevice()->SetTransform(D3DTS_PROJECTION, (const D3DMATRIX*)&screen);
    SetWorld(GetDevice(), NULL, 0);
    DrawBackground(time, swing);
    DrawPatterns(time);
    SetWorld(GetDevice(), NULL, 0);
}

// FUNCTION: GC471 0x00648680
void CTuneGameManager::DrawScenery()
{
    GetDevice()->SetTransform(D3DTS_VIEW, (const D3DMATRIX*)&camera);
    GetDevice()->SetTransform(D3DTS_PROJECTION, (const D3DMATRIX*)&projection);
    SetWorld(GetDevice(), NULL, 0);
    forceFog = false;
    int index = stage->RouteIndex((int)time);
    if (index >= 0 && stage->routeTimes[index] <= time) {
        RouteKey* key = &stage->routeKeys[index];
        if (key->fog) {
            forceFog = true;
            Color color;
            color.Unpack(key->fogColor);
            float density = key->fogDensity;
            if (index + 1 < stage->routeCount) {
                RouteKey* myNext = &stage->routeKeys[index + 1];
                int lengthId = stage->routeTimes[index + 1] - stage->routeTimes[index];
                int passed = (int)(time - stage->routeTimes[index]);
                float part = (float)passed / lengthId;
                if (key->blendFogColor) {
                    Color nextColor;
                    if (myNext->fog) {
                        nextColor.Unpack(myNext->fogColor);
                    } else {
                        nextColor.Unpack(stage->fogColor);
                    }
                    color.r = (nextColor.r - color.r) * part + color.r;
                    color.g = (nextColor.g - color.g) * part + color.g;
                    color.b = (nextColor.b - color.b) * part + color.b;
                    color.a = (nextColor.a - color.a) * part + color.a;
                }
                if (key->blendFogDensity) {
                    float nextDensity;
                    if (myNext->fog) {
                        nextDensity = myNext->fogDensity;
                    } else {
                        nextDensity = stage->fogDensity;
                    }
                    density = (nextDensity - density) * part + density;
                }
            }
            GetDevice()->SetRenderState(D3DRS_FOGENABLE, TRUE);
            GetDevice()->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_EXP2);
            GetDevice()->SetRenderState(D3DRS_FOGCOLOR, ARGB_OF(color.Pack()));
            GetDevice()->SetRenderState(D3DRS_FOGDENSITY, *(DWORD*)&density);
        }
    }
    if (!forceFog && stage->fog) {
        float strength = stage->fogDensity;
        if (stage->finish * 1000.0f < time) {
            float ending = (time - stage->finish * 1000.0f) / 100.0f;
            ending = max(0.0f, min(1.0f, 1.0f - ending));
            strength *= ending;
        }
        D3DCOLOR argb = ARGB_OF(stage->fogColor);
        GetDevice()->SetRenderState(D3DRS_FOGENABLE, TRUE);
        GetDevice()->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_EXP2);
        GetDevice()->SetRenderState(D3DRS_FOGCOLOR, argb);
        GetDevice()->SetRenderState(D3DRS_FOGDENSITY, *(DWORD*)&strength);
    }
    SetState(0, 1);
    SetState(9, 1);
    if (Config()->smoothProps == 0) {
        GetDevice()->SetRenderState(D3DRS_ANTIALIASEDLINEENABLE, FALSE);
    }
    DrawProps(time);
    if (Config()->smoothProps == 0) {
        GetDevice()->SetRenderState(D3DRS_ANTIALIASEDLINEENABLE, TRUE);
    }
    SetState(0, 0);
    SetState(9, 0);
    if (forceFog || stage->fog) {
        GetDevice()->SetRenderState(D3DRS_FOGENABLE, FALSE);
    }
    Sparks()->Draw(step, beat);
}

// FUNCTION: GC471 0x00662f10
void CTuneGameManager::Draw()
{
    if (Test()->unknown08 != 0 && frame > 3) {
        Window()->ready = true;
    }
    DrawMarker marker("tune_render", 255, 255, 0, 255);
    GetDevice()->SetRenderState(D3DRS_ANTIALIASEDLINEENABLE, TRUE);
    DrawBehind();
    DrawScenery();
    DrawStage();
    bool burst;
    switch (CurrentSession()->Kind()) {
    case 1:
        burst = true;
        break;
    case 2:
        burst = false;
        break;
    case 0:
        burst = true;
        break;
    }
    if (burst && Test()->hideBurst == 0 && Options()->itemMode != 19) {
        DrawBurst();
    }
    FlushModels();
    DrawHud(Test()->hideHud == 0 && Options()->itemMode != 19);
    GetDevice()->SetRenderState(D3DRS_ANTIALIASEDLINEENABLE, FALSE);
}
