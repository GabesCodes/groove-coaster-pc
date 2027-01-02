/**
 * @file
 * Play.exe, the program that starts a packaged build. It asks for the folders of the game data once, checks them, and
 * keeps the player's card next to itself. An idea of our own, the original has nothing like it.
 */
/** Select wide Windows functions. */
#define UNICODE
/** Keep Windows min and max macros out of the standard library. */
#define NOMINMAX
/** Leaves the rarely used parts out of `windows.h`. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "mapper_session.hpp"
#include "json.hpp"
namespace Gdiplus {using std::min;using std::max;}
#include <gdiplus.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <dbt.h>
#include <functional>
#include <charconv>
#include <cmath>
#include <bcrypt.h>
#include <shobjidl.h>
#include <winhttp.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include "version.hpp"
#include "one_game.hpp"
#include "custom/package.hpp"
#include "custom/sound.hpp"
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
 * - `switch`: folder with the Switch songs, see `port/pc/pack.hpp`. Empty or missing without them.
 * - `accepted`: the 4.71 folder that the player wants to use although files in it differ.
 */
using Settings=std::map<std::string,fs::path>;
/**
 * Reads the settings, one `name=value` in each line. Lines that begin with `#` are passed over.
 * @param file  The file, in UTF-8.
 * @return The settings. Empty when there is no such file.
 */
