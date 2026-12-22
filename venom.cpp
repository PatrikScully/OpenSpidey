#include "venom.h"
#include "validate.h"
#include "mem.h"
#include "utils.h"
#include "ps2lowsfx.h"
#include "trig.h"
#include "web.h"
#include "spool.h"
#include "panel.h"
#include "trig.h"
#include "camera.h"
#include "ps2funcs.h"
#include "my_assert.h"
#include "PCGfx.h"
#include "SpideyDX.h"
#include "m3dinit.h"
#include "spidey.h"
#include "ai.h"
#include "effects.h"
#include "physics.h"
#include "ps2redbook.h"
#include "bit2.h"
#include "m3dutils.h"
#include "m3dcolij.h"
#include "m3dzone.h"
#include "ps2m3d.h"
#include "switch.h"
#include "message.h"



// The ten chase-bar textures. Venom_RelocatableModuleClear (0x4E7D50) zeroes
// exactly ten dwords from 0x6B4EE4 ("mov ecx,0Ah; xor eax,eax; mov
// edi,6B4EE4h; rep stosd") and Venom_DisplayProgressBar (0x4E7E10) copies the
// same ten dwords out of that address into its stack scratch. File local, no
// other .cpp touches it.
#define LEN_VENOM_TEXS 10
#ifndef SPIDEY_STANDALONE
EXPORT Texture* gVenomTexs[LEN_VENOM_TEXS];
#else
extern Texture* gVenomTexs[LEN_VENOM_TEXS];
#endif
//#define G_VENOM_TEXS (gVenomTexs)
#define G_VENOM_TEXS (reinterpret_cast<Texture**>(0x006B4EE4))

// @Ok
// @Matching
CVenom::~CVenom(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	Panel_DestroyHealthBar();
	this->KillAllCommandBlocks();

	if (Trig_GetLevelID() == 1281)
	{
		Panel_DestroyCompass();
	}

	delete this->field_434;
	delete this->field_428;
	delete this->field_398;
	delete this->field_3E4;
	delete this->field_334;

	if (this->field_390)
	{
		Mem_Delete(this->field_390);
	}
}

// @Ok
// @Matching
void CVenom::ExitWaitState(u32 a2, u32 a3)
{
	this->field_3B4 = 0;
	if (this->field_31C.bothFlags == 1)
	{
		this->field_3B0 = a2;
		if (a2 == 4)
		{
			this->field_3B4 = a3;
		}
	}
}

// @Ok
// @Matching
void CVenom::EnterWaitState(void)
{
	this->field_3B4 = 0;
	if (this->field_31C.bothFlags != 1)
	{
		this->field_31C.bothFlags = 1;
		this->dumbAssPad = 0;
	}
}

// @Ok
// Verified against IDA decompile of 0x4E8990 (??0CVenomHitSpark@@QAE@PBVCVector@@@Z). Same body
// shape as CCarnageHitSpark::CCarnageHitSpark (carnage.cpp, also @Ok): camera-facing normal via
// gte_ldopv1/gte_ldopv2/gte_op0, tangent via gte_ldlvl/gte_sqr0, M3dMaths_SquareRoot0 normalize,
// then three rcossin_tbl-scaled offset vectors (mVel, mPos, mPosD +-mPosC, mPosB); texture/tint/
// type constants at the end (SetTexture(0x877E63C8), SetTint(0xFF,0x80,0), mType=30) all match
// field-for-field, offsets line up with the class layout (VALIDATE_SIZE 0x84, same as
// CCarnageHitSpark). Residue is register-scheduling noise through the long vector-math chain,
// no structural mismatch found. Functional-only bar per session override, not independently
// re-diffed byte-for-byte here.
CVenomHitSpark::CVenomHitSpark(const CVector *pVec)
{
	this->mPosC = *pVec;

	CVector v41;
	v41.vx = 0;
	v41.vy = -4096;
	v41.vz = 0;

	CVector v40;

	v40.vx = G_MIKE_CAMERA[0].Position.vx - (this->mPosC.vx >> 12);
	v40.vy = G_MIKE_CAMERA[0].Position.vy - (this->mPosC.vy >> 12);
	v40.vz = G_MIKE_CAMERA[0].Position.vz - (this->mPosC.vz >> 12);

	gte_ldopv1(reinterpret_cast<VECTOR*>(&v41));
	gte_ldopv2(reinterpret_cast<VECTOR*>(&v40));
	gte_op0();

	gte_stlvnl(reinterpret_cast<VECTOR*>(&v40));

	CVector v39;
	v39.vx = v40.vx >> 8;
	v39.vy = v40.vy >> 8;
	v39.vz = v40.vz >> 8;

	gte_ldlvl(reinterpret_cast<VECTOR*>(&v39));
	gte_sqr0();
	gte_stlvnl(reinterpret_cast<VECTOR*>(&v39));

	i32 v8 = M3dMaths_SquareRoot0(v39.vx + v39.vy + v39.vz);
	v40.vx = 16 * (v40.vx / v8);
	v40.vy = 16 * (v40.vy / v8);
	v40.vz = 16 * (v40.vz / v8);


	i32 v9 = Rnd(4096);
	i32 v10 = Rnd(30);
	i32 v11 = (4 * v9) & 0x3FFC;

	i32 v12 = ((v10 + 5) * G_RCOSSIN_TBL[v11].cos) >> 12;
	i32 v22 = ((v10 + 5) * G_RCOSSIN_TBL[v11].sin) >> 12;

	this->mVel = (v12 * v41) + (v22 * v40);

	i32 v13 = Rnd(50) + 50;
	i32 v14 = (v13 * G_RCOSSIN_TBL[v11].cos) >> 12;
	i32 v20 = (v13 * G_RCOSSIN_TBL[v11].sin) >> 12;

	CVector v33 = (v14 * v41) + (v20 * v40);

	i32 v15 = (4 * (v9 + 1024)) & 0x3FFC;

	i32 v18 = (10 * G_RCOSSIN_TBL[v15].sin) >> 12;
	i32 v19 = (10 * G_RCOSSIN_TBL[v15].cos) >> 12;

	CVector v30 = (v19 * v41) + (v18 * v40);

	this->mPos = this->mPosC + v33;

	if (Rnd(2))
	{
		this->mPosD = this->mPosC + v30;
	}
	else
	{
		this->mPosD = this->mPosC - v30;
	}

	this->mPosB = this->mPosD + v33;


	this->SetTexture(0x877E63C8);
	this->SetSemiTransparent();
	this->SetTint(0xFF, 0x80u, 0);
	this->mType = 30;
}

// @Ok
// @Matching
// @Note: COMDAT should merge this with CarnageHitSpark::Move
void CVenomHitSpark::Move(void)
{
	this->mPos.vx += this->mVel.vx;
	this->mPos.vy += this->mVel.vy;
	this->mPos.vz += this->mVel.vz;

	this->mPosB.vx += this->mVel.vx;
	this->mPosB.vy += this->mVel.vy;
	this->mPosB.vz += this->mVel.vz;

	this->mPosC.vx += this->mVel.vx;
	this->mPosC.vy += this->mVel.vy;
	this->mPosC.vz += this->mVel.vz;

	this->mPosD.vx += this->mVel.vx;
	this->mPosD.vy += this->mVel.vy;
	this->mPosD.vz += this->mVel.vz;

	if (++this->mAge > 0)
		Bit_ReduceRGB(&this->mTint, 30);

	if ((this->mTint & 0xFFFFFF) == 0)
		this->Die();
}

// @Ok
// @Matching
CVenomHitSpark::~CVenomHitSpark(void)
{
}


// @Ok
// @Matching
void CVenom::CreateCombatImpactEffect(CVector *a2,i32)
{
	for (i32 i = 0; i < 16; i++)
	{
		new CVenomHitSpark(a2);
	}
}

// Screen Y-offset added to several HUD bar draws. Same address panel.cpp
// already names gPanelScreenY (0x60F76C); duplicated here file-locally per
// repo convention (CLAUDE.md: static address globals may be duplicated
// across files).
static i32 * const gPanelScreenY = (i32*)0x0060F76C;

// @Bogus
// Not a separate function in the original (sub_4E7E10 repeats this whole
// sequence inline 5 times); factored out here purely for readability, one
// draw of a screen-space textured quad for the Venom chase bar. Common
// tail shared by all 5 draw call sites in Venom_DisplayProgressBar below:
// alloc a POLY_FT4 from renderTex, size/UV it against sizeTex (usually the
// same texture as renderTex; the animated-frame loop is the one exception,
// see the comment there), bind renderTex's clut, then draw the resulting
// quad scaled from native to screen resolution. `tag` is the original's
// trailing PCGfx_DrawQPoly2D float argument (1.0/2.0/3.0/4.0 per call
// site in the disassembly; meaning unknown, reproduced as-is).
static void Venom_DrawBarPiece(Texture *renderTex, Texture *sizeTex, i32 x, i32 y, i32 w, i32 h, f32 tag)
{
	POLY_FT4 *poly = reinterpret_cast<POLY_FT4*>(Panel_DrawTexturedPoly(renderTex, 0));
	Panel_SetStretchedScreenCoords(x, y, poly, sizeTex, w, h);
	PCGfx_UseTexture(renderTex->clut, DCGfx_BlendingMode_1);

	f32 scaleX = G_GAME_RESOLUTION_X / static_cast<f32>(G_XRES);
	f32 scaleY = G_GAME_RESOLUTION_Y / static_cast<f32>(G_YRES);
	u32 color = 0xFF000000u | (static_cast<u32>(poly->r0) << 16) | (static_cast<u32>(poly->g0) << 8) | poly->b0;

	PCGfx_DrawQPoly2D(
		poly->x0 * scaleX, poly->y0 * scaleY, 0.0f, 0.0f, color,
		poly->x1 * scaleX, poly->y1 * scaleY, 1.0f, 0.0f, color,
		poly->x2 * scaleX, poly->y2 * scaleY, 0.0f, 1.0f, color,
		poly->x3 * scaleX, poly->y3 * scaleY, 1.0f, 1.0f, color,
		tag);
}

// @Ok
// Translated from IDA decompile+disasm of sub_4E7E10 (0x4E7E10, 2935 bytes), the Venom "chase"
// HUD bar. Confirmed against the disassembly, not just Hex-Rays output.
//
// Real signature: the original takes ZERO parameters (does not match this stub's declared
// `(const u32*, u32*)`, which comes from the Mac build's prototype/how it's stored in
// reloc_mod::field_C - a generic callback slot cast at each use site). Left the C++ signature
// as-is (matches venom.h/reloc_mod usage); the body ignores both parameters, matching the real
// function.
//
// Globals confirmed by nearest-neighbor audit against idb_globals.txt: dword_54D474 =
// DifficultyLevel, dword_5FAE98 = G_POST_WATER_EFFECT, dword_568158/dword_568154 =
// gGameResolutionY/gGameResolutionX, dword_628614/dword_61B5FC = Yres/Xres (matches the existing
// gGameResolutionX/Y over Xres/Yres screen-scale idiom already used in chopper.cpp), dword_60F76C
// = the same screen Y-offset panel.cpp already names gPanelScreenY, dword_6A9038 = MechList
// (G_MECHLIST in ob.h; used here as the player position, per idb_globals.txt and the existing
// comment in panel.cpp/chopper.cpp/hostage.cpp about this address).
//
// unk_6B4EE4 (10 dwords, zeroed by Venom_RelocatableModuleClear, same size/pattern as G_VENOM_TEXS)
// is very likely the real fixed address of G_VENOM_TEXS, but this function is not being hooked (no
// patch_*() added), so there is no runtime hazard in just using the existing repo array directly
// instead of binding a new fixed-address alias - same conceptual data either way.
//
// dword_6B4DA8 (a scratch texture-pointer slot) is written and read ONLY inside this one function
// (verified via xrefs_to in IDA: all 9 references are inside 0x4E7E10), so it is implemented as a
// local instead of a new persistent global.
//
// The dword_559E48..dword_559E94 block (20 dwords, 5 groups of 4) is a small per-draw-call
// screen-position/size nudge table. Read its actual bytes straight out of the binary via IDA
// (get_bytes at 0x559E48, 80 bytes) instead of guessing: {-1,-5,0,0, 1,-5,0,0, 0,-7,0,0, 0,-5,0,0,
// 0,-5,0,0} (int32 each). Folded directly into the arithmetic below as the confirmed literal
// results (e.g. "446 - barLen" for the Spidey icon's sliding X) rather than kept as an unnamed
// global array, since we now have their real values, not a guess.
//
// The texture-name table at 0x559D08 (10 x 32-byte slots, walked by the original's texture-load
// loop) was also read directly from the binary (get_bytes): "VenomChase_Bar_01".."_06",
// "VenomChase_Bar_LeftEnd", "VenomChase_Bar_RightEnd", "Spidey_Chase", "Venom_Chase" - the same
// order as G_VENOM_TEXS's 10 slots (confirmed by Venom_RelocatableModuleClear zeroing all 10).
//
// Logic: find the venom baddy (FindBaddyOfType(313)) and the player (MechList); if either is
// missing, do nothing (matches the original's early-return). Otherwise: XZ distance from player to
// venom, clamped to a per-difficulty max (hard=7500, easy/normal=9000, other=6000, exact original
// if/else-if chain reproduced even though the difficulty==0 and ==1 cases both land on 9000),
// scaled to a 0..307 bar length. If G_POST_WATER_EFFECT is off, advance the venom's chase-bar
// animation accumulator (field_32C += field_80, CBody's existing per-frame delta field) - nothing
// in this function reads field_32C back, so whatever advances field_328 from it is elsewhere, not
// yet decompiled. Then draw, in original order: the Spidey icon (always, slides along the bar via
// barLen), the Venom icon (only if its texture loaded, fixed position), 19 repeated chase-bar frame
// segments 18px apart (confirmed from the disassembly: every iteration allocates its POLY_FT4 from
// texs[0] and binds texs[0]'s clut, but sizes/UVs it against texs[field_328] - texs[0] is reused as
// the shared texture page/clut for what is presumably one shared texture atlas, while field_328
// only selects which sub-rect of it to show; reproduced literally, not "fixed" to use texs[field_328]
// throughout), then the left and right end caps.
void Venom_DisplayProgressBar(const u32*, u32*)
{
	static const char* const kBarTexNames[LEN_VENOM_TEXS] =
	{
		"VenomChase_Bar_01", "VenomChase_Bar_02", "VenomChase_Bar_03",
		"VenomChase_Bar_04", "VenomChase_Bar_05", "VenomChase_Bar_06",
		"VenomChase_Bar_LeftEnd", "VenomChase_Bar_RightEnd",
		"Spidey_Chase", "Venom_Chase",
	};

	// Local copy of G_VENOM_TEXS; any missing entry is loaded here but (matching the original) not
	// written back to G_VENOM_TEXS itself.
	Texture *texs[LEN_VENOM_TEXS];
	i32 i;
	for (i = 0; i < LEN_VENOM_TEXS; i++)
	{
		texs[i] = G_VENOM_TEXS[i];
		if (!texs[i])
			texs[i] = Spool_FindTextureEntry(const_cast<char*>(kBarTexNames[i]));
		print_if_false(texs[i] != 0, "No texture");
	}

	CVenom *pVenom = reinterpret_cast<CVenom*>(FindBaddyOfType(313));
	if (!G_MECHLIST_PLAYER || !pVenom)
		return;

	i32 dist = Utils_XZDist(&G_MECHLIST_PLAYER->mPos, &pVenom->mPos);

	i32 maxDist;
	if (DifficultyLevel == 2)
		maxDist = 7500;
	else if (DifficultyLevel == 1)
		maxDist = 9000;
	else if (DifficultyLevel == 0)
		maxDist = 9000;
	else
		maxDist = 6000;

	if (dist > maxDist)
		dist = maxDist;

	i32 barLen = 307 * dist / maxDist;

	if (!G_POST_WATER_EFFECT)
		pVenom->field_32C += pVenom->field_80;

	// Spidey icon: slides toward Venom's fixed icon as the distance closes.
	Venom_DrawBarPiece(texs[8], texs[8], 446 - barLen, *gPanelScreenY + 11, 20, 26, 1.0f);

	// Venom icon: fixed position, only drawn if its texture actually loaded.
	if (texs[9])
		Venom_DrawBarPiece(texs[9], texs[9], 446, *gPanelScreenY + 11, 20, 26, 2.0f);

	// 19 chase-bar frame segments, 18px apart, spanning the bar's 342px width.
	for (i = 0; i < 342; i += 18)
		Venom_DrawBarPiece(texs[0], texs[pVenom->field_328], i + 138, *gPanelScreenY + 21, 12, 10, 4.0f);

	// Left/right end caps.
	Venom_DrawBarPiece(texs[6], texs[6], 132, *gPanelScreenY + 23, 4, 8, 3.0f);
	Venom_DrawBarPiece(texs[7], texs[7], 481, *gPanelScreenY + 23, 4, 8, 3.0f);
}

// @Ok
// @Matching
void Venom_RelocatableModuleClear(void)
{
	CItem *pSearch = G_BADDY_LIST;

	while (pSearch)
	{
		CItem *pNext = pSearch->mNextItem;

		if (pSearch->mType == 313)
			delete pSearch;

		pSearch = pNext;
	}

	for (i32 i = 0; i < LEN_VENOM_TEXS; i++)
	{
		G_VENOM_TEXS[i] = 0;
	}
}

// @Ok
// @Matching
void Venom_RelocatableModuleInit(reloc_mod *pMod)
{
	pMod->mClearFunc = Venom_RelocatableModuleClear;
	pMod->field_C[0] = Venom_CreateVenom;
	pMod->field_C[1] = Venom_DisplayProgressBar;
}

