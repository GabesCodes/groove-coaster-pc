/**
 * @file
 * The 3D tunnel behind the menus, see common3d.h.
 *
 * Also two things that only share its place in the original: DrawPicture() and drawing into a texture.
 */
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include "common3d.h"
#include "common2d.h"
#include "avatar.h"

/** The program's clock, only what this file needs. The whole class is in `timer.h`. */
class CAppTimerSystem {
public:
    /** Length of the last frame in seconds. The same as CAppTimerSystem::Seconds(). */
    // EXTERN: GC471 0x006350c0
    float Delta();
};
// EXTERN: GC471 0x00404580
CAppTimerSystem* AppTimer();
/** Width of the picture in pixels. Called by CCommon3DTask::DrawScene(). */
// EXTERN: GC471 0x00452fc0
float ScreenRight();
/** Height of the picture in pixels. Called by CCommon3DTask::DrawScene(). */
// EXTERN: GC471 0x00452fd0
float ScreenBottom();
/**
 * Sine, as the C library has it. The original has a copy of its own.
 * @param angle  Radians.
 * @return -1 to 1.
 * @callers CCommon3DTask::DrawScene()
 */
// EXTERN: GC471 0x0043c060
float sinf(float angle);

/** The tunnel, see Common3D(). Set and cleared by its constructor and destructor. */
// GLOBAL: GC471 0x007f254c
static CCommon3DTask* common3D;

// FUNCTION: GC471 0x005775f0
void CCommon3DTask::EndPulse()
{
    unknown3C = 1;
}

// FUNCTION: GC471 0x00577610
void CCommon3DTask::Close()
{
    state = BACKDROP_CLOSING;
    fade = 0.0f;
}

// FUNCTION: GC471 0x00577630
void CCommon3DTask::Open(int newBeat)
{
    beat = newBeat;
    state = BACKDROP_OPENING;
    fade = 0.0f;
    time = 0.0f;
    unknown3C = 0;
}

// FUNCTION: GC471 0x00577670
void CCommon3DTask::Hide()
{
    state = BACKDROP_HIDDEN;
}

// FUNCTION: GC471 0x00577690
int CCommon3DTask::State()
{
    return state;
}

// FUNCTION: GC471 0x005776b0
void CCommon3DTask::Term()
{
    if (samplerStates != NULL) {
        samplerStates->Release();
        samplerStates = NULL;
    }
    if (renderStates != NULL) {
        renderStates->Release();
        renderStates = NULL;
    }
    for (int i = 0; i < 2; i++) {
        if (models[i] != NULL) {
            delete models[i];
            models[i] = NULL;
        }
    }
    if (camera != NULL) {
        delete camera;
        camera = NULL;
    }
}

// FUNCTION: GC471 0x005777c0 ??1CCommon3DTask@@UAE@XZ
CCommon3DTask::~CCommon3DTask()
{
    common3D = NULL;
}

// FUNCTION: GC471 0x005777f0 ??0CCommon3DTask@@QAE@XZ
CCommon3DTask::CCommon3DTask()
{
    common3D = this;
    state = 0;
}

// FUNCTION: GC471 0x00577830
CCommon3DTask* Common3D()
{
    return common3D;
}

/** A corner of the background behind the tunnel. */
struct BackVertex {
    float x,                       ///< Pixels from the left.
        y,                         ///< Pixels from the top.
        z,                         ///< Depth, always 0.
        w;                         ///< Always 1.
    D3DCOLOR color;                ///< Color and alpha.
};

