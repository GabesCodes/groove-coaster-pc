/**
 * @file
 * The customize screen, see `custom.h`, with the picture classes that only it uses.
 *
 * The screen has up to four tabs, see #CustomTab. The player opens them with left and right, moves in the list with
 * up and down and confirms with a button. A confirmed choice leads back to the avatars. Confirming the avatar
 * ends the screen. When the time is up, the row under the cursor is confirmed, and then the avatar.
 */
#include <stdio.h>
#include <algorithm>
#include "custom.h"
#include <psapi.h>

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

// ---- Pictures

/**
 * Draws a part of a texture to a place on the screen. The body is in `common3d.cpp`.
 *
 * Unlike DrawImage() this takes pixels of the screen and ignores the view that is set.
 * @param device      Direct3D device.
 * @param texture     Texture to draw from.
 * @param x           Left edge in pixels.
 * @param y           Upper edge in pixels.
 * @param width       Width on the screen in pixels.
 * @param height      Height on the screen in pixels.
 * @param fromX       Left edge of the part, in pixels of the texture.
 * @param fromY       Upper edge of the part, in pixels of the texture.
 * @param fromWidth   Width of the part, in pixels of the texture.
 * @param fromHeight  Height of the part, in pixels of the texture.
 * @param color       Color and alpha that the picture is multiplied with, `0xAARRGGBB`.
 * @param bound       True when the texture is already set, so that it is neither set nor taken away here.
 */
// EXTERN: GC471 0x0057ab00
void DrawPicture(IDirect3DDevice9* device, Texture* texture, float x, float y, float width, float height,
                 float fromX, float fromY, float fromWidth, float fromHeight, int color, bool bound);

// FUNCTION: GC471 0x00631a20
Texture* MenuPicture::Picture()
{
    return &texture;
}

// FUNCTION: GC471 0x00631a40
void MenuPicture::Drop()
{
    texture.Release();
    if (file != NULL) {
        file->Unknown();
        file = NULL;
    }
    ready = false;
}

// FUNCTION: GC471 0x00631a90
bool MenuPicture::Loaded()
{
    if (ready) {
        return true;
    }
    if (file == NULL) {
        return false;
    }
    if (!file->IsLoaded()) {
        return false;
    }
    if (file != NULL) {
        file->Unknown();
        file = NULL;
    }
    ready = true;
    return true;
}

// FUNCTION: GC471 0x00631b00
MenuPicture::~MenuPicture()
{
    Drop();
}

// FUNCTION: GC471 0x00631b60
MenuPicture::MenuPicture()
{
    file = NULL;
    ready = false;
}

// FUNCTION: GC471 0x00631b90
bool MenuPicture::Draw(float x, float y, float scale, float alpha)
{
    if (!ready) {
        return false;
    }
    if (1.0f == scale) {
        ((LoadedTexture*)&texture)->SetFilter(0);
    } else {
        ((LoadedTexture*)&texture)->SetFilter(1);
    }
    int colorId = ((int)(alpha * 255.0f) << 24) | 0xFFFFFF;
    float widthNo = Picture()->Width() * scale;
    float height = Picture()->Height() * scale;
    float left = x - widthNo / 2.0f;
    float pTop = y - height / 2.0f;
    DrawPicture(GetDevice(), Picture(), left - 0.1f, pTop - 0.1f, widthNo, height, 0.1f, 0.1f, (float)Picture()->Width(),
                (float)Picture()->Height(), colorId, false);
    return true;
}

// FUNCTION: GC471 0x00631ce0
bool MenuPicture::Load(const char* path)
{
    if (path == NULL) {
        return false;
    }
    if (file != NULL || ready) {
        return true;
    }
    file = OpenTexture(path, &texture, false);
    file->Request();
    return true;
}

// ---- Headings of the titles

/** Texture addressing before BeginPictures(), vertical. */
// GLOBAL: GC471 0x007da6cc
static DWORD pictureAddressV;
/** Texture addressing before BeginPictures(), horizontal. */
// GLOBAL: GC471 0x007da6d0
static DWORD pictureAddressU;
/** Destination blend factor before BeginPictures(). */
// GLOBAL: GC471 0x007da6d4
static DWORD pictureDest;
/** Source blend factor before BeginPictures(). */
// GLOBAL: GC471 0x007da6d8
static DWORD pictureSource;
/** Whether blending was on before BeginPictures(). */
// GLOBAL: GC471 0x007da6dc
static DWORD pictureBlend;

/** Puts back the render states that BeginPictures() has saved. Called by DrawEntryBonus(). */
// FUNCTION: GC471 0x00631810
void EndPictures()
{
    GetDevice()->SetRenderState(D3DRS_ALPHABLENDENABLE, pictureBlend);
    GetDevice()->SetRenderState(D3DRS_SRCBLEND, pictureSource);
    GetDevice()->SetRenderState(D3DRS_DESTBLEND, pictureDest);
    GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSU, pictureAddressU);
    GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSV, pictureAddressV);
}

/** Saves the render states and sets normal alpha blending for a MenuPicture. Called by DrawEntryBonus(). */
// FUNCTION: GC471 0x006318d0
void BeginPictures()
{
    GetDevice()->GetRenderState(D3DRS_ALPHABLENDENABLE, &pictureBlend);
    GetDevice()->GetRenderState(D3DRS_SRCBLEND, &pictureSource);
    GetDevice()->GetRenderState(D3DRS_DESTBLEND, &pictureDest);
    GetDevice()->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    GetDevice()->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    GetDevice()->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    GetDevice()->GetSamplerState(0, D3DSAMP_ADDRESSU, &pictureAddressU);
    GetDevice()->GetSamplerState(0, D3DSAMP_ADDRESSV, &pictureAddressV);
    GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    GetDevice()->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
}

/** Texture addressing before BeginHeading(), vertical. */
// GLOBAL: GC471 0x007f21a0
static DWORD oldAddressV;
/** Texture addressing before BeginHeading(), horizontal. */
// GLOBAL: GC471 0x007f21a4
static DWORD oldAddressU;
/** Destination blend factor before BeginHeading(). */
// GLOBAL: GC471 0x007f21a8
static DWORD oldDestBlend;
/** Source blend factor before BeginHeading(). */
// GLOBAL: GC471 0x007f21ac
static DWORD oldSrcBlend;
/** Whether blending was on before BeginHeading(). */
// GLOBAL: GC471 0x007f21b0
static DWORD oldBlend;

/** Part of the sheet of headings, in pixels. */
struct TitleRect {
    float x,                       ///< Left edge.
          y,                       ///< Upper edge.
          width,                   ///< Width.
          height;                  ///< Height.
};
/** Place of each heading on its sheet, by TitleData::kind: two columns of 16. */
// GLOBAL: GC471 0x0077d548
static TitleRect titleRects[32] = {
    { 0.0f, 0.0f, 256.0f, 32.0f }, { 0.0f, 32.0f, 256.0f, 32.0f }, { 0.0f, 64.0f, 256.0f, 32.0f }, { 0.0f, 96.0f, 256.0f, 32.0f },
    { 0.0f, 128.0f, 256.0f, 32.0f }, { 0.0f, 160.0f, 256.0f, 32.0f }, { 0.0f, 192.0f, 256.0f, 32.0f }, { 0.0f, 224.0f, 256.0f, 32.0f },
    { 0.0f, 256.0f, 256.0f, 32.0f }, { 0.0f, 288.0f, 256.0f, 32.0f }, { 0.0f, 320.0f, 256.0f, 32.0f }, { 0.0f, 352.0f, 256.0f, 32.0f },
    { 0.0f, 384.0f, 256.0f, 32.0f }, { 0.0f, 416.0f, 256.0f, 32.0f }, { 0.0f, 448.0f, 256.0f, 32.0f }, { 0.0f, 480.0f, 256.0f, 32.0f },
    { 256.0f, 0.0f, 256.0f, 32.0f }, { 256.0f, 32.0f, 256.0f, 32.0f }, { 256.0f, 64.0f, 256.0f, 32.0f }, { 256.0f, 96.0f, 256.0f, 32.0f },
    { 256.0f, 128.0f, 256.0f, 32.0f }, { 256.0f, 160.0f, 256.0f, 32.0f }, { 256.0f, 192.0f, 256.0f, 32.0f }, { 256.0f, 224.0f, 256.0f, 32.0f },
    { 256.0f, 256.0f, 256.0f, 32.0f }, { 256.0f, 288.0f, 256.0f, 32.0f }, { 256.0f, 320.0f, 256.0f, 32.0f }, { 256.0f, 352.0f, 256.0f, 32.0f },
    { 256.0f, 384.0f, 256.0f, 32.0f }, { 256.0f, 416.0f, 256.0f, 32.0f }, { 256.0f, 448.0f, 256.0f, 32.0f }, { 256.0f, 480.0f, 256.0f, 32.0f },
};

/**
 * Id of the list row with the heading for a kind of title.
 * @param kind  TitleData::kind.
 * @return #kFirstCategory plus the kind.
 * @callers SortTitles()
 */
// FUNCTION: GC471 0x005a7170
static int HeadingOf(int kind)
{
    int id = kind + kFirstCategory;
    return id;
}

/**
 * Puts back the render states that BeginHeading() has saved.
 * @param device  Direct3D device.
 * @callers DrawLists()
 */
// FUNCTION: GC471 0x005a7190
static void EndHeading(IDirect3DDevice9* device)
{
    device->SetRenderState(D3DRS_ALPHABLENDENABLE, oldBlend);
    device->SetRenderState(D3DRS_SRCBLEND, oldSrcBlend);
    device->SetRenderState(D3DRS_DESTBLEND, oldDestBlend);
    device->SetSamplerState(0, D3DSAMP_ADDRESSU, oldAddressU);
    device->SetSamplerState(0, D3DSAMP_ADDRESSV, oldAddressV);
}

/**
 * Saves the render states and sets normal alpha blending for a heading.
 * @param device  Direct3D device.
 * @callers DrawLists()
 */
// FUNCTION: GC471 0x005a7220
static void BeginHeading(IDirect3DDevice9* device)
{
    device->GetRenderState(D3DRS_ALPHABLENDENABLE, &oldBlend);
    device->GetRenderState(D3DRS_SRCBLEND, &oldSrcBlend);
    device->GetRenderState(D3DRS_DESTBLEND, &oldDestBlend);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    device->GetSamplerState(0, D3DSAMP_ADDRESSU, &oldAddressU);
    device->GetSamplerState(0, D3DSAMP_ADDRESSV, &oldAddressV);
    device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
}

