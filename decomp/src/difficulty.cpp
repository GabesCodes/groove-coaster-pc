/**
 * @file
 * The difficulty screen, see `difficulty.h`.
 *
 * It has four tabs: difficulty, item, skin and tap sounds. The player opens them with left and right, moves in the
 * list with up and down and confirms with a button. A confirmed choice leads back to the difficulties. Confirming the
 * difficulty ends the screen. When the time is up, the row under the cursor is confirmed, and then the difficulty.
 *
 * Items are used up. One that has run out can be bought with coins, in a small window on the same tab.
 */
#include <windows.h>
#include <stdio.h>
#include "difficulty.h"

#ifdef PC_EDITION
/** Seconds that a time limit loses in this frame. None at home, unless the player wants the limits. */
#define LIMIT_SECONDS() (pc::noTimeLimits() ? 0.0f : AppTimer()->Seconds())
/** Shows the clock of a time limit, if it counts. */
#define SHOW_LIMIT(common) if (!pc::noTimeLimits()) common->time->Show()
#else
/** Seconds that a time limit loses in this frame. */
#define LIMIT_SECONDS() AppTimer()->Seconds()
/** Shows the clock of a time limit. */
#define SHOW_LIMIT(common) common->time->Show()
#endif

/** Width of the screen in pixels, 720. An engine function, our program answers it itself. */
// EXTERN: GC471 0x00452fc0
float ScreenRight();
/** Height of the screen in pixels, 1280. An engine function, our program answers it itself. */
// EXTERN: GC471 0x00452fd0
float ScreenBottom();

/** The tabs of the screen, from left to right. */
enum {
    TAB_MODE,                      ///< Difficulties. The screen begins and ends here.
    TAB_ITEM,                      ///< Items.
    TAB_SKIN,                      ///< Skins. Closed for guests.
    TAB_SOUND                      ///< Tap sounds. Closed for guests.
};
/** Sizes of the lists. */
enum {
    EXTRA_CHART = 3,               ///< Number of the difficulty Extra.
    ITEM_ROWS = 7,                 ///< Most items on the screen at once.
    LIST_ROWS = 9                  ///< Most skins or tap sounds on the screen at once.
};

/** Items that can be chosen, also those that have run out. NONE is one of them, with id 0. */
// GLOBAL: GC471 0x0080cb60
static OwnedList goods;
/** The player's skins. */
// GLOBAL: GC471 0x0080cb78
static OwnedList skins;
/** The player's tap sounds. */
// GLOBAL: GC471 0x0080cb90
static OwnedList sounds;

/** The shop window for items is open. Up and down then move in it. */
// GLOBAL: GC471 0x007f119f
static bool buying;
/** Plays the tap sounds under the cursor. NULL while there is no such screen. */
// GLOBAL: GC471 0x007f11a8
static CAuditionGameSE* audition;
/** Arrows at the selected row of the tap sounds. */
// GLOBAL: GC471 0x007f11ac
static ListClip* soundArrows;
/** Clips of the rows of the tap sounds, from the top. */
// GLOBAL: GC471 0x007f11b0
static ListClip* soundRows[LIST_ROWS];
/** Rows of the tap sounds on the screen, at most #LIST_ROWS. */
// GLOBAL: GC471 0x007f11d4
static int soundsShown;
/** First of the tap sounds on the screen, a row of sounds. */
// GLOBAL: GC471 0x007f11d8
static int firstSound;
/** Confirmed tap sounds, a row of sounds. At first the ones of the player's records. */
// GLOBAL: GC471 0x007f11dc
static int chosenSound;
/** Number of tap sounds in the list. */
// GLOBAL: GC471 0x007f11e0
static int soundCount;
/** Arrows at the selected row of the skins. */
// GLOBAL: GC471 0x007f11e4
static ListClip* skinArrows;
/** Clips of the rows of the skins, from the top. */
// GLOBAL: GC471 0x007f11e8
static ListClip* skinRows[LIST_ROWS];
/** Rows of the skins on the screen, at most #LIST_ROWS. */
// GLOBAL: GC471 0x007f120c
static int skinsShown;
/** First of the skins on the screen, a row of skins. */
// GLOBAL: GC471 0x007f1210
static int firstSkin;
/** Confirmed skin, a row of skins. At first the one last used with this song. */
// GLOBAL: GC471 0x007f1214
static int chosenSkin;
/** Number of skins in the list. */
// GLOBAL: GC471 0x007f1218
static int skinCount;
/** Which choices of the shop window the player has enough coins for. The first one, to buy nothing, always is. */
// GLOBAL: GC471 0x007f121c
static bool affordable[4];
/** Choice under the cursor in the shop window, an index into kAmounts. */
// GLOBAL: GC471 0x007f1220
static int buyCursor;
/** Clip of the shop window. */
// GLOBAL: GC471 0x007f1224
static ListClip* buyWindow;
/** Arrows at the selected row of the items. */
// GLOBAL: GC471 0x007f1228
static ListClip* itemArrows;
/** Clips of the rows of the items, from the top. */
// GLOBAL: GC471 0x007f122c
static ListClip* itemRows[ITEM_ROWS];
/** Rows of the items on the screen, at most #ITEM_ROWS. */
// GLOBAL: GC471 0x007f1248
static int itemsShown;
/** First of the items on the screen, a row of goods. */
// GLOBAL: GC471 0x007f124c
static int firstItem;
/** Confirmed item, a row of goods. At first row 0. */
// GLOBAL: GC471 0x007f1250
static int chosenItem;
/** Number of items in the list. */
// GLOBAL: GC471 0x007f1254
static int itemCount;
/** Difficulties that can be chosen, 0 Simple to 3 Extra. */
// GLOBAL: GC471 0x007f1258
static bool open[4];
/** Picture sheet of the song: jacket, title, artist and source. */
// GLOBAL: GC471 0x007f125c
static CSelectMusicInformation* picture;
/** Whether the song has an Extra chart to play, an #ExtraChart. */
// GLOBAL: GC471 0x007f1260
static int extraState;
/** Row under the cursor on each tab, not yet confirmed. For the difficulties 0 Simple to 3 Extra. */
// GLOBAL: GC471 0x007f1264
static int cursor[4];
/** Open tab, #TAB_MODE to #TAB_SOUND. */
// GLOBAL: GC471 0x007f1274
static int tab;
/** Time left on the clock, in seconds. Stands still in tournament mode (ScoreRule::alternate). */
// GLOBAL: GC471 0x007f1278
static float timeLeft;
/** The clock has run out, so everything is confirmed as it stands. */
// GLOBAL: GC471 0x007f127c
static bool timeUp;
/** The difficulty is confirmed, so the screen may end. */
// GLOBAL: GC471 0x007f127d
static bool finished;
/** The animation of a decision has ended. Choose() then ends or goes back to the difficulties. */
// GLOBAL: GC471 0x007f127e
static bool goBack;
/** An animation plays. Until it ends, buttons do nothing and the clock stands still. */
// GLOBAL: GC471 0x007f127f
static bool moving;
/** DrawIcons() draws the pictures of the tap sounds. */
// GLOBAL: GC471 0x007f1280
static bool showSounds;
/** DrawIcons() draws the pictures of the skins. */
// GLOBAL: GC471 0x007f1281
static bool showSkins;
/** DrawIcons() draws the pictures of the items. */
// GLOBAL: GC471 0x007f1282
static bool showItems;
/** DrawIcons() draws the song and the confirmed choices at the top. */
// GLOBAL: GC471 0x007f1283
static bool showChoices;

/** Names of the difficulties in the movie's labels. */
// GLOBAL: GC471 0x006e3f78
static const char kModeNames[4][8] = { "simple", "normal", "hard", "extra" };
/** Names of the difficulties in the movie's clips. */
// GLOBAL: GC471 0x006e3f98
static const char kShortNames[4][8] = { "smpl", "nrml", "hard", "extra" };
/** Coins for one of each item, by item id. 0 cannot be bought. Read through PriceOf(). */
// GLOBAL: GC471 0x006e3fb8
static const int kPrices[22] = { 0, 500, 300, 500, 500, 300, 500, 300, 300, 1000, 1000, 3000, 3000, 3000, 0, 0, 300, 500, 5000, 500, 300, 0 };
/** How many items each choice of the shop window buys. 0 closes the window. */
// GLOBAL: GC471 0x006e4010
static const int kAmounts[4] = { 0, 1, 5, 10 };

// FUNCTION: GC471 0x00442060
int OwnedList::IndexOf(int id) const
{
    int index = 0;
    for (const_iterator i = begin(); i != end(); ++i, index++) {
        if (i->id == id) {
            return index;
        }
    }
    return 0;
}

/**
 * Marks the choice under the cursor in the shop window.
 * @param script  Not used.
 * @callers Decide(), MoveCursor()
 */
// FUNCTION: GC471 0x005bbc30
static void ShowBuyCursor(CSeq_Base* script)
{
    char label[32];
    memset(label, 0, 32);
    _snprintf_s(label, 32, _TRUNCATE, "jf_buy_cursor%d", buyCursor + 1);
    ListClip* clip = buyWindow->FindClip("imc_buy_cursor");
    clip->GotoFrame(label, true);
}

