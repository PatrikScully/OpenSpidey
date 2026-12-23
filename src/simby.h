#pragma once

#ifndef SIMBY_H
#define SIMBY_H

#include "export.h"
#include "baddy.h"
#include "reloc.h"

class CPunchOb : public CBaddy {
public:
	EXPORT CPunchOb(i16*, i32);
	EXPORT virtual ~CPunchOb(void);
	EXPORT virtual i32 Hit(SHitInfo*);
	EXPORT virtual void AI(void);

	EXPORT void SendPulse(void);

	PADDING(4);

	u8 field_328;
	PADDING(0x32C - 0x328 - 1);
};

class CPlayer;
class CSimbyBase;
class CSimbySlimeBase;
class CSimpleTexturedRibbon;

class CSimby : public CBaddy {
public:
	EXPORT CSimby(i32*, i32);
	EXPORT CSimby(void);
	EXPORT virtual ~CSimby(void);
	// The only two virtuals CSimby adds beyond CBaddy's 17 (vtable 0x53C0B4
	// slots 17 and 18, the next dword is CSimbyBase's vtable). Flash is
	// 0x4AF260 (Mac: Flash__6CSimbyFiUcUcUc), ExplosionReaction is a
	// tentative name for the unnamed 0x4A7E70 that CManipOb::Chunk calls
	// on every type 324 baddy inside the blast.
	EXPORT virtual void Flash(i32, u8, u8, u8);
	EXPORT virtual void ExplosionReaction(void);
	EXPORT void FlashUpdate(void);
	EXPORT void SetAlertModeTimer(i32);
	EXPORT void ClearAttackData(void);
	EXPORT void SetUpUnitFromDirection(CVector*, i32);
	EXPORT void SetUpJumpData(i32, i32);
	EXPORT void RunAppropriateHitAnim(void);
	EXPORT i32 FireTrappedToDeath(void);
	EXPORT i32 PlayAndAttachXAPlease(i32, i32, CBody*, i32);
	EXPORT void PlayGruntSound(void);
	EXPORT void TakeHit(void);
	EXPORT void Shoot(void);
	EXPORT void SetUpHandPos(void);
	EXPORT void SimbyKnockSpideyDown(i32);

	EXPORT i32 RegisterTargetPos(CVector*);
	EXPORT i32 SetAttackData(void);
	EXPORT i32 TryJumpToTargetPos(void);
	EXPORT i32 AttemptAttackMethod(i32);
	EXPORT i32 GetToTarget(i32);
	EXPORT void MoveInForAttack(void);
	EXPORT void WalkToTarget(void);
	EXPORT void SlideToAttack(void);
	EXPORT void DrawTheSlinkySomBitch(void);
	EXPORT i32 ScaleUpFromSlinkPlease(void);
	EXPORT void SlinkToTarget(void);
	EXPORT i32 StillTouchingCeiling(void);
	EXPORT i32 DoStretch(i32, i32);
	EXPORT void ClimbToTarget(void);
	EXPORT void DropDown(void);
	EXPORT void MoveFreely(void);
	EXPORT i32 DetermineFightState(void);
	EXPORT void Emerge(void);
	EXPORT void Trapped(void);
	EXPORT void GetLaunched(void);
	EXPORT virtual u8 Grab(CVector*);
	EXPORT void GettingGrabbed(void);
	EXPORT void DieFireyDeath(void);
	EXPORT void DieWhileFalling(void);
	EXPORT void DieSimby(void);
	EXPORT void SlideFromHit(i32, i32, CVector*);
	void DoFirewebXA(void);
	void DoImpactWebXA(void);
	void SetHitDirectionFlag(CVector*);
	EXPORT virtual i32 Hit(SHitInfo*);
	EXPORT void FollowWaypoints(void);
	EXPORT void AttackPlayer(void);
	EXPORT virtual void AI(void);


	i32 field_324;
	i16 field_328;
	u16 field_32A;
	u16 field_32C;
	i16 field_32E;
	i32 field_330;

	// frames left of the slink stretch scaling
	i32 field_334;

	// the puddles it sinks into and comes out of
	CSimbyBase* field_338;
	CSimbyBase* field_33C;

