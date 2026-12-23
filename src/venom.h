#pragma once

#ifndef VENOM_H
#define VENOM_H

#include "export.h"
#include "baddy.h"
#include "reloc.h"

class CSwinger;
class CWeb;
class CPlayer;
struct SHook;

class CVenomHitSpark : public CQuadBit
{
	public:
		EXPORT CVenomHitSpark(const CVector *);
		EXPORT virtual ~CVenomHitSpark(void) OVERRIDE;

		EXPORT virtual void Move(void) OVERRIDE;
};

// Vtable 0x53C6A8. The web-like goo CVenom wraps around Spidey in the close
// grab (CVenom::ImmediateAttack).
class CVenomWrap : public CNonRenderedBit
{
	public:
		EXPORT CVenomWrap(CSuper*, SHook*);
		EXPORT virtual ~CVenomWrap(void) OVERRIDE;
		EXPORT virtual void Move(void) OVERRIDE;
		EXPORT void Die(void);

		SHandle field_3C;
		CQuadBit *mpQuads[4];
		SHook *mpHooks;
		i32 mRadius;
};

// Vtable 0x53C6B0. Goo sparks on Venom while he is hit by electricity.
class CVenomElectrified : public CNonRenderedBit
{
	public:
		EXPORT CVenomElectrified(CSuper*);
		EXPORT virtual ~CVenomElectrified(void) OVERRIDE;
		EXPORT virtual void Move(void) OVERRIDE;

		SHandle field_3C;
		i32 field_44;
};

class CVenom : public CBaddy 
{

	public:

		EXPORT CVenom(i32*, i32);
		EXPORT virtual ~CVenom(void) OVERRIDE;
		EXPORT virtual void AI(void) OVERRIDE;
		EXPORT virtual i32 Hit(SHitInfo *) OVERRIDE;

		EXPORT void FollowDirections(void);
		EXPORT void SynthesizeAnalogueInput(void);
		EXPORT void CheckSlideParams(void);
		EXPORT i32 ScanNodesForJumpTarget(void);
		EXPORT void CalculateJumpPositionArray(CVector *, i32);

		EXPORT void GetTrapped(void);
		EXPORT void TakeHit(void);
		EXPORT void Jump(void);
		EXPORT void Wait(void);
		EXPORT void LookingToAttack(void);
		EXPORT void Walkabout(void);
		EXPORT void GoToSwitch(void);
		EXPORT void EnterFightMode(void);
		EXPORT void ImmediateAttack(void);
		EXPORT u32 CalculateGetWithinAttackRangePoint(void);
		EXPORT void GetWithinAttackRange(void);
		EXPORT void WebYankAndPunchAttack(void);
		EXPORT void StretchGrabChokeDropAttack(void);
		EXPORT void DoMGSShadow(void);

		EXPORT void Shouldnt_DoPhysics_Be_Virtual(void);
		EXPORT void DoPhysics(void);

		EXPORT i32* KillCommandBlock(i32*);
		EXPORT void KillAllCommandBlocks(void);
		EXPORT i32* GetNewCommandBlock(u32);

		EXPORT u8 TugImpulse(CVector *, CVector *, CVector *);
		EXPORT void PlayNextFootstepSFX(void);
		EXPORT i32 GetTargetPosFromNode(CVector *, i32);
		EXPORT void Lookaround(void);
		EXPORT void TugWeb(void);
		EXPORT void AdjustWaterModel(void);
		EXPORT void PulseL6A4Node(bool);
		EXPORT void VenomDie(void);
		EXPORT void ResolveSwitchNodes(void);

		EXPORT virtual void CreateCombatImpactEffect(CVector *,i32) OVERRIDE;

		EXPORT virtual void EnterWaitState(void);
		EXPORT virtual void ExitWaitState(u32, u32);

		// footstep sounds already played in the walk anim
		i32 mFootstepFlags;

		// Chase-bar animation frame index (0-5), selects one of the six
		// "VenomChase_Bar_0X" textures. Read (never written) by
		// Venom_DisplayProgressBar (0x4E7E10: *(_DWORD*)(venom+0x328) used
		// to index the loaded texture array). Nothing in the decompiled
		// code so far writes it; presumably some other, not yet
		// decompiled, per-frame update advances it using field_32C below.
		i32 field_328;

