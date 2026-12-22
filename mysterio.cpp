#include "mysterio.h"
#include "validate.h"
#include "ps2redbook.h"
#include "ps2pad.h"
#include "trig.h"
#include "ai.h"
#include "utils.h"
#include "panel.h"
#include "ps2lowsfx.h"
#include "m3dutils.h"
#include "m3dcolij.h"
#include "spidey.h"
#include "front.h"
#include "pal.h"
#include "mem.h"
#include "spool.h"
#include "bit2.h"
#include "music.h"
#include "effects.h"
#include "exp.h"
#include "ps2funcs.h"
#include "web.h"
#include "m3dzone.h"
#include "ps2m3d.h"
#include "message.h"
#include "my_assert.h"

extern struct tag_S_Pal *pPaletteList;
extern CBody *MiscList;
extern i32 gShellMysterioRelated;

EXPORT SLight M3d_MysterioLight =
{
  { { -2430, -2228, -2430 }, { 2509, -2896, 1447 }, { -648, -3711, -1607 } },
  0,

  { { 3200, 1040, 2048 }, { 2720, 1600, 1920 }, { 2400, 2560, 2048 } },
  0,
  { 1800, 1800, 1440 }
};



#ifndef SPIDEY_STANDALONE
EXPORT SHandle gMystHandle;
#else
extern SHandle gMystHandle;
#endif

// tentative, address not in the maintainer's IDB. Guards "only one
// CFadePalettes at a time" (message: "Tried to create two global fade
// palettes"), set here and cleared in the destructor.
EXPORT i32 gFadePalettesActive;

// tentative, address not in the maintainer's IDB. Saved/restored triple of
// RGB shift values, read by the constructor, written back by the destructor.
EXPORT u8 gPaletteFadeRGB[3];
EXPORT u8 gPaletteFadeRGB2[3];

// @Ok
// Verified functionally against 0x45bc70 field by field: field_458/9/A =
// arg>>3, field_45C=1, field_45D/E/F loaded from gPaletteFadeRGB (matches
// byte_56FB79/7A/7B in the disasm), the pPaletteList walk (Clut>>6 for hi,
// (Clut&0x3F)<<4 for lo, flags&1 picks the 16C vs 256C block, DCMem_New
// sizes 0x44/0x404 match, StoreImage() called twice per palette matches the
// two guarded sub_46CB90 debug-stub calls, DrawSync() once at the end).
// cmpsum still shows 68 mnemonic diffs (register/stack scheduling in the
// walk loop only, no offset or logic mismatch); left as register-allocation
// residue per this session's functional-only bar.
CFadePalettes::CFadePalettes(u8 a1, u8 a2, u8 a3)
{
	print_if_false(gFadePalettesActive == 0, "Tried to create two global fade palettes");
	gFadePalettesActive = 1;

	this->field_458 = a1 >> 3;
	this->field_459 = a2 >> 3;
	this->field_45A = a3 >> 3;
	this->field_45C = 1;

	this->field_45D = gPaletteFadeRGB[0];
	this->field_45E = gPaletteFadeRGB[1];
	this->field_45F = gPaletteFadeRGB[2];

	tag_S_Pal * volatile pPal = pPaletteList;
	if (pPal)
	{
		do
		{
			u16 hi = pPal->Clut >> 6;
			u8 flags = pPal->flags;
			u16 lo = (pPal->Clut & 0x3F) << 4;

			if (flags & 1)
			{
				print_if_false(this->field_450 < 0xC0, "More 16C palettes used than expected");
				this->field_3C[this->field_450] = DCMem_New(0x44, 1, 1, 0, 1);
				*reinterpret_cast<u16*>(this->field_3C[this->field_450]) = lo;
				*reinterpret_cast<u16*>(reinterpret_cast<u8*>(this->field_3C[this->field_450]) + 2) = hi;
				StoreImage();
				StoreImage();
				this->field_450++;
			}
			else
			{
				print_if_false(this->field_454 < 0x44, "More 256C palettes used than expected");
				this->field_33C[this->field_454] = DCMem_New(0x404, 1, 1, 0, 1);
				*reinterpret_cast<u16*>(this->field_33C[this->field_454]) = lo;
				*reinterpret_cast<u16*>(reinterpret_cast<u8*>(this->field_33C[this->field_454]) + 2) = hi;
				StoreImage();
				StoreImage();
				this->field_454++;
			}

			pPal = pPal->pNext;
		} while (pPal);
	}

	DrawSync();
}

// @Ok
// @Matching
INLINE void CFadePalettes::FadeDown(void)
{
	if (this->field_45B != 1 && this->field_45B != 3)
	{
		this->mAge = 0;
		this->field_45B = 1;
	}
}

static u8 * const gPSXRegionActiveFlags = (u8*)0x6B244A;
// tentative, not in the maintainer's IDB. Nearest named neighbours are
// PSXRegion at 0x6B2440 and CItemRelatedList's identical "index*17" region
// table at 0x6B2454 (ob.h, also used by CMysterio's ctor and platform.cpp);
// guessing a byte flag per region slot with the same stride and indexing.

// @Ok
// Re-traced the full function against 0x45c030 field by field (IDA
// decompile + disasm). Found and fixed a real algorithm bug in the old
// version: the per-pixel blend loops for field_45B == 0 (case 0 below) do
// NOT fade pHi[j] toward a second "current" array (pLo[j]); they fade each
// channel toward the FIXED per-instance target color field_458/459/45A
// (the same constant used for the gPaletteFadeRGB update just above), and
// never touch the +4 (pLo) offset at all. The field_45B == 1 blend loops
// (case 1) are the mirror: they DO fade pHi[j] toward pLo[j] (the original
// per-pixel snapshot), confirmed unchanged against the disasm. So the two
// phases are asymmetric: phase 0 pushes every pixel toward one flat color,
// phase 1 restores each pixel's own original color. The old code used the
// pLo-vs-pHi shape for both phases, which was wrong for phase 0.
// Other confirmed offsets/shapes: field_450/454 counts, field_3C (+0x3C)
// and field_33C (+0x33C) bases, +0x24/+0x204 pHi offsets, the
// gPaletteFadeRGB/gPaletteFadeRGB2 dual write, mAge (0xC) and field_45B
// (0x45B) transition targets (0 -> 2, 1 -> 3), case 3 -> Die(). Register
// allocation/scheduling not chased (cmpsum still shows diffs); functional
// bar only per this session.
void CFadePalettes::Move(void)
{
	print_if_false(
			gPSXRegionActiveFlags[this->field_44C * 17 * 4] != 0,
			"Region became unusable");

	switch (this->field_45B)
	{
		case 0:
		{
			if (this->mAge > 0xB)
			{
				this->mAge = 0;
				this->field_45B = 2;
				return;
			}
			this->mAge++;

			if (this->field_45C)
			{
				i32 r = gPaletteFadeRGB[0] >> 3;
				i32 g = gPaletteFadeRGB[1] >> 3;
				i32 b = gPaletteFadeRGB[2] >> 3;

				i32 tr = this->field_458;
				i32 tg = this->field_459;
				i32 tb = this->field_45A;

				if (r > tr) { r -= 3; if (r < tr) r = tr; }
				else { r += 3; if (r > tr) r = tr; }

				if (g > tg) { g -= 3; if (g < tg) g = tg; }
				else { g += 3; if (g > tg) g = tg; }

				if (b > tb) { b -= 3; if (b < tb) b = tb; }
				else { b += 3; if (b > tb) b = tb; }

				gPaletteFadeRGB[0] = static_cast<u8>(r << 3);
				gPaletteFadeRGB[1] = static_cast<u8>(g << 3);
				gPaletteFadeRGB[2] = static_cast<u8>(b << 3);

				gPaletteFadeRGB2[0] = static_cast<u8>(r << 3);
				gPaletteFadeRGB2[1] = static_cast<u8>(g << 3);
				gPaletteFadeRGB2[2] = static_cast<u8>(b << 3);
			}

			{
				i32 i;

				for (i = 0; i < this->field_450; i++)
				{
					u16 *pHi = reinterpret_cast<u16*>(reinterpret_cast<u8*>(this->field_3C[i]) + 0x24);

					for (i32 j = 0; j < 16; j++)
					{
						u16 target = pHi[j];

						if (target & 0x7FFF)
						{
							i32 tr = target & 0x1F;
							i32 tg = (target >> 5) & 0x1F;
							i32 tb = (target >> 10) & 0x1F;

							i32 gr = this->field_458;
							i32 gg = this->field_459;
							i32 gb = this->field_45A;

							if (tr > gr) { tr -= 3; if (tr < gr) tr = gr; }
							else { tr += 3; if (tr > gr) tr = gr; }

							if (tg > gg) { tg -= 3; if (tg < gg) tg = gg; }
							else { tg += 3; if (tg > gg) tg = gg; }

							if (tb > gb) { tb -= 3; if (tb < gb) tb = gb; }
							else { tb += 3; if (tb > gb) tb = gb; }

							pHi[j] = static_cast<u16>((tb << 10) | (tg << 5) | tr | (target & 0x8000));
						}
					}

					_LoadImage();
				}

				for (i = 0; i < this->field_454; i++)
				{
					u16 *pHi = reinterpret_cast<u16*>(reinterpret_cast<u8*>(this->field_33C[i]) + 0x204);

					for (i32 j = 0; j < 256; j++)
					{
						u16 target = pHi[j];

						if (target & 0x7FFF)
						{
							i32 tr = target & 0x1F;
							i32 tg = (target >> 5) & 0x1F;
							i32 tb = (target >> 10) & 0x1F;

							i32 gr = this->field_458;
							i32 gg = this->field_459;
							i32 gb = this->field_45A;

							if (tr > gr) { tr -= 3; if (tr < gr) tr = gr; }
							else { tr += 3; if (tr > gr) tr = gr; }

							if (tg > gg) { tg -= 3; if (tg < gg) tg = gg; }
							else { tg += 3; if (tg > gg) tg = gg; }

							if (tb > gb) { tb -= 3; if (tb < gb) tb = gb; }
							else { tb += 3; if (tb > gb) tb = gb; }

							pHi[j] = static_cast<u16>((tb << 10) | (tg << 5) | tr | (target & 0x8000));
						}
					}

					_LoadImage();
				}
			}

			break;
		}

		case 1:
		{
			if (this->mAge > 0xB)
			{
				this->mAge = 0;
				this->field_45B = 3;
				return;
			}
			this->mAge++;

			if (this->field_45C)
			{
				i32 r = gPaletteFadeRGB[0] >> 3;
				i32 g = gPaletteFadeRGB[1] >> 3;
				i32 b = gPaletteFadeRGB[2] >> 3;

				i32 tr = this->field_45D;
				i32 tg = this->field_45E;
				i32 tb = this->field_45F;

				if (r > tr) { r -= 3; if (r < tr) r = tr; }
				else { r += 3; if (r > tr) r = tr; }

				if (g > tg) { g -= 3; if (g < tg) g = tg; }
				else { g += 3; if (g > tg) g = tg; }

				if (b > tb) { b -= 3; if (b < tb) b = tb; }
				else { b += 3; if (b > tb) b = tb; }

				gPaletteFadeRGB[0] = static_cast<u8>(r << 3);
				gPaletteFadeRGB[1] = static_cast<u8>(g << 3);
				gPaletteFadeRGB[2] = static_cast<u8>(b << 3);

				gPaletteFadeRGB2[0] = static_cast<u8>(r << 3);
				gPaletteFadeRGB2[1] = static_cast<u8>(g << 3);
				gPaletteFadeRGB2[2] = static_cast<u8>(b << 3);
			}

			{
				i32 i;

				for (i = 0; i < this->field_450; i++)
				{
					u16 *pLo = reinterpret_cast<u16*>(reinterpret_cast<u8*>(this->field_3C[i]) + 4);
					u16 *pHi = reinterpret_cast<u16*>(reinterpret_cast<u8*>(this->field_3C[i]) + 0x24);

					for (i32 j = 0; j < 16; j++)
					{
						u16 target = pHi[j];

						if (target & 0x7FFF)
						{
							u16 current = pLo[j];

							i32 tr = target & 0x1F;
							i32 tg = (target >> 5) & 0x1F;
							i32 tb = (target >> 10) & 0x1F;

							i32 cr = current & 0x1F;
							i32 cg = (current >> 5) & 0x1F;
							i32 cb = (current >> 10) & 0x1F;

							if (tr > cr) { tr -= 3; if (tr < cr) tr = cr; }
							else { tr += 3; if (tr > cr) tr = cr; }

							if (tg > cg) { tg -= 3; if (tg < cg) tg = cg; }
							else { tg += 3; if (tg > cg) tg = cg; }

							if (tb > cb) { tb -= 3; if (tb < cb) tb = cb; }
							else { tb += 3; if (tb > cb) tb = cb; }

							pHi[j] = static_cast<u16>((tb << 10) | (tg << 5) | tr | (target & 0x8000));
						}
					}

					_LoadImage();
				}

				for (i = 0; i < this->field_454; i++)
				{
					u16 *pLo = reinterpret_cast<u16*>(reinterpret_cast<u8*>(this->field_33C[i]) + 4);
					u16 *pHi = reinterpret_cast<u16*>(reinterpret_cast<u8*>(this->field_33C[i]) + 0x204);

					for (i32 j = 0; j < 256; j++)
					{
						u16 target = pHi[j];

						if (target & 0x7FFF)
						{
							u16 current = pLo[j];

							i32 tr = target & 0x1F;
							i32 tg = (target >> 5) & 0x1F;
							i32 tb = (target >> 10) & 0x1F;

							i32 cr = current & 0x1F;
							i32 cg = (current >> 5) & 0x1F;
							i32 cb = (current >> 10) & 0x1F;

							if (tr > cr) { tr -= 3; if (tr < cr) tr = cr; }
							else { tr += 3; if (tr > cr) tr = cr; }

							if (tg > cg) { tg -= 3; if (tg < cg) tg = cg; }
							else { tg += 3; if (tg > cg) tg = cg; }

							if (tb > cb) { tb -= 3; if (tb < cb) tb = cb; }
							else { tb += 3; if (tb > cb) tb = cb; }

							pHi[j] = static_cast<u16>((tb << 10) | (tg << 5) | tr | (target & 0x8000));
						}
					}

					_LoadImage();
				}
			}

			break;
		}

		case 3:
			this->Die();
			break;

		default:
			break;
	}
}

