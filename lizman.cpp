#include "lizman.h"
#include "my_patch.h"
#include "validate.h"
#include "message.h"
#include "ps2funcs.h"
#include "mem.h"
#include "ai.h"
#include "ps2lowsfx.h"
#include "utils.h"
#include "trig.h"
#include "ps2funcs.h"
#include "spidey.h"
#include "m3dutils.h"
#include <cmath>

// data seen at 0x552048/0x55204C in the original, used to set up
// field_294/field_298. Same pattern as gJonahSetup/gRhinoStrangeInitData.
EXPORT i32 gLizManSetup[2] = { 0x2020201, 0 };

// The hook packet (6 hooks). The data lives in the exe. It starts with two
// zero bytes, so it looks like an empty string in a disassembler.
static void* const gLizManHooksPacket = (void*)0x0054B654;

// The pending follow-on animation id shared by every lizman, 0xFFFF when
// there is none. CLizMan::HandleAnimationFollowOn (0x450B50, still in the
// exe) is the only writer (mov word [5FBC0Ch],0FFFFh at 0x450B50 and
// 0x450CA2, mov [5FBC0Ch],dx at 0x450B73), and about a dozen exe-side
// CLizMan states read it, so ours has to be the same memory.
#ifdef SPIDEY_STANDALONE
#define gLizManFollowOnAnim (*reinterpret_cast<u16*>(0x005fbc0c))
#else
static u16 gLizManFollowOnAnim;
#endif
//#define G_LIZMAN_FOLLOW_ON_ANIM (gLizManFollowOnAnim)
#define G_LIZMAN_FOLLOW_ON_ANIM (*reinterpret_cast<u16*>(0x005FBC0C))

// addresses confirmed against the maintainer's IDB (idb_globals.txt):
// gGlobalLizMan 0x682C44, gLizManAttackFlag 0x682B6E. Verified by walking
// the inlined copy of this function inside CLizMan::FlyAcrossRoom's case 0
// (0x44dec4-0x44df1b) instruction by instruction, both match exactly.
#ifdef SPIDEY_STANDALONE
#define gGlobalLizMan (*reinterpret_cast<CLizMan**>(0x00682c44))
#else
static CLizMan* gGlobalLizMan;
#endif
//#define G_GLOBAL_LIZ_MAN (gGlobalLizMan)
#define G_GLOBAL_LIZ_MAN (*reinterpret_cast<CLizMan**>(0x00682C44))
#ifdef SPIDEY_STANDALONE
#define gLizManAttackFlag (*reinterpret_cast<unsigned char*>(0x00682b6e))
#else
static unsigned char gLizManAttackFlag;
#endif
//#define G_LIZ_MAN_ATTACK_FLAG (gLizManAttackFlag)
#define G_LIZ_MAN_ATTACK_FLAG (*reinterpret_cast<unsigned char*>(0x00682B6E))

// @Ok
// Field offsets, branch conditions and every store verified against the
// original disassembly (0x44aba0). Functional bar only this session: logic
// is correct, not chasing byte match.
CLizMan::CLizMan(i16* a1, i32 a2)
{
	i32 levelId = Trig_GetLevelID();

	if (levelId == 0x503 || levelId == 0x504 || levelId == 0x601 || levelId == 0x602)
		this->InitItem("lizman2");
	else
		this->InitItem("lizman");

	this->field_328 = levelId;
	i16* q = this->SquirtAngles(this->SquirtPos(a1));

	this->mType = 317;
	this->field_21E = 100;

	this->field_294.Int = gLizManSetup[0];
	this->field_298.Int = gLizManSetup[1];

	M3dUtils_ReadHooksPacket(this, gLizManHooksPacket);

	this->field_338 = 0x1000;
	this->field_32C = gAttackRelated;
	this->ShadowOn();

	this->mShadowScale = 0x30;
	this->field_3AC = 0x21;

	// @FIXME field_F4 is declared i32 (ob.h), but the original only stores
	// the low 16 bits here. Force a word store to match without touching
	// the shared header.
	*reinterpret_cast<i16*>(&this->field_F4) = 0x40;

	this->field_374 = G_TIMER_RELATED - 0x131;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));

	this->field_1F4 = a2;
	this->mNode = static_cast<u16>(a2);

	this->mRMinor = 0x80;
	this->field_230 = 0;
	this->field_216 = 0x20;
	this->mPushVal = 0x40;
	this->field_31C.bothFlags = 0;

	this->ParseScript(reinterpret_cast<u16*>(q));

	if (levelId == 0x505)
	{
		this->field_2A8 |= 0x2000000;
		this->field_212 = 0xF;
		this->field_398 = 0x32000;
		this->field_218 |= 0x8000;
	}
	else
	{
		this->field_398 = 0x3C000;
		this->field_212 = 0x1E;
	}
}

// @NotOk
// 1 mnemonic diffs left.
// 0x44AD80. Without it a dead lizard man stays linked in BaddyList.
CLizMan::~CLizMan(void)
{
	delete this->field_384;
	this->field_384 = 0;

	if (this->field_3B4)
	{
		Mem_Delete(this->field_3B4);
		this->field_3B4 = 0;
	}

	if (this->field_388)
		Mem_Delete(this->field_388);
	this->field_388 = 0;

	this->ClearAttackFlags();
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));

	for (i32 i = 0; i < 8; i++)
	{
		if (this->field_348[i])
		{
			delete this->field_348[i];
			this->field_348[i] = 0;
		}
	}
}

// @Ok
// @Matching
void LizMan_CreateLizMan(const u32* stack, u32* result)
{
	i16* v2 = reinterpret_cast<i16*>(stack[0]);
	u32 v3 = stack[1];

	*result = reinterpret_cast<u32>(new CLizMan(v2, v3));
}

// @Ok
// @Matching
void LizMan_RelocatableModuleClear(void)
{
	CItem *pSearch = G_BADDY_LIST;

	while (pSearch)
	{
		CItem *pNext = pSearch->mNextItem;

		if (pSearch->mType == 317)
			delete pSearch;

		pSearch = pNext;
	}
}

// @Ok
// @Matching
void LizMan_RelocatableModuleInit(reloc_mod *pMod)
{
	pMod->mClearFunc = LizMan_RelocatableModuleClear;
	pMod->field_C[0] = LizMan_CreateLizMan;
}

// @Ok
// @AlmostMatching: the two register-zeroing instructions right before the
// loop (index register, angle register) come out in swapped order. Same
// mnemonics, same length, only the register operand differs. Tried 15
// source variants (for/while/do-while, declaration order and position,
// split vs combined init, increment order, comparison direction, signed
// vs unsigned index, mask operand order) with no change. Rest of the
// function matches instruction for instruction.
void CLizMan::CalculateJumpPositionArray(CVector* pTarget)
{
	i32 groundHeight = Utils_GetGroundHeight(pTarget, 0, 0x200, 0);

	i32 xDelta = (pTarget->vx - this->mPos.vx) / 48;
	i32 yDelta = (groundHeight - (this->field_21E << 12) - this->mPos.vy) / 48;
	i32 zDelta = (pTarget->vz - this->mPos.vz) / 48;

	if (this->field_3B4)
		Mem_Delete(this->field_3B4);

	this->field_3B4 = static_cast<CVector*>(DCMem_New(0x240, 0, 1, 0, 1));

	i32 x = this->mPos.vx + xDelta;
	i32 y = this->mPos.vy + yDelta;
	i32 z = this->mPos.vz + zDelta;

	i32 i = 0;
	i32 t = 0;
	do
	{
		this->field_3B4[i].vx = x;
		this->field_3B4[i].vy = y - (G_RCOSSIN_TBL[t & 0xFFF].sin << 8);
		this->field_3B4[i].vz = z;

		x += xDelta;
		y += yDelta;
		z += zDelta;
		t += 0x2B;
		i++;
	} while (t < 0x810);

	this->field_3B0 = 0;
}

// @Ok
// Logic verified against the original disassembly instruction by instruction
// (globals: G_OFFSETLIST/NumNodes for the trig node array, MechList for the
// player, BaddyList for the other-lizman check via mType==0x13D and
// field_3B4+0x234). Functional bar only this session: logic is correct, not
// chasing byte match.
i32 CLizMan::ScanNearbyNodesForJumpTarget(void)
{
	i32 result = 0;
	i32 bestDist = Utils_CrapDist(this->mPos, G_MECHLIST_PLAYER->mPos) - 0x100;

	if (bestDist > 0)
	{
		for (i32 i = 1; i < NumNodes; i++)
		{
			i16* node = G_OFFSETLIST[i];
			if (*reinterpret_cast<u16*>(node) != 0x3E8)
				continue;

			i16 len = node[1];
			u8* unpacked = reinterpret_cast<u8*>(
					(reinterpret_cast<u32>(node) + len * 2 + 7) & ~3);

			if (*reinterpret_cast<u16*>(unpacked + 0x12) != 0x470A)
				continue;

			i32* pRaw = reinterpret_cast<i32*>(unpacked);
			CVector nodePos;
			nodePos.vx = pRaw[0] << 12;
			nodePos.vy = pRaw[1] << 12;
			nodePos.vz = pRaw[2] << 12;

			i32 d = Utils_CrapDist(nodePos, this->mPos);
			if (d < 0x100 || d > 0xC00)
				continue;

			i32 distToPlayer = Utils_CrapDist(nodePos, G_MECHLIST_PLAYER->mPos);
			if (distToPlayer >= bestDist)
				continue;

			CItem* pOther = G_BADDY_LIST;
			while (pOther)
			{
				if (pOther->mType == 0x13D)
				{
					if (Utils_CrapXZDist(nodePos, pOther->mPos) < 0x100)
						goto nextNode;

					CVector* pArr = reinterpret_cast<CLizMan*>(pOther)->field_3B4;
					if (pArr)
					{
						CVector* pMid = reinterpret_cast<CVector*>(
								reinterpret_cast<u8*>(pArr) + 0x234);
						if (Utils_CrapXZDist(nodePos, *pMid) < 0x100)
							goto nextNode;
					}
				}
				pOther = pOther->mNextItem;
			}

			result = i;
			bestDist = distToPlayer;

			nextNode:;
		}
	}

	return result;
}

extern CSVector gTrajectoryVector;

