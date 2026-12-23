// Loads models and motions, poses them and fills their buffers.
#include <windows.h>
#include <cmath>
#include <stdio.h>
#include <string.h>
#include "model.h"
#include "avatar.h"
#include "reader.h"

/**
 * The size of a number without its sign.
 * @param x  The number. Only a single name works, see the quirk.
 * @quirk Written without parentheses. A difference `a - b` that is negative gives `-a - b`. SolveBezier() depends on
 *        it.
 */
#define ABS(x) (x < 0.0f ? -x : x)
/**
 * The larger of two numbers.
 * @param a  First number.
 * @param b  Second number.
 */
#define LARGER(a, b) ((a) <= (b) ? (b) : (a))
/**
 * The smaller of two numbers.
 * @param a  First number.
 * @param b  Second number.
 */
#define SMALLER(a, b) ((a) >= (b) ? (b) : (a))
/**
 * Frees an array and sets its pointer to NULL. NULL is allowed.
 * @param p  The pointer, made with `new[]`.
 */
#define DELETE_ARRAY(p) if (p) { delete[] (p); (p) = NULL; }

#ifndef PORT_FILES                 // our program looks files up in its own data folders
// FUNCTION: GC471 0x005d8fd0
char* LoadFile(const char* path, int* size)
{
    FILE* file = fopen(path, "rb");
    if (file == NULL)
        return NULL;
    fseek(file, 0, SEEK_END);
    int lengthNo = ftell(file);
    char* dataNo = new char[lengthNo];
    if (size != NULL)
        *size = lengthNo;
    fseek(file, 0, SEEK_SET);
    fread(dataNo, 1, lengthNo, file);
    fclose(file);
    return dataNo;
}
#endif

// FUNCTION: GC471 0x0043c0a0
void Rotation::Clear()
{
    yaw = 0.0f;
    pitch = 0.0f;
    roll = 0.0f;
}

// FUNCTION: GC471 0x0043c0d0 ??0Placement@@QAE@XZ
Placement::Placement()
{
    position.Place(0.0f, 0.0f, 0.0f);
    size.Place(1.0f, 1.0f, 1.0f);
    turn.Place(0.0f, 0.0f, 0.0f);
}

// FUNCTION: GC471 0x0043c170 ??0Vec2@@QAE@XZ
Vec2::Vec2()
{
    x = 0.0f;
    y = 0.0f;
}

// FUNCTION: GC471 0x0043c140 ??0PropNode@@QAE@XZ
// (written by the compiler)

// FUNCTION: GC471 0x0043c190 ??0Corner@@QAE@XZ
// (written by the compiler)

// FUNCTION: GC471 0x0043c1b0 ??0Joint@@QAE@XZ
// (written by the compiler)

// FUNCTION: GC471 0x0043c200 ??0Placement@@QAE@ABU0@@Z
// (written by the compiler)

// FUNCTION: GC471 0x005df930
void Placement::Clear()
{
    position.Place(0.0f, 0.0f, 0.0f);
    size.Place(0.0f, 0.0f, 0.0f);
    turn.Place(0.0f, 0.0f, 0.0f);
}

// FUNCTION: GC471 0x005dfb10
Matrix Rotation::ToMatrixRadians() const
{
    Quaternion value;
    value.SetEuler(-pitch, yaw, roll);
    return value.ToMatrix();
}

// FUNCTION: GC471 0x005e00e0
Matrix Placement::ToMatrix() const
{
    Matrix myMove;
    myMove.Translation(position.x, position.y, position.z);
    Matrix tmpStretch;
    tmpStretch.Scaling(size.x, size.y, size.z, 1.0f);
    Matrix rotate;
    rotate = turn.ToMatrixRadians();
    Matrix whole;
    whole.Copy(myMove);
    whole.Multiply(tmpStretch);
    whole.Multiply(rotate);
    return whole;
}

// FUNCTION: GC471 0x005d9c40
void Motion::Clear()
{
    name = NULL;
    jointCount = 0;
    joints = NULL;
}

// FUNCTION: GC471 0x005d9c70
void JointMotion::Clear()
{
    name = NULL;
    joint = -1;
    count = 0;
    curves = NULL;
}

// FUNCTION: GC471 0x005d9cb0
float Curve::SlopeIn(int from, int to)
{
    MotionKey* aNo = &keys[from];
    MotionKey* b = &keys[to];
    bool more = to != count - 1;
    int next = more ? to + 1 : 0;
    MotionKey* curC = &keys[next];
    switch (b->mode) {
    case 3: {
        float rise = b->value - aNo->value;
        if (more) {
            float part = (b->time - aNo->time) / (curC->time - aNo->time);
            return (curC->value - b->value + rise) * part;
        } else {
            return rise;
        }
    }
    case 0: {
        float near1 = (1.0f - b->tension) * (1.0f - b->continuity) * (1.0f + b->bias);
        float rise2No = b->value - aNo->value;
        if (more) {
            float far1 = (1.0f - b->tension) * (1.0f + b->continuity) * (1.0f - b->bias);
            float part2 = (b->time - aNo->time) / (curC->time - aNo->time);
            return ((curC->value - b->value) * far1 + near1 * rise2No) * part2;
        } else {
            return near1 * rise2No;
        }
    }
    case 1:
    case 2:
        if (more)
            return (b->time - aNo->time) * b->tension / (curC->time - aNo->time);
        else
            return b->tension;
    case 5: {
        float tiny = 1.4012985e-43f;
        if (ABS(aNo->tension) > tiny)
            return (b->time - aNo->time) * aNo->continuity / aNo->tension;
        else
            return (b->time - aNo->time) * aNo->continuity / tiny;
    }
    case 4:
        return 0.0f;
    }
    return 0.0f;
}