// FUNCTION: GC471 0x005bbcc0
int CDifficultyTask::NoChildren()
{
    if (picture != NULL && !picture->Loaded()) {
        return 0;
    }
    return CSeqTaskBase::NoChildren();
}

/**
 * Shows the arrow down if the next harder difficulty can be chosen.
 * @param script  The screen's script.
 * @callers ShowModes(), SetupScreen()
 */
// FUNCTION: GC471 0x005bbd00
static void ShowModeArrow(CSeq_Base* script)
{
    if (cursor[TAB_MODE] != 3 && open[cursor[TAB_MODE] + 1]) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_tri_set_exon/imc_tri_t_btm", "jf_tri_on");
    } else {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_tri_set_exon/imc_tri_t_btm", "jf_tri_off");
    }
}

// FUNCTION: GC471 0x005bbd60
void CDifficultyTask::Close()
{
    CSeqTaskBase::Close();
}

/**
 * Marks the difficulty under the cursor among those that can be chosen.
 * @param script  The screen's script.
 * @callers MoveCursor()
 */
// FUNCTION: GC471 0x005bbd80
static void ShowModes(CSeq_Base* script)
{
    for (int i = 0; i < 4; i++) {
        if (!open[i]) {
            continue;
        }
        char label[32];
        memset(label, 0, 32);
        _snprintf_s(label, 32, _TRUNCATE, "jf_m_%s_off", kModeNames[i]);
        script->Movie()->Goto(label);
        if (i == cursor[TAB_MODE]) {
            memset(label, 0, 32);
            _snprintf_s(label, 32, _TRUNCATE, "jf_m_%s_on", kModeNames[i]);
            script->Movie()->Goto(label);
            memset(label, 0, 32);
            _snprintf_s(label, 32, _TRUNCATE, "jf_mk_%s", kModeNames[i]);
            script->Movie()->Goto(label);
        }
    }
    ShowModeArrow(script);
}

// FUNCTION: GC471 0x005bbee0
CDifficultyTask::~CDifficultyTask()
{
}

// FUNCTION: GC471 0x005bbf10
void CDifficultyTask::Init()
{
    CSeqTaskBase::Init();
    ConfigRow* row = config->Table("MovieList")->At(0)->Row();
    ConvertText(row->Text(0), -1, movieFile, sizeof(movieFile));
    step = 0;
    showChoices = false;
    showItems = false;
    showSkins = false;
    showSounds = false;
    picture = NULL;
    audition = new CAuditionGameSE;
}

// FUNCTION: GC471 0x005bbfe0
CDifficultyTask::CDifficultyTask()
{
}

/**
 * Draws what the movie leaves room for: the song's pictures and those of items, skins and tap sounds.
 *
 * The draw list calls it for CDifficultyTask::Draw(). Guests see no skin and no tap sounds at the top.
 */
// FUNCTION: GC471 0x005bc020
static void DrawIcons()
{
    if (showChoices) {
        BeginSongPicture(GetDevice());
        picture->Draw(GetDevice(), 0, 154.0f, 216.0f, 0.5f, 0.5f, 1.0f, false);
        picture->Draw(GetDevice(), 3, 396.0f, 195.0f, 1.0f, 1.0f, 1.0f, false);
        picture->Draw(GetDevice(), 5, 407.0f, 226.0f, 1.0f, 1.0f, 1.0f, false);
        picture->Draw(GetDevice(), 6, 377.0f, 247.0f, 1.0f, 1.0f, 1.0f, false);
        EndSongPicture(GetDevice());
        Begin2D();
        DrawItem(goods.at(chosenItem).id, 272.0f, 352.0f, 4, 1.0f, 1.0f);
        if (CurrentSession()->SignedIn()) {
            DrawItem(skins.at(chosenSkin).id, 448.0f, 352.0f, 6, 1.0f, 1.0f);
            DrawItem(sounds.at(chosenSound).id, 624.0f, 352.0f, 10, 1.0f, 1.0f);
        }
        End2D();
    }
    if (showItems) {
        Begin2D();
        float height = 68.0f;
        float top = (float)(ITEM_ROWS - itemsShown) * 0.5f * height;
        for (int i = 0; i < itemsShown; i++) {
            if (firstItem + i == cursor[TAB_ITEM]) {
                DrawItem(goods.at(firstItem + i).id, 46.0f, top + 426.0f + (float)i * height + 16.0f, 4, 1.0f, 1.0f);
            } else {
                DrawItem(goods.at(firstItem + i).id, 62.0f, top + 444.0f + (float)i * height + 16.0f, 4, 1.0f, 1.0f);
            }
        }
        End2D();
    }
    if (showSkins) {
        Begin2D();
        float height = 52.0f;
        float top = (float)(LIST_ROWS - skinsShown) * 0.5f * height;
        for (int i = 0; i < skinsShown; i++) {
            if (firstSkin + i == cursor[TAB_SKIN]) {
                DrawItem(skins.at(firstSkin + i).id, 48.0f, top + 433.0f + (float)i * height + 16.0f, 6, 1.0f, 1.0f);
            } else {
                DrawItem(skins.at(firstSkin + i).id, 60.0f, top + 433.0f + (float)i * height + 16.0f, 6, 1.0f, 1.0f);
            }
        }
        End2D();
    }
    if (showSounds) {
        Begin2D();
        float height = 52.0f;
        float top = (float)(LIST_ROWS - soundsShown) * 0.5f * height;
        for (int i = 0; i < soundsShown; i++) {
            if (firstSound + i == cursor[TAB_SOUND]) {
                DrawItem(sounds.at(firstSound + i).id, 444.0f, 528.0f, 9, 1.0f, 1.0f);
                DrawItem(sounds.at(firstSound + i).id, 48.0f, top + 433.0f + (float)i * height + 16.0f, 10, 1.0f, 1.0f);
            } else {
                DrawItem(sounds.at(firstSound + i).id, 72.0f, top + 433.0f + (float)i * height + 16.0f, 10, 1.0f, 1.0f);
            }
        }
        End2D();
    }
}

/**
 * Moves the list of the tap sounds to the cursor and fills it in, with the text about the selected ones.
 * @param script  The screen's script.
 * @callers MoveCursor(), SetupScreen()
 */
// FUNCTION: GC471 0x005bc5b0
static void ShowSounds(CSeq_Base* script)
{
    if (soundCount > LIST_ROWS) {
        if (cursor[TAB_SOUND] - firstSound > 8) {
            firstSound = cursor[TAB_SOUND] - 8;
        } else if (cursor[TAB_SOUND] < firstSound) {
            firstSound = cursor[TAB_SOUND];
        }
    }
    SoundSetData* set = Avatars()->SoundSet(sounds.at(cursor[TAB_SOUND]).id);
    char text[256];
    if (*set->files[2] == 0) {                         // files 0 is the name, 1 and 2 the name in two lines
        script->Movie()->Goto("jf_adlib_1tx");
        ConvertText(set->files[0], -1, text, 256);
        script->Movie()->SetText("imc_slmode/imc_adlib/imc_adlib_tx1_text/txt_skin_tx", text);
    } else {
        script->Movie()->Goto("jf_adlib_2tx");
        char first[256];
        ConvertText(set->files[1], -1, first, 256);
        char second[256];
        ConvertText(set->files[2], -1, second, 256);
        sprintf(text, "%s\n%s", first, second);
        script->Movie()->SetText("imc_slmode/imc_adlib/imc_adlib_tx1_text/txt_skin_tx", text);
    }
    char note[256];
    ConvertText(set->note, -1, note, 256);
    script->Movie()->SetText("imc_slmode/imc_adlib/imc_adlib_tx2_text/txt_skin_tx", note);
    for (int i = 0; i < soundsShown; i++) {
        set = Avatars()->SoundSet(sounds.at(firstSound + i).id);
        TextField* field;
        if (*set->files[2] == 0) {
            ListClip* on = soundRows[i]->FindClip("imc_adlib_on/imc_adlib_name_tx");
            on->GotoFrame("jf_on_1tx", true);
            ListClip* off = soundRows[i]->FindClip("imc_adlib_off");
            off->GotoFrame("jf_off_1tx", true);
            ConvertText(set->files[0], -1, text, 256);
            field = soundRows[i]->FindText("imc_adlib_on/imc_adlib_name_tx/imc_adlib_name1_1tx_text/txt_adlib_name1_1tx");
            field->SetText(text);
            field = soundRows[i]->FindText("imc_adlib_off/imc_adlib_name2_1tx_text/txt_adlib_name2_1tx");
            field->SetText(text);
        } else {
            ListClip* on = soundRows[i]->FindClip("imc_adlib_on/imc_adlib_name_tx");
            on->GotoFrame("jf_on_2tx", true);
            ListClip* off = soundRows[i]->FindClip("imc_adlib_off");
            off->GotoFrame("jf_off_2tx", true);
            char first[256];
            ConvertText(set->files[1], -1, first, 256);
            char second[256];
            ConvertText(set->files[2], -1, second, 256);
            sprintf(text, "%s\n%s", first, second);
            field = soundRows[i]->FindText("imc_adlib_on/imc_adlib_name_tx/imc_adlib_name1_2tx_text/txt_adlib_name1_2tx");
            field->SetText(text);
            field = soundRows[i]->FindText("imc_adlib_off/imc_adlib_name2_2tx_text/txt_adlib_name2_2tx");
            field->SetText(text);
        }
        if (sounds.at(firstSound + i).isNew) {
            ListClip* sign = soundRows[i]->FindClip("imc_new");
            sign->GotoFrame("jf_new_on", true);
        } else {
            ListClip* sign = soundRows[i]->FindClip("imc_new");
            sign->GotoFrame("jf_new_off", true);
        }
        if (firstSound + i == cursor[TAB_SOUND]) {
            soundRows[i]->GotoFrame("jf_adlib_f_on", true);
            if (soundCount > 1) {
                ListClip* up = soundArrows->FindClip("imc_tri_top");
                up->GotoFrame("jf_tri_on", true);
                ListClip* down = soundArrows->FindClip("imc_tri_btm");
                down->GotoFrame("jf_tri_on", true);
            } else {
                ListClip* up = soundArrows->FindClip("imc_tri_top");
                up->GotoFrame("jf_tri_off", true);
                ListClip* down = soundArrows->FindClip("imc_tri_btm");
                down->GotoFrame("jf_tri_off", true);
            }
            AcMatrix place;
            float height = 52.0f;
            float top = (float)(LIST_ROWS - soundsShown) * 0.5f * height;
            place = Translation(200.0f, top + 406.0f + (float)i * height, 0.0f);
            soundArrows->SetMatrix(&place);
        } else {
            soundRows[i]->GotoFrame("jf_adlib_f_off", true);
        }
    }
    if (soundCount > LIST_ROWS) {
        ListClip* bar = ((ListMovie*)script->Movie())->Find("imc_slmode/imc_adlib/imc_scroll/imc_scr_bar");
        if (bar != NULL) {
            AcMatrix place;
            place = Translation(0.0f, 0.0f + (float)cursor[TAB_SOUND] / (float)(soundCount - 1) * 370.0f, 0.0f);
            bar->SetMatrix(&place);
        }
    }
}

