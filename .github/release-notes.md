# OpenSpidey v0.0.3

This is a big step from v0.0.2. The game has a setup app now, runs natively on
Windows too, and every game function has been decompiled.

## Install

Download the Linux or Windows app below, extract the whole archive, open
**OpenSpidey**, choose the ISO of your Spider-Man (2000) PC disc or your
installed game folder, and press **Start game**. You need your own copy of the
PC game.

## What is new

- A setup app imports your disc image and remembers your video, sound and
  control settings.
- Movies, music, voices and sound effects play. In v0.0.2 they were missing.
- Saved games, training, level select and the comic and character viewers work.
- WASD, mouse look and gamepads work in the menus and in the game.
- You can use any window size or fullscreen, with antialiasing and sharper
  textures.
- Thugs, police, bosses, webs and combat follow the original much more closely.
- Many crashes are fixed, including ones on level exit, in water and at the end
  of training.

The [changelog](https://github.com/PatrikScully/OpenSpidey/blob/main/CHANGELOG.md)
has the full list.

## Please note

This is still a development preview. The levels load and run in automated tests,
but the whole story has not been played through yet. The Windows app has been
tested under Wine and in CI, and needs testing on real Windows computers.

If something goes wrong, please
[report it](https://github.com/PatrikScully/OpenSpidey/issues/new/choose) with
the level, what you did last and the game log.

## Files

- `openspidey-v0.0.3-linux-x86_64.tar.gz`: the Linux app, for 64 bit x86 with
  glibc 2.35 or newer.
- `openspidey-v0.0.3-windows-x86_64.zip`: the Windows app, for 64 bit Windows 10
  or newer.
- `openspidey-v0.0.3-windows-binkw32.zip`: a DLL for developers that runs inside
  the original game.
- `openspidey-v0.0.3-linux-runtime-source.tar.xz`: source of the libraries that
  come with the Linux app.
- `openspidey-v0.0.3-source.zip` and `.tar.gz`: the source of OpenSpidey.

OpenSpidey is built on
[krystalgamer/spidey-decomp](https://github.com/krystalgamer/spidey-decomp).
Thanks to krystalgamer and the contributors there.
