/**
 * @file
 * Files of the PC edition in the folder of the profile, see `store.hpp`.
 */
#include "../flow/flow.hpp"
#include "store.hpp"
#include <dbghelp.h>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

namespace fs=std::filesystem;
namespace pc {
namespace {
fs::path file;                     ///< Full path of `pc.ini`. Empty before openSettings().
std::map<std::string,std::string> values; ///< What is in it, also names that this version does not know.
constexpr size_t kNewest=10,       ///< Copies of the card that stay in any case.
    kDays=14;                      ///< Days of which the newest copy stays.

/** Reads a whole file. Empty when that does not work. */
std::string content(const fs::path& path){
    std::ifstream in(path,std::ios::binary);
    std::ostringstream out;
    out<<in.rdbuf();
    return in?out.str():std::string();
}
/** Whether this is a complete card: the mark of `saves.cpp` is at both ends. */
bool complete(const std::string& card){
    constexpr char mark[]="GCARC001";
    return card.size()>64&&!card.compare(0,8,mark,8)&&!card.compare(card.size()-8,8,mark,8);
}
/**
 * Writes a file under another name first, so that a write that breaks off does no damage.
 * @param path  The file.
 * @param text  What it shall contain.
 * @return Whether it worked.
 */
bool replace(const fs::path& path,const std::string& text){
    const auto part=fs::path(path).concat(L".new");
    {
        std::ofstream out(part,std::ios::binary);
        out<<text;
        out.close();
        if(!out)return false;
    }
    std::error_code e;
    fs::rename(part,path,e);
    return !e;
}
/** The time now as `2026-12-23-190512`. */
std::string stamp(){
    SYSTEMTIME t;
    GetLocalTime(&t);
    char out[32];
    sprintf_s(out,"%04d-%02d-%02d-%02d%02d%02d",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
    return out;
}
/** The copies of the card, newest first. Their names sort by time. */
std::vector<fs::path> copies(const fs::path& folder){
    std::vector<fs::path> out;
    std::error_code e;
    for(auto& f:fs::directory_iterator(folder,e)){
        const auto name=f.path().filename().wstring();
        if(name.size()==28&&name.starts_with(L"arcade-")&&name.ends_with(L".sav"))out.push_back(f.path());
    }
    std::sort(out.rbegin(),out.rend());
    return out;
}
fs::path crashes;                  ///< The profile's folder, for crashed().
bool telling=false;                ///< There is a player who can read a message.
LPTOP_LEVEL_EXCEPTION_FILTER before=nullptr; ///< What handled crashes until now: it writes them to the log.
/**
 * Called by Windows for an exception that nobody handles.
 * @param e  The exception and the state of the processor.
 * @return Has Windows end the program without a message.
 */
LONG WINAPI crashed(EXCEPTION_POINTERS* e){
    static long busy=0;
    if(InterlockedExchange(&busy,1))return EXCEPTION_EXECUTE_HANDLER;  // a crash in here
    const auto folder=crashes/("crash-"+stamp());
    std::error_code error;
    fs::create_directories(folder,error);
    const HANDLE dump=CreateFileW((folder/"crash.dmp").c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(dump!=INVALID_HANDLE_VALUE){
        MINIDUMP_EXCEPTION_INFORMATION what{GetCurrentThreadId(),e,FALSE};
        MiniDumpWriteDump(GetCurrentProcess(),GetCurrentProcessId(),dump,
            MINIDUMP_TYPE(MiniDumpWithDataSegs|MiniDumpWithIndirectlyReferencedMemory|MiniDumpWithThreadInfo),&what,nullptr,nullptr);
        CloseHandle(dump);
    }
    if(before)before(e);
    fs::copy_file(crashes/"arcade.log",folder/"arcade.log",fs::copy_options::overwrite_existing,error);
    if(telling)MessageBoxW(nullptr,(L"The game has crashed. Finished songs are saved.\n\nWhat happened is in this folder:\n"+folder.wstring()).c_str(),
                           L"Groove Coaster",MB_OK|MB_ICONERROR|MB_SETFOREGROUND);
    return EXCEPTION_EXECUTE_HANDLER;
}
}
void keepLog(const wchar_t* folder){
    std::error_code e;
    fs::rename(fs::path(folder)/"arcade.log",fs::path(folder)/"arcade-before.log",e);
}
void openSettings(const wchar_t* folder){
    file=fs::path(folder)/"pc.ini";
    values.clear();
    std::ifstream in(file);
    for(std::string line;std::getline(in,line);){
        while(!line.empty()&&(line.back()=='\r'||line.back()==' '))line.pop_back();
        const auto at=line.find('=');
        if(line.empty()||line[0]=='#'||at==line.npos)continue;
        values[line.substr(0,at)]=line.substr(at+1);
    }
}
std::string settingText(const char* name,const std::string& usual){
    const auto at=values.find(name);
    return at==values.end()?usual:at->second;
}
int setting(const char* name,int usual){
    const auto text=settingText(name,"");
    char* end=nullptr;
    const long n=strtol(text.c_str(),&end,10);
    return text.empty()||*end?usual:int(n);
}
void set(const char* name,const std::string& value){
    if(const auto at=values.find(name);at!=values.end()&&at->second==value)return;
    values[name]=value;
    std::string text="# Settings of the PC edition. The game writes this file.\r\n";
    for(auto& [n,v]:values)text+=n+"="+v+"\r\n";
    if(file.empty()||!replace(file,text))flow::note("Cannot write pc.ini");
}
void set(const char* name,int value){set(name,std::to_string(value));}

std::wstring protectCard(const wchar_t* folder){
    const auto card=fs::path(folder)/"arcade.sav",store=fs::path(folder)/"card-copies";
    std::error_code e;
    std::wstring told;
    auto have=copies(store);
    if(!fs::exists(card,e))return told;
    auto now=content(card);
    if(!complete(now)){
        flow::note("The card is damaged");
        for(auto& copy:have){
            const auto good=content(copy);
            if(!complete(good))continue;
            const auto aside=fs::path(card).concat(L".damaged");
            fs::copy_file(card,aside,fs::copy_options::overwrite_existing,e);
            if(e||!replace(card,good))break;                           // the game sets the damaged one aside then
            flow::note("The copy %s takes its place",copy.filename().string().c_str());
            told=L"Your card was damaged, so the newest copy was put back:\n"+copy.filename().wstring()+
                L"\n\nThe damaged file is kept as arcade.sav.damaged.";
            break;
        }
        return told;
    }
    if(!have.empty()&&content(have[0])==now)return told;
    fs::create_directories(store,e);
    if(const auto copy=store/("arcade-"+stamp()+".sav");replace(copy,now)&&(have.empty()||copy!=have[0]))have.insert(have.begin(),copy);
    else flow::note("Cannot copy the card");
    std::set<std::wstring> days;
    for(size_t i=0;i<have.size();++i){
        const bool first=days.insert(have[i].filename().wstring().substr(7,10)).second;
        if(i>=kNewest&&(!first||days.size()>kDays))fs::remove(have[i],e);
    }
    return told;
}
void keepCrashes(const wchar_t* folder,bool tell){
    crashes=fs::absolute(folder);
    telling=tell;
    before=SetUnhandledExceptionFilter(crashed);
}
}
