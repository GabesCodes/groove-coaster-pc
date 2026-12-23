/**
 * @file
 * Reads settings from made-up texts with the decompiled loaders and writes every field they fill. `test_settings.py`
 * compares that with the original's.
 *
 * `trace_settings <cases> <out>`. No settings file is opened, the test hands over the texts.
 */
/** Sends the decompiled code's question for a file to TestFileExists(). */
#define gameFileExists TestFileExists
#include "../src/config.cpp"
#include "../src/gamedata.cpp"
#include <string>
#undef gameFileExists

static std::string current;        ///< Text of the settings file in the running case.
/** Number of the running case. It decides which avatars and titles the player owns. */
static int seed;
/** Takes the place of the port's gameFileExists(). Every file exists. */
int TestFileExists(const char*) { return 1; }
char* LoadFile(const char*, int* size)
{
    char* copy = new char[current.size() + 1];
    memcpy(copy, current.data(), current.size());
    copy[current.size()] = 0;
    *size = int(current.size());
    return copy;
}
unsigned long gameTime() { return 0; }
void keepDisplayOn() {}
bool CNesysCommTask::HasAvatar(int id) { return (id * 7 + seed) % 3 != 0; }
bool CNesysCommTask::HasTitle(int id) { return (id * 5 + seed) % 3 != 0; }

static FILE* out;                  ///< The file that is written.
/** Writes `n` bytes. */
static void raw(const void* p, size_t n) { fwrite(p, 1, n, out); }
/** Writes a whole number, 4 bytes. */
static void number(int v) { raw(&v, 4); }
/** Writes a list with the count the game keeps and the count of its vector. */
static void list(int count, const std::vector<int>& values)
{
    number(count);
    number(int(values.size()));
    for (int v : values) {
        number(v);
    }
}
/**
 * Cleared memory for one object of a type, always the same. The caller makes the object in it if it needs a
 * constructor.
 */
template <class T> static T* clean()
{
    alignas(16) static char memory[sizeof(T)];
    memset(memory, 0, sizeof(T));
    return (T*)memory;
}

/**
 * Reads the cases, lets the loader of each kind read its text and writes the object: 0 `system.cfg`, 1 `score.cfg`, 2
 * `debug.cfg`, 3 `expconfig.cfg`, else the trophy rewards.
 */
int main(int argc, char** argv)
{
    FILE* in = fopen(argv[1], "rb");
    out = fopen(argv[2], "wb");
    auto next = [&] { int v = 0; fread(&v, 4, 1, in); return v; };
    auto string = [&] { std::string s(size_t(next()), 0); fread(s.data(), 1, s.size(), in); return s; };
    for (int n = next(); n-- > 0;) {
        const int kind = next();
        current = string();
        seed = next();
        const int before = next(), now = next();
        static std::string words[8];
        static char* pointers[9];
        const int count = next();
        for (int i = 0; i < count; i++) {
            words[i] = string();
            pointers[i] = words[i].data();
        }
        __argc = count;
        __argv = pointers;
        if (kind == 0) {
            auto* it = clean<JudgeConfig>();
            it->Load();
            raw(it, 0xF8);
        } else if (kind == 1) {
            auto* it = clean<DisplayConfig>();
            it->Load();
            raw(it, 0xDC);
        } else if (kind == 2) {
            auto* it = clean<TestConfig>();
            it->Load();
            raw(it, 0x80);
        } else if (kind == 3) {
            auto* it = new (clean<ExpConfig>()) ExpConfig;
            it->Load();
            raw(it, 0x23);
            number(it->difficultyThreshold);
            list(it->demoSongCount, it->demoSongs);
            list(it->avatarCount, it->avatarList);
            list(it->titleCount, it->titleList);
            list(it->navigatorCount, it->navigatorList);
            list(it->itemCount, it->itemList);
            list(it->skinCount, it->skinList);
            list(it->soundCount, it->soundList);
            number(it->forceExtraNew);
            list(it->extraCount, it->extraList);
            list(it->newCount, it->newList);
            list(it->contestCount1, it->contestSongs1);
            list(it->contestCount2, it->contestSongs2);
            list(it->contestCount3, it->contestSongs3);
            list(it->bonusCount, it->bonusSongs);
            number(it->bonusCoins);
        } else {
            Configs()->count = 0;              // read again for every case
            std::vector<TrophyReward> rewards;
            const bool any = TrophyRewards(seed % 4 ? &rewards : NULL, before, now, seed % 9 ? (Session*)&seed : NULL);
            number(any);
            number(int(rewards.size()));
            raw(rewards.data(), rewards.size() * sizeof(TrophyReward));
        }
    }
    fclose(out);
    return 0;
}
