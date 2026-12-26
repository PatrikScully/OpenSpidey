#include "sm2_specweb.h"
#include "interp.h"
#include "sm2_boss.h"

#include "plat.h"
#include "game_id.h"

#include "../src/PCGfx.h"
#include "../src/algebra.h"
#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/bit2.h"
#include "../src/effects.h"
#include "../src/exp.h"
#include "../src/m3dcolij.h"
#include "../src/m3dutils.h"
#include "../src/m3dzone.h"
#include "../src/mem.h"
#include "../src/message.h"
#include "../src/ob.h"
#include "../src/ps2funcs.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2m3d.h"
#include "../src/reloc.h"
#include "../src/shatter.h"
#include "../src/shell.h"
#include "../src/simby.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/switch.h"
#include "../src/utils.h"
#include "../src/web.h"

#include <math.h>
#include <stdlib.h>

// The addresses in the comments are from the PS1 overlay "specweb".

const u32 SFX_TASER_LOOP = 0x82A0;
const u32 SFX_TASER_HIT = 0x8284;
const u32 SFX_ICE_LOOP = 0x82B8;
const u32 SFX_ICE_BREAK = 0x82B9;

const i32 SHOT_SPEED = 0x20;
const i32 SHOT_LIFE = 0x78;
const i32 SHOT_NOISE = 0x6A4;

// @Ok
i32 Sm2_IsSpecWeb(i32 type)
{
	return PLAT_IS_SM2 && (type == SM2_WEB_TASER || type == SM2_WEB_ICE);
}

// @Bogus
static i32 at(i32 whole, i32 part, i32 of)
{
	return whole * part / of;
}

// @Bogus
static CVector randomPos(i32 range)
{
	CVector pos;
	pos.vx = Rnd(range) - range / 2;
	pos.vy = Rnd(range) - range / 2;
	pos.vz = Rnd(range) - range / 2;
	return pos;
}

// Bits of ice. The PS1 function also takes a fade speed (5 or 10), here it is
// always the one of the PC game.
// @Bogus
static void breakIce(i32 pieces, const CVector* pos, const CVector* normal)
{
	Shatter_Glass(pieces, pos, pos, pos, normal, 0x96, 0x96, 0xFA);
}

// @Ok
// The guards hear it (0x80040990)
void Sm2_AlertBaddies(const CVector* pos, u32 range)
{
	CVector where = *pos;
	CBody* next;
	for (CBody* body = reinterpret_cast<CBody*>(G_BADDY_LIST); body; body = next)
	{
		next = static_cast<CBody*>(body->mNextItem);
		i32 dy = body->mPos.vy - pos->vy;
		if (!(body->mCBodyFlags & 0x200)
				|| Utils_CrapXZDist(*pos, body->mPos) >= range
				|| abs(dy) >= 0x190000)
			continue;
		SMessageData data;
		data.field_0 = 0;
		data.mNumParams = 0;
		data.mNumVects = 1;
		data.pVects[0] = reinterpret_cast<i32*>(&where);
		new CMessage(0, static_cast<CBaddy*>(body), 10, &data);
	}
}

// @Ok
void Sm2_FlickFromWeb(void* what, const u32* face)
{
	CItem* item = static_cast<CItem*>(what);
	if (!item || (item->mFlags & 1) || !face || !(face[3] & 0x2000000))
		return;
	CSwitch* pSwitch = Switch_GetCSwitchObjectFromItem(item);
	if (pSwitch && pSwitch->CanFlick() && !(pSwitch->mMode & 0x1C))
		pSwitch->Flick();
}

// The part of a shot both kinds share (0x80661AA0 and 0x806630AC).
class CSm2WebShot : public CNonRenderedBit
{
	public:
		CSm2WebShot(const CVector* from, const CSVector* aim, i32 damage);
		virtual ~CSm2WebShot(void);

	protected:
		// One frame of flight. 0 it goes on, 1 it is out of time, 2 it hit
		// somebody, 3 it hit a wall. normal is where the pieces fly to.
		i32 Fly(i32 hitKind, i32* ticks, CVector* normal);

	private:
		i32 mDamage;
		i32 mLife;
		u32 mClock;
		CItem* mWall;
		u32* mWallFace;
		CVector mWallNormal;
};

// @Ok
CSm2WebShot::CSm2WebShot(const CVector* from, const CSVector* aim, i32 damage)
{
	this->mDamage = G_MECHLIST_PLAYER
			? G_MECHLIST_PLAYER->GetDamageInflictedFromDifficulty(damage) : damage;
	this->mPos = *from;
	this->mClock = G_TIMER_RELATED;
	this->mLife = SHOT_LIFE;
	Utils_GetVecFromMagDir(&this->mVel, SHOT_SPEED, const_cast<CSVector*>(aim));

	G_LINE_INFO.StartCoords = this->mPos;
	G_LINE_INFO.EndCoords = this->mPos + this->mVel * SHOT_LIFE;
	M3dColij_InitLineInfo(&G_LINE_INFO);
	G_LINE_OF_SIGHT_CHECK = 1;
	M3dZone_LineToItem(&G_LINE_INFO, 0);
	G_LINE_OF_SIGHT_CHECK = 0;
	if (G_LINE_INFO.pItem)
	{
		this->mWall = G_LINE_INFO.pItem;
		this->mWallFace = G_LINE_INFO.pFace;
		this->mWallNormal.vx = G_LINE_INFO.Normal.vx;
		this->mWallNormal.vy = G_LINE_INFO.Normal.vy;
		this->mWallNormal.vz = G_LINE_INFO.Normal.vz;
		this->mLife = G_LINE_INFO.Distance / SHOT_SPEED;
		if (this->mLife > SHOT_LIFE)
			this->mLife = SHOT_LIFE;
	}
}

// @Ok
CSm2WebShot::~CSm2WebShot(void)
{
}

