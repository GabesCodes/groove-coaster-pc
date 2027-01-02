/**
 * @file
 * The window and Direct3D 9, and what the game's drawing needs of the engine and of the D3DX library.
 *
 * The original draws 720x1280 pixels, so that is the size of the picture. `Present()` fits it into the window.
 */
/** Keeps `min` and `max` of `windows.h` away. GDI+ gets the ones of the standard library. */
#define NOMINMAX
#include <float.h>
#include "flow.hpp"
#include <objidl.h>
namespace Gdiplus {using std::min;using std::max;}
#include <gdiplus.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <array>
#include <bit>
#include <cstring>
#include <stdexcept>
#include "../library.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/loaders.h"
#include "../../decomp/src/avatar.h"
#include "../../decomp/src/signs.h"
#include "../../decomp/src/common3d.h"
#ifdef PC_EDITION
#include "../pc/copy.hpp"
#include "../pc/display.hpp"
#include "../pc/flip.hpp"
#endif
using Microsoft::WRL::ComPtr;
using library::Block;
extern RingRenderer* ringRenderer;

namespace {
/** The same as flow::device, under the name that `pictures.hpp` expects. */
IDirect3DDevice9* gpu=nullptr;
#include "../pictures.hpp"
constexpr int kWidth=720,          ///< Width of the picture, in pixels.
    kHeight=1280;                  ///< Its height.
bool renderers=false;              ///< The game's renderers exist, see flow::createRenderers().
ComPtr<IDirect3D9> d3d;            ///< Direct3D itself. Empty while there is no device.
D3DPRESENT_PARAMETERS present{};   ///< How the device was made. Used again to reset it.
ULONG_PTR gdiplus=0;               ///< Mark of the running GDI+, 0 for none.
bool lost=false,                   ///< The device is lost, for example because the computer was locked.
    full=false;                    ///< The window covers the whole screen.
WINDOWPLACEMENT placement{sizeof placement}; ///< Where the window was before it covered the screen.

/** The picture's place in the window: as large as fits, in the middle. */
RECT fitted(){
    RECT area{};
    GetClientRect(flow::window,&area);
    const int w=std::max<int>(area.right,1),h=std::max<int>(area.bottom,1);
    const int width=std::min(w,h*kWidth/kHeight),height=std::min(h,w*kHeight/kWidth);
    return {(w-width)/2,(h-height)/2,(w-width)/2+width,(h-height)/2+height};
}
/** Changes between window and full screen. Full screen is a window without a frame that covers the monitor it is on. */
void toggleFull(){
    const DWORD style=GetWindowLong(flow::window,GWL_STYLE);
    full=!full;
    if(full){
        MONITORINFO m{sizeof m};
        GetWindowPlacement(flow::window,&placement);
        GetMonitorInfo(MonitorFromWindow(flow::window,MONITOR_DEFAULTTONEAREST),&m);
        SetWindowLong(flow::window,GWL_STYLE,style&~WS_OVERLAPPEDWINDOW);
        SetWindowPos(flow::window,HWND_TOP,m.rcMonitor.left,m.rcMonitor.top,m.rcMonitor.right-m.rcMonitor.left,
                     m.rcMonitor.bottom-m.rcMonitor.top,SWP_NOOWNERZORDER|SWP_FRAMECHANGED);
    }else{
        SetWindowLong(flow::window,GWL_STYLE,style|WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(flow::window,&placement);
        SetWindowPos(flow::window,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOOWNERZORDER|SWP_FRAMECHANGED);
    }
}
/**
 * The window's messages: Escape ends the game, F11 and Alt+Enter change to full screen and back. Also paints the bars
 * beside the picture.
 * @param h  The window.
 * @param m  The message.
 * @param w  Its first value.
 * @param l  Its second value.
 * @return What Windows expects for the message.
 */
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_DESTROY:PostQuitMessage(0);return 0;
    case WM_KEYDOWN:
        if(w==VK_ESCAPE){DestroyWindow(h);return 0;}
        if(w==VK_F11){toggleFull();return 0;}
        break;
    case WM_SYSKEYDOWN:
        if(w==VK_RETURN){toggleFull();return 0;}
        break;
    case WM_SYSCOMMAND:
        if((w&0xfff0)==SC_KEYMENU)return 0;                            // Alt is a game key
        break;
    case WM_PAINT:{                // the bars beside the picture
        PAINTSTRUCT p;
        HDC dc=BeginPaint(h,&p);
        const RECT f=fitted();
        ExcludeClipRect(dc,f.left,f.top,f.right,f.bottom);
        FillRect(dc,&p.rcPaint,HBRUSH(GetStockObject(BLACK_BRUSH)));
        EndPaint(h,&p);
        return 0;
    }
    case WM_ERASEBKGND:return 1;
    case WM_SIZE:InvalidateRect(h,nullptr,FALSE);break;
    }
    return DefWindowProcW(h,m,w,l);
}
/**
 * Brings an image to another size.
 * @param in       The image.
 * @param w        New width in pixels.
 * @param h        New height in pixels.
 * @param stretch  True stretches the image smoothly. False keeps its size: it stays in the upper left corner, and the
 *                 rest is transparent.
 * @return The new image.
 */
