/**
 * @file
 * Game files. The original reads them on a thread of its own through `gw::GWResource`. This is our version of that
 * class, with the rules listed in `loaders.h`.
 *
 * Menus and tables come from the installed 4.71 data. Songs come first from the list of the 4.74 songs, see
 * `port/library.hpp`. In the PC edition the folder with the Switch songs comes last, see `port/pc/pack.hpp`. The way of a file: `OpenFile()` makes it, `Request()` puts it into the reader's queue, readLoop()
 * reads it, and finishFiles() hands it over between two frames.
 */
#include "flow.hpp"
#include "../library.hpp"
#include "../../decomp/src/loaders.h"
#include "../../decomp/src/sound.h"
#ifdef PC_EDITION
#include "../pc/ownsongs.hpp"
#include "../pc/pack.hpp"
#include "../pc/preview.hpp"
#endif
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace flow {
namespace {
namespace fs=std::filesystem;
/**
 * Whether a file belongs to a song or is a model. The list of the 4.74 songs comes first for these.
 * @param n  Name below `data/`, with forward slashes.
 * @return True for the folders `stage` and `model`.
 */
bool songFile(std::string_view n){return n.starts_with("stage/")||n.starts_with("model/");}
std::string hidden,                ///< Files whose names start like this are missing. Empty for none. For tests, as
                                   ///< the next three.
    damaged,                       ///< Files whose names start like this hold nonsense.
    shortened;                     ///< Files whose names start like this are cut short.
int kept=100;                      ///< Percent that is left of a shortened file.
/**
 * Finds a file of the original in the data folders.
 * @param name  The original's name, `data/...`, in Shift-JIS. Slashes of both kinds are fine.
 * @return The file, or an empty one when there is none. Also for names that lead out of the data folder.
 */
library::File locate(const char* name){
    if(!hidden.empty()&&std::string_view(name).starts_with(hidden))return {};
    std::string n=name;
    std::replace(n.begin(),n.end(),'\\','/');
    while(n.starts_with("./"))n.erase(0,2);
    if(n.starts_with("data/"))n.erase(0,5);
    if(n.empty()||n.find("..")!=n.npos||n.find(':')!=n.npos||n[0]=='/')return {};
    wchar_t wide[MAX_PATH]{};
    if(!MultiByteToWideChar(932,0,n.c_str(),-1,wide,MAX_PATH))return {};
    if(songFile(n))if(auto listed=library::findListed(wide))return listed;
    if(auto installed=library::findInstalled(wide))return installed;
#ifdef PC_EDITION
    if(auto listed=library::findListed(wide))return listed;
    return pc::findPacked(wide);
#else
    return library::findListed(wide);
#endif
}
/** Largest file that is read, in bytes: 256 MB. */
constexpr size_t kLimit=256*1024*1024;

/** One file, shared by everybody who asked for the path. */
struct File {
    std::string path;              ///< The original's name. Empty until OpenFile() sets it.
    std::vector<char> data;        ///< What it holds. Only the reader touches it before #state is Read.
    /** How far the reading is. */
    enum {
        Idle,                      ///< Nobody has asked for the content.
        Queued,                    ///< Waits for the reader, or is being read.
        Read,                      ///< Read, but not handed over yet.
        Done                       ///< Handed over, or known to be missing.
    } state=Idle;                  ///< How far the reading is.
    int error=3;                   ///< What `GWResource::Waiting()` says: 3 not read yet, 0 read, 1 could not be read.
    int users=1;                   ///< How many have opened it. The last one to let go deletes it.
    bool shared=false;             ///< Whether others who open the same path get this file.
};
std::mutex lock;                   ///< Protects #waiting, #stopping, #closed and the state of each File.
std::condition_variable wake;      ///< Wakes the reader when #waiting or #stopping has changed.
std::deque<std::shared_ptr<File>> waiting; ///< Files the reader has to read, in the order of asking.
std::thread reader;                ///< Runs readLoop(). Started by the first request.
bool stopping=false,               ///< The reader has to end.
    closed=false;                  ///< closeFiles() was called: no more requests.
/** The reader's thread: reads what is in #waiting until #stopping. */
void readLoop(){
    std::unique_lock l(lock);
    for(;;){
        wake.wait(l,[]{return stopping||!waiting.empty();});
        if(stopping)return;
        auto f=waiting.front();waiting.pop_front();
        l.unlock();
        const bool ok=readFile(f->path.c_str(),f->data);
        l.lock();
        f->error=ok?0:1;f->state=File::Read;
    }
}
/** What a `GWResource` keeps in the bytes at +08, which the game does not know. */
struct Kept {
    std::shared_ptr<File>* file;   ///< Its file. Owned by the `GWResource`.
};
std::vector<gw::GWResource*> open; ///< All file objects of the game.
std::recursive_mutex openLock;     ///< Protects #open and File::users. Song select opens its pictures from a second
                                   ///< thread. Taken before #lock.
/**
 * The file of a file object.
 * @param r  The file object.
 * @return Its File. Never empty.
 */
std::shared_ptr<File>& of(gw::GWResource* r){return *reinterpret_cast<Kept*>(r->unknown08)->file;}
/**
 * Whether a song cannot start without a file. That is its chart and its sound. Second lanes, clips, models and
 * pictures may be missing, the original goes on without them.
 * @param n  The original's name.
 * @return True for `.wav` and most `.dat` files below `data/stage/`.
 */
bool required(std::string_view n){
    if(!n.starts_with("data/stage/"))return false;
    if(n.ends_with(".wav"))return true;
    return n.ends_with(".dat")&&!n.ends_with("_ext.dat")&&!n.ends_with("_clip.dat");
}
}
bool filesPending(){
    std::scoped_lock l(openLock,lock);
    return std::any_of(open.begin(),open.end(),[](auto* r){return of(r)->state==File::Queued||of(r)->state==File::Read;});
}
#ifdef PC_EDITION
bool hasFile(const char* name){return locate(name)||pc::ownFile(name);}
#else
bool hasFile(const char* name){return bool(locate(name));}
#endif
bool readFile(const char* name,std::vector<char>& out){
    const auto file=locate(name);
#ifdef PC_EDITION
    if(!file&&pc::readOwnFile(name,out))return true;
#endif
    if(!file){note("Missing %s",name);return false;}
    if(!damaged.empty()&&std::string_view(name).starts_with(damaged)){out.assign(9,'x');return true;}
    try{
        const auto bytes=library::read(file,kLimit);
        const bool cut=!shortened.empty()&&std::string_view(name).starts_with(shortened);
        const size_t size=cut?bytes.size()*kept/100:bytes.size();
        out.assign(reinterpret_cast<const char*>(bytes.data()),reinterpret_cast<const char*>(bytes.data())+size);
#ifdef PC_EDITION
        pc::addPackRows(name,out);                                     // first: custom songs get numbers behind all others
        pc::addOwnSongs(name,out);
#endif
        return true;
    }catch(const std::exception& e){note("Cannot read %s: %s",name,e.what());return false;}
}
void finishFiles(bool all){
    if(all)for(;;){                                                    // tests run faster than the disk
        {
            std::scoped_lock l(openLock,lock);
            if(std::none_of(open.begin(),open.end(),[](auto* r){return of(r)->state==File::Queued;}))break;
        }
        Sleep(1);
    }
    // Loaded may open or release files, so work on a copy. Song select has thousands open, few of them just read.
    std::vector<gw::GWResource*> now;
    {
        std::scoped_lock l(openLock,lock);
        for(auto* r:open)if(of(r)->state==File::Read)now.push_back(r);
    }
    for(auto* r:now){
        {std::lock_guard l(openLock);if(std::find(open.begin(),open.end(),r)==open.end())continue;}
        auto f=of(r);
        if(f->error&&required(f->path)){fail("A file of this song is missing or damaged:\n"+f->path);return;}
        f->state=File::Done;                                           // Loaded asks for Data itself
        if(!f->error)r->Loaded(f->data.data(),unsigned(f->data.size()));
    }
}
void spoilFiles(const std::string& missing,const std::string& nonsense){hidden=missing;damaged=nonsense;}
void shortenFiles(int percent,const std::string& names){kept=percent;shortened=names;}
void closeFiles(){
    {std::lock_guard l(lock);stopping=closed=true;}
    wake.notify_all();
    if(reader.joinable())reader.join();
}
}
using namespace flow;

