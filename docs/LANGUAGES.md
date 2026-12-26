# Other languages

The PC version of Spider-Man (2000) is only in English. The PlayStation version was sold in five
languages, each one on its own disc. OpenSpidey can take French, German, Italian
and Spanish from those discs. English stays the default and does not change.

No text, picture or voice from a disc is part of this repository or a release.
Every player needs an image of their own disc.

| Language | Disc | Texts and pictures | Voices and movies |
| --- | --- | --- | --- |
| French | SLES-02887 | French | French |
| German | SLES-02888 | German | German |
| Italian | SLES-02889 | Italian | English, as on the disc |
| Spanish | SLES-02890 | Spanish | English, as on the disc |

Enter Electro has its own discs:

| Language | Disc | Texts and pictures | Voices and movies |
| --- | --- | --- | --- |
| French | SLES-03624, La Revanche d'Electro | French | French |
| German | SLES-03625 | German | German |

There is no known Italian or Spanish disc of it. The English disc (SLES-03623) is still
needed, the levels come from there.

## Choose a language

- In setup, open **Language** and press **Choose disc** next to the language.
  Choose the `.cue` or `.bin` file. Setup then uses this language, and you can
  pick another one in the list. A dubbed disc needs about 670 MB, the other two
  about 60 MB. Each game has its own list and its own choice.
- In the game, open **Options**, then **Language**. The change is there at once,
  and the next start uses it too.
- In the browser, the page asks before a new game. It is also the setting
  Language under Graphics, and the downloaded save keeps it. The page only offers
  the languages that the server has, see [WEB_PORT.md](WEB_PORT.md).

  The page itself uses the same language. It changes with the setting, and also when
  you upload a save in another language. When a game has no disc
  of that language, the setting says "page only" and the game is in English.

Saved games are the same in every language.

## Files

Setup installs each disc into `languages/<code>` in the user data folder. The
code is `fr`, `de`, `it` or `es`. The discs of Enter Electro go to
`languages/sm2/<code>`, and its choice to `languages/sm2/selected.txt`.

| Path | Content |
| --- | --- |
| `SLES_028.87` and so on | program of the disc, it has most of the texts |
| `CD.HED`, `CD.WAD` | archive with the other texts, the biographies and the pictures |
| `COMPILED.XA` | voices, only French and German |
| `CINEMAS/*.STR` | movies, only French and German |
| `HEADLINE/*.STR` | newspapers, only Enter Electro |

`languages/selected.txt` has the code of the chosen language. Setup and the game
both write it.

| Variable | Meaning |
| --- | --- |
| `SPIDEY_LANGUAGE_DIR` | the `languages` folder, setup sets it. Without it, `languages` in the game folder |
| `SPIDEY_LANGUAGE` | code of the language for this start, for tests |
| `SPIDEY_TRACE_LANGUAGE=1` | prints every text without a translation |

## How it works

- The code still uses the English texts, because the menus compare them. A text is
  translated when the game measures or draws it (`Lang_Text` in `FontTools.cpp`).
- `platform/language_table.inc` pairs each English text with the places of its
  translation on the discs. It has only positions, no translated text.
  `tools/language_table.py` makes it from the installed discs and the PC files.
- `platform/language_table_sm2.inc` is the same for Enter Electro.
  `tools/language_table_sm2.py` makes it. The hints in its levels are on every
  disc in English, German and French, so they need no table.
- Texts that only the PC version has, such as the display options, are our own
  translations. They are in `platform/language.cpp`.
- The fonts of the PC version already have the letters with accents.
- The texts of the browser page are our own too. They are in
  `platform/web/site/texts.js`, and `node tests/web/texts.mjs` checks that none is
  missing.
- Lines that are too long for the screen are drawn smaller.
- A dubbed movie is the PC picture with the sound of the disc. With the
  PlayStation version it is the whole movie of that disc.

## Known limits

- The title picture says "Start", and the comic and storyboard pages show
  PlayStation buttons, because they are pictures of the disc. Enter, Escape and
  the arrow keys work there as always.
- The movie before Hangar 18 is a shorter cut on the French and German discs of
  Enter Electro. The Thor scene is only in English.
- Many French texts have no accents. They are like this on the disc.
- In the browser the language can only be changed on the page, not in the game.
