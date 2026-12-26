#include "turret.h"
#include "my_patch.h"
#include "m3dutils.h"
#include "validate.h"
#include "mem.h"
#include "ps2lowsfx.h"
#include "utils.h"
#include "ps2funcs.h"
#include "m3dcolij.h"
#include "m3dzone.h"
#include "bit2.h"
#include "spidey.h"
#include "ob.h"
#include "ps2m3d.h"
#include "exp.h"
#ifdef SPIDEY_STANDALONE
#include "../platform/game_id.h"
#include <cstring>
#endif

// pose with the gun joint, in the exe data
static i16 * const gTurretPose = reinterpret_cast<i16*>(0x00559870);

// @Ok
// Functional: turret constructor, logic verified against Hex-Rays.
// 2 mnemonic diffs are pure scheduling swap (instruction count matches).
CTurret::CTurret(i16 *a2, i32 a3)
{
	this->field_35C = 0;
	this->field_35E = 0;
	this->field_360 = 0;
	this->field_362 = 0;
	this->field_364 = 0;
	this->field_366 = 0;
	this->field_368 = 0;
	this->field_36A = 0;
	this->field_36C = 0;

	i16 *pCursor = this->SquirtAngles(this->SquirtPos(a2));

	this->mNode = static_cast<u16>(a3);
	this->field_24C = pCursor;
	this->field_20C = 1;

	this->InitItem("turret");

	M3dUtils_ReadHooksPacket(this, reinterpret_cast<void*>(0x55984C));

	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));

	this->mType = 325;
	this->mRMinor = 0x80;
	this->mHealth = 10;
	this->field_2A8 |= 0x10200;

	this->RunAnim(0, 0, -1);
}

// @Ok
// 0x4E4900. Without it a dead turret stays linked in BaddyList.
CTurret::~CTurret(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));

	CItem* pOwned = reinterpret_cast<CItem*>(Mem_RecoverPointer(&this->field_370));
	if (pOwned)
	{
		delete pOwned;
		this->field_370.pWhatever = 0;
	}

	if (this->field_340)
	{
		SFX_Stop(this->field_340);
		this->field_340 = 0;
	}
}

// @Ok
// @Matching
void Turret_RelocatableModuleInit(reloc_mod *pMod)
{
	pMod->mClearFunc = Turret_RelocatableModuleClear;
	pMod->field_C[0] = Turret_CreateTurret;
}

// @Ok
// @Matching
void Turret_CreateTurret(const u32 *stack, u32 * result)
{
	i16 *v2 = reinterpret_cast<i16*>(stack[0]);
	i32 v3 = stack[1];

	*result = reinterpret_cast<u32>(new CTurret(v2, v3));
}

// @Ok
// @Matching
void Turret_RelocatableModuleClear(void)
{
	CItem *pSearch = G_BADDY_LIST;

	while (pSearch)
	{
		CItem *pNext = pSearch->mNextItem;

		if (pSearch->mType == 325)
			delete pSearch;

		pSearch = pNext;
	}
}

// @Ok
void INLINE CTurret::TargetLockAbsolute(const CVector &a1){
	this->field_344 = a1;
	this->field_218 |= 4;
}

// @Ok
void INLINE CTurret::TargetLockDynamic(CBody *a2)
{
	if ( !a2->IsDead() )
	{
		this->field_378 = a2;
		this->field_218 |= 0x10u;
	}
}

// @Ok
void CTurretLaser::SetDamage(int damage)
{
	this->field_4C = damage;
}

// @Ok
void INLINE CTurret::ClearTargetLock(void)
{
	this->field_218 &= 0xFFFFFFE3;
}

