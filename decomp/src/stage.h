/**
 * @file
 * One loaded chart: tempo, timing windows, notes, path, camera, background and scenery.
 *
 * StageData::Load() reads `data/stage/<name>.dat` and its two optional companions, StageData::Prepare() works out what
 * the running song needs. Offsets are the original 32-bit layout.
 *
 * Words used here:
 * - **Time**: ms since the song's first frame, unless a field says seconds or beats.
 * - **Key**: a value that holds from its time on. Times and values are two arrays of the same length, sorted by time.
 *   StageData::KeyIndex() finds the key that holds.
 * - **Path**: the line through space that the avatar follows. Its keys say where the avatar is at which time.
 * - **Prop**: one placed model of the scenery.
 * - **Color** as an `int`: RGBA, red in the highest byte.
 */
#pragma once
#include "note.h"

class Model;
struct Motion;

/**
 * Loaded models and motions, shared by file name. 36 bytes, CTuneModelManager in the original.
 *
 * Has a fixed number of slots, 48 and 48. A slot is free while its Model or Motion has no name. Models() is the only
 * one. CTuneGameManager::Run() creates the slots for every song, CTuneGameManager::Free() frees them.
 *
 * @quirk LoadModel() and LoadMotion() count the first user of a freshly loaded file as none. If two users share it, the
 *        first one to let go frees it for both. Our program counts the first user, because it can have two charts at a
 *        time.
 * @quirk CLoaderStage and StageData::Prepare() both count a user for a model, StageData::Clear() takes off one. So the
 *        models of a song stay until Free().
 */
class ModelStore {
public:
    /** Sets nothing. Clear() or Create() must follow. */
    // EXTERN: GC471 0x00436c80
    ModelStore() throw() {}
    /** Frees nothing, see Free(). */
    // EXTERN: GC471 0x00436ca0
    virtual ~ModelStore() {}
    /**
     * Finds a loaded model and counts one more user.
     * @param path  File name, as it was given when loading. Upper and lower case differ.
     * @return The model, or NULL when it is not loaded.
     * @callers CLoaderStage::CMyResourceLoadCallback::Ask()
     */
    Model* FindModel(const char* path);
    /** Forgets all slots without freeing them. Called by CTuneGameManager's constructor and by Free(). */
    void Clear();
    /**
     * Makes empty slots. Does not free earlier ones.
     * @param newModels   Slots for models.
     * @param newMotions  Slots for motions.
     * @callers CTuneGameManager::Run(), with 48 and 48
     */
    void Create(int newModels, int newMotions);
    /**
     * Takes one user off a motion and frees it when none is left. Does nothing for an unknown name.
     * @param path  File name of the motion.
     * @callers FreeMotion()
     */
    void DropMotion(const char* path);
    /**
     * Returns a motion and loads its file if necessary.
     * @param path  File name of the `.tusc` file.
     * @return The motion, or NULL when no slot is free. If the file is missing this is an empty motion without a name,
     *         whose slot still counts as free.
     * @callers StageData::Prepare()
     */
    Motion* LoadMotion(const char* path);
    /**
     * Takes one user off a model and frees it when none is left. Does nothing for an unknown name.
     * @param path  File name of the model.
     * @callers FreeModel()
     */
    void DropModel(const char* path);
    /**
     * Makes a model from a file that has been read already, and counts one user.
     * @param path  File name to remember. An entry with the same name is not looked for.
     * @param data  Contents of the `.tumo` file. Not needed afterwards.
     * @return The model, or NULL when no slot is free.
     * @callers ResourceBoostStageModelData::Loaded()
     */
    Model* AddModel(const char* path, const char* data);
    /** Frees everything, no matter how many users there are. Called by CTuneGameManager::Free(). */
    void Free();
    /**
     * Gives back a motion of LoadMotion().
     * @param motion  The motion. Not NULL.
     * @callers StageData::Clear()
     * @quirk See FreeModel(), it is the same for a motion.
     */
    void FreeMotion(Motion* motion);
    /**
     * Gives back a model.
     * @param model  The model. Not NULL.
     * @callers StageData::Clear()
     * @quirk A model whose file was missing has no name. DropModel() then compares NULL with the name of every model
     *        that is still loaded, which would end the program. No chart of 4.71 or 4.74 gets there: none names a
     *        missing model, and none a missing motion beside two that exist.
     */
    void FreeModel(Model* model);
    /**
     * Returns a model and loads its file if necessary.
     * @param path  File name of the `.tumo` file.
     * @return The model, or NULL when no slot is free. If the file is missing this is an empty model without a name,
     *         whose slot still counts as free.
     * @callers StageData::Prepare(), after CLoaderStage has loaded what is there. So this mostly finds them
     */
    Model* LoadModel(const char* path);

