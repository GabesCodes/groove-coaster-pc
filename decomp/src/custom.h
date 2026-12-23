/**
 * @file
 * The first screen of a game: avatar, title, navigator and strength of the boosters' motors.
 *
 * Before that it hands out the bonus of a new card and the presents of a collaboration. CGameTask starts it, and
 * CSelectGameTask follows.
 */
#pragma once
#include "difficulty.h"
#include "flow.h"

/**
 * The customize screen. 296 bytes.
 *
 * The confirmed choices end up in CGameData::avatarId, CGameData::titleId and CGameData::navigatorId. All lists and
 * cursors are variables of `custom.cpp`, so there can be only one of these.
 */
class CCustomTask : public CSeqTaskBase {
public:                            // 296 bytes
    /** Sets nothing up, that is done by Init(). */
    CCustomTask();
    /** Does nothing, that is done by Term(). */
    virtual ~CCustomTask();
    /** Requests the movie of the settings file and empties the lists of bonuses and presents. */
    virtual void Init();
    /** Starts the screen's script once the movie is loaded, then runs it a frame further. */
    virtual void Update();
    /** Draws the movie, the item pictures in front of it and the navigator behind it. */
    virtual void Draw();
    /** Frees lists and pictures, stops the navigator's voice and drops the pictures of all navigators. */
    virtual void Term();
    /**
     * Whether the finished task can be removed.
     * @return 1 when it has no child task and the pictures of headings and bonuses are not being loaded, otherwise 0.
     */
    virtual int NoChildren();
    /** Ends the screen, same as CSeqTaskBase::Close(). */
    virtual void Close();
    /** Settings file of the screen: `custom.cfg` in Japan, `custom_eng.cfg` elsewhere. */
    virtual const char* ConfigPath();
    /**
     * Reacts to the end of the movie's animations.
     *
     * Shows the list of the opened tab, brings in the navigator and notes a finished decision. A decision on the
     * avatars ends the choosing. On the other tabs it leads back to the avatars.
     * @param clip   Clip that reached the label.
     * @param frame  Frame with the label.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    int greeting;                  ///< +A4 The line about bonuses or presents: 0 not needed, 1 still to be said,
                                   ///< 2 said.
    char movieFile[128];           ///< +A8 Path of the movie, from the first row of `MovieList`.
};

/**
 * A picture file for the window of a new card's bonus. 44 bytes, working name.
 *
 * GiveEntryBonus() makes one for the picture of the coins. The unlock shop, which is not decompiled, uses it too.
 */
class MenuPicture {                // 44 bytes, working name
public:
    /** Makes an empty picture. */
    MenuPicture();
    /** Frees the texture, also in the middle of loading. */
    ~MenuPicture();
    /**
     * Starts loading a file. Does nothing if one is loaded or being loaded already.
     * @param path  Path of the `.dds` file.
     * @return False only when `path` is NULL.
     * @callers GiveEntryBonus()
     */
    bool Load(const char* path);
    /**
     * Whether the picture can be drawn. Has to be asked until it says yes, because it also ends the loading.
     * @return True when the picture is ready. False while it loads and when Load() was never called.
     * @callers CCustomTask::NoChildren(), BonusesLoaded()
     */
    bool Loaded();
    /**
     * Draws the whole picture around a point.
     * @param x      Center in pixels.
     * @param y      Center in pixels.
     * @param scale  1 for the picture's own size, which is drawn unfiltered.
     * @param alpha  0 invisible to 1 solid.
     * @return False when the picture is not ready.
     * @callers DrawEntryBonus()
     */
    bool Draw(float x, float y, float scale, float alpha);
    /** The texture. Without data until Loaded() has said yes. */
    Texture* Picture();

private:
    /** Frees the texture and the file. Called by the destructor. */
    void Drop();

    bool ready;                    ///< +00 The texture can be drawn.
    Texture texture;               ///< +04 The picture.
    gw::GWResource* file;          ///< +28 The file while it loads, otherwise NULL.
};

/**
 * The headings between the titles of the list, as one picture sheet. 44 bytes.
 *
 * A heading is a part of 256 x 32 pixels, see titleRects. The customize screen owns the only one, see headings.
 */
class CTitleCategory {             // 44 bytes
public:
    /** Makes an empty sheet. */
    CTitleCategory();
    /** Frees the sheet, also in the middle of loading. */
    virtual ~CTitleCategory();
    /**
     * Starts loading the sheet for this region.
     * @return False when it is being loaded already.
     * @callers LoadParts()
     */
    bool Load();
    /**
     * Whether nothing is being loaded. Also ends the loading.
     * @return False while the file loads. True afterwards, and also when Load() was never called.
     * @callers CCustomTask::NoChildren(), BuildLists()
     */
    bool Loaded();
    /**
     * Draws a heading around a point.
     * @param device  Direct3D device.
     * @param row     Id of the list row: #kFirstCategory plus TitleData::kind, less than 32 kinds.
     * @param x       Center in pixels.
     * @param y       Center in pixels.
     * @param scaleX  Factor for the width. With both factors 1 the picture is drawn unfiltered.
     * @param scaleY  Factor for the height.
     * @param alpha   0 invisible to 1 solid.
     * @callers DrawLists()
     */
    void Draw(IDirect3DDevice9* device, int row, float x, float y, float scaleX, float scaleY, float alpha);

private:
    /** Frees the texture and the file. Called by the destructor and by Load(). */
    void Drop();

    Texture texture;               ///< +04 The sheet.
    gw::GWResource* file;          ///< +28 The file while it loads, otherwise NULL.
};
/** Rows of the list of titles with this id or a higher one are headings, not titles. */
const int kFirstCategory = 50000;
/**
 * Sorts titles by TitleData::kind, then by id.
 * @param[in,out] titles  Titles. Every id must be in the catalog.
 * @param headings        True also puts a heading before each kind. Its id is #kFirstCategory plus the kind.
 * @callers BuildLists(), FindTitles()
 */
void SortTitles(std::vector<OwnedChoice>* titles, bool headings);