/**
 * Moves the list of the skins to the cursor and fills it in, with picture and text of the selected one.
 * @param script  The screen's script.
 * @callers MoveCursor(), SetupScreen()
 */
// FUNCTION: GC471 0x005bce10
static void ShowSkins(CSeq_Base* script)
{
    if (skinCount > LIST_ROWS) {
        if (cursor[TAB_SKIN] - firstSkin > 8) {
            firstSkin = cursor[TAB_SKIN] - 8;
        } else if (cursor[TAB_SKIN] < firstSkin) {
            firstSkin = cursor[TAB_SKIN];
        }
    }
    SkinData* skin = Avatars()->Skin(skins.at(cursor[TAB_SKIN]).id);
    char name[256];
    ConvertText(skin->text08, -1, name, 256);
    script->Movie()->SetText("imc_slmode/imc_skin/imc_skin_frame/imc_skin_tx1_text/txt_skin_tx", name);
    char note[256];
    ConvertText(skin->note, -1, note, 256);
    script->Movie()->SetText("imc_slmode/imc_skin/imc_skin_frame/imc_skin_tx2_text/txt_skin_tx", note);
    char label[128];
    sprintf_s(label, 128, "jf_skin_s%02d", skin->id);
    script->Movie()->Goto(label);
    for (int i = 0; i < skinsShown; i++) {
        skin = Avatars()->Skin(skins.at(firstSkin + i).id);
        ConvertText(skin->text08, -1, name, 256);
        TextField* field = skinRows[i]->FindText("imc_skin_on/imc_skin_name1_text/txt_skin_name1");
        field->SetText(name);
        field = skinRows[i]->FindText("imc_skin_off/imc_skin_name2_text/txt_skin_name2");
        field->SetText(name);
        if (skins.at(firstSkin + i).isNew) {
            ListClip* sign = skinRows[i]->FindClip("imc_new");
            sign->GotoFrame("jf_new_on", true);
        } else {
            ListClip* sign = skinRows[i]->FindClip("imc_new");
            sign->GotoFrame("jf_new_off", true);
        }
        if (firstSkin + i == cursor[TAB_SKIN]) {
            skinRows[i]->GotoFrame("jf_skin_f_on", true);
            if (skinCount > 1) {
                ListClip* up = skinArrows->FindClip("imc_tri_top");
                up->GotoFrame("jf_tri_on", true);
                ListClip* down = skinArrows->FindClip("imc_tri_btm");
                down->GotoFrame("jf_tri_on", true);
            } else {
                ListClip* up = skinArrows->FindClip("imc_tri_top");
                up->GotoFrame("jf_tri_off", true);
                ListClip* down = skinArrows->FindClip("imc_tri_btm");
                down->GotoFrame("jf_tri_off", true);
            }
            AcMatrix place;
            float height = 52.0f;
            float top = (float)(LIST_ROWS - skinsShown) * 0.5f * height;
            place = Translation(200.0f, top + 406.0f + (float)i * height, 0.0f);
            skinArrows->SetMatrix(&place);
        } else {
            skinRows[i]->GotoFrame("jf_skin_f_off", true);
        }
    }
    if (skinCount > LIST_ROWS) {
        ListClip* bar = ((ListMovie*)script->Movie())->Find("imc_slmode/imc_skin/imc_scroll/imc_scr_bar");
        if (bar != NULL) {
            AcMatrix place;
            place = Translation(0.0f, 0.0f + (float)cursor[TAB_SKIN] / (float)(skinCount - 1) * 370.0f, 0.0f);
            bar->SetMatrix(&place);
        }
    }
}

// FUNCTION: GC471 0x005bd3d0
void CDifficultyTask::Draw()
{
    DrawList* list;
    Lists()->Take(&list);
    DrawCall callNo;
    callNo.draw = DrawIcons;
    AddDrawCall(list, 1400.0f, callNo);
    Lists()->Give(list);
    if (state == TASK_RUNNING) {
        Talker()->QueueDraw();
    }
    CSeqTaskBase::Draw();
}

/**
 * Opens another tab and closes the shop window.
 * @param script  The screen's script.
 * @param by      Tabs to the right, below 0 to the left.
 * @return False when there is no such tab. Guests only have the first two.
 * @callers Choose()
 */
// FUNCTION: GC471 0x005bd650
static bool ChangeTab(CSeq_Base* script, int by)
{
    CNesysCommTask* theSession = CurrentSession();
    int next = tab + by;
    int last = theSession->SignedIn() ? 3 : 1;
    if (next >= 0 && next <= last) {
        GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
        if (tab == TAB_MODE) {
            script->Movie()->Goto("jf_mode_fo");
        } else if (tab == TAB_ITEM) {
            script->Movie()->Goto("jf_item_fo");
        } else if (tab == TAB_SKIN) {
            script->Movie()->Goto("jf_skin_fo");
        } else {
            script->Movie()->Goto("jf_adlib_fo");
        }
        tab = next;
        if (tab == TAB_MODE) {
            script->Movie()->Goto("jf_mode_fi");
            script->Movie()->Goto("jf_tab_mode");
            script->Movie()->Goto("jf_tx_mode");
        } else if (tab == TAB_ITEM) {
            script->Movie()->Goto("jf_item_fi");
            script->Movie()->Goto("jf_tab_item");
            script->Movie()->Goto("jf_tx_item");
        } else if (tab == TAB_SKIN) {
            script->Movie()->Goto("jf_skin_fi");
            script->Movie()->Goto("jf_tab_skin");
            script->Movie()->Goto("jf_tx_skin");
        } else {
            script->Movie()->Goto("jf_adlib_fi");
            script->Movie()->Goto("jf_tab_adlib");
            script->Movie()->Goto("jf_tx_adlib");
        }
        for (int i = 0; i < itemsShown; i++) {
            itemRows[i]->SetVisible(false);
        }
        itemArrows->SetVisible(false);
        buyWindow->GotoFrame("jf_ini", true);
        buyWindow->SetVisible(false);
        buying = false;
        for (int i = 0; i < skinsShown; i++) {
            skinRows[i]->SetVisible(false);
        }
        skinArrows->SetVisible(false);
        for (int i = 0; i < soundsShown; i++) {
            soundRows[i]->SetVisible(false);
        }
        soundArrows->SetVisible(false);
        showItems = false;
        showSkins = false;
        showSounds = false;
    } else {
        return false;
    }
    return true;
}

/** Starts loading the song's picture sheet. Never waits. */
// FUNCTION: GC471 0x005bd9b0
static int LoadPicture(CSeq_Base* script)
{
    int id = Options()->stageId;
    SongData* song = Avatars()->Song(id);
    picture = new CSelectMusicInformation;
    picture->Load(song);
    return 1;
}

/** Coins the player has at this moment: at the start, plus won, minus spent in this game. */
#define COINS_LEFT (Options()->coinsBefore + Options()->unknownD1C - Options()->unknownD24)

/**
 * Fills in the shop window and sets affordable.
 * @param script  Not used.
 * @param item    Item id.
 * @param price   Coins for one.
 * @callers Decide()
 * @quirk Never sets affordable to false. Decide() does that before.
 */
