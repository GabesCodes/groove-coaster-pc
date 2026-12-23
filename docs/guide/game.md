# From startup to game over {#guide_game}

The whole program is a list of **tasks**. Each screen is one task, and three tasks above them decide which screen comes next. This page follows them in order.

[TOC]

## One frame

The program runs 60 frames per second. In each one, in this order:

1. The boosters' switches are read.
2. Every task gets `Update()`, lowest priority number first.
3. CInputManager::Update() files the switches as this frame's buttons. So a task always sees the buttons of the frame **before**. The game's timing settings count on that.
4. Every task gets `Draw()`, then the picture is shown.

Screens count frames, not time. The song does too: its clock is the frame number times 1000/60 ms, and CTuneGameManager::SyncMusic() moves the music if it drifts away from that.

## A screen

Every screen is a CSeqTaskBase with these states:

| State | Meaning |
|---|---|
| 1 `TASK_LOADING` | Its movies and pictures are being loaded |
| 2 `TASK_LOADED` | Everything is there. The screen starts its script |
| 3 `TASK_RUNNING` | The player sees it |
| 99 `TASK_ENDING` | CSeqTaskBase::Close() was called |
| 0 `TASK_ENDED` | It waits for its children and then removes itself |

What a screen does is mostly a **script**: a table of SeqCommand rows such as "play this part of the movie", "wait for that label", "call this function until it answers yes". CSeq_Base runs it a little further every frame.

A parent starts a child with TaskPlace::Start() and asks each frame with `HasChild()` whether it is still there. That is all the coordination there is.

## 1. Startup

The original begins at `0063C360`. It reads `system.cfg`, `expconfig.cfg`, `debug.cfg` and `score.cfg`, then makes the Direct3D device, the renderers and fonts, the movie player and the input. Then, a step per frame (`0063C860`):

1. Load the sounds.
2. Start the tasks that always run: CLoopFirstTask (first in each frame), CLoopLastTask (last) and CNesysCommTask, the player's records and the network.
3. Load the operator's settings (CBackupData), then the lists of songs, avatars, items and titles (CTuneGameParamManager).
4. Load the item pictures.
5. Start CCommon2DTask, the header, footer and timer of every menu, and CCommon3DTask, the tunnel behind the menus.
6. Start CGameTotalTask. From here on it is in charge.

@note The original also checks the cabinet's computer, coin box and network, and shows errors. Our program (`port/flow/main.cpp`) leaves that out.

## 2. The outer loop: CGameTotalTask

It repeats four phases for as long as the program runs:

```{.unparsed}
  Notice ──► Attract loop ──► Start screen ──► Game ──┐
 (once)          ▲                 │                  │
                 │   gave up or    │                  │
                 ├─── ran out ◄────┘                  │
                 └────────────────────────────────────┘
```

| Phase | Task | Ends when |
|---|---|---|
| Notice | CNoticeTask | Its movie is over. Shown once, right after startup |
| Attract loop | CDemoLoopTask | Somebody presses a button or puts in a coin and there is a credit, or shows a card. A card needs no credit yet |
| Start screen | CStartTask | The player has started, given up, or run out of time |
| Game | CGameTask | The game is over |

Next to them it keeps CStageBgmTask, the previews in the song list, and CVoiceTask, the navigator's voice.

## 3. Attract loop: CDemoLoopTask

While nobody plays, screens follow each other and start again:

**logos** (CSignatureTask) → **news** (CNewsTask) → **title** (CTitleTask) → **hit chart** → **demo** (CDemoPlayTask) → **ranking** → logos

- The demo is a real song in the normal song code, played by the program: Judge::SetAuto().
- Each of them can be switched off in `expconfig.cfg`. The logos and the title are always shown the first time.
- After a game the ranking comes first, if there is one.
- Hit chart and ranking need the server. Our program skips both.

## 4. Start screen: CStartTask

1. Wait for a NESiCA card, or for the button to play without one.
2. With a card: check it. A new one asks for a name (`nameentry.cpp`). A known one shows its player and asks "use this card?".
3. Take the credit. If there is none, wait for a coin. The first game of a new card is free.
4. Tell the outer loop the result: play with card, play as guest, or back to the attract loop.

Every question has a time limit. When it runs out, the attract loop comes back.

@note In our program the card is a file, there is always a card, and play is free.

## 5. The game: CGameTask

CGameTask::Update() is one long list of steps, #CreditState. In the order in which a solo player meets them:

| Step | Task | What happens |
|---|---|---|
| Rewards | CTrophyRewardTask | Only with a card, and only if trophies have earned something new |
| Customize | CCustomTask | Avatar, title, navigator, strength of the vibration |
| Kind of game | CSelectGameTask | Solo, linked cabinets, event or tutorial |
| Song | CSelectMusicTask | The song list |
| Song settings | CDifficultyTask | Difficulty, item, skin and tap sounds |
| Play | CGameMainTask | The song, see below |
| Result | CResultTask | Counts, score, rank and coins |
| | | *Song to result again until no song is left* |
| Rewards | CRewardTask | Only with a card: coins, new player titles, progress |
| Game over | CGameOverTask | The navigator says goodbye, choices are saved |

- **How many songs** is the operator's setting (ScoreRule::stages): 2 from the factory, 3 in our program. Linked and event games bring their own number, and an event always has 3.
- **The tutorial** is a song of its own. It uses up no song and leads back to the kind of game.
- **A guest** skips the rewards.
- Stamps, event rewards, matching, event rules and the unlock shop belong to this list too. They need the server or a second cabinet, so our program skips them.

## 6. One song: CGameMainTask

CGameMainTask only calls CTuneGameManager::Run(), which goes through #TuneStep:

1. **Load**: textures, the chart (CTuneGameManager::LoadStage()), skin, avatars, scenery, song title, music. LoadStage() also makes a Judge and a ScoreState for each player. The score plays the chart once perfectly to learn the highest possible chain.
2. **Ready**: shows which controls the song uses. A button or 15.9 seconds go on.
3. **Play**: one step per frame:
   - CTuneGameManager::SyncMusic() keeps music and clock together.
   - CTuneGameManager::UpdateFrame() places path, camera and avatar.
   - CTuneGameManager::UpdateFeedback() judges and counts, see @ref guide_judging. It also plays the tap sounds and opens and closes the hit audio.
   - After the update, the scene is drawn from the same numbers.
4. **End**: when the song's length is over, or two seconds after the tenth MISS with the item BREAK. The result goes to CPlayerData::AddResult(), where the result screen finds it.

A failed gauge does not end a song. It only decides at the end whether the song is cleared.

## 7. Game over: CGameOverTask

It saves the choices for the next visit, waits until they are stored, shows "thank you for playing" and lets the navigator say goodbye. Then CGameTask ends, CGameTotalTask switches back to the attract loop, and everything starts again with section 3.

## Where to look in the source

| Topic | Files |
|---|---|
| Outer loop, attract loop | `gametotal`, `demoloop`, `attract`, `title` |
| Start screen, name entry | `start`, `nameentry` |
| Steps of a game | `credit` |
| Menus | `custom`, `selectgame`, `selectmusic`, `difficulty`, `result`, `reward`, `trophy`, `gameover` |
| Tasks and scripts | `task`, `seqtask`, `sequence` |
| The song | `gametask`, `tune`, `view`, `feedback`, `judge`, `score` |
| Player's records | `session` |
| What our program puts in place of the cabinet | `port/flow` |
