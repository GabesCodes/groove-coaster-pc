/**
 * @file
 * Lines and bands along the course. See `track.h` and `view.h`.
 */
#include "track.h"
#include "judge.h"
#include <string.h>

/** The points that SaveLine() has kept. */
// GLOBAL: GC471 0x007e1048
LineVertex savedLine[kMaxLineVertices];
/** Number of points in #savedLine. */
// GLOBAL: GC471 0x007f24d0
unsigned savedCount;

const float kLineWidth = 0.25f;
const float kPairInner = 0.2f;
const float kPairOuter = 0.5f;

// FUNCTION: GC471 0x0043b880
float PartOf(float time, float start, float end)
{
    if (time < start)
        return 0.0f;
    else if (time > end)
        return 1.0f;
    else
        return (time - start) / (end - start);
}

// FUNCTION: GC471 0x006417a0
void CTuneGameManager::DrawRibbon(const D3DXVECTOR3* points, int count, int color)
{
    if (points != NULL) {
        LineVertex* vertexId = LockLines();
        D3DXVECTOR3 look(ahead.x, ahead.y, ahead.z);
        const D3DXVECTOR3* point = points;
        float width = 0.075f;
        float halfValue = width / 2.0f;
        unsigned used = 0;
        for (int i = 0; i < count - 1; i++) {
            if (used < kMaxLineVertices - 6) {
                D3DXVECTOR3 which;
                D3DXVECTOR3 way;
                D3DXVec3Subtract(&way, point + 1, point);
                D3DXVec3Normalize(&way, &way);
                D3DXVec3Cross(&which, &way, &look);
                D3DXVec3Scale(&which, &which, halfValue);
                D3DXVec3Add((D3DXVECTOR3*)&vertexId[0], point, &which);
                vertexId[1] = vertexId[0];
                D3DXVec3Subtract((D3DXVECTOR3*)&vertexId[2], point, &which);
                D3DXVec3Add((D3DXVECTOR3*)&vertexId[3], point + 1, &which);
                D3DXVec3Subtract((D3DXVECTOR3*)&vertexId[4], point + 1, &which);
                vertexId[5] = vertexId[4];
                vertexId[0].part = vertexId[1].part = vertexId[2].part = vertexId[3].part = vertexId[4].part = vertexId[5].part = 1.0f;
                vertexId += 6;
                used += 6;
            }
            point++;
        }
        UnlockLines();
        D3DXMATRIX matrixId;
        GetWorld(&matrixId);
        D3DXMatrixMultiply(&matrixId, &matrixId, (D3DXMATRIX*)&camera);
        D3DXMatrixMultiply(&matrixId, &matrixId, (D3DXMATRIX*)&projection);
        DrawLines(&matrixId, color, color, 0.0f, 0.0f, 0.0f, width, used);
    }
}

// FUNCTION: GC471 0x00641a20
void CTuneGameManager::DrawBand(float start, float end, int first, int second, float x, float y, float z, const Vec3* across)
{
    LineVertex* oneVertex = LockLines();
    unsigned pUsed = 0;
    int indexId = stage->PathKeyIndex(max(0, (int)start));
    const PathKey* keyValue = &stage->pathKeys[indexId];
    const PathKey* next = &stage->pathKeys[indexId + 1];
    D3DXVECTOR3 side(across->x, across->y, across->z);
    float width = 1.0f;
    int i;
    for (i = indexId; i < stage->pathCount - 1 && stage->pathTimes[i] < end; i++) {
        float fromTime = (float)stage->pathTimes[i];
        float toTime = (float)stage->pathTimes[i + 1];
        D3DXVECTOR3 fromNo((const float*)keyValue);
        D3DXVECTOR3 theTo((const float*)next);
        if (fromTime < start)
            D3DXVec3Lerp(&fromNo, &fromNo, &theTo, (start - fromTime) / (toTime - fromTime));
        oneVertex->part = PartOf(fromTime, start, end);
        if (pUsed < kMaxLineVertices - 6) {
            if (toTime > end)
                D3DXVec3Lerp(&theTo, (const D3DXVECTOR3*)keyValue, &theTo, (end - fromTime) / (toTime - fromTime));
            memcpy_s(&oneVertex[0], sizeof(D3DXVECTOR3), &fromNo, sizeof(D3DXVECTOR3));
            memcpy_s(&oneVertex[3], sizeof(D3DXVECTOR3), &theTo, sizeof(D3DXVECTOR3));
            D3DXVec3Add((D3DXVECTOR3*)&oneVertex[2], &fromNo, &side);
            D3DXVec3Add((D3DXVECTOR3*)&oneVertex[4], &theTo, &side);
            oneVertex[1] = oneVertex[0];
            oneVertex[5] = oneVertex[4];
            oneVertex[1].part = oneVertex[2].part = oneVertex[0].part;
            oneVertex[3].part = oneVertex[4].part = oneVertex[5].part = PartOf(toTime, start, end);
            oneVertex += 6;
            pUsed += 6;
        }
        keyValue++;
        next++;
    }
    UnlockLines();
    D3DXMATRIX matrixId;
    GetWorld(&matrixId);
    D3DXMatrixMultiply(&matrixId, &matrixId, (D3DXMATRIX*)&camera);
    D3DXMatrixMultiply(&matrixId, &matrixId, (D3DXMATRIX*)&projection);
    DrawLines(&matrixId, first, second, x, y, z, width, pUsed);
}

