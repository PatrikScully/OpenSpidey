#pragma once

#ifndef MYSTERIO_H
#define MYSTERIO_H

#include "export.h"
#include "baddy.h"
#include "camera.h"
#include "mem.h"
#include "bit2.h"

#include "reloc.h"

class CSmokeGenerator;
class CPlayer;
class CGouraudRibbon;

class CMystFoot : public CBaddy
{
	public:
		// no out-of-line address in names.json: gets inlined at both call
		// sites in CMysterio::CMysterio(i16*, i32), matches the CManipOb /
		// CManipObChunk InitItem+AttachTo idiom (manipob.cpp).
		INLINE CMystFoot(void);
		EXPORT virtual ~CMystFoot(void);
};

class CSoftSpot : public CBaddy
{
	public:
		EXPORT CSoftSpot(CBaddy*, i32, i32, i32);
		EXPORT virtual ~CSoftSpot(void);

		EXPORT virtual i32 Hit(SHitInfo*) OVERRIDE;
		EXPORT virtual void AI(void) OVERRIDE;

		i32 field_324;
		i32 field_328;
		i32 field_32c;
		SHandle field_330;
};

class CMysterio;
class CGoldFish;
class CMysterioHeadCircle;

// field_324-owned sub-object of CMysterio (the head glow effect), ctor at
// 0x45AAA0 (188 bytes, matches operator new(188) at the call site in
// CMysterio::CMysterio). Real base class is CGlow, not CQuadBit: the ctor's
// disasm never calls CQuadBit::CQuadBit/CBit::CBit or AttachTo(&QuadBitList)
// for "this", but it DOES call the CVector*+ints+6xu8 CGlow ctor overload
// (ecx stays == incoming "this" across the "mov edi,ecx" spill, so the
// thiscall receiver is "this", not the CVector* arg) and later calls the
// inherited CGlow::SetRGB(128,0,255) on "this" too. CGlow's own size (0x5C,
// validate_CGlow) lines up exactly with where this class's own fields start
// (this+23 DWORD index == 0x5C). mProtected/mFrigDeltaZ writes on "this"
// land at CBit's real offsets (0x3A/0x38) via the CBit->CGlow chain.
class CMysterioHeadGlow : public CGlow
{
	public:
		EXPORT CMysterioHeadGlow(CMysterio*);
		EXPORT virtual ~CMysterioHeadGlow(void);

		EXPORT virtual void Move(void) OVERRIDE;

		// two 8 entry arrays, one per CGlow section. Move adds the speed to
		// the angle each frame and uses its sine for the section radius.
		// The ctor stores Rnd(4096) at 0x7C and Rnd(50)+200 at 0x5C.
		i32 mSectionSpeed[8]; // 0x5C
		i32 mSectionPhase[8]; // 0x7C

		PADDING(0xA4-0x9C);

		// set when the dome soft spot is hit (CMysterio::AI), the glow pulses
		// harder and throws sparks
		i32 field_A4;

		// Mem_MakeHandle(owner) result, stored so the head glow can find its
		// parent CMysterio back.
		SHandle mOwnerHandle; // 0xA8

		// mutually exclusive with field_B8: populated (both) only when
		// gWhatIf is false, left null (both, zeroed by CBit::operator new)
		// otherwise.
		CMysterioHeadCircle *field_B0;
		CMysterioHeadCircle *field_B4;

		// mutually exclusive with field_B0/field_B4: populated only when
		// gWhatIf is true.
		CGoldFish *field_B8;
};

class CMysterio : public CBaddy {
	public:

	EXPORT CMysterio(i16*, i32);
	EXPORT CMysterio(void);
	EXPORT virtual ~CMysterio(void);

