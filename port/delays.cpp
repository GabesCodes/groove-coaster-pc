/**
 * @file
 * Delays.exe, a tool that measures how late sound and picture are on this computer: on the ways that the game takes
 * today, and on the newer ones of Windows. It is not a part of the game and does not start it.
 *
 * Sound: a quiet click is started, and Windows' own recording of what it plays ("loopback") tells when it came out of
 * the mixer. What driver, cable and loudspeaker add is missing, but it is the same for all ways through that mixer, so
 * the differences count, not the numbers themselves. The newer ways are also measured with the clock of the device, the
 * only ruler for the way without the mixer ("exclusive").
 *
 * Picture: the window changes its shade of dark blue. Two rulers: Windows' copy of the desktop ("duplication") for both
 * ways, and for the newer way also Windows' report of when the monitor took the picture.
 *
 *     Delays.exe --level <seconds>          only measures how loud everything is that Windows plays
 *     Delays.exe [--sound] [--picture] [--shared] [--quiet] [--speakers <part of the name>]
 *
 * Without the first two it measures both. `--shared` leaves out the way that takes the loudspeakers for itself, which
 * silences other programs for some seconds. `--quiet` shows no message at the end. Results are in `delays.txt` beside it.
 */
/** Makes the constants of `windows.h` fit the functions for UTF-16. */
#define UNICODE
/** Keeps `min` and `max` of `windows.h` away. */
#define NOMINMAX
#include <windows.h>
#include <mmreg.h>
#include <audioclient.h>
#include <avrt.h>
#include <d3d11.h>
#include <d3d9.h>
#include <dsound.h>
#include <dwmapi.h>
#include <dxgi1_5.h>
#include <mmdeviceapi.h>
#include <powrprof.h>
#include <propsys.h>
#include <propkeydef.h>
#include <functiondiscoverykeys_devpkey.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <functional>
#include <random>
#include <string>
#include <thread>
#include <vector>

namespace {
using Microsoft::WRL::ComPtr;
constexpr int kTrials=40;          ///< Clicks or changes of shade for each way.
constexpr int kBlue=40;            ///< Our shades are a little blue, so that no other window is taken for ours.
constexpr float kLoud=.08f,        ///< How loud a click is, 1 is the most.
    kHeard=.03f;                   ///< From here on it counts as heard.
std::string report,                ///< What goes to the file and to the message.
    trouble;                       ///< Why the last picture was not seen, empty if it was.
double rate=1;                     ///< Ticks of the clock in a millisecond.
std::mt19937 dice{471};            ///< Makes the waiting times uneven, so that no trial keeps step with Windows.

/**
 * Adds a line to #report.
 * @param text  The line, and more, as for `printf`.
 */
void say(const char* text,...){
    char line[600];
    va_list more;
    va_start(more,text);
    vsnprintf(line,sizeof line,text,more);
    va_end(more);
    report+=line;report+="\n";
}
/** The time in milliseconds. */
double now(){LARGE_INTEGER t;QueryPerformanceCounter(&t);return double(t.QuadPart)/rate;}
/**
 * Notes in #trouble why a picture was not seen.
 * @param what  What went wrong.
 * @param code  An error code or another number.
 */
void blame(const char* what,unsigned code){char t[120];snprintf(t,sizeof t,"%s: %08x",what,code);trouble=t;}
/** Answers Windows for the window, if there is one. */
void answer(){MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}}
/** Waits between two trials, 40 to 73 milliseconds. */
void rest(){
    const double until=now()+40+dice()%3300/100.;
    while(now()<until){answer();Sleep(1);}
}
/**
 * Reports the middle one of some times, and the ones that a tenth lies below and above.
 * @param way    What was measured.
 * @param times  Milliseconds, one for each trial that worked.
 */
void sayTimes(const char* way,std::vector<double> times){
    if(times.size()<kTrials/2){say("  %-52s only %d of %d arrived, no result",way,int(times.size()),kTrials);return;}
    std::sort(times.begin(),times.end());
    const auto part=[&](double p){return times[size_t(p*double(times.size()-1))];};
    say("  %-52s %6.1f ms   (%.1f to %.1f, %d of %d)",way,part(.5),part(.1),part(.9),int(times.size()),kTrials);
}