Image widened(const Image& in,unsigned w,unsigned h,bool stretch){
    if(w==in.width&&h==in.height)return in;
    Image out;out.width=w;out.height=h;out.pixels.assign(size_t(w)*h,0);
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        if(!stretch){if(x<in.width&&y<in.height)out.pixels[size_t(y)*w+x]=in.pixels[size_t(y)*in.width+x];continue;}
        const float fx=std::max(0.f,(x+.5f)*in.width/w-.5f),fy=std::max(0.f,(y+.5f)*in.height/h-.5f);
        const unsigned x0=unsigned(fx),y0=unsigned(fy),x1=std::min(x0+1,in.width-1),y1=std::min(y0+1,in.height-1);
        const float px=fx-x0,py=fy-y0;
        const std::uint32_t c[4]={in.pixels[size_t(y0)*in.width+x0],in.pixels[size_t(y0)*in.width+x1],
                                  in.pixels[size_t(y1)*in.width+x0],in.pixels[size_t(y1)*in.width+x1]};
        std::uint32_t mixed=0;
        for(int s=0;s<32;s+=8){
            const float v=((c[0]>>s&255)*(1-px)+(c[1]>>s&255)*px)*(1-py)+((c[2]>>s&255)*(1-px)+(c[3]>>s&255)*px)*py;
            mixed|=std::uint32_t(v+.5f)<<s;
        }
        out.pixels[size_t(y)*w+x]=mixed;
    }
    return out;
}
/**
 * Makes a texture from an image file in memory, as D3DX does: sizes are rounded up to a power of two and the image is
 * stretched, unless told not to filter.
 * @param data     The file, a `.dds` without compression or anything that GDI+ reads, such as `.png`.
 * @param size     Its size in bytes.
 * @param stretch  True stretches it and makes all smaller levels too. False leaves the added part transparent.
 * @param[out] out  The texture. A transparent one of 1x1 pixels if the file cannot be read, because the original goes
 *                  on with the pointer unchecked.
 * @return `D3D_OK`, or `D3DERR_INVALIDCALL` if the file cannot be read.
 */
HRESULT pictureFrom(const void* data,UINT size,bool stretch,IDirect3DTexture9** out){
    *out=nullptr;
    try{
        auto* bytes=static_cast<const std::uint8_t*>(data);
        Image image;
        auto le=[&](size_t at){std::uint32_t v;memcpy(&v,bytes+at,4);return v;};
        if(size>128&&!memcmp(bytes,"DDS ",4)&&le(88)==32&&le(92)==0xff){                // red first
            image.height=le(12);image.width=le(16);
            if(!image.width||!image.height||image.width>4096||image.height>4096||size<128+size_t(image.width)*image.height*4)
                throw std::runtime_error("Unsupported DDS image");
            image.pixels.resize(size_t(image.width)*image.height);
            memcpy(image.pixels.data(),bytes+128,image.pixels.size()*4);
            for(auto& p:image.pixels)p=(p&0xff00ff00)|(p>>16&255)|((p&255)<<16);
        }else image=decode(Block(bytes,size));
        *out=upload(widened(image,std::bit_ceil(image.width),std::bit_ceil(image.height),stretch),stretch).Detach();
        return D3D_OK;
    }catch(const std::exception& e){
        flow::note("Picture of %u bytes: %s",size,e.what());
        // The original goes on with the pointer unchecked, so give it something.
        gpu->CreateTexture(1,1,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,out,nullptr);
        return D3DERR_INVALIDCALL;
    }
}