// @Ok
INLINE i32* CVenom::GetNewCommandBlock(u32 a1)
{
	i32* res = static_cast<i32*>(DCMem_New(4 * a1, 0, 1, 0, 1));
	res[a1 - 1] = 0;

	if (!this->field_35C)
	{
		this->field_35C = res;
	}
	else
	{
		i32* it = this->field_35C;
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
// @Matching
// Node type 1002 (ID_SWITCH_TO) with subtype 4 marks a "go to switch" node. For each
// one found, walk its link chain to the final target node, find the position, then
// find the nearest CSwitch (mType 407) in G_CONTROL_BADDY_LIST to that position.
void CVenom::ResolveSwitchNodes(void)
{
	this->field_3CC = 0;

	for (i32 i = 1; i < NumNodes; i++)
	{
		i16 *node = G_OFFSETLIST[i];

		if (node[0] == 1002 && node[1] == 4)
		{
			print_if_false(this->field_3CC < 4, "More than 4 ID_SWITCH_TO nodes found");

			i32 linkIndex = i;
			this->field_3BC[this->field_3CC] = linkIndex;

			u16 *links = Trig_GetLinksPointer(linkIndex);

			if (links[0] != 0)
			{
				do
				{
					print_if_false(links[0] == 1, "More than 1 linked node for GointToSwitches path");
					linkIndex = links[1];
					links = Trig_GetLinksPointer(linkIndex);
				} while (links[0] != 0);
			}

			CVector v3;
			v3.vx = 0;
			v3.vy = 0;
			v3.vz = 0;
			Trig_GetPosition(&v3, linkIndex);

			u32 bestDist = 0xFFFFFFFF;

			for (CItem *cur = G_CONTROL_BADDY_LIST; cur; cur = reinterpret_cast<CItem*>(cur->mNextItem))
			{
				if (cur->mType == 407)
				{
					u32 dist = Utils_Dist(v3, cur->mPos);

					if (dist < bestDist)
					{
						bestDist = dist;
						this->field_3D0[this->field_3CC] = cur;
					}
				}
			}

			print_if_false(bestDist < 0xFFFFFFFF, "No switch found");

			this->field_3CC++;
		}
	}

	this->field_3B8 = (1 << this->field_3CC) - 1;
}

EXPORT SLight M3d_VenomLight =
{
	{ { -2430, -2228, -2430 }, { 2509, -2896, 1447 }, { -648, -3711, -1607 } },
	0,
	{ { 3200, 1040, 2048 }, { 2720, 1600, 1920 }, { 2400, 2560, 2048 } },
	0,
	{ 1200, 1200, 960 }
};

// duplicate of the byte right before gWhatIf (0x60CFC4, ob.cpp). Name from
// baddy.cpp's gSubmarinerDieRelated. Tentative, static per file per repo convention.
static u8 * const gSubmarinerDieRelated = (u8*)0x60CFC4;

// @Ok
// @Matching
// The vector zeroing at the start comes from the CVector members.
CVenom::CVenom(i32 *a2, i32)
{
	i16 *pos = this->SquirtPos(reinterpret_cast<i16*>(a2));
	i16 *angles = this->SquirtAngles(pos);

	this->field_454 = 0xFF;
	this->mRGB = 0xFFFFFF;
	this->field_33D = 1;

	u32 levelId = Trig_GetLevelID();

	switch (levelId)
	{
		case 0x9904:
		case 0x601:
		case 0x602:
		case 0x501:
		case 0x503:
		case 0x504:
		case 0x505:
		case 0x506:
			this->mCBodyFlags &= ~0x10;
			this->mRMinor = 0;
			this->InitItem("venom2");
			break;

		default:
			this->mRMinor = 0xC0;
			this->InitItem("venom");
			break;
	}

	this->mType = 313;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->mFlags |= 0x480;

	this->mpLight = &M3d_VenomLight;
	this->field_21E = 100;
	this->field_31C.bothFlags = 1;
	this->dumbAssPad = 0;

	i32 groundY = Utils_GetGroundHeight(&this->mPos, 0, 0x1000, 0);
	if (groundY != -1)
	{
		this->mPos.vy = groundY - (this->field_21E << 12);
	}

	this->OutlineOn();
	this->OutlineOff();

	switch (levelId)
	{
		case 0x603:
		{
			this->mHealth = 0x258;
			this->field_460 = 0xF0;
			this->field_464 = 0x2D0;

			i32 v603 = (G_DIFFICULTY_LEVEL == 1 || G_DIFFICULTY_LEVEL == 0) ? 0x3C : 0x14;
			this->mFlags |= 0x41;
			this->field_39C = v603;
			this->field_45C = 0;
			this->dumbAssPad = 1;
			break;
		}

		case 0x604:
		case 0x601:
		case 0x602:
		case 0x501:
		case 0x502:
		case 0x503:
		case 0x504:
		case 0x505:
		case 0x506:
			this->field_31C.bothFlags = 0x4000;
			this->dumbAssPad = 0;
			this->field_358 = angles;

			if (levelId == 0x501)
			{
				this->field_218 |= 0x8000;
			}
			else if (levelId == 0x502)
			{
				this->mHealth = 0x258;
				this->field_460 = 0x78;
				this->field_464 = 0x168;

				this->field_39C = (G_DIFFICULTY_LEVEL == 1 || G_DIFFICULTY_LEVEL == 0) ? 0x3C : 0x14;
				Panel_CreateHealthBar(this, 313);
			}
			else if (levelId == 0x604)
			{
				this->mHealth = 0x258;
				this->field_460 = 0xF0;
				this->field_464 = 0x2D0;

				this->field_39C = (G_DIFFICULTY_LEVEL == 1 || G_DIFFICULTY_LEVEL == 0) ? 0x46 : 0x32;
				this->field_33C = 1;
				Panel_CreateHealthBar(this, 313);
				this->ResolveSwitchNodes();
			}
			break;
	}

	if (*gSubmarinerDieRelated)
	{
		print_if_false(0, "Error");
	}
}

// @Ok
void Venom_CreateVenom(const unsigned int *stack, unsigned int *result) {
	int* v2 = reinterpret_cast<int*>(*stack);
	int v3 = static_cast<int>(stack[1]);

#ifdef SPIDEY_STANDALONE
	// l5a6 has a Venom node (158) behind an env trigger, but its trigger
	// file never spools a Venom model. The original then uses region 255.
	if (Spool_FindRegion("venom") < 0 && Spool_FindRegion("venom2") < 0)
	{
		*result = 0;
		return;
	}
#endif

	*result = reinterpret_cast<unsigned int>(new CVenom(v2, v3));
}

// @Ok
void CVenom::Shouldnt_DoPhysics_Be_Virtual(void)
{
	this->DoPhysics();
}

// @Ok
// @AlmostMatching: 18 mnemonic diffs in two small reordering clusters (G_MECHLIST address
// computation order in the field_218&4 case; mAngAcc.vy read timing in the angular velocity
// decay step). Everything else, including all three aim branches and the physics integration
// loop, matches exactly. 15 hypotheses tried, see
// ~/Documents/spidey-work/wt/CVenom_DoPhysics.attempts.md.
void CVenom::DoPhysics(void)
{
	if (!this->field_34D)
	{
		i32 flags = this->field_218;

		if (flags & 1)
		{
			if ((this->mAnim != 5 && this->mAnim != 4) || this->mAnimFinished)
			{
				this->RunAnim(5, 0, -1);
			}

			CSVector aimAngles;
			aimAngles.vx = 0;
			aimAngles.vy = 0;
			aimAngles.vz = 0;
			Utils_CalcAim(&aimAngles, &this->mPos, &this->field_240);

			i32 savedVx = aimAngles.vx;
			aimAngles.vx = 0;
			Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, aimAngles, 10);
			aimAngles.vx = savedVx;

			i32 velY = this->mAngVel.vy;
			i32 signMask = velY >> 31;
			i32 absVelY = (signMask ^ velY) - signMask;

			i32 mag;
			if (absVelY >= 0x40)
			{
				mag = 0;
			}
			else
			{
				mag = (0x40 - absVelY) << 6;
			}
			mag = (static_cast<u32>(mag) * 14) >> 12;

			Utils_GetVecFromMagDir(&this->mVel, mag, &aimAngles);
		}
		else if (flags & 2)
		{
			CSVector aimAngles;
			aimAngles.vx = 0;
			aimAngles.vy = 0;
			aimAngles.vz = 0;
			Utils_CalcAim(&aimAngles, &this->mPos, reinterpret_cast<CVector*>(&this->field_3A0));

			aimAngles.vx = 0;
			Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, aimAngles, 8);
		}
		else if (flags & 4)
		{
			CSVector aimAngles;
			aimAngles.vx = 0;
			aimAngles.vy = 0;
			aimAngles.vz = 0;
			Utils_CalcAim(&aimAngles, &this->mPos, &G_MECHLIST->mPos);

			aimAngles.vx = 0;
			Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, aimAngles, 8);
		}
		else
		{
			this->mAngVel.vx = 0;
			this->mAngVel.vy = 0;
			this->mAngVel.vz = 0;
			this->mAngAcc.vx = 0;
			this->mAngAcc.vy = 0;
			this->mAngAcc.vz = 0;
		}
	}

	this->mAngVel.vx += this->mAngAcc.vx;
	this->mAngVel.vx -= this->mAngVel.vx >> 2;
	this->mAngVel.vy += this->mAngAcc.vy;
	this->mAngVel.vy -= this->mAngVel.vy >> 2;

	this->mAngVel.KillSmall();

	for (i32 i = 0; i < this->field_80; i++)
	{
		this->mPos += this->mVel;
		this->mAngles += this->mAngVel;
	}

	this->mAngles.Mask();
}

// @Ok
void CVenomWrap::Die(void)
{
	CBit::Die();
}

// Hook list of the wrap on Spidey, filled by the constructor. 9 SHook entries
// in the exe's bss, no other function reads it. Tentative name.
static SHook * const gVenomWrapHooks = (SHook*)0x006B4DD0;

// @NotOk
// Behaviour follows the original (0x4E8D90). 4 mnemonic diffs left, only the
// order of the pHooks load around the hook stores.
CVenomWrap::CVenomWrap(CSuper* pSuper, SHook* pHooks)
{
	print_if_false(pSuper != 0, "NULL pSuper sent to CVenomWrap");

	this->field_3C = Mem_MakeHandle(pSuper);

	gVenomWrapHooks[0].Part.vx = 0;
	gVenomWrapHooks[0].Part.vy = -350;
	gVenomWrapHooks[0].Part.vz = 0;
	gVenomWrapHooks[0].Offset = 7;
	gVenomWrapHooks[1].Offset = 9;
	gVenomWrapHooks[2].Offset = 11;
	gVenomWrapHooks[3].Offset = 4;
	gVenomWrapHooks[4].Offset = 0;
	gVenomWrapHooks[5].Offset = 13;
	gVenomWrapHooks[6].Offset = 6;
	gVenomWrapHooks[7].Offset = 17;
	gVenomWrapHooks[8].Offset = 14;

	// the original leaves mpHooks unset for a caller list, the only caller
	// passes 0
	if (!pHooks)
		this->mpHooks = gVenomWrapHooks;

	this->mpQuads[0] = new CQuadBit();
	this->mpQuads[0]->mProtected = 1;
	this->mpQuads[0]->SetTexture("venom_bit02a");

	this->mpQuads[1] = new CQuadBit();
	this->mpQuads[1]->mProtected = 1;
	this->mpQuads[1]->SetTexture("venom_bit02b");

	this->mpQuads[2] = new CQuadBit();
	this->mpQuads[2]->mProtected = 1;
	this->mpQuads[2]->SetTexture("venom_bit02c");

	this->mpQuads[3] = new CQuadBit();
	this->mpQuads[3]->mProtected = 1;
	this->mpQuads[3]->SetTexture("venom_bit02d");

	this->Move();
}

// @Ok
// @Matching
CVenomWrap::~CVenomWrap(void)
{
	delete this->mpQuads[0];
	delete this->mpQuads[1];
	delete this->mpQuads[2];
	delete this->mpQuads[3];
}

// @NotOk
// Behaviour follows the original (0x4E9010). 252 mnemonic diffs left, register
// choice and one 4 byte smaller stack frame.
// Lays a ring of quads over 9 points of the body, pushed 30 units towards the
// camera. mRadius grows 40 a frame until the wrap is closed.
void CVenomWrap::Move(void)
{
	CSuper* pSuper = reinterpret_cast<CSuper*>(Mem_RecoverPointer(&this->field_3C));

	if (!pSuper)
	{
		this->Die();
		return;
	}

	CVector toCamera;
	toCamera.vx = (G_MIKE_CAMERA[0].Position.vx << 12) - pSuper->mPos.vx;
	toCamera.vy = (G_MIKE_CAMERA[0].Position.vy << 12) - pSuper->mPos.vy;
	toCamera.vz = (G_MIKE_CAMERA[0].Position.vz << 12) - pSuper->mPos.vz;

	i32 len = toCamera.Length();
	if (len)
	{
		toCamera.vx = 30 * (toCamera.vx / len);
		toCamera.vy = 30 * (toCamera.vy / len);
		toCamera.vz = 30 * (toCamera.vz / len);
	}
	else
	{
		toCamera.vx = 0;
		toCamera.vy = 0;
		toCamera.vz = 0;
	}

	CVector pts[9];

	for (i32 i = 0; i < 9; i++)
	{
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&pts[i]), pSuper, &this->mpHooks[i]);
		pts[i].vx += toCamera.vx;
		pts[i].vy += toCamera.vy;
		pts[i].vz += toCamera.vz;
	}

	this->mRadius += 40;

	if (this->mRadius >= 256)
	{
		this->mpQuads[0]->SetCorners(pts[0], pts[1], pts[3], pts[4]);
		this->mpQuads[1]->SetCorners(pts[1], pts[2], pts[4], pts[5]);
		this->mpQuads[2]->SetCorners(pts[3], pts[4], pts[6], pts[7]);
		this->mpQuads[3]->SetCorners(pts[4], pts[5], pts[7], pts[8]);
		return;
	}

	CVector a = pts[0] + ((this->mRadius * (pts[3] - pts[0])) >> 8);
	CVector b = pts[1] + ((this->mRadius * (pts[4] - pts[1])) >> 8);
	CVector c = pts[2] + ((this->mRadius * (pts[5] - pts[2])) >> 8);

	this->mpQuads[0]->SetCorners(pts[0], pts[1], a, b);
	this->mpQuads[1]->SetCorners(pts[1], pts[2], b, c);

	a = pts[6] + ((this->mRadius * (pts[3] - pts[6])) >> 8);
	b = pts[7] + ((this->mRadius * (pts[4] - pts[7])) >> 8);
	c = pts[8] + ((this->mRadius * (pts[5] - pts[8])) >> 8);

	this->mpQuads[2]->SetCorners(a, b, pts[6], pts[7]);
	this->mpQuads[3]->SetCorners(b, c, pts[7], pts[8]);
}

