/**
 * @file
 * Input of an imperfect player for a chart. Used by `trace_judge.cpp`.
 */
#pragma once
#include "song.hpp"
#include <algorithm>
#include <random>
/** One button going down or up. */
struct Event {
    int ms;                        ///< When, in ms.
    unsigned bit;                  ///< Which one: up, down, left, right and button of the left booster, 5 to 9 the same
                                   ///< of the right one.
    bool down;                     ///< True if it goes down.
};
/** What a player has to hit. Each hit of a spin counts as one. */
struct Target {
    int ms,                        ///< When, in ms.
        end;                       ///< When a sustained note ends. Otherwise the same.
    original::MarkKind kind;       ///< Its kind.
    bool second;                   ///< It is in the second lane.
    float angle;                   ///< Direction of a slide, in degrees clockwise from up.
};
/** Everything there is to hit in a chart, by time. */
inline std::vector<Target> targets(original::StageData& stage){
    std::vector<Target> out;
    for(size_t lane=0;lane<stage.notes.size();++lane)for(int i=0;i<stage.noteCounts[lane];++i){
        const auto& n=stage.notes[lane][i];
        if(n.kind==original::MARK_NONE)continue;
        const int count=n.kind==original::MARK_MERRY?n.children:1;
        for(int k=0;k<count;++k){
            const int ms=int(double(n.time)+original::MerryOffset(&n,unsigned(k)));
            out.push_back({ms,original::IsLong(&n,false)?int(std::lround(n.late)):ms,n.kind,lane>0,n.angle.yaw});
        }
    }
    std::stable_sort(out.begin(),out.end(),[](auto& a,auto& b){return a.ms<b.ms;});
    return out;
}
/**
 * Presses for every note of a chart, sorted by time. Some come early or late, on one side only, end too soon or are
 * missing, and some belong to no note. The same seed gives the same play.
 */
inline std::vector<Event> imperfectPlay(const std::vector<Target>& notes,unsigned seed){
    std::mt19937 random(seed);
    auto pick=[&](int a,int b){return std::uniform_int_distribution<int>(a,b)(random);};
    std::vector<Event> out;
    auto hold=[&](unsigned bit,int from,int to){out.push_back({from,bit,true});out.push_back({std::max(from+1,to),bit,false});};
    // The buttons for each eighth of the circle, clockwise from up. 9 is for none.
    static constexpr unsigned sticks[8][2]={{0,9},{0,3},{3,9},{3,1},{1,9},{1,2},{2,9},{0,2}};
    const int spread=pick(8,60);
    for(const auto& n:notes){
        const int luck=pick(0,99);
        if(luck<4)continue;                          // missed
        const int error=luck<12?pick(-420,300):int(std::normal_distribution<float>(0,float(spread))(random));
        const int at=n.ms+error;
        const unsigned hand=pick(0,1);
        const int end=n.end+(luck<30?-pick(0,std::max(1,(n.end-n.ms)*2/3)):pick(-30,120));
        auto flick=[&](unsigned side,int from,int to){
            float angle=n.angle;
            if(luck<20)angle+=float(pick(-70,70));
            if(angle<0)angle+=360;
            for(unsigned b:sticks[unsigned(std::floor((std::fmod(angle,360.f)+382.5f)/45.f))%8])
                if(b!=9)hold(side*5+b,from+pick(0,luck<25?90:12),to);
        };
        using namespace original;
        switch(n.kind){
        case MARK_CRITICAL:hold(4,at,at+60);if(luck>8)hold(9,at+pick(-25,luck<20?95:25),at+70);break;
        case MARK_DUAL_HOLD:hold(4,at,end);if(luck>8)hold(9,at+pick(-25,luck<20?95:25),end+pick(-90,40));break;
        case MARK_HOLD:hold(hand*5+4,at,end);break;
        case MARK_BEAT:for(int t=at;t<end;t+=pick(70,luck<30?260:190))hold((pick(0,3)?hand:1-hand)*5+4,t,t+35);break;
        case MARK_SCRATCH:for(int t=at,k=0;t<end;t+=pick(60,luck<30?300:220),++k)
            hold(hand*5+(pick(0,5)?unsigned(k&1)+2:unsigned(pick(0,3))),t,t+pick(20,90));break;
        case MARK_SLIDE:flick(n.second?1:luck<50?0:hand,at,at+pick(40,110));break;
        case MARK_SLIDE_HOLD:flick(hand,at,end);break;
        default:hold(hand*5+4,at,at+pick(20,90));
        }
        if(luck>96)hold(pick(0,1)*5+4,at+pick(100,600),at+700);   // stray tap
    }
    std::stable_sort(out.begin(),out.end(),[](auto& a,auto& b){return a.ms<b.ms;});
    return out;
}