    int modelCount;                ///< +04 Slots for models.
    int* modelIds;                 ///< +08 One per slot, always -1. Nothing reads it.
    Model* models;                 ///< +0C The slots. Free while Model::name is NULL.
    int* modelUses;                ///< +10 Users of each slot. Can be 0 or less, see the quirk above.
    int motionCount;               ///< +14 Slots for motions.
    int* motionIds;                ///< +18 One per slot, always -1. Nothing reads it.
    Motion* motions;               ///< +1C The slots. Free while Motion::name is NULL.
    int* motionUses;               ///< +20 Users of each slot.
};
/** The models and motions of the running song. The only ModelStore. */
// EXTERN: GC471 0x00436cc0
ModelStore* Models();
/**
 * Writes a line to the developers' log. Empty in the original, and in our program too.
 * @param text  The line, with its line end.
 * @callers Note::Ends()
 */
// EXTERN: GC471 0x006314f0
void LogText(const char* text);

/** How far one limit of a note's window is away from the note. 8 bytes. An entry of a TimingTable. */
struct TimingKey {
    int mode;                      ///< Unit of #value: 0 beats, 1 ms, 3 up to the next note, which ignores #value.
                                   ///< Others count as beats.
    float value;                   ///< The distance.

    /**
     * The distance in ms.
     * @param beat  Length of a beat at the note, in ms.
     * @param gap   Time to the lane's next note, in ms. Two beats for the last note.
     * @return Milliseconds.
     * @callers StageData::Prepare()
     */
    float Length(float beat, float gap);
};

/**
 * One of the four limits of a lane's windows, over the course of the song. 12 bytes.
 *
 * StageData has one for each limit and lane. StageData::Prepare() applies them to the notes.
 */
struct TimingTable {
    int count;                     ///< Number of keys. Not set before Load().
    int* times;                    ///< From when each key holds, in ms. Owned.
    TimingKey* keys;               ///< The distances. Owned.

    /** Empties the table without freeing anything. For a new one. */
    void Clear();
    /** Frees the keys. Leaves #count as it is. */
    void Release();
    /**
     * Reads the table from the open chart file.
     * @param fixed  0 to use the chart's values. Else every key gets this many ms, from the operator's `system.cfg`.
     * @return Always true.
     * @callers StageData::Load()
     */
    bool Load(int fixed);
};

/** How the path and the avatar look from a time on. 24 bytes. */
struct RouteKey {
    float beats;                   ///< Beats of the path drawn ahead of the avatar and behind it. Replaces
                                   ///< StageData::routeSpan.
    int color;                     ///< +04 Color of the player's own avatar, not of the path. Its alpha only weakens
                                   ///< the avatar's trail. White if the chart has none.
    bool blend;                    ///< +08 #color runs into the next key's.
    bool fog;                      ///< +09 This key's fog replaces that of the whole chart, StageData::fog.
    int fogColor;                  ///< +0C Color of the fog.
    float fogDensity;              ///< +10 Density for Direct3D's `D3DFOG_EXP2`.
    bool blendFogColor;            ///< +14 #fogColor runs into the next key's, or into the chart's if that has no fog.
    bool blendFogDensity;          ///< +15 The same for #fogDensity.
};

/** A corner of the path. 16 bytes. */
struct PathKey {
    Vec3 position;                 ///< Place of the avatar at this time. The path is straight up to the next key.
    float length;                  ///< Distance to the next key. 0 for the last one.
};

/**
 * Where the camera is from a time on. 68 bytes. StageData::ViewAt() turns it into a ViewPoint.
 *
 * In the table, path is the avatar's place on the path. Arm is the step that #angle and #distance make.
 *
 * | #mode | Looks at | Camera is at |
 * |---|---|---|
 * | 0 | path now + #offset | the same + arm |
 * | 1 | path at the key's time + #offset | the same + arm |
 * | 2 | as the key before it did in its last ms | the same |
 * | 3 | path now + #offset | path at the key's time + #offset + arm |
 * | 4 | #target | #eye |
 * | 5 | path now + #offset | #eye |
 * | 6 | #target | path now + arm |
 */
