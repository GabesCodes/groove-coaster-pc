/**
 * @file
 * The music of a custom song: reads it, and makes the two tracks that the game plays. One is the music, the other one is only heard while the player
 * hits. Both together are the music as it is, to the last bit.
 *
 * Opus is decoded by the decoder of Windows 10 and 11 (Media Foundation), which is only loaded when a song needs it.
 */
#pragma once
#include "check.hpp"
#include "tight.hpp"
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mftransform.h>
#include <wrl/client.h>
#include <cstring>
#include <mutex>
namespace custom {
constexpr int kRate=44100;             ///< Samples a second of all songs of the game.
/** Music in memory: both channels, one after the other. */
using Samples=std::vector<short>;
/** Changes 48,000 samples a second to 44,100. A new sample is at the same time as the old ones around it, nothing is shifted. */
class Resampler {
    static constexpr int kSteps=147,   ///< New samples for every #kEvery old ones.
        kEvery=160,                    ///< See #kSteps.
        kHalf=32;                      ///< Old samples on each side that have a part in a new one.
    /** What each old sample adds, for every place between two of them: a sinc with a Kaiser window. */
    static const std::vector<float>& shares(){
        static const auto all=[]{
            const double pi=3.14159265358979323846,edge=double(kSteps)/kEvery*.97;
            const auto bessel=[](double x){double sum=1,term=1;for(int k=1;k<40;++k){term*=x/2/k;sum+=term*term;}return sum;};
            std::vector<float> out;
            for(int step=0;step<kSteps;++step){
                double row[2*kHalf],sum=0;
                for(int k=0;k<2*kHalf;++k){
                    const double t=k-kHalf+1-double(step)/kSteps,x=pi*edge*t,at=t/kHalf;
                    row[k]=std::abs(at)>=1?0:(x?std::sin(x)/x:1)*bessel(9*std::sqrt(1-at*at));
                    sum+=row[k];
                }
                for(double v:row)out.push_back(float(v/sum));
            }
            return out;
        }();
        return all;
    }
public:
    /** Changes a whole piece with two channels. */
    static Samples run(const std::vector<float>& in){
        const auto& share=shares();
        const long long n=(long long)in.size()/2,wanted=(n*kSteps+kEvery-1)/kEvery;
        Samples out(size_t(wanted)*2);
        for(long long i=0;i<wanted;++i){
            const long long place=i*kEvery/kSteps-kHalf+1;
            const auto* f=&share[size_t(i*kEvery%kSteps)*2*kHalf];
            float l=0,r=0;
            for(int k=0;k<2*kHalf;++k)if(const auto at=place+k;at>=0&&at<n){l+=in[size_t(at)*2]*f[k];r+=in[size_t(at)*2+1]*f[k];}
            out[size_t(i)*2]=short(std::clamp(std::lrint(l*32768.f),-32768l,32767l));
            out[size_t(i)*2+1]=short(std::clamp(std::lrint(r*32768.f),-32768l,32767l));
        }
        return out;
    }
};
/** Opus in an Ogg file, as RFC 7845 describes it. */
struct Ogg {
    int channels=0;                    ///< 1 or 2.
    size_t skip=0;                     ///< Samples at the start that belong to no music. The decoder needs them to begin.
    unsigned long long length=0;       ///< Samples with them. What the decoder gives behind that belongs to no music.
    std::vector<std::vector<unsigned char>> packets; ///< The packets of the sound.
    /** Reads a file. */
    explicit Ogg(Bytes d){
        std::vector<unsigned char> packet;
        int number=0;
        unsigned serial=0;
        bool first=true;
        for(size_t at=0;at<d.size();){
            if(d.size()-at<27||std::memcmp(&d[at],"OggS",4)||d[at+4])refuse("the music is damaged");
            const int parts=d[at+26];
            if(d.size()-at<size_t(27+parts))refuse("the music is damaged");
            unsigned long long granule=0;
            unsigned id=0;
            for(int i=8;i--;)granule=granule<<8|d[at+6+size_t(i)];
            for(int i=4;i--;)id=id<<8|d[at+14+size_t(i)];
            if(first){serial=id;first=false;}
            size_t data=at+27+size_t(parts);
            for(int i=0;i<parts;++i){
                const size_t n=d[at+27+size_t(i)];
                if(n>d.size()-data)refuse("the music is damaged");
                if(id==serial)packet.insert(packet.end(),d.begin()+ptrdiff_t(data),d.begin()+ptrdiff_t(data+n));
                data+=n;
                if(n==255||id!=serial)continue;
                if(number==0){
                    if(packet.size()<19||std::memcmp(packet.data(),"OpusHead",8)||packet[8]>15)refuse("the music is no Opus");
                    channels=packet[9];skip=size_t(packet[10]|packet[11]<<8);
                    if(channels<1||channels>2||packet[18]||packet[16]||packet[17]||skip>48000)refuse("the music is Opus of a kind that the game does not know");
                }else if(number>1&&!packet.empty())packets.push_back(packet);
                ++number;packet.clear();
                if(packets.size()>size_t(kLongest)*400+1000)refuse("the music is too long");
            }
            if(id==serial&&granule!=~0ull)length=granule;
            at=data;
        }
        if(packets.empty()||length<=skip)refuse("the music is empty");
        if(length>(unsigned long long)(kLongest*48000)+skip)refuse("the music is too long");
    }
};
/** Stops when a call of Windows' decoder failed. */
inline void need(HRESULT h){
    if(FAILED(h))refuse("Windows could not decode the music. On an N edition of Windows, install the Media Feature Pack");
}
/** Decodes Opus. */
inline Samples opus(Bytes file){
    using Microsoft::WRL::ComPtr;
    static constexpr GUID kind={0x63e17c10,0x2d43,0x4c42,{0x8f,0xe3,0x8d,0x8b,0x63,0xe4,0x6a,0x6a}};
    const Ogg ogg(file);
    struct Com {bool mine=SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED));~Com(){if(mine)CoUninitialize();}} com;
    if(!LoadLibraryW(L"mfplat.dll"))need(E_FAIL);                      // missing on N editions. The program itself starts without it
    static std::once_flag once;
    static HRESULT began=E_FAIL;
    std::call_once(once,[]{began=MFStartup(MF_VERSION,MFSTARTUP_LITE);});
    need(began);
    ComPtr<IMFTransform> decoder;
    need(CoCreateInstance(kind,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&decoder)));
    ComPtr<IMFMediaType> in,to;
    need(MFCreateMediaType(&in));
    in->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio);in->SetGUID(MF_MT_SUBTYPE,MFAudioFormat_Opus);
    in->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS,UINT32(ogg.channels));in->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,48000);
    need(decoder->SetInputType(0,in.Get(),0));
    need(decoder->GetOutputAvailableType(0,0,&to));
    GUID form{};
    UINT32 rate=0,count=0;
    to->GetGUID(MF_MT_SUBTYPE,&form);to->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,&rate);to->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS,&count);
    if(form!=MFAudioFormat_Float||rate!=48000||count!=UINT32(ogg.channels))need(E_FAIL);
    need(decoder->SetOutputType(0,to.Get(),0));
    MFT_OUTPUT_STREAM_INFO about{};
    need(decoder->GetOutputStreamInfo(0,&about));
    const auto make=[](size_t size,ComPtr<IMFSample>& s,ComPtr<IMFMediaBuffer>& b){
        s.Reset();b.Reset();
        need(MFCreateSample(&s));need(MFCreateMemoryBuffer(DWORD(size),&b));need(s->AddBuffer(b.Get()));
    };
    ComPtr<IMFSample> made,packet;
    ComPtr<IMFMediaBuffer> room,bytes;
    make(std::max<size_t>(about.cbSize,48000*8),made,room);
    const size_t wanted=size_t(ogg.length-ogg.skip);
    std::vector<float> all;                                            // always two channels
    all.reserve(wanted*2);
    size_t skip=ogg.skip;
    const auto hear=[&]{
        for(;;){
            MFT_OUTPUT_DATA_BUFFER o{0,made.Get(),0,nullptr};
            DWORD state=0;
            room->SetCurrentLength(0);
            const auto h=decoder->ProcessOutput(0,1,&o,&state);
            if(o.pEvents)o.pEvents->Release();
            if(h==MF_E_TRANSFORM_NEED_MORE_INPUT)return;
            need(h);
            BYTE* p=nullptr;
            DWORD size=0;
            need(room->Lock(&p,nullptr,&size));
            const auto* f=reinterpret_cast<const float*>(p);
            for(size_t i=0,n=size/4/size_t(ogg.channels);i<n;++i){
                if(skip){--skip;continue;}
                if(all.size()>=wanted*2)break;
                all.push_back(f[i*size_t(ogg.channels)]);all.push_back(f[i*size_t(ogg.channels)+size_t(ogg.channels)-1]);
            }
            room->Unlock();
        }
    };
    long long when=0;
    for(auto& one:ogg.packets){
        make(one.size(),packet,bytes);
        BYTE* p=nullptr;
        need(bytes->Lock(&p,nullptr,nullptr));
        std::memcpy(p,one.data(),one.size());
        bytes->Unlock();
        bytes->SetCurrentLength(DWORD(one.size()));
        packet->SetSampleTime(when);packet->SetSampleDuration(200000);
        when+=200000;
        if(FAILED(decoder->ProcessInput(0,packet.Get(),0)))refuse("the music is damaged");
        hear();
    }
    decoder->ProcessMessage(MFT_MESSAGE_COMMAND_DRAIN,0);
    hear();
    if(all.size()<wanted*2*9/10)refuse("the music is damaged");
    return Resampler::run(all);
}
/** Reads a WAV file: 44,100 samples a second, 16 bits, one or two channels. */
inline Samples wave(Bytes d){
    const auto number=[&](size_t at,int n){size_t v=0;if(at+size_t(n)>d.size())refuse("the music is damaged");for(;n--;)v=v<<8|d[at+size_t(n)];return v;};
    if(d.size()<44||std::memcmp(d.data(),"RIFF",4)||std::memcmp(&d[8],"WAVE",4))refuse("the music is no WAV");
    size_t channels=0;
    for(size_t at=12;at+8<=d.size();){
        const size_t size=number(at+4,4),data=at+8;
        if(!std::memcmp(&d[at],"fmt ",4)){
            channels=number(data+2,2);
            if(number(data,2)!=1||channels<1||channels>2||number(data+4,4)!=kRate||number(data+14,2)!=16)refuse("the music has to have 44,100 samples a second and 16 bits");
        }else if(!std::memcmp(&d[at],"data",4)){
            if(!channels)refuse("the music is damaged");
            const size_t n=std::min(size,d.size()-data)/2/channels;
            if(!n||n>size_t(kLongest*kRate))refuse(n?"the music is too long":"the music is empty");
            Samples out(n*2);
            for(size_t i=0;i<n;++i)for(size_t c=0;c<2;++c)out[i*2+c]=short(number(data+(i*channels+std::min(c,channels-1))*2,2));
            return out;
        }
        if(size>d.size())break;
        at=data+size+(size&1);
    }
    refuse("the music is damaged");
}
constexpr const char* kMusic[]={"music.gcm","music.opus","music.wav"}; ///< Names that the music can have in a song.
/** Looks at the music without decoding it: its form, its length, and whether this Windows can play it. Throws Refused. */
inline void lookAtMusic(const std::string& name,Bytes file){
    if(name=="music.opus"){const Ogg ogg(file);if(!LoadLibraryW(L"mfplat.dll"))need(E_FAIL);}
    else if(name=="music.wav")wave(file);
    else if(!tight::length(file,size_t(kLongest*kRate)))refuse("the music is damaged or too long");
}
/** Reads the music by the name of its file. */
inline Samples music(const std::string& name,Bytes file){
    if(name=="music.opus")return opus(file);
    if(name=="music.wav")return wave(file);
    auto out=tight::unpack(file,size_t(kLongest*kRate));
    if(out.empty())refuse("the music is damaged or too long");
    return out;
}
/**
 * Takes the part around every note out of the music.
 * @param[in,out] music  The music. What is left of it is the first track.
 * @param hits           The notes.
 * @param part           How much of the music goes into the second track there, 0 to 1.
 * @return The second track.
 */