/** Records what Windows plays. */
class Ear {
    ComPtr<IAudioClient> client;   ///< The recording.
    ComPtr<IAudioCaptureClient> capture; ///< Its data.
    WAVEFORMATEX* format=nullptr;  ///< How the mixer works.
public:
    /** Frees the format. */
    ~Ear(){if(client)client->Stop();CoTaskMemFree(format);}
    /**
     * Begins to record.
     * @param device  The loudspeakers.
     * @return What Windows says.
     */
    HRESULT open(IMMDevice* device){
        HRESULT h=device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,&client);
        if(SUCCEEDED(h))h=client->GetMixFormat(&format);
        if(SUCCEEDED(h)&&format->wBitsPerSample!=32)h=AUDCLNT_E_UNSUPPORTED_FORMAT;
        if(SUCCEEDED(h))h=client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK,2000000,0,format,nullptr);
        if(SUCCEEDED(h))h=client->GetService(IID_PPV_ARGS(&capture));
        if(SUCCEEDED(h))h=client->Start();
        return h;
    }
    /**
     * Measures how loud everything is that Windows plays.
     * @param seconds  For so long.
     */
    void level(int seconds){
        double sum=0,most=0;
        UINT64 all=0;
        for(const double until=now()+seconds*1000.;now()<until;){
            UINT32 count=0;
            BYTE* data=nullptr;
            DWORD flags=0;
            if(FAILED(capture->GetNextPacketSize(&count)))return;
            if(!count){Sleep(2);continue;}
            if(FAILED(capture->GetBuffer(&data,&count,&flags,nullptr,nullptr)))return;
            if(!(flags&AUDCLNT_BUFFERFLAGS_SILENT))for(UINT32 i=0;i<count*format->nChannels;++i){
                const double v=reinterpret_cast<float*>(data)[i];
                sum+=v*v;most=std::max(most,std::abs(v));
            }
            all+=UINT64(count)*format->nChannels;
            capture->ReleaseBuffer(count);
        }
        say("Everything that was played in %d s: %.2f dB on average, %.2f dB at most",seconds,10*std::log10(sum/double(std::max<UINT64>(all,1))+1e-20),20*std::log10(most+1e-10));
    }
    /**
     * Listens.
     * @param from   Nothing before this time counts.
     * @param until  When to give up.
     * @param level  From which loudness on.
     * @return When something was heard, or below 0.
     */
    double hear(double from,double until,float level){
        double heard=-1;
        while(heard<0&&now()<until){
            UINT32 waiting=0;
            if(FAILED(capture->GetNextPacketSize(&waiting)))return -1;
            if(!waiting){Sleep(1);continue;}
            BYTE* data=nullptr;
            UINT32 count=0;
            DWORD flags=0;
            UINT64 at=0;
            if(FAILED(capture->GetBuffer(&data,&count,&flags,nullptr,&at)))return -1;
            const double begin=double(at)/1e4;                         // counts in 100 ns of the same clock
            if(!(flags&(AUDCLNT_BUFFERFLAGS_SILENT|AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR)))
                for(UINT32 i=0;i<count&&heard<0;++i)for(int c=0;c<format->nChannels;++c){
                    const double t=begin+i*1000./format->nSamplesPerSec;
                    if(t>=from&&std::abs(reinterpret_cast<float*>(data)[i*format->nChannels+c])>=level){heard=t;break;}
                }
            capture->ReleaseBuffer(count);
        }
        return heard;
    }
};
/** The sound as the game plays it: DirectSound with 44,100 Hz, and something that always runs, like the music. */
class OldSound {
    ComPtr<IDirectSound8> device;  ///< DirectSound.
    ComPtr<IDirectSoundBuffer> primary, ///< Sets the format, as in the game.
        silence,                   ///< Runs all the time.
        click;                     ///< The click.
    /**
     * Makes a buffer of a quarter second.
     * @param loud  How loud its first 5 milliseconds are.
     * @param[out] out  The buffer.
     * @return What Windows says.
     */
    HRESULT make(float loud,ComPtr<IDirectSoundBuffer>& out){
        WAVEFORMATEX f{WAVE_FORMAT_PCM,2,44100,44100*4,4,16,0};
        DSBUFFERDESC d{};
        d.dwSize=sizeof d;
        // The game's flags. The last one is ours: it lets the click be heard when another window is in front.
        d.dwFlags=DSBCAPS_LOCDEFER|DSBCAPS_GETCURRENTPOSITION2|DSBCAPS_CTRLVOLUME|DSBCAPS_STATIC|DSBCAPS_GLOBALFOCUS;
        d.dwBufferBytes=44100;d.lpwfxFormat=&f;
        HRESULT h=device->CreateSoundBuffer(&d,&out,nullptr);
        void* data=nullptr;
        DWORD size=0;
        if(SUCCEEDED(h))h=out->Lock(0,0,&data,&size,nullptr,nullptr,DSBLOCK_ENTIREBUFFER);
        if(FAILED(h))return h;
        memset(data,0,size);
        for(int i=0;i<220*2;++i)static_cast<short*>(data)[i]=short(loud*32767);
        return out->Unlock(data,size,nullptr,0);
    }
public:
    /**
     * Opens it.
     * @param window  The program's window.
     * @return What DirectSound says.
     */
    HRESULT open(HWND window){
        HRESULT h=DirectSoundCreate8(nullptr,&device,nullptr);
        if(SUCCEEDED(h))h=device->SetCooperativeLevel(window,DSSCL_PRIORITY);
        DSBUFFERDESC d{};
        d.dwSize=sizeof d;d.dwFlags=DSBCAPS_PRIMARYBUFFER;
        if(SUCCEEDED(h))h=device->CreateSoundBuffer(&d,&primary,nullptr);
        WAVEFORMATEX f{WAVE_FORMAT_PCM,2,44100,44100*4,4,16,0};
        if(SUCCEEDED(h))h=primary->SetFormat(&f);
        if(SUCCEEDED(h))h=make(0,silence);
        if(SUCCEEDED(h))h=make(kLoud,click);
        if(SUCCEEDED(h))h=silence->Play(0,0,DSBPLAY_LOOPING);
        return h;
    }
    /** Plays the click. */
    void press(){click->Stop();click->SetCurrentPosition(0);click->Play(0,0,0);}
};
/** Sound straight to Windows' mixer (WASAPI), which a thread of its own fills. */
class NewSound {
    ComPtr<IAudioClient3> client;  ///< The way to the mixer.
    ComPtr<IAudioRenderClient> render; ///< Its data.
    ComPtr<IAudioClock> clock;     ///< What the device has played.
    UINT64 written=0;              ///< Frames that were filled in.
    std::atomic<long long> mark=-1;///< Frame at which the last click begins, below 0 before that.
    bool alone=false;              ///< Exclusive, 16 bits, and always filled as a whole.
    WAVEFORMATEX* format=nullptr;  ///< How the mixer works.
    HANDLE event=nullptr;          ///< Windows wants more.
    UINT32 room=0,                 ///< Frames that fit in.
        ahead=0;                   ///< Frames that shall be in it after each filling.
    std::atomic<bool> wanted=false,///< A click shall begin.
        over=false;                ///< The thread shall end.
    std::thread thread;            ///< Fills it.
    /** What #thread does. */
    void fill(){
        DWORD task=0;
        const HANDLE pro=AvSetMmThreadCharacteristicsW(L"Pro Audio",&task);
        UINT32 left=0;             // frames of the click
        double last=0;
        while(!over){
            WaitForSingleObject(event,100);
            const double t=now();
            if(last&&t-last>period*1.5)++late;
            last=t;
            UINT32 full=0;
            BYTE* data=nullptr;
            if(!alone&&(FAILED(client->GetCurrentPadding(&full))||full>=ahead))continue;
            const UINT32 count=ahead-full;
            if(FAILED(render->GetBuffer(count,&data)))continue;
            if(wanted.exchange(false)){left=format->nSamplesPerSec/200;mark=(long long)written;}
            written+=count;
            auto* out=reinterpret_cast<float*>(data);
            auto* whole=reinterpret_cast<short*>(data);
            for(UINT32 i=0;i<count;++i){
                const float v=left?kLoud:0;
                if(left)--left;
                for(int c=0;c<format->nChannels;++c)if(alone)*whole++=short(v*32767);else *out++=v;
            }
            render->ReleaseBuffer(count,0);
        }
        if(pro)AvRevertMmThreadCharacteristics(pro);
    }
    /** Starts the device and #thread. */
    HRESULT begin(){
        HRESULT h=client->GetService(IID_PPV_ARGS(&clock));
        if(SUCCEEDED(h))h=client->Start();
        if(SUCCEEDED(h))thread=std::thread([this]{fill();});
        return h;
    }
public:
    double period=0;               ///< Milliseconds between two fillings.
    std::atomic<int> late=0;       ///< How often Windows woke the thread too late.
    /** Ends the thread. */
    ~NewSound(){
        over=true;
        if(thread.joinable())thread.join();
        if(client)client->Stop();
        if(event)CloseHandle(event);
        CoTaskMemFree(format);
    }
    /**
     * Opens it.
     * @param device  The loudspeakers.
     * @param least   With the shortest period that the driver allows, instead of the usual one.
     * @param steps   How many periods are kept filled, 0 for as many as fit in.
     * @return What Windows says.
     */
    HRESULT open(IMMDevice* device,bool least,UINT32 steps){
        HRESULT h=device->Activate(__uuidof(IAudioClient3),CLSCTX_ALL,nullptr,&client);
        if(SUCCEEDED(h))h=client->GetMixFormat(&format);
        if(SUCCEEDED(h)&&format->wBitsPerSample!=32)h=AUDCLNT_E_UNSUPPORTED_FORMAT;
        UINT32 usual=0,step=0,low=0,high=0;
        if(SUCCEEDED(h))h=client->GetSharedModeEnginePeriod(format,&usual,&step,&low,&high);
        if(FAILED(h))return h;
        const UINT32 frames=least?low:usual;
        period=frames*1000./format->nSamplesPerSec;
        h=client->InitializeSharedAudioStream(AUDCLNT_STREAMFLAGS_EVENTCALLBACK,frames,format,nullptr);
        event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        if(SUCCEEDED(h))h=client->SetEventHandle(event);
        if(SUCCEEDED(h))h=client->GetBufferSize(&room);
        ahead=steps?std::min(room,steps*frames):room;
        if(SUCCEEDED(h))h=client->GetService(IID_PPV_ARGS(&render));
        if(SUCCEEDED(h))h=begin();
        return h;
    }
    /**
     * Opens it without the mixer, with the driver's shortest step. No other program can be heard meanwhile.
     * @param device  The loudspeakers.
     * @return What Windows says.
     */
    HRESULT openAlone(IMMDevice* device){
        alone=true;
        format=static_cast<WAVEFORMATEX*>(CoTaskMemAlloc(sizeof *format));
        if(!format)return E_OUTOFMEMORY;
        REFERENCE_TIME least=0;
        HRESULT h=E_FAIL;
        for(const DWORD hertz:{48000u,44100u}){
            *format={WAVE_FORMAT_PCM,2,hertz,hertz*4,4,16,0};
            h=device->Activate(__uuidof(IAudioClient3),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(client.ReleaseAndGetAddressOf()));
            if(SUCCEEDED(h))h=client->IsFormatSupported(AUDCLNT_SHAREMODE_EXCLUSIVE,format,nullptr);
            if(h==S_OK)break;
        }
        if(h!=S_OK)return FAILED(h)?h:AUDCLNT_E_UNSUPPORTED_FORMAT;
        h=client->GetDevicePeriod(nullptr,&least);
        const auto start=[&]{return client->Initialize(AUDCLNT_SHAREMODE_EXCLUSIVE,AUDCLNT_STREAMFLAGS_EVENTCALLBACK,least,least,format,nullptr);};
        if(SUCCEEDED(h))h=start();
        if(h==AUDCLNT_E_BUFFER_SIZE_NOT_ALIGNED&&SUCCEEDED(client->GetBufferSize(&room))){
            least=REFERENCE_TIME(1e7*room/format->nSamplesPerSec+.5);  // the next size that the driver takes
            h=device->Activate(__uuidof(IAudioClient3),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(client.ReleaseAndGetAddressOf()));
            if(SUCCEEDED(h))h=start();
        }
        event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        if(SUCCEEDED(h))h=client->SetEventHandle(event);
        if(SUCCEEDED(h))h=client->GetBufferSize(&room);
        ahead=room;
        period=room*1000./format->nSamplesPerSec;
        if(SUCCEEDED(h))h=client->GetService(IID_PPV_ARGS(&render));
        // Without the mixer the first part has to be there before the start.
        BYTE* data=nullptr;
        if(SUCCEEDED(h))h=render->GetBuffer(room,&data);
        if(SUCCEEDED(h)){h=render->ReleaseBuffer(room,AUDCLNT_BUFFERFLAGS_SILENT);written=room;}
        if(SUCCEEDED(h))h=begin();
        return h;
    }
    /** Plays the click. */
    void press(){mark=-1;wanted=true;}
    /**
     * Waits until the device plays the click.
     * @return When its clock says that this began, or below 0.
     */
    double played(){
        UINT64 each=0;
        if(FAILED(clock->GetFrequency(&each))||!each)return -1;
        for(const double until=now()+400;now()<until;Sleep(1)){
            UINT64 at=0,when=0;
            if(mark<0||FAILED(clock->GetPosition(&at,&when)))continue;
            const double over_=double(at)*1000/double(each)-double(mark)*1000/format->nSamplesPerSec;
            if(over_>=0)return double(when)/1e4-over_;
        }
        return -1;
    }
};
/**
 * Measures one way of the sound.
 * @param way     Its name.
 * @param device  The loudspeakers.
 * @param press   Plays the click.
 */