	EXPORT virtual i32 Hit(SHitInfo*) OVERRIDE;
	EXPORT void CheckOnSpideyLevel(void);
	EXPORT void PlayXAPlease(void);
	EXPORT void DieMyst(void);
	EXPORT void ThrowSpidey(i32);
	EXPORT i32 SnapSpideyToHand(void);
	EXPORT void GrabAttack(void);
	EXPORT void SwipeAttack(void);
	EXPORT void KickAttack(void);
	EXPORT void StompAttack(void);
	EXPORT void FireBoobies(void);
	EXPORT virtual void AI(void) OVERRIDE;
	EXPORT u8 MystRedbook_XAPlayPos(i32, i32, CVector*, i32);
	EXPORT i32 CMysterio::PlayAndAttachXAPlease(i32, i32, CBody*, i32);
	EXPORT void ShakePad(void);
	EXPORT i32 CheckforCameraShake(i32);
	EXPORT void EnterP2(void);
	EXPORT i32 GetAttackRotSpeed(void);
	EXPORT void SummonAttack(void);
	EXPORT void LookMenacing(void);
	EXPORT void RotateToOptimalAttackAngle(i32, i32);
	EXPORT i32 MonitorAttack(i32, VECTOR*, i32);

	CItem* field_324;

	// read (!= 0 check) by Panel_DisplayHealthBar (panel.cpp, offset 0x328
	// relative to a CBody* boss pointer) to pick between the default and
	// an alternate health-bar icon texture; meaning otherwise unknown.
	i32 field_328;

	// soft spots by type: 0..7 from the trigger links, 8 and 9 are the eyes,
	// 10 is the dome
	CSoftSpot* field_32C[11]; // 0x32C

	i32 field_358; // health left in the soft spots
	i32 field_35C; // timer, set when a spot is destroyed

	SHandle field_360;
	SHandle field_368;
	i32 field_370; // mask of one time voice lines already used

	i32 field_374; // attack timer
	i32 field_378; // level Spidey is on, 0 is the floor

	CVector field_37C;

	i32 field_388;

	i32 field_38C;

	i32 field_390; // pause after hurting Spidey
	i32 field_394; // laser aim check timer

	i32 field_398;
	i32 field_39C;
	i32 field_3A0;

	i32 field_3A4; // kind of the delayed voice line

	i32 field_3A8; // trigger link fired on death

	i32 field_3AC[3]; // trigger nodes of the eye and dome spots

	u32 field_3B8;

	i32 field_3BC; // last grab line
	i32 field_3C0; // grab line toggle
	i32 field_3C4; // height before shrinking
	i32 field_3C8; // Spidey's field_194 before the grab
	void (*field_3CC)(CPlayer*); // Spidey's AI before the grab

};

class CMysterioLaser : public CNonRenderedBit
{
	public:
		EXPORT CMysterioLaser(void);
		EXPORT virtual ~CMysterioLaser(void) OVERRIDE;
		EXPORT virtual void Move(void) OVERRIDE;
		EXPORT i32 SetPos(CVector*, CSVector*);
		EXPORT void SetDamage(int);

		CGouraudRibbon *mpRibbon; // 0x3C
		CGouraudRibbon *mpRibbonCore; // 0x40
		u8 mAlive; // 0x44, Move kills the beam when SetPos did not run

		PADDING(0x4C-0x44-1);

		i32 field_4C; // damage

		u8 mHaveLastHit; // 0x50

		PADDING(3);

		CVector mLastHit; // 0x54

		i32 mIndex; // 0x60, slot in the laser handles
};

// sparks where a laser touches the level
class CMysterioLaserSpark : public CGLine
{
	public:
		EXPORT CMysterioLaserSpark(CVector*, CSVector*);
		EXPORT virtual ~CMysterioLaserSpark(void) OVERRIDE;
		EXPORT virtual void Move(void) OVERRIDE;

		i32 mGroundY; // 0x5C
};

class CGoldFish : public CBody
{
	public:
		// no standalone address in names.json: inlined into
		// CMysterioHeadGlow::CMysterioHeadGlow (baddy.cpp), the only call
		// site (0x45AB3B). Read straight off that inlined block.
		EXPORT CGoldFish(void);
		EXPORT virtual ~CGoldFish(void);

		EXPORT void AngryMode(void);
		EXPORT void NormalMode(void);
		EXPORT void Update(CSuper*);

