/**
 * @file
 * Measures and sets the delays of screen and loudspeakers, see `timing.hpp`.
 */
#include "theme.hpp"
#include "../flow/flow.hpp"
#include "../../decomp/src/sound.h"
#include "../../decomp/src/game.h"
#include "../../decomp/src/input.h"
#include "../../decomp/src/view.h"
#include "hold.hpp"
#include "pages.hpp"
#include "store.hpp"
#include "timing.hpp"
#undef timeGetTime
#undef GetTickCount

namespace pc {
namespace {
constexpr double kBeat=600;        ///< Milliseconds from one beat to the next.
constexpr int kSkip=4,             ///< Beats at the beginning that do not count.
    kCount=16;                     ///< Presses that count.
constexpr double kPi=3.14159265358979;
/** A click that repeats with the beat, in a buffer of its own. */
class Clicks {
    IDirectSoundBuffer* buffer=nullptr; ///< Four beats, played again and again. NULL without a sound device.
public:
    /** Makes and starts it. */
    Clicks(){
        auto* device=SoundDevice();
        if(!device->Ready())return;
        WAVEFORMATEX f{WAVE_FORMAT_PCM,2,44100,176400,4,16,0};
        DSBUFFERDESC d{sizeof d,DSBCAPS_GETCURRENTPOSITION2|DSBCAPS_CTRLVOLUME,DWORD(f.nAvgBytesPerSec*kBeat*4/1000),0,&f,{}};
        if(FAILED(device->device->CreateSoundBuffer(&d,&buffer,nullptr))){buffer=nullptr;return;}
        void *one=nullptr,*two=nullptr;
        DWORD size=0,rest=0;
        if(FAILED(buffer->Lock(0,d.dwBufferBytes,&one,&size,&two,&rest,0))){buffer->Release();buffer=nullptr;return;}
        auto* out=static_cast<short*>(one);
        for(DWORD i=0;i<size/4;++i){
            const double t=std::fmod(i/44.1,kBeat);                    // milliseconds after the beat
            const double pitch=int(i/44.1/kBeat)%4?1000:1500,loud=t<40?std::exp(-t/8)*.5:0;
            out[2*i]=out[2*i+1]=short(32767*loud*std::sin(2*kPi*pitch*t/1000));
        }
        buffer->Unlock(one,size,two,rest);
        buffer->Play(0,0,DSBPLAY_LOOPING);
    }
    /** Stops it. */
    ~Clicks(){if(buffer){buffer->Stop();buffer->Release();}}
    Clicks(const Clicks&)=delete;
    Clicks& operator=(const Clicks&)=delete;
    /** Whether it can be heard. */
    bool works()const{return buffer!=nullptr;}
    /** What is played now, in milliseconds after a beat. The same clock that the game uses for a song's music. */
    double place()const{DWORD at=0;return buffer&&SUCCEEDED(buffer->GetCurrentPosition(&at,nullptr))?std::fmod(at/176.4,kBeat):0;}
};
/** Milliseconds of a precise clock. In tests the frames make it. */
double exactly(){
    static const bool counted=wcsstr(GetCommandLineW(),L"--fast")!=nullptr;
    static double frames=0;
    if(counted)return frames+=1000./60/2;                              // asked twice a frame, see Measure::update()
    LARGE_INTEGER f,t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return double(t.QuadPart)*1000/double(f.QuadPart);
}
/** The page that measures: first by ear, then by eye. */
class Measure:public Page {
    enum Part {Hear,See,Done} part=Hear; ///< What is measured now.
    std::unique_ptr<Clicks> clicks;///< The beat for the ear.
    std::vector<double> presses;   ///< Presses of this part, see judgeDelay().
    int skipped=0;                 ///< Presses that did not count.
    Verdict ear{},eye{};           ///< The answers.
    double shown=0,                ///< When the last picture was finished, in milliseconds.
        began=0;                   ///< When the first beat of the second part was.
    /** Begins a part. */
    void begin(Part next){
        part=next;
        presses.clear();
        skipped=0;
        clicks.reset();
        if(part==Hear)clicks=std::make_unique<Clicks>();
        if(part==See)began=exactly()+kBeat;
    }
    /** Where the marker of the second part is between two beats, 0 to 1. */
    double phase(double now)const{const double p=std::fmod((now-began)/kBeat,1.);return p<0?p+1:p;}
public:
    /** Begins with the ear. */
    Measure(){stopSound();begin(Hear);if(!clicks->works()){ear={true,0,0};begin(See);}}
    /** The song list may play again. */
    ~Measure()override{clicks.reset();if(!flow::hasTask("CGameMainTask"))runSound();}
    /** Takes a press, half a frame after it was made on average. */
    bool update(const Moves& m)override{
        const double now=exactly()-1000./60/2;
        if(m.back){beep("SE_CANCEL");closePage();return true;}
        if(part==Done){
            const bool good=ear.clear&&eye.clear;
            if(m.button&&good){beep("SE_KETTEI");setDelays({ear.delay,eye.delay});closePage();return true;}
            if(m.button||m.left||m.right){beep("SE_MOVE");begin(clicks||SoundDevice()->Ready()?Hear:See);return true;}
            return false;
        }
        if(!m.button)return false;
        double behind=part==Hear?clicks->place()-1000./60/2:phase(now)*kBeat;
        if(behind>kBeat*.7)behind-=kBeat;                              // before the beat
        if(skipped<kSkip){++skipped;return true;}
        presses.push_back(behind);
        if(presses.size()<size_t(kCount))return true;
        if(part==Hear){ear=judgeDelay(presses);begin(See);}
        else{eye=judgeDelay(presses);begin(Done);}
        return true;
    }
    void draw(Sheet& s)override{
        theme::page(s,L"Timing calibration");
        theme::strip(s,300,738);
        theme::icon(s,L"Timing",360,218,78);
        if(part==Done){
            const bool good=ear.clear&&eye.clear;
            s.write(good?L"This is what I measured.":L"Your presses were far apart. Better try again.",360,370,26,good?PAINT_WHITE:PAINT_YELLOW,SIDE_MIDDLE);
            const std::pair<const wchar_t*,Verdict> lines[]={{L"Sound",ear},{L"Picture",eye}};
            float y=470;
            for(auto& [name,v]:lines){
                s.write(name,130,y,30,PAINT_SOFT);
                s.write(std::to_wstring(v.delay)+L" ms",430,y,30,PAINT_YELLOW,SIDE_RIGHT,true);
                s.write(L"± "+std::to_wstring(v.spread),590,y,24,PAINT_SOFT,SIDE_RIGHT);
                y+=60;
            }
            s.write(good?L"Button: use it from the next song on\nLeft or right: measure again\nEsc or Start: change nothing":
                         L"Button: measure again\nEsc or Start: change nothing",360,700,24,PAINT_WHITE,SIDE_MIDDLE);
            return;
        }
        s.write(part==Hear?L"1 of 2: listen":L"2 of 2: look",360,350,30,PAINT_WHITE,SIDE_MIDDLE,true);
        s.write(part==Hear?L"Press a button exactly with the clicks.\nDo not look at anything, only listen.":
                           L"Press a button exactly when the bar\nreaches the pink line in the middle.",360,400,24,PAINT_SOFT,SIDE_MIDDLE);
        const int many=skipped<kSkip?0:int(presses.size());
        for(int i=0;i<kCount;++i)s.box(128.f+float(i)*29.5f,900,22,22,i<many?PAINT_PINK:PAINT_FIELD,0,PAINT_FAINT);
        s.write(skipped<kSkip?L"Get into the beat. The first four do not count.":L"Keep going.",360,945,22,PAINT_SOFT,SIDE_MIDDLE);
        if(part==See){s.box(110,560,500,200,PAINT_FIELD,0,PAINT_SOFT);s.box(354,540,12,240,PAINT_PINK);}
    }
    /** The marker crosses the line on every beat, at an even speed like the avatar on its track. */
    void drawLive()override{
        if(part!=See)return;
        double p=phase(exactly());
        if(p>.5)p-=1;                                                  // -0.5 to 0.5, 0 on the beat
        showBar(float(360+p*480-5),570,10,180,PAINT_WHITE);
    }
};
}
Delays delays(){return {std::clamp(setting("delay.sound",0),0,kMostDelay),std::clamp(setting("delay.picture",0),0,kMostDelay)};}
void setDelays(Delays d){
    set("delay.sound",std::clamp(d.sound,0,kMostDelay));
    set("delay.picture",std::clamp(d.picture,0,kMostDelay));
    applyDelays();
    flow::note("Delays: sound %d ms, picture %d ms",delays().sound,delays().picture);
}
void applyDelays(){
    static const int music=Config()->musicDelay,input=Config()->inputDelay; // the arcade's
    const auto d=delays();
    // Somebody who sees the notes late also presses late, so the judge's clock goes back as far. The music has to arrive
    // together with the picture: a late sound begins earlier, for a late picture it waits.
    Config()->inputDelay=input-d.picture;
    Config()->musicDelay=music-d.sound+d.picture;
    flow::note("Timing: judge %d ms, music %d ms",Config()->inputDelay,Config()->musicDelay);
}
Verdict judgeDelay(std::vector<double> presses){
    if(presses.size()<8)return {false,0,999};
    const auto middle=[](std::vector<double>& v){std::sort(v.begin(),v.end());const auto n=v.size();return (v[(n-1)/2]+v[n/2])/2;};
    const double delay=middle(presses);
    for(auto& p:presses)p=std::abs(p-delay);
    const double spread=middle(presses);
    return {spread<=30&&delay>=-40&&delay<=kMostDelay,std::clamp(int(std::lround(delay)),0,kMostDelay),int(std::lround(spread))};
}
void openTiming(){
    openPage(std::make_unique<Menu>(L"Timing",[]{
        const auto d=delays();
        const auto ms=[](int n){return std::to_wstring(n)+L" ms";};
        return std::vector<Row>{
            {L"Measure…",L"",L"Follow a beat by ear, then by eye. Half a minute.",[]{openPage(std::make_unique<Measure>());},{}},
            {L"Sound delay",ms(d.sound),L"Higher: the music starts earlier.",{},[d](int to){setDelays({d.sound+to*5,d.picture});}},
            {L"Picture delay",ms(d.picture),L"Higher: later presses are right, and the music waits for the picture.",{},[d](int to){setDelays({d.sound,d.picture+to*5});}},
            {L"Like the arcade",L"",L"Sets both to 0. The game then runs exactly like the cabinet.",[]{setDelays({0,0});},{}},
            {L"Back",L"",L"Changes count from the next song on.",[]{closePage();},{}}};
    }));
}
}
