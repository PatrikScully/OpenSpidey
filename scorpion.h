#pragma once

#ifndef SCORPION_H
#define SCORPION_H

#include "export.h"
#include "baddy.h"
#include "reloc.h"
#include "shell.h"


// The tail geometry buffer CScorpion::InitialiseTailPSX (0x00489050) hangs off
// the tail item (CScorpion::mpTailGeometry). Only the three parts named here
// are known: CScorpion::TailRenderer (0x00489810) rebuilds them every frame,
// one ring of four vertices and four normals per tail node. The rest of the
// buffer is model header data nothing in the repo reads yet.
struct STailGeometry
{
	PADDING(0xC);

	// (min << 16) | max of the tail bounding box in world units >> 12,
	// relative to the tail item's own position
	i32 BoundsX;
	i32 BoundsY;
	i32 BoundsZ;

	PADDING(0x1C-0x14-4);

	SVECTOR Vertices[23*4];
	SVECTOR Normals[23*4];
};


class CQuadBit;
struct SHook;

class CScorpion : public CBaddy {
	public:

		EXPORT CScorpion(i16 *,i32);
		EXPORT CScorpion(void);
		EXPORT virtual ~CScorpion(void);
		EXPORT void NextRoom(void);
		EXPORT void* GetCurrentTarget(void);
		EXPORT CSuper* FindJonah(void);
		EXPORT i32 SetJonahHandle(SHandle*);
		EXPORT void DoIntroSequence(void);
		EXPORT void Gloat(void);
		EXPORT void DetermineTarget(void);
		EXPORT void TakeHit(void);
		EXPORT void GetTrapped(void);
		EXPORT void PlayXA_NoRepeat(i32, i32, i32, i32*, CBody*);
		EXPORT i32 ScorpPathCheck(CVector*, CVector*, CVector*, i32);
		EXPORT i32 PathLooksGood(CVector*);
		EXPORT u32 WhatShouldIDo(void);
		EXPORT void TargetPlayer(i32);
		EXPORT i32 GetEnvironmentalObjectTarget(void);

		// CBaddy vtable slot 17 (byte offset 0x44), the per frame "draw my own
		// extra geometry" hook. Display (main.cpp) calls it for every scorpion
		// on the baddy list, the same slot CDocOc and CSuperDocOck fill with
		// RenderClaws. The repo's CBaddy does not declare that slot yet (it
		// has 12 virtuals, the original has at least 16), so this is a plain
		// member for now.
		EXPORT void TailRenderer(void);

		EXPORT void UniformCurveTesselator(CVector* pCtrl, u32 n, CVector* pOut);
		EXPORT void InitialiseTailPSX(void);
		EXPORT void InitialiseTailSweepPSX(void);
		EXPORT void BuildTail(void);
		EXPORT void DoMGSShadow(void);
		EXPORT void SlideFromHit(i32 a2, i32 a3, CVector* pDir);
		EXPORT i32 SeeIfJumpIsPossible(void);
		EXPORT i32 DoJumpSubstate(void);
		EXPORT void MoveAnywhere(void);
		EXPORT void GetOutOfPath(void);
		EXPORT i32 GonnaHitWallGuts(i32 a2);
		EXPORT void LookAround(void);
		EXPORT void FollowWaypoints(void);
		EXPORT i32 ShouldJumpToTarget(CVector* pTarget);
		INLINE i32 GonnaHitWall(i32 a2);
		EXPORT void ChaseTarget(CBody* pTarget);
		EXPORT i32 SmackSuper(CSuper* pTarget, SHook* pHook);
		EXPORT void SmackManipOb(CBody* pOb, i32 i);
		EXPORT i32 CheckTailSmack(void);
		EXPORT i32 MonitorTail(void);
		EXPORT void SetUpTailCollisionList(void);
		EXPORT void AttackTarget(CBody* pTarget);
		EXPORT i32 GetChaseWaypoint(CVector* pTarget, i32 method);
		EXPORT void FindPathToWall(void);
		EXPORT void FindPathToTarget(void);
		EXPORT void WebTug(void);
		EXPORT void SetUpTailShot(void);
		EXPORT void ShootPlayer(void);
		EXPORT void DieScorp(void);


		i32 field_324;

		// boss camera distances saved while the fight camera is on
		u16 field_328;
		i16 field_32A;
		i32 field_32C;

		// scratch positions of the movement code
		CVector field_330;
		CVector field_33C;
		CVector field_348;
		CVector field_354;
		CVector field_360;
		// jump or chase target and the jump start
		CVector field_36C;
		CVector field_378;