// FUNCTION: GC471 0x005a7310
void CTitleCategory::Drop()
{
    texture.Release();
    if (file != NULL) {
        file->Unknown();
        file = NULL;
    }
}

// FUNCTION: GC471 0x005a7350
bool CTitleCategory::Loaded()
{
    if (file != NULL && !file->IsLoaded()) {
        return false;
    }
    if (file != NULL) {
        file->Unknown();
        file = NULL;
    }
    return true;
}

// FUNCTION: GC471 0x005a73b0
CTitleCategory::~CTitleCategory()
{
    Drop();
}

// FUNCTION: GC471 0x005a7410
CTitleCategory::CTitleCategory()
{
    file = NULL;
}

// FUNCTION: GC471 0x005a7440
void CTitleCategory::Draw(IDirect3DDevice9* device, int row, float x, float y, float scaleX, float scaleY, float alpha)
{
    if (1.0f == scaleX && 1.0f == scaleY) {
        ((LoadedTexture*)&texture)->SetFilter(0);
    } else {
        ((LoadedTexture*)&texture)->SetFilter(1);
    }
    int colorId = ((int)(alpha * 255.0f) << 24) | 0xFFFFFF;
    TitleRect* rectNow = &titleRects[row - kFirstCategory];
    float widthNo = rectNow->width * scaleX;
    float height = rectNow->height * scaleY;
    float leftNo = x - widthNo / 2.0f;
    float top = y - height / 2.0f;
    DrawPicture(device, &texture, leftNo - 0.1f, top - 0.1f, widthNo, height, rectNow->x + 0.1f, rectNow->y + 0.1f, rectNow->width,
                rectNow->height, colorId, false);
}

/**
 * Order of the titles for std::sort(): by TitleData::kind, then by id.
 * @param a  A title.
 * @param b  Another title.
 * @return False when `a` belongs behind `b`.
 * @callers SortTitles()
 * @quirk Also true for two equal rows, which std::sort() does not allow. The same goes for NavigatorBefore() and
 *        AvatarBefore(). It does not show, because a list holds every id only once.
 */
// FUNCTION: GC471 0x005a7570
static bool TitleBefore(const OwnedChoice& a, const OwnedChoice& b)
{
    TitleData* firstId = Avatars()->Title(a.id);
    TitleData* second = Avatars()->Title(b.id);
    return !(firstId->kind > second->kind || (firstId->kind == second->kind && (unsigned)a.id > (unsigned)b.id));
}

// FUNCTION: GC471 0x005a75e0
void SortTitles(std::vector<OwnedChoice>* titles, bool headings)
{
    std::sort(titles->begin(), titles->end(), TitleBefore);
    if (headings) {
        int last = -1;
        std::vector<OwnedChoice>::iterator itNo = titles->begin();
        while (itNo != titles->end()) {
            TitleData* title = Avatars()->Title(itNo->id);
            if (title != NULL) {
                int heading = HeadingOf(title->kind);
                if (last != heading) {
                    last = heading;
                    OwnedChoice row;
                    row.id = heading;
                    row.isNew = false;
                    itNo = titles->insert(itNo, row);
                }
            }
            ++itNo;
        }
    }
}

// FUNCTION: GC471 0x005a76f0
bool CTitleCategory::Load()
{
    if (file != NULL) {
        return false;
    }
    Drop();
    if (Region() == 0) {
        file = OpenTexture("data/2d_boost/menu/title_s.dds", &texture, false);
    } else {
        file = OpenTexture("data/2d_boost/menu/title_s_eng.dds", &texture, false);
    }
    file->Request();
    return true;
}

// ---- State of the screen

/** The tabs of the screen, from left to right. */
enum CustomTab {
    TAB_AVATAR,                    ///< Avatars. The screen begins and ends here.
    TAB_TITLE,                     ///< Titles. Closed for guests.
    TAB_NAVIGATOR,                 ///< Navigators.
    TAB_MOTORS,                    ///< Strength of the boosters' motors. Not on every cabinet, see hasMotorTab.
    TAB_COUNT                      ///< Number of tabs.
};
/** Most rows that a list shows at once. */
const int ROWS = 9;

/** The player's titles with the headings between them. */
class TitleList : public std::vector<OwnedChoice> {
public:
    /**
     * Row of a title.
     * @param id  Title.
     * @return Index into the list. 1 when it is not there, because row 0 is a heading.
     * @callers BuildLists()
     */
    int IndexOfTitle(int id) const;
};
/** Something new from a collaboration, for the present window. 8 bytes. */
struct Present {                   // 8 bytes
    int kind;                      ///< 1 avatar, 2 title, 3 navigator.
    int id;                        ///< Its id in the catalog.
};
/** Something a new card starts with, for the bonus window. 20 bytes. */
struct EntryBonus {                // 20 bytes
    int kind;                      ///< 0 coins, 1 a song.
    int value;                     ///< +04 Number of coins, or id of the song.
    int unknown08[2];              ///< Unknown. Nothing in the decompiled source uses it, and it is never set.
    void* picture;                 ///< +10 A MenuPicture for coins, a CSelectMusicInformation for a song. Freed by
                                   ///< CCustomTask::Term().
};

/** Bonuses of a new card in the order in which they are shown. Filled by GiveEntryBonus(). */
// GLOBAL: GC471 0x0080b7fc
static std::vector<EntryBonus> bonuses;
/** Presents of a collaboration in the order in which they are shown. Filled by GivePresents(). */
// GLOBAL: GC471 0x0080b814
static std::vector<Present> presents;
/** The player's avatars, sorted with AvatarBefore(). */
// GLOBAL: GC471 0x0080b82c
static OwnedList avatars;
/** The player's titles with headings between them, see SortTitles(). */
// GLOBAL: GC471 0x0080b844
static TitleList titles;
/** The player's navigators, sorted with NavigatorBefore(). */
// GLOBAL: GC471 0x0080b85c
static OwnedList navigators;
/** Picture sheet of the headings. NULL until LoadParts() and after the screen. */
// GLOBAL: GC471 0x007f10f0
static CTitleCategory* headings;

/** Open tab, a #CustomTab. */
// GLOBAL: GC471 0x007f1190
static int tab;
/** Row under the cursor for each #CustomTab, not yet confirmed. For the motors the strength as in chosenStrength. */
// GLOBAL: GC471 0x007f1180
static int selected[TAB_COUNT];
/** Confirmed avatar, a row of avatars. At first the one of the last visit. */
// GLOBAL: GC471 0x007f1178
static int chosenAvatar;
/** Confirmed title, a row of titles. At first the one of the last visit. */
// GLOBAL: GC471 0x007f1144
static int chosenTitle;
/** Confirmed navigator, a row of navigators. At first the one of the last visit, or navigator 33. */
// GLOBAL: GC471 0x007f10e8
static int chosenNavigator;
/** Confirmed strength of the motors, 0 to 3 as the movie counts. The motors and the card take `(strength + 2) % 4`. */
// GLOBAL: GC471 0x007f10b4
static int chosenStrength;
/**
 * The navigator's row before its tab was opened, for leaving the tab without a decision.
 *
 * -1 after a decision, which keeps the new row.
 */
// GLOBAL: GC471 0x007f10b8
static int navigatorBefore;
/** Number of avatars. */
// GLOBAL: GC471 0x007f117c
static int avatarCount;
/** Rows of the avatars on the screen, at most #ROWS. */
// GLOBAL: GC471 0x007f1170
static int avatarRows;
/** First avatar on the screen, a row of avatars. */
// GLOBAL: GC471 0x007f1174
static int firstAvatar;
/** Number of rows of the titles, with headings. */
// GLOBAL: GC471 0x007f1148
static int titleCount;
/** Rows of the titles on the screen, at most #ROWS. */
// GLOBAL: GC471 0x007f113c
static int titleRows;
/** First row of the titles on the screen. */
// GLOBAL: GC471 0x007f1140
static int firstTitle;
/** Number of navigators. */
// GLOBAL: GC471 0x007f10ec
static int navigatorCount;
/** Rows of the navigators on the screen, at most #ROWS. */
// GLOBAL: GC471 0x007f10e0
static int navigatorRows;
/** First navigator on the screen, a row of navigators. */
// GLOBAL: GC471 0x007f10e4
static int firstNavigator;

/** Clips of the avatars' rows, from the top. avatarRows of them are set. */
// GLOBAL: GC471 0x007f114c
static ListClip* avatarClips[ROWS];
/** Clips of the titles' rows, from the top. Hidden where the row is a heading. */
// GLOBAL: GC471 0x007f1118
static ListClip* titleClips[ROWS];
/** Clips of the headings, one for each row of the titles. Hidden where the row is a title. */
// GLOBAL: GC471 0x007f10f4
static ListClip* headingClips[ROWS];
/** Clips of the navigators' rows, from the top. */
// GLOBAL: GC471 0x007f10bc
static ListClip* navigatorClips[ROWS];
/** Arrows at the selected row, shared by the three lists. See ShowArrow(). */
// GLOBAL: GC471 0x007f10b0
static ListClip* arrowClip;

/** Time left on the clock, in seconds. Stands still in tournament mode (ScoreRule::alternate). */
// GLOBAL: GC471 0x007f1194
static float timeLeft;
/** The avatar is confirmed, so the screen may end. */
// GLOBAL: GC471 0x007f1198
static bool finished;
/** The animation of a decision has ended. Choosing() then ends or goes back to the avatars. */
// GLOBAL: GC471 0x007f1199
static bool decided;
/** An animation plays. Until it ends, buttons do nothing and the clock stands still. */
// GLOBAL: GC471 0x007f119a
static bool moving;
/** DrawLists() draws the pictures of the navigators. */
// GLOBAL: GC471 0x007f119b
static bool drawNavigators;
/** DrawLists() draws the titles and their headings. */
// GLOBAL: GC471 0x007f119c
static bool drawTitles;
/** DrawLists() draws the pictures of the avatars. */
// GLOBAL: GC471 0x007f119d
static bool drawAvatars;
/** DrawLists() draws the confirmed choices at the top. */
// GLOBAL: GC471 0x007f119e
static bool drawChosen;
/** Next one of presents to show. */
// GLOBAL: GC471 0x007f11a0
static int nextPresent;
/** Next one of bonuses to show. */
// GLOBAL: GC471 0x007f11a4
static int nextBonus;
/** This screen has opened the tunnel of CCommon3DTask. */
// GLOBAL: GC471 0x007e1041
static bool backgroundOpen;
/** The motors have to be set up for another strength. Choosing() does it, step by step. */
// GLOBAL: GC471 0x007e1042
static bool motorsChanged;
/** The fourth tab, #TAB_MOTORS, is there. It asks HasHeadphones(), which really means that the vibration is on. */
// GLOBAL: GC471 0x007e1043
static bool hasMotorTab;