// @Ok
i32 CSm2WebShot::Fly(i32 hitKind, i32* ticks, CVector* normal)
{
	i32 passed = G_TIMER_RELATED - this->mClock;
	this->mClock = G_TIMER_RELATED;
	*ticks = passed;

	CVector before = this->mPos;
	this->mPos += this->mVel * passed;

	normal->vx = 0;
	normal->vy = -4096;
	normal->vz = 0;

	CBody* body = Utils_CheckObjectCollision(&before, &this->mPos,
			reinterpret_cast<CBody*>(G_BADDY_LIST), 0);
	if (body)
	{
		SHitInfo hit;
		hit.field_0 = 14;
		hit.field_4 = hitKind;
		hit.field_8 = static_cast<u16>(this->mDamage);
		hit.field_C = this->mVel >> 12;
		VectorNormal(reinterpret_cast<VECTOR*>(&hit.field_C), reinterpret_cast<VECTOR*>(&hit.field_C));
		hit.field_18 = 300;
		hit.field_1A = 12;
		body->Hit(&hit);
		return 2;
	}

	this->mAge = static_cast<i16>(this->mAge + passed);
	if (this->mAge < this->mLife)
		return 0;
	if (!this->mWall)
		return 1;
	Sm2_FlickFromWeb(this->mWall, this->mWallFace);
	*normal = this->mWallNormal;
	return 3;
}

const i32 NUM_ARCS = 3;

// Three small flashes around one point.
class CSm2TaserShot : public CSm2WebShot
{
	public:
		CSm2TaserShot(const CVector* from, const CSVector* aim, i32 damage);
		virtual ~CSm2TaserShot(void);
		virtual void Move(void);

	private:
		void Sparks(CVector* normal);

		CWibbly* mArcs[NUM_ARCS];
};

// @Bogus
static CWibbly* makeArc(i32 a, i32 b, i32 c, i32 d, i32 e, i32 f)
{
	CWibbly* arc = new CWibbly(0xF0, 0xF0, 0x10, 1, a, 0, b, c, c, 0xDC, d, e, f);
	// 0x8003A170: no bright core
	delete arc->field_48;
	arc->field_48 = 0;
	return arc;
}

// @Ok
// 0x80661AA0
CSm2TaserShot::CSm2TaserShot(const CVector* from, const CSVector* aim, i32 damage)
	: CSm2WebShot(from, aim, damage)
{
	for (i32 i = 0; i < NUM_ARCS; i++)
	{
		CVector offset = randomPos(0x1E000);
		CVector a = this->mPos + offset;
		CVector b = this->mPos - offset;
		this->mArcs[i] = makeArc(5, 100, 0x14, 100, 800, 0x93);
		this->mArcs[i]->mProtected = 1;
		this->mArcs[i]->SetEndPoints(&a, &b);
	}
	SFX_PlayPos(SFX_TASER_HIT, &this->mPos, 0);
}

// @Ok
// 0x80661E24
CSm2TaserShot::~CSm2TaserShot(void)
{
	for (i32 i = 0; i < NUM_ARCS; i++)
		delete this->mArcs[i];
}

// @Ok
// 0x80661ED0
void CSm2TaserShot::Move(void)
{
	i32 ticks;
	CVector normal;
	i32 result = this->Fly(SM2_HIT_TASER, &ticks, &normal);

	CVector way = this->mVel * ticks;
	for (i32 i = 0; i < NUM_ARCS; i++)
	{
		this->mArcs[i]->field_4C += way;
		this->mArcs[i]->field_58 += way;
	}
	if (!result)
		return;

	if (result == 2)
		SFX_PlayPos(SFX_TASER_HIT, &this->mPos, 0);
	this->Sparks(&normal);
	Sm2_AlertBaddies(&this->mPos, SHOT_NOISE);
	this->Die();
}

// @Ok
void CSm2TaserShot::Sparks(CVector* normal)
{
	CVector side;
	CVector up;
	Utils_CalcWallPerps(normal, &side, &up);

	CSVector cone(0x200, 0x1000, 0);
	Bit_SetSparkTrajectoryCone(&cone);
	Bit_SetSparkSize(2);
	Bit_SetSparkRGB(0xFA, 0xFA, 0x3C);
	Bit_SetSparkFadeRGB(7, 7, 1);
	G_TOTALBITUSAGE = 0;
	for (i32 i = 0; i < 20; i++)
	{
		i32 angle = Rnd(0x641) - 0x720;
		CVector along = (Cosine(angle) * side + Sine(angle) * up) >> 12;
		angle = Rnd(0x200);
		CVector way = (Sine(angle) * *normal + Cosine(angle) * along) >> 12;
		way *= Rnd(20) + 15;

		CVector zero;
		CSVector aim;
		Utils_CalcAim(&aim, &zero, &way);
		Bit_SetSparkTrajectory(&aim);
		new CSpark(this->mPos, way.Length(), 0x1000, 0x20);
	}
	G_TOTALBITUSAGE = 1;
}

// guess, by eye
const f32 BOX_FORWARD = 64.0f;

// The six sides of a box as additive light (0x806628A0 and 0x806626F4).
// Corner i has its x, y and z side in bit 2, 1 and 0.
// @Ok
static void drawIceBox(const CVector* corners)
{
	static const u8 sides[6][4] =
	{
		{ 1, 0, 3, 2 }, { 4, 5, 6, 7 }, { 0, 4, 2, 6 },
		{ 5, 1, 7, 3 }, { 5, 4, 1, 0 }, { 3, 2, 7, 6 },
	};
	f32 x[8];
	f32 y[8];
	f32 iz[8];
	for (i32 i = 0; i < 8; i++)
	{
		f32 in[4] = { corners[i].vx / 4096.0f, corners[i].vy / 4096.0f, corners[i].vz / 4096.0f, 1.0f };
		f32 out[4];
		Algebra_Transform4(out, in);
		// behind the camera
		if (out[3] < 1.0f)
			return;
		iz[i] = 1.0f / out[3];
		x[i] = out[0] * iz[i];
		y[i] = out[1] * iz[i];
		// parts of a body are drawn closer than they are, and the PS1 sorts
		// the whole box at once: bring it in front of what is inside
		if (out[3] > 2.0f * BOX_FORWARD)
			iz[i] = 1.0f / (out[3] - BOX_FORWARD);
	}

	PCGfx_UseTexture(1, DCGfx_BlendingMode_2);
	for (i32 s = 0; s < 6; s++)
	{
		const u8* c = sides[s];
		// 1E1E40 or AAAAC0 on the screen, the renderer adds 1E to each
		// a picture in between must not use up random numbers
		u32 colour = Interp_Half() || Rnd(15) ? 0xFF000022 : 0xFF8C8CA2;
		// the PS1 shows both sides of every face
		for (i32 back = 0; back < 2; back++)
		{
			const i32 b = c[back ? 2 : 1];
			const i32 d = c[back ? 1 : 2];
			PCGfx_DrawQPoly3D(
					x[c[0]], y[c[0]], iz[c[0]], 0.0f, 0.0f, colour,
					x[b], y[b], iz[b], 0.0f, 0.0f, colour,
					x[d], y[d], iz[d], 0.0f, 0.0f, colour,
					x[c[3]], y[c[3]], iz[c[3]], 0.0f, 0.0f, colour);
		}
	}
}

