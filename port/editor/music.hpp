/**
 * @file
 * Music for the editor: reads any sound file that Windows can, finds its tempo, the first beat and the parts of the song, and listens to what
 * happens on every sixteenth. Nothing here knows the window.
 */
#pragma once
#include "../custom/sound.hpp"
#include <mfreadwrite.h>
#include <complex>
#include <filesystem>
#include <fstream>
#include <numeric>
namespace editor {
namespace fs=std::filesystem;
using custom::Samples;
constexpr int kRate=custom::kRate;     ///< Samples a second of everything here.
constexpr double kPi=3.14159265358979323846,
    kPulseLate=0;                      ///< Seconds added to where beginnings show up in Heard. Notes of the arcade's songs are 4 to 5 ms before that, measured with 74 songs.
/** Something that a person should read. */
struct Trouble {std::string why;};
/** Changes any rate to 44,100 samples a second. Nothing is shifted. */
inline Samples resample(const std::vector<float>& in,int rate){
    constexpr int kHalf=24,kSteps=512;
    const double edge=std::min(1.,double(kRate)/rate)*.96;
    const int half=int(std::ceil(kHalf/std::min(1.,double(kRate)/rate)));
    std::vector<float> table(size_t(kSteps+1)*size_t(2*half));
    const auto bessel=[](double x){double sum=1,term=1;for(int k=1;k<30;++k){term*=x/2/k;sum+=term*term;}return sum;};
    for(int s=0;s<=kSteps;++s){
        double sum=0;
        auto* row=&table[size_t(s)*size_t(2*half)];
        for(int k=0;k<2*half;++k){
            const double t=k-half+1-double(s)/kSteps,x=kPi*edge*t,at=t/half;
            row[k]=float(std::abs(at)>=1?0:(x?std::sin(x)/x:1)*bessel(8*std::sqrt(1-at*at)));sum+=row[k];
        }
        for(int k=0;k<2*half;++k)row[k]=float(row[k]/sum);
    }
    const long long n=(long long)in.size()/2,wanted=(long long)(double(n)*kRate/rate);
    Samples out(size_t(wanted)*2);
    for(long long i=0;i<wanted;++i){
        const double place=double(i)*rate/kRate;
        const auto whole=(long long)place;
        const auto* f=&table[size_t((place-double(whole))*kSteps+.5)*size_t(2*half)];
        double l=0,r=0;
        for(int k=0;k<2*half;++k)if(const auto at=whole+k-half+1;at>=0&&at<n){l+=in[size_t(at)*2]*f[k];r+=in[size_t(at)*2+1]*f[k];}
        out[size_t(i)*2]=short(std::clamp(std::lrint(l*32768),-32768l,32767l));out[size_t(i)*2+1]=short(std::clamp(std::lrint(r*32768),-32768l,32767l));
    }
    return out;
}
/** Reads a whole file. */
inline std::string content(const fs::path& p){
    std::ifstream in(p,std::ios::binary);
    if(!in)throw Trouble{"The file cannot be opened."};
    return {std::istreambuf_iterator<char>(in),{}};
}
/** Reads a sound file: MP3, WAV, FLAC, M4A, WMA, Opus, and what else Windows has a codec for. */
inline Samples readMusic(const fs::path& file){
    using Microsoft::WRL::ComPtr;
    {                                                                  // Opus by the same way as in the game
        std::ifstream in(file,std::ios::binary);
        char head[64]{};
        in.read(head,64);
        if(!in&&!in.gcount())throw Trouble{"The file cannot be opened."};
        if(!std::memcmp(head,"OggS",4)){
            if(std::search(head,head+64,"OpusHead","OpusHead"+8)==head+64)throw Trouble{"Ogg Vorbis cannot be read. Please save the music as MP3, WAV, FLAC or M4A first."};
            const auto all=content(file);
            try{return custom::opus({reinterpret_cast<const unsigned char*>(all.data()),all.size()});}catch(const custom::Refused& r){throw Trouble{"The music cannot be read: "+r.why+"."};}
        }
        if(!std::memcmp(head,"GCM1",4)){
            const auto all=content(file);
            return custom::tight::unpack({reinterpret_cast<const unsigned char*>(all.data()),all.size()},size_t(kRate)*1200);
        }
    }
    const HRESULT began=MFStartup(MF_VERSION,MFSTARTUP_LITE);
    if(FAILED(began))throw Trouble{"Windows cannot read music here. On an N edition of Windows, install the Media Feature Pack."};
    const auto good=[](HRESULT h){if(FAILED(h))throw Trouble{"Windows cannot read this file. Please save the music as MP3, WAV, FLAC or M4A first."};};
    ComPtr<IMFSourceReader> reader;
    good(MFCreateSourceReaderFromURL(file.c_str(),nullptr,&reader));
    constexpr DWORD sound=DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM);
    reader->SetStreamSelection(DWORD(MF_SOURCE_READER_ALL_STREAMS),FALSE);
    good(reader->SetStreamSelection(sound,TRUE));
    ComPtr<IMFMediaType> want,got;
    good(MFCreateMediaType(&want));
    want->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio);want->SetGUID(MF_MT_SUBTYPE,MFAudioFormat_Float);
    good(reader->SetCurrentMediaType(sound,nullptr,want.Get()));
    good(reader->GetCurrentMediaType(sound,&got));
    UINT32 rate=0,channels=0;
    got->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,&rate);got->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS,&channels);
    if(rate<8000||rate>384000||!channels||channels>8)good(E_FAIL);
    std::vector<float> all;
    for(;;){
        DWORD flags=0;
        ComPtr<IMFSample> sample;
        good(reader->ReadSample(sound,0,nullptr,&flags,nullptr,&sample));
        if(flags&MF_SOURCE_READERF_ENDOFSTREAM)break;
        if(!sample)continue;
        ComPtr<IMFMediaBuffer> buffer;
        good(sample->ConvertToContiguousBuffer(&buffer));
        BYTE* p=nullptr;
        DWORD size=0;
        good(buffer->Lock(&p,nullptr,&size));
        const auto* f=reinterpret_cast<const float*>(p);
        for(size_t i=0,n=size/4/channels;i<n;++i){
            float l=f[i*channels],r=f[i*channels+(channels>1)];
            if(channels>=6){const float mid=f[i*channels+2]*.7f;l=(l+mid+f[i*channels+4]*.5f)*.6f;r=(r+mid+f[i*channels+5]*.5f)*.6f;}
            all.push_back(l);all.push_back(r);
        }
        buffer->Unlock();
        if(all.size()/2>size_t(rate)*1200)throw Trouble{"The music is longer than 20 minutes."};
    }
    if(all.size()<size_t(rate)*10)throw Trouble{"The music is shorter than 5 seconds."};
    if(rate!=UINT32(kRate))return resample(all,int(rate));
    Samples out(all.size());
    for(size_t i=0;i<all.size();++i)out[i]=short(std::clamp(std::lrint(all[i]*32768.f),-32768l,32767l));
    return out;
}

