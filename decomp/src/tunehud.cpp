/**
 * @file
 * The pictures of the gameplay display: loading, release, and the page that explains a song's notes before it starts.
 *
 * All functions here belong to SignSet and Picture, which `signs.h` declares. The panel itself is drawn in `panel.cpp`,
 * the signs over the path in `signs.cpp`.
 *
 * SignSet has four picture sheets, in the order of `kSheets`: 0 the panel, 1 the song's start picture, 2 the song's
 * menu picture with title and jacket, 3 the page about the notes. Places are pixels on a screen of 720 x 1280.
 */
#include <windows.h>
#include <stdio.h>
#include <shlwapi.h>
#include "signs.h"
#include "loaders.h"
#include "params.h"
#include "avatar.h"
#include "sound.h"
#include "tune.h"

/** What a player of a linked game has chosen for the song. */
struct LinkItem {
    int unknown00;                 ///< The difficulty, from LinkChoices::Send(). Not used here.
    int item;                      ///< +04 Id of the item in play. -1 or 0 for none.
};
/** One more function of LinkPlay in `tune.h`. The same object. */
struct LinkItems : LinkPlay {
    /**
     * What a player has chosen. In our program always nothing, because it plays alone.
     * @param player  Player number, from 0.
     * @return The choice. In the original NULL without a connection, or for numbers above 3.
     * @callers SignSet::Load()
     */
    // EXTERN: GC471 0x0055efc0
    LinkItem* Member(int player);
};

/** Size of the tables for the page about the notes. */
enum {
    kHelpKinds = 9                 ///< Pictures there are: tap (also for spins), critical, hold, slide, beat, scratch,
                                   ///< dual hold, slide hold, and two notes at the same time.
};

/** A place on the screen or in a picture sheet, in pixels. */
struct Spot {
    float x,                       ///< Left edge.
          y;                       ///< Upper edge.
};
/** Where each kind's picture is on sheet 3. Each has 192 x 224 pixels. The order is that of #kHelpKinds. */
// GLOBAL: GC471 0x006e8348
static const Spot kHelpFrom[kHelpKinds] = {
    {0.0f, 0.0f}, {192.0f, 0.0f}, {384.0f, 0.0f}, {576.0f, 0.0f},
    {0.0f, 224.0f}, {192.0f, 224.0f}, {384.0f, 224.0f}, {576.0f, 224.0f}, {768.0f, 224.0f},
};
/** Where the five hints are on sheet 3. Each has 592 x 110 pixels. `hint` chooses one. */
// GLOBAL: GC471 0x006e8390
static const Spot kHintFrom[5] = {{432.0f, 448.0f}, {432.0f, 558.0f}, {432.0f, 668.0f}, {432.0f, 778.0f}, {432.0f, 888.0f}};
/** Where the pictures stand on the screen. The row is the number of pictures minus 1. */
// GLOBAL: GC471 0x006e83b8
static const Spot kHelpPlaces[kHelpKinds][kHelpKinds] = {
    {{264.0f, 480.0f}},
    {{156.0f, 480.0f}, {372.0f, 480.0f}},
    {{48.0f, 480.0f}, {264.0f, 480.0f}, {480.0f, 480.0f}},
    {{48.0f, 376.0f}, {264.0f, 376.0f}, {480.0f, 376.0f}, {264.0f, 584.0f}},
    {{48.0f, 376.0f}, {264.0f, 376.0f}, {480.0f, 376.0f}, {156.0f, 584.0f}, {372.0f, 584.0f}},
    {{48.0f, 376.0f}, {264.0f, 376.0f}, {480.0f, 376.0f}, {48.0f, 584.0f}, {264.0f, 584.0f}, {480.0f, 584.0f}},
    {{48.0f, 272.0f}, {264.0f, 272.0f}, {480.0f, 272.0f}, {48.0f, 480.0f}, {264.0f, 480.0f}, {480.0f, 480.0f}, {264.0f, 688.0f}},
    {{48.0f, 272.0f}, {264.0f, 272.0f}, {480.0f, 272.0f}, {48.0f, 480.0f}, {264.0f, 480.0f}, {480.0f, 480.0f}, {156.0f, 688.0f}, {372.0f, 688.0f}},
    {{48.0f, 272.0f}, {264.0f, 272.0f}, {480.0f, 272.0f}, {48.0f, 480.0f}, {264.0f, 480.0f}, {480.0f, 480.0f}, {48.0f, 688.0f}, {264.0f, 688.0f}, {480.0f, 688.0f}},
};
/** Where the heading stands, 432 x 64 pixels, by the number of pictures minus 1. */
// GLOBAL: GC471 0x006e8640
static const Spot kHeadPlaces[kHelpKinds] = {
    {144.0f, 400.0f}, {144.0f, 400.0f}, {144.0f, 400.0f}, {144.0f, 296.0f}, {144.0f, 296.0f}, {144.0f, 296.0f},
    {144.0f, 192.0f}, {144.0f, 192.0f}, {144.0f, 192.0f},
};
/** Where the hint stands, by the number of pictures minus 1. */
// GLOBAL: GC471 0x006e8688
static const Spot kHintPlaces[kHelpKinds] = {
    {66.0f, 720.0f}, {66.0f, 720.0f}, {66.0f, 720.0f}, {66.0f, 824.0f}, {66.0f, 824.0f}, {66.0f, 824.0f},
    {66.0f, 928.0f}, {66.0f, 928.0f}, {66.0f, 928.0f},
};
/**
 * Where the small picture at each of the three chain numbers stands, 80 x 16 pixels.
 *
 * SignSet::DrawPanel() draws it from a chain of 2 on. The order is that of its chains.
 */
