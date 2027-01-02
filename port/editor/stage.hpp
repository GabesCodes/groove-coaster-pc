/**
 * @file
 * Writes charts of the game: route, camera, colors, scenery and notes. Places are worked out as the engine does it (`decomp/src/stage.cpp`).
 * What the areas look like is in `scenes.hpp`.
 */
#pragma once
#include "song.hpp"
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <random>
namespace editor {
/** A place or a direction. */
struct Vec {
    double x=0,y=0,z=0;
    Vec operator+(const Vec& o)const{return {x+o.x,y+o.y,z+o.z};}
    Vec operator-(const Vec& o)const{return {x-o.x,y-o.y,z-o.z};}
    Vec operator*(double f)const{return {x*f,y*f,z*f};}
    double dot(const Vec& o)const{return x*o.x+y*o.y+z*o.z;}
    Vec cross(const Vec& o)const{return {y*o.z-z*o.y,z*o.x-x*o.z,x*o.y-y*o.x};}
    double size()const{return std::sqrt(dot(*this));}
    Vec unit()const{const double n=size();return n>1e-9?*this*(1/n):*this;}
};
constexpr double kDegree=3.14159265358979323846/180,
    kNever=std::numeric_limits<double>::quiet_NaN(); ///< No beat.
/** A direction: yaw 0 is ahead (+z), lift 90 straight up. */
inline Vec forward(double yaw,double lift,double d=1){return {d*std::sin(yaw*kDegree)*std::cos(lift*kDegree),d*std::sin(lift*kDegree),d*std::cos(yaw*kDegree)*std::cos(lift*kDegree)};}
/** Turns around an axis. */
inline Vec around(const Vec& v,const Vec& axis,double deg){const auto a=axis.unit();const double c=std::cos(deg*kDegree),s=std::sin(deg*kDegree);return v*c+a.cross(v)*s+a*(a.dot(v)*(1-c));}
/** Mixes two colors. */
inline unsigned mix(unsigned a,unsigned b,double t){t=std::clamp(t,0.,1.);unsigned o=0;for(int s:{0,8,16}){const int x=int(a>>s&255),y=int(b>>s&255);o|=unsigned(std::lround(x+(y-x)*t))<<s;}return o;}
/** A file with the higher byte first. */
class Bytes {
public:
    std::string s;                     ///< What was written.
    void u8(int v){s+=char(v);}
    void i16(int v){u8(v>>8);u8(v);}
    void i32(std::uint32_t v){i16(int(v>>16));i16(int(v&0xffff));}
    void f(double v){const float x=float(v);std::uint32_t n;std::memcpy(&n,&x,4);i32(n);}
};
/** A key of an object: a place, a size or an angle. */
struct Key {double beat;Vec v;bool runs=true,again=false;};
/** A key of its color, with the opacity in the lowest byte. */
struct Tint {double beat;unsigned color;bool runs=true,again=false;};
/** A key of whether it is seen. */
struct Seen {double beat;bool there;bool runs=false;};
/** An object. What is not said has a usual value. Times are beats. */
struct Prop {
    std::string model;                 ///< Its model. Empty for one that only carries others.
    Vec at,                            ///< Its place, or that on its parent.
        size{1,1,1},                   ///< Its size.
        ang;                           ///< Yaw, pitch and roll.
    unsigned rgb=0xffffff;             ///< Its color.
    double a=1,                        ///< Its opacity.
        on=kNever,                     ///< When it begins to show. Never: from the start.
        off=kNever,                    ///< When it is gone.
        fin=2,                         ///< Beats in which it comes.
        fout=1.5;                      ///< Beats in which it goes.
    bool edges=false,                  ///< Only its lines.
        pulse=false,                   ///< It pulses with the beat.
        stay=false;                    ///< It stays at the end of the song.
    std::vector<Key> move,scale,turn;  ///< Animations.
    std::vector<Tint> color;           ///< Colors instead of #rgb, #fin and #fout.
    std::vector<Seen> show;            ///< Instead of #on and #off.
    int parent=-1;                     ///< The object that it hangs on.
    std::array<double,4> tint{1,1,1,1}; ///< Exact color, when #colored is set.
    Vec spread;                        ///< A number that the arcade's charts have and the game does not use.
    bool colored=false,                ///< #tint counts instead of #rgb and #a.
        raw=false;                     ///< Nothing is added to what is said here.
};
/** A pose of the camera. */
struct Pose {double beat,d,yaw,pitch;Vec off;double roll=0;};
/** A key of the camera as in the file. `level`: it was worked out from a view, so its angles may be written in another way. */
struct CamKey {double beat;int mode,blend;std::array<double,6> a;int persp;std::array<double,7> b;bool level=false;};
/** A stage in the making. */
class Stage {
public:
    double tempo=120;                  ///< Beats a minute.
    double base=0;                     ///< Where "ahead" is, for go(): a passage of an arcade stage can end in any direction.
    std::vector<std::pair<double,Vec>> path{{0,{}}}; ///< Beat and corner.
    std::vector<std::array<double,3>> ways; ///< Beat, yaw and lift of each piece.
    std::vector<CamKey> cams;          ///< Keys of the camera.
    std::vector<std::string> models;   ///< Models in use.
    size_t wanted=0;                   ///< How many there would be without the limit, see fit().
    /** Most models of a song. The arcade has room for 48 of them, the PC edition for 512, see `port/flow/main.cpp`. */
    static constexpr size_t kModels=120;
    std::vector<Prop> props;           ///< Objects.
    struct Back {double beat;unsigned tl,tr,bl,br;bool runs=true,pulse=false;unsigned inner=0;std::array<unsigned,5> more{255,255,255,255,255};};
    std::vector<Back> backs;           ///< Background colors.
    struct Pattern {double beat;int kind;unsigned rgba;};
    std::vector<Pattern> patterns;     ///< Patterns behind everything.
    struct Spark {double beat;unsigned rgba;int pattern;Vec speed;double every;int picture=36;double life=8;int gap=120;};
    std::vector<Spark> sparks;         ///< Small things that drift.
    struct Fog {double beat;unsigned rgb;double density,ahead=8;bool on=true,runs=true;};
    std::vector<Fog> fogs;             ///< Fog.
    unsigned ahead=0x30ffe0ff,behind=0x9098a0ff; ///< Colors of the route.