// FUNCTION: GC471 0x005d9ef0
float Curve::SlopeOut(int from, int to)
{
    MotionKey* a = &keys[from];
    MotionKey* b = &keys[to];
    bool more = from != 0;
    int lastNo = more ? from - 1 : count - 1;
    MotionKey* c = &keys[lastNo];
    switch (a->mode) {
    case 0:
        if (more) {
            float near1 = (1.0f - a->tension) * (1.0f + a->continuity) * (1.0f + a->bias);
            float far1 = (1.0f - a->tension) * (1.0f - a->continuity) * (1.0f - a->bias);
            float riseNo = b->value - a->value;
            float part = (b->time - a->time) / (b->time - c->time);
            return ((a->value - c->value) * near1 + far1 * riseNo) * part;
        } else {
            float far2 = (1.0f - a->tension) * (1.0f - a->continuity) * (1.0f - a->bias);
            float rise2No = b->value - a->value;
            return far2 * rise2No;
        }
    case 3: {
        float rise3 = b->value - a->value;
        if (more) {
            float part3 = (b->time - a->time) / (b->time - c->time);
            return (a->value - c->value + rise3) * part3;
        } else {
            return rise3;
        }
    }
    case 1:
    case 2:
        if (more)
            return (b->time - a->time) * a->continuity / (b->time - c->time);
        else
            return a->continuity;
    case 5: {
        float tiny = 1.4012985e-43f;
        if (ABS(a->bias) > tiny)
            return (b->time - a->time) * a->outValue / a->bias;
        else
            return (b->time - a->time) * a->outValue / tiny;
    }
    case 4:
        return 0.0f;
    }
    return 0.0f;
}

// FUNCTION: GC471 0x005da160
int Curve::Find(float time)
{
    for (int i = count - 1; i >= 0; i--) {
        if (time >= keys[i].time)
            return i;
    }
    return 0;
}

// FUNCTION: GC471 0x005da1b0
void Curve::Clear()
{
    before = 0;
    after = 0;
    count = 0;
    keys = NULL;
}

// FUNCTION: GC471 0x005da1f0
void Motion::SetName(const char* newName)
{
    DELETE_ARRAY(name);
    int length = strlen(newName) + 1;
    name = new char[length];
    strcpy(name, newName);
    name[length - 1] = 0;
}

/**
 * A number on a Bezier curve with four points.
 * @param a   Start.
 * @param b   Handle of the start.
 * @param c   Handle of the end.
 * @param d   End.
 * @param at  How far along the curve, 0 to 1.
 * @return The number there.
 * @callers Curve::Bend(), SolveBezier()
 */
// FUNCTION: GC471 0x005dec50
float Bezier(float a, float b, float c, float d, float at)
{
    float square = at * at;
    float cube = square * at;
    float one = (b - a) * 3.0f;
    float two = (c - b) * 3.0f - one;
    float three = d - a - one - two;
    return three * cube + two * square + one * at + a;
}

/**
 * A number on a smooth curve with given slopes at both ends.
 * @param at      How far along the curve, 0 to 1.
 * @param a       Start.
 * @param b       End.
 * @param leave   Slope at the start, as change over the whole curve.
 * @param arrive  Slope at the end, in the same unit.
 * @return The number there.
 * @callers Curve::At()
 */
// FUNCTION: GC471 0x005decc0
float Hermite(float at, float a, float b, float leave, float arrive)
{
    float mySquare = at * at;
    float cube = at * mySquare;
    float oneValue = 2.0f * cube - 3.0f * mySquare + 1.0f;
    float curTwo = -2.0f * cube + 3.0f * mySquare;
    float threeNo = cube - 2.0f * mySquare + at;
    float four = cube - mySquare;
    return oneValue * a + curTwo * b + threeNo * leave + four * arrive;
}

/**
 * Finds the place of a Bezier curve that has a wanted time. Halves the range until it is hit.
 * @param a             Time at the start.
 * @param b             Time of the start's handle.
 * @param c             Time of the end's handle.
 * @param d             Time at the end.
 * @param want          The wanted time.
 * @param[in,out] low   Lower end of the range, 0 at first.
 * @param[in,out] high  Upper end of the range, 1 at first.
 * @return How far along the curve, 0 to 1, for Bezier().
 * @callers Curve::Bend()
 * @quirk ABS() is wrong for a negative difference. So the search stops at the first place whose time is too late, and
 *        the result is only rough.
 */
// FUNCTION: GC471 0x005df7a0
float SolveBezier(float a, float b, float c, float d, float want, float* low, float* high)
{
    float middle = (*high - *low) * 0.5f + *low;
    float gotNo = Bezier(a, b, c, d, middle);
    if (ABS(want - gotNo) > 1.401298464324817e-44) {
        if (gotNo > want)
            *high = middle;
        else
            *low = middle;
        return SolveBezier(a, b, c, d, want, low, high);
    }
    return middle;
}

// FUNCTION: GC471 0x005da2c0
float Curve::Bend(int from, int to, float time)
{
    MotionKey* a = &keys[from];
    MotionKey* b = &keys[to];
    float handleNo = a->mode == 5 ? a->time + a->bias : (b->time - a->time) / 3.0f + a->time;
    float low = 0.0f;
    float highId = 1.0f;
    float atId = SolveBezier(a->time, handleNo, b->time + b->tension, b->time, time, &low, &highId);
    float lift = a->mode == 5 ? a->value + a->outValue : SlopeOut(from, to) / 3.0f + a->value;
    return Bezier(a->value, lift, b->continuity + b->value, b->value, atId);
}

