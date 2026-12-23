/**
 * @file
 * A song from loading to its result: the steps of CTuneGameManager::Run(), and what they need. See `view.h`.
 */
#include <math.h>
#include <stdio.h>
#include <windows.h>
#include "tune.h"
#include "soundtasks.h"

#ifndef PORT_FILES
// The original compiler knew that this does not throw. The template code itself is the same.
template <> Judge*& std::vector<Judge*>::back() throw();
#endif

/** Width of the screen in pixels, 720. From the engine. */
// EXTERN: GC471 0x00452fc0
float ScreenRight();
/** Height of the screen in pixels, 1280. From the engine. */
// EXTERN: GC471 0x00452fd0
float ScreenBottom();
/**
 * Draws background pattern 1, see `patterns.cpp`.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beat      Length of a beat, in ms.
 */
void DrawPattern1(int color, float time, float beat);
/**
 * Draws background pattern 2, see `patterns.cpp`.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beat      Length of a beat, in ms.
 */
void DrawPattern2(int color, float time, float beat);
/**
 * Draws background pattern 3, see `patterns.cpp`.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beat      Length of a beat, in ms.
 * @param beatRest  1 on the beat, falling to 0 before the next.
 * @param stage     The chart, for the direction of the path.
 * @param camera    From the world to the camera.
 * @param screen    From pixels to the screen.
 * @param world     Changes nothing, CTuneGameManager::world.
 */
void DrawPattern3(int color, float time, float beat, float beatRest, StageData* stage, Matrix camera, Matrix screen, Matrix world);
/**
 * Draws background pattern 4, see `patterns.cpp`.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beatRest  1 on the beat, falling to 0 before the next.
 */
void DrawPattern4(int color, float time, float beatRest);
/**
 * Draws background pattern 5, see `patterns.cpp`.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beatRest  1 on the beat, falling to 0 before the next.
 */
void DrawPattern5(int color, float time, float beatRest);
/**
 * Draws background pattern 6, see `patterns.cpp`.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 */
void DrawPattern6(int color, float time);
/**
 * Draws background pattern 7, see `patterns.cpp`.
 * @param color     RGBA color. The alpha is the strength of the whole pattern.
 * @param time      Song time in ms.
 * @param beatRest  1 on the beat, falling to 0 before the next.
 */
void DrawPattern7(int color, float time, float beatRest);

/** Frames played since the song was loaded. Every fourth one exchanges scores with linked cabinets. */
// GLOBAL: GC471 0x007e103c
static unsigned playedFrames;
/** The navigator's line in front of the song: 0 not asked for, 1 asked for, 2 over. Only 0 is ever tested. */
// GLOBAL: GC471 0x007e1038
static int introVoice;

// FUNCTION: GC471 0x00425010
bool CTuneGameManager::Interruptible()
{
    return step_ == STEP_IDLE || step_ == STEP_WAIT_OTHERS || step_ == TUNE_WAIT_OTHERS_2 || step_ == STEP_INTRO || step_ == STEP_READY
        || step_ == STEP_COUNT || step_ == STEP_WAIT_START || step_ == STEP_START || step_ == STEP_PLAY || step_ == STEP_DONE;
}

// FUNCTION: GC471 0x006602e0
CTuneGameManager::CTuneGameManager()
    : skinLoader(NULL), stageLoader(NULL), boostLoader(NULL), textureLoader(NULL)
{
    step_ = STEP_IDLE;
    pass = 0;
    stage = NULL;
    avatars = NULL;
    for (int i = 0; i < 128; i++)
        pages[i].Init();
    for (int i = 0; i < 2; i++)
        spriteData[i] = NULL;
    Sprites()->Zero();
    Models()->Clear();
    Signs()->Zero();
    Subtitles()->Zero();
}

// FUNCTION: GC471 0x0065ff60
bool CTuneGameManager::LoadTextures()
{
    if (textureLoader == NULL)
        textureLoader = new CLoaderCommonTexture(textures);
    if (!textureLoader->Done())
        return false;
    if (textureLoader != NULL) {
        delete textureLoader;
        textureLoader = NULL;
    }
    return true;
}

// FUNCTION: GC471 0x00660130
bool CTuneGameManager::LoadBoost()
{
    if (boostLoader == NULL)
        boostLoader = new CLoaderCommonEffect(textures, pages, spriteData);
    if (!boostLoader->Done())
        return false;
    if (boostLoader != NULL) {
        delete boostLoader;
        boostLoader = NULL;
    }
    Sprites()->Create(2, 256);
    for (int i = 0; i < 2; i++)
        Sprites()->SetData(i, spriteData[i]);
    Sprites()->SetModels(0, (char*)textures, 0);
    Sprites()->SetPages(0, pages, 0);
    return true;
}