// The camera of this frame, like the lists in bit.cpp
// @Bogus
static void useCamera(void)
{
	f32* to = reinterpret_cast<f32*>(0x0056E668);
	const f32* from = reinterpret_cast<const f32*>(0x0056E6F8);
	for (i32 i = 0; i < 16; i++)
		to[i] = from[i];
}

// The turning cube of an ice shot.
class CSm2IceCube : public CSpecialDisplay
{
	public:
		CSm2IceCube(i32 spin);
		virtual ~CSm2IceCube(void);
		virtual void Display(void);
		void Turn(i32 ticks);

	private:
		i32 mTurn;
		i32 mSpin;
};

// @Ok
// 0x8066365C
CSm2IceCube::CSm2IceCube(i32 spin)
{
	this->mTurn = 0;
	this->mSpin = spin;
	this->mProtected = 1;
}

// @Ok
CSm2IceCube::~CSm2IceCube(void)
{
}

// @Ok
void CSm2IceCube::Turn(i32 ticks)
{
	this->mTurn = (this->mTurn + this->mSpin * ticks) & 0xFFF;
}

// @Ok
// 0x806636F8
void CSm2IceCube::Display(void)
{
	const i32 half = 15;
	i32 c = Cosine(this->mTurn);
	i32 s = Sine(this->mTurn);
	CVector corners[8];
	for (i32 i = 0; i < 8; i++)
	{
		i32 y = i & 2 ? half : -half;
		i32 z = i & 1 ? half : -half;
		corners[i].vx = this->mPos.vx + ((i & 4 ? half : -half) << 12);
		corners[i].vy = this->mPos.vy + y * c - z * s;
		corners[i].vz = this->mPos.vz + y * s + z * c;
	}
	useCamera();
	drawIceBox(corners);
}

class CSm2IceShot : public CSm2WebShot
{
	public:
		CSm2IceShot(const CVector* from, const CSVector* aim, i32 damage);
		virtual ~CSm2IceShot(void);
		virtual void Move(void);

	private:
		CSm2IceCube* mCube;
};

// @Ok
// 0x806630AC
CSm2IceShot::CSm2IceShot(const CVector* from, const CSVector* aim, i32 damage)
	: CSm2WebShot(from, aim, damage)
{
	this->mCube = new CSm2IceCube(0x96);
	this->mCube->mPos = this->mPos;
}

// @Ok
// 0x806632D0
CSm2IceShot::~CSm2IceShot(void)
{
	delete this->mCube;
}

// @Ok
// 0x8066334C
void CSm2IceShot::Move(void)
{
	i32 ticks;
	CVector normal;
	i32 result = this->Fly(SM2_HIT_ICE, &ticks, &normal);
	this->mCube->mPos = this->mPos;
	this->mCube->Turn(ticks);
	if (!result)
		return;

	breakIce(10, &this->mPos, &normal);
	SFX_PlayPos(SFX_ICE_BREAK, &this->mPos, 0);
	Sm2_AlertBaddies(&this->mPos, SHOT_NOISE);
	this->Die();
}

// The fire ball of the first game, the guards hear it here.
class CSm2FireShot : public CFlamingImpactWeb
{
	public:
		CSm2FireShot(CVector* from, CSVector* aim, i32 damage);
		virtual void Move(void);
};

// @Ok
// 0x80660B24
CSm2FireShot::CSm2FireShot(CVector* from, CSVector* aim, i32 damage)
	: CFlamingImpactWeb(from, aim, damage)
{
}

// @Ok
// 0x80660B94
void CSm2FireShot::Move(void)
{
	CFlamingImpactWeb::Move();
	if (this->mDead)
		Sm2_AlertBaddies(&this->mPos, SHOT_NOISE);
}

// @Ok
// 0x8066009C, 0x806601D4 and 0x80660374
void Sm2_ShootSpecWeb(i32 type, const CVector* from, const CSVector* aim, i32 damage)
{
	if (type == SM2_WEB_FIRE)
	{
		CVector pos = *from;
		CSVector angles = *aim;
		if (G_MECHLIST_PLAYER)
			damage = G_MECHLIST_PLAYER->GetDamageInflictedFromDifficulty(damage);
		new CSm2FireShot(&pos, &angles, damage);
	}
	else if (type == SM2_WEB_TASER)
		new CSm2TaserShot(from, aim, damage);
	else if (type == SM2_WEB_ICE)
		new CSm2IceShot(from, aim, damage);
}

