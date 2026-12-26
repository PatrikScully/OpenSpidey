# OpenSpidey v0.1.0

This version adds the second game, Spider-Man 2: Enter Electro, as an
experiment. The browser version runs better, most of all on phones.

## Install

Download the Linux or Windows app below, extract the whole archive, open
**OpenSpidey**, choose **Spider-Man** and the ISO of your Spider-Man (2000) PC
disc or your installed game folder, and press **Play**. You need your own copy
of the PC game.

For Enter Electro you also need a BIN/CUE image of your own European
PlayStation disc. Choose **Enter Electro** when the app asks for the game.

## What is new

- Spider-Man 2: Enter Electro runs on the same engine. This is experimental. All
  levels are in, mostly tested by scripts.
- You can play both games in the browser at
  [openspidey.com](https://openspidey.com). Each game has its own save and
  settings. Old save files still work.
- The browser version no longer takes more and more memory while you play, and
  it draws faster.
- Phones and tablets have touch controls in the browser.
- The picture on some moving textures no longer has stripes, fire no longer
  blinks, and the spider-sense arrows show on every side.

Your settings and saved games from v0.0.6 stay.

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

- `openspidey-v0.1.0-linux-x86_64.tar.gz`: the Linux app, for 64 bit x86 with
  glibc 2.35 or newer.
- `openspidey-v0.1.0-windows-x86_64.zip`: the Windows app, for 64 bit Windows 10
  or newer.
- `openspidey-v0.1.0-windows-binkw32.zip`: a DLL for developers that runs inside
  the original game.
- `openspidey-v0.1.0-linux-runtime-source.tar.xz`: source of the libraries that
  come with the Linux app.
- `openspidey-v0.1.0-source.zip` and `.tar.gz`: the source of OpenSpidey.

OpenSpidey is built on
[krystalgamer/spidey-decomp](https://github.com/krystalgamer/spidey-decomp).
Thanks to krystalgamer and the contributors there.
