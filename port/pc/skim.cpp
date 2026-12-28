/**
 * @file
 * The page where the player skims through a song and sets the part that he wants to practice, see `practice.hpp`.
 *
 * It covers the lower part of the picture. Above it the song itself is shown at the place of the cursor, drawn by the game, so what comes
 * next can be seen. Nothing is loaded for that, and every frame can be another place.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/tune.h"
#include "jump.hpp"
#include "pages.hpp"
#include "practice.hpp"
#include "song.hpp"
#include "theme.hpp"
#include "words.hpp"
#include <algorithm>
#include <cmath>

namespace pc {
namespace {
constexpr float kLeft=40,          ///< Left end of the song's line.
    kWide=640,                     ///< Its length.
    kTop=846,                      ///< Upper edge of the page.
    kLine=930,                     ///< Upper edge of the line.
    kHigh=72,                      ///< Its height.
    kStep=52,                      ///< From one command to the next.
    kRows=1068;                    ///< Upper edge of the first command.
constexpr int kPieces=128,         ///< Columns of the line.
    kRush=16,                      ///< Frames that the stick is held until it skims without a stop. The menus repeat after the same time.
    kUsual=16;                     ///< Beats of a part when only one of its ends was set.
constexpr float kShortest=900;     ///< Milliseconds of the shortest part.
/** The page. */
class Skim:public Page {
    std::vector<float> beats=beatsOfSong(), ///< Where the cursor stops, in milliseconds. The end of the song is the last one.
        full=fullness(kPieces);    ///< Heights of the columns.
    const float end=timeOf(lastFrame()); ///< Length of the song.
    int at=0,                      ///< The chosen thing: 0 the line, then the commands.
        rushed=0,                  ///< Frames for which the stick has been held.
        shown=0;                   ///< The song's frame that is seen.
    size_t goal=0;                 ///< The beat to which the cursor goes.
    double place;                  ///< Where the cursor is, in frames of the song. It slides from beat to beat.
    bool listens=false;            ///< The song plays by itself.
    /** The beat next to a time. */
    size_t nearest(float ms)const{
        const auto after=std::lower_bound(beats.begin(),beats.end(),ms);
        if(after==beats.end())return beats.size()-1;
        return size_t(after-beats.begin())-(after!=beats.begin()&&ms-*(after-1)<*after-ms);
    }
    /** Lets the song play, or stops it. */
    void listen(bool on){
        if(listens==on)return;
        listens=on;
        if(on){
            if(Tune()->frame>=lastFrame()-30){showSongAt(1,true);goal=0;}
            playsItself(true);
            startMusic();
        }else{
            haltMusic();
            playsItself(false);
            shown=0;                                                   // it is drawn anew, without the chain that the game has made
            goal=nearest(timeOf(Tune()->frame));
        }
    }
    /** Sets where the part begins, or where it ends, to the cursor. The other end goes along when it would be in the way. */
    void mark(bool last){
        auto& p=practicePart();
        const size_t n=listens?nearest(timeOf(Tune()->frame)):goal;
        const float here=beats[n];
        if(last){
            if(here<kShortest){beep("SE_CANCEL");return;}
            p.to=here;
            if(p.to-p.from<kShortest)p.from=beats[n>size_t(kUsual)?n-size_t(kUsual):0];
        }else{
            if(end-here<kShortest){beep("SE_CANCEL");return;}
            p.from=here;
            if(p.to-p.from<kShortest)p.to=beats[std::min(n+size_t(kUsual),beats.size()-1)];
        }
        beep("SE_KETTEI");
    }
    /** Closes the page, and then something is done. */
    void go(void (*then)()){
        listen(false);
        closePanel(then);
    }
    /** Moves the cursor. Returns whether something else than the cursor looks different now. */
    bool skim(const Moves& m){
        if(m.up){beep("SE_MOVE");listen(!listens);return true;}
        if(m.down){at=1;beep("SE_MOVE");return true;}
        if(m.button){mark(m.second);return true;}
        bool looks=false;
        if((m.left||m.right)&&listens){listen(false);looks=true;}
        rushed=m.held?rushed+1:0;
        if(rushed>kRush){
            // From three times as fast as the song to the whole song in two seconds.
            const double most=double(lastFrame())/120,speed=std::min(most,3*std::pow(1.045,rushed-kRush));
            place=std::clamp(place+m.held*speed,1.,double(lastFrame()));
            const size_t beat=nearest(timeOf(int(place)));
            goal=m.held>0&&beats[beat]<timeOf(int(place))&&beat+1<beats.size()?beat+1:m.held<0&&beats[beat]>timeOf(int(place))&&beat?beat-1:beat;
        }else if(m.left||m.right){
            if(m.right&&goal+1<beats.size())++goal;
            if(m.left&&goal)--goal;
            beep("SE_MOVE");
        }
        return looks;
    }
    /** Goes through the commands. */
    bool command(const Moves& m){
        if(m.up||m.down){at=(at+(m.up?4:1))%5;beep("SE_MOVE");return true;}
        if(at==2&&(m.left||m.right||m.button)){changeLead(m.left?-1:1);beep("SE_MOVE");return true;}
        if(!m.button)return false;
        beep("SE_KETTEI");
        go(at==1?beginRounds:at==3?playForReal:leaveSong);
        return false;
    }
public:
    /** Begins at the present place of the song. */
    Skim():place(Tune()->frame){
        if(end-beats.back()<200&&beats.size()>1)beats.back()=end;else beats.push_back(end);
        goal=nearest(timeOf(Tune()->frame));
        if(Tune()->frame<30)goal=nearest(practicePart().from);         // chosen in the song list: the kept part
    }
    bool overSong()const override{return true;}
    bool update(const Moves& m)override{
        if(m.back){beep("SE_KETTEI");go(beginRounds);return false;}
        const bool looks=at?command(m):skim(m);
        if(listens){
            if(Tune()->frame>=lastFrame()-1){listen(false);return true;}
            stepSong();
            place=Tune()->frame;
            return looks;
        }
        if(rushed<=kRush){
            const double to=std::clamp(frameOf(beats[goal]),1,lastFrame());
            place+=(to-place)*.35;
            if(std::abs(to-place)<.6)place=to;
        }
        if(const int f=std::clamp(int(std::lround(place)),1,lastFrame());f!=shown){showSongAt(f,false);shown=f;}
        return looks;
    }
    void draw(Sheet& s)override{
        s.box(-2,kTop,724,440,0xb8190a46);
        theme::heading(s,-2,kTop,724,42,L"PRACTICE");
        const auto& p=practicePart();
        const float x1=kLeft+kWide*p.from/end,x2=kLeft+kWide*p.to/end;
        s.box(kLeft-8,kLine,kWide+16,kHigh,0xd0120a28,0,at?0x99e3dcff:0xffffa3dc);
        s.box(x1,kLine+1,x2-x1,kHigh-2,0x58ff2199);
        const float each=kWide/kPieces;
        for(int n=0;n<kPieces;++n)if(const float h=(kHigh-10)*full[size_t(n)];h>0){
            const float middle=(float(n)+.5f)/kPieces*end;
            s.box(kLeft+each*float(n)+.5f,kLine+kHigh-3-h,each-1,h,middle>=p.from&&middle<p.to?0xffff78c8:0xa07896eb);
        }
        // The little flags stand outside of the part, or as far outside as there is room.
        const float right=std::max(x1,kLeft+92),left=std::min(std::max(x2,right+4),kLeft+kWide-84);
        for(const bool last:{false,true}){
            const float x=last?x2:x1,from=last?left:right-100;
            s.box(x-1.5f,kLine-6,3,kHigh+8,theme::pink);
            s.box(from,kLine-28,last?92.f:100.f,23,theme::pink,3);
            s.write((last?L"END  ":L"START  ")+clockText(last?p.to:p.from),from+(last?46.f:50.f),kLine-26,15,PAINT_WHITE,SIDE_MIDDLE,true);
        }
        if(at)theme::hints(s,{{theme::Hint::STICK,L"",L"Choose"},{theme::Hint::BUTTON,L"",L"Confirm"},{theme::Hint::KEY,L"Esc",L"Practice"}},360,1029);
        else theme::hints(s,{{theme::Hint::BUTTON,L"",L"Left: start"},{theme::Hint::SIDEWAYS,L"",L"Skim"},{theme::Hint::BUTTON,L"",L"Right: end"},
                             {theme::Hint::STICK,L"",listens?L"Up: stop":L"Up: listen"}},360,1029);
        const std::wstring names[]={L"Practice this part",L"Lead-in",L"Play the whole song",L"Back to the song list"},
            symbols[]={L"Continue",L"Timing",L"Restart",L"Back to the song list"};
        for(int n=0;n<4;++n){
            const auto beatsText=std::to_wstring(leadBeats())+L" beats";
            theme::button(s,54,kRows+kStep*float(n),612,names[n],n==1?at==2?L"‹ "+beatsText+L" ›":beatsText:n==0?clockText(p.to-p.from+500)+L" long":L"",at==n+1,true,symbols[n]);
        }
    }
    void drawLive()override{
        const float now=timeOf(Tune()->frame),x=kLeft+kWide*std::clamp(now/end,0.f,1.f);
        showBar(x-1.5f,kLine-6,3,kHigh+10,PAINT_WHITE);
        showBar(x-5,kLine+kHigh+4,10,3,PAINT_WHITE);
        showNumber(clockText(now),24,kTop+21,24,PAINT_WHITE);
        showNumber(clockText(end),100,kTop+21,18,PAINT_FAINT);
        if(listens)showWord(L"PLAYING",176,kTop+21,16,theme::pink,SIDE_LEFT,.6f+.4f*Tune()->beatRest);
    }
};
}
void openSkim(){openPage(std::make_unique<Skim>());}
}
