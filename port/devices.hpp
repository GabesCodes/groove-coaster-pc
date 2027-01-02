/**
 * @file
 * Keyboard and controllers in the place of the cabinet's two boosters: DirectInput, and XInput for the triggers of Xbox
 * controllers.
 *
 * `port/flow/controls.cpp` reads them once a frame, as the original reads its switches. Which controls count is set in
 * `controls.ini` beside the program. The file is optional, `config/controls.example.ini` explains it.
 *
 * Bits of a booster: 1 up, 2 down, 4 left, 8 right, 16 button. The right booster has them shifted by five.
 */
#pragma once
/** Tells `dinput.h` which DirectInput we want: version 8. */
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include <xinput.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <string>

/** Keyboard and controllers. */
namespace devices {
using Microsoft::WRL::ComPtr;
/** Controls of one booster on a controller, from `controls.ini`. The numbers count from 1, 0 is for none. */
struct Binding {
    int device,                    ///< The controller.
        axisX,                     ///< Axis for left and right, 1 to 8.
        axisY,                     ///< Axis for up and down, 1 to 8.
        hat,                       ///< Direction pad, 1 to 4. When it is pressed the stick does not count.
        threshold;                 ///< How far the stick must be moved, 1 to 1000.
    bool flipX,                    ///< Exchange left and right.
        flipY;                     ///< Exchange up and down.
    std::array<unsigned,5> buttons; ///< Buttons for up, down, left, right and the booster's button.
    std::array<unsigned,5> keyboard; ///< Keys for the same, as DirectInput's codes 1 to 255. They count beside a controller.
};
/**
 * Button number for the left trigger of an Xbox controller.
 *
 * DirectInput makes one axis of both triggers, on which two pressed ones cancel each other. So they are read through
 * XInput and count as two buttons that no such controller has.
 */
inline constexpr unsigned leftTrigger=101,
    rightTrigger=102;              ///< Button number for the right trigger.
/** Keys of both boosters without another choice: W, S, A, D and space, then the arrows up, down, left, right and the
 * right Ctrl. */
inline constexpr std::array<std::array<unsigned,5>,2> standardKeys{{{17,31,30,32,57},{200,208,203,205,157}}};
/**
 * Whether a key writes a letter or deletes one, so that it cannot move anything on a page where the player types.
 * @param code  Its code.
 * @return True if so. The digits of the number pad write only with Num Lock.
 */
inline bool writes(unsigned code){
    if(!code||code&128)return code==181;                               // the slash of the number pad
    if(code>=71&&code<=83&&code!=74&&code!=78)return (GetKeyState(VK_NUMLOCK)&1)!=0;
    const UINT letter=MapVirtualKeyW(MapVirtualKeyW(code,MAPVK_VSC_TO_VK),MAPVK_VK_TO_CHAR)&0xffff;
    return letter>=32||letter==8;
}

/** The keyboard and up to eight controllers. Reads nothing while the window is not in front. */
class Devices {
    /** One controller. */
    struct Stick {
        ComPtr<IDirectInputDevice8W> handle; ///< The device.
        std::array<bool,8> axes{}; ///< The axes it has: X, Y, Z, their three rotations and two sliders.
        int xinput=0;              ///< Number among the Xbox controllers from 1, 0 for another one.
    };
    /** Type of `XInputGetState`. */
    using GetTriggers=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
    GetTriggers getTriggers=nullptr; ///< That function, NULL if Windows has no XInput.
    ComPtr<IDirectInput8W> api;    ///< DirectInput.
    ComPtr<IDirectInputDevice8W> keyboard; ///< The keyboard, NULL if it could not be opened.
    HWND window{};                 ///< The program's window.
    std::array<Stick,8> sticks{};  ///< The controllers. The first #count are there.
    std::array<Binding,2> bindings{}; ///< Controls of the left and the right booster.
    int count=0;                   ///< Number of controllers.
    bool active=false;             ///< The window was in front at the last read().
    unsigned letters=0;            ///< What of the last read() came from keys that write, see writes().
    /**
     * Called by DirectInput for each axis of a controller. Sets its range to -1000 to 1000.
     * @param axis     The axis.
     * @param context  The Stick.
     * @return Always `DIENUM_CONTINUE`.
     */
    static BOOL CALLBACK foundAxis(const DIDEVICEOBJECTINSTANCEW* axis,VOID* context){
        auto& stick=*static_cast<Stick*>(context);
        DIPROPRANGE range{};
        range.diph={sizeof(range),sizeof(DIPROPHEADER),axis->dwType,DIPH_BYID};
        range.lMin=-1000;range.lMax=1000;
        if(SUCCEEDED(stick.handle->SetProperty(DIPROP_RANGE,&range.diph))&&axis->dwOfs<32&&axis->dwOfs%4==0)
            stick.axes[axis->dwOfs/4]=true;
        return DIENUM_CONTINUE;
    }
    /**
     * Called by DirectInput for each controller. Opens it and adds it to #sticks.
     * @param info     The controller.
     * @param context  This object.
     * @return `DIENUM_STOP` once there are eight, else `DIENUM_CONTINUE`. One that cannot be opened is left out.
     */
    static BOOL CALLBACK foundStick(const DIDEVICEINSTANCEW* info,VOID* context){
        auto& self=*static_cast<Devices*>(context);
        auto& slot=self.sticks[size_t(self.count)];
        ComPtr<IDirectInputDevice8W> device;
        if(FAILED(self.api->CreateDevice(info->guidInstance,&device,nullptr))||
           FAILED(device->SetDataFormat(&c_dfDIJoystick2))||
           FAILED(device->SetCooperativeLevel(self.window,DISCL_FOREGROUND|DISCL_NONEXCLUSIVE)))return DIENUM_CONTINUE;
        DIPROPGUIDANDPATH where{};
        where.diph={sizeof(where),sizeof(where.diph),0,DIPH_DEVICE};
        if(SUCCEEDED(device->GetProperty(DIPROP_GUIDANDPATH,&where.diph))){
            std::wstring path=where.wszPath;
            for(auto& c:path)c=wchar_t(towupper(c));
            if(path.find(L"&IG_")!=path.npos){                         // so Windows marks the Xbox controllers
                slot.xinput=1;
                for(int i=0;i<self.count;++i)slot.xinput+=self.sticks[size_t(i)].xinput>0;
            }
        }
        slot.handle=device;
        device->EnumObjects(foundAxis,&slot,DIDFT_AXIS);
        ++self.count;
        return self.count==int(self.sticks.size())?DIENUM_STOP:DIENUM_CONTINUE;
    }
    /**
     * Reads the controls from `controls.ini` beside the program, sections `Left` and `Right`.
     *
     * Without the file each booster has a controller of its own, or with fewer than two both share the first one.
     */
    void load(){
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(nullptr,path,MAX_PATH);
        std::wstring file(path);
        file.resize(file.find_last_of(L"\\/")+1);file+=L"controls.ini";
        for(int side=0;side<2;++side){
            auto get=[&](const wchar_t* key,int value,int most){
                return std::clamp(int(GetPrivateProfileIntW(side?L"Right":L"Left",key,value,file.c_str())),0,most);
            };
            const bool shared=side&&count<2;
            bindings[size_t(side)]={get(L"Device",shared?1:side+1,8),get(L"X",shared?4:1,8),get(L"Y",shared?5:2,8),
                get(L"POV",shared?0:1,4),std::max(1,get(L"Threshold",450,1000)),
                get(L"InvertX",0,1)!=0,get(L"InvertY",0,1)!=0,
                {unsigned(get(L"UpButton",0,128)),unsigned(get(L"DownButton",0,128)),
                 unsigned(get(L"LeftButton",0,128)),unsigned(get(L"RightButton",0,128)),
                 unsigned(get(L"Button",shared?2:1,128))},{}};
            constexpr const wchar_t* names[]{L"UpKey",L"DownKey",L"LeftKey",L"RightKey",L"Key"};
            for(size_t i=0;i<5;++i)
                bindings[size_t(side)].keyboard[i]=unsigned(get(names[i],int(standardKeys[size_t(side)][i]),255));
        }
    }
    /**
     * Reads the state of a device, and opens it again if it was lost.
     * @param device      The device, can be NULL.
     * @param size        Size of the state in bytes.
     * @param[out] state  The state.
     * @param poll        Ask the device first, for controllers.
     * @return Whether the state could be read.
     */
    static bool sample(IDirectInputDevice8W* device,DWORD size,void* state,bool poll){
        if(!device)return false;
        if(poll)device->Poll();
        if(SUCCEEDED(device->GetDeviceState(size,state)))return true;
        if(FAILED(device->Acquire()))return false;
        if(poll)device->Poll();
        return SUCCEEDED(device->GetDeviceState(size,state));
    }
    /**
     * Writes the triggers of an Xbox controller into its state as buttons. Nothing changes if it is not found.
     *
     * DirectInput and XInput do not say which of their controllers are the same. We take both in their order.
     * @param number         Stick::xinput.
     * @param[in,out] state  The state.
     */
    void readTriggers(int number,DIJOYSTATE2& state)const{
        if(!getTriggers)return;
        for(DWORD user=0;user<XUSER_MAX_COUNT;++user){
            XINPUT_STATE now{};
            if(getTriggers(user,&now)==ERROR_SUCCESS&&--number==0){
                state.rgbButtons[leftTrigger-1]=now.Gamepad.bLeftTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD?128:0;
                state.rgbButtons[rightTrigger-1]=now.Gamepad.bRightTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD?128:0;
                return;
            }
        }
    }
    /**
     * What a controller holds down for one booster.
     * @param binding  The booster's controls.
     * @param axes     The axes the controller has. Others count as centered.
     * @param state    The controller's state.
     * @return Five bits.
     */
    static unsigned held(const Binding& binding,const std::array<bool,8>& axes,const DIJOYSTATE2& state){
        const LONG raw[]{state.lX,state.lY,state.lZ,state.lRx,state.lRy,state.lRz,state.rglSlider[0],state.rglSlider[1]};
        auto value=[&](int axis,bool flip){
            const int v=axis&&axes[size_t(axis-1)]?std::clamp(int(raw[axis-1]),-1000,1000):0;
            return flip?-v:v;
        };
        unsigned bits=0;
        for(size_t i=0;i<binding.buttons.size();++i)
            if(const auto n=binding.buttons[i];n&&state.rgbButtons[n-1]&128)bits|=1u<<i;
        const int hat=binding.hat?int(state.rgdwPOV[binding.hat-1]):-1;
        if(hat>=0&&hat<36000){                                         // hundredths of a degree, clockwise from up
            constexpr unsigned eighths[]{1,9,8,10,2,6,4,5};
            return bits|eighths[((hat+2250)/4500)%8];
        }
        const int x=value(binding.axisX,binding.flipX),y=value(binding.axisY,binding.flipY),reach=binding.threshold;
        return bits|(y<=-reach?1u:0)|(y>=reach?2u:0)|(x<=-reach?4u:0)|(x>=reach?8u:0);
    }
    /**
     * What the keyboard holds down for one booster.
     * @param binding  The booster's controls.
     * @param keys     The state of all keys.
     * @return Five bits.
     */
    static unsigned held(const Binding& binding,const std::array<BYTE,256>& keys){
        unsigned bits=0;
        for(size_t i=0;i<5;++i)if(const auto n=binding.keyboard[i];n&&keys[n]&128)bits|=1u<<i;
        return bits;
    }
public:
    /**
     * What came from keys that write letters.
     * @return Ten bits, a part of those of the last read().
     */
    unsigned typing()const{return letters;}
    /**
     * Whether a key belongs to a booster.
     * @param code  Its code.
     * @return True if so.
     */
    bool uses(unsigned code)const{
        return code&&std::any_of(bindings.begin(),bindings.end(),[&](const Binding& b){
            return std::find(b.keyboard.begin(),b.keyboard.end(),code)!=b.keyboard.end();});
    }
    /**
     * Opens keyboard and controllers and reads `controls.ini`.
     * @param hwnd      The program's window.
     * @param instance  The program.
     * @return False if there is no DirectInput. True also without keyboard and controllers.
     */
    bool start(HWND hwnd,HINSTANCE instance){
        for(auto* name:{L"xinput1_4.dll",L"xinput9_1_0.dll"})
            if(const HMODULE dll=LoadLibraryExW(name,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)){
                getTriggers=reinterpret_cast<GetTriggers>(reinterpret_cast<void*>(GetProcAddress(dll,"XInputGetState")));
                if(getTriggers)break;
            }
        window=hwnd;
        if(FAILED(DirectInput8Create(instance,DIRECTINPUT_VERSION,IID_IDirectInput8W,
              reinterpret_cast<void**>(api.GetAddressOf()),nullptr)))return false;
        if(FAILED(api->CreateDevice(GUID_SysKeyboard,&keyboard,nullptr))||
           FAILED(keyboard->SetDataFormat(&c_dfDIKeyboard))||
           FAILED(keyboard->SetCooperativeLevel(window,DISCL_NONEXCLUSIVE|DISCL_FOREGROUND)))keyboard.Reset();
        api->EnumDevices(DI8DEVCLASS_GAMECTRL,foundStick,this,DIEDFL_ATTACHEDONLY);
        load();
        return true;
    }
    /** Looks for the controllers again: one was plugged in, switched on, or is gone. They are counted as at the start, so a booster may find its controller now. */
    void look(){
        if(!api)return;
        for(auto& s:sticks)if(s.handle)s.handle->Unacquire();
        sticks={};count=0;
        api->EnumDevices(DI8DEVCLASS_GAMECTRL,foundStick,this,DIEDFL_ATTACHEDONLY);
        load();
    }
    /** How many controllers there are. */
    int controllers()const{return count;}
    /**
     * Reads all devices. Called once per frame.
     * @return Ten bits for what is held now, as in the head of this file. 0 while the window is not in front.
     */
    unsigned read(){
        letters=0;
        if(GetForegroundWindow()!=window){
            if(active){
                if(keyboard)keyboard->Unacquire();
                for(auto& s:sticks)if(s.handle)s.handle->Unacquire();
            }
            active=false;
            return 0;
        }
        active=true;
        unsigned bits=0;
        std::array<BYTE,256> keys{};
        if(sample(keyboard.Get(),DWORD(keys.size()),keys.data(),false))
            for(size_t side=0;side<2;++side){
                const unsigned now=held(bindings[side],keys);
                bits|=now<<(side*5);
                for(size_t i=0;i<5;++i)if(now>>i&1&&writes(bindings[side].keyboard[i]))letters|=1u<<(side*5+i);
            }
        for(int i=0;i<count;++i){
            if(bindings[0].device!=i+1&&bindings[1].device!=i+1)continue;
            auto& stick=sticks[size_t(i)];
            DIJOYSTATE2 state{};
            for(auto& hat:state.rgdwPOV)hat=0xffffffffu;
            if(!sample(stick.handle.Get(),sizeof(state),&state,true))continue;
            const bool triggers=std::any_of(bindings.begin(),bindings.end(),[&](const Binding& b){
                return b.device==i+1&&std::any_of(b.buttons.begin(),b.buttons.end(),[](unsigned n){return n==leftTrigger||n==rightTrigger;});});
            if(stick.xinput&&triggers)readTriggers(stick.xinput,state);
            for(size_t side=0;side<2;++side)
                if(bindings[side].device==i+1)bits|=held(bindings[side],stick.axes,state)<<(side*5);
        }
        return bits;
    }
    /** What everything that belongs to the boosters reports, and not only what is bound to them. */
    struct Around {
        std::array<BYTE,256> keys{}; ///< The keyboard.
        std::array<DIJOYSTATE2,2> pads{}; ///< The controller of each booster. Nothing is pressed on one that is not there.
    };
    /**
     * Reads keyboard and controllers once more, for shortcuts (`port/shortcuts.hpp`). After read(), which it does not touch.
     * @return Nothing pressed while the window is not in front.
     */
    Around around(){
        Around out;
        for(auto& p:out.pads)for(auto& hat:p.rgdwPOV)hat=0xffffffffu;
        if(!active)return out;
        if(!sample(keyboard.Get(),DWORD(out.keys.size()),out.keys.data(),false))out.keys={};
        for(size_t side=0;side<2;++side){
            const int n=bindings[side].device;
            if(!n||n>count)continue;
            auto& stick=sticks[size_t(n)-1];
            DIJOYSTATE2 state{};
            if(!sample(stick.handle.Get(),sizeof(state),&state,true))continue;
            if(stick.xinput)readTriggers(stick.xinput,state);
            out.pads[side]=state;
        }
        return out;
    }
};
}
