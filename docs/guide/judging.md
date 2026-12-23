# Judging and scoring {#guide_judging}

Two classes turn presses into a result. Judge decides **what happened** to each note. ScoreState decides **what it is worth**. This page explains both with the values of the installed game. The details are in `judge.h`.

[TOC]

## The clock

CTuneGameManager::UpdateFeedback() calls Judge::Update() and then ScoreState::Update() once per frame, 60 times per second of song. The time is always `frame * 1000 / 60`, cut to whole milliseconds. How fast the picture is drawn has no influence on the score.

The judge adds the input correction (`JudgTimeOffset` of `system.cfg` plus the song's own value, both 0) and calls the result **judging time**. All times in `judge.h` mean this one.

Original and rebuilt code calculate with 24 bits of precision on the x87 unit, because Direct3D sets it so. With another setting the last digits of the score can differ.

## Notes

| Kind | On screen | How it is played |
|---|---|---|
| #MARK_TAP | HIT | Press one big button |
| #MARK_CRITICAL | CRITICAL | Press both, about 66 ms apart at most |
| #MARK_SLIDE | SLIDE | Flick one stick in the direction shown. Two at the same time: one with each |
| #MARK_HOLD | HOLD | Press one button and keep it down |
| #MARK_DUAL_HOLD | DUAL HOLD | The same with both |
| #MARK_SLIDE_HOLD | SLIDE HOLD | Flick and keep the direction |
| #MARK_BEAT | BEAT | Press again and again, at most 200 ms apart |
| #MARK_SCRATCH | SCRATCH | Change the stick's direction again and again, at most 250 ms apart |
| #MARK_MERRY | (spin) | Several hits one after the other, each judged like a tap |

An **AD-LIB** is a hidden tap. Hitting it gives points and chain. Missing it costs nothing.

@unsure The names on screen for dual hold and spin are not taken from the program. The others are in the item descriptions of `item.dat`.

Items can change notes before the song starts, see StageData::Prepare(). EASY TARGET makes slides to taps and sustained notes to holds. ONE HAND makes critical notes to taps and dual holds to holds. Note::originalKind keeps the first kind, because the points are shared out as if nothing had changed.

## The window of a note

```{.unparsed}
        earlyStart      early          time          late        lateEnd
  ───────────┼────────────┼──────────────┼─────────────┼────────────┼────► ms
   not heard │  too early │        press is graded     │  too late  │
             │   = MISS   │                            │   = MISS   │
```

- Before `earlyStart` the note does not react.
- Between `earlyStart` and `early` a press is too early. It uses up the note as a MISS. `earlyStart` is 0.45 beats before the note. Sustained notes have no such zone, and at high tempo it disappears for the others too.
- From `late` on it is a MISS without a press.
- `lateEnd` only concerns the hit audio.

`early` and `late` are the same distance from the note, set by difficulty:

| Difficulty | Window | GREAT | COOL | GOOD | Slides |
|---|---:|---:|---:|---:|---:|
| Simple | ±202 ms | below 50.5 | below 101 | below 202 | ±236 ms |
| Normal | ±168 ms | below 42 | below 84 | below 168 | ±202 ms |
| Hard, Extra | ±134 ms | below 33.5 | below 67 | below 134 | ±168 ms |

For a slide GREAT and COOL grow with the window: again a quarter and a half of it. GREAT is never below 32 ms (`GreatMinTime`), which none of these windows reaches. See Judge::Grade().

## Sustained notes

Beginning one must happen inside the window, but **when** gives no grade. What counts is the part of the length that was held: 80 % GREAT, 60 % COOL, 40 % GOOD, else MISS. If the last 20 % of a note are shorter than 66.7 ms, letting go up to 66.7 ms early still gives GREAT. See Judge::GradeSustain().

While it lasts, a note also gives **ticks**, one every 100 ms. They begin a quarter of the early window after the note.

## What Judge does in a frame

1. **Find.** Judge::FindTargets() looks for the first open note of each lane. Only the earliest can be played, plus others at the same time or during a sustained note. There are two lanes at most. The second one is for pairs.
2. **Read.** Each booster tries these notes, Judge::UpdateMark(). A note that takes the input ends the booster's turn. Each booster has its own part (Hold) in the note's state (MarkState).
3. **Settle.** Judge::Settle() combines the two parts. For most notes the better one counts, for critical notes and dual holds the worse. A pair of slides stands or falls together.
4. **Report.** The result goes to the picture at the avatar, the hit counts and the direction in which the mark flies off.
5. **Free taps.** A press that no note asked for makes a sound, but not within 200 ms after a judgement.
6. **Hit audio.** The hits of the chart are in a sound file of their own. Judge::GateShot() silences it after a MISS until the next hit.

## Items

| Item | Effect on judging |
|---|---|
| SAFE, SUPER SAFE | The first 10 or 20 misses become a GOOD |
| JUST, IMPOSSIBLE | Everything below GREAT is a MISS |
| MIRROR, REVERSE | Directions are turned round, Judge::MapDirection() |
| MUSIC PLAYER | The hit audio is never silenced |
| PERFECT PLAYER | The same, and every AD-LIB sounds at its time |
| BREAK | The tenth MISS ends the song |

## Points

A perfect play is worth exactly 1,000,000:

| Part | Highest | How |
|---|---:|---|
| Notes | 850,000 | Shared out by the weight of all notes and ticks |
| Chain | 100,000 | Longest chain divided by the longest possible one |
| Clear | 50,000 | For a gauge of 70 % or more at the end |

**Weights:**

| Kind | Note | Each tick |
|---|---:|---:|
| Critical, slide | 2 | |
| Tap, each hit of a spin | 1 | |
| Beat, scratch, slide hold, dual hold | 1 | 0.2 |
| Hold | 0.5 | 0.1 |
| AD-LIB | 0.5 | |

ScoreState::PointValue() adds up the weights of the chart, and 850,000 divided by the sum is the value of one unit. GREAT gives all of a note's points, COOL 75 %, GOOD 50 %. Ticks are always full.

Adding many small numbers leaves an error in the last digits. So a play with only GREAT, the full chain and every AD-LIB is set to exactly 850,000 at the end. That does not happen if an item changed the notes.

## Chain

- A hit adds 1. Critical notes and dual holds add 2.
- From a chain of 10 on a hit adds twice as much, from 100 on four times.
- A tick adds 1, for a dual hold 2, and is never multiplied.
- A MISS sets it to 0. A missed AD-LIB does not.

Because of the multiplication the chain is much higher than the number of notes. ScoreState::Setup() finds the highest possible one by playing the chart once with GREAT everywhere.

## Gauge

It starts at 30 % on Simple, 20 % on Normal and 10 % on Hard and Extra. From 70 % on the song counts as cleared, ScoreState::IsClear().

What a grade changes depends on the difficulty and on how full the gauge is already. For Hard and Extra:

| Gauge | MISS | GOOD | COOL | GREAT | Tick |
|---|---:|---:|---:|---:|---:|
| 70 % and more | -15 | 0.1 | 0.5 | 1.0 | 0.1 |
| 50 to 70 % | -10 | 0.1 | 1.0 | 1.5 | 0.1 |
| below 50 % | -5 | 0.3 | 2.0 | 3.0 | 0.1 |

These numbers are multiplied by 100 divided by the number of notes, so long songs move the gauge in smaller steps. Two ticks count as a tenth of a note there. The avatar changes gains, not losses, and sets the upper limit. AD-LIBs do not move the gauge. See ScoreState::AddGauge().

## Result

| Award | Condition |
|---|---|
| Clear | Gauge 70 % or more |
| No miss | No MISS. One that a shield turned into a GOOD does not count |
| Full chain | No miss, and every AD-LIB hit |
| Perfect | Exactly 1,000,000 points |

The rank follows from the points: 900,000 for the best, then 800,000, 700,000, 500,000 and 300,000. Two further goals are at 950,000 and 990,000. See RankOf() and GoalOf().

## In the source

| Question | Function |
|---|---|
| Which note does a press belong to? | Judge::FindTargets(), Judge::UpdateMark() |
| How good is a press? | Judge::Grade() |
| How good is a sustained note? | Judge::GradeSustain() |
| Is a flick right? | Judge::IsFlicked() |
| When is a note over? | Judge::Settle() |
| When is the hit audio heard? | Judge::GateShot() |
| How many points and how much chain? | ScoreState::Advance(), ScoreState::AddResult() |
| How does the gauge move? | ScoreState::AddGauge() |

The numbers above were read from `score.cpp`, `stage.cpp` and `system.cfg`.