struct CameraKey {
    int mode;                      ///< +00 0 to 6, see the table.
    int blend;                     ///< +04 How it runs into the next key: 0 not at all, 1 from one finished view to the
                                   ///< other, 2 number by number, in this key's #mode.
    float distance;                ///< +08 Length of the arm.
    Rotation angle;                ///< +0C Direction of the arm, in degrees. The roll is always 0.
    Vec3 offset;                   ///< +18 Added to the place on the path.
    unsigned char parallel;                 ///< +24 Named the wrong way round: 0 is a parallel projection, anything
                                            ///< else perspective.
    Vec3 target;                   ///< +28 Fixed point to look at, for the modes 4 and 6.
    Vec3 eye;                      ///< +34 Fixed place of the camera, for the modes 4 and 5.
    float roll;                    ///< +40 Tilt around the line of sight, in degrees, see ViewPoint::SetUp().

    /** Sets only #angle, to 0. */
    // EXTERN: GC471 0x00436dd0
    CameraKey();
};

/** Bursts of sparks from a time on. 52 bytes. SparkSet::Update() starts them. */
struct EffectKey {
    int unknown00;                 ///< From the chart. Nothing in the decompiled source uses it.
    int pattern;                   ///< +04 Where they start: 1 one spark anywhere on the screen, 2 a grid over the
                                   ///< whole screen, 3 six in a ring around the middle. Others start none.
    int animation;                 ///< +08 Animation in the skin's `effect.dat`.
    Color color;                   ///< +0C Color of the sparks.
    Vec3 speed;                    ///< +1C How far they fly in a frame, in each direction, as a multiple of what the
                                   ///< avatar moves in a frame.
    float interval;                ///< +28 Beats between two bursts.
    float life;                    ///< +2C Beats a spark lasts.
    int spacing;                   ///< +30 Pixels between two sparks of the grid, or radius of the ring. 1.8 times the
                                   ///< number in the chart.

    /** Sets only #color, to white. */
    // EXTERN: GC471 0x00436df0
    EffectKey();
};

/** A moving pattern in the background from a time on. 8 bytes. CTuneGameManager::DrawPatterns() draws it. */
struct EventKey {
    int kind;                      ///< 1 to 7, for DrawPattern1() to DrawPattern7(). Others draw nothing.
    int color;                     ///< Color. Alpha 0 for no pattern.
};

/** Colors of the background from a time on. 48 bytes. The cabinet's lights take their color from the corners. */
struct BackKey {
    int color[4];                  ///< Corners: top left, top right, bottom left, bottom right. Alpha is always 255.
    int blend;                     ///< +10 Not 0: runs into the next key.
    int pulse;                     ///< +14 Not 0: darker, and swings with the beat between 50 and 75 percent.
    bool extended;                 ///< +18 Also use #more. Without it only the four corners count.
    int more[5];                     ///< +1C Center, middle of the top, bottom, left and right edge. Alpha
                                     ///< is always 255.
};

/** A model that a chart names. Its number in StageData::models is what Prop::modelIndex means. 8 bytes. */
struct ModelName {
    char* name;                    ///< File name in `data/model`, without `.tumo`. Owned.
    Model* model;                  ///< The model, held in Models(). NULL before loading. Empty if the file is missing.
};
/** A motion that a chart names, for Prop::motionIndex. 8 bytes. */
struct MotionName {
    char* name;                    ///< File name in `data/model`, without `.tusc`. Owned.
    Motion* motion;                ///< The motion, held in Models(). NULL before loading. Empty if the file is missing.
};

/** When a key of a prop begins, and how it goes on. 8 bytes. StageData::PropIndex() searches these. */
struct PropTime {
    int time;                      ///< When it begins, in ms.
    bool blend;                    ///< +4 Runs into the next key.
    bool loop;                     ///< +5 Part of a loop. Neighboring keys with this repeat as one, from the first to
                                   ///< the last.
};

/** Size, place and angle of a joint. 36 bytes. */
struct Placement {
    /** Normal size, at the origin, not turned. */
    Placement();
    /** All 0, the size too. So it is not the same as a new one. Used by ModelPose::SetModel(). */
    void Clear();
    /**
     * The three as one matrix.
     * @return A matrix that turns a point first, then sizes it, then moves it.
     * @callers Model::Parse(), ModelPose::PlaceJoints()
     */
    Matrix ToMatrix() const;

    Vec3 size;                     ///< +00 Factor in each direction, 1 is normal.
    Vec3 position;                 ///< +0C Place, seen from the parent joint.
    Rotation turn;                 ///< +18 Angle in radians. Rotation is in degrees everywhere else.
};

