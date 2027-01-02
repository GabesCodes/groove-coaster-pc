# Game files {#guide_gamefiles}

[TOC]

What the folders with your own game files should look like, and how to check that you have the versions this project was tested with.

**This project has no game files and cannot help you get them.** Please do not ask for them or post links to them. The names, sizes and checksums here only describe files that you already have.

## The folders

| Folder | Needed | Size | What it is |
|---|---|---|---|
| Version 4.71 | Yes | about 70 GB, 32,000 files | The complete game data. 873 songs |
| Update to 4.74 | No | about 2.3 GB, 1,900 files | Only what changed after 4.71. Adds the files of 25 songs |
| Switch songs | No | about 7 GB, 9,800 files | You bring it yourself. Adds 199 songs, 162 avatars and 69 navigators |

Sizes and numbers are those of the one copy that was tested. Keep the folders apart. Do not copy the update or the Switch songs into 4.71.

## Version 4.71

Choose the folder that **contains** `data`, here `game471`. Its name does not matter.

```text
game471
+-- data
    +-- system.cfg          settings              checked
    +-- boot
    |   +-- stage_param.dat list of all songs     checked
    +-- stage               charts and song data
    |   +-- 2d              pictures of the songs
    |   +-- sound           music and hit sounds
    +-- model               3D models
    +-- 2d_boost            avatars and other pictures
    +-- skin                skins
    +-- sound               voices and sounds of the menus
    +-- effect, font, movie, task_cfg, ...
```

- `Play.exe` does not accept the folder when `system.cfg`, `boot\stage_param.dat`, `stage`, `stage\sound`, `sound`, `skin`, `model` or `2d_boost` is missing.
- Keep everything else in `data` too. The game reads more than `Play.exe` checks.
- There is a second `stage_param.dat` directly in `data`. It is another file. The one that counts is in `boot`.
- `game471.exe` is not needed to play, only to @ref guide_working "work on the code".

## Update to 4.74

Choose the folder that contains `stage` directly. This one has no `data` folder.

```text
update-474
+-- system.cfg
+-- boot
+-- stage
|   +-- 2d
|   +-- sound
+-- model
+-- 2d_boost
+-- sound
```

It has its own `system.cfg` and `stage_param.dat`. They are not used, because the game runs under the rules of 4.71.

## Switch songs {#switch-songs}

The Switch game "Groove Coaster Wai Wai Party!!!!" has songs, avatars and navigators that the arcade never had. If you have them in the formats of this game, you can play them here. This is optional like the update, and separate from it: with 4.71 alone it works as well.

**You bring the folder yourself.** This project has none, has no tool that makes one, and cannot help you get one. It would hold the music and pictures of their owners, so it is for your own use only.

In `Play.exe`, click **Switch Songs** on **Overview** and choose the folder that has `pack.ini` in it. It looks like this:

```text
switch-songs
+-- pack.ini                format of the folder
+-- faces.txt               where the faces of navigators are
+-- boot                    lists with the new songs, avatars and navigators only
+-- stage, model, 2d_boost, sound
+-- HD                      covers in full size, sharper than the arcade's
```

- **Your game stays as it is.** Files that the game has are never replaced, and nothing is written into its folders.
- **Your card stays the game's.** Scores of the new songs, and a new avatar or navigator that you chose, are in `test-profile\switch.sav` beside the card. If you take the folder away, the game goes on with your card as before. When it is back, so are they.
- The new songs have the charts of the Switch game for two hands, on all four levels. The Switch has no separate sound for your hits, so the music does not change when you miss.
- In Link Play everybody needs the folder to play one of its songs together. Friends without it see you with the first avatar.

## Check your version

In PowerShell, inside the folder that you choose for 4.71:

```powershell
Get-FileHash data\system.cfg, data\boot\stage_param.dat | Format-List Path, Hash
```

| File | Bytes | SHA-256 |
|---|---|---|
| `data\system.cfg` | 5,697 | `a1b32bbab4bbe5da730b29bcae56cff39420cb1d0080b283cbe9a3ab00ced330` |
| `data\boot\stage_param.dat` | 201,540 | `13eb4141f94a0bdd42a6f4e4ed8f3675392a7730727e011da4118605041ee565` |

And inside the folder of the update:

| File | Bytes | SHA-256 |
|---|---|---|
| `system.cfg` | 5,424 | `161aeea7379d9ec2c40fdf83a1a29b6df2e82f617c5ca044d28d23169b382c46` |
| `boot\stage_param.dat` | 196,708 | `eee0a1b58e63614b7928f56a6eb853748cc9d8454deb3b01de856660b4edf9bb` |

`Play.exe` compares the two files of 4.71 by itself and warns when they differ. You can still play then, but nobody has tested it.

With the update folder set, the game also compares the files of each song when it loads them, and writes into `test-profile\arcade.log` when one is not the expected version. Without the update it does not.

## Two files that can be damaged

One known copy of 4.71 has a single wrong bit in each of these two files. They are in `data\stage\sound`. The good versions are:

| File | SHA-1 |
|---|---|
| `bgm_b-639_aruiwa_x_SHOT.wav` | `0bda212fecdb2ba642e7185089b75f2d8c1274e6` |
| `bgm_b-708_msmagic_BGM.wav` | `9d2adc314c062775b2b0cdbd5e7a639d465daf02` |

`Get-FileHash -Algorithm SHA1 <file>` shows yours. Only these two songs are affected.

## When something is wrong

| What you see | Likely reason |
|---|---|
| `Play.exe` lists missing folders | You chose `data` itself, or a folder too far up. Choose the one that contains `data` |
| `Play.exe` warns that files differ | Another version, or the update was copied into 4.71 |
| "Select the 4.74 update folder containing both stage and model." | Choose the folder that contains `stage` and `model` directly |
| 25 songs are not offered | The update is not set. This is normal without it |
| "A file of this song is missing or damaged" | That file is damaged, missing, or from another version. `test-profile\arcade.log` says which one |
| The Switch songs are not offered | The folder is not set, or something in it is damaged. `test-profile\arcade.log` says what, in the line "is left out" |
| `system.cfg` is unreadable in a text editor | The files are encrypted or damaged. This project does not decrypt anything |

To choose a folder again, click it on **Overview** in `Play.exe`.
