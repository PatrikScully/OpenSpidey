#include "docock.h"
#include "my_patch.h"
#include "validate.h"
#include "trig.h"
#include "panel.h"
#include "ps2m3d.h"
#include "web.h"
#include "mem.h"
#include "utils.h"
#include "spidey.h"
#include "panel.h"

#include "spool.h"
#include "m3dutils.h"
#include "m3dcolij.h"
#include "camera.h"
#include "ps2redbook.h"
#include "ps2lowsfx.h"
#include "ps2funcs.h"

#include <cstring>

EXPORT SLight M3d_DocOckLight =
{
  { { -2430, -2228, -2430 }, { 2509, -2896, 1447 }, { -648, -3711, -1607 } },

  0,
  { { 3200, 1040, 2048 }, { 2720, 1600, 1920 }, { 2400, 2560, 2048 } },
  0,

  { 1200, 1200, 960 }
};


// @Ok
// @Matching
void DocOck_RelocatableModuleClear(void)
{
	CItem *pSearch = G_BADDY_LIST;

	while (pSearch)
	{
		CItem *pNext = pSearch->mNextItem;

		if (pSearch->mType == 308)
			delete pSearch;

		pSearch = pNext;
	}
}

// @Ok
// @Matching
void DocOck_RelocatableModuleInit(reloc_mod *pMod)
{
	pMod->mClearFunc = DocOck_RelocatableModuleClear;
	pMod->field_C[0] = DocOck_CreateDocOck;
}

// @Ok
INLINE i32* CDocOc::GetNewCommandBlock(u32 a1)
{
	i32* res = static_cast<i32*>(DCMem_New(4 * a1, 0, 1, 0, 1));
	res[a1 - 1] = 0;

	if (!this->field_4AC)
	{
		this->field_4AC = res;
	}
	else
	{
		i32* it = this->field_4AC;
		while (1)
		{
			if (!it[it[1] - 1])
				break;

			it = reinterpret_cast<i32*>(it[it[1] - 1]);
		}

		it[it[1] - 1] = reinterpret_cast<i32>(res);
	}

	return res;
}

// @Ok
CDocOc::~CDocOc(void)
{
	gBossRelated = 0;
	Panel_DestroyHealthBar();
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->KillAllCommandBlocks();

	for (i32 i = 0; i<4; i++)
	{
		if (this->field_530[i])
			Mem_Delete(this->field_530[i]);

		delete this->field_580[i];
		delete this->field_570[i];
	}
}

// @Ok
// @Matching
CDocOc::CDocOc(i16 *a2, i32 a3)
{
	u16 *LinksPointer = reinterpret_cast<u16*>(Trig_GetLinksPointer(a3));
	print_if_false(*LinksPointer == 1, "Error");
	Trig_GetPosition(&this->field_50C, LinksPointer[1]);

	this->field_4A8 = this->SquirtAngles(reinterpret_cast<i16*>(this->SquirtPos(a2)));

	this->InitItem("docock");

	this->mFlags |= 0x480;
	this->mCBodyFlags &= 0xFFEF;

	this->mpLight = &M3d_DocOckLight;

	this->mHealth = 600;
	this->mRMinor = 0;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));

	this->field_1F4 = a3;
	this->mNode = a3;
	this->mType = 308;
	this->field_31C.bothFlags = 1;

	this->field_554 = 4;
	this->field_4EC = 1;
	this->field_324 = 25;
	this->field_21E = 100;

	if (gWhatIf)
	{
		this->mFlags |= 0x200;
		this->mScale.vx = 2048;
		this->mScale.vy = 2048;
		this->mScale.vz = 2048;

		this->field_21E = 50;
	}

	Panel_CreateHealthBar(this, 308);
	this->field_194 = 0xFFFC0000;
	this->field_198 = 0x3FFF;
}

// @Ok
void DocOck_CreateDocOck(const u32 *stack, u32 *result)
{
	i16* v2 = reinterpret_cast<i16*>(*stack);
	i32 v3 = static_cast<i32>(stack[1]);

	*result = reinterpret_cast<u32>(new CDocOc(v2, v3));
}

// @Ok
void CDocOc::RenderClaws(void)
{
	M3d_Render(this->field_570[0]);
}

// @Ok
void INLINE CDocOc::PlaySingleAnim(unsigned int a2, int a3, int a4)
{
	this->field_4C4 = 0;
	this->RunAnim(a2, a3, a4);
}


// @Ok
void CDocOc::PlayIdleOrGloatAnim(void)
{
	if ((this->field_218 & 8) == 0)
	{
		if (!this->field_554)
		{
			this->PlaySingleAnim(32, 0, -1);
		}
		else
		{
			this->CalculateStage();
			if (this->field_55C <= 600 && G_MECHLIST_PLAYER->mHealth > 0)
			{
				if (this->field_550 == 1)
					this->PlaySingleAnim(5, 0, -1);
				else
					this->PlaySingleAnim(0, 0, -1);
			}
			else
			{
				if (this->field_550 == 1)
					this->PlaySingleAnim(35, 0, -1);
				else
					this->PlaySingleAnim(1, 0, -1);

				this->field_55C = 0;
				this->field_31C.bothFlags = 0x8000;
				this->dumbAssPad = 0;
			}
		}
	}
}

// @Ok
INLINE void CDocOc::Gloat(void)
{
	if (this->mAnimFinished)
	{
		this->field_31C.bothFlags = 2;
		this->dumbAssPad = 0;
		this->PlayIdleOrGloatAnim();
	}
}

// @Ok
// @Matching
INLINE i32* CDocOc::KillCommandBlock(i32* a1)
{
	i32* res = reinterpret_cast<i32*>(a1[a1[1]-1]);

	if (this->field_4AC == a1)
	{
		this->field_4AC = res;
	}
	else
	{
		i32* it = this->field_4AC;

		while (it)
		{
			if (a1 == reinterpret_cast<i32*>(it[it[1]-1]))
			{
				it[it[1]-1] = reinterpret_cast<i32>(res);
				break;
			}

			it = reinterpret_cast<i32*>(it[it[1]-1]);
		}
	}

	Mem_Delete(reinterpret_cast<void*>(a1));
	return res;
}

// @Ok
// @Matching
INLINE void CDocOc::KillAllCommandBlocks(void)
{
	for (int* cur = this->field_4AC; cur; cur = this->KillCommandBlock(cur))
		;
	this->field_4AC = 0;
}

// @Ok
void CDocOc::TakeHit(void)
{
	CTrapWebEffect *pWeb;
	switch (this->dumbAssPad)
	{
		case 0:

			pWeb = reinterpret_cast<CTrapWebEffect*>(
					Mem_RecoverPointer(&this->field_104));

			if (pWeb)
				pWeb->Burst();

			this->field_104.pWhatever = 0;

			if (this->field_218 & 0x10)
			{
				this->PlaySingleAnim(0x1C, 0, -1);
			}
			else if (this->field_218 & 0x20)
			{
				this->PlaySingleAnim(0x1D, 0, -1);
			}
			else if (this->field_218 & 0x40)
			{
				this->PlaySingleAnim(0x1E, 0, -1);
			}
			else
			{
				this->PlaySingleAnim(0x1B, 0, -1);
			}

			this->dumbAssPad++;

			break;
		case 1:
			if (this->mAnimFinished)
			{
				this->PlayIdleOrGloatAnim();
				this->field_31C.bothFlags = 1024;
				this->dumbAssPad = 1;
			}
			break;
	}
}

