#include <new>
#include "simby.h"
#include "validate.h"
#include "trig.h"
#include "utils.h"
#include "mem.h"
#include "ps2redbook.h"
#include "ps2lowsfx.h"
#include "ai.h"
#include "utils.h"
#include "m3dutils.h"
#include "spidey.h"
#include "ps2m3d.h"
#include "web.h"
#include "camera.h"
#include "m3dzone.h"
#include "my_assert.h"
#include "spool.h"
#include "effects.h"
#include "exp.h"
#include "switch.h"
#include "ps2funcs.h"
#include "bullet.h"
#include "m3dcolij.h"
#include "message.h"

// Simby's state flag table. The IDB names 0x00555564 gSimbyFlags, and
// CSimby::AI (0x4AE3D0) and CSimby::Hit (0x4A8AB0) push that address into
// CBaddy::CheckStateFlags, which is where PlayGruntSound got inlined. Nothing
// in the binary writes the table, but our copy has no initialiser, so a hooked
// reader would see zeros instead of the real flags.
#ifdef SPIDEY_STANDALONE
#define gSimbyFlags (*reinterpret_cast<SStateFlags*>(0x00555564))
#else
static SStateFlags gSimbyFlags;
#endif
//#define G_SIMBY_FLAGS (gSimbyFlags)
#define G_SIMBY_FLAGS (*reinterpret_cast<SStateFlags*>(0x00555564))

// MiscList belongs to shell.cpp and is still a plain repo global, so the two
// CSymBurn functions that touch it are left out of patch_simby().
extern CBody *MiscList;
#include "camera.h"

// guess: counts constructed CSimby instances, gates the one-time MakeVertexWibbler call.
// sits right after gShellMysterioRelated (0x682C58) in idb_globals.txt, before gSimbyAttackData (0x682C60).
static i32 * const gSimbyCount = reinterpret_cast<i32*>(0x682C5C);

// guess: bits for the voice lines the Simbys already said. Cleared when the
// first one spawns, set after Redbook_XAPlayPos (CSimby::Trapped, ::Hit).
static i32 * const gSimbyXASaidFlags = reinterpret_cast<i32*>(0x682C64);

// Stays repo-local: the two words below are the exe bytes at 0x005521C0
// (05 05 08 07, 05 01 00 00) and nothing in the binary writes them.
EXPORT i32 gSimbySetup[2] = { 84215815, 261 };

// @Ok
// @AlmostMatching: same as SpideyAI_WaitForSimbyGrab
void SpideyAI_ThrownBySimby(CPlayer *pPlayer)
{
	G_MECHLIST_PLAYER->mFlags &= ~0x800u;

	if (G_MECHLIST_PLAYER->mAnimFinished)
	{
		G_MECHLIST_PLAYER->PlaySingleAnim(0xBAu, 0, -1);
	}

	if (pPlayer->mFlags & 4)
	{
		pPlayer->ApplyPose(G_UNK_POSE);
	}
	else
	{
		M3d_BuildTransform(pPlayer);
	}

	i32 GroundHeight = Utils_GetGroundHeight(&pPlayer->mPos, 0, 0x2000, 0);
	if (GroundHeight != -1)
	{
		pPlayer->field_158 = 1;

		pPlayer->mShadowPos.vz = pPlayer->mPos.vz;
		pPlayer->mShadowPos.vx = pPlayer->mPos.vx;
		pPlayer->mShadowPos.vy = GroundHeight;

	}
	else
	{
		pPlayer->field_158 = 0;
	}

	pPlayer->DoMGSShadow();
}

// @Ok
// @AlmostMatching: assignment to field_158 is slightly off :(
void SpideyAI_WaitForSimbyGrab(CPlayer *pPlayer)
{
	G_MECHLIST_PLAYER->mFlags &= ~0x800u;

	if (pPlayer->mFlags & 4)
	{
		pPlayer->ApplyPose(G_UNK_POSE);
	}
	else
	{
		M3d_BuildTransform(pPlayer);
	}

	i32 GroundHeight = Utils_GetGroundHeight(&pPlayer->mPos, 0, 0x2000, 0);
	if (GroundHeight != -1)
	{
		pPlayer->field_158 = 1;

		pPlayer->mShadowPos.vz = pPlayer->mPos.vz;
		pPlayer->mShadowPos.vx = pPlayer->mPos.vx;
		pPlayer->mShadowPos.vy = GroundHeight;

	}
	else
	{
		pPlayer->field_158 = 0;
	}

	pPlayer->DoMGSShadow();
}

// @Ok
// @Matching
void CSimby::SimbyKnockSpideyDown(i32 a2)
{
	SHitInfo v10;

	CVector v7;
	CVector v6;

	v6 = this->mPos - G_MECHLIST_PLAYER->mPos;

	v6 >>= 12;
	VectorNormal(
			reinterpret_cast<VECTOR*>(&v6),
			reinterpret_cast<VECTOR*>(&v6));

	v7 = G_MECHLIST_PLAYER->mPos + (v6 * 50);

	G_MECHLIST_PLAYER->CreateCombatImpactEffect(&v7, 0);
	v10.field_0 = 6;
	v10.field_8 = a2;
	v10.field_4 = 14;

	G_MECHLIST_PLAYER->Hit(&v10);
}

// @Ok
// @Matching
void Simby_TestDrop(const u32 *, u32 *)
{
}

// @Ok
// @Matching
void Simby_CreateFlamingImpactWeb(const u32* stack,u32 *)
{
	CVector v6;
	v6.vx = stack[0];
	v6.vy = stack[1];
	v6.vz = stack[2];

	CSVector v5;
	v5.vx = stack[3];
	v5.vy = stack[4];
	v5.vz = stack[5];

	new CFlamingImpactWeb(&v6, &v5, stack[6]);
}

// @Ok
// @Matching
void Simby_RelocatableModuleClear(void)
{
	CItem *pSearch = G_BADDY_LIST;

	while (pSearch)
	{
		CItem *pNext = pSearch->mNextItem;

		if (pSearch->mType == 324)
			delete pSearch;

		pSearch = pNext;
	}
}

// @Ok
// @Matching
void Simby_RelocatableModuleInit(reloc_mod *pMod)
{
	pMod->mClearFunc = Simby_RelocatableModuleClear;
	pMod->field_C[0] = Simby_CreateSimby;
	pMod->field_C[1] = Simby_CreateSimbyDroplet;
	pMod->field_C[2] = Simby_CreateFlamingImpactWeb;
	pMod->field_C[3] = Simby_TestDrop;
	pMod->field_C[4] = Simby_CreatePunchOb;
	pMod->field_C[5] = Simby_CreateEmber;
}

// @Ok
// @AlmostMatching: EndCoords dudes get refetched 3 times, which makes me believe there's some crazy inline
CFlamingImpactWeb::CFlamingImpactWeb(
		CVector *a2,
		CSVector *a3,
		i32 a4)
{
	this->field_6C = a4;
	this->mPos = *a2;
	this->field_70 = G_TIMER_RELATED;

	Utils_GetVecFromMagDir(&this->mVel, 32, a3);

	this->mLifetime = 120;

	G_LINE_INFO.StartCoords = this->mPos;

	// @FIXME - all get fetched 3 times wth is going
	// setters it makes it better but still weird
	G_LINE_INFO.EndCoords.SetX(this->mPos.vx + this->mVel.vx * this->mLifetime);
	G_LINE_INFO.EndCoords.SetY(this->mPos.vy + this->mVel.vy * this->mLifetime);
	G_LINE_INFO.EndCoords.SetZ(this->mPos.vz + this->mVel.vz * this->mLifetime);

	M3dColij_InitLineInfo(&G_LINE_INFO);

	G_LINE_OF_SIGHT_CHECK = 1;
	M3dZone_LineToItem(&G_LINE_INFO, 0);
	G_LINE_OF_SIGHT_CHECK = 0;

	if ( G_LINE_INFO.pItem )
	{
		this->pItem = G_LINE_INFO.pItem;

		this->pFace = G_LINE_INFO.pFace;
		this->mLinePos = G_LINE_INFO.Position;
		this->mLineNormal = G_LINE_INFO.Normal;
		this->mLifetime = G_LINE_INFO.Distance / 32;

		DoAssert((this->pItem->mFlags & 0x10) == 0, "Hit env obj!");
	}

	if (this->mLifetime > 0x78u)
	{
		this->mLifetime = 120;
	}

	this->SetAnim(0x10u);
	this->SetSemiTransparent();
	this->mAngle = Rnd(4096);

	this->SetTransparency(0x64u);
	this->SetScale(0);

	this->mPostScale = 0xA001000;
	this->field_5A = Rnd(2) != 0 ? 768 : -768;
}

// @Ok
CFlamingImpactWeb::~CFlamingImpactWeb(void)
{
}

// @Ok
CEmber::~CEmber(void)
{
}

// @NotOk
// 0x004A2A20, the exe shares this body with CShellEmber::Move. Behaviour
// follows the exe, instruction matching is pending.
void CEmber::Move(void)
{
	this->mPos.vy -= this->mVel.vy;

	i32 radiusAngle = this->field_78.vz & 0xFFF;
	this->field_78.vz += 100;
	i32 radius = (this->field_78.vx * G_RCOSSIN_TBL[radiusAngle].sin) >> 12;

	i32 angle = this->field_78.vy;
	this->mPos.vx = this->field_68.vx + radius * G_RCOSSIN_TBL[angle & 0xFFF].sin;
	this->mPos.vz = this->field_68.vz + radius * G_RCOSSIN_TBL[angle & 0xFFF].cos;
	this->field_78.vy = angle + 100;

	if (this->field_74)
	{
		this->field_74--;
	}
	else
	{
		this->field_84 = this->field_84 < 15 ? 0 : this->field_84 - 15;
		this->field_88 = this->field_88 < 15 ? 0 : this->field_88 - 15;
		this->field_8C = this->field_8C < 15 ? 0 : this->field_8C - 15;

		if (!(this->field_84 | this->field_88 | this->field_8C))
			this->Die();
	}

	i32 flicker = Rnd(256);
	this->mCodeBGR = (this->mCodeBGR & 0xFF000000u)
		| (((this->field_8C * flicker) >> 8 & 0xFF) << 16)
		| (((this->field_88 * flicker) >> 8 & 0xFF) << 8)
		| ((this->field_84 * flicker) >> 8 & 0xFF);
}

// @NotOk
// 0x004A40D0. Behaviour follows the exe, instruction matching is pending.
// Flies until it hits a baddy or runs out of time, then bursts into sparks.
void CFlamingImpactWeb::Move(void)
{
	if (this->field_68)
	{
		this->field_68--;
	}
	else
	{
		this->field_68 = 1;

		CVector blurVel = (this->mVel * 128) >> 8;
		CMotionBlur *pBlur = new CMotionBlur(&this->mPos, &blurVel, 16, this->mScale, 100, 20);
		pBlur->mAngle = Rnd(4096);
	}

	this->mScale += 1500;
	if (this->mScale > 1000)
		this->mScale = 1000;
	this->mAngle += this->field_5A;

	CVector prev = this->mPos;

	i32 dt = G_TIMER_RELATED - this->field_70;
	this->field_70 = G_TIMER_RELATED;
	this->mPos.vx += dt * this->mVel.vx;
	this->mPos.vy += dt * this->mVel.vy;
	this->mPos.vz += dt * this->mVel.vz;

	CBody *pTarget = Utils_CheckObjectCollision(&prev, &this->mPos, G_BADDY_LIST, 0);

	// 2: hit a baddy, 3: hit the scenery, 1: ran out of time
	i32 state = 0;
	if (pTarget)
	{
		state = 2;
	}
	else
	{
		this->mAge += dt;
		if (this->mAge >= static_cast<i32>(this->mLifetime))
			state = this->pItem ? 3 : 1;
	}

	if (!state)
		return;

	CVector normal;
	normal.vx = 0;
	normal.vy = 0;
	normal.vz = 0;

	if (state == 2)
	{
		SHitInfo info;
		info.field_0 = 14;
		info.field_1 = 0;
		info.field_4 = 7;
		info.field_8 = this->field_6C;
		info.field_C.vx = this->mVel.vx >> 12;
		info.field_C.vy = this->mVel.vy >> 12;
		info.field_C.vz = this->mVel.vz >> 12;
		VectorNormal(reinterpret_cast<VECTOR*>(&info.field_C), reinterpret_cast<VECTOR*>(&info.field_C));

		pTarget->Hit(&info);
		SFX_PlayPos(0x10, &this->mPos, 0);

		normal.vy = -4096;
	}
	else if (state == 3)
	{
		if (this->pFace[3] & 0x2000000)
		{
			CSwitch *pSwitch = Switch_GetCSwitchObjectFromItem(this->pItem);
			if (pSwitch && pSwitch->field_100)
				pSwitch->Flick();
		}

		normal.vx = this->mLineNormal.vx;
		normal.vy = this->mLineNormal.vy;
		normal.vz = this->mLineNormal.vz;
	}

	CVector side;
	side.vx = 0;
	side.vy = 0;
	side.vz = 0;
	CVector forward;
	forward.vx = 0;
	forward.vy = 0;
	forward.vz = 0;
	Utils_CalcWallPerps(&normal, &side, &forward);

	CVector above = this->mPos + normal * 100;
	i32 groundY = Web_GetGroundY(&above);

	for (i32 i = 0; i < 20; i++)
	{
		i32 angle = (Rnd(1601) - 1824) & 0xFFF;
		i32 sinA = G_RCOSSIN_TBL[angle].sin;
		i32 cosA = G_RCOSSIN_TBL[angle].cos;
		CVector vel = (cosA * side + sinA * forward) >> 12;

		angle = Rnd(512) & 0xFFF;
		i32 cosB = G_RCOSSIN_TBL[angle].cos;
		i32 sinB = G_RCOSSIN_TBL[angle].sin;
		vel = (sinB * normal + cosB * vel) >> 12;

		i32 speed = Rnd(40) + 30;
		vel *= speed;

		new CFireySpark(&this->mPos, &vel, groundY);
	}

	this->Die();
}

// @Ok
void Simby_CreatePunchOb(const u32 *stack, u32 *result)
{
	i16* v2 = reinterpret_cast<i16*>(stack[0]);
	i32 v3 = static_cast<i32>(stack[1]);

	*result = reinterpret_cast<u32>(new CPunchOb(v2, v3));
}

// @Ok
void Simby_CreateSimbyDroplet(const u32 *stack, u32 *result)
{
	i16* v2 = reinterpret_cast<i16*>(stack[0]);
	i32 v3 = static_cast<i32>(stack[1]);

	*result = reinterpret_cast<u32>(new CSimbyDroplet(v2, v3));
}

// @Ok
void CSymBurn::AI(void)
{
	if ( G_CAMERA_LIST )
		this->mAngles.vy = G_CAMERA_LIST->field_236 + 2048;
	this->mScale.vx = 3000;
	this->mScale.vz = 3000;

	if ( ++this->field_1A4 > 60 )
	{
		i32 v4 = (this->mRGB & 0xFF) - 4;
		if ( v4 < 0 )
			v4 = 0;
		this->mRGB = v4 | ((v4 | (v4 << 8)) << 8);

		this->mScale.vy -= 75;
		if ( this->mScale.vy < 0 )
			this->mScale.vy = 0;

		if ( !v4 || !this->mScale.vy )
		{
			this->Die();
		}
	}
	else
	{
		i32 v7 = (this->mRGB & 0xFF) - 129;
		if ( v7 < 128 )
			v7 = 128;

		this->mRGB = v7 | ((v7 | (v7 << 8)) << 8);

		this->mScale.vy += 800;
		if ( this->mScale.vy > 4096 )
			this->mScale.vy = 4096;
	}

	M3d_BuildTransform(this);
}

// guess: live CSymBurn instance counter, no idb_globals.txt entry nearby.
// Found because CSymBurn::CSymBurn has no standalone address in the
// original: it is fully inlined into CSimbyFireDeath::CSimbyFireDeath
// (sub_4A3640, not yet in this repo), which is where this address was found.
static i32 * const gSymBurnCount = reinterpret_cast<i32*>(0x60CF94);

// @Ok
// The destructor (sub_4A31B0) has its own address, verified directly.
CSymBurn::~CSymBurn(void)
{
	this->DeleteFrom(&MiscList);
	(*gSymBurnCount) -= 1;
}


// @Ok
// No standalone address in the original: fully inlined into
// CSimbyFireDeath::CSimbyFireDeath (sub_4A3640, not yet in this repo).
// Verified this body's statement order and field offsets against that
// inlined code.
CSymBurn::CSymBurn(CVector *a2)
{
	this->mPos = *a2;
	this->InitItem("fire");
	this->mFlags |= 0x602u;
	this->mScale.vy = 0;
	this->mRGB = 0xFFFFFF;

	this->AttachTo(&MiscList);
	(*gSymBurnCount) += 1;
}

// @Ok
void CSimbyDroplet::Move(void)
{
	this->mPos.vy += this->mVel.vy;
	this->mVel.vy += this->field_6A;
	this->mAge++;

	if (this->mPos.vy > this->field_6C || this->mAge > 60)
	{
		Trig_SendPulse(reinterpret_cast<u16*>(&G_OFFSETLIST[this->field_68][3]));
		this->Die();
	}
}

// @Ok
CSimbyDroplet::~CSimbyDroplet(void)
{
}

// @Ok
// verified against IDA decompile of sub_4A3B50 (0x4A3B50), statement order
// and field offsets match. print_if_false compiles to a real call to an
// empty function in the original (an SEH-protected constructor, see
// CLAUDE.md new-T-with-cleanup-frame note), so it is a functional no-op here too.
CSimbyDroplet::CSimbyDroplet(i16* a2, i32 NodeIndex)
{
	print_if_false(NodeIndex != 0xFFFF, "Bad NodeIndex sent to CSimbyDroplet");
	this->field_68 = NodeIndex;

	CVector *pPos = reinterpret_cast<CVector*>(a2);
	this->mPos.vx = pPos->vx << 12;
	this->mPos.vy = pPos->vy << 12;
	this->mPos.vz = pPos->vz << 12;

	this->SetTexture(*(Texture **)(*reinterpret_cast<i32*>(0x56EAC4) + 12));

	this->field_6A = a2[12];
	this->SetScale(800);
	this->SetSemiTransparent();
	this->field_6C = Web_GetGroundY(&this->mPos);
	this->mType = 14;
}

// @Ok
void CFireySpark::Move(void)
{
	this->mPos.vx += this->mVel.vx;
	this->mPos.vy += this->mVel.vy;
	this->mPos.vz += this->mVel.vz;

	if ( this->mPos.vy > this->field_4C )
	{
		this->mPos.vy = this->field_4C;
		this->mVel.vx >>= 1;
		this->mVel.vz >>= 1;
	}

	this->mVel.vy += 29584;

	if ( this->r0 >= this->field_48 )
		this->r0 -= this->field_48;
	else
		this->r0 = 0;

	if ( this->b0 >= this->field_48 )
		this->b0 -= this->field_48;
	else
		this->b0 = 0;

	if ( this->g0 >= this->field_48 )
		this->g0 -= this->field_48;
	else
		this->g0 = 0;

	if ( !(this->r0 | (this->g0 | this->b0)) )
		this->Die();
}

// @Ok
CFireySpark::~CFireySpark(void)
{
}

// @Ok
CFireySpark::CFireySpark(CVector* a2, CVector* a3, i32 a4)
{
	this->mPos = *a2;
	this->mVel = *a3;

	this->field_4C = a4;

	if (Rnd(2))
	{
		this->code = 106;
		this->tag = 0x2000000;
		this->mWidthHeight = 1;
	}
	else
	{
		this->code = 98;
		this->tag = 50331648;
		i32 v6 = Rnd(2) + 2;
		this->mWidthHeight = (v6 << 16) | (v6 + 1);
	}

	this->r0 = -1;
	this->g0 = 0x80;
	this->b0 = 0;
	this->field_48 = Rnd(10) + 10;
	this->mType = 16;
}

// @Ok
void CPunchOb::AI(void)
{
	if (this->pMessage)
		this->CleanUpMessages(1, 0);

	if (this->mAnimFinished)
		this->RunAnim(0, 0, -1);

	M3d_BuildTransform(this);

	if ( !(G_ATTACK_RELATED & 0xF)
			&& this->field_31C.bothFlags != 1
			&& Mem_RecoverPointer(&this->field_104))
	{
		this->field_31C.bothFlags = 1;
		this->dumbAssPad = 0;
	}

	switch (this->field_31C.bothFlags)
	{
		case 1:
			switch (this->dumbAssPad)
			{
				case 0:
					this->field_1F8 += this->field_80;
					if (this->field_1F8 > 180)
					{
						this->mFlags |= 0x200;
						this->dumbAssPad = 1;
					}
					break;
				case 1:
					this->mScale.vz += 512;

					this->mScale.vy = this->mScale.vz;
					this->mScale.vx = this->mScale.vz;

					if (this->mScale.vz >= 6144)
					{
						CTrapWebEffect *pTrap = reinterpret_cast<CTrapWebEffect*>(Mem_RecoverPointer(&this->field_104));

						if (pTrap)
							pTrap->Burst();

						this->dumbAssPad++;
					}
					break;
				case 2:
					this->mScale.vz -= 256;

					this->mScale.vy = this->mScale.vz;
					this->mScale.vx = this->mScale.vz;

					if (this->mScale.vz <= 4096)
					{
						this->mFlags &= 0xFDFF;
						this->field_31C.bothFlags = 0;
						this->dumbAssPad = 0;
					}

					break;
				default:
					print_if_false(0, "Unknown substate.");
					break;
			}
			break;
	}

	if (this->mInputFlags & 1)
	{
		SHitInfo v9;
		v9.field_8 = this->mHealth;
		v9.field_C.vx = 0;
		v9.field_C.vy = 0;
		v9.field_C.vz = 0;

		v9.field_0 = 4;
		this->Hit(&v9);
	}
}

// @Ok
// verified against IDA decompile+disasm of sub_4A57E0 (0x4A57E0). Not a
// named function in tools/names.json ("CSimbyDrop" is our own guess, going
// off this file's naming convention for small debris/particle classes);
// mType=13 and the CQuadBit-derived base ctor call are directly confirmed.
CSimbyDrop::CSimbyDrop(CVector *a2, CVector *a3, i32 a4, i32 a5)
{
	this->SetTexture(*reinterpret_cast<Texture**>(*reinterpret_cast<i32*>(0x56EAC4) + 4));
	this->SetTint(0x3B, 0xB, 0x37);
	this->SetSemiTransparent();

	this->field_88 = a4;

	this->mVel = *a3;

	this->mPosC = *a2;
	this->mPos = *a2;

	CVector facing;
	Utils_CalcUnitFacingCamera(&this->mPosC, &this->mPos, &facing);

	this->mPosD = this->mPosC + facing * 10;
	this->mPosB = this->mPos + facing * 10;

	this->field_84 = 1;
	this->field_8C = a5;
	this->mType = 13;
}

// @NotOk
// Behaviour follows the original, 31 mnemonic diffs.
// 0x4A5660
void CSimbyDropSplat::Move(void)
{
	this->field_8C.vy += this->mVel.vy;
	this->field_88 += (this->field_84 - this->field_88) >> 2;

	CVector u = this->field_88 * this->field_98;
	CVector v = this->field_88 * this->field_A4;

	this->mPos.vx = this->field_8C.vx - v.vx - u.vx;
	this->mPos.vy = this->field_8C.vy - v.vy - u.vy;
	this->mPos.vz = this->field_8C.vz - v.vz - u.vz;

	this->mPosB.vx = u.vx + this->field_8C.vx - v.vx;
	this->mPosB.vy = u.vy + this->field_8C.vy - v.vy;
	this->mPosB.vz = u.vz + this->field_8C.vz - v.vz;

	this->mPosC.vx = v.vx + this->field_8C.vx - u.vx;
	this->mPosC.vy = v.vy + this->field_8C.vy - u.vy;
	this->mPosC.vz = v.vz + this->field_8C.vz - u.vz;

	this->mPosD.vx = u.vx + v.vx + this->field_8C.vx;
	this->mPosD.vy = u.vy + v.vy + this->field_8C.vy;
	this->mPosD.vz = u.vz + v.vz + this->field_8C.vz;

	if (++this->mAge > 30)
	{
		this->SetSemiTransparent();
		Bit_ReduceRGB(&this->mTint, 5);
	}

	if (!(0xFFFFFF & this->mTint))
		this->Die();
}