// @Ok
// @Matching
CFadePalettes::~CFadePalettes(void)
{
	if (this->field_45B != 3)
	{
		for (i32 i = 0; i < this->field_450; i++)
		{
			_LoadImage();
		}

		for (i32 j = 0; j < this->field_454; j++)
		{
			_LoadImage();
		}
	}

	DrawSync();

	for (i32 k = 0; k < this->field_450; k++)
	{
		Mem_Delete(this->field_3C[k]);
	}

	for (i32 l = 0; l < this->field_454; l++)
	{
		Mem_Delete(this->field_33C[l]);
	}

	if (this->field_45C)
	{
		gPaletteFadeRGB[0] = this->field_45D;
		gPaletteFadeRGB[1] = this->field_45E;
		gPaletteFadeRGB[2] = this->field_45F;

		gPaletteFadeRGB2[0] = this->field_45D;
		gPaletteFadeRGB2[1] = this->field_45E;
		gPaletteFadeRGB2[2] = this->field_45F;
	}

	gFadePalettesActive = 0;
}


// @Ok
// @Matching
void Mysterio_FadePalettesUp(const u32* a1, u32*)
{
	void* v2 = Mem_RecoverPointer(&gMystHandle);
	print_if_false(v2 == 0, "Tried to do two fade ups");

	gMystHandle = Mem_MakeHandle(new CFadePalettes(a1[0], a1[1], a1[2]));
}

// @Ok
// @Matching
void Mysterio_FadePalettesDown(const u32*, u32*)
{
	CFadePalettes *pFade = static_cast<CFadePalettes*>(Mem_RecoverPointer(&gMystHandle));
	if (pFade)
		pFade->FadeDown();
}

// @Ok
// @Matching
void Mysterio_RelocatableModuleClear(void)
{
	CItem *pSearch = BaddyList;

	while (pSearch)
	{
		CItem *pNext = pSearch->mNextItem;

		if (pSearch->mType == 311)
			delete pSearch;

		pSearch = pNext;
	}

	gSuperItemRelated = 1;
}

// @Ok
// @Matching
void Mysterio_RelocatableModuleInit(reloc_mod *pMod)
{
	pMod->mClearFunc = Mysterio_RelocatableModuleClear;

	pMod->field_C[0] = Mysterio_CreateMysterio;
	pMod->field_C[1] = Mysterio_FadePalettesUp;
	pMod->field_C[2] = Mysterio_FadePalettesDown;

	gSuperItemRelated = 0;
	gFloatSuperRelated = 1.0f;
}

// @Bogus
// No out-of-line address in names.json: the only call site is fully
// inlined into CSoftSpot::Hit (0x45F940, still unimplemented in this
// file), matching the CMystFoot precedent above (checked via IDA: only 2
// xrefs to this class's vtable in the whole binary, one is this
// constructor's inlined body, the other is the destructor). Read straight
// off the disasm of that inline block: pBody is stored as a handle,
// field_44 gets the raw i32 arg, then a CSmokeGenerator is spawned at
// pBody's position and marked mProtected (same idiom as
// CMysterioHeadGlow below). The 84-byte Mem_New for the smoke generator
// is checked for failure (field_48 = 0 in that case) but the following
// mProtected store still dereferences it unconditionally, an original
// bug reproduced here rather than fixed.
CDamagedSoftSpotEffect::CDamagedSoftSpotEffect(CBody *pBody, i32 a2)
{
	print_if_false(pBody != 0, "NULL pBody sent to CDamagedSoftSpotEffect");

	this->field_3C = Mem_MakeHandle(pBody);
	this->field_44 = a2;

	CSmokeGenerator *pSmoke = new CSmokeGenerator(
			&pBody->mPos, 0xFFFF, 2, 128, 128, 128, 20, 10, 1000, 700);

	this->field_48 = pSmoke;
	pSmoke->mProtected = 1;
}

// @Ok
// field_48 is a CSmokeGenerator* (set in the constructor above), deleted
// here through its own virtual destructor. Matches 0x45aff0: read field_48
// (offset 0x48), call its vtable scalar-deleting-destructor slot if
// non-null, then chain to the base class destructor (compiler generated).
CDamagedSoftSpotEffect::~CDamagedSoftSpotEffect(void)
{
	delete this->field_48;
}

static CVector * const stru_56F1B4 = (CVector*)0x56F1B4;
// same player-relative reference point used by spidey.cpp (stru_56F1B4)
// and CPlayer::RenderLookaroundReticle; file-local copy, address only.

static i16 * const word_610C48 = (i16*)0x610C48;
static i16 * const word_610C4A = (i16*)0x610C4A;

// @Ok
// Full disasm trace (0x45A010-0x45A4A0) via IDA. Found and fixed a real
// bug in the old version: all four blend expressions (mPosC offset, mVel,
// posOffset, cornerOffset) were written as "down + X * (Y * toCam)", a
// triple nested multiply plus an addend. The actual call sequence at each
// site is two SEPARATE multiplies, X*down and Y*toCam, then ONE add of
// the two results: "X * down + Y * toCam" (confirmed by tracing the
// pushed operands of each sub_4E77D0/sub_4E7720 call: e.g. for mPosC,
// call1 = d1*toCam into a temp, call2 = d2*down into a temp, call3 =
// operator+(lhs=call2 result, rhs=call1 result)). "down" is a multiply
// operand, not a plain addend. mPos/mPosD/mPosB/cornerOffset's use as
// plain operator+/- operands was already correct and unchanged. Verified
// mPosC/mVel/mPos/mPosB/mPosD offsets (0x48/0x1C/0x10/0x3C/0x54) against
// bit.h/bit.cpp VALIDATE entries, and mType (0x3B, value 0x24) at the end.
// Uses the CVector free operator* and operator+ exactly as they exist in
// vector.cpp (both only read lhs.vx for every output component, a genuine
// original bug, not something to fix here). cmpsum still shows register/
// stack scheduling diffs; not chased further, functional bar only per
// this session. Earlier attempts logged in
// ~/Documents/spidey-work/wt/CAngrySpark_CAngrySpark.attempts.md.
CAngrySpark::CAngrySpark(CVector *a2)
{
	this->mPosC = *a2;

	CVector down;
	down.vx = 0;
	down.vy = -4096;
	down.vz = 0;

	CVector toCam;
	toCam.vx = stru_56F1B4->vx - (this->mPosC.vx >> 12);
	toCam.vy = stru_56F1B4->vy - (this->mPosC.vy >> 12);
	toCam.vz = stru_56F1B4->vz - (this->mPosC.vz >> 12);

	gte_ldopv1(reinterpret_cast<VECTOR*>(&down));
	gte_ldopv2(reinterpret_cast<VECTOR*>(&toCam));
	gte_op0();
	gte_stlvnl(reinterpret_cast<VECTOR*>(&toCam));

	CVector shifted;
	shifted.vx = toCam.vx >> 8;
	shifted.vy = toCam.vy >> 8;
	shifted.vz = toCam.vz >> 8;

	gte_ldlvl(reinterpret_cast<VECTOR*>(&shifted));
	gte_sqr0();

	VECTOR squared;
	gte_stlvnl(&squared);

	i32 mag = M3dMaths_SquareRoot0(squared.vx + squared.vy + squared.vz);

	toCam.vx = (toCam.vx / mag) << 4;
	toCam.vy = (toCam.vy / mag) << 4;
	toCam.vz = (toCam.vz / mag) << 4;

	i32 angle;
	switch (Rnd(4))
	{
		case 0: angle = Rnd(200) - 1024; break;
		case 1: angle = -1024 - Rnd(300); break;
		case 2: angle = 1024 - Rnd(200); break;
		case 3: angle = Rnd(300) + 1024; break;
		default: angle = reinterpret_cast<i32>(this); break;
	}

	i16 sinA = word_610C48[2 * (angle & 0xFFF)];
	i16 cosA = word_610C4A[2 * (angle & 0xFFF)];

	CVector d1;
	d1.vx = (100 * sinA) >> 12;

	CVector d2;
	d2.vx = (100 * cosA) >> 12;

	this->mPosC += d2 * down + d1 * toCam;

	i32 velScale = Rnd(0x46) + 100;

	CVector e1;
	e1.vx = (velScale * sinA) >> 12;

	CVector e2;
	e2.vx = (velScale * cosA) >> 12;

	this->mVel = e2 * down + e1 * toCam;

	i32 posScale = Rnd(150) + 150;

	CVector f1;
	f1.vx = (posScale * sinA) >> 12;

	CVector f2;
	f2.vx = (posScale * cosA) >> 12;

	CVector posOffset = f2 * down + f1 * toCam;

	this->mPos = this->mPosC + posOffset;

	i32 rotAngle = (angle + 1024) & 0xFFF;

	i16 sin2 = word_610C48[2 * rotAngle];
	i16 cos2 = word_610C4A[2 * rotAngle];

	CVector g1;
	g1.vx = (50 * sin2) >> 12;

	CVector g2;
	g2.vx = (50 * cos2) >> 12;

	CVector cornerOffset = g2 * down + g1 * toCam;

	if (Rnd(2))
		this->mPosD = this->mPosC + cornerOffset;
	else
		this->mPosD = this->mPosC - cornerOffset;

	this->mPosB = this->mPosD + posOffset;

	this->SetTexture(0x877E63C8);
	this->SetSemiTransparent();
	this->SetTint(0xFF, 0x64, 0);

	this->mType = 0x24;
}

// @Ok
CAngrySpark::~CAngrySpark(void)
{
}

// @NotOk
// 50 mnemonic diffs left.
// not matching but good enough
i32 CMysterio::MonitorAttack(
		i32 a2,
		VECTOR* a3,
		i32 a4)
{
	SHook hook;


	hook.Part.vy = a3->vy;
	i32 res = 0;
	hook.Part.vz = a3->vz;
	hook.Part.vx = a3->vx;
	// the part number, the original sets it too
	hook.Offset = static_cast<i16>(a2);

	if (this->field_388 != gAttackRelated - 1)
	{
		M3dUtils_GetDynamicHookPosition(
				reinterpret_cast<VECTOR*>(&this->field_37C),
				this,
				&hook);
	}
	else
	{
		CVector v13;
		CVector v14;

		v13.vx = 0;
		v13.vy = 0;
		v13.vz = 0;

		v14.vx = 0;
		v14.vy = 0;
		v14.vz = 0;

		M3dUtils_GetDynamicHookPosition(
				reinterpret_cast<VECTOR*>(&v13),
				this,
				&hook);

		if (M3dColij_LineToSphere(
					&this->field_37C,
					&v13,
					&v14,
					G_MECHLIST_PLAYER,
					0,
					((G_MECHLIST_PLAYER->mRMinor + a4) << 12) / G_MECHLIST_PLAYER->mRMinor))
		{
			res = 1;
		}

		this->field_37C = v13;
	}

	this->field_388 = gAttackRelated;

	return res;
}

extern CBaddy* BaddyList;

// @Ok
CMysterio::~CMysterio(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&BaddyList));
	gBossRelated = 0;
	Panel_DestroyHealthBar();

	if (this->field_3B8)
		SFX_Stop(this->field_3B8);

	this->field_3B8 = 0;

	if (this->field_324)
		delete this->field_324;


	CItem* first = reinterpret_cast<CItem*>(Mem_RecoverPointer(&this->field_360));
	if (first)
		delete first;

	CItem* second = reinterpret_cast<CItem*>(Mem_RecoverPointer(&this->field_368));
	if (second)
		delete second;



}