		// Chase-bar animation time accumulator. Written by
		// Venom_DisplayProgressBar (0x4E7E10: venom->field_32C +=
		// venom->field_80, gated on gPostWaterEffect == 0); field_80 is
		// CBody's existing per-frame delta field. Never read back in that
		// function, so its consumer (presumably whatever advances
		// field_328) is elsewhere, not yet decompiled.
		i32 field_32C;

		i32 field_330;

		CVenomElectrified *field_334;

		i32 field_338;
		u8 field_33C;
		u8 field_33D;

		SHandle field_340;
		i32 field_348;

		// set when the level script respawned Venom (submariner die path)
		u8 field_34C;
		// set while the chase script (SynthesizeAnalogueInput) drives him
		u8 field_34D;

		// frame counter of the current script command
		i32 field_350;
		// set while the script reader may read the next command
		u8 field_354;

		// cursor into the command list in the trigger data
		i16 *field_358;
		// linked list of running commands, the last dword is the next pointer
		i32 *field_35C;

		// node the head looks at
		i32 field_360;
		// node to restart from
		i32 field_364;

		// damage taken since the last stagger
		u32 field_368;
		// state and substate to go back to after TakeHit
		i32 field_36C;
		i32 field_370;
		// G_TIMER_RELATED of the last hit
		i32 field_374;

		// knockback time and velocity
		i32 field_378;
		CVector field_37C;

		// read (!= 0 check) by Panel_DisplayHealthBar (panel.cpp, offset 0x388
		// relative to a CBody* boss pointer) to pick between the default and
		// an alternate health-bar icon texture. Hit sets it to 30.
		i32 field_388;

		// jump path: length, points and current index
		i32 field_38C;
		CVector *field_390;
		u32 field_394;

		CSwinger *field_398;

		// chance (percent) to jump away instead of attacking
		i32 field_39C;
		// jump target
		CVector field_3A0;
		// outline brightness of the fade effect
		i32 field_3AC;

		// request from the level script, see EnterWaitState
		i32 field_3B0;
		i32 field_3B4;

		// bit mask and nodes of the switches in l6a4
		i32 field_3B8;
		i32 field_3BC[4];
		u32 field_3CC;
		CItem *field_3D0[4];

		// G_TIMER_RELATED when fight mode started
		i32 field_3E0;

		CVenomWrap *field_3E4;
		// where Spidey is held by the wrap
		CVector field_3E8;
		// a wall is close behind the throw
		u8 field_3F4;
		// Spidey's spin angle during the throw
		i32 field_3F8;
		// stretch attack timer
		i32 field_3FC;
		// stretched hand offset
		CVector field_400;
		// hand or web hook position
		CVector field_40C;
		// where Spidey is held in the choke
		CVector field_418;

		// Spidey's AI override before we replaced it
		void (*field_424)(CPlayer*);

		CWeb *field_428;
		i32 field_42C;

		// ground height under Venom, used by the shadow
		i32 field_430;
		CQuadBit *field_434;

		// last voice line of each kind, so it is not repeated
		u32 field_438;
		u32 field_43C;
		u32 field_440;
		u32 field_444;
		u32 field_448;
		u32 field_44C;
		u32 field_450;

		i32 field_454;
		i32 field_458;
		i32 field_45C;
		i32 field_460;
		i32 field_464;
		
		// @TODO venom has two secret virtual fucnctions
};

void validate_CVenom(void);
void validate_CVenomWrap(void);
void validate_CVenomElectrified(void);
void validate_CVenomHitSpark(void);

EXPORT void Venom_CreateVenom(const u32 *stack, u32 *result);
EXPORT void Venom_DisplayProgressBar(const u32*, u32*);

EXPORT void Venom_RelocatableModuleInit(reloc_mod *);
EXPORT void Venom_RelocatableModuleClear(void);

// installed in CPlayer::field_554 while Venom holds Spidey
EXPORT void SpideyGrabLickThrowAI(CPlayer *);
EXPORT void SpideyStretchGrabChokeDropAttackAI(CPlayer *);
EXPORT void SpideyWebYankPunchAI(CPlayer *);
void patch_venom(void);



#endif
