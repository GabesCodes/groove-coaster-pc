/**
 * @file
 * The sound of the PC edition, see `speakers.hpp`.
 *
 * A Voice is what the game takes for a buffer of DirectSound. #mixer runs on a thread of its own and asks all voices
 * for the next few milliseconds, whenever the loudspeakers want more. #lock guards everything that both threads use.
 */
#include "../flow/flow.hpp"
#include "copy.hpp"
#include "speakers.hpp"
#include "store.hpp"
#include <audioclient.h>
#include <avrt.h>
#include <dsound.h>
#include <ks.h>
#include <ksmedia.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#include <atomic>
#include <mutex>
#include <share.h>
#include <numeric>
#include <thread>
#undef timeGetTime
#undef GetTickCount

namespace pc {
namespace {
using Microsoft::WRL::ComPtr;
constexpr GUID kPcm={1,0,0x10,{0x80,0,0,0xaa,0,0x38,0x9b,0x71}}; ///< Whole numbers as samples, in the newer form of a format.
constexpr int kTaps=64;            ///< Samples that make one of another rate.
constexpr double kTogether=5;      ///< Two parts of a song that begin within so many milliseconds begin together.
constexpr double kLong=20;         ///< Sounds of so many seconds are parts of songs. Only those are put in time, see Voice::steer().
constexpr double kClose=4;         ///< Milliseconds that a song may be away from where the game wants it.
std::mutex lock;                   ///< For everything below, apart from what is atomic.
std::atomic<int> wanted=WAY_ARCADE;///< The way, once the game has opened its sound.
std::atomic<bool> refused=false,   ///< See aloneRefused().
    always=false,                  ///< For tests: the sound can be heard although the window is not in front.
    changed=false,                 ///< Windows has other usual loudspeakers now.
    over=false;                    ///< The thread shall end.
std::atomic<HWND> window=nullptr;  ///< The game's window. As with DirectSound, nothing is heard when it is not in front.
std::thread mixer;                 ///< What run() does.
ComPtr<IDirectSound8> real;        ///< Windows' DirectSound, only with #WAY_ARCADE.
ComPtr<IDirectSoundBuffer> realFirst; ///< Its primary buffer.
WAVEFORMATEX firstFormat{WAVE_FORMAT_PCM,2,44100,176400,4,16,0}; ///< The format that the game wants for it.
long long mixed=0;                 ///< Samples that were mixed so far.
double mixedAt=0,                  ///< When the last ones were, by clock().
    block=0;                       ///< Milliseconds that they last.
int rate=48000;                    ///< Samples a second of the loudspeakers.
FILE* tape=nullptr;                ///< For tests: everything that is mixed goes here too, as `float`.
class Voice;
std::vector<Voice*> voices;        ///< All buffers that the game has.

/** The time in milliseconds. */
double clock(){
    static const double each=[]{LARGE_INTEGER f;QueryPerformanceFrequency(&f);return 1000/double(f.QuadPart);}();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return double(t.QuadPart)*each;
}
/** Turns sound of one rate into another: each new sample is made of #kTaps old ones around its place. */
struct Filter {
    int from,                      ///< Old samples for every #to new ones.
        to;                        ///< See there. The two have no common divisor.
    std::vector<float> weights;    ///< #kTaps for each of the #to places between two old samples.
    /**
     * Works out the weights: a sinc under a Kaiser window.
     * @param a  Old samples a second.
     * @param b  New ones.
     */
    Filter(int a,int b):from(a/std::gcd(a,b)),to(b/std::gcd(a,b)),weights(size_t(to)*kTaps){
        constexpr double pi=3.14159265358979,beta=7;
        const auto bessel=[](double x){
            double sum=1,part=1;
            for(int k=1;k<40;++k){part*=x/2/k;sum+=part*part;}
            return sum;
        };
        const double cut=std::min(1.,double(b)/a)*.96;
        for(int p=0;p<to;++p){
            double sum=0;
            float* w=&weights[size_t(p)*kTaps];
            for(int k=0;k<kTaps;++k){
                const double x=k-(kTaps/2-1)-double(p)/to,edge=x/(kTaps/2.);
                const double sinc=std::abs(x)<1e-9?cut:std::sin(pi*cut*x)/(pi*x);
                const double v=sinc*bessel(beta*std::sqrt(std::max(0.,1-edge*edge)))/bessel(beta);
                w[k]=float(v);
                sum+=v;
            }
            for(int k=0;k<kTaps;++k)w[k]=float(w[k]/sum);
        }
    }
};
/**
 * The filter for two rates. Kept, there are only a few.
 * @param a  Samples a second of the sound.
 * @param b  Samples a second of the loudspeakers.
 */
const Filter& filter(int a,int b){
    static std::map<std::pair<int,int>,std::unique_ptr<Filter>> all;
    auto& f=all[{a,b}];
    if(!f)f=std::make_unique<Filter>(a,b);
    return *f;
}

/** What the game takes for a buffer of DirectSound. Only what the game calls is there, the rest refuses. */
class Voice final:public IDirectSoundBuffer {
    ULONG users=1;                 ///< References.
    DWORD flags;                   ///< What it was made with.
    std::vector<char> header;      ///< The format, a `WAVEFORMATEX` with all that belongs to it.
    std::vector<char> bytes;       ///< The samples. Empty while #at_ has them.
    DWORD size;                    ///< Their number of bytes.
    ComPtr<IDirectSoundBuffer> at_;///< The real buffer, only with #WAY_ARCADE.
    LONG volume=0;                 ///< In hundredths of a decibel, as DirectSound has it.
    float loud=1;                  ///< The volume that was reached. Changes go over one filling, so nothing clicks.
    bool playing=false,            ///< It is mixed.
        loops=false;               ///< It begins again at its end.
    int place=0,                   ///< The next sample, counted over all channels.
        part=0,                    ///< How far it is to the one after it, in parts of Filter::to.
        behind=0;                  ///< Samples before #place that were heard, up to #kTaps. The others count as silence.
    /** The last song part that has begun or moved. */
    struct Start {
        double time=-1e9;          ///< When, by clock().
        long long mixed=0;         ///< #pc::mixed at that time.
        int target=0,              ///< Where the game wanted it.
            place=0,               ///< Where it is mixed next.
            part=0;                ///< Voice::part of that.
        bool kept=false;           ///< It was close enough and was left alone.
    };
    static Start last;             ///< See steer().
    /** The format. */
    const WAVEFORMATEX& form()const{return *reinterpret_cast<const WAVEFORMATEX*>(header.data());}
    /** Samples of one channel. */
    int length()const{return int(size/form().nBlockAlign);}
    /** The volume as a factor. */
    float goal()const{return volume<=DSBVOLUME_MIN?0.f:float(std::pow(10.,volume/2000.));}
    /**
     * One sample of one channel, -1 to 1.
     * @param i  Its number.
     * @param c  The channel.
     */
    float sample(int i,int c)const{
        const auto* p=reinterpret_cast<const unsigned char*>(bytes.data())+size_t(i)*form().nBlockAlign;
        switch(form().wBitsPerSample){
        case 8:return float(p[c]-128)/128;
        case 16:return float(reinterpret_cast<const short*>(p)[c])/32768;
        default:p+=c*3;return float(int(unsigned(p[0])<<8|unsigned(p[1])<<16|unsigned(p[2])<<24))/2147483648.f;
        }
    }
    /** Goes on by so many samples of the loudspeakers without a sound. */
    void skip(long long count){
        const auto& f=filter(int(form().nSamplesPerSec),rate);
        const long long go=part+count*f.from;
        part=int(go%f.to);
        behind=kTaps;
        wrap(place+go/f.to);
    }
    /** Sets the place, which may be behind the end. */
    void wrap(long long to){
        if(to>=length()){
            if(loops)to%=length();
            else{to=0;part=0;playing=false;}
        }
        place=int(to);
    }
    /** The place that belongs to this moment: the last filling is only on its way. */
    int heard()const{const int p=place-(playing?std::min(left(),behind):0);return p<0?loops?p+length():0:p;}
    /** Whether it is a part of a song. */
    bool isLong()const{return length()>=kLong*form().nSamplesPerSec;}
    /** Samples from now until the next filling, which begins at #place. */
    int left()const{return int(std::clamp(block-(clock()-mixedAt),0.,block)*form().nSamplesPerSec/1000);}
    /**
     * Puts a song exactly where the game wants it now. What is mixed next is heard a little later than what would be
     * heard now, so that much is left out. Small differences stay as they are: the game sets the music anew every few
     * seconds, and each jump would click.
     *
     * The game moves and starts the two parts of a song one after the other, and the thread may have mixed something in
     * between. So the second one follows the first.
     * @param target  The sample that belongs to this moment.
     * @param moves   It plays already.
     */
    void steer(int target,bool moves){
        const double t=clock();
        if(t-last.time<kTogether&&last.target==target){
            if(last.kept&&moves)return;
            place=last.place;part=last.part;behind=0;
            if(mixed>last.mixed)skip(mixed-last.mixed);
            return;
        }
        const int goal=target+left();
        const bool kept=moves&&std::abs(goal-place)<kClose*form().nSamplesPerSec/1000;
        if(!kept){part=behind=0;wrap(goal);}
        last={t,mixed,target,place,part,kept};
    }
public:
    /**
     * Makes one.
     * @param d  What the game wants.
     */
    explicit Voice(const DSBUFFERDESC& d):flags(d.dwFlags),header(sizeof(WAVEFORMATEX)+d.lpwfxFormat->cbSize),size(d.dwBufferBytes){
        const bool more=d.lpwfxFormat->wFormatTag!=WAVE_FORMAT_PCM;    // plain PCM may have anything in cbSize
        if(!more)header.resize(sizeof(WAVEFORMATEX));
        memcpy(header.data(),d.lpwfxFormat,header.size());
    }
    /** Whether the mixer knows the format of a buffer. */
    static bool knows(const WAVEFORMATEX& f){
        const int b=f.wBitsPerSample;
        return f.wFormatTag==WAVE_FORMAT_PCM&&(f.nChannels==1||f.nChannels==2)&&(b==8||b==16||b==24)&&
               f.nBlockAlign==f.nChannels*b/8&&f.nSamplesPerSec>=8000&&f.nSamplesPerSec<=192000;
    }
    /** Becomes silent for ever. */
    void end(){at_.Reset();playing=false;}
    /** Makes room for the samples. */
    void makeRoom(){bytes.resize(size);}
    /** Goes over to the mixer. The place in the sound stays the same. */
    HRESULT leaveReal(){
        if(!knows(form())){at_.Reset();playing=false;return DSERR_BADFORMAT;}
        filter(int(form().nSamplesPerSec),rate);                       // now, not when it is first heard
        if(!at_){if(bytes.empty())bytes.resize(size);return DS_OK;}
        DWORD status=0,now=0,many=0;
        void* data=nullptr;
        at_->GetStatus(&status);
        at_->GetCurrentPosition(&now,nullptr);
        bytes.resize(size);
        if(SUCCEEDED(at_->Lock(0,0,&data,&many,nullptr,nullptr,DSBLOCK_ENTIREBUFFER))){
            memcpy(bytes.data(),data,std::min(size,many));
            at_->Unlock(data,many,nullptr,0);
        }
        at_->Stop();
        at_.Reset();
        place=int(now/form().nBlockAlign)%std::max(1,length());
        part=behind=0;
        playing=(status&DSBSTATUS_PLAYING)!=0;
        loops=(status&DSBSTATUS_LOOPING)!=0;
        loud=0;
        return DS_OK;
    }
    /**
     * Goes over to the real DirectSound, #real.
     * @return What that says. When it refuses, the sound stays silent.
     */
    HRESULT enterReal(){
        if(!real)return DSERR_NODRIVER;
        DSBUFFERDESC d{};
        d.dwSize=sizeof d;d.dwFlags=flags|(always?DSBCAPS_GLOBALFOCUS:0);d.dwBufferBytes=size;
        d.lpwfxFormat=reinterpret_cast<WAVEFORMATEX*>(header.data());
        const HRESULT h=real->CreateSoundBuffer(&d,&at_,nullptr);
        if(FAILED(h)){at_.Reset();playing=false;return h;}
        void* data=nullptr;
        DWORD many=0;
        if(!bytes.empty()&&SUCCEEDED(at_->Lock(0,0,&data,&many,nullptr,nullptr,DSBLOCK_ENTIREBUFFER))){
            memcpy(data,bytes.data(),std::min(size,many));
            at_->Unlock(data,many,nullptr,0);
        }
        std::vector<char>().swap(bytes);
        at_->SetVolume(volume);
        at_->SetCurrentPosition(DWORD(place)*form().nBlockAlign);
        if(playing)at_->Play(0,0,loops?DSBPLAY_LOOPING:0);
        return h;
    }
    /** The loudspeakers have another rate now. */
    void newRate(){part=0;filter(int(form().nSamplesPerSec),rate);}
    /**
     * Adds its next samples.
     * @param[in,out] out  Left and right, one after the other.
     * @param count        Pairs of them.
     */
    void mix(float* out,int count){
        if(!playing||bytes.empty()||length()<1)return;
        const auto& f=filter(int(form().nSamplesPerSec),rate);
        const int many=length(),channels=form().nChannels;
        // The old samples that are needed, from kTaps/2-1 before the first place to kTaps/2 behind the last.
        const int first=place-(kTaps/2-1),need=int((part+(long long)count*f.from)/f.to)+kTaps+1;
        thread_local std::vector<float> old[2];
        for(int c=0;c<channels;++c){
            old[c].resize(size_t(need));
            for(int i=0;i<need;++i){
                int n=first+i;
                if(n<place-behind){old[c][size_t(i)]=0;continue;}
                if(loops)n=((n%many)+many)%many;
                old[c][size_t(i)]=n>=0&&n<many?sample(n,c):0;
            }
        }
        const float to=goal(),step=(to-loud)/float(count);
        for(int i=0;i<count;++i){
            const long long go=part+(long long)i*f.from;
            const size_t from=size_t(go/f.to);
            float v[2];
            for(int c=0;c<channels;++c){
                if(f.from==f.to)v[c]=old[c][from+kTaps/2-1];
                else{
                    const float *w=&f.weights[size_t(go%f.to)*kTaps],*x=&old[c][from];
                    float sum=0;
                    for(int k=0;k<kTaps;++k)sum+=w[k]*x[k];
                    v[c]=sum;
                }
            }
            loud+=step;
            out[2*i]+=v[0]*loud;
            out[2*i+1]+=v[channels-1]*loud;
        }
        loud=to;
        const long long go=part+(long long)count*f.from;
        part=int(go%f.to);
        behind=int(std::min<long long>(kTaps,behind+go/f.to));
        wrap(place+go/f.to);
    }