// @Ok
// @Matching
// 0x4A5470. fallSpeed is the speed of the thing the drop landed on.
CSimbyDropSplat::CSimbyDropSplat(CVector* pPos, i32 fallSpeed)
{
	switch (Rnd(3))
	{
		case 0:
			this->SetTexture(gAnimTable[27][0].pTexture);
			break;
		case 1:
			this->SetTexture(gAnimTable[27][1].pTexture);
			break;
		case 2:
			this->SetTexture(gAnimTable[27][2].pTexture);
			break;
	}

	this->SetOpaque();
	this->SetTint(0x2F, 9, 0x2C);

	this->field_84 = Rnd(10) + 20;

	SVECTOR normal;
	normal.vx = 0;
	normal.vy = -4096;
	normal.vz = 0;

	this->field_8C = *pPos;
	this->OrientUsing(&this->field_8C, &normal, 1, 1, Rnd(4096));

	this->field_98 = (this->mPosB - this->mPos) >> 1;
	this->field_A4 = (this->mPosC - this->mPos) >> 1;

	this->Move();

	this->mVel.vy = fallSpeed;
	this->mType = 12;
}

// @Ok
// @Matching
// 0x4A5980. A drop of symbiote falls until it reaches the ground, then turns
// into a splat.
void CSimbyDrop::Move(void)
{
	this->mPos = this->mPosC;

	this->mPosC.vx += this->mVel.vx;
	this->mPosC.vy += this->mVel.vy;
	this->mVel.vy += 0x7390;
	this->mPosC.vz += this->mVel.vz;

	if (this->field_84 && this->mPosC.vy > this->field_88)
	{
		this->field_88 = Web_GetGroundY(&this->mPos);
		if (G_LINE_INFO.pItem && (G_LINE_INFO.pItem->mFlags & 0x100))
			this->field_8C = *reinterpret_cast<i32*>(reinterpret_cast<u8*>(G_LINE_INFO.pItem) + 100);
		this->field_84 = 0;
	}

	if (this->mPosC.vy > this->field_88)
		this->mPosC.vy = this->field_88;

	CVector facing;
	Utils_CalcUnitFacingCamera(&this->mPosC, &this->mPos, &facing);

	this->mPosD = this->mPosC + 10 * facing;
	this->mPosB = this->mPos + 10 * facing;

	if (this->mPosC.vy == this->field_88 && this->mPos.vy == this->field_88)
	{
		new CSimbyDropSplat(&this->mPosC, this->field_8C);
		this->Die();
	}

	if (++this->mAge > 60)
		this->Die();
}

// @NotOk
// Behaviour follows the original, 20 mnemonic diffs.
// 0x4A5B40
void Simby_MakeDroplets(CVector* pPos, i32 count)
{
	i32 groundY = Web_GetGroundY(pPos);

	i32 surfaceVal = 0;
	if (G_LINE_INFO.pItem && (G_LINE_INFO.pItem->mFlags & 0x100))
		surfaceVal = *reinterpret_cast<i32*>(reinterpret_cast<u8*>(G_LINE_INFO.pItem) + 100);

	for (; count > 0; count--)
	{
		CVector vel;
		i32 pitch = Rnd(1024) & 0xFFF;
		i32 yaw = Rnd(4096) & 0xFFF;
		i32 speed = Rnd(20);

		i32 sinPitch = G_RCOSSIN_TBL[pitch].sin;
		speed += 10;
		vel.vx = (speed * sinPitch * G_RCOSSIN_TBL[yaw].sin) >> 12;
		vel.vy = -(speed * G_RCOSSIN_TBL[pitch].cos);
		vel.vz = (speed * sinPitch * G_RCOSSIN_TBL[yaw].cos) >> 12;

		new CSimbyDrop(pPos, &vel, groundY, surfaceVal);
	}
}

// @Ok
// @Matching
// 0x4A5E40
void CSimbyShotSplat::Move(void)
{
	this->field_88 += (this->field_84 - this->field_88) >> 1;

	CVector u = this->field_88 * this->field_98;
	CVector v = this->field_88 * this->field_A4;

	this->mPos = (this->field_8C - u) - v;
	this->mPosB = (this->field_8C + u) - v;
	this->mPosC = (this->field_8C - u) + v;
	this->mPosD = (this->field_8C + u) + v;

	if (++this->mAge > 30)
	{
		this->SetSemiTransparent();
		Bit_ReduceRGB(&this->mTint, 5);
	}

	if (!(0xFFFFFF & this->mTint))
		this->Die();
}

// @Ok
// @Matching
// 0x4A5C70
CSimbyShotSplat::CSimbyShotSplat(CVector* pPos, CVector* pNormal)
{
	this->SetTexture(gAnimTable[6]->pTexture);
	this->SetSemiTransparent();
	this->SetTint(0x3B, 0xB, 0x37);

	this->field_84 = Rnd(20) + 30;
	this->field_8C = *pPos;

	SVECTOR normal;
	normal.vx = static_cast<i16>(pNormal->vx);
	normal.vy = static_cast<i16>(pNormal->vy);
	normal.vz = static_cast<i16>(pNormal->vz);

	this->OrientUsing(&this->field_8C, &normal, 1, 1, Rnd(4096));

	this->field_98 = (this->mPosB - this->mPos) >> 1;
	this->field_A4 = (this->mPosC - this->mPos) >> 1;

	this->Move();

	this->mType = 17;
}

// @NotOk
// Behaviour follows the original, 310 mnemonic diffs.
// 0x4A6520. The shot flies towards the point picked by the constructor, hurts
// Spidey on the way and splashes on the wall at the end.
void CSimbyShot::Move(void)
{
	if (this->mDead)
		return;

	this->field_AC += 150;
	this->field_B0 += 150;

	if (this->field_AC >= 0)
	{
		if (this->field_AC <= this->field_B4)
			this->mPos = this->field_94 + this->field_AC * this->field_A0;
		else
			this->mPos = this->field_94 + this->field_B4 * this->field_A0;
	}
	else
	{
		this->mPos = this->field_94;
	}

	if (this->field_B0 >= 0)
	{
		if (this->field_B0 <= this->field_B4)
			this->mPosC = this->field_94 + this->field_B0 * this->field_A0;
		else
			this->mPosC = this->field_94 + this->field_B4 * this->field_A0;
	}
	else
	{
		this->mPosC = this->field_94;
	}

	CVector facing;
	Utils_CalcUnitFacingCamera(&this->mPos, &this->mPosC, &facing);

	this->mPosB = this->mPos + 20 * facing;
	this->mPosD = this->mPosC + 20 * facing;

	CVector hitPos;
	CBody* pHit = M3dColij_LineToSphere(&this->mPos, &this->mPosC, &hitPos, G_MECHLIST_PLAYER, 0, 0x1000);

	if (pHit)
	{
		SHitInfo info;
		info.field_C.vx = 0;
		info.field_C.vy = 0;
		info.field_C.vz = 0;
		info.field_0 = 6;
		info.field_1 = 0;
		info.field_4 = 28;
		info.field_8 = 10;
		pHit->Hit(&info);

		SFX_PlayPos((361 - (Rnd(2) != 0)) | 0x8000, &this->mPos, 0);

		CGlowFlash* pFlash = new CGlowFlash(
				&hitPos, 5, 255, 255, 255, 0, 100, 0, 100, 0, 9, 0, 1, 12, 40, 6, 20, 1, 1);
		pFlash->mAngle = Rnd(4096);

		Simby_MakeDroplets(&hitPos, 10);
	}
	else
	{
		if (this->field_AC <= this->field_B4)
			return;

		if (this->field_84)
		{
			CVector perpUp;
			CVector perpSide;
			Utils_CalcWallPerps(&this->field_88, &perpUp, &perpSide);

			CVector groundCheckPos = this->mPos + this->field_88 * 100;
			i32 groundY = Web_GetGroundY(&groundCheckPos);

			i32 surfaceVal = 0;
			if (G_LINE_INFO.pItem && (G_LINE_INFO.pItem->mFlags & 0x100))
				surfaceVal = *reinterpret_cast<i32*>(reinterpret_cast<u8*>(G_LINE_INFO.pItem) + 100);

			for (i32 i = 10; i != 0; i--)
			{
				i32 angle1 = (static_cast<i16>(Rnd(8193)) - 5120) & 0xFFF;
				i32 cos1 = G_RCOSSIN_TBL[angle1].cos;
				i32 sin1 = G_RCOSSIN_TBL[angle1].sin;

				CVector circle = (cos1 * perpUp + sin1 * perpSide) >> 12;

				i32 angle2 = Rnd(512) & 0xFFF;
				i32 sin2 = G_RCOSSIN_TBL[angle2].sin;
				i32 cos2 = G_RCOSSIN_TBL[angle2].cos;

				CVector cone = (sin2 * this->field_88 + cos2 * circle) >> 12;
				cone *= (Rnd(40) + 30);

				new CSimbyDrop(&this->mPos, &cone, groundY, surfaceVal);
			}

			new CSimbyShotSplat(&this->mPos, &this->field_88);
			SFX_PlayPos((361 - (Rnd(2) != 0)) | 0x8000, &this->mPos, 0);
		}
	}

	this->Die();
}

// @Ok
// @Matching
// 0x4A2D60
void CSimbyEmergeSplat::Move(void)
{
	switch (this->field_84)
	{
		case 0:
			this->field_8C += (this->field_88 - this->field_8C) >> 1;
			if (++this->mAge >= 15)
				this->field_84 = 1;
			break;
		case 1:
			this->field_90 += 170;
			if (this->field_90 > 0x1000)
				this->field_90 = 4096;

			this->field_8C = this->field_88 - ((this->field_88 * this->field_90) >> 12);
			if (!this->field_8C)
				this->Die();
			break;
	}

	CVector u = this->field_8C * this->field_A0;
	CVector v = this->field_8C * this->field_AC;

	this->mPos = (this->field_94 - u) - v;
	this->mPosB = (this->field_94 + u) - v;
	this->mPosC = (this->field_94 - u) + v;
	this->mPosD = (this->field_94 + u) + v;
}

// @Ok
// @Matching
// 0x4A2BA0
CSimbyEmergeSplat::CSimbyEmergeSplat(CVector* pPos)
{
	this->SetTexture(gAnimTable[6]->pTexture);
	this->SetSemiTransparent();
	this->SetTint(0x64, 0, 0);

	this->field_88 = Rnd(50) + 100;
	this->field_94 = *pPos;

	SVECTOR normal;
	normal.vx = 0;
	normal.vy = -4096;
	normal.vz = 0;

	this->OrientUsing(&this->field_94, &normal, 1, 1, Rnd(4096));

	this->field_A0 = (this->mPosB - this->mPos) >> 1;
	this->field_AC = (this->mPosC - this->mPos) >> 1;

	this->Move();

	this->mType = 19;
}

// @NotOk
// Behaviour follows the original, 6 mnemonic diffs.
// 0x4A2F30. Hides the Simby below the floor, Move brings it up.
CSimbyEmerge::CSimbyEmerge(CSimby* pSimby)
{
	print_if_false(pSimby != 0, "NULL pSimby?");
	print_if_false(pSimby->mType == 324, "Non symbiote sent to CSimbyEmerge");

	this->field_3C = Mem_MakeHandle(pSimby);

	pSimby->mExtraFlags |= 8;
	pSimby->mFlags |= 0x408;
	pSimby->field_218 |= 0x800;
	pSimby->mRGB = 100;
	pSimby->field_156 = static_cast<i16>((pSimby->mPos.vy >> 12) + 100);

	CVector pos;
	SHook hook;
	hook.Part.vx = 0;
	hook.Part.vy = 0;
	hook.Part.vz = 0;
	hook.Offset = 1;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&pos), pSimby, &hook);

	new CSimbyEmergeSplat(&pos);

	pSimby->mPos.vy = (pSimby->field_156 + 100) << 12;
}

// @Ok
// @Matching
// 0x4A3070
CSimbyEmerge::~CSimbyEmerge(void)
{
	CSimby* pSimby = static_cast<CSimby*>(Mem_RecoverPointer(&this->field_3C));
	if (pSimby)
	{
		pSimby->mFlags &= 0xFBF7;
		pSimby->field_218 &= ~0x800;
		pSimby->mExtraFlags &= ~8;
	}
}

// @NotOk
// Behaviour follows the original, 14 mnemonic diffs.
// 0x4A30F0
void CSimbyEmerge::Move(void)
{
	CSimby* pSimby = static_cast<CSimby*>(Mem_RecoverPointer(&this->field_3C));
	if (!pSimby)
	{
		this->Die();
		return;
	}

	if (++this->mAge > 15)
	{
		this->field_44 += 200;
		if (this->field_44 > 4096)
			this->field_44 = 4096;

		pSimby->mPos.vy = ((pSimby->field_156 + 100) << 12) - 200 * this->field_44;
		pSimby->mRGB = (((-68 * this->field_44) >> 12) + 100)
			| ((((32 * this->field_44) >> 12) | (((32 * this->field_44) >> 12) << 8)) << 8);

		if (this->field_44 == 4096)
			this->Die();
	}
}

// @Ok
// @Matching
// 0x4A34A0. Same code as CShellSimbyMeltSplat::Move (folded by the linker).
void CSimbyMeltSplat::Move(void)
{
	switch (this->field_84)
	{
		case 0:
			this->field_88 += 10;
			if (this->field_88 >= this->field_8C)
				this->field_84 = 1;
			break;
		case 1:
			Bit_ReduceRGB(&this->mTint, 10);
			if (!(0xFFFFFF & this->mTint))
				this->Die();
			break;
	}

	CVector u = this->field_88 * this->field_9C;
	CVector v = this->field_88 * this->field_A8;

	this->mPos = (this->field_90 - u) - v;
	this->mPosB = (this->field_90 + u) - v;
	this->mPosC = (this->field_90 - u) + v;
	this->mPosD = (this->field_90 + u) + v;
}

// @Ok
// @Matching
// 0x4A32E0
CSimbyMeltSplat::CSimbyMeltSplat(CVector* pPos)
{
	this->SetTexture(gAnimTable[6]->pTexture);
	this->SetSemiTransparent();
	this->SetTint(0xFF, 0, 0);

	this->field_8C = Rnd(50) + 70;
	this->field_90 = *pPos;

	SVECTOR normal;
	normal.vx = 0;
	normal.vy = -4096;
	normal.vz = 0;

	this->OrientUsing(&this->field_90, &normal, 1, 1, Rnd(4096));

	this->field_9C = (this->mPosB - this->mPos) >> 1;
	this->field_A8 = (this->mPosC - this->mPos) >> 1;

	this->Move();

	this->mType = 21;
}

// @NotOk
// Behaviour follows the original, 54 mnemonic diffs.
// 0x4A3640
CSimbyFireDeath::CSimbyFireDeath(CSimby* pSimby)
{
	print_if_false(pSimby != 0, "NULL pSimby?");
	print_if_false(pSimby->mType == 324, "Non symbiote sent to CSimbyEmerge");

	this->field_3C = Mem_MakeHandle(pSimby);

	pSimby->mExtraFlags |= 8;
	pSimby->mFlags |= 0x408;
	pSimby->field_218 |= 0x1000;
	pSimby->field_156 = static_cast<i16>((pSimby->mPos.vy >> 12) + 100);
	pSimby->mRGB = 0x202020;

	u32 count = G_PSXREGION[pSimby->mRegion].NumParts;
	this->field_44 = static_cast<CVector*>(DCMem_New(12 * count, 0, 1, 0, 1));

	CVector* pPoint = this->field_44;
	for (u32 i = 0; i < count; i++)
	{
		u8* pModel = reinterpret_cast<u8*>(G_PSXREGION[pSimby->mRegion].ppModels[i]);
		i32 vert = Rnd(*reinterpret_cast<u16*>(pModel + 2));

		SHook hook;
		hook.Offset = static_cast<i16>(i);
		hook.Part = *reinterpret_cast<CSVector*>(pModel + 8 * vert + 0x1C);
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(pPoint), pSimby, &hook);
		pPoint++;
	}

	CVector firePos = pSimby->mPos;
	firePos.vy += 0x64000;
#ifdef SPIDEY_STANDALONE
	// original defect: not every level loads "fire" (l7a2 does not), the burn
	// item then has region -1 and drawing it can crash
	if (Spool_FindRegion("fire") == -1)
		return;
#endif
	new CSymBurn(&firePos);
}

// @NotOk
// Behaviour follows the original, 4 mnemonic diffs.
// 0x4A3860
CSimbyFireDeath::~CSimbyFireDeath(void)
{
	CSimby* pSimby = static_cast<CSimby*>(Mem_RecoverPointer(&this->field_3C));
	if (pSimby)
	{
		pSimby->mFlags &= 0xFBF7;
		pSimby->field_218 &= ~0x1000;
		pSimby->mExtraFlags &= ~8;
	}

	if (this->field_44)
		Mem_Delete(this->field_44);
}

// @NotOk
// Behaviour follows the original, 86 mnemonic diffs.
// 0x4A38F0
void CSimbyFireDeath::Move(void)
{
	CSimby* pSimby = static_cast<CSimby*>(Mem_RecoverPointer(&this->field_3C));
	if (!pSimby)
	{
		this->Die();
		return;
	}

	i32 groundY = pSimby->field_156 << 12;

	i32 red = ((100 * G_RCOSSIN_TBL[this->field_48 & 0xFFF].sin) >> 12) + 206;
	this->field_48 += 80;
	if (red > 255)
		red = 255;

	pSimby->mFlags |= 0x400;
	pSimby->mRGB = red | ((123 * red) & 0xFFFFFF00);

	for (i32 n = 2; n != 0; n--)
	{
		CVector pos;
		i32 part = Rnd(G_PSXREGION[pSimby->mRegion].NumParts);
		u8* pModel = reinterpret_cast<u8*>(G_PSXREGION[pSimby->mRegion].ppModels[part]);
		i32 vert = Rnd(*reinterpret_cast<u16*>(pModel + 2));

		SHook hook;
		hook.Offset = static_cast<i16>(part);
		hook.Part = *reinterpret_cast<CSVector*>(pModel + 8 * vert + 0x1C);
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&pos), pSimby, &hook);

		pos.vy = groundY;
		new CEmber(&pos, 256);
	}

	if (++this->mAge > 30)
	{
		pSimby->mPos.vy += 0x4000;
		if (pSimby->mPos.vy > ((pSimby->field_156 + 100) << 12))
		{
			pSimby->Die(0);
			this->Die();
		}

		CVector* pPoint = this->field_44;
		for (u32 i = G_PSXREGION[pSimby->mRegion].NumParts; i != 0; i--)
		{
			i32 y = pPoint->vy;
			pPoint->vy = y + 0x4000;
			if (y <= groundY && y + 0x4000 > groundY)
			{
				CVector splatPos;
				splatPos.vx = pPoint->vx;
				splatPos.vy = groundY;
				splatPos.vz = pPoint->vz;
				new CSimbyMeltSplat(&splatPos);
			}
			pPoint++;
		}
	}
}

// Model parts that fly off a dying Simby, the exe table at 0x5555C8.
static const i32 gSimbyBlobParts[10] = { 2, 3, 4, 5, 7, 8, 9, 10, 12, 15 };

// @NotOk
// Behaviour follows the original, 139 mnemonic diffs.
// 0x4A7050
void Simby_SplattyDeath(CSimby* pSimby)
{
	print_if_false(pSimby != 0, "NULL pSimby sent to Simby_SplattyDeath");

	pSimby->mFlags |= 1;

	CGlowFlash* pFlash = new CGlowFlash(
			&pSimby->mPos, 5, 255, 255, 255, 0, 100, 0, 100, 0, 9, 0, 1, 36, 120, 18, 60, 1, 2);
	pFlash->mAngle = Rnd(4096);

	i32 groundY = Web_GetGroundY(&pSimby->mPos);

	i32 surfaceVal = 0;
	if (G_LINE_INFO.pItem && (G_LINE_INFO.pItem->mFlags & 0x100))
		surfaceVal = *reinterpret_cast<i32*>(reinterpret_cast<u8*>(G_LINE_INFO.pItem) + 100);

	i32 i;
	for (i = 0; i < 10; i++)
	{
		i32 part = gSimbyBlobParts[i];
		print_if_false(
				static_cast<u32>(part) < *(reinterpret_cast<u32*>(G_PSXREGION[pSimby->mRegion].ppModels) - 1),
				"Bad model in SimbyModels");

		CVector pos;
		SHook hook;
		hook.Part.vx = 0;
		hook.Part.vy = 0;
		hook.Part.vz = 0;
		hook.Offset = static_cast<i16>(part);
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&pos), pSimby, &hook);

		CVector vel;
		vel.vx = Rnd(31) - 15;
		vel.vy = -Rnd(40);
		vel.vz = Rnd(31) - 15;
		vel <<= 12;

		new CSymBlob(part, &pos, &vel, groundY);

		for (i32 j = 3; j != 0; j--)
		{
			CVector dropVel;
			i32 pitch = Rnd(1024) & 0xFFF;
			i32 yaw = Rnd(4096) & 0xFFF;
			i32 speed = Rnd(20);

			i32 sinPitch = G_RCOSSIN_TBL[pitch].sin;
			speed += 20;
			dropVel.vx = (speed * sinPitch * G_RCOSSIN_TBL[yaw].sin) >> 12;
			dropVel.vy = -(speed * G_RCOSSIN_TBL[pitch].cos);
			dropVel.vz = (speed * sinPitch * G_RCOSSIN_TBL[yaw].cos) >> 12;

			new CSimbyDrop(&pos, &dropVel, groundY, surfaceVal);
		}
	}

	for (i = 3; i != 0; i--)
	{
		CVector vel;
		vel.vx = Rnd(31) - 15;
		vel.vy = -Rnd(40);
		vel.vz = Rnd(31) - 15;
		vel <<= 12;

		new CSymBlob(-1, &pSimby->mPos, &vel, groundY);
	}
}

