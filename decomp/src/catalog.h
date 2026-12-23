/**
 * @file
 * The lists of what the game has: songs, avatars, skins, items, titles, messages, tap sounds and navigators.
 *
 * CTuneGameParamManager reads them from `data/boot` at the start of the program. They never change after that. What
 * a player owns is a different matter, see CNesysCommTask.
 *
 * Every list has rows with an `id`. The id is the number that saves, settings and other code use. It is not the place
 * in the list. The fields stand in the order of memory. The order in the file is the one in which
 * CTuneGameParamManager::Load() reads them.
 *
 * All texts are zero-terminated and belong to the list. If the file has a text in Japanese and English, a row keeps
 * only the one for the Region(). Most texts for the screen are converted with LocalText(). The names of avatars, skins,
 * items and tap sounds stay as they are in the file.
 *
 * Names of types and fields are working names, except CTuneGameParamManager.
 */
#pragma once
#include "vector.h"

/**
 * A song. 180 bytes, from `stage_param.dat`.
 *
 * The four difficulties of an array are 0 Simple, 1 Normal, 2 Hard, 3 Extra.
 */
struct SongData {
    int id;                        ///< Song id. 900 to 925 are the entries for a random draw, see #kind.
    char* title;                   ///< +04 Title. Only the panel for a new song uses it: the menus show pictures.
    char* art;                     ///< +08 Start of the names of the song's pictures, `<art>_menu.dds` in
                                   ///< `data/stage/2d` for the song list.
    char* artist;                  ///< +0C Artist. Nothing in the decompiled source reads it.
    char* text10;                  ///< +10 Game or label the song comes from. Nothing in the decompiled source reads
                                   ///< it.
    char* sortKey;                 ///< +14 Sorts the list by title: small letters, digits or half-width kana.
    int genre;                     ///< +18 Genre, 0 to 7. Decides the folder in the song list.
    char* time;                    ///< +1C A text, by our working name the length. Nothing in the decompiled source
                                   ///< reads it.
    int level[4];                  ///< +20 Level by difficulty, shown as it is up to 15. More than 15 is shown as 15. A
                                   ///< player can only choose levels up to CNesysCommTask::LevelLimit().
    char* tempo;                   ///< +30 Tempo as a text, shown after `BPM`. The chart has its own numbers.
    int musicVolume[4];            ///< +34 Volume of the music by difficulty, in percent.
    int shotVolume[4];             ///< +44 Volume of the hit audio by difficulty, in percent.
    int unknown54;                 ///< +54 Added to the input delay during the song, in ms. 0 for every song.
    int previewStart;              ///< +58 Where the preview in the song list begins, in ms.
    int previewEnd;                ///< +5C Where the preview begins to fade out, in ms.
    int skin;                      ///< +60 Skin id for a player who keeps the default skin, 0.
    int kind;                      ///< +64 What is special about the song, see below.
                                   ///<
                                   ///< | Value | Meaning |
                                   ///< |---|---|
                                   ///< | 2, 4, 8, 9, 10 | Shows staff roll 1, 2, 3, 4 or 5, see SubtitleSet::Start() |
                                   ///< | 3 | Not a song, but a random draw in the song list |
                                   ///< | 5, 6, 7 | The tutorial of region 0, 1 or 2, see Region() |
                                   ///< | others | Nothing |
    char* folder;                  ///< +68 Start of the names of the sound files. Despite the name not a folder.
    char* music[4];                ///< +6C What follows #folder in the name of the music, by difficulty:
                                   ///< `<folder><music>_BGM.wav`.
    char* shots[4];                ///< +7C The same for the hit audio: `<folder><shots>_SHOT.wav`.
    char* chart[4];                ///< +8C Name of the chart file by difficulty. Empty for a difficulty that does not
                                   ///< exist.
    char* text9C;                  ///< +9C Added to the chart's name outside Japan, such as `_hk`. Our program empties
                                   ///< it.
    int price;                     ///< +A0 How the song is opened when the network is there. 0 is open to all. Any
                                   ///< other song has to be won first. Below 0 a player with a card sees it as locked
                                   ///< until then, above 0 nobody sees it. Never used as a price.
    int offline;                   ///< +A4 1 when the song can be played without the network.
    int overseas;                  ///< +A8 1 when the song exists outside Japan. Our program sets it for all songs.
    char* textAC;                  ///< +AC A text. Nothing in the decompiled source reads it.
    int firstInGenre;              ///< +B0 Not 0 lists the song a second time, in an extra folder in front of the
                                   ///< genres.
};