		// jump table entry
		i32 field_384;
		// frames of the current tail laser shot
		i32 field_388;
		CVector field_38C;
		CVector field_398;

		// which tail attack is running (gScorpionAttacks)
		i32 field_3A4;

		// jumps in a row
		i32 field_3A8;
		// last breathing sound
		i32 field_3AC;

		// what the tail can hit, 666 in Done ends the list
		struct STailTarget
		{
			SHandle Handle;
			i32 Done;
		} field_3B0[5];

		// read (!= 0 check) by Panel_DisplayHealthBar (panel.cpp, offset 0x3EC
		// relative to a CBody* boss pointer) to pick between the default and
		// an alternate health-bar icon texture. Set to 30 by a hit.
		i32 field_3EC;

		// the tail laser
		SHandle field_3F0;

		// Two embedded CItem sub-objects, the two tail models. Both
		// constructors (0x483290/0x483450) set mRegion to 0xFF, the first AI
		// frame builds them (InitialiseTailPSX and InitialiseTailSweepPSX).
		CItem field_3F8;

		i32 field_438;

		// 0x43C. Written by CScorpion::InitialiseTailPSX (0x00489050) and
		// rebuilt every frame by TailRenderer. The tail region's ppModels
		// points at this field.
		STailGeometry* mpTailGeometry;

		CItem field_440;

		u8 field_480;
		PADDING(3);
		i32 field_484;

		// second tail geometry buffer, freed with field_440 by ~CScorpion
		void* field_488;

		// control points of the two tail curves
		CVector field_48C[4];

		// 0x4BC. The tail node positions. TailRenderer puts the tail item at
		// the midpoint of the first and the last one and builds a ring of four
		// vertices around each of them.
		CVector mTailNodes[23];

		// the last four frames of mTailNodes, newest first
		CVector mTailHistory[4][32];

		PADDING(0xBD4-0x5D0-sizeof(CVector)*4*32);

		i32 field_BD4;
		i32 field_BD8;

		u8 field_BDC;
		PADDING(3);

		// last XA line after a sting hit
		i32 field_BE0;
		// last XA line of LookAround
		i32 field_BE4;

		i32 field_BE8;
		CSuper* field_BEC;
		SHandle hCurrentTarget;

		i32 field_BF8;

		// checksum of the wall to break
		u32 field_BFC;

		// @FIXME guess type: candidate environmental object position
		CVector field_C00;

		// boss camera is on
		u8 field_C0C;

		PADDING(3);

		i32 field_C10;
		i32 field_C14;
		i32 field_C18;
		i32 field_C1C;
		i32 field_C20;

		// shadow quad
		CQuadBit* field_C24;
};

class CConstantLaser : public CNonRenderedBit
{
	public:

		EXPORT CConstantLaser(i32);
		EXPORT virtual ~CConstantLaser(void) OVERRIDE;
		EXPORT virtual void Move(void) OVERRIDE;
		EXPORT void SetRGB(u8, u8, u8, u8, u8, u8, u8, u8, u8, u8, u8, u8);
		// bHit is passed by the original but not used
		EXPORT void SetStartAndEnd(const CVector* pStart, const CVector* pEnd, i32 bHit);

		// the outer beam and its core
		CGouraudRibbon* field_3C;
		CGouraudRibbon* field_40;

		// set by SetStartAndEnd, the laser dies the first frame it is not set
		u8 field_44;

		PADDING(0x4C-0x44-1);

		u8 field_4C[12];

		// looping sound handle
		u32 field_58;

		CGlow* field_5C;
		i32 field_60;
};

EXPORT void Scorpion_GetCurrentTarget(const u32*, u32*);
EXPORT void Scorpion_RelocatableModuleClear(void);
EXPORT void Scorpion_RelocatableModuleInit(reloc_mod*);
EXPORT void Scorpion_CreateScorpion(const u32*, u32*);

// The stinger explosion ring as the fight uses it (vtable 0x53BE10). The costume
// preview has its own copy in shell.cpp, both share CTailRing::AI (0x48EF40).
class CGameTailRing : public CTailRing
{
	public:
		EXPORT CGameTailRing(CVector* pPos, i32 a3, i32 a4, i32 a5, i32 a6, i32 a7,
				u8 a8, u8 a9, i32 a10, i32 a11);
};

// The stinger explosion as the fight uses it (vtable 0x53BE24), it sits on the
// ground under the sting. Shares CScorpExplosion::Move with the preview.
class CGameScorpExplosion : public CScorpExplosion
{
	public:
		EXPORT CGameScorpExplosion(CVector* pPos);
};

void validate_CScorpion(void);
void validate_CConstantLaser(void);

void patch_scorpion(void);

#endif