// @Ok
// 0x8066011C, 0x80660254 and 0x806603F4
void Sm2_SpecWebSparkle(i32 type, const CVector* pos)
{
	if (type == SM2_WEB_FIRE)
	{
		(new CEmber(pos, 0x100))->SetTexture(0x28001F00);
		return;
	}
	if (type == SM2_WEB_ICE)
	{
		CVector zero;
		breakIce(1, pos, &zero);
		return;
	}
	if (type != SM2_WEB_TASER)
		return;
	CVector at = *pos;
	CSVector cone(0x400, static_cast<i16>(0xF000), 0x400);
	Bit_SetSparkTrajectoryCone(&cone);
	Bit_SetSparkSize(2);
	Bit_SetSparkRGB(0xF7, 0xF8, 0);
	Bit_SetSparkFadeRGB(2, 2, 0);
	G_TOTALBITUSAGE = 0;
	for (i32 i = 0; i < 2; i++)
		new CSpark(at, 0x10, 0x2000, 0x18);
	G_TOTALBITUSAGE = 1;
}

const i32 CHUNK_GAP = 0x5A;
const i32 CHUNK_GROW = 12;

// A piece of the ice on a line of web (0x80663C48).
// 0x80664E00. The PS1 game writes it over the light that all objects share.
static SLight gIceLight =
{
	{ { -2430, -2228, -2430 }, { 2509, -2896, 1447 }, { -648, -3711, -1607 } },
	0,
	{ { 3200, 1040, 2048 }, { 2720, 1600, 1920 }, { 2400, 2560, 2048 } },
	0,
	{ 100, 100, 1200 }
};

class CSm2IceChunk : public CBody
{
	public:
		CSm2IceChunk(i32 region, i32 delay);
		virtual ~CSm2IceChunk(void);
		virtual void AI(void);

		// The line it belongs to is gone.
		void Fall(i32 delay);

		CSm2IceChunk* mNextChunk;
		CVector mOffset;
		// A chunk that runs along the line starts again at mFrom after this
		// distance. 0 for one that stays.
		CVector mFrom;
		i32 mRun;

	private:
		i32 mDelay;
		i32 mBreak;
		i32 mFalling;
		u32 mClock;
};

// @Ok
CSm2IceChunk::CSm2IceChunk(i32 region, i32 delay)
{
	this->mRegion = static_cast<u8>(region);
	this->mModel = 0;
	this->mDelay = delay;
	this->mClock = G_TIMER_RELATED;
	this->mpLight = &gIceLight;
	// 1 hidden, 0x200 has a scale
	this->mFlags |= 0x200;
	if (delay > 0)
		this->mFlags |= 1;
	this->AttachTo(&MiscList);
}

// @Ok
CSm2IceChunk::~CSm2IceChunk(void)
{
	this->DeleteFrom(&MiscList);
}

// @Ok
void CSm2IceChunk::Fall(i32 delay)
{
	this->mNextChunk = 0;
	this->mFalling = 1;
	this->mBreak = delay;
	this->mVel.vx = 0;
	this->mVel.vy = 0;
	this->mVel.vz = 0;
	this->mRun = 0;
}

// @Ok
// 0x80663F58
void CSm2IceChunk::AI(void)
{
	i32 ticks = G_TIMER_RELATED - this->mClock;
	this->mClock = G_TIMER_RELATED;

	if (this->mRun)
	{
		this->mPos += this->mVel * ticks;
		if (static_cast<i32>(Utils_CrapDist(this->mPos, this->mFrom)) > this->mRun)
			this->mPos = this->mFrom;
	}

	if (this->mDelay > 0)
	{
		this->mDelay -= ticks;
		if (this->mDelay <= 0)
			this->mFlags &= ~1;
	}

	if (!this->mFalling)
		return;
	this->mVel.vy += 0x800;
	this->mPos += this->mVel * ticks;
	this->mBreak -= ticks;
	if (this->mBreak > 0)
		return;
	CVector zero;
	breakIce(2, &this->mPos, &zero);
	if (Rnd(10) == 0)
		SFX_PlayPos(SFX_ICE_BREAK, &this->mPos, 0);
	this->Die();
}

// What a line of special web shows besides the web. It watches the line and
// goes away with it (0x80028374 and the taser branch of CKnottedWeb::Move).
class CSm2LineEffect : public CNonRenderedBit
{
	public:
		CSm2LineEffect(CKnottedWeb* web, i32 type);
		virtual ~CSm2LineEffect(void);
		virtual void Move(void);

	private:
		void Freeze(const CVector* hand, const CVector* target);
		void PlaceChunks(const CVector* hand, const CVector* target);

		SHandle mWeb;
		i32 mKind;
		CWibbly* mArc;
		u32 mSound;
		CSm2IceChunk* mChunks;
		i32 mNumChunks;
		i32 mGrow;
		u32 mClock;
};

// @Bogus
static void lineEnds(const CKnottedWeb* web, CVector* start, CVector* end)
{
	*start = web->mStart;
	*end = web->mSegs[web->mNumSegs - 1].End;
}

// @Ok
CSm2LineEffect::CSm2LineEffect(CKnottedWeb* web, i32 type)
{
	this->mWeb = Mem_MakeHandle(web);
	this->mKind = type;
	this->mClock = G_TIMER_RELATED;
	CVector start;
	CVector end;
	lineEnds(web, &start, &end);
	if (type == SM2_WEB_TASER)
	{
		this->mArc = makeArc(8, 0x32, 0x28, 0x3C, 800, 0x93);
		this->mArc->mProtected = 1;
		this->mArc->SetEndPoints(&start, &end);
		this->mSound = SFX_Play(SFX_TASER_LOOP, 0x2000, 0);
	}
	else
	{
		this->mSound = SFX_Play(SFX_ICE_LOOP, 0x2000, 0);
		this->Freeze(&end, &start);
	}
}

// @Ok
CSm2LineEffect::~CSm2LineEffect(void)
{
	if (this->mSound)
		SFX_Stop(this->mSound);
	delete this->mArc;
	// 0x80663A30
	i32 delay = this->mNumChunks;
	while (this->mChunks)
	{
		CSm2IceChunk* chunk = this->mChunks;
		this->mChunks = chunk->mNextChunk;
		chunk->Fall(delay--);
	}
}

