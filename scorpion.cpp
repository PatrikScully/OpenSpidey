#include "scorpion.h"
#include "validate.h"
#include "ai.h"
#include "ps2lowsfx.h"
#include "utils.h"
#include "web.h"
#include "ps2redbook.h"
#include "reloc.h"
#include "spidey.h"
#include "camera.h"
#include "panel.h"
#include "m3dutils.h"
#include "spool.h"
#include "ps2m3d.h"
#include "exp.h"
#include "effects.h"
#include "my_assert.h"
#include "ps2funcs.h"
#include "bit.h"
#include "mem.h"
#include "m3dcolij.h"
#include "m3dzone.h"
#include "trig.h"
#include "chunk.h"
#include "manipob.h"
#include "jonah.h"
#include "message.h"
#include "music.h"
#include <cstring>


// Fixed game address (no idb_globals.txt entry). Holds the compiled SLight
// record the (0x483290/0x483450) constructors point mpLight at. Read
// directly from the exe at 0x5523D0 and reproduced here as a repo-local
// initializer, the same pattern as M3d_RhinoLight/M3d_JonahLight etc.
// (LightMatrix/BackColor/ColorMatrix values are exactly rhino's divided by
// 1.5, so the two creatures likely share a common base light scaled per
// model, but we only have hard evidence for this one address.)
// Stays repo-local on purpose: the initialiser below matches the exe bytes at
// 0x005523D0 exactly, and no function in the binary writes that range, so both
// copies hold the same constants.
EXPORT SLight M3d_ScorpionLight =
{
  { { -2430, -2228, -2430 }, { 2509, -2896, 1447 }, { -648, -3711, -1607 } },
  0,
  { { 3200, 1040, 2048 }, { 2720, 1600, 1920 }, { 2400, 2560, 2048 } },
  0,
  { 1200, 1200, 960 }
};

// Fixed game address (no idb_globals.txt entry). Two-element i32 array read
// by the (i16*,i32) ctor into field_294.Int/field_298.Int (same pattern as
// gRhinoStrangeInitData in rhino.cpp, gJonahSetup in jonah.cpp etc). Bytes
// read from the exe: gScorpionSetup[0] packs {1,2,21,22} (field_294.Bytes),
// gScorpionSetup[1] is 0 (field_298.Bytes all 0).
static i32 * const gScorpionSetup = reinterpret_cast<i32*>(0x00552160);

// @Ok
// checked against the disasm (0x483450, 924 bytes per prototypes.json) and
// the IDA Hex-Rays decompile. Both this ctor and CScorpion::CScorpion(void)
// start with a real call to the CBaddy base constructor (matches the C++
// base-class init, no explicit code needed) then construct the CVector
// members and the two CItem sub-objects (field_3F8, field_440), set the
// vtable (automatic), call
// InitItem("scorpion"), OR in mFlags/0x480, point mpLight at
// M3d_ScorpionLight, mark both embedded CItem sub-objects' mRegion as 0xFF,
// then (this ctor only) attach to BaddyList, set field_1F4/mNode from a3,
// mType=310, CycleAnim(2,1), field_2A8|=0x2022001, field_194=0xFE0000 (a
// flag constant, not a real address, confirmed via raw disasm bytes: both
// 0xFE0000 and 0x2022001 are below the module's imagebase so IDA's "offset
// unk_XXX" rendering is just its immediate-vs-address heuristic guessing
// wrong), field_21E=100, mRMinor=175, field_230=0, field_216=32,
// mPushVal=64, field_31C.bothFlags=0, mHealth from
// Utils_GetValueFromDifficultyLevel(900,900,900,900) (same value at every
// difficulty), field_294/298 from gScorpionSetup, ParseScript(pCursor),
// Panel_CreateHealthBar(this,310), field_C0C=0.
CScorpion::CScorpion(i16 *a2, i32 a3)
{
	i16 *pCursor = this->SquirtAngles(this->SquirtPos(a2));

	this->InitItem("scorpion");
	this->mFlags |= 0x480;
	this->mpLight = &M3d_ScorpionLight;

	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));

	this->field_1F4 = a3;
	this->mNode = static_cast<u16>(a3);
	this->mType = 310;

	this->CycleAnim(2, 1);

	this->field_3F8.mRegion = 0xFF;
	this->field_440.mRegion = 0xFF;

	this->field_2A8 |= 0x2022001;
	this->field_194 = 0xFE0000;

	this->field_21E = 100;
	this->mRMinor = 175;
	this->field_230 = 0;
	this->field_216 = 32;
	this->mPushVal = 64;
	this->field_31C.bothFlags = 0;

	this->mType = 310;

	this->mHealth = static_cast<i16>(Utils_GetValueFromDifficultyLevel(900, 900, 900, 900));

	this->field_294.Int = gScorpionSetup[0];
	this->field_298.Int = gScorpionSetup[1];

	this->ParseScript(reinterpret_cast<u16*>(pCursor));

	Panel_CreateHealthBar(this, 310);

	this->field_C0C = 0;
}

// @Ok
// same shape as the other ctor above (0x483290, 516 bytes), minus the
// parts that depend on the (i16*, i32) args (no AttachTo, no
// field_1F4/mNode, no CycleAnim, no field_2A8/field_21E/mRMinor/field_230/
// field_216/mPushVal/field_31C/mHealth/field_294/298/ParseScript/
// Panel_CreateHealthBar/field_C0C). Checked against the disasm and decompile
// the same way as the (i16*,i32) ctor above.
CScorpion::CScorpion(void)
{
	this->InitItem("scorpion");
	this->mFlags |= 0x480;
	this->mpLight = &M3d_ScorpionLight;

	this->field_3F8.mRegion = 0xFF;
	this->field_440.mRegion = 0xFF;

	this->mType = 310;

	this->field_194 = 0xFE0000;
}


// @NotOk
// 0x489660. Behaviour follows the original. A cubic Bezier curve through the
// four points at pCtrl, n points in pOut (world units, pCtrl is >> 12).
// 45 mnemonic diffs left.
void CScorpion::UniformCurveTesselator(CVector* pCtrl, u32 n, CVector* pOut)
{
	u32 step = 0x1000 / (n - 1);

	pOut[0] = pCtrl[0] << 12;
	pOut[n - 1] = pCtrl[3] << 12;
	pOut++;

	if (n - 1 > 1)
	{
		i32 t = step;
		i32 inv = 0x1000 - step;

		for (u32 k = n - 2; k; k--)
		{
			i32 weight = (((inv * inv) >> 12) * inv) >> 12;
			CVector sum;

			for (u32 j = 0; j < 4; j++)
			{
				gte_ldlvl(reinterpret_cast<VECTOR*>(&pCtrl[j]));
				gte_lddp(weight);
				gte_gpf0();

				// the weight of the next point
				switch (j)
				{
					case 0:
						weight = (3 * (((inv * inv) >> 12) * t)) >> 12;
						break;
					case 1:
						weight = (((3 * (inv * t)) >> 12) * t) >> 12;
						break;
					case 2:
						weight = (((t * t) >> 12) * t) >> 12;
						break;
				}

				VECTOR part;
				gte_stlvnl(&part);
				sum.vx += part.vx;
				sum.vy += part.vy;
				sum.vz += part.vz;
			}

			*pOut++ = sum;
			t += step;
			inv -= step;
		}
	}
}

// @NotOk
// 0x489050. Behaviour follows the original, the same body as
// CDummy::InitialiseTailPSX (shell.cpp).
// Takes the first free PSX region and builds the tail model by hand: 23 rings
// of four vertices and normals (rewritten every frame by TailRenderer), a grey
// colour table and 88 textured quads.
// 156 mnemonic diffs left.
void CScorpion::InitialiseTailPSX(void)
{
	i32 region = 0;
	while (region < MAXPSX && G_PSXREGION[region].Filename[0] != 0)
		region++;

	if (region < MAXPSX)
	{
		this->field_3F8.mRegion = static_cast<u8>(region);

		SPSXRegion* pRegion = &G_PSXREGION[region];
		pRegion->Filename[0] = 'S';
		pRegion->Filename[1] = 0;
		pRegion->IsSuper = 0;
		pRegion->Usable = 1;
		pRegion->Protected = 1;
		pRegion->pPSX = 0;
		pRegion->pAnimFile = 0;
		pRegion->pHierarchy = 0;
		pRegion->pTexWibData = 0;
		pRegion->pColourPulseData = 0;
		pRegion->NumParts = 1;
		pRegion->Pad = 0;
		pRegion->pHooks = 0;
	}

	print_if_false(this->field_3F8.mRegion != 0xFF, "No free region");

	this->field_3F8.mFlags = 0x480;
	this->field_3F8.mAngles.vz = 0;
	this->field_3F8.mAngles.vy = 0;
	this->field_3F8.mAngles.vx = 0;
	this->field_3F8.mModel = 0;
	this->field_3F8.mNextItem = 0;
	this->field_3F8.mpLight = &M3d_ScorpionLight;

	u32* pClut = static_cast<u32*>(DCMem_New(1024, 0, 1, 0, true));
	G_PSXREGION[this->field_3F8.mRegion].pColourTable = pClut;
	for (i32 c = 0; c < 256; c++)
		pClut[c] = 0x808080;

	// SModel header + 92 vertices + 92 normals (STailGeometry) + 88 faces
	STailGeometry* pGeom = static_cast<STailGeometry*>(DCMem_New(3972, 0, 1, 0, true));
	this->field_438 = 1;
	this->mpTailGeometry = pGeom;
	G_PSXREGION[this->field_3F8.mRegion].ppModels =
			reinterpret_cast<SModel**>(&this->mpTailGeometry);

	SModel* pModel = reinterpret_cast<SModel*>(pGeom);
	pModel->Flags = 8;
	pModel->NumVertices = 92;
	pModel->NumNormals = 92;
	pModel->NumFaces = 88;
	pModel->Radius = 0x200000;
	pModel->zMax = 0x7FFF;
	pModel->NextLOD = 0xFFFF;

	Texture* pTexture = Spool_FindTextureEntry("new_scorp_tail");
	print_if_false(pTexture != 0, "No texture");

	i32 uOrigin = pTexture->u0;
	i32 uStep = static_cast<i32>(static_cast<u32>(pTexture->u3 - pTexture->u0) >> 2);
	i32 vStep = (pTexture->v3 - pTexture->v0) / 4;

	STailFace* pFace = reinterpret_cast<STailFace*>(
			reinterpret_cast<u8*>(pGeom) + 1500);

	for (i32 ring = 0; ring < 22; ring++)
	{
		i32 row = ring & 3;
		i32 vLo = row * vStep;
		i32 vHi = (row + 1) * vStep;

		for (i32 corner = 0; corner < 4; corner++)
		{
			pFace->mFlags = 0x887;
			pFace->mSize = 28;

			i32 thisCorner = corner + 4 * ring;
			i32 nextCorner = (corner == 3) ? (4 * ring) : (thisCorner + 1);

			pFace->mVertices01 = static_cast<u16>(thisCorner | ((thisCorner + 4) << 8));
			pFace->mVertices23 = static_cast<u16>(nextCorner | ((nextCorner + 4) << 8));
			pFace->mColour01 = 0;
			pFace->mColour23 = 0;
			pFace->mpTexture = pTexture;

			i32 uLo = uOrigin + corner * uStep;
			i32 uHi = uOrigin + (corner + 1) * uStep;

			pFace->mUV[0] = static_cast<u16>(uLo | ((pTexture->v0 + vLo) << 8));
			pFace->mUV[1] = static_cast<u16>(uLo | ((pTexture->v0 + vHi) << 8));
			pFace->mUV[2] = static_cast<u16>(uHi | ((pTexture->v0 + vLo) << 8));
			pFace->mUV[3] = static_cast<u16>(uHi | ((pTexture->v0 + vHi) << 8));

			pFace++;
		}
	}
}

// @NotOk
// 0x489370. Behaviour follows the original, the same body as
// CDummy::InitialiseTailSweepPSX (shell.cpp). The "SW" region is the trail the
// tail sweeps: a 4 by 23 vertex grid, a green ramp and 132 untextured quads.
// 166 mnemonic diffs left.
void CScorpion::InitialiseTailSweepPSX(void)
{
	i32 region = 0;
	while (region < MAXPSX && G_PSXREGION[region].Filename[0] != 0)
		region++;

	if (region < MAXPSX)
	{
		this->field_440.mRegion = static_cast<u8>(region);

		SPSXRegion* pRegion = &G_PSXREGION[region];
		pRegion->Filename[0] = 'S';
		pRegion->Filename[1] = 'W';
		pRegion->Filename[2] = 0;
		pRegion->IsSuper = 0;
		pRegion->Usable = 1;
		pRegion->Protected = 1;
		pRegion->pPSX = 0;
		pRegion->pAnimFile = 0;
		pRegion->pHierarchy = 0;
		pRegion->pTexWibData = 0;
		pRegion->pColourPulseData = 0;
		pRegion->NumParts = 1;
		pRegion->Pad = 0;
		pRegion->pHooks = 0;
	}

	print_if_false(this->field_440.mRegion != 0xFF, "No free region");

	this->field_440.mFlags = 0;
	this->field_440.mAngles.vz = 0;
	this->field_440.mAngles.vy = 0;
	this->field_440.mAngles.vx = 0;
	this->field_440.mModel = 0;
	this->field_440.mNextItem = 0;
	this->field_440.mpLight = 0;

	u32* pClut = static_cast<u32*>(DCMem_New(1024, 0, 1, 0, true));
	G_PSXREGION[this->field_440.mRegion].pColourTable = pClut;
	for (u32 c = 0; c < 256; c++)
		pClut[c] = (c >> 1) | (c << 8) | ((c & 0xFFFFFFFE) << 15);

	// header + 92 vertices + 132 faces
	void* pSweep = DCMem_New(2884, 0, 1, 0, true);
	this->field_484 = 1;
	this->field_488 = pSweep;
	G_PSXREGION[this->field_440.mRegion].ppModels =
			reinterpret_cast<SModel**>(&this->field_488);

	SModel* pModel = static_cast<SModel*>(pSweep);
	pModel->Flags = 8;
	pModel->NumVertices = 92;
	pModel->NumNormals = 0;
	pModel->NumFaces = 132;
	pModel->Radius = 0x200000;
	pModel->zMax = 0x7FFF;
	pModel->NextLOD = 0xFFFF;

	STailSweepFace* pFace = reinterpret_cast<STailSweepFace*>(
			static_cast<u8*>(pSweep) + 764);

	for (i32 strip = 0; strip < 3; strip++)
	{
		i32 base = 23 * strip;

		u16 colour01;
		u16 colour23;
		if (strip == 0)
		{
			colour01 = 0x6060;
			colour23 = 0x4040;
		}
		else if (strip == 1)
		{
			colour01 = 0x4040;
			colour23 = 0x2020;
		}
		else
		{
			colour01 = 0x2020;
			colour23 = 0;
		}

		for (i32 quad = 0; quad < 22; quad++)
		{
			pFace->mFlags = 0x8C0;
			pFace->mSize = 16;
			pFace->mVertices01 =
					static_cast<u16>((base + quad) | ((base + quad + 1) << 8));
			pFace->mVertices23 =
					static_cast<u16>((base + quad + 23) | ((base + quad + 24) << 8));
			pFace->mColour01 = colour01;
			pFace->mColour23 = colour23;
			pFace++;
		}

		// the same quads wound the other way
		for (i32 back = 0; back < 22; back++)
		{
			pFace->mFlags = 0x8C0;
			pFace->mSize = 16;
			pFace->mVertices01 =
					static_cast<u16>((base + back + 1) | ((base + back) << 8));
			pFace->mVertices23 =
					static_cast<u16>((base + back + 24) | ((base + back + 23) << 8));
			pFace->mColour01 = colour01;
			pFace->mColour23 = colour23;
			pFace++;
		}
	}
}

