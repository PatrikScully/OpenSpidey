#include "sm2_specpanel.h"
#include "sm2_lizard.h"
#include "sm2_specweb.h"
#include "sm2_waterpump.h"

#include "plat.h"

#include "../src/PCGfx.h"
#include "../src/SpideyDX.h"
#include "../src/m3dinit.h"
#include "../src/bit.h"
#include "../src/panel.h"
#include "../src/ps2funcs.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/trig.h"
#include "../src/utils.h"

// gPanelScreenY of panel.cpp
static i32 * const gPanelY = reinterpret_cast<i32*>(0x0060F76C);

// @Ok
void Sm2_DrawTriangle(f32 z, const i32* x, const i32* y, u8 r, u8 g, u8 b)
{
	u32 colour = 0xFF000000 | (r << 16) | (g << 8) | b;
	f32 sx = G_GAME_RESOLUTION_X / static_cast<f32>(G_XRES);
	f32 sy = G_GAME_RESOLUTION_Y / static_cast<f32>(G_YRES);
	PCGfx_UseTexture(1, DCGfx_BlendingMode_0);
	PCGfx_DrawTPoly2D(
			x[0] * sx, (y[0] + *gPanelY) * sy, 0.0f, 0.0f, colour,
			x[1] * sx, (y[1] + *gPanelY) * sy, 0.0f, 0.0f, colour,
			x[2] * sx, (y[2] + *gPanelY) * sy, 0.0f, 0.0f, colour, z);
}

// @Ok
void Sm2_DrawBar(f32 z, i32 x, i32 y, i32 w, i32 h, u8 r, u8 g, u8 b)
{
	if (w > 0 && h > 0)
		DCPanel_DrawFlatShadedPoly(z, x, y + *gPanelY, w, h, r, g, b, 0, 0);
}

// @Ok
void Sm2_DrawPicture(f32 z, u32 checksum, i32 x, i32 y)
{
	Texture* texture = Spool_FindTextureEntry(checksum);
	if (!texture)
		return;
	POLY_FT4* p = reinterpret_cast<POLY_FT4*>(Panel_DrawTexturedPoly(texture, 0));
	if (!p)
		return;
	Panel_SetStretchedScreenCoords(x, y + *gPanelY, p, texture, 0, 0);
	const u32 colour = 0xFF808080;
	f32 sx = G_GAME_RESOLUTION_X / static_cast<f32>(G_XRES);
	f32 sy = G_GAME_RESOLUTION_Y / static_cast<f32>(G_YRES);
	PCGfx_UseTexture(texture->clut, DCGfx_BlendingMode_1);
	PCGfx_DrawQPoly2D(
			p->x0 * sx, p->y0 * sy, 0.0f, 0.0f, colour,
			p->x1 * sx, p->y1 * sy, 1.0f, 0.0f, colour,
			p->x2 * sx, p->y2 * sy, 0.0f, 1.0f, colour,
			p->x3 * sx, p->y3 * sy, 1.0f, 1.0f, colour, z);
}

// @Ok
void Sm2_CartridgeColour(i32 web, u8* r, u8* g, u8* b)
{
	i32 wave = abs(Sine((G_TIMER_RELATED << 5) & 0xFFF));
	u8 pulse = static_cast<u8>((wave << 7) >> 12);
	switch (web)
	{
		case SM2_WEB_FIRE:
			*r = 0x80;
			*g = pulse;
			*b = pulse;
			break;
		case SM2_WEB_TASER:
			*r = static_cast<u8>((wave >> 5) + 0x7F);
			*g = *r;
			*b = 0x80;
			break;
		case SM2_WEB_ICE:
			*r = 0x80;
			*g = static_cast<u8>(pulse + 0x7F);
			*b = *g;
			break;
		default:
			break;
	}
}

// @Ok
void Sm2_WebMeterColour(i32 web, u8* r, u8* g, u8* b)
{
	static const u8 colours[4][3] =
	{
		{ 0x40, 0x40, 0xA0 },
		{ 0xFF, 0, 0 },
		{ 0xA0, 0xA0, 0x40 },
		{ 0xA0, 0xA0, 0xD0 },
	};
	*r = colours[web & 3][0];
	*g = colours[web & 3][1];
	*b = colours[web & 3][2];
}

// @Ok
// The two ends of the web meter (0x80072D60).
static void drawWebPictures(i32 web)
{
	if (web == SM2_WEB_TASER)
	{
		static i32 count;
		static i32 second;
		if (++count > 2)
		{
			count = 0;
			second = !second;
		}
		Sm2_DrawPicture(0.9f, second ? 0xACB66725 : 0x67440885, 22, 40);
	}
	else if (web == SM2_WEB_ICE)
	{
		Sm2_DrawPicture(0.9f, 0x84764C5A, 25, 43);
		Sm2_DrawPicture(0.9f, 0xC63000A0, 25, 57);
	}
}

// @Ok
void Sm2_DrawSpecialPanel(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!player)
		return;
	{
		PlatMarkPolys mark(PLAT_POLY_PANEL_LEFT);
		drawWebPictures(player->field_5E8);
		if (Sm2_FindLizard())
			for (i32 i = 0; i < Sm2_AntidoteCount(); i++)
				Sm2_DrawPicture(0.9f, 0x9975B674, 0x46 + 16 * i, 0x40);
	}
	PlatMarkPolys mark(PLAT_POLY_PANEL_RIGHT);
	Sm2_DrawWaterPump();
	// the armour of the Lizard pulses, from 0x804E1714
	if (Sm2_LizardIsShielded() && !player->field_1AC)
	{
		u8 glow = static_cast<u8>(Sm2_LizardGlow());
		DCPanel_DrawFlatShadedPoly(3.5f, 288, *gPanelY + 29, 163, 8, glow, glow, glow, 0, 3);
	}
}