// @Ok
// @Matching
INLINE i32* CVenom::KillCommandBlock(i32* a1)
{
	i32* res = reinterpret_cast<i32*>(a1[a1[1]-1]);

	if (this->field_35C == a1)
	{
		this->field_35C = res;
	}
	else
	{
		i32* it = this->field_35C;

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
INLINE void CVenom::KillAllCommandBlocks(void)
{
	for (i32* cur = this->field_35C; cur; cur = this->KillCommandBlock(cur))
		;
	this->field_35C = 0;
}

// @Ok
unsigned char CVenom::TugImpulse(CVector *a2, CVector *a3, CVector *a4)
{
	if (a4)
	{
		Mem_Delete(a4);
	}
	this->field_218 |= 0x200;

	return 0;
}

// Rest pose of the stretch attack, also applied before touching the joints.
// Tentative name.
static i16 * const gVenomStretchPose = (i16*)0x0055A3B4;

// @Ok
// inlined into CVenom::AI on PC
INLINE CVenomElectrified::CVenomElectrified(CSuper* pSuper)
{
	print_if_false(pSuper != 0, "NULL pSuper sent to CVenomWrap");
	print_if_false((pSuper->mType == 313), "Non venom sent to CVenomElectrified");

	this->field_3C = Mem_MakeHandle(pSuper);
}

// @Ok
// @Matching
CVenomElectrified::~CVenomElectrified(void)
{
}

// Skin goo vertex list and parameters of Venom's electric sparks, read only by
// CVenomElectrified::Move. Tentative names.
static SSkinGooSource2 * const gVenomElectricGooSource = (SSkinGooSource2*)0x00559E98;
static SSkinGooParams * const gVenomElectricGooParams = (SSkinGooParams*)0x0055A3A8;

// @Ok
// @Matching
void CVenomElectrified::Move(void)
{
	CSuper* pSuper = reinterpret_cast<CSuper*>(Mem_RecoverPointer(&this->field_3C));

	if (!pSuper)
	{
		this->Die();
		return;
	}

	if (++this->field_44 > 0)
	{
		new CSkinGoo(pSuper, gVenomElectricGooSource, 19, gVenomElectricGooParams);
		this->field_44 = 0;
	}
}

// Real address 0x6B4E58: confirmed via IDA disasm of the inlined body in CVenom_AI (0x4EC040,
// around 0x4EC135-0x4EC178, a "play footstep on this anim frame, once per frame" check). Not in
// the maintainer's IDB globals list yet. Tentative name, address is confirmed by evidence above.
static i32 * const gVenomFootstepRelated = (i32*)0x6B4E58;

// @Ok
// Verified against IDA decompile+disasm of the inlined body in CVenom_AI (0x4EC040, around
// 0x4EC135-0x4EC178): Rnd(4)+245 re-rolled in a loop until it differs from gVenomFootstepRelated,
// stored back, then SFX_PlayPos(i|0x8000, &this->mPos, 0). CVenom_AI itself is not decompiled in
// this file yet (separate, much larger function), this only validates PlayNextFootstepSFX's own
// body, which the original also compiles as a real out-of-line function on the Mac build
// (PlayNextFootstepSFX__6CVenomFv, 100 bytes, per prototypes.json).
void CVenom::PlayNextFootstepSFX(void)
{
	i32 i;
	for (i = Rnd(4) + 245; i == *gVenomFootstepRelated; i = Rnd(4) + 245)
		;

	*gVenomFootstepRelated = i;
	SFX_PlayPos(i | 0x8000, &this->mPos, 0);
}

// @Ok
// Verified against IDA decompile+disasm of the inlined body in CVenom::ScanNodesForJumpTarget
// (0x4ECC60, around 0x4ECCDB-0x4ECD07): Trig_GetPosition into a zeroed CVector, then
// Utils_GetGroundHeight(pVector, 0, 0x2000, 0); on success (result != -1) it writes
// result - (this->field_21E << 12) into pVector->vy and returns 1, otherwise leaves the vector
// alone and returns 0. field_21E is CBaddy's i16 at 0x21E (baddy.h), matches the disasm's
// *(__int16*)(this+542)<<12. ScanNodesForJumpTarget itself is not decompiled in this file yet
// (separate function), this only validates GetTargetPosFromNode's own body, which the original
// also compiles as a real out-of-line function on the Mac build (124 bytes per prototypes.json).
INLINE i32 CVenom::GetTargetPosFromNode(CVector *pVector, i32 a3)
{
	Trig_GetPosition(pVector, a3);

	i32 v5 = Utils_GetGroundHeight(pVector, 0, 0x2000, 0);
	if (v5 == -1)
	{
		return 0;
	}

	pVector->vy = v5 - (this->field_21E << 12);
	return 1;
}

// @Ok
void INLINE CVenom::Lookaround(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_218 &= 0xFFFFFFF8;
			this->mVel.vx = 0;
			this->mVel.vy = 0;
			this->mVel.vz = 0;
			this->RunAnim(8, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 32;
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate");
			break;
	}
}

// @Ok
void INLINE CVenom::TugWeb(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_218 &= 0xFFFFFFF8;
			this->mVel.vz = 0;
			this->mVel.vy = 0;
			this->mVel.vx = 0;
			this->dumbAssPad++;
		case 1:
			if (this->field_218 & 0x200)
			{
				this->field_218 &= 0xFFFFFDFF;
				if (this->field_10C.pWhatever)
				{
					CTrapWebEffect* pWeb = reinterpret_cast<CTrapWebEffect*>(
							Mem_RecoverPointer(&this->field_10C));

					if (pWeb)
						pWeb->Burst();

					this->field_10C.pWhatever = 0;
				}

				this->field_31C.bothFlags = 32;
				this->dumbAssPad = 0;
			}
			break;
		default:
			break;
	}
}

// @Ok
void CVenom::AdjustWaterModel(void)
{
	//SHandle *pHandle = &this->field_340;
	CBody* pBody = reinterpret_cast<CBody*>(
			Mem_RecoverPointer(&this->field_340));

	if (!pBody)
	{
		u32 Model = Spool_GetModel(0x26D2DBB7, G_OBJ_FILE_REGION);

		for (pBody = G_ENVIRONMENTAL_OBJECT_LIST;
				pBody;
				pBody = reinterpret_cast<CBody*>(pBody->mNextItem))
		{
			if (pBody->mRegion == G_OBJ_FILE_REGION && pBody->mModel == Model)
			{
				this->field_340 = Mem_MakeHandle(pBody);
				this->field_348 = pBody->mPos.vy;
				break;
			}
		}
	}

	if (pBody)
	{
		pBody->mPos.vy = this->field_348 - 18 * this->field_338;
	}

}

// @Ok
// @Matching
void CVenom::PulseL6A4Node(bool a2)
{
	CVector v3;

	for (i32 i = 1; i < NumNodes; i++)
	{
		if (*G_OFFSETLIST[i] == 1)
		{
			Trig_GetPosition(&v3, i);

			if (a2)
			{
				if (!(v3.vz | v3.vy | v3.vx))
				{
					Trig_SendPulseToNode(i);
					return;
				}
			}
			else
			{
				if (v3.vx == 0x3E8000 && !(v3.vz | v3.vy))
				{
					Trig_SendPulseToNode(i);
					return;
				}
			}
		}
	}

	DoAssert(0, "Node not found");
}


// @Ok
void CVenom::VenomDie(void)
{
	switch (this->dumbAssPad)
	{

		case 0:
			this->field_330 = 16;
			this->field_218 &= 0xFFFFFFF8;
			this->mVel.vx = 0;
			this->mVel.vy = 0;
			this->mVel.vz = 0;

			this->mCBodyFlags &= 0xFFEF;
			this->mFlags &= 0xFFBE;
			this->field_218 &= 0xFFFFFE7F;
			this->dumbAssPad++;
			break;
		case 1:
			this->field_330 = 16;
			if (this->mAnimFinished)
			{
				this->RunAnim(0x29, 0, -1);
				this->dumbAssPad++;
			}

			break;
		case 2:
			if (this->mAnimFinished)
			{
				if (Trig_GetLevelID() == 1540)
				{
					this->PulseL6A4Node(false);
					this->dumbAssPad++;
				}
				else
				{
					this->Die(0);
				}
			}
			break;
	}
}

// @NotOk
// Behaviour follows the original (0x4ecd80). 7 mnemonic diffs left.
void CVenom::CalculateJumpPositionArray(CVector* pTarget, i32 Count)
{
	this->field_38C = Count;

	CVector step;
	step.vx = (pTarget->vx - this->mPos.vx) / Count;
	step.vy = (pTarget->vy - this->mPos.vy) / Count;
	step.vz = (pTarget->vz - this->mPos.vz) / Count;

	if (this->field_390)
		Mem_Delete(this->field_390);

	this->field_390 = static_cast<CVector*>(DCMem_New(this->field_38C * sizeof(CVector), 0, 1, 0, 1));

	CVector cur;
	cur.vx = this->mPos.vx + step.vx;
	cur.vy = this->mPos.vy + step.vy;
	cur.vz = this->mPos.vz + step.vz;

	// half a sine wave of height over the whole path
	i32 angleStep = 0x800 / (this->field_38C - 1);
	i32 angle = 0;

	for (i32 i = 0; i < this->field_38C; i++, angle += angleStep)
	{
		this->field_390[i].vx = cur.vx;
		this->field_390[i].vy = cur.vy - (G_RCOSSIN_TBL[angle & 0xFFF].sin << 8);
		this->field_390[i].vz = cur.vz;

		cur.vx += step.vx;
		cur.vy += step.vy;
		cur.vz += step.vz;
	}

	this->field_394 = 0;
}

// @NotOk
// Behaviour follows the original (0x4ebca0). 40 mnemonic diffs left.
// Cuts the knockback short if a wall is in the way.
void CVenom::CheckSlideParams(void)
{
	CVector end = this->mPos + this->field_37C * this->field_378;

	SLineInfo lineInfo;
	lineInfo.StartCoords = this->mPos;
	lineInfo.EndCoords = end;

	M3dColij_InitLineInfo(&lineInfo);
	M3dZone_LineToItem(&lineInfo, 1);

	if (lineInfo.pItem)
	{
		i32 dist = lineInfo.Distance - 0x100;
		if (dist <= 0)
		{
			this->field_378 = 0;
			this->field_37C.vx = 0;
			this->field_37C.vy = 0;
			this->field_37C.vz = 0;
		}
		else
		{
			this->field_378 = dist * this->field_378 / lineInfo.Length;
		}
	}
}

// @NotOk
// Behaviour follows the original (0x4ecc60). 39 mnemonic diffs left.
// Picks the jump point (ID script point 1002, type 3) closest to Spidey that is
// in range, only if it is closer to him than we are now. Puts it in field_3A0.
i32 CVenom::ScanNodesForJumpTarget(void)
{
	i32 node = 0;
	i32 best = Utils_CrapDist(this->mPos, G_MECHLIST->mPos) - 0x100;
	if (best <= 0)
		return 0;

	for (i32 i = 1; i < NumNodes; i++)
	{
		i16* pData = G_OFFSETLIST[i];
		if (pData[0] == 1002 && pData[1] == 3)
		{
			CVector pos;
			if (this->GetTargetPosFromNode(&pos, i))
			{
				i32 dist = Utils_CrapDist(pos, this->mPos);
				if (dist >= 0x100 && dist <= 0x1000)
				{
					i32 toSpidey = Utils_CrapDist(pos, G_MECHLIST->mPos);
					if (toSpidey < best)
					{
						best = toSpidey;
						node = i;
						this->field_3A0 = pos;
					}
				}
			}
		}
	}

	return node;
}

// @NotOk
// Behaviour follows the original (0x4ef440). 7 mnemonic diffs left.
// Finds a spot to walk to near Spidey: his own position, or one of three random
// points around him. Puts it in field_240, returns its distance or -1.
u32 CVenom::CalculateGetWithinAttackRangePoint(void)
{
	u32 best = 0xFFFFFFFF;

	for (i32 i = 0; i < 4; i++)
	{
		CVector pos;
		if (!i)
		{
			pos = G_MECHLIST->mPos;
		}
		else
		{
			i32 radius = Rnd(256) + 256;

			i32 angle = Rnd(4096);
			CSVector dir;
			dir.vy = angle;
			Utils_GetVecFromMagDir(&pos, radius, &dir);
			pos += G_MECHLIST->mPos;
		}

		i32 ground = Utils_GetGroundHeight(&pos, 0, 0x2000, 0);
		if (ground != -1)
		{
			pos.vy = ground - (this->field_21E << 12);

			// not my_abs((a - b) >> 12): MSVC6 folds the macro's two shifts
			// into one bogus "sar 43"
			i32 height = (pos.vy - this->mPos.vy) >> 12;
			if (my_abs(height) <= 64 &&
					Utils_LineOfSight(&this->mPos, &pos, 0, 0))
			{
				if (i == 0)
				{
					this->field_240 = pos;
					return 0;
				}

				u32 dist = Utils_Dist(this->mPos, pos);
				if (dist < best)
				{
					best = dist;
					this->field_240 = pos;
				}
			}
		}
	}

	return best;
}

// @NotOk
// Behaviour follows the original (0x4ef5a0). 6 mnemonic diffs left.
void CVenom::GetWithinAttackRange(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			if (this->CalculateGetWithinAttackRangePoint() < 0xFFFFFFFF)
			{
				this->field_218 |= 1;
				this->dumbAssPad++;
				return;
			}
			this->field_31C.bothFlags = 32;
			this->dumbAssPad = 0;
			break;

		case 1:
		{
			u32 dist = Utils_Dist(this->mPos, G_MECHLIST->mPos);
			if (dist < 0xC0)
			{
				this->field_218 &= ~1;
				this->mVel.vz = 0;
				this->mVel.vy = 0;
				this->mVel.vx = 0;
				this->dumbAssPad = 0;
				this->field_31C.bothFlags = 64;
				return;
			}

			if (dist > 0x500 ||
					((!Rnd(4) || Utils_Dist(this->mPos, this->field_240) < static_cast<u32>(12 * this->field_80)) &&
					 this->CalculateGetWithinAttackRangePoint() == 0xFFFFFFFF))
			{
				this->field_218 &= ~1;
				this->mVel.vz = 0;
				this->mVel.vy = 0;
				this->mVel.vx = 0;
				this->field_31C.bothFlags = 32;
				this->dumbAssPad = 0;
			}
			break;
		}
	}
}

// @NotOk
// Behaviour follows the original (0x4f1040). 8 mnemonic diffs left.
// Box shadow under Venom, fitted around the hands and feet. Same code shape as
// CCarnage::DoMGSShadow.
void CVenom::DoMGSShadow(void)
{
	if (!(this->mFlags & 1) && this->field_430 != -1 && this->mAnim != 14 && this->mAnim != 15)
	{
		CVector box[4];

		SHook hook;
		hook.Part.vx = 0;
		hook.Part.vy = 0;
		hook.Part.vz = 0;

		hook.Offset = 6;
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&box[0]), this, &hook);

		hook.Offset = 3;
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&box[1]), this, &hook);

		hook.Offset = 14;
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&box[2]), this, &hook);

		hook.Offset = 11;
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&box[3]), this, &hook);

		// rotated below but never used, dead in the original too
		CVector height;
		height.vy = this->field_21E << 12;

		box[0] -= this->mPos;
		box[1] -= this->mPos;
		box[2] -= this->mPos;
		box[3] -= this->mPos;

		i32 maxX = 32;
		i32 maxZ = 64;
		i32 minX = -32;
		i32 minZ = -64;

		MATRIX localMat;
		M3dMaths_TransposeMatrix1(&this->mTransform, &localMat);
		gte_SetRotMatrix(&localMat);

		i32 i;
		for (i = 0; i < 4; i++)
		{
			box[i] >>= 12;
			gte_ldlvl(reinterpret_cast<VECTOR*>(&box[i]));
			gte_rtir();
			gte_stlvnl(reinterpret_cast<VECTOR*>(&box[i]));

			if (box[i].vx > maxX)
				maxX = box[i].vx;
			else if (box[i].vx < minX)
				minX = box[i].vx;

			if (box[i].vz > maxZ)
				maxZ = box[i].vz;
			else if (box[i].vz < minZ)
				minZ = box[i].vz;
		}

		height >>= 12;
		gte_ldlvl(reinterpret_cast<VECTOR*>(&height));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&height));

		box[0].vx = minX;
		box[1].vx = minX;
		box[1].vz = minZ;
		box[3].vz = minZ;
		box[2].vx = maxX;
		box[3].vx = maxX;
		box[0].vy = 0;
		box[0].vz = maxZ;
		box[1].vy = 0;
		box[2].vy = 0;
		box[2].vz = maxZ;
		box[3].vy = 0;

		i32 ground = this->field_430;
		gte_SetRotMatrix(&this->mTransform);

		for (i = 0; i < 4; i++)
		{
			gte_ldlvl(reinterpret_cast<VECTOR*>(&box[i]));
			gte_rtir();
			gte_stlvnl(reinterpret_cast<VECTOR*>(&box[i]));

			box[i] <<= 12;
			box[i].vx += this->mPos.vx;
			box[i].vy = ground;
			box[i].vz += this->mPos.vz;
		}

		if (!this->field_434)
		{
			this->field_434 = new CQuadBit();
			this->field_434->SetTexture(0, 0);
			this->field_434->mFrigDeltaZ = 32;
		}

		// follow the fade in and out of Venom
		i32 transparency = this->field_458;
		if (transparency)
		{
			if (transparency > 64)
				transparency = 64;
		}
		else if (this->field_45C)
		{
			transparency = 64 - this->field_45C;
			if (transparency < 0)
				transparency = 0;
		}
		else
		{
			transparency = 64;
		}

		this->field_434->SetTransparency(transparency);
		this->field_434->SetSubtractiveTransparency();
		this->field_434->SetCorners(box[0], box[1], box[2], box[3]);
		return;
	}

	if (this->field_434)
	{
		delete this->field_434;
		this->field_434 = 0;
	}
}

// @Bogus
// Shared tail of the three AI overrides below, written out in each of them in
// the exe: pose Spidey and put his shadow under him.
static INLINE void Venom_UpdateHeldSpidey(CPlayer* pPlayer)
{
	if (pPlayer->mFlags & 4)
		pPlayer->ApplyPose(G_UNK_POSE);
	else
		M3d_BuildTransform(pPlayer);

	i32 ground = Utils_GetGroundHeight(&pPlayer->mPos, 0, 0x2000, 0);
	if (ground != -1)
	{
		pPlayer->field_158 = 1;
		pPlayer->mShadowPos.vz = pPlayer->mPos.vz;
		pPlayer->mShadowPos.vx = pPlayer->mPos.vx;
		pPlayer->mShadowPos.vy = ground;
		pPlayer->DoMGSShadow();
	}
	else
	{
		pPlayer->field_158 = 0;
		pPlayer->DoMGSShadow();
	}
}

// @Bogus
// Inlined FindBaddyOfType of the exe, only used by the overrides below.
static INLINE CVenom* Venom_FindVenom(void)
{
	CBody* pBody;
	for (pBody = G_BADDY_LIST; pBody; pBody = static_cast<CBody*>(pBody->mNextItem))
	{
		if (pBody->mType == 313)
			break;
	}

	print_if_false(pBody->mType == 313, "Venom not found");
	return static_cast<CVenom*>(pBody);
}

// @NotOk
// Behaviour follows the original (0x4f0a70). 120 mnemonic diffs left.
// CPlayer::AI replacement while Venom holds Spidey by the wrap and throws him.
// Spins Spidey in step with Venom's throw animations.
void SpideyGrabLickThrowAI(CPlayer* pPlayer)
{
	G_MECHLIST->mFlags &= ~0x800;

	if (pPlayer->mAnimFinished)
	{
		if (pPlayer->mAnim == 0xB7)
			pPlayer->RunAnim(0xB8, 0, -1);
		else if (pPlayer->mAnim == 0xB8)
			pPlayer->RunAnim(0xB9, 0, -1);
		else
			pPlayer->RunAnim(0xBA, 0, -1);
	}

	CVenom* pVenom = Venom_FindVenom();

	if (pVenom->mAnim == 0x23)
	{
		if (pVenom->mFrame <= 0x20)
		{
			pPlayer->field_548 = -32;
			pPlayer->OrientToNormal(false, &ZeroVector);
			pPlayer->field_548 = 0;
			pVenom->field_3F8 += -32;
		}
		else if (pVenom->field_3F8 > -1024)
		{
			pPlayer->field_548 = -1024 - pVenom->field_3F8;
			pPlayer->OrientToNormal(false, &ZeroVector);
			pPlayer->field_548 = 0;
			pVenom->field_3F8 = -1024;
		}
	}
	else if (pVenom->mAnim == 0x24)
	{
		if (pVenom->mFrame <= 0x14)
		{
			pPlayer->field_548 = 51;
			pPlayer->OrientToNormal(false, &ZeroVector);
			pPlayer->field_548 = 0;
			pVenom->field_3F8 += 51;
		}
		else if (pVenom->field_3F8 < 0)
		{
			pPlayer->field_548 = -pVenom->field_3F8;
			pPlayer->OrientToNormal(false, &ZeroVector);
			pPlayer->field_548 = 0;
			pVenom->field_3F8 = 0;
		}
	}
	else if (pVenom->mAnim == 0x27)
	{
		if (pVenom->mFrame <= 0x14)
		{
			pPlayer->field_548 = -51;
			pPlayer->OrientToNormal(false, &ZeroVector);
			pPlayer->field_548 = 0;
			pVenom->field_3F8 += -51;
		}
		else if (pVenom->field_3F8 > -2048)
		{
			pPlayer->field_548 = -2048 - pVenom->field_3F8;
			pPlayer->OrientToNormal(false, &ZeroVector);
			pPlayer->field_548 = 0;
			pVenom->field_3F8 = -2048;
		}
	}

	pPlayer->mPos = pVenom->field_3E8;
	Venom_UpdateHeldSpidey(pPlayer);
}

// @NotOk
// Behaviour follows the original (0x4f0ca0). 49 mnemonic diffs left.
// CPlayer::AI replacement during the stretch grab: Spidey stays in the hand.
void SpideyStretchGrabChokeDropAttackAI(CPlayer* pPlayer)
{
	G_MECHLIST->mFlags &= ~0x800;

	CVenom* pVenom = Venom_FindVenom();

	pPlayer->mPos = pVenom->field_418;
	Venom_UpdateHeldSpidey(pPlayer);
}

// @NotOk
// Behaviour follows the original (0x4f0d70). 75 mnemonic diffs left.
// CPlayer::AI replacement during the web yank: Spidey is pulled to the hand.
void SpideyWebYankPunchAI(CPlayer* pPlayer)
{
	G_MECHLIST->mFlags &= ~0x800;

	CVenom* pVenom = Venom_FindVenom();

	if (pVenom->dumbAssPad >= 2)
	{
		CSVector aim;
		Utils_CalcAim(&aim, &pPlayer->mPos, &pVenom->field_40C);

		CVector vel;
		Utils_GetVecFromMagDir(&vel, pVenom->field_42C, &aim);
		pPlayer->mPos += vel;
	}

	Venom_UpdateHeldSpidey(pPlayer);
}

// @NotOk
// Behaviour follows the original (0x4ed210). 8 mnemonic diffs left.
// Hit reaction: play the matching flinch and slide along the knockback.
void CVenom::TakeHit(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			if (this->field_428)
			{
				delete this->field_428;
				this->field_428 = 0;
			}

			if (this->field_218 & 0x20)
				this->RunAnim(0x16, 0, -1);
			else if (this->field_218 & 8)
				this->RunAnim(0x14, 0, -1);
			else if (this->field_218 & 0x10)
				this->RunAnim(0x13, 0, -1);
			else
				this->RunAnim(0x15, 0, -1);
			this->dumbAssPad++;

		case 1:
			if (this->field_378 >= this->field_80)
			{
				this->mPos += this->field_80 * this->field_37C;
				this->field_378 -= this->field_80;
			}
			else
			{
				this->mPos += this->field_378 * this->field_37C;
				this->field_378 = 0;
			}

			if (this->mAnimFinished)
			{
				if (this->field_36C == 1)
				{
					this->field_31C.bothFlags = 1;
					this->dumbAssPad = 1;
				}
				else
				{
					this->field_31C.bothFlags = 0x20;
					this->dumbAssPad = 0;
					this->field_3E0 = G_TIMER_RELATED;
				}
			}
			break;
	}
}