// @NotOk
// 0x488370. Behaviour follows the original. Hooks 17 to 20 and 20 to 23 are the
// control points of the two halves of the tail. Then the history rolls by one
// frame (24 slots like the original, the last read is mTailHistory[0][0]).
// 24 mnemonic diffs left.
void CScorpion::BuildTail(void)
{
	SHook hook;
	hook.Part.vx = 0;
	hook.Part.vy = 0;
	hook.Part.vz = 0;

	hook.Offset = 17;
	M3dUtils_GetDynamicHookPosition(
			reinterpret_cast<VECTOR*>(&this->field_48C[0]), this, &hook);
	this->field_48C[0] >>= 12;

	hook.Offset = 18;
	M3dUtils_GetDynamicHookPosition(
			reinterpret_cast<VECTOR*>(&this->field_48C[1]), this, &hook);
	this->field_48C[1] >>= 12;

	hook.Offset = 19;
	M3dUtils_GetDynamicHookPosition(
			reinterpret_cast<VECTOR*>(&this->field_48C[2]), this, &hook);
	this->field_48C[2] >>= 12;

	hook.Offset = 20;
	M3dUtils_GetDynamicHookPosition(
			reinterpret_cast<VECTOR*>(&this->field_48C[3]), this, &hook);
	this->field_48C[3] >>= 12;

	this->UniformCurveTesselator(this->field_48C, 12, &this->mTailNodes[0]);

	hook.Offset = 21;
	this->field_48C[0] = this->field_48C[3];
	M3dUtils_GetDynamicHookPosition(
			reinterpret_cast<VECTOR*>(&this->field_48C[1]), this, &hook);
	this->field_48C[1] >>= 12;

	hook.Offset = 22;
	M3dUtils_GetDynamicHookPosition(
			reinterpret_cast<VECTOR*>(&this->field_48C[2]), this, &hook);
	this->field_48C[2] >>= 12;

	hook.Offset = 23;
	M3dUtils_GetDynamicHookPosition(
			reinterpret_cast<VECTOR*>(&this->field_48C[3]), this, &hook);
	this->field_48C[3] >>= 12;

	this->UniformCurveTesselator(this->field_48C, 12, &this->mTailNodes[11]);

	CVector* pNodes = this->mTailNodes;
	for (i32 i = 0; i < 24; i++)
	{
		this->mTailHistory[3][i] = this->mTailHistory[2][i];
		this->mTailHistory[2][i] = this->mTailHistory[1][i];
		this->mTailHistory[1][i] = this->mTailHistory[0][i];
		this->mTailHistory[0][i] = pNodes[i];
	}
}

// @NotOk
// 0x489F60. Behaviour follows the original. A flat dark quad under the four
// legs (hooks 16, 13, 7 and 10), at the ground height in realRegisterArr[0].
// 15 mnemonic diffs left.
void CScorpion::DoMGSShadow(void)
{
	CVector points[4];
	SHook h;

	h.Part.vx = 0;
	h.Part.vy = 0;
	h.Part.vz = 0;

	h.Offset = 16;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&points[0]), this, &h);
	h.Offset = 13;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&points[1]), this, &h);
	h.Offset = 7;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&points[2]), this, &h);
	h.Offset = 10;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&points[3]), this, &h);

	CVector plane(0, this->field_21E << 12, 0);
	points[0] -= this->mPos;
	points[1] -= this->mPos;
	points[2] -= this->mPos;
	points[3] -= this->mPos;

	MATRIX localMtx;
	M3dMaths_TransposeMatrix1(&this->mTransform, &localMtx);
	gte_SetRotMatrix(&localMtx);

	i32 maxX = 0x20, maxZ = 0x40, minX = -0x20, minZ = -0x40;
	i32 i;

	for (i = 0; i < 4; i++)
	{
		points[i] >>= 12;
		gte_ldlvl(reinterpret_cast<VECTOR*>(&points[i]));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&points[i]));

		if (points[i].vx > maxX) maxX = points[i].vx;
		else if (points[i].vx < minX) minX = points[i].vx;

		if (points[i].vz > maxZ) maxZ = points[i].vz;
		else if (points[i].vz < minZ) minZ = points[i].vz;
	}

	// rotated like the original does, the result is not used
	plane >>= 12;
	gte_ldlvl(reinterpret_cast<VECTOR*>(&plane));
	gte_rtir();
	gte_stlvnl(reinterpret_cast<VECTOR*>(&plane));

	points[0].vx = minX; points[0].vy = 0; points[0].vz = maxZ;
	points[1].vx = minX; points[1].vy = 0; points[1].vz = minZ;
	points[2].vx = maxX; points[2].vy = 0; points[2].vz = maxZ;
	points[3].vx = maxX; points[3].vy = 0; points[3].vz = minZ;

	print_if_false(1, "Bad register index");
	i32 ground = this->realRegisterArr[0] << 12;

	gte_SetRotMatrix(&this->mTransform);
	for (i = 0; i < 4; i++)
	{
		gte_ldlvl(reinterpret_cast<VECTOR*>(&points[i]));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&points[i]));
		points[i] <<= 12;
		points[i].vx += this->mPos.vx;
		points[i].vy = ground;
		points[i].vz += this->mPos.vz;
	}

	if (!this->field_C24)
	{
		this->field_C24 = new CQuadBit();
		this->field_C24->SetTexture(0, 0);
		this->field_C24->mFrigDeltaZ = 0x20;
	}

	this->field_C24->SetTransparency(0x40);
	this->field_C24->SetSubtractiveTransparency();
	this->field_C24->SetCorners(points[0], points[1], points[2], points[3]);
}

// @NotOk
// 0x4838C0. Behaviour follows the original. Slides back a2 units of pDir over
// a3 frames after a hit, shorter if a wall is in the way.
// 114 mnemonic diffs left.
void CScorpion::SlideFromHit(i32 a2, i32 a3, CVector* pDir)
{
	CVector delta;
	CVector target;
	CVector pathOut;

	delta = *pDir * a2;
	target = this->mPos + delta;

	i32 res = this->ScorpPathCheck(&this->mPos, &target, &pathOut, 55);
	if (res == 0)
	{
		this->field_1F8 = a3;
		this->mVel = *pDir * (a2 / a3);
		this->mVel.vy = 0;
		this->field_31C.bothFlags = 19;
		this->dumbAssPad = 0;
	}
	else if (res == 2)
	{
		CVector part;
		part = pathOut - this->mPos;

		if (pDir->vx || pDir->vz)
		{
			i32 frames;
			if (my_abs(pDir->vx) > my_abs(pDir->vz))
				frames = a3 * part.vx / delta.vx;
			else
				frames = a3 * part.vz / delta.vz;

			this->field_1F8 = frames;
			if (frames > 2)
			{
				this->mVel = part / this->field_1F8;
				this->mVel.vy = 0;
				this->field_1F8--;
				this->field_31C.bothFlags = 19;
				this->dumbAssPad = 0;
			}
		}
	}
}


// The three jumps, read from the exe at 0x00552108. Hook 4 is the long one.
struct SScorpionJump
{
	i32 Anim;
	i32 Speed;
	i32 StartFrame;
	i32 EndFrame;
	// direction the jump goes, relative to the facing
	i32 Angle;
	i32 MinDist;
	i32 MaxDist;
};

// The 6 tail points of the frame before, set by CScorpion::AI and used by
// CScorpion::MonitorTail. 6 CVectors, 0x6A73F8..0x6A7440 (our name).
static CVector * const gScorpionTailPrev = reinterpret_cast<CVector*>(0x006A73F8);

static const SScorpionJump gScorpionJumps[3] =
{
	{ 23, 512, 4, 12, -1024, 150, 400 },
	{ 24, 512, 4, 12, 1023, 150, 400 },
	{ 4, 227, 10, 28, 0, 500, 2000 }
};

// @NotOk
// 0x483E80. Behaviour follows the original. Picks the jump that fits the
// direction to field_36C best, clamps the target to its range and turns there.
// 87 mnemonic diffs left.
i32 CScorpion::SeeIfJumpIsPossible(void)
{
	i32 dist = Utils_CrapXZDist(this->field_36C, this->mPos);

	CSVector aim;
	Utils_CalcAim(&aim, &this->mPos, &this->field_36C);

	i32 diff = aim.vy - this->mAngles.vy;
	if (diff < -0x800)
		diff += 0x1000;
	else if (diff > 0x800)
		diff -= 0x1000;

	i32 best = 0x1000;
	for (i32 i = 0; i < 3; i++)
	{
		i32 off = diff - gScorpionJumps[i].Angle;
		if (my_abs(off) < my_abs(best))
		{
			best = off;
			this->field_384 = i;
		}
	}

	const SScorpionJump* pJump = &gScorpionJumps[this->field_384];
	if (dist <= pJump->MinDist)
		return 0;

	if (dist > pJump->MaxDist)
	{
		CVector delta;
		delta = this->field_36C - this->mPos;

		i32 scale = (pJump->MaxDist << 12) / delta.Length();
		delta.vx = (delta.vx >> 12) * scale;
		delta.vz = (delta.vz >> 12) * scale;

		this->field_36C = this->mPos + delta;
		this->field_36C.vy = this->field_29C;
		this->field_218 |= 0x100;
	}
	else
	{
		this->field_218 &= ~0x100;
	}

	this->Neutralize();
	// needs CAIProc_RotY::Execute (0x401110, ai.cpp). Without it the turn
	// never ends and the jump never starts.
	new CAIProc_RotY(this, best, my_abs(best) > 100 ? my_abs(best) / 100 : 1, 2);
	this->dumbAssPad = 666;

	return 1;
}

// @NotOk
// 0x4840D0. Behaviour follows the original. The jump: substate 666 turns,
// 667 flies, 668 waits for the landing. Returns 1 when it is over.
// 67 mnemonic diffs left.
i32 CScorpion::DoJumpSubstate(void)
{
	switch (this->dumbAssPad)
	{
		case 666:
			this->RunAppropriateAnim();
			if (this->field_288 & 2)
			{
				this->field_288 &= ~2;
				this->RunAnim(gScorpionJumps[this->field_384].Anim, 0, -1);
				this->field_378 = this->mPos;
				this->dumbAssPad++;
				SFX_PlayPos(0x80BF, &this->mPos, 0);
			}
			break;
		case 667:
		{
			i32 frame = this->mFrame;
			const SScorpionJump* pJump = &gScorpionJumps[this->field_384];

			if (frame <= pJump->StartFrame)
				break;

			if (frame < pJump->EndFrame)
			{
				this->mPos.vx = this->field_378.vx
						+ pJump->Speed * ((frame - pJump->StartFrame)
								* ((this->field_36C.vx - this->field_378.vx) >> 12));
				this->mPos.vz = this->field_378.vz
						+ pJump->Speed * ((frame - pJump->StartFrame)
								* ((this->field_36C.vz - this->field_378.vz) >> 12));
			}
			else
			{
				SFX_PlayPos(0x80C0, &this->mPos, 0);
				this->mPos.vx = this->field_36C.vx;
				this->dumbAssPad++;
				this->mPos.vy = this->field_36C.vy;
				this->mPos.vz = this->field_36C.vz;
			}
			break;
		}
		case 668:
			if (this->mAnimFinished)
				return 1;
			break;
	}

	return 0;
}


// @NotOk
// 0x486800. Behaviour follows the original. Tries a spot on a circle around
// the scorpion (a new angle every frame) and walks there if the way is free.
// 81 mnemonic diffs left.
void CScorpion::MoveAnywhere(void)
{
	this->field_1F8++;
	this->field_324 = 8;

	i32 angle = (200 * static_cast<u16>(this->field_1F8)) & 0xFFF;

	CVector target;
	target.vx = 105 * G_RCOSSIN_TBL[angle].cos + this->mPos.vx + 420 * G_RCOSSIN_TBL[angle].cos;
	target.vy = this->mPos.vy;
	target.vz = 105 * G_RCOSSIN_TBL[angle].sin + this->mPos.vz + 420 * G_RCOSSIN_TBL[angle].sin;

	CSuper* pJonah = this->FindJonah();
	if (pJonah)
	{
		if (Utils_CrapXZDist(target, pJonah->mPos) <
				static_cast<u32>(static_cast<u16>(this->mRMinor) + static_cast<u16>(pJonah->mRMinor)))
			return;
	}

	CVector pathOut;
	i32 res = this->ScorpPathCheck(&this->mPos, &target, &pathOut, 55);
	if (res == 0)
	{
		this->field_1A8[1] = target;
	}
	else if (res == 2 && Utils_Dist(this->mPos, pathOut) > 100)
	{
		this->field_1A8[1].vx = pathOut.vx;
		this->field_1A8[1].vy = this->field_29C;
		this->field_1A8[1].vz = pathOut.vz;
	}
	else
	{
		return;
	}

	this->field_1F0 = 1;
	this->field_31C.bothFlags = 1;
	this->dumbAssPad = 0;
}

// @NotOk
// 0x484C60. Behaviour follows the original. Jonah asked him to step aside: walk
// sideways off the line from field_33C to field_348.
// 88 mnemonic diffs left.
void CScorpion::GetOutOfPath(void)
{
	CVector target;

	if (this->mAnimFinished)
		this->CycleAnim(this->field_298.Bytes[0], 1);

	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->field_1F8 = 0;
			this->dumbAssPad = 1;

			this->field_360 = this->field_33C - this->field_348;
			this->field_360 >>= 10;
			VectorNormal(reinterpret_cast<VECTOR*>(&this->field_360),
					reinterpret_cast<VECTOR*>(&this->field_360));
			this->field_354 = this->field_360;

			// turn the side step by a quarter
			i32 x = this->field_360.vx;
			this->field_360.vx = this->field_360.vz;
			this->field_360.vz = x;
			this->field_354.vy = 0;
			this->field_360.vy = 0;
			this->field_360.vz = -this->field_360.vz;

			this->field_360 *= static_cast<u16>(this->mRMinor) + 40;
			this->field_354 *= 100;
		}
		// fall through
		case 1:
			this->field_360.vz = -this->field_360.vz;
			this->field_360.vx = -this->field_360.vx;

			target = this->field_33C;
			target -= this->field_354 * 4;
			target += this->field_354 * ((this->field_1F8 >> 1) - 4);
			target += this->field_360;

			if (this->ScorpPathCheck(&this->mPos, &target, 0, 20))
			{
				this->field_1F8++;
				if (this->field_1F8 >= 24)
				{
					this->field_1F8 = 0;
					this->dumbAssPad++;
				}
			}
			else
			{
				this->dumbAssPad = 0;
				this->field_1A8[1].vx = target.vx;
				this->field_1A8[1].vy = this->mPos.vy;
				this->field_1A8[1].vz = target.vz;
				this->field_1F0 = 1;
				this->field_31C.bothFlags = 1;
				this->field_218 |= 0x80;
			}
			break;
		case 2:
			this->MoveAnywhere();
			print_if_false(this->field_1F8 < 666, "Stuck again. Emergency fix required.");
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @NotOk
// 0x484800. Behaviour follows the original. Runs a physics step ahead by half
// the body radius. Returns 1 for a wall, 2 when it walked into an
// environmental object (that becomes the new target).
// 81 mnemonic diffs left.
i32 CScorpion::GonnaHitWallGuts(i32 a2)
{
	this->field_2FC = this->mPos;

	SLineInfo info;
	CVector dir;

	this->DoPhysics(a2);

	dir = this->mPos - this->field_2FC;
	dir >>= 10;
	VectorNormal(reinterpret_cast<VECTOR*>(&dir), reinterpret_cast<VECTOR*>(&dir));
	dir *= static_cast<u16>(this->mRMinor) >> 1;

	this->mPos += dir;
	info.EndCoords = this->mPos;
	this->mPos -= dir;
	info.StartCoords = this->field_2FC;

	M3dColij_InitLineInfo(&info);
	print_if_false(G_BADDY_COLLISION_CHECK != 0, "Not detecting baddy polys!");

	info.EndCoords.vy = this->mPos.vy + ((this->field_21E - 10) << 12);
	info.StartCoords.vy = info.EndCoords.vy;
	M3dZone_LineToItem(&info, 1);

	if (!info.pItem && !info.pFace)
		return 0;

	this->mPos = this->field_2FC;

	CItem* pItem = info.pItem;
	if (pItem && pItem->mType == 401)
	{
		this->Neutralize();
		this->hCurrentTarget = Mem_MakeHandle(info.pItem);
		this->dumbAssPad = 0;
		this->field_BF8 = 3;
		this->field_31C.bothFlags = 5;
		return 2;
	}

	if (this->field_BF8 == 2)
		this->field_C10 = 0;

	print_if_false(pItem != this, "Don't collide with yourself idiot.");
	print_if_false(!info.pItem || info.pItem->mType != 401, "Don't collide with manipobs please.");

	return 1;
}

