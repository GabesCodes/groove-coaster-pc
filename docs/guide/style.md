# Documentation style {#guide_style}

For everybody who describes this code, people and AI models. The example to follow is `decomp/src/judge.h`.

## Before writing

1. Read the function **and its callers**. A name is a working name that one of us made up. It can be wrong: `Judge::Resolve()` has a parameter called `lowest` that takes the best grade.
2. The original wins. If the source does not settle a question, look at the binary (`pseudo.py`, `lift.py`, `emulator.py`).
3. Do not guess. Write what the code does. If you suspect a reason, mark it with `@unsure`.

## Where it goes

- What a **header** declares is described in the header. The comment goes above the declaration and above its `// EXTERN:` line.
- What only a **.cpp file** has is described there: its own functions, variables, types, fields and macros. The comment goes above the `// FUNCTION:`, `// GLOBAL:` or `// EXTERN:` line. Functions that a header declares get nothing here.
- Never put a comment between an address line and the code under it, because `match.py` reads the two together.
- An ordinary `//` comment that says the same as the new description is replaced by it. One that explains a step inside a function stays.
- Never change code while documenting. `match.py` must give the same result before and after.
- ASCII only. The compiler of 2008 reads these files.
- No line of a comment may begin with `struct` or `class` in the first column.
- Facts about how something was proven stay in `decomp/FINDINGS.md`. Link to it, do not copy it.

## How a function is described

```cpp
    /**
     * Grades a press by its distance from the note.
     *
     * Details, if the first sentence is not enough.
     * @param note  The note. Note::time, Note::early and Note::late are used.
     * @param now   When the booster was pressed, in ms.
     * @return #RESULT_GOOD to #RESULT_GREAT, or #RESULT_MISS outside the window.
     * @callers PressTap(), UpdateSlide()
     */
    int Grade(const Note* note, int now);
```

| Part | Rule |
|---|---|
| First sentence | What it does, in one line, with a verb. It appears in every list |
| `@param` | Every parameter: meaning, unit, special values. `@param[out]` and `@param[in,out]` for results |
| `@return` | Every result, with unit and with what is returned when there is nothing |
| `@effects` | What else it changes: globals, other objects, `rand()`, files, sound |
| `@callers` | Who calls it, from the original program. Every name is checked. "In many places" is fine if there are many |
| `@quirk` | Behavior of the arcade program that looks like a mistake or surprises. Collected on @ref quirk "one page" |
| `@unsure` | What is not proven, and what would settle it |

A constructor, destructor or a function without parameters may also be one line if that says everything. So may an override such as `Init()` or `Draw()` of a screen, but it must say what **this** screen does there.

**Steps of a screen's script** are functions whose only parameter is `CSeq_Base* script`. They get one line without `@param` and `@return`. The line says what the step does, and for a question or a wait what makes it go on: "Waits until the choices are saved." The script that uses it can be named, but not as `@callers`.

**Simple getters and setters get one line.** Write what the value means, not "returns x". Name the caller in the same line if there are only one or two:

```cpp
    /** Shields left of the items SAFE and SUPER SAFE. Read by CTuneGameManager::DrawHud(). */
    unsigned Shields();
```

## Fields, types and enums

- A field gets its offset first, then meaning, unit and special values: `///< +0F4 When that began, in ms. -1 for never.`
- A type says what one object stands for, who makes it, who uses it, and its size in the original.
- An enum value says what it means, not only its name in other words.
- Mark a field that nothing reads.
- Keep the offset exactly as the source had it. Where the source has none, add none.
- A field called `unknown...` says what is known: where it comes from, who touches it, or "Unknown. Nothing in the decompiled source uses it." Search before you write that.
- A table or variable says what one entry is, its unit, and who uses it. For a script table: which screen it runs and in short what it does.

## Words

- Short, plain sentences. Someone who does not know the game must be able to follow.
- Always give units: ms, frames (1/60 second), degrees, pixels, percent.
- Always say what special numbers mean: -1, 0, NULL, 9999.
- Write constants as they are and explain them: "200 ms (`BeatEnableTime`)".
- Names on the screen in capitals, as in the game: GREAT, SAFE, AD-LIB.
- `#NAME` links an enum value or a field of the same class, `Name()` a function, `Class::Name` everything else.

## Code that is not decompiled

`port`, the tests and the tools follow the same rules, with these differences:

- No address, no offset, no `@callers`, `@quirk` only for the original's behavior that the code copies on purpose.
- Say how it relates to the original where the code or its old comments tell: rewritten from the original, a stand-in for hardware, or an idea of our own.
- A function in `port` that takes the place of one the game declares is described in the game's header. Only what is special to our version belongs into the `.cpp`, as an ordinary comment.
- **Tests:** one line for each function, type, field and variable. Parameters need nothing. For a test case: what it proves.
- **Python:** a docstring for every function and type, also for functions inside functions. One line, more only if needed.

## The pages in Japanese

The guides for readers also exist in Japanese: `README.ja.md` and the `.ja.md` files in `docs/guide`. The description of the code does not. Who changes one of these guides in English changes the Japanese one too. `docs.py` reports a chapter, number, name in code or link that is missing there, but it cannot see that a sentence says something else.

## Check it

```powershell
build\venv\Scripts\python decomp\tools\docs.py
```

builds both parts of the site and fails for anything without a description, a wrong parameter name, a broken link, or a caller that does not call. While writing, use the quick form, which also makes sure that the code is still the same:

```powershell
build\venv\Scripts\python decomp\tools\docs.py --who score.h      # address, status and callers of each function
build\venv\Scripts\python decomp\tools\docs.py --check score.h    # half a second
```
