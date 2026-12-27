/**
 * @file
 * The Anim library as the decompiled screens see it (`anim.h`, `common2d.h`), on top of our own movie player
 * (`port/anim_movie.hpp`).
 *
 * The game calls clips through a virtual table and keeps pointers to them. So each clip of our player gets a stand-in,
 * a Shim, with the table the game expects. A pointer to a movie, clip or text field in the game always points at one.
 * There is one player and one cache, and the game's handles for them mean nothing here.
 */
#include "flow.hpp"
#include "../anim_movie.hpp"
#include "../../decomp/src/common2d.h"
#include "../../decomp/src/difficulty.h"
#include "../../decomp/src/selectmusic.h"
#ifdef PC_EDITION
#include "../pc/cards.hpp"
#include "../pc/menus.hpp"
#endif
#include <typeinfo>

/** A movie, by the name it has in `common2d.cpp` of the game. */
class PanelMovie:public Anim::Movie {
public:
    /**
     * Looks for a clip, although the type says a text field.
     * @param path  Path such as `a/b`.
     * @return The clip, or NULL.
     */
    TextField* Find(const char* path);
    /**
     * Looks for a text field.
     * @param path  Path such as `/a/b`.
     * @return The field, or NULL.
     */
    TextField* FindText(const char* path);
    /**
     * Moves the movie to a frame. It keeps playing or standing still.
     * @param frame  Number of the frame, from 1.
     * @return Always 1.
     */
    int GotoNumber(__int64 frame);
};
/** A movie, by the name it has in `session.cpp` of the game. */
class TextMovie:public Anim::Movie {
public:
    /**
     * Looks for a text field.
     * @param path  Path such as `/a/b`.
     * @return The field, or NULL.
     */
    TextField* Find(const char* path);
};
/** A 4 by 4 matrix of the movie library, as in `common2d.cpp` of the game. */
struct __declspec(align(16)) MovieMatrix {
    /** Leaves the numbers unset. */
    MovieMatrix(){}
    /**
     * Copies a matrix.
     * @param other  The matrix.
     */
    MovieMatrix(const MovieMatrix& other){memcpy(this,&other,sizeof *this);}
    float m[4][4];                 ///< The numbers, by row. The last row is the movement.
};
/**
 * A matrix that only moves.
 * @param x  Pixels to the right.
 * @param y  Pixels down.
 * @param z  Not used for movies.
 * @return The matrix.
 */
MovieMatrix MovieTranslation(float x,float y,float z);
/**
 * A movie in the draw queue, as in `common2d.cpp` of the game. The queue copies it byte by byte, so keepMovie() counts
 * the movie by hand.
 */
struct MovieDraw {
    /** Holds nothing. */
    MovieDraw();
    /** Lets go of the three objects. The body is the game's. */
    ~MovieDraw();
    MoviePlayerPtr player;         ///< Not looked at.
    MovieRendererPtr renderer;     ///< Not looked at.
    MoviePtr movie;                ///< The movie to move on and draw.
    Texture* target;               ///< Texture to draw into, or NULL for the screen. With a texture nothing is drawn:
                                   ///< no screen of ours uses that.
    int unknown10;                 ///< Unknown. Nothing uses it.
};

