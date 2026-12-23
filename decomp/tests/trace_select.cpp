/**
 * @file
 * Whole visits to the song list, `decomp/src/selectmusic.cpp`, with fakes for everything around it. `test_select.py`
 * compares them with the original.
 *
 * `trace_select <first> <count> [1]` prints a sum of what every step did, or all of it.
 * The game's functions defined here are fakes: they log what they are asked for, or answer with Ask().
 */
#include "../src/selectmusic.cpp"
#include "select_fakes.hpp"

// ---- what only this screen asks for
ClipColor::ClipColor() { memset(this, 0, sizeof(*this)); }
ClipColor::~ClipColor() {}
ClipMatrix& ClipMatrix::operator=(const ClipMatrix& other) { memcpy(m, other.m, sizeof(m)); return *this; }
ClipMatrix MoveMatrix(float x, float y, float z)
{
    ClipMatrix r;
    memset(&r, 0, sizeof(r));
    r.m[0][0] = x;
    r.m[0][1] = y;
    r.m[0][2] = z;
    return r;
}
MovieRef::MovieRef(Anim::Movie* newMovie) : MoviePtr(newMovie) {}
MovieRef::~MovieRef() {}
ShownClip* ShownMovie::Find(const char* path) { return (ShownClip*)FindInMovie(path); }
ShownClip* ShownMovie::Attach(const char* library, int depth, const char* parent) { return (ShownClip*)AttachToMovie(library, depth, parent); }
int ScreenWidth() { return 720; }
EventInfo* Event() { return One<EventInfo>(); }
NavigatorWindow* Talker() { return One<NavigatorWindow>(); }
void NavigatorWindow::Open(bool now) { Do("Talker open %d", now); }
void NavigatorWindow::Close() { Do("Talker close"); }
LinkSelect* LinkedGame() { return One<LinkSelect>(); }
int LinkSelect::DecidedSong() { return tick > 20 + (int)(Ask("decided") % 100) ? (int)(Ask("decided song") % 900) : -1; }
int LinkSelect::DecidedCharts() { return Ask("charts") % 16; }
void LinkSelect::Decide(int song, int charts, int unknown) { Do("Decide %d %d %d", song, charts, unknown); }
void CStageBgmTask::Request(int song, bool again, bool a, bool b) { Do("Bgm %d %d %d %d", song, again, a, b); }
int CNesysCommTask::KeysFor(unsigned song) { return (int)(Ask("KeysFor %u", song) % 5) - 2; }
bool CNesysCommTask::IsMusicEarly(unsigned song) { return Ask("IsMusicEarly %u", song) % 4 == 0; }
bool CNesysCommTask::IsMusicNew(unsigned song, int unused) { return Ask("IsMusicNew %u %d", song, unused) % 4 == 0; }
int CNesysCommTask::LastSorting() { return Ask("LastSorting") % 2; }
SongPlace* CNesysCommTask::LastPlace()
{
    static SongPlace place;
    place.folder = Ask("place folder") % 8;
    if (place.folder == SORT_SCORE && !SignedIn()) {       // a guest never has that tab
        place.folder = 0;
    }
    place.song = Ask("place song") % 4 ? catalog[Ask("place song") / 4 % catalog.size()].id : 0xFFFF;
    place.difficulty = Ask("place difficulty") % 4;
    return &place;
}
static std::vector<SongChoice> choices; ///< The songs the player can choose in this case.
const std::vector<SongChoice>* CNesysCommTask::Songs() { return &choices; }
static std::vector<SongRanking> rankings; ///< The hit chart in this case.
std::vector<RegionRankingRow>* CNesysCommTask::Ranking4() { return Ask("Ranking4") % 3 ? (std::vector<RegionRankingRow>*)&rankings : NULL; }
static int drawn;                  ///< How many random numbers were drawn. Makes each one a new one.
unsigned RandomNumber() { return Ask("random %d", drawn++); }

/** Logs every variable of the screen, what it has written into the game's data, and the visible rows. */
static void State()
{
    CGameData* g = Options();
    Do("= %d %d %d %d %d %08x %08x, %d %d %d %d %d %d %08x, %d %d %d %d %d %d", result, sorting, selected, openFolder, moving, Bits(moveTime),
       Bits(timeLeft), fast, fastMoves, keepSong, inFirstFolder, showScrollBar, showList, Bits(sortTime), g->stageId, g->unknownCCC,
       g->difficulty, g->unknownCD4, g->unknownCE8, g->keysEarned);
    std::string line = "visible";
    for (auto it : visible) {
        line += " " + std::to_string(it->id) + (it->isFirst ? "f" : "") + ":" + std::to_string(it->difficulty);
    }
    out += line + "\n";
}

