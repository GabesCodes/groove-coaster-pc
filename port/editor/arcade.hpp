/**
 * @file
 * Passages out of the stages of the arcade's own songs. A section of a custom song can ride through one of them: its route, camera, colors and scenery are read from the
 * player's own game data, turned so that they go on where the song is, and stretched to its tempo. Nothing of them is in this program.
 */
#pragma once
#include "../custom/check.hpp"
#include "stage.hpp"
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
namespace editor {
namespace fs=std::filesystem;
/** Turns a place around the upright axis. */
inline Vec turned(const Vec& v,double yaw){if(yaw==0)return v;const double c=std::cos(yaw*kDegree),s=std::sin(yaw*kDegree);return {v.x*c+v.z*s,v.y,v.z*c-v.x*s};}
/** The stage of an arcade song, with beats instead of milliseconds. */
struct Arcade {
    std::string name;                  ///< Name of its chart.
    Stage s;                           ///< Route, camera, colors and objects.
    /** What is known about an object. */
    struct Info {
        double on=0,off=0,             ///< The beats between which it can be seen.
            near_=0,                   ///< The beat at which the rider is closest to it.
            away=0;                    ///< How far that is.
        bool carries=false;            ///< Others hang on it.
    };
    std::vector<Info> info;            ///< For each object.
    double end=0;                      ///< Beats until the play is over.
    /** Reads a chart that the game's check has passed. */
    explicit Arcade(const std::string& d){
        custom::check({reinterpret_cast<const unsigned char*>(d.data()),d.size()},{},[](auto&){return true;});
        const auto byte=[&](size_t at){return unsigned(static_cast<unsigned char>(d.at(at)));};
        const auto word=[&](size_t at){return byte(at)<<24|byte(at+1)<<16|byte(at+2)<<8|byte(at+3);};
        const auto real=[&](size_t at){const unsigned v=word(at);float f;std::memcpy(&f,&v,4);return double(f);};
        const auto vec=[&](size_t at){return Vec{real(at),real(at+4),real(at+8)};};
        size_t o[10];
        for(size_t i=0;i<10;++i)o[i]=word(i*4);
        const int version=o[0]==52?int(word(48)):0;
        std::vector<std::array<double,3>> tempo;                       // ms, beats until then, ms of a beat
        for(unsigned n=byte(o[0]+12)<<8|byte(o[0]+13),i=0;i<n;++i){
            const double at=int(word(o[0]+14+i*8)),beat=60000./int(word(o[0]+18+i*8));
            double before=0;
            if(!tempo.empty()){before=tempo.back()[1]+(at-tempo.back()[0])/tempo.back()[2];}
            tempo.push_back({at,before,beat});
        }
        const auto beat=[&](unsigned w){const double ms=int(w);size_t i=tempo.size()-1;while(i&&tempo[i][0]>ms)--i;return tempo[i][1]+(ms-tempo[i][0])/tempo[i][2];};
        s.tempo=60000/tempo[0][2];
        end=beat(unsigned(int(real(o[0]+8)*1000)));
        s.path.clear();
        for(unsigned n=word(o[2]),i=0;i<n;++i){const size_t p=o[2]+4+i*16;s.path.push_back({beat(word(p)),vec(p+4)});}
        for(size_t i=0;i+1<s.path.size();++i)if(s.path[i+1].first<=s.path[i].first)s.path[i+1].first=s.path[i].first+1e-4;
        for(size_t i=0;i+1<s.path.size();++i){const auto v=s.path[i+1].second-s.path[i].second;s.ways.push_back({s.path[i].first,std::atan2(v.x,v.z)/kDegree,std::asin(std::clamp(v.unit().y,-1.,1.))/kDegree});}
        for(unsigned n=word(o[4]),i=0;i<n;++i){
            const size_t p=o[4]+4+i*59;
            CamKey c{beat(word(p)),int(byte(p+4)),int(byte(p+5)),{},int(byte(p+30)),{}};
            for(size_t k=0;k<6;++k)c.a[k]=real(p+6+k*4);
            for(size_t k=0;k<7;++k)c.b[k]=real(p+31+k*4);
            s.cams.push_back(c);
        }
        for(unsigned n=word(o[5]),i=0;i<n;++i){const size_t p=o[5]+4+i*44;s.sparks.push_back({beat(word(p)),word(p+16),int(word(p+8)),vec(p+20),real(p+32),int(word(p+12)),real(p+36),int(word(p+40))});}
        for(unsigned n=word(o[6]),i=0;i<n;++i){const size_t p=o[6]+4+i*12;s.patterns.push_back({beat(word(p)),int(word(p+4)),word(p+8)});}
        for(unsigned n=word(o[8]),i=0;i<n;++i){const size_t p=o[8]+4+i*22;s.backs.push_back({beat(word(p)),word(p+4),word(p+8),word(p+12),word(p+16),byte(p+20)!=0,byte(p+21)!=0});}
        size_t at=o[9];
        const auto names=[&]{std::vector<std::string> out;const unsigned n=word(at);at+=4;for(unsigned i=0;i<n;++i){const size_t k=byte(at);std::string t=d.substr(at+1,k);for(char& c:t)c=char(std::tolower(static_cast<unsigned char>(c)));out.push_back(t);at+=1+k;}return out;};
        s.models=names();
        names();                                                       // movements of figures, which no stage uses
        const unsigned count=word(at);
        at+=4;
        for(unsigned i=0;i<count;++i){
            Prop p;
            const int model=int(word(at)),motion=int(word(at+4));
            if(model>=0&&motion<0)p.model=s.models[size_t(model)];
            p.edges=byte(at+8);p.pulse=byte(at+9);p.stay=byte(at+10);
            p.at=vec(at+11);p.size=vec(at+23);p.ang=vec(at+35);
            p.tint={real(at+47),real(at+51),real(at+55),real(at+59)};p.colored=true;p.spread=vec(at+63);
            at+=75;
            for(unsigned n=word(at),k=(at+=4,0);k<n;++k,at+=7)p.show.push_back({beat(word(at)),byte(at+6)!=0,byte(at+5)!=0});
            for(auto* keys:{&p.move,&p.scale,&p.turn})for(unsigned n=word(at),k=(at+=4,0);k<n;++k,at+=18)keys->push_back({beat(word(at)),vec(at+6),byte(at+5)!=0,byte(at+4)!=0});
            for(unsigned n=word(at),k=(at+=4,0);k<n;++k,at+=10)p.color.push_back({beat(word(at)),word(at+6),byte(at+5)!=0,byte(at+4)!=0});
            p.raw=true;
            s.props.push_back(std::move(p));
        }
        const unsigned routes=word(o[1]);
        for(unsigned i=0;i<routes;++i)s.fogs.push_back({beat(word(o[1]+4+i*8)),0,0,real(o[1]+8+i*8),false,true});
        if(at<d.size()){
            const size_t base=at;
            const auto table=[&](size_t k){return base+word(base+k*4);};
            if(const size_t t=table(1);word(t)==s.backs.size())for(size_t i=0;i<s.backs.size();++i){const size_t p=t+4+i*21;s.backs[i].inner=byte(p);for(size_t k=0;k<5;++k)s.backs[i].more[k]=word(p+1+k*4);}
            if(version>=10703){
                if(const size_t t=table(2);word(t)==s.props.size())for(size_t i=0;i<s.props.size();++i)s.props[i].parent=std::int16_t(byte(t+4+i*2)<<8|byte(t+5+i*2));
                if(const size_t t=table(3);word(t)==routes)for(size_t i=0;i<routes;++i){const size_t p=t+4+i*11;auto& f=s.fogs[i];f.on=byte(p)!=0;f.rgb=word(p+1)>>8;f.density=real(p+5);f.runs=byte(p+9)!=0;}
            }
        }
        {                                                              // without a fog of its own, a passage has that of the whole stage, or none
            size_t p=o[0]+14+tempo.size()*8;
            const auto half=[&]{const unsigned n=byte(p)<<8|byte(p+1);p+=2;return size_t(n);};
            for(int k=0;k<4;++k)p+=half()*12;
            for(int k=0;k<4;++k)p+=half();
            const bool fog=byte(p+16)!=0;
            const double density=fog?real(p+17):0;
            const unsigned rgb=word(p+21)>>8;
            if(s.fogs.empty())s.fogs.push_back({0,rgb,density,8,false,false});
            for(auto& f:s.fogs)if(!f.on){f.on=true;f.rgb=rgb;f.density=density;f.runs=false;}
        }
        for(auto& p:s.props){
            Info q;
            bool now=p.show.empty()||p.show[0].beat>0,any=false;
            double from=-1e9;
            q.on=1e9;q.off=-1e9;
            for(auto& k:p.show){
                if(k.there&&!now){from=k.beat;now=true;}
                else if(!k.there&&now){if(k.beat>0){q.on=std::min(q.on,from);q.off=std::max(q.off,k.beat);any=true;}now=false;}
            }
            if(now){q.on=std::min(q.on,from);q.off=1e9;any=true;}
            if(!any)q.on=q.off=-1e9;
            double best=1e18;
            for(size_t i=0;i<s.path.size();++i){const auto v=p.at-s.path[i].second;const double n=v.dot(v);if(n<best&&s.path[i].first>=q.on-8&&s.path[i].first<=q.off+8){best=n;q.near_=s.path[i].first;}}
            q.away=std::sqrt(std::min(best,1e12));
            info.push_back(q);
        }
        for(auto& p:s.props)if(p.parent>=0&&p.parent<int(info.size()))info[size_t(p.parent)].carries=true;
    }
};
/** Finds and keeps the stages of the arcade. Used by several threads. */
class ArcadeShelf {
    std::mutex lock;
    std::map<std::string,std::shared_ptr<const Arcade>> have; ///< Those that were read, NULL for one that is missing.
public:
    std::vector<fs::path> folders;     ///< Where charts are, the first one counts.
    /** One for the whole program. */
    static ArcadeShelf& get(){static ArcadeShelf a;return a;}
    /** Names the folders of the game data. */
    void use(const fs::path& base,const fs::path& update){std::lock_guard g(lock);folders.clear();if(!update.empty())folders.push_back(update/"stage");if(!base.empty())folders.push_back(base/"data"/"stage");have.clear();}
    /** A stage, or NULL. */
    std::shared_ptr<const Arcade> find(const std::string& name){
        std::lock_guard g(lock);
        if(const auto it=have.find(name);it!=have.end())return it->second;
        std::shared_ptr<const Arcade> a;
        if(!name.empty()&&name.find_first_of("/\\:.")==name.npos)for(auto& f:folders){
            std::ifstream in(f/(name+".dat"),std::ios::binary);
            if(!in)continue;
            try{auto n=std::make_shared<Arcade>(std::string(std::istreambuf_iterator<char>(in),{}));n->name=name;a=n;break;}catch(const custom::Refused&){}catch(const std::out_of_range&){}
        }
        if(have.size()>60)have.clear();
        return have[name]=a;
    }
};
}
