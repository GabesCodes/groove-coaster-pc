/**
 * @file
 * The room, see `room.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/session.h"
#include "../../decomp/src/selectmusic.h"
#include "../../decomp/src/soundtasks.h"
#include "../../decomp/src/tune.h"
#include "../../decomp/src/voice.h"
#include "board.hpp"
#include "cast.hpp"
#include "courses.hpp"
#include "finder.hpp"
#include "free_play.hpp"
#include "link.hpp"
#include "lobby.hpp"
#include "missions.hpp"
#include "numbers.hpp"
#include "pages.hpp"
#include "plays.hpp"
#include "recorder.hpp"
#include "records.hpp"
#include "room.hpp"
#include "ownlist.hpp"
#include "router.hpp"
#include "seal.hpp"
#include "song.hpp"
#include "store.hpp"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <utility>
#undef timeGetTime
#undef GetTickCount

namespace pc {
namespace {
/** First letter of a message between players. */
enum Say : std::uint8_t {
    SAY_CARD='c',                  ///< Version, name, avatar, title, navigator.
    SAY_STATE='s',                 ///< A RoomState.
    SAY_SONG='g',                  ///< From the host: the song, and the number of the last match.
    SAY_BEGIN='b',                 ///< From the host: number of the match, song, and a bit for everybody in it.
    SAY_GO='o',                    ///< From the host: number of the match, and when the song begins, by his clock.
    SAY_PLAY='p',                  ///< Number of the match, place in the stream, and bytes from there.
    SAY_RESULT='r',                ///< Number of the match, and a RoomResult.
    SAY_PING='?',                  ///< To the host: the sender's clock.
    SAY_PONG='!',                  ///< The answer: the same number, and the host's clock.
    SAY_TEXT='t',                  ///< A text in UTF-8.
    SAY_STICKER='e',               ///< A sticker and 0, or 0 and the number of a line of the navigator plus 1.
    SAY_QUEUE='q',                 ///< From the host: 1 for locked and 2 for drawn, then number of songs, and song and seat of each.
    SAY_WISH='w'                   ///< To the host: 0 to add a song and 1 to take one out, the song, and its place.
};
using Bytes=std::vector<std::uint8_t>; ///< A message.
constexpr int kPiece=8000,                   ///< Bytes of a piece at most.
    kLead=3000;                    ///< ms from the moment when all are there to the song.
constexpr unsigned kPatience=5000; ///< ms for which a lost player is still waited for.

Wire wire;                         ///< The connection.
std::unique_ptr<Relay> relay;      ///< The relay, in the game of the host.
Router router;                     ///< His router, for a room on the internet.
Seal seal;                         ///< Encrypts the messages in such a room.
std::string secretOf;              ///< Its secret. Empty for a room at home.
int doorPort=0;                    ///< Its port on this computer.
int strange=0;                     ///< Messages that were not genuine.
bool in=false;                     ///< See inRoom().
std::string code;                  ///< See roomCode().
std::wstring trouble;              ///< Why the last room has ended.
int me=-1,                         ///< See mySeat().
    song=-1,                       ///< See roomSong().
    lastRound=0;                   ///< The highest number of a match so far.
std::array<RoomPlayer,kSeats> players; ///< The seats.
RoomState mine,                    ///< How far the player himself is.
    told;                          ///< What the others know of that.

/** Where the match is. */
enum Match {MATCH_NONE,            ///< There is none.
    MATCH_CHOSEN,                  ///< The song list closes for it.
    MATCH_RUNNING,                 ///< Its screens are there.
    MATCH_STOPPED,                 ///< The player has left it before the song.
    MATCH_OVER                     ///< The song has a result, or was left. The song list has not come yet.
};
int match=MATCH_NONE,              ///< The #Match.
    round_=0,                      ///< Its number.
    matchSong=-1,                  ///< Its song.
    matchSeat=-1,                  ///< The player's own seat in it. It stays when the connection is gone.
    mask=0;                        ///< A bit for everybody in it.
bool listThere=false,              ///< The song list has taken orders since the last song.
    waiting=false,                 ///< See matchWaits().
    gone=false,                    ///< The song may begin, or has begun.
    anyway=false,                  ///< See beginAnyway().
    leaves=false,                  ///< The player has left the song.
    owes=false;                    ///< The host has left the match before the others knew when to begin. He still has to tell them.
ULONGLONG began=0,                 ///< When the match has begun.
    goAt=0,                        ///< When the song shall begin. 0 while that is not known.
    pinged=0,                      ///< When the last #SAY_PING was sent.
    escaped=0,                     ///< When the key for the menu was pressed last.
    apart=0,                       ///< Since when the connection is lost. 0 while it is there.
    left_=0;                       ///< Since when the others are ready for the song while the host, who should begin it, has left. 0 for not now.
unsigned trip=0,                   ///< ms for the fastest message to the host and back in this match, 0 for none yet.
    ahead=0;                       ///< So many ms the host's clock is ahead of the own one, as that message has shown. May wrap around.
std::deque<TalkLine> lines;        ///< See talk().
unsigned changes=0;                ///< See talkCount().
std::vector<Queued> queue;         ///< See roomQueue().
unsigned said=0,                   ///< See talkLines().
    visits=0;                      ///< See roomVisit().
bool locked=false,                 ///< See queueLocked().
    draws=false,                   ///< See queueDraws().
    played=false,                  ///< The room's song was played.
    linkAsked=false,               ///< See askLink().
    told_=false;                   ///< The result of this match was sent.
Whereabouts looks=WHERE_ELSE;      ///< See lookingAt().
ULONGLONG lookedAt=0;              ///< When that was said last.
double breath=8;                   ///< How many texts and stickers the player may still send now.
ULONGLONG breathed=0;              ///< When #breath was filled last.
size_t sent=0;                     ///< Bytes of the own play that the others have.
int sentPlay=0;                    ///< Which of the recorder's plays that is.
RoomResult myResult;               ///< The own result.

