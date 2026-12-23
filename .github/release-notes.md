# OpenSpidey v0.0.4

This version adds widescreen and better lighting, and fixes bugs found while
playing v0.0.3.

## Install

Download the Linux or Windows app below, extract the whole archive, open
**OpenSpidey**, choose the ISO of your Spider-Man (2000) PC disc or your
installed game folder, and press **Start game**. You need your own copy of the
PC game.

## What is new

- Levels fill wide displays, up to 21:9. Menus and movies keep their 4:3 shape.
- Levels have contact shadows and a light glow.
- You can turn off both on the Video page of setup.
- Web lines no longer show through buildings. The original game has this bug.
- Some enemies walked to a point at the wrong height and got stuck. This was a
  bug in v0.0.3.
- Fullscreen falls back to borderless when the display does not give the size
  you picked.
- Screenshots use the full size of the picture.

Your settings and saved games from v0.0.3 stay.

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

- `openspidey-v0.0.4-linux-x86_64.tar.gz`: the Linux app, for 64 bit x86 with
  glibc 2.35 or newer.
- `openspidey-v0.0.4-windows-x86_64.zip`: the Windows app, for 64 bit Windows 10
  or newer.
- `openspidey-v0.0.4-windows-binkw32.zip`: a DLL for developers that runs inside
  the original game.
- `openspidey-v0.0.4-linux-runtime-source.tar.xz`: source of the libraries that
  come with the Linux app.
- `openspidey-v0.0.4-source.zip` and `.tar.gz`: the source of OpenSpidey.

OpenSpidey is built on
[krystalgamer/spidey-decomp](https://github.com/krystalgamer/spidey-decomp).
Thanks to krystalgamer and the contributors there.
