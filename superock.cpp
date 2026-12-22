#include "superock.h"
#include "my_patch.h"
#include "ps2m3d.h"
#include "spidey.h"
#include "trig.h"
#include "ps2lowsfx.h"
#include "utils.h"
#include "l1a3bomb.h"
#include "spool.h"
#include "panel.h"

#include "m3dutils.h"
#include "m3dcolij.h"
#include "ps2redbook.h"
#include "ps2funcs.h"
#include "shell.h"

#include <cmath>

#include "validate.h"

EXPORT SLight M3d_SuperOckLight =
{
  { { -2430, -2228, -2430 }, { 2509, -2896, 1447 }, { -648, -3711, -1607 } },
  0,
  { { 3200, 1040, 2048 }, { 2720, 1600, 1920 }, { 2400, 2560, 2048 } },
  0,
  { 1200, 1200, 960 }
};


#define LEN_SUPER_OCK_TEXS 15
// The 15 boss HUD bar textures. Filled lazily by
// SuperDocOck_DisplayProgressBars and cleared by
// SuperDocOck_RelocatableModuleClear, nothing else in the exe reads them.
// Address read off SuperDocOck_RelocatableModuleClear (0x4CBD90:
// mov edi,6B30DCh / mov ecx,0Fh / rep stosd) and confirmed by the load loop
// at the top of SuperDocOck_DisplayProgressBars (0x4D0E74: mov esi,6B30DCh).
#ifndef SPIDEY_STANDALONE
EXPORT Texture *gSuperDocTexs[15];
#else
extern Texture * gSuperDocTexs[15];
#endif
//#define G_SUPER_DOC_TEXS (gSuperDocTexs)
#define G_SUPER_DOC_TEXS (reinterpret_cast<Texture**>(0x006B30DC))

// The 15 bar texture name strings, 32 bytes each, in .rdata right before the
// bar coordinate table. "VenomChase_Bar_04", "VenomChase_Bar_03" (x4),
// "VenomChase_Bar_LeftEnd", "VenomChase_Bar_RightEnd", "spider_chase",
// "SuperOc" (x6), "CoreTemp_01".
static const char * const gSuperDocOckBarNames = (const char*)0x5579bc;

// Dense table of i32 screen x/y/w/h/color offsets for the five boss HUD bar
// draws, in .rdata right after the name strings. 40 entries (0x557B9C..
// 0x557C3B), followed by the "doc_arms" string. Roles are per-draw, not
// consistent across entries (same class of table as gMenuBoxSlices).
static i32 * const gSuperDocOckBarCoords = (i32*)0x557b9c;

// Screen y-offset added to several bar draws (0x60F76C, a global i32).
static i32 * const gSuperDocOckBarScreenOffset = (i32*)0x60f76c;

// @Ok
// Re-verified line by line against the 0x4D0E70 disassembly (not just Hex-Rays) via idalib. This
// is a single-baddy HUD (FindBaddyOfType(0x135), CSuperDocOck only) - there is no second/Jameson
// bar in this function, unlike Panel_DisplayHealthBar's Scorpion+Jameson pair; every draw call
// below targets the one boss. Logic: 15-texture load loop, MechList->field_1AC bail,
// FindBaddyOfType(0x135) null checks, progress = min(Utils_XZDist, 2048) * 307 / 2048 (0 when
// field_35C set), field_328 += field_80 when !G_POST_WATER_EFFECT then the field_328 > 4
// consume-4 / field_324++ / wrap-at-5 dance, the two print_if_false field_324 range checks, and
// the field_378 > 0xC00 rcossin_tbl screen-shake. field_324/328/35C/378 already added to
// CSuperDocOck (were PADDING). The trailing f32 argument to every DCPanel_Draw*Poly call below
// is a per-call-site literal straight out of the disassembly (1.0/2.0/3.0/4.0/2.999); meaning
// unknown, reproduced as-is (same "unknown tag argument" situation documented in
// Venom_DrawBarPiece above).
//
// Fixed against the disassembly (this instance was previously @NotOk with several transcription
// bugs from an earlier pass, all confirmed wrong by re-reading the raw bytes at each call site,
// not just re-reading Hex-Rays):
// - Bar 3 and Bar 4 draw tags were 2.0f, disasm pushes 0x40400000 (3.0f) at both call sites.
// - Bar 5's draw tag was 0.49996948f (bit pattern of a stray value), disasm pushes 0x403FEF9E,
//   which is exactly the IEEE-754 encoding of the literal 2.999f, not 0.5-ish.
// - The animated-frame loop draw and the second (post-Bar-5) anim draw both had tag 2.0f, disasm
//   pushes 0x40400000 (3.0f) at both.
// - The first DCPanel_DrawFlatShadedPoly call had tag 2.0f, disasm pushes 0x40400000 (3.0f); the
//   second one was already correct at 4.0f.
// - The screen-shake magnitude used `sin ^ ((sin>>31)&0x7FFFFFFF)`, which is not a valid
//   absolute-value formula (e.g. abs(-1) computed as INT_MIN with it). The disassembly's
//   `mask=sin>>31; (sin^mask)-mask` is exactly the repo's existing `my_abs()` macro
//   (export.h), the same idiom used for this exact rcossin_tbl-magnitude pattern elsewhere
//   (e.g. lizman.cpp's roll-factor code); switched to `my_abs(sin)`.
// - `i32 c0 = ((val << 7) - val) >> 12 + 128;` has a C operator-precedence bug: `+` binds
//   tighter than `>>`, so this actually shifted by 140, not 12. Disasm does `sar ecx, 0Ch` then
//   a separate `add ecx, 80h`; added the missing parens: `(((val << 7) - val) >> 12) + 128`.
void SuperDocOck_DisplayProgressBars(const u32*, u32*)
{
	Texture** tex = G_SUPER_DOC_TEXS;
	const char* name = gSuperDocOckBarNames;
	do {
		if (*tex == 0)
			*tex = Spool_FindTextureEntry((char*)name);
		print_if_false(*tex != 0, "No texture");
		name += 32;
		tex++;
	} while (name < (const char*)0x557b9c);

	if (G_MECHLIST_PLAYER->field_1AC != 0)
		return;

	CBaddy* baddy = FindBaddyOfType(0x135);
	if (baddy == 0)
		return;
	if (G_MECHLIST_PLAYER == 0)
		return;

	CSuperDocOck* doc = (CSuperDocOck*)baddy;
	int progress;
	if (doc->field_35C != 0) {
		progress = 0;
	} else {
		int dist = Utils_XZDist(&G_MECHLIST_PLAYER->mPos, &baddy->mPos);
		if (dist > 2048)
			dist = 2048;
		progress = dist * 307 / 2048;
	}

	if (G_POST_WATER_EFFECT == 0)
		doc->field_328 += baddy->field_80;
	if (doc->field_328 > 4) {
		doc->field_328 -= 4;
		doc->field_324++;
		if (doc->field_324 > 5)
			doc->field_324 = 0;
	}

	// Bar 1 (G_SUPER_DOC_TEXS[9])
	POLY_FT4* v7 = (POLY_FT4*)Panel_DrawTexturedPoly(G_SUPER_DOC_TEXS[9], 0);
	Panel_SetStretchedScreenCoords(
		gSuperDocOckBarCoords[0] - progress + 446,
		gSuperDocOckBarCoords[1] + *gSuperDocOckBarScreenOffset + 16,
		v7, G_SUPER_DOC_TEXS[9],
		gSuperDocOckBarCoords[2], gSuperDocOckBarCoords[3]);
	DCPanel_DrawTexturedPoly(1.0f, v7, G_SUPER_DOC_TEXS[9], 0);

	// Bar 2 (G_SUPER_DOC_TEXS[8])
	POLY_FT4* v8 = (POLY_FT4*)Panel_DrawTexturedPoly(G_SUPER_DOC_TEXS[8], 0);
	Panel_SetStretchedScreenCoords(
		gSuperDocOckBarCoords[4] + 446,
		gSuperDocOckBarCoords[5] + *gSuperDocOckBarScreenOffset + 16,
		v8, G_SUPER_DOC_TEXS[8],
		gSuperDocOckBarCoords[6], gSuperDocOckBarCoords[7]);
	DCPanel_DrawTexturedPoly(2.0f, v8, G_SUPER_DOC_TEXS[8], 0);

	print_if_false(doc->field_324 >= 0, "Error");
	print_if_false(doc->field_324 < 6, "Error");

	// 19 health pips
	for (int i = 0; i < 342; i += 18) {
		POLY_FT4* v10 = (POLY_FT4*)Panel_DrawTexturedPoly(G_SUPER_DOC_TEXS[0], 0);
		Panel_SetStretchedScreenCoords(
			i + gSuperDocOckBarCoords[8] + 138,
			gSuperDocOckBarCoords[9] + *gSuperDocOckBarScreenOffset + 28,
			v10, G_SUPER_DOC_TEXS[doc->field_324],
			gSuperDocOckBarCoords[10], gSuperDocOckBarCoords[11]);
		DCPanel_DrawTexturedPoly(4.0f, v10, G_SUPER_DOC_TEXS[0], 0);
	}

	// Bar 3 (G_SUPER_DOC_TEXS[6])
	POLY_FT4* v11 = (POLY_FT4*)Panel_DrawTexturedPoly(G_SUPER_DOC_TEXS[6], 0);
	Panel_SetStretchedScreenCoords(
		gSuperDocOckBarCoords[12] + 133,
		gSuperDocOckBarCoords[13] + *gSuperDocOckBarScreenOffset + 28,
		v11, G_SUPER_DOC_TEXS[6],
		gSuperDocOckBarCoords[14], gSuperDocOckBarCoords[15]);
	DCPanel_DrawTexturedPoly(3.0f, v11, G_SUPER_DOC_TEXS[6], 0);

	// Bar 4 (G_SUPER_DOC_TEXS[7])
	POLY_FT4* v12 = (POLY_FT4*)Panel_DrawTexturedPoly(G_SUPER_DOC_TEXS[7], 0);
	Panel_SetStretchedScreenCoords(
		gSuperDocOckBarCoords[16] + 480,
		gSuperDocOckBarCoords[17] + *gSuperDocOckBarScreenOffset + 28,
		v12, G_SUPER_DOC_TEXS[7],
		gSuperDocOckBarCoords[18], gSuperDocOckBarCoords[19]);
	DCPanel_DrawTexturedPoly(3.0f, v12, G_SUPER_DOC_TEXS[7], 0);

	// Anim
	SAnimFrame* anim = Spool_FindAnim("Sp", 1);
	anim += 2;
	i32 shake = 128;
	if (doc->field_378 > 0xC00) {
		i32 idx = (G_TIMER_RELATED << 4) & 0xFFF;
		i32 sin = G_RCOSSIN_TBL[idx].sin;
		i32 abs_sin = my_abs(sin);
		shake = (abs_sin << 7) >> 12;
	}

	i32 var_4 = 0;
	while (var_4 < 112) {
		POLY_FT4* v13 = (POLY_FT4*)Panel_DrawTexturedPoly(anim, 0);
		if (v13 != 0) {
			Panel_SetStretchedScreenCoords(
				gSuperDocOckBarCoords[20] + 470,
				var_4 + gSuperDocOckBarCoords[21] + *gSuperDocOckBarScreenOffset + 90,
				v13, anim,
				gSuperDocOckBarCoords[22], gSuperDocOckBarCoords[23]);
			((u8*)v13)[5] = (u8)shake;
			((u8*)v13)[6] = (u8)shake;
		}
		DCPanel_DrawTexturedPoly(3.0f, v13, anim, 0);
		var_4 += 16;
	}

	// Bar 5 (G_SUPER_DOC_TEXS[14])
	POLY_FT4* v14 = (POLY_FT4*)Panel_DrawTexturedPoly(G_SUPER_DOC_TEXS[14], 0);
	((u8*)v14)[5] = (u8)shake;
	((u8*)v14)[6] = (u8)shake;
	Panel_SetStretchedScreenCoords(
		gSuperDocOckBarCoords[24] + 448,
		gSuperDocOckBarCoords[25] + *gSuperDocOckBarScreenOffset + 55,
		v14, G_SUPER_DOC_TEXS[14],
		gSuperDocOckBarCoords[26], gSuperDocOckBarCoords[27]);
	DCPanel_DrawTexturedPoly(2.999f, v14, G_SUPER_DOC_TEXS[14], 0);

	// Anim 2 (anim+8)
	anim += 2;
	POLY_FT4* v15 = (POLY_FT4*)Panel_DrawTexturedPoly(anim, 0);
	if (v15 != 0) {
		Panel_SetStretchedScreenCoords(
			gSuperDocOckBarCoords[28] + 470,
			gSuperDocOckBarCoords[29] + *gSuperDocOckBarScreenOffset + 200,
			v15, anim,
			gSuperDocOckBarCoords[30], gSuperDocOckBarCoords[31]);
	}
	DCPanel_DrawTexturedPoly(3.0f, v15, anim, 0);

	// Flat shaded polys (field_378 based)
	i32 val = doc->field_378;
	i32 c0 = (((val << 7) - val) >> 12) + 128;
	i32 c1 = ((val << 8) - val) >> 12;
	i32 c2 = ((val << 4) * 7) >> 12;
	i32 h = (val >= 2048) ? ((val - 2048) << 7) >> 11 : 0;

	DCPanel_DrawFlatShadedPoly(3.0f,
		gSuperDocOckBarCoords[32] + 466,
		gSuperDocOckBarCoords[33] - c2 + *gSuperDocOckBarScreenOffset + 202,
		gSuperDocOckBarCoords[34] + 9,
		gSuperDocOckBarCoords[35] + c2,
		(u8)c0, (u8)c1, (u8)h, 0, 0);

	DCPanel_DrawFlatShadedPoly(4.0f,
		gSuperDocOckBarCoords[36] + 466,
		gSuperDocOckBarCoords[37] + *gSuperDocOckBarScreenOffset + 82,
		gSuperDocOckBarCoords[38] + 9,
		gSuperDocOckBarCoords[39] + 120,
		0, 0, 0, 0, 0);
}