void trySound(const char* way,IMMDevice* device,const std::function<void()>& press){
    Ear ear;
    if(const HRESULT h=ear.open(device);FAILED(h)){say("  %-52s cannot be recorded: %08x",way,unsigned(h));return;}
    const double begun=now();
    if(ear.hear(begun+200,begun+900,kHeard/3)>=0){say("  %-52s something else is playing, stop it and try again",way);return;}
    std::vector<double> times;
    for(int i=0;i<kTrials;++i){
        const double t=now();
        press();
        if(const double heard=ear.hear(t,t+400,kHeard);heard>=0)times.push_back(heard-t);
        ear.hear(now()+1e9,now()+20,1);                                // throws away the rest of the click
        rest();
    }
    sayTimes(way,times);
}
/**
 * Measures one of the newer ways with the clock of the device.
 * @param way   Its name.
 * @param from  The way.
 */
void tryClock(const char* way,NewSound& from){
    std::vector<double> times;
    Sleep(300);
    for(int i=0;i<kTrials;++i){
        const double t=now();
        from.press();
        if(const double heard=from.played();heard>=0)times.push_back(heard-t);
        rest();
    }
    sayTimes(way,times);
    if(from.late)say("    its thread was late %d times",from.late.load());
}
/**
 * The name of loudspeakers.
 * @param device  They.
 * @return The name as Windows shows it.
 */
