/**
 * @file
 * Skinned models (`.tumo`) and their motions (`.tusc`), as the game loads them.
 *
 * A Model is a list of groups. Each MeshGroup has its own vertices, meshes, edges and joints. A Motion moves the
 * joints: nine curves for each, over time. A ModelPose puts both together. The reader of these files is in `reader.h`.
 *
 * Offsets are the original 32-bit layout. Class and member names are working names.
 *
 * @unsure The interpolation modes and the behavior outside the keys have the same numbers and formulas as the envelopes
 *         of the modeling program LightWave 3D. Nothing in the original names it.
 */
#pragma once
#include "stage.h"
#include "d3dx.h"

/** One key of a Curve. 36 bytes. */
struct MotionKey {
    int mode;                      ///< +00 How the curve gets here from the key before: 0 smooth, from #tension,
                                   ///< #continuity and #bias, 1 and 2 smooth with given slopes, 3 straight, 4 holds the
                                   ///< old value until here, 5 with explicit handles.
    float time;                    ///< +04 Seconds.
    float value;                   ///< +08 Value of the curve at that time.
    float tension;                 ///< +0C Mode 0: tension. Modes 1 and 2: slope on arriving. Mode 5: time of the
                                   ///< handle before the key, seen from the key.
    float continuity;              ///< +10 Mode 0: continuity. Modes 1 and 2: slope on leaving. Mode 5: value of the
                                   ///< handle before the key, seen from the key.
    float bias;                    ///< +14 Mode 0: bias. Mode 5: time of the handle after the key, seen from the key.
    float outValue;                ///< +18 Mode 5: value of the handle after the key, seen from the key. For the last
                                   ///< key also the slope after it, per second, if Curve::after is 5. With mode 3 the
                                   ///< last line goes on.
    float unknown1C;               ///< For the first key the slope before it, per second, if Curve::before is 5. With
                                   ///< mode 3 the first line goes on. Else not used.
    float unknown20;               ///< From the file. Nothing in the decompiled source uses it.
};

/** One number that changes over time. 16 bytes. JointMotion has nine of them. */
struct Curve {
    /** Empties the curve without freeing anything. */
    void Clear();
    /** Frees the keys and calls Clear(). */
    void Release();
    /**
     * Finds the last key that has been reached.
     * @param time  Seconds.
     * @return Index of the key. 0 also before the first one.
     * @callers At()
     */
    int Find(float time);
    /**
     * The slope on arriving at a key.
     * @param from  Index of the key before.
     * @param to    Index of the key. MotionKey::mode of this one counts.
     * @return Change of the value over the whole stretch between the two keys.
     * @callers At(), only for the modes 0 to 2. The code for the others never runs
     */
    float SlopeIn(int from, int to);
    /**
     * The slope on leaving a key.
     * @param from  Index of the key. MotionKey::mode of this one counts.
     * @param to    Index of the key after it.
     * @return Change of the value over the whole stretch between the two keys.
     * @callers At(), Bend()
     */
    float SlopeOut(int from, int to);
    /**
     * The value between two keys if the second has explicit handles, mode 5.
     *
     * The handles bend time as well as value. So this first searches the point of the curve that has the wanted time,
     * see SolveBezier().
     * @param from  Index of the key before `time`.
     * @param to    Index of the key after it.
     * @param time  Seconds.
     * @return The value.
     * @callers At()
     */
    float Bend(int from, int to, float time);
    /**
     * The value at a time.
     * @param time  Seconds.
     * @return The value. 0 without keys, and always the same with only one.
     * @callers JointMotion::At()
     * @quirk The swing (3 in #before and #after) is not a clean one. After the last key it begins with a forward pass,
     *        so the value jumps there. Before the first key every second pass stands still at the last value.
     */
    float At(float time);

    int before;                    ///< +00 What comes before the first key: 0 the value 0, 1 the first value, 2 the
                                   ///< curve again and again, 3 the same but every other time backwards, 4 repeated and
                                   ///< moved on by its whole rise each time, 5 straight on.
    int after;                     ///< +04 The same for what comes after the last key.
    int count;                     ///< +08 Number of keys.
    MotionKey* keys;               ///< +0C The keys, in order of time. Owned.
};