// ---- the engine's sets of render states. The numbers are those of common3d.h.
/**
 * Sets a render state by the engine's number.
 * @param state  Number as in `common3d.h` of the game, `GWRS_ZENABLE` and so on. 1 is the depth comparison. Others do
 *               nothing.
 * @param a      First value. Comparisons, blend factors, blend operations and culling count from 0, Direct3D's from 1.
 * @param b      Second value: the reference for the alpha test, or the factor for what is there already. Not used by
 *               others.
 */
void setState(int state,int a,int b){
    static constexpr DWORD factors[]={1,2,3,4,5,6,7,8,9,10,11,14,15};
    auto rs=[](D3DRENDERSTATETYPE s,DWORD v){gpu->SetRenderState(s,v);};
    switch(state){
    case GWRS_ZENABLE:rs(D3DRS_ZENABLE,a);break;
    case 1:rs(D3DRS_ZFUNC,a+1);break;
    case GWRS_ALPHATEST:rs(D3DRS_ALPHATESTENABLE,a);break;
    case GWRS_ALPHAFUNC:rs(D3DRS_ALPHAFUNC,a+1);rs(D3DRS_ALPHAREF,b);break;
    case GWRS_BLENDENABLE:rs(D3DRS_ALPHABLENDENABLE,a);break;
    case GWRS_BLENDOP:rs(D3DRS_BLENDOP,a+1);break;
    case GWRS_BLEND:rs(D3DRS_SRCBLEND,factors[a]);rs(D3DRS_DESTBLEND,factors[b]);break;
    case GWRS_CULL:rs(D3DRS_CULLMODE,a+1);break;
    case GWRS_ZWRITE:rs(D3DRS_ZWRITEENABLE,a);break;
    }
}
/** Render states that a States set remembers and puts back. */
constexpr D3DRENDERSTATETYPE touched[]={D3DRS_ZENABLE,D3DRS_ZFUNC,D3DRS_ALPHATESTENABLE,D3DRS_ALPHAFUNC,D3DRS_ALPHAREF,
    D3DRS_ALPHABLENDENABLE,D3DRS_BLENDOP,D3DRS_SRCBLEND,D3DRS_DESTBLEND,D3DRS_CULLMODE,D3DRS_ZWRITEENABLE};