// @NotOk
// 106 mnemonic diffs left against 0x4a6d50.
// verified against IDA decompile+disasm of sub_4A6D50 (0x4A6D50). Spawns
// one CGlowFlash at the impact point plus a3 CSimbyDrop debris particles
// scattered in a cone around the a2 direction, using the same rcossin_tbl
// two-rotation scatter idiom already established elsewhere in this repo
// (carnage.cpp CSymbioteBlade::GenerateControlPoints; bit.cpp): the first
// rotation picks a random point on a circle perpendicular to a2 (using the
// Utils_CalcWallPerps basis), the second tilts that back toward a2 by a
// second random angle, giving a random unit-ish direction inside a cone
// around a2. Both allocations are the original's manual operator-new +
// null-check + placement-new (see CSwinger_SwingBack in web.cpp for the
// established pattern in this repo), matching the original exactly:
// unlike CSimbyDrop above, the CGlowFlash allocation failure path is NOT
// guarded before the mAngle write that follows it in the original disasm
// (same in the very similar CSimbyShot::Move, sub_4A6520, not yet in this
// repo) -- reproduced faithfully rather than "fixed", per this repo's
// dead-code-preservation convention.
void Simby_SplattyExplosion(CVector *a1, CVector *a2, i32 a3)
{
	CGlowFlash *pFlash = static_cast<CGlowFlash*>(CBit::operator new(sizeof(CGlowFlash)));

	if (pFlash)
	{
		::new (pFlash) CGlowFlash(
				a1, 5, 255, 255, 255, 0, 100, 0, 100, 0, 9, 0, 1, 36, 120, 18, 60, 1, 2);
	}

	pFlash->mAngle = Rnd(4096);

	CVector perpUp;
	CVector perpSide;
	perpUp.vx = 0; perpUp.vy = 0; perpUp.vz = 0;
	perpSide.vx = 0; perpSide.vy = 0; perpSide.vz = 0;
	Utils_CalcWallPerps(a2, &perpUp, &perpSide);

	CVector groundCheckPos = *a1 + (*a2 * 100);
	i32 groundY = Web_GetGroundY(&groundCheckPos);

	i32 surfaceVal = 0;
	if (G_LINE_INFO.pItem && (G_LINE_INFO.pItem->mFlags & 0x100))
	{
		surfaceVal = *reinterpret_cast<i32*>(reinterpret_cast<u8*>(G_LINE_INFO.pItem) + 100);
	}

	if (a3 <= 0)
		return;

	for (i32 i = a3; i != 0; i--)
	{
		i32 angle1 = (Rnd(1601) - 1824) & 0xFFF;

		i32 sin1 = G_RCOSSIN_TBL[angle1].sin;
		i32 cos1 = G_RCOSSIN_TBL[angle1].cos;

		CVector circleOffset = ((sin1 * perpSide) + (cos1 * perpUp)) >> 12;

		i32 angle2 = Rnd(512) & 0xFFF;

		i32 sin2 = G_RCOSSIN_TBL[angle2].sin;
		i32 cos2 = G_RCOSSIN_TBL[angle2].cos;

		CVector coneOffset = ((sin2 * (*a2)) + (cos2 * circleOffset)) >> 12;

		coneOffset *= (Rnd(20) + 20);

		CSimbyDrop *pDrop = static_cast<CSimbyDrop*>(CBit::operator new(sizeof(CSimbyDrop)));

		if (pDrop)
		{
			::new (pDrop) CSimbyDrop(a1, &coneOffset, groundY, surfaceVal);
		}
	}
}

// @Ok
i32 CPunchOb::Hit(SHitInfo* pHitInfo)
{
	if (this->mHealth <= 0)
		return 0;

	if (pHitInfo->field_0 & 2 && pHitInfo->field_4 == 7)
		pHitInfo->field_8 = this->mHealth;

	if (pHitInfo->field_0 & 4)
	{
		this->mHealth -= pHitInfo->field_8;

		i32 v7 = 8;

		CVector v9;
		v9.vx = 0;
		v9.vy = 0;
		v9.vz = 0;

		Utils_GetVecFromMagDir(&v9, 4096, &this->mAngles);
		v9 >>= 12;

		if (this->mHealth <= 0)
		{
			v7 = 16;
			this->SendPulse();
			this->Die(0);
		}
		Simby_SplattyExplosion(&this->mPos, &v9, v7);
	}

	return 1;
}

// @Ok
CPunchOb::~CPunchOb(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
}

// @Ok
CPunchOb::CPunchOb(
		i16* a2,
		i32 a3)
{
	this->InitItem("sym_gen");
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));

	this->mCBodyFlags |= 0x10;
	this->mNode = a3;

	this->mType = 412;
	this->field_2A8 |= 2;
	this->mRMinor = 100;

	u16* v6 = reinterpret_cast<u16*>(
			this->SquirtAngles(reinterpret_cast<i16*>(
				this->SquirtPos(a2))
			));
	this->RunAnim(0, 0, -1);
	this->ParseScript(v6);
}

// guess: pointer to a table of Texture* entries used by simby "shot"/
// "splat" effects. Same double-deref access pattern as G_TEXTURE_RELATED
// in effects.cpp (dereference the global once to get a table base, then
// index+dereference again), just a different table 0x20 bytes earlier in
// the binary. Evidence: every xref to 0x56EA7C is one of CSimbyShot::
// CSimbyShot (sub_4A5FD0), CSimbyShotSplat::CSimbyShotSplat (sub_4A5C70),
// CSimbyEmergeSplat::CSimbyEmergeSplat (sub_4A2BA0) and CSimbyMeltSplat::
// CSimbyMeltSplat (sub_4A32E0), all reading *(Texture**)(table + 4).
static i32 * const gSimbyShotTextureTable = reinterpret_cast<i32*>(0x56EA7C);

// @Ok
// verified against IDA decompile+disasm of sub_4A5FD0 (0x4A5FD0): every
// field offset, the raycast-toward-MechList setup (identical gLineInfo/
// LineOfSightCheck idiom to CFlamingImpactWeb::CFlamingImpactWeb above),
// and the mPos/mPosB/mPosC/mPosD quad construction. CSimbyShot::Move
// (sub_4A6520, not yet in this repo) independently confirms every field
// offset used here (it re-derives mPos/mPosC from field_94/field_A0/
// field_AC/field_B0/field_B4 the same way every frame).
CSimbyShot::CSimbyShot(CVector *a2)
{
	this->field_88.vx = 0;
	this->field_88.vy = 0;
	this->field_88.vz = 0;

	this->field_94.vx = 0;
	this->field_94.vy = 0;
	this->field_94.vz = 0;

	this->field_A0.vx = 0;
	this->field_A0.vy = 0;
	this->field_A0.vz = 0;

	if (!G_MECHLIST_PLAYER)
	{
		this->Die();
		return;
	}

	this->SetTexture(*reinterpret_cast<Texture**>(*gSimbyShotTextureTable + 4));
	this->SetSemiTransparent();
	this->SetTint(0x64, 0, 100);

	CVector toMech = G_MECHLIST_PLAYER->mPos - *a2;
	i32 length = toMech.Length();
	this->field_B4 = length;

	if (length == 0)
	{
		this->Die();
		return;
	}

	CVector unitDir = toMech / length;
	this->field_A0 = unitDir;

	CVector hitPoint = *a2 + unitDir * 5000;

	G_LINE_INFO.StartCoords = *a2;
	G_LINE_INFO.EndCoords = hitPoint;

	M3dColij_InitLineInfo(&G_LINE_INFO);

	G_LINE_OF_SIGHT_CHECK = 1;
	M3dZone_LineToItem(&G_LINE_INFO, 0);
	G_LINE_OF_SIGHT_CHECK = 0;

	if (G_LINE_INFO.pItem)
	{
		print_if_false((G_LINE_INFO.pItem->mFlags & 0x10) == 0, "Hit env obj!");

		CItem *pEnviro;
		for (pEnviro = EnviroList; pEnviro; pEnviro = pEnviro->mNextItem)
		{
			if (pEnviro == G_LINE_INFO.pItem)
				break;
		}
		print_if_false(pEnviro != 0, "Not in list");

		this->field_84 = 1;
		this->field_88.vx = G_LINE_INFO.Normal.vx;
		this->field_88.vy = G_LINE_INFO.Normal.vy;
		this->field_88.vz = G_LINE_INFO.Normal.vz;

		hitPoint = G_LINE_INFO.Position;
	}

	CVector toHit = hitPoint - *a2;
	length = toHit.Length();
	this->field_B4 = length;

	if (length == 0)
	{
		this->Die();
		return;
	}

	this->field_B0 = -Rnd(200);
	this->field_AC = this->field_B0 - 250;

	this->field_94 = *a2;

	if (this->field_AC >= 0)
	{
		i32 dist = (this->field_AC <= this->field_B4) ? this->field_AC : this->field_B4;
		this->mPos = this->field_94 + this->field_A0 * dist;
	}
	else
	{
		this->mPos = *a2;
	}

	if (this->field_B0 >= 0)
	{
		i32 dist = (this->field_B0 <= this->field_B4) ? this->field_B0 : this->field_B4;
		this->mPosC = this->field_94 + this->field_A0 * dist;
	}
	else
	{
		this->mPosC = this->field_94;
	}

	CVector facing;
	Utils_CalcUnitFacingCamera(&this->mPos, &this->mPosC, &facing);

	this->mPosB = this->mPos + facing * 20;
	this->mPosD = this->mPosC + facing * 20;

	this->mType = 22;
}

// @Ok
void CSimby::SetUpHandPos(void)
{
	SHook v8;
	v8.Offset = 14;

	CVector a3;
	a3.vx = 0;
	a3.vy = 0;
	a3.vz = 0;

	CVector a2;
	a2.vx = 0;
	a2.vy = 0;
	a2.vz = 0;

	v8.Part.vz = 0;
	v8.Part.vy = 0;
	v8.Part.vx = 0;

	M3dUtils_GetDynamicHookPosition(
			reinterpret_cast<VECTOR*>(&a3),
			this,
			&v8);
	v8.Offset = 11;
	M3dUtils_GetDynamicHookPosition(
			reinterpret_cast<VECTOR*>(&a2),
			this,
			&v8);

	this->field_3DC = (a2 + a3) >> 1;
}

