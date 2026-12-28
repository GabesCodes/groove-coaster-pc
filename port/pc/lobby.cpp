/**
 * @file
 * The pages of a room, see `lobby.hpp`.
 */
#include "theme.hpp"
#include "../flow/flow.hpp"
#include "../../decomp/src/result.h"
#include "finder.hpp"
#include "lobby.hpp"
#include "missions.hpp"
#include "records.hpp"
#include "room.hpp"
#include "seal.hpp"
#include "store.hpp"
#include <objidl.h>
namespace Gdiplus{using std::max;using std::min;}
#include <gdiplus.h>
#include <algorithm>
#include <map>
#include <utility>

namespace pc {
namespace {
constexpr unsigned kTint[kSeats]={0xff39d5e8,0xffff7fb4,0xffffc93c,0xff8fe36b}; ///< Colors of the seats, as beside a song.
/** A line that can be pressed. */
void button(Sheet& s,float y,const std::wstring& name,bool on,bool possible=true){
    theme::strip(s,y,50,on,140,440);
    s.write(name,360,y+10,25,possible?on?PAINT_WHITE:PAINT_SOFT:PAINT_FAINT,SIDE_MIDDLE,on);
}
/** A player's name. */
std::wstring nameOf(int seat){
    const auto& p=roomPlayer(seat);
    wchar_t out[40]{};
    MultiByteToWideChar(932,0,p.name.data(),int(p.name.size()),out,39);
    return *out?out:L"Guest";
}
/** His sign with the number of his seat, and his avatar. */
void sign(Sheet& s,int seat,float y,float h){
    theme::tag(s,72,y+h/2-18,54,std::to_wstring(seat+1)+L"P",kTint[seat]);
    static std::map<int,std::unique_ptr<Gdiplus::Bitmap>> icons;
    const int id=roomPlayer(seat).avatar;
    if(!icons.count(id))icons[id]=avatarIcon(id);
    if(!icons[id])return;
    auto& g=s.graphics();
    const auto state=g.Save();
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.DrawImage(icons[id].get(),Gdiplus::RectF(150,y+h/2-30,60,60),0,0,60,60,Gdiplus::UnitPixel);
    g.Restore(state);
}
/** "Hard 9" for a chart. */
std::wstring chartName(int song,int difficulty){
    const auto* s=song>=0&&song<=Avatars()->lastSong?Avatars()->Song(song):nullptr;
    return s?std::wstring(difficultyName(difficulty))+L" "+std::to_wstring(std::clamp(s->level[difficulty],1,15)):L"";
}
/** What the others read about a player in the room. */
std::pair<std::wstring,unsigned> stateOf(int seat){
    const auto& p=roomPlayer(seat);
    if(!p.linked&&seat!=mySeat())return {L"Connection lost",0xffff7a6b};
    if(p.other)return {L"Other version",0xffff7a6b};
    if(!p.known)return {L"Joining…",PAINT_FAINT};
    static const wchar_t* const phases[]={L"",L"Choosing",L"Loading",L"Waiting",L"Playing",L"Results",L"Left the match"};
    if(p.state.phase>PHASE_ROOM&&p.state.phase<PHASE_LEFT)return {phases[p.state.phase],PAINT_YELLOW};
    if(p.state.ready)return {L"READY",0xff8fe36b};
    if(roomSong()>=0&&!p.state.playable)return {L"No such song",0xffff7a6b};
    return {L"Not ready",PAINT_SOFT};
}
/** Notices when a page has to be drawn again. */
class Changes {
    std::wstring last;             ///< What it showed.
public:
    /** Whether this is something else than the last time. */
    bool operator()(std::wstring now){return std::exchange(last,now)!=now;}
};
/** All that the pages show of the players. */
std::wstring everything(){
    std::wstring out=roomTrouble()+whyNotReady()+(roomIsInternet()&&isHost()?roomDoor():L"")+std::to_wstring(roomSong())+L"/"+std::to_wstring(mySeat())+L"/"+std::to_wstring(hostSeat());
    for(int n=0;n<kSeats;++n){
        const auto& p=roomPlayer(n);
        out+=L"|"+std::to_wstring(p.here)+nameOf(n)+std::to_wstring(p.avatar)+stateOf(n).first+std::to_wstring(p.state.difficulty)+
            (p.result.there&&p.resultRound==matchRound()?std::to_wstring(p.result.score):L"-");
    }
    return out;
}

/** The room. */
class RoomPage:public Page {
    /** The buttons. */
    enum Press {PRESS_COPY,PRESS_READY,PRESS_SONG,PRESS_FRIEND,PRESS_LEAVE,PRESS_BACK};
    int at=0;                      ///< The chosen button.
    bool over=false,               ///< The room was left.
        copied=false;              ///< The invitation is in the clipboard.
    Changes changes;               ///< What is shown.
    /** Those that there are now. */
    static std::vector<Press> buttons(){
        if(!inRoom())return {PRESS_BACK};
        std::vector<Press> all;
        if(roomOpen()&&isHost()&&roomIsInternet())all.push_back(PRESS_COPY);
        if(roomOpen())all.push_back(PRESS_READY);
        if(roomOpen()&&isHost())all.push_back(PRESS_SONG);
        if(roomOpen()&&setting("link.menu",0)&&roomPlayers()<kSeats)all.push_back(PRESS_FRIEND);
        all.push_back(PRESS_LEAVE);
        return all;
    }
public:
    bool update(const Moves& m)override{
        if(over){closePage();return true;}
        const auto all=buttons();
        const int many=int(all.size());
        at=std::min(at,many-1);
        if(m.back){beep("SE_CANCEL");closePage();return true;}
        if(m.up||m.down){at=(at+(m.up?many-1:1))%many;beep("SE_MOVE");return true;}
        if(!m.button)return changes(everything()+std::to_wstring(many));
        switch(all[size_t(at)]){
        case PRESS_COPY:{
            const auto invitation=roomInvitation();
            copied=!invitation.empty()&&toClipboard(invitation);
            beep(copied?"SE_KETTEI":"SE_CANCEL");
            break;
        }
        case PRESS_READY:setReady(!amReady());beep(amReady()||whyNotReady().empty()?"SE_KETTEI":"SE_CANCEL");break;
        case PRESS_SONG:beep("SE_KETTEI");openPicker([](int song,int){setRoomSong(song);});break;
        case PRESS_FRIEND:beep(callTestFriend()?"SE_KETTEI":"SE_CANCEL");break;
        case PRESS_LEAVE:beep("SE_CANCEL");leaveRoom();over=true;break;
        case PRESS_BACK:beep("SE_CANCEL");closePage();break;
        }
        return true;
    }
    void draw(Sheet& s)override{
        theme::page(s,L"Link Play room");
        theme::strip(s,128,92);
        if(roomIsInternet()){      // the invitation has the host's address in it, so it is copied and never shown
            s.write(L"Over the internet, encrypted",84,140,24,PAINT_WHITE,SIDE_LEFT,true);
            s.write(isHost()?roomDoor():L"The host chooses the song.",84,178,19,!isHost()?PAINT_FAINT:doorOpen()?0xff8fe36b:PAINT_YELLOW,SIDE_LEFT,false,550);
        }else{
            s.write(L"Room code",84,140,20,PAINT_SOFT);
            s.write(isHost()?L"Your friends choose Join a room\nand type this.":L"The host chooses the song.",84,166,18,PAINT_FAINT);
            std::wstring code;
            for(const char c:roomCode())code+=std::wstring(code.empty()?L"":L" ")+wchar_t(c);
            s.write(code,630,146,46,PAINT_YELLOW,SIDE_RIGHT,true);
        }
        for(int n=0;n<kSeats;++n){
            const float y=236.f+float(n)*98;
            const auto& p=roomPlayer(n);
            theme::strip(s,y,90);
            if(!p.here||!inRoom()){s.write(L"Free",360,y+30,24,PAINT_FAINT,SIDE_MIDDLE);continue;}
            sign(s,n,y,90);
            s.write(nameOf(n),228,y+14,28,PAINT_WHITE,SIDE_LEFT,true,220);
            s.write(n==mySeat()?n==hostSeat()?L"You, the host":L"You":n==hostSeat()?L"The host":L"A friend",228,y+52,19,PAINT_SOFT);
            const auto [text,color]=stateOf(n);
            s.write(text,632,y+29,25,color,SIDE_RIGHT,true,200);
        }
        const int song=roomSong();
        theme::strip(s,636,104);
        const auto* data=song>=0&&song<=Avatars()->lastSong?Avatars()->Song(song):nullptr;
        if(data){
            s.write(gameText(data->title),84,650,28,PAINT_WHITE,SIDE_LEFT,true,550);
            s.write(gameText(data->artist),84,694,19,PAINT_SOFT,SIDE_LEFT,false,330);
            std::wstring levels;
            for(int d=0;d<4;++d)if(chartThere(song,d))levels+=(levels.empty()?L"":L"  ")+std::wstring(1,difficultyName(d)[0])+std::to_wstring(std::min(data->level[d],15));
            s.write(levels,632,692,21,PAINT_YELLOW,SIDE_RIGHT);
        }else s.write(L"No song chosen yet",360,674,25,PAINT_FAINT,SIDE_MIDDLE);
        const auto why=whyNotReady();
        const auto all=buttons();
        float y=762;
        for(size_t i=0;i<all.size();++i,y+=all.size()>4?56:60){
            const bool on=std::min(at,int(all.size())-1)==int(i);
            switch(all[i]){
            case PRESS_COPY:button(s,y,copied?L"Copied. Send it to your friends":L"Copy the invitation",on,!roomInvitation().empty());break;
            case PRESS_READY:button(s,y,amReady()?L"Not ready yet":L"Ready",on,why.empty());break;
            case PRESS_SONG:button(s,y,L"Choose the song…",on);break;
            case PRESS_FRIEND:button(s,y,L"Call a test friend",on);break;
            case PRESS_LEAVE:button(s,y,L"Leave the room",on);break;
            case PRESS_BACK:button(s,y,L"Back",on);break;
            }
        }
        s.write(!roomTrouble().empty()?roomTrouble():amReady()?L"The song begins when everybody is ready.":!why.empty()?why:L"Everybody picks their own difficulty and item.",
                360,1050,21,!roomTrouble().empty()?0xffffb0a4:PAINT_WHITE,SIDE_MIDDLE,false,640);
        s.write(isHost()&&roomPlayers()<2&&roomIsInternet()?L"When Windows asks about the network, allow private and public ones.\nWhoever has the invitation can come in and can see your IP address.":
                isHost()&&roomPlayers()<2?L"When Windows asks about the network, allow private networks.\nYour friends have to be on the same network as you.":
                L"In a match there is no pause and no restart. Esc twice leaves it.\nEsc here goes back to the songs, and you stay in the room.",360,1092,18,PAINT_SOFT,SIDE_MIDDLE);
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
        button(s,790,L"Paste the invitation",at==kCodeSize);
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
public:
    bool update(const Moves& m)override{
        if(over)return false;
        if(matchDue()||!matchWaits()){over=true;closePanel();return true;}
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
        const auto draw=[&](int seat,float y){
            theme::strip(s,y,90);
            sign(s,seat,y,90);
            s.write(nameOf(seat),228,y+14,28,PAINT_WHITE,SIDE_LEFT,true,220);
            const auto& p=roomPlayer(seat);
            const bool there=p.state.round==matchRound();
            s.write(there&&p.state.phase>PHASE_CHOOSING?chartName(matchSongNow(),p.state.difficulty):L"",228,y+52,19,PAINT_YELLOW);
            auto [text,color]=stateOf(seat);
            if(there&&p.linked&&p.state.phase==PHASE_WAITING){text=L"READY";color=0xff8fe36b;}
            if(seat!=mySeat()&&!stillThere(seat)){text=L"Left";color=PAINT_FAINT;}
            s.write(text,632,y+29,25,color,SIDE_RIGHT,true,200);
        };
        const int song=matchSongNow();
        if(song>=0&&song<=Avatars()->lastSong)s.write(gameText(Avatars()->Song(song)->title),360,150,28,PAINT_WHITE,SIDE_MIDDLE,true,600);
        float y=610;
        if(mySeat()>=0){draw(mySeat(),y);y+=98;}
        for(const int seat:matchFriends()){draw(seat,y);y+=98;}
        if(const int count=matchCount();count>=0){
            s.write(L"The song begins in",360,236,26,PAINT_WHITE,SIDE_MIDDLE);
            theme::count(s,std::to_wstring(std::max(1,count)));
            return;
        }
        s.write(roomOpen()?L"Waiting for the others…":L"The connection is lost. The song begins in a moment.",360,420,26,PAINT_WHITE,SIDE_MIDDLE);
        float b=1014;
        if(isHost()){button(s,b,L"Begin without them",at==0);b+=60;}
        button(s,b,L"Leave the match",at==(isHost()?1:0));
    }
};
/** The results of all. They come in as the others finish. */
class MatchResultPage:public Page {
    Changes changes;               ///< What is shown.
    int age=0;                     ///< Frames, for the test player.
    bool room=false;               ///< The page of the room was opened.
    const int song=matchSongNow(), ///< The song.
        round=matchRound();        ///< The match.
    std::vector<int> seats;        ///< Who took part.
public:
    /** Notes who took part. */
    explicit MatchResultPage(std::vector<int> all):seats(std::move(all)){}
    bool update(const Moves& m)override{
        if(room){closePage();return true;}
        if(setting("link.auto",0)&&++age>120){closePage();return true;}
        if(m.back){beep("SE_CANCEL");closePage();return true;}
        if(m.button){
            beep("SE_KETTEI");
            if(inRoom()){room=true;openRoom();}else closePage();
            return true;
        }
        return changes(everything());
    }
    void draw(Sheet& s)override{
        theme::page(s,L"Match result");
        const auto* data=song>=0&&song<=Avatars()->lastSong?Avatars()->Song(song):nullptr;
        if(data)s.write(gameText(data->title),360,128,28,PAINT_WHITE,SIDE_MIDDLE,true,600);
        struct Line {int seat;bool there;RoomResult r;};
        std::vector<Line> all;
        for(const int n:seats){
            const auto& p=roomPlayer(n);
            all.push_back({n,p.result.there&&p.resultRound==round,p.result});
        }
        std::stable_sort(all.begin(),all.end(),[](auto& a,auto& b){return a.there!=b.there?a.there:a.there&&a.r.score>b.r.score;});
        float y=196;
        for(size_t i=0;i<all.size();++i,y+=168){
            const auto& [seat,there,r]=all[i];
            const auto& p=roomPlayer(seat);
            // The same points are the same place.
            size_t place=i;
            while(place&&there&&all[place-1].there&&all[place-1].r.score==r.score)--place;
            theme::strip(s,y,156);
            sign(s,seat,y,90);
            s.write(nameOf(seat),228,y+12,28,PAINT_WHITE,SIDE_LEFT,true,190);
            s.write(chartName(song,p.state.difficulty),228,y+52,20,PAINT_YELLOW);
            if(!there){
                const bool gone=!stillThere(seat)||p.state.phase==PHASE_LEFT||p.state.round!=round;
                s.write(gone?L"Left the match":L"Still playing…",632,y+30,25,PAINT_FAINT,SIDE_RIGHT,false,240);
                continue;
            }
            const int goal=GoalOf(float(r.score));
            s.write(number(r.score)+L"  "+rankName(goal?2-goal:2+RankOf(float(r.score))),632,y+8,38,place?PAINT_WHITE:PAINT_YELLOW,SIDE_RIGHT,true);
            s.write(r.perfect?L"PERFECT":r.fullChain?L"Full chain":r.clear?L"Cleared":L"Not cleared",632,y+60,20,r.clear?PAINT_YELLOW:PAINT_SOFT,SIDE_RIGHT);
            s.write(std::to_wstring(place+1)+(place==0?L"st":place==1?L"nd":place==2?L"rd":L"th"),84,y+104,30,place?PAINT_SOFT:PAINT_YELLOW,SIDE_LEFT,true);
            s.write(L"GREAT "+number(r.hits[3])+L"   COOL "+number(r.hits[2])+L"   GOOD "+number(r.hits[1])+L"   MISS "+number(r.hits[0]),168,y+98,19,PAINT_SOFT);
            s.write(L"Longest chain "+number(r.chain),168,y+124,19,PAINT_SOFT);
        }
        button(s,900,inRoom()?L"Back to the room":L"Song list",true);
        s.write(L"Your own result is on your card as always.",360,970,20,PAINT_SOFT,SIDE_MIDDLE);
    }
};
}
void openRoom(){openPage(std::make_unique<RoomPage>());}
void openAddress(){openPage(std::make_unique<AddressPage>());}
void openJoin(){openPage(std::make_unique<JoinPage>());}
void openBarrier(){openPage(std::make_unique<BarrierPage>());}
void openMatchResult(){
    // The match is over when the page opens, so matchFriends() knows nothing any more.
    openPage(std::make_unique<MatchResultPage>(lastMatch()));
}
}
