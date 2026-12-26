// Pictures of the Enter Electro menus: 512 x 256 pixels of 15 bit colour, of
// which 240 lines are shown. The PS1 code draws them straight into the video
// memory, see Shell_TitleScreen (0x805F1DBC) and the boot (0x800776D4).
#include "sm2_picture.h"
#include "language.h"
#include "sm2_wad.h"
#include "plat.h"
#include "../src/PCGfx.h"
#include "../src/PCTex.h"
#include "../src/SpideyDX.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

static const i32 PICTURE_W = 512;
static const i32 PICTURE_H = 256;
static const i32 PICTURE_SHOWN = 240;

// Reading a pixel outside of the picture gives the nearest one inside.
// @Bogus
static u32 picturePixel(const u16* pixels, i32 w, i32 h, i32 x, i32 y)
{
	if (x < 0) x = 0;
	if (y < 0) y = 0;
	if (x >= w) x = w - 1;
	if (y >= h) y = h - 1;
	return pixels[y * w + x];
}

// Twice the size with a Catmull-Rom filter, so the pictures stay sharp on
// large screens. The pixels come as PSX colours (5 bits each, red lowest).
// @Bogus
static u32* pictureDouble(const u16* pixels, i32 w, i32 h)
{
	// weights for a point a quarter pixel left and right of a pixel centre
	static const f32 weight[2][4] =
	{
		{ -0.0703125f, 0.8671875f, 0.2265625f, -0.0234375f },
		{ -0.0234375f, 0.2265625f, 0.8671875f, -0.0703125f }
	};
	f32* wide = new f32[w * 2 * h * 3];
	for (i32 y = 0; y < h; y++)
	{
		for (i32 x = 0; x < w * 2; x++)
		{
			// output pixel centre in input pixels: x / 2 -+ 1/4
			i32 first = (x & 1) ? x / 2 - 1 : x / 2 - 2;
			const f32* f = (x & 1) ? weight[0] : weight[1];
			f32 sum[3] = { 0, 0, 0 };
			for (i32 k = 0; k < 4; k++)
			{
				u32 c = picturePixel(pixels, w, h, first + k, y);
				sum[0] += f[k] * (c & 31);
				sum[1] += f[k] * ((c >> 5) & 31);
				sum[2] += f[k] * ((c >> 10) & 31);
			}
			memcpy(&wide[(y * w * 2 + x) * 3], sum, sizeof(sum));
		}
	}
	u32* out = new u32[w * 2 * h * 2];
	for (i32 y = 0; y < h * 2; y++)
	{
		i32 first = (y & 1) ? y / 2 - 1 : y / 2 - 2;
		const f32* f = (y & 1) ? weight[0] : weight[1];
		for (i32 x = 0; x < w * 2; x++)
		{
			u32 colour = 0xFF;
			for (i32 c = 0; c < 3; c++)
			{
				f32 sum = 0;
				for (i32 k = 0; k < 4; k++)
				{
					i32 line = first + k;
					if (line < 0) line = 0;
					if (line >= h) line = h - 1;
					sum += f[k] * wide[(line * w * 2 + x) * 3 + c];
				}
				i32 v = static_cast<i32>(sum * (255.0f / 31.0f) + 0.5f);
				if (v < 0) v = 0;
				if (v > 255) v = 255;
				colour = (colour << 8) | v;
			}
			out[y * w * 2 + x] = colour;
		}
	}
	delete[] wide;
	return out;
}

// The slot keeps its own picture until now.
// @Bogus
static void pictureSwap(i32 id, const u32* pixels, i32 w, i32 h)
{
	SPCTexture* slot = &G_GLOBAL_TEXTURES[id];
	Plat_TexDestroy(reinterpret_cast<PlatTexture*>(slot->mD3DTex));
	PlatTexture* texture = Plat_TexCreate(w, h, PLAT_TEX_ARGB8888);
	Plat_TexUpload(texture, pixels, w * 4);
	slot->mD3DTex = reinterpret_cast<IDirectDrawSurface7*>(texture);
}