namespace flow {
namespace {
anim::MoviePlayer player;          ///< The one player. It tells the screens about labels.
std::unique_ptr<anim::Renderer> renderer; ///< Draws the movies. Made with the first one that is drawn.
std::unique_ptr<anim::MovieCache> cache; ///< Loads the movies and keeps them. Empty before start().
unsigned frame=1;                  ///< Counts drawn frames. A movie moves once in each.

/**
 * Stands for one clip or text field of our player.
 *
 * It has the virtual table the game expects and lives until moviesFrame() finds that nobody uses the clip. Slots of
 * the table that no screen of ours calls are left out of this page.
 */
class Shim final:public Anim::Movie {
public:
    /**
     * Makes a stand-in that nobody holds yet.
     * @param i  The clip, text field or movie.
     */
    explicit Shim(anim::Instance* i):self(i){}
    anim::Ref<anim::Instance> self; ///< What it stands for.
    std::unique_ptr<anim::IEventHandler> icon; ///< The hook around the clip, see `HookedClip::SetEventHandler()`.
                                               ///< Empty without one.
    int refs=0;                    ///< How often the game holds it. Apart from the count in #self.
    unsigned moved=0;              ///< Value of the frame counter when the movie last moved.
    /** The clip, or NULL for a text field or a shape. */
    anim::Clip* clip()const{return self->AsClip();}
    /** The movie. Only right for a stand-in of a whole movie. */
    anim::Movie* movie()const{return static_cast<anim::Movie*>(clip());}

/** A function of the table that no screen of ours calls. If one does, the log says so. */
#define UNUSED(n) void n()override{unused(#n);}
    // Slots 0 to 6, not used
    /** @cond */
    UNUSED(Any00) UNUSED(Any01) UNUSED(Any02) UNUSED(Any03) UNUSED(Any04) UNUSED(Any05) UNUSED(Any06)
    /** @endcond */
    /** Always true: only loaded movies get a stand-in. */
    bool IsLoaded()override{return true;}
    // Slots 8 to 22, not used
    /** @cond */
    UNUSED(Any08) UNUSED(Any09) UNUSED(Any10) UNUSED(Any11) UNUSED(Any12) UNUSED(Any13) UNUSED(Any14) UNUSED(Any15)
    UNUSED(Any16) UNUSED(Any17) UNUSED(Any18) UNUSED(Any19) UNUSED(Any20) UNUSED(Any21) UNUSED(Any22)
    /** @endcond */
    /** The game holds it once more. */
    void AddRef()override{++refs;}
    /** The game lets go of it. The object itself stays until moviesFrame(). */
    void Release()override{--refs;}
    // Slots 25 to 44, not used
    /** @cond */
    UNUSED(Any25) UNUSED(Any26) UNUSED(Any27)
    UNUSED(Inst28) UNUSED(Inst29) UNUSED(Inst30) UNUSED(Inst31) UNUSED(Inst32) UNUSED(Inst33) UNUSED(Inst34) UNUSED(Inst35)
    UNUSED(Inst36) UNUSED(Inst37) UNUSED(Inst38) UNUSED(Inst39) UNUSED(Inst40) UNUSED(Inst41) UNUSED(Inst42) UNUSED(Inst43)
    UNUSED(Inst44)
    /** @endcond */
    /** The movie the clip belongs to. A movie gives itself. */
    Anim::Movie* Root()override;
    /** Whether the clip is shown. */
    bool IsVisible()override{return self->IsVisible();}
    /**
     * Shows or hides the clip.
     * @param on  True shows it.
     */
    void SetVisible(bool on)override{self->SetVisible(on);}
    // Slot 48, not used
    /** @cond */
    UNUSED(Inst48)
    /** @endcond */
    /**
     * Sets how transparent the clip is. The game never changes another color.
     * @param color  A `ClipColor`. Only its alpha is used, and only if it is marked as changed. Otherwise the clip
     *               gets its own colors back.
     */
    void SetColor(const void* color)override{
        auto& c=*static_cast<const ClipColor*>(color);
        anim::ColorTransform t;
        if(c.changes&8)t.mul[3]=c.alpha;
        self->SetColor(&t);
    }
    // Slots 50 to 60, not used
    /** @cond */
    UNUSED(Inst50) UNUSED(Inst51) UNUSED(Inst52) UNUSED(Inst53) UNUSED(Inst54) UNUSED(Inst55)
    UNUSED(Inst56) UNUSED(Inst57) UNUSED(Inst58) UNUSED(Inst59) UNUSED(Inst60)
    /** @endcond */
    /**
     * Looks for a text field, beginning with the clips inside this one.
     * @param path  Path such as `a/b`.
     * @return The field, or NULL.
     */
    TextField* FindField(const char* path)override;
    /**
     * Looks for a clip, beginning with the clips inside this one.
     * @param path  Path such as `a/b`.
     * @return The clip, or NULL.
     */
    Anim::Clip* FindClip(const char* path)override;
    /**
     * Sets the clip's place, on top of the one the movie gives it.
     * @param matrix  16 floats, by row. Only the flat part counts.
     */
    void SetMatrix(const void* matrix)override{
        auto* m=static_cast<const float*>(matrix);
        self->SetMatrix({m[0],m[1],m[4],m[5],m[12],m[13]});
    }
    // Slots 64 to 66, not used
    /** @cond */
    UNUSED(Inst64) UNUSED(Inst65)
    UNUSED(Clip66)
    /** @endcond */
    /**
     * Goes to a label and plays from there.
     * @param label  Name of the label.
     * @param now    Makes no difference in our player.
     * @return False without such a label, or if this is not a clip.
     */
    bool GotoFrame(const char* label,bool now)override{return clip()&&clip()->GotoFrame(label,now);}
    // Slots 68 to 82, not used
    /** @cond */
    UNUSED(Clip68) UNUSED(Clip69) UNUSED(Clip70) UNUSED(Clip71) UNUSED(Clip72) UNUSED(Clip73) UNUSED(Clip74) UNUSED(Clip75)
    UNUSED(Clip76) UNUSED(Clip77) UNUSED(Clip78) UNUSED(Clip79) UNUSED(Clip80) UNUSED(Clip81) UNUSED(Clip82)
    /** @endcond */
    /** The same as Root(). */
    Anim::Movie* RootMovie()override{return Root();}
    // Slot 84, not used
    /** @cond */
    UNUSED(Clip84)
    /** @endcond */
#undef UNUSED
    /**
     * Writes to the log that the game called a function without a body.
     * @param name  Name of the slot, such as `Any00`.
     */
    static void unused(const char* name){note("Anim call without a body: %s",name);}
};
std::map<anim::Instance*,std::unique_ptr<Shim>> shims; ///< All stand-ins, by what they stand for.
/**
 * The stand-in of a clip, text field or movie. Made at the first call, always the same after that.
 * @param i  What it stands for, or NULL.
 * @return The stand-in, or NULL.
 */
Shim* shim(anim::Instance* i){
    if(!i)return nullptr;
    auto& s=shims[i];
    if(!s)s=std::make_unique<Shim>(i);
    return s.get();
}
/**
 * The stand-in that the game's pointer points at.
 * @param p  A clip, movie or field from the game, converted to a pointer to `Anim::Movie`. May be NULL.
 * @return The same object by its real type, or NULL.
 */
Shim* shim(const void* p){return static_cast<Shim*>(static_cast<Anim::Movie*>(const_cast<void*>(p)));}
/**
 * A stand-in as the text field that the game expects.
 * @param s  The stand-in, or NULL.
 * @return The same object by the game's type.
 */
TextField* asField(Shim* s){return reinterpret_cast<TextField*>(static_cast<Anim::Movie*>(s));}
Anim::Movie* Shim::Root(){return shim(static_cast<anim::Instance*>(self->Root()?self->Root():movie()));}
TextField* Shim::FindField(const char* path){return clip()?asField(shim(static_cast<anim::Instance*>(clip()->FindEditField(path)))):nullptr;}
Anim::Clip* Shim::FindClip(const char* path){return clip()?shim(static_cast<anim::Instance*>(clip()->FindClip(path))):nullptr;}

/** A label as the game sees it, with the virtual table it expects. Lives only while a screen is told about it. */
class FrameShim final:public Anim::Frame {
public:
    /**
     * Wraps a label.
     * @param f  The label of our player.
     */
    explicit FrameShim(anim::Frame* f):self(f){name=f->name;}
    anim::Frame* self;             ///< The label.
/** A function of the table that no screen of ours calls. Does nothing. */
#define UNUSED(n) void n()override{}
    // Slots 0 to 6, not used
    /** @cond */
    UNUSED(Any00) UNUSED(Any01) UNUSED(Any02) UNUSED(Any03) UNUSED(Any04) UNUSED(Any05) UNUSED(Any06)
    /** @endcond */
    /** Always true. */
    bool IsLoaded()override{return true;}
    // Slots 8 to 22, not used
    /** @cond */
    UNUSED(Any08) UNUSED(Any09) UNUSED(Any10) UNUSED(Any11) UNUSED(Any12) UNUSED(Any13) UNUSED(Any14) UNUSED(Any15)
    UNUSED(Any16) UNUSED(Any17) UNUSED(Any18) UNUSED(Any19) UNUSED(Any20) UNUSED(Any21) UNUSED(Any22)
    /** @endcond */
    /** Does nothing: nobody may keep a label. */
    void AddRef()override{}
    /** Does nothing. */
    void Release()override{}
    // Slots 25 to 27, not used
    /** @cond */
    UNUSED(Any25) UNUSED(Any26) UNUSED(Any27)
    /** @endcond */
    /**
     * One of the labels.
     * @param index  From 0. There is only one.
     * @return Its name, or NULL for another index.
     */
    const char* Label(int index)override{return self->Label(index);}
    /** How many labels there are, always 1. */
    int LabelCount()override{return self->LabelCount();}
    // Slots 30 to 31, not used
    /** @cond */
    UNUSED(Frame30) UNUSED(Frame31)
    /** @endcond */
    /**
     * Whether this is the label.
     * @param label  The name to compare.
     * @return True if it is.
     */
    bool HasLabel(const char* label)override{return self->HasLabel(label);}
    // Slot 33, not used
    /** @cond */
    UNUSED(Frame33)
    /** @endcond */
#undef UNUSED
};
const bool trace=getenv("GC471_TRACE")!=nullptr; ///< Whether the log lists all labels, for `GC471_TRACE`.
/** Passes labels on to a screen of the game. */
struct Listener final:anim::IFrameLabelHandler {
    Anim::IFrameLabelHandler* to=nullptr; ///< The screen. Not owned.
    /**
     * Called by our player for each label that a clip passes.
     * @param clip   The clip.
     * @param frame  The label.
     */
    void OnFrameLabel(anim::Instance* clip,anim::Frame* frame)override{
        if(trace)note("label %s in %s",frame->name,clip->Name());
        FrameShim f(frame);
        to->OnFrameLabel(shim(clip),&f);
    }
};
std::map<Anim::IFrameLabelHandler*,std::unique_ptr<Listener>> listeners; ///< The screens that want to know about
                                                                         ///< labels, each with its Listener.
std::vector<std::unique_ptr<Listener>> gone; ///< Removed while a label was being told, so they may still be in use.
                                             ///< Freed by moviesFrame().
/** Makes the cache, unless it is there. Movies are read with readFile(). */
void start(){
    if(cache)return;
    cache=std::make_unique<anim::MovieCache>([](const std::string& path){
        std::vector<char> data;
        readFile(path.c_str(),data);
        return std::vector<std::uint8_t>(data.begin(),data.end());
    });
#ifdef PC_EDITION
    cache->change=pc::addToMovie;
#endif
}
}
void drawMovie(const void* command){
    auto& c=*static_cast<const MovieDraw*>(command);
    auto* s=shim(static_cast<const void*>(c.movie.movie));
    if(!s)return;
    if(s->moved==frame&&trace)note("a movie is drawn twice in frame %u",frame);            // it moves twice then, as in the original
#ifdef PC_EDITION
    const int first=pc::menuMovieBegins();
#endif
    s->movie()->Advance(player);
    s->moved=frame;
    if(noPicture){s->Release();return;}
    if(!renderer)renderer=std::make_unique<anim::Renderer>(device);
    D3DVIEWPORT9 view{};
    device->GetViewport(&view);
    anim::Matrix fit;
    fit.a=view.Width/float(anim::canvasWidth);fit.d=view.Height/float(anim::canvasHeight);
    fit.tx=float(view.X);fit.ty=float(view.Y);
    // Drawing into a texture is not used by any screen the port runs.
#ifdef PC_EDITION
    if(!c.target)renderer->Draw(*s->movie(),fit);
    if(!c.target)pc::menuMovieDrawn(*s->movie(),first);
#else
    if(!c.target)renderer->Draw(*s->movie(),fit);
#endif
    s->Release();                  // see keepMovie
}
void keepMovie(const void* command){
    if(auto* m=static_cast<const MovieDraw*>(command)->movie.movie)m->AddRef();
}
void moviesFrame(){
    ++frame;
    gone.clear();
    for(auto i=shims.begin();i!=shims.end();)
        i=!i->second->refs&&i->first->Alone()?shims.erase(i):std::next(i);
}
#ifdef PC_EDITION
void lostScreen(){if(renderer)renderer->OnLostDevice();pc::dropMenus();}
#else
void lostScreen(){if(renderer)renderer->OnLostDevice();}
#endif
void closeMovies(){
    listeners.clear();gone.clear();shims.clear();cache.reset();renderer.reset();
}
}
using flow::shim;
/**
 * What a pointer of the game stands for.
 * @param p  A clip, movie or field from the game, or NULL.
 * @return The object of our player, or NULL.
 */