// @Ok
// @Matching
void SuperDocOck_RelocatableModuleClear(void)
{
	CItem *pSearch = G_BADDY_LIST;

	while (pSearch)
	{
		CItem *pNext = pSearch->mNextItem;

		if (pSearch->mType == 308)
			delete pSearch;

		pSearch = pNext;
	}

	for (i32 i = 0; i < LEN_SUPER_OCK_TEXS; i++)
	{
		G_SUPER_DOC_TEXS[i] = 0;
	}
}

// @Ok
// @Matching
void SuperDocOck_RelocatableModuleInit(reloc_mod *pMod)
{
	pMod->mClearFunc = SuperDocOck_RelocatableModuleClear;
	pMod->field_C[0] = SuperDocOck_CreateSuperDocOck;
	pMod->field_C[1] = SuperDocOck_DisplayProgressBars;
}

// @Ok
INLINE i32* CSuperDocOck::GetNewCommandBlock(u32 a1)
{
	i32* res = static_cast<i32*>(DCMem_New(4 * a1, 0, 1, 0, 1));
	res[a1 - 1] = 0;

	if (!this->field_348)
	{
		this->field_348 = res;
	}
	else
	{
		i32* it = this->field_348;
		while (1)
		{
			if (!it[it[1] - 1])
				break;

			it = reinterpret_cast<i32*>(it[it[1] - 1]);
		}

		it[it[1] - 1] = reinterpret_cast<i32>(res);
	}

	return res;
}

// @Ok
i32 CSuperDocOck::Hit(SHitInfo* a2)
{
	if ( this->mHealth < 0 )
		return 0;
	if ( !this->mRMinor )
		return 0;
	if ( this->field_31C.bothFlags != 1024 )
		return 0;

	this->field_218 &= 0xFFFFFF1F;
	this->mHealth -= a2->field_8;

	if ( this->mHealth <= 0 )
	{
		this->PlaySingleAnim(0x1Fu, 0, -1);
		this->field_31C.bothFlags = 0x4000;
		this->dumbAssPad = 0;
		return 1;
	}

	if  (a2->field_0 & 8)
	{
		CSVector v9;
		v9.vx = 0;
		v9.vy = 0;
		v9.vz = 0;

		Utils_CalcAim(&v9, &this->mPos, &(this->mPos + (a2->field_C << 12)));

		i32 v7 = v9.vy - this->mAngles.vy;
		if (v7 < -2048)
		{
			v7 += 4096;
		}
		else if (v7 > 2048)
		{
			v7 -= 4096;
		}

		if (abs(v7) >= 0x600)
		{
			this->field_218 |= 0x80;
		}
		else if  (v7 < -256)
		{
			this->field_218 |= 0x20;
		}
		else if  (v7 > 256)
		{
			this->field_218 |= 0x40;
		}
	}

	this->field_31C.bothFlags = 0x2000;
	this->dumbAssPad = 0;
	return 1;
}

// @Ok
// @Test
void CSuperDocOck::DoPhysics(void)
{
	if (!this->field_338)
	{
			if (this->field_218 & 0x100)
			{
				CSVector v8;
				v8.vx = 0;
				v8.vy = 0;
				v8.vz = 0;

				Utils_CalcAim(&v8, &this->mPos, &this->field_240);

				i16 vx = v8.vx;
				v8.vx = 0;
				Utils_TurnTowards(
					this->mAngles,
					&this->mAngVel,
					&this->mAngAcc,
					v8,
					10);
				v8.vx = vx;

				i32 v5 = abs(this->mAngVel.vy);
				i32 v6;
				if ( v5 >= 64 )
					v6 = 0;
				else
					v6 = (64 - v5) << 6;
				Utils_GetVecFromMagDir(&this->mVel, (v6 * (this->field_374 >> 12)) >> 12, &v8);
			}
			else
			{
				this->mAngVel.vz = 0;
				this->mAngVel.vy = 0;
				this->mAngVel.vx = 0;
				this->mAngAcc.vz = 0;
				this->mAngAcc.vy = 0;
				this->mAngAcc.vx = 0;
			}
	}


	i16 v7 = this->mAngVel.vy + this->mAngAcc.vy;

	this->mAngVel.vx += this->mAngAcc.vx;
	this->mAngVel.vx -= this->mAngVel.vx >> 2;

	this->mAngVel.vy = v7 - (v7 >> 2);
	this->mAngVel.KillSmall();

	for (i32 i = 0; i < this->field_80; i++)
	{
		this->mPos += this->mVel;
		this->mAngles += this->mAngVel;
	}

	this->mAngles.KillSmall();
}

// @Ok
void CSuperDocOck::PlaySounds(void)
{
	switch (this->mAnim)
	{
		case 1:
			if (!(this->field_364 & 1) && this->mFrame >= 0)
			{
				SFX_PlayPos((Rnd(3) + 230) | 0x8000, &this->mPos, 0);
				this->field_364 |= 1u;
			}
			else if (!(this->field_364 & 2) && this->mFrame >= 20)
			{
				SFX_PlayPos((Rnd(3) + 230) | 0x8000, &this->mPos, 0);
				this->field_364 |= 2u;
			}
			break;
		case 4:
			if (!(this->field_364 & 1) && this->mFrame >= 0)
			{
				SFX_PlayPos((Rnd(3) + 230) | 0x8000, &this->mPos, 0);
				this->field_364 |= 1u;
			}
			break;
		case 6:
			if (!(this->field_364 & 1) && this->mFrame >= 20)
			{
				SFX_PlayPos((Rnd(3) + 230) | 0x8000, &this->mPos, 0);
				this->field_364 |= 1u;
			}
			break;
	}
}