// A texture slot of the PC code whose picture is 32 bit and as large as
// needed. The slot is made with an 8 x 8 dummy first, PCTex_ReleaseTexture
// frees both.
// @Bogus
static i32 pictureTexture(const u32* pixels, i32 w, i32 h, const char* name)
{
	static u16 dummy[64];
	i32 id = PCTex_CreateTexturePVR(8, 8, 0x901, dummy, 1, name, 0);
	if (id < 0)
		return -1;
	if (!G_GLOBAL_TEXTURES[id].mD3DTex)
		return -1;
	pictureSwap(id, pixels, w, h);
	return id;
}

// The RLE files: "_RLE_16_", the size when unpacked, then runs of 16 bit
// words. High bit set = repeat the next word, else copy that many words,
// 0 ends the picture.
// @Bogus
static void pictureUnpack(const u8* data, u32 size, u16* out, u32 count)
{
	u32 p = 12, n = 0;
	while (p + 2 <= size && n < count)
	{
		u32 run = data[p] | (data[p + 1] << 8);
		p += 2;
		if (!run)
			break;
		u32 length = run & 0x7FFF;
		if (length > count - n)
			length = count - n;
		if (run & 0x8000)
		{
			if (p + 2 > size)
				break;
			u16 value = static_cast<u16>(data[p] | (data[p + 1] << 8));
			p += 2;
			while (length--)
				out[n++] = value;
		}
		else
		{
			while (length-- && p + 2 <= size)
			{
				out[n++] = static_cast<u16>(data[p] | (data[p + 1] << 8));
				p += 2;
			}
		}
	}
}

// The caller frees the pixels with delete[].
// @Bogus
static u32* pictureRead(const u8* data, u32 size)
{
	const u32 count = PICTURE_W * PICTURE_H;
	u16* pixels = new u16[count];
	memset(pixels, 0, count * sizeof(u16));
	if (size >= 12 && !memcmp(data, "_RLE_16_", 8))
		pictureUnpack(data, size, pixels, count);
	else
	{
		for (u32 i = 0; i < count && 2 * i + 2 <= size; i++)
			pixels[i] = static_cast<u16>(data[2 * i] | (data[2 * i + 1] << 8));
	}
	u32* big = pictureDouble(pixels, PICTURE_W, PICTURE_H);
	delete[] pixels;
	return big;
}

// @Bogus
i32 Sm2_PictureLoad(const char* name)
{
	u32 size = 0;
	u8* data = 0;
	// "cb01pe.rle" is cb01pf.rle on the French disc
	const char* suffix = Lang_Suffix();
	const char* ending = strrchr(name, '.');
	if (suffix && ending && ending - name > 2 && ending[-2] == 'p' && ending[-1] == 'e')
	{
		char translated[64];
		snprintf(translated, sizeof(translated), "%.*s%s%s", static_cast<i32>(ending - name - 2), name, suffix, ending);
		data = Lang_File(translated, &size);
	}
	if (!data)
		data = Sm2_WadLoad(name, &size);
	if (!data)
	{
		printf("SM2: picture %s not found\n", name);
		return -1;
	}
	u32* big = pictureRead(data, size);
	delete[] data;
	i32 id = pictureTexture(big, PICTURE_W * 2, PICTURE_H * 2, name);
	delete[] big;
	return id;
}

// @Bogus
void Sm2_PictureReplace(i32 id, const u8* data, u32 size)
{
	if (!G_GLOBAL_TEXTURES[id].mD3DTex)
		return;
	u32* big = pictureRead(data, size);
	pictureSwap(id, big, PICTURE_W * 2, PICTURE_H * 2);
	delete[] big;
}

// @Bogus
void Sm2_PictureFree(i32* id)
{
	if (*id >= 0)
		PCTex_ReleaseTexture(*id, 1);
	*id = -1;
}