// @Ok
// @Matching
// 0x484A90. Turns to where Spidey was seen,
// roars and goes back to searching.
void CScorpion::LookAround(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			if (this->field_31C.bothFlags == 17)
			{
				this->dumbAssPad = 2;
			}
			else
			{
				new CAIProc_LookAt(this, 0, &this->field_C00, 2, 50, 56);
				this->dumbAssPad++;
			}
			break;
		case 1:
			this->RunAppropriateAnim();
			if (this->field_288 & 2)
			{
				this->field_288 &= ~2;
				this->dumbAssPad++;
			}
			break;
		case 2:
			this->RunAnim(0xF, 0, -1);
			if (Rnd(4))
				this->PlayXA_NoRepeat(13, 10, 3, &this->field_BE4, this);
			this->dumbAssPad++;
			break;
		case 3:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @NotOk
// 0x484240. Behaviour follows the original. Walks the waypoints (with up to two
// jumps in a row), and breaks a wall through an ID_BREAK_WALL node in state 15.
// 183 mnemonic diffs left.
void CScorpion::FollowWaypoints(void)
{
	SMoveToInfo info;

	switch (this->dumbAssPad)
	{
		case 0:
			this->field_310 = 0;
			if (this->field_1F0)
			{
				this->field_2A8 &= ~0x10000000;
				info.field_0 = this->field_1A8[this->field_1F0];
				this->field_36C = info.field_0;
				this->field_36C.vy = this->field_29C;
			}
			else
			{
				this->field_2A8 |= 0x10000000;
				Trig_GetPosition(&info.field_0, this->field_1F4);
				this->field_36C = info.field_0;
			}

			if (this->field_3A8 < 2 && this->SeeIfJumpIsPossible())
			{
				this->field_3A8++;
			}
			else
			{
				info.field_C = 100;
				info.field_10 = 55;
				info.field_14 = 500;
				new CAIProc_MoveTo(this, &info, 1);
				this->dumbAssPad++;
			}
			return;

		case 1:
			this->RunAppropriateAnim();
			if (this->field_BF8 == 1 && !(this->field_218 & 0x80)
					&& this->field_31C.bothFlags != 15)
				this->DetermineTarget();

			if (!(this->field_288 & 1))
				return;

			this->field_288 &= ~1;
			this->field_3A8 = 0;
			// fall through
		case 2:
			if (this->field_31C.bothFlags == 15 && !this->field_1F0)
			{
				i16* pNode = reinterpret_cast<i16*>(G_OFFSETLIST[this->field_1F4]);
				if (pNode[0] == 1002 && pNode[1] == 5)
				{
					CVector pos;
					CSVector angles = this->mAngles;
					i16* pScript = this->SquirtAngles(
							reinterpret_cast<i16*>(Trig_GetPosition(&pos, this->field_1F4)));
					this->mAngles = angles;

					print_if_false(*pScript == 0x2138, "No checksum in ID_BREAK_WALL type scriptpoint!");
					this->field_BFC = *reinterpret_cast<u32*>(
							(reinterpret_cast<u32>(pScript) + 3) & ~3);
					this->dumbAssPad = 5;
					return;
				}
			}

			if (!this->field_1F0)
				this->RunCurrentScript();

			if (this->field_1F0)
			{
				this->field_1F0--;
				if (this->field_31C.bothFlags == 15)
				{
					this->dumbAssPad = 0;
					return;
				}
			}

			if (!this->field_1F0)
			{
				if (this->field_31C.bothFlags == 15)
				{
					if (!this->GetNextWaypoint())
					{
						this->field_218 &= ~0x18;
						this->DetermineTarget();
						this->field_31C.bothFlags = 17;
					}
					this->dumbAssPad = 0;
					return;
				}

				this->DetermineTarget();
				this->field_31C.bothFlags = 2;
			}

			this->dumbAssPad = 0;
			if (this->field_218 & 0x80)
			{
				this->field_218 &= ~0x80;
				this->field_C00 = G_MECHLIST_PLAYER->mPos;
				this->field_31C.bothFlags = 16;
				this->dumbAssPad = 0;
			}
			return;

		case 5:
		{
			CVector spot;
			SLinkInfo link;

			if (!Trig_GetLinkInfoList(this->field_1F4, &link, 1))
			{
				// the original also calls print_if_false with the format string
				// as the condition here, which never prints
				print_if_false(0, "No link through wall to next room!");
				return;
			}

			Trig_GetPosition(&spot, link.field_0);
			new CAIProc_LookAt(this, 0, &spot, 2, 50, 56);
			this->dumbAssPad++;
			return;
		}

		case 6:
			this->RunAppropriateAnim();
			if (this->field_288 & 2)
			{
				this->field_288 &= ~2;
				this->RunCurrentScript();
				this->RunAnim(0x19, 0, -1);
				if (!this->GetNextWaypoint())
					print_if_false(0, "No link through wall into next room!");
				this->dumbAssPad++;
			}
			return;

		case 7:
			if (this->mFrame >= 28)
			{
				Chunk_ChunkItemByChecksum(this->field_BFC);
				this->dumbAssPad++;
			}
			return;

		case 8:
			if (this->mAnimFinished)
			{
				this->dumbAssPad = 0;
				this->field_218 = (this->field_218 & ~4) | 8;
			}
			return;

		case 666:
		case 667:
			this->DoJumpSubstate();
			return;

		case 668:
			if (this->DoJumpSubstate())
				this->dumbAssPad = (~this->field_218 >> 7) & 2;
			return;

		default:
			print_if_false(0, "Unknown substate!");
			return;
	}
}


// @NotOk
// 0x484EF0. Behaviour follows the original. Jumps close to a far target that
// can be reached on a straight line. Returns 1 when the jump started.
// 121 mnemonic diffs left.
i32 CScorpion::ShouldJumpToTarget(CVector* pTarget)
{
	CVector pathOut;

	i32 dist = Utils_CrapXZDist(this->mPos, *pTarget);
	if (dist - 550 < 550)
		return 0;

	i32 res = this->ScorpPathCheck(&this->mPos, pTarget, &pathOut, 20);
	if (res && (res != 2 || Utils_CrapXZDist(*pTarget, pathOut) >= 550))
		return 0;

	CVector dir;
	dir = *pTarget - this->mPos;

	CVector unit;
	CVector spot;

	dist = dir.Length();
	dir >>= 10;
	dir.vy = 0;
	VectorNormal(reinterpret_cast<VECTOR*>(&dir), reinterpret_cast<VECTOR*>(&dir));
	unit = dir;

	if (dist > 2000)
		dist = 2000;
	dir *= dist;
	this->field_36C = this->mPos + dir;

	i32 left = Utils_CrapXZDist(*pTarget, this->field_36C);
	if (left < 550)
	{
		unit *= 550 - left;
		this->field_36C -= unit;
	}

	this->field_378 = this->mPos;
	this->dumbAssPad = 666;
	this->Neutralize();

	spot = this->field_36C + dir;
	new CAIProc_LookAt(this, 0, &spot, 2, 50, 56);
	this->field_384 = 2;

	return 1;
}

// @Bogus
// Inlined by the original at both callers: the physics check must see the other
// baddies while the scorpion chases Jonah.
INLINE i32 CScorpion::GonnaHitWall(i32 a2)
{
	if (this->field_2A8 & 0x2000)
		G_BADDY_COLLISION_CHECK = 1;

	i32 res = this->GonnaHitWallGuts(a2);
	G_BADDY_COLLISION_CHECK = 0;

	return res;
}

// @NotOk
// 0x485120. Behaviour follows the original. Runs at pTarget (Spidey or Jonah)
// and jumps or slows down when close.
// 185 mnemonic diffs left.
void CScorpion::ChaseTarget(CBody* pTarget)
{
	CBaddy* pBaddy = reinterpret_cast<CBaddy*>(pTarget);

	if (this->field_BF8 == 1 && (pBaddy->field_218 & 0x800) && this->dumbAssPad < 666)
	{
		this->DetermineTarget();
		if (this->field_BF8 != 1)
			return;
	}
	else if (this->field_BF8 == 2
			&& G_MECHLIST_PLAYER->field_AD4
			&& Utils_LineOfSight(&this->mPos, &G_MECHLIST_PLAYER->mPos, 0, 0))
	{
		this->field_31C.bothFlags = 6;
		this->dumbAssPad = 0;
		return;
	}

	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			new CAIProc_LookAt(this, pTarget, 0, 2, 50, 170);
			this->field_1F8 = 0;
			this->dumbAssPad++;
			break;
		case 1:
			this->DoPhysics(0);
			if (Utils_CrapXZDist(pTarget->mPos, this->mPos) < 550)
			{
				this->Neutralize();
				this->field_31C.bothFlags = 5;
				this->dumbAssPad = 0;
				break;
			}

			this->RunAppropriateAnim();
			if (this->field_288 & 2)
			{
				this->field_288 &= ~2;
				this->field_218 &= ~2;
				new CAIProc_AccZ(this, 15, -100, 0);
				this->CycleAnim(this->field_294.Bytes[1], 1);
				this->dumbAssPad++;
			}
			break;
		case 2:
		{
			if (!(G_ATTACK_RELATED & 3) && this->ShouldJumpToTarget(&pTarget->mPos))
				break;

			i32 res = this->GonnaHitWall(0);
			if (!res)
			{
				if (Utils_CrapXZDist(this->mPos, pTarget->mPos) < 550)
				{
					new CAIProc_AccZ(this, 160, 0, 8);
					this->dumbAssPad++;
				}

				if (pTarget == G_MECHLIST_PLAYER && !this->field_C10)
					this->DetermineTarget();
			}
			else if (res != 2)
			{
				this->Neutralize();
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}
			break;
		}
		case 3:
		{
			i32 res = this->GonnaHitWall(0);
			if (res)
			{
				if (res != 2)
				{
					this->Neutralize();
					this->field_31C.bothFlags = 2;
					this->dumbAssPad = 0;
				}
			}
			else if (this->field_288 & 8)
			{
				this->field_288 &= ~8;
				this->field_31C.bothFlags = 5;
				this->dumbAssPad = 0;
			}
			break;
		}
		case 666:
		case 667:
			this->DoJumpSubstate();
			break;
		case 668:
			if (this->DoJumpSubstate())
				this->dumbAssPad = 0;
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}


// @NotOk
// 0x485470. Behaviour follows the original. The tail hit pTarget (Spidey,
// Jonah or another object). pHook is the hit spot on the target, or 0.
// 76 mnemonic diffs left.
i32 CScorpion::SmackSuper(CSuper* pTarget, SHook* pHook)
{
	if (pTarget == G_MECHLIST_PLAYER)
	{
		if (pHook)
		{
			CVector spot;
			spot = G_MECHLIST_PLAYER->mPos;
			spot.vx += pHook->Part.vx;
			spot.vy += pHook->Part.vy;
			spot.vz += pHook->Part.vz;
			G_MECHLIST_PLAYER->CreateCombatImpactEffect(&spot, 0);
		}

		this->field_C10 = 0;

		if (this->SetJonahHandle(&this->hCurrentTarget))
			this->field_BF8 = 1;
	}

	SHitInfo info;
	info.field_0 = 14;
	if (pHook)
	{
		info.field_0 = 15;
		info.field_1 = static_cast<u8>(pHook->Offset);
	}

	info.field_C = pTarget->mPos - this->mPos;
	info.field_8 = this->field_1FC;
	info.field_4 = 15;

	SFX_PlayPos(16, &pTarget->mPos, 0);

	return pTarget->Hit(&info);
}

// @NotOk
// 0x485780. Behaviour follows the original. The tail hit a loose object.
// 97 mnemonic diffs left.
void CScorpion::SmackManipOb(CBody* pOb, i32 i)
{
	if (pOb == G_MECHLIST_PLAYER->mHeldObject)
		return;

	CVector dir;
	dir = this->mPos - pOb->mPos;
	dir >>= 10;
	VectorNormal(reinterpret_cast<VECTOR*>(&dir), reinterpret_cast<VECTOR*>(&dir));

	reinterpret_cast<CManipOb*>(pOb)->Smash();

	this->field_C14 = 0;
	this->field_3B0[i].Done = 1;

	if (pOb == Mem_RecoverPointer(&this->hCurrentTarget))
		this->field_BF8 = 0;

	CSuper* pJonah = this->FindJonah();
	if (!pJonah)
		return;

	// Jonah held on to this object, tell him to plead.
	if (pOb == reinterpret_cast<CJonah*>(pJonah)->field_364.pWhatever)
	{
		u32 pIn = reinterpret_cast<u32>(pJonah);
		u32 res = i;
		Reloc_CallUserFunction("jonah", 2, &pIn, &res);

		if (this->SetJonahHandle(&this->hCurrentTarget))
			this->field_BF8 = 1;
	}
}

// @NotOk
// 0x4855F0. Behaviour follows the original. Looks for things near the tip of
// the tail. Returns 1 for Spidey, 2 for Jonah and 4 for an object.
// 89 mnemonic diffs left.
i32 CScorpion::CheckTailSmack(void)
{
	i32 flags = 0;

	print_if_false(1, "Scorp tail has changed.");

	for (i32 i = 0; i < 5; i++)
	{
		if (this->field_3B0[i].Done == 666)
			break;

		CSuper* pOb = static_cast<CSuper*>(Mem_RecoverPointer(&this->field_3B0[i].Handle));
		if (!pOb)
			continue;

		CVector spot;
		spot = pOb->mPos;
		if (pOb->mType == 401)
			spot.vy = this->mPos.vy + ((this->field_21E - 50) << 12);

		if (Utils_CrapDist(this->mTailNodes[22], spot) >= 350
				|| !Utils_LineOfSight(&this->mPos, &spot, 0, 1))
			continue;

		if (pOb->mType != 401)
			this->field_218 |= 0x800;

		if (pOb->mFlags & 2)
		{
			this->SmackSuper(pOb, 0);

			if (pOb == G_MECHLIST_PLAYER)
			{
				flags |= 1;
				this->field_3B0[i].Done = 1;
				continue;
			}

			if (pOb->mType == 316)
			{
				if (pOb->mHealth <= 0)
				{
					Redbook_XAPlayPos(8, 4, &this->mPos, 0);
					this->field_218 |= 0x1000;
				}
				flags |= 2;
			}
			this->field_3B0[i].Done = 1;
		}
		else if (pOb->mType == 401)
		{
			flags |= 4;
			this->SmackManipOb(pOb, i);
		}
	}

	return flags;
}

// @NotOk
// 0x485900. Behaviour follows the original. Sweeps the tail from where it was
// to where it is now and hits what is in the way. Returns 2 when Jonah was
// hit, 1 when there was nothing left to hit and 0 otherwise.
// 105 mnemonic diffs left.
i32 CScorpion::MonitorTail(void)
{
	i32 hitJonah = 0;
	i32 nothingLeft = 1;
	SHook hook;

	hook.Part.vx = 0;
	hook.Part.vy = 0;
	hook.Part.vz = 0;

	this->FindJonah();

	CVector* pPrev = gScorpionTailPrev;
	CVector* pCur = &this->mTailNodes[2];

	for (i32 k = 0; k < 6; k++, pPrev++, pCur += 4)
	{
		for (i32 i = 0; i < 5; i++)
		{
			if (this->field_3B0[i].Done == 666)
				break;

			if (this->field_3B0[i].Done != 0)
				continue;

			CSuper* pOb = static_cast<CSuper*>(Mem_RecoverPointer(&this->field_3B0[i].Handle));
			if (!pOb)
				continue;

			nothingLeft = 0;

			if (pOb->mFlags & 2)
			{
				if (Utils_LineOfSight(&this->mPos, &pOb->mPos, 0, 1)
						&& Web_CollideWithSuper(pOb, pPrev, pCur, &hook, 0x2000))
				{
					this->SmackSuper(pOb, &hook);
					if (pOb->mType == 316)
						hitJonah = 1;
					this->field_3B0[i].Done = 1;
				}
			}
			else if (pOb->mType == 401)
			{
				SLineInfo line;
				line.StartCoords = *pPrev;
				line.EndCoords = *pCur;

				M3dColij_InitLineInfo(&line);
				M3dColij_LineToThisItem(pOb, &line);

				if (line.pItem)
				{
					print_if_false(line.pItem == pOb, "Just how in the name of Jeezus did zis happen?");
					this->SmackManipOb(pOb, i);
				}
			}
			else
			{
				print_if_false(0, "Unknown object type in MonitorTail( ).");
			}
		}
	}

	if (hitJonah)
		return 2;

	return nothingLeft;
}

// @NotOk
// 0x485B40. Behaviour follows the original. Makes the list of things the tail
// can hit: Spidey, Jonah and up to some close loose objects.
// 112 mnemonic diffs left.
void CScorpion::SetUpTailCollisionList(void)
{
	print_if_false(1, "Not enough slots for collide objects for player and jonah!");

	this->field_3B0[0].Done = 0;
	this->field_3B0[0].Handle = Mem_MakeHandle(G_MECHLIST_PLAYER);
	i32 count = 1;

	if (this->field_BF8 != 3)
	{
		SHandle jonah;
		if (this->SetJonahHandle(&jonah))
		{
			this->field_3B0[1].Done = 0;
			count = 2;
			this->field_3B0[1].Handle = jonah;
		}
	}

	for (CBody* pOb = G_ENVIRONMENTAL_OBJECT_LIST; pOb; pOb = reinterpret_cast<CBody*>(pOb->mNextItem))
	{
		if (count >= 5)
			break;

		CVector obSpot;
		obSpot = pOb->mPos;
		obSpot.vy -= 0x96000;

		CVector mySpot;
		mySpot = this->mPos;
		mySpot.vy -= 0x96000;

		if (pOb->mType == 401
				&& static_cast<u32>(Utils_CrapXZDist(this->mPos, pOb->mPos)) < 550
				&& (Utils_LineOfSight(&this->mPos, &pOb->mPos, 0, 1)
					|| Utils_LineOfSight(&mySpot, &obSpot, 0, 1)))
		{
			this->field_3B0[count].Done = 0;
			this->field_3B0[count].Handle = Mem_MakeHandle(pOb);
			count++;
		}
	}

	if (count < 5)
		this->field_3B0[count].Done = 666;
}


struct SScorpionAttack
{
	i32 Anim;
	// the tail hits from FirstFrame for FrameCount frames
	i32 FirstFrame;
	i32 FrameCount;
	i32 field_C;
	// the aim range this attack covers
	i32 MinAngle;
	i32 MaxAngle;
};

// 0x5520C0. Left swipe, right swipe and straight stab.
static const SScorpionAttack gScorpionAttacks[3] =
{
	{5, 17, 11, 1, -1536, -512},
	{6, 17, 11, 1, 511, 1535},
	{29, 17, 5, 1, -512, 511}
};

// @NotOk
// 0x485D90. Behaviour follows the original. Turns to pTarget (Spidey or Jonah)
// and hits it with the tail or the claws.
// 378 mnemonic diffs left.
void CScorpion::AttackTarget(CBody* pTarget)
{
	CSVector aim;
	aim.vx = 0;
	aim.vy = 0;
	aim.vz = 0;

	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->field_310 = 100;
			this->Neutralize();
			print_if_false(this->field_BF8 != 0, "No target mode!");

			if (this->field_BF8 == 3 && (this->field_218 & 0x20))
			{
				SHandle jonah;
				if (this->SetJonahHandle(&jonah))
					reinterpret_cast<CBaddy*>(jonah.pWhatever)->field_218 |= 0x10;

				if (Rnd(2) && !this->field_C20)
					this->PlayXA_NoRepeat(13, 13, 3, &this->field_BE8, this);
			}

			if (this->field_BF8 == 2 && this->DistanceToPlayer(1) < 350)
			{
				this->dumbAssPad = 10;
				return;
			}

			// too close to swing, back off first
			i32 dx = this->mPos.vx - pTarget->mPos.vx;
			i32 dz = this->mPos.vz - pTarget->mPos.vz;
			if (my_abs(dx) < 0xBE000 && my_abs(dz) < 0xBE000)
			{
				this->field_33C = pTarget->mPos;
				this->field_31C.bothFlags = 20;
				this->dumbAssPad = 0;
				this->field_348 = this->mPos;
				return;
			}

			Utils_CalcAim(&aim, &this->mPos, &pTarget->mPos);

			i32 turn = aim.vy - this->mAngles.vy;
			if (this->field_218 & 2)
				turn += 1023;

			if (turn < -2056)
				turn += 4096;
			else if (turn > 2056)
				turn -= 4096;

			this->field_3A4 = 2;
			for (i32 i = 0; i < 3; i++)
			{
				if (turn >= gScorpionAttacks[i].MinAngle && turn <= gScorpionAttacks[i].MaxAngle)
					this->field_3A4 = i;
			}

			const SScorpionAttack* pAttack = &gScorpionAttacks[this->field_3A4];
			this->RunAnim(pAttack->Anim, 0, -1);

			if (this->field_218 & 2)
				turn -= 1023;

			turn -= (pAttack->MinAngle + pAttack->MaxAngle) >> 1;
			if (turn < -2056)
				turn += 4096;
			else if (turn > 2056)
				turn -= 4096;

			this->SetUpTailCollisionList();
			new CAIProc_LookAt(this, this->mAngles.vy + turn, 2, 80, 200);

			if (this->field_3A4 == 2)
			{
				if (!(this->field_218 & 2) && (pTarget->mType == 316 || pTarget->mType == 401))
				{
					this->dumbAssPad = 6;
					this->field_1F8 = 90;
					return;
				}

				this->RunAnim(0x1B, 0, -1);
			}

			this->dumbAssPad++;
		}
		// fall through
		case 1:
			if (this->field_218 & 2)
			{
				this->field_218 &= ~2;
				this->dumbAssPad = 4;
				return;
			}

			SFX_PlayPos((Rnd(3) + 157) | 0x8000, &this->mPos, 0);

			if (this->field_3A4 != 2)
				this->field_218 |= 1;

			this->dumbAssPad++;
			break;
		case 2:
			if (this->field_3A4 != 2)
			{
				this->field_324 |= 4;

				const SScorpionAttack* pAttack = &gScorpionAttacks[this->field_3A4];
				if (this->mFrame >= pAttack->FirstFrame
						&& this->mFrame <= pAttack->FirstFrame + pAttack->FrameCount)
				{
					i32 res = this->MonitorTail();
					if (res == 2)
					{
						this->dumbAssPad = 5;
						return;
					}

					if (res == 0)
						this->field_218 |= 1;
					else
						this->dumbAssPad++;
				}
			}
			else if (this->mAnim == 27)
			{
				if (!this->mAnimFinished)
					return;

				this->RunAnim(gScorpionAttacks[2].Anim, 0, -1);
				this->field_218 |= 1;
			}
			else
			{
				this->field_324 |= 4;

				if (this->mFrame >= 5)
				{
					i32 hit = this->CheckTailSmack();
					if (hit & 3)
					{
						if (hit & 1)
							this->dumbAssPad = 15;
						else if (hit & 2)
							this->dumbAssPad = 5;
					}
					else
					{
						if (this->field_BF8 == 3 && !(hit & 4))
							this->field_218 |= 2;
						this->dumbAssPad++;
					}
					return;
				}
			}

			if (this->mAnimFinished)
			{
				for (i32 i = 0; i < 5; i++)
				{
					if (this->field_3B0[i].Done == 666)
						break;

					void* pOb = Mem_RecoverPointer(&this->field_3B0[i].Handle);
					if (pOb && pOb == pTarget)
					{
						if (!this->field_3B0[i].Done)
							this->field_218 |= 2;
						break;
					}
				}

				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}
			break;
		case 3:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
				this->DetermineTarget();
			}
			break;
		case 4:
			this->RunAppropriateAnim();
			if (this->field_288 & 2)
			{
				this->field_288 &= ~2;
				this->RunAnim(this->field_3A4 == 2 ? 27 : gScorpionAttacks[this->field_3A4].Anim, 0, -1);
				this->field_218 |= 1;
				SFX_PlayPos((Rnd(3) + 157) | 0x8000, &this->mPos, 0);
				this->dumbAssPad = 2;
			}
			break;
		case 5:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 18;
				this->dumbAssPad = 0;
			}
			break;
		case 6:
			this->RunAppropriateAnim();
			if (this->mAnim != this->field_294.Bytes[2] && this->mAnim != this->field_294.Bytes[3])
			{
				this->RunAnim(0x1B, 0, -1);
				this->dumbAssPad++;
			}
		// fall through
		case 7:
			if (this->mAnim == 27 && this->mAnimFinished)
				this->CycleAnim(28, 1);

			this->field_1F8 -= this->field_80;
			if (this->field_1F8 <= 0)
			{
				this->RunAnim(0x1C, this->mFrame, -1);
				this->dumbAssPad++;
			}
			break;
		case 8:
			if (this->mAnimFinished)
			{
				this->RunAnim(gScorpionAttacks[this->field_3A4].Anim, 0, -1);
				this->dumbAssPad = 1;
				this->field_218 |= 1;
			}
			break;
		case 10:
			new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 2, 80, 200);
			this->dumbAssPad++;
			break;
		case 11:
			this->field_324 |= 1;
			this->RunAppropriateAnim();
			if (this->field_288 & 2)
			{
				this->field_288 &= ~2;
				if (this->DistanceToPlayer(0) < 250)
				{
					this->RunAnim(8, 0, -1);
					new CAIProc_MonitorAttack(this, 6, 0x704, 9, 0x20);
				}
				else
				{
					this->RunAnim(9, 0, -1);
					new CAIProc_MonitorAttack(this, 6, 0xE0, 9, 0x20);
				}
				this->dumbAssPad++;
			}
			break;
		case 12:
			this->field_324 |= 1;
			if (this->field_288 & 0x20)
			{
				this->field_288 &= ~0x20;
				this->SmackSuper(G_MECHLIST_PLAYER, 0);
				this->dumbAssPad = 15;
			}
			else if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}
			break;
		case 15:
			if (this->mAnimFinished)
			{
				this->field_33C = G_MECHLIST_PLAYER->mPos;
				this->field_348 = G_MECHLIST_PLAYER->mPos - this->mPos;
				this->field_31C.bothFlags = 20;
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}


