#pragma once

#ifndef SMOKE_H
#define SMOKE_H

#include "export.h"
#include "weapons.h"

struct SSmokeJetPulse
{
	// TTime & 0xF value at which a new width is picked
	i32 mTimer;
	i32 mTargetWidth;
};

class CSmokeJet : public CTexturedRibbon
{
	public:
		EXPORT CSmokeJet(const CVector&, const CSVector&, i32, u16, i32, i32, i32, i32, u8, u32);
		EXPORT virtual ~CSmokeJet(void) OVERRIDE;
		EXPORT virtual void Move(void) OVERRIDE;

		SSmokeJetPulse mPulse[10];
		i32 mBaseX[10];
		i32 mPhase[10];
		i32 mSpeed[10];
		i32 mAmplitude[10];
		u8 mScrollSpeed;
		u8 mHitsBaddies;
		u16 mDamage;
		u16 mHitDelay;
		CSVector mAngles;
		i32 mLength;
};

void validate_CSmokeJet(void);

#endif
