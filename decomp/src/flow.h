/**
 * @file
 * What the screens around the songs share: more builders for script tables, the card reader, the navigator, linked
 * cabinets, files from the network, the boosters' motors, and pictures for the draw list.
 *
 * Card reader, links, network and motors are boundaries. Their code is not decompiled, and our program answers for them
 * in `port/flow/`: a card that is a file, no other cabinets, no network files, no motors.
 */
#pragma once
#include "result.h"
#include "coin.h"

// ---- Builders for script tables, in addition to those of result.h and selectmusic.h

/** First row of a table with labels, #SEQ_BEGIN. */
inline SeqCommand SeqBegin() { return SeqMake(SEQ_BEGIN); }
/** Last row of a table with labels, #SEQ_FINISH. Goes back like SeqReturn(). */
inline SeqCommand SeqFinish() { return SeqMake(SEQ_FINISH); }
/**
 * A label, #SEQ_LABEL.
 * @param name  Its name. Copied, as all texts here.
 * @return The row.
 */
inline SeqCommand SeqAt(const char* name) { return SeqMake(SEQ_LABEL, 0, 0, 0, 0.0f, name); }
/**
 * Goes to a label of the same table, #SEQ_GO_LABEL.
 * @param name  Name of the label. It must exist.
 * @return The row.
 */
inline SeqCommand SeqGoTo(const char* name) { return SeqMake(SEQ_GO_LABEL, 0, 0, 0, 0.0f, name); }
/**
 * Goes to a label if a function says yes, #SEQ_IF_LABEL. Otherwise goes on.
 * @param test  The function. Everything but 0 is yes.
 * @param name  Name of the label. It must exist in the same table.
 * @return The row.
 */
inline SeqCommand SeqIf(SeqTest test, const char* name) { return SeqMake(SEQ_IF_LABEL, (void*)test, 0, 0, 0.0f, name); }
/**
 * Calls a function once and ignores what it returns, #SEQ_CALL.
 * @param call  The function.
 * @return The row.
 */
inline SeqCommand SeqRun(SeqTest call) { return SeqMake(SEQ_CALL, (void*)call); }
/**
 * Has a function called in every frame from now on, #SEQ_EACH_FRAME.
 * @param call  The function. It takes the place of the one before, NULL for none.
 * @return The row.
 */
inline SeqCommand SeqEachFrame(SeqCall call) { return SeqMake(SEQ_EACH_FRAME, (void*)call); }
/**
 * Sets the script number, #SEQ_SET. See ScriptNumber().
 * @param number  The number.
 * @return The row.
 */
inline SeqCommand SeqSet(int number) { return SeqMake(SEQ_SET, 0, 0, number); }
/**
 * Waits some frames, #SEQ_FRAMES.
 * @param count  How many.
 * @return The row.
 */
inline SeqCommand SeqFrames(int count)
{
    SeqCommand command = SeqMake(SEQ_FRAMES);
    command.flags = count;
    return command;
}
/**
 * Plays a clip of the movie from one of its labels, #SEQ_PLAY. Does not wait.
 * @param label  The label.
 * @param clip   Path of the clip.
 * @return The row.
 */
inline SeqCommand SeqPlayAt(const char* label, const char* clip)
{
    SeqCommand command = SeqPlay(label);
    command.more = clip;
    return command;
}

/**
 * The script number: one number for the whole program, which scripts set for the functions of their steps.
 *
 * Only the start screen uses it, to tell Choose() which button counts.
 * @return The number, 0 at first.
 * @callers Choose(), CSeq_Base::Step()
 */
// EXTERN: GC471 0x0040cb50
int ScriptNumber();
/**
 * Sets the script number.
 * @param number  The number.
 * @callers Begin(), CSeq_Base::Step()
 */
// EXTERN: GC471 0x0040cb60
void SetScriptNumber(int number);

/**
 * Draws the picture of an avatar, title or other thing at the place of a clip, as long as the clip exists.
 * @param movie  The movie.
 * @param shape  Path of the clip. Its origin is the place, and its alpha counts.
 * @param id     Id of the thing.
 * @param kind   Kind of thing and size, as in DrawItem().
 * @return The hook that draws. It belongs to the clip and deletes itself.
 * @callers ShowPlayer()
 * @quirk Does not check that the clip exists. The original crashes without it, our program sets no hook.
 */