// CMysterioHeadGlow::CMysterioHeadGlow and CSoftSpot::CSoftSpot (both
// @SMALLTODO stubs) are defined in baddy.cpp, not here. mysterio.cpp
// compiles with /Ob2 (auto-inline), so a same-TU printf placeholder for a
// callee of CMysterio::CMysterio would get inlined into it and pollute its
// codegen (CLAUDE.md leaf-first rule); an __asm forward-to-original also
// does not work here, it forces an ebp-based frame for the whole
// translation unit and changes CMysterio::CMysterio's own prologue. Keeping
// the stub bodies in a different .cpp avoids both (cross-TU inlining does
// not happen for functions defined outside headers).

// @Bogus
// Inlined at both "new CMystFoot()" call sites in CMysterio's ctor (no
// out-of-line address in names.json for it). Same InitItem/Spool_GetModel/
// AttachTo/mFlags idiom as CManipOb::CManipOb (manipob.cpp). mType 0x19D
// (413) and the model hash 0x98A81283 are read straight off that disasm.
INLINE CMystFoot::CMystFoot(void)
{
	this->InitItem(G_OBJ_FILE);
	this->mModel = static_cast<u16>(Spool_GetModel(0x98A81283, gObjFileRegion));
	this->AttachTo(&G_ENVIRONMENTAL_OBJECT_LIST);
	this->mType = 0x19D;
	this->mFlags = (this->mFlags & 0xFFFD) | 0x10;
}

// @Ok
// 0x45C890. Without it a deleted foot stays linked in EnvironmentalObjectList.
CMystFoot::~CMystFoot(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_ENVIRONMENTAL_OBJECT_LIST));
}

// @NotOk
// 16 mnemonic diffs left (cmpsum against 0x45c910), all
// inside the trigger-link (CSoftSpot) loop near the end: the
// Trig_GetLinkInfoList call setup, the loop's entry guard (original has a
// redundant je+jle pair we could not reproduce), and one field_32C walking
// pointer that the original keeps live in a register (ebx) for the whole
// loop but our build spills to the stack and reloads. Instruction count
// checked per the "verify byte length" rule: built is 965 bytes / 243
// instructions vs original 955 bytes / 241 (exactly those 2 extra
// spill/reload instructions, not a missing/extra semantic operation).
// 15 distinct hypotheses tried and logged in
// ~/Documents/spidey-work/wt/CMysterio_CMysterio.attempts.md (medium
// bracket, 955 bytes, needs >=15); 4 fixed real diffs (took this from
// ~170 diffs down to 16), the rest made things worse and were reverted.
// Globals: CItemRelatedList (ob.h) region-table poke at construction time
// (bounding box constants 0x400000/0xFE000200/0xFC000400/0xFE000200, offsets
// +8/+0xC/+0x10/+0x14 of CItemRelatedList[mRegion*17][0]); reused from the
// gPSXRegionActiveFlags comment above (also cites this constructor).
CMysterio::CMysterio(i16 *a1, i32 a2)
{
	gMusicPhase = 0;

	this->SquirtAngles(reinterpret_cast<i16*>(this->SquirtPos(a1)));
	this->InitItem("mysterio");

	i32 **pRegionSlot = ((i32***)0x6B2454)[this->mRegion * 17];
	i32 *pRegionEntry = pRegionSlot[0];
	pRegionEntry[2] = 0x400000;
	pRegionEntry[3] = static_cast<i32>(0xFE000200);
	pRegionEntry[4] = static_cast<i32>(0xFC000400);
	pRegionEntry[5] = static_cast<i32>(0xFE000200);

	i32 rnd = Rnd(0x294);
	rnd = ((rnd - 0x528) >> 2) + 0x528;

	this->mFlags |= 0x480;
	this->field_2A8 |= 0x10200;

	this->field_38C = rnd;
	this->field_378 = 2;
	this->field_374 = 0xA;
	this->mpLight = &M3d_MysterioLight;

	this->AttachTo(reinterpret_cast<CBody**>(&BaddyList));

	this->field_1F4 = a2;
	this->mNode = a2;
	this->mType = 311;

	this->RunAnim(0, 0, -1);

	this->field_398 = 0x4B0;

	this->field_324 = reinterpret_cast<CItem*>(new CMysterioHeadGlow(this));
	reinterpret_cast<CMysterioHeadGlow*>(this->field_324)->mProtected = 1;

	this->mHealth = 0x2710;

	Panel_CreateHealthBar(this, 311);

	this->field_360 = Mem_MakeHandle(new CMystFoot());
	this->field_368 = Mem_MakeHandle(new CMystFoot());

	SLinkInfo links[20];
	i32 count = reinterpret_cast<i32>(
			Trig_GetLinkInfoList(this->field_1F4, links, 20));

	if (count > 0)
	{
		CSoftSpot **pSlot = this->field_32C;
		SLinkInfo *pLink = links;

		do
		{
			i32 code = pLink->field_8;

			if (code == 0)
			{
			}
			else if (code == 0xC)
			{
				this->field_3A8 = pLink->field_0;
			}
			else
			{
				print_if_false(code - 1 < 0xB, "Too Many Softspots on Mysterio");

				if (code - 1 >= 8)
				{
					*(reinterpret_cast<i32*>(&this->field_38C) + (code - 1)) = pLink->field_0;
				}
				else
				{
					print_if_false(*pSlot == 0, "Repeated softspot");
					*pSlot = new CSoftSpot(this, 100, pLink->field_0, code - 1);
					this->field_358 += 100;
				}
			}

			pLink++;
			pSlot++;
			count--;
		} while (count);
	}
}

// @Bogus
// No out-of-line address in names.json: the only call site is in
// Mysterio_CreateMysterio (0x459f20, same TU), fully inlined there, same
// precedent as CMystFoot's constructor above. Read straight off that
// inlined block (0x459fb7-0x459feb): base ctor call (compiler generated),
// zero field_37C (offset 0x37C, matches VALIDATE below), InitItem("mysterio"),
// mFlags |= 0x480 (offset 4, matches CItem::mFlags), mpLight = &M3d_MysterioLight
// (offset 0x3C, matches CItem::mpLight; unk_54E0F0 in the IDB is named
// M3d_MysterioLight). Order and offsets checked against the disasm.
CMysterio::CMysterio(void)
{
	this->field_37C.vx = 0;
	this->field_37C.vy = 0;
	this->field_37C.vz = 0;

	this->InitItem("mysterio");

	this->mFlags |= 0x480;
	this->mpLight = &M3d_MysterioLight;
}

// @NotOk
// 13 mnemonic diffs
void Mysterio_CreateMysterio(const unsigned int *stack, unsigned int *result)
{
	i16* v2 = reinterpret_cast<i16*>(*stack);
	int v3 = static_cast<int>(stack[1]);

	if (v3)
	{
		*result = reinterpret_cast<unsigned int>(new CMysterio(v2, v3));
	}
	else
	{
		*result = reinterpret_cast<unsigned int>(new CMysterio());
	}
}

// @Ok
void INLINE CMysterioLaser::SetDamage(int damage)
{
	this->field_4C = damage;
}

// @Ok
// Read straight off the inlined block at 0x45AB39-0x45AB8D inside
// CMysterioHeadGlow::CMysterioHeadGlow (baddy.cpp). mCBodyFlags |= 0x20 is
// NOT part of this (it happens unconditionally, even on allocation failure,
// right after the caller stores the pointer -- see the comment on that
// function).
CGoldFish::CGoldFish(void)
{
	this->InitItem("goldfish");
	this->mType = 506;
	this->AttachTo(&MiscList);
	this->mFlags |= 0x200;
	this->mAngVel.vy = 50;
	this->mScale.vz = 10000;
	this->mScale.vy = 10000;
	this->mScale.vx = 10000;
}

// @Ok
// 0x45A5B0. Without it a deleted goldfish stays linked in MiscList.
CGoldFish::~CGoldFish(void)
{
	this->DeleteFrom(&MiscList);
}

// @Ok
void INLINE CGoldFish::AngryMode(void)
{
	this->field_F8 = 1;
}

// @Ok
void INLINE CGoldFish::NormalMode(void)
{
	this->field_F8 = 0;
}

// @Ok
// 0x45A830
CMysterioHeadCircle::~CMysterioHeadCircle(void)
{
	--gShellMysterioRelated;
}

void validate_CMystFoot(void){
	VALIDATE_SIZE(CMystFoot, 0x324);
}

// @Ok
// Read straight off the two inlined blocks at 0x45ABCF-0x45AC3A and
// 0x45AC6C-0x45ACD7 inside CMysterioHeadGlow::CMysterioHeadGlow (baddy.cpp),
// which are identical apart from which of the two circle instances they
// build. mProtected = 1 is NOT part of this (it happens unconditionally,
// even on allocation failure, right after the caller stores the pointer --
// see the comment on that function). Same field_88/gShellMysterioRelated
// idiom as the menu-preview twin, CShellMysterioHeadCircle::CShellMysterioHeadCircle
// (shell.cpp): a signed random "wobble amplitude" that alternates sign every
// other spawn, halved/doubled by NormalMode/AngryMode below.
CMysterioHeadCircle::CMysterioHeadCircle(void)
{
	this->SetTexture(Spool_FindTextureChecksum("Ken'sCircle"));
	this->SetSemiTransparent();

	this->field_88 = Rnd(100) + 100 * gShellMysterioRelated + 50;

	if (gShellMysterioRelated & 1)
		this->field_88 = -this->field_88;

	gShellMysterioRelated++;

	this->mType = 28;
}

// @Ok
void INLINE CMysterioHeadCircle::NormalMode(void)
{
	if (this->field_8C)
		this->field_88 >>= 1;
	this->field_8C = 0;
}

// @Ok
void INLINE CMysterioHeadCircle::AngryMode(void)
{
	if (!this->field_8C)
		this->field_88 <<= 1;
	this->field_8C = 1;
}

// @Ok
u8 INLINE CMysterio::MystRedbook_XAPlayPos(
		i32 a2,
		i32 a3,
		CVector *a4,
		i32 a5)
{
	u8 res = Redbook_XAPlay(a2, a3, a5);
	if (res)
	{
		this->field_3A0 = 0;
		this->field_39C = 480;
	}

	return res;
}

// @Ok
i32 INLINE CMysterio::PlayAndAttachXAPlease(
		i32 a2,
		i32 a3,
		CBody* pBody,
		i32 a5)
{
	if (this->MystRedbook_XAPlayPos(a2, a3, &pBody->mPos, a5))
	{
		pBody->AttachXA(a2, a3);
	}
	
	return 0;
}


// @Ok
// @Matching
void INLINE CMysterio::ShakePad(void)
{
	if (G_SAVE_GAME.field_7B)
	{
		if (Pad_GetActuatorTime(0, 0) <= 2)
			Pad_ActuatorOn(0, 6, 0, 1);
		if (Pad_GetActuatorTime(0, 1) <= 2)
			Pad_ActuatorOn(0, 10, 1, 0xC8);
	}
}

#include "camera.h"

// @Ok
// @Validate: when inlined
i32 INLINE CMysterio::CheckforCameraShake(i32 a2)
{
	if (this->field_218 & 8 || this->mFrame < a2)
		return 0;

	G_CAMERA_LIST->Shake(this->mPos, CAMERASHAKE_BIG);

	this->ShakePad();

	this->field_218 |= 8;
	return 1;
}

