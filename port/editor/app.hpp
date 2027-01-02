/**
 * @file
 * The window of the editor: what is open, the mouse and the keyboard, and what it does with songs. What it looks like is in `desk.hpp`.
 */
#pragma once
#include "booth.hpp"
#include "liveview.hpp"
#include "mcp.hpp"
#include "paint.hpp"
#include "player.hpp"
#include "tags.hpp"
#include <deque>
#include <functional>
#include <propkey.h>
#include <propvarutil.h>
#include <set>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <windowsx.h>
namespace editor {
/** Text for the screen. */
inline std::wstring wide(const std::string& s){std::wstring w(s.size(),0);w.resize(size_t(MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),w.data(),int(w.size()))));return w;}
/** Text for the song. */
inline std::string utf8(const std::wstring& w){std::string s(w.size()*3,0);s.resize(size_t(WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),s.data(),int(s.size()),nullptr,nullptr)));return s;}
/** Minutes and seconds. */
inline std::wstring clockText(double s,bool parts=true){wchar_t b[32];s=std::max(0.,s);const int m=int(s)/60;if(parts)swprintf_s(b,L"%d:%05.2f",m,std::floor((s-m*60)*100)/100);else swprintf_s(b,L"%d:%02d",m,int(s)%60);return b;}
/** Reads minutes and seconds, or seconds alone. Below 0 when it is neither. */
inline double readClock(const std::wstring& t){
    wchar_t* end=nullptr;
    double v=wcstod(t.c_str(),&end);
    if(end==t.c_str())return -1;
    if(*end==L':'){const wchar_t* p=end+1;const double s=wcstod(p,&end);if(end==p||s<0||s>=60)return -1;v=v*60+s;}
    while(*end==L' '||*end==L's')++end;
    return *end?-1:v;
}
/** A place that reacts to the mouse. Made again with every picture. */
struct Target {
    float x,y,w,h;                     ///< Where it is.
    std::function<void()> click;       ///< Pressed and let go inside.
    std::function<void(float,float)> down, ///< Pressed.
        move;                          ///< Dragged, also outside.
    std::function<void()> up,          ///< Let go, wherever that is.
        right;                         ///< The right button.
    std::wstring tip,                  ///< Shown after a moment.
        name;                          ///< What it is called, for tests.
    const wchar_t* cursor=IDC_HAND;    ///< Look of the pointer.
    float cx=-1e6f,cy=-1e6f,cw=3e6f,ch=3e6f; ///< Outside of this it does not react: the list that it belongs to.
    bool has(float px,float py)const{return px>=x&&py>=y&&px<x+w&&py<y+h&&px>=cx&&py>=cy&&px<cx+cw&&py<cy+ch;}
};
/** What is being worked on. Everything but #START is one window, this only says where the keys go. */
enum Page {START,MUSIC,NOTES,STAGE,FINISH};
/** A song that was opened before. */
struct Recent {
    fs::path file;                     ///< Its file.
    std::wstring title,artist;
    int levels[4]{};
    ComPtr<IWICFormatConverter> cover; ///< Its cover, small.
    ComPtr<ID2D1Bitmap> shown;         ///< The same for the screen.
};
/** The distances of notes that can be chosen. */
struct Grid {const wchar_t* name;int step;};
inline constexpr Grid kGrids[]={{L"1/4",48},{L"1/8",24},{L"1/8 triplets",16},{L"1/16",12},{L"1/16 triplets",8},{L"1/32",6}};
/** A kind of note that can be placed. */
struct Tool {char kind;const char* icon;const wchar_t* name;const wchar_t* tip;};
inline constexpr Tool kTools[]={{'o',"hit",L"Hit",L"Press one button (1)"},{'x',"critical",L"Critical",L"Press both buttons (2)"},{'S',"slide",L"Slide",L"Push a stick (3)"},{'D',"dualSlide",L"Dual slide",L"Push both sticks (4)"},
    {'H',"hold",L"Hold",L"Hold one button (5)"},{'C',"dualHold",L"Dual hold",L"Hold both buttons (6)"},{'V',"slideHold",L"Slide hold",L"Push a stick and hold it (7)"},{'W',"scratch",L"Scratch",L"Keep moving the stick from side to side (8)"},
    {'B',"beat",L"Beat",L"Press again and again (9)"},{'a',"adLib",L"Ad-lib",L"A secret one that only counts when it is hit (0)"}};
