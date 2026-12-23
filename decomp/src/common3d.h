/**
 * @file
 * The moving 3D tunnel behind the menus, its camera and models.
 *
 * CCommon3DTask is there from the start of the program to its end. The screens only open and close it. The names of
 * the `gw` classes are the engine's, their members are working names.
 */
#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include "d3dx.h"
#include "model.h"
#include "task.h"

/** Where a camera stands and looks. 36 bytes. */
struct ViewAxes {
    D3DXVECTOR3 eye;               ///< Position.
    D3DXVECTOR3 direction;         ///< Where it looks, seen from #eye. Length 1.
    D3DXVECTOR3 up;                ///< Which way is up. Always y.
};

/**
 * A camera moved with the keyboard, for the developers.
 *
 * Complete, but the game never uses it, see CCommon3DCamera::free. All keys need Control: the arrow keys turn, W, A, S
 * and D move.
 */
class CMwDx9FPSView {
public:
    /** Same as Reset(). */
    CMwDx9FPSView() throw();
    /** Does nothing. */
    virtual ~CMwDx9FPSView();
    /** Back to 5 units before the center, looking along z. */
    void Reset();
    /**
     * Reads the keyboard and moves the camera for one frame. Turning goes by 0.02 radians.
     * @param speed  Factor for moving. 1 is 0.25 units per frame.
     * @callers CCommon3DCamera::Update()
     */
    void Update(float speed);
    /** The camera as ViewMatrix() needs it. Called by CCommon3DCamera::View(). */
    ViewAxes Axes();

    D3DXVECTOR3 eye;               ///< +04 Position.
    D3DXVECTOR3 angles;            ///< +10 Radians: x up and down, at most 0.01 short of straight up or down, y around.
                                   ///< z is not used.
    D3DXVECTOR3 target;            ///< +1C Point it looks at, one unit from #eye once Update() has run.
};

/** The camera in the tunnel. 88 bytes. Flies ahead a short way and starts over, so the tunnel seems endless. */
class CCommon3DCamera {
public:
    /** Leaves all but #view unset. Reset() must follow. */
    CCommon3DCamera();
    /** Does nothing. */
    virtual ~CCommon3DCamera();
    /**
     * Puts the camera at the center, looking along z, with an angle of view of 60 degrees.
     * @param newFree  True for the keyboard camera. The game always passes false.
     * @callers CCommon3DTask::Init()
     */
    void Reset(bool newFree);
    /**
     * Moves the camera forward, back to the start every `period` seconds.
     *
     * With the keyboard camera it reads the keys instead, and the parameters are ignored.
     * @param time      Seconds since the tunnel was opened.
     * @param start     Place on the z axis where each turn begins.
     * @param distance  Way of one turn, in units of the model.
     * @param period    Length of one turn, in seconds. Not 0.
     * @return How far the turn is, 0 to 1. Always 0 with the keyboard camera. The caller does not use it.
     * @callers CCommon3DTask::DrawScene()
     */
    float Update(float time, float start, float distance, float period);
    /** View matrix, of the keyboard camera if that is on. */
    D3DXMATRIX View();
    /**
     * Projection matrix for the window's shape.
     * @param zoom  Factor for the angle of view. Above 1 shows more, below 1 comes closer.
     * @return The matrix. It shows what is 0.1 to 1000 units away.
     * @callers CCommon3DTask::DrawScene()
     */
    D3DXMATRIX Projection(float zoom);

    D3DXVECTOR3 eye;               ///< +04 Position.
    D3DXVECTOR3 target;            ///< +10 Point it looks at, one unit ahead.
    D3DXVECTOR3 up;                ///< +1C Which way is up. Always y.
    float fov;                     ///< +28 Angle of view from top to bottom, in radians. Always 1.047, 60 degrees.
    bool free;                     ///< +2C True uses the keyboard camera. Always false.
    CMwDx9FPSView view;            ///< +30 The keyboard camera.
};

/** CMwResource::state. */
enum {
    MW_EMPTY = 0,                  ///< No file.
    MW_LOADING = 1,                ///< A thread is reading it.
    MW_LOADED = 2,                 ///< CMwResource::data holds it.
    MW_FAILED = 3                  ///< It could not be read.
};

/** A file read into memory, in the background if asked. 52 bytes. Only the models of the tunnel use it. */
class CMwResource {
public:
    /** Makes an empty one. */
    CMwResource() throw();
    /** Frees the file, see Free(). */
    virtual ~CMwResource();
    /**
     * Lets go of the old file and begins with a new one.
     * @param newPath        File name.
     * @param newBackground  1 reads in a thread, ask State() until it is there. Any other number reads at once.
     * @callers CCommon3DModel::Load(), always with 1
     */
    void Load(const char* newPath, int newBackground);
    /** Looks whether the thread is done and gives the new #state, `MW_EMPTY` to `MW_FAILED`. */
    int State();
    /** Waits for the thread, then frees the memory. */
    void Free() throw();
    /** The content of the file. Valid once State() says `MW_LOADED`. */
    // EXTERN: GC471 0x0057a000
    char* Data();