// FUNCTION: GC471 0x00642f10
void DrawSavedLine(StageData* stage, const D3DXMATRIX* matrix, int first, int second, float x, float y, float z, float width)
{
    if (stage == NULL || savedCount == 0)
        return;
    LineVertex* vertexId = LockLines();
    unsigned size = savedCount * sizeof(LineVertex);
    memcpy_s(vertexId, size, savedLine, size);
    UnlockLines();
    DrawLines(matrix, first, second, x, y, z, width, savedCount);
}

// FUNCTION: GC471 0x00642fa0
void SaveLine(StageData* stage, const Vec3* ahead, float start, float end, float width)
{
    if (stage == NULL)
        return;
    LineVertex* vertexNo = savedLine;
    unsigned* used = &savedCount;
    *used = 0;
    int index = stage->PathKeyIndex(max(0, (int)start));
    const PathKey* keyNo = &stage->pathKeys[index];
    const PathKey* nextValue = &stage->pathKeys[index + 1];
    float half = width * 0.5f;
    D3DXVECTOR3 lookData(ahead->x, ahead->y, ahead->z);
    int p;
    for (p = index; p < stage->pathCount - 1 && stage->pathTimes[p] < end; p++) {
        float fromTime = (float)stage->pathTimes[p];
        float toTime = (float)stage->pathTimes[p + 1];
        D3DXVECTOR3 fromNo((const float*)keyNo);
        D3DXVECTOR3 theTo((const float*)nextValue);
        if (fromTime < start)
            D3DXVec3Lerp(&fromNo, &fromNo, &theTo, (start - fromTime) / (toTime - fromTime));
        vertexNo->part = PartOf(fromTime, start, end);
        if (-1.0f == width) {
            if (*used < kMaxLineVertices) {
                vertexNo->x = fromNo.x;
                vertexNo->y = fromNo.y;
                vertexNo->z = fromNo.z;
                vertexNo++;
                (*used)++;
            }
        } else if (*used < kMaxLineVertices - 6) {
            if (toTime > end)
                D3DXVec3Lerp(&theTo, (const D3DXVECTOR3*)keyNo, &theTo, (end - fromTime) / (toTime - fromTime));
            D3DXVECTOR3 which;
            D3DXVECTOR3 way;
            D3DXVec3Subtract(&way, &theTo, &fromNo);
            D3DXVec3Normalize(&way, &way);
            D3DXVec3Cross(&which, &way, &lookData);
            D3DXVec3Scale(&which, &which, half);
            D3DXVec3Add((D3DXVECTOR3*)&vertexNo[0], &fromNo, &which);
            vertexNo[1] = vertexNo[0];
            D3DXVec3Subtract((D3DXVECTOR3*)&vertexNo[2], &fromNo, &which);
            D3DXVec3Add((D3DXVECTOR3*)&vertexNo[3], &theTo, &which);
            D3DXVec3Subtract((D3DXVECTOR3*)&vertexNo[4], &theTo, &which);
            vertexNo[5] = vertexNo[4];
            vertexNo[1].part = vertexNo[2].part = vertexNo[0].part;
            vertexNo[3].part = vertexNo[4].part = vertexNo[5].part = PartOf(toTime, start, end);
            vertexNo += 6;
            *used += 6;
        }
        keyNo++;
        nextValue++;
    }
    if (-1.0f == width) {
        p--;
        keyNo--;
        nextValue--;
        float fromTime = (float)stage->pathTimes[p];
        float toTime = (float)stage->pathTimes[p + 1];
        D3DXVECTOR3 fromNo((const float*)keyNo);
        D3DXVECTOR3 theTo((const float*)nextValue);
        vertexNo->part = PartOf(toTime, start, end);
        if (toTime > end)
            D3DXVec3Lerp(&theTo, &fromNo, &theTo, (end - fromTime) / (toTime - fromTime));
        if (*used < kMaxLineVertices) {
            vertexNo->x = theTo.x;
            vertexNo->y = theTo.y;
            vertexNo->z = theTo.z;
            vertexNo++;
            (*used)++;
        }
    }
}