// EXTERN: GC471 0x00568980
Anim::IEventHandler* SetItemPicture(MoviePtr movie, const char* shape, int id, int kind);

/** What the card reader is doing. The original also knows 4, a broken reader, which leads to the error screen. */
enum {
    CARD_NONE = 0,                 ///< Nothing.
    CARD_WAITING = 1,              ///< Waiting for a card.
    CARD_READ = 2,                 ///< A card was read, see CardReader::Number().
    CARD_OVER = 3                  ///< The wait ended without a card. The original waits up to 30 seconds.
};
/**
 * The reader for NESiCA cards. Not decompiled.
 *
 * In our program (`port/flow/saves.cpp`) there is one card, the file `arcade.sav`. It is found 1.5 seconds after the
 * start screen begins to wait, or after 10 seconds when the player had put it away.
 */
class CardReader {
public:
    /** What the reader is doing, #CARD_NONE and so on. */
    // EXTERN: GC471 0x00634db0
    int State();
    /**
     * Whether Start() makes sense now.
     * @param again  1 also says yes while a card is read. Our program ignores it.
     * @return True for #CARD_NONE and usually for #CARD_OVER. Our program only says so during the start screen.
     * @callers CardRead(), StartReading(), CDemoLoopTask::Update()
     */
    // EXTERN: GC471 0x00634d10
    bool CanStart(int again);
    /**
     * Begins to wait for a card, and forgets the last one.
     * @return False if the reader does not answer. Always true in our program.
     * @callers CardRead(), StartReading(), CDemoLoopTask::Update()
     */
    // EXTERN: GC471 0x00634f50
    bool Start();
    /**
     * Forgets the card. The original goes on waiting if it is just waiting, ours stops that too.
     * @callers DropCard(), CGameTotalTask::Update()
     */
    // EXTERN: GC471 0x00634d70
    void Stop();
    /**
     * The number of the card that was read.
     * @param[out] out  16 characters, without a 0 at the end.
     * @return False without a card, then `out` stays as it is. Always true in our program, with the number 1.
     * @callers RequestCard()
     */
    // EXTERN: GC471 0x00634dd0
    bool Number(char* out);
};
/** The card reader. */
// EXTERN: GC471 0x00406f60
CardReader* Cards();

/** The moving background of the menus, see `common3d.h`. */
// EXTERN: GC471 0x00577830
CCommon3DTask* Common3D();

/** The navigator who speaks when the player has not chosen one, see `selectgame.h`. Changes with LoopCount(). */
// EXTERN: GC471 0x005b6920
int GuestNavigator();
/** Turns of the attract loop so far: -1 before the first, 0 during it. */
int LoopCount();

/**
 * The navigator of the game with the pictures at the bottom of the screen.
 *
 * The same object and functions as NavigatorWindow in `selectgame.h`, where they are described in full.
 */
class NavigatorState {
public:
    /** Does nothing. */
    // EXTERN: GC471 0x005b6600
    void Begin();
    /** Drops the pictures of all navigators and forgets who was chosen. Called at the end of a game. */
    // EXTERN: GC471 0x005b78a0
    void Reset();
    /**
     * Makes room for a navigator's pictures. They are only loaded once Choose() is called.
     * @param navigator  Navigator id.
     * @return Always true.
     * @callers CSelectGameTask::Update(), BuildLists()
     */
    // EXTERN: GC471 0x005b7f00
    bool Load(int navigator);
    /**
     * Shows a navigator from now on.
     * @param navigator  Navigator id. Ignored when Load() was not called for it.
     * @param speaking   True for the player's own navigator, the only one that moves the mouth.
     * @return Always false.
     * @callers CSelectGameTask::Update(), ShowNavigators(), Decide(), BuildLists()
     */
    // EXTERN: GC471 0x005b6b60
    bool Choose(int navigator, bool speaking);
};
/** The navigator of the game. The same function as Talker(). */
// EXTERN: GC471 0x005b6040
NavigatorState* NavigatorOfGame();