// @Ok
INLINE void CDocOc::CalculateStage(void)
{
	if (this->mHealth > 400)
	{
		this->field_550 = 1;
	}
	else if (this->mHealth > 200)
	{
		this->field_550 = 2;
	}
	else
	{
		this->field_550 = 3;
	}
}

// @Ok
void CDocOc::HangAndGetBeaten(void)
{

	if (this->mAnimFinished)
	{
		if (this->mAnim == 23 || this->mAnim == 32)
		{
			this->PlaySingleAnim(0x17, 0, -1);
		}
		else
		{
			this->PlaySingleAnim(0x20, 0, -1);
		}
	}

	switch(this->dumbAssPad)
	{
		case 0:
			this->mCBodyFlags |= 0x10;
			this->mRMinor = 100;
			this->dumbAssPad = 1;
			break;
		case 1:
			if (!this->field_4B8)
			{
				this->mCBodyFlags &= 0xFFEF;
				this->mRMinor = 0;

				if (this->field_104.pWhatever)
				{
					CTrapWebEffect *pWeb = reinterpret_cast<CTrapWebEffect*>(
							Mem_RecoverPointer(&this->field_104));

					if (pWeb)
						pWeb->Burst();

					this->field_104.pWhatever = 0;
				}

				this->PlaySingleAnim(0x18, 0, -1);
				this->field_31C.bothFlags = 2048;
				this->dumbAssPad = 0;
			}
			break;
	}
}

// @Ok
// @Note: verified against IDA decompile of CDocOc::Initialise (0x436980, in
// spideypc_names.txt). The original fully inlines this walk of ControlBaddyList into
// Initialise (there is no standalone machine code for ResolveSwitches to compare
// against), same as the other single-caller CDocOc members in this file, so this is
// marked INLINE like them. mNextItem (offset 0x20) and mType (offset 0x38) match CItem
// in ob.h.
INLINE void CDocOc::ResolveSwitches(void)
{
	i32 index = 0;
	for (CBaddy* pBaddy = reinterpret_cast<CBaddy*>(G_CONTROL_BADDY_LIST);
			pBaddy;
			pBaddy = reinterpret_cast<CBaddy*>(pBaddy->mNextItem))
	{
		if (pBaddy->mType == 407)
		{
			this->field_4FC[index++] = reinterpret_cast<CSwitch*>(pBaddy);
		}
	}

	print_if_false(index == 4, "Error");
}

// @Ok
// @Note: verified field by field against IDA decompile of 0x436980, including the
// inlined ResolveSwitches loop, the field_31C/dumbAssPad/mShadowPos order, and the
// CalculateStage thresholds.
void CDocOc::Initialise(void)
{
	this->field_518 = 455;
	this->ResolveSwitches();
	this->field_4EC = 1;
	this->field_4F4 = Rnd(4);

	print_if_false(this->field_4FC[0]->field_100 == 1, "Error0");
	print_if_false(this->field_4FC[1]->field_100 == 1, "Error1");
	print_if_false(this->field_4FC[2]->field_100 == 1, "Error2");
	print_if_false(this->field_4FC[3]->field_100 == 1, "Error3");

	this->field_31C.bothFlags = 0x10000;
	this->dumbAssPad = 0;
	this->mShadowPos.vy = Utils_GetGroundHeight(&this->mPos, 0, 0x2000, 0);
	if (this->mShadowPos.vy != -1)
	{
		this->mPos.vy = this->mShadowPos.vy - (this->field_21E << 12);
	}

	this->CalculateStage();
}

// @NotOk
// 0x438B50, behaviour follows the original, register diffs not checked.
// Cubic bezier in integer maths from four control points (model units,
// relative to mPos) into a ribbon spine, stepping by field_518.
void CDocOc::UniformCurveTesselator(CVector* pControl, u32 numPoints,
		SSimpleRibbonParams* pOut)
{
	pOut[0].mPos = (pControl[0] << 12) + this->mPos;
	pOut[numPoints - 1].mPos = (pControl[3] << 12) + this->mPos;

	i32 t = 0;
	for (u32 i = 1; i < numPoints - 1; i++)
	{
		i32 x = 0;
		i32 y = 0;
		i32 z = 0;

		t += this->field_518;

		i32 s = 4096 - t;
		i32 s2 = (s * s) >> 12;
		i32 weight = ((4096 - t) * s2) >> 12;

		for (u32 c = 0; c < 4; c++)
		{
			CVector* pPos = &pControl[c];
			x += weight * pPos->vx;
			z += weight * pPos->vz;
			y += weight * pPos->vy;

			if (c == 0)
				weight = (3 * t * s2) >> 12;
			else if (c == 1)
				weight = (t * ((3 * t * s) >> 12)) >> 12;
			else if (c == 2)
				weight = (t * ((t * t) >> 12)) >> 12;
		}

		pOut[i].mPos.vx = this->mPos.vx + x;
		pOut[i].mPos.vy = y + this->mPos.vy;
		pOut[i].mPos.vz = z + this->mPos.vz;
	}
}

// Model hooks of the four arms, seven per arm (two bezier halves).
static const i16 gDocOckBossArmHooks[4][7] =
{
	{ 18, 19, 20, 21, 22, 23, 24 },
	{ 32, 33, 34, 35, 36, 37, 38 },
	{ 25, 26, 27, 28, 29, 30, 31 },
	{ 39, 40, 41, 42, 43, 44, 45 },
};

// @NotOk
// 0x435E40, behaviour follows the original (the unrolled hook reads are
// written as a loop), register diffs not checked.
void CDocOc::BuildArms(void)
{
	for (i32 ribbon = 0; ribbon < 4; ribbon++)
	{
		if (!this->field_580[ribbon])
		{
			this->field_580[ribbon] = new CSimpleTexturedRibbon(18);
			this->field_580[ribbon]->SetTexture(
					Spool_FindTextureEntry(const_cast<char*>("doc_arms1")));
			this->field_580[ribbon]->SetOpaque();
			this->field_580[ribbon]->SetRGB(128, 128, 128);
			this->field_580[ribbon]->mProtected = 1;

			for (i32 point = 0; point < 19; point++)
				this->field_580[ribbon]->field_44[point].mWidth = 10;
		}
	}

	CVector control[4];

	SHook hook;
	hook.Part.vx = 0;
	hook.Part.vy = 0;
	hook.Part.vz = 0;

	for (i32 arm = 0; arm < 4; arm++)
	{
		const i16* pHooks = gDocOckBossArmHooks[arm];

		for (i32 h = 0; h < 4; h++)
		{
			hook.Offset = pHooks[h];
			M3dUtils_GetDynamicHookPosition(
					reinterpret_cast<VECTOR*>(&control[h]), this, &hook);
			control[h] -= this->mPos;
			control[h] >>= 12;
		}

		this->UniformCurveTesselator(control, 10, this->field_580[arm]->field_44);

		control[0] = control[3];

		for (i32 h2 = 1; h2 < 4; h2++)
		{
			hook.Offset = pHooks[h2 + 3];
			M3dUtils_GetDynamicHookPosition(
					reinterpret_cast<VECTOR*>(&control[h2]), this, &hook);
			control[h2] -= this->mPos;
			control[h2] >>= 12;
		}

		this->UniformCurveTesselator(control, 10, &this->field_580[arm]->field_44[9]);
	}

	// the claws at the arm tips, chained so RenderClaws draws all four
	for (i32 claw = 3; claw >= 0; claw--)
	{
		if (!this->field_570[claw])
		{
			this->field_570[claw] = new CBody();
			this->field_570[claw]->InitItem(G_OBJ_FILE);
			this->field_570[claw]->mFlags &= ~2;
			this->field_570[claw]->mModel =
				Spool_GetModel(0xCAB96557, G_OBJ_FILE_REGION);

			if (claw == 3)
				this->field_570[3]->mNextItem = 0;
			else
				this->field_570[claw]->mNextItem = this->field_570[claw + 1];
		}

		this->field_570[claw]->mPos = this->field_580[claw]->field_44[18].mPos;
		Utils_CalcAim(&this->field_570[claw]->mAngles,
				&this->field_580[claw]->field_44[17].mPos,
				&this->field_580[claw]->field_44[18].mPos);
	}
}