// @NotOk
// Behaviour follows the original (0x4ed410). 58 mnemonic diffs left.
// Follows the path made by CalculateJumpPositionArray.
void CVenom::Jump(void)
{
	switch (this->dumbAssPad)
	{
		default:
			print_if_false(0, "Unknown substate!");
			break;

		case 2:
			if (this->mAnimFinished)
			{
				print_if_false(1, "Bad register index");
				this->field_31C.bothFlags = this->realRegisterArr[2];
				print_if_false(1, "Bad register index");
				this->dumbAssPad = this->realRegisterArr[3];
			}
			break;

		case 1:
		{
			u32 index = this->field_394 + this->field_80;
			this->field_394 = index;

			bool done = false;
			if (index >= static_cast<u32>(this->field_38C))
			{
				done = true;
				this->field_394 = this->field_38C - 1;
			}

			this->mPos = this->field_390[this->field_394];

			if (done)
			{
				this->field_218 &= ~2;
				Mem_Delete(this->field_390);
				this->field_390 = 0;
				this->mCBodyFlags |= 0x10;
				this->mRMinor = 192;
				this->dumbAssPad++;
			}
			else if (this->mFrame > 14)
			{
				this->mFrame = 14;
			}
			break;
		}

		case 0:
			this->mVel.vz = 0;
			this->mVel.vy = 0;
			this->mVel.vx = 0;
			this->field_218 = (this->field_218 & ~1) | 2;

			if (this->mAnim != 7)
			{
				this->RunAnim(7, 0, -1);
			}
			else if (this->mFrame >= 4)
			{
				this->mCBodyFlags &= ~0x10;
				this->mRMinor = 0;
				this->dumbAssPad++;
			}
			break;
	}
}

// @NotOk
// Behaviour follows the original (0x4ed590). 18 mnemonic diffs left.
// Standing state. Hides (fades out), then picks the next attack after a while or
// does what the level script asked for.
void CVenom::Wait(void)
{
	switch (this->dumbAssPad)
	{
		case 1:
			if (this->field_3B0)
			{
				if (this->field_3B0 == 2)
				{
					this->field_31C.bothFlags = 2;
					this->dumbAssPad = 0;
					this->field_3B0 = 0;
					return;
				}

				if (this->field_3B0 == 4)
				{
					this->field_31C.bothFlags = 4;
					this->dumbAssPad = 0;
				}
				this->field_3B0 = 0;
				return;
			}

			if (!(this->field_218 & 0x100))
			{
				print_if_false(1, "Bad register index");
				i32 time = this->realRegisterArr[0] - this->field_80;
				if (time > 0)
				{
					print_if_false(1, "Bad register index");
					this->realRegisterArr[0] = time;
					return;
				}

				switch (Trig_GetLevelID())
				{
					case 0x604:
					{
						i32 chance;
						if (G_DIFFICULTY_LEVEL == 2)
							chance = 33;
						else
							chance = (G_DIFFICULTY_LEVEL == 1 || G_DIFFICULTY_LEVEL == 0) ? 50 : 20;

						i32 roll = Rnd(100);
						if (roll < 33)
						{
							this->field_31C.bothFlags = 2;
							this->dumbAssPad = 0;
						}
						else if (roll < chance + 33 || !this->field_3B8)
						{
							this->field_31C.bothFlags = 4;
							this->dumbAssPad = 0;
						}
						else
						{
							this->field_31C.bothFlags = 8;
							this->dumbAssPad = 0;
						}
						break;
					}

					case 0x502:
						this->field_31C.bothFlags = 2;
						this->dumbAssPad = 0;
						break;

					case 0x603:
						print_if_false(1, "Bad register index");
						this->realRegisterArr[0] = 1800;
						break;
				}
			}
			break;

		case 0:
		{
			i16 time = this->field_460 + Rnd(this->field_464 - this->field_460);
			print_if_false(1, "Bad register index");
			this->realRegisterArr[0] = time;

			this->dumbAssPad++;
			this->field_218 &= 0xFFFFFFF8;
			this->mVel.vz = 0;
			this->mVel.vy = 0;
			this->mVel.vx = 0;

			if (!(this->field_218 & 0x100))
			{
				this->field_218 &= ~0x80;
				this->RunAnim(0xD, 0, -1);
				this->field_218 |= 0x100;
				SFX_PlayPos(0x80F1, &this->mPos, 0);
			}
			break;
		}
	}
}

// @NotOk
// Behaviour follows the original (0x4ecf40). 27 mnemonic diffs left.
// Caught in web: struggle until no more strands are added, then break free.
void CVenom::GetTrapped(void)
{
	this->field_330 = 16;

	if (this->field_3FC)
	{
		this->field_3FC = 0;

		if (!this->mpJoints)
			this->ApplyPose(gVenomStretchPose);

		i16* pPose = reinterpret_cast<i16*>(this->mpJoints);
		pPose[107] = 0;
		reinterpret_cast<i16*>(this->mpJoints)[106] = 0;
		reinterpret_cast<i16*>(this->mpJoints)[105] = 0;
		reinterpret_cast<i16*>(this->mpJoints)[101] = 0;
		reinterpret_cast<i16*>(this->mpJoints)[100] = 0;
		reinterpret_cast<i16*>(this->mpJoints)[99] = 0;

		this->mFlags &= ~4;
	}

	switch (this->dumbAssPad)
	{
		case 0:
			new CAIProc_StateSwitchSendMessage(this, 14);
			this->RunAnim(0x1F, 0, -1);
			this->dumbAssPad++;
			break;

		case 1:
			if (this->mAnimFinished)
			{
				this->RunAnim(0x20, 0, -1);
				print_if_false(1, "Bad register index");
				this->realRegisterArr[3] = 0;
				this->field_1F8 = 16;
				this->dumbAssPad++;
			}
			break;

		case 2:
			if ((this->mAnim != 0x20 && this->mAnim != 0x1F) || this->mAnimFinished)
				this->RunAnim(0x20, 0, -1);

			if (--this->field_1F8 <= 0)
			{
				CTrapWebEffect* pWeb = reinterpret_cast<CTrapWebEffect*>(
						Mem_RecoverPointer(&this->field_104));

				if (pWeb)
				{
					print_if_false(1, "Bad register index");
					if (pWeb->field_44->mNumSegs != this->realRegisterArr[3])
					{
						i16 strands = pWeb->field_44->mNumSegs;
						print_if_false(1, "Bad register index");
						this->realRegisterArr[3] = strands;
						this->field_1F8 = 16;
						return;
					}
				}

				this->dumbAssPad++;
			}
			break;

		case 3:
			if (this->mAnim == 0x21)
			{
				if (this->mAnimFinished)
				{
					this->field_31C.bothFlags = 32;
					this->dumbAssPad = 0;
					if (this->field_334)
					{
						delete this->field_334;
						this->field_334 = 0;
					}
					this->field_3E0 = G_TIMER_RELATED;
				}
			}
			else
			{
				this->RunAnim(0x21, 0, -1);

				CTrapWebEffect* pWeb = reinterpret_cast<CTrapWebEffect*>(
						Mem_RecoverPointer(&this->field_104));
				if (pWeb)
					pWeb->Burst();
			}
			break;

		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// Voice line tables in the exe, low word is the XA group and high word the
// channel. Each table is read by one spot only. Tentative names.
static const u32 * const gVenomXaLookAttack = (const u32*)0x0055A4EC;
static const u32 * const gVenomXaWalkabout = (const u32*)0x0055A500;
static const u32 * const gVenomXaGoToSwitch = (const u32*)0x0055A514;
static const u32 * const gVenomXaFlickSwitch = (const u32*)0x0055A528;
static const u32 * const gVenomXaArrived = (const u32*)0x0055A53C;
static const u32 * const gVenomXaWrap = (const u32*)0x0055A570;
static const u32 * const gVenomXaWrapWhatIf = (const u32*)0x0055A580;
static const u32 * const gVenomXaHold = (const u32*)0x0055A54C;
static const u32 * const gVenomXaHoldSwinging = (const u32*)0x0055A55C;
static const u32 * const gVenomXaStretchGrab = (const u32*)0x0055A564;
static const u32 * const gVenomXaDrop = (const u32*)0x0055A56C;

// @NotOk
// Behaviour follows the original (0x4ed790). 109 mnemonic diffs left.
// Appears at the attack point closest to Spidey and walks along the node path
// from there, until he can see Spidey.
void CVenom::LookingToAttack(void)
{
	if (this->dumbAssPad > 1
			&& Utils_CanSee(this, G_MECHLIST, 1024, 1024, 2048)
			&& Utils_LineOfSight(&this->mPos, &G_MECHLIST->mPos, 0, 0))
	{
		this->field_218 &= ~1;
		this->mVel.vz = 0;
		this->mVel.vy = 0;
		this->mVel.vx = 0;
		this->field_31C.bothFlags = 32;
		this->dumbAssPad = 0;
		this->field_3E0 = G_TIMER_RELATED;
		return;
	}

	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->RunAnim(0xC, 0, -1);
			this->field_218 |= 0x80;

			u32 line;
			do
				line = gVenomXaLookAttack[Rnd(4)];
			while (line == this->field_438);
			this->field_438 = line;
			Redbook_XAPlayPos(static_cast<u16>(line), line >> 16, &this->mPos, 0);

			i32 node;
			if (Trig_GetLevelID() == 0x502)
			{
				do
				{
					do
						node = Rnd(NumNodes);
					while (G_OFFSETLIST[node][0] != 1002);
				}
				while (G_OFFSETLIST[node][1] != 1);
			}
			else
			{
				u32 best = 0xFFFFFFFF;
				for (i32 i = 1; i < NumNodes; i++)
				{
					i16* pData = G_OFFSETLIST[i];
					if (pData[0] == 1002 && pData[1] == 1)
					{
						CVector pos;
						Trig_GetPosition(&pos, i);
						u32 dist = Utils_Dist(pos, G_MECHLIST->mPos);
						if (dist < best)
						{
							best = dist;
							node = i;
						}
					}
				}
				print_if_false(best != 0xFFFFFFFF, "No suitable ID_ATTACK_TO IDSCRIPTPOINT found");
			}

			Trig_GetPosition(&this->mPos, node);
			i32 ground = Utils_GetGroundHeight(&this->mPos, 0, 0x2000, 0);
			if (ground != -1)
				this->mPos.vy = ground - (this->field_21E << 12);

			SFX_PlayPos(0x80F0, &this->mPos, 0);

			u16* pLinks = Trig_GetLinksPointer(node);
			print_if_false(*pLinks != 0, "No linked node for LookingToAttack path");
			print_if_false(*pLinks == 1, "More than 1 linked node for LookingToAttack path");

			i16 next = pLinks[1];
			print_if_false(1, "Bad register index");
			this->realRegisterArr[0] = next;

			Trig_GetPosition(&this->field_240, pLinks[1]);
			ground = Utils_GetGroundHeight(&this->field_240, 0, 0x2000, 0);
			if (ground != -1)
				this->field_240.vy = ground - (this->field_21E << 12);

			CSVector aim;
			Utils_CalcAim(&aim, &this->mPos, &this->field_240);
			this->mAngles.vy = aim.vy;
			this->dumbAssPad++;
			break;
		}

		case 1:
			// wait for the fade in to end
			if (!(this->field_218 & 0x80))
			{
				this->field_218 |= 1;
				this->dumbAssPad = 2;
			}
			break;

		case 2:
			if (Utils_Dist(this->mPos, this->field_240) < static_cast<u32>(12 * this->field_80))
			{
				print_if_false(1, "Bad register index");
				u16* pLinks = Trig_GetLinksPointer(this->realRegisterArr[0]);
				if (*pLinks)
				{
					print_if_false(*pLinks == 1, "More than 1 linked node for LookingToAttack path");
					i16 next = pLinks[1];
					print_if_false(1, "Bad register index");
					this->realRegisterArr[0] = next;

					Trig_GetPosition(&this->field_240, pLinks[1]);
					i32 ground = Utils_GetGroundHeight(&this->field_240, 0, 0x2000, 0);
					if (ground != -1)
						this->field_240.vy = ground - (this->field_21E << 12);
				}
				else
				{
					this->mPos = this->field_240;
					this->mVel.vz = 0;
					this->mVel.vy = 0;
					this->mVel.vx = 0;
					this->field_218 &= ~1;

					u32 line;
					do
						line = gVenomXaArrived[Rnd(3)];
					while (line == this->field_448);
					this->field_448 = line;
					Redbook_XAPlayPos(static_cast<u16>(line), line >> 16, &this->mPos, 0);

					this->field_31C.bothFlags = 1;
					this->dumbAssPad = 0;
				}
			}
			break;
	}
}

// @NotOk
// Behaviour follows the original (0x4edbc0). 11 mnemonic diffs left.
// Like LookingToAttack, but starts at the walkabout point farthest from Spidey
// (or the one the level script asked for).
void CVenom::Walkabout(void)
{
	if (this->dumbAssPad > 1
			&& Utils_CanSee(this, G_MECHLIST, 1024, 1024, 2048)
			&& Utils_LineOfSight(&this->mPos, &G_MECHLIST->mPos, 0, 0))
	{
		this->field_218 &= ~1;
		this->mVel.vz = 0;
		this->mVel.vy = 0;
		this->mVel.vx = 0;
		this->field_31C.bothFlags = 32;
		this->dumbAssPad = 0;
		this->field_3E0 = G_TIMER_RELATED;
		return;
	}

	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->RunAnim(0xC, 0, -1);
			this->field_218 |= 0x80;

			u32 line;
			do
				line = gVenomXaWalkabout[Rnd(4)];
			while (line == this->field_43C);
			this->field_43C = line;
			Redbook_XAPlayPos(static_cast<u16>(line), line >> 16, &this->mPos, 0);

			if (this->field_3B4)
			{
				i16 wanted = this->field_3B4;
				print_if_false(1, "Bad register index");
				this->realRegisterArr[0] = wanted;
			}
			else
			{
				i16 node;
				u32 best = 0;
				for (i32 i = 1; i < NumNodes; i++)
				{
					i16* pData = G_OFFSETLIST[i];
					if (pData[0] == 1002 && pData[1] == 2)
					{
						CVector pos;
						Trig_GetPosition(&pos, i);
						u32 dist = Utils_Dist(pos, G_MECHLIST->mPos);
						if (dist > best)
						{
							best = dist;
							node = i;
						}
					}
				}
				print_if_false(best != 0, "No suitable ID_WALKABOUT_TO IDSCRIPTPOINT found");
				print_if_false(1, "Bad register index");
				this->realRegisterArr[0] = node;
			}

			print_if_false(1, "Bad register index");
			Trig_GetPosition(&this->mPos, this->realRegisterArr[0]);
			i32 ground = Utils_GetGroundHeight(&this->mPos, 0, 0x2000, 0);
			if (ground != -1)
				this->mPos.vy = ground - (this->field_21E << 12);

			SFX_PlayPos(0x80F0, &this->mPos, 0);

			print_if_false(1, "Bad register index");
			u16* pLinks = Trig_GetLinksPointer(this->realRegisterArr[0]);
			print_if_false(*pLinks != 0, "No linked node for Walkabout path");
			print_if_false(*pLinks == 1, "More than 1 linked node for Walkabout path");

			i16 next = pLinks[1];
			print_if_false(1, "Bad register index");
			this->realRegisterArr[0] = next;

			Trig_GetPosition(&this->field_240, pLinks[1]);
			ground = Utils_GetGroundHeight(&this->field_240, 0, 0x2000, 0);
			if (ground != -1)
				this->field_240.vy = ground - (this->field_21E << 12);

			CSVector aim;
			Utils_CalcAim(&aim, &this->mPos, &this->field_240);
			this->mAngles.vy = aim.vy;
			this->dumbAssPad++;
			break;
		}

		case 1:
			if (!(this->field_218 & 0x80))
			{
				this->field_218 |= 1;
				this->dumbAssPad = 2;
			}
			break;

		case 2:
			if (Utils_CrapDist(this->mPos, this->field_240) < 0x80)
			{
				print_if_false(1, "Bad register index");
				u16* pLinks = Trig_GetLinksPointer(this->realRegisterArr[0]);
				if (*pLinks)
				{
					print_if_false(*pLinks == 1, "More than 1 linked node for Venom Walkabout path");
					i16 next = pLinks[1];
					print_if_false(1, "Bad register index");
					this->realRegisterArr[0] = next;

					Trig_GetPosition(&this->field_240, pLinks[1]);
					i32 ground = Utils_GetGroundHeight(&this->field_240, 0, 0x2000, 0);
					if (ground != -1)
						this->field_240.vy = ground - (this->field_21E << 12);
				}
				else
				{
					this->mPos = this->field_240;
					this->field_218 &= ~1;
					this->mVel.vz = 0;
					this->mVel.vy = 0;
					this->mVel.vx = 0;

					u32 line;
					do
						line = gVenomXaArrived[Rnd(3)];
					while (line == this->field_448);
					this->field_448 = line;
					Redbook_XAPlayPos(static_cast<u16>(line), line >> 16, &this->mPos, 0);

					this->field_31C.bothFlags = 1;
					this->dumbAssPad = 0;
				}
			}
			break;
	}
}

// @NotOk
// Behaviour follows the original (0x4edff0). 7 mnemonic diffs left.
// l6a4: walk to one of the switches that is off and flick it to raise the water.
void CVenom::GoToSwitch(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->RunAnim(0xC, 0, -1);
			this->field_218 |= 0x80;
			SFX_PlayPos(0x80F0, &this->mPos, 0);

			u32 line;
			do
				line = gVenomXaGoToSwitch[Rnd(3)];
			while (line == this->field_440);
			this->field_440 = line;
			Redbook_XAPlayPos(static_cast<u16>(line), line >> 16, &this->mPos, 0);

			print_if_false(this->field_3B8 != 0, "No available switches");

			this->field_3B8 = 0;
			for (u32 i = 0; i < this->field_3CC; i++)
			{
				this->field_3B8 |=
					static_cast<CSwitch*>(this->field_3D0[i])->field_100 == 1 ? 1 << i : 0;
			}

			i32 pick;
			for (pick = Rnd(this->field_3CC);
					!((1 << pick) & this->field_3B8);
					pick = Rnd(this->field_3CC))
				;
			this->field_3B8 &= ~(1 << pick);

			i16 node = this->field_3BC[pick];
			print_if_false(1, "Bad register index");
			this->realRegisterArr[0] = node;
			print_if_false(1, "Bad register index");
			this->realRegisterArr[1] = pick;

			print_if_false(1, "Bad register index");
			Trig_GetPosition(&this->mPos, this->realRegisterArr[0]);
			i32 ground = Utils_GetGroundHeight(&this->mPos, 0, 0x2000, 0);
			if (ground != -1)
				this->mPos.vy = ground - (this->field_21E << 12);

			print_if_false(1, "Bad register index");
			u16* pLinks = Trig_GetLinksPointer(this->realRegisterArr[0]);
			print_if_false(*pLinks != 0, "No linked node for Venom GoToSwitch path");
			print_if_false(*pLinks == 1, "More than 1 linked node for Venom GoToSwitch path");

			i16 next = pLinks[1];
			print_if_false(1, "Bad register index");
			this->realRegisterArr[0] = next;

			Trig_GetPosition(&this->field_240, pLinks[1]);
			ground = Utils_GetGroundHeight(&this->field_240, 0, 0x2000, 0);
			if (ground != -1)
				this->field_240.vy = ground - (this->field_21E << 12);

			CSVector aim;
			Utils_CalcAim(&aim, &this->mPos, &this->field_240);
			this->mAngles.vy = aim.vy;
			this->dumbAssPad++;
			break;
		}

		case 1:
			if (!(this->field_218 & 0x80))
			{
				this->field_218 |= 1;
				this->dumbAssPad = 2;
			}
			break;

		case 2:
			if (Utils_CrapDist(this->mPos, this->field_240) < 0x80)
			{
				print_if_false(1, "Bad register index");
				u16* pLinks = Trig_GetLinksPointer(this->realRegisterArr[0]);
				if (*pLinks)
				{
					print_if_false(*pLinks == 1, "More than 1 linked node for Venom GoToSwitch path");
					i16 next = pLinks[1];
					print_if_false(1, "Bad register index");
					this->realRegisterArr[0] = next;

					Trig_GetPosition(&this->field_240, pLinks[1]);
				}
				else
				{
					this->mPos = this->field_240;
					this->field_218 &= ~1;
					this->mVel.vz = 0;
					this->mVel.vy = 0;
					this->mVel.vx = 0;
					this->RunAnim(0x26, 0, -1);
					this->dumbAssPad++;
				}
			}
			break;

		case 3:
			if (this->mFrame >= 20)
			{
				print_if_false(1, "Bad register index");
				static_cast<CSwitch*>(this->field_3D0[this->realRegisterArr[1]])->Flick();

				u32 line;
				do
					line = gVenomXaFlickSwitch[Rnd(3)];
				while (line == this->field_444);
				this->field_444 = line;
				Redbook_XAPlayPos(static_cast<u16>(line), line >> 16, &this->mPos, 0);

				this->dumbAssPad++;
			}
			break;

		case 4:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 1;
				this->dumbAssPad = 0;
			}
			break;
	}
}

