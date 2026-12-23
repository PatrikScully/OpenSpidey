#include "flash.h"
#include "ps2m3d.h"
#include "db.h"
#include "panel.h"
#include "ps2funcs.h"
#include "PCGfx.h"
#include "m3dinit.h"
#include "SpideyDX.h"
#ifdef SPIDEY_STANDALONE
#include "../platform/plat.h"
#include "../platform/game_id.h"
#endif

// These eleven globals stay repo local. I scanned the whole exe for each
// address and every single reference sits inside the five functions in this
// file, all of which patch_flash hooks (Flash_Display has exactly one caller,
// Display+0x401 at 0x004559A1, and that is the call PATCH_CALL redirects), so
// the exe never touches its own copies once we are hooked. Addresses read out
// of the original: FadeCountdown 0x005FAA64, FlashCountdown 0x005FAA5C,
// Fading 0x005FAA60, CurrentImportance 0x005FAA54, FlashSort 0x005FAA58,
// CurrentR 0x005FAA14, CurrentG 0x005FAA00, CurrentB 0x005FAA04,
// dR 0x005FA9FC, dG 0x005FA9F8, dB 0x005FA9F4 (Flash_Reset 0x0043D800,
// Flash_Screen 0x0043D830 and Flash_Update 0x0043D8C0 store them in that
// order). dB and dG match idb_globals.txt.

// @Ok
#ifndef SPIDEY_STANDALONE
EXPORT i32 FadeCountdown;
#else
extern i32 FadeCountdown;
#endif
// @Ok
#ifndef SPIDEY_STANDALONE
EXPORT i32 FlashCountdown;
#else
extern i32 FlashCountdown;
#endif
// @Ok
#ifndef SPIDEY_STANDALONE
EXPORT i32 Fading;
#else
extern i32 Fading;
#endif
// @Ok
#ifndef SPIDEY_STANDALONE
EXPORT u8 CurrentImportance;
#else
extern u8 CurrentImportance;
#endif
// @Ok
#ifndef SPIDEY_STANDALONE
EXPORT i32 FlashSort;
#else
extern i32 FlashSort;
#endif

// @Ok
#ifndef SPIDEY_STANDALONE
EXPORT u32 CurrentR;
#else
extern u32 CurrentR;
#endif
// @Ok
#ifndef SPIDEY_STANDALONE
EXPORT u32 CurrentG;
#else
extern u32 CurrentG;
#endif
// @Ok
#ifndef SPIDEY_STANDALONE
EXPORT u32 CurrentB;
#else
extern u32 CurrentB;
#endif

// @Ok
#ifndef SPIDEY_STANDALONE
EXPORT u32 dR;
#else
extern u32 dR;
#endif
// @Ok
#ifndef SPIDEY_STANDALONE
EXPORT u32 dG;
#else
extern u32 dG;
#endif
// @Ok
#ifndef SPIDEY_STANDALONE
EXPORT u32 dB;
#else
extern u32 dB;
#endif

// @Ok
// @Matching
i32 Flash_FadeFinished(void)
{
	return FadeCountdown == 0;
}

#ifdef SPIDEY_STANDALONE
// 0x800C1D48 in Enter Electro: the flash takes its color away
static i32 gFlashSubtract;

// @Bogus
void Flash_Subtract(void)
{
	gFlashSubtract = 1;
}

// @Bogus
// PCGfx_DrawQPoly2D sends a color through the brightness table. This finds
// the value that comes out as wanted.
static u32 beforeBrightness(u32 wanted)
{
	extern u8 gPcGfxBrightnessValues[256];
	u32 i = 0;
	while (i < 255 && gPcGfxBrightnessValues[i] < wanted)
		i++;
	return i;
}
#endif

// The bump-allocated scratch record buffer here is db.cpp's pPoly/PolyBufferEnd
// (0x56FB04/0x5FCD1C), reached through G_PPOLY/G_POLY_BUFFER_END in db.h. A
// small record is written into it, then immediately used to build a draw call.

