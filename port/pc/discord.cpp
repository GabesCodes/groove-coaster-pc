/**
 * @file
 * The status on Discord, see `discord.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/selectmusic.h"
#include "../../decomp/src/tune.h"
#include "../version.hpp"
#include "copy.hpp"
#include "courses.hpp"
#include "covers.hpp"
#include "discord.hpp"
#include "finder.hpp"
#include "free_play.hpp"
#include "pages.hpp"
#include "practice.hpp"
#include "records.hpp"
#include "room.hpp"
#include "store.hpp"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#undef GetTickCount

namespace pc {
namespace {
/** Kinds of messages. */
enum Kind : unsigned {SAY_HELLO,   ///< The first one, with the number of the application.
    SAY_THIS,                      ///< An order, or its answer.
    SAY_BYE,                       ///< The other side ends it, and says why.
    SAY_PING,                      ///< Whether somebody is still there.
    SAY_PONG                       ///< The answer: the same text.
};
constexpr unsigned kLongest=1<<16; ///< Bytes of a message that is read.
constexpr ULONGLONG kApart=4000,   ///< ms between two messages. Discord takes five in twenty seconds.
    kAgain=15000,                  ///< ms between two looks for Discord.
    kPatience=2000;                ///< ms for a piece of a message. Discord is on the same computer.
constexpr size_t kLetters=120;     ///< Letters of a line at most.
/** The picture without a cover: the invader with headphones on the front of the first soundtrack of Groove Coaster. Discord loads it from the
 * Cover Art Archive, as it does with covers. */
constexpr char kIcon[]="https://coverartarchive.org/release-group/e528d233-9b53-498e-914d-4d8658dcda4f/front-500";

/** What friends see. */
struct Status {
    std::string what,              ///< First line, in UTF-8.
        how,                       ///< Second line. May be empty.
        cover,                     ///< Address of the picture: the cover of the song, else #kIcon.
        title;                     ///< For whoever points at the picture: title of the song, or name of the game.
    long long since=0;             ///< When the song began, in seconds since 1970. 0: no time is shown.
    int here=0;                    ///< Players in the room, 0 without one.
    /** The same. */
    bool operator==(const Status&)const=default;
};
std::mutex lock;                   ///< For the next three.
std::condition_variable wake;      ///< One of them has changed.
Status wanted;                     ///< What is to be shown.
bool shows=false;                  ///< Whether anything is.
std::string number_;               ///< The number of the application.
std::atomic<DiscordState> state=DISCORD_OFF; ///< See discordState().
std::jthread speaker;              ///< Runs speak().

/** UTF-8. A line that is too long ends with three dots, and one with a single letter gets a space: Discord wants two at least. */
std::string plain(std::wstring s){
    if(s.size()>kLetters){
        s.resize(kLetters-1);
        if(s.back()>=0xd800&&s.back()<0xdc00)s.pop_back();             // half a letter
        s+=L'…';
    }
    if(s.size()==1)s+=L' ';
    std::string out(s.size()*3,0);
    out.resize(size_t(s.empty()?0:std::max(0,WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),out.data(),int(out.size()),nullptr,nullptr))));
    return out;
}
/** A text in JSON. */
std::string quoted(const std::string& s){
    std::string out="\"";
    for(const char c:s){
        if(c=='"'||c=='\\')(out+='\\')+=c;
        else if(static_cast<unsigned char>(c)<32){char code[8];sprintf_s(code,"\\u%04x",c);out+=code;}
        else out+=c;
    }
    return out+'"';
}
/** The value behind a name in JSON, as far as it is a word or a number. Enough for the short answers that matter here. */
std::string valueOf(const std::string& json,const char* name){
    auto at=json.find("\""+std::string(name)+"\"");
    if(at==json.npos)return {};
    at=json.find_first_not_of(" :\t\r\n\"",at+strlen(name)+2);
    if(at==json.npos)return {};
    const auto end=json.find_first_of("\",}\r\n",at);
    return json.substr(at,std::min<size_t>(end==json.npos?json.npos:end-at,60));
}