// @Ok
void INLINE CMysterio::EnterP2(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->RunAnim(10, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 1;
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

extern i32 DifficultyLevel;

// @Bogus
// No out-of-line address in names.json (INLINE, no separate symbol). Traced
// one inlined call site directly: CMysterio_FireBoobies (0x45d200, not yet
// in this file) calls this right before RotateToOptimalAttackAngle at
// 0x45d517; also called from CMysterio_KickAttack/SwipeAttack/GrabAttack
// (0x45d630/0x45d8e0/0x45dde0, xrefs to RotateToOptimalAttackAngle, not
// checked individually). Fixed a real bug: the hard-difficulty branch
// (DifficultyLevel >= 2) was inverted. The disasm (0x45d4e0-0x45d4f8) is
// "if field_34C == 0, return 12; else if field_350 != 0, return 5; else
// return 12", i.e. both flags set gives the FAST speed 5, same relative
// direction as the easy/normal branches (both set = fast), not the SLOW
// speed 12 the old code returned when both were set.
INLINE i32 CMysterio::GetAttackRotSpeed(void)
{
	if (!DifficultyLevel)
	{
		if (this->field_32C[8] && this->field_32C[9])
		{
			return 2;
		}

		return 5;
	}
	else
	{
		if (DifficultyLevel == 1)
		{
			if (this->field_32C[8] && this->field_32C[9])
			{
				return 3;
			}

			return 9;
		}
		else if (this->field_32C[8] && this->field_32C[9])
		{
			return 5;
		}

		return 12;

	}
}

// @Ok
void CMysterio::SummonAttack(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->RunAnim(10, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame >= 58)
			{
				Trig_SendPulse(reinterpret_cast<u16*>(
							Trig_GetLinksPointer(this->mNode)));
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 1;
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @Bogus
// No out-of-line address in names.json: fully inlined into CMysterio_AI's
// state dispatch (0x45ef10), the "case 1" arm at 0x45f342-0x45f3c1.
// Identified by the exact CAIProc_LookAt constructor args (this, MechList,
// 0, 1, 60, 341, matching sub_401180) and mAnimFinished at offset 0x142
// (ob.h, matches *(byte*)(this+322) in the disasm). Found a real gap
// against the disasm: dumbAssPad==0 also calls RunAnim(8,0,-1) right after
// creating the AI proc, unconditionally, before incrementing dumbAssPad;
// the old source was missing that call. Fixed here.
void CMysterio::LookMenacing(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 1, 60, 341);
			this->RunAnim(8, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mAnimFinished)
			{
				this->RunAnim(8, 0, -1);
			}
			break;
		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @Ok
void CMysterio::RotateToOptimalAttackAngle(
		i32 a2,
		i32 a3)
{
	CSVector v7;

	v7.vx = 0;
	v7.vy = 0;
	v7.vz = 0;

	Utils_CalcAim(&v7, &this->mPos, &G_MECHLIST_PLAYER->mPos);

	i32 v4 = v7.vy - this->mAngles.vy;

	if (v4 < -2056)
	{
		v4 += 4096;
	}
	else if (v4 > 2056)
	{
		v4 -= 4096;
	}

	v4 -= a2;
	if (v4 < -2056)
	{
		v4 += 4096;
	}
	else if (v4 > 2056)
	{
		v4 -= 4096;
	}

	new CAIProc_LookAt(
			this,
			v4 + this->mAngles.vy,
			1,
			a3,
			200);
}

// @NotOk
// Behaviour follows the original (0x45BAE0), 10 mnemonic diffs left.
// Shock wave ring of a stomp: 20 ping lines around the spot, a flash and a
// grenade wave.
void Mysterio_Stomp(CVector* pPos)
{
	CSVector angles;
	angles.vx = -312;
	angles.vy = 0;
	angles.vz = 0;

	CVector pos;
	pos.vx = 0;
	pos.vz = 0;
	pos.vy = pPos->vy;

	for (i32 i = 0; i < 20; i++)
	{
		angles.vy = static_cast<i16>(Rnd(4096));
		i32 index = angles.vy & 0xFFF;

		pos.vx = pPos->vx - 80 * Sine(index);
		pos.vz = pPos->vz - 80 * Cosine(index);

		new CPingLine(&pos, &angles, 128, 128, 128, 15, 400, Rnd(50) + 50);
	}

	Effects_LaserFlash(pPos, 512, 1, 128, 0, 255, 2);

	CGrenadeWave *pWave = new CGrenadeWave(pPos, 255, 0, 255, 400, 8);
	pWave->mMask = static_cast<u32>(-64);
	pWave->mAngle = 0x400;
}

// @NotOk
// Behaviour follows the original (0x45B0E0), 59 mnemonic diffs left.
CMysterioLaserSpark::CMysterioLaserSpark(CVector* pPos, CSVector* pNormal)
{
	CVector above;
	above.vx = pPos->vx + 50 * pNormal->vx;
	above.vy = pPos->vy + 50 * pNormal->vy;
	above.vz = pPos->vz + 50 * pNormal->vz;
	this->mGroundY = Web_GetGroundY(&above);

	this->mStart = *pPos;
	this->mEnd = *pPos;

	CVector normal;
	normal.vx = pNormal->vx;
	normal.vy = pNormal->vy;
	normal.vz = pNormal->vz;

	CVector perpA;
	perpA.vx = 0;
	perpA.vy = 0;
	perpA.vz = 0;

	CVector perpB;
	perpB.vx = 0;
	perpB.vy = 0;
	perpB.vz = 0;

	Utils_CalcPerps(&normal, &perpA, &perpB);

	// throw the spark out of the surface at 45 degrees, random around it
	i32 up = (40 * Cosine(512)) >> 12;
	this->mVel = up * normal;

	i32 side = (40 * Sine(512)) >> 12;
	i32 angle = Rnd(4096) & 0xFFF;
	i32 x = (side * Sine(angle)) >> 12;
	i32 y = (side * Cosine(angle)) >> 12;
	this->mVel += (y * perpA) + (x * perpB);

	this->SetRGB0(255, 0, 0);
	this->SetRGB1(0, 0, 0);
	this->mCodeBGR0 |= 0x2000000;

	this->mLifetime = static_cast<u16>(Rnd(20) + 10);
}

// @Ok
CMysterioLaserSpark::~CMysterioLaserSpark(void)
{
}

// @Ok
// @Matching
// Original at 0x45B330.
void CMysterioLaserSpark::Move(void)
{
	this->mEnd = this->mStart;
	this->mStart += this->mVel;

	// bounce on the ground under the hit point
	if (this->mStart.vy > this->mGroundY)
	{
		this->mVel.vx >>= 1;
		this->mVel.vy = (-this->mVel.vy) >> 1;
		this->mVel.vz >>= 1;

		this->mEnd.vx = (this->mEnd.vx + this->mStart.vx) >> 1;
		this->mEnd.vy = (this->mEnd.vy + this->mStart.vy) >> 1;
		this->mEnd.vz = (this->mStart.vz + this->mEnd.vz) >> 1;

		this->mStart.vy = 2 * this->mGroundY - this->mStart.vy;
	}

	this->mVel.vy += 29584;

	if (this->mLifetime)
		this->mLifetime--;
	else
		this->Die();
}

// Mac: the two laser handles, one per eye. Cleared by the laser dtor.
static SHandle * const gMystLaserHandles = reinterpret_cast<SHandle*>(0x0060D980);

// @NotOk
// Behaviour follows the original (0x45B3E0), 85 mnemonic diffs left.
CMysterioLaser::CMysterioLaser(void)
{
	this->mLastHit.vx = 0;
	this->mLastHit.vy = 0;
	this->mLastHit.vz = 0;

	this->mpRibbon = new CGouraudRibbon(3, 0);
	this->mpRibbon->SetWidth(40);
	this->mpRibbon->mProtected = 1;

	this->mpRibbonCore = new CGouraudRibbon(3, 0);
	this->mpRibbonCore->SetWidth(20);
	this->mpRibbonCore->mProtected = 1;

	i32 i;
	for (i = 0; i < this->mpRibbon->mNumPoints; i++)
	{
		this->mpRibbon->mpPoints[i].r = 255;
		this->mpRibbon->mpPoints[i].g = 0;
		this->mpRibbon->mpPoints[i].b = 0;
	}

	print_if_false(this->mpRibbon && this->mpRibbonCore, "No ribbons?");

	for (i = 0; i < this->mpRibbon->mNumPoints; i++)
	{
		i32 grey = Rnd(256);
		*reinterpret_cast<u32*>(&this->mpRibbonCore->mpPoints[i].r) =
			grey | ((grey | (grey << 8)) << 8);
	}
}

// @Ok
// @Matching
// Original at 0x45B560.
CMysterioLaser::~CMysterioLaser(void)
{
	delete this->mpRibbon;
	delete this->mpRibbonCore;

	gMystLaserHandles[this->mIndex].pWhatever = 0;
}

// @Ok
// @Matching
// Original at 0x45BAC0, shared with the turret laser.
void CMysterioLaser::Move(void)
{
	if (!this->mAlive)
		this->Die();

	this->mAlive = 0;
}

// @NotOk
// Behaviour follows the original (0x45B5E0), 309 mnemonic diffs left.
// Aims the beam from pPos along pAngles, returns 1 if it hits Spidey.
// The original also loops forever on a missing ribbon (it can not happen).
i32 CMysterioLaser::SetPos(CVector* pPos, CSVector* pAngles)
{
	print_if_false(this->mpRibbon && this->mpRibbonCore, "No ribbons?");

	CVector dir;
	dir.vx = 0;
	dir.vy = 0;
	dir.vz = 0;
	Utils_GetVecFromMagDir(&dir, 1500, pAngles);

	CVector end = *pPos + dir;

	CVector hit;
	hit.vx = 0;
	hit.vy = 0;
	hit.vz = 0;

	CVector sphere;
	sphere.vx = 0;
	sphere.vy = 0;
	sphere.vz = 0;

	// the level trace starts 5/8 along the beam
	G_LINE_INFO.StartCoords.vx = pPos->vx + 5 * ((end.vx - pPos->vx) / 8);
	G_LINE_INFO.StartCoords.vy = pPos->vy + 5 * ((end.vy - pPos->vy) / 8);
	G_LINE_INFO.StartCoords.vz = pPos->vz + 5 * ((end.vz - pPos->vz) / 8);
	G_LINE_INFO.EndCoords = end;

	M3dColij_InitLineInfo(&G_LINE_INFO);
	M3dZone_LineToItem(&G_LINE_INFO, 1);

	i32 hitWorld = 0;
	if (G_LINE_INFO.pItem)
	{
		hit = G_LINE_INFO.Position;
		hitWorld = 1;
		end = hit;
	}

	i32 hitPlayer = 0;
	CBody *pBody = M3dColij_LineToSphere(pPos, &end, &sphere, G_MECHLIST_PLAYER, 0, 0x1000);
	if (pBody)
	{
		hitPlayer = 1;

		if (gAttackRelated & 1)
			Effects_LaserFlash(&sphere, 128, 0, 255, 0, 0, 2);

		SHitInfo info;
		info.field_C.vx = dir.vx / 1500;
		info.field_C.vy = dir.vy / 1500;
		info.field_C.vz = dir.vz / 1500;
		info.field_0 = 14;
		info.field_4 = 27;
		info.field_8 = static_cast<u16>(this->field_4C);
		pBody->Hit(&info);

		end = sphere;
	}
	else if (hitWorld)
	{
		Effects_LaserFlash(&hit, 256, G_LINE_INFO.Normal.vy < -4000, 255, 0, 0, 1);

		if (this->mHaveLastHit)
		{
			// the original computes a point between the last hit and this
			// one here and never uses it, only the Rnd call matters
			Rnd(256);
		}

		this->mLastHit = hit;
		this->mHaveLastHit = 1;

		new CMysterioLaserSpark(&hit, &G_LINE_INFO.Normal);

		end = hit;
	}

	i32 numPoints = this->mpRibbon->mNumPoints;

	CVector step = (end - *pPos) / (numPoints - 1);
	CVector cur = *pPos;

	i32 i;
	for (i = 0; i < numPoints; i++)
	{
		this->mpRibbon->mpPoints[i].Pos = cur;
		this->mpRibbonCore->mpPoints[i].Pos = cur;
		cur += step;
	}

	print_if_false(this->mpRibbon && this->mpRibbonCore, "No ribbons?");

	for (i = 0; i < this->mpRibbon->mNumPoints; i++)
	{
		i32 grey = Rnd(256);
		*reinterpret_cast<u32*>(&this->mpRibbonCore->mpPoints[i].r) =
			grey | ((grey | (grey << 8)) << 8);
	}

	this->mAlive = 1;

	return hitPlayer != 0;
}

// @NotOk
// Behaviour follows the original (0x45A4F0), 54 mnemonic diffs left.
void CAngrySpark::Move(void)
{
	this->mPos += this->mVel;
	this->mPosB += this->mVel;
	this->mPosC += this->mVel;
	this->mPosD += this->mVel;

	if (++this->mAge > 0)
		Bit_ReduceRGB(&this->mTint, 50);

	if (!(this->mTint & 0xFFFFFF))
		this->Die();
}

// @NotOk
// Behaviour follows the original (0x45A850), 126 mnemonic diffs left.
// Places the four corners of a ring quad that spins around Mysterio's head.
void CMysterioHeadCircle::Update(CSuper* pHost)
{
	print_if_false(pHost != 0, "NULL pHost");

	SHook hookA;
	SHook hookB;
	SHook hookC;
	SHook hookD;

	hookA.Offset = 1;
	hookB.Offset = 1;
	hookC.Offset = 1;
	hookD.Offset = 1;

	this->mSpinAngle += this->field_88;
	if (this->field_8C && !Rnd(5))
		this->mSpinAngle = Rnd(4096);

	i32 s = Sine(this->mSpinAngle & 0xFFF);
	i32 c = Cosine(this->mSpinAngle & 0xFFF);

	i32 v = (6500 * Cosine(3696)) >> 13;
	i32 w = (6500 * Sine(3696)) >> 12;

	hookA.Part.vx = static_cast<i16>((3250 * s - v * c) >> 12);
	hookA.Part.vz = static_cast<i16>((3250 * c + v * s) >> 12);
	hookB.Part.vx = static_cast<i16>((3250 * s + v * c) >> 12);
	hookB.Part.vz = static_cast<i16>((3250 * c - v * s) >> 12);
	hookC.Part.vx = static_cast<i16>((-3250 * s - v * c) >> 12);
	hookC.Part.vz = static_cast<i16>((-3250 * c + v * s) >> 12);
	hookD.Part.vx = static_cast<i16>((v * c - 3250 * s) >> 12);
	hookD.Part.vz = static_cast<i16>((-3250 * c - v * s) >> 12);

	hookA.Part.vz -= 2500;
	hookB.Part.vz -= 2500;
	hookC.Part.vz -= 2500;
	hookD.Part.vz -= 2500;

	hookA.Part.vy = -9700;
	hookB.Part.vy = static_cast<i16>(w - 9700);
	hookC.Part.vy = -9700;
	hookD.Part.vy = static_cast<i16>(w - 9700);

	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&this->mPos), pHost, &hookA);
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&this->mPosB), pHost, &hookB);
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&this->mPosC), pHost, &hookC);
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&this->mPosD), pHost, &hookD);
}