// @Ok
// verified against IDA decompile of sub_4ACFB0 (0x4ACFB0), all four
// substates match (offsets, constants, call args). Case 2 has SetUpHandPos's
// body inlined in the original; kept as a call to the already-decompiled
// SetUpHandPos here, functionally identical.
void CSimby::Shoot(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->CycleAnim(this->field_298.Bytes[0], 1);
			new CAIProc_LookAt(
					this,
					G_MECHLIST_PLAYER,
					0,
					2,
					80,
					0);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->field_288 & 2)
			{
				this->field_288 &= 0xFFFFFFFD;
				this->RunAnim(0x2B, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->mFrame >= 14)
			{
				this->SetUpHandPos();
				new CSimbyShot(&this->field_3DC);
				SFX_PlayPos(0x815C, &this->mPos, 0);
				this->dumbAssPad++;
			}
			break;
		case 3:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 4;
				this->field_324 = 450 - Rnd(150);
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @Ok
void CSimby::TakeHit(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_310 = 0;

			new CAIProc_LookAt(
					this,
					G_MECHLIST_PLAYER,
					0,
					0,
					80,
					200);

			this->RunAppropriateHitAnim();
			this->field_230 = 10;
			this->dumbAssPad++;
			break;
		case 1:
			this->RunTimer(&this->field_230);
			if (!this->field_230)
			{
				this->RunAnim(this->field_298.Bytes[0], 0, -1);
				this->field_31C.bothFlags = 4;
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @Ok
// No standalone address in the original: fully inlined into CSimby::AI
// (sub_4AE3D0, not yet in this repo). Verified statement order and field
// offsets (field_34C at 0x34C, gSimbyFlags check bit 25) against that
// inlined block.
void CSimby::PlayGruntSound(void)
{
	if (this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0x2000)
	{
		this->RunTimer(&this->field_34C);

		if (!this->field_34C)
		{
			this->field_34C = Rnd(180) + 180;

			u32 song;
			switch (Rnd(3))
			{
				case 0:
					song = 349;
					break;
				case 1:
					song = 350;
					break;
				case 2:
					song = 351;
					break;
				default:
					print_if_false(0, "Who's been smokin' crack today?");
					break;
			}

			SFX_PlayPos(song | 0x8000, &this->mPos, 0);
		}
	}
}

// @Ok
i32 CSimby::PlayAndAttachXAPlease(
		i32 a2,
		i32 a3,
		CBody *pBody,
		i32 a5)
{
	if (Redbook_XAPlayPos(a2, a3, &pBody->mPos, a5))
	{
		pBody->AttachXA(a2, a3);
		return 1;
	}

	return 0;
}

// @Ok
// No standalone address in the original: inlined into CSimby::Trapped
// (sub_4A87B0, not yet in this repo, the caller's dumbAssPad > 0 check
// lives there, not here). Verified this function's own body against the
// inlined check (Mem_RecoverPointer at field_104, v2[1048], threshold 40).
i32 INLINE CSimby::FireTrappedToDeath(void)
{
	u8 *v2 = reinterpret_cast<u8*>(Mem_RecoverPointer(&this->field_104));
	if (!v2 || !v2[1048] || *(i32*)(*((u32*)v2 + 17) + 60) <= 40)
		return 0;
	this->field_31C.bothFlags = 23;
	this->dumbAssPad = 0;
	return 1;
}

// @Ok
void INLINE CSimby::RunAppropriateHitAnim(void)
{
	if (this->field_218 & 0x10)
		this->RunAnim(17, 0, -1);
	else if (this->field_218 & 0x20)
		this->RunAnim(18, 0, -1);
	else
		this->RunAnim(19, 0, -1);
}

// @Ok
void INLINE CSimby::SetUpJumpData(i32 a2, i32 a3)
{
	i32 v3;
	if(a3 <= a2)
	{
		v3 = 1;
	}
	else
	{
		v3 = a3 / a2;
	}

	this->field_3CC = v3;

	if (this->field_3CC < 14)
		this->field_3CC = 14;

	this->field_3D0 = 4096 / this->field_3CC;
}

// @Ok
void INLINE CSimby::SetAlertModeTimer(int timer)
{
	if (this->field_348 < timer)
		this->field_348 = timer;
}

// @Ok
// 0x4A7870. Checked field by field against the original: the vector members
// are zeroed by their own constructors, then script parsing, AttachTo and the
// one time MakeVertexWibbler call.
CSimby::CSimby(int* a2, int a3)
{
	u16* v6 = reinterpret_cast<u16*>(
			this->SquirtAngles(reinterpret_cast<i16*>(
				this->SquirtPos(reinterpret_cast<i16*>(a2)))
			));

	this->field_344 = Trig_GetLevelID();
	this->InitItem(this->field_344 == 0x803 ? "sym_dark" : "symbi_02");
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));

	this->field_2A8 |= 0x201;
	this->field_21E = 0x64;
	this->field_1F4 = a3;
	this->mNode = a3;
	this->mRMinor = 0x8C;
	this->field_230 = 0;
	this->field_216 = 0x20;
	this->mPushVal = 0x40;
	this->field_31C.bothFlags = 0;
	this->mType = 324;
	this->mHealth = 0x320;

	this->field_294.Int = gSimbySetup[0];
	this->field_298.Int = gSimbySetup[1];

	this->field_3EC = G_ATTACK_RELATED - 155;

	this->field_34C = Rnd(300);

	this->field_3B8 = 0xDAC;
	this->field_3BC = 0x190;
	this->field_3C0 = 0x555;

	this->field_30C = 0x64;

	M3dUtils_ReadLinksPacket(this, reinterpret_cast<void*>(0x5554A0));

	this->ParseScript(v6);

	if (this->field_218 & 0x100000)
	{
		this->field_3A0 |= 0x10;
		this->mFlags |= 1;
	}

	if (Trig_GetLevelID() == 0x702)
		this->field_218 |= 0x400000;

	if (!*gSimbyCount)
		MakeVertexWibbler();

	i32 v7 = G_ATTACK_RELATED;
	(*gSimbyCount)++;

	if (v7 < 0x3C)
		*gSimbyXASaidFlags = 0;
}

// @Ok
// verified against IDA decompile of sub_4A7740 (0x4A7740): this default
// constructor only zeroes fields, sets InitItem("symbi_02") unconditionally
// (no level-id branch, unlike the other constructor), sets mType, and does
// the gSimbyCount/MakeVertexWibbler dance. No AttachTo call in the
// original either, matches.
CSimby::CSimby(void)
{
	this->InitItem("symbi_02");
	this->mType = 324;

	if (!*gSimbyCount)
		MakeVertexWibbler();

	(*gSimbyCount)++;
}

// bitmask of the slots live Simbys hold, one bit per CSimby::field_3AC
static i32 * const gSimbySlotMask = reinterpret_cast<i32*>(0x682C68);

// @NotOk
// 4 mnemonic diffs left.
// 0x4A7AE0. Without it a dead Simby stays linked in BaddyList.
CSimby::~CSimby(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->ClearAttackData();

	delete this->field_3E8;
	gBossRelated = 0;
	delete this->field_3D8;
	delete this->field_340;

	*gSimbySlotMask &= ~(1 << (this->field_3AC - 1));

	print_if_false(*gSimbyCount != 0, "What the hell?");
	(*gSimbyCount)--;
}

// @Ok
void Simby_CreateSimby(const unsigned int *stack, unsigned int *result)
{
	int* v2 = reinterpret_cast<int*>(*stack);
	int v3 = static_cast<int>(stack[1]);

	if (v2)
	{
		*result = reinterpret_cast<unsigned int>(new CSimby(v2, v3));
	}
	else
	{
		*result = reinterpret_cast<unsigned int>(new CSimby());
	}
}

// @Ok
// @Matching
void MakeVertexWibbler(void)
{
	u8 v1[6];
	v1[0] = 2;
	v1[1] = 3;
	v1[2] = 4;
	v1[3] = 9;
	v1[4] = 8;
	v1[5] = 7;

	new CVertexWobble(
			Spool_FindRegion(Trig_GetLevelID() == 0x803 ? "sym_dark" : "symbi_02"),
			1, 6, v1, 0x50, 0x50, 0xC8, 0x96);

	u8 v2[6];
	v2[0] = 0xB;
	v2[1] = 0xA;
	v2[2] = 0;
	v2[3] = 1;
	v2[4] = 6;
	v2[5] = 5;

	new CVertexWobble(
			Spool_FindRegion(Trig_GetLevelID() == 0x803 ? "sym_dark" : "symbi_02"),
			1, 6, v2, 0x50, 0x50, 0xC8, 0x96);
}

// @NotOk
// 14 mnemonic diffs left against 0x4af3b0.
// verified the BYTE0/1/2 color-blend formula against IDA decompile of
// sub_4AF3B0 (0x4AF3B0) term by term, matches. The decompile shows the
// per-byte adds masked/truncated explicitly (u8 cast, u16 cast, &0xFF0000),
// this source relies on the same truncation via the BYTE0/1/2 macros.
void CSimby::FlashUpdate(void)
{
	
#define BYTE0(x) ((x) & 0xFF)
#define BYTE1(x) (BYTE0((x >> 8)))
#define BYTE2(x) (BYTE0((x >> 16)))

	if (this->field_328)
	{
		this->mFlags |= 0x400;

		/*
		this->field_24 = ((this->field_32A + this->field_24) & 0xFF) | (((this->field_32E + (this->field_24 >> 0x10)) << 16) & 0xFF0000) | ((((this->field_24 >> 8) + this->field_32C) << 8) & 0xFF00);
		*/

		this->mRGB = BYTE0(this->mRGB + this->field_32A) | (((BYTE1(this->mRGB) + this->field_32C) << 8) & 0xFF00) | (((BYTE2(this->mRGB) + this->field_32E) << 16) & 0xFF0000);

																							                            

		if (!--this->field_328)
		{

			if (this->field_330 & 0x2000000)
			{
				this->mFlags |= 0x400;
			}
			else
			{
				this->mFlags &= 0xFBFF;
			}

			this->mRGB = this->field_330;
			this->field_330 = 0;
		}
	}
}

// @Ok
// 0x4AF260 (326 bytes), CSimby vtable slot 17, Mac Flash__6CSimbyFiUcUcUc.
// Starts a colour flash that FlashUpdate above plays back: frames > 0
// fades from (r,g,b) back to the 0x20 grey over `frames` steps and saves
// the current mRGB (plus its 0x400 flag state in bit 25) in field_330 so
// FlashUpdate can restore it; frames < 0 fades from grey towards (r,g,b);
// frames == 0 sets the colour with no fade. All divisions are signed
// (cdq/idiv) and the negative branch divides by the u16-truncated
// negation, reproduced as written.
void CSimby::Flash(i32 frames, u8 r, u8 g, u8 b)
{
	if (frames == 0)
	{
		this->field_328 = 0;
		this->mFlags |= 0x400;
		this->mRGB = r | (g << 8) | (b << 16);
		return;
	}

	if (frames < 0)
	{
		this->mRGB = 0x202020;
		i32 steps = static_cast<u16>(-frames);
		this->field_328 = static_cast<i16>(-frames);
		this->field_32A = static_cast<u16>((r - 32) / steps);
		this->field_32C = static_cast<u16>((g - 32) / steps);
		this->field_32E = static_cast<i16>((b - 32) / steps);
		this->mFlags |= 0x400;
		return;
	}

	this->field_328 = static_cast<i16>(frames + 1);
	this->field_32A = static_cast<u16>((32 - r) / frames);
	this->field_32C = static_cast<u16>((32 - g) / frames);
	this->field_32E = static_cast<i16>((32 - b) / frames);

	if ((this->field_330 & 0x1000000) == 0)
	{
		this->field_330 = (this->mRGB & 0xFFFFFF) | 0x1000000;
		if (this->mFlags & 0x400)
			this->field_330 |= 0x2000000;
	}

	this->mFlags |= 0x400;
	this->mRGB = r | (g << 8) | (b << 16);
}

// @Ok
// 0x4A7E70 (16 bytes), CSimby vtable slot 18. Just raises bit 0x8000 of
// field_218 (the CBaddy state flags); CSimby::AI picks the flag up. The
// original returns the new flag word in eax, which no caller reads.
void CSimby::ExplosionReaction(void)
{
	this->field_218 |= 0x8000;
}

// @Ok
// Inlined into CSimby::DieSimby, SlinkToTarget, ClimbToTarget and DropDown on
// PC. Mac: CSimbyBase(CVector&, CSVector&, CSimby*).
CSimbyBase::CSimbyBase(CVector* pPos, CSVector* pAngles, CSimby* pOwner)
{
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->mCBodyFlags &= ~0x10;

	this->mPos = *pPos;
	i32 ground = Utils_GetGroundHeight(&this->mPos, 0, 150, 0);
	if (ground != -1)
		this->mPos.vy = ground;

	this->mAngles = *pAngles;
	this->InitItem("sym_base");
	this->field_32C = Mem_MakeHandle(pOwner);
}

// @Ok
// @Matching
// 0x4ACEA0
CSimbyBase::~CSimbyBase(void)
{
#ifdef SPIDEY_STANDALONE
	// original defect: the base can shrink to nothing and die while its simby
	// still holds the pointer (DropDown on anim frame 0), forget it there
	CSimby* pOwner = reinterpret_cast<CSimby*>(Mem_RecoverPointer(&this->field_32C));
	if (pOwner)
	{
		if (pOwner->field_338 == this)
			pOwner->field_338 = 0;
		if (pOwner->field_33C == this)
			pOwner->field_33C = 0;
	}
#endif
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
}

// @Ok
// @Matching
// 0x4ACF00
void CSimbyBase::AI(void)
{
	this->mFlags |= 0x200;

	if (this->field_324)
	{
		if (!Mem_RecoverPointer(&this->field_32C))
		{
			this->field_324 = 0;
		}
		else if (this->mScale.vx != this->field_328)
		{
			this->mScale.vx += (this->field_328 - this->mScale.vx) >> 2;
			if (this->field_328 - this->mScale.vx < 40)
				this->mScale.vx = static_cast<i16>(this->field_328);

			this->mScale.vz = this->mScale.vx;
			this->mScale.vy = this->mScale.vx;
			if (!this->mScale.vx)
				this->mCBodyFlags |= 0x40;
		}
	}
	else
	{
		this->mScale.vz -= 100;
		this->mScale.vy = this->mScale.vz;
		this->mScale.vx = this->mScale.vz;
		if (this->mScale.vz < 100)
			this->mCBodyFlags |= 0x40;
	}

	M3d_BuildTransform(this);
}

// @Ok
// @Matching
// 0x4A6B00. The model argument is never used.
CSymBlob::CSymBlob(i32, CVector* pPos, CVector* pVel, i32 groundY)
{
	this->InitItem("symblob");
	this->AttachTo(&G_BULLET_LIST);

	this->mFlags |= 0x200;
	this->mScale.vx = 0x100;
	this->mScale.vy = 0x100;
	this->mScale.vz = 0x100;

	this->mAngles.vx = Rnd(0x1000);
	this->mAngles.vy = Rnd(0x1000);
	this->mAngles.vz = Rnd(0x1000);

	this->mAngVel.vx = Rnd(200);
	this->mAngVel.vy = Rnd(200);
	this->mAngVel.vz = 0;

	this->mPos = *pPos;
	this->mVel = *pVel;
	this->field_F8 = groundY;
}

// @Ok
// @Matching
// 0x4A6C30
CSymBlob::~CSymBlob(void)
{
	this->DeleteFrom(&G_BULLET_LIST);
}

// @Ok
// @Matching
// 0x4A6C90. Falls, then flattens on the ground. Dies after 20 frames.
void CSymBlob::AI(void)
{
	this->mPos += this->mVel;
	this->mVel.vy += 0x7390;

	if (this->mPos.vy > this->field_F8)
	{
		this->mPos.vy = this->field_F8;
		this->mVel.vx >>= 1;
		this->mVel.vz >>= 1;

		if (!this->field_100)
		{
			this->mScale.vy = 0;
			this->mAngles.vx = 0;
			this->mAngles.vy = Rnd(0x1000);
			this->mAngles.vz = 0;
		}

		this->field_100 = 1;
	}

	if (!this->field_100)
	{
		this->mAngles.vx += this->mAngVel.vx;
		this->mAngles.vy += this->mAngVel.vy;
		this->mAngles.vz += this->mAngVel.vz;
	}

	if (++this->field_FC > 20)
		this->Die();
}

// @NotOk
// 0x4A46D0. Behaviour follows the original, 185 mnemonic diffs (the zeroing of
// the corner array and what follows it).
CSimbySlimeBase::CSimbySlimeBase(CVector* pPos, CSVector* pAngles, i32 a4)
{
	this->field_94.vx = 0;
	this->field_94.vy = 0;
	this->field_94.vz = 0;

	this->SetTexture(gAnimTable[26][0].pTexture);
	this->SetOpaque();

	this->field_B8 = new CQuadBit();
	this->field_B8->mProtected = 1;
	this->field_B8->SetTexture(gAnimTable[26][1].pTexture);
	this->field_B8->SetOpaque();
	this->field_B8->mType = 39;

	this->field_BC = new CQuadBit();
	this->field_BC->mProtected = 1;
	this->field_BC->SetTexture(gAnimTable[26][2].pTexture);
	this->field_BC->SetOpaque();
	this->field_BC->mType = 39;

	this->field_C0 = new CQuadBit();
	this->field_C0->mProtected = 1;
	this->field_C0->SetTexture(gAnimTable[26][3].pTexture);
	this->field_C0->SetOpaque();
	this->field_C0->mType = 39;

	this->field_A0 = a4;

	// the two 80 unit axes of the patch, from the yaw alone
	i32 yaw = pAngles->vy;
	i32 cosYaw = G_RCOSSIN_TBL[yaw & 0xFFF].cos;
	i32 sinNegYaw = G_RCOSSIN_TBL[(-yaw) & 0xFFF].sin;

	CVector axisU;
	CVector axisV;
	axisU.vx = 80 * sinNegYaw;
	axisU.vy = 0;
	axisU.vz = -80 * cosYaw;
	axisV.vx = 80 * cosYaw;
	axisV.vy = 0;
	axisV.vz = axisU.vx;

	this->field_C4[0] = (*pPos - axisU) - axisV;
	this->field_C4[1] = (*pPos + axisU) - axisV;
	this->field_C4[2] = (*pPos - axisU) + axisV;
	this->field_C4[3] = (*pPos + axisU) + axisV;

	this->SetQuadCoords();

	this->field_88 = *pPos;
	this->field_94 = *pAngles;

	for (i32 p = 0; p < 4; p++)
		this->field_F4[p] = Rnd(4096);

	for (i32 q = 0; q < 4; q++)
		this->field_104[q] = Rnd(120) + 30;

	this->mType = 11;
}

// @Ok
// @Matching
// 0x4A4B00
CSimbySlimeBase::~CSimbySlimeBase(void)
{
	delete this->field_B8;
	delete this->field_BC;
	delete this->field_C0;
}

// @Ok
// @Matching
// 0x4A4B80
void CSimbySlimeBase::SetQuadCoords(void)
{
	this->mPos = this->field_C4[0];
	this->field_B8->mPosB = this->field_C4[1];
	this->field_BC->mPosC = this->field_C4[2];
	this->field_C0->mPosD = this->field_C4[3];

	CVector midAB = (this->field_C4[0] + this->field_C4[1]) >> 1;
	CVector midBD = (this->field_C4[1] + this->field_C4[3]) >> 1;
	CVector midCD = (this->field_C4[2] + this->field_C4[3]) >> 1;
	CVector midAC = (this->field_C4[0] + this->field_C4[2]) >> 1;
	CVector centre = (midBD + midAC) >> 1;

	this->mPosD = centre;
	this->field_B8->mPosC = centre;
	this->field_BC->mPosB = centre;
	this->field_C0->mPos = centre;

	this->mPosB = midAB;
	this->field_B8->mPos = midAB;

	this->field_B8->mPosD = midBD;
	this->field_C0->mPosB = midBD;

	this->field_C0->mPosC = midCD;
	this->field_BC->mPosD = midCD;

	this->mPosC = midAC;
	this->field_BC->mPos = midAC;
}

// @NotOk
// Behaviour follows the original, 182 mnemonic diffs.
// 0x4A4ED0. Every corner wobbles around the centre, two of them follow with a
// random lag. a4 asks for a skid mark now and then.
void CSimbySlimeBase::SetPos(CVector* pPos, CSVector* pAngles, i32 a4)
{
	this->field_88 = *pPos;
	this->field_94 = *pAngles;

	if (this->field_A8)
	{
		this->field_A8--;
	}
	else
	{
		this->field_A8 = Rnd(5) + 5;
		this->field_B0 = Rnd(5) + 1;
	}

	if (this->field_AC)
	{
		this->field_AC--;
	}
	else
	{
		this->field_AC = Rnd(5) + 5;
		this->field_B4 = Rnd(5) + 1;
	}

	i32 yaw = pAngles->vy;

	CVector side;
	side.vx = G_RCOSSIN_TBL[yaw & 0xFFF].cos;
	CVector fwd;
	fwd.vx = G_RCOSSIN_TBL[(-yaw) & 0xFFF].sin;
	fwd.vz = -side.vx;
	side.vz = fwd.vx;

	this->field_F4[0] += this->field_104[0];
	i32 r = (this->field_A0 * (((20 * G_RCOSSIN_TBL[this->field_F4[0] & 0xFFF].sin) >> 12) + 80)) >> 8;
	CVector c0 = *pPos - r * (fwd + side);

	this->field_F4[1] += this->field_104[1];
	r = (this->field_A0 * (((20 * G_RCOSSIN_TBL[this->field_F4[1] & 0xFFF].sin) >> 12) + 80)) >> 8;
	CVector c1 = *pPos + r * (fwd - side);

	this->field_F4[2] += this->field_104[2];
	r = (this->field_A0 * (((20 * G_RCOSSIN_TBL[this->field_F4[2] & 0xFFF].sin) >> 12) + 80)) >> 8;
	CVector c2 = *pPos - r * (fwd - side);

	this->field_F4[3] += this->field_104[3];
	r = (this->field_A0 * (((20 * G_RCOSSIN_TBL[this->field_F4[3] & 0xFFF].sin) >> 12) + 80)) >> 8;
	CVector c3 = *pPos + r * (fwd + side);

	CVector oldA = this->field_C4[0];
	CVector oldC = this->field_C4[2];

	this->field_C4[0].vx += (c0.vx - this->field_C4[0].vx) >> this->field_B0;
	this->field_C4[0].vy = c0.vy;
	this->field_C4[0].vz += (c0.vz - this->field_C4[0].vz) >> this->field_B0;

	this->field_C4[1] = c1;

	this->field_C4[2].vy = c2.vy;
	this->field_C4[2].vx += (c2.vx - this->field_C4[2].vx) >> this->field_B4;
	this->field_C4[2].vz += (c2.vz - this->field_C4[2].vz) >> this->field_B4;

	this->field_C4[3] = c3;

	this->SetQuadCoords();

	if (this->field_84)
		this->field_84--;

	if (a4 && !this->field_84)
	{
		this->field_84 = Rnd(10) + 5;

		CSkidMark* pMark = new CSkidMark();
		pMark->mPos = oldA;
		pMark->mPosB = this->field_C4[1];
		pMark->mPosC = oldC;
		pMark->mPosD = this->field_C4[3];
	}
}

// @Ok
// @Matching
// 0x4A53E0
void CSimbySlimeBase::Move(void)
{
	this->field_A0 += this->field_A4;
	if (this->field_A0 > 256)
	{
		this->field_A0 = 256;
		this->field_A4 = 0;
	}

	if (this->field_A0 < 0)
	{
		this->field_A0 = 0;
		this->field_A4 = 0;
		if (!this->field_9C)
			return;
		this->Die();
	}

	if (this->field_9C)
		this->SetPos(&this->field_88, &this->field_94, 0);
}

// @Ok
void CSimbySlimeBase::ScaleUp(void)
{
	this->field_A4 = 32;
}

// @Ok
void CSimbySlimeBase::ScaleDown(void)
{
	this->field_A4 = -32;
}

// @Ok
void CSimbySlimeBase::ScaleDownAndDie(void)
{
	this->ScaleDown();
	this->field_9C = 1;
	this->mProtected = 0;
}

// gSimbyAttackData, confirmed in idb_globals.txt at 0x682C60.
static i32 * const gSimbyAttackData = reinterpret_cast<i32*>(0x682C60);

// @Ok
// No standalone address in the original: inlined into CSimby::AI
// (sub_4AE3D0, not yet in this repo, "dword_682C60 &= ~this->field_3F0"
// at 0x4ae6d7). Verified this function's body against that inlined code.
// Was a plain repo-local static before; switched to the confirmed fixed
// game address since it is shared with CSimby::AI.
void INLINE CSimby::ClearAttackData(void)
{
	*gSimbyAttackData &= ~this->field_3F0;
	this->field_3F0 = 0;
}

// @Ok
INLINE void CPunchOb::SendPulse(void)
{
	if (!this->field_328)
	{
		this->field_328 = 1;
		Trig_SendPulse(reinterpret_cast<u16*>(Trig_GetLinksPointer(this->mNode)));
	}
}

// @Ok
void INLINE CSimby::SetUpUnitFromDirection(CVector* a2, i32 a3)
{
	CSVector v4;
	v4.vy = a3;
	v4.vx = 0;
	v4.vz = 0;

	Utils_GetVecFromMagDir(a2, 1, &v4);
}


// @Ok
// verified against IDA decompile of sub_4A28C0 (0x4A28C0): field_68.vx was
// wrongly copied from mPos.vz, fixed to mPos.vx. SetTexture call was missing,
// added back (reads a Texture* from a table at 0x56EA9C, offset 44, same
// pattern as CSimbyDroplet's texture lookup at 0x56EAC4).
CEmber::CEmber(const CVector* a2, i32 a3)
{
	this->field_68.vx = 0;
	this->field_68.vy = 0;
	this->field_68.vz = 0;

	this->mPos = *a2;

	this->field_68.vx = this->mPos.vx;
	this->field_68.vz = this->mPos.vz;

	this->field_78.vx = Rnd(10) + 10;
	this->field_78.vy = Rnd(4096);
	this->field_78.vz = Rnd(4096);

	this->SetTexture(*(Texture **)(*reinterpret_cast<i32*>(0x56EA9C) + 44));

	this->mScale = Rnd(200) + 350;
	this->field_84 = 255;
	this->field_88 = 128;
	this->field_8C = 0;

	this->SetTint(0xFFu, 128, 0);
	this->SetSemiTransparent();
	this->field_74 = (a3 * (Rnd(5) + 5)) >> 8;

	this->mVel.vy = (a3 * (Rnd(5) + 6)) << 12 >> 8;
}

// @Ok
// @Matching
void Simby_CreateEmber(const u32* a1, u32*)
{
	new CEmber(reinterpret_cast<const CVector*>(a1[0]), a1[1]);
}

// @Ok
// @Validate
CSkidMark::CSkidMark(void)
{
	this->SetTexture(gAnimTable[25]->pTexture);
	this->SetSemiTransparent();
	this->SetTint(0x2Fu, 9, 44);
	this->mType = 18;
}

// @Ok
void CSkidMark::Move(void)
{
	if (++this->mAge > 40)
	{
		Bit_ReduceRGB(&this->mTint, 2);
		if (!(0xFFFFFF & this->mTint))
			this->Die();
	}
}

// written by the line of sight and path checks
extern SLineInfo line_info;
extern CVector ZeroVector;

// Anim sets copied into field_294 and field_298, exe 0x5521B8 (on the floor).
static const i32 gSimbyStandAnims[2] = { 0x201, 0 };

// Places the Simbies are moving to, one per bit of gSimbySlotMask, so two do
// not pick the same one. Exe 0x6A7B10.
static CVector gSimbyTargetPos[8];

// @NotOk
// Behaviour follows the original, 15 mnemonic diffs.
// 0x4A2680
i32 CSimby::RegisterTargetPos(CVector* pPos)
{
	for (i32 i = 0; i < 8; i++)
	{
		if (!(*gSimbySlotMask & (1 << i)) || this->field_3AC == i + 1)
		{
			if (!this->field_3AC)
				this->field_3AC = i + 1;
		}
		else if ((my_abs(pPos->vx - gSimbyTargetPos[i].vx) >> 12) < this->mRMinor
				&& (my_abs(pPos->vz - gSimbyTargetPos[i].vz) >> 12) < this->mRMinor)
		{
			return 0;
		}
	}

	print_if_false(this->field_3AC != 0, "Not enough slots.  Fire Matt.");

	gSimbyTargetPos[this->field_3AC - 1] = *pPos;
	*gSimbySlotMask |= 1 << (this->field_3AC - 1);
	return 1;
}

// @NotOk
// Behaviour follows the original, 81 mnemonic diffs.
// 0x4A94B0. Picks one of the three sides of Spidey that no other Simby uses.
i32 CSimby::SetAttackData(void)
{
	CSVector aim;
	aim.vx = 0;
	aim.vy = 0;
	aim.vz = 0;

	this->ClearAttackData();

	i32 slot = -1;
	i32 best = 5000;

	if (G_MECHLIST_PLAYER->field_57C
			|| (*gSimbyAttackData & 7) == 7
			|| G_MECHLIST_PLAYER->mHealth <= 0)
		return 0;

	Utils_CalcAim(&aim, &this->mPos, &G_MECHLIST_PLAYER->mPos);

	for (i32 i = 0; i < 3; i++)
	{
		if (!(*gSimbyAttackData & (1 << i)))
		{
			i32 angle = 1365 * i;
			i32 diff = angle - aim.vy;
			if (diff < -2048)
				diff += 4096;
			else if (diff > 2048)
				diff -= 4096;

			diff = my_abs(diff);
			if (diff < best)
			{
				this->field_39C = angle;
				// the original keeps the angle here, not the difference
				best = angle;
				slot = i;
				if (diff < 682)
					i = 3;
			}
		}
	}

	if (slot == -1)
		return 0;

	this->field_3F0 |= 1 << slot;
	*gSimbyAttackData |= 1 << slot;

	CSVector dir;
	dir.vx = 0;
	dir.vy = static_cast<i16>(this->field_39C);
	dir.vz = 0;
	Utils_GetVecFromMagDir(&this->field_374, 1, &dir);
	return 1;
}

// @NotOk
// Behaviour follows the original, 404 mnemonic diffs.
// 0x4A9A10. Checks if a jump to field_35C is free and lands on flat ground.
i32 CSimby::TryJumpToTargetPos(void)
{
	CVector hit;

	if (this->field_218 & 0x400000)
		return 0;
	if (this->field_2A4)
		return 0;
	if (Utils_CrapDist(this->mPos, this->field_35C) < 200)
		return 0;

	if (this->field_31C.bothFlags != 2
			&& my_abs(this->mPos.vy - G_MECHLIST_PLAYER->mPos.vy) < 409600
			&& this->DistanceToPlayer(3) < 500)
		return 0;

	i32 groundY = Utils_GetGroundHeight(&this->field_35C, 280, 280, 0);
	if (groundY == -1)
		return 0;

	this->field_35C.vy = groundY - (this->mRMinor >> 1);

	// top of the jump arc
	CVector mid = (this->mPos >> 1) + (this->field_35C >> 1);
	mid.vy -= 0x118000;
	this->field_3A8 = 280;

	if (!Utils_LineOfSight(&this->mPos, &mid, &hit, 0))
	{
		this->field_3A8 = ((this->mPos.vy - hit.vy) >> 12) - 50;
		if (this->field_3A8 < 800)
			return 0;
		mid.vy = hit.vy + 0x32000;
	}

	this->field_2A8 |= 0x20000;

	CVector landHit;
	CVector start;
	start.vx = this->mPos.vx;
	start.vy = this->mPos.vy - 0x30000;
	start.vz = this->mPos.vz;

	if (this->field_31C.bothFlags != 2
			&& (Utils_CheckObjectCollision(&this->mPos, &mid, G_MECHLIST_PLAYER, this)
				|| Utils_CheckObjectCollision(&mid, &this->field_35C, G_MECHLIST_PLAYER, this)))
	{
#ifdef SPIDEY_STANDALONE
		// the original returns with the path check flag still set
		this->field_2A8 &= ~0x20000;
#endif
		return 0;
	}

	i32 upBlocked = this->PathCheck(&start, &mid, 0, 55);
	i32 downBlocked = 0;
	if (!upBlocked)
		downBlocked = this->PathCheck(&mid, &this->field_35C, &landHit, 55);

	this->field_2A8 &= ~0x20000;

	if (upBlocked)
		return 0;

	if (!downBlocked)
	{
		CBody* pBody;
		i32 y = Utils_GetGroundHeight(&this->field_35C, 280, 280, &pBody);
		if (y == -1)
			return 0;

		CVector probe;
		probe.vx = this->field_35C.vx + 0x1000;
		probe.vy = this->field_35C.vy;
		probe.vz = this->field_35C.vz + 0x1000;
		if (my_abs(Utils_GetGroundHeight(&probe, 280, 280, 0) - y) > 0x2000)
			return 0;

		probe.vx -= 0x2000;
		if (my_abs(Utils_GetGroundHeight(&probe, 280, 280, 0) - y) > 0x2000)
			return 0;

		if (pBody)
			return 0;

		if (!this->RegisterTargetPos(&this->field_35C))
			return 0;

		this->field_35C.vy = y;
	}
	else
	{
		if (downBlocked != 2)
			return 0;

		if (Utils_CrapXZDist(landHit, this->field_35C) < 30)
			landHit -= this->field_368 * (this->mRMinor >> 1);

		i32 y = Utils_GetGroundHeight(&landHit, 280, 280, 0);
		if (y == -1)
			return 0;

		CVector probe;
		probe.vx = this->field_35C.vx + 0x1000;
		probe.vy = this->field_35C.vy;
		probe.vz = this->field_35C.vz + 0x1000;
		if (my_abs(Utils_GetGroundHeight(&probe, 280, 280, 0) - y) > 0x2000)
			return 0;

		probe.vx -= 0x2000;
		if (my_abs(Utils_GetGroundHeight(&probe, 280, 280, 0) - y) > 0x2000)
			return 0;

		this->field_35C = landHit;
		if (!this->RegisterTargetPos(&this->field_35C))
			return 0;

		this->field_35C.vy = y;
	}

	i32 frames = Utils_CrapXZDist(this->mPos, this->field_35C);
	frames = frames > 24 ? frames / 24 : 1;
	this->field_3CC = frames;
	if (frames < 14)
		this->field_3CC = 14;
	this->field_3D0 = 4096 / this->field_3CC;
	return 1;
}

// @NotOk
// Behaviour follows the original, 65 mnemonic diffs.
// 0x4A9620. 0 walks up to Spidey, 1 jumps to him.
i32 CSimby::AttemptAttackMethod(i32 method)
{
	switch (method)
	{
		case 0:
		{
			CVector hit;
			CVector start;

			this->field_35C = G_MECHLIST_PLAYER->mPos - 250 * this->field_374;

			start.vx = this->mPos.vx;
			start.vy = this->mPos.vy;
			start.vz = this->mPos.vz;

			if (!(this->field_218 & 0x200000))
			{
				i32 dy = (this->field_21E - 50) << 12;
				start.vy += dy;
				this->field_35C.vy += dy;
			}

			if (!this->RegisterTargetPos(&this->field_35C))
				return 0;

			i32 res = this->PathCheck(&start, &this->field_35C, &hit, 50);
			if (!res)
				return 1;

			if (res != 2
					|| Utils_CrapXZDist(G_MECHLIST_PLAYER->mPos, hit) <= 150
					|| (!(this->field_218 & 0x200000) && this->PathCheck(&this->mPos, &hit, 0, 50)))
				return 0;

			this->field_35C = hit;
			return this->RegisterTargetPos(&this->field_35C) != 0;
		}
		case 1:
			this->field_35C = G_MECHLIST_PLAYER->mPos - (350 - this->mRMinor) * this->field_374;
			return this->TryJumpToTargetPos();
		default:
			print_if_false(0, "Unknown attack method.");
			return 0;
	}
}

// @NotOk
// Behaviour follows the original, 333 mnemonic diffs.
// 0x4A9F00. 0 jumps away from a wall, 1 runs off it, 2 climbs to the ceiling.
i32 CSimby::GetToTarget(i32 step)
{
	switch (step)
	{
		case 0:
			this->field_35C = this->mPos + this->field_368 * 1000;
			return this->TryJumpToTargetPos();

		case 1:
		{
			CVector hit;
			CVector start;

			this->field_35C = this->mPos + this->field_368 * 1200;

			start.vx = this->mPos.vx;
			start.vy = this->mPos.vy;
			start.vz = this->mPos.vz;

			if (!(this->field_218 & 0x200000))
			{
				i32 dy = (this->field_21E - 50) << 12;
				start.vy += dy;
				this->field_35C.vy += dy;
			}

			if (my_abs(this->mPos.vy - this->field_35C.vy) > 614400)
				return 0;

			i32 res = this->PathCheck(&start, &this->field_35C, &hit, 50);
			if (!res)
				return 1;

			if (res != 2
					|| Utils_CrapXZDist(this->mPos, hit) <= 280
					|| (!(this->field_218 & 0x200000) && this->PathCheck(&this->mPos, &hit, 0, 50)))
				return 0;

			this->field_218 |= 1;
			this->field_35C = hit - this->field_368 * 140;

			CSVector aim;
			aim.vx = 0;
			aim.vy = 0;
			aim.vz = 0;

			CVector normal;
			normal.vx = line_info.Normal.vx;
			normal.vy = line_info.Normal.vy;
			normal.vz = line_info.Normal.vz;

			CVector from = this->mPos - (normal << 14);
			Utils_CalcAim(&aim, &this->mPos, &from);
			this->field_398 = (this->mAngles.vy + aim.vy) >> 1;
			return 1;
		}

		case 2:
		{
			if (this->field_218 & 0x400000)
				return 0;

			CVector hit;
			CVector top;
			top.vx = this->mPos.vx;
			top.vy = this->mPos.vy - 0x5DC000;
			top.vz = this->mPos.vz;

			this->field_2A8 |= 0x20000;
			i32 res = this->PathCheck(&this->mPos, &top, &this->field_380, 55);
			this->field_2A8 &= ~0x20000;

			if (res != 2)
				return 0;

			if (this->mPos.vy - this->field_380.vy <= 3072000)
				return 0;

			SLineInfo info;
			info.StartCoords.vx = this->field_380.vx;
			info.StartCoords.vy = this->field_380.vy;
			info.StartCoords.vz = this->field_380.vz;
			info.EndCoords.vx = this->field_380.vx;
			info.EndCoords.vy = this->field_380.vy - (this->mRMinor << 12);
			info.EndCoords.vz = this->field_380.vz;

			M3dColij_InitLineInfo(&info);
			info.RecordTriggerZoneHits = 0;
			M3dZone_LineToItem(&info, 1);
			if (info.pItem)
				this->field_380.vy = info.Position.vy + 0x5000;

			this->field_2A8 |= 0x20000;
			this->field_35C = this->mPos + this->field_368 * 1500;
			this->field_35C.vy = this->field_380.vy;
			res = this->PathCheck(&this->field_380, &this->field_35C, &hit, 55);
			this->field_2A8 &= ~0x20000;

			if (!res)
				return this->RegisterTargetPos(&this->field_35C) != 0;

			if (res != 2)
				return 0;

			hit -= this->field_368 * this->mRMinor;
			if (Utils_CrapXZDist(this->mPos, hit) <= 250)
				return 0;

			if (!this->RegisterTargetPos(&hit))
				return 0;

			i32 frames = (this->mPos.vy - this->field_35C.vy) >> 12;
			frames = frames > 50 ? frames / 50 : 1;
			this->field_3CC = frames;
			if (frames < 14)
				this->field_3CC = 14;
			this->field_3D0 = 4096 / this->field_3CC;
			this->field_35C = hit;
			return 1;
		}

		default:
			print_if_false(0, "Unknown step in GetToTarget");
			return 0;
	}
}

// @NotOk
// Behaviour follows the original, 86 mnemonic diffs.
// 0x4A9830
void CSimby::MoveInForAttack(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			if (this->field_298.Bytes[1])
			{
				this->RunAnim(6, 0, -1);
				this->field_294.Int = gSimbyStandAnims[0];
				this->field_298.Int = gSimbyStandAnims[1];
				this->dumbAssPad = 10;
			}
			else if (this->SetAttackData())
			{
				this->dumbAssPad++;
			}
			else
			{
				this->field_31C.bothFlags = 4;
				this->dumbAssPad = 0;
			}
			break;

		case 1:
			if (Utils_CrapDist(this->mPos, this->field_35C) >= 50)
			{
				if (this->AttemptAttackMethod(0))
				{
					this->field_31C.bothFlags = 21;
					this->dumbAssPad = 0;
					break;
				}
			}
			this->dumbAssPad++;
			break;

		case 2:
			if (this->AttemptAttackMethod(1))
			{
				CSVector aim;
				aim.vx = 0;
				aim.vy = 0;
				aim.vz = 0;
				Utils_CalcAim(&aim, &this->mPos, &this->field_35C);

				this->field_398 = aim.vy;
				aim.vx = 0;
				aim.vy = static_cast<i16>(this->field_398);
				aim.vz = 0;
				Utils_GetVecFromMagDir(&this->field_368, 1, &aim);

				this->field_31C.bothFlags = 16;
				this->dumbAssPad = 0;
			}
			else
			{
				this->field_31C.bothFlags = 4;
				this->field_218 |= 8;
				this->dumbAssPad = 0;
			}
			break;

		case 10:
			if (this->mAnimFinished)
				this->dumbAssPad = 0;
			break;

		default:
			print_if_false(0, "Unknown step in GetToTarget");
			break;
	}
}