std::wstring nameOf(IMMDevice* device){
    ComPtr<IPropertyStore> about;
    PROPVARIANT name{};
    std::wstring out;
    if(SUCCEEDED(device->OpenPropertyStore(STGM_READ,&about))&&SUCCEEDED(about->GetValue(PKEY_Device_FriendlyName,&name))&&name.vt==VT_LPWSTR)
        out=name.pwszVal;
    PropVariantClear(&name);
    return out;
}
/**
 * Measures all ways of the sound.
 * @param window     The program's window.
 * @param speakers   A part of the name of the loudspeakers. Empty for the usual ones.
 * @param exclusive  Also the way that silences other programs.
 */
void measureSound(HWND window,const std::wstring& speakers,bool exclusive){
    say("SOUND, from the press to Windows' mixer");
    ComPtr<IMMDeviceEnumerator> all;
    ComPtr<IMMDevice> device;
    HRESULT h=CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&all));
    if(SUCCEEDED(h))h=all->GetDefaultAudioEndpoint(eRender,eConsole,&device);
    ComPtr<IMMDeviceCollection> list;
    if(!speakers.empty()&&SUCCEEDED(h)&&SUCCEEDED(h=all->EnumAudioEndpoints(eRender,DEVICE_STATE_ACTIVE,&list))){
        device.Reset();
        h=E_NOTFOUND;
        UINT count=0;
        list->GetCount(&count);
        for(UINT i=0;i<count&&FAILED(h);++i){
            ComPtr<IMMDevice> one;
            if(SUCCEEDED(list->Item(i,&one))&&nameOf(one.Get()).find(speakers)!=std::wstring::npos){device=one;h=S_OK;}
        }
    }
    if(FAILED(h)){say("  No loudspeakers: %08x",unsigned(h));return;}
    char text[200]="";
    WideCharToMultiByte(CP_ACP,0,nameOf(device.Get()).c_str(),-1,text,sizeof text-1,nullptr,nullptr);
    say("  Loudspeakers: %s",text);
    if(speakers.empty())                                               // DirectSound here only knows the usual ones
    {
        OldSound old;
        if(FAILED(h=old.open(window)))say("  DirectSound does not open: %08x",unsigned(h));
        else trySound("Today: DirectSound",device.Get(),[&]{old.press();});
    }
    if(speakers.empty()){
        // Another stream with a short period makes the mixer work in short steps for everybody.
        NewSound helper;
        OldSound old;
        if(FAILED(h=helper.open(device.Get(),true,0))||FAILED(h=old.open(window)))say("  The faster mixer does not open: %08x",unsigned(h));
        else trySound("DirectSound, with the mixer in short steps",device.Get(),[&]{old.press();});
    }
    for(const UINT32 steps:{0u,2u,1u}){
        NewSound fresh;
        if(FAILED(h=fresh.open(device.Get(),true,steps))){say("  WASAPI does not open: %08x",unsigned(h));continue;}
        char way[80];
        if(steps)snprintf(way,sizeof way,"New: WASAPI, %u x %.1f ms ahead",steps,fresh.period);
        else snprintf(way,sizeof way,"New: WASAPI, steps of %.1f ms, all it holds",fresh.period);
        trySound(way,device.Get(),[&]{fresh.press();});
        if(fresh.late)say("    its thread was late %d times",fresh.late.load());
    }
    say("SOUND, from the press to the device, by its own clock");
    {
        NewSound fresh;
        if(FAILED(h=fresh.open(device.Get(),true,1)))say("  WASAPI does not open: %08x",unsigned(h));
        else tryClock("New: WASAPI, 1 step ahead, with the mixer",fresh);
    }
    if(exclusive){
        NewSound fresh;
        char way[80];
        if(FAILED(h=fresh.openAlone(device.Get())))say("  Exclusive does not open: %08x",unsigned(h));
        else{snprintf(way,sizeof way,"New: exclusive, steps of %.1f ms",fresh.period);tryClock(way,fresh);}
    }
    ComPtr<IAudioClient> client;
    REFERENCE_TIME usual=0,least=0;
    if(SUCCEEDED(device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,&client))&&SUCCEEDED(client->GetDevicePeriod(&usual,&least)))
        say("  The driver's shortest step without the mixer (exclusive): %.1f ms",double(least)/1e4);
}

