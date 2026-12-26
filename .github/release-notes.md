# OpenSpidey v0.2.2

This version fixes bugs, most of them in Enter Electro. The rooftops of the first
game look better too.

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

- The Lizard of Enter Electro follows you into the next room. Before, he could
  get stuck in an open door.
- The laser turrets of Enter Electro can kill you. Before, you stayed alive with
  no health left. In Mission: Spidey their lasers also destroy other turrets.
- Enemies of Enter Electro look right from far away. Before, their arms and legs
  came apart.
- Objects in Enter Electro that you pull with a web fall down like in the
  original.
- A training level without a challenge no longer crashes at the end.
- On the rooftops of the first game, the sky fades into the color below it.
  Before, there was a hard edge.

Your settings and saved games from v0.2.1 stay.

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

- `openspidey-v0.2.2-linux-x86_64.tar.gz`: the Linux app, for 64 bit x86 with
  glibc 2.35 or newer.
- `openspidey-v0.2.2-windows-x86_64.zip`: the Windows app, for 64 bit Windows 10
  or newer.
- `openspidey-v0.2.2-windows-binkw32.zip`: a DLL for developers that runs inside
  the original game.
- `openspidey-v0.2.2-linux-runtime-source.tar.xz`: source of the libraries that
  come with the Linux app.
- `openspidey-v0.2.2-source.zip` and `.tar.gz`: the source of OpenSpidey.

OpenSpidey is built on
[krystalgamer/spidey-decomp](https://github.com/krystalgamer/spidey-decomp).
Thanks to krystalgamer and the contributors there.