Settings loadFolders(const fs::path& file){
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
 * @return Whether the replacement succeeded.
 */
bool saveFolders(const fs::path& file,const Settings& s){
    const auto part=fs::path(file).concat(L".tmp");
    std::ofstream out(part);
    out<<"# Folders of the game data. Nothing in them is changed.\n";
    for(auto& [k,v]:s)out<<k<<'='<<utf8(v.wstring())<<'\n';
    out.close();
    return out&&MoveFileExW(part.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING);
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
 * @param caption  Title of the window.
 * @return The folder, or an empty path when the player cancels.
 */
fs::path choose(const wchar_t* caption){
    IFileOpenDialog* d=nullptr;fs::path out;
    if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&d))))return out;
    DWORD flags=0;d->GetOptions(&flags);d->SetOptions(flags|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM);d->SetTitle(caption);
    IShellItem* item=nullptr;PWSTR path=nullptr;
    if(SUCCEEDED(d->Show(window))&&SUCCEEDED(d->GetResult(&item))){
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

#include "launcher/options.hpp"
#include "launcher/surface.hpp"
#include "launcher/archive.hpp"
#include "launcher/updates.hpp"
#include "launcher/cards.hpp"
#include "launcher/songs.hpp"
#include "launcher/pages.hpp"
#include "launcher/controls.hpp"

namespace launch {
/** Paint the entire client into a temporary bitmap to avoid flicker while sampling controllers.
 * @param target Destination device context.
 */
void paint(HDC target){
    RECT r{};GetClientRect(window,&r);
    if(!r.right||!r.bottom)return;
    HDC dc=CreateCompatibleDC(target);
    auto bmp=CreateCompatibleBitmap(target,r.right,r.bottom);
    auto old=SelectObject(dc,bmp);
    {
        Graphics g(dc);
        g.ScaleTransform(scale,scale);
        View{g}.draw();
    }
    BitBlt(target,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);
    SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
}
/** For tests only, which may run without a display: saves what the window shows as `launcher.png` beside Play.exe. Does
 * nothing unless testServer() is in use. */
void savePicture(){
    RECT r{};GetClientRect(window,&r);
    if(testServer().empty()||!r.right||!r.bottom)return;
    Bitmap picture(r.right,r.bottom,PixelFormat32bppRGB);
    {
        Graphics g(&picture);
        g.ScaleTransform(scale,scale);
        View{g}.draw();
    }
    static constexpr CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    picture.Save((folder/L"launcher.png").c_str(),&png);
}
/** Take a copy before invoking actions that can start another message loop.
 * @param at Index of the active control.
 * @param step Direction for the arrow keys, zero to activate.
 */
void activate(int at,int step=0){
    if(at<0||at>=int(targets.size()))return;
    auto action=targets[at];
    if(asking()){                  // a click elsewhere cancels, but the last step of the guided setup is only an offer
        const bool offer=chord.active()&&lastStep;
        stopAsking();
        if(!offer){refresh();return;}
    }
    if(step){if(action.step)action.step(step);}
    else action.run();
    if(IsWindow(window))refresh();
}
/** Standard keyboard navigation.
 * @param vk Virtual key code.
 */
void key(int vk){
    const int n=int(targets.size());
    if(vk==VK_ESCAPE){
        if(asking())stopAsking();
        else if(tabOf(page)!=page)navigate(tabOf(page));
        else PostMessageW(window,WM_CLOSE,0,0);
    }else if(vk==VK_TAB&&n){
        int reverse=GetKeyState(VK_SHIFT)<0;
        if(GetKeyState(VK_CONTROL)<0&&!controlsOnly){
            const int n_=int(std::size(Tabs)),at=int(std::find(Tabs,Tabs+n_,tabOf(page))-Tabs);
            navigate(Tabs[(at+(reverse?n_-1:1))%n_]);
        }
        else focus=focus<0?(reverse?n-1:0):(focus+(reverse?n-1:1))%n;
    }else if(vk==VK_RETURN||vk==VK_SPACE){
        if(focus>=0)activate(focus);
        else if(!controlsOnly&&!asking())play();
    }else if(page==7&&(vk==VK_UP||vk==VK_DOWN||vk==VK_PRIOR||vk==VK_NEXT))scrollSongs(vk==VK_UP?-1:vk==VK_DOWN?1:vk==VK_PRIOR?-SongLines:SongLines);
    else if(vk==VK_LEFT||vk==VK_RIGHT)activate(focus,vk==VK_LEFT?-1:1);
    if(IsWindow(window))refresh();
}
/** Handle launcher messages and live input.
 * @param h Launcher window.
 * @param m Windows message.
 * @param w First message parameter.
 * @param l Second message parameter.
 * @return The reply expected by Windows.
 */
LRESULT CALLBACK procedure(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_NCHITTEST:{
        POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pt);
        if(pt.y<129*scale&&(pt.x<932*scale||pt.y>=34*scale))return HTCAPTION;
        return HTCLIENT;
    }
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT p{};auto dc=BeginPaint(h,&p);paint(dc);EndPaint(h,&p);return 0;
    }
    case WM_PRINTCLIENT:paint(HDC(w));return 0;
    case WM_MOUSEMOVE:{
        int over=hit(GET_X_LPARAM(l),GET_Y_LPARAM(l));
        if(over!=hover){
            hover=over;refresh();
            TRACKMOUSEEVENT event{sizeof(event),TME_LEAVE,h,0};TrackMouseEvent(&event);
        }
        SetCursor(LoadCursorW(nullptr,over<0?IDC_ARROW:IDC_HAND));
        return 0;
    }
    case WM_MOUSELEAVE:hover=-1;refresh();return 0;
    case WM_LBUTTONDOWN:
        focus=-1;
        pressed=hit(GET_X_LPARAM(l),GET_Y_LPARAM(l));
        SetCapture(h);refresh();return 0;
    case WM_LBUTTONUP:{
        int at=pressed;
        pressed=-1;ReleaseCapture();
        if(at>=0&&at==hit(GET_X_LPARAM(l),GET_Y_LPARAM(l)))activate(at);
        return 0;
    }
    case WM_KEYDOWN:case WM_SYSKEYDOWN:case WM_KEYUP:case WM_SYSKEYUP:{
        const bool down=m==WM_KEYDOWN||m==WM_SYSKEYDOWN;
        const unsigned code=unsigned(l>>16&127)|(l&0x1000000?128u:0u);
        if(w!=VK_ESCAPE&&pressKey(code,down,(l&0x40000000)!=0)){refresh();return 0;}
        if(m==WM_KEYDOWN){key(int(w));return 0;}
        if(m==WM_KEYUP)return 0;
        break;
    }
    case WM_KILLFOCUS:keysDown={};break;
    case WM_TIMER:
        if(w==1&&page==4&&IsWindowEnabled(h))live();
        if(w==2){KillTimer(h,2);devicesChanged();checkPaths();refresh();}
        return 0;
    case WM_DEVICECHANGE:
        if(w==DBT_DEVNODES_CHANGED||w==DBT_DEVICEARRIVAL||w==DBT_DEVICEREMOVECOMPLETE)SetTimer(h,2,650,nullptr);
        return TRUE;
    case WM_NEWS:newsChanged();return 0;
    case WM_SONGS:refresh();return 0;
    case WM_DROPFILES:dropped(HDROP(w));refresh();return 0;
    case WM_MOUSEWHEEL:
        if(page==7){scrollSongs(GET_WHEEL_DELTA_WPARAM(w)>0?-2:2);refresh();}
        return 0;
    case WM_ACTIVATE:
        if(LOWORD(w)!=WA_INACTIVE&&page==7)readSongs();             // somebody may have changed the folder
        break;
    case WM_PICTURE:savePicture();return 0;
    case WM_CLOSE:
        stopAsking();
        if(leave())DestroyWindow(h);
        return 0;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
/** Create the PC launcher at the largest comfortable size within the working area.
 * @param instance Application module.
 * @param show Initial window visibility.
 * @return Zero on normal closure, one on initialization failure.
 */
int run(HINSTANCE instance,int show){
    const wchar_t* cls=L"GC4MAX.PC.Launcher";
    WNDCLASSW wc{};
    wc.lpfnWndProc=procedure;wc.hInstance=instance;wc.lpszClassName=cls;
    wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(102));
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    RegisterClassW(&wc);
    RECT area{};SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    scale=std::min({GetDpiForSystem()/96.f,(area.right-area.left-16.f)/Width,(area.bottom-area.top-16.f)/Height});
    int width=int(Width*scale),height=int(Height*scale);
    window=CreateWindowW(cls,L"Groove Coaster 4MAX  ·  PC Definitive Edition",WS_POPUP|WS_MINIMIZEBOX|WS_SYSMENU,
        (area.right+area.left-width)/2,(area.top+area.bottom-height)/2,width,height,nullptr,nullptr,instance,nullptr);
    if(!window)return 1;
    loadBanner();
    paths=loadFolders(folder/L"game-data.ini");
    checkPaths();
    options=defaults;
    if(!controlsOnly&&!preferences()){errorBox(L"Could not read test-profile\\pc.ini. Check folder permissions.");return 1;}
    readCards();
    profiles=std::make_unique<mapper::Profiles>(folder/L"control-profiles");
    takesKeys=true;
    pads.open(window);
    begin();
    if(controlsOnly)page=4;
    else afterUpdate();
    ShowWindow(window,show);UpdateWindow(window);
    if(!controlsOnly){readSongs();DragAcceptFiles(window,TRUE);}
    SetTimer(window,1,16,nullptr);
    MSG m{};
    while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
    return 0;
}
}
/** Start the integrated PC launcher. The in-game --controls entry never writes PC preferences.
 * @param instance Application module.
 * @param line Arguments for the game or --controls.
 * @param show Initial window visibility.
 * @return Process exit code.
 */
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR line,int show){
    SetProcessDPIAware();
    folder=here();
    launch::arguments=line;
    launch::controlsOnly=launch::arguments==L"--controls";
    const auto mutexName=L"Local\\GC4MAX-Play-"+std::to_wstring(std::hash<std::wstring>{}(folder.wstring()));
    HANDLE lock=CreateMutexW(nullptr,FALSE,mutexName.c_str());
    if(lock&&GetLastError()==ERROR_ALREADY_EXISTS){
        if(HWND other=FindWindowW(L"GC4MAX.PC.Launcher",nullptr)){ShowWindow(other,SW_RESTORE);SetForegroundWindow(other);}
        CloseHandle(lock);return 0;
    }
    const auto com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    ULONG_PTR token=0;
    Gdiplus::GdiplusStartupInput input;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok)return 1;
    int result=launch::run(instance,show);
    launch::stopUpdate();
    launch::banner.reset();
    launch::forgetSongs();
    pads=Controllers{};
    Gdiplus::GdiplusShutdown(token);
    if(SUCCEEDED(com))CoUninitialize();
    if(lock)CloseHandle(lock);
    if(launch::restart)launch::startAgain();
    return result;
}
