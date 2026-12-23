/**
 * @file
 * Makes the sprites of a song and hands them out. See `view.h` and `setup.h`.
 */
#include "track.h"
#include "sprite.h"
#include "judge.h"
#include "setup.h"

// FUNCTION: GC471 0x005f00b0
void SparkSet::Create(StageData* stage)
{
    current = 0;
    if (stage != NULL) {
        sprites.clear();
        sprites.resize(stage->effectCount);
        for (int i = 0; i < stage->effectCount; i++) {
            sprites[i].resize(64, NULL);
            for (int j = 0; j < 64; j++) {
                sprites[i][j] = Sprites()->Make(1, stage->effectKeys[i].animation, kSpriteOnce, 2, 0, 0, true);
                if (sprites[i][j] != NULL) {
                    sprites[i][j]->scale.Place(0.025f, 0.025f, 1.0f);
                }
            }
        }
    }
}

// FUNCTION: GC471 0x005f0220
void SparkSet::Draw(float step, float fade)
{
    for (int i = 0; i < 64; i++) {
        Spark* spark = &sparks[i];
        if (spark->age >= 0.0f && spark->kind >= 0) {
            Sprite* sprite = NULL;
            if (current < (int)sprites.size() && i < (int)sprites[current].size()) {
                sprite = sprites[current][i];
            }
            if (sprite != NULL) {
                Sprites()->Add(sprite);
                sprite->frame = (int)((spark->life - spark->age) / step);
                sprite->position.Set(spark->position);
                sprite->shift = spark->shift;
                sprite->color.Set(spark->color);
                if (spark->age < fade) {
                    sprite->color.a *= spark->age / fade;
                } else if (spark->age + fade >= spark->life) {
                    sprite->color.a *= (spark->life - spark->age) / fade;
                }
            }
        }
    }
}

// FUNCTION: GC471 0x0065f940
Sprite* MarkSprites::Next(int page, int animation)
{
    Sprite* sprite = NULL;
    if (page == this->page && animation == this->animation) {
        sprite = sprites[next];
        next = (next + 1) % 8;
    }
    return sprite;
}

// FUNCTION: GC471 0x0065f9b0
Sprite* CTuneGameManager::NextHit(unsigned side, unsigned large)
{
    Sprite* sprite = NULL;
    if (side < 4 && large < 2) {
        nextHit[side][large] = (nextHit[side][large] + 1) % 4u;
        sprite = effects[113 + side * 2 * 8 + large * 8 + nextHit[side][large]];
    }
    return sprite;
}

// FUNCTION: GC471 0x0065fa70
Sprite* CTuneGameManager::SlideSprite(int unused, int direction, int count)
{
    Sprite* sprite = NULL;
    if (direction < 0) {
        switch (count) {
        case 1: sprite = effects[198]; break;
        case 2: sprite = effects[200]; break;
        }
    } else if (direction > 0) {
        switch (count) {
        case 1: sprite = effects[199]; break;
        case 2: sprite = effects[201]; break;
        }
    }
    return sprite;
}

// FUNCTION: GC471 0x0065fdb0
Sprite* CTuneGameManager::FindMarkSprite(int page, int animation)
{
    Sprite* sprite = NULL;
    for (unsigned i = 0; i < markSprites.size(); i++) {
        sprite = markSprites[i].Next(page, animation);
        if (sprite != NULL) {
            break;
        }
    }
    return sprite;
}

// FUNCTION: GC471 0x00660060 ??0MarkSprites@@QAE@HH@Z
MarkSprites::MarkSprites(int page, int animation)
    : page(page), animation(animation), next(0)
{
    sprites.resize(8, NULL);
    for (int i = 0; i < 8; i++) {
        sprites[i] = Sprites()->Make(1, animation, 0, 2, 0, page - 14, true);
    }
}

/**
 * Makes a sprite and sets its color and size, see SpriteManager::Make().
 * @param color     Color of the sprite.
 * @param width     Factor for its width.
 * @param height    Factor for its height.
 * @param bank      Bank of the SpriteManager, 0 common or 1 skin.
 * @param index     Animation in that bank.
 * @param flags     Flags such as #kSpriteOnce.
 * @param order     List it is drawn in.
 * @param model     Texture to begin with, counted from the bank's first.
 * @param page      Page to begin with, counted in the same way.
 * @param children  True also makes the sprites of its layers.
 * @return The sprite, or NULL without such an animation or when all sprites are used.
 * @callers CTuneGameManager::MakeMarkSprites(), CTuneGameManager::MakeSprites()
 */
// FUNCTION: GC471 0x00660550
static Sprite* MakeColored(const Color& color, float width, float height, int bank, int index, int flags, int order, int model, int page, bool children)
{
    Sprite* sprite = NULL;
    sprite = Sprites()->Make(bank, index, flags, order, model, page, children);
    if (sprite != NULL) {
        sprite->color = color;
        sprite->scale.Place(width, height, 1.0f);
    }
    return sprite;
}