static anim::Instance* inside(const void* p){return p?shim(p)->self.get():nullptr;}

// ---- Anim::Movie and its other names
namespace Anim {
bool Movie::Goto(const char* label){return shim(this)->movie()->Goto(label);}
bool Movie::GotoAt(const char* clip,const char* label){return shim(this)->movie()->GotoAt(clip,label);}
bool Movie::SetText(const char* field,const char* text){return shim(this)->movie()->SetText(field,text);}
}
TextField* PanelMovie::Find(const char* path){return reinterpret_cast<TextField*>(shim(shim(this)->clip()->Find(path)));}
TextField* PanelMovie::FindText(const char* path){return asField(shim(shim(this)->clip()->FindField(path)));}
int PanelMovie::GotoNumber(__int64 frame){return shim(this)->movie()->Seek(int(frame));}
TextField* TextMovie::Find(const char* path){return asField(shim(shim(this)->clip()->FindField(path)));}
ListClip* ListMovie::Find(const char* path){return static_cast<ListClip*>(static_cast<Anim::Clip*>(shim(shim(this)->clip()->Find(path))));}
ListClip* ListMovie::Attach(const char* symbol,int depth,const char* parent){
    return static_cast<ListClip*>(static_cast<Anim::Clip*>(shim(shim(this)->movie()->Attach(symbol,depth,parent))));
}
TextField* ListClip::FindText(const char* path){return shim(this)->FindField(path);}
ListClip* ListClip::FindClip(const char* path){return static_cast<ListClip*>(shim(this)->FindClip(path));}
void ListClip::SetMatrix(const AcMatrix* matrix){shim(this)->SetMatrix(matrix);}
void TextField::SetText(const char* text){
    if(auto* field=dynamic_cast<anim::EditField*>(inside(this)))field->SetText(text);
}
AcMatrix::AcMatrix(){memset(m,0,sizeof m);m[0][0]=m[1][1]=m[2][2]=m[3][3]=1;}
AcMatrix& AcMatrix::operator=(const AcMatrix& other){memcpy(m,other.m,sizeof m);return *this;}
AcMatrix Translation(float x,float y,float z){AcMatrix out;out.m[3][0]=x;out.m[3][1]=y;out.m[3][2]=z;return out;}
MovieMatrix MovieTranslation(float x,float y,float z){
    MovieMatrix out;
    const AcMatrix from=Translation(x,y,z);
    memcpy(out.m,from.m,sizeof out.m);
    return out;
}

