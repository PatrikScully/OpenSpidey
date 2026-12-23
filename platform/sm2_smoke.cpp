#include "sm2_smoke.h"
#include "sm2_objects.h"

#include <cstring>

#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/shell.h"
#include "../src/spool.h"
#include "../src/m3dcolij.h"
#include "../src/m3dutils.h"
#include "../src/m3dzone.h"
#include "../src/spidey.h"
#include "../src/trig.h"
#include "../src/utils.h"

const i32 MAX_SPRAY_SPARKS = 200;
const i32 FADE_TICKS = 60;

// how many sparks of the sprays are alive
static i32 gSpraySparks;

// The spark of the spray. The PS1 code asks for the number of all sparks
// (0x800C2260), we count only the ones of the sprays.
class CSm2SprayDrop : public CSpark
{
	public:
		CSm2SprayDrop(CVector& pos);
		virtual ~CSm2SprayDrop(void);
};

// @Ok
CSm2SprayDrop::CSm2SprayDrop(CVector& pos)
	: CSpark(pos, 0x20, 0x2000, 0xE)
{
	gSpraySparks++;
}

// @Ok
CSm2SprayDrop::~CSm2SprayDrop(void)
{
	gSpraySparks--;
}

class CSm2Spray : public CBody
{
	public:
		CSm2Spray(i16* pData, i32 node);
		virtual ~CSm2Spray(void);
		virtual void AI(void);

	private:
		CVector PointOnRing(i32 angle);
};

// @Ok
// 0x8062016C
CSm2Spray::CSm2Spray(i16* pData, i32 node)
{
	this->mType = SM2_TYPE_SPRAY;
	this->mNode = static_cast<u16>(node);
	this->mCBodyFlags &= ~0x10;
	this->AttachTo(&MiscList);
	this->mFlags = static_cast<u16>((this->mFlags & ~2) | 0x200);
	this->mScale.vx = 0x100;
	this->mScale.vy = 0x100;
	this->mScale.vz = 0x100;
	i16* p = this->SquirtAngles(this->SquirtPos(pData));
	this->mRMinor = static_cast<u16>(p[0]);
}

// @Ok
// 0x80620228
CSm2Spray::~CSm2Spray(void)
{
	this->DeleteFrom(&MiscList);
}

// @Ok
CVector CSm2Spray::PointOnRing(i32 angle)
{
	CVector pos = this->mPos;
	pos.vx += this->mRMinor * Sine(angle & 0xFFF);
	pos.vz += this->mRMinor * Cosine(angle & 0xFFF);
	return pos;
}

// @Ok
// 0x8062028C
void CSm2Spray::AI(void)
{
	if (G_MECHLIST_PLAYER && Utils_CrapDist(G_MECHLIST_PLAYER->mPos, this->mPos) <= this->mRMinor * 2)
		Sm2_SetPlayerWet(600);

	i32 angle = Rnd(0x1000);
	CVector vel;
	vel.vx = Sine(angle) * 2;
	vel.vy = -0x8000;
	vel.vz = Cosine(angle) * 2;
	for (i32 i = 0; i < 0x1000; i += 0x100)
	{
		CVector pos = this->PointOnRing(i);
		Sm2_MakeSmokePuff(&pos, &vel, 0xF03030, 6, 0x900);
	}

	if (gSpraySparks >= MAX_SPRAY_SPARKS)
		return;
	CSVector direction(0, 0, 0);
	CSVector cone(0x200, 0x1000, 0);
	Bit_SetSparkTrajectory(&direction);
	Bit_SetSparkTrajectoryCone(&cone);
	Bit_SetSparkSize(2);
	Bit_SetSparkRGB(0x20, 0x20, 0x80);
	Bit_SetSparkFadeRGB(1, 1, 1);
	G_TOTALBITUSAGE = 0;
	for (i32 i = 0; i < 4; i++)
	{
		CVector pos = this->PointOnRing(Rnd(0x1000));
		new CSm2SprayDrop(pos);
	}
	G_TOTALBITUSAGE = 1;
}

// @Ok
CBody* Sm2_CreateSpray(i16* pData, i32 node)
{
	return new CSm2Spray(pData, node);
}

// One puff of the drifting smoke (0x806204E4, 0x80620684).
class CSm2DriftingPuff : public CFlatBit
{
	public:
		CSm2DriftingPuff(const CVector* pos, i32 life, i32 r, i32 g, i32 b);
		virtual void Move(void);

	private:
		i32 mR;
		i32 mG;
		i32 mB;
		i32 mFading;
		i32 mTime;
		i32 mLowest;
};

// @Ok
CSm2DriftingPuff::CSm2DriftingPuff(const CVector* pos, i32 life, i32 r, i32 g, i32 b)
{
	this->mPos = *pos;
	this->mVel.vx = (Rnd(8) - 4) << 12;
	this->mVel.vy = -Rnd(0x4000);
	this->mVel.vz = (Rnd(8) - 4) << 12;
	this->SetAnim(1);
	this->SetSemiTransparent();
	this->SetAnimSpeed(0x80);
	this->SetScale(0x900);
	this->mAngle = static_cast<i16>(Rnd(0x1000));
	this->mR = r;
	this->mG = g;
	this->mB = b;
	this->mFading = 0;
	this->mLifetime = static_cast<u16>(life + Rnd(0xF));
	this->mTime = G_TIMER_RELATED;
	this->mLowest = pos->vy;
	this->SetTint(static_cast<u8>(r), static_cast<u8>(g), static_cast<u8>(b));
}