/** The computer's clock in ms. It goes on while the game is held. */
ULONGLONG clock_(){return GetTickCount64();}
/** Sends a message to all others, or to one seat. */
void say(const Bytes& what,int to=-1){
    if(me<0)return;
    const auto sealed=seal.on()?seal.close(me,to,what):what;
    if(sealed.empty())return;
    Bytes m;
    if(to<0)m.push_back('A');
    else{m.push_back('T');m.push_back(std::uint8_t(to));}
    m.insert(m.end(),sealed.begin(),sealed.end());
    wire.send(std::move(m));
}
/** Begins a message with numbers. */
Bytes words(Say what,std::initializer_list<unsigned> numbers={}){
    Bytes m{what};
    for(const unsigned n:numbers)putNumber(m,n);
    return m;
}
/** Who the player is. */
void sayCard(int to=-1){
    auto m=words(SAY_CARD,{unsigned(kRoomVersion),unsigned(kPlayVersion)});
    const char* name=CurrentSession()->SignedIn()?CurrentSession()->Name():"";
    auto& p=players[size_t(me)];
    p.name=settingText("link.name",name?name:"").substr(0,8);           // the setting is for tests, like the next one
    p.avatar=setting("link.avatar",PlayerOf(0)->AvatarId());p.title=PlayerOf(0)->TitleId();p.navigator=Options()->navigatorId;
    putText(m,p.name);
    for(const int v:{p.avatar,p.title,p.navigator})putSigned(m,v);
    say(m,to);
}
/** How far he is. */
void sayState(int to=-1){
    say(words(SAY_STATE,{unsigned(mine.ready)|unsigned(mine.playable)<<1,unsigned(mine.phase),unsigned(mine.round),unsigned(mine.difficulty),mine.files,unsigned(mine.where)}),to);
}
/** The song. */
void saySong(int to=-1){say(words(SAY_SONG,{unsigned(song+1),unsigned(lastRound)}),to);}
/** The queue. */
void sayQueue(int to=-1){
    auto m=words(SAY_QUEUE,{unsigned(locked)|unsigned(draws)<<1,unsigned(queue.size())});
    for(auto& q:queue){putNumber(m,unsigned(q.song));putNumber(m,unsigned(q.seat));}
    say(m,to);
}
/** The match. */
void sayBegin(int to=-1){say(words(SAY_BEGIN,{unsigned(round_),unsigned(matchSong),unsigned(mask)}),to);}
/** His result. */
void sayResult(int to=-1){
    const auto& r=myResult;
    say(words(SAY_RESULT,{unsigned(round_),unsigned(r.clear)|unsigned(r.fullChain)<<1|unsigned(r.perfect)<<2,r.score,r.chain,r.hits[0],r.hits[1],r.hits[2],r.hits[3]}),to);
}
/** The part of the own play from a place on. */
void sayPlay(const Bytes& all,size_t from,int to=-1){
    while(from<all.size()){
        const size_t size=std::min(all.size()-from,size_t(kPiece));
        auto m=words(SAY_PLAY,{unsigned(round_),unsigned(from)});
        m.insert(m.end(),all.begin()+ptrdiff_t(from),all.begin()+ptrdiff_t(from+size));
        say(m,to);
        from+=size;
    }
}
/** Everything that somebody has to know who has just come, or come back. */
void sayAll(int to=-1){
    sayCard(to);sayState(to);
    if(isHost()){
        saySong(to);sayQueue(to);
        if(match!=MATCH_NONE&&match!=MATCH_OVER&&(to<0||mask>>to&1)){
            sayBegin(to);
            if(goAt)say(words(SAY_GO,{unsigned(round_),unsigned(goAt)}),to);
        }
    }
    if(match==MATCH_NONE)return;
    int number=0;
    size_t ready=0;
    if(const auto* play=livePlay(number,ready);play&&number==sentPlay){
        const auto known=sent;                                         // what comes after that goes to everybody anyway
        sayPlay(Bytes(play->stream().begin(),play->stream().begin()+ptrdiff_t(known)),0,to);
    }
    if(myResult.there)sayResult(to);
}
/** A player's name. */
std::wstring nameOf(int seat){
    const auto& p=players[size_t(seat)];
    wchar_t out[40]{};
    MultiByteToWideChar(932,0,p.name.data(),int(p.name.size()),out,39);
    return *out?out:L"Guest";
}
/** Title of a song. */
std::wstring titleOf(int id){const auto* s=id>=0&&id<=Avatars()->lastSong?Avatars()->Song(id):nullptr;return s?gameText(s->title):L"A song you do not have";}
/** Whether something may be heard now: not in a song, and not while it is about to begin. */
bool mayBeep(){return talkMode()==TALK_ALL&&!flow::hasTask("CGameMainTask");}
/** Adds a line to the talk. */
void note(TalkLine line){
    // In the song list a message at the top says what was missed.
    if(line.seat!=me&&!panelOpen()&&flow::hasTask("CSelectMusicTask"))
        tellPlayer(line.seat<0?L"Link Play":line.name,line.sticker?line.sticker==kVoice?L"♪":stickerText(line.sticker):line.text);
    lines.push_back(std::move(line));
    if(lines.size()>60)lines.pop_front();
    ++changes;++said;
}
/** The room itself says something. */
void announce(const std::wstring& text){note({-1,0,1,{},text});}
/** Somebody, also the player himself, has sent a sticker. */
void stick(int seat,int id,int voice){
    auto& p=players[size_t(seat)];
    const auto now=clock_();
    p.stickers=p.sticker==id&&now-p.stuck<3000?p.stickers+1:1;
    p.sticker=id;p.stuck=now;
    if(!lines.empty()&&lines.back().seat==seat&&lines.back().sticker==id&&p.stickers>1){++lines.back().times;++changes;}
    else note({seat,id,1,nameOf(seat),{}});
    if(!mayBeep())return;
    if(id==kVoice)VoiceTask()->Say(VOICE_NAVIGATOR,p.navigator,18,voice,0,true,-1,nullptr); // 18 is "matching", the arcade's own lines for this
    else beep(seat==me?"SE_MES_SEND":"SE_MES_SEL");
}
/** The host has changed the queue. */
void queueChanged(){++changes;sayQueue();}
/** Whether everybody is back from the last match, so that the host can go on. */
void nextSong();
/** The host adds a song for somebody. */
void enqueue(int id,int seat){
    if(id<0||id>Avatars()->lastSong||isOwn(id)||!chartThere(id,0)||int(queue.size())>=kQueueMost)return; // custom songs have another number for everybody
    queue.push_back({id,seat});
    announce(nameOf(seat)+L" adds "+titleOf(id));
    queueChanged();
    nextSong();
}
/** A sum of the chart files of a song, 0 when they are not there. The same files give the same play. */
unsigned chartFiles(int id){
    unsigned sum=0;
    for(int d=0;d<4;++d){
        if(!chartThere(id,d))continue;
        std::vector<char> file;
        const auto* s=Avatars()->Song(id);
        if(!flow::readFile((std::string("data/stage/")+s->chart[d]+s->text9C+".dat").c_str(),file))return 0;
        sum=playSum(file.data(),file.size(),sum);
    }
    return sum;
}
/** A song was chosen, by the player himself or by the host. */
void takeSong(int id){
    if(id==song)return;
    song=id;
    mine.ready=false;
    mine.playable=song>=0&&!isOwn(song)&&chartThere(song,0);
    const auto from=clock_();
    mine.files=mine.playable?chartFiles(song):0;
    mine.playable=mine.files!=0;
    flow::note("Link: the song is %d, files %08x, read in %u ms",song,mine.files,unsigned(clock_()-from));
}
/** Whether a match can begin now: in the song list of Free Play. */
bool canBegin(){return match==MATCH_NONE&&freePlay()&&!freePlayStopped()&&canFind()&&!courseBegins();}
/** Begins a match. */
void beginMatch(int number,int id,int who){
    if(match!=MATCH_NONE)return;                                       // cannot be: the host waits until everybody is back
    round_=lastRound=number;matchSong=id;mask=who;matchSeat=me;
    began=clock_();goAt=0;
    gone=anyway=waiting=leaves=owes=false;left_=0;
    myResult={};
    sent=0;sentPlay=0;trip=0;pinged=0;
    mine.ready=false;mine.round=number;
    played=true;told_=false;
    if(!canBegin()||!(who>>me&1)||!mine.playable){                     // a host who begins a song that is not here is not genuine
        mine.phase=PHASE_LEFT;
        flow::note("Link: match %d begins without this player",number);
        return;
    }
    mine.phase=PHASE_CHOOSING;
    match=MATCH_CHOSEN;
    flow::note("Link: match %d begins, song %d, players %x",number,id,unsigned(who));
    if(panelOpen())closePanel();
}
/** Whether a number of a match can be true. Every game counts on by one from the highest that it has heard, so a wild one would end its matches for good. */
bool nearBy(unsigned number){return number<=0xffffff&&int(number)<=lastRound+10000;}
/** A message from another player. */
void hear(int seat,const Bytes& m){
    if(m.empty()||seat==me)return;
    auto& p=players[size_t(seat)];
    p.here=p.linked=true;
    Taker t{m.data()+1,m.data()+m.size()};
    if(m[0]==SAY_CARD){
        const unsigned version=t.number(),plays=t.number();
        const auto name=t.text(8);
        const int avatar=t.either(),title=t.either(),navigator=t.either();
        p.other=version!=unsigned(kRoomVersion)||plays!=unsigned(kPlayVersion);
        if(!p.other&&!t.fine())return;
        const bool first=!p.known;
        if(first)flow::note("Link: seat %d is a player%s",seat,p.other?" with another version":"");
        p.known=true;p.name=name;p.avatar=avatar;p.title=title;p.navigator=navigator;
        if(first){announce(nameOf(seat)+(p.other?L" has another version of the game":L" is here"));if(mayBeep())beep("SE_WIN_OPEN");}
        return;
    }
    if(p.other)return;             // his messages may mean something else
    const bool host=seat==hostSeat();
    switch(m[0]){
    case SAY_STATE:{
        RoomState s;
        const unsigned flags=t.number(),phase=t.number(),number=t.number(),difficulty=t.number();
        s.files=t.number();
        const unsigned where=t.number();
        if(where>=WHERE_COUNT||!t.fine()||phase>=PHASE_COUNT||difficulty>3||!nearBy(number))return;
        s.ready=flags&1;s.playable=flags&2;s.phase=int(phase);s.round=int(number);s.difficulty=int(difficulty);s.where=int(where);
        p.state=s;
        lastRound=std::max(lastRound,s.round);
        break;
    }
    case SAY_SONG:{
        const unsigned id=t.number(),number=t.number();
        if(!host||!t.fine()||id>0x10000||!nearBy(number))return;
        lastRound=std::max(lastRound,int(number));
        // An id that this game does not know stays chosen, so that the page can say what is wrong.
        if(int(id)-1!=song&&id){announce(L"Next song: "+titleOf(int(id)-1));if(mayBeep())beep("SE_VS_INFO");}
        takeSong(int(id)-1);
        break;
    }
    case SAY_TEXT:{
        if(talkMode()==TALK_OFF)return;
        const auto text=t.text(kSayMost*4);
        if(!t.fine()||text.empty())return;
        std::wstring wide(text.size()+1,0);
        wide.resize(size_t(std::max(0,MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),int(text.size()),wide.data(),int(wide.size())))));
        // Nothing that could mix up the lines of the page.
        std::erase_if(wide,[](wchar_t c){return c<32||(c>=0x7f&&c<0xa0)||(c>=0x200b&&c<=0x200f)||(c>=0x2028&&c<=0x202e)||(c>=0x2066&&c<=0x2069)||c==0xfeff;});
        if(wide.size()>kSayMost)wide.resize(kSayMost);
        if(wide.empty())return;
        note({seat,0,1,nameOf(seat),wide});
        if(mayBeep())beep("SE_MES_SEL");
        break;
    }
    case SAY_STICKER:{
        const unsigned id=t.number(),voice=t.number();
        if(talkMode()==TALK_OFF||!t.fine()||(id?!stickerThere(int(id)):voice<1||voice>2))return;
        stick(seat,id?int(id):kVoice,int(voice)-1);
        break;
    }
    case SAY_QUEUE:{
        const unsigned flags=t.number(),many=t.number();
        if(!host||!t.fine()||many>unsigned(kQueueMost))return;
        std::vector<Queued> all;
        for(unsigned n=0;n<many;++n){
            const unsigned id=t.number(),who=t.number();
            if(!t.fine()||id>0xffff||who>=unsigned(kSeats))return;
            all.push_back({int(id),int(who)});
        }
        if(all.size()>queue.size()&&!all.empty())announce(nameOf(all.back().seat)+L" adds "+titleOf(all.back().song));
        locked=flags&1;draws=flags&2;queue=std::move(all);
        ++changes;
        break;
    }
    case SAY_WISH:{
        const unsigned what=t.number(),id=t.number(),at=t.number();
        if(!isHost()||!t.fine()||id>unsigned(Avatars()->lastSong))return;
        if(!what){if(!locked)enqueue(int(id),seat);}
        else if(what==1&&at<queue.size()&&queue[at]==Queued{int(id),seat}){queue.erase(queue.begin()+ptrdiff_t(at));queueChanged();}
        break;
    }
    case SAY_BEGIN:{
        const unsigned number=t.number(),id=t.number(),who=t.number();
        if(!host||!t.fine()||!nearBy(number)||int(number)<=round_||int(id)!=song)return;
        beginMatch(int(number),int(id),int(who&15));
        break;
    }
    case SAY_GO:{
        const unsigned number=t.number(),when=t.number();
        if(!host||!t.fine()||int(number)!=round_||goAt||match==MATCH_NONE)return;
        // By the host's clock, so it does not matter how long this message took. Without a measured one it counts from now.
        const int left=trip?int(when-ahead-unsigned(clock_())):kLead;
        goAt=clock_()+ULONGLONG(std::clamp(left,1,kLead));
        flow::note("Link: match %d, the song begins in %d ms, a message to the host and back takes %u ms",round_,left,trip);
        break;
    }
    case SAY_PLAY:{
        const unsigned number=t.number(),from=t.number();
        if(!t.fine()||number>0xffffff||int(number)<p.playRound)return;
        if(int(number)>p.playRound){p.playRound=int(number);p.stream.clear();}
        const size_t size=size_t(t.to-t.from);
        // A piece can come twice, after a connection was lost. One that lies too far ahead belongs to a gap that will still be closed.
        if(from>p.stream.size()||from+size<=p.stream.size()||from+size>size_t(kStreamRoom))return;
        p.stream.insert(p.stream.end(),t.from+(p.stream.size()-from),t.to);
        break;
    }
    case SAY_RESULT:{
        RoomResult r;
        const unsigned number=t.number(),flags=t.number();
        r.score=t.number();r.chain=t.number();
        for(auto& n:r.hits)n=t.number();
        if(!t.fine()||number>0xffffff||r.score>1000000)return;
        r.there=true;r.clear=flags&1;r.fullChain=flags&2;r.perfect=flags&4;
        if(p.resultRound!=int(number))flow::note("Link: match %u, seat %d has %u points",number,seat,r.score);
        p.result=r;p.resultRound=int(number);
        break;
    }
    case SAY_PING:{
        const unsigned number=t.number();
        if(isHost()&&t.fine())say(words(SAY_PONG,{number,unsigned(clock_())}),seat);
        break;
    }
    case SAY_PONG:{
        const unsigned then=t.number(),his=t.number(),took=unsigned(clock_())-then+1;
        if(!host||!t.fine()||took>10000||(trip&&took>=trip))return;
        trip=took;ahead=his-(then+took/2);
        break;
    }
    }
}
/** A message from the relay. */
void read(const Bytes& m){
    if(m.size()<2)return;
    const int seat=m[1];
    if(seat>=kSeats)return;
    auto& p=players[size_t(seat)];
    const auto lose=[](RoomPlayer& who){if(who.linked){who.linked=false;who.lost=clock_();}};
    switch(m[0]){
    case 'W':
        if(m.size()<3)return;
        if(me>=0&&me!=seat)for(auto& old:players)old={};               // the seat was given away meanwhile
        me=seat;
        for(int n=0;n<kSeats;++n){
            auto& who=players[size_t(n)];
            const bool there=m[2]>>n&1;
            if(!there){who.here=false;lose(who);}
            else who.here=who.linked=true;
        }
        players[size_t(me)].known=true;
        flow::note("Link: connected, seat %d",me);
        sayAll();
        break;
    case 'J':
        if(seat==me)return;
        p.here=p.linked=true;
        flow::note("Link: seat %d is connected",seat);
        sayAll(seat);
        break;
    case 'L':if(p.known&&p.linked)announce(nameOf(seat)+L" has lost the connection");lose(p);flow::note("Link: seat %d has lost its connection",seat);break;
    case 'G':
        if(p.known&&seat!=me)announce(nameOf(seat)+L" has left");
        lose(p);p.here=p.known=p.other=false;p.state=RoomState();
        flow::note("Link: seat %d has left",seat);
        break;
    case 'M':{
        Bytes what(m.begin()+2,m.end()),plain;
        if(!seal.on())hear(seat,what);
        else if(seal.open(seat,me,what,plain))hear(seat,plain);
        else if(!strange++)flow::note("Link: a message is not genuine and does not count");
        break;
    }
    }
}
/** Sends what the player has pressed since the last time. */
void sendPlay(){
    int number=0;
    size_t ready=0;
    const auto* play=match==MATCH_NONE?nullptr:livePlay(number,ready);
    if(!play)return;
    if(number!=sentPlay){
        if(mine.phase!=PHASE_PLAYING)return;                           // that is the one of the match before
        sentPlay=number;sent=0;
    }
    if(sent>=ready)return;
    sayPlay(Bytes(play->stream().begin(),play->stream().begin()+ptrdiff_t(ready)),sent);
    sent=ready;
}
void nextSong(){
    if(!isHost()||match!=MATCH_NONE||queue.empty()||(song>=0&&!played))return;
    // Nobody may miss his own result, or be asked about the next song before he is back.
    for(int n=0;n<kSeats;++n)if(const auto& p=players[size_t(n)];n!=me&&p.here&&p.linked&&p.known&&!p.other&&p.state.phase>PHASE_ROOM&&p.state.phase<PHASE_DONE)return;
    const size_t at=draws?size_t(clock_()/7%queue.size()):0;
    const auto next=queue[at];
    queue.erase(queue.begin()+ptrdiff_t(at));
    announce((draws?L"Drawn by lot: ":L"Next song: ")+titleOf(next.song));
    if(mayBeep())beep(draws?"SE_VS_STAR":"SE_VS_INFO");
    if(next.song==song)song=-1;    // once more the same one
    played=false;
    takeSong(next.song);
    saySong();
    queueChanged();
}
/** What the player does while no match runs. */
Whereabouts whereNow(){
    if(!flow::noPicture&&GetForegroundWindow()!=flow::window&&!setting("link.auto",0))return WHERE_AWAY;
    if(clock_()-lookedAt<500||(looks==WHERE_PICKING&&panelOpen()))return looks;
    if(flow::hasTask("CSelectMusicTask"))return WHERE_SONGS;
    return flow::hasTask("CResultTask")?WHERE_RESULT:WHERE_ELSE;
}
/** The own result, as soon as the game knows it. */
void ownResult(const PlayResult& r){
    if(std::exchange(told_,true))return;
    myResult={true,r.clear,r.fullChain,r.perfect,r.base+r.chainBonus+r.clearBonus,r.maxChain,{}};
    for(int i=0;i<4;++i)myResult.hits[i]=unsigned(r.counts[i]);
    mine.phase=PHASE_DONE;
    auto& own=players[size_t(matchSeat)];
    own.result=myResult;own.resultRound=round_;own.state=mine;
    sayResult();
    flow::note("Link: match %d, own result %u points",round_,myResult.score);
}
/** Whether everybody else in the match waits for the song, or is not in it any more. */
bool othersWait(){
    for(int n=0;n<kSeats;++n){
        const auto& p=players[size_t(n)];
        if(n==me||!(mask>>n&1)||!p.here||(!p.linked&&clock_()-p.lost>kPatience))continue;
        if(p.state.round==round_?p.state.phase==PHASE_CHOOSING||p.state.phase==PHASE_LOADING:clock_()-began<10000)return false;
    }
    return true;
}
/** The host tells everybody when the song begins, once all are ready. */
void sendGo(){
    if(goAt||(!anyway&&!othersWait()))return;
    owes=false;
    goAt=clock_()+kLead;
    say(words(SAY_GO,{unsigned(round_),unsigned(goAt)}));
    flow::note("Link: match %d, the song begins in %d ms",round_,kLead);
}
/** What the host's game does for all, and what the others ask him. */
void hostDuties(){
    if(!roomOpen())return;
    if(owes&&isHost())sendGo();                                        // he is not in the match himself any more
    if(!isHost()){
        if(match!=MATCH_NONE&&match!=MATCH_OVER&&!goAt&&clock_()-pinged>=500){pinged=clock_();say(words(SAY_PING,{unsigned(pinged)}),hostSeat());}
        return;
    }
    if(match==MATCH_NONE){
        int many=0,who=0;
        for(int n=0;n<kSeats;++n){
            const auto& p=players[size_t(n)];
            if(!p.here)continue;
            const auto& s=n==me?mine:p.state;
            if(!p.linked||!p.known||p.other||!s.ready||!s.playable||s.files!=mine.files||(n!=me&&s.phase>PHASE_ROOM&&s.phase<PHASE_DONE))return;
            ++many;who|=1<<n;
        }
        if(many<2||song<0||played||!canBegin())return;
        ++lastRound;
        beginMatch(lastRound,song,who);
        sayBegin();
        return;
    }
    if(match==MATCH_OVER||!waiting)return;
    sendGo();
}
/** For tests and the test friend: goes into a room, is ready, and ends the program after so many matches. */
void playAlone(){
    static bool been=false;
    static int seen=0,rounds=0;
    static ULONGLONG over=0;
    if(match!=MATCH_NONE&&round_!=seen){seen=round_;++rounds;}
    const int most=setting("link.rounds",0);
    if(been&&match==MATCH_NONE&&!panelOpen()&&(!in||(most&&rounds>=most))){
        if(!over)over=clock_();
        // The last messages of the others are still on their way.
        if(clock_()-over>(in?3000u:0u)){flow::note("Link: the test player goes home");leaveRoom();PostQuitMessage(0);been=false;}
        return;
    }
    over=0;
    if(!canBegin()||!listThere||panelOpen())return;
    if(!in&&!been){
        been=true;
        if(const auto join=settingText("link.join","");!join.empty())joinRoom(join);
        else if(setting("link.internet",0))hostInternet();
        else hostRoom();
        return;
    }
    if(!roomOpen())return;
    if(isHost()&&roomPlayers()>=setting("link.players",2)&&(!most||rounds<most)){
        // "411 889": the songs one after the other.
        const auto list=settingText("link.songs","");
        const char* at=list.c_str();
        std::vector<int> all;
        for(char* end=nullptr;*at;at=end){const long n=strtol(at,&end,10);if(end==at)break;all.push_back(int(n));}
        if(!all.empty())setRoomSong(all[size_t(rounds)%all.size()]);
    }
    if(!mine.ready&&whyNotReady().empty())setReady(true);
}
/** Goes into a room. */
void enter(const std::vector<WirePlace>& places,const std::string& name,bool host,const std::string& key=newKey(),const std::string& secret={}){
    code=name;in=true;trouble.clear();
    secretOf=secret;strange=0;
    lines.clear();queue.clear();locked=draws=played=false;++changes;++visits;
    seal.begin(secret);
    if(round_>10000)round_=0;      // nobody has played so many: somebody has told a wrong number
    me=-1;song=-1;lastRound=round_;owes=false;left_=0;
    players={};mine={};mine.round=round_;
    wire.open(places,code,host,key);
}
/** Where the player says that his home can be reached: `link.address`, a name or address, with a port if it is another one. */
Address ownAddress(){
    const auto text=settingText("link.address","");
    if(text.empty())return {};
    if(const auto colon=text.find(':');colon!=text.npos&&text.find(':',colon+1)==text.npos)
        return {text.substr(0,colon),std::clamp(atoi(text.c_str()+colon+1),1,65535)};
    return {text,doorPort};
}
/** For tests: writes the invitation into a file, once it is there. */
void tell(){
    static std::string last;
    const auto file=settingText("link.tell","");
    if(file.empty()||!in||!relay)return;
    if(const auto now=roomInvitation();!now.empty()&&now!=last){
        last=now;
        std::ofstream(file+".new")<<now;
        MoveFileExA((file+".new").c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING);
    }
}
/** How the relay is found. The one of the settings, or the local network. */
WirePlace usualPlace(){
    auto place=readPlace(settingText("link.relay",""));
    if(place.host.empty()){place.look=setting("link.look",kLookPort);place.here=setting("link.here",0)!=0;}
    return place;
}
}
void hostRoom(){
    leaveRoom();
    auto name=settingText("link.code","");
    if(name.size()!=size_t(kCodeSize))name=secret(kCodeSize,kCodeLetters);
    const auto key=newKey();
    auto place=usualPlace();
    if(place.host.empty()){
        relay=std::make_unique<Relay>();
        if(!relay->open(name,key,place.here,place.look)){relay.reset();flow::note("Link: no room can be opened, port %d",place.look);trouble=L"Windows does not allow the game to open a room.";return;}
        flow::note("Link: a room is open on port %d",relay->port());
        place={L"127.0.0.1",relay->port(),false,0,false};
    }
    enter({place},name,true,key);
}
void hostInternet(){
    leaveRoom();
    const auto secret=randomBytes(kSecretSize);
    const auto key=newKey();
    Seal names;
    names.begin(secret);
    const bool here=setting("link.here",0)!=0;
    relay=std::make_unique<Relay>();
    if(!relay->openInternet(names.room(),key,here,std::clamp(setting("link.port",kInternetPort),1024,65000))){
        relay.reset();flow::note("Link: no room for the internet can be opened");trouble=L"Windows does not allow the game to open a room.";return;
    }
    doorPort=relay->port();
    flow::note("Link: a room for the internet is open on port %d",doorPort);
    // In a test nothing may ask the real router, or be reached from outside.
    const auto ask=settingText("link.router","");
    if(!here||!ask.empty())router.open(doorPort,ask);
    enter({{L"127.0.0.1",doorPort,false,0,false}},names.room(),true,key,secret);
}
bool roomIsInternet(){return in&&!secretOf.empty();}
/** The addresses of this computer at home, and the one of its own on the internet. The page of the room wants them in every frame, and Windows takes some ms to
 * tell, so they are asked for every few seconds. */