		PADDING(0xF8-0xF4);

		i32 field_F8;

		i32 mBobAngle; // 0xFC
		i32 mRadiusAngle; // 0x100
		i32 mReverseTimer; // 0x104
		i32 mSpeedTimer; // 0x108
		i32 mOrbitAngle; // 0x10C

};

class CMysterioHeadCircle : public CQuadBit
{
	public:
		// no standalone address in names.json: inlined into
		// CMysterioHeadGlow::CMysterioHeadGlow (baddy.cpp), the only two call
		// sites (0x45ABCF, 0x45AC6C). Read straight off those inlined blocks;
		// same gShellMysterioRelated-driven field_88 idiom as the menu-preview
		// twin CShellMysterioHeadCircle::CShellMysterioHeadCircle (shell.cpp).
		EXPORT CMysterioHeadCircle(void);
		EXPORT virtual ~CMysterioHeadCircle(void);

		EXPORT void NormalMode(void);
		EXPORT void AngryMode(void);

		EXPORT void Update(CSuper*);
		EXPORT virtual void Move(void) OVERRIDE;

		i32 mSpinAngle; // 0x84

		i32 field_88;
		i32 field_8C;
};

class CFadePalettes : public CNonRenderedBit
{
	public:
		EXPORT CFadePalettes(u8,u8,u8);

		EXPORT void FadeDown(void);
		EXPORT void Move(void);
		EXPORT ~CFadePalettes(void);

		// pointers to allocated fade-tracking blocks, one per active 16 colour
		// palette. Cap checked against 0xC0 in the constructor.
		void *field_3C[0xC0];

		// pointers to allocated fade-tracking blocks, one per active 256 colour
		// palette. Cap checked against 0x44 in the constructor.
		void *field_33C[0x44];

		// region-table index used by Move() to look up a validity flag
		// (print_if_false "Region became unusable"). Never written by the
		// code decompiled so far; guess based on offset math only.
		i32 field_44C;

		i32 field_450;
		i32 field_454;

		// Move() reads these with movsx (signed), unlike field_45D/E/F below
		// which are read as plain unsigned bytes; kept signed here to match.
		i8 field_458;
		i8 field_459;
		i8 field_45A;

		u8 field_45B;

		u8 field_45C;
		u8 field_45D;
		u8 field_45E;
		u8 field_45F;
};

class CAngrySpark : public CQuadBit
{
	public:
		EXPORT CAngrySpark(CVector*);
		EXPORT virtual ~CAngrySpark(void) OVERRIDE;
		EXPORT virtual void Move(void) OVERRIDE;
};

class CDamagedSoftSpotEffect : public CNonRenderedBit
{
	public:
		EXPORT CDamagedSoftSpotEffect(CBody*, i32);
		EXPORT virtual ~CDamagedSoftSpotEffect(void) OVERRIDE;
		EXPORT virtual void Move(void) OVERRIDE;

		SHandle field_3C;
		i32 field_44;

		CSmokeGenerator *field_48;
};

EXPORT void Mysterio_Stomp(CVector*);
EXPORT void SpideyAI_ThrownByMysterio(CPlayer*);

void validate_CMystFoot(void);
void validate_CMysterio(void);
void validate_CSoftSpot(void);
void validate_CMysterioLaser(void);
void validate_CMysterioLaserSpark(void);
void validate_CGoldFish(void);
void validate_CMysterioHeadCircle(void);
void validate_CMysterioHeadGlow(void);
void validate_CFadePalettes(void);
void validate_CAngrySpark(void);
void validate_CDamagedSoftSpotEffect(void);

EXPORT void Mysterio_CreateMysterio(const u32 *stack, u32 *result);
EXPORT void Mysterio_RelocatableModuleInit(reloc_mod *);
EXPORT void Mysterio_RelocatableModuleClear(void);

EXPORT void Mysterio_FadePalettesUp(const u32*, u32*);
EXPORT void Mysterio_FadePalettesDown(const u32*, u32*);
#endif