inline constexpr const char* kSlideIcons[8]={"slideRight","slideUpRight","slideUp","slideUpLeft","slideLeft","slideDownLeft","slideDown","slideDownRight"};
inline constexpr const char* kHoldIcons[8]={"slideHoldRight","slideHoldRight","slideHoldUp","slideHoldUp","slideHoldLeft","slideHoldLeft","slideHoldDown","slideHoldDown"};
inline constexpr const char* kDualIcons[3]={"apart","together","bothUp"};
inline constexpr const wchar_t* kDirections[8]={L"Right",L"Up right",L"Up",L"Up left",L"Left",L"Down left",L"Down",L"Down right"};
/** Color of a section in the timeline: that of its palette, or one for passages of the arcade that keep their own colors. */
inline unsigned sectionColor(const Section& s){return !s.from.empty()&&!s.tinted?0xffb9bdca:0xff000000|mix(kColors[std::clamp(s.palette,0,kPaletteCount-1)].main,0xffffff,.12);}
/** The program. */
class App {
public:
    HWND window=nullptr;
    Paint p;
    Game game;
    LiveView live;
    Booth booth;                       ///< Takes the small pictures of the lists.
    Player player;
    fs::path temp;                     ///< A folder for files that nobody needs later.
    // ---- What is open
    Song song;                         ///< The song.
    Sound sound;                       ///< Its music and cover.
    fs::path file;                     ///< Its file, empty for a new one.
    bool open=false,                   ///< There is a song.
        dirty=false;                   ///< It was changed since it was saved.
    std::vector<Song> past,future;     ///< For undo and redo.
    std::shared_ptr<const Art> artShown; ///< The cover that #sound has now.
    std::vector<Slot> slots;           ///< What is heard on each sixteenth.
    std::vector<Found> parts;          ///< The parts of the song.
    std::vector<Problem> problems[4];  ///< What is wrong in each difficulty.
    std::vector<float> peaks;          ///< What the waveform shows for each #kHop samples of the file, 0 to 1.
    ComPtr<ID2D1Bitmap> cover,picture;
    // ---- The view
    Page page=START;
    int level=2,                       ///< The difficulty that is shown.
        tool=0,                        ///< Number in kTools.
        slideDir=0,holdDir=0,dualDir=0, ///< Directions of the tools.
        grid=3;                        ///< Number in kGrids.
    std::set<int> chosen;              ///< Places of the chosen notes.
    std::vector<Note> copied;          ///< What was copied, from place 0 on.
    double head=0,                     ///< The playhead, in seconds.
        loopFrom=0,loopTo=0;           ///< The part that is repeated, seconds. None when they are the same.
    bool loops=false,                  ///< It is repeated.
        metronome=false,noteSounds=true,recording=false;
    double speed=1,stopAt=0;           ///< Speed of the music, and where a preview ends.
    int sectionA=0,sectionB=0;         ///< The chosen sections.
    std::vector<Recent> recent;
    // ---- Mouse and keyboard
    std::deque<Target> targets;        ///< A place stays where it is in memory while others are added.
    Target held{};                     ///< What the mouse holds.
    bool holds=false,shift=false,ctrl=false;
    float mx=-1,my=-1;                 ///< The pointer, in points of the page.
    ULONGLONG restedSince=0;           ///< Since when it has not moved.
    /** The text that is being typed. */
    struct Field {std::string id;std::wstring text;size_t caret=0,mark=0;std::function<bool(const std::wstring&)> done;bool wrong=false;} field;
    /** An open list. */
    struct Menu {float x=0,y=0,w=0;struct Item {std::string icon;std::wstring text;std::function<void()> go;bool on=false;unsigned tint=0;std::wstring keys;};std::vector<Item> items;float h=0;} menu;
    /** A question, or a message. */
    struct Dialog {std::wstring title,text;std::vector<std::pair<std::wstring,std::function<void()>>> buttons;} dialog;
    std::wstring notice;               ///< A short message at the lower edge.
    ULONGLONG noticeUntil=0;
    // ---- Work in the background
    std::wstring busy;                 ///< What is being done, or empty.
    std::thread job;
    std::function<void()> jobDone;
    std::string jobTrouble;
    std::atomic<bool> jobOver=false;
    bool again=true,                   ///< The picture has to be drawn.
        quits=false;
    static constexpr UINT WM_DONE=WM_APP+1,WM_RECENT=WM_APP+2,WM_PICTURE=WM_APP+3,WM_AGENT=WM_APP+4;

    // ---- An AI program that works here too, see `agent.hpp`
    bool agents=true;                  ///< It may come in.
    ULONGLONG agentAt=0;               ///< When it last did something.
    std::optional<double> peek;        ///< A moment that it looks at, instead of the playhead.

