/**
 * @file
 * The arcade EXE: its start, its main loop and its command line.
 *
 * It does what `0063C360`, `0063CD60`, `0063C860` and `00638EC0` do in the original, without the checks of the
 * cabinet's hardware. `docs/guide/game.md` shows what the game does from there on.
 */
#include "flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/gametotal.h"
#include "../../decomp/src/common2d.h"
#include "../../decomp/src/common3d.h"
#include "../../decomp/src/demoloop.h"
#include "../../decomp/src/input.h"
#include "../../decomp/src/model.h"
#include "../../decomp/src/params.h"
#include "../../decomp/src/resource.h"
#include "../../decomp/src/voice.h"
#include <shellapi.h>
#include <share.h>
#include <cstdarg>
#include <cfloat>
#include <ctime>
#include <filesystem>
#include <string>
#include <utility>
#ifdef PC_EDITION
#include "../one_game.hpp"
#include "../pc/ownsongs.hpp"
#include "../pc/copy.hpp"
#include "../pc/live.hpp"
#include "../pc/courses.hpp"
#include "../pc/covers.hpp"
#include "../pc/discord.hpp"
#include "../pc/display.hpp"
#include "../pc/finder.hpp"
#include "../pc/flip.hpp"
#include "../pc/hd.hpp"
#include "../pc/hold.hpp"
#include "../pc/link.hpp"
#include "../pc/choices.hpp"
#include "../pc/pace.hpp"
#include "../pc/wayback.hpp"
#include "../pc/missions.hpp"
#include "../pc/recorder.hpp"
#include "../pc/records.hpp"
#include "../pc/pages.hpp"
#include "../pc/practice.hpp"
#include "../pc/preview.hpp"
#include "../pc/shortcuts.hpp"
#include "../pc/sides.hpp"
#include "../pc/speakers.hpp"
#include "../pc/quick.hpp"
#include "../pc/room.hpp"
#include "../pc/song.hpp"
#include "../pc/store.hpp"
#include "../pc/wide.hpp"
#include "../pc/timing.hpp"
#include "../../decomp/src/view.h"
#endif

namespace fs=std::filesystem;
void CreateTalker();
/**
 * Starts the game's own random numbers. In `objects.cpp` of the game.
 * @param seed  Any number.
 */