/** Height of a row in pixels. Nothing uses it, the functions have the number of their own. */
const float ROW_HEIGHT = 55.0f;

// ---- Small steps

/** Stops drawing the confirmed choices. */
// FUNCTION: GC471 0x005c1990
static int HideChosen(CSeq_Base* script)
{
    drawChosen = false;
    return 1;
}

/** Starts drawing the confirmed choices. */
// FUNCTION: GC471 0x005c19b0
static int ShowChosen(CSeq_Base* script)
{
    drawChosen = true;
    return 1;
}

/**
 * Moves the lists so far that the selected rows can be seen.
 *
 * On the first title it goes up to the heading above it.
 * @callers Move(), ChangeTab(), BuildLists()
 */
// FUNCTION: GC471 0x005c19d0
static void Scroll()
{
    if (avatarCount > ROWS) {
        if (selected[TAB_AVATAR] - firstAvatar > ROWS - 1) {
            firstAvatar = selected[TAB_AVATAR] - (ROWS - 1);
        } else if (selected[TAB_AVATAR] < firstAvatar) {
            firstAvatar = selected[TAB_AVATAR];
        }
    }
    if (titleCount > ROWS) {
        if (selected[TAB_TITLE] - firstTitle > ROWS - 1) {
            firstTitle = selected[TAB_TITLE] - (ROWS - 1);
        } else if (selected[TAB_TITLE] < firstTitle) {
            firstTitle = selected[TAB_TITLE];
        }
        if (selected[TAB_TITLE] == 1) {                // shows the first heading too
            firstTitle = 0;
        }
    }
    if (navigatorCount > ROWS) {
        if (selected[TAB_NAVIGATOR] - firstNavigator > ROWS - 1) {
            firstNavigator = selected[TAB_NAVIGATOR] - (ROWS - 1);
        } else if (selected[TAB_NAVIGATOR] < firstNavigator) {
            firstNavigator = selected[TAB_NAVIGATOR];
        }
    }
}

/** Closes the tunnel behind the menu if this screen has opened it. */
// FUNCTION: GC471 0x005c1ac0
static void CloseBackground(CSeq_Base* script)
{
    if (backgroundOpen) {
        Common3D()->Close();
        backgroundOpen = false;
    }
}

/** Opens the tunnel behind the menu, if this screen has not done so. */
// FUNCTION: GC471 0x005c1af0
static void OpenBackground(CSeq_Base* script)
{
    if (!backgroundOpen) {
        Common3D()->Open(1);
        backgroundOpen = true;
    }
}

/** Notes that this screen has not opened the tunnel yet. */
// FUNCTION: GC471 0x005c1b20
static void ForgetBackground(CSeq_Base* script)
{
    backgroundOpen = false;
}

/** Has the next SayPresent() or SayBonus() speak. Also called by GreetPresents() and BonusesLoaded(). */
// FUNCTION: GC471 0x005c1b30
static void Greet(CSeq_Base* script)
{
    CCustomTask* task = (CCustomTask*)script->task;
    task->greeting = 1;
}

/** Takes the line back that Greet() asked for, and allows a new one. */
// FUNCTION: GC471 0x005c1b50
static void ResetGreeting(CSeq_Base* script)
{
    CCustomTask* task = (CCustomTask*)script->task;
    task->greeting = 0;
}

/** Whether to skip the page about the boosters: from the card's fifth game on, this one included. */
// FUNCTION: GC471 0x005c1b70
static int KnowsBoosters(CSeq_Base* script)
{
#ifdef PC_EDITION                  // the page shows the cabinet's headphones and its boosters
    return 1;
#endif
    Session* session = CurrentSession();
    return session->GamesStarted() >= 5 ? 1 : 0;
}

/** Closes the present window. */
// FUNCTION: GC471 0x005c1b90
static int HidePresent(CSeq_Base* script)
{
    Common2D()->present->Hide();
    return 1;
}

/** Waits until the present window has opened. */
// FUNCTION: GC471 0x005c1bc0
static int PresentShown(CSeq_Base* script)
{
    return Common2D()->present->Ready() ? 1 : 0;
}

/** Asks for the navigator's line if there are presents. Never waits. */
// FUNCTION: GC471 0x005c1c00
static int GreetPresents(CSeq_Base* script)
{
    if (presents.size() > 0) {
        Greet(script);
    }
    return 1;
}

/** Closes the bonus window. */
// FUNCTION: GC471 0x005c1c30
static int HideBonus(CSeq_Base* script)
{
    Common2D()->newEntryBonus->Hide();
    return 1;
}

/** Waits until the bonus window has opened. */
// FUNCTION: GC471 0x005c1c60
static int BonusShown(CSeq_Base* script)
{
    return Common2D()->newEntryBonus->Ready() ? 1 : 0;
}

// FUNCTION: GC471 0x005c1ca0
int CCustomTask::NoChildren()
{
    if (headings != NULL && !headings->Loaded()) {
        return 0;
    }
    for (std::vector<EntryBonus>::iterator it = bonuses.begin(); it != bonuses.end(); ++it) {
        switch ((*it).kind) {
        case 0: {
            MenuPicture* picture = (MenuPicture*)(*it).picture;
            if (!picture->Loaded()) {
                return 0;
            }
            break;
        }
        case 1: {
            CSelectMusicInformation* picture = (CSelectMusicInformation*)(*it).picture;
            if (!picture->Loaded()) {
                return 0;
            }
            break;
        }
        default:
            return 0;
        }
    }
    return CSeqTaskBase::NoChildren();
}

// ---- Drawing the choices into the movie

/**
 * Marks the selected strength of the motors. Does nothing without the tab.
 * @param script  The screen's script.
 * @callers Move(), ChangeTab()
 */
// FUNCTION: GC471 0x005c1d80
static void ShowStrength(CSeq_Base* script)
{
    if (hasMotorTab) {
        char label[64];
        script->Movie()->Goto("jf_gs0_off");
        script->Movie()->Goto("jf_gs1_off");
        script->Movie()->Goto("jf_gs2_off");
        script->Movie()->Goto("jf_gs3_off");
        sprintf(label, "jf_gs%d_start", selected[TAB_MOTORS]);
        script->Movie()->Goto(label);
        sprintf(label, "jf_gs%d_chara", selected[TAB_MOTORS]);
        script->Movie()->Goto(label);
    }
}

/**
 * Moves the scroll bar of the navigators to the cursor. Hides it when all rows fit on the screen.
 * @param script  The screen's script.
 * @callers Move(), ChangeTab()
 */
// FUNCTION: GC471 0x005c1e60
static void ShowNavigatorBar(CSeq_Base* script)
{
    if (navigatorCount > ROWS) {
        script->Movie()->GotoAt("imc_custom/imc_navi/imc_scroll", "jf_scr_on");
        ListClip* bar = ((ListMovie*)script->Movie())->Find("imc_custom/imc_navi/imc_scroll/imc_scr_bar");
        if (bar != NULL) {
            AcMatrix matrix;
            matrix = Translation(0.0f, (float)selected[TAB_NAVIGATOR] / (float)(navigatorCount - 1) * 370.0f, 0.0f);
            bar->SetMatrix(&matrix);
        }
    } else {
        script->Movie()->GotoAt("imc_custom/imc_navi/imc_scroll", "jf_scr_off");
    }
}

/**
 * Moves the scroll bar of the titles to the cursor. Hides it when all rows fit on the screen.
 * @param script  The screen's script.
 * @callers Move(), ChangeTab()
 */
// FUNCTION: GC471 0x005c1f40
static void ShowTitleBar(CSeq_Base* script)
{
    if (titleCount > ROWS) {
        script->Movie()->GotoAt("imc_custom/imc_ttl/imc_scroll", "jf_scr_on");
        ListClip* bar = ((ListMovie*)script->Movie())->Find("imc_custom/imc_ttl/imc_scroll/imc_scr_bar");
        if (bar != NULL) {
            AcMatrix matrix;
            matrix = Translation(0.0f, (float)selected[TAB_TITLE] / (float)(titleCount - 1) * 370.0f, 0.0f);
            bar->SetMatrix(&matrix);
        }
    } else {
        script->Movie()->GotoAt("imc_custom/imc_ttl/imc_scroll", "jf_scr_off");
    }
}

/**
 * Moves the scroll bar of the avatars to the cursor. Hides it when all rows fit on the screen.
 * @param script  The screen's script.
 * @callers Move(), ChangeTab(), BuildLists()
 */
// FUNCTION: GC471 0x005c2020
static void ShowAvatarBar(CSeq_Base* script)
{
    if (avatarCount > ROWS) {
        script->Movie()->GotoAt("imc_custom/imc_avt/imc_scroll", "jf_scr_on");
        ListClip* bar = ((ListMovie*)script->Movie())->Find("imc_custom/imc_avt/imc_scroll/imc_scr_bar");
        if (bar != NULL) {
            AcMatrix matrix;
            matrix = Translation(0.0f, (float)selected[TAB_AVATAR] / (float)(avatarCount - 1) * 370.0f, 0.0f);
            bar->SetMatrix(&matrix);
        }
    } else {
        script->Movie()->GotoAt("imc_custom/imc_avt/imc_scroll", "jf_scr_off");
    }
}

/**
 * Puts the arrows at the selected row of the open tab.
 * @param show  False hides them. They are also hidden for the motors and for lists with only one choice.
 * @callers CCustomTask::OnFrameLabel(), Move(), ChangeTab(), BeginChoosing(), BuildLists()
 */