// FUNCTION: GC471 0x00647740
void DrawPath(StageData* stage, const Vec3* ahead, const D3DXMATRIX* camera, const D3DXMATRIX* projection, float start, float end, int first, int second, float x, float y, float z, float width)
{
    if (stage == NULL)
        return;
    if (-1.0f == width) {
        LineVertex* vertexId = LockLines();
        unsigned used = 0;
        int indexItem = stage->PathKeyIndex(max(0, (int)start));
        const PathKey* curKey = &stage->pathKeys[indexItem];
        const PathKey* next = &stage->pathKeys[indexItem + 1];
        int i;
        for (i = indexItem; i < stage->pathCount - 1 && stage->pathTimes[i] < end; i++) {
            float fromTime = (float)stage->pathTimes[i];
            float toTime = (float)stage->pathTimes[i + 1];
            D3DXVECTOR3 fromNo((const float*)curKey);
            D3DXVECTOR3 theTo((const float*)next);
            if (fromTime < start)
                D3DXVec3Lerp(&fromNo, &fromNo, &theTo, (start - fromTime) / (toTime - fromTime));
            vertexId->part = PartOf(fromTime, start, end);
            if (used < kMaxLineVertices) {
                vertexId->x = fromNo.x;
                vertexId->y = fromNo.y;
                vertexId->z = fromNo.z;
                vertexId++;
                used++;
            }
            curKey++;
            next++;
        }
        i--;
        curKey--;
        next--;
        float fromTimeNo = (float)stage->pathTimes[i];
        float toTime = (float)stage->pathTimes[i + 1];
        D3DXVECTOR3 fromInfo((const float*)curKey);
        D3DXVECTOR3 curTo((const float*)next);
        vertexId->part = PartOf(toTime, start, end);
        if (toTime > end)
            D3DXVec3Lerp(&curTo, &fromInfo, &curTo, (end - fromTimeNo) / (toTime - fromTimeNo));
        if (used < kMaxLineVertices) {
            vertexId->x = curTo.x;
            vertexId->y = curTo.y;
            vertexId->z = curTo.z;
            vertexId++;
            used++;
        }
        UnlockLines();
        D3DXMATRIX matrixId;
        GetWorld(&matrixId);
        D3DXMatrixMultiply(&matrixId, &matrixId, camera);
        D3DXMatrixMultiply(&matrixId, &matrixId, projection);
        DrawLines(&matrixId, first, second, x, y, z, width, used);
    } else {
        ViewPoint view = Stages()->View();
        D3DXVECTOR3 eye(view.eye.x, view.eye.y, view.eye.z);
        int myIndex = stage->PathKeyIndex(max(0, (int)start));
        int last = stage->PathKeyIndex((int)end);
        if (myIndex < last && stage->pathTimes[last] == end)
            last--;
        int needed = (last - myIndex) * 2 + 4;
        if (needed < kMaxLineVertices) {
            LineVertex* vertexId = LockLines();
            unsigned used = 0;
            int i = myIndex;
            D3DXVECTOR3 oneFrom;
            D3DXVECTOR3 curTo;
            D3DXVECTOR3 next;
            {
                oneFrom.x = stage->pathKeys[i].position.x;
                oneFrom.y = stage->pathKeys[i].position.y;
                oneFrom.z = stage->pathKeys[i].position.z;
                curTo.x = stage->pathKeys[i + 1].position.x;
                curTo.y = stage->pathKeys[i + 1].position.y;
                curTo.z = stage->pathKeys[i + 1].position.z;
                float fromTime = (float)stage->pathTimes[i];
                float toTime = (float)stage->pathTimes[i + 1];
                float partId = (start - fromTime) / (toTime - fromTime);
                oneFrom = oneFrom + (curTo - oneFrom) * partId;
                D3DXVECTOR3 wayId = curTo - oneFrom;
                D3DXVECTOR3 look = eye - oneFrom;
                D3DXVECTOR3 which;
                D3DXVec3Cross(&which, &wayId, &look);
                D3DXVec3Normalize(&which, &which);
                D3DXVECTOR3 oneLeft = oneFrom + which * width * 0.5f;
                D3DXVECTOR3 rightId = oneFrom - which * width * 0.5f;
                float shade = PartOf((float)stage->pathTimes[i], start, end);
                vertexId->x = oneLeft.x;
                vertexId->y = oneLeft.y;
                vertexId->z = oneLeft.z;
                vertexId->part = shade;
                vertexId++;
                used++;
                vertexId->x = rightId.x;
                vertexId->y = rightId.y;
                vertexId->z = rightId.z;
                vertexId->part = shade;
                vertexId++;
                used++;
            }
            for (i++; myIndex != last && i <= last; i++) {
                curTo.x = stage->pathKeys[i].position.x;
                curTo.y = stage->pathKeys[i].position.y;
                curTo.z = stage->pathKeys[i].position.z;
                next.x = stage->pathKeys[i + 1].position.x;
                next.y = stage->pathKeys[i + 1].position.y;
                next.z = stage->pathKeys[i + 1].position.z;
                D3DXVECTOR3 way = curTo - oneFrom;
                D3DXVECTOR3 oneNextWay = next - curTo;
                D3DXVec3Normalize(&way, &way);
                D3DXVec3Normalize(&oneNextWay, &oneNextWay);
                D3DXVECTOR3 oneBoth = way + oneNextWay;
                D3DXVECTOR3 look = eye - curTo;
                D3DXVECTOR3 side;
                D3DXVec3Cross(&side, &oneBoth, &look);
                D3DXVec3Normalize(&side, &side);
                D3DXVECTOR3 left = curTo + side * width * 0.5f;
                D3DXVECTOR3 theRight = curTo - side * width * 0.5f;
                float shadeData = PartOf((float)stage->pathTimes[i], start, end);
                vertexId->x = left.x;
                vertexId->y = left.y;
                vertexId->z = left.z;
                vertexId->part = shadeData;
                vertexId++;
                used++;
                vertexId->x = theRight.x;
                vertexId->y = theRight.y;
                vertexId->z = theRight.z;
                vertexId->part = shadeData;
                vertexId++;
                used++;
                oneFrom = curTo;
            }
            {
                oneFrom.x = stage->pathKeys[i - 1].position.x;
                oneFrom.y = stage->pathKeys[i - 1].position.y;
                oneFrom.z = stage->pathKeys[i - 1].position.z;
                curTo.x = stage->pathKeys[i].position.x;
                curTo.y = stage->pathKeys[i].position.y;
                curTo.z = stage->pathKeys[i].position.z;
                float fromTime = (float)stage->pathTimes[i - 1];
                float toTime = (float)stage->pathTimes[i];
                float partId = (end - fromTime) / (toTime - fromTime);
                curTo = oneFrom + (curTo - oneFrom) * partId;
                D3DXVECTOR3 wayId = curTo - oneFrom;
                D3DXVECTOR3 lookData = eye - curTo;
                D3DXVECTOR3 which;
                D3DXVec3Cross(&which, &wayId, &lookData);
                D3DXVec3Normalize(&which, &which);
                D3DXVECTOR3 oneLeft = curTo + which * width * 0.5f;
                D3DXVECTOR3 rightId = curTo - which * width * 0.5f;
                float shade = PartOf((float)stage->pathTimes[i], start, end);
                vertexId->x = oneLeft.x;
                vertexId->y = oneLeft.y;
                vertexId->z = oneLeft.z;
                vertexId->part = shade;
                vertexId++;
                used++;
                vertexId->x = rightId.x;
                vertexId->y = rightId.y;
                vertexId->z = rightId.z;
                vertexId->part = shade;
                vertexId++;
                used++;
            }
            UnlockLines();
            D3DXMATRIX matrixValue;
            GetWorld(&matrixValue);
            D3DXMatrixMultiply(&matrixValue, &matrixValue, camera);
            D3DXMatrixMultiply(&matrixValue, &matrixValue, projection);
            if (Options()->itemMode == 4)
                GetDevice()->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
            else
                GetDevice()->SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
            DrawLines(&matrixValue, first, second, x, y, z, width, used);
            GetDevice()->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        }
    }
}