ShownClip* ShownMovie::Find(const char* path){return reinterpret_cast<ShownClip*>(static_cast<Anim::Movie*>(shim(shim(this)->clip()->Find(path))));}
ShownClip* ShownMovie::Attach(const char* symbol,int depth,const char* parent){
    return reinterpret_cast<ShownClip*>(static_cast<Anim::Movie*>(shim(shim(this)->movie()->Attach(symbol,depth,parent))));
}
ClipColor::ClipColor():alpha(1),changes(0){memset(unknown00,0,sizeof unknown00);memset(unknown20,0,sizeof unknown20);}
ClipColor::~ClipColor(){}
ClipMatrix& ClipMatrix::operator=(const ClipMatrix& other){memcpy(this,&other,sizeof *this);return *this;}
ClipMatrix MoveMatrix(float x,float y,float z){
    alignas(ClipMatrix) char room[sizeof(ClipMatrix)];
    const AcMatrix from=Translation(x,y,z);
    static_assert(sizeof from.m==sizeof room);
    memcpy(room,from.m,sizeof room);
    return *reinterpret_cast<ClipMatrix*>(room);
}
// ---- counted references
MoviePtr::MoviePtr(Anim::Movie* m){movie=m;if(movie)movie->AddRef();}
MovieRef::MovieRef(Anim::Movie* m){movie=m;if(movie)movie->AddRef();}
MovieRef::~MovieRef(){}
bool MoviePtr::Valid(){return movie!=nullptr;}
Anim::Movie* MoviePtr::Get()const{return movie;}
TextFieldPtr::TextFieldPtr()throw():field(nullptr){}
TextFieldPtr::~TextFieldPtr(){if(field)field->Release();}
TextField* TextFieldPtr::Get(){return field;}
bool TextFieldPtr::Valid(){return field!=nullptr;}

