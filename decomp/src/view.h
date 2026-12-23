/**
 * @file
 * One song from loading to its result: CTuneGameManager, which keeps the clock, the camera and everything that is
 * drawn.
 *
 * The class is spread over many files. `tune.cpp` has the steps from loading to the result, `view.cpp` clock and
 * camera, `feedback.cpp` the judging of a frame and what answers the player. Drawing is in `frame.cpp` (one frame of
 * the course), `track.cpp` (lines), `marks.cpp` (notes), `scenery.cpp` and `back.cpp` (models and background),
 * `avatar.cpp`, `burst.cpp` and `hud.cpp`. The sprites are made in `setup.cpp`.
 *
 * Words used here:
 * - **Song time**: ms since the song's first frame, always `frame * 1000 / 60`.
 * - **Course** or **path**: the line on which the avatar flies. Lengths in space are in the chart's own unit.
 * - **RGBA color**: an `int` with red in the highest byte and alpha in the lowest, as in the chart files.
 * - **Chain level**: 0 below a chain of 10, 1 below 100, else 2, see ScoreState::ChainLevel().
 * - **Item**: the item in play, CGameData::itemMode.
 */
#pragma once
#include <deque>
#include "stage.h"
#include "sprite.h"

struct D3DXVECTOR3;
struct D3DXMATRIX;
struct Note;
class Judge;
class Sprite;
class ScoreState;
class Avatar;
class CLoaderSkin;
class CLoaderStage;
class CLoaderCommonEffect;
class CLoaderCommonTexture;

/**
 * How far another player's avatar is drawn ahead of the own one in a linked game, in ms along the path.
 *
 * Only with `ChangePlayerPosition` of `system.cfg` (JudgeConfig::spreadPlayers). CTuneGameManager::DrawStage() changes
 * both numbers in every drawn frame and uses their sum.
 */
struct PlayerGap {
    float ahead;                   ///< Follows the difference of the scores by at most 4 ms a frame. 666 at most, below
                                   ///< 0 behind.
    float slide;                   ///< What was left over at the last cut of the chart. Goes back to 0 by 5 ms a frame.
};

/**
 * Eight copies of one trail animation, used in turn. 0x24 bytes.
 *
 * While a sustained note is held, small sprites fly off. CTuneGameManager::MakeSprites() makes one of these for each
 * different pair of Note::unknown20 and Note::unknown24, and CTuneGameManager::FindMarkSprite() takes sprites from it.
 */
struct MarkSprites {
    /** Frees the list. The sprites belong to the SpriteManager. */
    // EXTERN: GC471 0x004385a0 ??1MarkSprites@@QAE@XZ
    ~MarkSprites();
    /**
     * Makes the eight sprites from the skin's animations.
     * @param page       Picture, Note::unknown20, counted from 14.
     * @param animation  Animation of the skin, Note::unknown24.
     */
    MarkSprites(int page, int animation);
    /**
     * The next copy, if this is the wanted animation.
     * @param page       Picture that is wanted.
     * @param animation  Animation that is wanted.
     * @return A sprite, which may still be in use from eight calls earlier. NULL if this set is another animation.
     * @callers CTuneGameManager::FindMarkSprite()
     */
    Sprite* Next(int page, int animation);

    int page;                      ///< Picture, as in Note::unknown20.
    int animation;                 ///< Animation, as in Note::unknown24.
    int next;                      ///< Copy that Next() gives out next, 0 to 7.
    std::vector<Sprite*> sprites;  ///< The eight copies. Not owned.
};

class CTuneGameManager;
/** Another name of the class, for older code. */
typedef CTuneGameManager GameView;
/**
 * Loads, runs and draws one song. There is one object for the whole program, see Tune().
 *
 * CGameMainTask uses it for a game and CDemoPlayTask for the demo of the attract loop. Both do the same: Start() once,
 * Run() in every Update(), QueueDraw() in every Draw() and Free() at the end.
 *
 * The judge and the score of `judge.h` and `score.h` see this object as StageSet.
 */