// GLOBAL: GC471 0x006e86e8
static const Spot kSmallPlaces[3] = {{608.0f, 480.0f}, {212.0f, 480.0f}, {378.0f, 192.0f}};
/** Files of the four sheets in Japan. `%s` is the song's SongData::art. */
// GLOBAL: GC471 0x006e8748
static const char kSheets[4][64] = {
    "data/2d_boost/game/game.dds", "data/stage/2d/%s_start.dds", "data/stage/2d/%s_menu.dds", "data/2d_boost/game/tutorial.dds",
};
/** Files of the four sheets elsewhere. A missing one is replaced by that of `kSheets`. */
// GLOBAL: GC471 0x006e8848
static const char kEnglishSheets[4][64] = {
    "data/2d_boost/game/game.dds", "data/stage/2d/eng/%s_start.dds", "data/stage/2d/eng/%s_menu.dds", "data/2d_boost/game/tutorial_eng.dds",
};
/** The hint shown on the page about the notes, 0 to 4. SignSet::Free() goes on to the next one after each song. */
// GLOBAL: GC471 0x007f24d8
static int hint;

/**
 * Moves a picture and its part of the sheet by a tenth of a pixel, against blurred edges.
 *
 * Direct3D 9 puts the centers of screen pixels and picture pixels half a pixel apart.
 * @param picture  A Picture that has been set.
 */
#define NUDGE(picture) \
    (picture).x -= 0.1f; \
    (picture).y -= 0.1f; \
    (picture).fromX += 0.1f; \
    (picture).fromY += 0.1f

// FUNCTION: GC471 0x005e0d50
void SignSet::DropHelp()
{
    if (files[3] != NULL) {
        files[3]->Unknown();
        files[3] = NULL;
    }
    sheets[3].Release();
}

// FUNCTION: GC471 0x005e0d90 ?Set@Picture@@QAEXPAVTexture@@MMMMMMMM_N@Z
void Picture::Set(Texture* newTexture, float newX, float newY, float newWidth, float newHeight,
                  float newFromX, float newFromY, float newFromWidth, float newFromHeight, bool newShown)
{
    shown = newShown;
    texture = newTexture;
    x = newX;
    y = newY;
    width = newWidth;
    height = newHeight;
    fromX = newFromX;
    fromY = newFromY;
    fromWidth = newFromWidth;
    fromHeight = newFromHeight;
}

// FUNCTION: GC471 0x005e0e00
Picture::~Picture()
{
}

// FUNCTION: GC471 0x005e0e20
Picture::Picture()
{
    shown = false;
}

