// The objects of Enter Electro that can be picked up. What the PS1 program
// (SLES-03623) does on top of CManipOb of the first game.

#include "sm2_object.h"

#include <cstring>

#include "sm2_player.h"
#include "../src/manipob.h"
#include "../src/spidey.h"
#include "../src/camera.h"
#include "../src/baddy.h"
#include "../src/ob.h"
#include "../src/m3dzone.h"
#include "../src/m3dcolij.h"
#include "../src/mem.h"
#include "../src/ps2lowsfx.h"
#include "../src/spool.h"
#include "../src/trig.h"
#include "../src/utils.h"

// @Ok
i32 Sm2_GetLevelGround(const CVector* pos, i32 above, i32 below)
{
	SLineInfo line;
	memset(static_cast<void*>(&line), 0, sizeof(line));
	line.StartCoords = *pos;
	line.StartCoords.vy -= above << 12;
	line.EndCoords = *pos;
	line.EndCoords.vy += below << 12;
	M3dColij_InitLineInfo(&line);
	line.RecordTriggerZoneHits = 0;
	M3dZone_LineToItem(&line, 0);
	return line.pItem ? line.Position.vy : -1;
}

// @Ok
// The end of 0x80060A38.
void Sm2_ObjectInit(CManipOb* object, u16* data)
{
	u16 flags = data[0];
	object->mCBodyFlags &= ~0x10;
	if (flags & 4)
	{
		object->field_10C |= SM2_OBJECT_WEB_PULL;
		object->mCBodyFlags |= 0x10;
	}
	if (flags & 8)
		object->field_10C |= SM2_OBJECT_BOUNCES;
	if (flags & 0x10)
		object->field_10C |= SM2_OBJECT_NO_PICKUP;
	if (flags & 0x20)
		object->field_10C |= SM2_OBJECT_LIGHT;
	if (flags & 0x40)
		object->field_10C |= SM2_OBJECT_ELECTRIC;
	if (flags & 0x80)
		object->field_10C |= SM2_OBJECT_TRIGGER_FACES;
	if (flags & 0x200)
		object->mCBodyFlags |= 0x10;

	SModel* model = G_PSXREGION[object->mRegion].ppModels[object->mModel];
	object->mRMinor = static_cast<i16>(model->Radius >> 12);

	u16* next = data + 3;
	object->mHoldDistance = 0x20;
	if (flags & 0x100)
		object->mHoldDistance = static_cast<u8>(*next++);

	// another model for the what if mode
	if ((flags & 0x400) && gWhatIf)
	{
		i32* words = reinterpret_cast<i32*>((reinterpret_cast<u32>(next) + 3) & ~3u);
		object->mModel = static_cast<u16>(Spool_GetModel(*words++, gObjFileRegion));
		if (*words)
			object->field_11C = Spool_FindEnviroItem(*words++);
		object->field_120 = reinterpret_cast<u32>(words);
	}
	object->mPassWalls = 0;
}

// @Ok
// 0x80060FF4
void Sm2_ObjectPickedUp(CManipOb* object)
{
	object->field_10C &= ~SM2_OBJECT_WEB_PULL;
	if (gSm2Player.mLevel == 0x203 || gSm2Player.mLevel == 0x303
		|| gSm2Player.mLevel == 0x504)
		return;
	i32 kind = static_cast<u16>(object->field_104);
	if (kind == 0x1FD || kind == 0x1FE)
		SFX_PlayPos(0x8280, &object->mPos, 0);
	else if (kind == 0x200 || kind == 0x201)
		SFX_PlayPos(0x8283, &object->mPos, 0);
}

// @Ok
void Sm2_ObjectTugged(CManipOb* object)
{
	object->mAngVel.vx = 0;
	object->mAngVel.vy = 0;
	// a signal and not a pulse, the hydrant of e1m1 needs it
	if (object->mNode == 0xFFFF)
		return;
	u16* links = Trig_GetLinksPointer(object->mNode);
	if (*links)
		Trig_SendSignalToLinks(links);
}

