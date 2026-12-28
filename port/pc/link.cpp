/**
 * @file
 * Friends beside the own song, see `link.hpp`.
 */
#include "link.hpp"
#include "board.hpp"
#include "copy.hpp"
#include "flip.hpp"
#include "handover.hpp"
#include "lobby.hpp"
#include "pages.hpp"
#include "recorder.hpp"
#include "room.hpp"
#include "store.hpp"
#include "tape.hpp"
#include "wide.hpp"
#include "../../decomp/src/tune.h"
#include <objidl.h>
#include <wrl/client.h>
namespace Gdiplus{using std::max;using std::min;}
#include <gdiplus.h>
#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <memory>
#undef timeGetTime
#undef GetTickCount
using Microsoft::WRL::ComPtr;

namespace pc {
namespace {
constexpr int kBehindMost=150;      ///< Frames that a friend is shown behind the own song at most, 2.5 seconds.
constexpr unsigned kTint[kFriendsMost+1]={0xff39d5e8,0xffff7fb4,0xffffc93c,0xff8fe36b}; ///< Colors of the players 1 to 4.
/** A friend, or whoever stands in for him. */
struct Friend {
    // ---- his copy
    HANDLE map=nullptr,            ///< The memory of #board.
        process=nullptr;           ///< The program.
    Board* board=nullptr;          ///< What both write and read. NULL without a copy.
    std::unique_ptr<FriendPictures> pictures; ///< His pictures.
    int scale=0;                   ///< Picture scale that the copy was started with.
    // ---- his play
    std::vector<char> stream;      ///< The bytes.
    PlayReader play;               ///< The same, understood. For the rival view.
    bool demo=false;               ///< There is no play, the demo player stands in.
    int seat=-1;                   ///< His seat in the room, see `room.hpp`. -1 when a recorded play stands in.
    size_t given=0;                ///< Bytes of his stream that #play and #board have.
    int behind=0,                  ///< So many frames he is shown behind the own song.
        calm=0,                    ///< Frames since that was too little.
        spare=0;                   ///< The least that it was too much meanwhile, in frames.
    // ---- how it went
    long long late=0,              ///< Sum of the frames that his picture was behind the own one.
        looks=0;                   ///< How often that was looked at.
    int taken=0,                   ///< Pictures of copies that have ended, see FriendPictures::taken().
        wrong=0,                   ///< Their Board::wrong.
        right=0,                   ///< Their Board::right.
        furthest=0,                ///< The most that #behind was.
        most=0,                    ///< The most frames.
        without=0;                 ///< Pictures of the window without one of him.
};
std::array<Friend,kFriendsMost> friends; ///< The first #count are there.
int count=0;                       ///< How many the player wants.
HANDLE job=nullptr;                ///< Ends the copies with this program, however that ends.
bool song=false,                   ///< A song with friends is there, from its loading to its end.
    begun=false;                   ///< Its first frame has come.
LinkView viewOfSong=LINK_SPLIT;    ///< linkView() when #song began. It stays, so that nothing moves in the middle of a song.
bool simpler=false;                ///< See simplerFriends(). For this song.
int last=0,                        ///< The song's frame that was seen last.
    orders=0;                      ///< Counts the songs for the boards.
double took=0,                     ///< Milliseconds for drawFriends().
    longest=0;                     ///< The most for one.
int drawn=0;                       ///< How often it was called.

/** The largest picture of the game that fits into a room. */
SIZE inside(double w,double h){const double by=std::min(w/720,h/1280);return {LONG(720*by),LONG(1280*by)};}
/** Name of a board. The number of this process is at the end, so the copy can see when it is gone. */
std::wstring boardName(int n){return L"Local\\gc471-link-"+std::to_wstring(n)+L"-"+std::to_wstring(GetCurrentProcessId());}
/** Whether pictures can go over the graphics card. */
bool overCard(){return deviceShares()&&!setting("link.pixels",0);}
/** Picture scale of the copies: 1 is the game's own 720 x 1280 pixels, 2 is drawn finer and then made smaller. */
int copyScale(){return setting("link.sharp",0)&&overCard()?2:1;}
/** Makes #job, once. Whatever belongs to it ends with this program. */
bool holdTogether(){
    if(!job){
        job=CreateJobObjectW(nullptr,nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit{};
        limit.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if(job)SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limit,sizeof limit);
    }
    return job!=nullptr;
}
/** Starts a copy. */
bool startCopy(int n){
    auto& f=friends[size_t(n)];
    const auto name=boardName(n);
    if(!f.board){
        f.map=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Board),name.c_str());
        if(f.map)f.board=static_cast<Board*>(MapViewOfFile(f.map,FILE_MAP_ALL_ACCESS,0,0,0));
        if(!f.board){flow::note("No memory for a copy: %lu",GetLastError());return false;}
        f.pictures=std::make_unique<FriendPictures>(name);
    }
    holdTogether();
    auto& b=*f.board;
    f.pictures->drop(b);
    memset(&b,0,sizeof b);
    b.size=sizeof b;b.frame=-1;b.inUse=-1;
    for(auto& s:b.shows)s=-1;
    MemoryBarrier();
    b.mark=kBoardMark;
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr,exe,MAX_PATH);
    f.scale=copyScale();
    // A folder of its own: it has a log and settings, and never touches the player's card.
    const auto folder=(playFolder().parent_path()/L"link"/std::to_wstring(n+1)).wstring();
    std::wstring line=L"\""+std::wstring(exe)+L"\" --copy \""+name+L"\" --profile \""+folder+L"\" --set picture.modern="+(overCard()?L"1":L"0")+
        L" --set picture.scale="+std::to_wstring(f.scale)+L" --set picture.smooth=0 --set picture.wide=0 --set hd.mode=0"
        L" --set test.seed="+std::to_wstring(setting("test.seed",0));      // the sparks of a hit fly by chance, but not in tests
    STARTUPINFOW s{};
    s.cb=sizeof s;
    PROCESS_INFORMATION p{};
    if(!CreateProcessW(nullptr,line.data(),nullptr,nullptr,FALSE,BELOW_NORMAL_PRIORITY_CLASS|CREATE_SUSPENDED,nullptr,nullptr,&s,&p)){
        flow::note("A copy does not start: %lu",GetLastError());
        return false;
    }
    if(job)AssignProcessToJobObject(job,p.hProcess);
    ResumeThread(p.hThread);
    CloseHandle(p.hThread);
    if(f.process)CloseHandle(f.process);
    f.process=p.hProcess;
    return true;
}
/** Whether a copy runs. */
bool alive(const Friend& f){return f.process&&WaitForSingleObject(f.process,0)==WAIT_TIMEOUT;}
/** Ends a copy. */
void endCopy(Friend& f){
    if(f.pictures)f.taken+=f.pictures->taken();
    if(f.board){f.wrong+=int(f.board->wrong);f.right+=int(f.board->right);}
    f.pictures.reset();
    if(f.process){TerminateProcess(f.process,0);CloseHandle(f.process);}   // it has nothing to save
    if(f.board)UnmapViewOfFile(f.board);
    if(f.map)CloseHandle(f.map);
    f.process=f.map=nullptr;f.board=nullptr;
}
/** Has as many copies run as are wanted, and with the picture scale that is wanted. Not during a song. */
void keepCopies(){
    static ULONGLONG next=0;
    const int want=linkView()==LINK_SPLIT&&(!flow::noPicture||setting("link.blind",0))?count:0;
    for(int n=0;n<kFriendsMost;++n){
        auto& f=friends[size_t(n)];
        if(n>=want){if(f.board)endCopy(f);continue;}
        if(alive(f)&&f.scale==copyScale())continue;
        if(f.process&&alive(f))endCopy(f);
        else if(f.process){        // it has ended by itself. Not again and again
            if(GetTickCount64()<next)continue;
            next=GetTickCount64()+10000;
            flow::note("Copy %d has ended, another one starts",n+1);
        }
        startCopy(n);
    }
}
/** Chooses who stands in: the player's own recorded plays of the song, the newest first. */
void choose(){
    std::vector<KeptPlay> all;
    for(auto& k:keptPlays())if(k.head.song==Options()->stageId&&k.end.frames>600)all.push_back(k);
    // For tests: these files, in this order.
    if(const auto list=settingText("link.files","");!list.empty()){
        all.clear();
        for(size_t from=0;from<=list.size();){
            const auto to=std::min(list.find('|',from),list.size());
            const auto name=list.substr(from,to-from);
            all.push_back({std::filesystem::path(std::u8string(name.begin(),name.end())),{},{}});
            from=to+1;
        }
    }
    const auto live=matchFriends();
    for(int n=0;n<count;++n){
        auto& f=friends[size_t(n)];
        f.stream.clear();f.play=PlayReader();
        f.seat=n<int(live.size())?live[size_t(n)]:-1;
        f.given=0;f.behind=std::clamp(setting("link.behind",10),0,120);f.calm=0;f.spare=0;
        if(f.seat>=0){f.demo=false;continue;}                          // his play is still to come
        f.demo=all.empty()||!readPlay(all[size_t(n)%all.size()].file,f.play);
        if(f.demo)continue;
        std::ifstream in(all[size_t(n)%all.size()].file,std::ios::binary);
        f.stream.assign(std::istreambuf_iterator<char>(in),{});
        if(f.stream.size()>size_t(kStreamRoom))f.demo=true;
    }
}
/** Tells a copy which song it is. */
void order(Friend& f){
    if(!f.board)return;
    auto& b=*f.board;
    f.pictures->drop(b);
    InterlockedExchange(&b.frame,-1);
    InterlockedExchange(&b.behind,f.behind);
    InterlockedExchange(&b.pixels,!overCard());
    InterlockedExchange(&b.complete,0);InterlockedExchange(&b.written,0);
    b.demo=f.demo;b.song=Options()->stageId;b.difficulty=Options()->difficulty;
    if(!f.demo)memcpy(const_cast<BYTE*>(b.stream),f.stream.data(),f.stream.size());
    MemoryBarrier();
    InterlockedExchange(&b.written,f.demo?0:LONG(f.stream.size()));
    InterlockedExchange(&b.complete,f.seat<0);
    InterlockedExchange(&b.order,orders);
}
/** The size that a friend's picture shall have. */
SIZE pictureSize(const RECT& r){
    SIZE s{r.right-r.left,r.bottom-r.top};
    if(copyScale()==1&&s.cy>1280)s={720,1280};                         // there is nothing more in it
    if(!overCard()&&s.cx*s.cy>kPixelsMost)s=inside(720,1280);
    return s;
}

