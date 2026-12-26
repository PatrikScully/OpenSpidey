# OpenSpidey v0.2.1

This version adds a loading screen between levels, and the "What If" mode of
Enter Electro is more complete.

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

- Both games have a loading screen between levels. The last picture turns blue
  and fades out, while a small spider builds its web. Before, the picture stood
  still and then went black.
- Enter Electro has the Paddle Duel game of the "What If" mode, on the computer
  in Spidey in the Machine. Win it to turn the laser grid off.
- The funny objects of the "What If" mode in Enter Electro (gifts, light bulbs,
  hot dogs and bowling pins) show up in that mode. Before, they were in kid mode.

Your settings and saved games from v0.2.0 stay.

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

- `openspidey-v0.2.1-linux-x86_64.tar.gz`: the Linux app, for 64 bit x86 with
  glibc 2.35 or newer.
- `openspidey-v0.2.1-windows-x86_64.zip`: the Windows app, for 64 bit Windows 10
  or newer.
- `openspidey-v0.2.1-windows-binkw32.zip`: a DLL for developers that runs inside
  the original game.
- `openspidey-v0.2.1-linux-runtime-source.tar.xz`: source of the libraries that
  come with the Linux app.
- `openspidey-v0.2.1-source.zip` and `.tar.gz`: the source of OpenSpidey.

OpenSpidey is built on
[krystalgamer/spidey-decomp](https://github.com/krystalgamer/spidey-decomp).
Thanks to krystalgamer and the contributors there.
