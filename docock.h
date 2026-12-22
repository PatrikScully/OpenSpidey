#pragma once

#ifndef DOCOCK_H
#define DOCOCK_H

#include "export.h"
#include "baddy.h"
#include "reloc.h"
#include "bit.h"
#include "switch.h"

class CDocOc : public CBaddy {

public:
	EXPORT CDocOc(i16*, i32);
	EXPORT virtual ~CDocOc(void);

	EXPORT void RenderClaws(void);
	EXPORT void PlaySingleAnim(u32, i32, i32);
	EXPORT void Gloat(void);
	EXPORT void PlayIdleOrGloatAnim(void);
	EXPORT void KillAllCommandBlocks(void);
	EXPORT i32* GetNewCommandBlock(u32);

	EXPORT i32* KillCommandBlock(i32*);
	EXPORT void TakeHit(void);
	EXPORT void CalculateStage(void);
	EXPORT void HangAndGetBeaten(void);
	EXPORT void Initialise(void);
	EXPORT void ResolveSwitches(void);
	EXPORT void UniformCurveTesselator(CVector*, u32, SSimpleRibbonParams*);
	EXPORT void BuildArms(void);
	EXPORT void TrackArm(u32, u32, i32);
	EXPORT void DoArmCollision(void);
	EXPORT void PlayXA(i32, i32, i32);
	EXPORT void PlaySounds(void);
	EXPORT void SynthesizeAnalogueInput(void);
	EXPORT void FollowDirections(void);
	EXPORT void SelectAttack(void);
	EXPORT void HitPlayer(i32);
	EXPORT void AttackTick(void);
	EXPORT void ZeroArmStandardAttack(void);
	EXPORT void ThreeArmStandardAttack(void);
	EXPORT void TwoArmStandardAttack(void);
	EXPORT void OneArmStandardAttack(void);
	EXPORT void FourArmStandardAttack(void);
	EXPORT virtual i32 Hit(SHitInfo*) OVERRIDE;
	EXPORT virtual void AI(void) OVERRIDE;

	// index into field_334, the position the boss turns to
	i32 field_324;
	// turn target used instead of the player when field_218 & 4
	CVector field_328;

	// position history of the turn target, newest first
	CVector field_334[30];

	// camera was zoomed for a player in the air
	u8 field_49C;
	// intro script is still playing
	u8 field_49D;

	PADDING(0x4A0-0x49D-1);

	// script delay timer
	i32 field_4A0;
	// script reader is running
	u8 field_4A4;

	PADDING(0x4A8-0x4A4-1);

	i16* field_4A8;
	i32* field_4AC;

	// value of the last type 8 command block
	i32 field_4B0;
	// node to move to when the intro is skipped
	i32 field_4B4;

	i32 field_4B8;

	// read (!= 0 check) by Panel_DisplayHealthBar (panel.cpp, offset 0x4BC
	// relative to a CBody* boss pointer) to pick between the default and
	// an alternate health-bar icon texture; set to 30 by Hit.
	i32 field_4BC;

	// timer for the damage the player takes while field_AD4 is set
	i32 field_4C0;

	i32 field_4C4;

	PADDING(0x4EC-0x4C4-4);

	i32 field_4EC;
	i32 field_4F0;

	i32 field_4F4;
	i32 field_4F8;

	CSwitch* field_4FC[4];

	CVector field_50C;
	i32 field_518;

	PADDING(0x520-0x518-4);

	// per arm, which of the 19 spine points can hit (0x80000000 = first frame)
	i32 field_520[4];

	// previous positions of those points
	CVector* field_530[4];

	// which points touched the player this frame
	i32 field_540[4];

	i32 field_550;
	// switches left
	i32 field_554;

	i32 field_558;

	i32 field_55C;

	PADDING(0x568-0x55C-4);

	i32 field_568;

	PADDING(0x570-0x568-4);

	CBody* field_570[4];
	CSimpleTexturedRibbon* field_580[4];
};


void validate_CDocOc(void);
EXPORT void DocOck_CreateDocOck(const u32 *stack, u32 *result);
EXPORT void DocOck_RelocatableModuleClear(void);
EXPORT void DocOck_RelocatableModuleInit(reloc_mod *);

void patch_docock(void);

#endif