// FUNCTION: GC471 0x005e0e40
void SignSet::DrawOnce()
{
    int row = 0;
    for (int i = 0; i < 4; i++) {
        if (sheets[i].Data() != NULL) {
            DrawImage(GetDevice(), &sheets[i], 32.0f, row * 32.0f, 32.0f, 32.0f, 0.0f, 0.0f, 32.0f, 32.0f, 0x02ffffff, false);
            row++;
        }
    }
    row = 0;
    if (ready.Data() != NULL) {
        DrawImage(GetDevice(), &ready, 64.0f, row * 32.0f, 32.0f, 32.0f, 0.0f, 0.0f, 32.0f, 32.0f, 0x02ffffff, false);
        row++;
    }
    row = 0;
    for (int i = 0; i < 4; i++) {
        if (names[i].Data() != NULL) {
            DrawImage(GetDevice(), &names[i], 96.0f, row * 32.0f, 32.0f, 32.0f, 0.0f, 0.0f, 32.0f, 32.0f, 0x02ffffff, false);
            row++;
        }
        if (ranks[i].Data() != NULL) {
            DrawImage(GetDevice(), &ranks[i], 96.0f, row * 32.0f, 32.0f, 32.0f, 0.0f, 0.0f, 32.0f, 32.0f, 0x02ffffff, false);
            row++;
        }
        if (marks[i].Data() != NULL) {
            DrawImage(GetDevice(), &marks[i], 96.0f, row * 32.0f, 32.0f, 32.0f, 0.0f, 0.0f, 32.0f, 32.0f, 0x02ffffff, false);
            row++;
        }
    }
}

// FUNCTION: GC471 0x005e1640 ?Set@Picture@@QAEXPAVTexture@@MMMMMM_N@Z
void Picture::Set(Texture* newTexture, float newX, float newY, float newWidth, float newHeight, float newFromX, float newFromY, bool newShown)
{
    Set(newTexture, newX, newY, newWidth, newHeight, newFromX, newFromY, newWidth, newHeight, newShown);
}

// FUNCTION: GC471 0x005e16d0
SignSet::~SignSet()
{
}

// FUNCTION: GC471 0x005e17f0
void SignSet::DrawHelp(std::vector<MarkKind>& kinds, bool& pairs)
{
    int count = 0;
    bool foundId[kHelpKinds];
    memset(foundId, 0, sizeof(foundId));
    for (int i = 0; i < (int)kinds.size(); i++) {
        if (kinds.at(i) == MARK_TAP || kinds.at(i) == MARK_MERRY) {
            if (!foundId[0]) {
                foundId[0] = true;
                count++;
            }
        } else if (kinds.at(i) == MARK_CRITICAL) {
            if (!foundId[1]) {
                foundId[1] = true;
                count++;
            }
        } else if (kinds.at(i) == MARK_HOLD) {
            if (!foundId[2]) {
                foundId[2] = true;
                count++;
            }
        } else if (kinds.at(i) == MARK_SLIDE) {
            if (!foundId[3]) {
                foundId[3] = true;
                count++;
            }
        } else if (kinds.at(i) == MARK_BEAT) {
            if (!foundId[4]) {
                foundId[4] = true;
                count++;
            }
        } else if (kinds.at(i) == MARK_SCRATCH) {
            if (!foundId[5]) {
                foundId[5] = true;
                count++;
            }
        } else if (kinds.at(i) == MARK_DUAL_HOLD) {
            if (!foundId[6]) {
                foundId[6] = true;
                count++;
            }
        } else if (kinds.at(i) == MARK_SLIDE_HOLD) {
            if (!foundId[7]) {
                foundId[7] = true;
                count++;
            }
        }
    }
    if (pairs) {
        if (!foundId[8]) {
            foundId[8] = true;
            count++;
        }
    }
    if (count > 0 && count <= kHelpKinds) {
        Picture picture;
        sheets[3].Bind(GetDevice());
        int place = 0;
        for (int i = 0; i < kHelpKinds; i++) {
            if (foundId[i]) {
                picture.Set(&sheets[3], kHelpPlaces[count - 1][place].x, kHelpPlaces[count - 1][place].y, 192.0f, 224.0f, kHelpFrom[i].x, kHelpFrom[i].y, true);
                NUDGE(picture);
                picture.Draw(GetDevice(), -1);
                place++;
            }
        }
        picture.Set(&sheets[3], kHeadPlaces[count - 1].x, kHeadPlaces[count - 1].y, 432.0f, 64.0f, 0.0f, 448.0f, true);
        NUDGE(picture);
        picture.Draw(GetDevice(), -1);
        picture.Set(&sheets[3], kHintPlaces[count - 1].x, kHintPlaces[count - 1].y, 592.0f, 110.0f, kHintFrom[hint].x, kHintFrom[hint].y, true);
        NUDGE(picture);
        picture.Draw(GetDevice(), -1);
        sheets[3].Unbind(GetDevice());
    }
}