namespace gw {
GWInstance::~GWInstance(){}
void GWInstance::PrintName(char* out,int size){if(size>0)*out=0;}
GWResource::GWResource(){
    reinterpret_cast<Kept*>(unknown08)->file=new std::shared_ptr<File>(std::make_shared<File>());
    std::lock_guard l(openLock);
    open.push_back(this);
}
GWResource::~GWResource(){
    std::lock_guard l(openLock);
    std::erase(open,this);
    delete reinterpret_cast<Kept*>(unknown08)->file;
}
int GWResource::Loaded(const char*,unsigned){return 1;}
void GWResource::Resource3(){}
void GWResource::Resource4(int,int,int){}
void GWResource::Resource5(){}
void GWResource::Resource6(){}
int GWResource::IsLoaded(){return of(this)->state==File::Done;}
void GWResource::Resource8(int*){}
const char* GWResource::Name(){return of(this)->path.c_str();}
void GWResource::Request(){
    auto& f=of(this);
    std::lock_guard l(lock);
    if(f->state!=File::Idle||closed)return;
    if(!reader.joinable()){stopping=false;reader=std::thread(readLoop);}
    f->state=File::Queued;
    waiting.push_back(f);
    wake.notify_one();
}
const char* GWResource::Data(){auto& f=of(this);return f->state==File::Done&&!f->error?f->data.data():nullptr;}
unsigned GWResource::Size(){auto& f=of(this);return f->state==File::Done?unsigned(f->data.size()):0;}
int GWResource::Waiting(){auto& f=of(this);return f->state==File::Done?f->error:3;}
}
/**
 * What `GWResource::Unknown()` does, slot 0 of the engine's class: lets go of a file and deletes it after the last
 * user. A plain `GWTask` never gets here.
 * @param r  The file object.
 */