/** The connection. Everything has a time limit, so that a program that hangs holds nobody. */
class Line {
    HANDLE pipe=INVALID_HANDLE_VALUE, ///< It.
        done=CreateEventW(nullptr,TRUE,FALSE,nullptr); ///< A piece was moved.
    /** Moves a piece of a message. False when that does not work in time. */
    bool move(bool out,void* data,DWORD size){
        OVERLAPPED o{};
        o.hEvent=done;
        ResetEvent(done);
        DWORD moved=0;
        const BOOL now=out?WriteFile(pipe,data,size,nullptr,&o):ReadFile(pipe,data,size,nullptr,&o);
        if(!now&&GetLastError()!=ERROR_IO_PENDING)return false;
        if(WaitForSingleObject(done,DWORD(kPatience))!=WAIT_OBJECT_0)CancelIoEx(pipe,&o);
        return GetOverlappedResult(pipe,&o,&moved,TRUE)&&moved==size;
    }
public:
    /** Makes one that leads nowhere yet. */
    Line()=default;
    /** Cannot be copied. */
    Line(const Line&)=delete;
    /** Cannot be copied. */
    Line& operator=(const Line&)=delete;
    /** Ends it. */
    ~Line(){close();CloseHandle(done);}
    /** Whether it leads somewhere. */
    bool open()const{return pipe!=INVALID_HANDLE_VALUE;}
    /** Ends it. */
    void close(){if(open())CloseHandle(std::exchange(pipe,INVALID_HANDLE_VALUE));}
    /** Looks for Discord. More than one can run, each with a pipe of its own. */
    bool find(const std::string& name){
        for(int n=0;n<10&&!open();++n)
            pipe=CreateFileA(("\\\\.\\pipe\\"+name+std::to_string(n)).c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,FILE_FLAG_OVERLAPPED|SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION,nullptr);
        return open();
    }
    /** Sends a message, in one piece. */
    bool say(Kind kind,const std::string& text){
        std::string all(8,0);
        const unsigned head[2]={kind,unsigned(text.size())};
        memcpy(all.data(),head,8);
        all+=text;
        if(move(true,all.data(),DWORD(all.size())))return true;
        close();
        return false;
    }
    /** Takes a message if there is one. Closes the line when it is broken. */
    bool hear(unsigned& kind,std::string& text){
        DWORD there=0;
        if(!open())return false;
        if(!PeekNamedPipe(pipe,nullptr,0,nullptr,&there,nullptr)){close();return false;}
        if(there<8)return false;
        unsigned head[2]{};
        if(!move(false,head,8)||head[1]>kLongest){close();return false;}
        kind=head[0];
        text.assign(head[1],0);
        if(head[1]&&!move(false,text.data(),head[1])){close();return false;}
        return true;
    }
};
/** The order to show this, or nothing. */
std::string order(const Status* s,unsigned nonce,bool simple){
    auto out="{\"cmd\":\"SET_ACTIVITY\",\"nonce\":\""+std::to_string(nonce)+"\",\"args\":{\"pid\":"+std::to_string(GetCurrentProcessId());
    if(s){
        out+=",\"activity\":{\"type\":0,";
        if(!simple)out+="\"status_display_type\":2,";                  // friends' lists have the first line then, not only the name of the game
        out+="\"details\":"+quoted(s->what);
        if(!s->how.empty())out+=",\"state\":"+quoted(s->how);
        if(s->since)out+=",\"timestamps\":{\"start\":"+std::to_string(s->since)+"}";
        if(s->here)out+=",\"party\":{\"id\":\"gc-"+std::to_string(GetCurrentProcessId())+"\",\"size\":["+std::to_string(s->here)+","+std::to_string(kSeats)+"]}";
        if(!simple)out+=",\"assets\":{\"large_image\":"+quoted(s->cover)+",\"large_text\":"+quoted(s->title)+"}";
        out+="}";
    }
    return out+"}}";
}
/** The thread. */
void speak(std::stop_token end,std::string name){
    Line line;
    bool ready=false,              // Discord has said hello
        shown=false,               // it shows #sent
        simple=false,              // without what older ones do not know
        tried=false;               // #simple did not help
    Status sent;
    unsigned nonce=0;
    ULONGLONG last=0,next=0,since=0;
    std::string refused;           // the application that was refused
    while(!end.stop_requested()){
        Status want;
        bool on;
        std::string app;
        {
            std::unique_lock l(lock);
            wake.wait_for(l,std::chrono::milliseconds(200));
            want=wanted;on=shows;app=number_;
        }
        const auto now=GetTickCount64();
        if(!on){
            if(line.open()){if(shown)line.say(SAY_THIS,order(nullptr,++nonce,simple));line.close();flow::note("Discord: switched off");}
            ready=shown=false;refused.clear();next=0;
            state=DISCORD_OFF;
            continue;
        }
        if(refused==app){state=DISCORD_REFUSED;continue;}
        if(!line.open()){
            if(ready)flow::note("Discord: it has gone");
            ready=shown=false;
            state=DISCORD_AWAY;
            if(now<next)continue;
            next=now+kAgain;
            if(!line.find(name)||!line.say(SAY_HELLO,"{\"v\":1,\"client_id\":"+quoted(app)+"}"))continue;
            since=now;
        }
        unsigned kind=0;
        std::string text;
        while(line.hear(kind,text)){
            if(kind==SAY_PING)line.say(SAY_PONG,text);
            else if(kind==SAY_BYE){
                const auto code=valueOf(text,"code");
                flow::note("Discord: it ends the connection, %s %s",code.c_str(),valueOf(text,"message").c_str());
                if(code=="4000"||code=="4004")refused=app;             // it does not know the application
                line.close();
            }else if(kind==SAY_THIS&&valueOf(text,"evt")=="READY"){
                if(!ready)flow::note("Discord: connected");
                ready=true;last=0;
            }else if(kind==SAY_THIS&&valueOf(text,"evt")=="ERROR"){
                flow::note("Discord: an order was refused, %s",valueOf(text,"code").c_str());
                shown=false;
                if(simple&&tried){refused=app;line.close();}
                tried=simple;simple=true;
            }
        }
        if(!ready){
            if(line.open()&&now-since>10000)line.close();
            continue;
        }
        state=DISCORD_ON;
        if((shown&&want==sent)||(last&&now-last<kApart))continue;
        if(line.say(SAY_THIS,order(&want,++nonce,simple))){sent=want;shown=true;last=now;}
    }
    if(line.open()&&shown)line.say(SAY_THIS,order(nullptr,++nonce,simple));
}

