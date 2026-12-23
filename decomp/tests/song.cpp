/**
 * @file
 * The decompiled chart loader, judge and score without the rest of the program. See `song.hpp`.
 */
/** Lets `sprintf` and its relatives compile without warnings. */
#define _CRT_SECURE_NO_WARNINGS
#include "song.hpp"
#include <stdexcept>
#pragma warning(push)
#pragma warning(disable:4018 4100 4189 4244 4245 4389 4456 4457 4458 4701 4703 4805 4267)
namespace original {
#include "../src/notes.cpp"
#include "../src/state.cpp"
#include "../src/judge.cpp"
#include "../src/score.cpp"
#include "../src/sine.cpp"
#include "../src/vector.cpp"
#include "../src/projection.cpp"
#include "../src/reader.cpp"
#include "../src/shared.cpp"
#include "../src/stage.cpp"
#include "../src/view.cpp"
#include "../src/launch.cpp"
}
#pragma warning(pop)

/** What the global functions of the game answer from. Set as long as a Song lives. */
static original::Context* active;
namespace original {
unsigned Buttons::at(int when)const{
    if(when>=frame)return level;
    for(auto& [number,held]:past)if(number<=when)return held;
    return 0;
}
void Buttons::set(int when,unsigned next){
    past={{{frame,level},past[0]}};
    frame=when;
    pressed=next&~level;
    for(unsigned i=0;i<10;++i)if(pressed>>i&1)began[i]=when;
    level=next;
}
int InputSet::Offset(int){return 0;}                                   // JudgTimeOffset is zero
int InputSet::Direction(int,int stick,int when){
    const unsigned v=static_cast<Buttons*>(this)->at(when)>>(stick?5:0)&15;
    return 5+(v&4?-1:v&8?1:0)+3*(v&1?1:v&2?-1:0);                      // 0062E290: up over down, left over right
}
unsigned InputSet::HeldFrames(int,unsigned button,int when){           // 0062DC60
    auto& b=*static_cast<Buttons*>(this);
    return b.level>>button&1?unsigned(when-b.began[button]+1):0;
}
bool InputSet::IsDown(int,unsigned button,int when){return static_cast<Buttons*>(this)->at(when)>>button&1;}
bool InputSet::IsPressed(int,unsigned button,int){return static_cast<Buttons*>(this)->pressed>>button&1;}
Judge* StageSet::Find(unsigned){return active->judge.get();}
StageData* StageSet::Current(){return active->stage.get();}
ScoreState* StageSet::Score(unsigned){return active->score.get();}
ViewPoint& StageSet::View(){return active->view;}
Vec3& StageSet::Before(){return active->before;}
Vec3& StageSet::Here(){return active->here;}
ItemData* FindItem(int){return &active->item;}
StageSet* Stages(){return &active->stages;}
int Difficulty(){return active->difficulty;}
PlayOptions* Options(){return &active->options;}
JudgeConfig* Config(){return &active->config;}
TestConfig* Test(){return &active->test;}
ScoreRule* Rule(){return &active->rule;}
DisplayConfig* Display(){return &active->display;}
/** A guest, whose session keeps nothing. All 0. */
Session* CurrentSession(){alignas(16) static char guest[sizeof(Session)];return reinterpret_cast<Session*>(guest);}
void Session::CountHit(int){}
unsigned Session::HitCount(int){return 0;}
int ScreenWidth(){return 720;}
int ScreenHeight(){return 1280;}
void LogText(const char*){}
Prop::Prop(){}
/** Sets the plain fields of an object to 0, from one field up to another, or to its end. */
static void wipe(void* from,const void* to){std::memset(from,0,size_t(static_cast<const char*>(to)-static_cast<const char*>(from)));}
ExpConfig::ExpConfig(){wipe(&logStages,&demoSongs);}
ExpConfig::~ExpConfig()=default;
EventInfo::EventInfo(){std::memset(static_cast<void*>(this),0,sizeof *this);}
Campaign::Campaign(){wipe(&soloRate,keySongs);}
Campaign::~Campaign()=default;
NavigatorTargets::NavigatorTargets(){std::memset(static_cast<void*>(this),0,sizeof *this);}
CPlayerData::CPlayerData(){wipe(name,&results);}
CPlayerData::~CPlayerData()=default;
CGameData::CGameData(){wipe(&system,&exp);wipe(&test,&event);wipe(&settings,playerData);wipe(&stagesLeft,this+1);}
CGameData::~CGameData()=default;
// Charts are loaded without their models, which would need a display.
ModelStore* Models(){static ModelStore none;return &none;}
Model* ModelStore::LoadModel(const char*){return nullptr;}
Motion* ModelStore::LoadMotion(const char*){return nullptr;}
void ModelStore::FreeModel(Model*){}
void ModelStore::FreeMotion(Motion*){}
void ModelPose::Reset(){*this={};}
void ModelPose::Release(){}
void ModelPose::SetModel(Model*){}
void ModelPose::SetMotion(Motion*){}
void ModelPose::Update(float){}
void ModelPose::Skin(int){}
}