// FUNCTION: GC471 0x005bda60
static void FillBuyWindow(CSeq_Base* script, int item, int price)
{
    char text[32];
    int number;
    char path[128];
    TextField* field;
    ListClip* clip;
    memset(text, 0, 32);
    _snprintf_s(text, 32, _TRUNCATE, "%d", price);
    field = buyWindow->FindText("imc_buy_title/imc_buy_title_text/txt_buy_title");
    field->SetText(text);
    memset(text, 0, 32);
    _snprintf_s(text, 32, _TRUNCATE, "jf_item_%02d", item);
    clip = buyWindow->FindClip("imc_buy_title");
    clip->GotoFrame(text, true);
    memset(text, 0, 32);
    _snprintf_s(text, 32, _TRUNCATE, "%d", COINS_LEFT);
    field = buyWindow->FindText("imc_buy_gc_text/txt_buy_gc");
    field->SetText(text);
    for (number = 0; number < 4; number++) {
        if (number == 0) {
            memset(path, 0, 128);
            memset(text, 0, 32);
            _snprintf_s(path, 128, _TRUNCATE, "imc_buy_select%d", number + 1);
            _snprintf_s(text, 32, _TRUNCATE, "%s", "jf_select_cancel");
            ListClip* choice = buyWindow->FindClip(path);
            choice->GotoFrame(text, true);
            affordable[number] = true;
        } else {
            memset(path, 0, 128);
            memset(text, 0, 32);
            _snprintf_s(path, 128, _TRUNCATE, "imc_buy_select%d/imc_buy_select_text_a/txt_buy_select", number + 1);
            _snprintf_s(text, 32, _TRUNCATE, "%d", kAmounts[number]);
            field = buyWindow->FindText(path);
            field->SetText(text);
            memset(path, 0, 128);
            memset(text, 0, 32);
            _snprintf_s(path, 128, _TRUNCATE, "imc_buy_select%d/imc_buy_select_text_b/txt_buy_select", number + 1);
            _snprintf_s(text, 32, _TRUNCATE, "%d", price * kAmounts[number]);
            field = buyWindow->FindText(path);
            field->SetText(text);
            memset(path, 0, 128);
            memset(text, 0, 32);
            _snprintf_s(path, 128, _TRUNCATE, "imc_buy_select%d", number + 1);
            if (price * kAmounts[number] <= COINS_LEFT) {
                _snprintf_s(text, 32, _TRUNCATE, "%s", "jf_select_price");
                affordable[number] = true;
            } else {
                _snprintf_s(text, 32, _TRUNCATE, "%s", "jf_select_no");
            }
            ListClip* choice = buyWindow->FindClip(path);
            choice->GotoFrame(text, true);
        }
    }
}

/**
 * Why a difficulty of the chosen song is closed.
 *
 * Both texts stay as they are when it is not closed.
 * @param difficulty  0 Simple to 3 Extra.
 * @param[out] label  Label of the movie that shows the reason. For a guest always that a card is needed. With a card
 *                    that the level is too high, that Extra still has to be earned, or both.
 * @param labelSize   Size of `label` in bytes.
 * @param[out] level  The level below that of the song, where the best rank is needed first. Empty if the level is not
 *                    the reason.
 * @param levelSize   Size of `level` in bytes.
 * @callers SetupScreen()
 */
// FUNCTION: GC471 0x005bdf20
static void LockReason(int difficulty, char* label, int labelSize, char* level, int levelSize)
{
    char forms[4][32] = { "jf_lock_%s_ex1", "jf_lock_%s_ex2", "jf_lock_%s_diff", "jf_lock_%s_nesica" };
    if (!CurrentSession()->SignedIn()) {
        _snprintf_s(label, labelSize, _TRUNCATE, forms[3], kModeNames[difficulty]);
        _snprintf_s(level, levelSize, _TRUNCATE, "");
        return;
    }
    if (difficulty >= 0 && difficulty <= 2) {
        if (CurrentSession()->LevelLimit() < Avatars()->Song(Options()->stageId)->level[difficulty]) {
            _snprintf_s(label, labelSize, _TRUNCATE, forms[2], kModeNames[difficulty]);
            _snprintf_s(level, levelSize, _TRUNCATE, "%d", Avatars()->Song(Options()->stageId)->level[difficulty] - 1);
        }
        return;
    }
    if (difficulty == EXTRA_CHART) {
        if (CurrentSession()->ExtraState(Options()->stageId) == EXTRA_OPEN) {
            if (CurrentSession()->LevelLimit() < Avatars()->Song(Options()->stageId)->level[difficulty]) {
                _snprintf_s(label, labelSize, _TRUNCATE, forms[2], kModeNames[difficulty]);
                _snprintf_s(level, levelSize, _TRUNCATE, "%d", Avatars()->Song(Options()->stageId)->level[difficulty] - 1);
            }
            return;
        }
        if (CurrentSession()->ExtraState(Options()->stageId) == EXTRA_LOCKED) {
            if (CurrentSession()->LevelLimit() < Avatars()->Song(Options()->stageId)->level[difficulty]) {
                _snprintf_s(label, labelSize, _TRUNCATE, forms[1], kModeNames[difficulty]);
                _snprintf_s(level, levelSize, _TRUNCATE, "%d", Avatars()->Song(Options()->stageId)->level[difficulty] - 1);
                return;
            }
            _snprintf_s(label, labelSize, _TRUNCATE, forms[0], kModeNames[difficulty]);
            _snprintf_s(level, levelSize, _TRUNCATE, "");
        }
    }
}

/**
 * Whether the player may choose a difficulty of the chosen song.
 * @param difficulty  0 Simple to 3 Extra.
 * @return True when its level is within CNesysCommTask::LevelLimit() and, for Extra, the chart has been earned.
 * @callers SetupScreen()
 */
// FUNCTION: GC471 0x005be2d0
static bool IsOpen(int difficulty)
{
    bool result = false;
#ifdef PC_EDITION
    if (pc::courseRuns()) {        // the course decides, also about a chart that the card has not earned yet: everybody has the same ones
        return difficulty == pc::courseDifficulty();
    }
    if (pc::isOwn(Options()->stageId)) {   // nothing of a custom song has to be earned
        return difficulty >= 0 && difficulty <= EXTRA_CHART && Avatars()->Song(Options()->stageId)->level[difficulty] > 0;
    }
#endif
    if (difficulty >= 0 && difficulty <= 2) {
        if (Avatars()->Song(Options()->stageId)->level[difficulty] <= CurrentSession()->LevelLimit()) {
            result = true;
        }
    } else if (difficulty == EXTRA_CHART) {
        if (CurrentSession()->ExtraState(Options()->stageId) == EXTRA_OPEN && Avatars()->Song(Options()->stageId)->level[difficulty] <= CurrentSession()->LevelLimit()) {
            result = true;
        }
    }
    return result;
}

// FUNCTION: GC471 0x005be380
void CDifficultyTask::Term()
{
    VoiceTask()->Stop();
    std::vector<OwnedChoice>().swap(goods);
    std::vector<OwnedChoice>().swap(skins);
    std::vector<OwnedChoice>().swap(sounds);
    if (audition != NULL) {
        delete audition;
        audition = NULL;
    }
    if (picture != NULL) {
        delete picture;
        picture = NULL;
    }
    VoiceTask()->SetMovie(MoviePtr(0));
    CSeqTaskBase::Term();
}

/**
 * Puts the choices into the game's options and closes navigator and background. Never waits.
 *
 * One of the item is used up, but not in tournament mode. Linked cabinets are told difficulty and item.
 */
// FUNCTION: GC471 0x005be520
static int Finish(CSeq_Base* script)
{
    CNesysCommTask* session = CurrentSession();
#ifdef PC_EDITION
    if (pc::courseSkipsSong()) {       // the player has stopped the course: no song, and nothing is used up
        Talker()->Close();
        Common3D()->Close();
        return 1;
    }
#endif
    Options()->difficulty = cursor[TAB_MODE];
    Options()->itemMode = goods.at(chosenItem).id;
    Options()->skinId = skins.at(chosenSkin).id;
    Options()->soundId = sounds.at(chosenSound).id;
    if (Rule()->alternate == 0) {
#ifdef PC_EDITION
        pc::itemTaken(Options()->itemMode);
#endif
        session->UseGoods(Options()->itemMode);
    }
    int theRole = LinkedMachines()->Role();
    if (theRole != 0) {
        LinkedMachines()->Send(Options()->difficulty, Options()->itemMode);
    }
    Talker()->Close();
    Common3D()->Close();
    return 1;
}

/** Starts the clock at 35.9 seconds and the choosing, and has the navigator explain. Never waits. */
// FUNCTION: GC471 0x005be620
static int Start(CSeq_Base* script)
{
    if (Rule()->alternate == 0) {
        timeLeft = 35.9f;
        Common2D()->time->Set((int)timeLeft, true, 5);
        SHOW_LIMIT(Common2D());
    }
    showChoices = true;
    moving = false;
    goBack = false;
    finished = false;
    timeUp = false;
    Common2D()->ShowControls(3, 1, 5, 11, false);
#ifdef PC_EDITION
    script->Movie()->GotoAt("imc_navi/imc_pc_back", pc::backHint());
    pc::showBackGuide();
#endif
    if (SpeaksAbroad(Options()->navigatorId)) {
        VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 11, 0, 0, true, -1, NULL);
        VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 11, 1, 0, false, -1, NULL);
    } else {
        VoiceTask()->Say(VOICE_SYSTEM, Options()->navigatorId, 11, 0, 0, true, -1, NULL);
    }
    return 1;
}