// x and width in menu pixels (512 wide), u in parts of the texture
// @Bogus
static void pictureQuad(f32 x, f32 w, f32 u0, f32 u1, i32 tint)
{
	f32 scaleX = G_GAME_RESOLUTION_X / 512.0f;
	u32 color = 0xFF000000u | (tint << 16) | (tint << 8) | tint;
	PCGfx_DrawQuad2D(x * scaleX, 0.0f, w * scaleX, static_cast<f32>(G_GAME_RESOLUTION_Y),
		u0, 0.5f / (PICTURE_H * 2), u1 - u0,
		static_cast<f32>(PICTURE_SHOWN * 2 - 1) / (PICTURE_H * 2), color, -1.0f, 0);
}

// @Bogus
static f32 pictureMargin(void)
{
	return (gPlatWideScale - 1.0f) * 256.0f;
}

// @Bogus
void Sm2_PictureDraw(i32 id, i32 tint)
{
	if (id < 0)
		return;
	PCGfx_UseTexture(id, DCGfx_BlendingMode_0);
	const f32 half = 0.5f / 1024.0f;
	pictureQuad(0.0f, 512.0f, half, 1.0f - half, tint);
	// On wide screens the empty sides get the outer edge of the picture,
	// drawn out and fading to black.
	f32 margin = pictureMargin();
	const i32 steps = 16;
	const f32 edge = 5.0f / 512.0f;
	for (i32 i = 0; margin > 0.5f && i < steps; i++)
	{
		f32 a = margin * i / steps, b = margin * (i + 1) / steps;
		f32 u0 = half + edge * i / steps, u1 = half + edge * (i + 1) / steps;
		i32 shade = tint * (steps - i) / (steps * 2);
		pictureQuad(-b, b - a, u1, u0, shade);
		pictureQuad(512.0f + a, b - a, 1.0f - u0, 1.0f - u1, shade);
	}
}

// ------------------------------------------------------------- background

static i32 gBackground = -1;

// @Bogus
static u32 psxU32(const u8* data, u32 size, u32 p)
{
	if (p > size || size - p < 4)
		return 0;
	return data[p] | (data[p + 1] << 8) | (data[p + 2] << 16) | (static_cast<u32>(data[p + 3]) << 24);
}

// Copies one texture of a PSX file into a picture. The file ends with the
// texture names, the palettes with 16 and 256 colours, and the textures:
// {flags, colours, palette name, name index, u16 width, u16 height, pixels}.
// @Bogus
static i32 psxCopyTexture(const u8* data, u32 size, u32 checksum, u16* out, i32 pitch, i32 maxW, i32 maxH)
{
	u32 p = psxU32(data, size, 4);
	while (p < size && psxU32(data, size, p) != 0xFFFFFFFFu)
	{
		u32 length = psxU32(data, size, p + 4);
		if (length > size)
			return 0;
		p += 8 + length;
	}
	u32 objects = psxU32(data, size, 8);
	if (p >= size || objects > 0x1000)
		return 0;
	p += 4 + 4 * psxU32(data, size, 12 + 36 * objects);
	u32 names = p + 4, numNames = psxU32(data, size, p);
	if (numNames > size / 4)
		return 0;
	p += 4 + 4 * numNames;
	u32 pal16 = p + 4, num16 = psxU32(data, size, p);
	if (num16 > size / 0x24)
		return 0;
	p += 4 + 0x24 * num16;
	u32 pal256 = p + 4, num256 = psxU32(data, size, p);
	if (num256 > size / 0x204)
		return 0;
	p += 4 + 0x204 * num256;
	u32 count = psxU32(data, size, p);
	for (u32 i = 0; i < count && i < 0x1000; i++)
	{
		u32 t = psxU32(data, size, p + 4 + 4 * i);
		if (t > size || size - t < 20)
			continue;
		u32 index = psxU32(data, size, t + 12);
		if (index >= numNames || psxU32(data, size, names + 4 * index) != checksum)
			continue;
		i32 colours = psxU32(data, size, t + 4);
		u32 want = psxU32(data, size, t + 8);
		i32 w = data[t + 16] | (data[t + 17] << 8), h = data[t + 18] | (data[t + 19] << 8);
		u32 table = colours == 16 ? pal16 : pal256, step = colours == 16 ? 0x24 : 0x204;
		u32 entries = colours == 16 ? num16 : num256, palette = 0;
		for (u32 k = 0; k < entries && !palette; k++)
		{
			if (psxU32(data, size, table + step * k) == want)
				palette = table + step * k + 4;
		}
		u32 row = colours == 16 ? (w + 3) / 4 * 2 : (w + 1) / 2 * 2;
		if (!palette || palette + step - 4 > size || size - t - 20 < row * h)
			return 0;
		for (i32 y = 0; y < h && y < maxH; y++)
		{
			for (i32 x = 0; x < w && x < maxW; x++)
			{
				u32 v;
				if (colours == 16)
					v = (data[t + 20 + y * row + x / 2] >> (4 * (x & 1))) & 15;
				else
					v = data[t + 20 + y * row + x];
				out[y * pitch + x] = static_cast<u16>(data[palette + 2 * v] | (data[palette + 2 * v + 1] << 8));
			}
		}
		return 1;
	}
	return 0;
}