/** An avatar. 88 bytes, from `player.dat`. */
struct ItemData {
    // EXTERN: GC471 0x0043bed0 ??0ItemData@@QAE@XZ
    int id;                        ///< +00 Avatar id.
    char* key;                     ///< +04 Name of its small picture, `data/2d_boost/avatar/<key>.dds`.
    char* name;                    ///< +08 Name in one line.
    char* text0C;                  ///< +0C First line of the name when it is shown in two lines.
    char* text10;                  ///< +10 Second line. Empty when #name fits into one line of the list.
    int unknown14;                 ///< +14 How it is made: 0 sprite, 1 model. Becomes Avatar::kind.
    char* text18;                  ///< +18 File of the picture, for a sprite only. This and the next two are in
                                   ///< `data/model`.
    char* text1C;                  ///< +1C File of the picture's parts, `.uvb`, or of the model, `.tumo`.
    char* text20;                  ///< +20 File of the animation, `.efcb2`, or of the model's motion, `.tusc`.
    int size;                      ///< +24 Size in the song, in thousandths.
    Color color;                   ///< +28 Its color, 0 to 1 for each part. Also colors the target and the feedback.
                                   ///< Linked games take colors by player number instead, but keep this alpha.
    int look;                      ///< +38 #AvatarLook flags for a model or sprite, and 0x10 for a picture without
                                   ///< filter.
    int gaugeLimit;                ///< +3C The gauge cannot rise above this, in percent. Usually 100.
    int unknown40;                 ///< Unknown. Stands between the gauge numbers in the file. Nothing in the decompiled
                                   ///< source reads it.
    int unknown44;                 ///< Nothing in the decompiled source reads it.
                                   ///< @unsure Perhaps the clear border. It is 70 for the usual avatars, but the score
                                   ///< has its own 70.
    int gaugePercent;              ///< +48 How fast the gauge rises, in percent. Does not change losses. Usually 100.
    int enabled;                   ///< +4C 1 when this version of the game has it. Others cannot be owned or chosen.
    char* note;                    ///< +50 How to get it. Shown on the customize screen.
    int order;                     ///< +54 Place in the list on the customize screen. The id decides between equal
                                   ///< ones.
};
/** Another name for ItemData. Nothing in the decompiled source uses it. */
typedef ItemData AvatarData;

/** A skin: the look of the notes. 24 bytes, from `skin.dat`. */
struct SkinData {
    int id;                        ///< Skin id. 0 is the default, which takes SongData::skin.
    char* name;                    ///< +04 Name of its small picture, `data/2d_boost/skin/<name>.dds`.
    char* text08;                  ///< +08 Name on the screen, the same in every language.
    char* text0C;                  ///< +0C Folder of its files in `data/skin`. See CLoaderSkin.
    int enabled;                   ///< +10 1 when this version of the game has it.
    char* note;                    ///< +14 Description on the screen.
};

/** An item that is used up in play. 20 bytes, from `item.dat`. */
struct GoodsData {
    int id;                        ///< +00 Item id, the value of PlayOptions::itemMode. 0 stands for no item.
    char* name;                    ///< +04 Name of its small picture, `data/2d_boost/item/<name>.dds`.
    char* text08;                  ///< +08 Name on the screen, the same in every language.
    int enabled;                   ///< +0C 1 when this version of the game has it.
    char* note;                    ///< +10 Description on the screen.
};