// FUNCTION: GC471 0x005da3f0
float Curve::At(float time)
{
    if (count == 0)
        return 0.0f;
    if (count == 1)
        return keys[0].value;
    float offset = 0.0f;
    if (time <= keys[0].time) {
        MotionKey* first = &keys[0];
        float span = keys[count - 1].time - first->time;
        switch (before) {
        case 0:
            return 0.0f;
        case 1:
            return first->value;
        case 2: {
            float laps = std::floor((time - first->time) / span);
            time -= span * laps;
            break;
        }
        case 3: {
            float laps2 = std::floor((time - first->time) / span);
            if ((int)laps2 % 2)
                time -= span * laps2;
            else
                time = (1.0f - laps2) * span - time;
            break;
        }
        case 4: {
            float laps3 = std::floor((time - first->time) / span);
            offset = (keys[count - 1].value - first->value) * laps3;
            time -= span * laps3;
            break;
        }
        case 5:
            if (first->mode == 3)
                return (keys[1].value - first->value) / (keys[1].time - first->time) * (time - first->time) + first->value;
            else
                return (time - first->time) * first->unknown1C + first->value;
        default:
            return 0.0f;
        }
    } else if (keys[count - 1].time <= time) {
        MotionKey* end = &keys[count - 1];
        float span2No = end->time - keys[0].time;
        switch (after) {
        case 0:
            return 0.0f;
        case 1:
            return end->value;
        case 2: {
            float laps4 = std::ceil((time - end->time) / span2No);
            time -= span2No * laps4;
            break;
        }
        case 3: {
            float laps5 = std::ceil((time - end->time) / span2No);
            if ((int)laps5 % 2)
                time -= span2No * laps5;
            else
                time = (1.0f + laps5) * span2No - time;
            break;
        }
        case 4: {
            float laps6 = std::ceil((time - end->time) / span2No);
            offset = (end->value - keys[0].value) * laps6;
            time -= span2No * laps6;
            break;
        }
        case 5:
            if (end->mode == 3)
                return (keys[count - 2].value - end->value) / (keys[count - 2].time - end->time) * (time - end->time) + end->value;
            else
                return (time - end->time) * end->outValue + end->value;
        default:
            return 0.0f;
        }
    }
    time = SMALLER(keys[count - 1].time, LARGER(keys[0].time, time));
    int foundId = Find(time);
    int fromNo;
    int toNow;
    if (foundId < 0) {
        toNow = ~foundId;
        fromNo = toNow - 1;
    } else {
        if (foundId == count - 1)
            foundId--;
        fromNo = foundId;
        toNow = fromNo + 1;
    }
    MotionKey* a = &keys[fromNo];
    MotionKey* bId = &keys[toNow];
    float part = (time - a->time) / (bId->time - a->time);
    switch (bId->mode) {
    case 0:
    case 1:
    case 2: {
        float leave = SlopeOut(fromNo, toNow);
        float arrive = SlopeIn(fromNo, toNow);
        float success = Hermite(part, a->value, bId->value, leave, arrive);
        return success + offset;
    }
    case 3:
        return (bId->value - a->value) * part + a->value + offset;
    case 4:
        return a->value + offset;
    case 5:
        return Bend(fromNo, toNow, time) + offset;
    }
    return 0.0f;
}

// FUNCTION: GC471 0x005da9b0
void Curve::Release()
{
    DELETE_ARRAY(keys);
    Clear();
}

// FUNCTION: GC471 0x005da9f0
bool Motion::Parse(const char* data)
{
    OpenData(data, 0);
    rate = ReadInt();
    first = ReadInt();
    last = ReadInt();
    unknown10 = ReadInt();
    jointCount = ReadInt();
    joints = new JointMotion[jointCount];
    for (int i = 0; i < jointCount; i++) {
        JointMotion* bone = &joints[i];
        bone->name = ReadName();
        bone->joint = ReadInt();
        bone->count = ReadInt();
        bone->curves = new Curve[bone->count];
        for (int j = 0; j < bone->count; j++) {
            Curve* curve = &bone->curves[j];
            curve->before = ReadInt();
            curve->after = ReadInt();
            curve->count = ReadInt();
            curve->keys = new MotionKey[curve->count];
            for (int k = 0; k < curve->count; k++) {
                MotionKey* key = &curve->keys[k];
                key->mode = ReadInt();
                key->time = ReadFloat();
                key->value = ReadFloat();
                key->tension = ReadFloat();
                key->continuity = ReadFloat();
                key->bias = ReadFloat();
                key->outValue = ReadFloat();
                key->unknown1C = ReadFloat();
                key->unknown20 = ReadFloat();
            }
        }
    }
    CloseData();
    return true;
}

// EXTERN: GC471 0x0043c200 ??0Placement@@QAE@ABU0@@Z
// EXTERN: GC471 0x0043c190 ??0Corner@@QAE@XZ
// EXTERN: GC471 0x0043c1b0 ??0Joint@@QAE@XZ
// EXTERN: GC471 0x0043c140 ??0PropNode@@QAE@XZ
// FUNCTION: GC471 0x005dac10
Placement JointMotion::At(float time, Placement* out)
{
    out->position.Place(curves[0].At(time), curves[1].At(time), curves[2].At(time));
    out->size.Place(curves[6].At(time), curves[7].At(time), curves[8].At(time));
    out->turn.Place(curves[3].At(time), -curves[4].At(time), curves[5].At(time));
    return *out;
}

// FUNCTION: GC471 0x005dad30
void JointMotion::Release()
{
    DELETE_ARRAY(name);
    for (int i = 0; i < count; i++)
        curves[i].Release();
    DELETE_ARRAY(curves);
    Clear();
}

// FUNCTION: GC471 0x005dadd0
bool Motion::Load(const char* path)
{
    char* data = LoadFile(path, NULL);
    if (data == NULL)
        return false;
    Parse(data);
    DELETE_ARRAY(data);
    SetName(path);
    return true;
}

// FUNCTION: GC471 0x005dae40
void Motion::Release()
{
    DELETE_ARRAY(name);
    for (int i = 0; i < jointCount; i++)
        joints[i].Release();
    DELETE_ARRAY(joints);
    Clear();
}

// FUNCTION: GC471 0x005daee0
Model* ModelStore::FindModel(const char* path)
{
    for (int i = 0; i < modelCount; i++) {
        Model* model = &models[i];
        if (model->name != NULL && strcmp(path, model->name) == 0) {
            modelUses[i]++;
            return model;
        }
    }
    return NULL;
}

// FUNCTION: GC471 0x005dafc0
void ModelStore::Clear()
{
    modelCount = 0;
    models = NULL;
    modelIds = NULL;
    modelUses = NULL;
    motionCount = 0;
    motions = NULL;
    motionIds = NULL;
    motionUses = NULL;
}

// FUNCTION: GC471 0x005db020
void ModelStore::Create(int newModels, int newMotions)
{
    modelCount = newModels;
    models = new Model[newModels];
    modelIds = new int[newModels];
    modelUses = new int[newModels];
    for (int i = 0; i < newModels; i++) {
        models[i].Clear();
        modelIds[i] = -1;
        modelUses[i] = 0;
    }
    motionCount = newMotions;
    motions = new Motion[newMotions];
    motionIds = new int[newMotions];
    motionUses = new int[newMotions];
    for (int j = 0; j < newMotions; j++) {
        motions[j].Clear();
        motionIds[j] = -1;
        motionUses[j] = 0;
    }
}