void SeedRandom(unsigned seed);
void ListGuides();
class CNesysCommTask;
namespace flow {
/** Loads the picture of the navigator's speech bubble. In `navigator.cpp`. True once it is there. */
bool balloonLoaded();
/** Waits until all movies that were asked for are loaded. For `--fast`. In `movies.cpp`. */
void finishMovies();
/** Writes the state of the song to the log, for `GC471_TRACE`. In `tunelog.cpp`. */
void traceTune();
/**
 * What the test player `--auto` presses in this frame. In `autoplay.cpp`.
 * @param guest  True plays without a card.
 * @return The buttons, as for pressForTest().
 */
unsigned autoplay(bool guest);
#ifdef PC_EDITION
extern int replayLate;             ///< Frames by which the recorded player is late, see `replay.cpp`.
extern int freeSongs,              ///< Songs that the test player plays in Free Play, see `autoplay.cpp`.
    freeWait;                      ///< Frames that he then waits in the song list before he stops.
#endif
/** What the test player `--wild` presses in this frame, as for pressForTest(). In `autoplay.cpp`. */
unsigned wander();
/**
 * Starts the random numbers of wander().
 * @param seed  Any number. The same one gives the same presses.
 */
void startWandering(unsigned seed);
/**
 * The test `--tour`: plays the beginning of one chart after the other. Once a frame. In `autoplay.cpp`.
 * @param part    Which part of the charts, from 0.
 * @param parts   Into how many parts the charts are divided.
 * @param frames  How many frames of each chart are played.
 * @return False when all are done.
 */
bool tour(int part,int parts,int frames);
/**
 * Loads the plays for the test `--replay`. In `replay.cpp`.
 * @param list  Text file with the path of a recorded play in each line.
 * @param to    Folder for the results.
 */
void openReplay(const char* list,const char* to);
/** Whether the test `--replay` runs. */
bool replaying();
/** What the recorded player holds in the frame that is judged next, as for pressForTest(). ~0 while no song runs. */
unsigned replayInput();
/** Records this frame of the test `--replay`, after the tasks. False at the end, or when a play goes wrong. */
bool replay();
extern CNesysCommTask* session;    ///< The task that keeps the player's records. Made by step(), defined in
                                   ///< `views.cpp`.
}
namespace {
#ifdef PC_EDITION
int testClock=0;                   ///< Frames since the game has started, those of panels included. For `--press`.
#endif
FILE* logFile=nullptr;             ///< The log `arcade.log`, or NULL.
/** Buttons that the command line wants pressed, from `--press` or `--repeat`. */
struct Press {
    int from,                      ///< First frame, counted from when the game has started. With #screen, counted from
                                   ///< where that opens. When it does, this becomes a count from the start too.
        to;                        ///< Last frame, counted in the same way.
    unsigned bits;                 ///< The buttons, as for flow::pressForTest().
    int period;                    ///< 0 holds the buttons all the time, else they are pressed for 3 frames every so
                                   ///< many.
    std::string screen;            ///< Name of a task, such as `CTitleTask`. Empty to count from the start.
    bool until=false;              ///< Press until #screen opens for the first time, instead of from then on.
    int opened=-1;                 ///< Frame in which #screen was first there, -1 before that.
};
/** What the command line says, see arguments(). There is one. */
struct Arguments {
    bool headless=false,           ///< Runs without a display.
        full=false,                ///< Begins in full screen.
        fast=false;                ///< Does not wait between frames. Each still counts as a sixtieth of a second.
    int frames=0;                  ///< Ends after so many frames, counted from the start of the program. 0 for never.
    bool automatic=false,          ///< A test player from `autoplay.cpp` is at the controls.
        guest=false,               ///< He plays without a card.
        wild=false;                ///< He presses anything.
    int tour[3]{};                 ///< Part, parts and frames of flow::tour(). Parts is 0 without that test.
    std::vector<Press> presses;    ///< Buttons to press at given times.
    int shotEvery=0;               ///< Saves a picture every so many frames. 0 for none.
    fs::path shots;                ///< Folder for these pictures.
#ifdef PC_EDITION
    int crash=0;                   ///< Frame in which the program crashes, to test the reports. 0 for never.
    int holds=0,                   ///< Pauses a song every so many frames, to test that it does not notice. 0 for never.
        leave=0,                   ///< Leaves the first song in this frame of it. 0 for never.
        restart=0;                 ///< Begins every song again once, in this frame of it. 0 for never.
    std::vector<std::string> sets; ///< Settings of the PC edition, `name=value`.
    bool pace=false;               ///< Only tests when pictures would be shown.
    bool quick=false;              ///< Quick start, whatever the settings say.
#endif
    fs::path profile;              ///< Folder for the card and the log. `test-profile` beside the EXE if not given.
} args;                            ///< The command line.
const bool traced=getenv("GC471_TRACE")!=nullptr; ///< Whether the log also tells how each song goes.
unsigned background=0xff000000;    ///< Color behind everything (ARGB). Black at first, then `BGColor` of `system.cfg`.
int boot=0,                        ///< How far step() is with starting. 7 when the game runs.
    frame=0;                       ///< Frames since the start of the program.
/** Why the game has to end, for the player. Empty while all is well. See flow::fail(). */
std::string failure;
CCommon2DTask* flat=nullptr;       ///< Header, footer and timer of the menus. NULL before step() makes it.
CCommon3DTask* scene=nullptr;      ///< The tunnel behind the menus. NULL before step() makes it.

/**
 * Reads the command line into #args.
 *
 * | Option | Meaning |
 * |---|---|
 * | `--headless` | Without a display, for tests |
 * | `--fullscreen` | Begin in full screen |
 * | `--fast` | Do not wait between frames |
 * | `--frames N` | End after so many frames |
 * | `--profile FOLDER` | Where card and log are |
 * | `--shots N FOLDER` | Save a picture every N frames |
 * | `--auto`, `--auto-guest` | A test player with or without a card |
 * | `--free SONGS` | PC edition: the same player, but he plays so many songs in Free Play and then stops |
 * | `--list LETTERS` | PC edition: what the test player does in the song list before anything else, see
 * pc::setListOrders() |
 * | `--idle FRAMES` | PC edition: how long he waits in the song list before he stops |
 * | `--crash FRAME` | PC edition: crash in that frame, to test the reports |
 * | `--holds FRAMES` | PC edition: open the pause menu of a song every so many frames and go on |
 * | `--restart FRAME` | PC edition: begin every song again once, in that frame of it |
 * | `--leave FRAME` | PC edition: leave the first song in that frame of it |
 * | `--late FRAMES` | PC edition: with `--replay`, everything is pressed so many frames later |
 * | `--panel LETTERS` | PC edition: what the test player does in the next panel, see pc::setPanelOrders() |
 * | `--set NAME=VALUE` | PC edition: a setting for `pc.ini` |
 * | `--seen` | PC edition: takes `--headless` back, for tests with the software renderer |
 * | `--pace` | PC edition: test the pace of smooth motion on several monitors, and a slow graphics card, and end |
 * | `--quick` | PC edition: quick start |
 * | `--watch FILE` | PC edition: play a recorded play, or all that a `.txt` file names, and end |
 * | `--copy NAME` | PC edition: be the hidden copy that plays for a running game, see `port/pc/copy.hpp` |
 * | `--wild SEED` | A test player who presses anything |
 * | `--tour PART PARTS FRAMES` | Play the beginning of every chart |
 * | `--replay LIST FOLDER` | Play recorded input |
 * | `--press FIRST-LAST:BITS` | Hold buttons from one frame to another |
 * | `--repeat FIRST-LAST:PERIOD:BITS` | Press them again and again. `CName+` in front counts from where that screen
 * opens, `-CName:PERIOD:BITS` ends there |
 * | `--missing NAME`, `--damaged NAME` | See flow::spoilFiles(). Only the last of the two counts |
 * | `--cut PERCENT NAME` | See flow::shortenFiles() |
 *
 * @return False for an option that does not exist or cannot be understood.
 */
bool arguments(){
    int n=0;
    wchar_t** v=CommandLineToArgvW(GetCommandLineW(),&n);
    for(int i=1;i<n;++i){
        const std::wstring a=v[i];
        auto next=[&]{return i+1<n?std::wstring(v[++i]):std::wstring();};
        if(a==L"--headless")args.headless=true;
        else if(a==L"--fullscreen")args.full=true;
        else if(a==L"--fast")args.fast=true;
        else if(a==L"--auto")args.automatic=true;
        else if(a==L"--wild"){args.automatic=args.wild=true;flow::startWandering(unsigned(_wtoi(next().c_str())));}
        else if(a==L"--auto-guest")args.automatic=args.guest=true;
#ifdef PC_EDITION
        else if(a==L"--free"){args.automatic=true;flow::freeSongs=_wtoi(next().c_str());}
        else if(a==L"--list")pc::setListOrders(fs::path(next()).string().c_str());
        else if(a==L"--holds")args.holds=_wtoi(next().c_str());
        else if(a==L"--leave")args.leave=_wtoi(next().c_str());
        else if(a==L"--late")flow::replayLate=_wtoi(next().c_str());
        else if(a==L"--restart")args.restart=_wtoi(next().c_str());
        else if(a==L"--panel")pc::setPanelOrders(fs::path(next()).string());
        else if(a==L"--pace")args.pace=true;
        else if(a==L"--seen")args.headless=false;
        else if(a==L"--set"){args.sets.push_back(fs::path(next()).string());if(args.sets.back().find('=')==std::string::npos)return false;}
        else if(a==L"--quick")args.quick=true;
        else if(a==L"--watch"||a==L"--copy"){const auto what=next();pc::beCopy(a==L"--watch"?what:L"",a==L"--copy"?what:L"");}
        else if(a==L"--live")pc::beLive(next());
        else if(a==L"--try")pc::beTrial(next());
        else if(a==L"--crash")args.crash=_wtoi(next().c_str());
        else if(a==L"--idle")flow::freeWait=_wtoi(next().c_str());
#endif
        else if(a==L"--tour"){args.automatic=true;for(int& n:args.tour)n=_wtoi(next().c_str());}
        else if(a==L"--replay"){args.automatic=true;const auto list=fs::path(next()).string();flow::openReplay(list.c_str(),fs::path(next()).string().c_str());}
        else if(a==L"--missing")flow::spoilFiles(fs::path(next()).string(),"");
        else if(a==L"--damaged")flow::spoilFiles("",fs::path(next()).string());
        else if(a==L"--cut"){const int percent=_wtoi(next().c_str());flow::shortenFiles(percent,fs::path(next()).string());}
        else if(a==L"--frames")args.frames=_wtoi(next().c_str());
        else if(a==L"--profile")args.profile=next();
        else if(a==L"--shots"){args.shotEvery=_wtoi(next().c_str());args.shots=next();std::error_code e;fs::create_directories(args.shots,e);}
        else if(a==L"--press"){
            Press p{};
            const auto text=next();
            if(swscanf_s(text.c_str(),L"%d-%d:%u",&p.from,&p.to,&p.bits)!=3)return false;
            args.presses.push_back(p);
        }else if(a==L"--repeat"){      // first-last:period:bits, three frames each time
            Press p{};
            auto text=next();
            // CName+first-last:... counts from where that screen first opens, -CName:period:bits ends there.
            if(const auto end=text.find_first_of(L"+:");end!=text.npos&&(text[0]==L'C'||text[0]==L'-')){
                p.until=text[0]==L'-';
                p.screen=fs::path(text.substr(p.until,end-p.until)).string();
                text=p.until?L"0-1"+text.substr(end):text.substr(end+1);
            }
            if(swscanf_s(text.c_str(),L"%d-%d:%d:%u",&p.from,&p.to,&p.period,&p.bits)!=4||p.period<1)return false;
            args.presses.push_back(p);
        }else return false;
    }
    LocalFree(v);
    return true;
}
/** The folder of the EXE. */
fs::path here(){wchar_t p[MAX_PATH]{};GetModuleFileNameW(nullptr,p,MAX_PATH);return fs::path(p).parent_path();}

/**
 * Opens the whole catalog of songs. Called once, after the lists are loaded.
 *
 * The program runs as region 2, the English version of the menus. The original hides songs without a licence overseas
 * there, and some songs name music files for Hong Kong only.
 */
void openCatalog(){
    for(int i=0;i<Avatars()->songCount;++i){
        auto& song=Avatars()->songs[i];
        song.overseas=1;
        delete[] song.text9C;song.text9C=new char[1]();
    }
}
/**
 * Reads the settings and makes window, fonts, movies, input and the song manager: `0063C360` and `0063CD60`.
 * @return False when the window or Direct3D could not be made.
 */
bool start(){
    srand(unsigned(time(nullptr)));
    SeedRandom(GetTickCount());        // the original uses the network address
    Config()->Load();
    Options()->Exp()->Load();
    Options()->Tests()->Load();
    Options()->Screen()->Load();
#ifdef PC_EDITION
    pc::applyDelays();
    if(!flow::openScreen(args.headless,args.full||pc::beginsFull()))return false;
    pc::watchWindow();
    if(args.automatic)pc::neverQuit();
#else
    if(!flow::openScreen(args.headless,args.full))return false;
#endif
    auto font=[](const char* name){                                    // the folder can have letters of any language, and be long
        const wchar_t* root=_wgetenv(L"GC471_GAME_DIR");
        AddFontResourceExW((fs::path(root?root:L".")/"data/font"/name).c_str(),FR_PRIVATE|FR_NOT_ENUM,nullptr);
    };
    for(auto* f:{"7barP.TTF","7barSP.TTF","7barSPBd.TTF","topspeed1.ttf","topspeed2.ttf","InfinityFont_midiam_dot.ttf",
                 "InfinityFont_midiam_n_dot.ttf","InfinityFont_small_dot.ttf"})font(f);
    Models()->Create(512,512);
    StartMovieManager();
    CreateTalker();
    Inputs()->SetMusicDelay(Config()->musicDelay);
    Inputs()->SetDelay(Config()->inputDelay);
    flow::createTune();
    flow::defaultStates();
    return true;
}
/**
 * Starts the game, a step per call: `0063C860`, then `00638EC0`. The number of the step is #boot.
 * @return True once the game itself runs.
 */
bool step(){
    switch(boot){
    case 0:
        if(!StartSoundManager()){                                      // loads a little on every call
            static int tries=0;
            if(++tries<1200)break;
            flow::note("The sounds did not load");
        }
        TaskPlace(100,100,"CLoopFirstTask").Start(new CLoopFirstTask);
        TaskPlace(2000,2000,"CLoopLastTask").Start(new CLoopLastTask);
        flow::session=new CNesysCommTask;
        TaskPlace(900,900,"CNesysCommTask").Start(flow::session);
        Options()->CreateSettings();
        ++boot;
        break;
    case 1:
        if(Options()->LoadSettings()==1){
            GuideVoice()->SetVolume(2,float(Rule()->unknown30[1])/100);
            for(int kind:{0,1,3})GuideVoice()->SetVolume(kind,float(Rule()->unknown30[2])/100);
#ifdef PC_EDITION
            pc::applyVolumes();
#endif
            ++boot;
        }
        break;
    case 2:
        if(Avatars()->Load()){
            openCatalog();
            flow::checkSongs();
            ListGuides();
            MakeItemPictures();
            ++boot;
        }
        break;
    case 3:
        if(ItemPicturesLoaded()&&flow::balloonLoaded())++boot;
        break;
    case 4:
        flat=new CCommon2DTask;
        TaskPlace(800,800,"CCommon2DTask").Start(flat);
        scene=new CCommon3DTask;
        TaskPlace(700,700,"CCommon3DTask").Start(scene);
        ++boot;
        break;
    case 5:
        if(flat->State()==2&&scene->State()==2)++boot;
        break;
    case 6:
        if(CurrentSession()->Reset()!=1)break;
        flat->ShowHead();
        flat->ShowFoot();
#ifdef PC_EDITION
        if(!pc::copying())                                             // that has no title and no menus
#endif
        TaskPlace(200,200,"CGameTotalTask").Start(new CGameTotalTask);
        background=D3DCOLOR_XRGB(Config()->fadeColor[0],Config()->fadeColor[1],Config()->fadeColor[2]);
        ++boot;
        flow::note("Started");
        break;
    default:return true;
    }
    return false;
}
/** Frees everything at the end, like `0063C5B0`. */
void stop(){
    if(boot<7)flow::note("Ended while starting, step %d, %d %d",boot,flat?flat->State():0,scene?scene->State():0);
#ifdef PC_EDITION
    pc::dropPanel();
    pc::closeRoom();
    pc::closeDiscord();
    pc::closeCovers();
    pc::closeLink();
    pc::closeSpeakers();
    pc::closeSides();
    pc::closePreview();
    pc::closeHd();
#endif
    flow::endTasks();
#ifdef PC_EDITION
    if(boot)                       // before that there is no sound, which it wants to stop
#endif
    flow::closeTune();
    DropItemPictures();
    Avatars()->Free();
    flow::closeMovies();
    flow::closeFiles();
#ifdef PC_EDITION
    pc::closeFlip();
#endif
    flow::closeScreen();
}
}
#undef timeGetTime
#undef GetTickCount
void flow::fail(const std::string& why){if(failure.empty()){failure=why;note("Failed: %s",why.c_str());}}
#ifdef PC_EDITION
unsigned long gameTime(){return pc::gameClock(args.fast?100000+(unsigned long)(frame*50ll/3):timeGetTime());}
#else
unsigned long gameTime(){return args.fast?100000+(unsigned long)(frame*50ll/3):timeGetTime();}
#endif
void flow::note(const char* format,...){
    if(!logFile)return;
    va_list v;
    va_start(v,format);
    fprintf(logFile,"%6d ",frame);
    vfprintf(logFile,format,v);
    fputc('\n',logFile);
    va_end(v);
    fflush(logFile);
}
#ifdef PC_EDITION
namespace {
/** Number of the frame for `--shots`. For tests with `test.shots` that of the song, -1 outside of it. */
int shotFrame(){return !pc::setting("test.shots",0)?frame<pc::setting("test.from",0)?-1:frame:pc::songRuns()?Tune()->frame:-1;}
/** Whether a picture of this frame is saved. */
bool shotDue(){const int n=shotFrame();return args.shotEvery&&n>=0&&n%args.shotEvery==0;}
/** Reacts to the keys that open a panel. Once a frame, before the devices are read. */
void openPanels(){
    static bool pressed=false;     // the test player's key for the menu, bit 10 of `--press`
    bool test=false;
    for(auto& p:args.presses)test|=(p.bits&1024)&&p.opened!=-1&&testClock>=p.from&&testClock<=p.to;
    if(test&&!pressed)pc::pressMenuKey();
    pressed=test;
    const int key=pc::shortKey();
    if(pc::panelOpen())return;     // it reads the key for the menu itself
    const bool song=flow::hasTask("CGameMainTask");
    if(song&&pc::matchOn()){       // a song with friends has no pause
        if(pc::menuKey())pc::matchEscape();
        pc::optionsAsked();
        return;
    }
    if(song&&args.holds&&pc::songRuns()&&Tune()->frame%args.holds==args.holds-1){
        static int last=-1;
        if(last!=Tune()->frame){last=Tune()->frame;pc::setPanelOrders("B");pc::openSongMenu();}
    }
    // --restart applies once per play, even if the test player selects the same chart twice.
    // Restart keeps CGameMainTask alive, returning to the menus ends it.
    // In a course it begins the course again, with a new CGameMainTask. That one counts as the same play.
    static bool restarted=false,follows=false,between=false;
    if(!song){if(follows)between=true;else restarted=false;}
    else if(between)follows=between=false;
    if(song&&args.restart&&!restarted&&pc::songRuns()&&Tune()->frame==args.restart){
        restarted=true;
        follows=pc::courseRuns();
        pc::setPanelOrders("DB");
        pc::openSongMenu();
    }
    if(song&&args.leave&&pc::songRuns()&&Tune()->frame==args.leave){args.leave=0;pc::setPanelOrders("UB");pc::openSongMenu();}
    const bool menu=pc::menuKey(),options=pc::optionsAsked();
    if(boot<7||pc::rushing()){
        if(menu&&boot<7&&!pc::rushing())DestroyWindow(flow::window);
        else if(menu)pc::endQuickStart();
        return;
    }
    if(song){
        if(menu||(pc::pausesAway()&&!args.headless&&GetForegroundWindow()!=flow::window))pc::openSongMenu();
        else if(key==VK_F5)pc::restartSong();
    }else if(menu){if(!pc::askBack())pc::openGameMenu();}
    else if(options||key==VK_F1)pc::openOptions();
    else if(key==VK_F2)pc::openRecords();
    else if(key==VK_F3)pc::openFinder();
    else if(key==VK_F4)pc::openMissions();
    else if(key==VK_F6)pc::openCourses();
    else if(key==VK_F7)pc::openLinkOrRoom();
}
}
#endif
/**
 * The whole program, from the command line to the end.
 * @return The exit code: 0 for a normal end, 1 for a bad command line, 12 without game data, 13 without Direct3D, 14
 *         after flow::fail().
 */
