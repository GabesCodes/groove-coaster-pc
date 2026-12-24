/**
 * @file
 * Play.exe, the program that starts a packaged build. It asks for the folders of the game data once, checks them, and
 * keeps the player's card next to itself. An idea of our own, the original has nothing like it.
 */
/** Keeps `windows.h` from defining `min` and `max`. */
#define NOMINMAX
/** Leaves the rarely used parts out of `windows.h`. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <shobjidl.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>
namespace fs=std::filesystem;
namespace {
constexpr wchar_t name[]=L"Groove Coaster 4MAX"; ///< Title of all message boxes.
/** The folder of Play.exe. */
fs::path here(){
    std::wstring s(32768,0);s.resize(GetModuleFileNameW(nullptr,s.data(),DWORD(s.size())));
    return fs::path(s).parent_path();
}
/**
 * Changes a text to UTF-8.
 * @param w  The text.
 * @return The same in UTF-8.
 */
std::string utf8(const std::wstring& w){
    std::string s(size_t(WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),nullptr,0,nullptr,nullptr)),0);
    WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),s.data(),int(s.size()),nullptr,nullptr);return s;
}
/**
 * Changes a text from UTF-8.
 * @param s  The text in UTF-8.
 * @return The same as Windows wants it.
 */
std::wstring wide(const std::string& s){
    std::wstring w(size_t(MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0)),0);
    MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),w.data(),int(w.size()));return w;
}
/**
 * The content of `game-data.ini`, by name:
 * - `game471`: folder of the 4.71 game.
 * - `diff474`: folder of the update from 4.71 to 4.74. Empty when the player has none, not in the file before the
 *   question.
 * - `accepted`: the 4.71 folder that the player wants to use although files in it differ.
 */
using Settings=std::map<std::string,fs::path>;
/**
 * Reads the settings, one `name=value` in each line. Lines that begin with `#` are passed over.
 * @param file  The file, in UTF-8.
 * @return The settings. Empty when there is no such file.
 */
Settings load(const fs::path& file){
    Settings out;std::ifstream in(file);std::string line;
    while(std::getline(in,line)){
        while(!line.empty()&&(line.back()=='\r'||line.back()==' '))line.pop_back();
        const auto at=line.find('=');
        if(line.empty()||line[0]=='#'||at==line.npos)continue;
        out[line.substr(0,at)]=wide(line.substr(at+1));
    }
    return out;
}
/**
 * Writes the settings. Comments that somebody added to the file are lost.
 * @param file  The file.
 * @param s     The settings.
 */
void save(const fs::path& file,const Settings& s){
    std::ofstream out(file);
    out<<"# Folders of the game data. Nothing in them is changed.\n";
    for(auto& [k,v]:s)out<<k<<'='<<utf8(v.wstring())<<'\n';
}
/**
 * Computes the SHA-256 of a file.
 * @param file  The file.
 * @return 64 small hexadecimal digits, or an empty text when the file cannot be read.
 */
std::string sha256(const fs::path& file){
    std::ifstream in(file,std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(in)),{});
    unsigned char hash[32]{};
    if(!in&&!in.eof())return {};
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,PUCHAR(bytes.data()),ULONG(bytes.size()),hash,32)<0)return {};
    std::string out;char b[3];
    for(auto h:hash){sprintf_s(b,"%02x",h);out+=b;}
    return out;
}
/**
 * Lets the player choose a folder.
 * @param title  Title of the window.
 * @return The folder, or an empty path when the player cancels.
 */
fs::path choose(const wchar_t* title){
    IFileOpenDialog* d=nullptr;fs::path out;
    if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&d))))return out;
    DWORD flags=0;d->GetOptions(&flags);d->SetOptions(flags|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM);d->SetTitle(title);
    IShellItem* item=nullptr;PWSTR path=nullptr;
    if(SUCCEEDED(d->Show(nullptr))&&SUCCEEDED(d->GetResult(&item))){
        if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&path))){out=path;CoTaskMemFree(path);}
        item->Release();
    }
    d->Release();return out;
}
/**
 * Looks for what a usable 4.71 folder needs.
 * @param root  The folder that contains `data`.
 * @return The folders and files that are missing, for a message. Empty when all are there.
 */
std::vector<std::wstring> missing(const fs::path& root){
    std::vector<std::wstring> out;std::error_code e;
    for(auto* p:{L"data",L"data\\stage",L"data\\stage\\sound",L"data\\sound",L"data\\skin",L"data\\model",L"data\\2d_boost"})
        if(!fs::is_directory(root/p,e))out.push_back(std::wstring(p)+L"  (folder)");
    for(auto* p:{L"data\\system.cfg",L"data\\boot\\stage_param.dat"})if(!fs::is_regular_file(root/p,e))out.push_back(p);
    return out;
}
/**
 * Compares the settings that the judge was built from, and the song list, with the files that this build was checked
 * with.
 * @param root  The 4.71 folder that contains `data`.
 * @return The files that differ or cannot be read, each with what that means. Empty when both are the same.
 */