// @Ok
// empty override in the original vtable, the head glow drives the circle
void CMysterioHeadCircle::Move(void)
{
}

// @NotOk
// Behaviour follows the original (0x45A610), 61 mnemonic diffs left.
// Moves the fish along its swim circle inside the dome.
void CGoldFish::Update(CSuper* pHost)
{
	print_if_false(pHost != 0, "NULL pHost");

	if (this->mReverseTimer)
		--this->mReverseTimer;

	if (!this->mReverseTimer)
	{
		i32 r = Rnd(400);
		this->mAngVel.vy = -this->mAngVel.vy;
		this->mReverseTimer = r + 20;
	}

	if (this->mSpeedTimer)
		--this->mSpeedTimer;

	if (!this->mSpeedTimer)
	{
		this->mSpeedTimer = 20;

		if (this->mAngVel.vy < 0)
			this->mAngVel.vy = static_cast<i16>(-40 - Rnd(90));
		else
			this->mAngVel.vy = static_cast<i16>(Rnd(90) + 40);

		if (this->field_F8)
			this->mAngVel.vy <<= 1;
	}

	this->mOrbitAngle += this->mAngVel.vy;
	i32 s = Sine(this->mOrbitAngle & 0xFFF);
	i32 c = Cosine(this->mOrbitAngle & 0xFFF);

	i32 t = Sine(this->mRadiusAngle & 0xFFF);
	this->mRadiusAngle += 10;
	i32 radius = (500 * t) / 4096 + 2300;

	i32 w = Sine(this->mBobAngle & 0xFFF);
	i32 bobNext = this->mBobAngle + 80;

	SHook hook;
	hook.Offset = 1;
	hook.Part.vx = static_cast<i16>((radius * s) >> 12);
	hook.Part.vy = static_cast<i16>((600 * w) / 4096 - 1500 - 9700);
	hook.Part.vz = static_cast<i16>(((radius * c) >> 12) - 2500);

	this->mBobAngle = bobNext;

	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&this->mPos), pHost, &hook);

	if (this->mAngVel.vy > 0)
		this->mAngles.vy = static_cast<i16>(this->mOrbitAngle);
	else
		this->mAngles.vy = static_cast<i16>(this->mOrbitAngle + 2048);
}

// @Ok
// Behaviour follows the original (0x45AE50).
void CMysterioHeadGlow::Move(void)
{
	CSuper *pOwner = reinterpret_cast<CSuper*>(Mem_RecoverPointer(&this->mOwnerHandle));
	if (pOwner)
	{
		M3d_BuildTransform(pOwner);

		if (this->field_B0 && this->field_B4)
		{
			this->field_B0->Update(pOwner);
			this->field_B4->Update(pOwner);
		}
		else if (this->field_B8)
		{
			this->field_B8->Update(pOwner);
		}
	}

	u32 i;
	if (this->field_A4)
	{
		for (i = 0; i < this->mNumSections; i++)
		{
			this->mSectionPhase[i] += this->mSectionSpeed[i];
			this->mpSections[i].Radius = (55 * Sine(this->mSectionPhase[i] & 0xFFF)) / 4096 + 175;
		}
		this->mAngle += 100;
	}
	else
	{
		for (i = 0; i < this->mNumSections; i++)
		{
			this->mSectionPhase[i] += this->mSectionSpeed[i];
			this->mpSections[i].Radius = (52 * Sine(this->mSectionPhase[i] & 0xFFF)) / 4096 + 150;
		}
		this->mAngle += 30;
	}

	if (this->field_A4 && !Rnd(2))
		new CAngrySpark(&this->mPos);
}

// @Ok
// @Matching
// Original at 0x45B050.
// Keeps a smoke generator on a soft spot that was just hit.
void CDamagedSoftSpotEffect::Move(void)
{
	CBody *pBody = reinterpret_cast<CBody*>(Mem_RecoverPointer(&this->field_3C));
	if (pBody)
	{
		this->field_48->mPos.vx = ((Rnd(101) - 50) << 12) + pBody->mPos.vx;
		this->field_48->mPos.vy = ((Rnd(101) - 50) << 12) + pBody->mPos.vy;
		this->field_48->mPos.vz = ((Rnd(101) - 50) << 12) + pBody->mPos.vz;

		if (this->field_44)
		{
			this->field_44 -= pBody->field_80;
			if (this->field_44 < 0)
				this->field_44 = 0;
			return;
		}
	}

	this->Die();
}

// @NotOk
// Behaviour follows the original (0x45F940), 181 mnemonic diffs left.
// Soft spots carry part of Mysterio's health, the damage is scaled by the spot
// size (eyes take more hits worth of bar).
i32 CSoftSpot::Hit(SHitInfo* pHitInfo)
{
	if (pHitInfo->field_0 & 4)
	{
		CMysterio *pOwner = reinterpret_cast<CMysterio*>(Mem_RecoverPointer(&this->field_330));
		if (pOwner)
		{
			i32 hp = this->mHealth;
			i32 damage = pHitInfo->field_8;
			i32 div = this->field_324 < 8 ? 600 : 390;

			if (hp > damage)
			{
				pOwner->field_358 -= damage;
				pOwner->mHealth += static_cast<i16>(-10000 * damage / div);
			}
			else
			{
				pOwner->field_358 -= hp;
				pOwner->mHealth += static_cast<i16>(-10000 * hp / div);
				pOwner->field_35C = 60;
			}
		}

		print_if_false(pOwner != 0, "Fire Matt after kicking him decidedly in the nutsack.");

		this->mHealth -= pHitInfo->field_8;

#ifdef SPIDEY_STANDALONE
		// the original writes through a NULL owner here
		if (pOwner)
#endif
			pOwner->field_328 = 15;

		if (this->field_324 < 6)
		{
			if (this->mHealth <= 50)
				this->field_194 = 6;
			else if (this->mHealth < 100)
				this->field_194 = 10;
		}

		if (this->mHealth > 0)
		{
			new CDamagedSoftSpotEffect(this, 120);
		}
		else
		{
#ifdef SPIDEY_STANDALONE
			if (pOwner)
#endif
			{
				i32 flags = pOwner->field_218;
				if (flags & 4)
				{
					i32 others = 0;
					for (i32 i = 8; i < 11; i++)
					{
						if (this->field_324 != i && pOwner->field_32C[i])
							others++;
					}

					if (!others)
					{
						pOwner->field_328 = 500;
						pOwner->field_218 = flags | 0x40;
					}
				}
			}

			this->CBaddy::Die(0);
		}
	}

	return 0;
}

// @NotOk
// Behaviour follows the original (0x45FC10), 31 mnemonic diffs left.
void CSoftSpot::AI(void)
{
	// the round spots pulse between grey 20 and 130, the tint goes green
	// as they lose health
	if (this->field_324 < 6)
	{
		i32 v = this->field_328;
		this->field_32c += v * this->field_80;

		if (v > 0)
		{
			if (this->field_32c > 130)
			{
				this->field_328 = -v;
				this->field_32c = 130;
			}
		}
		else if (this->field_32c < 20)
		{
			this->field_328 = Rnd(3) + 4;
			this->field_32c = 20;
		}

		i32 hp = this->mHealth;
		this->mRGB = this->field_32c |
			((((hp * (((hp * this->field_32c) * 40) >> 12)) * 40) >> 12) << 8);
	}

	if (this->pMessage)
	{
		for (CMessage *pMsg = this->pMessage; pMsg; pMsg = pMsg->mNext)
		{
			if (pMsg->field_14 == 5)
			{
				SHitInfo info;
				info.field_C.vx = 0;
				info.field_C.vy = 0;
				info.field_C.vz = 0;
				info.field_0 = 4;
				info.field_8 = 100;
				this->Hit(&info);
			}

			pMsg->field_10 |= 1;
		}

		this->CleanUpMessages(0, 0);
	}

	M3d_BuildTransform(this);
}

// @Ok
// The vtable slot points at a folded "return 0" (0x4B0D60).
i32 CMysterio::Hit(SHitInfo*)
{
	return 0;
}

// one entry per soft spot, exe data
struct SMystSoftSpotInfo
{
	i32 mPart;
	i32 mHookX;
	i32 mHookY;
	i32 mHookZ;
	i32 field_10;
	i32 mAngleX;
	i32 mAngleY;
	i32 mAngleZ;
	i32 field_20;
	i32 mFloorLevel; // the spot can be hit while Spidey is on this level
};

static SMystSoftSpotInfo * const gMystSoftSpotInfo = reinterpret_cast<SMystSoftSpotInfo*>(0x0054DEF8);
static SStateFlags * const gMysterioStateFlags = reinterpret_cast<SStateFlags*>(0x0054DEE0);

// @NotOk
// Behaviour follows the original (0x45E450), 128 mnemonic diffs left.
void CMysterio::CheckOnSpideyLevel(void)
{
	i32 y = G_MECHLIST_PLAYER->mPos.vy;
	i32 oldLevel = this->field_378;

	if (y > -3112960)
		this->field_378 = 0;
	else if (y > -5652480)
		this->field_378 = 1;
	else
		this->field_378 = (y <= -8192000) + 2;

	if (oldLevel != this->field_378)
	{
		switch (this->field_378)
		{
			case 0:
			case 1:
			case 2:
			case 3:
				this->field_374 = 15;
				break;
		}

		if (G_DIFFICULTY_LEVEL == 0)
			this->field_374 = (30000 * this->field_374) >> 12;
		else if (G_DIFFICULTY_LEVEL == 1)
			this->field_374 = (20000 * this->field_374) >> 12;

		for (i32 i = 0; i < 11; i++)
		{
			CSoftSpot *pSpot = this->field_32C[i];
			if (pSpot)
			{
				if (gMystSoftSpotInfo[i].mFloorLevel == this->field_378)
					pSpot->mCBodyFlags |= 0x10;
				else
					pSpot->mCBodyFlags &= 0xFFEF;
			}
		}
	}

	if (this->field_390)
	{
		this->RunTimer(&this->field_390);
	}
	else if (this->field_374 && !(this->CheckStateFlags(gMysterioStateFlags, 5) & 2))
	{
		this->RunTimer(&this->field_374);
		if (!this->field_374)
			this->field_218 |= 2;
	}

	if (!(this->CheckStateFlags(gMysterioStateFlags, 5) & 1))
		return;

	if (this->field_218 & 0x10)
	{
		this->field_218 &= ~0x10;
		if (!(this->field_218 & 4))
		{
			this->field_31C.bothFlags = 7;
			this->dumbAssPad = 0;
		}
	}
	else if (this->field_218 & 2)
	{
		this->field_218 &= ~2;

		switch (this->field_378)
		{
			case 0:
				this->field_31C.bothFlags = 3;
				this->dumbAssPad = 0;
				break;
			case 1:
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
				break;
			case 2:
				this->field_31C.bothFlags = 5;
				this->dumbAssPad = 0;
				break;
			case 3:
				if (!this->field_32C[8] && !this->field_32C[9])
				{
					this->field_31C.bothFlags = 4;
					this->dumbAssPad = 0;
				}
				else
				{
					this->field_31C.bothFlags = 6;
					this->dumbAssPad = 0;
				}
				break;
			default:
				print_if_false(0, "Now how, I said how in the hell did this happen?");
				break;
		}

		this->field_378 = 666;
	}
}