// FUNCTION: GC471 0x00660b10
void CTuneGameManager::MakeMarkSprites(Note* note, int first)
{
    Color main;
    Color burstNo;
    Color white;
    main.Unpack(note->color);
    burstNo.Unpack(note->burstColor);
    if (note->symbol >= 0) {
        int symbolIndex = first;
        note->sprites[symbolIndex] = MakeColored(main, 0.025f, 0.025f, 1, 3, kSpriteOnce, 0, 0, note->symbol - 1, true);
    }
    {
        int ringIndex = first + 1;
        note->sprites[ringIndex] = MakeColored(white, 0.025f, 0.025f, 1, 2, kSpriteOnce, 0, 0, 0, true);
    }
    if (note->burst >= 0) {
        int burstIndex = first + 2;
        if (note->effect >= 0) {
            note->sprites[burstIndex] = Sprites()->Make(1, note->effect, kSpriteOnce, 2, 0, note->burst - 14, true);
        } else if (note->unknown14 >= 0) {
            note->sprites[burstIndex] = Sprites()->Make(1, note->unknown14, kSpriteOnce, 2, 0, note->burst - 14, true);
        }
        if (note->sprites[burstIndex] != NULL) {
            note->sprites[burstIndex]->color = burstNo;
            note->sprites[burstIndex]->scale.Place(0.025f, 0.025f, 1.0f);
        }
    }
}

/** Animation in bank 0 of a MISS result, by chain level. GOOD, COOL and GREAT follow it. */
// GLOBAL: GC471 0x006e9040
const int kResultSprites[3] = {9, 14, 19};
/**
 * Animation in bank 0 of each control hint, by #MarkKind. -1 for none. Number 8 is no kind but the arrow for slides.
 */
// GLOBAL: GC471 0x006e9050
const int kNoticeSprites[16] = {-1, 61, 66, 62, 63, 64, 61, -1, 67, 65, 69, -1, -1, -1, -1, 68};