// FUNCTION: GC471 0x00577840
void CCommon3DTask::DrawScene()
{
    float clock = time * 1000.0f;
    float leftOne;                    // of the beat, 1 to 0
    if (beat == 0) {
        leftOne = 1.0f - ((int)clock % 952) / 952.0f;
    } else if (beat == 1) {
        leftOne = 1.0f - ((int)clock % 330) / 330.0f;
    } else {
        leftOne = 1.0f - ((int)clock % 353) / 353.0f;
    }
    float there = leftOne * 2.0f;
    if (there >= 1.0f) {
        there -= 1.0f;
        there = 1.0f - there;
    }
    float newPulse = 1.0f - there;
    renderStates->Apply();
    samplerStates->Apply();
    GetDevice()->SetTexture(0, NULL);
    GetDevice()->SetVertexShader(NULL);
    GetDevice()->SetPixelShader(NULL);
    float thisFogStart = 24.0f;
    float fogEndId = 32.0f;
    GetDevice()->SetRenderState(D3DRS_FOGENABLE, TRUE);
    GetDevice()->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_LINEAR);
    GetDevice()->SetRenderState(D3DRS_FOGCOLOR, 0xff9b6beb);
    GetDevice()->SetRenderState(D3DRS_FOGSTART, *(DWORD*)&thisFogStart);
    GetDevice()->SetRenderState(D3DRS_FOGEND, *(DWORD*)&fogEndId);
    GetDevice()->SetRenderState(D3DRS_ANTIALIASEDLINEENABLE, TRUE);
    D3DXMATRIX dummy;
    D3DXMATRIX world;
    D3DXMATRIX camView;
    D3DXMATRIX perspective;
    D3DXMATRIX oneScaling;
    D3DXMATRIX total;
    float start = 0.0f;
    float distance = 2.0f;
    float cycle = 0.5f;
    float progress = 0.0f;
    progress = camera->Update(time, start, distance, cycle);
    camView = camera->View();
    float zoom = 1.0f;
    if (state == BACKDROP_OPENING) {
        zoom = 1.0f - fade / 1.0f;
        zoom = pow(zoom, 3.0f) * 0.75f;
        zoom = zoom + 1.0f;
    } else if (state == BACKDROP_CLOSING) {
        zoom = fade / 1.0f;
        zoom = pow(zoom, 3.0f) * 0.75f;
        zoom = 1.0f - zoom;
    }
    perspective = camera->Projection(zoom);
    float myRight = ScreenRight();
    float tmpBottom = ScreenBottom();
    unsigned char alphaId = 255;
    if (state == BACKDROP_OPENING) {
        alphaId = (unsigned char)(alphaId * fade / 1.0f);
    } else if (state == BACKDROP_CLOSING) {
        alphaId = (unsigned char)(alphaId * (1.0f - fade / 1.0f));
    }
    D3DCOLOR topColorRef = D3DCOLOR_ARGB(alphaId, 0x30, 0x30, 0x9b);
    D3DCOLOR colorBelow = D3DCOLOR_ARGB(alphaId, 0xe5, 0x73, 0x86);
    BackVertex points[4] = {
        { 0.0f, 0.0f, 0.0f, 1.0f, topColorRef },
        { myRight, 0.0f, 0.0f, 1.0f, topColorRef },
        { 0.0f, tmpBottom, 0.0f, 1.0f, colorBelow },
        { myRight, tmpBottom, 0.0f, 1.0f, colorBelow }
    };
    DrawVertices(GetDevice(), sizeof(BackVertex), D3DFVF_XYZRHW | D3DFVF_DIFFUSE, D3DPT_TRIANGLESTRIP, 4, points);
    float glowInfo = newPulse * 0.5f + 0.5f;
    if (state == BACKDROP_OPENING) {
        glowInfo = fade / 1.0f * glowInfo;
    } else if (state == BACKDROP_CLOSING) {
        glowInfo = (1.0f - fade / 1.0f) * glowInfo;
    }
    {
        IDirect3DVertexBuffer9* vertices;
        IDirect3DIndexBuffer9* indices;
        int indexCount = models[0]->Get()->Buffers(0, 0, &vertices, &indices);
        D3DXVECTOR4 violet(0.3216f, 0.0f, 0.702f, glowInfo);
        D3DXVECTOR4 rose(0.8863f, 0.2118f, 0.549f, glowInfo);
        D3DXMatrixTranslation(&world, 0.0f, 13.75f, 0.0f);
        total = world * camView * perspective;
        DrawIndexed(&total, vertices, indices, indexCount, (Color*)&violet, D3DPT_TRIANGLELIST);
        D3DXMatrixTranslation(&world, 0.0f, -13.75f, 0.0f);
        total = world * camView * perspective;
        DrawIndexed(&total, vertices, indices, indexCount, (Color*)&rose, D3DPT_TRIANGLELIST);
    }
    GetDevice()->SetRenderState(D3DRS_FOGENABLE, FALSE);
    {
        float lift = sinf(turnTime * 0.433f) * 2.5f + sinf(turnTime * 0.221f) * 1.0f;
        IDirect3DVertexBuffer9* sphereBuffer;
        IDirect3DIndexBuffer9* oneSphereIndices;
        int sphereCount = models[1]->Get()->Buffers(0, 0, &sphereBuffer, &oneSphereIndices);
        IDirect3DVertexBuffer9* wireVertices;
        IDirect3DIndexBuffer9* wireIndicesNo;
        int wireCount = models[1]->Get()->Instance(0, &wireVertices, &wireIndicesNo);
        D3DXVECTOR4 body(0.4235f, 0.1882f, 0.498f, glowInfo * 0.25f);
        D3DXVECTOR4 line(0.8157f, 0.7216f, 0.8235f, glowInfo);
        D3DXMATRIX offset;
        D3DXMatrixTranslation(&offset, 0.0f, lift * 0.75f, 100.0f);
        D3DXMATRIX aroundX;
        D3DXMATRIX turnY;
        D3DXMATRIX curTurnZ;
        D3DXMatrixRotationX(&aroundX, turnTime * 0.125f);
        D3DXMatrixRotationY(&turnY, turnTime * 0.125f);
        D3DXMatrixRotationZ(&curTurnZ, turnTime * 0.125f);
        D3DXMatrixScaling(&oneScaling, 5.0f, 5.0f, 5.0f);
        total = oneScaling * aroundX * turnY * curTurnZ * offset * perspective;
        DrawIndexed(&total, sphereBuffer, oneSphereIndices, sphereCount, (Color*)&body, D3DPT_TRIANGLELIST);
        DrawIndexed(&total, wireVertices, wireIndicesNo, wireCount, (Color*)&line, D3DPT_LINELIST);
    }
    GetDevice()->SetRenderState(D3DRS_ANTIALIASEDLINEENABLE, FALSE);
    GetDevice()->SetRenderState(D3DRS_FOGENABLE, FALSE);
    renderStates->Restore();
    samplerStates->Restore();
    GetDevice()->SetTexture(0, NULL);
    GetDevice()->SetVertexShader(NULL);
    GetDevice()->SetPixelShader(NULL);
}

