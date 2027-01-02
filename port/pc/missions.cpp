/**
 * @file
 * The missions, see `missions.hpp`.
 */
#include "theme.hpp"
#include "../flow/flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/selectmusic.h"
#include "courses.hpp"
#include "favorites.hpp"
#include "finder.hpp"
#include "keys.hpp"
#include "missions.hpp"
#include "pages.hpp"
#include "records.hpp"
#include "ownsongs.hpp"
#include "store.hpp"
#include <deque>
#include <iterator>
#include <random>

namespace pc {
namespace {
constexpr int kDaily=3,            ///< Missions of a day.
    kAllDone=2,                    ///< Trophies for all of a day, on top of one for each.
    kStep=2,                       ///< Trophies for each step of a long mission.
    kNoticeFrames=240;             ///< Frames for which a message is shown.
/** What a mission of the day wants. The numbers are in `pc.ini`: only add at the end. */
enum Kind {
    KIND_FINISH,                   ///< Finish songs.
    KIND_CLEAR,                    ///< Clear songs.
    KIND_NEW,                      ///< Play songs that were never played.
    KIND_ADLIB,                    ///< Hit AD-LIBs.
    KIND_GREAT,                    ///< Hit notes with GREAT.
    KIND_FAVORITE,                 ///< Play favorites.
    KIND_SCORE,                    ///< Reach a score on a difficulty.
    KIND_LEVEL,                    ///< Clear charts from a level on.
    KIND_NO_MISS,                  ///< Finish without a MISS.
    KIND_BEST,                     ///< Beat the own best score of a chart.
    KIND_FIRST,                    ///< Clear charts for the first time.
    KIND_SONG,                     ///< Clear a certain chart.
    KIND_RANK,                     ///< Reach rank S or better.
    KIND_CHAIN,                    ///< Reach a full chain.
    KIND_COUNT                     ///< Number of these.
};
/** A mission of the day. */
struct Mission {
    int kind,                      ///< A #Kind.
        amount,                    ///< How much is wanted.
        a,                         ///< #KIND_SCORE: the score. #KIND_LEVEL: the level. #KIND_SONG: the song. Else 0.
        b,                         ///< #KIND_SCORE and #KIND_SONG: the difficulty. Else 0.
        have;                      ///< How much there is, never more than #amount.
    /** Whether it is done. */
    bool done()const{return have>=amount;}
};
std::vector<Mission> today;        ///< The missions of #day. Empty before they are asked for.
int day=0;                         ///< Their day, such as 20261231.
/** What the long missions count. */
enum Count {COUNT_CLEARED,COUNT_SONGS,COUNT_PLAYS,COUNT_HARD,COUNT_EXTRA,COUNT_LEVEL,COUNT_RANK,COUNT_NO_MISS,COUNT_CHAIN,COUNT_PERFECT,COUNT_KINDS};
/** A long mission. */
struct Ladder {
    const wchar_t* name;           ///< What it counts, for the player.
    std::vector<int> steps;        ///< How many are wanted, step by step.
};
/** The long missions, by #Count. */
const Ladder kLadders[COUNT_KINDS]={
    {L"Charts cleared",{10,25,50,100,200,300,500,750,1000,1500,2000,2500}},
    {L"Different songs played",{10,25,50,100,200,300,400,500,600,700,800}},
    {L"Songs finished",{10,50,100,250,500,1000,2500,5000,10000}},
    {L"Hard charts cleared",{1,10,25,50,100,200,300,500,750}},
    {L"Extra charts cleared",{1,5,10,25,50,75,100}},
    {L"Highest level cleared",{3,5,7,9,10,11,12,13,14,15}},
    {L"Charts with rank S or better",{1,5,10,25,50,100,250,500,1000}},
    {L"Charts without a miss",{1,5,10,25,50,100,250,500,1000}},
    {L"Charts with a full chain",{1,5,10,25,50,100,250,500,1000}},
    {L"Perfect charts",{1,3,5,10,25,50,100}}};
/** What the card has reached. */
struct Totals {
    int counts[COUNT_KINDS]{},     ///< By #Count.
        plays[4]{},                ///< Songs finished by difficulty.
        cleared[16]{},             ///< Charts cleared by level.
        trophies=0;                ///< Charts cleared as `saves.cpp` counts them, also those without files.
    /** Steps of a long mission that are done. */
    int done(int kind)const{int n=0;for(int s:kLadders[kind].steps)n+=counts[kind]>=s;return n;}
    /** Steps of all long missions that are done. */
    int done()const{int n=0;for(int k=0;k<COUNT_KINDS;++k)n+=done(k);return n;}
};
/** Adds up the card. */
Totals readTotals(){
    Totals t;
    auto* card=CurrentSession();
    for(int id=0;id<=Avatars()->lastSong;++id){
        if(!Avatars()->Song(id)||isOwn(id))continue;                   // custom songs count for nothing but themselves
        bool played=false;
        for(int d=0;d<4;++d){
            t.trophies+=card->ClearCount(id,d)>0;
            if(!chartThere(id,d))continue;
            const auto c=readChart(id,d);
            played|=c.plays>0;
            t.plays[d]+=int(c.plays);
            t.counts[COUNT_PLAYS]+=int(c.plays);
            t.counts[COUNT_RANK]+=c.rank<=2;
            t.counts[COUNT_NO_MISS]+=c.noMisses>0;
            t.counts[COUNT_CHAIN]+=c.fullChains>0;
            t.counts[COUNT_PERFECT]+=c.perfects>0;
            if(!c.clears)continue;
            ++t.cleared[c.level];
            ++t.counts[COUNT_CLEARED];
            t.counts[COUNT_HARD]+=d==2;
            t.counts[COUNT_EXTRA]+=d==3;
            t.counts[COUNT_LEVEL]=std::max(t.counts[COUNT_LEVEL],c.level);
        }
        t.counts[COUNT_SONGS]+=played;
    }
    return t;
}
/** Trophies that missions of a day have earned so far. */
int earned(){return std::max(0,setting("missions.trophies",0));}
/** Trophies that the player has with this card. The game itself notices new ones when it reads the card. */
int trophies(const Totals& t){return std::max(CurrentSession()->TrophyCount(),t.trophies+earned()+kStep*t.done());}

/** Name of the setting that keeps a mission of the day. */
std::string key(int n){return "missions."+std::to_string(n+1);}
/** Keeps a mission of the day. */
void keep(int n){
    const auto& m=today[size_t(n)];
    char text[80];
    sprintf_s(text,"%d %d %d %d %d",m.kind,m.amount,m.a,m.b,m.have);
    set(key(n).c_str(),std::string(text));
}
/** Whether a mission makes sense, because anybody can write into `pc.ini`. */
bool good(const Mission& m){
    if(m.kind<0||m.kind>=KIND_COUNT||m.amount<1||m.amount>100000||m.have<0||m.have>m.amount)return false;
    if((m.kind==KIND_SCORE||m.kind==KIND_SONG)&&(m.b<0||m.b>3))return false;
    return m.kind!=KIND_SONG||(m.a>=0&&m.a<=Avatars()->lastSong&&chartThere(m.a,m.b));
}
/** Reads the missions of the day that were kept. False when there are none for this day. */
bool readDay(int now){
    if(setting("missions.day",0)!=now)return false;
    std::vector<Mission> found;
    for(int i=0;i<kDaily;++i){
        Mission m{};
        if(sscanf_s(settingText(key(i).c_str(),"").c_str(),"%d %d %d %d %d",&m.kind,&m.amount,&m.a,&m.b,&m.have)!=5||!good(m))return false;
        found.push_back(m);
    }
    today=std::move(found);
    day=now;
    return true;
}
/**
 * Chooses the missions of a day so that they suit the player: an easy one, a harder one, and a song.
 *
 * The same day and the same card always give the same ones.
 */
std::vector<Mission> choose(int now){
    const auto t=readTotals();
    std::mt19937 dice{unsigned(now)};
    // Not std::uniform_int_distribution, whose numbers may be others with another library.
    const auto pick=[&](const std::vector<Mission>& from){return from[dice()%from.size()];};
    int difficulty=0;                                                  // the one that he plays most, Normal at first
    for(int d=1;d<4;++d)if(t.plays[d]>=t.plays[difficulty])difficulty=d;
    if(!t.counts[COUNT_PLAYS])difficulty=1;
    int level=0;                                                       // the highest that he has cleared twice
    for(int l=1;l<=15;++l)if(t.cleared[l]>1)level=l;
    if(!level)level=t.counts[COUNT_LEVEL]?t.counts[COUNT_LEVEL]:3;
    unsigned long long sum=0;
    unsigned played=0,known=0,favorites=0;
    std::vector<Mission> songs,others;
    int easiest=99;
    for(int id=0;id<=Avatars()->lastSong;++id){
        if(!Avatars()->Song(id)||isOwn(id))continue;
        bool there=false;
        for(int d=0;d<4;++d)if(chartOpen(id,d)){
            const auto c=readChart(id,d);
            there=true;
            known+=c.plays>0;
            if(d!=difficulty)continue;
            if(c.plays){++played;sum+=c.score;}
            if(c.level<=level)songs.push_back({KIND_SONG,1,id,d,0});
            if(c.level<easiest){easiest=c.level;others.clear();}
            if(c.level==easiest)others.push_back({KIND_SONG,1,id,d,0});
        }
        favorites+=there&&isFavorite(id);
    }
    std::vector<Mission> easy{{KIND_FINISH,3,0,0,0},{KIND_CLEAR,2,0,0,0},{KIND_NEW,2,0,0,0},{KIND_ADLIB,20,0,0,0},{KIND_GREAT,500,0,0,0}};
    if(t.counts[COUNT_SONGS]+10>int(Avatars()->songCount))easy.erase(easy.begin()+KIND_NEW);
    if(favorites)easy.push_back({KIND_FAVORITE,favorites>1?2:1,0,0,0});
    // A little more than his average, in steps of 10,000.
    const int score=played?std::clamp(int(sum/played+20000)/10000*10000,500000,980000):700000;
    std::vector<Mission> hard{{KIND_SCORE,2,score,difficulty,0},{KIND_LEVEL,2,level,0,0}};
    if(t.counts[COUNT_CLEARED]+100<int(Avatars()->songCount)*3)hard.push_back({KIND_FIRST,2,0,0,0});
    if(known>=5)hard.push_back({KIND_BEST,1,0,0,0});
    if(t.counts[COUNT_NO_MISS]>=3)hard.push_back({KIND_NO_MISS,1,0,0,0});
    if(t.counts[COUNT_RANK]>=3)hard.push_back({KIND_RANK,2,0,0,0});
    if(t.counts[COUNT_CHAIN]>=3)hard.push_back({KIND_CHAIN,1,0,0,0});
    if(songs.empty())songs=others;
    std::vector<Mission> chosen{pick(easy),pick(hard),songs.empty()?Mission{KIND_FINISH,1,0,0,0}:pick(songs)};
    for(auto& m:chosen)flow::note("Missions: day %d, new: %d %d %d %d",now,m.kind,m.amount,m.a,m.b);
    return chosen;
}
/** Sees to it that #today are the missions of today. Only with a card. */
void needDay(){
    const int now=missionDay();
    if(!today.empty()&&day==now)return;
    if(readDay(now))return;
    today=choose(now);
    day=now;
    set("missions.day",day);
    for(int i=0;i<kDaily;++i)keep(i);
}
/** What a mission of the day wants, for the player. */
std::wstring words(const Mission& m){
    const auto n=number(unsigned(m.amount));
    const bool one=m.amount==1;
    const auto charts=one?std::wstring(L"a chart"):n+L" charts";
    switch(m.kind){
    case KIND_FINISH:return one?L"Finish a song":L"Finish "+n+L" songs";
    case KIND_CLEAR:return one?L"Clear a song":L"Clear "+n+L" songs";
    case KIND_NEW:return one?L"Play a song you have never played":L"Play "+n+L" songs you have never played";
    case KIND_ADLIB:return L"Hit "+n+L" AD-LIBs";
    case KIND_GREAT:return L"Hit "+n+L" notes with GREAT";
    case KIND_FAVORITE:return one?L"Play one of your favorites":L"Play "+n+L" of your favorites";
    case KIND_SCORE:return L"Score "+number(unsigned(m.a))+L" on "+(one?std::wstring(m.b==3?L"an":L"a"):n)+L" "+difficultyName(m.b)+(one?L" chart":L" charts");
    case KIND_LEVEL:return L"Clear "+charts+L" of level "+std::to_wstring(m.a)+(m.a<15?L" or higher":L"");
    case KIND_NO_MISS:return L"Finish "+charts+L" without a MISS";
    case KIND_BEST:return one?L"Beat your best score on any chart":L"Beat your best score on "+charts;
    case KIND_FIRST:return L"Clear "+charts+L" for the first time";
    case KIND_SONG:return L"Clear "+gameText(Avatars()->Song(m.a)->title);
    case KIND_RANK:return L"Get rank S or better on "+charts;
    case KIND_CHAIN:return L"Get a full chain on "+charts;
    }
    return {};
}
/**
 * How much a song counts for a mission of the day.
 * @param m  The mission.
 * @param r  The result, which is not on the card yet.
 */
int worth(const Mission& m,const PlayResult& r){
    auto* card=CurrentSession();
    const int score=int(r.base+r.chainBonus+r.clearBonus);
    switch(m.kind){
    case KIND_FINISH:return 1;
    case KIND_CLEAR:return r.clear;
    case KIND_NEW:for(int d=0;d<4;++d)if(card->PlayCount(r.stage,d)>0)return 0;return 1;
    case KIND_ADLIB:return int(r.adlibs);
    case KIND_GREAT:return r.counts[3];
    case KIND_FAVORITE:return isFavorite(r.stage);
    case KIND_SCORE:return r.difficulty==m.b&&score>=m.a;
    case KIND_LEVEL:return r.clear&&std::min(Avatars()->Song(r.stage)->level[r.difficulty],15)>=m.a;
    case KIND_NO_MISS:return r.noMiss;
    case KIND_BEST:return card->PlayCount(r.stage,r.difficulty)>0&&score>int(card->BestScore(r.stage,r.difficulty));
    case KIND_FIRST:return r.clear&&!card->ClearCount(r.stage,r.difficulty);
    case KIND_SONG:return r.clear&&r.stage==m.a&&r.difficulty==m.b;
    case KIND_RANK:return r.rank==0;
    case KIND_CHAIN:return r.fullChain;
    }
    return 0;
}

/** A message about something that is done. */
struct Notice {
    std::wstring heading,          ///< What has happened.
        text;                      ///< Which mission.
};
std::deque<Notice> notices;        ///< Messages that wait. The first one is shown.
int shown=0;                       ///< Frames for which it has been shown.
/** Shows a message as soon as the menus are there again. */
void tell(const std::wstring& heading,const std::wstring& text){if(setting("missions.notices",1))notices.push_back({heading,text});}
/** "1 trophy", "2 trophies". */
std::wstring prize(int n){return std::to_wstring(n)+(n==1?L" trophy":L" trophies");}

bool present=false,                ///< There is a player with a card.
    changed=false;                 ///< The card has got a result.
int steps[COUNT_KINDS]{};          ///< Steps of the long missions when the card was last looked at.

/**
 * Notes on the card at once that the rewards were handed out. After the game's screen for them.
 *
 * The game does that at the end of a game, which a player at home often does not wait for. Then he would get the same
 * rewards at every start. The coins, which wait for the reward screen after the game, go to the card with it.
 */
void settleRewards(){
    auto* card=CurrentSession();
    const int seen=int(card->TrophiesSeen()),count=card->TrophyCount();
    if(count<=seen)return;
    std::vector<TrophyReward> given;
    TrophyRewards(&given,seen,count,card);
    int coins=0;
    for(auto& r:given)if(r.kind==3&&r.trophies>seen)coins+=r.count;
    coins=std::clamp(coins,0,std::max(0,int(Options()->unknownD1C)));
    if(coins)card->ChangeCoins(coins,false);
    Options()->unknownD1C-=coins;
    Options()->coinsBefore+=coins;                                     // so what he can spend stays the same
    card->SetTrophiesSeen(unsigned(count));
    card->RequestCardUpdate();
    flow::note("Missions: rewards for %d to %d trophies are on the card, %d coins",seen,count,coins);
}

/** The page. */
class Missions:public Page {
    static inline bool longOnes=false; ///< Shows the long missions.
    Totals totals;                 ///< What the card has.
    std::vector<TrophyReward> rewards; ///< Rewards that are still to come.
    int count,                     ///< Trophies.
        at=0;                      ///< The chosen line: 0 the view, then the missions of the day.
    /** A bar that fills. */
    static void bar(Sheet& s,float x,float y,float w,float part,bool done){
        s.box(x,y,w,12,PAINT_FIELD);
        if(part>0)s.box(x,y,w*std::min(part,1.f),12,done?PAINT_YELLOW:0xff6fd3ff);
    }
    /** What a reward is. */
    static std::wstring words(const TrophyReward& r){
        const auto n=number(unsigned(r.count));
        return r.kind==0?L"an avatar":r.kind==1?L"a player title":r.kind==2?n+(r.count==1?L" item":L" items"):n+L" coins";
    }
    /** The missions of the day. */
    void drawDay(Sheet& s){
        SYSTEMTIME t;
        GetLocalTime(&t);
        const int left=24*60-t.wHour*60-t.wMinute;
        s.write(L"New missions in "+(left>=60?std::to_wstring(left/60)+L" h ":L"")+std::to_wstring(left%60)+L" min",360,178,20,PAINT_SOFT,SIDE_MIDDLE);
        int done=0;
        for(int i=0;i<kDaily;++i){
            const auto& m=today[size_t(i)];
            const float y=218.f+float(i)*160;
            const bool on=at==i+1;
            done+=m.done();
            theme::strip(s,y,148,on);
            s.write(pc::words(m),84,y+16,26,m.done()?PAINT_YELLOW:PAINT_WHITE,SIDE_LEFT,true,552);
            if(m.kind==KIND_SONG){
                const auto* song=Avatars()->Song(m.a);
                s.write(std::wstring(difficultyName(m.b))+L" "+std::to_wstring(std::min(song->level[m.b],15))+(song->artist&&*song->artist?L"  –  "+gameText(song->artist):L""),84,y+56,20,PAINT_SOFT,SIDE_LEFT,false,552);
            }
            bar(s,84,y+96,400,float(m.have)/float(m.amount),m.done());
            s.write(m.done()?L"Done":number(unsigned(m.have))+L" / "+number(unsigned(m.amount)),636,y+84,24,m.done()?PAINT_YELLOW:PAINT_WHITE,SIDE_RIGHT,m.done());
            s.write(prize(1),84,y+116,17,PAINT_SOFT);
        }
        s.write(L"All three: "+prize(kAllDone)+L" more"+(done==kDaily?L".  Done!":L"."),360,704,22,done==kDaily?PAINT_YELLOW:PAINT_SOFT,SIDE_MIDDLE,done==kDaily);
        theme::strip(s,764,300);
        theme::icon(s,L"Crown",310,801,34);
        s.write(L"Your trophies",84,784,22,PAINT_SOFT);
        s.write(number(unsigned(count)),636,776,40,PAINT_YELLOW,SIDE_RIGHT,true);
        s.write(L"Also one for every chart you clear for the first time.",84,824,18,PAINT_SOFT);
        const auto next=std::find_if(rewards.begin(),rewards.end(),[&](auto& r){return r.trophies>count;});
        if(next!=rewards.end()){
            int before=0;
            for(auto& r:rewards)if(r.trophies<=count)before=std::max(before,r.trophies);
            s.write(L"Next reward: "+words(*next),84,872,24,PAINT_WHITE,SIDE_LEFT,true);
            s.write(L"at "+number(unsigned(next->trophies)),636,872,24,PAINT_WHITE,SIDE_RIGHT);
            bar(s,84,914,552,float(count-before)/float(std::max(1,next->trophies-before)),false);
        }else s.write(L"You have reached all rewards.",84,872,24,PAINT_WHITE,SIDE_LEFT,true);
        const int waiting=int(std::count_if(rewards.begin(),rewards.end(),[&](auto& r){return r.trophies<=count&&r.trophies>int(CurrentSession()->TrophiesSeen());}));
        s.write(waiting?waiting==1?L"A reward is waiting for you.":std::to_wstring(waiting)+L" rewards are waiting for you.":L"No reward is waiting now.",84,952,21,
                waiting?PAINT_YELLOW:PAINT_SOFT,SIDE_LEFT,waiting>0);
        s.write(L"You get rewards at the start of a game,\nright after your card is read.",84,990,20,PAINT_SOFT);
        const bool song=at>0&&today[size_t(at-1)].kind==KIND_SONG;
        s.write(song&&canFind()?L"Button: go to this song.":song?L"In the song list, the button takes you to this song.":L"Left and right: long missions.",
                360,1180,19,PAINT_SOFT,SIDE_MIDDLE);
    }
    /** The long missions. */
    void drawLong(Sheet& s){
        s.write(L"Each step earns "+prize(kStep)+L". What you did before counts.",360,178,20,PAINT_SOFT,SIDE_MIDDLE);
        for(int k=0;k<COUNT_KINDS;++k){
            const auto& all=kLadders[k].steps;
            const int done=totals.done(k),have=totals.counts[k],many=int(all.size());
            const bool over=done==many;
            const int goal=all[size_t(over?many-1:done)];
            const float y=218.f+float(k)*94;
            theme::strip(s,y,86);
            s.write(kLadders[k].name,84,y+10,24,over?PAINT_YELLOW:PAINT_WHITE,SIDE_LEFT,true);
            s.write(number(unsigned(have))+(over?L"":L" / "+number(unsigned(goal))),636,y+10,24,over?PAINT_YELLOW:PAINT_WHITE,SIDE_RIGHT);
            bar(s,84,y+48,400,float(have)/float(goal),over);
            s.write(L"step "+std::to_wstring(done)+L" of "+std::to_wstring(many),636,y+44,18,PAINT_SOFT,SIDE_RIGHT);
        }
        s.write(L"Left and right: missions of the day.",360,1180,19,PAINT_SOFT,SIDE_MIDDLE);
    }
public:
    /** Looks at the card. */
    Missions():totals(readTotals()),count(trophies(totals)){
        needDay();
        TrophyRewards(&rewards,-1,1000000,CurrentSession());
        flow::note("Missions: page, %d trophies, %d earned, long %d, day %d",count,earned(),totals.done(),day);
        std::string line;
        for(int k=0;k<COUNT_KINDS;++k)line+=" "+std::to_string(totals.counts[k])+"/"+std::to_string(totals.done(k));
        flow::note("Missions: long%s",line.c_str());
    }
    bool update(const Moves& m)override{
        if(m.back){beep("SE_CANCEL");closePage();return true;}
        if(m.left||m.right){longOnes=!longOnes;at=0;beep("SE_MOVE");return true;}
        if((m.up||m.down)&&!longOnes){at=(at+(m.up?kDaily:1))%(kDaily+1);beep("SE_MOVE");return true;}
        if(!m.button||longOnes||!at)return false;
        const auto& mission=today[size_t(at-1)];
        const bool there=mission.kind==KIND_SONG&&goToSong(mission.a,mission.b);
        if(there)flow::note("Missions: to song %d",mission.a);
        beep(there?"SE_KETTEI":"SE_CANCEL");
        return there;
    }
    void draw(Sheet& s)override{
        theme::page(s,L"Missions");
        theme::tabs(s,{L"Today",L"Long missions"},longOnes?1:0,at==0);
        if(longOnes)drawLong(s);else drawDay(s);
    }
};
}
int missionDay(){
    if(const int test=setting("missions.test",0))return test;
    SYSTEMTIME t;
    GetLocalTime(&t);
    return t.wYear*10000+t.wMonth*100+t.wDay;
}
void earnTrophy(const wchar_t* heading,const std::wstring& text){
    set("missions.trophies",earned()+1);
    tell(heading+(L": "+prize(1)),text);
}
std::vector<MissionLine> missionLines(){
    std::vector<MissionLine> out;
    if(present&&canMark())for(auto& m:today)out.push_back({words(m),m.have,m.amount});
    return out;
}
bool hasMissions(){return present&&canMark()&&!flow::hasTask("CGameMainTask");}
void openMissions(){if(hasMissions())openPage(std::make_unique<Missions>());}

void missionResult(const PlayResult& result){
    if(isOwn(Options()->stageId))return;
    keyResult();
    if(!present||!canMark())return;
    auto r=result;
    if(setting("missions.pretend",0)){r.noMiss=r.fullChain=true;r.rank=0;} // for tests: their player is not that good
    // A song that ends after midnight still counts for the missions that were there when it began.
    if(today.empty())needDay();
    changed=true;
    int done=0;
    bool now=false;
    for(int i=0;i<kDaily;++i){
        auto& m=today[size_t(i)];
        if(!m.done()){
            m.have=std::min(m.amount,m.have+std::max(0,worth(m,r)));
            if(m.done()){
                now=true;
                set("missions.trophies",earned()+1);
                tell(L"Mission done: "+prize(1),words(m));
            }
            keep(i);
        }
        done+=m.done();
    }
    if(now&&done==kDaily){
        set("missions.trophies",earned()+kAllDone);
        set("missions.days",setting("missions.days",0)+1);
        tell(L"All missions of the day",prize(kAllDone)+L" more");
    }
    flow::note("Missions: song %d %d counted, %d %d %d, %d earned",r.stage,r.difficulty,today[0].have,today[1].have,today[2].have,earned());
}
void watchMissions(){
    const bool now=CurrentSession()&&canMark();                       // none while the program starts
    static bool rewarding=false;                                       // the game hands out rewards
    const bool rewards=now&&flow::hasTask("CTrophyRewardTask");
    if(now&&rewarding&&!rewards)settleRewards();
    rewarding=rewards;
    if(!now){present=false;return;}
    if(present&&!changed)return;
    const auto t=readTotals();
    if(!present){
        present=true;
        CurrentSession()->ListSongs();                                 // the game only asks later which songs, levels and Extra charts are open
        notices.clear();
        if(!t.counts[COUNT_PLAYS]&&(earned()||setting("missions.day",0))){ // another card than the one that earned them
            flow::note("Missions: a new card, they begin again");
            for(auto* name:{"missions.trophies","missions.days","missions.day"})set(name,0);
            forgetCourseResults();
        }
        for(int i=setting("missions.preview",0);i>0;--i)choose(i);     // for tests
        today.clear();
        needDay();
        auto& count=CurrentSession()->trophies.count;
        count=trophies(t);
        flow::note("Missions: the card has %d trophies, %d for charts, %d for days, %d for long missions, %d seen",count,t.trophies,earned(),
                   kStep*t.done(),int(CurrentSession()->TrophiesSeen()));
    }else{
        for(int k=0;k<COUNT_KINDS;++k)if(const int done=t.done(k);done>steps[k]){
            const auto text=std::wstring(kLadders[k].name)+L": "+number(unsigned(kLadders[k].steps[size_t(done-1)]));
            flow::note("Missions: long one %d, step %d",k,done);
            tell(L"Long mission: "+prize(kStep*(done-steps[k])),text);
        }
        needDay();
    }
    for(int k=0;k<COUNT_KINDS;++k)steps[k]=t.done(k);
    changed=false;
}
void tellPlayer(const std::wstring& heading,const std::wstring& text){if(notices.size()<2)notices.push_back({heading,text});}
void showMissionNotice(){
    static std::unique_ptr<Sheet> sheet;
    if(notices.empty())return;
    if(!flow::hasTask("CSelectMusicTask")&&!flow::hasTask("CRewardTask"))return;
    if(!shown)flow::note("Missions: message, %d wait",int(notices.size())-1);
    if(!flow::noPicture){
        if(!shown){
            if(!sheet)sheet=std::make_unique<Sheet>();
            sheet->clear();
            theme::strip(*sheet,4,80);       // above the headings, where the screens have nothing
            sheet->write(notices[0].heading,360,9,20,PAINT_YELLOW,SIDE_MIDDLE,true,560);
            sheet->write(notices[0].text,360,40,25,PAINT_WHITE,SIDE_MIDDLE,false,560);
        }
        showSheet(*sheet,!shown);
    }
    if(++shown<kNoticeFrames)return;
    notices.pop_front();
    shown=0;
    if(notices.empty())dropPictures();
}
}