// @NotOk
// Behaviour follows the original (0x4E4520), 40 mnemonic diffs left.
void CTurretSteam::Move(void)
{
	// one shot animation, stops on the last frame
	if (this->mAnimSpeed)
	{
		i16 val = static_cast<i16>(((this->mFrame << 8) | this->mFrameFrac) + this->mAnimSpeed);
		this->mFrameFrac = static_cast<u8>(val);

		u8 numFrames = this->mNumFrames;
		val >>= 8;
		this->mFrame = static_cast<i8>(val);
		if (static_cast<i8>(val) >= numFrames)
		{
			this->mAnimSpeed = 0;
			this->mFrame = numFrames - 1;
		}

		this->mpPSXFrame = &this->mpPSXAnim[this->mFrame];
	}

	this->mPos += this->mVel;
	this->mVel.vy -= 1024;

	if (++this->mAge <= 30)
	{
		this->SetTransparency(static_cast<u8>(64 - 2 * static_cast<u8>(this->mAge)));
		this->SetScale(static_cast<u16>(Rnd(8) + 8 * (this->mAge + 96)));
	}
	else
	{
		this->Die();
	}
}

// @NotOk
// Inlined into CTurret::Hit (0x4E4C70) in the original.
CTurretBase::CTurretBase(CVector* pPos, CSVector* pAngles)
{
	this->InitItem("turret");
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));

	this->mFlags = static_cast<u16>((this->mFlags & 0xFFFD) | 0x200);
	this->mModel = 0;
	this->mRMinor = 0;
	this->mType = 401;
	this->mScale.vx = 256;
	this->mScale.vy = 256;
	this->mScale.vz = 256;
	this->mPos = *pPos;
	this->mAngles = *pAngles;
}

// @Ok
// @Matching
CTurretBase::~CTurretBase(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
}

// @NotOk
// Behaviour follows the original (0x4E4650), 41 mnemonic diffs left.
// Lets out steam for a while.
void CTurretBase::AI(void)
{
	this->field_F8 += this->field_80;

	if (this->field_F8 < 300)
	{
		i32 angle = Rnd(4096) & 0xFFF;

		i32 x = this->mPos.vx;
		i32 y = this->mPos.vy - 778240;
		i32 z = this->mPos.vz;
		i32 velX = 2 * Sine(angle);
		i32 velZ = 2 * Cosine(angle);

		CTurretSteam *pSteam = new CTurretSteam();
		pSteam->mPos.vx = x;
		pSteam->mPos.vy = y;
		pSteam->mPos.vz = z;
		pSteam->mVel.vx = velX;
		pSteam->mVel.vy = -32768;
		pSteam->mVel.vz = velZ;

		pSteam->SetAnim(1);
		pSteam->SetSemiTransparent();
		pSteam->SetTransparency(0x40);
		pSteam->SetAnimSpeed(128);
		pSteam->SetScale(768);
		pSteam->mAngle = static_cast<i16>(Rnd(4096));
	}
}

// @NotOk
// Behaviour follows the original (0x4E41F0), 6 mnemonic diffs left.
CTurretChunk::CTurretChunk(CVector* pPos, CSVector* pAngles, CVector* pVel)
{
	this->InitItem("turret");
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));

	this->mFlags = static_cast<u16>((this->mFlags & 0xFFFD) | 0x200);
	this->mModel = 1;
	this->mRMinor = 0;
	this->mType = 401;
	this->mFric.vx = 12;
	this->mFric.vy = 12;
	this->mFric.vz = 12;
	this->mScale.vx = 256;
	this->mScale.vy = 256;
	this->mScale.vz = 256;
	this->mPos = *pPos;
	this->mAngles = *pAngles;

	this->mVel.vy = -131072;
	this->mVel.vx = 32 * pVel->vx;
	this->mVel.vz = 32 * pVel->vz;
	this->mAcc.vy = 4096;
	this->mAngVel.vx = static_cast<i16>(64 - Rnd(32));
	this->mAngVel.vy = static_cast<i16>(64 - Rnd(32));
	this->field_F8 = 120;
}

// @Ok
// @Matching
CTurretChunk::~CTurretChunk(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
}

