#pragma once

#include "../src/my_types.h"

// Costumes and powers of Enter Electro.
const i32 SM2_NUM_COSTUMES = 19;

enum ESm2Power
{
	SM2_POWER_NONE,
	SM2_POWER_STEALTH,          // 0x800C2410 L2 makes Spider-Man invisible
	SM2_POWER_INVULNERABLE,     // 0x800C2414
	SM2_POWER_WEBBING,          // 0x800C2418 webbing never runs out
	SM2_POWER_STRENGTH,         // 0x800C241C double damage
	SM2_POWER_JUMP,             // 0x800C2420
	SM2_POWER_SWING,            // 0x800C2424
	SM2_POWER_TWO_CARTRIDGES,   // 0x800C2428 a handicap
	SM2_NUM_POWERS
};
// 1 while a power works. Set from the save game when a level starts.
extern i32 gSm2Power[SM2_NUM_POWERS];
#define SM2_HAS_POWER(p) (PLAT_IS_SM2 && gSm2Power[p])

// 0x805EC118, the powers in the save game start to work
void Sm2_ApplyPowers(void);
void Sm2_ClearPowers(void);

extern i32 gSm2BigHead;   // 0x800C21E4, cheat
extern i32 gSm2BigFeet;   // 0x800C21EC, cheat

// Spidey_LoadAlternativeTextureSet (0x8004E4A0). costume counts from 0. The
// model in memory is loaded again when anything changed.
void Sm2_SetCostume(i32 costume);
// Puts the costume, its head and the two cheats into spidey.psx after it was
// read from the disc.
void Sm2_CostumeAdapt(u8* data, u32 size);
// Front_LoadGame (0x8001A824): the torn costume of the last level.
void Sm2_LevelCostume(const char* level);
// Spidey_LoadAlternativeHealthIcon (0x8004E7D0)
void Sm2_LoadHealthIcon(i32 costume);