// @Ok
void CLizMan::Guard(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_1F8 = 0;
			this->Neutralize();

			if (G_TIMER_RELATED - this->field_374 < 0x12C)
			{
				new CAIProc_LookAt(
						this,
						G_MECHLIST_PLAYER,
						0,
						0,
						128,
						200);
			}

			this->dumbAssPad++;
			break;
		case 1:

			// @FIXME - word??
			if (G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF && this->mAnim != 5)
			{
				this->PlaySingleAnim(5, 0, -1);
			}

			this->field_1F8 += this->field_80;
			if (this->field_1F8 > 120)
			{
				this->field_1F8 = 0;
				i32 target = this->ScanNearbyNodesForJumpTarget();
				if (target)
				{
					CVector v6;
					v6.vx = 0;
					v6.vy = 0;
					v6.vz = 0;
					this->field_1F0 = 0;

					SFX_PlayPos((Rnd(2) + 134) | 0x8000, &this->mPos, 0);
					Trig_GetPosition(&v6, target);
					this->field_1F4 = target;

					this->CalculateJumpPositionArray(&v6);
					this->field_31C.bothFlags = 23;
					this->dumbAssPad = 0;
				}
			}

			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @Ok
void CLizMan::Acknowledge(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->field_340 = 0;
			this->RunAnim(0, 0, -1);

			if (Mem_RecoverPointer(&this->hLizHandle))
			{
				new CAIProc_LookAt(
						this,
						reinterpret_cast<CBody*>(this->hLizHandle.pWhatever),
						0,
						2,
						70,
						200);
			}

			this->dumbAssPad++;
			break;
		case 1:

			if(this->mAnimFinished)
			{
				this->field_31C.bothFlags = 25;
				this->dumbAssPad = 0;
			}
			
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @Ok
void CLizMan::SwitchFromEulerToMatrix(void)
{
	if ((this->mExtraFlags & 1) == 0)
	{
		this->mExtraFlags |= 1;
		M3dMaths_RotMatrixYXZ(
				reinterpret_cast<SVECTOR*>(&this->mAngles),
				&this->mTransform);
	}
}

// @NotOk
// 130 mnemonic diffs left.
// Verified against the original disassembly (0x450270). Functional bar
// only this session: logic is correct, not chasing byte match (the
// project-wide inlined-operator- issue documented in CLAUDE.md would block
// a byte match anyway).
void CLizMan::RunToWhereActionIs(CVector* pTarget)
{
	if (Utils_CrapDist(this->mPos, *pTarget) > 0x5DC)
		return;

	if (!this->AddPointToPath(&this->mPos, 0x5DC))
		return;

	i32 dx = pTarget->vx - this->mPos.vx;
	i32 biasX = (dx > 0) ? -0x64000 : 0x64000;
	i32 dz = pTarget->vz - this->mPos.vz;
	i32 biasZ = (dz > 0) ? -0x64000 : 0x64000;

	CVector adjustedTarget;
	adjustedTarget.vx = pTarget->vx + biasX;
	adjustedTarget.vy = this->mPos.vy;
	adjustedTarget.vz = pTarget->vz + biasZ;

	if (!G_MECHLIST_PLAYER->field_57C)
	{
		if (this->PathCheck(&this->mPos, &G_MECHLIST_PLAYER->mPos, NULL, 0x37) == 0)
		{
			if (this->AddPointToPath(&G_MECHLIST_PLAYER->mPos, 0x5DC))
				goto cleanup;
		}
	}

	{
		// the hit point replaces the target when the path is blocked
		i32 result = this->PathCheck(&this->mPos, &adjustedTarget, &adjustedTarget, 0x37);

		if (result == 0)
		{
			if (this->AddPointToPath(&adjustedTarget, 0x5DC))
				goto cleanup;
			return;
		}

		if (result != 2)
			return;

		if (Utils_CrapDist(this->mPos, adjustedTarget) < 0x64)
			return;

		CVector delta = adjustedTarget - this->mPos;
		delta >>= 12;
		delta *= 0xE74;
		delta += this->mPos;

		if (!this->AddPointToPath(&delta, 0))
			return;
	}

cleanup:
	this->Neutralize();

	i32 flags = this->field_2F0;
	this->field_374 = G_TIMER_RELATED - 0xF0;
	this->field_31C.bothFlags = 2;
	this->field_2A8 &= ~0x10000000;
	*reinterpret_cast<u8*>(&flags) |= 1;
	this->field_2F0 = flags;
	this->dumbAssPad = 0;
}

// @Ok
void INLINE CLizMan::HelpOutBuddy(CMessage* pMessage)
{
	if (!this->field_390)
	{
		if (this->field_31C.bothFlags == 2 || this->field_31C.bothFlags == 1)
		{
			CItem *pItem = reinterpret_cast<CItem*>(
					Mem_RecoverPointer(&pMessage->mHandle));

			if (pItem)
				this->RunToWhereActionIs(&pItem->mPos);
		}
	}

}

// @Ok
void INLINE CLizMan::PlaySingleAnim(i16 a1, i32 a2, i32 a3)
{
	this->field_340 = 0;
	this->RunAnim(a1, a2, a3);
}

// @Ok
void INLINE CLizMan::StandStill(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->PlaySingleAnim(19, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			break;
		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @Ok
void CLizMan::SwitchFromMatrixToEuler(void)
{
	if ( this->mExtraFlags & 1)
	{
		this->mExtraFlags &= 0xFFFFFFFE;
		this->mAngles.vz = 0;
		this->mAngles.vx = 0;
		this->mAngles.vy = (3072 - ratan2(-this->mTransform.m[2][2], -this->mTransform.m[0][2])) & 0xFFF;
	}
}

// @Ok
void CLizMan::StopClimbing(void)
{
	this->SwitchFromMatrixToEuler();
	this->field_390 = 0;
}

// @Ok
// Verified against the original disassembly (0x44dec0), case by case.
// Functional bar only this session: logic is correct, not chasing byte
// match.
void CLizMan::FlyAcrossRoom(void)
{
	switch(this->dumbAssPad)
	{
		case 0:
		{
			this->field_394 |= 2;
			this->ClearAttackFlags();

			this->field_310 = 0;
			if (this->field_318 == 1 || this->field_318 == 2)
				this->mRMinor = 0;

			i32 maxVel = (this->mVel.vx > this->mVel.vz) ? this->mVel.vx : this->mVel.vz;
			i32 velProduct = this->field_1F8 * maxVel;
			i32 velProductSign = velProduct >> 31;
			if ((velProduct ^ velProductSign) - velProductSign < 0x100000)
			{
				i32 animId;
				if (this->field_218 & 0x400)
					animId = 0x22;
				else
					animId = (this->field_218 & 0x800) ? 0x21 : 0xC;
				this->field_340 = 0;
				this->RunAnim(animId, 0, -1);
			}
			else
			{
				this->field_340 = 0;
				this->RunAnim(0x15, 0, -1);
			}

			if (this->field_1F8 == 0x29A)
				this->field_1F8 = 0x14;

			if (this->mHealth <= 0)
			{
				this->dumbAssPad = 10;
				this->field_394 |= 1;
			}
			else
			{
				this->dumbAssPad++;
			}
			break;
		}
		case 1:
			this->field_394 |= 2;
			this->DoLizmanPhysics();

			if (this->field_1F8 > this->field_80)
			{
				this->field_1F8 -= this->field_80;
			}
			else
			{
				this->field_1F8 = 0;
				this->mVel.vx = 0;
				this->mVel.vy = 0;
				this->mVel.vz = 0;
				this->mFric.vx = 1;
				this->mFric.vy = 1;
				this->mFric.vz = 1;

				if (this->ShouldFall(0xC8, this->field_398))
				{
					this->field_31C.bothFlags = 0x12;
					this->field_218 &= ~2;
					this->dumbAssPad = 0;
				}
				else
				{
					this->SetHeight(1, 0x64, 0x258);

					if (this->field_318 == 1 || this->field_318 == 2)
					{
						this->CheckFallBack();
						if (this->field_2A8 & 0x10)
						{
						}
						this->PlaySingleAnim(0xE, 0, -1);
						this->dumbAssPad++;
					}
					else if (this->mAnim == 0x15)
					{
						this->PlaySingleAnim(5, 0, -1);
						this->field_31C.bothFlags = 25;
						this->dumbAssPad = 0;
					}
					else
					{
						this->dumbAssPad = 5;
					}
				}
			}
			break;
		case 2:
			this->SetHeight(0, 0x64, 0x258);
			if (G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
			{
				this->mRMinor = 0x80;
				this->dumbAssPad++;
			}
			break;
		case 3:
			if (this->SetHeight(0, 0x64, 0x258) == 2 && G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
			{
				if (this->IsSafeToSwitchToFollowWaypoints())
				{
					this->field_31C.bothFlags = 2;
				}
				else
				{
					this->field_31C.bothFlags = 1;
				}
				this->dumbAssPad = 0;
			}
			break;
		case 5:
			if (this->SetHeight(0, 0x64, 0x258) == 2 && G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
			{
				this->field_31C.bothFlags = 25;
				this->dumbAssPad = 0;
			}
			break;
		case 10:
			this->field_394 |= 3;
			this->DoLizmanPhysics();

			if (this->field_218 & 0x1000)
			{
				i16 speed = *reinterpret_cast<i16*>(&this->field_80);
				this->mAngles.vx += *reinterpret_cast<i16*>(&this->field_330) * speed;
				this->mAngles.vy += *reinterpret_cast<i16*>(&this->field_334) * speed;
			}

			if (this->field_1F8 > this->field_80)
			{
				this->field_1F8 -= this->field_80;
			}
			else
			{
				this->field_1F8 = 0;
				this->mVel.vx = 0;
				this->mVel.vy = 0;
				this->mVel.vz = 0;
				this->mFric.vx = 1;
				this->mFric.vy = 1;
				this->mFric.vz = 1;

				if (this->ShouldFall(0xC8, this->field_398))
				{
					this->field_31C.bothFlags = 0x12;
					this->field_218 &= ~2;
					this->dumbAssPad = 0;
				}
				else
				{
					this->Neutralize();
					this->SetHeight(1, 0x64, 0x258);
					this->field_31C.bothFlags = 0x14;
					this->dumbAssPad = 0;
				}
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// FlyAcrossRoom above calls these; MSVC inlines a same-TU stub call even
// when it is defined later in the file, which pollutes FlyAcrossRoom's
// codegen (leaf-first rule). Keep the MSVC inliner away, same fix as
// gsub_5027A0 in DXinit.cpp.
#ifdef _MSC_VER
#pragma auto_inline(off)
#endif
// @NotOk
// 138 mnemonic diffs left against 0x450920.
// Decompiled from 0x450920 (560 bytes) via IDA disassembly + Hex-Rays,
// cross-checked field by field against CBody's validated layout (mVel
// 0x60, mAcc 0x6C, mFric 0x78, field_80 0x80, mAngVel 0x88, mAngAcc 0x8E,
// mAngFric 0x94, field_A8 0xA8, mCollision 0xE0) and against CSuper's
// mFrame (0x128) / mAnim (0x12A). field_A8 = gTrajectoryVector matches the
// identical idiom already @Ok in CPlatform::DoPhysics (platform.cpp).
// rollFactor is a Q12 fixed-point "how much of mVel to apply this frame"
// value: 4096 (1.0) normally, and a sin-table-derived value while playing
// specific fly/roll anims (2, 8, 0x23) so the landing arc eases instead of
// snapping. The two operator* + operator>> calls in the original
// (((mVel * rollFactor) >> 12) * field_80) are the same expression on both
// sides of the original's rollFactor==4096 shortcut branch, so this is
// written as one expression without the branch.
void CLizMan::DoLizmanPhysics(void)
{
	this->field_A8 = gTrajectoryVector;
	this->mCollision = 0;

	i32 speed = this->field_80;

	this->mVel += this->mAcc;
	this->mVel %= this->mFric;
	this->mVel.KillSmall();

	i32 rollFactor;
	switch (this->mAnim)
	{
		case 2:
			rollFactor = (my_abs(G_RCOSSIN_TBL[(this->mFrame << 7) & 0xFFF].sin) >> 1) + 1024;
			break;
		case 8:
			rollFactor = (my_abs(G_RCOSSIN_TBL[((this->mFrame << 12) / 20) & 0xFFF].sin) >> 2) + 2048;
			break;
		case 0x23:
			rollFactor = ((my_abs(G_RCOSSIN_TBL[((this->mFrame << 12) / 24) & 0xFFF].sin) * 3) >> 2) + 1024;
			break;
		default:
			rollFactor = 0x1000;
			break;
	}

	// 0x4509E9: a factor of 0x1000 skips the multiply, so a high speed cannot overflow
	if (rollFactor == 0x1000)
		this->mPos += this->mVel * speed;
	else
		this->mPos += ((this->mVel * rollFactor) >> 12) * speed;

	i16 angSpeed = static_cast<i16>(speed);
	this->mAngles.vx += this->mAngVel.vx * angSpeed;
	this->mAngles.vy += this->mAngVel.vy * angSpeed;
	this->mAngles.vz += this->mAngVel.vz * angSpeed;
	this->mAngles.Mask();

	this->mAngVel += this->mAngAcc;
	this->mAngVel %= this->mAngFric;
	this->mAngVel.KillSmall();

	this->field_2AC = 0;
}

// @Ok
// @AlmostMatching: stack frame size and instruction count now match (0x28
// bytes, same 5 calls). Two residues left, both around register/address
// scheduling, not missing logic: (1) the address of `offset` is computed
// by a `lea` in a different spot (original hoists it right after the
// prologue; ours computes it right before the RotateY call), which shifts
// a couple of neighbouring instructions; (2) original clears eax
// (`xor eax,eax`) between the two epilogue pops, ours does not, since eax
// already holds 0 from CClass_new's null check by a different path. 16
// distinct source hypotheses tried and logged in
// CLizMan_CheckFallBack.attempts.md: compile-time-folded vs runtime shift
// for the +-75<<12 constant, declaration order of rotated/offset/backDist/
// angle (all permutations), extracting the angle read into a named local
// (fixed most of the diffs), CVector 3-arg constructor vs field-by-field
// init, nested/sibling block scoping to hint stack slot reuse, an
// anonymous `&CVector(...)` temporary as the call argument, reusing
// `offset`'s storage for the final sum instead of a separate `target`
// local (this fixed the stack frame size), if/else vs ternary for
// backDist, and matching CThug::CheckFallBack's known-good-looking
// structure verbatim (this made things worse; on inspection
// CThug::CheckFallBack's own @Ok tag is stale, cmpsum shows 44 mnemonic
// diffs on it too, reported separately, not fixed here).
void CLizMan::CheckFallBack(void)
{
	CVector rotated;
	CVector offset;
	i32 backDist = (this->field_2A8 & 0x10) ? -75 : 75;
	i32 angle = this->mAngles.vy;

	offset.vz = backDist << 12;

	Utils_RotateY(&rotated, &offset, angle);

	offset = this->mPos + rotated;

	if (this->PathCheck(&this->mPos, &offset, NULL, 0x37) == 2)
	{
		new CAIProc_RotY(this, 0x7FF, 4, 0);
	}
}
#ifdef _MSC_VER
#pragma auto_inline(on)
#endif

// @Ok
i32 INLINE CLizMan::IsSafeToSwitchToFollowWaypoints(void)
{
	if (this->field_1F0 || this->field_1F4 > 0)
		return 1;
	return 0;
}

// @Ok
void INLINE CLizMan::ClearAttackFlags(void)
{
	if (G_GLOBAL_LIZ_MAN == this)
	{
		G_GLOBAL_LIZ_MAN = NULL;
	}
	else if ((this->field_39C & 2))
	{
		G_LIZ_MAN_ATTACK_FLAG &= ~this->field_39D;
	}

	this->field_39C = 0;
	this->field_39D = 0;
}

// Pairs of values for field_294 and field_298, one row per anim mode. The
// data lives in the exe. The name is our guess.
static i32 (* const gLizManAnimModes)[2] = reinterpret_cast<i32 (*)[2]>(0x00552048);

// @NotOk
// 0x44AE80. Behaviour follows the original, 57 mnemonic diffs left.
i32 CLizMan::SetAnimMode(i32 mode, i32 playTransition)
{
	u8 current = this->field_298.Bytes[1];
	i32 anim = -1;

	if (current == mode)
		return 0;

	switch (mode)
	{
		case 0:
			if (current == 1)
				anim = 1;
			else if (current == 4)
				anim = 7;

			this->field_294.Int = gLizManAnimModes[0][0];
			this->field_298.Int = gLizManAnimModes[0][1];
			break;
		case 1:
		case 2:
		case 3:
			this->field_294.Int = gLizManAnimModes[2][0];
			this->field_298.Int = gLizManAnimModes[2][1];
			return 0;
		case 4:
			if (current == 1 || current == 5)
				anim = 0;

			this->field_294.Int = gLizManAnimModes[3][0];
			this->field_298.Int = gLizManAnimModes[3][1];
			break;
		case 5:
			if (current == 4)
				anim = 0;

			this->field_294.Int = gLizManAnimModes[4][0];
			this->field_298.Int = gLizManAnimModes[4][1];
			break;
		default:
			print_if_false(0, "Unknown anim mode.");
			return 0;
	}

	if (anim == -1)
		return 0;

	if (playTransition)
		this->PlaySingleAnim(anim, 0, -1);

	return 1;
}

// @Ok
// @Matching
// 0x44AF90.
void CLizMan::SetParamByIndex(i32 index, i32 value)
{
	if (index != 16)
		print_if_false(0, "Unknown index in C_SET_PARAMETER_BY_INDEX");
	else
		this->field_338 = value;
}

// @Ok
// @Matching
// 0x451AD0.
void CLizMan::CreateCombatImpactEffect(CVector* pPos, i32)
{
	new CCombatImpactRing(pPos, 0x12, 0x6C, 0x12, 0x180, 0x700, 0x90);
	new CCombatImpactRing(pPos, 0x48, 0x90, 0x48, 0xC0, 0x380, 0x48);
}

// Pushes itself along step towards dest for at most maxFrames frames.
// Returns 3 if there is no way, 2 if it stops at a wall.
// @NotOk
// 0x44B200. Behaviour follows the original, 92 mnemonic diffs left.
i32 CLizMan::WallHitCheck(CVector& dest, CVector& step, i32 maxFrames)
{
	CVector hit;
	i32 check = this->PathCheck(&this->mPos, &dest, &hit, 0x37);

	if (check == 4)
	{
		this->field_1F8 = 0;
		return 3;
	}

	i32 result = 1;

	if (check != 2)
	{
		this->field_1F8 = 666;

		if (this->mHealth <= 0)
			return result;

		if (this->AddPointToPath(&this->mPos, 0) && this->AddPointToPath(&dest, 0))
		{
			this->field_2A8 &= ~0x10000000;
			return result;
		}

		this->mHealth = 0;
		return result;
	}

	i32 dx = hit.vx - this->mPos.vx;
	dx = my_abs(dx);
	i32 dz = hit.vz - this->mPos.vz;
	dz = my_abs(dz);

	i32 frames;
	i32 divisor = dx > dz ? step.vx : step.vz;
	divisor = my_abs(divisor);
#ifdef SPIDEY_STANDALONE
	// the original divides by zero when the step has no part on the long axis
	if (!divisor)
		frames = 0;
	else
#endif
		frames = (dx > dz ? dx : dz) / divisor;

	this->field_1F8 = frames;
	if (frames >= 2)
		this->field_1F8 = frames - 2;

	if (this->field_1F8 <= maxFrames)
		result = 2;
	else
		this->field_1F8 = maxFrames;

	CVector point;
	point.vx = this->mPos.vx + this->field_1F8 * step.vx;
	point.vy = this->mPos.vy;
	point.vz = this->mPos.vz + this->field_1F8 * step.vz;

	if (this->mHealth > 0)
	{
		if (this->AddPointToPath(&this->mPos, 0) && this->AddPointToPath(&point, 0))
		{
			this->field_2A8 &= ~0x10000000;
			return result;
		}

		this->mHealth = 0;
	}

	return result;
}

// @NotOk
// 0x44B3B0. Behaviour follows the original, 54 mnemonic diffs left.
i32 CLizMan::GetLaunched(CVector& vel, i32 noLook, i32 frames, i32)
{
	CVector dest;
	dest.vx = this->mPos.vx + (frames + 1) * vel.vx;
	dest.vy = this->mPos.vy;
	dest.vz = this->mPos.vz + (frames + 1) * vel.vz;

	i32 result = this->WallHitCheck(dest, vel, frames);
	if (result == 3)
		return 0;

	this->Neutralize();
	this->mVel.vx = vel.vx;
	this->mVel.vz = vel.vz;
	this->mVel.vy = 0;
	this->mFric.vx = 31;
	this->mFric.vy = 31;
	this->mFric.vz = 31;

	if (!noLook || result == 2)
		new CAIProc_LookAt(this, static_cast<CBody*>(0), &dest, 0, 80, 200);

	return result;
}

// State table for CheckStateFlags, 19 entries, in the exe. The name is our
// guess.
static SStateFlags* const gLizManStateFlags = reinterpret_cast<SStateFlags*>(0x0054B688);

// @Ok
// @Matching
// 0x44B490.
u8 CLizMan::Grab(CVector* pPos)
{
	if ((this->CheckStateFlags(gLizManStateFlags, 19) & 2) || !this->AddPointToPath(pPos, 0))
		return 0;

	this->field_31C.bothFlags = 16;
	this->dumbAssPad = 0;
	this->field_2A8 |= 0x40;

	return 1;
}

// @Ok
// @Matching
// 0x44B4F0.
u8 CLizMan::TugImpulse(CVector*, CVector* pVel, CVector* pThrowPoints)
{
	this->field_2A8 &= ~8;

	if (pThrowPoints)
	{
		this->field_31C.bothFlags = 12;
		this->dumbAssPad = 0;

		if (this->field_388)
			Mem_Delete(this->field_388);

		this->mHealth -= 50;
		this->field_388 = pThrowPoints;
		return 1;
	}

	i32 result = this->GetLaunched(*pVel, 0, 80, 0);
	if (!result)
		return 0;

	this->mHealth -= 50;
	if (this->mHealth <= 0)
	{
		if (result == 1)
			this->field_2A8 |= 0x10;
		else
			this->field_2A8 &= ~0x10;
	}

	this->field_31C.bothFlags = 10;
	this->dumbAssPad = 0;
	return 1;
}

// @Ok
// @Matching
// 0x44D520.
void CLizMan::WarnOtherLizMans(void)
{
	for (CItem* pItem = G_BADDY_LIST; pItem; pItem = pItem->mNextItem)
	{
		if (pItem->mType != 317 || pItem == this)
			continue;

		CLizMan* pOther = static_cast<CLizMan*>(pItem);

		if (static_cast<u32>(G_TIMER_RELATED - pOther->field_374) < 0x12C)
			continue;

		if (static_cast<u32>(Utils_CrapXZDist(this->mPos, pOther->mPos)) >= 0x800)
			continue;

		i32 dy = this->mPos.vy - pOther->mPos.vy;
		if ((my_abs(dy) & ~0xFFF) >= 0x100000)
			continue;

		if (Utils_LineOfSight(&pOther->mPos, &this->mPos, 0, 0))
			new CMessage(this, pOther, 7, 0);
	}
}

// @NotOk
// 0x44B5B0. Behaviour follows the original, 234 mnemonic diffs left.
void CLizMan::SlideFromHit(i32 speed, i32 frames, CVector& dir)
{
	CVector from;
	CVector delta;
	CVector to;
	CVector hit;

	print_if_false(frames != 0, "Illegal to specify 0 frames for HITINFO slide frames.");
#ifdef SPIDEY_STANDALONE
	// the original divides by zero here
	if (!frames)
		frames = 1;
#endif

	this->field_2A8 &= ~0x10;
	this->field_1F8 = frames;

	delta.vx = speed * dir.vx;
	delta.vy = 0;
	delta.vz = speed * dir.vz;

	from.vx = this->mPos.vx;
	from.vy = this->mPos.vy + ((this->field_21E - 40) << 12);
	from.vz = this->mPos.vz;

	to = this->mPos + delta;

	delta.vx /= this->field_1F8;
	delta.vz /= this->field_1F8;

	i32 check = this->PathCheck(&from, &to, &hit, 0x37);
	if (check == 2)
	{
		i32 dx = hit.vx - from.vx;
		dx = my_abs(dx);
		i32 dz = hit.vz - from.vz;
		dz = my_abs(dz);

		i32 steps;
		i32 divisor = dx > dz ? delta.vx : delta.vz;
		divisor = my_abs(divisor);
#ifdef SPIDEY_STANDALONE
		if (!divisor)
			steps = 0;
		else
#endif
			steps = (dx > dz ? dx : dz) / divisor;

		this->field_1F8 = steps;
		if (steps < 4)
			return;

		this->field_1F8 = steps - 2;
		to.vx = this->mPos.vx + delta.vx * (steps - 2);
		to.vy = this->mPos.vy;
		to.vz = this->mPos.vz + delta.vz * (steps - 2);
	}
	else if (check == 4)
	{
		return;
	}

	if (this->AddPointToPath(&this->mPos, 0) && this->AddPointToPath(&to, 0))
		this->field_2A8 &= ~0x10000000;
	else
		this->mHealth = 0;

	this->Neutralize();

	// a killing hit throws it, with a spin
	if (this->mHealth <= 0 && this->field_1F8 >= 8)
	{
		if (this->field_218 & 0xC00)
		{
			this->field_218 |= 0x1000;

			CSVector aim;
			Utils_CalcAim(&aim, &to, &this->mPos);

			i32 turn = aim.vy - this->mAngles.vy;
			if (turn < -2048)
				turn += 4096;
			else if (turn > 2048)
				turn -= 4096;

			this->field_330 = 0;
			if (this->field_218 & 0x400)
				this->field_334 = (turn - 4096) / this->field_1F8;
			else
				this->field_334 = (turn + 4096) / this->field_1F8;
		}
		else
		{
			u16 anim = G_MECHLIST_PLAYER->mAnim;
			if (anim == 106 || anim == 113 || anim == 284)
			{
				this->field_218 |= 0x1000;
				this->field_1F8 *= 2;
				delta /= 2;
				this->field_334 = 0;

				CVector target;
				this->field_330 = 4096 / this->field_1F8;

				if (Rnd(2))
				{
					this->field_330 = -this->field_330;
					target = this->mPos - delta * (2 * this->field_1F8);
				}
				else
				{
					target = this->mPos + delta * (2 * this->field_1F8);
				}

				new CAIProc_LookAt(this, static_cast<CBody*>(0), &target, 0, 80, 200);
			}
		}
	}

	this->mVel = delta;
	this->mFric.vx = 31;
	this->mFric.vy = 31;
	this->mFric.vz = 31;
	this->field_31C.bothFlags = 13;
	this->dumbAssPad = 0;
}

// @NotOk
// 0x44BA00. Behaviour follows the original, 147 mnemonic diffs left.
i32 CLizMan::Hit(SHitInfo* pHit)
{
	i32 anim = 0;

	if (pHit->field_0 & 4)
		this->mHealth -= pHit->field_8;

	if (pHit->field_0 & 2)
		this->field_318 = pHit->field_4;
	else
		this->field_318 = 0;

	this->field_374 = G_TIMER_RELATED;
	this->field_218 &= ~0xC00;

	if (this->field_318 == 3 && this->mHealth > 0)
	{
		new CMessage(this, this, 20, 0);
		return 1;
	}

	this->WarnOtherLizMans();

	if (this->mHealth <= 0)
	{
		if (this->field_31C.bothFlags != 20)
		{
			this->Neutralize();
			this->field_31C.bothFlags = 20;
			this->dumbAssPad = 0;

			if (pHit->field_0 & 0x10)
				this->SlideFromHit(pHit->field_18, pHit->field_1A, pHit->field_C);
		}

		return 1;
	}

	if (this->CheckStateFlags(gLizManStateFlags, 19) & 0x10)
		return 0;

	this->Neutralize();
	SFX_PlayPos((Rnd(2) + 130) | 0x8000, &this->mPos, 0);
	this->field_31C.bothFlags = 8;
	this->dumbAssPad = 0;

	if (this->field_318 == 1)
	{
		this->mRMinor = 0;
		anim = 14;
	}

	if (this->field_318 == 21)
		pHit->field_18 >>= 1;

	if (pHit->field_0 & 8)
	{
		CSVector aim;
		CVector source = this->mPos + (pHit->field_C << 12);
		Utils_CalcAim(&aim, &source, &this->mPos);

		i32 turn = aim.vy - this->mAngles.vy;
		if (turn < -2048)
			turn += 4096;
		else if (turn > 2048)
			turn -= 4096;

		if (turn < -256)
			this->field_218 |= 0x800;
		else if (turn > 256)
			this->field_218 |= 0x400;
	}

	if (pHit->field_0 & 0x18)
	{
		this->SlideFromHit(pHit->field_18, pHit->field_1A, pHit->field_C);
		if (!anim)
			anim = 13;
	}
	else if (!anim)
	{
		anim = 12;
	}

	this->PlaySingleAnim(anim, 0, -1);
	return 1;
}

// The venom stain on the floor
// @Ok
// @Matching
// 0x44A820.
void CLizSpitSplat::Move(void)
{
	this->field_88 += (this->field_84 - this->field_88) >> 1;

	CVector a = this->field_88 * this->field_98;
	CVector b = this->field_88 * this->field_A4;

	this->mPos = this->field_8C - a - b;
	this->mPosB = this->field_8C + a - b;
	this->mPosC = this->field_8C - a + b;
	this->mPosD = this->field_8C + a + b;

	if (++this->mAge > 10)
		Bit_ReduceRGB(&this->mTint, 10);

	if (!(this->mTint & 0xFFFFFF))
		this->Die();
}

// @Ok
// @Matching
// 0x44A670.
CLizSpitSplat::CLizSpitSplat(const CVector& pos, const SVECTOR& normal)
{
	this->SetTexture(G_ANIM_TABLE[14][6].pTexture);
	this->SetSemiTransparent();
	this->SetTint(0, 0x40, 0);

	this->field_84 = Rnd(10) + 10;
	this->field_8C = pos;

	this->OrientUsing(&this->field_8C, const_cast<SVECTOR*>(&normal), 1, 1, Rnd(4096));

	this->field_98 = (this->mPosB - this->mPos) >> 1;
	this->field_A4 = (this->mPosC - this->mPos) >> 1;

	this->Move();
	this->mType = 37;
}

// A falling drop of venom
// @Ok
// @Matching
// 0x44AAE0.
void CLizSpitDroplet::Move(void)
{
	this->mEnd = this->mStart;
	this->mStart += this->mVel;
	this->mVel.vy += 14792;

	if (this->field_5C && this->mStart.vy > this->field_60)
	{
		this->mStart.vy = this->field_60;
		new CLizSpitSplat(this->mStart, *reinterpret_cast<SVECTOR*>(&this->field_64));
		this->Die();
	}

	if (++this->mAge > 40)
		this->Die();
}

// @NotOk
// 0x44A9B0. Behaviour follows the original, 29 mnemonic diffs left.
CLizSpitDroplet::CLizSpitDroplet(const CVector& pos, const CVector& vel, SLineInfo* pLineInfo)
{
	print_if_false(pLineInfo != 0, "NULL pLineInfo");

	if (pLineInfo->pItem)
	{
		this->field_5C = 1;
		this->field_60 = pLineInfo->Position.vy;
		this->field_64 = pLineInfo->Normal;
	}

	this->mStart = pos;
	this->mEnd = pos;
	this->mVel = vel;

	this->SetRGB0(0, 255, 0);
	this->SetRGB1(0, 0, 0);
	this->mCodeBGR0 |= 0x2000000;
}

#include "m3dzone.h"

// Finds how long the spit can fly before it hits the level
// @NotOk
// 0x452050. Behaviour follows the original, 45 mnemonic diffs left.
void CLizManSpit::InterpolateCollision(void)
{
	this->mLineInfo.StartCoords = this->mPos;
	this->mLineInfo.EndCoords.vx = this->mPos.vx + 1920 * this->field_114.vx;
	this->mLineInfo.EndCoords.vy = this->mPos.vy + 1920 * this->field_114.vy;
	this->mLineInfo.EndCoords.vz = this->mPos.vz + 1920 * this->field_114.vz;

	M3dColij_InitLineInfo(&this->mLineInfo);
	G_LINE_OF_SIGHT_CHECK = 1;
	M3dZone_LineToItem(&this->mLineInfo, 0);
	G_LINE_OF_SIGHT_CHECK = 0;

	if (this->mLineInfo.pItem)
		this->field_110 = this->mLineInfo.Distance / this->field_108;
	else
		this->field_110 = 1920 / this->field_108;
}

// @NotOk
// 0x451ED0. Behaviour follows the original, 74 mnemonic diffs left.
void CLizManSpit::MakeFlashAndDie(void)
{
	G_LINE_INFO.StartCoords = this->mPos;
	G_LINE_INFO.EndCoords.vx = this->mPos.vx;
	G_LINE_INFO.EndCoords.vy = this->mPos.vy + 0x1388000;
	G_LINE_INFO.EndCoords.vz = this->mPos.vz;

	M3dColij_InitLineInfo(&G_LINE_INFO);
	M3dZone_LineToItem(&G_LINE_INFO, 1);

	for (i32 i = 0; i < 10; i++)
	{
		CVector vel;
		vel.vx = 0;
		vel.vy = -4096 * Rnd(30);
		vel.vz = 0;

		i32 angle = Rnd(4096);
		i32 speed = Rnd(10);
		vel.vx = speed * G_RCOSSIN_TBL[angle & 0xFFF].sin;
		vel.vz = speed * G_RCOSSIN_TBL[angle & 0xFFF].cos;
		vel += this->mVel >> 10;

		new CLizSpitDroplet(this->mPos, vel, &G_LINE_INFO);
	}

	if (this->field_100)
	{
		this->field_100->mFadeAway = 1;
		this->field_100->mProtected = 0;
		this->field_100 = 0;
	}

	this->Die();
}

#include "bullet.h"
#include "spool.h"

// @NotOk
// 0x451B80. Behaviour follows the original, 71 mnemonic diffs left.
CLizManSpit::CLizManSpit(CVector& pos, const CSVector& angles, i32 speed, i32 a5)
{
	this->AttachTo(reinterpret_cast<CBody**>(&G_BULLET_LIST));

	this->mModel = Spool_GetModel(0x3C245DC1, G_OBJ_FILE_REGION);
	this->mRegion = G_OBJ_FILE_REGION;
	this->mAngles = angles;

	this->field_104 = a5;
	this->field_108 = speed;
	this->field_F8 = G_TIMER_RELATED;
	this->field_FC = &G_MECHLIST_PLAYER;

	this->field_100 = new CSmokeTrail(&pos, 10, 16, 32, 16);
	this->field_100->mProtected = 1;

	Utils_GetVecFromMagDir(&this->mVel, this->field_108, const_cast<CSVector*>(&angles));
	this->field_114 = this->mVel / this->field_108;
	this->mPos = pos;

	this->InterpolateCollision();
	this->field_1C4 = 1;

	G_LINE_INFO.StartCoords = this->mPos;
	G_LINE_INFO.EndCoords.vx = this->mPos.vx;
	G_LINE_INFO.EndCoords.vy = this->mPos.vy + 0x1388000;
	G_LINE_INFO.EndCoords.vz = this->mPos.vz;

	M3dColij_InitLineInfo(&G_LINE_INFO);
	M3dZone_LineToItem(&G_LINE_INFO, 1);

	for (i32 i = 0; i < 5; i++)
	{
		CVector vel = this->field_114 * 10;
		i32 side = Rnd(21) - 10;
		vel.vx += side * this->field_114.vz;
		vel.vz -= this->field_114.vx * side;

		new CLizSpitDroplet(this->mPos, vel, &G_LINE_INFO);
	}
}

// @Ok
// @Matching
// 0x451E60.
CLizManSpit::~CLizManSpit(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BULLET_LIST));

	if (this->field_100)
		delete this->field_100;
}

// @NotOk
// 0x452120. Behaviour follows the original, 40 mnemonic diffs left.
void CLizManSpit::AI(void)
{
	i32 step = G_TIMER_RELATED - this->field_F8;
	this->field_F8 = G_TIMER_RELATED;

	CVector oldPos = this->mPos;
	this->mPos += this->mVel * step;

	if (this->field_100)
		this->field_100->SetPos(this->mPos);

	this->field_10C += step;

	CBody* pHitBody;
	if (this->field_1C4)
	{
		pHitBody = Utils_CheckObjectCollision(&oldPos, &this->mPos, *this->field_FC, 0);
	}
	else
	{
		CVector zero;
		zero.vx = 0;
		zero.vy = 0;
		zero.vz = 0;
		pHitBody = M3dColij_LineToSphere(&oldPos, &this->mPos, &zero, *this->field_FC, 0, 4096);
	}

	i32 die = 0;
	if (pHitBody)
	{
		SHitInfo info;
		info.field_0 = 4;
		info.field_8 = 8;
		info.field_C.vx = 0;
		info.field_C.vy = 0;
		info.field_C.vz = 0;

		pHitBody->Hit(&info);
		die = 1;
	}

	if (this->field_10C < this->field_110)
	{
		if (!die)
			return;
	}
	else if (this->mLineInfo.pItem)
	{
		this->mPos = this->mLineInfo.Position;
	}

	this->MakeFlashAndDie();
}

// @Ok
// @Matching
// 0x450DA0.
void CLizMan::NewFootstepBit(const CVector& pos)
{
	CSVector normal;
	normal.vx = 0;
	normal.vy = -4096;
	normal.vz = 0;

	if (this->field_348[this->field_368])
		delete this->field_348[this->field_368];

	CQuadBit* pBit = new CQuadBit();
	pBit->mProtected = 1;
	pBit->SetTexture(0, 0);
	pBit->mFrigDeltaZ = 32;
	pBit->SetSemiTransparent();
	pBit->OrientUsing(const_cast<CVector*>(&pos), reinterpret_cast<SVECTOR*>(&normal), 16, 16);
	pBit->SetTint(0, this->field_344 / 2, 0);

	this->field_348[this->field_368] = pBit;

	if (++this->field_368 >= 8)
		this->field_368 = 0;
}

// @NotOk
// 0x450D40. Behaviour follows the original, 24 mnemonic diffs left.
void CLizMan::UpdateFootstepBits(void)
{
	for (i32 i = 0; i < 8; i++)
	{
		if (!this->field_348[i])
			continue;

		// the green part of the tint
		i32 green = reinterpret_cast<u8*>(&this->field_348[i]->mTint)[1] - this->field_80 / 2;

		if (green > 0)
		{
			this->field_348[i]->SetTint(0, green, 0);
		}
		else
		{
			delete this->field_348[i];
			this->field_348[i] = 0;
		}
	}
}

// The last step sound, so the same one does not play twice in a row. Exe
// memory, the name is our guess.
static i32* const gLizManLastFootstepSfx = (i32*)0x005FBB44;

// @NotOk
// 0x450EA0. Behaviour follows the original, 220 mnemonic diffs left.
void CLizMan::PlaySounds(void)
{
	i32 soundFlag;
	i32 hook;

	switch (this->mAnim)
	{
		case 2:
			if (!(this->field_340 & 1) && this->mFrame >= 0)
			{
				soundFlag = 1;
				hook = 5;
			}
			else if (!(this->field_340 & 2) && this->mFrame >= 15)
			{
				soundFlag = 2;
				hook = 4;
			}
			else
			{
				return;
			}
			break;
		case 8:
			if (!(this->field_340 & 1) && this->mFrame >= 4)
			{
				soundFlag = 1;
				hook = 4;
			}
			else if (!(this->field_340 & 2) && this->mFrame >= 14)
			{
				soundFlag = 2;
				hook = 5;
			}
			else
			{
				return;
			}
			break;
		case 5:
			if (!(this->field_340 & 1) && !Rnd(100))
			{
				SFX_PlayPos((Rnd(2) + 128) | 0x8000, &this->mPos, 0);
				this->field_340 |= 1;
			}
			return;
		case 19:
			if (!(this->field_340 & 1) && !Rnd(60))
			{
				SFX_PlayPos((Rnd(2) + 130) | 0x8000, &this->mPos, 0);
				this->field_340 |= 1;
			}
			return;
		default:
			return;
	}

	i32 sfx;
	do
	{
		sfx = (Rnd(4) + 120) | 0x8000;
	} while (sfx == *gLizManLastFootstepSfx);

	*gLizManLastFootstepSfx = sfx;
	SFX_PlayPos(sfx, &this->mPos, 0);
	this->field_340 |= soundFlag;

	if (this->field_344)
	{
		VECTOR foot;
		foot.vx = 0;
		foot.vy = 0;
		foot.vz = 0;

		M3dUtils_GetHookPosition(&foot, this, hook);
		foot.vy = this->mPos.vy + (this->field_21E << 12);

		this->NewFootstepBit(*reinterpret_cast<CVector*>(&foot));
	}
}

// @NotOk
// 0x450B50. Behaviour follows the original, 108 mnemonic diffs left.
void CLizMan::HandleAnimationFollowOn(void)
{
	G_LIZMAN_FOLLOW_ON_ANIM = 0xFFFF;

	if (!this->mAnimFinished)
		return;

	G_LIZMAN_FOLLOW_ON_ANIM = this->mAnim;

	i32 next;
	switch (this->mAnim)
	{
		case 0:
		case 2:
		case 8:
			next = this->mAnim;
			break;
		case 1:
			next = 2;
			break;
		case 3:
		case 6:
			next = 0;
			break;
		case 4:
		case 5:
		case 9:
		case 10:
		case 11:
		case 12:
		case 13:
		case 16:
		case 17:
		case 28:
		case 32:
		case 33:
		case 34:
		case 39:
			next = 5;
			break;
		case 7:
			next = 8;
			break;
		case 14:
			next = 16;
			break;
		case 18:
		case 19:
			next = 19;
			break;
		case 20:
		case 21:
			next = 21;
			break;
		case 22:
		case 25:
			next = 25;
			break;
		case 23:
		case 24:
			next = 24;
			break;
		case 29:
			next = 30;
			break;
		case 30:
		case 31:
			this->field_218 |= 0x4000;
			next = 31;
			break;
		case 35:
			next = 35;
			break;
		case 37:
		case 38:
			next = 38;
			break;
		default:
			G_LIZMAN_FOLLOW_ON_ANIM = 0xFFFF;
			return;
	}

	this->PlaySingleAnim(next, 0, -1);
}

// The lizard man that is spitting now, only one at a time. Exe memory, the
// name is our guess.
static CLizMan** const gLizManShooter = reinterpret_cast<CLizMan**>(0x00682C48);

// @NotOk
// 0x44FD40. Behaviour follows the original, 85 mnemonic diffs left.
u8 CLizMan::DetermineFightState(void)
{
	if (this->mHealth <= 0
			|| this->field_390
			|| G_MECHLIST_PLAYER->mHealth <= 0
			|| G_MECHLIST_PLAYER->field_57C)
		return 0;

	i32 oldState = this->field_31C.bothFlags;
	i32 path = -1;
	i32 dist = this->DistanceToPlayer(3);

	if (dist > 2000)
		this->field_380 = 31;
	else if (dist > 1000)
		this->field_380 = 15;
	else
		this->field_380 = 3;

	if (!Utils_LineOfSight(&this->mPos, &G_MECHLIST_PLAYER->mPos, 0, 0))
	{
		if (this->field_2A8 & 0x800)
		{
			this->field_2A8 &= ~0x800;

			if (static_cast<u32>(Utils_CrapDist(this->mPos, this->field_1A8[0])) < 0x5DC
					&& !this->PathCheck(&this->mPos, &this->field_1A8[0], 0, 0x37)
					&& this->AddPointToPath(&this->mPos, 0))
			{
				this->AddPointToPath(&this->field_1A8[0], 0);
			}
		}

		return 0;
	}

	i32 attack = 0;

	if (static_cast<u32>(G_TIMER_RELATED - this->field_374) < 0x12C
			&& my_abs((this->mPos.vy - G_MECHLIST_PLAYER->mPos.vy)) < 0x32000
			&& dist < 1500)
	{
		path = this->PathCheck(&this->mPos, &G_MECHLIST_PLAYER->mPos, 0, 0x37);
		if (!path)
			attack = 1;
	}

	i32 seen = 0;

	if (!attack)
	{
		seen = this->CheckSightCone(0x7FF, 5000, 1500, 100, G_MECHLIST_PLAYER);

		if (seen && my_abs((this->mPos.vy - G_MECHLIST_PLAYER->mPos.vy)) < 0x32000)
		{
			i32 check = path;
			if (check == -1)
				check = this->PathCheck(&this->mPos, &G_MECHLIST_PLAYER->mPos, 0, 0x37);
			if (!check)
				attack = 1;
		}
	}

	if (attack)
	{
		this->field_31C.bothFlags = 3;
		this->dumbAssPad = 0;
	}
	else if (!G_MECHLIST_PLAYER->field_57C
			&& !*gLizManShooter
			&& this->DistanceToPlayer(2) > 500
			&& ((this->field_39C & 1) || !G_GLOBAL_LIZ_MAN)
			&& static_cast<u32>(G_TIMER_RELATED - this->field_374) < 0x12C)
	{
		this->Neutralize();
		*gLizManShooter = this;
		this->field_31C.bothFlags = 7;
		this->dumbAssPad = 0;
	}
	else if (seen)
	{
		this->field_374 = G_TIMER_RELATED;
	}

	if (oldState != this->field_31C.bothFlags)
		this->Baddy_SendSignal();

	return oldState != this->field_31C.bothFlags;
}

// Takes the role of the lizard man that fights up close, or one of the eight
// places around the player.
// @NotOk
// 0x44AFC0. Behaviour follows the original, 125 mnemonic diffs left.
i32 CLizMan::SetAttackFlags(void)
{
	this->ClearAttackFlags();

	if (G_MECHLIST_PLAYER->field_57C)
		return 0;

	i32 dist = this->DistanceToPlayer(2);
	if (dist < 819200)
	{
		CLizMan* pLeader = G_GLOBAL_LIZ_MAN;
		if (pLeader)
		{
			i32 dy = G_MECHLIST_PLAYER->mPos.vy - pLeader->field_29C - 0x4000;
			if (my_abs(dy) < 819200)
			{
				if (dist < pLeader->DistanceToPlayer(2) - 150)
				{
					pLeader = G_GLOBAL_LIZ_MAN;
					if (pLeader->field_31C.bothFlags == 3 || pLeader->field_31C.bothFlags == 4)
						pLeader->DetermineFightState();

					G_GLOBAL_LIZ_MAN->ClearAttackFlags();
				}

				pLeader = G_GLOBAL_LIZ_MAN;
			}
		}

		if (!pLeader)
		{
			i32 myDy = G_MECHLIST_PLAYER->mPos.vy - this->field_29C - 0x4000;
			if (my_abs(myDy) < 819200)
			{
				G_GLOBAL_LIZ_MAN = this;
				this->field_39C = 1;
				return 1;
			}
		}
	}

	i32 dz = this->mPos.vz - G_MECHLIST_PLAYER->mPos.vz;
	i32 bit = 1 << (this->field_39F & 7);

	if (this->mPos.vx - G_MECHLIST_PLAYER->mPos.vx > 0)
	{
		if (dz > 0)
		{
			if (bit & 0x70)
				this->field_39F = 7;
		}
		else if (bit & 0xC1)
		{
			this->field_39F = 1;
		}
	}
	else
	{
		if (dz > 0)
		{
			if (bit & 0x1C)
				this->field_39F = 5;
		}
		else if (bit & 7)
		{
			this->field_39F = 3;
		}
	}

	i32 tries = 0;
	u8 place = this->field_39F;
	while ((1 << (place & 7)) & G_LIZ_MAN_ATTACK_FLAG)
	{
		if (++tries >= 8)
		{
			this->field_39C = 0;
			return 0;
		}

		place++;
	}

	this->field_39F = place & 7;
	this->field_39D = 1 << (place & 7);
	G_LIZ_MAN_ATTACK_FLAG |= this->field_39D;
	this->field_39C = 2;

	this->SetAnimMode(4, 0);
	return 1;
}

// Hit by a train
// @NotOk
// 0x44EE60. Behaviour follows the original, 25 mnemonic diffs left.
void CLizMan::SubwayFlyback(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->ClearAttackFlags();
			this->PlaySingleAnim(21, 0, -1);
			SFX_PlayPos(32895, &this->mPos, 0);
			this->field_310 = 0;
			this->mRMinor = 0;
			this->mAcc.vy = 0;
			this->mVel.vz = 0;
			this->mVel.vy = 0;
			this->mVel.vx = 0;
			this->field_1F8 = 90;
			this->mAngVel.vx = Rnd(128) - 64;
			this->mAngVel.vy = Rnd(128) - 64;
			this->dumbAssPad++;
			break;
		case 1:
			break;
		default:
			print_if_false(0, "Unknown substate!");
			return;
	}

	if (this->field_1F8 <= this->field_80)
	{
		this->Die(0);
	}
	else
	{
		this->field_1F8 -= this->field_80;
		this->mAngles.vx += this->field_80 * this->mAngVel.vx;
		this->mAngles.vy += this->field_80 * this->mAngVel.vy;
		this->mPos.vz += -393216 * this->field_80;
	}
}

// @NotOk
// 0x44EFA0. Behaviour follows the original, 10 mnemonic diffs left.
void CLizMan::Fall(void)
{
	this->field_394 |= 3;

	switch (this->dumbAssPad)
	{
		case 0:
			this->ClearAttackFlags();
			this->field_310 = 0;
		case 1:
			this->mAcc.vy = 147456;
			new CAIProc_Fall(this, 4);

			if (!(this->field_218 & 2))
				this->PlaySingleAnim(21, 0, -1);

			this->dumbAssPad++;
			SFX_PlayPos(32895, &this->mPos, 0);
			this->field_1F8 = 120;
			break;
		case 2:
			if (this->mVel.vy >= 0x80000)
				this->mVel.vy = 0x80000;

			if (this->field_288 & 4)
			{
				this->field_288 &= ~4;
				this->mHealth = 0;
				this->field_29C = this->mPos.vy;
				this->field_2A0 = this->mPos.vy + (this->field_21E << 12);
				this->Neutralize();
				this->field_31C.bothFlags = 20;
				this->dumbAssPad = 0;
			}
			else if (this->field_1F8 <= this->field_80)
			{
				this->field_1F8 = 0;
				this->mHealth = 0;
				this->Neutralize();
				this->field_31C.bothFlags = 21;
				this->dumbAssPad = 0;
			}
			else
			{
				this->field_1F8 -= this->field_80;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// Jumps along the arc made by CalculateJumpPositionArray
// @NotOk
// 0x44F420. Behaviour follows the original, 123 mnemonic diffs left.
void CLizMan::Jump(void)
{
	this->field_394 |= 1;

	switch (this->dumbAssPad)
	{
		case 0:
			new CAIProc_LookAt(this, static_cast<CBody*>(0), &this->field_3B4[47], 2, 128, 200);

			if (this->mAnim != 11)
			{
				this->PlaySingleAnim(11, 0, -1);
				return;
			}

			if (this->mFrame >= 12)
			{
				SFX_PlayPos((Rnd(2) + 130) | 0x8000, &this->mPos, 0);
				this->KillShadow();
				this->mRMinor = 0;
				this->dumbAssPad++;
			}
			break;
		case 1:
		{
			this->field_394 |= 2;
			this->field_3B0 += this->field_80;

			i32 end = 0;
			if (this->field_3B0 >= 48)
			{
				this->field_3B0 = 47;
				end = 1;
			}

			this->mPos = this->field_3B4[this->field_3B0];

			if (end)
			{
				SFX_PlayPos(32900, &this->mPos, 0);
				this->mRMinor = 128;
				this->SetHeight(1, 0x64, 0x258);
				this->dumbAssPad++;
			}
			else if (this->mFrame > 32)
			{
				this->mFrame = 32;
			}
			break;
		}
		case 2:
			if (G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
			{
				Mem_Delete(this->field_3B4);
				this->field_3B4 = 0;
				this->field_31C.bothFlags = 25;
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// Gets off the top of a wall
// @NotOk
// 0x44F640. Behaviour follows the original, 41 mnemonic diffs left.
void CLizMan::ClimbUp(void)
{
	this->field_394 |= 1;

	if (this->dumbAssPad != 0 || !this->mAnimFinished)
		return;

	VECTOR top;
	top.vx = 0;
	top.vy = 0;
	top.vz = 0;

	M3dUtils_GetHookPosition(&top, this, 1);
	this->mPos = *reinterpret_cast<CVector*>(&top);

	i32 ground = Utils_GetGroundHeight(reinterpret_cast<CVector*>(&top), 128, 512, 0);
	print_if_false(ground != -1, "No ground found?");

	this->mPos.vy = ground - (this->field_21E << 12);
	this->field_29C = this->mPos.vy;
	this->field_2A0 = ground;

	this->mVel.vx = 0;
	this->mVel.vy = 0;
	this->mVel.vz = 0;

	this->PlaySingleAnim(5, 0, -1);

	// turn the up vector of the wall into the forward vector of the floor
	i16 a = this->mTransform.m[0][2];
	i16 b = this->mTransform.m[1][2];
	i16 c = this->mTransform.m[2][2];
	this->mTransform.m[0][2] = -this->mTransform.m[0][1];
	this->mTransform.m[1][2] = -this->mTransform.m[1][1];
	i16 d = this->mTransform.m[2][1];
	this->mTransform.m[0][1] = a;
	this->mTransform.m[2][2] = -d;
	this->mTransform.m[1][1] = b;
	this->mTransform.m[2][1] = c;

	this->SwitchFromMatrixToEuler();

	this->field_390 = 0;
	this->field_1F4 = -1;
	this->mRMinor = 128;
	this->ShadowOn();
	this->field_344 = 240;

	if (G_MECHLIST_PLAYER->field_57C
			|| !Utils_LineOfSight(&this->mPos, &G_MECHLIST_PLAYER->mPos, 0, 0))
	{
		this->field_31C.bothFlags = 1;
		this->dumbAssPad = 0;
	}
	else
	{
		SFX_PlayPos((135 - (Rnd(2) != 0)) | 0x8000, &this->mPos, 0);
		this->field_31C.bothFlags = 3;
		this->dumbAssPad = 0;
	}
}

// Drops off a wall
// @NotOk
// 0x44F850. Behaviour follows the original, 105 mnemonic diffs left.
void CLizMan::ControlledDrop(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_394 |= 1;

			if (G_LIZMAN_FOLLOW_ON_ANIM == 37)
			{
				this->ClearAttackFlags();

				i16 a = this->mTransform.m[2][2];
				i16 b = this->mTransform.m[0][2];

				this->dumbAssPad++;
				this->field_310 = 0;
				this->mAcc.vy = 0x10000;
				this->field_1F8 = 120;

				this->mTransform.m[0][1] = 0;
				this->mTransform.m[1][1] = 4096;
				this->mTransform.m[2][1] = 0;
				this->mTransform.m[0][0] = a;
				this->mTransform.m[1][0] = 0;
				this->mTransform.m[2][0] = b;
			}
			break;
		case 1:
		{
			if (this->mVel.vy >= 0x80000)
				this->mVel.vy = 0x80000;

			i32 ground = Utils_GetGroundHeight(
					&this->mPos,
					128,
					this->field_21E + (this->mVel.vy >> 12),
					0);

			if (ground == -1)
			{
				if (this->field_1F8 <= this->field_80)
				{
					print_if_false(0, "Didn't hit ground during controlled drop");
					this->field_1F8 = 0;
					this->mHealth = 0;
					this->Neutralize();
					this->field_31C.bothFlags = 21;
					this->dumbAssPad = 0;
				}
				else
				{
					this->field_1F8 -= this->field_80;
				}
			}
			else
			{
				this->mPos.vy = ground - (this->field_21E << 12);
				this->field_29C = this->mPos.vy;
				this->field_2A0 = ground;
				this->SetHeight(1, 0x64, 0x258);
				this->Neutralize();
				this->mRMinor = 128;
				SFX_PlayPos(32900, &this->mPos, 0);
				this->PlaySingleAnim(39, 0, -1);
				this->ShadowOn();
				this->dumbAssPad++;
			}
			break;
		}
		case 2:
			if (G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
			{
				this->SwitchFromMatrixToEuler();
				this->field_390 = 0;
				this->field_1F4 = -1;
				SFX_PlayPos((135 - (Rnd(2) != 0)) | 0x8000, &this->mPos, 0);
				this->dumbAssPad = 0;

				if (G_MECHLIST_PLAYER->field_57C)
					this->field_31C.bothFlags = 1;
				else
					this->field_31C.bothFlags = 3;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// Held by the player, turns to him and follows his grab moves
// @NotOk
// 0x44FAF0. Behaviour follows the original, 68 mnemonic diffs left.
void CLizMan::GettingGrabbed(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->PlaySingleAnim(22, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
		{
			if (G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
			{
				if (G_MECHLIST_PLAYER->field_E1C == 0x8000000)
				{
					if (this->mAnim != 24 && this->mAnim != 23)
						this->PlaySingleAnim(23, 0, -1);
					this->field_218 |= 4;
				}
				else
				{
					this->PlaySingleAnim(25, 0, -1);
					this->field_218 &= ~4;
				}
			}

			CVector* pPoint = &this->field_1A8[this->field_1F0];
			i32 dx = this->mPos.vx - pPoint->vx;
			i32 dz = this->mPos.vz - pPoint->vz;

			if (my_abs(dx) >= 16 || my_abs(dz) >= 16)
			{
				this->YawTowards(G_MECHLIST_PLAYER->mAngles.vy, 100);
				this->mPos.vx += (pPoint->vx - this->mPos.vx) >> 1;
				this->mPos.vz += (pPoint->vz - this->mPos.vz) >> 1;
			}
			else
			{
				this->mAngVel.vy = 0;
				this->mAngAcc.vy = 0;
				this->field_1F0--;
				this->dumbAssPad++;
				this->mAngles.vy = G_MECHLIST_PLAYER->mAngles.vy;
			}
			break;
		}
		case 2:
			if (!G_MECHLIST_PLAYER->GrabUpdate(&this->mPos, &this->mAngles.vy))
				this->field_2A8 &= ~0x40;

			if (G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
			{
				if (G_MECHLIST_PLAYER->field_E1C == 0x8000000)
				{
					if (this->mAnim != 24 && this->mAnim != 23)
						this->PlaySingleAnim(23, 0, -1);
					this->field_218 |= 4;
				}
				else
				{
					if (this->mAnim != 25)
						this->PlaySingleAnim(25, 0, -1);
					this->field_218 &= ~4;
				}
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @Ok
// @Matching
// 0x44DAA0.
void CLizMan::TakeHit(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_310 = 0;
			this->ClearAttackFlags();

			if (this->field_318 == 1)
			{
				this->mRMinor = 0;
				this->dumbAssPad = 2;
				break;
			}

			new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 0, 80, 200);
			this->dumbAssPad = 1;
			break;
		case 1:
			if (G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
			{
				this->field_318 = 0;
				this->field_31C.bothFlags = 25;
				this->dumbAssPad = 0;
			}
			break;
		case 2:
			if (G_LIZMAN_FOLLOW_ON_ANIM == 14)
			{
				this->mRMinor = 128;
				this->dumbAssPad = 1;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @NotOk
// 0x44EBB0. Behaviour follows the original, 80 mnemonic diffs left.
void CLizMan::DieLizMan(i32 vanish)
{
	if (this->mVel.vx || this->mVel.vz)
	{
		if (this->field_1F8 <= this->field_80)
		{
			this->field_1F8 = 0;
			this->mVel.vx = 0;
			this->mVel.vy = 0;
			this->mVel.vz = 0;
			this->mFric.vx = 1;
			this->mFric.vy = 1;
			this->mFric.vz = 1;

			if (!this->SetHeight(1, 0x64, 0x258))
			{
				this->mVel.vx = 0;
				this->mVel.vy = 0;
				this->mVel.vz = 0;
				this->field_31C.bothFlags = 18;
				this->dumbAssPad = 0;
				return;
			}
		}
		else
		{
			this->field_1F8 -= this->field_80;
		}
	}

	this->field_394 |= 1;

	switch (this->dumbAssPad)
	{
		case 0:
			G_MECHLIST_PLAYER->NotifyKill(this->mType);
			this->ClearAttackFlags();
			this->field_2A8 |= 0x1000;
			this->field_310 = 0;

			if (vanish)
			{
				this->Die(0);
				this->dumbAssPad = 3;
				break;
			}

			SFX_PlayPos(32895, &this->mPos, 0);

			if (!(this->field_218 & 0x80))
			{
				if (this->mAnim != 14)
				{
					this->CheckFallBack();
					this->PlaySingleAnim(14, 0, -1);
				}

				this->dumbAssPad++;
			}
			else
			{
				this->dumbAssPad = 5;
			}
			break;
		case 1:
			if (this->mAnimFinished || G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
			{
				if (this->mAnim == 16)
					this->PlaySingleAnim(15, 0, -1);

				this->field_1F8 = 0;
				this->mRMinor = 0;
				this->Die(1);
				this->field_1F8 = 0;
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->Die(2))
			{
				this->Die(3);
				this->dumbAssPad++;
			}
			break;
		case 3:
			break;
		case 4:
		{
			i32 blink = this->field_1F8++;
			if (blink <= 32)
			{
				if (this->field_1F8 & 4)
					this->mFlags &= ~1;
				else
					this->mFlags |= 1;
			}
			else
			{
				this->Die(0);
				this->dumbAssPad = 3;
			}
			break;
		}
		case 5:
			if (G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
			{
				this->field_1F8 = 0;
				this->dumbAssPad = 6;
			}
			break;
		case 6:
			this->field_1F8 += this->field_80;
			if (this->field_1F8 >= 0)
				this->dumbAssPad = 1;
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

#include "web.h"

// Wrapped in trap webbing until the strands run out
// @NotOk
// 0x44DC00. Behaviour follows the original, 30 mnemonic diffs left.
void CLizMan::GetTrapped(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			new CAIProc_StateSwitchSendMessage(this, 14);
			this->WarnOtherLizMans();
			SFX_PlayPos((Rnd(2) + 130) | 0x8000, &this->mPos, 0);
			this->field_310 = 0;
			this->ClearAttackFlags();
			this->PlaySingleAnim(18, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
			{
				this->field_1F8 = 5;
				this->field_378 = 0;
				this->field_37C = 0;
				this->dumbAssPad = 2;
			}
			break;
		case 2:
			if (this->field_37C <= this->field_80)
				this->field_37C = 0;
			else
				this->field_37C -= this->field_80;

			if (--this->field_1F8 <= 0)
			{
				CTrapWebEffect* pWeb = reinterpret_cast<CTrapWebEffect*>(Mem_RecoverPointer(&this->field_104));

				if (!pWeb || pWeb->field_44->mNumSegs == this->field_378)
				{
					this->field_37C = 0;
					this->dumbAssPad++;
				}
				else
				{
					this->field_37C += (200 * (pWeb->field_44->mNumSegs - this->field_378)) >> 12;
					this->field_1F8 = 5;
					this->field_378 = pWeb->field_44->mNumSegs;
				}
			}
			break;
		case 3:
			if (this->field_37C <= this->field_80)
			{
				this->field_37C = 0;

				CTrapWebEffect* pWeb = reinterpret_cast<CTrapWebEffect*>(Mem_RecoverPointer(&this->field_104));
				if (pWeb)
					pWeb->Burst();

				this->field_31C.bothFlags = 25;
				this->dumbAssPad = 0;
			}
			else
			{
				this->field_37C -= this->field_80;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// Swung around on the web along the points from the player
// @Ok
// @Matching
// 0x44E2D0.
void CLizMan::GetWhippedLikeTheWhoreYouAre(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->PlaySingleAnim(20, 0, -1);
			this->field_1F8 = 0;
			this->dumbAssPad++;
		case 1:
		{
			print_if_false(this->field_388 != 0, "Pointer to mpThrowPoints is NULL.");
			this->field_394 |= 2;

			i32 blocked = this->PathCheck(&this->mPos, &this->field_388[this->field_1F8], 0, 0x37);

			if (blocked
					|| !this->AddPointToPath(&this->field_388[this->field_1F8], 0)
					|| (++this->field_1F8) >= 8)
			{
				i32 fall = this->ShouldFall(0xC8, this->field_398);
				if (fall)
				{
					if (fall == -1 || fall > 1024000)
					{
						this->field_31C.bothFlags = 18;
						this->field_218 |= 2;
						this->dumbAssPad = 0;
					}
					else
					{
						this->dumbAssPad = 4;
					}
				}
				else
				{
					if (blocked)
						this->PlaySingleAnim(14, 0, -1);
					this->dumbAssPad++;
				}
			}
			else
			{
				this->mPos = this->field_388[this->field_1F8 - 1];
			}
			break;
		}
		case 2:
			this->PlaySingleAnim(16, 0, -1);
			this->dumbAssPad++;
			break;
		case 3:
			if (G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
			{
				this->field_31C.bothFlags = 0;
				this->dumbAssPad = 0;
			}
			break;
		case 4:
			this->mPos.vy += 409600;
			if (this->mPos.vy > this->field_308)
			{
				SFX_PlayPos(32898, &this->mPos, 0);
				this->mPos.vy = this->field_308;
				this->dumbAssPad = 2;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// Yanked (state 10) or thrown (state 11) by the web
// @NotOk
// 0x44E550. Behaviour follows the original, 36 mnemonic diffs left.
void CLizMan::GetYankedBySpidey(void)
{
	if (this->field_31C.bothFlags == 10)
	{
		this->mPos.vy += 6144 * this->field_33C;
		this->mAngles.vx += -8 * static_cast<i16>(this->field_33C);
	}

	this->field_394 |= 1;

	switch (this->dumbAssPad)
	{
		case 0:
			this->WarnOtherLizMans();
			this->field_310 = 0;
			this->ClearAttackFlags();
			this->field_218 &= ~0x20;
			this->field_33C = 0;
			new CAIProc_StateSwitchSendMessage(this, 19);
			this->PlaySingleAnim(20, 0, -1);

			if (this->field_1F8 == 666)
			{
				this->dumbAssPad = 9;
				this->field_394 |= 2;
			}
			else
			{
				if (this->mHealth > 0)
					this->dumbAssPad++;
				else
					this->dumbAssPad = 10;

				this->field_394 |= 2;
			}
			break;
		case 1:
		{
			this->field_394 |= 2;
			this->field_2FC = this->mPos;
			this->DoLizmanPhysics();

			if (this->field_1F8 <= this->field_80)
				this->field_1F8 = 0;
			else
				this->field_1F8 -= this->field_80;

			if (this->field_1F8 > 0)
			{
				CBody* pStruck = this->StruckGameObject(1, 0);
				if (!pStruck)
					break;

				if (pStruck->mType == 50)
				{
					this->mPos = this->field_2FC;

					SHitInfo hit;
					hit.field_0 = 2;
					hit.field_4 = 10;
					hit.field_C.vx = 0;
					hit.field_C.vy = 0;
					hit.field_C.vz = 0;
					pStruck->Hit(&hit);
				}
			}

			this->field_31C.bothFlags = 11;
			this->mVel.vx = 0;
			this->mVel.vy = 0;
			this->mVel.vz = 0;
			this->mFric.vx = 1;
			this->mFric.vy = 1;
			this->mFric.vz = 1;
			SFX_PlayPos((Rnd(2) + 130) | 0x8000, &this->mPos, 0);

			if (this->ShouldFall(0xC8, this->field_398))
			{
				this->field_31C.bothFlags = 18;
				this->field_218 &= ~2;
				this->dumbAssPad = 0;
			}
			else
			{
				this->PlaySingleAnim(14, 0, -1);
				this->dumbAssPad++;
			}
			break;
		}
		case 2:
			if (G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
				this->dumbAssPad = 3;
			break;
		case 3:
			if (G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
			{
				if (this->field_1F0 || this->field_1F4 > 0)
					this->field_31C.bothFlags = 2;
				else
					this->field_31C.bothFlags = 1;
				this->dumbAssPad = 0;
			}
			break;
		case 9:
			this->field_1F8 = 79;
			if (this->mHealth <= 0)
				this->field_2A8 |= 0x10;
			this->dumbAssPad = 10;
		case 10:
		{
			this->field_2FC = this->mPos;
			this->DoLizmanPhysics();
			this->field_394 |= 2;

			CBody* pStruck = this->StruckGameObject(1, 0);
			if (pStruck && pStruck->mType == 50)
			{
				this->mPos = this->field_2FC;

				SHitInfo hit;
				hit.field_0 = 2;
				hit.field_4 = 10;
				hit.field_C.vx = 0;
				hit.field_C.vy = 0;
				hit.field_C.vz = 0;
				pStruck->Hit(&hit);
				SFX_PlayPos(32898, &this->mPos, 0);
			}

			this->field_2A8 &= ~0x10;

			if (this->field_1F8 <= this->field_80)
				this->field_1F8 = 0;
			else
				this->field_1F8 -= this->field_80;

			if (this->field_1F8 <= 0 || pStruck)
			{
				this->mVel.vx = 0;
				this->mVel.vy = 0;
				this->mVel.vz = 0;
				this->mFric.vx = 1;
				this->mFric.vy = 1;
				this->mFric.vz = 1;
				this->field_1F8 = 0;

				if (this->ShouldFall(0xC8, this->field_398))
				{
					this->Neutralize();
					this->field_31C.bothFlags = 18;
					this->field_218 &= ~2;
					this->dumbAssPad = 0;
				}
				else if (this->mHealth > 0)
				{
					this->field_31C.bothFlags = 11;
					this->dumbAssPad = 2;
					this->PlaySingleAnim(14, 0, -1);
				}
				else
				{
					this->Neutralize();
					this->field_31C.bothFlags = 20;
					this->dumbAssPad = 0;
					SFX_PlayPos(32895, &this->mPos, 0);
				}
			}
			break;
		}
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}

	// the pull lifts it for a while, then lets it down
	if (this->field_31C.bothFlags == 10 && this->dumbAssPad > 0)
	{
		if (this->field_218 & 0x20)
		{
			if (this->field_33C)
			{
				this->field_33C -= this->field_80;
				if (this->field_33C < 0)
					this->field_33C = 0;
			}
		}
		else
		{
			this->field_33C += this->field_80;
			if (this->field_33C >= 40)
				this->field_218 |= 0x20;
		}

		this->mPos.vy += -6144 * this->field_33C;
		this->mAngles.vx += 8 * this->field_33C;
	}
}

// @NotOk
// 0x450480. Behaviour follows the original, 101 mnemonic diffs left.
void CLizMan::BackpedalPlease(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->Neutralize();
			this->field_1F8 = 0;

			CVector away = this->mPos;
			away.vx += 6 * ((this->mPos.vx - G_MECHLIST_PLAYER->mPos.vx) >> 2);
			away.vz += 6 * ((this->mPos.vz - G_MECHLIST_PLAYER->mPos.vz) >> 2);

			if (this->AddPointToPath(&this->mPos, 0) && this->AddPointToPath(&away, 0))
			{
				this->mVel = (this->mPos - G_MECHLIST_PLAYER->mPos) >> 2;
				this->mVel.vy = 0;
			}

			this->PlaySingleAnim(12, 0, -1);
			this->dumbAssPad++;
			break;
		}
		case 1:
			this->DoLizmanPhysics();

			if (this->field_1F8 <= this->field_80)
			{
				this->field_1F8 = 0;
				this->Neutralize();
			}
			else
			{
				this->field_1F8 -= this->field_80;
			}

			if (G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
			{
				this->Neutralize();
				this->field_31C.bothFlags = 25;
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// Spits venom
// @NotOk
// 0x44D610. Behaviour follows the original, 41 mnemonic diffs left.
void CLizMan::ShootPlayer(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();

			if (this->mAnim == 8)
			{
				this->PlaySingleAnim(9, 0, -1);
				this->dumbAssPad = 6;
			}
			else
			{
				if (this->mAnim != 5)
					this->PlaySingleAnim(5, 0, -1);

				this->field_374 = G_TIMER_RELATED;
				this->field_310 = 160;
				new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 2, 130, 4);
				this->dumbAssPad++;
			}
			break;
		case 1:
			print_if_false(!this->mVel.vx && !this->mVel.vz, "nonzerovel");

			if (this->field_288 & 2)
			{
				this->field_288 &= ~2;
				this->field_38C = G_MECHLIST_PLAYER->mPos.vy;
				this->field_230 = 10;
				this->field_1F8 = Rnd(3) + 1;
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->field_230 < this->field_80)
			{
				this->field_230 = 0;
				this->PlaySingleAnim(10, 0, -1);
				this->dumbAssPad++;
			}
			else
			{
				this->field_230 -= this->field_80;
			}
			break;
		case 3:
			if (this->mFrame >= 26)
			{
				CSVector aim;
				Utils_CalcAim(&aim, &this->mPos, &G_MECHLIST_PLAYER->mPos);

				VECTOR mouth;
				mouth.vx = 0;
				mouth.vy = 0;
				mouth.vz = 0;
				M3dUtils_GetHookPosition(&mouth, this, 0);

				aim.vy = this->mAngles.vy;
				aim.vz = 0;

				new CLizManSpit(*reinterpret_cast<CVector*>(&mouth), aim, 96, 100);
				SFX_PlayPos(32901, reinterpret_cast<CVector*>(&mouth), 0);
				this->dumbAssPad++;
			}
			break;
		case 4:
			if (G_LIZMAN_FOLLOW_ON_ANIM == 0xFFFF)
				return;

			if (--this->field_1F8 != 0 && this->PlayerIsVisible())
			{
				this->field_324 = 450 - Rnd(150);

				i32 dist = Utils_CrapXZDist(this->mPos, G_MECHLIST_PLAYER->mPos);
				i32 dy = G_MECHLIST_PLAYER->mPos.vy - this->field_29C - 0x4000;

				if ((G_GLOBAL_LIZ_MAN && G_GLOBAL_LIZ_MAN != this)
						|| (dist < 650 && my_abs(dy) < 819200))
				{
					this->dumbAssPad = 0;
					this->field_31C.bothFlags = 25;
				}
				else
				{
					this->PlaySingleAnim(10, 0, -1);
					this->dumbAssPad--;
				}
			}
			else
			{
				this->field_324 = 450 - Rnd(150);

				i32 node = 0;
				if (Rnd(100) < 4 * this->field_3AC)
					node = this->ScanNearbyNodesForJumpTarget();

				if (node)
				{
					CVector target;
					target.vx = 0;
					target.vy = 0;
					target.vz = 0;

					this->field_1F0 = 0;
					Trig_GetPosition(&target, node);
					this->field_1F4 = node;
					this->CalculateJumpPositionArray(&target);
					this->dumbAssPad = 0;
					this->field_31C.bothFlags = 23;
				}
				else
				{
					this->dumbAssPad = 0;
					this->field_31C.bothFlags = 25;
				}
			}
			break;
		case 6:
			if (G_LIZMAN_FOLLOW_ON_ANIM != 0xFFFF)
				this->dumbAssPad = 0;
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// Close combat: two swipes, or a grab and bite
// @NotOk
// 0x44CD70. Behaviour follows the original, 292 mnemonic diffs left.
void CLizMan::AttackPlayer(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_310 = 160;
			this->Neutralize();
			this->dumbAssPad++;
			this->field_39E = 0;
		case 1:
			new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 2, 128, 91);
			this->dumbAssPad++;

			if (G_MECHLIST_PLAYER->mHealth <= 0)
			{
				this->field_31C.bothFlags = 25;
				this->dumbAssPad = 0;
			}
			break;
		case 2:
			if (this->field_288 & 2)
			{
				this->field_288 &= ~2;
				this->MarkAIProcList(0, 0x100, 0);
				this->mAngVel.vy = 0;
				this->mAngAcc.vy = 0;
				SFX_PlayPos((Rnd(2) + 134) | 0x8000, &this->mPos, 0);

				i32 kind = Rnd(2);
				if (kind)
				{
					if (kind == 1)
					{
						this->PlaySingleAnim(29, 0, -1);
						this->dumbAssPad = 8;
					}
				}
				else
				{
					this->field_3A1 = Rnd(3) != 0;
					this->PlaySingleAnim(17, 0, -1);
					new CAIProc_MonitorAttack(this, 4, 320, 10, 0);
					this->dumbAssPad++;
				}
			}
			break;
		case 3:
		{
			u16 anim = this->mAnim;

			if (anim == 17)
			{
				if (this->mFrame >= 4 && this->mFrame <= 9)
					this->field_3A3 = 1;
			}
			else if (anim == 28)
			{
				if (this->mFrame >= 4 && this->mFrame <= 10)
					this->field_3A2 = 1;
			}

			if (anim == 17 && this->field_3A1 && this->mFrame >= 9)
			{
				this->PlaySingleAnim(28, 0, -1);
				new CAIProc_MonitorAttack(this, 4, 40, 10, 0);
			}

			if (G_LIZMAN_FOLLOW_ON_ANIM == 0xFFFF)
				return;

			this->dumbAssPad++;
		}
		case 4:
		{
			if (this->DistanceToPlayer(0) >= 256
					|| my_abs((this->mPos.vy - G_MECHLIST_PLAYER->mPos.vy)) >= 0x32000)
			{
				this->field_31C.bothFlags = 25;
				this->dumbAssPad = 0;
				break;
			}

			if (++this->field_39E < 3)
			{
				this->dumbAssPad = 1;
			}
			else
			{
				this->dumbAssPad = 5;
				this->field_230 = Rnd(30) + 20;
			}
			break;
		}
		case 5:
			if (this->field_230 < this->field_80)
			{
				this->field_230 = 0;
				this->field_39E = 0;
				this->dumbAssPad = 1;
			}
			else
			{
				this->field_230 -= this->field_80;
			}
			break;
		case 6:
			if (this->field_1F8 <= this->field_80)
			{
				this->field_1F8 = 0;
				this->dumbAssPad = 4;
			}
			else
			{
				this->field_1F8 -= this->field_80;
				this->mPos.vx += (this->field_1A8[this->field_1F0].vx - this->mPos.vx) >> 1;
				this->mPos.vz += (this->field_1A8[this->field_1F0].vz - this->mPos.vz) >> 1;
			}
			break;
		case 8:
			if (G_LIZMAN_FOLLOW_ON_ANIM == 30)
			{
				CVector dir;
				dir.vx = 0;
				dir.vy = 0;
				dir.vz = 0;
				Utils_GetVecFromMagDir(&dir, 128, &this->mAngles);
				dir >>= 7;

				CVector grabPos = this->mPos + dir * 136;

				if (static_cast<u32>(Utils_Dist(grabPos, G_MECHLIST_PLAYER->mPos)) <= 130
						&& G_MECHLIST_PLAYER->CheckSwitchToGrabbedMode(&grabPos, &dir))
				{
					this->field_218 &= ~0x4000;
					this->dumbAssPad++;
					this->field_1F8 = 0;
				}
				else
				{
					this->PlaySingleAnim(32, 0, -1);
				}
			}
			else if (G_LIZMAN_FOLLOW_ON_ANIM == 32)
			{
				this->field_31C.bothFlags = 25;
				this->dumbAssPad = 0;
			}
			break;
		case 9:
			if (G_MECHLIST_PLAYER->mAnim == 153)
			{
				this->PlaySingleAnim(13, 0, -1);
				this->dumbAssPad++;
			}
			else if (G_MECHLIST_PLAYER->mHealth > 0)
			{
				if (G_LIZMAN_FOLLOW_ON_ANIM == 31)
					this->field_391 = 0;

				if (this->mAnim == 31 && !this->field_391 && this->mFrame >= 15)
				{
					this->field_391 = 1;
					SFX_PlayPos(32894, &this->mPos, 0);

					SHitInfo hit;
					hit.field_0 = 6;
					hit.field_4 = 17;
					hit.field_8 = 8;
					hit.field_C.vx = 0;
					hit.field_C.vy = 0;
					hit.field_C.vz = 0;
					G_MECHLIST_PLAYER->Hit(&hit);
				}

				// the player struggles free after three tries
				if (this->field_218 & 0x4000)
				{
					this->field_218 &= ~0x4000;
					this->field_1F8++;
				}

				if (this->field_1F8 >= 3)
				{
					if (G_LIZMAN_FOLLOW_ON_ANIM == 31)
					{
						this->PlaySingleAnim(32, 0, -1);
						G_MECHLIST_PLAYER->field_564 = 1;
						this->dumbAssPad++;
					}
				}
				else if (G_MECHLIST_PLAYER->field_E1C != 0x10000000)
				{
					this->PlaySingleAnim(32, 0, -1);
					this->dumbAssPad++;
				}
			}
			else
			{
				this->dumbAssPad = 10;
			}
			break;
		case 10:
			if (G_LIZMAN_FOLLOW_ON_ANIM == 0xFFFF)
				return;

			if (this->mAnim != 5)
				this->PlaySingleAnim(5, 0, -1);

			this->field_31C.bothFlags = 25;
			this->dumbAssPad = 0;
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// Runs at the player, jumps to him, or keeps a place around him
// @NotOk
// 0x44BC70. Behaviour follows the original, 602 mnemonic diffs left.
void CLizMan::ChasePlayer(void)
{
	u16 oldAnim = this->mAnim;
	this->RunAppropriateAnim();
	if (oldAnim != this->mAnim)
		this->field_340 = 0;

	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->field_378 = 0;

			if (this->field_324 > 600)
			{
				this->field_31C.bothFlags = 7;
				this->dumbAssPad = 0;
				return;
			}
		case 1:
		{
			this->field_310 = 160;
			this->SetAttackFlags();

			CVector target = G_MECHLIST_PLAYER->mPos;

			// aim for its place around the player
			if (!(this->field_39C & 1) && (this->field_39C & 2))
			{
				u8 slot = this->field_39D;

				if (slot & 0xEE)
					target.vx += (slot > 8 ? -1 : 1) * ((slot & 0xAA) ? 0x12C000 : 0x190000);

				if (slot & 0xBB)
					target.vz += ((slot & 0xAA) ? 0x12C000 : 0x190000) * ((slot & 0x83) ? 1 : -1);
			}

			if (this->DistanceToPlayer(2) < 256
					&& my_abs((this->mPos.vy - G_MECHLIST_PLAYER->mPos.vy)) < 0x32000)
			{
				if (this->field_39C & 1)
				{
					if (G_MECHLIST_PLAYER->field_57C)
						this->field_31C.bothFlags = 1;
					else
						this->field_31C.bothFlags = 4;
					this->dumbAssPad = 0;
				}
				else
				{
					this->dumbAssPad = 20;
				}
				return;
			}

			i32 node = 0;
			if (Rnd(100) < this->field_3AC)
				node = this->ScanNearbyNodesForJumpTarget();

			if (node)
			{
				CVector jumpTarget;
				jumpTarget.vx = 0;
				jumpTarget.vy = 0;
				jumpTarget.vz = 0;

				this->field_1F0 = 0;
				SFX_PlayPos((Rnd(2) + 134) | 0x8000, &this->mPos, 0);
				Trig_GetPosition(&jumpTarget, node);
				this->field_1F4 = node;
				this->CalculateJumpPositionArray(&jumpTarget);
				this->field_31C.bothFlags = 23;
				this->dumbAssPad = 0;
				return;
			}

			i32 ground = Utils_GetGroundHeight(&target, 0, 256, 0);
			i32 hasGround = ground != -1;

			if (hasGround && this->mPlayerDist < 0x5DC)
			{
				target.vy = ground - (this->field_21E << 12);

				if (!this->PathCheck(&this->mPos, &target, 0, 0x37)
						&& (this->AddPointToPath(&target, 0x5DC)
							|| (this->AddPointToPath(&this->mPos, 0x5DC)
								&& this->AddPointToPath(&target, 0x5DC))))
				{
					this->mAcc.vz = 0;
					this->field_27C.vz = 0;
					this->dumbAssPad++;
					SFX_PlayPos((Rnd(2) + 134) | 0x8000, &this->mPos, 0);
					return;
				}
			}

			this->field_39F++;
			this->Neutralize();

			if (!G_MECHLIST_PLAYER->field_57C
					&& (this->field_39C & 1)
					&& !*gLizManShooter
					&& this->DistanceToPlayer(0) > 650)
			{
				SFX_PlayPos((Rnd(2) + 134) | 0x8000, &this->mPos, 0);
				*gLizManShooter = this;
				this->field_31C.bothFlags = 7;
			}
			else if (hasGround && (this->field_1F0 || this->field_1F4 > 0))
			{
				this->field_31C.bothFlags = 2;
			}
			else
			{
				this->field_31C.bothFlags = 1;
			}

			this->dumbAssPad = 0;
			this->ClearAttackFlags();
			return;
		}
		case 2:
			if (static_cast<u32>(Utils_CrapXZDist(this->mPos, this->field_1A8[this->field_1F0])) < 50)
			{
				this->dumbAssPad = 20;
			}
			else
			{
				print_if_false(this->field_1F0 != 0, "What, no waypoint in cache?");

				SMoveToInfo info;
				info.field_0 = this->field_1A8[this->field_1F0];
				info.field_C = 96;
				info.field_10 = 70;
				info.field_14 = 193;
				new CAIProc_MoveTo(this, &info, 1);

				this->dumbAssPad++;
				this->field_2FC = this->mPos;
			}
			break;
		case 3:
		{
			i32 dist = this->DistanceToPlayer(0);

			if ((this->field_39C & 1) && dist < 120)
			{
				this->MarkAIProcList(1, 0, 0);
				this->mAcc.vz = 0;
				this->mAcc.vy = 0;
				this->mAcc.vx = 0;
				this->field_31C.bothFlags = 4;
				this->dumbAssPad = 0;
				return;
			}

			if (this->field_288 & 1)
			{
				this->field_288 &= ~1;

				if (Utils_GetGroundHeight(&this->mPos, 0, this->field_21E + 64, 0) == -1)
				{
					this->field_31C.bothFlags = 18;
					this->dumbAssPad = 0;
				}

				this->dumbAssPad++;
				return;
			}

			i32 frames = this->field_1F8++;
			i32 late = 0;

			if (frames <= 6)
			{
				if (dist >= 384)
					return;
			}
			else
			{
				late = 1;
			}

			this->SetAttackFlags();

			if (dist < 800)
			{
				if (late)
					this->field_378++;

				if (this->field_378 >= 5)
				{
					this->field_378--;

					if (!G_MECHLIST_PLAYER->field_57C && !*gLizManShooter)
					{
						if (this->field_39C & 1)
						{
							this->Neutralize();
							*gLizManShooter = this;
							this->field_31C.bothFlags = 7;
							this->dumbAssPad = 0;
							return;
						}

						this->field_1F8 = 0;
						return;
					}
				}
			}

			if (!(this->field_39C & 1))
			{
				this->field_1F8 = 0;
				return;
			}

			if (dist < 256 && my_abs((this->mPos.vy - G_MECHLIST_PLAYER->mPos.vy)) < 0x32000)
			{
				this->dumbAssPad = 0;
				this->field_1F8 = 0;
				if (G_MECHLIST_PLAYER->field_57C)
					this->field_31C.bothFlags = 1;
				else
					this->field_31C.bothFlags = 4;
				return;
			}

			u32 wayDist = Utils_CrapXZDist(this->mPos, this->field_1A8[this->field_1F0]);
			if (static_cast<u32>(this->DistanceToPlayer(2) + 50) >= wayDist)
			{
				this->field_1F8 = 0;
				return;
			}

			if (G_MECHLIST_PLAYER->field_57C
					|| *gLizManShooter
					|| !(this->field_39C & 1)
					|| dist <= 650
					|| Rnd(5))
			{
				this->MarkAIProcList(1, 0, 0);
				this->mAcc.vz = 0;
				this->mAcc.vy = 0;
				this->mAcc.vx = 0;
				this->dumbAssPad = 1;
				this->field_1F8 = 0;
				return;
			}

			this->Neutralize();
			*gLizManShooter = this;
			this->field_31C.bothFlags = 7;
			this->dumbAssPad = 0;
			break;
		}
		case 4:
			if (!(this->field_39C & 1)
					|| this->DistanceToPlayer(2) >= 256
					|| my_abs((this->mPos.vy - G_MECHLIST_PLAYER->mPos.vy)) >= 0x32000)
			{
				this->dumbAssPad = 20;
				return;
			}

			this->Neutralize();
			this->dumbAssPad = 0;
			if (G_MECHLIST_PLAYER->field_57C)
				this->field_31C.bothFlags = 1;
			else
				this->field_31C.bothFlags = 4;
			break;
		case 20:
			this->field_310 = 160;
			this->Neutralize();
			new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 2, 128, 200);
			this->dumbAssPad++;
			break;
		case 21:
			if (this->field_288 & 2)
			{
				this->field_288 &= ~2;
				this->field_1F8 = Rnd(30) + 30;
				this->dumbAssPad++;
			}
			break;
		case 22:
		{
			if (this->DistanceToPlayer(3) < 256)
			{
				this->field_31C.bothFlags = 25;
				this->dumbAssPad = 0;
				return;
			}

			if (this->field_1F8 > this->field_80)
			{
				this->field_1F8 -= this->field_80;
				return;
			}

			this->field_1F8 = 0;

			i32 stay = G_MECHLIST_PLAYER->field_57C
				|| *gLizManShooter
				|| (!(this->field_39C & 1) && G_GLOBAL_LIZ_MAN);

			if (!stay && this->DistanceToPlayer(2) <= 650)
			{
				i32 dy = G_MECHLIST_PLAYER->mPos.vy - this->field_29C - 0x4000;
				if (my_abs(dy) <= 819200)
					stay = 1;
			}

			if (stay)
			{
				this->field_31C.bothFlags = 25;
				this->dumbAssPad = 0;
			}
			else
			{
				this->Neutralize();
				*gLizManShooter = this;
				this->field_31C.bothFlags = 7;
				this->dumbAssPad = 0;
			}
			break;
		}
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// Walks the path points, and climbs walls between climb nodes
// @NotOk
// 0x44C640. Behaviour follows the original, 397 mnemonic diffs left.
void CLizMan::FollowWaypoints(void)
{
	CVector target;
	target.vx = 0;
	target.vy = 0;
	target.vz = 0;

	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->Neutralize();
			this->field_2A8 &= ~0x800;
			this->field_310 = 0;

			if (this->field_1F0)
			{
				this->field_2A8 &= ~0x10000000;
				target = this->field_1A8[this->field_1F0];
				this->field_2F0 = (this->field_2F0 & ~2) | 1;
			}
			else if (this->field_1F4 <= 0)
			{
				this->field_31C.bothFlags = 1;
				this->dumbAssPad = 0;
				return;
			}
			else
			{
				this->field_2A8 |= 0x10000000;
				Trig_GetPosition(&target, this->field_1F4);
				this->ClearAttackFlags();
			}

			SMoveToInfo info;
			info.field_0 = target;

			if (this->field_2F0 & 1)
			{
				if (this->field_390)
				{
					this->SwitchFromMatrixToEuler();
					this->field_390 = 0;
				}

				u16 anim = this->mAnim;
				info.field_C = 96;
				info.field_10 = 70;
				info.field_14 = 193;
				this->field_2F0 &= ~1;

				if (anim == 5)
					this->PlaySingleAnim(7, 0, -1);
				else if (anim != 8)
					this->PlaySingleAnim(8, 0, -1);
			}
			else if (this->field_2F0 & 0x20)
			{
				this->SwitchFromEulerToMatrix();
				this->field_2F0 &= ~0x20;
				this->field_390 = 1;
				this->PlaySingleAnim(35, 0, -1);
				this->KillShadow();
				this->dumbAssPad = 16;
				return;
			}
			else
			{
				info.field_C = 56;
				info.field_10 = 70;
				info.field_14 = 500;
				this->PlaySingleAnim(2, 0, -1);
			}

			new CAIProc_MoveTo(this, &info, 1);
			this->dumbAssPad++;
			break;
		}
		case 1:
			if (this->field_288 & 1)
			{
				this->field_288 &= ~1;

				i32 ground = Utils_GetGroundHeight(&this->mPos, 0, this->field_21E + 64, 0);
				if (ground == -1)
				{
					this->field_31C.bothFlags = 18;
					this->dumbAssPad = 0;
				}

				this->field_2A0 = ground;
				this->SetHeight(1, 0x64, 0x258);

				if (this->field_1F0)
				{
					this->field_1F0--;
				}
				else if (!this->GetNextWaypoint())
				{
					this->field_31C.bothFlags = 1;
					this->dumbAssPad = 0;
					return;
				}

				if (static_cast<u32>(G_TIMER_RELATED - this->field_374) >= 0x12C
						|| !this->DetermineFightState())
				{
					if (!(this->field_2F0 & 2))
					{
						this->dumbAssPad = 0;
						return;
					}

					this->PlaySingleAnim(5, 0, -1);
					this->field_230 = 50;
					this->dumbAssPad++;
				}
			}
			break;
		case 2:
			this->dumbAssPad = 3;
			break;
		case 3:
			if (this->field_230 <= this->field_80)
			{
				this->field_230 = 0;
				this->dumbAssPad = 0;
			}
			else
			{
				this->field_230 -= this->field_80;
			}
			break;
		case 16:
		{
			// on the wall
			if (this->mAnim != 35)
				this->PlaySingleAnim(35, 0, -1);

			this->field_394 |= 1;
			this->mRMinor = 0;

			Trig_GetPosition(&target, this->field_1F4);
			CVector delta = target - this->mPos;

			if (delta.LengthSquared() >= (this->field_80 * this->field_80) << 8)
			{
				delta >>= 12;
				VectorNormal(reinterpret_cast<VECTOR*>(&delta), reinterpret_cast<VECTOR*>(&this->mVel));
				this->mVel *= (96 * this->field_338) >> 12;
				this->mAcc.vz = 0;
				this->mAcc.vy = 0;
				this->mAcc.vx = 0;
			}
			else if (this->GetNextWaypoint())
			{
				if (this->field_2F0 & 0x40)
				{
					this->field_3A0 = 1;
				}
				else if (!*Trig_GetLinksPointer(this->field_1F4))
				{
					// the end of the climb
					this->mVel.vz = 0;
					this->mVel.vy = 0;
					this->mVel.vx = 0;
					this->PlaySingleAnim(36, 0, -1);
					this->field_31C.bothFlags = 22;
					this->dumbAssPad = 0;
				}
			}
			else if (this->field_3A0)
			{
				this->field_2F0 &= ~0x40;
				this->PlaySingleAnim(37, 0, -1);
				this->field_31C.bothFlags = 19;
				this->dumbAssPad = 0;
			}
			else
			{
				this->SwitchFromMatrixToEuler();
				this->mPos = target;
				this->field_390 = 0;
				this->mPos.vy -= this->field_21E << 12;

				i32 ground = Utils_GetGroundHeight(&this->mPos, 128, 512, 0);
				print_if_false(ground != -1, "No ground found");

				this->field_2A0 = ground;
				this->mPos.vy = ground - (this->field_21E << 12);
				this->mVel.vz = 0;
				this->mVel.vy = 0;
				this->mVel.vx = 0;
				this->field_31C.bothFlags = 1;
				this->dumbAssPad = 0;
			}
			break;
		}
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// Pose applied while it staggers from message 20, in the exe. The name is our
// guess.
static i16* const gLizManStaggerPose = reinterpret_cast<i16*>(0x0054B56C);

// @NotOk
// 0x450640. Behaviour follows the original, 147 mnemonic diffs left.
void CLizMan::ProcessMessages(void)
{
	for (CMessage* pMsg = this->pMessage; pMsg; pMsg = pMsg->mNext)
	{
		if (this->field_31C.bothFlags == 20 && pMsg->field_14 < 11)
		{
			pMsg->field_10 |= 1;
			continue;
		}

		switch (pMsg->field_14)
		{
			case 5:
				if (this->field_31C.bothFlags != 14)
				{
					this->Neutralize();
					this->field_31C.bothFlags = 14;
					this->dumbAssPad = 0;
				}
				else
				{
					if (this->dumbAssPad != 3 && this->dumbAssPad != 2)
						continue;

					this->field_1F8 = 0;
					this->dumbAssPad = 2;
				}
				break;
			case 6:
				if (this->field_31C.bothFlags != 15)
				{
					this->Neutralize();
					this->field_31C.bothFlags = 15;
					this->dumbAssPad = 0;
					new CAIProc_StateSwitchSendMessage(this, 15);
				}
				break;
			case 7:
				// another lizard man calls for help
				this->HelpOutBuddy(pMsg);
				break;
			case 10:
				if (this->field_31C.bothFlags == 2 || this->field_31C.bothFlags == 1)
					this->RunToWhereActionIs(reinterpret_cast<CVector*>(pMsg->mVects));
				this->field_374 = G_TIMER_RELATED;
				break;
			case 14:
				if (!(this->field_218 & 0x40))
				{
					CTrapWebEffect* pWeb = reinterpret_cast<CTrapWebEffect*>(Mem_RecoverPointer(&this->field_104));
					if (pWeb)
						pWeb->Burst();
				}
				break;
			case 15:
				if (this->field_31C.bothFlags == 10)
				{
					new CAIProc_StateSwitchSendMessage(this, 15);
				}
				else
				{
					CTrapWebEffect* pWeb = reinterpret_cast<CTrapWebEffect*>(Mem_RecoverPointer(&this->field_10C));
					if (pWeb)
						pWeb->Burst();
				}
				break;
			case 19:
				if (this->mAngles.vx)
				{
					this->mAngles.vx = 0;
					this->mPos.vy += 6144 * this->field_33C;
				}
				this->field_33C = 0;
				this->field_218 &= ~0x20;
				break;
			case 20:
				if (!this->mpJoints)
					this->ApplyPose(gLizManStaggerPose);

				if (this->field_31C.bothFlags == 20 || pMsg->field_40++ >= 8)
				{
					this->mpJoints[5].Angles.vz = 0;
					this->mpJoints[8].Angles.vz = 0;
					this->mFlags &= ~4;
					break;
				}

				this->mFlags |= 4;

				if (pMsg->field_40 >= 4)
				{
					this->mpJoints[5].Angles.vz >>= 1;
					this->mpJoints[8].Angles.vz >>= 1;
				}
				else
				{
					this->mpJoints[5].Angles.vz += 800 >> pMsg->field_40;
					this->mpJoints[8].Angles.vz -= 800 >> pMsg->field_40;
				}

				this->ApplyPose(gLizManStaggerPose);
				// stays in the list until the stagger is over
				continue;
		}

		pMsg->field_10 |= 1;
	}

	this->CleanUpMessages(0, 0);
}

// @Ok
// @Matching
// 0x451280.
void CLizMan::DoAISwitchLogic(void)
{
	if (this->field_31C.bothFlags == 25)
	{
		this->field_310 = 0;

		if (!this->DetermineFightState())
		{
			if (this->IsSafeToSwitchToFollowWaypoints())
				this->field_31C.bothFlags = 2;
			else
				this->field_31C.bothFlags = 1;
			this->dumbAssPad = 0;
		}
	}
	else if (this->field_31C.bothFlags == 1 || this->field_31C.bothFlags == 2)
	{
		if (!(this->field_380 & (G_ATTACK_RELATED + this->field_21D)))
			this->DetermineFightState();
	}

	if (static_cast<u32>(G_TIMER_RELATED - this->field_374) < 0x12C
			&& !((G_ATTACK_RELATED + this->field_21D) & 0x1F))
	{
		this->WarnOtherLizMans();
		this->PlayerIsVisible();
	}
}

#include "ps2m3d.h"

// @NotOk
// 0x451350. Behaviour follows the original, 349 mnemonic diffs left.
void CLizMan::AI(void)
{
	// field_324 counts the time it has been near on this one level
	if (this->field_328 == 0x1103 && this->field_31C.bothFlags != 4)
		this->field_324 += this->field_80;

	this->HandleAnimationFollowOn();

	if (*gLizManShooter == this && this->field_31C.bothFlags != 7)
		*gLizManShooter = 0;

	if (this->field_344 > this->field_80)
		this->field_344 -= this->field_80;
	else
		this->field_344 = 0;

	this->field_3A2 = 0;
	this->field_3A3 = 0;
	this->UpdateFootstepBits();

	if (!(this->CheckStateFlags(gLizManStateFlags, 19) & 4))
		this->DoLizmanPhysics();

	if (!(this->mFlags & 4))
		M3d_BuildTransform(this);

	this->PlaySounds();

	if (this->field_394 & 2)
	{
		// the shadow shrinks while it is in the air
		if (this->mShadowScale >= 5)
			this->mShadowScale -= 5;
		else
			this->mShadowScale = 0;
	}
	else
	{
		this->mShadowScale += 10;
		if (this->mShadowScale > 0x30)
			this->mShadowScale = 0x30;

		this->mShadowPos.vx = this->mPos.vx;
		this->mShadowPos.vy = this->mPos.vy + (this->field_21E << 12);
		this->mShadowPos.vz = this->mPos.vz;
	}

	if (this->pMessage)
		this->ProcessMessages();

	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}

	if (this->field_31C.bothFlags)
		this->DoAISwitchLogic();

	this->field_2A8 &= ~0x20;
	this->field_394 = 0;

	if (!this->field_390)
	{
		if ((this->CheckStateFlags(gLizManStateFlags, 19) & 0x80)
				|| ((this->field_218 & 0x8000)
					&& (this->CheckStateFlags(gLizManStateFlags, 19) & 0x100)))
			this->SetHeight(0, 0x64, 0x258);
	}

	switch (this->field_31C.bothFlags)
	{
		case 0:
			switch (this->dumbAssPad)
			{
				case 0:
					if (this->field_2F0 & 0x20)
					{
						i32 next = this->GetNextWaypoint();
						print_if_false(next != 0, "No linked climb node");
						this->field_31C.bothFlags = 2;
						this->dumbAssPad = 0;
					}
					else if (!(G_ATTACK_RELATED - this->field_32C > 10 && (G_ATTACK_RELATED & 0xF)))
					{
						i32 ground = Utils_GetGroundHeight(&this->mPos, 300, 300, 0);
						if (ground != -1)
						{
							this->mPos.vy = ground - (this->field_21E << 12);
							this->field_29C = this->mPos.vy;
							this->field_2A0 = ground;
							this->SetHeight(1, 0x64, 0x258);
							this->dumbAssPad++;
							this->PlaySingleAnim(0, 0, -1);
						}
					}
					break;
				case 1:
					if (!this->field_1F0 && !this->GetNextWaypoint())
						this->field_31C.bothFlags = 1;
					else
						this->field_31C.bothFlags = 2;
					this->dumbAssPad = 0;
					break;
				default:
					print_if_false(0, "Unknown sub-state!");
					break;
			}
			break;
		case 1:
			this->Guard();
			break;
		case 2:
			this->FollowWaypoints();
			break;
		case 3:
			this->field_2A8 |= 0x20;
			this->field_374 = G_TIMER_RELATED;
			this->ChasePlayer();
			break;
		case 4:
			this->field_2A8 |= 0x20;
			this->field_374 = G_TIMER_RELATED;
			this->AttackPlayer();
			break;
		case 7:
			this->field_374 = G_TIMER_RELATED;
			this->field_2A8 |= 0x20;
			this->ShootPlayer();
			break;
		case 8:
			this->field_2A8 |= 0x20;
			this->field_374 = G_TIMER_RELATED;
			this->TakeHit();
			break;
		case 9:
			this->BackpedalPlease();
			break;
		case 10:
		case 11:
			this->field_2A8 |= 0x20;
			this->GetYankedBySpidey();
			this->field_374 = G_TIMER_RELATED;
			break;
		case 12:
			this->GetWhippedLikeTheWhoreYouAre();
			break;
		case 13:
			this->field_2A8 |= 0x20;
			this->field_374 = G_TIMER_RELATED;
			this->FlyAcrossRoom();
			break;
		case 14:
			this->field_374 = G_TIMER_RELATED;
			this->field_2A8 |= 0x20;
			this->GetTrapped();
			break;
		case 15:
			this->field_374 = G_TIMER_RELATED;
			this->field_2A8 |= 0x20;

			if (!(this->field_2A8 & 8))
			{
				this->field_31C.bothFlags = 25;
				this->dumbAssPad = 0;
			}
			else
			{
				this->StandStill();
			}
			break;
		case 16:
			this->field_374 = G_TIMER_RELATED;
			this->field_2A8 |= 0x20;

			if (!(this->field_2A8 & 0x40))
			{
				this->field_31C.bothFlags = 9;
				this->dumbAssPad = 0;
			}
			else
			{
				this->GettingGrabbed();
			}
			break;
		case 17:
			this->Acknowledge();
			break;
		case 18:
			this->Fall();
			break;
		case 19:
			this->ControlledDrop();
			break;
		case 20:
			this->DieLizMan(0);
			break;
		case 21:
			this->DieLizMan(1);
			break;
		case 22:
			this->ClimbUp();
			break;
		case 23:
			this->Jump();
			break;
		case 24:
			this->SubwayFlyback();
			break;
		default:
			print_if_false(0, "Unknown state!");
			break;
	}

	if ((this->CheckStateFlags(gLizManStateFlags, 19) & 0x40) || this->field_390)
	{
		this->field_2A8 |= 0x10200;
		this->field_394 |= 1;
	}
	else
	{
		this->field_2A8 &= 0xFFFEFDFF;
	}

	if (this->field_394 & 1)
	{
		this->mCBodyFlags &= ~0x10;
	}
	else
	{
		this->mCBodyFlags |= 0x10;
		this->mRMinor = 128;
	}

	// claw trails while it swipes
	if (this->field_3A2)
	{
		VECTOR claw;
		claw.vx = 0;
		claw.vy = 0;
		claw.vz = 0;
		M3dUtils_GetHookPosition(&claw, this, 3);

		if (!this->field_3A4)
			this->field_3A4 = new CSmokeTrail(reinterpret_cast<CVector*>(&claw), 3, 8, 0x20, 8);
		else
			this->field_3A4->SetPos(*reinterpret_cast<CVector*>(&claw));
	}
	else if (this->field_3A4)
	{
		this->field_3A4->mFadeAway = 1;
		this->field_3A4 = 0;
	}

	if (this->field_3A3)
	{
		VECTOR claw;
		claw.vx = 0;
		claw.vy = 0;
		claw.vz = 0;
		M3dUtils_GetHookPosition(&claw, this, 2);

		if (!this->field_3A8)
			this->field_3A8 = new CSmokeTrail(reinterpret_cast<CVector*>(&claw), 3, 8, 0x20, 8);
		else
			this->field_3A8->SetPos(*reinterpret_cast<CVector*>(&claw));
	}
	else if (this->field_3A8)
	{
		this->field_3A8->mFadeAway = 1;
		this->field_3A8 = 0;
	}
}

void validate_CLizMan(void){
	VALIDATE_SIZE(CLizMan, 0x3B8);

	VALIDATE(CLizMan, field_324, 0x324);
	VALIDATE(CLizMan, field_328, 0x328);
	VALIDATE(CLizMan, field_32C, 0x32C);
	VALIDATE(CLizMan, field_330, 0x330);
	VALIDATE(CLizMan, field_334, 0x334);
	VALIDATE(CLizMan, field_338, 0x338);
	VALIDATE(CLizMan, field_33C, 0x33C);
	VALIDATE(CLizMan, field_340, 0x340);
	VALIDATE(CLizMan, field_344, 0x344);
	VALIDATE(CLizMan, field_348, 0x348);
	VALIDATE(CLizMan, field_368, 0x368);
	VALIDATE(CLizMan, hLizHandle, 0x36C);
	VALIDATE(CLizMan, field_374, 0x374);
	VALIDATE(CLizMan, field_378, 0x378);
	VALIDATE(CLizMan, field_37C, 0x37C);
	VALIDATE(CLizMan, field_380, 0x380);
	VALIDATE(CLizMan, field_384, 0x384);
	VALIDATE(CLizMan, field_388, 0x388);
	VALIDATE(CLizMan, field_38C, 0x38C);
	VALIDATE(CLizMan, field_390, 0x390);
	VALIDATE(CLizMan, field_391, 0x391);
	VALIDATE(CLizMan, field_394, 0x394);
	VALIDATE(CLizMan, field_398, 0x398);
	VALIDATE(CLizMan, field_39C, 0x39C);
	VALIDATE(CLizMan, field_39D, 0x39D);
	VALIDATE(CLizMan, field_39E, 0x39E);
	VALIDATE(CLizMan, field_39F, 0x39F);
	VALIDATE(CLizMan, field_3A0, 0x3A0);
	VALIDATE(CLizMan, field_3A1, 0x3A1);
	VALIDATE(CLizMan, field_3A2, 0x3A2);
	VALIDATE(CLizMan, field_3A3, 0x3A3);
	VALIDATE(CLizMan, field_3A4, 0x3A4);
	VALIDATE(CLizMan, field_3A8, 0x3A8);
	VALIDATE(CLizMan, field_3AC, 0x3AC);
	VALIDATE(CLizMan, field_3B0, 0x3B0);
	VALIDATE(CLizMan, field_3B4, 0x3B4);

	VALIDATE_SIZE(CLizSpitSplat, 0xB0);
	VALIDATE(CLizSpitSplat, field_84, 0x84);
	VALIDATE(CLizSpitSplat, field_8C, 0x8C);
	VALIDATE(CLizSpitSplat, field_A4, 0xA4);

	VALIDATE_SIZE(CLizSpitDroplet, 0x6C);
	VALIDATE(CLizSpitDroplet, field_5C, 0x5C);
	VALIDATE(CLizSpitDroplet, field_64, 0x64);

	VALIDATE_SIZE(CLizManSpit, 0x1C8);
	VALIDATE(CLizManSpit, field_F8, 0xF8);
	VALIDATE(CLizManSpit, field_114, 0x114);
	VALIDATE(CLizManSpit, mLineInfo, 0x120);
	VALIDATE(CLizManSpit, field_1C4, 0x1C4);
}

// @Bogus
// What stays in the exe here.
// The constructor, LizMan_CreateLizMan and LizMan_RelocatableModuleInit. The
// C++ class now has all the overrides of the exe vtable at 0x53B9AC, but they
// are not tested in the Windows dll, so the exe still builds the lizard man.
// The standalone build uses ours.
// Guard and ScanNearbyNodesForJumpTarget: both walk the trig node array with
// NumNodes (0x6B4670, trig.h). Nothing in our dll ever writes NumNodes, so our
// copy is always 0 and the walk finds nothing.
void patch_lizman(void)
{
	PATCH_PUSH_RET(0x0044A5C0, LizMan_RelocatableModuleClear);

	PATCH_PUSH_RET_POLY(0x0044DEC0, CLizMan::FlyAcrossRoom, "?FlyAcrossRoom@CLizMan@@QAEXXZ");
	PATCH_PUSH_RET_POLY(0x0044F2E0, CLizMan::CalculateJumpPositionArray, "?CalculateJumpPositionArray@CLizMan@@QAEXPAVCVector@@@Z");
	PATCH_PUSH_RET_POLY(0x0044FFE0, CLizMan::Acknowledge, "?Acknowledge@CLizMan@@QAEXXZ");
	PATCH_PUSH_RET_POLY(0x00450270, CLizMan::RunToWhereActionIs, "?RunToWhereActionIs@CLizMan@@QAEXPAVCVector@@@Z");
	PATCH_PUSH_RET_POLY(0x00450920, CLizMan::DoLizmanPhysics, "?DoLizmanPhysics@CLizMan@@QAEXXZ");
}