/** Draws the tunnel. The draw list calls it, because it takes only plain functions. */
// FUNCTION: GC471 0x00578490
static void DrawBackdrop()
{
    Common3D()->DrawScene();
}

// FUNCTION: GC471 0x005784b0
void CCommon3DTask::Draw()
{
    if (state >= BACKDROP_OPENING) {
        DrawList* list;
        Lists()->Take(&list);
        DrawCall command;
        command.draw = DrawBackdrop;
        AddDrawCall(list, 600.0f, command);
        Lists()->Give(list);
    }
}

// FUNCTION: GC471 0x00578570
void CCommon3DTask::Init()
{
    state = BACKDROP_LOADING;
    turnTime = 0.0f;
    camera = new CCommon3DCamera;
    if (1) {
        camera->Reset(false);
    } else {
        camera->Reset(true);
    }
    for (int i = 0; i < 2; i++) {
        models[i] = new CCommon3DModel;
    }
    renderStates = CreateRenderStateSet(8);
    renderStates->Add1(GWRS_ZENABLE, 0);
    renderStates->Add1(GWRS_ZWRITE, 0);
    renderStates->Add1(GWRS_CULL, 0);
    renderStates->Add1(GWRS_ALPHATEST, 1);
    renderStates->Add2(GWRS_ALPHAFUNC, 4, 0);
    renderStates->Add1(GWRS_BLENDENABLE, 1);
    renderStates->Add1(GWRS_BLENDOP, 0);
    renderStates->Add2(GWRS_BLEND, 4, 5);
    samplerStates = CreateSamplerStateSet(2);
    samplerStates->Add(0, GWSS_FILTER, 2, 2, 2);
    samplerStates->Add(0, GWSS_ADDRESS, 2, 2, 2);
}

/** File names of CCommon3DTask::models: tunnel and sphere. */
// GLOBAL: GC471 0x006d0678
static const char kModels[2][64] = { "data/model/menu_obj_05.tumo", "data/model/obj_sphere06.tumo" };