// @NotOk
// Behaviour follows the original (0x4ee460). 129 mnemonic diffs left.
// Picks the next attack from the distance to Spidey and what is in the way.
void CVenom::EnterFightMode(void)
{
	if (static_cast<u32>(G_TIMER_RELATED - this->field_3E0) > 1200
			|| G_MECHLIST_PLAYER->field_E1C == 0x20000000)
	{
		this->field_31C.bothFlags = 1;
		this->dumbAssPad = 0;
		return;
	}

	if (G_MECHLIST_PLAYER->field_E1C == 0x800000
			|| G_MECHLIST_PLAYER->field_36C != 0
			|| G_MECHLIST_PLAYER->mHealth <= 0)
	{
		this->mVel.vz = 0;
		this->mVel.vy = 0;
		this->mVel.vx = 0;
		this->field_218 &= ~3;
		this->field_31C.bothFlags = 64;
		this->dumbAssPad = 0;
		return;
	}

	if (this->dumbAssPad)
		return;

	u32 dist = Utils_Dist(this->mPos, G_MECHLIST->mPos);

	if (dist < 0x100)
	{
		this->mVel.vz = 0;
		this->mVel.vy = 0;
		this->mVel.vx = 0;
		this->field_218 = (this->field_218 & ~3) | 4;
		this->field_31C.bothFlags = 64;
		this->dumbAssPad = 0;
		return;
	}

	if (dist < 0x400 && !G_MECHLIST_PLAYER->field_AD4)
	{
		i32 height = Utils_GetGroundHeight(&G_MECHLIST->mPos, 0, 0x2000, 0)
			- (this->field_21E << 12) - this->mPos.vy;
		i32 absHeight = my_abs(height);

		if ((absHeight & ~0xFFF) > 0x80000
				&& Utils_LineOfSight(&this->mPos, &G_MECHLIST->mPos, 0, 0))
		{
			goto webYank;
		}

		this->field_31C.bothFlags = 128;
		this->dumbAssPad = 0;
		return;
	}

	if (dist < 0x800)
	{
		if (!Utils_LineOfSight(&this->mPos, &G_MECHLIST->mPos, 0, 0))
		{
			if (this->ScanNodesForJumpTarget())
				goto jump;

			this->field_31C.bothFlags = 0x8000;
			this->dumbAssPad = 0;
			return;
		}

		if (G_MECHLIST_PLAYER->field_8E8 || G_MECHLIST_PLAYER->field_8E9)
			goto webYank;

		if (this->ScanNodesForJumpTarget() && Rnd(100) < this->field_39C)
			goto jump;

		if (Rnd(100) < 60)
		{
			this->field_31C.bothFlags = 256;
			this->dumbAssPad = 0;
			return;
		}
		goto webYank;
	}
	else
	{
		if (!Utils_LineOfSight(&this->mPos, &G_MECHLIST->mPos, 0, 0))
		{
			if (this->ScanNodesForJumpTarget())
				goto jump;

			this->field_31C.bothFlags = 0x8000;
			this->dumbAssPad = 0;
			return;
		}

		if (G_MECHLIST_PLAYER->field_8E8 || G_MECHLIST_PLAYER->field_8E9)
			goto webYank;

		if (!this->ScanNodesForJumpTarget() || Rnd(100) >= this->field_39C)
			goto webYank;
	}

jump:
	this->CalculateJumpPositionArray(&this->field_3A0, 48);
	print_if_false(1, "Bad register index");
	this->realRegisterArr[2] = 32;
	print_if_false(1, "Bad register index");
	this->realRegisterArr[3] = 0;
	this->field_31C.bothFlags = 16;
	this->dumbAssPad = 0;
	return;

webYank:
	this->field_31C.bothFlags = 512;
	this->dumbAssPad = 0;
}

// @Bogus
// Written out in every case of ImmediateAttack that uses it: field_3E8 is the
// point between Venom's two hands, where the wrap holds Spidey.
static INLINE void Venom_UpdateHoldPos(CVenom* pVenom)
{
	M3d_BuildTransform(pVenom);

	SHook hook;
	hook.Part.vx = 0;
	hook.Part.vy = 0;
	hook.Part.vz = 0;
	hook.Offset = 14;

	CVector hand;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&hand), pVenom, &hook);
	hook.Offset = 11;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&pVenom->field_3E8), pVenom, &hook);
	pVenom->field_3E8 += (hand - pVenom->field_3E8) / 2;
}

// @NotOk
// Behaviour follows the original (0x4ee7b0). 646 mnemonic diffs left.
// Close attacks: a swipe from the side or a claw in front. In front, if his
// hands reach Spidey, he wraps him, spins him and throws him.
void CVenom::ImmediateAttack(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_218 &= ~3;

			if (G_MECHLIST_PLAYER->field_E1C != 0x800000
					&& !G_MECHLIST_PLAYER->field_36C
					&& G_MECHLIST_PLAYER->mHealth > 0)
			{
				this->field_218 |= 4;

				CSVector aim;
				Utils_CalcAim(&aim, &this->mPos, &G_MECHLIST->mPos);
				i32 diff = aim.vy - this->mAngles.vy;
				if (diff < -2048)
					diff += 4096;
				else if (diff > 2048)
					diff -= 4096;

				if (diff > 128 && diff < 512)
				{
					this->RunAnim(0x11, 0, -1);
					SFX_PlayPos((Rnd(3) + 249) | 0x8000, &this->mPos, 0);
					new CAIProc_MonitorAttack(this, 3, 0x7000, 12, 16);
					this->field_218 &= ~4;
					this->dumbAssPad++;
				}
				else if (diff < -128)
				{
					if (diff > -512)
					{
						this->RunAnim(0x12, 0, -1);
						SFX_PlayPos((Rnd(3) + 249) | 0x8000, &this->mPos, 0);
						new CAIProc_MonitorAttack(this, 3, 0xE00, 12, 16);
						this->field_218 &= ~4;
						this->dumbAssPad++;
					}
				}
				else if (diff <= 128)
				{
					this->RunAnim(0x22, 0, -1);
					SFX_PlayPos((Rnd(3) + 249) | 0x8000, &this->mPos, 0);
					this->field_218 &= ~4;
					this->dumbAssPad = 3;
				}
			}
			else
			{
				this->RunAnim(0xA, 0, -1);
				SFX_PlayPos(0x80F2, &this->mPos, 0);
				this->field_218 &= ~4;
				this->dumbAssPad = 8;
			}
			break;

		case 1:
			// bit set by the CAIProc_MonitorAttack when the swipe connects
			if (this->field_288 & 0x10)
			{
				this->field_288 &= ~0x10;

				SHitInfo hit;
				hit.field_0 = 14;
				hit.field_4 = 11;
				hit.field_C = G_MECHLIST->mPos - this->mPos;
				hit.field_8 = 30;
				G_MECHLIST->Hit(&hit);

				this->dumbAssPad++;
			}

			if (this->mAnimFinished)
			{
				this->field_218 &= ~4;
				this->field_31C.bothFlags = 32;
				this->dumbAssPad = 0;
			}
			break;

		case 2:
			if (this->mAnimFinished)
			{
				this->field_218 &= ~4;
				this->field_31C.bothFlags = 32;
				this->dumbAssPad = 0;
			}
			break;

		case 3:
			if (this->mFrame >= 2)
			{
				Venom_UpdateHoldPos(this);

				if (G_MECHLIST_PLAYER->field_E1C != 0x20000000
						&& Utils_Dist(this->field_3E8, G_MECHLIST->mPos) <= 0x80)
				{
					CSVector aim;
					Utils_CalcAim(&aim, &this->mPos, &G_MECHLIST->mPos);
					aim.vx = 0;

					CVector dir;
					Utils_GetVecFromMagDir(&dir, 4096, &aim);
					dir >>= 12;
					G_MECHLIST_PLAYER->PriorToVenomDistanceAttack(dir);
					G_MECHLIST_PLAYER->RunAnim(0xB7, 0, -1);

					this->field_218 |= 0x4000;
					this->field_424 = G_MECHLIST_PLAYER->field_554;
					G_MECHLIST_PLAYER->field_554 = SpideyGrabLickThrowAI;
					this->field_3F8 = 0;
					this->field_3E4 = new CVenomWrap(G_MECHLIST_PLAYER, 0);
					this->field_194 |= 0x4800;

					print_if_false(1, "Bad register index");
					this->realRegisterArr[0] = 0;
					this->dumbAssPad++;
				}
				else
				{
					this->RunAnim(0x25, 0, -1);
					this->dumbAssPad--;
				}
			}
			break;

		case 4:
			Venom_UpdateHoldPos(this);

			if (this->mAnimFinished)
			{
				u32 line;
				do
				{
					// 0x0060CFC5 is gWhatIf
					if (*reinterpret_cast<u8*>(0x0060CFC5))
						line = gVenomXaWrapWhatIf[Rnd(2)];
					else
						line = gVenomXaWrap[Rnd(4)];
				}
				while (line == this->field_450);
				this->field_450 = line;
				Redbook_XAPlayPos(static_cast<u16>(line), line >> 16, &this->mPos, 0);

				this->RunAnim(0x23, 0, -1);
				this->dumbAssPad++;
			}
			break;

		case 5:
			Venom_UpdateHoldPos(this);

			if (this->mFrame >= 50)
			{
				print_if_false(1, "Bad register index");
				if (!this->realRegisterArr[0])
				{
					SFX_PlayPos(0x80F3, &this->mPos, 0);
					print_if_false(1, "Bad register index");
					this->realRegisterArr[0] = 1;
				}
			}

			if (this->mAnimFinished)
			{
				// throw him forwards or backwards, whichever way has more room
				SLineInfo lineInfo;
				lineInfo.StartCoords = this->mPos;
				this->field_3F4 = 0;

				CVector end;
				Utils_GetVecFromMagDir(&end, 2048, &this->mAngles);
				end += this->mPos;
				lineInfo.EndCoords = end;
				M3dColij_InitLineInfo(&lineInfo);
				M3dZone_LineToItem(&lineInfo, 1);

				if (lineInfo.pItem)
				{
					i32 dist = lineInfo.Distance;

					end -= this->mPos;
					end = this->mPos - end;
					lineInfo.EndCoords = end;
					M3dColij_InitLineInfo(&lineInfo);
					M3dZone_LineToItem(&lineInfo, 1);

					if (!lineInfo.pItem)
						goto throwBack;

					if (dist > lineInfo.Distance)
					{
						if (dist < 1024)
							this->field_3F4 = 1;
					}
					else
					{
						if (lineInfo.Distance < 1024)
							this->field_3F4 = 1;
						goto throwBack;
					}
				}

				this->RunAnim(0x24, 0, -1);
				this->dumbAssPad++;
				break;

throwBack:
				this->RunAnim(0x27, 0, -1);
				this->dumbAssPad += 2;
			}
			break;

		case 6:
			Venom_UpdateHoldPos(this);

			if (this->mFrame >= 26)
			{
				G_MECHLIST_PLAYER->field_554 = this->field_424;
				this->field_218 &= ~0x4000;

				SHitInfo hit;
				hit.field_0 = 4;
				hit.field_8 = 20;
				G_MECHLIST->Hit(&hit);

				this->field_3E4->Die();
				this->field_3E4 = 0;
				this->field_194 &= ~0x4800;
				G_MECHLIST_PLAYER->field_E1C = 0x800000;
				G_MECHLIST_PLAYER->PlaySingleAnim(0xB0, 0, -1);

				Utils_GetVecFromMagDir(&G_MECHLIST->mVel, this->field_3F4 ? 150 : 300, &this->mAngles);
				G_MECHLIST->mVel.vy = -65536;
				this->dumbAssPad += 2;
			}
			break;

		case 7:
			Venom_UpdateHoldPos(this);

			if (this->mFrame >= 21)
			{
				G_MECHLIST_PLAYER->field_554 = this->field_424;
				this->field_218 &= ~0x4000;

				SHitInfo hit;
				hit.field_0 = 4;
				hit.field_8 = 20;
				G_MECHLIST->Hit(&hit);

				this->field_3E4->Die();
				this->field_3E4 = 0;
				this->field_194 &= ~0x4800;
				G_MECHLIST_PLAYER->field_E1C = 0x800000;
				G_MECHLIST_PLAYER->PlaySingleAnim(0xB0, 0, -1);

				Utils_GetVecFromMagDir(&G_MECHLIST->mVel, this->field_3F4 ? 150 : 300, &this->mAngles);
				G_MECHLIST->mVel.vx = -G_MECHLIST->mVel.vx;
				G_MECHLIST->mVel.vy = -65536;
				G_MECHLIST->mVel.vz = -G_MECHLIST->mVel.vz;

				this->field_218 |= 0x2000;
				this->dumbAssPad++;
			}
			break;

		case 8:
			if (this->mAnimFinished)
			{
				// threw him behind, turn around
				if (this->field_218 & 0x2000)
				{
					this->field_218 &= ~0x2000;
					this->mAngles.vy = (this->mAngles.vy - 2048) & 0xFFF;
					this->RunAnim(9, 0, -1);
				}
				this->field_31C.bothFlags = 32;
				this->dumbAssPad = 0;
			}
			break;
	}
}

// @NotOk
// Behaviour follows the original (0x4ef6d0). 368 mnemonic diffs left.
// Webs Spidey, pulls him in, punches him and sends him flying the way that
// has the most room.
void CVenom::WebYankAndPunchAttack(void)
{
	SHook hook;

	switch (this->dumbAssPad)
	{
		case 0:
			this->field_218 = (this->field_218 & ~1) | 4;
			this->mVel.vz = 0;
			this->mVel.vy = 0;
			this->mVel.vx = 0;

			if (this->mAnim != 23)
			{
				this->RunAnim(0x17, 0, -1);

				u32 line;
				do
				{
					if (G_MECHLIST_PLAYER->field_AD4)
						line = gVenomXaHoldSwinging[Rnd(2)];
					else
						line = gVenomXaHold[Rnd(4)];
				}
				while (line == this->field_44C);
				this->field_44C = line;
				Redbook_XAPlayPos(static_cast<u16>(line), line >> 16, &this->mPos, 0);
				break;
			}

			if (!this->mAnimFinished)
				break;

			this->field_218 &= ~4;

			{
				bool canReach = (G_MECHLIST_PLAYER->field_E1C == 0x20000000
						? 0
						: Utils_LineOfSight(&this->mPos, &G_MECHLIST->mPos, 0, 0)) != 0;

				if (canReach)
				{
					hook.Part.vx = 0;
					hook.Part.vy = 0;
					hook.Part.vz = 0;
					hook.Offset = 14;
					M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&this->field_40C), this, &hook);

					this->field_218 |= 0x4000;
					this->field_428 = new CWeb();
					this->field_428->Fire(this->field_40C, G_MECHLIST->mPos, G_MECHLIST, 0, G_TRAJECTORY_VECTOR);

					SFX_PlayPos(0x15, &this->mPos, 0);
					SFX_PlayPos(0x18, &G_MECHLIST->mPos, 0);
					G_MECHLIST_PLAYER->RunAnim(0xB7, 0, -1);

					CSVector aim;
					Utils_CalcAim(&aim, &this->mPos, &G_MECHLIST->mPos);
					aim.vx = 0;

					CVector dir;
					Utils_GetVecFromMagDir(&dir, 4096, &aim);
					dir >>= 12;
					G_MECHLIST_PLAYER->PriorToVenomDistanceAttack(dir);

					this->field_424 = G_MECHLIST_PLAYER->field_554;
					G_MECHLIST_PLAYER->field_554 = SpideyWebYankPunchAI;
					this->RunAnim(0x18, 0, -1);
					this->dumbAssPad++;
				}
				else
				{
					this->RunAnim(0x1E, 0, -1);
					this->dumbAssPad = 4;
				}
			}
			break;

		case 1:
			M3d_BuildTransform(this);
			hook.Part.vx = 0;
			hook.Part.vy = 0;
			hook.Part.vz = 0;
			hook.Offset = 14;
			M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&this->field_40C), this, &hook);
			this->field_428->SetFirePos(this->field_40C);

			if (this->mFrame >= 4)
			{
				this->field_428->SwitchToSnap(ZeroVector, 0);
				this->field_428 = 0;
				this->field_42C = 16;
				this->dumbAssPad++;
			}
			break;

		case 2:
			M3d_BuildTransform(this);
			hook.Part.vx = 0;
			hook.Part.vy = 0;
			hook.Part.vz = 0;
			hook.Offset = 14;
			M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&this->field_40C), this, &hook);

			this->field_42C += 4 * this->field_80;
			if (this->field_42C > 96)
				this->field_42C = 96;

			if (Utils_Dist(this->field_40C, G_MECHLIST->mPos) < 0x200)
			{
				this->RunAnim(0x19, 0, -1);
				this->dumbAssPad++;
			}
			break;

		case 3:
			M3d_BuildTransform(this);
			hook.Part.vx = 0;
			hook.Part.vy = 0;
			hook.Part.vz = 0;
			hook.Offset = 14;
			M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&this->field_40C), this, &hook);

			if (this->mFrame > 4)
			{
				SHitInfo hit;
				hit.field_0 = 4;
				hit.field_8 = 20;
				G_MECHLIST->Hit(&hit);
				SFX_PlayPos(0x11, &this->mPos, 0);

				SLineInfo lineInfo;
				lineInfo.StartCoords = this->mPos;
				lineInfo.EndCoords = this->field_40C;
				M3dColij_InitLineInfo(&lineInfo);
				M3dZone_LineToItem(&lineInfo, 1);

				// keep him out of walls
				if (lineInfo.pItem)
					G_MECHLIST->mPos = this->mPos;
				else
					G_MECHLIST->mPos = this->field_40C;

				for (i32 spark = 0; spark < 16; spark++)
					new CVenomHitSpark(&this->field_40C);

				CTrapWebEffect* pWeb = static_cast<CTrapWebEffect*>(
						Mem_RecoverPointer(&G_MECHLIST_PLAYER->field_10C));
				if (pWeb)
					pWeb->Burst();

				G_MECHLIST_PLAYER->field_554 = this->field_424;
				this->field_218 &= ~0x4000;

				CSVector aim;
				aim.vx = 0;
				aim.vz = 0;
				i32 best = 0;

				SLineInfo roomInfo;
				roomInfo.StartCoords = this->mPos;
				roomInfo.EndCoords.vy = this->mPos.vy;

				for (i32 turn = -768; turn <= 768; turn += 256)
				{
					aim.vy = (this->mAngles.vy + turn) & 0xFFF;

					CVector dir;
					Utils_GetVecFromMagDir(&dir, 4096, &aim);
					roomInfo.EndCoords.vx = this->mPos.vx + dir.vx;
					roomInfo.EndCoords.vz = this->mPos.vz + dir.vz;
					M3dColij_InitLineInfo(&roomInfo);
					M3dZone_LineToItem(&roomInfo, 1);

					if (!roomInfo.pItem)
					{
						G_MECHLIST->mVel = (dir / 4096) * 128;
						break;
					}

					if (roomInfo.Distance > best)
					{
						G_MECHLIST->mVel = (dir / 4096) * 128;
						best = roomInfo.Distance;
					}
				}

				G_MECHLIST_PLAYER->field_E1C = 0x800000;
				G_MECHLIST_PLAYER->PlaySingleAnim(0xB0, 0, -1);
				G_MECHLIST->mVel.vy = -524288;
				this->dumbAssPad++;
			}
			break;

		case 4:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 1;
				this->dumbAssPad = 0;
			}
			break;
	}
}