// FUNCTION: GC471 0x005c2100
static void ShowArrow(bool show)
{
    if (!show) {
        arrowClip->SetVisible(false);
        return;
    }
    if (tab == TAB_AVATAR && avatarCount > 1) {
        AcMatrix matrix;
        float height = 55.0f;
        float top = (ROWS - avatarRows) * 0.5f * height;
        matrix = Translation(160.0f, top + 394.0f + (selected[TAB_AVATAR] - firstAvatar) * height, 0.0f);
        arrowClip->SetMatrix(&matrix);
        arrowClip->SetVisible(true);
    } else if (tab == TAB_TITLE && titleCount > 2) {
        AcMatrix matrix;
        float height = 55.0f;
        float top = (ROWS - titleRows) * 0.5f * height;
        matrix = Translation(160.0f, top + 394.0f + (selected[TAB_TITLE] - firstTitle) * height, 0.0f);
        arrowClip->SetMatrix(&matrix);
        arrowClip->SetVisible(true);
    } else if (tab == TAB_NAVIGATOR && navigatorCount > 1) {
        AcMatrix matrix;
        float height = 55.0f;
        float top = (ROWS - navigatorRows) * 0.5f * height;
        matrix = Translation(160.0f, top + 394.0f + (selected[TAB_NAVIGATOR] - firstNavigator) * height, 0.0f);
        arrowClip->SetMatrix(&matrix);
        arrowClip->SetVisible(true);
    } else {
        arrowClip->SetVisible(false);
    }
}

/** Waits until the pictures of all bonuses are loaded, and asks for the navigator's line if there are any. */
// FUNCTION: GC471 0x005c2410
static int BonusesLoaded(CSeq_Base* script)
{
    if (bonuses.size() > 0) {
        Greet(script);
    }
    for (std::vector<EntryBonus>::iterator it = bonuses.begin(); it != bonuses.end(); ++it) {
        switch ((*it).kind) {
        case 0: {
            MenuPicture* picture = (MenuPicture*)(*it).picture;
            if (!picture->Loaded()) {
                return 0;
            }
            break;
        }
        case 1: {
            CSelectMusicInformation* picture = (CSelectMusicInformation*)(*it).picture;
            if (!picture->Loaded()) {
                return 0;
            }
            break;
        }
        default:
            return 0;
        }
    }
    return 1;
}

// FUNCTION: GC471 0x005c24e0
void CCustomTask::Close()
{
    CSeqTaskBase::Close();
}

/**
 * Whether the server has released a song.
 * @param song  Song id.
 * @return CNesysCommTask::IsMusicOpen().
 * @callers GiveEntryBonus()
 */
// FUNCTION: GC471 0x005c2500
static bool CanGetSong(int song)
{
    bool result = false;
    if (CurrentSession()->IsMusicOpen(song)) {
        result = true;
    }
    return result;
}

/**
 * Order of the navigators for std::sort(): by NavigatorData::group, then priority, then id.
 * @param a  A navigator.
 * @param b  Another navigator.
 * @return False when `a` belongs behind `b`.
 * @callers BuildLists()
 */
// FUNCTION: GC471 0x005c2530
static bool NavigatorBefore(const OwnedChoice& a, const OwnedChoice& b)
{
    NavigatorData* firstId = Avatars()->Navigator(a.id);
    NavigatorData* second = Avatars()->Navigator(b.id);
    return !(firstId->group > second->group || (firstId->group == second->group && firstId->priority > second->priority)
        || (firstId->group == second->group && firstId->priority == second->priority && firstId->id > second->id));
}

/**
 * Order of the avatars for std::sort(): by ItemData::order, then by id.
 * @param a  An avatar.
 * @param b  Another avatar.
 * @return False when `a` belongs behind `b`.
 * @callers BuildLists()
 */
// FUNCTION: GC471 0x005c25d0
static bool AvatarBefore(const OwnedChoice& a, const OwnedChoice& b)
{
    ItemData* firstId = Avatars()->Find(a.id);
    ItemData* second = Avatars()->Find(b.id);
    return !(firstId->order > second->order || (firstId->order == second->order && firstId->id > second->id));
}

// FUNCTION: GC471 0x005c2640
CCustomTask::~CCustomTask()
{
}

/** Opens the present window for the next present. Jumps on when all have been shown. */
// FUNCTION: GC471 0x005c2670
static int NextPresent(CSeq_Base* script)
{
    if (nextPresent < (int)presents.size()) {
        Common2D()->present->SetItem(presents.at(nextPresent).kind, presents.at(nextPresent).id);
        Common2D()->present->Show();
        nextPresent++;
        return 0;
    }
    return 1;
}

/** Opens the bonus window for the next bonus. Jumps on when all have been shown. */
// FUNCTION: GC471 0x005c2710
static int NextBonus(CSeq_Base* script)
{
    if (nextBonus < (int)bonuses.size()) {
        Common2D()->newEntryBonus->SetBonus(bonuses.at(nextBonus).kind, (int)bonuses.at(nextBonus).picture,
                                            bonuses.at(nextBonus).value);
        Common2D()->newEntryBonus->Show();
        nextBonus++;
        return 0;
    }
    return 1;
}

// FUNCTION: GC471 0x005c27d0
CCustomTask::CCustomTask()
{
}

/**
 * Draws what the movie leaves room for: the pictures of avatars, titles, headings and navigators.
 *
 * The draw list calls it for CCustomTask::Draw(). Guests see no title at the top.
 */
// FUNCTION: GC471 0x005c2810
static void DrawLists()
{
    if (drawChosen) {
        Session* session = CurrentSession();
        Begin2D();
        if (hasMotorTab) {
            DrawItem(avatars.at(chosenAvatar).id, 96.0f, 282.0f, 2, 1.0f, 1.0f);
            DrawItem(navigators.at(chosenNavigator).id, 448.0f, 282.0f, 12, 1.0f, 1.0f);
            if (session->SignedIn()) {
                DrawItem(titles.at(chosenTitle).id, 300.0f, 281.0f, 7, 0.75f, 1.0f);
            }
        } else {
            DrawItem(avatars.at(chosenAvatar).id, 176.0f, 282.0f, 2, 1.0f, 1.0f);
            DrawItem(navigators.at(chosenNavigator).id, 544.0f, 282.0f, 12, 1.0f, 1.0f);
            if (session->SignedIn()) {
                DrawItem(titles.at(chosenTitle).id, 388.0f, 281.0f, 7, 0.75f, 1.0f);
            }
        }
        End2D();
    }
    if (drawAvatars) {
        Begin2D();
        DrawItem(avatars.at(selected[TAB_AVATAR]).id, 440.0f, 469.0f, 0, 1.0f, 1.0f);
        float height = 55.0f;
        float top = (ROWS - avatarRows) * 0.5f * height;
        for (int i = 0; i < avatarRows; i++) {
            if (firstAvatar + i == selected[TAB_AVATAR]) {
                DrawItem(avatars.at(firstAvatar + i).id, 47.0f, top + 416.0f + i * height + 16.0f, 2, 1.0f, 1.0f);
            } else {
                DrawItem(avatars.at(firstAvatar + i).id, 57.0f, top + 416.0f + i * height + 16.0f, 2, 1.0f, 1.0f);
            }
        }
        End2D();
    }
    if (drawTitles) {
        Begin2D();
        DrawItem(titles.at(selected[TAB_TITLE]).id, 475.0f, 469.0f, 7, 1.0f, 1.0f);
        float height = 55.0f;
        float top = (ROWS - titleRows) * 0.5f * height;
        for (int i = 0; i < titleRows; i++) {
            if ((unsigned)titles.at(firstTitle + i).id >= kFirstCategory) {
                BeginHeading(GetDevice());
                headings->Draw(GetDevice(), titles.at(firstTitle + i).id, 128.0f, top + 416.0f + i * height + 16.0f, 1.0f, 1.0f, 1.0f);
                EndHeading(GetDevice());
            } else if (firstTitle + i == selected[TAB_TITLE]) {
                DrawItem(titles.at(firstTitle + i).id, 169.0f, top + 416.0f + i * height + 16.0f, 7, 1.0f, 1.0f);
            } else {
                DrawItem(titles.at(firstTitle + i).id, 184.0f, top + 416.0f + i * height + 16.0f, 7, 1.0f, 1.0f);
            }
        }
        End2D();
    }
    if (drawNavigators) {
        Begin2D();
        float height = 55.0f;
        float top = (ROWS - navigatorRows) * 0.5f * height;
        for (int i = 0; i < navigatorRows; i++) {
            if (firstNavigator + i == selected[TAB_NAVIGATOR]) {
                DrawItem(navigators.at(firstNavigator + i).id, 73.0f, top + 412.0f + i * height + 20.0f, 11, 1.0f, 1.0f);
            } else {
                DrawItem(navigators.at(firstNavigator + i).id, 76.0f, top + 412.0f + i * height + 20.0f, 11, 1.0f, 1.0f);
            }
        }
        End2D();
    }
}

/** Hands the movie to the voice task and starts loading the headings. Never waits. */
// FUNCTION: GC471 0x005c2e50
static int LoadParts(CSeq_Base* script)
{
    VoiceTask()->SetMovie(script->Movie());
    headings = new CTitleCategory;
    headings->Load();
    return 1;
}

/**
 * Fills in the navigators' rows and the names and texts of the selected navigator, whose figure appears below.
 * @param script  The screen's script.
 * @effects NavigatorWindow::Choose(), without making this one the player's own.
 * @callers Move(), ChangeTab(), BuildLists()
 */