class CTuneGameManager {
public:
    /** Makes an idle object with no song, and resets the managers of sprites, models, signs and staff rolls. */
    CTuneGameManager();
    /** Does nothing of its own. Free() has already freed the song. */
    virtual ~CTuneGameManager();
    // The life of one play, tune.cpp.
    /**
     * Begins a song: makes an empty StageData and the avatars, and sets the step to #STEP_WAIT_OTHERS.
     *
     * Song, difficulty, players and item come from Options(). Free() must have been called since the last song.
     * @effects Asks for fresh item pictures, see CheckDevice(). Sets the input delay. Writes a line to the TuneLog if
     *          `DebugProfiler` is on.
     * @callers CGameMainTask::Update(), LoadDemo()
     */
    void Start();
    /**
     * One frame of the song, from the first loading step to the end. #TuneStep lists what each step does.
     *
     * In #STEP_PLAY it compares the players' scores, looks for the end of the song, stores the result, and otherwise
     * calls SyncMusic(), UpdateFrame() and UpdateFeedback() and moves on sprites, avatars, sparks and the tutorial.
     *
     * The song is over when StageData::duration has passed. With the item BREAK it is also over two seconds after the
     * tenth MISS. Then the result has no clear and no clear bonus, whatever the gauge says.
     * @effects Counts #frame. Sets #pass, so that QueueDraw() knows what to draw. Exchanges scores with linked
     *          machines. At the end adds a PlayResult to each player, except in the tutorial and the demo. Only that of
     *          the player of this machine is filled in.
     * @callers CGameMainTask::Update(), CGameMainTask::NoChildren(), CDemoPlayTask::NoChildren(), RunDemo(),
     *          WaitDemoSong()
     * @quirk Waits forever in #STEP_SOUND if the music is missing. Our program ends with a message instead.
     * @quirk Presses and releases the space bar for Windows while the music loads, to keep the screen saver away.
     * @quirk One play in ten seconds of the song "honey" has another picture and other music, see #secondHoney.
     */
    void Run();
    /**
     * Hands the drawing of this frame to the draw list, with depth 500. Draws nothing itself.
     *
     * Which function will draw depends on #pass, which is then set back to 0. So nothing is drawn in a frame in which
     * Run() did not ask for it.
     * @callers CGameMainTask::Draw(), CDemoPlayTask::Draw()
     */
    void QueueDraw();
    /**
     * Frees everything of the song and goes back to #STEP_IDLE. Can also break off a song.
     * @effects Stops the music, switches the cabinet's lamps off and drops the input recorders.
     * @callers CGameMainTask::Term(), CDemoPlayTask::Term()
     */
    void Free();
    /**
     * Loads the common pictures of the effects, #textures 11 to 13. Call every frame.
     * @return True when they are there.
     * @callers Run()
     */
    bool LoadTextures();
    /**
     * Loads the common animations of the effects, not only of a boost, and sets up both banks of the SpriteManager.
     *
     * Bank 0 is `efcdata.dat`: results, hints and signs. Bank 1 is `effect.dat`: notes, avatar lights and sparks. Call
     * every frame.
     * @return True when they are there.
     * @callers Run()
     */
    bool LoadBoost();
    /**
     * Loads the chart and makes a Judge and a ScoreState for each player. Call every frame.
     *
     * In the demo the judge plays by itself, see Judge::SetAuto().
     * @return True when everything is ready.
     * @effects Makes an input recorder for the player of this machine. Clears the sparks.
     * @callers Run()
     * @quirk The file name is a local array that is gone when the loader reads it in later frames. Our program keeps
     *        it.
     */
    bool LoadStage();
    /**
     * Loads the pictures of the skin, #textures and #pages from 15 on, and makes the sprites. Call every frame.
     *
     * Skin 0 stands for the one that the song brings.
     * @return True when everything is ready.
     * @callers Run()
     */
    bool LoadSkin();
    /**
     * Loads the avatars of all players. Call every frame.
     * @return True when all are there. They have then been put into their first pose.
     * @callers Run()
     */
    bool AvatarsLoaded();
    /** Draws the introduction, #pass 2. The same as DrawLoading(). Called by DrawIntroPass(). */
    void DrawEarly();
    /** Draws the warm up, #pass 1. The same as DrawWarmUp(). Called by DrawLoadPass(). */
    void DrawLoad();
    /**
     * Draws everything once, nearly invisible, and covers it with the color `BGColor` of `system.cfg`.
     *
     * This brings patterns, models, pictures and signs onto the graphics card, so that nothing has to be uploaded
     * during play. It happens in one frame, when the music has been loaded.
     * @callers DrawLoad()
     */
    void DrawWarmUp();
    /**
     * Draws the help page in front of the song: how the note kinds of this chart are played.
     * @callers DrawEarly()
     */
    void DrawLoading();
    /**
     * Moves the music back in step with the frames.
     *
     * The music should be at the song time less `GameTimeOffset` (-24 ms in the installed file, so it plays 24 ms
     * ahead). It is moved when it is off by more than `SkipMargin` (48 ms), and in any case every `SkipInterval` frames
     * (180, three seconds). This stops when the last note of every lane has passed.
     * @callers Run()
     * @quirk Reads the entry before the first one of a lane without notes. Our program skips such a lane.
     */
    void SyncMusic();
    /**
     * Turns the pages of the tutorial and switches between showing and trying, by a fixed list of times.
     *
     * Does nothing outside #MODE_TUTORIAL.
     * @effects Judge::SetAuto() and Judge::ClearAuto() of the last judge.
     * @callers Run()
     */
    void UpdateTutorial();
    /** The step of the song, a #TuneStep. */
    // EXTERN: GC471 0x00440d50
    int Step();
    /**
     * The difficulty being played: 0 Simple, 1 Normal, 2 Hard, 3 Extra. Read through the global function of that name.
     */
    int Difficulty();
    /**
     * Whether the song can be ended now, because no file is being loaded.
     *
     * A task that wants to close calls Run() until this says yes.
     * @return False from #STEP_CREATE to #STEP_SOUND_WAIT.
     * @callers CGameMainTask::NoChildren(), CDemoPlayTask::NoChildren()
     */
    bool Interruptible();
    /**
     * Works out clock, beat, place on the path and camera for the next frame, fields #step to #facing.
     *
     * The time is `(frame + frameOffset) * 1000 / 60`, cut to whole ms. With the item MIRROR the picture is flipped
     * left to right, with REVERSE also top to bottom.
     * @callers Run()
     */
    void UpdateFrame();
    /** The camera of the current frame. */
    ViewPoint& View();
    /** The avatar's place on the path one frame earlier. */
    Vec3& Before();
    /** The avatar's place on the path now. */
    Vec3& Here();
    /**
     * Draws a line of 0.075 width through points in space, for the two strands of a scratch.
     * @param points  The points. NULL draws nothing.
     * @param count   Number of points. Beyond about 680 the rest is left out.
     * @param color   RGBA color.
     * @callers DrawNotes()
     */
    void DrawRibbon(const D3DXVECTOR3* points, int count, int color);
    /**
     * Draws a band that goes from a part of the path to one side, for a slide hold.
     * @param start   Beginning, in ms of song time.
     * @param end     End, in ms.
     * @param first   RGBA color at the beginning.
     * @param second  RGBA color at the end.
     * @param x       Added to every point.
     * @param y       Added to every point.
     * @param z       Added to every point.
     * @param across  From the path to the other edge of the band.
     * @callers DrawNotes()
     */
    void DrawBand(float start, float end, int first, int second, float x, float y, float z, const Vec3* across);
    /**
     * Draws a part of the path, see DrawPath().
     * @param start   Beginning, in ms of song time.
     * @param end     End, in ms.
     * @param first   RGBA color at the beginning.
     * @param second  RGBA color at the end.
     * @param x       Added to every point.
     * @param y       Added to every point.
     * @param z       Added to every point.
     * @param width   Width of the line, or -1 for one pixel.
     * @callers DrawNotes() for holds, DrawStage() for the course
     */
    void DrawTrack(float start, float end, int first, int second, float x, float y, float z, float width);
    /**
     * Draws two parallel bands along the path, for a dual hold.
     *
     * They reach from 0.2 (`kPairInner`) to 0.5 (`kPairOuter`) on both sides of it and are turned to the camera.
     * Nothing is drawn if the part has too many points for the line buffer of 4096.
     * @param start   Beginning, in ms of song time.
     * @param end     End, in ms.
     * @param first   RGBA color at the beginning.
     * @param second  RGBA color at the end.
     * @callers DrawNotes()
     */
    void DrawPair(float start, float end, int first, int second);
    /**
     * Draws the course with everything on it: line, notes, effects, avatars and the signs of a linked game.
     *
     * The line is drawn some beats ahead and back, see StageData::routeSpan, and pulses with the beat. After
     * StageData::finish the whole course fades in within 100 ms. The own avatar has the color of the RouteKey. NO WAY
     * and NOTHING hide the line.
     *
     * The other players of a linked game are drawn beside the own path, unless the item is ALONE or NO INFO or the
     * operator has set ScoreRule::alternate.
     *
     * From a chain of 10 on the own avatar leaves up to four fading copies behind it. Their
     * distance and size grow with the chain, up to 1000.
     *
     * The lists of the SpriteManager are drawn from back to front: 2 bursts, trails and sparks, 0 symbols of notes (the
     * only one with depth test), 1 marks for MISS, AD-LIB and so on, 3 lights behind the avatars, 4 MISS of other
     * players.
     * @effects Changes #gaps, #cut, #places, #spread and #trailPart, and counts #hitFrames down. So in the original all
     *          of these depend on being drawn exactly once per frame.
     * @callers Draw()
     * @quirk With the left arrow key held, the other players' lines are drawn in full length instead of a third. This
     *        is a leftover of the developers, and there is no such key on the cabinet.
     */
    void DrawStage();
    /**
     * Judges and scores the next frame and starts the sounds and sprites that answer the player.
     *
     * 1. Judge::Update() and ScoreState::Update() for the player of this machine. The others come over the network.
     * 2. The sounds of free taps and AD-LIBs, and Judge::IsMuted() for the hit audio.
     * 3. Trails that fly off while a sustained note is held: every 4 frames, for a beat note every 5 and for a scratch
     *    every 6.
     * 4. A small sprite that flies off behind the avatar every 16 frames, every 8 at chain level 2. How far it flies
     *    comes from StageData::routeBeats.
     * @effects Uses rand().
     * @callers Run()
     * @quirk The loop that keeps #firstOpen up to date has no effect, because nothing else reads that list.
     * @quirk On a sustained note's exact first millisecond Note::PathIndex() gives -1, and the entry before the path is
     *        read. Our program takes the first one.
     */
    void UpdateFeedback();
    /**
     * Draws one frame of play, #pass 3: DrawBehind(), DrawScenery(), DrawStage(), DrawBurst() and DrawHud().
     *
     * The burst is left out with the item NO INFO, with `NotRenderFeverEffect` of `debug.cfg` and when the player has
     * chosen look 2 of the score display. NO INFO and `NotRenderHud` hide the display.
     * @callers DrawPlayPass()
     */
    void Draw();
    /** Draws what is behind the course: DrawBackground() and DrawPatterns(). Called by Draw(). */
    void DrawBehind();
    /**
     * Fills the screen with the background colors of the chart, see BackKey.
     *
     * With four colors they are blended from corner to corner, with nine there are also ones for the middle and the
     * middle of each edge.
     * @param time   Song time in ms.
     * @param swing  1 on the beat, 0 half way between. A pulsing background goes from 50 to 75 percent of its
     *               brightness.
     * @callers DrawBehind()
     * @quirk A key that runs into the next one gets darker on the way, see BlendHeld().
     */
    void DrawBackground(float time, float swing);
    /**
     * Draws the moving pattern that the chart shows at this time, see EventKey. It fades in and out within a beat.
     * @param time  Song time in ms.
     * @callers DrawBehind()
     * @quirk The last pattern but one is cut off instead of faded out, because the test asks for two later keys.
     */
    void DrawPatterns(float time);
    /**
     * Draws a pattern, see DrawPattern1() to DrawPattern7().
     * @param kind   1 to 7. Other numbers draw nothing.
     * @param color  RGBA color.
     * @callers DrawPatterns()
     */
    void DrawPattern(int kind, int color);
    /**
     * Draws the models of the chart in fog, and the sparks.
     *
     * The fog comes from the RouteKey of this time, or else from the chart. In the 100 ms after StageData::finish the
     * chart's fog disappears.
     * @effects Sets the global `forceFog`, which DrawStage() reads for the line.
     * @callers Draw()
     */
    void DrawScenery();
    /**
     * Draws the models of the chart that are shown and in the picture.
     *
     * Prop::instanced models are drawn as wireframe, only their edges. Whether one is in the picture comes from the
     * `_clip.dat` file of the chart, where there is one, or else from its box. In the 100 ms after StageData::finish
     * they fade out, except those with Prop::staysAtEnd.
     * @param time  Song time in ms.
     * @callers DrawScenery()
     */
    void DrawProps(float time);
    /**
     * Draws the cloud of sparks around the avatar that a chain of 10 starts.
     *
     * It turns and grows for 90 frames and moves from the avatar to the camera within 180. It stays there as long as
     * the chain lasts, and starts again at a chain of 100. See #bonusFrame.
     * @callers Draw()
     */
    void DrawBurst();
    /**
     * Draws everything flat over the course: the chain's picture, results, control hints, the end of the song, panel,
     * staff roll and fades.
     *
     * - A control hint is shown for the next note until a player with a card has hit its kind ten times. In the
     *   tutorial and the demo it is always shown.
     * - Lists 5 and 6 of the SpriteManager are drawn here.
     * - The song fades in and out within a quarter of a second, with the color `BGColor` of `system.cfg`.
     * @param shown  False hides all but the fades.
     * @effects At the end of the song lets the cabinet's lamps fade out, once.
     * @callers Draw()
     * @quirk There are result pictures for each chain level, but level 0 is always taken.
     * @quirk The test whether a result is over can never be true. So its picture is drawn, with ever higher frame
     *        numbers, until the next result replaces it.
     */
    void DrawHud(bool shown);
    /**
     * Draws all notes that are to be seen: symbols, lines, rings and bursts.
     *
     * The ring around a target closes until the note is due. AD-LIBs have no symbol. Their ring is drawn only with the
     * item VISIBLE or `AdlibVisible` of `debug.cfg`.
     *
     * | Item | Effect |
     * |---|---|
     * | HIDDEN | Targets disappear 200 ms before they are due |
     * | SUDDEN | Targets appear 500 ms before they are due |
     * | STEALTH, NOTHING, IMPOSSIBLE | No targets |
     * | PERFECT PLAYER | Plays the sound of every AD-LIB at its time |
     * @param turn  Turns a flat picture to the camera, #facing.
     * @param glow  Brightness of the line from the path to a target, 0.3 on the off-beat to 0.65 on the beat.
     * @effects Notes the last hit in #hitIndex and #hitChild, and moves #firstNote on.
     * @callers DrawStage()
     * @quirk PERFECT PLAYER starts sounds from here, so they depend on the frame being drawn once.
     */
    void DrawNotes(const D3DXMATRIX* turn, float glow);
    /**
     * Draws a player's avatar at a place on the path. In a linked game #spread is added.
     * @param player  Player number. From 4 on nothing is drawn.
     * @param red     0 to 255.
     * @param green   0 to 255.
     * @param blue    0 to 255.
     * @param alpha   0 to 1.
     * @param size    1 is the avatar's own size.
     * @param place   Where it is.
     * @param from    Where it was a little earlier, for its heading.
     * @param angle   Turns it further, in radians.
     * @callers DrawStage()
     */
    void DrawAvatar(unsigned player, int red, int green, int blue, float alpha, float size, const Vec3* place, const Vec3* from, float angle);
    /**
     * Draws the light behind an avatar that shows the last grade, see Judge::Feedback().
     *
     * The color is only used for a tick of a sustained note or a free tap. Grades have their own.
     * @param player  Player number. From 4 on nothing is drawn.
     * @param red     0 to 255.
     * @param green   0 to 255.
     * @param blue    0 to 255.
     * @param alpha   0 to 255.
     * @callers DrawStage()
     */
    void DrawFeedback(unsigned player, int red, int green, int blue, int alpha);
    /**
     * Draws the light that is always behind an avatar. It pulses to half its size with the beat.
     * @param player  Player number. From 4 on nothing is drawn.
     * @param red     0 to 255.
     * @param green   0 to 255.
     * @param blue    0 to 255.
     * @param alpha   0 to 255.
     * @callers DrawStage()
     */
    void DrawTarget(unsigned player, int red, int green, int blue, int alpha);
    /**
     * A player's judge. The same function as StageSet::Find().
     * @param player  Player number, from 0.
     * @return The judge, or NULL when there is no such player.
     */
    // EXTERN: GC471 0x00412250
    Judge* Find(unsigned player);
    /**
     * A player's score. The same function as StageSet::Score().
     * @param player  Player number, from 0.
     * @return The score, or NULL when there is no such player.
     */
    // EXTERN: GC471 0x004380e0
    ScoreState* Score(unsigned player);