// FUNCTION: GC471 0x00578760
void CCommon3DTask::Update()
{
    switch (state) {
    case BACKDROP_LOADING: {
        bool loaded = true;
        for (int i = 0; i < 2; i++) {
            if (!models[i]->Load(kModels[i])) {
                loaded = false;
                break;
            }
        }
        if (loaded) {
            state = BACKDROP_HIDDEN;
        }
        break;
    }
    case BACKDROP_OPENING:
        fade += AppTimer()->Delta();
        time += AppTimer()->Delta();
        turnTime += AppTimer()->Delta();
        if (fade > 1.0f) {
            state = BACKDROP_SHOWN;
        }
        break;
    case BACKDROP_SHOWN:
        time += AppTimer()->Delta();
        turnTime += AppTimer()->Delta();
        break;
    case BACKDROP_CLOSING:
        fade += AppTimer()->Delta();
        time += AppTimer()->Delta();
        turnTime += AppTimer()->Delta();
        if (fade > 1.0f) {
            state = BACKDROP_HIDDEN;
        }
        break;
    }
}

// FUNCTION: GC471 0x00578900
Model* CCommon3DModel::Get()
{
    return model;
}

// FUNCTION: GC471 0x00578920
void CCommon3DModel::Free()
{
    if (model != NULL) {
        model->Release();
        if (model != NULL) {
            delete model;
            model = NULL;
        }
    }
    step = 0;
}

// FUNCTION: GC471 0x00578980 ??1CCommon3DModel@@UAE@XZ
CCommon3DModel::~CCommon3DModel()
{
    Free();
}

// FUNCTION: GC471 0x005789e0 ??0CCommon3DModel@@QAE@XZ
CCommon3DModel::CCommon3DModel()
{
    step = 0;
    model = NULL;
}

// FUNCTION: GC471 0x00578a20
bool CCommon3DModel::Load(const char* path)
{
    switch (step) {
    case 0:
        CMwResource::Load(path, 1);
        step++;
        break;
    case 1:
        if (State() == MW_LOADED) {
            if (model == NULL) {
                model = new Model;
                model->Clear();
                model->Parse(Data());
                model->SetName(path);
            }
            return true;
        }
        break;
    }
    return false;
}

// ---- The keyboard camera

/** A vector with the operators that `d3dx.h` does not have. Used through casts. */
struct MovingPoint : D3DXVECTOR3 {
    /** The three numbers as an array. */
    // EXTERN: GC471 0x0040b800 ??BMovingPoint@@QAEPAMXZ
    operator float*();
    /**
     * Adds a vector.
     * @param by  What to add.
     * @return This vector.
     */
    MovingPoint& operator+=(const D3DXVECTOR3& by);
    /**
     * Takes a vector off.
     * @param by  What to take off.
     * @return This vector.
     */
    MovingPoint& operator-=(const D3DXVECTOR3& by);
};

// FUNCTION: GC471 0x0044a4d0 ??YMovingPoint@@QAEAAU0@ABUD3DXVECTOR3@@@Z
MovingPoint& MovingPoint::operator+=(const D3DXVECTOR3& by)
{
    x += by.x;
    y += by.y;
    z += by.z;
    return *this;
}

// FUNCTION: GC471 0x0044a480 ??ZMovingPoint@@QAEAAU0@ABUD3DXVECTOR3@@@Z
MovingPoint& MovingPoint::operator-=(const D3DXVECTOR3& by)
{
    x -= by.x;
    y -= by.y;
    z -= by.z;
    return *this;
}

// FUNCTION: GC471 0x005791b0
void CMwDx9FPSView::Reset()
{
    memset((MovingPoint&)eye, 0, sizeof(eye));
    eye.y = 0.0f;
    eye.z = -5.0f;
    memset((MovingPoint&)angles, 0, sizeof(angles));
    angles.y = 1.5707964f;
    memset((MovingPoint&)target, 0, sizeof(target));
}

// FUNCTION: GC471 0x00579220 ??1CMwDx9FPSView@@UAE@XZ
CMwDx9FPSView::~CMwDx9FPSView()
{
}

// FUNCTION: GC471 0x00579240 ??0CMwDx9FPSView@@QAE@XZ
CMwDx9FPSView::CMwDx9FPSView() throw()
{
    Reset();
}

// FUNCTION: GC471 0x0044a2b0 ??0ViewAxes@@QAE@XZ
struct ViewAxes;

// FUNCTION: GC471 0x00579280
ViewAxes CMwDx9FPSView::Axes()
{
    ViewAxes axes;
    axes.eye = eye;
    axes.direction = target - eye;
    D3DXVec3Normalize(&axes.direction, &axes.direction);
    axes.up = D3DXVECTOR3(0.0f, 1.0f, 0.0f);
    return axes;
}

