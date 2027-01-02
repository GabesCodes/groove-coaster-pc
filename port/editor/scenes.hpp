/**
 * @file
 * The stage of a song out of its sections: route, camera, colors and scenery. It is one ride without a cut. Everything lies along the route, so the
 * next area is seen coming while the last one is still there, things come and go on beats, and the colors flow into each other.
 */
#pragma once
#include "arcade.hpp"
#include "kits.hpp"
#include "letters.hpp"
#include "stage.hpp"
#include <set>
namespace editor {
/** Colors of a section. */
struct Palette {
    unsigned top,                      ///< Background above.
        bottom,                        ///< Background below.
        main,                          ///< Color of the larger things.
        light,                         ///< That of bright lines.
        other;                         ///< One that stands out from both.
};
inline constexpr Palette kColors[kPaletteCount]={
    {0x0846b8,0x0a1a70,0x3090ff,0xa0e0ff,0xffffff},{0x30127c,0x701c78,0xa850ff,0xff8ad0,0x60d0ff},{0x34126c,0x94401c,0xff7a50,0xffe0a0,0xff90b0},
    {0x005a64,0x003048,0x20d0a0,0xa0ffe0,0xffd060},{0x5a104c,0x862048,0xff60a0,0xffc0d8,0xffe0a0},{0x1c2834,0x323c48,0x90a0b0,0xffffff,0xffc060},
    {0x103a60,0x1c5070,0x60b0ff,0xd0f0ff,0xffffff},{0x083c2c,0x145a38,0x40d070,0xd0ff90,0xffe070},{0x6c0814,0x200406,0xff3a28,0xffb060,0xffe0c0},
    {0x241278,0x0c4460,0x7a80ff,0x80ffe8,0xff80e0},
    {0x3a0c78,0x120638,0xa040ff,0xffd24a,0x40f0d0},{0x6a0a5c,0x0c4030,0xff30b0,0x8cff3c,0xffe83c},{0x0e5a80,0xb8641c,0xffa838,0xffe8a8,0x38c8d8},{0x2c5c04,0x0c2410,0x9cff20,0xe8ff90,0xc050ff},{0x50040c,0x140208,0xe01828,0xffd8c0,0xff8c28},
    {0xff6ab0,0x5aa8f0,0xfff0f8,0xffe86a,0x6af0d0},{0x10206c,0x3c0c54,0xffc838,0xfff0c0,0xe83858},{0x6c2c10,0x3c1408,0xff8c28,0xffd070,0xd83820},{0x06283c,0x180434,0x00f0ff,0xff40c8,0xfff060},{0x30404c,0x101820,0xb8d0d8,0xf0ffff,0x90ffd8},
    {0x802050,0x381030,0xff9cc4,0xffe0ec,0xfff4b0},{0x080c28,0x020410,0x3858c0,0xa8c0ff,0xffe8a0},{0x6c4c08,0x241804,0xffc020,0xfff4b8,0xffffff},{0x0c4828,0x041c14,0x28c060,0xc8f868,0xffa030}};
/** Makes the stage. */
class Maker {
    Stage s;                           ///< What it becomes.
    const Song& song;                  ///< The song.
    std::vector<Pose> poses;           ///< Camera so far.
    std::vector<Stage::Flow> colors;   ///< Background so far.
    std::vector<Stage::Accent> accents; ///< Beats that light up.
    std::mt19937 dice;                 ///< Chance, the same for the same song.
    /** A section while it is made. */
    struct Area {
        Section what;                  ///< The section.
        double b0=0,b1=0;              ///< Its beats.
        Palette c{};                   ///< Its colors.
        bool last=false;               ///< Nothing follows.
        std::vector<std::array<double,2>> loops; ///< Circles of the route: beat and direction.
        double yaw=0;                  ///< Where "ahead" is in it.
        std::shared_ptr<const Arcade> src; ///< The arcade's stage that it goes through, or NULL.
        double from=0,turn=0;          ///< First beat of that stage, and how far it is turned.
        Vec there,here;                ///< Where the rider is at that beat, there and here.
        size_t p0=0,p1=0;              ///< Its objects.
        bool own()const{return src!=nullptr;} ///< It comes out of the arcade.
    };
    std::vector<Area> areas;           ///< All sections.
    double roll(double a,double b){return a+(b-a)*double(dice()&0xffffff)/0x1000000;}
    int pick(int n){return int(dice()%unsigned(n));}
    int sign(){return dice()&1?1:-1;}
    /** A place beside the route: to the right, up, and ahead. */
    Vec beside(double b,double side,double up=0,double ahead=0){const auto [y,l]=s.heading(b);(void)l;return s.at(b)+s.side(b)*side+Vec{0,up,0}+forward(y,0,ahead);}
    /** Speed of the rider in a section. */
    static double speed(const Area& a){if(a.what.scene>=SCENES)return 6.4+.8*a.what.energy;return a.what.scene==STILL_WATER?5.6+.5*a.what.energy:6.4+.8*a.what.energy;}

    // ---- Route and camera
    void wave(double beats,double v,double angle){s.go(beats,v,0,0,angle).go(beats,v,angle,0,-angle).go(beats,v,-angle,0,0);}
    void route(Area& a){
        const double v=speed(a);
        const int e=a.what.energy;
        const auto left=[&]{return a.b1-s.end();};
        const auto flat=[&](double beats){if(beats>.01)s.go(beats,v);};
        int dir=(a.what.seed&1)?1:-1;
        if(a.what.move>3){ride(a,dir);return;}
        if(a.what.scene==TOWER){                                       // up in circles, then up in waves
            const double lift=26+5*e;
            if(left()>=24){s.go(4,v,0,0,0,lift);const int rounds=left()>=40?2:1;for(int i=0;i<rounds;++i)s.go(8,v,0,lift,360*dir,lift);s.go(4,v,0,lift,0,0);}
            while(left()>=16){s.go(4,v,0,0,20*dir,45).go(4,v,20*dir,45,0,0);dir=-dir;}
            flat(left());
            return;
        }
        if(a.what.scene==RAINBOW_STAIRS){
            while(left()>=16){
                if(left()>=24)wave(8./3,v,30*dir);else flat(4);
                for(int i=0;i<4&&left()>=6;++i)s.go(1,v).go(1,v,0,84);
                flat(std::min(4.,left()));
                dir=-dir;
            }
            flat(left());
            return;
        }
        const bool narrow=a.what.scene==NIGHT_CITY;                    // the houses stand close
        const int move=narrow?std::min(a.what.move,2):a.what.move;
        while(left()>=8-.01){
            switch(move){
            case 0:s.go(4,v,0,0,(narrow?5:9)*dir).go(4,v,(narrow?5:9)*dir,0,0);break;
            case 1:if(narrow)s.go(3,v).go(1,v,30*dir).go(4,v);else{const double w=24+13*e;s.go(2,v,0,0,w*dir).go(4,v,w*dir,0,-w*dir).go(2,v,-w*dir,0,0);}break;
            case 2:if(narrow)s.go(3,v).go(1,v,45*dir).go(4,v);
                else if(e==2&&left()>=16){s.go(2,v).go(2,v,90*dir).go(2,v).go(2,v,-90*dir);}
                else s.go(2,v).go(2,v,(e?50:32)*dir).go(2,v).go(2,v,-(e?50:32)*dir);
                break;
            default:
                if(left()>=16-.01){a.loops.push_back({s.end(),double(dir)});s.go(8,v,0,0,360*dir);}
                s.go(2,v,0,0,28*dir).go(4,v,28*dir,0,-28*dir).go(2,v,-28*dir,0,0);
            }
            dir=-dir;
        }
        flat(left());
    }
    /** The livelier movements of the route. */
    void ride(Area& a,int dir){
        const double v=speed(a);
        const int e=a.what.energy;
        const auto left=[&]{return a.b1-s.end();};
        int move=a.what.move,round=0;
        while(left()>=8-.01){
            if(a.what.move==11){static constexpr int wild[]={7,6,10,4,9,5};move=wild[(a.what.seed+unsigned(round))%6];if((move==7||move==4||move==9)&&left()<16-.01)move=round%2?5:6;++round;}
            switch(move){
            case 4:{const double lift=22+6*e;s.go(2,v,0,0,0,lift).go(8,v,0,lift,360*dir,lift).go(2,v,0,lift,0,0);if(left()>=4)s.go(4,v,0,0,25*dir,0);s.go(std::min(4.,std::max(.25,std::min(left(),2.))),v,25*dir,0,0,0);break;}
            case 5:{const double h=26+9*e;s.go(2,v,0,0,0,h).go(2,v,0,h,0,0).go(2,v,0,0,0,-h).go(2,v,0,-h,0,0);break;}
            case 6:{const double w=48+10*e;for(int i=0;i<4;++i)s.go(2,v,(i%2?-w:w)*dir);break;}
            case 7:if(left()>=12-.01){s.go(2,v).go(8,v*1.05,0,0,7*dir,360).go(2,v,7*dir,0,0,0);}else s.go(8,v,0,0,360*dir);break; // over its own head
            case 8:{for(int i=0;i<4;++i)s.go(1,v).go(1,v,0,i%2==0||e<2?84:-84);break;}
            case 9:if(left()>=16-.01){s.go(8,v,0,0,360*dir).go(8,v,0,0,-360*dir);}else s.go(8,v,0,0,360*dir);break;
            case 10:{const double h=34+10*e;s.go(1,v,0,0,0,14).go(1,v,0,14,0,-h).go(3,v,0,-h).go(1,v,0,-h,0,0).go(2,v,20*dir,0,0,0);break;}
            default:s.go(8,v);
            }
            dir=-dir;
        }
        if(left()>.01)s.go(left(),v);
    }
    /** The route through a stage of the arcade. */
    void borrow(Area& a){
        const auto& r=a.src->s;
        a.there=r.at(a.from);a.here=s.path.back().second;
        // it begins in the direction in which the one before has ended
        Vec ahead=r.at(a.from+2)-a.there;
        ahead.y=0;
        double yaw=ahead.size()>1?std::atan2(ahead.x,ahead.z)/kDegree:0;
        if(ahead.size()<=1){Vec e,t;double roll=0;r.view(a.from,e,t,roll);yaw=std::atan2(t.x-e.x,t.z-e.z)/kDegree;}
        a.turn=s.base-yaw;
        const auto corner=[&](double b,const Vec& p){
            const auto q=a.here+turned(p-a.there,a.turn);
            const double from=s.path.back().first;
            if(b<=from+1e-6)return;
            const auto v=q-s.path.back().second;
            const double n=std::hypot(v.x,v.z);
            s.ways.push_back({from,n>1e-6?std::atan2(v.x,v.z)/kDegree:s.ways.empty()?s.base:s.ways.back()[1],v.size()>1e-6?std::asin(std::clamp(v.unit().y,-1.,1.))/kDegree:0});
            s.path.push_back({b,q});
        };
        for(auto& [b,p]:r.path)if(b>a.from+.01&&b<a.from+a.b1-a.b0-.01)corner(a.b0+b-a.from,p);
        corner(a.b1,r.at(a.from+a.b1-a.b0));
        const auto v=s.at(a.b1)-s.at(a.b1-1.5);
        if(std::hypot(v.x,v.z)>1)s.base=std::atan2(v.x,v.z)/kDegree;
    }
    void camera(const Area& a){
        static constexpr double high[SCENES]={110,116,138,110,112,114,122,116,118,118,120,112};
        if(a.what.camera>2){film(a);return;}
        const double d=(a.what.camera==0?31:a.what.camera==1?27:23.5)+(a.what.scene==STILL_WATER?1.5:0)+(a.what.scene==TOWER?1.5:0),p=a.what.scene<SCENES?high[a.what.scene]:114;
        int side=(a.what.seed>>1&1)?1:-1;
        const double swing=7+5*a.what.energy;
        const bool city=a.what.scene==NIGHT_CITY;
        for(double b=a.b0+1;b<a.b1-2;b+=8){
            const double long_=a.b1-b;
            if(std::any_of(a.loops.begin(),a.loops.end(),[&](auto& l){return b>l[0]-3&&b<l[0]+10;}))continue;
            const double roll=a.what.scene==RED_ALERT?5*side:0;
            poses.push_back({b+1,d,a.yaw+swing*.35*side,p-5,turned({0,0,5.5},a.yaw),roll});
            if(long_>7)poses.push_back({b+5,d-1,a.yaw+swing*side,p+(city?4:7),turned({0,0,a.what.camera==2?5.5:6},a.yaw),roll});
            side=-side;
        }
        for(auto& l:a.loops){poses.push_back({l[0]+.5,d+1,a.yaw,102,turned({0,0,2.5},a.yaw)});poses.push_back({l[0]+7,d+1,a.yaw,101,turned({0,0,2.5},a.yaw)});}
        if(a.last)leave(a);
    }
    /** The end is seen from above. */
    void leave(const Area& a){
        poses.push_back({a.b1+2,40,s.base,94,turned({0,0,2.5},s.base)});
        poses.push_back({a.b1+14,48,s.base,91,turned({0,0,1.5},s.base)});
    }
    /** The other ways to look at the rider. Every way keeps the pitch on the same side of straight down, or the picture would turn over. */
    void film(const Area& a){
        struct Look {double d,yaw,pitch;Vec off;double roll;};
        static constexpr auto look=[](int kind,int i,int side)->Look{
            switch(kind){
            case 3:return {27,i%2?-52.:-38.,i%2?128.:122.,{0,0,3.5},i%2?-4.:0.};
            case 4:return {27,i%2?52.:38.,i%2?128.:122.,{0,0,3.5},i%2?4.:0.};
            case 5:return {i%2?33.:29.,i%2?6.*side:0.,93,{0,0,3.5},0};
            case 6:return {i%2?25.:23.,9.*side,i%2?149.:144.,{0,1.5,6},0};
            case 7:return {27,-70+35.*(i%5),i%2?124.:116.,{0,0,3},0};
            case 8:return {26,10.*side,i%2?120.:113.,{0,0,5},13.*side};
            default:{static constexpr double yaw[]={0,-44,12,46,-10,-62,0,30},pitch[]={112,126,142,124,97,130,118,146},d[]={27,26,24,26,34,28,23,25},roll[]={0,-5,0,5,0,0,10,0};i&=7;return {d[i],yaw[i],pitch[i],{0,0,i==4?2.5:5},roll[i]};}
            }
        };
        int i=int(a.what.seed%8),side=(a.what.seed>>1&1)?1:-1;
        const double step=a.what.camera==9&&a.what.energy==2?4:a.what.camera==7?4:8;
        for(double b=a.b0+1;b<a.b1-1.9;b+=step,++i,side=-side){
            const auto l=look(a.what.camera,i,side);
            poses.push_back({b,l.d,a.yaw+l.yaw,l.pitch,turned(l.off,a.yaw),l.roll});
            if(step==8&&a.b1-b>6)poses.push_back({b+4,l.d+1,a.yaw+l.yaw*1.25,l.pitch+3,turned(l.off,a.yaw),l.roll*.6});
        }
        if(a.last)leave(a);
    }
    void color(const Area& a){
        static constexpr double bright[SCENES]={.32,.32,.3,.48,.62,1,.36,.95,1.1,.8,.95,.6};
        const int old=a.what.scene<SCENES?a.what.scene:-1;
        const Kit* kit=old<0?&kKits[std::min(a.what.scene-SCENES,kKitCount-1)]:nullptr;
        const double k=(kit?kit->bright:bright[a.what.scene])*(.8+.2*a.what.energy);
        const auto dim=[&](unsigned c,double f){unsigned o=0;for(int sh:{0,8,16})o|=unsigned(std::min(235.,(c>>sh&255)*f))<<sh;return o;};
        const auto top=dim(a.c.top,k),bottom=dim(a.c.bottom,k);
        const double beat=a.what.scene==STILL_WATER?0:.25+.3*a.what.energy;
        colors.push_back({a.b0+(a.b0>0?1.5:0),top,bottom,beat});
        if(a.b1-a.b0>8)colors.push_back({a.b1-2.5,dim(top,1.08),dim(bottom,.92),beat});
        if(a.b0>0&&a.what.energy)accents.push_back({a.b0,a.c.light,.2+.15*a.what.energy});
        static constexpr int kind[SCENES][2]={{0,0},{5,2},{0,0},{1,5},{4,3},{3,5},{4,4},{6,6},{5,3},{2,5},{3,3},{4,4}};
        const double strong=a.what.scene==STILL_WATER?.12:a.what.scene==RED_ALERT?.3:.14+.05*a.what.energy;
        const double half=a.b0+std::floor((a.b1-a.b0)/8)*4;
        const auto moving=[&](unsigned n){return a.what.pattern>=0?a.what.pattern:kit?kit->pattern[n%2]:kind[a.what.scene][n%2];};
        s.patterns.push_back({a.b0,moving(a.what.seed),Stage::rgba(a.c.main,a.what.pattern>0?strong+.05:strong)});
        if(a.b1-a.b0>=32)s.patterns.push_back({half,moving(a.what.seed+1),Stage::rgba(a.c.light,a.what.pattern>0?strong+.05:strong)});
        const Vec drift=a.what.scene==TOWER?Vec{0,-1,0}:a.what.scene==STILL_WATER?Vec{0,0,-.2}:Vec{0,0,-.4-.3*a.what.energy};
        s.sparks.push_back({a.b0,Stage::rgba(a.what.scene==STARFIELD?0xffffff:a.c.light,.35+.12*a.what.energy),1,drift,a.what.energy==2?.25:.5});
        s.fogs.push_back({a.b0+2,dim(a.c.bottom,k*.7),a.what.scene==NIGHT_CITY?.010:.007});
        if(a.b1-a.b0>8)s.fogs.push_back({a.b1-2,dim(a.c.bottom,k*.7),a.what.scene==NIGHT_CITY?.010:.007});
    }