	// owned effects, freed by ~CSimby
	CSimpleTexturedRibbon* field_340;

	i32 field_344;

	i32 field_348;
	i32 field_34C;

	// movement vectors, all zeroed by their own constructors
	CVector field_350;
	CVector field_35C;
	CVector field_368;
	CVector field_374;
	CVector field_380;
	CVector field_38C;

	i32 field_398;

	i32 field_39C;

	i32 field_3A0;

	i32 field_3A4;
	i32 field_3A8;

	// 1 based slot bit in the dword at 0x682C68, released by ~CSimby
	i32 field_3AC;

	i32 field_3B0;
	i32 field_3B4;

	i32 field_3B8;
	i32 field_3BC;
	i32 field_3C0;

	i32 field_3C4;
	i32 field_3C8;

	i32 field_3CC;
	i32 field_3D0;

	i32 field_3D4;

	CSimbySlimeBase* field_3D8;

	CVector field_3DC;

	// never written by any code I found, but ~CSimby deletes it
	CBit* field_3E8;

	i32 field_3EC;

	i32 field_3F0;

	i32 field_3F4;

	CVector field_3F8;
	CVector field_404;

	i32 field_410;
	i32 field_414;
	i32 field_418[10];
	i32 field_440;
	i32 field_444;
	i32 field_448;

	PADDING(0x45C - 0x448 - 4);

	// player callback saved while the Simby holds him
	void (*field_45C)(CPlayer*);
};

// The symbiote mound a Simby leaves or rises from (vtable 0x53C100). It grows
// to field_328 while its owner lives, then shrinks and deletes itself.
class CSimbyBase : public CBaddy
{
	public:
		EXPORT CSimbyBase(CVector*, CSVector*, CSimby*);
		EXPORT virtual ~CSimbyBase(void);
		EXPORT virtual void AI(void);

		// set while it grows or shrinks towards field_328
		i32 field_324;
		i32 field_328;

		// the owner Simby
		SHandle field_32C;
};

// A blob of symbiote thrown around when a Simby dies (vtable 0x53C05C).
class CSymBlob : public CBody
{
	public:
		EXPORT CSymBlob(i32, CVector*, CVector*, i32);
		EXPORT virtual ~CSymBlob(void);
		EXPORT virtual void AI(void);

		PADDING(4);

		// ground height, age in frames, set once it lands
		i32 field_F8;
		i32 field_FC;
		i32 field_100;
};

// The black puddle the Simbys sink into and rise out of (vtable 0x53C034). One
// CQuadBit plus three more it owns, a 2x2 grid around a centre point, with the
// four outer corners wobbling every frame.
// splat on the floor where a Simby rises (vtable 0x53BFE0)
class CSimbyEmergeSplat : public CQuadBit
{
	public:
		EXPORT CSimbyEmergeSplat(CVector*);
		EXPORT virtual void Move(void);

		// 0 grows, 1 shrinks
		i32 field_84;
		// full and current size
		i32 field_88;
		i32 field_8C;
		u16 field_90;

		// centre and the two half axes
		CVector field_94;
		CVector field_A0;
		CVector field_AC;
};

// raises the Simby out of the floor (vtable 0x53BFE8)
class CSimbyEmerge : public CNonRenderedBit
{
	public:
		EXPORT CSimbyEmerge(CSimby*);
		EXPORT virtual ~CSimbyEmerge(void);
		EXPORT virtual void Move(void);

		SHandle field_3C;
		// rise progress, 0..4096
		i32 field_44;
};

// splat left by a burning Simby (vtable 0x53C004)
class CSimbyMeltSplat : public CQuadBit
{
	public:
		EXPORT CSimbyMeltSplat(CVector*);
		EXPORT virtual void Move(void);

		// 0 grows, 1 fades
		i32 field_84;
		// current and full size
		i32 field_88;
		i32 field_8C;

		// centre and the two half axes
		CVector field_90;
		CVector field_9C;
		CVector field_A8;
};

// burns and melts a trapped Simby (vtable 0x53C00C)
class CSimbyFireDeath : public CNonRenderedBit
{
	public:
		EXPORT CSimbyFireDeath(CSimby*);
		EXPORT virtual ~CSimbyFireDeath(void);
		EXPORT virtual void Move(void);