// @NotOk
// Behaviour follows the original (0x45E8A0), 409 mnemonic diffs left.
// Mysterio's taunts. field_3A0 delays a follow up line (kind in field_3A4),
// field_370 is a mask of one time lines already used.
void CMysterio::PlayXAPlease(void)
{
	i32 oldMask = this->field_370;

	if (this->field_3A0)
	{
		this->RunTimer(&this->field_3A0);
		if (this->field_3A0)
			return;

		switch (this->field_3A4)
		{
			case 0:
				if (G_MECHLIST_PLAYER->CanITalkRightNow())
				{
					CPlayer *pPlayer = G_MECHLIST_PLAYER;
					i32 channel = Rnd(2) ? 8 : 10;
					if (Redbook_XAPlay(35, channel, 100))
					{
						this->field_3A0 = 0;
						this->field_39C = 480;
						pPlayer->AttachXA(35, channel);
					}
				}
				break;

			case 1:
				if (this->field_31C.bothFlags == 4)
				{
					i32 r = Rnd(2);
					CPlayer *pPlayer = G_MECHLIST_PLAYER;
					if (r)
					{
						if (Redbook_XAPlay(65, 2, 100))
						{
							this->field_3A0 = 0;
							this->field_39C = 480;
							pPlayer->AttachXA(65, 2);
						}
					}
					else
					{
						if (Redbook_XAPlay(35, 9, 100))
						{
							this->field_3A0 = 0;
							this->field_39C = 480;
							pPlayer->AttachXA(35, 9);
						}
					}
				}
				break;

			default:
				print_if_false(0, "Unknown xa response");
				break;
		}

		return;
	}

	if (this->field_370 == 0x1FFF)
		return;

	this->RunTimer(&this->field_398);

	if (this->field_39C || this->field_398)
		return;

	if (!(this->CheckStateFlags(gMysterioStateFlags, 5) & 4))
		return;

	if (!G_MECHLIST_PLAYER->CanITalkRightNow())
		return;

	i32 line = Rnd(13);
	i32 mask = this->field_370;
	i32 found = oldMask;

	if ((1 << line) & mask)
	{
		for (found = 0; found < 13; found++)
		{
			if (++line == 13)
				line = 0;

			if (!(mask & (1 << line)))
				found = 666;
		}
	}

	if (found != 13)
	{
		i32 group = 0;
		i32 channel = 0;

		switch (line)
		{
			case 0:
				if (this->field_378)
					goto done;
				group = 65;
				channel = 0;
				break;
			case 1:
				if (!this->field_35C)
					goto done;
				group = 65;
				channel = 5;
				break;
			case 2:
				if (!this->field_35C)
					goto done;
				group = 65;
				channel = 6;
				break;
			case 3:
				if (!this->field_35C)
					goto done;
				group = 65;
				channel = 7;
				break;
			case 4:
				group = 65;
				channel = 10;
				break;
			case 5:
				channel = Rnd(4) + 11;
				group = 65;
				break;
			case 6:
				group = 65;
				channel = 15;
				break;
			case 7:
				group = 35;
				channel = 3;
				break;
			case 8:
				group = 35;
				channel = 4;
				break;
			case 9:
				group = 35;
				channel = 5;
				break;
			case 10:
				group = 35;
				channel = 6;
				break;
			case 11:
				group = 35;
				channel = 7;
				break;
			case 12:
				if (!Redbook_XAPlay(57, 0, 100))
					return;
				mask |= 0x1000;
				this->field_39C = 480;
				this->field_3A0 = 110;
				this->field_370 = mask;
				this->field_3A4 = 0;
				goto done;
			default:
				print_if_false(0, "Unknown mysterio xa");
				goto done;
		}

		if (Redbook_XAPlay(group, channel, 100))
		{
			this->field_3A0 = 0;
			this->field_39C = 480;
			G_MECHLIST_PLAYER->AttachXA(group, channel);
		}

		return;
	}

done:
	if (oldMask != this->field_370)
		this->field_398 = ((Rnd(600) - 1200) >> 2) + 1200;
}

// @NotOk
// Behaviour follows the original (0x45E700), 60 mnemonic diffs left.
// Mysterio shrinks into the floor and fires his death trigger.
void CMysterio::DieMyst(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->Neutralize();
			this->RunAnim(0x10, 0, -1);

			i32 ground = Utils_GetGroundHeight(&this->mPos, 0, 5000, 0);
			this->field_3C4 = this->mPos.vy;
			this->field_308 = ground;

			if (this->field_324)
				delete this->field_324;
			this->field_324 = 0;

			this->dumbAssPad++;
			break;
		}

		case 1:
			if (this->mAnimFinished)
			{
				this->CycleAnim(17, 1);
				this->mFlags |= 0x200;
				this->dumbAssPad++;
			}
			break;

		case 2:
		{
			i32 angle = (100 * gAttackRelated) & 0xFFF;
			i32 shrink = (((160 * this->mScale.vx) >> 12) * Sine(angle)) >> 12;

			if (shrink < 0)
				shrink = -shrink;

			this->mScale.vz = static_cast<i16>(this->mScale.vz - shrink);
			this->mScale.vy = this->mScale.vz;
			this->mScale.vx = this->mScale.vz;

			this->mPos.vy = this->field_308 +
				this->mScale.vz * ((this->field_3C4 - this->field_308) >> 12);

			if (this->mScale.vz <= 310)
			{
				this->mScale.vz = 310;
				this->mScale.vy = 310;
				this->mScale.vx = 310;
				this->RunAnim(0x11, this->mFrame, -1);
				this->dumbAssPad++;
			}
			break;
		}

		case 3:
			if (this->mAnimFinished)
			{
				Trig_SendPulse(reinterpret_cast<u16*>(Trig_GetLinksPointer(this->field_3A8)));
				this->dumbAssPad++;
				Redbook_XASetVol(0);
			}
			break;

		case 4:
			break;

		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @Ok
// @Matching
// Original at 0x45E3B0.
// Spidey's AI while Mysterio holds him.
void SpideyAI_ThrownByMysterio(CPlayer* pPlayer)
{
	G_MECHLIST_PLAYER->mFlags &= 0xF7FF;

	if (G_MECHLIST_PLAYER->mAnimFinished)
		G_MECHLIST_PLAYER->PlaySingleAnim(0x97, 0, -1);

	if (pPlayer->mFlags & 4)
		pPlayer->ApplyPose(G_UNK_POSE);
	else
		M3d_BuildTransform(pPlayer);

	i32 ground = Utils_GetGroundHeight(&pPlayer->mPos, 0, 0x2000, 0);
	if (ground != -1)
	{
		pPlayer->field_158 = 1;
		pPlayer->mShadowPos.vx = pPlayer->mPos.vx;
		pPlayer->mShadowPos.vy = ground;
		pPlayer->mShadowPos.vz = pPlayer->mPos.vz;
	}
	else
	{
		pPlayer->field_158 = 0;
	}

	pPlayer->DoMGSShadow();
}

// @NotOk
// Behaviour follows the original (0x45E2A0), 9 mnemonic diffs left.
// Gives Spidey his AI back and hurts him, a2 != 0 means no damage.
void CMysterio::ThrowSpidey(i32 a2)
{
	G_MECHLIST_PLAYER->field_194 = this->field_3C8;

	G_MECHLIST_PLAYER->mTransform.m[0][0] = -4096;
	G_MECHLIST_PLAYER->mTransform.m[1][0] = 0;
	G_MECHLIST_PLAYER->mTransform.m[2][0] = 0;
	G_MECHLIST_PLAYER->mTransform.m[0][1] = 0;
	G_MECHLIST_PLAYER->mTransform.m[1][1] = 4096;
	G_MECHLIST_PLAYER->mTransform.m[2][1] = 0;
	G_MECHLIST_PLAYER->mTransform.m[0][2] = 0;
	G_MECHLIST_PLAYER->mTransform.m[1][2] = 0;
	G_MECHLIST_PLAYER->mTransform.m[2][2] = -4096;

	G_MECHLIST_PLAYER->field_554 = this->field_3CC;
	this->field_3CC = 0;

	SHitInfo info;
	info.field_C.vx = 0;
	info.field_C.vy = 0;
	info.field_C.vz = 0;
	info.field_0 = 6;
	info.field_4 = 9;
	info.field_8 = a2 ? 0 : 25;

	G_MECHLIST_PLAYER->field_E1C = 4;
	this->field_390 = 150;
	G_MECHLIST_PLAYER->Hit(&info);
}

// hook offsets in Mysterio's model, exe data, one i32 per axis
static i32 * const gMystHandHook = reinterpret_cast<i32*>(0x0054E0E0);

// @NotOk
// Behaviour follows the original (0x45DB60), 106 mnemonic diffs left.
// Holds Spidey in Mysterio's hand. Returns 1 once he is snapped to it.
i32 CMysterio::SnapSpideyToHand(void)
{
	SHook hook;
	hook.Part.vx = static_cast<i16>(gMystHandHook[0]);
	hook.Part.vy = static_cast<i16>(gMystHandHook[1]);
	hook.Part.vz = static_cast<i16>(gMystHandHook[2]);
	hook.Offset = 5;

	CVector pos;
	pos.vx = 0;
	pos.vy = 0;
	pos.vz = 0;

	CVector axisX = pos;
	CVector axisY = pos;
	CVector axisZ = pos;

	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&pos), this, &hook);

	hook.Part.vz += 1024;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&axisY), this, &hook);
	hook.Part.vz -= 1024;
	axisY -= pos;
	axisY >>= 6;

	hook.Part.vy -= 1024;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&axisX), this, &hook);
	hook.Part.vy += 1024;
	axisX -= pos;
	axisX >>= 6;

	hook.Part.vx -= 1024;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&axisZ), this, &hook);
	hook.Part.vx += 1024;
	axisZ -= pos;
	axisZ >>= 6;

	G_MECHLIST_PLAYER->mTransform.m[0][0] = static_cast<i16>(axisX.vx);
	G_MECHLIST_PLAYER->mTransform.m[1][0] = static_cast<i16>(axisX.vy);
	G_MECHLIST_PLAYER->mTransform.m[2][0] = static_cast<i16>(axisX.vz);
	G_MECHLIST_PLAYER->mTransform.m[0][1] = static_cast<i16>(axisY.vx);
	G_MECHLIST_PLAYER->mTransform.m[1][1] = static_cast<i16>(axisY.vy);
	G_MECHLIST_PLAYER->mTransform.m[2][1] = static_cast<i16>(axisY.vz);
	G_MECHLIST_PLAYER->mTransform.m[0][2] = static_cast<i16>(axisZ.vx);
	G_MECHLIST_PLAYER->mTransform.m[1][2] = static_cast<i16>(axisZ.vy);
	G_MECHLIST_PLAYER->mTransform.m[2][2] = static_cast<i16>(axisZ.vz);

	if (this->field_1F8)
	{
		G_MECHLIST_PLAYER->mPos = pos;
		return 1;
	}

	// move him half of the way each frame
	G_MECHLIST_PLAYER->mPos.vx += (pos.vx - G_MECHLIST_PLAYER->mPos.vx) >> 1;
	G_MECHLIST_PLAYER->mPos.vy += (pos.vy - G_MECHLIST_PLAYER->mPos.vy) >> 1;
	G_MECHLIST_PLAYER->mPos.vz += (pos.vz - G_MECHLIST_PLAYER->mPos.vz) >> 1;

	return Utils_CrapDist(G_MECHLIST_PLAYER->mPos, pos) < 30;
}

static VECTOR * const gMystGrabHook = reinterpret_cast<VECTOR*>(0x0054E0D0);