// ---- Linked cabinets. Not decompiled

/** A player of a linked game, as the link tells it. Up to four. */
struct LinkMember {
    int avatarId;                  ///< Id of the avatar.
    int titleId;                   ///< +04 Id of the player title.
    char unknown08[0x14];          ///< Unknown. Nothing in the decompiled source uses it.
    int region;                    ///< +1C Where the player is: 1 to 47 a prefecture of Japan, 10000 and up a country.
                                   ///< CGameTask::Update() counts the regions met in event games.
    char unknown20[4];             ///< Unknown. Nothing in the decompiled source uses it.
    int unknown24;                 ///< Becomes CPlayerData::unknown18. LinkSetup::Enter() writes `eventPlace` to this
                                   ///< place of its own block, so it probably is the place in the event's ranking.
    char unknown28[0x1C];          ///< Unknown. Nothing in the decompiled source uses it.
    char name[32];                 ///< +44 Name of the player.
};
/** The rules of a linked game. */
struct LinkRules {
    char unknown00[0xE];           ///< Unknown here. HallRules in `selectgame.cpp` knows one more field.
    unsigned short stages;         ///< +0E Songs in the game.
};
/** The players of a linked game. */
struct LinkRoom {
    int unknown00;                 ///< Unknown. Nothing in the decompiled source uses it.
    int own;                       ///< +04 Number of the player at this cabinet, from 0.
    int members;                   ///< +08 How many players there are.
};
/**
 * The link to other cabinets, as the steps of a game use it. The same object as LinkPlay in `tune.h`.
 *
 * In our program a cabinet is always alone (`port/flow/offline.cpp`): the functions do nothing, and Member(), Room()
 * and Rules() give an empty object.
 */
class LinkSetup {
public:
    /**
     * Says who plays at this cabinet.
     * @param name         Name of the player.
     * @param avatarId     Id of the avatar.
     * @param titleId      Id of the player title.
     * @param event        Id of the event, 0 for a game between cabinets of one arcade.
     * @param card         Number of the card, of which 16 bytes are used, or NULL.
     * @param unknown6     Unknown. Always 0.
     * @param unknown7     CGameData::unknownD2C, which is 0 here.
     * @param unknown8     Unknown. Always 0.
     * @param eventPlace   Place of the player in the event's ranking, 0 for none.
     * @param eventPoints  Points of the player in the event.
     * @callers CGameTask::Update()
     */
    // EXTERN: GC471 0x0055f0e0
    void Enter(const char* name, int avatarId, int titleId, int event, const char* card, int unknown6, int unknown7,
               int unknown8, int eventPlace, __int64 eventPoints);
    /**
     * Looks for players in the same arcade.
     * @return 1 when the search has begun, 0 when a link is there already or impossible.
     * @callers CGameTask::Update()
     */
    // EXTERN: GC471 0x0055f420
    int OpenLocal();
    /**
     * Looks for players over the network, for an event.
     * @return As OpenLocal().
     * @callers CGameTask::Update()
     */
    // EXTERN: GC471 0x0055f780
    int OpenOnline();
    /** Leaves the linked game. Called by CGameTask::Update() after the game over. */
    // EXTERN: GC471 0x0055f750
    void Leave();
    /**
     * Tells the others that this cabinet has come to a point where all wait for each other.
     * @param point  Which one, a bit: 1 before the song is chosen. LinkPlay::Reach() lists the others.
     * @return 0 without a link in the original, always 1 in our program.
     * @callers CGameTask::Update(), CTuneGameManager::Run()
     */
    // EXTERN: GC471 0x0055f710
    int Reach(int point);
    /**
     * Whether all cabinets have come to a point.
     * @param point  As for Reach().
     * @return Not 0 when they have. Always 1 in our program.
     * @callers CGameTask::Update(), CTuneGameManager::Run()
     */
    // EXTERN: GC471 0x0055f6e0
    int AllReached(int point);
    /**
     * One of the players.
     * @param index  From 0 to LinkRoom::members - 1.
     * @return The player. NULL without a link in the original.
     * @callers CGameTask::Update()
     */
    // EXTERN: GC471 0x0055ef00
    LinkMember* Member(int index);
    /** The players' number and the own place. NULL without a link in the original. */
    // EXTERN: GC471 0x0055ef30
    LinkRoom* Room();
    /** The rules of the game. NULL without a link in the original. */
    // EXTERN: GC471 0x0055ef60
    LinkRules* Rules();
    /** Number of the game over the network, -1 when there was none. SaveChoices() logs it. */
    // EXTERN: GC471 0x0042a280
    int EventGame();
    /**
     * Whether another cabinet of the arcade gathers players. The attract loop then invites them.
     * @return Not 0 while one does. Always 0 if ExpConfig::noSpecialGame is set, and in our program.
     * @callers BeginLoop(), WaitTitle(), WaitDemo(), WaitNews(), WaitRanking(), WaitHitChart(), WaitSignature()
     */
    // EXTERN: GC471 0x0055f850
    int InTournament();
};
/** The link to other cabinets. The same function as Link(). */
// EXTERN: GC471 0x0063bb10
LinkSetup* LinkUp();

