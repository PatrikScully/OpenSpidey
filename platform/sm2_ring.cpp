#include "sm2_ring.h"

#include "../src/utils.h"

// @Ok
// 0x8001FCE8
CSm2Ring::CSm2Ring(const CVector* pos, i32 maxRadius, u8 r, u8 g, u8 b, i32 segs, i32 step)
	: CPolyLine(segs)
{
	this->mMaxRadius = maxRadius;
	this->mRadius = 0;
	this->mStep = step;
	this->mPos = *pos;
	this->mStart = *pos;
	this->SetSemiTransparent();

	i32 frames = maxRadius / step;
	this->mFadeR = r / frames;
	this->mFadeG = g / frames;
	this->mFadeB = b / frames;
	for (i32 i = 0; i < this->mNumSegs; i++)
	{
		this->mSegs[i].End = *pos;
		this->mSegs[i].r = r;
		this->mSegs[i].g = g;
		this->mSegs[i].b = b;
	}
}

// @Ok
// 0x8001FE34
CSm2Ring::~CSm2Ring(void)
{
}

// @Ok
// 0x8001FE88
void CSm2Ring::Move(void)
{
	this->mRadius += this->mStep;
	if (this->mRadius >= this->mMaxRadius)
	{
		this->Die();
		return;
	}

	CSVector dir;
	dir.vx = 0;
	dir.vy = 0;
	dir.vz = 0;
	this->mStart = this->mPos;
	this->mStart.vz -= this->mRadius << 12;
	for (i32 i = 0; i < this->mNumSegs; i++)
	{
		SLineSeg* seg = &this->mSegs[i];
		dir.vy += static_cast<i16>(0x1000 / this->mNumSegs);
		Utils_GetVecFromMagDir(&seg->End, this->mRadius, &dir);
		seg->End += this->mPos;
		seg->r = static_cast<u8>(seg->r - this->mFadeR);
		seg->g = static_cast<u8>(seg->g - this->mFadeG);
		seg->b = static_cast<u8>(seg->b - this->mFadeB);
	}
}
