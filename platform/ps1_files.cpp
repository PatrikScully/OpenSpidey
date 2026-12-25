#include "ps1_files.h"
#include "game_id.h"
#include "psx_file.h"
#include "sm2_wad.h"

#include <cctype>
#include <cstdio>
#include <cstring>

// Characters with the same animations on the disc and in the PC version.
// Checked by comparing the number of animations and frames of both. Not here:
// - symbiote: other animations, nothing in the PC code uses it.
// - fire, bits, icons, shell, control: the PC code needs the PC frames.
// - chopper, claw, turret and more: the same model in both versions.
struct SPs1Character
{
	const char* name;   // file the PC code asks for
	const char* disc;   // file on the disc, null = the same name
};

static const SPs1Character gCharacters[] =
{
	{ "blackcat", 0 }, { "bc2", 0 }, { "brock", 0 }, { "captain", 0 },
	{ "carnage", 0 }, { "daredevl", 0 }, { "docock", 0 }, { "henchman", 0 },
	{ "henchngt", 0 }, { "hostage", 0 }, { "hostagef", 0 }, { "jameson", 0 },
	{ "jjviewer", 0 }, { "lizard", 0 }, { "lizman", 0 }, { "mariner", 0 },
	{ "mj", 0 }, { "mjviewer", 0 }, { "mysterio", 0 }, { "mystview", 0 },
	{ "ock_suit", 0 }, { "parker", 0 }, { "police", 0 }, { "punisher", 0 },
	{ "rhino", 0 }, { "scorpion", 0 }, { "spidey", 0 }, { "superock", 0 },
	{ "swat", 0 }, { "sym_base", 0 }, { "sym_dark", 0 }, { "sym_gen", 0 },
	{ "symbi_02", 0 }, { "symblob", 0 }, { "thug", 0 }, { "torch", 0 },
	{ "venom", 0 },
	// These two miss the last animations on the disc, the PC ones have them.
	{ "lizman2", "lizman" }, { "venom2", "venom" }
};

// The PC version has a whole model for each costume. The disc has one model
// and a set of textures for each costume.
struct SPs1Suit
{
	const char* name;
	const char* textures;
	i32 row;          // in the table of texture names
	u32 head;         // points of another head in the PC program, 0 = none
};

// gBagHeadOffsetTable1 and 2 of spidey.cpp, 3 numbers for each point
const u32 BAG_HEAD = 0x00556284;
const u32 PARKER_HEAD = 0x00556368;
const u32 HEAD_MODEL = 7;
const u32 HEAD_POINTS = 38;

static const SPs1Suit gSuits[] =
{
	{ "sparmour", "sparmour.psx", 0, 0 },
	{ "sp2099", "sp_tex01.psx", 2, 0 },
	{ "spsymbi", "sp_tex02.psx", 3, 0 },
	{ "spuniv", "sp_tex03.psx", 4, 0 },
	{ "spunlim", "sp_tex04.psx", 5, 0 },
	{ "spbagman", "sp_tex05.psx", 6, BAG_HEAD },
	{ "spscar", "sp_tex06.psx", 7, 0 },
	{ "spreilly", "sp_tex07.psx", 8, 0 },
	{ "spquick", "sp_tex08.psx", 9, 0 },
	{ "sppark", "sp_tex09.psx", 10, PARKER_HEAD }
};

static i32 gDiscTextures;

// gSuitChecksumTable of spidey.cpp: 16 texture names for each costume, 13 used.
// Row 1 has the names of the textures in spidey.psx.
// @Bogus
static u32 suitTexture(i32 row, i32 slot)
{
	return reinterpret_cast<const u32*>(0x0053C1A4)[16 * row + slot];
}

// @Bogus
static void putU32(u8* p, u32 value)
{
	for (i32 i = 0; i < 4; i++)
		p[i] = static_cast<u8>(value >> (8 * i));
}

// Puts a costume into the model of Spider-Man. The textures also get the names
// of the costume, because the game keeps textures with the same name.
// @Bogus
static i32 dressSpidey(u8* data, u32 size, const SPs1Suit* suit)
{
	u32 setSize = 0;
	u8* set = Sm2_WadLoad(suit->textures, &setSize);
	SPsxTail to, from;
	i32 done = 0;
	if (set && Psx_Tail(data, size, &to) && Psx_Tail(set, setSize, &from))
	{
		u32 at[16];
		for (i32 slot = 0; slot < 16; slot++)
			at[slot] = suitTexture(1, slot) ? Psx_Texture(data, size, &to, suitTexture(1, slot)) : 0;
		for (i32 slot = 0; slot < 16; slot++)
		{
			u32 b = at[slot] ? Psx_Texture(set, setSize, &from, suitTexture(suit->row, slot)) : 0;
			if (!b || !Psx_CopyTexture(data, size, &to, at[slot], set, setSize, &from, b))
				continue;
			putU32(data + to.names + 4 * Psx_U32(data, size, at[slot] + 12), suitTexture(suit->row, slot));
			done++;
		}
	}
	delete[] set;

	u32 count;
	u32 first = Psx_ModelPoints(data, size, HEAD_MODEL, &count);
	if (suit->head && count == HEAD_POINTS)
	{
		for (u32 i = 0; i < count; i++)
		{
			u8* point = data + first + 8 * i;
			// these hang on another model
			if (!(point[6] & 0x12))
				memcpy(point, reinterpret_cast<const u8*>(suit->head) + 6 * i, 6);
		}
	}
	return done;
}