// FUNCTION: GC471 0x005db1d0
void ModelStore::DropMotion(const char* path)
{
    for (int i = 0; i < motionCount; i++) {
        Motion* motion = &motions[i];
        if (motion->name != NULL && strcmp(path, motion->name) == 0) {
            motionUses[i]--;
            if (motionUses[i] <= 0)
                motion->Release();
            return;
        }
    }
}

// FUNCTION: GC471 0x005db2c0
Motion* ModelStore::LoadMotion(const char* path)
{
    int free = -1;
    for (int i = 0; i < motionCount; i++) {
        Motion* motion = &motions[i];
        if (motion->name == NULL) {
            free = i;
        } else if (strcmp(path, motion->name) == 0) {
            motionUses[i]++;
            return motion;
        }
    }
    if (free >= 0) {
        Motion* fresh = &motions[free];
#ifdef PORT_FILES                 // the original counts the first use as none; two stages overlap here
        motionUses[free] = 1;
#endif
        fresh->Load(path);
        return fresh;
    }
    return NULL;
}

// FUNCTION: GC471 0x005db3d0
void ModelStore::DropModel(const char* path)
{
    for (int i = 0; i < modelCount; i++) {
        Model* model = &models[i];
        if (model->name != NULL && strcmp(path, model->name) == 0) {
            modelUses[i]--;
            if (modelUses[i] <= 0)
                model->Release();
            return;
        }
    }
}

// FUNCTION: GC471 0x005db4c0
Model* ModelStore::AddModel(const char* path, const char* data)
{
    for (int i = 0; i < modelCount; i++) {
        Model* model = &models[i];
        if (model->name == NULL) {
            model->Parse(data);
            model->SetName(path);
            modelUses[i]++;
            return model;
        }
    }
    return NULL;
}

// FUNCTION: GC471 0x005db540
void ModelStore::Free()
{
    for (int i = 0; i < modelCount; i++)
        models[i].Release();
    DELETE_ARRAY(models);
    modelCount = 0;
    DELETE_ARRAY(modelIds);
    DELETE_ARRAY(modelUses);
    for (int j = 0; j < motionCount; j++)
        motions[j].Release();
    DELETE_ARRAY(motions);
    motionCount = 0;
    DELETE_ARRAY(motionIds);
    DELETE_ARRAY(motionUses);
    Clear();
}

// FUNCTION: GC471 0x005db6c0
void ModelStore::FreeMotion(Motion* motion)
{
    DropMotion(motion->name);
}

// FUNCTION: GC471 0x005db6e0
void ModelStore::FreeModel(Model* model)
{
    DropModel(model->name);
}

// FUNCTION: GC471 0x005db700
Model* ModelStore::LoadModel(const char* path)
{
    int free = -1;
    for (int i = 0; i < modelCount; i++) {
        Model* model = &models[i];
        if (model->name == NULL) {
            free = i;
        } else if (strcmp(path, model->name) == 0) {
            modelUses[i]++;
            return model;
        }
    }
    if (free >= 0) {
        Model* fresh = &models[free];
#ifdef PORT_FILES                 // the original counts the first use as none; two stages overlap here
        modelUses[free] = 1;
#endif
        fresh->Load(path);
        return fresh;
    }
    return NULL;
}

// FUNCTION: GC471 0x005db910
void Model::Clear()
{
    name = NULL;
    groups = NULL;
    groupCount = 0;
    shared = NULL;
}

// FUNCTION: GC471 0x005db950
void MeshInfo::Clear()
{
    kind = 0;
    texture = -1;
    faceCount = 0;
    faces = NULL;
}

// FUNCTION: GC471 0x005db990
void Joint::Clear()
{
    name = NULL;
    parent = -1;
    childCount = 0;
    children = NULL;
    weightCount = 0;
    weights = NULL;
    place.position.Place(0.0f, 0.0f, 0.0f);
    place.size.Place(1.0f, 1.0f, 1.0f);
    place.turn.Place(0.0f, 0.0f, 0.0f);
    local.Identity();
    inverse.Identity();
}

// FUNCTION: GC471 0x005dba50
void Model::MakeBuffers()
{
    if (shared != NULL)
        return;
    shared = new SharedBuffers[groupCount];
    for (int i = 0; i < groupCount; i++) {
        MeshGroup* groupId = &groups[i];
        WORD* index;
        SharedBuffers* buffers = &shared[i];
        GetDevice()->CreateIndexBuffer(groupId->lineCount * 2 * 2, 0, D3DFMT_INDEX16, D3DPOOL_MANAGED, &buffers->lines, NULL);
        buffers->lines->Lock(0, groupId->lineCount * 2 * 2, (void**)&index, 0);
        buffers->lineCount = groupId->lineCount * 2;
        GetDevice()->CreateVertexBuffer(groupId->vertexCount * 12, 0, 0, D3DPOOL_MANAGED, &buffers->vertices, NULL);
        D3DVECTOR* pointNo;
        buffers->vertices->Lock(0, groupId->vertexCount * 12, (void**)&pointNo, 0);
        for (int v = 0; v < groupId->vertexCount; v++, pointNo++) {
            Vec3* vertex = &groupId->vertices[v];
            pointNo->x = vertex->x;
            pointNo->y = vertex->y;
            pointNo->z = vertex->z;
        }
        int endsNo = groupId->lineCount * 2;
        for (int e = 0; e < endsNo; e++, index++)
            *index = groupId->lines[e];
        buffers->indices = new IDirect3DIndexBuffer9*[groupId->meshCount];
        for (int curM = 0; curM < groupId->meshCount; curM++) {
            MeshInfo* mesh = &groupId->meshes[curM];
            GetDevice()->CreateIndexBuffer(mesh->count * 2, 0, D3DFMT_INDEX16, D3DPOOL_MANAGED, &buffers->indices[curM], NULL);
            buffers->indices[curM]->Lock(0, mesh->count * 2, (void**)&index, 0);
            switch (mesh->kind) {
            case 0:
                for (int f = 0; f < mesh->faceCount; f++) {
                    Face* face = &mesh->faces[f];
                    if (face->count == 3) {
                        index[0] = face->corners[0].vertex;
                        index[1] = face->corners[1].vertex;
                        index[2] = face->corners[2].vertex;
                        index += 3;
                    } else {
                        index[0] = face->corners[3].vertex;
                        index[1] = face->corners[0].vertex;
                        index[2] = face->corners[1].vertex;
                        index[3] = face->corners[1].vertex;
                        index[4] = face->corners[2].vertex;
                        index[5] = face->corners[3].vertex;
                        index += 6;
                    }
                }
                break;
            case 1:
                for (int g = 0; g < mesh->faceCount; g++) {
                    Face* edge = &mesh->faces[g];
                    index[0] = edge->corners[0].vertex;
                    index[1] = edge->corners[1].vertex;
                    index += 2;
                }
                break;
            }
            buffers->indices[curM]->Unlock();
        }
        buffers->vertices->Unlock();
        buffers->lines->Unlock();
    }
}