/**
 * Files that the network service has fetched, such as pictures with news. The same object as Machine in `tune.h`.
 *
 * Not decompiled. Our program has none (`port/flow/offline.cpp`).
 */
class NetworkFiles {
public:
    /**
     * Path of a picture.
     * @param number  1 is the small one of the game over screen. 0 and 2 to 9 are the large ones of the news.
     * @return The path, an empty text when there is no such picture.
     * @callers CNewsTask::Update(), CGameOverTask::Update()
     */
    // EXTERN: GC471 0x0058d740
    const char* Picture(int number);
    /**
     * Path of a text file.
     * @param number  0 is the message that runs across the screen during the attract loop.
     * @return The path, an empty text when there is no such file.
     * @callers BeginLoop()
     */
    // EXTERN: GC471 0x0058d6c0
    const char* Text(int number);
    /**
     * Keeps four numbers for the network service.
     * @param game      Campaign::gameId.
     * @param unknown2  Unknown. 0 here.
     * @param unknown3  Unknown. 0 here.
     * @param unknown4  Unknown. 0 here.
     * @callers BeginLoop()
     */
    // EXTERN: GC471 0x0058ce80
    void SetGame(int game, int unknown2, int unknown3, int unknown4);
    /**
     * Keeps a number and two texts for the network service.
     * @param slot   0 or 1. Others are ignored.
     * @param value  The number. The attract loop gives 2100.
     * @param text   Up to 16 characters, NULL for an empty text.
     * @param more   The same.
     * @callers BeginLoop()
     * @unsure What the service does with them.
     */
    // EXTERN: GC471 0x0058cda0
    void SetSlot(unsigned slot, int value, const char* text, const char* more);
};
/** The network's files. The same function as ThisMachine(). */
// EXTERN: GC471 0x0063bb20
NetworkFiles* NetFiles();

/** The two ends of CVibrationCtrl::Setup(). */
enum {
    MOTORS_READY = 13,             ///< The motors can be used.
    MOTORS_FAILED = -1             ///< They cannot. The game goes on without them.
};
/** The motors that make the boosters vibrate. Not decompiled. Our program has none: always #MOTORS_FAILED. */
class CVibrationCtrl {
public:
    /**
     * Opens the device and sets it up, one step per call.
     * @param strength  0 to 3, as ScoreRule::vibration and the player's card have it.
     * @return The step it is in. The callers ask again in the next frame until it is #MOTORS_READY or #MOTORS_FAILED.
     * @callers CGameTask::Update(), Choosing(), ResetMotors()
     */
    // EXTERN: GC471 0x00659f60
    int Setup(int strength);
    /** Has the next Setup() start from the beginning, for another strength. Called when a player tries strengths. */
    // EXTERN: GC471 0x00659f20
    void Restart();
};
/** The boosters' motors. */
// EXTERN: GC471 0x0065a6d0
CVibrationCtrl* Motors();
/** A switch of the cabinet, for SwitchDown(). */
enum {
    SWITCH_MOTORS = 19             ///< Closed when the cabinet has motors. Always open in our program.
};

