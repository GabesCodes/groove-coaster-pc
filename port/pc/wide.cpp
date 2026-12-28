/**
 * @file
 * Puts the picture for the whole window together, see `wide.hpp`.
 */
#include "wide.hpp"
#include "link.hpp"
#include "display.hpp"
#include "flip.hpp"
#include "hd.hpp"
#include "menus.hpp"
#include "pages.hpp"
#include "quick.hpp"
#include "ribbons.hpp"
#include "beside.hpp"
#include "store.hpp"
#include "tape.hpp"
#include "theme.hpp"
#include "../../decomp/src/tune.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <utility>
#include <wrl/client.h>
#undef timeGetTime
#undef GetTickCount
using Microsoft::WRL::ComPtr;

namespace pc {
namespace {
constexpr int kLeast=24;           ///< Pixels that there have to be beside the game.
ComPtr<IDirect3DSurface9> beside,  ///< What is around the game's picture. Smooth edges, if the graphics card can do that.
    depth,                         ///< Its depth buffer.
    whole;                         ///< The picture for the window.
ComPtr<IDirect3DTexture9> navigator; ///< Seine, for drawPage(). Empty until she is needed.
/** A picture that was copied to the graphics card. */
struct Uploaded {
    ComPtr<IDirect3DTexture9> texture; ///< It.
    unsigned version=0;            ///< Which version of the part it has.
    int width=0,                   ///< Its width.
        height=0;                  ///< Its height.
};
std::vector<Uploaded> partsOfPage; ///< The parts of the open page, see pageParts().
std::map<const Sprite*,Uploaded> spritesOfPage; ///< The sprites over them, see lateSprites().
SIZE made{};                       ///< Size of all three.
bool composed=false;               ///< See wideShown().
bool broken=false,                 ///< Something has failed. The game's picture alone is shown from now on.
    painted=false;                 ///< #beside has a picture for this size.
int menuShown=-1;                  ///< The frame whose menus #beside has, see menuFrame(). -1 for none.
int pictures=0,                    ///< Pictures so far.
    scenes=0;                      ///< Those of them with a song.
double took=0,                     ///< Milliseconds for them, without the time of the graphics card.
    longest=0;                     ///< The most for one.

/** Gives up and says why. */
bool fail(const char* what,HRESULT why){
    flow::note("The wide picture does not work, so the usual one is shown: %s %08x",what,unsigned(why));
    broken=true;
    dropWide();
    return false;
}
/** Makes the surfaces. */
bool make(SIZE size){
    if(whole&&made.cx==size.cx&&made.cy==size.cy)return true;
    dropWide();
    auto* d=realDevice();
    ComPtr<IDirect3D9> api;
    d->GetDirect3D(&api);
    D3DMULTISAMPLE_TYPE smooth=D3DMULTISAMPLE_NONE;
    for(const auto kind:{D3DMULTISAMPLE_4_SAMPLES,D3DMULTISAMPLE_2_SAMPLES})
        if(smooth==D3DMULTISAMPLE_NONE&&setting("wide.smooth",1)&&api&&SUCCEEDED(api->CheckDeviceMultiSampleType(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,D3DFMT_X8R8G8B8,TRUE,kind,nullptr))&&
           SUCCEEDED(api->CheckDeviceMultiSampleType(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,D3DFMT_D24S8,TRUE,kind,nullptr)))smooth=kind;
    const UINT w=UINT(size.cx),h=UINT(size.cy);
    HRESULT ok=d->CreateRenderTarget(w,h,D3DFMT_X8R8G8B8,smooth,0,FALSE,&beside,nullptr);
    if(SUCCEEDED(ok))ok=d->CreateDepthStencilSurface(w,h,D3DFMT_D24S8,smooth,0,TRUE,&depth,nullptr);
    if(SUCCEEDED(ok))ok=d->CreateRenderTarget(w,h,D3DFMT_X8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&whole,nullptr);
    if(FAILED(ok))return fail("no room for it",ok);
    made=size;
    flow::note("The picture fills the window: %ld x %ld, %d samples",size.cx,size.cy,smooth==D3DMULTISAMPLE_NONE?1:int(smooth));
    return true;
}
/**
 * Where the game's screen is in the window, for matrices.
 *
 * Direct3D 9 counts pixels from their middle, both here and in the larger picture that is then shrunk. So the two would be
 * apart by a part of a pixel at the seam.
 * @param place  The game's place.
 * @param from   The part of its picture that is shown.
 * @param size   Size of the window.
 */
Lens lensFor(const RECT& place,const RECT& from,SIZE size){
    const double across=double(from.right-from.left),down=double(from.bottom-from.top),
        scale=std::max(1.,std::round(across/720)),                     // how many times larger the game's picture is
        x=across/double(place.right-place.left),y=down/double(place.bottom-place.top);
    Lens l;
    l.scaleX=720*scale/(x*size.cx);
    l.moveX=2*(place.left+(360*scale+.5)/x-.5)/size.cx-1;
    l.scaleY=1280*scale/(y*size.cy);
    l.moveY=1-2*(place.top+(640*scale+.5)/y-.5)/size.cy;
    return l;
}
/** Copies a picture to the graphics card. False when that does not work. */
bool upload(Uploaded& to,const unsigned* dots,int width,int height){
    auto* d=realDevice();
    if(!to.texture||to.width!=width||to.height!=height){
        to.texture.Reset();
        D3DPOOL pool=D3DPOOL_MANAGED;
        DWORD usage=0;
        flipMemory(pool,usage,true);
        if(FAILED(d->CreateTexture(UINT(width),UINT(height),1,usage,D3DFMT_A8R8G8B8,pool,&to.texture,nullptr)))return false;
        to.width=width;to.height=height;
    }
    D3DLOCKED_RECT r{};
    if(FAILED(to.texture->LockRect(0,&r,nullptr,D3DLOCK_DISCARD))&&FAILED(to.texture->LockRect(0,&r,nullptr,0)))return false;
    for(int y=0;y<height;++y)memcpy(static_cast<char*>(r.pBits)+y*r.Pitch,dots+ptrdiff_t(y)*width,size_t(width)*4);
    to.texture->UnlockRect(0);
    return true;
}
/** Draws the parts of the open page over everything, and the sprites over them, see Page::panes(). */
void drawParts(SIZE size){
    const auto& parts=pageParts();
    auto* d=realDevice();
    const D3DVIEWPORT9 all{0,0,DWORD(size.cx),DWORD(size.cy),0,1};
    const float unit=float(size.cy)/1280;
    d->SetRenderTarget(0,whole.Get());
    d->SetDepthStencilSurface(nullptr);
    d->SetViewport(&all);
    d->BeginScene();
    d->SetRenderState(D3DRS_ZENABLE,FALSE);
    d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);
    d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
    d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);
    d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    for(const auto s:{D3DTSS_COLOROP,D3DTSS_ALPHAOP})d->SetTextureStageState(0,s,D3DTOP_MODULATE);
    for(const auto s:{D3DTSS_COLORARG1,D3DTSS_ALPHAARG1})d->SetTextureStageState(0,s,D3DTA_TEXTURE);
    for(const auto s:{D3DTSS_COLORARG2,D3DTSS_ALPHAARG2})d->SetTextureStageState(0,s,D3DTA_DIFFUSE);
    for(const auto s:{D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV})d->SetSamplerState(0,s,D3DTADDRESS_CLAMP);
    struct Corner {float x,y,z,w;D3DCOLOR color;float u,v;};
    const auto quad=[&](IDirect3DTexture9* t,float x,float y,float w,float h,float alpha,bool smooth){
        const D3DCOLOR color=D3DCOLOR_ARGB(int(std::clamp(alpha,0.f,1.f)*255+.5f),255,255,255);
        x-=.5f;y-=.5f;
        const Corner corners[4]={{x,y,0,1,color,0,0},{x+w,y,0,1,color,1,0},{x,y+h,0,1,color,0,1},{x+w,y+h,0,1,color,1,1}};
        for(const auto s:{D3DSAMP_MINFILTER,D3DSAMP_MAGFILTER})d->SetSamplerState(0,s,smooth?D3DTEXF_LINEAR:D3DTEXF_POINT);
        d->SetTexture(0,t);
        d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
        d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,corners,sizeof(Corner));
    };
    // Pictures that are still shown keep their texture, and new ones take those that are left over.
    std::vector<Uploaded> now(parts.size());
    const auto take=[](auto fits){
        const auto at=std::find_if(partsOfPage.begin(),partsOfPage.end(),[&](auto& t){return t.texture&&fits(t);});
        return at==partsOfPage.end()?Uploaded{}:std::exchange(*at,{});
    };
    for(size_t i=0;i<parts.size();++i)now[i]=take([&](auto& t){return t.version==parts[i].version;});
    for(size_t i=0;i<parts.size();++i)if(auto& t=now[i];!t.texture){
        const auto& s=*parts[i].sheet;
        t=take([&](auto& o){return o.width==s.across()&&o.height==s.down();});
        t.version=upload(t,s.pixels(),s.across(),s.down())?parts[i].version:0;
    }
    partsOfPage=std::move(now);
    for(size_t i=0;i<parts.size();++i){
        const auto& p=parts[i];
        const auto& t=partsOfPage[i];
        const int across=p.sheet->across(),down=p.sheet->down();
        if(!t.version)continue;
        // Pixel by pixel, unless the window is larger than such pictures are made.
        const bool same=std::abs(p.h*unit-float(down))<1.5f;
        quad(t.texture.Get(),std::round(float(size.cx)/2+p.x*unit),std::round(p.y*unit),same?float(across):p.w*unit,same?float(down):p.h*unit,1,!same);
    }
    for(const auto& l:lateSprites()){
        auto& t=spritesOfPage[l.sprite];
        if(!t.texture&&!upload(t,l.sprite->dots.data(),l.sprite->width,l.sprite->height))continue;
        quad(t.texture.Get(),float(size.cx)/2+(l.x-l.w/2-360)*unit,(l.y-l.h/2)*unit,l.w*unit,l.h*unit,l.alpha,true);
    }
    d->SetTexture(0,nullptr);
    d->EndScene();
}
/** Draws what is beside a page of the PC edition: its background goes on, and the navigator stands at the edge of the window. */
void drawPage(const SceneRoom& room){
    auto* d=realDevice();
    const D3DVIEWPORT9 all{0,0,DWORD(room.size.cx),DWORD(room.size.cy),0,1};
    d->SetRenderTarget(0,whole.Get());
    d->SetDepthStencilSurface(nullptr);
    d->SetViewport(&all);
    d->BeginScene();
    const float unit=float(room.size.cy)/1280,wide=float(room.size.cx)/unit,from=float(room.place.left)/unit,to=float(room.place.right)/unit;
    Ribbons(d,unit).page(from,to,wide);
    int size=0;
    if(theme::figureWanted()&&!navigator){
        const auto& dots=theme::figure(size);
        D3DLOCKED_RECT r{};
        D3DPOOL pool=D3DPOOL_MANAGED;
        DWORD usage=0;
        flipMemory(pool,usage,true);
        if(!dots.empty()&&SUCCEEDED(d->CreateTexture(UINT(size),UINT(size),1,usage,D3DFMT_A8R8G8B8,pool,&navigator,nullptr))&&SUCCEEDED(navigator->LockRect(0,&r,nullptr,0))){
            for(int y=0;y<size;++y)memcpy(static_cast<char*>(r.pBits)+y*r.Pitch,&dots[size_t(y)*size_t(size)],size_t(size)*4);
            navigator->UnlockRect(0);
        }
    }
    HdFigure better;
    const float across=std::min(512*1.95f,(wide-to)*1.12f)*unit;       // as large as there is room for, and like in the game's menus not larger than twice
    const bool fine=theme::figureWanted()&&hdUses(HD_NAVIGATORS)&&findHdFigure("data/2d_boost/navigator/034_seine/base.dds",-1,0,across/512,better);
    if(theme::figureWanted()&&(navigator||fine)){
        struct Corner {float x,y,z,w,u,v;};
        const float right=float(room.size.cx)-.5f,low=float(room.size.cy)-.5f;
        const Corner corners[4]={{right-across,low-across,0,1,0,0},{right,low-across,0,1,1,0},{right-across,low,0,1,0,1},{right,low,0,1,1,1}};
        d->SetTexture(0,fine?better.body.texture:navigator.Get());
        for(const auto s:{D3DTSS_COLOROP,D3DTSS_ALPHAOP})d->SetTextureStageState(0,s,D3DTOP_SELECTARG1);
        for(const auto s:{D3DTSS_COLORARG1,D3DTSS_ALPHAARG1})d->SetTextureStageState(0,s,D3DTA_TEXTURE);
        for(const auto s:{D3DSAMP_MINFILTER,D3DSAMP_MAGFILTER})d->SetSamplerState(0,s,D3DTEXF_LINEAR);
        for(const auto s:{D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV})d->SetSamplerState(0,s,D3DTADDRESS_CLAMP);
        d->SetRenderState(D3DRS_SRCBLEND,fine?D3DBLEND_SRCALPHA:D3DBLEND_ONE);
        if(fine)setHdSampling(better.body.nearest);
        d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
        d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,corners,sizeof(Corner));
        d->SetTexture(0,nullptr);
    }
    d->EndScene();
}
/**
 * For tests: saves what is drawn beside a song, with the game's own place still empty (`<frame>-scene.bmp`), and what must never be
 * there, on black: track, notes and display as they would look beside the game (`<frame>-front.bmp`). With `wide.leak` that is
 * drawn into the picture, and a test has to notice it. `<frame>-calm.bmp` is the first one without sparks.
 */
