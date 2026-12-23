/**
 * @file
 * Plays charts with imperfect input through the decompiled judge and writes notes, input and state of every frame.
 * `test_whole.py` lets the original do the same in the emulator.
 *
 * `trace_judge <out folder> <seed> <first> <step> <count> [item]`
 */
#include "players.hpp"
#include "judge_state.hpp"
#include <cstdio>
#include <fstream>
#include <stdexcept>
using trace::put;
/** Writes a `.trace` file for each chart. Returns 1 on an error, 2 if arguments are missing. */
int main(int argc,char** argv){
    try{
        if(argc<6)return 2;
        static_assert(offsetof(original::Note,arcTurn)==0x100);
        const auto all=charts();
        const unsigned seed=std::stoul(argv[2]);
        size_t at=std::stoul(argv[3]);const size_t step=std::stoul(argv[4]);
        const int count=std::stoi(argv[5]),item=argc>6?std::stoi(argv[6]):0;
        for(int c=0;c<count&&at<all.size();++c,at+=step){
            const auto& chart=all[at];
            Song song(chart.files(),chart.difficulty,item);
            song.begin();
            auto& stage=*song.context.stage;auto& judge=*song.context.judge;auto& score=*song.context.score;
            const auto notes=targets(stage);
            const auto events=imperfectPlay(notes,seed+unsigned(at));
            std::vector<char> out;
            put(out,int(0x31474A47));put(out,chart.song);put(out,chart.difficulty);put(out,item);put(out,int(stage.changed));
            put(out,stage.tempoCount);for(int i=0;i<stage.tempoCount;++i){put(out,stage.tempoTimes[i]);put(out,stage.tempos[i]);}
            trace::notes(out,judge);
            int last=0;for(auto& n:notes)last=std::max(last,n.end);
            const int frames=int((last+900)/(1000.f/60.f));
            put(out,frames);
            std::array<int,10> depth{};unsigned level=0;size_t next=0;
            trace::state(out,judge,score);
            for(int f=0;f<frames;++f){
                const int now=int(float(f)*(1000.f/60.f));
                while(next<events.size()&&events[next].ms<=now){
                    auto& e=events[next++];depth[e.bit]+=e.down?1:-1;
                    if(depth[e.bit]>0)level|=1u<<e.bit;else level&=~(1u<<e.bit);
                }
                song.step(now,f,level);
                put(out,int(level));trace::state(out,judge,score);
            }
            trace::marks(out,judge);
            const auto name=std::string(argv[1])+"/"+std::to_string(chart.song)+"-"+std::to_string(chart.difficulty)+"-"+std::to_string(item)+".trace";
            std::ofstream(name,std::ios::binary).write(out.data(),std::streamsize(out.size()));
        }
        return 0;
    }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
}