/**
 * Opens a picture for the menus. ResourceBoostTexture::Request() then loads it, and gw::GWObject::Unknown() drops it.
 *
 * A function of the engine. Our program answers in `port/flow/screen.cpp`.
 * @param path      File, as `data/2d_boost/news/news_small_offline.png`.
 * @param error     Would get an error number. Always NULL, and our program ignores it.
 * @param unknown3  Unknown. Always 0.
 * @param unknown4  Unknown. Always 0.
 * @return The picture, not loaded yet. The caller owns it.
 * @callers MakeItemPictures(), CSelectGameTask::Update(), CGameOverTask::Update(), CNewsTask::Update()
 */
// EXTERN: GC471 0x00425bf0
ResourceBoostTexture* OpenPicture(const char* path, int* error, int unknown3, int unknown4);

/** A color made from four numbers. The same as in `tune.h`. */
struct DebugColor {
    /**
     * Makes a color.
     * @param red    0 to 255.
     * @param green  0 to 255.
     * @param blue   0 to 255.
     * @param alpha  0 invisible to 255 solid.
     */
    // EXTERN: GC471 0x004045c0
    DebugColor(unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha);
    /** The same bytes in two forms. */
    union {
        D3DCOLOR value;            ///< As Direct3D takes it, `0xAARRGGBB`.
        unsigned char parts[4];    ///< Blue, green, red, alpha.
    };                             ///< The color.
};
/** A rectangle, in pixels or as a part of a picture. */
struct FloatRect {
    float left;                    ///< Left edge.
    float top;                     ///< Upper edge.
    float right;                   ///< Right edge.
    float bottom;                  ///< Lower edge.
};
/** A picture for the draw list, see AddQuad(). 128 bytes. The drawing itself is in `drawlist.cpp`. */
struct __declspec(align(16)) QuadCall {
    /** Sets only #unknown70 and #unknown74, to 0. The caller has to fill in the rest. */
    // EXTERN: GC471 0x0063b730
    QuadCall();
    /** Does nothing. The texture is not owned. */
    // EXTERN: GC471 0x0063b720
    ~QuadCall();

    int kind;                      ///< What the place is measured in. Always 0, pixels of the screen.
    /** Place on the screen and part of the picture. */
    union {                        // +04
        /** The same as #rects, by name. */
        struct {
            float left;            ///< Left edge on the screen in pixels.
            float top;             ///< Upper edge on the screen in pixels.
            float right;           ///< Right edge on the screen in pixels.
            float bottom;          ///< Lower edge on the screen in pixels.
            float fromX;           ///< Left edge of the part, 0 to 1.
            float fromY;           ///< Upper edge of the part, 0 to 1.
            float toX;             ///< Right edge of the part, 0 to 1.
            float toY;             ///< Lower edge of the part, 0 to 1.
        };                         ///< The same as #rects, by name.
        FloatRect rects[2];        ///< Place on the screen in pixels, then at +14 part of the picture, 0 to 1.
    };                             ///< Place on the screen and part of the picture.
    D3DCOLOR color;                ///< +24 The picture is multiplied with it, `0xAARRGGBB`.
    IDirect3DTexture9* texture;    ///< +28 The picture. It must stay until the frame is drawn.
    int unknown2C;                 ///< Unknown. Nothing in the decompiled source uses it.
    D3DXMATRIX matrix;             ///< +30 Moves the picture. The unit matrix in the game.
    int unknown70;                 ///< 1 adds the picture to what is behind it. Always 0. Called `add` in
                                   ///< `drawlist.cpp`.
    int unknown74;                 ///< 1 scales it smoothly. Always 0. Called `clamp` in `drawlist.cpp`.
    int unknown78[2];              ///< Unknown. Nothing in the decompiled source uses it.
};
/**
 * Puts a picture into the draw list of this frame.
 * @param list   The list.
 * @param depth  Larger numbers are in front. The screens use 1400, above their movies.
 * @param quad   The picture. Copied.
 * @callers CSelectGameTask::Draw(), CGameOverTask::Draw(), CNewsTask::Draw()
 */
// EXTERN: GC471 0x00425c20
void AddQuad(DrawList* list, float depth, const QuadCall& quad);
