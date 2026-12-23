/**
 * @file
 * What `test_whole.py` compares: one frame of judge and score, and the result of every note at the end.
 * `trace_judge.cpp` uses it for judge and score alone, `port/flow/replay.cpp` in the arcade program.
 */
#pragma once
#include <vector>
namespace trace {
/** Adds the bytes of a value. */
template<class T> void put(std::vector<char>& out,const T& v){
    const char* p=reinterpret_cast<const char*>(&v);out.insert(out.end(),p,p+sizeof(T));
}
/**
 * Adds the notes of every lane in the original's size, 0x11C bytes each. The vector at the end is cleared, because it
 * has another size here.
 */
template<class Judge> void notes(std::vector<char>& out,const Judge& judge){
    put(out,int(judge.lanes.size()));
    for(auto& lane:judge.lanes){put(out,int(lane.size()));for(auto& n:lane){
        // The vector at the end has another size in this library.
        const auto* p=reinterpret_cast<const char*>(&n);out.insert(out.end(),p,p+0x104);out.insert(out.end(),0x18,0);}}
}
constexpr int stateSize=66*4;      ///< Bytes that state() adds.
/**
 * Adds one frame: score, chain, gauge, counts, last grades, shields, taps, and for both lanes the present note and
 * the last hit.
 */
template<class Judge,class Score> void state(std::vector<char>& out,const Judge& judge,const Score& score){
    for(float v:{score.perfectScore,score.base,score.chainBonus,score.shownGauge,score.gauge,score.units,score.gaugeScale,score.point,score.possible})put(out,v);
    for(int v:{int(score.maxChain),int(score.chain),int(score.lastChain),int(score.brokenChain),int(score.brokenAt),int(score.best),int(score.noMiss),
               int(score.allGreat),int(score.allAdlib),int(score.finishedAt),int(score.adlibTotal),int(score.adlibSeen),int(score.adlibHit),int(score.bonusAt),
               int(score.counts[0]),int(score.counts[1]),int(score.counts[2]),int(score.counts[3]),int(score.lastResult[0]),int(score.lastResult[1]),
               int(score.lastTime[0]),int(score.lastTime[1]),int(score.lastLevel[0]),int(score.lastLevel[1]),int(score.lastDiff[0]),int(score.lastDiff[1]),
               int(judge.feedback),int(judge.feedbackTime),int(judge.freeTap),int(judge.shields),int(judge.breaks),
               int(judge.sideHits[0]),int(judge.sideHits[1]),int(judge.sideFreeTaps[0]),int(judge.sideFreeTaps[1])})put(out,v);
    for(int i=0;i<2;++i){
        const bool real=i<int(judge.lanes.size());
        for(int v:{real?int(judge.current[i]):0,real?int(judge.laneKind[i]):0,real?int(judge.laneSides[i]):0,real?int(judge.laneIndex[i]):0,
                   real?int(judge.laneChild[i]):0,real?int(judge.muted[i]):0,real?int(judge.hits[i]):0})put(out,v);
    }
    for(int v:{int(judge.hitFlag30),int(judge.hitAdlib),int(judge.freeTapSide[0]),int(judge.freeTapSide[1])})put(out,v);
    for(int i=0;i<2;++i){
        const bool real=i<int(judge.lanes.size());
        put(out,real?int(judge.hitIndex[i]):0);put(out,real?int(judge.hitChild[i]):0);
    }
}
/** Adds for each note and child its grade, time and shields, and the two boosters' parts. */
template<class Judge> void marks(std::vector<char>& out,const Judge& judge){
    for(size_t i=0;i<judge.lanes.size();++i)for(auto* list:judge.states[i])for(auto* m:*list){
        put(out,int(m->finish));put(out,int(m->grade));put(out,int(m->saved));put(out,int(m->spent));put(out,int(m->firstHit));
        for(size_t s=0;s<2;++s){           // each booster's own part
            const bool real=s<m->sides.size();
            for(int v:{real?m->sides[s].finish:0,real?m->sides[s].grade:0,real?m->sides[s].start:0,real?m->sides[s].last:0})put(out,v);
        }
    }
}
}
