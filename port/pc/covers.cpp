/**
 * @file
 * The covers of songs, see `covers.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/catalog.h"
#include "../json.hpp"
#include "../version.hpp"
#include "copy.hpp"
#include "covers.hpp"
#include "ownsongs.hpp"
#include "finder.hpp"
#include "store.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <tuple>
#include <utility>
#include <winhttp.h>
#undef GetTickCount

namespace fs=std::filesystem;
namespace pc {
namespace {
constexpr size_t kMost=1<<20,      ///< Bytes of an answer. The longest of 60 songs had 81,000.
    kTries=5;                      ///< Releases of a song that are asked for a cover.
constexpr int kDays=30,            ///< Days until a song without a cover is asked for again.
    kPatience=10;                  ///< How often a busy server is asked again.
constexpr ULONGLONG kApart=1200,   ///< ms between two questions to MusicBrainz. It wants one a second at most.
    kWhole=15000,                  ///< ms for a question with its answer.
    kRest=60000;                   ///< ms until a song is asked for again after the network has failed.
constexpr char kStart[]="https://coverartarchive.org/release-group/", ///< What stands before the id in an address.
    kEnd[]="/front-500";           ///< And after it: the front, 500 pixels wide.

/** What is known about a song. */
struct Known {
    std::string id;                ///< The release group with the cover. Empty: there is none.
    int day=0;                     ///< When that was found out, in days since 1970.
};
/** A song to look for. */
struct Song {
    int id=-1;                     ///< Its id. -1: none.
    std::wstring title,            ///< Its title.
        artist;                    ///< Its artist.
};
std::mutex lock;                   ///< For the next three.
std::condition_variable wake;      ///< #wanted has changed.
Song wanted;                       ///< The song to look for.
std::map<int,Known> known;         ///< What has been found out, by song id.
fs::path file;                     ///< `covers.tsv`, see keepCovers().
std::string server;                ///< A stand-in for both servers, for tests. Set before the thread begins.
std::atomic<int> now_=-1;          ///< The id in #wanted, to be read without the lock.
std::jthread finder;               ///< Runs find().

