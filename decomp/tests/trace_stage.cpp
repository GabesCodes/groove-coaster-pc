/**
 * @file
 * Loads charts with the decompiled loader and writes the files it read and every field it made.
 * `test_stage.py` lets the original load the same files in the emulator.
 *
 * `trace_stage <out file> <first> <step> <item> [limit]`
 */
#include "song.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>

/** Hands out cleared memory, as the emulator does. So fields that nobody sets are the same on both sides. */
void* operator new(size_t n){if(void* p=std::calloc(1,n?n:1))return p;throw std::bad_alloc();}
/** The same for arrays. */
void* operator new[](size_t n){return operator new(n);}
/** Gives the memory back. */
void operator delete(void* p)noexcept{std::free(p);}
/** Gives the memory back. */
void operator delete[](void* p)noexcept{std::free(p);}
/** Gives the memory back. */
void operator delete(void* p,size_t)noexcept{std::free(p);}
/** Gives the memory back. */
void operator delete[](void* p,size_t)noexcept{std::free(p);}

namespace {
std::vector<char> out;             ///< What is written for the running chart.
/** Adds `n` bytes. */
void raw(const void* p,size_t n){auto c=static_cast<const char*>(p);out.insert(out.end(),c,c+n);}
/** Adds a whole number, 4 bytes. */
void number(int v){raw(&v,4);}
/** Adds a file with its size in front. */
void bytes(const library::Bytes& b){number(int(b.size()));raw(b.data(),b.size());}
/** Adds the count and then `size` bytes of each entry. Without a list the count is 0. */
template<class T> void list(const T* p,int count,size_t size=sizeof(T)){
    number(p?count:0);
    if(p)for(int i=0;i<count;++i)raw(p+i,size);
}
/** Adds the tables of windows with their times. */
void table(const std::vector<original::TimingTable>& t){
    number(int(t.size()));
    for(auto& x:t){list(x.times,x.count);list(x.keys,x.count);}
}
/** Adds every field of a loaded chart, in the order in which `test_stage.py` reads them. */
void dump(original::StageData& s){
    raw(&s.pathEnd,12);
    list(s.tempoTimes,s.tempoCount);list(s.tempos,s.tempoCount);
    table(s.earlyStarts);table(s.earlies);table(s.lates);table(s.lateEnds);
    raw(&s.routeBeats,28);
    list(s.routeTimes,s.routeCount);list(s.routeKeys,s.routeCount);
    list(s.pathTimes,s.pathCount);list(s.pathKeys,s.pathCount);raw(&s.pathLength,4);
    list(s.cameraTimes,s.cameraCount);list(s.cameraKeys,s.cameraCount);
    list(s.effectTimes,s.effectCount);list(s.effectKeys,s.effectCount);
    list(s.eventTimes,s.eventCount);list(s.eventKeys,s.eventCount);
    list(s.backTimes,s.backCount);list(s.backKeys,s.backCount);
    number(s.modelCount);for(int i=0;i<s.modelCount;++i){number(int(strlen(s.models[i].name)));raw(s.models[i].name,strlen(s.models[i].name));}
    number(s.motionCount);for(int i=0;i<s.motionCount;++i){number(int(strlen(s.motions[i].name)));raw(s.motions[i].name,strlen(s.motions[i].name));}
    number(s.propCount);
    for(int i=0;i<s.propCount;++i){
        auto& p=s.props[i];
        raw(&p.modelIndex,0x4C);                    // +4C to +98
        list(p.showTimes,p.showCount);list(p.shows,p.showCount);
        list(p.moveTimes,p.moveCount);list(p.moves,p.moveCount);
        list(p.scaleTimes,p.scaleCount);list(p.scales,p.scaleCount);
        list(p.turnTimes,p.turnCount);list(p.turns,p.turnCount);
        list(p.colorTimes,p.colorCount);list(p.colors,p.colorCount);
        number(p.parent?int(p.parent-s.props):-1);number(p.unknownD8);
    }
    list(s.cuts.data(),int(s.cuts.size()));
    number(s.hasFlags);number(s.flagRows);number(s.flagColumns);
    number(int(s.flags.size()));for(auto& r:s.flags)list(r.data(),int(r.size()));
    number(s.changed);
    number(int(s.notes.size()));
    for(size_t l=0;l<s.notes.size();++l){
        list(s.noteTimes[l],s.noteCounts[l]);number(s.noteCounts[l]);
        for(int i=0;i<s.noteCounts[l];++i){
            const auto& n=s.notes[l][i];
            raw(&n,0x8C);raw(&n.earlyStart,0x104-0x98);
            list(n.path,n.pathCount);
            for(auto* r:n.ribbon)list(r,n.pathCount*3);
        }
    }
}
}
/**
 * Writes the chosen charts, with camera and path at 33 times each. Prints how many. Returns 1 on an error, 2 if
 * arguments are missing.
 */
int main(int argc,char** argv){
    try{
        static_assert(offsetof(original::Note,arcTurn)==0x100&&sizeof(original::CameraKey)==68&&sizeof(original::EffectKey)==52&&
                      sizeof(original::Prop)==220&&sizeof(original::RouteKey)==24&&sizeof(original::BackKey)==48,"32-bit layout");
        if(argc<5)return 2;
        const size_t first=std::stoul(argv[2]),step=std::stoul(argv[3]);
        const int item=std::stoi(argv[4]),limit=argc>5?std::stoi(argv[5]):1<<30;
        std::ofstream file(argv[1],std::ios::binary);
        size_t at=0;int done=0;
        for(const auto& chart:charts()){
            if(at++%step!=first||done>=limit)continue;
            ++done;
            auto files=chart.files();
            // A plain byte copy of up to 1 MB, so some charts are enough.
            if((at-1)%31)files.clip.clear();
            Song song(files,chart.difficulty,item);
            auto& s=*song.context.stage;
            out.clear();
            number(chart.song);number(chart.difficulty);number(item);
            bytes(files.chart);bytes(files.extension);bytes(files.clip);
            const size_t mark=out.size();number(0);
            dump(s);
            const int size=int(out.size()-mark-4);std::memcpy(out.data()+mark,&size,4);
            // Camera and path: around camera keys, evenly through the song, and past its end.
            const int length=int(std::lround(s.pathEnd*1000));
            std::vector<int> times;
            for(int i=0;i<16;++i){
                const int key=int((i*7919u+unsigned(at)*31u)%unsigned(s.cameraCount));
                times.push_back(std::max(0,s.cameraTimes[key]+i%3-1));
                times.push_back(int(std::int64_t(length)*i/16)+i);
            }
            times.push_back(length+250);
            number(int(times.size())*56);
            for(int t:times){
                const auto p=s.PositionAt(t);const auto v=s.ViewAt(t,true);
                number(t);raw(&p,12);raw(&v.eye,12);raw(&v.target,12);raw(&v.up,12);raw(&v.parallel,4);
            }
            file.write(out.data(),std::streamsize(out.size()));
        }
        std::printf("%d\n",done);
        return file.good()?0:1;
    }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
}