// ---- Listening
constexpr int kHop=128;                ///< Samples from one look to the next: 2.9 ms.
/** What was heard in the whole file, one value for each #kHop samples. */
struct Heard {
    std::vector<float> beat,           ///< How much begins there, of all heights.
        low,                           ///< The same of the lowest: bass drums.
        high,                          ///< The same of the highest: cymbals and snares.
        loud,                          ///< How loud it is.
        shine;                         ///< How loud the highest sounds are, from 7,600 Hz on: cymbals.
    std::vector<std::array<float,12>> tones; ///< Which notes of the scale sound, for every 16th look.
};
/** The fast Fourier transform, in place. The size is a power of two. */
inline void transform(std::vector<std::complex<float>>& a){
    const size_t n=a.size();
    for(size_t i=1,j=0;i<n;++i){size_t bit=n>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j)std::swap(a[i],a[j]);}
    for(size_t len=2;len<=n;len<<=1){
        const double w=-2*kPi/double(len);
        static thread_local std::vector<std::complex<float>> turn;
        turn.resize(len/2);
        for(size_t k=0;k<len/2;++k)turn[k]={float(std::cos(w*double(k))),float(std::sin(w*double(k)))};
        for(size_t i=0;i<n;i+=len)for(size_t k=0;k<len/2;++k){const auto u=a[i+k],v=a[i+k+len/2]*turn[k];a[i+k]=u+v;a[i+k+len/2]=u-v;}
    }
}
/** Listens to music, with several threads. */
inline Heard listen(const Samples& s){
    constexpr int kSize=1024,kBands=30;
    const int n=int(s.size()/2/kHop);
    Heard h;
    h.beat.assign(size_t(n),0);h.low=h.high=h.loud=h.shine=h.beat;h.tones.assign(size_t(n/16+1),{});
    std::vector<std::array<float,kBands>> bands(static_cast<size_t>(n));
    std::array<int,kBands+1> edges{};
    for(int b=0;b<=kBands;++b)edges[size_t(b)]=std::max(b+1,int(40*std::pow(14000./40,double(b)/kBands)*kSize/kRate));
    const int threads=std::clamp(int(std::thread::hardware_concurrency())-1,1,8);
    std::vector<std::thread> all;
    for(int t=0;t<threads;++t)all.emplace_back([&,t]{
        std::vector<std::complex<float>> x(kSize),y(8192);
        for(int i=n*t/threads;i<n*(t+1)/threads;++i){
            const long long from=(long long)i*kHop-kSize/2;
            double sum=0;
            for(int k=0;k<kSize;++k){
                const auto at=from+k;
                const float v=at<0||at>=(long long)s.size()/2?0.f:float(s[size_t(at)*2]+s[size_t(at)*2+1])/65536.f;
                sum+=v*v;
                x[size_t(k)]=v*float(.5-.5*std::cos(2*kPi*k/kSize));
            }
            h.loud[size_t(i)]=float(std::sqrt(sum/kSize));
            transform(x);
            for(int b=0;b<kBands;++b){
                float e=0;
                for(int k=edges[size_t(b)];k<std::max(edges[size_t(b)]+1,edges[size_t(b)+1]);++k)e+=std::norm(x[size_t(k)]);
                bands[size_t(i)][size_t(b)]=std::log1p(200*std::sqrt(e)/8);
                if(b>26)h.shine[size_t(i)]+=e;
            }
            h.shine[size_t(i)]=std::sqrt(h.shine[size_t(i)])/8;
            if(i%16==0){                                               // longer, to tell notes apart
                for(int k=0;k<8192;++k){
                    const auto at=(long long)i*kHop-4096+k;
                    y[size_t(k)]=(at<0||at>=(long long)s.size()/2?0.f:float(s[size_t(at)*2]+s[size_t(at)*2+1])/65536.f)*float(.5-.5*std::cos(2*kPi*k/8192));
                }
                transform(y);
                auto& c=h.tones[size_t(i/16)];
                for(int k=20;k<800;++k){const double note=12*std::log2(double(k)*kRate/8192/440)+69;c[size_t(int(note+.5)%12)]+=std::sqrt(std::abs(y[size_t(k)]));}
            }
        }
    });
    for(auto& t:all)t.join();
    for(int i=3;i<n;++i)for(int b=0;b<kBands;++b){
        // against the loudest of the neighbors a little before, so that a trembling tone is no beginning
        const auto& old=bands[size_t(i-3)];
        float was=old[size_t(b)];
        if(b)was=std::max(was,old[size_t(b-1)]);
        if(b+1<kBands)was=std::max(was,old[size_t(b+1)]);
        const float up=std::max(0.f,bands[size_t(i)][size_t(b)]-was);
        h.beat[size_t(i)]+=up;
        if(b<8)h.low[size_t(i)]+=up;
        if(b>21)h.high[size_t(i)]+=up;
    }
    // without what goes on all the time
    for(auto* v:{&h.beat,&h.low,&h.high}){
        const int wide=int(.4*kRate/kHop);
        std::vector<double> sums(size_t(n)+1);
        for(int i=0;i<n;++i)sums[size_t(i)+1]=sums[size_t(i)]+(*v)[size_t(i)];
        std::vector<float> out(static_cast<size_t>(n));
        for(int i=0;i<n;++i){const int a=std::max(0,i-wide),b=std::min(n,i+wide);out[size_t(i)]=std::max(0.f,(*v)[size_t(i)]-float((sums[size_t(b)]-sums[size_t(a)])/(b-a)));}
        *v=std::move(out);
    }
    return h;
}
/** Tempo and the first bar line. */
struct Pulse {
    double tempo=120,                  ///< Beats a minute.
        first=0,                       ///< Seconds in the file where a bar begins, 0 to one bar.
        sure=0;                        ///< How clear it is, 0 to 1.
};
/** How well beginnings fall on a pulse, and where it lies best: the length and angle of one turn of the Fourier transform. */
inline std::complex<double> pull(const std::vector<float>& v,double beats){   // beats for each look
    std::complex<double> sum=0,turn=std::polar(1.,-2*kPi*beats),at=1;
    size_t k=0;
    for(float x:v){sum+=at*double(x);at*=turn;if(!(++k&1023))at/=std::abs(at);}
    return sum;
}
/** Finds the phase for a tempo: seconds of a beat, from 0 to one beat. It is the time when sounds begin, not when they are loudest. */
inline double findPhase(const Heard& h,double tempo){
    const double beat=60/tempo*kRate/kHop;                             // in looks
    const int parts=int(beat*2);
    std::vector<double> sums(static_cast<size_t>(parts));
    for(size_t i=0;i<h.beat.size();++i)sums[size_t(std::fmod(double(i),beat)/beat*parts)%size_t(parts)]+=double(h.beat[i])+.7*double(h.low[i]);
    // the sum over the next 12 ms
    const int w=std::max(1,int(.012*kRate/kHop/beat*parts));
    int best=0;
    double most=-1;
    for(int p=0;p<parts;++p){double v=0;for(int k=0;k<w;++k)v+=sums[size_t((p+k)%parts)];if(v>most){most=v;best=p;}}
    double top=0,all=0;
    for(int k=0;k<w;++k){const double v=sums[size_t((best+k)%parts)];top+=v*(best+k+.5);all+=v;}
    // A look hears a sound half a window before its middle is there. The value is measured with clicks, see --test in editor.cpp.
    const double at=(all>0?top/all:best)/parts*beat*kHop/kRate+kPulseLate;
    return std::fmod(at+60/tempo,60/tempo);
}
/**
 * Which of four beats begins the bar: where the harmony of the four beats behind it is the least like that of the four before, and where the bass begins. Right
 * for three of four songs of the arcade, whose charts begin with a bar.
 */