/** Reads the desktop. */
class Eye {
    ComPtr<ID3D11Device> device;   ///< Where the copies are.
    ComPtr<ID3D11DeviceContext> context; ///< Makes them.
    ComPtr<IDXGIOutputDuplication> desktop; ///< Windows' copy of the first monitor.
    ComPtr<ID3D11Texture2D> pixel; ///< One pixel from its middle.
public:
    /** Opens it for the first monitor. */
    HRESULT open(){
        ComPtr<IDXGIFactory1> factory;
        HRESULT h=CreateDXGIFactory1(IID_PPV_ARGS(&factory));
        if(FAILED(h))return h;
        ComPtr<IDXGIAdapter1> card;
        const HMONITOR first=MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY);
        for(UINT a=0;factory->EnumAdapters1(a,card.ReleaseAndGetAddressOf())==S_OK;++a){
            ComPtr<IDXGIOutput> output;
            for(UINT o=0;card->EnumOutputs(o,output.ReleaseAndGetAddressOf())==S_OK;++o){
                DXGI_OUTPUT_DESC d{};
                output->GetDesc(&d);
                if(d.Monitor!=first)continue;
                ComPtr<IDXGIOutput1> one;
                h=D3D11CreateDevice(card.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context);
                if(SUCCEEDED(h))h=output.As(&one);
                if(SUCCEEDED(h))h=one->DuplicateOutput(device.Get(),&desktop);
                D3D11_TEXTURE2D_DESC t{1,1,1,1,DXGI_FORMAT_B8G8R8A8_UNORM,{1,0},D3D11_USAGE_STAGING,0,D3D11_CPU_ACCESS_READ,0};
                if(SUCCEEDED(h))h=device->CreateTexture2D(&t,nullptr,&pixel);
                return h;
            }
        }
        return DXGI_ERROR_NOT_FOUND;
    }
    /**
     * Waits until the middle of the monitor has a shade.
     * @param shade  0 to 255.
     * @return When Windows put it on the desktop, or below 0.
     */
    double see(int shade){
        const double begun=now()-20,until=now()+300;
        while(now()<until){
            DXGI_OUTDUPL_FRAME_INFO info{};
            ComPtr<IDXGIResource> resource;
            const HRESULT h=desktop->AcquireNextFrame(20,&info,&resource);
            answer();
            if(h==DXGI_ERROR_WAIT_TIMEOUT){if(trouble.empty())blame("the desktop did not change",0);continue;}
            if(FAILED(h)){blame("the desktop cannot be read",unsigned(h));return -1;}
            bool same=false;
            ComPtr<ID3D11Texture2D> picture;
            if(info.LastPresentTime.QuadPart&&SUCCEEDED(resource.As(&picture))){
                D3D11_TEXTURE2D_DESC d{};
                picture->GetDesc(&d);
                const D3D11_BOX box{d.Width/2,d.Height/2,0,d.Width/2+1,d.Height/2+1,1};
                context->CopySubresourceRegion(pixel.Get(),0,0,0,0,picture.Get(),0,&box);
                D3D11_MAPPED_SUBRESOURCE m{};
                if(SUCCEEDED(context->Map(pixel.Get(),0,D3D11_MAP_READ,0,&m))){
                    const BYTE* bgra=static_cast<BYTE*>(m.pData);
                    same=std::abs(bgra[0]-shade-kBlue)<8&&std::abs(bgra[2]-shade)<8;
                    if(!same)blame("the desktop has another color",*static_cast<unsigned*>(m.pData));
                    context->Unmap(pixel.Get(),0);
                }
            }
            desktop->ReleaseFrame();
            if(same&&double(info.LastPresentTime.QuadPart)/rate>=begun)return double(info.LastPresentTime.QuadPart)/rate;
        }
        return -1;
    }
};
/** Shows the window's shade, the old or the new way. */
class Painter {
    ComPtr<IDirect3D9Ex> api;      ///< Direct3D of the new way.
    ComPtr<IDirect3D9> plain;      ///< Direct3D of the old way.
    ComPtr<IDirect3DDevice9> device; ///< The device of either.
public:
    /**
     * Opens it.
     * @param window  A window over the whole monitor.
     * @param newer   Flips pictures (`FLIPEX`) instead of copying them.
     * @param width   Width of the window.
     * @param height  Its height.
     * @return What Direct3D says.
     */
    HRESULT open(HWND window,bool newer,int width,int height){
        D3DPRESENT_PARAMETERS p{};
        p.BackBufferWidth=UINT(width);p.BackBufferHeight=UINT(height);p.BackBufferFormat=D3DFMT_X8R8G8B8;
        p.BackBufferCount=newer?2:1;p.SwapEffect=newer?D3DSWAPEFFECT_FLIPEX:D3DSWAPEFFECT_COPY;
        p.hDeviceWindow=window;p.Windowed=TRUE;p.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
        if(!newer){
            plain.Attach(Direct3DCreate9(D3D_SDK_VERSION));
            return plain?plain->CreateDevice(0,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING,&p,&device):E_FAIL;
        }
        ComPtr<IDirect3DDevice9Ex> made;
        HRESULT h=Direct3DCreate9Ex(D3D_SDK_VERSION,&api);
        if(SUCCEEDED(h))h=api->CreateDeviceEx(0,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING,&p,nullptr,&made);
        if(SUCCEEDED(h))h=made->SetMaximumFrameLatency(1);
        if(SUCCEEDED(h))h=made.As(&device);
        return h;
    }
    /**
     * Shows a shade.
     * @param shade  0 to 255.
     * @return What Direct3D says.
     */
    HRESULT show(int shade){
        device->Clear(0,nullptr,D3DCLEAR_TARGET,D3DCOLOR_XRGB(shade,shade,shade+kBlue),1,0);
        return device->Present(nullptr,nullptr,nullptr,nullptr);
    }
};
/** Shows the window's shade with DXGI, the way of newer programs. It reports when the monitor took a picture. */
class Flipper {
    ComPtr<ID3D11Device> device;   ///< The graphics card.
    ComPtr<ID3D11DeviceContext> context; ///< Draws.
    ComPtr<IDXGISwapChain1> chain; ///< The pictures.
    ComPtr<IDXGISwapChainMedia> media; ///< Tells whether the desktop was in between.
public:
    int straight=0;                ///< Pictures that went to the monitor without the desktop's compositor.
    /**
     * Opens it.
     * @param window  The window. Its size counts.
     * @return What Windows says.
     */
    HRESULT open(HWND window){
        ComPtr<IDXGIDevice1> dxgi;
        ComPtr<IDXGIAdapter> card;
        ComPtr<IDXGIFactory2> factory;
        HRESULT h=D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context);
        if(SUCCEEDED(h))h=device.As(&dxgi);
        if(SUCCEEDED(h))h=dxgi->SetMaximumFrameLatency(1);
        if(SUCCEEDED(h))h=dxgi->GetAdapter(&card);
        if(SUCCEEDED(h))h=card->GetParent(IID_PPV_ARGS(&factory));
        DXGI_SWAP_CHAIN_DESC1 d{};
        d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.SampleDesc.Count=1;d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
        d.BufferCount=2;d.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        if(SUCCEEDED(h))h=factory->CreateSwapChainForHwnd(device.Get(),window,&d,nullptr,nullptr,&chain);
        if(SUCCEEDED(h))h=chain.As(&media);
        return h;
    }
    /**
     * Shows a shade.
     * @param shade  0 to 255.
     * @return What Windows says.
     */
    HRESULT show(int shade){
        ComPtr<ID3D11Texture2D> back;
        ComPtr<ID3D11RenderTargetView> view;
        HRESULT h=chain->GetBuffer(0,IID_PPV_ARGS(&back));
        if(SUCCEEDED(h))h=device->CreateRenderTargetView(back.Get(),nullptr,&view);
        if(FAILED(h))return h;
        const float color[]{float(shade)/255,float(shade)/255,float(shade+kBlue)/255,1};
        context->ClearRenderTargetView(view.Get(),color);
        return chain->Present(1,0);
    }
    /**
     * Waits until the monitor has taken the last picture.
     * @param apart  Milliseconds between two pictures of the monitor.
     * @return When that was, or below 0.
     */
    double shown(double apart){
        UINT mine=0;
        chain->GetLastPresentCount(&mine);
        for(const double until=now()+300;now()<until;Sleep(0)){
            DXGI_FRAME_STATISTICS_MEDIA s{};
            answer();
            const HRESULT h=media->GetFrameStatisticsMedia(&s);
            if(FAILED(h))blame("Windows does not report pictures",unsigned(h));
            else if(s.PresentCount!=mine)blame("Windows reports another picture, this many earlier",mine-s.PresentCount);
            else if(!s.SyncQPCTime.QuadPart)blame("Windows reports no time",0);
            else{
                straight+=s.CompositionMode!=DXGI_FRAME_PRESENTATION_MODE_COMPOSED;
                return double(s.SyncQPCTime.QuadPart)/rate-double(int(s.SyncRefreshCount-s.PresentRefreshCount))*apart;
            }
        }
        return -1;
    }
};
std::atomic<int> monitorState=-1;  ///< What Windows says of the monitor: 0 off, 1 on, 2 dimmed, -1 nothing yet.
/**
 * Windows tells a change of #monitorState, and the state at the beginning.
 * @param type     What happened.
 * @param setting  A `POWERBROADCAST_SETTING`.
 * @return Always 0.
 */
