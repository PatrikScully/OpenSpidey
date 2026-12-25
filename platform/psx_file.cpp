#include "psx_file.h"

#include <cstring>

// @Bogus
u32 Psx_U32(const u8* data, u32 size, u32 p)
{
	if (p > size || size - p < 4)
		return 0;
	return data[p] | (data[p + 1] << 8) | (data[p + 2] << 16) | (static_cast<u32>(data[p + 3]) << 24);
}

// @Bogus
i32 Psx_Tail(const u8* data, u32 size, SPsxTail* tail)
{
	u32 p = Psx_U32(data, size, 4);
	while (p < size && Psx_U32(data, size, p) != 0xFFFFFFFFu)
	{
		u32 length = Psx_U32(data, size, p + 4);
		if (length > size)
			return 0;
		p += 8 + length;
	}
	u32 objects = Psx_U32(data, size, 8);
	if (p >= size || objects > 0x1000)
		return 0;
	u32 models = Psx_U32(data, size, 12 + 36 * objects);
	if (models > (size - p) / 4)
		return 0;
	p += 4 + 4 * models;
	const u32 steps[4] = { 4, 0x24, 0x204, 4 };
	u32* out = &tail->names;
	for (i32 i = 0; i < 4; i++)
	{
		u32 count = Psx_U32(data, size, p);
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
		if (Psx_U32(data, size, table + step * i) == name)
			return table + step * i + 4;
	return 0;
}

// @Bogus
u32 Psx_Texture(const u8* data, u32 size, const SPsxTail* tail, u32 checksum)
{
	for (u32 i = 0; i < tail->numTextures; i++)
	{
		u32 t = Psx_U32(data, size, tail->textures + 4 * i);
		if (t < size && size - t > 20)
		{
			u32 name = Psx_U32(data, size, t + 12);
			if (name < tail->numNames && Psx_U32(data, size, tail->names + 4 * name) == checksum)
				return t;
		}
	}
	return 0;
}

// @Bogus
i32 Psx_CopyTexture(u8* data, u32 size, const SPsxTail* dataTail, u32 to,
		const u8* set, u32 setSize, const SPsxTail* setTail, u32 from)
{
	u32 colours = Psx_U32(data, size, to + 4);
	// same colours, width and height
	if ((colours != 16 && colours != 256) || Psx_U32(set, setSize, from + 4) != colours ||
		Psx_U32(set, setSize, from + 16) != Psx_U32(data, size, to + 16))
		return 0;
	u32 w = data[to + 16] | (data[to + 17] << 8), h = data[to + 18] | (data[to + 19] << 8);
	u32 bytes = (colours == 16 ? (w + 3) / 4 * 2 : (w + 1) / 2 * 2) * h;
	u32 pa = psxPalette(data, size, dataTail, colours, Psx_U32(data, size, to + 8));
	u32 pb = psxPalette(set, setSize, setTail, colours, Psx_U32(set, setSize, from + 8));
	if (!pa || !pb || bytes > size - to - 20 || bytes > setSize - from - 20)
		return 0;
	memcpy(data + to + 20, set + from + 20, bytes);
	memcpy(data + pa, set + pb, colours * 2);
	return 1;
}

// @Bogus
u32 Psx_ModelPoints(const u8* data, u32 size, u32 model, u32* count)
{
	*count = 0;
	u32 table = 12 + 36 * Psx_U32(data, size, 8);
	if (model >= Psx_U32(data, size, table))
		return 0;
	u32 at = Psx_U32(data, size, table + 4 + 4 * model);
	if (at >= size || size - at < 0x1C)
		return 0;
	*count = data[at + 2] | (data[at + 3] << 8);
	if (*count > (size - at - 0x1C) / 8)
		*count = (size - at - 0x1C) / 8;
	return at + 0x1C;
}
