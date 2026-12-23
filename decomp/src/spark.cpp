/**
 * @file
 * Starts and moves the sparks of a chart. See `setup.h`.
 */
#include <stdlib.h>
#include <cmath>
#include "setup.h"

/**
 * The larger value. Works out its arguments twice.
 * @param a  One value.
 * @param b  The other.
 */
#define max(a, b) (((a) > (b)) ? (a) : (b))

// FUNCTION: GC471 0x005ef650
Spark* SparkSet::Take()
{
    for (int i = 0; i < 64; i++) {
        if (sparks[i].age < 0.0f)
            return &sparks[i];
    }
    return NULL;
}

/**
 * Turns degrees into radians.
 * @param degrees  The angle.
 * @return The angle in radians.
 * @callers SparkSet::Update()
 */
// FUNCTION: GC471 0x005ef6a0
static float Radians(float degrees)
{
    return degrees * 0.017453292f;
}

// FUNCTION: GC471 0x005ef6b0
void SparkSet::Start(Spark* spark, EffectKey* key, float life, float x, float y, const Vec4* depth, const Vec3* lead,
                     const Vec3* shift, const Matrix* screen, const Matrix* projection, const Matrix* camera)
{
    spark->age = life;
    spark->life = life;
    Vec4 place;
    place.Place(x, y, 0.0f, 1.0f);
    place.Transform(*screen);
    place.x *= depth->w;
    place.y *= depth->w;
    place.z = depth->z;
    place.w = depth->w;
    place.Transform(*projection);
    place.Transform(*camera);
    spark->position.Take(place);
    spark->shift.Set(*shift);
    spark->position.Subtract(*lead);
    spark->speed.Take(place);
    spark->kind = key->animation;
    spark->color.Set(key->color);
}

// FUNCTION: GC471 0x005ef7b0
void Spark::Clear()
{
    age = -1.0f;
    life = -1.0f;
    kind = -1;
    speed.Place(0.0f, 0.0f, 0.0f);
    position.Place(0.0f, 0.0f, 0.0f);
    shift.Place(0.0f, 0.0f, 0.0f);
    color.Place(1.0f, 1.0f, 1.0f, 0.5f);
}

// FUNCTION: GC471 0x005ef860
void SparkSet::Clear()
{
    for (int i = 0; i < 64; i++) {
        sparks[i].Clear();
    }
}

// FUNCTION: GC471 0x005ef8a0
void SparkSet::Update(float step, float beat, float time, StageData* stage)
{
    for (int i = 0; i < 64; i++) {
        Spark* spark = &sparks[i];
        if (spark->age >= 0.0f) {
            spark->age -= step;
            if (spark->age < 0.0f)
                spark->Clear();
            else
                spark->position += spark->shift;
        }
    }
    int indexValue = stage->EffectIndex((int)time);
    if (indexValue < 0)
        return;
    current = indexValue;
    EffectKey* curKey = &stage->effectKeys[indexValue];
    float passedId = time - stage->effectTimes[indexValue];
    float myInterval = curKey->interval * beat;
    if (floor(passedId / myInterval) == floor((passedId - step) / myInterval))
        return;
    float lifeValue = curKey->life * beat;
    float myMiddle = lifeValue / 2.0f + time;
    float startPtr = max(0.0f, myMiddle - step);
    float oneNext = startPtr + step;
    Vec3 placeNow = stage->PositionAt((int)startPtr);
    Vec3 nextPlace3 = stage->PositionAt((int)oneNext);
    ViewPoint oneView = stage->ViewAt((int)myMiddle, true);
    Matrix tmpScreen;
    tmpScreen.Viewport(0.0f, 0.0f, (float)ScreenWidth(), (float)ScreenHeight());
    Matrix newFromScreen = tmpScreen;
    newFromScreen.Invert();
    Matrix projectionData;
    projectionData.Perspective(75.0f, (float)ScreenWidth() / (float)ScreenHeight(), 1.0f, 1000.0f);
    Matrix fromProjectionId = projectionData;
    fromProjectionId.Invert();
    Matrix cameraNo;
    cameraNo.View(oneView);
    Matrix fromCamera = cameraNo;
    fromCamera.Invert();
    Vec4 depthId;
    depthId.Place(oneView.target.x, oneView.target.y, oneView.target.z, 1.0f);
    depthId.Transform(cameraNo);
    depthId.Transform(projectionData);
    Vec3 moveId = placeNow;
    moveId -= nextPlace3;
    float newLength = moveId.Length();
    Vec3 myShift = curKey->speed;
    myShift *= newLength;
    Vec3 leadNo = myShift;
    leadNo *= lifeValue / 2.0f / step;
    switch (curKey->pattern) {
    case 1: {
        Spark* spark = Take();
        if (spark == NULL)
            return;
        int x = rand() % ScreenWidth();
        int theY = rand() % ScreenHeight();
        Start(spark, curKey, lifeValue, (float)x, (float)theY, &depthId, &leadNo, &myShift, &newFromScreen, &fromProjectionId, &fromCamera);
        break;
    }
    case 2: {
        int left = ScreenWidth() / 2 - (ScreenWidth() / 2 / curKey->spacing + 1) * curKey->spacing;
        int topId = ScreenHeight() / 2 - (ScreenHeight() / 2 / curKey->spacing + 1) * curKey->spacing;
        int right = ScreenWidth() / 2 + (ScreenWidth() / 2 / curKey->spacing + 1) * curKey->spacing;
        int curBottom = ScreenHeight() / 2 + (ScreenHeight() / 2 / curKey->spacing + 1) * curKey->spacing;
        for (int y = topId; y <= curBottom; y += curKey->spacing) {
            for (int x = left; x <= right; x += curKey->spacing) {
                Spark* spark = Take();
                if (spark == NULL)
                    break;
                Start(spark, curKey, lifeValue, (float)x, (float)y, &depthId, &leadNo, &myShift, &newFromScreen, &fromProjectionId, &fromCamera);
            }
        }
        break;
    }
    case 3:
        for (int angleNo = 0; angleNo < 360; angleNo += 60) {
            Spark* spark = Take();
            if (spark == NULL)
                return;
            float x = CosineRadians(Radians((float)angleNo)) * curKey->spacing + ScreenWidth() / 2;
            float y = SineRadians(Radians((float)angleNo)) * curKey->spacing + ScreenHeight() / 2;
            Start(spark, curKey, lifeValue, x, y, &depthId, &leadNo, &myShift, &newFromScreen, &fromProjectionId, &fromCamera);
        }
        break;
    }
}