// FUNCTION: GC471 0x00579330
void CMwDx9FPSView::Update(float speed)
{
    bool control = false;
    if (GetKeyState(VK_CONTROL) < 0) {
        control = true;
    }
    if (control && GetKeyState(VK_LEFT) < 0) {
        angles.y += 0.02f;
    }
    if (control && GetKeyState(VK_RIGHT) < 0) {
        angles.y -= 0.02f;
    }
    if (control && GetKeyState(VK_UP) < 0) {
        angles.x += 0.02f;
    }
    if (control && GetKeyState(VK_DOWN) < 0) {
        angles.x -= 0.02f;
    }
    if (angles.x >= 1.5607964f) {
        angles.x = 1.5607964f;
    }
    if (angles.x <= -1.5607964f) {
        angles.x = -1.5607964f;
    }
    D3DXVECTOR3 ahead;
    ahead.x = cos(angles.y);
    ahead.y = sin(angles.x);
    ahead.z = sin(angles.y);
    ahead.x *= cos(angles.x);
    ahead.z *= cos(angles.x);
    if (control && GetKeyState('W') < 0) {
        ((MovingPoint&)eye) += ahead * 0.25f * speed;
    }
    if (control && GetKeyState('S') < 0) {
        ((MovingPoint&)eye) -= ahead * 0.25f * speed;
    }
    if (control && GetKeyState('A') < 0) {
        D3DXVECTOR3 side;
        D3DXVec3Cross(&side, &ahead, &D3DXVECTOR3(0.0f, 1.0f, 0.0f));
        D3DXVec3Normalize(&side, &side);
        ((MovingPoint&)eye) += side * 0.25f * speed;
    }
    if (control && GetKeyState('D') < 0) {
        D3DXVECTOR3 side;
        D3DXVec3Cross(&side, &ahead, &D3DXVECTOR3(0.0f, 1.0f, 0.0f));
        D3DXVec3Normalize(&side, &side);
        ((MovingPoint&)eye) -= side * 0.25f * speed;
    }
    target = eye + ahead;
}

// FUNCTION: GC471 0x005797a0
void DrawVertices(IDirect3DDevice9* device, unsigned size, DWORD format, D3DPRIMITIVETYPE kind, int count, const void* vertices)
{
    int shapes;
    device->SetFVF(format);
    switch (kind) {
    case D3DPT_POINTLIST:
        shapes = count;
        break;
    case D3DPT_LINELIST:
        shapes = count / 2;
        break;
    case D3DPT_LINESTRIP:
        shapes = count - 1;
        break;
    case D3DPT_TRIANGLELIST:
        shapes = count / 3;
        break;
    case D3DPT_TRIANGLESTRIP:
        shapes = count - 2;
        break;
    case D3DPT_TRIANGLEFAN:
        shapes = count - 2;
        break;
    }
    device->DrawPrimitiveUP(kind, shapes, vertices, size);
}

// ---- Files

// FUNCTION: GC471 0x0057a000
char* CMwResource::Data()
{
    return data;
}

// FUNCTION: GC471 0x0057a020
int CMwResource::State()
{
    if (state != MW_EMPTY && background == 1) {
        DWORD code;
        GetExitCodeThread(thread, &code);
        switch (code) {
        case STILL_ACTIVE:
            state = MW_LOADING;
            break;
        case 1:
            state = MW_LOADED;
            break;
        default:
            state = MW_FAILED;
            break;
        }
    }
    return state;
}

// FUNCTION: GC471 0x0057a090
void CMwResource::Free() throw()
{
    if (state != MW_EMPTY && background == 1) {
        while (1) {
            DWORD code;
            GetExitCodeThread(thread, &code);
            if (code != STILL_ACTIVE) {
                break;
            }
            Sleep(1);
        }
        CloseHandle(thread);
    }
    state = MW_EMPTY;
    size = 0;
    if (data != NULL) {
        delete[] data;
        data = NULL;
    }
}

/**
 * Reads a file into new memory. Our program looks it up in its own data folders.
 * @param path       File name.
 * @param[out] size  Its length in bytes.
 * @param[out] data  Its content. The caller frees it with `delete[]`.
 * @return False when the file cannot be opened. Then the original leaves both results alone.
 * @callers ReadThread(), CMwResource::Load()
 */