/** Days since 1970. */
int today(){
    FILETIME t;
    GetSystemTimeAsFileTime(&t);
    return int((((long long)t.dwHighDateTime<<32|t.dwLowDateTime)-116444736000000000)/864000000000);
}
/** A text from UTF-8. A very long one is cut: no title or name is that long. */
std::wstring wide(const std::string& s){
    const int size=int(std::min<size_t>(s.size(),1000));
    std::wstring w(size_t(size),0);
    w.resize(size_t(size?MultiByteToWideChar(CP_UTF8,0,s.data(),size,w.data(),size):0));
    return w;
}
/** A text in UTF-8. */
std::string narrow(const std::wstring& w){
    std::string s(w.size()*3,0);
    s.resize(size_t(w.empty()?0:WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),s.data(),int(s.size()),nullptr,nullptr)));
    return s;
}
/** The usual form of all characters (NFKC): no difference between wide and narrow, and one bracket for all of a kind. */
std::wstring usual(const std::wstring& s){
    if(s.empty())return {};
    std::wstring out(s.size()*4+16,0);
    const int n=NormalizeString(NormalizationKC,s.data(),int(s.size()),out.data(),int(out.size()));
    if(n<=0)return s;                                                  // half a character in it
    out.resize(size_t(n));
    return out;
}
/** Without spaces at both ends. */
std::wstring trimmed(const std::wstring& s){
    const auto from=s.find_first_not_of(L" \t\u3000"),to=s.find_last_not_of(L" \t\u3000");
    return from==s.npos?std::wstring():s.substr(from,to-from+1);
}
/** Only letters and digits, in the form of plainText(). What is left has to be the same for two titles or names to count as the same. */
std::wstring bare(const std::wstring& s){
    auto out=plainText(usual(s));
    std::vector<WORD> kinds(out.size()+1);
    GetStringTypeW(CT_CTYPE1,out.data(),int(out.size()),kinds.data());
    size_t n=0;
    for(size_t i=0;i<out.size();++i)
        if((kinds[i]&(C1_ALPHA|C1_DIGIT)||(out[i]>=0xd800&&out[i]<0xe000))&&(out[i]<0x3099||out[i]>0x309c))out[n++]=out[i];
    out.resize(n);
    return out;
}
/** Small letters, for looking for words. As long as before. */
std::wstring lower(std::wstring s){for(auto& c:s)if(c>=L'A'&&c<=L'Z')c+=32;return s;}
/** Whether this is a letter or digit of a Latin word. */
bool latin(wchar_t c){return (c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z')||(c>=L'0'&&c<=L'9');}
/** Finds a word, not a part of a longer one. The text has small letters. Returns npos when it is not there. */
size_t wordIn(const std::wstring& s,const std::wstring& word){
    for(size_t at=0;(at=s.find(word,at))!=s.npos;++at){
        const auto end=at+word.size();
        if((!at||!latin(word[0])||!latin(s[at-1]))&&(end==s.size()||!latin(word.back())||!latin(s[end])))return at;
    }
    return s.npos;
}
/** Whether a text ends with a word. */
bool endsWith(const std::wstring& s,const std::wstring& word){
    return s.ends_with(word)&&(s.size()==word.size()||!latin(s[s.size()-word.size()-1]));
}
/** Where the guests of a text begin: "feat." and the like. npos without any. */
size_t guests(const std::wstring& low){
    size_t at=low.npos;
    for(auto* w:{L"feat",L"ft",L"featuring"})at=std::min(at,wordIn(low,w));
    return at;
}
/** A title without a last "(feat. ...)", "(... ver.)", "-GC Edit-" and so on: these are the same song. A remix is another one. */
std::wstring shorter(const std::wstring& title){
    auto t=trimmed(usual(title));
    for(;;){
        const auto low=lower(t);
        std::wstring next=t;
        if(t.size()>2){
            const wchar_t last=t.back(),first=last==L')'?L'(':last==L']'?L'[':last==L'-'||last==L'~'?last:0;
            const auto at=first?t.rfind(first,t.size()-2):t.npos;
            if(at!=t.npos&&at&&(first!=L'-'||t[at-1]==L' ')){
                const auto in=trimmed(low.substr(at+1,low.size()-at-2));
                bool same=guests(in)==0||wordIn(in,L"with")==0;
                for(auto* w:{L"ver",L"ver.",L"version",L"edit",L"size",L"tv mix"})same=same||endsWith(in,w);
                if(same)next=trimmed(t.substr(0,at));
            }
        }
        // Behind the guests may still stand that it is a remix.
        if(next==t)if(const auto at=guests(low);at!=low.npos&&at&&low[at-1]==L' '&&low.find_first_of(L"([~",at)==low.npos&&low.find(L" -",at)==low.npos)next=trimmed(t.substr(0,at));
        if(next==t||bare(next).empty())return t;
        t=next;
    }
}
/** The names in the artist of a song: all of it, and each single name. Guests do not count, because others sing with the same ones. */
std::vector<std::wstring> namesOf(const std::wstring& artist){
    auto s=usual(artist);
    s.resize(std::min(guests(lower(s)),s.size()));
    auto low=lower(s);
    std::vector<std::wstring> out;
    const auto add=[&](std::wstring n,size_t least){
        n=trimmed(n);
        if(bare(n).size()>=least&&std::find(out.begin(),out.end(),n)==out.end())out.push_back(n);
    };
    add(s,1);
    // What is no name becomes a line end, and so does what stands between names.
    const auto cut=[&](size_t at,size_t size){s.replace(at,size,size,L'\n');low.replace(at,size,size,L'\n');};
    for(auto* w:{L"arranged by",L"remixed by",L"produced by",L"music by",L"vocal by",L"mashup by",L"remix by",L"vocal:",L"cv:",L"作曲:",L"編曲:",L"曲:",L"歌:",
                 L"vs.",L"vs",L"with",L"x",L"と"}){
        const std::wstring word=w;
        const bool apart=word==L"x"||word==L"と"||word==L"with"||word.starts_with(L"vs"); // only with spaces around it, else it is a part of a name
        for(size_t at=0;(at=low.find(word,at))!=low.npos;at+=word.size()){
            const auto end=at+word.size();
            if(apart?at&&end<low.size()&&(low[at-1]==L' '||low[at-1]==L'\n')&&(low[end]==L' '||low[end]==L'\n'):!at||!latin(word[0])||!latin(low[at-1]))cut(at,word.size());
        }
    }
    for(size_t i=0;i<s.size();++i)if(std::wstring(L"/,、&()[]「」『』;×").find(s[i])!=std::wstring::npos)cut(i,1);
    for(size_t from=0;from<=s.size();){
        const auto to=std::min(s.find(L'\n',from),s.size());
        add(s.substr(from,to-from),2);
        from=to+1;
    }
    return out;
}
/** Whether a title says that it is not the song itself: karaoke, somebody else's version, a tribute, a music box. */
bool foreign(const std::wstring& title){
    const auto s=lower(usual(title));
    for(auto* w:{L"karaoke",L"cover",L"covers",L"covered",L"tribute",L"music box",L"musicbox",L"instrumental",L"off vocal",L"made famous",L"in the style of",
                 L"originally performed",L"カラオケ",L"カバー",L"カヴァー",L"歌ってみた",L"トリビュート",L"オルゴール"})
        if(wordIn(s,w)!=s.npos)return true;
    return false;
}
/** Whether this is an id of MusicBrainz: 36 characters like `0f0d76fb-4bb6-4724-a079-f5bfdd3e67fc`. */
bool isId(const std::string& s){
    if(s.size()!=36)return false;
    for(size_t i=0;i<36;++i)
        if(i==8||i==13||i==18||i==23?s[i]!='-':!((s[i]>='0'&&s[i]<='9')||(s[i]>='a'&&s[i]<='f')))return false;
    return true;
}
/** A text inside quotation marks for Lucene, in which nothing has another meaning any more. */
std::wstring phrase(const std::wstring& s){
    std::wstring out=L"\"";
    for(const wchar_t c:s){
        if(c<32)continue;
        if(wcschr(L"+-&|!(){}[]^\"~*?:\\/",c))out+=L'\\';
        out+=c;
    }
    return out+L'"';
}
/** Some texts, any of which will do. */
std::wstring anyOf(const std::vector<std::wstring>& all){
    std::wstring out=L"(";
    for(auto& s:all)out+=(out.size()>1?L" OR ":L"")+phrase(s);
    return out+L")";
}

/** Reads `covers.tsv`, once. A line that is not as it should be is passed over. */
void read(){
    static bool done=false;
    if(std::exchange(done,true))return;
    std::ifstream in(file,std::ios::binary);
    const int day=today();
    for(std::string line;std::getline(in,line);){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        const auto a=line.find('\t'),b=line.find('\t',a+1);
        if(a==line.npos||b==line.npos)continue;
        int song=0,y=0,m=0,d=0;
        const auto where=line.substr(a+1,b-a-1);
        if(sscanf_s(line.c_str(),"%d",&song)!=1||song<0||sscanf_s(line.c_str()+b+1,"%d-%d-%d",&y,&m,&d)!=3)continue;
        const std::chrono::year_month_day date{std::chrono::year(y),std::chrono::month(unsigned(m)),std::chrono::day(unsigned(d))};
        if(!date.ok())continue;
        Known k{{},int(std::chrono::sys_days(date).time_since_epoch().count())};
        if(where!="none"){
            if(!where.starts_with(kStart)||!where.ends_with(kEnd))continue;
            k.id=where.substr(sizeof kStart-1,36);
            if(!isId(k.id)||where!=kStart+k.id+kEnd)continue;
        }else if(day-k.day>=kDays||day<k.day)continue;                 // it may have a cover by now
        known[song]=k;
    }
}
/** Writes `covers.tsv`, under another name first. With the lock. */
void write(){
    const auto part=fs::path(file).concat(L".new");
    {
        std::ofstream out(part,std::ios::binary);
        for(auto& [song,k]:known){
            const std::chrono::year_month_day d{std::chrono::sys_days(std::chrono::days(k.day))};
            char date[32];
            sprintf_s(date,"%04d-%02u-%02u",int(d.year()),unsigned(d.month()),unsigned(d.day()));
            out<<song<<'\t'<<(k.id.empty()?"none":kStart+k.id+kEnd)<<'\t'<<date<<"\r\n";
        }
        out.close();
        if(!out){flow::note("Covers: cannot write covers.tsv");return;}
    }
    std::error_code e;
    fs::rename(part,file,e);
    if(e)flow::note("Covers: cannot write covers.tsv");
}

/** A question to a server. Windows does everything on threads of its own, so it can be given up at any moment. */
class Question {
    HINTERNET session=nullptr,     ///< The program's side.
        host=nullptr,              ///< The server.
        request=nullptr;           ///< The question.
    HANDLE step=CreateEventW(nullptr,FALSE,FALSE,nullptr), ///< Something is done.
        gone=CreateEventW(nullptr,TRUE,FALSE,nullptr); ///< #request is closed, and nothing comes from it any more.
    std::atomic<bool> bad=false;   ///< It did not work.
    std::atomic<DWORD> size=0;     ///< Bytes that were read.
    const std::function<bool()>& stop; ///< Whether nobody wants the answer any more.
    ULONGLONG until=GetTickCount64()+kWhole; ///< When it has taken too long.
    std::vector<char> part=std::vector<char>(1<<14); ///< What is being read. Windows may write into it until #request is closed.
    /** Called by Windows with what has happened. */
    static void CALLBACK told(HINTERNET,DWORD_PTR me,DWORD what,void*,DWORD length){
        auto* q=reinterpret_cast<Question*>(me);
        if(!q)return;
        if(what==WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING){SetEvent(q->gone);return;}
        if(what==WINHTTP_CALLBACK_STATUS_REQUEST_ERROR||what==WINHTTP_CALLBACK_STATUS_SECURE_FAILURE)q->bad=true;
        if(what==WINHTTP_CALLBACK_STATUS_READ_COMPLETE)q->size=length;
        SetEvent(q->step);
    }
    /** Waits until a step is done. False when it did not work, took too long, or nobody wants it any more. */
    bool done(BOOL begun){
        if(!begun)return false;
        while(WaitForSingleObject(step,50)!=WAIT_OBJECT_0)
            if(stop()||GetTickCount64()>until)return false;
        return !bad&&!stop();
    }
public:
    /** Prepares one. `enough` says when nobody wants the answer any more. */
    explicit Question(const std::function<bool()>& enough):stop(enough){}
    /** Cannot be copied. */
    Question(const Question&)=delete;
    /** Cannot be copied. */
    Question& operator=(const Question&)=delete;
    /** Ends it, whatever it is doing. */
    ~Question(){
        if(request&&WinHttpCloseHandle(request))WaitForSingleObject(gone,INFINITE);
        if(host)WinHttpCloseHandle(host);
        if(session)WinHttpCloseHandle(session);
        CloseHandle(step);CloseHandle(gone);
    }
    int wait=0;                    ///< Seconds after which a busy server wants to be asked again.
    /**
     * Asks.
     * @param where   Name of the server.
     * @param path    What is wanted.
     * @param answer  Gets the answer. Without it only the number is asked for.
     * @return The number of the answer, such as 200. 0 when there was none, or when it was too long.
     */
    int ask(const wchar_t* where,const std::wstring& path,std::string* answer){
        const bool test=!server.empty();
        const auto agent=L"GrooveCoasterPC/"+std::to_wstring(BuildNumber)+L" ( https://github.com/"+UpdateRepository+L" )";
        session=WinHttpOpen(agent.c_str(),test?WINHTTP_ACCESS_TYPE_NO_PROXY:WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,WINHTTP_FLAG_ASYNC);
        if(!session)return 0;
        WinHttpSetTimeouts(session,10000,10000,10000,10000);
        host=WinHttpConnect(session,test?L"127.0.0.1":where,test?INTERNET_PORT(atoi(server.c_str())):INTERNET_PORT(INTERNET_DEFAULT_HTTPS_PORT),0);
        const auto made=host?WinHttpOpenRequest(host,answer?L"GET":L"HEAD",path.c_str(),nullptr,nullptr,nullptr,test?0:WINHTTP_FLAG_SECURE):nullptr;
        if(!made)return 0;
        DWORD_PTR me=reinterpret_cast<DWORD_PTR>(this);
        DWORD off=WINHTTP_DISABLE_REDIRECTS;                           // the redirect itself says that there is a cover
        if(!WinHttpSetOption(made,WINHTTP_OPTION_CONTEXT_VALUE,&me,sizeof me)||!WinHttpSetOption(made,WINHTTP_OPTION_DISABLE_FEATURE,&off,sizeof off)||
           WinHttpSetStatusCallback(made,told,WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS|WINHTTP_CALLBACK_FLAG_SECURE_FAILURE|WINHTTP_CALLBACK_FLAG_HANDLES,0)==WINHTTP_INVALID_STATUS_CALLBACK){
            WinHttpCloseHandle(made);
            return 0;
        }
        request=made;
        if(!done(WinHttpSendRequest(request,L"Accept: application/json\r\n",DWORD(-1),nullptr,0,0,me))||!done(WinHttpReceiveResponse(request,nullptr)))return 0;
        DWORD code=0,length=sizeof code,later=0;
        if(!WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&code,&length,nullptr))return 0;
        length=sizeof later;
        if(WinHttpQueryHeaders(request,WINHTTP_QUERY_RETRY_AFTER|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&later,&length,nullptr))wait=int(std::min<DWORD>(later,30));
        if(!answer||code!=200)return int(code);
        for(;;){
            if(!done(WinHttpReadData(request,part.data(),DWORD(part.size()),nullptr)))return 0;
            if(!size)return int(code);
            if(answer->size()+size>kMost)return 0;
            answer->append(part.data(),size);
        }
    }
};
/** How a search ended. */
enum Found {
    FOUND_COVER,                   ///< With a cover.
    FOUND_NONE,                    ///< There is none for certain.
    FOUND_NOTHING                  ///< Nobody knows: the network or a server has failed.
};
/** Looks for the cover of a song. `id` gets the release group, and `rest` waits some ms and says whether to go on. */
Found search(const Song& s,std::string& id,const std::function<bool()>& enough,const std::function<bool(ULONGLONG)>& rest){
    const auto question=narrow(coverQuestion(s.title,s.artist));
    if(question.empty())return FOUND_NONE;
    std::wstring path=L"/ws/2/recording?fmt=json&limit=15&query=";
    for(const char c:question){
        wchar_t code[4]{};
        swprintf_s(code,latin(wchar_t(static_cast<unsigned char>(c)))?L"%c":L"%%%02X",static_cast<unsigned char>(c));
        path+=code;
    }
    static ULONGLONG last=0;                                           // when MusicBrainz was asked last
    const auto ask=[&](const wchar_t* where,const std::wstring& what,std::string* answer){
        int code=0;
        for(int n=0;n<=kPatience;++n){
            ULONGLONG pause=0;
            if(answer&&last)if(const auto since=GetTickCount64()-last;since<kApart)pause=kApart-since;
            if(!rest(pause))return 0;
            int later;
            {
                Question q(enough);
                if(answer)answer->clear();
                code=q.ask(where,what,answer);
                later=q.wait;
            }
            if(answer)last=GetTickCount64();
            if((code!=503&&code!=429)||!rest(ULONGLONG(std::max(later,1))*1000+500))break;
        }
        return code;
    };
    std::string answer;
    if(const int code=ask(L"musicbrainz.org",path,&answer);code!=200){
        if(!enough())flow::note("Covers: MusicBrainz does not answer, %d",code);
        return FOUND_NOTHING;
    }
    auto all=coverChoices(s.title,s.artist,answer);
    if(all.size()>kTries)all.resize(kTries);
    for(auto& one:all){
        const int code=ask(L"coverartarchive.org",L"/release-group/"+std::wstring(one.begin(),one.end())+L"/front-500",nullptr);
        if(code==200||(code>=301&&code<=308&&code!=304)){id=one;return FOUND_COVER;}
        if(code!=404){
            if(!enough())flow::note("Covers: the Cover Art Archive does not answer, %d",code);
            return FOUND_NOTHING;
        }
    }
    return FOUND_NONE;
}
/** The thread. */
void find(std::stop_token end){
    std::map<int,ULONGLONG> later;                                     // songs for which the network has failed, and when they may be asked for again
    while(!end.stop_requested()){
        Song s;
        {
            std::unique_lock l(lock);
            wake.wait_for(l,std::chrono::milliseconds(200),[&]{return end.stop_requested()||(wanted.id>=0&&!known.contains(wanted.id)&&!later.contains(wanted.id));});
            if(wanted.id>=0&&!known.contains(wanted.id))s=wanted;
        }
        if(end.stop_requested()||s.id<0)continue;
        if(const auto at=later.find(s.id);at!=later.end()){
            if(GetTickCount64()<at->second)continue;
            later.erase(at);
        }
        const std::function<bool()> enough=[&]{return end.stop_requested()||now_!=s.id;};
        const auto rest=[&](ULONGLONG ms){
            for(const auto until=GetTickCount64()+ms;!enough()&&GetTickCount64()<until;)Sleep(20);
            return !enough();
        };
        std::string id;
        Found how=FOUND_NOTHING;
        try{how=search(s,id,enough,rest);}
        catch(const std::exception&){flow::note("Covers: an answer makes no sense");}
        if(how==FOUND_NOTHING){
            if(!enough())later[s.id]=GetTickCount64()+kRest;
            continue;
        }
        flow::note("Covers: song %d, %s",s.id,how==FOUND_COVER?"found":"none");
        std::lock_guard l(lock);
        known[s.id]={id,today()};
        write();
    }
}
}
bool coversOn(){return setting("discord.status",0)&&setting("discord.covers",0);}
std::wstring coverQuestion(const std::wstring& title,const std::wstring& artist){
    const auto names=namesOf(artist);
    if(names.empty()||bare(title).empty())return {};
    std::vector<std::wstring> titles{trimmed(title)};
    if(const auto s=shorter(title);s!=titles[0])titles.push_back(s);
    return L"recording:"+anyOf(titles)+L" AND artist:"+anyOf(names);
}
std::vector<std::string> coverChoices(const std::wstring& title,const std::wstring& artist,const std::string& answer){
    const auto whole=bare(title),part=bare(shorter(title));
    std::set<std::wstring> mine;
    for(auto& n:namesOf(artist))mine.insert(bare(n));
    // Whether one of the names in a credit of MusicBrainz is the song's artist, whole.
    const auto ours=[&](const Json& credit){
        std::wstring all;
        for(auto& c:credit.items){
            const auto& who=c["artist"];
            all+=wide(c["name"].value)+wide(c["joinphrase"].value);
            if(mine.contains(bare(wide(c["name"].value)))||mine.contains(bare(wide(who["name"].value))))return true;
            for(auto& a:who["aliases"].items)if(mine.contains(bare(wide(a["name"].value))))return true;
        }
        return mine.contains(bare(all));
    };
    /** How good a release is: its kind, whether the title is the very same, whether it is official, its day. The smallest is the best. */
    using Rank=std::tuple<int,int,bool,std::string>;
    std::map<std::string,Rank> best;
    const Json root=JsonReader(answer).read();
    if(mine.empty()||whole.empty()||part.empty())return {};
    for(auto& r:root["recordings"].items){
        const auto name=wide(r["title"].value);
        if((foreign(name)&&!foreign(title))||foreign(wide(r["disambiguation"].value)))continue;
        const int off=bare(name)==whole?0:bare(shorter(name))==part?1:2;
        if(off==2||!ours(r["artist-credit"]))continue;
        for(auto& x:r["releases"].items){
            const auto& group=x["release-group"];
            const auto& id=group["id"].value;
            if(!isId(id)||foreign(wide(x["title"].value))||foreign(wide(group["title"].value)))continue;
            const auto& type=group["primary-type"].value;
            int kind=type=="Single"?0:type=="EP"?1:type=="Album"?2:3;
            bool compilation=false;
            for(auto& t:group["secondary-types"].items)compilation=compilation||t.value=="Compilation";
            kind+=compilation?3:group["secondary-types"].items.empty()?0:2;
            if(!x["artist-credit"].items.empty()&&!ours(x["artist-credit"]))kind+=3; // several artists, or another one
            const auto& date=x["date"].value;
            const Rank rank{kind,off,x["status"].value!="Official",date.empty()?"9999":date};
            if(const auto at=best.find(id);at==best.end()||rank<at->second)best[id]=rank;
        }
    }
    std::vector<std::string> out;
    for(auto& [id,rank]:best)out.push_back(id);
    std::stable_sort(out.begin(),out.end(),[&](const std::string& a,const std::string& b){return best[a]<best[b];});
    return out;
}
void keepCovers(const wchar_t* profile){file=fs::path(profile)/"covers.tsv";}
void wantCover(int song){
    if(copying()||!coversOn()||isOwn(song))song=-1;                    // nobody is asked about a song that a player has made
    if(song==now_)return;
    Song next;
    if(const auto* s=song>=0&&song<=Avatars()->lastSong?Avatars()->Song(song):nullptr;s&&(s->kind<5||s->kind>7))next={song,gameText(s->title),gameText(s->artist)};
    if(next.id>=0&&next.artist.empty())next=Song();                    // too little to be certain
    if(next.id<0&&now_<0)return;
    if(next.id>=0&&!finder.joinable()){
        read();
        // For tests: another server, only on this very computer.
        const std::string start="http://127.0.0.1:",test=settingText("covers.server","");
        if(test.starts_with(start)&&test.size()>start.size()&&test.find_first_not_of("0123456789",start.size())==test.npos)server=test.substr(start.size());
        finder=std::jthread(find);
    }
    {
        std::lock_guard l(lock);
        now_=next.id;
        wanted=std::move(next);
    }
    wake.notify_one();
}
std::string coverOf(int song){
    if(!coversOn())return {};
    std::lock_guard l(lock);
    read();                                                            // only the first time, before the thread begins
    const auto at=known.find(song);
    return at==known.end()||at->second.id.empty()?std::string():kStart+at->second.id+kEnd;
}
void closeCovers(){
    if(!finder.joinable())return;
    finder.request_stop();
    now_=-1;
    wake.notify_one();
    finder.join();
}
}
