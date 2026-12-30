/**
 * @file
 * A `dinput8.dll` with controllers that do not exist. Beside a copy of Controls.exe it takes the place of Windows' own.
 * `test_mapper.py` writes into `pads.bin` which controllers there are and what they report.
 */
/** Tells `dinput.h` which DirectInput is meant: version 8. */
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include <cstdio>
#include <cwchar>

namespace {
#pragma pack(push,1)
/** One controller in the file. */
struct Pad {
    wchar_t name[32];              ///< Its name.
    int id,                        ///< Becomes its GUID.
        type,                      ///< Becomes the GUID of its model.
        xbox,                      ///< Whether it is marked as an Xbox controller.
        axes;                      ///< One bit for each axis it has.
    DIJOYSTATE2 state;             ///< What it reports.
};
/** The file. */
struct File {
    int count;                     ///< Number of controllers.
    Pad pads[10];                  ///< The controllers.
};
#pragma pack(pop)
/** Reads the file beside the EXE. Keeps what was read before if it is being written. */
const File& pads(){
    static File last{};
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr,path,MAX_PATH);
    wcscpy_s(wcsrchr(path,L'\\')+1,20,L"pads.bin");
    const HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
    if(h==INVALID_HANDLE_VALUE)return last;
    static File now;
    DWORD done=0;
    if(ReadFile(h,&now,sizeof now,&done,nullptr)&&done==sizeof now)last=now;
    CloseHandle(h);
    return last;
}
/** Finds the main window of the thread. */
BOOL CALLBACK mainWindow(HWND h,LPARAM to){
    wchar_t name[64]{};
    GetClassNameW(h,name,64);
    if(wcscmp(name,L"GrooveCoasterControls"))return TRUE;
    *reinterpret_cast<HWND*>(to)=h;
    return FALSE;
}
/**
 * Saves a picture of the window once a folder `picture` is beside the EXE, and removes the folder. Windows draws nothing
 * on the desktop of a service or remote shell, but the window can be asked from inside to draw into a bitmap.
 */
void picture(){
    if(!RemoveDirectoryW(L"picture"))return;
    HWND window=nullptr;
    EnumThreadWindows(GetCurrentThreadId(),mainWindow,LPARAM(&window));
    RECT r{};
    GetWindowRect(window,&r);
    const int size[]{r.right-r.left,r.bottom-r.top};
    BITMAPINFO info{{sizeof(BITMAPINFOHEADER),size[0],-size[1],1,32}};
    void* pixels=nullptr;
    const HDC dc=CreateCompatibleDC(nullptr);
    const HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    const auto old=SelectObject(dc,bitmap);
    SendMessageW(window,WM_PRINT,WPARAM(dc),PRF_CLIENT|PRF_NONCLIENT|PRF_CHILDREN|PRF_ERASEBKGND);
    GdiFlush();
    FILE* out=nullptr;
    if(!_wfopen_s(&out,L"picture.new",L"wb")){
        fwrite(size,sizeof size,1,out);
        fwrite(pixels,4,size_t(size[0])*size[1],out);
        fclose(out);
        MoveFileExW(L"picture.new",L"picture.bin",MOVEFILE_REPLACE_EXISTING);
    }
    SelectObject(dc,old);
    DeleteObject(bitmap);
    DeleteDC(dc);
}
HWND front=nullptr;                ///< The program's window, from SetCooperativeLevel().
/** What the program is told about the window in front, see bringToFront(). */
HWND WINAPI inFront(){return front;}
/**
 * Lets the program believe that its window is in front, when there is a file `front` beside it. The game reads no controller otherwise,
 * and without a display no window ever is. Changes the program's own table of the functions that it uses.
 */