// FUNCTION: GC471 0x006602c0
void CTuneGameManager::DrawEarly()
{
    DrawLoading();
}

// FUNCTION: GC471 0x006605d0
void CTuneGameManager::DrawWarmUp()
{
    Matrix still;
    still.Identity();
    Matrix window;
    window.Orthographic(0.0f, (float)ScreenWidth(), (float)ScreenHeight(), 0.0f, 0.0f, 1000.0f);
    GetDevice()->SetTransform(D3DTS_VIEW, (D3DMATRIX*)&still);
    GetDevice()->SetTransform(D3DTS_PROJECTION, (D3DMATRIX*)&window);
    SetWorld(GetDevice(), NULL, 0);
    DebugPrint(64.0f, 240.0f, DebugColor(0, 0, 0, 255), "-----");
    ViewPoint start;
    start = stage->ViewAt(0, true);
    Matrix camera;
    camera.View(start);
    Tune();
    DrawPattern3(0xffffff02, 1000.0f, 500.0f, 0.5f, stage, camera, window, still);
    Tune();
    DrawPattern6(0xffffff02, 1000.0f);
    Tune();
    DrawPattern7(0xffffff02, 1000.0f, 0.5f);
    Tune();
    DrawPattern5(0xffffff02, 1000.0f, 0.5f);
    Tune();
    DrawPattern1(0xffffff02, 1000.0f, 500.0f);
    Tune();
    DrawPattern4(0xffffff02, 1000.0f, 0.5f);
    Tune();
    DrawPattern2(0xffffff02, 1000.0f, 500.0f);
    SetWorld(GetDevice(), NULL, 0);
    D3DXMATRIX flat;
    D3DXMatrixIdentity(&flat);
    for (int i = 0; i < stage->propCount; i++) {
        Prop* prop = &stage->props[i];
        if (prop->instanced == 0)
            prop->Draw(&flat);
        else
            prop->DrawInstances(&flat);
    }
    FlushModels();
    int shown = 0;
    for (int i = 0; i < 128; i++) {
        if (textures[i].Data() != NULL) {
            DrawImage(GetDevice(), &textures[i], 0.0f, shown * 32.0f, 32.0f, 32.0f, 0.0f, 0.0f, (float)textures[i].Width(),
                      (float)textures[i].Height(), 0x02ffffff, false);
            shown++;
        }
    }
    Signs()->DrawOnce();
    int color = D3DCOLOR_ARGB(255, Config()->fadeColor[0], Config()->fadeColor[1], Config()->fadeColor[2]);
    DrawRect(GetDevice(), D3DXVECTOR3(-0.1f, -0.1f, 0.0f), ScreenRight(), ScreenBottom(), color, color, color, color);
}

// FUNCTION: GC471 0x00661da0
bool CTuneGameManager::AvatarsLoaded()
{
    bool ready = true;
    for (int i = 0; i < Options()->players; i++) {
        ItemData* info = Avatars()->Find(PlayerOf(i)->AvatarId());
        if (avatars[i].Load(*info) != 2)
            ready = false;
    }
    if (ready) {
        for (int i = 0; i < Options()->players; i++)
            avatars[i].Advance(0, 0.0f, i == Options()->localPlayer, true);
    }
    return ready;
}

// FUNCTION: GC471 0x00661e90
bool CTuneGameManager::LoadSkin()
{
    if (skinLoader == NULL) {
        SongData* tune = Avatars()->Song(Options()->stageId);
        int skin = Options()->skinId;
        if (skin == 0)
            skin = tune->skin;
        skinLoader = new CLoaderSkin(textures, pages, skin);
    }
    if (skinLoader->Done()) {
        Sprites()->SetModels(1, (char*)textures, 15);
        Sprites()->SetPages(1, pages, 15);
        if (skinLoader != NULL) {
            delete skinLoader;
            skinLoader = NULL;
        }
        MakeSprites();
        return true;
    }
    return false;
    return true;
}

// FUNCTION: GC471 0x00662020
void CTuneGameManager::DrawLoad()
{
    DrawWarmUp();
}

/** Draws the introduction. CTuneGameManager::QueueDraw() puts it into the draw list for CTuneGameManager::pass 2. */
// FUNCTION: GC471 0x00662040
static void DrawIntroPass()
{
    Tune()->DrawEarly();
}

/** Draws the warm up. CTuneGameManager::QueueDraw() puts it into the draw list for CTuneGameManager::pass 1. */
// FUNCTION: GC471 0x00662060
static void DrawLoadPass()
{
    Tune()->DrawLoad();
}

