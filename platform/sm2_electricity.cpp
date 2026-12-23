#include "sm2_electricity.h"

#include <cstring>

#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/bit2.h"
#include "../src/m3dcolij.h"
#include "../src/m3dzone.h"
#include "../src/manipob.h"
#include "../src/mem.h"
#include "../src/ps2funcs.h"
#include "../src/ps2redbook.h"
#include "../src/spidey.h"
#include "../src/utils.h"
#include "../src/web.h"

// @Ok
CWibbly* Sm2_NewArc(u8 r, u8 g, u8 b, i32 segments, i32 width, i32 swingA, i32 swingB,
		i32 waveA, i32 speedA, i32 waveB, i32 speedB, i32 trail)
{
	CWibbly* arc = new CWibbly(r, g, b, 1, segments, 0, width, swingA, swingB,
			waveA, speedA, waveB, speedB);
	arc->mTrail = trail;
	return arc;
}

// @Ok
void Sm2_EndArc(CWibbly** arc)
{
	if (*arc)
		(*arc)->Die();
	*arc = 0;
}

// @Ok
void Sm2_SetArcEnds(CWibbly* arc, const CVector* from, const CVector* to)
{
	arc->field_4C = *from;
	arc->field_58 = (*to - *from) / (arc->mNumPoints - 1);
}

// @Ok
void Sm2_RemoveArcCore(CWibbly* arc)
{
	delete arc->field_48;
	arc->field_48 = 0;
}

// @Ok
void Sm2_SetLight(SLight* light, const i16* directions, const i16* colours,
		i32 r, i32 g, i32 b)
{
	memset(light, 0, sizeof(SLight));
	memcpy(light->LightMatrix, directions, sizeof(light->LightMatrix));
	memcpy(light->ColorMatrix, colours, sizeof(light->ColorMatrix));
	light->BackColor[0] = r;
	light->BackColor[1] = g;
	light->BackColor[2] = b;
}

// @Ok
i32 Sm2_IsVoicePlaying(void)
{
	return G_REDBOOK_BUSY != 0;
}

// @Ok
void Sm2_Say(i32 group, i32 track, CVector* pos)
{
	if (!Sm2_IsVoicePlaying())
		Redbook_XAPlayPos(group, track, pos, 0x97);
}

// @Ok
void Sm2_HitPlayerFrom(const CVector* from, i32 flags, i32 kind, i32 damage)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!player)
		return;
	SHitInfo hit;
	memset(&hit, 0, sizeof(hit));
	hit.field_0 = static_cast<u8>(flags);
	hit.field_4 = kind;
	hit.field_8 = static_cast<u16>(damage);
	hit.field_C = (player->mPos - *from) >> 12;
	hit.field_C.vy = 0;
	if (!hit.field_C.vx && !hit.field_C.vz)
		hit.field_C.vz = 1;
	VectorNormal(reinterpret_cast<VECTOR*>(&hit.field_C),
			reinterpret_cast<VECTOR*>(&hit.field_C));
	player->Hit(&hit);
}

// @Ok
i32 Sm2_FlyingKickHits(i32 type)
{
	switch (type)
	{
		case 0x130: case 0x138: case 0x13D: case 0x145: case 0x14A:
		case 0x14B: case 0x14C: case 0x14E: case 0x14F: case 0x151:
		case 0x152: case 0x153: case 0x154: case 0x156: case 0x157:
		case 0x158: case 0x159: case 0x15A: case 0x15F:
			return 1;
		default:
			return 0;
	}
}

// @Ok
i32 Sm2_IsPlayerKnockedBack(void)
{
	return G_MECHLIST_PLAYER && G_MECHLIST_PLAYER->field_E1C == 0x800000;
}

// @Ok
void Sm2_ThrowPlayerBack(CVector* from, i32 discAnim)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!player)
		return;
	CSVector aim;
	aim.vx = 0;
	aim.vy = 0;
	aim.vz = 0;
	Utils_CalcAim(&aim, from, &player->mPos);
	aim.vx = 0;
	CVector direction;
	Utils_GetVecFromMagDir(&direction, 0x1000, &aim);
	direction >>= 12;
	player->PriorToVenomDistanceAttack(direction);
	if (discAnim)
		player->PlaySingleAnim(discAnim, 0, -1);
	player->field_E1C = 0x800000;
}

// @Ok
void Sm2_DropWebStrands(CTrapWebEffect* web, i32 count)
{
	CSuper* body = reinterpret_cast<CSuper*>(Mem_RecoverPointer(&web->field_3C));
	CGPolyLine* line = web->field_44;
	if (!body || !line || !line->mNumSegs)
		return;
	if (count >= line->mNumSegs - 1)
	{
		web->Burst();
		return;
	}

	i32 ground = Web_GetGroundY(&body->mPos);
	CVector last = line->mSegs[line->mNumSegs - 2].End;
	for (i32 i = line->mNumSegs - 1; i > line->mNumSegs - (count + 1) && i >= 1; i -= 2)
	{
		new CWebFrag(ground, last, line->mSegs[i].End, line->mSegs[i - 1].End, body->mPos, 25, 0);
		last = line->mSegs[i - 1].End;
	}
	line->mNumSegs -= count;

	for (i32 j = 0; j < web->field_374; j++)
	{
		delete web->field_378[j].mpBit;
		web->field_378[j].mpBit = 0;
	}
	web->field_374 = 0;
}

// @Ok
void Sm2_DropItem(const CVector* pos, i32 node, u32 model, u32 item, const i32* pulseList)
{
	// the node data that CManipOb reads
	i32 data[10];
	memset(data, 0, sizeof(data));
	data[0] = pos->vx >> 12;
	data[1] = pos->vy >> 12;
	data[2] = pos->vz >> 12;
	i16* angles = reinterpret_cast<i16*>(&data[3]);
	angles[0] = 0x400;
	i32* p = &data[5];
	*p++ = model;
	if (item)
		*p++ = item;
	p++;                                  // end of the empty pulse list
	reinterpret_cast<i16*>(p)[1] = 8;

	CManipOb* object = new CManipOb(reinterpret_cast<i16*>(data), node);
	object->field_120 = reinterpret_cast<u32>(pulseList);
}

// @Ok
i32 Sm2_LineToWall(const CVector* from, const CVector* to, CVector* hit)
{
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = *from;
	line.EndCoords = *to;
	M3dColij_InitLineInfo(&line);
	M3dZone_LineToItem(&line, 1);
	if (!line.pItem)
		return 0;
	if (hit)
		*hit = line.Position;
	return 1;
}

// @Ok
i32 Sm2_PathBlocked(CBody* self, const CVector* from, const CVector* to)
{
	if (Sm2_LineToWall(from, to, 0))
		return 1;
	CVector start = *to;
	CVector end = *from;
	CVector hit;
	return M3dColij_LineToSphere(&start, &end, &hit, G_BADDY_LIST, self, 0x1000) ? 2 : 0;
}