// @NotOk
// Behaviour follows the original (0x4E43A0), 82 mnemonic diffs left.
void CTurretChunk::AI(void)
{
	this->field_F8 -= this->field_80;
	if (this->field_F8 <= 0)
	{
		this->Die();
		return;
	}

	CVector old = this->mPos;

	for (i32 i = 0; i < this->field_80; i++)
	{
		this->mVel += this->mAcc;
		this->mVel %= this->mFric;
		this->mPos += this->mVel;
		this->mAngles += this->mAngVel;
	}

	SLineInfo info;
	info.StartCoords = old;
	info.EndCoords = this->mPos;
	info.MinCoords.vx = 0;
	info.MinCoords.vy = 0;
	info.MinCoords.vz = 0;
	info.MaxCoords.vx = 0;
	info.MaxCoords.vy = 0;
	info.MaxCoords.vz = 0;
	info.Position.vx = 0;
	info.Position.vy = 0;
	info.Position.vz = 0;

	M3dColij_InitLineInfo(&info);
	M3dZone_LineToItem(&info, 1);

	// gone when it hits the level
	if (info.pItem)
		this->Die();
}

// @NotOk
// Behaviour follows the original (0x4E3BD0), 111 mnemonic diffs left.
CTurretLaser::CTurretLaser(void)
{
	this->mLastHit.vx = 0;
	this->mLastHit.vy = 0;
	this->mLastHit.vz = 0;

	this->mpRibbon = new CGouraudRibbon(16, 0);
	this->mpRibbon->SetWidth(20);
	this->mpRibbon->mProtected = 1;

	this->mpRibbonCore = new CGouraudRibbon(16, 0);
	this->mpRibbonCore->SetWidth(5);
	this->mpRibbonCore->mProtected = 1;

	print_if_false(this->mpRibbon && this->mpRibbonCore, "No ribbons");

	i32 i;
	for (i = 0; i < this->mpRibbon->mNumPoints; i++)
		*reinterpret_cast<u32*>(&this->mpRibbon->mpPoints[i].r) = 255;

	print_if_false(this->mpRibbon && this->mpRibbonCore, "No ribbons");

	for (i = 0; i < this->mpRibbon->mNumPoints; i++)
	{
		i32 v = Rnd(256);
		*reinterpret_cast<u32*>(&this->mpRibbonCore->mpPoints[i].r) =
			(255 * v) | (65280 * v) | ((255 * v) >> 8);
	}

	this->field_4C = 25;
}

// @Ok
// @Matching
CTurretLaser::~CTurretLaser(void)
{
	delete this->mpRibbon;
	delete this->mpRibbonCore;
}

// @Ok
// @Matching
// same body as the Mysterio laser (0x45BAC0)
void CTurretLaser::Move(void)
{
	if (!this->mAlive)
		this->Die();

	this->mAlive = 0;
}