// @NotOk
// 0x487E20. Behaviour follows the original. Picks a spot to run to from which
// pTarget can be reached. Method 0 asks for a spot near the target, method 1
// circles. Returns 1 when the scorpion is now running there.
// 96 mnemonic diffs left.
i32 CScorpion::GetChaseWaypoint(CVector* pTarget, i32 method)
{
	CVector spot;
	CVector pathOut;

	if (method == 0)
	{
		this->GetWaypointNearTarget(pTarget, 0x5A000, this->field_21D, &spot);
		this->field_21D++;
	}
	else if (method == 1)
	{
		i32 angle = (200 * static_cast<u16>(this->field_1F8)) & 0xFFF;
		spot.vy = this->mPos.vy;
		spot.vx = 105 * G_RCOSSIN_TBL[angle].cos + this->mPos.vx + 420 * G_RCOSSIN_TBL[angle].cos;
		spot.vz = 105 * G_RCOSSIN_TBL[angle].sin + this->mPos.vz + 420 * G_RCOSSIN_TBL[angle].sin;
	}
	else
	{
		print_if_false(0, "Unknown method.");
	}

	i32 res = this->ScorpPathCheck(&this->mPos, &spot, &pathOut, 20);
	if (res == 2)
		spot = pathOut;
	else if (res)
		return 0;

	res = this->ScorpPathCheck(&spot, pTarget, &pathOut, 20);
	if (res && (res != 2 || Utils_CrapDist(*pTarget, pathOut) >= 550))
		return 0;

	spot.vy = this->field_29C;
	this->field_1A8[1] = spot;
	this->field_1F0 = 1;
	print_if_false(1, "What the fuck?");
	this->field_31C.bothFlags = 1;
	this->dumbAssPad = 0;

	return 1;
}

// @NotOk
// 0x487CD0. Behaviour follows the original. Goes back to its trigger node,
// by the chase waypoints when there is no straight way.
// 60 mnemonic diffs left.
void CScorpion::FindPathToWall(void)
{
	CVector node;
	CVector pathOut;

	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->Neutralize();
			Trig_GetPosition(&node, this->field_1F4);
			node.vy = this->field_29C;

			i32 res = this->ScorpPathCheck(&this->mPos, &node, &pathOut, 20);
			if (!res || (res == 2 && static_cast<u32>(Utils_CrapXZDist(pathOut, node)) < 200))
			{
				this->dumbAssPad = 0;
				this->field_31C.bothFlags = 15;
				break;
			}

			this->CycleAnim(this->field_298.Bytes[0], 1);
			this->field_1F8 = 0;
			this->dumbAssPad++;
			break;
		}
		case 1:
			if (this->field_1F8++ <= 64)
			{
				Trig_GetPosition(&node, this->field_1F4);
				node.vy = this->mPos.vy;
				if (!this->GetChaseWaypoint(&node, 1))
					break;
			}
			else
			{
				this->field_1F0 = 1;
				this->field_1A8[1] = this->mPos;
			}

			this->dumbAssPad = 0;
			this->field_31C.bothFlags = 15;
			break;
		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @NotOk
// 0x486980. Behaviour follows the original. Looks for a way to the target.
// 166 mnemonic diffs left.
void CScorpion::FindPathToTarget(void)
{
	CVector pathOut;
	CBody* pTarget = 0;

	if (this->field_BF8)
		pTarget = static_cast<CBody*>(Mem_RecoverPointer(&this->hCurrentTarget));

	if (!pTarget)
	{
		this->DetermineTarget();
		return;
	}

	if (this->field_BF8 == 2
			&& G_MECHLIST_PLAYER->field_AD4
			&& Utils_LineOfSight(&this->mPos, &G_MECHLIST_PLAYER->mPos, 0, 0))
	{
		this->field_31C.bothFlags = 6;
		this->dumbAssPad = 0;
		return;
	}

	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->Neutralize();

			if (static_cast<u32>(Utils_CrapXZDist(this->mPos, pTarget->mPos)) < 550)
			{
				this->field_31C.bothFlags = 5;
				this->dumbAssPad = 0;
				break;
			}

			CVector spot;
			i32 dx = this->mPos.vx - pTarget->mPos.vx;
			i32 dz = this->mPos.vz - pTarget->mPos.vz;

			if ((my_abs(dx) >= 0xBE000 || my_abs(dz) >= 0xBE000)
					&& Utils_LineOfSight(&this->mPos, &pTarget->mPos, 0, 1))
			{
				i32 res = this->ScorpPathCheck(&this->mPos, &pTarget->mPos, &spot, 20);
				if (!res || (res == 2 && static_cast<u32>(Utils_CrapXZDist(spot, pTarget->mPos)) < 550))
				{
					this->field_31C.bothFlags = 3;
					this->dumbAssPad = 0;
					break;
				}
			}

			this->CycleAnim(0, 1);
			this->field_1F8 = 0;
			this->dumbAssPad++;
			break;
		}
		case 1:
			if (this->field_BF8 == 2
					&& !this->ScorpPathCheck(&this->mPos, &pTarget->mPos, &pathOut, 20))
			{
				this->field_31C.bothFlags = 3;
				this->dumbAssPad = 0;
				break;
			}

			if (this->field_1F8++ <= 16)
				this->GetChaseWaypoint(&pTarget->mPos, 0);
			else
				this->dumbAssPad++;
			break;
		case 2:
			this->GetChaseWaypoint(&pTarget->mPos, 1);
			if (++this->field_1F8 > 40)
				this->dumbAssPad++;
			break;
		case 3:
			this->MoveAnywhere();
			print_if_false(this->field_1F8 < 666, "Stuck goddammit.");
			break;
		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @Ok