/**
 * Price of an item.
 * @param item  Item id, less than 22.
 * @return Coins for one. 0 when it cannot be bought, and always in tournament mode.
 * @callers Decide(), ShowItemRows()
 */
// FUNCTION: GC471 0x005be770
static int PriceOf(int item)
{
    if (Rule()->alternate != 0) {
        return 0;
    }
    return kPrices[item];
}

static void ShowItemRows(CSeq_Base* script);

/**
 * Confirms what the cursor is on and starts the animation of the decision.
 *
 * CDifficultyTask::OnFrameLabel() notes when that has ended. A difficulty ends the screen, so it also stops the clock.
 * An item that has run out opens the shop window instead. There a button buys, but the item still has to be confirmed
 * afterwards. When the time is up, an item that has run out is replaced by NONE.
 * @param script        The screen's script.
 * @param[out] refused  Set to true when nothing happened, because the item has run out and cannot be bought. Otherwise
 *                      not touched. Can be NULL.
 * @callers Choose()
 * @quirk Does nothing about a price above the player's coins. The check is there, but empty. It does not matter,
 *        because MoveCursor() steps over choices that cost too much.
 */
// FUNCTION: GC471 0x005be7a0
static void Decide(CSeq_Base* script, bool* refused)
{
    if (tab == TAB_MODE) {
        GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
        if (Rule()->alternate == 0) {
            Common2D()->time->Clear();
            Common2D()->time->Hide();
        }
        if (cursor[TAB_MODE] == 0) {
            script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_smpl/imc_m_focus", "jf_mode_decision");
        } else if (cursor[TAB_MODE] == 1) {
            script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_nrml/imc_m_focus", "jf_mode_decision");
        } else if (cursor[TAB_MODE] == 2) {
            script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_hard/imc_m_focus", "jf_mode_decision");
        } else if (cursor[TAB_MODE] == 3) {
            script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_extra/imc_m_focus", "jf_mode_decision");
        }
        Common2D()->HideControls();
        if (SpeaksAbroad(Options()->navigatorId)) {
            int line = 3;
            if (Region() == 1) {
                line = 4;
            }
            VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 11, line, 2, true, -1, NULL);
        } else {
            VoiceTask()->Say(VOICE_SYSTEM, Options()->navigatorId, 11, 1, 2, true, -1, NULL);
        }
        return;
    }
    if (tab == TAB_ITEM) {
        if (timeUp) {              // an item that is not there is replaced by none
            buyWindow->GotoFrame("jf_ini", true);
            buyWindow->SetVisible(false);
            buying = false;
            if (goods.at(cursor[tab]).id != 0 && goods.at(cursor[tab]).count == 0) {
                for (int i = 0; i < itemCount; i++) {
                    if (goods.at(i).id == 0) {
                        cursor[tab] = i;
                        break;
                    }
                }
            }
            if (itemCount > ITEM_ROWS) {
                if (cursor[TAB_ITEM] - firstItem > 6) {
                    firstItem = cursor[TAB_ITEM] - 6;
                } else if (cursor[TAB_ITEM] < firstItem) {
                    firstItem = cursor[TAB_ITEM];
                }
            }
        }
        if (buying) {
            if (buyCursor < 0 || buyCursor >= 4) {
                buyCursor = 0;
            }
            if (buyCursor != 0) {
                int itemNo = goods.at(cursor[tab]).id;
                int price = PriceOf(itemNo) * kAmounts[buyCursor];
                if (COINS_LEFT < price) {              // nothing is left in here
                }
                CurrentSession()->GiveGoods(itemNo, kAmounts[buyCursor]);
                Options()->unknownD24 += price;
                goods.at(cursor[tab]).count += kAmounts[buyCursor];
            }
            GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
            buyWindow->FindClip("imc_buy_cursor/imc_buy_cursor_anim")->GotoFrame("jf_decision", true);
        } else {
            int itemNo = goods.at(cursor[tab]).id;
            int count = goods.at(cursor[tab]).count;
            int price = PriceOf(itemNo);
            if (itemNo != 0 && count == 0) {
                if (price == 0) {
                    GuideVoice()->Start(SOUND_EFFECT, "SE_CANCEL", false, 0, 0, NULL);
                    if (refused != NULL) {
                        *refused = true;
                    }
                    return;
                }
                if (itemCount > ITEM_ROWS) {
                    script->Movie()->Goto("jf_item_scr_off");
                }
                buyCursor = 0;
                for (int i = 0; i < 4; i++) {
                    affordable[i] = false;
                }
                buyWindow->SetVisible(true);
                FillBuyWindow(script, itemNo, price);
                GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
                buying = true;
                buyWindow->GotoFrame("jf_buyw_open", true);
                ShowBuyCursor(script);
            } else {
                chosenItem = cursor[tab];
                GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
                itemRows[cursor[TAB_ITEM] - firstItem]->FindClip("imc_item_on")->GotoFrame("jf_item_dec", true);
            }
        }
        return;
    }
    if (tab == TAB_SKIN) {
        chosenSkin = cursor[tab];
        GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
        skinRows[cursor[TAB_SKIN] - firstSkin]->FindClip("imc_skin_on")->GotoFrame("jf_skin_dec", true);
        return;
    }
    chosenSound = cursor[tab];
    GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
    soundRows[cursor[TAB_SOUND] - firstSound]->FindClip("imc_adlib_on")->GotoFrame("jf_adlib_dec", true);
}

/**
 * Fills in the rows of the items: name, text, how many the player has, and whether more can be bought.
 * @param script  Not used. NULL from CDifficultyTask::OnFrameLabel().
 * @callers CDifficultyTask::OnFrameLabel(), ShowItems()
 */
// FUNCTION: GC471 0x005bee80
static void ShowItemRows(CSeq_Base* script)
{
    for (int i = 0; i < itemsShown; i++) {
        int index = firstItem + i;
        GoodsData* item = Avatars()->Goods(goods.at(index).id);
        int count = goods.at(index).count;
        char name[256];
        ConvertText(item->text08, -1, name, 256);
        TextField* field = itemRows[i]->FindText("imc_item_on/imc_item_name1_text/txt_item_name1");
        field->SetText(name);
        field = itemRows[i]->FindText("imc_item_off/imc_item_name2_text/txt_item_name2");
        field->SetText(name);
        char number[128];
        if (item->id == 0) {
            sprintf_s(number, 128, "-");
        } else {
            sprintf_s(number, 128, "%d", count);
        }
        field = itemRows[i]->FindText("imc_item_on/imc_item_hv1_text/txt_item_hv1");
        field->SetText(number);
        field = itemRows[i]->FindText("imc_item_off/imc_item_hv2_text/txt_item_hv2");
        field->SetText(number);
        char note[256];
        ConvertText(item->note, -1, note, 256);
        field = itemRows[i]->FindText("imc_item_on/imc_item_tx_text/txt_item_tx");
        field->SetText(note);
        if (goods.at(index).isNew) {
            ListClip* sign = itemRows[i]->FindClip("imc_new");
            sign->GotoFrame("jf_new_on", true);
        } else {
            ListClip* sign = itemRows[i]->FindClip("imc_new");
            sign->GotoFrame("jf_new_off", true);
        }
        if (index == cursor[TAB_ITEM]) {
            itemRows[i]->GotoFrame("jf_item_f_on", true);
            if (item->id == 0 || count > 0) {
                ListClip* buy = itemRows[i]->FindClip("imc_buy");
                buy->GotoFrame("jf_buy_off", true);
            } else if (PriceOf(item->id) == 0) {
                ListClip* buy = itemRows[i]->FindClip("imc_buy");
                buy->GotoFrame("jf_buy_off", true);
            } else if (PriceOf(item->id) <= COINS_LEFT) {
                ListClip* buy = itemRows[i]->FindClip("imc_buy");
                buy->GotoFrame("jf_buy_on1", true);
            } else {
                ListClip* buy = itemRows[i]->FindClip("imc_buy");
                buy->GotoFrame("jf_buy_on2", true);
            }
            if (itemCount > 1) {
                ListClip* up = itemArrows->FindClip("imc_tri_top");
                up->GotoFrame("jf_tri_on", true);
                ListClip* down = itemArrows->FindClip("imc_tri_btm");
                down->GotoFrame("jf_tri_on", true);
            } else {
                ListClip* up = itemArrows->FindClip("imc_tri_top");
                up->GotoFrame("jf_tri_off", true);
                ListClip* down = itemArrows->FindClip("imc_tri_btm");
                down->GotoFrame("jf_tri_off", true);
            }
            AcMatrix place;
            float height = 68.0f;
            float top = (float)(ITEM_ROWS - itemsShown) * 0.5f * height;
            place = Translation(375.0f, top + 405.0f + (float)i * height, 0.0f);
            itemArrows->SetMatrix(&place);
        } else {
            itemRows[i]->GotoFrame("jf_item_f_off", true);
            if (item->id == 0 || count > 0) {
                ListClip* back = itemRows[i]->FindClip("imc_item_off");
                back->GotoFrame("jf_basecolor_on", true);
            } else if (PriceOf(item->id) != 0) {
                ListClip* back = itemRows[i]->FindClip("imc_item_off");
                back->GotoFrame("jf_basecolor_on", true);
            } else {
                ListClip* back = itemRows[i]->FindClip("imc_item_off");
                back->GotoFrame("jf_basecolor_off", true);
            }
        }
    }
}