// @NotOk
// Behaviour follows the original (0x4E3DF0), 207 mnemonic diffs left.
// Aims the beam from pPos along pAngles, returns 1 if it hits Spidey.
// The original also loops forever on a missing ribbon (it can not happen).
i32 CTurretLaser::SetPos(CVector* pPos, CSVector* pAngles)
{
	print_if_false(this->mpRibbon && this->mpRibbonCore, "No ribbons");

	CVector dir;
	dir.vx = 0;
	dir.vy = 0;
	dir.vz = 0;
	Utils_GetVecFromMagDir(&dir, 4500, pAngles);

	CVector end = *pPos + dir;

	i32 hitPlayer = 0;
	i32 hitWorld = 0;

	G_LINE_INFO.StartCoords = *pPos;
	G_LINE_INFO.EndCoords = end;
	M3dColij_InitLineInfo(&G_LINE_INFO);
	M3dZone_LineToItem(&G_LINE_INFO, 1);

	if (G_LINE_INFO.pItem)
	{
		end = G_LINE_INFO.Position;
		hitWorld = 1;
	}

	CVector sphere;
	sphere.vx = 0;
	sphere.vy = 0;
	sphere.vz = 0;

#ifdef SPIDEY_STANDALONE
	// PS1 0x80720368: the beam destroys another big turret in its way
	CBody *pTurret = 0;
	if (PLAT_IS_SM2)
	{
		pTurret = M3dColij_LineToSphere(pPos, &end, &sphere, reinterpret_cast<CBody*>(G_BADDY_LIST), 0, 0x1000);
		if (pTurret && (pTurret->mType != 351 || pTurret == Mem_RecoverPointer(&this->mOwner)))
			pTurret = 0;
		if (pTurret)
			end = sphere;
	}
#endif
	CBody *pBody = M3dColij_LineToSphere(pPos, &end, &sphere, G_MECHLIST_PLAYER, 0, 0x1000);
	if (pBody)
	{
		end = sphere;
		hitPlayer = 1;

		// hurt at most once every 120 ticks
		if (static_cast<u32>(G_TIMER_RELATED - this->mLastHitTime) > 0x78)
		{
			this->mLastHitTime = G_TIMER_RELATED;

			SHitInfo info;
			info.field_8 = static_cast<u16>(this->field_4C);
			info.field_C.vx = 0;
			info.field_C.vy = 0;
			info.field_C.vz = 0;
			info.field_0 = 6;
			info.field_4 = 27;
#ifdef SPIDEY_STANDALONE
			// 27 is the steady damage of the heat there, it never kills
			if (PLAT_IS_SM2)
				info.field_4 = 25;
#endif
			pBody->Hit(&info);
		}
	}
#ifdef SPIDEY_STANDALONE
	else if (pTurret)
	{
		SHitInfo info;
		memset(static_cast<void*>(&info), 0, sizeof(info));
		info.field_0 = 6;
		info.field_4 = 25;
		info.field_8 = 0x400;
		pTurret->Hit(&info);
	}
#endif
#ifdef SPIDEY_STANDALONE
	else if (hitWorld && !PLAT_IS_SM2)
#else
	else if (hitWorld)
#endif
	{
		CVector spot;
		spot.vx = 0;
		spot.vy = 0;
		spot.vz = 0;

		// somewhere between the last hit and this one
		if (this->mHaveLastHit)
			spot = this->mLastHit + (((end - this->mLastHit) * Rnd(256)) >> 8);
		else
			spot = end;

		this->mLastHit = end;
		this->mHaveLastHit = 1;

		if (G_LINE_INFO.Normal.vy < 0)
		{
			CSmokeGenerator *pSmoke = new CSmokeGenerator(
					&spot, 1, 2, 128, 0, 0, 5, 20, 1000, 700);
			pSmoke->mFrigDeltaZ = 0;
		}
	}

#ifdef SPIDEY_STANDALONE
	// PS1 0x80720368: smoke at everything the beam hits
	if (PLAT_IS_SM2 && (hitPlayer || pTurret || hitWorld))
	{
		CVector spot = end;
		if (this->mHaveLastHit)
			spot = this->mLastHit + (((end - this->mLastHit) * Rnd(256)) >> 8);
		this->mLastHit = end;
		this->mHaveLastHit = 1;

		CSmokeGenerator *pSmoke = new CSmokeGenerator(
				&spot, 1, 2, 100, 0, 128, 5, 20, 1000, 700);
		pSmoke->mFrigDeltaZ = 0;
	}
#endif

	i32 numPoints = this->mpRibbon->mNumPoints;

	CVector step = (end - *pPos) / (numPoints - 1);
	CVector cur = *pPos;

	i32 i;
	for (i = 0; i < numPoints; i++)
	{
		this->mpRibbon->mpPoints[i].Pos = cur;
		this->mpRibbonCore->mpPoints[i].Pos = cur;
		cur += step;
	}

	print_if_false(this->mpRibbon && this->mpRibbonCore, "No ribbons");

	for (i = 0; i < this->mpRibbon->mNumPoints; i++)
	{
		i32 v = Rnd(256);
		*reinterpret_cast<u32*>(&this->mpRibbonCore->mpPoints[i].r) =
			(255 * v) | (65280 * v) | ((255 * v) >> 8);
	}

	this->mAlive = 1;

	return hitPlayer != 0;
}