/** How one joint moves. 16 bytes. */
struct JointMotion {
    /** Empties it without freeing anything. */
    void Clear();
    /** Frees name and curves and calls Clear(). */
    void Release();
    /**
     * Where the joint is at a time.
     * @param time      Seconds.
     * @param[out] out  Size, place and angle. The pitch has the opposite sign of the file's.
     * @return A copy of `out`.
     * @callers ModelPose::PlaceJoints(), which ignores the copy
     */
    Placement At(float time, Placement* out);

    char* name;                    ///< +00 The joint's name. Nothing reads it. Owned.
    int joint;                     ///< +04 Number of the joint in MeshGroup::joints. -1 for none.
    int count;                     ///< +08 Number of curves. At() needs nine.
    Curve* curves;                 ///< +0C Place x y z, then yaw, pitch, roll in radians, then size x y z. Owned.
};

/** A motion for the joints of a model, from a `.tusc` file. 28 bytes. */
struct Motion {
    /** Empties it without freeing anything. For a new one. */
    void Clear();
    /** Frees everything and calls Clear(). */
    void Release();
    /**
     * Sets the name by which ModelStore finds it.
     * @param newName  File name. Copied.
     * @callers Load()
     */
    void SetName(const char* newName);
    /**
     * Reads the contents of a file. Does not free earlier ones.
     * @param data  The `.tusc` file. Not needed afterwards.
     * @return Always true.
     * @callers Load(), ResourceBoostModelScene::Loaded()
     */
    bool Parse(const char* data);
    /**
     * Loads a file and names the motion after it.
     * @param path  File name.
     * @return False if the file is missing. The motion is not changed then.
     * @callers ModelStore::LoadMotion()
     */
    bool Load(const char* path);

    char* name;                    ///< +00 File name, NULL while the slot in ModelStore is free. Owned.
    int rate;                      ///< +04 Frames per second.
    int first;                     ///< +08 First frame. Only for the length, see ModelPose::Update().
    int last;                      ///< +0C Last frame.
    int unknown10;                 ///< From the file. Nothing in the decompiled source uses it.
    int jointCount;                ///< +14 Number of joints that move.
    JointMotion* joints;           ///< +18 One per joint. Owned.
};

/** A place in a texture. 8 bytes. */
struct Vec2 {
    /** Sets both to 0. */
    Vec2();
    float x,                       ///< From the left, 0 to 1 for the whole texture.
          y;                       ///< From the top, 0 to 1.
};

/** One corner of a face. 12 bytes. */
struct Corner {
    int vertex;                    ///< Number of the vertex in MeshGroup::vertices.
    Vec2 uv;                       ///< Its place in the texture.
};

/** A triangle, quad or line. 8 bytes. */
struct Face {
    int count;                     ///< Number of corners: 3 or 4, for a line 2.
    Corner* corners;               ///< The corners. Owned.
};

/** Faces with the same texture, or lines. 24 bytes. */
struct MeshInfo {
    /** Empties it without freeing anything. */
    void Clear();
    /** Frees the faces and calls Clear(). */
    void Release();
    /**
     * Makes room for the faces. Does not free earlier ones.
     * @param newCount  Number of faces.
     * @callers Model::Parse()
     */
    void SetFaces(int newCount);

    int kind;                      ///< +00 0 triangles and quads, 1 lines.
    int texture;                   ///< +04 Index into MeshGroup::textures, -1 for none.
    int count;                     ///< +08 Corners to draw, with 6 for each quad.
    int faceCount;                 ///< +0C Number of faces.
    Face* faces;                   ///< +10 The faces. Owned.
    int unknown14;                 ///< Set to 0. Nothing in the decompiled source reads it.
};

/** How strongly a joint moves a vertex. 8 bytes. */
struct JointWeight {
    int vertex;                    ///< Number of the vertex in MeshGroup::vertices.
    float weight;                  ///< 0 to 1. Several joints can share a vertex.
};