// @Ok
// 0x80061DBC for an object on the ground. The thrown ones use CManipOb::AI.
static i32 objectHitsEnemy(CManipOb* object, CVector* from)
{
	if (object->field_10C & 0x10)
		return 0;
	CVector dir = (object->mPos - *from) >> 12;
	VectorNormal(reinterpret_cast<VECTOR*>(&dir), reinterpret_cast<VECTOR*>(&dir));
	CVector ahead = object->mPos + 128 * dir;
	CVector where;
	CBody* body = M3dColij_LineToSphere(from, &ahead, &where, G_BADDY_LIST, 0, 0x1800);
	if (!body)
		return 0;
	switch (body->mType)
	{
		case 0x130: case 0x132: case 0x138: case 0x13D: case 0x140:
		case 0x14A: case 0x14B: case 0x14D: case 0x14E: case 0x14F:
		case 0x151: case 0x152: case 0x153: case 0x154: case 0x156:
		case 0x157: case 0x158: case 0x159: case 0x15A: case 0x19C:
		case 0x1AD:
			break;
		default:
			return 0;
	}

	i32 heavy = object->field_10C & 8;
	SHitInfo info;
	info.field_0 = 30;
	info.field_4 = object->field_10C & SM2_OBJECT_ELECTRIC ? 0x12 : 23;
	info.field_8 = heavy ? 200 : 100;
	info.field_C.vx = dir.vx;
	info.field_C.vy = 0;
	info.field_C.vz = dir.vz;
	VectorNormal(reinterpret_cast<VECTOR*>(&info.field_C),
		reinterpret_cast<VECTOR*>(&info.field_C));
	info.field_18 = heavy ? 500 : 350;
	info.field_1A = heavy ? 15 : 8;
	body->Hit(&info);

	SLineInfo line;
	line.Normal.vx = static_cast<i16>(-dir.vx);
	line.Normal.vy = static_cast<i16>(-dir.vy);
	line.Normal.vz = static_cast<i16>(-dir.vz);
	object->Chunk(&line, &object->mVel);
	object->Die();
	return 1;
}

// @Ok
// 0x800626C8
void Sm2_ObjectSlide(CManipOb* object)
{
	const i32 WALL = 0xED9, STOP = 0x2000;
	CVector from = object->mPos;
	for (i32 i = object->field_80; i > 0; i--)
	{
		object->mVel += object->mAcc;
		object->mPos += object->mVel;
	}

	// the height is not in the units of the position, so it does very little
	i32 height = object->field_108;
	i32 range = (height >> 12) + 100;
	i32 ground = Sm2_GetLevelGround(&object->mPos, range, range);
	i32 smashed = 0;
	if (ground != -1)
	{
		smashed = object->mVel.vy > 0x10000;
		object->mVel.vy = 0;
		object->mPos.vy = ground - height - 0xA000;
		object->mVel.vx = object->mVel.vx * 0xDC >> 8;
		object->mVel.vz = object->mVel.vz * 0xDC >> 8;
	}
	if (my_abs(object->mVel.vx) < STOP && my_abs(object->mVel.vz) < STOP)
	{
		object->mVel.vx = 0;
		object->mVel.vz = 0;
		object->field_10C &= ~0x41;
		if (ground != -1)
			object->mPos.vy = ground - height;
	}

	if (objectHitsEnemy(object, &from))
		return;

	CVector dir = (object->mPos - from) >> 12;
	VectorNormal(reinterpret_cast<VECTOR*>(&dir), reinterpret_cast<VECTOR*>(&dir));
	SLineInfo line;
	line.StartCoords = from + -128 * dir;
	line.EndCoords = object->mPos + 64 * dir;
	if (smashed)
	{
		// the original leaves the normal of this line unset
		line.Normal.vx = 0;
		line.Normal.vy = -0x1000;
		line.Normal.vz = 0;
		object->Chunk(&line, &object->mVel);
		object->Die();
		return;
	}
	M3dColij_InitLineInfo(&line);
	M3dZone_LineToItem(&line, 0);
	if (!line.pItem)
		return;

	object->mPos = from;
	if (line.Normal.vy <= -WALL)
		return;
	if (line.Normal.vy >= WALL)
	{
		if (object->mVel.vy < 0)
			object->mVel.vy = -object->mVel.vy;
		return;
	}
	// back from the wall with half of the speed
	i32 speed = object->mVel.Length() / 2;
	CVector v = object->mVel >> 6;
	VectorNormal(reinterpret_cast<VECTOR*>(&v), reinterpret_cast<VECTOR*>(&v));
	i32 twice = (-v.vx * line.Normal.vx - v.vy * line.Normal.vy
		- v.vz * line.Normal.vz >> 12) * 2;
	object->mVel.vx = ((twice * line.Normal.vx >> 12) + v.vx) * speed;
	object->mVel.vy = ((twice * line.Normal.vy >> 12) + v.vy) * speed;
	object->mVel.vz = ((twice * line.Normal.vz >> 12) + v.vz) * speed;
	if (object->mVel.vy < 0)
		object->mVel.vy = 0;
}