// @Ok
// 0x80663820. The line goes from the hand (end) to what it hit (start), the
// chunks run from the hand to there.
void CSm2LineEffect::Freeze(const CVector* hand, const CVector* target)
{
	i32 region = Spool_FindRegion("icechunk");
	if (region < 0 || !G_PSXREGION[region].ppModels)
		return;
	i32 pairs = static_cast<i32>(Utils_Dist(*hand, *target)) / CHUNK_GAP;
	this->mNumChunks = pairs * 2;
	this->mGrow = CHUNK_GROW;
	for (i32 i = 0; i < pairs; i++)
	{
		CSm2IceChunk* big = new CSm2IceChunk(region, at(CHUNK_GROW, i, pairs * 2));
		big->mScale.vx = 0x100;
		big->mScale.vy = 0x100;
		big->mScale.vz = 0x200;
		big->mNextChunk = this->mChunks;

		CSm2IceChunk* small = new CSm2IceChunk(region, 0);
		small->mOffset.vx = (Rnd(0x10) - 8) << 12;
		small->mOffset.vy = (Rnd(0x10) - 8) << 12;
		small->mOffset.vz = (Rnd(0x10) - 8) << 12;
		small->mScale.vx = 0xB0;
		small->mScale.vy = 0xB0;
		small->mScale.vz = static_cast<i16>(Rnd(0x80));
		small->mNextChunk = big;
		this->mChunks = small;
	}
	this->PlaceChunks(hand, target);
}

// @Ok
// 0x80663ACC, 0x80663E14, 0x80663DCC
void CSm2LineEffect::PlaceChunks(const CVector* hand, const CVector* target)
{
	CVector from = *hand;
	CVector to = *target;
	CSVector aim;
	Utils_CalcAim(&aim, &from, &to);
	CVector way = to - from;
	i32 length = way.Length();
	if (!length)
		return;
	way /= length;

	i32 place = this->mNumChunks / 2 - 1;
	for (CSm2IceChunk* chunk = this->mChunks; chunk; place--)
	{
		CVector pos = from + way * (place * CHUNK_GAP);
		// the small one stays at its place
		chunk->mPos = pos + chunk->mOffset;
		chunk->mAngles = aim;
		chunk = chunk->mNextChunk;
		if (!chunk)
			break;
		// the big one runs along the line
		chunk->mAngles = aim;
		if (!chunk->mRun)
			chunk->mPos = pos;
		chunk->mFrom = from;
		chunk->mVel = (to - from) / 0x20;
		chunk->mRun = Utils_CrapDist(from, to);
		chunk = chunk->mNextChunk;
	}
}

// @Bogus
static void tintLine(CKnottedWeb* web, u8 r, u8 g, u8 b)
{
	for (i32 i = 0; i < web->mNumSegs; i++)
	{
		web->mpExtraSegs[i].mpBit->SetTint(r, g, b);
		web->mSegs[i].r = r;
		web->mSegs[i].g = g;
		web->mSegs[i].b = b;
	}
	web->mStartR = r;
	web->mStartG = g;
	web->mStartB = b;
}

// @Ok
void CSm2LineEffect::Move(void)
{
	CKnottedWeb* web = static_cast<CKnottedWeb*>(Mem_RecoverPointer(&this->mWeb));
	if (!web || web->mDead || !web->mNumSegs)
	{
		this->Die();
		return;
	}
	CVector start;
	CVector end;
	lineEnds(web, &start, &end);

	if (this->mKind == SM2_WEB_TASER)
	{
		this->mArc->SetEndPoints(&start, &end);
		tintLine(web, 0xC8, 0xC8, 0x8C);
		return;
	}

	tintLine(web, 0x8C, 0x8C, 0xC8);
	web->mpInnerLine->mNumSegs = 0;
	i32 ticks = G_TIMER_RELATED - this->mClock;
	this->mClock = G_TIMER_RELATED;
	if (this->mGrow > 0)
	{
		this->PlaceChunks(&end, &start);
		this->mGrow -= ticks;
	}
	CVector way = end - start;
	for (i32 i = 0; i < 2; i++)
	{
		CVector pos = start + ((way * Rnd(256)) >> 8);
		Sm2_SpecWebSparkle(SM2_WEB_ICE, &pos);
	}
}

// @Ok
void Sm2_SpecWebLine(CKnottedWeb* web, i32 type)
{
	if (web && Sm2_IsSpecWeb(type))
		new CSm2LineEffect(web, type);
}

// The electric look of an enemy. The class of the first game uses the
// pictures of the Rhino and always the same colour.
class CSm2Electrify : public CElectrify
{
	public:
		CSm2Electrify(CSuper* body);
		virtual ~CSm2Electrify(void);
		virtual void Move(void);
		void SetStrength(i32 faces);
};

// @Ok
CSm2Electrify::CSm2Electrify(CSuper* body)
	: CElectrify(body, 1)
{
	this->SetTexture(0xFDBD4D91);
	this->SetRGB(0x80, 0x80, 0);
	this->mProtected = 1;
}

// @Ok
CSm2Electrify::~CSm2Electrify(void)
{
}

// @Ok
// 0x80013434
void CSm2Electrify::SetStrength(i32 faces)
{
	if (faces == this->field_3C)
		return;
	Mem_Delete(this->pTextures);
	Mem_Delete(this->field_44);
	Mem_Delete(this->pColours);
	this->SetNumFaces(faces);
	this->SetTexture(0xFDBD4D91);
	this->SetWidth(0x19);
	this->SetRGB(0x80, 0x80, 0);
	this->SetSemiTransparent();
	this->ChooseRandomPositions(0, 1);
}

// @Ok
// 0x80013838
void CSm2Electrify::Move(void)
{
	static const u32 bolts[3] = { 0xFDBD4D91, 0xD9ADD09B, 0x1C97AA9A };
	CSuper* body = static_cast<CSuper*>(Mem_RecoverPointer(reinterpret_cast<SHandle*>(&this->field_5C)));
	if (!body)
		return;
	M3d_BuildTransform(body);
	if (this->mAge & 1)
		for (i32 i = 0; i < this->field_3C; i++)
			this->SetTexturei(i, bolts[Rnd(3)]);
	this->mAge++;
	if (body->mType == 50)
		this->ChooseRandomPositions(0, 1);
	else
		this->ChooseRandomPositions(this->mAge & 3, 4);
}

