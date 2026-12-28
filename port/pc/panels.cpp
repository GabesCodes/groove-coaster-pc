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
#include <algorithm>
#include <cmath>
#include <utility>
#undef GetTickCount

namespace pc {
namespace {
constexpr int kAcross=4,           ///< Stickers in a row.
    kDown=3,                       ///< Rows that are shown.
    kSongs=9;                      ///< Songs of the queue that are shown.
constexpr float kBottom=1132,      ///< Where the columns end, above the footer.
    kEdge=30;                      ///< Room at the left and right of a column on its own sheet, for the cursor.
constexpr Column kTab{44,632,kBottom}, ///< A column that is a tab of the page.
    kTabMiddle{60,600,kBottom};    ///< The middle there.
/** The columns beside each other: left edges, to the right of the window's middle, and widths. */
struct Columns {float chat,middle,queue,chatWide,middleWide,queueWide;};
/** Plans them. The talk gets the most. False when the window is too narrow, so that they are tabs. */
bool planColumns(float wide,float needs,Columns& c){
    constexpr float gap=44;
    const float all=std::min(wide-76,2180.f),room=all-2*gap;
    if(all<1690)return false;
    c.middleWide=needs?needs:room*.305f;
    c.chatWide=(room-c.middleWide)*.52f;
    c.queueWide=room-c.middleWide-c.chatWide;
    c.chat=-all/2;c.middle=c.chat+c.chatWide+gap;c.queue=c.middle+c.middleWide+gap;
    return true;
}
/** All cells of the stickers: the navigator's voice, then the pictures. */
std::vector<int> cells(){
    std::vector<int> all{kVoice};
    const auto& pictures=allStickers();
    all.insert(all.end(),pictures.begin(),pictures.end());
    return all;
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

float drawLevels(Sheet& s,int song,float x,float y,float size,bool names){
    const auto* data=song>=0&&song<=Avatars()->lastSong?Avatars()->Song(song):nullptr;
    if(data)for(int d=0;d<4;++d)if(chartThere(song,d)){
        const auto text=(names?std::wstring(difficultyName(d))+L" ":L"")+std::to_wstring(std::min(data->level[d],15));
        s.write(text,x,y,size,theme::difficulty(d),SIDE_LEFT,true);
        x+=s.widthOf(text,size,true)+(names?16.f:14.f);
    }
    return x;
}

TalkPanel::Does TalkPanel::update(const Moves& m){
    if(textOf!=roomVisit()){textOf=roomVisit();text.clear();back=0;}
    if(const auto lines=talkLines();lines!=seen){if(back)back=std::min(back+int(lines-seen),int(pc::talk().size())-1);seen=lines;}
    const auto all=cells();
    const int many=int(all.size()),rows=(many+kAcross-1)/kAcross;
    if(!m.typed.empty()){
        for(const wchar_t c:m.typed){
            if(c==8){if(!text.empty())text.pop_back();}
            else if(text.size()<kSayMost)text+=c;
        }
        at=kText;back=0;
        return CHANGED;
    }
    if(at==kSaid){
        if(m.right){beep("SE_MOVE");return LEAVES;}
        if(m.up){if(!begins){++back;beep("SE_MES_SEL");}}
        else if(m.down){if(back)--back;else at=top*kAcross;beep("SE_MES_SEL");}
        else if(m.button||m.left){at=kText;back=0;beep("SE_MES_SEL");}
        else return NOTHING;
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
    else if(m.up)at=at<0?std::min(many-1,(top+kDown-1)*kAcross):at>=kAcross?at-kAcross:pc::talk().empty()?at:kSaid;
    else if(m.down&&at>=0)at=at/kAcross<rows-1?std::min(many-1,at+kAcross):kText;
    else return NOTHING;
    if(at>=0)top=std::clamp(top,at/kAcross-kDown+1,at/kAcross);
    if(at!=before)beep("SE_MES_SEL");
    return CHANGED;
}
void TalkPanel::draw(Sheet& s,const Column& c,bool focus)const{
    const float hint=c.bottom-28,line=hint-66,tray=line-168,floor=tray-14,x=c.x,w=c.w;
    // What was said, from the newest one up.
    const auto& lines=pc::talk();
    const bool scrolls=focus&&at==kSaid;
    s.box(x-6,176,w+12,floor-176,0x7a180b38,10,scrolls?0xffffa3dc:0x55e3dcff);
    if(lines.empty()||!inRoom())s.write(L"Say hello!",c.middle(),(176+floor)/2-20,23,PAINT_FAINT,SIDE_MIDDLE);
    float y=floor-10;
    begins=true;
    for(size_t i=lines.size()-std::min(lines.size(),size_t(std::max(0,back)));i-->0;){
        const auto& l=lines[i];
        const auto next=[&](float h){y-=h;return y>=184;};
        begins=false;
        if(l.seat<0){
            if(!next(28))break;
            s.write(l.text,c.middle(),y,18,PAINT_YELLOW,SIDE_MIDDLE,false,w-20);
        }else{
            const float name=std::min(150.f,s.widthOf(l.name,20,true)),from=x+22+name;
            if(l.sticker){
                if(!next(48))break;
                s.write(l.name,x+10,y+10,20,seatColor(l.seat),SIDE_LEFT,true,150);
                if(l.sticker==kVoice)s.write(L"♪  the navigator speaks",from,y+10,20,PAINT_SOFT,SIDE_LEFT,false,360);
                else place(s,stickerPicture(l.sticker),from,y+2,168,42);
                if(l.times>1)theme::lettering(s,L"×"+std::to_wstring(l.times),l.sticker==kVoice?from+250:from+182,y+23,26,90,theme::pink,SIDE_LEFT,2);
            }else{
                const auto said=s.wrapped(l.text,21,w-38-name,w-42);
                if(!next(float(said.size())*28+4))break;
                s.write(l.name,x+10,y+1,20,seatColor(l.seat),SIDE_LEFT,true,150);
                for(size_t n=0;n<said.size();++n)s.write(said[n],n?x+26:from,y+float(n)*28,21,PAINT_WHITE,SIDE_LEFT,false,n?w-32:w-28-name);
            }
        }
        begins=i==0;
    }
    if(back)s.write(L"▼  newer",x+w-10,floor-30,16,theme::pink,SIDE_RIGHT,true);
    // The stickers
    const auto all=cells();
    const float step=(w+4)/float(kAcross);
    for(int row=0;row<kDown;++row)for(int n=0;n<kAcross;++n){
        const int i=(top+row)*kAcross+n;
        if(i>=int(all.size()))continue;
        const float left=x+float(n)*step,cell=tray+float(row)*52,wide=step-4;
        const bool on=focus&&at==i;
        s.box(left,cell,wide,48,on?0xf08d166f:0xb521134d,8,on?0xffffa3dc:0x55e3dcff);
        if(all[size_t(i)]==kVoice){
            theme::icon(s,L"Effects and voices",left+30,cell+24,26);
            s.write(L"Voice",left+56,cell+10,21,PAINT_WHITE,SIDE_LEFT,true,wide-60);
        }else{
            const float high=std::min(38.f,(wide-10)/4);
            place(s,stickerPicture(all[size_t(i)]),left+(wide-high*4)/2,cell+24-high/2,high*4,high);
        }
    }
    const int rows=(int(all.size())+kAcross-1)/kAcross;
    const float bar=152.f*float(kDown)/float(rows);
    s.box(x+w+4,tray,4,152,0x40e3dcff,2);
    s.box(x+w+4,tray+(152-bar)*float(top)/float(std::max(1,rows-kDown)),4,bar,theme::pink,2);
    // The line to type
    const bool on=focus&&at==kText;
    theme::strip(s,line,54,on,x,w);
    if(text.empty())s.write(on?L"Type something…":L"T: write",x+20,line+11,24,PAINT_FAINT);
    else{
        // The end of a long text stays visible.
        size_t from=0;
        while(from<text.size()&&s.widthOf(text.substr(from),24)>w-60)++from;
        s.write(text.substr(from)+(on?L"|":L""),x+20,line+11,24,PAINT_WHITE,SIDE_LEFT,false,w-40);
    }
    if(!focus&&talkMode()!=TALK_ALL)s.write(talkMode()==TALK_SILENT?L"Sounds of the others are off.":L"Texts and stickers of the others are off.",c.middle(),hint,18,PAINT_YELLOW,SIDE_MIDDLE);
    else s.write(scrolls?L"Up and down: older and newer.  Button: write.":on?L"Enter: send.  Up: stickers, then what was said.":focus?L"Button: send, as often as you like.":L"1 to 9 send the first stickers from anywhere.",
                 c.middle(),hint,18,PAINT_SOFT,SIDE_MIDDLE,false,w);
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
std::wstring QueuePanel::does()const{
    const auto all=commands();
    if(at<int(all.size()))return all[size_t(at)]==PRESS_ADD?canQueue()?L"Add a song":L"":L"Change";
    const size_t n=size_t(at)-all.size();
    return n>=roomQueue().size()?L"":isHost()?L"Play, move or remove":roomQueue()[n].seat==mySeat()?L"Remove":L"";
}
void QueuePanel::draw(Sheet& s,const Column& c,bool focus){
    const auto all=commands();
    const auto& songs=roomQueue();
    const int first=int(all.size());
    const float x=c.x,w=c.w,middle=c.middle();
    at=std::clamp(at,0,first+int(songs.size())-1);
    top=std::clamp(top,0,std::max(0,int(songs.size())-kSongs));
    float y=182;
    for(int i=0;i<first;++i,y+=60){
        const bool on=focus&&at==i;
        switch(all[size_t(i)]){
        case PRESS_ADD:theme::button(s,x+10,y,w-20,L"Add a song…",L"",on,canQueue());break;
        case PRESS_LOCK:theme::button(s,x+10,y,w-20,L"Others can add songs",queueLocked()?L"No":L"Yes",on);break;
        case PRESS_ORDER:theme::button(s,x+10,y,w-20,L"Next song",queueDraws()?L"By lot":L"In order",on);break;
        }
    }
    y+=8;
    if(songs.empty()){
        s.write(!inRoom()?L"":queueLocked()&&!isHost()?L"Only the host adds songs here.":L"Nothing waits here yet.\nAdd songs, and they come one after the other.",middle,y+110,22,PAINT_FAINT,SIDE_MIDDLE);
        return;
    }
    s.write(std::to_wstring(songs.size())+(songs.size()==1?L" song waits":L" songs wait")+(queueDraws()?L", the next one is drawn by lot":L""),middle,y,19,PAINT_SOFT,SIDE_MIDDLE);
    y+=30;
    for(int i=0;i<kSongs&&top+i<int(songs.size());++i,y+=77){
        const auto& q=songs[size_t(top+i)];
        const bool on=focus&&at==first+top+i;
        theme::strip(s,y,71,on,x,w);
        theme::lettering(s,std::to_wstring(top+i+1),x+32,y+35,24,40,top+i||queueDraws()?PAINT_SOFT:PAINT_YELLOW,SIDE_MIDDLE);
        placeThumb(s,q.song,x+58,y+7,57);
        const auto* data=q.song>=0&&q.song<=Avatars()->lastSong?Avatars()->Song(q.song):nullptr;
        s.write(data?gameText(data->title):L"A song you do not have",x+130,y+7,23,on?PAINT_WHITE:PAINT_SOFT,SIDE_LEFT,true,w-240);
        const float end=drawLevels(s,q.song,x+130,y+41,18,false);
        s.write(data?gameText(data->artist):L"",end+12,y+42,17,PAINT_FAINT,SIDE_LEFT,false,x+w-118-end);
        theme::tag(s,x+w-92,y+17,54,std::to_wstring(q.seat+1)+L"P",seatColor(q.seat));
    }
    if(top+kSongs<int(songs.size()))s.write(L"▼",middle,y,18,PAINT_SOFT,SIDE_MIDDLE);
}

bool Hall::together()const{Columns c;return withRoom()&&planColumns(pageWidth(),needs(),c);}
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
    auto now=shows()+L"/"+std::to_wstring(castCount())+L"/"+std::to_wstring(talkCount())+L"/"+std::to_wstring(inRoom())+std::to_wstring(isHost());
    return (std::exchange(last,now)!=now)|changed;
}
void Hall::draw(Sheet& s){
    theme::page(s,heading());
    if(column==TALK)heard=talkCount();
    if(!withRoom())theme::tabs(s,{tab()},0,true);
    else theme::tabs(s,{heard==talkCount()?L"Chat":L"Chat ●",tab(),roomQueue().empty()?L"Queue":L"Queue ●"},column,true);
    if(column==MIDDLE)drawMiddle(s,kTabMiddle,true);
    else if(column==TALK)talk.draw(s,kTab,true);
    else queue.draw(s,kTab,true);
}
std::vector<Pane> Hall::panes(float wide){
    Columns c;
    if(!withRoom()||!planColumns(wide,needs(),c))return {};
    heard=talkCount();
    const float own=needs();       // such a middle draws as on a page alone
    auto common=std::to_wstring(isHost())+std::to_wstring(canQueue())+std::to_wstring(talkMode())+L"/"+std::to_wstring(talkCount());
    for(int n=0;n<kSeats;++n)common+=L"/"+playerName(n);
    constexpr float top=96,high=kBottom+18-top;
    // What can be done now
    using H=theme::Hint;
    const auto does_=column==TALK?talk.does():column==QUEUE?queue.does():does();
    std::vector<H> hints;
    if(column!=MIDDLE||!own)hints.push_back({H::STICK,L"",column==TALK?talk.moves():L"Choose"}); // the result of a match has nothing to choose
    hints.push_back({H::SIDEWAYS,L"",L"Columns"});
    if(!does_.empty())hints.push_back({H::BUTTON,L"",does_});
    if(column!=TALK){hints.push_back({H::KEY,L"T",L"Write"});hints.push_back({H::KEY,L"1 – 9",L"Stickers"});}
    hints.push_back({H::KEY,L"Esc",column==MIDDLE?own>0?L"Go on":L"Back to the songs":L"Room"});
    const auto tabOver=[](Sheet& s,const wchar_t* name,float w,bool on){theme::tabs(s,{name},0,on,kEdge-16,w+20);};
    return {
        {c.chat-kEdge,top,c.chatWide+2*kEdge,high,talk.looks()+common+std::to_wstring(column==TALK),
            [=,this](Sheet& s){tabOver(s,L"Chat",c.chatWide,column==TALK);talk.draw(s,{kEdge,c.chatWide,kBottom},column==TALK);}},
        {own?c.middle:c.middle-kEdge,top,own?own:c.middleWide+2*kEdge,high,shows()+std::to_wstring(column==MIDDLE),
            [=,this](Sheet& s){
                if(own)theme::tabs(s,{tab()},0,column==MIDDLE);else tabOver(s,tab(),c.middleWide,column==MIDDLE);
                drawMiddle(s,own?kTabMiddle:Column{kEdge,c.middleWide,kBottom},column==MIDDLE);
            }},
        {c.queue-kEdge,top,c.queueWide+2*kEdge,high,queue.looks()+common+std::to_wstring(column==QUEUE)+L"/"+std::to_wstring(castCount()),
            [=,this](Sheet& s){tabOver(s,L"Queue",c.queueWide,column==QUEUE);queue.draw(s,{kEdge,c.queueWide,kBottom},column==QUEUE);}},
        {-700,1160,1400,118,std::to_wstring(column)+does_+hints[0].does,[=](Sheet& s){theme::hints(s,hints,700,1216);}}};
}
void Hall::drawLive(){
    Columns c;
    if(withRoom()&&planColumns(pageWidth(),needs(),c)){
        const bool own=needs()>0;
        const Column place=own?kTabMiddle:Column{kEdge,c.middleWide,kBottom};
        const float from=360+(own?c.middle:c.middle-kEdge);
        drawStickers([&](int seat,float& x,float& y){const bool there=spot(seat,place,x,y);x+=from;return there;});
    }else if(column==MIDDLE)drawStickers([this](int seat,float& x,float& y){return spot(seat,kTabMiddle,x,y);});
}
}