/** One joint of a posed model. 176 bytes. */
struct PropNode {
    Placement place;               ///< +00 Where the motion puts it at the moment.
    Matrix local;                  ///< +24 From the joint to its parent: #turn first, then #place.
    Matrix world;                  ///< +64 From the joint to the whole model.
    Rotation turn;                 ///< +A4 Extra angle in degrees, see Prop::spread. All 0 for none.
};
/** The joints of one MeshGroup in a pose. 8 bytes. */
struct PropGroup {
    int count;                     ///< Number of joints. 0 for a rigid group.
    PropNode* nodes;               ///< The joints, in the order of MeshGroup::joints. Owned. NULL without joints.
};

/**
 * A Model in a certain pose, ready to be drawn. 0x4C bytes. Props and avatars have one each.
 *
 * In this order: Reset() once, SetModel(), SetMotion(), Update() for the pose, Skin() for the buffers, Draw(). To draw
 * only the edges, MakeInstances() and DrawInstances() take the place of the last two. Does not own the model and the
 * motion, but all its buffers.
 */
class ModelPose {
public:
    /**
     * Writes the model's edges, as posed now, into buffers for DrawInstances(). The faces are left out.
     *
     * Only groups with joints get buffers of their own. The others share those of the model.
     * @param unused  Not used. Always 0.
     * @callers CTuneGameManager::Run(), once per song for a Prop::instanced
     */
    void MakeInstances(int unused);
    /**
     * Sets the motion. Nothing moves before Update().
     * @param newMotion  The motion, not owned. NULL for none.
     * @callers StageData::Prepare(), ResourceBoostModelScene::Loaded()
     */
    void SetMotion(Motion* newMotion);
    /** Works out #low and #high from the pose. Needs a model. Called by CTuneGameManager::Run(). */
    void Measure();
    /** Makes it empty, without freeing anything. For a new one, and called by Release(). */
    void Reset();
    /**
     * Works out PropNode::world of a joint and of everything below it.
     * @param group   Number of the MeshGroup.
     * @param joint   Number of the joint.
     * @param parent  PropNode::world of the parent, or the unit matrix for a root.
     * @callers PlaceJoints()
     */
    void PlaceJoint(int group, int joint, Matrix* parent);
    /**
     * Writes the posed faces and lines into vertex buffers for Draw(). Makes the buffers when there are none yet.
     *
     * A quad becomes two triangles: corners 3 0 1 and 1 2 3.
     * @param unused  Not used. Always 0.
     * @callers CTuneGameManager::Run(), Avatar::Advance(), ResourceBoostModelScene::Loaded()
     */
    void Skin(int unused);
    /**
     * Takes a model and makes room for its pose, which begins as the model at rest. Release() an earlier one first.
     * @param newModel  The model. Not NULL, not owned, and it must outlive this pose.
     * @callers StageData::Prepare(), ResourceBoostModelData::Loaded()
     * @quirk Clears the joints by the number of their group, so most stay as they were made, and with more groups than
     *        joints it writes past the end. Our program clears each one.
     */
    void SetModel(Model* newModel);
    /** Frees all buffers and calls Reset(). The model must still be there. */
    void Release();
    /**
     * Works out all joints for a moment of the motion. Does nothing without a motion.
     * @param seconds  Seconds since the beginning of the motion.
     * @callers Pose()
     */
    void PlaceJoints(float seconds);
    /**
     * Moves the vertices to where the motion has them at #time. Without a motion they are at rest.
     *
     * Each joint adds its shift times JointWeight::weight, on top of the place at rest.
     * @callers Update()
     */
    void Pose();
    /**
     * Poses the model at a moment of its motion. Does nothing without a motion.
     * @param at  Part of the whole motion, 0 to 1. Not a time.
     * @callers StageData::Prepare(), CTuneGameManager::Run(), Avatar::Advance(), ResourceBoostModelScene::Loaded()
     * @quirk Counts from 0 even if Motion::first is later. Only the length is taken from first and last frame.
     */
    void Update(float at);

    /** Whether a model is set. Asked before a prop is posed or drawn. */
    // EXTERN: GC471 0x00405b00
    bool HasModel();
    /**
     * Draws faces and lines in #color. Skin() must have been called.
     * @param world  Despite the name the whole way from the model to the screen: place, camera and projection.
     * @callers CTuneGameManager::DrawProps(), CTuneGameManager::DrawWarmUp(), Avatar::Draw()
     */
    void Draw(const struct D3DXMATRIX* world);
    /**
     * Draws only the edges, MeshGroup::lines, in #color. MakeInstances() must have been called.
     * @param world  The whole way from the model to the screen, as in Draw().
     * @callers CTuneGameManager::DrawProps(), CTuneGameManager::DrawWarmUp()
     */
    void DrawInstances(const struct D3DXMATRIX* world);