void bringToFront(){
    if(GetFileAttributesW(L"front")==INVALID_FILE_ATTRIBUTES)return;
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    const auto* head=reinterpret_cast<IMAGE_NT_HEADERS*>(base+reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto real=reinterpret_cast<ULONG_PTR>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetForegroundWindow"));
    auto* d=reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base+head->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for(;d->Name;++d)for(auto* t=reinterpret_cast<IMAGE_THUNK_DATA*>(base+d->FirstThunk);t->u1.Function;++t)if(t->u1.Function==real){
        DWORD old=0;
        VirtualProtect(&t->u1.Function,sizeof(ULONG_PTR),PAGE_READWRITE,&old);
        t->u1.Function=reinterpret_cast<ULONG_PTR>(inFront);
        VirtualProtect(&t->u1.Function,sizeof(ULONG_PTR),old,&old);
    }
}
/** Makes a GUID from a number. */
GUID guid(int n){GUID g{0x471,1,2,{3}};g.Data4[7]=BYTE(n);return g;}
/** One simulated controller. Methods that Controls.exe does not use fail. */
struct Device : IDirectInputDevice8W {
    ULONG refs=1;                  ///< References.
    int id=0;                      ///< Pad::id.
    /** The controller in the file, NULL once it is gone. */
    const Pad* pad()const{auto& f=pads();for(int i=0;i<f.count;++i)if(f.pads[i].id==id)return &f.pads[i];return nullptr;}
    HRESULT __stdcall QueryInterface(REFIID,void**)override{return E_NOINTERFACE;} ///< Never finds one.
    ULONG __stdcall AddRef()override{return ++refs;} ///< Adds a reference.
    ULONG __stdcall Release()override{const ULONG left=--refs;if(!left)delete this;return left;} ///< Gives one back.
    HRESULT __stdcall GetCapabilities(LPDIDEVCAPS)override{return E_NOTIMPL;} ///< Not used.
    /** Names the axes. */
    HRESULT __stdcall EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKW call,LPVOID to,DWORD)override{
        const auto* p=pad();
        for(DWORD i=0;p&&i<8;++i)if(p->axes>>i&1){
            DIDEVICEOBJECTINSTANCEW o{sizeof(o)};
            o.dwOfs=4*i;o.dwType=DIDFT_ABSAXIS|DIDFT_MAKEINSTANCE(i);
            if(call(&o,to)==DIENUM_STOP)break;
        }
        return DI_OK;
    }
    /** Knows only the path, with the mark of an Xbox controller. */
    HRESULT __stdcall GetProperty(REFGUID which,LPDIPROPHEADER to)override{
        if(&which!=&DIPROP_GUIDANDPATH||!pad())return E_NOTIMPL;
        wcscpy_s(reinterpret_cast<DIPROPGUIDANDPATH*>(to)->wszPath,pad()->xbox?L"\\\\?\\hid#vid_045e&ig_00":L"\\\\?\\hid#vid_1");
        return DI_OK;
    }
    HRESULT __stdcall SetProperty(REFGUID,LPCDIPROPHEADER)override{return DI_OK;} ///< The file has the right range already.
    HRESULT __stdcall Acquire()override{return pad()?DI_OK:DIERR_UNPLUGGED;} ///< Works while it is there.
    HRESULT __stdcall Unacquire()override{return DI_OK;} ///< Does nothing.
    /** Reports what the file says. */
    HRESULT __stdcall GetDeviceState(DWORD size,LPVOID to)override{
        const auto* p=pad();
        if(!p||size!=sizeof(p->state))return DIERR_INPUTLOST;
        memcpy(to,&p->state,size);
        picture();
        return DI_OK;
    }
    HRESULT __stdcall GetDeviceData(DWORD,LPDIDEVICEOBJECTDATA,LPDWORD,DWORD)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall SetDataFormat(LPCDIDATAFORMAT)override{return DI_OK;} ///< Takes any.
    HRESULT __stdcall SetEventNotification(HANDLE)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall SetCooperativeLevel(HWND h,DWORD)override{front=GetAncestor(h,GA_ROOT);bringToFront();return DI_OK;} ///< Takes any, and notes the window.
    HRESULT __stdcall GetObjectInfo(LPDIDEVICEOBJECTINSTANCEW,DWORD,DWORD)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall GetDeviceInfo(LPDIDEVICEINSTANCEW)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall RunControlPanel(HWND,DWORD)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall Initialize(HINSTANCE,DWORD,REFGUID)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall CreateEffect(REFGUID,LPCDIEFFECT,LPDIRECTINPUTEFFECT*,LPUNKNOWN)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall EnumEffects(LPDIENUMEFFECTSCALLBACKW,LPVOID,DWORD)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall GetEffectInfo(LPDIEFFECTINFOW,REFGUID)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall GetForceFeedbackState(LPDWORD)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall SendForceFeedbackCommand(DWORD)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall EnumCreatedEffectObjects(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK,LPVOID,DWORD)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall Escape(LPDIEFFESCAPE)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall Poll()override{return DI_OK;} ///< Nothing to do.
    HRESULT __stdcall SendDeviceData(DWORD,LPCDIDEVICEOBJECTDATA,LPDWORD,DWORD)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall EnumEffectsInFile(LPCWSTR,LPDIENUMEFFECTSINFILECALLBACK,LPVOID,DWORD)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall WriteEffectToFile(LPCWSTR,DWORD,LPDIFILEEFFECT,DWORD)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall BuildActionMap(LPDIACTIONFORMATW,LPCWSTR,DWORD)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall SetActionMap(LPDIACTIONFORMATW,LPCWSTR,DWORD)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall GetImageInfo(LPDIDEVICEIMAGEINFOHEADERW)override{return E_NOTIMPL;} ///< Not used.
};
/** DirectInput with the controllers of the file. There is one, and it is never deleted. */
struct Input : IDirectInput8W {
    HRESULT __stdcall QueryInterface(REFIID,void**)override{return E_NOINTERFACE;} ///< Never finds one.
    ULONG __stdcall AddRef()override{return 2;} ///< Not counted.
    ULONG __stdcall Release()override{return 1;} ///< Not counted.
    /** Opens a controller. There is no keyboard. */
    HRESULT __stdcall CreateDevice(REFGUID which,LPDIRECTINPUTDEVICE8W* to,LPUNKNOWN)override{
        *to=nullptr;
        auto& f=pads();
        for(int i=0;i<f.count;++i)if(guid(f.pads[i].id)==which){
            auto* d=new Device;
            d->id=f.pads[i].id;
            *to=d;
            return DI_OK;
        }
        return DIERR_DEVICENOTREG;
    }
    /** Names the controllers in the order of the file. */
    HRESULT __stdcall EnumDevices(DWORD,LPDIENUMDEVICESCALLBACKW call,LPVOID to,DWORD)override{
        const File f=pads();
        for(int i=0;i<f.count;++i){
            DIDEVICEINSTANCEW d{sizeof(d)};
            d.guidInstance=guid(f.pads[i].id);
            d.guidProduct=guid(f.pads[i].type);
            wcscpy_s(d.tszInstanceName,f.pads[i].name);
            if(call(&d,to)==DIENUM_STOP)break;
        }
        return DI_OK;
    }
    HRESULT __stdcall GetDeviceStatus(REFGUID)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall RunControlPanel(HWND,DWORD)override{return E_NOTIMPL;} ///< Not used.
    HRESULT __stdcall Initialize(HINSTANCE,DWORD)override{return DI_OK;} ///< Not used.
    HRESULT __stdcall FindDevice(REFGUID,LPCWSTR,LPGUID)override{return E_NOTIMPL;} ///< Not used.
    /** Not used. */
    HRESULT __stdcall EnumDevicesBySemantics(LPCWSTR,LPDIACTIONFORMATW,LPDIENUMDEVICESBYSEMANTICSCBW,LPVOID,DWORD)override{
        return E_NOTIMPL;
    }
    HRESULT __stdcall ConfigureDevices(LPDICONFIGUREDEVICESCALLBACK,LPDICONFIGUREDEVICESPARAMSW,DWORD,LPVOID)override{return E_NOTIMPL;} ///< Not used.
} input;                           ///< The one object.
}
/** Takes the place of the function of Windows with this name. */
extern "C" HRESULT WINAPI DirectInput8Create(HINSTANCE,DWORD,REFIID,LPVOID* to,LPUNKNOWN){*to=&input;return DI_OK;}