// @NotOk
// 0x435580, behaviour follows the original, register diffs not checked.
// Selects the spine points of one arm that can hit the player. count is the
// number of bits set in mask; 0, 0 turns the arm off.
void CDocOc::TrackArm(u32 arm, u32 count, i32 mask)
{
	print_if_false(arm < 4, "Bad arm");
	this->field_520[arm] = mask;

	if (this->field_530[arm])
	{
		Mem_Delete(this->field_530[arm]);
		this->field_530[arm] = 0;
	}

	if (count)
	{
		this->field_530[arm] = static_cast<CVector*>(
				DCMem_New(count * sizeof(CVector), 0, 1, 0, 1));
		this->field_520[arm] |= 0x80000000;
	}
}

// Arm hit sphere size, the sweep radius grows from the near value to the far
// value between the two distances. Only DoArmCollision reads them.
static i32 * const gDocOckArmRadius = (i32*)0x00549FAC;
static i32 * const gDocOckArmNearDist = (i32*)0x00549FB0;
static i32 * const gDocOckArmFarDist = (i32*)0x00549FB4;
static i32 * const gDocOckArmNearRadius = (i32*)0x00549FB8;
static i32 * const gDocOckArmFarRadius = (i32*)0x00549FBC;

// @NotOk
// 0x4353A0, behaviour follows the original, register diffs not checked.
// Sweeps every tracked spine point from its last position to the current one
// and marks the points that crossed the player.
void CDocOc::DoArmCollision(void)
{
	for (i32 arm = 0; arm < 4; arm++)
	{
		this->field_540[arm] = 0;
		if (!this->field_520[arm])
			continue;

		i32 k = 0;
		for (i32 point = 0; point < 19; point++)
		{
			if (!(this->field_520[arm] & (1 << point)))
				continue;

			// first frame, only remember where the point is
			if (this->field_520[arm] & 0x80000000)
			{
				this->field_530[arm][k] = this->field_580[arm]->field_44[point].mPos;
				k++;
				continue;
			}

			CVector hitPos;
			G_LINE_TO_SPHERE_IGNORE_RADIUS = 1;
			CVector delta = this->field_530[arm][k] - this->mPos;
			i32 len = delta.Length();

			i32 radius;
			if (len >= *gDocOckArmFarDist)
			{
				radius = *gDocOckArmFarRadius;
			}
			else if (len <= *gDocOckArmNearDist)
			{
				radius = *gDocOckArmNearRadius;
			}
			else
			{
				print_if_false(*gDocOckArmNearDist < *gDocOckArmFarDist,
						"Bad ArmCollSettings.");
				radius = *gDocOckArmNearRadius
					+ (*gDocOckArmFarRadius - *gDocOckArmNearRadius)
					* (len - *gDocOckArmNearDist)
					/ (*gDocOckArmFarDist - *gDocOckArmNearDist);
			}
			*gDocOckArmRadius = radius;

			CBody* pBody = M3dColij_LineToSphere(
					&this->field_530[arm][k],
					&this->field_580[arm]->field_44[point].mPos,
					&hitPos,
					G_MECHLIST_PLAYER,
					0,
					radius);
			G_LINE_TO_SPHERE_IGNORE_RADIUS = 0;

			if (pBody)
				this->field_540[arm] |= 1 << point;

			this->field_530[arm][k] = this->field_580[arm]->field_44[point].mPos;
			k++;
		}

		this->field_520[arm] &= 0x7FFFFFFF;
	}
}

// @NotOk
// 0x434F50, behaviour follows the original, register diffs not checked.
void CDocOc::PlayXA(i32 channel, i32 track, i32 chance)
{
	if (Rnd(100) <= chance)
		Redbook_XAPlayPos(channel, track, &this->mPos, 0);
}

