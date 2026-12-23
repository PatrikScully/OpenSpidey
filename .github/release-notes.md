# OpenSpidey v0.0.5

This version runs levels at 60 pictures per second, adds shadows, lights and
reflections, and fixes bugs found while playing v0.0.4.

## Install

Download the Linux or Windows app below, extract the whole archive, open
**OpenSpidey**, choose the ISO of your Spider-Man (2000) PC disc or your
installed game folder, and press **Start game**. You need your own copy of the
PC game.

## What is new

- Levels run at 60 pictures per second. The speed and the rules of the game stay
  the same.
- Characters throw a shadow with their real shape, and buildings throw shadows
  outdoors.
- Fire, explosions and energy light up the area near them. Polished floors,
  water and lab metal reflect the room.
- The light on walls and characters is smoother, far buildings fade into the
  sky, and smoke has soft edges.
- On a wide display the health panel, the compass and the boss bar are in the
  corners of the screen.
- Each of these has its own switch on the Video page of setup.
- Levels need less than half of the processor time for each picture.
- F3 shows and hides an FPS counter.
- After Venom breaks out of the building in "Catch Venom", Spider-Man no longer
  jumps into the wall. The original game has this bug.
- The picture no longer shakes when the camera moves slowly.
- The web of the little Spider-Man in the Kid Mode menus is joined to his hand.
  The original game has a gap there.
- The Windows DLL no longer asks for the game disc.

Your settings and saved games from v0.0.4 stay. If the game runs slowly, turn
off 60 pictures per second or some of the effects in setup.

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

- `openspidey-v0.0.5-linux-x86_64.tar.gz`: the Linux app, for 64 bit x86 with
  glibc 2.35 or newer.
- `openspidey-v0.0.5-windows-x86_64.zip`: the Windows app, for 64 bit Windows 10
  or newer.
- `openspidey-v0.0.5-windows-binkw32.zip`: a DLL for developers that runs inside
  the original game.
- `openspidey-v0.0.5-linux-runtime-source.tar.xz`: source of the libraries that
  come with the Linux app.
- `openspidey-v0.0.5-source.zip` and `.tar.gz`: the source of OpenSpidey.

OpenSpidey is built on
[krystalgamer/spidey-decomp](https://github.com/krystalgamer/spidey-decomp).
Thanks to krystalgamer and the contributors there.