// ---- drawing
/** A picture of ours on the graphics card. */
struct Plate {
    ComPtr<IDirect3DTexture9> texture; ///< The picture.
    float width=0,                 ///< Its size in pixels.
        height=0;                  ///< See #width.
};
Plate tags[kFriendsMost],          ///< "2P" and so on. In the rival view the whole card without its numbers.
    figures;                       ///< The digits 0 to 9 and a comma, side by side.
float tagUnit=0;                   ///< Pixels for one of 1/1080 of the window's height, for which they were made.
LinkView tagView=LINK_SPLIT;       ///< And the view.
int tagOrder=0;                    ///< And the song.
/** A corner. */
struct Corner {float x,y,z,w;D3DCOLOR color;float u,v;};
/** Makes a picture with GDI+. */
template<class Draw> void paint(Plate& to,int w,int h,const Draw& draw){
    std::vector<unsigned> dots(size_t(w)*h);
    {
        Gdiplus::Bitmap room(w,h,w*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(dots.data()));
        Gdiplus::Graphics g(&room);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        draw(g);
    }
    to={};
    D3DPOOL pool=D3DPOOL_MANAGED;
    DWORD usage=0;
    flipMemory(pool,usage,true);
    D3DLOCKED_RECT r{};
    if(FAILED(realDevice()->CreateTexture(UINT(w),UINT(h),1,usage,D3DFMT_A8R8G8B8,pool,&to.texture,nullptr))||FAILED(to.texture->LockRect(0,&r,nullptr,0)))return;
    for(int y=0;y<h;++y)memcpy(static_cast<char*>(r.pBits)+y*r.Pitch,&dots[size_t(y)*w],size_t(w)*4);
    to.texture->UnlockRect(0);
    to.width=float(w);to.height=float(h);
}
/** Writes a line with GDI+. */
void write(Gdiplus::Graphics& g,const std::wstring& text,float x,float y,float size,unsigned color,bool bold,Gdiplus::StringAlignment side=Gdiplus::StringAlignmentNear,float width=2000){
    const bool far_=std::any_of(text.begin(),text.end(),[](wchar_t c){return c>=0x2e80;});
    Gdiplus::FontFamily family(far_?L"Yu Gothic UI":L"Segoe UI");
    Gdiplus::Font font(family.IsAvailable()?&family:Gdiplus::FontFamily::GenericSansSerif(),size,bold?Gdiplus::FontStyleBold:Gdiplus::FontStyleRegular,Gdiplus::UnitPixel);
    Gdiplus::StringFormat f(Gdiplus::StringFormat::GenericTypographic());
    f.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    f.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    f.SetAlignment(side);
    Gdiplus::SolidBrush brush{Gdiplus::Color(color)};
    g.DrawString(text.c_str(),-1,&font,Gdiplus::RectF(side==Gdiplus::StringAlignmentFar?x-width:x,y,width,size*1.6f),&f,&brush);
}
/** The slanting sign with the player's number, as on the cards of the menus. */
void sign(Gdiplus::Graphics& g,int player,float x,float y,float w,float h){
    const float slant=h*.28f;
    const Gdiplus::PointF corners[]={{x+slant,y},{x+w,y},{x+w-slant,y+h},{x,y+h}};
    Gdiplus::SolidBrush fill{Gdiplus::Color((kTint[player]&0xffffff)|0xe6000000)};
    Gdiplus::Pen edge(Gdiplus::Color(0xffffffff),std::max(1.f,h/22));
    g.FillPolygon(&fill,corners,4);
    g.DrawPolygon(&edge,corners,4);
    write(g,std::to_wstring(player+1)+L"P",x+w/2-w,y+h*.06f,h*.66f,0xffffffff,true,Gdiplus::StringAlignmentCenter,w*2);
}
/** A friend's name. */
std::wstring nameOf(const Friend& f){
    if(f.demo)return L"Demo player";
    wchar_t out[40]{};
    const auto& name=f.seat>=0?roomPlayer(f.seat).name:f.play.head().name;
    MultiByteToWideChar(932,0,name.data(),int(name.size()),out,39);
    return *out?out:L"Guest";
}
/** His chart. */
std::wstring chartOf(const Friend& f){
    static const wchar_t* const names[]={L"SIMPLE",L"NORMAL",L"HARD",L"EXTRA"};
    return names[std::clamp(f.demo?Options()->difficulty:f.seat>=0?roomPlayer(f.seat).state.difficulty:f.play.head().difficulty,0,3)];
}
constexpr float kCardWide=430,     ///< Size of a card of the rival view, in units.
    kCardHigh=170;                 ///< See #kCardWide.