static void letGo(gw::GWResource* r){
    std::lock_guard l(openLock);   // OpenFile on another thread must not find a file that is going away
    if(--of(r)->users<=0)delete r;
}
const char* gw::GWResource::Unknown(){letGo(this);return "";}
gw::GWResource* OpenFile(const char* path,ResourceMaker make,int makeValue,const char*,const char*,int own){
    std::lock_guard l(openLock);
    if(!own)for(auto* r:open){
        auto& f=of(r);
        if(f->shared&&f->path==path){++f->users;return r;}
    }
    auto* r=make(makeValue);
    of(r)->path=path;of(r)->shared=!own;
    return r;
}
/**
 * Ends the game because a chart ends in the middle. Called by the game's chart loader, where the original goes on as
 * if it had worked.
 * @param name  The original's name of the chart.
 */
void ChartCutShort(const char* name);
void ChartCutShort(const char* name){fail("A file of this song is damaged, its end is missing:\n"+std::string(name));}
char* LoadFile(const char* path,int* size){
    std::vector<char> data;
    if(!readFile(path,data))return nullptr;
    auto* out=new char[data.size()+1];
    memcpy(out,data.data(),data.size());
    out[data.size()]=0;
    if(size)*size=int(data.size());
    return out;
}

/**
 * Opens long music that plays from the disk. Called by the game's sound system.
 *
 * A file of the list of the 4.74 songs is checked and copied into a temporary file first.
 * @param[out] out  The open file, or NULL.
 * @param name      The original's name.
 * @return False when it is missing or cannot be read.
 */
bool OpenStreamFile(FILE** out,const char* name);
bool OpenStreamFile(FILE** out,const char* name){
    *out=nullptr;
#ifdef PC_EDITION
    if(pc::takePreview(out,name))return true;
#endif
    const auto file=locate(name);
#ifdef PC_EDITION
    if(!file&&pc::ownFile(name)){
        std::vector<char> made;
        if(!readFile(name,made)||tmpfile_s(out))return false;
        fwrite(made.data(),1,made.size(),*out);
        rewind(*out);
        return true;
    }
#endif
    if(!file){note("Missing %s",name);return false;}
    if(file.sha1.empty())return !_wfopen_s(out,file.path.c_str(),L"rb");
    std::vector<char> data;
    if(!readFile(name,data)||tmpfile_s(out))return false;
    fwrite(data.data(),1,data.size(),*out);
    rewind(*out);
    return true;
}

// ---- the sound system's view of the same class
GameFile* MakeGameFile(const char* path,int,int,int own){
    return reinterpret_cast<GameFile*>(OpenFile(path,MakeResource<gw::GWResource>,0,0,0,own));
}
/**
 * The file object behind the sound system's view of it. Both are the same object, see `MakeGameFile()`.
 * @param f  The sound system's view.
 * @return The file object.
 */
static gw::GWResource* real(GameFile* f){return reinterpret_cast<gw::GWResource*>(f);}
GameFile::~GameFile(){}
void GameFile::Release(){}
void GameFile::Unknown08(){}
void GameFile::Unknown0C(){}
void GameFile::Unknown10(){}
void GameFile::Unknown14(){}
void GameFile::Unknown18(){}
int GameFile::Done(){return 0;}
void GameFile::Unknown20(){}
void GameFile::Load(){real(this)->Request();}
int GameFile::Error(){return real(this)->Waiting();}
void* GameFile::Data(){return const_cast<char*>(real(this)->Data());}
unsigned GameFile::Size(){return real(this)->Size();}
const char* GameFile::Name(){return real(this)->Name();}
int gameFileExists(const char* path){return hasFile(path)?TRUE:FALSE;}