// @Ok
// 0x80061CE4, one part of the speed after a bounce
static i32 bounceSpeed(i32 speed, i32 normal, i32 tenths)
{
	if (my_abs(normal) <= 0x200)
		return speed * tenths / 10;
	return normal * ((my_abs(speed) >> 12) * tenths / 10);
}

// @Ok
// 0x80061D64, turns an angle back to 0
static i16 angleToZero(i16 angle, i32 ticks)
{
	if (!angle)
		return 0;
	i32 a = angle & 0xFFF;
	i32 b = a + (a <= 0x800 ? -0x80 : 0x80) * ticks;
	return static_cast<i16>((b > 0) == (a != 0) ? b : 0);
}

// @Ok
// The bounce in 0x80062074. The caller has put the object at the line's end.
i32 Sm2_ObjectBounce(CManipOb* object, SLineInfo* line)
{
	if (!(object->field_10C & SM2_OBJECT_BOUNCES))
	{
		object->field_106 = 1;
		if (object->field_10C & 8)
			G_CAMERA_LIST->Shake(object->mPos, CAMERASHAKE_SMALL);
		return 0;
	}

	i32 most = 5;
	if (object->field_10C & 8)
		most = 3;
	else if (object->field_10C & SM2_OBJECT_LIGHT)
		most = 7;
	object->mVel.vx = bounceSpeed(object->mVel.vx, line->Normal.vx, most);
	object->mVel.vy = bounceSpeed(object->mVel.vy, line->Normal.vy, most);
	object->mVel.vz = bounceSpeed(object->mVel.vz, line->Normal.vz, most);
	if (gSm2Player.mLevel == 0x101)
		SFX_PlayPos(0x828E, &object->mPos, 0);

	object->field_106++;
	if (object->field_106 > most)
	{
		object->mAngVel.vx = object->mAngVel.vy = object->mAngVel.vz = 0;
		object->mVel.vx = object->mVel.vy = object->mVel.vz = 0;
		object->mAcc.vx = object->mAcc.vy = object->mAcc.vz = 0;
		object->mAngles.vx = object->mAngles.vy = object->mAngles.vz = 0;
		object->field_106 = 0;
		object->field_10C &= ~1;
		object->mFlags &= ~0x20;
		i32 ground = Sm2_GetLevelGround(&object->mPos, 0, 0x200);
		if (ground != -1)
			object->mPos.vy = ground;
	}
	else if (object->field_106 < 2)
	{
		object->mAngVel.vx = static_cast<i16>(Rnd(0x80) - 0x40);
		object->mAngVel.vy = static_cast<i16>(Rnd(object->mAngVel.vy * 2) - object->mAngVel.vy);
	}
	else
	{
		object->mAngVel.vx = object->mAngVel.vy = object->mAngVel.vz = 0;
		object->mAngles.vx = angleToZero(object->mAngles.vx, object->field_80);
		object->mAngles.vy = angleToZero(object->mAngles.vy, object->field_80);
	}
	if ((object->field_10C & 8) && object->field_106 == 1)
		G_CAMERA_LIST->Shake(object->mPos, CAMERASHAKE_SMALL);
	return 1;
}

// @Ok
void Sm2_ThrowObject(CPlayer* player, i32 heavy)
{
	CManipOb* object = player->mHeldObject;
	const i32 full = gSm2Player.mThrowSpeed;
	const i32 speed = heavy ? full * 3 / 4 : full;
	CVector dir = CVector(-speed) * player->field_C6C;

	CBody* target = player->field_DCC;
	if (!target)
	{
		i32 forward = full / 2;
		if (heavy)
			forward = full / 3;
		else if (object->field_10C & SM2_OBJECT_LIGHT)
			forward = full * 3 / 4;
		dir += CVector(forward) * player->field_C84;
		object->Throw(&dir);
		return;
	}
	if (gSm2Player.mLevel == 0x601 && target->mType == 0x197)
		object->mPassWalls = 1;
	i32 distance = Utils_CrapXZDist(player->mPos, target->mPos);
	if (distance >= 0x400)
	{
		object->ThrowPos(&target->mPos, distance / 32);
		object->mAcc.vy = 0x1000;
		return;
	}
	i32 time = (distance << 12) / speed;
	if (time < 0x14000)
		time = 0x14000;
	dir.vy += (target->mPos.vy + 0x80000 - player->mPos.vy) / time - time / 2;
	object->Throw(&dir);
}