    // What the game calls.
    /** Only itself. */
    HRESULT __stdcall QueryInterface(REFIID,void** out)override{*out=nullptr;return E_NOINTERFACE;}
    /** One more user. */
    ULONG __stdcall AddRef()override{std::lock_guard g(lock);return ++users;}
    /** One user less. The last one frees it. */
    ULONG __stdcall Release()override{
        ULONG left;
        {
            std::lock_guard g(lock);
            left=--users;
            if(!left)voices.erase(std::remove(voices.begin(),voices.end(),this),voices.end());
        }
        if(!left)delete this;
        return left;
    }
    /** Its size and flags. */
    HRESULT __stdcall GetCaps(DSBCAPS* out)override{
        if(at_)return at_->GetCaps(out);
        out->dwFlags=flags|DSBCAPS_LOCSOFTWARE;out->dwBufferBytes=size;out->dwUnlockTransferRate=out->dwPlayCpuOverhead=0;
        return DS_OK;
    }
    /** The place that belongs to this moment, and one that is safely behind what was mixed. */
    HRESULT __stdcall GetCurrentPosition(DWORD* play,DWORD* write)override{
        std::lock_guard g(lock);
        if(at_)return at_->GetCurrentPosition(play,write);
        if(play)*play=DWORD(heard())*form().nBlockAlign;
        if(write)*write=DWORD((place+(playing?int(form().nSamplesPerSec/50):0))%std::max(1,length()))*form().nBlockAlign;
        return DS_OK;
    }
    /** The format. */
    HRESULT __stdcall GetFormat(WAVEFORMATEX* out,DWORD room,DWORD* used)override{
        if(out)memcpy(out,header.data(),std::min<size_t>(room,header.size()));
        if(used)*used=DWORD(header.size());
        return DS_OK;
    }
    /** The volume. */
    HRESULT __stdcall GetVolume(LONG* out)override{*out=volume;return DS_OK;}
    /** Not in the game. */
    HRESULT __stdcall GetPan(LONG*)override{return DSERR_CONTROLUNAVAIL;}
    /** Not in the game. */
    HRESULT __stdcall GetFrequency(DWORD*)override{return DSERR_CONTROLUNAVAIL;}
    /** Whether it plays. */
    HRESULT __stdcall GetStatus(DWORD* out)override{
        std::lock_guard g(lock);
        if(at_)return at_->GetStatus(out);
        *out=playing?DSBSTATUS_PLAYING|DSBSTATUS_LOCSOFTWARE|(loops?DSBSTATUS_LOOPING:0):0;
        return DS_OK;
    }
    /** Not in the game. */
    HRESULT __stdcall Initialize(IDirectSound*,const DSBUFFERDESC*)override{return DSERR_ALREADYINITIALIZED;}
    /** Gives the memory for new samples, in two parts if it goes around the end. */
    HRESULT __stdcall Lock(DWORD from,DWORD many,void** one,DWORD* first,void** two,DWORD* second,DWORD how)override{
        std::lock_guard g(lock);
        if(at_)return at_->Lock(from,many,one,first,two,second,how);
        if(how&DSBLOCK_ENTIREBUFFER)many=size;
        if(bytes.empty()||from>=size||many>size||!many||how&DSBLOCK_FROMWRITECURSOR)return DSERR_INVALIDPARAM;
        *one=bytes.data()+from;
        *first=std::min(many,size-from);
        if(two)*two=many>*first?bytes.data():nullptr;
        if(second)*second=many-*first;
        return DS_OK;
    }
    /** Plays. When it plays already, only the loop changes. */
    HRESULT __stdcall Play(DWORD,DWORD priority,DWORD how)override{
        std::lock_guard g(lock);
        if(at_)return at_->Play(0,priority,how);
        loops=(how&DSBPLAY_LOOPING)!=0;
        if(playing)return DS_OK;
        playing=true;
        behind=0;
        loud=goal();
        if(isLong())steer(place,false);
        return DS_OK;
    }
    /** Moves to another place. */
    HRESULT __stdcall SetCurrentPosition(DWORD to)override{
        std::lock_guard g(lock);
        if(at_)return at_->SetCurrentPosition(to);
        if(to>=size)return DSERR_INVALIDPARAM;
        const int target=int(to/form().nBlockAlign);
        if(playing&&isLong()){steer(target,true);return DS_OK;}
        place=target;
        part=behind=0;
        return DS_OK;
    }
    /** Not in the game. */
    HRESULT __stdcall SetFormat(const WAVEFORMATEX*)override{return DSERR_INVALIDCALL;}
    /** Sets the volume. */
    HRESULT __stdcall SetVolume(LONG to)override{
        std::lock_guard g(lock);
        if(to<DSBVOLUME_MIN||to>DSBVOLUME_MAX)return DSERR_INVALIDPARAM;
        volume=to;
        return at_?at_->SetVolume(to):DS_OK;
    }
    /** Not in the game. */
    HRESULT __stdcall SetPan(LONG)override{return DSERR_CONTROLUNAVAIL;}
    /** Not in the game. */
    HRESULT __stdcall SetFrequency(DWORD)override{return DSERR_CONTROLUNAVAIL;}
    /** Stops. The place stays. */
    HRESULT __stdcall Stop()override{
        std::lock_guard g(lock);
        if(at_)return at_->Stop();
        if(playing&&isLong())place=heard();
        playing=false;
        return DS_OK;
    }
    /** New samples are there. */
    HRESULT __stdcall Unlock(void* one,DWORD first,void* two,DWORD second)override{return at_?at_->Unlock(one,first,two,second):DS_OK;}
    /** Only a real buffer can get lost. */
    HRESULT __stdcall Restore()override{return at_?at_->Restore():DS_OK;}
};
Voice::Start Voice::last;

/** The primary buffer. The game only gives it a format. */
class First final:public IDirectSoundBuffer {
public:
    /** Only itself. */
    HRESULT __stdcall QueryInterface(REFIID,void** out)override{*out=nullptr;return E_NOINTERFACE;}
    /** There is one, for ever. */
    ULONG __stdcall AddRef()override{return 2;}
    /** See AddRef(). */
    ULONG __stdcall Release()override{return 1;}
    /** Not in the game, like all others that refuse. */
    HRESULT __stdcall GetCaps(DSBCAPS*)override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall GetCurrentPosition(DWORD*,DWORD*)override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall GetFormat(WAVEFORMATEX*,DWORD,DWORD*)override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall GetVolume(LONG*)override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall GetPan(LONG*)override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall GetFrequency(DWORD*)override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall GetStatus(DWORD*)override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall Initialize(IDirectSound*,const DSBUFFERDESC*)override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall Lock(DWORD,DWORD,void**,DWORD*,void**,DWORD*,DWORD)override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall Play(DWORD,DWORD,DWORD)override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall SetCurrentPosition(DWORD)override{return DSERR_INVALIDCALL;}
    /** Keeps the format, and gives it to the real one. */
    HRESULT __stdcall SetFormat(const WAVEFORMATEX* f)override{firstFormat=*f;return realFirst?realFirst->SetFormat(f):DS_OK;}
    /** Refuses. */
    HRESULT __stdcall SetVolume(LONG)override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall SetPan(LONG)override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall SetFrequency(DWORD)override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall Stop()override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall Unlock(void*,DWORD,void*,DWORD)override{return DSERR_INVALIDCALL;}
    /** Refuses. */
    HRESULT __stdcall Restore()override{return DSERR_INVALIDCALL;}
} firstBuffer;                     ///< The only one.

// ---- The loudspeakers. All of this runs on the thread.
/** What an Output writes. */
enum Kind {KIND_NONE,KIND_SHARED,KIND_ALONE};
/** The loudspeakers, opened in one of the newer ways, or nothing that only counts the time. */
class Output {
    ComPtr<IAudioClient> client;   ///< The way to them.
    ComPtr<IAudioRenderClient> render; ///< What they play next.
    HANDLE event=CreateEventW(nullptr,FALSE,FALSE,nullptr); ///< They want more.
    std::vector<char> header;      ///< Their format.
    UINT32 room=0,                 ///< Samples that fit in.
        ahead=0;                   ///< Samples that shall be in it after each filling.
    double filled=0;               ///< Without loudspeakers: until when the time was counted.
    /** The format. */
    const WAVEFORMATEX& form()const{return *reinterpret_cast<const WAVEFORMATEX*>(header.data());}
    /** Bits that count of each sample. */
    int bits()const{
        return form().wFormatTag==WAVE_FORMAT_EXTENSIBLE?reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(header.data())->Samples.wValidBitsPerSample
                                                        :form().wBitsPerSample;
    }
    /** Opens them through the mixer. */
    HRESULT share(IMMDevice* device,int steps){
        WAVEFORMATEX* f=nullptr;
        HRESULT h=client->GetMixFormat(&f);
        if(FAILED(h))return h;
        header.assign(reinterpret_cast<char*>(f),reinterpret_cast<char*>(f)+sizeof *f+f->cbSize);
        CoTaskMemFree(f);
        if(form().wBitsPerSample!=32||form().nChannels<1)return AUDCLNT_E_UNSUPPORTED_FORMAT; // it is always `float`
        // The shortest step that the driver allows, where Windows has the function for that (since version 10).
        ComPtr<IAudioClient3> newer;
        UINT32 usual=0,unit=0,least=0,most=0;
        h=client.As(&newer);
        if(SUCCEEDED(h))h=newer->GetSharedModeEnginePeriod(&form(),&usual,&unit,&least,&most);
        if(SUCCEEDED(h))h=newer->InitializeSharedAudioStream(AUDCLNT_STREAMFLAGS_EVENTCALLBACK,least,&form(),nullptr);
        if(FAILED(h)){
            client.Reset();
            REFERENCE_TIME time=0;
            h=device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,&client);
            if(SUCCEEDED(h))h=client->GetDevicePeriod(&time,nullptr);
            if(SUCCEEDED(h))h=client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_EVENTCALLBACK,0,0,&form(),nullptr);
            least=UINT32(double(time)*form().nSamplesPerSec/1e7+.5);
        }
        ahead=least*UINT32(steps);
        period=least*1000./form().nSamplesPerSec;
        return h;
    }
    /** Opens them without the mixer. `steps` makes each step so many times longer than the shortest one. */
    HRESULT takeAlone(IMMDevice* device,int steps){
        WAVEFORMATEX* f=nullptr;
        HRESULT h=client->GetMixFormat(&f);
        if(FAILED(h))return h;
        const DWORD first=f->nSamplesPerSec;
        CoTaskMemFree(f);
        h=AUDCLNT_E_UNSUPPORTED_FORMAT;
        static constexpr WORD kinds[][2]={{32,32},{32,24},{24,24},{16,16},{16,0}}; // bits of a sample, and how many count
        for(const DWORD hertz:{first,DWORD(48000),DWORD(44100)}){
            for(const auto& [box,valid]:kinds){
                WAVEFORMATEXTENSIBLE e{};
                e.Format={WAVE_FORMAT_EXTENSIBLE,2,hertz,hertz*box/4,WORD(box/4),box,22};
                e.Samples.wValidBitsPerSample=valid;e.dwChannelMask=KSAUDIO_SPEAKER_STEREO;e.SubFormat=kPcm;
                if(!valid){e.Format.wFormatTag=WAVE_FORMAT_PCM;e.Format.cbSize=0;} // the old form, for old drivers
                h=client->IsFormatSupported(AUDCLNT_SHAREMODE_EXCLUSIVE,&e.Format,nullptr);
                if(h!=S_OK)continue;
                header.assign(reinterpret_cast<char*>(&e),reinterpret_cast<char*>(&e)+sizeof(WAVEFORMATEX)+e.Format.cbSize);
                break;
            }
            if(h==S_OK)break;
        }
        if(h!=S_OK)return FAILED(h)?h:AUDCLNT_E_UNSUPPORTED_FORMAT;
        REFERENCE_TIME least=0;
        h=client->GetDevicePeriod(nullptr,&least);
        least=std::max<REFERENCE_TIME>(least,30000)*steps;             // 3 ms at least
        const auto start=[&]{return client->Initialize(AUDCLNT_SHAREMODE_EXCLUSIVE,AUDCLNT_STREAMFLAGS_EVENTCALLBACK,least,least,&form(),nullptr);};
        if(SUCCEEDED(h))h=start();
        if(h==AUDCLNT_E_BUFFER_SIZE_NOT_ALIGNED&&SUCCEEDED(client->GetBufferSize(&room))){
            least=REFERENCE_TIME(1e7*room/form().nSamplesPerSec+.5);   // the next size that the driver takes
            client.Reset();
            h=device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,&client);
            if(SUCCEEDED(h))h=start();
        }
        return h;
    }
