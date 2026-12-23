// The characters that stand in the menus of Enter Electro. Addresses are the
// ones of the PS1 program.
#include "sm2_dummy.h"
#include "sm2_exe.h"
#include "sm2_shell.h"
#include "sm2_wad.h"
#include "../src/bit2.h"
#include "../src/bullet.h"
#include "../src/db.h"
#include "../src/effects.h"
#include "../src/exp.h"
#include "../src/m3dutils.h"
#include "../src/ps2m3d.h"
#include "../src/ps2pad.h"
#include "../src/spool.h"
#include "../src/utils.h"
#include <cstring>

enum
{
	TYPE_SPIDEY = 50, TYPE_HENCHMAN = 312, TYPE_SHOCKER = 331, TYPE_PLANE = 333,
	TYPE_HAMMERHEAD = 337, TYPE_HYPER = 343, TYPE_SAMURAI = 346
};

// @Bogus
static void hookPosition(CVector* out, CSuper* body, i32 part, i32 x, i32 y, i32 z)
{
	SHook hook;
	hook.Part.vx = static_cast<i16>(x);
	hook.Part.vy = static_cast<i16>(y);
	hook.Part.vz = static_cast<i16>(z);
	hook.Offset = static_cast<i16>(part);
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(out), body, &hook);
}

// A model on a hook of another one (0x805E31B4), for example the gun of
// Hammerhead.
class CSm2DummyPart : public CSuper
{
	public:
		// @Ok
		CSm2DummyPart(const char* model, CSuper* owner, i32 hook)
		{
			mOwner = owner;
			mHook = hook;
			Spool_PSX(model, 0);
			this->InitItem(model);
			this->mFlags |= 0x480;
			this->mpLight = owner->mpLight;
			this->AttachTo(&MiscList);
		}
		// @Ok
		virtual ~CSm2DummyPart(void) OVERRIDE
		{
			char name[9];
			memcpy(name, PSXRegion[this->mRegion].Filename, 9);
			this->DeleteFrom(&MiscList);
			Spool_ClearPSX(name);
		}
		// @Ok
		// 0x805E32E4
		virtual void AI(void) OVERRIDE
		{
			hookPosition(&this->mPos, mOwner, mHook, 0, 0, 0);
			this->mAngles = mOwner->mAngles;
			M3d_BuildTransform(this);
		}

	private:
		CSuper* mOwner;
		i32 mHook;
};

// The glow around a fist of the Shocker (0x805E3350)
class CSm2ShockGlove : public CSuper
{
	public:
		// @Ok
		CSm2ShockGlove(void)
		{
			Spool_PSX("shglove", 0);
			this->InitItem("shglove");
			this->mFlags |= 0x800;
			this->mAngles.vx = static_cast<i16>(Rnd(0x1000));
			this->mAngles.vy = static_cast<i16>(Rnd(0x1000));
			this->mAngles.vz = static_cast<i16>(Rnd(0x1000));
			this->AttachTo(&MiscList);
		}
		// @Ok
		virtual ~CSm2ShockGlove(void) OVERRIDE
		{
			this->DeleteFrom(&MiscList);
			Spool_ClearPSX("shglove");
		}
		// @Ok
		// 0x805E3480
		virtual void AI(void) OVERRIDE
		{
			this->mAngles.vx += 200;
			this->mAngles.vy -= 200;
			this->mAngles.vz += 200;
			M3d_BuildTransform(this);
		}
};

// charlite.dat: rows of 0x74 bytes, the name in quotes and a light at 0x40
// (0x805E010C). A model without a row gets the light at 0x800B3F10.
// @Ok
static void readLight(const char* model, SLight* light)
{
	const u32 ROW = 0x74, LIGHT = 0x34;
	const u8* found = Sm2_ExeData(0x800B3F10, LIGHT);
	u32 size = 0;
	u8* data = Sm2_WadLoad("charlite.dat", &size);
	for (u32 at = 0; data && at + ROW <= size; at += ROW)
	{
		char name[0x40];
		memcpy(name, data + at + 1, sizeof(name) - 1);
		name[sizeof(name) - 1] = 0;
		if (char* quote = strchr(name, '"'))
			*quote = 0;
		if (Utils_CompareStrings(name, model))
		{
			found = data + at + 0x40;
			break;
		}
	}
	if (found && sizeof(*light) >= LIGHT)
		memcpy(light, found, LIGHT);
	delete[] data;
}