// FUNCTION: GC471 0x00662080
void CTuneGameManager::Free()
{
    if (Test()->unknown08 != 0) {
        if (Options()->controllers != MODE_DEMO && Logger()->changed) {
            Logger()->Save();
            Test();
        }
        Logger()->Clear();
    }
    ClearModelBatches();
    GuideVoice()->Stop(2, 0);
    GuideVoice()->DropMusic();
    if (stage != NULL) {
        delete stage;
        stage = NULL;
    }
    if (avatars != NULL) {
        delete[] avatars;
        avatars = NULL;
    }
    if (skinLoader != NULL) {
        delete skinLoader;
        skinLoader = NULL;
    }
    if (stageLoader != NULL) {
        delete stageLoader;
        stageLoader = NULL;
    }
    if (boostLoader != NULL) {
        delete boostLoader;
        boostLoader = NULL;
    }
    if (textureLoader != NULL) {
        delete textureLoader;
        textureLoader = NULL;
    }
    for (std::vector<Judge*>::iterator it = judges.begin(); it != judges.end(); ++it)
        delete *it;
    judges.clear();
    for (std::vector<ScoreState*>::iterator it = scores.begin(); it != scores.end(); ++it)
        delete *it;
    scores.clear();
    for (int i = 0; i < 128; i++) {
        pages[i].Release();
        textures[i].Release();
    }
    for (int i = 0; i < 2; i++) {
        if (spriteData[i] != NULL) {
            delete[] spriteData[i];
            spriteData[i] = NULL;
        }
    }
    Sprites()->Free();
    Models()->Free();
    Signs()->Free();
    Subtitles()->Free();
    step_ = STEP_IDLE;
    pass = 0;
    Inputs()->DropRecorders();
    Voice()->AllOff();
}

// FUNCTION: GC471 0x006624f0
void CTuneGameManager::Start()
{
    CheckDevice();
    if (Test()->unknown08 != 0) {
        char text[64];
        if (Options()->controllers != MODE_DEMO)
            Logger()->plays++;
        Logger()->Write("Ver1.01");
        Logger()->EndLine();
        Logger()->WriteTime(0);
        Logger()->Write("Tune::Init()");
        sprintf(text, "%d", ThisMachine()->Number());
        Logger()->Write(text);
        Logger()->Write(ThisMachine()->Name());
        Logger()->Write("");
        sprintf(text, "%d", Options()->controllers);
        Logger()->Write(text);
        sprintf(text, "%d", Options()->players);
        Logger()->Write(text);
        sprintf(text, "%d", Options()->StageCount() - Options()->StagesLeft() + 1);
        Logger()->Write(text);
        sprintf(text, "%d", Options()->stageId);
        Logger()->Write(text);
        sprintf(text, "%d", Options()->difficulty);
        Logger()->Write(text);
        sprintf(text, "%d", PlayerOf(Options()->localPlayer)->AvatarId());
        Logger()->Write(text);
        sprintf(text, "%d", Options()->itemMode);
        Logger()->Write(text);
        Logger()->Write("");
        Logger()->WriteTime(1);
        sprintf(text, "%d", Logger()->plays);
        Logger()->Write(text);
        Logger()->EndLine();
    }
    stage = new StageData;
    avatars = new Avatar[Options()->players];
    step_ = STEP_WAIT_OTHERS;
    pass = 0;
    signTime = 0;
    signKind = 0;
    for (int i = 0; i < 4; i++)
        hitFrames[i] = 0;
    ownHitAt = 0;
    SongData* music = Avatars()->Song(Options()->stageId);
    Inputs()->SetDelay(Config()->inputDelay + music->unknown54);
    SYSTEMTIME date;
    GetLocalTime(&date);
    secondHoney = date.wSecond % 10 == 0;
    guideTime = 0;
    guideDiff = 0;
}

// FUNCTION: GC471 0x006629a0
bool CTuneGameManager::LoadStage()
{
    SongData* tune = Avatars()->Song(Options()->stageId);
    if (stageLoader == NULL) {
#ifdef PORT_FILES
        static                     // the loader still reads it in later frames, when the original's is gone
#endif
        char name[64];
        if (Region() == 0)
            sprintf(name, "%s", tune->chart[Options()->difficulty]);
        else
            sprintf(name, "%s%s", tune->chart[Options()->difficulty], tune->text9C);
        stageLoader = new CLoaderStage(stage, name);
    }
    if (!stageLoader->Done())
        return false;
    if (stageLoader != NULL) {
        delete stageLoader;
        stageLoader = NULL;
    }
    stage->Prepare();
    Inputs()->DropRecorders();
    for (std::vector<Judge*>::iterator it = judges.begin(); it != judges.end(); ++it)
        delete *it;
    judges.clear();
    for (std::vector<ScoreState*>::iterator it = scores.begin(); it != scores.end(); ++it)
        delete *it;
    scores.clear();
    int i = 0;
    int framesNo = (int)(ceil(stage->duration) * 60.0f);
    for (i = 0; i < Options()->players; i++) {
        judges.push_back(new Judge(i, 1));
        judges.back()->Setup(stage->notes, stage->noteCounts, Inputs());
        if (i == Options()->localPlayer) {
            if (Options()->controllers == MODE_DEMO)
                judges.back()->SetAuto();
            int made = Inputs()->Record(i, framesNo);
        }
        scores.push_back(new ScoreState(i, -1));
        scores.back()->Setup();
    }
    Sparks()->Clear();
    return true;
}

