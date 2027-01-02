/**
 * @file
 * Saves and opens songs. A saved song is the same `.gcsong` that the game plays, with the folder `editor` in it: the song as the editor has it, and the
 * sound file that it was made from. A file to share is without that sound file, so it is small.
 */
#pragma once
#include "../custom/package.hpp"
#include "plans.hpp"
#include "scenes.hpp"
namespace editor {
/** Everything of a song that is not in #Song, because it does not change or can be made again. */
struct Sound {
    Samples file;                      ///< The music as it is in its file.
    std::string source,                ///< The bytes of that file. Empty when only the finished music is known.
        kind,                          ///< Its ending, such as `mp3`.
        cover,                         ///< The cover as PNG or JPG.
        coverKind;                     ///< `png` or `jpg`.
    Heard heard;                       ///< What was heard in it.
};
/** When the first sound is there, in seconds. */
inline double firstSound(const Samples& s){for(size_t i=0;i<s.size();i+=2)if(std::abs(int(s[i]))>300||std::abs(int(s[i+1]))>300)return double(i/2)/kRate;return 0;}
/** When the last one is over. */
inline double lastSound(const Samples& s){for(size_t i=s.size()/2;i--;)if(std::abs(int(s[i*2]))>200||std::abs(int(s[i*2+1]))>200)return double(i)/kRate;return double(s.size()/2)/kRate;}
/** The music as the song has it: silence before it, the end faded out. */
inline Samples musicOf(const Song& s,const Samples& file){
    const long long shift=std::llround(s.shift()*kRate),n=std::max(1ll,std::llround((s.end+.3)*kRate)),end=std::llround(s.end*kRate),fade=std::max(1ll,std::llround(s.fade*kRate)),have=(long long)file.size()/2;
    Samples out(size_t(n)*2,0);
    for(long long i=std::max(0ll,shift);i<std::min(n,end);++i){
        const auto at=i-shift;
        if(at>=have)break;
        const double left=double(end-i)/double(fade),g=s.fade>0&&left<1?std::sin(left*kPi/2)*std::sin(left*kPi/2):1;
        out[size_t(i)*2]=short(std::lrint(file[size_t(at)*2]*g));out[size_t(i)*2+1]=short(std::lrint(file[size_t(at)*2+1]*g));
    }
    return out;
}
/** A text for JSON. */
inline std::string quoted(const std::string& s){
    std::string o="\"";
    for(unsigned char c:s){if(c=='"'||c=='\\'){o+='\\';o+=char(c);}else if(c<32){char b[8];sprintf_s(b,"\\u%04x",c);o+=b;}else o+=char(c);}
    return o+"\"";
}
/** A number for JSON, whatever the computer's language. */
inline std::string num(double v){char b[40];const auto r=std::to_chars(b,b+40,v,std::chars_format::fixed,6);std::string s(b,r.ptr);while(s.back()=='0')s.pop_back();if(s.back()=='.')s.pop_back();return s;}
/** The notes of a difficulty as a text: place, kind, length, direction. */
inline std::string notesText(const std::vector<Note>& n){
    std::string o;
    for(auto& x:n){
        if(!o.empty())o+=' ';
        o+=std::to_string(x.at);o+=x.kind;
        if(x.len)o+=std::to_string(x.len);
        if(x.kind=='S'||x.kind=='D'||x.kind=='V')o+="/"+std::to_string(x.dir);
        if(x.fly)o+="!";
    }
    return o;
}
/** Reads such a text. What makes no sense is left out. */
inline std::vector<Note> textNotes(const std::string& t){
    std::vector<Note> out;
    for(size_t at=0;at<t.size()&&out.size()<20000;){
        const auto end=std::min(t.find(' ',at),t.size());
        const char* p=t.data()+at;const char* e=t.data()+end;
        Note n;
        auto r=std::from_chars(p,e,n.at);
        if(r.ec==std::errc{}&&r.ptr<e&&std::strchr("oxSDHCVWBa",*r.ptr)&&n.at>=0&&n.at<5000*kBar){
            n.kind=*r.ptr;p=r.ptr+1;
            r=std::from_chars(p,e,n.len);if(r.ec==std::errc{})p=r.ptr;else n.len=0;
            if(p<e&&*p=='/'){r=std::from_chars(p+1,e,n.dir);if(r.ec==std::errc{})p=r.ptr;n.dir&=7;}
            n.fly=p<e&&*p=='!';
            n.len=isLong(n.kind)?std::clamp(n.len,6,kHeld):0;
            out.push_back(n);
        }
        at=end+1;
    }
    sortNotes(out);
    return out;
}
/** The song as the editor keeps it. */
inline std::string projectText(const Song& s,const Sound& w){
    std::string o="{\"version\":1,\"title\":"+quoted(s.title)+",\"artist\":"+quoted(s.artist)+",\"charter\":"+quoted(s.charter)+",\"id\":"+quoted(s.id);
    o+=",\"genre\":"+num(s.genre)+",\"volume\":"+num(s.volume)+",\"tempo\":"+num(s.tempo)+",\"first\":"+num(s.first)+",\"sound\":"+num(s.sound)+",\"end\":"+num(s.end)+",\"fade\":"+num(s.fade)+",\"from\":"+num(s.from)+",\"to\":"+num(s.to)+",\"source\":"+quoted(w.source.empty()?"":w.kind)+",\"lead\":"+num(s.lead)+",\"levels\":[";
    for(int d=0;d<4;++d)o+=(d?",":"")+num(s.level[d]);
    o+="],\"notes\":[";
    for(int d=0;d<4;++d)o+=(d?",\n":"\n")+quoted(notesText(s.notes[d]));
    o+="],\n\"sections\":[";
    for(size_t i=0;i<s.sections.size();++i){
        const auto& x=s.sections[i];
        o+=(i?",\n":"\n")+std::string("{\"bar\":")+num(x.bar)+",\"scene\":"+num(x.scene)+",\"colors\":"+num(x.palette)+",\"energy\":"+num(x.energy)+",\"camera\":"+num(x.camera)+",\"move\":"+num(x.move)+",\"seed\":"+num(x.seed)+",\"name\":"+quoted(x.name);
        if(x.enter)o+=",\"enter\":"+num(x.enter);
        if(x.pattern>=0)o+=",\"pattern\":"+num(x.pattern);
        if(!x.from.empty())o+=",\"from\":"+quoted(x.from)+",\"take\":"+num(x.take)+",\"tinted\":"+num(x.tinted);
        if(!x.extra.empty()){
            o+=",\"extra\":[";
            for(size_t k=0;k<x.extra.size();++k){const auto& y=x.extra[k];o+=(k?",":"")+std::string("{\"object\":")+quoted(y.object)+",\"way\":"+num(y.way)+",\"size\":"+num(y.size)+",\"amount\":"+num(y.amount)+",\"color\":"+num(y.color)+",\"motion\":"+num(y.motion)+",\"lines\":"+num(y.lines)+"}";}
            o+="]";
        }
        o+="}";
    }
    o+="]";
    if(!s.moments.empty()){
        o+=",\n\"moments\":[";
        for(size_t i=0;i<s.moments.size();++i){const auto& m=s.moments[i];o+=(i?",\n":"\n")+std::string("{\"at\":")+num(m.at)+",\"len\":"+num(m.len)+",\"kind\":"+num(m.kind)+",\"color\":"+num(m.color)+",\"power\":"+num(m.power)+(m.object.empty()?"":",\"object\":"+quoted(m.object))+"}";}
        o+="]";
    }
    o+=",\"kept\":"+num(s.keeps())+"}\n";
    return o;
}
/** Puts files into a ZIP without packing them again and again: text is small anyway, sound and pictures are packed already. Charts are mostly zeros, so they are
 * packed by a simple search for repetitions. */
class Zip {
    std::string out,list;              ///< The files, and their list at the end.
    int n=0;                           ///< How many.
    static void put(std::string& s,unsigned v,int bytes){for(;bytes--;v>>=8)s+=char(v&255);}
    /** Packs bytes as "deflate" with its fixed codes. */
    static std::string deflate(const std::string& in){
        std::string o;
        unsigned bits=0;
        int count=0;
        const auto add=[&](unsigned v,int k){bits|=v<<count;count+=k;while(count>=8){o+=char(bits&255);bits>>=8;count-=8;}};
        const auto code=[&](unsigned v,int k){unsigned r=0;for(int i=0;i<k;++i)r|=(v>>i&1)<<(k-1-i);add(r,k);};
        const auto letter=[&](int c){if(c<144)code(unsigned(0x30+c),8);else if(c<256)code(unsigned(0x190+c-144),9);else if(c<280)code(unsigned(c-256),7);else code(unsigned(0xc0+c-280),8);};
        static constexpr int base[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258},more[]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
        static constexpr int reach[]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577},further[]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
        add(1,1);add(1,2);
        std::vector<int> head(1<<15,-1),before(in.size(),-1);
        const auto hash=[&](size_t i){return (unsigned(static_cast<unsigned char>(in[i]))*506832829u^unsigned(static_cast<unsigned char>(in[i+1]))*2654435761u^unsigned(static_cast<unsigned char>(in[i+2]))*374761393u)>>17;};
        for(size_t i=0;i<in.size();){
            int best=0;
            size_t from=0;
            if(i+3<=in.size()){
                int tries=24;
                for(int p=head[hash(i)];p>=0&&i-size_t(p)<=32768&&tries--;p=before[size_t(p)]){
                    int k=0;
                    while(k<258&&i+size_t(k)<in.size()&&in[size_t(p)+size_t(k)]==in[i+size_t(k)])++k;
                    if(k>best){best=k;from=size_t(p);}
                }
            }
            const size_t step=best>=4?size_t(best):1;
            if(best>=4){
                int l=28;while(base[l]>best)--l;
                letter(257+l);add(unsigned(best-base[l]),more[l]);
                const int dist=int(i-from);
                int r=29;while(reach[r]>dist)--r;
                code(unsigned(r),5);add(unsigned(dist-reach[r]),further[r]);
            }else letter(static_cast<unsigned char>(in[i]));
            for(size_t k=0;k<step;++k,++i)if(i+3<=in.size()){const auto h=hash(i);before[i]=head[h];head[h]=int(i);}
        }
        letter(256);
        if(count)add(0,8-count);
        return o;
    }
public:
    /** Adds a file. */
    void add(const std::string& name,const std::string& bytes,bool pack){
        static const auto table=[]{std::array<unsigned,256> t{};for(unsigned i=0;i<256;++i){unsigned c=i;for(int b=8;b--;)c=c>>1^(c&1?0xedb88320u:0u);t[i]=c;}return t;}();
        unsigned crc=~0u;
        for(unsigned char c:bytes)crc=crc>>8^table[(crc^c)&255];
        crc=~crc;
        const auto tight=pack?deflate(bytes):std::string();
        const bool good=pack&&tight.size()<bytes.size();
        const auto& data=good?tight:bytes;
        const unsigned at=unsigned(out.size());
        std::string head;
        put(head,20,2);put(head,0x800,2);put(head,good?8:0,2);put(head,0,2);put(head,0x5c21,2);put(head,crc,4);put(head,unsigned(data.size()),4);put(head,unsigned(bytes.size()),4);put(head,unsigned(name.size()),2);put(head,0,2);
        out+="PK\3\4"+head+name+data;
        list+="PK\1\2";put(list,20,2);list+=head;put(list,0,2);put(list,0,2);put(list,0,2);put(list,0,4);put(list,at,4);list+=name;
        ++n;
    }
    /** The finished file. */
    std::string done(){
        const unsigned at=unsigned(out.size()),size=unsigned(list.size());
        out+=list+"PK\5\6";put(out,0,4);put(out,unsigned(n),2);put(out,unsigned(n),2);put(out,size,4);put(out,at,4);put(out,0,2);
        return std::move(out);
    }
};
/** The charts of a song, and the stage that all four share. */
struct Charts {
    std::string dat[4],                ///< The charts. Empty for a difficulty without notes.
        ext[4];                        ///< Their second parts.
    size_t props=0,models=0,wanted=0;  ///< How full the stage is, and how many models it would have without the limit of the game.
    bool shortened=false;              ///< A note was too long for the game to draw, so it became shorter.
};
/** Replaces the notes of a chart that was brought along. Its stage stays as it is. */
inline std::string withNotes(const std::string& chart,const Stage& s,const std::vector<Note>& notes,double finish){
    const auto word=[&](size_t at){unsigned v=0;for(size_t i=0;i<4;++i)v=v<<8|static_cast<unsigned char>(chart[at+i]);return v;};
    const size_t from=word(12),to=word(16);
    const auto rows=s.rows(notes,false);
    auto out=chart.substr(0,from)+rows+chart.substr(to);
    const int by=int(rows.size())-int(to-from);
    const auto set=[&](size_t at,unsigned v){Bytes b;b.i32(v);out.replace(at,4,b.s);};
    for(size_t i=4;i<10;++i)set(i*4,unsigned(int(word(i*4))+by));
    if(word(0)==52)set(44,unsigned(int(word(44))+by));else set(40,unsigned(int(word(40))+by));
    Bytes f;f.f(finish);
    out.replace(word(0)+8,4,f.s);
    return out;
}
/** Reads a chart of a song that was brought along: route and camera, by which the directions of slides are told, and the notes. */
inline std::vector<Note> readChart(const std::string& d,const std::string& ext,Stage& s){
    const auto byte=[&](const std::string& x,size_t at){return unsigned(static_cast<unsigned char>(x[at]));};
    const auto word=[&](const std::string& x,size_t at){return byte(x,at)<<24|byte(x,at+1)<<16|byte(x,at+2)<<8|byte(x,at+3);};
    const auto real=[&](const std::string& x,size_t at){const unsigned v=word(x,at);float f;std::memcpy(&f,&v,4);return double(f);};
    s.tempo=double(word(d,word(d,0)+14+4));
    const auto beat=[&](unsigned ms){return double(int(ms))*s.tempo/60000;};
    size_t at=word(d,8);
    s.path.clear();
    for(unsigned n=word(d,at),i=0;i<n;++i){const size_t p=at+4+i*16;s.path.push_back({beat(word(d,p)),{real(d,p+4),real(d,p+8),real(d,p+12)}});}
    for(size_t i=0;i+1<s.path.size();++i){const auto v=s.path[i+1].second-s.path[i].second;s.ways.push_back({s.path[i].first,std::atan2(v.x,v.z)/kDegree,std::asin(std::clamp(v.unit().y,-1.,1.))/kDegree});}
    at=word(d,16);
    s.cams.clear();
    for(unsigned n=word(d,at),i=0;i<n;++i){
        const size_t p=at+4+i*59;
        CamKey c{beat(word(d,p)),int(byte(d,p+4)),int(byte(d,p+5)),{},int(byte(d,p+30)),{}};
        for(size_t k=0;k<6;++k)c.a[k]=real(d,p+6+k*4);
        for(size_t k=0;k<7;++k)c.b[k]=real(d,p+31+k*4);
        s.cams.push_back(c);
    }
    std::vector<Note> out;
    std::map<int,int> second;                                          // directions of the second stick
    const auto direction=[&](const std::string& x,size_t p,double b){
        Vec a,r,u;
        s.basis(b,a,r,u);
        const auto w=forward(real(x,p+29),real(x,p+33));
        return int(std::lround(std::atan2(w.dot(u),w.dot(r))/kDegree/45))&7;
    };
    const auto read=[&](const std::string& x,size_t from,bool two){
        for(unsigned n=word(x,from+4),i=0;i<n;++i){
            const size_t p=from+8+i*99;
            const double b=beat(word(x,p));
            Note q;
            q.at=int(std::lround(b*kBeat));
            static constexpr char kinds[16]={0,'o','S','H','W','B','B',0,0,'x','V','V',0,'W',0,'C'};
            const int kind=int(byte(x,p+4));
            q.kind=byte(x,p+5)?'a':kinds[kind&15];
            if(!q.kind)continue;
            if(isLong(q.kind))q.len=std::max(6,int(std::lround(real(x,p+51)*kBeat)));
            if(q.kind=='S'||q.kind=='V')q.dir=direction(x,p,b);
            if(two){second[q.at]=q.dir;continue;}
            q.fly=(q.kind=='o'||q.kind=='x')&&real(x,p+25)>5;
            out.push_back(q);
        }
    };
    if(ext.size()>20&&ext[0]==2){size_t p=6;for(int k=0;k<4;++k)p+=2+size_t(byte(ext,p)<<8|byte(ext,p+1))*12;read(ext,p,true);}
    read(d,word(d,12),false);
    for(auto& q:out)if(q.kind=='S')if(const auto it=second.find(q.at);it!=second.end()){q.kind='D';q.dir=q.dir==2&&it->second==2?2:q.dir==4?0:1;}
    sortNotes(out);
    return out;
}
/** Makes the charts. Difficulties without notes get none, unless `all` is wanted for the live picture. */
inline Charts chartsOf(const Song& s,bool all=false){
    Charts out;
    Stage made;
    if(!s.keeps())made=std::move(Maker(s).result());
    out.props=made.props.size();out.models=made.models.size();out.wanted=made.wanted;
    for(int d=0;d<4;++d){
        auto n=s.notes[d];
        std::erase_if(n,[&](auto& x){return s.seconds(x.at)>s.end;});
        if(n.empty()&&!all)continue;
        // a long note on a passage of the arcade that is very fast would have more points than the game can draw
        // (a button held again and again too, because an item of the game turns it into a usual long note)
        if(!s.keeps())for(auto& x:n)if(x.len>2*kBar)for(const double step=x.kind=='W'?.15:.2;x.len>2*kBar;x.len-=12){
            double way=0;
            const double a=double(x.at)/kBeat,b=double(x.at+x.len)/kBeat;
            for(size_t i=0;i+1<made.path.size();++i)if(const auto& [b0,p0]=made.path[i];b0<b){const auto& [b1,p1]=made.path[i+1];const double lo=std::max(a,b0),hi=std::min(b,b1);if(hi>lo){const auto v=p1-p0;way+=std::hypot(v.x,v.y,v.z)*(hi-lo)/(b1-b0);}}
            if(way/step<custom::kPoints-20)break;
            out.shortened=true;
        }
        double last=4;
        for(auto& x:n)last=std::max(last,s.seconds(x.at+x.len));
        const double finish=all?std::max(last+1,s.end):std::max(last+1,std::min(s.end,last+4)),length=std::max(finish+2.5,s.end+1);
        if(s.keeps()){
            const auto& base=(*s.kept)[size_t(d)].empty()?(*s.kept)[2]:(*s.kept)[size_t(d)];
            Stage old;
            const auto& more=(*s.kept)[size_t(d)+4];
            if(&base==&(*s.kept)[size_t(d)]&&readChart(base,more,old)==n){out.dat[d]=base;out.ext[d]=more;continue;} // nobody has touched it
            old=Stage{};readChart(base,"",old);
            out.dat[d]=withNotes(base,old,n,std::max(last+.5,1.));
            out.ext[d]=old.extra(n);
        }else{out.dat[d]=made.chart(n,length,finish);out.ext[d]=made.extra(n);}
    }
    return out;
}
/** A text that the file of a song may have: letters that are whole, and no more than so many bytes. */
inline std::string fitting(const std::string& s,size_t most=200){
    std::wstring w(s.size(),0);
    w.resize(size_t(MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),w.data(),int(w.size()))));
    std::string out(w.size()*3,0);
    out.resize(size_t(WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),out.data(),int(out.size()),nullptr,nullptr)));
    size_t n=std::min(out.size(),most);
    while(n<out.size()&&n&&(static_cast<unsigned char>(out[n])&0xC0)==0x80)--n;
    out.resize(n);
    return out;
}
/** `song.json`. */
inline std::string aboutText(const Song& s,const Charts& c){
    char tempo[24];
    sprintf_s(tempo,"%d",int(std::lround(s.tempo)));
    std::string o="{\"format\":1,\"id\":"+quoted(s.id)+",\"title\":"+quoted(fitting(s.title).find_first_not_of(' ')==std::string::npos?"Untitled":fitting(s.title))+",\"artist\":"+quoted(fitting(s.artist))+",\"charter\":"+quoted(fitting(s.charter))+",\"genre\":"+num(s.genre)+",\"tempo\":"+quoted(tempo)+",\"levels\":{";
    bool first=true;
    for(int d=0;d<4;++d)if(!c.dat[d].empty()){o+=std::string(first?"":",")+"\""+custom::kLevels[d]+"\":"+num(std::max(1,levelOf(s,d)));first=false;}
    const double from=std::clamp(s.from,0.,std::max(0.,s.end-3)),to=std::clamp(s.to,from+2.1,std::max(from+2.1,s.end));
    return o+"},\"volume\":"+num(std::max(1,s.volume))+",\"preview\":["+num(std::floor(from*1000))+","+num(std::floor(to*1000))+"],\"hitsound\":42}\n";
}
/** A number that no other song has. */
inline std::string freshId(){
    std::random_device r;
    std::string s;
    for(int i=0;i<24;++i)s+="abcdefghijkmnpqrstuvwxyz23456789"[r()&31];
    return s;
}
/**
 * The file of a song.
 * @param share  Without the sound file that it was made from.
 */