// ---- cache and player. There is one of each, the handles are only counted in the original.
bool MovieCache::Request(const char* rvb,const char* mtx){flow::start();return flow::cache->Request(rvb,mtx);}
namespace flow {
/** Waits until all movies that were asked for are loaded. For `--fast`, where frames run faster than the disk. */
void finishMovies();
void finishMovies(){if(cache)cache->Wait();}
}
bool MovieCache::StartLoading(){flow::start();return flow::cache->StartLoading();}
bool MovieCache::Loaded(){flow::start();return flow::cache->Loaded();}
MoviePtr MovieCache::Make(const char* rvb){
    flow::start();
    MoviePtr out;
    auto made=flow::cache->Make(rvb);
    if(!made){flow::note("Cannot open %s: %s",rvb,flow::cache->error().c_str());return out;}
#ifdef PC_EDITION
    pc::menuMovieNamed(made.get(),rvb);
#endif
    out.movie=shim(static_cast<anim::Instance*>(made.get()));
    out.movie->AddRef();
    return out;
}
int MovieCache::Drop(const char* rvb){flow::start();return flow::cache->Drop(rvb);}
int MoviePlayer::AddHandler(Anim::IFrameLabelHandler* handler){
    auto& l=flow::listeners[handler];
    if(l)return 0;
    l=std::make_unique<flow::Listener>();
    l->to=handler;
    return flow::player.AddHandler(l.get());
}
int MoviePlayer::RemoveHandler(Anim::IFrameLabelHandler* handler){
    const auto at=flow::listeners.find(handler);
    if(at==flow::listeners.end())return 0;
    flow::player.RemoveHandler(at->second.get());
    flow::gone.push_back(std::move(at->second));
    flow::listeners.erase(at);
    return 1;
}
void MoviePlayerFull::SetRenderer(MovieRenderer*){}
void MoviePlayerFull::SetUnknown(int){}
/** The one player, for every handle. */
static MoviePlayerFull onlyPlayer;
/** The one cache, for every handle. */
static MovieCacheFull onlyCache;
MoviePlayerPtr::MoviePlayerPtr():player(nullptr){}
MoviePlayerPtr::~MoviePlayerPtr(){}
MoviePlayerPtr& MoviePlayerPtr::operator=(const MoviePlayerPtr& other){player=other.player;return *this;}
MoviePlayerFull* MoviePlayerPtr::Make(){return player=&onlyPlayer;}
MoviePlayerFull* MoviePlayerPtr::Get(){return &onlyPlayer;}
MovieRendererPtr::MovieRendererPtr():renderer(nullptr){}
MovieRendererPtr::~MovieRendererPtr(){}
MovieRendererPtr& MovieRendererPtr::operator=(const MovieRendererPtr& other){renderer=other.renderer;return *this;}
MovieRenderer* MovieRendererPtr::Get(){return renderer;}
MovieFactory::MovieFactory(){}
MovieFactory::~MovieFactory(){}
void MovieFactory::Unknown04(){}
void MovieFactory::Unknown08(){}
void MovieFactory::Unknown0C(){}
void MovieFactory::Unknown10(){}
MovieRendererPtr MovieFactory::Renderer(){return {};}
void MovieCacheFull::SetRenderer(MovieRenderer*){}
void MovieCacheFull::SetFactory(MovieFactory*){}
MovieCacheOwner::MovieCacheOwner():cache(nullptr){}
MovieCacheOwner::~MovieCacheOwner(){}
MovieCacheFull* MovieCacheOwner::Make(){return cache=&onlyCache;}
MovieCacheFull* MovieCacheOwner::Get(){return &onlyCache;}
MovieCache* MovieCachePtr::Get(){return &onlyCache;}
// The same object under its two names.
MovieSystem* Movies()throw(){return reinterpret_cast<MovieSystem*>(MovieManager());}
bool MovieSystem::AddHandler(Anim::IFrameLabelHandler* handler){return onlyPlayer.AddHandler(handler);}
int MovieSystem::RemoveHandler(Anim::IFrameLabelHandler* handler){return onlyPlayer.RemoveHandler(handler);}
void MovieSystem::Draw(MoviePtr movie,float depth,int unknown){
    reinterpret_cast<CMovieManager*>(this)->Draw(movie,depth,reinterpret_cast<Texture*>(unknown));
}
MovieDraw::MovieDraw():target(nullptr),unknown10(0){}