// @NotOk
// Behaviour follows the original (0x4efec0). 666 mnemonic diffs left.
// Stretches his arm out to grab Spidey, pulls him in, chokes him and drops
// him.
void CVenom::StretchGrabChokeDropAttack(void)
{
	SHook hook;

	switch (this->dumbAssPad)
	{
		case 0:
			this->field_218 = (this->field_218 & ~1) | 4;
			this->mVel.vz = 0;
			this->mVel.vy = 0;
			this->mVel.vx = 0;

			if (this->mAnim != 26)
			{
				this->mFlags |= 4;
				this->field_218 &= ~1;
				this->mVel.vz = 0;
				this->mVel.vy = 0;
				this->mVel.vx = 0;
				this->RunAnim(0x1A, 0, -1);
				this->field_3FC = 0;

				u32 line;
				do
				{
					if (G_MECHLIST_PLAYER->field_AD4)
						line = gVenomXaHoldSwinging[Rnd(2)];
					else
						line = gVenomXaHold[Rnd(4)];
				}
				while (line == this->field_44C);
				this->field_44C = line;
				Redbook_XAPlayPos(static_cast<u16>(line), line >> 16, &this->mPos, 0);
			}
			else if (this->mFrame >= 5)
			{
				this->dumbAssPad++;
				SFX_PlayPos(0x80F4, &this->mPos, 0);
			}
			break;

		case 1:
		{
			hook.Part.vx = -1230;
			hook.Part.vy = -500;
			hook.Part.vz = 0;
			hook.Offset = 7;

			CVector fromHand;
			M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&fromHand), this, &hook);
			fromHand -= this->mPos;

			// original bug: the line of sight test starts from an offset to Venom,
			// not from the hand
			if (!Utils_LineOfSight(&fromHand, &G_MECHLIST->mPos, 0, 0))
			{
				if (!this->field_3FC)
					this->field_3FC = 1;
				this->dumbAssPad++;
				break;
			}

			i32 stretch = this->field_80 + this->field_3FC;
			if (stretch > 32)
				stretch = 32;
			this->field_3FC = stretch;

			CVector target = G_MECHLIST->mPos;
			target.vy -= 0x40000;

			if (!this->mpJoints)
				this->ApplyPose(gVenomStretchPose);
			i16* pPose = reinterpret_cast<i16*>(this->mpJoints);
			pPose[107] = 0;
			pPose[106] = 0;
			pPose[105] = 0;
			pPose[101] = 0;
			pPose[100] = 0;
			pPose[99] = 0;
			this->ApplyPose(gVenomStretchPose);

			hook.Part.vx = 0;
			hook.Part.vy = 0;
			hook.Part.vz = 0;
			hook.Offset = 12;
			M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&this->field_40C), this, &hook);
			this->field_40C -= this->mPos;

			CVector reach = ((((target - this->mPos) - this->field_40C) >> 12) * stretch) / 32;

			MATRIX transposed;
			M3dMaths_TransposeMatrix1(&this->mTransform, &transposed);
			gte_SetRotMatrix(&transposed);
			gte_ldlvl(reinterpret_cast<VECTOR*>(&reach));
			gte_rtir();
			gte_stlvnl(reinterpret_cast<VECTOR*>(&reach));

			// the two arm joints share the stretch
			pPose = reinterpret_cast<i16*>(this->mpJoints);
			pPose[99] = reach.vx * 16 / 2;
			reinterpret_cast<i16*>(this->mpJoints)[100] = reach.vy * 16 / 2;
			reinterpret_cast<i16*>(this->mpJoints)[101] = reach.vz * 16 / 2;
			reinterpret_cast<i16*>(this->mpJoints)[105] = reach.vx * 16 / 2;
			reinterpret_cast<i16*>(this->mpJoints)[106] = reach.vy * 16 / 2;
			reinterpret_cast<i16*>(this->mpJoints)[107] = reach.vz * 16 / 2;

			if (stretch == 32)
			{
				this->field_218 &= ~4;
				this->ApplyPose(gVenomStretchPose);
				hook.Offset = 14;
				M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&this->field_40C), this, &hook);

				this->field_400.vx = reinterpret_cast<i16*>(this->mpJoints)[105];
				this->field_400.vy = reinterpret_cast<i16*>(this->mpJoints)[106];
				this->field_400.vz = reinterpret_cast<i16*>(this->mpJoints)[107];

				if (Utils_Dist(this->field_40C, target) < 0x80
						&& G_MECHLIST_PLAYER->field_E1C != 0x20000000)
				{
					this->dumbAssPad += 2;
					G_MECHLIST_PLAYER->RunAnim(0xB7, 0, -1);
					print_if_false(1, "Bad register index");
					this->realRegisterArr[1] = 30;

					CSVector aim;
					Utils_CalcAim(&aim, &this->mPos, &G_MECHLIST->mPos);
					aim.vx = 0;

					CVector dir;
					Utils_GetVecFromMagDir(&dir, 4096, &aim);
					dir >>= 12;
					G_MECHLIST_PLAYER->PriorToVenomDistanceAttack(dir);

					this->field_218 |= 0x4000;
					this->field_424 = G_MECHLIST_PLAYER->field_554;
					G_MECHLIST_PLAYER->field_554 = SpideyStretchGrabChokeDropAttackAI;
					this->ApplyPose(gVenomStretchPose);

					SHook neck;
					neck.Part.vx = 0;
					neck.Part.vy = 0;
					neck.Part.vz = 0;
					neck.Offset = 14;
					M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&this->field_418), this, &neck);
					this->field_418.vy += 0x40000;

					u32 line = gVenomXaStretchGrab[Rnd(2)];
					Redbook_XAPlayPos(static_cast<u16>(line), line >> 16, &this->mPos, 0);
				}
				else
				{
					SFX_PlayPos(0x80F4, &this->mPos, 0);
					this->dumbAssPad++;
				}
			}
			break;
		}

		case 2:
			// missed, pull the arm back
			if (this->field_3FC)
			{
				i32 back = this->field_3FC - this->field_80;
				if (back < 0)
				{
					this->mFlags &= ~4;
					this->RunAnim(0x1D, 0, -1);
					this->field_3FC = 0;
				}
				else
				{
					if (!this->mpJoints)
						this->ApplyPose(gVenomStretchPose);
					reinterpret_cast<i16*>(this->mpJoints)[99] = this->field_400.vx * back / 32;
					reinterpret_cast<i16*>(this->mpJoints)[100] = this->field_400.vy * back / 32;
					reinterpret_cast<i16*>(this->mpJoints)[101] = this->field_400.vz * back / 32;
					reinterpret_cast<i16*>(this->mpJoints)[105] = this->field_400.vx * back / 32;
					reinterpret_cast<i16*>(this->mpJoints)[106] = this->field_400.vy * back / 32;
					reinterpret_cast<i16*>(this->mpJoints)[107] = this->field_400.vz * back / 32;
					this->field_3FC = back;
				}
			}
			else if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 32;
				this->dumbAssPad = 0;
			}
			break;

		case 3:
		{
			// reel him in
			print_if_false(1, "Bad register index");
			i32 wait = this->realRegisterArr[1];
			if (wait > this->field_80)
			{
				print_if_false(1, "Bad register index");
				this->realRegisterArr[1] = wait - this->field_80;
			}
			else
			{
				if (wait)
					SFX_PlayPos(0x80F4, &this->mPos, 0);
				print_if_false(1, "Bad register index");
				this->realRegisterArr[1] = 0;

				i32 back = this->field_3FC - this->field_80;
				if (back < 0)
					back = 0;
				this->field_3FC = back;

				if (!this->mpJoints)
					this->ApplyPose(gVenomStretchPose);
				reinterpret_cast<i16*>(this->mpJoints)[99] = this->field_400.vx * back / 32;
				reinterpret_cast<i16*>(this->mpJoints)[100] = this->field_400.vy * back / 32;
				reinterpret_cast<i16*>(this->mpJoints)[101] = this->field_400.vz * back / 32;
				reinterpret_cast<i16*>(this->mpJoints)[105] = this->field_400.vx * back / 32;
				reinterpret_cast<i16*>(this->mpJoints)[106] = this->field_400.vy * back / 32;
				reinterpret_cast<i16*>(this->mpJoints)[107] = this->field_400.vz * back / 32;

				if (!back)
				{
					this->RunAnim(0x1B, 0, -1);
					G_MECHLIST_PLAYER->RunAnim(0xBC, 0, -1);
					this->mFlags &= ~4;
					i32 chokes = Rnd(2) + 1;
					print_if_false(1, "Bad register index");
					this->realRegisterArr[1] = chokes;
					this->dumbAssPad++;
				}
				else if (G_MECHLIST_PLAYER->mAnim == 0xB7)
				{
					G_MECHLIST_PLAYER->RunAnim(0xB8, 0, -1);
				}
			}

			this->ApplyPose(gVenomStretchPose);
			hook.Part.vx = 0;
			hook.Part.vy = 0;
			hook.Part.vz = 0;
			hook.Offset = 14;
			M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&this->field_418), this, &hook);
			this->field_418.vy += 0x40000;
			break;
		}

		case 4:
		{
			SHitInfo hit;
			hit.field_0 = 6;
			hit.field_4 = 16;
			hit.field_8 = 1;
			G_MECHLIST->Hit(&hit);

			M3d_BuildTransform(this);
			hook.Part.vx = 0;
			hook.Part.vy = 0;
			hook.Part.vz = 0;
			hook.Offset = 14;
			M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&this->field_418), this, &hook);
			this->field_418.vy += 0x40000;

			if (this->mAnimFinished)
			{
				print_if_false(1, "Bad register index");
				i32 chokes = this->realRegisterArr[1];
				if (chokes)
				{
					print_if_false(1, "Bad register index");
					this->realRegisterArr[1] = chokes - 1;
					this->RunAnim(0x1B, 0, -1);
					G_MECHLIST_PLAYER->RunAnim(0xBC, 0, -1);
				}
				else
				{
					this->RunAnim(0x1C, 0, -1);
					G_MECHLIST->mVel.vz = 0;
					G_MECHLIST->mVel.vy = 0;
					G_MECHLIST->mVel.vx = 0;
					G_MECHLIST_PLAYER->field_554 = this->field_424;

					u32 line = gVenomXaDrop[Rnd(1)];
					Redbook_XAPlayPos(static_cast<u16>(line), line >> 16, &this->mPos, 0);

					if (G_MECHLIST_PLAYER->mHealth > 0)
					{
						G_MECHLIST_PLAYER->field_E1C = 0x800000;
						G_MECHLIST_PLAYER->PlaySingleAnim(0xAC, 0, -1);
					}
					else
					{
						G_MECHLIST_PLAYER->field_E1C = 1;

						SHitInfo kill;
						kill.field_0 = 6;
						kill.field_8 = 666;
						kill.field_4 = 11;
						G_MECHLIST->Hit(&kill);
					}

					this->field_218 &= ~0x4000;
					this->dumbAssPad++;
				}
			}
			break;
		}

		case 5:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 1;
				this->dumbAssPad = 0;
			}
			break;
	}
}

// @NotOk
// Behaviour follows the original (0x4eb7f0). 293 mnemonic diffs left.
i32 CVenom::Hit(SHitInfo* pInfo)
{
	if (!this->mRMinor)
		return 0;

	// on l5a1 he cannot be hurt, the hit only makes him fade out
	if (Trig_GetLevelID() == 0x501)
	{
		this->field_218 |= 0x900;
		return 0;
	}

	if (this->mHealth < 0)
		return 0;

	if (this->mFlags & 1)
		return 0;

	if (this->field_218 & 0x4000)
		return 0;

	if (this->mAnim == 0x12 && this->mFrame >= 3 && this->mFrame <= 14)
		return 0;
	if (this->mAnim == 0x11 && this->mFrame >= 3 && this->mFrame <= 14)
		return 0;
	if (this->mAnim == 0x22 && this->mFrame >= 9)
		return 0;

	this->field_388 = 30;
	this->mVel.vz = 0;
	this->mVel.vy = 0;
	this->mVel.vx = 0;
	this->field_218 &= ~0x3F;
	this->field_318 = (pInfo->field_0 & 2) ? pInfo->field_4 : 0;

	SFX_PlayPos(0x80FC, &this->mPos, 0);

	this->mHealth -= pInfo->field_8;
	this->field_368 += pInfo->field_8;

	// pull a stretched arm back
	if (this->field_3FC)
	{
		this->field_3FC = 0;
		if (!this->mpJoints)
			this->ApplyPose(gVenomStretchPose);
		reinterpret_cast<i16*>(this->mpJoints)[107] = 0;
		reinterpret_cast<i16*>(this->mpJoints)[106] = 0;
		reinterpret_cast<i16*>(this->mpJoints)[105] = 0;
		reinterpret_cast<i16*>(this->mpJoints)[101] = 0;
		reinterpret_cast<i16*>(this->mpJoints)[100] = 0;
		reinterpret_cast<i16*>(this->mpJoints)[99] = 0;
		this->mFlags &= ~4;
	}

	CTrapWebEffect* pWeb = static_cast<CTrapWebEffect*>(Mem_RecoverPointer(&this->field_104));
	if (pWeb)
		pWeb->Burst();
	this->field_104.pWhatever = 0;

	if (this->mHealth <= 0)
	{
		this->RunAnim(0x28, 0, -1);
		this->field_31C.bothFlags = 0x1000;
		this->dumbAssPad = 0;
		return 1;
	}

	if (this->field_368 >= 100)
	{
		this->field_368 = 0;
		this->field_218 = (this->field_218 & ~0x80) | 0x100;
		this->field_31C.bothFlags = 1;
		this->dumbAssPad = 0;
	}
	else
	{
		u32 minDelay = G_DIFFICULTY_LEVEL == 2 ? 40
			: (G_DIFFICULTY_LEVEL == 1 || G_DIFFICULTY_LEVEL == 0) ? 20 : 60;

		// hit again too soon, he strikes back
		if (static_cast<u32>(G_TIMER_RELATED - this->field_374) < minDelay
				&& !(this->field_218 & 0x180))
		{
			this->field_31C.bothFlags = 64;
			this->dumbAssPad = 0;
			this->field_374 = G_TIMER_RELATED;
			return 1;
		}
	}

	this->field_374 = G_TIMER_RELATED;

	if (pInfo->field_0 & 8)
	{
		CSVector aim;
		aim.vx = 0;
		aim.vy = 0;
		aim.vz = 0;
		Utils_CalcAim(&aim, &this->mPos, &(this->mPos + (pInfo->field_C << 12)));

		i32 diff = aim.vy - this->mAngles.vy;
		if (diff < -2048)
			diff += 4096;
		else if (diff > 2048)
			diff -= 4096;

		if (diff < -256)
			this->field_218 |= 8;
		else if (diff > 256)
			this->field_218 |= 0x10;
	}

	if ((pInfo->field_0 & 2) && pInfo->field_4 == 2)
	{
		pInfo->field_0 |= 0x10;
		pInfo->field_18 = 600;
		pInfo->field_1A = 16;
		VectorNormal(
				reinterpret_cast<VECTOR*>(&pInfo->field_C),
				reinterpret_cast<VECTOR*>(&pInfo->field_C));
	}

	// knocked back, slide
	if (pInfo->field_0 & 0x10)
	{
		this->field_37C = (pInfo->field_C * pInfo->field_18) / pInfo->field_1A;
		this->field_378 = pInfo->field_1A;

		if (pInfo->field_18 > 128)
		{
			this->field_218 |= 0x20;

			CVector end = this->mPos + pInfo->field_C * 512;
			CSVector aim;
			aim.vx = 0;
			aim.vy = 0;
			aim.vz = 0;
			Utils_CalcAim(&aim, &this->mPos, &end);
			this->mAngles.vy = (aim.vy - 2048) & 0xFFF;
		}

		this->CheckSlideParams();
	}

	if (this->field_31C.bothFlags != 0x800)
	{
		this->field_36C = this->field_31C.bothFlags;
		this->field_370 = this->dumbAssPad;
	}
	this->field_31C.bothFlags = 0x800;
	this->dumbAssPad = 0;
	return 1;
}

// Same two compass globals as baddy.cpp uses.
static u8 * const gCompassStatus = reinterpret_cast<u8*>(0x0060F77C);
static i32 * const gCompassFlashTimer = reinterpret_cast<i32*>(0x0060F768);

