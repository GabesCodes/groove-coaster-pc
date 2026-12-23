# Overview {#mainpage}

**The arcade game Groove Coaster 4MAX Diamond Galaxy, version 4.71, as C++ source code that you can read, build and play on a normal Windows PC.**

<p align="center">
  <img src="title.jpg" width="24%" alt="Title screen">
  <img src="select.jpg" width="24%" alt="Choosing a song">
  <img src="play.webp" width="24%" alt="Twelve seconds of Scarlet Lance on Extra, without sound">
  <img src="result.jpg" width="24%" alt="Result of a song">
</p>

Title, song select, "Scarlet Lance" on Extra and its result, drawn by this program and played by the game's own demo player. What they show belongs to Taito and the artists.

## What is this?

Groove Coaster is a rhythm game by Taito. You ride along a track through a 3D scene and hit the notes on it in time with the music, using two boosters that each have a stick and a button.

Players only ever had the finished program, never its source code. This project is a **decompilation**: the source was recovered from that program, function by function. It is not a remake or a lookalike. The rules, menus, camera and scoring are the original's, because it is the original's code.

There are no game files here. Songs, charts, pictures and sounds belong to Taito and the artists. To play, you bring your own, see @ref guide_setup.

## Why it exists

**The goal is to play Groove Coaster at home, one-to-one with the original arcade release:** the same timing, scoring, camera, menus and songs.

Groove Coaster machines are slowly disappearing from arcades, and the game no longer gets updates. The original program is no help at home. It expects the cabinet around it: boosters, card reader, coin box, dongle, and a server that has since been switched off. Until now, a PC could only run it with a loader that pretends to be all of that.

This project replaces the original program instead. The game's own code is rebuilt from source, and keyboard, controllers and a saved file take the place of the cabinet.

It is **not made for a real cabinet**. It does not talk to the cabinet's boosters, card reader or lamps, and nobody has tried it on one.

## How it was made

This project was created with **Claude Opus 5.6**, an AI model, with occasional reviews by **ChatGPT Astra 6.3**. What an AI says is not proof, so the decompiled functions are checked against the original program:

1. A function is written as C++, based on the original's machine code.
2. It is compiled with Visual C++ 2008, the compiler that Taito used.
3. A tool compares the result with the original, byte by byte. 2,617 of 2,637 functions give the same machine code.
4. The other 20 run beside the original in an emulator, with the same input, and must give the same results.

What stands in for the cabinet, such as window, input and card, is our own code. So is the player for the animated menus, which was compared with the original's.

The names that the programmers gave to functions and variables are lost. Nearly all names here are ours, and some turned out to be wrong. The descriptions say so where it matters.

## What works

A whole game, from the title to game over: name entry, customize, song select, the song, results and rewards. It runs offline and needs no original program and no emulator.

Left out on purpose are the test menu, online play, play between linked cabinets, and the copy protection. The picture has not been compared with a real cabinet yet.

## Where to go next

| Page | What you find there |
|---|---|
| @ref guide_setup | What you need on your PC, how to build it, which game data works, and how to play |
| @ref guide_gamefiles | How the folders of your own game files should look, and how to check them |
| @ref guide_controls | The keys, and how to set up your own controller |
| @ref guide_gameplay | How a game runs from screen to screen, and how a press becomes a score |
| @ref addresses | Every function with its address in the original and how well it is proven |
| [Classes](annotated.html) and [Files](files.html) | The code itself: what each class, function and variable does |
| [Port, tests and tools](port/index.html) | What replaces the cabinet on a PC, and how everything is checked |
| @ref guide_working | For everybody who wants to change something |

The search box finds names and original addresses, such as `005d0e00`.
