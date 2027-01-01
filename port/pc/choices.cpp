/**
 * @file
 * The options, see `choices.hpp`. Everything is kept in `pc.ini`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/voice.h"
#include "wayback.hpp"
#include "courses.hpp"
#include "display.hpp"
#include "discord.hpp"
#include "finder.hpp"
#include "flip.hpp"
#include "free_play.hpp"
#include "keys.hpp"
#include "missions.hpp"
#include "choices.hpp"
#include "lobby.hpp"
#include "pages.hpp"
#include "practice.hpp"
#include "records.hpp"
#include "sides.hpp"
#include "speakers.hpp"
#include "store.hpp"
#include "hd.hpp"
#include "link.hpp"
#include "room.hpp"
#include "timing.hpp"
#include "wide.hpp"
#include <filesystem>
#include <shellapi.h>
#include <utility>

namespace pc {
namespace {
bool asked=false,                  ///< See askOptions().
    stays=false;                   ///< See neverQuit().
/** Whether the window covers the screen. */
bool full(){return !(GetWindowLongW(flow::window,GWL_STYLE)&WS_CAPTION);}
/** A line that is on or off. */
Row choice(const wchar_t* name,const wchar_t* help,const char* key,int usual){
    const auto turn=[key,usual]{set(key,!setting(key,usual));};
    return {name,setting(key,usual)?L"On":L"Off",help,turn,[turn](int){turn();}};
}
/** A line for a volume in percent. */
Row volume(const wchar_t* name,const wchar_t* help,const char* key){
    return {name,std::to_wstring(setting(key,100))+L"%",help,{},[key](int to){
        set(key,std::clamp(setting(key,100)+to*10,0,100));
        applyVolumes();
    }};
}
/** Opens just the controller page, without editing the running game settings. */
void setUpControls(){
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr,path,MAX_PATH);
    const auto tool=std::filesystem::path(path).replace_filename("Play.exe");
    if(!stays)ShellExecuteW(nullptr,L"open",tool.c_str(),L"--controls",tool.parent_path().c_str(),SW_SHOWNORMAL);
}
/** Opens the page about the picture. */
void openPicture(){
    openPage(std::make_unique<Menu>(L"Picture",[]{
        const auto turn=[]{SendMessageW(flow::window,WM_KEYDOWN,VK_F11,0);set("window.full",full());};
        const auto motion=[]{set("picture.smooth",!smoothMotion());tryAgain();};
        const auto wide=[]{setWide(!wideOn());};
        const auto newer=[]{set("picture.modern",!flipWanted());};
        const auto sync=[]{set("picture.waits",!setting("picture.waits",0));};
        static const wchar_t* const names[]={L"Arcade",L"Sharp",L"Sharper"};
        const int scale=pictureScale(),rate=monitorRate();
        return std::vector<Row>{
            {L"Sharpness",names[scale-1],scale==1?L"720 x 1280 pixels, as in the arcade.":scale==2?L"Drawn at 1440 x 2560 pixels.":
                L"Drawn at 2160 x 3840 pixels. Needs a good graphics card.",{},[scale](int to){set("picture.scale",(scale+to+2)%3+1);tryAgain();}},
            {L"Smooth motion",smoothMotion()?L"On":L"Off",rate?L"In songs, all "+std::to_wstring(rate)+L" pictures a second of your monitor.":L"In songs, all pictures of your monitor.",
                motion,[motion](int){motion();}},
            {L"Wide picture",wideOn()?wideNow()?L"On":L"No room":L"Off",L"Songs and menus fill a wide window or full screen.",wide,[wide](int){wide();}},
            {L"Beside the picture",sidesOn()?L"Song and records":L"Black",wideOn()?L"Only counts while Wide picture is off.":L"Fills the sides in full screen or a wide window.",[]{showSides(!sidesOn());},[](int){showSides(!sidesOn());}},
            {L"Full screen",full()?L"On":L"Off",L"The same as F11. The game remembers it.",turn,[turn](int){turn();}},
            {L"Faster display",flipWanted()?flipRuns()?L"On":L"Next start":L"Off",L"Less delay. Counts from the next start of the game.",newer,[newer](int){newer();}},
            {L"Variable refresh",setting("picture.waits",0)?flipWaits()?L"On":L"Not now":L"Off",L"For G-Sync and FreeSync, with Faster display on, Smooth motion off.",sync,[sync](int){sync();}},
            {L"Back",L"",L"The game itself always runs at 60 frames a second.",[]{closePage();},{}}};
    }));
}
/** Opens the page about HD pictures. */
void openArtwork(){
    openPage(std::make_unique<Menu>(L"HD artwork",[]{
        static const wchar_t* const modes[]={L"Original",L"Enhanced",L"Custom"};
        static const std::pair<HdCategory,const wchar_t*> kinds[]={{HD_JACKETS,L"Song jackets"},{HD_TYPOGRAPHY,L"Song lettering"},{HD_NAVIGATORS,L"Navigators"},
            {HD_AVATARS,L"Avatar icons"},{HD_MENUS,L"Menu graphics"},{HD_TITLES,L"Player titles"}};
        static const wchar_t* const helps[]={L"The pictures of the songs in the menus.",L"Titles and artists in the song list, difficulty and result.",
            L"The figure in the menus, with all of her faces.",L"Your avatar where you choose it and in the menus.",
            L"Buttons, tabs, grades, small jackets and icons of the menus.",
            L"The badges with a title where you choose them and in the menus."};
        const auto mode=hdMode();
        bool any=false;
        for(auto& [kind,name]:kinds)any=any||hdInstalled(kind);
        const auto turn=[mode](int to){setHdMode(HdMode((int(mode)+to+3)%3));};
        std::vector<Row> rows{{L"Artwork",modes[mode],!any?L"No pack is installed. It belongs in the folder HD beside Play.exe.":mode==HD_ORIGINAL?L"The game's own pictures.":
            mode==HD_ENHANCED?L"All pictures of your pack, in the menus only.":L"Those that you switch on here, in the menus only.",{},turn}};
        for(size_t i=0;i<std::size(kinds);++i){
            const auto [kind,name]=kinds[i];
            const int there=hdInstalled(kind);
            const auto change=[kind,mode]{                             // from another mode, what is used now stays as it is
                if(mode!=HD_CUSTOM)for(int k=0;k<HD_CATEGORIES;++k)chooseHd(HdCategory(k),mode==HD_ENHANCED);
                setHdMode(HD_CUSTOM);
                chooseHd(kind,!hdChosen(kind));
            };
            const std::function<void()> press=there?std::function<void()>(change):std::function<void()>();
            rows.push_back({name,!there?L"Not installed":hdUses(kind)?L"On":L"Off",there?helps[i]:L"Your HD folder does not have it.",press,
                there?std::function<void(int)>([change](int){change();}):std::function<void(int)>()});
        }
        static constexpr int budgets[]={0,128,256,512};
        const int at=int(std::find(std::begin(budgets),std::end(budgets),hdBudget())-std::begin(budgets))%4;
        rows.push_back({L"Texture memory",hdBudget()?std::to_wstring(hdBudget())+L" MB":L"Automatic",L"The most that HD pictures take. More makes them come sooner again.",{},
            [at](int to){setHdBudget(budgets[(at+to+4)%4]);}});
        rows.push_back({L"Reload the pack",L"",L"Reads the folder HD again, after you have changed it.",rescanHd,{}});
        rows.push_back({L"Back",L"",L"Songs always look like in the arcade.",[]{closePage();},{}});
        return rows;
    }));
}
/** Asks before the game takes the loudspeakers for itself. */
void warnAlone(){
    openPage(std::make_unique<Menu>(L"Mute other programs?",[]{
        return std::vector<Row>{
            {L"Keep sharing",L"",L"Warning: exclusive mutes Discord, music and all other programs.",[]{closePage();},{}},
            {L"Use exclusive",L"",L"Only the game is heard, until you switch to another window.",[]{setSoundWay(WAY_ALONE);closePage();},{}}};
    }));
}
/** Opens the page about the way to the loudspeakers. */
void openSpeakers(){
    openPage(std::make_unique<Menu>(L"Sound output",[]{
        const auto way=soundWay();
        const auto in=[way](SoundWay w){return way==w?L"In use":L"";};
        const bool no=aloneRefused();
        return std::vector<Row>{
            {L"Standard",in(WAY_ARCADE),L"As before, with the longest delay.",[]{setSoundWay(WAY_ARCADE);},{}},
            {L"Modern",in(WAY_SHARED),L"Less delay. You still hear other programs.",[]{setSoundWay(WAY_SHARED);},{}},
            {L"Exclusive",no?L"Refused":in(WAY_ALONE),no?L"Your speakers do not allow it. Modern is used instead.":
                L"Least delay, but mutes Discord, music and all other programs.",[way]{if(way!=WAY_ALONE)warnAlone();},{}},
            {L"Timing…",L"",L"Measure again after a change: the sound comes earlier or later.",openTiming,{}},
            {L"Back",L"",L"",[]{closePage();},{}}};
    }));
}
}
void openOptions(){
    openPage(std::make_unique<Menu>(L"Options",[]{
        const auto d=delays();
        return std::vector<Row>{
            {L"Timing",d.sound||d.picture?L"Adjusted":L"Arcade",L"For the delay of your screen and speakers.",openTiming,{}},
            volume(L"Music",L"Songs and the music of the menus.","volume.music"),
            volume(L"Effects and voices",L"Taps, menu sounds and the navigator.","volume.effects"),
            {L"Picture…",pictureScale()>1||smoothMotion()?L"Improved":L"Arcade",L"Sharpness, smooth motion, full screen.",openPicture,{}},
            {L"HD artwork…",hdOn()?L"On":hdMode()==HD_ORIGINAL?L"Original":L"No pack",L"Better jackets, lettering, figures and menu graphics, from a pack.",openArtwork,{}},
            {L"Sound output…",soundWay()==WAY_ARCADE?L"Standard":soundWay()==WAY_SHARED?L"Modern":L"Exclusive",L"Less delay between your press and its sound.",openSpeakers,{}},
            choice(L"Quick start",L"Starts with your card in the song list of Free Play.","start.quick",0),
            choice(L"Go to the last song",L"The song list opens where you left it.","list.open",1),
            choice(L"Countdowns",L"The arcade's time limits in the menus. Free Play never has them.","menu.limits",0),
            choice(L"Pause when I leave",L"Pauses a song when you switch to another window.","song.away",0),
            choice(L"Link Play",L"Play with friends. Off: the card is for the options again.","link.menu",1),
            {L"Discord status",setting("discord.status",0)?L"On":L"Off",[]{
                switch(discordState()){
                case DISCORD_NO_NUMBER:return L"This build has no number for Discord yet.";
                case DISCORD_AWAY:return L"Discord does not run on this computer now.";
                case DISCORD_REFUSED:return L"Discord refuses it. The log says why.";
                case DISCORD_ON:return L"Friends see your song and its time there.";
                default:return L"Shows friends on Discord which song you play.";
                }
            }(),[]{set("discord.status",!setting("discord.status",0));},[](int){set("discord.status",!setting("discord.status",0));}},
            choice(L"Discord covers",setting("discord.status",0)?L"Shows the song's cover. Title and artist go to MusicBrainz.":L"Needs Discord status. Title and artist go to MusicBrainz.","discord.covers",0),
            choice(L"Mission messages",L"Tells you after a song when a mission is done.","missions.notices",1),
            {L"Controllers…",L"",L"Opens launcher controls. Changes apply at the next start.",setUpControls,{}},
            {L"Back",L"",L"",[]{closePage();},{}}};
    }));
}
void askOptions(){asked=true;}
bool optionsAsked(){return std::exchange(asked,false);}
void openGameMenu(){
    openPage(std::make_unique<Menu>(L"Menu",[]{
        std::vector<Row> rows{{L"Continue",L"",L"",[]{closePanel();},{}}};
        if(canStopCourse())rows.push_back({L"Stop the course",L"",L"Back to the song list. Songs you have finished are saved.",[]{closePanel(stopCourse);},{}});
        if(canFind())rows.push_back({L"Find a song…",L"",L"Search all songs, or show what you have not cleared yet. Also F3.",openFinder,{}});
        if(hasLockedSongs())rows.push_back({L"Locked songs…",keysText(),L"Your keys open them. Every three finished songs give a key.",openLockedSongs,{}});
        if(hasRecords())rows.push_back({L"Records…",L"",L"Your scores and progress on every chart. Also F2.",openRecords,{}});
        if(hasMissions())rows.push_back({L"Missions…",L"",L"Three for today, and long ones. They earn trophies. Also F4.",openMissions,{}});
        if(hasCourses())rows.push_back({L"Courses…",L"",L"Several songs in a row with one total. Also F6.",openCourses,{}});
        if(canLeaveMatch())rows.push_back({L"Leave the match",L"",L"Back to the song list. The others go on without you.",[]{closePanel(leaveMatch);},{}});
        if(linkShown()&&!flow::hasTask("CGameMainTask")&&!matchOn())rows.push_back({L"Link Play…",inRoom()?L"In a room":linkOn()?L"On":L"",L"Play the same song together with friends.",openLink,{}});
        if(canChoosePractice())rows.push_back({L"Practice…",L"",L"A part of a song again and again. Nothing of it counts.",choosePractice,{}});
        rows.push_back({L"Options…",L"",L"Timing, volume, full screen, quick start. Also F1.",openOptions,{}});
        rows.push_back({L"Quit the game",L"",L"Finished songs are saved.",[]{closePanel([]{if(!stays)DestroyWindow(flow::window);});},{}});
        return rows;
    }));
}
void applyVolumes(){
    static const int music=Rule()->unknown30[1],effects=Rule()->unknown30[2]; // the machine's, in percent
    Rule()->unknown30[1]=music*setting("volume.music",100)/100;
    Rule()->unknown30[2]=effects*setting("volume.effects",100)/100;
    GuideVoice()->SetVolume(SOUND_MUSIC,float(Rule()->unknown30[1])/100);
    for(int kind:{SOUND_SYSTEM,SOUND_EFFECT,SOUND_VOICE})GuideVoice()->SetVolume(kind,float(Rule()->unknown30[2])/100);
}
bool beginsFull(){return setting("window.full",0)!=0;}
bool opensLastFolder(){return setting("list.open",1)!=0||cameBack();}
bool noTimeLimits(){return freePlay()||!setting("menu.limits",0);}
bool pausesAway(){return setting("song.away",0)!=0;}
void neverQuit(){stays=true;}
}