// FUNCTION: GC471 0x005c2f00
static void ShowNavigators(CSeq_Base* script)
{
    NavigatorData* navigator = Avatars()->Navigator(navigators.at(selected[TAB_NAVIGATOR]).id);
    char label[256];
    char name[256];
    char myNote[256];
    char theArtist[256];
    TextField* field;
    _snprintf_s(label, 256, _TRUNCATE, "jf_navi_%03d", navigators.at(selected[TAB_NAVIGATOR]).id + 1);
    script->Movie()->Goto(label);
    NavigatorOfGame()->Choose(navigators.at(selected[TAB_NAVIGATOR]).id, false);
    ConvertText(navigator->first, -1, name, 256);
    field = ((ListClip*)script->Movie())->FindText("imc_custom/imc_navi/imc_navi_name_text/txt_navi_name");
    field->SetText(name);
    ConvertText(navigator->second, -1, name, 256);
    field = ((ListClip*)script->Movie())->FindText("imc_custom/imc_navi/imc_navi_name2_text/txt_navi_name");
    field->SetText(name);
    ConvertText(navigator->note, -1, myNote, 256);
    field = ((ListClip*)script->Movie())->FindText("imc_custom/imc_navi/imc_navi1_text/txt_ttl_exp");
    field->SetText(myNote);
    ConvertText(navigator->artist, -1, theArtist, 256);
    field = ((ListClip*)script->Movie())->FindText("imc_custom/imc_navi/imc_navi2_text/txt_ttl_exp");
    field->SetText(theArtist);
    for (int i = 0; i < navigatorRows; i++) {
        navigator = Avatars()->Navigator(navigators.at(firstNavigator + i).id);
        if (navigator->second[0] == 0) {
            navigatorClips[i]->FindClip("imc_navi_list1")->GotoFrame("jf_navi_list1a", true);
            navigatorClips[i]->FindClip("imc_navi_list2")->GotoFrame("jf_navi_list2a", true);
            ConvertText(navigator->name, -1, name, 256);
            field = navigatorClips[i]->FindText("imc_navi_list1/imc_navi_list1_text/txt_navi_list1");
            field->SetText(name);
            field = navigatorClips[i]->FindText("imc_navi_list2/imc_navi_list2_text/txt_navi_list2");
            field->SetText(name);
        } else {
            navigatorClips[i]->FindClip("imc_navi_list1")->GotoFrame("jf_navi_list1b", true);
            navigatorClips[i]->FindClip("imc_navi_list2")->GotoFrame("jf_navi_list2b", true);
            ConvertText(navigator->first, -1, name, 256);
            field = navigatorClips[i]->FindText("imc_navi_list1/imc_navi_list1b_text_a/txt_navi_list1_a");
            field->SetText(name);
            field = navigatorClips[i]->FindText("imc_navi_list2/imc_navi_list2b_text_a/txt_navi_list2_a");
            field->SetText(name);
            ConvertText(navigator->second, -1, name, 256);
            field = navigatorClips[i]->FindText("imc_navi_list1/imc_navi_list1b_text_b/txt_navi_list1_a");
            field->SetText(name);
            field = navigatorClips[i]->FindText("imc_navi_list2/imc_navi_list2b_text_b/txt_navi_list2_a");
            field->SetText(name);
        }
        if (navigators.at(firstNavigator + i).isNew) {
            navigatorClips[i]->FindClip("imc_new")->GotoFrame("jf_new_on", true);
        } else {
            navigatorClips[i]->FindClip("imc_new")->GotoFrame("jf_new_off", true);
        }
        if (firstNavigator + i == selected[TAB_NAVIGATOR]) {
            navigatorClips[i]->GotoFrame("jf_focus_on", true);
        } else {
            navigatorClips[i]->GotoFrame("jf_focus_off", true);
        }
    }
}

/**
 * Fills in the titles' rows and the text about the selected title. The titles themselves are pictures.
 * @param script  The screen's script.
 * @callers Move(), BuildLists()
 */
// FUNCTION: GC471 0x005c35d0
static void ShowTitles(CSeq_Base* script)
{
    TitleData* title = Avatars()->Title(titles.at(selected[TAB_TITLE]).id);
    char note[256];
    TextField* info;
    ConvertText(title->text14, -1, note, 256);
    info = ((ListClip*)script->Movie())->FindText("imc_custom/imc_ttl/imc_ttl_exp_text/txt_ttl_exp");
    info->SetText(note);
    for (int i = 0; i < titleRows; i++) {
        if ((unsigned)titles.at(firstTitle + i).id < kFirstCategory) {
            if (titles.at(firstTitle + i).isNew) {
                titleClips[i]->FindClip("imc_new")->GotoFrame("jf_new_on", true);
            } else {
                titleClips[i]->FindClip("imc_new")->GotoFrame("jf_new_off", true);
            }
            if (firstTitle + i == selected[TAB_TITLE]) {
                titleClips[i]->GotoFrame("jf_focus_on", true);
            } else {
                titleClips[i]->GotoFrame("jf_focus_off", true);
            }
        }
    }
}

/**
 * Fills in the avatars' rows and the name and text of the selected avatar.
 * @param script  The screen's script.
 * @callers Move(), BuildLists()
 */
// FUNCTION: GC471 0x005c37f0
static void ShowAvatars(CSeq_Base* script)
{
    ItemData* avatar = Avatars()->Find(avatars.at(selected[TAB_AVATAR]).id);
    char name[256];
    char theNote[256];
    TextField* field;
    ConvertText(avatar->text0C, -1, name, 256);
    field = ((ListClip*)script->Movie())->FindText("imc_custom/imc_avt/imc_avt_name_text/txt_avt_name");
    field->SetText(name);
    ConvertText(avatar->text10, -1, name, 256);
    field = ((ListClip*)script->Movie())->FindText("imc_custom/imc_avt/imc_avt_name2_text/txt_avt_name");
    field->SetText(name);
    ConvertText(avatar->note, -1, theNote, 256);
    field = ((ListClip*)script->Movie())->FindText("imc_custom/imc_avt/imc_avt_exp_text/txt_avt_exp");
    field->SetText(theNote);
    for (int i = 0; i < avatarRows; i++) {
        avatar = Avatars()->Find(avatars.at(firstAvatar + i).id);
        if (avatar->text10[0] == 0) {
            avatarClips[i]->FindClip("imc_avt_list1")->GotoFrame("jf_avt_list1a", true);
            avatarClips[i]->FindClip("imc_avt_list2")->GotoFrame("jf_avt_list2a", true);
            ConvertText(avatar->name, -1, name, 256);
            field = avatarClips[i]->FindText("imc_avt_list1/imc_avt_list1_text/txt_avt_list1");
            field->SetText(name);
            field = avatarClips[i]->FindText("imc_avt_list2/imc_avt_list2_text/txt_avt_list2");
            field->SetText(name);
        } else {
            avatarClips[i]->FindClip("imc_avt_list1")->GotoFrame("jf_avt_list1b", true);
            avatarClips[i]->FindClip("imc_avt_list2")->GotoFrame("jf_avt_list2b", true);
            ConvertText(avatar->text0C, -1, name, 256);
            field = avatarClips[i]->FindText("imc_avt_list1/imc_avt_list1b_text_a/txt_avt_list1_a");
            field->SetText(name);
            field = avatarClips[i]->FindText("imc_avt_list2/imc_avt_list2b_text_a/txt_avt_list2_a");
            field->SetText(name);
            ConvertText(avatar->text10, -1, name, 256);
            field = avatarClips[i]->FindText("imc_avt_list1/imc_avt_list1b_text_b/txt_avt_list1_b");
            field->SetText(name);
            field = avatarClips[i]->FindText("imc_avt_list2/imc_avt_list2b_text_b/txt_avt_list2_b");
            field->SetText(name);
        }
        if (avatars.at(firstAvatar + i).isNew) {
            avatarClips[i]->FindClip("imc_new")->GotoFrame("jf_new_on", true);
        } else {
            avatarClips[i]->FindClip("imc_new")->GotoFrame("jf_new_off", true);
        }
        if (firstAvatar + i == selected[TAB_AVATAR]) {
            avatarClips[i]->GotoFrame("jf_focus_on", true);
        } else {
            avatarClips[i]->GotoFrame("jf_focus_off", true);
        }
    }
}

/**
 * Shows for each row of the titles either the clip of a title or that of a heading.
 * @callers CCustomTask::OnFrameLabel(), Move()
 */
// FUNCTION: GC471 0x005c3e10
static void ShowTitleRows()
{
    for (int i = 0; i < titleRows; i++) {
        if ((unsigned)titles.at(firstTitle + i).id >= kFirstCategory) {
            titleClips[i]->SetVisible(false);
            headingClips[i]->SetVisible(true);
        } else {
            titleClips[i]->SetVisible(true);
            headingClips[i]->SetVisible(false);
        }
    }
}

// FUNCTION: GC471 0x005c3ee0
void CCustomTask::Draw()
{
    DrawList* list;
    Lists()->Take(&list);
    DrawCall command;
    command.draw = DrawLists;
    AddDrawCall(list, 1400.0f, command);
    Lists()->Give(list);
    Talker()->QueueDraw();
    CSeqTaskBase::Draw();
}

/**
 * Whether the player can already choose a song in the song list.
 * @param song  Song id.
 * @return True when it is in CNesysCommTask::Songs().
 * @callers GiveEntryBonus()
 */
// FUNCTION: GC471 0x005c3fa0
static bool HasSong(int song)
{
    bool result = false;
    const std::vector<SongChoice> songs = *CurrentSession()->Songs();
    for (unsigned i = 0; i < songs.size(); i++) {
        if (songs.at(i).id == song) {
            result = true;
        }
    }
    return result;
}

// FUNCTION: GC471 0x005c4050
void CCustomTask::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    char strengthLabel[64];
    sprintf(strengthLabel, "tg_gs%d_decision", selected[TAB_MOTORS]);
    if (CompareText(frame->name, "tg_decision") == 0 || CompareText(frame->name, strengthLabel) == 0) {
        if (tab == TAB_AVATAR) {
            moving = false;
            decided = true;
            finished = true;
            for (int i = 0; i < avatarRows; i++) {
                avatarClips[i]->SetVisible(false);
            }
            drawAvatars = false;
            ShowArrow(false);
        } else {
            moving = false;
            decided = true;
        }
    } else if (CompareText(frame->name, "tg_avt_fi") == 0) {
        moving = false;
        for (int i = 0; i < avatarRows; i++) {
            avatarClips[i]->SetVisible(true);
        }
        drawAvatars = true;
        ShowArrow(true);
    } else if (CompareText(frame->name, "tg_ttl_fi") == 0) {
        moving = false;
        ShowTitleRows();
        drawTitles = true;
        ShowArrow(true);
    } else if (CompareText(frame->name, "tg_navi_fi") == 0) {
        moving = false;
        for (int i = 0; i < navigatorRows; i++) {
            navigatorClips[i]->SetVisible(true);
        }
        drawNavigators = true;
        ShowArrow(true);
    } else if (CompareText(frame->name, "tg_gst_fi") == 0) {
        moving = false;
    } else if (CompareText(frame->name, "tg_custom_start") == 0) {
        Talker()->Open(false);
    }
    CSeqTaskBase::OnFrameLabel(clip, frame);
}

/** Puts the confirmed choices into the game's options, and the strength into the player's records. Never waits. */
// FUNCTION: GC471 0x005c4430
static int KeepChoices(CSeq_Base* script)
{
    if (hasMotorTab) {
        Session* session = CurrentSession();
        session->SetVibration((chosenStrength + 2) % 4);
        session->SetVibrationChanges(session->VibrationChanges() + 1);
    }
    Options()->avatarId = avatars.at(chosenAvatar).id;
    Options()->titleId = titles.at(chosenTitle).id;
    Options()->navigatorId = navigators.at(chosenNavigator).id;
    Talker()->Close();
    return 1;
}

