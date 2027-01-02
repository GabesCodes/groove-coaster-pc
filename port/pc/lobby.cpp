/**
 * @file
 * The pages of a room, see `lobby.hpp`.
 */
#include "theme.hpp"
#include "../flow/flow.hpp"
#include "../../decomp/src/result.h"
#include "arrange.hpp"
#include "cast.hpp"
#include "finder.hpp"
#include "lobby.hpp"
#include "missions.hpp"
#include "panels.hpp"
#include "plays.hpp"
#include "recorder.hpp"
#include "records.hpp"
#include "room.hpp"
#include "seal.hpp"
#include "store.hpp"
#include "wide.hpp"
#include <objidl.h>
namespace Gdiplus{using std::max;using std::min;}
#include <gdiplus.h>
#include <algorithm>
#include <functional>
#include <map>
#include <utility>

namespace pc {
namespace {
constexpr unsigned kGood=0xff8fe36b,///< What is ready.
    kBad=0xffff7a6b;               ///< What is wrong.
/** "Hard 9" for a chart. */
std::wstring chartName(int song,int difficulty){
    const auto* s=song>=0&&song<=Avatars()->lastSong?Avatars()->Song(song):nullptr;
    return s?std::wstring(difficultyName(difficulty))+L" "+std::to_wstring(std::clamp(s->level[difficulty],1,15)):L"";
}
/** What the others read about a player in the room. */
std::pair<std::wstring,unsigned> stateOf(int seat){
    const auto& p=roomPlayer(seat);
    if(!p.linked&&seat!=mySeat())return {L"Connection lost",kBad};
    if(p.other)return {L"Other version",kBad};
    if(!p.known)return {L"Joining…",PAINT_FAINT};
    static const wchar_t* const phases[]={L"",L"Choosing",L"Loading",L"Waiting",L"Playing",L"Results",L"Left the match"};
    if(p.state.phase>PHASE_ROOM&&p.state.phase<PHASE_LEFT)return {phases[p.state.phase],PAINT_YELLOW};
    if(p.state.ready)return {L"READY",kGood};
    if(roomSong()>=0&&!p.state.playable)return {L"No such song",kBad};
    if(seat==mySeat())return {L"Not ready",PAINT_SOFT};
    // Somebody who does not answer may just look at something else.
    static const wchar_t* const places[]={L"Not ready",L"In the song list",L"Picks a song",L"Results",L"In the menus",L"Away"};
    return {places[p.state.where],p.state.where==WHERE_ROOM?PAINT_SOFT:p.state.where==WHERE_AWAY?PAINT_FAINT:PAINT_YELLOW};
}
/** All that the pages show of the players. */
std::wstring everything(){
    std::wstring out=roomTrouble()+whyNotReady()+(roomIsInternet()&&isHost()?roomDoor():L"")+std::to_wstring(roomSong())+L"/"+std::to_wstring(mySeat())+L"/"+std::to_wstring(hostSeat());
    for(int n=0;n<kSeats;++n){
        const auto& p=roomPlayer(n);
        out+=L"|"+std::to_wstring(p.here)+playerName(n)+std::to_wstring(p.avatar)+L","+std::to_wstring(p.title)+stateOf(n).first+std::to_wstring(p.state.difficulty)+
            (p.result.there&&p.resultRound==matchRound()?std::to_wstring(p.result.score):L"-");
    }
    return out;
}
/** Seat, avatar, title and name of a player, and something at the right. */
void drawPlayer(Sheet& s,int seat,float y,const std::wstring& under,const std::wstring& state,unsigned color,float x=60,float w=600){
    const auto& p=roomPlayer(seat);
    theme::strip(s,y,84,false,x,w);
    theme::tag(s,x+8,y+24,54,std::to_wstring(seat+1)+L"P",seatColor(seat));
    place(s,avatarPicture(p.avatar),x+86,y+12,60,60);
    placeTitle(s,p.title,x+160,y+7,212,28,SIDE_LEFT);
    theme::lettering(s,playerName(seat),x+162,y+56,30,210,PAINT_WHITE);
    s.write(under,x+w-26,y+9,17,PAINT_SOFT,SIDE_RIGHT,false,190);
    s.write(state,x+w-26,y+38,24,color,SIDE_RIGHT,true,196);
}
/** Notices when a page has to be drawn again. */
class Changes {
    std::wstring last;             ///< What it showed.
public:
    /** Whether this is something else than the last time. */
    bool operator()(std::wstring now){return std::exchange(last,now)!=now;}
};

/** The room. */
class RoomPage:public Hall {
    /** The buttons. */
    enum Press {PRESS_READY,PRESS_COPY,PRESS_SONG,PRESS_FRIEND,PRESS_LAYOUT,PRESS_LEAVE,PRESS_BACK};
    Press on=PRESS_READY;          ///< The chosen button.
    bool over=false,               ///< The room was left.
        copied=false,              ///< The invitation is in the clipboard.
        looked=false;              ///< #on was chosen for the first time.
    /** Those that there are now. */
    std::vector<Press> buttons()const{
        if(!inRoom())return {PRESS_BACK};
        std::vector<Press> all;
        if(roomOpen())all.push_back(PRESS_READY);
        if(roomOpen()&&isHost()&&roomIsInternet())all.push_back(PRESS_COPY);
        if(roomOpen()&&!together())all.push_back(PRESS_SONG);          // else it stands beside this, on top of the queue
        if(roomOpen()&&setting("link.test",0)&&roomPlayers()<kSeats)all.push_back(PRESS_FRIEND);
        if(roomOpen())all.push_back(PRESS_LAYOUT);
        all.push_back(PRESS_LEAVE);
        return all;
    }
    /** Place of the cursor among them. */
    int place_(const std::vector<Press>& all)const{const auto at=std::find(all.begin(),all.end(),on);return at==all.end()?0:int(at-all.begin());}
    /** Upper edge of a seat, or of what comes after them. Free ones are low. */
    static float seatTop(int seat){
        float y=254;
        for(int n=0;n<seat;++n)y+=roomPlayer(n).here&&inRoom()?90.f:48.f;
        return y;
    }
protected:
    const wchar_t* heading()const override{return L"Link Play room";}
    const wchar_t* tab()const override{return L"Room";}
    std::wstring does()const override{
        const auto all=buttons();
        switch(all[size_t(place_(all))]){
        case PRESS_READY:return amReady()?L"Not ready yet":whyNotReady().empty()?L"Ready":L"";
        case PRESS_COPY:return roomInvitation().empty()?L"":L"Copy";
        case PRESS_LEAVE:return L"Leave";
        default:return L"Choose";
        }
    }
    std::wstring shows()const override{return everything()+std::to_wstring(buttons().size())+std::to_wstring(roomInvitation().empty());}
    bool spot(int seat,const Column& c,float& x,float& y)const override{
        if(!roomPlayer(seat).here)return false;
        x=c.x+c.w*.68f;y=seatTop(seat)+42;
        return true;
    }
    bool middle(const Moves& m)override{
        if(over){closePage();return true;}
        if(m.back){beep("SE_CANCEL");closePage();return true;}
        const auto all=buttons();
        if(!looked&&roomOpen()){   // a host who is alone needs the invitation first, everybody else is asked whether he is ready
            looked=true;
            on=isHost()&&roomPlayers()<2?roomIsInternet()?PRESS_COPY:PRESS_SONG:PRESS_READY;
            if(on==PRESS_SONG&&together())column=QUEUE;                // the same button stands there
            return true;
        }
        const int many=int(all.size()),at=place_(all);
        on=all[size_t(at)];
        if(m.up||m.down){on=all[size_t((at+(m.up?many-1:1))%many)];beep("SE_MOVE");return true;}
        if(!m.button)return false;
        switch(on){
        case PRESS_COPY:{
            const auto invitation=roomInvitation();
            copied=!invitation.empty()&&toClipboard(invitation);
            beep(copied?"SE_KETTEI":"SE_CANCEL");
            break;
        }
        case PRESS_READY:setReady(!amReady());beep(amReady()||whyNotReady().empty()?"SE_KETTEI":"SE_CANCEL");break;
        case PRESS_SONG:
            if(!canQueue()){beep("SE_CANCEL");break;}
            beep("SE_KETTEI");
            lookingAt(WHERE_PICKING);
            openPicker([](int song,int){queueSong(song);},false);
            break;
        case PRESS_FRIEND:beep(callTestFriend()?"SE_KETTEI":"SE_CANCEL");break;
        case PRESS_LAYOUT:beep("SE_KETTEI");openArrangement();break;
        case PRESS_LEAVE:beep("SE_CANCEL");leaveRoom();over=true;break;
        case PRESS_BACK:beep("SE_CANCEL");closePage();break;
        }
        return true;
    }
    void drawMiddle(Sheet& s,const Column& c,bool focus)override{
        const float x=c.x,w=c.w,middle=c.middle(),end=x+w-26;
        theme::strip(s,176,70,false,x,w);
        if(roomIsInternet()){      // the invitation has the host's address in it, so it is copied and never shown
            theme::lettering(s,L"Over the internet, encrypted",x+24,197,24,w-50,PAINT_WHITE);
            s.write(isHost()?roomDoor():L"Whoever has the invitation can come in.",x+24,213,18,!isHost()?PAINT_FAINT:doorOpen()?kGood:PAINT_YELLOW,SIDE_LEFT,false,w-50);
        }else{
            theme::lettering(s,L"Room code",x+24,197,24,220,PAINT_WHITE);
            s.write(isHost()?L"Friends choose Join a room and type it.":L"On your own network.",x+24,213,17,PAINT_FAINT,SIDE_LEFT,false,340);
            std::wstring code;
            for(const char l:roomCode())code+=std::wstring(code.empty()?L"":L" ")+wchar_t(l);
            s.write(code,end,186,36,PAINT_YELLOW,SIDE_RIGHT,true,230);
        }
        for(int n=0;n<kSeats;++n){
            const float y=seatTop(n);
            const auto& p=roomPlayer(n);
            if(!p.here||!inRoom()){theme::strip(s,y,42,false,x,w);s.write(L"Free",middle,y+8,19,PAINT_FAINT,SIDE_MIDDLE);continue;}
            const auto [text,color]=stateOf(n);
            drawPlayer(s,n,y,n==mySeat()?n==hostSeat()?L"You, the host":L"You":n==hostSeat()?L"The host":L"",text,color,x,w);
        }
        // The song of the room. With free seats there is room for more of it.
        const int song=roomSong();
        const auto* data=song>=0&&song<=Avatars()->lastSong?Avatars()->Song(song):nullptr;
        float y=seatTop(kSeats)+4;
        const float room=728-y;
        if(room>=128){
            s.write(!data?L"No song yet":roomSongPlayed()?L"Played last":L"Up next",middle,y,18,PAINT_SOFT,SIDE_MIDDLE);
            y+=28;
        }
        const float h=std::min(126.f,728-y),art=h-12;
        theme::strip(s,y,h,false,x,w);
        if(data){
            place(s,jacketPicture(song),x+12,y+6,art,art);
            const float left=x+art+30,wide=end-left,step=(h-84)/3;
            theme::lettering(s,gameText(data->title),left,y+23+step,27,wide,PAINT_WHITE);
            s.write(gameText(data->artist),left,y+42+step*1.6f,18,PAINT_SOFT,SIDE_LEFT,false,wide);
            const float levels=drawLevels(s,song,left,y+h-28-step*.4f,17,true);
            if(const auto& q=roomQueue();!q.empty()&&end-levels>70)
                s.write(queueDraws()?L"then one by lot":L"then "+(Avatars()->Song(q[0].song)?gameText(Avatars()->Song(q[0].song)->title):L"…"),end,y+h-27-step*.4f,16,PAINT_FAINT,SIDE_RIGHT,false,end-levels-14);
        }else s.write(L"Everybody can add one.",middle,y+h/2-16,21,PAINT_FAINT,SIDE_MIDDLE);
        const auto why=whyNotReady();
        const auto all=buttons();
        const int at=place_(all);
        int ready=0;
        for(int n=0;n<kSeats;++n)ready+=roomPlayer(n).here&&roomPlayer(n).state.ready;
        y=740;
        const float step=std::min(61.f,305/float(all.size()));
        for(size_t i=0;i<all.size();++i,y+=step){
            const bool here=focus&&at==int(i);
            const float left=x+50,wide=w-100;
            switch(all[i]){
            case PRESS_READY:theme::button(s,left,y,wide,amReady()?L"Not ready yet":L"Ready",roomPlayers()>1?std::to_wstring(ready)+L" / "+std::to_wstring(roomPlayers()):L"",here,why.empty());break;
            case PRESS_COPY:theme::button(s,left,y,wide,copied?L"Copied. Send it to your friends":L"Copy the invitation",L"",here,!roomInvitation().empty());break;
            case PRESS_SONG:theme::button(s,left,y,wide,L"Add a song…",L"",here,canQueue());break;
            case PRESS_FRIEND:theme::button(s,left,y,wide,L"Call a test friend",L"",here);break;
            case PRESS_LAYOUT:theme::button(s,left,y,wide,L"Match layout…",L"",here);break;
            case PRESS_LEAVE:theme::button(s,left,y,wide,L"Leave the room",L"",here);break;
            case PRESS_BACK:theme::button(s,left,y,wide,L"Back",L"",here);break;
            }
        }
        s.write(!roomTrouble().empty()?roomTrouble():amReady()?L"The song begins when everybody is ready.":!why.empty()?why:L"Everybody picks their own difficulty and item.",
                middle,1050,20,!roomTrouble().empty()?0xffffb0a4:PAINT_WHITE,SIDE_MIDDLE,false,w+40);
        s.write(isHost()&&roomPlayers()<2&&roomIsInternet()?L"When Windows asks about the network, allow private and public ones.\nWhoever has the invitation can come in and can see your IP address.":
                isHost()&&roomPlayers()<2?L"When Windows asks about the network, allow private networks.\nYour friends have to be on the same network as you.":
                together()?L"In a match there is no pause.\nYou stay in the room when you go back to the songs.":
                L"Left: chat and stickers. Right: the queue. In a match there is no pause.\nEsc goes back to the songs, and you stay in the room.",middle,1086,17,PAINT_SOFT,SIDE_MIDDLE);
    }
};
/** Types a code: with the keyboard, or with the stick, a letter each. */
class JoinPage:public Page {
    std::string code=std::string(size_t(kCodeSize),' '); ///< What is there so far.
    int at=0;                      ///< The chosen place. #kCodeSize is the button for an invitation.
    bool done=false,               ///< The page of the room was opened.
        none=false;                ///< The clipboard had no invitation.
    /** Whether all letters are there. */
    bool whole()const{return code.find(' ')==code.npos;}
    /** Goes into the room. */
    void go(){
        if(!whole()){beep("SE_CANCEL");return;}
        beep("SE_KETTEI");
        joinRoom(code);
        done=true;
        openRoom();
    }
    /** Goes into the room of an invitation. False when there is none in the text. */
    bool follow(const std::wstring& text){
        std::string plain;
        for(const wchar_t c:text)plain+=c<128?char(c):' ';
        if(readInvitation(plain).secret.empty())return false;
        beep("SE_KETTEI");
        joinRoom(plain);
        done=true;
        openRoom();
        return true;
    }
public:
    bool types()const override{return true;}
    bool update(const Moves& m)override{
        if(done||m.back){if(!done)beep("SE_CANCEL");closePage();return true;}
        const std::string all=kCodeLetters;
        bool changed=false;
        if(m.typed.size()>1&&follow(m.typed))return true;              // Ctrl+V
        if(m.typed.size()>20){beep("SE_CANCEL");none=true;return true;}
        for(const wchar_t c:m.typed){
            if(c==8){at=std::min(at,kCodeSize-1);if(code[size_t(at)]==' '&&at)--at;code[size_t(at)]=' ';changed=true;continue;}
            const char up=c<128?char(toupper(int(c))):' ';
            if(all.find(up)==all.npos)continue;
            at=std::min(at,kCodeSize-1);
            code[size_t(at)]=up;
            at=std::min(at+1,kCodeSize-1);
            changed=true;
        }
        if(at==kCodeSize&&(m.up||m.down)){at=0;beep("SE_MOVE");return true;}
        if(m.up||m.down){
            const auto was=all.find(code[size_t(at)]);
            code[size_t(at)]=all[was==all.npos?0:(was+(m.up?1:all.size()-1))%all.size()];
            beep("SE_MOVE");
            return true;
        }
        if(m.left||m.right){at=(at+(m.left?kCodeSize:1))%(kCodeSize+1);beep("SE_MOVE");return true;}
        if(m.button&&at==kCodeSize){
            none=!follow(clipboardText());
            if(none)beep("SE_CANCEL");
            return true;
        }
        if(m.button){
            if(!whole()&&code[size_t(at)]!=' '&&at+1<kCodeSize){++at;beep("SE_MOVE");}
            else go();
            return true;
        }
        return changed;
    }
    void draw(Sheet& s)override{
        theme::page(s,L"Join a room");
        s.write(L"Type the code that the host sees.",360,300,26,PAINT_WHITE,SIDE_MIDDLE);
        for(int n=0;n<kCodeSize;++n){
            const float x=62.f+float(n)*102;
            s.box(x,390,86,112,n==at?0xf08d166f:0xd821134d,10,n==at?0xffffa3dc:0x99e3dcff);
            if(code[size_t(n)]!=' ')s.write(std::wstring(1,wchar_t(code[size_t(n)])),x+43,408,58,PAINT_YELLOW,SIDE_MIDDLE,true);
        }
        s.write(L"With the stick: up and down for the letter, left and right for the place.\nButton or Enter: join.",360,560,21,PAINT_SOFT,SIDE_MIDDLE);
        s.write(L"There is no O, I, 0 or 1 in a code.",360,640,19,PAINT_FAINT,SIDE_MIDDLE);
        s.write(L"Did a friend send you an invitation? Copy it, then:",360,740,24,PAINT_WHITE,SIDE_MIDDLE);
        theme::button(s,110,786,500,L"Paste the invitation",L"",at==kCodeSize);
        s.write(none?L"There is no invitation in the clipboard.":L"Or press Ctrl+V.",360,860,20,none?0xffffb0a4:PAINT_SOFT,SIDE_MIDDLE);
    }
};
/** Types the player's address on the internet, for a router that does not tell it. */
class AddressPage:public Page {
    std::wstring text=[]{const auto was=settingText("link.address","");return std::wstring(was.begin(),was.end());}(); ///< What is there so far.
public:
    bool types()const override{return true;}
    bool update(const Moves& m)override{
        if(m.back){beep("SE_CANCEL");closePage();return true;}
        if(m.button){
            std::string plain;
            for(const wchar_t c:text)plain+=char(c);
            set("link.address",plain);
            beep("SE_KETTEI");closePage();
            return true;
        }
        for(const wchar_t c:m.typed){
            if(c==8){if(!text.empty())text.pop_back();}
            else if(c<128&&(isalnum(int(c))||c==L'.'||c==L'-'||c==L':')&&text.size()<100)text+=c;
        }
        return !m.typed.empty();
    }
    void draw(Sheet& s)override{
        theme::page(s,L"My internet address");
        s.write(L"Only needed when your router does not let friends in by itself.",360,300,23,PAINT_WHITE,SIDE_MIDDLE);
        s.box(62,390,596,90,0xf08d166f,10,0xffffa3dc);
        s.write(text.empty()?L"None":text,360,416,34,text.empty()?PAINT_FAINT:PAINT_YELLOW,SIDE_MIDDLE,true,570);
        s.write(L"1. In your router, forward TCP port "+std::to_wstring(setting("link.port",kInternetPort))+L" to this computer.\n"
                L"2. Type the address that your router has on the internet,\nor a name that leads to it. The router's page shows it.\n"
                L"3. Host a room and copy the invitation.",100,540,22,PAINT_SOFT);
        s.write(L"Button or Enter: keep.  Empty: none.",360,760,20,PAINT_FAINT,SIDE_MIDDLE);
    }
};
/** Waits before a song. The game is held meanwhile. */
class BarrierPage:public Page {
    Changes changes;               ///< What is shown.
    int at=0;                      ///< The chosen button.
    bool over=false;               ///< The game goes on.
    /** Those who play, the player himself first. */
    static std::vector<int> all(){
        std::vector<int> out;
        if(mySeat()>=0)out.push_back(mySeat());
        for(const int seat:matchFriends())out.push_back(seat);
        return out;
    }
public:
    bool update(const Moves& m)override{
        if(over)return false;
        if(matchDue()||!matchWaits()){over=true;closePanel();return true;}
        stickerKeys(m.typed);
        const int many=isHost()&&matchCount()<0?2:1;
        at=std::min(at,many-1);
        if((m.up||m.down)&&many>1){at=!at;beep("SE_MOVE");return true;}
        if(m.button&&matchCount()<0){
            if(at==many-1){beep("SE_CANCEL");leaveMatch();}
            else{beep("SE_KETTEI");beginAnyway();}
            return true;
        }
        return changes(everything()+std::to_wstring(matchCount()));
    }
    void draw(Sheet& s)override{
        theme::page(s,L"Link Play");
        const int song=matchSongNow();
        if(song>=0&&song<=Avatars()->lastSong&&Avatars()->Song(song)){
            place(s,jacketPicture(song),290,140,140,140);
            theme::lettering(s,gameText(Avatars()->Song(song)->title),360,306,28,600,PAINT_WHITE,SIDE_MIDDLE);
        }
        float y=622;
        for(const int seat:all()){
            const auto& p=roomPlayer(seat);
            const bool there=p.state.round==matchRound();
            auto [text,color]=stateOf(seat);
            if(there&&p.linked&&p.state.phase==PHASE_WAITING){text=L"READY";color=kGood;}
            if(seat!=mySeat()&&!stillThere(seat)){text=L"Left";color=PAINT_FAINT;}
            drawPlayer(s,seat,y,there&&p.state.phase>PHASE_CHOOSING?chartName(song,p.state.difficulty):L"",text,color);
            y+=90;
        }
        if(const int count=matchCount();count>=0){
            theme::count(s,std::to_wstring(std::max(1,count)));
            return;
        }
        s.write(roomOpen()?L"Waiting for the others…":L"The connection is lost. The song begins in a moment.",360,430,26,PAINT_WHITE,SIDE_MIDDLE);
        float b=1010;
        if(isHost()){theme::button(s,110,b,500,L"Begin without them",L"",at==0,true,L"Continue");b+=64;}
        theme::button(s,110,b,500,L"Leave the match",L"",at==(isHost()?1:0));
    }
    void drawLive()override{
        drawStickers([](int seat,float& x,float& y){
            const auto who=all();
            const auto here=std::find(who.begin(),who.end(),seat);
            if(here==who.end())return false;
            x=470;y=664+float(here-who.begin())*90;
            return true;
        });
    }
};
/** The comparison after a song. It opens before the game's own result screen, waits a moment for the others, and counts the points up. */
class VersusPage:public Hall {
    static constexpr int kWait=180,///< Frames that it waits for the others at most.
        kCount=50;                 ///< Frames for counting up.
    const int song=matchSongNow(), ///< The song.
        round=matchRound();        ///< The match.
    std::vector<int> seats;        ///< Who took part, the best first once that is known.
    int age=0,                     ///< Frames so far.
        since=-1;                  ///< Frames since the points are shown, -1 before.
    /** The points of a player along the song. */
    struct Way {std::vector<unsigned> points;};
    static constexpr int kSteps=90;///< Places in the song for which the points are shown.
    std::map<int,Way> ways;        ///< By seat.
    /** Reads the points of a play along the song. */
    static Way wayOf(const void* data,size_t size){
        Way w;
        PlayReader r;
        r.feed(data,size);
        const int last=r.checks().empty()?0:r.checks().back().frame;
        if(last>300)for(int i=0;i<=kSteps;++i){const auto* c=r.checkAt(last*i/kSteps);w.points.push_back(c?c->points:0);}
        return w;
    }
    /** His result, NULL while there is none. */
    const RoomResult* resultOf(int seat)const{const auto& p=roomPlayer(seat);return p.result.there&&p.resultRound==round?&p.result:nullptr;}
    /** Shows the points. */
    void reveal(){
        since=0;
        std::stable_sort(seats.begin(),seats.end(),[this](int a,int b){
            const auto *x=resultOf(a),*y=resultOf(b);
            return x&&y?x->score>y->score:x&&!y;
        });
        for(const int n:seats)if(n!=matchOwnSeat())ways[n]=wayOf(roomPlayer(n).stream.data(),roomPlayer(n).stream.size());
        int number=0;
        size_t ready=0;
        if(const auto* own=livePlay(number,ready);own&&ready)ways[matchOwnSeat()]=wayOf(own->stream().data(),ready);
        beep("SE_VS_PRE_RANK");
    }
    /** His place, from 1. The same points are the same place. 0 without a result. */
    int placeOf(int seat)const{
        const auto* r=resultOf(seat);
        if(!r)return 0;
        int n=1;
        for(const int o:seats)if(const auto* x=resultOf(o);x&&x->score>r->score)++n;
        return n;
    }
    /** Left edge and width of a column. */
    std::pair<float,float> columnOf(size_t n)const{const float w=516.f/float(std::max<size_t>(2,seats.size()));return {168+w*float(n),w};}
protected:
    const wchar_t* heading()const override{return L"Match result";}
    const wchar_t* tab()const override{return L"Result";}
    std::wstring does()const override{return since>=20?L"Continue":L"";}
    std::wstring shows()const override{return everything()+std::to_wstring(since<0?-1:std::min(since,kCount+1)/2)+(since<0?std::to_wstring(age/20%4):L"");}
    float needs()const override{return 720;}
    bool spot(int seat,const Column&,float& x,float& y)const override{
        const auto at=std::find(seats.begin(),seats.end(),seat);
        if(at==seats.end())return false;
        const auto [left,w]=columnOf(size_t(at-seats.begin()));
        x=left+w/2;y=440;
        return true;
    }
    bool middle(const Moves& m)override{
        ++age;
        if(age==1)beep("VC_MATCH_RESULT");
        if(since<0&&(allResults()||age>kWait))reveal();
        else if(since>=0&&since<=kCount&&++since==kCount)beep(placeOf(matchOwnSeat())==1?"SE_VS_STAR":"SE_RANK");
        if(setting("link.auto",0)&&since>=kCount&&age>240){closePage();return true;}
        if((m.button&&since>=20)||m.back){beep("SE_KETTEI");closePage();return true;}
        return false;
    }
    void drawMiddle(Sheet& s,const Column&,bool focus)override{
        const auto* data=song>=0&&song<=Avatars()->lastSong?Avatars()->Song(song):nullptr;
        theme::strip(s,174,84);
        if(data){
            place(s,jacketPicture(song),70,179,74,74);
            theme::lettering(s,gameText(data->title),160,201,28,470,PAINT_WHITE);
            s.write(gameText(data->artist),160,222,19,PAINT_SOFT,SIDE_LEFT,false,470);
        }
        const bool shown=since>=0;
        const float part=shown?std::min(1.f,float(since)/float(kCount)):0;
        const bool done=part>=1;
        // The columns, one for each player.
        for(size_t n=0;n<seats.size();++n){
            const int seat=seats[n];
            const auto [x,w]=columnOf(n);
            const auto& p=roomPlayer(seat);
            const float middle=x+w/2;
            const int rank=done?placeOf(seat):0;
            const bool narrow=seats.size()>2;  // the place stands beside the seat then
            if(rank==1)for(const float glow:{6.f,3.f})s.box(x+4-glow,270-glow,w-8+2*glow,570+2*glow,0x22ffffff,14,0x66ffffff);
            s.box(x+4,270,w-8,570,seat==matchOwnSeat()?0x66ffffff:0x5a180b38,12,rank==1?PAINT_WHITE:seatColor(seat));
            theme::tag(s,narrow?x+w-73:middle-40,280,narrow?46.f:60.f,std::to_wstring(seat+1)+L"P",seatColor(seat));
            place(s,avatarPicture(p.avatar),middle-36,322,72,72);
            theme::lettering(s,playerName(seat),middle,414,28,w-24,PAINT_WHITE,SIDE_MIDDLE);
            placeTitle(s,p.title,x+10,434,w-20,29,SIDE_MIDDLE);
            s.write(chartName(song,p.state.difficulty),middle,468,19,PAINT_YELLOW,SIDE_MIDDLE,true,w-16);
            if(rank)theme::lettering(s,rank==1?L"1st":rank==2?L"2nd":rank==3?L"3rd":L"4th",narrow?x+32:x+34,299,(rank==1?34.f:26.f)*(narrow?.8f:1),narrow?48.f:60.f,rank==1?theme::pink:theme::ink,SIDE_MIDDLE,3);
        }
        // What is compared. The best value of each line is bright.
        struct Line {const wchar_t* name;std::function<int(const RoomResult&)> value;bool less;};
        const Line lines[]={{L"Score",[](const RoomResult& r){return int(r.score);},false},{L"Rate",[](const RoomResult& r){return int(r.score);},false},
            {L"GREAT",[](const RoomResult& r){return int(r.hits[3]);},false},{L"COOL",[](const RoomResult& r){return int(r.hits[2]);},false},{L"GOOD",[](const RoomResult& r){return int(r.hits[1]);},true},
            {L"MISS",[](const RoomResult& r){return int(r.hits[0]);},true},{L"Chain",[](const RoomResult& r){return int(r.chain);},false},{L"",[](const RoomResult&){return 0;},false}};
        float y=500;
        for(int i=0;i<8;++i){
            const auto& line=lines[i];
            const float h=i?39.f:54.f;
            if(i!=7){
                theme::strip(s,y,h-3,false,36,128);
                theme::lettering(s,line.name,52,y+h/2-1,i?20.f:24.f,96,PAINT_WHITE);
            }
            int best=line.less?1<<30:-1,many=0;
            for(const int seat:seats)if(const auto* r=resultOf(seat)){best=line.less?std::min(best,line.value(*r)):std::max(best,line.value(*r));++many;}
            for(size_t n=0;n<seats.size();++n){
                const auto [x,w]=columnOf(n);
                const float middle=x+w/2,at=y+h/2-1;
                const auto* r=shown?resultOf(seats[n]):nullptr;
                if(!r){
                    if(i)continue;
                    const auto& p=roomPlayer(seats[n]);
                    const bool gone=!stillThere(seats[n])||p.state.phase==PHASE_LEFT||p.state.round!=round;
                    s.write(gone?L"Left the match":shown?L"Still playing…":L"…",middle,y+12,shown?20.f:28.f,PAINT_FAINT,SIDE_MIDDLE,false,w-12);
                    continue;
                }
                const int value=line.value(*r);
                const bool top=many>1&&value==best;
                const unsigned color=top?unsigned(PAINT_YELLOW):unsigned(PAINT_WHITE);
                if(!i)theme::score(s,number(unsigned(float(value)*part)),middle,at,std::min(38.f,w*.2f),w-16,done?color:PAINT_WHITE,SIDE_MIDDLE);
                else if(i==1){if(done)theme::lettering(s,rateOf(r->score),middle,at,30,w-16,theme::pink,SIDE_MIDDLE,2.5f);}
                else if(i<7)theme::score(s,number(unsigned(float(value)*part)),middle,at,24,w-16,done?color:PAINT_WHITE,SIDE_MIDDLE);
                else if(done)s.write(r->perfect?L"PERFECT":r->fullChain?L"Full chain":r->clear?L"Cleared":L"Not cleared",middle,y+4,20,r->clear?PAINT_YELLOW:PAINT_SOFT,SIDE_MIDDLE,true,w-12);
            }
            y+=h;
        }
        // Who was ahead, and by how much in the end.
        if(done)drawWays(s);
        else if(!shown)s.write(std::wstring(L"Waiting for the others")+std::wstring(size_t(age/20%4),L'.'),360,900,24,PAINT_SOFT,SIDE_MIDDLE);
        theme::button(s,110,1020,500,L"Continue",L"",focus&&since>=20,since>=20);
        s.write(L"Your own result comes next, and is on your card as always.",360,1094,19,PAINT_SOFT,SIDE_MIDDLE);
    }
private:
    /** Draws how far each player was ahead of the average along the song. */
    void drawWays(Sheet& s)const{
        const auto *a=seats.size()>1?resultOf(seats[0]):nullptr,*b=seats.size()>1?resultOf(seats[1]):nullptr;
        if(a&&b)theme::lettering(s,a->score==b->score?L"A draw!":playerName(seats[0])+L" wins by "+number(a->score-b->score),360,862,26,620,PAINT_WHITE,SIDE_MIDDLE);
        std::vector<int> there;
        for(const int seat:seats)if(const auto w=ways.find(seat);w!=ways.end()&&w->second.points.size()==kSteps+1)there.push_back(seat);
        const float x=54,y=884,w=612,h=118;
        s.box(x,y,w,h,0x7a180b38,8,0x55e3dcff);
        if(there.size()<2){s.write(L"No comparison along the song",360,y+44,20,PAINT_FAINT,SIDE_MIDDLE);return;}
        const auto average=[&](int i){double sum=0;for(const int seat:there)sum+=ways.at(seat).points[size_t(i)];return sum/double(there.size());};
        double most=2000;
        for(const int seat:there)for(int i=0;i<=kSteps;++i)most=std::max(most,std::abs(ways.at(seat).points[size_t(i)]-average(i)));
        s.box(x+6,y+h/2,w-12,1,0x66ffffff);
        s.write(L"ahead",x+10,y+4,14,PAINT_FAINT);s.write(L"behind",x+10,y+h-22,14,PAINT_FAINT);
        for(const int seat:there){
            std::vector<Gdiplus::PointF> line;
            for(int i=0;i<=kSteps;++i)line.push_back({x+8+(w-16)*float(i)/float(kSteps),y+h/2-float((ways.at(seat).points[size_t(i)]-average(i))/most)*(h/2-8)});
            Gdiplus::Pen under(Gdiplus::Color(0xaa180b38),6),pen(Gdiplus::Color(seatColor(seat)),3);
            for(auto* p:{&under,&pen}){p->SetLineJoin(Gdiplus::LineJoinRound);s.graphics().DrawLines(p,line.data(),int(line.size()));}
        }
    }
public:
    bool lasts()const override{return true;}
    /** Notes who took part. */
    explicit VersusPage(std::vector<int> all):seats(std::move(all)){}
};
}
void openRoom(){openPage(std::make_unique<RoomPage>());}
void openAddress(){openPage(std::make_unique<AddressPage>());}
void openJoin(){openPage(std::make_unique<JoinPage>());}
void openBarrier(){openPage(std::make_unique<BarrierPage>());}
void openMatchResult(){openPage(std::make_unique<VersusPage>(lastMatch()));}
}
