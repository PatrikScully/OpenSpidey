// The special webs of Enter Electro. On the PS1 they are the module
// specweb.rel (0x80660000).
#include "sm2_specweb.h"

#include <cmath>

#include "game_id.h"
#include "../src/algebra.h"
#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/bit2.h"
#include "../src/effects.h"
#include "../src/exp.h"
#include "../src/m3dcolij.h"
#include "../src/m3dutils.h"
#include "../src/m3dzone.h"
#include "../src/message.h"
#include "../src/ob.h"
#include "../src/PCGfx.h"
#include "../src/ps2funcs.h"
#include "../src/ps2lowsfx.h"
#include "../src/shatter.h"
#include "../src/simby.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/switch.h"
#include "../src/utils.h"
#include "../src/web.h"

const u32 FLAME_TEXTURE = 0x28001F00, TASER_TEXTURE = 0xFDBD4D91, DART_TEXTURE = 0x4D8A7446;
const i32 SHOT_SPEED = 0x20, SHOT_TICKS = 0x78;
const u32 ALERT_RADIUS = 0x6A4;
const u32 SFX_TASER = 0x8284, SFX_ICE = 0x82B9;

// The frame counter of the bits, all speeds here are per tick of it.
static i32 ticks(void)
{
	return G_TIMER_RELATED;
}

// @Ok
void Sm2_AlertBaddies(const CVector* pos, u32 radius)
{
	for (CBody* body = G_BADDY_LIST; body; body = static_cast<CBody*>(body->mNextItem))
	{
		i32 height = body->mPos.vy - pos->vy;
		if (!(body->mCBodyFlags & 0x200) || Utils_CrapXZDist(*pos, body->mPos) >= radius
			|| height >= 0x190000 || height <= -0x190000)
			continue;
		SMessageData data;
		data.mNumParams = 0;
		data.mNumVects = 1;
		data.pVects[0] = reinterpret_cast<i32*>(const_cast<CVector*>(pos));
		new CMessage(0, static_cast<CBaddy*>(body), 10, &data);
	}
}

// A shot that flies in a straight line. The wall it will hit is known from
// the start, only the enemies are tested on the way.
class CSm2SpecialShot : public CNonRenderedBit
{
	public:
		CSm2SpecialShot(const CVector* pos, const CSVector* angles, i32 damage, i32 hitType);
		virtual void Move(void) OVERRIDE;
		// step: how far it flew in this frame
		virtual void Fly(const CVector& step) = 0;
		virtual void End(const CVector& pos, CVector& normal, i32 hitBaddy) = 0;

		i32 mDamage, mHitType, mTime, mTicksLeft;
		CItem* mWall;
		u32* mWallFace;
		CVector mWallPos;
		CVector mWallNormal;
};

// @Ok
// The common part of 0x80661AA0 and 0x806630AC.
CSm2SpecialShot::CSm2SpecialShot(const CVector* pos, const CSVector* angles, i32 damage, i32 hitType)
	: mDamage(damage), mHitType(hitType), mTime(ticks()), mTicksLeft(SHOT_TICKS), mWall(0), mWallFace(0)
{
	if (G_MECHLIST_PLAYER)
		this->mDamage = G_MECHLIST_PLAYER->GetDamageInflictedFromDifficulty(damage);
	this->mPos = *pos;
	Utils_GetVecFromMagDir(&this->mVel, SHOT_SPEED, const_cast<CSVector*>(angles));

	SLineInfo& line = G_LINE_INFO;
	line.StartCoords = this->mPos;
	line.EndCoords = this->mPos + this->mVel * SHOT_TICKS;
	M3dColij_InitLineInfo(&line);
	G_LINE_OF_SIGHT_CHECK = 1;
	M3dZone_LineToItem(&line, 0);
	G_LINE_OF_SIGHT_CHECK = 0;
	if (line.pItem)
	{
		this->mWall = line.pItem;
		this->mWallFace = line.pFace;
		this->mWallPos = line.Position;
		this->mWallNormal.vx = line.Normal.vx;
		this->mWallNormal.vy = line.Normal.vy;
		this->mWallNormal.vz = line.Normal.vz;
		if (line.Distance / SHOT_SPEED < SHOT_TICKS)
			this->mTicksLeft = line.Distance / SHOT_SPEED;
	}
}