// FUNCTION: GC471 0x006630b0
void CTuneGameManager::Run()
{
    DrawMarker mark("tune_run", 0, 255, 255, 255);
    int role = Link()->Role();
    int me = Options()->localPlayer;
    frameOffset = 1;
    if (role == 1) {
        for (int i = 0; i < Options()->players; i++) {
            if (i != me) {
                LinkScore got = {STEP_IDLE};
                int from;
                while (Link()->Receive(i, &got, sizeof(got), &from)) {
                    if (got.step == STEP_PLAY) {
                        Score(i)->SetBase(got.base);
                        Score(i)->SetChainBonus(got.chainBonus);
                        Find(i)->SetFeedback(got.feedback, got.feedbackTime, false);
                        int hits = Score(i)->Misses();
                        if (hits < got.misses)
                            hitFrames[i] = Display()->hitFrames;
                        Score(i)->SetMisses(got.misses);
                    }
                }
            } else {
                if (step_ == STEP_PLAY) {
                    int hits = Score(i)->Misses();
                    if (hits > ownHitAt) {
                        hitFrames[i] = Display()->hitFrames;
                        ownHitAt = hits;
                    }
                }
            }
        }
        if (playedFrames % 4 == 0) {    // every fourth frame
            LinkScores all = {STEP_IDLE};
            all.step = step_;
            if (all.step == STEP_PLAY) {
                for (int i = 0; i < Options()->players; i++) {
                    all.base[i] = Score(i)->Base();
                    all.chainBonus[i] = Score(i)->ChainBonus();
                    all.feedback[i] = Find(i)->Feedback();
                    all.feedbackTime[i] = Find(i)->FeedbackTime(false);
                    all.misses[i] = Score(i)->Misses();
                }
            }
            Link()->Send(&all, sizeof(all));
        }
    } else if (role == 2) {
        LinkScores got = {STEP_IDLE};
        int sender;
        while (Link()->Receive(0, &got, sizeof(got), &sender)) {
            if (got.step == STEP_PLAY) {
                for (int i = 0; i < Options()->players; i++) {
                    if (i != me) {
                        Score(i)->SetBase(got.base[i]);
                        Score(i)->SetChainBonus(got.chainBonus[i]);
                        Find(i)->SetFeedback(got.feedback[i], got.feedbackTime[i], false);
                        int hits = Score(i)->Misses();
                        if (hits < got.misses[i])
                            hitFrames[i] = Display()->hitFrames;
                        Score(i)->SetMisses(got.misses[i]);
                    } else {
                        int hits = Score(i)->Misses();
                        if (hits > ownHitAt) {
                            hitFrames[i] = Display()->hitFrames;
                            ownHitAt = hits;
                        }
                    }
                }
            }
        }
        if (playedFrames % 4 == 0) {    // every fourth frame
            LinkScore mine = {STEP_IDLE};
            mine.step = step_;
            if (mine.step == STEP_PLAY) {
                mine.base = Score(me)->Base();
                mine.chainBonus = Score(me)->ChainBonus();
                mine.feedback = Find(me)->Feedback();
                mine.feedbackTime = Find(me)->FeedbackTime(false);
                mine.misses = Score(me)->Misses();
            }
            Link()->Send(&mine, sizeof(mine));
        }
    }
    if (step_ == STEP_IDLE)
        return;
    switch (step_) {
    case STEP_WAIT_OTHERS:
        playedFrames = 0;
        if (role != 0) {
            Link()->Reach(8);
            Common2D()->ShowVersusWait();
        }
        step_ = TUNE_WAIT_OTHERS_2;
        break;
    case TUNE_WAIT_OTHERS_2:
        if (role != 0) {
            if (!Link()->AllReached(8))
                break;
            Common2D()->HideVersusWait();
        }
        step_ = STEP_CREATE;
    case STEP_CREATE:
        GetDevice()->EvictManagedResources();
        if (Common2D() != NULL)
            Common2D()->ShowNowLoading();
        Models()->Create(48, 48);
        step_ = STEP_TEXTURES;
        break;
    case STEP_TEXTURES:
        if (LoadTextures())
            step_ = STEP_BOOST_TEXTURES;
        break;
    case STEP_BOOST_TEXTURES:
        if (LoadBoost())
            step_ = STEP_STAGE;
        break;
    case STEP_STAGE:
        if (LoadStage())
            step_ = STEP_SKIN;
        break;
    case STEP_SKIN:
        if (LoadSkin())
            step_ = STEP_AVATARS;
        break;
    case STEP_AVATARS:
        if (AvatarsLoaded())
            step_ = STEP_SCENERY;
        break;
    case STEP_SCENERY: {
        for (int i = 0; i < stage->propCount; i++) {
            Prop* prop = &stage->props[i];
            if (prop->HasModel()) {
                prop->Update(0.0f);
                if (prop->instanced == 0)
                    prop->Skin(false);
                else
                    prop->MakeInstances(0);
                prop->Measure();
            }
        }
        step_ = STEP_SIGNS;
        break;
    }
    case STEP_SIGNS: {
        SongData* info = Avatars()->Song(Options()->stageId);
        std::string name(info->art);
        if ("honey" == name && secondHoney)
            name += "_2";
        if (Signs()->Load(name.c_str(), Options()->difficulty)) {
            if (info->kind == 2) {
                Subtitles()->Start(1);
                step_ = STEP_STAFF_ROLL;
            } else if (info->kind == 4) {
                Subtitles()->Start(2);
                step_ = STEP_STAFF_ROLL;
            } else if (info->kind == 8) {
                Subtitles()->Start(3);
                step_ = STEP_STAFF_ROLL;
            } else if (info->kind == 9) {
                Subtitles()->Start(4);
                step_ = STEP_STAFF_ROLL;
            } else if (info->kind == 10) {
                Subtitles()->Start(5);
                step_ = STEP_STAFF_ROLL;
            } else {
                step_ = STEP_SOUND;
            }
        }
        break;
    }
    case STEP_STAFF_ROLL:
        if (Subtitles()->Loaded())
            step_ = STEP_SOUND;
        break;
    case STEP_SOUND: {
        SongData* current = Avatars()->Song(Options()->stageId);
        float loud = current->musicVolume[Options()->difficulty] / 100.0f;
        float hitVolume = current->shotVolume[Options()->difficulty] / 100.0f;
        std::string music(current->folder);
        std::string shot(current->music[Options()->difficulty]);
        std::string spare(current->shots[Options()->difficulty]);
        if ("bgm_b-503_honey" == music && secondHoney)
            shot = "_2" + shot;
        if (GuideVoice()->LoadMusic(music.c_str(), shot.c_str(), spare.c_str(), loud, hitVolume, false) != true) {
        } else {
            GuideVoice()->MusicRequested();
            keybd_event(VK_SPACE, 0, 0, 0);       // keeps the screen saver away
            step_ = STEP_SOUND_WAIT;
        }
        break;
    }
    case STEP_SOUND_WAIT:
        if (GuideVoice()->MusicLoading() == false) {
            keybd_event(VK_SPACE, 0, KEYEVENTF_KEYUP, 0);
            GuideVoice()->SetTapSound(Options()->soundId);
            GuideVoice()->Play(1);
            GuideVoice()->PlayFreeTap(1, true);
            GuideVoice()->PlayFreeTap(0, true);
            if (Common2D() != NULL)
                Common2D()->HideNowLoading();
            if (Options()->controllers == MODE_TUTORIAL || Options()->controllers == MODE_DEMO) {
                Signs()->DropHelp();
                step_ = STEP_WAIT_START;
            } else {
                loadTime = 1.0f;
                step_ = STEP_INTRO;
                introVoice = 0;
            }
            pass = 1;
        }
        break;
    case STEP_INTRO:
        loadTime -= Clock()->Seconds();
        if (loadTime <= 0.0f) {
            loadTime = 15.9f;
            if (Common2D() != NULL) {
                Common2D()->ShowControls(4, 13, 0, 0, false);
                Common2D()->time->Set((int)loadTime, false, 5);
                Common2D()->time->Show();
            }
            step_ = STEP_READY;
        }
        if (VoiceTask() != NULL && introVoice == 0) {
            if (SpeaksAbroad(Options()->navigatorId))
                VoiceTask()->Say(1, Options()->navigatorId, 21, 3, 0, true, -1, NULL);
            else
                VoiceTask()->Say(0, Options()->navigatorId, 21, 0, 0, true, -1, NULL);
            introVoice = 1;
        }
        pass = 2;
        break;
    case STEP_READY:
        loadTime -= Clock()->Seconds();
        if (loadTime <= 0.0f || Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) {
            GuideVoice()->Start(1, "SE_TUNE", false, 0, 0, NULL);
            if (Common2D() != NULL) {
                Common2D()->HideControls();
                Common2D()->time->Clear();
                Common2D()->time->Hide();
            }
            loadTime = 1.0f;
            step_ = STEP_COUNT;
        } else {
            if (Common2D() != NULL)
                Common2D()->time->Set((int)loadTime, false, 5);
            pass = 2;
        }
        break;
    case STEP_COUNT:
        loadTime -= Clock()->Seconds();
        if (loadTime <= 0.0f) {
            introVoice = 2;
            if (VoiceTask() != NULL)
                VoiceTask()->Stop();
            if (role != 0) {
                Link()->Reach(32);
                Common2D()->ShowVersusWait();
            }
            Signs()->DropHelp();
            step_ = STEP_WAIT_START;
        }
        break;
    case STEP_WAIT_START:
        if (role != 0) {
            if (!Link()->AllReached(32))
                break;
            Common2D()->HideVersusWait();
        }
        step_ = STEP_START;
    case STEP_START:
        frame = 0;
        frameOffset = 1;
        Inputs()->SetFrame(frame);
        Inputs()->StartRecorders();
        Voice()->SetFrame(frame);
        Voice()->StartStage();
        GuideVoice()->StartMusic(0, false);
        bonusFrame = 0;
        hitIndex.clear();
        hitIndex.resize(2, -1);
        hitChild.clear();
        hitChild.resize(2, -1);
        firstNote.clear();
        firstNote.resize(2, 0);
        firstOpen.clear();
        firstOpen.resize(2, 0);
        unknown234 = 0;
        zoom = 1.0f;
        for (int i = 0; i < 4; i++) {
            places[i].Place(0.0f, 0.0f, 0.0f);
            spread[i].Place(0.0f, 0.0f, 0.0f);
            gaps[i].ahead = 0.0f;
            gaps[i].slide = 0.0f;
        }
        cut = 0;
        endVoicePlayed = false;
        endFrame = -1;
        trailPart = -1.0f;
        trailShown.resize(4, false);
        hintLane = -1;
        hintNote = -1;
        step_ = STEP_PLAY;
        break;
    case STEP_PLAY: {
        playedFrames++;
        int side = Options()->localPlayer;
        int place = 0;
        float own = Score(side)->Base();
        float top = own;
        for (int i = 0; i < Options()->players; i++) {
            if (i == side)
                continue;
            float other = Score(i)->Base();
            if (own < other) {
                top = other;
                place++;
            }
        }
        int was = Score(side)->Place();
        if (place != was) {
            signTime = (int)time;
            signKind = place - was;
            Score(side)->SetPlace(place);
        }
        bool end = false;
        bool finished = false;
        if (endFrame < 0 && Options()->itemMode == 20 && Find(Options()->localPlayer)->Breaks() == 0) {
            endFrame = 120;
            end = true;
        } else {
            endFrame--;
            if (endFrame == 0)
                finished = true;
        }
        if (endFrame < 0) {
            const float length = 1000.0f / 60.0f;
            if (max(0.0f, frame * length / 1000.0f) >= stage->duration) {
                end = true;
                finished = true;
            }
        }
        if (end) {
            if (Test()->unknown08 != 0)
                Logger()->running = false;
            if (Options()->controllers != MODE_TUTORIAL && Options()->controllers != MODE_DEMO && Test()->unknown08 != 0) {
                const int size = 0x4B000;
                char* buffer = new char[size];
                int used = 0;
                if (buffer != NULL) {
                    Tune()->Find(Options()->localPlayer)->WriteLog(buffer, &used, size - 1);
                    if (Test()->unknown08 != 0 && Targets()->Logged())
                        Logger()->SaveMarks(buffer, used, 200);
                    delete buffer;
                    buffer = NULL;
                }
            }
            Inputs()->DropRecorders();
            Voice()->AllOff();
            if (Options()->controllers != MODE_TUTORIAL && Options()->controllers != MODE_DEMO) {
                PlayResult result;
                Session* card = CurrentSession();
                for (int i = 0; i < Options()->players; i++) {
                    memset(&result, 0, sizeof(result));
                    if (i == Options()->localPlayer) {
                        result.skin = Options()->skinId;
                        result.sound = Options()->soundId;
                        result.navigator = Options()->navigatorId;
                        result.item = Options()->itemMode;
                        result.stage = Options()->stageId;
                        result.difficulty = Options()->difficulty;
                        if (endFrame != 120) {
                            result.clear = Score(i)->IsClear();
                            result.noMiss = Score(i)->HasNoMiss();
                            result.fullChain = Score(i)->IsFullChain();
                            result.perfect = Score(i)->IsPerfect();
                        }
                        result.base = (unsigned)Score(i)->Base();
                        result.chainBonus = (unsigned)Score(i)->ChainBonus();
                        result.clearBonus = result.clear ? (unsigned)ClearBonus(false) : 0;
                        for (int j = 0; j < 4; j++)
                            result.counts[j] = Score(i)->CountOf(j);
                        result.maxChain = Score(i)->MaxChain();
                        result.chainPercent = result.maxChain * 100 / Score(i)->AllChain();
                        result.adlibs = Score(i)->AdlibHits();
                        if (Score(i)->AdlibTotal() > 0u)
                            result.adlibPercent = result.adlibs * 100 / Score(i)->AdlibTotal();
                        result.rank = RankOf((float)(unsigned)(result.base + result.chainBonus + result.clearBonus));
                        result.medal = GoalOf((float)(unsigned)(result.base + result.chainBonus + result.clearBonus));
                        result.reward = RewardOf(Options()->StageCount(), result.clear, result.noMiss, result.fullChain, result.perfect,
                                                 result.rank, result.medal, result.item);
                        if (result.noMiss)
                            result.noMissRun = card->NoMissRun() + 1;
                        else
                            result.noMissRun = 0;
                        result.freeTaps[0] = Find(i)->FreeTaps(0);
                        result.freeTaps[1] = Find(i)->FreeTaps(1);
                        result.hits[0] = Find(i)->SideHits(0);
                        result.hits[1] = Find(i)->SideHits(1);
                        result.firstPlay = card->SignedIn() && card->PlayCount(result.stage, result.difficulty) <= 0u;
                        result.unknown6C = 0;
                        result.bonusCoins = 0;
                        result.unknown74 = 0;
                    }
                    PlayerOf(i)->AddResult(result);
                }
            }
        }
        if (finished) {
            step_ = STEP_DONE;
        } else {
            SyncMusic();
            UpdateFrame();
            Inputs()->SetFrame(frame + frameOffset);
            Voice()->SetFrame(frame + frameOffset);
            UpdateFeedback();
            frame += frameOffset;
            Sprites()->Advance();
            for (int i = 0; i < Options()->players; i++)
                avatars[i].Advance(0, slowPart, i == Options()->localPlayer, false);
            Sparks()->Update(step, beat, time, stage);
            UpdateTutorial();
            pass = 3;
        }
        break;
    }
    }
}