    // ---- Scenery
    /** When something at a beat begins to show: always on a beat, and not long before its area. */
    double comes(const Area& a,double b,double lead=10)const{return std::max({0.,a.b0-9,std::round(b-lead)});}
    /** A flat thing that the rider goes through. */
    void ring(const Area& a,const char* model,double b,double size,unsigned rgb,double alpha=1,int dir=1,double period=8,bool edges=false,double lead=9){
        const auto [y,l]=s.heading(b);
        s.put({.model=model,.at=s.at(b),.size={size,size,size},.ang={y,l+90,0},.rgb=rgb,.a=alpha,.on=comes(a,b,lead),.off=b+(edges?.9:-.25),.fin=3,.fout=edges?.6:2.4,.edges=edges,.turn=Stage::spin(0,period,0,dir)});
    }
    /** A firework or something else that bursts on a beat. */
    void burst(const char* model,double b,const Vec& p,double size,unsigned rgb,double life=2){
        s.put({.model=model,.at=p,.size={size,size,size},.on=b,.off=b+life,.scale={{0,{.05,.05,.05},false},{b,{.05,.05,.05}},{b+.5,{.8,.8,.8}},{b+life,{1.1,1.1,1.1},false}},.color={{b,Stage::rgba(rgb)},{b+life,Stage::rgba(rgb,0),false}}});
    }
    /** What stands in the middle of a round of the route. */
    void middle(const Area& a,double b0,double dir,int kind){
        const double r=speed(a)*8/6.2831853;
        const auto m=s.at(b0)+turned({-dir*r,0,0},a.yaw);
        const double on=comes(a,b0),off=b0+11;
        const int d=dir>0?1:-1;
        const auto thing=[&](const char* model,double up,Vec size,unsigned rgb,double alpha,std::vector<Key> turn,bool edges=false,Vec ang={}){
            s.put({.model=model,.at=m+Vec{0,up,0},.size=size,.ang=ang,.rgb=rgb,.a=alpha,.on=on,.off=off,.fin=4,.fout=3,.edges=edges,.turn=std::move(turn)});};
        if(kind==0){
            const double z=(r-2.2)/100;
            thing("text_00",-2,{z,z,z},a.c.other,1,Stage::spin(0,16,0,d));
            thing("clock_01",-1.5,{1,.68,1},a.c.other,1,Stage::spin(0,16,2,-d),false,{0,-90,0});
            thing("clock_02",-1.5,{1,.68,1},a.c.other,1,Stage::tick(0,30,2,-d),false,{0,-90,0});
        }else if(kind==1){
            const double z=(r-2.2)/12.3;
            thing("obj_gear_02",-2.5,{z,z,z},mix(a.c.main,0,.45),1,Stage::tick(0,30,0,d));
            thing("obj_gear_02",-2.2,{z,z,z},a.c.light,1,Stage::tick(0,30,0,d),true);
        }else{
            thing("obj_bb_circle2",-2,{.95,.95,.95},a.c.main,.6,Stage::spin(0,8,0,d));
            thing("circle_08",-1.8,{.8,.8,.8},a.c.light,.9,Stage::spin(0,12,0,-d),true);
        }
        thing("obj_bb_circle1",-4,{1.4,1.4,1.4},a.c.main,.3,Stage::spin(0,8,0,-d));
        thing("circle_06",-2.5,{.5,.5,.5},a.c.light,.9,Stage::spin(0,4,0,d),true);
        burst("obj_fireworks06",b0+8,m+Vec{0,-1,0},1.1,a.c.light);
    }
    /** Whether something may stand beside the route here. */
    bool free(double b,const Vec& p,double room=6)const{return s.twist(b)<100&&!s.crossed(p,b,room);}
    /** Dust and streaks that go along with the rider. */
    void dust(const Area& a,double alpha){
        const double b0=std::max(0.,a.b0-2),b1=a.b1+4;
        const int q=s.carrier(b0,b1);
        const auto hue=[&](double k,double late){return std::vector<Tint>{{b0,Stage::rgba(a.c.light,0)},{b0+4,Stage::rgba(a.c.light,k)},{b1-5-late*.5,Stage::rgba(a.c.light,k)},{b1-1-late*.5,Stage::rgba(a.c.light,0),false}};};
        for(int i=0;i<3;++i)s.put({.model=i?"star_08":"tyw_obj_01",.at={roll(-8,8),-16.-6*i,10.+14*i},.size=Vec{1,1,1}*(1.1+.5*i),.ang={roll(0,360),0,0},.on=b0,.off=b1,.move={{b0,{0,0,30},true,true},{b0+6,{0,0,-30},false,true}},.color=hue(alpha,i),.parent=q});
        if(a.what.energy)for(int i=0;i<1+a.what.energy;++i)s.put({.model="tyw_obj_15",.at={double(sign())*(15+4*i),-5.-5*i,10},.size={.35,.35,3.2},.on=b0,.off=b1,.move={{b0,{0,0,60.+10*i},true,true},{b0+1.5+i*.5,{0,0,-60},false,true}},.color=hue(alpha*.65,i),.parent=q});
    }
    void starfield(const Area& a){
        dust(a,.8);
        for(double b=a.b0+2;b<a.b1+2;b+=8){const int e=sign();const auto p=beside(b,e*roll(15,20),roll(-14,-9),4);
            if(free(b,p,9))s.put({.model="tyw_obj_02",.at=p,.size=Vec{1,1,1}*roll(.9,1.4),.ang={roll(0,360),0,0},.rgb=a.c.light,.a=.6,.on=comes(a,b,9),.off=b+7,.fin=4,.fout=4,.edges=true,.turn=Stage::spin(0,40,0,e)});}
        for(double b=a.b0+6;b<a.b1;b+=16)ring(a,"obj_gs2_circle_02",b,2.1,a.c.main,.9,sign(),12,true);
        if(a.b1-a.b0>=16){const double b=a.b0+(a.b1-a.b0)/2;s.put({.model="denpa_flag_03",.at=beside(b,0,-34),.size={1.1,.9,1.1},.rgb=a.c.main,.a=.16,.on=comes(a,a.b0,4),.off=a.b1+4,.fin=8,.fout=6,.turn=Stage::spin(0,64)});}
    }
    void clockwork(const Area& a){
        const auto deep=mix(a.c.main,0,.55);
        for(double b=a.b0;b<a.b1+2;b+=2.1){
            const int e=sign();const double z=roll(.45,.85);const auto p=beside(b,e*(9+12*z),roll(-15,-9));
            if(!free(b,p,5+8*z))continue;
            const double on=comes(a,b,9);
            s.put({.model="obj_gear_02",.at=p,.rgb=pick(3)?pick(2)?a.c.main:deep:a.c.light,.on=on,.off=b+4,.fin=1,.edges=pick(3)==0,.scale=Stage::grow(on,z),.turn=Stage::tick(0,30,0,e)});
        }
        for(double b=a.b0;b<a.b1+2;b+=1.9){
            if(s.twist(b,2)>60)continue;
            const auto [y,l]=s.heading(b);
            s.put({.model="obj_track_01",.at=beside(b,0,-3.6),.size={.9,1,.34},.ang={y,l,0},.rgb=deep,.a=.85,.on=comes(a,b,10),.off=b+4,.fin=3,.fout=2,.edges=true});
        }
        const double m=a.b0+(a.b1-a.b0)/2;
        const auto p=beside(m,0,-24);
        const double on=comes(a,a.b0,2),off=a.b1+3;
        s.put({.model="text_00",.at=p,.size={.42,1,.42},.rgb=a.c.light,.a=.4,.on=on,.off=off,.fin=6,.fout=6,.turn=Stage::spin(0,64,0,-1)});
        s.put({.model="clock_01",.at=p+Vec{0,1,0},.size={1.6,3,1},.ang={0,-90,0},.rgb=a.c.light,.a=.45,.on=on,.off=off,.fin=6,.fout=6,.turn=Stage::spin(0,48,2,-1)});
        s.put({.model="clock_02",.at=p+Vec{0,1,0},.size={1.6,3,1},.ang={0,-90,0},.rgb=a.c.light,.a=.45,.on=on,.off=off,.fin=6,.fout=6,.turn=Stage::tick(0,30,2,-1)});
    }
    void city(const Area& a){
        const unsigned wall=mix(a.c.top,0x080c20,.72),line=mix(a.c.main,0x4058b0,.45),lamps[]={a.c.light,a.c.other,a.c.main,0xffc060};
        const auto rise=[](double b){return std::vector<Key>{{0,{1,.01,1},false},{b,{1,.01,1}},{b+.45,{1,1.1,1}},{b+.8,{1,1,1},false}};};
        const double v=speed(a),ground=-9;
        int e=1;
        for(double b=a.b0+1;b<a.b1+5;b+=9.5/v,e=-e){
            const double up=(a.b1-b<6?.35:1)*(b-a.b0<5?.6:1);            // lower where the area begins and ends
            const double w=roll(.62,.9),h=roll(.2,.52)*up,on=comes(a,b,11),off=b+5;
            const auto p=beside(b,e*roll(17.5,20),ground);
            const double y=s.heading(b).first;
            s.put({.model="bill_01",.at=p,.size={w,h,w},.ang={90.*e+y,0,0},.rgb=wall,.on=on,.off=off,.fin=1,.scale=rise(on)});
            s.put({.model="bill_01",.at=p,.size={w,h,w},.ang={90.*e+y,0,0},.rgb=line,.on=on,.off=off,.fin=1,.edges=true,.scale=rise(on)});
            s.put({.model="bill_02",.at=p,.size={w*1.03,h,w*1.03},.ang={90.*e+y,0,0},.rgb=lamps[pick(4)],.on=on+1,.off=off,.fin=.5}); // the lights go on a beat later
        }
        for(double b=a.b0+2;b<a.b1+4;b+=90/v){
            const auto p=beside(b,0,ground);const double y=s.heading(b).first;
            for(bool edge:{false,true})s.put({.model="obj_road_03",.at=p+Vec{0,edge?.1:0,0},.ang={y,0,0},.rgb=edge?mix(line,0xffffff,.1):mix(wall,a.c.top,.3),.on=comes(a,b,15),.off=b+12,.fin=5,.fout=4,.edges=edge});
        }
        for(double b=a.b0+3;b<a.b1+2;b+=18/v,e=-e)s.put({.model="obj_solid_24",.at=beside(b,e*10.5,ground),.size={1.3,1,1.3},.ang={e<0?0.:180.,0,0},.rgb=a.c.light,.a=.8,.on=comes(a,b,9),.off=b+4,.fin=1});
        for(double b=a.b0+8,n=0;b<a.b1-2;b+=a.what.energy==2?4:8,++n)ring(a,int(n)%2?"obj_gs2_circle_02":"circle_06",b,int(n)%2?2.2:2.5,lamps[int(n)%3],.95,int(n)%2?1:-1,16,true,10);
        if(a.what.seed%3==0){const double b0=comes(a,a.b0,2);const int q=s.carrier(b0,a.b1+6);for(int i=0;i<5;++i)s.put({.model="obj_rain_01",.at={roll(-12,12),4.+i%2*8,-4.+i*9},.size={2,1.4,2},.rgb=a.c.light,.a=.3,.on=b0+i,.off=a.b1+5-i*.5,.fin=5,.fout=5,.move={{b0,{0,16,0},true,true},{b0+1,{0,-16,0},false,true}},.parent=q});}
    }
    void gears(const Area& a){
        const auto deep=mix(a.c.main,0,.6);
        const double v=speed(a);
        int e=1;
        for(double b=a.b0+2;b<a.b1+2;b+=4,e=-e){                         // large ones that mesh, one on each side in turn
            const double z=roll(1.05,1.35),r=12.3*z;
            const auto p=beside(b,e*(r+2.6),-1.4);
            const double on=comes(a,b,11),off=b+7;
            if(free(b,p,r+1)){
                s.put({.model="obj_gear_02",.at=p,.size={z,z,z},.rgb=deep,.on=on,.off=off,.fin=4,.fout=3,.turn=Stage::tick(0,30,0,e)});
                s.put({.model="obj_gear_02",.at=p+Vec{0,.3,0},.size={z,z,z},.rgb=a.c.main,.on=on,.off=off,.fin=4,.fout=3,.edges=true,.turn=Stage::tick(0,30,0,e)});
                s.put({.model="circle_06",.at=p+Vec{0,.5,0},.size={.62,.62,.62},.rgb=a.c.light,.a=.4,.on=on,.off=off,.fin=4,.fout=3,.turn=Stage::spin(0,8,0,-e)});
                if(pick(2)){
                    s.put({.model="text_00",.at=p+Vec{0,.7,0},.size={.085,1,.085},.rgb=a.c.other,.a=.9,.on=on,.off=off,.fin=4,.fout=3});
                    s.put({.model="clock_01",.at=p+Vec{0,.9,0},.size={.8,.62,1},.ang={0,-90,0},.rgb=a.c.other,.on=on,.off=off,.fin=4,.fout=3,.turn=Stage::spin(0,32,2)});
                    s.put({.model="clock_02",.at=p+Vec{0,.9,0},.size={.8,.62,1},.ang={0,-90,0},.rgb=a.c.other,.on=on,.off=off,.fin=4,.fout=3,.turn=Stage::tick(0,30,2)});
                }
            }
            s.put({.model="obj_gear_02",.at=beside(b,-e*roll(6,20),roll(-26,-17)),.size=Vec{1,1,1}*roll(1.1,1.8),.rgb=mix(deep,0,.4),.on=on,.off=off,.fin=5,.fout=4,.turn=Stage::spin(0,24,0,e)});
        }
        (void)v;
    }
    void tower(const Area& a){
        int i=0;
        for(double b=a.b0+2;b<a.b1+1;b+=1.5,++i){
            if(s.twist(b,2)>70){                                        // in the rounds the rings lie flat around the middle
                if(i%2==0)s.put({.model=i%4?"obj_bb_circle2":"circle_08",.at=beside(b,0,-4),.size=Vec{1,1,1}*(i%4?1.1:.95),.rgb=i%4?a.c.main:a.c.light,.a=i%4?.35:.75,.on=comes(a,b,10),.off=b+5,.fin=4,.fout=3,.edges=i%4==0,.turn=Stage::spin(0,8+i%3*4,0,i%4?1:-1)});
                continue;
            }
            ring(a,i%2?"obj_bb_circle1":"circle_08",b,i%2?1.95:1.75,i%2?a.c.main:a.c.light,i%2?.85:.5,i%2?1:-1,6,i%2||i%3==0,10);
        }
        for(double b=a.b0;b<a.b1;b+=a.what.energy==2?2:4){const int e=sign();s.put({.model=pick(2)?"thunder_01_a":"thunder_01_b",.at=beside(b+1,e*13,-4,8),.size={2.2,1,2.6},.ang={roll(-30,30),0,0},.on=b,.off=b+.9,.color={{b,0xffffffff},{b+.9,Stage::rgba(a.c.main,0),false}}});}
        dust(a,.4);
    }
    void gate(const Area& a){
        for(double b=a.b0+2;b<a.b1+.5;b+=4){                             // every ring comes on a beat
            if(s.twist(b,2)>110)continue;
            ring(a,"obj_bb_circle2",b,2.15,a.c.main,.5,1,8);
            ring(a,"circle_08",b+.4,1.8,a.c.light,1,-1,6,true);
            if(a.what.energy)ring(a,"ring_02",b+.2,4.9,0xffffff,.4,1,8);
        }
        int i=0;
        for(double b=a.b0+1;b<a.b1+2;b+=a.what.energy==2?1.05:1.6,++i){
            const int e=i%2?1:-1;const auto p=beside(b,e*roll(8.5,15),roll(-9,-2));
            if(!free(b,p))continue;
            const double on=std::max(0.,std::max(a.b0-6,std::round((b-8)*2)/2)),z=roll(.9,2.2);
            s.put({.model="obj_letter_"+std::to_string(pick(10))+"_01",.at=p,.size={1,1,1},.ang={roll(-15,15),0,0},.rgb=a.c.light,.a=.75,.on=on,.off=b+3,.fin=.5,.edges=i%3==0,.scale=Stage::grow(on,z)});
        }
        dust(a,.7);
    }
    void water(const Area& a){
        int i=0;
        for(double b=a.b0-2;b<a.b1+.5;b+=1,++i){                         // a ring spreads for every beat, under the place where the rider is then
            if(b<0)continue;
            const double z=(1+.5*(i%4==0))*7.5;
            s.put({.model="hamon",.at=beside(b+.5,i%2*roll(-3,3),-7),.on=b,.off=b+4,.scale={{0,{.1,.1,.1},false},{b,{.3,.3,.3}},{b+4,{z,z,z},false}},.color={{b,Stage::rgba(a.c.light,.9)},{b+4,Stage::rgba(a.c.main,0),false}}});
        }
        for(double b=a.b0+2,n=0;b<a.b1+2;b+=4,++n){const int e=int(n)%2?1:-1;const auto p=beside(b,e*15,-10,6);
            if(free(b,p,9))s.put({.model="tyw_obj_02",.at=p,.size={1.2,1.2,1.2},.ang={n*50,0,0},.rgb=a.c.main,.a=.6,.on=comes(a,b,8),.off=b+7,.fin=4,.fout=4,.edges=true,.turn=Stage::spin(0,48,0,e)});}
        for(double b=a.b0+3;b<a.b1;b+=5){const auto p=beside(b,sign()*roll(8,12),-6,2);const double on=comes(a,b,7);
            if(free(b,p))s.put({.model="obj_letter_"+std::to_string(pick(10))+"_01",.at=p,.size={2.6,2.6,2.6},.ang={roll(-10,10),0,0},.rgb=a.c.light,.a=.4,.on=on,.off=b+5,.fin=4,.fout=4,.edges=pick(2)==0,.move={{on,{0,2,0}},{b+5,{0,-8,0},false}}});}
    }
    void alert(const Area& a){
        const double b0=comes(a,a.b0,5),b1=a.b1+3;
        const int q=s.carrier(b0,b1);
        for(int i=0;i<3;++i)s.put({.model="denpa_flag_03",.at={0,-26.-i,6},.size={.9,1,.9},.rgb=mix(a.c.top,0,.45+.15*i),.a=.8,.on=b0+i,.off=b1-.5,.fin=5,.fout=3,.edges=i==2,.turn=Stage::spin(0,16+8*i,0,i%2?1:-1),.parent=q});
        int i=0;
        for(double b=a.b0+1;b<a.b1+2;b+=a.what.energy==2?1.45:2.2,++i){  // one set after the other switches on
            const int e=i%2?1:-1;const double z=roll(1.1,1.7),on=comes(a,b,8),off=b+4,y=roll(-25,25);
            const auto p=beside(b,e*roll(12,17),roll(-8,-2),3);
            if(!free(b,p))continue;
            s.put({.model="tv_02",.at=p,.size={1,1,1},.ang={y,-63,0},.rgb=mix(a.c.top,0,.8),.on=on,.off=off,.fin=.4,.scale=Stage::grow(on,z)});
            s.put({.model="tv_02",.at=p,.size={1,1,1},.ang={y,-63,0},.rgb=a.c.light,.on=on,.off=off,.fin=.4,.edges=true,.scale=Stage::grow(on,z)});
            std::vector<Seen> blink{{0,false}};
            for(int w=0;w<int((off-on-1)*2);++w)blink.push_back({on+1+.5*w,(w+i)%4!=3});
            blink.push_back({off,false});
            s.put({.model="obj_letter_"+std::to_string(pick(10))+"_01",.at=p+forward(y,117,.95*z)+forward(y,27,-.8*z),.size=Vec{1,1,1}*(.8*z),.ang={y,27,0},.rgb=a.c.other,.show=blink});
        }
        for(double b=a.b0+2;b<a.b1;b+=8)s.put({.model="toho_caution_mark",.at=beside(b,0,-12,6),.size={1.5,1.5,1.5},.rgb=a.c.main,.a=.5,.on=comes(a,b,8),.off=b+5,.fin=3,.fout=3,.edges=pick(2)==0,.turn=Stage::tick(0,60,0,1,2)});
        for(double b=a.b0;b<a.b1-2;b+=4){const int e=sign();s.put({.model="aou_crack_01",.at=beside(b+3,e*12,-11,-6),.size={.9,1,1.3},.ang={e*roll(10,35),0,0},.rgb=a.c.main,.on=b,.off=b+9,.fin=.2,.fout=3,.scale={{0,{.01,1,.01},false},{b,{.01,1,.01}},{b+.5,{1,1,1},false}}});}
    }
    void sky(const Area& a){
        for(double b=a.b0;b<a.b1+4;b+=1.35){const double on=comes(a,b,10);const int e=sign();
            s.put({.model="lov_cloud_01",.at=beside(b,roll(-30,30),roll(-32,-18),roll(0,14)),.size=Vec{1,1,1}*roll(1.6,3),.rgb=mix(a.c.light,pick(2)?a.c.main:a.c.other,roll(.1,.6)),.a=roll(.2,.4),.on=on,.off=b+7,.fin=3,.fout=4,.move={{on,{}},{b+7,{double(e*6),0,0},false}}});}
        const double b0=comes(a,a.b0,2),b1=a.b1+4;
        if(a.b1-a.b0>=16){const int q=s.carrier(b0,b1);
            s.put({.model="denpa_moon_01",.at={0,-34,58},.size={4,4,4},.rgb=mix(a.c.light,a.c.main,.4),.a=.5,.on=b0,.off=b1-1,.fin=8,.fout=5,.move={{b0,{0,-14,24}},{b0+14,{},false}},.parent=q});
            s.put({.model="denpa_flag_03",.at={0,-35,58},.size={1.7,1.7,1.7},.rgb=a.c.light,.a=.12,.on=b0+2,.off=b1,.fin=8,.fout=5,.turn=Stage::spin(0,32),.parent=q});}
        for(double b=a.b0+2;b<a.b1+.5;b+=8)if(s.twist(b,2)<110){ring(a,"obj_bb_circle2",b,2.15,a.c.main,.38,1,8);ring(a,"circle_08",b+.4,1.8,a.c.light,.9,-1,6,true);}
        if(a.what.energy==2)for(double b=a.b0;b<a.b1;b+=4){const int e=sign();burst(pick(2)?"obj_fireworks06":"obj_fireworks01",b,beside(b+1,e*11,-6,7),.9,pick(2)?a.c.light:a.c.other);}
        dust(a,.35);
    }
    void butterflies(const Area& a){
        for(double b=a.b0;b<a.b1+3;b+=a.what.energy==2?.9:1.3){
            const int e=sign();const auto p=beside(b,e*roll(7.5,13),roll(-7,-2));
            if(!free(b,p,4))continue;
            const double g=roll(-40,40),on=comes(a,b,8),off=b+4,v=roll(.6,1.05);
            const auto hue=mix(pick(2)?a.c.light:a.c.main,pick(3)?a.c.light:a.c.other,roll(0,1));
            for(int m:{1,-1})s.put({.model="butterfly_01",.at=p,.size={v*m*.9,v,v},.ang={g,0,0},.rgb=hue,.a=.9,.on=on,.off=off,.fin=3,.move={{on,{}},{off,{e*6.,4,10},false}},.turn={{0,{0,0,-60.*m},true,true},{.5,{0,0,55.*m},true,true},{1,{0,0,-60.*m},false,true}}});
        }
        for(double b=a.b0+3,n=0;b<a.b1+2;b+=6,++n){const auto p=beside(b,sign()*16,-12,8);if(free(b,p,9))s.put({.model="tyw_obj_02",.at=p,.ang={roll(0,360),0,0},.rgb=a.c.light,.a=.65,.on=comes(a,b,9),.off=b+6,.fin=4,.fout=3,.edges=true,.turn=Stage::spin(0,32)});}
        for(double b=a.b0+4;b<a.b1;b+=8)ring(a,"obj_gs2_circle_02",b,2.1,a.c.light,.8,1,12,true);
        dust(a,.5);
    }
    void stairs(const Area& a){
        static constexpr unsigned rainbow[]={0xff6080,0xffa060,0xffe070,0x80f0a0,0x70c8ff,0xb090ff};
        int k=0;
        for(double b=a.b0;b<a.b1-1;b+=2,++k){                            // a flash and a color for each step
            const auto h=mix(rainbow[k%6],a.c.light,.15);
            for(int e:{-1,1})s.put({.model=k%2?"thunder_01_a":"thunder_01_b",.at=beside(b+1,e*9,-5,9),.size={2.6,1,3},.ang={e*12.,0,0},.on=b,.off=b+1.5,.color={{b,0xffffffff},{b+1.5,Stage::rgba(h,0),false}}});
            for(int e:{-1,1}){const auto p=beside(b+1,e*19,-12-3*(k%2),8);if(free(b,p))s.put({.model="solid_03_00_a",.at=p,.size={.9,.9,.9},.ang={k*20.,0,0},.rgb=h,.a=.55,.on=comes(a,b,6),.off=b+5,.fin=2,.fout=2,.turn=Stage::spin(0,8,0,e)});}
            if(k%2)ring(a,"circle_06",b+1,2,mix(h,0xffffff,.5),.85,1,8,true,8);
        }
        dust(a,.5);
    }
    void finale(const Area& a){
        gate(a);
        for(double b=a.b0;b<a.b1;b+=2){const int e=int(b/2)%2?1:-1;burst(int(b/2)%4==0?"obj_fireworks06":pick(2)?"obj_fireworks01":"obj_fireworks03",b,beside(b+1,e*roll(10,13),-6,roll(5,11)),roll(.8,1.05),pick(3)?a.c.light:a.c.other);}
    }
    /** What is there when the music is over. */
    void close(const Area& a){
        const double hit=a.b1;
        const auto m=s.at(hit+1)+turned({0,-6,10},s.base);
        const std::vector<Key> up{{0,{.35,.35,.35},false},{hit-9,{.35,.35,.35}},{hit-.5,{.5,.5,.5}},{hit+.35,{1.08,1.08,1.08}},{hit+.8,{1,1,1},false}},low{{0,{0,-14,0},false},{hit-.5,{0,-14,0}},{hit+.35,{},false}};
        s.put({.model="obj_bb_circle2",.at=m+Vec{0,-3,0},.size={1.5,1.5,1.5},.rgb=a.c.main,.a=.7,.on=std::max(0.,hit-9),.fin=6,.stay=true,.move=low,.scale=up,.turn=Stage::spin(0,32)});
        s.put({.model="circle_08",.at=m,.size={1.2,1.2,1.2},.rgb=a.c.light,.on=std::max(0.,hit-9),.fin=6,.edges=true,.stay=true,.move=low,.scale=up,.turn=Stage::spin(0,24,0,-1)});
        for(int i=0;i<3;++i)burst("obj_fireworks06",hit+i,m+Vec{(i-1)*12.,0,4.+6*(i%2)},1.3,i%2?0xffffff:a.c.light,3);
    }
    // ---- Objects of the library
    /** The three directions of something that is turned, as the engine turns it: its right, its top and its front. */
    static std::array<Vec,3> axes(const Vec& ang){
        const double a=ang.x*kDegree/2,b=-ang.y*kDegree/2,c=ang.z*kDegree/2,ca=std::cos(a),sa=std::sin(a),cb=std::cos(b),sb=std::sin(b),cc=std::cos(c),sc=std::sin(c);
        const double w=cc*cb*ca+sc*sb*sa,x=cc*sb*ca+sc*cb*sa,y=cc*cb*sa-sc*sb*ca,z=sc*cb*ca-cc*sb*sa;
        return {{{1-2*(y*y+z*z),2*(x*y+z*w),2*(x*z-y*w)},{2*(x*y-z*w),1-2*(x*x+z*z),2*(y*z+x*w)},{2*(x*z+y*w),2*(y*z-x*w),1-2*(x*x+y*y)}}};
    }
    /** The angles that turn something so that its front and top point there. */
    static Vec angles(const Vec& front,const Vec& top){
        const auto f=front.unit();
        Vec a{std::atan2(f.x,f.z)/kDegree,std::asin(std::clamp(f.y,-1.,1.))/kDegree,0};
        const auto q=axes(a);
        a.z=std::atan2(-top.dot(q[0]),top.dot(q[1]))/kDegree;
        return a;
    }
    unsigned hue(const Palette& c,int role,int count){
        static constexpr unsigned rainbow[]={0xff6080,0xffa060,0xffe070,0x80f0a0,0x70c8ff,0xb090ff};
        switch(role){case 0:return c.main;case 1:return c.light;case 2:return c.other;case 3:return mix(c.main,0x04040c,.6);case 4:return 0xffffff;default:return rainbow[unsigned(count)%6];}
    }
    /** How one object is placed. */
    struct Put {
        Vec at,                        ///< Its middle.
            ang;                       ///< How it is turned.
        double size=6;                 ///< Its largest side.
        Vec stretch{1,1,1};            ///< More in one direction.
        unsigned rgb=0xffffff;
        double a=1,on=0,off=0,fin=3,fout=2.5;
        int motion=0,lines=0,sign=1;
        int parent=-1;
        std::vector<Key> move;
        bool foot=false;               ///< #at is where it stands.
    };
    /** Writes a text in the plane of something flat: its middle is at the middle of the object, `q.size` is the height of a letter. */
    void write(const std::string& text,const Put& q,double lean=.12){
        std::vector<std::u32string> rows(1);
        for(char32_t c:lettersOf(text))if(c==U'|')rows.push_back({});else rows.back()+=c;
        const double k=q.size/6,thick=.95;
        const auto ax=axes(q.ang);
        const int square=findObject("Square");
        const auto& o=kObjects[size_t(square)];
        for(size_t r=0;r<rows.size();++r){
            const double wide=double(rows[r].size())*5.2-1.2,y0=(double(rows.size()-1)*.5-double(r))*7.6-3;
            for(size_t i=0;i<rows[r].size();++i)for(auto& t:strokesOf(rows[r][i])){
                const double x0=double(i)*5.2-wide/2,ax_=x0+t.x0+lean*t.y0,ay=y0+t.y0,bx=x0+t.x1+lean*t.y1,by=y0+t.y1;
                const double dx=bx-ax_,dy=by-ay,all=std::hypot(dx,dy),fat=all<1.2&&all>.1&&by<ay&&t.x0>4?thick*.62:thick,len=all+(fat<thick?0:fat*.92);
                // the front of a flat one is its top, and its right is the left of the picture
                const auto front=ax[2]*(dy/std::max(1e-6,std::hypot(dx,dy)))-ax[0]*(dx/std::max(1e-6,std::hypot(dx,dy)));
                const auto at=q.at-ax[0]*((ax_+bx)/2*k)+ax[2]*((ay+by)/2*k);
                const auto ext=o.extent();
                s.put({.model=o.models,.at=at,.size={fat*k/ext.x,1,len*k/ext.z},.ang=angles(front,ax[1]),.rgb=q.rgb,.a=q.a,.on=q.on,.off=q.off,.fin=q.fin,.fout=q.fout,.edges=q.lines==1,.move=q.move,.parent=q.parent});
            }
        }
    }
    /** Places an object of the library. */
    void place(int number,const Put& q){
        if(number<0||q.off<=q.on)return;
        const auto& o=kObjects[number];
        if(const auto* t=o.text()){
            auto z=q;
            z.size=q.size*6/o.most();
            if(q.parent<0&&q.motion){                                  // the whole word moves
                const auto turn=q.motion==1?Stage::spin(0,16,0,q.sign):q.motion==2?Stage::tick(0,30,0,q.sign):q.motion==4?std::vector<Key>{{0,{-10.*q.sign,0,0},true,true},{1,{10.*q.sign,0,0},true,true},{2,{-10.*q.sign,0,0},false,true}}:std::vector<Key>{};
                z.parent=s.put({.at=q.at,.ang=q.ang,.move=q.move,.turn=turn});z.at={};z.ang={};z.move.clear();
            }
            write(t,z);
            return;
        }
        const double k=q.size/o.most();
        const Vec size=Vec{k*q.stretch.x,k*q.stretch.y,k*q.stretch.z};
        Vec middle=(o.lo+o.hi)*.5;
        if(q.foot)middle.y=o.lo.y;
        const auto ax=axes(q.ang);
        const Vec by{middle.x*size.x,middle.y*size.y,middle.z*size.z};
        const auto shift=ax[0]*by.x+ax[1]*by.y+ax[2]*by.z;
        std::vector<std::string> parts;
        for(const char* p=o.models;*p;){const char* e=p;while(*e&&*e!=' ')++e;parts.emplace_back(p,e);p=*e?e+1:e;}
        for(auto& name:parts)std::replace(name.begin(),name.end(),'~',' ');
        if(number==digits){parts={parts[size_t(pick(10))]};}
        const bool lines=q.lines==1||q.lines==3||(q.lines==0&&o.lines),solid=q.lines==2||q.lines==3||(q.lines==0&&!o.lines);
        const auto [turn,scale]=[&]{
            std::pair<std::vector<Key>,std::vector<Key>> out;
            const int axis=o.flat()?0:o.upright()?2:0;
            if(q.motion==1)out.first=Stage::spin(0,o.flat()||o.upright()?12:16,axis,q.sign);
            if(q.motion==2)out.first=Stage::tick(0,30,axis,q.sign);
            if(q.motion==3){const double b=std::max(0.,std::ceil(q.on+q.fin*.5));out.second={{0,{.01,.01,.01},false},{b,{.01,.01,.01}},{b+.45,{1.14,1.14,1.14}},{b+.8,{1,1,1},false}};}
            if(q.motion==4){Vec w;(axis==0&&!o.flat()?w.z:o.flat()?w.x:w.z)=14.*q.sign;out.first={{0,w*-1,true,true},{1,w,true,true},{2,w*-1,false,true}};}
            return out;
        }();
        // what turns around its middle needs one that carries it when the middle of its model is elsewhere
        int carrier=q.parent;
        Vec at=q.at-shift,ang=q.ang;
        auto move=q.move;
        auto turns=turn,scales=scale;
        if(q.parent<0&&(!turn.empty()||!scale.empty())&&shift.size()>q.size*.12&&!q.foot){
            carrier=s.put({.at=q.at,.ang=q.ang,.move=move,.scale=scales,.turn=turns});
            at=by*-1;ang={};move.clear();turns.clear();scales.clear();
        }
        int n=0;
        for(auto& m:parts)for(int line=0;line<2;++line){
            if(line?!lines:!solid)continue;
            unsigned c=q.rgb;
            if(line&&solid)c=mix(c,0xffffff,.45);
            else if(solid&&lines)c=mix(c,0x04040c,.45);
            if(n&&parts.size()==2&&!line)c=mix(c,0xffffff,.5);
            if(parts.size()==3&&o.group==18)c=n?mix(q.rgb,0x04040c,.25):mix(q.rgb,0xffffff,.88); // a card is light, its sign is not
            s.put({.model=m,.at=at,.size=size,.ang=ang,.rgb=c,.a=q.a,.on=q.on,.off=q.off,.fin=q.fin,.fout=q.fout,.edges=line==1,.move=move,.scale=scales,.turn=turns,.parent=carrier});
            ++n;
        }
    }
    const int digits=findObject("Light digits 0 to 9");
    /** Whether there is room beside the route, also in its curves. */
    bool clear(double b,const Vec& p,double room)const{
        for(double t=std::max(0.,b-10);t<b+10;t+=.5)if(std::abs(t-b)>.9){const auto q=s.at(t)-p;if(std::abs(q.y)<14&&std::hypot(q.x,q.z)<room)return false;}
        return true;
    }
    /** What stands in the middle of a round in a scenery of the library: its own objects. */
    void hub(const Area& a,double b0,double dir){
        const double r=speed(a)*8/6.2831853;
        const auto m=s.at(b0)+turned({-dir*r,0,0},a.yaw);
        const auto& k=kKits[std::clamp(a.what.scene-SCENES,0,kKitCount-1)];
        int big=-1,small_=-1,c0=0,c1=1;
        for(auto& p:k.ply)if(p.way>=0){
            const int n=findObject(p.object);
            if(n<0)continue;
            if(big<0&&kObjects[n].flat()&&kObjects[n].group!=4&&p.way!=BACKDROP){big=n;c0=p.color;}
            else if(small_<0&&p.way!=BACKDROP&&p.way!=FLOOR&&p.way!=ALONG&&p.way!=FALLING&&kObjects[n].group!=kTunnelGroup){small_=n;c1=p.color;}
        }
        Put q;
        q.on=comes(a,b0,8);q.off=b0+11;q.fin=4;q.fout=3;q.motion=1;q.sign=dir>0?1:-1;
        if(big>=0){q.at=m+Vec{0,-4,0};q.size=2*r-4;q.rgb=hue(a.c,c0,0);q.a=.85;q.lines=0;place(big,q);}
        if(small_>=0){
            const int c=s.put({.at=m+Vec{0,-1.5,0},.turn=Stage::spin(0,16,0,dir>0?-1:1)});
            for(int i=0;i<6;++i){Put z;z.parent=c;z.at={std::sin(i*60*kDegree)*r*.62,0,std::cos(i*60*kDegree)*r*.62};z.ang={i*60.,kObjects[small_].upright()?-60.:0.,0};z.size=r*.42;z.rgb=hue(a.c,c1,i);z.on=q.on;z.off=q.off;z.fin=4;z.fout=3;place(small_,z);}
        }
    }
    /** Places one kind of object along a section. */
    void spread(const Area& a,int way,int number,double size,double rate,int color,int motion,int lines,double alpha){
        if(number<0)return;
        const auto& o=kObjects[number];
        const double v=speed(a),pace=std::max(.1,rate),yaw0=a.yaw;
        int n=0;
        Put q;
        q.size=size;q.a=alpha;q.motion=motion;q.lines=lines;
        const auto show=[&](double b,double lead,double after){q.on=comes(a,b,lead);q.off=b+after;};
        switch(way){
        case BESIDE:case AVENUE:{
            int e=(a.what.seed&1)?1:-1;
            const double step=4/pace;
            const auto ext=o.extent();
            const double k=size/o.most(),half=std::max(ext.x,o.flat()?0:ext.z)*k/2;
            for(double b=a.b0+step/2;b<a.b1+2.5;b+=step,e=-e,++n){
                for(int both=0;both<(way==AVENUE?2:1);++both){
                    const int side=both?-e:e;
                    const double out=half+(way==AVENUE?8.5:7.5+roll(0,3.5));
                    q.sign=side;q.rgb=hue(a.c,color,n);
                    const double y=s.heading(b).first;
                    if(o.flat()){q.at=beside(b,side*out,-6+(way==AVENUE?0:roll(-2,1)),3);q.ang={y+side*roll(0,8),roll(28,44),0};q.foot=false;}
                    else if(o.upright()){q.at=beside(b,side*out,-6,3);q.ang={y,-roll(40,54),0};q.foot=false;}
                    else{q.at=beside(b,side*out,-12,3);q.ang={y+(side>0?180:0),0,0};q.foot=true;}
                    if(!clear(b,q.at,half+3))continue;
                    show(b,10,5);place(number,q);
                }
            }
            break;
        }
        case GROUND:
            for(double b=a.b0+.5*4/pace;b<a.b1+2;b+=4/pace,++n){
                q.sign=sign();q.rgb=hue(a.c,color,n);
                q.at=beside(b,roll(-16,16),-size*.25-roll(11,20),roll(0,6));q.ang={o.flat()?roll(-35,35)+s.heading(b).first:roll(0,360),o.flat()?roll(-8,14):roll(-20,20),0};
                show(b,10,6);place(number,q);
            }
            break;
        case FLOATING:{
            int e=sign();
            for(double b=a.b0+.3*4/pace;b<a.b1+2;b+=4/pace,e=-e,++n){
                q.sign=e;q.rgb=hue(a.c,color,n);
                q.at=beside(b,e*(size*.5+roll(6.5,14)),roll(-9,1),roll(0,4));
                q.ang={s.heading(b).first+roll(-25,25),o.flat()?roll(5,40):o.upright()?-roll(30,60):roll(-25,25),0};
                if(!clear(b,q.at,size*.5+2.5))continue;
                show(b,9,4.5);place(number,q);
            }
            break;
        }
        case THROUGH:{
            const bool tunnel=o.extent().z>o.most()*(o.group==kTunnelGroup?.05:.35);
            const double step=std::max(tunnel?2.:3.,4/pace);
            for(double b=a.b0+step;b<a.b1+.5;b+=step,++n){
                const auto [y,l]=s.heading(b);
                if(s.twist(b,2)>(tunnel?140:150))continue;
                q.sign=n%2?1:-1;q.rgb=hue(a.c,color,n);q.at=s.at(b);
                if(o.flat()){q.ang={y,l+90,0};q.off=b-.2;q.fout=2.2;}
                else{q.ang={y,l,0};q.off=b+step*.5+.5;q.fout=1.5;if(number==gateway)q.at.y+=size*.02;}
                if(tunnel&&!o.flat()){const auto ext=o.extent();const double wide=(size+34)/std::max(ext.x,ext.y),k=size/o.most();q.a=alpha*(o.lines||lines==1?.75:.4);q.stretch={wide/k,wide/k,step*v*1.02/ext.z/k};q.motion=motion==1?0:motion;if(motion==1){q.ang.z=double(n%12)*30;}}
                q.on=comes(a,b,9);q.fin=3.5;place(number,q);
            }
            break;
        }
        case FLOOR:{                                                       // tiles of one grid, as far as somebody can see them from the route
            std::set<std::pair<int,int>> have;
            const auto ext=o.extent();
            const bool stands=o.upright();                                 // what stands upright is laid down
            const double deep=stands?ext.y:ext.z,k=size/std::max(ext.x,deep),w=std::max(ext.x*k,size*.12),l=std::max(deep*k,size*.12);
            q.size=k*o.most();
            const auto zero=s.at(a.b0);
            for(double b=a.b0;b<a.b1+3;b+=.5){
                const auto here=turned(s.at(b)+forward(s.heading(b).first,0,6)-zero,-a.yaw);
                for(int x=int(std::floor((here.x-19)/w+.5));x<=int(std::floor((here.x+19)/w+.5));++x)for(int z=int(std::floor((here.z-14)/l+.5));z<=int(std::floor((here.z+20)/l+.5));++z){
                    if(!have.insert({x,z}).second)continue;
                    q.rgb=hue(a.c,color,n++);q.ang={a.yaw,stands?90.:0.,0};q.at=zero+turned({x*w,0,z*l},a.yaw);q.at.y=s.at(b).y-13;q.motion=0;
                    q.on=comes(a,b,9);q.off=b+size/v+5;q.fin=3.5;q.fout=3;place(number,q);
                }
            }
            break;
        }
        case ALONG:{
            const auto ext=o.extent();
            const double k=size/std::max(ext.x,1e-3),length=std::max(ext.z*k,.5),step=std::clamp(length/v,.5,1.5);
            q.size=k*o.most();q.motion=0;
            for(double b=a.b0;b<a.b1+.1;b+=step,++n){
                const auto p0=s.at(b),d=s.at(b+step)-p0;                // from where it begins to where the next one does
                if(d.size()<.1)continue;
                const double y=std::atan2(d.x,d.z)/kDegree,l=std::asin(std::clamp(d.unit().y,-1.,1.))/kDegree;
                q.stretch={1,1,d.size()*1.03/length};q.rgb=hue(a.c,color,n);q.ang={y,l,0};q.at=p0+d*.5+Vec{0,-4.2,0};q.foot=!o.flat();
                if(q.foot)q.at.y-=ext.y*k+.8;
                q.on=comes(a,b,10);q.off=b+4;q.fin=3;place(number,q);
            }
            break;
        }
        case BACKDROP:{
            const double b0=comes(a,a.b0,3),b1=a.b1+4;
            const int c=s.carrier(b0,b1);
            s.props[size_t(c)].ang={yaw0,0,0};
            const int many=std::clamp(int(std::lround(rate)),1,3);
            for(int i=0;i<many;++i){
                q.parent=c;q.rgb=hue(a.c,color,i);q.sign=i%2?-1:1;
                q.at={many>1?(i-(many-1)*.5)*size*.8:0,-30.-5*i-(o.flat()?0:size*.2),34+8.*i};q.ang=o.flat()?Vec{0,14,0}:o.upright()?Vec{0,-62,0}:Vec{0,o.lines&&o.extent().y>o.most()*.4?0.:-28.,0};
                q.on=b0;q.off=b1;q.fin=7;q.fout=5;
                Put w=q;
                if(motion){                                            // what hangs on another one turns around itself
                    w.parent=c;
                }
                place(number,w);
            }
            break;
        }
        case FALLING:{
            const double b0=comes(a,a.b0,2),b1=a.b1+3;
            const int c=s.carrier(b0,b1),many=std::clamp(int(std::lround(pace*(size>12?1.4:3))),2,26);
            s.props[size_t(c)].ang={yaw0,0,0};
            for(int i=0;i<many;++i){
                const double t=size>12?roll(1.4,2.2):roll(3.2,6),x=roll(-15,15),wind=roll(-6,6),z=size>12?roll(-6,10):roll(-4,8);
                q.parent=c;q.rgb=hue(a.c,color,i);q.sign=i%2?1:-1;q.at={x,size>12?-5:-3+roll(-4,4),z};q.ang={roll(0,360)*(o.flat()&&size>12?0:1),o.flat()?roll(-30,40):roll(-30,30),0};
                q.move={{b0-t*roll(0,1)-t,{-wind,9,26},true,true},{b0-t*roll(0,1),{wind,-9,-26},false,true}};
                q.move[1].beat=q.move[0].beat+t;
                q.on=b0;q.off=b1-.1*i;q.fin=3;q.fout=3;place(number,q);
            }
            break;
        }
        case FLYING:{
            int e=sign();
            const bool wing=number==wings;
            for(double b=a.b0+.3*4/pace;b<a.b1+2;b+=4/pace,e=-e,++n){
                const double on=comes(a,b,9),off=b+4,x=e*(size*.5+roll(7,13)),y=roll(-9,-2),turn=roll(-25,25);
                q.at=beside(b,x,y,2);
                if(!clear(b,q.at,size*.4+2))continue;
                q.sign=e;q.rgb=hue(a.c,color,n);q.ang={s.heading(b).first+turn,o.flat()?roll(5,30):0,0};
                const auto way_=turned({e*-7.,roll(-1,3),roll(8,18)},s.heading(b).first);
                q.move={{on,way_*-1},{off,way_,false}};q.on=on;q.off=off;q.fin=2.5;q.fout=2;
                (void)wing;
                place(number,q);
            }
            break;
        }
        case POPPING:{
            const double step=std::max(.5,std::round(8/pace)/2);
            int e=sign();
            for(double b=a.b0;b<a.b1;b+=step,e=-e,++n){
                const double life=o.group==12?.9:2;
                q.rgb=hue(a.c,color,n);q.at=beside(b+1,e*(size*.35+roll(5,11)),-7+roll(-3,2),roll(3,11));q.ang={s.heading(b).first+roll(-30,30),o.flat()?roll(0,25):0,0};
                if(!clear(b+1,q.at,size*.25+1))continue;
                Put w=q;w.on=b;w.off=b+life;w.fin=.01;w.fout=life*.8;w.motion=0;
                const size_t from=s.props.size();
                place(number,w);
                if(life>1)for(size_t i=from;i<s.props.size();++i)if(!s.props[i].model.empty())s.props[i].scale={{0,{.05,.05,.05},false},{b,{.05,.05,.05}},{b+.45,{.85,.85,.85}},{b+life,{1.1,1.1,1.1},false}};
            }
            break;
        }
        case UNDERNEATH:{
            const int many=std::max(1,int(std::lround((a.b1-a.b0)/12)));
            for(int i=0;i<many;++i){
                const double b=a.b0+(a.b1-a.b0)*(i+.5)/many;
                q.rgb=hue(a.c,color,i);q.sign=i%2?-1:1;q.at=beside(b,0,-24-size*.1);q.ang={s.heading(b).first,0,0};q.on=comes(a,b,11);q.off=b+8;q.fin=5;q.fout=4;place(number,q);
            }
            break;
        }
        }
    }
    const int gateway=findObject("Shrine gate"),wings=findObject("Butterfly wing, veined");
    /** A scenery out of the library. */
    void kit(const Area& a){
        const auto& k=kKits[std::clamp(a.what.scene-SCENES,0,kKitCount-1)];
        const double more=a.what.energy==0?.7:a.what.energy==1?1:1.35;
        for(auto& p:k.ply)if(p.way>=0)spread(a,p.way,findObject(p.object),p.size,p.way==THROUGH||p.way==BACKDROP||p.way==UNDERNEATH||p.way==FLOOR||p.way==ALONG?p.rate:p.rate*more,p.color,p.motion,p.lines,p.alpha);
        if(a.what.energy)dust(a,.25+.15*a.what.energy);
    }
    /** What somebody has added to a section. */
    void added(const Area& a){
        static constexpr double usual[WAYS]={9,9,11,4.5,28,42,46,2.6,6,14,44,10},size[5]={.45,.7,1,1.45,2.1},rate[WAYS]={1.3,1.3,2,2,.5,1,1,4,1.5,2,1,1},amount[3]={.5,1,2};
        for(auto& l:a.what.extra)if(l.way>=0&&l.way<WAYS){
            const int n=std::clamp(l.size,0,4);
            double z=usual[l.way]*size[n];
            if(l.way==THROUGH)z=26+3.*n;                               // never so small that it covers the notes
            spread(a,l.way,findObject(l.object),z,rate[l.way]*amount[std::clamp(l.amount,0,2)],l.color,l.motion,l.lines,l.way==UNDERNEATH||l.way==BACKDROP?.5:1);
        }
    }
    // ---- Out of the arcade
    /** Gives a color of the arcade the place that it has in the palette: dark stays dark, the two strongest tones become the main and the accent color. */
    static unsigned tinted(unsigned rgb,const Palette& c,double tone){
        const double r=(rgb>>16&255)/255.,g=(rgb>>8&255)/255.,b=(rgb&255)/255.,hi=std::max({r,g,b}),lo=std::min({r,g,b});
        if(hi<.02)return rgb;
        const double strength=(hi-lo)/hi;
        double h=0;
        if(hi>lo)h=hi==r?std::fmod((g-b)/(hi-lo)+6,6.):hi==g?(b-r)/(hi-lo)+2:(r-g)/(hi-lo)+4;
        const double away=std::abs(std::remainder(h-tone,6.));
        const unsigned to=strength<.18?mix(c.light,0xffffff,.4):away<1?c.main:away<2?c.light:c.other;
        const double top=std::max({(to>>16&255)/255.,(to>>8&255)/255.,(to&255)/255.,.01});
        return mix(0,to,std::min(1.,hi/top));
    }
    /** The strongest tone of a stage, 0 to 6 around the circle of colors. */
    static double toneOf(const Stage& r,double from,double to){
        double x=0,y=0;
        for(auto& k:r.backs)if(k.beat>=from-8&&k.beat<=to)for(unsigned c:{k.tl,k.bl}){
            const double R=(c>>24&255),G=(c>>16&255),B=(c>>8&255),hi=std::max({R,G,B}),lo=std::min({R,G,B});
            if(hi<=lo)continue;
            const double h=(hi==R?std::fmod((G-B)/(hi-lo)+6,6.):hi==G?(B-R)/(hi-lo)+2:(R-G)/(hi-lo)+4)*kPi3;
            x+=std::cos(h)*(hi-lo);y+=std::sin(h)*(hi-lo);
        }
        return std::fmod(std::atan2(y,x)/kPi3+6,6.);
    }
    static constexpr double kPi3=3.14159265358979323846/3;
    unsigned recolor(const Area& a,unsigned rgba,double tone)const{return a.what.tinted?tinted(rgba>>8,a.c,tone)<<8|(rgba&255):rgba;}
    /** The background of a stage at a beat. */
    static Stage::Back backAt(const std::vector<Stage::Back>& k,double b){
        if(k.empty())return {b,255,255,255,255};
        const auto it=std::upper_bound(k.begin(),k.end(),b+1e-9,[](double x,auto& q){return x<q.beat;});
        const size_t i=it==k.begin()?0:size_t(it-k.begin())-1;
        auto q=k[i];
        if(q.runs&&i+1<k.size()&&b>q.beat&&k[i+1].beat>q.beat){
            const double t=(b-q.beat)/(k[i+1].beat-q.beat);
            const auto blend=[&](unsigned x,unsigned y){return mix(x>>8,y>>8,t)<<8|unsigned(std::lround((x&255)+(double(y&255)-(x&255))*t));};
            const auto& z=k[i+1];
            q.tl=blend(q.tl,z.tl);q.tr=blend(q.tr,z.tr);q.bl=blend(q.bl,z.bl);q.br=blend(q.br,z.br);
            for(size_t m=0;m<5;++m)q.more[m]=blend(q.more[m],z.more[m]);
        }
        q.beat=b;
        return q;
    }
    /** Colors, patterns, sparks and fog of a passage of the arcade. */
    void paintLike(Area& a){
        const auto& r=a.src->s;
        const double to=a.from+a.b1-a.b0,tone=toneOf(r,a.from,to),by=a.b0-a.from;
        const auto at=[&](double b){return [&]{auto q=backAt(r.backs,b);for(auto* c:{&q.tl,&q.tr,&q.bl,&q.br})*c=recolor(a,*c,tone);for(auto& c:q.more)c=recolor(a,c,tone);q.beat=b+by;return q;}();};
        const auto first=at(a.from+1),last=at(to-.5);
        colors.push_back({a.b0+.5,first.tl>>8,first.bl>>8,0});colors.push_back({a.b1-1,last.tl>>8,last.bl>>8,0});
        const double in=a.b0>0&&a.what.enter==FLOW?1.5:0;
        std::vector<Stage::Back> mine{at(a.from+in)};
        for(auto& k:r.backs)if(k.beat>a.from+in+.01&&k.beat<to-.5)mine.push_back(at(k.beat));
        for(size_t i=1;i<mine.size();++i)mine[i].runs=backAt(r.backs,mine[i].beat-by).runs;
        auto end=at(to-.5);end.runs=true;mine.push_back(end);
        borrowed.push_back({a.b0+in-.9,a.b1-.45,std::move(mine)});
        const auto state=[&](auto& all,auto add){
            for(size_t i=0;i<all.size();++i){
                if(all[i].beat>=to-.01)break;
                if(i+1<all.size()&&all[i+1].beat<=a.from+.01)continue;
                auto q=all[i];q.beat=std::max(a.b0,all[i].beat+by);add(q);
            }
        };
        if(a.what.pattern<0)state(r.patterns,[&](auto q){q.rgba=recolor(a,q.rgba,tone);s.patterns.push_back(q);});
        else s.patterns.push_back({a.b0,a.what.pattern,Stage::rgba(a.what.tinted?a.c.main:0xffffff,.24)});
        state(r.sparks,[&](auto q){q.rgba=recolor(a,q.rgba,tone);q.speed=turned(q.speed,a.turn);s.sparks.push_back(q);});
        state(r.fogs,[&](auto q){if(q.density>0)q.rgb=recolor(a,q.rgb<<8|255,tone)>>8;q.ahead=8;s.fogs.push_back(q);});
    }
    struct Borrowed {double from,to;std::vector<Stage::Back> keys;};
    std::vector<Borrowed> borrowed;    ///< Backgrounds that take the place of the flow.
    /** The objects of a passage of the arcade. */
    void furnish(const Area& a){
        const auto& src=*a.src;
        const auto& r=src.s;
        const double to=a.from+a.b1-a.b0,by=a.b0-a.from,tone=toneOf(r,a.from,to);
        const bool hard=a.what.enter!=FLOW&&a.b0>0;
        const double in0=a.b0<=0?0:hard?a.b0-.02:std::max(0.,a.b0-7),in1=a.b0<=0?.5:hard?a.b0:a.b0-1,out0=a.last?a.b1+1:hardAfter(a)?a.b1-.05:a.b1-.5,out1=a.last?a.b1+6:hardAfter(a)?a.b1:a.b1+4;
        // how strongly everything shows, over time
        const auto there=[&](double b){return std::clamp(std::min(b<in1?(b-in0)/std::max(.01,in1-in0):1,b>out0?1-(b-out0)/std::max(.01,out1-out0):1),0.,1.);};
        const std::vector<Tint> veil{{in0,0xffffff00},{in1,0xffffffff,false},{out0,0xffffffff},{out1,0xffffff00,false}};
        const int root=s.put({.at=a.here,.ang={a.turn,0,0},.color=veil});
        std::vector<int> made(r.props.size(),-1);
        const auto wanted=[&](size_t i){
            const auto& q=src.info[i];
            return q.off>a.from-.2&&q.on<to+2;
        };
        const auto later=[&](Prop p){
            for(auto* keys:{&p.move,&p.scale,&p.turn})for(auto& k:*keys)k.beat+=by;
            for(auto& k:p.show)k.beat+=by;
            for(auto& k:p.color){k.beat+=by;k.color=recolor(a,k.color,tone);}
            if(a.what.tinted){
                const auto c=p.tint;
                const auto n=[&](size_t i){return unsigned(std::lround(std::clamp(c[i],0.,1.)*255));};
                const unsigned t=tinted(n(0)<<16|n(1)<<8|n(2),a.c,tone);
                p.tint={(t>>16&255)/255.,(t>>8&255)/255.,(t&255)/255.,c[3]};
            }
            return p;
        };
        const auto carry=[&](size_t i){                                 // one that others hang on: turned itself, and faded by its own color
            if(made[i]>=0)return made[i];
            auto p=later(r.props[i]);
            p.model.clear();p.parent=-1;
            p.at=a.here+turned(p.at-a.there,a.turn);p.ang.x+=a.turn;
            for(auto& k:p.move)k.v=turned(k.v,a.turn);
            const auto color=[&](double b)->unsigned{                     // as the engine does it, without repetitions
                const auto& k=p.color;
                if(k.empty()||b<k[0].beat){unsigned c=0;for(size_t n=0;n<4;++n)c=c<<8|unsigned(std::lround(std::clamp(p.tint[n],0.,1.)*255));return c;}
                size_t n=k.size()-1;
                while(n&&k[n].beat>b)--n;
                unsigned c=k[n].color;
                if(k[n].runs&&n+1<k.size()&&k[n+1].beat>k[n].beat){const double t=(b-k[n].beat)/(k[n+1].beat-k[n].beat);c=mix(c>>8,k[n+1].color>>8,t)<<8|unsigned(std::lround((c&255)+(double(k[n+1].color&255)-(c&255))*t));}
                return c;
            };
            std::vector<double> times{in0,in1,out0,out1};
            for(auto& k:p.color)if(k.beat>in0&&k.beat<out1)times.push_back(k.beat);
            std::sort(times.begin(),times.end());
            std::vector<Tint> keys;
            for(double b:times){const unsigned c=color(b);keys.push_back({b,(c&0xffffff00)|unsigned(std::lround((c&255)*there(b)))});}
            keys.back().runs=false;
            p.color=keys;
            return made[i]=s.put(std::move(p));
        };
        for(size_t i=0;i<r.props.size();++i){
            const auto& p=r.props[i];
            if(p.model.empty()||!wanted(i))continue;
            if(p.parent>=0&&size_t(p.parent)<r.props.size()){const int c=carry(size_t(p.parent));auto q=later(p);q.parent=c;s.put(std::move(q));continue;}
            const auto& q=src.info[i];
            if(p.move.empty()&&a.b0>0){                                // it may belong to what comes before or after
                const auto away=[&](double b0,double b1){double d=1e9;for(double b=std::max({b0,0.,q.on-2});b<=std::min(b1,q.off+2);b+=.5)d=std::min(d,(r.at(b)-p.at).size());return d;};
                const double here=away(a.from-1,to+1);
                if(here>45&&(away(a.from-24,a.from-1)<here*.5||away(to+1,to+24)<here*.5))continue;
            }
            auto n=later(p);
            n.at=n.at-a.there;n.parent=root;
            s.put(std::move(n));
        }
    }
    bool hardAfter(const Area& a)const{for(auto& x:areas)if(x.b0==a.b1&&x.b0>a.b0)return x.what.enter!=FLOW;return false;}
    // ---- The camera over borders
    /** Where the camera is, as seen from the rider. */
    struct View {Vec off;double d=27,yaw=0,pitch=60,roll=0;};
    static View viewOf(const Vec& eye,const Vec& target,const Vec& rider,double roll){
        const auto arm=eye-target;
        const double d=std::max(.01,arm.size());
        return {target-rider,d,std::atan2(arm.x,arm.z)/kDegree,std::asin(std::clamp(arm.y/d,-1.,1.))/kDegree,roll};
    }
    /** A part of the song with one kind of camera. */
    struct Run {double b0=0,b1=0;const Area* a=nullptr;std::vector<CamKey> keys;double soft=2;};
    View viewIn(const Run& r,double b)const{
        Vec e,t;
        double roll_=0;
        if(r.a){
            const double q=b-r.a->b0+r.a->from;
            r.a->src->s.view(q,e,t,roll_);
            const auto there=r.a->src->s.at(q);
            auto v=viewOf(e,t,there,roll_);
            if(v.pitch>89.9){v.yaw=180;v.pitch=89.95;}                 // straight down the game has a direction of its own for up, which does not turn along
            v.off=turned(v.off,r.a->turn);v.yaw+=r.a->turn;
            return v;
        }
        Stage w;
        w.path=s.path;w.cams=r.keys;
        w.view(b,e,t,roll_);
        return viewOf(e,t,s.at(b),roll_);
    }
    static CamKey keyOf(double b,const View& v){return {b,0,2,{v.d,v.yaw,v.pitch,v.off.x,v.off.y,v.off.z},1,{0,0,0,0,0,0,v.roll},true};}
    /**
     * The same view can be written with two pairs of angles, over the top and from behind, and the game runs from number to number. So neighbors have to be written in
     * the same way, or the picture would turn over between them.
     */
    void steady(){
        const auto near_to=[](CamKey k,const CamKey& to){
            const auto cost=[&](double yaw,double pitch){return std::abs(pitch-to.a[2])+.5*std::abs(yaw-to.a[1]);};
            const double y1=to.a[1]+std::remainder(k.a[1]-to.a[1],360.),p1=k.a[2],y2=to.a[1]+std::remainder(k.a[1]+180-to.a[1],360.),p2=180-k.a[2];
            const bool other=cost(y2,p2)<cost(y1,p1);
            k.a[1]=other?y2:y1;k.a[2]=other?p2:p1;
            return k;
        };
        std::vector<CamKey> out;
        for(auto& k:s.cams){
            if(!out.empty()&&out.back().blend==2&&out.back().mode==0&&k.mode==0){
                if(k.level)k=near_to(k,out.back());
                else if(out.back().level){auto q=near_to(out.back(),k);if(std::abs(q.a[2]-out.back().a[2])>1e-6||std::abs(q.a[1]-out.back().a[1])>1e-6)out.push_back(q);}
            }
            out.push_back(k);
        }
        s.cams=std::move(out);
    }
    static View between(const View& a,View b,double t){
        b.yaw=a.yaw+std::remainder(b.yaw-a.yaw,360.);
        const auto f=[&](double x,double y){return x+(y-x)*t;};
        return {a.off+(b.off-a.off)*t,f(a.d,b.d),f(a.yaw,b.yaw),f(a.pitch,b.pitch),f(a.roll,b.roll)};
    }
    /** Joins the cameras of all parts into one. */
    void join(std::vector<Run>& runs){
        s.cams.clear();
        double yaw=0;
        bool any=false;
        const auto sample=[&](double b,View v,int blend=2){if(any)v.yaw=yaw+std::remainder(v.yaw-yaw,360.);yaw=v.yaw;any=true;auto k=keyOf(b,v);k.blend=blend;s.cams.push_back(k);};
        for(size_t i=0;i<runs.size();++i){
            auto& r=runs[i];
            const double from=i?r.b0+r.soft:r.b0,to=i+1<runs.size()?std::max(from,r.b1-runs[i+1].soft):r.b1;
            if(r.a){
                sample(from,viewIn(r,from));
                const auto& src=r.a->src->s;
                const double by=r.a->b0-r.a->from;
                bool first=true;
                for(size_t n=0;n<src.cams.size();++n){
                    auto k=src.cams[n];
                    const double b=k.beat+by;
                    if(b<=from+.02||b>=to-.02)continue;
                    if(first){sample(b-.005,viewIn(r,b-.005));first=false;}
                    k.beat=b;k.a[1]+=r.a->turn;
                    if(std::abs(k.a[2]-90)<.03)k.a[2]=90.05;
                    const auto off=turned({k.a[3],k.a[4],k.a[5]},r.a->turn),t=r.a->here+turned(Vec{k.b[0],k.b[1],k.b[2]}-r.a->there,r.a->turn),e=r.a->here+turned(Vec{k.b[3],k.b[4],k.b[5]}-r.a->there,r.a->turn);
                    k.a[3]=off.x;k.a[4]=off.y;k.a[5]=off.z;k.b={t.x,t.y,t.z,e.x,e.y,e.z,k.b[6]};
                    s.cams.push_back(k);
                }
                // the last key of the passage must not run on to one that lies behind it
                if(!first){const double last=s.cams.back().beat;if(s.cams.back().blend&&to-last>.05){s.cams.pop_back();const double step=.25;for(double b=last;b<to-.01;b+=step)sample(b,viewIn(r,b));}}
                sample(to,viewIn(r,to));
            }else{
                sample(from,viewIn(r,from),0);
                for(auto& k:r.keys)if(k.beat>=from-1e-6&&k.beat<=to+1e-6)s.cams.push_back(k);
                sample(to,viewIn(r,to));
            }
            if(i+1<runs.size()){
                const auto& n=runs[i+1];
                const double b=r.b1,w=n.soft;
                if(w<.05){s.cams.back().blend=0;continue;}
                for(double t=.25;t<2*w-.01;t+=.25){const double u=t/(2*w),q=u*u*(3-2*u);sample(b-w+t,between(viewIn(r,b-w+t),viewIn(n,b-w+t),q));}
            }
        }
        std::stable_sort(s.cams.begin(),s.cams.end(),[](auto& a,auto& b){return a.beat<b.beat;});
    }
    /** Whether a slide of any difficulty is close to a beat. */
    bool slideNear(double b,double room)const{for(auto& all:song.notes)for(auto& n:all)if((n.kind=='S'||n.kind=='D'||n.kind=='V')&&std::abs(double(n.at)/kBeat-b)<room)return true;return false;}
    /**
     * Cuts of the arcade's cameras that fall on a slide of the player's own notes. Slides are judged by the picture at the moment of the press, so the picture must not turn
     * just then: such a cut comes a little later.
     */
    void calm(){
        for(size_t i=1;i<s.cams.size();++i){
            const double b=s.cams[i].beat;
            if(s.cams[i-1].blend||!slideNear(b,.34))continue;
            Vec a0,r0,u0,a1,r1,u1;
            s.basis(b-.01,a0,r0,u0);s.basis(b+.01,a1,r1,u1);
            if(r0.dot(r1)>.97&&u0.dot(u1)>.97)continue;                // the picture does not turn
            double to=0;
            for(double x=b+.05;x<=b+1.5&&!to;x+=.05)if(!slideNear(x,.34))to=x;
            if(!to)continue;
            size_t last=i;
            while(last+1<s.cams.size()&&s.cams[last+1].beat<=to)++last;
            auto k=s.cams[last];
            if(k.blend==2&&(k.mode==1||k.mode==3))continue;
            Vec e,t;
            double roll_=0;
            s.view(to,e,t,roll_);
            if(k.blend==2&&last+1<s.cams.size()){const auto& n=s.cams[last+1];const double q=(to-k.beat)/(n.beat-k.beat);for(size_t x=0;x<6;++x)k.a[x]+=(n.a[x]-k.a[x])*q;for(size_t x=0;x<7;++x)k.b[x]+=(n.b[x]-k.b[x])*q;}
            else if(k.blend==1)k=keyOf(to,viewOf(e,t,s.at(to),roll_)),k.blend=1;
            else if(k.mode==1||k.mode==3){k.mode=k.mode==1?4:5;k.b={t.x,t.y,t.z,e.x,e.y,e.z,k.b[6]};}
            k.beat=to;
            s.cams.erase(s.cams.begin()+ptrdiff_t(i),s.cams.begin()+ptrdiff_t(last)+1);
            s.cams.insert(s.cams.begin()+ptrdiff_t(i),k);
        }
    }
    /** Changes the camera for a while: the function gets how far that while is, 0 to 1, and the view. */
    void bend(double b0,double b1,const std::function<void(double,View&)>& f){
        std::vector<CamKey> mine;
        double yaw=0;
        for(double b=b0;b<=b1+1e-6;b+=.125){
            Vec e,t;
            double r=0;
            s.view(b,e,t,r);
            auto v=viewOf(e,t,s.at(b),r);
            f((b-b0)/(b1-b0),v);
            if(!mine.empty())v.yaw=yaw+std::remainder(v.yaw-yaw,360.);
            yaw=v.yaw;mine.push_back(keyOf(b,v));
        }
        if(mine.size()<2)return;
        const size_t own=mine.size();
        Vec e,t;
        double r=0;
        s.view(b1+.01,e,t,r);
        auto after=keyOf(b1+.01,viewOf(e,t,s.at(b1+.01),r));
        const auto it=std::upper_bound(s.cams.begin(),s.cams.end(),b1+.01,[](double x,auto& c){return x<c.beat;});
        if(it!=s.cams.begin()){                                        // from here it goes on as before, number by number
            const auto next=it;
            if(next!=s.cams.end()&&std::prev(next)->blend){for(double b=b1+.25;b<next->beat-.01&&b<b1+40;b+=.25){s.view(b,e,t,r);mine.push_back(keyOf(b,viewOf(e,t,s.at(b),r)));}}
            else{auto k=*std::prev(next);k.beat=b1+.02;mine.push_back(k);}
        }
        mine.insert(mine.begin()+ptrdiff_t(own),after);
        const double last=mine.back().beat;
        std::erase_if(s.cams,[&](auto& c){return c.beat>=b0-1e-6&&c.beat<=last+1e-6;});
        s.cams.insert(s.cams.end(),mine.begin(),mine.end());
        std::stable_sort(s.cams.begin(),s.cams.end(),[](auto& a,auto& b){return a.beat<b.beat;});
    }
    // ---- Effects
    /** The background lights up in a color, or goes out, and comes back. */
    void light(double b,double len,unsigned rgb,double strength,bool holds=false){
        const auto was=backAt(s.backs,b-.04);
        auto after=backAt(s.backs,b+len);
        const auto it=std::upper_bound(s.backs.begin(),s.backs.end(),b+len,[](double x,auto& k){return x<k.beat;});
        after.runs=it==s.backs.begin()||std::prev(it)->runs;
        auto top=backAt(s.backs,b);
        for(auto* c:{&top.tl,&top.tr,&top.bl,&top.br})*c=mix(*c>>8,rgb,strength)<<8|255;
        for(auto& c:top.more)c=mix(c>>8,rgb,strength)<<8|(c&255);
        std::erase_if(s.backs,[&](auto& k){return k.beat>b-.045&&k.beat<=b+len;});
        top.beat=b;top.runs=true;top.pulse=false;
        auto w=was;w.runs=true;
        std::vector<Stage::Back> add{w,top};
        if(holds){auto t=top;t.beat=b+len-.06;add.push_back(t);}
        add.push_back(after);
        s.backs.insert(s.backs.end(),add.begin(),add.end());
        std::stable_sort(s.backs.begin(),s.backs.end(),[](auto& x,auto& y){return x.beat<y.beat;});
    }
    /** Fog for a while. What was there before comes back. */
    void haze(double b,double len,unsigned rgb,double density){
        std::stable_sort(s.fogs.begin(),s.fogs.end(),[](auto& x,auto& y){return x.beat<y.beat;});
        const auto at=[&](double t){
            const auto it=std::upper_bound(s.fogs.begin(),s.fogs.end(),t,[](double x,auto& k){return x<k.beat;});
            auto q=it==s.fogs.begin()?Stage::Fog{0,0,0}:*std::prev(it);
            if(it!=s.fogs.begin()&&it!=s.fogs.end()&&q.runs&&it->beat>q.beat){const double u=(t-q.beat)/(it->beat-q.beat);q.rgb=mix(q.rgb,it->rgb,u);q.density+=(it->density-q.density)*u;}
            q.beat=t;
            return q;
        };
        const auto before=at(b-.05),after=at(b+len+.05);
        std::erase_if(s.fogs,[&](auto& k){return k.beat>b-.06&&k.beat<b+len+.06;});
        for(auto q:{before,Stage::Fog{b,rgb,density},Stage::Fog{b+len,rgb,density},after})s.fogs.push_back(q);
        std::stable_sort(s.fogs.begin(),s.fogs.end(),[](auto& x,auto& y){return x.beat<y.beat;});
    }
    /** A place on the picture: to the right, up, and behind the rider, and how something has to be turned to face the camera there. */
    struct Spot {Vec at,ang,ahead,right,up;};
    Spot spot(double b,double x,double y,double behind,double spin=0,bool middle=false)const{
        Spot o;
        s.basis(b,o.ahead,o.right,o.up);
        o.at=s.at(b);
        if(middle){Vec eye,t;double r=0;s.view(b,eye,t,r);o.at=eye+o.ahead*(o.at-eye).dot(o.ahead);} // of the picture, not of the rider
        o.at=o.at+o.right*x+o.up*y+o.ahead*behind;
        const auto top=spin!=0?around(o.up,o.ahead,spin):o.up;
        o.ang=angles(top,o.ahead*-1);                                  // flat ones lie with their top ahead and face upwards
        return o;
    }
    /** How far the camera is away, against its usual distance. What has to look the same everywhere is made larger by that. */
    double reach(double b)const{Vec a,r,u,e,t;double q=0;s.basis(b,a,r,u);s.view(b,e,t,q);return std::clamp(std::abs((s.at(b)-e).dot(a))/27,.35,2.5);}
    /** Keys by which a carrier keeps its place on the picture, and faces the camera however that turns. */
    struct Hold {
        Vec at;                        ///< Where it begins.
        std::vector<Key> move,turn;
        bool stands=false;             ///< Its front shows to the camera. Else its top does, and its front is up on the picture, as flat ones lie.
        /** How something that hangs on it has to be turned to be seen from the front. */
        Vec ang(bool flat)const{return flat==!stands?Vec{}:flat?angles({0,1,0},{0,0,1}):angles({0,1,0},{0,0,1});}
    };
    Hold follow(double b,double len,double x,double y,double behind,double spin,bool middle)const{
        Hold h;
        Vec a,r,u,was;
        s.basis(b+len*.4,a,r,u);
        h.stands=std::abs(a.y)<.75;                                    // angles are only steady when nothing points straight up
        h.at=spot(b,x,y,behind,spin,middle).at;
        for(double t=0;t<=len+1e-6;t+=len>12?.5:len>4?.25:.125){
            const auto q=spot(b+t,x,y,behind,spin,middle);
            const auto top=spin!=0?around(q.up,q.ahead,spin):q.up;
            auto ang=h.stands?angles(q.ahead*-1,top):q.ang;
            if(t>0){ang.x=was.x+std::remainder(ang.x-was.x,360.);ang.y=was.y+std::remainder(ang.y-was.y,360.);ang.z=was.z+std::remainder(ang.z-was.z,360.);}
            was=ang;
            h.move.push_back({b+t,q.at-h.at});h.turn.push_back({b+t,ang});
        }
        return h;
    }
    /** Something that keeps its place on the picture for a while. */
    void stick(int number,double b,double len,double x,double y,double behind,double size,unsigned rgb,double a,double spin,std::vector<Key> scale,double fin,double fout,int lines=0,double turnBeats=0,bool middle=false){
        if(number<0)return;
        const auto& o=kObjects[number];
        const double far_=reach(b+len*.4);
        auto h=follow(b,len,x*far_,y*far_,behind*far_,spin,middle);
        const int c=s.put({.at=h.at,.move=h.move,.scale=scale,.turn=h.turn});
        Put q;
        q.ang=h.ang(o.flat());
        q.size=size*far_;q.rgb=rgb;q.a=a;q.on=b;q.off=b+len;q.fin=fin;q.fout=fout;q.lines=lines;q.parent=c;q.motion=turnBeats>0;
        // what hangs on another one is placed by its own middle
        place(number,q);
    }
    const Area& areaAt(double b)const{const Area* r=&areas.front();for(auto& a:areas)if(a.b0<=b)r=&a;return *r;}
    void moment(const Moment& m){
        const double b=double(m.at)/kBeat,len=std::clamp(double(m.len)/kBeat,.25,64.),end=s.end()-18;
        if(b<.25||b>end)return;
        const auto& a=areaAt(b);
        const auto c=hue(a.c,m.color,int(m.at/kBeat));
        const double p=m.power==0?.6:m.power==2?1.5:1;
        const int object=m.object.empty()?-1:findObject(m.object);
        const auto or_=[&](const char* usual){return object>=0?object:findObject(usual);};
        const auto grow=[&](double z,double quick){return std::vector<Key>{{0,{.02,.02,.02},false},{b,{.02,.02,.02}},{b+quick,{z*1.12,z*1.12,z*1.12}},{b+quick*1.6,{z,z,z},false}};};
        switch(m.kind){
        case Moment::LIGHT:light(b,std::max(.5,len),c,std::min(1.,.55*p));break;
        case Moment::DARK:light(b,len,0,1,true);haze(b,len,0,.05*p);break;
        case Moment::BURST:{
            const int many=int(9*p+3);
            const int o=or_("Star");
            for(int i=0;i<many;++i){
                const double w=360.*i/many+roll(-10,10),far_=roll(13,22)*std::sqrt(p),life=std::max(1.,len)*roll(.8,1.1);
                const auto q=spot(b,0,0,2);
                const auto out=q.right*std::cos(w*kDegree)+q.up*std::sin(w*kDegree);
                Put z;
                z.at=s.at(b+life*.4)+out*3+q.ahead*3;z.ang=spot(b,0,0,2,roll(0,360)).ang;z.size=roll(2.4,4.4)*p;z.rgb=m.color==5?hue(a.c,5,i):i%3==0?0xffffff:c;z.on=b;z.off=b+life;z.fin=.01;z.fout=life*.5;z.lines=2;
                z.move={{b,{}},{b+life*.35,out*(far_*.7)},{b+life,out*far_,false}};
                place(o,z);
            }
            break;
        }
        case Moment::WAVE:for(int i=0;i<(p>1?3:2);++i)stick(or_(i%2?"Machine ring":"Ring"),b+i*.25,std::max(1.,len),0,0,5+i,46*std::sqrt(p),i%2?mix(c,0xffffff,.5):c,.85,0,{{0,{.02,.02,.02},false},{b+i*.25,{.02,.02,.02}},{b+i*.25+std::max(1.,len),{1,1,1},false}},.01,std::max(1.,len)*.7);break;
        case Moment::RAYS:stick(or_("Turning rays"),b,len,0,0,26,74,c,std::min(.9,.34*p),0,{},.3,std::min(1.5,len*.5),2,16,true);break;
        case Moment::SPEED:{
            const int o=or_("Flying streaks"),q=s.carrier(std::max(0.,b-.1),b+len+1);
            s.props[size_t(q)].ang={s.heading(b).first,s.heading(b).second,0};
            for(int i=0;i<int(6*p);++i){Put z;z.parent=q;z.size=roll(20,34);z.rgb=i%3?c:0xffffff;z.a=.9;z.lines=1;z.at={roll(-9,9),roll(-9,3),0};z.on=b;z.off=b+len;z.fin=.2;z.fout=.4;const double t=roll(.5,.9);z.move={{b-t*i/6,{0,0,44},true,true},{b-t*i/6+t,{0,0,-44},false,true}};place(o,z);}
            break;
        }
        case Moment::BOLT:for(int i=0;i<int(2*p+1);++i){const double t=b+i*.5;if(t>=b+std::max(.5,len))break;const int e=i%2?1:-1;stick(or_(i%2?"Lightning, broken":"Lightning, forked"),t,.9,e*roll(3,8),roll(2,9),6,24,mix(c,0xffffff,.6),1,roll(-25,25),{},.01,.8);}light(b,.75,mix(c,0xffffff,.5),.35*p);break;
        case Moment::SHAKE:bend(b,b+len,[&](double t,View& v){const double k=(1-t)*p;const int n=int(t*len*8+.5);v.off=v.off+Vec{(n%2?1.:-1.)*1.1*k,(n%3-1)*.6*k,(n%4<2?1.:-1.)*.9*k};v.roll+=(n%2?2.4:-2.4)*k;});break;
        case Moment::PUNCH:bend(b,b+std::max(.75,len),[&](double t,View& v){const double k=t<.15?t/.15:std::pow(1-(t-.15)/.85,2);v.d*=1-.3*std::min(1.4,p)*k;});break;
        case Moment::ROLL:bend(b,b+std::max(1.,len),[&](double t,View& v){const double k=t*t*(3-2*t);v.roll+=360*k*(m.color==2?-1:1);});break;
        case Moment::STOP:{                                             // everything loses its color, and a sphere goes through the world
            light(b,len,0xa8a8b4,.92,true);
            haze(b,len,0xa0a0ac,.019);
            s.sparks.push_back({b,0,0,{},.5});s.sparks.push_back({b+len,Stage::rgba(a.c.light,.6),1,{0,0,-1},.25});
            s.patterns.push_back({b,3,0x20202838});s.patterns.push_back({b+len,a.what.pattern>=0?a.what.pattern:3,Stage::rgba(a.c.main,.2)});
            for(int i=0;i<3;++i)stick(findObject(i==1?"Wire ball, upright":"Ring"),b+i*.2,std::min(len,2.),0,0,2,70,i?0x202030:0x101018,.8,0,{{0,{.02,.02,.02},false},{b+i*.2,{.02,.02,.02}},{b+i*.2+std::min(len,2.),{1,1,1},false}},.01,std::min(len,2.)*.4);
            stick(or_("Clock numerals"),b,len,0,3,5,25,0x000008,1,0,grow(1,.3),.1,.15,2,0,true);
            if(m.object.empty())stick(findObject("Clock hands"),b,len,0,3,4,17,0x000008,1,0,grow(1,.3),.1,.15,2,0,true);
            break;
        }
        case Moment::GLASS:stick(or_("Broken glass and its edges"),b,std::max(1.,len),0,2,1,34*std::sqrt(p),mix(c,0xffffff,.6),.9,roll(0,360),grow(1,.08),.01,std::max(1.,len)*.7,0,0,true);light(b,.6,0xffffff,.45*p);break;
        case Moment::SLAM:stick(or_("Star"),b,std::max(1.,len),0,3,22,30*p,c,.95,0,{{0,{2.6,2.6,2.6},false},{b,{2.6,2.6,2.6}},{b+.3,{.9,.9,.9}},{b+.5,{1,1,1}},{b+std::max(1.,len),{1.08,1.08,1.08},false}},.15,std::min(1.5,len*.5),0,0,true);light(b,.6,c,.3*p);break;
        case Moment::RAIN:{
            const int o=or_("Cherry petal"),q=s.carrier(std::max(0.,b-.1),b+len+2);
            s.props[size_t(q)].ang={s.heading(b).first,0,0};
            for(int i=0;i<int(16*p);++i){Put z;z.parent=q;z.size=roll(1.6,3.4);z.rgb=m.color==5?hue(a.c,5,i):i%4==0?0xffffff:c;z.at={roll(-13,13),roll(-7,2),roll(-4,8)};z.ang={roll(0,360),roll(-40,40),0};z.on=b;z.off=b+len;z.fin=.4;z.fout=std::min(1.5,len*.4);z.lines=2;const double t=roll(1.6,3.2),w=roll(-7,7),f=t*roll(0,1);z.move={{b-f,{-w,8,24},true,true},{b-f+t,{w,-8,-24},false,true}};place(o,z);}
            break;
        }
        case Moment::TEXT:{
            if(m.object.empty())break;
            const auto letters=lettersOf(m.object);
            size_t wide=0,now=0,rows=1;                                 // the longest line, and how many there are
            for(char32_t one:letters)if(one==U'|'){now=0;++rows;}else wide=std::max(wide,++now);
            const double high=std::min({17.2/(double(wide)*5.2)*6,11.,26./double(rows)})*(m.power==0?.55:m.power==1?.78:1);
            const double far_=reach(b+len*.3);
            const auto h=follow(b,len,0,1,-1,-7,true);
            const std::vector<Key> slam{{0,{2.4,2.4,2.4},false},{b,{2.4,2.4,2.4}},{b+.18,{.92,.92,.92}},{b+.3,{1,1,1}},{b+len,{1.06,1.06,1.06},false}};
            const int c0=s.put({.at=h.at,.move=h.move,.scale=slam,.turn=h.turn});
            Put z;
            z.parent=c0;z.ang=h.ang(true);z.size=high*far_;z.on=b;z.off=b+len;z.fin=.08;z.fout=std::min(.5,len*.3);z.lines=2;
            z.rgb=mix(c,0x04040c,.82);{const auto ax=axes(z.ang);z.at=ax[0]*(-z.size*.055)+ax[1]*-.5+ax[2]*(-z.size*.07);}write(m.object,z);
            z.rgb=c;z.at={};write(m.object,z);
            break;
        }
        case Moment::BARRAGE:{
            const int o=or_("Fist with thumb");
            const double step=m.power==2?.125:m.power==0?.5:.25;
            int i=0;
            for(double t=b;t<b+len-.01&&i<220;t+=step,++i){
                const double x=roll(-8,8),y=roll(-6,13),z=roll(8,14)*std::sqrt(p);
                stick(o,t,.5,x,y,roll(0,7),z,m.color==5?hue(a.c,5,i):i%3==0?0xffffff:i%3==1?c:mix(c,a.c.other,.7),1,roll(-35,35),{{0,{.25,.25,.25},false},{t,{.25,.25,.25}},{t+.14,{1.1,1.1,1.1}},{t+.5,{1.25,1.25,1.25},false}},.01,.22,2);
            }
            break;
        }
        case Moment::RING:{
            const int o=or_("Star"),many=p>1?12:p<1?6:8;
            const double far_=reach(b+len*.35),r=11*far_;
            const auto h=follow(b,len,0,far_,8*far_,0,true);
            const auto base=h.ang(true);
            const auto ax=axes(base);
            const int c0=s.put({.at=h.at,.move=h.move,.scale=grow(1,.5),.turn=h.turn});
            for(int i=0;i<many;++i){const double w=360.*i/many;Put z;z.parent=c0;z.size=6*far_;z.rgb=m.color==5?hue(a.c,5,i):c;const auto out=ax[0]*std::sin(w*kDegree)+ax[2]*std::cos(w*kDegree);z.at=out*r;z.ang=angles(out*-1,ax[1]);z.lines=2;z.on=b;z.off=b+len;z.fin=.1;z.fout=std::min(1.5,len*.4);place(o,z);}
            break;
        }
        }
    }
    /** What happens where a section begins. */
    void enter(const Area& a){
        const double b=a.b0;
        if(b<2)return;
        const auto c=a.c.light;
        switch(a.what.enter){
        case FLASH:light(b,1.2,mix(c,0xffffff,.5),.85);break;
        case BLACKOUT:light(b-1.5,1.5,0,1,true);light(b,.9,mix(c,0xffffff,.4),.7);break;
        case PORTAL:light(b,1.4,mix(c,0xffffff,.6),.9);for(int i=0;i<5;++i)stick(findObject(i%2?"Double machine ring":"Ring"),b-2+i*.4,2.4-i*.4,0,0,8,40,i%2?c:0xffffff,.9,i*20,{{0,{.02,.02,.02},false},{b-2+i*.4,{.02,.02,.02}},{b+.4,{1.5,1.5,1.5},false}},.01,.3);break;
        case SHATTER:light(b,1,0xffffff,.8);stick(findObject("Broken glass and its edges"),b-.5,2.2,0,2,0,46,0xffffff,1,20,{{0,{.3,.3,.3},false},{b-.5,{.3,.3,.3}},{b-.3,{1,1,1}},{b,{1.05,1.05,1.05}},{b+1.7,{2.4,2.4,2.4},false}},.05,1.4);break;
        case INK:stick(findObject("Ink splash"),b-1,1.2,0,0,0,150,mix(a.c.bottom,0,.5),1,40,{{0,{.01,.01,.01},false},{b-1,{.01,.01,.01}},{b-.1,{1,1,1}},{b+.2,{1.1,1.1,1.1},false}},.01,.2,2);light(b-.35,.35,mix(a.c.bottom,0,.5),1,true);stick(findObject("Paint burst"),b,2,0,0,12,52,c,.8,0,{{0,{.1,.1,.1},false},{b,{.1,.1,.1}},{b+.5,{1,1,1}},{b+2,{1.2,1.2,1.2},false}},.01,1.4,2);break;
        case DOORS:for(int e:{-1,1}){
                const double w=17;
                const auto move=[&](double t){return t<b-.6?std::clamp((b-.6-t)/1.2,0.,1.)*w*1.6:t<b?0:std::min(1.,(t-b)/1.5)*w*1.9;};
                const auto q=spot(b,0,0,1);
                const double b0=b-1.8,b1=b+1.6;
                const auto p0=spot(b0,0,0,1).at;
                std::vector<Key> keys;
                for(double t=b0;t<=b1+1e-6;t+=.2){const auto z=spot(t,e*(w*.5+move(t)),0,1);keys.push_back({t,z.at-p0});}
                const int c0=s.put({.at=p0,.ang=q.ang,.move=keys});
                for(int line:{2,1}){Put z;z.parent=c0;z.size=46;z.stretch={w/46,1,1};z.rgb=line==2?mix(a.c.main,0,.55):c;z.on=b0;z.off=b1;z.fin=.1;z.fout=.5;z.lines=line;z.at={0,line==1?.2:0,0};place(findObject("Square"),z);}
            }light(b-.1,1.2,mix(c,0xffffff,.5),.7);break;
        case WHIRL:{const bool calm=!slideNear(b-1.6,1.5);bend(b-3,b-.1,[&](double t,View& v){const double k=t*t*(3-2*t);if(calm)v.roll+=360*k;v.d*=1+(calm?.5:.8)*std::sin(t*3.14159);});light(b,1,mix(c,0xffffff,.4),.5);break;} // no spin while slides come, they would turn along
        case STORM:{Moment m;m.at=int((b-3)*kBeat);m.len=6*kBeat;m.kind=Moment::RAIN;m.color=1;m.power=2;moment(m);light(b,1,mix(c,0xffffff,.4),.45);break;}
        case STRIKE:{Moment m;m.at=int(b*kBeat);m.len=2*kBeat;m.kind=Moment::BOLT;m.color=1;m.power=2;moment(m);light(b,1,0xffffff,.8);break;}
        default:break;
        }
    }
    /** Keeps the objects of a section to their time, where the next one begins at once. */
    void limit(size_t from,size_t to,double b0,double b1){
        for(size_t i=from;i<to;++i){
            auto& p=s.props[i];
            if(p.model.empty()||p.raw)continue;
            if(!p.show.empty()){for(auto& k:p.show)if(k.beat<b0||k.beat>=b1)k.there=false;if(p.show.back().beat<b1)p.show.push_back({b1,false});continue;}
            const double on=std::isnan(p.on)?0:p.on,off=std::isnan(p.off)?1e6:p.off;
            if(off<=b0||on>=b1){p.model.clear();continue;}
            if(on<b0){p.on=b0;if(p.color.empty())p.fin=.01;}
            if(off>b1){p.off=b1;if(p.color.empty())p.fout=.01;}
        }
    }
public:
    /** Makes the stage of a song. */
    explicit Maker(const Song& from):song(from){
        s.tempo=song.tempo;
        const int bars=song.bars();
        for(size_t i=0;i<song.sections.size();++i){
            Area a;
            a.what=song.sections[i];
            a.what.scene=std::clamp(a.what.scene,0,kSceneCount-1);
            a.b0=a.what.bar*4.;a.b1=std::min(bars,sectionEnd(song,i))*4.;
            if(a.b1<=a.b0)continue;
            a.c=kColors[std::clamp(a.what.palette,0,kPaletteCount-1)];
            if(!a.what.from.empty())a.src=ArcadeShelf::get().find(a.what.from);
            if(!a.src){areas.push_back(a);continue;}
            // a passage that is shorter than the section begins again
            const double all=std::floor(std::min(a.src->end,a.src->s.path.back().first-.5)/4)*4;
            a.from=std::clamp(a.what.take*4.,0.,std::max(0.,all-8));
            const double b1=a.b1;
            for(double b=a.b0;b<b1-.01;){
                auto q=a;
                q.b0=b;q.b1=std::min(b1,b+std::max(8.,all-a.from));
                if(b>a.b0){q.what.enter=FLOW;q.from=std::min(a.from,std::max(0.,all-(b1-b)));q.b1=std::min(b1,b+std::max(8.,all-q.from));}
                if(b1-q.b1<8&&b1-q.b1>.01&&q.b1-q.b0>16)q.b1=b1-8;
                areas.push_back(q);b=q.b1;
            }
        }
        if(areas.empty()){Area a;a.b1=bars*4.;a.c=kColors[0];areas.push_back(a);}
        areas.back().last=true;
        for(auto& a:areas){a.yaw=s.base;if(a.own())borrow(a);else route(a);}
        s.go(3,5).go(21,.8);
        // the camera: one movement for each row of sections that are not from the arcade
        std::vector<Run> runs;
        for(size_t i=0;i<areas.size();++i){
            const auto& a=areas[i];
            // The camera changes at once only where something hides it, and never near a slide: its direction is judged by what the camera shows.
            bool cut=a.b0>0&&(a.what.enter==BLACKOUT||a.what.enter==SHATTER||a.what.enter==INK||a.what.enter==DOORS);
            double early=0;
            if(cut){
                cut=false;
                for(double e:{.3,.2,.4,.12,.5})if(!slideNear(a.b0-e,.34)){early=e;cut=true;break;}
            }
            if(a.own()||runs.empty()||runs.back().a||cut){Run r;r.b0=a.b0-early;if(early>0&&!runs.empty())runs.back().b1=r.b0;r.a=a.own()?&a:nullptr;r.soft=cut?0:2;runs.push_back(r);}
            auto& r=runs.back();
            r.b1=a.b1;
            const bool fresh=r.b0>=a.b0-.6;
            if(a.own()){if(a.last){poses.clear();Run z;z.b0=a.b1;z.b1=s.end();z.soft=2;leave(a);poses.insert(poses.begin(),{a.b1-4,34,s.base,100,turned({0,0,4},s.base)});Stage g;g.path=s.path;g.glide(poses);z.keys=std::move(g.cams);runs.push_back(std::move(z));}continue;}
            if(fresh){
                poses.clear();
                if(a.b0<=0){poses.push_back({0,60,a.yaw,92,turned({0,0,4},a.yaw)});if(a.b1>12)poses.push_back({6,38,a.yaw,100,turned({0,0,6},a.yaw)});}
                else if(!cut)poses.push_back({a.b0-4,29,a.yaw,108,turned({0,0,5},a.yaw)});
            }
            camera(a);
            const auto hides=[](int e){return e==BLACKOUT||e==SHATTER||e==INK||e==DOORS;};
            if(i+1<areas.size()&&!areas[i+1].own()&&!hides(areas[i+1].what.enter))continue;
            std::stable_sort(poses.begin(),poses.end(),[](auto& a,auto& b){return a.beat<b.beat;});
            if(a.last){if(poses.back().beat<s.end()+1)poses.push_back({s.end()+1,50,s.base,91,turned({0,0,1.5},s.base)});r.b1=s.end()+1;}
            else{const auto p=poses.back();poses.push_back({std::max(a.b1+3,p.beat+1),p.d,p.yaw,p.pitch,p.off,p.roll});}
            if(poses.front().beat>r.b0){auto p=poses.front();p.beat=std::min(r.b0,p.beat-.8);poses.insert(poses.begin(),p);}
            Stage g;
            g.path=s.path;g.glide(poses,.5,r.b0<=0?0:std::floor(poses.front().beat));
            r.keys=std::move(g.cams);
        }
        if(runs.size()==1&&!runs[0].a)s.cams=std::move(runs[0].keys);else{join(runs);calm();}
        colors.push_back({0,0,0,0});
        s.sparks.push_back({0,0,0,{},.5});s.patterns.push_back({0,0,0xffffff4d});s.fogs.push_back({0,0,.006});
        for(auto& a:areas){if(a.own()){paintLike(a);continue;}if(a.b0==0){a.b0=2;color(a);a.b0=0;}else color(a);}
        const auto& z=areas.back();
        const auto last=z.own()?std::pair{colors.back().top,colors.back().bottom}:std::pair{z.c.top,z.c.bottom};
        colors.push_back({z.b1+1,mix(last.first,0,.7),mix(last.second,0,.8),0});colors.push_back({z.b1+16,0,0,0});colors.push_back({z.b1+17,0,0,0});
        std::stable_sort(colors.begin(),colors.end(),[](auto& a,auto& b){return a.beat<b.beat;});
        for(size_t i=1;i<colors.size();++i)colors[i].beat=std::max(colors[i].beat,colors[i-1].beat+.5);
        s.flow(colors,accents);
        for(auto& q:borrowed){std::erase_if(s.backs,[&](auto& k){return k.beat>q.from&&k.beat<q.to;});s.backs.insert(s.backs.end(),q.keys.begin(),q.keys.end());}
        if(!borrowed.empty())std::stable_sort(s.backs.begin(),s.backs.end(),[](auto& a,auto& b){return a.beat<b.beat;});
        for(auto& a:areas){
            dice.seed(a.what.seed*7919u+unsigned(a.what.scene)*104729u+1u);
            a.p0=s.props.size();
            if(a.own())furnish(a);
            else if(a.what.scene>=SCENES){for(auto& l:a.loops)hub(a,l[0],l[1]);kit(a);}
            else{
                for(auto& l:a.loops)middle(a,l[0],l[1],a.what.scene==CLOCKWORK||a.what.scene==GATE?0:a.what.scene==GEAR_DANCE||a.what.scene==RED_ALERT?1:2);
                switch(a.what.scene){
                case STARFIELD:starfield(a);break;case CLOCKWORK:clockwork(a);break;case NIGHT_CITY:city(a);break;case GEAR_DANCE:gears(a);break;
                case TOWER:tower(a);break;case GATE:gate(a);break;case STILL_WATER:water(a);break;case RED_ALERT:alert(a);break;
                case OPEN_SKY:sky(a);break;case BUTTERFLIES:butterflies(a);break;case RAINBOW_STAIRS:stairs(a);break;default:finale(a);
                }
            }
            if(!a.what.extra.empty())added(a);
            a.p1=s.props.size();
        }
        for(size_t i=0;i<areas.size();++i){
            const double b0=i&&areas[i].what.enter!=FLOW?areas[i].b0:-1e6,b1=i+1<areas.size()&&areas[i+1].what.enter!=FLOW?areas[i+1].b0:1e7;
            if(b0>0||b1<1e7)limit(areas[i].p0,areas[i].p1,b0,b1);
        }
        // the camera first, because everything that keeps its place on the picture goes by it
        const auto moves=[](const Moment& m){return m.kind==Moment::SHAKE||m.kind==Moment::PUNCH||m.kind==Moment::ROLL;};
        for(auto& a:areas)if(a.what.enter==WHIRL){dice.seed(a.what.seed+77u);enter(a);}
        for(auto& m:song.moments)if(moves(m))moment(m);
        if(std::any_of(s.cams.begin(),s.cams.end(),[](auto& k){return k.level;}))steady();
        for(auto& a:areas)if(a.what.enter!=FLOW&&a.what.enter!=WHIRL){dice.seed(a.what.seed+77u);enter(a);}
        for(auto& m:song.moments)if(!moves(m)){dice.seed(unsigned(m.at)*31u+unsigned(m.kind));moment(m);}
        close(z);
        const auto later=[](auto& v){std::stable_sort(v.begin(),v.end(),[](auto& a,auto& b){return a.beat<b.beat;});};
        later(s.patterns);later(s.sparks);later(s.fogs);
        s.fit([&](size_t i){for(size_t k=0;k<areas.size();++k)if(i>=areas[k].p0&&i<areas[k].p1)return int(k);return -1;});
    }
    /** The result. */
    Stage& result(){return s;}
};
}