		SHandle field_3C;
		// one point per model part, they sink to the floor
		CVector* field_44;
		// flicker phase
		i32 field_48;
};

class CSimbySlimeBase : public CQuadBit
{
	public:
		EXPORT CSimbySlimeBase(CVector*, CSVector*, i32);
		EXPORT virtual ~CSimbySlimeBase(void);
		EXPORT virtual void Move(void);
		EXPORT void SetQuadCoords(void);
		EXPORT void SetPos(CVector*, CSVector*, i32);
		EXPORT void ScaleUp(void);
		EXPORT void ScaleDown(void);
		EXPORT void ScaleDownAndDie(void);
		void SetTint(u8, u8, u8);

		// frames until the next skid mark
		i32 field_84;

		// centre and angles of the last SetPos
		CVector field_88;
		CSVector field_94;

		PADDING(2);

		// set when nobody owns it: Move drives itself and dies at size 0
		i32 field_9C;

		// size (0..256) and its speed
		i32 field_A0;
		i32 field_A4;

		// two random timers, each picks a new smoothing shift
		i32 field_A8;
		i32 field_AC;
		i32 field_B0;
		i32 field_B4;

		// the other three quads
		CQuadBit* field_B8;
		CQuadBit* field_BC;
		CQuadBit* field_C0;

		// outer corners (-u-v, +u-v, -u+v, +u+v)
		CVector field_C4[4];

		// per corner wobble phase and speed
		i32 field_F4[4];
		i32 field_104[4];
};

class CEmber : public CFlatBit
{
	public:
		EXPORT CEmber(const CVector*, int);
		EXPORT virtual ~CEmber(void);
		EXPORT virtual void Move(void) OVERRIDE;

		CVector field_68;
		i32 field_74;
		CVector field_78;
		i32 field_84;
		i32 field_88;
		i32 field_8C;
};

// small debris particle spawned by Simby_SplattyExplosion (sub_4A57E0,
// 0x4A57E0). Confirmed CQuadBit-derived (base ctor sub_408FA0, mType=13);
// no standalone name in names.json ("CSimbyDrop_CSimbyDrop" is our own
// guess based on the CGlowFlash/CSimbyShot naming pattern in this file,
// not an IDB-confirmed name).
class CSimbyDrop : public CQuadBit
{
	public:
		EXPORT CSimbyDrop(CVector*, CVector*, i32, i32);
		EXPORT virtual void Move(void);

		// always set to 1 by the constructor; purpose beyond that not
		// determined (no reader found yet in this file's scope).
		i32 field_84;

		// ground height under the spawn position (Web_GetGroundY), stashed
		// but not otherwise used within the constructor.
		i32 field_88;

		// opaque value read from the SLineInfo raycast hit item's data if a
		// flag bit was set (see Simby_SplattyExplosion), otherwise 0.
		i32 field_8C;
};

class CSimbyShot : public CQuadBit
{
	public:
		EXPORT CSimbyShot(CVector*);
		EXPORT virtual void Move(void);

		// set to 1 when the spawn-to-target raycast (in the constructor) hits
		// an item; gates the splat-spawning branch in CSimbyShot::Move
		// (sub_4A6520, not yet in this repo).
		i32 field_84;

		// sign-extended copy of the raycast hit's SLineInfo::Normal, only
		// meaningful when field_84 != 0.
		CVector field_88;

		// spawn position, kept around as the interpolation base used every
		// frame by CSimbyShot::Move to recompute mPos/mPosC.
		CVector field_94;

		// unit vector from the spawn position toward MechList (or, if the
		// raycast hit something first, still the direction of the original
		// aim; the ray always points at MechList).
		CVector field_A0;

		// two lagged "distance travelled along field_A0" markers (field_AC
		// trails field_B0 by 250) that drive mPos/mPosC every frame in
		// CSimbyShot::Move, clamped to field_B4.
		i32 field_AC;
		i32 field_B0;

		// distance from the spawn position to the raycast hit point (or to
		// the 5000-unit-ahead point if nothing was hit); clamp bound for
		// field_AC/field_B0.
		i32 field_B4;
};