/** Draws a frame of play. CTuneGameManager::QueueDraw() puts it into the draw list for CTuneGameManager::pass 3. */
// FUNCTION: GC471 0x00663090
static void DrawPlayPass()
{
    Tune()->Draw();
}

// FUNCTION: GC471 0x00664f80
void CTuneGameManager::QueueDraw()
{
    if (pass != 0) {
        DrawList* list;
        Lists()->Take(&list);
        DrawCall callNo;
        if (pass == 1)
            callNo.draw = DrawLoadPass;
        else if (pass == 2)
            callNo.draw = DrawIntroPass;
        else if (pass == 3)
            callNo.draw = DrawPlayPass;
        AddDrawCall(list, 500.0f, callNo);
        Lists()->Give(list);
        pass = 0;
    }
}

// FUNCTION: GC471 0x00645e00
void CTuneGameManager::DrawLoading()
{
    world.Identity();
    screen.Orthographic(0.0f, (float)ScreenWidth(), (float)ScreenHeight(), 0.0f, 0.0f, 1000.0f);
    GetDevice()->SetTransform(D3DTS_VIEW, (D3DMATRIX*)&world);
    GetDevice()->SetTransform(D3DTS_PROJECTION, (D3DMATRIX*)&screen);
    SetWorld(GetDevice(), NULL, 0);
    Judge* judge = Find(Options()->localPlayer);
    if (judge != NULL) {
        std::vector<MarkKind> kinds;
        bool pairsId;
        judge->KindsUsed(kinds, &pairsId);
        Signs()->DrawHelpBack();
        Signs()->DrawHelp(kinds, pairsId);
    }
}

