/**
 * @file
 * Everything that song list and difficulty screen ask for, as fakes. Used by `trace_select.cpp` and
 * `trace_difficulty.cpp`.
 *
 * `test_select.py` gives the original the same ones. A question is answered from its own text and the number of the
 * case, so both sides get the same answer. An action goes into the log, which is compared step by step.
 */
#include <cstdarg>
#include <float.h>
#include <map>
#include <string>

static unsigned number;            ///< Number of the running case. It decides every answer.
static int tick;                   ///< Frames of the running screen.
static std::string out;            ///< Log of the running step.

/** The answer to a question: a number made from the text and the case. */
static unsigned Pick(const char* text)
{
    unsigned h = 2166136261u ^ number * 2654435761u;
    for (; *text; text++) {
        h = (h ^ (unsigned char)*text) * 16777619u;
    }
    h ^= h >> 15;
    h *= 0x85ebca6bu;
    return h ^ h >> 13;
}
/** Answers a question without logging it. The text is made as by `printf`. */
static unsigned Ask(const char* format, ...)
{
    char text[600];
    va_list list;
    va_start(list, format);
    vsnprintf(text, sizeof(text), format, list);
    va_end(list);
    return Pick(text);
}
/** Logs an action and answers it like a question. The text is made as by `printf`. */
static unsigned Do(const char* format, ...)
{
    char text[600];
    va_list list;
    va_start(list, format);
    vsnprintf(text, sizeof(text), format, list);
    va_end(list);
    out += text;
    out += '\n';
    return Pick(text);
}
/** The bits of a number, so that a log shows every difference. */
static unsigned Bits(float v) { unsigned b; memcpy(&b, &v, 4); return b; }

/** Cleared memory for the only object of a type. No constructor runs. */
template <class T> static T* One()
{
    alignas(16) static char memory[sizeof(T)];
    return (T*)memory;
}
/** Fake for the port's clock. */
unsigned long gameTime() { return 0; }
/** Fake: no file exists. */
int gameFileExists(const char*) { return 0; }
/** Fake: does nothing. */
void keepDisplayOn() {}
/** Fake: starts no thread. */
uintptr_t startWorker(void*, unsigned, unsigned(__stdcall*)(void*), void*, unsigned, unsigned*) { return 0; }

// ---- clips, text fields and panels: a table of functions and a name
/** A clip, text field or panel of a movie. The game calls it through its table only. */
struct Fake {
    void** table;                  ///< Its functions, `clipTable` or `timeTable`.
    char name[300];                ///< Its path in the movie.
};
/** Functions of a clip, at the places where the game expects them. MakeTables() fills it. */
static void* clipTable[90];
static void* timeTable[12];        ///< Functions of the panel with the remaining time.
static std::map<std::string, Fake*> clips; ///< All clips of a case, by path.
/** The clip with this path. The first question makes it. */
static Fake* ClipOf(const std::string& name)
{
    Fake*& c = clips[name];
    if (!c) {
        c = new Fake{ clipTable };
        strcpy_s(c->name, name.c_str());
    }
    return c;
}
/** Logs whether a clip is shown. */
static void __fastcall ClipVisible(Fake* c, void*, unsigned on) { Do("%s visible %d", c->name, (on & 0xFF) != 0); }
/** Logs a clip's opacity. */
static void __fastcall ClipSetColor(Fake* c, void*, const float* color) { Do("%s color %08x", c->name, Bits(color[7])); }
/** Finds a clip or text field inside a clip. There always is one. */
static void* __fastcall ClipFind(Fake* c, void*, const char* path) { return ClipOf(std::string(c->name) + "/" + path); }
/** Logs where a clip is put. The fakes of the screens keep x, y and z in the first three numbers of a matrix. */
static void __fastcall ClipMatrixSet(Fake* c, void*, const float* m) { Do("%s at %08x %08x %08x", c->name, Bits(m[0]), Bits(m[1]), Bits(m[2])); }
/** Logs that a clip goes to a label. It always works. */
static bool __fastcall ClipGoto(Fake* c, void*, const char* label, unsigned now) { Do("%s goto %s %d", c->name, label, (now & 0xFF) != 0); return true; }
/** Logs that the time is shown. */
static void __fastcall TimeShow(Fake*) { Do("time show"); }
/** Logs that the time is hidden. */
static void __fastcall TimeHide(Fake*) { Do("time hide"); }
/** Logs the time that is shown, in seconds, and how it sounds. */
static void __fastcall TimeSet(Fake*, void*, int seconds, unsigned sound, int loud) { Do("time %d %d %d", seconds, (sound & 0xFF) != 0, loud); }
/** Logs that the time is taken away. */
static void __fastcall TimeClear(Fake*) { Do("time clear"); }
/** Fills the tables and sets floating-point numbers to 24-bit precision, as the game's main loop does. */
static void MakeTables()
{
    unsigned word;
    _controlfp_s(&word, _PC_24, _MCW_PC);    // as the main loop of the game, see port/flow/screen.cpp
    clipTable[0xBC / 4] = (void*)ClipVisible;
    clipTable[0xC4 / 4] = (void*)ClipSetColor;
    clipTable[0xF4 / 4] = clipTable[0xF8 / 4] = (void*)ClipFind;
    clipTable[0xFC / 4] = (void*)ClipMatrixSet;
    clipTable[0x10C / 4] = (void*)ClipGoto;
    timeTable[4] = (void*)TimeShow;
    timeTable[5] = (void*)TimeHide;
    timeTable[7] = (void*)TimeSet;
    timeTable[8] = (void*)TimeClear;
}
/** The only movie. */
#define MOVIE ((Anim::Movie*)ClipOf("movie"))
Anim::Movie* CSeq_Base::Movie() { return MOVIE; }
bool Anim::Movie::Goto(const char* label) { Do("goto %s", label); return true; }
bool Anim::Movie::GotoAt(const char* clip, const char* label) { Do("goto %s %s", clip, label); return true; }
bool Anim::Movie::SetText(const char* field, const char* text) { Do("text %s '%s'", field, text); return true; }
/** Finds a clip in the movie. In one of eight cases there is none. */
static void* FindInMovie(const char* path) { return Ask("find %s", path) % 8 ? ClipOf(path) : NULL; }
/** Logs that something from the movie's library is added, and gives a clip for it. */
static void* AttachToMovie(const char* library, int depth, const char* parent)
{
    Do("attach %s %d %s", library, depth, parent);
    char name[100];
    sprintf_s(name, "%s %d", library, depth);
    return ClipOf(name);
}
MoviePtr::MoviePtr(int) : movie(NULL) {}
MoviePtr::MoviePtr(Anim::Movie* newMovie) : movie(newMovie) {}
MoviePtr::MoviePtr(const MoviePtr& other) : movie(other.movie) {}
MoviePtr::~MoviePtr() {}
Anim::Movie* MoviePtr::Get() const { return movie; }