// @NotOk
// 0x434F90, behaviour follows the original, register diffs not checked.
// Footsteps and arm clanks, keyed on the frame of the current animation.
// field_4C4 remembers which ones already played.
void CDocOc::PlaySounds(void)
{
	switch (this->mAnim)
	{
		case 10:
			if (!(this->field_4C4 & 1) && this->mFrame >= 4)
			{
				SFX_PlayPos((Rnd(3) + 235) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 1;
			}
			else if (!(this->field_4C4 & 2) && this->mFrame >= 50)
			{
				SFX_PlayPos((Rnd(2) + 233) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 2;
			}
			else if (!(this->field_4C4 & 4) && this->mFrame >= 54)
			{
				SFX_PlayPos((Rnd(3) + 235) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 4;
			}
			break;
		case 11:
			if (!(this->field_4C4 & 1) && this->mFrame >= 8)
			{
				SFX_PlayPos((Rnd(3) + 235) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 1;
			}
			break;
		case 12:
		case 13:
			if (!(this->field_4C4 & 1) && this->mFrame >= 0)
			{
				SFX_PlayPos((Rnd(2) + 233) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 1;
			}
			else if (!(this->field_4C4 & 2) && this->mFrame >= 8)
			{
				SFX_PlayPos((Rnd(3) + 235) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 2;
			}
			else if (!(this->field_4C4 & 4) && this->mFrame >= 14)
			{
				SFX_PlayPos((Rnd(2) + 233) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 4;
			}
			else if (!(this->field_4C4 & 8) && this->mFrame >= 22)
			{
				SFX_PlayPos((Rnd(3) + 235) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 8;
			}
			// fall through
		case 16:
			if (!(this->field_4C4 & 1) && this->mFrame >= 4)
			{
				SFX_PlayPos((Rnd(3) + 235) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 1;
			}
			break;
		case 17:
		case 18:
			if (!(this->field_4C4 & 1) && this->mFrame >= 0)
			{
				SFX_PlayPos((Rnd(3) + 230) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 1;
			}
			else if (!(this->field_4C4 & 2) && this->mFrame >= 8)
			{
				SFX_PlayPos((Rnd(3) + 235) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 2;
			}
			else if (!(this->field_4C4 & 4) && this->mFrame >= 16)
			{
				SFX_PlayPos((Rnd(3) + 230) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 4;
			}
			else if (!(this->field_4C4 & 8) && this->mFrame >= 24)
			{
				SFX_PlayPos((Rnd(3) + 235) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 8;
			}
			break;
		case 36:
			if (!(this->field_4C4 & 1) && this->mFrame >= 4)
			{
				SFX_PlayPos((Rnd(3) + 235) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 1;
			}
			else if (!(this->field_4C4 & 2) && this->mFrame >= 64)
			{
				SFX_PlayPos((Rnd(3) + 235) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 2;
			}
			break;
		case 37:
		case 39:
			if (!(this->field_4C4 & 1) && this->mFrame >= 4)
			{
				SFX_PlayPos((Rnd(3) + 235) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 1;
			}
			else if (!(this->field_4C4 & 2) && this->mFrame >= 34)
			{
				SFX_PlayPos((Rnd(3) + 235) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 2;
			}
			else if (!(this->field_4C4 & 4) && this->mFrame >= 54)
			{
				SFX_PlayPos((Rnd(3) + 235) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 4;
			}
			else if (!(this->field_4C4 & 8) && this->mFrame >= 84)
			{
				SFX_PlayPos((Rnd(3) + 235) | 0x8000, &this->mPos, 0);
				this->field_4C4 |= 8;
			}
			break;
	}
}

// @NotOk
// 0x4347F0, behaviour follows the original, register diffs not checked.
// Interpreter of the intro script: delay, command, arguments. Commands that
// take time become blocks in field_4AC. Skipping the scene drops the script
// and jumps to the node from command 16.
void CDocOc::SynthesizeAnalogueInput(void)
{
	this->field_4A0 += this->field_80;

	if (G_SUBMARINER_DIE_RELATED)
	{
		this->field_4A4 = 0;
		this->KillAllCommandBlocks();

		if (this->field_4B4)
		{
			Trig_GetPosition(&this->mPos, this->field_4B4);
			u16* pLinks = reinterpret_cast<u16*>(Trig_GetLinksPointer(this->field_4B4));
			if (pLinks[0])
			{
				CVector target;
				Trig_GetPosition(&target, pLinks[1]);
				target.vy = this->mPos.vy;
				Utils_CalcAim(&this->mAngles, &this->mPos, &target);
			}
		}
	}

	while (this->field_4A4)
	{
		i32 delay = *this->field_4A8;
		if (delay != -1 && static_cast<u32>(delay) > static_cast<u32>(this->field_4A0))
			break;

		this->field_4A8++;
		this->field_4A0 = 0;

		switch (*this->field_4A8++)
		{
			case 1:
			{
				CVector pos;
				Trig_GetPosition(&pos, *this->field_4A8++);
				i32 height = Utils_GetGroundHeight(&pos, 0, 2048, 0);
				this->mPos.vx = pos.vx;
				this->mPos.vy = height - (this->field_21E << 12);
				this->mPos.vz = pos.vz;
				break;
			}
			case 4:
			{
				i32 a = *this->field_4A8++;
				i32 b = *this->field_4A8++;
				i32 c = *this->field_4A8++;
				Redbook_XAPlay(a, b, c);
				break;
			}
			case 6:
			{
				i32 anim = *this->field_4A8++;
				i32 time = *this->field_4A8++;
				i32* pBlock = this->GetNewCommandBlock(5);
				pBlock[0] = 6;
				pBlock[1] = 5;
				pBlock[2] = anim;
				pBlock[3] = time + this->field_80;
				break;
			}
			case 8:
			{
				i32 value = *this->field_4A8++;
				i32 time = *this->field_4A8++;
				i32* pBlock = this->GetNewCommandBlock(5);
				pBlock[0] = 8;
				pBlock[1] = 5;
				pBlock[2] = value;
				pBlock[3] = time + this->field_80;
				break;
			}
			case 15:
			{
				i32 anim = *this->field_4A8++;
				i32* pBlock = this->GetNewCommandBlock(3);
				pBlock[0] = 15;
				pBlock[1] = 3;
				this->field_4A4 = 0;
				if (this->mAnim != anim || this->mAnimFinished)
					this->RunAnim(anim, 0, -1);
				break;
			}
			case 16:
				this->field_4B4 = *this->field_4A8++;
				break;
			case 255:
				this->field_4A4 = 0;
				break;
		}
	}

	i32* pBlock = this->field_4AC;
	while (pBlock)
	{
		switch (pBlock[0])
		{
			case 6:
			{
				i32 time = pBlock[3] - this->field_80;
				i32 anim = pBlock[2];
				if (time < 0)
				{
					pBlock = this->KillCommandBlock(pBlock);
				}
				else
				{
					pBlock[3] = time;
					if (this->mAnimFinished || this->mAnim != anim)
						this->RunAnim(anim, 0, -1);
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				break;
			}
			case 8:
			{
				i32 time = pBlock[3] - this->field_80;
				if (time < 0)
				{
					pBlock = this->KillCommandBlock(pBlock);
					this->field_4B0 = 0;
				}
				else
				{
					this->mFlags |= 4;
					pBlock[3] = time;
					this->field_4B0 = pBlock[2];
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				break;
			}
			case 15:
				if (this->mInputFlags & 1)
				{
					this->mInputFlags &= 0xFFFE;
					pBlock = this->KillCommandBlock(pBlock);
					this->field_4A4 = 1;
				}
				else
				{
					if (this->mAnimFinished)
						this->RunAnim(this->mAnim, 0, -1);
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				break;
			default:
				print_if_false(0, "Bad command");
				break;
		}
	}

	if (!this->field_4AC && !this->field_4A4)
		this->field_49D = 0;
}

// @NotOk
// 0x434E80, behaviour follows the original, register diffs not checked.
// The intro scene. When the script ends the boss camera takes over.
void CDocOc::FollowDirections(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_49D = 1;
			this->field_4A4 = 1;
			this->dumbAssPad = 1;
			// fall through
		case 1:
			if (this->field_49D)
			{
				this->SynthesizeAnalogueInput();
				break;
			}

			G_CAMERA_LIST->SetMode(CAMERAMODE_LOOKAROUND);
			print_if_false(1, "bad value send to BossCamSpinRate");
			G_CAMERA_LIST->field_2A4 = 127;
			print_if_false(1, "bad value send to BossCamStationaryRadius");
			G_CAMERA_LIST->field_2A8 = 128;
			G_CAMERA_LIST->SetTripodInterpolation(4, 8, 4);

			gBossRelated = reinterpret_cast<i32>(this);
			this->field_31C.bothFlags = 2;
			this->dumbAssPad = 0;
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}
}

// @NotOk
// 0x436AD0, behaviour follows the original, register diffs not checked.
// Waits a random time and picks the attack for the current stage. With all
// switches flicked it staggers and gets shocked instead (state 0x1000).
void CDocOc::SelectAttack(void)
{
	this->CalculateStage();

	if (this->field_558 <= 0)
	{
		if (this->field_218 & 8)
		{
			this->field_218 &= ~8;
			if (!this->field_554)
			{
				this->field_558 = this->field_80;
				return;
			}
		}

		u8 finished = this->mAnimFinished;
		if (finished)
		{
			this->mAnimSpeed = 0x10000;
			this->PlayIdleOrGloatAnim();
			if (this->field_31C.bothFlags == 0x8000)
				return;
		}

		switch (this->dumbAssPad)
		{
			case 0:
			{
				if (!this->field_554)
				{
					this->field_31C.bothFlags = 0x400;
					this->dumbAssPad = 0;
					return;
				}

				this->field_218 |= 1;
				this->realRegisterArr[0] = Rnd(60) + 60;
				if (!G_DIFFICULTY_LEVEL)
					this->realRegisterArr[0] *= 2;
				this->dumbAssPad++;
			}
			// fall through
			case 1:
			{
				if (!finished && this->realRegisterArr[0] <= this->field_80)
					this->realRegisterArr[0] = this->field_80 + 1;

				i32 left = this->realRegisterArr[0] - this->field_80;
				if (left > 0)
				{
					this->realRegisterArr[0] = left;
					break;
				}

				switch (this->field_550)
				{
					case 1:
						this->field_31C.bothFlags = 32;
						this->dumbAssPad = 0;
						break;
					case 2:
						this->field_31C.bothFlags = 128;
						this->dumbAssPad = 0;
						break;
					case 3:
						this->field_31C.bothFlags = 512;
						this->dumbAssPad = 0;
						break;
					default:
						print_if_false(0, "Shouldn't get here");
						break;
				}
				break;
			}
			default:
				print_if_false(0, "Unknown substate");
				break;
		}
	}
	else
	{
		this->field_558 += this->field_80;
		if (this->field_558 <= 60)
		{
			if (this->mAnimFinished)
				this->PlaySingleAnim(this->field_550 == 1 ? 5 : 0, 0, -1);
		}
		else
		{
			this->field_558 = 0;
			this->mAnimSpeed = 0x10000;
			this->PlaySingleAnim(this->field_550 == 1 ? 42 : 21, 0, -1);
			this->field_31C.bothFlags = 0x1000;
			this->field_218 &= ~1;
			this->dumbAssPad = 0;
		}
	}
}

// XA lines, channel and track pairs. Original tables at 0x549F1C and 0x549F8C.
static const i32 gDocOckZeroArmXA[28] =
{
	68, 13, 68, 14, 68, 15, 37, 11, 37, 12, 37, 13, 37, 14,
	37, 15, 38, 0, 38, 1, 38, 10, 38, 11, 38, 12, 38, 13
};
static const i32 gDocOckHitXA[4] = { 69, 2, 69, 3 };

// @Bogus
// Every attack does this inline when an arm touches the player.
INLINE void CDocOc::HitPlayer(i32 damage)
{
	SHitInfo hit;
	hit.field_0 = 12;
	hit.field_8 = damage;
	hit.field_4 = 20;

	VECTOR dir;
	dir.vx = (G_MECHLIST_PLAYER->mPos.vx - this->mPos.vx) >> 12;
	dir.vy = 0;
	dir.vz = (G_MECHLIST_PLAYER->mPos.vz - this->mPos.vz) >> 12;
	VectorNormal(&dir, reinterpret_cast<VECTOR*>(&hit.field_C));

	G_MECHLIST_PLAYER->Hit(&hit);

	i32 line = Rnd(4) & 0xFE;
	this->PlayXA(gDocOckHitXA[line], gDocOckHitXA[line + 1], 60);
}

// @Bogus
// Start of the arm attacks, inline in each of them: the history index moves
// back to 25 and the attack time counts up.
INLINE void CDocOc::AttackTick(void)
{
	Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);

	if (static_cast<u32>(this->field_324) < 25)
		this->field_324++;
	else if (static_cast<u32>(this->field_324) > 25)
		this->field_324--;

	this->field_55C += this->field_80;
}

// @NotOk
// 0x4385B0, behaviour follows the original, register diffs not checked.
// No switch left to protect: all four arms slam the ground at once.
void CDocOc::ZeroArmStandardAttack(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			i32 line = Rnd(28) & 0xFE;
			this->PlayXA(gDocOckZeroArmXA[line], gDocOckZeroArmXA[line + 1], 60);
			this->dumbAssPad++;
			break;
		}
		case 1:
			if (this->mFrame >= 16)
			{
				this->TrackArm(0, 5, 0x7C000);
				this->TrackArm(1, 5, 0x7C000);
				this->TrackArm(2, 5, 0x7C000);
				this->TrackArm(3, 5, 0x7C000);
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->field_540[0] || this->field_540[1]
					|| this->field_540[2] || this->field_540[3])
			{
				this->HitPlayer(8);
			}

			if (this->mAnimFinished)
			{
				if (this->mAnim == 24)
				{
					this->PlaySingleAnim(25, 0, -1);
				}
				else
				{
					this->CalculateStage();
					this->PlaySingleAnim(this->field_550 == 1 ? 41 : 26, 0, -1);
					this->field_218 |= 1;
					this->TrackArm(0, 0, 0);
					this->TrackArm(1, 0, 0);
					this->TrackArm(2, 0, 0);
					this->TrackArm(3, 0, 0);
					this->dumbAssPad++;
				}
			}
			break;
		case 3:
			if (this->mAnimFinished)
			{
				this->field_568++;
				this->field_554 = 4;
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
				this->PlayIdleOrGloatAnim();
			}
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}
}

// @NotOk
// 0x437430, behaviour follows the original, register diffs not checked.
void CDocOc::ThreeArmStandardAttack(void)
{
	this->AttackTick();

	switch (this->dumbAssPad)
	{
		case 0:
			this->realRegisterArr[1] = 30;
			this->realRegisterArr[2] = 52;
			this->PlaySingleAnim(10, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame >= this->realRegisterArr[1])
			{
				this->field_218 &= ~1;
				this->TrackArm(0, 3, 0x70000);
				this->TrackArm(1, 3, 0x70000);
				this->TrackArm(2, 3, 0x70000);
				this->TrackArm(3, 3, 0x70000);
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->realRegisterArr[2] && this->mFrame >= this->realRegisterArr[2])
			{
				this->TrackArm(0, 0, 0);
				this->TrackArm(1, 0, 0);
				this->TrackArm(2, 0, 0);
				this->TrackArm(3, 0, 0);
				this->realRegisterArr[2] = 0;
				this->field_218 |= 2;
			}

			if (this->field_540[0] | this->field_540[1]
					| this->field_540[2] | this->field_540[3])
			{
				this->HitPlayer(10);
				this->realRegisterArr[3] = 1;
			}

			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 2;
				this->field_218 = (this->field_218 & ~3) | 1;
				this->dumbAssPad = 0;
				this->PlayIdleOrGloatAnim();
			}
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}
}

// @NotOk
// 0x437870, behaviour follows the original, register diffs not checked.
// One arm at a time: register 0 is the arm, 1 the frame it starts to hit,
// 2 the frame it stops.
void CDocOc::TwoArmStandardAttack(void)
{
	this->AttackTick();

	switch (this->dumbAssPad)
	{
		case 0:
			this->PlaySingleAnim(11, 0, -1);
			this->realRegisterArr[0] = 0;
			this->realRegisterArr[1] = 5;
			this->realRegisterArr[2] = 99;
			this->realRegisterArr[3] = 0;
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame >= this->realRegisterArr[1])
			{
				this->TrackArm(this->realRegisterArr[0], 1, 0x40000);
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->field_540[this->realRegisterArr[0]])
			{
				this->HitPlayer(8);
				this->realRegisterArr[3] = 1;
			}

			if (this->mAnimFinished)
			{
				if ((this->field_218 & 8) || this->field_55C > 180)
					this->realRegisterArr[3] = 1;

				switch (this->mAnim)
				{
					case 11:
						this->PlaySingleAnim(12, 0, -1);
						this->realRegisterArr[2] = this->mFrame;
						break;
					case 12:
					{
						this->TrackArm(this->realRegisterArr[0], 0, 0);
						i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
						if (this->realRegisterArr[3] || dist <= 450)
						{
							this->PlaySingleAnim(14, 0, -1);
							this->dumbAssPad++;
							return;
						}
						this->PlaySingleAnim(13, 0, -1);
						this->realRegisterArr[2] = this->mFrame;
						break;
					}
					case 13:
					{
						this->TrackArm(this->realRegisterArr[0], 0, 0);
						i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
						if (this->realRegisterArr[3] || dist <= 450)
						{
							this->PlaySingleAnim(15, 0, -1);
							this->dumbAssPad++;
							return;
						}
						this->PlaySingleAnim(12, 0, -1);
						this->realRegisterArr[2] = this->mFrame;
						break;
					}
				}
			}

			if (this->mFrame >= this->realRegisterArr[2])
			{
				this->dumbAssPad--;
				this->TrackArm(this->realRegisterArr[0], 0, 0);

				switch (this->realRegisterArr[0])
				{
					case 0:
						this->realRegisterArr[0] = 3;
						this->realRegisterArr[1] = 3;
						this->realRegisterArr[2] = 14;
						break;
					case 1:
						this->realRegisterArr[0] = 0;
						this->realRegisterArr[1] = 17;
						this->realRegisterArr[2] = 28;
						break;
					case 2:
						this->realRegisterArr[0] = 1;
						this->realRegisterArr[1] = 3;
						this->realRegisterArr[2] = 14;
						break;
					case 3:
						this->realRegisterArr[0] = 2;
						this->realRegisterArr[1] = 17;
						this->realRegisterArr[2] = 28;
						break;
				}
			}
			break;
		case 3:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
				this->PlayIdleOrGloatAnim();
			}
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}
}

// @NotOk
// 0x437EA0, behaviour follows the original, register diffs not checked.
// Like TwoArmStandardAttack with a longer part of the arm able to hit and a
// different arm order.
void CDocOc::OneArmStandardAttack(void)
{
	this->AttackTick();

	switch (this->dumbAssPad)
	{
		case 0:
			this->PlaySingleAnim(16, 0, -1);
			this->realRegisterArr[0] = 0;
			this->realRegisterArr[1] = 7;
			this->realRegisterArr[2] = 99;
			this->realRegisterArr[3] = 0;
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame >= this->realRegisterArr[1])
			{
				this->TrackArm(this->realRegisterArr[0], 6, 0x7E000);
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->field_540[this->realRegisterArr[0]])
			{
				this->HitPlayer(8);
				this->realRegisterArr[3] = 1;
			}

			if (this->mAnimFinished)
			{
				if ((this->field_218 & 8) || this->field_55C > 180)
					this->realRegisterArr[3] = 1;

				switch (this->mAnim)
				{
					case 16:
						this->PlaySingleAnim(17, 0, -1);
						this->realRegisterArr[2] = this->mFrame;
						break;
					case 17:
					{
						this->TrackArm(this->realRegisterArr[0], 0, 0);
						i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
						if (this->realRegisterArr[3] || dist <= 450)
						{
							this->PlaySingleAnim(19, 0, -1);
							this->dumbAssPad++;
							return;
						}
						this->PlaySingleAnim(18, 0, -1);
						this->realRegisterArr[2] = this->mFrame;
						break;
					}
					case 18:
					{
						this->TrackArm(this->realRegisterArr[0], 0, 0);
						i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
						if (this->realRegisterArr[3] || dist <= 450)
						{
							this->PlaySingleAnim(20, 0, -1);
							this->dumbAssPad++;
							return;
						}
						this->PlaySingleAnim(17, 0, -1);
						this->realRegisterArr[2] = this->mFrame;
						break;
					}
				}
			}

			if (this->mFrame >= this->realRegisterArr[2])
			{
				this->dumbAssPad--;
				this->TrackArm(this->realRegisterArr[0], 0, 0);

				switch (this->realRegisterArr[0])
				{
					case 0:
						this->realRegisterArr[0] = 2;
						this->realRegisterArr[1] = 10;
						this->realRegisterArr[2] = 16;
						break;
					case 1:
						this->realRegisterArr[0] = 0;
						this->realRegisterArr[1] = 26;
						this->realRegisterArr[2] = 31;
						break;
					case 2:
						this->realRegisterArr[0] = 3;
						this->realRegisterArr[1] = 26;
						this->realRegisterArr[2] = 31;
						break;
					case 3:
						this->realRegisterArr[0] = 1;
						this->realRegisterArr[1] = 10;
						this->realRegisterArr[2] = 16;
						break;
					default:
						print_if_false(0, "Bad arm");
						break;
				}
			}
			break;
		case 3:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
				this->PlayIdleOrGloatAnim();
			}
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}
}

// @NotOk
// 0x436DD0, behaviour follows the original, register diffs not checked.
// Walking attack with all arms, register 0 is the animation whose arm pair
// is active. Nothing in the exe enters state 8, kept for completeness.
void CDocOc::FourArmStandardAttack(void)
{
	this->AttackTick();

	switch (this->dumbAssPad)
	{
		case 0:
			this->PlaySingleAnim(36, 0, -1);
			this->realRegisterArr[0] = 36;
			this->realRegisterArr[2] = 999;
			this->realRegisterArr[3] = 0;
			this->TrackArm(0, 6, 0x7E000);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->field_540[0] || this->field_540[1]
					|| this->field_540[2] || this->field_540[3])
			{
				this->HitPlayer(8);
				this->realRegisterArr[3] = 1;
			}

			if (this->mAnimFinished)
			{
				if ((this->field_218 & 8) || this->field_55C > 600)
					this->realRegisterArr[3] = 1;

				switch (this->mAnim)
				{
					case 36:
					{
						i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
						if (!this->realRegisterArr[3] && dist > 450)
						{
							this->PlaySingleAnim(37, 0, -1);
							this->realRegisterArr[2] = this->mFrame;
						}
						else
						{
							this->PlaySingleAnim(40, 0, -1);
							this->dumbAssPad++;
							return;
						}
						break;
					}
					case 37:
					{
						i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
						if (!this->realRegisterArr[3] && dist > 450)
						{
							this->PlaySingleAnim(39, 0, -1);
							this->realRegisterArr[2] = this->mFrame;
						}
						else
						{
							this->PlaySingleAnim(38, 0, -1);
							this->dumbAssPad++;
							return;
						}
						break;
					}
					case 39:
					{
						i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
						if (!this->realRegisterArr[3] && dist > 450)
						{
							this->PlaySingleAnim(37, 0, -1);
							this->realRegisterArr[2] = this->mFrame;
						}
						else
						{
							this->PlaySingleAnim(40, 0, -1);
							this->dumbAssPad++;
							return;
						}
						break;
					}
				}
			}

			if (this->mFrame >= this->realRegisterArr[2])
			{
				if (this->realRegisterArr[0] == 36)
				{
					this->TrackArm(2, 6, 0x7E000);
					this->TrackArm(3, 6, 0x7E000);
					this->realRegisterArr[0] = this->mAnim;
					this->realRegisterArr[2] = 999;
				}
				else if (this->realRegisterArr[0] == 37)
				{
					this->TrackArm(0, 6, 0x7E000);
					this->TrackArm(1, 6, 0x7E000);
					this->TrackArm(3, 0, 0);
					this->realRegisterArr[0] = this->mAnim;
					this->realRegisterArr[2] = 999;
				}
				else if (this->realRegisterArr[0] == 39)
				{
					this->TrackArm(2, 6, 0x7E000);
					this->TrackArm(3, 6, 0x7E000);
					this->TrackArm(1, 0, 0);
					this->realRegisterArr[0] = this->mAnim;
					this->realRegisterArr[2] = 999;
				}
			}
			break;
		case 2:
			if (this->mAnimFinished)
			{
				this->TrackArm(0, 0, 0);
				this->TrackArm(1, 0, 0);
				this->TrackArm(2, 0, 0);
				this->TrackArm(3, 0, 0);
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
				this->PlayIdleOrGloatAnim();
			}
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}
}

// @NotOk
// 0x4389A0, behaviour follows the original, register diffs not checked.
// Only hurt while a shock, stagger or hit reaction leaves him open (states
// 0x400, 0x1000 and 0x2000) and mRMinor is set.
i32 CDocOc::Hit(SHitInfo* pHit)
{
	if (this->mHealth < 0)
		return 0;
	if (!this->mRMinor)
		return 0;
	if (!(this->field_31C.bothFlags & 0x3400))
		return 0;

	this->field_4BC = 30;
	this->mHealth -= pHit->field_8;

	if (this->mHealth <= 0)
	{
		this->PlaySingleAnim(31, 0, -1);
		this->field_31C.bothFlags = 0x4000;
		this->dumbAssPad = 0;

		if (Rnd(100) <= 100)
			Redbook_XAPlayPos(38, 13, &this->mPos, 0);
		return 1;
	}

	if (this->field_31C.bothFlags == 0x2000)
		return 1;

	this->field_218 &= 0xFFFFFF8F;

	if (pHit->field_0 & 8)
	{
		CSVector aim;
		Utils_CalcAim(&aim, &this->mPos, &(this->mPos + (pHit->field_C << 12)));

		i32 delta = aim.vy - this->mAngles.vy;
		if (delta < -2048)
			delta += 4096;
		else if (delta > 2048)
			delta -= 4096;

		if (my_abs(delta) >= 0x600)
			this->field_218 |= 0x40;
		else if (delta < -256)
			this->field_218 |= 0x10;
		else if (delta > 256)
			this->field_218 |= 0x20;
	}

	this->field_31C.bothFlags = 0x2000;
	this->dumbAssPad = 0;
	return 1;
}

// XA lines said when a switch is flicked, channel and track pairs. Original
// tables at 0x549EB4 (switches left) and 0x549EF4 (last one).
static const i32 gDocOckSwitchXA[16] =
{
	68, 3, 68, 4, 68, 5, 38, 2, 38, 4, 38, 5, 38, 6, 38, 15
};
static const i32 gDocOckLastSwitchXA[10] =
{
	68, 6, 68, 7, 38, 2, 38, 7, 38, 14
};

// @NotOk
// 0x435610, behaviour follows the original (command block removal, node
// search and death are inline there too), register diffs not checked.
void CDocOc::AI(void)
{
	if (this->field_4BC)
	{
		this->field_4BC -= this->field_80;
		if (this->field_4BC < 0)
			this->field_4BC = 0;
	}

	if (this->field_4B8 > 0)
	{
		this->field_4B8 -= this->field_80;
		if (this->field_4B8 < 0)
			this->field_4B8 = 0;
	}

	// pull the camera back while the player is in the air
	if (G_MECHLIST_PLAYER && G_CAMERA_LIST
			&& !G_MECHLIST_PLAYER->field_1AC
			&& !G_MECHLIST_PLAYER->field_E18)
	{
		if (G_MECHLIST_PLAYER->field_8E9)
		{
			if (!this->field_49C)
			{
				G_CAMERA_LIST->SetCamXZDistance(336, 32);
				G_CAMERA_LIST->SetCamYDistance(-384, 32);
			}
			this->field_49C = 1;
		}
		else if (this->field_49C)
		{
			this->field_49C = 0;
			G_CAMERA_LIST->SetCamXZDistance(464, 32);
			G_CAMERA_LIST->SetCamYDistance(40, 32);
		}
	}

	if (this->pMessage)
		this->CleanUpMessages(1, 0);

	if (G_MECHLIST_PLAYER && G_MECHLIST_PLAYER->field_AD4)
	{
		this->field_4C0 += this->field_80;
		if (this->field_4C0 >= 60)
		{
			this->field_4C0 = 0;

			SHitInfo hit;
			hit.field_0 = 6;
			hit.field_4 = 26;
			hit.field_8 = 0;
			G_MECHLIST_PLAYER->Hit(&hit);
		}
	}
	else
	{
		this->field_4C0 = 0;
	}

	this->PlaySounds();

	// the four switches: one is on at a time, flicking it off takes an arm
	if (this->field_4FC[0])
	{
		if (this->field_4EC == 1)
		{
			this->field_4F0 += this->field_80;
			if (static_cast<u32>(this->field_4F0) > 480 && this->field_554 > 0)
			{
				if (this->field_4FC[this->field_4F4]->field_100 == 1)
					this->field_4FC[this->field_4F4]->Flick();
				this->field_4EC = 2;
			}
		}

		for (i32 i = 0; i < 4; i++)
		{
			CSwitch* pSwitch = this->field_4FC[i];

			if (i != this->field_4F4)
			{
				if (pSwitch->field_100 == 2)
					pSwitch->Flick();
			}
			else if (this->field_4EC == 1)
			{
				if (pSwitch->field_100 == 2)
					pSwitch->Flick();
			}
			else if (pSwitch->field_100 == 1)
			{
				this->field_218 |= 8;
				this->field_554--;
				this->field_4EC = 1;
				this->field_4F0 = 0;

				if (this->field_554)
				{
					i32 line = Rnd(16) & 0xFE;
					this->PlayXA(gDocOckSwitchXA[line], gDocOckSwitchXA[line + 1], 60);
				}
				else
				{
					i32 line = Rnd(10) & 0xFE;
					this->PlayXA(gDocOckLastSwitchXA[line],
							gDocOckLastSwitchXA[line + 1], 60);
				}

				i32 old = this->field_4F4;
				this->field_4F8 |= 1 << old;
				if (this->field_4F8 == 15)
				{
					this->field_4F8 = 0;
					do
					{
						this->field_4F4 = Rnd(4);
					} while (this->field_4F4 == old);
				}
				else
				{
					do
					{
						this->field_4F4 = Rnd(4);
					} while ((1 << this->field_4F4) & this->field_4F8);
				}
			}
		}
	}

	for (i32 h = 29; h > 0; h--)
		this->field_334[h] = this->field_334[h - 1];

	if (this->field_218 & 4)
		this->field_334[0] = this->field_328;
	else
		this->field_334[0] = G_MECHLIST_PLAYER->mPos;

	if (this->field_218 & 2)
	{
		CSVector aim;
		Utils_CalcAim(&aim, &this->mPos, &this->field_334[this->field_324]);
		aim.vx = 0;
		Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, aim, 8);

		i16 velocity = this->mAngVel.vy + this->mAngAcc.vy;
		this->mAngVel.vy = velocity - (velocity >> 2);
		this->mAngVel.KillSmall();

		for (i32 tick = 0; tick < this->field_80; tick++)
			this->mAngles.vy += this->mAngVel.vy;
		this->mAngles.Mask();
	}
	else
	{
		this->mAngVel.vz = 0;
		this->mAngVel.vy = 0;
		this->mAngVel.vx = 0;
		this->mAngAcc.vz = 0;
		this->mAngAcc.vy = 0;
		this->mAngAcc.vx = 0;

		if (this->field_218 & 1)
		{
			CSVector aim;
			Utils_CalcAim(&aim, &this->mPos, &this->field_334[this->field_324]);
			this->mAngles.vy = aim.vy;
		}
	}

	M3d_BuildTransform(this);
	this->BuildArms();
	this->DoArmCollision();

	switch (this->field_31C.bothFlags)
	{
		case 1:
			this->Initialise();
			break;
		case 2:
			this->SelectAttack();
			break;
		case 8:
			this->FourArmStandardAttack();
			break;
		case 32:
			this->ThreeArmStandardAttack();
			break;
		case 128:
			this->TwoArmStandardAttack();
			break;
		case 512:
			this->OneArmStandardAttack();
			break;
		case 0x400:
			this->HangAndGetBeaten();
			break;
		case 0x800:
			this->ZeroArmStandardAttack();
			break;
		case 0x1000:
			// electrocuted
			if (this->mFrame > 10 && !this->dumbAssPad)
			{
				if (this->mHealth <= 50)
					this->mHealth = 1;
				else
					this->mHealth -= 50;
				this->dumbAssPad = 1;
			}

			if (this->mFrame > 38 && this->dumbAssPad == 1)
			{
				this->mCBodyFlags |= 0x10;
				this->mRMinor = 100;
				this->field_4B8 = 300;
				this->dumbAssPad = 2;
			}

			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
				this->PlayIdleOrGloatAnim();
			}
			break;
		case 0x2000:
			this->TakeHit();
			break;
		case 0x4000:
			// dying, waits for the last voice line before ending the level
			switch (this->dumbAssPad)
			{
				case 0:
					this->field_218 &= ~1;
					if (this->mAnimFinished)
					{
						this->realRegisterArr[0] = 60;
						this->dumbAssPad++;
					}
					break;
				case 1:
				{
					i32 left = this->realRegisterArr[0] - this->field_80;
					if (left >= 0)
					{
						this->realRegisterArr[0] = left;
					}
					else if (!G_REDBOOK_BUSY)
					{
						this->Die(0);

						// pulse the node with no position, it ends the fight
						CVector pos;
						i32 node;
						for (node = 1; node < G_NUMNODES; node++)
						{
							if (*G_OFFSETLIST[node] == 1)
							{
								Trig_GetPosition(&pos, node);
								if (!(pos.vx | pos.vy | pos.vz))
									break;
							}
						}

						if (node >= G_NUMNODES)
							print_if_false(0, "Node not found");
						else
							Trig_SendPulseToNode(node);
					}
					break;
				}
			}
			break;
		case 0x8000:
			if (this->mAnimFinished)
			{
				this->mAnimSpeed = 0x10000;
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
				this->PlayIdleOrGloatAnim();
			}
			break;
		case 0x10000:
			this->FollowDirections();
			break;
		default:
			print_if_false(0, "Unknown state");
			break;
	}
}

void validate_CDocOc(void){
	VALIDATE_SIZE(CDocOc, 0x590);

	VALIDATE(CDocOc, field_324, 0x324);
	VALIDATE(CDocOc, field_328, 0x328);

	VALIDATE(CDocOc, field_334, 0x334);

	VALIDATE(CDocOc, field_4A8, 0x4A8);
	VALIDATE(CDocOc, field_4B8, 0x4B8);
	VALIDATE(CDocOc, field_4AC, 0x4AC);
	VALIDATE(CDocOc, field_4BC, 0x4BC);

	VALIDATE(CDocOc, field_4C4, 0x4C4);

	VALIDATE(CDocOc, field_4EC, 0x4EC);

	VALIDATE(CDocOc, field_4F4, 0x4F4);

	VALIDATE(CDocOc, field_4FC, 0x4FC);

	VALIDATE(CDocOc, field_50C, 0x50C);
	VALIDATE(CDocOc, field_518, 0x518);

	VALIDATE(CDocOc, field_530, 0x530);

	VALIDATE(CDocOc, field_550, 0x550);

	VALIDATE(CDocOc, field_554, 0x554);
	VALIDATE(CDocOc, field_55C, 0x55C);
	VALIDATE(CDocOc, field_570, 0x570);
	VALIDATE(CDocOc, field_580, 0x580);

	VALIDATE(CDocOc, field_49C, 0x49C);
	VALIDATE(CDocOc, field_49D, 0x49D);
	VALIDATE(CDocOc, field_4A0, 0x4A0);
	VALIDATE(CDocOc, field_4A4, 0x4A4);
	VALIDATE(CDocOc, field_4B0, 0x4B0);
	VALIDATE(CDocOc, field_4B4, 0x4B4);
	VALIDATE(CDocOc, field_4C0, 0x4C0);
	VALIDATE(CDocOc, field_4F0, 0x4F0);
	VALIDATE(CDocOc, field_4F8, 0x4F8);
	VALIDATE(CDocOc, field_520, 0x520);
	VALIDATE(CDocOc, field_540, 0x540);
	VALIDATE(CDocOc, field_558, 0x558);
	VALIDATE(CDocOc, field_568, 0x568);
}

// @Bogus
// Three things stay in the exe here.
// The constructor, because our CDocOc is missing two virtuals the original
// vtable at 0x53B740 has: AI (0x435610, slot 2) and Hit (0x4389A0, slot 3).
// Stamping our vtable would give the boss CBaddy::AI and CBaddy::Hit.
// DocOck_CreateDocOck and DocOck_RelocatableModuleInit go with it, they build
// (or hand out the pointer that builds) that same object.
// The destructor, because it clears gBossRelated (0x56E998, baddy.cpp) and
// calls Panel_DestroyHealthBar, which clears gHealthBarOne/gHealthBarTwo
// (panel.cpp). None of those three globals is on a G_ macro yet, so our copy
// would go to zero while the exe kept a pointer to the freed boss.
void patch_docock(void)
{
	PATCH_PUSH_RET(0x00434480, DocOck_RelocatableModuleClear);

	PATCH_PUSH_RET_POLY(0x00435390, CDocOc::RenderClaws, "?RenderClaws@CDocOc@@QAEXXZ");
	PATCH_PUSH_RET_POLY(0x004367E0, CDocOc::TakeHit, "?TakeHit@CDocOc@@QAEXXZ");
	PATCH_PUSH_RET_POLY(0x00436890, CDocOc::PlayIdleOrGloatAnim, "?PlayIdleOrGloatAnim@CDocOc@@QAEXXZ");
	PATCH_PUSH_RET_POLY(0x00436980, CDocOc::Initialise, "?Initialise@CDocOc@@QAEXXZ");
	PATCH_PUSH_RET_POLY(0x004384E0, CDocOc::HangAndGetBeaten, "?HangAndGetBeaten@CDocOc@@QAEXXZ");
}