const std::pair<std::vector<std::string>,std::string>& addresses(){
    static std::pair<std::vector<std::string>,std::string> known;
    static ULONGLONG asked=0;
    if(!asked||clock_()-asked>5000){known={homeAddresses(),ownSix()};asked=clock_();}
    return known;
}
std::string roomInvitation(){
    if(!relay||!roomIsInternet()||router.state()==ROUTER_ASKS)return {};
    Invitation v{secretOf,{}};
    if(router.state()==ROUTER_OPEN)v.places.push_back({router.address(),router.port()});
    if(const auto own=ownAddress();!own.host.empty())v.places.push_back(own);
    // A friend in the same home, or in the same VPN, needs these.
    if(setting("link.here",0))v.places.push_back({"127.0.0.1",doorPort});
    else{
        if(router.state()!=ROUTER_OPEN)if(const auto& six=addresses().second;!six.empty())v.places.push_back({six,doorPort});
        for(const auto& a:addresses().first)v.places.push_back({a,doorPort});
    }
    return v.places.empty()?"":writeInvitation(v);
}
bool doorOpen(){return router.state()==ROUTER_OPEN||(router.state()!=ROUTER_ASKS&&!ownAddress().host.empty());}
std::wstring roomDoor(){
    const auto port=std::to_wstring(doorPort);
    switch(router.state()){
    case ROUTER_ASKS:return L"Asking your router to let friends in…";
    case ROUTER_OPEN:return L"Your router lets friends in.";
    case ROUTER_SHARED:return L"Your provider shares your internet address. Let a friend host.";
    default:return doorOpen()?L"Port "+port+L" has to be open in your router.":L"Your router does not help. Open TCP port "+port+L" there.";
    }
}
void joinRoom(const std::string& name){
    leaveRoom();
    if(const auto v=readInvitation(name);!v.secret.empty()){
        std::vector<WirePlace> places;
        for(const auto& a:v.places)places.push_back({std::wstring(a.host.begin(),a.host.end()),a.port,false,0,false});
        if(const auto via=readPlace(settingText("link.via",""));!via.host.empty())places={via};
        Seal names;
        names.begin(v.secret);
        enter(places,names.room(),false,newKey(),v.secret);
        return;
    }
    // For tests: through something that stands in for a bad network.
    if(const auto via=readPlace(settingText("link.via",""));!via.host.empty()){enter({via},name,false);return;}
    enter({usualPlace()},name,false);
}
void leaveRoom(){
    if(in)flow::note("Link: leaves the room");
    wire.close();
    relay.reset();
    if(const bool endless=router.forever();router.close()&&endless)set("link.left",0);
    in=false;me=-1;owes=false;
    secretOf.clear();seal.begin({});
    trouble.clear();
    for(auto& p:players)if(p.linked){p.linked=false;p.lost=clock_();}
    mine.ready=false;
}
bool inRoom(){return in;}
bool roomOpen(){return in&&me>=0&&wire.state()==WIRE_OPEN;}
std::wstring roomTrouble(){
    if(!in)return trouble;
    if(wire.state()==WIRE_LOST)return L"Connection lost. Trying again…";
    if(me<0)return L"Looking for the room…";
    return {};
}
const std::string& roomCode(){return code;}
int mySeat(){return me;}
int hostSeat(){for(int n=0;n<kSeats;++n)if(players[size_t(n)].here)return n;return -1;}
bool isHost(){return me>=0&&hostSeat()==me;}
const RoomPlayer& roomPlayer(int seat){
    static const RoomPlayer nobody;
    if(seat<0||seat>=kSeats)return nobody;                             // the own seat is -1 once the room is gone
    if(seat==me)players[size_t(seat)].state=mine;
    return players[size_t(seat)];
}
int roomPlayers(){int n=0;for(auto& p:players)n+=p.here&&p.known;return n;}
int roomSong(){return song;}
void setRoomSong(int id){
    if(!isHost()||(id==song&&!played)||id<0||id>Avatars()->lastSong||isOwn(id))return;
    if(id==song)song=-1;           // the same one once more
    played=false;
    takeSong(id);
    saySong();
    announce(L"Next song: "+titleOf(id));
}
std::wstring whyNotReady(){
    if(!roomOpen())return roomTrouble();
    if(roomPlayers()<2)return L"Waiting for a friend to join.";
    for(auto& p:players)if(p.here&&p.other)return L"Somebody here has another version of the game.";
    if(song<0||(played&&isHost()))return isHost()?L"Choose the next song, or add one to the queue.":L"The host chooses a song.";
    if(!mine.playable)return L"Your game data does not have this song.";
    const auto& host=players[size_t(hostSeat())];
    if(!isHost()&&host.state.files&&host.state.files!=mine.files)return L"Your files of this song are not the same as the host's.";
    if(!canBegin())return L"Open the song list of Free Play first.";
    return {};
}
const std::deque<TalkLine>& talk(){return lines;}
unsigned talkCount(){return changes;}
unsigned talkLines(){return said;}
unsigned roomVisit(){return visits;}
bool roomSongPlayed(){return played;}
TalkMode talkMode(){return TalkMode(std::clamp(setting("link.talk",TALK_ALL),0,2));}
/** Whether the player may say something more now. Four in a second, a few more at once. */
static bool mayTalk(){
    const auto now=clock_();
    breath=std::min(8.,breath+double(now-breathed)*.004);breathed=now;
    if(!roomOpen()||breath<1)return false;
    breath-=1;
    return true;
}
void sayText(const std::wstring& what){
    auto text=what.substr(0,kSayMost);
    while(!text.empty()&&text.back()==L' ')text.pop_back();
    if(!text.empty()&&text.back()>=0xd800&&text.back()<0xdc00)text.pop_back(); // half a letter
    if(text.find_first_not_of(L' ')==text.npos||!mayTalk())return;
    std::string plain(text.size()*3+1,0);
    plain.resize(size_t(std::max(0,WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),plain.data(),int(plain.size()),nullptr,nullptr))));
    auto m=words(SAY_TEXT);
    putText(m,plain);
    say(m);
    note({me,0,1,nameOf(me),text});
    if(mayBeep())beep("SE_MES_SEND");
}
bool sendSticker(int id){
    if((id!=kVoice&&!stickerThere(id))||!mayTalk())return false;
    static int line=0;
    line=!line;                    // a navigator has two of them
    say(words(SAY_STICKER,{unsigned(id==kVoice?0:id),unsigned(id==kVoice?line+1:0)}));
    stick(me,id,line);
    return true;
}
const std::vector<Queued>& roomQueue(){return queue;}
bool queueLocked(){return locked;}
bool queueDraws(){return draws;}
bool canQueue(){return roomOpen()&&(isHost()||!locked)&&int(queue.size())<kQueueMost;}
void queueSong(int id){
    if(!canQueue())return;
    if(isHost())enqueue(id,me);
    else say(words(SAY_WISH,{0,unsigned(id),0}),hostSeat());
}
void unqueue(int at){
    if(at<0||at>=int(queue.size()))return;
    if(isHost()){queue.erase(queue.begin()+at);queueChanged();}
    else if(queue[size_t(at)].seat==me)say(words(SAY_WISH,{1,unsigned(queue[size_t(at)].song),unsigned(at)}),hostSeat());
}
void moveQueued(int from,int to){
    const int many=int(queue.size());
    if(!isHost()||from<0||to<0||from>=many||to>=many||from==to)return;
    const auto q=queue[size_t(from)];
    queue.erase(queue.begin()+from);
    queue.insert(queue.begin()+to,q);
    queueChanged();
}
void playQueued(int at){
    if(!isHost()||at<0||at>=int(queue.size())||match!=MATCH_NONE)return;
    const int id=queue[size_t(at)].song;
    queue.erase(queue.begin()+at);
    setRoomSong(id);
    queueChanged();
}
void lockQueue(bool to){if(isHost()&&locked!=to){locked=to;queueChanged();}}
void drawQueue(bool to){if(isHost()&&draws!=to){draws=to;queueChanged();}}
void lookingAt(Whereabouts where){looks=where;lookedAt=clock_();}
void askLink(){linkAsked=true;}
bool allResults(){
    for(const int n:lastMatch())if(const auto& p=players[size_t(n)];n!=matchSeat&&stillThere(n)&&p.state.phase!=PHASE_LEFT&&!(p.result.there&&p.resultRound==round_))return false;
    return true;
}
bool amReady(){return mine.ready;}
void setReady(bool ready){mine.ready=ready&&whyNotReady().empty();}