/**
 * Moves the cursor of the open tab. Every list starts again at its other end.
 *
 * On the titles it steps over headings.
 * @param script     The screen's script.
 * @param target     Wanted row, one before or after the present one. -1 and the row after the last are allowed.
 * @param toHeading  Titles only: goes on to the next heading first. Down leads to the first title of the next kind, up
 *                   to the last title of the kind before.
 * @return False when the list has only one choice.
 * @effects On the motors' tab the motors are set up again with the new strength.
 * @callers Choosing()
 */
// FUNCTION: GC471 0x005c4500
static bool Move(CSeq_Base* script, int target, bool toHeading)
{
    if (tab == TAB_AVATAR) {
        if (avatarCount > 1) {
            GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
            selected[tab] = (target + avatarCount) % avatarCount;
            Scroll();
            ShowAvatarBar(script);
            ShowAvatars(script);
            ShowArrow(true);
        } else {
            return false;
        }
    } else if (tab == TAB_TITLE) {
        if (titleCount > 2) {
            int step = target - selected[tab];
            int row = (target + titleCount) % titleCount;
            if (toHeading) {
                while (true) {
                    if ((unsigned)titles.at(row).id >= kFirstCategory) {
                        break;
                    }
                    row = (row + step + titleCount) % titleCount;
                }
            }
            while (true) {
                if ((unsigned)titles.at(row).id < kFirstCategory) {
                    break;
                }
                row = (row + step + titleCount) % titleCount;
            }
            GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
            selected[tab] = row;
            Scroll();
            ShowTitleBar(script);
            ShowTitles(script);
            ShowTitleRows();
            ShowArrow(true);
        } else {
            return false;
        }
    } else if (tab == TAB_NAVIGATOR) {
        if (navigatorCount > 1) {
            GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
            selected[tab] = (target + navigatorCount) % navigatorCount;
            Scroll();
            ShowNavigatorBar(script);
            ShowNavigators(script);
            ShowArrow(true);
        } else {
            return false;
        }
    } else {
        GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
        selected[tab] = (target + 4) % 4;
        ShowStrength(script);
        Motors()->Restart();
        motorsChanged = true;
    }
    return true;
}

/**
 * Opens another tab.
 *
 * Leaving the navigators or the motors without a decision takes the cursor back to where it was. On the avatars and
 * titles it stays.
 * @param script  The screen's script.
 * @param wanted  A #CustomTab, or -1 or #TAB_COUNT, which do nothing. Guests step over the titles.
 * @return False when there is no such tab.
 * @callers Choosing()
 * @quirk The two shorter booster guides for guests are never shown. They belong to the titles' tab, which guests cannot
 *        open.
 */
// FUNCTION: GC471 0x005c4780
static bool ChangeTab(CSeq_Base* script, int wanted)
{
    Session* sessionNo = CurrentSession();
    if (wanted < 0 || wanted >= TAB_COUNT) {
        return false;
    }
    int oldTab = tab;
    int curNewTab = wanted;
    if (curNewTab == TAB_TITLE && !sessionNo->SignedIn()) {
        if (oldTab < wanted) {
            curNewTab = TAB_NAVIGATOR;
        } else if (wanted < oldTab) {
            curNewTab = TAB_AVATAR;
        } else {
            return false;
        }
    }
    if (curNewTab == TAB_MOTORS && !hasMotorTab) {
        return false;
    }
    GuideVoice()->Start(SOUND_EFFECT, "SE_MOVE", false, 0, 0, NULL);
    if (oldTab == TAB_NAVIGATOR) {
        if (navigatorBefore != -1 && navigatorBefore != selected[TAB_NAVIGATOR]) {
            selected[TAB_NAVIGATOR] = navigatorBefore;
            Scroll();
            ShowNavigators(script);
        }
    } else {
        navigatorBefore = selected[TAB_NAVIGATOR];
    }
    if (oldTab == TAB_AVATAR) {
        script->Movie()->Goto("jf_avt_fo");
    } else if (oldTab == TAB_TITLE) {
        script->Movie()->Goto("jf_ttl_fo");
    } else if (oldTab == TAB_NAVIGATOR) {
        script->Movie()->Goto("jf_navi_fo");
    } else {
        script->Movie()->Goto("jf_gst_fo");
    }
    if (curNewTab == TAB_AVATAR) {
        script->Movie()->Goto("jf_avt_fi");
        if (hasMotorTab) {
            script->Movie()->Goto("jf_tab3_avatar");
        } else {
            script->Movie()->Goto("jf_tab_avatar");
        }
        script->Movie()->Goto("jf_tx_avt");
    } else if (curNewTab == TAB_TITLE) {
        script->Movie()->Goto("jf_ttl_fi");
        if (hasMotorTab) {
            script->Movie()->Goto("jf_tab3_title");
        } else {
            script->Movie()->Goto("jf_tab_title");
        }
        script->Movie()->Goto("jf_tx_ttl");
    } else if (curNewTab == TAB_NAVIGATOR) {
        script->Movie()->Goto("jf_navi_fi");
        if (hasMotorTab) {
            script->Movie()->Goto("jf_tab3_navi");
        } else {
            script->Movie()->Goto("jf_tab_navi");
        }
        script->Movie()->Goto("jf_tx_navi");
    } else {
        script->Movie()->Goto("jf_gst_fi");
        if (hasMotorTab) {
            script->Movie()->Goto("jf_tab3_gs");
        } else {
            script->Movie()->Goto("jf_tab_gs");
        }
        script->Movie()->Goto("jf_tx_gs");
    }
    for (int i = 0; i < avatarRows; i++) {
        avatarClips[i]->SetVisible(false);
    }
    for (int i = 0; i < titleRows; i++) {
        titleClips[i]->SetVisible(false);
        headingClips[i]->SetVisible(false);
    }
    for (int i = 0; i < navigatorRows; i++) {
        navigatorClips[i]->SetVisible(false);
    }
    ShowArrow(false);
    drawAvatars = false;
    drawTitles = false;
    drawNavigators = false;
    if (curNewTab == TAB_AVATAR) {
        ShowAvatarBar(script);
    } else if (curNewTab == TAB_TITLE) {
        ShowTitleBar(script);
    } else if (curNewTab == TAB_NAVIGATOR) {
        ShowNavigatorBar(script);
    } else if (curNewTab == TAB_MOTORS) {
        ShowStrength(script);
    }
    if (oldTab == TAB_MOTORS) {                        // back to the confirmed strength
        selected[TAB_MOTORS] = chosenStrength;
        Motors()->Restart();
        motorsChanged = true;
    }
    if (oldTab == TAB_TITLE && curNewTab != TAB_TITLE) {
        if (sessionNo->SignedIn() || hasMotorTab) {
            Common2D()->ShowControls(3, 1, 5, 11, true);
        } else {
            Common2D()->ShowControls(2, 1, 11, 0, true);
        }
    } else if (oldTab != TAB_TITLE && curNewTab == TAB_TITLE) {
        if (sessionNo->SignedIn() || hasMotorTab) {
            Common2D()->ShowControls(3, 3, 5, 11, true);
        } else {
            Common2D()->ShowControls(2, 3, 11, 0, true);
        }
    }
    tab = curNewTab;
    return true;
}

// FUNCTION: GC471 0x005c4c90
void CCustomTask::Term()
{
    VoiceTask()->Stop();
    std::vector<OwnedChoice>().swap(avatars);
    std::vector<OwnedChoice>().swap(titles);
    if (headings != NULL) {
        delete headings;
        headings = NULL;
    }
    for (std::vector<EntryBonus>::iterator it = bonuses.begin(); it != bonuses.end(); ++it) {
        switch ((*it).kind) {
        case 0: {
            MenuPicture* picture = (MenuPicture*)(*it).picture;
            if (picture != NULL) {
                delete picture;
                picture = NULL;
            }
            break;
        }
        case 1: {
            CSelectMusicInformation* picture = (CSelectMusicInformation*)(*it).picture;
            if (picture != NULL) {
                delete picture;
                picture = NULL;
            }
            break;
        }
        }
    }
    std::vector<EntryBonus>().swap(bonuses);
    std::vector<Present>().swap(presents);
    VoiceTask()->SetMovie(MoviePtr(0));
    NavigatorOfGame()->Reset();
    CSeqTaskBase::Term();
}

/**
 * Writes a line for the developers. Empty in the original, ours writes to the log.
 * @param format  Text with places as for `printf`.
 */
// EXTERN: GC471 0x006314f0
void SoundLog(const char* format, ...);

// FUNCTION: GC471 0x005c4f70
void CCustomTask::Init()
{
    if (Test()->showMemory) {
        PROCESS_MEMORY_COUNTERS memory;
        GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof(memory));
        SoundLog("memory : %d(k) - CCustomTask::Init()\n", memory.WorkingSetSize >> 10);
    }
    CSeqTaskBase::Init();
    CVarArray* row = config->Table("MovieList")->At(0)->Row();
    ConvertText(row->Text(0), -1, movieFile, 128);
    nextBonus = 0;
    bonuses.clear();
    nextPresent = 0;
    presents.clear();
    drawChosen = false;
    drawAvatars = false;
    drawTitles = false;
    drawNavigators = false;
    headings = NULL;
}

/**
 * Confirms the row under the cursor and starts the animation of the decision.
 *
 * CCustomTask::OnFrameLabel() notes when that has ended. An avatar ends the screen, so it also stops the clock. A
 * navigator says a line, but not when the time is up.
 * @param script  The screen's script.
 * @effects Sets navigatorBefore to -1, on every tab.
 * @callers Choosing()
 */