// FUNCTION: GC471 0x005dbe90
void Model::RestMatrix(MeshGroup* group, int joint, Matrix* out)
{
    Joint* bone = &group->joints[joint];
    if (bone->parent >= 0)
        RestMatrix(group, bone->parent, out);
    out->Multiply(bone->local);
}

// FUNCTION: GC471 0x005dbee0
void Model::SetName(const char* newName)
{
    DELETE_ARRAY(name);
    int length = strlen(newName);
    name = new char[length + 1];
    strcpy(name, newName);
    name[length] = 0;
}

// FUNCTION: GC471 0x005dbfb0
void Joint::Release()
{
    DELETE_ARRAY(name);
    DELETE_ARRAY(children);
    DELETE_ARRAY(weights);
    Clear();
}

// FUNCTION: GC471 0x005dc040
void MeshInfo::Release()
{
    for (int i = 0; i < faceCount; i++) {
        DELETE_ARRAY(faces[i].corners);
        faces[i].count = 0;
    }
    DELETE_ARRAY(faces);
    Clear();
}

// FUNCTION: GC471 0x005dc0f0
void MeshInfo::SetFaces(int newCount)
{
    faceCount = newCount;
    faces = new Face[newCount];
}

// FUNCTION: GC471 0x005dc130
bool Model::Parse(const char* data)
{
    OpenData(data, 0);
    groupCount = ReadInt();
    groups = new MeshGroup[groupCount];
    for (int i = 0; i < groupCount; i++) {
        MeshGroup* group = &groups[i];
        group->textureCount = ReadInt();
        group->textureNames = NULL;
        group->textures = NULL;
        if (group->textureCount > 0) {
            group->textureNames = new char*[group->textureCount];
            group->textures = new IDirect3DTexture9*[group->textureCount];
            for (int t = 0; t < group->textureCount; t++) {
                group->textureNames[t] = ReadName();
                group->textures[t] = NULL;
            }
        }
        group->vertexCount = ReadInt();
        group->vertices = new Vec3[group->vertexCount];
        for (int v = 0; v < group->vertexCount; v++) {
            Vec3* vertex = &group->vertices[v];
            vertex->x = ReadFloat();
            vertex->y = ReadFloat();
            vertex->z = ReadFloat();
        }
        group->unknown08[0] = ReadFloat();
        group->unknown08[1] = ReadFloat();
        group->unknown08[2] = ReadFloat();
        group->radius = ReadFloat();
        group->unknown18[0] = ReadFloat();
        group->unknown18[1] = ReadFloat();
        group->unknown18[2] = ReadFloat();
        group->reach = ReadFloat();
        group->meshCount = ReadInt();
        group->meshes = new MeshInfo[group->meshCount];
        for (int mNo = 0; mNo < group->meshCount; mNo++) {
            int faceCount;
            MeshInfo* curMesh = &group->meshes[mNo];
            curMesh->kind = ReadInt();
            curMesh->texture = ReadInt();
            curMesh->count = ReadInt();
            curMesh->unknown14 = 0;
            curMesh->SetFaces(ReadInt());
            faceCount = curMesh->faceCount;
            for (int f = 0; f < faceCount; f++) {
                Face* face = &curMesh->faces[f];
                face->count = ReadInt();
                face->corners = new Corner[face->count];
                for (int oneC = 0; oneC < face->count; oneC++) {
                    Corner* corner = &face->corners[oneC];
                    corner->vertex = ReadInt();
                    corner->uv.x = ReadFloat();
                    corner->uv.y = ReadFloat();
                }
            }
        }
        group->lineCount = ReadInt();
        group->lines = NULL;
        if (group->lineCount > 0) {
            group->lines = new int[group->lineCount * 2];
            for (int e = 0; e < group->lineCount * 2; e++)
                group->lines[e] = ReadInt();
        }
        group->jointCount = ReadInt();
        group->joints = NULL;
        group->roots = NULL;
#ifdef PORT_FILES                 // the original leaves it unset for a model without joints
        group->rootCount = 0;
#endif
        if (group->jointCount <= 0)
            continue;
        int rootCountNo = 0;
        group->joints = new Joint[group->jointCount];
        for (int jNo = 0; jNo < group->jointCount; jNo++) {
            Joint* boneId = &group->joints[jNo];
            boneId->Clear();
            boneId->name = ReadName();
            boneId->parent = ReadInt();
            if (boneId->parent < 0)
                rootCountNo++;
            boneId->childCount = ReadInt();
            if (boneId->childCount > 0) {
                boneId->children = new int[boneId->childCount];
                for (int d = 0; d < boneId->childCount; d++)
                    boneId->children[d] = ReadInt();
            }
            boneId->weightCount = ReadInt();
            if (boneId->weightCount > 0) {
                boneId->weights = new JointWeight[boneId->weightCount];
                for (int w = 0; w < boneId->weightCount; w++) {
                    JointWeight* weight = &boneId->weights[w];
                    weight->vertex = ReadInt();
                    weight->weight = ReadFloat();
                }
            }
            boneId->unknown18[0] = ReadFloat();
            boneId->unknown18[1] = ReadFloat();
            boneId->unknown18[2] = ReadFloat();
            boneId->place.position.x = ReadFloat();
            boneId->place.position.y = ReadFloat();
            boneId->place.position.z = ReadFloat();
            boneId->place.size.x = ReadFloat();
            boneId->place.size.y = ReadFloat();
            boneId->place.size.z = ReadFloat();
            boneId->place.turn.yaw = ReadFloat();
            boneId->place.turn.pitch = -ReadFloat();
            boneId->place.turn.roll = ReadFloat();
            boneId->local = boneId->place.ToMatrix();
        }
        for (int kNo = 0; kNo < group->jointCount; kNo++) {
            Joint* rest = &group->joints[kNo];
            rest->inverse.Identity();
            RestMatrix(group, kNo, &rest->inverse);
            rest->inverse.Invert();
        }
        group->rootCount = rootCountNo;
        if (rootCountNo > 0) {
            int used = 0;
            group->roots = new int[rootCountNo];
            for (int n = 0; n < group->jointCount; n++) {
                Joint* other = &group->joints[n];
                if (other->parent < 0) {
                    group->roots[used] = n;
                    used++;
                }
            }
        }
    }
    MakeBuffers();
    CloseData();
    return true;
}