/** One joint of a model at rest. 200 bytes. */
struct Joint {
    /** Makes a joint without parent, at the origin, without freeing anything. */
    void Clear();
    /** Frees everything and calls Clear(). */
    void Release();

    char* name;                    ///< +00 Name from the file. Nothing reads it. Owned.
    int parent;                    ///< +04 Number of the parent joint, -1 for a root.
    int childCount;                ///< +08 Number of children.
    int* children;                 ///< +0C Their numbers. Owned.
    int weightCount;               ///< +10 Number of vertices that it moves.
    JointWeight* weights;          ///< +14 These vertices. Owned.
    float unknown18[3];            ///< From the file. Nothing in the decompiled source uses it.
    Placement place;               ///< +24 Place at rest, seen from the parent.
    Matrix local;                  ///< +48 #place as a matrix, from the joint to its parent.
    Matrix inverse;                ///< +88 From the model to the joint, at rest. With PropNode::world it gives the way
                                   ///< from the place at rest to the posed one.
};

/** A part of a model with vertices and joints of its own. 84 bytes. */
struct MeshGroup {
    int vertexCount;               ///< +00 Number of vertices.
    Vec3* vertices;                ///< +04 Their places at rest. Owned.
    float unknown08[3];            ///< From the file. Nothing in the decompiled source uses it.
    float radius;                  ///< +14 A size from the file. Only goes into ModelPose::reach.
    float unknown18[3];            ///< From the file. Nothing in the decompiled source uses it.
    float reach;                   ///< +24 Another size from the file. Only goes into ModelPose::reach.
    int lineCount;                 ///< +28 Number of edges.
    int* lines;                    ///< +2C The edges, two vertex numbers each. Owned.
    int meshCount;                 ///< +30 Number of meshes.
    MeshInfo* meshes;              ///< +34 The meshes. Owned.
    int textureCount;              ///< +38 Number of textures.
    char** textureNames;           ///< +3C File names in `data/model`, without `.png`. Owned.
    IDirect3DTexture9** textures;  ///< +40 The textures. NULL until LoadedModel::AskTextures() has them, which is only
                                   ///< called for avatars. Owned.
    int jointCount;                ///< +44 Number of joints. 0 for a rigid group.
    Joint* joints;                 ///< +48 The joints. Owned.
    int rootCount;                 ///< +4C Number of joints without a parent. The original leaves it unset if there are
                                   ///< no joints.
    int* roots;                    ///< +50 Their numbers. Owned.
};

/** A group's buffers at rest, shared by all copies of the model. 16 bytes. Model::MakeBuffers() fills them. */
struct SharedBuffers {
    IDirect3DIndexBuffer9* lines;       ///< Ends of all edges, 16 bits each.
    IDirect3DVertexBuffer9* vertices;   ///< All vertices, x y z.
    int lineCount;                 ///< +08 Entries of #lines, two per edge.
    IDirect3DIndexBuffer9** indices;    ///< Corners of the faces, one buffer per mesh.
};