// FUNCTION: GC471 0x005c5050
static void Decide(CSeq_Base* script)
{
    navigatorBefore = -1;
    if (tab == TAB_AVATAR) {
        chosenAvatar = selected[tab];
        GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
        if (Rule()->alternate == 0) {
            Common2D()->time->Clear();
            Common2D()->time->Hide();
        }
        avatarClips[chosenAvatar - firstAvatar]->FindClip("imc_avt_csr")->GotoFrame("jf_decision", true);
        Common2D()->HideControls();
        VoiceTask()->Stop();
    } else if (tab == TAB_TITLE) {
        chosenTitle = selected[tab];
        GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
        titleClips[chosenTitle - firstTitle]->FindClip("imc_ttl_csr")->GotoFrame("jf_decision", true);
    } else if (tab == TAB_NAVIGATOR) {
        chosenNavigator = selected[tab];
        GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
        if (0.0f < timeLeft || Rule()->alternate != 0) {
            int line = 10;
            if (Region() == 1) {
                line = 11;
            }
            VoiceTask()->Clear();
            if (SpeaksAbroad(navigators.at(chosenNavigator).id)) {
                NavigatorOfGame()->Choose(navigators.at(chosenNavigator).id, true);
                VoiceTask()->Say(VOICE_NAVIGATOR, navigators.at(chosenNavigator).id, 8, line, 0, true, -1, NULL);
            }
        }
        navigatorClips[chosenNavigator - firstNavigator]->FindClip("imc_navi_csr")->GotoFrame("jf_decision", true);
    } else {
        chosenStrength = selected[tab];
        GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
        char label[64];
        sprintf(label, "jf_gs%d_decision", chosenStrength);
        script->Movie()->Goto(label);
        sprintf(label, "jf_tab_gs_img_%d", chosenStrength);
        script->Movie()->Goto(label);
    }
}

/** Opens the list of avatars, starts the clock at 45.9 seconds and has the navigator explain. Never waits. */
// FUNCTION: GC471 0x005c53d0
static int BeginChoosing(CSeq_Base* script)
{
    if (Rule()->alternate == 0) {
        timeLeft = 45.9f;
        Common2D()->time->Set((int)timeLeft, true, 5);
        SHOW_LIMIT(Common2D());
    }
    decided = false;
    moving = false;
    finished = false;
    for (int i = 0; i < avatarRows; i++) {
        avatarClips[i]->SetVisible(true);
    }
    drawAvatars = true;
    ShowArrow(true);
    Session* session = CurrentSession();
    Common2D()->ShowControls(3, 1, 5, 11, false);
    if (SpeaksAbroad(navigators.at(chosenNavigator).id)) {
        VoiceTask()->Say(VOICE_NAVIGATOR, navigators.at(chosenNavigator).id, 8, 0, 0, true, -1, NULL);
        if (hasMotorTab) {
            VoiceTask()->Say(VOICE_NAVIGATOR, navigators.at(chosenNavigator).id, 8, 3, 0, false, -1, NULL);
        } else {
            VoiceTask()->Say(VOICE_NAVIGATOR, navigators.at(chosenNavigator).id, 8, 4, 0, false, -1, NULL);
        }
    } else {
        VoiceTask()->Say(VOICE_SYSTEM, navigators.at(chosenNavigator).id, 8, 0, 0, true, -1, NULL);
    }
    return 1;
}

/** Waits for a button or the end of the clock on the page about the boosters. */
// FUNCTION: GC471 0x005c55c0
static int WaitBoosterHelp(CSeq_Base* script)
{
    bool done = false;
    if (Rule()->alternate == 0 && timeLeft > 0.0f) {
        timeLeft = max(timeLeft - LIMIT_SECONDS(), 0.0f);
        Common2D()->time->Set((int)timeLeft, false, 5);
        if (timeLeft <= 0.0f) {
            done = true;
        }
    }
    if (Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) {
        done = true;
    }
    if (done) {
        GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
        if (Rule()->alternate == 0) {
            Common2D()->time->Clear();
            Common2D()->time->Hide();
        }
        Common2D()->HideControls();
        VoiceTask()->Stop();
        return 1;
    }
    return 0;
}

/** Starts the clock of the page about the boosters at 15.9 seconds and has a navigator explain it. Never waits. */
// FUNCTION: GC471 0x005c5730
static int ShowBoosterHelp(CSeq_Base* script)
{
    if (Rule()->alternate == 0) {
        timeLeft = 15.9f;
        Common2D()->time->Set((int)timeLeft, false, 5);
        SHOW_LIMIT(Common2D());
    }
    Common2D()->ShowControls(4, 13, 0, 0, false);
    Session* session = CurrentSession();
    if (Region() == 0) {
        VoiceTask()->Say(VOICE_NAVIGATOR, GuestNavigator(), 21, 0, 0, true, -1, NULL);
        VoiceTask()->Say(VOICE_NAVIGATOR, GuestNavigator(), 21, 2, 0, false, -1, NULL);
        VoiceTask()->Say(VOICE_NAVIGATOR, GuestNavigator(), 21, 1, 0, false, -1, NULL);
    } else {
        VoiceTask()->Say(VOICE_NAVIGATOR, 1, 21, 0, 0, true, -1, NULL);
        VoiceTask()->Say(VOICE_NAVIGATOR, 1, 21, 1, 0, false, -1, NULL);
    }
    return 1;
}

// FUNCTION: GC471 0x004420d0
int TitleList::IndexOfTitle(int id) const
{
    int index = 0;
    for (const_iterator i = begin(); i != end(); ++i, index++) {
        if (i->id == id) {
            return index;
        }
    }
    return 1;
}

/**
 * Waits for the headings, then fills the lists and makes the clips of their rows.
 *
 * Also gives all navigators in the list to NavigatorWindow::Load(). A guest and a new card begin with navigator 33.
 */
// FUNCTION: GC471 0x005c5870
static int BuildLists(CSeq_Base* script)
{
    if (!headings->Loaded()) {
        return 0;
    }
    Session* session = CurrentSession();
    tab = TAB_AVATAR;
    if (session->SignedIn()) {
        script->Movie()->Goto("jf_tab_title_off");     // unlike a guest's, it can be chosen
    }
    script->Movie()->Goto("jf_tab_navi_off");
    hasMotorTab = HasHeadphones();
    if (hasMotorTab) {
        script->Movie()->Goto("jf_tab3");
    }
    script->Movie()->GotoAt("imc_tab/imc_tab_tri_l", "jf_tab_tri_on");
    script->Movie()->GotoAt("imc_tab/imc_tab_tri_r", "jf_tab_tri_on");

    session->ListAvatars(&avatars);
    std::sort(avatars.begin(), avatars.end(), AvatarBefore);
    avatarCount = avatars.size();
    chosenAvatar = avatars.IndexOf(session->AvatarId());
    selected[TAB_AVATAR] = chosenAvatar;
    firstAvatar = 0;
    avatarRows = min(ROWS, avatarCount);
    for (int i = 0; i < avatarRows; i++) {
        avatarClips[i] = ((ListMovie*)script->Movie())->Attach("mc_avt_list_link", 10000 + i, "imc_scroll_dds");
        avatarClips[i]->SetVisible(false);
        AcMatrix matrix;
        float height = 55.0f;
        float top = (ROWS - avatarRows) * 0.5f * height;
        matrix = Translation(0.0f, top + 393.0f + i * height, 0.0f);
        avatarClips[i]->SetMatrix(&matrix);
    }

    session->ListTitles(&titles);
    SortTitles(&titles, true);
    titleCount = titles.size();
    chosenTitle = titles.IndexOfTitle(session->TitleId());
    selected[TAB_TITLE] = chosenTitle;
    firstTitle = 0;
    titleRows = min(ROWS, titleCount);
    for (int i = 0; i < titleRows; i++) {
        titleClips[i] = ((ListMovie*)script->Movie())->Attach("mc_ttl_list_link", 20000 + i, "imc_scroll_dds");
        titleClips[i]->SetVisible(false);
        headingClips[i] = ((ListMovie*)script->Movie())->Attach("mc_index_list_link", 30000 + i, "imc_scroll_dds");
        headingClips[i]->SetVisible(false);
        AcMatrix matrix;
        float height = 55.0f;
        float top = (ROWS - titleRows) * 0.5f * height;
        matrix = Translation(0.0f, top + 393.0f + i * height, 0.0f);
        titleClips[i]->SetMatrix(&matrix);
        matrix = Translation(0.0f, top + 414.0f + i * height, 0.0f);
        headingClips[i]->SetMatrix(&matrix);
    }

    session->ListNavigators(&navigators);
    std::sort(navigators.begin(), navigators.end(), NavigatorBefore);
    navigatorCount = navigators.size();
    if (!session->SignedIn() || (session->SignedIn() && session->IsFirstVisit())) {
        chosenNavigator = navigators.IndexOf(33);
        selected[TAB_NAVIGATOR] = chosenNavigator;
    } else {
        chosenNavigator = navigators.IndexOf(session->LastNavigator());
        selected[TAB_NAVIGATOR] = chosenNavigator;
    }
    navigatorBefore = selected[TAB_NAVIGATOR];
    firstNavigator = 0;
    navigatorRows = min(ROWS, navigatorCount);
    for (int i = 0; i < navigatorRows; i++) {
        navigatorClips[i] = ((ListMovie*)script->Movie())->Attach("mc_navi_list_link", 40000 + i, "imc_scroll_dds");
        navigatorClips[i]->SetVisible(false);
        AcMatrix matrix;
        float height = 55.0f;
        float top = (ROWS - navigatorRows) * 0.5f * height;
        matrix = Translation(0.0f, top + 393.0f + i * height, 0.0f);
        navigatorClips[i]->SetMatrix(&matrix);
    }
    for (std::vector<OwnedChoice>::iterator it = navigators.begin(); it != navigators.end(); ++it) {
        NavigatorOfGame()->Load(it->id);
    }
    NavigatorOfGame()->Choose(navigators.at(chosenNavigator).id, true);

    if (hasMotorTab) {
        int strength = Rule()->vibration;
        if (session->SignedIn() && session->Vibration() != -1) {
            strength = session->Vibration();
        }
        chosenStrength = (strength + 2) % 4;
        selected[TAB_MOTORS] = chosenStrength;
        motorsChanged = false;
        char label[64];
        sprintf(label, "jf_tab_gs_img_%d", chosenStrength);
        script->Movie()->Goto(label);
    }
    arrowClip = ((ListMovie*)script->Movie())->Attach("mc_list_tri_link", 50000, "imc_scroll_dds");
    ShowArrow(false);
    Scroll();
    ShowAvatars(script);
    ShowTitles(script);
    ShowNavigators(script);
    ShowAvatarBar(script);
    return 1;
}

/** Has a navigator speak about the presents, once. */
// FUNCTION: GC471 0x005c6170
static int SayPresent(CSeq_Base* script)
{
    CCustomTask* task = (CCustomTask*)script->task;
    if (task->greeting == 1) {
        VoiceTask()->Say(VOICE_NAVIGATOR, GuestNavigator(), 6, 2, 0, true, -1, NULL);
        task->greeting = 2;
    }
    return 1;
}