// @Bogus
void Sm2_BackgroundLoad(void)
{
	if (gBackground >= 0)
		return;
	u32 size = 0;
	u8* data = Sm2_WadLoad("shell.psx", &size);
	if (!data)
		return;
	// the left half, the right half is the same picture mirrored
	static const u32 pieces[4][2] =
	{
		{ 0x89BBF5EA, 0x6EC006D2 },
		{ 0x336201F1, 0x1C27124F },
		{ 0xD41E49CB, 0xD8C6CB77 },
		{ 0xF503A4C3, 0xAC2DE6E4 }
	};
	const i32 w = PICTURE_W, h = PICTURE_H;
	u16* pixels = new u16[w * h];
	memset(pixels, 0, w * h * sizeof(u16));
	i32 found = 0;
	for (i32 row = 0; row < 4; row++)
		for (i32 column = 0; column < 2; column++)
			found += psxCopyTexture(data, size, pieces[row][column],
				pixels + row * 60 * w + column * 128, w, 128, 60);
	delete[] data;
	if (found == 8)
	{
		for (i32 y = 0; y < h; y++)
		{
			u16* line = pixels + (y < PICTURE_SHOWN ? y : PICTURE_SHOWN - 1) * w;
			if (y >= PICTURE_SHOWN)
				memcpy(pixels + y * w, line, w * sizeof(u16));
			for (i32 x = 0; x < w / 2; x++)
				pixels[y * w + w - 1 - x] = line[x];
		}
		u32* big = pictureDouble(pixels, w, h);
		gBackground = pictureTexture(big, w * 2, h * 2, "sm2menubg");
		delete[] big;
	}
	else
		puts("SM2: the menu background is not in shell.psx");
	delete[] pixels;
}

// @Bogus
void Sm2_BackgroundFree(void)
{
	Sm2_PictureFree(&gBackground);
}

// @Bogus
i32 Sm2_BackgroundDraw(void)
{
	if (gBackground < 0)
		return 0;
	PCGfx_UseTexture(gBackground, DCGfx_BlendingMode_0);
	const f32 half = 0.5f / 1024.0f;
	pictureQuad(0.0f, 512.0f, half, 1.0f - half, 128);
	f32 margin = pictureMargin();
	if (margin > 0.5f)
	{
		// the web goes on mirrored at both sides
		pictureQuad(-margin, margin, margin / 512.0f, half, 128);
		pictureQuad(512.0f, margin, 1.0f - half, 1.0f - margin / 512.0f, 128);
	}
	return 1;
}