    /**
     * Where a player's avatar is on the path, without #spread.
     * @param player      Player number.
     * @param[out] place  The place. Left alone when there is no such player.
     * @callers UpdateFeedback()
     */
    void PlaceOf(unsigned player, Vec3* place);
    /**
     * Where a player's avatar was one frame earlier. Taken from the movement of the own avatar.
     * @param player      Player number.
     * @param[out] place  The place. Left alone when there is no such player.
     * @callers UpdateFeedback()
     */
    void PlaceBefore(unsigned player, Vec3* place);
    /**
     * Draws the timing guide: an arrow for two beats that tells whether the last hit was early or late.
     *
     * A GREAT and a MISS turned into a GOOD by a shield start no arrow.
     * @param place  Where the avatar is.
     * @param side   Which result picture kind 2 belongs to. Always 0.
     * @param kind   The player's choice, CNesysCommTask::GuideKind(): 1 at the avatar, 2 at the result picture. The
     *               caller makes 3 out of 0, and that draws nothing.
     * @callers DrawHud()
     */
    void DrawGuide(const Vec3& place, unsigned side, int kind);
    /**
     * Where a model of the chart is at a time: its place, movements, turns and sizes multiplied.
     * @param[out] matrix  The matrix, without that of Prop::parent.
     * @param prop         The model.
     * @param time         Song time in ms.
     * @callers DrawProps()
     */
    void PropMatrix(Matrix* matrix, Prop* prop, float time);
    /**
     * Which color a model of the chart has at a time.
     * @param[out] color  Prop::tint, or from its first color key on that of the key.
     * @param prop        The model.
     * @param time        Song time in ms.
     * @callers DrawProps()
     */
    void PropColor(Color* color, Prop* prop, float time);
    /**
     * Whether a point is in the picture.
     * @param point           The point.
     * @param matrix          From the point's space to the screen.
     * @param limit           How far from the middle still counts. 1 is the edge of the screen.
     * @param[out] projected  Place on the screen, -1 to 1 in both directions. Can be NULL.
     * @return False also when it is less than 1 or more than 1000 away.
     * @callers BoxOnScreen()
     */
    bool OnScreen(const Vec3& point, const Matrix& matrix, float limit, Vec3* projected);
    /**
     * Makes all sprites of a song: those of each note, the trails, the sparks and #effects.
     *
     * | #effects | What | Used by |
     * |---|---|---|
     * | 0, 1 | The chain reached 10, 100 | DrawHud() |
     * | 2 to 6 | End of the song: clear, NO MISS, FULL CHAIN, PERFECT, stopped by BREAK | DrawHud() |
     * | 7 | Light behind the avatar when both controllers were GREAT | DrawFeedback() |
     * | 8 | Linked game: no place yet | DrawStage() |
     * | 9 to 56 | Results: 24 per controller, 12 for the newest and the one before, 3 per grade | DrawHud() |
     * | 57, 65, 73, 81 | Marks for AD-LIB, MISS, saved and saving, 4 per controller | NextAdlib() to NextChain() |
     * | 89 to 92 | Steady light behind each player's avatar | DrawTarget() |
     * | 93 to 112 | Light for the last grade, 5 per player | DrawFeedback() |
     * | 113 to 176 | Small sprites that fly off, 16 per player and 8 per animation | NextHit() |
     * | 177 to 192 | Control hints by #MarkKind. 185 is the arrow added to a slide | DrawHud() |
     * | 193 to 196 | Linked game: MISS of each player | DrawStage() |
     * | 198 to 201 | Timing guide: early and late at the avatar, early and late at the result | SlideSprite() |
     *
     * With JUST and IMPOSSIBLE the GREAT picture is another one.
     * @effects Fills Note::sprites, #markSprites and #effects, and resets the counters #nextAdlib to #nextHit.
     * @callers LoadSkin()
     */
    void MakeSprites();
    /**
     * Whether a box can be seen, at least in part.
     * @param low     Corner with the lowest numbers.
     * @param high    Corner with the highest numbers.
     * @param matrix  From the box's space to the screen.
     * @return True when a corner is in the picture, or when the corners lie around it.
     * @callers DrawProps()
     */
    bool BoxOnScreen(const Vec3& low, const Vec3& high, const Matrix& matrix);

private:
    // Judgement effects, four of each per booster.
    /**
     * Makes the three sprites of a target: its symbol, the picture for a MISS and the burst for a hit.
     * @param note   The note. Without a symbol or burst that sprite stays NULL.
     * @param first  Where the first of the three goes in Note::sprites: 0, or three times the child of a spin.
     * @callers MakeSprites()
     */
    void MakeMarkSprites(Note* note, int first);
    /**
     * The next free copy of a trail animation, see MarkSprites.
     * @param page       Picture, Note::unknown20.
     * @param animation  Animation, Note::unknown24.
     * @return A sprite, or NULL when the song has no such trail.
     * @callers UpdateFeedback(), MakeSprites()
     */
    Sprite* FindMarkSprite(int page, int animation);
    /**
     * The next sprite that flies off behind an avatar. It has nothing to do with hits.
     * @param side   Player number, despite the name.
     * @param large  Which of two animations, 0 or 1. The caller picks one at random.
     * @return A sprite, or NULL for a player from 4 on.
     * @callers UpdateFeedback()
     * @quirk Only four of the eight copies are used.
     */
    Sprite* NextHit(unsigned side, unsigned large);
    /**
     * The arrow of the timing guide. It has nothing to do with slides.
     * @param unused     Not used.
     * @param direction  Below 0 for early, above 0 for late.
     * @param count      The guide's kind: 1 at the avatar, 2 at the result picture.
     * @return A sprite, or NULL when exactly on time and for other kinds.
     * @callers DrawGuide()
     */
    Sprite* SlideSprite(int unused, int direction, int count);
    /**
     * The next of four AD-LIB marks.
     * @param side  Controller, 0 or 1.
     * @return A sprite, or NULL for other numbers.
     * @callers ShowAdlib()
     */
    Sprite* NextAdlib(unsigned side);
    /**
     * The next of four MISS marks.
     * @param side  Controller, 0 or 1.
     * @return A sprite, or NULL for other numbers.
     * @callers ShowMiss()
     */
    Sprite* NextMiss(unsigned side);
    /**
     * The next of four marks for a saved MISS.
     * @param side  Controller, 0 or 1.
     * @return A sprite, or NULL for other numbers.
     * @callers ShowSaved()
     */
    Sprite* NextSaved(unsigned side);
    /**
     * The next of four marks for the controller that saved the other one's MISS.
     * @param side  Controller, 0 or 1.
     * @return A sprite, or NULL for other numbers.
     * @callers ShowChain()
     */
    Sprite* NextChain(unsigned side);
    /**
     * Draws the mark of the controller that hit a note which the other one missed. Lasts two beats.
     * @param place  Where the avatar is.
     * @param side   Controller, 0 or 1.
     * @param time   When the note was settled, in ms.
     * @callers ShowPairResult()
     */
    void ShowChain(const Vec3* place, int side, int time);
    /**
     * Draws the mark of a MISS that was turned into a GOOD, by a shield or by the other controller. Lasts two beats.
     * @param place  Where the avatar is.
     * @param side   Controller, 0 or 1.
     * @param time   When the note was settled, in ms.
     * @callers ShowPairResult(), ShowResult()
     */
    void ShowSaved(const Vec3* place, int side, int time);
    /**
     * Draws the mark of a MISS. Lasts two beats.
     * @param place  Where the avatar is.
     * @param side   Controller, 0 or 1.
     * @param time   When the note was settled, in ms.
     * @callers ShowPairResult(), ShowResult()
     */
    void ShowMiss(const Vec3* place, int side, int time);
    /**
     * Draws the mark of an AD-LIB that was hit. Lasts two beats.
     * @param place  Where the avatar is.
     * @param side   Controller, 0 or 1.
     * @param time   When the note was settled, in ms.
     * @callers ShowPairResult(), ShowResult()
     */
    void ShowAdlib(const Vec3* place, int side, int time);
    /**
     * Draws the marks of a settled note for two controllers. Does nothing with one, and so never in the real game.
     * @param judge     The judge. NULL does nothing.
     * @param note      The note.
     * @param place     Where the avatar is.
     * @param done      The note is settled.
     * @param grade     Its grade, a #Result.
     * @param finish    Not used.
     * @param late      Not used.
     * @param showMiss  False leaves out the mark for a MISS.
     * @param lane      Lane number.
     * @param index     Index of the note.
     * @param child     Child of a spin, else 0.
     * @callers DrawNotes()
     */
    void ShowPairResult(Judge* judge, Note* note, const Vec3* place, bool done, int grade, int finish, int late, bool showMiss, unsigned lane, unsigned index, unsigned child);
    /**
     * Draws the mark of a settled note at the avatar: AD-LIB, saved or MISS. Other hits have none.
     *
     * Only with one controller, see ShowPairResult().
     * @param judge     The judge. NULL does nothing.
     * @param note      The note.
     * @param place     Where the avatar is.
     * @param done      The note is settled. False does nothing.
     * @param grade     Its grade, a #Result.
     * @param finish    When it was settled, in ms.
     * @param late      Not used.
     * @param showMiss  False leaves out the mark for a MISS. With `MissMarkOverride` of `system.cfg` that is so once a
     *                  later note of the lane has been hit.
     * @param lane      Lane number.
     * @param index     Index of the note.
     * @param child     Child of a spin, else 0.
     * @callers DrawNotes()
     */
    void ShowResult(Judge* judge, Note* note, const Vec3* place, bool done, int grade, int finish, int late, bool showMiss, unsigned lane, unsigned index, unsigned child);

public:

    int step_;                     ///< +004 What Run() does next, a #TuneStep. #STEP_IDLE without a song.
    int pass;                      ///< +008 What QueueDraw() draws: 0 nothing, 1 warm up, 2 introduction, 3 play.
    float loadTime;                ///< +00C Seconds left in one of the steps #STEP_INTRO to #STEP_COUNT.
    int frame;                     ///< +010 Frames of song that are over, 60 per second.
    int frameOffset;               ///< +014 How many frames Run() goes on at a time. Always 1.
    float step;                    ///< +018 Length of one frame, 16.67 ms.
    float time;                    ///< +01C Song time of the frame being drawn, in whole ms.
    float beat;                    ///< +020 Length of a beat at this time, in ms.
    float swing;                   ///< +024 1 on the beat, 0 half way between two.
    float beatPart;                ///< +028 0 to 1 from beat to beat.
    float slowPart;                ///< +02C 0 to 1 over two beats. Moves the avatars.
    float beatRest;                ///< +030 1 on the beat, falling to 0 before the next.
    Vec3 before;                   ///< +034 The avatar's place on the path one frame ago.
    Vec3 here;                     ///< +040 The avatar's place on the path now.
    ViewPoint view;                ///< +04C The camera of the chart at #time.
    Vec3 target;                   ///< +078 Copy of the point the camera looks at. Nothing reads it.
    Vec3 ahead;                    ///< +084 Direction in which the camera looks, length 1.
    Matrix projection;             ///< +090 From the camera's space to the screen, mirrored for MIRROR and REVERSE.
    Matrix camera;                 ///< +0D0 From the world to the camera's space.
    Matrix screen;                 ///< +110 For flat drawing in pixels, y downward. Mirrored like #projection.
    Matrix world;                  ///< +150 Changes nothing. Used as the camera of flat drawing.
    Matrix facing;                 ///< +190 Turns a flat picture so that it faces the camera.
    int bonusFrame;                ///< +1D0 Frames since the chain reached 10 or 100, see ScoreState::BonusTime(). 0
                                   ///< while it is below 10.
    std::vector<int> hitIndex;     ///< +1D4 Index of the last note that was hit, per lane. -1 before the first.
    std::vector<int> hitChild;     ///< +1EC Its child, per lane. -1 before the first.
    std::vector<int> firstNote;    ///< +204 Note at which DrawNotes() begins, per lane. All before it are over.
    std::vector<int> firstOpen;    ///< +21C About the first note that is not settled, per lane. Only UpdateFeedback()
                                   ///< uses it, to no effect.
    int unknown234;                ///< Set to 0 at the start of a song. Nothing in the decompiled source reads it.
    float zoom;                    ///< +238 Factor for the camera's angle of 75 degrees. Always 1.
    CLoaderSkin* skinLoader;       ///< +23C Works while LoadSkin() loads, else NULL. The same for the next three.
    CLoaderStage* stageLoader;     ///< +240 For LoadStage().
    CLoaderCommonEffect* boostLoader;      ///< +244 For LoadBoost().
    CLoaderCommonTexture* textureLoader;                       ///< +248 For LoadTextures().
    StageData* stage;              ///< +24C The chart. NULL without a song. Owned.
    Avatar* avatars;               ///< +250 One per player. NULL without a song. Owned.
    std::vector<Judge*> judges;    ///< +254 One per player. Owned.
    std::vector<ScoreState*> scores;                          ///< +26C One per player. Owned.
    Texture textures[128];         ///< +284 Pictures of the effects from 11 on and of the skin from 15 on. 15 and 16
                                   ///< are also the sparks of DrawBurst(), at chain level 1 and 2.
    SpritePage pages[128];         ///< +1484 Where the parts of those pictures are. The skin's begin at 15.
    char* spriteData[2];           ///< +1C84 The animations: `efcdata.dat` for bank 0, `effect.dat` for bank 1. Owned.
    Vec3 places[4];                ///< +1C8C Where each player's avatar is on the path. Set by DrawStage().
    Vec3 spread[4];                ///< +1CBC Added to #places, so that players do not hide each other. See
                                   ///< PlayerSpread().
    PlayerGap gaps[4];             ///< +1CEC How far each player is ahead, in ms.
    int cut;                       ///< +1D0C Number of cuts that have passed, see StageData::cuts. No chart of the
                                   ///< installed game has any.
    bool endVoicePlayed;           ///< +1D10 The cabinet's lamps have been told that the song is over. Not a voice.
    int endFrame;                  ///< +1D14 With BREAK: frames left until the song stops, 120 to 0, after the tenth
                                   ///< MISS. Below 0 while the song goes on.
    int guideTime;                 ///< +1D18 Time of the hit the timing guide shows, in ms. 0 for none.
    int guideDiff;                 ///< +1D1C How late it was, in ms. Below 0 for early.
    float trailPart;               ///< +1D20 #beatPart at the last drawing of the avatar's copies, -1 without a chain
                                   ///< of 10. The copies begin with the next beat.
    std::deque<bool> trailShown;   ///< +1D24 Which of the four copies have appeared.
    int hintLane;                  ///< +1D44 Lane of the note the control hint belongs to, -1 for none yet.
    int hintNote;                  ///< +1D48 Index of that note, -1 for none yet.
    int signTime;                  ///< +1D4C Linked game: when the own place changed last, in ms. 0 for never.
    int signKind;                  ///< +1D50 By how much it changed. Below 0 for passed others, above 0 for overtaken.
    int hitFrames[4];              ///< +1D54 Linked game: frames left in which a player's avatar spins after a MISS.
                                   ///< Not after a hit, despite the name.
    int ownHitAt;                  ///< +1D64 Linked game: number of own MISSes for which the avatar has spun already.
    bool secondHoney;              ///< +1D68 The song started in a second that ends with 0. Then "honey" uses its other
                                   ///< version.
    std::vector<Sprite*> effects;  ///< +1D6C 202 sprites that belong to no note. MakeSprites() lists them. Not owned.
    std::vector<MarkSprites> markSprites;                     ///< +1D84 Trails of the sustained notes, one entry for
                                   ///< each.
    std::vector<int> nextAdlib;    ///< +1D9C Which of the four AD-LIB marks was used last, per controller.
    std::vector<int> nextMiss;     ///< +1DB4 The same for MISS marks.
    std::vector<int> nextSaved;    ///< +1DCC The same for ShowSaved().
    std::vector<int> nextChain;    ///< +1DE4 The same for ShowChain().
    std::vector<std::vector<int> > nextHit;                   ///< +1DFC The same for NextHit(), per player and
                                   ///< animation.
};
/** The object that runs the song. The same as Stages() in `judge.h`, and the only one in the program. */
// EXTERN: GC471 0x00401340
CTuneGameManager* Tune();