// The web classes of the PS1 module have their own tables of functions. Our
// CTrapWebEffect has plain functions, so web.cpp asks here when field_418 is
// one of the new kinds. The number of strands stays in field_44->mNumSegs,
// that is where the enemies look for it.
class CSm2SpecTrap : public CTrapWebEffect
{
	public:
		CSm2SpecTrap(CSuper* body, i32 slot, i32 type);
		virtual ~CSm2SpecTrap(void);
		virtual void AddStrand(void) = 0;
		virtual void Break(void) = 0;

	protected:
		CSuper* Owner(void);
		void Count(void);
		void ForgetOwner(CSuper* body);

		i32 mStrands;
};

const i32 MAX_STRANDS = 80;

// @Ok
CSm2SpecTrap::CSm2SpecTrap(CSuper* body, i32 slot, i32 type)
	: CTrapWebEffect(body, slot)
{
	this->field_418 = static_cast<u8>(type);
	this->mStrands = 0;
}

// @Ok
CSm2SpecTrap::~CSm2SpecTrap(void)
{
	// the lines of this web are not drawn
}

// @Ok
CSuper* CSm2SpecTrap::Owner(void)
{
	return static_cast<CSuper*>(Mem_RecoverPointer(&this->field_3C));
}

// @Ok
void CSm2SpecTrap::Count(void)
{
	this->mStrands++;
	CGPolyLine* line = this->field_44;
	if (line->mNumSegs >= MAX_STRANDS)
		return;
	// one more black, additive piece without a length
	CSuper* body = this->Owner();
	if (body)
	{
		line->mStart = body->mPos;
		line->mSegs[line->mNumSegs].End = body->mPos;
	}
	line->mSegs[line->mNumSegs].r = 0;
	line->mSegs[line->mNumSegs].g = 0;
	line->mSegs[line->mNumSegs].b = 0;
	line->mNumSegs++;
}

// @Ok
void CSm2SpecTrap::ForgetOwner(CSuper* body)
{
	if (this->mType == 0)
		body->field_104 = Mem_MakeHandle(0);
	else
		body->field_10C = Mem_MakeHandle(0);
}

class CSm2TaserTrap : public CSm2SpecTrap
{
	public:
		CSm2TaserTrap(CSuper* body, i32 slot);
		virtual ~CSm2TaserTrap(void);
		virtual void Move(void);
		virtual void AddStrand(void);
		virtual void Break(void);

	private:
		void Jump(CSuper* body);
		void StopJump(void);

		CSm2Electrify* mShock;
		SHandle mJump;
		i32 mJumpTime;
		u32 mClock;
};

// @Ok
// 0x80661578. Two shocks do not fit on one body.
CSm2TaserTrap::CSm2TaserTrap(CSuper* body, i32 slot)
	: CSm2SpecTrap(body, slot, SM2_WEB_TASER)
{
	if (!Mem_RecoverPointer(&body->field_114))
		this->mShock = new CSm2Electrify(body);
	this->mClock = G_TIMER_RELATED;
}

// @Ok
// 0x806615F8
CSm2TaserTrap::~CSm2TaserTrap(void)
{
	delete this->mShock;
	this->StopJump();
	CSuper* body = this->Owner();
	if (body)
		body->mFlags &= ~0x400;
}

// @Ok
void CSm2TaserTrap::StopJump(void)
{
	CBit* jump = static_cast<CBit*>(Mem_RecoverPointer(&this->mJump));
	if (jump)
		jump->Die();
	this->mJump = Mem_MakeHandle(0);
	this->mJumpTime = 0;
}

// @Ok
// 0x806616D0
void CSm2TaserTrap::AddStrand(void)
{
	this->Count();
	i32 faces = this->mStrands / 2 + 1;
	if (this->mShock)
		this->mShock->SetStrength(faces > 0x20 ? 0x20 : faces);
	CSuper* body = this->Owner();
	if (body && !this->mJumpTime && Rnd(0x96) == 0)
		this->Jump(body);
}

// @Ok
// The current jumps to an enemy close by. On PS1 it also jumps to those who
// say no to webs, which leaves the web on them for ever.
void CSm2TaserTrap::Jump(CSuper* body)
{
	CBaddy* closest = 0;
	i32 distance = 900;
	for (CBody* p = reinterpret_cast<CBody*>(G_BADDY_LIST); p; p = static_cast<CBody*>(p->mNextItem))
	{
		if (p == body || !(p->mFlags & 2))
			continue;
		CBaddy* other = static_cast<CBaddy*>(p);
		i32 d = Utils_CrapDist(p->mPos, body->mPos);
		if (d >= distance || Mem_RecoverPointer(&other->field_114) || Mem_RecoverPointer(&other->field_104))
			continue;
		closest = other;
		distance = d;
	}
	if (!closest || !closest->TrapWeb())
		return;

	CTrapWebEffect* trap = Sm2_MakeSpecTrap(closest, 0, SM2_WEB_TASER);
	for (i32 i = this->mStrands * 3 / 4; i > 0; i--)
		trap->AddAnotherStrand();

	CWibbly* arc = new CWibbly(0xF0, 0xF0, 0x10, 1, 5, 0, 0x4B, 0x28, 0x28, 0xDC, 0x3C, 800, 0x93);
	arc->SetEndPoints(&body->mPos, &closest->mPos);
	this->mJump = Mem_MakeHandle(arc);
	this->mJumpTime = 15;
}

// @Ok
// 0x8066190C
void CSm2TaserTrap::Move(void)
{
	if (this->mShock)
		this->mShock->Move();
	i32 ticks = G_TIMER_RELATED - this->mClock;
	this->mClock = G_TIMER_RELATED;
	if (this->mJumpTime)
	{
		this->mJumpTime -= ticks;
		if (this->mJumpTime <= 0)
			this->StopJump();
	}
	CSuper* body = this->Owner();
	if (!body)
	{
		this->Die();
		return;
	}
	i32 light = Rnd(100) + 0x32;
	body->mFlags |= 0x400;
	body->mRGB = light << 8 | light | 0x320000;
}