// FUNCTION: GC471 0x005bf5f0
void CDifficultyTask::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    if (CompareText(frame->name, "tg_mode_decision") == 0) {
        showChoices = false;
        moving = false;
        goBack = true;
        finished = true;
    } else if (CompareText(frame->name, "tg_item_dec") == 0) {
        moving = false;
        goBack = true;
    } else if (CompareText(frame->name, "tg_skin_dec") == 0) {
        moving = false;
        goBack = true;
    } else if (CompareText(frame->name, "tg_adlib_dec") == 0) {
        moving = false;
        goBack = true;
    } else if (CompareText(frame->name, "tg_mode_fi") == 0) {
        moving = false;
    } else if (CompareText(frame->name, "tg_item_fi") == 0) {
        moving = false;
        for (int i = 0; i < itemsShown; i++) {
            itemRows[i]->SetVisible(true);
        }
        itemArrows->SetVisible(true);
        showItems = true;
    } else if (CompareText(frame->name, "tg_skin_fi") == 0) {
        moving = false;
        for (int i = 0; i < skinsShown; i++) {
            skinRows[i]->SetVisible(true);
        }
        skinArrows->SetVisible(true);
        showSkins = true;
    } else if (CompareText(frame->name, "tg_adlib_fi") == 0) {
        moving = false;
        for (int i = 0; i < soundsShown; i++) {
            soundRows[i]->SetVisible(true);
        }
        soundArrows->SetVisible(true);
        showSounds = true;
        audition->Start(sounds.at(cursor[TAB_SOUND]).id);
    } else if (CompareText(frame->name, "tg_buyw_open") == 0) {
        moving = false;
    } else if (CompareText(frame->name, "tg_decision") == 0) {
        buyWindow->GotoFrame("jf_buyw_close", true);
    } else if (CompareText(frame->name, "tg_buyw_close") == 0) {
        buyWindow->SetVisible(false);
        moving = false;
        buying = false;
        ShowItemRows(NULL);
        if (itemCount > ITEM_ROWS) {
            clip->Root()->Goto("jf_item_scr_on");
        }
    }
    CSeqTaskBase::OnFrameLabel(clip, frame);
}

/**
 * Moves the list of the items to the cursor and fills it in.
 * @param script  The screen's script.
 * @callers MoveCursor(), SetupScreen()
 */
// FUNCTION: GC471 0x005bf960
static void ShowItems(CSeq_Base* script)
{
    if (itemCount > ITEM_ROWS) {
        if (cursor[TAB_ITEM] - firstItem > 6) {
            firstItem = cursor[TAB_ITEM] - 6;
        } else if (cursor[TAB_ITEM] < firstItem) {
            firstItem = cursor[TAB_ITEM];
        }
    }
    ShowItemRows(script);
    if (itemCount > ITEM_ROWS) {
        ListClip* bar = ((ListMovie*)script->Movie())->Find("imc_slmode/imc_item/imc_scroll/imc_scr_bar");
        if (bar != NULL) {
            AcMatrix place;
            place = Translation(0.0f, 0.0f + (float)cursor[TAB_ITEM] / (float)(itemCount - 1) * 370.0f, 0.0f);
            bar->SetMatrix(&place);
        }
    }
}

/**
 * Moves the cursor of the open tab, or that of the shop window.
 *
 * The lists start again at their other end, the difficulties do not. In the shop window it steps over choices that cost
 * too much. Tap sounds are played at once.
 * @param script  The screen's script.
 * @param by      1 down or -1 up.
 * @return False when the cursor cannot move.
 * @callers Choose()
 */
// FUNCTION: GC471 0x005bfa60
static bool MoveCursor(CSeq_Base* script, int by)
{
    if (tab == TAB_MODE) {
        int next = cursor[tab] + by;
        if (next >= 0 && next <= 3 && open[next]) {
            GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
            cursor[tab] = next;
            ShowModes(script);
        } else {
            return false;
        }
    } else if (tab == TAB_ITEM) {
        if (buying || itemCount > 1) {
            if (buying) {
                for (int i = 1; i <= 4; i++) {
                    int next = (buyCursor + by * i + 4) % 4;
                    if (affordable[next]) {
                        GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
                        buyCursor = next;
                        ShowBuyCursor(script);
                        break;
                    }
                }
            } else {
                int next = (cursor[tab] + by + itemCount) % itemCount;
                GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
                cursor[tab] = next;
                ShowItems(script);
            }
        } else {
            return false;
        }
    } else if (tab == TAB_SKIN) {
        if (skinCount > 1) {
            int next = (cursor[tab] + by + skinCount) % skinCount;
            GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
            cursor[tab] = next;
            ShowSkins(script);
        } else {
            return false;
        }
    } else {
        if (soundCount > 1) {
            int next = (cursor[tab] + by + soundCount) % soundCount;
            GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
            cursor[tab] = next;
            ShowSounds(script);
            audition->Start(sounds.at(cursor[TAB_SOUND]).id);
        } else {
            return false;
        }
    }
    return true;
}

/**
 * Waits for the song's picture, then fills in the whole screen: records, levels, locks and the three lists.
 *
 * The cursor begins on the difficulty of the last song. If that is closed, on the next easier one that is
 * open. Simple is taken without asking whether it is.
 *
 * CGameData::unknownCE4 can open more difficulties than the player has: in a linked game those that were agreed on.
 */