bool matchOn(){return match!=MATCH_NONE;}
int matchRound(){return round_;}
int matchSongNow(){return matchSong;}
std::vector<int> matchFriends(){
    std::vector<int> out;
    if(match!=MATCH_NONE)for(int n=0;n<kSeats;++n)if(n!=matchSeat&&mask>>n&1)out.push_back(n);
    return out;
}
std::vector<int> lastMatch(){std::vector<int> out;for(int n=0;n<kSeats;++n)if(mask>>n&1)out.push_back(n);return out;}
bool stillThere(int seat){const auto& p=players[size_t(seat)];return p.linked||(p.here&&clock_()-p.lost<kPatience);}
bool matchWaits(){return waiting;}
int matchCount(){return goAt?int((goAt>clock_()?goAt-clock_():0)+999)/1000:-1;}
int matchOwnSeat(){return matchSeat;}
bool matchDue(){
    if(goAt)return clock_()>=goAt;
    if(!in||(apart&&clock_()-apart>kPatience))return true;
    // A host who has left the match tells the others when to begin. Builds up to PC-30 forget it, so they begin by themselves after a moment.
    const int h=hostSeat();
    const bool alone=h>=0&&h!=me&&players[size_t(h)].state.round==round_&&(players[size_t(h)].state.phase==PHASE_LEFT||players[size_t(h)].state.phase==PHASE_ROOM)&&othersWait();
    if(!alone)left_=0;
    else if(!left_)left_=clock_();
    return left_&&clock_()-left_>3000;
}
void beginAnyway(){anyway=isHost();}
void leaveMatch(){
    if(match!=MATCH_RUNNING)return;
    flow::note("Link: the player leaves match %d",round_);
    leaves=true;waiting=false;
    owes=isHost()&&!goAt;
    mine.phase=PHASE_LEFT;
    if(!flow::hasTask("CGameMainTask"))match=MATCH_STOPPED;            // the song is left by watchMatch(), once it runs
    else gone=true;
}
bool canLeaveMatch(){return match==MATCH_RUNNING&&flow::hasTask("CDifficultyTask");}
void matchEscape(){
    if(clock_()-std::exchange(escaped,clock_())<2000)leaveMatch();
}

