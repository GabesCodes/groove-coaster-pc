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
#include <utility>

namespace fs=std::filesystem;
namespace pc {
namespace {
fs::path file;                     ///< Full path of `pc.ini`. Empty before openSettings().
using Values=std::map<std::string,std::string>; ///< What is in such a file, also names that this version does not know.
Values values;                     ///< What is in `pc.ini`.
Values ofCard;                     ///< What is in `card.ini` of the card in use.
int cardRead=-1;                   ///< The number of the card that #ofCard is from. -1 for none yet.
constexpr int kLastCard=999;       ///< The highest number of a card.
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
/** What came of reading a file with settings. */
enum Reading {READ_FINE,           ///< It was read, or there is none.
    READ_LOCKED,                   ///< It is there, but cannot be opened: another program has it just now.
    READ_BROKEN                    ///< There is something in it, but no setting, as after a power cut. Or nothing at all.
};
/** Reads a file with settings. Empty without one. */
Values readValues(const fs::path& path,Reading* how=nullptr){
    Values out;
    std::error_code e;
    if(how)*how=READ_FINE;
    std::ifstream in(path);
    if(!in&&how&&fs::exists(path,e)){*how=READ_LOCKED;return out;}
    for(std::string line;std::getline(in,line);){
        while(!line.empty()&&(line.back()=='\r'||line.back()==' '))line.pop_back();
        const auto at=line.find('=');
        if(line.empty()||line[0]=='#'||at==line.npos)continue;
        out[line.substr(0,at)]=line.substr(at+1);
    }
    if(how&&out.empty()&&fs::exists(path,e))*how=READ_BROKEN;
    return out;
}
std::set<fs::path> kept;           ///< Files that could not be read at the start. Nothing is written into them, because that would throw away what they have.
std::wstring troubles;             ///< See settingsTrouble().
/**
 * Reads a file with settings at the start. A virus scanner or a program that copies files can have it for a moment, so it waits for that. One that
 * is broken is set aside, and the copy from the last good start takes its place.
 */
Values readCarefully(const fs::path& path){
    const auto copy=fs::path(path).concat(L".bak");
    std::error_code e;
    Reading how;
    auto out=readValues(path,&how);
    for(int i=0;how==READ_LOCKED&&i<20;++i){Sleep(100);out=readValues(path,&how);}
    if(how==READ_LOCKED){
        kept.insert(path);
        flow::note("%s cannot be read and is left alone",path.filename().string().c_str());
        troubles+=L"\n"+path.wstring();
        return out;
    }
    if(how==READ_BROKEN){
        auto good=readValues(copy);
        if(good.empty())return out;
        fs::copy_file(path,fs::path(path).concat(L".damaged"),fs::copy_options::overwrite_existing,e);
        fs::copy_file(copy,path,fs::copy_options::overwrite_existing,e);
        flow::note("%s was damaged, and its copy takes its place",path.filename().string().c_str());
        return good;
    }
    if(!out.empty())fs::copy_file(path,copy,fs::copy_options::overwrite_existing,e);
    return out;
}
/** Number of the card in use. Anybody can write into the file, so a wrong number is the first card. */
int cardInUse(){
    const auto at=values.find("card.use");
    if(at==values.end())return 0;
    char* end=nullptr;
    const long n=strtol(at->second.c_str(),&end,10);
    return at->second.empty()||*end||n<0||n>kLastCard?0:int(n);
}
/** The folder of the card in use. */
fs::path folderOfCard(){
    const int n=cardInUse();
    return n?file.parent_path()/"cards"/std::to_string(n):file.parent_path();
}
/** Whether a setting belongs to the card in use and not to the player's computer. Those of the first card stay in `pc.ini`, where builds
 * before look for them. */
bool belongsToCard(const std::string& name){
    if(name.starts_with("card."))return name!="card.use";
    if(!cardInUse())return false;
    static const std::set<std::string> others{"missions.1","missions.2","missions.3","missions.day","missions.days","missions.trophies","list.place"};
    return others.contains(name)||name.starts_with("course.best.");
}
/** The settings among which one is found. Reads `card.ini` when another card is in use than before. */
Values& valuesFor(const std::string& name){
    if(!belongsToCard(name))return values;
    if(const int n=cardInUse();cardRead!=n){
        ofCard=readCarefully(folderOfCard()/"card.ini");
        cardRead=n;
    }
    return ofCard;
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
    kept.clear();troubles.clear();
    values=readCarefully(file);
    cardRead=-1;
}
std::wstring settingsTrouble(){
    valuesFor("card.earn");        // the file of the card too
    return std::exchange(troubles,{});
}
std::wstring cardFolder(){
    const auto folder=folderOfCard();
    std::error_code e;
    fs::create_directories(folder,e);
    if(const int n=cardInUse())flow::note("Card %d is in use",n);
    return folder.wstring();
}
std::string settingText(const char* name,const std::string& usual){
    const auto& from=valuesFor(name);
    const auto at=from.find(name);
    return at==from.end()?usual:at->second;
}
int setting(const char* name,int usual){
    const auto text=settingText(name,"");
    char* end=nullptr;
    const long n=strtol(text.c_str(),&end,10);
    return text.empty()||*end?usual:int(n);
}
void set(const char* name,const std::string& value){
    auto& into=valuesFor(name);
    if(const auto at=into.find(name);at!=into.end()&&at->second==value)return;
    into[name]=value;
    const bool card=&into==&ofCard;
    const auto path=card?folderOfCard()/"card.ini":file;
    if(kept.contains(path))return;
    // Play.exe may have changed other settings since the start, such as the card for the next time. They stay: only this one is the game's business now.
    auto all=file.empty()?Values{}:readValues(path);
    if(all.empty())all=into;
    all[name]=value;
    std::string text=card?"# What belongs to this card alone. The game and Play.exe write this file.\r\n":"# Settings of the PC edition. The game writes this file.\r\n";
    for(auto& [n,v]:all)text+=n+"="+v+"\r\n";
    std::error_code e;
    if(card&&!file.empty())fs::create_directories(folderOfCard(),e);
    if(file.empty()||!replace(path,text))flow::note("Cannot write %s",card?"card.ini":"pc.ini");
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