// ---- one object of each kind
/** The buttons: one object, cleared at the start. No constructor runs. */
CInputManager* Inputs() { return One<CInputManager>(); }
/** The game's data: one object, cleared at the start. No constructor runs. */
CGameData* Options() { return One<CGameData>(); }
/** The settings of `expconfig.cfg`: one object, cleared at the start. No constructor runs. */
ExpConfig* Exp() { return One<ExpConfig>(); }
/** The operator's settings: one object, cleared at the start. No constructor runs. */
ScoreRule* Rule() { return One<ScoreRule>(); }
/** The game's tables: one object, cleared at the start. No constructor runs. */
CTuneGameParamManager* Avatars() { return One<CTuneGameParamManager>(); }
/** The clock: one object, cleared at the start. No constructor runs. */
CAppTimerSystem* AppTimer() { return One<CAppTimerSystem>(); }
/** Header, footer and timer of the menus: one object, cleared at the start. No constructor runs. */
CCommon2DTask* Common2D() { return One<CCommon2DTask>(); }
/** The player's records: one object, cleared at the start. No constructor runs. */
CNesysCommTask* CurrentSession() { return One<CNesysCommTask>(); }
/** The navigator's voice: one object, cleared at the start. No constructor runs. */
CVoiceTask* VoiceTask() { return One<CVoiceTask>(); }
/** The sounds: one object, cleared at the start. No constructor runs. */
CSoundManager* GuideVoice() { return One<CSoundManager>(); }
/** The song previews: one object, cleared at the start. No constructor runs. */
CStageBgmTask* StageBgmTask() { return One<CStageBgmTask>(); }
/** The tunnel behind the menus: one object, cleared at the start. No constructor runs. */
CCommon3DTask* Common3D() { return One<CCommon3DTask>(); }

// ---- questions
/** Length of the running frame in seconds. Some players see every frame, others let the time run out. */
static float FrameSeconds()
{
    static const float lengths[] = { 1.0f / 60, 1.0f / 60, 0.016f, 0.017f, 1.0f / 30, 0.0f, 0.1f, 0.125f };
    return Ask("slow") % 6 == 0 ? 1.7f : lengths[Ask("seconds %d", tick) % 8];
}
float CAppTimerSystem::Seconds() { return FrameSeconds(); }
/**
 * What the player holds. A direction is held for a few frames: 0 to 3 with one booster, 5 to 8 with both, 9 nothing.
 */