// @Ok
// Verified against 0x43D980 (Flash_Display's own original address; the
// call site at 0x4559A1 is the only thing PATCH_CALL redirects, so the
// previous forward-to-original stub was calling real, working original
// code, not itself). Full logic: bail out if there is nothing to flash or
// fade; otherwise bump-allocate a 0x20 byte record from the shared scratch
// buffer (same buffer as front.cpp's menu highlight records), fill it with
// a full screen quad in the game's fixed 512x240 virtual resolution
// (0,0)-(512,0)-(0,240)-(512,240), pack CurrentR/G/B's high byte (bits
// 16-23, since Flash_Screen stores StartR<<16 etc, so that byte is the
// displayable 0-255 component) into a 0x20RRGGBB color (fixed top byte,
// looks like a blend-mode tag rather than a real alpha), and submit it as
// an untextured quad via PCGfx_UseTexture(1, ...)/PCGfx_DrawQPoly2D,
// scaled from the 512x240 reference space to the real screen resolution
// the same way every other 2D draw call in the repo does
// (gGameResolutionX/Y over Xres/Yres, e.g. PCPanel_DrawTexturedPoly,
// panel.cpp, screen.cpp). The record's tag dwords at +0x18/+0x1C are
// written after the draw call (0x1000000 always, then 0xE1000640 while
// Fading else 0xE1000620); nothing in the repo reads this buffer back yet
// (front.cpp notes the same for its own writer), so those two tags are
// reproduced byte for byte but their real meaning is unknown.
void Flash_Display(void)
{
	if (FlashCountdown == 0 && Fading == 0)
		return;

	u8 *rec = reinterpret_cast<u8*>(G_PPOLY);
	u8 *newPos = rec + 0x20;

	if (newPos > G_POLY_BUFFER_END)
		return;

	G_PPOLY = reinterpret_cast<u32*>(newPos);

	if (!gPrintStubbed)
		stubbed_printf("stubbed out: setPolyF4");

	u8 r = static_cast<u8>(CurrentR >> 16);
	u8 g = static_cast<u8>(CurrentG >> 16);
	u8 b = static_cast<u8>(CurrentB >> 16);

	*reinterpret_cast<u8*>(rec + 0x7) |= 2;
	*reinterpret_cast<u8*>(rec + 0x4) = r;
	*reinterpret_cast<u8*>(rec + 0x5) = g;
	*reinterpret_cast<u8*>(rec + 0x6) = b;

	*reinterpret_cast<i16*>(rec + 0x8) = 0;
	*reinterpret_cast<i16*>(rec + 0xA) = 0;
	*reinterpret_cast<i16*>(rec + 0xC) = 512;
	*reinterpret_cast<i16*>(rec + 0xE) = 0;
	*reinterpret_cast<i16*>(rec + 0x10) = 0;
	*reinterpret_cast<i16*>(rec + 0x12) = 240;
	*reinterpret_cast<i16*>(rec + 0x14) = 512;
	*reinterpret_cast<i16*>(rec + 0x16) = 240;

	gsub_46CB90(G_RENDER_BUF);

	PCGfx_UseTexture(1, DCGfx_BlendingMode_1);

	f32 scaleY = static_cast<f32>(G_GAME_RESOLUTION_Y) / static_cast<f32>(G_YRES);
	f32 scaleX = static_cast<f32>(G_GAME_RESOLUTION_X) / static_cast<f32>(G_XRES);

	u32 color = 0x20000000u | (static_cast<u32>(r) << 16) | (static_cast<u32>(g) << 8) | b;

#ifdef SPIDEY_STANDALONE
	// Enter Electro adds the color to the picture or takes it away (0x8001DF58),
	// so a flash ends smoothly. The PC game lays a thin layer of it on top.
	if (PLAT_IS_SM2)
	{
		u32 most = r > g ? r : g;
		if (b > most)
			most = b;
		if (most == 0)
			return;
		// when it adds, the alpha carries the strength
		u32 full = gFlashSubtract ? 255 : most;
		color = ((gFlashSubtract ? 255 : most) << 24)
				| (beforeBrightness(r * 255 / full) << 16)
				| (beforeBrightness(g * 255 / full) << 8)
				| beforeBrightness(b * 255 / full);
		PCGfx_UseTexture(1, gFlashSubtract ? static_cast<DCGfx_BlendingMode>(PLAT_BLEND_SUBTRACT)
				: DCGfx_BlendingMode_2);
	}
#endif

	f32 x0 = 0.0f * scaleX;
	f32 y0 = 0.0f * scaleY;
	f32 x1 = 512.0f * scaleX;
	f32 y1 = 0.0f * scaleY;
	f32 x2 = 0.0f * scaleX;
	f32 y2 = 240.0f * scaleY;
	f32 x3 = 512.0f * scaleX;
	f32 y3 = 240.0f * scaleY;

	PCGfx_DrawQPoly2D(
		x0, y0, 0.0f, 0.0f, color,
		x1, y1, 1.0f, 0.0f, color,
		x2, y2, 0.0f, 1.0f, color,
		x3, y3, 1.0f, 1.0f, color,
		7.0f);

	*reinterpret_cast<u32*>(rec + 0x18) = 0x1000000;

	if (Fading != 0)
		*reinterpret_cast<u32*>(rec + 0x1C) = 0xE1000640;
	else
		*reinterpret_cast<u32*>(rec + 0x1C) = 0xE1000620;

	gsub_46CB90(G_RENDER_BUF);
}