// @Ok
// The common part of 0x80661ED0 and 0x8066334C.
void CSm2SpecialShot::Move(void)
{
	i32 elapsed = ticks() - this->mTime;
	this->mTime = ticks();
	CVector before = this->mPos;
	CVector step = this->mVel * elapsed;
	this->mPos += step;
	this->Fly(step);

	CVector normal;
	normal.vx = normal.vz = 0;
	normal.vy = -0x1000;
	CBody* body = Utils_CheckObjectCollision(&before, &this->mPos, G_BADDY_LIST, 0);
	if (body)
	{
		SHitInfo hit;
		hit.field_0 = 0xE;
		hit.field_1 = 0;
		hit.field_4 = this->mHitType;
		hit.field_8 = static_cast<u16>(this->mDamage);
		hit.field_C = this->mVel >> 12;
		VectorNormal(reinterpret_cast<VECTOR*>(&hit.field_C), reinterpret_cast<VECTOR*>(&hit.field_C));
		hit.field_18 = 300;
		hit.field_1A = 12;
		body->Hit(&hit);
	}
	else
	{
		this->mTicksLeft -= elapsed;
		if (this->mTicksLeft > 0)
			return;
		if (this->mWall)
		{
			normal = this->mWallNormal;
			if (!(this->mWall->mFlags & 1) && (this->mWallFace[3] & 0x2000000))
			{
				CSwitch* found = Switch_GetCSwitchObjectFromItem(this->mWall);
				if (found && !(found->mMode & 0xC) && found->CanFlick())
					found->Flick();
			}
		}
	}
	this->End(this->mPos, normal, body != 0);
	Sm2_AlertBaddies(&this->mPos, ALERT_RADIUS);
	this->Die();
}

// @Ok
// A direction in the half of the wall that the shot came from.
static CVector scatter(CVector& normal, i32 speed)
{
	CVector side, forward;
	Utils_CalcWallPerps(&normal, &side, &forward);
	i32 angle = (Rnd(0x641) - 0x720) & 0xFFF;
	CVector flat = (Cosine(angle) * side + Sine(angle) * forward) >> 12;
	i32 up = Rnd(0x200) & 0xFFF;
	return ((Sine(up) * normal + Cosine(up) * flat) >> 12) * speed;
}

static CWibbly* newLightning(i32 width, i32 a, i32 b)
{
	CWibbly* line = new CWibbly(0xF0, 0xF0, 0x10, 1, 5, 0, width, a, a, 0xDC, b, 800, 0x93);
	line->mProtected = 1;
	return line;
}

// Functions 3: three short flashes around a moving point.
class CSm2TaserShot : public CSm2SpecialShot
{
	public:
		CSm2TaserShot(const CVector* pos, const CSVector* angles, i32 damage);
		virtual ~CSm2TaserShot(void);
		virtual void Fly(const CVector& step) OVERRIDE;
		virtual void End(const CVector& pos, CVector& normal, i32 hitBaddy) OVERRIDE;

		CWibbly* mLines[3];
};

// @Ok
// 0x80661AA0
CSm2TaserShot::CSm2TaserShot(const CVector* pos, const CSVector* angles, i32 damage)
	: CSm2SpecialShot(pos, angles, damage, 0x22)
{
	for (i32 i = 0; i < 3; i++)
	{
		CVector start, end;
		start.vx = this->mPos.vx + Rnd(0x1E000) - 0xF000;
		start.vy = this->mPos.vy + Rnd(0x1E000) - 0xF000;
		start.vz = this->mPos.vz + Rnd(0x1E000) - 0xF000;
		end = this->mPos * 2 - start;
		this->mLines[i] = newLightning(100, 0x14, 100);
		delete this->mLines[i]->field_48;
		this->mLines[i]->field_48 = 0;
		this->mLines[i]->SetEndPoints(&start, &end);
	}
	SFX_PlayPos(SFX_TASER, &this->mPos, 0);
}