// FUNCTION: GC471 0x005e1c70
void SignSet::Zero()
{
    loading = 0;
    for (int i = 0; i < 4; i++) {
        files[i] = NULL;
    }
    chainMemory.clear();
    chainMemory.resize(3);
    for (unsigned i = 0; i < chainMemory.size(); i++) {
        chainMemory[i].flash = 0;
        chainMemory[i].count = 0;
    }
    unknown04 = 328.0f;
}

// FUNCTION: GC471 0x005e1d40
SignSet::SignSet()
{
}

// FUNCTION: GC471 0x005e1e80
void SignSet::Free()
{
    for (int i = 0; i < 4; i++) {
        if (files[i] != NULL) {
            files[i]->Unknown();
            files[i] = NULL;
        }
        sheets[i].Release();
    }
    ready.Release();
    readyText.Drop();
    for (int i = 0; i < 4; i++) {
        marks[i].Release();
        ranks[i].Release();
        names[i].Release();
        nameTexts[i].Drop();
    }
    DropGaugeRenderer();
    Zero();
    hint = (hint + 1) % 5;
}

// Tiles the screen with a pattern and its mirror image, side by side. From level 15 on it is another pattern.
// FUNCTION: GC471 0x005e2280
void SignSet::DrawHelpBack()
{
    Picture edgeId;
    sheets[3].Bind(GetDevice());
    float fromNo = 512.0f;
    SongData* song = Avatars()->Song(Options()->stageId);
    if (song->level[Options()->difficulty] >= 15) {
        fromNo = 656.0f;
    }
    edgeId.Set(&sheets[3], 0.0f, 0.0f, 368.0f, 128.0f, 0.0f, fromNo, 368.0f, 128.0f, true);
    NUDGE(edgeId);
    while (ScreenHeight() > edgeId.y) {
        edgeId.Draw(GetDevice(), -1);
        edgeId.y += 128.0f;
    }
    edgeId.Set(&sheets[3], ScreenWidth() - 368.0f, 0.0f, 368.0f, 128.0f, 368.0f, fromNo, -368.0f, 128.0f, true);
    NUDGE(edgeId);
    while (ScreenHeight() > edgeId.y) {
        edgeId.Draw(GetDevice(), -1);
        edgeId.y += 128.0f;
    }
    sheets[3].Unbind(GetDevice());
}

