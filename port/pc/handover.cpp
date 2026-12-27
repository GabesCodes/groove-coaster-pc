/**
 * @file
 * Hands pictures from program to program, see `handover.hpp`.
 */
#include "handover.hpp"
#include "copy.hpp"
#include "flip.hpp"
#include "recorder.hpp"
#include "store.hpp"
#include "tape.hpp"
#include "../../decomp/src/tune.h"
using Microsoft::WRL::ComPtr;

namespace pc {
namespace {
// ---- in the copy
ComPtr<IDirect3DTexture9> made[kPictures]; ///< The places, on the graphics card.
ComPtr<IDirect3DSurface9> small_,  ///< With pixels: the picture in the size that is wanted,
    read;                          ///< and in memory.
ComPtr<IDirect3DQuery9> done;      ///< Says when #waits is finished.
SIZE size{};                       ///< Their size.
bool sharing=false;                ///< They are textures that other programs can open.
int waits=-1,                      ///< The one that the graphics card may still be drawing. -1 for none.
    given=0,                       ///< Pictures so far.
    left=0;                        ///< Those that were left out, because the graphics card was not done with the one before.
bool failed=false;                 ///< It does not work.
LONG drawing=-1;                   ///< The frame that #waits shows.
/** Makes the places. */
bool make(Board& b,SIZE want){
    if(size.cx==want.cx&&size.cy==want.cy&&(sharing?!!made[0]:!!small_))return true;
    closeHandOver();
    auto* d=realDevice();
    HRESULT h=S_OK;
    sharing=deviceShares()&&!b.pixels;
    if(sharing){
        // The graphics card shall draw the running game first.
        ComPtr<IDirect3DDevice9Ex> ex;
        if(SUCCEEDED(d->QueryInterface(IID_PPV_ARGS(&ex)))&&FAILED(ex->SetGPUThreadPriority(-7)))flow::note("The graphics card does not know which picture comes first");
        for(int i=0;i<kPictures&&SUCCEEDED(h);++i){
            HANDLE handle=nullptr;
            h=d->CreateTexture(UINT(want.cx),UINT(want.cy),1,D3DUSAGE_RENDERTARGET,D3DFMT_X8R8G8B8,D3DPOOL_DEFAULT,&made[i],&handle);
            InterlockedExchange(&b.handles[i],LONG(LONG_PTR(handle)));
        }
        if(SUCCEEDED(h))h=d->CreateQuery(D3DQUERYTYPE_EVENT,&done);
    }else{
        if(want.cx*want.cy>kPixelsMost)h=E_OUTOFMEMORY;
        if(SUCCEEDED(h))h=d->CreateRenderTarget(UINT(want.cx),UINT(want.cy),D3DFMT_X8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&small_,nullptr);
        if(SUCCEEDED(h))h=d->CreateOffscreenPlainSurface(UINT(want.cx),UINT(want.cy),D3DFMT_X8R8G8B8,D3DPOOL_SYSTEMMEM,&read,nullptr);
    }
    if(FAILED(h)){flow::note("No room for pictures of %ld x %ld: %08x",want.cx,want.cy,unsigned(h));failed=true;return false;}
    size=want;
    for(auto& s:b.shows)InterlockedExchange(&s,-1);
    InterlockedExchange(&b.madeWidth,want.cx);InterlockedExchange(&b.madeHeight,want.cy);
    InterlockedExchange(&b.shared,sharing);
    InterlockedIncrement(&b.made);
    flow::note("Pictures of %ld x %ld go %s",want.cx,want.cy,sharing?"over the graphics card":"through memory");
    return true;
}
/** A picture is finished: from now on it can be looked at. */
void publish(Board& b,int n,LONG frame){
    MemoryBarrier();
    InterlockedExchange(&b.shows[n],frame);
    ++given;
}
/** The place for the next picture: an empty one, or the one with the oldest picture, but never the one that is looked at. */
int freePlace(Board& b){
    int n=-1;
    for(int i=0;i<kPictures;++i)if(i!=b.inUse&&i!=waits&&(n<0||b.shows[i]<b.shows[n]))n=i;
    // Taken back first. Whoever has just chosen it sees that and chooses again, see FriendPictures::look().
    InterlockedExchange(&b.shows[n],-1);
    return n==b.inUse?-1:n;
}
/** The memory for pixels. */
BYTE* pixelRoom(){
    static BYTE* room=[]{
        const auto name=pixelsName(copyName());
        const HANDLE map=OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,name.c_str());
        return map?static_cast<BYTE*>(MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,0)):nullptr;
    }();
    return room;
}
}
std::wstring pixelsName(const std::wstring& board){return board+L"-pixels";}
void handOver(IDirect3DSurface9* picture,const RECT& part){
    auto* b=copyBoard();
    if(!b||failed||!picture||b->width<1||b->height<1)return;
    auto* d=realDevice();
    if(!make(*b,{b->width,b->height}))return;
    if(sharing&&waits>=0){         // the last one first
        // This program works ahead and has the time to wait. Only when the card has far too much to do, a picture is left out.
        const ULONGLONG from=GetTickCount64();
        while(done->GetData(nullptr,0,D3DGETDATA_FLUSH)==S_FALSE){
            if(GetTickCount64()-from>50){++left;return;}
            Sleep(1);
        }
        publish(*b,std::exchange(waits,-1),drawing);
    }
    const int n=freePlace(*b);
    if(n<0){++left;return;}
    drawing=Tune()->frame;
    ComPtr<IDirect3DSurface9> to;
    if(sharing)made[n]->GetSurfaceLevel(0,&to);else to=small_;
    const bool same=part.right-part.left==size.cx&&part.bottom-part.top==size.cy;
    HRESULT h=d->StretchRect(picture,&part,to.Get(),nullptr,same?D3DTEXF_POINT:D3DTEXF_LINEAR);
    if(sharing){
        if(SUCCEEDED(h))h=done->Issue(D3DISSUE_END);
        if(SUCCEEDED(h)){
            waits=n;
            if(done->GetData(nullptr,0,D3DGETDATA_FLUSH)==S_OK)publish(*b,std::exchange(waits,-1),drawing);
        }
    }else{
        D3DLOCKED_RECT from{};
        auto* room=pixelRoom();
        if(!room)h=E_POINTER;
        if(SUCCEEDED(h))h=d->GetRenderTargetData(small_.Get(),read.Get());
        if(SUCCEEDED(h))h=read->LockRect(&from,nullptr,D3DLOCK_READONLY);
        if(SUCCEEDED(h)){
            auto* rows=room+size_t(n)*kPixelsMost*4;
            for(LONG y=0;y<size.cy;++y)memcpy(rows+size_t(y)*size.cx*4,static_cast<char*>(from.pBits)+y*from.Pitch,size_t(size.cx)*4);
            read->UnlockRect();
            publish(*b,n,drawing);
        }
    }
    if(FAILED(h)){flow::note("Pictures cannot be handed over: %08x",unsigned(h));failed=true;}
}
void finishHandOver(){             // for the last picture of a song, and when nothing new is drawn for a while
    auto* b=copyBoard();
    if(b&&waits>=0&&done&&done->GetData(nullptr,0,D3DGETDATA_FLUSH)==S_OK)publish(*b,std::exchange(waits,-1),drawing);
}
void closeHandOver(){
    for(auto& m:made)m.Reset();
    small_.Reset();read.Reset();done.Reset();
    size={};waits=-1;
}
void forgetHandOver(){
    waits=-1;
    if(auto* b=copyBoard())for(auto& s:b->shows)InterlockedExchange(&s,-1);
}
void handOverTotals(){if(given||left)flow::note("Pictures handed over: %d, %d left out because the graphics card was busy",given,left);}