int run();
/**
 * Where Windows starts the program. Runs run() and logs an exception that nobody caught.
 * @return What run() returns, or 1 after an exception.
 */
int WINAPI WinMain(HINSTANCE,HINSTANCE,PSTR,int){
    try{return run();}
    catch(const std::exception& e){flow::note("Stopped: %s",e.what());flow::joinWorkers();return 1;}
}
int run(){
    if(!arguments())return 1;
    if(args.profile.empty())args.profile=here()/"test-profile";
    std::error_code e;
    fs::create_directories(args.profile,e);
#ifdef PC_EDITION
    // Two games with the same profile would write over each other's scores. Hidden copies have no card, and a new one can come before Windows has ended the last.
    if(!pc::copying()&&!pc::hiddenCopy()){
        const auto mark=profileMark(args.profile);
        CreateMutexW(nullptr,FALSE,mark.c_str());                      // Windows closes it with the program
        if(GetLastError()==ERROR_ALREADY_EXISTS){
            if(!args.headless)MessageBoxW(nullptr,L"The game is already running.",L"Groove Coaster",MB_OK|MB_ICONINFORMATION|MB_SETFOREGROUND);
            return 15;
        }
    }
    pc::keepLog(args.profile.c_str());
#endif
    logFile=_wfsopen((args.profile/"arcade.log").c_str(),L"w",_SH_DENYWR);
    flow::watchCrashes();
#ifdef PC_EDITION
    pc::keepCrashes(args.profile.c_str(),!args.headless&&!pc::hiddenCopy());
    pc::openSettings(args.profile.c_str());
    pc::keepPlays(args.profile.c_str());
    pc::keepCovers(args.profile.c_str());
    if(args.pace){for(double hertz:{59.94,60.,75.,100.,119.88,120.,144.,165.,240.})pc::testPace(hertz);pc::testFlip();pc::testLayout();return 0;}
    for(auto& s:args.sets)pc::set(s.substr(0,s.find('=')).c_str(),s.substr(s.find('=')+1));
#endif
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 1;
#ifdef PC_EDITION
    // For each monitor by itself: otherwise Windows stretches the finished picture on a second one with another scaling.
    using Aware=BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
    const auto aware=reinterpret_cast<Aware>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext")));
    if(!aware||!aware(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))SetProcessDPIAware();
#else
    SetProcessDPIAware();
#endif
    if(!flow::hasFile("data/system.cfg")||!flow::hasFile("data/boot/stage_param.dat")){
        flow::note("No game data");
        if(!args.headless)MessageBoxW(nullptr,L"The 4.71 game data was not found. Start the game with Play.exe, which asks for its folder.",
                                      L"Groove Coaster",MB_OK|MB_ICONERROR);
        return 12;
    }
#ifdef PC_EDITION
    const auto cards=pc::cardFolder();
    if(const auto told=pc::copying()?std::wstring():pc::protectCard(cards.c_str());!told.empty()&&!args.headless)
        MessageBoxW(nullptr,told.c_str(),L"Groove Coaster",MB_OK|MB_ICONWARNING);
    if(const auto files=pc::settingsTrouble();!files.empty()&&!args.headless&&!pc::copying())
        MessageBoxW(nullptr,(L"Another program is using your settings, so the game cannot read them now:\n"+files+
            L"\n\nThey stay as they are. This time the game uses its usual settings and keeps no changes of them. To have yours back, close the game and start it again.").c_str(),
            L"Groove Coaster",MB_OK|MB_ICONWARNING);
    flow::openSaves(cards.c_str());
#else
    flow::openSaves(args.profile.c_str());
#endif
#ifdef PC_EDITION
    pc::prepareQuickStart(args.quick);
#endif
    if(!start()){
        if(!args.headless)MessageBoxW(nullptr,L"Direct3D 9 could not be started.",L"Groove Coaster",MB_OK|MB_ICONERROR);
        return 13;
    }
    timeBeginPeriod(1);
    LARGE_INTEGER rate,now;
    QueryPerformanceFrequency(&rate);
    QueryPerformanceCounter(&now);
    long long due=now.QuadPart;
#ifdef PC_EDITION
    pc::keepsTime(!args.fast);
#endif
    const long long began=due;
    int late=0;                            // times the game fell a quarter of a second behind and gave up on it
    int main=0;
    std::string phases;                    // of one frame, for the log
#ifdef PC_EDITION
    auto order=[&](const char* phase){
        if(main==100||main==101)phases+=std::string(phases.empty()?"":" ")+phase;
        if(!args.fast)pc::paceMark(phase);
    };
#else
    auto order=[&](const char* phase){if(main==100||main==101)phases+=std::string(phases.empty()?"":" ")+phase;};
#endif
    for(bool running=true;running;++frame){
#ifdef PC_EDITION
        if(!args.fast)pc::paceBegin();
#endif
        MSG m;
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){
            if(m.message==WM_QUIT)running=false;
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
#ifdef PC_EDITION
        if(args.crash&&frame==args.crash)RaiseException(EXCEPTION_ACCESS_VIOLATION,0,0,nullptr);
#endif
        if(!running||(args.frames&&frame>=args.frames))break;
#ifdef PC_EDITION
        if(const int end=pc::setting("test.end",0);end&&pc::songRuns()&&Tune()->frame>=end)break; // for tests that count in frames of the song
#endif
#ifdef PC_EDITION
        testClock=main;
        pc::watchSpeakers();
        pc::watchControllers();
        if(boot==7&&!pc::copying())pc::roomFrame();
        const auto turn=pc::copying()&&boot==7?pc::copyTurn():pc::COPY_FRAME;
        if(pc::copying()){
            if(pc::copyOver()||(!pc::hiddenCopy()&&pc::menuKey()))break;
            if(turn==pc::COPY_WAIT){Sleep(1);continue;}
            if(turn==pc::COPY_SHOWN){                                  // for the editor: the song stands where it is
                flow::finishFiles(false);
                if(flow::beginFrame(background)){flow::drawTasks();flow::endFrame();}
                pc::copyFrameDone();
                continue;
            }
        }else
        openPanels();
        const bool rush=pc::rushing()&&!pc::panelOpen();
        if(rush)flow::pressForTest(boot==7?pc::rushButtons():0);
        else if((pc::panelOpen()&&!args.wild)||pc::testerWaits()){if(args.headless||args.automatic)flow::pressForTest(0);}
        else
#endif
        if(!args.presses.empty()||args.headless||args.automatic){
            unsigned bits=args.automatic&&boot==7?(args.wild?flow::wander():flow::autoplay(args.guest)):0;
            for(auto& p:args.presses)if(!p.screen.empty()&&p.opened<0){
                if(flow::hasTask(p.screen.c_str())){p.opened=main;p.from=p.until?0:p.from+main;p.to=p.until?-1:p.to+main;}
                else if(p.until&&main%p.period<3)bits|=p.bits;
            }else if(main>=p.from&&main<=p.to&&(!p.period||(main-p.from)%p.period<3))bits|=p.bits;
#ifdef PC_EDITION
            pc::testInput(bits);
#endif
            flow::pressForTest(bits);
        }
#ifdef PC_EDITION
        pc::shortcutsCount(boot==7&&!rush);
        if(pc::panelOpen()){                   // the game is held
            pc::readWithShortcuts();
            pc::panelFrame(pc::menuKey());
            pc::watchSides();                  // the window can change its size meanwhile
            pc::expectShot(shotDue());
            if(pc::panelShows()&&flow::beginFrame(0xff000000)){pc::showPanel();flow::endFrame();}
            ++main;
            goto over;
        }
#endif
        // The order of a frame is the original's (00458B70): devices, tasks, then buttons, card reader and the steps of
        // the program (0063C860, 00638EC0, 0066CB60), then drawing (00458BB0). So a task sees the buttons of the frame
        // before, and the judge too. The original's settings for its input delay count on that.
#ifdef PC_EDITION
        if((!pc::copying()||pc::trying())&&!flow::replaying()){pc::readWithShortcuts();order("devices");}
#else
        if(!flow::replaying()){flow::readControls();order("devices");}
#endif
#ifdef PC_EDITION
        flow::finishFiles(args.fast||rush);
        if(rush)flow::finishMovies();
#else
        flow::finishFiles(args.fast);
#endif
        if(!failure.empty())break;
        if(args.fast)flow::finishMovies();
#ifdef PC_EDITION
        if(!args.fast&&!rush)pc::watchPreview();
#endif
        // Accelerated test players can outrun the low-priority song list worker by thousands of frames.
        // Wait for it before sending scripted inputs. Normal play and Quick Start keep their usual pacing.
        if(args.wild||(args.automatic&&args.fast&&args.headless))flow::joinWorkers();
        flow::updateTasks();
        order("tasks");
        if(flow::replaying()){                 // what is held in the frame that is judged next
            if(flow::replayInput()!=~0u)flow::pressForTest(flow::replayInput());
            flow::readControls();
        }
#ifdef PC_EDITION
        if(boot==7){
            if(pc::trying())pc::copyInput();
            else if(pc::copying()){pc::copyInput();flow::readControls();}
            else pc::recordFrame();
        }
#endif
        if(boot==7){Inputs()->Update();order("buttons");}
        flow::cardReaderFrame(flow::hasTask("CStartTask"));
        order("card");
        if(step())++main;
        order("step");
        if(flow::musicStuck())flow::fail(std::string("The music of this song is missing or cannot be used:\ndata/stage/sound/")+Avatars()->Song(Options()->stageId)->folder);
        if(!failure.empty())break;
        if(flow::saveProblem()){
            flow::note("The player is told that saving failed");
            if(!args.headless)MessageBoxW(flow::window,(L"Your card could not be saved in\n"+std::wstring(flow::savePath())+
                L"\n\nYou can go on, but new scores are lost when the game closes unless a later save works.\nIs the folder read only, or the disk full?").c_str(),
                L"Groove Coaster",MB_OK|MB_ICONWARNING);
        }
#ifdef PC_EDITION
        pc::watchBack();
        pc::watchSong();
        pc::watchPractice();
        pc::watchOwnSong();
        pc::watchMissions();
        pc::watchCourses();
        pc::watchMatch();
        pc::watchSides();
        pc::linkFrame();
        // The icons for the online service and the other cabinets mean nothing here. In a song they stay, like everything.
        if(boot==7){
            const bool song=flow::hasTask("CGameMainTask")||flow::hasTask("CDemoPlayTask");
            if(song&&!Common2D()->netIn->IsShown()){Common2D()->netIn->Show();Common2D()->netOut->Show();}
            if(!song){Common2D()->netIn->Hide();Common2D()->netOut->Hide();}
        }
        if(rush){                              // the movies move on, but nothing is shown
            const bool blind=std::exchange(flow::noPicture,true);
            if(flow::beginFrame(background)){flow::drawTasks();flow::device->EndScene();}
            flow::noPicture=blind;
            flow::moviesFrame();
            pc::rushed();
            QueryPerformanceCounter(&now);
            due=now.QuadPart;
            continue;
        }
#endif
        if(flow::replaying()&&!flow::replay())running=false;
        if(args.tour[1]&&!flow::tour(args.tour[0],args.tour[1],args.tour[2]))running=false;
#ifdef PC_EDITION
        pc::expectShot(shotDue());
        if(pc::copying()&&turn==pc::COPY_BLIND){                       // nobody sees it
            flow::moviesFrame();
            pc::copyFrameDone();
            continue;
        }
#endif
        if(flow::beginFrame(background)){
            flow::drawTasks();
#ifdef PC_EDITION
            pc::showMissionNotice();
            pc::showCourseStrip();
            pc::showPracticeStrip();
#endif
            order("draw");
            flow::endFrame();
            order("show");
        }
        flow::moviesFrame();
        if(main==101&&!phases.empty()){flow::note("One frame: %s",phases.c_str());phases.clear();}
        if(traced&&flow::hasTask("CGameMainTask"))flow::traceTune();
#ifdef PC_EDITION
    over:
        pc::watchDiscord();
#endif
#ifdef PC_EDITION
        if(args.shotEvery&&frame&&(frame-1)%args.shotEvery==0&&pc::setting("picture.compare",0)){
            char next[40];             // and that of the frame after it, to see whether it was foretold well
            sprintf_s(next,"%06d-next.bmp",frame-1);
            flow::capture((args.shots/next).string().c_str());
        }
#endif
#ifdef PC_EDITION
        const int frame=shotFrame();   // hides the count of all frames, down to the saving of the picture
        if(shotDue()){
#else
        if(args.shotEvery&&frame%args.shotEvery==0){
#endif
            char name[32];
            sprintf_s(name,"%06d.bmp",frame);
#ifdef PC_EDITION
            if(pc::setting("picture.compare",0)){  // for tests: the game's own picture of the same frame too
                char both[40];
                sprintf_s(both,"%06d-game.bmp",frame);
                flow::capture((args.shots/both).string().c_str());
            }
            if(pc::setting("wide.width",0)&&!pc::wideNow()){ // what the window shows without it
                char usual[40];
                sprintf_s(usual,"%06d-usual.bmp",frame);
                pc::captureShown((args.shots/usual).string().c_str());
            }
            if(pc::wideShown()){                   // the picture for the whole window
                char wide[40];
                sprintf_s(wide,"%06d-wide.bmp",frame);
                pc::captureWide((args.shots/wide).string().c_str());
            }
            if(!pc::captureDisplay((args.shots/name).string().c_str()))
#endif
            flow::capture((args.shots/name).string().c_str());
        }
#ifdef PC_EDITION
        if(!args.fast&&!pc::panelOpen())pc::paceEnd();
#endif
#ifdef PC_EDITION
        if(pc::copying())pc::copyFrameDone();
        if(pc::hiddenCopy())continue;                                  // it follows the running game, not the clock
#endif
        if(args.fast)continue;     // the music follows the frames, so a whole song may run at any speed
        // The game counts frames, so it always gets 60 a second.
        due+=rate.QuadPart/60;
        QueryPerformanceCounter(&now);
        if(now.QuadPart-due>rate.QuadPart/4){due=now.QuadPart;++late;}
#ifdef PC_EDITION
        pc::fillTime(due-rate.QuadPart/60,due);
        QueryPerformanceCounter(&now);
#endif
        while(now.QuadPart<due){
            const auto ms=(due-now.QuadPart)*1000/rate.QuadPart;
            Sleep(ms>1?DWORD(ms-1):0);
            QueryPerformanceCounter(&now);
        }
    }
    QueryPerformanceCounter(&now);
    flow::note("%.1f s for %d frames, fell behind %d times",double(now.QuadPart-began)/rate.QuadPart,frame,late);
#ifdef PC_EDITION
    pc::paceTotals();
    pc::displayTotals();
    pc::copyTotals();
    pc::endPlays();
#endif
    unsigned word=0;
    _controlfp_s(&word,0,0);
    flow::note("Calculated with %d bits",(word&_MCW_PC)==_PC_24?24:(word&_MCW_PC)==_PC_53?53:64);
    stop();
    flow::note("Ended");
    timeEndPeriod(1);
    CoUninitialize();
    if(!failure.empty()&&!args.headless)
        MessageBoxA(nullptr,(failure+"\n\nThe game has to close. Finished songs are saved.").c_str(),"Groove Coaster",MB_OK|MB_ICONERROR);
    if(logFile)fclose(logFile);
    return failure.empty()?0:14;
}