// @Ok
// 0x805E34C0
CSm2Dummy::CSm2Dummy(const char* name, i32 type, i32 y, i32 anim, const u32* tracks, i32 voice)
	: CDummy(name, static_cast<i16>(type), 4096, y, anim, 0, 0, 0, 0, 0, voice, 0)
{
	memset(mParts, 0, sizeof(mParts));
	memset(mArcs, 0, sizeof(mArcs));
	memset(mGlows, 0, sizeof(mGlows));
	u16** slots[5] = { &this->field_1A4, &this->field_1A8, &this->field_1AC, &this->field_1B0, &this->field_1B4 };
	for (i32 i = 0; i < 5; i++)
	{
		const u32 most = sizeof(mTracks[0]) / 2 - 1;
		u32 n = 0;
		for (; tracks && tracks[i] && n < most; n++)
		{
			mTracks[i][n] = static_cast<u16>(Sm2_ExeHalf(tracks[i] + 2 * n));
			if (mTracks[i][n] == 0xFFFF)
				break;
		}
		mTracks[i][n] = 0xFFFF;
		*slots[i] = n ? mTracks[i] : 0;
	}
	this->SelectNewTrack(0);

	if (type == TYPE_SPIDEY)
	{
		// other parts are hidden than in the first game
		this->field_194 = (this->field_194 & ~0x420) | 0x840;
	}
	if (type == 334)
		this->mFlags |= 0x480;
	if (this->mpLight)
	{
		mLight = *this->mpLight;
		readLight(name, &mLight);
		this->mpLight = &mLight;
	}
	this->field_1D8 = 1;
}

// @Ok
// 0x805E3824
CSm2Dummy::~CSm2Dummy(void)
{
	i32 i;
	for (i = 0; i < 3; i++)
		delete mParts[i];
	for (i = 0; i < SM2_MAX_ARCS; i++)
		delete mArcs[i];
	for (i = 0; i < 2; i++)
		delete mGlows[i];
}

// @Ok
void CSm2Dummy::ModelLoaded(void)
{
	i32 region = Spool_FindRegion("spidey");
	if (region >= 0)
		this->mRegion = static_cast<u8>(region);
}

const u32 EXE_ARCS = 0x805F3C78;   // i16 count, then rows of twelve i16
enum { ARC_FROM, ARC_TO, ARC_FLASH, ARC_COUNT, ARC_RGB, ARC_RGB2 = 7, ARC_SIZE = 10, ARC_SPREAD };

// The lightning around Hyper-Electro (0x805E2F54, 0x805E2944, 0x805E2BD4)
// @Ok
void CSm2Dummy::moveArcs(void)
{
	i32 rows = Sm2_ExeHalf(EXE_ARCS), next = 0;
	for (i32 row = 0; row < rows; row++)
	{
		i32 v[12];
		for (i32 k = 0; k < 12; k++)
			v[k] = Sm2_ExeHalf(EXE_ARCS + 2 + 24 * row + 2 * k);
		if (v[ARC_TO] == -1)
			continue;
		CVector from, to;
		hookPosition(&from, this, v[ARC_FROM], 0, 0, 0);
		hookPosition(&to, this, v[ARC_TO], 0, 0, 0);
		for (i32 i = 0; i < v[ARC_COUNT] && next < SM2_MAX_ARCS; i++, next++)
		{
			CWibbly* arc = mArcs[next];
			if (!arc)
			{
				i32 size = v[ARC_SIZE] * (i ? 2 : 1) + Rnd(v[ARC_SPREAD]) - v[ARC_SPREAD] / 2;
				arc = new CWibbly(static_cast<u8>(v[ARC_RGB]), static_cast<u8>(v[ARC_RGB + 1]),
					static_cast<u8>(v[ARC_RGB + 2]), 1, 3, 0, size, v[ARC_SIZE] >> 2,
					v[ARC_SIZE] >> 2, 0x1B8, 0x6E, 800, 0x93);
				arc->mProtected = 1;
				// thin lines without the bright core
				delete arc->field_48;
				arc->field_48 = 0;
				mArcs[next] = arc;
			}
			arc->mTrail = Rnd(2) < 1;
			if (arc->mTrail)
				continue;
			if (Rnd(100) == 1)
			{
				const i32* rgb = &v[Rnd(3) == 2 ? ARC_RGB2 : ARC_RGB];
				i32 length = M3dMaths_SquareRoot0(rgb[0] * rgb[0] + rgb[1] * rgb[1] + rgb[2] * rgb[2]);
				u8 c[3];
				for (i32 k = 0; k < 3; k++)
				{
					i32 value = rgb[k] + Rnd(length >> 2) - (length >> 3);
					c[k] = static_cast<u8>(value < 0 ? 0 : value > 255 ? 255 : value);
				}
				arc->SetRGB(c[0], c[1], c[2]);
			}
			arc->SetEndPoints(&from, &to);
		}
		if (Rnd(100) < v[ARC_FLASH])
			new CGlowFlash(&from, 5, 255, 255, 255, 1, 128, 100, 0, 1, 40, 0, 1, 10, 12, 8, 10, 10, 4);
	}
}