// FUNCTION: GC471 0x00640070
void CTuneGameManager::SyncMusic()
{
    const float length = 1000.0f / 60.0f;
    int goal = (int)((frame + frameOffset) * length);
    int player = Options()->localPlayer;
    int theAt = -1;
    int apartInfo = -1;
    StageData* current = Stages()->Current();
    if (current != NULL) {
        bool past = true;
        for (unsigned i = 0; i < current->noteCounts.size(); i++) {
#ifdef PORT_FILES
            if (current->noteCounts[i] == 0)
                continue;          // the original reads the time before the first
#endif
            if (goal < current->noteTimes[i][current->noteCounts[i] - 1]) {
                past = false;
                break;
            }
        }
        if (past != true && GuideVoice()->IsPlaying(SOUND_MUSIC) == true) {
            goal -= Config()->musicDelay;
            theAt = GuideVoice()->Position(SOUND_MUSIC);
            apartInfo = goal - theAt;
            int limit = Config()->musicDrift;
            if (abs(apartInfo) > limit || (Config()->musicSyncFrames >= 1 && (frame + frameOffset) % Config()->musicSyncFrames == 0))
                GuideVoice()->SeekMusic(goal);
        }
    }
}

/** Something that happens at a fixed time of the tutorial song. */
struct TutorialStep {
    float time;                    ///< Song time in ms.
    int page;                      ///< Label to go to in the how-to-play movie, see `kTutorialLabels` in
                                   ///< `common2d.cpp`. With #judge: 16 switches automatic play on, 17 and 18 off.
    bool judge;                    ///< Switches automatic play instead of turning the page.
};
/** Length of a beat in the tutorial song, which has 133 per minute, in ms. */
// GLOBAL: GC471 0x006e8c98
const float kTutorialBeat = 60000.0f / 133.0f;    // ms
/** What happens in the tutorial, in order of time. First the program shows a kind of note, then the player tries it. */
// GLOBAL: GC471 0x0080b618
static TutorialStep tutorialSteps[38] = {
    {kTutorialBeat * 20.0f, 0, 0}, {kTutorialBeat * 20.0f, 18, 0}, {kTutorialBeat * 34.0f, 1, 0}, {kTutorialBeat * 36.0f, 2, 0},
    {kTutorialBeat * 36.0f, 16, 0}, {kTutorialBeat * 38.0f, 16, 1}, {kTutorialBeat * 52.0f, 3, 0}, {kTutorialBeat * 52.0f, 17, 0},
    {kTutorialBeat * 54.0f, 17, 1}, {kTutorialBeat * 68.0f, 4, 0}, {kTutorialBeat * 68.0f, 16, 0}, {kTutorialBeat * 70.0f, 16, 1},
    {kTutorialBeat * 84.0f, 5, 0}, {kTutorialBeat * 84.0f, 17, 0}, {kTutorialBeat * 86.0f, 17, 1}, {kTutorialBeat * 100.0f, 6, 0},
    {kTutorialBeat * 100.0f, 16, 0}, {kTutorialBeat * 102.0f, 16, 1}, {kTutorialBeat * 116.0f, 7, 0}, {kTutorialBeat * 116.0f, 17, 0},
    {kTutorialBeat * 118.0f, 17, 1}, {kTutorialBeat * 132.0f, 8, 0}, {kTutorialBeat * 132.0f, 16, 0}, {kTutorialBeat * 134.0f, 16, 1},
    {kTutorialBeat * 148.0f, 9, 0}, {kTutorialBeat * 148.0f, 17, 0}, {kTutorialBeat * 150.0f, 17, 1}, {kTutorialBeat * 164.0f, 10, 0},
    {kTutorialBeat * 164.0f, 16, 0}, {kTutorialBeat * 166.0f, 16, 1}, {kTutorialBeat * 180.0f, 11, 0}, {kTutorialBeat * 180.0f, 17, 0},
    {kTutorialBeat * 183.5f, 17, 1}, {kTutorialBeat * 196.0f, 12, 0}, {kTutorialBeat * 212.0f, 13, 0}, {kTutorialBeat * 256.0f, 14, 0},
    {kTutorialBeat * 256.0f, 18, 0}, {kTutorialBeat * 272.0f, 15, 0},
};
/** The next entry of #tutorialSteps, 38 when all are done. */
// GLOBAL: GC471 0x007f24d4
static int tutorialStep;

// FUNCTION: GC471 0x0066a770
void CTuneGameManager::UpdateTutorial()
{
    if (Options()->controllers != MODE_TUTORIAL || Tutorial2D() == NULL)
        return;
    int count = 38;
    if (count <= 0)
        return;
    if (time < tutorialSteps[0].time) {
        tutorialStep = 0;
        return;
    } else {
        while (true) {
            if (tutorialStep >= count)
                return;
            if (tutorialSteps[tutorialStep].time <= time) {
                if (tutorialSteps[tutorialStep].judge) {
                    if (tutorialSteps[tutorialStep].page == 16)
                        judges.back()->SetAuto();
                    else if (tutorialSteps[tutorialStep].page == 17 || tutorialSteps[tutorialStep].page == 18)
                        judges.back()->ClearAuto();
                } else {
                    Tutorial2D()->Goto(tutorialSteps[tutorialStep].page);
                }
                tutorialStep++;
            } else {
                return;
            }
        }
    }
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00438120 ??_GCTuneGameManager@@UAEPAXI@Z

// FUNCTION: GC471 0x0065fe20
CTuneGameManager::~CTuneGameManager()
{
}

// FUNCTION: GC471 0x004383b0 ??_EAvatar@@UAEPAXI@Z
