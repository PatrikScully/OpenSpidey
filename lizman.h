#pragma once

#ifndef LIZMAN_H
#define LIZMAN_H

#include "export.h"
#include "baddy.h"
#include "mem.h"
#include "reloc.h"
#include "bit.h"
#include "bit2.h"
#include "m3dcolij.h"

class CPlayer;

class CMessage;

class CLizMan : public CBaddy {
public:
	EXPORT CLizMan(i16*, i32);
	EXPORT virtual ~CLizMan(void);

	EXPORT virtual void SetParamByIndex(i32, i32);
	EXPORT virtual void CreateCombatImpactEffect(CVector*, i32);
	EXPORT virtual u8 Grab(CVector*);
	EXPORT virtual u8 TugImpulse(CVector*, CVector*, CVector*);
	EXPORT virtual i32 Hit(SHitInfo*);
	EXPORT virtual void AI(void);

	EXPORT void PlaySingleAnim(i16, i32, i32);
	EXPORT void StandStill(void);
	EXPORT void SwitchFromMatrixToEuler(void);
	EXPORT void StopClimbing(void);
	EXPORT int IsSafeToSwitchToFollowWaypoints(void);
	EXPORT void FlyAcrossRoom(void);
	EXPORT void ClearAttackFlags(void);
	EXPORT void HelpOutBuddy(CMessage*);
	EXPORT void RunToWhereActionIs(CVector*);
	EXPORT void SwitchFromEulerToMatrix(void);
	EXPORT void Acknowledge(void);
	EXPORT void Guard(void);
	EXPORT i32 ScanNearbyNodesForJumpTarget(void);
	EXPORT void CalculateJumpPositionArray(CVector*);
	EXPORT void DoLizmanPhysics(void);
	EXPORT void CheckFallBack(void);
	EXPORT i32 SetAnimMode(i32, i32);
	EXPORT i32 WallHitCheck(CVector&, CVector&, i32);
	EXPORT i32 GetLaunched(CVector&, i32, i32, i32);
	EXPORT i32 SetAttackFlags(void);
	EXPORT void WarnOtherLizMans(void);
	EXPORT void NewFootstepBit(const CVector&);
	EXPORT void UpdateFootstepBits(void);
	EXPORT void PlaySounds(void);
	EXPORT void HandleAnimationFollowOn(void);
	EXPORT void SlideFromHit(i32, i32, CVector&);
	EXPORT u8 DetermineFightState(void);
	EXPORT void SubwayFlyback(void);
	EXPORT void Fall(void);
	EXPORT void Jump(void);
	EXPORT void ClimbUp(void);
	EXPORT void ControlledDrop(void);
	EXPORT void GettingGrabbed(void);
	EXPORT void TakeHit(void);
	EXPORT void DieLizMan(i32);
	EXPORT void GetTrapped(void);
	EXPORT void GetWhippedLikeTheWhoreYouAre(void);
	EXPORT void GetYankedBySpidey(void);
	EXPORT void BackpedalPlease(void);
	EXPORT void ShootPlayer(void);
	EXPORT void AttackPlayer(void);
	EXPORT void ChasePlayer(void);
	EXPORT void FollowWaypoints(void);
	EXPORT void ProcessMessages(void);
	EXPORT void DoAISwitchLogic(void);

	i32 field_324;
	i32 field_328;			// level id
	i32 field_32C;

	// yaw and pitch spin while flying, FlyAcrossRoom uses the low word
	i32 field_330;
	i32 field_334;

	i32 field_338;
	i32 field_33C;			// yank pull
	i32 field_340;			// sound flags of the current anim
	i32 field_344;			// footstep print timer

	CQuadBit* field_348[8];	// footstep prints
	i32 field_368;			// next footstep slot

	SHandle hLizHandle;
	u32 field_374;			// time the player was last seen

	i32 field_378;
	i32 field_37C;
	i32 field_380;			// frame mask for the next fight check

	// owned by the lizard man, freed by ~CLizMan
	CBit* field_384;
	CVector* field_388;		// throw points while whipped

	i32 field_38C;
	u8 field_390;			// climbing
	u8 field_391;
	PADDING(2);
	i32 field_394;			// flags rebuilt every frame

	i32 field_398;			// highest safe fall
	u8 field_39C;			// attack flags
	u8 field_39D;			// attack slot bit
	u8 field_39E;			// attack count
	u8 field_39F;			// attack direction slot
	u8 field_3A0;
	u8 field_3A1;			// double swipe
	u8 field_3A2;			// draw trail on hook 3
	u8 field_3A3;			// draw trail on hook 2
	CSmokeTrail* field_3A4;
	CSmokeTrail* field_3A8;

	i32 field_3AC;
	i32 field_3B0;
	CVector* field_3B4;
};

class CLizSpitSplat : public CQuadBit
{
public:
	EXPORT CLizSpitSplat(const CVector&, const SVECTOR&);
	EXPORT virtual void Move(void);

	i32 field_84;			// size it grows to
	i32 field_88;			// size now
	CVector field_8C;		// centre
	CVector field_98;		// first half edge
	CVector field_A4;		// second half edge
};

class CLizSpitDroplet : public CGLine
{
public:
	EXPORT CLizSpitDroplet(const CVector&, const CVector&, SLineInfo*);
	EXPORT virtual void Move(void);

	i32 field_5C;			// there is a floor below
	i32 field_60;			// floor height
	CSVector field_64;		// floor normal
};

// The venom ball of CLizMan::ShootPlayer, vtable 0x53B9F0
class CLizManSpit : public CBody
{
public:
	EXPORT CLizManSpit(CVector&, const CSVector&, i32, i32);
	EXPORT virtual ~CLizManSpit(void);
	EXPORT virtual void AI(void);
	EXPORT void MakeFlashAndDie(void);
	EXPORT void InterpolateCollision(void);

	PADDING(4);

	i32 field_F8;			// time of the last step
	CPlayer** field_FC;		// who it can hit
	CSmokeTrail* field_100;
	i16 field_104;
	PADDING(2);
	i32 field_108;			// speed
	i32 field_10C;			// time flown
	i32 field_110;			// time until it hits the level
	CVector field_114;		// direction
	SLineInfo mLineInfo;
	u8 field_1C4;
	PADDING(3);
};

void validate_CLizMan(void);
EXPORT void LizMan_RelocatableModuleInit(reloc_mod *);
EXPORT void LizMan_RelocatableModuleClear(void);
EXPORT void LizMan_CreateLizMan(const u32*, u32*);

void patch_lizman(void);

#endif