// ---- clips the game holds on to, and hooks around a clip
class ShownClip;
/** Counted reference to a clip, as in `nameentry.cpp` of the game. */
class ClipRef {
public:
    /** Holds nothing. The number means nothing. */
    ClipRef(int);
    /** Does nothing. Only called at the end of the program, when the movies are gone. */
    ~ClipRef();
    /**
     * Holds another clip and lets go of the old one.
     * @param newClip  The clip, or NULL.
     * @return This object.
     */
    ClipRef& operator=(ShownClip* newClip);
    /** Lets go of the clip. The number means nothing. Gives this object. */
    ClipRef& Clear(int);
    /** The clip, or NULL. */
    ShownClip* Get();
    ShownClip* clip;               ///< The clip, or NULL.
};
/**
 * A clip of the game by the type that has the counter.
 * @param p  A stand-in, whatever type the game gives it.
 * @return The same object.
 */
static Anim::Movie* heldClip(void* p){return static_cast<Anim::Movie*>(p);}
ClipRef::ClipRef(int):clip(nullptr){}
ClipRef::~ClipRef(){}
ClipRef& ClipRef::operator=(ShownClip* newClip){
    if(newClip)heldClip(newClip)->AddRef();
    if(clip)heldClip(clip)->Release();
    clip=newClip;
    return *this;
}
ClipRef& ClipRef::Clear(int){return *this=nullptr;}
ShownClip* ClipRef::Get(){return clip;}
HookRef::HookRef(Anim::Clip* newClip):clip(reinterpret_cast<Anim::HookedClip*>(newClip)){}
HookRef::~HookRef(){}
Anim::HookedClip* HookRef::Get(){return clip;}
bool HookRef::Valid(){return clip!=nullptr;}
namespace {
/**
 * Passes the calls around a clip on to a hook of the game. Only what the game's hooks use is passed: `OnDraw()` and
 * `OnDrop()`.
 */
struct Hooked final:anim::IEventHandler {
    Anim::IEventHandler* to;       ///< The game's hook. It deletes itself in `OnDrop()`.
    /**
     * Wraps a hook.
     * @param handler  The game's hook.
     */
    explicit Hooked(Anim::IEventHandler* handler):to(handler){}
    /** Tells the hook that its clip goes away. */
    ~Hooked()override{to->OnDrop(nullptr);}
    /**
     * Called by our player after the clip was drawn. Lets the game draw at its place.
     * @param i   The clip.
     * @param at  Its place and color.
     */
    void End(anim::Instance* i,const anim::HookContext& at)override{
        const float matrix[16]={at.matrix.a,at.matrix.b,0,0,at.matrix.c,at.matrix.d,0,0,0,0,1,0,at.matrix.tx,at.matrix.ty,0,1};
        const float color[16]={at.color.mul[2],at.color.add[2],0,0,at.color.mul[1],at.color.add[1],0,0,at.color.mul[0],at.color.add[0],0,0,
                               at.color.mul[3],at.color.add[3],0,0};
        const Anim::DrawPlace place={matrix,color,nullptr};
        flow::defaultStates();
#ifdef PC_EDITION
        pc::menuHook(true);
        to->OnDraw(shim(i),&place);
        pc::menuHook(false);
#else
        to->OnDraw(shim(i),&place);
#endif
    }
};
}
void Anim::HookedClip::SetEventHandler(IEventHandler* handler){
    if(!this){handler->OnDrop(nullptr);return;}
    auto* place=shim(static_cast<const void*>(reinterpret_cast<Anim::Movie*>(this)));
    place->icon=std::make_unique<Hooked>(handler);
    place->self->SetEventHandler(place->icon.get());
}
