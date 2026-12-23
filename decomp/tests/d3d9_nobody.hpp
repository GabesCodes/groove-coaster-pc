/**
 * @file
 * Direct3D 9 objects in which every method ends the test. `trace_movie.cpp` derives its own from them and answers
 * only the methods that the movie player may call.
 */
#pragma once
#include <d3d9.h>
/** Tells which method was called and ends the test. The program that includes this file defines it. */
[[noreturn]] void nobody(const char* name);
/** Base for a device. Counts references. All other methods end the test. */
struct NoDirect3DDevice9 : IDirect3DDevice9 {
    ULONG refs = 1;                ///< References. The object deletes itself at 0.
    virtual ~NoDirect3DDevice9() = default; ///< Lets Release() delete the derived object.
    HRESULT __stdcall QueryInterface(REFIID, void**) override { return E_NOINTERFACE; } ///< Never finds one.
    ULONG __stdcall AddRef() override { return ++refs; } ///< Adds a reference.
    /** Gives one back. */
    ULONG __stdcall Release() override { const auto left = --refs; if (!left) delete this; return left; }
    HRESULT __stdcall TestCooperativeLevel() override { nobody("TestCooperativeLevel"); } ///< Ends the test.
    UINT __stdcall GetAvailableTextureMem() override { nobody("GetAvailableTextureMem"); } ///< Ends the test.
    HRESULT __stdcall EvictManagedResources() override { nobody("EvictManagedResources"); } ///< Ends the test.
    HRESULT __stdcall GetDirect3D(IDirect3D9**) override { nobody("GetDirect3D"); } ///< Ends the test.
    HRESULT __stdcall GetDeviceCaps(D3DCAPS9*) override { nobody("GetDeviceCaps"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall GetDisplayMode(UINT, D3DDISPLAYMODE*) override { nobody("GetDisplayMode"); }
    /** Ends the test. */
    HRESULT __stdcall GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS *) override { nobody("GetCreationParameters"); }
    /** Ends the test. */
    HRESULT __stdcall SetCursorProperties(UINT, UINT, IDirect3DSurface9*) override { nobody("SetCursorProperties"); }
    void __stdcall SetCursorPosition(int, int, DWORD) override { nobody("SetCursorPosition"); } ///< Ends the test.
    BOOL __stdcall ShowCursor(BOOL) override { nobody("ShowCursor"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS*, IDirect3DSwapChain9**) override { nobody("CreateAdditionalSwapChain"); }
    /** Ends the test. */
    HRESULT __stdcall GetSwapChain(UINT, IDirect3DSwapChain9**) override { nobody("GetSwapChain"); }
    UINT __stdcall GetNumberOfSwapChains() override { nobody("GetNumberOfSwapChains"); } ///< Ends the test.
    HRESULT __stdcall Reset(D3DPRESENT_PARAMETERS*) override { nobody("Reset"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall Present(CONST RECT*, CONST RECT*, HWND, CONST RGNDATA*) override { nobody("Present"); }
    /** Ends the test. */
    HRESULT __stdcall GetBackBuffer(UINT, UINT, D3DBACKBUFFER_TYPE, IDirect3DSurface9**) override { nobody("GetBackBuffer"); }
    /** Ends the test. */
    HRESULT __stdcall GetRasterStatus(UINT, D3DRASTER_STATUS*) override { nobody("GetRasterStatus"); }
    HRESULT __stdcall SetDialogBoxMode(BOOL) override { nobody("SetDialogBoxMode"); } ///< Ends the test.
    /** Ends the test. */
    void __stdcall SetGammaRamp(UINT, DWORD, CONST D3DGAMMARAMP*) override { nobody("SetGammaRamp"); }
    void __stdcall GetGammaRamp(UINT, D3DGAMMARAMP*) override { nobody("GetGammaRamp"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall CreateVolumeTexture(UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DVolumeTexture9**, HANDLE*) override { nobody("CreateVolumeTexture"); }
    /** Ends the test. */
    HRESULT __stdcall CreateCubeTexture(UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DCubeTexture9**, HANDLE*) override { nobody("CreateCubeTexture"); }
    /** Ends the test. */
    HRESULT __stdcall CreateVertexBuffer(UINT, DWORD, DWORD, D3DPOOL, IDirect3DVertexBuffer9**, HANDLE*) override { nobody("CreateVertexBuffer"); }
    /** Ends the test. */
    HRESULT __stdcall CreateIndexBuffer(UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DIndexBuffer9**, HANDLE*) override { nobody("CreateIndexBuffer"); }
    /** Ends the test. */
    HRESULT __stdcall CreateRenderTarget(UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL, IDirect3DSurface9**, HANDLE*) override { nobody("CreateRenderTarget"); }
    /** Ends the test. */
    HRESULT __stdcall CreateDepthStencilSurface(UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL, IDirect3DSurface9**, HANDLE*) override { nobody("CreateDepthStencilSurface"); }
    /** Ends the test. */
    HRESULT __stdcall UpdateSurface(IDirect3DSurface9*, CONST RECT*, IDirect3DSurface9*, CONST POINT*) override { nobody("UpdateSurface"); }
    /** Ends the test. */
    HRESULT __stdcall UpdateTexture(IDirect3DBaseTexture9*, IDirect3DBaseTexture9*) override { nobody("UpdateTexture"); }
    /** Ends the test. */
    HRESULT __stdcall GetRenderTargetData(IDirect3DSurface9*, IDirect3DSurface9*) override { nobody("GetRenderTargetData"); }
    /** Ends the test. */
    HRESULT __stdcall GetFrontBufferData(UINT, IDirect3DSurface9*) override { nobody("GetFrontBufferData"); }
    /** Ends the test. */
    HRESULT __stdcall StretchRect(IDirect3DSurface9*, CONST RECT*, IDirect3DSurface9*, CONST RECT*, D3DTEXTUREFILTERTYPE) override { nobody("StretchRect"); }
    /** Ends the test. */
    HRESULT __stdcall ColorFill(IDirect3DSurface9*, CONST RECT*, D3DCOLOR) override { nobody("ColorFill"); }
    /** Ends the test. */
    HRESULT __stdcall CreateOffscreenPlainSurface(UINT, UINT, D3DFORMAT, D3DPOOL, IDirect3DSurface9**, HANDLE*) override { nobody("CreateOffscreenPlainSurface"); }
    HRESULT __stdcall BeginScene() override { nobody("BeginScene"); } ///< Ends the test.
    HRESULT __stdcall EndScene() override { nobody("EndScene"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall SetTransform(D3DTRANSFORMSTATETYPE, CONST D3DMATRIX*) override { nobody("SetTransform"); }
    /** Ends the test. */
    HRESULT __stdcall GetTransform(D3DTRANSFORMSTATETYPE, D3DMATRIX*) override { nobody("GetTransform"); }
    /** Ends the test. */
    HRESULT __stdcall MultiplyTransform(D3DTRANSFORMSTATETYPE, CONST D3DMATRIX*) override { nobody("MultiplyTransform"); }
    HRESULT __stdcall SetMaterial(CONST D3DMATERIAL9*) override { nobody("SetMaterial"); } ///< Ends the test.
    HRESULT __stdcall GetMaterial(D3DMATERIAL9*) override { nobody("GetMaterial"); } ///< Ends the test.
    HRESULT __stdcall SetLight(DWORD, CONST D3DLIGHT9*) override { nobody("SetLight"); } ///< Ends the test.
    HRESULT __stdcall GetLight(DWORD, D3DLIGHT9*) override { nobody("GetLight"); } ///< Ends the test.
    HRESULT __stdcall LightEnable(DWORD, BOOL) override { nobody("LightEnable"); } ///< Ends the test.
    HRESULT __stdcall GetLightEnable(DWORD, BOOL*) override { nobody("GetLightEnable"); } ///< Ends the test.
    HRESULT __stdcall SetClipPlane(DWORD, CONST float*) override { nobody("SetClipPlane"); } ///< Ends the test.
    HRESULT __stdcall GetClipPlane(DWORD, float*) override { nobody("GetClipPlane"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall GetRenderState(D3DRENDERSTATETYPE, DWORD*) override { nobody("GetRenderState"); }
    HRESULT __stdcall BeginStateBlock() override { nobody("BeginStateBlock"); } ///< Ends the test.
    HRESULT __stdcall EndStateBlock(IDirect3DStateBlock9**) override { nobody("EndStateBlock"); } ///< Ends the test.
    HRESULT __stdcall SetClipStatus(CONST D3DCLIPSTATUS9*) override { nobody("SetClipStatus"); } ///< Ends the test.
    HRESULT __stdcall GetClipStatus(D3DCLIPSTATUS9*) override { nobody("GetClipStatus"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall GetTexture(DWORD, IDirect3DBaseTexture9**) override { nobody("GetTexture"); }
    /** Ends the test. */
    HRESULT __stdcall GetTextureStageState(DWORD, D3DTEXTURESTAGESTATETYPE, DWORD*) override { nobody("GetTextureStageState"); }
    /** Ends the test. */
    HRESULT __stdcall SetTextureStageState(DWORD, D3DTEXTURESTAGESTATETYPE, DWORD) override { nobody("SetTextureStageState"); }
    /** Ends the test. */
    HRESULT __stdcall GetSamplerState(DWORD, D3DSAMPLERSTATETYPE, DWORD*) override { nobody("GetSamplerState"); }
    HRESULT __stdcall ValidateDevice(DWORD*) override { nobody("ValidateDevice"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall SetPaletteEntries(UINT, CONST PALETTEENTRY*) override { nobody("SetPaletteEntries"); }
    /** Ends the test. */
    HRESULT __stdcall GetPaletteEntries(UINT, PALETTEENTRY*) override { nobody("GetPaletteEntries"); }
    /** Ends the test. */
    HRESULT __stdcall SetCurrentTexturePalette(UINT) override { nobody("SetCurrentTexturePalette"); }
    /** Ends the test. */
    HRESULT __stdcall GetCurrentTexturePalette(UINT *) override { nobody("GetCurrentTexturePalette"); }
    HRESULT __stdcall GetScissorRect(RECT*) override { nobody("GetScissorRect"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall SetSoftwareVertexProcessing(BOOL) override { nobody("SetSoftwareVertexProcessing"); }
    /** Ends the test. */
    BOOL __stdcall GetSoftwareVertexProcessing() override { nobody("GetSoftwareVertexProcessing"); }
    HRESULT __stdcall SetNPatchMode(float) override { nobody("SetNPatchMode"); } ///< Ends the test.
    float __stdcall GetNPatchMode() override { nobody("GetNPatchMode"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall DrawPrimitive(D3DPRIMITIVETYPE, UINT, UINT) override { nobody("DrawPrimitive"); }
    /** Ends the test. */
    HRESULT __stdcall DrawIndexedPrimitive(D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT) override { nobody("DrawIndexedPrimitive"); }
    /** Ends the test. */
    HRESULT __stdcall DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE, UINT, UINT, UINT, CONST void*, D3DFORMAT, CONST void*, UINT) override { nobody("DrawIndexedPrimitiveUP"); }
    /** Ends the test. */
    HRESULT __stdcall ProcessVertices(UINT, UINT, UINT, IDirect3DVertexBuffer9*, IDirect3DVertexDeclaration9*, DWORD) override { nobody("ProcessVertices"); }
    /** Ends the test. */
    HRESULT __stdcall GetVertexDeclaration(IDirect3DVertexDeclaration9**) override { nobody("GetVertexDeclaration"); }
    HRESULT __stdcall SetFVF(DWORD) override { nobody("SetFVF"); } ///< Ends the test.
    HRESULT __stdcall GetFVF(DWORD*) override { nobody("GetFVF"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall GetVertexShader(IDirect3DVertexShader9**) override { nobody("GetVertexShader"); }
    /** Ends the test. */
    HRESULT __stdcall GetVertexShaderConstantF(UINT, float*, UINT) override { nobody("GetVertexShaderConstantF"); }
    /** Ends the test. */
    HRESULT __stdcall SetVertexShaderConstantI(UINT, CONST int*, UINT) override { nobody("SetVertexShaderConstantI"); }
    /** Ends the test. */
    HRESULT __stdcall GetVertexShaderConstantI(UINT, int*, UINT) override { nobody("GetVertexShaderConstantI"); }
    /** Ends the test. */
    HRESULT __stdcall SetVertexShaderConstantB(UINT, CONST BOOL*, UINT) override { nobody("SetVertexShaderConstantB"); }
    /** Ends the test. */
    HRESULT __stdcall GetVertexShaderConstantB(UINT, BOOL*, UINT) override { nobody("GetVertexShaderConstantB"); }
    /** Ends the test. */
    HRESULT __stdcall SetStreamSource(UINT, IDirect3DVertexBuffer9*, UINT, UINT) override { nobody("SetStreamSource"); }
    /** Ends the test. */
    HRESULT __stdcall GetStreamSource(UINT, IDirect3DVertexBuffer9**, UINT*, UINT*) override { nobody("GetStreamSource"); }
    HRESULT __stdcall SetStreamSourceFreq(UINT, UINT) override { nobody("SetStreamSourceFreq"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall GetStreamSourceFreq(UINT, UINT*) override { nobody("GetStreamSourceFreq"); }
    HRESULT __stdcall SetIndices(IDirect3DIndexBuffer9*) override { nobody("SetIndices"); } ///< Ends the test.
    HRESULT __stdcall GetIndices(IDirect3DIndexBuffer9**) override { nobody("GetIndices"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall GetPixelShader(IDirect3DPixelShader9**) override { nobody("GetPixelShader"); }
    /** Ends the test. */
    HRESULT __stdcall SetPixelShaderConstantF(UINT, CONST float*, UINT) override { nobody("SetPixelShaderConstantF"); }
    /** Ends the test. */
    HRESULT __stdcall GetPixelShaderConstantF(UINT, float*, UINT) override { nobody("GetPixelShaderConstantF"); }
    /** Ends the test. */
    HRESULT __stdcall SetPixelShaderConstantI(UINT, CONST int*, UINT) override { nobody("SetPixelShaderConstantI"); }
    /** Ends the test. */
    HRESULT __stdcall GetPixelShaderConstantI(UINT, int*, UINT) override { nobody("GetPixelShaderConstantI"); }
    /** Ends the test. */
    HRESULT __stdcall SetPixelShaderConstantB(UINT, CONST BOOL*, UINT) override { nobody("SetPixelShaderConstantB"); }
    /** Ends the test. */
    HRESULT __stdcall GetPixelShaderConstantB(UINT, BOOL*, UINT) override { nobody("GetPixelShaderConstantB"); }
    /** Ends the test. */
    HRESULT __stdcall DrawRectPatch(UINT, CONST float*, CONST D3DRECTPATCH_INFO*) override { nobody("DrawRectPatch"); }
    /** Ends the test. */
    HRESULT __stdcall DrawTriPatch(UINT, CONST float*, CONST D3DTRIPATCH_INFO*) override { nobody("DrawTriPatch"); }
    HRESULT __stdcall DeletePatch(UINT) override { nobody("DeletePatch"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall CreateQuery(D3DQUERYTYPE, IDirect3DQuery9**) override { nobody("CreateQuery"); }
};
/** Base for a texture. Counts references. All other methods end the test. */
struct NoDirect3DTexture9 : IDirect3DTexture9 {
    ULONG refs = 1;                ///< References. The object deletes itself at 0.
    virtual ~NoDirect3DTexture9() = default; ///< Lets Release() delete the derived object.
    HRESULT __stdcall QueryInterface(REFIID, void**) override { return E_NOINTERFACE; } ///< Never finds one.
    ULONG __stdcall AddRef() override { return ++refs; } ///< Adds a reference.
    /** Gives one back. */
    ULONG __stdcall Release() override { const auto left = --refs; if (!left) delete this; return left; }
    HRESULT __stdcall GetDevice(IDirect3DDevice9**) override { nobody("GetDevice"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall SetPrivateData(REFGUID, CONST void*, DWORD, DWORD) override { nobody("SetPrivateData"); }
    /** Ends the test. */
    HRESULT __stdcall GetPrivateData(REFGUID, void*, DWORD*) override { nobody("GetPrivateData"); }
    HRESULT __stdcall FreePrivateData(REFGUID) override { nobody("FreePrivateData"); } ///< Ends the test.
    DWORD __stdcall SetPriority(DWORD) override { nobody("SetPriority"); } ///< Ends the test.
    DWORD __stdcall GetPriority() override { nobody("GetPriority"); } ///< Ends the test.
    void __stdcall PreLoad() override { nobody("PreLoad"); } ///< Ends the test.
    D3DRESOURCETYPE __stdcall GetType() override { nobody("GetType"); } ///< Ends the test.
    DWORD __stdcall SetLOD(DWORD) override { nobody("SetLOD"); } ///< Ends the test.
    DWORD __stdcall GetLOD() override { nobody("GetLOD"); } ///< Ends the test.
    DWORD __stdcall GetLevelCount() override { nobody("GetLevelCount"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall SetAutoGenFilterType(D3DTEXTUREFILTERTYPE) override { nobody("SetAutoGenFilterType"); }
    /** Ends the test. */
    D3DTEXTUREFILTERTYPE __stdcall GetAutoGenFilterType() override { nobody("GetAutoGenFilterType"); }
    void __stdcall GenerateMipSubLevels() override { nobody("GenerateMipSubLevels"); } ///< Ends the test.
    HRESULT __stdcall GetLevelDesc(UINT, D3DSURFACE_DESC *) override { nobody("GetLevelDesc"); } ///< Ends the test.
    HRESULT __stdcall AddDirtyRect(CONST RECT*) override { nobody("AddDirtyRect"); } ///< Ends the test.
};
/** Base for a surface. Counts references. All other methods end the test. */
struct NoDirect3DSurface9 : IDirect3DSurface9 {
    ULONG refs = 1;                ///< References. The object deletes itself at 0.
    virtual ~NoDirect3DSurface9() = default; ///< Lets Release() delete the derived object.
    HRESULT __stdcall QueryInterface(REFIID, void**) override { return E_NOINTERFACE; } ///< Never finds one.
    ULONG __stdcall AddRef() override { return ++refs; } ///< Adds a reference.
    /** Gives one back. */
    ULONG __stdcall Release() override { const auto left = --refs; if (!left) delete this; return left; }
    HRESULT __stdcall GetDevice(IDirect3DDevice9**) override { nobody("GetDevice"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall SetPrivateData(REFGUID, CONST void*, DWORD, DWORD) override { nobody("SetPrivateData"); }
    /** Ends the test. */
    HRESULT __stdcall GetPrivateData(REFGUID, void*, DWORD*) override { nobody("GetPrivateData"); }
    HRESULT __stdcall FreePrivateData(REFGUID) override { nobody("FreePrivateData"); } ///< Ends the test.
    DWORD __stdcall SetPriority(DWORD) override { nobody("SetPriority"); } ///< Ends the test.
    DWORD __stdcall GetPriority() override { nobody("GetPriority"); } ///< Ends the test.
    void __stdcall PreLoad() override { nobody("PreLoad"); } ///< Ends the test.
    D3DRESOURCETYPE __stdcall GetType() override { nobody("GetType"); } ///< Ends the test.
    HRESULT __stdcall GetContainer(REFIID, void**) override { nobody("GetContainer"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall LockRect(D3DLOCKED_RECT*, CONST RECT*, DWORD) override { nobody("LockRect"); }
    HRESULT __stdcall UnlockRect() override { nobody("UnlockRect"); } ///< Ends the test.
    HRESULT __stdcall GetDC(HDC *) override { nobody("GetDC"); } ///< Ends the test.
    HRESULT __stdcall ReleaseDC(HDC) override { nobody("ReleaseDC"); } ///< Ends the test.
};
/** Base for saved state. Counts references. All other methods end the test. */
struct NoDirect3DStateBlock9 : IDirect3DStateBlock9 {
    ULONG refs = 1;                ///< References. The object deletes itself at 0.
    virtual ~NoDirect3DStateBlock9() = default; ///< Lets Release() delete the derived object.
    HRESULT __stdcall QueryInterface(REFIID, void**) override { return E_NOINTERFACE; } ///< Never finds one.
    ULONG __stdcall AddRef() override { return ++refs; } ///< Adds a reference.
    /** Gives one back. */
    ULONG __stdcall Release() override { const auto left = --refs; if (!left) delete this; return left; }
    HRESULT __stdcall GetDevice(IDirect3DDevice9**) override { nobody("GetDevice"); } ///< Ends the test.
};
/** Base for a vertex shader. Counts references. All other methods end the test. */
struct NoDirect3DVertexShader9 : IDirect3DVertexShader9 {
    ULONG refs = 1;                ///< References. The object deletes itself at 0.
    virtual ~NoDirect3DVertexShader9() = default; ///< Lets Release() delete the derived object.
    HRESULT __stdcall QueryInterface(REFIID, void**) override { return E_NOINTERFACE; } ///< Never finds one.
    ULONG __stdcall AddRef() override { return ++refs; } ///< Adds a reference.
    /** Gives one back. */
    ULONG __stdcall Release() override { const auto left = --refs; if (!left) delete this; return left; }
    HRESULT __stdcall GetDevice(IDirect3DDevice9**) override { nobody("GetDevice"); } ///< Ends the test.
    HRESULT __stdcall GetFunction(void*, UINT*) override { nobody("GetFunction"); } ///< Ends the test.
};
/** Base for a pixel shader. Counts references. All other methods end the test. */
struct NoDirect3DPixelShader9 : IDirect3DPixelShader9 {
    ULONG refs = 1;                ///< References. The object deletes itself at 0.
    virtual ~NoDirect3DPixelShader9() = default; ///< Lets Release() delete the derived object.
    HRESULT __stdcall QueryInterface(REFIID, void**) override { return E_NOINTERFACE; } ///< Never finds one.
    ULONG __stdcall AddRef() override { return ++refs; } ///< Adds a reference.
    /** Gives one back. */
    ULONG __stdcall Release() override { const auto left = --refs; if (!left) delete this; return left; }
    HRESULT __stdcall GetDevice(IDirect3DDevice9**) override { nobody("GetDevice"); } ///< Ends the test.
    HRESULT __stdcall GetFunction(void*, UINT*) override { nobody("GetFunction"); } ///< Ends the test.
};
/** Base for a vertex layout. Counts references. All other methods end the test. */
struct NoDirect3DVertexDeclaration9 : IDirect3DVertexDeclaration9 {
    ULONG refs = 1;                ///< References. The object deletes itself at 0.
    virtual ~NoDirect3DVertexDeclaration9() = default; ///< Lets Release() delete the derived object.
    HRESULT __stdcall QueryInterface(REFIID, void**) override { return E_NOINTERFACE; } ///< Never finds one.
    ULONG __stdcall AddRef() override { return ++refs; } ///< Adds a reference.
    /** Gives one back. */
    ULONG __stdcall Release() override { const auto left = --refs; if (!left) delete this; return left; }
    HRESULT __stdcall GetDevice(IDirect3DDevice9**) override { nobody("GetDevice"); } ///< Ends the test.
    /** Ends the test. */
    HRESULT __stdcall GetDeclaration(D3DVERTEXELEMENT9*, UINT*) override { nobody("GetDeclaration"); }
};
