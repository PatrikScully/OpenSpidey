// Which Enter Electro movie plays when. Taken from SLES_036.23, the address
// next to each function is the PS1 code it follows.
#include "sm2_movie.h"
#include "language.h"
#include "../src/init.h"
#include "../src/ps2gamefmv.h"

#include <cstdlib>

i32 gSm2MovieSkipped;
u32 gSm2HeadlinesSeen;

// @Bogus
const char* Sm2Movie_Path(u8 id)
{
	static const char* const cinemas[SM2_NUM_CINEMAS] =
	{
		"CINEMAS/ATVINTRO.STR", "CINEMAS/VVINTRO.STR", "CINEMAS/HELLO.STR",
		"CINEMAS/E1M0.STR", "CINEMAS/E1M1.STR", "CINEMAS/E1M3.STR",
		"CINEMAS/E1M4.STR", "CINEMAS/E1M4END.STR",
		"CINEMAS/E2M1.STR", "CINEMAS/E2M2.STR", "CINEMAS/E2M3.STR", "CINEMAS/E2M3END.STR",
		"CINEMAS/E3M3.STR", "CINEMAS/E3M3END.STR",
		"CINEMAS/E4M1.STR", "CINEMAS/E4M2.STR", "CINEMAS/E4M2END.STR",
		"CINEMAS/E5M1.STR", "CINEMAS/E5M4.STR", "CINEMAS/E5M4END.STR",
		"CINEMAS/E5M6.STR", "CINEMAS/E5M6END1.STR", "CINEMAS/E5M6END2.STR",
		"CINEMAS/E6M1.STR", "CINEMAS/E6M4.STR", "CINEMAS/E6M4END.STR",
	};
	// HL_E1M0 is in the table of the program but not on the English disc.
	static const char* const headlines[SM2_NUM_HEADLINES] =
	{
		"HEADLINE/HL_E1M0.STR", "HEADLINE/HL_E2M1.STR", "HEADLINE/HL_E3M1.STR",
		"HEADLINE/HL_E4M1.STR", "HEADLINE/HL_E5M1.STR", "HEADLINE/HL_E6M1.STR",
		"HEADLINE/HL_E6M5.STR", "HEADLINE/HL_E1M4.STR", "HEADLINE/HL_E2M3.STR",
		"HEADLINE/HL_E3M3.STR", "HEADLINE/HL_E4M2.STR", "HEADLINE/HL_E5M4.STR",
		"HEADLINE/HL_E6M4.STR",
	};
	if (id & SM2_MOVIE_HEADLINE)
	{
		id &= ~SM2_MOVIE_HEADLINE;
		return id < SM2_NUM_HEADLINES ? Lang_MovieFile(headlines[id]) : 0;
	}
	if (id == SM2_THOR)
	{
		const char* path = getenv("SPIDEY_THOR_ENDING");
		return path && path[0] ? path : 0;
	}
	return id < SM2_NUM_CINEMAS ? Lang_MovieFile(cinemas[id]) : 0;
}

// Returns 0 only when the player skipped it. A missing file counts as played,
// like in the PS1 player (0x80030324).
// @Bogus
static i32 play(u8 id)
{
	gSm2MovieSkipped = 0;
	GameFMV_PlayMovie(id, 1, 1, 1.0f);
	return !gSm2MovieSkipped;
}

// The second movie only plays when the first one was not skipped.
// @Bogus
static void playPair(u8 first, u8 second)
{
	if (play(first))
		play(second);
}

// 0x80077960. The PS1 program leaves out the second logo while X is held,
// here it is left out when the first one was skipped.
// @Bogus
void Sm2Movie_PlayBoot(void)
{
	playPair(SM2_ATVINTRO, SM2_VVINTRO);
}

// 0x8001006C
// @Bogus
void Sm2Movie_RunCinema(u32 cinema)
{
	switch (cinema)
	{
		case 1: playPair(SM2_E1M0, SM2_HL_E1M0); break;
		case 2: playPair(SM2_HL_E2M1, SM2_E2M1); break;
		case 3: play(SM2_HL_E3M1); break;
		case 4: playPair(SM2_HL_E4M1, SM2_E4M1); break;
		case 5: playPair(SM2_HL_E5M1, SM2_E5M1); break;
		case 6: playPair(SM2_HL_E6M1, SM2_E6M1); break;
		case 7: play(SM2_E1M1); break;
		case 8: play(SM2_HELLO); break;
		case 14: play(SM2_E1M3); break;
		case 15: play(SM2_E1M4); break;
		case 16: play(SM2_E2M2); break;
		case 17: play(SM2_E2M3); break;
		case 20: play(SM2_E3M3); break;
		case 21: play(SM2_E4M2); break;
		case 24: play(SM2_E5M4); break;
		case 26: play(SM2_E5M6); break;
		case 29: play(SM2_E6M4); break;
		case 30: play(SM2_E6M4END); break;
		default: break;
	}
}

// "e2m3_t" -> 0x23, 0 for other names. Like 0x8001A6C8 only the two digits
// count.
// @Bogus
static i32 levelCode(const char* name)
{
	if (!name || (name[0] | 0x20) != 'e' || name[1] < '1' || name[1] > '6' ||
		(name[2] | 0x20) != 'm' || name[3] < '0' || name[3] > '9')
		return 0;
	return (name[1] - '0') * 16 + name[3] - '0';
}

// 0x80032308
// @Bogus
void Sm2Movie_LevelDone(const char* nextLevel)
{
	switch (levelCode(nextLevel))
	{
		case 0x21: play(SM2_E1M4END); break;
		case 0x30: play(SM2_E2M3END); break;
		case 0x41: play(SM2_E3M3END); break;
		case 0x51: play(SM2_E4M2END); break;
		case 0x55: play(SM2_E5M4END); break;
		case 0x61: playPair(SM2_E5M6END1, SM2_E5M6END2); break;
		// e6m5_t is not a level, it means the game was finished. Both play,
		// also after a skip. The scene with Thor is not on the disc. Activision
		// had it on its website in 2001. It happens right after the fight, and
		// the newspaper of the normal ending is about it.
		case 0x65: play(SM2_THOR); play(SM2_HL_E6M5); play(SM2_E6M4END); break;
		default: break;
	}
}

// 0x8003208C
// @Bogus
void Sm2Movie_LevelFailed(const char* level)
{
	switch (levelCode(level))
	{
		case 0x14: play(SM2_HL_E1M4); break;
		case 0x23: play(SM2_HL_E2M3); break;
		case 0x33: play(SM2_HL_E3M3); break;
		case 0x42: play(SM2_HL_E4M2); break;
		case 0x54: play(SM2_HL_E5M4); break;
		case 0x64: play(SM2_HL_E6M4); break;
		default: break;
	}
}

// 0x80031FE0
// @Bogus
i32 Sm2Movie_PlayAttract(const char* level)
{
	static const char hello[] = "hello";
	for (i32 i = 0; i < 6; i++)
		if ((level[i] | 0x20) != (hello[i] | 0x20))
			return 0;
	Init_Cleanup(0);
	play(SM2_HELLO);
	return 1;
}