/** The engine's set of render states, for `CreateRenderStateSet()`. */
class States final:public gw::IGWRenderStateSet {
    /** A state to be set. */
    struct One {
        int state,                 ///< The engine's number.
            a,                     ///< First value, see setState().
            b;                     ///< Second value.
    };
    std::vector<One> list;         ///< What Apply() sets, in this order.
    DWORD before[std::size(touched)]{}; ///< What the device had before Apply(), in the order of #touched.
public:
    /** Deletes the set. */
    void Release()override{delete this;}
    /**
     * Adds a state.
     * @param s  The engine's number of the state.
     * @param a  First value, see setState().
     * @param b  Second value.
     * @return Always 1.
     */
    int Add(int s,int a,int b,int)override{list.push_back({s,a,b});return 1;}
    /**
     * Adds a state with two values.
     * @param s  The engine's number of the state.
     * @param a  First value.
     * @param b  Second value.
     * @return Always 1.
     */
    int Add2(int s,int a,int b)override{return Add(s,a,b,0);}
    /**
     * Adds a state with one value.
     * @param s  The engine's number of the state.
     * @param a  The value.
     * @return Always 1.
     */
    int Add1(int s,int a)override{return Add(s,a,0,0);}
    /** Remembers the device's states and sets the added ones. */
    void Apply()override{
        for(size_t i=0;i<std::size(touched);++i)gpu->GetRenderState(touched[i],&before[i]);
        for(auto& s:list)setState(s.state,s.a,s.b);
    }
    /** Puts back what the device had before Apply(). Apply() must have come first. */
    void Restore()override{for(size_t i=0;i<std::size(touched);++i)gpu->SetRenderState(touched[i],before[i]);}
};
/** Sampler states that a Samplers set remembers: three for addressing, then three filters. */
constexpr D3DSAMPLERSTATETYPE sampled[]={D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV,D3DSAMP_ADDRESSW,D3DSAMP_MINFILTER,D3DSAMP_MAGFILTER,D3DSAMP_MIPFILTER};
/** The engine's set of sampler states, for `CreateSamplerStateSet()`. */
class Samplers final:public gw::IGWSamplerStateSet {
    /** A state to be set. */
    struct One {
        int stage,                 ///< Number of the texture stage.
            state,                 ///< `GWSS_ADDRESS` for addressing, anything else for the filters.
            v[3];                  ///< For addressing: u, v and w, one lower than in Direct3D. Else the filters for
                                   ///< smaller, larger and between levels, as in Direct3D.
    };
    std::vector<One> list;         ///< What Apply() sets, in this order.
    DWORD before[2][std::size(sampled)]{}; ///< What stages 0 and 1 had before Apply(), in the order of #sampled.
public:
    /** Deletes the set. */
    void Release()override{delete this;}
    /**
     * Adds a state.
     * @param stage  Number of the texture stage. Only 0 and 1 are put back.
     * @param state  `GWSS_ADDRESS` or `GWSS_FILTER`.
     * @param a      First of the three values, see One::v.
     * @param b      Second.
     * @param c      Third.
     * @return Always 1.
     */
    int Add(int stage,int state,int a,int b,int c)override{list.push_back({stage,state,{a,b,c}});return 1;}
    /** Remembers the device's states and sets the added ones. */
    void Apply()override{
        for(DWORD s=0;s<2;++s)for(size_t i=0;i<std::size(sampled);++i)gpu->GetSamplerState(s,sampled[i],&before[s][i]);
        for(auto& s:list)for(int i=0;i<3;++i){
            if(s.state==GWSS_ADDRESS)gpu->SetSamplerState(s.stage,sampled[i],s.v[i]+1);
            else gpu->SetSamplerState(s.stage,sampled[3+i],s.v[i]);
        }
    }
    /** Puts back what the device had before Apply(). Apply() must have come first. */
    void Restore()override{for(DWORD s=0;s<2;++s)for(size_t i=0;i<std::size(sampled);++i)gpu->SetSamplerState(s,sampled[i],before[s][i]);}
};
}

namespace flow {
IDirect3DDevice9* device=nullptr;
HWND window=nullptr;
bool noPicture=false;
bool openScreen(bool headless,bool fullscreen){
    noPicture=headless;
    WNDCLASSW c{};
    c.style=CS_HREDRAW|CS_VREDRAW;c.lpfnWndProc=proc;c.hInstance=GetModuleHandleW(nullptr);
    c.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));c.lpszClassName=L"gc471_arcade";
    RegisterClassW(&c);
    RECT work{0,0,1280,800};
    SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    RECT outer{0,0,kWidth,kHeight};
    const int room=work.bottom-work.top-60;
    if(room>200&&room<kHeight)outer={0,0,room*kWidth/kHeight,room};
    AdjustWindowRect(&outer,WS_OVERLAPPEDWINDOW,FALSE);
    const int w=outer.right-outer.left,h=outer.bottom-outer.top;
    window=CreateWindowW(c.lpszClassName,L"Groove Coaster",WS_OVERLAPPEDWINDOW,(work.left+work.right-w)/2,
                         std::max<int>(work.top,(work.top+work.bottom-h)/2),w,h,nullptr,nullptr,c.hInstance,nullptr);
    if(!window)return false;
    Gdiplus::GdiplusStartupInput input;
    Gdiplus::GdiplusStartup(&gdiplus,&input,nullptr);
    d3d.Attach(Direct3DCreate9(D3D_SDK_VERSION));
    if(!d3d)return false;
    present.BackBufferWidth=kWidth;present.BackBufferHeight=kHeight;present.BackBufferFormat=headless?D3DFMT_UNKNOWN:D3DFMT_X8R8G8B8;
    present.BackBufferCount=1;present.SwapEffect=D3DSWAPEFFECT_COPY;present.hDeviceWindow=window;present.Windowed=TRUE;
    present.EnableAutoDepthStencil=TRUE;present.AutoDepthStencilFormat=D3DFMT_D24S8;
    present.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;        // the main loop keeps the time
    if(headless){                  // runs without a display, for tests
        present.SwapEffect=D3DSWAPEFFECT_DISCARD;present.BackBufferFormat=D3DFMT_X8R8G8B8;
    }
    HRESULT made=D3DERR_NOTAVAILABLE;
