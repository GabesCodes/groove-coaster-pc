/**
 * @file
 * The game's own shaders and the corners of the shapes drawn with them.
 *
 * A **renderer** has the compiled shader, a table to set its constants and the corners, which never change. The gauge's
 * is made for each song, all others once at the start of the program. The functions that draw with them are in
 * `draw.cpp`, `panel.cpp`, `patterns.cpp` and `avatar.cpp`.
 *
 * The shaders are stored as texts and compiled at the start. Here they are byte for byte as in the original. In the
 * names of their constants `WVS` is the matrix from the shape to the screen: world, view and projection.
 *
 * Two of them are leftovers: nothing in the program draws with ScreenRenderer or RankRenderer.
 */
#include <windows.h>
#include <string.h>
#include "draw.h"
#include "avatar.h"

/** A piece of memory from the library, with a compiled shader or error messages. The owner calls `Release()`. */
struct ID3DXBuffer : IUnknown {
    /** The memory. */
    virtual void* __stdcall GetBufferPointer() = 0;
    /** Its size in bytes. Not used. */
    virtual DWORD __stdcall GetBufferSize() = 0;
};
extern "C" {
/**
 * Compiles a shader. From the library, in our program from `port/shader_compiler.cpp`.
 * @param code            The text.
 * @param size            Its length in bytes. The game counts the 0 at the end too.
 * @param defines         Macros. Always NULL.
 * @param include         Finds included files. Always NULL.
 * @param function        Name of the shader's main function: `VS` or `PS`.
 * @param profile         What to compile for: `vs_2_0` or `ps_2_0`.
 * @param flags           Always 0.
 * @param[out] shader     The compiled shader. NULL when it failed.
 * @param[out] errors     Messages, or NULL when there are none. The game sends them to the debugger.
 * @param[out] constants  Table of the constants. NULL when it is not wanted.
 * @return `S_OK` or an error. The game looks at `shader` and `errors` instead.
 * @callers Every renderer's constructor: LineRenderer::LineRenderer(), RingRenderer::RingRenderer(),
 *          WaveRenderer::WaveRenderer(), GaugeRenderer::GaugeRenderer(), NumberRenderer::NumberRenderer(),
 *          ModelRenderer::ModelRenderer(), TexturedRenderer::TexturedRenderer(), RankRenderer::RankRenderer(),
 *          ScreenRenderer::ScreenRenderer()
 */
// EXTERN: GC471 0x00504bca
HRESULT __stdcall D3DXCompileShader(const char* code, UINT size, const void* defines, void* include, const char* function,
                                    const char* profile, DWORD flags, ID3DXBuffer** shader, ID3DXBuffer** errors,
                                    ID3DXConstantTable** constants);
}

/** Releases an object of Direct3D. NULL does nothing. The pointer stays as it is. */
#define RELEASE(p) if (p) { (p)->Release(); }

// ---- The whole screen, for a shader that draws a background

/** Shader for the corners of the whole screen: passes the place on, with one color. */
// GLOBAL: GC471 0x0077e488
static char screenVertexCode[] =
    "\t\tstruct VS_INPUT\t\t"
    "{\t\t\t"
    "float3 Pos\t\t: POSITION;\t\t"
    "};\t\t"
    "struct VS_OUTPUT\t\t"
    "{\t\t\t"
    "float4 Pos\t\t: POSITION;\t\t\t"
    "float2 _Pos\t\t: TEXCOORD0;\t\t\t"
    "float4 Color\t: COLOR0;\t\t"
    "};\t\t\t\t"
    "float4 s_color;\t\t\t\t"
    "VS_OUTPUT VS(VS_INPUT i)\t\t"
    "{\t\t\t"
    "VS_OUTPUT o;\t\t\t"
    "o.Pos = float4(i.Pos, 1.0f);\t\t\t"
    "o._Pos = float2(i.Pos.xy);\t\t\t"
    "o.Color = s_color;\t\t\t"
    "return o;\t\t"
    "}\t";
/**
 * Shader for the points of the whole screen, unfinished.
 *
 * Paints a plain test picture: red grows to the right and green to the top. Its constants for time and beat are not
 * used.
 */
// GLOBAL: GC471 0x0077e5c8
static char screenPixelCode[] =
    "\t\tstruct PS_INPUT\t\t"
    "{\t\t\t"
    "float2 _Pos\t\t: TEXCOORD0;\t\t\t"
    "float4 Color\t: COLOR0;\t\t"
    "};\t\t"
    "struct PS_OUTPUT\t\t"
    "{\t\t\t"
    "float4 Color\t: COLOR0;\t\t"
    "};\t\t\t\t"
    "float4 s_resolution;\t\t"
    "float4 s_time;\t\t"
    "float4 s_beat;\t\t\t\t"
    "PS_OUTPUT PS(PS_INPUT i)\t\t"
    "{\t\t\t"
    "PS_OUTPUT o;\t\t\t"
    "float2 position = float2(i._Pos.x * s_resolution.x/s_resolution.y, i._Pos.y);\t\t\t"
    "o.Color = float4(position, 0.0, 1.0);\t\t\t"
    "return o;\t\t"
    "}\t";