    /** Milliseconds of a beat. */
    int ms(double b)const{return int(std::lround(b*60000/tempo));}
    // ---- The route
    /** Goes on for some beats. With a second yaw or lift it is a curve. */
    Stage& go(double beats,double speed,double yaw=0,double lift=0,double yaw2=kNever,double lift2=kNever){
        if(std::isnan(yaw2))yaw2=yaw;
        if(std::isnan(lift2))lift2=lift;
        const bool curve=yaw2!=yaw||lift2!=lift;
        const int n=std::max(1,int(std::lround(beats*(curve?4:1))));
        auto [b,p]=path.back();
        for(int i=0;i<n;++i){
            const double t=(i+.5)/n,y=yaw+(yaw2-yaw)*t,l=lift+(lift2-lift)*t;
            ways.push_back({b+beats*i/n,base-y,l});
            p=p+forward(base-y,l)*(speed*beats/n);
            path.push_back({b+beats*(i+1)/n,p});
        }
        return *this;
    }
    double end()const{return path.back().first;} ///< Beat at which the route ends.
    /** Where the rider is. */
    Vec at(double b)const{
        const auto it=std::upper_bound(path.begin(),path.end(),b,[](double x,auto& p){return x<p.first;});
        const size_t i=it==path.begin()?0:size_t(it-path.begin())-1;
        if(i+1>=path.size())return path.back().second;
        return path[i].second+(path[i+1].second-path[i].second)*((b-path[i].first)/(path[i+1].first-path[i].first));
    }
    /** Yaw and lift of the route at a beat. */
    std::pair<double,double> heading(double b)const{
        const auto it=std::upper_bound(ways.begin(),ways.end(),b+1e-6,[](double x,auto& w){return x<w[0];});
        const auto& w=ways[it==ways.begin()?0:size_t(it-ways.begin())-1];
        return {w[1],w[2]};
    }
    /** To the right of the route, level. */
    Vec side(double b)const{const double y=heading(b).first*kDegree;return {std::cos(y),0,-std::sin(y)};}
    /** How much the route turns around a beat, in degrees. */
    double twist(double b,double w=3)const{double sum=0;auto last=heading(std::max(0.,b-w)).first;for(double t=b-w+.5;t<=b+w;t+=.5){const double y=heading(std::max(0.,t)).first;sum+=std::abs(std::remainder(y-last,360));last=y;}return sum;}
    /** Whether the route passes a place at other times than around a beat, closer than `room`. */
    bool crossed(const Vec& p,double b,double room)const{for(double t=std::max(0.,b-14);t<b+14;t+=.5)if(std::abs(t-b)>1){const auto q=at(t)-p;if(std::hypot(q.x,q.z)<room)return true;}return false;}
    // ---- The camera
    /** A key. Blend 2 runs to the next one number by number. */
    void cam(double b,double d,double yaw,double pitch,const Vec& off,double roll){cams.push_back({b,0,2,{d,yaw,pitch,off.x,off.y,off.z},1,{0,0,0,0,0,0,roll}});}
    /** The camera as one movement through poses, which never goes beyond them. */
    void glide(std::vector<Pose> poses,double step=.5,double from=0){
        std::stable_sort(poses.begin(),poses.end(),[](auto& a,auto& b){return a.beat<b.beat;});
        std::vector<Pose> p;
        for(auto& x:poses)if(p.empty()||x.beat>p.back().beat+.75)p.push_back(x);
        const size_t n=p.size();
        std::vector<std::array<double,7>> v(n),m(n);
        for(size_t i=0;i<n;++i)v[i]={p[i].d,p[i].yaw,p[i].pitch,p[i].off.x,p[i].off.y,p[i].off.z,p[i].roll};
        for(size_t i=1;i+1<n;++i)for(size_t k=0;k<7;++k){
            const double h0=p[i].beat-p[i-1].beat,h1=p[i+1].beat-p[i].beat,a=(v[i][k]-v[i-1][k])/h0,b=(v[i+1][k]-v[i][k])/h1;
            if(a*b>0){const double w1=2*h1+h0,w2=h1+2*h0;m[i][k]=(w1+w2)/(w1/a+w2/b);}
        }
        size_t i=0;
        for(double b=from;b<=p.back().beat+1e-9;b+=step){
            while(i+2<n&&p[i+1].beat<=b)++i;
            const double h=p[i+1].beat-p[i].beat,u=std::clamp((b-p[i].beat)/h,0.,1.);
            std::array<double,7> q{};
            for(size_t k=0;k<7;++k)q[k]=(2*u*u*u-3*u*u+1)*v[i][k]+(u*u*u-2*u*u+u)*h*m[i][k]+(-2*u*u*u+3*u*u)*v[i+1][k]+(u*u*u-u*u)*h*m[i+1][k];
            cam(b,q[0],q[1],q[2],{q[3],q[4],q[5]},q[6]);
        }
    }
    /** Eye, target and roll at a beat, as the engine makes them. */
    void view(double b,Vec& eye,Vec& target,double& roll,bool blend=true)const{
        const auto it=std::upper_bound(cams.begin(),cams.end(),b+1e-9,[](double x,auto& c){return x<c.beat;});
        const size_t i=it==cams.begin()?0:size_t(it-cams.begin())-1;
        auto c=cams[i];
        if(blend&&c.blend&&i+1<cams.size()&&b>c.beat){
            const auto& n=cams[i+1];
            const double p=(b-c.beat)/(n.beat-c.beat);
            if(c.blend==2){for(size_t k=0;k<6;++k)c.a[k]+=(n.a[k]-c.a[k])*p;for(size_t k=0;k<7;++k)c.b[k]+=(n.b[k]-c.b[k])*p;}
            else{
                Vec e0,t0,e1,t1;
                double r0,r1;
                view(c.beat,e0,t0,r0,false);view(n.beat,e1,t1,r1,false);
                eye=e0+(e1-e0)*p;target=t0+(t1-t0)*p;roll=c.b[6]+(n.b[6]-c.b[6])*p;
                return;
            }
        }
        const Vec off{c.a[3],c.a[4],c.a[5]},tg{c.b[0],c.b[1],c.b[2]},ey{c.b[3],c.b[4],c.b[5]},arm=forward(c.a[1],c.a[2],c.a[0]),here=at(b),held=at(c.beat);
        roll=c.b[6];
        switch(c.mode){
        case 0:target=here+off;eye=target+arm;break;
        case 1:target=held+off;eye=target+arm;break;
        case 3:target=here+off;eye=held+off+arm;break;
        case 4:target=tg;eye=ey;break;
        case 5:target=here+off;eye=ey;break;
        default:target=tg;eye=here+arm;
        }
    }
    /** Ahead, right and up of the picture at a beat. */
    void basis(double b,Vec& a,Vec& r,Vec& u)const{
        Vec e,t;
        double roll=0;
        view(b,e,t,roll);
        a=(t-e).unit();
        const Vec g=std::abs(std::abs(a.x))+std::abs(std::abs(a.y)-1)+std::abs(a.z)<.001?Vec{0,0,1}:Vec{0,1,0};
        r=a.cross(g).unit();u=r.cross(a);
        if(roll!=0){r=around(r,a,roll);u=around(u,a,roll);}
    }
    // ---- Scenery
    /** Places an object. Returns its number, or -1 when there is no room for another model. */
    int put(Prop p){
        if(!p.model.empty()&&std::find(models.begin(),models.end(),p.model)==models.end()){
            models.push_back(p.model);                                 // fit() takes care that there are not too many
        }
        if(props.size()>=30000)return -1;
        props.push_back(std::move(p));
        return int(props.size())-1;
    }
    /**
     * Sees to it that there are not more models and objects than the game can draw. Those that are seen the least go first, but every part of the song keeps its most
     * important ones.
     * @param part  Says to which part an object belongs, -1 for the effects.
     */
    void fit(const std::function<int(size_t)>& part){
        std::map<std::pair<int,std::string>,double> seen;
        std::map<int,double> all;
        for(size_t i=0;i<props.size();++i)if(!props[i].model.empty()){const int k=part(i);++seen[{k,props[i].model}];++all[k];}
        std::map<std::string,double> worth;
        std::map<int,std::vector<std::pair<double,std::string>>> rows;
        for(auto& [k,n]:seen){worth[k.second]+=std::sqrt(n/all[k.first]);rows[k.first].push_back({n,k.second});}
        const size_t worth_=worth.size();
        if(worth.size()>kModels){
            for(auto& [k,v]:rows){std::sort(v.rbegin(),v.rend());for(size_t i=0;i<(k<0?v.size():std::min<size_t>(3,v.size()));++i)worth[v[i].second]+=(k<0?1000:100)-double(i);} // what somebody has placed at a moment always stays
            std::vector<std::pair<double,std::string>> order;
            for(auto& [m,v]:worth)order.push_back({v,m});
            std::sort(order.rbegin(),order.rend());
            for(size_t i=kModels;i<order.size();++i)worth.erase(order[i].second);
        }
        std::vector<int> to(props.size(),-1);
        std::vector<char> needed(props.size());
        size_t keys=0;
        for(size_t i=0;i<props.size();++i)if(!props[i].model.empty()&&worth.contains(props[i].model)){needed[i]=1;if(props[i].parent>=0)needed[size_t(props[i].parent)]=1;}
        std::vector<Prop> kept;
        for(size_t i=0;i<props.size();++i){
            auto& p=props[i];
            const size_t n=p.move.size()+p.scale.size()+p.turn.size()+p.color.size()+p.show.size();
            if(!needed[i]||kept.size()>=7600||(keys+=n)>380000)continue;
            to[i]=int(kept.size());kept.push_back(std::move(p));
        }
        for(auto& p:kept)if(p.parent>=0){p.parent=to[size_t(p.parent)];if(p.parent<0)p.model.clear();}
        props=std::move(kept);
        wanted=worth_;
        models.clear();
        for(auto& p:props)if(!p.model.empty()&&std::find(models.begin(),models.end(),p.model)==models.end())models.push_back(p.model);
    }
    /** An empty object that goes along with the rider, for others to hang on. */
    int carrier(double b0,double b1){
        const auto z=at(b0);
        std::vector<Key> m{{b0,{}}};
        for(auto& [b,p]:path)if(b>b0+.01&&b<b1-.01)m.push_back({b,p-z});
        m.push_back({b1,at(b1)-z});
        return put({.at=z,.ang={base,0,0},.move=m});
    }
    /** Turning for ever. Axis 0 yaw, 1 pitch, 2 roll. */
    static std::vector<Key> spin(double b0,double period,int axis=0,int sign=1){Vec v;(axis==0?v.x:axis==1?v.y:v.z)=360.*sign;return {{b0,{},true,true},{b0+period,v,false,true}};}
    /** Turning like a clock: a step on each beat, still in between. */
    static std::vector<Key> tick(double b0,double deg,int axis=0,int sign=1,double every=1,double quick=.22){
        std::vector<Key> out;
        const int n=std::max(1,int(std::lround(360/deg)));
        const auto v=[&](int i){Vec w;(axis==0?w.x:axis==1?w.y:w.z)=deg*i*sign;return w;};
        for(int i=0;i<n;++i){out.push_back({b0+i*every,v(i),true,true});out.push_back({b0+(i+quick)*every,v(i+1),false,true});}
        out.push_back({b0+n*every,v(n),false,true});
        return out;
    }
    /** Grows on a beat, a little too large at first. */
    static std::vector<Key> grow(double b,double z=1,double d=.5){return {{0,{.01,.01,.01},false},{b,{.01,.01,.01}},{b+d,{z*1.12,z*1.12,z*1.12}},{b+d*1.6,{z,z,z},false}};}
    /** A color with its opacity. */
    static unsigned rgba(unsigned rgb,double a=1){return rgb<<8|unsigned(std::lround(std::clamp(a,0.,1.)*255));}
    /** The background as one flow through keys, in which the beat shows, with accents that light up and die away in a beat. */
    struct Flow {double beat;unsigned top,bottom;double pulse;};
    struct Accent {double beat;unsigned color;double strength;};
    void flow(const std::vector<Flow>& k,const std::vector<Accent>& accents){
        std::vector<double> q;
        for(double b=0;b<=k.back().beat+1e-9;b+=1)q.push_back(b);
        for(auto& a:accents){q.push_back(a.beat);if(a.beat>.1)q.push_back(a.beat-.06);}
        std::sort(q.begin(),q.end());
        q.erase(std::unique(q.begin(),q.end(),[](double a,double b){return std::abs(a-b)<.02;}),q.end());
        size_t i=0;
        for(double b:q){
            while(i+2<k.size()&&k[i+1].beat<=b)++i;
            double u=std::clamp((b-k[i].beat)/(k[i+1].beat-k[i].beat),0.,1.);
            u=u*u*(3-2*u);
            auto top=mix(k[i].top,k[i+1].top,u),bottom=mix(k[i].bottom,k[i+1].bottom,u);
            const double w=k[i].pulse+(k[i+1].pulse-k[i].pulse)*u;
            if(std::lround(b)%2){top=mix(top,0,.34*w);bottom=mix(bottom,0,.34*w);}
            for(auto& a:accents)if(std::abs(a.beat-b)<.03){top=mix(top,a.color,a.strength);bottom=mix(bottom,a.color,a.strength*.8);}
            backs.push_back({b,rgba(top),rgba(top),rgba(bottom),rgba(bottom)});
        }
    }
    // ---- The file
    /** Tempo of the engine, which only knows whole numbers. So for others the beat begins again every few beats, before anybody can notice. */
    std::vector<std::pair<int,int>> tempos(double length)const{
        const int whole=std::max(10,int(std::lround(tempo)));
        std::vector<std::pair<int,int>> out{{0,whole}};
        if(std::abs(tempo-whole)>1e-6){
            const double step=std::max(4.,std::ceil(length*tempo/60/1900));
            for(double b=step;b*60/tempo<length;b+=step)out.push_back({ms(b),whole});
        }
        return out;
    }
    /** The notes of a lane as the file has them. Names and values of the fields: `LoadNotes()` in `decomp/src/stage.cpp`. */
    std::string rows(const std::vector<Note>& notes,bool second)const{
        Bytes o;
        int n=0;
        for(auto& x:notes)n+=!second||x.kind=='D';
        o.i32(0);o.i32(unsigned(n));
        int number=0,side=1;
        for(auto& x:notes){
            const int mine=number++;
            if(second&&x.kind!='D')continue;
            const double b=double(x.at)/kBeat;
            int kind=1,adlib=0,symbol=1,burst=14,u14=4,effect=-1,u20=-1,u24=-1,u28=0,bright=0,stem=0;
            double distance=0,yaw=0,pitch=0,lead=8,growEnd=0,length=0;
            unsigned color=0xffffffff;
            const auto towards=[&](double angle,double up=kNever){
                Vec a,r,u;
                basis(b,a,r,u);
                const auto w=std::isnan(up)?r*std::cos(angle*kDegree)+u*std::sin(angle*kDegree):(r*angle+u*up).unit();
                yaw=std::atan2(w.x,w.z)/kDegree;pitch=std::asin(std::clamp(w.y,-1.,1.))/kDegree;
            };
            switch(x.kind){
            case 'x':kind=9;symbol=32;burst=15;color=0x46a0ffff;break;
            case 'S':case 'D':{
                int dir=x.dir;
                if(x.kind=='D')dir=x.dir==2?2:(x.dir==0)==!second?4:0; // apart: the left stick to the left, the right one to the right
                kind=2;symbol=10;effect=22;u20=19;u24=17;distance=1;
                color=dir==0||dir==1||dir==7||dir==2?0xff26f2ff:0x20a8ffff;
                towards(dir*45);
                break;
            }
            case 'H':kind=3;symbol=9;burst=21;effect=25;u20=18;u24=16;u28=2;color=0xffff00ff;break;
            case 'W':kind=4;symbol=11;burst=20;effect=24;u20=20;u24=18;color=0x93ff7bff;break;
            case 'B':kind=5;symbol=12;burst=21;u14=10;effect=22;u20=21;u24=19;u28=1;color=0x96ffebff;break;
            case 'V':kind=10;symbol=35;burst=21;effect=26;u20=18;u24=16;u28=2;color=0xb450ffff;towards(x.dir*45);break;
            case 'C':kind=15;symbol=37;burst=21;u14=10;effect=24;u20=18;u24=16;u28=2;color=0xff9620ff;break;
            case 'a':adlib=2;burst=17;effect=25;u28=1;break;
            }
            if(isLong(x.kind))length=double(x.len)/kBeat;
            if(x.fly&&(x.kind=='o'||x.kind=='x')){side=-side;towards(side,.25);distance=30;bright=stem=1;lead=4;growEnd=.5;if(x.kind=='o')color=0x5eecffff;}
            o.i32(unsigned(ms(b)));o.u8(kind);o.u8(adlib);
            for(int v:{symbol,burst,u14,effect,-1,u20,u24,u28,-1})o.i16(v);
            o.u8(0);o.f(distance);o.f(yaw);o.f(pitch);o.u8(bright);o.u8(stem);o.f(lead);o.f(0);o.f(growEnd);o.f(length);o.i32(color);o.i32(0xffffffff);
            o.i32(0);o.f(1.4);o.i32(4);o.f(1);o.f(45);o.f(0);o.f(1);o.f(0);o.i32(unsigned(mine));
        }
        return o.s;
    }
    /** Windows of the judge: the game's usual half beat. */
    static void windows(Bytes& o){for(int k=0;k<4;++k){o.i16(1);o.i32(0);o.i32(0);o.f(.5);}}
    /** The `_ext` file: the second stick. Empty when there is nothing for it. */
    std::string extra(const std::vector<Note>& notes)const{
        if(std::none_of(notes.begin(),notes.end(),[](auto& n){return n.kind=='D';}))return {};
        Bytes x;
        x.u8(1);windows(x);x.s+=rows(notes,true);
        Bytes o;
        o.u8(2);o.i32(unsigned(x.s.size()));
        return o.s+x.s;
    }
    /** The chart. `length` and `finish` are seconds: when everything ends, and when the play is over. */
    std::string chart(const std::vector<Note>& notes,double length,double finish)const{
        std::vector<std::string> sec;
        Bytes o;
        o.f(length);o.f(length);o.f(finish);
        const auto t=tempos(length);
        o.i16(int(t.size()));
        for(auto& [at,bpm]:t){o.i32(unsigned(at));o.i32(unsigned(bpm));}
        windows(o);
        for(int k=0;k<4;++k)o.i16(0);
        o.f(7);o.f(8);o.i32(ahead);o.i32(behind);o.u8(1);o.f(.01);o.i32(255);
        sec.push_back(std::exchange(o.s,{}));
        o.i32(unsigned(fogs.size()));for(auto& f:fogs){o.i32(unsigned(ms(f.beat)));o.f(f.ahead);}
        sec.push_back(std::exchange(o.s,{}));
        o.i32(unsigned(path.size()));for(auto& [b,p]:path){o.i32(unsigned(ms(b)));o.f(p.x);o.f(p.y);o.f(p.z);}
        sec.push_back(std::exchange(o.s,{}));
        sec.push_back(rows(notes,false));
        o.i32(unsigned(cams.size()));
        for(auto& c:cams){o.i32(unsigned(ms(c.beat)));o.u8(c.mode);o.u8(c.blend);for(double v:c.a)o.f(v);o.u8(c.persp);for(double v:c.b)o.f(v);}
        sec.push_back(std::exchange(o.s,{}));
        o.i32(unsigned(sparks.size()));
        for(auto& k:sparks){o.i32(unsigned(ms(k.beat)));o.i32(1);o.i32(unsigned(k.pattern));o.i32(unsigned(k.picture));o.i32(k.rgba);o.f(k.speed.x);o.f(k.speed.y);o.f(k.speed.z);o.f(k.every);o.f(k.life);o.i32(unsigned(k.gap));}
        sec.push_back(std::exchange(o.s,{}));
        o.i32(unsigned(patterns.size()));for(auto& k:patterns){o.i32(unsigned(ms(k.beat)));o.i32(unsigned(k.kind));o.i32(k.rgba);}
        sec.push_back(std::exchange(o.s,{}));
        sec.push_back(std::string(4,0));
        o.i32(unsigned(backs.size()));for(auto& k:backs){o.i32(unsigned(ms(k.beat)));o.i32(k.tl);o.i32(k.tr);o.i32(k.bl);o.i32(k.br);o.u8(k.runs);o.u8(k.pulse);}
        sec.push_back(std::exchange(o.s,{}));
        o.i32(unsigned(models.size()));
        for(auto& m:models){o.u8(int(m.size()));o.s+=m;}
        o.i32(0);o.i32(unsigned(props.size()));
        for(auto& p:props)object(o,p);
        const size_t later=o.s.size();
        // what later versions have added: color of the avatar, more colors of the background, parents, fog
        Bytes a,b,c,d;
        a.i32(unsigned(fogs.size()));for(size_t i=0;i<fogs.size();++i){a.i32(0xffffffff);a.u8(0);}
        b.i32(unsigned(backs.size()));for(auto& k:backs){b.u8(int(k.inner));for(unsigned v:k.more)b.i32(v);}
        c.i32(unsigned(props.size()));for(auto& p:props)c.i16(p.parent);
        d.i32(unsigned(fogs.size()));for(auto& f:fogs){d.u8(f.on);d.i32(rgba(f.rgb));d.f(f.density);d.u8(f.runs);d.u8(f.runs);}
        unsigned at=16;
        for(auto* x:{&a,&b,&c,&d}){o.i32(at);at+=unsigned(x->s.size());}
        for(auto* x:{&a,&b,&c,&d})o.s+=x->s;
        sec.push_back(o.s);
        Bytes head;
        at=52;
        for(auto& s:sec){head.i32(at);at+=unsigned(s.size());}
        head.i32(48);head.i32(at-unsigned(sec.back().size())+unsigned(later));head.i32(10705);
        for(auto& s:sec)head.s+=s;
        return head.s;
    }
private:
    /** Writes an object. */
    void object(Bytes& o,const Prop& p)const{
        const int model=p.model.empty()?-1:int(std::find(models.begin(),models.end(),p.model)-models.begin());
        o.i32(unsigned(model));o.i32(unsigned(-1));o.u8(p.edges);o.u8(p.pulse);o.u8(p.stay);
        for(const auto* v:{&p.at,&p.size,&p.ang}){o.f(v->x);o.f(v->y);o.f(v->z);}
        if(p.colored)for(double v:p.tint)o.f(v);else{for(int s:{16,8,0})o.f((p.rgb>>s&255)/255.);o.f(p.a);}
        o.f(p.spread.x);o.f(p.spread.y);o.f(p.spread.z);
        const bool on=!std::isnan(p.on),off=!std::isnan(p.off);
        auto show=p.show;
        auto color=p.color;
        if(show.empty()&&!p.raw){
            if(on){show.push_back({0,false});show.push_back({std::max(p.on,.001),true});}
            else if(off)show.push_back({0,true});
            if(off)show.push_back({p.off,false});
            if(color.empty()&&!p.model.empty()){
                const unsigned full=rgba(p.rgb,p.a),none=rgba(p.rgb,0);
                if(on&&p.fin>0){color.push_back({p.on,none});color.push_back({p.on+p.fin,full,false});}
                if(off&&p.fout>0){
                    if(color.empty())color.push_back({-1,full,false});
                    color.push_back({std::max(p.off-p.fout,on?p.on+p.fin+.01:0.),full});color.push_back({p.off,none,false});
                }
            }
        }
        o.i32(unsigned(show.size()));
        for(auto& k:show){o.i32(unsigned(p.raw?ms(k.beat):k.beat<=0?0:std::max(1,ms(k.beat))));o.u8(0);o.u8(k.runs);o.u8(k.there);}
        for(const auto* keys:{&p.move,&p.scale,&p.turn}){
            o.i32(unsigned(keys->size()));
            for(auto& k:*keys){o.i32(unsigned(ms(k.beat)));o.u8(k.again);o.u8(k.runs);o.f(k.v.x);o.f(k.v.y);o.f(k.v.z);}
        }
        o.i32(unsigned(color.size()));
        for(auto& k:color){o.i32(unsigned(ms(k.beat)));o.u8(k.again);o.u8(k.runs);o.i32(k.color);}
    }
};
}