// @NotOk
// Behaviour follows the original, 37 mnemonic diffs.
// 0x4AA4D0
void CSimby::WalkToTarget(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->Neutralize();
			this->field_212 = 20;

			SMoveToInfo info;
			info.field_0 = this->field_35C;
			info.field_C = 150;
			info.field_10 = 80;
			info.field_14 = 500;

			new CAIProc_MoveTo(this, &info, 1);
			this->dumbAssPad++;
			break;
		}

		case 1:
			this->RunAppropriateAnim();
			if (this->mPlayerDist < static_cast<u32>(this->mRMinor) + G_MECHLIST_PLAYER->mRMinor)
			{
				this->Neutralize();
				this->RegisterTargetPos(&this->mPos);

				if (!G_MECHLIST_PLAYER->field_57C)
				{
					this->field_31C.bothFlags = 17;
					this->dumbAssPad = 0;
				}
				else
				{
					this->RunAnim(this->field_298.Bytes[0], 0, -1);
					this->dumbAssPad++;
				}
			}
			else if (this->field_288 & 1)
			{
				this->field_288 &= ~1;
				this->field_31C.bothFlags = 4;
				this->dumbAssPad = 0;
			}
			break;

		case 2:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 4;
				this->dumbAssPad = 0;
			}
			break;

		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @NotOk
// Behaviour follows the original, 82 mnemonic diffs.
// 0x4AA770
void CSimby::SlideToAttack(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->Neutralize();

			SMoveToInfo info;
			info.field_0 = this->field_35C;
			info.field_C = 150;
			info.field_10 = 0;
			info.field_14 = 0;

			new CAIProc_MoveTo(this, &info, 1);
			new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 0, 80, 0);

			SFX_PlayPos((358 - (Rnd(2) != 0)) | 0x8000, &this->mPos, 0);

			this->field_1F8 = 0;
			this->dumbAssPad++;
			break;
		}

		case 1:
			this->RunAppropriateAnim();

			if (this->field_1F8++ >= 3)
			{
				this->field_1F8 = 0;

				if (!G_MECHLIST_PLAYER->field_57C
						&& my_abs(this->mPos.vy - G_MECHLIST_PLAYER->mPos.vy) < 409600
						&& this->DistanceToPlayer(2) < 350
						&& Utils_LineOfSight(&this->mPos, &G_MECHLIST_PLAYER->mPos, 0, 0)
						&& this->RegisterTargetPos(&this->mPos))
				{
					this->Neutralize();
					this->field_31C.bothFlags = 17;
					this->dumbAssPad = 0;
					return;
				}
			}

			if (this->field_288 & 1)
			{
				this->field_288 &= ~1;

				if (!G_MECHLIST_PLAYER->field_57C
						&& my_abs(this->mPos.vy - G_MECHLIST_PLAYER->mPos.vy) < 409600)
					this->field_31C.bothFlags = 17;
				else
					this->field_31C.bothFlags = 4;
				this->dumbAssPad = 0;
			}
			break;

		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// Links packet of the Simby model in the exe, the word at +2 is the joint count.
static i16 * const gSimbyLinks = reinterpret_cast<i16*>(0x5554A0);

// @NotOk
// Behaviour follows the original, 65 mnemonic diffs.
// 0x4AA9B0. The ribbon that stretches from the old puddle to the new one.
void CSimby::DrawTheSlinkySomBitch(void)
{
	i32 total = this->field_448;
	i32 prev = this->field_418[6];

	for (i32 i = 6; i >= 0; i--)
	{
		total += this->field_418[i];

		i32 z = total * ((this->field_35C.vz - this->field_350.vz) >> 12) + this->field_350.vz;
		i32 y = total * ((this->field_35C.vy - this->field_350.vy) >> 12) + this->field_350.vy
			- this->field_3A8 * G_RCOSSIN_TBL[(total >> 1) & 0xFFF].sin;

		if (this->field_340)
		{
			CVector* pPos = &this->field_340->field_44[i].mPos;
			pPos->vx = total * ((this->field_35C.vx - this->field_350.vx) >> 12) + this->field_350.vx;
			pPos->vy = y;
			pPos->vz = z;

			this->field_340->SetWidthi(i, 30 - ((175 * ((prev + this->field_418[i]) >> 1)) >> 12));
			prev = this->field_418[i];
		}
	}
}

// @NotOk
// Behaviour follows the original, 53 mnemonic diffs.
// 0x4AAAE0. Returns 1 when the Simby is back at full size.
i32 CSimby::ScaleUpFromSlinkPlease(void)
{
	this->field_334 += this->field_80;

	if (this->field_334 <= 30)
	{
		i32 scale = 136 * this->field_334;
		this->mScale.vx = this->mScale.vy = this->mScale.vz = static_cast<i16>(scale);
		this->field_21E = static_cast<i16>((100 * scale) >> 12);
		this->mPos.vy = this->field_2A0 - scale * this->field_21E;
		this->SetHeight(0, 100, 600);

		if (this->field_338)
			this->field_338->field_328 = ((1904 * scale) >> 12) + 4096;
		return 0;
	}

	this->mFlags &= ~0x200;
	this->field_21E = 100;
	this->field_218 &= ~0x20000;
	this->field_334 = 30;

	if (this->field_338)
		delete this->field_338;
	this->field_338 = 0;

	this->mScale.vx = this->mScale.vy = this->mScale.vz = 4096;
	this->field_218 &= ~0x10000;
	return 1;
}

// @NotOk
// Behaviour follows the original, 113 mnemonic diffs.
// 0x4AABF0. Sinks into a puddle, stretches to field_35C and rises there.
void CSimby::SlinkToTarget(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->CycleAnim(this->field_298.Bytes[0], 1);
			new CAIProc_LookAt(this, this->field_398, 2, 80, 20);
			this->dumbAssPad++;
			break;

		case 1:
			if (this->field_288 & 2)
			{
				this->field_288 &= ~2;

				this->field_350 = this->mPos;
				this->field_2A0 = this->mPos.vy + (this->field_21E << 12);
				this->field_3F8 = this->field_35C - this->mPos;
				this->field_410 = this->field_3F8.Length();
				this->field_3F8 >>= 12;

				i32 frames = this->field_410 / 35;
				if (!frames)
					frames = 5;
				this->field_444 = 4096 / frames;

				for (i32 i = 0; i < gSimbyLinks[1]; i++)
				{
					this->mpJoints[i].Displacement.vz = 0;
					this->mpJoints[i].Displacement.vy = 0;
					this->mpJoints[i].Displacement.vx = 0;
				}

				memset(this->field_418, 0, 7 * sizeof(i32));
				this->mFlags |= 0x200;
				this->mScale.vx = this->mScale.vy = this->mScale.vz = 4096;
				this->field_448 = 0;
				this->field_218 |= 0x10000;
				this->field_334 = 30;

				if (!this->field_338)
				{
					this->field_338 = new CSimbyBase(&this->mPos, &this->mAngles, this);
					this->field_218 |= 0x20000;
					this->field_338->field_324 = 1;
					this->field_338->field_328 = 4096;
				}

				this->dumbAssPad++;
			}
			break;

		case 2:
		{
			this->field_334 -= this->field_80;
			if (this->field_334 < 0)
				this->field_334 = 0;

			i16 scale = static_cast<i16>(136 * this->field_334);
			this->mScale.vy = this->mScale.vz = this->mScale.vx = scale;
			this->field_21E = static_cast<i16>((100 * scale) >> 12);
			i32 y = this->field_2A0 - scale * this->field_21E;
			this->field_350.vy = y;
			this->mPos.vy = y;

			if (this->field_338)
				this->field_338->field_328 = ((1904 * (4096 - scale)) >> 12) + 4096;

			if (this->field_334 > 0)
				break;

			if (this->field_338)
				this->field_338->field_328 = 6000;
			this->field_218 |= 0x40000;

			this->field_340 = new CSimpleTexturedRibbon(6);
			this->field_340->mProtected = 1;
			this->field_340->SetTexture(gAnimTable[24][2].pTexture);
			this->field_340->SetOpaque();
			this->field_340->SetRGB(0x6A, 0x11, 0x98);
			this->field_340->SetWidth(10);

			if (this->field_3D8)
			{
				this->field_3D8->ScaleDownAndDie();
				this->field_3D8 = 0;
			}

			SFX_PlayPos(0x8162, &this->mPos, 0);
			this->dumbAssPad++;
		}
		// falls through
		case 3:
		{
			this->field_3A0 |= 0x10;

			i32 carry = 0;
			i32 active = 0;
			for (i32 i = 0; i < 7; i++)
			{
				if (this->field_418[i] < 585)
				{
					active = 1;
					i32 step = carry ? carry : this->field_444 * this->field_80;
					carry = 0;
					this->field_418[i] += step;

					if (this->field_418[i] > 585)
					{
						carry = this->field_418[i] - 585;
						this->field_418[i] = 585;
					}
					else
					{
						if (this->field_338)
						{
							this->field_338->field_328 =
								(6000 * (4681 - 585 * i - this->field_418[i])) >> 12;
							print_if_false(this->field_338->field_328 > 0, "Shit, base is scaling to zero!");
						}
						i = 7;
					}
				}
			}

			this->DrawTheSlinkySomBitch();

			if (!active)
			{
				this->dumbAssPad++;

				// the old puddle shrinks away and deletes itself
				if (this->field_338)
					this->field_338->field_328 = 0;

				this->field_338 = new CSimbyBase(&this->field_35C, &this->mAngles, this);
				this->field_338->field_328 = 100;
				this->field_338->field_324 = 1;
				this->field_338->mScale.vz = 100;
				this->field_338->mScale.vy = 100;
				this->field_338->mScale.vx = 100;

				this->field_21E = 0;
				this->field_334 = 0;
				this->mPos = this->field_35C;
				this->field_2A0 = this->field_35C.vy;
			}
			break;
		}

		case 4:
		{
			this->field_3A0 |= 0x10;

			i32 carry = 0;
			i32 active = 0;
			for (i32 i = 6; i >= 0; i--)
			{
				i32 old = this->field_418[i];
				if (old > 0)
				{
					active = 1;
					if (!carry)
						carry = this->field_444 * this->field_80;
					this->field_418[i] -= carry;
					carry = 0;

					if (this->field_418[i] >= 0)
					{
						this->field_448 += old - this->field_418[i];
						i = -1;
					}
					else
					{
						carry = -this->field_418[i];
						this->field_418[i] = 0;
						this->field_448 += old;
					}
				}
			}

			if (this->field_338)
				this->field_338->field_328 = (6000 * this->field_448) >> 12;

			this->DrawTheSlinkySomBitch();

			if (!active)
			{
				this->RunAnim(0, 0, -1);

				if (!this->field_3D8)
				{
					this->field_3D8 = new CSimbySlimeBase(&this->field_35C, &this->mAngles, 0);
					this->field_3D8->mProtected = 1;
					this->field_3D8->ScaleUp();
				}

				this->field_218 &= ~0x40000;

				if (this->field_340)
					delete this->field_340;
				this->field_340 = 0;

				this->dumbAssPad++;
			}
			break;
		}

		case 5:
			if (this->ScaleUpFromSlinkPlease())
			{
				if (this->field_31C.bothFlags == 24)
					this->field_31C.bothFlags = 2;
				else
					this->field_31C.bothFlags = 4;
				this->dumbAssPad = 0;
			}
			break;

		default:
			print_if_false(0, "Unknown substate!\n");
			break;
	}
}

// @NotOk
// Behaviour follows the original, 9 mnemonic diffs.
// 0x4AB490. Keeps field_3A4 at the ceiling height above the Simby.
i32 CSimby::StillTouchingCeiling(void)
{
	SLineInfo info;
	info.StartCoords.vx = this->mPos.vx;
	info.StartCoords.vy = this->mPos.vy + (this->mRMinor << 12);
	info.StartCoords.vz = this->mPos.vz;
	info.EndCoords.vx = this->mPos.vx;
	info.EndCoords.vy = this->mPos.vy - (this->mRMinor << 12);
	info.EndCoords.vz = this->mPos.vz;

	M3dColij_InitLineInfo(&info);
	info.RecordTriggerZoneHits = 0;
	M3dZone_LineToItem(&info, 1);

	if (!info.pItem)
		return 0;

	this->field_3A4 = info.Position.vy;
	return 1;
}

// @Ok
// @Matching
// 0x4AD210. Stretches the two hand joints towards Spidey. Returns 1 when he
// is out of reach.
i32 CSimby::DoStretch(i32 jointA, i32 jointB)
{
	this->mFlags |= 4;
	this->field_3A0 |= 1;

	CVector target = G_MECHLIST_PLAYER->mPos;
	target.vy -= 0x22000;

	this->mpJoints[jointB].Displacement.vz = 0;
	this->mpJoints[jointB].Displacement.vy = 0;
	this->mpJoints[jointB].Displacement.vx = 0;
	this->mpJoints[jointA].Displacement.vz = 0;
	this->mpJoints[jointA].Displacement.vy = 0;
	this->mpJoints[jointA].Displacement.vx = 0;

	this->ApplyPose(gSimbyLinks);

	CVector hookPos;
	SHook hook;
	hook.Part.vx = 0;
	hook.Part.vy = 0;
	hook.Part.vz = 0;
#ifdef SPIDEY_STANDALONE
	// the original leaves it unset when no attack flag is on
	hook.Offset = 0;
#endif
	switch (this->field_218 & 0x700)
	{
		case 0x100:
			hook.Offset = 14;
			break;
		case 0x200:
			hook.Offset = 11;
			break;
		case 0x400:
			hook.Offset = 8;
			break;
	}
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&hookPos), this, &hook);

	CVector reach = ((target - hookPos) >> 12) * this->field_230 * this->field_3B0;
	CVector end = reach + hookPos;
	reach >>= 12;

	if (this->DistanceToPlayer(2) <= 525
			&& my_abs(this->mPos.vy - G_MECHLIST_PLAYER->mPos.vy) <= 0x190000
			&& Utils_LineOfSight(&this->mPos, &end, 0, 0))
	{
		MATRIX invTransform;
		M3dMaths_TransposeMatrix1(&this->mTransform, &invTransform);
		gte_SetRotMatrix(&invTransform);
		gte_ldlvl(reinterpret_cast<VECTOR*>(&reach));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&reach));

		this->mpJoints[jointA].Displacement.vx = static_cast<i16>((reach.vx << 4) / 2);
		this->mpJoints[jointA].Displacement.vy = static_cast<i16>((reach.vy << 4) / 2);
		this->mpJoints[jointA].Displacement.vz = static_cast<i16>((reach.vz << 4) / 2);
		this->mpJoints[jointB].Displacement.vx = static_cast<i16>((reach.vx << 4) / 2);
		this->mpJoints[jointB].Displacement.vy = static_cast<i16>((reach.vy << 4) / 2);
		this->mpJoints[jointB].Displacement.vz = static_cast<i16>((reach.vz << 4) / 2);
		return 0;
	}

	this->dumbAssPad = 4;
	return 1;
}

// Anim sets for the ceiling, exe 0x5521C8.
static const i32 gSimbyCeilingAnims[2] = { 0x21212120, 0x21F };

