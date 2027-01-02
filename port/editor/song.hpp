/**
 * @file
 * A song as the editor has it: what it is called, its tempo, its notes and the sections of its stage. All places in the song are counted in parts
 * of a beat, so that nothing moves when the tempo changes.
 */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>
namespace editor {
constexpr int kBeat=48,                ///< Parts of a beat. All grids fit: 12 for a sixteenth, 8 for one of a triplet.
    kBar=4*kBeat,                      ///< Parts of a bar.
    kHeld=6*kBar;                      ///< Longest note. The game can draw 1,536 points of one, which are 28 beats of a scratch at full speed.
constexpr double kTitle=4.7;             ///< Seconds until the title has left the screen. No song of the arcade has a note before that, half of them have the first one after 6.3.
/** A note. */
struct Note {
    int at=0,                          ///< Where it is, in parts of a beat from the beginning of the song.
        len=0;                         ///< How long it is held, 0 for a short one.
    /** What it is: `o` hit, `x` critical, `S` slide, `D` both sticks slide, `H` hold, `C` both buttons held, `V` slide and hold, `W` scratch, `B` beat,
     * `a` ad-lib. */
    char kind='o';
    int dir=0;                         ///< Direction in eighths of a turn from the right, against the clock. For `D` 0 apart, 1 together, 2 both up.
    bool fly=false;                    ///< It flies in from the side.
    bool operator==(const Note&)const=default;
};
/** Whether a kind of note is held. */
inline bool isLong(char k){return k=='H'||k=='C'||k=='V'||k=='W'||k=='B';}
/** How objects of the library are placed along the route. */
enum Way {BESIDE,AVENUE,GROUND,FLOATING,THROUGH,FLOOR,BACKDROP,FALLING,FLYING,POPPING,UNDERNEATH,ALONG,WAYS};
inline constexpr const char* kWays[WAYS]={"Beside the track","Both sides","Scattered below","Floating around","Ride through it","Floor","Far background","Falling","Flying past","Popping on the beat","Large, underneath","Under the track"};
/** Objects that were added to a section. */
struct Layer {
    std::string object;                ///< Name in the library.
    int way=BESIDE,                    ///< A #Way.
        size=2,                        ///< 0 tiny to 4 huge.
        amount=1,                      ///< 0 few, 1 normal, 2 many.
        color=0,                       ///< 0 main, 1 light, 2 accent, 3 dark, 4 white, 5 rainbow.
        motion=0,                      ///< 0 still, 1 spins, 2 ticks with the beat, 3 grows on the beat, 4 sways.
        lines=0;                       ///< 0 as in the arcade, 1 lines, 2 solid, 3 both.
    bool operator==(const Layer&)const=default;
};
/** How a section begins. */
enum Enter {FLOW,FLASH,BLACKOUT,PORTAL,SHATTER,INK,DOORS,WHIRL,STORM,STRIKE,ENTERS};
inline constexpr const char* kEnters[ENTERS]={"Flow","Flash","Blackout","Portal","Shatter","Ink","Doors","Whirl","Petal storm","Lightning"};
/** An effect at a moment of the song. */
struct Moment {
    /** What happens. */
    enum Kind {LIGHT,DARK,BURST,WAVE,RAYS,SPEED,BOLT,SHAKE,PUNCH,ROLL,STOP,GLASS,SLAM,RAIN,RING,TEXT,BARRAGE,KINDS};
    int at=0,                          ///< Where, in parts of a beat.
        len=48,                        ///< How long, in parts of a beat.
        kind=LIGHT,                    ///< What happens.
        color=1,                       ///< See Layer::color.
        power=1;                       ///< 0 soft, 1 normal, 2 strong.
    std::string object;                ///< Of the library, for those that show one. Empty for the usual one. For #TEXT its words, `|` begins a new line.
    bool operator==(const Moment&)const=default;
};
inline constexpr const char* kMoments[Moment::KINDS]={"Flash","Blackout","Burst","Shockwave","Rays","Speed lines","Lightning","Shake","Zoom punch","Camera roll","Time stop","Broken glass","Giant object","Shower","Ring of objects","Text","Barrage"};
inline bool showsObject(int kind){return kind==Moment::BURST||kind==Moment::SLAM||kind==Moment::RAIN||kind==Moment::RING||kind==Moment::BARRAGE;}
/** A section of the stage. */
struct Section {
    int bar=0,                         ///< Its first bar.
        scene=0,                       ///< A #Scene.
        palette=0,                     ///< Number of its colors.
        energy=1,                      ///< 0 calm, 1 normal, 2 wild.
        camera=1,                      ///< One of #kCameras.
        move=1,                        ///< One of #kMoves.
        enter=FLOW,                    ///< An #Enter.
        pattern=-1,                    ///< Moving pattern of the background, 0 none to 7. -1: as it suits the scenery.
        take=0,                        ///< For an arcade stage: its first bar.
        tinted=0;                      ///< For an arcade stage: it gets the colors of #palette instead of its own.
    unsigned seed=1;                   ///< Another number is another variation.
    std::string name,                  ///< Such as "Chorus 1".
        from;                          ///< Chart of an arcade song whose stage is ridden through. Empty for a #Scene.
    std::vector<Layer> extra;          ///< Objects that were added.
    bool operator==(const Section&)const=default;
};
/** What can be seen along the route. Behind these twelve come the ones of `kits.hpp`. */
enum Scene {STARFIELD,CLOCKWORK,NIGHT_CITY,GEAR_DANCE,TOWER,GATE,STILL_WATER,RED_ALERT,OPEN_SKY,BUTTERFLIES,RAINBOW_STAIRS,FINALE,SCENES};
inline constexpr const char* kScenes[SCENES]={"Starfield","Clockwork","Night city","Gear dance","Tower","Gate","Still water","Red alert","Open sky","Butterflies","Rainbow stairs","Finale"};
inline constexpr const char* kPalettes[]={"Deep sea","Neon dusk","Sunrise","Lagoon","Rose","Silver","Ice","Meadow","Embers","Aurora","Stardust","Menace","Desert","Toxic","Blood moon","Candy","Royal","Autumn","Cyber","Ghost","Cherry","Midnight","Gold","Jungle"};
constexpr int kPaletteCount=int(std::size(kPalettes));
inline constexpr const char* kCameras[]={"Far","Normal","Near","From the left","From the right","Top down","Low","Orbit","Tilted","Changing"};
constexpr int kCameraCount=int(std::size(kCameras));
inline constexpr const char* kMoves[]={"Straight","Waves","Corners","Circles","Spiral climb","Hills","Zigzag","Loop","Stairs","Figure eight","Dive","Wild ride"};
constexpr int kMoveCount=int(std::size(kMoves));
inline constexpr const char* kLevelNames[4]={"Simple","Normal","Hard","Extra"};
/** A cover, as it stands in the file of the song. */
struct Art {
    std::string kind,                  ///< `png` or `jpg`.
        bytes;                         ///< The picture.
};
/** A song. */
struct Song {
    std::shared_ptr<const Art> art;    ///< The cover, NULL for none. It belongs to the steps of undo like everything else here. Sound::cover is what the file gets.
    std::string id,                    ///< See custom::About.
        title,                         ///< Title.
        artist,                        ///< Artist.
        charter;                       ///< Who made it.
    int genre=7,                       ///< See custom::About::genre.
        volume=88,                     ///< Volume in percent.
        lead=0;                        ///< Bars of the song before that bar line, see settle().
    double tempo=120,                  ///< Beats a minute.
        first=0,                       ///< Seconds in the file where a bar line is.
        sound=0,                       ///< Seconds in the file where something is heard for the first time.
        end=0,                         ///< Seconds of the song at which the music is over.
        fade=3,                        ///< How long it gets quieter before that.
        from=30,                       ///< Preview for the song list, seconds of the song.
        to=45;                         ///< Its end.
    int level[4]{};                    ///< Levels that were chosen. 0: by the notes.
    std::vector<Note> notes[4];        ///< Notes of each difficulty, in order.
    std::vector<Moment> moments;       ///< Effects at single moments, in order.
    std::vector<Section> sections;     ///< Sections of the stage, in order. The first one begins at bar 0.
    std::shared_ptr<const std::array<std::string,8>> kept; ///< Charts that somebody brought along, and behind them their second parts. Their stage is used as it is, instead of #sections. Empty for none.
    bool operator==(const Song&)const=default;
    /** Seconds of a bar. */
    double bar()const{return 240/tempo;}
    /** Seconds by which the song begins before the file, so that a bar line of the music is a bar line of the song. */
    double shift()const{return lead*bar()-first;}
    /** Chooses #lead so that there is time to get ready before the first sound. After a new tempo. */
    void settle(){lead=int(std::ceil(first/bar()-1e-9));while(shift()+sound<1.6)++lead;}
    /** Moves the notes and the sections by whole bars. */
    void moveBars(int by){
        for(auto& all:notes){for(auto& n:all)n.at+=by*kBar;std::erase_if(all,[](auto& n){return n.at<0;});}
        for(auto& m:moments)m.at+=by*kBar;
        std::erase_if(moments,[](auto& m){return m.at<0;});
        for(size_t i=1;i<sections.size();++i)sections[i].bar+=by;
        while(sections.size()>1&&sections[1].bar<=0)sections.erase(sections.begin());
        if(!sections.empty())sections[0].bar=0;
    }
    /** After a change of tempo, first beat or #lead: end and preview stay with the music, and notes and sections as well when only bars were added. */
    void follow(const Song& was){
        const double by=shift()-was.shift();
        end=std::max(5.,end+by);from=std::max(0.,from+by);to=std::max(from+2.5,to+by);
        if(tempo==was.tempo&&lead!=was.lead)moveBars(lead-was.lead);
    }
    /** Whether a bar of silence can be added before the music, or taken away. */
    bool canLead(int by)const{
        if(keeps())return false;
        if(by>0)return shift()+sound<12&&end+bar()<410;
        if(lead<1||shift()-bar()+sound<.8)return false;
        for(auto& all:notes)for(auto& n:all)if(seconds(n.at-kBar)<1.4)return false;
        return true;
    }
    /** Seconds of a place in the song. */
    double seconds(double at)const{return at/kBeat*60/tempo;}
    /** Place of a moment. */
    double place(double seconds)const{return seconds*tempo/60*kBeat;}
    /** How many bars there are until the music is over. */
    int bars()const{return std::max(1,int(std::ceil(end/bar()-.02)));}
    /** Whether the stage was brought along. */
    bool keeps()const{return kept!=nullptr;}
};
/** Puts notes into their order. */
inline void sortNotes(std::vector<Note>& n){std::stable_sort(n.begin(),n.end(),[](auto& a,auto& b){return a.at<b.at;});}
/** Counts the notes that the game counts: ad-libs are extra. */
inline int countNotes(const std::vector<Note>& n){return int(std::count_if(n.begin(),n.end(),[](auto& x){return x.kind!='a';}));}
/** How many notes come in a second, where there are any. */
inline double density(const Song& s,int d){
    int first=-1,last=0,n=0;
    for(auto& x:s.notes[d])if(x.kind!='a'){if(first<0)first=x.at;last=x.at+x.len;++n;}
    return n<2?0:n/std::max(1.,s.seconds(last-first));
}
/** Level of a chart by its notes, like the charts of the game: 1.6 notes a second are about 3, 3.3 are 6, 4.4 are 10, 6.4 are 13. */
inline int guessLevel(const Song& s,int d){
    static constexpr double at[][2]={{0,1},{1.,2},{1.6,3},{2.5,4.5},{3.3,6},{3.9,8},{4.4,10},{5.4,11.5},{6.4,13},{8,14},{10,15}};
    const double x=density(s,d);
    for(size_t i=1;i<std::size(at);++i)if(x<=at[i][0])return int(std::lround(at[i-1][1]+(at[i][1]-at[i-1][1])*(x-at[i-1][0])/(at[i][0]-at[i-1][0])));
    return 15;
}
/** The level that stands in the song list. */
inline int levelOf(const Song& s,int d){return s.level[d]?s.level[d]:guessLevel(s,d);}
/** The section in which a bar lies. */
inline int sectionAt(const Song& s,int bar){int n=0;for(size_t i=0;i<s.sections.size();++i)if(s.sections[i].bar<=bar)n=int(i);return n;}
/** The bar behind a section. */
inline int sectionEnd(const Song& s,size_t n){return n+1<s.sections.size()?s.sections[n+1].bar:s.bars();}

/** Something about a note that a player would stumble over. */
struct Problem {
    int level=0,                       ///< Difficulty.
        at=0;                          ///< Where.
    std::string why;                   ///< What is wrong, a sentence.
    bool stops=true;                   ///< The song cannot go into the game like this. Else it is only a hint.
};
/** Looks for notes that cannot be played. */
inline std::vector<Problem> problemsOf(const Song& s,int d){
    std::vector<Problem> out;
    const auto& n=s.notes[d];
    const double first=1.4,close=.045;
    const Note* held=nullptr;
    const Note* before=nullptr;
    for(auto& x:n){
        const double t=s.seconds(x.at);
        if(s.seconds(x.at+x.len)>s.end+.01)out.push_back({d,x.at,"A note lies behind the end of the music."});
        else if(t<first)out.push_back({d,x.at,"A note comes before the player is ready."});
        if(x.kind=='a')continue;
        if(held&&x.at<=held->at+held->len)out.push_back({d,x.at,"A note begins while another one is still held."});
        else if(before&&x.at==before->at)out.push_back({d,x.at,"Two notes are at the same place."});
        else if(before&&t-s.seconds(before->at+before->len)<close)out.push_back({d,x.at,"Two notes are too close together."});
        else if(before&&(x.kind=='S'||x.kind=='D')&&(before->kind=='S'||before->kind=='D')&&t-s.seconds(before->at)<.095)out.push_back({d,x.at,"Two slides are too close together."});
        if(x.len>kHeld)out.push_back({d,x.at,"A long note is longer than 6 bars."});
        if(isLong(x.kind)&&s.seconds(x.len)<.12)out.push_back({d,x.at,"A long note is too short."});
        if(x.len&&(!held||x.at+x.len>held->at+held->len))held=&x;
        before=&x;
    }
    if(const auto q=std::find_if(n.begin(),n.end(),[](auto& x){return x.kind!='a';});q!=n.end()&&s.seconds(q->at)>=first&&s.seconds(q->at)<kTitle-.05)out.push_back({d,q->at,"The title is still on the screen here. A bar more before the music helps, see Music.",false});
    // more than anybody can play
    std::vector<int> at;
    for(auto& x:n)if(x.kind!='a')at.push_back(x.at);
    for(size_t i=0,j=0;i<at.size();++i){
        while(s.seconds(at[i]-at[j])>1)++j;
        if(i-j+1>15){out.push_back({d,at[j],"More than 15 notes in a second."});while(i+1<at.size()&&s.seconds(at[i+1]-at[j])<2)++i;j=i;}
    }
    std::stable_sort(out.begin(),out.end(),[](auto& a,auto& b){return a.at<b.at;});
    return out;
}
}
