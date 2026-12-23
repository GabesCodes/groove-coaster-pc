// Chart loading, note setup, tempo search, path and camera.
/** Keeps the compiler quiet about `strcpy()` and `strcat()`. */
#define _CRT_SECURE_NO_WARNINGS
#include "vector.h"
#include "note.h"
#include "stage.h"
#include "judge.h"
#include "reader.h"
#include <windows.h>
#include <algorithm>
#include <new>
#include <string.h>

/** Entries of #points that StageData::CollectPath() has filled. */
// GLOBAL: GC471 0x007db034
static int collected;
/** Where StageData::CollectPath() puts its points, for StageData::CopyPath(). */
// GLOBAL: GC471 0x007db038
static PathPoint points[1536];
/**
 * Sustained notes have no zone in which a press is too early: Note::earlyStart becomes Note::early.
 *
 * `DeleteMarkMissTime` of `debug.cfg`, 1 in the installed file. Read by the constructor of StageData.
 */
// GLOBAL: GC471 0x0077e5c6
static bool noMissZone;
/**
 * Beats from Note::earlyStart to the note. 0 to use StageData::earlyStarts.
 *
 * `MarkMissTime` of `system.cfg`, 0.45 in the installed file. Read by the constructor of StageData.
 */
// GLOBAL: GC471 0x007f24cc
static float missZoneBeats;