std::vector<std::wstring> different(const fs::path& root){
    // A file, its SHA-256, and what the player is told if it differs.
    struct Known {const wchar_t* path;const char* hash;const wchar_t* effect;};
    static constexpr Known known[]={
        {L"data\\system.cfg","a1b32bbab4bbe5da730b29bcae56cff39420cb1d0080b283cbe9a3ab00ced330",L"judging windows are built in and will not follow it"},
        {L"data\\boot\\stage_param.dat","13eb4141f94a0bdd42a6f4e4ed8f3675392a7730727e011da4118605041ee565",L"the song list may differ"}};
    std::vector<std::wstring> out;
    for(auto& k:known)if(sha256(root/k.path)!=k.hash)out.push_back(std::wstring(k.path)+L"  ("+k.effect+L")");
    return out;
}
/**
 * Puts items below each other for a message.
 * @param items  The items.
 * @return One indented line for each, with a line break in front.
 */
std::wstring list(const std::vector<std::wstring>& items){std::wstring s;for(auto& i:items)s+=L"\n    "+i;return s;}
}
/**
 * Asks for what is missing, sets the folders for the game in the environment and starts it. Does not wait for it.
 *
 * The first two parameters and the last one are not used.
 * @param commandLine  What follows the name of the program. It is passed on.
 * @return 0 when the game was started, 2 when its file is missing, 3 when the user canceled, 4 when the folder
 *         `test-profile` cannot be made, 5 when the game did not start.
 */
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR commandLine,int){
    std::error_code e;
    // The PC edition, if it is there. Otherwise the arcade game as it is.
    const auto folder=here(),file=folder/"game-data.ini",
        game=folder/(fs::is_regular_file(folder/"gc471_pc.exe",e)?"gc471_pc.exe":"gc471_arcade.exe");
    auto settings=load(file);
    if(!fs::is_regular_file(game,e)){
        MessageBoxW(nullptr,L"gc471_pc.exe is missing. Keep all files of this folder together.",name,MB_OK|MB_ICONERROR);return 2;
    }
    (void)CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    bool changed=false;
    for(auto gone=missing(settings["game471"]);settings["game471"].empty()||!gone.empty();gone=missing(settings["game471"])){
        const auto text=settings["game471"].empty()?std::wstring(L"Choose the folder of your 4.71 game. It must contain the \"data\" folder."):
            L"These are missing in\n"+settings["game471"].wstring()+L"\n"+list(gone)+L"\n\nChoose another 4.71 folder?";
        if(MessageBoxW(nullptr,text.c_str(),name,MB_OKCANCEL|MB_ICONINFORMATION)!=IDOK)return 3;
        const auto next=choose(L"4.71 game folder");
        if(next.empty())return 3;
        settings["game471"]=next;changed=true;
    }
    if(const auto odd=different(settings["game471"]);!odd.empty()&&settings["accepted"]!=settings["game471"]){
        if(MessageBoxW(nullptr,(L"These files differ from the 4.71 files this build was checked with:\n"+list(odd)+L"\n\nPlay anyway?").c_str(),
                       name,MB_OKCANCEL|MB_ICONWARNING)!=IDOK)return 3;
        settings["accepted"]=settings["game471"];changed=true;
    }
    if(!settings.contains("diff474")){
        if(MessageBoxW(nullptr,L"Do you have the update from 4.71 to 4.74 too, a folder with \"stage\" and \"model\" in it?\n\n"
                       L"Yes: choose it and get all 898 songs.\nNo: play the songs whose files are in the 4.71 folder.",
                       name,MB_YESNO|MB_ICONQUESTION)==IDYES)settings["diff474"]=choose(L"Folder of the update to 4.74");
        else settings["diff474"]=L"";
        changed=true;
    }
    bool update=!settings["diff474"].empty();
    if(update&&!fs::is_directory(settings["diff474"]/"stage",e)){
        MessageBoxW(nullptr,(L"The folder of the update has no \"stage\" folder:\n"+settings["diff474"].wstring()+
                             L"\n\nOnly songs whose files are in the 4.71 folder are available this time. Edit game-data.ini to fix it.").c_str(),name,MB_OK|MB_ICONWARNING);
        update=false;
    }
    if(changed)save(file,settings);
    SetEnvironmentVariableW(L"GC471_GAME_DIR",settings["game471"].c_str());
    SetEnvironmentVariableW(L"GC474_DIFF_DIR",update?settings["diff474"].c_str():nullptr);
    const auto profile=folder/"test-profile";
    fs::create_directories(profile,e);
    if(e){MessageBoxW(nullptr,L"Cannot create the test-profile folder next to Play.exe.",name,MB_OK|MB_ICONERROR);return 4;}
    std::wstring command=L"\""+game.wstring()+L"\" --profile \""+profile.wstring()+L"\" "+(commandLine?commandLine:L"");
    STARTUPINFOW start{sizeof start};PROCESS_INFORMATION process{};
    if(!CreateProcessW(game.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,folder.c_str(),&start,&process)){
        MessageBoxW(nullptr,(L"Could not start "+game.filename().wstring()).c_str(),name,MB_OK|MB_ICONERROR);return 5;
    }
    CloseHandle(process.hThread);CloseHandle(process.hProcess);
    return 0;
}
