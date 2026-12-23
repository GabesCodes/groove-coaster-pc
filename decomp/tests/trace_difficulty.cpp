/**
 * @file
 * Whole visits to the difficulty screen, `decomp/src/difficulty.cpp`, with fakes for everything around it.
 * `test_select.py` compares them with the original.
 *
 * `trace_difficulty <first> <count> [1]` prints a sum of what every step did, or all of it.
 * The game's functions defined here are fakes: they log what they are asked for, or answer with Ask().
 */
#include "../src/difficulty.cpp"
#include "select_fakes.hpp"

// ---- what only this screen asks for
AcMatrix::AcMatrix() {}
AcMatrix& AcMatrix::operator=(const AcMatrix& other) { memcpy(m, other.m, sizeof(m)); return *this; }
AcMatrix Translation(float x, float y, float z)
{
    AcMatrix r;
    memset(&r, 0, sizeof(r));
    r.m[0][0] = x;
    r.m[0][1] = y;
    r.m[0][2] = z;
    return r;
}
TextField* ListClip::FindText(const char* path) { return (TextField*)ClipFind((Fake*)this, 0, path); }
ListClip* ListClip::FindClip(const char* path) { return (ListClip*)ClipFind((Fake*)this, 0, path); }
void ListClip::SetMatrix(const AcMatrix* matrix) { ClipMatrixSet((Fake*)this, 0, matrix->m[0]); }
void TextField::SetText(const char* text) { Do("%s text '%s'", ((Fake*)this)->name, text); }
ListClip* ListMovie::Find(const char* path) { return (ListClip*)FindInMovie(path); }
ListClip* ListMovie::Attach(const char* library, int depth, const char* parent) { return (ListClip*)AttachToMovie(library, depth, parent); }
/** The original's screen: 720 wide. */
float ScreenRight() { return 720.0f; }
/** The original's screen: 1280 high. */
float ScreenBottom() { return 1280.0f; }
NavigatorWindow* Talker() { return One<NavigatorWindow>(); }
void NavigatorWindow::Open(bool now) { Do("Talker open %d", now); }
void NavigatorWindow::Close() { Do("Talker close"); }
LinkChoices* LinkedMachines() { return One<LinkChoices>(); }
int LinkChoices::Role() { return Ask("Role") % 4 == 0; }
int LinkChoices::Send(int difficulty, int item) { return Do("Send %d %d", difficulty, item); }
void ConvertText(const char* text, int, char* to, int size) { strcpy_s(to, size, text); }
Texture::Texture() {}
Texture::~Texture() {}
CSelectMusicInformation::CSelectMusicInformation() {}
CSelectMusicInformation::~CSelectMusicInformation() {}
bool CSelectMusicInformation::Load(SongData* song) { Do("picture %d", song->id); return true; }
/** How often the pictures were asked whether they are loaded. Makes each answer a new one. */
static int asked;
bool CSelectMusicInformation::Loaded() { return Ask("loaded %d", asked++) % 3 == 0; }
void CSelectMusicInformation::Draw(IDirect3DDevice9*, int part, float x, float y, float sx, float sy, float alpha, bool dark)
{
    Do("part %d %08x %08x %08x %08x %08x %d", part, Bits(x), Bits(y), Bits(sx), Bits(sy), Bits(alpha), dark);
}
IDirect3DDevice9* GetDevice() { return NULL; }
void BeginSongPicture(IDirect3DDevice9*) { Do("begin picture"); }
void EndSongPicture(IDirect3DDevice9*) { Do("end picture"); }
void Begin2D() { Do("begin 2D"); }
void End2D() { Do("end 2D"); }
void DrawItem(int id, float x, float y, int kind, float a, float b) { Do("item %d %08x %08x %d %08x %08x", id, Bits(x), Bits(y), kind, Bits(a), Bits(b)); }
CAuditionGameSE::CAuditionGameSE() {}
CAuditionGameSE::~CAuditionGameSE() {}
void CAuditionGameSE::Update() { Do("audition"); }
void CAuditionGameSE::Start(int sound) { Do("audition %d", sound); }
unsigned CNesysCommTask::BestChain(int song, int chart) { return Ask("BestChain %d %d", song, chart) % 2000; }
bool CNesysCommTask::UseGoods(int id) { return Do("UseGoods %d", id) % 2; }
void CNesysCommTask::GiveGoods(int id, int count) { Do("GiveGoods %d %d", id, count); }
int CNesysCommTask::SongSkin(int song) { return Ask("SongSkin %d", song) % 40; }
int CNesysCommTask::SoundId() { return Ask("SoundId") % 60; }
/** Fills a list of owned items, skins or sounds, `most` or 3 entries at most. `step` leaves gaps between the ids. */
static void FillOwned(std::vector<OwnedChoice>* list, const char* what, int most, int step)
{
    int count = Ask("%s size", what) % 3 == 0 ? 1 + Ask("%s size", what) / 3 % 3 : 1 + Ask("%s size", what) / 3 % most;
    list->clear();
    for (int i = 0; i < count; i++) {
        OwnedChoice c;
        memset(&c, 0, sizeof(c));
        c.id = step == 1 ? i : i * step + Ask("%s %d", what, i) % step;
        c.count = Ask("%s count %d", what, i) % 3;
        c.isNew = Ask("%s new %d", what, i) % 3 == 0;
        list->push_back(c);
    }
}
void CNesysCommTask::ListGoods(std::vector<OwnedChoice>* list) { FillOwned(list, "goods", 22, 1); }
void CNesysCommTask::ListSkins(std::vector<OwnedChoice>* list) { FillOwned(list, "skins", 30, 2); }
void CNesysCommTask::ListSounds(std::vector<OwnedChoice>* list) { FillOwned(list, "sounds", 40, 3); }
/** A text that names itself, such as `goods 5`. It stays valid until the program ends. */
static char* Text(const char* what, int id)
{
    static std::map<std::string, std::string> all;
    char name[60];
    sprintf(name, "%s %d", what, id);
    std::string& t = all[name];
    t = name;
    return (char*)t.c_str();
}
GoodsData* CTuneGameParamManager::Goods(int id)
{
    static GoodsData d;
    d.id = id;
    d.text08 = Text("goods", id);
    d.note = Text("goods note", id);
    return &d;
}
SkinData* CTuneGameParamManager::Skin(int id)
{
    static SkinData d;
    d.id = id;
    d.text08 = Text("skin", id);
    d.note = Text("skin note", id);
    return &d;
}
SoundSetData* CTuneGameParamManager::SoundSet(int id)
{
    static SoundSetData d;
    d.id = id;
    d.files[0] = Text("sound", id);
    d.files[1] = Text("sound first", id);
    d.files[2] = Ask("two lines %d", id) % 2 ? Text("sound second", id) : (char*)"";
    d.note = Text("sound note", id);
    return &d;
}
void CSeqTaskBase::OnFrameLabel(Anim::Instance*, Anim::Frame* frame) { Do("label"); }
/** Fake for a clip's function that returns its movie. */
static void* __fastcall RootOf(void*) { return MOVIE; }

