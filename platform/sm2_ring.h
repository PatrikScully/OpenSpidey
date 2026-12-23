#pragma once

#include "../src/bit2.h"

// A flat ring that grows and fades out (vtable 0x8009F09C).
class CSm2Ring : public CPolyLine
{
	public:
		CSm2Ring(const CVector* pos, i32 maxRadius, u8 r, u8 g, u8 b, i32 segs, i32 step);
		virtual ~CSm2Ring(void);
		virtual void Move(void);

		i32 mMaxRadius;
		i32 mRadius;
		i32 mStep;
		i32 mFadeR;
		i32 mFadeG;
		i32 mFadeB;
};