/** "Hard 12". */
std::wstring chartName(const SongData& s,int d){return std::wstring(difficultyName(d))+L" "+std::to_wstring(std::clamp(int(s.level[d]),1,15));}
/** What the player does now. */
Status look(){
    static long long begun=0;      // when the song would have begun if it had never been paused, in ms since 1970
    Status s;
    std::wstring what=L"In the menus",how;
    const bool plays=flow::hasTask("CGameMainTask"),result=flow::hasTask("CResultTask"),ready=flow::hasTask("CDifficultyTask");
    bool runs=false;
    if(plays||result||ready){
        const int id=Options()->stageId,d=std::clamp<int>(Options()->difficulty,0,3);
        const auto* song=id>=0&&id<=Avatars()->lastSong?Avatars()->Song(id):nullptr;
        if(!song||(song->kind>=5&&song->kind<=7))what=L"Tutorial";
        else{
            const auto artist=gameText(song->artist);
            what=gameText(song->title)+(artist.empty()?L"":L" – "+artist);
            how=chartName(*song,d);
            // The status goes out at once, and again when there is a cover. Without Discord nobody would see it, so nobody is asked.
            if(plays&&state==DISCORD_ON)wantCover(id);
            s.cover=coverOf(id);
            s.title=plain(gameText(song->title));
        }
        runs=plays&&Tune()&&Tune()->Step()==STEP_PLAY;
        const auto add=[&](const wchar_t* more){how+=(how.empty()?L"":L"  ·  ")+std::wstring(more);};
        if(ready)how=L"Getting ready";
        else if(result)add(L"Result");
        else if(matchWaits())how=L"Waiting for friends";
        else if(practiceOn()){add(L"Practice");runs=false;}            // it goes back and forth, so there is no time
        else if(runs&&panelOpen()){add(L"Paused");runs=false;}
        if(matchOn())add(L"Link Play");
        else if(!courseView().name.empty())add(L"Course");
    }else if(flow::hasTask("CSelectMusicTask")){
        what=L"Choosing a song";
        how=inRoom()?L"Link Play room":freePlay()?L"Free Play":L"";
    }else if(flow::hasTask("CDemoLoopTask"))what=L"Title screen";
    if(runs){
        FILETIME t;
        GetSystemTimeAsFileTime(&t);
        const long long now=(((long long)t.dwHighDateTime<<32|t.dwLowDateTime)-116444736000000000)/10000,from=now-std::max(0,int(Tune()->frame))*1000LL/60;
        if(!begun||std::abs(from-begun)>1500)begun=from;               // the clocks of game and computer may differ a little
        s.since=begun/1000;
    }else begun=0;
    if(inRoom())s.here=std::max(1,roomPlayers());
    s.what=plain(what);s.how=plain(how);
    if(s.cover.empty()){s.cover=kIcon;s.title="Groove Coaster 4MAX";}
    return s;
}
}
DiscordState discordState(){return !setting("discord.status",0)?DISCORD_OFF:number_.empty()?DISCORD_NO_NUMBER:state.load();}
void watchDiscord(){
    static int turn=0;
    if(copying()||++turn%10)return;
    const bool on=setting("discord.status",0)!=0;
    if(!on&&!speaker.joinable())return;
    auto app=settingText("discord.app",DiscordApplication);
    if(app.size()<15||app.size()>25||app.find_first_not_of("0123456789")!=app.npos)app.clear();
    const bool shall=on&&!app.empty();
    const auto now=shall?look():Status{};
    if(!shall||!coversOn())wantCover(-1);                                      // switched off: what is going on is stopped
    std::lock_guard l(lock);
    if(shall==shows&&now==wanted&&app==number_)return;
    wanted=now;shows=shall;number_=app;
    if(shall&&!speaker.joinable())speaker=std::jthread(speak,settingText("discord.pipe","discord-ipc-"));
    wake.notify_one();
}
void closeDiscord(){
    if(!speaker.joinable())return;
    speaker.request_stop();
    wake.notify_one();
    speaker.join();
}
}