// @Ok
// @Test
// Not sure what they did in the register array asignment when v2 > v3
// sub i16 but then move i32 and assign i16
void CSuperDocOck::HangAndGetBeaten(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			i16 v5;
			v5 = Rnd(120) + 120;
			print_if_false(1u, "Bad register index");

			this->realRegisterArr[0] = v5;

			this->mCBodyFlags |= 0x10;
			this->mRMinor = 100;
			this->dumbAssPad++;

			break;
		case 1:
			print_if_false(1u, "Bad register index");
			i32 v2 = this->realRegisterArr[0];
			i32 v3 = this->field_80;

			if ( v2 > v3 )
			{
				i32 v4;
				v4 = v2 - v3;

				print_if_false(1u, "Bad register index");
				this->realRegisterArr[0] = v4;
			}
			else
			{
				print_if_false(1u, "Bad register index");
				this->realRegisterArr[0] = 0;
				this->mCBodyFlags &= ~0x10u;
				this->mRMinor = 0;
				this->field_364 = 0;
				this->RunAnim(0x18u, 0, -1);
				this->dumbAssPad = 0;
				this->field_31C.bothFlags = 2048;
			}
			break;
	}
}

// @Ok
// @Test
void CSuperDocOck::CreateExplosion(i32 a2, i32)
{
	CVector a3;
	a3.vx = 0;
	a3.vy = 0;
	a3.vz = 0;

	Trig_GetPosition(&a3, a2);
	SFX_PlayPos(0x23u, &a3, 0);

	CSVector v7;
	v7.vx = 0;
	v7.vy = 0;
	v7.vz = 0;
	Utils_CalcAim(&v7, &this->mPos, &a3);

	i32 v4 = v7.vy - this->mAngles.vy;
	if (v4 < -2048)
	{
		v4 += 4096;
	}
	else if (v4 > 2048)
	{
		v4 -= 4096;
	}

	if (abs(v4) >= 0x600)
	{
		this->field_218 |= 0x80;
	}
	else if  (v4 < -256)
	{
		this->field_218 |= 0x20;
	}
	else if  (v4 > 256)
	{
		this->field_218 |= 0x40;
	}

	this->mVel.vz = 0;
	this->mVel.vy = 0;
	this->mVel.vx = 0;
	this->field_218 &= ~0x100;
	this->field_31C.bothFlags = 0x2000;
	this->dumbAssPad = 0;
}

// @Ok
void CSuperDocOck::PlayIdleOrGloatAnim(void)
{
	if ( !(this->field_218 & 0x10))
	{
		if ( !this->field_3D8 )
		{
			this->PlaySingleAnim(22, 0, -1);
			return;
		}

		if ( this->field_3E0 > 600 || G_MECHLIST_PLAYER->mHealth <= 0 )
		{
			if ( this->field_3D4 == 1 )
				this->PlaySingleAnim(35, 0, -1);
			else
				this->PlaySingleAnim(1, 0, -1);

			this->field_3E0 = 0;
			this->field_31C.bothFlags = 0x8000;
			this->dumbAssPad = 0;
		}
		else
		{
			this->PlaySingleAnim(1, 0, -1);
		}
	}
}

// @Ok
void CSuperDocOck::Gloat(void)
{
	if ( this->mAnimFinished )
	{
		this->mAnimSpeed = 0x10000;
		this->PlayIdleOrGloatAnim();
	}
}

// @Ok
INLINE void CSuperDocOck::Initialise(void)
{
	this->field_39C = 455;
	this->field_368 = this->mNode;
	this->field_31C.bothFlags = 0x10000;
	this->dumbAssPad = 0;
}

// @Ok
INLINE void CSuperDocOck::PlaySingleAnim(u32 a2, i32 a3, i32 a4)
{
	this->field_364 = 0;
	this->RunAnim(a2, a3, a4);
}

// @Ok
CSuperDocOck::~CSuperDocOck(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->KillAllCommandBlocks();

	delete this->field_360;

	for (i32 i = 0; i< 4; i++)
	{
		if (this->field_3B4[i])
			Mem_Delete(this->field_3B4[i]);

		delete this->field_404[i];
		delete this->field_3F4[i];
	}
}

// @Ok
// @AlmostMatching: global assingments slightly out of order
CSuperDocOck::CSuperDocOck(i16 *a2, i32 a3)
{
	this->field_344 = this->SquirtAngles(reinterpret_cast<i16*>(this->SquirtPos(a2)));

	this->InitItem("superock");
	this->mFlags |= 0x480;
	this->mCBodyFlags &= 0xFFEF;

	this->mpLight = &M3d_SuperOckLight;

	this->mHealth = 500;
	this->mRMinor = 0;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));

	this->mType = 309;
	this->field_1F4 = a3;
	this->mNode = a3;

	this->field_36C = 1024;
	this->field_374 = 0x10000;
	this->field_370 = 0x10000;
	this->field_3D8 = 4;
	this->field_31C.bothFlags = 1;
	this->field_21E = 100;

	gBombRelated = 4096;
	gBombAIRelated = 0xFFFFFF;
	gBombDieRelatedTwo = 1;
	gBombDieTimerRelated = G_TIMER_RELATED;

	this->field_194 = 0xFFFE0000;
	this->field_198 = 0x1FFF;
}

// @Ok
void SuperDocOck_CreateSuperDocOck(const u32 *stack, u32 *result)
{
	i16* v2 = reinterpret_cast<i16*>(*stack);
	i32 v3 = static_cast<i32>(stack[1]);

	*result = reinterpret_cast<u32>(new CSuperDocOck(v2, v3));
}

// @Ok
void CSuperDocOck::Shouldnt_DoPhysics_Be_Virtual(void)
{
	this->DoPhysics();
}

// @Ok
void CSuperDocOck::RenderClaws(void)
{
	M3d_Render(this->field_3F4[0]);
}

// @Ok
// @Matching
INLINE i32* CSuperDocOck::KillCommandBlock(i32* a1)
{
	i32* res = reinterpret_cast<i32*>(a1[a1[1]-1]);

	if (this->field_348 == a1)
	{
		this->field_348 = res;
	}
	else
	{
		i32* it = this->field_348;

		while (it)
		{
			if (a1 == reinterpret_cast<i32*>(it[it[1]-1]))
			{
				it[it[1]-1] = reinterpret_cast<i32>(res);
				break;
			}

			it = reinterpret_cast<i32*>(it[it[1]-1]);
		}
	}

	Mem_Delete(reinterpret_cast<void*>(a1));
	return res;
}

// @Ok
// @Matching
INLINE void CSuperDocOck::KillAllCommandBlocks(void)
{
	for (int* cur = this->field_348; cur; cur = this->KillCommandBlock(cur))
		;
	this->field_348 = 0;
}

// @NotOk
// 0x4D09E0, behaviour follows the original, 58 mnemonic
// diffs left.
// Same integer bezier as CDocOc::UniformCurveTesselator.
// 58 mnemonic diffs left.
void CSuperDocOck::UniformCurveTesselator(CVector* pControl, u32 numPoints,
		SSimpleRibbonParams* pOut)
{
	pOut[0].mPos = (pControl[0] << 12) + this->mPos;
	pOut[numPoints - 1].mPos = (pControl[3] << 12) + this->mPos;

	i32 t = 0;
	for (u32 i = 1; i < numPoints - 1; i++)
	{
		i32 x = 0;
		i32 y = 0;
		i32 z = 0;

		t += this->field_39C;

		i32 s = 4096 - t;
		i32 s2 = (s * s) >> 12;
		i32 weight = ((4096 - t) * s2) >> 12;

		for (u32 c = 0; c < 4; c++)
		{
			CVector* pPos = &pControl[c];
			x += weight * pPos->vx;
			z += weight * pPos->vz;
			y += weight * pPos->vy;

			if (c == 0)
				weight = (3 * t * s2) >> 12;
			else if (c == 1)
				weight = (t * ((3 * t * s) >> 12)) >> 12;
			else if (c == 2)
				weight = (t * ((t * t) >> 12)) >> 12;
		}

		pOut[i].mPos.vx = this->mPos.vx + x;
		pOut[i].mPos.vy = y + this->mPos.vy;
		pOut[i].mPos.vz = z + this->mPos.vz;
	}
}

// Model hooks of the four arms, seven per arm (two bezier halves).
static const i16 gSuperDocOckArmHooks[4][7] =
{
	{ 17, 18, 19, 20, 21, 22, 23 },
	{ 31, 32, 33, 34, 35, 36, 37 },
	{ 24, 25, 26, 27, 28, 29, 30 },
	{ 38, 39, 40, 41, 42, 43, 44 },
};