/** A file of a song: from the list of the 4.74 songs, else from the installed data. Empty when there is none. */
static library::Bytes songFile(const std::string& name){
    auto file=library::findListed("stage/"+name);
    if(!file)file=library::findInstalled("stage/"+name);
    return file?library::read(file,64*1024*1024):library::Bytes{};
}
ChartFiles Chart::files()const{
    ChartFiles out{songFile(name+".dat"),songFile(name+"_ext.dat"),songFile(name+"_clip.dat")};
    if(out.chart.empty())throw std::runtime_error("Missing chart "+name);
    return out;
}
std::vector<Chart> charts(){
    const auto data=library::read(library::findInstalled("boot/stage_param.dat"),2*1024*1024);
    size_t at=0;
    auto number=[&](unsigned size){
        unsigned v=0;
        while(size--)v=v<<8|data.at(at++);
        return v;
    };
    auto text=[&]{
        std::string s(number(1),' ');
        for(auto& c:s)c=char(data.at(at++));
        return s;
    };
    std::vector<Chart> out;
    for(unsigned left=number(2);left;--left){                          // the fields as 005E5E10 reads them
        const int song=int(number(4));
        for(int i=0;i<5;++i)text();                                    // titles and artist
        number(1);text();number(4);text();                             // genre, length, levels, tempo
        for(int i=0;i<5;++i)number(4);                                 // volumes, correction, preview
        number(2);                                                     // skin, kind
        for(int i=0;i<9;++i)text();                                    // sounds
        for(int k=0;k<4;++k)if(auto name=text();!name.empty())out.push_back({song,k,name});
        text();number(4);number(2);text();number(1);
    }
    if(at!=data.size())throw std::runtime_error("The song list has another layout");
    std::stable_sort(out.begin(),out.end(),[](auto& a,auto& b){return a.song<b.song;});
    return out;
}

Song::Song(const ChartFiles& files,int difficulty,int item){
    active=&context;
    for(auto [at,size]:{std::pair<void*,size_t>{&context.config,sizeof context.config},{&context.test,sizeof context.test},
                        {&context.display,sizeof context.display}})std::memset(at,0,size); // their constructors leave them as they are
    context.difficulty=context.options.difficulty=difficulty;
    context.options.itemMode=item;
    // The active block of the installed system.cfg and debug.cfg.
    auto& c=context.config;
    c.greatFloor=32;
    c.freeTapDelay=200;c.freeTapAfterMiss=1;
    c.scratchSafe=250;c.beatSafe=200;
    c.tickStart=.25f;
    c.missZoneBeats=.45f;
    constexpr int miss[]={236,202,168,168},window[]={202,168,134,134};
    for(int i=0;i<4;++i){c.earlyStart[i]=miss[i];c.early[i]=c.late[i]=window[i];c.lateEnd[i]=0;}
    c.slideExtra=34;
    context.test.noMissZone=1;
    context.item.gaugeLimit=context.item.gaugePercent=100;
    context.stage=std::make_unique<original::StageData>();
    auto text=[](const library::Bytes& b){return b.empty()?nullptr:reinterpret_cast<const char*>(b.data());};
    if(!context.stage->Load(text(files.chart),int(files.chart.size()),text(files.extension),int(files.extension.size()),
                            text(files.clip),int(files.clip.size())))throw std::runtime_error("The chart is cut short");
    context.stage->Prepare();
}
Song::~Song(){
    context.score.reset();context.judge.reset();context.stage.reset(); // while their global functions still answer
    active=nullptr;
}
void Song::begin(){
    context.judge=std::make_unique<original::Judge>(0,1u);
    context.judge->Setup(context.stage->notes,context.stage->noteCounts,&buttons);
    context.score=std::make_unique<original::ScoreState>(0,-1);
    context.score->Setup();
}
void Song::step(int now,int frame,unsigned level){
    buttons.set(frame,level);
    context.judge->Update(now,frame);
    context.score->Update(now);
}