#ifdef PC_EDITION
    device=pc::makeFlipDevice(window,present);
    if(device)made=D3D_OK;
#endif
    for(DWORD mode:{D3DCREATE_HARDWARE_VERTEXPROCESSING,D3DCREATE_SOFTWARE_VERTEXPROCESSING}){
#ifdef PC_EDITION
        if(device)break;
#endif
        made=d3d->CreateDevice(D3DADAPTER_DEFAULT,headless?D3DDEVTYPE_NULLREF:D3DDEVTYPE_HAL,window,
                               mode,&present,&device);
        if(SUCCEEDED(made))break;
    }
    if(FAILED(made)){note("CreateDevice failed: %08x",unsigned(made));return false;}
    // The original creates its device without D3DCREATE_FPU_PRESERVE, so its main loop calculates with 24 bits
    // (decomp/FINDINGS.md). Not every Direct3D does that by itself, so it is said here too.
    unsigned word;
    _controlfp_s(&word,_PC_24,_MCW_PC);
#ifdef PC_EDITION
    if(!headless)device=pc::openDisplay(device);
#endif
    gpu=device;
    createRenderers();
#ifdef PC_EDITION
    if(pc::hiddenCopy())return true;
#endif
    if(!headless){
        ShowWindow(window,SW_SHOW);
        if(fullscreen)toggleFull();
        SetForegroundWindow(window);
    }
    return true;
}
void closeScreen(){
    if(renderers){                 // 0063C5B0
        DropModelRenderer();DropWaveRenderer();DropRankRenderer();DropNumberRenderer();
        DropRingRenderer();DropLineRenderer();DropTexturedRenderer();DropScreenRenderer();
    }
    renderers=false;
    if(device)device->Release();
    device=gpu=nullptr;
    d3d.Reset();
    if(window&&IsWindow(window))DestroyWindow(window);
    if(gdiplus)Gdiplus::GdiplusShutdown(gdiplus);
    gdiplus=0;
}
void createRenderers(){
    MakeModelRenderer();MakeWaveRenderer();MakeRankRenderer();MakeNumberRenderer();                            // 0063CD60
    MakeRingRenderer();MakeLineRenderer();MakeTexturedRenderer();MakeScreenRenderer();
    renderers=true;
}
void defaultStates(){              // 0063CD60 once, then CLoopLastTask every frame
    auto rs=[&](D3DRENDERSTATETYPE s,DWORD v){device->SetRenderState(s,v);};
    rs(D3DRS_LIGHTING,FALSE);rs(D3DRS_CULLMODE,D3DCULL_NONE);rs(D3DRS_ZENABLE,FALSE);rs(D3DRS_ZWRITEENABLE,FALSE);
    rs(D3DRS_ZFUNC,D3DCMP_LESSEQUAL);rs(D3DRS_ALPHATESTENABLE,TRUE);rs(D3DRS_ALPHAFUNC,D3DCMP_GREATER);rs(D3DRS_ALPHAREF,0);
    rs(D3DRS_ALPHABLENDENABLE,TRUE);rs(D3DRS_BLENDOP,D3DBLENDOP_ADD);
    rs(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);rs(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    auto ts=[&](DWORD stage,D3DTEXTURESTAGESTATETYPE s,DWORD v){device->SetTextureStageState(stage,s,v);};
    ts(0,D3DTSS_COLOROP,D3DTOP_MODULATE);ts(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);ts(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
    ts(0,D3DTSS_ALPHAOP,D3DTOP_MODULATE);ts(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);ts(0,D3DTSS_ALPHAARG2,D3DTA_DIFFUSE);
    ts(1,D3DTSS_COLOROP,D3DTOP_DISABLE);ts(1,D3DTSS_ALPHAOP,D3DTOP_DISABLE);
    device->SetVertexShader(nullptr);device->SetPixelShader(nullptr);
    device->SetStreamSourceFreq(0,1);device->SetStreamSourceFreq(1,1);
}
void drawQuad(const void* command){                                    // 0063B4B0
    alignas(16) char room[sizeof(QuadCall)];
    memcpy(room,command,sizeof room);
    const auto& q=*reinterpret_cast<const QuadCall*>(room);
    States states;
    Samplers samplers;
    states.Add1(GWRS_ZENABLE,0);states.Add1(GWRS_ZWRITE,0);states.Add1(GWRS_CULL,0);
    states.Add1(GWRS_ALPHATEST,1);states.Add2(GWRS_ALPHAFUNC,4,0);
    states.Add1(GWRS_BLENDENABLE,1);states.Add1(GWRS_BLENDOP,0);
    if(q.unknown70==1)states.Add2(GWRS_BLEND,1,1);else states.Add2(GWRS_BLEND,4,5);
    if(q.unknown74==1)samplers.Add(0,GWSS_FILTER,2,2,2);else samplers.Add(0,GWSS_FILTER,1,1,1);
    samplers.Add(0,GWSS_ADDRESS,2,2,2);
    states.Apply();samplers.Apply();
    struct Corner {float x,y,z,w;D3DCOLOR color;float u,v;};
    auto corner=[&](float x,float y,float u,float v){
        const auto& m=q.matrix;
        return Corner{x*m._11+y*m._21+m._41-.5f,x*m._12+y*m._22+m._42-.5f,0,1,q.color,u,v};
    };
    const Corner corners[4]={corner(q.left,q.top,q.fromX,q.fromY),corner(q.right,q.top,q.toX,q.fromY),
                             corner(q.left,q.bottom,q.fromX,q.toY),corner(q.right,q.bottom,q.toX,q.toY)};
    device->SetTexture(0,q.texture);
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,corners,sizeof(Corner));
    device->SetTexture(0,nullptr);
    samplers.Restore();states.Restore();
}
bool beginFrame(unsigned color){
    if(lost){
        const auto state=device->TestCooperativeLevel();
        if(state==D3DERR_DEVICENOTRESET){
            lostScreen();
            if(FAILED(device->Reset(&present)))return false;
            lost=false;
        }else return false;
    }
    device->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER|D3DCLEAR_STENCIL,color,1,0);
    device->BeginScene();
    defaultStates();
    return true;
}
void endFrame(){
    device->EndScene();
    if(flow::noPicture){device->Present(nullptr,nullptr,nullptr,nullptr);return;}
#ifdef PC_EDITION
    if(IsIconic(window)){pc::skipFrame();return;}
#else
    if(IsIconic(window))return;
#endif
    const RECT to=fitted();
#ifdef PC_EDITION
    if(pc::displayFrame(to))return;
#endif
#ifdef PC_EDITION
    const HRESULT shown=device->Present(nullptr,&to,nullptr,nullptr);
    if(shown==D3DERR_DEVICELOST)lost=true;
    if(shown==D3DERR_DEVICEHUNG||shown==D3DERR_DEVICEREMOVED)pc::driverGone();
#else
    if(device->Present(nullptr,&to,nullptr,nullptr)==D3DERR_DEVICELOST)lost=true;
#endif
}
bool capture(const char* file){
    ComPtr<IDirect3DSurface9> back,copy;
    if(FAILED(device->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back))||
       FAILED(device->CreateOffscreenPlainSurface(kWidth,kHeight,D3DFMT_X8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,nullptr))||
       FAILED(device->GetRenderTargetData(back.Get(),copy.Get())))return false;
    D3DLOCKED_RECT from{};
    if(FAILED(copy->LockRect(&from,nullptr,D3DLOCK_READONLY)))return false;
    BITMAPFILEHEADER head{0x4d42,DWORD(sizeof head+sizeof(BITMAPINFOHEADER)+kWidth*kHeight*4),0,0,sizeof head+sizeof(BITMAPINFOHEADER)};
    BITMAPINFOHEADER info{sizeof info,kWidth,-kHeight,1,32,BI_RGB};
    FILE* out=fopen(file,"wb");
    if(out){
        fwrite(&head,sizeof head,1,out);fwrite(&info,sizeof info,1,out);
        for(int y=0;y<kHeight;++y)fwrite(static_cast<char*>(from.pBits)+y*from.Pitch,kWidth*4,1,out);
        fclose(out);
    }
    copy->UnlockRect();
    return out!=nullptr;
}
}
using namespace flow;