    int state;                     ///< +04 `MW_EMPTY` to `MW_FAILED`, as of the last State().
    int background;                ///< +08 1 when a thread reads. Unset before the first Load().
    HANDLE thread;                 ///< +0C The reading thread. Valid only with #background 1 and a #state above 0.
    std::string path;              ///< +10 File name, read by the thread.
    int size;                      ///< +2C Bytes in #data.
    char* data;                    ///< +30 Content of the file, owned. NULL without one.
};

/** A model of the tunnel, loaded over several frames. 60 bytes. */
class CCommon3DModel : public CMwResource {
public:
    /** Makes an empty one. */
    CCommon3DModel();
    /** Frees the model and the file. */
    virtual ~CCommon3DModel();
    /**
     * Loads the model one step at a time. Call it until it returns true.
     * @param path  File name of the model, `.tumo`. Must be the same in every call.
     * @return True once Get() can be used.
     * @callers CCommon3DTask::Update()
     * @quirk A file that cannot be read is not noticed. The function then returns false for ever, and the program never
     *        gets past its start.
     */
    bool Load(const char* path);
    /** Frees the model, but not the file. The file goes with the destructor. */
    void Free();
    /** The model, NULL before Load() has returned true. */
    Model* Get();

    int step;                      ///< +34 0 starts reading the file, 1 waits for it and makes the model.
    Model* model;                  ///< +38 The model, owned.
};

namespace gw {
/**
 * Direct3D render states that are set together and then put back. Belongs to the engine.
 *
 * The numbers for states and values are the engine's, `GWRS_ZENABLE` and so on, not those of Direct3D. The objects
 * come from CreateRenderStateSet(). Our program has its own class for it, in `port/flow/screen.cpp`.
 */
class IGWRenderStateSet {
public:
    /** Deletes the set. */
    virtual void Release();
    /** Called through Release(). */
    virtual ~IGWRenderStateSet();
    /**
     * Adds a state with three values. The decompiled source never uses it. Slot +08.
     * @param state  `GWRS_ZENABLE` and so on.
     * @param a      First value.
     * @param b      Second value.
     * @param c      Third value.
     * @return Unknown. The other two are never asked for their result either.
     */
    virtual int Add(int state, int a, int b, int c);
    /**
     * Adds a state with two values, `GWRS_ALPHAFUNC` or `GWRS_BLEND`. Slot +0C.
     * @param state  `GWRS_ZENABLE` and so on.
     * @param a      First value.
     * @param b      Second value.
     * @return Unknown. No caller uses it.
     */
    virtual int Add2(int state, int a, int b);
    /**
     * Adds a state with one value. Slot +10.
     * @param state  `GWRS_ZENABLE` and so on.
     * @param a      The value.
     * @return Unknown. No caller uses it.
     */
    virtual int Add1(int state, int a);
    /** Unknown. Nothing in the decompiled source uses it. */
    virtual void Unknown14();
    /** Unknown. Nothing in the decompiled source uses it. */
    virtual void Unknown18();
    /** Unknown. Nothing in the decompiled source uses it. */
    virtual void Unknown1C();
    /** Unknown. Nothing in the decompiled source uses it. */
    virtual void Unknown20();
    /** Sets all states of the set and remembers the old ones. Slot +24. */
    virtual void Apply();
    /** Puts the states back that Apply() has changed. Slot +28. */
    virtual void Restore();
};
/**
 * Direct3D sampler states that are set together and then put back. Belongs to the engine.
 *
 * The objects come from CreateSamplerStateSet(). Our program has its own class for it, in `port/flow/screen.cpp`.
 */
class IGWSamplerStateSet {
public:
    /** Deletes the set. */
    virtual void Release();
    /** Called through Release(). */
    virtual ~IGWSamplerStateSet();
    /**
     * Adds a state with three values. Slot +08.
     * @param stage  Texture stage, from 0.
     * @param state  `GWSS_ADDRESS` or `GWSS_FILTER`.
     * @param a      First value.
     * @param b      Second value.
     * @param c      Third value.
     * @return Unknown. No caller uses it.
     */
    virtual int Add(int stage, int state, int a, int b, int c);
    /** Unknown. Nothing in the decompiled source uses it. */
    virtual void Unknown0C();
    /** Unknown. Nothing in the decompiled source uses it. */
    virtual void Unknown10();
    /** Unknown. Nothing in the decompiled source uses it. */
    virtual void Unknown14();
    /** Unknown. Nothing in the decompiled source uses it. */
    virtual void Unknown18();
    /** Unknown. Nothing in the decompiled source uses it. */
    virtual void Unknown1C();
    /** Sets all states of the set and remembers the old ones. Slot +20. */
    virtual void Apply();
    /** Puts the states back that Apply() has changed. Slot +24. */
    virtual void Restore();
};
}
/** States for gw::IGWRenderStateSet. The numbers are the engine's. */
enum {
    GWRS_ZENABLE = 0,              ///< Depth test, 0 or 1.
    GWRS_ZFUNC = 1,                ///< Comparison of the depth test. The value is that of `D3DCMPFUNC` less 1.
    GWRS_ALPHATEST = 2,            ///< Alpha test, 0 or 1.
    GWRS_ALPHAFUNC = 3,            ///< Comparison of the alpha test, 4 is `D3DCMP_GREATER`, then the reference value.
    GWRS_BLENDENABLE = 4,          ///< Mixing with what is behind, 0 or 1.
    GWRS_BLENDOP = 5,              ///< How the two are joined. 0 is `D3DBLENDOP_ADD`.
    GWRS_BLEND = 6,                ///< Factors for source and destination. 1 is `D3DBLEND_ONE`, 4 is
                                   ///< `D3DBLEND_SRCALPHA`, 5 is `D3DBLEND_INVSRCALPHA`.
    GWRS_CULL = 7,                 ///< Which side of a triangle is left out. 0 is `D3DCULL_NONE`.
    GWRS_ZWRITE = 9                ///< Writing of depth, 0 or 1.
};
/** States for gw::IGWSamplerStateSet. The numbers are the engine's. */
enum {
    GWSS_ADDRESS = 0,              ///< Outside the texture, for U, V and W. 2 is `D3DTADDRESS_CLAMP`.
    GWSS_FILTER = 1                ///< Drawn smaller, drawn larger, between mip levels. 1 is `D3DTEXF_POINT`, 2 is
                                   ///< `D3DTEXF_LINEAR`.
};
/**
 * Makes an empty set of render states.
 * @param count  How many states will be added.
 * @return The set. End it with gw::IGWRenderStateSet::Release().
 * @callers CCommon3DTask::Init(), CLoopLastTask::Init(), MakeText(), MakeSprite(), MakeQuad()
 */