    Model* model;                  ///< +00 The model, not owned. NULL for none.
    Motion* motion;                ///< +04 The motion, not owned. NULL for none.
    int bufferCount;               ///< +08 Entries of #groupBuffers, one per group of the model.
    struct GroupBuffers* groupBuffers;                        ///< +0C Posed vertices of each group. Owned.
    bool unknown10;                ///< Set to false. Nothing in the decompiled source reads it.
    bool unknown11;                ///< Set to false. Nothing in the decompiled source reads it.
    int groupCount;                ///< +14 Entries of #groups. 0 when no group of the model has joints.
    PropGroup* groups;             ///< +18 Joints of each group. Owned.
    Color color;                   ///< +1C Color for drawing. White after Reset().
    float time;                    ///< +2C Moment of the motion, in seconds.
    Vec3 low;                      ///< +30 Smallest x, y and z of all vertices, see Measure().
    Vec3 high;                     ///< +3C Largest x, y and z.
    float reach;                   ///< +48 Largest MeshGroup::radius or MeshGroup::reach. Nothing reads it.
};

/**
 * One placed model of the scenery. 220 bytes. CTuneGameManager::DrawProps() draws it.
 *
 * Show, move, scale, turn and color have key lists of their own, each with a count, times and values. All are owned by
 * the StageData. A count of 0 leaves the prop as its fixed values say.
 *
 * A point of the model goes through these in order, see CTuneGameManager::PropMatrix(): scale key, #size, turn key,
 * #angle, move key, #position.
 */
struct Prop : ModelPose {
    int modelIndex;                ///< +4C Number in StageData::models. Without such a model nothing is drawn.
    int motionIndex;               ///< +50 Number in StageData::motions, out of range for none. Only the motion's first
                                   ///< moment is used: nothing updates the pose while the song runs.
    bool instanced;                ///< +54 Draw only the edges, see ModelPose::DrawInstances(). The name is misleading.
    bool pulses;                   ///< +55 Color and brightness swing with the beat.
    bool staysAtEnd;               ///< +56 Does not fade out after StageData::finish.
    Vec3 position;                 ///< +58 Place in the stage.
    Vec3 size;                     ///< +64 Factor in each direction. All 0 counts as normal size.
    Rotation angle;                ///< +70 Angle in degrees.
    Color tint;                    ///< +7C Color without color keys.
    Rotation spread;               ///< +8C Bend in degrees. The last joint is turned by all of it against its
                                   ///< parent, the first by nothing, those between by a part. Needs a motion.
    int showCount;                 ///< +98 Keys for being visible. Without any it always is.
    PropTime* showTimes;           ///< When they begin. PropTime::blend of a key fades it in or out in the 250 ms
                                   ///< before that key.
    bool* shows;                   ///< Whether the prop is visible.
    int moveCount;                 ///< +A4 Keys for moving.
    PropTime* moveTimes;           ///< When they begin.
    Vec3* moves;                   ///< Added to #position.
    int scaleCount;                ///< +B0 Keys for the size.
    PropTime* scaleTimes;          ///< When they begin.
    Vec3* scales;                  ///< Factors on top of #size.
    int turnCount;                 ///< +BC Keys for turning.
    PropTime* turnTimes;           ///< When they begin.
    Rotation* turns;               ///< Degrees, applied before #angle.
    int colorCount;                ///< +C8 Keys for the color.
    PropTime* colorTimes;          ///< When they begin.
    Color* colors;                 ///< Colors that replace #tint.
    Prop* parent;                  ///< +D4 Prop that carries this one: its place and color come on top. NULL for none.
                                   ///< The parent's own parent does not count.
    int unknownD8;                 ///< From block 3 of the `_ext` file, else 0. Nothing in the decompiled source reads
                                   ///< it.

    /** Turns #angle and #spread to 0 and the colors to white. The rest stays unset until StageData::Load(). */
    // EXTERN: GC471 0x00436e10
    Prop();
};

/**
 * One loaded chart. 0x184 bytes.
 *
 * CTuneGameManager::Start() makes an empty one. CLoaderStage reads the files and calls Load(), then the files of the
 * models. CTuneGameManager::LoadStage() then calls Prepare(). After that only the buffers and colors of the props
 * change. The judge copies the notes, and the drawing code reads the rest. StageSet::Current() returns the running one.
 */