// @NotOk
// 0x4AB570. Stretches up to the ceiling point in field_380 and hangs there.
// Behaviour follows the original, 484 mnemonic diffs left.
void CSimby::ClimbToTarget(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->field_350 = this->mPos;
			this->field_350.vy += this->field_21E << 12;
			this->mFlags |= 0x200;
			this->mScale.vx = this->mScale.vy = this->mScale.vz = 4096;
			this->CycleAnim(this->field_298.Bytes[0], 1);

			if (!this->field_338)
			{
				this->field_338 = new CSimbyBase(&this->mPos, &this->mAngles, this);
				new CAIProc_StateSwitchSendMessage(this, 17);
				this->field_338->field_324 = 1;
				this->field_338->field_328 = 4096;
			}
			this->dumbAssPad++;
			break;

		case 1:
			this->mScale.vx -= 250;
			this->mScale.vy = this->mScale.vz = this->mScale.vx;
			this->mPos.vy = this->field_350.vy - this->mScale.vx * this->field_21E;

			if (this->field_338)
				this->field_338->field_328 = ((1904 * (4096 - this->mScale.vx)) >> 12) + 4096;

			if (this->mScale.vx <= 250)
			{
				this->field_3A0 |= 0x10;
				if (this->field_338)
					this->field_338->field_328 = 6000;

				this->field_340 = new CSimpleTexturedRibbon(9);
				this->field_340->mProtected = 1;
				this->field_340->SetTexture(gAnimTable[24][2].pTexture);
				this->field_340->SetOpaque();
				this->field_340->SetRGB(0x6A, 0x11, 0x98);
				this->field_340->SetWidth(30);

				for (i32 i = 0; i < 10; i++)
					this->field_340->field_44[i].mPos = this->mPos;

				// lengths of the ribbon segments, all of it starts at the floor
				this->field_418[0] = 900;
				this->field_230 = 0;
				memset(&this->field_418[1], 0, 9 * sizeof(i32));
				this->field_410 = (this->field_350.vy - this->field_380.vy) >> 12;
				this->dumbAssPad++;

				SFX_PlayPos((363 - (Rnd(2) != 0)) | 0x8000, &this->mPos, 0);
			}
			break;

		case 2:
		{
			i32 active = 0;
			print_if_false(this->field_340 != 0, "What where'd slinkribbon go?");
			this->field_3A0 |= 0x10;

			i32 i;
			for (i = 0; i < 8; i++)
			{
				i32 len = this->field_418[i];
				if (len > this->field_418[i + 1])
				{
					i32 step;
					if (len < 100)
					{
						step = (400 * len) >> 12;
					}
					else
					{
						i32 rest = len - 100;
						step = rest * ((40 * this->field_410 * ((455 * rest) >> 12)) >> 12)
							/ (this->field_410 + 3);
						if (step < 20)
							step = 20;
						if (step > rest)
							step = rest;
					}

					this->field_418[i + 1] += step;
					this->field_418[i] -= step;
					if (step)
						active = 1;
				}
			}

			this->field_230 += this->field_80;
			if (this->field_230 >= 20)
			{
				this->field_230 = 20;

				if (!this->field_33C)
				{
					this->field_33C = new CSimbyBase(&this->field_380, &this->mAngles, this);
					this->field_33C->mAngles.vx = -2048;
					this->field_33C->mScale.vz = 100;
					this->field_33C->mScale.vy = 100;
					this->field_33C->mScale.vx = 100;
					this->field_33C->field_324 = 1;
					this->field_33C->field_328 = 1024;
				}

				if (!active)
				{
					if (this->field_338)
					{
						this->field_338->field_324 = 0;
						this->field_338 = 0;
					}

					if (this->field_3D8)
					{
						this->field_3D8->ScaleDownAndDie();
						this->field_3D8 = 0;
					}

					this->dumbAssPad++;
				}
			}
			else if (this->field_338)
			{
				this->field_338->field_328 = 6000 - ((388416 * this->field_230) >> 12);
			}

			i32 total = this->field_418[9];
			i32 prev = total;
			i32 stretch = (204 * this->field_230 * this->field_410) >> 12;
			for (i = 8; i >= 0; i--)
			{
				if (this->field_340)
				{
					total += this->field_418[i];
					this->field_340->field_44[i].mPos.vy =
						this->mPos.vy - ((40 * stretch * ((455 * total) >> 12)) & 0xFFFFF000);

					if (!i && this->field_33C)
						this->field_340->field_44[0].mPos.vy = this->field_380.vy;

					i32 width = (prev + this->field_418[i]) >> 1;
					if (width <= 100)
						this->field_340->SetWidthi(i, 30 - ((1000 * width) >> 12));
					else
						this->field_340->SetWidthi(i, 5);

					prev = this->field_418[i];
				}
			}
			break;
		}

		case 3:
		{
			print_if_false(this->field_340 != 0, "Where did slinkribbon go");

			i32 total = 0;
			for (i32 i = 0; i < 9; i++)
			{
				this->field_418[i] += -6 * this->field_80;
				if (this->field_418[i] < 0)
					this->field_418[i] = 0;

				this->field_340->field_44[i + 1].mPos.vy =
					this->field_380.vy + ((40 * this->field_410 * ((455 * total) >> 12)) & 0xFFFFF000);
				total += this->field_418[i];
			}

			this->field_340->SetWidthi(8, 17);
			this->field_340->SetWidthi(9, 1);

			if (this->field_33C)
				this->field_33C->field_328 = ((199040 * (100 - ((455 * total) >> 12))) >> 12) + 1024;

			this->field_3A0 |= 0x10;

			if (!total)
			{
				this->mPos.vy = this->field_380.vy;
				this->mFlags |= 0x200;
				this->mScale.vx = this->mScale.vy = this->mScale.vz = 0;
				this->field_218 |= 0x80;
				this->field_294.Int = gSimbyCeilingAnims[0];
				this->field_298.Int = gSimbyCeilingAnims[1];

				if (!this->field_3D8)
				{
					this->field_3D8 = new CSimbySlimeBase(&this->mPos, &this->mAngles, 0);
					this->field_3D8->mProtected = 1;
					this->field_3D8->ScaleUp();
				}

				this->RunAnim(31, 0, -1);
				this->field_3D4 = 0x1000u / static_cast<u16>(
						G_PSXREGION[this->mRegion].pAnimFile[2 * this->mAnim + 2]);

				if (this->field_340)
					delete this->field_340;
				this->field_340 = 0;

				this->dumbAssPad++;
			}
			break;
		}

		case 4:
		{
			i32 scale = this->mFrame * this->field_3D4;
			this->mScale.vz = static_cast<i16>(scale);
			this->mPos.vy = this->field_380.vy + scale * this->field_21E;
			this->mScale.vy = static_cast<i16>(scale);
			this->mScale.vx = static_cast<i16>(scale);

			if (this->field_33C)
				this->field_33C->field_328 = ((1904 * scale) >> 12) + 4096;

			if (this->mAnimFinished)
			{
				this->mPos.vy = this->field_380.vy + (this->field_21E << 12);
				this->mFlags &= ~0x200;

				if (this->field_33C)
					this->field_33C->field_328 = 0;
				this->field_33C = 0;

				this->mScale.vx = this->mScale.vy = this->mScale.vz = 4096;
				this->CycleAnim(this->field_298.Bytes[0], 1);

				this->field_35C.vy = this->mPos.vy;

				SMoveToInfo info;
				info.field_0 = this->field_35C;
				info.field_C = 200;
				info.field_10 = 80;
				info.field_14 = 500;
				new CAIProc_MoveTo(this, &info, 1);

				this->field_218 |= 0x80;
				this->dumbAssPad++;
				this->field_230 = 10;
				this->field_1F8 = 25;
			}
			break;
		}

		case 5:
		{
			this->RunAppropriateAnim();
			this->RunTimer(&this->field_1F8);

			if (!Rnd(5))
			{
				// the original throws these two away
				Rnd(this->mRMinor);
				Rnd(this->mRMinor);
				new CSimbyDrop(&this->mPos, &ZeroVector, Web_GetGroundY(&this->mPos), 0);
			}

			if (!this->field_1F8
					&& this->DistanceToPlayer(2) < 300
					&& this->DistanceToPlayer(2) > 100)
			{
				this->field_31C.bothFlags = 8;
				this->dumbAssPad = 0;
			}
			else if (this->field_288 & 1)
			{
				this->field_288 &= ~1;
				this->field_31C.bothFlags = 8;
				this->dumbAssPad = 0;
			}
			else
			{
				this->RunTimer(&this->field_230);
				if (!this->field_230)
				{
					this->field_230 = 10;
					if (this->StillTouchingCeiling())
					{
						this->mPos.vy += (this->field_3A4 - this->mPos.vy + 0x50000) >> 3;
					}
					else
					{
						this->field_31C.bothFlags = 8;
						this->dumbAssPad = 0;
					}
				}
			}
			break;
		}

		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @NotOk
// 0x4AC180. Lets go of the ceiling (or falls) and lands.
// Behaviour follows the original, 441 mnemonic diffs left.
void CSimby::DropDown(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();

			if (this->field_3D8)
			{
				this->field_3D8->ScaleDownAndDie();
				this->field_3D8 = 0;
			}

			if (this->field_298.Bytes[1])
			{
				this->field_294.Int = gSimbyStandAnims[0];
				this->field_298.Int = gSimbyStandAnims[1];
			}

			if (!(this->field_218 & 0x80))
			{
				this->field_3A0 |= 2;

				i32 groundY = Utils_GetGroundHeight(&this->mPos, 0, 2000, &this->field_2A4);
				if (groundY == -1)
				{
					this->field_31C.bothFlags = 19;
					this->dumbAssPad = 0;
				}
				else if (this->field_2A4)
				{
					this->field_230 = 0x1E000;
					this->field_218 &= ~0x4000;
					this->dumbAssPad = 5;
				}
				else
				{
					this->field_380 = this->mPos;
					this->field_380.vy = groundY - (this->field_21E << 12);

					if (this->field_31C.bothFlags == 20
							|| my_abs(this->field_380.vy - this->mPos.vy) > 0x14000)
					{
						this->CycleAnim(36, 1);
						this->field_230 = 0x1E000;
						this->dumbAssPad++;
					}
					else
					{
						this->CycleAnim(this->field_298.Bytes[0], 1);
						this->SetHeight(1, 5, 150);
						this->dumbAssPad = 3;
					}
				}
			}
			else
			{
				this->field_218 &= ~0x80;
				this->RunAnim(52, 0, -1);
				SFX_PlayPos((345 - (Rnd(2) != 0)) | 0x8000, &this->mPos, 0);
				this->dumbAssPad = 15;
			}
			break;

		case 1:
			this->mPos.vy += this->field_230;
			this->field_230 += 0x1E000;
			this->field_3A0 |= 2;

			if (this->mPos.vy > this->field_380.vy)
			{
				this->mPos = this->field_380;
				new CAIProc_StateSwitchSendMessage(this, 17);

				if (!this->field_338)
				{
					this->field_338 = new CSimbyBase(&this->mPos, &this->mAngles, this);
					this->field_338->field_324 = 1;
					this->field_338->field_328 = 300;
				}

				this->RunAnim(38, 0, -1);
				this->field_3D4 = 0x1000u / static_cast<u16>(
						G_PSXREGION[this->mRegion].pAnimFile[2 * this->mAnim + 2]);
				this->dumbAssPad++;
			}
			break;

		case 2:
			if (this->field_338)
			{
				this->field_338->field_328 = this->mFrame * this->field_3D4;
				print_if_false(this->field_338->field_328 != 0, "Fire matt");
			}

			if (this->mAnimFinished)
			{
#ifdef SPIDEY_STANDALONE
				// the original writes through the pointer without a check
				if (this->field_338)
#endif
				this->field_338->field_328 = 0;
				this->field_338 = 0;
				this->SetHeight(1, 100, 150);
				this->dumbAssPad++;
			}
			else
			{
				this->field_3A0 |= 2;
			}
			break;

		case 3:
			this->field_350.vy = this->mPos.vy;
			this->SetHeight(0, 100, 600);

			if (!this->field_3D8)
			{
				CVector pos;
				pos.vx = this->mPos.vx;
				pos.vy = this->mPos.vy + (this->field_21E << 12);
				pos.vz = this->mPos.vz;

				this->field_3D8 = new CSimbySlimeBase(&pos, &this->mAngles, 0);
				this->field_3D8->mProtected = 1;
				this->field_3D8->ScaleUp();
			}

			// done when the body stops moving (or only rides what it stands on)
			if (this->field_2A4
					? my_abs(this->field_350.vy - this->mPos.vy)
						<= ((my_abs(this->field_2A4->mVel.vy) + 10) << 12)
					: my_abs(this->field_350.vy - this->mPos.vy) < 4096)
			{
				this->dumbAssPad = 0;
				this->field_31C.bothFlags = 4;
			}
			break;

		case 5:
		{
			i32 groundY = Utils_GetGroundHeight(&this->mPos, 0, 2000, &this->field_2A4);
			if (groundY == -1)
			{
				this->field_31C.bothFlags = 19;
				this->dumbAssPad = 0;
				break;
			}

			i32 landY = groundY - (this->field_21E << 12);
			if (this->mAnim != 36 && my_abs(landY - this->mPos.vy) > 0x14000)
			{
				this->CycleAnim(36, 1);
				this->field_218 |= 0x4000;
			}

			this->mPos.vy += this->field_230;
			this->field_3A0 |= 2;
			this->field_230 += 0x1E000;

			if (this->mPos.vy > landY)
			{
				this->mPos.vy = landY;
				if (this->field_218 & 0x4000)
					this->RunAnim(38, 0, -1);
				this->dumbAssPad++;
			}
			break;
		}

		case 6:
			this->SetHeight(0, 5, 150);

			if (!(this->field_218 & 0x4000) || this->mAnimFinished)
			{
				if (!this->field_3D8)
				{
					this->field_3D8 = new CSimbySlimeBase(&this->mPos, &this->mAngles, 0);
					this->field_3D8->mProtected = 1;
					this->field_3D8->ScaleUp();
				}

				this->field_31C.bothFlags = 4;
				this->dumbAssPad = 0;
			}
			break;

		case 15:
			if (this->mFrame >= 10)
				this->field_3A0 |= 2;
			if (this->mAnimFinished)
				this->dumbAssPad = 0;
			break;

		default:
			print_if_false(0, "Unknown substate.\n");
			break;
	}
}

// @NotOk
// 0x4AC980. Wanders on floor, walls and ceiling and picks the next move.
// Behaviour follows the original, 328 mnemonic diffs left.
void CSimby::MoveFreely(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->Neutralize();

			if (this->field_324 > 600
					|| (!G_MECHLIST_PLAYER->field_57C
						&& G_MECHLIST_PLAYER->field_AD4
						&& this->DistanceToPlayer(2) < 1500
						&& Utils_LineOfSight(&this->mPos, &G_MECHLIST_PLAYER->mPos, 0, 0)
						&& this->RegisterTargetPos(&this->mPos)))
			{
				this->field_31C.bothFlags = 18;
				this->dumbAssPad = 0;
				break;
			}

			if ((this->field_218 & 0x200000)
					&& !Utils_LineOfSight(&this->mPos, &G_MECHLIST_PLAYER->mPos, 0, 0))
			{
				this->dumbAssPad = 666;
				this->field_1F8 = 100;
				this->CycleAnim(this->field_298.Bytes[0], 1);
				break;
			}

			if (G_MECHLIST_PLAYER->mHealth <= 0)
				this->field_348 = 0;

			i32 alert = this->field_348;
			if (alert)
			{
				this->field_2A8 |= 0x20;
				this->field_310 = 100;
			}
			else
			{
				this->field_2A8 &= ~0x20;
				this->field_310 = 0;
			}

			if (this->field_298.Bytes[1])
			{
				this->RunAnim(6, 0, -1);
				this->field_294.Int = gSimbyStandAnims[0];
				this->field_298.Int = gSimbyStandAnims[1];
				this->dumbAssPad = 10;
				break;
			}

			if (!(this->field_218 & 8)
					&& my_abs(this->mPos.vy - G_MECHLIST_PLAYER->mPos.vy) < 409600
					&& !G_MECHLIST_PLAYER->field_57C)
			{
				if (alert && this->DistanceToPlayer(0) < 350)
				{
					this->field_31C.bothFlags = 17;
					this->dumbAssPad = 0;
					break;
				}

				if (this->field_348 && this->DistanceToPlayer(0) < 1500)
				{
					this->field_31C.bothFlags = 9;
					this->dumbAssPad = 0;
					break;
				}
			}

			this->field_218 &= ~8;

			CSVector aim;
			if (!G_MECHLIST_PLAYER->field_57C && this->field_348 && !(this->field_218 & 2))
			{
				aim.vx = 0;
				aim.vy = 0;
				aim.vz = 0;
				Utils_CalcAim(&aim, &this->mPos, &G_MECHLIST_PLAYER->mPos);
				this->field_398 = aim.vy;
			}

			this->field_218 &= ~3;
			this->CycleAnim(this->field_298.Bytes[0], 1);

			aim.vx = 0;
			aim.vy = static_cast<i16>(this->field_398);
			aim.vz = 0;
			Utils_GetVecFromMagDir(&this->field_368, 1, &aim);

			if (Rnd(4))
				this->dumbAssPad = 5;
			else
				this->dumbAssPad++;
			break;
		}

		case 1:
			if (this->GetToTarget(0))
			{
				this->field_31C.bothFlags = 6;
				this->dumbAssPad = 0;
			}
			else
			{
				this->dumbAssPad++;
			}
			break;

		case 2:
		case 5:
			if (this->GetToTarget(1))
			{
				this->field_31C.bothFlags = 5;
				this->dumbAssPad = 0;
			}
			else
			{
				this->dumbAssPad++;
			}
			break;

		case 3:
			if (this->GetToTarget(2))
			{
				this->field_31C.bothFlags = 7;
				this->dumbAssPad = 0;
			}
			else
			{
				this->field_230 = (this->field_218 & 0x400000) ? 30 : 15;
				this->CycleAnim(this->field_298.Bytes[0], 1);
				this->dumbAssPad++;
			}
			break;

		case 4:
			if (!this->field_230)
			{
				if (!(this->field_218 & 1))
				{
					if (this->field_348)
						this->field_218 |= 2;
					this->field_398 = (this->field_398 + 455) & 0xFFF;
				}
				this->dumbAssPad = 0;
			}
			this->RunTimer(&this->field_230);
			break;

		case 6:
			if (this->GetToTarget(0))
			{
				this->field_31C.bothFlags = 6;
				this->dumbAssPad = 0;
			}
			else
			{
				this->dumbAssPad = 3;
			}
			break;

		case 10:
			if (this->mAnimFinished)
				this->dumbAssPad = 0;
			break;

		case 666:
			this->RunTimer(&this->field_1F8);
			if (!this->field_1F8)
				this->dumbAssPad = 0;
			break;

		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @Ok
// @Matching
// 0x4AE060. Looks for the player every few frames (less often when far).
i32 CSimby::DetermineFightState(void)
{
	i32 dist = this->DistanceToPlayer(2);
	if (dist < 500)
		this->field_3C8 = 5;
	else if (dist < 1500)
		this->field_3C8 = 10;
	else
		this->field_3C8 = 20;

	this->field_3C4 += this->field_80;
	if (this->field_3C4 < this->field_3C8)
		return 0;
	this->field_3C4 = 0;

	if (!Utils_LineOfSight(&this->mPos, &G_MECHLIST_PLAYER->mPos, 0, 0))
		return 0;

	if (!this->CheckSightCone(this->field_3C0, this->field_3BC, this->field_3B8,
				this->field_30C, G_MECHLIST_PLAYER)
			&& !this->BumpedIntoSpidey(110))
		return 0;

	this->SetAlertModeTimer(2400);

	if (this->field_31C.bothFlags == 2)
	{
		SFX_PlayPos(0x8154, &this->mPos, 0);
		this->field_31C.bothFlags = 9;
		this->dumbAssPad = 0;
	}

	return 1;
}

// @NotOk
// 0x4AE180. Rises out of the symbiote.
// Behaviour follows the original, 98 mnemonic diffs left.
void CSimby::Emerge(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_3A0 |= 0x10;
			new CSimbyEmerge(this);
			this->dumbAssPad++;
			this->CycleAnim(0, 1);
			SFX_PlayPos(0x8167, &this->mPos, 0);
			break;

		case 1:
			if (!(this->field_218 & 0x800))
			{
				this->field_218 &= ~0x100000;

				if (this->DistanceToPlayer(0) <= this->field_3B8)
				{
					this->field_294.Int = gSimbyStandAnims[0];
					this->field_298.Int = gSimbyStandAnims[1];
					this->RunAnim(this->field_298.Bytes[0], 0, -1);
				}
				else
				{
					this->RunAnim(4, 0, -1);
				}
				this->dumbAssPad++;
			}
			break;

		case 2:
			this->mCBodyFlags |= 0x10;
			this->field_3A0 |= 8;

			if (this->mAnimFinished || this->mAnim == this->field_298.Bytes[0])
			{
				if (!this->field_3D8)
				{
					CVector pos;
					pos.vx = this->mPos.vx;
					pos.vy = this->mPos.vy + (this->field_21E << 12);
					pos.vz = this->mPos.vz;

					this->field_3D8 = new CSimbySlimeBase(&pos, &this->mAngles, 256);
					this->field_3D8->mProtected = 1;
				}

				if (this->field_1F0 || this->GetNextWaypoint())
				{
					this->field_31C.bothFlags = 2;
					this->dumbAssPad = 0;
				}
				else
				{
					this->field_31C.bothFlags = 4;
					this->dumbAssPad = 0;
				}
			}
			break;

		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @NotOk
// 0x4A87B0. Stuck in a web.
// Behaviour follows the original, 2 mnemonic diffs left.
void CSimby::Trapped(void)
{
	if (this->dumbAssPad > 0 && this->FireTrappedToDeath())
		return;

	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->SetAlertModeTimer(2400);
			new CAIProc_StateSwitchSendMessage(this, 14);
			this->dumbAssPad++;

			if (this->field_298.Bytes[1] == 1)
			{
				this->RunAnim(6, 0, -1);
				this->field_294.Int = gSimbyStandAnims[0];
				this->field_298.Int = gSimbyStandAnims[1];
				this->dumbAssPad = 6;
				break;
			}
			// fall through
		case 1:
			this->RunAnim(23, 0, -1);
			this->dumbAssPad++;
			break;

		case 2:
			if (this->mAnimFinished)
			{
				this->RunAnim(24, 0, -1);
				this->dumbAssPad++;
			}
			break;

		case 3:
			if (this->mAnimFinished)
			{
				this->RunAnim(25, 0, -1);
				this->dumbAssPad++;
			}
			break;

		case 4:
			if (this->mFrame >= 28)
			{
				this->dumbAssPad = 5;
				this->field_31C.bothFlags = 13;

				if (!(*gSimbyXASaidFlags & 1)
						&& G_MECHLIST_PLAYER->CanITalkRightNow()
						&& this->PlayAndAttachXAPlease(47, 4, G_MECHLIST_PLAYER, 100))
				{
					*gSimbyXASaidFlags = *gSimbyXASaidFlags | 1;
				}
			}
			// fall through
		case 5:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 4;
				this->dumbAssPad = 0;
			}
			break;

		case 6:
			if (this->mAnimFinished)
				this->dumbAssPad = 1;
			break;

		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @NotOk
// 0x4A7BD0. Knocked into the air (field_218 0x40) or staggered.
// Behaviour follows the original, 107 mnemonic diffs left.
void CSimby::GetLaunched(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			SFX_PlayPos((356 - (Rnd(2) != 0)) | 0x8000, &this->mPos, 0);
			this->dumbAssPad++;

			if (this->field_3D8)
			{
				this->field_3D8->ScaleDownAndDie();
				this->field_3D8 = 0;
			}

			if (this->field_218 & 0x40)
			{
				if (!this->field_298.Bytes[1])
				{
					this->field_294.Int = gSimbyStandAnims[0];
					this->field_298.Int = gSimbyStandAnims[1];
				}

				CVector target = this->mPos;
				target += this->mVel * 40;
				new CAIProc_LookAt(this, 0, &target, 2, 80, 200);
			}
			else
			{
				new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 2, 80, 0);

				if (this->field_298.Bytes[1])
				{
					this->RunAppropriateHitAnim();
				}
				else
				{
					this->RunAnim(6, 0, -1);
					this->field_294.Int = gSimbyStandAnims[0];
					this->field_298.Int = gSimbyStandAnims[1];
				}
			}

			this->field_230 = 10;
			// fall through
		case 1:
			if (this->field_218 & 0x40)
			{
				this->field_3A0 |= 2;
				if (this->mAnimFinished)
					this->CycleAnim(30, 1);
			}

			this->DoPhysics(1);
			this->RunTimer(&this->field_230);
			if (this->field_1F8)
				break;

			this->mVel.vz = 0;
			this->mVel.vy = 0;
			this->mVel.vx = 0;
			this->dumbAssPad++;
			// fall through
		case 2:
			this->RunTimer(&this->field_230);
			if (!this->field_230)
			{
				this->field_31C.bothFlags = 8;
				this->dumbAssPad = 0;
			}
			break;

		default:
			print_if_false(0, "Unknown substate");
			break;
	}
}

// @Ok
// @Matching
// 0x4A7E80, vtable slot 10. The player grabs the Simby.
u8 CSimby::Grab(CVector* pPos)
{
	SMoveToInfo info;

	if (this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 2)
		return 0;

	this->Neutralize();

	// the original passes the player's height as the second argument
	new CAIProc_LookAt(this, G_MECHLIST_PLAYER->mPos.vy, 0, 55, 200);

	info.field_C = 100;
	info.field_0 = *pPos;
	info.field_10 = 0;
	info.field_14 = 5;
	new CAIProc_MoveTo(this, &info, 1);

	this->dumbAssPad = 0;
	this->field_2A8 |= 0x40;
	this->field_31C.bothFlags = 14;
	return 1;
}

// @NotOk
// 0x4A7FA0. Held, punched and thrown (or the Simby throws the player).
// Behaviour follows the original, 326 mnemonic diffs left.
void CSimby::GettingGrabbed(void)
{
	if (G_MECHLIST_PLAYER->mAnim == 124 && this->mAnim != 29)
		this->RunAnim(29, 0, -1);

	switch (this->dumbAssPad)
	{
		case 0:
			this->RunAnim(26, 0, -1);
			this->field_230 = 180;
			this->dumbAssPad++;
			SFX_PlayPos(0x816C, &this->mPos, 0);
			break;

		case 1:
			this->RunTimer(&this->field_230);

			if (this->mAnimFinished)
			{
				if (G_MECHLIST_PLAYER->field_E1C == 0x8000000)
				{
					if (this->mAnim == 47 || this->mAnim == 46)
						this->RunAnim(47, 0, -1);
					else
						this->RunAnim(46, 0, -1);
					this->field_218 |= 4;
				}
				else
				{
					this->RunAnim(27, 0, -1);
					this->field_218 &= ~4;
				}
			}

			if (this->field_288 & 1)
			{
				this->field_288 &= ~1;
				this->mAngVel.vy = 0;
				this->mAngAcc.vy = 0;
				this->field_1F0--;
				this->mAngles.vy = G_MECHLIST_PLAYER->mAngles.vy;
				this->dumbAssPad++;
				this->Neutralize();
			}
			else
			{
				this->YawTowards(G_MECHLIST_PLAYER->mAngles.vy, 100);
			}
			break;

		case 2:
			this->RunTimer(&this->field_230);

			if (this->field_230)
			{
				if (!G_MECHLIST_PLAYER->GrabUpdate(&this->mPos, &this->mAngles.vy))
					this->field_2A8 &= ~0x40;

				if (this->mAnimFinished)
				{
					if (G_MECHLIST_PLAYER->field_E1C == 0x8000000)
					{
						if (this->mAnim == 47 || this->mAnim == 46)
							this->RunAnim(47, 0, -1);
						else
							this->RunAnim(46, 0, -1);
						this->field_218 |= 4;
					}
					else
					{
						this->RunAnim(27, 0, -1);
						this->field_218 &= ~4;
					}
				}
			}
			else if (G_MECHLIST_PLAYER->field_E1C == 0x8000000)
			{
				this->RunAnim(48, 0, -1);
				this->dumbAssPad = 10;
			}
			else
			{
				this->RunAnim(49, 0, -1);
				new CAIProc_MonitorAttack(this, 20, 2, 8, 16);
				this->dumbAssPad++;
			}
			break;

		case 3:
			if (this->field_288 & 0x10)
			{
				this->field_288 &= ~0x10;
				this->SimbyKnockSpideyDown(10);
				this->dumbAssPad++;
			}
			// fall through
		case 4:
			if (this->mAnim == 49)
			{
				if (this->mFrame > 48)
				{
					if (!this->field_3D8)
					{
						CVector pos;
						pos.vx = this->mPos.vx;
						pos.vy = this->mPos.vy + (this->field_21E << 12);
						pos.vz = this->mPos.vz;

						this->field_3D8 = new CSimbySlimeBase(&pos, &this->mAngles, 0);
						this->field_3D8->mProtected = 1;
						this->field_3D8->ScaleUp();
					}
				}
				else if (this->mFrame >= 12)
				{
					this->field_3A0 |= 2;
					if (this->field_3D8)
					{
						this->field_3D8->ScaleDownAndDie();
						this->field_3D8 = 0;
					}
				}
			}

			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 4;
				this->dumbAssPad = 0;
			}
			break;

		case 10:
			this->field_45C = G_MECHLIST_PLAYER->field_554;
			G_MECHLIST_PLAYER->field_554 = SpideyAI_WaitForSimbyGrab;
			this->dumbAssPad++;
			break;

		case 11:
			if (this->mFrame < 5)
				break;
			G_MECHLIST_PLAYER->field_554 = SpideyAI_ThrownBySimby;
			// fall through
		case 12:
		{
			// hold the player between the hands
			CVector hand1;
			CVector hand2;
			hand1.vx = hand1.vy = hand1.vz = 0;
			hand2.vx = hand2.vy = hand2.vz = 0;

			SHook hook;
			hook.Part.vx = 0;
			hook.Part.vy = 0;
			hook.Part.vz = 0;
			hook.Offset = 14;
			M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&hand1), this, &hook);
			hook.Offset = 11;
			M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&hand2), this, &hook);

			this->field_3DC = (hand2 + hand1) >> 1;

			if (!Utils_LineOfSight(&G_MECHLIST_PLAYER->mPos, &this->field_3DC, 0, 0))
			{
				this->dumbAssPad++;
				break;
			}

			this->field_38C = this->field_3DC;
			G_MECHLIST_PLAYER->mPos =
				(this->field_38C >> 1) + (G_MECHLIST_PLAYER->mPos >> 1);

			if (this->mFrame < 35)
				break;
		}
			// fall through
		case 13:
		{
			G_MECHLIST_PLAYER->field_554 = this->field_45C;
			this->field_45C = 0;

			SHitInfo hit;
			hit.field_C.vx = 0;
			hit.field_C.vy = 0;
			hit.field_C.vz = 0;
			hit.field_0 = 4;
			hit.field_8 = 10;
			G_MECHLIST_PLAYER->Hit(&hit);

			G_MECHLIST_PLAYER->field_E1C = 0x800000;
			G_MECHLIST_PLAYER->PlaySingleAnim(0xB0, 0, -1);

			Utils_GetVecFromMagDir(&G_MECHLIST_PLAYER->mVel, 256, &this->mAngles);
			G_MECHLIST_PLAYER->mVel.vy = -65536;

			CVector next = G_MECHLIST_PLAYER->mPos + G_MECHLIST_PLAYER->mVel;
			if (!Utils_LineOfSight(&G_MECHLIST_PLAYER->mPos, &next, 0, 0))
				G_MECHLIST_PLAYER->mVel >>= 2;

			this->field_31C.bothFlags = 4;
			this->dumbAssPad = 0;
			break;
		}

		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @NotOk