// EXTERN: GC471 0x00454300
gw::IGWRenderStateSet* CreateRenderStateSet(int count);
/**
 * Makes an empty set of sampler states.
 * @param count  How many states will be added.
 * @return The set. End it with gw::IGWSamplerStateSet::Release().
 * @callers CCommon3DTask::Init(), MakeText(), MakeSprite(), MakeQuad()
 */
// EXTERN: GC471 0x00454820
gw::IGWSamplerStateSet* CreateSamplerStateSet(int count);

/** CCommon3DTask::state. It is drawn from #BACKDROP_OPENING on. */
enum {
    BACKDROP_LOADING = 1,          ///< The models are being loaded.
    BACKDROP_HIDDEN = 2,           ///< Ready, nothing is drawn.
    BACKDROP_OPENING = 3,          ///< Fades in and settles from a wide view, one second.
    BACKDROP_SHOWN = 4,            ///< Fully there.
    BACKDROP_CLOSING = 5           ///< Fades out and dives ahead, one second.
};

/**
 * The tunnel behind the menus. 84 bytes.
 *
 * The program makes one at its start and waits until it is #BACKDROP_HIDDEN. Screens reach it through Common3D().
 */
class CCommon3DTask : public gw::GWTask {
public:
    /** Makes the task and lets Common3D() find it. */
    CCommon3DTask();
    /** From now on Common3D() gives NULL. */
    virtual ~CCommon3DTask();
    /** Makes camera, models and states. The models are loaded by Update(). */
    virtual void Init();
    /** Loads the models, later moves the clocks and ends the fades. */
    virtual void Update();
    /** Queues DrawScene() at depth 600, behind every movie. Does nothing while hidden. */
    virtual void Draw();
    /** Frees everything Init() has made. */
    virtual void Term();
    /**
     * Draws the scene. Called from the draw list at the end of the frame.
     *
     * From back to front: the background from violet to pink, the tunnel's model twice, above and below the camera and
     * lost in a violet fog in the distance, and a turning sphere with its wire frame that floats 100 units ahead.
     * Tunnel and sphere pulse between half and full strength, brightest on the beat, see #beat.
     */
    void DrawScene();