// @Ok
CSm2TaserShot::~CSm2TaserShot(void)
{
	for (i32 i = 0; i < 3; i++)
		delete this->mLines[i];
}

// @Ok
void CSm2TaserShot::Fly(const CVector& step)
{
	for (i32 i = 0; i < 3; i++)
	{
		this->mLines[i]->field_4C += step;
		this->mLines[i]->Move();
	}
}

// @Ok
void CSm2TaserShot::End(const CVector& pos, CVector& normal, i32 hitBaddy)
{
	if (hitBaddy)
		SFX_PlayPos(SFX_TASER, const_cast<CVector*>(&pos), 0);
	CSVector cone;
	cone.vx = 0x200;
	cone.vy = 0x1000;
	cone.vz = 0;
	Bit_SetSparkTrajectoryCone(&cone);
	Bit_SetSparkSize(0x20002);
	Bit_SetSparkRGB(0xFA, 0xFA, 0x3C);
	Bit_SetSparkFadeRGB(7, 7, 1);
	CVector zero, from = pos;
	zero.vx = zero.vy = zero.vz = 0;
	i32 usage = G_TOTALBITUSAGE;
	G_TOTALBITUSAGE = 0;
	for (i32 i = 0; i < 20; i++)
	{
		CVector direction = scatter(normal, Rnd(20) + 15);
		CSVector aim;
		Utils_CalcAim(&aim, &zero, &direction);
		Bit_SetSparkTrajectory(&aim);
		new CSpark(from, direction.Length(), 0x1000, 0x20);
	}
	G_TOTALBITUSAGE = usage;
}

// A box with the light of ice. 1 of 15 sides flashes (0x806626F4).
static void drawIceSide(const CVector& a, const CVector& b, const CVector& c, const CVector& d)
{
	const CVector* corner[4] = { &a, &b, &c, &d };
	f32 x[4], y[4], z[4];
	for (i32 i = 0; i < 4; i++)
	{
		f32 in[4] = { corner[i]->vx / 4096.0f, corner[i]->vy / 4096.0f, corner[i]->vz / 4096.0f, 1.0f };
		f32 out[4];
		Algebra_Transform4(out, in);
		if (!(out[3] > 0.00000001f))
			return;
		z[i] = 1.0f / out[3];
		x[i] = out[0] * z[i];
		y[i] = out[1] * z[i];
	}
	u32 colour = Rnd(15) ? 0x801E1E40 : 0x80AAAAC0;
	PCGfx_DrawQPoly3D(x[0], y[0], z[0], 0.0f, 0.0f, colour, x[1], y[1], z[1], 1.0f, 0.0f, colour,
		x[2], y[2], z[2], 0.0f, 1.0f, colour, x[3], y[3], z[3], 1.0f, 1.0f, colour);
}

// @Ok
// 0x806628A0. The corners go x first, then y, then z.
static void drawIceBox(const CVector* corners)
{
	Bit_RefreshGfxMatrix();
	PCGfx_UseTexture(1, DCGfx_BlendingMode_2);
	static const u8 sides[6][4] =
		{ { 0, 1, 2, 3 }, { 4, 5, 6, 7 }, { 0, 1, 4, 5 }, { 2, 3, 6, 7 }, { 0, 2, 4, 6 }, { 1, 3, 5, 7 } };
	for (i32 i = 0; i < 6; i++)
		drawIceSide(corners[sides[i][0]], corners[sides[i][1]], corners[sides[i][2]], corners[sides[i][3]]);
}