// @NotOk
// Behaviour follows the original (0x4E4F20), 166 mnemonic diffs left.
// The burst sweeps the laser from one side of Spidey to the other in 90 ticks.
void CTurret::CalculateBurstCharacteristics(void)
{
	CVector delta = (G_MECHLIST_PLAYER->mPos - this->mPos) >> 12;

	VECTOR dir;
	dir.vx = delta.vx;
	dir.vy = delta.vy;
	dir.vz = delta.vz;
	VectorNormal(&dir, &dir);

	CVector perpA;
	perpA.vx = 0;
	perpA.vy = 0;
	perpA.vz = 0;
	CVector perpB;
	perpB.vx = 0;
	perpB.vy = 0;
	perpB.vz = 0;
	Utils_CalcPerps(reinterpret_cast<CVector*>(&dir), &perpA, &perpB);

	i32 angle = Rnd(4096);

	i32 c = Cosine(angle & 0xFFF);
	i32 s = Sine(angle & 0xFFF);
	CVector sideB = c * ((perpB * 256) >> 12);
	CVector sideA = s * ((perpA * 256) >> 12);
	this->field_324 = (G_MECHLIST_PLAYER->mPos + sideA) + sideB;

	angle = (angle - 2048) & 0xFFF;
	c = Cosine(angle);
	s = Sine(angle);
	sideB = c * ((perpB * 256) >> 12);
	sideA = s * ((perpA * 256) >> 12);
	CVector end = (G_MECHLIST_PLAYER->mPos + sideA) + sideB;

	this->field_330 = (end - this->field_324) / 90;
}

// @Ok
// @Matching
// Turns the gun joint towards field_344.
void CTurret::PointAtTarget(void)
{
	CVector hook;
	hook.vx = 0;
	hook.vy = 0;
	hook.vz = 0;
	CSVector aim;

	M3dUtils_GetHookPosition(reinterpret_cast<VECTOR*>(&hook), this, 0);
	Utils_CalcAim(&aim, &hook, &this->field_344);
	aim.vy = static_cast<i16>((aim.vy - this->mAngles.vy) & 0xFFF);

	// the gun angles, their velocity and acceleration
	Utils_TurnTowards(
			*reinterpret_cast<CSVector*>(&this->field_35C),
			reinterpret_cast<CSVector*>(&this->field_362),
			reinterpret_cast<CSVector*>(&this->field_368),
			aim,
			50);

	if (!this->mpJoints)
		this->ApplyPose(gTurretPose);

	this->mpJoints[1].Angles.vy = this->field_35E;
	this->mpJoints[1].Angles.vx = this->field_35C;
}

