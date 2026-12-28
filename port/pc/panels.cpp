/**
 * @file
 * The columns of a room, see `panels.hpp`. Their looks are those of the other pages: strips for data, ribbons for commands.
 */
#include "theme.hpp"
#include "../../decomp/src/result.h"
#include "cast.hpp"
#include "finder.hpp"
#include "panels.hpp"
#include "records.hpp"
#include "wide.hpp"
#include <objidl.h>
namespace Gdiplus{using std::max;using std::min;}
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <utility>
#undef GetTickCount

namespace pc {
namespace {
constexpr int kAcross=4,           ///< Stickers in a row.
    kDown=3,                       ///< Rows that are shown.
    kSongs=9;                      ///< Songs of the queue that are shown.
constexpr float kLeft=44,          ///< Left edge of the columns.
    kWide=632;                     ///< Their width.
/** All cells of the stickers: the navigator's voice, then the pictures. */
std::vector<int> cells(){
    std::vector<int> all{kVoice};
    const auto& pictures=allStickers();
    all.insert(all.end(),pictures.begin(),pictures.end());
    return all;
}
/** Width of a text as Sheet::write() draws it. */
float widthOf(Sheet& s,const std::wstring& text,float size,bool bold){
    static const Gdiplus::FontFamily latin(L"Segoe UI"),japanese(L"Yu Gothic UI");
    const bool far_=std::any_of(text.begin(),text.end(),[](wchar_t c){return c>=0x2e80;});
    const auto& family=far_&&japanese.IsAvailable()?japanese:latin;
    const Gdiplus::Font font(family.IsAvailable()?&family:Gdiplus::FontFamily::GenericSansSerif(),size,bold?Gdiplus::FontStyleBold:Gdiplus::FontStyleRegular,Gdiplus::UnitPixel);
    Gdiplus::StringFormat format(Gdiplus::StringFormat::GenericTypographic());
    format.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap|Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
    Gdiplus::RectF box;
    s.graphics().MeasureString(text.c_str(),-1,&font,Gdiplus::PointF(0,0),&format,&box);
    return box.Width;
}
/** Breaks a text into lines. The first one has less room. */
std::vector<std::wstring> wrap(Sheet& s,const std::wstring& text,float size,float first,float rest){
    std::vector<std::wstring> out;
    size_t from=0;
    while(from<text.size()&&out.size()<6){
        const float room=out.empty()?first:rest;
        size_t end=text.size();
        // Halves the piece until it fits, then lets it grow again letter by letter.
        size_t low=from+1,high=text.size();
        while(low<high){
            const size_t middle=(low+high+1)/2;
            if(widthOf(s,text.substr(from,middle-from),size,false)<=room)low=middle;else high=middle-1;
        }
        end=low;
        if(end<text.size()){
            const auto gap=text.rfind(L' ',end);
            if(gap!=text.npos&&gap>from)end=gap+1;
            if(text[end-1]>=0xd800&&text[end-1]<0xdc00&&end>from+1)--end; // not through the middle of a letter
        }
        out.push_back(text.substr(from,end-from));
        from=end;
    }
    return out;
}
}
unsigned seatColor(int seat){
    static constexpr unsigned tint[kSeats]={0xff39d5e8,0xffff7fb4,0xffffc93c,0xff8fe36b};
    return tint[seat&3];
}
std::wstring playerName(int seat){
    const auto& p=roomPlayer(seat);
    wchar_t out[40]{};
    MultiByteToWideChar(932,0,p.name.data(),int(p.name.size()),out,39);
    return *out?out:L"Guest";
}
std::wstring rateOf(unsigned points){
    const int goal=GoalOf(float(points));
    return rankName(goal?2-goal:2+RankOf(float(points)));
}
bool stickerKeys(const std::wstring& typed){
    bool any=false;
    for(const wchar_t c:typed)if(c>=L'1'&&c<=L'9'){
        const size_t n=size_t(c-L'1');
        if(n<allStickers().size())any|=sendSticker(allStickers()[n]);
    }
    return any;
}
void drawStickers(const std::function<bool(int,float&,float&)>& spot){
    if(talkMode()==TALK_OFF)return;
    const auto now=GetTickCount64();
    for(int seat=0;seat<kSeats;++seat){
        const auto& p=roomPlayer(seat);
        float x=0,y=0;
        if(!p.sticker||p.sticker==kVoice||now-p.stuck>2600||!spot(seat,x,y))continue;
        const float t=float(now-p.stuck)/1000;
        // It jumps in, a little too large at first, trembles when it is sent again and again, and fades.
        const float size=t<.09f?.35f+t/.09f*.85f:t<.2f?1.2f-(t-.09f)/.11f*.2f:1,alpha=t>2.1f?1-(t-2.1f)/.5f:1,
            shake=t<.35f?std::sin(t*70)*std::min(9.f,1.5f*float(p.stickers))*(1-t/.35f):0,rise=t>2.1f?(t-2.1f)*30:0;
        showSprite(spriteOf(stickerPicture(p.sticker)),x+shake,y-rise,256*size,64*size,alpha);
    }
}

TalkPanel::Does TalkPanel::update(const Moves& m){
    const auto all=cells();
    const int many=int(all.size()),rows=(many+kAcross-1)/kAcross;
    if(!m.typed.empty()){
        for(const wchar_t c:m.typed){
            if(c==8){if(!text.empty())text.pop_back();}
            else if(text.size()<kSayMost)text+=c;
        }
        at=-1;
        return CHANGED;
    }
    if(m.button){
        if(at>=0){if(!sendSticker(all[size_t(at)]))beep("SE_CANCEL");return CHANGED;}
        sayText(text);
        text.clear();
        return CHANGED;
    }
    if(m.right&&(at<0||at%kAcross==kAcross-1||at==many-1)){beep("SE_MOVE");return LEAVES;}
    const int before=at;
    if(m.left&&at>0&&at%kAcross)--at;
    else if(m.right)++at;
    else if(m.up)at=at<0?std::min(many-1,(top+kDown-1)*kAcross):at>=kAcross?at-kAcross:at;
    else if(m.down&&at>=0)at=at/kAcross<rows-1?std::min(many-1,at+kAcross):-1;
    else return NOTHING;
    if(at>=0)top=std::clamp(top,at/kAcross-kDown+1,at/kAcross);
    if(at!=before)beep("SE_MES_SEL");
    return CHANGED;
}
void TalkPanel::draw(Sheet& s,bool focus)const{
    // What was said, from the newest one up.
    float y=744;
    const auto& lines=pc::talk();
    if(lines.empty()||!inRoom())s.write(L"Say hello!",360,430,24,PAINT_FAINT,SIDE_MIDDLE);
    s.box(kLeft-8,176,kWide+16,576,0x7a180b38,10,0x55e3dcff);
    for(size_t i=lines.size();i-->0;){
        const auto& l=lines[i];
        if(l.seat<0){
            y-=28;
            if(y<184)break;
            s.write(l.text,360,y,19,PAINT_YELLOW,SIDE_MIDDLE,false,kWide-20);
            continue;
        }
        const float name=std::min(150.f,widthOf(s,l.name,20,true));
        if(l.sticker){
            y-=48;
            if(y<184)break;
            s.write(l.name,kLeft+8,y+10,20,seatColor(l.seat),SIDE_LEFT,true,150);
            const float x=kLeft+20+name;
            if(l.sticker==kVoice)s.write(L"♪  the navigator speaks",x,y+10,20,PAINT_SOFT,SIDE_LEFT,false,360);
            else place(s,stickerPicture(l.sticker),x,y+2,168,42);
            if(l.times>1)theme::lettering(s,L"×"+std::to_wstring(l.times),l.sticker==kVoice?x+250:x+182,y+23,26,90,theme::pink,SIDE_LEFT,2);
            continue;
        }
        const auto said=wrap(s,l.text,22,kWide-36-name,kWide-40);
        y-=float(said.size())*28+4;
        if(y<184)break;
        s.write(l.name,kLeft+8,y+1,20,seatColor(l.seat),SIDE_LEFT,true,150);
        for(size_t n=0;n<said.size();++n)s.write(said[n],n?kLeft+24:kLeft+20+name,y+float(n)*28,22,PAINT_WHITE,SIDE_LEFT,false,n?kWide-30:kWide-26-name);
    }
    // The stickers
    const auto all=cells();
    for(int row=0;row<kDown;++row)for(int n=0;n<kAcross;++n){
        const int i=(top+row)*kAcross+n;
        if(i>=int(all.size()))continue;
        const float x=kLeft+float(n)*158,cell=768+float(row)*52;
        const bool on=focus&&at==i;
        s.box(x,cell,154,48,on?0xf08d166f:0xb521134d,8,on?0xffffa3dc:0x55e3dcff);
        if(all[size_t(i)]==kVoice){
            theme::icon(s,L"Effects and voices",x+30,cell+24,26);
            s.write(L"Voice",x+56,cell+10,21,PAINT_WHITE,SIDE_LEFT,true,92);
        }else place(s,stickerPicture(all[size_t(i)]),x+5,cell+6,144,36);
    }
    const int rows=(int(all.size())+kAcross-1)/kAcross;
    const float bar=156.f*float(kDown)/float(rows);
    s.box(kLeft+kWide+3,768,5,152,0x55e3dcff,2);
    s.box(kLeft+kWide+3,768+(152-bar)*float(top)/float(std::max(1,rows-kDown)),5,bar,theme::pink,2);
    // The line to type
    const bool on=focus&&at<0;
    theme::strip(s,936,54,on,kLeft,kWide);
    if(text.empty())s.write(on?L"Type something…":L"T: write",kLeft+20,947,24,PAINT_FAINT);
    else{
        // The end of a long text stays visible.
        size_t from=0;
        while(from<text.size()&&widthOf(s,text.substr(from),24,false)>kWide-60)++from;
        s.write(text.substr(from)+(on?L"|":L""),kLeft+20,947,24,PAINT_WHITE,SIDE_LEFT,false,kWide-40);
    }
    s.write(on?L"Enter: send.  Up: stickers.  Esc: back to the middle.":focus?L"Button: send, as often as you like.":L"1 to 9 send the first stickers from anywhere.",360,1004,19,PAINT_SOFT,SIDE_MIDDLE);
    if(talkMode()!=TALK_ALL)s.write(talkMode()==TALK_SILENT?L"Sounds of the others are off.":L"Texts and stickers of the others are off.",360,1034,19,PAINT_YELLOW,SIDE_MIDDLE);
}

std::vector<QueuePanel::Press> QueuePanel::commands(){
    std::vector<Press> all{PRESS_ADD};
    if(isHost())all.insert(all.end(),{PRESS_LOCK,PRESS_ORDER});
    return all;
}
TalkPanel::Does QueuePanel::update(const Moves& m){
    const auto all=commands();
    const int first=int(all.size()),many=first+int(roomQueue().size());
    at=std::clamp(at,0,many-1);
    if(m.left){beep("SE_MOVE");return TalkPanel::LEAVES;}
    if(m.up||m.down){
        at=(at+(m.up?many-1:1))%many;
        beep("SE_MOVE");
        if(at>=first)top=std::clamp(top,std::max(0,at-first-kSongs+1),at-first);
        return TalkPanel::CHANGED;
    }
    if(!m.button)return TalkPanel::NOTHING;
    if(at<first){
        switch(all[size_t(at)]){
        case PRESS_ADD:
            if(!canQueue()){beep("SE_CANCEL");break;}
            beep("SE_KETTEI");
            lookingAt(WHERE_PICKING);
            openPicker([](int song,int){queueSong(song);},false);
            break;
        case PRESS_LOCK:beep("SE_KETTEI");lockQueue(!queueLocked());break;
        case PRESS_ORDER:beep("SE_KETTEI");drawQueue(!queueDraws());break;
        }
        return TalkPanel::CHANGED;
    }
    const auto entry=roomQueue()[size_t(at-first)];
    if(!isHost()&&entry.seat!=mySeat()){beep("SE_CANCEL");return TalkPanel::CHANGED;}
    beep("SE_KETTEI");
    const auto* data=Avatars()->Song(entry.song);
    openPage(std::make_unique<Menu>(data?gameText(data->title):L"A song",[entry,n=at-first]{
        // The queue may change while this is open, so the song is looked for again.
        const auto where=[entry,n]{
            const auto& q=roomQueue();
            if(n<int(q.size())&&q[size_t(n)]==entry)return n;
            const auto found=std::find(q.begin(),q.end(),entry);
            return found==q.end()?-1:int(found-q.begin());
        };
        const auto close=[](std::function<void()> what){return [what]{what();closePage();};};
        std::vector<Row> rows;
        const int here=where();
        if(here>=0&&isHost()){
            rows.push_back({L"Play it now",L"",L"Instead of the song that is chosen.",close([where]{playQueued(where());}),{}});
            if(here>0)rows.push_back({L"Move up",L"",L"To the top of the queue.",close([where]{moveQueued(where(),0);}),{}});
            if(here+1<int(roomQueue().size()))rows.push_back({L"Move down",L"",L"To the end of the queue.",close([where]{moveQueued(where(),int(roomQueue().size())-1);}),{}});
        }
        if(here>=0)rows.push_back({L"Remove",L"",L"Takes it out of the queue.",close([where]{unqueue(where());}),{}});
        rows.push_back({L"Back",L"",L"",[]{closePage();},{}});
        return rows;
    }));
    return TalkPanel::CHANGED;
}
void QueuePanel::draw(Sheet& s,bool focus){
    const auto all=commands();
    const auto& songs=roomQueue();
    const int first=int(all.size());
    at=std::clamp(at,0,first+int(songs.size())-1);
    top=std::clamp(top,0,std::max(0,int(songs.size())-kSongs));
    float y=182;
    for(int i=0;i<first;++i,y+=60){
        const bool on=focus&&at==i;
        switch(all[size_t(i)]){
        case PRESS_ADD:theme::button(s,54,y,612,L"Add a song…",L"",on,canQueue());break;
        case PRESS_LOCK:theme::button(s,54,y,612,L"Others can add songs",queueLocked()?L"No":L"Yes",on);break;
        case PRESS_ORDER:theme::button(s,54,y,612,L"Next song",queueDraws()?L"By lot":L"In order",on);break;
        }
    }
    y+=8;
    if(songs.empty()){
        s.write(!inRoom()?L"":queueLocked()&&!isHost()?L"Only the host adds songs here.":L"Nothing waits here yet.\nAdd songs, and they come one after the other.",360,y+110,23,PAINT_FAINT,SIDE_MIDDLE);
        return;
    }
    s.write(std::to_wstring(songs.size())+(songs.size()==1?L" song waits":L" songs wait")+(queueDraws()?L", the next one is drawn by lot":L""),360,y,20,PAINT_SOFT,SIDE_MIDDLE);
    y+=30;
    for(int i=0;i<kSongs&&top+i<int(songs.size())&&y<1080;++i,y+=78){
        const auto& q=songs[size_t(top+i)];
        const bool on=focus&&at==first+top+i;
        theme::strip(s,y,72,on,kLeft,kWide);
        theme::lettering(s,std::to_wstring(top+i+1),kLeft+34,y+36,26,40,top+i||queueDraws()?PAINT_SOFT:PAINT_YELLOW,SIDE_MIDDLE);
        place(s,jacketPicture(q.song),kLeft+60,y+7,58,58);
        const auto* data=q.song>=0&&q.song<=Avatars()->lastSong?Avatars()->Song(q.song):nullptr;
        s.write(data?gameText(data->title):L"A song you do not have",kLeft+132,y+8,24,on?PAINT_WHITE:PAINT_SOFT,SIDE_LEFT,true,390);
        std::wstring levels;
        if(data)for(int d=0;d<4;++d)if(chartThere(q.song,d))levels+=(levels.empty()?L"":L"  ")+std::to_wstring(std::min(data->level[d],15));
        s.write(levels,kLeft+132,y+42,18,PAINT_YELLOW);
        s.write(data?gameText(data->artist):L"",kLeft+260,y+42,18,PAINT_FAINT,SIDE_LEFT,false,260);
        theme::tag(s,kLeft+kWide-92,y+18,56,std::to_wstring(q.seat+1)+L"P",seatColor(q.seat));
    }
    if(top+kSongs<int(songs.size()))s.write(L"▼",360,1096,20,PAINT_SOFT,SIDE_MIDDLE);
}

bool Hall::update(const Moves& m){
    lookingAt(WHERE_ROOM);
    bool changed=false;
    if(!withRoom())column=MIDDLE;
    if(m.back&&column!=MIDDLE){beep("SE_CANCEL");column=MIDDLE;changed=true;}
    else if(column==TALK){
        const auto does=talk.update(m);
        if(does==TalkPanel::LEAVES)column=MIDDLE;
        changed=does!=TalkPanel::NOTHING;
    }else{
        if(withRoom()&&m.typed.find_first_of(L"tT")!=m.typed.npos){column=TALK;talk.type();beep("SE_MOVE");return true;}
        if(withRoom()&&stickerKeys(m.typed))changed=true;
        if(column==QUEUE){
            const auto does=queue.update(m);
            if(does==TalkPanel::LEAVES)column=MIDDLE;
            changed|=does!=TalkPanel::NOTHING;
        }else if(withRoom()&&(m.left||m.right)){
            column=m.left?TALK:QUEUE;
            if(column==TALK)talk.type();
            beep("SE_MOVE");changed=true;
        }else changed|=middle(m);
    }
    auto now=shows()+L"/"+std::to_wstring(talkCount())+L"/"+std::to_wstring(inRoom())+std::to_wstring(isHost());
    return (std::exchange(last,now)!=now)|changed;
}
void Hall::draw(Sheet& s){
    theme::page(s,heading());
    const bool wide=wideNow();
    if(column==TALK||wide)heard=talkCount();
    if(!withRoom()||wide)theme::tabs(s,{tab()},0,column==MIDDLE);
    else theme::tabs(s,{heard==talkCount()?L"Chat":L"Chat ●",tab(),roomQueue().empty()?L"Queue":L"Queue ●"},column,true);
    if(wide||column==MIDDLE)drawMiddle(s,column==MIDDLE);
    else if(column==TALK)talk.draw(s,true);
    else queue.draw(s,true);
}
void Hall::drawSide(Sheet& s,bool right){
    theme::tabs(s,{right?L"Queue":L"Chat"},0,column==(right?QUEUE:TALK));
    if(right)queue.draw(s,column==QUEUE);
    else talk.draw(s,column==TALK);
}
std::wstring Hall::sideShows(bool right)const{
    std::wstring out=(right?queue.looks():talk.looks())+L"/"+std::to_wstring(column==(right?QUEUE:TALK))+std::to_wstring(inRoom())+std::to_wstring(isHost())+
        std::to_wstring(canQueue())+std::to_wstring(talkMode())+L"/"+std::to_wstring(talkCount());
    for(int n=0;n<kSeats;++n)out+=L"/"+playerName(n);
    return out;
}
void Hall::drawLive(){
    if(wideNow()||column==MIDDLE)drawStickers([this](int seat,float& x,float& y){return spot(seat,x,y);});
}
}