    // ---- Changing the song
    /** Keeps the song for undo. Before every change. */
    void keep(){past.push_back(song);if(past.size()>300)past.erase(past.begin());future.clear();}
    /** After every change. */
    void changed(){dirty=true;refreshSong();}
    /** Changes the song in one step. */
    template<class F> void change(F f){auto undone=future;keep();f();if(song==past.back()){past.pop_back();future=std::move(undone);return;}changed();}
    struct Timing {double tempo=0,first=0,end=0,fade=0;int lead=-1;bool operator==(const Timing&)const=default;} heardWith;
    /** Brings everything up to date that follows from the song. */
    void refreshSong(){
        if(!open)return;
        if(song.art!=artShown){                                        // another cover, also by undo
            artShown=song.art;
            sound.cover=artShown?artShown->bytes:"";sound.coverKind=artShown?artShown->kind:"jpg";
            cover.Reset();
        }
        const Timing now{song.tempo,song.first,song.end,song.fade,song.lead};
        if(!(now==heardWith)){
            const bool tempo=now.tempo!=heardWith.tempo||now.first!=heardWith.first||now.lead!=heardWith.lead||now.end!=heardWith.end;
            heardWith=now;
            player.set(std::make_shared<const Samples>(musicOf(song,sound.file)));
            if(tempo){slots=slotsOf(sound.heard,song.tempo,song.shift(),song.bars()*16);parts=findParts(sound.heard,song.tempo,song.shift(),song.bars());}
        }
        for(auto& s:song.notes)sortNotes(s);
        if(!song.sections.empty()){                                    // another end or tempo can leave some without a bar of their own
            int last=-1;
            song.sections[0].bar=0;
            std::erase_if(song.sections,[&](auto& s){if(s.bar<=last||(s.bar&&s.bar>=song.bars()))return true;last=s.bar;return false;});
        }
        for(int d=0;d<4;++d)problems[d]=problemsOf(song,d);
        sectionB=std::clamp(sectionB,0,std::max(0,int(song.sections.size())-1));sectionA=std::clamp(sectionA,0,sectionB);
        refreshClicks();
        live.show(song);
        retitle();
        again=true;
    }
    /** The clicks of the metronome and of the notes. */
    void refreshClicks(){
        std::vector<Player::Click> c;
        if(metronome)for(int b=0;b<song.bars()*4;++b)c.push_back({song.seconds(b*kBeat),b%4?0:1});
        if(noteSounds&&page==NOTES&&!recording)for(auto& n:song.notes[level]){
            c.push_back({song.seconds(n.at),2});
            if(n.kind=='B')for(int k=12;k<n.len;k+=12)c.push_back({song.seconds(n.at+k),2});
        }
        std::stable_sort(c.begin(),c.end(),[](auto& a,auto& b){return a.at<b.at;});
        player.setClicks(std::move(c));
    }
    void step(bool undo){
        auto& from=undo?past:future;
        auto& to=undo?future:past;
        if(from.empty())return;
        to.push_back(song);song=from.back();from.pop_back();
        chosen.clear();dirty=true;refreshSong();
        if(effect>=int(song.moments.size()))effect=-1;
    }
    void retitle(){SetWindowTextW(window,((open?(song.title.empty()?std::wstring(L"Untitled"):wide(song.title))+(dirty?L" *":L"")+L"  ·  ":L"")+L"Song editor").c_str());}
    // ---- The music
    void play(bool on){
        if(!open)return;
        if(on){if(head>=song.end-.05)head=loops?loopFrom:0;applyLoop();player.speed=speed;player.volume=.9;player.seek(head);player.play();}
        else{player.pause();head=std::min(player.now(),song.end);stopAt=0;under();if(recording)stopRecording();}
        again=true;
    }
    void applyLoop(){if(loops&&loopTo>loopFrom+.05)player.loop(loopFrom,loopTo);else player.loop(0,0);}
    void go(double s){head=std::clamp(s,0.,song.end);player.seek(head);stopAt=0;under();again=true;}
    /** The chosen section is the one that the picture shows, unless several are chosen. */
    void under(){if(open&&sectionA==sectionB&&!song.sections.empty())sectionA=sectionB=sectionAt(song,int(head/song.bar()+1e-6));}
    /** How loud a piece of the song is, 0 to 1. */
    float loud(double a,double b)const{
        const double sh=song.shift();
        const auto i=std::max(0ll,(long long)((a-sh)*kRate/kHop)),e=std::min((long long)peaks.size(),std::max(i+1,(long long)((b-sh)*kRate/kHop)));
        float m=0;
        for(auto k=i;k<e;++k)m=std::max(m,peaks[size_t(k)]);
        if(a>song.end)return 0;
        return m;
    }
    // ---- Recording
    struct Tap {char kind;int dir;double at;};
    std::map<int,Tap> taps;            ///< Keys that are down.
    bool tapped=false;                 ///< Something was recorded, so there is a step of undo.
    void startRecording(){recording=true;tapped=false;taps.clear();chosen.clear();refreshClicks();if(!player.playing())play(true);say(L"Space: hit.  W A S D or arrows: slide.  Two hits at once: critical.  Keep it down: a long note.  Esc: stop.");}
    void stopRecording(){recording=false;taps.clear();refreshClicks();if(tapped)refreshSong();}
    int onGrid(double seconds)const{const int g=kGrids[grid].step;return std::max(0,int(std::lround(song.place(seconds)/g))*g);}
    void tap(int key,bool down){
        static const std::map<int,std::pair<char,int>> keys{{VK_SPACE,{'o',0}},{VK_RCONTROL,{'o',0}},{VK_RETURN,{'o',0}},{'D',{'S',0}},{'W',{'S',2}},{'A',{'S',4}},{'S',{'S',6}},{VK_RIGHT,{'S',0}},{VK_UP,{'S',2}},{VK_LEFT,{'S',4}},{VK_DOWN,{'S',6}}};
        const auto it=keys.find(key);
        if(it==keys.end())return;
        const double t=player.now();
        if(down){
            if(taps.contains(key))return;
            if(!tapped){keep();tapped=true;dirty=true;}
            Note n{onGrid(t),0,it->second.first,it->second.second};
            auto& all=song.notes[level];
            for(auto& [k,o]:taps)if(std::abs(o.at-t)<.045){             // together with another one
                const auto other=std::find_if(all.begin(),all.end(),[&](auto& x){return x.at==onGrid(o.at);});
                if(other==all.end())break;
                if(n.kind=='o'&&other->kind=='o'){other->kind='x';taps[key]={0,0,t};return;}
                if(n.kind=='S'&&other->kind=='S'){other->kind='D';other->dir=n.dir==2&&other->dir==2?2:0;taps[key]={0,0,t};return;}
            }
            std::erase_if(all,[&](auto& x){return x.at==n.at;});
            all.push_back(n);sortNotes(all);
            taps[key]={n.kind,n.dir,t};
        }else if(const auto d=taps.find(key);d!=taps.end()){
            const auto o=d->second;
            taps.erase(d);
            const int from=onGrid(o.at),to=onGrid(t);
            if(!o.kind||t-o.at<.32||to-from<kBeat/2)return;
            for(auto& x:song.notes[level])if(x.at==from){x.kind=o.kind=='S'?'V':x.kind=='x'?'C':'H';x.len=std::min(to-from,kHeld);}
        }
        problems[level]=problemsOf(song,level);
        again=true;
    }
    // ---- Files
    /** Runs something that takes a while, and then something else. */
    void work(const std::wstring& what,std::function<void()> f,std::function<void()> then){
        if(!busy.empty())return;
        busy=what;jobDone=std::move(then);jobTrouble.clear();jobOver=false;
        if(job.joinable())job.join();
        job=std::thread([this,f=std::move(f)]{
            CoInitializeEx(nullptr,COINIT_MULTITHREADED);
            try{f();}catch(const Trouble& t){jobTrouble=t.why;}catch(const custom::Refused& r){jobTrouble=r.why;}catch(const std::bad_alloc&){jobTrouble="There is not enough memory for this song.";}catch(const std::exception& e){jobTrouble=e.what();}
            CoUninitialize();
            jobOver=true;
            PostMessageW(window,WM_DONE,0,0);
        });
        again=true;
    }
    void finishWork(){
        if(!jobOver||busy.empty())return;
        job.join();
        jobOver=false;busy.clear();again=true;
        if(!jobTrouble.empty()){tell(L"That did not work",wide(jobTrouble));return;}
        if(const auto f=std::exchange(jobDone,{}))f();
    }
    void say(const std::wstring& s){notice=s;noticeUntil=GetTickCount64()+std::max<ULONGLONG>(3500,s.size()*60);again=true;}
    void tell(const std::wstring& title,const std::wstring& text){dialog={title,text,{{L"OK",[]{}}}};again=true;}
    /** Shows a song that was read. */
    void show(Song s,Sound w,const fs::path& from){
        player.pause();
        song=std::move(s);sound=std::move(w);file=from;
        artShown=song.art=sound.cover.empty()?nullptr:std::make_shared<const Art>(Art{sound.coverKind,sound.cover});
        backup=false;
        unguard();                     // of the song before
        open=true;dirty=from.empty();past.clear();future.clear();chosen.clear();heardWith={};
        head=loopFrom=loopTo=0;loops=recording=false;scrollAt=0;unit=0;sectionA=sectionB=0;effect=layerOpen=-1;
        // Loud music would be one block. So it shows what begins and dies away, over how loud it is.
        const auto& h=sound.heard;
        const auto most=[](std::vector<float> v){if(v.empty())return 1.f;const auto at=v.begin()+ptrdiff_t(v.size()*99/100);std::nth_element(v.begin(),at,v.end());return std::max(1e-6f,*at);};
        const float topLoud=most(h.loud),topBeat=most(h.beat);
        peaks.assign(h.loud.size(),0);
        float rings=0;
        for(size_t i=0;i<peaks.size();++i){
            const float l=std::min(1.f,h.loud[i]/topLoud),b=std::min(1.f,h.beat[i]/topBeat);
            rings=std::max(rings*.955f,b);
            peaks[i]=l*(.28f+.72f*rings);
        }
        cover.Reset();
        player.seek(0);
        refreshSong();
    }
    /** Title, artist and cover as they stand in a sound file. */
    void readTags(const fs::path& f,Song& s,Sound& w){
        const auto found=tagsOf(w.source);
        if(!found.title.empty())s.title=found.title;
        if(!found.artist.empty())s.artist=found.artist;
        if(!found.cover.empty())setCover(p.read(found.cover.data(),found.cover.size()).Get(),w);
        if(!found.title.empty()&&!w.cover.empty())return;
        ComPtr<IPropertyStore> store;
        const auto text=[&](const PROPERTYKEY& k){
            PROPVARIANT v;PropVariantInit(&v);
            std::wstring out;
            PWSTR t=nullptr;
            if(SUCCEEDED(store->GetValue(k,&v))&&v.vt!=VT_EMPTY&&SUCCEEDED(PropVariantToStringAlloc(v,&t))){out=t;CoTaskMemFree(t);}
            PropVariantClear(&v);
            return out;
        };
        if(SUCCEEDED(SHGetPropertyStoreFromParsingName(f.c_str(),nullptr,GPS_DEFAULT,IID_PPV_ARGS(&store)))){
            if(const auto t=text(PKEY_Title);!t.empty()&&found.title.empty())s.title=utf8(t);
            auto a=text(PKEY_Music_Artist);
            if(a.empty())a=text(PKEY_Music_AlbumArtist);
            if(!a.empty()&&found.artist.empty())s.artist=utf8(a);
        }
        if(!w.cover.empty())return;
        ComPtr<IShellItemImageFactory> item;
        HBITMAP b=nullptr;
        if(SUCCEEDED(SHCreateItemFromParsingName(f.c_str(),nullptr,IID_PPV_ARGS(&item)))&&item->GetImage(SIZE{640,640},SIIGBF_THUMBNAILONLY|SIIGBF_BIGGERSIZEOK,&b)==S_OK){
            ComPtr<IWICBitmap> i;
            if(p.images&&SUCCEEDED(p.images->CreateBitmapFromHBITMAP(b,nullptr,WICBitmapIgnoreAlpha,&i)))setCover(i.Get(),w);
            DeleteObject(b);
        }
    }
    /** Makes the cover out of a picture: its middle, square, not larger than 640 points. */
    bool setCover(IWICBitmapSource* from,Sound& w){
        UINT x=0,y=0;
        if(!from||FAILED(from->GetSize(&x,&y))||!x||!y)return false;
        const UINT edge=std::min(x,y),size=std::min(640u,edge);
        ComPtr<IWICBitmapClipper> cut;ComPtr<IWICBitmapScaler> fit;ComPtr<IWICFormatConverter> plain;ComPtr<IStream> out;ComPtr<IWICBitmapEncoder> encoder;ComPtr<IWICBitmapFrameEncode> frame;ComPtr<IPropertyBag2> bag;
        const WICRect r{int((x-edge)/2),int((y-edge)/2),int(edge),int(edge)};
        if(FAILED(p.images->CreateBitmapClipper(&cut))||FAILED(cut->Initialize(from,&r))||FAILED(p.images->CreateBitmapScaler(&fit))||FAILED(fit->Initialize(cut.Get(),size,size,WICBitmapInterpolationModeFant))||
           FAILED(p.images->CreateFormatConverter(&plain))||FAILED(plain->Initialize(fit.Get(),GUID_WICPixelFormat24bppBGR,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))||FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&out))||
           FAILED(p.images->CreateEncoder(GUID_ContainerFormatJpeg,nullptr,&encoder))||FAILED(encoder->Initialize(out.Get(),WICBitmapEncoderNoCache))||FAILED(encoder->CreateNewFrame(&frame,&bag)))return false;
        PROPBAG2 name{};
        name.pstrName=const_cast<LPOLESTR>(L"ImageQuality");
        VARIANT v;VariantInit(&v);v.vt=VT_R4;v.fltVal=.92f;
        bag->Write(1,&name,&v);
        WICPixelFormatGUID f=GUID_WICPixelFormat24bppBGR;
        if(FAILED(frame->Initialize(bag.Get()))||FAILED(frame->SetSize(size,size))||FAILED(frame->SetPixelFormat(&f))||FAILED(frame->WriteSource(plain.Get(),nullptr))||FAILED(frame->Commit())||FAILED(encoder->Commit()))return false;
        HGLOBAL g=nullptr;
        STATSTG about{};
        if(FAILED(GetHGlobalFromStream(out.Get(),&g))||FAILED(out->Stat(&about,STATFLAG_NONAME)))return false;
        w.cover.assign(static_cast<const char*>(GlobalLock(g)),size_t(about.cbSize.QuadPart));GlobalUnlock(g);
        w.coverKind="jpg";
        return true;
    }
    void coverFrom(const fs::path& f){
        try{
            const auto bytes=content(f);
            const auto i=p.read(bytes.data(),bytes.size());
            Sound w;
            if(!setCover(i.Get(),w))throw Trouble{"This picture cannot be read."};
            change([&]{song.art=std::make_shared<const Art>(Art{w.coverKind,w.cover});});
            retitle();again=true;
        }catch(const Trouble& t){tell(L"No cover",wide(t.why));}
    }
    /** A new song from a sound file, or another song. */
    void openAny(const fs::path& f,bool anyway=false){
        auto ending=f.extension().wstring();
        for(auto& c:ending)c=wchar_t(towlower(c));
        if(open&&(ending==L".png"||ending==L".jpg"||ending==L".jpeg"||ending==L".bmp"||ending==L".webp"||ending==L".gif")){coverFrom(f);return;}
        const auto go=[this,f,ending]{
            auto s=std::make_shared<Song>();
            auto w=std::make_shared<Sound>();
            if(ending==L".gcsong")work(L"Opening the song...",[=]{openSong(f,*s,*w);},[=,this]{show(std::move(*s),std::move(*w),f);remember(f);turn(NOTES);});
            else work(L"Listening to the music...",[=,this]{newSong(f,*s,*w);readTags(f,*s,*w);},[=,this]{
                show(std::move(*s),std::move(*w),{});turn(MUSIC);
                wchar_t t[120];swprintf_s(t,L"Found %g BPM. Press play and check that the clicks fall on the beat.",song.tempo);
                metronome=true;refreshClicks();say(t);});
        };
        if(anyway)go();else leave(go);
    }
    /** Asks what to do with changes first. */
    void leave(std::function<void()> then){
        if(!open||!dirty){then();return;}
        dialog={L"Save your changes?",L"\""+(song.title.empty()?L"Untitled":wide(song.title))+L"\" was changed since it was saved.",{{L"Save",[=,this]{save(then);}},{L"Discard",[=,this]{std::error_code e;if(!rescued.empty())fs::remove(std::exchange(rescued,{}),e);then();}},{L"Cancel",[]{}}}};
        again=true;
    }
    /** A name for a file. */
    static std::wstring plainName(const std::string& s){auto w=wide(s);for(auto& c:w)if(c<32||wcschr(L"\\/:*?\"<>|",c))c=L' ';while(!w.empty()&&(w.back()==L' '||w.back()==L'.'))w.pop_back();while(!w.empty()&&w[0]==L' ')w.erase(0,1);return w.empty()?L"Untitled":w.substr(0,90);}
    fs::path freeName(const fs::path& dir,const std::wstring& name)const{std::error_code e;auto f=dir/(name+L".gcsong");for(int n=2;fs::exists(f,e);++n)f=dir/(name+L" ("+std::to_wstring(n)+L").gcsong");return f;}
    void save(std::function<void()> then={}){
        if(!open)return;
        const auto to=file.empty()||_wcsicmp(file.parent_path().c_str(),(game.folder/"CustomSongs").c_str())==0?freeName(game.folder/"MySongs",plainName(song.title)):file;
        auto s=std::make_shared<Song>(song);
        const bool keepsOld=backup&&to==file;                          // the first time that a song is saved which an AI program has opened
        work(L"Saving...",[=,this]{
            std::error_code e;
            if(keepsOld)fs::copy_file(to,fs::path(to).concat(L".bak"),fs::copy_options::overwrite_existing,e);
            writeWhole(to,packSong(*s,sound,false),looksWhole);
        },[=,this]{file=to;backup=false;dirty=!(song==*s);if(!dirty)unguard(true);remember(to);retitle();say(L"Saved as "+to.filename().wstring()+L" in "+to.parent_path().filename().wstring()+L".");if(then)then();});
    }
    /** Lists songs that were opened before. */
    fs::path settings()const{return game.folder/"editor.ini";}
    void remember(const fs::path& f){
        std::vector<fs::path> all{f};
        for(auto& r:recent)if(_wcsicmp(r.file.c_str(),f.c_str()))all.push_back(r.file);
        std::ofstream out(settings());
        for(size_t i=0;i<all.size()&&i<30;++i){const auto u=all[i].u8string();out<<"recent="<<std::string(u.begin(),u.end())<<"\n";}
        out.close();
        readRecent();
    }
    std::thread recentJob;
    std::mutex recentLock;
    std::vector<Recent> recentNew;
    void readRecent(){
        if(recentJob.joinable())recentJob.join();
        recentJob=std::thread([this]{
            CoInitializeEx(nullptr,COINIT_MULTITHREADED);
            std::vector<fs::path> files;
            std::ifstream in(settings());
            for(std::string l;std::getline(in,l);)if(l.rfind("recent=",0)==0){const auto v=l.substr(7);files.emplace_back(std::u8string(v.begin(),v.end()));}
            std::error_code e;
            for(const auto* d:{L"MySongs",L"CustomSongs"})for(auto& f:fs::directory_iterator(game.folder/d,e))if(_wcsicmp(f.path().extension().c_str(),L".gcsong")==0&&std::none_of(files.begin(),files.end(),[&](auto& x){return _wcsicmp(x.c_str(),f.path().c_str())==0;}))files.push_back(f.path());
            std::vector<Recent> out;
            std::set<std::string> ids;
            for(auto& f:files){
                if(out.size()>=60)break;
                try{
                    custom::Package pack(f);
                    const auto a=custom::about(pack);
                    if(!ids.insert(a.id).second)continue;               // the same song in the game's folder
                    Recent r;
                    r.file=f;r.title=wide(a.title);r.artist=wide(a.artist);
                    for(int d=0;d<4;++d)r.levels[d]=pack.has(std::string(custom::kLevels[d])+".dat")?a.levels[d]:0;
                    for(const char* c:{"cover.png","cover.jpg"})if(pack.has(c)){const auto b=pack.read(c,20u<<20);if(const auto i=p.read(b.data(),b.size(),160)){ComPtr<IWICBitmap> own;ComPtr<IWICFormatConverter> keep;if(SUCCEEDED(p.images->CreateBitmapFromSource(i.Get(),WICBitmapCacheOnLoad,&own))&&SUCCEEDED(p.images->CreateFormatConverter(&keep))&&SUCCEEDED(keep->Initialize(own.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))r.cover=keep;}break;}
                    out.push_back(std::move(r));
                }catch(const custom::Refused&){}
            }
            {std::lock_guard l(recentLock);recentNew=std::move(out);}
            CoUninitialize();
            PostMessageW(window,WM_RECENT,0,0);
        });
    }
    /** Asks for a file. */
    fs::path choose(const wchar_t* title,const COMDLG_FILTERSPEC* kinds,UINT n,bool saves=false,const std::wstring& name={}){
        if(player.silent)return {};                                    // a test, and nobody is there
        ComPtr<IFileDialog> d;
        if(FAILED(CoCreateInstance(saves?CLSID_FileSaveDialog:CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&d))))return {};
        DWORD flags=0;
        d->GetOptions(&flags);d->SetOptions(flags|FOS_FORCEFILESYSTEM);d->SetTitle(title);d->SetFileTypes(n,kinds);
        if(saves){d->SetFileName(name.c_str());d->SetDefaultExtension(L"gcsong");}
        ComPtr<IShellItem> item;
        PWSTR path=nullptr;
        fs::path out;
        if(SUCCEEDED(d->Show(window))&&SUCCEEDED(d->GetResult(&item))&&SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&path))){out=path;CoTaskMemFree(path);}
        return out;
    }
    void chooseMusic(){static constexpr COMDLG_FILTERSPEC k[]={{L"Music",L"*.mp3;*.wav;*.flac;*.m4a;*.aac;*.wma;*.opus;*.ogg"},{L"All files",L"*.*"}};if(const auto f=choose(L"Choose the music",k,2);!f.empty())openAny(f);}
    void chooseSong(){static constexpr COMDLG_FILTERSPEC k[]={{L"Songs",L"*.gcsong"}};if(const auto f=choose(L"Open a song",k,1);!f.empty())openAny(f);}
    void chooseCover(){static constexpr COMDLG_FILTERSPEC k[]={{L"Pictures",L"*.png;*.jpg;*.jpeg;*.bmp;*.webp;*.gif"}};if(const auto f=choose(L"Choose a cover",k,1);!f.empty())coverFrom(f);}
    /** What keeps the song from going into the game. */
    std::vector<std::wstring> lacks()const{
        std::vector<std::wstring> out;
        if(song.title.empty())out.push_back(L"The song needs a title.");
        for(int d=0;d<3;++d)if(!countNotes(song.notes[d]))out.push_back(std::wstring(wide(kLevelNames[d]))+L" has no notes.");
        for(int d=0;d<4;++d)if(const auto n=std::count_if(problems[d].begin(),problems[d].end(),[](auto& q){return q.stops;}))out.push_back(wide(kLevelNames[d])+L" has "+std::to_wstring(n)+(n==1?L" problem.":L" problems."));
        return out;
    }
    /** Checks a finished file with the game's own check. */
    void checkFile(const fs::path& f)const{
        custom::Package q(f);
        custom::about(q);
        for(int d=0;d<4;++d)if(d<3||q.has("extra.dat"))custom::level(q,d,[&](const std::string& m){std::error_code e;return game.base.empty()||fs::exists(game.base/"data/model"/m,e)||(!game.update.empty()&&fs::exists(game.update/"model"/m,e));});
    }
    void exportTo(const fs::path& to,const std::wstring& done){
        auto s=std::make_shared<Song>(song);
        work(L"Writing the song...",[=,this]{
            const auto part=temp/"finished.gcsong";
            writeWhole(part,packSong(*s,sound,true));
            checkFile(part);
            writeWhole(to,content(part));
            std::error_code e;fs::remove(part,e);
        },[=,this]{say(done);});
    }
    void intoGame(){
        const auto dir=game.folder/"CustomSongs";
        std::error_code e;
        fs::path to;
        for(auto& f:fs::directory_iterator(dir,e))if(_wcsicmp(f.path().extension().c_str(),L".gcsong")==0)try{custom::Package q(f.path());if(custom::about(q).id==song.id)to=f.path();}catch(const custom::Refused&){}
        const auto put=[=,this]{exportTo(to.empty()?freeName(dir,plainName(song.title)):to,L"It is in the game now. Start Play.exe: it is in the song list, and in \"Find a song\" under Custom.");};
        if(to.empty())put();
        else{dialog={L"Replace the song in the game?",L"An older version of this song is in the game. Scores stay for every difficulty whose notes are the same.",{{L"Replace",put},{L"Cancel",[]{}}}};again=true;}
    }
    void share(){static constexpr COMDLG_FILTERSPEC k[]={{L"Songs",L"*.gcsong"}};if(const auto f=choose(L"Save a file to share",k,1,true,plainName(song.title));!f.empty())exportTo(f,L"Saved. Others can drop this file on Play.exe.");}
    // ---- In case the computer fails
    std::thread guard;                 ///< Writes a copy of the song from time to time.
    std::atomic<bool> guarding=false;  ///< It is at work.
    ULONGLONG guardNext=0;             ///< When the next copy is due.
    Song guarded;                      ///< What the last copy has.
    fs::path rescued;                  ///< The copy of an earlier editor that is open now. It goes when the song is saved.
    bool backup=false;                 ///< The next time the song is saved, its old file stays as `.bak`.
    bool offers=true;                  ///< Copies of earlier editors have still to be offered.
    /** Where the copies are. None of a player's own songs can have such a name. */
    fs::path guardDir()const{return game.folder/"MySongs"/"recovery";}
    /** The copy of this editor. It is there only while it is open, or after it did not end well. */
    fs::path guardFile()const{return guardDir()/(std::to_wstring(GetCurrentProcessId())+L".gcsong");}
    /** What says that an editor runs, for others that see its copy. */
    static std::wstring guardMark(const std::wstring& id){return L"Local\\GC4MAX-Editor-"+id;}
    /** Says that this editor runs. A copy under its own number is from an earlier one that had the same. */
    void guardBegin(){
        std::error_code e;
        if(fs::exists(guardFile(),e))fs::rename(guardFile(),guardDir()/(L"before-"+std::to_wstring(GetTickCount64())+L".gcsong"),e);
        CreateMutexW(nullptr,FALSE,guardMark(std::to_wstring(GetCurrentProcessId())).c_str()); // Windows closes it with the program
    }
    /** The newest copy of an editor that does not run any more. Empty without one. */
    fs::path leftOver()const{
        fs::path best;
        fs::file_time_type when{};
        std::error_code e;
        for(auto& f:fs::directory_iterator(guardDir(),e)){
            if(_wcsicmp(f.path().extension().c_str(),L".gcsong")||f.path()==rescued)continue;
            if(const HANDLE h=OpenMutexW(SYNCHRONIZE,FALSE,guardMark(f.path().stem().wstring()).c_str())){CloseHandle(h);continue;}
            const auto t=f.last_write_time(e);
            if(best.empty()||t>when){best=f.path();when=t;}
        }
        return best;
    }
    /** Writes the copy, every two minutes when something has changed. */
    void guardSong(){
        if(!open||!dirty||guarding||!busy.empty()||player.playing()||GetTickCount64()<guardNext||song==guarded)return;
        guardNext=GetTickCount64()+120000;guarded=song;guarding=true;
        if(guard.joinable())guard.join();
        guard=std::thread([this,s=song,w=std::make_shared<Sound>(sound)]{
            SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_LOWEST);
            try{writeWhole(guardFile(),packSong(s,*w,false));}catch(...){}
            guarding=false;
        });
    }
    /** Takes the copy away. With `saved` also the one of an earlier editor, whose song is open. */
    void unguard(bool saved=false){if(guard.joinable())guard.join();std::error_code e;fs::remove(guardFile(),e);if(saved&&!rescued.empty())fs::remove(std::exchange(rescued,{}),e);guarded=Song{};guardNext=GetTickCount64()+120000;}
    /** Offers the copy of an editor that did not end well. Nothing but the player's own choice takes it away. */
    void rescue(){
        const auto f=leftOver();
        if(f.empty())return;
        std::wstring name;
        try{custom::Package q(f);name=wide(custom::about(q).title);}catch(const custom::Refused&){return;}
        dialog={L"A song was not saved",L"The editor did not close properly last time. It has kept a copy of \""+name+L"\", at most a few minutes old.",{{L"Open it",[this,f]{leave([this,f]{
            auto s=std::make_shared<Song>();auto w=std::make_shared<Sound>();
            work(L"Opening the song...",[=]{openSong(f,*s,*w);},[=,this]{rescued=f;show(std::move(*s),std::move(*w),{});turn(NOTES);});
        });}},{L"Delete it",[f]{std::error_code e;fs::remove(f,e);}},{L"Later",[]{}}}};
        again=true;
    }
    HANDLE trial=nullptr;              ///< The game during a test play.
    void testPlay(){
        if(!open||trial)return;
        if(const auto m=game.missing();!m.empty()){tell(L"The game is not ready",wide(m));return;}
        if(!countNotes(song.notes[level])){tell(L"Nothing to play yet",wide(kLevelNames[level])+L" has no notes.");return;}
        play(false);
        auto s=std::make_shared<Song>(song);
        const int d=level;
        const double from=head<4?0:std::max(0.,head-song.bar());
        work(L"Starting the game...",[=,this]{
            for(auto& n:s->notes)if(!countNotes(n))n=s->notes[d];       // the game wants all of them
            std::error_code e;
            fs::create_directories(temp/"try",e);
            fs::copy_file(game.folder/"test-profile/pc.ini",temp/"try/pc.ini",fs::copy_options::overwrite_existing,e); // volumes, delays and picture as the player has them
            writeWhole(temp/"trysong/song.gcsong",packSong(*s,sound,true));
        },[=,this]{
            trial=game.start(temp/"trysong",temp/"try",L"--try "+std::to_wstring(d)+L":"+std::to_wstring(int(from*1000))+L" --set discord.status=0",live.job);
            if(!trial)tell(L"That did not work",L"The game could not be started.");
            else say(L"Test play. Escape in the game brings you back. Nothing of it is kept.");
        });
    }
    void turn(Page to){
        if(to!=START&&!open)return;
        commitField();
        if(recording)stopRecording();
        if(to==START){player.pause();}
        page=to;menu={};chosen.clear();
        if(to==NOTES){tab=TAB_NOTES;metronome=false;if(unit<.5f){unit=.9f;scrollAt=song.place(head)-2*kBar;}scrollTo(int(song.place(head)));}
        if(to==STAGE){if(tab==TAB_NOTES)tab=TAB_SCENES;side=SIDE_PICKED;if(open)sectionA=sectionB=sectionAt(song,int(head/song.bar()+1e-6));}
        if(to==MUSIC)side=SIDE_SONG;
        if(to==FINISH)side=SIDE_CHECKS;
        refreshClicks();
        again=true;
    }
    void home(){leave([this]{player.pause();open=false;dirty=false;unguard();turnHome();});}
    void turnHome(){page=START;retitle();readRecent();again=true;}
    // ---- Fields
    bool commitField(){
        if(field.id.empty())return true;
        const auto f=field;
        if(f.done&&!f.done(f.text)){field.wrong=true;again=true;return false;}
        if(field.id==f.id)field={};
        again=true;
        return true;
    }
    // ---- Editing notes
    std::vector<Note>& notes(){return song.notes[level];}
    Note* noteAt(int at){for(auto& n:notes())if(n.at==at)return &n;return nullptr;}
    void removeChosen(){if(chosen.empty())return;change([&]{std::erase_if(notes(),[&](auto& n){return chosen.contains(n.at);});});chosen.clear();}
    void copyChosen(){
        if(chosen.empty())return;
        copied.clear();
        const int from=*chosen.begin();
        for(auto n:notes())if(chosen.contains(n.at)){n.at-=from;copied.push_back(n);}
        say(std::to_wstring(copied.size())+(copied.size()==1?L" note copied.":L" notes copied."));
    }
    void paste(){
        if(copied.empty())return;
        const int to=onGrid(head);
        change([&]{
            const int end=to+copied.back().at+copied.back().len;
            std::erase_if(notes(),[&](auto& n){return n.at>=to&&n.at<=end;});
            chosen.clear();
            for(auto n:copied){n.at+=to;notes().push_back(n);chosen.insert(n.at);}
        });
    }
    void mirror(){
        change([&]{for(auto& n:notes())if(chosen.empty()||chosen.contains(n.at)){
            if(n.kind=='S'||n.kind=='V')n.dir=(12-n.dir)&7;
            if(n.kind=='D'&&n.dir<2)n.dir=1-n.dir;
        }});
    }
    void nudge(int by){
        if(chosen.empty())return;
        if(*chosen.begin()+by<0)return;
        change([&]{
            std::set<int> now;
            std::erase_if(notes(),[&](auto& n){return !chosen.contains(n.at)&&chosen.contains(n.at-by);});
            for(auto& n:notes())if(chosen.contains(n.at)){n.at+=by;now.insert(n.at);}
            chosen=now;
        });
    }
    unsigned draftSeed=1;
    void draftNotes(){
        const int d=level;
        const auto make=[=,this]{change([&]{song.notes[d]=draft(song,slots,parts,d,draftSeed++);});chosen.clear();say(std::to_wstring(countNotes(song.notes[d]))+L" notes. Undo brings the old ones back, and the button again gives others.");};
        if(!countNotes(song.notes[d])||draftSeed>1)make();
        else{dialog={L"Replace the notes of "+wide(kLevelNames[d])+L"?",L"The draft listens to the music and proposes new notes. Undo brings yours back.",{{L"Replace",make},{L"Cancel",[]{}}}};again=true;}
    }
    void makeEasier(){
        if(!level||!countNotes(notes())){tell(L"Nothing to make easier",level?L"This difficulty has no notes yet.":L"Simple is the easiest one. Choose a harder difficulty first.");return;}
        const auto make=[this]{const int d=level;change([&]{for(int k=d-1;k>=0;--k)song.notes[k]=easier(song,slots,parts,song.notes[k+1],k);});say(d==1?L"Simple was made from Normal.":d==2?L"Simple and Normal were made from Hard.":L"Simple, Normal and Hard were made from Extra.");};
        bool full=false;
        for(int k=0;k<level;++k)full|=countNotes(song.notes[k])>0;
        if(!full)make();
        else{dialog={L"Replace the easier levels?",L"They are made again from "+wide(kLevelNames[level])+L". Undo brings the old ones back.",{{L"Replace",make},{L"Cancel",[]{}}}};again=true;}
    }
    // ---- The window
    void render(ID2D1RenderTarget* to,float w,float h);
    /** Forgets everything that belongs to a window or a picture that is gone. */
    void forget(){p.use(nullptr);cover.Reset();picture.Reset();for(auto& r:recent)r.shown.Reset();shots.clear();booth.again();}
    void mouse(UINT m,float x,float y);
    void key(int k,bool down,bool repeat);
    void letter(wchar_t c);
    void wheel(int by,bool aside=false);
    float dpi=1,scale=1;               ///< What Windows wants, and the size of a point in pixels.
#include "desk.hpp"
};
}