// @NotOk
// Behaviour follows the original (0x45DDE0), 102 mnemonic diffs left.
void CMysterio::GrabAttack(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->RunAnim(0xB, 0, -1);
			this->RotateToOptimalAttackAngle(200, 60);
			this->dumbAssPad++;
			return;

		case 1:
			if (this->mFrame < 22)
				return;

			if (G_MECHLIST_PLAYER->mHealth <= 0)
			{
				this->dumbAssPad = 2;
				return;
			}

			if (this->MonitorAttack(5, gMystGrabHook, 90))
			{
				this->dumbAssPad = 5;

				if (!this->field_39C)
				{
					// one of three grab lines, never the same twice
					i32 line = Rnd(3);
					if (this->field_3BC == line)
					{
						if (++line >= 3)
							line -= 3;
					}
					this->field_3BC = line;

					switch (line)
					{
						case 0:
							if (!this->field_3C0)
							{
								if (Redbook_XAPlay(65, 2, 200))
								{
									this->field_3A0 = 0;
									this->field_39C = 480;
								}
								this->field_3C0 = 1;
							}
							else
							{
								if (Redbook_XAPlay(57, 6, 200))
								{
									this->field_3A0 = 0;
									this->field_39C = 480;
								}
								this->field_3C0 = 0;
								this->field_3A4 = 1;
								this->field_3A0 = 150;
							}
							break;

						case 1:
							if (!this->field_3C0)
							{
								if (Redbook_XAPlay(65, 3, 200))
								{
									this->field_3A0 = 0;
									this->field_39C = 480;
								}
								this->field_3C0 = 1;
							}
							else
							{
								if (Redbook_XAPlay(58, 9, 200))
								{
									this->field_3A0 = 0;
									this->field_39C = 480;
								}
								this->field_3C0 = 0;
							}
							break;

						case 2:
							if (!this->field_3C0)
							{
								if (Redbook_XAPlay(65, 4, 200))
								{
									this->field_3A0 = 0;
									this->field_39C = 480;
								}
								this->field_3C0 = 1;
							}
							else
							{
								if (Redbook_XAPlay(58, 10, 200))
								{
									this->field_3A0 = 0;
									this->field_39C = 480;
								}
								this->field_3C0 = 0;
								this->field_3A4 = 1;
								this->field_3A0 = 110;
							}
							break;
					}

					return;
				}
			}

			if (this->mAnimFinished || this->mFrame - 22 > 50)
				this->dumbAssPad++;
			// fall through
		case 2:
			if (this->mAnimFinished)
			{
				this->RunAnim(0x15, 0, -1);
				this->dumbAssPad++;
			}
			return;

		case 5:
			this->field_1F8 = 0;
			G_MECHLIST_PLAYER->PlaySingleAnim(0x97, 0, -1);
			G_MECHLIST_PLAYER->PriorToVenomDistanceAttack(G_MECHLIST_PLAYER->field_C6C);

			// take Spidey's AI over until ThrowSpidey
			this->field_3CC = G_MECHLIST_PLAYER->field_554;
			G_MECHLIST_PLAYER->field_554 = SpideyAI_ThrownByMysterio;
			this->field_3C8 = G_MECHLIST_PLAYER->field_194;
			G_MECHLIST_PLAYER->field_194 = 4096;
			G_MECHLIST_PLAYER->field_194 |= 0x2000;
			G_MECHLIST_PLAYER->field_194 |= 0x4000;
			G_MECHLIST_PLAYER->field_194 |= 0x8000;
			G_MECHLIST_PLAYER->field_194 |= 0x10000;
			G_MECHLIST_PLAYER->field_194 |= 0x20000;
			G_MECHLIST_PLAYER->field_194 |= 1;
			this->dumbAssPad++;
			// fall through
		case 6:
			if (this->mAnimFinished)
			{
				this->RunAnim(0x16, 0, -1);
				this->dumbAssPad++;
			}
			this->field_1F8 = this->SnapSpideyToHand();
			return;

		case 7:
			if (this->mAnimFinished)
			{
				this->RunAnim(0xC, 0, -1);
				this->dumbAssPad++;
			}
			this->field_1F8 = this->SnapSpideyToHand();
			return;

		case 8:
			if (this->mAnimFinished)
			{
				this->RunAnim(0xD, 0, -1);
				this->dumbAssPad++;
			}
			this->field_1F8 = this->SnapSpideyToHand();
			return;

		case 9:
			if (this->mFrame >= 25)
			{
				this->dumbAssPad = 10;
				SFX_PlayPos(0x8141, &G_MECHLIST_PLAYER->mPos, 0);
			}
			// fall through
		case 10:
			this->field_1F8 = this->SnapSpideyToHand();
			if (this->mFrame < 41)
				return;
			this->dumbAssPad++;
			this->ThrowSpidey(0);
			// fall through
		case 11:
			if (G_MECHLIST_PLAYER->field_E1C != 4)
			{
				this->dumbAssPad++;
				SFX_PlayPos(0x813B, &G_MECHLIST_PLAYER->mPos, 0);
			}
			// fall through
		case 3:
		case 12:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 1;
				this->dumbAssPad = 0;
			}
			return;

		default:
			print_if_false(0, "Unknown substate!");
			return;
	}
}

static i32 * const gMystSwipeHook = reinterpret_cast<i32*>(0x0054E0C0);

// @NotOk
// Behaviour follows the original (0x45D8E0), 107 mnemonic diffs left.
void CMysterio::SwipeAttack(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->field_218 &= ~8;

			if (Rnd(2))
			{
				this->RunAnim(5, 0, -1);
				this->field_1F8 = 8;
				this->RotateToOptimalAttackAngle(-185, 50);
			}
			else
			{
				this->RunAnim(4, 0, -1);
				this->field_1F8 = 5;
				this->RotateToOptimalAttackAngle(185, 50);
			}

			this->dumbAssPad++;
			return;

		case 1:
			if (this->mFrame < 40)
				return;

			if (this->MonitorAttack(this->field_1F8, reinterpret_cast<VECTOR*>(gMystSwipeHook), 75))
			{
				this->field_390 = 150;

				SHitInfo info;
				info.field_C.vx = 0;
				info.field_C.vy = 0;
				info.field_C.vz = 0;
				info.field_0 = 6;
				info.field_4 = 9;
				info.field_8 = 20;
				G_MECHLIST_PLAYER->Hit(&info);

				if (!this->field_39C)
				{
					if (Redbook_XAPlay(57, Rnd(2) ? 4 : 5, 120))
					{
						this->field_3A0 = 0;
						this->field_39C = 480;
					}
				}

				this->dumbAssPad++;
			}
			else if (this->mFrame - 40 > 8)
			{
				this->dumbAssPad++;
			}
			// fall through
		case 2:
			if (!(this->field_218 & 8) && this->mFrame >= 47)
			{
				G_CAMERA_LIST->Shake(this->mPos, CAMERASHAKE_BIG);
				this->ShakePad();
				this->field_218 |= 8;

				SHook hook;
				hook.Part.vx = static_cast<i16>(gMystSwipeHook[0]);
				hook.Part.vy = static_cast<i16>(gMystSwipeHook[1]);
				hook.Part.vz = static_cast<i16>(gMystSwipeHook[2]);
				hook.Offset = static_cast<i16>(this->field_1F8);

				CVector pos;
				pos.vx = 0;
				pos.vy = 0;
				pos.vz = 0;
				M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&pos), this, &hook);

				Mysterio_Stomp(&pos);
				SFX_PlayPos(0x8000 | (Rnd(2) ? 311 : 312), &pos, 0);
			}

			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 1;
				this->dumbAssPad = 0;
			}
			return;

		default:
			print_if_false(0, "Unknown substate.");
			return;
	}
}

static i32 * const gMystStompHook = reinterpret_cast<i32*>(0x0054E0B0);

// @NotOk
// Behaviour follows the original (0x45D630), 61 mnemonic diffs left.
void CMysterio::KickAttack(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->field_218 &= ~8;

			if (Rnd(2))
			{
				this->RunAnim(0, 0, -1);
				this->RotateToOptimalAttackAngle(-270, 40);
				this->field_1F8 = 14;
			}
			else
			{
				this->RunAnim(1, 0, -1);
				this->RotateToOptimalAttackAngle(270, 40);
				this->field_1F8 = 17;
			}

			this->dumbAssPad++;
			return;

		case 1:
			if (this->mFrame < 35)
				return;
			this->dumbAssPad = 2;
			// fall through
		case 2:
			if (this->CheckforCameraShake(40))
			{
				SHook hook;
				hook.Part.vx = static_cast<i16>(gMystStompHook[0]);
				hook.Part.vy = static_cast<i16>(gMystStompHook[1]);
				hook.Part.vz = static_cast<i16>(gMystStompHook[2]);
				hook.Offset = static_cast<i16>(this->field_1F8);

				CVector pos;
				pos.vx = 0;
				pos.vy = 0;
				pos.vz = 0;
				M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&pos), this, &hook);

				Mysterio_Stomp(&pos);
				SFX_PlayPos(0x8136, &pos, 0);

				i32 state = G_MECHLIST_PLAYER->field_E1C;
				if (state != 2 && state != 4 &&
						Utils_CrapDist(pos, G_MECHLIST_PLAYER->mPos) < 0x109)
				{
					this->field_390 = 150;
					this->dumbAssPad++;

					SHitInfo info;
					info.field_C.vx = 0;
					info.field_C.vy = 0;
					info.field_C.vz = 0;
					info.field_0 = 6;
					info.field_4 = 9;
					info.field_8 = 20;
					G_MECHLIST_PLAYER->Hit(&info);

					if (!this->field_39C)
					{
						if (Redbook_XAPlay(57, Rnd(2) ? 4 : 5, 120))
						{
							this->field_3A0 = 0;
							this->field_39C = 480;
						}
					}
				}
			}
			// fall through
		case 3:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 1;
				this->dumbAssPad = 0;
			}
			return;

		default:
			print_if_false(0, "Unknown substate.");
			return;
	}
}

// @NotOk
// Behaviour follows the original (0x45CFF0), 99 mnemonic diffs left.
void CMysterio::StompAttack(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->RunAnim(Rnd(2) ? 7 : 6, 0, -1);
			this->dumbAssPad++;
			return;

		case 1:
			if (this->mFrame >= 41)
			{
				SHook hook;
				hook.Part.vx = static_cast<i16>(gMystStompHook[0]);
				hook.Part.vy = static_cast<i16>(gMystStompHook[1]);
				hook.Part.vz = static_cast<i16>(gMystStompHook[2]);
				hook.Offset = this->mAnim != 7 ? 17 : 14;

				CVector pos;
				pos.vx = 0;
				pos.vy = 0;
				pos.vz = 0;
				M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&pos), this, &hook);

				Mysterio_Stomp(&pos);
				SFX_PlayPos(0x8136, &pos, 0);

				// only hurts while Spidey is on the floor level
				if (!this->field_378)
				{
					i32 state = G_MECHLIST_PLAYER->field_E1C;
					if (state != 2 && state != 4)
					{
						this->field_390 = 150;

						SHitInfo info;
						info.field_C.vx = 0;
						info.field_C.vy = 0;
						info.field_C.vz = 0;
						info.field_0 = 6;
						info.field_4 = 9;
						info.field_8 = 25;
						G_MECHLIST_PLAYER->Hit(&info);

						G_CAMERA_LIST->Shake(this->mPos, CAMERASHAKE_BIG);
						this->ShakePad();

						if (!this->field_39C)
						{
							if (Redbook_XAPlay(57, Rnd(2) ? 4 : 5, 120))
							{
								this->field_3A0 = 0;
								this->field_39C = 480;
							}
						}
					}
				}

				this->dumbAssPad++;
			}
			// fall through
		case 2:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 1;
				this->dumbAssPad = 0;
			}
			return;

		default:
			print_if_false(0, "Unknown substate.");
			return;
	}
}

// @NotOk
// Behaviour follows the original (0x45D200), 261 mnemonic diffs left.
// Turns across the arena while the eye lasers fire.
void CMysterio::FireBoobies(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->Neutralize();
			this->field_1F8 = Rnd(2);

			if (this->field_3B8)
				SFX_Stop(this->field_3B8);
			this->field_3B8 = 0;

			// sweep direction
			if (!this->field_1F8)
				this->field_1F8 = -1;

			this->CycleAnim(9, 1);

			i32 speed = Utils_GetValueFromDifficultyLevel(50, 65, 75, 75);
			this->RotateToOptimalAttackAngle(this->field_1F8 * (Rnd(158) + 717), speed);
			this->dumbAssPad++;
			break;
		}

		case 1:
			if (this->field_288 & 1)
			{
				this->field_288 &= ~1;

				i32 speed = this->GetAttackRotSpeed();
				this->RotateToOptimalAttackAngle(-(this->field_1F8 * (Rnd(158) + 432)), speed);
				this->dumbAssPad++;
				this->field_394 = 6;

				if (!this->field_3B8)
					this->field_3B8 = SFX_Play(0x813F, 0x3FFF, 0);

				new CAIProc_StateSwitchSendMessage(this, 17);
			}
			break;

		case 2:
			this->RunTimer(&this->field_394);
			if (!this->field_394)
			{
				// stop when Spidey is out of the beam arc
				CSVector aim;
				aim.vx = 0;
				aim.vy = 0;
				aim.vz = 0;
				Utils_CalcAim(&aim, &this->mPos, &G_MECHLIST_PLAYER->mPos);

				i32 diff = aim.vy - this->mAngles.vy;
				if (diff < -2056)
					diff += 4096;
				else if (diff > 2056)
					diff -= 4096;

				if (diff < 0)
					diff = -diff;

				if (diff > 910)
					goto done;

				this->field_394 = 6;
			}

			if (this->field_288 & 1)
			{
				this->field_288 &= ~1;
				goto done;
			}

			if ((!this->field_32C[8] && !this->field_32C[9]) || this->field_378 != 3)
				goto done;

			{
				// one laser for each eye that is still there
				for (i32 i = 0; i < 2; i++)
				{
					CSoftSpot *pEye = this->field_32C[8 + i];
					if (!pEye)
						continue;

					CSVector angles = pEye->mAngles;
					angles.vx += 420;

					CMysterioLaser *pLaser = reinterpret_cast<CMysterioLaser*>(
							Mem_RecoverPointer(&gMystLaserHandles[i]));
					if (!pLaser)
					{
						pLaser = new CMysterioLaser();
						pLaser->field_4C = 20;
						pLaser->mIndex = i;
						gMystLaserHandles[i] = Mem_MakeHandle(pLaser);
					}

					if (pLaser->SetPos(&pEye->mPos, &angles))
						goto done;
				}
			}
			break;

		default:
			print_if_false(0, "Unknown substate.");
			break;
	}

	return;

done:
	this->field_31C.bothFlags = 1;
	this->dumbAssPad = 0;
}