// FUNCTION: GC471 0x005bfcf0
static int SetupScreen(CSeq_Base* script)
{
    if (!picture->Loaded()) {
        return 0;
    }
    CNesysCommTask* session = CurrentSession();
    int stage = Options()->stageId;
    int unlocked = Options()->unknownCE4;              // a bit for each difficulty that is open here in any case
    SongData* song = Avatars()->Song(stage);
    char ranks[9][32] = { "jf_rs_x", "jf_rs_e", "jf_rs_d", "jf_rs_c", "jf_rs_b", "jf_rs_a", "jf_rs_s", "jf_rs_ss", "jf_rs_sss" };
    tab = TAB_MODE;
    if (session->SignedIn()) {
        script->Movie()->Goto("jf_tag_s_off");
        script->Movie()->Goto("jf_tag_a_off");
    }
    script->Movie()->Goto("jf_tag_i_off");
    script->Movie()->GotoAt("imc_tab/imc_tab_tri_l", "jf_tab_tri_on");
    script->Movie()->GotoAt("imc_tab/imc_tab_tri_r", "jf_tab_tri_on");
    char text[128];
    sprintf_s(text, 128, "%d", Options()->StageCount() - Options()->StagesLeft() + 1);
    script->Movie()->SetText("imc_tune/imc_tune_n_text/txt_tune_n", text);
    sprintf_s(text, 128, "%d", Options()->StageCount());
#ifdef PC_EDITION
    if (pc::freePlay()) {
        sprintf_s(text, 128, "-");
    }
    int songNo, songs;
    if (pc::courseCount(&songNo, &songs)) {
        sprintf_s(text, 128, "%d", songNo);
        script->Movie()->SetText("imc_tune/imc_tune_n_text/txt_tune_n", text);
        sprintf_s(text, 128, "%d", songs);
    }
#endif
    script->Movie()->SetText("imc_tune/imc_tune_a_text/txt_tune_a", text);
    extraState = session->ExtraState(stage);
    if (extraState != EXTRA_NONE) {
        script->Movie()->Goto("jf_mode_exon");
    } else {
        script->Movie()->Goto("jf_mode_exoff");
    }
    for (int i = 0; i < 4; i++) {
        if (i == EXTRA_CHART && extraState == EXTRA_NONE) {
            open[i] = false;
        } else if (!IsOpen(i) && ((1 << i) & unlocked) == 0) {
            char label[32];
            memset(label, 0, 32);
            _snprintf_s(label, 32, _TRUNCATE, "jf_m_%s_xxx", kModeNames[i]);
            script->Movie()->Goto(label);
            char reason[32];
            memset(reason, 0, 32);
            char level[32];
            memset(level, 0, 32);
            LockReason(i, reason, 32, level, 32);
            char path[128];
            memset(path, 0, 128);
            _snprintf_s(path, 128, _TRUNCATE, "imc_slmode/imc_mode/imc_m_%s/imc_lock/imc_lock_diff_text/txt_lock_diff", kShortNames[i]);
            script->Movie()->SetText(path, level);
            script->Movie()->Goto(reason);
#ifdef PC_EDITION
            // In a course the chart is not locked, so the window with the reason would be wrong.
            _snprintf_s(path, 128, _TRUNCATE, "imc_slmode/imc_mode/imc_m_%s/imc_lock", kShortNames[i]);
            if (((ListMovie*)script->Movie())->FindClip(path)) {
                ((ListMovie*)script->Movie())->FindClip(path)->SetVisible(!pc::courseRuns());
            }
#endif
            open[i] = false;
        } else {
            open[i] = true;
        }
    }
    cursor[TAB_MODE] = 4;
    for (int i = Options()->difficulty; i != 0; i--) {
        if (open[i]) {
            cursor[TAB_MODE] = i;
            break;
        }
    }
    if (cursor[TAB_MODE] == 4) {
        cursor[TAB_MODE] = 0;
    }
    if (cursor[TAB_MODE] == 0) {
        script->Movie()->Goto("jf_m_simple_ini");
        script->Movie()->Goto("jf_mk_simple");
    } else if (cursor[TAB_MODE] == 1) {
        script->Movie()->Goto("jf_m_normal_ini");
        script->Movie()->Goto("jf_mk_normal");
    } else if (cursor[TAB_MODE] == 2) {
        script->Movie()->Goto("jf_m_hard_ini");
        script->Movie()->Goto("jf_mk_hard");
    } else if (cursor[TAB_MODE] == 3) {
        script->Movie()->Goto("jf_m_extra_ini");
        script->Movie()->Goto("jf_mk_extra");
    }
    ShowModeArrow(script);
    if (session->PerfectCount(stage, 0) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_smpl/imc_mk", "jf_mk_perfect");
    } else if (session->FullChainCount(stage, 0) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_smpl/imc_mk", "jf_mk_full");
    } else if (session->NoMissCount(stage, 0) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_smpl/imc_mk", "jf_mk_nomiss");
    } else if (session->ClearCount(stage, 0) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_smpl/imc_mk", "jf_mk_clear");
    } else if (session->PlayCount(stage, 0) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_smpl/imc_mk", "jf_mk_fail");
    } else {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_smpl/imc_mk", "jf_mk_xxx");
    }
    if (session->PerfectCount(stage, 1) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_nrml/imc_mk", "jf_mk_perfect");
    } else if (session->FullChainCount(stage, 1) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_nrml/imc_mk", "jf_mk_full");
    } else if (session->NoMissCount(stage, 1) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_nrml/imc_mk", "jf_mk_nomiss");
    } else if (session->ClearCount(stage, 1) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_nrml/imc_mk", "jf_mk_clear");
    } else if (session->PlayCount(stage, 1) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_nrml/imc_mk", "jf_mk_fail");
    } else {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_nrml/imc_mk", "jf_mk_xxx");
    }
    if (session->PerfectCount(stage, 2) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_hard/imc_mk", "jf_mk_perfect");
    } else if (session->FullChainCount(stage, 2) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_hard/imc_mk", "jf_mk_full");
    } else if (session->NoMissCount(stage, 2) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_hard/imc_mk", "jf_mk_nomiss");
    } else if (session->ClearCount(stage, 2) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_hard/imc_mk", "jf_mk_clear");
    } else if (session->PlayCount(stage, 2) > 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_hard/imc_mk", "jf_mk_fail");
    } else {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_hard/imc_mk", "jf_mk_xxx");
    }
    if (extraState == EXTRA_OPEN || (unlocked & 8) != 0) {
        if (session->PerfectCount(stage, 3) > 0) {
            script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_extra/imc_mk", "jf_mk_perfect");
        } else if (session->FullChainCount(stage, 3) > 0) {
            script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_extra/imc_mk", "jf_mk_full");
        } else if (session->NoMissCount(stage, 3) > 0) {
            script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_extra/imc_mk", "jf_mk_nomiss");
        } else if (session->ClearCount(stage, 3) > 0) {
            script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_extra/imc_mk", "jf_mk_clear");
        } else if (session->PlayCount(stage, 3) > 0) {
            script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_extra/imc_mk", "jf_mk_fail");
        } else {
            script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_extra/imc_mk", "jf_mk_xxx");
        }
    }
    script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_smpl/imc_rs", ranks[session->Badge(stage, 0)]);
    script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_nrml/imc_rs", ranks[session->Badge(stage, 1)]);
    script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_hard/imc_rs", ranks[session->Badge(stage, 2)]);
    if (extraState == EXTRA_OPEN || (unlocked & 8) != 0) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_extra/imc_rs", ranks[session->Badge(stage, 3)]);
    }
    sprintf_s(text, 128, "%d", min(song->level[0], 15));
    script->Movie()->SetText("imc_slmode/imc_mode/imc_m_smpl/imc_m_level_text/txt_m_level", text);
    script->Movie()->SetText("imc_slmode/imc_mode/imc_m_smpl/imc_m_levels_text/txt_m_levels", text);
    sprintf_s(text, 128, "%d", min(song->level[1], 15));
    script->Movie()->SetText("imc_slmode/imc_mode/imc_m_nrml/imc_m_level_text/txt_m_level", text);
    script->Movie()->SetText("imc_slmode/imc_mode/imc_m_nrml/imc_m_levels_text/txt_m_levels", text);
    sprintf_s(text, 128, "%d", min(song->level[2], 15));
    script->Movie()->SetText("imc_slmode/imc_mode/imc_m_hard/imc_m_level_text/txt_m_level", text);
    script->Movie()->SetText("imc_slmode/imc_mode/imc_m_hard/imc_m_levels_text/txt_m_levels", text);
    if (extraState == EXTRA_OPEN || (unlocked & 8) != 0) {
        sprintf_s(text, 128, "%d", min(song->level[3], 15));
        script->Movie()->SetText("imc_slmode/imc_mode/imc_m_extra/imc_m_level_text/txt_m_level", text);
        script->Movie()->SetText("imc_slmode/imc_mode/imc_m_extra/imc_m_levels_text/txt_m_levels", text);
    }
    if (song->level[0] >= 15) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_smpl/imc_icon_att", "jf_att_super");
    } else if (song->level[0] >= 11) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_smpl/imc_icon_att", "jf_att_on");
    } else {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_smpl/imc_icon_att", "jf_att_off");
    }
    if (song->level[1] >= 15) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_nrml/imc_icon_att", "jf_att_super");
    } else if (song->level[1] >= 11) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_nrml/imc_icon_att", "jf_att_on");
    } else {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_nrml/imc_icon_att", "jf_att_off");
    }
    if (song->level[2] >= 15) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_hard/imc_icon_att", "jf_att_super");
    } else if (song->level[2] >= 11) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_hard/imc_icon_att", "jf_att_on");
    } else {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_hard/imc_icon_att", "jf_att_off");
    }
    if (song->level[3] >= 15) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_extra/imc_icon_att", "jf_att_super");
    } else if (song->level[3] >= 11) {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_extra/imc_icon_att", "jf_att_on");
    } else {
        script->Movie()->GotoAt("imc_slmode/imc_mode/imc_m_extra/imc_icon_att", "jf_att_off");
    }
    if (session->PlayCount(stage, 0) > 0) {
        FormatNumber(text, session->BestScore(stage, 0), true, 0);
    } else {
        sprintf(text, "-----");
    }
    script->Movie()->SetText("imc_slmode/imc_mode/imc_m_smpl/imc_m_score_text/txt_m_score", text);
    if (session->PlayCount(stage, 1) > 0) {
        FormatNumber(text, session->BestScore(stage, 1), true, 0);
    } else {
        sprintf(text, "-----");
    }
    script->Movie()->SetText("imc_slmode/imc_mode/imc_m_nrml/imc_m_score_text/txt_m_score", text);
    if (session->PlayCount(stage, 2) > 0) {
        FormatNumber(text, session->BestScore(stage, 2), true, 0);
    } else {
        sprintf(text, "-----");
    }
    script->Movie()->SetText("imc_slmode/imc_mode/imc_m_hard/imc_m_score_text/txt_m_score", text);
    if (extraState == EXTRA_OPEN || (unlocked & 8) != 0) {
        if (session->PlayCount(stage, 3) > 0) {
            FormatNumber(text, session->BestScore(stage, 3), true, 0);
        } else {
            sprintf(text, "-----");
        }
        script->Movie()->SetText("imc_slmode/imc_mode/imc_m_extra/imc_m_score_text/txt_m_score", text);
    }
    if (session->PlayCount(stage, 0) > 0) {
        FormatNumber(text, session->BestChain(stage, 0), true, 0);
    } else {
        sprintf(text, "-----");
    }
    script->Movie()->SetText("imc_slmode/imc_mode/imc_m_smpl/imc_m_chain_text/txt_m_score", text);
    if (session->PlayCount(stage, 1) > 0) {
        FormatNumber(text, session->BestChain(stage, 1), true, 0);
    } else {
        sprintf(text, "-----");
    }
    script->Movie()->SetText("imc_slmode/imc_mode/imc_m_nrml/imc_m_chain_text/txt_m_score", text);
    if (session->PlayCount(stage, 2) > 0) {
        FormatNumber(text, session->BestChain(stage, 2), true, 0);
    } else {
        sprintf(text, "-----");
    }
    script->Movie()->SetText("imc_slmode/imc_mode/imc_m_hard/imc_m_chain_text/txt_m_score", text);
    if (extraState == EXTRA_OPEN || (unlocked & 8) != 0) {
        if (session->PlayCount(stage, 3) > 0) {
            FormatNumber(text, session->BestChain(stage, 3), true, 0);
        } else {
            sprintf(text, "-----");
        }
        script->Movie()->SetText("imc_slmode/imc_mode/imc_m_extra/imc_m_chain_text/txt_m_score", text);
    }

    session->ListGoods(&goods);
    itemCount = goods.size();
    chosenItem = 0;
    cursor[TAB_ITEM] = chosenItem;
    firstItem = 0;
    itemsShown = min(itemCount, ITEM_ROWS);
    for (int i = 0; i < itemsShown; i++) {
        itemRows[i] = ((ListMovie*)script->Movie())->Attach("mc_item_list_link", 10000 + i, "imc_scroll_dds");
        itemRows[i]->SetVisible(false);
        AcMatrix place;
        float height = 68.0f;
        float top = (float)(ITEM_ROWS - itemsShown) * 0.5f * height;
        place = Translation(0.0f, top + 406.0f + (float)i * height, 0.0f);
        itemRows[i]->SetMatrix(&place);
    }
    itemArrows = ((ListMovie*)script->Movie())->Attach("mc_item_list_tri_link", 15000, "imc_scroll_dds");
    itemArrows->SetVisible(false);
    buyWindow = ((ListMovie*)script->Movie())->Attach("mc_buy_window_link", 16000, "imc_scroll_dds");
    buyWindow->SetVisible(false);
    float right = ScreenRight();
    float bottom = ScreenBottom();
    AcMatrix middle;
    middle = Translation(right / 2.0f, bottom / 2.0f, 0.0f);
    buyWindow->SetMatrix(&middle);
    buying = false;
    buyCursor = 0;
    for (int i = 0; i < 4; i++) {
        affordable[i] = false;
    }
    if (itemCount > ITEM_ROWS) {
        script->Movie()->Goto("jf_item_scr_on");
    }

    session->ListSkins(&skins);
    skinCount = skins.size();
    chosenSkin = skins.IndexOf(session->SongSkin(stage));
    cursor[TAB_SKIN] = chosenSkin;
    firstSkin = 0;
    skinsShown = min(LIST_ROWS, skinCount);
    for (int i = 0; i < skinsShown; i++) {
        skinRows[i] = ((ListMovie*)script->Movie())->Attach("mc_skin_list_link", 20000 + i, "imc_scroll_dds");
        skinRows[i]->SetVisible(false);
        AcMatrix place;
        float height = 52.0f;
        float top = (float)(LIST_ROWS - skinsShown) * 0.5f * height;
        place = Translation(0.0f, top + 412.0f + (float)i * height, 0.0f);
        skinRows[i]->SetMatrix(&place);
    }
    skinArrows = ((ListMovie*)script->Movie())->Attach("mc_skin_list_tri_link", 25000, "imc_scroll_dds");
    skinArrows->SetVisible(false);
    if (skinCount > LIST_ROWS) {
        script->Movie()->Goto("jf_skin_scr_on");
    }

    session->ListSounds(&sounds);
    soundCount = sounds.size();
    chosenSound = sounds.IndexOf(session->SoundId());
    cursor[TAB_SOUND] = chosenSound;
    firstSound = 0;
    soundsShown = min(LIST_ROWS, soundCount);
    for (int i = 0; i < soundsShown; i++) {
        soundRows[i] = ((ListMovie*)script->Movie())->Attach("mc_adlib_list_link", 30000 + i, "imc_scroll_dds");
        soundRows[i]->SetVisible(false);
        AcMatrix place;
        float height = 52.0f;
        float top = (float)(LIST_ROWS - soundsShown) * 0.5f * height;
        place = Translation(0.0f, top + 412.0f + (float)i * height, 0.0f);
        soundRows[i]->SetMatrix(&place);
    }
    soundArrows = ((ListMovie*)script->Movie())->Attach("mc_skin_list_tri_link", 35000, "imc_scroll_dds");
    soundArrows->SetVisible(false);
    if (soundCount > LIST_ROWS) {
        script->Movie()->Goto("jf_adlib_scr_on");
    }
    ShowItems(script);
    ShowSkins(script);
    ShowSounds(script);
    Talker()->Open(false);
    Common3D()->Open(1);
    return 1;
}