// @Ok
// @Matching
void Flash_Reset(void)
{
	FlashCountdown = 0;
	FadeCountdown = 0;
	Fading = 0;
	CurrentImportance = 0;
#ifdef SPIDEY_STANDALONE
	gFlashSubtract = 0;
#endif
}

// @Ok
// @Matching
void Flash_Screen(
		u8 StartR,
		u8 StartG,
		u8 StartB,
		i32 Frames,
		u8 Importance,
		i32 Sort)
{
	if (Importance >= CurrentImportance)
	{
		if (Frames)
		{
			CurrentR = StartR << 16;
			CurrentG = StartG << 16;
			CurrentB = StartB << 16;

			dR = (CurrentR) / Frames;
			dG = (CurrentG) / Frames;
			dB = (CurrentB) / Frames;

			FlashCountdown = Frames;
			CurrentImportance = Importance;
			FlashSort = Sort;
#ifdef SPIDEY_STANDALONE
			gFlashSubtract = 0;
#endif
		}
	}

}

// @Ok
// @Matching
void Flash_Update(void)
{
	if (Fading)
	{
		if (FadeCountdown)
		{
			if (--FadeCountdown == 0)
			{
				CurrentB = 0xFF0000;
				CurrentG = 0xFF0000;
				CurrentR = 0xFF0000;
			}
			else
			{
				CurrentR += dR;
				CurrentG += dR;
				CurrentB += dR;
			}
		}
	}
	else if (FlashCountdown)
	{
		if (--FlashCountdown == 0)
		{
			CurrentImportance = 0;
		}
		else
		{
			CurrentR -= dR;
			CurrentG -= dG;
			CurrentB -= dB;
		}
	}
}

#include "my_patch.h"

// @Bogus
void patch_flash(void)
{
	PATCH_PUSH_RET(0x0043D820, Flash_FadeFinished);
	PATCH_PUSH_RET(0x0043D800, Flash_Reset);
	PATCH_PUSH_RET(0x0043D830, Flash_Screen);
	PATCH_PUSH_RET(0x0043D8C0, Flash_Update);

	PATCH_CALL(0x004559A1, Flash_Display);
}