// FUNCTION: GC471 0x00648cd0
void CTuneGameManager::DrawTrack(float start, float end, int first, int second, float x, float y, float z, float width)
{
    DrawPath(stage, &ahead, (D3DXMATRIX*)&camera, (D3DXMATRIX*)&projection, start, end, first, second, x, y, z, width);
}

// FUNCTION: GC471 0x006467c0
void CTuneGameManager::DrawPair(float start, float end, int first, int second)
{
    StageData* dataNo = stage;
    ViewPoint view = Stages()->View();
    D3DXVECTOR3 eyeNo(view.eye.x, view.eye.y, view.eye.z);
    int index = dataNo->PathKeyIndex(max(0, (int)start));
    int lastNo = dataNo->PathKeyIndex((int)end);
    if (index < lastNo && dataNo->pathTimes[lastNo] == end)
        lastNo--;
    int needed = ((lastNo - index) * 2 + 5) * 2;
    if (needed < kMaxLineVertices) {
        LineVertex* vertices = LockLines();
        int myHalf = (lastNo - index) * 2 + 6;
        LineVertex* pNearSide = vertices;
        LineVertex* theFarSide = vertices + myHalf;
        int used = 0;
        int i = index;
        D3DXVECTOR3 oneFrom;
        D3DXVECTOR3 curTo;
        D3DXVECTOR3 next;
        {
            oneFrom.x = dataNo->pathKeys[i].position.x;
            oneFrom.y = dataNo->pathKeys[i].position.y;
            oneFrom.z = dataNo->pathKeys[i].position.z;
            curTo.x = dataNo->pathKeys[i + 1].position.x;
            curTo.y = dataNo->pathKeys[i + 1].position.y;
            curTo.z = dataNo->pathKeys[i + 1].position.z;
            float fromTime = (float)dataNo->pathTimes[i];
            float toTime = (float)dataNo->pathTimes[i + 1];
            float partId = (start - fromTime) / (toTime - fromTime);
            oneFrom = oneFrom + (curTo - oneFrom) * partId;
            D3DXVECTOR3 wayId = curTo - oneFrom;
            D3DXVECTOR3 look = eyeNo - oneFrom;
            D3DXVECTOR3 which;
            D3DXVec3Cross(&which, &wayId, &look);
            D3DXVec3Normalize(&which, &which);
            D3DXVECTOR3 outer = oneFrom + which * kPairOuter;
            D3DXVECTOR3 innerNo = oneFrom + which * kPairInner;
            D3DXVECTOR3 innerEnd = oneFrom - which * kPairInner;
            D3DXVECTOR3 curOuterEnd = oneFrom - which * kPairOuter;
            float theShade = PartOf((float)dataNo->pathTimes[i], start, end);
            pNearSide[used].x = outer.x;
            pNearSide[used].y = outer.y;
            pNearSide[used].z = outer.z;
            pNearSide[used].part = theShade;
            theFarSide[used].x = innerEnd.x;
            theFarSide[used].y = innerEnd.y;
            theFarSide[used].z = innerEnd.z;
            theFarSide[used].part = theShade;
            used++;
            pNearSide[used].x = innerNo.x;
            pNearSide[used].y = innerNo.y;
            pNearSide[used].z = innerNo.z;
            pNearSide[used].part = theShade;
            theFarSide[used].x = curOuterEnd.x;
            theFarSide[used].y = curOuterEnd.y;
            theFarSide[used].z = curOuterEnd.z;
            theFarSide[used].part = theShade;
            used++;
        }
        for (i++; index != lastNo && i <= lastNo; i++) {
            curTo.x = dataNo->pathKeys[i].position.x;
            curTo.y = dataNo->pathKeys[i].position.y;
            curTo.z = dataNo->pathKeys[i].position.z;
            next.x = dataNo->pathKeys[i + 1].position.x;
            next.y = dataNo->pathKeys[i + 1].position.y;
            next.z = dataNo->pathKeys[i + 1].position.z;
            D3DXVECTOR3 wayId = curTo - oneFrom;
            D3DXVECTOR3 nextWayId = next - curTo;
            D3DXVec3Normalize(&wayId, &wayId);
            D3DXVec3Normalize(&nextWayId, &nextWayId);
            D3DXVECTOR3 bothId = wayId + nextWayId;
            D3DXVECTOR3 lookData = eyeNo - curTo;
            D3DXVECTOR3 which;
            D3DXVec3Cross(&which, &bothId, &lookData);
            D3DXVec3Normalize(&which, &which);
            D3DXVECTOR3 outer = curTo + which * kPairOuter;
            D3DXVECTOR3 innerValue = curTo + which * kPairInner;
            D3DXVECTOR3 innerEndNow = curTo - which * kPairInner;
            D3DXVECTOR3 curOuterEnd = curTo - which * kPairOuter;
            float shade = PartOf((float)stage->pathTimes[i], start, end);
            pNearSide[used].x = outer.x;
            pNearSide[used].y = outer.y;
            pNearSide[used].z = outer.z;
            pNearSide[used].part = shade;
            theFarSide[used].x = innerEndNow.x;
            theFarSide[used].y = innerEndNow.y;
            theFarSide[used].z = innerEndNow.z;
            theFarSide[used].part = shade;
            used++;
            pNearSide[used].x = innerValue.x;
            pNearSide[used].y = innerValue.y;
            pNearSide[used].z = innerValue.z;
            pNearSide[used].part = shade;
            theFarSide[used].x = curOuterEnd.x;
            theFarSide[used].y = curOuterEnd.y;
            theFarSide[used].z = curOuterEnd.z;
            theFarSide[used].part = shade;
            used++;
            oneFrom = curTo;
        }
        {
            oneFrom.x = dataNo->pathKeys[i - 1].position.x;
            oneFrom.y = dataNo->pathKeys[i - 1].position.y;
            oneFrom.z = dataNo->pathKeys[i - 1].position.z;
            curTo.x = dataNo->pathKeys[i].position.x;
            curTo.y = dataNo->pathKeys[i].position.y;
            curTo.z = dataNo->pathKeys[i].position.z;
            float fromTime = (float)dataNo->pathTimes[i - 1];
            float toTime = (float)dataNo->pathTimes[i];
            float partId = (end - fromTime) / (toTime - fromTime);
            curTo = oneFrom + (curTo - oneFrom) * partId;
            D3DXVECTOR3 wayId = curTo - oneFrom;
            D3DXVECTOR3 lookData = eyeNo - curTo;
            D3DXVECTOR3 which;
            D3DXVec3Cross(&which, &wayId, &lookData);
            D3DXVec3Normalize(&which, &which);
            D3DXVECTOR3 outer = curTo + which * kPairOuter;
            D3DXVECTOR3 innerValue = curTo + which * kPairInner;
            D3DXVECTOR3 innerEndNow = curTo - which * kPairInner;
            D3DXVECTOR3 curOuterEnd = curTo - which * kPairOuter;
            float shade = PartOf((float)stage->pathTimes[i], start, end);
            pNearSide[used].x = outer.x;
            pNearSide[used].y = outer.y;
            pNearSide[used].z = outer.z;
            pNearSide[used].part = shade;
            theFarSide[used].x = innerEndNow.x;
            theFarSide[used].y = innerEndNow.y;
            theFarSide[used].z = innerEndNow.z;
            theFarSide[used].part = shade;
            used++;
            pNearSide[used].x = innerValue.x;
            pNearSide[used].y = innerValue.y;
            pNearSide[used].z = innerValue.z;
            pNearSide[used].part = shade;
            theFarSide[used].x = curOuterEnd.x;
            theFarSide[used].y = curOuterEnd.y;
            theFarSide[used].z = curOuterEnd.z;
            theFarSide[used].part = shade;
            used++;
        }
        pNearSide[used] = pNearSide[used - 1];
        used++;
        pNearSide[used] = theFarSide[0];
        UnlockLines();
        D3DXMATRIX matrixValue;
        GetWorld(&matrixValue);
        D3DXMatrixMultiply(&matrixValue, &matrixValue, (D3DXMATRIX*)&camera);
        D3DXMatrixMultiply(&matrixValue, &matrixValue, (D3DXMATRIX*)&projection);
        if (Options()->itemMode == 4)
            GetDevice()->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
        else
            GetDevice()->SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
        DrawLines(&matrixValue, first, second, 0.0f, 0.0f, 0.0f, kPairOuter - kPairInner, used * 2);
        GetDevice()->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    }
}