// @Ok
// 0x80661A00
void CSm2TaserTrap::Break(void)
{
	CSuper* body = this->Owner();
	if (body)
		this->ForgetOwner(body);
	this->Die();
}

// CSuper::mExtraFlags: the pose does not go on (0x8003F5A8)
const u32 EXTRA_FROZEN = 0x10;

// The boxes of ice around the parts of a body.
class CSm2IceBoxes : public CSpecialDisplay
{
	public:
		CSm2IceBoxes(CSuper* body);
		virtual ~CSm2IceBoxes(void);
		virtual void Display(void);

		i32 mShown;

	private:
		SHandle mBody;
};

// @Ok
CSm2IceBoxes::CSm2IceBoxes(CSuper* body)
{
	this->mBody = Mem_MakeHandle(body);
	this->mShown = 0;
	this->mProtected = 1;
}

// @Ok
CSm2IceBoxes::~CSm2IceBoxes(void)
{
}

// @Ok
// 0x80662C3C
void CSm2IceBoxes::Display(void)
{
	CSuper* body = static_cast<CSuper*>(Mem_RecoverPointer(&this->mBody));
	if (!body)
		return;
	useCamera();
	SModel** models = G_PSXREGION[body->mRegion].ppModels;
	for (i32 part = 1; part < this->mShown; part++)
	{
		// a high and a low value for x, y and z
		const i16* box = reinterpret_cast<const i16*>(&models[part]->Box);
		CVector corners[8];
		for (i32 i = 0; i < 8; i++)
		{
			SHook hook;
			// a hook counts in sixteenths, the box in whole units
			hook.Part.vx = static_cast<i16>(box[i & 4 ? 0 : 1] * 16);
			hook.Part.vy = static_cast<i16>(box[i & 2 ? 2 : 3] * 16);
			hook.Part.vz = static_cast<i16>(box[i & 1 ? 4 : 5] * 16);
			hook.Offset = static_cast<i16>(part);
			VECTOR pos;
			M3dUtils_GetDynamicHookPosition(&pos, body, &hook);
			corners[i].vx = pos.vx;
			corners[i].vy = pos.vy;
			corners[i].vz = pos.vz;
		}
		drawIceBox(corners);
	}
}

class CSm2IceTrap : public CSm2SpecTrap
{
	public:
		CSm2IceTrap(CSuper* body, i32 slot);
		virtual ~CSm2IceTrap(void);
		virtual void Move(void);
		virtual void AddStrand(void);
		virtual void Break(void);

	private:
		CSm2IceBoxes* mBoxes;
		i32 mNumParts;
};

// @Ok
// 0x80662418
CSm2IceTrap::CSm2IceTrap(CSuper* body, i32 slot)
	: CSm2SpecTrap(body, slot, SM2_WEB_ICE)
{
	this->mNumParts = G_PSXREGION[body->mRegion].NumParts;
	this->mBoxes = new CSm2IceBoxes(body);
}

// @Ok
CSm2IceTrap::~CSm2IceTrap(void)
{
	delete this->mBoxes;
	CSuper* body = this->Owner();
	if (body)
		body->mExtraFlags &= ~EXTRA_FROZEN;
}

// @Ok
// 0x80664970
void CSm2IceTrap::Move(void)
{
	if (!this->Owner())
		this->Die();
}

// @Ok
// 0x806624D4
void CSm2IceTrap::AddStrand(void)
{
	CSuper* body = this->Owner();
	if (body)
		body->mExtraFlags |= EXTRA_FROZEN;
	this->Count();
	if (this->mStrands < this->mNumParts)
	{
		i32 shown = this->mStrands / 2 + 2;
		this->mBoxes->mShown = shown > this->mNumParts ? this->mNumParts : shown;
	}
}

// @Ok
// 0x80662544
void CSm2IceTrap::Break(void)
{
	CSuper* body = this->Owner();
	if (body)
	{
		this->ForgetOwner(body);
		for (i32 part = 1; part < this->mNumParts; part++)
		{
			CVector pos;
			Sm2_HookPosition(&pos, body, part);
			CVector way = randomPos(0x800);
			breakIce(3, &pos, &way);
		}
		SFX_PlayPos(SFX_ICE_BREAK, &body->mPos, 0);
		body->mExtraFlags &= ~EXTRA_FROZEN;
	}
	this->Die();
}

// @Ok
// 0x80660324 and 0x8066046C
CTrapWebEffect* Sm2_MakeSpecTrap(CSuper* body, i32 slot, i32 type)
{
	if (type == SM2_WEB_ICE)
		return new CSm2IceTrap(body, slot);
	return new CSm2TaserTrap(body, slot);
}

// @Ok
i32 Sm2_TrapKind(CSuper* body)
{
	CTrapWebEffect* trap = static_cast<CTrapWebEffect*>(Mem_RecoverPointer(&body->field_104));
	return trap ? trap->field_418 : -1;
}

// @Ok
void Sm2_SpecTrapStrand(CTrapWebEffect* trap)
{
	static_cast<CSm2SpecTrap*>(trap)->AddStrand();
}

// @Ok
void Sm2_SpecTrapBurst(CTrapWebEffect* trap)
{
	static_cast<CSm2SpecTrap*>(trap)->Break();
}

static i32 gAntidotes;
const i32 MAX_ANTIDOTES = 3;

// @Ok
i32 Sm2_AntidoteCount(void)
{
	return gAntidotes;
}

// @Ok
void Sm2_ResetAntidote(void)
{
	gAntidotes = 0;
}

// @Ok
// 0x800218F8, types 19 to 21
i32 Sm2_TakeSpecWeb(CPlayer* player, i32 type, i32 amount)
{
	if (type != 21)
	{
		player->mWebbing = 0x1000;
		player->field_5E8 = static_cast<char>(type - 17);
		player->field_5D0++;
		return 1;
	}
	if (gAntidotes >= MAX_ANTIDOTES)
		return 0;
	gAntidotes += amount;
	if (gAntidotes > MAX_ANTIDOTES)
		gAntidotes = MAX_ANTIDOTES;
	return 1;
}

