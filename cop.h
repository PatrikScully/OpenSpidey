#pragma once

#ifndef COP_H
#define COP_H

#include "export.h"
#include "baddy.h"
#include "mem.h"
#include "m3dutils.h"
#include "weapons.h"
#include "message.h"
#include "bit2.h"
#include "reloc.h"


class CCop : public CBaddy {

public:
	EXPORT CCop(i16*, i32);
	EXPORT virtual ~CCop(void);

	EXPORT void PlaySounds(void);
	EXPORT void BackpedalPlease(void);
	EXPORT void TakeHit(void);
	EXPORT void GetWhippedLikeTheWhoreYouAre(void);
	EXPORT i32 SetAnimMode(i32, i32);
	EXPORT i32 TooCloseToSpidey(void);
	EXPORT i32 DetermineFightState(void);
	EXPORT i32 SetAttackFlags(void);
	EXPORT void ProcessMessages(void);
	EXPORT void LookConfused(void);
	EXPORT void Guard(void);
	EXPORT void ClearAttackFlags(void);
	EXPORT void LookForPlayer(void);
	EXPORT i32 GetLaunched(CVector*, i32, i32, i32);
	EXPORT i32 SpideyAnimUppercut(void);
	EXPORT void HelpOutBuddy(CMessage *);
	EXPORT void RunToWhereTheActionIs(CVector*);
	EXPORT void SetAttacker(void);
	EXPORT void PlayHitWallSound(void);
	EXPORT void StandStill(void);
	EXPORT void DieAfterFlyingAcrossRoom(void);
	EXPORT void StopShooting(void);
	EXPORT void WarnOtherCops(void);
	EXPORT i32 TryAddingCollidePointToPath(CVector *);
	EXPORT void GetAttackPosition(CVector*);
	EXPORT void DrawBarrelFlash(CVector*, CVector *, SLineInfo *, u8, u8, u8);
	EXPORT void SetUpLaser(CGPolyLine**, CVector*, CVector*);
	EXPORT void CheckToShoot(i32, i32);
	EXPORT void Acknowledge(void);
	EXPORT i32 WallHitCheck(CVector*, CVector*, i32);
	EXPORT void CheckFallBack(void);
	EXPORT void AutoAimPlease(CVector*, CVector*, CVector*, i32);
	EXPORT i32 LaserCollision(SLineInfo*, CVector*, i32);
	EXPORT i32 DrawLaserSiteThingieForAlternateModel(i32);
	EXPORT i32 DrawLaserSiteThingie(i32, CBaddy*);
	EXPORT void ShootPlayer(void);
	EXPORT void DieCop(i32);
	EXPORT void Fall(void);
	EXPORT void GettingGrabbed(void);
	EXPORT void GetTrapped(void);
	EXPORT void GetYankedBySpidey(void);
	EXPORT void FlyAcrossRoom(void);
	EXPORT void SlideFromHit(i32, i32, CVector&);
	EXPORT virtual i32 Hit(SHitInfo*);
	EXPORT i32 ShouldIShootPlayer(void);
	EXPORT void Caution(void);
	EXPORT void ChasePlayer(i32);
	EXPORT void FollowWaypoints(void);
	EXPORT void AttackPlayer(void);
	EXPORT void DoAISwitchLogic(void);
	EXPORT virtual void AI(void);

	EXPORT virtual void CreateCombatImpactEffect(CVector*, i32);
	EXPORT virtual u8 TugImpulse(CVector*, CVector*, CVector*);
	EXPORT virtual void Victorious(void);
	EXPORT virtual void SetParamByIndex(i32, i32);
	EXPORT virtual u8 Grab(CVector*);
	EXPORT virtual void SetCopType(i32);

	i32 field_324;

	// timer, set after a wall hit in FlyAcrossRoom
	i32 field_328;
	i32 field_32C;
	// pitch and yaw speed while the cop flies and spins
	i32 field_330;
	i32 field_334;
	i32 field_338;
	i32 field_33C;

	i32 field_340;

	PADDING(0xC-4);

	SHandle field_34C;

	// chase counter, also the web strand count while trapped
	i32 field_354;
	i32 field_358;
	i32 field_35C;

	i32 field_360;
	i32 field_364;
	i32 field_368;
	i32 field_36C;
	i32 field_370;
	i32 field_374;

	PADDING(0x37C - 0x374 - 4);
	i32 field_37C;

	CGPolyLine* field_380;
	CVector* field_384;

	// last height the gun aimed at
	i32 field_388;
	i32 field_38C;

	u8 field_390;
	u8 field_391;
	u8 field_392;
	u8 endPad[0x394 - 0x392 - 1];
};

class CCopPing : public CSimpleAnim
{
	public:
		EXPORT CCopPing(CSuper*, SHook*);
		EXPORT virtual ~CCopPing(void);

		EXPORT void Move(void);
		EXPORT void SetPosition(void);

		SHandle field_70;
		SHook field_78;
};

class CCopBulletTracer : public CNonRenderedBit
{
	public:
		EXPORT CCopBulletTracer(CVector*, CVector*, CSuper*, SLineInfo*, u8, u8, u8);
		EXPORT virtual ~CCopBulletTracer(void);

		EXPORT void SetWidth(void);

		EXPORT virtual void Move(void) OVERRIDE;

		CGouraudRibbon *mpRibbon;
		CGouraudRibbon *mpRibbon2;
		u32 mMaxWidth;

};

class CCopLaserPing : public CQuadBit
{
	public:
		EXPORT CCopLaserPing(CVector*, CVector*, CVector*, u8, u8, u8);
		EXPORT virtual ~CCopLaserPing(void);
		EXPORT virtual void Move(void);
		
		i32 field_84;

		CVector field_88;
		CVector field_94;
		CVector field_A0;
};


void validate_CCop(void);
void validate_CCopPing(void);
void validate_CCopBulletTracer(void);
void validate_CCopLaserPing(void);

EXPORT void Cop_CreateCop(const u32 *stack, u32 *result);
EXPORT void CreateCopRicochet(SLineInfo *,u8,u8,u8);
EXPORT void Cop_RelocatableModuleInit(reloc_mod*);
EXPORT void Cop_RelocatableModuleClear(void);

void patch_cop(void);

#endif