/** A model as loaded from a `.tumo` file, at rest. 16 bytes. ModelPose poses and draws it. */
class Model {
public:
    /** Empties it without freeing anything. For a new one. */
    void Clear();
    /** Frees everything, with buffers and textures, and calls Clear(). */
    void Release();
    /** Makes the buffers of all groups, once. Needs the Direct3D device. Called by Parse(). */
    void MakeBuffers();
    /**
     * Adds the way from a joint at rest to the whole model.
     * @param group         The group.
     * @param joint         Number of the joint.
     * @param[in,out] out   Multiplied by the matrices from the root down to the joint. Start with the unit matrix.
     * @callers Parse()
     */
    void RestMatrix(MeshGroup* group, int joint, Matrix* out);
    /**
     * Sets the name by which ModelStore finds it.
     * @param newName  File name. Copied.
     * @callers Load(), ModelStore::AddModel(), CCommon3DModel::Load()
     */
    void SetName(const char* newName);
    /**
     * Reads the contents of a file and makes the buffers. Does not free an earlier model.
     * @param data  The `.tumo` file. Not needed afterwards.
     * @return Always true.
     * @callers Load(), ModelStore::AddModel(), ResourceBoostModelData::Loaded(), CCommon3DModel::Load()
     * @quirk Leaves MeshGroup::rootCount unset for a group without joints. Our program sets it to 0.
     */
    bool Parse(const char* data);
    /**
     * Loads a file and names the model after it.
     * @param path  File name.
     * @return False if the file is missing. The model is not changed then.
     * @callers ModelStore::LoadModel()
     */
    bool Load(const char* path);
    /**
     * The texture of a mesh.
     * @param group  Number of the group.
     * @param mesh   Number of the mesh.
     * @return The texture, or NULL if it has none or it is not loaded. Not for the caller to release.
     * @callers ModelPose::Draw()
     */
    IDirect3DTexture9* TextureOf(int group, int mesh);
    /**
     * The shared buffers with the edges of a group.
     * @param group          Number of the group.
     * @param[out] vertices  All its vertices, at rest.
     * @param[out] indices   Two entries per edge.
     * @return Number of entries.
     * @callers ModelPose::DrawInstances(), CCommon3DTask::DrawScene()
     */
    // EXTERN: GC471 0x005db8d0
    int Instance(int group, IDirect3DVertexBuffer9** vertices, IDirect3DIndexBuffer9** indices);
    /**
     * The shared buffers with the faces of a mesh.
     * @param group          Number of the group.
     * @param mesh           Number of the mesh.
     * @param[out] vertices  All vertices of the group, at rest.
     * @param[out] indices   The corners, three per triangle.
     * @return Number of corners.
     * @callers ModelPose::Draw(), CCommon3DTask::DrawScene()
     */
    int Buffers(int group, int mesh, IDirect3DVertexBuffer9** vertices, IDirect3DIndexBuffer9** indices);

    SharedBuffers* shared;         ///< +00 Buffers at rest, one entry per group. Owned.
    char* name;                    ///< +04 File name, NULL while the slot in ModelStore is free. Owned.
    int groupCount;                ///< +08 Number of groups.
    MeshGroup* groups;             ///< +0C The groups. Owned.
};

/** What a ModelPose keeps for one group: the posed vertices, in memory and for the graphics card. 52 bytes. */
struct GroupBuffers {
    int vertexCount;               ///< +00 Number of vertices.
    Vec3* posed;                   ///< +04 Where the vertices are now, see ModelPose::Pose().
    int meshCount;                 ///< +08 Number of meshes.
    float** points;                ///< +0C A copy of what #vertices has, x y z per corner, for each mesh. Nothing uses
                                   ///< it.
    float** unknown10;             ///< One pointer per mesh, always NULL.
    float** uvs;                   ///< +14 A copy of the texture places, for each mesh. NULL if the group has no
                                   ///< textures. Nothing uses it.
    float* linePoints;             ///< +18 A copy of the ends of the edges, x y z each. Nothing uses it.
    unsigned lineCount;            ///< +1C Ends of edges to draw. 0 before ModelPose::MakeInstances().
    unsigned* counts;              ///< +20 Corners to draw, for each mesh. 0 before ModelPose::Skin().
    int unknown24;                 ///< Set to 0. Nothing in the decompiled source reads it.
    IDirect3DVertexBuffer9** vertices;                        ///< +28 Posed corners of each mesh: x y z, with a texture
                                                              ///< also u v. NULL before ModelPose::Skin().
    IDirect3DVertexBuffer9* lineVertices;                     ///< +2C Posed vertices for the edges. NULL without
                                                              ///< joints.
    IDirect3DIndexBuffer9* lineIndices;                       ///< +30 Ends of the edges. NULL without joints.
};

/**
 * Reads a whole file. Our program has its own version, which looks in several folders.
 * @param path       File name.
 * @param[out] size  Size in bytes. May be NULL. Not touched if the file is missing.
 * @return The contents, made with `new[]`, for the caller to free. NULL if the file is missing.
 * @callers Model::Load(), Motion::Load(), CTuneGameParamManager::Load()
 */
char* LoadFile(const char* path, int* size);
