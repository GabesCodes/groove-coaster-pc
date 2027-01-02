/**
 * @file
 * The small pictures in the lists of the editor: sceneries, stages of the arcade and objects. They are taken in the game itself, by a second hidden copy of it, once.
 * After that they are in the folder `StageCache` beside the program.
 */
#pragma once
#include "liveview.hpp"
#include "paint.hpp"
#include "plans.hpp"
#include <deque>
#include <set>
namespace editor {
/** Takes the pictures. */
class Booth {
    Game game;                         ///< Where the game is.
    fs::path cache,folder;             ///< Where the pictures are, and a folder for the work.
    IWICImagingFactory* images=nullptr;
    HWND window=nullptr;               ///< Gets a message when there are new ones.
    UINT message=0;
    HANDLE job=nullptr;                ///< Ends the game together with the editor.
    std::thread worker;
    std::mutex lock;
    std::condition_variable wake;
    std::deque<std::string> wanted;    ///< Those that were asked for last come first.
    std::set<std::string> asked;       ///< Everything that was asked for.
    std::map<std::string,ComPtr<IWICFormatConverter>> ready; ///< Read or taken, not yet on the screen.
    bool ends=false,reading=false;
    // ---- The hidden game
    custom::Live* board=nullptr;
    HANDLE map=nullptr,process=nullptr;
    std::wstring name;
    LONG number=0;
    int starts=0;
public:
    std::atomic<bool> working=false;   ///< It is taking pictures.
    std::string told;                  ///< What went wrong last, for tests. Only to be read while nothing is being done.
    std::atomic<bool> allowed=true;    ///< It may start the game. Without that it only reads those that are there.
    /** Begins. */
    void begin(const Game& g,const fs::path& temp,IWICImagingFactory* i,HWND w,UINT m,HANDLE j){
        game=g;folder=temp/"booth";cache=g.folder/"StageCache";images=i;window=w;message=m;job=j;
        worker=std::thread([this]{CoInitializeEx(nullptr,COINIT_MULTITHREADED);work();CoUninitialize();});
    }
    /** Asks for a picture: `a:<chart>:<bar>`, `s:<number of the scenery>` or `o:<name of the object>`. */
    void ask(const std::string& key){
        std::lock_guard l(lock);
        if(!asked.insert(key).second)return;
        wanted.push_front(key);
        if(wanted.size()>160){asked.erase(wanted.back());wanted.pop_back();}
        wake.notify_one();
    }
    /** Nothing that was asked for before is on the screen any more. */
    void again(){std::lock_guard l(lock);asked.clear();asked.insert(wanted.begin(),wanted.end());}
    /** Asks for many at once, for tests and for filling the folder. */
    void stock(const std::vector<std::string>& keys){std::lock_guard l(lock);for(auto& k:keys)if(asked.insert(k).second)wanted.push_back(k);wake.notify_one();}
    /** How many are still to be read or taken. */
    size_t left(){std::lock_guard l(lock);return wanted.size()+(working||reading);}
    /** A picture that was finished since the last call, or NULL. */
    ComPtr<IWICFormatConverter> take(const std::string& key){std::lock_guard l(lock);const auto it=ready.find(key);if(it==ready.end())return nullptr;auto b=it->second;ready.erase(it);return b;}
    /** Ends. */
    void end(){
        if(worker.joinable()){{std::lock_guard l(lock);ends=true;}wake.notify_one();worker.join();}
        if(board)board->stop=1;
        if(process){WaitForSingleObject(process,800);CloseHandle(process);process=nullptr;}
    }
private:
    fs::path fileOf(const std::string& key)const{
        std::string n=key.substr(2);
        if(key[0]=='a')std::replace(n.begin(),n.end(),':','.');
        else n=(key[0]=='s'?"scene-":"object-")+n;
        std::string safe;
        for(char c:n)if(std::isalnum(static_cast<unsigned char>(c))||c=='.'||c=='-'||c=='_')safe+=c;else if(c==' ')safe+='_';else{char b[8];snprintf(b,sizeof b,"%02x",unsigned(static_cast<unsigned char>(c)));safe+=b;}
        return cache/(safe+".jpg");
    }
    bool load(const std::string& key){
        ComPtr<IWICFormatConverter> c;
        if(!read(key,c))return false;
        std::lock_guard l(lock);
        ready[key]=c;
        return true;
    }
public:
    /** Whether a picture is in the folder. */
    bool has(const std::string& key)const{std::error_code e;return fs::is_regular_file(fileOf(key),e);}
    /** Reads one from there at once. */
    bool read(const std::string& key,ComPtr<IWICFormatConverter>& c)const{
        const auto f=fileOf(key);
        if(!has(key))return false;
        ComPtr<IWICBitmapDecoder> d;ComPtr<IWICBitmapFrameDecode> frame;ComPtr<IWICBitmap> own;
        if(FAILED(images->CreateDecoderFromFilename(f.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&d))||FAILED(d->GetFrame(0,&frame))||FAILED(images->CreateBitmapFromSource(frame.Get(),WICBitmapCacheOnLoad,&own))||
           FAILED(images->CreateFormatConverter(&c))||FAILED(c->Initialize(own.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))){c.Reset();return false;}
        return true;
    }
private:
    void work(){
        for(;;){
            std::vector<std::string> now;
            {
                std::unique_lock l(lock);
                if(!wake.wait_for(l,std::chrono::seconds(20),[&]{return ends||!wanted.empty();})){l.unlock();rest();continue;}
                if(ends)return;
                reading=true;
                // a handful of the same kind, because they fit into one song
                const char kind=wanted.front()[0];
                const size_t most=kind=='o'?24:5;
                for(auto it=wanted.begin();it!=wanted.end()&&now.size()<most;)if((*it)[0]==kind){now.push_back(*it);it=wanted.erase(it);}else ++it;
            }
            bool any=false;
            std::erase_if(now,[&](auto& k){const bool there=load(k);any|=there;return there;});
            if(any)PostMessageW(window,message,0,0);
            if(now.empty()){reading=false;continue;}
            working=true;
            PostMessageW(window,message,0,0);
            shoot(now);
            working=reading=false;
            PostMessageW(window,message,0,0);
        }
    }
    /** Ends the game when nobody has wanted a picture for a while. */
    void rest(){
        if(!process)return;
        board->stop=1;
        if(WaitForSingleObject(process,3000)!=WAIT_OBJECT_0)TerminateProcess(process,0);
        CloseHandle(process);process=nullptr;board->stop=0;starts=0;
    }
    bool over(){std::lock_guard l(lock);return ends;}
    bool start(){
        if(!allowed||!game.missing().empty())return false;
        std::error_code e;
        if(!board){
            fs::create_directories(folder/"songs",e);fs::create_directories(cache,e);
            name=L"Local\\GC-Booth-"+std::to_wstring(GetTickCount64())+L"-"+std::to_wstring(GetCurrentProcessId());
            map=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(custom::Live),name.c_str());
            if(map)board=static_cast<custom::Live*>(MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,sizeof(custom::Live)));
            if(!board)return false;
            board->size=sizeof(custom::Live);board->frame=100;board->level=2;board->mark=custom::kLiveMark;
        }
        if(process&&WaitForSingleObject(process,0)==WAIT_OBJECT_0){CloseHandle(process);process=nullptr;}
        if(!process){
            if(++starts>4)return false;
            process=game.start(folder/"songs",folder/"live",L"--live \""+name+L"\" --set volume.music=0 --set discord.status=0 --set picture.smooth=0 --set picture.modern=0",job);
            if(process)SetPriorityClass(process,BELOW_NORMAL_PRIORITY_CLASS);
        }
        return process!=nullptr;
    }
    /** Takes some pictures of the same kind. */
    void shoot(const std::vector<std::string>& keys){
        Song s;
        s.id="editor-booth";s.title="Picture";s.tempo=150;s.sound=2;s.first=s.lead=0;s.fade=0;
        std::vector<double> beats;
        const char kind=keys[0][0];
        if(kind=='o'){                                                 // one giant after the other before a dark sky
            Section x;
            x.scene=STARFIELD;x.palette=21;x.energy=0;x.move=0;x.camera=5;
            s.sections={x};
            for(size_t i=0;i<keys.size();++i){s.moments.push_back({int(12+i*3)*kBeat,int(2.6*kBeat),Moment::SLAM,4,1,keys[i].substr(2)});beats.push_back(13.3+double(i)*3);}
            s.end=s.seconds((12+double(keys.size())*3+8)*kBeat);
        }else{
            for(size_t i=0;i<keys.size();++i){
                Section x;
                x.bar=i?int(i)*7+1:0;x.seed=unsigned(i)*7+3;
                if(kind=='a'){const auto at=keys[i].rfind(':');x.from=keys[i].substr(2,at-2);x.take=atoi(keys[i].c_str()+at+1);}
                else{x.scene=atoi(keys[i].c_str()+2);x.palette=(x.scene*7+3)%kPaletteCount;x.energy=1;x.move=1;}
                s.sections.push_back(x);
                beats.push_back(x.bar*4+(kind=='a'?11:17.5));
            }
            s.end=s.seconds((double(keys.size())*7+4)*kBar);
        }
        s.end=std::max(s.end,70.);s.from=10;s.to=25;
        s.notes[2]={{2*kBeat,0,'o'}};
        if(!start()){told="the game did not start";return;}
        const auto wait=[&](auto f,ULONGLONG most){const auto t=GetTickCount64();while(!f()){if(over()||GetTickCount64()-t>most||board->state==custom::LIVE_FAILED||WaitForSingleObject(process,0)==WAIT_OBJECT_0)return false;Sleep(3);}return true;};
        try{
            const auto bytes=packLive(s);
            for(int i=0;;++i)try{writeWhole(folder/"songs"/"live.gcsong",bytes);break;}catch(const Trouble&){if(i>60)return;Sleep(25);}
        }catch(const Trouble& q){told=q.why;return;}catch(const std::exception& q){told=q.what();return;}
        const LONG mine=++number;
        board->frame=LONG(beats[0]*60/s.tempo*60);
        InterlockedExchange(&board->wanted,mine);
        if(!wait([&]{return board->loaded==mine&&board->state==custom::LIVE_SHOWS;},45000)){told="it does not load: state "+std::to_string(board->state)+", "+std::to_string(board->loaded)+" of "+std::to_string(mine)+(WaitForSingleObject(process,0)==WAIT_OBJECT_0?", the game has ended":"");return;}
        for(size_t i=0;i<keys.size();++i){
            const LONG f=LONG(beats[i]*60/s.tempo*60);
            board->frame=f;
            if(!wait([&]{return board->shown==f&&board->loaded==mine;},6000)){told="no picture of "+keys[i];return;}
            keep(keys[i],const_cast<const unsigned*>(board->pixels[board->picture%3]),kind=='o');
        }
        PostMessageW(window,message,0,0);
    }
    /** Writes a picture, smaller. */
    void keep(const std::string& key,const unsigned* px,bool square){
        ComPtr<IWICBitmap> b;ComPtr<IWICBitmapClipper> cut;ComPtr<IWICBitmapScaler> fit;ComPtr<IWICFormatConverter> plain;ComPtr<IWICStream> out;ComPtr<IWICBitmapEncoder> encoder;ComPtr<IWICBitmapFrameEncode> frame;
        const UINT w=custom::kLiveWide,h=custom::kLiveHigh;
        const WICRect r=square?WICRect{0,160,int(w),int(w)}:WICRect{0,0,int(w),int(h)};
        const UINT sw=square?150:180,sh=square?150:320;
        const auto file=fileOf(key),part=fs::path(file).concat(L".tmp");
        if(FAILED(images->CreateBitmapFromMemory(w,h,GUID_WICPixelFormat32bppBGR,w*4,w*h*4,reinterpret_cast<BYTE*>(const_cast<unsigned*>(px)),&b))||FAILED(images->CreateBitmapClipper(&cut))||FAILED(cut->Initialize(b.Get(),&r))||
           FAILED(images->CreateBitmapScaler(&fit))||FAILED(fit->Initialize(cut.Get(),sw,sh,WICBitmapInterpolationModeFant))||FAILED(images->CreateFormatConverter(&plain))||FAILED(plain->Initialize(fit.Get(),GUID_WICPixelFormat24bppBGR,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))||
           FAILED(images->CreateStream(&out))||FAILED(out->InitializeFromFilename(part.c_str(),GENERIC_WRITE))||FAILED(images->CreateEncoder(GUID_ContainerFormatJpeg,nullptr,&encoder))||FAILED(encoder->Initialize(out.Get(),WICBitmapEncoderNoCache))||FAILED(encoder->CreateNewFrame(&frame,nullptr)))return;
        WICPixelFormatGUID f=GUID_WICPixelFormat24bppBGR;
        if(FAILED(frame->Initialize(nullptr))||FAILED(frame->SetSize(sw,sh))||FAILED(frame->SetPixelFormat(&f))||FAILED(frame->WriteSource(plain.Get(),nullptr))||FAILED(frame->Commit())||FAILED(encoder->Commit()))return;
        frame.Reset();encoder.Reset();out.Reset();
        MoveFileExW(part.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING);
        load(key);
    }
};
}