// FUNCTION: GC471 0x00660d20
void CTuneGameManager::MakeSprites()
{
    Sparks()->Create(stage);
    unsigned lanes = Stages()->Current()->noteCounts.size();
    markSprites.clear();
    for (unsigned laneInfo = 0; laneInfo < lanes; laneInfo++) {
        int count = stage->noteCounts[laneInfo];
        int* times = stage->noteTimes[laneInfo];
        Note* notesNo = stage->notes[laneInfo];
        for (int i = 0; i < count; i++) {
            Note* note = &notesNo[i];
            Color main;
            Color curBurst;
            Color curWhite;
            main.Unpack(note->color);
            curBurst.Unpack(note->burstColor);
            if (IsNone(note, false) != true) {
                switch (note->kind) {
                case MARK_TAP:
                case MARK_CRITICAL:
                    note->sprites.resize(3, NULL);
                    break;
                case MARK_SLIDE:
                    note->sprites.resize(4, NULL);
                    note->sprites[3] = MakeColored(main, 0.025f, 0.025f, 1, 39, kSpriteOnce, 0, 0, 0, true);
                    break;
                case MARK_HOLD:
                    note->sprites.resize(4, NULL);
                    note->sprites[3] = MakeColored(main, 0.025f, 0.025f, 1, 3, kSpriteOnce, 0, 0, 29, true);
                    break;
                case MARK_SCRATCH:
                    note->sprites.resize(4, NULL);
                    note->sprites[3] = MakeColored(main, 0.025f, 0.025f, 1, 3, kSpriteOnce, 0, 0, 30, true);
                    break;
                case MARK_BEAT:
                    note->sprites.resize(note->pathCount + 3, NULL);
                    if (note->symbol >= 0) {
                        int points = note->pathCount;
                        for (int jNo = 0; jNo < points; jNo++) {
                            int k = jNo + 3;
                            note->sprites[k] = MakeColored(main, 0.025f, 0.025f, 1, 3, kSpriteOnce, 0, 0, note->symbol - 1, true);
                        }
                    }
                    break;
                case MARK_MERRY: {
                    int children = note->children;
                    note->sprites.resize(children * 3, NULL);
                    for (int j = 1; j < children; j++) {
                        MakeMarkSprites(note, j * 3);
                    }
                    break;
                }
                case MARK_SLIDE_HOLD:
                    note->sprites.resize(6, NULL);
                    note->sprites[3] = MakeColored(main, 0.025f, 0.025f, 1, 39, kSpriteOnce, 0, 0, 10, true);
                    note->sprites[4] = MakeColored(main, 0.025f, 0.025f, 1, 3, kSpriteOnce, 0, 0, 41, true);
                    note->sprites[5] = MakeColored(main, 0.025f, 0.025f, 1, 39, kSpriteOnce, 0, 0, 10, true);
                    break;
                case MARK_DUAL_HOLD:
                    note->sprites.resize(4, NULL);
                    note->sprites[3] = MakeColored(main, 0.025f, 0.025f, 1, 3, kSpriteOnce, 0, 0, 42, true);
                    break;
                }
                MakeMarkSprites(note, 0);
                if (note->unknown20 >= 0 && note->unknown24 >= 0) {
                    if (FindMarkSprite(note->unknown20, note->unknown24) == NULL) {
                        markSprites.push_back(MarkSprites(note->unknown20, note->unknown24));
                    }
                }
            }
        }
    }
    effects.clear();
    effects.resize(202, NULL);
    nextAdlib.clear();
    nextAdlib.resize(2, 0);
    nextMiss.clear();
    nextMiss.resize(2, 0);
    nextSaved.clear();
    nextSaved.resize(2, 0);
    nextChain.clear();
    nextChain.resize(2, 0);
    nextHit.clear();
    nextHit.resize(4);
    for (unsigned i = 0; i < 4; i++) {
        nextHit[i].resize(2, 0);
    }
    effects[0] = Sprites()->Make(0, 6, kSpriteOnce, 5, 0, 0, true);
    effects[1] = Sprites()->Make(0, 7, kSpriteOnce, 5, 0, 0, true);
    effects[2] = Sprites()->Make(0, 83, kSpriteOnce, 6, 0, 0, true);
    effects[3] = Sprites()->Make(0, 59, kSpriteOnce, 6, 0, 0, true);
    effects[4] = Sprites()->Make(0, 60, kSpriteOnce, 6, 0, 0, true);
    effects[5] = Sprites()->Make(0, 74, kSpriteOnce, 6, 0, 0, true);
    effects[6] = Sprites()->Make(0, 84, kSpriteOnce, 6, 0, 0, true);
    for (unsigned a = 0; a < 2; a++) {
        for (unsigned b = 0; b < 2; b++) {
            int theBase = 9 + a * 24 + b * 12;
            for (unsigned cValue = 0; cValue < 4; cValue++) {
                int row = theBase + cValue * 3;
                for (unsigned d = 0; d < 3; d++) {
                    if ((Options()->itemMode == 9 || Options()->itemMode == 13) && cValue == 3) {
                        effects[row + d] = Sprites()->Make(0, 81, kSpriteOnce, 6, 0, 0, true);
                    } else {
                        effects[row + d] = Sprites()->Make(0, kResultSprites[d] + cValue, kSpriteOnce, 6, 0, 0, true);
                    }
                }
            }
        }
    }
    for (unsigned e = 0; e < 4; e++) {
        effects[57 + e] = Sprites()->Make(0, 56, kSpriteOnce, 1, 0, 0, true);
        effects[61 + e] = Sprites()->Make(0, 57, kSpriteOnce, 1, 0, 0, true);
    }
    for (unsigned f = 0; f < 4; f++) {
        effects[65 + f] = Sprites()->Make(0, 8, kSpriteOnce, 1, 0, 0, true);
        effects[69 + f] = Sprites()->Make(0, 9, kSpriteOnce, 1, 0, 0, true);
    }
    for (unsigned g = 0; g < 4; g++) {
        effects[73 + g] = Sprites()->Make(0, 70, kSpriteOnce, 1, 0, 0, true);
        effects[77 + g] = Sprites()->Make(0, 71, kSpriteOnce, 1, 0, 0, true);
    }
    for (unsigned h = 0; h < 4; h++) {
        effects[81 + h] = Sprites()->Make(0, 72, kSpriteOnce, 1, 0, 0, true);
        effects[85 + h] = Sprites()->Make(0, 73, kSpriteOnce, 1, 0, 0, true);
    }
    effects[7] = Sprites()->Make(1, 41, kSpriteOnce, 3, 0, 0, true);
    for (unsigned m = 0; m < 4; m++) {
        effects[89 + m] = Sprites()->Make(1, 28, kSpriteOnce, 3, 0, 0, true);
        effects[193 + m] = Sprites()->Make(1, 42, kSpriteOnce, 4, 0, 0, true);
    }
    for (unsigned nNo = 0; nNo < 4; nNo++) {
        int set = 93 + nNo * 5;
        for (unsigned o = 0; o < 5; o++) {
            effects[set + o] = Sprites()->Make(1, 29 + o, kSpriteOnce, 3, 0, 0, true);
        }
    }
    for (unsigned p = 0; p < 4; p++) {
        int player = 113 + p * 16;
        for (unsigned q = 0; q < 2; q++) {
            int groupNo = player + q * 8;
            for (unsigned r = 0; r < 8; r++) {
                effects[groupNo + r] = Sprites()->Make(1, q, 0, 2, 0, 0, true);
            }
        }
    }
    for (unsigned s = 0; s < 16; s++) {
        if (kNoticeSprites[s] != -1) {
            effects[177 + s] = Sprites()->Make(0, kNoticeSprites[s], kSpriteOnce, 6, 0, 0, true);
        }
    }
    effects[8] = Sprites()->Make(0, 82, kSpriteOnce, 1, 0, 0, true);
    effects[198] = Sprites()->Make(0, 85, kSpriteOnce, 1, 0, 0, true);
    effects[199] = Sprites()->Make(0, 86, kSpriteOnce, 1, 0, 0, true);
    effects[200] = Sprites()->Make(0, 87, kSpriteOnce, 6, 0, 0, true);
    effects[201] = Sprites()->Make(0, 88, kSpriteOnce, 6, 0, 0, true);
}