// @NotOk
// Behaviour follows the original (0x45EF10), 396 mnemonic diffs left.
void CMysterio::AI(void)
{
	this->RunTimer(&this->field_39C);
	this->RunTimer(&this->field_328);

	// the dome spot can only be hit once both eyes are gone
	CSoftSpot *pDome = this->field_32C[10];
	if (pDome)
	{
		if (!this->field_32C[8] && !this->field_32C[9])
		{
			pDome->mCBodyFlags |= 0x10;
			this->field_328 = 666;

			if (!this->field_32C[10]->mRMinor)
			{
				if (!this->field_39C && G_MECHLIST_PLAYER->CanITalkRightNow())
				{
					CPlayer *pPlayer = G_MECHLIST_PLAYER;
					if (Redbook_XAPlay(35, 11, 100))
					{
						this->field_3A0 = 0;
						this->field_39C = 480;
						pPlayer->AttachXA(35, 11);
					}
				}

				this->field_32C[10]->mRMinor = 0x96;

				CMysterioHeadGlow *pGlow = reinterpret_cast<CMysterioHeadGlow*>(this->field_324);
				if (pGlow)
				{
					pGlow->field_A4 = 1;
					pGlow->SetRGB(255, 50, 0);

					for (u32 i = 0; i < pGlow->mNumSections; i++)
					{
						pGlow->mSectionPhase[i] = Rnd(4096);
						pGlow->mSectionSpeed[i] = Rnd(0) + 550;
					}

					if (pGlow->field_B0 && pGlow->field_B4)
					{
						pGlow->field_B0->AngryMode();
						pGlow->field_B4->AngryMode();
					}
					else if (pGlow->field_B8)
					{
						pGlow->field_B8->AngryMode();
					}
				}
			}
		}
		else
		{
			pDome->mCBodyFlags &= 0xFFEF;
		}
	}

	this->DoPhysics(0);

	// first signal: create the three head soft spots
	if (this->mInputFlags & 1)
	{
		if (this->field_3CC)
			this->ThrowSpidey(0);

		this->mInputFlags &= 0xFFFE;
		this->field_218 |= 4;
		this->field_328 = 60;

		for (i32 i = 8; i - 8 < 3; i++)
		{
			print_if_false(i < 11, "Too Many Softspots on Mysterio");
			print_if_false(this->field_32C[i] == 0, "Repeated softspot");

			i32 node = this->field_3AC[i - 8];
			if (!node)
				node = 0xFFFF;

			this->field_32C[i] = new CSoftSpot(this, 130, node, i);
			this->field_358 += 130;
		}

		this->mHealth = 0x2710;
		this->field_31C.bothFlags = 8;
		this->dumbAssPad = 0;
		gMusicPhase = 1;
	}

	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}

	this->CheckOnSpideyLevel();
	this->PlayXAPlease();
	this->RunTimer(&this->field_35C);

	if (!(this->field_218 & 4))
	{
		this->RunTimer(&this->field_38C);
		if (!this->field_38C)
		{
			this->field_218 |= 0x10;
			this->field_38C = ((Rnd(660) - 1320) >> 2) + 1320;
		}
	}

	if (this->field_218 & 0x40)
	{
		if (this->field_3CC)
			this->ThrowSpidey(0);

		this->field_31C.bothFlags = 9;
		this->field_218 &= ~0x40;
		this->dumbAssPad = 0;
	}

	if (this->pMessage)
	{
		for (CMessage *pMsg = this->pMessage; pMsg; pMsg = pMsg->mNext)
		{
			if (!(this->field_31C.bothFlags == 9 && pMsg->field_14 < 11) && pMsg->field_14 == 17)
			{
				if (this->field_3B8)
					SFX_Stop(this->field_3B8);
				this->field_3B8 = 0;
			}

			pMsg->field_10 |= 1;
		}

		this->CleanUpMessages(0, 0);
	}

	switch (this->field_31C.bothFlags)
	{
		case 0:
			if (!(this->field_218 & 1))
			{
				G_CAMERA_LIST->SetMode(static_cast<ECameraMode>(17));

				CCamera *pCamera = G_CAMERA_LIST;
				DoAssert(1, "bad value send to BossCamSpinRate");
				pCamera->field_2A4 = 511;
				G_CAMERA_LIST->SetTripodInterpolation(4, 8, 4);

				gBossRelated = reinterpret_cast<i32>(this);
				this->field_218 |= 1;
			}

			this->field_31C.bothFlags = 8;
			this->dumbAssPad = 0;
			break;

		case 1:
			this->LookMenacing();
			break;
		case 8:
			this->EnterP2();
			break;
		case 7:
			this->SummonAttack();
			break;
		case 9:
			this->DieMyst();
			break;
		case 3:
			this->StompAttack();
			break;
		case 2:
			this->KickAttack();
			break;
		case 6:
			this->FireBoobies();
			break;
		case 5:
			this->SwipeAttack();
			break;
		case 4:
			this->GrabAttack();
			break;
		default:
			print_if_false(0, "Unknown state.");
			break;
	}

	M3d_BuildTransform(this);

	SHook hook;
	hook.Part.vx = 0;
	hook.Part.vy = 0;
	hook.Part.vz = 0;

	CMysterioHeadGlow *pGlow = reinterpret_cast<CMysterioHeadGlow*>(this->field_324);
	if (pGlow)
	{
		hook.Offset = 1;
		hook.Part.vx = 0;
		hook.Part.vy = -11000;
		hook.Part.vz = -2500;
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&pGlow->mPos), this, &hook);
	}

	// keep the soft spots on their body parts
	for (i32 k = 0; k < 11; k++)
	{
		CSoftSpot *pSpot = this->field_32C[k];
		if (!pSpot)
			continue;

		SMystSoftSpotInfo *pInfo = &gMystSoftSpotInfo[k];

		hook.Offset = static_cast<i16>(pInfo->mPart);
		hook.Part.vx = static_cast<i16>(pInfo->mHookX);
		hook.Part.vy = static_cast<i16>(pInfo->mHookY);
		hook.Part.vz = static_cast<i16>(pInfo->mHookZ);
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&pSpot->mPos), this, &hook);
		M3dUtils_GetPartAngles(this, pInfo->mPart, &pSpot->mAngles, 0);

		pSpot->mAngles.vx = static_cast<i16>((pSpot->mAngles.vx + pInfo->mAngleX) & 0xFFF);
		pSpot->mAngles.vy = static_cast<i16>((pSpot->mAngles.vy + pInfo->mAngleY) & 0xFFF);
		pSpot->mAngles.vz = static_cast<i16>((pSpot->mAngles.vz + pInfo->mAngleZ) & 0xFFF);
	}

	CMystFoot *pFoot = reinterpret_cast<CMystFoot*>(Mem_RecoverPointer(&this->field_360));
	if (pFoot)
	{
		hook.Offset = 14;
		hook.Part.vx = 400;
		hook.Part.vy = 2550;
		hook.Part.vz = -1000;
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&pFoot->mPos), this, &hook);
		pFoot->mAngles = this->mAngles;
	}

	pFoot = reinterpret_cast<CMystFoot*>(Mem_RecoverPointer(&this->field_368));
	if (pFoot)
	{
		hook.Offset = 17;
		hook.Part.vx = -400;
		hook.Part.vy = 2550;
		hook.Part.vz = -1000;
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&pFoot->mPos), this, &hook);
		pFoot->mAngles = this->mAngles;
	}
}

void validate_CMysterio(void){
	VALIDATE_SIZE(CMysterio, 0x3D0);

	VALIDATE(CMysterio, field_324, 0x324);
	VALIDATE(CMysterio, field_328, 0x328);
	VALIDATE(CMysterio, field_32C, 0x32C);

	VALIDATE(CMysterio, field_35C, 0x35C);
	VALIDATE(CMysterio, field_370, 0x370);
	VALIDATE(CMysterio, field_390, 0x390);
	VALIDATE(CMysterio, field_394, 0x394);
	VALIDATE(CMysterio, field_3A4, 0x3A4);
	VALIDATE(CMysterio, field_3AC, 0x3AC);
	VALIDATE(CMysterio, field_3BC, 0x3BC);
	VALIDATE(CMysterio, field_3CC, 0x3CC);

	VALIDATE(CMysterio, field_358, 0x358);

	VALIDATE(CMysterio, field_360, 0x360);
	VALIDATE(CMysterio, field_368, 0x368);

	VALIDATE(CMysterio, field_374, 0x374);

	VALIDATE(CMysterio, field_378, 0x378);
	VALIDATE(CMysterio, field_37C, 0x37C);

	VALIDATE(CMysterio, field_388, 0x388);

	VALIDATE(CMysterio, field_38C, 0x38C);
	VALIDATE(CMysterio, field_398, 0x398);

	VALIDATE(CMysterio, field_39C, 0x39C);
	VALIDATE(CMysterio, field_3A0, 0x3A0);

	VALIDATE(CMysterio, field_3A8, 0x3A8);

	VALIDATE(CMysterio, field_3B8, 0x3B8);
}

void validate_CSoftSpot(void){
	VALIDATE_SIZE(CSoftSpot, 0x338);

	VALIDATE(CSoftSpot, field_324, 0x324);
	VALIDATE(CSoftSpot, field_328, 0x328);
	VALIDATE(CSoftSpot, field_32c, 0x32c);
	VALIDATE(CSoftSpot, field_330, 0x330);
}

void validate_CMysterioLaserSpark(void)
{
	VALIDATE_SIZE(CMysterioLaserSpark, 0x60);

	VALIDATE(CMysterioLaserSpark, mGroundY, 0x5C);
}

void validate_CMysterioLaser(void)
{
	VALIDATE(CMysterioLaser, mpRibbon, 0x3C);
	VALIDATE(CMysterioLaser, mAlive, 0x44);
	VALIDATE(CMysterioLaser, mHaveLastHit, 0x50);
	VALIDATE(CMysterioLaser, mLastHit, 0x54);
	VALIDATE(CMysterioLaser, mIndex, 0x60);
	VALIDATE_SIZE(CMysterioLaser, 0x64);

	VALIDATE(CMysterioLaser, field_4C, 0x4C);
}

void validate_CGoldFish(void)
{
	VALIDATE(CGoldFish, mBobAngle, 0xFC);
	VALIDATE(CGoldFish, mOrbitAngle, 0x10C);
	VALIDATE_SIZE(CGoldFish, 0x110);

	VALIDATE(CGoldFish, field_F8, 0xF8);
}

void validate_CMysterioHeadGlow(void)
{
	VALIDATE(CMysterioHeadGlow, mSectionSpeed, 0x5C);
	VALIDATE(CMysterioHeadGlow, mSectionPhase, 0x7C);
	VALIDATE(CMysterioHeadGlow, field_A4, 0xA4);
	VALIDATE(CMysterioHeadGlow, mOwnerHandle, 0xA8);
	VALIDATE(CMysterioHeadGlow, field_B0, 0xB0);
	VALIDATE(CMysterioHeadGlow, field_B8, 0xB8);
	VALIDATE_SIZE(CMysterioHeadGlow, 0xBC);
}

void validate_CMysterioHeadCircle(void)
{
	VALIDATE(CMysterioHeadCircle, mSpinAngle, 0x84);
	VALIDATE_SIZE(CMysterioHeadCircle, 0x90);

	VALIDATE(CMysterioHeadCircle, field_88, 0x88);
	VALIDATE(CMysterioHeadCircle, field_8C, 0x8C);
}

void validate_CFadePalettes(void)
{
	VALIDATE_SIZE(CFadePalettes, 0x460);

	VALIDATE(CFadePalettes, field_3C, 0x3C);
	VALIDATE(CFadePalettes, field_33C, 0x33C);
	VALIDATE(CFadePalettes, field_450, 0x450);
	VALIDATE(CFadePalettes, field_454, 0x454);

	VALIDATE(CFadePalettes, field_458, 0x458);
	VALIDATE(CFadePalettes, field_459, 0x459);
	VALIDATE(CFadePalettes, field_45A, 0x45A);

	VALIDATE(CFadePalettes, field_45B, 0x45B);

	VALIDATE(CFadePalettes, field_45C, 0x45C);
	VALIDATE(CFadePalettes, field_45D, 0x45D);
	VALIDATE(CFadePalettes, field_45E, 0x45E);
	VALIDATE(CFadePalettes, field_45F, 0x45F);
}

void validate_CAngrySpark(void)
{
	VALIDATE_SIZE(CAngrySpark, 0x84);
}

void validate_CDamagedSoftSpotEffect(void)
{
	VALIDATE_SIZE(CDamagedSoftSpotEffect, 0x4C);

	VALIDATE(CDamagedSoftSpotEffect, field_3C, 0x3C);
	VALIDATE(CDamagedSoftSpotEffect, field_44, 0x44);
	VALIDATE(CDamagedSoftSpotEffect, field_48, 0x48);
}