// The turning cube of function 6 (0x8066365C, 0x806636F8).
class CSm2IceCube : public CSpecialDisplay
{
	public:
		CSm2IceCube(void) : mAngle(0), mTime(ticks()) { this->mProtected = 1; }
		virtual void Display(void) OVERRIDE;

		i32 mAngle, mTime;
};

// @Ok
void CSm2IceCube::Display(void)
{
	this->mAngle = (this->mAngle + (ticks() - this->mTime) * 0x96) & 0xFFF;
	this->mTime = ticks();
	i32 s = Sine(this->mAngle), c = Cosine(this->mAngle);
	CVector corners[8];
	for (i32 i = 0; i < 8; i++)
	{
		i32 x = i & 1 ? 15 : -15, y = i & 2 ? 15 : -15, z = i & 4 ? 15 : -15;
		corners[i].vx = this->mPos.vx + (x << 12);
		corners[i].vy = this->mPos.vy + y * c - z * s;
		corners[i].vz = this->mPos.vz + y * s + z * c;
	}
	drawIceBox(corners);
}

class CSm2IceShot : public CSm2SpecialShot
{
	public:
		CSm2IceShot(const CVector* pos, const CSVector* angles, i32 damage);
		virtual ~CSm2IceShot(void) { delete this->mCube; }
		virtual void Fly(const CVector&) OVERRIDE { this->mCube->mPos = this->mPos; }
		virtual void End(const CVector& pos, CVector& normal, i32 hitBaddy) OVERRIDE;

		CSm2IceCube* mCube;
};

// @Ok
CSm2IceShot::CSm2IceShot(const CVector* pos, const CSVector* angles, i32 damage)
	: CSm2SpecialShot(pos, angles, damage, 0x23), mCube(new CSm2IceCube)
{
	this->mCube->mPos = this->mPos;
}

// @Ok
void CSm2IceShot::End(const CVector& pos, CVector& normal, i32)
{
	Shatter_Glass(10, &pos, &pos, &pos, &normal, 0x96, 0x96, 0xFA);
	SFX_PlayPos(SFX_ICE, const_cast<CVector*>(&pos), 0);
}

// Function 0. The fire ball of the first game does the rest.
class CSm2FireShot : public CFlamingImpactWeb
{
	public:
		CSm2FireShot(CVector* pos, CSVector* angles, i32 damage) : CFlamingImpactWeb(pos, angles, damage) {}
		virtual void Move(void) OVERRIDE;
};

// @Ok
// 0x80660B94
void CSm2FireShot::Move(void)
{
	CFlamingImpactWeb::Move();
	if (this->mDead)
		Sm2_AlertBaddies(&this->mPos, ALERT_RADIUS);
}

// @Ok
void Sm2_FireSpecialWeb(i32 type, const CVector* hand, const CSVector* angles, i32 damage)
{
	if (type == SM2_WEB_FIRE)
	{
		if (G_MECHLIST_PLAYER)
			damage = G_MECHLIST_PLAYER->GetDamageInflictedFromDifficulty(damage);
		new CSm2FireShot(const_cast<CVector*>(hand), const_cast<CSVector*>(angles), damage);
	}
	else if (type == SM2_WEB_TASER)
		new CSm2TaserShot(hand, angles, damage);
	else if (type == SM2_WEB_ICE)
		new CSm2IceShot(hand, angles, damage);
}