// @NotOk
// 0x4CD7A0, behaviour follows the original (the unrolled hook reads are
// written as a loop), 605 mnemonic
// diffs left.
// 605 mnemonic diffs left.
void CSuperDocOck::BuildArms(void)
{
	for (i32 ribbon = 0; ribbon < 4; ribbon++)
	{
		if (!this->field_404[ribbon])
		{
			this->field_404[ribbon] = new CSimpleTexturedRibbon(18);
			this->field_404[ribbon]->SetTexture(
					Spool_FindTextureEntry(const_cast<char*>("doc_arms2")));
			this->field_404[ribbon]->SetOpaque();
			this->field_404[ribbon]->SetRGB(128, 128, 128);
			this->field_404[ribbon]->mProtected = 1;

			for (i32 point = 0; point < 19; point++)
				this->field_404[ribbon]->field_44[point].mWidth = 10;
		}
	}

	CVector control[4];

	SHook hook;
	hook.Part.vx = 0;
	hook.Part.vy = 0;
	hook.Part.vz = 0;

	for (i32 arm = 0; arm < 4; arm++)
	{
		const i16* pHooks = gSuperDocOckArmHooks[arm];

		for (i32 h = 0; h < 4; h++)
		{
			hook.Offset = pHooks[h];
			M3dUtils_GetDynamicHookPosition(
					reinterpret_cast<VECTOR*>(&control[h]), this, &hook);
			control[h] -= this->mPos;
			control[h] >>= 12;
		}

		this->UniformCurveTesselator(control, 10, this->field_404[arm]->field_44);

		control[0] = control[3];

		for (i32 h2 = 1; h2 < 4; h2++)
		{
			hook.Offset = pHooks[h2 + 3];
			M3dUtils_GetDynamicHookPosition(
					reinterpret_cast<VECTOR*>(&control[h2]), this, &hook);
			control[h2] -= this->mPos;
			control[h2] >>= 12;
		}

		this->UniformCurveTesselator(control, 10, &this->field_404[arm]->field_44[9]);
	}

	// the claws at the arm tips, chained so RenderClaws draws all four
	for (i32 claw = 3; claw >= 0; claw--)
	{
		if (!this->field_3F4[claw])
		{
			this->field_3F4[claw] = new CBody();
			this->field_3F4[claw]->InitItem(G_OBJ_FILE);
			this->field_3F4[claw]->mFlags &= ~2;
			this->field_3F4[claw]->mModel =
				Spool_GetModel(0xCAB96557, G_OBJ_FILE_REGION);

			if (claw == 3)
				this->field_3F4[3]->mNextItem = 0;
			else
				this->field_3F4[claw]->mNextItem = this->field_3F4[claw + 1];
		}

		this->field_3F4[claw]->mPos = this->field_404[claw]->field_44[18].mPos;
		Utils_CalcAim(&this->field_3F4[claw]->mAngles,
				&this->field_404[claw]->field_44[17].mPos,
				&this->field_404[claw]->field_44[18].mPos);
	}
}

// @Ok
// @Matching
// 0x4CCD50, like CDocOc::TrackArm. The original never tests these points
// against the player, so the arm attacks of this boss cannot hurt.
void CSuperDocOck::TrackArm(u32 arm, u32 count, i32 mask)
{
	print_if_false(arm < 4, "Bad arm");
	this->field_3A4[arm] = mask;

	if (this->field_3B4[arm])
	{
		Mem_Delete(this->field_3B4[arm]);
		this->field_3B4[arm] = 0;
	}

	if (count)
	{
		this->field_3B4[arm] = static_cast<CVector*>(
				DCMem_New(count * sizeof(CVector), 0, 1, 0, 1));
		this->field_3A4[arm] |= 0x80000000;
	}
}

// @NotOk
// 0x4D0BA0, behaviour follows the original, 155 mnemonic
// diffs left.
// Flat shadow quad around four model hooks, like CPlayer::DoMGSShadow.
// 155 mnemonic diffs left.
void CSuperDocOck::DoMGSShadow(void)
{
	CVector corners[4];
	i32 i;
	for (i = 0; i < 4; i++)
	{
		corners[i].vx = 0;
		corners[i].vy = 0;
		corners[i].vz = 0;
	}

	SHook hook;
	hook.Part.vx = 0;
	hook.Part.vy = 0;
	hook.Part.vz = 0;

	hook.Offset = 3;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&corners[0]), this, &hook);
	hook.Offset = 6;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&corners[1]), this, &hook);
	hook.Offset = 16;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&corners[2]), this, &hook);
	hook.Offset = 13;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&corners[3]), this, &hook);

	for (i = 0; i < 4; i++)
		corners[i] -= this->mPos;

	i32 minX = -64;
	i32 minZ = -64;
	i32 maxX = 64;
	i32 maxZ = 64;

	// bounds in model space
	MATRIX inverse;
	M3dMaths_TransposeMatrix1(&this->mTransform, &inverse);
	gte_SetRotMatrix(&inverse);
	for (i = 0; i < 4; i++)
	{
		corners[i] >>= 12;
		gte_ldlvl(reinterpret_cast<VECTOR*>(&corners[i]));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&corners[i]));

		if (corners[i].vx > maxX)
			maxX = corners[i].vx;
		else if (corners[i].vx < minX)
			minX = corners[i].vx;

		if (corners[i].vz > maxZ)
			maxZ = corners[i].vz;
		else if (corners[i].vz < minZ)
			minZ = corners[i].vz;
	}

	corners[0].vx = minX;
	corners[0].vy = 0;
	corners[0].vz = maxZ;
	corners[1].vx = minX;
	corners[1].vy = 0;
	corners[1].vz = minZ;
	corners[2].vx = maxX;
	corners[2].vy = 0;
	corners[2].vz = maxZ;
	corners[3].vx = maxX;
	corners[3].vy = 0;
	corners[3].vz = minZ;

	// back to the world, flat on the ground
	i32 ground = this->mShadowPos.vy;
	gte_SetRotMatrix(&this->mTransform);
	for (i = 0; i < 4; i++)
	{
		gte_ldlvl(reinterpret_cast<VECTOR*>(&corners[i]));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&corners[i]));
		corners[i] <<= 12;
		corners[i].vx += this->mPos.vx;
		corners[i].vy = ground;
		corners[i].vz += this->mPos.vz;
	}

	if (!this->field_3A0)
	{
		this->field_3A0 = new CQuadBit();
		this->field_3A0->SetTexture(0, 0);
		this->field_3A0->mFrigDeltaZ = 32;
	}

	this->field_3A0->SetTransparency(64);
	this->field_3A0->SetSubtractiveTransparency();
	this->field_3A0->SetCorners(corners[0], corners[1], corners[2], corners[3]);
}

// @Ok
// @Matching
// Same code as CDocOc::PlayXA (0x434F50, the linker kept one copy).
void CSuperDocOck::PlayXA(i32 channel, i32 track, i32 chance)
{
	if (static_cast<i32>(Rnd(100)) <= chance)
		Redbook_XAPlayPos(channel, track, &this->mPos, 0);
}

// XA lines said after a hit, channel and track pairs. Original table at
// 0x55799C.
static const i32 gSuperDocOckHitXA[4] = { 69, 2, 69, 3 };

// @Bogus
// The arm attacks do this inline. field_3C4 is never set in the original, so
// it does not happen.
INLINE void CSuperDocOck::HitPlayer(i32 damage)
{
	SHitInfo hit;
	hit.field_0 = 12;
	hit.field_8 = damage;
	hit.field_4 = 20;

	VECTOR dir;
	dir.vx = (G_MECHLIST_PLAYER->mPos.vx - this->mPos.vx) >> 12;
	dir.vy = 0;
	dir.vz = (G_MECHLIST_PLAYER->mPos.vz - this->mPos.vz) >> 12;
	VectorNormal(&dir, reinterpret_cast<VECTOR*>(&hit.field_C));

	G_MECHLIST_PLAYER->Hit(&hit);

	i32 line = Rnd(4) & 0xFE;
	this->PlayXA(gSuperDocOckHitXA[line], gSuperDocOckHitXA[line + 1], 60);
}

// @NotOk
// 0x4CE970, behaviour follows the original, 289 mnemonic
// diffs left.
// Nothing in the exe enters the arm attack states of this boss except
// ZeroArmStandardAttack. Kept for completeness.
// 289 mnemonic diffs left.
void CSuperDocOck::FourArmStandardAttack(void)
{
	i32 range = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
	if (range < 1024)
		this->mAnimSpeed = (((1024 - range) << 16) >> 10) + 0x10000;

	this->field_3E0 += this->field_80;

	switch (this->dumbAssPad)
	{
		case 0:
			this->PlaySingleAnim(36, 0, -1);
			this->realRegisterArr[0] = 36;
			this->realRegisterArr[2] = 999;
			this->realRegisterArr[3] = 0;
			this->TrackArm(0, 6, 0x7E000);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->field_3C4[0] || this->field_3C4[1]
					|| this->field_3C4[2] || this->field_3C4[3])
			{
				this->HitPlayer(10);
				this->realRegisterArr[3] = 1;
			}

			if (this->mAnimFinished)
			{
				if ((this->field_218 & 0x10) || this->field_3E0 > 600)
					this->realRegisterArr[3] = 1;

				switch (this->mAnim)
				{
					case 36:
					{
						i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
						if (!this->realRegisterArr[3] && dist > 450)
						{
							this->PlaySingleAnim(37, 0, -1);
							this->realRegisterArr[2] = this->mFrame;
						}
						else
						{
							this->PlaySingleAnim(40, 0, -1);
							this->dumbAssPad++;
							return;
						}
						break;
					}
					case 37:
					{
						i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
						if (!this->realRegisterArr[3] && dist > 450)
						{
							this->PlaySingleAnim(39, 0, -1);
							this->realRegisterArr[2] = this->mFrame;
						}
						else
						{
							this->PlaySingleAnim(38, 0, -1);
							this->dumbAssPad++;
							return;
						}
						break;
					}
					case 39:
					{
						i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
						if (!this->realRegisterArr[3] && dist > 450)
						{
							this->PlaySingleAnim(37, 0, -1);
							this->realRegisterArr[2] = this->mFrame;
						}
						else
						{
							this->PlaySingleAnim(40, 0, -1);
							this->dumbAssPad++;
							return;
						}
						break;
					}
				}
			}

			if (this->mFrame >= this->realRegisterArr[2])
			{
				if (this->realRegisterArr[0] == 36)
				{
					this->TrackArm(2, 6, 0x7E000);
					this->TrackArm(3, 6, 0x7E000);
					this->realRegisterArr[0] = this->mAnim;
					this->realRegisterArr[2] = 999;
				}
				else if (this->realRegisterArr[0] == 37)
				{
					this->TrackArm(0, 6, 0x7E000);
					this->TrackArm(1, 6, 0x7E000);
					this->TrackArm(3, 0, 0);
					this->realRegisterArr[0] = this->mAnim;
					this->realRegisterArr[2] = 999;
				}
				else if (this->realRegisterArr[0] == 39)
				{
					this->TrackArm(2, 6, 0x7E000);
					this->TrackArm(3, 6, 0x7E000);
					this->TrackArm(1, 0, 0);
					this->realRegisterArr[0] = this->mAnim;
					this->realRegisterArr[2] = 999;
				}
			}
			break;
		case 2:
			if (this->mAnimFinished)
			{
				this->TrackArm(0, 0, 0);
				this->TrackArm(1, 0, 0);
				this->TrackArm(2, 0, 0);
				this->TrackArm(3, 0, 0);
				this->PlayIdleOrGloatAnim();
			}
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}
}

