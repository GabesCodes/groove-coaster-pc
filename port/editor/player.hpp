/**
 * @file
 * Plays the song in the editor: any place, slower without getting lower, parts again and again, with clicks for beats and notes. It knows to the millisecond
 * what is heard at the moment, because notes are tapped to it.
 */
#pragma once
#include "music.hpp"
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <atomic>
#include <deque>
#include <memory>
#include <mutex>
namespace editor {
/** Plays. */
class Player {
public:
    /** A click at a moment of the song. */
    struct Click {double at;int kind;}; ///< Seconds, and 0 for a beat, 1 for the first of a bar, 2 for a note.
    ~Player(){close();}
    /** What is played. Goes on at the same place. */
    void set(std::shared_ptr<const Samples> m){std::lock_guard l(lock);music=std::move(m);}
    /** The clicks, in order. */
    void setClicks(std::vector<Click> c){std::lock_guard l(lock);clicks=std::move(c);}
    /** Goes to a moment. */
    void seek(double s){std::lock_guard l(lock);place=s*kRate;heard.clear();old.clear();rest.clear();shown=s;}
    /** Begins to play from there. */
    void play(){
        if(broken){                                                    // other headphones were plugged in, or the old ones are gone
            close();
            ends=broken=false;written=0;
            client.Reset();render.Reset();counter.Reset();
        }
        std::lock_guard l(lock);
        if(!thread.joinable())open();
        running=true;
    }
    /** Stops. The place stays where it was heard last. */
    void pause(){const double s=now();std::lock_guard l(lock);running=false;place=s*kRate;shown=s;heard.clear();old.clear();rest.clear();}
    bool playing()const{return running;}
    /** Plays a part again and again. Without one: `to` is 0. */
    void loop(double from,double to){std::lock_guard l(lock);loopFrom=from*kRate;loopTo=to*kRate;}
    std::atomic<double> speed=1,       ///< 0.5 to 1.
        volume=1;                      ///< 0 to 1.
    std::atomic<bool> silent=false;    ///< For tests: nothing is heard, but time passes.
    /** Seconds of the song that are heard now. */
    double now(){
        std::lock_guard l(lock);
        if(!running||heard.empty())return shown;
        const double t=clock();
        double out=heard.front().from;
        for(auto& h:heard){if(h.time>t)break;out=h.from+(t-h.time)*h.speed;if(h.end>0&&out>h.end)out=h.end;}
        return shown=std::max(0.,out);
    }
private:
    std::mutex lock;                   ///< Guards everything below.
    std::shared_ptr<const Samples> music;
    std::vector<Click> clicks;
    std::atomic<bool> running=false,   ///< The music plays.
        ends=false,                    ///< The thread ends.
        broken=false;                  ///< The sound device is gone, so another one is opened the next time.
    double place=0,                    ///< Next sample of the song.
        loopFrom=0,loopTo=0,shown=0;
    /** A piece that was given to Windows. */
    struct Piece {double time,from,speed,end;}; ///< When it is heard, which second of the song it is, how fast it runs, and where it ends.
    std::deque<Piece> heard;
    std::vector<float> old;            ///< The second half of the last window, for slower music.
    std::thread thread;
    Microsoft::WRL::ComPtr<IAudioClient> client;
    Microsoft::WRL::ComPtr<IAudioRenderClient> render;
    Microsoft::WRL::ComPtr<IAudioClock> counter;
    HANDLE wake=nullptr;
    UINT32 room=0;
    UINT64 written=0;                  ///< Samples given to Windows since the start.
    double lag=0;                      ///< For a computer without sound: seconds when it began.
    static double seconds(){LARGE_INTEGER a,b;QueryPerformanceCounter(&a);QueryPerformanceFrequency(&b);return double(a.QuadPart)/double(b.QuadPart);}
    /** Seconds of sound that were heard since the start. */
    double clock(){
        if(!counter)return seconds()-lag;
        UINT64 at=0,per=1,when=0;
        if(FAILED(counter->GetFrequency(&per))||FAILED(counter->GetPosition(&at,&when))||!per)return 0;
        return double(at)/double(per)+(at?std::clamp(seconds()-double(when)*1e-7,0.,.05):0);
    }
    /** Opens the sound of Windows. Without any, time passes all the same. */
    void open(){
        using Microsoft::WRL::ComPtr;
        ComPtr<IMMDeviceEnumerator> all;ComPtr<IMMDevice> device;
        WAVEFORMATEX f{WAVE_FORMAT_PCM,2,kRate,kRate*4,4,16,0};
        wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&all)))||FAILED(all->GetDefaultAudioEndpoint(eRender,eMultimedia,&device))||
           FAILED(device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(client.GetAddressOf())))||
           FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_EVENTCALLBACK|AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM|AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,400000,0,&f,nullptr))||
           FAILED(client->SetEventHandle(wake))||FAILED(client->GetBufferSize(&room))||FAILED(client->GetService(IID_PPV_ARGS(&render)))||FAILED(client->GetService(IID_PPV_ARGS(&counter)))||FAILED(client->Start())){
            client.Reset();render.Reset();counter.Reset();lag=seconds();room=kRate/25;
        }
        thread=std::thread([this]{work();});
    }
    void close(){ends=true;if(wake)SetEvent(wake);if(thread.joinable())thread.join();if(client)client->Stop();if(wake)CloseHandle(wake);wake=nullptr;}
    void work(){
        const bool com=SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_TIME_CRITICAL);
        std::vector<float> mix;
        while(!ends){
            WaitForSingleObject(wake,client?200:10);
            std::lock_guard l(lock);
            UINT32 full=0;
            if(client){if(broken||FAILED(client->GetCurrentPadding(&full))){if(!broken){broken=true;running=false;}continue;}}
            else full=UINT32(std::max(0.,double(written)-(seconds()-lag)*kRate));
            const UINT32 n=room>full?room-full:0;
            if(!n)continue;
            mix.assign(size_t(n)*2,0);
            if(running&&music)make(mix,n);
            BYTE* to=nullptr;
            if(client&&SUCCEEDED(render->GetBuffer(n,&to))){
                auto* s=reinterpret_cast<short*>(to);
                const double v=silent?0:volume.load();
                for(size_t i=0;i<mix.size();++i)s[i]=short(std::clamp(mix[i]*v,-32768.,32767.));
                render->ReleaseBuffer(n,0);
            }
            written+=n;
            while(heard.size()>200)heard.pop_front();
        }
        if(com)CoUninitialize();
    }
    /** Mixes the next samples. */
    void make(std::vector<float>& mix,UINT32 n){
        const auto& m=*music;
        const auto all=(long long)m.size()/2;
        const auto at=[&](long long i,int c){return i<0||i>=all?0.f:float(m[size_t(i)*2+size_t(c)]);};
        for(UINT32 done=0;done<n;){
            if(loopTo>loopFrom&&place>=loopTo-1){place=loopFrom;old.clear();rest.clear();}
            const double k=speed;
            UINT32 part=n-done;
            if(loopTo>loopFrom)part=UINT32(std::clamp((loopTo-place)/k,1.,double(part)));
            const double from=place;
            if(k>.99){
                const auto p=(long long)place;
                for(UINT32 i=0;i<part;++i)for(int c=0;c<2;++c)mix[size_t(done+i)*2+size_t(c)]=at(p+i,c);
                old.clear();
            }else part=slower(mix,done,part,k,at);
            place=from+part*k;
            heard.push_back({double(written+done)/kRate,from/kRate,k,loopTo>loopFrom?loopTo/kRate:0});
            // clicks that fall into this piece
            auto c=std::lower_bound(clicks.begin(),clicks.end(),from/kRate-.05,[](auto& a,double b){return a.at<b;});
            for(;c!=clicks.end()&&c->at*kRate<place;++c){
                const double start=(c->at*kRate-from)/k,tone=c->kind==1?.27:c->kind==0?.18:.11,loud=c->kind==2?5500:7500,length=c->kind==2?220:260;
                for(double i=std::max(0.,std::ceil(start));i<part&&i-start<length*6;++i){const double x=i-start;const float v=float(loud*std::exp(-x/length)*std::sin(x*tone));mix[(done+size_t(i))*2]+=v;mix[(done+size_t(i))*2+1]+=v;}
            }
            done+=part;
        }
    }
    /** Slower music at the same height: short pieces that overlap, each taken where it fits best to the one before. */
    template<class At> UINT32 slower(std::vector<float>& mix,UINT32 done,UINT32 part,double k,const At& at){
        constexpr int hop=882,look=300;
        double p=place;
        UINT32 made=0;
        while(made<part){
            if(rest.empty()){
                long long best=(long long)p;
                if(!old.empty()){
                    double most=-1e300;
                    for(int d=-look;d<=look;d+=3){
                        double sum=0;
                        for(int i=0;i<hop;i+=6)sum+=double(old[size_t(i)*2])*double(at((long long)p+d+i,0));
                        if(sum>most){most=sum;best=(long long)p+d;}
                    }
                }
                rest.resize(size_t(hop)*2);
                for(int i=0;i<hop;++i){const float g=old.empty()?1.f:float(.5-.5*std::cos(kPi*i/hop));for(int c=0;c<2;++c)rest[size_t(i)*2+size_t(c)]=at(best+i,c)*g+(old.empty()?0.f:old[size_t(i)*2+size_t(c)]*(1-g));}
                old.resize(size_t(hop)*2);
                for(int i=0;i<hop;++i)for(int c=0;c<2;++c)old[size_t(i)*2+size_t(c)]=at(best+hop+i,c);
                used=0;
            }
            while(made<part&&used<hop){mix[size_t(done+made)*2]=rest[size_t(used)*2];mix[size_t(done+made)*2+1]=rest[size_t(used)*2+1];++made;++used;p+=k;}
            if(used>=hop)rest.clear();
        }
        return made;
    }
    std::vector<float> rest;           ///< What is left of the piece that was made last.
    int used=0;                        ///< How much of it was played.
};
}