static int Held()
{
    int length = 1 + Ask("length") % 25, kind = Ask("held %d", tick / length) % 14;
    return kind > 9 ? (kind - 10) % 2 : kind == 4 ? 9 : kind;
}
bool CInputManager::IsAnyDown(int button, int) { int h = Held(); return h != 9 && (button < BOTH_UP ? h % 5 == button - EITHER_UP : h == button - EITHER_UP); }
bool CInputManager::IsAnyPressed(int, int) { return Ask("press %d", tick) % (3 + Ask("eager") % 60) == 0; }
bool CInputManager::IsMenuPressed(int button) { return Ask("menu %d", tick) % 5 == (unsigned)(button - EITHER_UP); }
/** Fake for the region of the cabinet, 0 to 3. */
int Region() { return Ask("Region") % 4; }
/** Takes the place of the game's comparison of texts, with plain `strcmp`. */
int CompareText(const char* a, const char* b) { return strcmp(a, b); }
/** Whether a navigator speaks in regions abroad. */
bool SpeaksAbroad(int navigator) { return Ask("SpeaksAbroad %d", navigator) % 2; }
bool CNesysCommTask::SignedIn() { return Ask("SignedIn") % 4 != 0; }
int CNesysCommTask::LevelLimit()
{
    // Never below 10, and every song of the game has a chart up to 7. With a song that has nothing to play the average is
    // not a number, and both sorts leave the list in an order of their own.
    static const int limits[] = { 15, 15, 15, 10, 10, 11, 13, 12, 14 };
    return limits[Ask("LevelLimit") % 9];
}
ExtraChart CNesysCommTask::ExtraState(unsigned song) { return (ExtraChart)(Ask("ExtraState %u", song) % 3); }
int CNesysCommTask::Badge(int song, int chart) { return Ask("Badge %d %d", song, chart) % 9; }
/** Defines one of the player's counts for a chart as a question with the answers 0 to 2. */
#define COUNT(name) unsigned CNesysCommTask::name(int song, int chart) { return Ask(#name " %d %d", song, chart) % 3; }
/** The five counts. */
COUNT(PerfectCount) COUNT(FullChainCount) COUNT(NoMissCount) COUNT(ClearCount) COUNT(PlayCount)
unsigned CNesysCommTask::BestScore(int song, int chart)
{
    static const int round[] = { 0, 0, 1000000, 990000, 950000, 300000, 300000 };
    unsigned a = Ask("BestScore %d %d", song, chart);
    return a % 3 == 0 ? round[a / 3 % 7] : a / 3 % 1000001;
}
/** Fake for an empty function of the game. */
bool IsNothing() { return false; }
/** Writes a number with its options, so that the log shows them. */
void FormatNumber(char* to, int value, bool commas, int digits) { sprintf(to, "%d/%d/%d", value, commas, digits); }
int CGameData::StageCount() { return 3 + Ask("StageCount") % 3; }
int CGameData::StagesLeft() { return Ask("StagesLeft") % 4; }

// ---- actions
void CCommon2DTask::ShowNowLoading() { Do("ShowNowLoading"); }
void CCommon2DTask::HideNowLoading() { Do("HideNowLoading"); }
void CCommon2DTask::ShowControls(int a, int b, int c, int d, bool force) { Do("ShowControls %d %d %d %d %d", a, b, c, d, force); }
void CCommon2DTask::HideControls() { Do("HideControls"); }
void CVoiceTask::Say(int group, int navigator, int scene, int line, int face, bool interrupt, int language, VoiceEnd end)
{
    Do("Say %d %d %d %d %d %d %d %d", group, navigator, scene, line, face, interrupt, language, end != NULL);
}
void CVoiceTask::Stop() { Do("Voice stop"); }
void CStageBgmTask::Stop() { Do("Bgm stop"); }
void CCommon3DTask::Open(int beat) { Do("3D open %d", beat); }
void CCommon3DTask::Close() { Do("3D close"); }
/** Takes the place of CSoundManager::Start(), which the linker needs under two names. Logs the sound. */
extern "C" bool __fastcall StartSoundFake(void*, void*, int kind, const char* name, unsigned loop, int at, unsigned, void* end)
{
    Do("Sound %d %s %d %d %d", kind, name, (loop & 0xFF) != 0, at, end != NULL);
    return true;
}
#pragma comment(linker, "/alternatename:?Start@CSoundManager@@QAE_NHPBD_NHIP6A_N0HH@Z@Z=@StartSoundFake@32")
#pragma comment(linker, "/alternatename:?Start@CSoundManager@@QAEXHPBD_NHIP6A_N0HH@Z@Z=@StartSoundFake@32")

