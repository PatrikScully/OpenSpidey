#pragma once

#ifndef JONAH_H
#define JONAH_H

#include "export.h"
#include "baddy.h"
#include "trig.h"
#include "reloc.h"

class CQuadBit;

class CJonah : public CBaddy {
public:
	EXPORT CJonah(void);
	EXPORT CJonah(i16*, i32);
	EXPORT virtual ~CJonah(void);
	EXPORT void GraspWaypoint(SLinkInfo* a2);
	EXPORT i32 LinkedHidingPlaceStillExists(i32);
	EXPORT i32 StartRunningToNextRoom(void);
	EXPORT void TakeHit(void);
	EXPORT CBaddy* FindScorp(void);
	EXPORT u16 DistToScorp(void);
	EXPORT u32 WhatShouldScorpDo(void);
	EXPORT void ShouldPlead(void);

	EXPORT void PlayXA_NoRepeat(i32, i32, i32, i32*);
	EXPORT void TellScorpToSmashWall(void);
	EXPORT i32 GetNextWaypointPlease(void);
	EXPORT i32 DoArrivalActionPlease(void);
	EXPORT void FollowWaypoints(void);
	INLINE void PleadOrBargain(void);
	EXPORT void PleadForYourLife(void);
	EXPORT void DieJonah(void);
	INLINE void TellScorpToGetOutOfMyPath(CBaddy*);
	EXPORT void FretPussFace(void);
	EXPORT void HideLikeThePussyYouAre(void);
	EXPORT void InitState(void);
	EXPORT void GoAroundScorp(CBody*);
	EXPORT void DoMGSShadow(void);
	EXPORT virtual i32 Hit(SHitInfo*) OVERRIDE;
	EXPORT virtual void AI(void) OVERRIDE;


	PADDING(0x328-0x324);

	i32 field_328;		// no voice lines while running
	i32 field_32C;		// timer of the fret sound
	i32 field_330;		// health lost
	i32 field_334;		// offset of GoAroundScorp, x
	i32 field_338;		// and z
	i32 field_33C;
	i32 field_340;
	i32 field_344;
	i32 field_348;

	CVector field_34C;	// spot to step aside to

	i32 field_358;		// last step sound

	SHandle field_35C;	// Scorpion
	SHandle field_364;	// hiding place

	i32 field_36C;		// node of the next room
	i32 field_370;

	CQuadBit* field_374;	// shadow
	i32 field_378;		// time of the last voice line
	i32 field_37C;		// last voice line
};

void validate_CJonah(void);
EXPORT void Jonah_CreateJonah(const u32 *stack, u32 *result);

EXPORT void Jonah_RelocatableModuleInit(reloc_mod*);
EXPORT void Jonah_RelocatableModuleClear(void);

EXPORT void Jonah_WhatShouldScorpDo(const u32*, u32*);
EXPORT void Jonah_ShouldPlead(const u32*, u32*);

void patch_jonah(void);

#endif
