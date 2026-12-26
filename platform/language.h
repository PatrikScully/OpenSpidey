#pragma once

#include "../src/my_types.h"

// Translations of both games. Every language was sold on its own PlayStation
// disc. The setup app copies the files of a disc to <SPIDEY_LANGUAGE_DIR>/<code>/,
// or sm2/<code>/ for Enter Electro, and texts, pictures and voices are read
// from there. Everything here gives the English original back when English is
// selected. See docs/LANGUAGES.md.
//
// SPIDEY_LANGUAGE_DIR=folder   default "languages" in the game folder
// SPIDEY_LANGUAGE=de           start with this language, for tests
// SPIDEY_TRACE_LANGUAGE=1      print texts without a translation

// English is number 0, then the installed discs.
i32 Lang_Count(void);
const char* Lang_Name(i32 number);
i32 Lang_Current(void);
// Also saves the choice for the next start.
void Lang_Select(i32 number);

// The text to draw instead of an English one. Good until the next few calls.
const char* Lang_Text(const char* text);
// A message of a level script, with the player's keys in place of the
// PlayStation buttons. 0 = not translated. Can be empty, when the
// translation needs one line less.
const char* Lang_Message(const char* text);

// Command 248 of the Enter Electro scripts has the text in English, German and
// French, also on the English disc. Good until the next call.
const char* Lang_ScriptText(const char* const texts[3]);

// Glyph number of a character in a font with this many glyphs, or -1 when
// the font code of the game gets it right.
i32 Lang_Glyph(i32 glyphs, u8 c);
const i32 LANG_GLYPH_BLANK = 0xFF;
// Font scale that keeps a text of this width on the screen.
i32 Lang_FitScale(i32 width, i32 scale);
// The widest text from now on, 0 is the whole screen.
void Lang_SetMaxWidth(i32 width);

// Ending of the picture names of the language ("pf"), or 0 for English.
const char* Lang_Suffix(void);
// Path of an Enter Electro movie in the chosen language.
const char* Lang_MovieFile(const char* name);
// Puts the translated version of a full screen picture into its texture.
void Lang_Picture(const char* bmpName, i32 texture);
// A file of the disc that replaces the one of the PC version, or 0. The
// caller frees it with delete[].
u8* Lang_File(const char* name, u32* size);
// 1 when the voice track is spoken in the language: sectors of a raw XA file.
i32 Lang_Voice(i32 track, char path[1024], u32* first, u32* end);
// 1 when the disc has its own sound for a movie. offset is how much later
// (in ms) things happen in that file.
i32 Lang_MovieSound(const char* bikName, char path[1024], i32* offset);
