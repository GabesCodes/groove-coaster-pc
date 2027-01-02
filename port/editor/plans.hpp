/**
 * @file
 * Stages that the editor proposes: a scenery, colors, camera and movement for each section, and effects on strong beats. They come out of the song's own id, so two
 * songs never get the same one, and every press of the button gives another.
 */
#pragma once
#include "drafts.hpp"
#include "kits.hpp"
namespace editor {
/** A stage of the arcade that the editor offers. */
struct ArcadeStage {
    const char* chart;                 ///< Its chart, see ArcadeShelf::find().
    const char* title;                 ///< The song.
    int bars,                          ///< How long it is.
        tempo;                         ///< Beats a minute.
    int takes[3];                      ///< First bars of the passages with the most to see.
    unsigned groups;                   ///< What can be seen: bits, one for each of #kGroups.
};
inline const ArcadeStage kArcade[]={
#include "arcade.inc"
};
constexpr int kArcadeCount=int(std::size(kArcade));
/** The stage of a chart, or NULL. */
inline const ArcadeStage* arcadeStage(const std::string& chart){for(auto& a:kArcade)if(chart==a.chart)return &a;return nullptr;}
/** Cards that are dealt without repetition until all are used. */
class Deck {
    std::vector<int> cards;            ///< All of them, mixed.
    size_t at=0;                       ///< The next one.
public:
    Deck(std::vector<int> all,std::mt19937& dice):cards(std::move(all)){for(size_t i=cards.size();i>1;--i)std::swap(cards[i-1],cards[dice()%i]);}
    int next(){const int c=cards[at];at=(at+1)%cards.size();return c;}
};
/** Number of a scenery by its name. */
inline int findScene(const std::string& name){for(int i=0;i<kSceneCount;++i)if(name==sceneName(i))return i;return 0;}
/** A number out of a text. */
inline unsigned hashOf(const std::string& s){unsigned h=2166136261u;for(unsigned char c:s)h=(h^c)*16777619u;return h;}
/** How a stage is proposed. */
enum StageStyle {STYLE_SCENES,         ///< Sceneries of the library.
    STYLE_ARCADE,                      ///< Passages out of the arcade.
    STYLE_MIX                          ///< Both.
};
/** Proposes sections and what they look like. */
inline std::vector<Section> planStage(const Song& s,const std::vector<Found>& parts,unsigned seed=1,int style=STYLE_SCENES){
    std::mt19937 dice(hashOf(s.id)^seed*2654435761u);
    const auto named=[](std::initializer_list<const char*> names){std::vector<int> o;for(auto* n:names)o.push_back(findScene(n));return o;};
    Deck quiet(named({"Starfield","Still water","Moonlight","Constellations","Rainy night","Cherry blossom","Winter forest","Deep sea","Cathedral","Crystal cave","Piano","Paper house","Graveyard","Old library","Clockwork"}),dice),
        middle(named({"Night city","Gear dance","Butterflies","Skyline","Highway","Business district","Mainframe","Laboratory","Television","Factory","Spheres","Origami","Rose garden","Autumn road","Palm beach","Jungle","Mountains","Desert ruins","Ancient temple","Mirror hall","Shrine path","Haunted house","Black cats","Jazz club","Tea party","Tarot","Vampire's mansion","Swords","Running horses","Broken heart","Flower field","Toy box"}),dice),
        rising(named({"Tower","Rainbow stairs","Red alert","Warp speed","Neon tunnel","Checker tunnel","Arrow rush","Cube storm","Thunderstorm","Spiral stairs","Night train","Knife storm","Saucer attack","Ink and brush"}),dice),
        strong(named({"Gate","Open sky","Stardust","Kaleidoscope","Inferno","Dragon's flight","Angel wings","Concert","Carnival","Fireworks","Sweet hearts","Gold rush","Festival","Comic book","Pixel world","Menace","Fairy castle"}),dice),
        colors([]{std::vector<int> v;for(int i=0;i<kPaletteCount;++i)v.push_back(i);return v;}(),dice),
        arcade([]{std::vector<int> v;for(int i=0;i<kArcadeCount;++i)v.push_back(i);return v;}(),dice);
    const auto any=[&](std::initializer_list<int> v){return *(v.begin()+dice()%v.size());};
    std::vector<Section> out;
    const int n=int(parts.size());
    int verse=0,chorus=0,rest=0,intro=0,build=0;
    for(int i=0;i<n;++i){
        const auto& p=parts[size_t(i)];
        const bool before=i+1<n&&parts[size_t(i)+1].kind==Found::CHORUS,last=i==n-1&&n>2&&p.kind!=Found::CHORUS;
        const int length=(i+1<n?parts[size_t(i)+1].bar:s.bars())-p.bar;
        Section x;
        x.bar=p.bar;x.seed=dice()%100000+1;x.palette=colors.next();
        const auto number=[](const char* name,int k){return std::string(name)+(k>1?" "+std::to_string(k):"");};
        if(i==0||p.kind==Found::INTRO){x.name=number("Intro",++intro);x.scene=(i==0&&p.energy<.5?quiet:middle).next();x.energy=i==0&&p.energy<.5?0:1;x.move=any({0,1,1,5});x.camera=any({0,1,6});}
        else if(last){x.name=p.energy>.5?"Finale":"Outro";x.scene=p.energy>.35?(dice()%3?strong.next():int(FINALE)):quiet.next();x.energy=p.energy>.5?2:1;x.move=any({0,1,3});x.camera=any({0,1});x.enter=any({FLOW,FLASH,STORM});}
        else if(p.kind==Found::CHORUS){x.name="Chorus "+std::to_string(++chorus);x.scene=strong.next();x.energy=2;x.move=any({1,3,6,9,11,11});x.camera=any({1,7,9,9});x.enter=any({FLASH,SHATTER,PORTAL,STORM,STRIKE,WHIRL});}
        else if(before){x.name=number("Build",++build);x.scene=rising.next();x.energy=1+(p.energy>.5);x.move=any({2,4,6,8,10});x.camera=any({1,2,8,9});x.enter=any({FLOW,FLOW,INK,WHIRL});}
        else if(p.energy<.3){x.name=number("Break",++rest);x.scene=quiet.next();x.energy=0;x.move=any({0,1,1});x.camera=any({0,5,3,4});x.enter=any({FLOW,BLACKOUT,FLOW});}
        else{x.name="Verse "+std::to_string(++verse);x.scene=middle.next();x.energy=1;x.move=any({1,1,2,3,5,6});x.camera=any({1,1,3,4,6,7,9});x.enter=any({FLOW,FLOW,FLOW,DOORS,INK});}
        if(length<4)x.enter=x.enter==FLOW?FLOW:FLASH;
        if(style==STYLE_ARCADE||(style==STYLE_MIX&&(dice()&1))){
            for(int tries=0;tries<400;++tries){
                const auto& a=kArcade[size_t(arcade.next())];
                if(std::abs(std::log2(double(a.tempo)/s.tempo))>.42&&tries<300)continue; // its movements fit to its tempo
                const int take=a.takes[dice()%3];
                if(a.bars-take<std::min(length,10)+1)continue;
                x.from=a.chart;x.take=take;x.tinted=dice()%3==0;
                break;
            }
        }
        out.push_back(x);
    }
    return out;
}
/** Proposes effects: on the first beat of strong sections, and on notes that stand out. */
inline std::vector<Moment> planMoments(const Song& s,const std::vector<Slot>& slots,const std::vector<Found>& parts,unsigned seed=1){
    std::mt19937 dice(hashOf(s.id)*31u^seed*40503u);
    std::vector<Moment> out;
    const auto any=[&](std::initializer_list<int> v){return *(v.begin()+dice()%v.size());};
    // the objects of a section's own scenery, so that the effects belong to it
    const auto objectOf=[&](const Section& x)->std::string{
        std::vector<std::string> all;
        for(auto& l:x.extra)all.push_back(l.object);
        if(x.from.empty()&&x.scene>=SCENES)for(auto& p:kKits[x.scene-SCENES].ply)if(p.way>=0){const int n=findObject(p.object);if(n>=0&&kObjects[n].group!=3&&kObjects[n].group!=4&&kObjects[n].most()>0&&!kObjects[n].lines)all.push_back(p.object);}
        if(all.empty())all={"Star","Ring","Heart","Flat diamond","Four-point star","Hexagon"};
        return all[dice()%all.size()];
    };
    const auto hitAt=[&](int at){const size_t i=size_t(at/12);return i<slots.size()?double(slots[i].hit)+.5*double(slots[i].low)+.5*double(slots[i].high):0.;};
    for(size_t i=0;i<s.sections.size();++i){
        const auto& x=s.sections[i];
        const int from=x.bar*kBar,to=sectionEnd(s,i)*kBar;
        const double e=energyAt(parts,x.bar);
        const bool big=x.energy==2;
        if(s.seconds(from)>2&&(big||e>.5))out.push_back({from,big?2*kBeat:kBeat,big?any({Moment::SLAM,Moment::WAVE,Moment::RAYS,Moment::BURST}):any({Moment::WAVE,Moment::BURST}),any({1,2}),big?2:1,objectOf(x)});
        // every second bar or so, where the music is the strongest
        const int step=big?kBar*2:e>.4?kBar*3:kBar*4;
        for(int a=from+step;a+kBeat<to;a+=step){
            int best=a;
            double most=-1;
            for(int q=a-kBeat*2;q<=a+kBeat*2;q+=kBeat/2){const double v=hitAt(q)+(q%kBar==0?.35:q%kBeat==0?.15:0);if(q>from+kBeat&&q<to-kBeat&&v>most){most=v;best=q;}}
            if(s.seconds(best)<3)continue;
            Moment m{best,kBeat,Moment::LIGHT,any({1,1,2,4}),big?any({1,2}):any({0,1}),""};
            if(big){m.kind=any({Moment::BURST,Moment::SLAM,Moment::WAVE,Moment::RAYS,Moment::SPEED,Moment::BARRAGE,Moment::RING,Moment::PUNCH,Moment::BOLT});m.len=any({1,2,2,3})*kBeat;}
            else{m.kind=any({Moment::WAVE,Moment::PUNCH,Moment::BURST,Moment::RAYS,Moment::RAIN,Moment::LIGHT});m.len=m.kind==Moment::RAIN?6*kBeat:any({1,2})*kBeat;}
            if(showsObject(m.kind))m.object=objectOf(x);
            out.push_back(m);
        }
    }
    std::stable_sort(out.begin(),out.end(),[](auto& a,auto& b){return a.at<b.at;});
    return out;
}
}