public:
    Kind kind=KIND_NONE;           ///< How it is open.
    double period=10;              ///< Milliseconds from one filling to the next.
    /** Frees it. */
    ~Output(){close();CloseHandle(event);}
    /** Closes the loudspeakers. From then on only the time is counted. */
    void close(){
        if(client)client->Stop();
        render.Reset();client.Reset();
        kind=KIND_NONE;period=10;filled=clock();
    }
    /** Samples a second. */
    int hertz()const{return kind==KIND_NONE?48000:int(form().nSamplesPerSec);}
    /** What is open, for the log. */
    std::string text()const{
        char t[120];
        if(kind==KIND_NONE)return "none";
        snprintf(t,sizeof t,"%s, %u Hz, %d bits, steps of %.1f ms",kind==KIND_ALONE?"exclusive":"shared",unsigned(form().nSamplesPerSec),bits(),period);
        return t;
    }
    /**
     * Opens the usual loudspeakers.
     * @param how    The way.
     * @param steps  1 for the least delay, more for more safety.
     * @return What Windows says. When it fails nothing is open.
     */
    HRESULT open(Kind how,int steps){
        close();
        ComPtr<IMMDeviceEnumerator> all;
        ComPtr<IMMDevice> device;
        HRESULT h=CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&all));
        if(SUCCEEDED(h))h=all->GetDefaultAudioEndpoint(eRender,eConsole,&device);
        if(SUCCEEDED(h))h=device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,&client);
        if(SUCCEEDED(h))h=how==KIND_ALONE?takeAlone(device.Get(),steps):share(device.Get(),steps);
        if(SUCCEEDED(h))h=client->SetEventHandle(event);
        if(SUCCEEDED(h))h=client->GetBufferSize(&room);
        if(SUCCEEDED(h))h=client->GetService(IID_PPV_ARGS(&render));
        if(SUCCEEDED(h)){
            if(how==KIND_ALONE){ahead=room;period=room*1000./form().nSamplesPerSec;}
            ahead=std::min(ahead,room);
            BYTE* data=nullptr;
            h=render->GetBuffer(ahead,&data);
            if(SUCCEEDED(h))h=render->ReleaseBuffer(ahead,AUDCLNT_BUFFERFLAGS_SILENT);
        }
        if(SUCCEEDED(h))h=client->Start();
        if(FAILED(h)){close();return h;}
        kind=how;
        return h;
    }
    /** Waits until they want more. False when that took too long. */
    bool wait(){
        if(kind!=KIND_NONE)return WaitForSingleObject(event,200)==WAIT_OBJECT_0;
        Sleep(5);
        return true;
    }
    /**
     * How many samples they want now.
     * @param[out] count  The number.
     * @return False when the loudspeakers are gone.
     */
    bool wants(UINT32& count){
        count=0;
        if(kind==KIND_NONE){
            const double t=clock();
            count=UINT32(std::clamp((t-filled)*48,0.,48000.));
            filled=t-filled>1000?t:filled+count/48.;                   // the rest counts next time
            return true;
        }
        UINT32 full=0;
        if(kind==KIND_SHARED&&FAILED(client->GetCurrentPadding(&full)))return false;
        count=full<ahead?ahead-full:0;
        return true;
    }
    /**
     * Gives them samples.
     * @param pairs  Left and right, one after the other.
     * @param count  Pairs of them, as wants() has said.
     * @return False when the loudspeakers are gone.
     */
    bool give(const float* pairs,UINT32 count){
        if(kind==KIND_NONE||!count)return true;
        BYTE* data=nullptr;
        if(FAILED(render->GetBuffer(count,&data)))return false;
        const int channels=form().nChannels,box=form().wBitsPerSample/8;
        const double most=std::pow(2.,bits()-1)-1;
        const int push=box*8-bits();
        for(UINT32 i=0;i<count;++i)for(int c=0;c<channels;++c,data+=box){
            const float v=channels==1?(pairs[2*i]+pairs[2*i+1])/2:c<2?pairs[2*i+UINT32(c)]:0;
            const float cut=std::clamp(v,-1.f,1.f);
            if(kind==KIND_SHARED){memcpy(data,&cut,4);continue;}
            const int whole=int((long long)std::llround(cut*most)*(1ll<<push));
            memcpy(data,&whole,size_t(box));
        }
        return SUCCEEDED(render->ReleaseBuffer(count,0));
    }
};
/** Hears from Windows that the usual loudspeakers have changed. */
class Watcher final:public IMMNotificationClient {
public:
    /** Only what it has to be. */
    HRESULT __stdcall QueryInterface(REFIID id,void** out)override{
        const bool good=id==__uuidof(IUnknown)||id==__uuidof(IMMNotificationClient);
        *out=good?this:nullptr;
        return good?S_OK:E_NOINTERFACE;
    }
    /** It lives as long as the thread. */
    ULONG __stdcall AddRef()override{return 2;}
    /** See AddRef(). */
    ULONG __stdcall Release()override{return 1;}
    /** Other loudspeakers. */
    HRESULT __stdcall OnDefaultDeviceChanged(EDataFlow flow,ERole role,LPCWSTR)override{if(flow==eRender&&role==eConsole)changed=true;return S_OK;}
    /** Does not matter. */
    HRESULT __stdcall OnDeviceAdded(LPCWSTR)override{return S_OK;}
    /** Does not matter. */
    HRESULT __stdcall OnDeviceRemoved(LPCWSTR)override{return S_OK;}
    /** Does not matter. */
    HRESULT __stdcall OnDeviceStateChanged(LPCWSTR,DWORD)override{return S_OK;}
    /** Does not matter. */
    HRESULT __stdcall OnPropertyValueChanged(LPCWSTR,const PROPERTYKEY)override{return S_OK;}
};
/** A line for the log, which only the game's own thread may write. */
std::string news;
/** Leaves a line for the log. */
void tell(const std::string& what){std::lock_guard g(lock);news+=(news.empty()?"":"; ")+what;}
/**
 * Mixes the next samples of all voices.
 * @param[out] out  Left and right, one after the other.
 * @param count     Pairs of them.
 */
