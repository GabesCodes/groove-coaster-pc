/**
 * @file
 * The live picture: a hidden copy of the game that shows the song that is being made, see `port/custom/live.hpp`. Also starts the game for a test play.
 */
#pragma once
#include "../custom/live.hpp"
#include "files.hpp"
#include <condition_variable>
#include <optional>
namespace editor {
/** Where the game is. */
struct Game {
    fs::path folder,                   ///< The folder of this program, with `gc471_pc.exe` in it.
        base,                          ///< The folder of the 4.71 game data.
        update;                        ///< That of the update, or empty.
    /** Looks for it. */
    void find(){
        wchar_t p[MAX_PATH]{};
        GetModuleFileNameW(nullptr,p,MAX_PATH);
        folder=fs::path(p).parent_path();
        std::ifstream in(folder/"game-data.ini");
        for(std::string line;std::getline(in,line);){
            while(!line.empty()&&(line.back()=='\r'||line.back()==' '))line.pop_back();
            const auto at=line.find('=');
            if(line.empty()||line[0]=='#'||at==line.npos)continue;
            const auto v=line.substr(at+1);
            const fs::path path(std::u8string(v.begin(),v.end()));
            if(line.compare(0,at,"game471")==0)base=path;
            if(line.compare(0,at,"diff474")==0)update=path;
        }
        const auto env=[&](const wchar_t* n,fs::path& to){if(to.empty()&&GetEnvironmentVariableW(n,p,MAX_PATH))to=p;};
        env(L"GC471_GAME_DIR",base);
        if(!fs::exists(folder/"game-data.ini"))env(L"GC474_DIFF_DIR",update);
    }
    /** Why it cannot be started, or nothing. */
    std::string missing()const{
        std::error_code e;
        if(!fs::is_regular_file(folder/"gc471_pc.exe",e))return "gc471_pc.exe has to be in the same folder as the editor.";
        if(base.empty()||!fs::is_directory(base/"data",e))return "Choose the folder of the game data in Play.exe first.";
        return {};
    }
    /** Starts it with other folders for songs and for everything that it writes. */
    HANDLE start(const fs::path& songs,const fs::path& profile,const std::wstring& rest,HANDLE job)const{
        std::error_code e;
        fs::create_directories(profile,e);
        SetEnvironmentVariableW(L"GC471_GAME_DIR",base.c_str());SetEnvironmentVariableW(L"GC474_DIFF_DIR",update.empty()?nullptr:update.c_str());SetEnvironmentVariableW(L"GC_CUSTOM_DIR",songs.c_str());
        auto line=L"\""+(folder/"gc471_pc.exe").wstring()+L"\" --profile \""+profile.wstring()+L"\" "+rest;
        STARTUPINFOW s{};
        s.cb=sizeof s;
        PROCESS_INFORMATION p{};
        if(!CreateProcessW(nullptr,line.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED,nullptr,folder.c_str(),&s,&p))return nullptr;
        if(job)AssignProcessToJobObject(job,p.hProcess);
        ResumeThread(p.hThread);CloseHandle(p.hThread);
        return p.hProcess;
    }
};
/** The live picture. */
class LiveView {
    Game game;                         ///< Where the game is.
    fs::path folder;                   ///< A folder for its files.
    custom::Live* board=nullptr;       ///< The shared memory.
    HANDLE map=nullptr,process=nullptr;
    std::wstring name;                 ///< Name of the memory.
    std::thread worker;                ///< Makes the charts.
    std::mutex lock;
    std::condition_variable wake;
    std::optional<Song> next;          ///< The song to show next.
    std::string told;                  ///< What went wrong.
    bool ends=false,busy=false;
    LONG number=0;                     ///< Number of the last chart.
    int starts=0;                      ///< How often the game was started.
    void work(){
        for(;;){
            std::optional<Song> s;
            {
                std::unique_lock l(lock);
                busy=false;
                wake.wait(l,[&]{return ends||next;});
                if(ends)return;
                s=std::move(next);next.reset();busy=true;
            }
            std::string why;
            try{
                const auto bytes=packLive(*s);
                for(int i=0;;++i)try{writeWhole(folder/"songs"/"live.gcsong",bytes);break;}catch(const Trouble&){if(i>60)throw;Sleep(25);} // the game is reading it just now
                std::lock_guard l(lock);
                board->wanted=++number;
            }catch(const Trouble& t){why=t.why;}catch(const std::exception& e){why=e.what();}
            std::lock_guard l(lock);
            told=why;
        }
    }
public:
    HANDLE job=nullptr;                ///< Ends all copies of the game together with this program.
    LONG seen=0;                       ///< Number of the last picture that was drawn.
    /** Begins. */
    void begin(const Game& g,const fs::path& temp){
        game=g;folder=temp;
        std::error_code e;
        fs::create_directories(folder/"songs",e);
        name=L"Local\\GC-Editor-"+std::to_wstring(GetTickCount64())+L"-"+std::to_wstring(GetCurrentProcessId());
        map=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(custom::Live),name.c_str());
        if(map)board=static_cast<custom::Live*>(MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,sizeof(custom::Live)));
        if(!board)return;
        board->size=sizeof(custom::Live);board->frame=60;board->level=2;board->mark=custom::kLiveMark;
        job=CreateJobObjectW(nullptr,nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION l{};
        l.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job,JobObjectExtendedLimitInformation,&l,sizeof l);
        worker=std::thread([this]{work();});
    }
    /** Shows a song. Only the last one that was asked for counts. */
    void show(const Song& s){{std::lock_guard l(lock);next=s;}wake.notify_one();}
    /** Once a frame: which moment of which difficulty. Starts the game when it is not there. */
    void frame(int level,double seconds,bool plays){
        if(!board)return;
        board->frame=LONG(std::lround(seconds*60));
        board->plays=plays;
        std::lock_guard l(lock);
        if(board->level!=level&&number){board->level=level;board->wanted=++number;}
        board->level=level;
        const bool gone=process&&WaitForSingleObject(process,0)==WAIT_OBJECT_0;
        if(gone){CloseHandle(process);process=nullptr;}
        if(!process&&number&&starts<4&&game.missing().empty()){
            ++starts;
            board->state=custom::LIVE_STARTS;
            process=game.start(folder/"songs",folder/"live",L"--live \""+name+L"\" --set volume.music=0 --set discord.status=0 --set picture.smooth=0 --set picture.modern=0",job);
        }
    }
    /** The last picture, or NULL. */
    const unsigned* picture()const{return board&&board->picture?const_cast<const unsigned*>(board->pixels[board->picture%3]):nullptr;}
    LONG count()const{return board?board->picture:0;}
    /** Whether the picture shows this moment of the song as it is now. */
    bool shows(double seconds){return current()&&board->shown==std::clamp(LONG(std::lround(seconds*60)),1l,std::max(1l,LONG(board->last)));}
    /** The game cannot show it, and waiting does not help. */
    bool broken()const{return !game.missing().empty()||(board&&board->state==custom::LIVE_FAILED)||starts>=4;}
    /** Whether the picture shows the song as it is now. */
    bool current(){std::lock_guard l(lock);return board&&!next&&!busy&&number&&board->loaded==number&&board->state==custom::LIVE_SHOWS;}
    /** What stands in the place of the picture, or under it. Empty when all is well. */
    std::string says(){
        if(const auto m=game.missing();!m.empty())return m;
        std::lock_guard l(lock);
        if(!told.empty())return told;
        if(board&&board->state==custom::LIVE_FAILED)return "The game cannot show this song.";
        if(starts>=4&&!process)return "The live picture has ended. Save your song and start the editor again.";
        if(!board||!board->picture)return number?"The game is starting...":"";
        return {};
    }
    /** Ends. */
    void end(){
        if(worker.joinable()){{std::lock_guard l(lock);ends=true;}wake.notify_one();worker.join();}
        if(board)board->stop=1;
        if(process){WaitForSingleObject(process,1500);CloseHandle(process);process=nullptr;}
        if(job)CloseHandle(job);
        job=nullptr;
    }
};
}