// @Ok
void CSm2DriftingPuff::Move(void)
{
	if (this->mAnimSpeed)
	{
		i32 frame = ((this->mFrame << 8) | static_cast<u8>(this->mFrameFrac)) + this->mAnimSpeed;
		this->mFrameFrac = static_cast<u8>(frame);
		frame >>= 8;
		if (frame >= this->mNumFrames)
		{
			frame = this->mNumFrames - 1;
			this->mAnimSpeed = 0;
		}
		this->mFrame = static_cast<i8>(frame);
		this->mpPSXFrame = &this->mpPSXAnim[frame];
	}

	i32 ticks = G_TIMER_RELATED - this->mTime;
	this->mTime = G_TIMER_RELATED;
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = this->mPos;
	line.EndCoords = this->mPos + this->mVel * ticks;
	M3dColij_InitLineInfo(&line);
	M3dZone_LineToItem(&line, 1);
	if (line.pItem)
	{
		this->mVel.vx = -this->mVel.vx;
		this->mVel.vz = -this->mVel.vz;
	}
	this->mVel.vy += ticks * 0x100;
	this->mPos += this->mVel * ticks;
	if (this->mPos.vy > this->mLowest)
	{
		this->mPos.vy = this->mLowest;
		this->mVel.vy = -Rnd(0x4000);
	}

	this->mAge = static_cast<u16>(this->mAge + ticks);
	if (!this->mFading)
	{
		if (this->mAge > this->mLifetime)
		{
			this->mFading = 1;
			this->mAge = 0;
		}
	}
	else if (this->mAge <= FADE_TICKS)
	{
		i32 left = FADE_TICKS - this->mAge;
		this->SetScale(static_cast<u16>(Rnd(8) + 0x900 + this->mAge * 8));
		this->SetTint(static_cast<u8>(this->mR * left / FADE_TICKS),
				static_cast<u8>(this->mG * left / FADE_TICKS),
				static_cast<u8>(this->mB * left / FADE_TICKS));
	}
	else
		this->Die();
}

// Makes one puff per frame until it made all of them (0x806209CC, 0x80620ACC).
class CSm2DriftingSmoke : public CNonRenderedBit
{
	public:
		CSm2DriftingSmoke(const CVector* pos, const u16* args);
		virtual void Move(void);

	private:
		i32 mR;
		i32 mG;
		i32 mB;
		i32 mMade;
		i32 mPuffs;
		i32 mTime;
};

// @Ok
CSm2DriftingSmoke::CSm2DriftingSmoke(const CVector* pos, const u16* args)
{
	this->mPos = *pos;
	this->mR = args[0];
	this->mG = args[1] >> 8;
	this->mB = args[1] & 0xFF;
	this->mMade = 0;
	this->mPuffs = args[2];
	this->mLifetime = args[3];
	this->mTime = G_TIMER_RELATED;
}

// @Ok
void CSm2DriftingSmoke::Move(void)
{
	this->mAge = static_cast<u16>(this->mAge + G_TIMER_RELATED - this->mTime);
	this->mTime = G_TIMER_RELATED;
	if (this->mAge > this->mLifetime)
		this->Die();
	else if (this->mMade < this->mPuffs)
	{
		this->mMade++;
		new CSm2DriftingPuff(&this->mPos, this->mLifetime - this->mAge, this->mR, this->mG, this->mB);
	}
}

// @Ok
// 0x80620100
void Sm2_MakeDriftingSmoke(const CVector* pos, const u16* args)
{
	new CSm2DriftingSmoke(pos, args);
}

static i32 gWet;
static u32 gWetClock;

// @Ok
void Sm2_SetPlayerWet(i32 ticks)
{
	gWet = ticks;
	gWetClock = G_TIMER_RELATED;
}

// @Ok
// 0x80011548
void Sm2_Drip(CSuper* body)
{
	SHook hook;
	hook.Part.vx = 0;
	hook.Part.vy = 0;
	hook.Part.vz = 0;
	hook.Offset = static_cast<i16>(Rnd(reinterpret_cast<i32*>(G_PSXREGION[body->mRegion].ppModels)[-1]));
	VECTOR where;
	M3dUtils_GetDynamicHookPosition(&where, body, &hook);
	CVector pos(where.vx, where.vy, where.vz);
	CSVector way(0x300, 0, 0);
	CSVector cone(0x400, 0x1000, 0);
	Bit_SetSparkTrajectory(&way);
	Bit_SetSparkTrajectoryCone(&cone);
	Bit_SetSparkSize(2);
	Bit_SetSparkRGB(0x20, 0x20, 0xF0);
	Bit_SetSparkFadeRGB(0, 0, 0);
	G_TOTALBITUSAGE = 0;
	new CSpark(pos, 2, 0x2000, 0x10);
	G_TOTALBITUSAGE = 1;
}

// @Ok
// From CPlayer::AI (0x80045C0C)
void Sm2_PlayerWater(CSuper* player)
{
	if (!gWet)
		return;
	i32 ticks = G_TIMER_RELATED - gWetClock;
	gWetClock = G_TIMER_RELATED;
	gWet -= ticks;
	// a new level started or time is up
	if (ticks < 0 || gWet <= 0)
	{
		gWet = 0;
		return;
	}
	Sm2_Drip(player);
}
