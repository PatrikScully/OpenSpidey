<p align="center"><img src="platform/web/site/logo.svg" width="560" alt="OpenSpidey logo"></p>

<h2 align="center">▶ <a href="https://openspidey.com">Play it now at openspidey.com</a></h2>
<p align="center">It runs in your browser. Nothing to install.</p>

[![play](https://img.shields.io/badge/play-openspidey.com-d71920)](https://openspidey.com)
[![build](https://github.com/PatrikScully/OpenSpidey/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/PatrikScully/OpenSpidey/actions/workflows/build.yml)
[![latest release](https://img.shields.io/github/v/release/PatrikScully/OpenSpidey?include_prereleases)](https://github.com/PatrikScully/OpenSpidey/releases)

OpenSpidey is a decompilation of the PC version of Spider-Man (Neversoft, 2000).
The C++ source is rebuilt from the original program and runs natively on Linux
and Windows with SDL3 and OpenGL. The downloaded app needs your own copy of the
PC game.

[Download](https://github.com/PatrikScully/OpenSpidey/releases)
· [Changelog](CHANGELOG.md)
· [Build it yourself](docs/BUILDING.md)
· [Host the browser version](docs/WEB_PORT.md)
· [Put it on a server](docs/DEPLOYING.md)
· [How the decompilation works](docs/DECOMPILING.md)
· [Report a problem](https://github.com/PatrikScully/OpenSpidey/issues/new/choose)

![The setup window, with pages for game files, video, sound and controls](docs/images/setup.png)

## Play

### In the browser

This is the fastest way to play. Open
**[openspidey.com](https://openspidey.com)** in a current Chrome, Edge or
Firefox on a computer and press **Play**. The site does not store your
progress. Download your save after you play, and upload it the next time.

You can also [run the browser version yourself](docs/WEB_PORT.md) with Docker
and your own game files.

### On your computer

1. Download the Linux or Windows app from the
   [release page](https://github.com/PatrikScully/OpenSpidey/releases) and
   extract the whole archive into one folder.
2. Open `OpenSpidey` on Linux or `OpenSpidey.exe` on Windows.
3. Choose the ISO image of your PC disc, or the folder where the game is
   installed.
4. Press **Start game**.

Setup copies the files it needs out of the ISO, so you do not have to mount
the disc or run the old installer. The next start goes straight to the game.
To change something later, open `OpenSpidey-Settings` on Linux or
`OpenSpidey Settings.exe` on Windows.

Only the original PC executable is supported for now. Setup tells you if yours
is a different version. For this game, BIN/CUE disc images have to be converted
to ISO first.

### Enter Electro (experimental)

OpenSpidey is learning to run the second game, Spider-Man 2: Enter Electro for
PlayStation. All levels are in, but it was mostly tested by scripts. Expect
bugs.

1. You need the first game too, because Enter Electro uses files from it. Setup
   can prepare both in one go.
2. Choose **Enter Electro** on the Game files page.
3. Choose the `.cue` or `.bin` file of your disc image. Only the European disc
   (SLES-03623) works for now. It has to be a raw BIN/CUE image, because an ISO
   file leaves out parts of the voices and movies.
4. Press **Start game**. The import needs about 650 MB of free space.

Setup remembers which game you chose and starts it the next time. Open the
settings app to switch.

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
| Jump | Space |
| Punch | Left mouse button |
| Shoot webs | Right mouse button |
| Select in menus | Enter |
| Pause, skip a movie or scene | Escape |
| Switch between window and fullscreen | Alt+Enter |
| Release or capture the mouse | F1 |
| Show or hide the FPS counter | F3 |
| Save a screenshot | F9 |
| Quit | F12 |

Gamepads work in the menus and in the game. The right stick moves the camera,
and A, B or Start skips a movie. If you prefer the keyboard layout from 2000,
turn off Modern controls in setup.

The browser version has touch controls for phones and tablets: a stick on the
left, buttons on the right, and a finger on the free right side turns the
camera. In menus, Jump selects and Kick goes back. Hold the phone sideways.

## What is different from the original

- Any window size, borderless fullscreen and fullscreen
- Widescreen levels, up to 21:9
- Antialiasing, texture filtering and VSync
- Smoother light, character and building shadows, contact shadows, light from fire and explosions, reflections, glow, distance haze and soft smoke, all optional
- Distant buildings stay visible
- 60 FPS in levels, optional. The game itself still runs at its original speed
- Mouse look and WASD, gamepad camera control
- The game pauses when its window loses focus
- Fixes for crashes that the original game has too

## Current state

This is a development preview. The menus, saving, training, movies, music and
the levels run, but nobody has played the whole story from start to finish on
this version yet, so expect bugs. The Windows app has been tested under Wine
and in CI. It needs more testing on real Windows computers.

In automated runs, 34 levels ran for 38 seconds each without a crash, and
again with a memory checker that found no errors. That shows that the levels
load and run. It does not show that every mission can be completed.

The source has 2,936 game functions and none of them are empty stubs. 2,439
are marked as equivalent to the original, and 906 are marked as compiling to
the same instructions with the original compiler. The other 497 are written
but still differ from the original in some way. Run `python tools/progress.py` for the current
numbers.

## Saves and logs

If you imported an ISO, your saves are in the `game/save` folder of the data
folder below. If you chose an installed game folder, they are in its own `save`
folder. Enter Electro has its own `games/sm2/save` folder in the data folder.
Updating OpenSpidey or importing a disc image again keeps your saves.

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
| `platform/` | The new part: window, graphics, sound, input, movies and the setup app |
| `tests/` | Tests for the setup app, the platform code and gameplay scenarios |
| `tools/` | Scripts that compare our functions with the original, and their data |
| `packaging/` | Builds the Linux and Windows downloads |
| `docs/` | Build guide, decompilation guide and compiler notes |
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
This is a fan project. It is not connected to the owners of Spider-Man or of
the original game, and the apps contain no game files. The licenses of the
bundled libraries are in [THIRD_PARTY.md](packaging/THIRD_PARTY.md).