// 0x4ADC30. Burns to death.
// Behaviour follows the original, 62 mnemonic diffs left.
void CSimby::DieFireyDeath(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->RunAnim(44, 0, -1);

			if (this->field_3D8)
			{
				this->field_3D8->ScaleDownAndDie();
				this->field_3D8 = 0;
			}

			new CSimbyFireDeath(this);
			SFX_PlayPos(0x8157, &this->mPos, 0);
			this->dumbAssPad++;
			break;

		case 1:
			if (this->mAnimFinished)
				this->CycleAnim(45, 1);

			if (!(this->field_218 & 0x1000))
			{
				G_MECHLIST_PLAYER->NotifyKill(this->mType);
				this->Die(0);
				this->dumbAssPad++;
			}
			break;

		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @NotOk
// 0x4ADD50
// Behaviour follows the original, 37 mnemonic diffs left.
void CSimby::DieWhileFalling(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->field_230 = 0;
			// field_350.vy holds the ground height here
			this->field_350.vy = Utils_GetGroundHeight(&this->mPos, 0, 6000, 0);
			this->CycleAnim(36, 1);
			this->field_230 = 0x1E000;
			this->field_1F8 = 0;
			this->dumbAssPad++;
			break;

		case 1:
			if (this->field_1F8++ <= 75)
			{
				this->mPos.vy += this->field_230;

				if (this->field_350.vy != -1 && this->mPos.vy > this->field_350.vy)
				{
					this->mHealth = 0;
					this->dumbAssPad = 0;
					this->mPos.vy = this->field_350.vy - (this->field_21E << 12);
					this->field_31C.bothFlags = 22;
				}
				else
				{
					this->field_230 += 0x1E000;
					if (this->field_230 > 1228800)
						this->field_230 = 300;
				}
			}
			else
			{
				this->field_2A8 |= 0x1000;
				this->mRMinor = 0;
				G_MECHLIST_PLAYER->NotifyKill(this->mType);
				this->Die(0);
				this->dumbAssPad++;
			}
			break;

		case 2:
			print_if_false(0, "Should never get here.  Demote Matt immediately.");
			break;

		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @NotOk
// 0x4ADEA0. Falls apart into goo.
// Behaviour follows the original, 55 mnemonic diffs left.
void CSimby::DieSimby(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->SetHeight(1, 100, 600);
			this->field_310 = 0;
			this->Neutralize();
			this->mCBodyFlags &= ~0x10;

			if (this->field_3D8)
			{
				this->field_3D8->ScaleDownAndDie();
				this->field_3D8 = 0;
			}

			this->field_2A8 |= 0x1000;
			Simby_SplattyDeath(this);
			SFX_PlayPos((347 - (Rnd(2) != 0)) | 0x8000, &this->mPos, 0);
			new CSimbyBase(&this->mPos, &this->mAngles, this);
			G_MECHLIST_PLAYER->NotifyKill(this->mType);
			this->Die(0);
			this->dumbAssPad++;
			break;

		case 1:
			break;

		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @NotOk
// Pushes the Simby away along dir, over the given number of frames.
// Behaviour follows the original, 2 mnemonic diffs left.
void CSimby::SlideFromHit(i32 speed, i32 frames, CVector* pDir)
{
	CVector dir = *pDir;
	CVector off;
	CVector target;
	CVector hitPos;
	dir.vy = 0;

	off = dir * speed;
	target = this->mPos + off;
	if (!this->RegisterTargetPos(&target))
	{
		off >>= 1;
		target = this->mPos + off;
		if (!this->RegisterTargetPos(&target))
			return;

		frames >>= 1;
		speed >>= 1;
	}

	i32 result = this->PathCheck(&this->mPos, &target, &hitPos, 55);
	if (result == 2)
	{
		CVector rest;
		rest = hitPos - this->mPos;
		if (!(dir.vx | dir.vz))
			return;

#ifdef SPIDEY_STANDALONE
		// original defect: speed 0 gives off == 0 and the division faults
		if (!speed)
			return;
#endif
		i32 time = my_abs(dir.vx) > my_abs(dir.vz)
			? rest.vx * frames / off.vx
			: rest.vz * frames / off.vz;
		this->field_1F8 = time;
		if (time <= 1)
			return;

		this->mVel = rest / (time + 1);
		if (((my_abs(rest.vx) + my_abs(rest.vz)) & ~0x1FFF) > 0x154000)
			this->field_218 |= 0x40;
	}
	else if (result == 0 || result == 1)
	{
#ifdef SPIDEY_STANDALONE
		// original defect: frames can be 0 here
		if (!frames)
			return;
#endif
		i32 step = speed / frames;
		this->field_1F8 = frames;
		this->mVel = dir * step;
		if (speed > 170)
			this->field_218 |= 0x40;
	}
	else
	{
		return;
	}

	this->field_31C.bothFlags = 11;
	this->dumbAssPad = 0;
}

// the lines of XA group 59 the Simbys say when fire web hits them
static const i32 gSimbyFirewebXAIds[6] = { 5, 6, 7, 8, 10, 14 };

// @Ok
// Inlined in CSimby::Hit on PC.
void INLINE CSimby::DoFirewebXA(void)
{
	i32 line = Rnd(6);
	u32 tries = 0;

	// the original condition is odd: it only plays a line when the flags are
	// exactly 0x3FF
	while (*gSimbyXASaidFlags != 0x3FF && (1 << line))
	{
		if (static_cast<u32>(++line) >= 6)
			line = 0;

		if (++tries >= 6)
			return;
	}

	if (Redbook_XAPlayPos(59, gSimbyFirewebXAIds[line], &G_MECHLIST_PLAYER->mPos, 100))
	{
		G_MECHLIST_PLAYER->AttachXA(59, gSimbyFirewebXAIds[line]);
		*gSimbyXASaidFlags |= (1 << line) + 0x3FF;
	}
}

// @Ok
// Inlined in CSimby::Hit on PC.
void INLINE CSimby::DoImpactWebXA(void)
{
	if ((*gSimbyXASaidFlags & 6) == 6)
		return;

	switch (Rnd(2))
	{
		case 0:
			if (!(*gSimbyXASaidFlags & 2)
					&& G_MECHLIST_PLAYER->CanITalkRightNow()
					&& Redbook_XAPlayPos(47, 5, &G_MECHLIST_PLAYER->mPos, 100))
			{
				G_MECHLIST_PLAYER->AttachXA(47, 5);
				*gSimbyXASaidFlags |= 2;
			}
			break;

		case 1:
			if (!(*gSimbyXASaidFlags & 4)
					&& G_MECHLIST_PLAYER->CanITalkRightNow()
					&& Redbook_XAPlayPos(47, 6, &G_MECHLIST_PLAYER->mPos, 100))
			{
				G_MECHLIST_PLAYER->AttachXA(47, 6);
				*gSimbyXASaidFlags |= 4;
			}
			break;

		default:
			print_if_false(0, "Unknown impact web xa");
			break;
	}
}

// @Ok
// Inlined in CSimby::Hit on PC. Picks which side the hit came from.
void INLINE CSimby::SetHitDirectionFlag(CVector* pDir)
{
	CSVector aim;
	CVector from = this->mPos + (*pDir << 12);
	Utils_CalcAim(&aim, &this->mPos, &from);

	i32 diff = aim.vy - this->mAngles.vy;
	if (diff < -2048)
		diff += 4096;
	else if (diff > 2048)
		diff -= 4096;

	if (diff < -455)
		this->field_218 |= 0x10;
	else if (diff > 455)
		this->field_218 |= 0x20;
}

// @NotOk
// Behaviour follows the original, 258 mnemonic diffs left.
i32 CSimby::Hit(SHitInfo* pInfo)
{
	if ((this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 8) && !(this->field_3A0 & 8))
		return 0;

	if (this->mHealth <= 0)
		return 0;

	this->field_318 = (pInfo->field_0 & 2) ? pInfo->field_4 : 0;
	this->SetAlertModeTimer(2400);

	if (this->field_318 == 7)
	{
		this->DoFirewebXA();
		this->field_31C.bothFlags = 23;
		this->dumbAssPad = 0;
		return 1;
	}

	if (this->field_318 == 23)
	{
		pInfo->field_8 = static_cast<u16>((2000 * pInfo->field_8) >> 12);
	}
	else if (this->field_318 == 6)
	{
		this->DoImpactWebXA();
		pInfo->field_8 = static_cast<u16>((1200 * pInfo->field_8) >> 12);
	}

	this->mHealth -= (pInfo->field_0 & 4) ? pInfo->field_8 : 0;
	if (this->mHealth <= 0)
	{
		if (this->field_318 == 22)
		{
			this->field_31C.bothFlags = 23;
			this->dumbAssPad = 0;
		}
		else
		{
			this->field_31C.bothFlags = 22;
			this->dumbAssPad = 0;
		}
		return 0;
	}

	SFX_PlayPos((353 - (Rnd(2) != 0)) | 0x8000, &this->mPos, 0);

	if (this->field_318 == 3 && this->mHealth > 0)
	{
		for (i32 i = 0; i < gSimbyLinks[1]; i++)
		{
			this->mpJoints[i].Displacement.vz = 0;
			this->mpJoints[i].Displacement.vy = 0;
			this->mpJoints[i].Displacement.vx = 0;
		}

		new CMessage(this, this, 20, 0);
		return 0;
	}

	this->field_218 &= ~0x70;
	if (pInfo->field_0 & 8)
		this->SetHitDirectionFlag(&pInfo->field_C);

	this->field_31C.bothFlags = 10;
	this->dumbAssPad = 0;
	this->Neutralize();

	if (!(pInfo->field_0 & 0x18))
	{
		if (this->field_318 == 2 || this->field_318 == 6 || this->field_318 == 23)
		{
			CVector diff;
			CVector normal;
			diff.vx = this->mPos.vx - G_MECHLIST_PLAYER->mPos.vx;
			diff.vz = this->mPos.vz - G_MECHLIST_PLAYER->mPos.vz;
			diff >>= 12;
			VectorNormal(reinterpret_cast<VECTOR*>(&diff), reinterpret_cast<VECTOR*>(&normal));
			normal *= 10;
			this->SlideFromHit(10, 15, &normal);
		}
	}
	else
	{
		if (this->field_318 == 2 && G_MECHLIST_PLAYER->mAnim == 124)
			pInfo->field_18 = static_cast<i16>((8000 * pInfo->field_18) >> 12);

		this->SlideFromHit(pInfo->field_18, pInfo->field_1A, &pInfo->field_C);
	}

	return 1;
}

// @NotOk
// Behaviour follows the original, 131 mnemonic diffs left.
void CSimby::FollowWaypoints(void)
{
	SMoveToInfo info;
	this->RunAppropriateAnim();

	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->field_310 = 0;
			this->field_2A8 |= 0x10000000;

			if (this->field_2F0 & 0x20)
			{
				Trig_GetPosition(&this->field_35C, this->field_1F4);
				print_if_false(this->TryJumpToTargetPos() != 0, "Unable to set up stretch to script point!");
				this->field_31C.bothFlags = 24;
				this->dumbAssPad = 0;
				this->field_2F0 &= ~0x20;
			}
			else
			{
				Trig_GetPosition(&info.field_0, this->field_1F4);
				info.field_C = 200;
				info.field_10 = 40;
				info.field_14 = 500;
				new CAIProc_MoveTo(this, &info, 1);
				this->dumbAssPad++;
				SFX_PlayPos((358 - (Rnd(2) != 0)) | 0x8000, &this->mPos, 0);
			}
			break;

		case 1:
			if (!(this->field_288 & 1))
				return;
			this->field_288 &= ~1;

			if (this->field_1F0)
			{
				this->field_1F0--;
			}
			else if (!this->GetNextWaypoint())
			{
				this->field_398 = this->mAngles.vy;
				this->field_31C.bothFlags = 4;
				this->dumbAssPad = 0;
				return;
			}

			if (this->field_2F0 & 2)
			{
				this->field_1F8 = 60;
				this->CycleAnim(this->field_298.Bytes[0], 1);
				this->dumbAssPad++;
			}
			else
			{
				this->dumbAssPad = 0;
			}
			break;

		case 2:
			this->RunTimer(&this->field_1F8);
			if (!this->field_1F8)
				this->dumbAssPad = 0;
			break;

		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @NotOk
// Picks one of the five melee moves and drives the arm stretch of it.
// Behaviour follows the original, 124 mnemonic diffs left.
void CSimby::AttackPlayer(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->SetAlertModeTimer(2400);
			this->field_310 = 100;

			if (!(this->field_218 & 0x2700))
			{
				for (i32 i = 0; i < gSimbyLinks[1]; i++)
				{
					this->mpJoints[i].Displacement.vz = 0;
					this->mpJoints[i].Displacement.vy = 0;
					this->mpJoints[i].Displacement.vx = 0;
				}

				if (this->field_298.Bytes[1])
				{
					this->RunAnim(6, 0, -1);
					this->field_294.Int = gSimbyStandAnims[0];
					this->dumbAssPad = 10;
					this->field_298.Int = gSimbyStandAnims[1];
				}
				else
				{
					this->CycleAnim(this->field_298.Bytes[0], 1);
					new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 2, 80, 0);
					this->dumbAssPad++;
				}
			}
			break;

		case 1:
			if (this->field_288 & 2)
			{
				this->field_288 &= ~2;

				if (!Utils_LineOfSight(&this->mPos, &G_MECHLIST_PLAYER->mPos, 0, 0))
				{
					this->field_31C.bothFlags = 4;
					this->dumbAssPad = 0;
					return;
				}

				if (this->DistanceToPlayer(0) <= 200)
					this->field_1F8 = Rnd(2);
				else if (this->DistanceToPlayer(0) >= 350)
					this->field_1F8 = Rnd(4);
				else
					this->field_1F8 = Rnd(5);

				if (this->field_1F8 < 4)
					SFX_PlayPos(0x816D, &this->mPos, 0);

				switch (this->field_1F8)
				{
					case 0:
						this->field_3B0 = 455;
						this->field_1F8 = 10;
						this->RunAnim(15, 0, -1);
						new CAIProc_MonitorAttack(this, 10, 0x6100, 9, 0);
						this->dumbAssPad = 2;
						break;

					case 1:
						this->field_3B0 = 455;
						this->field_1F8 = 10;
						this->RunAnim(14, 0, -1);
						new CAIProc_MonitorAttack(this, 10, 0xD00, 9, 0);
						this->dumbAssPad = 3;
						break;

					case 2:
						this->field_3B0 = 204;
						this->field_1F8 = 10;
						this->RunAnim(41, 0, -1);
						new CAIProc_MonitorAttack(this, 10, 0x6100, 20, 0);
						this->dumbAssPad = 2;
						break;

					case 3:
						this->field_3B0 = 204;
						this->field_1F8 = 10;
						this->RunAnim(42, 0, -1);
						new CAIProc_MonitorAttack(this, 10, 0xD00, 20, 0);
						this->dumbAssPad = 3;
						break;

					case 4:
						this->field_3B0 = 204;
						this->RunAnim(16, 0, -1);
						SFX_PlayPos((342 - (Rnd(2) != 0)) | 0x8000, &this->mPos, 0);
						new CAIProc_MonitorAttack(this, 10, 0x180, 20, 0);
						this->dumbAssPad = 5;
						break;
				}

				this->field_230 = 0;
			}
			break;

		case 2:
			if (this->mFrame >= this->field_1F8)
			{
				this->field_218 |= 0x100;
				this->field_230 += this->field_80;

				if (!this->DoStretch(11, 12)
						&& this->field_230 >= (this->mAnim != 41 ? 9 : 20))
					this->dumbAssPad = 4;
			}
			break;

		case 3:
			if (this->mFrame >= this->field_1F8)
			{
				this->field_218 |= 0x200;
				this->field_230 += this->field_80;

				if (!this->DoStretch(8, 9)
						&& this->field_230 >= (this->mAnim != 42 ? 9 : 20))
					this->dumbAssPad = 4;
			}
			break;

		case 4:
			if (this->mAnimFinished)
			{
				if (this->field_3F0 || G_MECHLIST_PLAYER->mHealth <= 0)
				{
					this->field_31C.bothFlags = 4;
					this->dumbAssPad = 0;
				}
				else
				{
					this->field_31C.bothFlags = 9;
					this->dumbAssPad = 0;
				}
			}
			break;

		case 5:
			if (this->mFrame >= 10)
			{
				this->field_218 |= 0x400;
				this->field_230 += this->field_80;

				if (!this->DoStretch(6, 5) && this->field_230 >= 20)
					this->dumbAssPad = 4;
			}
			break;

		case 10:
			if (this->mAnimFinished)
				this->dumbAssPad = 0;
			break;

		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @Ok
// Inlined in CSimby::AI on PC. Tints the mound and its three other quads.
void INLINE CSimbySlimeBase::SetTint(u8 r, u8 g, u8 b)
{
	CQuadBit::SetTint(r, g, b);
	this->field_B8->SetTint(r, g, b);
	this->field_BC->SetTint(r, g, b);
	this->field_C0->SetTint(r, g, b);
}

// @NotOk
// Behaviour follows the original, 770 mnemonic diffs left.
void CSimby::AI(void)
{
	G_BADDY_COLLISION_CHECK = 1;

	if (this->field_344 == 0x1104 && this->DistanceToPlayer(2) > 350)
		this->field_324 += this->field_80;

	if (this->field_328)
		this->FlashUpdate();

	if ((this->mFlags & 0x8000)
			&& (my_abs(this->mPos.vy - G_MECHLIST_PLAYER->mPos.vy) > 0x578000 || this->mPlayerDist > 2500))
	{
		if (this->field_3D8)
		{
			delete this->field_3D8;
			this->field_3D8 = 0;
		}
		this->field_3F4 = 30;
	}
	else if (this->field_3F4)
	{
		if (!this->RunTimer(&this->field_3F4) && !this->field_3D8)
		{
			CVector pos = this->mPos;
			pos.vy += this->field_21E << 12;
			this->field_3D8 = new CSimbySlimeBase(&pos, &this->mAngles, 256);
			this->field_3D8->mProtected = 1;
		}
	}

	if (this->field_218 & 0x80)
		this->mAngles.vx -= 2048;

	this->RunTimer(&this->field_348);

	if ((this->field_218 & 0x8000) && !(this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0x4000))
	{
		this->field_31C.bothFlags = 23;
		this->dumbAssPad = 0;
		this->field_218 &= ~0x8000;
	}

	if (this->mHealth <= 0 && !(this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0x100))
	{
		this->field_31C.bothFlags = 22;
		this->dumbAssPad = 0;
	}

	if (this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0x20)
	{
		this->field_2A8 |= 0x40000;
		if (!this->SetHeight(this->field_3B4 == 0, 100, 150))
		{
			this->field_31C.bothFlags = 8;
			this->dumbAssPad = 0;
		}
		this->field_3B4 = 1;
	}
	else
	{
		this->field_3B4 = 0;
	}

	if ((this->field_218 & 0x70000) && !(this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0x8000))
	{
		if (this->field_218 & 0x10000)
			this->ScaleUpFromSlinkPlease();

		if (this->field_218 & 0x20000)
		{
			if (this->field_338)
			{
				this->field_338->field_328 = 0;
				this->field_338->field_324 = 0;
				this->field_338 = 0;
			}
			this->field_218 &= ~0x20000;
		}

		if (this->field_218 & 0x40000)
		{
			if (this->field_340)
			{
				delete this->field_340;
				this->field_340 = 0;
			}
			this->field_218 &= ~0x40000;
		}
	}

	if (this->field_3F0)
	{
		if (this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0x80)
		{
			this->SetAlertModeTimer(2400);
		}
		else
		{
			*gSimbyAttackData &= ~this->field_3F0;
			this->field_3F0 = 0;
		}
	}

	if (!(this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 4))
		this->DoPhysics(0);

	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}

	if (this->pMessage)
	{
		for (CMessage* message = this->pMessage; message; message = message->mNext)
		{
			if (!(this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0x200) || message->field_14 >= 11)
			{
				switch (message->field_14)
				{
					case 10:
						this->SetAlertModeTimer(2400);
						if ((this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0xC0) == 0x40)
						{
							this->field_35C = *reinterpret_cast<CVector*>(message->mVects[0]);
							this->field_31C.bothFlags = 4;
							this->dumbAssPad = 0;
						}
						break;

					case 20:
						if (this->field_31C.bothFlags != 22 && message->field_40++ < 8)
						{
							this->mFlags |= 4;
							this->field_218 |= 0x2000;
							if (message->field_40 < 4)
							{
								this->mpJoints[10].Angles.vz += 800 >> message->field_40;
								this->mpJoints[7].Angles.vz -= 800 >> message->field_40;
							}
							else
							{
								this->mpJoints[10].Angles.vz >>= 1;
								this->mpJoints[7].Angles.vz >>= 1;
							}
							this->ApplyPose(gSimbyLinks);
							continue;
						}

						this->mpJoints[10].Angles.vz = 0;
						this->mpJoints[7].Angles.vz = 0;
						this->field_218 &= ~0x2000;
						this->mFlags &= ~4;
						break;

					case 14:
					{
						CTrapWebEffect* pEffect = reinterpret_cast<CTrapWebEffect*>(Mem_RecoverPointer(&this->field_104));
						if (pEffect)
							pEffect->Burst();
						break;
					}

					case 5:
						if (this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0x10)
							continue;
						if (this->field_31C.bothFlags != 12)
						{
							this->Neutralize();
							this->field_31C.bothFlags = 12;
							this->dumbAssPad = 0;
						}
						break;

					case 17:
						if (this->field_338)
						{
							this->field_338->field_328 = 0;
							this->field_338->field_324 = 0;
						}
						this->field_338 = 0;
						if (this->field_33C)
						{
							this->field_33C->field_328 = 0;
							this->field_33C->field_324 = 0;
						}
						this->field_33C = 0;
						if (this->field_340)
						{
							delete this->field_340;
							this->field_340 = 0;
						}
						break;
				}
			}

			message->field_10 |= 1;
		}

		this->CleanUpMessages(0, 0);
	}

	this->field_3A0 = 0;
	if (!this->dumbAssPad || (this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0x8000))
	{
		if ((this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0x800) && this->mHealth > 0)
			this->mCBodyFlags |= 0x10;
		else
			this->mCBodyFlags &= ~0x10;
	}

	if (this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0x10)
		this->field_2A8 |= 0x10000;
	else
		this->field_2A8 &= ~0x10000;

	if (this->field_31C.bothFlags == 25)
	{
		this->mCBodyFlags |= 0x10;
		this->field_31C.bothFlags = 4;
		this->dumbAssPad = 0;
	}
	else if (this->mHealth > 0
			&& G_MECHLIST_PLAYER->mHealth > 0
			&& !G_MECHLIST_PLAYER->field_57C)
	{
		if (this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0x40)
		{
			this->DetermineFightState();
		}
		else if (!(G_ATTACK_RELATED & 3)
				&& (this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0x400)
				&& my_abs(this->mPos.vy - G_MECHLIST_PLAYER->mPos.vy) < 409600
				&& this->DistanceToPlayer(4) < 350)
		{
			this->field_31C.bothFlags = 17;
			this->dumbAssPad = 0;
		}
	}

	this->PlayGruntSound();

	switch (this->field_31C.bothFlags)
	{
		case 0:
			switch (this->dumbAssPad)
			{
				case 0:
				{
					i32 ground = Utils_GetGroundHeight(&this->mPos, 300, 300, &this->field_2A4);
					if (ground == -1)
					{
						this->field_31C.bothFlags = 8;
						this->dumbAssPad = 0;
					}
					else
					{
						this->SetHeight(1, 100, 150);
						this->mPos.vy = ground - (this->field_21E << 12);
						this->field_29C = this->mPos.vy;
						this->field_2A0 = ground;
						this->dumbAssPad++;
						this->RunAnim(this->field_298.Bytes[0], 0, -1);
						if (this->field_218 & 0x100000)
							this->field_3A0 |= 0x10;
					}
					break;
				}

				case 1:
					if (this->field_218 & 0x100000)
					{
						this->field_31C.bothFlags = 1;
						this->dumbAssPad = 0;
						this->field_3A0 |= 0x10;
					}
					else
					{
						this->field_3F4 = 120;
						if (this->field_1F0 || this->GetNextWaypoint())
						{
							this->field_31C.bothFlags = 2;
							this->dumbAssPad = 0;
						}
						else
						{
							this->field_31C.bothFlags = 4;
							this->dumbAssPad = 0;
						}
					}
					break;

				default:
					print_if_false(0, "Unknown sub-state!");
					break;
			}
			break;

		case 1:
			this->Emerge();
			break;

		case 2:
			if (this->field_218 & 0x10000)
				return;
			this->FollowWaypoints();
			break;

		case 4:
			if (this->field_218 & 0x10000)
				return;
			this->MoveFreely();
			break;

		case 5:
			if (this->field_218 & 0x10000)
				return;
			this->WalkToTarget();
			break;

		case 6:
		case 16:
		case 24:
			this->SlinkToTarget();
			break;

		case 7:
			if (this->field_218 & 0x10000)
				return;
			this->ClimbToTarget();
			break;

		case 8:
		case 20:
			this->DropDown();
			break;

		case 9:
			this->MoveInForAttack();
			break;

		case 10:
			this->TakeHit();
			this->field_3EC = G_ATTACK_RELATED;
			break;

		case 11:
			this->GetLaunched();
			break;

		case 12:
		case 13:
			this->Trapped();
			break;

		case 14:
			this->SetAlertModeTimer(2400);
			this->field_2A8 |= 0x20;
			if (this->field_2A8 & 0x40)
			{
				this->GettingGrabbed();
			}
			else
			{
				this->field_31C.bothFlags = 4;
				this->dumbAssPad = 0;
			}
			break;

		case 17:
			this->AttackPlayer();
			break;

		case 18:
			if (this->field_218 & 0x10000)
				return;
			this->Shoot();
			break;

		case 19:
			this->DieWhileFalling();
			break;

		case 21:
			this->SlideToAttack();
			break;

		case 22:
			this->DieSimby();
			break;

		case 23:
			this->DieFireyDeath();
			break;

		default:
			print_if_false(0, "Unknown state!");
			break;
	}

	// the player callback saved while the Simby held him
	if (this->field_45C && this->field_31C.bothFlags != 14)
	{
		G_MECHLIST_PLAYER->field_E1C = 0x800000;
		G_MECHLIST_PLAYER->PlaySingleAnim(0xB0, 0, -1);
		G_MECHLIST_PLAYER->field_554 = this->field_45C;
		this->field_45C = 0;
	}

	if (this->field_3A0 & 0x10)
		this->mFlags |= 1;
	else
		this->mFlags &= ~1;

	if (this->field_3A0 & 2)
		this->field_194 = (this->field_194 & ~0x8000) | 7;
	else
		this->field_194 = (this->field_194 & ~7) | 0x8000;

	if (this->field_218 & 0x80)
		this->mAngles.vx += 2048;

	if (this->field_3D8)
	{
		CVector pos = this->mPos;
		i32 height = this->field_21E << 12;
		if (this->field_218 & 0x80)
			height = -height;
		if (this->mFlags & 0x200)
			height = (height >> 12) * this->mScale.vy;
		pos.vy += height;

		i32 hidden = !this->field_2A4 && (this->CheckStateFlags(&G_SIMBY_FLAGS, 25) & 0x1000);
		this->field_3D8->SetPos(&pos, &this->mAngles, hidden);

		if (this->mFlags & 0x400)
		{
			i32 r = static_cast<u8>(this->mRGB) * 4;
			i32 g = static_cast<u8>(this->mRGB >> 8) * 4;
			i32 b = static_cast<u8>(this->mRGB >> 16) * 4;
			if (r > 255)
				r = 255;
			if (g > 255)
				g = 255;
			if (b > 255)
				b = 255;
			this->field_3D8->SetTint(r, g, b);
		}
		else
		{
			this->field_3D8->SetTint(0x80, 0x80, 0x80);
		}
	}

	if (!(this->mFlags & 4) || (this->field_218 & 0x2000))
	{
		M3d_BuildTransform(this);
	}
	else
	{
		// halve the arm stretch until it is gone
		i32 done = 0;
		if (!(this->field_3A0 & 1) && (this->field_218 & 0x700))
		{
			i32 jointA = 0;
			i32 jointB = 0;
			if (this->field_218 & 0x100)
			{
				jointA = 11;
				jointB = 12;
			}
			else if (this->field_218 & 0x200)
			{
				jointA = 8;
				jointB = 9;
			}
			else if (this->field_218 & 0x400)
			{
				jointA = 6;
				jointB = 5;
			}
			else
			{
				print_if_false(0, "fire matt immediately please.");
			}

			this->mpJoints[jointA].Displacement.vx >>= 1;
			i32 ax = this->mpJoints[jointA].Displacement.vx;
			this->mpJoints[jointA].Displacement.vy >>= 1;
			i32 ay = this->mpJoints[jointA].Displacement.vy;
			this->mpJoints[jointA].Displacement.vz >>= 1;
			i32 az = this->mpJoints[jointA].Displacement.vz;
			this->mpJoints[jointB].Displacement.vx >>= 1;
			i32 bx = this->mpJoints[jointB].Displacement.vx;
			this->mpJoints[jointB].Displacement.vy >>= 1;
			i32 by = this->mpJoints[jointB].Displacement.vy;
			this->mpJoints[jointB].Displacement.vz >>= 1;
			i32 bz = this->mpJoints[jointB].Displacement.vz;

			if ((my_abs(ax) | my_abs(ay) | my_abs(az) | my_abs(bx) | my_abs(by) | my_abs(bz)) < 10)
			{
				done = 1;
				this->field_218 &= ~0x700;
			}
		}

		this->ApplyPose(gSimbyLinks);
		if (done)
			this->mFlags &= ~4;
	}

	G_BADDY_COLLISION_CHECK = 0;
}

void validate_CPunchOb(void){
	VALIDATE_SIZE(CPunchOb, 0x32C);

	VALIDATE(CPunchOb, field_328, 0x328);
}

void validate_CSimbyDrop(void){
	VALIDATE_SIZE(CSimbyDrop, 0x90);

	VALIDATE_VTABLE(CSimbyDrop, Move, 1);

	VALIDATE(CSimbyDrop, field_84, 0x84);
	VALIDATE(CSimbyDrop, field_88, 0x88);
	VALIDATE(CSimbyDrop, field_8C, 0x8C);
}

void validate_CSimby(void){
	VALIDATE_SIZE(CSimby, 0x460);
	VALIDATE_VTABLE(CSimby, AI, 2);
	VALIDATE_VTABLE(CSimby, Hit, 3);
	VALIDATE_VTABLE(CSimby, Grab, 10);
	VALIDATE_VTABLE(CSimby, Flash, 17);
	VALIDATE_VTABLE(CSimby, ExplosionReaction, 18);

	VALIDATE(CSimby, field_324, 0x324);

	VALIDATE(CSimby, field_328, 0x328);
	VALIDATE(CSimby, field_32A, 0x32A);
	VALIDATE(CSimby, field_32C, 0x32C);
	VALIDATE(CSimby, field_32E, 0x32E);
	VALIDATE(CSimby, field_330, 0x330);

	VALIDATE(CSimby, field_334, 0x334);
	VALIDATE(CSimby, field_338, 0x338);
	VALIDATE(CSimby, field_33C, 0x33C);
	VALIDATE(CSimby, field_340, 0x340);
	VALIDATE(CSimby, field_344, 0x344);
	VALIDATE(CSimby, field_348, 0x348);
	VALIDATE(CSimby, field_34C, 0x34C);
	VALIDATE(CSimby, field_350, 0x350);
	VALIDATE(CSimby, field_35C, 0x35C);
	VALIDATE(CSimby, field_368, 0x368);
	VALIDATE(CSimby, field_374, 0x374);
	VALIDATE(CSimby, field_380, 0x380);
	VALIDATE(CSimby, field_38C, 0x38C);
	VALIDATE(CSimby, field_398, 0x398);
	VALIDATE(CSimby, field_39C, 0x39C);
	VALIDATE(CSimby, field_3A0, 0x3A0);
	VALIDATE(CSimby, field_3A4, 0x3A4);
	VALIDATE(CSimby, field_3A8, 0x3A8);
	VALIDATE(CSimby, field_3AC, 0x3AC);
	VALIDATE(CSimby, field_3B0, 0x3B0);
	VALIDATE(CSimby, field_3B4, 0x3B4);
	VALIDATE(CSimby, field_3B8, 0x3B8);
	VALIDATE(CSimby, field_3BC, 0x3BC);
	VALIDATE(CSimby, field_3C0, 0x3C0);
	VALIDATE(CSimby, field_3C4, 0x3C4);
	VALIDATE(CSimby, field_3C8, 0x3C8);
	VALIDATE(CSimby, field_3CC, 0x3CC);
	VALIDATE(CSimby, field_3D0, 0x3D0);
	VALIDATE(CSimby, field_3D4, 0x3D4);
	VALIDATE(CSimby, field_3D8, 0x3D8);
	VALIDATE(CSimby, field_3DC, 0x3DC);
	VALIDATE(CSimby, field_3E8, 0x3E8);
	VALIDATE(CSimby, field_3EC, 0x3EC);
	VALIDATE(CSimby, field_3F0, 0x3F0);
	VALIDATE(CSimby, field_3F4, 0x3F4);
	VALIDATE(CSimby, field_3F8, 0x3F8);
	VALIDATE(CSimby, field_404, 0x404);
	VALIDATE(CSimby, field_410, 0x410);
	VALIDATE(CSimby, field_414, 0x414);
	VALIDATE(CSimby, field_418, 0x418);
	VALIDATE(CSimby, field_440, 0x440);
	VALIDATE(CSimby, field_444, 0x444);
	VALIDATE(CSimby, field_448, 0x448);
	VALIDATE(CSimby, field_45C, 0x45C);
}

void validate_CSimbyBase(void){
	VALIDATE_SIZE(CSimbyBase, 0x334);
	VALIDATE_VTABLE(CSimbyBase, AI, 2);

	VALIDATE(CSimbyBase, field_324, 0x324);
	VALIDATE(CSimbyBase, field_328, 0x328);
	VALIDATE(CSimbyBase, field_32C, 0x32C);
}

void validate_CSymBlob(void)
{
	VALIDATE_SIZE(CSymBlob, 0x104);
	VALIDATE_VTABLE(CSymBlob, AI, 2);

	VALIDATE(CSymBlob, field_F8, 0xF8);
	VALIDATE(CSymBlob, field_FC, 0xFC);
	VALIDATE(CSymBlob, field_100, 0x100);
}

void validate_CSimbySlimeBase(void)
{
	VALIDATE_SIZE(CSimbySlimeBase, 0x114);
	
	VALIDATE_VTABLE(CSimbySlimeBase, Move, 1);

	VALIDATE(CSimbySlimeBase, field_84, 0x84);
	VALIDATE(CSimbySlimeBase, field_88, 0x88);
	VALIDATE(CSimbySlimeBase, field_94, 0x94);
	VALIDATE(CSimbySlimeBase, field_9C, 0x9C);
	VALIDATE(CSimbySlimeBase, field_A0, 0xA0);
	VALIDATE(CSimbySlimeBase, field_A4, 0xA4);
	VALIDATE(CSimbySlimeBase, field_A8, 0xA8);
	VALIDATE(CSimbySlimeBase, field_B8, 0xB8);
	VALIDATE(CSimbySlimeBase, field_C4, 0xC4);
	VALIDATE(CSimbySlimeBase, field_F4, 0xF4);
	VALIDATE(CSimbySlimeBase, field_104, 0x104);
}

void validate_CEmber(void)
{
	VALIDATE_SIZE(CEmber, 0x90);

	VALIDATE(CEmber, field_68, 0x68);
	VALIDATE(CEmber, field_74, 0x74);
	VALIDATE(CEmber, field_78, 0x78);
	VALIDATE(CEmber, field_84, 0x84);
	VALIDATE(CEmber, field_88, 0x88);
	VALIDATE(CEmber, field_8C, 0x8C);
}

void validate_CSimbyShot(void)
{
	VALIDATE_SIZE(CSimbyShot, 0xB8);

	VALIDATE_VTABLE(CSimbyShot, Move, 1);

	VALIDATE(CSimbyShot, field_84, 0x84);
	VALIDATE(CSimbyShot, field_88, 0x88);
	VALIDATE(CSimbyShot, field_94, 0x94);
	VALIDATE(CSimbyShot, field_A0, 0xA0);
	VALIDATE(CSimbyShot, field_AC, 0xAC);
	VALIDATE(CSimbyShot, field_B0, 0xB0);
	VALIDATE(CSimbyShot, field_B4, 0xB4);
}

void validate_CSimbyDropSplat(void)
{
	VALIDATE_SIZE(CSimbyDropSplat, 0xB0);
	VALIDATE_VTABLE(CSimbyDropSplat, Move, 1);

	VALIDATE(CSimbyDropSplat, field_84, 0x84);
	VALIDATE(CSimbyDropSplat, field_88, 0x88);
	VALIDATE(CSimbyDropSplat, field_8C, 0x8C);
	VALIDATE(CSimbyDropSplat, field_98, 0x98);
	VALIDATE(CSimbyDropSplat, field_A4, 0xA4);
}

void validate_CSimbyShotSplat(void)
{
	VALIDATE_SIZE(CSimbyShotSplat, 0xB0);
	VALIDATE_VTABLE(CSimbyShotSplat, Move, 1);

	VALIDATE(CSimbyShotSplat, field_84, 0x84);
	VALIDATE(CSimbyShotSplat, field_88, 0x88);
	VALIDATE(CSimbyShotSplat, field_8C, 0x8C);
	VALIDATE(CSimbyShotSplat, field_98, 0x98);
	VALIDATE(CSimbyShotSplat, field_A4, 0xA4);
}

void validate_CSimbyEmergeSplat(void)
{
	VALIDATE_SIZE(CSimbyEmergeSplat, 0xB8);

	VALIDATE(CSimbyEmergeSplat, field_84, 0x84);
	VALIDATE(CSimbyEmergeSplat, field_88, 0x88);
	VALIDATE(CSimbyEmergeSplat, field_8C, 0x8C);
	VALIDATE(CSimbyEmergeSplat, field_90, 0x90);
	VALIDATE(CSimbyEmergeSplat, field_94, 0x94);
	VALIDATE(CSimbyEmergeSplat, field_A0, 0xA0);
	VALIDATE(CSimbyEmergeSplat, field_AC, 0xAC);
}

void validate_CSimbyEmerge(void)
{
	VALIDATE_SIZE(CSimbyEmerge, 0x48);

	VALIDATE(CSimbyEmerge, field_3C, 0x3C);
	VALIDATE(CSimbyEmerge, field_44, 0x44);
}

void validate_CSimbyMeltSplat(void)
{
	VALIDATE_SIZE(CSimbyMeltSplat, 0xB4);

	VALIDATE(CSimbyMeltSplat, field_84, 0x84);
	VALIDATE(CSimbyMeltSplat, field_88, 0x88);
	VALIDATE(CSimbyMeltSplat, field_8C, 0x8C);
	VALIDATE(CSimbyMeltSplat, field_90, 0x90);
	VALIDATE(CSimbyMeltSplat, field_9C, 0x9C);
	VALIDATE(CSimbyMeltSplat, field_A8, 0xA8);
}

void validate_CSimbyFireDeath(void)
{
	VALIDATE_SIZE(CSimbyFireDeath, 0x4C);

	VALIDATE(CSimbyFireDeath, field_3C, 0x3C);
	VALIDATE(CSimbyFireDeath, field_44, 0x44);
	VALIDATE(CSimbyFireDeath, field_48, 0x48);
}

void validate_CSkidMark(void)
{
	VALIDATE_SIZE(CSkidMark, 0x84);
}

void validate_CFireySpark(void)
{
	VALIDATE_SIZE(CFireySpark, 0x50);

	VALIDATE(CFireySpark, field_48, 0x48);

	VALIDATE(CFireySpark, field_4C, 0x4C);
}

void validate_CSimbyDroplet(void)
{
	VALIDATE_SIZE(CSimbyDroplet, 0x70);

	VALIDATE(CSimbyDroplet, field_68, 0x68);
	VALIDATE(CSimbyDroplet, field_6A, 0x6A);
	VALIDATE(CSimbyDroplet, field_6C, 0x6C);
}

void validate_CSymBurn(void)
{
	VALIDATE_SIZE(CSymBurn, 0x1A8);

	VALIDATE(CSymBurn, field_1A4, 0x1A4);

	VALIDATE_VTABLE(CSymBurn, Die, 1);
	VALIDATE_VTABLE(CSymBurn, AI, 2);
}

void validate_CFlamingImpactWeb(void)
{
	VALIDATE_SIZE(CFlamingImpactWeb, 0x90);

	VALIDATE(CFlamingImpactWeb, field_68, 0x68);
	VALIDATE(CFlamingImpactWeb, field_6C, 0x6C);
	VALIDATE(CFlamingImpactWeb, field_70, 0x70);

	VALIDATE(CFlamingImpactWeb, pItem, 0x74);
	VALIDATE(CFlamingImpactWeb, pFace, 0x78);

	VALIDATE(CFlamingImpactWeb, mLinePos, 0x7C);
	VALIDATE(CFlamingImpactWeb, mLineNormal, 0x88);
}

#include "my_patch.h"

// Not hooked, and why:
//
// 1. A constructor stamps our vtable, so hooking one runs all our virtuals.
//    CSimby now has its AI, Hit and Grab overrides and the effect classes have
//    their Move, but the constructors, the creators and
//    Simby_RelocatableModuleInit are not hooked: the new code was not run in
//    the Windows DLL. MakeVertexWibbler does "new CVertexWobble" and
//    effects.cpp still has no CVertexWobble destructor (0x0043BA70).
//
// 2. CSymBurn::~CSymBurn (0x4A31B0) unlinks from MiscList, which shell.cpp
//    still keeps as a plain repo global. CSymBurn::AI does not touch it, so
//    that one is fine.
//
// 3. CSimby::~CSimby (0x4A7AE0) goes with the constructors.
//
// 4. Simby_TestDrop is empty and the original points it at 0x430880, a shared
//    empty function other modules use too.
//
// 5. SetUpHandPos, Shoot, PlayGruntSound, PlayAndAttachXAPlease,
//    FireTrappedToDeath, RunAppropriateHitAnim, SetUpJumpData,
//    SetAlertModeTimer, ClearAttackData, SetUpUnitFromDirection,
//    CPunchOb::SendPulse, the three CSimbySlimeBase scale helpers and the
//    CSymBurn and CSkidMark constructors have no standalone address, the
//    original inlines them.
//
// @Bogus
void patch_simby(void)
{
	PATCH_PUSH_RET(0x004A2470, Simby_RelocatableModuleClear);
	PATCH_PUSH_RET(0x004A2560, Simby_CreatePunchOb);
	PATCH_PUSH_RET(0x004A25E0, Simby_CreateSimbyDroplet);

	PATCH_PUSH_RET_POLY(0x004A2A10, CEmber::~CEmber, "??1CEmber@@UAE@XZ");
	PATCH_PUSH_RET_POLY(0x004A3210, CSymBurn::AI, "?AI@CSymBurn@@UAEXXZ");

	PATCH_PUSH_RET_POLY(0x004A3B50, CSimbyDroplet::CSimbyDroplet, "??0CSimbyDroplet@@QAE@PAFH@Z");
	PATCH_PUSH_RET_POLY(0x004A3C40, CSimbyDroplet::~CSimbyDroplet, "??1CSimbyDroplet@@UAE@XZ");
	PATCH_PUSH_RET_POLY(0x004A3C50, CSimbyDroplet::Move, "?Move@CSimbyDroplet@@UAEXXZ");

	PATCH_PUSH_RET_POLY(0x004A3CB0, CFireySpark::CFireySpark, "??0CFireySpark@@QAE@PAVCVector@@0H@Z");
	PATCH_PUSH_RET_POLY(0x004A3DB0, CFireySpark::~CFireySpark, "??1CFireySpark@@UAE@XZ");
	PATCH_PUSH_RET_POLY(0x004A3DC0, CFireySpark::Move, "?Move@CFireySpark@@UAEXXZ");

	PATCH_PUSH_RET_POLY(0x004A40C0, CFlamingImpactWeb::~CFlamingImpactWeb, "??1CFlamingImpactWeb@@UAE@XZ");
	PATCH_PUSH_RET_POLY(0x004A46A0, CSkidMark::Move, "?Move@CSkidMark@@UAEXXZ");

	PATCH_PUSH_RET_POLY(0x004A73B0, CPunchOb::CPunchOb, "??0CPunchOb@@QAE@PAFH@Z");
	PATCH_PUSH_RET_POLY(0x004A7490, CPunchOb::~CPunchOb, "??1CPunchOb@@UAE@XZ");
	PATCH_PUSH_RET_POLY(0x004A74F0, CPunchOb::Hit, "?Hit@CPunchOb@@UAEHPAUSHitInfo@@@Z");
	PATCH_PUSH_RET_POLY(0x004A75E0, CPunchOb::AI, "?AI@CPunchOb@@UAEXXZ");

	PATCH_PUSH_RET(0x004A8680, SpideyAI_ThrownBySimby);
	PATCH_PUSH_RET(0x004A8720, SpideyAI_WaitForSimbyGrab);
	PATCH_PUSH_RET(0x004AA660, CSimby::SimbyKnockSpideyDown);
	PATCH_PUSH_RET(0x004ADB00, CSimby::TakeHit);
	PATCH_PUSH_RET(0x004AF3B0, CSimby::FlashUpdate);
}