// @NotOk
// Behaviour follows the original (0x4e9b00). 1298 mnemonic diffs left.
// Runs the node script of the l5 chase. field_358 is the script stream (time,
// opcode, arguments). Each opcode can queue a command block, and the queued
// blocks are run every frame.
void CVenom::SynthesizeAnalogueInput(void)
{
	i32 elapsed = this->field_80;
	this->field_350 += elapsed;

	if (G_SUBMARINER_DIE_RELATED)
	{
		this->field_354 = 0;
		this->KillAllCommandBlocks();
		this->field_34C = 1;

		if (this->field_364)
		{
			Trig_GetPosition(&this->mPos, this->field_364);

			u16* pLinks = Trig_GetLinksPointer(this->field_364);
			if (*pLinks)
			{
				CVector next;
				Trig_GetPosition(&next, pLinks[1]);
				next.vy = this->mPos.vy;
				Utils_CalcAim(&this->mAngles, &this->mPos, &next);
			}
		}
	}

	while (this->field_354)
	{
		i32 time = *this->field_358;
		if (time != -1 && static_cast<u32>(time) > static_cast<u32>(this->field_350))
			break;

		this->field_350 = 0;
		this->field_358++;

		i32 op = *this->field_358++;
		switch (op)
		{
			case 1:
			{
				i32 node = *this->field_358++;

				CVector pos;
				Trig_GetPosition(&pos, node);
				i32 ground = Utils_GetGroundHeight(&pos, 0, 0x800, 0);
				this->mPos.vx = pos.vx;
				this->mPos.vy = ground - (this->field_21E << 12);
				this->mPos.vz = pos.vz;
				break;
			}

			case 2:
			{
				// drop queued animations
				for (i32* pCur = this->field_35C; pCur;)
				{
					i32* pNext = reinterpret_cast<i32*>(pCur[pCur[1] - 1]);
					if (pCur[0] == 6)
						this->KillCommandBlock(pCur);
					pCur = pNext;
				}

				i32 node = *this->field_358++;

				CVector pos;
				Trig_GetPosition(&pos, node);

				i32* pBlock = this->GetNewCommandBlock(5);
				pBlock[0] = 2;
				pBlock[1] = 5;
				pBlock[2] = pos.vx;
				pBlock[3] = pos.vz;
				this->field_354 = 0;
				this->RunAnim(4, 0, -1);
				break;
			}

			case 4:
			{
				i32 group = *this->field_358++;
				i32 channel = *this->field_358++;
				i32 priority = *this->field_358++;
				Redbook_XAPlay(group, channel, priority);
				break;
			}

			case 5:
			{
				i32 node = *this->field_358++;
				i32 speed = *this->field_358++;

				CVector pos;
				Trig_GetPosition(&pos, node);

				i32* pBlock = this->GetNewCommandBlock(7);
				pBlock[0] = 5;
				pBlock[1] = 7;
				pBlock[2] = pos.vx;
				pBlock[3] = pos.vy;
				pBlock[4] = pos.vz;
				pBlock[5] = speed;
				this->field_354 = 0;
				break;
			}

			case 6:
			{
				i32 anim = *this->field_358++;
				i32 duration = *this->field_358++;

				i32* pBlock = this->GetNewCommandBlock(5);
				pBlock[0] = 6;
				pBlock[1] = 5;
				pBlock[2] = anim;
				pBlock[3] = duration + this->field_80;
				break;
			}

			case 8:
			{
				i32 node = *this->field_358++;
				i32 duration = *this->field_358++;

				i32* pBlock = this->GetNewCommandBlock(5);
				pBlock[0] = 8;
				pBlock[1] = 5;
				pBlock[2] = node;
				pBlock[3] = duration + this->field_80;
				break;
			}

			case 10:
			{
				for (i32* pCur = this->field_35C; pCur;)
				{
					i32* pNext = reinterpret_cast<i32*>(pCur[pCur[1] - 1]);
					if (pCur[0] == 6)
						this->KillCommandBlock(pCur);
					pCur = pNext;
				}

				i32 node = *this->field_358++;

				CVector pos;
				Trig_GetPosition(&pos, node);

				i32* pBlock = this->GetNewCommandBlock(6);
				pBlock[0] = 10;
				pBlock[1] = 6;
				pBlock[2] = pos.vx;
				pBlock[3] = pos.vy;
				pBlock[4] = pos.vz;
				this->field_354 = 0;
				break;
			}

			case 11:
			{
				// jump to a node
				for (i32* pCur = this->field_35C; pCur;)
				{
					i32* pNext = reinterpret_cast<i32*>(pCur[pCur[1] - 1]);
					if (pCur[0] == 6)
						this->KillCommandBlock(pCur);
					pCur = pNext;
				}

				i32 node = *this->field_358++;

				CVector pos;
				Trig_GetPosition(&pos, node);
				i32 ground = Utils_GetGroundHeight(&pos, 0, 0x100, 0);
				if (ground != -1)
					pos.vy = ground - (this->field_21E << 12);

				i32 steps = 48;
				if (Trig_GetLevelID() == 0x501)
				{
					u32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST->mPos);
					if (dist < 1000)
						steps = 32;
					else if (dist > 5000)
						steps = 64;
				}

				this->CalculateJumpPositionArray(&pos, steps);

				i32* pBlock = this->GetNewCommandBlock(6);
				pBlock[0] = 11;
				pBlock[1] = 6;
				pBlock[2] = pos.vx;
				pBlock[3] = pos.vz;
				pBlock[4] = 0;
				this->field_354 = 0;
				this->RunAnim(7, 0, -1);
				break;
			}

			case 12:
			{
				// swing to a node, around the node it is linked to
				for (i32* pCur = this->field_35C; pCur;)
				{
					i32* pNext = reinterpret_cast<i32*>(pCur[pCur[1] - 1]);
					if (pCur[0] == 6)
						this->KillCommandBlock(pCur);
					pCur = pNext;
				}

				i32* pBlock = this->GetNewCommandBlock(5);
				i32 node = *this->field_358++;

				CVector pos;
				Trig_GetPosition(&pos, node);
				i32 ground = Utils_GetGroundHeight(&pos, 0, 0x100, 0);
				if (ground != -1)
					pos.vy = ground - (this->field_21E << 12);

				u16* pLinks = Trig_GetLinksPointer(node);
				print_if_false(*pLinks == 1, "SWINGVENOMTO target node should be linked to pivot node");
				i32 pivotNode = pLinks[1];

				CVector pivot;
				Trig_GetPosition(&pivot, pivotNode);

				CVector target;
				target.vx = 2 * pivot.vx - pos.vx;
				target.vy = pos.vy;
				target.vz = 2 * pivot.vz - pos.vz;
				this->CalculateJumpPositionArray(&target, 48);
				this->field_394 = 1;

				pBlock[0] = 12;
				pBlock[1] = 5;
				pBlock[2] = node;
				pBlock[3] = pivotNode;
				this->field_354 = 0;
				this->RunAnim(0xE, 0, -1);
				break;
			}

			case 13:
			{
				i32* pBlock = this->GetNewCommandBlock(3);
				pBlock[0] = 13;
				pBlock[1] = 3;
				this->field_218 |= 0x80;
				SFX_PlayPos(0x80F0, &this->mPos, 0);
				break;
			}

			case 14:
			{
				i32* pBlock = this->GetNewCommandBlock(3);
				pBlock[0] = 14;
				pBlock[1] = 3;
				this->field_218 |= 0x100;
				SFX_PlayPos(0x80F1, &this->mPos, 0);
				if (Trig_GetLevelID() == 0x501)
					this->field_218 |= 0x1000;
				break;
			}

			case 15:
			{
				i32 anim = *this->field_358++;

				i32* pBlock = this->GetNewCommandBlock(3);
				pBlock[0] = 15;
				pBlock[1] = 3;
				this->field_354 = 0;
				if (this->mAnim != anim)
					this->RunAnim(8, 0, -1);
				break;
			}

			case 16:
				this->field_364 = *this->field_358++;
				break;

			case 255:
				this->field_354 = 0;
				break;
		}
	}

	i32* pBlock = this->field_35C;
	while (pBlock)
	{
		switch (pBlock[0])
		{
			case 2:
			{
				// run to a point on the ground
				CVector target;
				target.vx = pBlock[2];
				target.vy = 0;
				target.vz = pBlock[3];

				if (Utils_XZDist(&target, &this->mPos) < 64)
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
					this->field_354 = 1;
					this->RunAnim(6, 0, -1);
				}
				else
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

					if (Trig_GetLevelID() == 0x501)
					{
						i32 speed = 14;
						u32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST->mPos);
						if (dist < 1000)
							speed = 18;
						else if (dist > 5000)
							speed = 10;
						Utils_GetVecFromMagDir(&this->mVel, speed, &aim);
					}
					else
					{
						Utils_GetVecFromMagDir(&this->mVel, 14, &aim);
					}

					Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, aim, 8);

					if (this->mAnim == 4 && this->mAnimFinished)
						this->CycleAnim(5, 1);

					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				break;
			}

			case 5:
			{
				// fly to a point
				CVector target;
				target.vx = pBlock[2];
				target.vy = pBlock[3];
				target.vz = pBlock[4];
				i32 speed = pBlock[5];

				if (static_cast<i32>(Utils_Dist(target, this->mPos)) < 64)
				{
					pBlock = this->KillCommandBlock(pBlock);
					this->field_354 = 1;
				}
				else
				{
					CVector dir = (target - this->mPos) >> 12;
					VectorNormal(reinterpret_cast<VECTOR*>(&dir), reinterpret_cast<VECTOR*>(&this->mVel));
					this->mVel *= speed;
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				break;
			}

			case 6:
			{
				// play an animation for a while
				i32 anim = pBlock[2];
				i32 left = pBlock[3] - this->field_80;
				if (left >= 0)
				{
					pBlock[3] = left;
					if (this->mAnimFinished || this->mAnim != anim)
						this->RunAnim(anim, 0, -1);
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				else
				{
					pBlock = this->KillCommandBlock(pBlock);
				}
				break;
			}

			case 8:
			{
				// look at a node for a while
				i32 left = pBlock[3] - this->field_80;
				if (left >= 0)
				{
					this->mFlags |= 4;
					pBlock[3] = left;
					this->field_360 = pBlock[2];
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				else
				{
					pBlock = this->KillCommandBlock(pBlock);
					this->field_360 = 0;
				}
				break;
			}

			case 10:
			{
				CVector target;
				target.vx = pBlock[2];
				target.vy = pBlock[3];
				target.vz = pBlock[4];

				if (Utils_XZDist(&target, &this->mPos) < 64)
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
					this->field_354 = 1;
				}
				else
				{
					CVector from = this->mPos;

					CSVector aim;
					aim.vx = 0;
					aim.vy = 0;
					aim.vz = 0;
					Utils_CalcAim(&aim, &from, &target);
					Utils_GetVecFromMagDir(&this->mVel, 3, &aim);
					Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, aim, 8);
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				break;
			}

			case 11:
				// jumping along the position array
				print_if_false(this->mAnim == 7, "Bad anim");

				if (this->mFrame <= 3)
				{
					CVector from;
					from.vx = this->mPos.vx;
					from.vy = 0;
					from.vz = this->mPos.vz;

					CVector target;
					target.vx = pBlock[2];
					target.vy = 0;
					target.vz = pBlock[3];

					CSVector aim;
					aim.vx = 0;
					aim.vy = 0;
					aim.vz = 0;
					Utils_CalcAim(&aim, &from, &target);
					Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, aim, 8);
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				else if (pBlock[4])
				{
					// landed, wait for the end of the animation
					if (this->mAnimFinished)
					{
						pBlock = this->KillCommandBlock(pBlock);
						this->field_354 = 1;
					}
					else
					{
						pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
					}
				}
				else
				{
					u8 landed = 0;
					this->field_394 += this->field_80;
					if (this->field_394 >= static_cast<u32>(this->field_38C))
					{
						landed = 1;
						this->field_394 = this->field_38C - 1;
					}

					this->mPos = this->field_390[this->field_394];

					if (landed)
					{
						Mem_Delete(this->field_390);
						this->field_390 = 0;
						pBlock[4] = 1;
						this->mVel.vz = 0;
						this->mVel.vy = 0;
						this->mVel.vx = 0;
						this->mAngVel.vz = 0;
						this->mAngVel.vy = 0;
						this->mAngVel.vx = 0;
						this->mAngAcc.vz = 0;
						this->mAngAcc.vy = 0;
						this->mAngAcc.vx = 0;
					}
					else
					{
						if (this->mFrame > 14)
							this->mFrame = 14;

						CVector from;
						from.vx = this->mPos.vx;
						from.vy = 0;
						from.vz = this->mPos.vz;

						CVector target;
						target.vx = pBlock[2];
						target.vy = 0;
						target.vz = pBlock[3];

						CSVector aim;
						aim.vx = 0;
						aim.vy = 0;
						aim.vz = 0;
						Utils_CalcAim(&aim, &from, &target);
						Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, aim, 8);
					}

					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				}
				break;

			case 12:
				// jump up to the web line, then swing
				if (this->field_394)
				{
					u8 caught = 0;
					u32 count = this->field_38C;
					this->field_394 += this->field_80;
					if (this->field_394 >= count)
					{
						caught = 1;
						this->field_394 = count - 1;
					}
					else
					{
						CVector from;
						from.vx = this->mPos.vx;
						from.vy = 0;
						from.vz = this->mPos.vz;

						CVector end;
						end.vx = this->field_390[count - 1].vx;
						end.vy = 0;
						end.vz = this->field_390[count - 1].vz;

						CSVector aim;
						aim.vx = 0;
						aim.vy = 0;
						aim.vz = 0;
						Utils_CalcAim(&aim, &from, &end);
						Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, aim, 8);
					}

					this->mPos = this->field_390[this->field_394];

					if (caught)
					{
						this->field_394 = 0;
						Mem_Delete(this->field_390);
						this->field_390 = 0;

						// not used, the original computes it too
						CVector target;
						Trig_GetPosition(&target, pBlock[2]);

						CVector pivot;
						Trig_GetPosition(&pivot, pBlock[3]);
						i32 length = Utils_Dist(this->mPos, pivot);

						CVector up;
						up.vx = (this->mPos.vx - pivot.vx) >> 12;
						up.vy = (this->mPos.vy - pivot.vy) >> 12;
						up.vz = (this->mPos.vz - pivot.vz) >> 12;

						CVector down;
						down.vx = 0;
						down.vy = -4096;
						down.vz = 0;

						CVector side;
						CVector forward;
						VectorNormal(reinterpret_cast<VECTOR*>(&up), reinterpret_cast<VECTOR*>(&up));
						gte_ldopv1(reinterpret_cast<VECTOR*>(&up));
						gte_ldopv2(reinterpret_cast<VECTOR*>(&down));
						gte_op12();
						gte_stlvnl(reinterpret_cast<VECTOR*>(&side));
						VectorNormal(reinterpret_cast<VECTOR*>(&side), reinterpret_cast<VECTOR*>(&side));
						gte_ldopv1(reinterpret_cast<VECTOR*>(&up));
						gte_ldopv2(reinterpret_cast<VECTOR*>(&side));
						gte_op12();
						gte_stlvnl(reinterpret_cast<VECTOR*>(&forward));

						MATRIX basis;
						basis.m[0][0] = side.vx;
						basis.m[1][0] = side.vy;
						basis.m[2][0] = side.vz;
						basis.m[0][1] = up.vx;
						basis.m[1][1] = up.vy;
						basis.m[2][1] = up.vz;
						basis.m[0][2] = forward.vx;
						basis.m[1][2] = forward.vy;
						basis.m[2][2] = forward.vz;

						delete this->field_398;
						this->field_398 = new CSwinger(&pivot, length, &basis, &down);
						this->RunAnim(0xF, 0, -1);
					}
				}
				else
				{
					print_if_false(this->field_398 != 0, "No swinger for Venom");
					CSwinger_GetCurrentParams(reinterpret_cast<i32*>(this->field_398), &this->mPos);

					CVector hand;
					SHook hook;
					hook.Part.vx = 0;
					hook.Part.vy = 0;
					hook.Part.vz = 0;
					hook.Offset = 14;
					M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&hand), this, &hook);
					this->field_398->SetRenderEnd(hand);

					if (this->field_398->IsOneTimeToDie())
					{
						Trig_GetPosition(&this->mPos, pBlock[2]);
						delete this->field_398;
						this->field_398 = 0;
						pBlock = this->KillCommandBlock(pBlock);
						this->field_354 = 1;
						break;
					}

					CVector from;
					from.vx = this->mPos.vx;
					from.vy = 0;
					from.vz = this->mPos.vz;

					CVector target;
					Trig_GetPosition(&target, pBlock[2]);

					CSVector aim;
					aim.vx = 0;
					aim.vy = 0;
					aim.vz = 0;
					Utils_CalcAim(&aim, &from, &target);
					Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, aim, 8);
				}

				pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				break;

			case 13:
				// wait for the fade in
				if (this->field_218 & 0x80)
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				else
					pBlock = this->KillCommandBlock(pBlock);
				break;

			case 14:
				// wait for the fade out
				if (this->field_218 & 0x100)
					pBlock = reinterpret_cast<i32*>(pBlock[pBlock[1] - 1]);
				else
					pBlock = this->KillCommandBlock(pBlock);
				break;

			case 15:
				// wait for the script to be triggered
				if (this->mInputFlags & 1)
				{
					this->mInputFlags &= ~1;
					pBlock = this->KillCommandBlock(pBlock);
					this->field_354 = 1;
					if (*gCompassStatus)
						*gCompassFlashTimer = 300;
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

	if (!this->field_35C && !this->field_354)
		this->field_34D = 0;
}

// @NotOk
// Behaviour follows the original (0x4eb530). 94 mnemonic diffs left.
// The l5 chase state: run the node script, pick another state when it ends.
void CVenom::FollowDirections(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_34D = 1;
			this->field_354 = 1;
			this->dumbAssPad = 1;
			break;

		case 1:
			break;

		default:
			print_if_false(0, "Unknown substate");
			return;
	}

	i32 level = Trig_GetLevelID();

	// l5a1: tell the level when Spidey falls too far behind
	if (level == 0x501 && !(this->field_218 & 0x400) && G_DIFFICULTY_LEVEL)
	{
		i32 dist = Utils_XZDist(&this->mPos, &G_MECHLIST->mPos);
		i32 limit = G_DIFFICULTY_LEVEL == 2 ? 7500
			: G_DIFFICULTY_LEVEL == 1 ? 9000 : 6000;

		if (dist > limit)
		{
			this->field_218 |= 0x400;
			this->PulseL6A4Node(1);
		}
	}

	if (this->field_34D)
	{
		this->SynthesizeAnalogueInput();
		return;
	}

	this->field_31C.bothFlags = 1;
	this->dumbAssPad = 0;

	if (level == 0x502)
	{
		G_MECHLIST_PLAYER->SetFocusLockTarget(this);
	}
	else if (level == 0x604)
	{
		print_if_false(this->field_3CC > 2, "Error");

		if (this->field_34C == 1
				&& static_cast<CSwitch*>(this->field_3D0[2])->field_100 == 1)
		{
			static_cast<CSwitch*>(this->field_3D0[2])->Flick();
		}

		this->field_338 = 0xE000;
		G_MECHLIST_PLAYER->SetFocusLockTarget(this);
	}
	else
	{
		this->Die(0);
	}
}