/** Corners for the whole screen: three floats for the place. */
// GLOBAL: GC471 0x0077e738
static D3DVERTEXELEMENT9 screenLayout[] = {
    { 0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
    D3DDECL_END()
};

/** For a background that a shader paints over the whole screen. 24 bytes. Made and freed, but never drawn with. */
struct ScreenRenderer {
    /** Makes the corners and compiles both shaders. */
    ScreenRenderer();
    /** Frees everything. */
    ~ScreenRenderer();

    IDirect3DVertexBuffer9* corners;                          ///< The four corners of the screen, from -1 to 1.
    IDirect3DVertexShader9* shader;                           ///< The compiled screenVertexCode.
    IDirect3DPixelShader9* pixels;                            ///< The compiled screenPixelCode.
    ID3DXConstantTable* constants;                            ///< Constants of #shader.
    ID3DXConstantTable* pixelConstants;                       ///< Constants of #pixels.
    IDirect3DVertexDeclaration9* layout;                      ///< screenLayout.
};
/** The one ScreenRenderer, from MakeScreenRenderer() on. */
// GLOBAL: GC471 0x007f2500
static ScreenRenderer* screenRenderer;

// FUNCTION: GC471 0x005c8b20
ScreenRenderer::~ScreenRenderer()
{
    RELEASE(corners);
    RELEASE(shader);
    RELEASE(pixels);
    RELEASE(constants);
    RELEASE(pixelConstants);
    RELEASE(layout);
}

// FUNCTION: GC471 0x005c8be0
ScreenRenderer::ScreenRenderer()
    : corners(NULL), shader(NULL), pixels(NULL), constants(NULL), pixelConstants(NULL), layout(NULL)
{
    D3DXVECTOR3* corner;
    ID3DXBuffer* pixelCode;
    ID3DXBuffer* code;
    ID3DXBuffer* errorsNo;
    GetDevice()->CreateVertexBuffer(48, 0, 0, D3DPOOL_MANAGED, &corners, NULL);
    corners->Lock(0, 48, (void**)&corner, 0);
    corner->x = -1.0f;
    corner->y = 1.0f;
    corner->z = 0.0f;
    corner++;
    corner->x = 1.0f;
    corner->y = 1.0f;
    corner->z = 0.0f;
    corner++;
    corner->x = 1.0f;
    corner->y = -1.0f;
    corner->z = 0.0f;
    corner++;
    corner->x = -1.0f;
    corner->y = -1.0f;
    corner->z = 0.0f;
    corner++;
    corners->Unlock();
    D3DXCompileShader(screenVertexCode, sizeof(screenVertexCode), NULL, NULL, "VS", "vs_2_0", 0, &code, &errorsNo, &constants);
    if (errorsNo) {
        OutputDebugStringA((const char*)errorsNo->GetBufferPointer());
        errorsNo->Release();
    }
    if (!code) {
        return;
    }
    GetDevice()->CreateVertexShader((const DWORD*)code->GetBufferPointer(), &shader);
    code->Release();
    D3DXCompileShader(screenPixelCode, sizeof(screenPixelCode), NULL, NULL, "PS", "ps_2_0", 0, &pixelCode, &errorsNo, &pixelConstants);
    if (errorsNo) {
        OutputDebugStringA((const char*)errorsNo->GetBufferPointer());
        errorsNo->Release();
    }
    if (!pixelCode) {
        return;
    }
    GetDevice()->CreatePixelShader((const DWORD*)pixelCode->GetBufferPointer(), &pixels);
    pixelCode->Release();
    GetDevice()->CreateVertexDeclaration(screenLayout, &layout);
}

// FUNCTION: GC471 0x005c8e70
void DropScreenRenderer()
{
    if (screenRenderer) {
        delete screenRenderer;
        screenRenderer = NULL;
    }
}

// FUNCTION: GC471 0x005c8ec0
void MakeScreenRenderer()
{
    if (!screenRenderer) {
        screenRenderer = new ScreenRenderer;
    }
}

// ---- Models in one color, one by one or many at once

/** Shader for the corners of one model: moves them to the screen and gives all one color. */
// GLOBAL: GC471 0x0077eaf8
static char modelCode[] =
    "\tstruct VS_INPUT\t"
    "{\t\t"
    "float4\tPos\t\t: POSITION;\t"
    "};\t\t"
    "float4\t\ts_color\t: StartColor;\t"
    "float4x4\ts_WVS\t: WVS;\t\t"
    "struct VS_OUTPUT\t"
    "{\t\t"
    "float4\tPos\t\t: POSITION;\t\t"
    "float4\tColor\t: COLOR0;\t"
    "};\t\t"
    "VS_OUTPUT\tVS( VS_INPUT i )\t"
    "{\t\t"
    "VS_OUTPUT\to;\t\t"
    "o.Pos   = mul( i.Pos, s_WVS );\t\t"
    "o.Color = s_color;\t\t"
    "return o;\t"
    "}\t";
/** Shader for many copies of one model: every copy brings its own matrix and color, see ModelInstance. */
// GLOBAL: GC471 0x0077ec18
static char modelBatchCode[] =
    "\tstruct VS_INPUT\t"
    "{\t\t"
    "float4\tPos\t\t: POSITION;\t\t"
    "float4  WVS0    : TEXCOORD0;\t\t"
    "float4  WVS1    : TEXCOORD1;\t\t"
    "float4  WVS2    : TEXCOORD2;\t\t"
    "float4  WVS3    : TEXCOORD3;\t\t"
    "float4  Color   : COLOR0;\t"
    "};\t\t"
    "struct VS_OUTPUT\t"
    "{\t\t"
    "float4\tPos\t\t: POSITION;\t\t"
    "float4\tColor\t: COLOR0;\t"
    "};\t\t"
    "VS_OUTPUT\tVS( VS_INPUT i )\t"
    "{\t\t"
    "float4x4\tWVS;\t\t"
    "WVS[0] = i.WVS0;\t\t"
    "WVS[1] = i.WVS1;\t\t"
    "WVS[2] = i.WVS2;\t\t"
    "WVS[3] = i.WVS3;\t\t"
    "VS_OUTPUT\to;\t\t"
    "o.Pos   = mul( i.Pos, WVS );\t\t"
    "o.Color = i.Color;\t\t"
    "return o;\t"
    "}\t";
/** Shader for the points of a model: just the color. */
// GLOBAL: GC471 0x0077ede8
static char modelPixelCode[] =
    "\tstruct PS_INPUT\t"
    "{\t\t"
    "float4\tColor\t: COLOR0;\t"
    "};\t\t"
    "struct\tPS_OUTPUT\t"
    "{\t\t"
    "float4\tColor : COLOR0;\t"
    "};\t\t"
    "PS_OUTPUT\tPS(PS_INPUT In)\t"
    "{\t\t"
    "PS_OUTPUT\tOut;\t\t"
    "Out.Color\t= In.Color;\t\t"
    "return Out;\t"
    "}\t";
/** Corners for many copies: the place from the model, matrix and color from the ModelInstance. */
// GLOBAL: GC471 0x0077ee9c
static D3DVERTEXELEMENT9 modelLayout[] = {
    { 0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
    { 1, 0, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
    { 1, 16, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1 },
    { 1, 32, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 2 },
    { 1, 48, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 3 },
    { 1, 64, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
    D3DDECL_END()
};

// FUNCTION: GC471 0x005c9750
ModelRenderer::~ModelRenderer()
{
    RELEASE(shader);
    RELEASE(pixels);
    RELEASE(constants);
    RELEASE(batchShader);
    RELEASE(batchConstants);
    RELEASE(layout);
    for (unsigned i = 0; i < 4; i++) {
        RELEASE(batches[i].instances);
    }
}

// FUNCTION: GC471 0x005c9860
ModelRenderer::ModelRenderer()
    : shader(NULL), pixels(NULL), constants(NULL), batchShader(NULL), batchConstants(NULL)
{
    ID3DXBuffer* codeNo;
    ID3DXBuffer* errors;
    memset(batches, 0, sizeof(batches));
    D3DXCompileShader(modelCode, sizeof(modelCode), NULL, NULL, "VS", "vs_2_0", 0, &codeNo, &errors, &constants);
    if (errors) {
        OutputDebugStringA((const char*)errors->GetBufferPointer());
        errors->Release();
    }
    if (!codeNo) {
        return;
    }
    GetDevice()->CreateVertexShader((const DWORD*)codeNo->GetBufferPointer(), &shader);
    if (codeNo) {
        codeNo->Release();
    }
    D3DXCompileShader(modelBatchCode, sizeof(modelBatchCode), NULL, NULL, "VS", "vs_2_0", 0, &codeNo, &errors, &batchConstants);
    if (errors) {
        OutputDebugStringA((const char*)errors->GetBufferPointer());
        errors->Release();
    }
    if (!codeNo) {
        return;
    }
    GetDevice()->CreateVertexShader((const DWORD*)codeNo->GetBufferPointer(), &batchShader);
    if (codeNo) {
        codeNo->Release();
    }
    GetDevice()->CreateVertexDeclaration(modelLayout, &layout);
    for (unsigned i = 0; i < 4; i++) {
        GetDevice()->CreateVertexBuffer(64 * sizeof(ModelInstance), 0, 0, D3DPOOL_MANAGED, &batches[i].instances, NULL);
    }
    D3DXCompileShader(modelPixelCode, sizeof(modelPixelCode), NULL, NULL, "PS", "ps_2_0", 0, &codeNo, &errors, NULL);
    if (errors) {
        OutputDebugStringA((const char*)errors->GetBufferPointer());
        errors->Release();
    } else {
        GetDevice()->CreatePixelShader((const DWORD*)codeNo->GetBufferPointer(), &pixels);
    }
    if (codeNo) {
        codeNo->Release();
    }
}

// FUNCTION: GC471 0x005c9b60
bool DropModelRenderer()
{
    if (modelRenderer) {
        delete modelRenderer;
        modelRenderer = NULL;
    }
    return true;
}

// FUNCTION: GC471 0x005c9bb0
bool MakeModelRenderer()
{
    modelRenderer = new ModelRenderer;
    return modelRenderer != NULL;
}

// ---- Lines

/** Shader for lines and ribbons: adds the shift, moves to the screen and mixes the two colors. */
// GLOBAL: GC471 0x0077eee0
static char lineCode[] =
    "\tstruct VS_INPUT\t"
    "{\t\t"
    "float4\tPos\t\t: POSITION;\t\t"
    "float\tTex0\t: TEXCOORD0;\t"
    "};\t\t"
    "float4\t\ts_startColor\t: StartColor;\t"
    "float4\t\ts_endColor\t\t: EndColor;\t"
    "float4\t\ts_offset\t\t: Offset;\t"
    "/*float4\t\ts_offsetScreen\t: OffsetScreen;*/\t"
    "float4x4\ts_WVS\t\t\t: WVS;\t\t"
    "struct VS_OUTPUT\t"
    "{\t\t"
    "float4\tPos\t\t: POSITION;\t\t"
    "float4\tColor\t: COLOR0;\t"
    "};\t\t"
    "VS_OUTPUT\tVS( VS_INPUT i )\t"
    "{\t\t"
    "VS_OUTPUT\to;\t\t"
    "o.Pos   = mul( i.Pos + s_offset, s_WVS );\t\t"
    "/*o.Pos += float4(  2.0f / 720.0f, 2.0f / 1280.0f, 0.0f, 0.0f ) * s_offsetScreen * o.Pos.w;*/\t\t"
    "o.Color = ( s_endColor - s_startColor ) * i.Tex0 +  s_startColor;\t\t"
    "return o;\t"
    "}\t";
/** Corners for lines: LineVertex. */
// GLOBAL: GC471 0x0077f11c
static D3DVERTEXELEMENT9 lineLayout[] = {
    { 0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
    { 0, 12, D3DDECLTYPE_FLOAT1, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
    D3DDECL_END()
};

// FUNCTION: GC471 0x005c9cc0
LineRenderer::~LineRenderer()
{
    for (unsigned i = 0; i < 10; i++) {
        RELEASE(buffers[i]);
    }
    RELEASE(shader);
    RELEASE(constants);
    RELEASE(layout);
}

// FUNCTION: GC471 0x005c9d70
LineRenderer::LineRenderer()
    : current(0), shader(NULL), constants(NULL), layout(NULL)
{
    ID3DXBuffer* codeNo;
    ID3DXBuffer* errors;
    memset(buffers, 0, sizeof(buffers));
    for (int i = 0; i < 10; i++) {
        GetDevice()->CreateVertexBuffer(kMaxLineVertices * sizeof(LineVertex), 0, 0, D3DPOOL_MANAGED, &buffers[i], NULL);
    }
    GetDevice()->CreateVertexDeclaration(lineLayout, &layout);
    D3DXCompileShader(lineCode, sizeof(lineCode), NULL, NULL, "VS", "vs_2_0", 0, &codeNo, &errors, &constants);
    if (errors) {
        OutputDebugStringA((const char*)errors->GetBufferPointer());
        errors->Release();
    }
    if (!codeNo) {
        return;
    }
    GetDevice()->CreateVertexShader((const DWORD*)codeNo->GetBufferPointer(), &shader);
    if (codeNo) {
        codeNo->Release();
    }
    first = constants->GetConstantByName(NULL, "s_startColor");
    second = constants->GetConstantByName(NULL, "s_endColor");
    shift = constants->GetConstantByName(NULL, "s_offset");
    transform = constants->GetConstantByName(NULL, "s_WVS");
}

// FUNCTION: GC471 0x005ca270
bool DropLineRenderer()
{
    if (lineRenderer) {
        delete lineRenderer;
        lineRenderer = NULL;
    }
    return true;
}

// FUNCTION: GC471 0x005ca2c0
bool MakeLineRenderer()
{
    lineRenderer = new LineRenderer;
    return lineRenderer != NULL;
}

// ---- Level bars of background pattern 3

/** Shader for the level bars: makes each bar as wide as its entry in `s_vw` and multiplies its colors by one color. */
// GLOBAL: GC471 0x0077f150
static char waveCode[] =
    "\tstruct VS_INPUT\t"
    "{\t\t"
    "float3\tPos\t\t: POSITION;\t\t"
    "float4  Color   : COLOR;\t\t"
    "float4  Index   : BLENDINDICES;\t"
    "};\t\t"
    "struct VS_OUTPUT\t"
    "{\t\t"
    "float4\tPos\t\t: POSITION;\t\t"
    "float4\tColor\t: COLOR0;\t"
    "};\t\t"
    "float4\t\ts_color\t:\tColor;\t"
    "float\t\ts_vw[32]:\twv;\t"
    "float4x4\ts_WVS\t:\tWVS;\t\t"
    "VS_OUTPUT\tVS( VS_INPUT i )\t"
    "{\t\t"
    "VS_OUTPUT\to;\t\t"
    "i.Pos.x *= s_vw[i.Index.x];\t\t"
    "o.Pos   = mul( float4(i.Pos,1.0f), s_WVS );\t\t"
    "o.Color = s_color * i.Color;\t\t"
    "return o;\t"
    "}\t";
/** Corners for the level bars: WaveVertex. */
// GLOBAL: GC471 0x0077f2ec
static D3DVERTEXELEMENT9 waveLayout[] = {
    { 0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
    { 0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
    { 0, 16, D3DDECLTYPE_UBYTE4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0 },
    D3DDECL_END()
};

/** A corner of a level bar. 20 bytes. A bar has two halves, left and right of the middle. */
struct WaveVertex {
    float x,                       ///< -1 left end, 0 middle, 1 right end. The shader multiplies it by the bar's level.
        y,                         ///< Number of the bar at one of its long edges, one more at the other.
        z;                         ///< Always 0.
    D3DCOLOR color;                ///< White, solid in the middle and clear at both ends.
    BYTE row;                      ///< Number of the bar, 0 to 31.
    BYTE unused[3];                ///< Not set and not used.
};

// FUNCTION: GC471 0x005ca350
WaveRenderer::~WaveRenderer()
{
    RELEASE(corners);
    RELEASE(shader);
    RELEASE(constants);
    RELEASE(layout);
}

// FUNCTION: GC471 0x005ca3d0
WaveRenderer::WaveRenderer()
    : corners(NULL), shader(NULL), constants(NULL), layout(NULL)
{
    WaveVertex* corner;
    ID3DXBuffer* codeNo;
    ID3DXBuffer* errors;
    GetDevice()->CreateVertexBuffer(32 * 12 * sizeof(WaveVertex), 0, 0, D3DPOOL_MANAGED, &corners, NULL);
    corners->Lock(0, 32 * 12 * sizeof(WaveVertex), (void**)&corner, 0);
    int lightId[3] = { 0, 255, 0 };
    for (int i = 0; i < 32; i++) {
        float which[3] = { -1.0f, 0.0f, 1.0f };
        float top = (float)i;
        float bottomNo = (float)(i + 1);
        float* xId = which;
        int* myAlpha = lightId;
        for (int j = 0; j < 2; j++, xId++, myAlpha++) {
            corner->x = xId[0];
            corner->y = top;
            corner->z = 0.0f;
            corner->color = D3DCOLOR_ARGB(myAlpha[0], 255, 255, 255);
            corner->row = (BYTE)i;
            corner++;
            corner->x = xId[1];
            corner->y = top;
            corner->z = 0.0f;
            corner->color = D3DCOLOR_ARGB(myAlpha[1], 255, 255, 255);
            corner->row = (BYTE)i;
            corner++;
            corner->x = xId[1];
            corner->y = bottomNo;
            corner->z = 0.0f;
            corner->color = D3DCOLOR_ARGB(myAlpha[1], 255, 255, 255);
            corner->row = (BYTE)i;
            corner++;
            corner->x = xId[1];
            corner->y = bottomNo;
            corner->z = 0.0f;
            corner->color = D3DCOLOR_ARGB(myAlpha[1], 255, 255, 255);
            corner->row = (BYTE)i;
            corner++;
            corner->x = xId[0];
            corner->y = bottomNo;
            corner->z = 0.0f;
            corner->color = D3DCOLOR_ARGB(myAlpha[0], 255, 255, 255);
            corner->row = (BYTE)i;
            corner++;
            corner->x = xId[0];
            corner->y = top;
            corner->z = 0.0f;
            corner->color = D3DCOLOR_ARGB(myAlpha[0], 255, 255, 255);
            corner->row = (BYTE)i;
            corner++;
        }
    }
    corners->Unlock();
    GetDevice()->CreateVertexDeclaration(waveLayout, &layout);
    D3DXCompileShader(waveCode, sizeof(waveCode), NULL, NULL, "VS", "vs_2_0", 0, &codeNo, &errors, &constants);
    if (errors) {
        OutputDebugStringA((const char*)errors->GetBufferPointer());
        errors->Release();
    }
    if (!codeNo) {
        return;
    }
    GetDevice()->CreateVertexShader((const DWORD*)codeNo->GetBufferPointer(), &shader);
    if (codeNo) {
        codeNo->Release();
    }
}

// FUNCTION: GC471 0x005ca7c0
void DropWaveRenderer()
{
    if (waveRenderer) {
        delete waveRenderer;
        waveRenderer = NULL;
    }
}

// FUNCTION: GC471 0x005ca810
void MakeWaveRenderer()
{
    if (!waveRenderer) {
        waveRenderer = new WaveRenderer;
    }
}

// ---- Pictures in one color

/** Shader for the corners of a model with a texture, multiplied by one color. */
// GLOBAL: GC471 0x0077f310
static char texturedCode[] =
    "\tstruct VS_INPUT\t"
    "{\t\t"
    "float4\tPos\t\t: POSITION;\t\t"
    "float2\tTex\t\t: TEXCOORD0;\t"
    "};\t\t"
    "float4\t\ts_color\t: StartColor;\t"
    "float4x4\ts_WVS\t: WVS;\t\t"
    "struct VS_OUTPUT\t"
    "{\t\t"
    "float4\tPos\t\t: POSITION;\t\t"
    "float4\tColor\t: COLOR0;\t\t"
    "float2\tTex\t\t: TEXCOORD0;\t"
    "};\t\t"
    "VS_OUTPUT\tVS( VS_INPUT i )\t"
    "{\t\t"
    "VS_OUTPUT\to;\t\t"
    "o.Pos   = mul( i.Pos, s_WVS );\t\t"
    "o.Tex   = i.Tex;\t\t"
    "o.Color = s_color;\t\t"
    "return o;\t"
    "}\t";

// FUNCTION: GC471 0x005caf80
TexturedRenderer::~TexturedRenderer()
{
    RELEASE(shader);
    RELEASE(constants);
}

// FUNCTION: GC471 0x005cafd0
TexturedRenderer::TexturedRenderer()
    : shader(NULL), constants(NULL)
{
    ID3DXBuffer* codeNo;
    ID3DXBuffer* errors;
    D3DXCompileShader(texturedCode, sizeof(texturedCode), NULL, NULL, "VS", "vs_2_0", 0, &codeNo, &errors, &constants);
    if (errors) {
        OutputDebugStringA((const char*)errors->GetBufferPointer());
        errors->Release();
    }
    if (!codeNo) {
        return;
    }
    GetDevice()->CreateVertexShader((const DWORD*)codeNo->GetBufferPointer(), &shader);
    if (codeNo) {
        codeNo->Release();
    }
}

// FUNCTION: GC471 0x005cb0a0
bool DropTexturedRenderer()
{
    if (texturedRenderer) {
        delete texturedRenderer;
        texturedRenderer = NULL;
    }
    return true;
}

// FUNCTION: GC471 0x005cb0f0
bool MakeTexturedRenderer()
{
    texturedRenderer = new TexturedRenderer;
    return texturedRenderer != NULL;
}

// ---- Words that say who leads in a linked game

/** Shader for the words 1ST to 4TH: turns pixels of a screen of 720 x 1280 into its place, with one color. */
// GLOBAL: GC471 0x0077f488
static char rankCode[] =
    "\tstruct VS_INPUT\t"
    "{\t\t"
    "float3\tPos\t\t: POSITION;\t\t"
    "float4\tTex\t\t: TEXCOORD0;\t"
    "};\t\t"
    "float4\ts_color\t: StartColor;\t"
    "float4\ts_offset: Offset;\t\t"
    "struct VS_OUTPUT\t"
    "{\t\t"
    "float4\tPos\t\t: POSITION;\t\t"
    "float4\tColor\t: COLOR0;\t\t"
    "float4\tTex\t\t: TEXCOORD0;\t"
    "};\t\t"
    "VS_OUTPUT\tVS( VS_INPUT i )\t"
    "{\t\t"
    "VS_OUTPUT\to;\t\t"
    "o.Pos   = float4( ( i.Pos + s_offset.xyz ) * float3( 2.0f/720.0f, -2.0f/1280.0f, 1.0f ) - float3( 1.0f, -1.0f, 0.0f ) , 1.0f );\t\t"
    "o.Color = s_color;\t\t"
    "o.Tex   = i.Tex;\t\t"
    "return o;\t"
    "}\t";

/** A corner of a letter. 20 bytes. */
struct TextVertex {
    float x,                       ///< Pixels from the beginning of the word.
        y,                         ///< Pixels from its upper edge.
        z;                         ///< Always 0.
    float u,                       ///< Place in the texture, 0 left to 1 right.
        v;                         ///< Place in the texture, 0 top to 1 bottom.
};
/** One word, ready to be drawn. 12 bytes. */
struct RankText {
    IDirect3DVertexBuffer9* corners;                          ///< Six TextVertex for each letter. NULL for no word.
    int length;                    ///< Number of letters.
    bool isSmall;                  ///< In the small font.
};
/**
 * The words 1ST to 4TH, which say who leads in a linked game. 152 bytes.
 *
 * Made and freed, but never drawn with. SignSet::DrawPlace() shows the places instead.
 */
struct RankRenderer {
    /** Compiles the shader. MakeRankRenderer() adds the words. */
    RankRenderer();
    /** Frees everything. */
    ~RankRenderer();

    IDirect3DVertexShader9* shader;                           ///< The compiled rankCode.
    ID3DXConstantTable* constants;                            ///< Sets the shader's constants.
    RankText texts[12];            ///< +08 Each word in large, then in small. 1ST is 4 and 5, 4TH is 10 and 11. 0 to 3
                                   ///< are empty.
};
/** The one RankRenderer, from MakeRankRenderer() on. */
// GLOBAL: GC471 0x007f24f0
static RankRenderer* rankRenderer;

/**
 * Where a letter is in the small font, 14 x 16 pixels.
 * @param letter  A digit, a letter or one of `! ? , . / - < >` and the space.
 * @param[out] u  Left edge of the letter in the texture of 1024 x 512 pixels, 0 to 1.
 * @param[out] v  Upper edge, 0 to 1. Other characters give the place of the space.
 * @callers SetRankText()
 */
// FUNCTION: GC471 0x005cb180
static void SmallLetter(unsigned char letter, float* u, float* v)
{
    if (letter >= '0' && letter <= '9') {
        int index = letter - '0';
        *u = index * 0.015625f + 0.671875f;
        *v = 0.0f;
        return;
    }
    if (letter >= 'A' && letter <= 'R') {
        int index = letter - 'A';
        *u = index * 0.015625f + 0.671875f;
        *v = 0.03125f;
        return;
    }
    if (letter >= 'S' && letter <= 'Z') {
        int index = letter - 'S';
        *u = index * 0.015625f + 0.671875f;
        *v = 0.0625f;
        return;
    }
    if (letter >= 'a' && letter <= 'j') {
        int index = letter - 'a';
        *u = index * 0.015625f + 0.796875f;
        *v = 0.0625f;
        return;
    }
    if (letter >= 'k' && letter <= 'z') {
        int index = letter - 'k';
        *u = index * 0.015625f + 0.671875f;
        *v = 0.09375f;
        return;
    }
    if (letter == '!') {
        *u = 0.828125f;
        *v = 0.0f;
        return;
    }
    if (letter == '?') {
        *u = 0.84375f;
        *v = 0.0f;
        return;
    }
    if (letter == ',') {
        *u = 0.859375f;
        *v = 0.0f;
        return;
    }
    if (letter == '.') {
        *u = 0.875f;
        *v = 0.0f;
        return;
    }
    if (letter == '/') {
        *u = 0.890625f;
        *v = 0.0f;
        return;
    }
    if (letter == '-') {
        *u = 0.90625f;
        *v = 0.0f;
        return;
    }
    if (letter == '<') {
        *u = 0.921875f;
        *v = 0.0f;
        return;
    }
    if (letter == '>') {
        *u = 0.9375f;
        *v = 0.0f;
        return;
    }
    if (letter == ' ') {
        *u = 0.9375f;
        *v = 0.09375f;
        return;
    }
    *u = 0.9375f;
    *v = 0.09375f;
}

/**
 * Where a letter is in the large font, 30 x 32 pixels.
 * @param letter  A digit, a letter or one of `! ? , . / - < >` and the space.
 * @param[out] u  Left edge of the letter in the texture of 1024 x 512 pixels, 0 to 1.
 * @param[out] v  Upper edge, 0 to 1. Other characters give the place of the space in the small font.
 * @callers SetRankText()
 * @quirk `>` gives the place of the letter A.
 */
// FUNCTION: GC471 0x005cb400
static void LargeLetter(unsigned char letter, float* u, float* v)
{
    if (letter >= '0' && letter <= '9') {
        int index = letter - '0';
        *u = 0.0f + index * 0.03125f;
        *v = 0.21875f;
        return;
    }
    if (letter >= 'A' && letter <= 'D') {
        int index = letter - 'A';
        *u = index * 0.03125f + 0.53125f;
        *v = 0.21875f;
        return;
    }
    if (letter >= 'E' && letter <= 'Y') {
        int index = letter - 'E';
        *u = 0.0f + index * 0.03125f;
        *v = 0.28125f;
        return;
    }
    if (letter == 'Z') {
        int index = letter - 'Z';
        *u = 0.0f + index * 0.03125f;
        *v = 0.34375f;
        return;
    }
    if (letter >= 'a' && letter <= 't') {
        int index = letter - 'a';
        *u = index * 0.03125f + 0.03125f;
        *v = 0.34375f;
        return;
    }
    if (letter >= 'u' && letter <= 'z') {
        int index = letter - 'u';
        *u = 0.0f + index * 0.03125f;
        *v = 0.40625f;
        return;
    }
    if (letter == '!') {
        *u = 0.3125f;
        *v = 0.21875f;
        return;
    }
    if (letter == '?') {
        *u = 0.34375f;
        *v = 0.21875f;
        return;
    }
    if (letter == ',') {
        *u = 0.375f;
        *v = 0.21875f;
        return;
    }
    if (letter == '.') {
        *u = 0.40625f;
        *v = 0.21875f;
        return;
    }
    if (letter == '/') {
        *u = 0.4375f;
        *v = 0.21875f;
        return;
    }
    if (letter == '-') {
        *u = 0.46875f;
        *v = 0.21875f;
        return;
    }
    if (letter == '<') {
        *u = 0.5f;
        *v = 0.21875f;
        return;
    }
    if (letter == '>') {
        *u = 0.53125f;
        *v = 0.21875f;
        return;
    }
    if (letter == ' ') {
        *u = 0.53125f;
        *v = 0.40625f;
        return;
    }
    *u = 0.9375f;
    *v = 0.09375f;
}

// FUNCTION: GC471 0x005cb6d0
RankRenderer::~RankRenderer()
{
    RELEASE(shader);
    RELEASE(constants);
    for (unsigned i = 0; i < 12; i++) {
        RELEASE(texts[i].corners);
    }
}

// FUNCTION: GC471 0x005cb760
RankRenderer::RankRenderer()
    : shader(NULL), constants(NULL)
{
    ID3DXBuffer* codeNo;
    ID3DXBuffer* errors;
    memset(texts, 0, sizeof(texts));
    D3DXCompileShader(rankCode, sizeof(rankCode), NULL, NULL, "VS", "vs_2_0", 0, &codeNo, &errors, &constants);
    if (errors) {
        OutputDebugStringA((const char*)errors->GetBufferPointer());
        errors->Release();
    }
    if (!codeNo) {
        return;
    }
    GetDevice()->CreateVertexShader((const DWORD*)codeNo->GetBufferPointer(), &shader);
    if (codeNo) {
        codeNo->Release();
    }
}

/**
 * Makes the corners for a word. Replaces the old word.
 * @param index    Number of the word, 0 to 11.
 * @param text     The word. NULL was meant to remove it, but its length is taken first, which would crash.
 * @param isSmall  In the small font.
 * @callers MakeRankRenderer()
 */
// FUNCTION: GC471 0x005cb840
static void SetRankText(int index, const char* text, bool isSmall)
{
    RankText* words = &rankRenderer->texts[index];
    words->length = strlen(text);
    words->isSmall = isSmall;
    if (words->corners) {
        words->corners->Release();
        words->corners = NULL;
    }
    if (!text) {
        return;
    }
    TextVertex* corner;
    UINT total = words->length * sizeof(TextVertex) * 6;
    GetDevice()->CreateVertexBuffer(total, 0, 0, D3DPOOL_MANAGED, &words->corners, NULL);
    words->corners->Lock(0, total, (void**)&corner, 0);
    float charWidth = isSmall ? 14.0f : 30.0f;
    float height = isSmall ? 16.0f : 32.0f;
    float widthInU = charWidth / 1024.0f;
    float deltaV = height / 512.0f;
    float left = 0.5f;
    float side, top;
    while (*text) {
        if (isSmall) {
            SmallLetter(*text, &side, &top);
        } else {
            LargeLetter(*text, &side, &top);
        }
        corner[0].x = left;
        corner[0].y = 0.5f;
        corner[0].z = 0.0f;
        corner[0].u = side;
        corner[0].v = top;
        corner[1].x = left;
        corner[1].y = height + 0.5f;
        corner[1].z = 0.0f;
        corner[1].u = side;
        corner[1].v = top + deltaV;
        left += charWidth;
        corner[2].x = left;
        corner[2].y = 0.5f;
        corner[2].z = 0.0f;
        corner[2].u = side + widthInU;
        corner[2].v = top;
        corner[3] = corner[1];
        corner[4] = corner[2];
        corner[5].x = left;
        corner[5].y = height + 0.5f;
        corner[5].z = 0.0f;
        corner[5].u = side + widthInU;
        corner[5].v = top + deltaV;
        text++;
        corner += 6;
    }
    words->corners->Unlock();
}

// FUNCTION: GC471 0x005cbb20
bool DropRankRenderer()
{
    if (rankRenderer) {
        delete rankRenderer;
        rankRenderer = NULL;
    }
    return true;
}

// FUNCTION: GC471 0x005cbb70
bool MakeRankRenderer()
{
    rankRenderer = new RankRenderer;
    if (rankRenderer) {
        SetRankText(4, "1ST", false);
        SetRankText(5, "1ST", true);
        SetRankText(6, "2ND", false);
        SetRankText(7, "2ND", true);
        SetRankText(8, "3RD", false);
        SetRankText(9, "3RD", true);
        SetRankText(10, "4TH", false);
        SetRankText(11, "4TH", true);
        return true;
    } else {
        return false;
    }
}

// ---- Numbers

/** Shader for numbers: looks up each place's character in `s_number` and that character's place in the texture. */
// GLOBAL: GC471 0x0077f650
static char numberCode[] =
    "\tstruct VS_INPUT\t"
    "{\t\t"
    "float3\tPos\t\t\t: POSITION;\t\t"
    "float4\tTex\t\t\t: TEXCOORD0;\t"
    "};\t\t"
    "float2  s_fontsize\t\t: FontSize;\t"
    "float4\ts_offset\t\t: Offset;\t"
    "float4\ts_color\t\t\t: StartColor;\t"
    "float\ts_number[10]\t: Number;\t"
    "float2\ts_uvconst\t\t: UVConst;\t"
    "float\ts_uvarray[22]\t: UVArray;\t"
    "float4x4\ts_WVS\t\t: WVS;\t\t"
    "struct VS_OUTPUT\t"
    "{\t\t"
    "float4\tPos\t\t\t: POSITION;\t\t"
    "float4\tColor\t\t: COLOR0;\t\t"
    "float2\tTex\t\t\t: TEXCOORD0;\t"
    "};\t\t"
    "VS_OUTPUT\tVS( VS_INPUT i )\t"
    "{\t\t"
    "VS_OUTPUT\to;\t\t"
    "float4 pos;\t\t"
    "pos[0] = i.Pos[0]*s_fontsize[0]+s_offset[0];\t\t"
    "pos[1] = i.Pos[1]*s_fontsize[1]+s_offset[1];\t\t"
    "pos[2] = 0.0f;\t\t"
    "pos[3] = 1.0f;\t\t"
    "o.Pos   = mul( pos , s_WVS );\t\t"
    "o.Color = s_color;\t\t"
    "int number = s_number[(int)i.Pos.z];\t\t"
    "o.Tex   = float2( s_uvarray[number*2], s_uvarray[number*2+1] ) + i.Tex.xy * s_uvconst;\t\t"
    "return o;\t"
    "}\t";

/** A corner of a digit. 20 bytes. */
struct NumberVertex {
    float x,                       ///< In characters from the left, 0 to 10.
        y;                         ///< 0 upper edge, 1 lower edge.
    float place;                   ///< Which character of the number: 0 for the last one, 9 for the first.
    float u,                       ///< Place in the character's picture, 0 left to 1 right.
        v;                         ///< Place in the character's picture, 0 top to 1 bottom.
};

// FUNCTION: GC471 0x005cbc90
NumberRenderer::~NumberRenderer()
{
    RELEASE(shader);
    RELEASE(constants);
    RELEASE(corners);
}

// FUNCTION: GC471 0x005cbcf0
NumberRenderer::NumberRenderer()
    : shader(NULL), constants(NULL)
{
    ID3DXBuffer* code;
    ID3DXBuffer* errorsNo;
    D3DXCompileShader(numberCode, sizeof(numberCode), NULL, NULL, "VS", "vs_2_0", 0, &code, &errorsNo, &constants);
    if (errorsNo) {
        OutputDebugStringA((const char*)errorsNo->GetBufferPointer());
        errorsNo->Release();
    }
    if (!code) {
        return;
    }
    GetDevice()->CreateVertexShader((const DWORD*)code->GetBufferPointer(), &shader);
    if (code) {
        code->Release();
    }
    const UINT size = 10 * 6 * sizeof(NumberVertex);
    NumberVertex* corner;
    GetDevice()->CreateVertexBuffer(size, 0, 0, D3DPOOL_MANAGED, &corners, NULL);
    corners->Lock(0, size, (void**)&corner, 0);
    float xNo = 10.0f;
    for (int i = 0; i < 10; i++) {
        corner[0].x = xNo;
        corner[0].y = 0.0f;
        corner[0].place = (float)i;
        corner[0].u = 1.0f;
        corner[0].v = 0.0f;
        corner[1].x = xNo;
        corner[1].y = 1.0f;
        corner[1].place = (float)i;
        corner[1].u = 1.0f;
        corner[1].v = 1.0f;
        xNo -= 1.0f;
        corner[2].x = xNo;
        corner[2].y = 0.0f;
        corner[2].place = (float)i;
        corner[2].u = 0.0f;
        corner[2].v = 0.0f;
        corner[3] = corner[1];
        corner[4] = corner[2];
        corner[5].x = xNo;
        corner[5].y = 1.0f;
        corner[5].place = (float)i;
        corner[5].u = 0.0f;
        corner[5].v = 1.0f;
        corner += 6;
    }
    corners->Unlock();
    transform = constants->GetConstantByName(NULL, "s_WVS");
}

// FUNCTION: GC471 0x005cbf80
bool DropNumberRenderer()
{
    if (numberRenderer) {
        delete numberRenderer;
        numberRenderer = NULL;
    }
    return true;
}

// FUNCTION: GC471 0x005cbfd0
bool MakeNumberRenderer()
{
    numberRenderer = new NumberRenderer;
    return numberRenderer != NULL;
}

// ---- The gauge

/**
 * Shader for the gauge.
 *
 * `s_pow` has four numbers: how many pixels the bar is long, the same as a part of the texture, the brightness of the
 * glow and that of the bright bar.
 */
// GLOBAL: GC471 0x0077f9f0
static char gaugeCode[] =
    "\tstruct VS_INPUT\t"
    "{\t\t"
    "float2\tPos\t\t: POSITION;\t\t"
    "float3\tTex\t\t: TEXCOORD;\t\t"
    "float3\tAlpha\t: COLOR;\t"
    "};\t\t"
    "float4\t\ts_pow\t: Pow;\t"
    "float4x4\ts_WVS\t: WVS;\t\t"
    "struct VS_OUTPUT\t"
    "{\t\t"
    "float4\tPos\t\t: POSITION;\t\t"
    "float2\tTex\t\t: TEXCOORD;\t\t"
    "float4\tColor\t: COLOR;\t"
    "};\t\t"
    "VS_OUTPUT\tVS( VS_INPUT i )\t"
    "{\t\t"
    "VS_OUTPUT\to;\t\t"
    "float4 pos;\t\t"
    "pos[0] = i.Pos[0] + i.Tex.z * s_pow.x;\t\t"
    "pos[1] = i.Pos[1];\t\t"
    "pos[2] = 0.0f;\t\t"
    "pos[3] = 1.0f;\t\t"
    "o.Pos   = mul( pos , s_WVS );\t\t"
    "o.Tex.x = i.Tex.x + i.Tex.z * s_pow.y;\t\t"
    "o.Tex.y = i.Tex.y;\t\t"
    "o.Color = float4( 1.0f, 1.0f, 1.0f, i.Alpha.x + i.Alpha.y * s_pow.z + i.Alpha.z* s_pow.w);\t\t"
    "return o;\t"
    "}\t";
/** Corners for the gauge: GaugeVertex. */
// GLOBAL: GC471 0x0077fc38
static D3DVERTEXELEMENT9 gaugeLayout[] = {
    { 0, 0, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
    { 0, 8, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
    { 0, 20, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
    D3DDECL_END()
};

/** A corner of the gauge. 32 bytes. */
struct GaugeVertex {
    /**
     * Sets the six corners of a rectangle that shows its texture at full size.
     * @param[out] corner  The six corners.
     * @param left         Left edge in the texture of 1024 x 512, in pixels.
     * @param top          Upper edge in the texture.
     * @param right        Right edge in the texture.
     * @param bottom       Lower edge in the texture.
     * @param x            Left edge on the screen, in pixels.
     * @param y            Upper edge on the screen.
     * @param stretch      1 lets the right edge move with the gauge, 0 not.
     * @param steady       Alpha that it always has, 0 to 1.
     * @param beat         Alpha that it has times the brightness of the glow.
     * @param glow         Alpha that it has times the brightness of the bright bar.
     * @callers GaugeRenderer::GaugeRenderer()
     */
    // EXTERN: GC471 0x00441140
    static void SetQuad(GaugeVertex* corner, float left, float top, float right, float bottom, float x, float y, float stretch,
                        float steady, float beat, float glow);

    float x,                       ///< Pixels from the left of the screen, for an empty gauge.
        y;                         ///< Pixels from the top of the screen.
    float u,                       ///< Place in the texture, 0 to 1, for an empty gauge.
        v;                         ///< Place in the texture, 0 to 1.
    float stretch;                 ///< Part of the gauge's length that is added to #x and #u: 0 or 1.
    float steady,                  ///< Alpha that it always has.
        beat,                      ///< Alpha times the brightness of the glow.
        glow;                      ///< +14 Alpha times the brightness of the bright bar. The offset is that of #steady.
};

// FUNCTION: GC471 0x00441140
inline void GaugeVertex::SetQuad(GaugeVertex* corner, float left, float top, float right, float bottom, float x, float y, float stretch,
                                 float steady, float beat, float glow)
{
    x += 0.5f;
    y += 0.5f;
    float endX = right - left + x;
    float endY = bottom - top + y;
    corner[0].x = x;
    corner[0].y = y;
    corner[0].u = left / 1024.0f;
    corner[0].v = top / 512.0f;
    corner[0].stretch = 0.0f;
    corner[0].steady = steady;
    corner[0].beat = beat;
    corner[0].glow = glow;
    corner[1].x = x;
    corner[1].y = endY;
    corner[1].u = left / 1024.0f;
    corner[1].v = bottom / 512.0f;
    corner[1].stretch = 0.0f;
    corner[1].steady = steady;
    corner[1].beat = beat;
    corner[1].glow = glow;
    corner[2].x = endX;
    corner[2].y = y;
    corner[2].u = right / 1024.0f;
    corner[2].v = top / 512.0f;
    corner[2].stretch = stretch;
    corner[2].steady = steady;
    corner[2].beat = beat;
    corner[2].glow = glow;
    corner[3] = corner[1];
    corner[4] = corner[2];
    corner[5].x = endX;
    corner[5].y = endY;
    corner[5].u = right / 1024.0f;
    corner[5].v = bottom / 512.0f;
    corner[5].stretch = stretch;
    corner[5].steady = steady;
    corner[5].beat = beat;
    corner[5].glow = glow;
}

// FUNCTION: GC471 0x005cc930
GaugeRenderer::~GaugeRenderer()
{
    RELEASE(shader);
    RELEASE(constants);
    RELEASE(corners);
    RELEASE(layout);
}

// FUNCTION: GC471 0x005cc9b0
GaugeRenderer::GaugeRenderer()
    : shader(NULL), constants(NULL)
{
    ID3DXBuffer* code;
    ID3DXBuffer* error;
    D3DXCompileShader(gaugeCode, sizeof(gaugeCode), NULL, NULL, "VS", "vs_2_0", 0, &code, &error, &constants);
    if (error) {
        OutputDebugStringA((const char*)error->GetBufferPointer());
        error->Release();
    }
    if (!code) {
        return;
    }
    GetDevice()->CreateVertexShader((const DWORD*)code->GetBufferPointer(), &shader);
    if (code) {
        code->Release();
    }
    GetDevice()->CreateVertexDeclaration(gaugeLayout, &layout);
    GaugeVertex* corner;
    GetDevice()->CreateVertexBuffer(5 * 6 * sizeof(GaugeVertex), 0, 0, D3DPOOL_MANAGED, &corners, NULL);
    corners->Lock(0, 5 * 6 * sizeof(GaugeVertex), (void**)&corner, 0);
    int index = 0;
    GaugeVertex::SetQuad(&corner[index++ * 6], 0.0f, 0.0f, 656.0f, 16.0f, 32.0f, 144.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    GaugeVertex::SetQuad(&corner[index++ * 6], 0.0f, 16.0f, 0.0f, 32.0f, 128.0f, 144.0f, 1.0f, 1.0f, 0.0f, 0.0f);
    GaugeVertex::SetQuad(&corner[index++ * 6], 0.0f, 304.0f, 0.0f, 320.0f, 128.0f, 144.0f, 1.0f, 0.0f, 0.0f, 1.0f);
    GaugeVertex::SetQuad(&corner[index++ * 6], 672.0f, 0.0f, 688.0f, 16.0f, 519.0f, 144.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    GaugeVertex::SetQuad(&corner[index++ * 6], 0.0f, 32.0f, 688.0f, 80.0f, 16.0f, 128.0f, 0.0f, 0.0f, 1.0f, 0.0f);
    corners->Unlock();
    transform = constants->GetConstantByName(NULL, "s_WVS");
}

// FUNCTION: GC471 0x005ccd60
bool DropGaugeRenderer()
{
    if (gaugeRenderer) {
        delete gaugeRenderer;
        gaugeRenderer = NULL;
    }
    return true;
}

// FUNCTION: GC471 0x005ccdb0
bool MakeGaugeRenderer()
{
    gaugeRenderer = new GaugeRenderer;
    return gaugeRenderer != NULL;
}

// ---- Rings

/** Shader for rings: turns the number of a corner into a place on the circle. */
// GLOBAL: GC471 0x0077fc58
static char ringCode[] =
    "\tstruct VS_INPUT\t"
    "{\t\t"
    "float\tPos\t\t: POSITION;\t"
    "};\t\t"
    "float4\t\ts_color\t: StartColor;\t"
    "float4x4\ts_WVS\t: WVS;\t"
    "float2\t\ts_rad;\t\t\t"
    "struct VS_OUTPUT\t"
    "{\t\t"
    "float4\tPos\t\t: POSITION;\t\t"
    "float4\tColor\t: COLOR0;\t"
    "};\t\t"
    "VS_OUTPUT\tVS( VS_INPUT i )\t"
    "{\t\t"
    "VS_OUTPUT\to;\t\t"
    "float rad = s_rad.x * i.Pos;\t\t"
    "float4 Pos = float4( float2( cos(rad) ,  sin(rad) ) * s_rad.y, 0.0f, 1.0f );\t\t"
    "o.Pos   = mul( Pos, s_WVS );\t\t"
    "o.Color = s_color;\t\t"
    "return o;\t"
    "}\t";
/** Corners for rings: one float, the number of the corner. */
// GLOBAL: GC471 0x0077fdec
static D3DVERTEXELEMENT9 ringLayout[] = {
    { 0, 0, D3DDECLTYPE_FLOAT1, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
    D3DDECL_END()
};

// FUNCTION: GC471 0x005cd100
RingRenderer::~RingRenderer()
{
    RELEASE(corners);
    RELEASE(shader);
    RELEASE(constants);
    RELEASE(layout);
}

// FUNCTION: GC471 0x005cd180
RingRenderer::RingRenderer()
    : corners(NULL), shader(NULL), constants(NULL), layout(NULL)
{
    ID3DXBuffer* codeNo;
    ID3DXBuffer* errors;
    float* corner;
    GetDevice()->CreateVertexBuffer(64 * sizeof(float), 0, 0, D3DPOOL_MANAGED, &corners, NULL);
    corners->Lock(0, 64 * sizeof(float), (void**)&corner, 0);
    for (int i = 0; i < 64; i++) {
        corner[i] = (float)i;
    }
    corners->Unlock();
    GetDevice()->CreateVertexDeclaration(ringLayout, &layout);
    D3DXCompileShader(ringCode, sizeof(ringCode), NULL, NULL, "VS", "vs_2_0", 0, &codeNo, &errors, &constants);
    if (errors) {
        OutputDebugStringA((const char*)errors->GetBufferPointer());
        errors->Release();
    }
    if (!codeNo) {
        return;
    }
    GetDevice()->CreateVertexShader((const DWORD*)codeNo->GetBufferPointer(), &shader);
    if (codeNo) {
        codeNo->Release();
    }
    color = constants->GetConstantByName(NULL, "s_color");
    shape = constants->GetConstantByName(NULL, "s_rad");
    transform = constants->GetConstantByName(NULL, "s_WVS");
}

// FUNCTION: GC471 0x005cd590
bool DropRingRenderer()
{
    if (ringRenderer) {
        delete ringRenderer;
        ringRenderer = NULL;
    }
    return true;
}

// FUNCTION: GC471 0x005cd5e0
bool MakeRingRenderer()
{
    ringRenderer = new RingRenderer;
    return ringRenderer != NULL;
}

// Written by the compiler for `delete`.
// FUNCTION: GC471 0x00441110 ??_GRingRenderer@@QAEPAXI@Z
// FUNCTION: GC471 0x00441310 ??_GGaugeRenderer@@QAEPAXI@Z
// FUNCTION: GC471 0x00441340 ??_GNumberRenderer@@QAEPAXI@Z
// FUNCTION: GC471 0x00441370 ??_GRankRenderer@@QAEPAXI@Z
// FUNCTION: GC471 0x004413a0 ??_GTexturedRenderer@@QAEPAXI@Z
// FUNCTION: GC471 0x004413d0 ??_GWaveRenderer@@QAEPAXI@Z
// FUNCTION: GC471 0x00441400 ??_GLineRenderer@@QAEPAXI@Z
// FUNCTION: GC471 0x00441430 ??_GModelRenderer@@QAEPAXI@Z
// FUNCTION: GC471 0x00441460 ??_GScreenRenderer@@QAEPAXI@Z