// @Ok
void Sm2_SpecialWebSparkle(i32 type, const CVector* pos)
{
	if (type == SM2_WEB_FIRE)
		(new CEmber(pos, 0x100))->SetTexture(FLAME_TEXTURE);
	else if (type == SM2_WEB_TASER)
	{
		CSVector angle;
		angle.vx = 0x400;
		angle.vy = angle.vz = 0;
		Bit_SetSparkTrajectory(&angle);
		angle.vy = static_cast<i16>(0xF000);
		angle.vz = 0x400;
		Bit_SetSparkTrajectoryCone(&angle);
		Bit_SetSparkRGB(0xF7, 0xF8, 0);
		Bit_SetSparkFadeRGB(2, 2, 0);
		CVector from = *pos;
		new CSpark(from, 0x10, 0x2000, 0x18);
		new CSpark(from, 0x10, 0x2000, 0x18);
	}
	else if (type == SM2_WEB_ICE)
	{
		CVector zero;
		zero.vx = zero.vy = zero.vz = 0;
		Shatter_Glass(1, pos, pos, pos, &zero, 0x96, 0x96, 0xFA);
	}
}

// The base of the two webs. The number of strands is kept in the line of the
// first game's class too, other code asks for it there. The line stays black.
class CSm2TrapWeb : public CTrapWebEffect
{
	public:
		CSm2TrapWeb(CSuper* body, i32 slot, i32 type);
		virtual void Strand(void) = 0;
		virtual void End(void) {}
		CSuper* Body(void) { return static_cast<CSuper*>(Mem_RecoverPointer(&this->field_3C)); }

		i32 mStrands;
};

// @Ok
CSm2TrapWeb::CSm2TrapWeb(CSuper* body, i32 slot, i32 type) : CTrapWebEffect(body, slot), mStrands(0)
{
	this->field_418 = static_cast<u8>(type);
	CGPolyLine* line = this->field_44;
	line->mStart = body->mPos;
	line->mStartR = line->mStartG = line->mStartB = 0;
	for (i32 i = 0; i < 80; i++)
	{
		line->mSegs[i].End = body->mPos;
		line->mSegs[i].r = line->mSegs[i].g = line->mSegs[i].b = 0;
	}
}

class CSm2TaserTrap : public CSm2TrapWeb
{
	public:
		CSm2TaserTrap(CSuper* body, i32 slot);
		virtual ~CSm2TaserTrap(void);
		virtual void Move(void) OVERRIDE;
		virtual void Strand(void) OVERRIDE;
		void Spread(CSuper* body);

		CElectrify* mElectricity;
		CWibbly* mLine;        // to the next enemy
		i32 mLineTicks, mTime;
};

// @Ok
// 0x80661578
CSm2TaserTrap::CSm2TaserTrap(CSuper* body, i32 slot)
	: CSm2TrapWeb(body, slot, SM2_WEB_TASER), mLine(0), mLineTicks(0), mTime(ticks())
{
	this->mElectricity = Mem_RecoverPointer(&body->field_114) ? 0 : new CElectrify(body, 1);
	if (this->mElectricity)
		this->mElectricity->mProtected = 1;
}

// @Ok
// 0x806615F8
CSm2TaserTrap::~CSm2TaserTrap(void)
{
	delete this->mElectricity;
	delete this->mLine;
	CSuper* body = this->Body();
	if (body)
		body->mFlags &= ~0x400;
}

// @Ok
// 0x80013434: more faces, the rest starts again.
static void setElectricity(CElectrify* electricity, i32 faces)
{
	Mem_Delete(electricity->pTextures);
	Mem_Delete(electricity->field_44);
	Mem_Delete(electricity->pColours);
	electricity->SetNumFaces(faces);
	electricity->SetTexture(TASER_TEXTURE);
	electricity->SetWidth(0x19);
	electricity->SetRGB(0x80, 0x80, 0x80);
	electricity->SetSemiTransparent();
	electricity->ChooseRandomPositions(0, 1);
}

// @Ok
// 0x806616D0
void CSm2TaserTrap::Strand(void)
{
	i32 faces = this->mStrands / 2 + 1;
	if (this->mElectricity)
		setElectricity(this->mElectricity, faces > 0x20 ? 0x20 : faces);
	CSuper* body = this->Body();
	if (!this->mLine && body && Rnd(0x96) == 0)
		this->Spread(body);
}

