#include "sm2_electroline.h"

#include <cstring>
#include <strings.h>

#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/effects.h"
#include "../src/front.h"
#include "../src/m3dcolij.h"
#include "../src/ps2funcs.h"
#include "../src/spidey.h"
#include "../src/trig.h"
#include "../src/utils.h"

// The block behind the texture list of the node.
struct SBoltData
{
	u8 r, pad0;
	u8 g, pad1;
	u8 b, pad2;
	u16 width;
	u16 jitter;
	u16 unused;
	u16 damage;
};

struct SBoltNode
{
	CVector pos;
	i32 faces;
	u32* textures;
	i32 numTextures;
	const SBoltData* data;
};

// CElectroLine of the first game with the Move of the second one. SendKill
// finds it by its type and node number.
class CSm2ElectroLine : public CElectroLine
{
	public:
		CSm2ElectroLine(i32 id, i32 from, i32 to, const SBoltNode* node, i32 life);
		virtual void Move(void);

		void Place(const CVector& from, const CVector& to);

	private:
		i32 HitBody(CBody* list);

		CVector mEnd;
		u32 mClock;
		i32 mTicks;
		i32 mLife;
		i32 mCut;
		i32 mHitsBaddies;
		u8 mR, mG, mB;
};

// @Ok
// 0x80014234
CSm2ElectroLine::CSm2ElectroLine(i32 id, i32 from, i32 to, const SBoltNode* node, i32 life)
	: CElectroLine(static_cast<u16>(id), static_cast<u16>(from), static_cast<u16>(to),
			node->data->r, node->data->g, node->data->b, node->data->width,
			node->data->jitter, node->data->damage, node->faces, node->numTextures,
			node->textures)
{
	this->mR = node->data->r;
	this->mG = node->data->g;
	this->mB = node->data->b;
	this->mClock = G_TIMER_RELATED;
	this->mTicks = 0;
	this->mLife = life;
	this->mCut = 0;
	// the Lizard can be led into the bolts (level 0x504)
	this->mHitsBaddies = !life && !strncasecmp(G_SAVE_GAME.field_4, "e5m4", 4);
	Trig_GetPosition(&this->mEnd, to);
}

// @Ok
// 0x80014324
void CSm2ElectroLine::Place(const CVector& from, const CVector& to)
{
	CVector* points = reinterpret_cast<CVector*>(this->field_54);
	CVector step = (to - from) / this->field_3C;
	CVector pos = from;
	for (i32 i = 0; i <= this->field_3C; i++)
	{
		if (i == this->field_3C)
			pos = to;
		points[i] = pos;
		this->field_44[i].mPos = pos;
		pos += step;
	}
}

// @Ok
// 0x80014720
i32 CSm2ElectroLine::HitBody(CBody* list)
{
	CVector start = this->field_44[0].mPos;
	CVector end = this->field_44[this->field_3C].mPos;
	CVector at;
	CBody* body = M3dColij_LineToSphere(&start, &end, &at, list, 0, 0x1000);
	if (!body)
		return 0;

	this->Place(start, at);

	Bit_SetSparkTrajectory(&body->mAngles);
	CSVector cone;
	cone.vx = 0x200;
	cone.vy = 0x1000;
	cone.vz = 0;
	Bit_SetSparkTrajectoryCone(&cone);
	Bit_SetSparkSize(3);
	Bit_SetSparkRGB(this->mR, this->mG, this->mB);
	Bit_SetSparkFadeRGB(2, 2, 2);
	G_TOTALBITUSAGE = 0;
	for (i32 i = 0; i < 3; i++)
		new CSpark(at, 0x20, 0x2000, 0x14);
	G_TOTALBITUSAGE = 1;

	// away from the side of the bolt the body is on
	CVector line = (at - start) >> 12;
	CVector way = (body->mPos - start) >> 12;
	SHitInfo hit;
	memset(&hit, 0, sizeof(hit));
	hit.field_0 = 0xE;
	hit.field_4 = 0x15;
	hit.field_8 = this->field_68;
	hit.field_C = this->field_58;
	if (line.vz * way.vx - line.vx * way.vz >= 0)
		hit.field_C = hit.field_C * -1;
	body->Hit(&hit);
	this->mCut = 1;
	return 1;
}

// @Ok
// 0x800145CC
void CSm2ElectroLine::Move(void)
{
	if (this->mTicks)
		this->CElectro::Move();
	u32 now = G_TIMER_RELATED;
	this->mTicks += now - this->mClock;
	this->mClock = now;
	if (this->mLife > 0 && this->mTicks > this->mLife)
	{
		this->Die();
		return;
	}
	if (!this->field_68)
		return;

	i32 wasCut = this->mCut;
	this->mCut = 0;
	if (!(G_MECHLIST_PLAYER && this->HitBody(G_MECHLIST_PLAYER)) && this->mHitsBaddies)
		this->HitBody(G_BADDY_LIST);
	if (wasCut && !this->mCut)
	{
		CVector start = this->field_44[0].mPos;
		this->Place(start, this->mEnd);
	}
}

// @Bogus
static void readNode(SBoltNode* node, i32 index)
{
	u8* p = reinterpret_cast<u8*>(Trig_GetPosition(&node->pos, index));
	node->faces = *reinterpret_cast<i32*>(p + 8);
	node->textures = reinterpret_cast<u32*>(p + 12);
	node->numTextures = 0;
	while (node->textures[node->numTextures])
		node->numTextures++;
	node->data = reinterpret_cast<const SBoltData*>(node->textures + node->numTextures + 1);
}

// @Ok
void Sm2_CreateElectroLines(i32 index)
{
	SBoltNode node;
	readNode(&node, index);
	i32 from = index;
	do
	{
		u16* links = Trig_GetLinksPointer(from);
		if (!links[0])
			return;
		i32 to = links[1];
		new CSm2ElectroLine(index, from, to, &node, 0);
		from = to;
	}
	while (from != index);
}

// @Ok
void Sm2_CreateBoltToPlayer(i32 index)
{
	if (!G_MECHLIST_PLAYER)
		return;
	SBoltNode node;
	readNode(&node, index);
	CSm2ElectroLine* line = new CSm2ElectroLine(0xFFFF, index, index, &node, 30);
	line->Place(node.pos, G_MECHLIST_PLAYER->mPos);
}
