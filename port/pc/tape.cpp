/**
 * @file
 * The recorder, see `tape.hpp`.
 */
#include "tape.hpp"
#include "../../decomp/src/avatar.h"
#include "../../decomp/src/draw.h"
#include "display.hpp"
#include "store.hpp"
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;

namespace pc {
namespace {
/** Render states that drawing depends on. */
constexpr D3DRENDERSTATETYPE kStates[]={D3DRS_ZENABLE,D3DRS_FILLMODE,D3DRS_SHADEMODE,D3DRS_ZWRITEENABLE,D3DRS_ALPHATESTENABLE,D3DRS_SRCBLEND,
    D3DRS_DESTBLEND,D3DRS_CULLMODE,D3DRS_ZFUNC,D3DRS_ALPHAREF,D3DRS_ALPHAFUNC,D3DRS_DITHERENABLE,D3DRS_ALPHABLENDENABLE,D3DRS_FOGENABLE,
    D3DRS_SPECULARENABLE,D3DRS_FOGCOLOR,D3DRS_FOGTABLEMODE,D3DRS_FOGSTART,D3DRS_FOGEND,D3DRS_FOGDENSITY,D3DRS_TEXTUREFACTOR,D3DRS_CLIPPING,
    D3DRS_LIGHTING,D3DRS_COLORVERTEX,D3DRS_COLORWRITEENABLE,D3DRS_BLENDOP,D3DRS_SCISSORTESTENABLE,D3DRS_ANTIALIASEDLINEENABLE,
    D3DRS_SEPARATEALPHABLENDENABLE,D3DRS_SRCBLENDALPHA,D3DRS_DESTBLENDALPHA,D3DRS_BLENDOPALPHA,D3DRS_FOGVERTEXMODE,D3DRS_RANGEFOGENABLE,
    D3DRS_BLENDFACTOR,D3DRS_DIFFUSEMATERIALSOURCE};
/** Sampler states that drawing depends on. The first two are the filters, see play(). */
constexpr D3DSAMPLERSTATETYPE kSampling[]={D3DSAMP_MAGFILTER,D3DSAMP_MINFILTER,D3DSAMP_MIPFILTER,D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV,
    D3DSAMP_BORDERCOLOR,D3DSAMP_MIPMAPLODBIAS};
/** Texture stage states that drawing depends on. */
constexpr D3DTEXTURESTAGESTATETYPE kStages[]={D3DTSS_COLOROP,D3DTSS_COLORARG1,D3DTSS_COLORARG2,D3DTSS_ALPHAOP,D3DTSS_ALPHAARG1,D3DTSS_ALPHAARG2,
    D3DTSS_TEXCOORDINDEX,D3DTSS_TEXTURETRANSFORMFLAGS};
constexpr UINT kMovieCorner=28;    ///< Bytes of a corner in the menus' movies, see `anim_draw.cpp`.
constexpr UINT kConstants=96;      ///< Registers of the vertex shaders that are kept. The game uses fewer.
/** Everything outside of a draw call that it depends on. */
struct Look {
    DWORD states[std::size(kStates)]; ///< The render states.
    DWORD sampling[2][std::size(kSampling)]; ///< The sampler states of both textures.
    DWORD stages[2][std::size(kStages)]; ///< The texture stages.
    ComPtr<IDirect3DBaseTexture9> textures[2]; ///< The textures.
    ComPtr<IDirect3DVertexShader9> vertexShader; ///< The vertex shader, or none.
    ComPtr<IDirect3DPixelShader9> pixelShader; ///< The pixel shader, or none.
    ComPtr<IDirect3DVertexDeclaration9> layout; ///< Layout of the corners. Not used when #format is.
    DWORD format=0;                ///< The same as a format code, 0 for none.
    ComPtr<IDirect3DVertexBuffer9> streams[2]; ///< The buffers.
    UINT offsets[2]{},             ///< Where they begin, in bytes.
        strides[2]{},              ///< Bytes of an entry.
        often[2]{1,1};             ///< How often each is used, for copies of a mesh.
    ComPtr<IDirect3DIndexBuffer9> indices; ///< The indices, or none.
    float constants[kConstants][4]; ///< Registers of the vertex shader.
    D3DMATRIX world,               ///< For drawing without a shader: from the thing to the world.
        view,                      ///< To the camera.
        projection;                ///< To the screen.
    D3DVIEWPORT9 viewport;         ///< The part of the target.
    RECT scissor;                  ///< Nothing is drawn outside of it, if that is switched on.
    ComPtr<IDirect3DSurface9> target; ///< The target. None for the screen.
    bool deep=false;               ///< There is a depth buffer.
};
/** Something that has a place: a matrix, or the corners of a shape. */
struct Thing {
    std::uint64_t kind=0;          ///< Things of the same kind can be the same one in two frames.
    std::vector<float> at,         ///< Its numbers in this frame.
        by;                        ///< What they changed by since the last frame. Empty for a new one.
    bool moving=false;             ///< It changed in the last two frames in nearly the same way, so it will go on.
};
/** A call that was noted. */
struct Call {
    enum Kind {CLEAR,DRAW,INDEXED,CORNERS} what=DRAW; ///< Which one: Clear, DrawPrimitive, and so on.
    Look look;                     ///< The state at that time.
    D3DPRIMITIVETYPE type=D3DPT_TRIANGLELIST; ///< Kind of shapes.
    UINT start=0,                  ///< First corner or index.
        shapes=0,                  ///< Number of shapes.
        least=0,                   ///< Lowest corner used.
        corners=0;                 ///< Number of corners.
    INT base=0;                    ///< Added to the indices.
    std::vector<char> data;        ///< #CORNERS: the corners themselves.
    UINT stride=0;                 ///< Bytes of one of them.
    std::vector<char> copies;      ///< The game's list of copies of a mesh, which it writes anew all the time.
    DWORD flags=0,                 ///< #CLEAR: what is cleared.
        color=0;                   ///< The color.
    float z=1;                     ///< The depth.
    std::vector<std::pair<UINT,int>> matrices; ///< Registers that hold a matrix, and its place in Frame::things.
    int space=-1,                  ///< Place of world, view and projection in Frame::things, or -1.
        shape=-1,                  ///< Place of the corners in #data, or -1.
        firstCopy=-1;              ///< Place of the first of the #copies, or -1.
    int axes=0;                    ///< Numbers of a corner that are its place: x, y, and perhaps z.
};
/** A frame that was noted. */
struct Frame {
    std::vector<Call> calls;       ///< The calls in order.
    std::vector<Thing> things;     ///< What has a place in them.
    /** Forgets it. */
    void clear(){calls.clear();things.clear();}
};
Frame writing,                     ///< The frame that is being drawn.
    now,                           ///< The last complete one.
    before;                        ///< The one before it.
bool on=false;                     ///< Calls are noted.
unsigned matrixAt=0;               ///< Register where the last matrix was written, plus 1. 0 for none.
std::vector<UINT> matrixRegisters; ///< Where matrices were written since the last draw call.
ComPtr<IDirect3DSurface9> screen;  ///< The game's own back buffer.
ComPtr<IDirect3DVertexBuffer9> copyRoom; ///< Room for the copies of a mesh, for play().
UINT copyAt=0;                     ///< Where it is free.
constexpr UINT kCopyRoom=1<<20;    ///< Its size in bytes.
TapeReport report{};               ///< See tapeReport().

/** How many corners a call uses. */
UINT cornersOf(D3DPRIMITIVETYPE type,UINT shapes){
    switch(type){
    case D3DPT_POINTLIST:return shapes;
    case D3DPT_LINELIST:return shapes*2;
    case D3DPT_LINESTRIP:return shapes+1;
    case D3DPT_TRIANGLELIST:return shapes*3;
    default:return shapes+2;
    }
}
/** Adds a value to the mark of a kind. */
std::uint64_t mixed(std::uint64_t mark,std::uint64_t value){return (mark^value)*0x100000001b3ull+(mark>>29);}
/** The same for an address. */
std::uint64_t mixed(std::uint64_t mark,const void* p){return mixed(mark,std::uint64_t(reinterpret_cast<uintptr_t>(p)));}
/** The state of the device as it is now. */
void look(IDirect3DDevice9* d,Look& l){
    for(size_t i=0;i<std::size(kStates);++i)d->GetRenderState(kStates[i],&l.states[i]);
    for(DWORD s=0;s<2;++s){
        for(size_t i=0;i<std::size(kSampling);++i)d->GetSamplerState(s,kSampling[i],&l.sampling[s][i]);
        for(size_t i=0;i<std::size(kStages);++i)d->GetTextureStageState(s,kStages[i],&l.stages[s][i]);
        d->GetTexture(s,&l.textures[s]);
        d->GetStreamSource(s,&l.streams[s],&l.offsets[s],&l.strides[s]);
        d->GetStreamSourceFreq(s,&l.often[s]);
    }
    d->GetVertexShader(&l.vertexShader);
    d->GetPixelShader(&l.pixelShader);
    d->GetFVF(&l.format);
    if(!l.format)d->GetVertexDeclaration(&l.layout);
    d->GetIndices(&l.indices);
    if(l.vertexShader)d->GetVertexShaderConstantF(0,l.constants[0],kConstants);
    // Also with a shader: the kind of fog depends on the projection.
    d->GetTransform(D3DTS_WORLD,&l.world);
    d->GetTransform(D3DTS_VIEW,&l.view);
    d->GetTransform(D3DTS_PROJECTION,&l.projection);
}
/** Target, viewport and scissor as they are now. */
void place(IDirect3DDevice9* d,Look& l){
    d->GetViewport(&l.viewport);
    d->GetScissorRect(&l.scissor);
    d->GetRenderTarget(0,&l.target);
    if(!screen)d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&screen);
    if(l.target==screen)l.target.Reset();
    ComPtr<IDirect3DSurface9> depth;
    d->GetDepthStencilSurface(&depth);
    l.deep=depth!=nullptr;
}
/** Adds a thing to the frame that is being written. */
int thing(std::uint64_t kind,const float* from,size_t count){
    writing.things.push_back({kind,{from,from+count},{},false});
    return int(writing.things.size())-1;
}
/**
 * Finds everything in a draw call that has a place.
 * @param c      The call.
 * @param track  A piece of the track. Its number of corners changes all the time and says nothing about which one it is.
 */
void findThings(Call& c,bool track=false){
    const auto& l=c.look;
    std::uint64_t kind=mixed(mixed(mixed(14695981039346656037ull,c.what*16+c.type),l.vertexShader.Get()),l.textures[0].Get());
    kind=mixed(mixed(mixed(kind,track?0:c.shapes),c.stride),l.target.Get());
    if(c.what!=Call::CORNERS)kind=mixed(mixed(mixed(kind,l.streams[0].Get()),l.indices.Get()),c.start);
    if(l.vertexShader)for(UINT r:matrixRegisters){
        if(r+4<=kConstants)c.matrices.push_back({r,thing(mixed(kind,r+1),l.constants[r],16)});
    }else if((l.format&D3DFVF_POSITION_MASK)!=D3DFVF_XYZRHW){
        float all[48];
        memcpy(all,&l.world,64);memcpy(all+16,&l.view,64);memcpy(all+32,&l.projection,64);
        c.space=thing(mixed(kind,100),all,48);
    }
    if(c.what==Call::CORNERS&&!c.data.empty()&&(l.format||c.stride==kMovieCorner)){
        c.axes=(l.format&D3DFVF_POSITION_MASK)==D3DFVF_XYZ?3:2;        // the movies' corners have a layout, x and y
        const size_t many=c.data.size()/c.stride;
        std::vector<float> at(many*c.axes);
        for(size_t i=0;i<many;++i)memcpy(&at[i*c.axes],&c.data[i*c.stride],size_t(c.axes)*4);
        c.shape=thing(mixed(kind,101),at.data(),at.size());
    }
    for(size_t i=0;i*sizeof(ModelInstance)<c.copies.size();++i){
        const int n=thing(mixed(mixed(mixed(0,l.streams[0].Get()),l.indices.Get()),c.type),
                          reinterpret_cast<const float*>(&c.copies[i*sizeof(ModelInstance)]),16);
        if(!i)c.firstCopy=n;
    }
}
/** Copies a part of a buffer that the game writes anew in every frame. */
std::vector<char> copyOf(IDirect3DVertexBuffer9* from,UINT at,UINT size){
    std::vector<char> out;
    void* data=nullptr;
    D3DVERTEXBUFFER_DESC d{};
    if(FAILED(from->GetDesc(&d))||at>=d.Size)return out;
    size=std::min(size,d.Size-at);
    if(FAILED(from->Lock(at,size,&data,D3DLOCK_READONLY)))return out;
    out.assign(static_cast<char*>(data),static_cast<char*>(data)+size);
    from->Unlock();
    return out;
}
/** Whether the game writes a buffer anew all the time: those of the track, and the lists of copies. */
bool changes(IDirect3DVertexBuffer9* b){
    if(!b)return false;
    if(lineRenderer)for(auto* own:lineRenderer->buffers)if(own==b)return true;
    if(modelRenderer)for(auto& batch:modelRenderer->batches)if(batch.instances==b)return true;
    return false;
}
/** Notes a draw call, before it is passed on. */
void note(IDirect3DDevice9* d,Call&& c){
    look(d,c.look);
    place(d,c.look);
    auto& l=c.look;
    if(c.what==Call::DRAW&&changes(l.streams[0].Get())){               // the track: from now on its own corners
        c.stride=l.strides[0];
        c.data=copyOf(l.streams[0].Get(),l.offsets[0]+c.start*c.stride,cornersOf(c.type,c.shapes)*c.stride);
        l.streams[0].Reset();
        c.what=Call::CORNERS;
        c.start=0;
        // It is made anew around the player in each frame, so only its matrix moves.
        const auto kept=std::move(c.data);
        findThings(c,true);
        c.data=kept;
    }else{
        if(c.what!=Call::CORNERS&&changes(l.streams[1].Get())&&(l.often[0]&D3DSTREAMSOURCE_INDEXEDDATA)){
            c.copies=copyOf(l.streams[1].Get(),l.offsets[1],(l.often[0]&0x3fffffff)*l.strides[1]);
            l.streams[1].Reset();
        }
        if(c.what!=Call::CORNERS)c.stride=l.strides[0];
        findThings(c);
    }
    matrixRegisters.clear();
    writing.calls.push_back(std::move(c));
}
/** How far two sets of numbers are apart, by at most 48 of them. The second is moved on by `by`. */
float apart(const std::vector<float>& a,const std::vector<float>& b,const std::vector<float>& by){
    const size_t step=std::max<size_t>(1,a.size()/48);
    float sum=0;
    for(size_t i=0;i<a.size();i+=step)sum+=std::abs(a[i]-b[i]-(by.empty()?0:by[i]));
    return sum;
}
/**
 * Finds each thing of this frame in the one before, and out of that how it moves.
 *
 * Things that look alike are told apart by where they should be now. One only counts as moving when it has done the same
 * for two frames in a row, or nearly. So a new picture, a jump, or a cut of the camera is never drawn half way.
 */
void follow(){
    std::unordered_map<std::uint64_t,std::vector<int>> old;
    for(size_t i=0;i<before.things.size();++i)old[before.things[i].kind].push_back(int(i));
    std::unordered_map<std::uint64_t,int> turn;
    std::vector<bool> taken(before.things.size());
    report={int(now.calls.size()),int(now.things.size()),0};
    for(auto& t:now.things){
        const auto at=old.find(t.kind);
        const int number=turn[t.kind]++;
        if(at==old.end())continue;
        const auto& list=at->second;
        int best=-1;
        float least=0;
        for(int i=std::max(0,number-12);i<std::min(int(list.size()),number+13);++i){
            const auto& other=before.things[size_t(list[size_t(i)])];
            if(taken[size_t(list[size_t(i)])]||other.at.size()!=t.at.size())continue;
            const float d=apart(t.at,other.at,other.by);
            if(best<0||d<least){best=list[size_t(i)];least=d;}
        }
        if(best<0)continue;
        taken[size_t(best)]=true;
        const auto& other=before.things[size_t(best)];
        t.by.resize(t.at.size());
        float way=0,turned=0;
        for(size_t i=0;i<t.at.size();++i){
            t.by[i]=t.at[i]-other.at[i];
            way+=t.by[i]*t.by[i];
            const float change=t.by[i]-(other.by.empty()?0:other.by[i]);
            turned+=change*change;
        }
        static const float most=float(setting("picture.most",25))/100;
        t.moving=!other.by.empty()&&way>0&&turned<=most*most*way;
        report.moving+=t.moving;
    }
}

/** The device that the game draws with: passes everything on and notes what is drawn. */
class Recorder final:public IDirect3DDevice9 {
    ULONG users=1;                 ///< Number of holders.
public:
    IDirect3DDevice9* real;        ///< The device behind it. Owned.
    /** Takes over a device. */
    explicit Recorder(IDirect3DDevice9* d):real(d){}
    /** Virtual, because objects are deleted here only. */
    virtual ~Recorder()=default;
    /** Asks the real device. Only gives this one as itself. */
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
        if(id==__uuidof(IUnknown)||id==__uuidof(IDirect3DDevice9)){*out=this;AddRef();return S_OK;}
        return real->QueryInterface(id,out);
    }
    /** Counts one more holder. */
    ULONG STDMETHODCALLTYPE AddRef()override{return ++users;}
    /** Counts one holder less. The last one frees the real device too. */
    ULONG STDMETHODCALLTYPE Release()override;
    /** Lets go of everything that a reset does not allow, then resets the device. */
    HRESULT STDMETHODCALLTYPE Reset(D3DPRESENT_PARAMETERS* p)override{dropDisplay();return real->Reset(p);}
    /** Notes it and passes it on. */
    HRESULT STDMETHODCALLTYPE Clear(DWORD count,const D3DRECT* rects,DWORD flags,D3DCOLOR color,float z,DWORD stencil)override{
        if(on&&!count){
            Call c;
            c.what=Call::CLEAR;c.flags=flags;c.color=color;c.z=z;
            place(real,c.look);
            writing.calls.push_back(std::move(c));
        }
        return real->Clear(count,rects,flags,color,z,stencil);
    }
    /** Notes it and passes it on. */
    HRESULT STDMETHODCALLTYPE DrawPrimitive(D3DPRIMITIVETYPE type,UINT start,UINT shapes)override{
        if(on&&shapes){Call c;c.what=Call::DRAW;c.type=type;c.start=start;c.shapes=shapes;note(real,std::move(c));}
        return real->DrawPrimitive(type,start,shapes);
    }
    /** Notes it and passes it on. */
    HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(D3DPRIMITIVETYPE type,INT base,UINT least,UINT corners,UINT start,UINT shapes)override{
        if(on&&shapes){
            Call c;
            c.what=Call::INDEXED;c.type=type;c.base=base;c.least=least;c.corners=corners;c.start=start;c.shapes=shapes;
            note(real,std::move(c));
        }
        return real->DrawIndexedPrimitive(type,base,least,corners,start,shapes);
    }
    /** Notes it with its corners and passes it on. */
    HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(D3DPRIMITIVETYPE type,UINT shapes,const void* data,UINT stride)override{
        if(on&&shapes&&data){
            Call c;
            c.what=Call::CORNERS;c.type=type;c.shapes=shapes;c.stride=stride;
            const auto* from=static_cast<const char*>(data);
            c.data.assign(from,from+size_t(cornersOf(type,shapes))*stride);
            note(real,std::move(c));
        }
        return real->DrawPrimitiveUP(type,shapes,data,stride);
    }
    /** Passed on. Nobody uses it, and it is not noted. */
    HRESULT STDMETHODCALLTYPE DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE type,UINT least,UINT corners,UINT shapes,const void* indices,D3DFORMAT format,
                                                     const void* data,UINT stride)override{
        return real->DrawIndexedPrimitiveUP(type,least,corners,shapes,indices,format,data,stride);
    }
    /** Remembers where matrices are, which always come as four registers, and passes it on. */
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantF(UINT first,const float* data,UINT count)override{
        if(on&&count==4&&std::find(matrixRegisters.begin(),matrixRegisters.end(),first)==matrixRegisters.end())matrixRegisters.push_back(first);
        return real->SetVertexShaderConstantF(first,data,count);
    }
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE TestCooperativeLevel()override{return real->TestCooperativeLevel();}
    /** Passed on. */
    UINT STDMETHODCALLTYPE GetAvailableTextureMem()override{return real->GetAvailableTextureMem();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE EvictManagedResources()override{return real->EvictManagedResources();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetDirect3D(IDirect3D9** ppD3D9)override{return real->GetDirect3D(ppD3D9);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetDeviceCaps(D3DCAPS9* pCaps)override{return real->GetDeviceCaps(pCaps);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetDisplayMode(UINT iSwapChain, D3DDISPLAYMODE* pMode)override{return real->GetDisplayMode(iSwapChain,pMode);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS *pParameters)override{return real->GetCreationParameters(pParameters);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetCursorProperties(UINT XHotSpot, UINT YHotSpot, IDirect3DSurface9* pCursorBitmap)override{return real->SetCursorProperties(XHotSpot,YHotSpot,pCursorBitmap);}
    /** Passed on. */
    void STDMETHODCALLTYPE SetCursorPosition(int X, int Y, DWORD Flags)override{real->SetCursorPosition(X,Y,Flags);}
    /** Passed on. */
    BOOL STDMETHODCALLTYPE ShowCursor(BOOL bShow)override{return real->ShowCursor(bShow);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS* pPresentationParameters, IDirect3DSwapChain9** pSwapChain)override{return real->CreateAdditionalSwapChain(pPresentationParameters,pSwapChain);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetSwapChain(UINT iSwapChain, IDirect3DSwapChain9** pSwapChain)override{return real->GetSwapChain(iSwapChain,pSwapChain);}
    /** Passed on. */
    UINT STDMETHODCALLTYPE GetNumberOfSwapChains()override{return real->GetNumberOfSwapChains();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE Present(const RECT* pSourceRect, const RECT* pDestRect, HWND hDestWindowOverride, const RGNDATA* pDirtyRegion)override{return real->Present(pSourceRect,pDestRect,hDestWindowOverride,pDirtyRegion);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT iSwapChain, UINT iBackBuffer, D3DBACKBUFFER_TYPE Type, IDirect3DSurface9** ppBackBuffer)override{return real->GetBackBuffer(iSwapChain,iBackBuffer,Type,ppBackBuffer);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetRasterStatus(UINT iSwapChain, D3DRASTER_STATUS* pRasterStatus)override{return real->GetRasterStatus(iSwapChain,pRasterStatus);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetDialogBoxMode(BOOL bEnableDialogs)override{return real->SetDialogBoxMode(bEnableDialogs);}
    /** Passed on. */
    void STDMETHODCALLTYPE SetGammaRamp(UINT iSwapChain, DWORD Flags, const D3DGAMMARAMP* pRamp)override{real->SetGammaRamp(iSwapChain,Flags,pRamp);}
    /** Passed on. */
    void STDMETHODCALLTYPE GetGammaRamp(UINT iSwapChain, D3DGAMMARAMP* pRamp)override{real->GetGammaRamp(iSwapChain,pRamp);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture9** ppTexture, HANDLE* pSharedHandle)override{return real->CreateTexture(Width,Height,Levels,Usage,Format,Pool,ppTexture,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateVolumeTexture(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DVolumeTexture9** ppVolumeTexture, HANDLE* pSharedHandle)override{return real->CreateVolumeTexture(Width,Height,Depth,Levels,Usage,Format,Pool,ppVolumeTexture,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateCubeTexture(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DCubeTexture9** ppCubeTexture, HANDLE* pSharedHandle)override{return real->CreateCubeTexture(EdgeLength,Levels,Usage,Format,Pool,ppCubeTexture,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, IDirect3DVertexBuffer9** ppVertexBuffer, HANDLE* pSharedHandle)override{return real->CreateVertexBuffer(Length,Usage,FVF,Pool,ppVertexBuffer,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer9** ppIndexBuffer, HANDLE* pSharedHandle)override{return real->CreateIndexBuffer(Length,Usage,Format,Pool,ppIndexBuffer,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateRenderTarget(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, BOOL Lockable, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle)override{return real->CreateRenderTarget(Width,Height,Format,MultiSample,MultisampleQuality,Lockable,ppSurface,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateDepthStencilSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, BOOL Discard, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle)override{return real->CreateDepthStencilSurface(Width,Height,Format,MultiSample,MultisampleQuality,Discard,ppSurface,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE UpdateSurface(IDirect3DSurface9* pSourceSurface, const RECT* pSourceRect, IDirect3DSurface9* pDestinationSurface, const POINT* pDestPoint)override{return real->UpdateSurface(pSourceSurface,pSourceRect,pDestinationSurface,pDestPoint);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE UpdateTexture(IDirect3DBaseTexture9* pSourceTexture, IDirect3DBaseTexture9* pDestinationTexture)override{return real->UpdateTexture(pSourceTexture,pDestinationTexture);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetRenderTargetData(IDirect3DSurface9* pRenderTarget, IDirect3DSurface9* pDestSurface)override{return real->GetRenderTargetData(pRenderTarget,pDestSurface);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetFrontBufferData(UINT iSwapChain, IDirect3DSurface9* pDestSurface)override{return real->GetFrontBufferData(iSwapChain,pDestSurface);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE StretchRect(IDirect3DSurface9* pSourceSurface, const RECT* pSourceRect, IDirect3DSurface9* pDestSurface, const RECT* pDestRect, D3DTEXTUREFILTERTYPE Filter)override{return real->StretchRect(pSourceSurface,pSourceRect,pDestSurface,pDestRect,Filter);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE ColorFill(IDirect3DSurface9* pSurface, const RECT* pRect, D3DCOLOR color)override{return real->ColorFill(pSurface,pRect,color);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateOffscreenPlainSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DPOOL Pool, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle)override{return real->CreateOffscreenPlainSurface(Width,Height,Format,Pool,ppSurface,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9* pRenderTarget)override{return real->SetRenderTarget(RenderTargetIndex,pRenderTarget);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9** ppRenderTarget)override{return real->GetRenderTarget(RenderTargetIndex,ppRenderTarget);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetDepthStencilSurface(IDirect3DSurface9* pNewZStencil)override{return real->SetDepthStencilSurface(pNewZStencil);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetDepthStencilSurface(IDirect3DSurface9** ppZStencilSurface)override{return real->GetDepthStencilSurface(ppZStencilSurface);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE BeginScene()override{return real->BeginScene();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE EndScene()override{return real->EndScene();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetTransform(D3DTRANSFORMSTATETYPE State, const D3DMATRIX* pMatrix)override{return real->SetTransform(State,pMatrix);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetTransform(D3DTRANSFORMSTATETYPE State, D3DMATRIX* pMatrix)override{return real->GetTransform(State,pMatrix);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE MultiplyTransform(D3DTRANSFORMSTATETYPE a0, const D3DMATRIX* a1)override{return real->MultiplyTransform(a0,a1);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetViewport(const D3DVIEWPORT9* pViewport)override{return real->SetViewport(pViewport);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetViewport(D3DVIEWPORT9* pViewport)override{return real->GetViewport(pViewport);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetMaterial(const D3DMATERIAL9* pMaterial)override{return real->SetMaterial(pMaterial);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetMaterial(D3DMATERIAL9* pMaterial)override{return real->GetMaterial(pMaterial);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetLight(DWORD Index, const D3DLIGHT9* a1)override{return real->SetLight(Index,a1);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetLight(DWORD Index, D3DLIGHT9* a1)override{return real->GetLight(Index,a1);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE LightEnable(DWORD Index, BOOL Enable)override{return real->LightEnable(Index,Enable);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetLightEnable(DWORD Index, BOOL* pEnable)override{return real->GetLightEnable(Index,pEnable);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetClipPlane(DWORD Index, const float* pPlane)override{return real->SetClipPlane(Index,pPlane);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetClipPlane(DWORD Index, float* pPlane)override{return real->GetClipPlane(Index,pPlane);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetRenderState(D3DRENDERSTATETYPE State, DWORD Value)override{return real->SetRenderState(State,Value);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetRenderState(D3DRENDERSTATETYPE State, DWORD* pValue)override{return real->GetRenderState(State,pValue);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateStateBlock(D3DSTATEBLOCKTYPE Type, IDirect3DStateBlock9** ppSB)override{return real->CreateStateBlock(Type,ppSB);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE BeginStateBlock()override{return real->BeginStateBlock();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE EndStateBlock(IDirect3DStateBlock9** ppSB)override{return real->EndStateBlock(ppSB);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetClipStatus(const D3DCLIPSTATUS9* pClipStatus)override{return real->SetClipStatus(pClipStatus);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetClipStatus(D3DCLIPSTATUS9* pClipStatus)override{return real->GetClipStatus(pClipStatus);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetTexture(DWORD Stage, IDirect3DBaseTexture9** ppTexture)override{return real->GetTexture(Stage,ppTexture);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetTexture(DWORD Stage, IDirect3DBaseTexture9* pTexture)override{return real->SetTexture(Stage,pTexture);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD* pValue)override{return real->GetTextureStageState(Stage,Type,pValue);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value)override{return real->SetTextureStageState(Stage,Type,Value);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD* pValue)override{return real->GetSamplerState(Sampler,Type,pValue);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value)override{return real->SetSamplerState(Sampler,Type,Value);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE ValidateDevice(DWORD* pNumPasses)override{return real->ValidateDevice(pNumPasses);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetPaletteEntries(UINT PaletteNumber, const PALETTEENTRY* pEntries)override{return real->SetPaletteEntries(PaletteNumber,pEntries);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetPaletteEntries(UINT PaletteNumber, PALETTEENTRY* pEntries)override{return real->GetPaletteEntries(PaletteNumber,pEntries);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetCurrentTexturePalette(UINT PaletteNumber)override{return real->SetCurrentTexturePalette(PaletteNumber);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetCurrentTexturePalette(UINT *PaletteNumber)override{return real->GetCurrentTexturePalette(PaletteNumber);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetScissorRect(const RECT* pRect)override{return real->SetScissorRect(pRect);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetScissorRect(RECT* pRect)override{return real->GetScissorRect(pRect);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetSoftwareVertexProcessing(BOOL bSoftware)override{return real->SetSoftwareVertexProcessing(bSoftware);}
    /** Passed on. */
    BOOL STDMETHODCALLTYPE GetSoftwareVertexProcessing()override{return real->GetSoftwareVertexProcessing();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetNPatchMode(float nSegments)override{return real->SetNPatchMode(nSegments);}
    /** Passed on. */
    float STDMETHODCALLTYPE GetNPatchMode()override{return real->GetNPatchMode();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE ProcessVertices(UINT SrcStartIndex, UINT DestIndex, UINT VertexCount, IDirect3DVertexBuffer9* pDestBuffer, IDirect3DVertexDeclaration9* pVertexDecl, DWORD Flags)override{return real->ProcessVertices(SrcStartIndex,DestIndex,VertexCount,pDestBuffer,pVertexDecl,Flags);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateVertexDeclaration(const D3DVERTEXELEMENT9* pVertexElements, IDirect3DVertexDeclaration9** ppDecl)override{return real->CreateVertexDeclaration(pVertexElements,ppDecl);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetVertexDeclaration(IDirect3DVertexDeclaration9* pDecl)override{return real->SetVertexDeclaration(pDecl);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetVertexDeclaration(IDirect3DVertexDeclaration9** ppDecl)override{return real->GetVertexDeclaration(ppDecl);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetFVF(DWORD FVF)override{return real->SetFVF(FVF);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetFVF(DWORD* pFVF)override{return real->GetFVF(pFVF);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateVertexShader(const DWORD* pFunction, IDirect3DVertexShader9** ppShader)override{return real->CreateVertexShader(pFunction,ppShader);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetVertexShader(IDirect3DVertexShader9* pShader)override{return real->SetVertexShader(pShader);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetVertexShader(IDirect3DVertexShader9** ppShader)override{return real->GetVertexShader(ppShader);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetVertexShaderConstantF(UINT StartRegister, float* pConstantData, UINT Vector4fCount)override{return real->GetVertexShaderConstantF(StartRegister,pConstantData,Vector4fCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantI(UINT StartRegister, const int* pConstantData, UINT Vector4iCount)override{return real->SetVertexShaderConstantI(StartRegister,pConstantData,Vector4iCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetVertexShaderConstantI(UINT StartRegister, int* pConstantData, UINT Vector4iCount)override{return real->GetVertexShaderConstantI(StartRegister,pConstantData,Vector4iCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantB(UINT StartRegister, const BOOL* pConstantData, UINT BoolCount)override{return real->SetVertexShaderConstantB(StartRegister,pConstantData,BoolCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetVertexShaderConstantB(UINT StartRegister, BOOL* pConstantData, UINT BoolCount)override{return real->GetVertexShaderConstantB(StartRegister,pConstantData,BoolCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9* pStreamData, UINT OffsetInBytes, UINT Stride)override{return real->SetStreamSource(StreamNumber,pStreamData,OffsetInBytes,Stride);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9** ppStreamData, UINT* pOffsetInBytes, UINT* pStride)override{return real->GetStreamSource(StreamNumber,ppStreamData,pOffsetInBytes,pStride);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetStreamSourceFreq(UINT StreamNumber, UINT Setting)override{return real->SetStreamSourceFreq(StreamNumber,Setting);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetStreamSourceFreq(UINT StreamNumber, UINT* pSetting)override{return real->GetStreamSourceFreq(StreamNumber,pSetting);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetIndices(IDirect3DIndexBuffer9* pIndexData)override{return real->SetIndices(pIndexData);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetIndices(IDirect3DIndexBuffer9** ppIndexData)override{return real->GetIndices(ppIndexData);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreatePixelShader(const DWORD* pFunction, IDirect3DPixelShader9** ppShader)override{return real->CreatePixelShader(pFunction,ppShader);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetPixelShader(IDirect3DPixelShader9* pShader)override{return real->SetPixelShader(pShader);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetPixelShader(IDirect3DPixelShader9** ppShader)override{return real->GetPixelShader(ppShader);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantF(UINT StartRegister, const float* pConstantData, UINT Vector4fCount)override{return real->SetPixelShaderConstantF(StartRegister,pConstantData,Vector4fCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetPixelShaderConstantF(UINT StartRegister, float* pConstantData, UINT Vector4fCount)override{return real->GetPixelShaderConstantF(StartRegister,pConstantData,Vector4fCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantI(UINT StartRegister, const int* pConstantData, UINT Vector4iCount)override{return real->SetPixelShaderConstantI(StartRegister,pConstantData,Vector4iCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetPixelShaderConstantI(UINT StartRegister, int* pConstantData, UINT Vector4iCount)override{return real->GetPixelShaderConstantI(StartRegister,pConstantData,Vector4iCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantB(UINT StartRegister, const BOOL* pConstantData, UINT BoolCount)override{return real->SetPixelShaderConstantB(StartRegister,pConstantData,BoolCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetPixelShaderConstantB(UINT StartRegister, BOOL* pConstantData, UINT BoolCount)override{return real->GetPixelShaderConstantB(StartRegister,pConstantData,BoolCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE DrawRectPatch(UINT Handle, const float* pNumSegs, const D3DRECTPATCH_INFO* pRectPatchInfo)override{return real->DrawRectPatch(Handle,pNumSegs,pRectPatchInfo);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE DrawTriPatch(UINT Handle, const float* pNumSegs, const D3DTRIPATCH_INFO* pTriPatchInfo)override{return real->DrawTriPatch(Handle,pNumSegs,pTriPatchInfo);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE DeletePatch(UINT Handle)override{return real->DeletePatch(Handle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateQuery(D3DQUERYTYPE Type, IDirect3DQuery9** ppQuery)override{return real->CreateQuery(Type,ppQuery);}
};
Recorder* recorder=nullptr;        ///< The one recorder, or NULL.
ULONG STDMETHODCALLTYPE Recorder::Release(){
    const auto left=--users;
    if(!left){
        dropDisplay();
        real->Release();
        recorder=nullptr;
        delete this;
    }
    return left;
}

/** Sets a state for play(), if it is not set already. */
class Player {
    IDirect3DDevice9* d;           ///< The device.
    Look has;                      ///< What is set.
    bool first=true;               ///< Nothing is set yet.
public:
    /** Begins to play on a device. */
    explicit Player(IDirect3DDevice9* device):d(device){}
    /**
     * Sets everything that a call depends on, apart from the target and its parts.
     * @param l       The state.
     * @param larger  It is drawn larger than the game does.
     * @param art     It is art of the menus, which the game draws pixel by pixel. Larger, it has to be smoothed. The
     *                song's little figures are blocky on purpose and stay so.
     */
    void set(const Look& l,bool larger,bool art){
        for(size_t i=0;i<std::size(kStates);++i){
            const DWORD v=larger&&kStates[i]==D3DRS_ANTIALIASEDLINEENABLE?FALSE:l.states[i];
            if(first||has.states[i]!=v)d->SetRenderState(kStates[i],has.states[i]=v);
        }
        for(DWORD s=0;s<2;++s){
            for(size_t i=0;i<std::size(kSampling);++i){
                const DWORD v=larger&&art&&i<2&&l.sampling[s][i]==D3DTEXF_POINT?DWORD(D3DTEXF_LINEAR):l.sampling[s][i];
                if(first||has.sampling[s][i]!=v)d->SetSamplerState(s,kSampling[i],has.sampling[s][i]=v);
            }
            for(size_t i=0;i<std::size(kStages);++i)
                if(first||has.stages[s][i]!=l.stages[s][i])d->SetTextureStageState(s,kStages[i],has.stages[s][i]=l.stages[s][i]);
            if(first||has.textures[s]!=l.textures[s]){d->SetTexture(s,l.textures[s].Get());has.textures[s]=l.textures[s];}
        }
        if(first||has.vertexShader!=l.vertexShader){d->SetVertexShader(l.vertexShader.Get());has.vertexShader=l.vertexShader;}
        if(first||has.pixelShader!=l.pixelShader){d->SetPixelShader(l.pixelShader.Get());has.pixelShader=l.pixelShader;}
        if(first||has.format!=l.format||(!l.format&&has.layout!=l.layout)){
            if(l.format)d->SetFVF(l.format);else d->SetVertexDeclaration(l.layout.Get());
            has.format=l.format;has.layout=l.layout;
        }
        first=false;
    }
};
/** Moves numbers on, if their thing is moving. */
void moveOn(float* numbers,int which,size_t from,size_t count,float part){
    if(which<0||part==0)return;
    const auto& t=now.things[size_t(which)];
    if(t.moving)for(size_t i=0;i<count;++i)numbers[i]+=t.by[from+i]*part;
}
}

IDirect3DDevice9* recordOn(IDirect3DDevice9* real){return recorder=new Recorder(real);}
IDirect3DDevice9* realDevice(){return recorder?recorder->real:nullptr;}
void record(bool yes){
    if(on==yes)return;
    on=yes;
    dropTape();
}
void endTape(){
    if(!on)return;
    std::swap(before,now);
    std::swap(now,writing);
    writing.clear();
    matrixRegisters.clear();
    follow();
}
void dropTape(){
    writing.clear();now.clear();before.clear();
    matrixRegisters.clear();
    screen.Reset();
    copyRoom.Reset();
}
bool hasTape(){return on&&!now.calls.empty();}
TapeReport tapeReport(){return report;}

bool play(IDirect3DSurface9* to,IDirect3DSurface9* depth,int scale,float part){
    auto* d=realDevice();
    if(!d)return false;
    bool good=true;
    const auto check=[&](HRESULT h){good=good&&SUCCEEDED(h);};
    Player player(d);
    IDirect3DSurface9* at=nullptr;     // the target now
    DWORD mark=0;                      // for lines, see below
    std::vector<char> data;
    for(auto& c:now.calls){
        const auto& l=c.look;
        const bool own=l.target!=nullptr;                              // the game draws into a picture of its own
        auto* wanted=own?l.target.Get():to;
        if(wanted!=at){
            d->SetTexture(0,nullptr);d->SetTexture(1,nullptr);         // it may be the next target
            player=Player(d);
            check(d->SetRenderTarget(0,wanted));
            check(d->SetDepthStencilSurface(own||!l.deep?nullptr:depth));
            at=wanted;
        }
        const DWORD k=own?1:DWORD(scale);
        D3DVIEWPORT9 view{l.viewport.X*k,l.viewport.Y*k,l.viewport.Width*k,l.viewport.Height*k,l.viewport.MinZ,l.viewport.MaxZ};
        check(d->SetViewport(&view));
        if(c.what==Call::CLEAR){
            d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
            player=Player(d);
            if(!own&&k>1&&!l.viewport.X&&!l.viewport.Y){               // the edge too
                view.Width+=k;view.Height+=k;
                check(d->SetViewport(&view));
            }
            check(d->Clear(0,nullptr,own||!l.deep?c.flags&D3DCLEAR_TARGET:c.flags|D3DCLEAR_STENCIL,c.color,c.z,0));
            if(!own&&l.deep)mark=0;
            continue;
        }
        const RECT cut{l.scissor.left*LONG(k),l.scissor.top*LONG(k),l.scissor.right*LONG(k),l.scissor.bottom*LONG(k)};
        d->SetScissorRect(&cut);
        player.set(l,scale>1,c.what==Call::CORNERS&&c.stride==kMovieCorner&&!l.format);
        if(l.vertexShader){
            float constants[kConstants][4];
            memcpy(constants,l.constants,sizeof constants);
            for(auto [r,n]:c.matrices)moveOn(constants[r],n,0,16,part);
            check(d->SetVertexShaderConstantF(0,constants[0],kConstants));
        }
        D3DMATRIX space[3]={l.world,l.view,l.projection};
        for(size_t i=0;i<3;++i)moveOn(&space[i]._11,c.space,i*16,16,part);
        d->SetTransform(D3DTS_WORLD,&space[0]);d->SetTransform(D3DTS_VIEW,&space[1]);d->SetTransform(D3DTS_PROJECTION,&space[2]);
        const bool flat=(l.format&D3DFVF_POSITION_MASK)==D3DFVF_XYZRHW; // corners in pixels of the screen
        if(c.what==Call::CORNERS){
            data=c.data;
            if(c.shape>=0||(flat&&k>1))for(size_t i=0;i*c.stride<data.size();++i){
                float place[3];
                memcpy(place,&data[i*c.stride],12);
                if(c.shape>=0)moveOn(place,c.shape,i*size_t(c.axes),size_t(c.axes),part);
                if(flat){place[0]*=float(k);place[1]*=float(k);}
                memcpy(&data[i*c.stride],place,12);
            }
        }else{
            check(d->SetStreamSource(0,l.streams[0].Get(),l.offsets[0],l.strides[0]));
            check(d->SetIndices(l.indices.Get()));
            if(!c.copies.empty()){
                data=c.copies;
                for(size_t i=0;i*sizeof(ModelInstance)<data.size();++i)
                    moveOn(reinterpret_cast<float*>(&data[i*sizeof(ModelInstance)]),c.firstCopy+int(i),0,16,part);
                if(!copyRoom&&FAILED(d->CreateVertexBuffer(kCopyRoom,D3DUSAGE_DYNAMIC|D3DUSAGE_WRITEONLY,0,D3DPOOL_DEFAULT,&copyRoom,nullptr)))return false;
                if(data.size()>kCopyRoom)continue;
                void* room=nullptr;
                const bool fresh=copyAt+data.size()>kCopyRoom;
                if(fresh)copyAt=0;
                if(FAILED(copyRoom->Lock(copyAt,UINT(data.size()),&room,fresh?D3DLOCK_DISCARD:D3DLOCK_NOOVERWRITE)))return false;
                memcpy(room,data.data(),data.size());
                copyRoom->Unlock();
                check(d->SetStreamSource(1,copyRoom.Get(),copyAt,l.strides[1]));
                copyAt+=UINT(data.size());
            }else check(d->SetStreamSource(1,l.streams[1].Get(),l.offsets[1],l.strides[1]));
            d->SetStreamSourceFreq(0,l.often[0]);d->SetStreamSourceFreq(1,l.often[1]);
        }
        const auto draw=[&]{
            if(c.what==Call::CORNERS)check(d->DrawPrimitiveUP(c.type,c.shapes,data.data(),c.stride));
            else if(c.what==Call::DRAW)check(d->DrawPrimitive(c.type,c.start,c.shapes));
            else check(d->DrawIndexedPrimitive(c.type,c.base,c.least,c.corners,c.start,c.shapes));
        };
        // A line is always one pixel thick. To be as thick as before it is drawn at each of the smaller pixels. The
        // stencil lets every pixel of a call count once, or see-through lines would become more solid.
        if(k>1&&(c.type==D3DPT_LINELIST||c.type==D3DPT_LINESTRIP)){
            const bool marks=l.deep;
            if(marks){
                if(++mark>255){d->Clear(0,nullptr,D3DCLEAR_STENCIL,0,1,0);mark=1;}
                d->SetRenderState(D3DRS_STENCILENABLE,TRUE);
                d->SetRenderState(D3DRS_STENCILFUNC,D3DCMP_NOTEQUAL);
                d->SetRenderState(D3DRS_STENCILREF,mark);
                d->SetRenderState(D3DRS_STENCILMASK,~0u);
                d->SetRenderState(D3DRS_STENCILWRITEMASK,~0u);
                d->SetRenderState(D3DRS_STENCILPASS,D3DSTENCILOP_REPLACE);
                d->SetRenderState(D3DRS_STENCILFAIL,D3DSTENCILOP_KEEP);
                d->SetRenderState(D3DRS_STENCILZFAIL,D3DSTENCILOP_KEEP);
            }
            for(DWORD y=0;y<k;++y)for(DWORD x=0;x<k;++x){
                if(!flat){
                    D3DVIEWPORT9 shifted=view;
                    shifted.X+=x;shifted.Y+=y;
                    d->SetViewport(&shifted);
                }else if(x||y)for(size_t i=0;i*c.stride<data.size();++i){
                    float place[2];
                    memcpy(place,&data[i*c.stride],8);
                    place[0]+=x?1.f:-float(k-1);
                    if(!x)place[1]+=1;
                    memcpy(&data[i*c.stride],place,8);
                }
                draw();
            }
            if(marks)d->SetRenderState(D3DRS_STENCILENABLE,FALSE);
        }else draw();
        if(c.what!=Call::CORNERS){d->SetStreamSourceFreq(0,1);d->SetStreamSourceFreq(1,1);}
    }
    d->SetTexture(0,nullptr);d->SetTexture(1,nullptr);
    d->SetStreamSource(1,nullptr,0,0);
    return good;
}
}