// @Ok
// The second half of 0x806616D0: the web jumps to the nearest enemy, unless
// that one has a web or is electric.
void CSm2TaserTrap::Spread(CSuper* body)
{
	u32 nearest = 900;
	CBaddy* next = 0;
	for (CBody* p = G_BADDY_LIST; p; p = static_cast<CBody*>(p->mNextItem))
	{
		u32 distance = p == body ? nearest : Utils_CrapDist(p->mPos, body->mPos);
		if (distance >= nearest)
			continue;
		nearest = distance;
		CSuper* super = static_cast<CSuper*>(p);
		next = (p->mFlags & 2) && !Mem_RecoverPointer(&super->field_114)
			&& !Mem_RecoverPointer(&super->field_104) ? static_cast<CBaddy*>(p) : 0;
	}
	if (!next)
		return;
	next->TrapWeb();
	if (Mem_RecoverPointer(&next->field_104))
		return;
	CTrapWebEffect* web = Sm2_NewTrapWeb(next, 0, SM2_WEB_TASER);
	for (i32 i = this->mStrands * 3 / 4; i > 0; i--)
		web->AddAnotherStrand();
	this->mLine = newLightning(0x4B, 0x28, 0x3C);
	this->mLine->SetEndPoints(&body->mPos, &next->mPos);
	this->mLineTicks = 15;
}

// @Ok
// 0x8066190C
void CSm2TaserTrap::Move(void)
{
	i32 elapsed = ticks() - this->mTime;
	this->mTime = ticks();
	if (this->mElectricity)
		this->mElectricity->Move();
	if (this->mLine)
	{
		this->mLine->Move();
		this->mLineTicks -= elapsed;
		if (this->mLineTicks <= 0)
		{
			delete this->mLine;
			this->mLine = 0;
		}
	}
	CSuper* body = this->Body();
	if (body)
	{
		body->mFlags |= 0x400;
		u32 light = Rnd(100) + 0x32;
		body->mRGB = 0x320000 | light << 8 | light;
	}
}

// The boxes around the frozen parts of the body.
class CSm2IceBoxes : public CSpecialDisplay
{
	public:
		CSm2IceBoxes(CSuper* body) : mBody(Mem_MakeHandle(body)), mParts(0) { this->mProtected = 1; }
		virtual void Display(void) OVERRIDE;

		SHandle mBody;
		i32 mParts;
};