void mixAll(std::vector<float>& out,UINT32 count){
    out.assign(size_t(count)*2,0.f);
    if(!count)return;
    std::lock_guard g(lock);
    for(auto* v:voices)v->mix(out.data(),int(count));
    mixed+=count;
    mixedAt=clock();
    block=count*1000./rate;
    if(tape)fwrite(out.data(),4,out.size(),tape);
}
/** What the thread does: keeps the loudspeakers filled, and opens them anew when something has changed. */
void run(){
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return;
    DWORD task=0;
    const HANDLE pro=AvSetMmThreadCharacteristicsW(L"Pro Audio",&task);
    {
        Watcher watcher;
        ComPtr<IMMDeviceEnumerator> all;
        if(SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&all))))all->RegisterEndpointNotificationCallback(&watcher);
        Output out;
        out.close();
        std::vector<float> pairs;
        int way=-1,                // the way that `out` was opened for
            steps[3]={1,1,1};      // for each kind, see Output::open()
        bool front=false,broken=true;
        double last=clock(),       // when something was mixed
            opened=0,looked=-1e9,tried=-1e9,woken=0,late[4]={-1e9,-1e9,-1e9,-1e9};
        int lates=0;
        const auto close=[&]{
            if(out.kind!=KIND_NONE)tell("Sound closed after "+std::to_string(int((clock()-opened)/1000))+" s, late "+std::to_string(lates)+" times");
            out.close();
        };
        while(!over){
            const double t=clock();
            if(t-looked>20){
                looked=t;
                const bool now=always||GetForegroundWindow()==window;
                // In the background the loudspeakers are for the others.
                if(now!=front){front=now;if(wanted==WAY_ALONE){broken=true;tried=-1e9;}}
            }
            if(changed.exchange(false)||way!=wanted){broken=true;tried=-1e9;}
            if(broken&&t-tried>1000){                                      // without loudspeakers it looks again each second
                tried=t;
                broken=false;
                way=wanted;
                close();
                HRESULT h=S_OK;
                if(way==WAY_ALONE&&front){
                    h=out.open(KIND_ALONE,steps[KIND_ALONE]);
                    refused=FAILED(h);
                    if(FAILED(h)){char c[60];snprintf(c,sizeof c,"The loudspeakers refuse exclusive: %08x",unsigned(h));tell(c);}
                }
                if(way==WAY_SHARED||(way==WAY_ALONE&&front&&refused)){
                    h=out.open(KIND_SHARED,steps[KIND_SHARED]);
                    if(FAILED(h)){char c[60];snprintf(c,sizeof c,"No loudspeakers: %08x",unsigned(h));tell(c);broken=true;}
                }
                {
                    std::lock_guard g(lock);
                    rate=out.hertz();
                    for(auto* v:voices)v->newRate();
                }
                opened=clock();
                lates=0;
                woken=0;
                if(out.kind!=KIND_NONE)tell("Sound: "+out.text());
                // The song goes on while they open. So the music has to be where it would be.
                mixAll(pairs,UINT32(std::clamp((opened-last)*rate/1000,0.,rate*2.)));
                last=opened;
            }
            const bool rang=out.wait();
            const double now=clock();
            // Called too late? Then the loudspeakers had nothing for a moment. When that repeats, they get more ahead.
            if(out.kind!=KIND_NONE&&woken&&now-opened>1000&&now-woken>out.period*1.7){
                ++lates;
                std::rotate(late,late+1,late+4);
                late[3]=now;
                if(now-late[1]<20000&&steps[out.kind]<4){
                    ++steps[out.kind];
                    std::fill(late,late+4,-1e9);
                    broken=true;
                    tried=-1e9;
                    tell("Sound was late three times, more is kept ahead");
                }
            }
            woken=now;
            UINT32 count=0;
            if(!rang||!out.wants(count)){broken=true;out.close();continue;}
            mixAll(pairs,count);
            if(count)last=now;
            if(!front)std::fill(pairs.begin(),pairs.end(),0.f);
            if(!out.give(pairs.data(),count)){broken=true;out.close();}
        }
        close();
        if(all)all->UnregisterEndpointNotificationCallback(&watcher);
    }
    if(pro)AvRevertMmThreadCharacteristics(pro);
    CoUninitialize();
}
/** Ends the thread. */
void endMixer(){
    over=true;
    if(mixer.joinable())mixer.join();
    over=false;
    watchSpeakers();
}
/** Opens Windows' own DirectSound. */
HRESULT openReal(){
    using Create=HRESULT(WINAPI*)(LPCGUID,IDirectSound8**,IUnknown*);
    static const HMODULE dll=LoadLibraryExW(L"dsound.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    const auto create=dll?reinterpret_cast<Create>(reinterpret_cast<void*>(GetProcAddress(dll,"DirectSoundCreate8"))):nullptr;
    if(!create)return DSERR_NODRIVER;
    HRESULT h=create(nullptr,&real,nullptr);
    if(SUCCEEDED(h))h=real->SetCooperativeLevel(window,DSSCL_PRIORITY);
    DSBUFFERDESC d{};
    d.dwSize=sizeof d;d.dwFlags=DSBCAPS_PRIMARYBUFFER;
    if(SUCCEEDED(h))h=real->CreateSoundBuffer(&d,&realFirst,nullptr);
    if(SUCCEEDED(h))h=realFirst->SetFormat(&firstFormat);
    if(FAILED(h)){realFirst.Reset();real.Reset();}
    return h;
}
/** What the game takes for DirectSound. There is one. */
class Device final:public IDirectSound8 {
public:
    /** Only itself. */
    HRESULT __stdcall QueryInterface(REFIID,void** out)override{*out=nullptr;return E_NOINTERFACE;}
    /** There is one, for ever. */
    ULONG __stdcall AddRef()override{return 2;}
    /** The game is done with it. */
    ULONG __stdcall Release()override{closeSpeakers();return 0;}
    /**
     * Makes a buffer.
     * @param d         What the game wants.
     * @param[out] out  The buffer.
     */
    HRESULT __stdcall CreateSoundBuffer(const DSBUFFERDESC* d,IDirectSoundBuffer** out,IUnknown*)override{
        if(!d||!out)return DSERR_INVALIDPARAM;
        *out=nullptr;
        if(d->dwFlags&DSBCAPS_PRIMARYBUFFER){*out=&firstBuffer;return DS_OK;}
        if(!d->lpwfxFormat||!d->dwBufferBytes)return DSERR_INVALIDPARAM;
        const bool arcade=wanted==WAY_ARCADE;
        if(!arcade&&!Voice::knows(*d->lpwfxFormat))return DSERR_BADFORMAT;
        auto v=std::make_unique<Voice>(*d);
        if(!arcade)v->makeRoom();                                      // takes some milliseconds for a song, so not under the lock
        std::lock_guard g(lock);
        const HRESULT h=arcade?v->enterReal():v->leaveReal();
        if(FAILED(h))return h;
        voices.push_back(v.get());
        *out=v.release();
        return DS_OK;
    }
    /** Not in the game. */
    HRESULT __stdcall GetCaps(DSCAPS*)override{return DSERR_INVALIDCALL;}
    /** Not in the game. */
    HRESULT __stdcall DuplicateSoundBuffer(IDirectSoundBuffer*,IDirectSoundBuffer**)override{return DSERR_INVALIDCALL;}
    /** The game's window. Now everything opens. */
    HRESULT __stdcall SetCooperativeLevel(HWND h,DWORD)override{
        if(hiddenCopy())return DSERR_NODRIVER;                         // only the running game is heard
        window=h;
        always=setting("sound.always",0)!=0;
        if(const auto file=settingText("sound.tape","");!file.empty()&&!tape)tape=_fsopen(file.c_str(),"wb",_SH_DENYWR);
        wanted=soundWay();
        if(wanted==WAY_ARCADE){
            const HRESULT opened=openReal();
            if(SUCCEEDED(opened))return DS_OK;
            // No loudspeakers, or DirectSound does not work. The game would wait for its sounds and then not run at all. The newer way counts the time without
            // loudspeakers, and takes them when they come. What the player has chosen stays for the next start.
            flow::note("DirectSound does not open: %08x. Without loudspeakers the modern way takes its place",unsigned(opened));
            wanted=WAY_SHARED;
        }
        mixer=std::thread(run);
        return DS_OK;
    }
    /** Not in the game. */
    HRESULT __stdcall Compact()override{return DS_OK;}
    /** Not in the game. */
    HRESULT __stdcall GetSpeakerConfig(DWORD*)override{return DSERR_INVALIDCALL;}
    /** Not in the game. */
    HRESULT __stdcall SetSpeakerConfig(DWORD)override{return DSERR_INVALIDCALL;}
    /** Not in the game. */
    HRESULT __stdcall Initialize(LPCGUID)override{return DSERR_ALREADYINITIALIZED;}
    /** Not in the game. */
    HRESULT __stdcall VerifyCertification(DWORD*)override{return DSERR_INVALIDCALL;}
} device;                          ///< The only one.
}
SoundWay soundWay(){return SoundWay(std::clamp(setting("sound.way",WAY_ARCADE),0,2));}
bool aloneRefused(){return refused;}
void setSoundWay(SoundWay way){
    set("sound.way",way);
    if(!window||wanted==way)return;
    refused=false;
    flow::note("Sound goes way %d now",way);
    const int before=wanted.exchange(way);
    if(way==WAY_ARCADE){
        endMixer();
        std::unique_lock g(lock);
        if(const HRESULT h=openReal();FAILED(h)){                      // as at the start, see SetCooperativeLevel()
            flow::note("DirectSound does not open: %08x. The modern way takes its place",unsigned(h));
            g.unlock();
            wanted=WAY_SHARED;
            mixer=std::thread(run);
            return;
        }
        for(auto* v:voices)v->enterReal();
    }else if(before==WAY_ARCADE){
        {
            std::lock_guard g(lock);
            for(auto* v:voices)v->leaveReal();
            realFirst.Reset();
            real.Reset();
        }
        mixer=std::thread(run);
    }
}
void closeSpeakers(){
    endMixer();
    window=nullptr;
    std::lock_guard g(lock);
    for(auto* v:voices)v->end();                                       // the game frees them later, and #real has to be last
    realFirst.Reset();
    real.Reset();
    if(tape)fclose(tape);
    tape=nullptr;
}
void watchSpeakers(){
    std::string line;
    {std::lock_guard g(lock);line.swap(news);}
    if(!line.empty())flow::note("%s",line.c_str());
}
}
/**
 * In the place of the function of that name in Windows, see `speakers.hpp`.
 * @param[out] out  The device.
 * @return Always `DS_OK`. Whether it works shows in `SetCooperativeLevel()`.
 */
extern "C" HRESULT WINAPI DirectSoundCreate8(LPCGUID,IDirectSound8** out,IUnknown*){*out=&pc::device;return DS_OK;}