IDirect3DDevice9* GetDevice(){return device;}
/** The game's window. */
HWND GameWindow();
HWND GameWindow(){return window;}
int ScreenWidth(){return kWidth;}
int ScreenHeight(){return kHeight;}
/** Width of the picture as a decimal number. */
float ScreenRight(){return float(kWidth);}
/** Height of the picture as a decimal number. */
float ScreenBottom(){return float(kHeight);}
int SetState(int state,int value);
int SetState(int state,int value){setState(state,value,0);return 1;}
int SetStates(int state,int value,int second);
int SetStates(int state,int value,int second){setState(state,value,second);return 1;}
gw::IGWRenderStateSet* CreateRenderStateSet(int){return new States;}
gw::IGWSamplerStateSet* CreateSamplerStateSet(int){return new Samplers;}
class FrameStates;
/**
 * The set of states with which `CLoopLastTask` of the game begins each frame. The same as `CreateRenderStateSet()`,
 * under another type.
 */
FrameStates* MakeFrameStates(int);
FrameStates* MakeFrameStates(int){return reinterpret_cast<FrameStates*>(static_cast<gw::IGWRenderStateSet*>(new States));}
namespace gw {
void IGWRenderStateSet::Release(){}
IGWRenderStateSet::~IGWRenderStateSet(){}
int IGWRenderStateSet::Add(int,int,int,int){return 0;}
int IGWRenderStateSet::Add2(int,int,int){return 0;}
int IGWRenderStateSet::Add1(int,int){return 0;}
void IGWRenderStateSet::Unknown14(){}
void IGWRenderStateSet::Unknown18(){}
void IGWRenderStateSet::Unknown1C(){}
void IGWRenderStateSet::Unknown20(){}
void IGWRenderStateSet::Apply(){}
void IGWRenderStateSet::Restore(){}
void IGWSamplerStateSet::Release(){}
IGWSamplerStateSet::~IGWSamplerStateSet(){}
int IGWSamplerStateSet::Add(int,int,int,int,int){return 0;}
void IGWSamplerStateSet::Unknown0C(){}
void IGWSamplerStateSet::Unknown10(){}
void IGWSamplerStateSet::Unknown14(){}
void IGWSamplerStateSet::Unknown18(){}
void IGWSamplerStateSet::Unknown1C(){}
void IGWSamplerStateSet::Apply(){}
void IGWSamplerStateSet::Restore(){}
}
ResourceBoostTexture* OpenPicture(const char* path,int*,int,int){
    return static_cast<ResourceBoostTexture*>(OpenFile(path,MakeResource<ResourceBoostTexture>,0,0,0,0));
}
QuadCall::QuadCall(){memset(this,0,sizeof *this);toX=toY=1;color=0xffffffff;D3DXMatrixTranslation(&matrix,0,0,0);}
QuadCall::~QuadCall(){}