// @NotOk
// 0x4CF360, behaviour follows the original, 203 mnemonic
// diffs left.
// 203 mnemonic diffs left.
void CSuperDocOck::ThreeArmStandardAttack(void)
{
	i32 range = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
	if (range < 1024)
		this->mAnimSpeed = (((1024 - range) << 16) >> 10) + 0x10000;

	this->field_3E0 += this->field_80;

	switch (this->dumbAssPad)
	{
		case 0:
			this->realRegisterArr[1] = 28;
			this->realRegisterArr[2] = 40;
			this->PlaySingleAnim(10, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame >= this->realRegisterArr[1])
			{
				this->TrackArm(0, 3, 0x70000);
				this->TrackArm(1, 3, 0x70000);
				this->TrackArm(2, 3, 0x70000);
				this->TrackArm(3, 3, 0x70000);
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->realRegisterArr[2] && this->mFrame >= this->realRegisterArr[2])
			{
				this->TrackArm(0, 0, 0);
				this->TrackArm(1, 0, 0);
				this->TrackArm(2, 0, 0);
				this->TrackArm(3, 0, 0);
				this->realRegisterArr[2] = 0;
			}

			// register 0 is left over from an earlier state
			if (this->field_3C4[this->realRegisterArr[0]])
			{
				this->HitPlayer(10);
				this->realRegisterArr[3] = 1;
			}

			if (this->mAnimFinished)
				this->PlayIdleOrGloatAnim();
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}
}

// @NotOk
// 0x4CF720, behaviour follows the original, 366 mnemonic
// diffs left.
// 366 mnemonic diffs left.
void CSuperDocOck::TwoArmStandardAttack(void)
{
	i32 range = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
	if (range < 1024)
		this->mAnimSpeed = (((1024 - range) << 16) >> 10) + 0x10000;

	this->field_3E0 += this->field_80;

	switch (this->dumbAssPad)
	{
		case 0:
			this->PlaySingleAnim(11, 0, -1);
			this->realRegisterArr[0] = 0;
			this->realRegisterArr[1] = 7;
			this->realRegisterArr[2] = 99;
			this->realRegisterArr[3] = 0;
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame >= this->realRegisterArr[1])
			{
				this->TrackArm(this->realRegisterArr[0], 1, 0x40000);
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->field_3C4[this->realRegisterArr[0]])
			{
				this->HitPlayer(10);
				this->realRegisterArr[3] = 1;
			}

			if (this->mAnimFinished)
			{
				if ((this->field_218 & 0x10) || this->field_3E0 > 600)
					this->realRegisterArr[3] = 1;

				switch (this->mAnim)
				{
					case 11:
						this->PlaySingleAnim(12, 0, -1);
						this->realRegisterArr[2] = this->mFrame;
						break;
					case 12:
					{
						this->TrackArm(this->realRegisterArr[0], 0, 0);
						i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
						if (this->realRegisterArr[3] || dist <= 450)
						{
							this->PlaySingleAnim(14, 0, -1);
							this->dumbAssPad++;
							return;
						}
						this->PlaySingleAnim(13, 0, -1);
						this->realRegisterArr[2] = this->mFrame;
						break;
					}
					case 13:
					{
						this->TrackArm(this->realRegisterArr[0], 0, 0);
						i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
						if (this->realRegisterArr[3] || dist <= 450)
						{
							this->PlaySingleAnim(15, 0, -1);
							this->dumbAssPad++;
							return;
						}
						this->PlaySingleAnim(12, 0, -1);
						this->realRegisterArr[2] = this->mFrame;
						break;
					}
				}
			}

			if (this->mFrame >= this->realRegisterArr[2])
			{
				this->dumbAssPad--;
				this->TrackArm(this->realRegisterArr[0], 0, 0);

				switch (this->realRegisterArr[0])
				{
					case 0:
						this->realRegisterArr[0] = 3;
						this->realRegisterArr[1] = 8;
						this->realRegisterArr[2] = 14;
						break;
					case 1:
						this->realRegisterArr[0] = 0;
						this->realRegisterArr[1] = 22;
						this->realRegisterArr[2] = 28;
						break;
					case 2:
						this->realRegisterArr[0] = 1;
						this->realRegisterArr[1] = 8;
						this->realRegisterArr[2] = 14;
						break;
					case 3:
						this->realRegisterArr[0] = 2;
						this->realRegisterArr[1] = 22;
						this->realRegisterArr[2] = 28;
						break;
				}
			}
			break;
		case 3:
			if (this->mAnimFinished)
				this->PlayIdleOrGloatAnim();
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}
}

// @NotOk
// 0x4CFDB0, behaviour follows the original, 364 mnemonic
// diffs left.
// 364 mnemonic diffs left.
void CSuperDocOck::OneArmStandardAttack(void)
{
	i32 range = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
	if (range < 1024)
		this->mAnimSpeed = (((1024 - range) << 16) >> 10) + 0x10000;

	this->field_3E0 += this->field_80;

	switch (this->dumbAssPad)
	{
		case 0:
			this->PlaySingleAnim(16, 0, -1);
			this->realRegisterArr[0] = 0;
			this->realRegisterArr[1] = 7;
			this->realRegisterArr[2] = 99;
			this->realRegisterArr[3] = 0;
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame >= this->realRegisterArr[1])
			{
				this->TrackArm(this->realRegisterArr[0], 6, 0x7E000);
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->field_3C4[this->realRegisterArr[0]])
			{
				this->HitPlayer(10);
				this->realRegisterArr[3] = 1;
			}

			if (this->mAnimFinished)
			{
				if ((this->field_218 & 0x10) || this->field_3E0 > 600)
					this->realRegisterArr[3] = 1;

				switch (this->mAnim)
				{
					case 16:
						this->PlaySingleAnim(17, 0, -1);
						this->realRegisterArr[2] = this->mFrame;
						break;
					case 17:
					{
						this->TrackArm(this->realRegisterArr[0], 0, 0);
						i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
						if (this->realRegisterArr[3] || dist <= 450)
						{
							this->PlaySingleAnim(19, 0, -1);
							this->dumbAssPad++;
							return;
						}
						this->PlaySingleAnim(18, 0, -1);
						this->realRegisterArr[2] = this->mFrame;
						break;
					}
					case 18:
					{
						this->TrackArm(this->realRegisterArr[0], 0, 0);
						i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
						if (this->realRegisterArr[3] || dist <= 450)
						{
							this->PlaySingleAnim(20, 0, -1);
							this->dumbAssPad++;
							return;
						}
						this->PlaySingleAnim(17, 0, -1);
						this->realRegisterArr[2] = this->mFrame;
						break;
					}
				}
			}

			if (this->mFrame >= this->realRegisterArr[2])
			{
				this->dumbAssPad--;
				this->TrackArm(this->realRegisterArr[0], 0, 0);

				switch (this->realRegisterArr[0])
				{
					case 0:
						this->realRegisterArr[0] = 3;
						this->realRegisterArr[1] = 8;
						this->realRegisterArr[2] = 14;
						break;
					case 1:
						this->realRegisterArr[0] = 0;
						this->realRegisterArr[1] = 22;
						this->realRegisterArr[2] = 28;
						break;
					case 2:
						this->realRegisterArr[0] = 1;
						this->realRegisterArr[1] = 8;
						this->realRegisterArr[2] = 14;
						break;
					case 3:
						this->realRegisterArr[0] = 2;
						this->realRegisterArr[1] = 22;
						this->realRegisterArr[2] = 28;
						break;
				}
			}
			break;
		case 3:
			if (this->mAnimFinished)
				this->PlayIdleOrGloatAnim();
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}
}

// XA lines, channel and track pairs. Original table at 0x557984.
static const i32 gSuperDocOckZeroArmXA[6] = { 68, 13, 68, 14, 68, 15 };

// @NotOk
// 0x4D04C0, behaviour follows the original, 217 mnemonic
// diffs left.
// 217 mnemonic diffs left.
void CSuperDocOck::ZeroArmStandardAttack(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			i32 line = Rnd(6) & 0xFE;
			this->PlayXA(gSuperDocOckZeroArmXA[line], gSuperDocOckZeroArmXA[line + 1], 60);
			this->dumbAssPad++;
			break;
		}
		case 1:
			if (this->mFrame >= 16)
			{
				this->TrackArm(0, 5, 0x7C000);
				this->TrackArm(1, 5, 0x7C000);
				this->TrackArm(2, 5, 0x7C000);
				this->TrackArm(3, 5, 0x7C000);
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->field_3C4[0] || this->field_3C4[1]
					|| this->field_3C4[2] || this->field_3C4[3])
			{
				this->HitPlayer(40);
			}

			if (this->mAnimFinished)
			{
				if (this->mAnim == 24)
				{
					this->PlaySingleAnim(25, 0, -1);
				}
				else
				{
					this->PlaySingleAnim(this->field_3D4 == 1 ? 41 : 26, 0, -1);
					this->field_218 |= 1;
					this->TrackArm(0, 0, 0);
					this->TrackArm(1, 0, 0);
					this->TrackArm(2, 0, 0);
					this->TrackArm(3, 0, 0);
					this->dumbAssPad++;
				}
			}
			break;
		case 3:
			if (this->mAnimFinished)
			{
				this->field_3EC++;
				this->field_3D8 = 4;
				this->PlayIdleOrGloatAnim();
			}
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}
}