// FUNCTION: GC471 0x005e4c60
bool SignSet::Load(const char* name, int difficulty)
{
    if (loading == 0) {
        char path[128];
        for (int i = 0; i < 4; i++) {
            if (Region() == 0) {
                sprintf(path, kSheets[i], name);
            } else {
                sprintf(path, kEnglishSheets[i], name);
                if (PathFileExistsA(path) != TRUE) {
                    sprintf(path, kSheets[i], name);
                }
            }
            files[i] = OpenTexture(path, &sheets[i], false);
            files[i]->Request();
        }
        loading++;
        return false;
    } else if (loading == 1) {
        int role;
        for (int i = 0; i < 4; i++) {
            if (files[i] != NULL) {
                if (!files[i]->IsLoaded()) {
                    return false;
                }
            }
        }
        for (int i = 0; i < Options()->players; i++) {
            if (ItemTexture(PlayerOf(i)->TitleId(), 7) == NULL) {
                return false;
            }
        }
        role = Link()->Role();
        if (role != 0) {
            for (int i = 0; i < Options()->players; i++) {
                int item = static_cast<LinkItems*>(Link())->Member(i)->item;
                if (item != -1 && item != 0) {
                    if (ItemTexture(item, 4) == NULL) {
                        return false;
                    }
                }
            }
        } else {
            if (Options()->itemMode != 0) {
                if (ItemTexture(Options()->itemMode, 4) == NULL) {
                    return false;
                }
            }
        }
        for (int i = 0; i < 4; i++) {
            if (files[i] != NULL) {
                files[i]->Unknown();
                files[i] = NULL;
            }
            static_cast<LoadedTexture*>(&sheets[i])->SetFilter(0);
        }
        loading++;
        return false;
    } else if (loading == 2) {
        int role;
        parts[0].Set(&sheets[0], 0.0f, 80.0f, 144.0f, 32.0f, 688.0f, 128.0f, true);
        parts[1].Set(&sheets[0], 600.0f, 80.0f, 96.0f, 32.0f, difficulty * 96.0f, 80.0f, true);
        parts[2].Set(&sheets[0], 480.0f, 125.0f, 100.0f, 16.0f, 560.0f, 16.0f, true);
        for (unsigned i = 0; i < 3; i++) {
            parts[3 + i].Set(&sheets[0], kSmallPlaces[i].x, kSmallPlaces[i].y, 80.0f, 16.0f, 464.0f, 80.0f, true);
        }
        parts[6].Set(&sheets[0], 520.0f, 176.0f, 176.0f, 16.0f, 288.0f, 80.0f, true);
        parts[7].Set(&sheets[2], 203.0f, 80.0f, 314.0f, 34.0f, 198.0f, 0.0f, true);
        parts[8].Set(&sheets[2], 520.0f, 80.0f, 196.0f, 196.0f, 1.0f, 1.0f, true);
        parts[9].Set(&sheets[0], 180.0f, 109.0f, 360.0f, 14.0f, 664.0f, 246.0f, true);
        parts[10].Set(&sheets[0], 520.0f, 193.0f, 158.0f, 18.0f, 688.0f, 160.0f, true);
        parts[11].Set(&sheets[0], 675.0f, 193.0f, 16.0f, 18.0f, 846.0f, 160.0f, true);
        parts[12].Set(&sheets[0], 675.0f, 193.0f, 16.0f, 18.0f, 862.0f, 160.0f, true);
        parts[13].Set(&sheets[0], 675.0f, 193.0f, 16.0f, 18.0f, 878.0f, 160.0f, true);
        parts[14].Set(&sheets[0], 675.0f, 193.0f, 16.0f, 18.0f, 894.0f, 160.0f, true);
        parts[15].Set(&sheets[0], 578.0f, 176.0f, 84.0f, 34.0f, 688.0f, 212.0f, true);
        parts[16].Set(&sheets[0], 578.0f, 176.0f, 84.0f, 34.0f, 772.0f, 212.0f, true);
        parts[17].Set(&sheets[0], 578.0f, 176.0f, 84.0f, 34.0f, 856.0f, 212.0f, true);
        parts[18].Set(&sheets[0], 578.0f, 176.0f, 84.0f, 34.0f, 940.0f, 212.0f, true);
        parts[19].Set(&sheets[0], 408.0f, 123.0f, 16.0f, 16.0f, 768.0f, 48.0f, true);
        for (int i = 0; i < 20; i++) {
            NUDGE(parts[i]);
        }
        readyText.Make(GameWindow(), GetDevice(), L"Player", L"InfinityFont_midiam_dot", 1, 20, 0, 1, -1, -1, 2);
        static_cast<LoadedTexture*>(&ready)->Share(readyText.Data());
        for (int i = 0; i < Options()->players; i++) {
            wchar_t wide[1024];
#ifdef PORT_FILES
            enum { room = 1024 };
#else
            enum { room = 2048 };  // twice the size of the array, as in the staff roll
#endif
            MultiByteToWideChar(kCodePage, MB_PRECOMPOSED, PlayerOf(i)->Name(), -1, wide, room);
            nameTexts[i].Make(GameWindow(), GetDevice(), wide, L"InfinityFont_midiam_dot", 1, 24, 0, 1, -1, -1, 2);
            static_cast<LoadedTexture*>(&names[i])->Share(nameTexts[i].Data());
            static_cast<LoadedTexture*>(&ranks[i])->Share(ItemTexture(PlayerOf(i)->TitleId(), 7));
        }
        role = Link()->Role();
        if (role != 0) {
            for (int i = 0; i < Options()->players; i++) {
                int item = static_cast<LinkItems*>(Link())->Member(i)->item;
                if (item != -1 && item != 0) {
                    static_cast<LoadedTexture*>(&marks[i])->Share(ItemTexture(item, 4));
                }
            }
        } else {
            if (Options()->itemMode != 0) {
                static_cast<LoadedTexture*>(&marks[Options()->localPlayer])->Share(ItemTexture(Options()->itemMode, 4));
            }
        }
        MakeGaugeRenderer();
        loading++;
    }
    return true;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x0043bef0 ??_GPicture@@UAEPAXI@Z
// FUNCTION: GC471 0x0043bf20 ??_GSignSet@@UAEPAXI@Z
