#include "sm2_wad.h"
#include "sm2_costume.h"
#include "game_id.h"

#include <cstdio>
#include <cstring>

struct SSm2WadEntry
{
	char name[32];
	u32 offset;
	u32 size;
};

static const i32 kMaxEntries = 4096;
static const u32 kMaxHedSize = 0x40000;

static SSm2WadEntry gWadEntries[kMaxEntries];
static i32 gWadCount;
static i32 gWadReady;
static i32 gWadWhole;
static FILE* gWadFile;

// @Bogus
static u32 wadU32(const u8* p)
{
	return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<u32>(p[3]) << 24);
}

// @Bogus
static char wadLower(char c)
{
	return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

// @Bogus
static i32 wadSameName(const char* a, const char* b)
{
	while (*a && wadLower(*a) == wadLower(*b))
	{
		a++;
		b++;
	}
	return wadLower(*a) == wadLower(*b);
}

// Reads the whole index once. A broken entry ends the list, so nothing can
// point outside CD.WAD.
// @Bogus
static void wadOpen(void)
{
	if (gWadReady)
		return;
	gWadReady = 1;

	// "" for Enter Electro, whose files are in the game folder
	char path[1100];
	snprintf(path, sizeof(path), "%sCD.HED", Plat_Ps1Dir());
	FILE* hed = fopen(path, "rb");
	if (!hed)
	{
		puts("WAD: CD.HED not found");
		return;
	}
	static u8 data[kMaxHedSize];
	u32 length = static_cast<u32>(fread(data, 1, sizeof(data), hed));
	fclose(hed);

	snprintf(path, sizeof(path), "%sCD.WAD", Plat_Ps1Dir());
	gWadFile = fopen(path, "rb");
	if (!gWadFile)
	{
		puts("WAD: CD.WAD not found");
		return;
	}
	fseek(gWadFile, 0, SEEK_END);
	u32 wadSize = static_cast<u32>(ftell(gWadFile));

	u32 p = 0;
	i32 broken = 0;
	while (p < length && data[p] != 0xFF && gWadCount < kMaxEntries)
	{
		u32 end = p;
		while (end < length && data[end])
			end++;
		u32 next = (end + 4) & ~3u;
		if (end - p >= sizeof(gWadEntries[0].name) || next + 8 > length)
		{
			printf("WAD: CD.HED is damaged at %u\n", p);
			broken = 1;
			break;
		}
		SSm2WadEntry* entry = &gWadEntries[gWadCount];
		memcpy(entry->name, data + p, end - p + 1);
		entry->offset = wadU32(data + next);
		entry->size = wadU32(data + next + 4);
		if (entry->offset > wadSize || entry->size > wadSize - entry->offset)
		{
			printf("WAD: %s lies outside CD.WAD, ignored\n", entry->name);
			broken = 1;
		}
		else
			gWadCount++;
		p = next + 8;
	}
	printf("WAD: CD.WAD has %d files\n", gWadCount);
	gWadWhole = !broken && gWadCount && p < length && data[p] == 0xFF;
}

// @Bogus
i32 Sm2_WadIsWhole(void)
{
	wadOpen();
	return gWadWhole;
}

// @Bogus
i32 Sm2_WadFind(const char* name, u32* offset, u32* size)
{
	wadOpen();
	for (i32 i = 0; i < gWadCount; i++)
	{
		if (wadSameName(gWadEntries[i].name, name))
		{
			if (offset)
				*offset = gWadEntries[i].offset;
			if (size)
				*size = gWadEntries[i].size;
			return 1;
		}
	}
	return 0;
}

// @Bogus
u32 Sm2_WadRead(const char* name, u32 start, void* buffer, u32 size)
{
	u32 offset, total;
	if (!Sm2_WadFind(name, &offset, &total) || start >= total)
		return 0;
	if (size > total - start)
		size = total - start;
	if (fseek(gWadFile, offset + start, SEEK_SET) != 0)
		return 0;
	return static_cast<u32>(fread(buffer, 1, size, gWadFile));
}

// @Bogus
u8* Sm2_WadLoad(const char* name, u32* size)
{
	u32 total;
	if (!Sm2_WadFind(name, 0, &total) || !total)
		return 0;
	u8* data = new u8[total];
	if (Sm2_WadRead(name, 0, data, total) != total)
	{
		delete[] data;
		return 0;
	}
	*size = total;
	return data;
}

// Files of the first game that win over a file with the same name on the
// disc. The reason was measured by comparing both files:
// - fonts: the glyph sizes are half of the PC ones, PC text layout needs the
//   PC sizes.
// - bits: same animation names, but Misc has 4 frames instead of 20 and
//   webcart 1 instead of 2. PC code uses the missing frame numbers.
// - shell, icons, control, menu: PC menu code draws these by frame and model
//   number, and the disc files are for the PlayStation menu.
// - fire: 1 animation instead of 41.
// @Bogus
static i32 wadUseFirstGame(const char* name)
{
	static const char* const names[] =
	{
		"sp_fnt00.fnt", "sp_fnt01.fnt", "sp_fnt02.fnt", "sp_fnt03.fnt",
		"font_big.fnt", "bits.psx", "shell.psx", "icons.psx", "control.psx",
		"fire.psx", "charbio.dat", 0
	};
	for (i32 i = 0; names[i]; i++)
	{
		if (wadSameName(names[i], name))
			return 1;
	}
	return 0;
}

// The PC thug and henchman models have some animations that are not in the
// disc files, in the middle of the list. The other animations have the same
// order and the same frame counts. PC code uses the PC numbers, so the
// missing ones are put back as copies of a similar animation (the choice of
// the copy is a guess).
struct SSm2AnimInsert
{
	const char* file;
	u32 discCount;   // animations in the disc file, anything else is left alone
	i32 count;
	struct
	{
		u32 at;       // PC animation number that is missing on the disc
		u32 copyOf;   // PC animation number shown instead, always lower
	} add[4];
};

static const SSm2AnimInsert gAnimInserts[] =
{
	{ "thug.psx", 42, 2, { { 2, 1 }, { 29, 28 } } },
	{ "hamthug.psx", 42, 2, { { 2, 1 }, { 29, 28 } } },
	{ "yrdguard.psx", 42, 2, { { 2, 1 }, { 29, 28 } } },
	// these two have a few new animations behind the known ones
	{ "mercthug.psx", 46, 2, { { 2, 1 }, { 29, 28 } } },
	{ "henchman.psx", 37, 4, { { 3, 2 }, { 12, 11 }, { 25, 24 }, { 33, 32 } } },
	{ "hgoon.psx", 40, 4, { { 3, 2 }, { 12, 11 }, { 25, 24 }, { 33, 32 } } }
};

// @Bogus
static void wadPutU32(u8* p, u32 value)
{
	p[0] = static_cast<u8>(value);
	p[1] = static_cast<u8>(value >> 8);
	p[2] = static_cast<u8>(value >> 16);
	p[3] = static_cast<u8>(value >> 24);
}

// Moves the file offsets of a table that point behind the inserted bytes.
// @Bogus
static i32 wadMoveOffsets(u8* data, u32 size, u32 table, u32 behind, u32 grow)
{
	if (table + 4 > size)
		return 0;
	u32 count = wadU32(data + table);
	if (count > (size - table - 4) / 4)
		return 0;
	for (u32 i = 0; i < count; i++)
	{
		u8* slot = data + table + 4 + 4 * i;
		if (wadU32(slot) >= behind)
			wadPutU32(slot, wadU32(slot) + grow);
	}
	return 1;
}

// The animation chunk (0x2A or 0x2C) starts with a count and one 8 byte entry
// per animation: {u32 offset from the chunk start, u16 frames, u16 step}.
// New entries make the directory longer, so all data behind it moves.
// @Bogus
static u8* wadInsertAnims(u8* data, u32* size, const SSm2AnimInsert* insert)
{
	u32 oldSize = *size;
	u32 grow = 8 * insert->count;
	u32 objects = oldSize >= 12 ? wadU32(data + 8) : 0;
	u32 meta = oldSize >= 12 ? wadU32(data + 4) : 0;
	if (objects > 1000 || meta >= oldSize)
		return data;

	u32 chunk = meta, type;
	for (;;)
	{
		if (chunk + 12 > oldSize)
			return data;
		type = wadU32(data + chunk);
		if (type == 42 || type == 44)
			break;
		if (type == 0xFFFFFFFF)
			return data;
		u32 length = wadU32(data + chunk + 4);
		if (length > oldSize - chunk - 8)
			return data;
		chunk += 8 + length;
	}
	u32 base = chunk + 8;
	u32 oldCount = wadU32(data + base);
	u32 split = base + 4 + 8 * oldCount;
	if (oldCount != insert->discCount || split > oldSize)
		return data;

	u8* out = new u8[oldSize + grow];
	memcpy(out, data, base);
	memcpy(out + split + grow, data + split, oldSize - split);
	wadPutU32(out + chunk + 4, wadU32(data + chunk + 4) + grow);
	wadPutU32(out + base, oldCount + insert->count);

	u32 from = 0;
	i32 added = 0;
	for (u32 to = 0; to < oldCount + insert->count; to++)
	{
		u8* entry = out + base + 4 + 8 * to;
		if (added < insert->count && insert->add[added].at == to)
		{
			memcpy(entry, out + base + 4 + 8 * insert->add[added].copyOf, 8);
			added++;
			continue;
		}
		memcpy(entry, data + base + 4 + 8 * from, 8);
		wadPutU32(entry, wadU32(entry) + grow);
		from++;
	}

	// model offsets, then the tail behind the chunks: model names, texture
	// names, 16 and 256 colour palettes, texture offsets
	u32 total = oldSize + grow;
	i32 ok = wadMoveOffsets(out, total, 12 + 36 * objects, split, grow);
	u32 models = wadU32(out + 12 + 36 * objects);
	u32 p = meta;
	while (ok && p + 8 <= total && wadU32(out + p) != 0xFFFFFFFF)
		p += 8 + wadU32(out + p + 4);
	p += 4 + 4 * models;
	if (ok && p + 4 <= total)
		p += 4 + 4 * wadU32(out + p);
	if (ok && p + 4 <= total)
		p += 4 + 0x24 * wadU32(out + p);
	if (ok && p + 4 <= total)
		p += 4 + 0x204 * wadU32(out + p);
	if (!ok || !wadMoveOffsets(out, total, p, split, grow))
	{
		puts("SM2: animation list not adapted, unexpected file layout");
		delete[] out;
		return data;
	}
	delete[] data;
	*size = total;
	return out;
}

// @Ok
u16 Sm2_PcAnimNumber(const char* model, u16 anim)
{
	for (u32 i = 0; i < sizeof(gAnimInserts) / sizeof(gAnimInserts[0]); i++)
	{
		const SSm2AnimInsert* insert = &gAnimInserts[i];
		char name[16];
		size_t length = strlen(insert->file) - 4;
		memcpy(name, insert->file, length);
		name[length] = 0;
		if (!wadSameName(name, model))
			continue;
		for (i32 k = 0; k < insert->count; k++)
			if (anim >= insert->add[k].at)
				anim++;
		break;
	}
	return anim;
}

// The disc's own menu files under a second name, next to the ones of the
// first game. An animation that both games have gets a "2" at the end, so
// PC code still finds its own one.
// @Bogus
static u8* wadMenuFile(const char* name, u32* size)
{
	static const char* const files[][2] =
	{
		{ "sm2shell.psx", "shell.psx" },
		{ "sm2icons.psx", "icons.psx" },
		{ "sm2ctrl.psx", "control.psx" }
	};
	static const char* const shared[] = { "back", "kiddy", "buttons", "slider", "lockout", "comics", "Cweb", 0 };
	for (i32 i = 0; i < 3; i++)
	{
		if (!wadSameName(files[i][0], name))
			continue;
		u8* data = Sm2_WadLoad(files[i][1], size);
		if (!data)
			return 0;
		u32 total = *size, p = wadU32(data + 4);
		while (p + 12 <= total && wadU32(data + p) != 0xFFFFFFFF)
		{
			u32 length = wadU32(data + p + 4);
			if (length > total - p - 8)
				break;
			if (wadU32(data + p) == 69)
			{
				// count, then {char name[8], u32 frames, 8 bytes per frame}
				u32 end = p + 8 + length, q = p + 12;
				for (u32 n = wadU32(data + p + 8); n && q + 12 <= end; n--)
				{
					for (i32 k = 0; shared[k]; k++)
					{
						size_t chars = strlen(shared[k]);
						if (!memcmp(data + q, shared[k], chars) && (chars == 8 || !data[q + chars]))
							data[q + chars] = '2';
					}
					q += 12 + 8 * wadU32(data + q + 8);
				}
			}
			p += 8 + length;
		}
		return data;
	}
	return 0;
}

// On the PS1 only the key colour (magenta) of a palette is a hole. The colour 0
// is solid black there (Pal_ProcessPalette, 0x8006D8D0). The PC code makes a
// hole of the colour 0 too. That cut a line over the windows, and it made whole
// walls, roofs and lawns see-through polys. Those have no depth, so others were
// painted over them. Files of the first game keep the PC rule.
// @Bogus
void Sm2_WadSolidBlack(u8* data, u32 size)
{
	if (size < 16)
		return;
	u32 table = 12 + 36 * wadU32(data + 8);
	u32 p = wadU32(data + 4);
	if (table > size - 4 || p > size)
		return;
	u32 models = wadU32(data + table);
	while (size - p >= 8 && wadU32(data + p) != 0xFFFFFFFF)
	{
		u32 length = wadU32(data + p + 4);
		if (length > size - p - 8)
			return;
		p += 8 + length;
	}
	// the end mark, a name for each model, then the names of the textures
	if (size - p < 8 || models > (size - p - 8) / 4)
		return;
	p += 4 + 4 * models;
	u32 textures = wadU32(data + p);
	if (textures > (size - p - 4) / 4)
		return;
	p += 4 + 4 * textures;
	for (u32 colours = 16; colours <= 256; colours += 240)
	{
		if (size - p < 4)
			return;
		u32 count = wadU32(data + p), step = 4 + 2 * colours;
		p += 4;
		if (count > (size - p) / step)
			return;
		for (u32 i = 0; i < count; i++, p += step)
		{
			for (u32 c = 0; c < colours; c++)
			{
				u8* colour = data + p + 4 + 2 * c;
				u32 value = colour[0] | (colour[1] << 8);
				if ((value & 0x7FFF) == 0x7C1F)
					value = 0;
				else
					value |= 0x8000;
				colour[0] = static_cast<u8>(value);
				colour[1] = static_cast<u8>(value >> 8);
			}
		}
	}
}

// @Bogus
u8* Sm2_LoadGameFile(const char* name, u32* size)
{
	if (!PLAT_IS_SM2)
		return 0;
	u8* menu = wadMenuFile(name, size);
	if (menu)
	{
		Sm2_WadSolidBlack(menu, *size);
		return menu;
	}
	if (wadUseFirstGame(name))
		return 0;
	u8* data = Sm2_WadLoad(name, size);
	if (!data)
		return 0;
	for (u32 i = 0; i < sizeof(gAnimInserts) / sizeof(gAnimInserts[0]); i++)
	{
		if (wadSameName(gAnimInserts[i].file, name))
			data = wadInsertAnims(data, size, &gAnimInserts[i]);
	}
	if (wadSameName(name, "spidey.psx"))
		Sm2_CostumeAdapt(data, *size);
	size_t length = strlen(name);
	if (length > 4 && wadSameName(name + length - 4, ".psx"))
		Sm2_WadSolidBlack(data, *size);
	return data;
}