const i32 BEAM_REACH = 5000;
const i32 BEAM_LENGTH = 0xFA;
const i32 BEAM_SPEED = 0x96;
const i32 BEAM_HALF_WIDTH = 0x14;

// The antidote: a purple streak from the hand (0x8066411C).
class CSm2Antidote : public CQuadBit
{
	public:
		CSm2Antidote(const CVector* from, const CVector* to);
		virtual ~CSm2Antidote(void);
		virtual void Move(void);

	private:
		CVector Along(i32 distance);
		void Place(void);

		CVector mFrom;
		CVector mWay;
		i32 mHead;
		i32 mTail;
		i32 mReach;
};

// @Ok
CSm2Antidote::CSm2Antidote(const CVector* from, const CVector* to)
{
	this->SetTexture(0x4D8A7446);
	this->SetSemiTransparent();
	this->SetTint(100, 0, 100);
	this->mFrom = *from;
	CVector way = *to - *from;
	i32 length = way.Length();
	if (!length)
	{
		this->Die();
		return;
	}
	this->mWay = way / length;

	CVector end = *from + BEAM_REACH * this->mWay;
	G_LINE_INFO.StartCoords = *from;
	G_LINE_INFO.EndCoords = end;
	M3dColij_InitLineInfo(&G_LINE_INFO);
	G_LINE_OF_SIGHT_CHECK = 1;
	M3dZone_LineToItem(&G_LINE_INFO, 0);
	G_LINE_OF_SIGHT_CHECK = 0;
	if (G_LINE_INFO.pItem)
		end = G_LINE_INFO.Position;
	way = end - *from;
	this->mReach = way.Length();
	if (!this->mReach)
	{
		this->Die();
		return;
	}
	this->mHead = -Rnd(200);
	this->mTail = this->mHead - BEAM_LENGTH;
	this->Place();
	this->mType = 0x16;
}

// @Ok
CSm2Antidote::~CSm2Antidote(void)
{
}

// @Ok
CVector CSm2Antidote::Along(i32 distance)
{
	if (distance < 0)
		distance = 0;
	if (distance > this->mReach)
		distance = this->mReach;
	return this->mFrom + distance * this->mWay;
}

// @Ok
// 0x80664538
void CSm2Antidote::Place(void)
{
	this->mPos = this->Along(this->mTail);
	this->mPosC = this->Along(this->mHead);
	CVector side;
	Utils_CalcUnitFacingCamera(&this->mPos, &this->mPosC, &side);
	side *= BEAM_HALF_WIDTH;
	this->mPosB = this->mPos + side;
	this->mPosD = this->mPosC + side;
}

// @Ok
// 0x80664620
void CSm2Antidote::Move(void)
{
	if (this->mDead)
		return;
	this->mHead += BEAM_SPEED;
	this->mTail += BEAM_SPEED;
	this->Place();

	CVector where;
	CBody* body = M3dColij_LineToSphere(&this->mPos, &this->mPosC, &where,
			reinterpret_cast<CBody*>(G_BADDY_LIST), 0, 0x1000);
	if (!body)
	{
		if (this->mTail > this->mReach)
			this->Die();
		return;
	}
	SHitInfo hit;
	hit.field_0 = 6;
	hit.field_4 = SM2_HIT_ANTIDOTE;
	hit.field_8 = 0;
	body->Hit(&hit);
	CGlowFlash* flash = new CGlowFlash(&where, 5, 0xFF, 0xFF, 0xFF, 0, 100, 0, 100, 0,
			9, 0, 1, 0xC, 0x28, 6, 0x14, 1, 1);
	flash->mAngle = static_cast<i16>(Rnd(0x1000));
	this->Die();
}

// @Ok
// The antidote part of state 0x4000 of CPlayer::AI (0x80045C0C)
void Sm2_AntidoteShot(CPlayer* player)
{
	if (player->mAnimFinished)
	{
		player->PlaySingleAnim(player->mAnim == 0x104 ? 0x105 : 0xFB, 0, -1);
		return;
	}
	if (player->field_552 || player->mFrame <= 4)
		return;

	CVector target;
	if (player->field_8EA)
		target = player->field_DC0;
	else if (player->field_DCC)
		target = player->field_DCC->mPos;
	else
	{
		CVector chest;
		M3dUtils_GetHookPosition(reinterpret_cast<VECTOR*>(&chest), player, 2);
		target = chest - player->field_C6C * 0x800;
	}
	CVector hand;
	M3dUtils_GetHookPosition(reinterpret_cast<VECTOR*>(&hand), player, 0);
	new CSm2Antidote(&hand, &target);
	player->field_552 = 1;
	gAntidotes--;
}

static u32 gDomeSound;

// @Ok
void Sm2_TaserDomeSound(i32 on)
{
	if (gDomeSound)
		SFX_Stop(gDomeSound);
	gDomeSound = on ? SFX_Play(SFX_TASER_LOOP, 0x2000, 0) : 0;
}

// @Ok
i32 Sm2_AnimateSpecWeb(i32 ring)
{
	if (!PLAT_IS_SM2)
		return 0;
	static const char* const names[2][2] = { { "tzrdome", "tzrring" }, { "frzdome", "frzring" } };
	i32 type = G_MECHLIST_PLAYER ? G_MECHLIST_PLAYER->field_5E8 : 0;
	i32 dome = Sm2_IsSpecWeb(type) && G_NUM_DOMES;
	for (i32 i = 0; i < 2; i++)
	{
		i32 kind = SM2_WEB_TASER + i;
		for (i32 part = 0; part < 2; part++)
		{
			if (part ? ring != kind : !(dome && type == kind))
				continue;
			i32 region = Spool_FindRegion(names[i][part]);
			if (region < 0)
				continue;
			M3d_PreprocessWibblyTextures(region);
			M3d_PreprocessPulsingColours(region);
		}
	}
	return Sm2_IsSpecWeb(ring);
}
