// Costumes and powers of Enter Electro. The first game has one model file for
// each costume, this game has one model and 19 sets of its 14 textures. The
// set is put into spidey.psx in memory when the file is loaded, so every place
// that shows Spider-Man gets the costume.
#include "sm2_costume.h"
#include "sm2_exe.h"
#include "sm2_save.h"
#include "sm2_wad.h"
#include "game_id.h"
#include "psx_file.h"
#include "../src/spool.h"
#include "../src/spidey.h"
#include "../src/utils.h"
#include <cstdio>
#include <cstring>

i32 gSm2Power[SM2_NUM_POWERS];
i32 gSm2BigHead;
i32 gSm2BigFeet;

static i32 gCostume;
static i32 gLoadedCostume = -1, gLoadedHead, gLoadedFeet;

const u32 EXE_COSTUME_FILES = 0x800B32E4;   // names of the texture sets
const u32 EXE_ICON_FILES = 0x800A61A8;      // names of the health bar pictures
const u32 EXE_BAG_HEAD = 0x800A61F8;        // head points of costume 13
const u32 EXE_PARKER_HEAD = 0x800A6328;     // head points of costume 17
const i32 HEAD_POINTS = 19;

// @Ok
// 0x805EC118
void Sm2_ApplyPowers(void)
{
	Sm2_ClearPowers();
	for (i32 i = 0; i < 3; i++)
	{
		i32 power = SM2_PROGRESS->mPowers[i];
		if (power > SM2_POWER_NONE && power < SM2_NUM_POWERS)
			gSm2Power[power] = 1;
	}
}

// @Ok
void Sm2_ClearPowers(void)
{
	memset(gSm2Power, 0, sizeof(gSm2Power));
}

// costxsum.dat has 20 names for each texture: the one in spidey.psx and the
// ones in the 19 costume files. The sizes are the same everywhere.
// @Bogus
static void costumeTextures(u8* data, u32 size)
{
	char name[32];
	strncpy(name, Sm2_ExeTextAt(EXE_COSTUME_FILES + 4 * gCostume), sizeof(name) - 1);
	name[sizeof(name) - 1] = 0;
	u32 setSize = 0, sumSize = 0;
	u8* set = Sm2_WadLoad(name, &setSize);
	u8* sums = Sm2_WadLoad("costxsum.dat", &sumSize);
	SPsxTail to, from;
	if (set && sums && Psx_Tail(data, size, &to) && Psx_Tail(set, setSize, &from))
	{
		for (u32 row = 0; row + 80 <= sumSize && Psx_U32(sums, sumSize, row) != 0xFFFFFFFFu; row += 80)
		{
			u32 a = Psx_Texture(data, size, &to, Psx_U32(sums, sumSize, row));
			u32 b = Psx_Texture(set, setSize, &from, Psx_U32(sums, sumSize, row + 4 + 4 * gCostume));
			if (a && b)
				Psx_CopyTexture(data, size, &to, a, set, setSize, &from, b);
		}
	}
	else
		printf("SM2: costume %s not loaded\n", name);
	delete[] set;
	delete[] sums;
}

// Spidey_BagHead (0x8004EC18): new points for one model, scaled. Points with
// a flag of 0x12 hang on the next model and stay.
// @Bogus
static void costumeModel(u8* data, u32 size, i32 model, i32 scale, u32 points)
{
	u32 count;
	u32 first = Psx_ModelPoints(data, size, model, &count);
	if (points && count > static_cast<u32>(HEAD_POINTS))
		count = HEAD_POINTS;
	for (u32 i = 0; i < count; i++)
	{
		u8* v = data + first + 8 * i;
		if (v[6] & 0x12)
			continue;
		for (i32 k = 0; k < 3; k++)
		{
			i32 value = points ? Sm2_ExeHalf(points + 8 * i + 2 * k)
				: static_cast<i16>(v[2 * k] | (v[2 * k + 1] << 8));
			value = value * scale >> 12;
			v[2 * k] = static_cast<u8>(value);
			v[2 * k + 1] = static_cast<u8>(value >> 8);
		}
	}
}

// @Ok
void Sm2_CostumeAdapt(u8* data, u32 size)
{
	if (!Sm2_ExeReady())
		return;
	costumeTextures(data, size);
	i32 head = gSm2BigHead ? 0x2000 : 0x1000, feet = gSm2BigFeet ? 0x2000 : 0x1000;
	costumeModel(data, size, 7, head, gCostume == 13 ? EXE_BAG_HEAD : gCostume == 17 ? EXE_PARKER_HEAD : 0);
	costumeModel(data, size, 0x11, feet, 0);
	costumeModel(data, size, 0xE, feet, 0);
	gLoadedCostume = gCostume;
	gLoadedHead = gSm2BigHead;
	gLoadedFeet = gSm2BigFeet;
}

// @Ok
// 0x8004E4A0
void Sm2_SetCostume(i32 costume)
{
	gCostume = costume >= 0 && costume < SM2_NUM_COSTUMES ? costume : 0;
	if (gLoadedCostume == gCostume && gLoadedHead == gSm2BigHead && gLoadedFeet == gSm2BigFeet)
		return;
	for (i32 i = 0; i < MAXPSX; i++)
	{
		if (PSXRegion[i].Filename[0] && Utils_CompareStrings(PSXRegion[i].Filename, "spidey"))
		{
			u8 kept = PSXRegion[i].Protected;
			ClearRegion(i, 1);
			i32 region = Spool_PSX("spidey", 0);
			PSXRegion[region].Protected = kept;
			// gCurrentCostumeRegionIndex in spidey.cpp
			*reinterpret_cast<u8*>(0x006B4679) = static_cast<u8>(region);
			break;
		}
	}
}

// @Ok
// From Front_LoadGame (0x8001A824): the last level is played in the torn
// costume when the player has nothing special on.
void Sm2_LevelCostume(const char* level)
{
	const u8* powers = SM2_PROGRESS->mPowers;
	if (!Utils_CompareStrings(level, "e6m4_t") || SM2_COSTUME || powers[0] || powers[1] || powers[2])
		return;
	SM2_COSTUME = 18;
	Sm2_SetCostume(18);
}

// @Ok
// 0x8004E7D0
void Sm2_LoadHealthIcon(i32 costume)
{
	char name[16];
	if (costume < 0 || costume >= SM2_NUM_COSTUMES)
		costume = 0;
	strncpy(name, Sm2_ExeTextAt(EXE_ICON_FILES + 4 * (costume + 1)), sizeof(name) - 1);
	name[sizeof(name) - 1] = 0;
	G_SPIDEY_ANIM_TWO = 0;
	G_SPIDEY_ANIM = 0;
	if (!name[0])
		return;
	Spool_PSX(name, 0);
	G_SPIDEY_ANIM = Spool_FindAnim(name, 1);
}
