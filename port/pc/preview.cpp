/**
 * @file
 * Opens the music of the previews, see `preview.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/soundtasks.h"
#include "preview.hpp"
#include "store.hpp"
#include <condition_variable>
#include <mutex>
#include <thread>

/** Opens music that is played from the disk. In `port/flow/files.cpp`. */
bool OpenStreamFile(FILE** out,const char* name);

namespace pc {
namespace {
constexpr int kRest=4,             ///< Steps of the game's task before a song is opened. Fast scrolling opens nothing.
    kPatience=300;                 ///< Frames that the game waits. After that it opens the files itself.
/** The music of a song. */
struct Music {
    int song=-1;                   ///< Song id, -1 for none.
    std::string names[2];          ///< Names of its files: music and hit audio.
    FILE* files[2]{};              ///< The open files. NULL for one that is missing or was taken.
};
std::mutex lock;                   ///< Protects everything below.
std::condition_variable wake;      ///< Wakes the thread when #wanted or #ending has changed.
std::thread opener;                ///< Runs openLoop().
Music wanted,                      ///< What the thread has to open next. Its song is -1 when there is nothing to do.
    ready;                         ///< What is open.
int opening=-1;                    ///< The song that is being opened now, -1 for none.
bool ending=false;                 ///< The thread has to end.
/** Closes the files. */
void close(Music& m){for(auto& f:m.files)if(f){fclose(f);f=nullptr;}m.song=-1;}
/** The thread: opens what is wanted. Only the last wish counts. */
void openLoop(){
    std::unique_lock l(lock);
    for(;;){
        wake.wait(l,[]{return ending||wanted.song>=0;});
        if(ending)return;
        Music m=std::move(wanted);
        wanted=Music();
        opening=m.song;
        l.unlock();
        for(int i=0;i<2;++i)if(flow::hasFile(m.names[i].c_str()))OpenStreamFile(&m.files[i],m.names[i].c_str());
        l.lock();
        opening=-1;
        close(ready);
        ready=std::move(m);
    }
}
/** Whether a song's files are open. If not, has them opened. */
bool open(int song){
    const auto* s=Avatars()->Song(song);
    if(!s)return true;                                                 // a folder has the tune of the menus
    std::lock_guard l(lock);
    if(ready.song==song)return true;
    if(opening==song){wanted=Music();return false;}
    if(wanted.song==song)return false;
    const std::string start=std::string("data/stage/sound/")+s->folder;
    wanted.song=song;
    wanted.names[0]=start+s->music[0]+"_BGM.wav";                      // as CSoundManager::LoadMusic() names them
    wanted.names[1]=start+s->shots[0]+"_SHOT.wav";
    if(!opener.joinable())opener=std::thread(openLoop);
    wake.notify_one();
    return false;
}
}
void watchPreview(){
    static int waited=0;
    auto* t=StageBgmTask();
    if(!t||t->step<kRest||t->step>TUNE_LOAD||t->next!=-1||t->stopping||flow::hasTask("CGameMainTask")){waited=0;return;}
    if(open(t->song)||t->step<TUNE_LOAD){if(t->step<TUNE_LOAD-1)waited=0;return;}
    if(++waited<kPatience)t->step=TUNE_LOAD-1;                         // it counts up to TUNE_LOAD again
}
bool takePreview(FILE** out,const char* name){
    std::lock_guard l(lock);
    if(std::this_thread::get_id()==opener.get_id())return false;
    for(int i=0;i<2;++i)if(ready.files[i]&&ready.names[i]==name){
        *out=std::exchange(ready.files[i],nullptr);
        if(setting("preview.log",0))flow::note("Preview: %s",name);    // for tests
        if(!ready.files[0]&&!ready.files[1])ready.song=-1;             // the next time they are opened again
        return true;
    }
    return false;
}
void closePreview(){
    {std::lock_guard l(lock);ending=true;}
    wake.notify_all();
    if(opener.joinable())opener.join();
    close(ready);
}
}
