<p align="center"><img src="platform/web/site/logo.svg" width="560" alt="OpenSpidey logo"></p>

<h2 align="center">▶ <a href="https://openspidey.com">Play it now at openspidey.com</a></h2>
<p align="center">It runs in your browser. Nothing to install.</p>

[![play](https://img.shields.io/badge/play-openspidey.com-d71920)](https://openspidey.com)
[![build](https://github.com/PatrikScully/OpenSpidey/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/PatrikScully/OpenSpidey/actions/workflows/build.yml)
[![latest release](https://img.shields.io/github/v/release/PatrikScully/OpenSpidey?include_prereleases)](https://github.com/PatrikScully/OpenSpidey/releases)

OpenSpidey runs two games on Linux, on Windows and in the browser:

| Game | State | What you need for the app |
| --- | --- | --- |
| **Spider-Man** (Neversoft, 2000) | The menus and all levels run | Your own copy of the PC game |
| **Spider-Man 2: Enter Electro** (Vicarious Visions, 2001) | Experimental. All levels are in, mostly tested by scripts | An image of your own European PlayStation disc, and the PC files of the first game |

It is a decompilation. The C++ source of the first game is rebuilt from the
original PC program and runs natively with SDL3 and OpenGL. Enter Electro never
came out for PC. It runs on the same engine, and its own parts are rebuilt from
the PlayStation program. The repository and the downloads contain no game files.

[Download](https://github.com/PatrikScully/OpenSpidey/releases)
· [Changelog](CHANGELOG.md)
· [Cheats](docs/CHEATS.md)
· [Build it yourself](docs/BUILDING.md)
· [Host the browser version](docs/WEB_PORT.md)
· [Put it on a server](docs/DEPLOYING.md)
· [How the decompilation works](docs/DECOMPILING.md)
· [Report a problem](https://github.com/PatrikScully/OpenSpidey/issues/new/choose)

![The setup app, with a menu for the game files, language, graphics, sound and controls](docs/images/setup.png)

## Play

### In the browser

This is the fastest way to play. Open
**[openspidey.com](https://openspidey.com)** in a current Chrome, Edge or
Firefox on a computer and press **Play**. The site does not store your
progress. Download your save after you play, and upload it the next time.

If the server has both games, the page first asks which one you want to play.
Each game has its own save and settings, and only the game you choose is
downloaded.

You can also [run the browser version yourself](docs/WEB_PORT.md) with Docker
and your own game files. Enter Electro is optional there.

### On your computer

1. Download the Linux or Windows app from the
   [release page](https://github.com/PatrikScully/OpenSpidey/releases) and
   extract the whole archive into one folder.
2. Open `OpenSpidey` on Linux or `OpenSpidey.exe` on Windows.
3. Choose **Spider-Man**. Then choose the ISO image of your PC disc, or the
   folder where the game is installed. For the second game, see below.
4. Press **Play**.

Setup copies the files it needs out of the ISO, so you do not have to mount
the disc or run the old installer. The app always opens with its menu and
remembers all your choices, so next time you only press **Play**. It has the
same menu as the browser version, and works with the mouse or the keyboard
(arrows, Tab, Enter and Escape).

Only the original PC executable is supported for now. Setup tells you if yours
is a different version. For this game, BIN/CUE disc images have to be converted
to ISO first.

### The PlayStation version of Spider-Man

The first game can show the characters, costumes and cutscenes of the
PlayStation game. The levels, menus and sounds stay the PC ones.

1. Choose **Spider-Man** and your PC files as above.
2. Open **Game files** and set **Version** to **PlayStation**.
3. Choose the `.cue` or `.bin` file of your disc image. Only the European disc
   (SLES-02886) works, as a raw BIN/CUE image.

You can switch back at any time, both versions use the same saves.
[PLAYSTATION_VERSION.md](docs/PLAYSTATION_VERSION.md) has the details.

### French, German, Italian and Spanish

The PC version is only in English. The first game can take four more languages
from the PlayStation discs that were sold in those countries.

1. Choose **Spider-Man** and your PC files as above.
2. Open **Language** and press **Choose disc** next to your language. Choose
   the `.cue` or `.bin` file of your disc image (SLES-02887 to SLES-02890).
3. Setup then uses this language. You can pick another one in the same list, or
   in the game, under Options. Enter Electro has its own list, for its French
   and German discs.

French and German have dubbed voices and movies too.
[LANGUAGES.md](docs/LANGUAGES.md) has the details.

### Enter Electro (experimental)

All levels are in, but the game was mostly tested by scripts. Expect bugs.

1. You need the first game too, because Enter Electro uses files from it. Setup
   can prepare both in one go.
2. Choose **Enter Electro**. In the menu, press **Change game** first.
3. Choose the `.cue` or `.bin` file of your disc image. Only the European disc
   (SLES-03623) works for now. It has to be a raw BIN/CUE image, because an ISO
   file leaves out parts of the voices and movies.
4. Press **Play**. The import needs about 650 MB of free space.

**Thor ending**, under Game files, adds the scene with Thor after the last fight.
It is not on the disc. The download button gets the original file from the
Internet Archive. See [docs/ENTER_ELECTRO.md](docs/ENTER_ELECTRO.md).

The app remembers which game you chose. Press **Change game** in the menu to
switch.

### What the app needs

| System | Download |
| --- | --- |
| Linux, 64 bit x86, glibc 2.35 or newer (Ubuntu 22.04 or newer) | `openspidey-<version>-linux-x86_64.tar.gz` |
| Windows 10 or newer, 64 bit | `openspidey-<version>-windows-x86_64.zip` |

Everything else is in the archive. On Linux the game uses your 32 bit graphics
drivers if you have them. Without them it falls back to software rendering,
which is slower. There is no macOS version.

The release page also has `windows-binkw32.zip`. That is a DLL for developers
who want to run the decompiled code inside the original game.

## Controls

| Action | Keyboard and mouse |
| --- | --- |
| Move | WASD or arrow keys |
| Look around | Mouse |
| Put the camera behind Spider-Man | T or middle mouse button |
| Jump | Space |
| Punch | Left mouse button |
| Shoot webs | Right mouse button |
| Lock on an enemy (Enter Electro only) | T or middle mouse button |
| Select in menus | Enter |
| Pause, skip a movie or scene | Escape |
| Switch between window and fullscreen | Alt+Enter |
| Release or capture the mouse | F1 |
| Show or hide the FPS counter | F3 |
| Save a screenshot | F9 |
| Quit | F12 |

Gamepads work in the menus and in the game. The right stick moves the camera,
and a press on it puts the camera behind Spider-Man. A, B or Start skips a
movie. In Enter Electro, press a stick to lock on an enemy. The camera goes
behind Spider-Man there when no enemy is near. If you prefer the keyboard layout
from 2000, turn off Modern controls in setup.

The hints in the game name the buttons of the gamepad (Xbox, PlayStation or
Nintendo) when you used it last, and the keys when you used the keyboard.

The browser version has touch controls for phones and tablets: a stick on the
left, buttons on the right, and a finger on the free right side turns the
camera. In menus, Jump selects and Kick goes back. Hold the phone sideways.

## Cheats

Both games have the cheat codes of the originals. Open **Special**, then
**Cheats** in the main menu and type a code on the keyboard.
[CHEATS.md](docs/CHEATS.md) lists them all.

## What is different from the original

- Any window size, borderless fullscreen and fullscreen
- Widescreen levels, up to 21:9
- Antialiasing, texture filtering and VSync
- Smoother light, character and building shadows, contact shadows, light from fire and explosions, reflections, glow, distance haze and soft smoke, all optional
- Distant buildings stay visible
- 60 FPS in levels, optional. The game itself still runs at its original speed
- Mouse look and WASD, gamepad camera control, a button that puts the camera behind Spider-Man
- The game pauses when its window loses focus
- Fixes for crashes that the original game has too

## Current state

This is a development preview. The menus, saving, training, movies, music and
the levels run, but nobody has played the whole story from start to finish on
this version yet, so expect bugs. The Windows app has been tested under Wine
and in CI. It needs more testing on real Windows computers.

In automated runs, 34 levels of the first game ran for 38 seconds each without
a crash, and again with a memory checker that found no errors. That shows that
the levels load and run. It does not show that every mission can be completed.

Enter Electro is newer and less proven. Scripts finished each story level once,
but they warp and hit enemies directly, so this does not show that a person can
play the whole story. Nobody has done that yet. In the browser, all 24 story
levels started and ran for a few seconds each.
[ENTER_ELECTRO.md](docs/ENTER_ELECTRO.md) lists the small differences.

The source of the first game has 2,936 game functions and none of them are empty
stubs. 2,439 are marked as equivalent to the original, and 906 are marked as
compiling to the same instructions with the original compiler. The other 497 are
written but still differ from the original in some way. Run
`python tools/progress.py` for the current numbers. It also counts 10 functions
of Enter Electro that are in `src/`.

## Saves and logs

If you imported an ISO, your saves are in the `game/save` folder of the data
folder below. If you chose an installed game folder, they are in its own `save`
folder. Enter Electro has its own `games/sm2/save` folder in the data folder.
Updating OpenSpidey or importing a disc image again keeps your saves. The browser
version stores nothing, you download your save there.

| System | Settings | Imported games and logs |
| --- | --- | --- |
| Linux | `~/.config/openspidey/settings.json` | `~/.local/share/openspidey/` |
| Windows | `%APPDATA%\OpenSpidey\settings.json` | `%LOCALAPPDATA%\OpenSpidey\` |

If the game crashes, a message shows where the log is. Please add it to your
[bug report](https://github.com/PatrikScully/OpenSpidey/issues/new/choose).

## Find your way in the source

| Folder | What is in it |
| --- | --- |
| `src/` | The decompiled game, one file per original source file |
| `platform/` | The new part: window, graphics, sound, input, movies and the setup app. `sm2_*` is Enter Electro, `ps1_files` the PlayStation version of the first game, `web/` the browser version |
| `tests/` | Tests for the setup app, the platform code and gameplay scenarios |
| `tools/` | Scripts that compare our functions with the original, and their data |
| `packaging/` | Builds the Linux and Windows downloads |
| `docs/` | Cheats, build guide, decompilation guide and compiler notes |
| `directx/`, `lib/` | DirectX headers and zlib for the original compiler |
| `thps2-stuff/` | Symbols from Tony Hawk's Pro Skater 2, which uses the same engine |

Want to help? Start with the [contribution guide](CONTRIBUTING.md). Playing a
level and reporting what looks wrong helps as much as code does.

## Credits

OpenSpidey is built on
[krystalgamer/spidey-decomp](https://github.com/krystalgamer/spidey-decomp).
krystalgamer and its contributors did the original reverse engineering and
made the tools. This project continues that work and adds the native app. AI
coding agents help with the code and the tests.

Spider-Man (2000) was made by Neversoft and ported to PC by LTI Gray Matter.
Spider-Man 2: Enter Electro (2001) was made by Vicarious Visions. This is a fan
project. It is not connected to the owners of Spider-Man or of the original
games, and the apps contain no game files. The licenses of the bundled libraries
are in [THIRD_PARTY.md](packaging/THIRD_PARTY.md).