FriendPictures::FriendPictures(const std::wstring& board){
    const auto name=pixelsName(board);
    map=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,DWORD(kPictures*kPixelsMost*4),name.c_str());
    if(map)pixels=static_cast<const BYTE*>(MapViewOfFile(map,FILE_MAP_READ,0,0,0));
}
FriendPictures::~FriendPictures(){
    for(auto& p:places)p.Reset();
    if(pixels)UnmapViewOfFile(pixels);
    if(map)CloseHandle(map);
}
void FriendPictures::drop(Board& b){
    for(auto& p:places)p.Reset();
    passing.Reset();
    made=0;now=-1;frame=-1;
    InterlockedExchange(&b.inUse,-1);
}
ComPtr<IDirect3DSurface9> FriendPictures::look(Board& b,LONG want,LONG oldest){
    ComPtr<IDirect3DSurface9> out;
    auto* d=realDevice();
    if(!d||!b.made)return out;
    if(made!=b.made){              // another size
        drop(b);
        width=b.madeWidth;height=b.madeHeight;
        MemoryBarrier();
        const LONG set=b.made;
        HRESULT h=S_OK;
        if(b.shared){
            for(int i=0;i<kPictures&&SUCCEEDED(h);++i){
                HANDLE handle=HANDLE(LONG_PTR(b.handles[i]));
                h=d->CreateTexture(UINT(width),UINT(height),1,D3DUSAGE_RENDERTARGET,D3DFMT_X8R8G8B8,D3DPOOL_DEFAULT,&places[i],&handle);
            }
        }else{
            h=width*height>kPixelsMost||!pixels?E_FAIL:d->CreateTexture(UINT(width),UINT(height),1,D3DUSAGE_RENDERTARGET,D3DFMT_X8R8G8B8,D3DPOOL_DEFAULT,&places[0],nullptr);
            if(SUCCEEDED(h))h=d->CreateOffscreenPlainSurface(UINT(width),UINT(height),D3DFMT_X8R8G8B8,D3DPOOL_SYSTEMMEM,&passing,nullptr);
        }
        made=set;
        if(FAILED(h)){flow::note("The pictures of a copy cannot be opened: %08x",unsigned(h));for(auto& p:places)p.Reset();}
    }
    if(!places[0])return out;
    // Says which one it takes, and looks whether that is still there then. So the copy never draws into it.
    LONG n=-1,at=-1;
    for(int tries=0;tries<20;++tries){
        n=at=-1;
        for(int i=0;i<kPictures;++i)if(const LONG s=b.shows[i];s>=oldest&&s<=want&&s>at){n=i;at=s;}
        if(n<0)return out;
        InterlockedExchange(&b.inUse,n);
        MemoryBarrier();
        if(b.shows[n]==at)break;
        n=-1;
    }
    if(n<0)return out;
    if(b.shared){
        if(at!=frame)++count;
        now=n;frame=at;
        places[n]->GetSurfaceLevel(0,&out);
        return out;
    }
    places[0]->GetSurfaceLevel(0,&out);
    if(n==now&&at==frame)return out;
    D3DLOCKED_RECT to{};
    if(SUCCEEDED(passing->LockRect(&to,nullptr,0))){
        const auto* rows=pixels+size_t(n)*kPixelsMost*4;
        for(LONG y=0;y<height;++y)memcpy(static_cast<char*>(to.pBits)+y*to.Pitch,rows+size_t(y)*width*4,size_t(width)*4);
        passing->UnlockRect();
        d->UpdateSurface(passing.Get(),nullptr,out.Get(),nullptr);
        now=n;frame=at;++count;
    }
    return out;
}
}