constexpr int kLost=90;            ///< Frames after which a friend's last picture is no longer shown.
/** The icon of a friend's avatar, see avatarIcon(). */
std::unique_ptr<Gdiplus::Bitmap> avatarOf(const Friend& f);
/** Makes the pictures for this song and this window. */
void makePlates(float unit){
    const auto view=simpler?LINK_RIVAL:linkView();
    if(tagUnit==unit&&tagView==view&&tagOrder==orders&&tags[0].texture)return;
    tagUnit=unit;tagView=view;tagOrder=orders;
    for(int n=0;n<count;++n){
        const auto& f=friends[size_t(n)];
        if(tagView==LINK_SPLIT)paint(tags[n],int(84*unit)+2,int(44*unit)+2,[&](Gdiplus::Graphics& g){sign(g,n+1,1,1,82*unit,42*unit);});
        else paint(tags[n],int(kCardWide*unit)+2,int(kCardHigh*unit)+2,[&](Gdiplus::Graphics& g){
            const float w=kCardWide*unit,h=kCardHigh*unit;
            Gdiplus::LinearGradientBrush glass(Gdiplus::PointF(0,0),Gdiplus::PointF(w,0),Gdiplus::Color(0xd0341a78),Gdiplus::Color(0xa0803a9a));
            Gdiplus::Pen edge(Gdiplus::Color(0xe6ffffff),std::max(1.f,1.6f*unit));
            g.FillRectangle(&glass,1.f,1.f,w-2,h-2);
            g.DrawRectangle(&edge,1.f,1.f,w-2,h-2);
            sign(g,n+1,14*unit,14*unit,92*unit,46*unit);
            if(const auto icon=avatarOf(f)){
                g.SetInterpolationMode(Gdiplus::InterpolationModeNearestNeighbor);
                g.DrawImage(icon.get(),Gdiplus::RectF(114*unit,14*unit,46*unit,46*unit),0,0,60,60,Gdiplus::UnitPixel);
            }
            write(g,nameOf(f),170*unit,12*unit,34*unit,0xffffffff,true,Gdiplus::StringAlignmentNear,150*unit);
            write(g,chartOf(f),w-16*unit,22*unit,20*unit,0xffffe27a,true,Gdiplus::StringAlignmentFar,110*unit);
            write(g,L"SCORE",16*unit,84*unit,18*unit,0xffeee8ff,false);
            write(g,L"CHAIN",16*unit,130*unit,18*unit,0xffeee8ff,false);
        });
    }
    if(tagView==LINK_RIVAL)paint(figures,int(24*unit)*11,int(44*unit),[&](Gdiplus::Graphics& g){
        for(int i=0;i<11;++i)write(g,i<10?std::to_wstring(i):L",",float(int(24*unit)*i),0,38*unit,0xffffffff,true,Gdiplus::StringAlignmentCenter,float(int(24*unit)));
    });
}
/** Draws a rectangle of a picture, or a plain one. */
void quad(IDirect3DTexture9* t,float x,float y,float w,float h,D3DCOLOR color=0xffffffff,float u0=0,float u1=1){
    auto* d=realDevice();
    const Corner corners[4]={{x-.5f,y-.5f,0,1,color,u0,0},{x+w-.5f,y-.5f,0,1,color,u1,0},{x-.5f,y+h-.5f,0,1,color,u0,1},{x+w-.5f,y+h-.5f,0,1,color,u1,1}};
    d->SetTexture(0,t);
    const DWORD from=t?D3DTOP_MODULATE:D3DTOP_SELECTARG2;
    d->SetTextureStageState(0,D3DTSS_COLOROP,from);d->SetTextureStageState(0,D3DTSS_ALPHAOP,from);
    d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,corners,sizeof(Corner));
}
/** Writes a number, its right end at a place. */
void digits(unsigned n,float right,float y,float by=1){
    auto text=std::to_string(n);
    for(int i=int(text.size())-3;i>0;i-=3)text.insert(size_t(i),1,',');
    const float cell=figures.width/11;
    for(size_t i=text.size();i-->0;){
        const int k=text[i]==','?10:text[i]-'0';
        const float w=cell*by*(k==10?.55f:1.f),cut=k==10?.225f:0.f;
        right-=w;
        quad(figures.texture.Get(),right,y,w,figures.height*by,0xffffffff,(float(k)+cut)/11,(float(k)+1-cut)/11);
    }
}
/** Begins to draw flat pictures of ours. */
void flatStates(IDirect3DSurface9* to,SIZE size){
    auto* d=realDevice();
    const D3DVIEWPORT9 all{0,0,DWORD(size.cx),DWORD(size.cy),0,1};
    d->SetRenderTarget(0,to);
    d->SetDepthStencilSurface(nullptr);
    d->SetViewport(&all);
    d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);
    const std::pair<D3DRENDERSTATETYPE,DWORD> states[]={{D3DRS_ALPHABLENDENABLE,TRUE},{D3DRS_SRCBLEND,D3DBLEND_ONE},{D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA},{D3DRS_BLENDOP,D3DBLENDOP_ADD},
        {D3DRS_ALPHATESTENABLE,FALSE},{D3DRS_ZENABLE,FALSE},{D3DRS_CULLMODE,D3DCULL_NONE},{D3DRS_LIGHTING,FALSE},{D3DRS_FOGENABLE,FALSE},{D3DRS_SCISSORTESTENABLE,FALSE},
        {D3DRS_STENCILENABLE,FALSE},{D3DRS_COLORWRITEENABLE,15}};
    for(auto& [s,v]:states)d->SetRenderState(s,v);
    const std::pair<D3DTEXTURESTAGESTATETYPE,DWORD> stage[]={{D3DTSS_COLORARG1,D3DTA_TEXTURE},{D3DTSS_COLORARG2,D3DTA_DIFFUSE},{D3DTSS_ALPHAARG1,D3DTA_TEXTURE},{D3DTSS_ALPHAARG2,D3DTA_DIFFUSE}};
    for(auto& [s,v]:stage)d->SetTextureStageState(0,s,v);
    d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);d->SetTextureStageState(1,D3DTSS_ALPHAOP,D3DTOP_DISABLE);
    for(const auto s:{D3DSAMP_MINFILTER,D3DSAMP_MAGFILTER})d->SetSamplerState(0,s,D3DTEXF_LINEAR);
    d->SetSamplerState(0,D3DSAMP_MIPFILTER,D3DTEXF_NONE);
    for(const auto s:{D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV})d->SetSamplerState(0,s,D3DTADDRESS_CLAMP);
    d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
}
/** The clock in milliseconds. */
double now(){LARGE_INTEGER f,t;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&t);return double(t.QuadPart)*1000/double(f.QuadPart);}
/** How many recorded plays the player wants beside him. */
int wantedFriends(){return std::clamp(setting("link.friends",1),1,kFriendsMost);}
/** How many friends there will be in the next song. The copies start as soon as somebody is in the room. */
int friendsNow(){
    if(matchOn())return int(matchFriends().size());
    if(inRoom())return std::clamp(roomPlayers()-1,0,kFriendsMost);
    return linkOn()?wantedFriends():0;
}
/**
 * Gives a friend's play to his copy as it arrives, and decides how far behind the own song he is shown.
 *
 * He has to be so far behind that what he presses is always there in time. So his picture stands still for a moment when it is not, and
 * comes closer again, little by little, after five seconds with something to spare.
 */