// @Ok
// 0x80662C3C
void CSm2IceBoxes::Display(void)
{
	CSuper* body = static_cast<CSuper*>(Mem_RecoverPointer(&this->mBody));
	if (!body)
		return;
	for (i32 part = 1; part < this->mParts; part++)
	{
		const i16* box = reinterpret_cast<const i16*>(&G_PSXREGION[body->mRegion].ppModels[part]->Box);
		CVector corners[8];
		for (i32 i = 0; i < 8; i++)
		{
			SHook hook;
			hook.Part.vx = static_cast<i16>(box[i & 1 ? 1 : 0] << 4);
			hook.Part.vy = static_cast<i16>(box[i & 2 ? 3 : 2] << 4);
			hook.Part.vz = static_cast<i16>(box[i & 4 ? 5 : 4] << 4);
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

class CSm2IceTrap : public CSm2TrapWeb
{
	public:
		CSm2IceTrap(CSuper* body, i32 slot);
		virtual ~CSm2IceTrap(void) { delete this->mBoxes; }
		virtual void Move(void) OVERRIDE {}
		virtual void Strand(void) OVERRIDE;
		virtual void End(void) OVERRIDE;

		CSm2IceBoxes* mBoxes;
		i32 mNumParts;
};

// CSuper::mExtraFlags: a looped animation stands still.
const u32 FROZEN = 0x10;

// @Ok
// 0x80662418
CSm2IceTrap::CSm2IceTrap(CSuper* body, i32 slot)
	: CSm2TrapWeb(body, slot, SM2_WEB_ICE), mBoxes(new CSm2IceBoxes(body)),
	mNumParts(G_PSXREGION[body->mRegion].NumParts)
{
}

// @Ok
// 0x806624D4
void CSm2IceTrap::Strand(void)
{
	CSuper* body = this->Body();
	if (body)
		body->mExtraFlags |= FROZEN;
	if (this->mStrands < this->mNumParts)
	{
		i32 parts = this->mStrands / 2 + 2;
		this->mBoxes->mParts = parts < this->mNumParts ? parts : this->mNumParts;
	}
}

// @Ok
// 0x80662544
void CSm2IceTrap::End(void)
{
	CSuper* body = this->Body();
	if (!body)
		return;
	for (i32 part = 1; part < this->mNumParts; part++)
	{
		SHook hook;
		hook.Part.vx = hook.Part.vy = hook.Part.vz = 0;
		hook.Offset = static_cast<i16>(part);
		VECTOR at;
		M3dUtils_GetDynamicHookPosition(&at, body, &hook);
		CVector pos(at.vx, at.vy, at.vz);
		CVector direction(Rnd(0x800) - 0x400, Rnd(0x800) - 0x400, Rnd(0x800) - 0x400);
		Shatter_Glass(3, &pos, &pos, &pos, &direction, 0x96, 0x96, 0xFA);
	}
	SFX_PlayPos(SFX_ICE, &body->mPos, 0);
	body->mExtraFlags &= ~FROZEN;
}

// @Ok
CTrapWebEffect* Sm2_NewTrapWeb(CSuper* body, i32 slot, i32 type)
{
	if (type == SM2_WEB_TASER)
		return new CSm2TaserTrap(body, slot);
	if (type == SM2_WEB_ICE)
		return new CSm2IceTrap(body, slot);
	return 0;
}

// @Ok
i32 Sm2_TrapWebAddStrand(CTrapWebEffect* effect)
{
	if (effect->field_418 < SM2_WEB_TASER)
		return 0;
	CSm2TrapWeb* web = static_cast<CSm2TrapWeb*>(effect);
	web->mStrands++;
	if (web->field_44->mNumSegs < 80)
		web->field_44->mNumSegs++;
	web->Strand();
	return 1;
}

// @Ok
i32 Sm2_TrapWebBurst(CTrapWebEffect* effect)
{
	if (effect->field_418 < SM2_WEB_TASER)
		return 0;
	CSm2TrapWeb* web = static_cast<CSm2TrapWeb*>(effect);
	CSuper* body = web->Body();
	if (body)
		(web->mType == 0 ? body->field_104 : body->field_10C) = Mem_MakeHandle(0);
	web->End();
	web->Die();
	return 1;
}

// Function 9 (0x8066411C, 0x80664620).
class CSm2TaserDart : public CQuadBit
{
	public:
		CSm2TaserDart(const CVector* from, const CVector* to);
		virtual void Move(void) OVERRIDE;
		void Place(void);
		CVector At(i32 distance);

		CVector mFrom, mDirection, mTo;
		i32 mHead, mLength;
};

// @Ok
CSm2TaserDart::CSm2TaserDart(const CVector* from, const CVector* to) : mHead(-Rnd(200)), mLength(0)
{
	this->SetTexture(DART_TEXTURE);
	this->SetSemiTransparent();
	this->SetTint(100, 0, 100);
	this->mType = 0x16;
	this->mPos = this->mFrom = *from;
	CVector way = *to - *from;
	i32 length = way.Length();
	if (!length)
	{
		this->Die();
		return;
	}
	this->mDirection = way / length;
	SLineInfo& line = G_LINE_INFO;
	line.StartCoords = *from;
	line.EndCoords = *from + this->mDirection * 5000;
	CVector end = line.EndCoords;
	M3dColij_InitLineInfo(&line);
	G_LINE_OF_SIGHT_CHECK = 1;
	M3dZone_LineToItem(&line, 0);
	G_LINE_OF_SIGHT_CHECK = 0;
	if (line.pItem)
		end = line.Position;
	this->mLength = (end - *from).Length();
	this->Place();
}

// @Ok
CVector CSm2TaserDart::At(i32 distance)
{
	if (distance < 0)
		distance = 0;
	if (distance > this->mLength)
		distance = this->mLength;
	return this->mFrom + this->mDirection * distance;
}

// @Ok
// 0x80664538
void CSm2TaserDart::Place(void)
{
	CVector side;
	this->mPos = this->At(this->mHead - 250);
	this->mPosC = this->At(this->mHead);
	Utils_CalcUnitFacingCamera(&this->mPos, &this->mPosC, &side);
	this->mPosB = this->mPos + side * 0x14;
	this->mPosD = this->mPosC + side * 0x14;
}

// @Ok
void CSm2TaserDart::Move(void)
{
	this->mHead += 0x96;
	this->Place();
	CVector where;
	CBody* body = M3dColij_LineToSphere(&this->mPos, &this->mPosC, &where, G_BADDY_LIST, 0, 0x1000);
	if (body)
	{
		SHitInfo hit;
		hit.field_0 = 6;
		hit.field_1 = 0;
		hit.field_4 = 0x16;
		hit.field_8 = 0;
		hit.field_C.vx = hit.field_C.vy = hit.field_C.vz = 0;
		hit.field_18 = 0;
		hit.field_1A = 0;
		body->Hit(&hit);
		(new CGlowFlash(&where, 5, 0xFF, 0xFF, 0xFF, 0, 100, 0, 100, 0, 9, 0, 1, 0xC, 0x28, 6, 0x14, 1, 1))
			->mAngle = Rnd(0x1000);
		this->Die();
	}
	else if (this->mHead - 250 > this->mLength)
		this->Die();
}

// @Ok
void Sm2_FireTaserDart(const CVector* from, const CVector* to)
{
	new CSm2TaserDart(from, to);
}

// The lightning along a taser web (0x80028A08, first part).
class CSm2WebLightning : public CNonRenderedBit
{
	public:
		CSm2WebLightning(CKnottedWeb* web)
			: mWeb(Mem_MakeHandle(web)), mLine(newLightning(0x32, 0x28, 0x3C)) { this->Move(); }
		virtual ~CSm2WebLightning(void) { delete this->mLine; }
		virtual void Move(void) OVERRIDE;

		SHandle mWeb;
		CWibbly* mLine;
};

// @Ok
void CSm2WebLightning::Move(void)
{
	CKnottedWeb* web = static_cast<CKnottedWeb*>(Mem_RecoverPointer(&this->mWeb));
	if (!web || web->mDead || !web->mNumSegs)
	{
		this->Die();
		return;
	}
	this->mLine->SetEndPoints(&web->mStart, &web->mSegs[web->mNumSegs - 1].End);
	this->mLine->Move();
}

// @Ok
void Sm2_StyleWebLine(CKnottedWeb* web, i32 type)
{
	if (type != SM2_WEB_TASER && type != SM2_WEB_ICE)
		return;
	i32 ice = type == SM2_WEB_ICE;
	u8 warm = ice ? 0x8C : 200, blue = ice ? 200 : 0x8C;
	CGPolyLine* lines[2] = { web, web->mpInnerLine };
	for (i32 k = 0; k < 2; k++)
	{
		lines[k]->mStartR = lines[k]->mStartG = warm;
		lines[k]->mStartB = blue;
		for (i32 i = 0; i < lines[k]->mNumSegs; i++)
		{
			lines[k]->mSegs[i].r = lines[k]->mSegs[i].g = warm;
			lines[k]->mSegs[i].b = blue;
		}
	}
	SFX_Play(ice ? 0x82B8 : 0x82A0, 0x2000, 0);
	if (!ice)
		new CSm2WebLightning(web);
}