// @Matching
// 0x486C00. Spidey pulls at the scorpion with
// a web line, it breaks free.
void CScorpion::WebTug(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			new CAIProc_StateSwitchSendMessage(this, 15);
			this->CycleAnim(12, 1);
			this->dumbAssPad++;
			break;
		case 1:
			if (!(this->field_2A8 & 8) || this->field_1F8++ > 10)
			{
				this->RunAnim(0xD, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->mFrame >= 10)
			{
				this->dumbAssPad = 3;
				if (this->field_10C.pWhatever)
				{
					CTrapWebEffect* pWeb = static_cast<CTrapWebEffect*>(Mem_RecoverPointer(&this->field_10C));
					if (pWeb)
					{
						pWeb->Burst();
						SFX_PlayPos(0x80C6, &this->mPos, 0);
					}
					this->field_10C.pWhatever = 0;
				}
			}
			break;
		case 3:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @NotOk
// 0x487100. Behaviour follows the original. Aims the tail laser: it starts in
// front of Spidey and sweeps towards him in 30 frames.
// 52 mnemonic diffs left.
void CScorpion::SetUpTailShot(void)
{
	CVector dir;
	CVector aim;
	CSVector angles;

	angles.vx = 0;
	angles.vy = this->mAngles.vy + 900;
	angles.vz = 0;

	Utils_GetVecFromMagDir(&dir, 4096, &angles);
	dir >>= 12;
	dir *= 200;

	aim = G_MECHLIST_PLAYER->mPos;
	if (!G_MECHLIST_PLAYER->field_AD4)
	{
		i32 ground = Utils_GetGroundHeight(&G_MECHLIST_PLAYER->mPos, 300, 300, 0);
		if (ground != -1)
			aim.vy = ground;
	}

	this->field_38C = aim - dir;
	dir /= 30;
	this->field_388 = 0;
	this->field_398 = dir;
}

// @NotOk
// 0x487230. Behaviour follows the original. The tail laser.
// 109 mnemonic diffs left.
void CScorpion::ShootPlayer(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 2, 50, 170);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->field_288 & 2)
			{
				this->field_288 &= ~2;
				this->RunAnim(0x10, 0, -1);
				if (!Rnd(3) && !this->field_C20)
					Redbook_XAPlayPos(14, 0, &this->mPos, 0);
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->mAnimFinished)
			{
				this->CycleAnim(17, 1);
				this->SetUpTailShot();
				this->dumbAssPad++;
			}
			break;
		case 3:
		{
			if (this->field_388++ > 60)
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
				break;
			}

			SLineInfo line;
			i32 bHit = 0;

			SHook hook;
			hook.Part.vx = 0;
			hook.Part.vy = 0;
			hook.Part.vz = 0;
			hook.Offset = 23;
			M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&line.StartCoords), this, &hook);

			line.EndCoords = this->field_38C + this->field_398 * this->field_388;

			CVector dir;
			dir = line.EndCoords - line.StartCoords;
			line.EndCoords += dir;

			M3dColij_InitLineInfo(&line);
			M3dZone_LineToItem(&line, 1);

			if (line.pItem && line.pItem != this && line.pItem == G_MECHLIST_PLAYER)
			{
				line.EndCoords = line.Position;
				bHit = 1;
			}

			if (Utils_CheckObjectCollision(&line.StartCoords, &line.EndCoords, G_MECHLIST_PLAYER, 0))
			{
				CVector toPlayer;
				bHit = 1;
				toPlayer = G_MECHLIST_PLAYER->mPos - line.StartCoords;

				// stop the beam at Spidey
				i32 len = toPlayer.Length() << 12;
				i32 scale = len / dir.Length();
				dir >>= 12;
				dir *= scale;
				line.EndCoords = line.StartCoords + dir;

				SHitInfo info;
				info.field_0 = 6;
				info.field_8 = 20;
				info.field_4 = 15;
				info.field_C.vx = 0;
				info.field_C.vy = 0;
				info.field_C.vz = 0;
				G_MECHLIST_PLAYER->Hit(&info);

				this->field_C10 = 0;
				if (this->SetJonahHandle(&this->hCurrentTarget))
					this->field_BF8 = 1;

				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}

			CConstantLaser* pLaser = static_cast<CConstantLaser*>(Mem_RecoverPointer(&this->field_3F0));
			if (!pLaser)
			{
				pLaser = new CConstantLaser(380);
				this->field_3F0 = Mem_MakeHandle(pLaser);
				SFX_PlayPos(0x80B8, &this->mPos, 0);
			}

			pLaser->SetStartAndEnd(&line.StartCoords, &line.EndCoords, bHit);
			break;
		}
		default:
			break;
	}
}

// @Ok
// @Matching
// 0x487B80. The death scene.
void CScorpion::DieScorp(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->RunAnim(0x1A, 0, -1);
			this->field_310 = 0;
			this->Neutralize();
			this->StopMyXA();
			Redbook_XAPlayPos(15, 1, &this->mPos, 0);
			this->mCBodyFlags &= ~0x10;
			this->dumbAssPad++;
			G_MECHLIST_PLAYER->SetIgnoreInputTimer(0x8000);

			CCamera* pCamera = G_CAMERA_LIST;
			if (pCamera)
			{
				pCamera->SetMode(static_cast<ECameraMode>(3));
				pCamera->field_100 = 1;
				pCamera->mTripod = this;
				pCamera->field_140 = 1;
				pCamera->field_13C = this;
				pCamera->SetCamXOffset(0, 0);
				pCamera->SetCamYOffset(0, 0);
				pCamera->SetCamZOffset(0, 0);
				pCamera->SetCamXZDistance(450, 0);
				pCamera->SetCamYDistance(50, 0);
			}
			break;
		}
		case 1:
			if (G_CAMERA_LIST)
				G_CAMERA_LIST->SetCamAngle(G_CAMERA_LIST->field_236 + 32 * this->field_80, 16);

			if (this->mAnimFinished)
			{
				if (!(this->field_2A8 & 0x4000))
					this->SendDeathPulse();
				this->dumbAssPad++;
			}
			break;
		case 2:
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}


// @Ok
// @Matching
// 0x488580.
i32 CScorpion::IsGoingForJonah(void)
{
	return this->field_BF8 == 1;
}

// 0x5523A8. State and flags pairs for CheckStateFlags.
static SStateFlags gScorpionStateFlags[10] =
{
	{{21, 3}},
	{{9, 1}},
	{{12, 1}},
	{{3, 0x24}},
	{{15, 8}},
	{{19, 4}},
	{{2, 0x30}},
	{{18, 0x30}},
	{{16, 0x30}},
	{{17, 0x30}}
};

// @NotOk
// 0x483A80. Behaviour follows the original.
// 251 mnemonic diffs left.
i32 CScorpion::Hit(SHitInfo* pInfo)
{
	i32 oldHealth = this->mHealth;
	if (this->mHealth < 0)
		return 0;

	this->field_318 = (pInfo->field_0 & 2) ? pInfo->field_4 : 0;

	if (!(G_MECHLIST_PLAYER->field_E1C & 0x800000))
	{
		this->field_C10 = Utils_GetValueFromDifficultyLevel(200, 500, 600, 800);
		this->field_BF8 = 2;
		this->hCurrentTarget = Mem_MakeHandle(G_MECHLIST_PLAYER);
	}

	this->field_3EC = 30;

	if (this->field_318 == 23)
	{
		pInfo->field_8 = static_cast<u16>(
				(Utils_GetValueFromDifficultyLevel(200, 100, 80, 60) * pInfo->field_8 * 40) >> 12);

		if (G_MECHLIST_PLAYER->CanITalkRightNow() && Rnd(4))
			this->PlayXA_NoRepeat(14, 11, 3, &this->field_BE0, G_MECHLIST_PLAYER);
	}
	else if (this->field_318 == 6)
	{
		pInfo->field_8 = static_cast<u16>((pInfo->field_8 * 1000) >> 12);
	}

	if (((pInfo->field_0 & 4) && (this->mHealth -= pInfo->field_8) <= 0)
			|| (SFX_PlayPos((Rnd(3) + 164) | 0x8000, &this->mPos, 0), this->mHealth <= 0))
	{
		this->field_31C.bothFlags = 21;
		this->dumbAssPad = 0;
		return 1;
	}

	// tell Jonah when the scorpion gets low
	i32 low = Utils_GetValueFromDifficultyLevel(450, 450, 450, 450);
	if (oldHealth >= low && this->mHealth < low)
	{
		CSuper* pJonah = this->FindJonah();
		if (pJonah)
			new CMessage(this, reinterpret_cast<CBaddy*>(pJonah), 8, 0);
	}

	if ((this->CheckStateFlags(gScorpionStateFlags, 10) & 8) || (this->field_324 & 1))
		return 1;

	this->RunAnim(this->field_298.Bytes[0], 0, -1);
	this->field_31C.bothFlags = 9;
	this->dumbAssPad = 0;
	this->Neutralize();

	if (pInfo->field_0 & 0x18)
	{
		CVector dir;
		dir = pInfo->field_C;
		dir.vy = 0;

		if (pInfo->field_18 > 128)
		{
			this->SlideFromHit(
					(2252 * pInfo->field_18) >> 12,
					((2252 * pInfo->field_1A) >> 12) + 1,
					&dir);
		}
		else
		{
			this->SlideFromHit(pInfo->field_18, pInfo->field_1A, &dir);
		}
	}
	else if (this->field_318 == 2 || this->field_318 == 23)
	{
		CVector away;
		CVector normal;
		away.vx = this->mPos.vx - G_MECHLIST_PLAYER->mPos.vx;
		away.vy = 0;
		away.vz = this->mPos.vz - G_MECHLIST_PLAYER->mPos.vz;
		away >>= 12;
		VectorNormal(reinterpret_cast<VECTOR*>(&away), reinterpret_cast<VECTOR*>(&normal));
		normal *= 10;
		this->SlideFromHit(10, 10, &normal);
	}

	return 1;
}