/** A player title. 40 bytes, from `title.dat`. */
struct TitleData {
    int id;                        ///< Title id. 0 is the title everybody has.
    char* name;                    ///< +04 Name of its picture, `data/2d_boost/title/<name>.dds`.
    char* text08;                  ///< +08 Added to #name outside Japan.
    char* text0C;                  ///< +0C The title itself as a text. Nothing reads it, because titles are pictures.
    int enabled;                   ///< +10 1 when this version of the game has it.
    char* text14;                  ///< +14 What it is for. Shown on the customize screen and when it is won.
    char* note;                    ///< +18 The next goal, shown when the title is won. Empty for none.
    int kind;                      ///< +1C Group on the customize screen. 12 and 20 to 26 are won with certain songs,
                                   ///< see #unknown24. All others have their rule in `reward.cpp`.
    int unknown20;                 ///< Song id. Counts for the kinds 20 to 26 with the rules 1 to 4.
    int unknown24;                 ///< What to do for the kinds 12 and 20 to 26:
                                   ///<
                                   ///< | Rule | The title is won with |
                                   ///< |---|---|
                                   ///< | 1 | 100 plays of the song, all difficulties together |
                                   ///< | 2 | S or better on Simple, Normal and Hard |
                                   ///< | 3 | S++ on these three |
                                   ///< | 4 | 1,000,000 points on these three |
                                   ///< | 5, 6, 7 | One play of a song from contest list 1, 2 or 3 in `expconfig.cfg` |
                                   ///<
                                   ///< The rules 1 to 4 need kind 20 to 26 and a play of the song in this game.
};

/** A message for local matching: a short text the players send each other. 24 bytes, from `message.dat`. */
struct MessageData {
    int id;                        ///< Message id.
    char* name;                    ///< +04 Name of its picture, `data/2d_boost/message/<name>.dds`.
    char* text08;                  ///< +08 Added to #name outside Japan.
    char* text;                    ///< +0C The message. Shown above and below the chosen one, which is a picture.
    int enabled;                   ///< +10 1 when this version of the game has it.
    bool isDefault;                ///< +14 Offered to a player who has no messages of his own, see
                                   ///< CNesysCommTask::ListMessages(). The file has it the other way round: 0 is true.
};

/** A set of tap sounds. 40 bytes, from `se.dat`. */
struct SoundSetData {
    int id;                        ///< Id of the set. 0 is the set everybody has.
    char* name;                    ///< +04 Name of its small picture, `data/2d_boost/se/<name>.dds`.
    char* files[6];                ///< +08 Despite the name not only sounds:
                                   ///<
                                   ///< | Index | Meaning |
                                   ///< |---|---|
                                   ///< | 0 | Name in one line |
                                   ///< | 1, 2 | Name in two lines. 2 is empty when one line is enough |
                                   ///< | 3 | Sound of an AD-LIB |
                                   ///< | 4, 5 | First and second tap sound |
                                   ///<
                                   ///< The sounds are names for CSoundManager::FindSound().
    int enabled;                   ///< +20 1 when this version of the game has it.
    char* note;                    ///< +24 Description on the screen.
};

/** A navigator: the figure that speaks to the player. 56 bytes, from `navigator.dat`. */
struct NavigatorData {
    int id;                        ///< Navigator id. Its folder has this number plus 1, see CLoaderNavigatorTexture.
    int voice;                     ///< +04 Where it speaks with its own voice: 0 nowhere, 1 in Japan, 2 in every
                                   ///< region. Where it does not, navigator 1 speaks.
    int gift;                      ///< +08 Whether it can speak before a player has chosen a navigator: 0 never, 1 in
                                   ///< Japan, 2 in every region. See ListGuides(). What a new player owns does not
                                   ///< depend on it.
    bool unknown0C;                ///< Unknown. Read from the file, but nothing in the decompiled source uses it.
    bool hasFace;                  ///< +0D It has a second picture with moving eyes and mouth, `face.dds`.
    int group;                     ///< +10 Sorts the list on the customize screen: first by this, then by #priority,
                                   ///< then by #id.
    int priority;                  ///< +14 Place inside #group. Low numbers come first.
    int enabled;                   ///< +18 1 when this version of the game has it.
    char* icon;                    ///< +1C Name of its small picture, `data/2d_boost/navigator/<icon>.dds`.
    char* key;                     ///< +20 Part of the names of its folder and voice files.
    char* name;                    ///< +24 Name in one line.
    char* first;                   ///< +28 First line of the name when it is shown in two lines.
    char* second;                  ///< +2C Second line. Empty when #name fits into one line of the list.
    char* artist;                  ///< +30 The artist who drew it. A text of its own on the customize screen.
    char* note;                    ///< +34 Description on the customize screen.
};

/**
 * All lists of this file. 104 bytes. The program has one, Avatars().
 *
 * The functions that look for an id go through the list from the start and return NULL for an unknown one.
 */
