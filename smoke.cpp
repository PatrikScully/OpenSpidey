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
