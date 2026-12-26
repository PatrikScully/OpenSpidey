# OpenSpidey v0.2.0

This version adds more languages, a PlayStation version of the first game and a
new setup app. It also fixes the speed of the Mysterio fight.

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

- The Mysterio fight has its original speed. His lasers and turns were 1.5 times
  too fast, and the items disappeared too early. Rhino also turns at his original
  speed, and items in the Doc Ock fight stay longer.
- The first game can be played in French, German, Italian and Spanish. French and
  German also have dubbed voices and movies.
- Enter Electro can be played in French and German.
- The first game has a PlayStation version, with the characters, costumes and
  cutscenes of the PlayStation game.
- Enter Electro has a setting for the lost scene with Thor.
- The setup app has a new look, like the browser version. It always opens first
  and remembers everything you choose.

Your settings and saved games from v0.1.0 stay.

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

- `openspidey-v0.2.0-linux-x86_64.tar.gz`: the Linux app, for 64 bit x86 with
  glibc 2.35 or newer.
- `openspidey-v0.2.0-windows-x86_64.zip`: the Windows app, for 64 bit Windows 10
  or newer.
- `openspidey-v0.2.0-windows-binkw32.zip`: a DLL for developers that runs inside
  the original game.
- `openspidey-v0.2.0-linux-runtime-source.tar.xz`: source of the libraries that
  come with the Linux app.
- `openspidey-v0.2.0-source.zip` and `.tar.gz`: the source of OpenSpidey.

OpenSpidey is built on
[krystalgamer/spidey-decomp](https://github.com/krystalgamer/spidey-decomp).
Thanks to krystalgamer and the contributors there.