// @NotOk
// 0x4CC1F0, behaviour follows the original, 498 mnemonic
// diffs left.
// Script interpreter like CDocOc::SynthesizeAnalogueInput, with two more
// commands: 2 walks to a node and 5 flies to a node.
// 498 mnemonic diffs left.
void CSuperDocOck::SynthesizeAnalogueInput(void)
{
	this->field_33C += this->field_80;

	if (G_SUBMARINER_DIE_RELATED)
	{
		this->field_340 = 0;
		this->KillAllCommandBlocks();

		if (this->field_350)
		{
			Trig_GetPosition(&this->mPos, this->field_350);
			u16* pLinks = reinterpret_cast<u16*>(Trig_GetLinksPointer(this->field_350));
			if (pLinks[0])
			{
				CVector target;
				Trig_GetPosition(&target, pLinks[1]);
				target.vy = this->mPos.vy;
				Utils_CalcAim(&this->mAngles, &this->mPos, &target);
			}
		}
	}

	while (this->field_340)
	{
		i32 delay = *this->field_344;
		if (delay != -1 && static_cast<u32>(delay) > static_cast<u32>(this->field_33C))
			break;

		this->field_344++;
		this->field_33C = 0;

		switch (*this->field_344++)
		{
			case 1:
			{
				CVector pos;
				Trig_GetPosition(&pos, *this->field_344++);
				i32 height = Utils_GetGroundHeight(&pos, 0, 2048, 0);
				this->mPos.vx = pos.vx;
				this->mPos.vy = height - (this->field_21E << 12);
				this->mPos.vz = pos.vz;
				break;
			}
			case 2:
			{
				i32* pOld = this->field_348;
				while (pOld)
				{
					i32* pNext = reinterpret_cast<i32*>(pOld[pOld[1] - 1]);
					if (pOld[0] == 6)
						this->KillCommandBlock(pOld);
					pOld = pNext;
				}

				CVector pos;
				Trig_GetPosition(&pos, *this->field_344++);
				i32* pBlock = this->GetNewCommandBlock(5);
				pBlock[0] = 2;
				pBlock[1] = 5;
				pBlock[2] = pos.vx;
				pBlock[3] = pos.vz;
				this->field_340 = 0;
				break;
			}
			case 4:
			{
				i32 a = *this->field_344++;
				i32 b = *this->field_344++;
				i32 c = *this->field_344++;
				Redbook_XAPlay(a, b, c);
				break;
			}
			case 5:
			{
				i32 node = *this->field_344++;
				i32 speed = *this->field_344++;
				CVector pos;
				Trig_GetPosition(&pos, node);
				i32* pBlock = this->GetNewCommandBlock(7);
				pBlock[0] = 5;
				pBlock[1] = 7;
				pBlock[2] = pos.vx;
				pBlock[3] = pos.vy;
				pBlock[4] = pos.vz;
				pBlock[5] = speed;
				this->field_340 = 0;
				break;
			}
			case 6:
			{
				i32 anim = *this->field_344++;
				i32 time = *this->field_344++;
				i32* pBlock = this->GetNewCommandBlock(5);
				pBlock[0] = 6;
				pBlock[1] = 5;
				pBlock[2] = anim;
				pBlock[3] = time + this->field_80;
				break;
			}
			case 8:
			{
				i32 value = *this->field_344++;
				i32 time = *this->field_344++;
				i32* pBlock = this->GetNewCommandBlock(5);
				pBlock[0] = 8;
				pBlock[1] = 5;
				pBlock[2] = value;
				pBlock[3] = time + this->field_80;
				break;
			}
			case 15:
			{
				i32 anim = *this->field_344++;
				i32* pBlock = this->GetNewCommandBlock(3);
				pBlock[0] = 15;
				pBlock[1] = 3;
				this->field_340 = 0;
				if (this->mAnim != anim || this->mAnimFinished)
					this->RunAnim(anim, 0, -1);
				break;
			}
			case 16:
				this->field_350 = *this->field_344++;
				break;
			case 255:
				this->field_340 = 0;
				break;
		}
	}

	i32* pBlock = this->field_348;
	while (pBlock)
	{
		switch (pBlock[0])
		{
			case 2:
			{
				CVector target;
				target.vx = pBlock[2];
				target.vy = 0;
				target.vz = pBlock[3];

				if (Utils_XZDist(&target, &this->mPos) >= 64)
				{
					CVector from;
					from.vx = this->mPos.vx;
					from.vy = 0;
					from.vz = this->mPos.vz;

					CSVector aim;
					aim.vx = 0;
					aim.vy = 0;
					aim.vz = 0;
					Utils_CalcAim(&aim, &from, &target);
					Utils_GetVecFromMagDir(&this->mVel, 16, &aim);
					Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, aim, 8);
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				else
				{
					pBlock = this->KillCommandBlock(pBlock);
					this->mVel.vz = 0;
					this->mVel.vy = 0;
					this->mVel.vx = 0;
					this->mAngVel.vz = 0;
					this->mAngVel.vy = 0;
					this->mAngVel.vx = 0;
					this->mAngAcc.vz = 0;
					this->mAngAcc.vy = 0;
					this->mAngAcc.vx = 0;
					this->field_340 = 1;
				}
				break;
			}
			case 5:
			{
				CVector target;
				target.vx = pBlock[2];
				target.vy = pBlock[3];
				target.vz = pBlock[4];
				i32 speed = pBlock[5];

				if (static_cast<i32>(Utils_Dist(target, this->mPos)) < 64)
				{
					pBlock = this->KillCommandBlock(pBlock);
					this->field_340 = 1;
				}
				else
				{
					CVector dir = (target - this->mPos) >> 12;
					VectorNormal(reinterpret_cast<VECTOR*>(&dir),
							reinterpret_cast<VECTOR*>(&this->mVel));
					this->mVel *= speed;
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				break;
			}
			case 6:
			{
				i32 time = pBlock[3] - this->field_80;
				i32 anim = pBlock[2];
				if (time < 0)
				{
					pBlock = this->KillCommandBlock(pBlock);
				}
				else
				{
					pBlock[3] = time;
					if (this->mAnimFinished || this->mAnim != anim)
						this->RunAnim(anim, 0, -1);
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				break;
			}
			case 8:
			{
				i32 time = pBlock[3] - this->field_80;
				if (time < 0)
				{
					pBlock = this->KillCommandBlock(pBlock);
					this->field_34C = 0;
				}
				else
				{
					this->mFlags |= 4;
					pBlock[3] = time;
					this->field_34C = pBlock[2];
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				break;
			}
			case 15:
				if (this->mInputFlags & 1)
				{
					this->mInputFlags &= 0xFFFE;
					pBlock = this->KillCommandBlock(pBlock);
					this->field_340 = 1;
				}
				else
				{
					if (this->mAnimFinished)
						this->RunAnim(this->mAnim, 0, -1);
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				break;
			default:
				print_if_false(0, "Bad command");
				break;
		}
	}

	if (!this->field_348 && !this->field_340)
		this->field_338 = 0;
}

// @NotOk
// 0x4CE180, behaviour follows the original, 120 mnemonic
// diffs left.
// Walks the links of the current chase node. Command points (type 1002) set
// speeds, fire pulses and blow things up, the first one with flag 1 or 2 is
// the next place to go.
// 120 mnemonic diffs left.
void CSuperDocOck::GetNextTargetNode(void)
{
	u16* pLinks = reinterpret_cast<u16*>(Trig_GetLinksPointer(this->field_368));
	print_if_false(pLinks[0] != 0, "Error");
	this->field_368 = -1;

	for (i32 i = 0; i < pLinks[0]; i++)
	{
		i32 node = pLinks[1 + i];
		i16* pNode = G_OFFSETLIST[node];
		print_if_false(pNode[0] == 1002, "Error");

		if (pNode[0] == 1002)
		{
			switch (pNode[1])
			{
				case 512:
				{
					CVector pos;
					this->field_37C = reinterpret_cast<u16*>(Trig_GetPosition(&pos, node))[3];
					this->field_218 |= 0x400;
					break;
				}
				case 256:
					this->field_358 = node;
					break;
				case 64:
					this->CreateExplosion(node, 0);
					break;
				case 4:
					Trig_SendPulse(reinterpret_cast<u16*>(Trig_GetLinksPointer(node)));
					break;
				case 8:
				{
					CVector pos;
					this->field_36C = reinterpret_cast<u16*>(Trig_GetPosition(&pos, node))[3];
					break;
				}
				case 16:
				{
					CVector pos;
					this->field_370 = reinterpret_cast<u16*>(Trig_GetPosition(&pos, node))[3] << 12;
					break;
				}
				case 32:
				{
					CVector pos;
					this->field_378 = reinterpret_cast<u16*>(Trig_GetPosition(&pos, node))[3];
					break;
				}
				default:
					if (this->field_368 < 0 && (pNode[1] & 3))
					{
						this->field_368 = node;
						Trig_GetPosition(&this->field_240, node);

						if (pNode[1] & 1)
						{
							this->field_355 = 0;
						}
						else
						{
							this->field_355 = 1;
							i32 height = Utils_GetGroundHeight(&this->field_240, 0, 4096, 0);
							print_if_false(height != -1, "No ground");
							if (height != -1)
								this->field_240.vy = height - (this->field_21E << 12);
						}
					}
					break;
			}
		}
	}
}

// @Bogus
// The player callbacks of the close attacks. They look for type 308, which
// is CDocOc, not this boss (309). The attack states are never entered in the
// original, so it never runs.
static CSuperDocOck* SuperDocOck_FindForGrab(void)
{
	CBaddy* pBaddy = G_BADDY_LIST;
	while (pBaddy && pBaddy->mType != 308)
		pBaddy = reinterpret_cast<CBaddy*>(pBaddy->mNextItem);

	print_if_false(pBaddy->mType == 308, "DocOck not found");
	return static_cast<CSuperDocOck*>(pBaddy);
}

// @Bogus
// Common tail of the two grab callbacks.
static void SuperDocOck_PlaceGrabbedPlayer(CPlayer* pPlayer)
{
	if (pPlayer->mFlags & 4)
		pPlayer->ApplyPose(G_UNK_POSE);
	else
		M3d_BuildTransform(pPlayer);

	i32 height = Utils_GetGroundHeight(&pPlayer->mPos, 0, 0x2000, 0);
	if (height == -1)
	{
		pPlayer->field_158 = 0;
	}
	else
	{
		pPlayer->field_158 = 1;
		pPlayer->mShadowPos.vz = pPlayer->mPos.vz;
		pPlayer->mShadowPos.vx = pPlayer->mPos.vx;
		pPlayer->mShadowPos.vy = height;
	}

	pPlayer->DoMGSShadow();
}

// @NotOk
// 0x4CE7D0, behaviour follows the original, 61 mnemonic
// diffs left.
// Holds the player between the tips of the third and fourth arm, every
// other call.
EXPORT void SpideyFourArmCloseAttackAI(CPlayer* pPlayer)
{
	CSuperDocOck* pOck = SuperDocOck_FindForGrab();

	pOck->field_3E4 ^= 1;
	if (pOck->field_3E4)
	{
		G_MECHLIST_PLAYER->mFlags &= ~0x800;

		CVector a = pOck->field_404[2]->field_44[18].mPos;
		CVector b = pOck->field_404[3]->field_44[18].mPos;
		G_MECHLIST_PLAYER->mPos = a + (b - a) / 2;

		SuperDocOck_PlaceGrabbedPlayer(pPlayer);
	}
}

// @NotOk
// 0x4CF270, behaviour follows the original, 32 mnemonic
// diffs left.
EXPORT void SpideyThreeArmCloseAttackAI(CPlayer* pPlayer)
{
	CSuperDocOck* pOck = SuperDocOck_FindForGrab();

	pOck->field_3E8 ^= 1;
	if (pOck->field_3E8)
	{
		G_MECHLIST_PLAYER->mFlags &= ~0x800;
		G_MECHLIST_PLAYER->mPos = pOck->field_404[3]->field_44[18].mPos;

		SuperDocOck_PlaceGrabbedPlayer(pPlayer);
	}
}

// @NotOk
// 0x4CE4C0, behaviour follows the original, 89 mnemonic
// diffs left.
// Grabs the player, lifts him with the arms and throws him. Never entered,
// see FourArmStandardAttack.
// 89 mnemonic diffs left.
void CSuperDocOck::FourArmCloseAttack(void)
{
	i32 range = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
	if (this->dumbAssPad < 2 && range < 1024)
		this->mAnimSpeed = (((1024 - range) << 16) >> 10) + 0x10000;
	else
		this->mAnimSpeed = 0x10000;

	switch (this->dumbAssPad)
	{
		case 0:
			this->PlaySingleAnim(2, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame >= 12)
			{
				this->field_218 &= ~1;

				CSVector aim;
				aim.vx = 0;
				aim.vy = 0;
				aim.vz = 0;
				Utils_CalcAim(&aim, &this->mPos, &G_MECHLIST_PLAYER->mPos);
				aim.vx = 0;

				CVector dir;
				dir.vx = 0;
				dir.vy = 0;
				dir.vz = 0;
				Utils_GetVecFromMagDir(&dir, 4096, &aim);
				dir >>= 12;

				G_MECHLIST_PLAYER->PriorToVenomDistanceAttack(dir);
				G_MECHLIST_PLAYER->PlaySingleAnim(183, 0, -1);
				this->field_3F0 = G_MECHLIST_PLAYER->field_554;
				G_MECHLIST_PLAYER->field_554 = SpideyFourArmCloseAttackAI;
				this->dumbAssPad++;
			}
			// fall through
		case 2:
			if (this->mAnimFinished)
			{
				this->PlaySingleAnim(3, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 3:
			if (this->mAnimFinished)
			{
				this->PlaySingleAnim(4, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 4:
			if (this->mFrame >= 12)
			{
				G_MECHLIST_PLAYER->field_554 = this->field_3F0;

				SHitInfo hit;
				hit.field_0 = 4;
				hit.field_8 = 20;
#ifdef SPIDEY_STANDALONE
				// the original leaves it as stack garbage
				hit.field_4 = 0;
#endif
				G_MECHLIST_PLAYER->Hit(&hit);

				G_MECHLIST_PLAYER->field_E1C = 0x800000;
				G_MECHLIST_PLAYER->PlaySingleAnim(176, 0, -1);
				Utils_GetVecFromMagDir(&G_MECHLIST_PLAYER->mVel, 256, &this->mAngles);
				this->dumbAssPad++;
			}
			break;
		case 5:
			if (this->mAnimFinished)
				this->PlayIdleOrGloatAnim();
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}

	if (G_MECHLIST_PLAYER->field_554 == SpideyFourArmCloseAttackAI)
		SpideyFourArmCloseAttackAI(G_MECHLIST_PLAYER);
}

// @NotOk
// 0x4CEFA0, behaviour follows the original, 89 mnemonic
// diffs left.
// Grabs the player, lifts him with the arms and throws him. Never entered,
// see FourArmStandardAttack.
// 89 mnemonic diffs left.
void CSuperDocOck::ThreeArmCloseAttack(void)
{
	i32 range = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
	if (this->dumbAssPad < 2 && range < 1024)
		this->mAnimSpeed = (((1024 - range) << 16) >> 10) + 0x10000;
	else
		this->mAnimSpeed = 0x10000;

	switch (this->dumbAssPad)
	{
		case 0:
			this->PlaySingleAnim(6, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame >= 9)
			{
				this->field_218 &= ~1;

				CSVector aim;
				aim.vx = 0;
				aim.vy = 0;
				aim.vz = 0;
				Utils_CalcAim(&aim, &this->mPos, &G_MECHLIST_PLAYER->mPos);
				aim.vx = 0;

				CVector dir;
				dir.vx = 0;
				dir.vy = 0;
				dir.vz = 0;
				Utils_GetVecFromMagDir(&dir, 4096, &aim);
				dir >>= 12;

				G_MECHLIST_PLAYER->PriorToVenomDistanceAttack(dir);
				G_MECHLIST_PLAYER->PlaySingleAnim(183, 0, -1);
				this->field_3F0 = G_MECHLIST_PLAYER->field_554;
				G_MECHLIST_PLAYER->field_554 = SpideyThreeArmCloseAttackAI;
				this->dumbAssPad++;
			}
			// fall through
		case 2:
			if (this->mAnimFinished)
			{
				this->PlaySingleAnim(7, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 3:
			if (this->mAnimFinished)
			{
				this->PlaySingleAnim(8, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 4:
			if (this->mFrame >= 12)
			{
				G_MECHLIST_PLAYER->field_554 = this->field_3F0;

				SHitInfo hit;
				hit.field_0 = 4;
				hit.field_8 = 20;
#ifdef SPIDEY_STANDALONE
				// the original leaves it as stack garbage
				hit.field_4 = 0;
#endif
				G_MECHLIST_PLAYER->Hit(&hit);

				G_MECHLIST_PLAYER->field_E1C = 0x800000;
				G_MECHLIST_PLAYER->PlaySingleAnim(176, 0, -1);
				Utils_GetVecFromMagDir(&G_MECHLIST_PLAYER->mVel, 256, &this->mAngles);
				this->dumbAssPad++;
			}
			break;
		case 5:
			if (this->mAnimFinished)
				this->PlayIdleOrGloatAnim();
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}

	if (G_MECHLIST_PLAYER->field_554 == SpideyThreeArmCloseAttackAI)
		SpideyThreeArmCloseAttackAI(G_MECHLIST_PLAYER);
}

// @NotOk
// Behaviour follows the original, it has no address of its own.
// Inline in AI. Keeps running on the same side, or switches between the
// wall and the ground animation.
INLINE void CSuperDocOck::SelectNextChaseAnim(void)
{
	if (this->field_354 == this->field_355)
	{
		this->PlaySingleAnim(this->field_354 ? 5 : 1, 0, -1);
	}
	else if (this->field_355)
	{
		this->PlaySingleAnim(4, 0, -1);
		this->field_354 = 1;
	}
	else
	{
		this->PlaySingleAnim(6, 0, -1);
		this->field_354 = 0;
	}
}

// @NotOk
// Behaviour follows the original, it has no address of its own.
// Inline in AI (state 2). Runs from node to node.
INLINE void CSuperDocOck::ChasePlayer(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->GetNextTargetNode();
			if (this->field_354 == this->field_355)
				this->dumbAssPad++;
			else if (this->field_31C.bothFlags != 2)
				this->field_218 |= 0x200;
			break;
		case 1:
			this->field_218 |= 0x100;
			if (this->mAnimFinished)
				this->SelectNextChaseAnim();
			if (Utils_Dist(this->mPos, this->field_240) < 0x80)
				this->GetNextTargetNode();
			break;
	}
}

// @NotOk
// Behaviour follows the original, it has no address of its own.
// Inline in AI (state 0x2000).
INLINE void CSuperDocOck::TakeHit(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->PlaySingleAnim(this->field_354 ? 16 : 17, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 1;
			}
			break;
	}
}

// @NotOk
// Behaviour follows the original, it has no address of its own.
// Inline in AI (state 0x4000).
INLINE void CSuperDocOck::DieDocOck(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_218 &= ~1;
			if (this->mAnimFinished)
			{
				this->realRegisterArr[0] = 120;
				this->dumbAssPad++;
			}
			break;
		case 1:
		{
			i32 left = this->realRegisterArr[0] - this->field_80;
			if (left >= 0)
				this->realRegisterArr[0] = left;
			else
				this->Die(0);
			break;
		}
	}
}

// @NotOk
// Behaviour follows the original, it has no address of its own.
// Inline in AI (state 0x10000), plays the intro script.
INLINE void CSuperDocOck::FollowDirections(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_338 = 1;
			this->field_340 = 1;
			this->dumbAssPad = 1;
			// fall through
		case 1:
			if (this->field_338)
			{
				this->SynthesizeAnalogueInput();
			}
			else
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}
}

// @NotOk
// 0x4CCF80, behaviour follows the original, 478 mnemonic
// diffs left.
// 478 mnemonic diffs left.
void CSuperDocOck::AI(void)
{
	if (this->pMessage)
		this->CleanUpMessages(1, 0);

	if (!this->field_360)
	{
		this->field_360 = new CShellSuperDocOckElectrified(this);
		this->field_360->mProtected = 1;
	}

	this->PlaySounds();

	this->mAngVel.vz = 0;
	this->mAngVel.vy = 0;
	this->mAngVel.vx = 0;
	this->mAngAcc.vz = 0;
	this->mAngAcc.vy = 0;
	this->mAngAcc.vx = 0;

	// run faster when the player falls behind, ease to the target speed
	if (Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos) > this->field_36C
			&& static_cast<i32>(this->field_374 & 0xFFFFF000) < 143360)
		this->field_374 += this->field_80 << 8;
	else if (this->field_374 > this->field_370)
		this->field_374 -= this->field_80 << 12;
	else if (this->field_374 < this->field_370)
		this->field_374 += this->field_80 << 12;

	this->DoPhysics();
	M3d_BuildTransform(this);

	// pulse a node when he has had the player behind him for too long
	if (this->field_31C.bothFlags == 2)
	{
		CVector forward;
		forward.vx = 0;
		forward.vy = 0;
		forward.vz = 0;
		Utils_GetVecFromMagDir(&forward, 4096, &this->mAngles);
		forward >>= 12;

		CVector dir = (G_MECHLIST_PLAYER->mPos - this->mPos) >> 12;
		VectorNormal(reinterpret_cast<VECTOR*>(&dir), reinterpret_cast<VECTOR*>(&dir));

		if (((forward.vx * dir.vx) >> 12) + ((forward.vy * dir.vy) >> 12)
				+ ((forward.vz * dir.vz) >> 12) < -2048)
		{
			this->field_35C += this->field_80;

			i32 limit;
			if (G_DIFFICULTY_LEVEL == 2)
				limit = 60;
			else if (!G_DIFFICULTY_LEVEL)
				limit = 180;
			else
				limit = G_DIFFICULTY_LEVEL == 1 ? 180 : 0;

			if (this->field_35C > limit && this->field_358 > 0)
				Trig_SendPulse(reinterpret_cast<u16*>(
						Trig_GetLinksPointer(this->field_358)));
		}
		else
		{
			this->field_35C = 0;
		}
	}

	this->BuildArms();
	this->mShadowPos.vy = Utils_GetGroundHeight(&this->mPos, 0, 2048, 0);
	this->DoMGSShadow();

	switch (this->field_31C.bothFlags)
	{
		case 1:
			this->Initialise();
			break;
		case 2:
			this->ChasePlayer();
			break;
		case 4:
			break;
		case 8:
			this->FourArmStandardAttack();
			break;
		case 0x10:
			this->ThreeArmCloseAttack();
			break;
		case 0x20:
			this->ThreeArmStandardAttack();
			break;
		case 0x40:
		case 0x100:
			this->FourArmCloseAttack();
			break;
		case 0x80:
			this->TwoArmStandardAttack();
			break;
		case 0x200:
			this->OneArmStandardAttack();
			break;
		case 0x400:
			this->HangAndGetBeaten();
			break;
		case 0x800:
			this->ZeroArmStandardAttack();
			break;
		case 0x1000:
			if (this->mAnimFinished)
				this->PlayIdleOrGloatAnim();
			break;
		case 0x2000:
			this->TakeHit();
			break;
		case 0x4000:
			this->DieDocOck();
			break;
		case 0x8000:
			if (this->mAnimFinished)
			{
				this->mAnimSpeed = 0x10000;
				this->PlayIdleOrGloatAnim();
			}
			break;
		case 0x10000:
			this->FollowDirections();
			break;
		default:
			print_if_false(0, "Unknown state");
			break;
	}
}

void validate_CSuperDocOck(void){
	VALIDATE_SIZE(CSuperDocOck, 0x414);

	VALIDATE(CSuperDocOck, field_32C, 0x32C);
	VALIDATE(CSuperDocOck, field_33C, 0x33C);
	VALIDATE(CSuperDocOck, field_340, 0x340);
	VALIDATE(CSuperDocOck, field_34C, 0x34C);
	VALIDATE(CSuperDocOck, field_350, 0x350);
	VALIDATE(CSuperDocOck, field_354, 0x354);
	VALIDATE(CSuperDocOck, field_355, 0x355);
	VALIDATE(CSuperDocOck, field_358, 0x358);
	VALIDATE(CSuperDocOck, field_35C, 0x35C);
	VALIDATE(CSuperDocOck, field_378, 0x378);
	VALIDATE(CSuperDocOck, field_37C, 0x37C);
	VALIDATE(CSuperDocOck, field_39C, 0x39C);
	VALIDATE(CSuperDocOck, field_3A0, 0x3A0);
	VALIDATE(CSuperDocOck, field_3A4, 0x3A4);
	VALIDATE(CSuperDocOck, field_3C4, 0x3C4);
	VALIDATE(CSuperDocOck, field_3E4, 0x3E4);
	VALIDATE(CSuperDocOck, field_3E8, 0x3E8);
	VALIDATE(CSuperDocOck, field_3EC, 0x3EC);
	VALIDATE(CSuperDocOck, field_3F0, 0x3F0);

	VALIDATE(CSuperDocOck, field_338, 0x338);

	VALIDATE(CSuperDocOck, field_344, 0x344);
	VALIDATE(CSuperDocOck, field_348, 0x348);

	VALIDATE(CSuperDocOck, field_360, 0x360);
	VALIDATE(CSuperDocOck, field_364, 0x364);
	VALIDATE(CSuperDocOck, field_368, 0x368);

	VALIDATE(CSuperDocOck, field_36C, 0x36C);
	VALIDATE(CSuperDocOck, field_370, 0x370);
	VALIDATE(CSuperDocOck, field_374, 0x374);

	VALIDATE(CSuperDocOck, field_3B4, 0x3B4);

	VALIDATE(CSuperDocOck, field_3D4, 0x3D4);
	VALIDATE(CSuperDocOck, field_3D8, 0x3D8);

	VALIDATE(CSuperDocOck, field_3E0, 0x3E0);

	VALIDATE(CSuperDocOck, field_3F4, 0x3F4);
	VALIDATE(CSuperDocOck, field_404, 0x404);
}

// @Bogus
// The constructor stays in the exe. AI exists now, but it has not been run
// inside the original game, so nothing switches the boss over to our vtable
// yet. SuperDocOck_CreateSuperDocOck and SuperDocOck_RelocatableModuleInit go
// with it, they build (or hand out the pointer that builds) that same object.
// Shouldnt_DoPhysics_Be_Virtual is skipped too: the exe has it as a 5 byte jmp
// thunk at 0x4CCDE0 and a hook needs 6.
void patch_superock(void)
{
	PATCH_PUSH_RET(0x004CBD90, SuperDocOck_RelocatableModuleClear);
	PATCH_PUSH_RET(0x004D0E70, SuperDocOck_DisplayProgressBars);

	PATCH_PUSH_RET_POLY(0x004CC080, CSuperDocOck::~CSuperDocOck, "??1CSuperDocOck@@UAE@XZ");
	PATCH_PUSH_RET_POLY(0x004CCC50, CSuperDocOck::PlaySounds, "?PlaySounds@CSuperDocOck@@QAEXXZ");
	PATCH_PUSH_RET_POLY(0x004CCD40, CSuperDocOck::RenderClaws, "?RenderClaws@CSuperDocOck@@QAEXXZ");
	PATCH_PUSH_RET_POLY(0x004CCDF0, CSuperDocOck::DoPhysics, "?DoPhysics@CSuperDocOck@@QAEXXZ");
	PATCH_PUSH_RET_POLY(0x004CE0D0, CSuperDocOck::PlayIdleOrGloatAnim, "?PlayIdleOrGloatAnim@CSuperDocOck@@QAEXXZ");
	PATCH_PUSH_RET_POLY(0x004CE3D0, CSuperDocOck::CreateExplosion, "?CreateExplosion@CSuperDocOck@@QAEXHH@Z");
	PATCH_PUSH_RET_POLY(0x004D03E0, CSuperDocOck::HangAndGetBeaten, "?HangAndGetBeaten@CSuperDocOck@@QAEXXZ");
	PATCH_PUSH_RET_POLY(0x004D0860, CSuperDocOck::Hit, "?Hit@CSuperDocOck@@UAEHPAUSHitInfo@@@Z");
}