/**
 * Gives the presents of a running collaboration, and jumps on when the player does not take part.
 *
 * Only with a card and not in tournament mode. The card must have a record of the partner game at least as new as
 * Campaign::version, unless Campaign::gameId is negative. Things the player has are not given again. A player who takes
 * part but has everything goes on as well, only with an empty list. Our program has no collaborations.
 */
// FUNCTION: GC471 0x005c61c0
static int GivePresents(CSeq_Base* script)
{
    int nothing = 1;
    Session* theSession = CurrentSession();
    if (Offers()->HasCollaboration() && theSession->SignedIn() && Rule()->alternate == 0) {
        if (Offers()->gameId < 0) {
            nothing = 0;
        } else {
            CardEvent* event = theSession->EventOf(0);
            if (event != NULL && event->value00[0] != 0 && Offers()->version <= event->value0C) {
                nothing = 0;
            }
        }
        if (nothing == 0) {
            bool given;
            Present present;
            for (int j = 0; j < 8; j++) {
                given = false;
                present.kind = Offers()->presentKind[j];
                present.id = Offers()->presentId[j];
                switch (present.kind) {
                case 1:
                    if (!theSession->HasAvatar(present.id)) {
                        theSession->GiveAvatar(present.id);
                        given = true;
                    }
                    break;
                case 2:
                    if (!theSession->HasTitle(present.id)) {
                        theSession->GiveTitle(present.id);
                        given = true;
                    }
                    break;
                case 3:
                    if (!theSession->HasNavigator(present.id)) {
                        theSession->GiveNavigator(present.id);
                        given = true;
                    }
                    break;
                }
                if (given) {
                    presents.push_back(present);
                    nothing = 0;
                }
            }
        }
    }
    return nothing;
}

/** Has a navigator speak about the bonus of a new card, once. */
// FUNCTION: GC471 0x005c6350
static int SayBonus(CSeq_Base* script)
{
    CCustomTask* task = (CCustomTask*)script->task;
    if (task->greeting == 1) {
        VoiceTask()->Say(VOICE_NAVIGATOR, GuestNavigator(), 5, 4, 0, true, -1, NULL);
        task->greeting = 2;
    }
    return 1;
}

/**
 * Gives a new card its coins and songs, and jumps on when there is nothing to show.
 *
 * `expconfig.cfg` names the coins (ExpConfig::bonusCoins) and songs. The coins are added to CGameData::unknownD1C, the
 * coins won in this game, and the songs are unlocked for good. Also gives items, which are not shown: three SAFE
 * to a guest or new card, and in tournament mode 99 of each item to everybody.
 */
// FUNCTION: GC471 0x005c63a0
static int GiveEntryBonus(CSeq_Base* script)
{
    int nothing = 1;
    Session* theSession = CurrentSession();
    if (Rule()->alternate == 0) {
        if (!theSession->SignedIn() || (theSession->SignedIn() && theSession->IsFirstVisit())) {
            theSession->GiveGoods(1, 3);
        }
    } else {
        for (unsigned id = 1; id < 22; id++) {
            theSession->GiveGoods(id, 99);
        }
    }
    if (theSession->SignedIn() && theSession->IsFirstVisit() && Rule()->alternate == 0) {
        if (Exp()->bonusCoins > 0) {
            EntryBonus bonus;
            MenuPicture* picture = new MenuPicture;
            picture->Load("data/2d_boost/menu/coin.dds");
            bonus.kind = 0;
            bonus.picture = picture;
            bonus.value = Exp()->bonusCoins;
            bonuses.push_back(bonus);
            Options()->unknownD1C += Exp()->bonusCoins;
            nothing = 0;
        }
        for (int i = 0; i < Exp()->bonusCount; i++) {
            int song = Exp()->bonusSongs.at(i);
            if (!CanGetSong(song) || HasSong(song)) {
                continue;
            }
            SongData* data = Avatars()->Song(song);
            CSelectMusicInformation* pictureValue = new CSelectMusicInformation;
            pictureValue->Load(data);
            EntryBonus bonusNo;
            bonusNo.kind = 1;
            bonusNo.picture = pictureValue;
            bonusNo.value = song;
            bonuses.push_back(bonusNo);
            theSession->BuySong(song);
            nothing = 0;
        }
    }
    return nothing;
}

/**
 * One frame of the choosing. Goes on when the avatar is confirmed and the motors are ready.
 *
 * Up or down on both boosters at once jumps to another kind of title. The clock does not run in tournament mode.
 */
// FUNCTION: GC471 0x005c6650
static int Choosing(CSeq_Base* script)
{
    Rule();
    if (motorsChanged) {
        int step = Motors()->Setup((selected[TAB_MOTORS] + 2) % 4);
        if (step == MOTORS_READY || step == MOTORS_FAILED) {
            motorsChanged = false;
        }
    }
    if (moving) {
        ;                              // wait for the movie
    } else if (decided) {
        if (finished && !motorsChanged) {
            return 1;
        }
        if (tab != TAB_AVATAR && Test()->unknown78[0] == 0) {
            if (ChangeTab(script, TAB_AVATAR)) {
                moving = true;
            }
        }
        decided = false;
    } else {
        bool decide = false;
        if (Rule()->alternate == 0 && timeLeft >= 0.0f) {
            timeLeft = max(timeLeft - LIMIT_SECONDS(), 0.0f);
            Common2D()->time->Set((int)timeLeft, true, 5);
            if (timeLeft <= 0.0f) {
                decide = true;
            }
        }
        if (Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) {
            decide = true;
        }
        if (decide) {
            Decide(script);
            moving = true;
        } else if (Inputs()->IsMenuPressed(EITHER_LEFT)) {
            if (ChangeTab(script, tab - 1)) {
                moving = true;
            }
        } else if (Inputs()->IsMenuPressed(EITHER_RIGHT)) {
            if (ChangeTab(script, tab + 1)) {
                moving = true;
            }
        } else if (Inputs()->IsMenuPressed(BOTH_UP)) {
            Move(script, selected[tab] - 1, true);
        } else if (Inputs()->IsMenuPressed(EITHER_UP)) {
            Move(script, selected[tab] - 1, false);
        } else if (Inputs()->IsMenuPressed(BOTH_DOWN)) {
            Move(script, selected[tab] + 1, true);
        } else if (Inputs()->IsMenuPressed(EITHER_DOWN)) {
            Move(script, selected[tab] + 1, false);
        }
    }
    return 0;
}

// FUNCTION: GC471 0x00441fd0
const char* CCustomTask::ConfigPath()
{
    if (Region() == 0) {
        return "data/task_cfg/custom.cfg";
    } else {
        return "data/task_cfg/custom_eng.cfg";
    }
}

/** The end of the script: waits for ever. Closing the task ends it. */
static SeqCommand waitForever[] = {
    SeqDelay(1000.0f),
    SeqSkip(-1),
};

/**
 * The screen's script.
 *
 * 1. A new card's bonuses, one window after the other.
 * 2. The presents of a collaboration, in the same way.
 * 3. The page about the boosters, for new players.
 * 4. The choosing, see Choosing().
 * 5. KeepChoices(), then the task closes itself.
 */
// GLOBAL: GC471 0x0080b878
static SeqCommand customScript[] = {
    SeqBegin(),
    SeqDo(ForgetBackground),
    SeqIf(GiveEntryBonus, "CHECK_COLLABORATE"),
    SeqDo(ResetGreeting),
    SeqWait(BonusesLoaded),
    SeqDo(OpenBackground),

    SeqAt("CHECK_NEXT_BONUS"),
    SeqIf(NextBonus, "CHECK_COLLABORATE"),
    SeqWait(BonusShown),
    SeqRun(SayBonus),
    SeqDelay(3.0f),
    SeqWait(HideBonus),
    SeqDelay(0.5f),
    SeqGoTo("CHECK_NEXT_BONUS"),

    SeqAt("CHECK_COLLABORATE"),
    SeqIf(GivePresents, "START_CUSTOMIZE_PROCESS"),
    SeqDo(ResetGreeting),
    SeqWait(GreetPresents),
    SeqDo(OpenBackground),

    SeqAt("CHECK_NEXT_PRESENT"),
    SeqIf(NextPresent, "START_CUSTOMIZE_PROCESS"),
    SeqWait(PresentShown),
    SeqRun(SayPresent),
    SeqDelay(3.0f),
    SeqWait(HidePresent),
    SeqDelay(0.5f),
    SeqGoTo("CHECK_NEXT_PRESENT"),

    SeqAt("START_CUSTOMIZE_PROCESS"),
    SeqDo(ResetGreeting),
    SeqWait(LoadParts),
    SeqWait(BuildLists),
    SeqDo(OpenBackground),
    SeqIfSkip(KnowsBoosters, 8),
    SeqPlay("jf_bst_start"),
    SeqWaitLabel("tg_bst_start"),
    SeqDelay(0.5f),
    SeqWait(ShowBoosterHelp),
    SeqWait(WaitBoosterHelp),
    SeqPlay("jf_bst_end"),
    SeqWaitLabel("tg_bst_end"),
    SeqPlay("jf_custom_start"),
    SeqWaitLabel("tg_custom_start"),
    SeqWait(ShowChosen),
    SeqDelay(0.5f),
    SeqWait(BeginChoosing),
    SeqWait(Choosing),
    SeqWait(HideChosen),
    SeqPlay("jf_custom_end"),
    SeqWaitLabel("tg_custom_end"),
    SeqWait(KeepChoices),
    SeqDo(CloseBackground),
    SeqDelay(1.0f),
    SeqDo(CloseTask),
    SeqGo(waitForever),
    SeqFinish(),
};

// FUNCTION: GC471 0x005c42c0
void CCustomTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        {
            SeqSetup setup = { customScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, movieFile, "", 0 };
            CSeq_Base* script = new CSeq_Base;
            script->Setup(this, &setup);
            scripts.push_back(script);
        }
        state = TASK_RUNNING;
        break;
    }
    CSeqTaskBase::Update();
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00442160 ??_GCCustomTask@@UAEPAXI@Z
// FUNCTION: GC471 0x004439e0 ??_ECCustomTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x004439f0 ??_ECCustomTask@@WEI@AEPAXI@Z
// FUNCTION: GC471 0x004495d0 ??_GCTitleCategory@@UAEPAXI@Z