ULONG CALLBACK monitorChanged(void*,ULONG type,void* setting){
    if(type==PBT_POWERSETTINGCHANGE)monitorState=int(*static_cast<POWERBROADCAST_SETTING*>(setting)->Data);
    return 0;
}
/** Wakes the monitor if it sleeps, and says so. Without it Windows puts nothing together. */
void wakeMonitor(){
    DEVICE_NOTIFY_SUBSCRIBE_PARAMETERS to{monitorChanged,nullptr};
    HPOWERNOTIFY ask=nullptr;
    PowerSettingRegisterNotification(&GUID_CONSOLE_DISPLAY_STATE,DEVICE_NOTIFY_CALLBACK,&to,&ask);
    for(int i=0;i<20&&monitorState<0;++i)Sleep(10);
    const int before=monitorState;
    SetThreadExecutionState(ES_CONTINUOUS|ES_DISPLAY_REQUIRED|ES_SYSTEM_REQUIRED);
    // Also when it is on: only a program that has just sent input may put its window in front.
    {
        for(const LONG way:{1L,-1L}){
            INPUT move{};
            move.type=INPUT_MOUSE;move.mi.dx=way;move.mi.dwFlags=MOUSEEVENTF_MOVE;
            SendInput(1,&move,sizeof move);
        }
        for(const double until=now()+8000;now()<until&&monitorState!=1;)Sleep(50);
        if(before!=1)Sleep(3000);
    }
    say("  The monitor was %s, now it is %s",before==1?"on":before==0?"off":"dimmed or unknown",monitorState==1?"on":"not on");
    if(ask)PowerSettingUnregisterNotification(ask);
}
/** Measures both ways of the picture. @param window The program's window. */
void measurePicture(HWND window){
    say("PICTURE, from the end of drawing");
    wakeMonitor();
    DWM_TIMING_INFO t{};
    t.cbSize=sizeof t;
    if(FAILED(DwmGetCompositionTimingInfo(nullptr,&t))||!t.qpcRefreshPeriod){say("  No monitor.");return;}
    const double apart=double(t.qpcRefreshPeriod)/rate;
    const int width=GetSystemMetrics(SM_CXSCREEN),height=GetSystemMetrics(SM_CYSCREEN);
    say("  Monitor: %d x %d, %.1f Hz, %.1f ms from picture to picture",width,height,1000/apart,apart);
    SetWindowPos(window,HWND_TOPMOST,0,0,width,height,SWP_SHOWWINDOW);
    SetForegroundWindow(window);
    ShowCursor(FALSE);
    const auto run=[&](const char* way,const std::function<HRESULT(int)>& show,const std::function<double(int)>& see){
        std::vector<double> times;
        for(int i=-4;i<kTrials;++i){                                   // the first ones only warm up
            const int shade=i&1?52:24;
            const double begun=now();
            trouble.clear();
            if(const HRESULT h=show(shade);FAILED(h)){blame("nothing can be shown",unsigned(h));break;}
            const double seen=see(shade);
            if(i>=0&&seen>=begun)times.push_back(seen-begun);
            else if(trouble.empty())blame("a time that cannot be, in ms",unsigned(int(seen-begun)));
            rest();
        }
        sayTimes(way,times);
        if(times.size()<kTrials&&!trouble.empty())say("    %s",trouble.c_str());
        if(const HWND top=WindowFromPoint({width/2,height/2});top!=window){
            char kind[100]="?";
            GetClassNameA(top,kind,sizeof kind);
            say("    Another window is in front: %s",kind);
        }
    };
    for(const bool newer:{false,true}){
        const char* way=newer?"Direct3D 9Ex, flipped: until the desktop has it":"Today, copied: until the desktop has it";
        Painter painter;
        Eye eye;
        HRESULT h=painter.open(window,newer,width,height);
        if(SUCCEEDED(h))h=eye.open();
        if(FAILED(h)){say("  %-52s does not open: %08x",way,unsigned(h));continue;}
        run(way,[&](int shade){return painter.show(shade);},[&](int shade){return eye.see(shade);});
    }
    // A window that does not cover everything goes through the desktop's compositor, like the game today.
    for(const bool whole:{false,true}){
        const char* way=whole?"DXGI, full screen: until the monitor takes it":"DXGI, through the desktop: until the monitor takes it";
        SetWindowPos(window,HWND_TOPMOST,0,0,width,height-(whole?0:80),SWP_SHOWWINDOW);
        answer();
        Flipper flipper;
        if(const HRESULT h=flipper.open(window);FAILED(h)){say("  %-52s does not open: %08x",way,unsigned(h));continue;}
        run(way,[&](int shade){return flipper.show(shade);},[&](int){return flipper.shown(apart);});
        say("    straight to the monitor: %d of %d",flipper.straight,kTrials+4);
    }
    ShowCursor(TRUE);
    ShowWindow(window,SW_HIDE);
    ComPtr<IDXGIFactory5> factory;
    BOOL free=FALSE;
    if(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
        factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING,&free,sizeof free);
    say("  Variable refresh rate: Windows and the graphics driver %s it. Whether the monitor does, this cannot tell.",
        free?"allow":"do not allow");
}
}
/**
 * Measures, writes the file and shows it.
 * @param instance  The program.
 * @param line      What stands behind its name, see above.
 * @return 0 when the file was written.
 */
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR line,int){
    const std::wstring wish=line;
    const bool sound=wish.find(L"--sound")!=wish.npos,picture=wish.find(L"--picture")!=wish.npos;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    rate=double(f.QuadPart)/1000;
    timeBeginPeriod(1);
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 1;
    WNDCLASSW c{};
    c.lpfnWndProc=DefWindowProcW;c.hInstance=instance;c.lpszClassName=L"gc471_delays";
    c.hbrBackground=static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    RegisterClassW(&c);
    const HWND window=CreateWindowW(c.lpszClassName,L"Delays",WS_POPUP,0,0,64,64,nullptr,nullptr,instance,nullptr);
    if(const auto at=wish.find(L"--level ");at!=wish.npos){
        ComPtr<IMMDeviceEnumerator> all;
        ComPtr<IMMDevice> device;
        Ear ear;
        if(SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&all)))&&
           SUCCEEDED(all->GetDefaultAudioEndpoint(eRender,eConsole,&device))&&SUCCEEDED(ear.open(device.Get())))ear.level(_wtoi(wish.c_str()+at+8));
    }else if(sound||!picture){
        std::wstring speakers;
        if(const auto at=wish.find(L"--speakers ");at!=wish.npos)speakers=wish.substr(at+11);
        measureSound(window,speakers,wish.find(L"--shared")==wish.npos);
    }
    if(wish.find(L"--level ")==wish.npos&&(picture||!sound))measurePicture(window);
    DestroyWindow(window);
    timeEndPeriod(1);
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr,path,MAX_PATH);
    std::wstring file=path;
    file=file.substr(0,file.find_last_of(L'\\')+1)+L"delays.txt";
    bool saved=false;
    if(FILE* to=nullptr;!_wfopen_s(&to,file.c_str(),L"w")){saved=fputs(report.c_str(),to)>=0;fclose(to);}
    if(wish.find(L"--quiet")==wish.npos)
        MessageBoxA(nullptr,(report+(saved?"\nSaved as delays.txt.":"\ndelays.txt could not be written.")).c_str(),"Delays",MB_OK|MB_TOPMOST);
    return saved?0:1;
}
