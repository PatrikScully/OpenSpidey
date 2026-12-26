#pragma once

#include "../src/my_types.h"

class CManipOb;
class CPlayer;
class CVector;
struct SLineInfo;

// Objects that can be picked up, thrown and pulled in Enter Electro.
// The values of CManipOb::field_10C that the first game does not have.
enum ESm2ObjectFlags
{
	SM2_OBJECT_NO_PICKUP = 0x40,
	SM2_OBJECT_WEB_PULL = 0x80,
	SM2_OBJECT_BOUNCES = 0x100,
	SM2_OBJECT_LIGHT = 0x200,
	SM2_OBJECT_TRIGGER_FACES = 0x400,
	SM2_OBJECT_ELECTRIC = 0x8000
};

// The rest of the constructor (0x80060A38), data starts at the flags.
void Sm2_ObjectInit(CManipOb* object, u16* data);
// The end of CManipOb::Pickup (0x80060FF4).
void Sm2_ObjectPickedUp(CManipOb* object);
// CManipOb::TugImpulse (0x800625F0).
void Sm2_ObjectTugged(CManipOb* object);
// One frame of an object that a web pulls over the ground (0x800626C8).
void Sm2_ObjectSlide(CManipOb* object);
// A thrown object met the world, returns 0 when it has to break (0x80062074).
i32 Sm2_ObjectBounce(CManipOb* object, SLineInfo* line);
// The throw in state 0x200000 of the player (0x80045C0C).
void Sm2_ThrowObject(CPlayer* player, i32 heavy);
// Utils_GetGroundHeight with 1 as the last argument (0x8006A0C4): the objects do
// not count as ground. A pulled object would stand on itself without that.
i32 Sm2_GetLevelGround(const CVector* pos, i32 above, i32 below);