// @NotOk
// 0x488590. Behaviour follows the original.
// 526 mnemonic diffs left.
void CScorpion::AI(void)
{
	if (this->field_3EC)
	{
		this->field_3EC -= this->field_80;
		if (this->field_3EC < 0)
			this->field_3EC = 0;
	}

	if (this->field_31C.bothFlags && this->mPos.vy != this->field_29C)
		this->mPos.vy = this->field_29C;

	this->RunTimer(&this->field_C10);
	this->RunTimer(&this->field_C14);
	this->RunTimer(&this->field_C18);
	this->RunTimer(&this->field_C1C);
	this->RunTimer(&this->field_C20);

	if (this->field_324 & 4)
		this->field_480 = 1;
	else
		this->field_480 = 0;

	// the boss camera, off while Spidey is on a wall or a ceiling
	if (G_MECHLIST_PLAYER->field_AD4 && !G_MECHLIST_PLAYER->field_E18)
	{
		if (this->field_C0C)
		{
			if (G_CAMERA_LIST)
			{
				this->field_328 = G_CAMERA_LIST->GetCamXZDistance();
				this->field_32A = G_CAMERA_LIST->GetCamYDistance();
				G_CAMERA_LIST->SetMode(static_cast<ECameraMode>(3));
				if (G_MECHLIST_PLAYER->field_A8.vy > 3400)
					G_MECHLIST_PLAYER->SetCeilingCamera(16);
				this->field_32C = 1;
			}

			gBossRelated = 0;
			this->field_C0C = 0;
		}
	}
	else if (!this->field_C0C && !G_MECHLIST_PLAYER->field_E18)
	{
		if (G_CAMERA_LIST)
		{
			if (!this->field_32C)
			{
				this->field_328 = G_CAMERA_LIST->GetCamXZDistance();
				this->field_32A = G_CAMERA_LIST->GetCamYDistance();
				this->field_32C = 1;
			}

			G_CAMERA_LIST->SetMode(static_cast<ECameraMode>(16));

			CCamera* pCamera = G_CAMERA_LIST;
			print_if_false(1, "bad value send to BossCamSpinRate");
			pCamera->field_2A4 = 127;

			G_CAMERA_LIST->SetCamXZDistance(this->field_328, 0);
			G_CAMERA_LIST->SetCamYDistance(this->field_32A, 0);

			pCamera = G_CAMERA_LIST;
			print_if_false(1, "bad value send to BossCamStationaryRadius");
			pCamera->field_2A8 = 0;
		}

		gBossRelated = reinterpret_cast<i32>(this);
		this->field_C0C = 1;
	}

	if (G_CAMERA_LIST->mCameraMode == 16)
	{
		G_CAMERA_LIST->field_F9 = 1;
	}
	else
	{
		CCamera* pCamera = G_CAMERA_LIST;
		pCamera->field_F9 = 0;

		for (u32 i = 0; i < 8; i++)
		{
			CItem* pItem = pCamera->field_184[i];
			if (!pItem)
				break;

			if (!G_MECHLIST_PLAYER || G_MECHLIST_PLAYER->mHeldObject != pItem)
			{
				pItem->mFlags &= ~0x800;
				pCamera->field_184[i] = 0;
			}
		}
	}

	// pick the music for the fight
	if (this->field_31C.bothFlags == 13 || !this->field_31C.bothFlags)
	{
		gMusicPhase = 2;
	}
	else if (this->field_BF8 == 2 && gMusicPhase != 0)
	{
		if (gMusicTrackEnding || gMusicPhase == 2)
		{
			gMusicPhase = 0;
			G_SFX_GLOBAL = 6666;
		}
	}
	else if (gMusicPhase != 1 && (gMusicTrackEnding || gMusicPhase == 2))
	{
		gMusicPhase = 1;
		G_SFX_GLOBAL = 6666;
	}

	if (this->field_3F8.mRegion == 0xFF)
		this->InitialiseTailPSX();

	if (this->field_440.mRegion == 0xFF)
		this->InitialiseTailSweepPSX();

	if (!(this->CheckStateFlags(gScorpionStateFlags, 10) & 4))
		this->DoPhysics(0);

	M3d_BuildTransform(this);

	if (this->field_218 & 0xC)
		this->field_C10 = 0;

	if ((this->field_218 & 4)
			&& ((this->CheckStateFlags(gScorpionStateFlags, 10) & 0x20)
				|| (this->field_31C.bothFlags == 3 && this->dumbAssPad < 666))
			&& this->field_BF8 != 2)
	{
		this->Neutralize();
		this->field_31C.bothFlags = 14;
		this->dumbAssPad = 0;
	}
	else if ((this->field_218 & 8)
			&& (this->field_31C.bothFlags == 2
				|| (this->field_31C.bothFlags == 3 && this->dumbAssPad < 666))
			&& this->field_BF8 != 2)
	{
		this->Neutralize();
		this->field_31C.bothFlags = 15;
		this->dumbAssPad = 0;
	}
	else if ((this->field_218 & 0x40)
			&& ((this->CheckStateFlags(gScorpionStateFlags, 10) & 0x10)
				|| (this->field_31C.bothFlags == 3 && this->dumbAssPad < 666)))
	{
		this->Neutralize();
		this->field_31C.bothFlags = 20;
		this->dumbAssPad = 0;
		this->field_218 &= ~0x40;
	}

	CMessage* pMessage = this->pMessage;
	if (pMessage)
	{
		for (; pMessage; pMessage = pMessage->mNext)
		{
			if (this->field_31C.bothFlags != 21 || pMessage->field_14 >= 11)
			{
				switch (pMessage->field_14)
				{
					case 5:
						if (this->field_31C.bothFlags != 10)
						{
							this->Neutralize();
							this->field_31C.bothFlags = 10;
							this->dumbAssPad = 0;
						}
						else
						{
							// keep the message until the web is still on
							if (!(this->field_324 & 2))
								continue;
							this->field_1F8 = 0;
							this->dumbAssPad = 1;
						}
						break;
					case 6:
						if (this->field_31C.bothFlags == 12)
						{
							this->field_1F8 = 0;
						}
						else
						{
							this->Neutralize();
							SFX_PlayPos(0x80A4, &this->mPos, 0);
							this->field_31C.bothFlags = 12;
							this->dumbAssPad = 0;
						}
						break;
					case 8:
						// Jonah: smash the wall at this node
						this->field_218 |= 4;
						this->field_1F4 = pMessage->mParams[0];
						break;
					case 9:
						// Jonah: get out of the way
						if (this->field_31C.bothFlags != 20 && this->field_31C.bothFlags != 1
								&& this->field_31C.bothFlags != 16 && this->field_31C.bothFlags != 17)
						{
							this->field_218 |= 0x40;
							this->field_33C = *reinterpret_cast<CVector*>(pMessage->mVects[0]);
							this->field_348 = *reinterpret_cast<CVector*>(pMessage->mVects[1]);
						}
						break;
					case 14:
						if (this->field_104.pWhatever)
						{
							CTrapWebEffect* pWeb = static_cast<CTrapWebEffect*>(Mem_RecoverPointer(&this->field_104));
							if (pWeb)
							{
								pWeb->Burst();
								SFX_PlayPos(0x80C6, &this->mPos, 0);
							}
							this->field_104.pWhatever = 0;
						}
						break;
					case 15:
						if (this->field_10C.pWhatever)
						{
							CTrapWebEffect* pWeb = static_cast<CTrapWebEffect*>(Mem_RecoverPointer(&this->field_10C));
							if (pWeb)
							{
								pWeb->Burst();
								SFX_PlayPos(0x80C6, &this->mPos, 0);
							}
							this->field_10C.pWhatever = 0;
						}
						break;
				}
			}

			pMessage->field_10 |= 1;
		}

		this->CleanUpMessages(0, 0);
	}

	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}

	this->field_2A8 &= ~0x20;
	this->field_324 = 0;

	// steps
	if (this->mAnim == 2 && (this->mFrame == 2 || this->mFrame == 17))
	{
		i32 sound = Rnd(4) + 160;
		if (sound == this->field_3AC && ++sound == 164)
			sound = 160;
		this->field_3AC = sound;
		SFX_PlayPos(sound | 0x8000, &this->mPos, 0);
	}

	switch (this->field_31C.bothFlags)
	{
		case 0:
			switch (this->dumbAssPad)
			{
				case 0:
				{
					this->field_C20 = 800;
					i32 ground = Utils_GetGroundHeight(&this->mPos, 300, 300, 0);
					if (ground != -1)
					{
						this->field_2A0 = ground;
						this->mPos.vy = ground - (this->field_21E << 12);
						this->field_29C = this->mPos.vy;
						this->dumbAssPad++;
						this->CycleAnim(this->field_298.Bytes[0], 1);
					}
					break;
				}
				case 1:
					this->DetermineTarget();
					this->field_31C.bothFlags = 13;
					this->dumbAssPad = 0;
					this->field_C18 = 500;
					break;
				default:
					print_if_false(0, "Unknown sub-state!");
					break;
			}
			break;
		case 1:
		case 15:
			this->FollowWaypoints();
			break;
		case 2:
			this->FindPathToTarget();
			break;
		case 3:
			this->field_2A8 |= 0x20000000;
			if (Mem_RecoverPointer(&this->hCurrentTarget))
			{
				this->ChaseTarget(static_cast<CBody*>(this->hCurrentTarget.pWhatever));
			}
			else
			{
				this->Neutralize();
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}
			break;
		case 5:
			this->field_2A8 |= 0x20000000;
			if (Mem_RecoverPointer(&this->hCurrentTarget))
			{
				this->AttackTarget(static_cast<CBody*>(this->hCurrentTarget.pWhatever));
			}
			else
			{
				this->Neutralize();
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}
			break;
		case 6:
			this->ShootPlayer();
			break;
		case 9:
			this->TakeHit();
			break;
		case 10:
		case 11:
			this->GetTrapped();
			break;
		case 12:
			this->WebTug();
			break;
		case 13:
			if (G_MECHLIST_PLAYER->field_1AC)
			{
				this->DoIntroSequence();
			}
			else
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}
			break;
		case 14:
			this->FindPathToWall();
			break;
		case 16:
		case 17:
			this->LookAround();
			break;
		case 18:
			this->Gloat();
			break;
		case 19:
		{
			// jumping down on to the floor
			if (this->dumbAssPad == 0)
			{
				this->RunAnim(0xA, 0, -1);
				this->dumbAssPad++;
			}
			else if (this->dumbAssPad != 1)
			{
				print_if_false(0, "Unknown substate!");
				break;
			}

			this->field_2FC = this->mPos;
			this->DoPhysics(1);

			CSuper* pJonah = this->FindJonah();
			if (pJonah
					&& static_cast<u32>(Utils_CrapXZDist(this->mPos, pJonah->mPos))
						< static_cast<u32>(static_cast<u16>(this->mRMinor) + static_cast<u16>(pJonah->mRMinor)))
			{
				this->mPos = this->field_2FC;
				this->field_1F8 = 0;
			}

			if (!this->field_1F8)
			{
				this->mVel.vz = 0;
				this->mVel.vy = 0;
				this->mVel.vx = 0;
				this->field_31C.bothFlags = 9;
				this->dumbAssPad = 0;
			}
			break;
		}
		case 20:
			this->GetOutOfPath();
			break;
		case 21:
			this->DieScorp();
			break;
		default:
			print_if_false(0, "Unknown state!");
			break;
	}

	this->DoMGSShadow();

	if (this->field_218 & 1)
	{
		for (i32 i = 0; i < 6; i++)
			gScorpionTailPrev[i] = this->mTailNodes[2 + 4 * i];
		this->field_218 &= ~1;
	}

	this->BuildTail();

	if (this->field_218 & 0x800)
	{
		new CGameScorpExplosion(&this->mTailNodes[22]);
		this->field_218 &= ~0x800;
	}

	this->field_BDC = this->field_BF8 == 2;
}


// @Bogus
// Frees one tail region, the original inlines it twice in ~CScorpion.
static void Scorpion_FreeTailRegion(u16 region, void** ppGeometry)
{
	G_PSXREGION[region].Filename[0] = 0;
	G_PSXREGION[region].Usable = 0;
	G_PSXREGION[region].Protected = 0;
	Mem_Delete(*ppGeometry);
	G_PSXREGION[region].ppModels = 0;
	Mem_Delete(G_PSXREGION[region].pColourTable);
	G_PSXREGION[region].pColourTable = 0;
	G_PSXREGION[region].NumParts = 0;
}

// @Ok
// @Matching
// 0x4836D0. Without it a deleted scorpion stays linked in BaddyList.
CScorpion::~CScorpion(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));

	if (this->field_3F8.mRegion != 0xFF)
		Scorpion_FreeTailRegion(this->field_3F8.mRegion, reinterpret_cast<void**>(&this->mpTailGeometry));

	if (this->field_440.mRegion != 0xFF)
		Scorpion_FreeTailRegion(this->field_440.mRegion, reinterpret_cast<void**>(&this->field_488));

	Panel_DestroyHealthBar();
	gBossRelated = 0;

	if (G_CAMERA_LIST)
		G_CAMERA_LIST->SetMode(CAMERAMODE_DEMO);
}

// @Ok
// @Matching
void Scorpion_CreateScorpion(const u32* stack, u32* result)
{
	u32 v2 = stack[1];
	i16* v3 = reinterpret_cast<i16*>(stack[0]);

	if (v2)
	{
		*result = reinterpret_cast<u32>(new CScorpion(v3, v2));
	}
	else
	{
		*result = reinterpret_cast<u32>(new CScorpion());
	}
}

// @Ok
// @Matching
void Scorpion_RelocatableModuleClear(void)
{
	CItem *pSearch = G_BADDY_LIST;

	while (pSearch)
	{
		CItem *pNext = pSearch->mNextItem;

		if (pSearch->mType == 310)
			delete pSearch;

		pSearch = pNext;
	}

	if (G_CAMERA_LIST)
		G_CAMERA_LIST->field_F9 = 0;
}

// @Ok
// @Matching
void Scorpion_RelocatableModuleInit(reloc_mod* pMod)
{
	pMod->mClearFunc = Scorpion_RelocatableModuleClear;
	pMod->field_C[0] = Scorpion_CreateScorpion;
	pMod->field_C[1] = Scorpion_GetCurrentTarget;
}

// @Ok
i32 CScorpion::ScorpPathCheck(
		CVector* a2,
		CVector* a3,
		CVector* a4,
		i32 a5)
{
	CVector v9; // [sp+38h] [-28h] BYREF
	CVector v10; // [sp+44h] [-1Ch] BYREF

	v10 = *a2;
	v9 = *a3;

	v9.vy = this->mPos.vy + ((this->field_21E - 20) << 12);
	v10.vy = v9.vy;
	this->FindJonah();

	return this->PathCheck(&v10, &v9, a4, a5);
}

// @Ok
i32 CScorpion::PathLooksGood(CVector *pVector)
{
	if (this->ScorpPathCheck(&this->mPos, pVector, 0, 20))
		return 0;

	pVector->vy = this->mPos.vy;
	this->field_1A8[1] = *pVector;
	this->field_1F0 = 1;
	this->field_31C.bothFlags = 1;
	this->dumbAssPad = 0;
	this->field_218 |= 0x80;

	return 1;
}

// @Ok
void INLINE CScorpion::PlayXA_NoRepeat(i32 a2, i32 a3, i32 a4, i32 *a5, CBody* pBody)
{
	if (!this->field_C20)
	{
		i32 v11 = a3 + Rnd(a4);
		if (v11 == *a5 && ++v11 >= a3 + a4)
		{
			v11 = a3;
		}

		*a5 = v11;

		if (Redbook_XAPlayPos(a2, v11, &pBody->mPos, 0))
				pBody->AttachXA(a2, v11);
	}
}

