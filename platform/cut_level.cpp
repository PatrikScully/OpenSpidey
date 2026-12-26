#include "cut_level.h"
#include "game_id.h"
#include "psx_file.h"
#include "../src/pcdcFile.h"

#include <cstdio>
#include <cstring>
#include <strings.h>
#include <vector>

typedef std::vector<u8> Bytes;

// The textures of the corridor. zart_l does not have them, l8a2_l does.
static const u32 gWallTextures[] = { 0x0CA1C35D, 0xDAE31F3C, 0x549DF087 };
#define NUM_WALL_TEXTURES (sizeof(gWallTextures) / sizeof(gWallTextures[0]))

// The ten pictures of zart_o are in no file of the game. The panels have the
// shape of a comic cover, so they show covers of the comic collection. Which
// ones is our choice. The widths come from the texture coordinates.
#define NUM_PICTURES 10
#define PICTURE_HEIGHT 200
#define TEXTURE_SIZE 256   // walls need a power of two, the picture is in its corner
static const u32 gPictureWidth[NUM_PICTURES] = { 167, 100, 144, 186, 155, 162, 132, 179, 167, 100 };
static const u32 gPictureCover[NUM_PICTURES] = { 31, 0, 28, 9, 18, 6, 21, 12, 24, 27 };

// Where the cover is on the 512 x 240 page cbNN.bmp
#define PAGE_WIDTH 512
#define PAGE_HEIGHT 240
#define COVER_X 39
#define COVER_Y 31
#define COVER_WIDTH 198
#define COVER_HEIGHT 178

// @Bogus
static i32 loadFile(const char* name, Bytes* out)
{
	i32 file = reinterpret_cast<i32>(gdFsOpen(name, 0));
	if (!file)
		return 0;
	i32 size = 0;
	gdFsGetFileSize(file, &size);
	out->resize(size > 0 ? size : 0);
	if (size > 0)
	{
		Bytes blocks((size + 2047) / 2048 * 2048);
		gdFsRead(file, (size + 2047) / 2048, &blocks[0]);
		memcpy(&(*out)[0], &blocks[0], size);
	}
	gdFsClose(reinterpret_cast<HANDLE>(file));
	return size > 0;
}

// @Bogus
static void add16(Bytes* out, u32 value)
{
	out->push_back(static_cast<u8>(value));
	out->push_back(static_cast<u8>(value >> 8));
}

// @Bogus
static void add32(Bytes* out, u32 value)
{
	add16(out, value);
	add16(out, value >> 16);
}

// @Bogus
static void set32(Bytes* out, u32 at, u32 value)
{
	for (u32 i = 0; i < 4; i++)
		(*out)[at + i] = static_cast<u8>(value >> (8 * i));
}

struct SNewTexture
{
	u32 flags, colours, width, height;
	Bytes palette, pixels;
};

// @Bogus
static i32 wallTexture(const Bytes& set, u32 checksum, SNewTexture* out)
{
	const u8* data = &set[0];
	u32 size = set.size();
	SPsxTail tail;
	if (!Psx_Tail(data, size, &tail))
		return 0;
	u32 at = Psx_Texture(data, size, &tail, checksum);
	if (!at)
		return 0;
	out->flags = Psx_U32(data, size, at);
	out->colours = Psx_U32(data, size, at + 4);
	out->width = Psx_U32(data, size, at + 16) & 0xFFFF;
	out->height = Psx_U32(data, size, at + 16) >> 16;
	if (out->colours != 16 && out->colours != 256)
		return 0;

	u32 table = out->colours == 16 ? tail.pal16 : tail.pal256;
	u32 count = out->colours == 16 ? tail.num16 : tail.num256;
	u32 step = 4 + 2 * out->colours;
	u32 bytes = (out->colours == 16 ? (out->width + 3) / 4 * 2 : (out->width + 1) / 2 * 2) * out->height;
	if (bytes > size - at - 20)
		return 0;
	for (u32 i = 0; i < count; i++)
	{
		const u8* entry = data + table + step * i;
		if (Psx_U32(data, size, table + step * i) != Psx_U32(data, size, at + 8))
			continue;
		out->palette.assign(entry + 4, entry + step);
		out->pixels.assign(data + at + 20, data + at + 20 + bytes);
		return 1;
	}
	return 0;
}