#include "../d3dx_math.hpp"
extern "C" {
D3DXMATRIX* __stdcall D3DXMatrixRotationX(D3DXMATRIX* out,float angle){
    D3DXMatrixTranslation(out,0,0,0);
    out->_22=out->_33=std::cos(angle);out->_23=std::sin(angle);out->_32=-out->_23;return out;
}
D3DXMATRIX* __stdcall D3DXMatrixRotationY(D3DXMATRIX* out,float angle){
    D3DXMatrixTranslation(out,0,0,0);
    out->_11=out->_33=std::cos(angle);out->_31=std::sin(angle);out->_13=-out->_31;return out;
}
D3DXMATRIX* __stdcall D3DXMatrixScaling(D3DXMATRIX* out,float x,float y,float z){
    D3DXMatrixTranslation(out,0,0,0);
    out->_11=x;out->_22=y;out->_33=z;return out;
}
D3DXMATRIX* __stdcall D3DXMatrixLookAtLH(D3DXMATRIX* out,const D3DXVECTOR3* eye,const D3DXVECTOR3* target,const D3DXVECTOR3* up){
    D3DXVECTOR3 z=*target-*eye,x,y;
    D3DXVec3Normalize(&z,&z);
    D3DXVec3Cross(&x,up,&z);
    D3DXVec3Normalize(&x,&x);
    D3DXVec3Cross(&y,&z,&x);
    auto dot=[&](const D3DXVECTOR3& a){return a.x*eye->x+a.y*eye->y+a.z*eye->z;};
    D3DXMatrixTranslation(out,-dot(x),-dot(y),-dot(z));
    out->_11=x.x;out->_21=x.y;out->_31=x.z;
    out->_12=y.x;out->_22=y.y;out->_32=y.z;
    out->_13=z.x;out->_23=z.y;out->_33=z.z;
    return out;
}
D3DXMATRIX* __stdcall D3DXMatrixPerspectiveFovLH(D3DXMATRIX* out,float fov,float aspect,float near_,float far_){
    memset(static_cast<void*>(out),0,sizeof *out);
    out->_22=1/std::tan(fov/2);out->_11=out->_22/aspect;
    out->_33=far_/(far_-near_);out->_34=1;out->_43=-near_*out->_33;return out;
}
/**
 * Makes a texture from an image file in memory. The image is stretched to a power of two.
 * @param data      The file.
 * @param size      Its size in bytes.
 * @param[out] out  The texture, see pictureFrom().
 * @return `D3D_OK`, or `D3DERR_INVALIDCALL` if the file cannot be read.
 */
HRESULT __stdcall D3DXCreateTextureFromFileInMemory(IDirect3DDevice9*,const void* data,UINT size,IDirect3DTexture9** out){
    return pictureFrom(data,size,true,out);
}
/**
 * The same with more choices, of which only the filter counts here.
 * @param data      The file.
 * @param size      Its size in bytes.
 * @param filter    1 (`D3DX_FILTER_NONE`) does not stretch the image.
 * @param[out] out  The texture, see pictureFrom().
 * @return `D3D_OK`, or `D3DERR_INVALIDCALL` if the file cannot be read.
 */
HRESULT __stdcall D3DXCreateTextureFromFileInMemoryEx(IDirect3DDevice9*,const void* data,UINT size,UINT,UINT,UINT,DWORD,D3DFORMAT,D3DPOOL,
    DWORD filter,DWORD,D3DCOLOR,void*,PALETTEENTRY*,IDirect3DTexture9** out){
    return pictureFrom(data,size,filter!=1,out);
}
}

/** All states of the device, kept for a moment, as in `reward.cpp` and `itemicon.cpp` of the game. */
class SavedStates {
public:
    /** Holds nothing. */
    SavedStates();
    /** Frees the states. Does not put them back. */
    ~SavedStates();
    /** Where `CreateStateBlock()` puts the states. */
    IDirect3DStateBlock9** Out();
    /** The states, or NULL. */
    IDirect3DStateBlock9* Get();
    IDirect3DStateBlock9* block;   ///< The states, or NULL. Owned.
};
SavedStates::SavedStates():block(nullptr){}
SavedStates::~SavedStates(){if(block)block->Release();}
IDirect3DStateBlock9** SavedStates::Out(){return &block;}
IDirect3DStateBlock9* SavedStates::Get(){return block;}
