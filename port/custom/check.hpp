/**
 * @file
 * Looks through a chart that somebody else has made, before the game reads it.
 *
 * The original trusts its charts: it reads behind their end, divides by what it finds there, and writes as many points of the path as a note is long
 * into a place of fixed size. So everything that can end or damage the program is refused here, with a reason for the player. The form is that of
 * StageData::Load() in `decomp/src/stage.cpp`. The limits are wider than what the charts of the game contain.
 */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <span>
#include <string>
#include <vector>
namespace custom {
/** Contents of a file, owned by somebody else. */
using Bytes=std::span<const unsigned char>;
/** Thrown with a sentence for the player when a song cannot be used. */
struct Refused {
    std::string why;                   ///< What is wrong, in English, without a period.
};
/** Stops with a reason. */
[[noreturn]] inline void refuse(const std::string& why){throw Refused{why};}
constexpr double kLongest=420,         ///< Seconds that a song may last.
    kFar=1e6;                          ///< Largest number for places and sizes.
constexpr int kPoints=1536,            ///< Places that the original has for the points of a sustained note, in StageData::CollectPath().
    kModels=128,                       ///< Models that a chart may name. The PC edition has room for 512.
    kProps=8000,                       ///< Placed objects.
    kKeys=400000,                      ///< Keys of all objects together.
    kSteps=30000000;                   ///< Steps that all sustained notes together may take along the route. A usual song needs some thousands.
/** A note, as far as the hit sound needs it. */
struct Hit {
    double from,                       ///< When it is hit, in ms.
        to;                            ///< When it ends. The same for a short one.
};
/** What was found out about a chart. */
struct Chart {
    double duration=0;                 ///< Seconds from the beginning to the end.
    int notes=0;                       ///< Notes of both lanes, without AD-LIBs.
    std::vector<Hit> hits;             ///< They, in order of time.
    unsigned sum=0;                    ///< A sum over tempo, windows and notes: what the judge looks at. Scenery and camera do not change it.
};
/** Goes through the bytes of a chart. Numbers have their highest byte first. */
class Reader {
    Bytes d;                           ///< The file.
    size_t at;                         ///< The next byte.
    size_t end;                        ///< Where this part ends.
public:
    /** Begins at a place. */
    Reader(Bytes data,size_t from,size_t to):d(data),at(from),end(to){if(to>d.size()||from>to)refuse("the chart is cut short or damaged");}
    /** The place of the next byte. */
    size_t place()const{return at;}
    /** Whether everything was read. */
    bool over()const{return at==end;}
    /** Passes over bytes and returns where they begin. */
    size_t skip(size_t n){if(n>end-at)refuse("the chart is cut short or damaged");const auto was=at;at+=n;return was;}
    /** A byte. */
    int byte(){return d[skip(1)];}
    /** Two bytes with sign. */
    int half(){const auto p=skip(2);return std::int16_t(d[p]<<8|d[p+1]);}
    /** Four bytes with sign. */
    int word(){const auto p=skip(4);return int(unsigned(d[p])<<24|unsigned(d[p+1])<<16|unsigned(d[p+2])<<8|d[p+3]);}
    /** Four bytes as a fraction. */
    float real(){const int n=word();float f;static_assert(sizeof f==sizeof n);std::memcpy(&f,&n,4);return f;}
    /** A number that has to lie between two others, both included. */
    int whole(int n,int least,int most,const char* what){if(n<least||n>most)refuse(std::string("the chart has an impossible number: ")+what);return n;}
    /** A fraction between two numbers, both included. Never one that is none. */
    float part(double least,double most,const char* what){const float f=real();if(!(f>=least&&f<=most))refuse(std::string("the chart has an impossible number: ")+what);return f;}
    /** Several places or sizes. */
    void places(int n,const char* what){for(;n--;)part(-kFar,kFar,what);}
    /** How many things follow, each of at least so many bytes. */
    int count(int n,int most,size_t each,const char* what){whole(n,0,most,what);if(size_t(n)>(end-at)/std::max<size_t>(1,each))refuse("the chart is cut short or damaged");return n;}
};
/** Adds bytes to a sum (FNV-1a). */
inline void addSum(unsigned& sum,Bytes b){for(const auto c:b){sum^=c;sum*=16777619u;}}
/** Sees to it that times do not go backwards. */
struct Order {
    const char* what;                  ///< What the times belong to.
    long long last=-1000000000;        ///< The time before.
    /** Takes the next time. */
    int operator()(int t){if(t<last||t>int(kLongest)*1000*10)refuse(std::string("the chart has times in a wrong order: ")+what);last=t;return t;}
};
/** Which of some times is in force, as StageData::KeyIndex() finds it. Of two that are the same it may be either one, so this has to be the same search. */
inline int keyAt(int time,const std::vector<int>& times){
    int low=0,high=int(times.size());
    const int count=high;
    while(high>low){
        const int middle=(low+high)/2;
        if(middle<=0)return 0;
        if(middle>=count-1)return times[size_t(middle)]<=time?middle:middle-1;
        const int here=times[size_t(middle)],next=times[size_t(middle)+1];
        if(here<=time&&time<next)return middle;
        if(here>time)high=middle;
        else if(here<time)low=middle;
        else if(here==next)return middle;
    }
    return 0;
}
/** The route of the track, and how many points the game puts on a part of it. */
struct Route {
    std::vector<int> times;            ///< When each corner is reached, in ms.
    std::vector<std::array<float,3>> corners; ///< Where they are.
    long long steps=0;                 ///< What points() has gone through so far.
    /** Goes along the route as StageData::CollectPath() does it, with the same kind of numbers. Stops when there are more points than the game has room for. */
    int points(float start,float end,float spacing){
        int found=0;
        float rest=0;
        const int n=int(times.size());
        for(int i=keyAt(int(std::max(0.f,start)),times);i<n-1&&float(times[size_t(i)])<end;++i){
            const float from=float(times[size_t(i)]),to=float(times[size_t(i)+1]);
            const auto &a=corners[size_t(i)],&b=corners[size_t(i)+1];
            auto first=a,last=b;
            if(from<start)for(size_t k=0;k<3;++k)first[k]=(b[k]-a[k])*((start-from)/(to-from))+a[k];
            if(to>end)for(size_t k=0;k<3;++k)last[k]=(b[k]-a[k])*((end-from)/(to-from))+a[k];
            float sum=0;
            for(size_t k=0;k<3;++k)sum+=(last[k]-first[k])*(last[k]-first[k]);
            const float length=std::sqrt(sum);
            if(++steps>kSteps)refuse("the chart has too many long notes over too many corners of the route");
            if(rest>=length){rest-=length;continue;}
            for(float at=rest;at<length;at+=spacing){
                if(++found>kPoints)return found;
                ++steps;
                rest=spacing-(length-at);
            }
        }
        return found;
    }
};
/**
 * Looks through a chart.
 * @param d      The file `.dat`.
 * @param more   Its companion `_ext.dat`, or nothing.
 * @param model  Says whether the game has a model of this name.
 * @return What the loader has to know. Throws Refused when something is wrong.
 */
inline Chart check(Bytes d,Bytes more,const std::function<bool(const std::string&)>& model){
    Chart out;
    out.sum=2166136261u;
    if(d.size()<200||d.size()>(16u<<20))refuse(d.empty()?"a chart is empty":"a chart has an impossible size");
    // ---- where the sections are: one behind the other, without a gap
    Reader head(d,0,48);
    size_t o[11];
    for(auto& v:o)v=size_t(unsigned(head.word()));
    if((o[0]!=44&&o[0]!=52)||(o[0]==52&&o[10]!=48))refuse("this is no chart of Groove Coaster");
    for(int i=1;i<10;++i)if(o[i]<o[i-1]||o[i]>d.size())refuse("the chart is cut short or damaged");
    int version=0;
    size_t later=o[10];                                                // where the tables of later versions are
    if(o[0]==52){Reader v(d,44,52);later=size_t(unsigned(v.word()));version=v.word();if(version<10000||version>10705)refuse("the chart is of a version that the game does not know");}
    const auto section=[&](int i){return Reader(d,o[i],i<9?o[i+1]:d.size());};
    const auto done=[](const Reader& r){if(!r.over())refuse("the chart is cut short or damaged");};
    // ---- lengths, tempo, windows
    auto r=section(0);
    const double pathEnd=r.part(0,kLongest,"end of the route");out.duration=r.part(5,kLongest,"length");r.part(1,kLongest,"end of the play");
    std::vector<int> tempoTimes;
    std::vector<float> beats_;                                         // length of a beat in ms, for each tempo
    const auto from=r.place();
    Order times{"tempo"};
    for(int n=r.whole(r.half(),1,2000,"tempos");n--;){tempoTimes.push_back(times(r.word()));beats_.push_back(60000.f/float(r.whole(r.word(),10,1000,"tempo")));}
    if(tempoTimes[0]!=0)refuse("the first tempo of the chart does not begin at 0");
    const auto windows=[](Reader& w){
        for(int k=0;k<4;++k){
            Order t{"windows of the judge"};
            for(int n=w.whole(w.half(),1,2000,"windows");n--;){t(w.word());const int mode=w.word();if(mode!=0&&mode!=1&&mode!=3)w.whole(mode,0,1,"kind of window");w.part(0,mode==1?2000:16,"window");}
        }
    };
    windows(r);
    addSum(out.sum,d.subspan(from,r.place()-from));
    for(int k=0;k<4;++k)r.skip(size_t(r.whole(r.half(),0,4096,"length of a text")));
    r.places(1,"look of the route");r.part(0,1000,"beats of the route");r.word();r.word();r.byte();r.part(0,1000,"fog");r.word();
    done(r);
    // ---- look of the route
    r=section(1);
    Order t1{"look of the route"};
    const int routes=r.count(r.word(),20000,8,"keys of the route");
    for(int n=routes;n--;){t1(r.word());r.part(0,1000,"beats of the route");}
    done(r);
    // ---- the route itself
    r=section(2);
    Route route;
    Order t2{"route"};
    for(int n=r.count(r.word(),100000,16,"corners of the route");n--;){
        route.times.push_back(t2(r.word()));
        std::array<float,3> c{};
        for(float& v:c)v=r.part(-kFar,kFar,"place of the route");
        route.corners.push_back(c);
    }
    done(r);
    if(route.times.size()<2||route.times[0]!=0)refuse("the chart has no route");
    if(double(route.times.back())<std::max(1000.,pathEnd*1000-500))refuse("the route ends before the song");
    // ---- notes
    const auto beatAt=[&](int ms){return double(beats_[size_t(keyAt(ms,tempoTimes))]);};
    const auto notes=[&](Reader& q,int most){
        if(q.word()!=0)refuse("the chart has a list of names that the game cannot read");
        Order t{"notes"};
        for(int n=q.count(q.word(),most,99,"notes");n--;){
            const int ms=t(q.word());
            if(ms<0||ms>out.duration*1000)refuse("a note lies outside of the song");
            const int kind=q.whole(q.byte(),0,15,"kind of note"),adlib=q.whole(q.byte(),0,2,"AD-LIB");
            q.whole(q.half(),-1,49,"target of a note");q.whole(q.half(),-1,21,"hit effect");q.whole(q.half(),-1,26,"hit effect");q.whole(q.half(),-1,26,"hit effect");q.whole(q.half(),-1,27,"opening of a note");
            q.whole(q.half(),-1,21,"trail");q.whole(q.half(),-1,26,"trail");q.whole(q.half(),-1,8,"hit effect");q.half();q.byte();
            q.part(0,5000,"distance of a note");q.part(-3600,3600,"direction of a note");q.part(-3600,3600,"direction of a note");q.byte();q.byte();
            q.part(0,1000,"beats of a note");q.part(0,1000,"beats of a note");q.part(0,1000,"beats of a note");
            const double beats=q.part(0,1000,"length of a note");
            q.word();q.word();q.whole(q.word(),0,256,"swing of a note");q.part(0,2,"swing of a note");
            const int children=q.whole(q.word(),0,64,"hits of a spin");const double apart=q.part(0,64,"hits of a spin");q.part(-3600,3600,"turning of a spin");q.places(3,"axis of a spin");q.word();
            if(kind==6&&!children)refuse("a spin has no hits");
            // The kinds that the arcade's own charts have. The game also knows 11 to 14, but makes others of them only after it has worked out where notes end, so their
            // end would be whatever was in the memory before. For 7 and 8 it has no pictures.
            static constexpr bool known[16]={false,true,true,true,true,true,true,false,false,true,true,false,false,false,false,true};
            if(!adlib&&!known[kind])refuse("the chart has a kind of note that the game cannot show");
            if(ms>=route.times.back())refuse("a note lies behind the end of the route");
            double end=ms;
            if(!adlib&&(kind==3||kind==4||kind==5||kind==10||kind==15)){
                end=ms+beats*beatAt(ms);
                if(end>out.duration*1000+2000)refuse("a note lasts longer than the song");
                // An item can turn every kind of these into a HOLD, which has more points than a BEAT. Some points are left over, because the game may round differently.
                // The end is worked out as StageData::Prepare() does it, in this order and with these numbers. On a very fast route the last digit decides about hundreds of points.
                const float length=float(beats)*beats_[size_t(keyAt(ms,tempoTimes))],last=length+float(ms),space=kind==4?.15f:.2f;
                if(last>=float(route.times.back()))refuse("a note is held beyond the end of the route");
                const int points=route.points(float(ms),last,space);
                if(kind==4&&points<2)refuse("a note is held for a shorter time than the game can draw"); // it looks at the last point but one
                if(std::max(points,route.points(float(ms),std::nextafter(last,1e9f),space))>kPoints-8)refuse("a note is held over a longer part of the route than the game can draw");
            }else if(!adlib&&kind==6){
                end=ms+(children-1)*apart*beatAt(ms);
                if(end>=route.times.back())refuse("a note is held beyond the end of the route");
            }
            if(!adlib){++out.notes;out.hits.push_back({double(ms),end});}
        }
    };
    r=section(3);notes(r,20000);done(r);
    addSum(out.sum,d.subspan(o[3],o[4]-o[3]));
    // ---- camera
    r=section(4);
    Order t4{"camera"};
    const int cameras=r.count(r.word(),100000,59,"keys of the camera");
    if(!cameras)refuse("the chart has no camera");
    for(int n=cameras,row=0;n--;){
        t4(r.word());
        row=r.whole(r.byte(),0,6,"kind of camera")==2?row+1:0;         // one of this kind asks the one before it, and that one its own: each takes room on the stack
        if(row>16)refuse("the chart has too many cameras in a row that follow one another");
        r.whole(r.byte(),0,2,"movement of the camera");
        r.places(6,"place of the camera");r.byte();r.places(7,"place of the camera");
    }
    done(r);
    // ---- sparks, patterns, colors
    r=section(5);
    Order t5{"sparks"};
    for(int n=r.count(r.word(),20000,44,"keys of the sparks");n--;){
        t5(r.word());r.word();r.whole(r.word(),0,16,"kind of sparks");r.whole(r.word(),-1,38,"picture of the sparks");r.word();
        r.part(-1000,1000,"speed of the sparks");r.part(-1000,1000,"speed of the sparks");r.part(-1000,1000,"speed of the sparks");
        r.part(0,10000,"time of the sparks");r.part(0,1000,"time of the sparks");r.whole(r.word(),10,10000,"distance of the sparks");
    }
    done(r);
    r=section(6);
    Order t6{"patterns"};
    for(int n=r.count(r.word(),20000,12,"keys of the patterns");n--;){t6(r.word());r.whole(r.word(),0,16,"kind of pattern");r.word();}
    done(r);
    r=section(8);
    Order t8{"colors"};
    const int backs=r.count(r.word(),100000,22,"keys of the colors");
    for(int n=backs;n--;){t8(r.word());r.skip(18);}
    done(r);
    // ---- models and objects
    r=section(9);
    const auto names=[&](const char* what,const char* ending){
        const int n=r.count(r.word(),kModels,1,what);
        for(int i=0;i<n;++i){
            std::string s;
            for(int k=r.byte();k--;)s+=char(r.byte());
            if(s.size()>60||s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_- .")!=s.npos||s.find("..")!=s.npos)refuse("the chart names a model that cannot exist");
            if(!s.empty()&&!model(s+ending))refuse("the chart uses a model that this game does not have: "+s);
        }
        return n;
    };
    const int models=names("models",".tumo"),motions=names("motions",".tusc");
    const int props=r.count(r.word(),kProps,95,"objects");
    long long keys=0;
    std::vector<std::pair<int,bool>> row;                              // time of each key, and whether it repeats
    for(int p=0;p<props;++p){
        const int shape=r.whole(r.word(),-1,models-1,"model of an object"),motion=r.whole(r.word(),-1,std::max(motions,0),"motion of an object");
        // A motion moves joints by their number, and the game does not ask whether the model has them. Custom songs move whole objects, which needs none.
        if(shape>=0&&motion>=0&&motion<motions)refuse("an object has a motion of its model, which custom songs cannot have");
        r.skip(3);r.places(16,"place of an object");
        static constexpr struct {size_t size;int reals;} kinds[]={{7,0},{18,3},{18,3},{18,3},{10,0}};
        for(const auto& k:kinds){
            const int n=r.count(r.word(),kKeys,k.size,"keys of an object");
            if((keys+=n)>kKeys)refuse("the chart has too many keys");
            row.clear();
            for(int i=0;i<n;++i){
                const int at=r.whole(r.word(),-100000000,100000000,"time of an object");
                row.push_back({at,r.byte()!=0});
                r.byte();
                if(k.reals)r.places(k.reals,"keys of an object");
                else r.skip(k.size-6);
            }
            // The game goes through these one by one, so their order does no harm. Neighboring keys that repeat are gone through again and again: without any length that would be a division by zero.
            for(size_t i=0;i<row.size();){
                size_t j=i;
                while(j+1<row.size()&&row[i].second&&row[j+1].second)++j;
                if(j>i&&row[j].first==row[i].first)refuse("an animation repeats without any length");
                i=j+1;
            }
        }
    }
    // ---- what later versions have added
    if(r.place()!=later)refuse("the chart is cut short or damaged");
    if(!r.over()){
        const size_t base=r.place();
        const auto table=[&](int slot){
            Reader s(d,base+size_t(slot)*4,d.size());
            const auto at=size_t(unsigned(s.word()));
            if(at>d.size()-base)refuse("the chart is cut short or damaged");
            return Reader(d,base+at,d.size());
        };
        auto a=table(0);if(a.count(a.word(),20000,5,"colors")==routes)a.skip(size_t(routes)*5);
        auto b=table(1);if(b.count(b.word(),100000,21,"colors")==backs)b.skip(size_t(backs)*21);
        if(version>=10703){
            auto c=table(2);
            if(c.count(c.word(),kProps,2,"parents")==props)for(int i=0;i<props;++i)if(const int k=c.half();k>=props||k==i||k<-1)refuse("an object hangs on one that does not exist");
            auto f=table(3);
            if(f.count(f.word(),20000,11,"fog")==routes)for(int n=routes;n--;){f.byte();f.word();f.part(0,1000,"fog");f.skip(2);}
        }
    }
    // ---- a second lane of notes
    if(!more.empty()){
        if(more.size()>(8u<<20))refuse("a chart has an impossible size");
        Reader x(more,0,more.size());
        bool lane=false;
        while(!x.over()){
            const int tag=x.byte();
            if(!tag)break;
            const int size=x.word();
            if(tag==3){                // the last one. It says that it is at least as long as what is left, and the game stops behind it
                // (a size near the largest number would make the sum of the game overflow, and it would go on)
                if(size<0||size>(16<<20)||size_t(size)<more.size()-x.place()||more.size()-x.place()<4)refuse("the second part of the chart goes on behind its end");
                break;
            }
            if(tag!=2||lane||size<1)refuse("the second part of the chart has something that the game does not know");
            lane=true;
            Reader q(more,x.place(),x.place()+size_t(size));
            if(q.byte()!=1)refuse("the second lane of the chart has a wrong number");
            windows(q);notes(q,20000);done(q);
            addSum(out.sum,more.subspan(x.place(),size_t(size)));
            x.skip(size_t(size));
        }
    }
    std::stable_sort(out.hits.begin(),out.hits.end(),[](const Hit& a,const Hit& b){return a.from<b.from;});
    return out;
}
}
