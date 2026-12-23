#pragma once

#include "../src/my_types.h"
#include "../src/vector.h"

class CThug;

// The rest of the thug changes of Enter Electro (code module "thug"): sounds,
// speeds, hits, the search for cover and the machine gun of e4m1.
struct SSm2ThugMove
{
	i32 mInCover;		// +0x3A0, he goes back to his cover after a shot
	CVector mPeek;		// +0x3A4, from here he can see the player
	CVector mCover;		// +0x3B0
	u32 mGunSound;		// +0x380
};

const i32 SM2_THUG_COVER = 31;

void Sm2_InitThugMove(CThug* thug);

// The sound for a sound of the first game's thug, 0 for none.
u32 Sm2_ThugSound(u32 sound);

i32 Sm2_ThugSpeed(CThug* thug, i32 run);
// The body parts that hit: 0 for the punch, 3 and 4 for the two kicks, 11 for
// the henchman.
i32 Sm2_ThugAttackParts(CThug* thug, i32 attack);

void Sm2_ThugSay(CThug* thug, i32 line);
void Sm2_ThugGuardTalk(CThug* thug);
// A talk with another thug, returns the time until the answer.
i32 Sm2_ThugTalk(CThug* thug, i32* line, i32* disc, i32* answer, i32* answerDisc);

i32 Sm2_ThugFindCover(CThug* thug);
void Sm2_ThugInCover(CThug* thug);
i32 Sm2_ThugAfterShot(CThug* thug);

void Sm2_ThugMachineGun(CThug* thug);
void Sm2_ThugStopGunSound(CThug* thug);