/** One frame of the choosing. Goes on when the difficulty is confirmed, and then stops the song's preview. */
// FUNCTION: GC471 0x005c1700
static int Choose(CSeq_Base* script)
{
    Rule();
    audition->Update();
#ifdef PC_EDITION
    pc::readSettings();
#endif
    if (moving) {
    } else if (goBack) {
        if (finished) {
            StageBgmTask()->Stop();
            return 1;
        }
        if (tab == TAB_ITEM) {
            if (ChangeTab(script, -1)) {
                moving = true;
            }
        } else if (tab == TAB_SKIN) {
            if (ChangeTab(script, -2)) {
                moving = true;
            }
        } else if (tab == TAB_SOUND) {
            if (ChangeTab(script, -3)) {
                moving = true;
            }
        }
        goBack = false;
#ifdef PC_EDITION
    } else if (pc::wantsBack()) {          // the original has no way back to the song list
        GuideVoice()->Start(SOUND_EFFECT, "SE_CANCEL", false, 0, 0, NULL);
        if (buying) {
            buyWindow->GotoFrame("jf_buyw_close", true);
            moving = true;
        } else {
            if (Rule()->alternate == 0) {
                Common2D()->time->Clear();
                Common2D()->time->Hide();
            }
            pc::goBack();                  // the next frame ends the screen like a course that is stopped
        }
    } else if (pc::courseStopped()) {
        Common2D()->HideControls();
        StageBgmTask()->Stop();
        return 1;
#endif
    } else {
        bool decided = false;
#ifdef PC_EDITION
        if (pc::freePlay()) {          // no time limit
        } else
#endif
        if (Rule()->alternate == 0 && timeLeft >= 0.0f) {
            timeLeft = max(timeLeft - LIMIT_SECONDS(), 0.0f);
            Common2D()->time->Set((int)timeLeft, true, 5);
            if (timeLeft <= 0.0f) {
                decided = true;
                timeUp = true;
            }
        }
#ifdef PC_EDITION
        if (Inputs()->IsAnyPressed(EITHER_BUTTON, -1) && pc::settingsTab() == 0) {
#else
        if (Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) {
#endif
            decided = true;
        }
        if (decided) {
            bool refused = false;
            Decide(script, &refused);
            if (!refused) {
                moving = true;
            }
#ifdef PC_EDITION
        } else if (pc::settingsTab() < 0) {
#else
        } else if (Inputs()->IsMenuPressed(EITHER_LEFT)) {
#endif
            if (ChangeTab(script, -1)) {
                moving = true;
            }
#ifdef PC_EDITION
        } else if (pc::settingsTab() > 0) {
#else
        } else if (Inputs()->IsMenuPressed(EITHER_RIGHT)) {
#endif
            if (ChangeTab(script, 1)) {
                moving = true;
            }
        } else if (Inputs()->IsMenuPressed(EITHER_UP)) {
            MoveCursor(script, -1);
        } else if (Inputs()->IsMenuPressed(EITHER_DOWN)) {
            MoveCursor(script, 1);
        }
    }
    return 0;
}

/** The end of every screen's script: waits for ever. Closing the task ends it. */
// GLOBAL: GC471 0x007f2a80
static SeqCommand waitForever[] = {
    SeqDelay(1000.0f),
    SeqSkip(-1),
};

/** The screen's script: load the song's picture, fill the screen in, let the player choose, keep the choices. */
// GLOBAL: GC471 0x0080cba8
static SeqCommand difficultyScript[] = {
    SeqWait(LoadPicture),
    SeqWait(SetupScreen),
    SeqPlay("jf_slmode_start"),
    SeqWaitLabel("tg_slmode_start"),
    SeqWait(Start),
    SeqWait(Choose),
    SeqPlay("jf_slmode_end"),
    SeqWaitLabel("tg_slmode_end"),
    SeqWait(Finish),
    SeqDelay(1.0f),
    SeqDo(CloseTask),
    SeqGo(waitForever),
};

// FUNCTION: GC471 0x005bd4a0
void CDifficultyTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        switch (step) {
        case 0:
            step = 2;
            break;
            break;
        case 2:
            {
                SeqSetup setup = { difficultyScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, movieFile, "", 0 };
                CSeq_Base* script = new CSeq_Base;
                script->Setup(this, &setup);
                scripts.push_back(script);
            }
            state = TASK_RUNNING;
            break;
        }
        break;
    }
    CSeqTaskBase::Update();
}

// FUNCTION: GC471 0x00443a00
const char* CDifficultyTask::ConfigPath()
{
    if (Region() == 0) {
        return "data/task_cfg/difficulty.cfg";
    } else {
        return "data/task_cfg/difficulty_eng.cfg";
    }
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00443a50 ??_GCDifficultyTask@@UAEPAXI@Z
// FUNCTION: GC471 0x00443a80 ??_ECDifficultyTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x00443a90 ??_ECDifficultyTask@@WEI@AEPAXI@Z
