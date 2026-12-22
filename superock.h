#pragma once

#ifndef SUPEROCK_H
#define SUPEROCK_H

#include "export.h"
#include "baddy.h"
#include "reloc.h"
#include "bit.h"

class CShellSuperDocOckElectrified;
class CPlayer;


class CSuperDocOck : public CBaddy {

public:
	EXPORT CSuperDocOck(i16*, i32);
	EXPORT virtual ~CSuperDocOck(void);

	EXPORT void DoPhysics(void);
	EXPORT void RenderClaws(void);
	EXPORT void KillAllCommandBlocks(void);
	EXPORT i32* KillCommandBlock(i32*);
	EXPORT i32* GetNewCommandBlock(u32);

	EXPORT void PlaySingleAnim(u32, i32, i32);
	EXPORT void Initialise(void);
	EXPORT void Gloat(void);
	EXPORT void PlayIdleOrGloatAnim(void);

	EXPORT void CreateExplosion(i32, i32);
	EXPORT void HangAndGetBeaten(void);
	EXPORT void PlaySounds(void);
	EXPORT void UniformCurveTesselator(CVector*, u32, SSimpleRibbonParams*);
	EXPORT void BuildArms(void);
	EXPORT void TrackArm(u32, u32, i32);
	EXPORT void DoMGSShadow(void);
	EXPORT void PlayXA(i32, i32, i32);
	EXPORT void HitPlayer(i32);
	EXPORT void FourArmStandardAttack(void);
	EXPORT void ThreeArmStandardAttack(void);
	EXPORT void TwoArmStandardAttack(void);
	EXPORT void OneArmStandardAttack(void);
	EXPORT void ZeroArmStandardAttack(void);
	EXPORT void SynthesizeAnalogueInput(void);
	EXPORT void GetNextTargetNode(void);
	EXPORT void FourArmCloseAttack(void);
	EXPORT void ThreeArmCloseAttack(void);
	EXPORT void SelectNextChaseAnim(void);
	EXPORT void ChasePlayer(void);
	EXPORT void TakeHit(void);
	EXPORT void DieDocOck(void);
	EXPORT void FollowDirections(void);
	EXPORT virtual void AI(void) OVERRIDE;

	EXPORT virtual void Shouldnt_DoPhysics_Be_Virtual(void);
	EXPORT virtual i32 Hit(SHitInfo*);

	// boss HUD bar animation frame and its timer
	i32 field_324;
	i32 field_328;

	CVector field_32C;

	// set while the intro script runs
	u8 field_338;

	PADDING(0x33C-0x338-1);

	// intro script, see SynthesizeAnalogueInput
	i32 field_33C;
	u8 field_340;

	PADDING(0x344-0x340-1);

	i16* field_344;
	i32* field_348;
	i32 field_34C;
	i32 field_350;

	// side he faces now and the one the next chase node wants
	u8 field_354;
	u8 field_355;

	PADDING(0x358-0x355-1);

	// node pulsed when he keeps his back to the player
	i32 field_358;
	i32 field_35C;

	CShellSuperDocOckElectrified* field_360;
	// footstep sounds already played in this animation
	i32 field_364;
	// current chase node
	i32 field_368;

	// he speeds up when the player is further than this
	i32 field_36C;
	// target and current speed
	i32 field_370;
	i32 field_374;

	// electric charge, drives the HUD bar
	i32 field_378;
	i32 field_37C;

	PADDING(0x39C-0x37C-4);

	// bezier step of the arm ribbons, 4096 / 9
	i32 field_39C;

	CQuadBit* field_3A0;

	// arm hit points, filled by nobody, see the attacks
	i32 field_3A4[4];
	CVector* field_3B4[4];
	i32 field_3C4[4];

	i32 field_3D4;
	// arms left
	i32 field_3D8;

	PADDING(0x3E0-0x3D8-4);

	// attack time
	i32 field_3E0;

	// claw animation toggles of the close attacks
	i32 field_3E4;
	i32 field_3E8;

	i32 field_3EC;
	// player callback saved during a close attack
	void (*field_3F0)(CPlayer*);

	CBody* field_3F4[4];
	CSimpleTexturedRibbon* field_404[4];
};


void validate_CSuperDocOck(void);
EXPORT void SuperDocOck_CreateSuperDocOck(const u32 *stack, u32 *result);
EXPORT void SuperDocOck_RelocatableModuleInit(reloc_mod *);
EXPORT void SuperDocOck_RelocatableModuleClear(void);
EXPORT void SuperDocOck_DisplayProgressBars(const u32*, u32*);

void patch_superock(void);
#endif
