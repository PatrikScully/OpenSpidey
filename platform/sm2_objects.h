#pragma once

#include "../src/my_types.h"

class CBody;
class CVector;
class CPlatform;

// Object types of Enter Electro that the first game does not have or that
// changed their meaning, and the code modules (overlays) they live in.

// The object factory. pData is the node data behind the flags. Returns 1 when
// the type was handled here, *result is then the object (or null). Returns 0
// when the first game's factory has to make it.
i32 Sm2_CreateObject(i32 type, i16* pData, i32 node, CBody** result);

// 227: switches the beams of a trip wire (0x8001B3CC).
void Sm2_SwitchTripWire(i32 node, i32 on);

// Our number for an animation number from a script on the disc. See the
// inserted animations in sm2_wad.cpp.
u16 Sm2_FromDiscAnim(i32 region, u16 anim);

// 0x8003ED40, for the platform script command 0x430E.
i32 Sm2_PlayerTouches(CPlatform* platform);

// One puff of the smoke of types 415 and 418, also used by turret wrecks.
void Sm2_MakeSmoke(const CVector* pos, u32 colour);
void Sm2_MakeMovingSmoke(const CVector* pos, const CVector* vel, u32 colour);
// The same with everything the PS1 constructor takes (0x800173B4).
void Sm2_MakeSmokePuff(const CVector* pos, const CVector* vel, u32 colour, i32 life, i32 scale);

// Model file of a thug or hostage type in the current level.
const char* Sm2_ThugModel(i32 nodeType);