inline std::string packSong(const Song& s,const Sound& w,bool share){
    const auto c=chartsOf(s);
    Zip z;
    z.add("song.json",aboutText(s,c),false);
    z.add("music.gcm",custom::tight::pack(musicOf(s,w.file)),false);
    if(!w.cover.empty())z.add("cover."+w.coverKind,w.cover,false);
    for(int d=0;d<4;++d){
        if(!c.dat[d].empty())z.add(std::string(custom::kLevels[d])+".dat",c.dat[d],true);
        if(!c.ext[d].empty())z.add(std::string(custom::kLevels[d])+"_ext.dat",c.ext[d],true);
    }
    if(share||w.source.empty()){                                       // only the finished music goes along, which begins where the song begins
        auto t=s;
        t.first=0;t.lead=0;t.fade=0;t.sound=std::max(1.6,s.sound+s.shift());
        z.add("editor/song.json",projectText(t,Sound{}),true);
    }else z.add("editor/song.json",projectText(s,w),true);
    if(s.keeps())for(int d=0;d<4;++d)if(const auto& k=(*s.kept)[size_t(d)];!k.empty()){z.add(std::string("editor/stage")+char('0'+d)+".dat",k,true);if(const auto& x=(*s.kept)[size_t(d)+4];!x.empty())z.add(std::string("editor/stage")+char('0'+d)+"_ext.dat",x,true);}
    if(!share&&!w.source.empty())z.add("editor/source."+w.kind,w.source,false);
    return z.done();
}
/** The file for the live picture: all four difficulties, whatever is missing, and no music. */
inline std::string packLive(Song s){
    for(auto& n:s.notes)if(!countNotes(n))n.push_back({int(s.place(s.end-.2)),0,'o'}); // the game takes no chart without notes
    const auto c=chartsOf(s,true);
    Zip z;
    z.add("song.json",aboutText(s,c),false);
    z.add("music.gcm",custom::tight::pack(Samples(size_t(kRate/10)*2)),false);
    for(int d=0;d<4;++d){z.add(std::string(custom::kLevels[d])+".dat",c.dat[d],false);if(!c.ext[d].empty())z.add(std::string(custom::kLevels[d])+"_ext.dat",c.ext[d],false);}
    return z.done();
}
constexpr size_t kSourceMost=150u<<20; ///< The largest sound file that a song can take along.
/** Writes a file so that the old one stays whole when something goes wrong. `look` may throw when it does not like the finished file, before the old one goes. */
inline void writeWhole(const fs::path& to,const std::string& bytes,const std::function<void(const fs::path&)>& look={}){
    std::error_code e;
    if(!to.parent_path().empty())fs::create_directories(to.parent_path(),e);
    const auto part=fs::path(to).concat(L".tmp");
    {std::ofstream f(part,std::ios::binary);f.write(bytes.data(),std::streamsize(bytes.size()));f.close();if(!f){fs::remove(part,e);throw Trouble{"The file could not be written. Is the folder read only, or the disk full?"};}}
    if(look)try{look(part);}catch(...){fs::remove(part,e);throw;}
    if(!MoveFileExW(part.c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING)){fs::remove(part,e);throw Trouble{"The file could not be replaced. Close the game if it is running, then try again."};}
}
/** Whether a song that was just saved can be opened again. Throws when not. */
inline void looksWhole(const fs::path& file){
    custom::Package p(file);
    custom::about(p);
    const auto text=p.read("editor/song.json",8u<<20);
    std::string kind;
    try{kind=JsonReader(text).read()["source"].value;}catch(const BadJson&){throw Trouble{"The song could not be saved: its part for the editor cannot be read."};}
    if(!kind.empty())p.read("editor/source."+kind,kSourceMost);
}
/** Opens a song, one of the editor or any other. */
inline void openSong(const fs::path& file,Song& s,Sound& w){
    s=Song{};w=Sound{};
    try{
        custom::Package p(file);
        const auto a=custom::about(p);
        for(const char* k:{"png","jpg"})if(w.cover.empty()&&p.has(std::string("cover.")+k)){w.cover=p.read(std::string("cover.")+k,20u<<20);w.coverKind=k;}
        const auto finished=[&]{for(const char* m:custom::kMusic)if(p.has(m))return custom::music(m,custom::bytesOf(p.read(m,120u<<20)));throw Trouble{"The song has no music."};};
        s.id=a.id;s.title=a.title;s.artist=a.artist;s.charter=a.charter;s.genre=a.genre;s.volume=a.volume;s.from=a.previewFrom/1000.;s.to=a.previewTo/1000.;
        for(int d=0;d<4;++d)s.level[d]=a.levels[d];
        if(p.has("editor/song.json")){
            const auto text=p.read("editor/song.json",8u<<20);
            const auto j=JsonReader(text).read();
            const auto n=[](const Json& v,double least,double most,double other){double x=other;const auto& t=v.value;if(!t.empty())if(std::from_chars(t.data(),t.data()+t.size(),x).ec!=std::errc{}||!(x>=least&&x<=most))x=other;return x;};
            s.tempo=n(j["tempo"],20,999,120);s.first=n(j["first"],0,600,0);s.sound=n(j["sound"],0,600,0);s.lead=int(n(j["lead"],0,400,0));s.end=n(j["end"],5,420,60);s.fade=n(j["fade"],0,60,3);s.from=n(j["from"],0,600,0);s.to=n(j["to"],0,600,15);
            const auto& l=j["levels"].items;const auto& t=j["notes"].items;
            for(size_t d=0;d<4;++d){s.level[d]=d<l.size()?int(n(l[d],0,15,0)):0;if(d<t.size())s.notes[d]=textNotes(t[d].value);}
            for(auto& x:j["sections"].items){
                Section q;
                q.bar=int(n(x["bar"],0,5000,0));q.scene=int(n(x["scene"],0,kSceneCount-1,0));q.palette=int(n(x["colors"],0,kPaletteCount-1,0));q.energy=int(n(x["energy"],0,2,1));q.camera=int(n(x["camera"],0,kCameraCount-1,1));q.move=int(n(x["move"],0,kMoveCount-1,1));
                q.seed=unsigned(n(x["seed"],0,4294967295.,1));q.name=x["name"].value.substr(0,60);
                q.enter=int(n(x["enter"],0,ENTERS-1,0));q.pattern=int(n(x["pattern"],-1,7,-1));q.from=x["from"].value.substr(0,60);q.take=int(n(x["take"],0,2000,0));q.tinted=int(n(x["tinted"],0,1,0));
                for(auto& y:x["extra"].items){
                    if(q.extra.size()>=12)break;
                    Layer z;
                    z.object=y["object"].value.substr(0,60);z.way=int(n(y["way"],0,WAYS-1,0));z.size=int(n(y["size"],0,4,2));z.amount=int(n(y["amount"],0,2,1));z.color=int(n(y["color"],0,5,0));z.motion=int(n(y["motion"],0,4,0));z.lines=int(n(y["lines"],0,3,0));
                    if(findObject(z.object)>=0)q.extra.push_back(z);
                }
                if(s.sections.empty()?q.bar==0:q.bar>s.sections.back().bar)s.sections.push_back(q);
            }
            for(auto& x:j["moments"].items){
                if(s.moments.size()>=600)break;
                Moment m;
                m.at=int(n(x["at"],0,2e6,0));m.len=int(n(x["len"],6,64*kBeat,kBeat));m.kind=int(n(x["kind"],0,Moment::KINDS-1,0));m.color=int(n(x["color"],0,5,1));m.power=int(n(x["power"],0,2,1));m.object=x["object"].value.substr(0,90);
                s.moments.push_back(m);
            }
            std::stable_sort(s.moments.begin(),s.moments.end(),[](auto& a,auto& b){return a.at<b.at;});
            if(s.sections.empty()){Section whole;whole.name="Stage";s.sections={whole};} // everything counts on one that begins with the song
            if(n(j["kept"],0,1,0)>0){
                std::array<std::string,8> old;
                for(int d=0;d<4;++d)if(const auto k=std::string("editor/stage")+char('0'+d)+".dat";p.has(k)){old[size_t(d)]=p.read(k,16u<<20);if(const auto x=std::string("editor/stage")+char('0'+d)+"_ext.dat";p.has(x))old[size_t(d)+4]=p.read(x,8u<<20);custom::check(custom::bytesOf(old[size_t(d)]),custom::bytesOf(old[size_t(d)+4]),[](auto&){return true;});}
                if(!old[2].empty())s.kept=std::make_shared<const std::array<std::string,8>>(std::move(old));
            }
            const auto kind=j["source"].value;
            if(!kind.empty()&&kind.size()<6&&kind.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789")==kind.npos&&p.has("editor/source."+kind)){
                w.source=p.read("editor/source."+kind,kSourceMost);w.kind=kind;
                wchar_t dir[MAX_PATH];
                GetTempPathW(MAX_PATH,dir);
                const auto temp=fs::path(dir)/(L"gcsong-"+std::to_wstring(GetCurrentProcessId())+L"."+std::wstring(kind.begin(),kind.end()));
                writeWhole(temp,w.source);
                std::error_code e;
                try{w.file=readMusic(temp);}catch(...){fs::remove(temp,e);throw;}
                fs::remove(temp,e);
            }else{                                                     // the finished music: it begins where the song begins
                w.file=finished();
            }
        }else{                                                         // a song that was made in another way
            w.file=finished();
            double length=0;
            std::array<std::string,8> charts;
            for(int d=0;d<4;++d){
                const std::string k=custom::kLevels[d];
                if(!p.has(k+".dat"))continue;
                const auto l=custom::level(p,d,[](auto&){return true;});
                Stage old;
                s.notes[d]=readChart(l.chart,l.more,old);
                charts[size_t(d)]=l.chart;charts[size_t(d)+4]=l.more;s.tempo=old.tempo;length=std::max(length,l.found.duration);
            }
            if(charts[2].empty())throw Trouble{"The song has no HARD chart, so it cannot be opened here."};
            s.kept=std::make_shared<const std::array<std::string,8>>(std::move(charts));
            s.end=std::min(length,double(w.file.size()/2)/kRate);s.fade=0;
            s.first=0;s.lead=0;s.sound=10;
            Section whole;whole.name="Stage";s.sections={whole};
        }
    }catch(const custom::Refused& r){throw Trouble{"This song cannot be opened: "+r.why+"."};}
    catch(const BadJson&){throw Trouble{"This song cannot be opened: the part for the editor is damaged."};}
    w.heard=listen(w.file);
}
/** A new song out of a sound file: everything that can be found out by itself is filled in. */
inline void newSong(const fs::path& file,Song& s,Sound& w){
    s=Song{};w=Sound{};
    std::error_code e;
    if(const auto size=fs::file_size(file,e);!e&&size>kSourceMost)throw Trouble{"This sound file is larger than 150 MB, and the song takes it along. Save it as FLAC or MP3, and use that one."};
    w.file=readMusic(file);
    w.source=content(file);
    w.kind=file.extension().string().substr(1);
    for(char& c:w.kind)c=char(std::tolower(static_cast<unsigned char>(c)));
    w.heard=listen(w.file);
    const auto p=findPulse(w.heard);
    s.id=freshId();
    s.tempo=p.tempo;s.first=p.first;s.sound=firstSound(w.file);s.settle();
    s.end=std::min(lastSound(w.file)+s.shift(),double(custom::kLongest)-5);
    s.fade=lastSound(w.file)+s.shift()>s.end+1?4:.5;
    const auto name=file.stem().u8string();
    std::string t(name.begin(),name.end());
    for(size_t a;(a=t.rfind('['))!=t.npos&&t.back()==']'&&a>0;){t.erase(a);while(!t.empty()&&t.back()==' ')t.pop_back();} // such as "[FLAC]"
    {size_t k=0;while(k<t.size()&&t[k]>='0'&&t[k]<='9')++k;if(k&&k<4&&t.compare(k,3," - ")==0)t.erase(0,k+3);else if(k&&k<4&&t.compare(k,2,". ")==0)t.erase(0,k+2);} // the number of a track
    if(const auto at=t.find(" - ");at!=t.npos){s.artist=t.substr(0,at);s.title=t.substr(at+3);}else s.title=t;
    const auto parts=findParts(w.heard,s.tempo,s.shift(),s.bars());
    s.sections=planStage(s,parts);
    s.moments=planMoments(s,slotsOf(w.heard,s.tempo,s.shift(),s.bars()*16),parts);
    auto best=std::find_if(parts.begin(),parts.end(),[](auto& p){return p.kind==Found::CHORUS;});
    if(best==parts.end())best=std::max_element(parts.begin(),parts.end(),[](auto& a,auto& b){return a.energy<b.energy;});
    if(best!=parts.end()){s.from=best->bar*s.bar();s.to=std::min(s.end,s.from+std::max(8.,std::ceil(14/s.bar())*s.bar()));}
}
}
