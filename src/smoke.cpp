#include "smoke.h"
#include "validate.h"
#include "utils.h"
#include "bit.h"
#include "baddy.h"
#include "spidey.h"
#include "m3dcolij.h"
#include "powerup.h"

// @NotOk
// Behaviour follows the original (0x4AF470), 145 mnemonic diffs left.
// A damage of 1000 or more also lets the jet hurt enemies. The last argument
// is a texture checksum that the PC version does not use.
CSmokeJet::CSmokeJet(
		const CVector& pos,
		const CSVector& angles,
		i32 length,
		u16 lifetime,
		i32 damage,
		i32 r,
		i32 g,
		i32 b,
		u8 scrollSpeed,
		u32)
	: CTexturedRibbon(10, 0)
{
	this->mAngles.vx = 0;
	this->mAngles.vy = 0;
	this->mAngles.vz = 0;
	this->mAngles = angles;
	this->mLength = length;

	CVector step;
	step.vx = 0;
	step.vy = 0;
	step.vz = 0;
	Utils_GetVecFromMagDir(&step, length, &this->mAngles);
	step /= 9;

	CVector point = pos;
	i32 i;
	for (i = 0; i < 10; i++)
	{
		this->mpPoints[i].Pos = point;
		point += step;
	}

	this->mLifetime = lifetime;
	this->mDamage = static_cast<u16>(damage);
	if (this->mDamage >= 1000)
	{
		this->mHitsBaddies = 1;
		this->mDamage -= 1000;
	}

	this->mScrollSpeed = scrollSpeed;
	this->SetTexture(G_ANIM_TABLE[14][4].pTexture);

	for (i = 0; i < 10; i++)
	{
		this->mBaseX[i] = this->mpPoints[i].Pos.vx;
		this->mPhase[i] = Rnd(4096);
		this->mSpeed[i] = 80;
		this->mAmplitude[i] = i ? length / 80 : 0;

		this->mPulse[i].mTimer = Rnd(16);
		if (i)
			this->mPulse[i].mTargetWidth = 148 * this->mPulse[i - 1].mTargetWidth / 128;
		else
			this->mPulse[i].mTargetWidth = Rnd(60) + 20;

		this->mpPoints[i].Width = static_cast<u16>(this->mPulse[i].mTargetWidth);
		this->mpPoints[i].WidthB = this->mpPoints[i].Width + 40;

		i32 coreR = r * (9 - i) / 9;
		i32 coreG = g * (9 - i) / 9;
		i32 coreB = b * (9 - i) / 9;
		this->SetCoreRGBi(i, static_cast<u8>(coreR), static_cast<u8>(coreG), static_cast<u8>(coreB));
		this->SetOuterRGBi(
				i,
				static_cast<u8>(48 * coreR / 256),
				static_cast<u8>(48 * coreG / 256),
				static_cast<u8>(48 * coreB / 256));
	}
}

// @Ok
// @Matching
CSmokeJet::~CSmokeJet(void)
{
}

// @NotOk
// Behaviour follows the original (0x4AF750), 47 mnemonic diffs left.
// Waves the jet, scrolls the texture and hurts what it touches.
void CSmokeJet::Move(void)
{
	if (this->mLifetime == 0xFFFF)
	{
		i32 dx = (this->mpPoints[0].Pos.vx - G_MECHLIST->mPos.vx) >> 12;
		if (dx < 0)
			dx = -dx;

		i32 dz = (this->mpPoints[0].Pos.vz - G_MECHLIST->mPos.vz) >> 12;
		if (dz < 0)
			dz = -dz;

		i32 dist = dx >= dz ? dx + dz / 2 : dz + dx / 2;
		if (dist > 10000)
		{
			this->mHidden = 1;
			return;
		}
	}
	else
	{
		if (this->mLifetime != 0)
			this->mLifetime--;
		if (this->mLifetime == 0)
			this->Die();
	}

	this->mHidden = 0;
	if (this->field_40->Checksum != 0x68B7B136)
		this->field_48 = 32 * Sine(16 * G_TTIME) / 4096;
	this->field_4C += this->mScrollSpeed;

	i32 i;
	for (i = 0; i < 10; i++)
	{
		i32 wave = Sine(this->mPhase[i] + G_TTIME * this->mSpeed[i]);
		this->mpPoints[i].Pos.vx = this->mBaseX[i] + ((this->mAmplitude[i] * wave / 4096) << 12);
	}

	this->mpPoints[0].Width = 20;
	this->mpPoints[0].WidthB = 60;
	this->mPulse[0].mTargetWidth = Rnd(60) + 20;

	for (i = 1; i < 10; i++)
	{
		SRibbonPoint* pPoint = &this->mpPoints[i];
		pPoint->Width += (this->mPulse[i].mTargetWidth - pPoint->Width) / 8;
		pPoint->WidthB = pPoint->Width + 40;

		if ((G_TTIME & 0xF) == this->mPulse[i].mTimer)
		{
			this->mPulse[i].mTimer = Rnd(16);
			this->mPulse[i].mTargetWidth = 148 * this->mPulse[i - 1].mTargetWidth / 128;
		}
	}

	if (this->mHitDelay)
		this->mHitDelay--;

	if (this->mHitDelay || !this->mDamage)
		return;

	CVector start = this->mpPoints[0].Pos;
	CVector end = this->mpPoints[9].Pos;
	CVector dir = (end - start) >> 12;
	VectorNormal(reinterpret_cast<VECTOR*>(&dir), reinterpret_cast<VECTOR*>(&dir));

	CVector hitPos;
	hitPos.vx = 0;
	hitPos.vy = 0;
	hitPos.vz = 0;

	CBody* pHit = M3dColij_LineToSphere(&start, &end, &hitPos, reinterpret_cast<CBody*>(G_MECHLIST), 0, 4096);
	if (pHit)
	{
		SHitInfo hitInfo;
		hitInfo.field_0 = 14;
		hitInfo.field_4 = 30;
		hitInfo.field_8 = this->mDamage;
		hitInfo.field_C = dir;
		pHit->Hit(&hitInfo);
		this->mHitDelay = 15;
	}

	if (this->mHitsBaddies)
	{
		pHit = M3dColij_LineToSphere(&start, &end, &hitPos, G_BADDY_LIST, 0, 4096);
		if (pHit)
		{
			SHitInfo hitInfo;
			hitInfo.field_0 = 14;
			hitInfo.field_4 = 30;
			hitInfo.field_8 = this->mDamage;
			hitInfo.field_C = dir;
			pHit->Hit(&hitInfo);
			this->mHitDelay = 15;
		}
	}
}

void validate_CSmokeJet(void)
{
	VALIDATE_SIZE(CSmokeJet, 0x164);

	VALIDATE(CSmokeJet, mPulse, 0x64);
	VALIDATE(CSmokeJet, mBaseX, 0xB4);
	VALIDATE(CSmokeJet, mPhase, 0xDC);
	VALIDATE(CSmokeJet, mSpeed, 0x104);
	VALIDATE(CSmokeJet, mAmplitude, 0x12C);
	VALIDATE(CSmokeJet, mScrollSpeed, 0x154);
	VALIDATE(CSmokeJet, mHitsBaddies, 0x155);
	VALIDATE(CSmokeJet, mDamage, 0x156);
	VALIDATE(CSmokeJet, mHitDelay, 0x158);
	VALIDATE(CSmokeJet, mAngles, 0x15A);
	VALIDATE(CSmokeJet, mLength, 0x160);
}