class StageData {
public:
    /**
     * Makes an empty chart.
     * @effects Reads two settings into variables shared by all charts: `DeleteMarkMissTime` of `debug.cfg` and
     *          `MarkMissTime` of `system.cfg`.
     */
    StageData();
    /** Frees everything, see Clear(). */
    virtual ~StageData();
    /** Frees the whole chart and gives its models back to Models(). Several counts and #changed keep their values. */
    void Clear();
    /**
     * Reads a chart from its three files. An earlier chart is freed first.
     *
     * The chart file begins with the places of its sections:
     *
     * | Section | Contents |
     * |---|---|
     * | 0 | Lengths, tempo, windows of lane 0, look of the path, fog |
     * | 1 | #routeKeys |
     * | 2 | The path |
     * | 3 | Notes of lane 0 |
     * | 4 | Camera |
     * | 5 | Sparks |
     * | 6 | Background patterns |
     * | 7 | Not used |
     * | 8 | Background colors |
     * | 9 | Models, motions and props |
     * | 10 | Version. A file whose section 0 begins at byte 44 has none |
     *
     * What later versions added follows section 9: colors of the avatar, the center and edges of the background, and
     * from version 10703 on parents of props and fog by key. Each part only counts if it has as many rows as what it
     * adds to.
     *
     * The windows come from `system.cfg` if it has a number for the chosen difficulty, see TimingTable::Load().
     * @param chart      Contents of `<name>.dat`.
     * @param chartSize  Its size in bytes.
     * @param extra      Contents of `<name>_ext.dat`, or NULL. Blocks: 1 #cuts, 2 a further lane with its windows, 3
     *                   Prop::unknownD8.
     * @param extraSize  Its size in bytes.
     * @param flags      Contents of `<name>_clip.dat`, or NULL, see #flags.
     * @param flagSize   Its size in bytes.
     * @return Always true in the original, which reads on behind the end of a damaged file. Our program returns false
     *         for a file that is cut short.
     * @callers CLoaderStage::CMyResourceLoadCallback::Take()
     */
    bool Load(const char* chart, int chartSize, const char* extra, int extraSize, const char* flags, int flagSize);
    /**
     * Works out everything that is not in the file.
     *
     * 1. Times, windows and places of the notes. `MarkMissTime` (0.45 beats) replaces Note::earlyStart unless that
     *    is 0. A slide's window grows on both sides by `SlideOffsetTimingOverride`, or without it by a fifth of a beat.
     * 2. Kinds of notes: #MARK_11 to #MARK_14 become normal kinds. The items EASY TARGET (2) and ONE HAND (17) replace
     *    difficult notes and set #changed. Two taps of two lanes at the same ms become one #MARK_CRITICAL. With ONE
     *    HAND only one of two taps or slides stays.
     * 3. Points along the sustained notes, and the two ribbons of a scratch.
     * 4. Models and motions of the scenery, and the first pose of every prop.
     * 5. Direction of every slide and slide hold, as the camera shows it at the note's time.
     * @return Always true.
     * @effects Loads files through Models(). This needs the Direct3D device.
     * @callers CTuneGameManager::LoadStage()
     * @quirk Moves on by one key of a TimingTable per note at most. If two keys begin between two notes, the next notes
     *        still get an older one.
     */
    bool Prepare();