    /** The current state, #BACKDROP_LOADING and so on. Asked by the program's start, to wait for the models. */
    int State();
    /**
     * Fades the tunnel in, from the beginning even if it is already there.
     * @param newBeat  How fast it pulses, see #beat.
     * @callers The screens, in many places
     */
    void Open(int newBeat);
    /** Fades out in one second. A hidden tunnel appears at once and then fades. Called by the screens. */
    void Close();
    /** Takes the tunnel off the screen at once. Called at the program's start and by CTitleTask::Term(). */
    void Hide();
    /**
     * Sets #unknown3C.
     * @callers Leave()
     * @quirk Without effect, because nothing reads the flag. By the place of its only call it should change the
     *        tunnel when a player starts.
     */
    void EndPulse();

    int state;                     ///< +28 #BACKDROP_LOADING to #BACKDROP_CLOSING. 0 before Init().
    int beat;                      ///< +2C Length of a pulse: 0 is 952 ms (title and start screen), 1 is 330 ms
                                   ///< (menus and game over), anything else 353 ms (result and rewards).
    float fade;                    ///< +30 Seconds since #BACKDROP_OPENING or #BACKDROP_CLOSING began.
    float time;                    ///< +34 Seconds since Open(). Moves the camera and the pulse.
    float turnTime;                ///< +38 Seconds the tunnel was visible in all, never set back. Turns the sphere.
    bool unknown3C;                ///< +3C Set by EndPulse(), cleared by Open(). Nothing reads it.
    CCommon3DCamera* camera;       ///< +40 The camera, owned.
    CCommon3DModel* models[2];     ///< +44 Tunnel and sphere, owned.
    gw::IGWRenderStateSet* renderStates;   ///< +4C No depth, no culling, mixing by alpha. Owned.
    gw::IGWSamplerStateSet* samplerStates; ///< +50 Smooth, without repeating. Owned.
};
/** The tunnel, NULL before the program has made it. */
CCommon3DTask* Common3D();

extern "C" {
/**
 * Direct3D's own: a rotation around the x axis.
 * @param[out] out  The matrix.
 * @param angle     Radians.
 * @return `out`.
 */
// EXTERN: GC471 0x00504bee
D3DXMATRIX* __stdcall D3DXMatrixRotationX(D3DXMATRIX* out, float angle);
/**
 * Direct3D's own: a rotation around the y axis.
 * @param[out] out  The matrix.
 * @param angle     Radians.
 * @return `out`.
 */
// EXTERN: GC471 0x00504bf4
D3DXMATRIX* __stdcall D3DXMatrixRotationY(D3DXMATRIX* out, float angle);
/**
 * Direct3D's own: a change of size.
 * @param[out] out  The matrix.
 * @param x         Factor along x.
 * @param y         Factor along y.
 * @param z         Factor along z.
 * @return `out`.
 */
// EXTERN: GC471 0x00504be8
D3DXMATRIX* __stdcall D3DXMatrixScaling(D3DXMATRIX* out, float x, float y, float z);
/**
 * Direct3D's own: the view of a camera, left-handed.
 * @param[out] out  The matrix.
 * @param eye       Position of the camera.
 * @param target    Point it looks at.
 * @param up        Which way is up.
 * @return `out`.
 */
// EXTERN: GC471 0x00504c00
D3DXMATRIX* __stdcall D3DXMatrixLookAtLH(D3DXMATRIX* out, const D3DXVECTOR3* eye, const D3DXVECTOR3* target, const D3DXVECTOR3* up);
/**
 * Direct3D's own: a projection with perspective, left-handed.
 * @param[out] out  The matrix.
 * @param fov       Angle of view from top to bottom, in radians.
 * @param aspect    Width divided by height.
 * @param from      Nearest distance that is drawn.
 * @param to        Farthest distance that is drawn.
 * @return `out`.
 */
// EXTERN: GC471 0x00504c06
D3DXMATRIX* __stdcall D3DXMatrixPerspectiveFovLH(D3DXMATRIX* out, float fov, float aspect, float from, float to);
}
/**
 * View matrix of a camera given by position and direction.
 * @param axes  The camera.
 * @return The matrix, left-handed.
 * @callers CCommon3DCamera::View()
 */
D3DXMATRIX ViewMatrix(const ViewAxes* axes);
/**
 * Draws points, lines or triangles straight from memory.
 * @param device    The device.
 * @param size      Bytes of one vertex.
 * @param format    What a vertex contains, `D3DFVF_` flags.
 * @param kind      How the vertices are joined.
 * @param count     Number of vertices, not of shapes.
 * @param vertices  The vertices.
 * @callers CCommon3DTask::DrawScene()
 */
void DrawVertices(IDirect3DDevice9* device, unsigned size, DWORD format, D3DPRIMITIVETYPE kind, int count, const void* vertices);
