/**
 * @file
 * Notes that the editor proposes: out of the music, or out of a harder difficulty. They are a beginning, made to be changed by hand.
 */
#pragma once
#include "music.hpp"
#include "song.hpp"
#include <random>
#include <set>
namespace editor {
/** What a difficulty is like, by the charts of the game. */
struct Taste {
    double rate,                       ///< Notes a second in the strongest parts.
        gap;                           ///< Seconds between two notes at least.
    int run,                           ///< Most sixteenths in a row.
        grid;                          ///< Smallest step in sixteenths.
    double slides,                     ///< Share of slides.
        holds;                         ///< How often a pause becomes a long note.
};
inline constexpr Taste kTastes[4]={{2.1,.33,0,4,.0,.2},{4.0,.17,0,2,.13,.2},{5.6,.088,3,1,.22,.2},{8.4,.064,7,1,.28,.16}};
/** How much a sixteenth of the bar counts. */
inline double weight(int slot){static constexpr double w[16]={1,.05,.36,.1,.7,.05,.36,.12,.86,.05,.36,.1,.7,.05,.4,.14};return w[slot&15];}
/** The energy of the music at a bar, from the sections that were found, 0 to 1. */
inline double energyAt(const std::vector<Found>& parts,int bar){double e=.5;for(auto& p:parts)if(p.bar<=bar)e=p.energy;return e;}
/** Takes away what begins while something else is held, and what is at the same place. */
inline void tidy(const Song& s,std::vector<Note>& n,double gap){
    sortNotes(n);
    std::vector<Note> out;
    double free=-1;
    int last=-1000;
    for(auto x:n){
        const double t=s.seconds(x.at);
        if(x.at==last||t<free-1e-6){continue;}
        if(x.kind=='a'){out.push_back(x);last=x.at;continue;}
        out.push_back(x);last=x.at;
        free=s.seconds(x.at+x.len)+(x.len?std::max(gap,.1):gap*.95);
    }
    // an ad-lib needs its moment for itself
    std::vector<Note> kept;
    for(size_t i=0;i<out.size();++i){
        if(out[i].kind=='a'&&((i&&out[i-1].at+out[i-1].len+12>out[i].at)||(i+1<out.size()&&out[i+1].at-12<out[i].at)))continue;
        kept.push_back(out[i]);
    }
    n=std::move(kept);
}
/**
 * Proposes the notes of a difficulty.
 * @param s      The song.
 * @param slots  What is heard on each sixteenth of it.
 * @param parts  How strong its parts are.
 * @param d      The difficulty.
 * @param seed   Another number is another proposal.
 */
inline std::vector<Note> draft(const Song& s,const std::vector<Slot>& slots,const std::vector<Found>& parts,int d,unsigned seed=1){
    const Taste& t=kTastes[d];
    std::mt19937 dice(seed*31u+unsigned(d));
    const auto chance=[&]{return double(dice()&0xffffff)/0x1000000;};
    const double each=60/s.tempo/4;
    const double ready=std::ceil(kTitle/s.bar())*s.bar()-.001;         // the first bar line after the title
    const int bars=s.bars(),gap=std::max(1,int(std::ceil(t.gap/each-.05)));
    std::vector<char> on(size_t(bars)*16,0);
    const auto slot=[&](int i){return i>=0&&i<int(slots.size())?slots[size_t(i)]:Slot{};};
    std::set<int> starts;
    for(auto& p:parts)starts.insert(p.bar);
    for(int b=0;b<bars;++b){
        const double energy=energyAt(parts,b),want=t.rate*(.5+.5*energy)*16*each*(.92+.16*chance());
        std::vector<std::pair<double,int>> all;
        for(int i=0;i<16;i+=t.grid){
            const int n=b*16+i;
            const double at=n*each;
            const auto h=slot(n);
            if(at<ready||at>s.end-1||h.loud<.06f)continue;
            double v=weight(i)*.75+double(h.hit)*.75+double(h.low)*.2+double(h.high)*.2;
            if(b>=4&&on[size_t(n-64)])v+=.16;                           // what came four bars ago comes again
            if(b>=2&&on[size_t(n-32)])v+=.1;
            if(d==0&&i%8)v-=.25;
            if(d==1&&i%4)v-=.12;
            if(h.hit<.12f&&i%4)v-=.5;                                   // nothing is heard there
            all.push_back({v+.05*chance(),n});
        }
        std::sort(all.rbegin(),all.rend());
        int have=0;
        for(auto& [v,n]:all){
            if(have>=int(want+.5)||v<.45)break;
            bool good=true;
            for(int k=1;k<gap&&good;++k)good=!(n-k>=0&&on[size_t(n-k)])&&!(n+k<int(on.size())&&on[size_t(n+k)]);
            if(good&&t.run){                                            // not too many in a row
                int run=1;
                for(int k=n-1;k>=0&&on[size_t(k)];--k)++run;
                for(int k=n+1;k<int(on.size())&&on[size_t(k)];++k)++run;
                good=run<=t.run;
            }
            if(good){on[size_t(n)]=1;++have;}
        }
    }
    std::vector<int> at;
    for(size_t i=0;i<on.size();++i)if(on[i])at.push_back(int(i));
    std::vector<Note> out;
    int lastSlide=-100,turn=0,busy=-1;
    for(size_t i=0;i<at.size();++i){
        const int n=at[i],b=n/16;
        if(n<=busy)continue;
        const int next=i+1<at.size()?at[i+1]:n+16,room=next-n;
        const double energy=energyAt(parts,b);
        const auto h=slot(n);
        Note x{n*12};
        const bool begins=n%16==0&&starts.contains(b)&&b;
        int end=bars;
        for(int q:starts)if(q>b){end=q;break;}
        const bool closing=b==end-1&&n%16==8&&d>=1&&energy>.3;          // the last half bar before something new
        if(closing){
            static constexpr char kinds[]={'W','C','B','H'};
            x.kind=kinds[(b/4+int(seed))%(d==1?4:3)];
            if(x.kind=='B'&&d<2)x.kind='H';
            x.len=5*12;busy=n+6;
        }else if(begins)x.kind=d>=2&&chance()<.5?'D':'x';
        else{
            float sounds=1;
            for(int k=2;k<std::min(room,8);++k)sounds=std::min(sounds,slot(n+k).loud);
            const bool sustained=room>=4&&sounds>.3f*std::max(.3f,h.loud);
            if(n%2==0&&sustained&&chance()<t.holds*(room>=6?1.5:1)){
                const int len=std::max(2,std::min(room-2,d==0?8:12));
                x.len=len*12;
                x.kind=d>=2&&energy>.6&&chance()<.35?'V':'H';
                x.dir=turn++%2?4:0;
                if(d>=2&&chance()<.3)x.dir=turn%2?2:6;
                busy=n+len;
            }else if(n%16==0&&h.low>.5f&&(d==3||b%2==0)&&d)x.kind='x';
            else if(d==0&&n%64==0)x.kind='x';
            else if(n%2==0&&(n-lastSlide)*each>.24&&room*each>.15&&chance()<t.slides*(n%4==0?1.25:.9)*(h.high>.5f?1.5:1)){
                x.kind='S';x.dir=turn++%2?4:0;
                if(d>=2&&energy>.5&&chance()<.22)x.dir=turn%2?2:6;
                if(d==3&&chance()<.12)x.dir=(x.dir+1)&7;
                lastSlide=n;
            }
        }
        out.push_back(x);
        // a secret one in a pause, where the music goes on
        if(!x.len&&room>=6&&d&&b%2==0&&slot(n+room/2).hit>.15f&&chance()<.5)out.push_back({(n+room/2)*12,0,'a'});
    }
    tidy(s,out,t.gap*.9);
    return out;
}
/**
 * Makes a difficulty out of a harder one: the same song in fewer and simpler notes. How many notes there are, how often a bar begins with one and how many are held
 * is measured against the easier charts of 40 songs of the arcade.
 */
inline std::vector<Note> easier(const Song& s,const std::vector<Slot>& slots,const std::vector<Found>& parts,const std::vector<Note>& from,int d){
    const Taste& t=kTastes[d];
    const int step=d==0?(s.seconds(kBeat/2)>=t.gap?kBeat/2:kBeat):d==1?kBeat/2:0,
        pause=std::max(12,int(std::ceil(s.place(std::max(t.gap,.1))/12-1e-6))*12); // a hand needs this after a long note
    std::set<int> starts;                                              // where something new begins
    for(auto& x:s.sections)starts.insert(x.bar*kBar);
    for(auto& x:parts)starts.insert(x.bar*kBar);
    const auto value=[&](const Note& n){
        const size_t i=size_t(n.at/12);
        return weight(n.at/12%16)+(i<slots.size()?double(slots[i].hit):0)+(n.len?.6:0)+(n.kind!='o'?.2:0)+(n.at%kBar?0:.4)+(starts.contains(n.at)?2:0);
    };
    const auto onStep=[&](int at){return (at+step/2)/step*step;};
    std::vector<Note> out,spare;                                       // spare ones lie beside the grid: they may fill a bar that would be empty
    std::map<int,int> before;                                          // notes of each bar of the harder one
    int slides=0;
    for(size_t i=0;i<from.size();++i){
        auto x=from[i];
        if(x.kind!='a')++before[x.at/kBar];
        bool loose=false;
        if(step&&x.at%step&&!(d==1&&x.at%24&&x.at%16==0)){             // triplets stay in NORMAL
            if(x.kind=='a')continue;
            loose=!isLong(x.kind);
            x.at=onStep(x.at);
        }
        x.fly=x.fly&&d>1;
        if(x.kind=='D'&&d<2)x.kind='x';
        if(x.kind=='S'&&(d==0||(d==1&&++slides%5<2)))x.kind='o';
        if(d==1&&x.kind=='S'&&x.dir%4)x.dir=x.dir<=2||x.dir==7?0:4;
        if(x.kind=='x'&&d==0&&x.at%kBar)x.kind='o';
        if(isLong(x.kind)){
            if(d==0)x.kind='H';
            if(d==1&&(x.kind=='V'||x.kind=='B'))x.kind='H';
            if(step){
                const int end=from[i].at+from[i].len;
                x.len=std::max(step,(x.len+step/2)/step*step);
                // it has to be over before what follows it, most of all before a new bar
                for(size_t k=i+1;k<from.size();++k)if(from[k].kind!='a'&&from[k].at>end){const int next=onStep(from[k].at);if(next-x.at<kHeld)x.len=std::min(x.len,next-pause-x.at);break;}
                x.len=x.len/12*12;
                if(s.seconds(x.len)<.2||x.len<12){x.len=0;x.kind='o';}
            }
        }
        if(loose){x.kind='o';x.dir=0;spare.push_back(x);}else out.push_back(x);
    }
    {                                                                  // of two at the same place the better one
        std::map<int,Note> best;
        for(auto& x:out)if(const auto it=best.find(x.at);it==best.end()||(x.kind!='a'&&(it->second.kind=='a'||value(x)>value(it->second))))best[x.at]=x;
        out.clear();
        for(auto& [at,x]:best)out.push_back(x);
    }
    // the weakest go first until a bar is as full as it should be
    const auto most=[&](int b){return std::min(t.rate*(.5+.5*energyAt(parts,b))*s.bar()*(d==0?1.05:1.12),std::max(3.,before[b]*.87));};
    std::map<int,std::vector<size_t>> bars;
    for(size_t i=0;i<out.size();++i)if(out[i].kind!='a')bars[out[i].at/kBar].push_back(i);
    std::set<size_t> gone;
    for(auto& [b,all]:bars){
        std::sort(all.begin(),all.end(),[&](size_t x,size_t y){return value(out[x])<value(out[y]);});
        for(size_t i=0;double(all.size()-i)>most(b)+.5&&i<all.size();++i)gone.insert(all[i]);
    }
    std::vector<Note> kept;
    for(size_t i=0;i<out.size();++i)if(!gone.contains(i))kept.push_back(out[i]);
    tidy(s,kept,t.gap);
    if(!step)return kept;
    // and bars that have too little get some of those beside the grid
    const auto room=[&](int at){                                       // nothing is there, and nothing is held
        for(auto& x:kept)if(x.kind!='a'&&x.at<at+pause&&x.at+x.len+(x.len?pause:std::min(pause,step))>at&&!(x.at>=at+step))return false;
        return s.seconds(at)>1.4&&s.seconds(at)<s.end-.5;
    };
    for(auto& [b,had]:before){
        int have=int(std::count_if(kept.begin(),kept.end(),[&,b=b](auto& x){return x.kind!='a'&&x.at/kBar==b;}));
        const double want=std::min(most(b)*.95,double(had)*(d?.8:.7));
        std::vector<Note> more;
        for(auto& x:spare)if(x.at/kBar==b)more.push_back(x);
        std::stable_sort(more.begin(),more.end(),[&](auto& x,auto& y){return value(x)>value(y);});
        for(auto& x:more)if(double(have)+.5<want&&room(x.at)){std::erase_if(kept,[&](auto& q){return q.kind=='a'&&std::abs(q.at-x.at)<24;});kept.push_back(x);++have;}
    }
    sortNotes(kept);
    double holds=0;
    if(d==0)for(size_t i=0;i+1<kept.size();++i){                       // where there is time, some are held: one of five at most
        auto& x=kept[i];
        holds+=x.len>0;
        if(holds>=.21*double(i+2))continue;
        const int gap=kept[i+1].at-x.at;
        if(x.kind=='o'&&gap>=2*kBeat&&gap<=2*kBar&&x.at/(2*kBeat)%2&&size_t(x.at/12+4)<slots.size()&&slots[size_t(x.at/12+4)].loud>.3f){const int len=std::min({gap-pause,2*kBeat,kBar-x.at%kBar-kBeat/2});if(len>=kBeat/2&&s.seconds(len)>.25){x.kind='H';x.len=len;++holds;}}
    }
    if(d==0)for(auto& x:kept)if(x.kind=='o'&&x.at%kBar==0){int part=0;for(int q:starts)if(q<=x.at)part=q;if((x.at-part)%(4*kBar)==0)x.kind='x';} // the big ones, every four bars of a part
    tidy(s,kept,t.gap);
    return kept;
}
}
