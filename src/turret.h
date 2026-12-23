#pragma once

#ifndef TURRET_H
#define TURRET_H

#include "export.h"
#include "baddy.h"
#include "bit.h"

#include "reloc.h"


class CGouraudRibbon;

class CTurret : public CBaddy
{
	public:
		EXPORT CTurret(i16 *,i32);
		EXPORT virtual ~CTurret(void);

		EXPORT void TargetLockAbsolute(const CVector &);
		EXPORT void TargetLockDynamic(CBody *a2);
		EXPORT void ClearTargetLock(void);

		EXPORT void CalculateBurstCharacteristics(void);
		EXPORT void PointAtTarget(void);
		EXPORT void ProcessPattern(void);
		EXPORT virtual void DeleteStuff(void) OVERRIDE;
		EXPORT virtual void AI(void) OVERRIDE;
		EXPORT virtual i32 Hit(SHitInfo*) OVERRIDE;

		CVector field_324; // burst start
		CVector field_330; // burst step per tick

		u8 field_33C; // the laser is on

		PADDING(0x340 - 0x33D);

		// looping sound handle, stopped by ~CTurret
		u32 field_340;

		CVector field_344;
		CVector field_350;

		u16 field_35C;
		u16 field_35E;
		u16 field_360;
		u16 field_362;
		u16 field_364;
		u16 field_366;
		u16 field_368;
		u16 field_36A;
		u16 field_36C;

		PADDING(0x370 - 0x36E);

		// owned object, deleted by ~CTurret
		SHandle field_370;

		CBody *field_378;
};

// smoke that rises from a destroyed turret
class CTurretSteam : public CFlatBit
{
	public:
		EXPORT virtual void Move(void) OVERRIDE;
};

// what is left on the wall or floor of a destroyed turret
class CTurretBase : public CBody
{
	public:
		EXPORT CTurretBase(CVector*, CSVector*);
		EXPORT virtual ~CTurretBase(void);
		EXPORT virtual void AI(void) OVERRIDE;

		PADDING(0xF8 - 0xF4);

		i32 field_F8; // ticks since the turret died
};

// the top of a destroyed turret, it falls off
class CTurretChunk : public CBody
{
	public:
		EXPORT CTurretChunk(CVector*, CSVector*, CVector*);
		EXPORT virtual ~CTurretChunk(void);
		EXPORT virtual void AI(void) OVERRIDE;

		PADDING(0xF8 - 0xF4);

		i32 field_F8; // life in ticks
};

class CTurretLaser : public CNonRenderedBit
{
	public:
		EXPORT CTurretLaser(void);
		EXPORT virtual ~CTurretLaser(void) OVERRIDE;
		EXPORT virtual void Move(void) OVERRIDE;
		EXPORT i32 SetPos(CVector*, CSVector*);
		EXPORT void SetDamage(int);

		CGouraudRibbon *mpRibbon; // 0x3C
		CGouraudRibbon *mpRibbonCore; // 0x40
		u8 mAlive; // 0x44, Move kills the beam when SetPos did not run

		PADDING(0x4C-0x44-1);

		i32 field_4C; // damage

		i32 mLastHitTime; // 0x50
		u8 mHaveLastHit; // 0x54

		PADDING(3);

		CVector mLastHit; // 0x58
#ifdef SPIDEY_STANDALONE
		SHandle mOwner; // Enter Electro, the turret that fires it
#endif
};

void validate_CTurret(void);
void validate_CTurretBase(void);
void validate_CTurretLaser(void);
void validate_CTurretChunk(void);

EXPORT void Turret_CreateTurret(const u32 *,u32 *);
EXPORT void Turret_RelocatableModuleClear(void);
EXPORT void Turret_RelocatableModuleInit(reloc_mod*);
void patch_turret(void);

#endif