    /**
     * The tempo at a time.
     * @param time  Milliseconds.
     * @return Index into #tempos, see KeyIndex().
     * @callers MerryOffset(), Prepare(), CTuneGameManager::UpdateFrame()
     */
    // EXTERN: GC471 0x00436bf0
    int TempoIndex(int time);
    /**
     * The corner of the path that was passed last.
     * @param time  Milliseconds.
     * @return Index into #pathKeys, see KeyIndex().
     * @callers PositionAt(), CollectPath(), CTuneGameManager::DrawBand(), SaveLine(), DrawPath()
     */
    // EXTERN: GC471 0x00436c20
    int PathKeyIndex(int time);
    /**
     * The camera key at a time.
     * @param time  Milliseconds.
     * @return Index into #cameraKeys, see KeyIndex().
     * @callers ViewAt()
     */
    // EXTERN: GC471 0x00436c50
    int CameraIndex(int time);
    /**
     * The key for the look of path and avatar.
     * @param time  Milliseconds.
     * @return Index into #routeKeys, see KeyIndex(). The callers check that the key has begun.
     * @callers CTuneGameManager::DrawScenery(), CTuneGameManager::DrawStage()
     */
    // EXTERN: GC471 0x0043b770
    int RouteIndex(int time);
    /**
     * Finds the last key that has begun. The only search for all lists but those of the props.
     * @param time   Milliseconds.
     * @param times  When the keys begin, in ascending order. May be NULL.
     * @param count  Number of keys.
     * @return Index of the key. 0 also before the first key begins, so ask for its time if that matters. -1 only
     *         without keys. Of several keys at exactly `time` it can be any of them.
     * @callers TempoIndex(), PathKeyIndex(), CameraIndex(), RouteIndex(), EffectIndex(), EventIndex(), BackIndex(),
     *          NoteIndex()
     */
    int KeyIndex(int time, const int* times, int count);
    /**
     * The sparks at a time.
     * @param time  Milliseconds.
     * @return Index into #effectKeys, see KeyIndex().
     * @callers SparkSet::Update()
     */
    int EffectIndex(int time);
    /**
     * The background pattern at a time.
     * @param time  Milliseconds.
     * @return Index into #eventKeys, see KeyIndex().
     * @callers CTuneGameManager::DrawPatterns()
     */
    // EXTERN: GC471 0x0043b7a0
    int EventIndex(int time);
    /**
     * The background colors at a time.
     * @param time  Milliseconds.
     * @return Index into #backKeys, see KeyIndex().
     * @callers CTuneGameManager::DrawBackground(), CabinetLights::FollowStage()
     */
    // EXTERN: GC471 0x004121c0
    int BackIndex(int time);
    /**
     * The last note of a lane whose time has come.
     * @param lane  Lane number.
     * @param time  Milliseconds.
     * @return Index into the lane's #notes, see KeyIndex(). -1 without such a lane.
     * @callers CTuneGameManager::UpdateFeedback()
     */
    int NoteIndex(unsigned lane, int time);
    /**
     * Finds the last key of a prop that has begun, and how far it is on the way to the next. Repeats loops.
     * @param time       Milliseconds.
     * @param count      Number of keys.
     * @param times      When the keys begin.
     * @param[out] part  0 to 1 on the way to the next key if PropTime::blend is set, else 0. Not touched without keys.
     * @return Index of the key. -1 before the first key and without keys.
     * @callers CTuneGameManager::PropMatrix(), CTuneGameManager::PropColor(), CTuneGameManager::DrawProps()
     * @quirk If the last key has PropTime::blend, this reads past the end of the list. The callers ignore the result
     *        then. Our program leaves it out.
     */
    int PropIndex(int time, int count, const PropTime* times, float* part);
    /**
     * How many of the #cuts have come.
     * @param time  Milliseconds.
     * @return Number of cuts at or before that time.
     * @callers CTuneGameManager::DrawStage()
     */
    int CutIndex(int time);
    /**
     * The avatar's place on the path.
     *
     * After the last key it stays there. Before the first key it goes on backwards in a straight line. The chart needs
     * at least one key.
     * @param time  Milliseconds.
     * @return Place in the stage.
     * @callers ViewAt(), Prepare(), CTuneGameManager::UpdateFrame(), SparkSet::Update(), and the drawing functions
     */
    Vec3 PositionAt(int time);
    /**
     * The camera at a time, see CameraKey. The chart needs at least one camera key.
     * @param time   Milliseconds.
     * @param blend  False ignores CameraKey::blend and shows the key alone.
     * @return Eye, target, direction of up and kind of projection.
     * @callers CTuneGameManager::UpdateFrame(), Prepare(), SparkSet::Update(), CTuneGameManager::DrawNotes(),
     *          CTuneGameManager::DrawWarmUp()
     * @quirk The key with index 1 cannot hold the view before it (mode 2). Like index 0 it follows the path, as in
     *        mode 0.
     * @quirk A key that holds the last view keeps the tilt of that view. But in a blend of kind 1 from or to such a key
     *        its own CameraKey::roll is used, so the tilt can jump.
     */
    ViewPoint ViewAt(int time, bool blend);

private:
    /**
     * Reads a lane's notes from the open file and makes room for the lane. The rest of a Note is left to Prepare().
     * @param lane  Lane number.
     * @callers Load()
     * @quirk The list of names in front of the notes is skipped with `skip < ReadInt()`, which reads a new number
     *        before each name. That only works if the list is empty.
     */
    void LoadNotes(int lane);
    /**
     * Puts evenly spaced points of the path into a buffer shared by all charts, for CopyPath().
     *
     * The first point is at `start`. The end is only hit by chance.
     * @param start    Milliseconds.
     * @param end      Milliseconds.
     * @param spacing  Distance between two points, in the units of the path.
     * @callers CopyPath()
     * @quirk The buffer has 1,536 entries, and nothing checks that they are enough.
     */
    void CollectPath(float start, float end, float spacing);
    /**
     * Evenly spaced points of the path.
     * @param start       Milliseconds.
     * @param end         Milliseconds.
     * @param spacing     Distance between two points, in the units of the path.
     * @param[out] count  Number of points.
     * @return The points, made with `new[]`. The caller owns them.
     * @callers Prepare()
     */
    PathPoint* CopyPath(float start, float end, float spacing, int* count);

public:
    float pathEnd;                 ///< +004 End of the drawn path, in seconds. #pathTimes can go on after it.
    float duration;                ///< +008 Length of the song, in seconds. The song ends then, and the picture is dark
                                   ///< by then.
    float finish;                  ///< +00C When the play is over, in seconds. In the 100 ms after it scenery and fog
                                   ///< fade out, and the whole path appears.
    int tempoCount;                ///< +010 Number of tempo keys.
    int* tempoTimes;               ///< +014 When they begin, in ms. Beats are counted from there.
    int* tempos;                   ///< +018 Beats per minute, whole numbers.
    std::vector<TimingTable> earlyStarts;                     ///< +01C Per lane: from the start of Note::earlyStart to
                                                              ///< the note. Only used if `MarkMissTime` is 0.
    std::vector<TimingTable> earlies;                         ///< +034 Per lane: from Note::early to the note.
    std::vector<TimingTable> lates;                           ///< +04C Per lane: from the note to Note::late. Not used
                                                              ///< for sustained notes.
    std::vector<TimingTable> lateEnds;                        ///< +064 Per lane: from the note, or its end, to
                                                              ///< Note::lateEnd.
    float routeBeats;              ///< +07C How strongly small sprites fly off behind the own avatar. Fully at the
                                   ///< highest chain level, half and a quarter below. Has nothing to do with beats.
    int routeSpan;                 ///< +080 Beats of the path drawn ahead of the avatar and behind it, while no
                                   ///< RouteKey holds. Behind it is at least one.
    int routeAhead;                ///< +084 Color of the path ahead of the avatar. The alpha is not used.
    int routeBehind;               ///< +088 Color of the path behind it. The alpha is not used.
    unsigned char fog;             ///< +08C Not 0: fog on scenery and path in the whole song.
    float fogDensity;              ///< +090 Its density for `D3DFOG_EXP2`.
    int fogColor;                  ///< +094 Its color.
    int routeCount;                ///< +098 Keys for the look of path and avatar. Can be 0.
    int* routeTimes;               ///< When they begin, in ms.
    RouteKey* routeKeys;           ///< The keys.
    int pathCount;                 ///< +0A4 Corners of the path.
    int* pathTimes;                ///< When the avatar passes them, in ms.
    PathKey* pathKeys;             ///< The corners.
    float pathLength;              ///< +0B0 Length of the whole path. Nothing reads it.
    std::vector<int> noteCounts;                              ///< +0B4 Number of notes per lane.
    std::vector<int*> noteTimes;                              ///< +0CC Time of each note in ms, per lane. Owned.
    std::vector<Note*> notes;                                 ///< +0E4 The notes, per lane, in order of time. Owned.
    int cameraCount;               ///< +0FC Number of camera keys.
    int* cameraTimes;              ///< When they begin, in ms.
    CameraKey* cameraKeys;         ///< The keys.
    int effectCount;               ///< +108 Keys for sparks. Can be 0.
    int* effectTimes;              ///< When they begin, in ms.
    EffectKey* effectKeys;         ///< The keys.
    int eventCount;                ///< +114 Keys for background patterns. Can be 0.
    int* eventTimes;               ///< When they begin, in ms.
    EventKey* eventKeys;           ///< The keys.
    int backCount;                 ///< +120 Keys for background colors. Can be 0.
    int* backTimes;                ///< When they begin, in ms.
    BackKey* backKeys;             ///< The keys.
    int modelCount;                ///< +12C Models that the scenery uses.
    ModelName* models;             ///< Their names, and the models after loading.
    int motionCount;              ///< +134 Motions that the scenery uses.
    MotionName* motions;           ///< Their names, and the motions after loading.
    int propCount;                 ///< +13C Number of props.
    Prop* props;                   ///< The props.
    std::vector<float> cuts;                                  ///< +144 Times in ms, sorted. At each one the drawn lead
                                                              ///< or lag of the other players is taken back to 0.
    bool hasFlags;                 ///< +15C #flags is filled.
    int flagRows;                  ///< +160 Rows of #flags. Must be #propCount.
    int flagColumns;               ///< +164 Frames in #flags.
    std::vector<std::vector<unsigned char> > flags;                    ///< +168 For each prop and frame (1/60 second)
                                                                       ///< whether to draw it. 0 is no. Saves the test
                                                                       ///< whether it is on the screen.
    bool changed;                  ///< +180 An item replaced notes. ScoreState asks for it.
};