/** Runs each case: up to three visits of 300 frames, each until a song is chosen. */
int main(int count, char** arguments)
{
    int first = count > 1 ? atoi(arguments[1]) : 0, last = first + (count > 2 ? atoi(arguments[2]) : 100);
    talk = count > 3;
    setvbuf(stdout, NULL, talk ? _IONBF : _IOFBF, 1 << 16);
    MakeTables();
    CSeq_Base* script = One<CSeq_Base>();
    static void* timePanel[1] = { timeTable };
    static const int sizes[] = { 1, 2, 3, 5, 9, 14, 20, 33, 60, 120 };
    for (number = first; (int)number < last; number++) {
        printf("case %u\n", number);
        out.clear();
        clips.clear();
        if (number % 20 == 19) {
            ReadCatalog();
        } else MakeCatalog(sizes[Ask("songs") % 10], true);
        CTuneGameParamManager* params = Avatars();
        params->songs = catalog.data();
        params->songCount = (int)catalog.size();
        params->lastSong = 2000;
        choices.clear();
        for (auto& s : catalog) {
            if (s.kind != 3 && (choices.empty() || (catalog.size() > 400 ? Ask("owned %d", s.id) % 8 == 0 : Ask("owned %d", s.id) % 5 != 0))) {
                SongChoice c = { s.id };
                c.isNew = Ask("new %d", s.id) % 5 == 0 && Ask("news") % 2;
                c.isPushed = Ask("pushed %d", s.id) % 5 == 0 && Ask("pushes") % 2;
                c.isMarked = Ask("marked %d", s.id) % 5 == 0 && Ask("marks") % 2;
                choices.push_back(c);
            }
        }
        rankings.assign(Ask("rankings") % 14, SongRanking());
        for (size_t i = 0; i < rankings.size(); i++) {
            rankings[i].song = catalog[Ask("ranking %d", (int)i) % catalog.size()].id;
        }
        ExpConfig* exp = Exp();
        memset(exp, 0, 0x20);
        exp->noRecommendFolder = Ask("noRecommendFolder") % 5 == 0;
        exp->noRecommendIcon = Ask("noRecommendIcon") % 5 == 0;
        exp->noFolderJacket = Ask("noFolderJacket") % 5 == 0;
        Rule()->alternate = Ask("alternate") % 8 == 0;
        *(void**)&Common2D()->time = timePanel;
        CGameData* game = Options();
        game->online = Ask("online") % 2 != 0;
        game->controllers = Ask("controllers") % 8 == 0 ? 1 + Ask("controllers") / 8 % 4 : 0;
        game->navigatorId = Ask("navigator") % 5;
        game->stageId = game->unknownCCC = game->difficulty = game->unknownCD4 = game->unknownCE8 = -1;
        game->keysEarned = 0;
        game->localPlayer = Ask("player") % 4;
        for (int i = 0; i < 4; i++) {
            game->unknownCEC[i] = catalog[Ask("wish %d", i) % catalog.size()].id;
        }
        EventInfo* event = Event();
        event->songCount = 1 + Ask("event songs") % 6;
        for (int i = 0; i < event->songCount; i++) {
            event->songs[i] = catalog[Ask("event song %d", i) % catalog.size()].id;
        }
        ClearDrawn();
        drawn = 0;
        timeLeft = 0.0f;
        int visits = catalog.size() > 400 ? 1 : 3;
        tick = 0;
        bool stuck = false;
        for (int visit = 0; visit < visits && !stuck; visit++) {
            // As in Init, then Load without the pictures.
            loadStep = 0;
            showList = showChosen = fast = false;
            moving = MOVE_NONE;
            moveTime = 0.0f;
            fastMoves = 0;
            sortTime = -1.0f;
            repeat.Reset();
            Load(script);
            Load(script);
            BuildRows(&songRows, CurrentSession(), HasAllSongs(0) == 0);
            std::string line;
            for (auto& r : songRows) {
                Do("%d %d %d%d%d%d %d%d%d%d %08x", r.song->id, r.place, r.playable[0], r.playable[1], r.playable[2], r.playable[3], r.isNew,
                   r.isPushed, r.isMarked, r.isFirst, r.average != r.average ? 0x7FC00000 : Bits(r.average));
            }
            Step("rows");
            for (int i = 0; i < SORT_COUNT; i++) {
                lists[i].clear();
                if (hasTab[i]) {
                    BuildList(songRows, &lists[i], HasAllSongs(0) == 0, i, Exp()->noRecommendFolder);
                }
                line = "";
                for (auto& r : lists[i]) {
                    line += std::to_string(r.id) + ":" + std::to_string(r.difficulty) + (r.isFirst ? "f " : " ");
                }
                out += line + "\n";
                char name[20];
                sprintf(name, "list %d", i);
                Step(name);
                stuck |= hasTab[i] && line.find("5000") == std::string::npos && line.find("5001") == std::string::npos;
            }
            if (stuck) {           // the original waits for ever for a row in such a tab
                break;
            }
            loadStep = 7;
            Load(script);
            State();
            Step("load");
            ShowList(script);
            Greet(script);
            State();
            Step("greet");
            for (int frames = 0; frames < 300; frames++) {
                tick++;
                int over = Browse(script);
                State();
                Step("browse");
                if (!over) {
                    continue;
                }
                HideList(script);
                if (IsSongPicked(script)) {
                    Decide(script);
                    ShowList(script);
                    HideList(script);
                    if (!IsNotLinked(script)) {
                        SendDecision(script);
                    }
                    Leave(script);
                    State();
                    Step("decide");
                    break;
                }
                PlayFolderSound(script);
                Do("folder %d %d", IsFolderOpened(script), IsNotFirstTime(script));
                SwitchFolder(script);
                ShowList(script);
                State();
                Step("folder");
            }
            songRows.clear();
        }
    }
    return 0;
}
