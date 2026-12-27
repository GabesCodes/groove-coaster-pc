/**
 * @file
 * Shows finished pictures with DXGI, see `flip.hpp`.
 */
#include "flip.hpp"
#include "sides.hpp"
#include "store.hpp"
#include <d3d11.h>
#include <dwmapi.h>
#include <dxgi1_5.h>
#include <wrl/client.h>
#include <numeric>
#include <utility>
#undef timeGetTime
#undef GetTickCount
using Microsoft::WRL::ComPtr;

namespace pc {
namespace {
IDirect3DDevice9Ex* maker=nullptr; ///< The game's device. Not owned. NULL with the usual one.
bool broken=false,                 ///< Something has failed. Pictures go the usual way from now on.
    tearing=false;                 ///< Windows allows pictures that do not wait for the monitor.
HWND inner=nullptr;                ///< The window for the pictures. Covers the inside of the game's window.
ComPtr<ID3D11Device> device;       ///< Puts the picture together.
ComPtr<ID3D11DeviceContext> context; ///< Does that.
ComPtr<IDXGISwapChain1> chain;     ///< What is shown.
SIZE size{};                       ///< Its size.
ComPtr<IDirect3DTexture9> ours;    ///< The place that both can use, as Direct3D 9 sees it.
ComPtr<ID3D11Texture2D> theirs;    ///< The same, as DXGI sees it.
SIZE shared{};                     ///< Its size.
ComPtr<IDirect3DQuery9> done;      ///< Tells when Direct3D 9 has finished.
bool pending=false;                ///< It had not in time, so what lies in the shared place is not to be touched yet.
int late=0;                        ///< Pictures that were left out for that.
ComPtr<ID3D11Texture2D> side[2];   ///< The sides of the window, left and right.
SIZE sideSize[2]{};                ///< Their size.
int sideNumber=-1;                 ///< Which picture of them it is, see sidePixels().
int total=0,                       ///< Pictures so far.
    asked=0,                       ///< How often Windows was asked about them.
    straight=0;                    ///< How often the answer was that they go to the monitor without the compositor.
long long sent[64]{};              ///< When the last pictures were handed over, by their number, in ticks of the clock.
UINT known=0;                      ///< Number of the last picture whose way was measured.
std::vector<float> ways;           ///< Milliseconds that pictures took to the monitor.
long long aim=0,                   ///< See flipAim().
    step=0;                        ///< Ticks from one picture of the monitor to the next.
int skipped=0;                     ///< Pictures that were left out because one was still waiting.
double waited=0,                   ///< Milliseconds that handing over took, all together.
    longest=0;                     ///< The most for one picture.

/** Gives up and says why. */
bool fail(const char* what,HRESULT why){
    flow::note("The newer way to show pictures does not work, so the usual one is used: %s %08x",what,unsigned(why));
    broken=true;
    dropFlip();
    context.Reset();device.Reset();
    if(inner)DestroyWindow(inner);
    inner=nullptr;
    InvalidateRect(flow::window,nullptr,FALSE);
    return false;
}
/** Makes the inner window and the device of DXGI, on the graphics card of the game. */
bool open(){
    if(device)return true;
    ComPtr<IDirect3D9> plain;
    ComPtr<IDirect3D9Ex> api;
    ComPtr<IDXGIFactory5> factory;
    LUID card{};
    HRESULT h=maker->GetDirect3D(&plain);
    if(SUCCEEDED(h))h=plain.As(&api);
    if(SUCCEEDED(h))h=api->GetAdapterLUID(D3DADAPTER_DEFAULT,&card);
    if(SUCCEEDED(h))h=CreateDXGIFactory1(IID_PPV_ARGS(&factory));
    if(FAILED(h))return fail("DXGI",h);
    ComPtr<IDXGIAdapter1> adapter;
    h=DXGI_ERROR_NOT_FOUND;
    for(UINT i=0;factory->EnumAdapters1(i,adapter.ReleaseAndGetAddressOf())==S_OK;++i){
        DXGI_ADAPTER_DESC1 d{};
        adapter->GetDesc1(&d);
        if(memcmp(&d.AdapterLuid,&card,sizeof card))continue;
        h=D3D11CreateDevice(adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context);
        break;
    }
    if(FAILED(h))return fail("device",h);
    ComPtr<IDXGIDevice1> queue;
    if(SUCCEEDED(device.As(&queue)))queue->SetMaximumFrameLatency(2);
    BOOL allowed=FALSE;
    tearing=SUCCEEDED(factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING,&allowed,sizeof allowed))&&allowed;
    WNDCLASSW c{};
    c.lpfnWndProc=DefWindowProcW;c.hInstance=GetModuleHandleW(nullptr);c.lpszClassName=L"gc471_picture";
    RegisterClassW(&c);
    // Disabled: the mouse and the keyboard belong to the game's window.
    inner=CreateWindowExW(WS_EX_NOPARENTNOTIFY,c.lpszClassName,L"",WS_CHILD|WS_VISIBLE|WS_DISABLED,0,0,1,1,flow::window,nullptr,c.hInstance,nullptr);
    return inner||fail("window",HRESULT_FROM_WIN32(GetLastError()));
}
/** The flags of #chain. */
UINT flags(){return tearing?DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING:0u;}
/** Gives the inner window and #chain the size of the game's window. */
bool fit(){
    RECT r{};
    GetClientRect(flow::window,&r);
    if(r.right<1||r.bottom<1)return false;
    if(chain&&size.cx==r.right&&size.cy==r.bottom)return true;
    SetWindowPos(inner,HWND_TOP,0,0,r.right,r.bottom,SWP_NOACTIVATE);
    size={r.right,r.bottom};
    if(chain){
        context->ClearState();
        const HRESULT h=chain->ResizeBuffers(0,UINT(size.cx),UINT(size.cy),DXGI_FORMAT_UNKNOWN,flags());
        return SUCCEEDED(h)||fail("size",h);
    }
    ComPtr<IDXGIDevice> d;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIFactory2> factory;
    // One is on the monitor, one waits for it, one is drawn. With two, showing a picture can wait for the monitor. A newer
    // picture replaces one that still waits, so the third adds no delay.
    DXGI_SWAP_CHAIN_DESC1 s{};
    s.Width=UINT(size.cx);s.Height=UINT(size.cy);s.Format=DXGI_FORMAT_B8G8R8A8_UNORM;s.SampleDesc.Count=1;
    s.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;s.BufferCount=3;s.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;s.Flags=flags();
    HRESULT h=device.As(&d);
    if(SUCCEEDED(h))h=d->GetAdapter(&adapter);
    if(SUCCEEDED(h))h=adapter->GetParent(IID_PPV_ARGS(&factory));
    if(SUCCEEDED(h))h=factory->CreateSwapChainForHwnd(device.Get(),inner,&s,nullptr,nullptr,&chain);
    if(FAILED(h))return fail("pictures",h);
    factory->MakeWindowAssociation(inner,DXGI_MWA_NO_WINDOW_CHANGES|DXGI_MWA_NO_ALT_ENTER);
    flow::note("Pictures go the newer way, %ld x %ld%s",size.cx,size.cy,tearing?", a variable rate is possible":"");
    return true;
}
/** Makes the place that both can use, for a picture of this size. */
bool share(SIZE want){
    if(ours&&shared.cx==want.cx&&shared.cy==want.cy)return true;
    ours.Reset();theirs.Reset();
    HANDLE handle=nullptr;
    HRESULT h=maker->CreateTexture(UINT(want.cx),UINT(want.cy),1,D3DUSAGE_RENDERTARGET,D3DFMT_A8R8G8B8,D3DPOOL_DEFAULT,&ours,&handle);
    if(SUCCEEDED(h))h=device->OpenSharedResource(handle,IID_PPV_ARGS(&theirs));
    if(SUCCEEDED(h)&&!done)h=maker->CreateQuery(D3DQUERYTYPE_EVENT,&done);
    shared=want;
    return SUCCEEDED(h)||fail("sharing",h);
}
/**
 * Waits until the graphics card has done what was asked of it.
 * @param query  Was issued after that.
 * @param most   Milliseconds, at most. 0 only asks.
 * @return S_OK when it has, S_FALSE when it has not in that time, or an error.
 */
HRESULT finished(IDirect3DQuery9* query,int most){
    LARGE_INTEGER rate,now,begun;
    QueryPerformanceFrequency(&rate);
    QueryPerformanceCounter(&begun);
    for(;;){
        const HRESULT h=query->GetData(nullptr,0,D3DGETDATA_FLUSH);
        if(h!=S_FALSE)return h;
        QueryPerformanceCounter(&now);
        if((now.QuadPart-begun.QuadPart)*1000>=rate.QuadPart*most)return S_FALSE;
        YieldProcessor();
    }
}
/** What is to happen with a picture. */
enum Turn {TAKE,                   ///< It is finished and can be shown.
    LEAVE,                         ///< It is left out, and the last one stays on the monitor.
    BROKEN                         ///< The device is lost, or something else is wrong.
};
/**
 * Decides about a picture whose drawing takes its time.
 * @param query          See finished().
 * @param[in,out] still  The last picture was left out, and the graphics card was at it. See #pending.
 * @param draw           Draws this one into the shared place and issues the query. Is not called while the last one is not finished:
 *                       then the card is busy enough, and nothing piles up.
 * @param[out] h         The error.
 */
template<class Draw> Turn turnOf(IDirect3DQuery9* query,bool& still,const Draw& draw,HRESULT& h){
    if(still){
        h=finished(query,0);
        if(h==S_FALSE)return LEAVE;
        still=false;
        if(FAILED(h))return BROKEN;
    }
    h=draw();
    if(FAILED(h))return BROKEN;
    h=finished(query,200);         // a fifth of a second: the graphics card is busy elsewhere
    if(h==S_FALSE){still=true;return LEAVE;}
    return FAILED(h)?BROKEN:TAKE;
}
/** Brings the sides of the window to the graphics card when they have changed. */
void takeSides(){
    for(int n=0;n<2;++n){
        int width=0,height=0,number=0;
        const unsigned* dots=sidePixels(n,width,height,number);
        if(!dots||!width){side[n].Reset();sideSize[n]={};continue;}
        const bool same=side[n]&&sideSize[n].cx==width&&sideSize[n].cy==height;
        if(same&&number==sideNumber)continue;
        if(!same){
            const D3D11_TEXTURE2D_DESC d{UINT(width),UINT(height),1,1,DXGI_FORMAT_B8G8R8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE,0,0};
            side[n].Reset();
            if(FAILED(device->CreateTexture2D(&d,nullptr,&side[n]))){sideSize[n]={};continue;}
            sideSize[n]={width,height};
        }
        context->UpdateSubresource(side[n].Get(),0,nullptr,dots,UINT(width)*4,0);
        if(n==1||!sideSize[1].cx)sideNumber=number;
    }
}
/** The clock. */
long long clock(){LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart;}
/** Ticks of the clock in a millisecond. */
double tick(){static const double each=[]{LARGE_INTEGER f;QueryPerformanceFrequency(&f);return double(f.QuadPart)/1000;}();return each;}
/** Measures for the log how long pictures take from here to the monitor. */
void measure(){
    DXGI_FRAME_STATISTICS s{};
    DWM_TIMING_INFO t{};
    t.cbSize=sizeof t;
    if(FAILED(chain->GetFrameStatistics(&s))||s.PresentCount==known||!s.SyncQPCTime.QuadPart||FAILED(DwmGetCompositionTimingInfo(nullptr,&t)))return;
    known=s.PresentCount;
    const double seen=double(s.SyncQPCTime.QuadPart)-double(int(s.SyncRefreshCount-s.PresentRefreshCount))*double(t.qpcRefreshPeriod);
    const double way=(seen-double(sent[known%std::size(sent)]))/tick();
    if(way>0&&way<200&&ways.size()<200000)ways.push_back(float(way));
}
/** Whether a picture that was handed over still waits for the monitor. */
bool waiting(){
    DXGI_FRAME_STATISTICS s{};
    UINT last=0;
    return chain&&SUCCEEDED(chain->GetFrameStatistics(&s))&&SUCCEEDED(chain->GetLastPresentCount(&last))&&s.PresentCount&&last>s.PresentCount;
}
/** Asks Windows now and then how the pictures go, for the log. */
void look(){
    measure();
    if(++total%30)return;
    ComPtr<IDXGISwapChainMedia> media;
    DXGI_FRAME_STATISTICS_MEDIA s{};
    if(FAILED(chain.As(&media))||FAILED(media->GetFrameStatisticsMedia(&s)))return;
    ++asked;
    straight+=s.CompositionMode!=DXGI_FRAME_PRESENTATION_MODE_COMPOSED;
}
}
bool flipWanted(){return setting("picture.modern",0)!=0;}
bool flipRuns(){return maker&&!broken;}
bool deviceShares(){return maker!=nullptr;}
bool flipWaits(){return flipRuns()&&tearing&&setting("picture.waits",0)&&!setting("picture.smooth",0);}
IDirect3DDevice9* makeFlipDevice(HWND window,const D3DPRESENT_PARAMETERS& present){
    if(!flipWanted()||flow::noPicture)return nullptr;
    // Not in every Direct3D, such as the one that the tests put beside the program.
    using Create=HRESULT(WINAPI*)(UINT,IDirect3D9Ex**);
    const HMODULE dll=GetModuleHandleW(L"d3d9.dll");
    const auto create=dll?reinterpret_cast<Create>(reinterpret_cast<void*>(GetProcAddress(dll,"Direct3DCreate9Ex"))):nullptr;
    ComPtr<IDirect3D9Ex> api;
    HRESULT h=create?create(D3D_SDK_VERSION,&api):E_NOTIMPL;
    auto p=present;
    if(SUCCEEDED(h))h=api->CreateDeviceEx(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING,&p,nullptr,&maker);
    if(FAILED(h)){maker=nullptr;broken=true;flow::note("The newer way to show pictures is not possible: %08x",unsigned(h));}
    return maker;
}
void flipMemory(D3DPOOL& pool,DWORD& usage,bool texture){
    if(!maker||pool!=D3DPOOL_MANAGED)return;
    pool=D3DPOOL_DEFAULT;
    if(texture)usage|=D3DUSAGE_DYNAMIC;
}
bool flipShow(IDirect3DSurface9* picture,const RECT& from,const RECT& to){
    if(!flipRuns()||!picture||!open()||!fit()||!share({to.right-to.left,to.bottom-to.top}))return false;
    // With smooth motion there is another picture in a moment. If one still waits for the monitor, this one would only
    // wait behind it, and so would all that follow.
    const long long goal=std::exchange(aim,0);
    if(goal&&goal-clock()<step&&waiting()){++skipped;return true;}
    // DXGI does not know what Direct3D 9 still has to do, so a picture that is not finished must not be taken.
    HRESULT h=S_OK;
    const auto turn=turnOf(done.Get(),pending,[&]{
        ComPtr<IDirect3DSurface9> target;
        HRESULT r=ours->GetSurfaceLevel(0,&target);
        if(SUCCEEDED(r))r=maker->StretchRect(picture,&from,target.Get(),nullptr,from.right-from.left==shared.cx&&from.bottom-from.top==shared.cy?D3DTEXF_POINT:D3DTEXF_LINEAR);
        return SUCCEEDED(r)?done->Issue(D3DISSUE_END):r;
    },h);
    if(turn==BROKEN)return fail("copy",h);
    if(turn==LEAVE){++late;return true;}
    takeSides();
    ComPtr<ID3D11Texture2D> back;
    ComPtr<ID3D11RenderTargetView> view;
    h=chain->GetBuffer(0,IID_PPV_ARGS(&back));
    if(SUCCEEDED(h))h=device->CreateRenderTargetView(back.Get(),nullptr,&view);
    if(FAILED(h))return fail("back buffer",h);
    const float black[4]{0,0,0,1};
    context->ClearRenderTargetView(view.Get(),black);
    const auto put=[&](ID3D11Texture2D* what,LONG x,LONG y,SIZE s){
        if(!what||x<0||y<0||x>=size.cx||y>=size.cy)return;
        const D3D11_BOX box{0,0,0,UINT(std::min(s.cx,size.cx-x)),UINT(std::min(s.cy,size.cy-y)),1};
        context->CopySubresourceRegion(back.Get(),0,UINT(x),UINT(y),0,what,0,&box);
    };
    put(side[0].Get(),0,0,sideSize[0]);
    put(side[1].Get(),size.cx-sideSize[1].cx,0,sideSize[1]);
    put(theirs.Get(),to.left,to.top,shared);
    const int hand=goal?1:0;
    const long long begin=clock();
    h=chain->Present(hand?1u:0u,!hand&&flipWaits()?DXGI_PRESENT_ALLOW_TEARING:0u);
    if(FAILED(h))return fail("showing",h);
    const double took=double(clock()-begin)/tick();
    waited+=took;longest=std::max(longest,took);
    UINT number=0;
    chain->GetLastPresentCount(&number);
    sent[number%std::size(sent)]=begin;
    look();
    return true;
}
/** For testFlip(): a query that is finished at a moment of one's choice. */
class SlowQuery final:public IDirect3DQuery9 {
public:
    long long ready=0;             ///< When it is finished, in ticks of the clock.
    HRESULT wrong=S_OK;            ///< What it says instead, unless S_OK.
    int issued=0,                  ///< How often it was issued.
        early=0;                   ///< How often that was before it had finished.
    /** Not needed. */
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID,void**)override{return E_NOINTERFACE;}
    /** It lives as long as the test. */
    ULONG STDMETHODCALLTYPE AddRef()override{return 1;}
    /** The same. */
    ULONG STDMETHODCALLTYPE Release()override{return 1;}
    /** Not needed. */
    HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9**)override{return E_NOTIMPL;}
    /** Not needed. */
    D3DQUERYTYPE STDMETHODCALLTYPE GetType()override{return D3DQUERYTYPE_EVENT;}
    /** It gives nothing but the answer itself. */
    DWORD STDMETHODCALLTYPE GetDataSize()override{return 0;}
    /** Counts it. */
    HRESULT STDMETHODCALLTYPE Issue(DWORD)override{++issued;early+=clock()<ready;return S_OK;}
    /** Tells whether it is finished. */
    HRESULT STDMETHODCALLTYPE GetData(void*,DWORD,DWORD)override{return FAILED(wrong)?wrong:clock()<ready?S_FALSE:S_OK;}
};
void testFlip(){
    // Milliseconds that the card needs for each picture that is drawn. Whoever is left out needs none.
    static constexpr double needs[]={0,1,3,0,260,2,2,450,1,0,190,1,230,0,2,700,1,1};
    for(const bool careful:{true,false}){                              // the control takes a picture whatever the query says, as it once was
        SlowQuery query;
        bool still=false;
        int taken=0,left=0,unfinished=0,drawn=0;
        double longestLeft=0,quick=0;
        for(int n=0;n<400&&drawn<int(std::size(needs));++n){
            const long long begin=clock();
            const bool before=still;
            HRESULT h=S_OK;
            const auto draw=[&]{query.Issue(D3DISSUE_END);query.ready=clock()+(long long)(needs[drawn++]*tick());return S_OK;};
            Turn turn=TAKE;
            if(careful)turn=turnOf(&query,still,draw,h);
            else{draw();finished(&query,200);}
            const double took=double(clock()-begin)/tick();
            if(turn==TAKE){++taken;unfinished+=clock()<query.ready;if(needs[drawn-1]==0)quick=std::max(quick,took);}
            else{++left;if(before)longestLeft=std::max(longestLeft,took);}
            Sleep(7);              // the game goes on
        }
        flow::note("A slow graphics card, %s: %d pictures taken, %d of them unfinished, %d left out, %d drawn, %d of them while it was busy, "
                   "a finished one held up %.2f ms at most, a waiting one %.2f",careful?"as it is":"the control",taken,unfinished,left,query.issued,query.early,quick,longestLeft);
    }
    SlowQuery query;               // a lost device is no slow one
    bool still=false;
    HRESULT h=S_OK;
    query.wrong=D3DERR_DEVICELOST;
    const bool first=turnOf(&query,still,[]{return S_OK;},h)==BROKEN&&h==D3DERR_DEVICELOST;
    still=true;
    const bool later=turnOf(&query,still,[]{return S_OK;},h)==BROKEN&&!still;
    const bool failed=turnOf(&query,still,[]{return E_FAIL;},h)==BROKEN&&h==E_FAIL;
    flow::note("A lost graphics card is noticed: %s",first&&later&&failed?"yes":"no");
}
void flipAim(long long at,double apart){aim=at;step=(long long)apart;}
long long flipSeen(){
    DXGI_FRAME_STATISTICS s{};
    return chain&&SUCCEEDED(chain->GetFrameStatistics(&s))?s.SyncQPCTime.QuadPart:0;
}
void dropFlip(){
    ours.Reset();theirs.Reset();done.Reset();
    pending=false;
    for(auto& s:side)s.Reset();
    sideNumber=-1;
    chain.Reset();
    if(context){context->ClearState();context->Flush();}
    size=shared=sideSize[0]=sideSize[1]={};
}
void closeFlip(){
    if(total){
        flow::note("Pictures in the newer way: %d, straight to the monitor in %d of %d looks, handing over %.2f ms, at most %.1f, %d left out, %d not finished in time",total,straight,asked,waited/total,longest,skipped,late);
        std::sort(ways.begin(),ways.end());
        const auto part=[](double p){return double(ways[size_t(p*double(ways.size()-1))]);};
        if(!ways.empty())flow::note("From there to the monitor: %.1f ms, a tenth below %.1f and above %.1f, %d measured, %.1f on average",part(.5),part(.1),part(.9),int(ways.size()),std::accumulate(ways.begin(),ways.end(),0.)/double(ways.size()));
    }
    dropFlip();
    context.Reset();device.Reset();
    if(inner&&IsWindow(inner))DestroyWindow(inner);
    inner=nullptr;
    maker=nullptr;
}
}