// puddle left where a CSimbyDrop lands (vtable 0x53C03C)
class CSimbyDropSplat : public CQuadBit
{
	public:
		EXPORT CSimbyDropSplat(CVector*, i32);
		EXPORT virtual void Move(void);

		// final and current size
		i32 field_84;
		i32 field_88;

		// centre (slides down at mVel.vy) and the two half axes
		CVector field_8C;
		CVector field_98;
		CVector field_A4;
};

// splat left where a CSimbyShot hits a wall (vtable 0x53C04C)
class CSimbyShotSplat : public CQuadBit
{
	public:
		EXPORT CSimbyShotSplat(CVector*, CVector*);
		EXPORT virtual void Move(void);

		// final and current size
		i32 field_84;
		i32 field_88;

		// centre and the two half axes
		CVector field_8C;
		CVector field_98;
		CVector field_A4;
};

class CSkidMark : public CQuadBit
{
	public:
		EXPORT CSkidMark(void);
		EXPORT virtual void Move(void);
};

class CFireySpark : public CPixel
{
	public:
		EXPORT CFireySpark(CVector*, CVector*, i32);
		EXPORT virtual ~CFireySpark(void);

		EXPORT virtual void Move(void);

		i32 field_48;
		i32 field_4C;
};


class CSimbyDroplet : public CFlatBit
{
	public:
		EXPORT CSimbyDroplet(i16*, i32);
		EXPORT virtual ~CSimbyDroplet(void);

		EXPORT virtual void Move(void);

		u16 field_68;
		u16 field_6A;
		i32 field_6C;
};

class CSymBurn : public CSuper
{
	public:
		EXPORT CSymBurn(CVector*);
		EXPORT virtual ~CSymBurn(void);

		EXPORT void AI(void) OVERRIDE;

		i32 field_1A4;

};

class CFlamingImpactWeb : public CFlatBit
{
	public:
		EXPORT CFlamingImpactWeb(CVector*, CSVector*, i32);
		EXPORT virtual ~CFlamingImpactWeb(void);
		EXPORT virtual void Move(void) OVERRIDE;

		// frames until the next motion blur
		i32 field_68;

		i32 field_6C;
		i32 field_70;
		CItem *pItem;
		u32 *pFace;
		CVector mLinePos;
		CSVector mLineNormal;
};

void validate_CPunchOb(void);
void validate_CSimbyDrop(void);
void validate_CSimby(void);
void validate_CSimbyBase(void);
void validate_CSymBlob(void);
void validate_CSimbySlimeBase(void);
void validate_CEmber(void);
void validate_CSimbyShot(void);
void validate_CSkidMark(void);
void validate_CSimbyEmergeSplat(void);
void validate_CSimbyEmerge(void);
void validate_CSimbyMeltSplat(void);
void validate_CSimbyFireDeath(void);
void validate_CSimbyDropSplat(void);
void validate_CSimbyShotSplat(void);
void validate_CFireySpark(void);
void validate_CSimbyDroplet(void);
void validate_CSymBurn(void);
void validate_CFlamingImpactWeb(void);

EXPORT void MakeVertexWibbler(void);
EXPORT void Simby_CreateSimby(const u32 *stack, u32 *result);
EXPORT void Simby_CreateEmber(const u32*, u32*);
EXPORT void Simby_CreateSimbyDroplet(const u32 *, u32 *);
EXPORT void Simby_CreateSimbyPunchOb(const u32 *, u32 *);

EXPORT void Simby_SplattyExplosion(CVector*, CVector*, i32);
EXPORT void Simby_MakeDroplets(CVector*, i32);
EXPORT void Simby_SplattyDeath(CSimby*);
EXPORT void Simby_RelocatableModuleInit(reloc_mod*);
EXPORT void Simby_RelocatableModuleClear(void);
EXPORT void Simby_CreateFlamingImpactWeb(const u32 *,u32 *);
EXPORT void Simby_CreatePunchOb(const u32 *stack, u32 *result);
EXPORT void Simby_TestDrop(const u32 *, u32 *);

class CPlayer;
EXPORT void SpideyAI_WaitForSimbyGrab(CPlayer *);
EXPORT void SpideyAI_ThrownBySimby(CPlayer *);

void patch_simby(void);

#endif