// @NotOk
// Behaviour follows the original (0x4E5200), 161 mnemonic diffs left.
// realRegisterArr[0] is the timer, realRegisterArr[1] counts bursts.
void CTurret::ProcessPattern(void)
{
	if (this->field_31C.bothFlags)
	{
		if (this->field_31C.bothFlags != 1)
			print_if_false(0, "Bad pattern");
		return;
	}

	i32 v;

	switch (this->dumbAssPad)
	{
		case 0:
		{
			i32 height = Utils_GetGroundHeight(&this->mPos, 0, 4096, 0);
			if (height != -1)
				this->mPos.vy = height - 901120;

			print_if_false(1, "Bad register index");
			this->realRegisterArr[0] = 0;
			this->dumbAssPad++;
		}
		// fall through

		case 1:
			// wait until Spidey is close for a while
			if (G_MECHLIST_PLAYER && this->mPlayerDist < 0x1194 && !G_MECHLIST_PLAYER->field_57C)
			{
				CPlayer *pPlayer = G_MECHLIST_PLAYER;
				if (!pPlayer->IsDead())
				{
					this->field_378 = pPlayer;
					this->field_218 |= 0x10;
				}

				print_if_false(1, "Bad register index");
				v = this->realRegisterArr[0] + this->field_80;
				if (v <= 120)
				{
					print_if_false(1, "Bad register index");
					this->realRegisterArr[0] = static_cast<i16>(v);
				}
				else
				{
					this->CalculateBurstCharacteristics();
					this->field_344 = this->field_324;
					this->field_218 = (this->field_218 & ~0x1C) | 4;
					this->dumbAssPad++;
					print_if_false(1, "Bad register index");
					this->realRegisterArr[0] = 30;
					print_if_false(1, "Bad register index");
					this->realRegisterArr[1] = 0;
				}
			}
			else
			{
				this->field_218 &= ~0x1C;
				print_if_false(1, "Bad register index");
				this->realRegisterArr[0] = 0;
			}
			break;

		case 2:
			// hold on the start of the sweep, then turn the laser on
			this->field_344 = this->field_324;
			this->field_218 |= 4;
			print_if_false(1, "Bad register index");
			v = this->realRegisterArr[0] - this->field_80;
			if (v > 0)
			{
				print_if_false(1, "Bad register index");
				this->realRegisterArr[0] = static_cast<i16>(v);
			}
			else
			{
				print_if_false(1, "Bad register index");
				this->realRegisterArr[0] = 0;
				this->dumbAssPad++;
				this->field_33C = 1;
			}
			break;

		case 3:
			print_if_false(1, "Bad register index");
			v = this->realRegisterArr[0] + this->field_80;
			if (v <= 90)
			{
				print_if_false(1, "Bad register index");
				this->realRegisterArr[0] = static_cast<i16>(v);
				this->field_344 = this->field_324 + (v * this->field_330);
				this->field_218 |= 4;
			}
			else
			{
				this->field_33C = 0;
				print_if_false(1, "Bad register index");
				this->realRegisterArr[0] = 0;
				print_if_false(1, "Bad register index");
				i32 bursts = this->realRegisterArr[1] + 1;
				print_if_false(1, "Bad register index");
				if (bursts >= 1)
				{
					this->realRegisterArr[0] = 0;
					this->dumbAssPad -= 2;
				}
				else
				{
					this->realRegisterArr[1] = static_cast<i16>(bursts);
					this->CalculateBurstCharacteristics();
					this->field_344 = this->field_324;
					this->field_218 = (this->field_218 & ~0x1C) | 4;
					print_if_false(1, "Bad register index");
					this->realRegisterArr[0] = 30;
					this->dumbAssPad--;
				}
			}
			break;

		default:
			print_if_false(0, "Bad subpattern");
			break;
	}
}

// @Ok
// @Matching
void CTurret::DeleteStuff(void)
{
	CTurretLaser *pLaser = reinterpret_cast<CTurretLaser*>(Mem_RecoverPointer(&this->field_370));
	if (pLaser)
	{
		delete pLaser;
		this->field_370.pWhatever = 0;
	}

	if (this->field_340)
	{
		SFX_Stop(this->field_340);
		this->field_340 = 0;
	}
}

// @NotOk
// Behaviour follows the original (0x4E49F0), 128 mnemonic diffs left.
void CTurret::AI(void)
{
	u16 input = this->mInputFlags;
	this->field_214 = input;
	if (input & 1)
	{
		this->field_210++;
		this->mInputFlags = input & 0xFFFE;
	}

	if (this->pMessage)
		this->CleanUpMessages(1, 0);

	if (!this->field_20D)
	{
		this->mFlags |= 4;
		this->field_20D = 1;
		this->RunAnim(0, 0, -1);
	}

	this->ProcessPattern();

	if (!(this->mFlags & 4))
	{
		M3d_BuildTransform(this);
		return;
	}

	if (this->field_218 & 0x10)
	{
		this->field_344 = this->field_378->mPos;
		this->PointAtTarget();
	}
	else if (this->field_218 & 4)
	{
		this->PointAtTarget();
	}

	CSVector *pAngles = reinterpret_cast<CSVector*>(&this->field_35C);
	CSVector *pAngVel = reinterpret_cast<CSVector*>(&this->field_362);
	CSVector *pAngAcc = reinterpret_cast<CSVector*>(&this->field_368);

	*pAngles += *pAngVel;
	pAngles->Mask();
	*pAngVel += *pAngAcc;
	*pAngVel %= this->mAngFric;
	pAngVel->KillSmall();

	this->ApplyPose(gTurretPose);

	CTurretLaser *pLaser = reinterpret_cast<CTurretLaser*>(Mem_RecoverPointer(&this->field_370));

	if (this->field_33C)
	{
		if (!pLaser)
		{
			pLaser = new CTurretLaser();
			this->field_370 = Mem_MakeHandle(pLaser);
			this->field_340 = SFX_PlayPos(0x81C3, &this->mPos, 0);
		}

		CSVector dir;
		dir.vx = this->field_35C;
		dir.vy = static_cast<i16>(this->mAngles.vy + this->field_35E);
		dir.vz = 0;

		// the original computes hook + aim too and never uses it
		CVector aim;
		aim.vx = 0;
		aim.vy = 0;
		aim.vz = 0;
		Utils_GetVecFromMagDir(&aim, 4500, &dir);

		CVector hook;
		hook.vx = 0;
		hook.vy = 0;
		hook.vz = 0;
		M3dUtils_GetHookPosition(reinterpret_cast<VECTOR*>(&hook), this, 1);
		CVector unused = hook + aim;

		pLaser->SetPos(&hook, &dir);
	}
	else if (pLaser)
	{
		delete pLaser;
		this->field_370.pWhatever = 0;

		if (this->field_340)
		{
			SFX_Stop(this->field_340);
			this->field_340 = 0;
		}
	}
}

