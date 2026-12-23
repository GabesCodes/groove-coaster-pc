/**
 * @file
 * The sparks a chart lets fly through the scenery, see EffectKey.
 *
 * They do not come from the avatar. `spark.cpp` starts and moves them, `setup.cpp` makes their sprites and draws them.
 */
#pragma once
#include <vector>
#include "stage.h"

class Sprite;

/** One flying spark. 64 bytes. */
struct Spark {
    /** Makes an unset spark. SparkSet::Clear() must follow. */
    // EXTERN: GC471 0x00438370 ??0Spark@@QAE@XZ
    Spark();
    /** Makes the spark free for reuse. */
    void Clear();

    float age;                     ///< +00 Time left in ms, despite the name. Below 0 when the spark is free.
    float life;                    ///< +04 Its whole time, in ms.
    int kind;                      ///< +08 Animation, EffectKey::animation. It is only tested: below 0 is not drawn.
    Vec3 speed;                    ///< +0C The place in the world it was aimed at. Nothing reads it. It is no speed.
    Vec3 position;                 ///< +18 Where it is.
    Vec3 shift;                    ///< +24 How far it moves in a frame.
    Color color;                   ///< +30 Its color, before fading.
};

/**
 * The sparks of the song. There is one object, see Sparks().
 *
 * A chart can have several EffectKey. The one of the present time starts new sparks at a fixed interval.
 */
class SparkSet {
public:
    /** Makes a set of unset sparks. Create() and Clear() must follow. */
    // EXTERN: GC471 0x00438250
    SparkSet();
    /** Does nothing of its own. */
    virtual ~SparkSet() {}
    /**
     * Makes 64 sprites for each effect key of the chart.
     * @param stage  The chart. NULL makes none.
     * @callers CTuneGameManager::MakeSprites()
     */
    void Create(StageData* stage);
    /** Makes all sparks free. Called by CTuneGameManager::LoadStage(). */
    void Clear();
    /**
     * Moves the sparks by a frame and starts new ones if it is time.
     *
     * A new spark is aimed so that in the middle of its life it is at a chosen place of the picture, as far away as the
     * point the camera then looks at. See EffectKey::pattern for the places.
     * @param step   Length of a frame, in ms.
     * @param beat   Length of a beat, in ms.
     * @param time   Song time in ms.
     * @param stage  The chart.
     * @effects Uses rand() for pattern 1.
     * @callers CTuneGameManager::Run()
     */
    void Update(float step, float beat, float time, StageData* stage);
    /**
     * Puts the sprites of all sparks into the list for this frame.
     * @param step  Length of a frame, in ms.
     * @param fade  How long a spark takes to appear and to disappear, in ms. The caller passes a beat.
     * @callers CTuneGameManager::DrawScenery()
     * @quirk All sparks are drawn with the animation of the present effect key, also those that an earlier key started.
     */
    void Draw(float step, float fade);

private:
    /** A free spark, or NULL when all 64 fly. Called by Update(). */
    Spark* Take();
    /**
     * Starts a spark.
     * @param spark       The spark.
     * @param key         The effect key, for animation and color.
     * @param life        How long it flies, in ms.
     * @param x           Where it is to be in the middle of its life, in pixels from the left.
     * @param y           The same from the top.
     * @param depth       A point of the picture as far away as the spark is to be, before the division by w.
     * @param lead        How far it flies in half its life.
     * @param shift       How far it flies in a frame.
     * @param screen      From pixels to -1 to 1.
     * @param projection  From the screen to the camera's space.
     * @param camera      From the camera's space to the world.
     * @callers Update()
     */
    void Start(Spark* spark, EffectKey* key, float life, float x, float y, const Vec4* depth, const Vec3* lead,
               const Vec3* shift, const Matrix* screen, const Matrix* projection, const Matrix* camera);

public:
    Spark sparks[64];              ///< +0004 The sparks.
    int current;                   ///< +1004 Index of the last effect key that was reached, 0 at first.
    std::vector<std::vector<Sprite*> > sprites;               ///< +1008 For each effect key 64 sprites. Not owned.
};
/** The sparks of the song, the only object of its kind. */
// EXTERN: GC471 0x004382c0
SparkSet* Sparks();