// @Ok
void CScorpion::GetTrapped(void)
{
	i32 **v6;
	i32 v7;
	i32 v8;
	switch (this->dumbAssPad)
	{
		case 0:
			new CAIProc_StateSwitchSendMessage(this, 14);

			this->CycleAnim(12, 1);
			this->field_BD4 = 0;
			this->field_BD8 = 0;
			this->field_1F8 = 5;
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mAnimFinished)
				this->CycleAnim(12, 1);

			this->field_324 |= 2;
			if (this->field_BD8 > 0)
				this->field_BD8 -= 1;

			if (--this->field_1F8 <= 0)
			{
				v6 = reinterpret_cast<i32**>(Mem_RecoverPointer(&this->field_104));
				if (!v6 || (v7 = this->field_BD4, v8 = v6[17][15], v7 == v8))
				{
					this->dumbAssPad++;
				}
				else
				{
					this->field_BD8 += (8000 * (v8 - v7)) >> 12;
					this->field_1F8 = 5;
					this->field_BD4 = v6[17][15];
				}
			}

			break;
		case 2:
			this->field_324 |= 2;
			this->RunTimer(&this->field_BD8);
			if (this->field_BD8 <= 0)
			{
				this->RunAnim(0xC,
						this->mAnim == 12 ? this->mFrame : 0,
						-1);
				this->dumbAssPad++;
			}
			break;
		case 3:
			this->field_324 |= 2;
			if (this->mAnimFinished)
			{
				this->RunAnim(0xD, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 4:
			if (this->mFrame >= 10)
			{
				if (this->field_104.pWhatever)
				{
					CTrapWebEffect* pWeb = reinterpret_cast<CTrapWebEffect*>(
							Mem_RecoverPointer(&this->field_104));
					if (pWeb)
					{
						SFX_PlayPos(0x80C6, &this->mPos, 0);
						pWeb->Burst();
					}
					
					this->field_104.pWhatever = 0;
				}
				this->field_31C.bothFlags = 11;
				this->dumbAssPad++;
			}
			else
			{
				this->field_324 |= 2;
			}
			break;
		case 5:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @Ok
void INLINE CScorpion::NextRoom(void)
{
	this->field_218 &= 0xFFFFFFE7;
}

// @Ok
INLINE void* CScorpion::GetCurrentTarget(void)
{
	if (!this->field_BF8)
	{
		return NULL;
	}

	return Mem_RecoverPointer(&this->hCurrentTarget);
}

// @Ok
void Scorpion_GetCurrentTarget(const u32* pOne, u32* pTarget)
{
	CScorpion *pScorp = reinterpret_cast<CScorpion*>(*pOne);
	*pTarget = reinterpret_cast<u32>(pScorp->GetCurrentTarget());
}


// @Ok
INLINE CSuper* CScorpion::FindJonah(void)
{
	if (this->field_BEC)
		return field_BEC;


	for (CSuper* cur = G_BADDY_LIST; cur; cur = reinterpret_cast<CSuper*>(cur->mNextItem))
	{
		if (cur->mType == 316)
		{
			this->field_BEC = cur;
			return this->field_BEC;
		}
	}

	return NULL;
}

// @Ok
i32 INLINE CScorpion::SetJonahHandle(SHandle* pHandle)
{
	print_if_false(&pHandle != 0, "what in the name of Dog?");
	CSuper *pJonah = this->FindJonah();
	if (!pJonah)
		return 0;

	*pHandle = Mem_MakeHandle(pJonah);
	return 1;
}


// @Ok
void CScorpion::DoIntroSequence(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			if (this->SetJonahHandle(&this->hCurrentTarget))
			{
				new CAIProc_LookAt(
						this,
						reinterpret_cast<CBody*>(this->hCurrentTarget.pWhatever),
						0,
						2,
						50,
						170);
				this->dumbAssPad++;
			}
			else
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}
			break;
		case 1:
			if (this->field_288 & 2)
			{
				this->field_1F8 = 600;
				this->field_288 &= 0xFFFFFFFD;
				this->dumbAssPad = 2;
			}
			break;
		case 2:
			this->field_1F8 -= this->field_80;
			if (this->field_1F8 <= 0)
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @Ok
INLINE u32 CScorpion::WhatShouldIDo(void)
{
	CSuper *pJonah = this->FindJonah();
	if (pJonah)
	{
		u32 res;
		Reloc_CallUserFunction("jonah", 1, reinterpret_cast<u32*>(&pJonah), &res);
		return res;
	}

	return 0;
}


// @Ok
INLINE void CScorpion::TargetPlayer(i32 a2)
{
	this->field_C10 = a2;
	this->field_BF8 = 2;
	this->hCurrentTarget = Mem_MakeHandle(G_MECHLIST_PLAYER);
}

// @Ok
// picks a nearby type 316 object (an unmodeled class, its position handle
// is read raw at +0x364) as a one shot target, then on later calls looks at
// EnvironmentalObjectList (type 401 entries) for up to 4 candidates in line
// of sight and picks one at random. field_364/368 and the
// EnvironmentalObjectList entry layout are guesses from the disasm, not
// from any header.
// Fixed against the real disasm (0x487880): the far/close check was
// inverted (must trigger the path check when the target is FAR, dx or dz
// >= 0xBE000, not when it is close), ScorpPathCheck's third (out) argument
// must be a fresh local CVector, not &this->mPos (that arg gets clobbered
// by PathCheck, so passing this->mPos there corrupts our own position),
// the distance check after a path result of 2 reads that same out param,
// not this->mPos, the primary-target-kept path reuses the already
// recovered raw handle (h) instead of calling Mem_MakeHandle again, and
// the candidate aim point averages the candidate with the tracked target
// (target->mPos), not with this->mPos.
i32 CScorpion::GetEnvironmentalObjectTarget(void)
{
	CBody *obj = reinterpret_cast<CBody*>(this->field_BEC);

	if (!obj)
	{
		obj = reinterpret_cast<CBody*>(G_BADDY_LIST);
		if (!obj)
		{
			return 0;
		}

		while (obj->mType != 316)
		{
			obj = reinterpret_cast<CBody*>(obj->mNextItem);
			if (!obj)
			{
				return 0;
			}
		}

		this->field_BEC = reinterpret_cast<CSuper*>(obj);
	}

	SHandle h;
	h.pWhatever = *reinterpret_cast<void**>(reinterpret_cast<char*>(obj) + 0x364);
	h.Id = *reinterpret_cast<u32*>(reinterpret_cast<char*>(obj) + 0x368);

	if (!h.pWhatever)
	{
		return 0;
	}

	if (!Mem_RecoverPointer(&h))
	{
		return 0;
	}

	this->field_BF8 = 3;
	CBody *target = reinterpret_cast<CBody*>(Mem_RecoverPointer(&h));

	i32 keepPrimary = 0;

	if ((this->field_218 & 0x10) || Rnd(2))
	{
		i32 dx = this->mPos.vx - target->mPos.vx;
		i32 dz = this->mPos.vz - target->mPos.vz;

		if (dx < 0) dx = -dx;
		if (dz < 0) dz = -dz;

		if ((dx >= 0xBE000 || dz >= 0xBE000) && Utils_LineOfSight(&this->mPos, &target->mPos, 0, 1))
		{
			CVector pathOut;
			i32 res = this->ScorpPathCheck(&this->mPos, &target->mPos, &pathOut, 0x14);

			if (res == 0 || (res == 2 && Utils_CrapXZDist(pathOut, target->mPos) < 0x226))
			{
				keepPrimary = 1;
			}
		}
	}

	if (!keepPrimary)
	{
		CBody *candidates[4];
		i32 count = 0;
		CBody *cur = reinterpret_cast<CBody*>(G_ENVIRONMENTAL_OBJECT_LIST);

		while (cur && count < 4)
		{
			if (cur != target && cur->mType == 401)
			{
				i32 dx = this->mPos.vx - cur->mPos.vx;
				i32 dz = this->mPos.vz - cur->mPos.vz;

				if (dx < 0) dx = -dx;
				if (dz < 0) dz = -dz;

				if ((dx >= 0xBE000 || dz >= 0xBE000) && Utils_LineOfSight(&this->mPos, &cur->mPos, 0, 1))
				{
					CVector pathOut;
					i32 res = this->ScorpPathCheck(&this->mPos, &cur->mPos, &pathOut, 0x14);

					if (res == 0 || (res == 2 && Utils_CrapXZDist(pathOut, cur->mPos) < 0x226))
					{
						candidates[count] = cur;
						count++;
					}
				}
			}

			cur = reinterpret_cast<CBody*>(cur->mNextItem);
		}

		if (count)
		{
			CBody *picked = candidates[Rnd(count)];
			CVector aimPos = (picked->mPos + target->mPos) >> 1;

			this->field_C00 = aimPos;
			this->hCurrentTarget = Mem_MakeHandle(picked);
			this->field_218 = (this->field_218 & ~0x20) | 0x10;
			return 1;
		}
	}

	this->field_C00 = target->mPos;
	this->hCurrentTarget = h;
	this->field_218 |= 0x20;
	return 1;
}

// @Ok
// @Test
void CScorpion::DetermineTarget(void)
{
	if (this->field_C10)
	{
		this->field_BF8 = 2;
		this->hCurrentTarget = Mem_MakeHandle(G_MECHLIST_PLAYER);
	}
	else
	{
		if (!this->hCurrentTarget.pWhatever || !Mem_RecoverPointer(&this->hCurrentTarget))
		{
			this->field_BF8 = 2;
			this->hCurrentTarget = Mem_MakeHandle(G_MECHLIST_PLAYER);
		}

		switch (this->WhatShouldIDo())
		{
			case 1:
				if (this->SetJonahHandle(&this->hCurrentTarget))
				{
					this->field_BF8 = 1;
					this->field_31C.bothFlags = 2;
					this->dumbAssPad = 0;
				}
				break;
			case 2:
				if (this->field_C14 || !this->GetEnvironmentalObjectTarget())
				{
					if (this->field_31C.bothFlags != 3 || this->field_BF8 != 2)
					{
						this->hCurrentTarget = Mem_MakeHandle(G_MECHLIST_PLAYER);
						this->field_BF8 = 2;
						this->field_31C.bothFlags = 3;
						this->dumbAssPad = 0;
					}
				}
				else
				{
					this->field_31C.bothFlags = 16;
					this->dumbAssPad = 0;
				}
				break;
			default:
				this->TargetPlayer(this->field_C10 <= 180 ? 180 : this->field_C10);

				if (this->field_31C.bothFlags != 3)
				{
					this->field_31C.bothFlags = 3;
					this->dumbAssPad = 0;
				}
				break;
		}
	}
}

// @Ok
void CScorpion::Gloat(void)
{
	switch ( this->dumbAssPad )
	{
		case 0:
			if ( (this->field_218 & 0x1000) == 0 )
				SFX_PlayPos(0x80A7, &this->mPos, 0);
			++this->dumbAssPad;
		case 1:
			this->Neutralize();
			this->field_1F8 = 0;
			this->RunAnim(0xE, 0, -1);
			++this->dumbAssPad;
			break;
		case 2:
			if ( this->mAnimFinished )
				this->CycleAnim(this->field_298.Bytes[0], 1);
			this->RunTimer(&this->field_1F8);
			if ( !this->field_1F8 )
			{
				this->RunAnim(this->mAnim, this->mFrame, -1);
				++this->dumbAssPad;
			}
			break;
		case 3:
			if ( this->mAnimFinished )
			{
				if ( this->field_C18 )
				{
					this->RunAnim(this->field_298.Bytes[0], 0, -1);
				}
				else
				{
					this->DetermineTarget();
					this->field_31C.bothFlags = 2;
					this->dumbAssPad = 0;
				}
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}


// @Ok
void CScorpion::TakeHit(void)
{
	switch( this->dumbAssPad)
	{
		case 0:
			this->field_310 = 0;
			new CAIProc_LookAt(
					this,
					G_MECHLIST_PLAYER,
					0,
					2,
					80,
					200);

			this->field_230 = Utils_GetValueFromDifficultyLevel(40, 30, 21, 21);
			this->dumbAssPad = 4;

			if (this->mAnim != 10)
				this->RunAnim(0xA, 0, -1);

			break;
		case 4:
			this->RunTimer(&this->field_230);
			if (!this->field_230)
			{
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @Ok
CConstantLaser::~CConstantLaser(void)
{
	delete reinterpret_cast<CClass*>(this->field_3C);
	delete reinterpret_cast<CClass*>(this->field_40);
	delete reinterpret_cast<CClass*>(this->field_5C);
}

// @Ok
CConstantLaser::CConstantLaser(i32 a2)
{
	this->field_60 = a2;
	this->SetRGB(128, 128, 0, 255, 255, 128, 128, 128, 0, 255, 255, 255);
}

// @Ok
INLINE void CConstantLaser::SetRGB(
		u8 a2,
		u8 a3,
		u8 a4,
		u8 a5,
		u8 a6,
		u8 a7,
		u8 a8,
		u8 a9,
		u8 a10,
		u8 a11,
		u8 a12,
		u8 a13)
{
	this->field_4C[0] = a2;
	this->field_4C[1] = a3;
	this->field_4C[2] = a4;
	this->field_4C[3] = a5;
	this->field_4C[4] = a6;
	this->field_4C[5] = a7;
	this->field_4C[6] = a8;
	this->field_4C[7] = a9;
	this->field_4C[8] = a10;
	this->field_4C[9] = a11;
	this->field_4C[10] = a12;
	this->field_4C[11] = a13;
}


// @NotOk
// 0x48A350. Behaviour follows the original. A jittered beam of 20 points from
// pStart to pEnd, redrawn every frame it is called, with a glow at pStart.
// 105 mnemonic diffs left, register allocation in the point loops.
void CConstantLaser::SetStartAndEnd(const CVector* pStart, const CVector* pEnd, i32)
{
	if (!this->field_58)
		this->field_58 = SFX_Play(0x81CD, 0x2000, 0);

	if (!this->field_3C)
	{
		this->field_3C = new CGouraudRibbon(20, 0);
		this->field_3C->mProtected = 1;
		this->field_3C->SetWidth(16);

		this->field_40 = new CGouraudRibbon(20, 0);
		this->field_40->mProtected = 1;
		this->field_40->SetWidth(8);
	}

	if (!this->field_5C)
	{
		this->field_5C = new CGlow(7, 1);
		this->field_5C->mProtected = 1;
		this->field_5C->SetCentreRGB(this->field_4C[9], this->field_4C[10], this->field_4C[11]);
		this->field_5C->SetRGB(this->field_4C[6], this->field_4C[7], this->field_4C[8]);
		this->field_5C->SetFringeRGB(0, 0, 0, 0);
		this->field_5C->SetFringeWidth(0, (10 * this->field_60) >> 8);
		this->field_5C->mFrigDeltaZ = 20;
	}

	CVector side;
	Utils_CalcUnitFacingCamera(pStart, pEnd, &side);
	print_if_false(1, "CONSTANT_NUMPOINTS too small");

	CVector step = (*pEnd - *pStart) / 19;

	this->field_40->mpPoints[0].Pos.vx = this->field_3C->mpPoints[0].Pos.vx = pStart->vx;
	this->field_40->mpPoints[0].Pos.vy = this->field_3C->mpPoints[0].Pos.vy = pStart->vy;
	this->field_40->mpPoints[0].Pos.vz = this->field_3C->mpPoints[0].Pos.vz = pStart->vz;

	this->field_40->mpPoints[19].Pos.vx = this->field_3C->mpPoints[19].Pos.vx = pEnd->vx;
	this->field_40->mpPoints[19].Pos.vy = this->field_3C->mpPoints[19].Pos.vy = pEnd->vy;
	this->field_40->mpPoints[19].Pos.vz = this->field_3C->mpPoints[19].Pos.vz = pEnd->vz;

	CVector cur;
	cur.vx = step.vx + pStart->vx;
	cur.vy = step.vy + pStart->vy;
	cur.vz = step.vz + pStart->vz;
	for (i32 i = 1; i < 19; i++)
	{
		i32 r = Rnd(41) - 20;

		this->field_40->mpPoints[i].Pos.vx = this->field_3C->mpPoints[i].Pos.vx = cur.vx + side.vx * r;
		this->field_40->mpPoints[i].Pos.vy = this->field_3C->mpPoints[i].Pos.vy = cur.vy + r * side.vy;
		this->field_40->mpPoints[i].Pos.vz = this->field_3C->mpPoints[i].Pos.vz = cur.vz + r * side.vz;

		cur.vx += step.vx;
		cur.vy += step.vy;
		cur.vz += step.vz;
	}

	this->field_3C->SetRGB(this->field_4C[0], this->field_4C[1], this->field_4C[2]);

	i32 flicker = static_cast<i16>(Rnd(64)) + 192;
	this->field_40->SetRGB(
			(flicker * this->field_4C[3]) >> 8,
			(flicker * this->field_4C[4]) >> 8,
			(flicker * this->field_4C[5]) >> 8);

	for (i32 j = 1; j < 19; j++)
		this->field_3C->mpPoints[j].Width = Rnd(7) + 20;

	this->field_3C->mpPoints[0].Width = 8;
	this->field_3C->mpPoints[19].Width = 8;

	if (this->field_5C)
	{
		i32 radius = (20 * this->field_60) >> 8;
		for (u32 k = 0; k < this->field_5C->mNumSections; k++)
			this->field_5C->mpSections[k].Radius = radius + Rnd(radius);

		this->field_5C->mAngle = Rnd(1024);
		this->field_5C->SetPos(*pStart);
	}

	this->field_44 = 1;
}

// @Ok
// @Matching
// 0x48A7B0
void CConstantLaser::Move(void)
{
	if (!this->field_44)
	{
		if (this->field_58)
			SFX_Stop(this->field_58);
		this->Die();
	}

	this->field_44 = 0;
}

// 0x00552404 and 0x0055241C. The four hook offsets TailRenderer rings the
// first tail node with, and the hook at the middle of that ring. Read out of
// the exe (they sit right after M3d_ScorpionLight, which ends at 0x00552404),
// they are a circle of radius 240 around (0, 368, 464) in the XZ plane. All
// five use bone 2.
static const i16 gTailBaseRingHooks[4][3] = {
	{ 0, 368, 704 },
	{ 240, 368, 464 },
	{ 0, 368, 224 },
	{ -239, 368, 464 }
};
static const i16 gTailBaseHook[3] = { 0, 368, 464 };

// 0x00552424 and 0x0055243C. The same for the tail tip: a circle of radius
// 120 around (0, -1, 0), all on bone 0.
static const i16 gTailTipRingHooks[4][3] = {
	{ 120, -1, 0 },
	{ 0, -1, -120 },
	{ -119, -1, 0 },
	{ 0, -1, 120 }
};
static const i16 gTailTipHook[3] = { 0, -1, 0 };

// @Ok
// 0x00489810, 1872 bytes. CBaddy vtable slot 17 for CScorpion, confirmed from
// the class vtable at 0x0053BE2C (slot 17 = 0x489810, the same slot CDocOc
// fills with RenderClaws). Rebuilds the tail geometry every frame: a ring of
// four vertices and four normals around each of the 23 tail nodes, then hands
// the tail item to M3d_Render.
//
// The first ring and the last ring are not generated, they come straight from
// model hooks. Every ring in between is swept out with a Frenet style frame:
// the chord to the next node is the tangent, the previous ring's first normal
// seeds it, and a pair of GTE cross products keeps the frame upright. The ring
// radius tapers off along the tail with a sine.
void CScorpion::TailRenderer(void)
{
	if (this->field_3F8.mRegion == 0xFF)
		return;

	// the tail item sits at the midpoint of the first and the last node, so
	// every vertex can be stored relative to it as an i16
	this->field_3F8.mPos.vx = this->mTailNodes[0].vx
			+ (this->mTailNodes[22].vx - this->mTailNodes[0].vx) / 2;
	this->field_3F8.mPos.vy = this->mTailNodes[0].vy
			+ (this->mTailNodes[22].vy - this->mTailNodes[0].vy) / 2;
	this->field_3F8.mPos.vz = this->mTailNodes[0].vz
			+ (this->mTailNodes[22].vz - this->mTailNodes[0].vz) / 2;

	i32 firstX = (this->mTailNodes[0].vx - this->field_3F8.mPos.vx) >> 12;
	i32 firstY = (this->mTailNodes[0].vy - this->field_3F8.mPos.vy) >> 12;
	i32 firstZ = (this->mTailNodes[0].vz - this->field_3F8.mPos.vz) >> 12;
	i32 lastX = (this->mTailNodes[22].vx - this->field_3F8.mPos.vx) >> 12;
	i32 lastY = (this->mTailNodes[22].vy - this->field_3F8.mPos.vy) >> 12;
	i32 lastZ = (this->mTailNodes[22].vz - this->field_3F8.mPos.vz) >> 12;

	STailGeometry *pGeom = this->mpTailGeometry;

	// low half is the bigger of the two, high half the smaller
	if (firstX >= lastX)
		pGeom->BoundsX = ((lastX & 0xFFFF) << 16) | (firstX & 0xFFFF);
	else
		pGeom->BoundsX = ((firstX & 0xFFFF) << 16) | (lastX & 0xFFFF);

	if (firstY >= lastY)
		pGeom->BoundsY = ((lastY & 0xFFFF) << 16) | (firstY & 0xFFFF);
	else
		pGeom->BoundsY = ((firstY & 0xFFFF) << 16) | (lastY & 0xFFFF);

	if (firstZ >= lastZ)
		pGeom->BoundsZ = ((lastZ & 0xFFFF) << 16) | (firstZ & 0xFFFF);
	else
		pGeom->BoundsZ = ((firstZ & 0xFFFF) << 16) | (lastZ & 0xFFFF);

	CVector normal;
	CVector binormal;

	normal.vx = 0;
	normal.vy = 0;
	normal.vz = 0;
	binormal.vx = 0;
	binormal.vy = 0;
	binormal.vz = 0;

	for (u32 node = 0; node < 23; node++)
	{
		if (node == 0)
		{
			SHook hook;
			CVector centre;

			hook.Part.vx = gTailBaseHook[0];
			hook.Part.vy = gTailBaseHook[1];
			hook.Part.vz = gTailBaseHook[2];
			hook.Offset = 2;

			centre.vx = 0;
			centre.vy = 0;
			centre.vz = 0;
			M3dUtils_GetDynamicHookPosition(
					reinterpret_cast<VECTOR*>(&centre), this, &hook);

			for (u32 i = 0; i < 4; i++)
			{
				CVector pos;

				pos.vx = 0;
				pos.vy = 0;
				pos.vz = 0;

				hook.Part.vx = gTailBaseRingHooks[i][0];
				hook.Part.vy = gTailBaseRingHooks[i][1];
				hook.Part.vz = gTailBaseRingHooks[i][2];

				M3dUtils_GetDynamicHookPosition(
						reinterpret_cast<VECTOR*>(&pos), this, &hook);

				CVector out = (pos - centre) >> 6;
				VectorNormal(reinterpret_cast<VECTOR*>(&out),
						reinterpret_cast<VECTOR*>(&out));

				pGeom->Normals[i].vx = static_cast<i16>(out.vx);
				pGeom->Normals[i].vy = static_cast<i16>(out.vy);
				pGeom->Normals[i].vz = static_cast<i16>(out.vz);
				pGeom->Normals[i].pad = 0;

				pGeom->Vertices[i].vx = static_cast<i16>(
						(pos.vx - this->field_3F8.mPos.vx) >> 12);
				pGeom->Vertices[i].vy = static_cast<i16>(
						(pos.vy - this->field_3F8.mPos.vy) >> 12);
				pGeom->Vertices[i].vz = static_cast<i16>(
						(pos.vz - this->field_3F8.mPos.vz) >> 12);
				pGeom->Vertices[i].pad = 0;

				if (i == 0)
					normal = out;
			}

			continue;
		}

		// the tangent along the tail, the last node uses the chord behind it
		// because there is no node after it
		const CVector *pNode;
		CVector tangent;

		tangent.vx = 0;
		tangent.vy = 0;
		tangent.vz = 0;

		if (node == 22)
		{
			pNode = &this->mTailNodes[22];
			tangent = (this->mTailNodes[22] - this->mTailNodes[21]) >> 6;
		}
		else
		{
			pNode = &this->mTailNodes[node];
			tangent = (this->mTailNodes[node + 1] - this->mTailNodes[node]) >> 6;
		}

		VectorNormal(reinterpret_cast<VECTOR*>(&tangent),
				reinterpret_cast<VECTOR*>(&tangent));

		// binormal = tangent x normal, then normal = binormal x tangent, so the
		// frame stays square as the tail bends
		gte_ldopv1(reinterpret_cast<VECTOR*>(&tangent));
		gte_ldopv2(reinterpret_cast<VECTOR*>(&normal));
		gte_op12();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&binormal));

		VectorNormal(reinterpret_cast<VECTOR*>(&binormal),
				reinterpret_cast<VECTOR*>(&binormal));

		gte_ldopv1(reinterpret_cast<VECTOR*>(&binormal));
		gte_ldopv2(reinterpret_cast<VECTOR*>(&tangent));
		gte_op12();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&normal));

		i32 taper = 16 - ((G_RCOSSIN_TBL[(42 * (node + 1)) & 0xFFF].sin * 8) >> 12);

		if (node == 22)
		{
			// the tip ring is not swept, it comes from model hooks like the
			// first one does (the frame built above goes unused here)
			SHook hook;
			CVector centre;

			hook.Part.vx = gTailTipHook[0];
			hook.Part.vy = gTailTipHook[1];
			hook.Part.vz = gTailTipHook[2];
			hook.Offset = 0;

			centre.vx = 0;
			centre.vy = 0;
			centre.vz = 0;
			M3dUtils_GetDynamicHookPosition(
					reinterpret_cast<VECTOR*>(&centre), this, &hook);

			for (u32 i = 0; i < 4; i++)
			{
				CVector pos;

				pos.vx = 0;
				pos.vy = 0;
				pos.vz = 0;

				hook.Part.vx = gTailTipRingHooks[i][0];
				hook.Part.vy = gTailTipRingHooks[i][1];
				hook.Part.vz = gTailTipRingHooks[i][2];

				M3dUtils_GetDynamicHookPosition(
						reinterpret_cast<VECTOR*>(&pos), this, &hook);

				CVector out = (pos - centre) >> 6;

				// unlike the first ring this one is normalised straight into the
				// i16 slot
				VectorNormalS(reinterpret_cast<VECTOR*>(&out),
						&pGeom->Normals[22 * 4 + i]);
				pGeom->Normals[22 * 4 + i].pad = 0;

				pGeom->Vertices[22 * 4 + i].vx = static_cast<i16>(
						(pos.vx - this->field_3F8.mPos.vx) >> 12);
				pGeom->Vertices[22 * 4 + i].vy = static_cast<i16>(
						(pos.vy - this->field_3F8.mPos.vy) >> 12);
				pGeom->Vertices[22 * 4 + i].vz = static_cast<i16>(
						(pos.vz - this->field_3F8.mPos.vz) >> 12);
				pGeom->Vertices[22 * 4 + i].pad = 0;
			}

			continue;
		}

		// sweep four points a quarter turn apart around the node
		for (u32 i = 0; i < 4; i++)
		{
			i32 angle = (i << 10) & 0xFFF;
			i32 sinA = G_RCOSSIN_TBL[angle].sin;
			i32 cosA = G_RCOSSIN_TBL[angle].cos;

			i32 nx = ((sinA * binormal.vx) >> 12) + ((cosA * normal.vx) >> 12);
			i32 ny = ((binormal.vy * sinA) >> 12) + ((normal.vy * cosA) >> 12);
			i32 nz = ((binormal.vz * sinA) >> 12) + ((normal.vz * cosA) >> 12);

			pGeom->Normals[node * 4 + i].vx = static_cast<i16>(nx);
			pGeom->Normals[node * 4 + i].vy = static_cast<i16>(ny);
			pGeom->Normals[node * 4 + i].vz = static_cast<i16>(nz);
			pGeom->Normals[node * 4 + i].pad = 0;

			// the original shifts the offset node position right with shr while
			// it shifts the tail centre with sar, so a node behind the origin
			// wraps instead of going negative. Kept as it is
			u32 vx = static_cast<u32>(
					static_cast<i16>(nx) * taper + pNode->vx) >> 12;
			u32 vy = static_cast<u32>(
					static_cast<i16>(ny) * taper + pNode->vy) >> 12;
			u32 vz = static_cast<u32>(
					static_cast<i16>(nz) * taper + pNode->vz) >> 12;

			pGeom->Vertices[node * 4 + i].vx = static_cast<i16>(
					static_cast<i32>(vx) - (this->field_3F8.mPos.vx >> 12));
			pGeom->Vertices[node * 4 + i].vy = static_cast<i16>(
					static_cast<i32>(vy) - (this->field_3F8.mPos.vy >> 12));
			pGeom->Vertices[node * 4 + i].vz = static_cast<i16>(
					static_cast<i32>(vz) - (this->field_3F8.mPos.vz >> 12));
			pGeom->Vertices[node * 4 + i].pad = 0;
		}
	}

	*gM3dNoDcModelData = 1;
	M3d_Render(&this->field_3F8);
	*gM3dNoDcModelData = 0;
}

// @NotOk
// 0x482D60. Behaviour follows the original, the base constructor is the
// preview one. The original writes the whole thing out in one function.
// 100 mnemonic diffs left because of that split.
CGameTailRing::CGameTailRing(CVector* pPos, i32 a3, i32 a4, i32 a5, i32 a6, i32 a7,
		u8 a8, u8 a9, i32 a10, i32 a11)
	: CTailRing(pPos, a3, a4, a5, a6, a7, a8, a9, a10, a11)
{
	this->mCBodyFlags &= ~2;
}

// @NotOk
// 0x482F20. Behaviour follows the original.
// 103 mnemonic diffs left, mostly because the ring constructor gets inlined.
CGameScorpExplosion::CGameScorpExplosion(CVector* pPos)
{
	CVector pos = *pPos;
	pos.vy = Web_GetGroundY(&pos);

	this->field_3C = Mem_MakeHandle(
			new CGameTailRing(&pos, 0, 4096, 2048, 350, 6, 0, 8, 30, 105));
	this->field_44 = Mem_MakeHandle(
			new CGameTailRing(&pos, 0, 4096, 2048, 199, 7, 0, 8, 30, 105));

	CGrenadeWave* pWave = new CGrenadeWave(&pos, 255, 200, 0, 250, 7);
	pWave->mMask = 0xFFFFFFC0;
	pWave->mAngle = 1024;

	CSVector dir;
	dir.vy = 0;
	dir.vx = -312;

	CVector spot;
	spot.vx = 0;
	spot.vz = 0;
	spot.vy = pos.vy;

	for (i32 i = 10; i != 0; i--)
	{
		dir.vy = static_cast<i16>(Rnd(4096));

		i32 sinYaw = G_RCOSSIN_TBL[dir.vy & 0xFFF].sin;
		i32 cosYaw = 5 * G_RCOSSIN_TBL[dir.vy & 0xFFF].cos;

		spot.vx = pPos->vx - 80 * sinYaw;
		spot.vz = pPos->vz - 16 * cosYaw;

		new CPingLine(&spot, &dir, 255, 128, 0, 50, 200, Rnd(50) + 30);
	}
}

void validate_CScorpion(void){
	VALIDATE_SIZE(CScorpion, 0xC28);

	VALIDATE(CScorpion, field_324, 0x324);
	VALIDATE(CScorpion, field_3EC, 0x3EC);
	VALIDATE(CScorpion, mpTailGeometry, 0x43C);
	VALIDATE(CScorpion, mTailNodes, 0x4BC);

	VALIDATE(CScorpion, field_3F8, 0x3F8);
	VALIDATE(CScorpion, field_440, 0x440);
	VALIDATE(CScorpion, field_488, 0x488);

	VALIDATE(CScorpion, field_BD4, 0xBD4);
	VALIDATE(CScorpion, field_BD8, 0xBD8);

	VALIDATE(CScorpion, field_BE8, 0xBE8);
	VALIDATE(CScorpion, field_BEC, 0xBEC);

	VALIDATE(CScorpion, hCurrentTarget, 0xBF0);
	VALIDATE(CScorpion, field_BF8, 0xBF8);

	VALIDATE(CScorpion, field_C00, 0xC00);
	VALIDATE(CScorpion, field_C0C, 0xC0C);

	VALIDATE(CScorpion, field_C10, 0xC10);
	VALIDATE(CScorpion, field_C14, 0xC14);
	VALIDATE(CScorpion, field_C18, 0xC18);
	VALIDATE(CScorpion, field_C20, 0xC20);
	VALIDATE(CScorpion, field_C24, 0xC24);

	VALIDATE(CScorpion, field_32C, 0x32C);
	VALIDATE(CScorpion, field_330, 0x330);
	VALIDATE(CScorpion, field_36C, 0x36C);
	VALIDATE(CScorpion, field_384, 0x384);
	VALIDATE(CScorpion, field_38C, 0x38C);
	VALIDATE(CScorpion, field_3A4, 0x3A4);
	VALIDATE(CScorpion, field_3A8, 0x3A8);
	VALIDATE(CScorpion, field_3B0, 0x3B0);
	VALIDATE(CScorpion, field_3F0, 0x3F0);
	VALIDATE(CScorpion, field_480, 0x480);
	VALIDATE(CScorpion, field_48C, 0x48C);
	VALIDATE(CScorpion, mTailHistory, 0x5D0);
	VALIDATE(CScorpion, field_BDC, 0xBDC);
	VALIDATE(CScorpion, field_BE0, 0xBE0);
	VALIDATE(CScorpion, field_BE4, 0xBE4);
	VALIDATE(CScorpion, field_BFC, 0xBFC);
}

void validate_CConstantLaser(void)
{
	VALIDATE_SIZE(CConstantLaser, 0x64);

	VALIDATE(CConstantLaser, field_3C, 0x3C);
	VALIDATE(CConstantLaser, field_40, 0x40);

	VALIDATE(CConstantLaser, field_44, 0x44);
	VALIDATE(CConstantLaser, field_4C, 0x4C);
	VALIDATE(CConstantLaser, field_58, 0x58);

	VALIDATE(CConstantLaser, field_5C, 0x5C);
	VALIDATE(CConstantLaser, field_60, 0x60);
}

#include "my_patch.h"

// Not hooked, and why:
//
// 1. Scorpion_CreateScorpion (0x4831A0) and Scorpion_RelocatableModuleInit
//    (0x482D00). A scorpion built by our code runs all of our AI and Hit, which
//    are not tested in the hooked dll yet. Init only stores the pointer to
//    CreateScorpion, same effect.
//
// 2. Both CScorpion constructors, for the same reason.
//
// 3. PathLooksGood, PlayXA_NoRepeat, NextRoom, GetCurrentTarget, FindJonah,
//    SetJonahHandle, WhatShouldIDo, TargetPlayer, CConstantLaser::CConstantLaser
//    and CConstantLaser::SetRGB have no standalone address, the original
//    inlines them.
//
// @Bogus
void patch_scorpion(void)
{
	PATCH_PUSH_RET(0x00482D20, Scorpion_RelocatableModuleClear);
	PATCH_PUSH_RET(0x00483260, Scorpion_GetCurrentTarget);
	PATCH_PUSH_RET(0x00483820, CScorpion::ScorpPathCheck);
	PATCH_PUSH_RET(0x004866E0, CScorpion::TakeHit);
	PATCH_PUSH_RET(0x00486DA0, CScorpion::GetTrapped);
	PATCH_PUSH_RET(0x00487740, CScorpion::Gloat);
	PATCH_PUSH_RET(0x00487880, CScorpion::GetEnvironmentalObjectTarget);
	PATCH_PUSH_RET(0x00487FC0, CScorpion::DoIntroSequence);
	PATCH_PUSH_RET(0x00488140, CScorpion::DetermineTarget);
	PATCH_PUSH_RET_POLY(0x00489810, CScorpion::TailRenderer, "?TailRenderer@CScorpion@@UAEXXZ");

	PATCH_PUSH_RET_POLY(0x0048A2D0, CConstantLaser::~CConstantLaser, "??1CConstantLaser@@UAE@XZ");
}