inline Samples takeHits(Samples& music,const std::vector<Hit>& hits,double part){
    const long long n=(long long)music.size()/2,up=kRate*4/1000,down=kRate*9/100;
    std::vector<float> open(size_t(n),0.f);
    std::vector<int> whole(size_t(n)+1,0);                             // +1 where a note is fully open, -1 where that ends. So thousands of long notes at once take no longer
    const auto edge=[&](long long i,double w){if(i<n)open[size_t(i)]=std::max(open[size_t(i)],float(w));};
    for(const auto& h:hits){
        const auto a=std::max(0ll,(long long)(h.from*kRate/1000-.007*kRate)),e=std::max(a,(long long)(h.to*kRate/1000+.075*kRate));
        if(a>=n)continue;
        for(long long i=a;i<std::min(a+up,e+down);++i)edge(i,double(i-a)/double(up-1));
        if(e>a+up){++whole[size_t(std::min(n,a+up))];--whole[size_t(std::min(n,e))];}
        for(long long i=std::max(e,a+up);i<e+down;++i)edge(i,std::pow(std::cos(double(i-e)/double(down-1)*1.5707963267948966),2));
    }
    for(long long i=0,now=0;i<n;++i)if(now+=whole[size_t(i)])open[size_t(i)]=1;
    Samples out(music.size());
    for(size_t i=0;i<music.size();++i){out[i]=short(std::lrint(music[i]*double(open[i/2])*part));music[i]=short(music[i]-out[i]);}
    return out;
}
/** A WAV file of some music. */
inline std::vector<char> waveFile(const Samples& s){
    const size_t size=s.size()*2;
    std::vector<char> out;
    out.reserve(44+size);
    const auto text=[&](const char* t){out.insert(out.end(),t,t+4);};
    const auto add=[&](size_t v,int n){for(;n--;v>>=8)out.push_back(char(v&255));};
    text("RIFF");add(36+size,4);text("WAVE");text("fmt ");add(16,4);add(1,2);add(2,2);add(kRate,4);add(kRate*4,4);add(4,2);add(16,2);text("data");add(size,4);
    out.resize(44+size);
    std::memcpy(&out[44],s.data(),size);
    return out;
}
}
