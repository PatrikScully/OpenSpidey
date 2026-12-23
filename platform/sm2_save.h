#pragma once

#include "../src/shell.h"
#include "../src/front.h"

// What Enter Electro saves on top of the first game's fields. The game has
// 24 levels, so the last ten completion bytes and three unused bytes of
// SSaveGame are free. The PS1 layout (0x800B3380) is not the same, every
// field names its PS1 place.
struct SSm2Progress
{
	u8 mPowers[3];      // 0x73 the powers of the costume in use, 0 = none
	u8 mPowerMask;      // 0x90 bit power - 1: may be used in create a spider
	u8 mCreateSpider;   // 0x94 create a spider can be opened
	u8 mPortfolio[3];   // 0x8C 24 pictures
	u8 mHeadlines[2];   // 0x84 13 newspaper pages
};

#define SM2_PROGRESS (reinterpret_cast<SSm2Progress*>(&G_SAVE_GAME.field_56[24]))
// 0xAC and 0xAD: finished lessons, kid mode first. 0xAE: kid mode picked.
#define SM2_TRAINING_DONE (reinterpret_cast<u8*>(&G_SAVE_GAME) + 0x7D)
#define SM2_TRAINING_KID (reinterpret_cast<u8*>(&G_SAVE_GAME)[0x7F])

// Same meaning as in the first game, the PS1 place in brackets.
#define SM2_COSTUME G_SAVE_GAME.field_7C                  // 0x72
#define SM2_COSTUME_MASK G_SAVE_GAME.field_80             // 0x78
#define SM2_CHARACTER_MASK G_SAVE_GAME.field_84           // 0x7C
#define SM2_MOVIE_MASK G_SAVE_GAME.field_88               // 0x80
#define SM2_COMIC_MASK G_SAVE_GAME.field_8C               // 0x88
#define SM2_STORYBOARDS G_SAVE_GAME.mCheatStoryboardFlag  // 0x55
#define SM2_CAN_CONTINUE G_SAVE_GAME.field_78             // 0x6E

inline u32 Sm2_GetPortfolio(void)
{
	const u8* p = SM2_PROGRESS->mPortfolio;
	return p[0] | (p[1] << 8) | (p[2] << 16);
}
inline void Sm2_AddPortfolio(u32 bits)
{
	for (i32 i = 0; i < 3; i++)
		SM2_PROGRESS->mPortfolio[i] |= static_cast<u8>(bits >> (8 * i));
}
inline u32 Sm2_GetHeadlines(void)
{
	return SM2_PROGRESS->mHeadlines[0] | (SM2_PROGRESS->mHeadlines[1] << 8);
}
inline void Sm2_AddHeadlines(u32 bits)
{
	SM2_PROGRESS->mHeadlines[0] |= static_cast<u8>(bits);
	SM2_PROGRESS->mHeadlines[1] |= static_cast<u8>(bits >> 8);
}