// @Bogus
static i32 coverTexture(u32 cover, u32 width, SNewTexture* out)
{
	char name[32];
	snprintf(name, sizeof(name), "cb%02u.bmp", cover);
	Bytes page;
	if (!loadFile(name, &page) || page.size() < 54 + 1024 || page[0] != 'B' || page[1] != 'M')
		return 0;
	const u8* data = &page[0];
	u32 size = page.size();
	u32 pixels = Psx_U32(data, size, 10);
	if (Psx_U32(data, size, 18) != PAGE_WIDTH || Psx_U32(data, size, 22) != PAGE_HEIGHT || data[28] != 8 ||
		pixels > size || size - pixels < PAGE_WIDTH * PAGE_HEIGHT)
		return 0;

	out->flags = 0;
	out->colours = 256;
	out->width = TEXTURE_SIZE;
	out->height = TEXTURE_SIZE;
	const u8* colours = data + 14 + Psx_U32(data, size, 14);
	if (colours + 1024 > data + size)
		return 0;
	for (u32 i = 0; i < 256; i++)
	{
		u32 rgb = (colours[4 * i + 2] >> 3) | ((colours[4 * i + 1] >> 3) << 5) | ((colours[4 * i] >> 3) << 10);
		add16(&out->palette, rgb ? rgb : 0x0421);   // plain black is a hole
	}
	for (u32 y = 0; y < TEXTURE_SIZE; y++)
	{
		// the rows of a BMP go from the bottom up. The last row and column go on
		// to the edge of the texture
		u32 line = y < PICTURE_HEIGHT ? y : PICTURE_HEIGHT - 1;
		u32 row = PAGE_HEIGHT - 1 - (COVER_Y + line * COVER_HEIGHT / PICTURE_HEIGHT);
		for (u32 x = 0; x < TEXTURE_SIZE; x++)
		{
			u32 column = (x < width ? x : width - 1) * COVER_WIDTH / width;
			out->pixels.push_back(data[pixels + row * PAGE_WIDTH + COVER_X + column]);
		}
	}
	return 1;
}

// zart_o has the list of its textures, but no textures. Writes the file again
// with the pictures and the textures of the corridor behind the models.
// @Bogus
static i32 addTextures(Bytes* file)
{
	SPsxTail tail;
	if (!Psx_Tail(&(*file)[0], file->size(), &tail) || tail.numNames != NUM_PICTURES || tail.numTextures)
		return 0;

	const u32 total = NUM_PICTURES + NUM_WALL_TEXTURES;
	SNewTexture textures[NUM_PICTURES + NUM_WALL_TEXTURES];
	u32 names[NUM_PICTURES + NUM_WALL_TEXTURES];
	Bytes set;
	if (!loadFile("l8a2_l.psx", &set))
		return 0;
	for (u32 i = 0; i < total; i++)
	{
		i32 ok;
		if (i < NUM_PICTURES)
		{
			names[i] = Psx_U32(&(*file)[0], file->size(), tail.names + 4 * i);
			ok = coverTexture(gPictureCover[i], gPictureWidth[i], &textures[i]);
		}
		else
		{
			names[i] = gWallTextures[i - NUM_PICTURES];
			ok = wallTexture(set, names[i], &textures[i]);
		}
		if (!ok)
		{
			printf("Cut level: texture %08x is missing\n", names[i]);
			return 0;
		}
	}

	file->resize(tail.names - 4);
	add32(file, total);
	for (u32 i = 0; i < total; i++)
		add32(file, names[i]);
	// each texture has its own palette with the name of the texture
	for (u32 colours = 16; colours <= 256; colours *= 16)
	{
		u32 count = file->size();
		add32(file, 0);
		for (u32 i = 0; i < total; i++)
		{
			if (textures[i].colours != colours)
				continue;
			set32(file, count, Psx_U32(&(*file)[0], file->size(), count) + 1);
			add32(file, names[i]);
			file->insert(file->end(), textures[i].palette.begin(), textures[i].palette.end());
		}
	}
	add32(file, total);
	u32 places = file->size();
	file->resize(places + 4 * total);
	for (u32 i = 0; i < total; i++)
	{
		while (file->size() & 3)
			file->push_back(0);
		set32(file, places + 4 * i, file->size());
		add32(file, textures[i].flags);
		add32(file, textures[i].colours);
		add32(file, names[i]);
		add32(file, i);
		add16(file, textures[i].width);
		add16(file, textures[i].height);
		file->insert(file->end(), textures[i].pixels.begin(), textures[i].pixels.end());
	}
	return 1;
}

// The script was made when this level was called dem1.
// @Bogus
static i32 renameFiles(Bytes* file)
{
	i32 found = 0;
	for (u32 i = 0; i + 6 < file->size(); i++)
	{
		if (memcmp(&(*file)[i], "dem1_", 5))
			continue;
		memcpy(&(*file)[i], "zart", 4);
		found++;
	}
	return found;
}

// @Bogus
u8* CutLevel_LoadGameFile(const char* name, u32* size)
{
	static i32 busy = 0;   // the files used here are opened the same way
	if (busy || PLAT_IS_SM2)
		return 0;
	i32 script = !strcasecmp(name, "zart_t.trg");
	if (!script && strcasecmp(name, "zart_o.psx"))
		return 0;

	busy = 1;
	Bytes file;
	i32 ok = loadFile(name, &file) && (script ? renameFiles(&file) : addTextures(&file));
	busy = 0;
	if (!ok)
		return 0;
	u8* data = new u8[file.size()];
	memcpy(data, &file[0], file.size());
	*size = file.size();
	return data;
}