// FUNCTION: GC471 0x005e8870
int StageData::PropIndex(int time, int count, const PropTime* times, float* part)
{
    if (count <= 0)
        return -1;
    int now = time;
    *part = 0.0f;
    for (int i = count - 1; i > 0; i--) {
        const PropTime* key = &times[i];
        if (time < key->time)
            continue;
        if (key->loop == false || i <= 0)
            break;
        if (times[i - 1].loop == false)
            break;
        int myLast = i;
        while (myLast < count - 1 && times[myLast + 1].loop)
            myLast++;
        int end = times[myLast].time;
        int firstData = i;
        while (firstData > 0 && times[firstData - 1].loop)
            firstData--;
        int startNo = times[firstData].time;
        now = (time - startNo) % (end - startNo) + startNo;
        break;
    }
    for (int kNo = count - 1; kNo >= 0; kNo--) {
        const PropTime* key = &times[kNo];
        if (now < key->time)
            continue;
#ifdef PORT_FILES                 // the original reads past the last key; callers ignore the result
        if (key->blend && kNo < count - 1) {
#else
        if (key->blend && kNo < count) {
#endif
            const PropTime* next = &times[kNo + 1];
            *part = ((float)now - (float)key->time) / (next->time - key->time);
        }
        return kNo;
    }
    return -1;
}

// FUNCTION: GC471 0x005e8a00
int StageData::KeyIndex(int time, const int* times, int count)
{
    int low = 0;
    int high = count;
    if (times == NULL || count <= 0)
        return -1;
    while (high > low) {
        int middle = (low + high) / 2;
        if (middle <= 0) {
            return 0;
        } else if (middle >= count - 1) {
            if (times[middle] <= time)
                return middle;
            return middle - 1;
        }
        if (times[middle] <= time && time < times[middle + 1]) {
            return middle;
        } else if (times[middle] > time) {
            high = middle;
        } else if (times[middle] < time) {
            low = middle;
        } else if (times[middle] == times[middle + 1]) {
            return middle;
        }
    }
    return -1;
}

// FUNCTION: GC471 0x005e8b00
bool IsBrightTap(const Note* note)
{
    if (note->kind == MARK_TAP && note->bright == true &&
        (note->offset.x != 0.0f || note->offset.y != 0.0f || note->offset.z != 0.0f))
        return true;
    return false;
}

// FUNCTION: GC471 0x005e8cb0
int Note::PathIndex(int now) const
{
    for (int i = pathCount - 1; i >= 0; i--) {
        if (now > path[i].time)
            return i;
    }
    return -1;
}

// FUNCTION: GC471 0x005e8d10
void TimingTable::Clear()
{
    times = NULL;
    keys = NULL;
}

// FUNCTION: GC471 0x005e8d30
float TimingKey::Length(float beat, float gap)
{
    switch (mode) {
    case 0:
        return value * beat;
    case 1:
        return value;
        break;
    case 3:
        return gap;
    }
    return value * beat;
}

// FUNCTION: GC471 0x005e8d90
int StageData::CutIndex(int time)
{
    int countNo = cuts.size();
    int i;
    for (i = 0; i < countNo; i++) {
        if (time < cuts[i])
            break;
    }
    return i;
}

// FUNCTION: GC471 0x005e8e00
Vec3 StageData::PositionAt(int time)
{
    int index = PathKeyIndex(time);
    if (index >= pathCount - 1 && time >= pathTimes[index])
        return pathKeys[index].position;
    float part = (float)(time - pathTimes[index]) / (pathTimes[index + 1] - pathTimes[index]);
    Vec3 ret;
    ret.Set(pathKeys[index + 1].position);
    ret.Subtract(pathKeys[index].position);
    ret.Scale(part);
    ret.Add(pathKeys[index].position);
    return ret;
}

// FUNCTION: GC471 0x005e8f70
void Note::Ends(float part, Vec3& a, Vec3& b, Vec3& c) const
{
    Vec3 reach = offset;
    a.Set(position);
    a.Add(offset);
    if (arc <= 0 || kind == MARK_SLIDE_HOLD) {
        b.Set(position);
        reach *= part;
        c.Set(a);
        c.Subtract(reach);
    } else {
        float theSpan = arcSpan;
        float turnNo = arcTurn;
        if (-1.0f > theSpan || 1.0f < theSpan)
            LogText("\n---------------------------------------\n hitLen range error \n---------------------------------------\n\n");
        Vec3 rest = reach;
        rest *= 1.0f - theSpan;
        a.Subtract(rest);
        float phaseId = turnNo * part;
        float mySize = SineRadians(phaseId);
        if (mySize < 0.0f)
            mySize *= -1.0f;
        reach *= mySize;
        b.Set(a);
        b.Subtract(reach);
        c.Set(a);
        c.Subtract(reach);
    }
}

// FUNCTION: GC471 0x005e9100
void StageData::CollectPath(float start, float end, float spacing)
{
    int index = PathKeyIndex((int)max(0.0f, start));
    float restNo = 0.0f;
    collected = 0;
    for (int i = index; i < pathCount - 1 && pathTimes[i] < end; i++) {
        PathKey* fromId = &pathKeys[i];
        PathKey* curTo = &pathKeys[i + 1];
        float fromTimeNo = (float)pathTimes[i];
        float toTime = (float)pathTimes[i + 1];
        float beginTime = fromTimeNo;
        float finishTimeId = toTime;
        Vec3 curBegin;
        curBegin = fromId->position;
        Vec3 finishNo;
        finishNo = curTo->position;
        if (fromTimeNo < start) {
            float part = (start - fromTimeNo) / (toTime - fromTimeNo);
            curBegin = curTo->position;
            curBegin.Subtract(fromId->position);
            curBegin *= part;
            curBegin.Add(fromId->position);
            beginTime = start;
        }
        if (toTime > end) {
            float part = (end - fromTimeNo) / (toTime - fromTimeNo);
            finishNo = curTo->position;
            finishNo.Subtract(fromId->position);
            finishNo *= part;
            finishNo.Add(fromId->position);
            finishTimeId = end;
        }
        {
            Vec3 stepNo = finishNo;
            stepNo -= curBegin;
            float length = stepNo.Length();
            if (restNo >= length) {
                restNo -= length;
            } else {
                for (float atNo = restNo; atNo < length; atNo += spacing) {
                    float partNo = atNo / length;
                    Vec3 place = stepNo;
                    place *= partNo;
                    place += curBegin;
                    points[collected].position.Set(place);
                    points[collected].time = (finishTimeId - beginTime) * partNo + beginTime;
                    collected++;
                    restNo = spacing - (length - atNo);
                }
            }
        }
    }
}

// FUNCTION: GC471 0x005e93b0
void TimingTable::Release()
{
    if (times) {
        delete[] times;
        times = NULL;
    }
    if (keys) {
        delete[] keys;
        keys = NULL;
    }
}

// FUNCTION: GC471 0x005e9410
PathPoint* StageData::CopyPath(float start, float end, float spacing, int* count)
{
    PathPoint* result = NULL;
    CollectPath(start, end, spacing);
    result = new PathPoint[collected];
    memcpy(result, points, collected * sizeof(PathPoint));
    *count = collected;
    return result;
}

// FUNCTION: GC471 0x005e94a0
bool TimingTable::Load(int fixed)
{
    Release();
    count = ReadShort();
    times = new int[count];
    keys = new TimingKey[count];
    for (int i = 0; i < count; i++) {
        times[i] = ReadInt();
        keys[i].mode = ReadInt();
        keys[i].value = ReadFloat();
        if (fixed != 0) {
            keys[i].mode = 1;
            keys[i].value = (float)fixed;
        }
    }
    return true;
}

// FUNCTION: GC471 0x005e9590
ViewPoint StageData::ViewAt(int time, bool blend)
{
    ViewPoint output;
    int index = CameraIndex(time);
    CameraKey* from = &cameraKeys[index];
    CameraKey key;
    if (blend && from->blend != 0 && time > cameraTimes[index] && index + 1 < cameraCount && time < cameraTimes[index + 1]) {
        CameraKey* to = &cameraKeys[index + 1];
        switch (from->blend) {
        case 1: {
            float firstParallel = 0.0f;
            float secondParallel = 0.0f;
            ViewPoint secondNo = ViewAt(cameraTimes[index + 1], true);
            ViewPoint firstData = ViewAt(cameraTimes[index], true);
            firstData.SetUp(0.0f);
            secondNo.SetUp(0.0f);
            float part = (float)(time - cameraTimes[index]) / (cameraTimes[index + 1] - cameraTimes[index]);
            float roll = (to->roll - from->roll) * part + from->roll;
            Vec3 curEyeStep = secondNo.eye;
            curEyeStep -= firstData.eye;
            Vec3 targetStep = secondNo.target;
            targetStep -= firstData.target;
            Vec3 upStepId = secondNo.up;
            upStepId -= firstData.up;
            curEyeStep.Scale(part);
            targetStep.Scale(part);
            upStepId.Scale(part);
            output.Assign(firstData);
            output.eye.Add(curEyeStep);
            output.target.Add(targetStep);
            output.up.Add(upStepId);
            output.up.Normalize();
            if (roll != 0.0f) {
                Vec3 ahead = output.target;
                ahead.Subtract(output.eye);
                ahead.Normalize();
                Matrix turn;
                turn.Rotate(ahead, roll);
                output.up.Transform(turn);
            }
            output.tilted = firstData.tilted;
            firstParallel = firstData.parallel;
            secondParallel = secondNo.parallel;
            output.parallel = (secondParallel - firstParallel) * part + firstParallel;
            return output;
            break;
        }
        case 2: {
            int curSpan = cameraTimes[index + 1] - cameraTimes[index];
            int pGone = time - cameraTimes[index];
            float part = (float)pGone / curSpan;
            key.mode = from->mode;
            key.blend = from->blend;
            key.parallel = from->parallel;
            key.distance = (to->distance - from->distance) * part + from->distance;
            key.angle.yaw = (to->angle.yaw - from->angle.yaw) * part + from->angle.yaw;
            key.angle.pitch = (to->angle.pitch - from->angle.pitch) * part + from->angle.pitch;
            key.angle.roll = (to->angle.roll - from->angle.roll) * part + from->angle.roll;
            key.roll = (to->roll - from->roll) * part + from->roll;
            Vec3 theOffsetStep = to->offset;
            theOffsetStep -= from->offset;
            theOffsetStep *= part;
            key.offset = from->offset;
            key.offset += theOffsetStep;
            Vec3 eyeStepId = to->eye;
            eyeStepId -= from->eye;
            eyeStepId *= part;
            key.eye = from->eye;
            key.eye += eyeStepId;
            Vec3 targetStep = to->target;
            targetStep -= from->target;
            targetStep *= part;
            key.target = from->target;
            key.target += targetStep;
            from = &key;
            break;
        }
        }
    }
    switch (from->mode) {
    case 0: {
        Vec3 here = PositionAt(time);
        output.target.Set(here);
        output.target.Add(from->offset);
        Vec3 backNo = from->angle.Forward(from->distance);
        output.eye.Set(backNo);
        output.eye.Add(output.target);
        break;
    }
    case 1: {
        Vec3 here = PositionAt(cameraTimes[index]);
        output.target.Set(here);
        output.target.Add(from->offset);
        Vec3 backNo = from->angle.Forward(from->distance);
        output.eye.Set(backNo);
        output.eye.Add(output.target);
        break;
    }
    case 2:
        if (index - 1 > 0) {
            output = ViewAt(cameraTimes[index] - 1, false);
            return output;
        } else {
            Vec3 here = PositionAt(time);
            output.target.Set(here);
            output.target.Add(from->offset);
            Vec3 backNo = from->angle.Forward(from->distance);
            output.eye.Set(backNo);
            output.eye.Add(output.target);
        }
        break;
    case 3: {
        Vec3 now = PositionAt(time);
        Vec3 heldNo = PositionAt(cameraTimes[index]);
        output.target.Set(now);
        output.target.Add(from->offset);
        output.eye = from->angle.Forward(from->distance);
        output.eye.Add(heldNo);
        output.eye.Add(from->offset);
        break;
    }
    case 4:
        output.target.Set(from->target);
        output.eye.Set(from->eye);
        break;
    case 5: {
        Vec3 here = PositionAt(time);
        output.target.Set(here);
        output.target.Add(from->offset);
        output.eye.Set(from->eye);
        break;
    }
    case 6: {
        Vec3 now = PositionAt(time);
        output.target.Set(from->target);
        Vec3 backNo = from->angle.Forward(from->distance);
        output.eye.Set(backNo);
        output.eye.Add(now);
        break;
    }
    }
    output.up.Place(0.0f, 1.0f, 0.0f);
    output.SetUp(from->roll);
    output.tilted = from->parallel;
    output.parallel = from->parallel ? 1.0f : 0.0f;
    return output;
}

// FUNCTION: GC471 0x005e9f70
void StageData::LoadNotes(int lane)
{
    for (int skip = 0; skip < ReadInt(); skip++)
        SkipString();
    while (noteCounts.size() <= (unsigned)lane) {
        noteCounts.push_back(0);
        noteTimes.push_back(NULL);
        notes.push_back(NULL);
    }
    noteCounts[lane] = ReadInt();
    noteTimes[lane] = new int[noteCounts[lane]];
    notes[lane] = new Note[noteCounts[lane]];
    for (int i = 0; i < noteCounts[lane]; i++) {
        Note* note = &notes[lane][i];
        noteTimes[lane][i] = ReadInt();
        note->kind = (MarkKind)ReadByte();
        note->adlib = ReadByte();
        if (note->adlib != 0)
            note->kind = MARK_TAP;
        note->symbol = ReadShort();
        note->burst = ReadShort();
        note->unknown14 = ReadShort();
        note->effect = ReadShort();
        note->animation = ReadShort();
        note->unknown20 = ReadShort();
        note->unknown24 = ReadShort();
        note->unknown28 = ReadShort();
        note->unknown2C = ReadShort();
        note->flag30 = ReadByte() != 0 ? true : false;
        note->distance = ReadFloat();
        if ((note->kind == MARK_SLIDE || note->kind == MARK_SLIDE_HOLD) && note->distance <= 0.0f)
            note->distance = 1.0f;
        note->direction.yaw = ReadFloat();
        note->direction.pitch = ReadFloat();
        note->direction.roll = 0.0f;
        note->bright = ReadByte() != 0 ? true : false;
        note->stem = ReadByte() != 0 ? true : false;
        note->lead = ReadFloat();
        note->growStart = ReadFloat();
        note->growEnd = ReadFloat();
        note->length = ReadFloat();
        note->color = ReadInt();
        note->burstColor = ReadInt();
        note->arc = ReadInt();
        note->arcSize = ReadFloat();
        note->children = ReadInt();
        note->spacing = ReadFloat();
        note->orbitSpeed = ReadFloat();
        note->orbitAxis.x = ReadFloat();
        note->orbitAxis.y = ReadFloat();
        note->orbitAxis.z = ReadFloat();
        note->unknown84 = ReadInt();
        note->pathCount = 0;
        note->path = NULL;
        for (int k = 0; k < 2; k++)
            note->ribbon[k] = NULL;
    }
}

// FUNCTION: GC471 0x005ea3d0
void StageData::Clear()
{
    if (tempoTimes) {
        delete[] tempoTimes;
        tempoTimes = NULL;
    }
    if (tempos) {
        delete[] tempos;
        tempos = NULL;
    }
    for (unsigned lane = 0; lane < noteCounts.size(); lane++) {
        earlyStarts[lane].Release();
        earlies[lane].Release();
        lates[lane].Release();
        lateEnds[lane].Release();
        for (int i = 0; i < noteCounts[lane]; i++) {
            if (notes[lane][i].path) {
                delete[] notes[lane][i].path;
                notes[lane][i].path = NULL;
            }
            for (int k = 0; k < 2; k++) {
                if (notes[lane][i].ribbon[k]) {
                    delete[] notes[lane][i].ribbon[k];
                    notes[lane][i].ribbon[k] = NULL;
                }
            }
        }
        noteCounts[lane] = 0;
        if (noteTimes[lane]) {
            delete[] noteTimes[lane];
            noteTimes[lane] = NULL;
        }
        if (notes[lane]) {
            delete[] notes[lane];
            notes[lane] = NULL;
        }
    }
    if (routeTimes) {
        delete[] routeTimes;
        routeTimes = NULL;
    }
    if (routeKeys) {
        delete[] routeKeys;
        routeKeys = NULL;
    }
    if (pathTimes) {
        delete[] pathTimes;
        pathTimes = NULL;
    }
    if (pathKeys) {
        delete[] pathKeys;
        pathKeys = NULL;
    }
    if (cameraTimes) {
        delete[] cameraTimes;
        cameraTimes = NULL;
    }
    if (cameraKeys) {
        delete[] cameraKeys;
        cameraKeys = NULL;
    }
    if (effectTimes) {
        delete[] effectTimes;
        effectTimes = NULL;
    }
    if (effectKeys) {
        delete[] effectKeys;
        effectKeys = NULL;
    }
    if (eventTimes) {
        delete[] eventTimes;
        eventTimes = NULL;
    }
    if (eventKeys) {
        delete[] eventKeys;
        eventKeys = NULL;
    }
    if (backTimes) {
        delete[] backTimes;
        backTimes = NULL;
    }
    if (backKeys) {
        delete[] backKeys;
        backKeys = NULL;
    }
    for (int p = 0; p < propCount; p++) {
        if (props[p].showTimes) {
            delete[] props[p].showTimes;
            props[p].showTimes = NULL;
        }
        if (props[p].shows) {
            delete[] props[p].shows;
            props[p].shows = NULL;
        }
        if (props[p].moveTimes) {
            delete[] props[p].moveTimes;
            props[p].moveTimes = NULL;
        }
        if (props[p].moves) {
            delete[] props[p].moves;
            props[p].moves = NULL;
        }
        if (props[p].scaleTimes) {
            delete[] props[p].scaleTimes;
            props[p].scaleTimes = NULL;
        }
        if (props[p].scales) {
            delete[] props[p].scales;
            props[p].scales = NULL;
        }
        if (props[p].turnTimes) {
            delete[] props[p].turnTimes;
            props[p].turnTimes = NULL;
        }
        if (props[p].turns) {
            delete[] props[p].turns;
            props[p].turns = NULL;
        }
        if (props[p].colorTimes) {
            delete[] props[p].colorTimes;
            props[p].colorTimes = NULL;
        }
        if (props[p].colors) {
            delete[] props[p].colors;
            props[p].colors = NULL;
        }
        props[p].Release();
    }
    propCount = 0;
    if (props) {
        delete[] props;
        props = NULL;
    }
    for (int mo = 0; mo < modelCount; mo++) {
        if (models[mo].name) {
            delete[] models[mo].name;
            models[mo].name = NULL;
        }
        if (models[mo].model)
            Models()->FreeModel(models[mo].model);
    }
    modelCount = 0;
    if (models) {
        delete[] models;
        models = NULL;
    }
    for (int te = 0; te < motionCount; te++) {
        if (motions[te].name) {
            delete[] motions[te].name;
            motions[te].name = NULL;
        }
        if (motions[te].motion)
            Models()->FreeMotion(motions[te].motion);
    }
    motionCount = 0;
    if (motions) {
        delete[] motions;
        motions = NULL;
    }
    cuts.clear();
    hasFlags = false;
    flagRows = 0;
    flagColumns = 0;
    flags.clear();
}

// FUNCTION: GC471 0x005eb120
StageData::~StageData()
{
    Clear();
}

// FUNCTION: GC471 0x005eb210
bool StageData::Prepare()
{
    float frameTime = 16.666666f;
    int earlyStartAtNo;
    int curEarlyAt;
    int lateAtNo;
    int lateEndAt;
    for (unsigned laneInfo = 0; laneInfo < noteCounts.size(); laneInfo++) {
        int count = noteCounts[laneInfo];
        int* timesId = noteTimes[laneInfo];
        Note* list = notes[laneInfo];
        TimingTable* curEarlyStartTable = &earlyStarts[laneInfo];
        TimingTable* earlyTableNo = &earlies[laneInfo];
        TimingTable* lateTable = &lates[laneInfo];
        TimingTable* curLateEndTable = &lateEnds[laneInfo];
        earlyStartAtNo = 0;
        curEarlyAt = 0;
        lateAtNo = 0;
        lateEndAt = 0;
        for (int i = 0; i < count; i++) {
            Note* note = &list[i];
            float time = (float)timesId[i];
            note->position = PositionAt(timesId[i]);
            note->offset = note->direction.Forward(note->distance);
            note->tailPosition = note->position;
            if (earlyStartAtNo + 1 < curEarlyStartTable->count && time >= curEarlyStartTable->times[earlyStartAtNo + 1])
                earlyStartAtNo++;
            if (curEarlyAt + 1 < earlyTableNo->count && time >= earlyTableNo->times[curEarlyAt + 1])
                curEarlyAt++;
            if (lateAtNo + 1 < lateTable->count && time >= lateTable->times[lateAtNo + 1])
                lateAtNo++;
            if (lateEndAt + 1 < curLateEndTable->count && time >= curLateEndTable->times[lateEndAt + 1])
                lateEndAt++;
            int newTempoAt = TempoIndex((int)time);
            int tempoId = tempos[newTempoAt];
            float stepId = 16.666666f;
            float curBeat = 60000.0f / tempoId;
            TimingKey* earlyStartKeyId = &curEarlyStartTable->keys[earlyStartAtNo];
            TimingKey* earlyKeyId = &earlyTableNo->keys[curEarlyAt];
            TimingKey* pLateKey = &lateTable->keys[lateAtNo];
            TimingKey* lateEndKeyValue = &curLateEndTable->keys[lateEndAt];
            float theGap = curBeat * 2.0f;
            if (i + 1 < count)
                theGap = timesId[i + 1] - time;
            float unit = curBeat;
            note->time = time;
            note->frame = (int)(time / frameTime);
            note->early = time - earlyKeyId->Length(unit, theGap);
            if (note->kind == MARK_SLIDE)
                note->early -= Config()->slideExtra ? (float)Config()->slideExtra : curBeat * 0.2f;
            note->earlyStart = time - earlyStartKeyId->Length(curBeat, theGap);
            if (missZoneBeats > 0.0f)
                note->earlyStart = note->time - curBeat * missZoneBeats;
            if (!IsLong(note, false)) {
                note->late = pLateKey->Length(unit, theGap) + time;
                if (note->kind == MARK_SLIDE)
                    note->late += Config()->slideExtra ? (float)Config()->slideExtra : curBeat * 0.2f;
                note->lateEnd = lateEndKeyValue->Length(curBeat, theGap) + time;
                note->tail = note->late;
                note->earlyFrame = (int)((note->time - (note->time - note->early) / 2.0f) / stepId);
            } else {
                note->endTime = note->length * curBeat + time;
                note->late = note->endTime;
                note->lateEnd = lateEndKeyValue->Length(curBeat, theGap) + note->endTime;
                note->tail = note->late;
                note->earlyFrame = (int)((note->time - (note->time - note->early) / 2.0f) / stepId);
                if (noMissZone == true)
                    note->earlyStart = note->early;
                note->tailPosition = PositionAt((int)note->tail);
            }
            note->appearTime = max(0.0f, note->time - note->lead * curBeat);
            note->appearFrame = (int)(note->appearTime / stepId);
            note->missTime = note->lateEnd;
            if (note->kind == MARK_MERRY) {
                note->tail = note->spacing * curBeat * note->children + note->late;
                note->missTime = note->spacing * curBeat * note->children + note->lateEnd;
            }
            note->finishTime = curBeat * 4.0f + note->tail;
            note->finishFrame = (int)(note->finishTime / stepId);
            if (i > 0) {
                Note* previous = &list[i - 1];
                if (note->earlyStart < previous->late)
                    note->earlyStart = min(note->early, previous->late);
            }
        }
    }

    {
        bool easyTarget = Options()->itemMode == 2;
        bool theOneHand = Options()->itemMode == 17;
        for (unsigned lane = 0; lane < notes.size(); lane++) {
            for (int i = 0; i < noteCounts[lane]; i++) {
                Note* note = &notes[lane][i];
                switch (note->kind) {
                case MARK_11:
                    note->kind = MARK_SLIDE_HOLD;
                    note->symbol = 35;
                    break;
                case MARK_12:
                case MARK_14:
                    note->kind = MARK_CRITICAL;
                    note->symbol = 32;
                    break;
                case MARK_13:
                    note->kind = MARK_SCRATCH;
                    note->symbol = 11;
                    break;
                }
                note->originalKind = note->kind;
                if (easyTarget == true) {
                    switch (note->kind) {
                    case MARK_SLIDE:
                        note->kind = MARK_TAP;
                        note->symbol = 1;
                        changed = true;
                        break;
                    case MARK_SCRATCH:
                    case MARK_BEAT:
                    case MARK_SLIDE_HOLD:
                    case MARK_DUAL_HOLD:
                        note->kind = MARK_HOLD;
                        note->symbol = 9;
                        changed = true;
                        break;
                    }
                } else if (theOneHand == true) {
                    switch (note->kind) {
                    case MARK_CRITICAL:
                        note->kind = MARK_TAP;
                        note->symbol = 1;
                        changed = true;
                        break;
                    case MARK_DUAL_HOLD:
                        note->kind = MARK_HOLD;
                        note->symbol = 9;
                        changed = true;
                        break;
                    }
                }
            }
        }

        for (unsigned lane = 0; lane < notes.size(); lane++) {
            for (int i = 0; i < noteCounts[lane]; i++) {
                Note* note = &notes[lane][i];
                if (IsNone(note, false) != true) {
                    for (unsigned other = lane + 1; other < notes.size(); other++) {
                        for (int kNo = 0; kNo < noteCounts[other]; kNo++) {
                            Note* pair = &notes[other][kNo];
                            if (IsNone(pair, false) != true) {
                                if (pair->time > note->time) {
                                    break;
                                } else if (pair->time == note->time) {
                                    if (theOneHand == true) {
                                        if (note->kind == MARK_TAP && pair->kind == MARK_TAP) {
                                            pair->kind = MARK_NONE;
                                            changed = true;
                                        } else if (note->kind == MARK_SLIDE && pair->kind == MARK_SLIDE) {
                                            pair->kind = MARK_NONE;
                                            changed = true;
                                        }
                                    } else if (note->kind == MARK_TAP && pair->kind == MARK_TAP) {
                                        note->kind = MARK_CRITICAL;
                                        note->symbol = 32;
                                        pair->kind = MARK_NONE;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

    }

    for (unsigned lane = 0; lane < noteCounts.size(); lane++) {
        for (int i = 0; i < noteCounts[lane]; i++) {
            Note* note = &notes[lane][i];
            switch (note->kind) {
            case MARK_HOLD:
            case MARK_SLIDE_HOLD:
            case MARK_DUAL_HOLD:
                note->path = CopyPath(note->time, note->endTime, 0.2f, &note->pathCount);
                break;
            case MARK_SCRATCH: {
                float spacing = 0.15f;
                float myTurnStep = 45.0f;
                int sides = 2;
                Vec3 radiusNo = {0.2f, 0.0f, 0.0f};
                note->path = CopyPath(note->time, note->endTime, spacing, &note->pathCount);
                if (note->pathCount > 1) {
                    for (int which = 0; which < sides; which++) {
                        note->ribbon[which] = new float[note->pathCount * 3];
                        float* out = note->ribbon[which];
                        for (int kNo = 0; kNo < note->pathCount; kNo++) {
                            int at = kNo * 3;
                            int from = min(note->pathCount - 2, kNo);
                            Vec3 theAhead = note->path[from + 1].position;
                            theAhead -= note->path[from].position;
                            Vec3 pointValue;
                            pointValue.Set(radiusNo);
                            if (which == 1)
                                pointValue.x *= -1.0f;
                            Rotation facingNo;
                            facingNo.FromDirection(theAhead);
                            Matrix frame = facingNo.ToMatrix();
                            theAhead.Normalize();
                            Matrix turn;
                            turn.Rotate(theAhead, kNo * myTurnStep);
                            pointValue.Transform(frame);
                            pointValue.Transform(turn);
                            pointValue.Add(note->path[kNo].position);
                            out[at] = pointValue.x;
                            out[at + 1] = pointValue.y;
                            out[at + 2] = pointValue.z;
                        }
                    }
                }
                break;
            }
            case MARK_BEAT:
                note->path = CopyPath(note->time, note->endTime, 0.55f, &note->pathCount);
                break;
            }
        }
    }

    {
        char path[128];
        for (int i = 0; i < modelCount; i++) {
            ModelName* entry = &models[i];
            strcpy(path, "data/model/");
            strcat(path, entry->name);
            strcat(path, ".tumo");
            entry->model = Models()->LoadModel(path);
        }
        for (int i = 0; i < motionCount; i++) {
            MotionName* entry = &motions[i];
            strcpy(path, "data/model/");
            strcat(path, entry->name);
            strcat(path, ".tusc");
            entry->motion = Models()->LoadMotion(path);
        }
    }
    for (int i = 0; i < propCount; i++) {
        Prop* prop = &props[i];
        if (prop->modelIndex < 0 || prop->modelIndex >= modelCount)
            continue;
        if (models[prop->modelIndex].model) {
            prop->SetModel(models[prop->modelIndex].model);
            if (prop->motionIndex >= 0 && prop->motionIndex < motionCount) {
                prop->SetMotion(motions[prop->motionIndex].motion);
                if (prop->spread.IsSet()) {
                    for (int gNo = 0; gNo < prop->groupCount; gNo++) {
                        PropGroup* group = &prop->groups[gNo];
                        for (int n = 1; n < group->count; n++) {
                            PropNode* node = &group->nodes[n];
                            node->turn.yaw = n * prop->spread.yaw / (group->count - 1);
                            node->turn.pitch = n * prop->spread.pitch / (group->count - 1);
                            node->turn.roll = n * prop->spread.roll / (group->count - 1);
                        }
                    }
                }
            }
            prop->Update(0.0f);
        }
    }
    std::sort(cuts.begin(), cuts.end());

    for (unsigned lane = 0; lane < noteCounts.size(); lane++) {
        for (int i = 0; i < noteCounts[lane]; i++) {
            Note* note = &notes[lane][i];
            switch (note->kind) {
            case MARK_SLIDE:
            case MARK_SLIDE_HOLD: {
                ViewPoint eyeNo = ViewAt((int)note->time, true);
                Matrix projectionData = Projection(eyeNo, 1.0f);
                Matrix myView;
                myView.View(eyeNo);
                Vec3 near_Id;
                Vec3 far_No;
                Vec3 middleLocal;
                note->Ends(1.0f, near_Id, far_No, middleLocal);
                Vec3 aNo = ToScreen(near_Id, projectionData, myView);
                Vec3 theB = ToScreen(far_No, projectionData, myView);
                Vec3 myAcross;
                myAcross.Place(aNo.x - theB.x, aNo.y - theB.y, aNo.z - theB.z);
                Vec3 flatId;
                flatId.Set(myAcross);
                std::swap(flatId.y, flatId.z);
                Rotation angle;
                angle.FromDirection(flatId);
                note->angle.Set(angle);
                break;
            }
            }
        }
    }
    for (unsigned lane = 0; lane < noteCounts.size(); lane++) {
        for (int i = 0; i < noteCounts[lane]; i++) {
            Note* note = &notes[lane][i];
            note->arcSpan = note->arcSize > 1.0f ? 1.0f - (note->arcSize - 1.0f) : note->arcSize;
            note->arcTurn = asinf(note->arcSpan) + note->arc * 3.141592f;
        }
    }
    return true;
}

// FUNCTION: GC471 0x005ecc30
bool StageData::Load(const char* chart, int chartSize, const char* extra, int extraSize, const char* flagData, int flagSize)
{
    Clear();
#ifdef PORT_FILES
    if (!chart || chartSize < 44)      // not even its header is there
        return false;
    LimitData(chart, chartSize);
#endif
    int at;
    int unused = 0;
    unsigned version = 0;
    if (PeekInt(chart, 0) == 44) {
        // the short header has no version
    } else {
        at = PeekInt(chart, 40);
        OpenData(chart, at);
        version = ReadInt();
        CloseData();
    }
    at = PeekInt(chart, 0);
    OpenData(chart, at);
    pathEnd = ReadFloat();
    duration = ReadFloat();
    finish = ReadFloat();
    tempoCount = ReadShort();
    tempoTimes = new int[tempoCount];
    tempos = new int[tempoCount];
    for (int i = 0; i < tempoCount; i++) {
        tempoTimes[i] = ReadInt();
        tempos[i] = ReadInt();
    }
    while (earlyStarts.size() <= 0) {
        TimingTable empty;
        earlyStarts.push_back(empty);
        earlies.push_back(empty);
        lates.push_back(empty);
        lateEnds.push_back(empty);
        earlyStarts.back().Clear();
        earlies.back().Clear();
        lates.back().Clear();
        lateEnds.back().Clear();
    }
    earlyStarts[0].Load(Config()->earlyStart[Options()->difficulty]);
    earlies[0].Load(Config()->early[Options()->difficulty]);
    lates[0].Load(Config()->late[Options()->difficulty]);
    lateEnds[0].Load(Config()->lateEnd[Options()->difficulty]);
    SkipLongString();
    SkipLongString();
    SkipLongString();
    SkipLongString();
    routeBeats = ReadFloat();
    routeSpan = (int)ReadFloat();
    routeAhead = ReadInt();
    routeBehind = ReadInt();
    fog = ReadChar();
    fogDensity = ReadFloat();
    fogColor = ReadInt();
    CloseData();
    at = PeekInt(chart, 4);
    OpenData(chart, at);
    routeCount = ReadInt();
    if (routeCount > 0) {
        routeTimes = new int[routeCount];
        routeKeys = new RouteKey[routeCount];
        for (int i = 0; i < routeCount; i++) {
            routeTimes[i] = ReadInt();
            routeKeys[i].beats = ReadFloat();
            routeKeys[i].color = -1;
            routeKeys[i].blend = false;
            routeKeys[i].fog = false;
            routeKeys[i].fogColor = -1;
            routeKeys[i].fogDensity = 0.0f;
            routeKeys[i].blendFogColor = false;
            routeKeys[i].blendFogDensity = false;
        }
    }
    CloseData();
    at = PeekInt(chart, 8);
    OpenData(chart, at);
    pathCount = ReadInt();
    pathTimes = new int[pathCount];
    pathKeys = new PathKey[pathCount];
    for (int i = 0; i < pathCount; i++) {
        pathTimes[i] = ReadInt();
        pathKeys[i].position.x = ReadFloat();
        pathKeys[i].position.y = ReadFloat();
        pathKeys[i].position.z = ReadFloat();
        pathKeys[i].length = 0.0f;
    }
    CloseData();
    pathLength = 0.0f;
    for (int i = 0; i < pathCount - 1; i++) {
        PathKey* from = &pathKeys[i];
        PathKey* curTo = &pathKeys[i + 1];
        Vec3 stepId = curTo->position;
        stepId.Subtract(from->position);
        from->length = stepId.Length();
        pathLength += from->length;
    }
    at = PeekInt(chart, 12);
    OpenData(chart, at);
    LoadNotes(0);
    CloseData();
    at = PeekInt(chart, 16);
    OpenData(chart, at);
    cameraCount = ReadInt();
    cameraTimes = new int[cameraCount];
    cameraKeys = new CameraKey[cameraCount];
    for (int i = 0; i < cameraCount; i++) {
        cameraTimes[i] = ReadInt();
        cameraKeys[i].mode = ReadChar();
        cameraKeys[i].blend = ReadChar();
        cameraKeys[i].distance = ReadFloat();
        cameraKeys[i].angle.yaw = ReadFloat();
        cameraKeys[i].angle.pitch = ReadFloat();
        cameraKeys[i].angle.roll = 0.0f;
        cameraKeys[i].offset.x = ReadFloat();
        cameraKeys[i].offset.y = ReadFloat();
        cameraKeys[i].offset.z = ReadFloat();
        cameraKeys[i].parallel = ReadChar();
        cameraKeys[i].target.x = ReadFloat();
        cameraKeys[i].target.y = ReadFloat();
        cameraKeys[i].target.z = ReadFloat();
        cameraKeys[i].eye.x = ReadFloat();
        cameraKeys[i].eye.y = ReadFloat();
        cameraKeys[i].eye.z = ReadFloat();
        cameraKeys[i].roll = ReadFloat();
    }
    CloseData();
    at = PeekInt(chart, 20);
    OpenData(chart, at);
    effectCount = ReadInt();
    if (effectCount > 0) {
        effectTimes = new int[effectCount];
        effectKeys = new EffectKey[effectCount];
        for (int i = 0; i < effectCount; i++) {
            effectTimes[i] = ReadInt();
            effectKeys[i].unknown00 = ReadInt();
            effectKeys[i].pattern = ReadInt();
            effectKeys[i].animation = ReadInt();
            effectKeys[i].color.Unpack(ReadInt());
            effectKeys[i].speed.x = ReadFloat();
            effectKeys[i].speed.y = ReadFloat();
            effectKeys[i].speed.z = ReadFloat();
            effectKeys[i].interval = ReadFloat();
            effectKeys[i].life = ReadFloat();
            effectKeys[i].spacing = ReadInt();
            effectKeys[i].spacing = (int)(effectKeys[i].spacing * 1.8f);
        }
    }
    CloseData();
    at = PeekInt(chart, 24);
    OpenData(chart, at);
    eventCount = ReadInt();
    if (eventCount > 0) {
        eventTimes = new int[eventCount];
        eventKeys = new EventKey[eventCount];
        for (int i = 0; i < eventCount; i++) {
            eventTimes[i] = ReadInt();
            eventKeys[i].kind = ReadInt();
            eventKeys[i].color = ReadInt();
        }
    }
    CloseData();
    at = PeekInt(chart, 28);
    OpenData(chart, at);
    CloseData();
    at = PeekInt(chart, 32);
    OpenData(chart, at);
    backCount = ReadInt();
    if (backCount > 0) {
        backTimes = new int[backCount];
        backKeys = new BackKey[backCount];
        for (int i = 0; i < backCount; i++) {
            backTimes[i] = ReadInt();
            backKeys[i].color[0] = ReadInt() | 255;
            backKeys[i].color[1] = ReadInt() | 255;
            backKeys[i].color[2] = ReadInt() | 255;
            backKeys[i].color[3] = ReadInt() | 255;
            backKeys[i].blend = ReadChar();
            backKeys[i].pulse = ReadChar();
            backKeys[i].extended = false;
            backKeys[i].more[0] = 0;
            backKeys[i].more[1] = 0;
            backKeys[i].more[2] = 0;
            backKeys[i].more[3] = 0;
            backKeys[i].more[4] = 0;
        }
    }
    OpenData(chart, at);
    at = PeekInt(chart, 36);
    OpenData(chart, at);
    modelCount = ReadInt();
    models = NULL;
    if (modelCount > 0) {
        models = new ModelName[modelCount];
        for (int i = 0; i < modelCount; i++) {
            models[i].name = ReadName();
            models[i].model = NULL;
        }
    }
    motionCount = ReadInt();
    motions = NULL;
    if (motionCount > 0) {
        motions = new MotionName[motionCount];
        for (int i = 0; i < motionCount; i++) {
            motions[i].name = ReadName();
            motions[i].motion = NULL;
        }
    }
    propCount = ReadInt();
    props = NULL;
    if (propCount > 0) {
        props = new Prop[propCount];
        for (int i = 0; i < propCount; i++) {
            Prop* prop = &props[i];
            prop->modelIndex = ReadInt();
            prop->motionIndex = ReadInt();
            prop->instanced = ReadChar() != 0;
            prop->pulses = ReadChar() != 0;
            prop->staysAtEnd = ReadChar() != 0;
            prop->position.x = ReadFloat();
            prop->position.y = ReadFloat();
            prop->position.z = ReadFloat();
            prop->size.x = ReadFloat();
            prop->size.y = ReadFloat();
            prop->size.z = ReadFloat();
            prop->angle.yaw = ReadFloat();
            prop->angle.pitch = ReadFloat();
            prop->angle.roll = ReadFloat();
            prop->tint.r = ReadFloat();
            prop->tint.g = ReadFloat();
            prop->tint.b = ReadFloat();
            prop->tint.a = ReadFloat();
            prop->spread.yaw = ReadFloat();
            prop->spread.pitch = ReadFloat();
            prop->spread.roll = ReadFloat();
            prop->showCount = ReadInt();
            prop->showTimes = NULL;
            prop->shows = NULL;
            if (prop->showCount > 0) {
                prop->showTimes = new PropTime[prop->showCount];
                prop->shows = new bool[prop->showCount];
                for (int kNo = 0; kNo < prop->showCount; kNo++) {
                    PropTime* key = &prop->showTimes[kNo];
                    key->time = ReadInt();
                    key->loop = ReadByte() != 0 ? true : false;
                    key->blend = ReadByte() != 0 ? true : false;
                    prop->shows[kNo] = ReadByte() != 0 ? true : false;
                }
            }
            prop->moveCount = ReadInt();
            prop->moveTimes = NULL;
            prop->moves = NULL;
            if (prop->moveCount > 0) {
                prop->moveTimes = new PropTime[prop->moveCount];
                prop->moves = new Vec3[prop->moveCount];
                for (int kNo = 0; kNo < prop->moveCount; kNo++) {
                    PropTime* key = &prop->moveTimes[kNo];
                    key->time = ReadInt();
                    key->loop = ReadByte() != 0 ? true : false;
                    key->blend = ReadByte() != 0 ? true : false;
                    prop->moves[kNo].x = ReadFloat();
                    prop->moves[kNo].y = ReadFloat();
                    prop->moves[kNo].z = ReadFloat();
                }
            }
            prop->scaleCount = ReadInt();
            prop->scaleTimes = NULL;
            prop->scales = NULL;
            if (prop->scaleCount > 0) {
                prop->scaleTimes = new PropTime[prop->scaleCount];
                prop->scales = new Vec3[prop->scaleCount];
                for (int kNo = 0; kNo < prop->scaleCount; kNo++) {
                    PropTime* key = &prop->scaleTimes[kNo];
                    key->time = ReadInt();
                    key->loop = ReadByte() != 0 ? true : false;
                    key->blend = ReadByte() != 0 ? true : false;
                    prop->scales[kNo].x = ReadFloat();
                    prop->scales[kNo].y = ReadFloat();
                    prop->scales[kNo].z = ReadFloat();
                }
            }
            prop->turnCount = ReadInt();
            prop->turnTimes = NULL;
            prop->turns = NULL;
            if (prop->turnCount > 0) {
                prop->turnTimes = new PropTime[prop->turnCount];
                prop->turns = new Rotation[prop->turnCount];
                for (int kNo = 0; kNo < prop->turnCount; kNo++) {
                    PropTime* key = &prop->turnTimes[kNo];
                    key->time = ReadInt();
                    key->loop = ReadByte() != 0 ? true : false;
                    key->blend = ReadByte() != 0 ? true : false;
                    prop->turns[kNo].yaw = ReadFloat();
                    prop->turns[kNo].pitch = ReadFloat();
                    prop->turns[kNo].roll = ReadFloat();
                }
            }
            prop->colorCount = ReadInt();
            prop->colorTimes = NULL;
            prop->colors = NULL;
            if (prop->colorCount > 0) {
                prop->colorTimes = new PropTime[prop->colorCount];
                prop->colors = new Color[prop->colorCount];
                for (int kNo = 0; kNo < prop->colorCount; kNo++) {
                    PropTime* key = &prop->colorTimes[kNo];
                    key->time = ReadInt();
                    key->loop = ReadByte() != 0 ? true : false;
                    key->blend = ReadByte() != 0 ? true : false;
                    prop->colors[kNo].Unpack(ReadInt());
                }
            }
            prop->parent = NULL;
            prop->unknownD8 = 0;
            prop->Reset();
        }
    }
    {
        int next = DataPosition();
        if (next < chartSize) {
            {
                at = PeekInt(chart, next);
                OpenData(chart, next + at);
                int routeRows = ReadInt();
                if (routeRows == routeCount) {
                    for (int i = 0; i < routeCount; i++) {
                        routeKeys[i].color = ReadInt();
                        routeKeys[i].blend = ReadByte() != 0;
                    }
                }
            }
            {
                at = PeekInt(chart, next + 4);
                OpenData(chart, next + at);
                int backRows = ReadInt();
                if (backRows == backCount) {
                    for (int i = 0; i < backCount; i++) {
                        backKeys[i].extended = ReadByte() != 0;
                        backKeys[i].more[0] = ReadInt() | 255;
                        backKeys[i].more[1] = ReadInt() | 255;
                        backKeys[i].more[2] = ReadInt() | 255;
                        backKeys[i].more[3] = ReadInt() | 255;
                        backKeys[i].more[4] = ReadInt() | 255;
                    }
                }
            }
            if (version >= 10703) {
                {
                    at = PeekInt(chart, next + 8);
                    OpenData(chart, next + at);
                    int propRows = ReadInt();
                    if (propRows == propCount) {
                        for (int i = 0; i < propCount; i++) {
                            int parent = ReadShort();
                            if (parent >= 0)
                                props[i].parent = &props[parent];
                        }
                    }
                }
                {
                    at = PeekInt(chart, next + 12);
                    OpenData(chart, next + at);
                    int moreRows = ReadInt();
                    if (moreRows == routeCount) {
                        for (int i = 0; i < routeCount; i++) {
                            routeKeys[i].fog = ReadByte() != 0;
                            routeKeys[i].fogColor = ReadInt();
                            routeKeys[i].fogDensity = ReadFloat();
                            routeKeys[i].blendFogColor = ReadByte() != 0;
                            routeKeys[i].blendFogDensity = ReadByte() != 0;
                        }
                    }
                }
            }
        }
    }
    CloseData();
#ifdef PORT_FILES
    LimitData(extra ? extra : chart, extra ? extraSize : chartSize);
#endif
    if (extra) {
        OpenData(extra, 0);
        int done = 0;
        while (done < extraSize) {
            char tag = ReadChar();
            done++;
            if (tag == 0) {
                break;
            } else if (tag > 0 && tag < 4) {
                int size = ReadInt();
                done += size + 4;
                switch (tag) {
                case 1: {
                    cuts.clear();
                    char count = ReadChar();
                    for (int i = 0; i < count; i++) {
                        float cut = ReadFloat();
                        cuts.push_back(cut);
                    }
                    break;
                }
                case 2: {
                    char lane = ReadChar();
                    if (lane < 2) {
                        while ((int)earlyStarts.size() <= lane) {
                            TimingTable empty;
                            earlyStarts.push_back(empty);
                            earlies.push_back(empty);
                            lates.push_back(empty);
                            lateEnds.push_back(empty);
                            earlyStarts.back().Clear();
                            earlies.back().Clear();
                            lates.back().Clear();
                            lateEnds.back().Clear();
                        }
                        earlyStarts[lane].Load(Config()->earlyStart[Options()->difficulty]);
                        earlies[lane].Load(Config()->early[Options()->difficulty]);
                        lates[lane].Load(Config()->late[Options()->difficulty]);
                        lateEnds[lane].Load(Config()->lateEnd[Options()->difficulty]);
                        LoadNotes(lane);
                    } else {
                        SkipData(size - 1);
                    }
                    break;
                }
                case 3: {
                    int count = ReadInt();
                    if (count == propCount) {
                        for (int i = 0; i < count; i++) {
                            char valueId = ReadChar();
                            props[i].unknownD8 = valueId;
                        }
                    }
                    break;
                }
                }
            } else {
                int size = ReadInt();
                done += size + 4;
            }
        }
        CloseData();
    }
#ifdef PORT_FILES
    LimitData(NULL, 0);                // the flags are checked below, as in the original
    if (DataEnded())
        return false;
#endif
    if (flagData) {
        int done = 0;
        OpenData(flagData, 0);
        hasFlags = false;
        flagRows = 0;
        flagColumns = 0;
        flags.clear();
        if (done + 4 <= flagSize) {
            flagRows = ReadInt();
            done += 4;
            if (done + 4 <= flagSize) {
                flagColumns = ReadInt();
                done += 4;
                if (flagRows == propCount) {
                    int size = flagRows * flagColumns;
                    if (done + size <= flagSize) {
                        flags.resize(flagRows);
                        for (int i = 0; i < flagRows; i++) {
                            flags[i].resize(flagColumns, 1);
                            for (int k = 0; k < flagColumns; k++)
                                flags[i][k] = ReadChar();
                        }
                        hasFlags = true;
                    }
                }
            }
        }
        CloseData();
    }
    return true;
}

// FUNCTION: GC471 0x005ef310
StageData::StageData()
{
    tempoTimes = NULL;
    tempos = NULL;
    earlyStarts.clear();
    earlies.clear();
    lates.clear();
    lateEnds.clear();
    noteCounts.clear();
    noteTimes.clear();
    notes.clear();
    routeTimes = NULL;
    routeKeys = NULL;
    pathTimes = NULL;
    pathKeys = NULL;
    cameraTimes = NULL;
    cameraKeys = NULL;
    effectTimes = NULL;
    effectKeys = NULL;
    eventTimes = NULL;
    eventKeys = NULL;
    backTimes = NULL;
    backKeys = NULL;
    modelCount = 0;
    models = NULL;
    motionCount = 0;
    motions = NULL;
    propCount = 0;
    props = NULL;
    cuts.clear();
    hasFlags = false;
    flagRows = 0;
    flagColumns = 0;
    flags.clear();
    noMissZone = Test()->noMissZone == 1 ? true : false;
    missZoneBeats = Config()->missZoneBeats;
    changed = false;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00436d30 ??_GStageData@@UAEPAXI@Z