inline int findBar(const Heard& h,double tempo,double phase){
    const double beat=60/tempo*kRate/kHop;
    const int beats=int((double(h.beat.size())-phase*kRate/kHop)/beat)-1;
    if(beats<16)return 0;
    std::vector<std::array<double,12>> tone(static_cast<size_t>(beats));
    std::vector<double> low(static_cast<size_t>(beats));
    for(int b=0;b<beats;++b){
        const double at=phase*kRate/kHop+b*beat;
        auto& c=tone[size_t(b)];
        for(int i=int((at+beat*.25)/16+.5);i<=int((at+beat*.8)/16);++i)if(i>=0&&i<int(h.tones.size()))for(size_t k=0;k<12;++k)c[k]+=double(h.tones[size_t(i)][k]);
        double all=1e-9;
        for(double v:c)all+=v*v;
        for(auto& v:c)v/=std::sqrt(all);
        for(int k=-4;k<8;++k)if(const int i=int(at)+k;i>=0&&i<int(h.low.size()))low[size_t(b)]=std::max(low[size_t(b)],double(h.low[size_t(i)]));
    }
    double score[4]{};
    const auto add=[&](const std::vector<double>& v,double weight){
        const double mean=std::accumulate(v.begin(),v.end(),0.)/double(v.size())+1e-9;
        double sum[4]{};
        int n[4]{};
        for(size_t b=0;b<v.size();++b){sum[b%4]+=v[b];++n[b%4];}
        for(int k=0;k<4;++k)score[k]+=weight*sum[k]/std::max(1,n[k])/mean;
    };
    add(low,.4);
    for(const auto& [w,weight]:{std::pair{2,.5},{4,3.}}){
        std::vector<double> change(static_cast<size_t>(beats));
        for(int b=w;b+w<=beats;++b){
            std::array<double,12> x{},y{};
            for(int k=0;k<w;++k)for(size_t i=0;i<12;++i){x[i]+=tone[size_t(b-1-k)][i];y[i]+=tone[size_t(b+k)][i];}
            double xy=0,xx=1e-9,yy=1e-9;
            for(size_t i=0;i<12;++i){xy+=x[i]*y[i];xx+=x[i]*x[i];yy+=y[i]*y[i];}
            change[size_t(b)]=1-xy/std::sqrt(xx*yy);
        }
        add(change,weight);
    }
    return int(std::max_element(score,score+4)-score);
}
/** Finds the tempo of a whole song, which has to be the same all the time. */
inline Pulse findPulse(const Heard& h){
    Pulse out;
    std::vector<float> v(h.beat.size());
    for(size_t i=0;i<v.size();++i)v[i]=h.beat[i]+h.low[i];
    const double looks=double(kRate)/kHop,all=std::accumulate(v.begin(),v.end(),0.)+1e-9;
    // roughly: every tempo from 70 to 210, by how well beats, halves and quarters of them are met
    const auto rate=[&](double t){
        const double f=t/60/looks;
        const double one=std::abs(pull(v,f)),two=std::abs(pull(v,f*2)),four=std::abs(pull(v,f*4));
        const double usual=std::exp(-.5*std::pow(std::log2(t/145)/.55,2));
        return (one+.7*two+.35*four)/all*usual;
    };
    const double length=double(v.size())/looks,step=std::max(.05,10/length);
    std::vector<std::pair<double,double>> found;
    for(double t=70;t<=210;t+=step)found.push_back({rate(t),t});
    std::sort(found.rbegin(),found.rend());
    double best=found[0].second,most=-1;
    for(size_t i=0;i<std::min<size_t>(6,found.size());++i)for(double d=-step;d<=step;d+=step/12)if(const double r=rate(found[i].second+d);r>most){most=r;best=found[i].second+d;}
    for(double d=step/24;d>.0004;d/=2)for(double side:{-d,d})if(const double r=rate(best+side);r>most){most=r;best+=side;}
    out.sure=std::min(1.,most*1.6);
    if(std::abs(best-std::round(best))<.04)best=std::round(best);       // nearly all music that is made on a computer
    else if(std::abs(best*2-std::round(best*2))<.03)best=std::round(best*2)/2;
    out.tempo=std::round(best*1000)/1000;
    out.first=findPhase(h,out.tempo);
    out.first+=findBar(h,out.tempo,out.first)*60/out.tempo;
    return out;
}
/** What is heard on a sixteenth of the song, each from 0 to about 1. */
struct Slot {float hit=0,low=0,high=0,loud=0;};
/** Listens to every sixteenth. `shift` is how many seconds the song begins before the file. */
inline std::vector<Slot> slotsOf(const Heard& h,double tempo,double shift,int count){
    std::vector<Slot> out(static_cast<size_t>(std::max(0,count)));
    const double each=60/tempo/4,looks=double(kRate)/kHop;
    for(size_t i=0;i<out.size();++i){
        const double at=(double(i)*each-shift-kPulseLate)*looks;
        const auto top=[&](const std::vector<float>& v){float m=0;for(int k=-int(.018*looks);k<=int(.03*looks);++k)if(const int n=int(at)+k;n>=0&&n<int(v.size()))m=std::max(m,v[size_t(n)]);return m;};
        out[i].hit=top(h.beat);out[i].low=top(h.low);out[i].high=top(h.high);
        float sum=0;
        int n=0;
        for(int k=0;k<int(each*looks);++k)if(const int a=int(at)+k;a>=0&&a<int(h.loud.size())){sum+=h.loud[size_t(a)];++n;}
        out[i].loud=n?sum/float(n):0;
    }
    for(float Slot::*f:{&Slot::hit,&Slot::low,&Slot::high,&Slot::loud}){
        std::vector<float> v;
        for(auto& s:out)v.push_back(s.*f);
        if(v.empty())break;
        std::sort(v.begin(),v.end());
        const float top=std::max(1e-6f,v[v.size()*95/100]);
        for(auto& s:out)s.*f=std::min(1.5f,s.*f/top);
    }
    return out;
}
/** A part of the song that sounds the same. */
struct Found {
    /** What it seems to be. */
    enum Kind {OTHER,INTRO,CHORUS};
    int bar=0;                         ///< Its first bar.
    double energy=0;                   ///< 0 the quietest, 1 the strongest.
    Kind kind=OTHER;                   ///< What it seems to be.
};
/**
 * Finds the parts of a song. Where harmony, rhythm, loudness or cymbals change, a part may begin, and the best row of parts wins: 8 bars are the most usual, 4, 12 and
 * 16 are fine, others need a clearer change. Half of the borders are where the stage of an arcade song changes too, measured with 51 songs. By chance it is 15 %.
 */