void matchListReady(){listThere=true;}
bool matchBegins(){return match==MATCH_CHOSEN;}
bool nextMatchSong(){
    if(match==MATCH_STOPPED)match=MATCH_NONE;
    if(match!=MATCH_CHOSEN)return false;
    match=MATCH_RUNNING;
    listThere=false;
    // What the song list does with a song that was chosen, as nextCourseSong() does it.
    auto* o=Options();
    o->stageId=matchSong;
    int d=std::clamp(setting("link.difficulty",o->difficulty),0,3);
    if(!chartThere(matchSong,d)||(d==3&&!CurrentSession()->HasExtra(unsigned(matchSong))))d=2;
    o->difficulty=d;
    o->unknownCD4=0;
    o->unknownCE4=0;
    o->keysEarned+=CurrentSession()->KeysFor(unsigned(matchSong));
    AddDrawn(matchSong);
    StageBgmTask()->Request(matchSong,false,false,true);
    return true;
}
bool matchStopped(){return match==MATCH_STOPPED;}
void matchResult(const PlayResult& r){
    if(match!=MATCH_RUNNING)return;
    match=MATCH_OVER;
    ownResult(r);
}
/** Some routers keep a port open for ever, so a game that has crashed leaves it open. The next one closes it, if it is still ours. */
void tidyRouter(){
    static Router broom;
    static bool sweeps=false,been=false;
    if(!been){
        been=true;
        if(const int port=setting("link.left",0);port>0&&port<65536&&!in){
            const auto ask=settingText("link.router","");
            if(!setting("link.here",0)||!ask.empty()){broom.sweep(port,ask);sweeps=true;}
        }
    }
    if(!sweeps)return;
    for(auto& line:broom.notes())flow::note("%s",line.c_str());
    if(broom.state()==ROUTER_ASKS)return;
    sweeps=false;
    if(broom.state()==ROUTER_CLOSED&&router.state()!=ROUTER_OPEN)set("link.left",0);
    broom.close();
}
void roomFrame(){
    tidyRouter();
    if(setting("link.auto",0))playAlone();
    if(!in)return;
    for(auto& line:wire.notes())flow::note("%s",line.c_str());
    if(relay)for(auto& line:relay->notes())flow::note("%s",line.c_str());
    for(auto& line:router.notes())flow::note("%s",line.c_str());
    if(router.forever()&&setting("link.left",0)!=router.port())set("link.left",router.port());
    tell();
    for(auto& m:wire.take())read(m);
    if(wire.state()==WIRE_OFF){
        static const wchar_t* const reasons[]={L"",L"Nobody has a room with this code on your network.",L"This code is taken. Try again.",L"This room is full.",
            L"The relay cannot be reached.",L"The connection was lost."};
        static const wchar_t* const far_[]={L"",L"This room is closed. Ask for a new invitation.",L"Try again.",L"This room is full.",
            L"The host cannot be reached. Is the room still open?",L"The connection was lost."};
        const auto why=(secretOf.empty()?reasons:far_)[wire.end()];
        flow::note("Link: no connection, reason %d",wire.end());
        leaveRoom();
        trouble=why;
        return;
    }
    if(roomOpen())apart=0;
    else if(!apart)apart=clock_();
    if(wire.state()==WIRE_LOST)for(int n=0;n<kSeats;++n)if(auto& p=players[size_t(n)];n!=me&&p.linked){p.linked=false;p.lost=clock_();}
    if(mine.ready&&!whyNotReady().empty())mine.ready=false;
    mine.where=whereNow();
    nextSong();
    sendPlay();
    hostDuties();
    if(!(mine==told)){told=mine;sayState();}
}
void watchMatch(){
    static bool pages=false;       // the result has to be shown
    if(match==MATCH_RUNNING){
        const bool there=flow::hasTask("CGameMainTask");
        const int step=there?Tune()->Step():STEP_IDLE;
        mine.difficulty=std::clamp(Options()->difficulty,0,3);
        if(!leaves)mine.phase=!there?mine.phase:step==STEP_PLAY||step==STEP_DONE?PHASE_PLAYING:gone||step!=STEP_COUNT?PHASE_LOADING:PHASE_WAITING;
        static int runs=0;
        if(mine.phase==PHASE_PLAYING&&std::exchange(runs,round_)!=round_){
            FILETIME t;                // comparable between computers whose clocks are right, and on one computer always
            GetSystemTimePreciseAsFileTime(&t);
            flow::note("Link: the song of match %d runs, clock %llu ms, frame %d",round_,(ULONGLONG(t.dwHighDateTime)<<32|t.dwLowDateTime)/10000,Tune()->frame);
        }
        if(there&&step==STEP_COUNT&&!gone){
            // The second in which the game draws nothing. It is held here, and the song's clock has not begun.
            gone=waiting=true;
            openBarrier();
        }
        pages=true;
        if(const int at=setting("link.leave",0);at&&!leaves&&songRuns()&&Tune()->frame>=at){matchEscape();matchEscape();} // for tests
        if(leaves&&songRuns()){match=MATCH_OVER;leaveSong();}
        // The score is final when the game's result screen begins. The others get it now, and the comparison comes first.
        if(!leaves&&!there&&gone&&!told_&&flow::hasTask("CResultTask")){
            PlayResult r;
            if(PlayerOf(Options()->localPlayer)->GetLast(&r)){
                ownResult(r);
                openMatchResult();
                pages=false;
            }
        }
    }
    if(waiting&&!panelOpen())waiting=false;
    if(match==MATCH_OVER&&listThere&&canFind()&&!panelOpen()){
        match=MATCH_NONE;
        mine.phase=PHASE_ROOM;
        pages=false;
        if(in&&!setting("link.auto",0))openRoom();
    }
    if(linkAsked&&listThere&&canFind()&&!panelOpen()){
        linkAsked=false;
        if(in)openRoom();else openLink();
    }
    if(match==MATCH_NONE&&mine.phase!=PHASE_ROOM&&canFind())mine.phase=PHASE_ROOM;
}
bool testerWaits(){return in&&match==MATCH_NONE&&setting("link.auto",0)&&flow::hasTask("CSelectMusicTask");}
void closeRoom(){leaveRoom();}
}