// FUNCTION: GC471 0x005dc9d0
void Model::Release()
{
    DELETE_ARRAY(name);
    if (shared != NULL) {
        for (int i = 0; i < groupCount; i++) {
            MeshGroup* group = &groups[i];
            if (shared[i].vertices != NULL)
                shared[i].vertices->Release();
            if (shared[i].lines != NULL)
                shared[i].lines->Release();
            if (shared[i].indices != NULL) {
                for (int m = 0; m < group->meshCount; m++)
                    shared[i].indices[m]->Release();
            }
            DELETE_ARRAY(shared[i].indices);
        }
        DELETE_ARRAY(shared);
    }
    for (int j = 0; j < groupCount; j++) {
        MeshGroup* owner = &groups[j];
        DELETE_ARRAY(owner->vertices);
        DELETE_ARRAY(owner->lines);
        for (int n = 0; n < owner->meshCount; n++)
            owner->meshes[n].Release();
        DELETE_ARRAY(owner->meshes);
        for (int t = 0; t < owner->textureCount; t++) {
            DELETE_ARRAY(owner->textureNames[t]);
            if (owner->textures[t] != NULL)
                owner->textures[t]->Release();
        }
        DELETE_ARRAY(owner->textureNames);
        DELETE_ARRAY(owner->textures);
        for (int k = 0; k < owner->jointCount; k++)
            owner->joints[k].Release();
        DELETE_ARRAY(owner->joints);
        DELETE_ARRAY(owner->roots);
    }
    DELETE_ARRAY(groups);
    Clear();
}

// FUNCTION: GC471 0x005dcdf0
bool Model::Load(const char* path)
{
    char* data = LoadFile(path, NULL);
    if (data == NULL)
        return false;
    Parse(data);
    DELETE_ARRAY(data);
    SetName(path);
    return true;
}

// FUNCTION: GC471 0x005dd230
void ModelPose::MakeInstances(int unused)
{
    if (model == NULL)
        return;
    for (int i = 0; i < model->groupCount; i++) {
        MeshGroup* group = &model->groups[i];
        GroupBuffers* buffers = &groupBuffers[i];
        Vec3* onePosed = buffers->posed;
        float* out = buffers->linePoints;
        int usedNo = 0;
        int endsLocal = group->lineCount * 2;
        if (group->jointCount > 0) {
            GetDevice()->CreateIndexBuffer(endsLocal * 2, 0, D3DFMT_INDEX16, D3DPOOL_MANAGED, &buffers->lineIndices, NULL);
            GetDevice()->CreateVertexBuffer(buffers->vertexCount * 12, 0, 0, D3DPOOL_MANAGED, &buffers->lineVertices, NULL);
            D3DVECTOR* point;
            WORD* index = NULL;
            buffers->lineIndices->Lock(0, endsLocal * 2, (void**)&index, 0);
            for (int e = 0; e < endsLocal; e++, index++)
                *index = group->lines[e];
            buffers->lineIndices->Unlock();
            point = NULL;
            buffers->lineVertices->Lock(0, buffers->vertexCount * 12, (void**)&point, 0);
            for (int v = 0; v < buffers->vertexCount; v++, point++) {
                Vec3* vertex = &onePosed[v];
                point->x = vertex->x;
                point->y = vertex->y;
                point->z = vertex->z;
            }
            buffers->lineVertices->Unlock();
        }
        for (int n = 0; n < endsLocal; n++) {
            int atData = group->lines[n];
            Vec3* cornerNo = &onePosed[atData];
            out[usedNo] = cornerNo->x;
            out[usedNo + 1] = cornerNo->y;
            out[usedNo + 2] = cornerNo->z;
            usedNo += 3;
        }
        buffers->lineCount = usedNo / 3;
    }
}

// FUNCTION: GC471 0x005dd4b0
void ModelPose::SetMotion(Motion* newMotion)
{
    motion = newMotion;
}

// FUNCTION: GC471 0x005dd4d0
void ModelPose::Measure()
{
    Vec3 least;
    least.Place(3.40282e38f, 3.40282e38f, 3.40282e38f);
    Vec3 myMost;
    myMost.Place(-3.40282e38f, -3.40282e38f, -3.40282e38f);
    for (int i = 0; i < model->groupCount; i++) {
        MeshGroup* group = &model->groups[i];
        GroupBuffers* buffers = &groupBuffers[i];
        Vec3* curPosed = buffers->posed;
        for (int v = 0; v < group->vertexCount; v++) {
            Vec3* vertex = &curPosed[v];
            least.x = min(vertex->x, least.x);
            least.y = min(vertex->y, least.y);
            least.z = min(vertex->z, least.z);
            myMost.x = max(vertex->x, myMost.x);
            myMost.y = max(vertex->y, myMost.y);
            myMost.z = max(vertex->z, myMost.z);
        }
    }
    low.Set(least);
    high.Set(myMost);
}

// FUNCTION: GC471 0x005dd6b0
void ModelPose::Reset()
{
    model = NULL;
    motion = NULL;
    bufferCount = 0;
    groupBuffers = NULL;
    color.Place(1.0f, 1.0f, 1.0f, 1.0f);
    groupCount = 0;
    groups = NULL;
    time = 0.0f;
    reach = 0.0f;
    low.Place(-3.40282e38f, -3.40282e38f, -3.40282e38f);
    high.Place(3.40282e38f, 3.40282e38f, 3.40282e38f);
    unknown10 = false;
    unknown11 = false;
}