/** Sum of a text: CRC-32, as in zlib. */
static unsigned Sum(const std::string& text)
{
    unsigned c = ~0u;
    for (unsigned char x : text) {
        c ^= x;
        for (int k = 0; k < 8; k++) {
            c = c >> 1 ^ (0xEDB88320u & (0 - (c & 1)));
        }
    }
    return ~c;
}
static bool talk;                  ///< Print the whole log and not only its sum.
/** Ends a step: prints its name with the log or its sum, and starts a new log. */
static void Step(const char* name)
{
    if (talk) {
        printf("-- %s\n%s", name, out.c_str());
    } else {
        printf("%s %08x\n", name, Sum(out));
    }
    out.clear();
}

// ---- the catalog of a case
static std::vector<SongData> catalog; ///< The songs of a case, with the rows that draw a random song if it has them.
static std::map<int, SongData*> byId; ///< The same songs by number.
/** The song with this number, or the first one if there is none. */
static SongData* SongOf(int id) { auto it = byId.find(id); return it == byId.end() ? catalog.data() : it->second; }
SongData* CTuneGameParamManager::Song(int id) { return SongOf(id); }
static char keys[1000][12],        ///< Sort texts of made-up songs. The last 26 belong to the rows that draw a song.
    tempos[1000][8];               ///< Tempos of made-up songs, as texts.
/** Fills #catalog with the songs of the game, as `test_select.py` wrote them down in `songs.txt`. */
static void ReadCatalog()
{
    static std::vector<std::string> texts;
    texts.clear();
    catalog.clear();
    byId.clear();
    FILE* f = fopen("songs.txt", "r");
    char key[300], tempo[100];
    int id, genre, a, b, c, d, kind, first;
    while (f && fscanf(f, "%d %d %d %d %d %d %d %d %299s %99s", &id, &genre, &a, &b, &c, &d, &kind, &first, key, tempo) == 10) {
        SongData s;
        memset(&s, 0, sizeof(s));
        s.id = id, s.genre = genre, s.kind = kind, s.firstInGenre = first;
        s.level[0] = a, s.level[1] = b, s.level[2] = c, s.level[3] = d;
        s.sortKey = _strdup(key[1] ? key + 1 : "");
        s.tempo = _strdup(tempo + 1);
        catalog.push_back(s);
    }
    fclose(f);
    for (auto& s : catalog) {
        byId[s.id] = &s;
    }
}
/** Fills #catalog with `count` made-up songs. With `lots`, the 26 rows that draw a song are added. */
static void MakeCatalog(int count, bool lots)
{
    // Only first letters that have a folder, like every song of the game. Another one makes a row without a song.
    static const char first[] = "059aejkpuz\xB1\xB5\xB6\xBB\xC0\xC4\xC5\xCA\xCF\xD3\xD4\xD7\xDC\xDD";
    catalog.assign(count, SongData());
    memset(catalog.data(), 0, count * sizeof(SongData));
    byId.clear();
    catalog.reserve(count + 26);
    int id = 0;
    for (int i = 0; i < count; i++) {
        SongData& s = catalog[i];
        id += 1 + (count < 400 ? Ask("gap %d", i) % 7 : 0);
        s.id = id >= 900 ? id + 100 : id;
        unsigned k = Ask("key %d", i);
        sprintf(keys[i], "%c%c%d", first[k % (sizeof(first) - 1)], first[k / 64 % (sizeof(first) - 1)], k / 5000 % 3);
        s.sortKey = keys[i];
        sprintf(tempos[i], "%u", 60 + Ask("tempo %d", i) % 200);
        s.tempo = tempos[i];
        s.genre = Ask("genre %d", i) % 8;
        s.level[0] = Ask("level %d", i) % 7;
        for (int j = 1; j < 4; j++) {
            s.level[j] = s.level[j - 1] + Ask("level %d %d", i, j) % 5;
        }
        s.kind = Ask("kind %d", i) % 3;
        s.firstInGenre = Ask("first %d", i) % 6 == 0;
        byId[s.id] = &s;
    }
    for (int i = 0; lots && i < 26; i++) {       // the rows that draw a song
        SongData s = SongData();
        memset(&s, 0, sizeof(s));
        s.id = 900 + i;
        sprintf(keys[974 + i], "R%d", i);
        s.sortKey = keys[974 + i];
        s.tempo = (char*)"0";
        s.kind = 3;
        catalog.push_back(s);
        byId[s.id] = &catalog.back();
    }
}
