#pragma once

#include "../src/my_types.h"
#include <cstdio>

// Movies of Enter Electro. The PS1 program (SLES_036.23) has two tables:
// 26 cinemas at 0x800A4508 (ids 0x200 + n) and 13 headlines at 0x800A439C
// (ids 0x100 + n). GameFMV_PlayMovie takes a u8, so in SM2 mode a cinema is
// n and a headline is SM2_MOVIE_HEADLINE + n.
#define SM2_MOVIE_HEADLINE 0x80
#define SM2_NUM_CINEMAS 26
#define SM2_NUM_HEADLINES 13

enum Sm2Cinema
{
	SM2_ATVINTRO, SM2_VVINTRO, SM2_HELLO,
	SM2_E1M0, SM2_E1M1, SM2_E1M3, SM2_E1M4, SM2_E1M4END,
	SM2_E2M1, SM2_E2M2, SM2_E2M3, SM2_E2M3END,
	SM2_E3M3, SM2_E3M3END,
	SM2_E4M1, SM2_E4M2, SM2_E4M2END,
	SM2_E5M1, SM2_E5M4, SM2_E5M4END, SM2_E5M6, SM2_E5M6END1, SM2_E5M6END2,
	SM2_E6M1, SM2_E6M4, SM2_E6M4END,
	// Not in the table of the program, see Sm2Movie_LevelDone.
	SM2_THOR
};

enum Sm2Headline
{
	SM2_HL_E1M0 = SM2_MOVIE_HEADLINE,
	SM2_HL_E2M1, SM2_HL_E3M1, SM2_HL_E4M1, SM2_HL_E5M1, SM2_HL_E6M1, SM2_HL_E6M5,
	SM2_HL_E1M4, SM2_HL_E2M3, SM2_HL_E3M3, SM2_HL_E4M2, SM2_HL_E5M4, SM2_HL_E6M4
};

// Path in the game folder, 0 for an unknown id. The Thor scene can be anywhere,
// SPIDEY_THOR_ENDING has its path.
const char* Sm2Movie_Path(u8 id);

// Set by GameFMV_PlayMovie: 1 when the player skipped the last movie. A
// headline waits for a button, so closing it does not count as a skip.
extern i32 gSm2MovieSkipped;
// Bit n: headline n was shown. Not saved yet.
extern u32 gSm2HeadlinesSeen;

void Sm2Movie_PlayBoot(void);
// Argument of the RunCinema script command.
void Sm2Movie_RunCinema(u32 cinema);
// A level was finished, nextLevel is the level that comes now.
void Sm2Movie_LevelDone(const char* nextLevel);
// The player died or left in this level. Boss levels show a headline.
void Sm2Movie_LevelFailed(const char* level);
// The shell leaves "hello" as the level name when its demo loop reaches the
// movie. Returns 1 if that was the case, the shell has to run again then.
i32 Sm2Movie_PlayAttract(const char* level);

// What the sector headers of a raw (2352 bytes per sector) STR file say.
struct StrInfo
{
	u32 width, height, frames;
	u32 fps, fpsDen;
	i32 audio;
};

// 1 = STR, 0 = not an STR, -1 = an STR without its raw sectors, or damaged
i32 Str_Probe(FILE* file, u32 bytes, StrInfo* info);
