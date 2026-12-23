// Costumes and powers of Enter Electro. The first game has one model file for
// each costume, this game has one model and 19 sets of its 14 textures. The
// set is put into spidey.psx in memory when the file is loaded, so every place
// that shows Spider-Man gets the costume.
#include "sm2_costume.h"
#include "sm2_exe.h"
#include "sm2_save.h"
#include "sm2_wad.h"
#include "game_id.h"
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

// @Bogus
static u32 fileU32(const u8* data, u32 size, u32 p)
{
	if (p > size || size - p < 4)
		return 0;
	return data[p] | (data[p + 1] << 8) | (data[p + 2] << 16) | (static_cast<u32>(data[p + 3]) << 24);
}

struct SPsxTail
{
	u32 names, numNames;
	u32 pal16, num16;
	u32 pal256, num256;
	u32 textures, numTextures;
};

// Finds the tables behind the models of a PSX file.
// @Bogus
static i32 psxTail(const u8* data, u32 size, SPsxTail* tail)
{
	u32 p = fileU32(data, size, 4);
	while (p < size && fileU32(data, size, p) != 0xFFFFFFFFu)
	{
		u32 length = fileU32(data, size, p + 4);
		if (length > size)
			return 0;
		p += 8 + length;
	}
	u32 objects = fileU32(data, size, 8);
	if (p >= size || objects > 0x1000)
		return 0;
	p += 4 + 4 * fileU32(data, size, 12 + 36 * objects);
	const u32 steps[4] = { 4, 0x24, 0x204, 4 };
	u32* out = &tail->names;
	for (i32 i = 0; i < 4; i++)
	{
		u32 count = fileU32(data, size, p);
		if (p >= size || count > (size - p) / steps[i])
			return 0;
		out[2 * i] = p + 4;
		out[2 * i + 1] = count;
		p += 4 + steps[i] * count;
	}
	return 1;
}

// @Bogus
static u32 psxPalette(const u8* data, u32 size, const SPsxTail* tail, u32 colours, u32 name)
{
	u32 table = colours == 16 ? tail->pal16 : tail->pal256;
	u32 step = colours == 16 ? 0x24 : 0x204;
	u32 count = colours == 16 ? tail->num16 : tail->num256;
	for (u32 i = 0; i < count; i++)
		if (fileU32(data, size, table + step * i) == name)
			return table + step * i + 4;
	return 0;
}

// The texture with this name in the file, 0 = none
// @Bogus
static u32 psxTexture(const u8* data, u32 size, const SPsxTail* tail, u32 checksum)
{
	for (u32 i = 0; i < tail->numTextures; i++)
	{
		u32 t = fileU32(data, size, tail->textures + 4 * i);
		if (t < size && size - t > 20)
		{
			u32 name = fileU32(data, size, t + 12);
			if (name < tail->numNames && fileU32(data, size, tail->names + 4 * name) == checksum)
				return t;
		}
	}
	return 0;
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
	if (set && sums && psxTail(data, size, &to) && psxTail(set, setSize, &from))
	{
		for (u32 row = 0; row + 80 <= sumSize && fileU32(sums, sumSize, row) != 0xFFFFFFFFu; row += 80)
		{
			u32 a = psxTexture(data, size, &to, fileU32(sums, sumSize, row));
			u32 b = psxTexture(set, setSize, &from, fileU32(sums, sumSize, row + 4 + 4 * gCostume));
			u32 colours = a ? fileU32(data, size, a + 4) : 0;
			// same colours, width and height
			if (!a || !b || fileU32(set, setSize, b + 4) != colours ||
				fileU32(set, setSize, b + 16) != fileU32(data, size, a + 16))
				continue;
			u32 w = data[a + 16] | (data[a + 17] << 8), h = data[a + 18] | (data[a + 19] << 8);
			u32 bytes = (colours == 16 ? (w + 3) / 4 * 2 : (w + 1) / 2 * 2) * h;
			u32 pa = psxPalette(data, size, &to, colours, fileU32(data, size, a + 8));
			u32 pb = psxPalette(set, setSize, &from, colours, fileU32(set, setSize, b + 8));
			if (!pa || !pb || bytes > size - a - 20 || bytes > setSize - b - 20)
				continue;
			memcpy(data + a + 20, set + b + 20, bytes);
			memcpy(data + pa, set + pb, colours * 2);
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
	u32 table = 12 + 36 * fileU32(data, size, 8);
	u32 at = fileU32(data, size, table + 4 + 4 * model);
	if (static_cast<u32>(model) >= fileU32(data, size, table) || at >= size || size - at < 0x1C)
		return;
	u32 count = data[at + 2] | (data[at + 3] << 8);
	if (points && count > static_cast<u32>(HEAD_POINTS))
		count = HEAD_POINTS;
	for (u32 i = 0; i < count && at + 0x1C + 8 * i + 8 <= size; i++)
	{
		u8* v = data + at + 0x1C + 8 * i;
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