class CTuneGameParamManager {
public:
    /** Makes empty lists. The numbers of the highest ids stay unset until Load(). */
    CTuneGameParamManager() throw();
    /** Frees the lists. */
    // EXTERN: GC471 0x0043bea0 ??_GCTuneGameParamManager@@UAEPAXI@Z
    virtual ~CTuneGameParamManager();
    /**
     * Loads one list per call, in the order of the fields below. Called once per frame at the start of the program.
     *
     * A missing file gives an empty list.
     * @return True when all are there. Further calls do nothing.
     */
    bool Load();
    /** Whether all eight lists have been loaded. */
    bool IsLoaded();
    /** Frees all lists. Load() would start again after that. */
    void Free();

    /**
     * Finds a song.
     * @param id  Song id.
     * @return The song, or NULL.
     * @callers The menus, the song and the player's records, in many places
     */
    SongData* Song(int id);
    /**
     * Finds an avatar.
     * @param id  Avatar id.
     * @return The avatar, or NULL.
     * @callers FindItem(), the customize screen, the drawing of the song and the player's records
     */
    ItemData* Find(int id);
    /**
     * Finds a skin.
     * @param id  Skin id.
     * @return The skin, or NULL.
     * @callers The song settings, the player's records and CLoaderSkin
     */
    SkinData* Skin(int id);
    /**
     * Finds an item.
     * @param id  Item id.
     * @return The item, or NULL.
     * @callers The song settings
     */
    GoodsData* Goods(int id);
    /**
     * Finds a title.
     * @param id  Title id.
     * @return The title, or NULL. Also NULL for the headings that SortTitles() puts between the ids.
     * @callers The customize screen, the reward screen and the player's records
     */
    TitleData* Title(int id);
    /**
     * Finds a message.
     * @param id  Message id.
     * @return The message, or NULL.
     * @callers CPanel_Message::UpdateNames(), CNesysCommTask::ListMessages()
     */
    MessageData* Message(int id);
    /**
     * Finds a set of tap sounds.
     * @param id  Id of the set.
     * @return The set, or NULL.
     * @callers CSoundManager::SetTapSound(), the song settings and the player's records
     */
    SoundSetData* SoundSet(int id);
    /**
     * Finds a navigator.
     * @param id  Navigator id.
     * @return The navigator, or NULL.
     * @callers SpeaksAbroad(), NavigatorWindow::Draw(), the customize screen, the voices and the player's records
     */
    NavigatorData* Navigator(int id);

    // Each list has its length, its rows and the highest id in it.
    int loaded;                    ///< +04 Lists loaded so far, 0 to 8. Also says which is next.
    int songCount;                 ///< +08 Number of songs.
    SongData* songs;               ///< +0C The songs, in the order of the file.
    int lastSong;                  ///< +10 Highest song id. Tables with one entry per id have this size plus 1.
    int count;                     ///< +14 Number of avatars.
    ItemData* items;               ///< +18 The avatars, not items.
    int lastAvatar;                ///< +1C Highest avatar id.
    int skinCount;                 ///< +20 Number of skins.
    SkinData* skins;               ///< +24 The skins.
    int lastSkin;                  ///< +28 Highest skin id.
    int goodsCount;                ///< +2C Number of items.
    GoodsData* goods;              ///< +30 The items.
    int lastGoods;                 ///< +34 Highest item id.
    int titleCount;                ///< +38 Number of titles.
    TitleData* titles;             ///< +3C The titles.
    int lastTitle;                 ///< +40 Highest title id.
    int messageCount;              ///< +44 Number of messages.
    MessageData* messages;         ///< +48 The messages.
    int lastMessage;               ///< +4C Highest message id. Nothing in the decompiled source reads it.
    int soundSetCount;             ///< +50 Number of tap sound sets.
    SoundSetData* soundSets;       ///< +54 The sets of tap sounds.
    int lastSoundSet;              ///< +58 Highest id of a set.
    int navigatorCount;            ///< +5C Number of navigators.
    NavigatorData* navigators;     ///< +60 The navigators.
    int lastNavigator;             ///< +64 Highest navigator id.
};
/** Another name for CTuneGameParamManager. Nothing in the decompiled source uses it. */
typedef CTuneGameParamManager AvatarTable;

/** The one object with all lists, made when first asked for. The name says avatars, but it has everything. */
// EXTERN: GC471 0x00401300
CTuneGameParamManager* Avatars();