void feed(Friend& f,int frame){
    const auto& p=roomPlayer(f.seat);
    if(p.playRound!=matchRound())return;
    if(const size_t size=p.stream.size();size>f.given){
        f.play.feed(p.stream.data()+f.given,size-f.given);
        if(f.board){
            memcpy(const_cast<BYTE*>(f.board->stream)+f.given,p.stream.data()+f.given,size-f.given);
            MemoryBarrier();
            InterlockedExchange(&f.board->written,LONG(size));
        }
        f.given=size;
    }
    if(f.play.state()==PlayReader::WAITING)return;
    const int least=std::clamp(setting("link.behind",10),0,120),ahead=f.play.known()==0x7fffffff?1000:f.play.known()-(frame-f.behind+kAhead+1);
    if(ahead<0){
        f.calm=0;f.spare=1000;
        if(f.behind<kBehindMost)++f.behind;                            // the own song goes on by one frame, he does not
    }else{
        f.spare=std::min(f.spare,ahead);
        if(++f.calm>=300){
            if(f.spare>3)f.behind=std::max(least,f.behind-std::max(1,(f.spare-3)/6)); // after a long gap faster
            f.calm=270;f.spare=1000;
        }
    }
    f.furthest=std::max(f.furthest,f.behind);
    if(f.board)InterlockedExchange(&f.board->behind,f.behind);
}
}
std::unique_ptr<Gdiplus::Bitmap> avatarIcon(int avatar){
    const auto* a=Avatars()->Find(avatar);
    std::vector<char> file;
    unsigned head[32]{};
    if(!a||!a->key||!flow::readFile((std::string("data/2d_boost/avatar/")+a->key+".dds").c_str(),file)||file.size()<sizeof head)return {};
    memcpy(head,file.data(),sizeof head);
    const unsigned h=head[3],w=head[4];
    if(memcmp(file.data(),"DDS ",4)||head[22]!=32||w<188||h<92||w>4096||h>4096||file.size()<sizeof head+size_t(w)*h*4)return {};
    auto out=std::make_unique<Gdiplus::Bitmap>(60,60,PixelFormat32bppARGB);
    for(unsigned y=0;y<60;++y)for(unsigned x=0;x<60;++x){             // the small picture of the menus is at 128, 32
        unsigned dot;
        memcpy(&dot,file.data()+sizeof head+(size_t(y+32)*w+x+128)*4,4);
        if(head[23]!=0xff0000)dot=(dot&0xff00ff00)|(dot>>16&255)|(dot&255)<<16;
        out->SetPixel(INT(x),INT(y),Gdiplus::Color(dot));
    }
    return out;
}
namespace {
std::unique_ptr<Gdiplus::Bitmap> avatarOf(const Friend& f){return f.demo?nullptr:avatarIcon(f.seat>=0?roomPlayer(f.seat).avatar:f.play.head().avatar);}
}
/** The same for the cards of the rival view: one below the other at the right of the own picture, which stays in the middle. */
static LinkLayout rivalLayout(SIZE window,int friends){
    LinkLayout out;
    out.own=ownPlace(window);
    const float unit=std::max(.4f,float(window.cy)/1080);
    const LONG w=LONG(kCardWide*unit)+2,h=LONG(kCardHigh*unit)+2,gap=LONG(18*unit),away=std::min(LONG(24*unit),(window.cx-out.own.right-w)/2);
    if(away<2)return out;
    const LONG top=(window.cy-friends*h-(friends-1)*gap)/2;
    for(int n=0;n<friends;++n)out.friends.push_back({out.own.right+away,top+n*(h+gap),out.own.right+away+w,top+n*(h+gap)+h});
    return out;
}
LinkLayout linkLayout(SIZE window,int friends){
    if(friends>0&&linkView()==LINK_RIVAL)return rivalLayout(window,friends);
    LinkLayout out;
    const double w=window.cx,h=window.cy;
    const RECT middle=ownPlace(window);
    const double own=middle.right-middle.left,gap=std::max(6.,std::floor(h/90));
    out.own=middle;
    if(friends<1||own<1)return out;
    // Beside the own picture in the middle: the first one at the right, the second at the left, the third at the right again.
    const int right=(friends+1)/2,left=friends/2;
    const auto across=[&](int many){return ((w-own)/2-gap*(many+1))/many;};
    const SIZE beside=inside(std::min(across(right),left?across(left):1e9),h);
    // Or all in a row, with the own picture at the left end.
    const SIZE row=inside((w-own-gap*(friends+1))/friends,h);
    const bool inRow=row.cx>beside.cx*1.15;
    const SIZE size=inRow?row:beside;
    if(size.cx<120)return out;
    const auto put=[&](double x){const LONG y=(window.cy-size.cy)/2;out.friends.push_back({LONG(x),y,LONG(x)+size.cx,y+size.cy});};
    if(inRow){
        const double all=own+friends*(size.cx+gap),from=std::floor((w-all)/2);
        out.own={LONG(from),middle.top,LONG(from+own),middle.bottom};
        for(int n=0;n<friends;++n)put(from+own+gap+n*(size.cx+gap));
        return out;
    }
    // Close to the own picture, the first ones nearest. A little apart, so that nobody takes them for one.
    const auto away=[&](int many,int n){return std::min(h/45,((w-own)/2-many*size.cx-(many-1)*gap)/2)+n*(size.cx+gap);};
    for(int n=0;n<friends;++n)put(n%2?middle.left-away(left,n/2)-size.cx:middle.right+away(right,n/2));
    return out;
}
void testLayout(){
    for(const SIZE s:{SIZE{3440,1440},SIZE{2560,1440},SIZE{1920,1080},SIZE{1920,1200},SIZE{1366,768},SIZE{3840,2160},SIZE{5120,1440},SIZE{1080,1920},SIZE{1280,1024}})
        for(int n=1;n<=kFriendsMost;++n){
            const auto l=linkLayout(s,n);
            std::string all;
            for(auto& f:l.friends){char t[60];sprintf_s(t," | %ld %ld %ld %ld",f.left,f.top,f.right,f.bottom);all+=t;}
            flow::note("Layout: %ld %ld %d: %ld %ld %ld %ld%s",s.cx,s.cy,n,l.own.left,l.own.top,l.own.right,l.own.bottom,all.c_str());
        }
}
bool linkOn(){return setting("link.play",0)!=0&&!copying();}
void setLink(bool on){set("link.play",on);}
LinkView linkView(){return song?viewOfSong:setting("link.view",0)==LINK_RIVAL||setting("link.slow",0)?LINK_RIVAL:LINK_SPLIT;}
void linkFrame(){
    if(!song)count=friendsNow();
    if(!song&&!count&&!friends[0].board)return;
    auto* t=Tune();
    // Whoever is in a room and plays a song by himself meanwhile has nobody beside it.
    const bool there=count&&(matchOn()||!inRoom()||song)&&flow::hasTask("CGameMainTask")&&Options()->controllers<5;
    if(!there){
        if(song)for(auto& f:friends)if(f.board)InterlockedExchange(&f.board->stop,orders);
        song=begun=false;
        keepCopies();
        return;
    }
    const bool playing=t->Step()==STEP_PLAY;
    if(!song||(begun&&(!playing||t->frame<last)&&t->Step()!=STEP_DONE)){ // a new song, or the same one from its beginning
        ++orders;
        song=false;viewOfSong=linkView();
        song=true;begun=simpler=false;last=0;
        choose();
        for(int n=0;n<count;++n)order(friends[size_t(n)]);
        std::string who;
        for(int n=0;n<count;++n)who+=(n?", ":"")+(friends[size_t(n)].demo?std::string("the demo player"):friends[size_t(n)].seat>=0?"seat "+std::to_string(friends[size_t(n)].seat):"a play with "+std::to_string(friends[size_t(n)].play.end().points)+" points");
        flow::note("Link: song %d with %s",Options()->stageId,who.c_str());
    }
    if(!playing)return;
    begun=true;last=t->frame;
    for(int n=0;n<count;++n)if(auto& f=friends[size_t(n)];f.seat>=0)feed(f,last);
    for(int n=0;n<count;++n)if(auto* b=friends[size_t(n)].board){
        InterlockedExchange(&b->frame,t->frame);
        if(setting("link.wait",0))                                     // for tests: the same picture in every run, however slow a copy is
            for(int i=0;i<3000&&alive(friends[size_t(n)])&&(b->about!=orders||b->state<COPY_DONE)&&
                (b->about!=orders||b->state<COPY_PLAYING||b->reached<t->frame-b->behind||(b->made&&std::none_of(std::begin(b->shows),std::end(b->shows),[&](LONG s){return s==t->frame-b->behind;})&&t->frame>=b->behind));++i)Sleep(1);
    }
}
bool linkShows(){return song&&begun&&count&&!linkLayout(wideWindow(),count).friends.empty();}
RECT linkOwnPlace(SIZE window){return linkLayout(window,count).own;}
void drawFriends(IDirect3DSurface9* to,SIZE size){
    if(!song||!begun)return;
    const double from=now();
    auto* d=realDevice();
    const auto layout=linkLayout(size,count);
    if(layout.friends.empty())return;
    const float unit=std::max(.4f,float(size.cy)/1080);
    makePlates(unit);
    const bool split=linkView()==LINK_SPLIT&&!simpler;
    std::array<bool,kFriendsMost> has{};
    if(split)for(int n=0;n<count;++n){
        auto& f=friends[size_t(n)];
        if(!f.board)continue;
        const auto& r=layout.friends[size_t(n)];
        const SIZE want=pictureSize(r);
        InterlockedExchange(&f.board->width,want.cx);InterlockedExchange(&f.board->height,want.cy);
        // Too old: his copy has died or hangs. Better nothing than a picture that stands still.
        const int goal=last-int(f.board->behind);
        const auto picture=f.board->about==orders?f.pictures->look(*f.board,goal,std::max(0,goal-kLost)):ComPtr<IDirect3DSurface9>();
        if(!picture){++f.without;continue;}
        const bool same=want.cx==r.right-r.left&&want.cy==r.bottom-r.top;
        has[size_t(n)]=SUCCEEDED(d->StretchRect(picture.Get(),nullptr,to,&r,same?D3DTEXF_POINT:D3DTEXF_LINEAR));
        const int late=last-int(f.pictures->shown());
        f.late+=late;++f.looks;f.most=std::max(f.most,late);
    }
    d->BeginScene();
    flatStates(to,size);
    const float line=std::max(1.f,std::floor(unit*2));
    for(int n=0;n<count;++n){
        const auto& r=layout.friends[size_t(n)];
        const float x=float(r.left),y=float(r.top),w=float(r.right-r.left),h=float(r.bottom-r.top);
        const auto& tag=tags[n];
        if(split){
            // A thin line in his color around the picture, and his number in the lower corner, where the song has nothing to read.
            if(!has[size_t(n)])continue;
            const D3DCOLOR c=kTint[n+1];
            quad(nullptr,x-line,y,line,h,c);quad(nullptr,x+w,y,line,h,c);
            if(r.top>0){quad(nullptr,x-line,y-line,w+2*line,line,c);quad(nullptr,x-line,y+h,w+2*line,line,c);}
            quad(tag.texture.Get(),std::floor(x+10*unit),std::floor(y+h-tag.height-10*unit),tag.width,tag.height);
            continue;
        }
        const auto& f=friends[size_t(n)];
        // His card, in the middle of his place. The numbers are those of the last check that he has sent.
        const float left=std::floor(x+(w-tag.width)/2),top=std::floor(y+(h-tag.height)/2);
        quad(tag.texture.Get(),left,top,tag.width,tag.height);
        const auto* c=f.demo?nullptr:f.play.checkAt(last-f.behind);
        digits(c?c->points:0,left+(kCardWide-16)*unit,top+68*unit);
        digits(c?c->chain:0,left+(kCardWide-16)*unit,top+116*unit,.85f);
    }
    d->SetTexture(0,nullptr);
    d->EndScene();
    const double ms=now()-from;
    took+=ms;longest=std::max(longest,ms);++drawn;
}
void dropLink(){
    for(auto& f:friends)if(f.pictures&&f.board)f.pictures->drop(*f.board);
    for(auto& t:tags)t={};
    figures={};tagUnit=0;
}
void closeLink(){
    dropLink();
    for(auto& f:friends)endCopy(f);
    if(job)CloseHandle(job);
    job=nullptr;
}
void linkTotals(){
    if(!drawn)return;
    flow::note("Friends were drawn %d times, %.2f ms each, %.1f at most",drawn,took/drawn,longest);
    for(int n=0;n<kFriendsMost;++n)if(const auto& f=friends[size_t(n)];f.looks)
        flow::note("Friend %d: %d different pictures, %.1f frames behind, %d at most, %d times none; %ld checks were wrong, %ld right; shown %d frames behind at most",n+1,f.taken+(f.pictures?f.pictures->taken():0),
                   double(f.late)/double(f.looks),f.most,f.without,long(f.wrong)+(f.board?f.board->wrong:0),long(f.right)+(f.board?f.board->right:0),f.furthest);
}
/** Plays the newest recorded play in a window of its own. The running game goes on behind it, and falls silent as always then. */
static void watchLast(){
    const auto all=keptPlays();
    if(all.empty())return;
    static HANDLE before=nullptr;
    if(before&&WaitForSingleObject(before,0)==WAIT_TIMEOUT)return;     // one at a time
    if(before)CloseHandle(before);
    before=nullptr;
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr,exe,MAX_PATH);
    std::wstring line=L"\""+std::wstring(exe)+L"\" --watch \""+all.front().file.wstring()+L"\" --profile \""+(playFolder().parent_path()/L"link/watch").wstring()+L"\"";
    // As it looks and sounds here. Two programs cannot both have the speakers for themselves.
    for(const auto& [name,usual]:std::initializer_list<std::pair<const char*,int>>{{"picture.scale",1},{"picture.smooth",0},{"picture.modern",0},{"picture.wide",0},{"window.sides",1},{"volume.music",100},{"volume.effects",100}}){
        const std::string text=name;
        line+=L" --set "+std::wstring(text.begin(),text.end())+L"="+std::to_wstring(setting(name,usual));
    }
    line+=L" --set sound.way="+std::to_wstring(std::min(setting("sound.way",0),1));
    STARTUPINFOW s{};
    s.cb=sizeof s;
    PROCESS_INFORMATION p{};
    if(!CreateProcessW(nullptr,line.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&s,&p)){flow::note("The play cannot be shown: %lu",GetLastError());return;}
    CloseHandle(p.hThread);
    before=p.hProcess;
    flow::note("Shows %s",all.front().file.filename().string().c_str());
}
bool linkShown(){
    static const bool testers=[]{
        wchar_t exe[MAX_PATH]{};
        GetModuleFileNameW(nullptr,exe,MAX_PATH);
        std::error_code e;
        return std::filesystem::exists(std::filesystem::path(exe).parent_path()/L"link-play-alpha.txt",e);
    }();
    return testers||setting("link.menu",0);
}
bool callTestFriend(){
    static HANDLE guests[kFriendsMost]{};
    int n=0;
    while(n<kFriendsMost&&guests[n]&&WaitForSingleObject(guests[n],0)==WAIT_TIMEOUT)++n;
    if(n==kFriendsMost||!roomOpen())return false;
    if(guests[n])CloseHandle(guests[n]);
    guests[n]=nullptr;
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr,exe,MAX_PATH);
    const auto name=roomIsInternet()?roomInvitation():roomCode();
    if(name.empty())return false;
    std::wstring line=L"\""+std::wstring(exe)+L"\" --headless --quick --free 99 --profile \""+(playFolder().parent_path()/L"link"/(L"friend-"+std::to_wstring(n+1))).wstring()+
        L"\" --set link.auto=1 --set volume.music=0 --set volume.effects=0 --set link.join="+std::wstring(name.begin(),name.end())+
        L" --set link.difficulty="+std::to_wstring(n%3)+L" --set link.look="+std::to_wstring(setting("link.look",kLookPort))+L" --set link.here="+std::to_wstring(setting("link.here",0));
    if(const auto to=settingText("link.relay","");!to.empty())line+=L" --set link.relay="+std::wstring(to.begin(),to.end());
    STARTUPINFOW s{};
    s.cb=sizeof s;
    PROCESS_INFORMATION p{};
    if(!holdTogether()||!CreateProcessW(nullptr,line.data(),nullptr,nullptr,FALSE,BELOW_NORMAL_PRIORITY_CLASS|CREATE_SUSPENDED,nullptr,nullptr,&s,&p)){
        flow::note("A test friend does not start: %lu",GetLastError());
        return false;
    }
    AssignProcessToJobObject(job,p.hProcess);
    ResumeThread(p.hThread);
    CloseHandle(p.hThread);
    guests[n]=p.hProcess;
    flow::note("Link: test friend %d comes",n+1);
    return true;
}
bool simplerFriends(){
    if(!matchOn()||!song||simpler||linkView()!=LINK_SPLIT)return false;
    flow::note("Link: too slow for the pictures of friends, so their points are shown");
    simpler=true;
    for(auto& f:friends)if(f.board)InterlockedExchange(&f.board->stop,orders);
    set("link.slow",1);
    return true;
}
/** The page with what is only for one player: recorded plays. */
static void openPractice(){
    openPage(std::make_unique<Menu>(L"Practice",[]{
        const auto turn=[](const char* name,int usual){return [name,usual](int=0){set(name,!setting(name,usual));};};
        return std::vector<Row>{
            {L"Practice",linkOn()?L"On":L"Off",L"Without a room: your recorded plays of a song beside you.",[]{setLink(!linkOn());},[](int){setLink(!linkOn());}},
            {L"Recorded friends",std::to_wstring(wantedFriends()),L"How many of them, for practice.",{},[](int to){set("link.friends",(wantedFriends()-1+to+kFriendsMost)%kFriendsMost+1);}},
            {L"Record my plays",recordsPlays()?L"On":L"Off",linkOn()?L"Always on with practice.":L"5 KB a song, in the folder plays.",turn("link.record",0),turn("link.record",0)},
            {L"Watch my last play",keptPlays().empty()?L"None yet":L"",L"Plays it again in a window of its own. Esc closes that.",watchLast,{}},
            {L"Back",L"",L"",[]{closePage();},{}}};
    }));
}
void openLinkOrRoom(){
    if(!linkShown()||matchOn()||flow::hasTask("CGameMainTask"))return;
    if(inRoom())openRoom();else openLink();
}
void openLink(){
    openPage(std::make_unique<Menu>(L"Link Play",[]{
        const bool split=setting("link.view",0)!=LINK_RIVAL,slow=setting("link.slow",0)!=0;
        const auto turn=[](const char* name,int usual){return [name,usual](int=0){set(name,!setting(name,usual));};};
        std::vector<Row> rows;
        if(inRoom())rows.push_back({L"Your room…",roomIsInternet()?L"Internet":std::wstring(roomCode().begin(),roomCode().end()),L"Players, chat, songs, and ready.",openRoom,{}});
        else{
            rows.push_back({L"Host over the internet…",L"",L"For friends you send an invitation. They can see your IP address.",[]{hostInternet();openRoom();},{}});
            rows.push_back({L"Host at home…",L"",L"For friends on the same network, with a short code.",[]{hostRoom();openRoom();},{}});
            rows.push_back({L"Join a room…",L"",L"With an invitation, or the code of a room at home.",openJoin,{}});
        }
        // Whoever chooses again wants to try the pictures again too.
        const auto view=[](int=0){
            const bool was=linkView()==LINK_SPLIT;
            set("link.slow",0);set("link.view",was?LINK_RIVAL:LINK_SPLIT);
        };
        static const wchar_t* const talks[]={L"On",L"Silent",L"Off"};
        rows.insert(rows.end(),{
            {L"Friends' view",split&&!slow?L"Split view":slow&&split?L"Rival, automatic":L"Rival view",split&&slow?L"Your computer was too slow for Split view. Press to try it again.":
                split?L"Their whole picture. Needs a good graphics card.":L"Their name, score and chain only.",view,view},
            {L"Friends' sharpness",setting("link.sharp",0)?overCard()?L"Full":L"Needs Faster display":L"Lower",L"Lower: 720 x 1280 pixels, as in the arcade.",turn("link.sharp",0),turn("link.sharp",0)},
            {L"Stickers and chat",talks[talkMode()],L"Silent: you see them, but hear nothing. Off: nothing from others.",{},[](int to){set("link.talk",(talkMode()+to+3)%3);}},
            {L"My internet address",settingText("link.address","").empty()?L"Automatic":L"Typed in",L"Only if your router does not let friends in.",openAddress,{}},
            {L"Practice…",linkOn()?L"On":L"",L"Alone, beside your own recorded plays.",openPractice,{}},
            {L"Back",L"",L"F7 opens this page, or your room, from the song list.",[]{closePage();},{}}});
        return rows;
    }));
}
}