// @NotOk
// Behaviour follows the original (0x4E4C70), 130 mnemonic diffs left.
i32 CTurret::Hit(SHitInfo* pInfo)
{
	if (static_cast<i16>(this->mHealth) <= 0)
		return 1;

	// only hits with flag 4 hurt it
	if (!(pInfo->field_0 & 4))
		return 1;

	this->mHealth -= pInfo->field_8;
	if (static_cast<i16>(this->mHealth) > 0)
		return 1;

	CVector pos = this->mPos;
	pos.vy += 0x80000;

	new CWibbling3DExplosion(&pos, "expgrnd", 1, 0, 2250, 800, 192, 2, 8, 0, 0);
	new CWibbling3DExplosion(&pos, "expgrnd", 1, 0, 2250, 400, 128, 2, 10, 10, 8);
	new CWibbling3DExplosion(&pos, "expgrnd", 1, 2, 2250, 400, 128, 2, 10, 10, 8);

	M3dUtils_GetHookPosition(reinterpret_cast<VECTOR*>(&pos), this, 3);
	CVector vel;
	vel.vx = 0;
	vel.vy = -65536;
	vel.vz = 0;
	new CTurretChunk(&this->mPos, &this->mAngles, &vel);

	M3dUtils_GetHookPosition(reinterpret_cast<VECTOR*>(&pos), this, 2);
	new CTurretBase(&pos, &this->mAngles);

	SFX_PlayPos(0x81C2, &this->mPos, 0);
	this->CBaddy::Die(0);

	return 1;
}

void validate_CTurret(void)
{
	VALIDATE(CTurret, field_33C, 0x33C);
	VALIDATE_SIZE(CTurret, 0x37C);

	VALIDATE(CTurret, field_324, 0x324);
	VALIDATE(CTurret, field_340, 0x340);
	VALIDATE(CTurret, field_370, 0x370);
	VALIDATE(CTurret, field_344, 0x344);
	VALIDATE(CTurret, field_378, 0x378);
}

void validate_CTurretBase(void)
{
		VALIDATE_SIZE(CTurretBase, 0xFC);

		VALIDATE(CTurretBase, field_F8, 0xF8);
}

void validate_CTurretChunk(void)
{
	VALIDATE_SIZE(CTurretChunk, 0xFC);

	VALIDATE(CTurretChunk, field_F8, 0xF8);
}

void validate_CTurretLaser(void)
{
		VALIDATE_SIZE(CTurretLaser, 0x64);

		VALIDATE(CTurretLaser, field_4C, 0x4C);
		VALIDATE_SIZE(CTurretSteam, 0x68);
		VALIDATE(CTurretLaser, mpRibbon, 0x3C);
		VALIDATE(CTurretLaser, mLastHit, 0x58);

}

// @Bogus
// The class is complete now. The two relocatable module hooks install our
// Turret_CreateTurret, so the Windows DLL runs this CTurret code.
void patch_turret(void)
{
	PATCH_PUSH_RET(0x004E3B00, Turret_RelocatableModuleInit);
	PATCH_PUSH_RET(0x004E3B20, Turret_RelocatableModuleClear);
}