// @Ok
// 0x805E3D30
void CSm2Dummy::AI(void)
{
	// The effects of the first game's characters stay out, only Spider-Man
	// and his web are the same.
	u16 type = this->mType;
	if (type != TYPE_SPIDEY)
		this->mType = 0;
	CDummy::AI();
	this->mType = type;

	switch (type)
	{
		case TYPE_SPIDEY:
			if (this->field_1E0)
			{
				CVector top, bottom;
				hookPosition(&top, this, 10, 0, 0, 0);
				bottom = top;
				bottom.vy -= 0x1E3000;
				this->field_1E0->SetKnottedStartAndEnd(&top, &bottom);
			}
			break;

		case TYPE_HENCHMAN:
			if (this->mAnim == 7 && (this->mFrame == 6 || this->mFrame == 15))
			{
				CVector muzzle;
				hookPosition(&muzzle, this, this->mFrame == 6 ? 13 : 9, 0, 1000, -160);
				new CGlowFlash(&muzzle, 6, 255, 255, 255, 0, 255, 128, 0, 0, 7, 0, 1, 10, 32, 5, 16, 1, 1);
			}
			if (this->mAnim == 19 && this->mFrame == 30)
			{
				CSVector aim = this->mAngles;
				aim.vy += 0x400;
				CVector step, muzzle;
				Utils_GetVecFromMagDir(&step, -256, &aim);
				step >>= 8;
				hookPosition(&muzzle, this, 14, -120, 200, -400);
				for (i32 i = 0; i < 6; i++)
				{
					i32 speed = Rnd(3) + 4;
					CVector velocity;
					velocity.vx = step.vx * speed;
					velocity.vy = 0;
					velocity.vz = step.vz * speed;
					CGLineParticle* spark = new CGLineParticle(muzzle, velocity, 20, 1);
					spark->SetRGB0(48, 96, 48);
					spark->SetRGB1(0, 0, 0);
					spark->mCodeBGR0 |= 0x2000000;
				}
			}
			break;

		case TYPE_SHOCKER:
			for (i32 i = 0; i < 2; i++)
			{
				if (!mParts[i])
					mParts[i] = new CSm2ShockGlove();
				hookPosition(&mParts[i]->mPos, this, i ? 15 : 11, 0, 0, 0);
			}
			break;

		case TYPE_PLANE:
			if (!mParts[0])
			{
				mParts[0] = new CSm2DummyPart("tail01", this, 1);
				mParts[1] = new CSm2DummyPart("engine01", this, 0);
				mParts[2] = new CSm2DummyPart("engine02", this, 2);
			}
			break;

		case TYPE_HAMMERHEAD:
		{
			if (!mParts[0])
				mParts[0] = new CSm2DummyPart("hamgun", this, 0x11);
			// the gun has the same animations as he has
			CSuper* gun = static_cast<CSuper*>(mParts[0]);
			gun->mAnim = this->mAnim;
			gun->mFrame = this->mFrame;
			gun->mAnimMode = this->mAnimMode;
			gun->mAnimDir = this->mAnimDir;
			gun->mAnimFinished = this->mAnimFinished;
			gun->mTargetFrame = this->mTargetFrame;
			break;
		}

		case TYPE_HYPER:
			moveArcs();
			break;

		case TYPE_SAMURAI:
		{
			// the blade
			if (!mArcs[0])
			{
				mArcs[0] = new CWibbly(static_cast<u8>(Rnd(64) + 64), static_cast<u8>(Rnd(64) + 64),
					240, 1, 5, 0, 0x40, 8, 8, 0x1B8, 0x6E, 800, 0x93);
				mArcs[0]->mProtected = 1;
			}
			CVector from, to;
			hookPosition(&from, this, 16, 0, 0, 0);
			hookPosition(&to, this, 15, 0, 0, 0);
			mArcs[0]->SetEndPoints(&from, &to);
			// the eyes
			for (i32 i = 0; i < 2; i++)
			{
				if (!mGlows[i])
				{
					mGlows[i] = new CGlow(4, 1);
					mGlows[i]->mProtected = 1;
					mGlows[i]->SetCentreRGB(255, 50, 50);
					mGlows[i]->SetRGB(200, 0, 0);
					mGlows[i]->SetFringeRGB(0, 0, 0, 0);
					mGlows[i]->SetFringeWidth(0, 2);
					mGlows[i]->SetRadius(2);
				}
				hookPosition(&mGlows[i]->mPos, this, i ? 19 : 18, 0, 0, 0);
			}
			break;
		}

		default:
			break;
	}
}

// @Ok
// The drawing part of 0x805E5A4C
void CSm2Dummy::Render(void)
{
	M3dMaths_RotMatrixYXZ(&G_MIKE_CAMERA[0].Angles, &G_MIKE_CAMERA[0].Transform);
	TransMatrix(&G_MIKE_CAMERA[0].Transform, &G_MIKE_CAMERA[0].Position);
	M3d_RenderSetup(G_MIKE_CAMERA, &G_VIEWPORT, G_PDOUBLE_BUFFER->OrderingTable);
	i32 type = this->mType;
	if (type == 339 || type == 345 || type == 344 || type == 342)
		M3d_PreprocessPulsingColours(this->mRegion);
	if (type == 344 || type == TYPE_SHOCKER || type == 342 || type == TYPE_HYPER)
		M3d_PreprocessWibblyTextures(this->mRegion);
	M3d_Render(this);
	M3d_Render(BulletList);
	M3d_Render(MiscList);
	M3d_RenderCleanup();
	Bit_Display();
}