inline std::vector<Found> findParts(const Heard& h,double tempo,double shift,int bars){
    bars=std::max(1,bars);
    const size_t n=size_t(bars);
    const double beat=60/tempo,looks=double(kRate)/kHop;
    const auto mean=[&](const std::vector<float>& v,double a,double b){double m=0;int k=0;for(int i=std::max(0,int((a-shift)*looks));i<std::min(int((b-shift)*looks),int(v.size()));++i,++k)m+=double(v[size_t(i)]);return k?m/k:0;};
    const auto middle=[](std::vector<double> v,double at=.5){if(v.empty())return 0.;const size_t k=std::min(v.size()-1,size_t(double(v.size())*at));std::nth_element(v.begin(),v.begin()+ptrdiff_t(k),v.end());return v[k];};
    std::vector<std::array<double,5>> level(n);                        // loudness, beginnings, bass drums, snares, cymbals
    std::vector<std::array<double,4>> shine(n);
    std::vector<std::array<double,48>> tone(n);
    std::vector<std::array<double,32>> drums(n);
    for(size_t b=0;b<n;++b){
        const double t=double(b)*4*beat;
        const std::vector<float>* all[]={&h.loud,&h.beat,&h.low,&h.high,&h.shine};
        for(size_t k=0;k<5;++k)level[b][k]=mean(*all[k],t,t+4*beat);
        for(size_t k=0;k<4;++k){
            shine[b][k]=mean(h.shine,t+double(k)*beat,t+double(k+1)*beat);
            double sum=1e-9;
            for(int i=int((t+(double(k)+.1)*beat-shift)*looks/16);i<int((t+(double(k)+.95)*beat-shift)*looks/16);++i)if(i>=0&&i<int(h.tones.size()))for(size_t z=0;z<12;++z)tone[b][k*12+z]+=double(h.tones[size_t(i)][z]);
            for(size_t z=0;z<12;++z)sum+=tone[b][k*12+z]*tone[b][k*12+z];
            for(size_t z=0;z<12;++z)tone[b][k*12+z]/=std::sqrt(sum);
        }
        for(size_t k=0;k<16;++k){const double at=t+double(k)*.25*beat;drums[b][k]=std::sqrt(mean(h.low,at-.06*beat,at+.12*beat));drums[b][k+16]=std::sqrt(mean(h.high,at-.06*beat,at+.12*beat));}
    }
    // bars in which nearly nothing is heard say nothing about the others
    double most=1e-9;
    for(auto& x:level)most=std::max(most,x[0]);
    std::vector<char> heard(n);
    size_t loud=0;
    for(size_t b=0;b<n;++b){heard[b]=level[b][0]>most*.15;loud+=size_t(heard[b]);}
    if(bars<8||loud<4)return {Found{}};
    const auto centre=[&](auto& rows,size_t group){                    // what is not the same all the time, as directions of length 1
        const size_t width=rows[0].size();
        std::vector<double> m(group);
        for(size_t b=0;b<n;++b)if(heard[b])for(size_t k=0;k<width;++k)m[k%group]+=rows[b][k]/double(loud*(width/group));
        for(size_t b=0;b<n;++b){
            double sum=1e-9;
            for(size_t k=0;k<width;++k){rows[b][k]=heard[b]?rows[b][k]-m[k%group]:0;sum+=rows[b][k]*rows[b][k];}
            for(auto& v:rows[b])v/=std::sqrt(sum);
        }
    };
    centre(tone,12);centre(drums,32);
    for(size_t k=0;k<5;++k){
        double top=0;
        for(auto& x:level)top=std::max(top,x[k]);
        std::vector<double> v;
        for(size_t b=0;b<n;++b){level[b][k]=std::log(level[b][k]+top*.02+1e-9);if(heard[b])v.push_back(level[b][k]);}
        const double m=middle(v);
        for(auto& x:v)x=(x-m)*(x-m);
        const double wide=std::sqrt(middle(v))*1.48+.12;
        for(auto& x:level)x[k]=std::clamp((x[k]-m)/wide,-3.,3.);
    }
    const auto dot=[](const auto& a,const auto& b){double v=0;for(size_t k=0;k<a.size();++k)v+=a[k]*b[k];return v;};
    std::vector<double> alike(n*n),harmony(n*n);
    for(size_t i=0;i<n;++i)for(size_t j=i;j<n;++j){
        double far_=0;
        for(size_t k=0;k<5;++k)far_+=(level[i][k]-level[j][k])*(level[i][k]-level[j][k]);
        harmony[i*n+j]=harmony[j*n+i]=dot(tone[i],tone[j]);
        alike[i*n+j]=alike[j*n+i]=harmony[i*n+j]+.6*dot(drums[i],drums[j])-.35*std::sqrt(far_);
    }
    // how much changes at each bar line, seen from near and from afar
    std::vector<double> change(n);
    for(const auto& [w,weight]:{std::pair{1,.15},{2,.3},{4,1.},{8,.4}}){
        std::vector<double> v(n);
        for(int b=1;b<bars;++b){
            const int a=std::max(0,b-w),e=std::min(bars,b+w);
            if(e-b<std::min(w,2))continue;
            const auto among=[&](int i0,int i1,int j0,int j1){double m=0;for(int i=i0;i<i1;++i)for(int j=j0;j<j1;++j)m+=alike[size_t(i)*n+size_t(j)];return m/((i1-i0)*(j1-j0));};
            v[size_t(b)]=(among(a,b,a,b)+among(b,e,b,e))/2-among(a,b,b,e);
        }
        const double usual=std::max(1e-6,middle(v,.84)-middle(v));
        for(size_t b=0;b<n;++b)change[b]+=weight*std::clamp(v[b]/usual,-2.,4.)/1.85;
    }
    {                                                                  // and whether a cymbal rings on its first beat
        double top=1e-9;
        for(auto& x:shine)for(double v:x)top=std::max(top,v);
        for(auto& x:shine)for(double& v:x)v=std::log(v+top*.02);
        std::vector<double> v(n),size(n);
        for(size_t b=1;b<n;++b){const auto& x=shine[b-1];v[b]=shine[b][0]-std::max(x[3],(x[1]+x[2]+x[3])/3);size[b]=std::abs(v[b]);}
        const double usual=std::max(1e-6,middle(size,.7));
        for(size_t b=0;b<n;++b)change[b]+=.3*std::clamp(v[b]/usual,-1.,3.);
    }
    static constexpr double length[21]={0,0,-2.3,-2.5,0,-1.1,-.5,-1,.5,-.9,-.4,-.9,.1,-1,-.8,-1.1,0,-1.3,-1.1,-1.4,-.9};
    std::vector<double> best(n+1,-1e9);
    std::vector<int> from(n+1);
    best[0]=0;
    for(int e=1;e<=bars;++e)for(int l=2;l<=std::min(20,e);++l){
        const int a=e-l;
        if(best[size_t(a)]<-1e8)continue;
        const double v=best[size_t(a)]+.7*length[l]*(e<bars&&a?1:.5)+(e<bars?change[size_t(e)]-2.3:0);
        if(v>best[size_t(e)]){best[size_t(e)]=v;from[size_t(e)]=a;}
    }
    std::vector<int> cuts;
    for(int e=bars;e>0;){e=from[size_t(e)];cuts.push_back(e);}
    std::reverse(cuts.begin(),cuts.end());
    if(cuts.size()>2&&cuts[1]<4)cuts.erase(cuts.begin()+1);            // the silence before the music is no part of its own
    // how strong each one is: loudness first, then cymbals
    std::vector<Found> out;
    const size_t count=cuts.size();
    const auto end=[&](size_t i){return i+1<count?cuts[i+1]:bars;};
    double lo=1e9,hi=-1e9;
    for(size_t i=0;i<count;++i){
        double e=0;
        int k=0;
        for(int b=cuts[i];b<end(i);++b)if(heard[size_t(b)]){e+=level[size_t(b)][0]+.5*level[size_t(b)][4]+.15*level[size_t(b)][1];++k;}
        out.push_back({cuts[i],k?e/k:-3});
        lo=std::min(lo,out.back().energy);hi=std::max(hi,out.back().energy);
    }
    std::vector<double> order;
    for(auto& p:out)order.push_back(p.energy);
    std::sort(order.begin(),order.end());
    for(auto& p:out){                                                  // loud music has little between its quiet and its strong parts, so their order counts as well
        const double rank=count>1?double(std::lower_bound(order.begin(),order.end(),p.energy)-order.begin())/double(count-1):.5;
        p.energy=(hi>lo?(p.energy-lo)/(hi-lo):.5)*.5+rank*.5;
    }
    // the chorus is the strongest part that comes again
    const double start=[&]{for(size_t b=0;b<n;++b)if(heard[b])return double(b)*4*beat;return 0.;}();
    for(auto& p:out)if(double(p.bar)*4*beat<start+13&&double(end(size_t(&p-out.data()))-p.bar)<double(bars)*.3)p.kind=Found::INTRO;
    const auto same=[&](size_t i,size_t j){                            // they may begin up to two bars apart
        const int m=std::min({end(i)-cuts[i],end(j)-cuts[j],8});
        double top=-1;
        for(int d=-2;d<=2;++d){
            double v=0;
            int k=0;
            for(int x=0;x<m;++x)if(const int q=cuts[j]+x+d;q>=cuts[j]&&q<end(j)){v+=harmony[size_t(cuts[i]+x)*n+size_t(q)];++k;}
            if(k>=std::max(2,m-2))top=std::max(top,v/k);
        }
        return top>.55;
    };
    double top=-1;
    std::vector<size_t> chorus;
    for(size_t i=0;i<count;++i)if(out[i].kind!=Found::INTRO){
        std::vector<size_t> all;
        double e=0;
        for(size_t j=0;j<count;++j)if(j==i||(out[j].kind!=Found::INTRO&&(same(i,j)||same(j,i)))){all.push_back(j);e+=out[j].energy;}
        e=e/double(all.size())+(all.size()>1?.2:0)+(all.size()>2?.1:0);
        if(e>top&&(out[i].energy>.5||count<4)){top=e;chorus=all;}
    }
    double usual=0;
    for(size_t i:chorus){out[i].kind=Found::CHORUS;usual+=out[i].energy/double(chorus.size());}
    for(size_t i=1;i<count;++i)if(out[i].kind==Found::OTHER&&out[i-1].kind==Found::CHORUS&&out[i].energy>usual-.12)out[i].kind=Found::CHORUS; // it goes on
    return out;
}
}