// @NotOk
// Behaviour follows the original (0x4ec040). 572 mnemonic diffs left.
void CVenom::AI(void)
{
	if (this->field_388)
	{
		this->field_388 -= this->field_80;
		if (this->field_388 < 0)
			this->field_388 = 0;
	}

	if (this->field_218 & 0x8000)
	{
		this->field_330 = 15;
		Panel_CreateCompass(&this->mPos);
	}

	if (this->mAnim == 5)
	{
		if (this->mFrame < 7)
		{
			this->mFootstepFlags = 0;
		}
		else if (this->mFrame < 17 && !(this->mFootstepFlags & 1))
		{
			this->mFootstepFlags |= 1;
			this->PlayNextFootstepSFX();
		}
		else if (this->mFrame >= 17 && !(this->mFootstepFlags & 2))
		{
			this->mFootstepFlags |= 2;
			this->PlayNextFootstepSFX();
		}
	}

	if (this->field_398)
		this->field_398->AI();

	this->DoPhysics();

	CMessage* pMsg = this->pMessage;
	if (pMsg)
	{
		do
		{
			if (this->field_31C.bothFlags != 0x1000)
			{
				switch (pMsg->field_14)
				{
					case 5:
						// trapped in web
						if (this->field_31C.bothFlags != 0x400)
						{
							this->field_218 &= ~7;
							this->mVel.vz = 0;
							this->mVel.vy = 0;
							this->mVel.vx = 0;
							this->field_31C.bothFlags = 0x400;
							this->dumbAssPad = 0;
						}
						else
						{
							this->field_1F8 = 0;
							this->dumbAssPad = 2;
						}
						break;

					case 6:
						// web tug
						this->field_31C.bothFlags = 0x2000;
						this->dumbAssPad = 0;
						break;

					case 14:
						if (this->field_104.pWhatever)
						{
							CTrapWebEffect* pWeb = static_cast<CTrapWebEffect*>(
									Mem_RecoverPointer(&this->field_104));
							if (pWeb)
								pWeb->Burst();
							this->field_104.pWhatever = 0;
						}
						break;

					case 15:
						if (this->field_10C.pWhatever)
						{
							CTrapWebEffect* pWeb = static_cast<CTrapWebEffect*>(
									Mem_RecoverPointer(&this->field_10C));
							if (pWeb)
								pWeb->Burst();
							this->field_10C.pWhatever = 0;
						}
						break;
				}
			}

			pMsg->field_10 |= 1;
			pMsg = pMsg->mNext;
		}
		while (pMsg);

		this->CleanUpMessages(0, 0);
	}

	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}

	switch (this->field_31C.bothFlags)
	{
		case 1:
			this->Wait();
			break;
		case 2:
			this->LookingToAttack();
			break;
		case 4:
			this->Walkabout();
			break;
		case 8:
			this->GoToSwitch();
			break;
		case 0x10:
			this->Jump();
			break;
		case 0x20:
			this->EnterFightMode();
			break;
		case 0x40:
			this->ImmediateAttack();
			break;
		case 0x80:
			this->GetWithinAttackRange();
			break;
		case 0x100:
			this->StretchGrabChokeDropAttack();
			break;
		case 0x200:
			this->WebYankAndPunchAttack();
			break;
		case 0x400:
			this->GetTrapped();
			break;
		case 0x800:
			this->TakeHit();
			break;
		case 0x1000:
			this->VenomDie();
			break;

		case 0x2000:
			// web tugged
			switch (this->dumbAssPad)
			{
				case 0:
					this->field_218 &= ~7;
					this->mVel.vz = 0;
					this->mVel.vy = 0;
					this->mVel.vx = 0;
					this->dumbAssPad++;
				case 1:
					// set by TugImpulse
					if (this->field_218 & 0x200)
					{
						this->field_218 &= ~0x200;

						if (this->field_10C.pWhatever)
						{
							CTrapWebEffect* pWeb = static_cast<CTrapWebEffect*>(
									Mem_RecoverPointer(&this->field_10C));
							if (pWeb)
								pWeb->Burst();
							this->field_10C.pWhatever = 0;
						}

						this->field_31C.bothFlags = 32;
						this->dumbAssPad = 0;
					}
					break;
			}
			break;

		case 0x4000:
			this->FollowDirections();
			break;

		case 0x8000:
			// lost sight of Spidey, look around
			switch (this->dumbAssPad)
			{
				case 0:
					this->field_218 &= ~7;
					this->mVel.vz = 0;
					this->mVel.vy = 0;
					this->mVel.vx = 0;
					this->RunAnim(8, 0, -1);
					this->dumbAssPad++;
					break;

				case 1:
					if (this->mAnimFinished)
					{
						this->field_31C.bothFlags = 32;
						this->dumbAssPad = 0;
					}
					break;

				default:
					print_if_false(0, "Unknown substate!");
					break;
			}
			break;

		default:
			print_if_false(0, "Unknown state");
			break;
	}

	if (this->field_330 > this->field_80)
	{
		this->field_330 -= this->field_80;
		if (!this->field_334)
			this->field_334 = new CVenomElectrified(this);
	}
	else
	{
		this->field_330 = 0;
		if (this->field_334)
		{
			delete this->field_334;
			this->field_334 = 0;
		}
	}

	// fade out and in, he does it to move around
	if (this->field_218 & 0x100)
	{
		print_if_false(!(this->field_218 & 0x80), "Both fade flags set");

		this->field_45C += this->field_80;
		this->mCBodyFlags &= ~0x10;
		this->field_458 = 0;
		this->mRMinor = 0;

		if (this->field_45C < 50)
		{
			this->OutlineOn();
			this->field_3AC += 2 * this->field_80;
			if (this->field_3AC > 255)
				this->field_3AC = 255;
			this->SetOutlineRGB(this->field_3AC / 2, this->field_3AC / 2, this->field_3AC);
			this->SetOutlineSemiTransparent();
		}
		else
		{
			this->field_454 -= 4 * this->field_80;
			this->mFlags = (this->mFlags & ~0x80) | 0xC00;

			if (this->field_454 <= 0)
			{
				this->field_454 = 0;
				this->SetOutlineSemiTransparent();
				this->field_3AC -= 2 * this->field_80;
				if (this->field_3AC < 0)
				{
					this->OutlineOff();
					this->mFlags |= 1;
					this->field_218 &= ~0x100;
					this->field_3AC = 0;
					this->field_45C = 0;
					this->field_33D = 0;
				}
				else
				{
					this->SetOutlineRGB(this->field_3AC / 2, this->field_3AC / 2, this->field_3AC);
				}
			}

			this->mRGB = this->field_454 | ((this->field_454 | (this->field_454 << 8)) << 8);
		}
	}
	else if (this->field_218 & 0x80)
	{
		print_if_false(!(this->field_218 & 0x100), "Both fade flags set");

		this->mFlags &= ~1;
		this->field_458 += this->field_80;
		this->field_33D = 1;
		this->field_45C = 0;

		if (this->field_458 < 50)
		{
			this->mFlags |= 0xC00;
			this->OutlineOn();
			this->field_3AC += 2 * this->field_80;
			if (this->field_3AC > 255)
				this->field_3AC = 255;
			this->SetOutlineRGB(this->field_3AC / 2, this->field_3AC / 2, this->field_3AC);
			this->SetOutlineSemiTransparent();
		}
		else if (this->mFlags & 0x800)
		{
			this->field_454 += 4 * this->field_80;
			this->mRMinor = 192;

			if (this->field_454 >= 255)
			{
				this->field_454 = 255;
				this->mFlags = (this->mFlags & ~0x800) | 0x480;

				if (Trig_GetLevelID() == 0x502 || Trig_GetLevelID() == 0x604)
					G_MECHLIST_PLAYER->SetFocusLockTarget(this);
			}
			else
			{
				this->mRGB = this->field_454 | ((this->field_454 | (this->field_454 << 8)) << 8);
			}

			this->field_3AC = 128;
			this->SetOutlineRGB(this->field_3AC, this->field_3AC, this->field_3AC);
		}
		else
		{
			this->SetOutlineSemiTransparent();
			this->field_3AC -= 2 * this->field_80;
			if (this->field_3AC < 0)
			{
				this->OutlineOff();
				this->mCBodyFlags |= 0x10;
				this->field_218 &= ~0x80;
				this->mFlags &= ~0x800;
				this->field_3AC = 0;
				this->field_458 = 0;
			}
			else
			{
				this->SetOutlineRGB(this->field_3AC / 2, this->field_3AC / 2, this->field_3AC);
			}
		}
	}

	// turn the head to the node he is told to look at
	CSVector look;
	look.vx = 0;
	look.vy = 0;
	look.vz = 0;

	if (this->field_360)
	{
		SHook head;
		head.Part.vx = 0;
		head.Part.vy = 0;
		head.Part.vz = 0;
		head.Offset = 16;

		CVector headPos;
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&headPos), this, &head);

		CVector nodePos;
		Trig_GetPosition(&nodePos, this->field_360);

		MATRIX transposed;
		M3dMaths_TransposeMatrix1(&this->mTransform, &transposed);
		gte_SetRotMatrix(&transposed);

		nodePos.vx = (nodePos.vx - headPos.vx) >> 12;
		nodePos.vy = (nodePos.vy - headPos.vy) >> 12;
		nodePos.vz = (nodePos.vz - headPos.vz) >> 12;
		gte_ldlvl(reinterpret_cast<VECTOR*>(&nodePos));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&nodePos));

		CVector origin;
		nodePos <<= 12;
		Utils_CalcAim(&look, &origin, &nodePos);
	}

	if (!this->mpJoints)
		this->ApplyPose(gVenomStretchPose);

	i16* pPose = reinterpret_cast<i16*>(this->mpJoints);

	i32 turn = look.vx - pPose[18];
	if (turn > 2048)
		turn -= 4096;
	else if (turn < -2048)
		turn += 4096;
	if (turn)
	{
		if (turn > 48)
			turn = 48;
		else if (turn < -48)
			turn = -48;
		pPose[18] += turn;
	}

	pPose = reinterpret_cast<i16*>(this->mpJoints);
	turn = look.vy - pPose[19];
	if (turn > 2048)
		turn -= 4096;
	else if (turn < -2048)
		turn += 4096;
	if (turn)
	{
		if (turn > 48)
			turn = 48;
		else if (turn < -48)
			turn = -48;
		pPose[19] += turn;
	}

	if ((this->mFlags & 4)
			&& this->field_34D
			&& !(reinterpret_cast<i16*>(this->mpJoints)[19] | reinterpret_cast<i16*>(this->mpJoints)[18]))
	{
		this->mFlags &= ~4;
	}

	if (this->mFlags & 4)
		this->ApplyPose(gVenomStretchPose);
	else
		M3d_BuildTransform(this);

	if (this->mAnim == 7)
		this->field_430 = Utils_GetGroundHeight(&this->mPos, 0, 0x2000, 0);
	else
		this->field_430 = this->mPos.vy + (this->field_21E << 12);

	this->DoMGSShadow();

	// l6a4: the open switches raise the water
	if (this->field_33C)
	{
		i32 open = 0;
		this->field_3B8 = 0;

		for (u32 i = 0; i < this->field_3CC; i++)
		{
			i32 state = static_cast<CSwitch*>(this->field_3D0[i])->field_100;
			if (state == 1)
				this->field_3B8 |= state << i;
			else if (state == 2)
				open++;
		}

		i32 rise;
		if (G_DIFFICULTY_LEVEL == 2)
			rise = (open * this->field_80) << 6;
		else if (G_DIFFICULTY_LEVEL == 1 || G_DIFFICULTY_LEVEL == 0)
			rise = (open * this->field_80) << 5;
		else
			rise = open * this->field_80 * 72;

		this->field_338 += rise;
		if (this->field_338 > 0x39000)
		{
			this->field_338 = 0x39000;
			this->PulseL6A4Node(1);
		}

		this->AdjustWaterModel();
	}
}

void validate_CVenom(void){
	VALIDATE_SIZE(CVenom, 0x468);

	VALIDATE(CVenom, mFootstepFlags, 0x324);
	VALIDATE(CVenom, field_328, 0x328);
	VALIDATE(CVenom, field_32C, 0x32C);
	VALIDATE(CVenom, field_330, 0x330);
	VALIDATE(CVenom, field_334, 0x334);
	VALIDATE(CVenom, field_338, 0x338);
	VALIDATE(CVenom, field_33C, 0x33C);
	VALIDATE(CVenom, field_33D, 0x33D);
	VALIDATE(CVenom, field_340, 0x340);
	VALIDATE(CVenom, field_348, 0x348);
	VALIDATE(CVenom, field_34C, 0x34C);
	VALIDATE(CVenom, field_34D, 0x34D);
	VALIDATE(CVenom, field_350, 0x350);
	VALIDATE(CVenom, field_354, 0x354);
	VALIDATE(CVenom, field_358, 0x358);
	VALIDATE(CVenom, field_35C, 0x35C);
	VALIDATE(CVenom, field_360, 0x360);
	VALIDATE(CVenom, field_364, 0x364);
	VALIDATE(CVenom, field_368, 0x368);
	VALIDATE(CVenom, field_36C, 0x36C);
	VALIDATE(CVenom, field_370, 0x370);
	VALIDATE(CVenom, field_374, 0x374);
	VALIDATE(CVenom, field_378, 0x378);
	VALIDATE(CVenom, field_37C, 0x37C);
	VALIDATE(CVenom, field_388, 0x388);
	VALIDATE(CVenom, field_38C, 0x38C);
	VALIDATE(CVenom, field_390, 0x390);
	VALIDATE(CVenom, field_394, 0x394);
	VALIDATE(CVenom, field_398, 0x398);
	VALIDATE(CVenom, field_39C, 0x39C);
	VALIDATE(CVenom, field_3A0, 0x3A0);
	VALIDATE(CVenom, field_3AC, 0x3AC);
	VALIDATE(CVenom, field_3B0, 0x3B0);
	VALIDATE(CVenom, field_3B4, 0x3B4);
	VALIDATE(CVenom, field_3B8, 0x3B8);
	VALIDATE(CVenom, field_3BC, 0x3BC);
	VALIDATE(CVenom, field_3CC, 0x3CC);
	VALIDATE(CVenom, field_3D0, 0x3D0);
	VALIDATE(CVenom, field_3E0, 0x3E0);
	VALIDATE(CVenom, field_3E4, 0x3E4);
	VALIDATE(CVenom, field_3E8, 0x3E8);
	VALIDATE(CVenom, field_3F4, 0x3F4);
	VALIDATE(CVenom, field_3F8, 0x3F8);
	VALIDATE(CVenom, field_3FC, 0x3FC);
	VALIDATE(CVenom, field_400, 0x400);
	VALIDATE(CVenom, field_40C, 0x40C);
	VALIDATE(CVenom, field_418, 0x418);
	VALIDATE(CVenom, field_424, 0x424);
	VALIDATE(CVenom, field_428, 0x428);
	VALIDATE(CVenom, field_42C, 0x42C);
	VALIDATE(CVenom, field_430, 0x430);
	VALIDATE(CVenom, field_434, 0x434);
	VALIDATE(CVenom, field_438, 0x438);
	VALIDATE(CVenom, field_43C, 0x43C);
	VALIDATE(CVenom, field_440, 0x440);
	VALIDATE(CVenom, field_444, 0x444);
	VALIDATE(CVenom, field_448, 0x448);
	VALIDATE(CVenom, field_44C, 0x44C);
	VALIDATE(CVenom, field_450, 0x450);
	VALIDATE(CVenom, field_454, 0x454);
	VALIDATE(CVenom, field_458, 0x458);
	VALIDATE(CVenom, field_45C, 0x45C);
	VALIDATE(CVenom, field_460, 0x460);
	VALIDATE(CVenom, field_464, 0x464);

	VALIDATE_VTABLE(CVenom, EnterWaitState, 17);
	VALIDATE_VTABLE(CVenom, ExitWaitState, 18);
}

void validate_CVenomWrap(void)
{
	VALIDATE_SIZE(CVenomWrap, 0x5C);

	VALIDATE(CVenomWrap, field_3C, 0x3C);
	VALIDATE(CVenomWrap, mpQuads, 0x44);
	VALIDATE(CVenomWrap, mpHooks, 0x54);
	VALIDATE(CVenomWrap, mRadius, 0x58);
}

void validate_CVenomElectrified(void)
{
	VALIDATE_SIZE(CVenomElectrified, 0x48);

	VALIDATE(CVenomElectrified, field_3C, 0x3C);
	VALIDATE(CVenomElectrified, field_44, 0x44);
}

void validate_CVenomHitSpark(void)
{
	VALIDATE_SIZE(CVenomHitSpark, 0x84);
}

#include "my_patch.h"

// @Bogus
void patch_venom(void)
{
	// Not hooked, and why:
	//
	// CVenom::CVenom (0x4E9600) and Venom_CreateVenom (0x4E7D90, which is
	// just "new CVenom"). The exe's CVenom vtable (0x53C6B8, 19 slots) has
	// CVenom_AI (0x4EC040) in slot 2 and CVenom_Hit (0x4EB7F0) in slot 3.
	// Our CVenom declares neither, so hooking the constructor would stamp a
	// vtable where both fall back to CBaddy and the boss would stop
	// thinking and stop reacting to hits. Venom_RelocatableModuleInit
	// (0x4E7D30) is skipped for the same reason: all it does is install
	// Venom_CreateVenom's address into the reloc table.
	//
	// CVenom::Shouldnt_DoPhysics_Be_Virtual is the 5 byte jump thunk at
	// 0x4EBDC0, too short for a 6 byte hook (and patching it would run into
	// CVenom_DoPhysics at 0x4EBDD0, which is hooked below anyway).
	//
	// CVenomHitSpark::Move shares its body with CCarnageHitSpark::Move
	// (0x41A240, link folded); carnage.cpp already hooks that address.
	//
	// CVenomWrap::Die, CVenomElectrified::CVenomElectrified,
	// CVenom::PlayNextFootstepSFX and CVenom::GetTargetPosFromNode have no
	// address of their own in the PC build, the compiler inlined them into
	// their callers (CVenom_AI and CVenom::ScanNodesForJumpTarget).
	PATCH_PUSH_RET(0x004E7D50, Venom_RelocatableModuleClear);
	PATCH_PUSH_RET(0x004E7E10, Venom_DisplayProgressBar);

	PATCH_PUSH_RET_POLY(0x004E8990, CVenomHitSpark::CVenomHitSpark, "??0CVenomHitSpark@@QAE@PBVCVector@@@Z");
	PATCH_PUSH_RET_POLY(0x004E8D60, CVenomHitSpark::~CVenomHitSpark, "??1CVenomHitSpark@@UAE@XZ");

	PATCH_PUSH_RET_POLY(0x004E9960, CVenom::~CVenom, "??1CVenom@@UAE@XZ");

	PATCH_PUSH_RET(0x004EB690, CVenom::ResolveSwitchNodes);
	PATCH_PUSH_RET(0x004EBDD0, CVenom::DoPhysics);

	PATCH_PUSH_RET_POLY(0x004ECED0, CVenom::EnterWaitState, "?EnterWaitState@CVenom@@UAEXXZ");
	PATCH_PUSH_RET_POLY(0x004ECF00, CVenom::ExitWaitState, "?ExitWaitState@CVenom@@UAEXII@Z");

	PATCH_PUSH_RET(0x004ED330, CVenom::VenomDie);

	PATCH_PUSH_RET_POLY(0x004EF6A0, CVenom::TugImpulse, "?TugImpulse@CVenom@@UAEEPAVCVector@@00@Z");
	PATCH_PUSH_RET_POLY(0x004F0E90, CVenom::CreateCombatImpactEffect, "?CreateCombatImpactEffect@CVenom@@UAEXPAVCVector@@H@Z");

	PATCH_PUSH_RET(0x004F0F00, CVenom::PulseL6A4Node);
	PATCH_PUSH_RET(0x004F0FB0, CVenom::AdjustWaterModel);
}