// FUNCTION: GC471 0x005dd790
void ModelPose::PlaceJoint(int group, int joint, Matrix* parent)
{
    MeshGroup* owner = &model->groups[group];
    Joint* boneId = &owner->joints[joint];
    PropNode* nodeId = &groups[group].nodes[joint];
    nodeId->world.Copy(*parent);
    nodeId->world.Multiply(nodeId->local);
    if (boneId->childCount > 0) {
        for (int i = 0; i < boneId->childCount; i++)
            PlaceJoint(group, boneId->children[i], &nodeId->world);
    }
}

// FUNCTION: GC471 0x005dd850
void ModelPose::Skin(int unused)
{
    if (model == NULL)
        return;
    int start[2] = {3, 1};
    for (int i = 0; i < model->groupCount; i++) {
        MeshGroup* group = &model->groups[i];
        GroupBuffers* buffers = &groupBuffers[i];
        if (buffers->vertices == NULL) {
            buffers->vertices = new IDirect3DVertexBuffer9*[group->meshCount];
            for (int n = 0; n < group->meshCount; n++) {
                MeshInfo* info = &group->meshes[n];
                int width1Id = info->texture != -1 ? 5 : 3;
                int stride1Id = width1Id * 4;
                HRESULT result = GetDevice()->CreateVertexBuffer(stride1Id * info->count, 0, 0, D3DPOOL_MANAGED, &buffers->vertices[n], NULL);
            }
        }
        Vec3* onePosed = buffers->posed;
        for (int mNo = 0; mNo < group->meshCount; mNo++) {
            MeshInfo* meshData = &group->meshes[mNo];
            int width = meshData->texture != -1 ? 5 : 3;
            int stride = width * 4;
            float* outId;
            buffers->vertices[mNo]->Lock(0, stride * meshData->count, (void**)&outId, 0);
            float* points = buffers->points[mNo];
            float* uvsNo = buffers->uvs[mNo];
            switch (meshData->kind) {
            case 0: {
                int usedId = 0;
                int usedUvNo = 0;
                for (int f = 0; f < meshData->faceCount; f++) {
                    Face* face = &meshData->faces[f];
                    if (face->count == 3) {
                        for (int oneC = 0; oneC < face->count; oneC++) {
                            Corner* corner = &face->corners[oneC];
                            Vec3* vertexNo = &onePosed[corner->vertex];
                            points[usedId] = vertexNo->x;
                            points[usedId + 1] = vertexNo->y;
                            points[usedId + 2] = vertexNo->z;
                            outId[0] = vertexNo->x;
                            outId[1] = vertexNo->y;
                            outId[2] = vertexNo->z;
                            usedId += 3;
                            if (meshData->texture >= 0) {
                                uvsNo[usedUvNo] = corner->uv.x;
                                uvsNo[usedUvNo + 1] = corner->uv.y;
                                usedUvNo += 2;
                                outId[3] = corner->uv.x;
                                outId[4] = corner->uv.y;
                            }
                            outId += width;
                        }
                    } else if (face->count == 4) {
                        for (int half = 0; half < 2; half++) {
                            for (int dData = 0; dData < 3; dData++) {
                                int turn = (start[half] + dData) % 4;
                                Corner* corner2 = &face->corners[turn];
                                Vec3* curVertex2 = &onePosed[corner2->vertex];
                                points[usedId] = curVertex2->x;
                                points[usedId + 1] = curVertex2->y;
                                points[usedId + 2] = curVertex2->z;
                                outId[0] = curVertex2->x;
                                outId[1] = curVertex2->y;
                                outId[2] = curVertex2->z;
                                usedId += 3;
                                if (meshData->texture >= 0) {
                                    uvsNo[usedUvNo] = corner2->uv.x;
                                    uvsNo[usedUvNo + 1] = corner2->uv.y;
                                    usedUvNo += 2;
                                    outId[3] = corner2->uv.x;
                                    outId[4] = corner2->uv.y;
                                }
                                outId += width;
                            }
                        }
                    }
                }
                buffers->counts[mNo] = usedId / 3;
                break;
            }
            case 1: {
                int used2 = 0;
                for (int g = 0; g < meshData->faceCount; g++) {
                    Face* edge = &meshData->faces[g];
                    for (int eNo = 0; eNo < edge->count; eNo++) {
                        Corner* end = &edge->corners[eNo];
                        Vec3* vertex3 = &onePosed[end->vertex];
                        points[used2] = vertex3->x;
                        points[used2 + 1] = vertex3->y;
                        points[used2 + 2] = vertex3->z;
                        outId[0] = vertex3->x;
                        outId[1] = vertex3->y;
                        outId[2] = vertex3->z;
                        outId += width;
                        used2 += 3;
                    }
                }
                buffers->counts[mNo] = used2 / 3;
                break;
            }
            }
            buffers->vertices[mNo]->Unlock();
        }
    }
}