void check(const SceneRoom& room,float part){
    auto* d=realDevice();
    char name[32];
    sprintf_s(name,"/%06d-",Tune()->frame);
    const auto folder=settingText("wide.folder",".")+name;
    captureWide((folder+"scene.bmp").c_str());
    const D3DVIEWPORT9 all{0,0,DWORD(room.size.cx),DWORD(room.size.cy),0,1};
    enum Kind {FRONT,CALM,LEAK,AGAIN}; // the last one is what is shown
    for(const auto kind:{FRONT,CALM,setting("wide.leak",0)?LEAK:AGAIN}){
        d->SetRenderTarget(0,beside.Get());
        d->SetDepthStencilSurface(depth.Get());
        d->SetViewport(&all);
        d->BeginScene();
        d->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0xff000000,1,0);
        if(kind!=FRONT)drawScene(room,part,kind!=CALM);
        d->Clear(0,nullptr,D3DCLEAR_ZBUFFER,0,1,0);
        if(kind==FRONT||kind==LEAK)playWide(1u<<PART_FRONT,room.lens,part);
        d->EndScene();
        d->StretchRect(beside.Get(),nullptr,whole.Get(),nullptr,D3DTEXF_NONE);
        if(kind==FRONT)captureWide((folder+"front.bmp").c_str());
        if(kind==CALM)captureWide((folder+"calm.bmp").c_str());
    }
}
/** Saves a surface as a `.bmp` file. */
bool save(IDirect3DSurface9* picture,const char* file){
    auto* d=realDevice();
    ComPtr<IDirect3DSurface9> copy;
    D3DSURFACE_DESC size{};
    D3DLOCKED_RECT from{};
    if(!picture||FAILED(picture->GetDesc(&size))||FAILED(d->CreateOffscreenPlainSurface(size.Width,size.Height,D3DFMT_X8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,nullptr))||
       FAILED(d->GetRenderTargetData(picture,copy.Get()))||FAILED(copy->LockRect(&from,nullptr,D3DLOCK_READONLY)))return false;
    const DWORD bytes=size.Width*size.Height*4;
    const BITMAPFILEHEADER head{0x4d42,DWORD(sizeof head+sizeof(BITMAPINFOHEADER)+bytes),0,0,sizeof head+sizeof(BITMAPINFOHEADER)};
    const BITMAPINFOHEADER info{sizeof info,LONG(size.Width),-LONG(size.Height),1,32,BI_RGB};
    FILE* out=fopen(file,"wb");
    if(out){
        fwrite(&head,sizeof head,1,out);fwrite(&info,sizeof info,1,out);
        for(UINT y=0;y<size.Height;++y)fwrite(static_cast<char*>(from.pBits)+y*from.Pitch,size_t(size.Width)*4,1,out);
        fclose(out);
    }
    copy->UnlockRect();
    return out!=nullptr;
}
}
bool wideOn(){return setting("picture.wide",0)!=0;}
void setWide(bool on){
    set("picture.wide",on);
    broken=false;
    tryAgain();
    if(flow::window)InvalidateRect(flow::window,nullptr,FALSE);
}
SIZE wideWindow(){
    if(const int w=setting("wide.width",0))return {w,std::max(1,setting("wide.height",1080))};
    RECT r{};
    if(!flow::noPicture&&!IsIconic(flow::window))GetClientRect(flow::window,&r);
    return {r.right,r.bottom};
}
bool wideWanted(){return wideOn()||linkShows();}
RECT widePlace(SIZE size){return linkShows()?linkOwnPlace(size):ownPlace(size);}
RECT ownPlace(SIZE size){
    const int w=std::max<int>(size.cx,1),h=std::max<int>(size.cy,1),width=std::min(w,h*720/1280),height=std::min(h,w*1280/720);
    return {(w-width)/2,(h-height)/2,(w-width)/2+width,(h-height)/2+height};
}
bool wideNow(){
    if(!wideWanted()||broken)return false;
    const SIZE size=wideWindow();
    return size.cy>=200&&ownPlace(size).left>=kLeast;
}
bool menusNow(){
    if(broken||flow::noPicture||!hdOn()||wideNow()||flow::hasTask("CGameMainTask")||flow::hasTask("CDemoPlayTask"))return false;
    const RECT place=widePlace(wideWindow());
    return place.bottom-place.top>=200;
}
bool wideShown(){return composed;}
IDirect3DSurface9* composeWide(IDirect3DSurface9* game,const RECT& from,float part){
    composed=false;
    const bool wide=wideNow();
    SIZE size=wideWindow();
    if(!wide){
        const RECT place=widePlace(size);
        size={place.right-place.left,place.bottom-place.top};
        if(!menusNow()||!hasMenus())return nullptr;
    }
    if(!make(size))return nullptr;
    LARGE_INTEGER rate,begun,done;
    QueryPerformanceFrequency(&rate);
    QueryPerformanceCounter(&begun);
    auto* d=realDevice();
    const RECT place=widePlace(size);
    const SceneRoom room{size,place,lensFor(place,from,size)};
    // While a song is held, what is beside it stands still too.
    const bool scene=hasScene();
    bool arranged=false;           // the menus fill the whole picture
    if(!scene&&hasMenus()&&menuShown==menuFrame())arranged=true;       // another picture of the same frame
    else if((scene&&(!sceneHeld()||!painted))||hasMenus()){
        const D3DVIEWPORT9 all{0,0,DWORD(size.cx),DWORD(size.cy),0,1};
        d->SetRenderTarget(0,beside.Get());
        d->SetDepthStencilSurface(depth.Get());
        d->SetViewport(&all);
        d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
        d->SetRenderState(D3DRS_STENCILENABLE,FALSE);
        d->BeginScene();
        d->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER|D3DCLEAR_STENCIL,0xff000000,1,0);
        bool good=true;
        if(scene)good=drawScene(room,part);
        else{
            hdFrame();
            arranged=paintMenus(size);
        }
        menuShown=arranged?menuFrame():-1;
        d->EndScene();
        if(!good){fail("drawing",0);return nullptr;}
        painted=true;
    }
    if(!wide&&!arranged)return nullptr;
    HRESULT h=scene||arranged?d->StretchRect(beside.Get(),nullptr,whole.Get(),nullptr,D3DTEXF_NONE):D3D_OK;
    if(!scene&&!arranged&&(panelOpen()||rushing())&&SUCCEEDED(h)){hdFrame();drawPage(room);}
    else if(!scene&&!arranged)for(const bool last:{false,true}){
        // Loading, and the page before a song: only background reaches the edges of the game's picture, so its outermost
        // pixels go on to the edges of the window.
        const LONG x=last?from.right-1:from.left;
        const RECT edge{x,from.top,x+1,from.bottom},side{last?place.right:0,place.top,last?size.cx:place.left,place.bottom};
        if(SUCCEEDED(h))h=d->StretchRect(game,&edge,whole.Get(),&side,D3DTEXF_LINEAR);
    }
    if(scene&&sceneHeld()&&SUCCEEDED(h))for(int i=0;i<tapeCalls();++i){ // the menu over a song darkens it, here too
        const auto call=tapeCall(i);
        if(!call.flat||call.picture||call.quads.size()!=1||call.right-call.left<720||call.bottom-call.top<1280)continue;
        const D3DVIEWPORT9 all{0,0,DWORD(size.cx),DWORD(size.cy),0,1};
        d->SetRenderTarget(0,whole.Get());
        d->SetDepthStencilSurface(nullptr);
        d->SetViewport(&all);
        d->BeginScene();
        Cover dark;
        std::fill(std::begin(dark.colors),std::end(dark.colors),D3DCOLOR_ARGB(int(call.quads[0].alpha*255+.5f),0,0,0));
        drawCover(dark,room);
        d->EndScene();
    }
    const bool same=from.right-from.left==place.right-place.left&&from.bottom-from.top==place.bottom-place.top;
    if(setting("wide.check",0)&&scene&&SUCCEEDED(h))check(room,part);
    RECT to=place;
    if(const int shift=setting("wide.shift",0)){to.left+=shift;to.right+=shift;} // for the test that has to notice it
    if(SUCCEEDED(h)&&!arranged)h=d->StretchRect(game,&from,whole.Get(),&to,same?D3DTEXF_POINT:D3DTEXF_LINEAR);
    if(FAILED(h)){fail("putting it together",h);return nullptr;}
    if(wide&&panelOpen()&&!pageParts().empty())drawParts(size);
    else if(!panelOpen()){partsOfPage.clear();spritesOfPage.clear();}
    if(linkShows())drawFriends(whole.Get(),size);
    QueryPerformanceCounter(&done);
    const double ms=double(done.QuadPart-begun.QuadPart)*1000/double(rate.QuadPart);
    ++pictures;scenes+=scene;
    took+=ms;longest=std::max(longest,ms);
    composed=true;
    return whole.Get();
}
void dropWide(){dropMenus();composed=false;beside.Reset();depth.Reset();whole.Reset();navigator.Reset();partsOfPage.clear();spritesOfPage.clear();made={};painted=false;menuShown=-1;}
bool captureWide(const char* file){return save(whole.Get(),file);}
bool captureUsual(IDirect3DSurface9* game,const RECT& from,const char* file){
    const RECT place=widePlace(wideWindow());
    const LONG w=place.right-place.left,h=place.bottom-place.top;
    ComPtr<IDirect3DSurface9> shown;
    if(FAILED(realDevice()->CreateRenderTarget(UINT(w),UINT(h),D3DFMT_X8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&shown,nullptr)))return false;
    const bool same=from.right-from.left==w&&from.bottom-from.top==h;
    return SUCCEEDED(realDevice()->StretchRect(game,&from,shown.Get(),nullptr,same?D3DTEXF_POINT:D3DTEXF_LINEAR))&&save(shown.Get(),file);
}
void wideTotals(){
    if(!pictures)return;
    flow::note("Pictures for the whole window: %d, %d of them with a song, %.2f ms each, %.1f at most",pictures,scenes,took/pictures,longest);
    sceneTotals();
    menuTotals();
}
}
