# OpenSpidey v0.0.6

This version runs in the browser and fixes the look of the buildings on the
rooftop levels.

## Install

Download the Linux or Windows app below, extract the whole archive, open
**OpenSpidey**, choose the ISO of your Spider-Man (2000) PC disc or your
installed game folder, and press **Start game**. You need your own copy of the
PC game.

## What is new

- You can play in the browser at [openspidey.com](https://openspidey.com). You
  can download your save and settings as one file and load them again later.
- On the rooftop levels the foot of the buildings fades into the sky color again,
  like in the original game. In v0.0.5 the ends of the buildings showed.
- Near buildings on the rooftop levels keep their full color.

Your settings and saved games from v0.0.5 stay.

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

- `openspidey-v0.0.6-linux-x86_64.tar.gz`: the Linux app, for 64 bit x86 with
  glibc 2.35 or newer.
- `openspidey-v0.0.6-windows-x86_64.zip`: the Windows app, for 64 bit Windows 10
  or newer.
- `openspidey-v0.0.6-windows-binkw32.zip`: a DLL for developers that runs inside
  the original game.
- `openspidey-v0.0.6-linux-runtime-source.tar.xz`: source of the libraries that
  come with the Linux app.
- `openspidey-v0.0.6-source.zip` and `.tar.gz`: the source of OpenSpidey.

OpenSpidey is built on
[krystalgamer/spidey-decomp](https://github.com/krystalgamer/spidey-decomp).
Thanks to krystalgamer and the contributors there.