// FUNCTION: GC471 0x0057a130
static bool ReadWholeFile(const char* path, int* size, char** data)
{
#ifdef PORT_FILES                  // our program looks files up in its own data folders
    *data = LoadFile(path, size);
    return *data != NULL;
#endif
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        return false;
    }
    fseek(file, 0, SEEK_END);
    *size = ftell(file);
    *data = new char[*size];
    fseek(file, 0, SEEK_SET);
    fread(*data, *size, 1, file);
    fclose(file);
    return true;
}

/**
 * Thread that reads the file of a CMwResource.
 * @param argument  The CMwResource. It must last until the thread ends, see CMwResource::Free().
 * @return Never reached. The thread ends with the exit code 1 when the file was read, else -1.
 */
// FUNCTION: GC471 0x0057a1d0
static DWORD WINAPI ReadThread(void* argument)
{
    CMwResource* resource = (CMwResource*)argument;
    if (!ReadWholeFile(resource->path.c_str(), &resource->size, &resource->data)) {
        ExitThread((DWORD)-1);
    } else {
        ExitThread(1);
    }
    return 0;
}

// FUNCTION: GC471 0x0057a220 ??1CMwResource@@UAE@XZ
CMwResource::~CMwResource()
{
    Free();
}

// FUNCTION: GC471 0x0057a250 ??0CMwResource@@QAE@XZ
CMwResource::CMwResource() throw()
{
    state = MW_EMPTY;
    data = NULL;
    Free();
}

// FUNCTION: GC471 0x0057a290
void CMwResource::Load(const char* newPath, int newBackground)
{
    Free();
    background = newBackground;
    path = newPath;
    if (background == 1) {
        state = MW_LOADING;
        thread = CreateThread(NULL, 0, ReadThread, this, 0, NULL);
    } else {
        if (!ReadWholeFile(path.c_str(), &size, &data)) {
            state = MW_FAILED;
        } else {
            state = MW_LOADED;
        }
    }
}

// ---- Drawing into a texture

/** A texture that can be drawn into. It shows what the unknown fields of Texture are for. */
struct TargetTexture : Texture {
    /**
     * Draws into the texture from now on: Texture::unknown0C is its picture, Texture::unknown14 its depth.
     * @param device  The device.
     * @callers DrawMovie()
     */
    void UseTarget(IDirect3DDevice9* device);
    /**
     * Draws to the screen again: Texture::unknown10 is its picture, Texture::unknown18 its depth.
     * @param device  The device.
     * @callers DrawMovie()
     */
    void RestoreTarget(IDirect3DDevice9* device);
};

/**
 * Draws a part of a texture as a rectangle on the screen. Like DrawImage().
 * @param device      The device.
 * @param texture     The texture.
 * @param x           Left edge on the screen, in pixels.
 * @param y           Top edge on the screen, in pixels.
 * @param width       Width on the screen.
 * @param height      Height on the screen.
 * @param fromX       Left edge in the texture, in its pixels.
 * @param fromY       Top edge in the texture.
 * @param fromWidth   Width in the texture.
 * @param fromHeight  Height in the texture.
 * @param color       Color and alpha to multiply with, 0xAARRGGBB.
 * @param bound       True when the texture is set already. Then it also stays set.
 * @callers The menus, in many places
 */
// FUNCTION: GC471 0x0057ab00
void DrawPicture(IDirect3DDevice9* device, Texture* texture, float x, float y, float width, float height,
                 float fromX, float fromY, float fromWidth, float fromHeight, int color, bool bound)
{
    struct {
        float x, y, z, w;
        int color;
        float u, v;
    } corners[4];
    device->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    int pageWidth = texture->Width();
    int pageHeight = texture->Height();
    fromX /= (float)pageWidth;
    fromY /= (float)pageHeight;
    fromWidth /= (float)pageWidth;
    fromHeight /= (float)pageHeight;
    corners[0].x = x;
    corners[0].y = y;
    corners[0].z = 0.0f;
    corners[0].w = 1.0f;
    corners[0].color = color;
    corners[0].u = fromX;
    corners[0].v = fromY;
    corners[1].x = x + width;
    corners[1].y = y;
    corners[1].z = 0.0f;
    corners[1].w = 1.0f;
    corners[1].color = color;
    corners[1].u = fromX + fromWidth;
    corners[1].v = fromY;
    corners[2].x = x;
    corners[2].y = y + height;
    corners[2].z = 0.0f;
    corners[2].w = 1.0f;
    corners[2].color = color;
    corners[2].u = fromX;
    corners[2].v = fromY + fromHeight;
    corners[3].x = x + width;
    corners[3].y = y + height;
    corners[3].z = 0.0f;
    corners[3].w = 1.0f;
    corners[3].color = color;
    corners[3].u = fromX + fromWidth;
    corners[3].v = fromY + fromHeight;
    if (!bound) {
        texture->Bind(device);
    }
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(corners[0]));
    if (!bound) {
        texture->Unbind(device);
    }
}

