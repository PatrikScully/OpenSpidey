#pragma once

#include "../src/my_types.h"

class CBody;
class CSuper;
class CVector;

// Code module "smoke" of Enter Electro.

// Type 417: a ring of blue steam from a water spray. It makes the player wet,
// and the second Sandman looks for it.
const u16 SM2_TYPE_SPRAY = 417;
CBody* Sm2_CreateSpray(i16* pData, i32 node);

// Drifting smoke for some time (object script command 0x4718). args are the
// five script words: red, green and blue, puffs, life.
void Sm2_MakeDriftingSmoke(const CVector* pos, const u16* args);

// The player drips for this many ticks (PS1 player +0x4FC).
void Sm2_SetPlayerWet(i32 ticks);
void Sm2_PlayerWater(CSuper* player);
// one drop from a random part of a body
void Sm2_Drip(CSuper* body);
