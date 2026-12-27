/**
 * @file
 * Writes and reads plays, see `plays.hpp`.
 */
#include "plays.hpp"
#include "hd_image.hpp"
#include "numbers.hpp"
#include <algorithm>

namespace pc {
namespace {
constexpr std::uint8_t kMark[4]={'G','C','P','L'}; ///< The first four bytes.
constexpr int kLongest=60*60*20;   ///< No song has more frames, 20 minutes.
}
unsigned playSum(const void* data,size_t size,unsigned before){return crc32({static_cast<const char*>(data),size},before);}

PlayWriter::PlayWriter(const PlayHead& h):bytes(std::begin(kMark),std::end(kMark)){
    std::vector<std::uint8_t> in;
    for(int v:{h.song,h.difficulty,h.item,h.skin,h.sound,h.avatar,h.title,h.navigator,h.tune,h.tunes,h.judge})putSigned(in,v);
    putNumber(in,h.chart);putNumber(in,h.when);
    const auto size=std::min<size_t>(h.name.size(),32);
    putNumber(in,unsigned(size));
    in.insert(in.end(),h.name.begin(),h.name.begin()+ptrdiff_t(size));
    bytes.push_back('H');
    putNumber(bytes,unsigned(kPlayVersion));putNumber(bytes,unsigned(in.size()));
    bytes.insert(bytes.end(),in.begin(),in.end());
}
void PlayWriter::input(int frame,unsigned down){
    if(down==bits)return;
    bytes.push_back('I');
    putNumber(bytes,unsigned(frame-last));putNumber(bytes,down);
    last=frame;bits=down;
}
void PlayWriter::check(const PlayCheck& c){
    bytes.push_back('C');
    putNumber(bytes,unsigned(c.frame));putNumber(bytes,c.points);putNumber(bytes,c.chain);
    for(int i=0;i<4;++i)bytes.push_back(std::uint8_t(c.sum>>8*i));
}
void PlayWriter::known(int frame){bytes.push_back('N');putNumber(bytes,unsigned(frame));}
void PlayWriter::end(const PlayEnd& e){
    bytes.push_back('E');
    putNumber(bytes,unsigned(e.frames));putNumber(bytes,e.points);putNumber(bytes,e.chain);
    for(const unsigned n:e.hits)putNumber(bytes,n);
    bytes.push_back(e.cleared);
    const unsigned sum=playSum(bytes.data(),bytes.size());
    for(int i=0;i<4;++i)bytes.push_back(std::uint8_t(sum>>8*i));
}

bool PlayReader::next(){
    Taker t{bytes.data()+at,bytes.data()+bytes.size()};
    const auto sum=[&]{unsigned v=0;for(int i=0;i<4;++i)v|=t.byte()<<8*i;return v;};
    if(now==WAITING){
        for(const auto m:kMark)if(const unsigned b=t.byte();t.enough&&b!=m)t.good=false;
        if(t.byte()!='H'&&t.enough)t.good=false;
        if(t.number()!=unsigned(kPlayVersion)&&t.enough)t.good=false;
        const unsigned size=t.number();
        if(t.enough&&size>200)t.good=false;
        if(t.enough&&t.good){
            if(size_t(t.to-t.from)<size)return false;
            Taker in{t.from,t.from+size};
            auto& h=head_;
            for(int* v:{&h.song,&h.difficulty,&h.item,&h.skin,&h.sound,&h.avatar,&h.title,&h.navigator,&h.tune,&h.tunes,&h.judge})*v=in.either();
            h.chart=in.number();h.when=in.number();
            const unsigned letters=in.number();
            if(!in.enough||!in.good||letters>size_t(in.to-in.from)||h.difficulty<0||h.difficulty>3||h.song<0||h.judge<-1000||h.judge>1000)t.good=false;
            else h.name.assign(in.from,in.from+letters);
            t.from+=size;
        }
        if(t.good&&t.enough)now=PLAYING;
    }else switch(t.byte()){
    case 'I':{
        const unsigned step=t.number(),down=t.number();
        if(!t.enough)break;
        const int frame=(changes.empty()?0:changes.back().first)+int(std::min(step,unsigned(kLongest)));
        // Two changes in one frame, or more switches than there are, are nonsense. The first one may be in frame 0.
        if(down>1023||frame>kLongest||frame<known_||(!step&&!changes.empty()))t.good=false;
        else{changes.push_back({frame,down});known_=std::max(known_,frame);}
        break;
    }
    case 'C':{
        PlayCheck c{int(t.number()),t.number(),t.number(),0};
        c.sum=sum();
        if(!t.enough)break;
        if(c.frame<0||c.frame>kLongest||(!checks_.empty()&&c.frame<=checks_.back().frame))t.good=false;
        else{checks_.push_back(c);known_=std::max(known_,c.frame);} // it was judged, so everything up to there was sent
        break;
    }
    case 'N':{
        const unsigned frame=t.number();
        if(!t.enough)break;
        if(frame>unsigned(kLongest))t.good=false;
        else known_=std::max(known_,int(frame));
        break;
    }
    case 'E':{
        PlayEnd e;
        e.frames=int(t.number());e.points=t.number();e.chain=t.number();
        for(unsigned& n:e.hits)n=t.number();
        e.cleared=t.byte()!=0;
        const auto size=size_t(t.from-bytes.data());
        const unsigned want=sum();
        if(!t.enough)break;
        if(want!=playSum(bytes.data(),size)||t.from!=t.to)t.good=false;
        else{end_=e;now=ENDED;}
        break;
    }
    default:if(t.enough)t.good=false;
    }
    if(!t.good){now=DAMAGED;return false;}
    if(!t.enough)return false;
    at=size_t(t.from-bytes.data());
    return now!=ENDED;
}
PlayReader::State PlayReader::feed(const void* data,size_t size){
    if(now==DAMAGED||!size)return now;
    if(now==ENDED)return now=DAMAGED;
    const auto* p=static_cast<const std::uint8_t*>(data);
    bytes.insert(bytes.end(),p,p+size);
    while(at<bytes.size()&&next());
    return now;
}
unsigned PlayReader::down(int frame)const{
    const auto after=std::upper_bound(changes.begin(),changes.end(),frame,[](int f,auto& c){return f<c.first;});
    if(after==changes.begin())return 0;
    // Behind the end of a play that was cut off nobody holds anything for ever.
    if(now==DAMAGED&&frame>known_)return 0;
    return std::prev(after)->second;
}
const PlayCheck* PlayReader::checkAt(int frame)const{
    const auto after=std::upper_bound(checks_.begin(),checks_.end(),frame,[](int f,auto& c){return f<c.frame;});
    return after==checks_.begin()?nullptr:&*std::prev(after);
}
}
