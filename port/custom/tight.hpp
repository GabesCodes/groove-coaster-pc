/**
 * @file
 * The small sound format of custom songs, `music.gcm`: 44,100 samples a second with two channels, 4.3 bits for each sample, less than a third of a WAV. The next
 * sample is guessed from the four before it, and only what the guess has missed is kept, in one of 16 steps. 15 samples share a scale. The idea is that of "Quite OK
 * Audio", with one more bit for each sample. It is calculated with whole numbers only, so it sounds and lasts exactly the same on every computer, without any codec
 * of Windows.
 *
 * The file: `GCM1`, samples of a channel (4 bytes), then frames. All numbers have the higher byte first. A frame has for each channel the four samples before it and
 * their weights (2 bytes each), then up to 256 slices of 8 bytes for each channel, left and right in turn: 4 bits for the scale, 15 times 4 bits for the steps.
 */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <vector>
namespace custom::tight {
constexpr int kSlice=15,               ///< Samples of a channel in a slice.
    kFrame=256*kSlice;                 ///< Samples of a channel in a frame.
/** Size of a step for each of the 16 scales. */
constexpr int kScales[16]={1,4,9,17,29,46,70,102,145,203,280,383,522,711,980,1400};
/** The steps of a scale, in tenths. */
constexpr int kTenths[8]={5,15,26,38,53,72,98,138};
/** What the 16 codes of each scale mean: twice the step, one more for a minus. */
struct Steps {
    int of[16][16]{};                  ///< By scale and code.
    /** Fills the table. */
    constexpr Steps(){for(int s=0;s<16;++s)for(int c=0;c<8;++c){const int v=std::max((kScales[s]*kTenths[c]+5)/10,c);of[s][c*2]=v;of[s][c*2+1]=-v;}}
};
inline constexpr Steps kSteps;
/** Guesses the next sample from the four before it, and learns from its mistakes. */
struct Guess {
    int before[4]{},                   ///< The last samples.
        weight[4]{0,0,-(1<<13),1<<14}; ///< What they count.
    /** The next sample. Calculated without signs, so that a damaged file can do no harm. */
    int next()const{unsigned v=0;for(int i=0;i<4;++i)v+=unsigned(weight[i])*unsigned(before[i]);return int(v)>>13;}
    /** Goes on by a sample that was `off` away. */
    void learn(int sample,int off){
        const int d=off>>4;
        for(int i=0;i<4;++i)weight[i]=std::clamp(weight[i]+(before[i]<0?-d:d),-32768,32767);
        for(int i=0;i<3;++i)before[i]=before[i+1];
        before[3]=sample;
    }
};
/** Packs music with two channels. */
inline std::string pack(const std::vector<short>& in){
    std::string out="GCM1";
    const auto put=[&](std::uint64_t v,int n){while(n--)out+=char(v>>(8*n)&255);};
    const size_t all=in.size()/2;
    out.reserve(in.size()*6/10+1000);
    put(all,4);
    Guess guess[2];
    int last[2]{};
    for(size_t from=0;from<all;from+=kFrame){
        const int n=int(std::min<size_t>(kFrame,all-from));
        for(auto& g:guess){for(int v:g.before)put(std::uint16_t(v),2);for(int v:g.weight)put(std::uint16_t(v),2);}
        for(int at=0;at<n;at+=kSlice)for(int c=0;c<2;++c){
            const int count=std::min(kSlice,n-at);
            std::uint64_t best=~0ull,code=0;
            Guess kept=guess[c];
            int scale=last[c];
            for(int k=0;k<16;++k){                                     // all scales, those near the last one first
                const int s=(last[c]+(k&1?(k+1)/2:16-k/2))&15;
                Guess g=guess[c];
                std::uint64_t sum=0,bits=std::uint64_t(s);
                for(int i=0;i<count;++i){
                    const int want=in[(from+size_t(at+i))*2+size_t(c)],there=g.next(),off=want-there,size=std::abs(off);
                    int q=0;
                    while(q<7&&size*2>kSteps.of[s][q*2]+kSteps.of[s][q*2+2])++q;
                    q=q*2+(off<0);
                    const int got=std::clamp(there+kSteps.of[s][q],-32768,32767);
                    const long long miss=want-got;
                    if((sum+=std::uint64_t(miss*miss))>=best)break;
                    g.learn(got,kSteps.of[s][q]);
                    bits=bits<<4|unsigned(q);
                }
                if(sum<best){best=sum;code=bits<<(4*(kSlice-count));kept=g;scale=s;}
            }
            guess[c]=kept;last[c]=scale;
            put(code,8);
        }
    }
    return out;
}
/** How many samples of a channel a file has. 0 when it is damaged. `most` is the most that there may be. */
inline size_t length(std::span<const unsigned char> d,size_t most){
    if(d.size()<8||d[0]!='G'||d[1]!='C'||d[2]!='M'||d[3]!='1')return 0;
    const size_t all=size_t(d[4])<<24|size_t(d[5])<<16|size_t(d[6])<<8|d[7];
    return all&&all<=most&&d.size()==8+(all+kFrame-1)/kFrame*32+(all/kFrame*256+(all%kFrame+kSlice-1)/kSlice)*16?all:0;
}
/** Unpacks it. Empty when it is damaged. `most` is the most samples of a channel. */
inline std::vector<short> unpack(std::span<const unsigned char> d,size_t most){
    size_t at=4;
    const auto take=[&](int n){std::uint64_t v=0;while(n--)v=v<<8|d[at++];return v;};
    const size_t all=length(d,most);
    if(!all)return {};
    at=8;
    std::vector<short> out(all*2);
    for(size_t from=0;from<all;from+=kFrame){
        const int n=int(std::min<size_t>(kFrame,all-from));
        Guess guess[2];
        for(auto& g:guess){for(int& v:g.before)v=std::int16_t(take(2));for(int& v:g.weight)v=std::int16_t(take(2));}
        for(int s=0;s<n;s+=kSlice)for(int c=0;c<2;++c){
            auto code=take(8);
            const auto& steps=kSteps.of[code>>60];
            code<<=4;
            for(int i=s;i<std::min(n,s+kSlice);++i,code<<=4){
                const int step=steps[code>>60],got=std::clamp(guess[c].next()+step,-32768,32767);
                out[(from+size_t(i))*2+size_t(c)]=short(got);
                guess[c].learn(got,step);
            }
        }
    }
    return out;
}
}
