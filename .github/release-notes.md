# OpenSpidey v0.3.0

This version loads your last save by itself, has a button that puts the camera
behind Spider-Man, and fixes the building scene of "Catch Venom".

## Install

Download the Linux or Windows app below, extract the whole archive, open
**OpenSpidey**, choose **Spider-Man** and the ISO of your Spider-Man (2000) PC
disc or your installed game folder, and press **Play**. You need your own copy
of the PC game.

For Enter Electro you also need a BIN/CUE image of your own European
PlayStation disc. Choose **Enter Electro** when the app asks for the game.

For other languages and the PlayStation version you also need images of your own
PlayStation discs. Setup asks for them.

## What is new

- Continue works right after the start. The game loads your last save by itself,
  in both games. Before, you had to load it in the options first.
- Press T, the middle mouse button or the right stick of a gamepad to put the
  camera behind Spider-Man. In Enter Electro this happens when there is no enemy
  to lock on.
- The camera stays still where a level locks it, for example in Tunnel Crawl.
- The building scene of "Catch Venom" works. Spider-Man runs after Venom, the
  camera follows him, and the scene ends on the roof with Venom in front of you.
- "Catch Venom" has the yellow mist of the first level below the rooftops.
  Before, everything below the sky was black.
- On the rooftops of the first game, shadows fall in the same direction as the
  ones painted on the roofs.
- In Opera, shooting webs no longer leaves the browser version.

Thanks to everyone who reported a bug or shared an idea.

Your settings and saved games from v0.2.2 stay.

The [changelog](https://github.com/PatrikScully/OpenSpidey/blob/main/CHANGELOG.md)
has the full list.

## Please note

This is still a development preview. The levels load and run in automated tests,
but nobody has played either story from start to finish yet. The Windows app has been
tested under Wine and in CI, and needs testing on real Windows computers.

If something goes wrong, please
[report it](https://github.com/PatrikScully/OpenSpidey/issues/new/choose) with
the level, what you did last and the game log.

## Files

- `openspidey-v0.3.0-linux-x86_64.tar.gz`: the Linux app, for 64 bit x86 with
  glibc 2.35 or newer.
- `openspidey-v0.3.0-windows-x86_64.zip`: the Windows app, for 64 bit Windows 10
  or newer.
- `openspidey-v0.3.0-windows-binkw32.zip`: a DLL for developers that runs inside
  the original game.
- `openspidey-v0.3.0-linux-runtime-source.tar.xz`: source of the libraries that
  come with the Linux app.
- `openspidey-v0.3.0-source.zip` and `.tar.gz`: the source of OpenSpidey.

OpenSpidey is built on
[krystalgamer/spidey-decomp](https://github.com/krystalgamer/spidey-decomp).
Thanks to krystalgamer and the contributors there.