// FUNCTION: GC471 0x0057b150
void TargetTexture::RestoreTarget(IDirect3DDevice9* device)
{
    device->SetRenderTarget(0, (IDirect3DSurface9*)unknown10);
    device->SetDepthStencilSurface((IDirect3DSurface9*)unknown18);
}

// FUNCTION: GC471 0x0057b190
void TargetTexture::UseTarget(IDirect3DDevice9* device)
{
    device->SetRenderTarget(0, (IDirect3DSurface9*)unknown0C);
    device->SetDepthStencilSurface((IDirect3DSurface9*)unknown14);
}

// ---- The camera of the backdrop

// FUNCTION: GC471 0x0063d820
D3DXMATRIX CCommon3DCamera::Projection(float zoom)
{
    D3DXMATRIX matrix;
    D3DXMatrixPerspectiveFovLH(&matrix, fov * zoom, (float)ScreenWidth() / (float)ScreenHeight(), 0.1f, 1000.0f);
    return matrix;
}

// FUNCTION: GC471 0x0063d8a0
void CCommon3DCamera::Reset(bool newFree)
{
    eye = D3DXVECTOR3(0.0f, 0.0f, 0.0f);
    target = D3DXVECTOR3(0.0f, 0.0f, 1.0f);
    up = D3DXVECTOR3(0.0f, 1.0f, 0.0f);
    fov = 1.0471976f;
    free = newFree;
    view.Reset();
}

// FUNCTION: GC471 0x0063d960 ??1CCommon3DCamera@@UAE@XZ
CCommon3DCamera::~CCommon3DCamera()
{
}

// FUNCTION: GC471 0x0063d980 ??0CCommon3DCamera@@QAE@XZ
CCommon3DCamera::CCommon3DCamera()
{
}

// FUNCTION: GC471 0x0063d9d0
D3DXMATRIX CCommon3DCamera::View()
{
    D3DXMATRIX matrix;
    if (!free) {
        D3DXMatrixLookAtLH(&matrix, &eye, &target, &up);
    } else {
        matrix = ViewMatrix(&view.Axes());
    }
    return matrix;
}

// FUNCTION: GC471 0x0063da70
float CCommon3DCamera::Update(float time, float start, float distance, float period)
{
    float part = 0.0f;
    if (!free) {
        int job = (int)(time * 1000.0f);
        int length = (int)(period * 1000.0f);
        part = (float)(job % length) / (float)length;
        eye = D3DXVECTOR3(0.0f, 0.0f, part * distance + start);
        target = D3DXVECTOR3(0.0f, 0.0f, part * distance + start + 1.0f);
    } else {
        view.Update(1.0f);
    }
    return part;
}

// FUNCTION: GC471 0x0065b1f0
D3DXMATRIX ViewMatrix(const ViewAxes* axes)
{
    D3DXMATRIX view;
    D3DXVECTOR3 target = axes->eye + axes->direction;
    D3DXMatrixLookAtLH(&view, &axes->eye, &target, &axes->up);
    return view;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x0044a1f0 ??_GCMwResource@@UAEPAXI@Z
// FUNCTION: GC471 0x0044a450 ??_GCMwDx9FPSView@@UAEPAXI@Z
// FUNCTION: GC471 0x0044b240 ??_GCCommon3DCamera@@UAEPAXI@Z
// FUNCTION: GC471 0x0044b270 ??_GCCommon3DModel@@UAEPAXI@Z
// FUNCTION: GC471 0x0044b2a0 ??_GCCommon3DTask@@UAEPAXI@Z