// FUNCTION: GC471 0x005dde60
void ModelPose::SetModel(Model* newModel)
{
    model = newModel;
    bool jointed = false;
    float widest = 0.0f;
    bufferCount = model->groupCount;
    groupBuffers = new GroupBuffers[bufferCount];
    for (int i = 0; i < model->groupCount; i++) {
        MeshGroup* group = &model->groups[i];
        GroupBuffers* buffers = &groupBuffers[i];
        int mostId = 0;
        bool textured = false;
        buffers->unknown24 = 0;
        if (!textured)
            textured = group->textureCount > 0;
        buffers->vertexCount = group->vertexCount;
        buffers->posed = new Vec3[buffers->vertexCount];
        for (int v = 0; v < buffers->vertexCount; v++)
            buffers->posed[v].Set(group->vertices[v]);
        if (group->jointCount > 0)
            jointed = true;
        buffers->meshCount = group->meshCount;
        buffers->linePoints = NULL;
        buffers->points = new float*[group->meshCount];
        buffers->unknown10 = new float*[group->meshCount];
        buffers->uvs = new float*[group->meshCount];
        buffers->counts = new unsigned[group->meshCount];
        buffers->vertices = NULL;
        buffers->lineVertices = NULL;
        buffers->lineIndices = NULL;
        for (int curM = 0; curM < group->meshCount; curM++) {
            MeshInfo* mesh = &group->meshes[curM];
            buffers->points[curM] = NULL;
            buffers->unknown10[curM] = NULL;
            buffers->uvs[curM] = NULL;
            buffers->counts[curM] = 0;
            if (mesh->count > mostId)
                mostId = mesh->count;
            buffers->points[curM] = new float[mesh->count * 3];
            if (textured)
                buffers->uvs[curM] = new float[mesh->count * 2];
        }
        buffers->lineCount = 0;
        buffers->linePoints = new float[group->lineCount * 2 * 3];
        if (group->radius > widest)
            widest = group->radius;
        if (group->reach > widest)
            widest = group->reach;
    }
    reach = widest;
    groupCount = 0;
    groups = NULL;
    if (jointed) {
        groupCount = newModel->groupCount;
        groups = new PropGroup[groupCount];
        for (int jNo = 0; jNo < groupCount; jNo++) {
            MeshGroup* sourceNo = &model->groups[jNo];
            PropGroup* rig = &groups[jNo];
            rig->count = sourceNo->jointCount;
            rig->nodes = NULL;
            if (rig->count > 0) {
                rig->nodes = new PropNode[rig->count];
                for (int k = 0; k < rig->count; k++) {
                    // The original clears the wrong joint here, by group instead of by k.
#ifdef PORT_FILES                 // which can write past the end
                    rig->nodes[k].place.Clear();
                    rig->nodes[k].local.Identity();
                    rig->nodes[k].world.Identity();
                    rig->nodes[k].turn.Clear();
#else
                    rig->nodes[jNo].place.Clear();
                    rig->nodes[jNo].local.Identity();
                    rig->nodes[jNo].world.Identity();
                    rig->nodes[jNo].turn.Clear();
#endif
                }
            }
        }
    }
}

// FUNCTION: GC471 0x005de3d0
void ModelPose::Release()
{
    for (int i = 0; i < bufferCount; i++) {
        MeshGroup* group = &model->groups[i];
        GroupBuffers* buffers = &groupBuffers[i];
        DELETE_ARRAY(buffers->posed);
        for (int m = 0; m < buffers->meshCount; m++) {
            MeshInfo* mesh = &group->meshes[m];
            DELETE_ARRAY(buffers->points[m]);
            DELETE_ARRAY(buffers->unknown10[m]);
            DELETE_ARRAY(buffers->uvs[m]);
            if (buffers->vertices != NULL && buffers->vertices[m] != NULL)
                buffers->vertices[m]->Release();
        }
        DELETE_ARRAY(buffers->points);
        DELETE_ARRAY(buffers->unknown10);
        DELETE_ARRAY(buffers->uvs);
        DELETE_ARRAY(buffers->vertices);
        if (buffers->lineIndices != NULL)
            buffers->lineIndices->Release();
        if (buffers->lineVertices != NULL)
            buffers->lineVertices->Release();
        DELETE_ARRAY(buffers->counts);
        DELETE_ARRAY(buffers->linePoints);
    }
    DELETE_ARRAY(groupBuffers);
    bufferCount = 0;
    for (int j = 0; j < groupCount; j++) {
        PropGroup* rig = &groups[j];
        if (rig->count > 0) {
            DELETE_ARRAY(rig->nodes);
        }
    }
    DELETE_ARRAY(groups);
    Reset();
}

// FUNCTION: GC471 0x005de750
void ModelPose::PlaceJoints(float seconds)
{
    if (motion == NULL)
        return;
    for (int i = 0; i < model->groupCount; i++) {
        PropGroup* rig = &groups[i];
        for (int jNo = 0; jNo < motion->jointCount; jNo++) {
            JointMotion* boneId = &motion->joints[jNo];
            PropNode* nodeId = &rig->nodes[boneId->joint];
            boneId->At(seconds, &nodeId->place);
            nodeId->local = nodeId->place.ToMatrix();
            if (nodeId->turn.IsSet()) {
                Matrix bend = nodeId->turn.ToMatrix();
                nodeId->local.Multiply(bend);
            }
        }
    }
    for (int kNo = 0; kNo < model->groupCount; kNo++) {
        MeshGroup* group = &model->groups[kNo];
        for (int rNo = 0; rNo < group->rootCount; rNo++) {
            int root = group->roots[rNo];
            Matrix baseNo;
            baseNo.Identity();
            PlaceJoint(kNo, root, &baseNo);
        }
    }
}

// FUNCTION: GC471 0x005de910
void ModelPose::Pose()
{
    if (model == NULL)
        return;
    for (int i = 0; i < model->groupCount; i++) {
        MeshGroup* group = &model->groups[i];
        GroupBuffers* buffers = &groupBuffers[i];
        Vec3* curPosed = buffers->posed;
        for (int v = 0; v < group->vertexCount; v++)
            curPosed[v].Set(group->vertices[v]);
    }
    if (motion == NULL)
        return;
    PlaceJoints(time);
    for (int kNo = 0; kNo < model->groupCount; kNo++) {
        MeshGroup* ownerNo = &model->groups[kNo];
        GroupBuffers* target = &groupBuffers[kNo];
        PropGroup* rig = &groups[kNo];
        Vec3* movedId = target->posed;
        for (int jData = 0; jData < ownerNo->jointCount; jData++) {
            Joint* boneNo = &ownerNo->joints[jData];
            if (boneNo->weights == NULL || boneNo->weightCount == 0)
                continue;
            PropNode* oneNode = &rig->nodes[jData];
            Matrix whole = oneNode->world;
            whole.Multiply(boneNo->inverse);
            for (int w = 0; w < boneNo->weightCount; w++) {
                JointWeight* myWeight = &boneNo->weights[w];
                if (myWeight->weight == 0.0f)
                    continue;
                Vec3 shift = ownerNo->vertices[myWeight->vertex];
                shift.Transform(whole);
                shift -= ownerNo->vertices[myWeight->vertex];
                shift *= myWeight->weight;
                movedId[myWeight->vertex].Add(shift);
            }
        }
    }
}

// FUNCTION: GC471 0x005debc0
void ModelPose::Update(float at)
{
    if (motion == NULL)
        return;
    int whole = (int)at;
    float curLength = 1000.0f / motion->rate;
    int from = (int)(motion->first * curLength);
    int toId = (int)(motion->last * curLength);
    time = (toId - from) * at / 1000.0f;
    Pose();
}