// The PC code finds the texture of the tail by the name in scorpion.tex. The
// PlayStation program (scorpion.bin) uses this number.
const u32 PC_TAIL_TEXTURE = 0x0164485E;
const u32 DISC_TAIL_TEXTURE = 0x35A7A03D;

// @Bogus
static void renameTexture(u8* data, u32 size, u32 from, u32 to)
{
	SPsxTail tail;
	if (!Psx_Tail(data, size, &tail))
		return;
	for (u32 i = 0; i < tail.numNames; i++)
		if (Psx_U32(data, size, tail.names + 4 * i) == from)
			putU32(data + tail.names + 4 * i, to);
}

// @Bogus
static i32 baseName(const char* file, char* name, u32 room)
{
	u32 length = 0;
	while (file[length] && file[length] != '.')
	{
		if (length + 1 >= room)
			return 0;
		name[length] = static_cast<char>(tolower(static_cast<u8>(file[length])));
		length++;
	}
	name[length] = 0;
	return length && strlen(file + length) == 4 && tolower(static_cast<u8>(file[length + 1])) == 'p' &&
		tolower(static_cast<u8>(file[length + 2])) == 's' && tolower(static_cast<u8>(file[length + 3])) == 'x';
}

// @Bogus
static u8* loadCharacter(const char* name, u32* size)
{
	for (u32 i = 0; i < sizeof(gCharacters) / sizeof(gCharacters[0]); i++)
	{
		if (strcmp(gCharacters[i].name, name))
			continue;
		char file[32];
		snprintf(file, sizeof(file), "%s.psx", gCharacters[i].disc ? gCharacters[i].disc : name);
		return Sm2_WadLoad(file, size);
	}
	for (u32 i = 0; i < sizeof(gSuits) / sizeof(gSuits[0]); i++)
	{
		// the code asks for spArmor, the name on the disc is sparmour
		if (strcmp(gSuits[i].name, name) && (i != 0 || strcmp(name, "sparmor")))
			continue;
		u8* data = Sm2_WadLoad("spidey.psx", size);
		if (data && dressSpidey(data, *size, &gSuits[i]) != 13)
			printf("PS1: some textures of %s are missing\n", gSuits[i].textures);
		return data;
	}
	return 0;
}

// @Bogus
u8* Ps1_LoadGameFile(const char* file, u32* size)
{
	if (!PLAT_IS_PS1)
		return 0;
	char name[32];
	if (!baseName(file, name, sizeof(name)))
		return 0;
	u8* data = loadCharacter(name, size);
	gDiscTextures = data != 0;
	if (!data)
		return 0;
	if (!strcmp(name, "scorpion"))
		renameTexture(data, *size, DISC_TAIL_TEXTURE, PC_TAIL_TEXTURE);
	Sm2_WadSolidBlack(data, *size);
	return data;
}

// @Bogus
i32 Ps1_DiscTextures(void)
{
	return gDiscTextures;
}

// @Bogus
void Ps1_EndFile(void)
{
	gDiscTextures = 0;
}

static u8 gFromDisc[1024];   // GLOBAL_TEXTURE_COUNT of PCTex.cpp

// @Bogus
void Ps1_MarkTexture(i32 slot)
{
	if (slot >= 0 && slot < static_cast<i32>(sizeof(gFromDisc)))
		gFromDisc[slot] = static_cast<u8>(gDiscTextures);
}

// @Bogus
i32 Ps1_IsDiscTexture(i32 slot)
{
	return slot >= 0 && slot < static_cast<i32>(sizeof(gFromDisc)) && gFromDisc[slot];
}

// @Bogus
const char* Ps1_MoviePath(const char* pcName, i32* skip)
{
	static char path[1100];
	*skip = 0;
	if (!PLAT_IS_PS1)
		return 0;
	char name[32];
	u32 length = 0;
	while (pcName[length] && pcName[length] != '.' && length + 1 < sizeof(name))
	{
		name[length] = static_cast<char>(toupper(static_cast<u8>(pcName[length])));
		length++;
	}
	name[length] = 0;
	if (!strcmp(name, "TREYARCH") || !strcmp(name, "GRAYMATT"))
	{
		*skip = 1;
		return 0;
	}
	snprintf(path, sizeof(path), "%sCINEMAS/%s.STR", Plat_Ps1Dir(), strcmp(name, "NEVERSOFT") ? name : "LOGO");
#ifndef __EMSCRIPTEN__
	FILE* movie = fopen(path, "rb");
	if (!movie)
		return 0;
	fclose(movie);
#endif
	return path;
}

// @Bogus
u16 Ps1_PartNumber(const char* file, u16 part)
{
	if (!PLAT_IS_PS1 || part > 16)
		return part;
	char name[16];
	u32 i = 0;
	while (file[i] && i + 1 < sizeof(name))
	{
		name[i] = static_cast<char>(tolower(static_cast<u8>(file[i])));
		i++;
	}
	name[i] = 0;
	if (strcmp(name, "scorpion"))
		return part;
	// the PC file starts with the hips, on the disc they come after the legs
	return part ? part - 1 : 16;
}