/** Logs every variable of the screen and what it has written into the game's data. */
static void State()
{
    CGameData* g = Options();
    Do("= tab %d, %d %d %d %d, chosen %d %d %d, first %d %d %d, buying %d %d %d%d%d%d, open %d%d%d%d, %08x %d%d%d%d %d%d%d%d, %d %d %d %d %d", tab,
       cursor[0], cursor[1], cursor[2], cursor[3], chosenItem, chosenSkin, chosenSound, firstItem, firstSkin, firstSound, buying, buyCursor,
       affordable[0], affordable[1], affordable[2], affordable[3], open[0], open[1], open[2], open[3], Bits(timeLeft), timeUp, finished, goBack,
       moving, showSounds, showSkins, showItems, showChoices, g->difficulty, g->itemMode, g->skinId, g->soundId, g->unknownD24);
    std::string line = "goods";
    for (auto& c : goods) {
        line += " " + std::to_string(c.id) + ":" + std::to_string(c.count);
    }
    out += line + "\n";
}

/** Runs each case from loading to leaving the screen, for 400 frames at most. */
int main(int count, char** arguments)
{
    int first = count > 1 ? atoi(arguments[1]) : 0, last = first + (count > 2 ? atoi(arguments[2]) : 100);
    talk = count > 3;
    setvbuf(stdout, NULL, talk ? _IONBF : _IOFBF, 1 << 16);
    MakeTables();
    clipTable[0xB4 / 4] = (void*)RootOf;
    CSeq_Base* script = One<CSeq_Base>();
    static void* timePanel[1] = { timeTable };
    static char frame[64];
    static const char* const labels[2][4] = { { "tg_mode_fi", "tg_item_fi", "tg_skin_fi", "tg_adlib_fi" },
                                              { "tg_mode_decision", "tg_item_dec", "tg_skin_dec", "tg_adlib_dec" } };
    static const char* const more[3] = { "tg_buyw_open", "tg_decision", "tg_buyw_close" };
    for (number = first; (int)number < last; number++) {
        printf("case %u\n", number);
        out.clear();
        clips.clear();
        asked = tick = 0;
        MakeCatalog(5, false);
        Rule()->alternate = Ask("alternate") % 8 == 0;
        *(void**)&Common2D()->time = timePanel;
        CGameData* game = Options();
        game->navigatorId = Ask("navigator") % 5;
        game->stageId = catalog[Ask("stage") % catalog.size()].id;
        game->difficulty = Ask("difficulty") % 4;
        game->unknownCE4 = Ask("opened") % 3 == 0 ? Ask("opened") / 3 % 16 : 0;
        game->itemMode = game->skinId = game->soundId = -1;
        game->coinsBefore = Ask("coins") % 4 * 1500;
        game->unknownD1C = Ask("coins earned") % 3 * 200;
        game->unknownD24 = 0;
        audition = One<CAuditionGameSE>();
        showChoices = showItems = showSkins = showSounds = false;
        timeLeft = 0.0f;
        LoadPicture(script);
        while (!SetupScreen(script)) {
        }
        State();
        Step("setup");
        Start(script);
        State();
        Step("start");
        for (int frames = 0; frames < 400; frames++) {
            tick++;
            int over = Choose(script);
            if (tick % 10 == 0) {
                DrawIcons();
            }
            unsigned label = Ask("label %d", tick) % 6;
            if (moving && label < 5) {
                *(const char**)(frame + 0x1C) = label < 2 ? labels[label][tab] : more[label - 2];
                ((CDifficultyTask*)One<char[sizeof(CDifficultyTask)]>())->CDifficultyTask::OnFrameLabel((Anim::Instance*)ClipOf("label"), (Anim::Frame*)frame);
            }
            State();
            Step("choose");
            if (over) {
                break;
            }
        }
        Finish(script);
        State();
        Step("finish");
    }
    return 0;
}
