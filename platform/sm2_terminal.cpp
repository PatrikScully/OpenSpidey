#include "sm2_terminal.h"
#include "sm2_game.h"
#include "sm2_script.h"
#include "sm2_thermo.h"

#include <cstdio>
#include <cstring>

#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/front.h"
#include "../src/m3dinit.h"
#include "../src/mess.h"
#include "../src/PCGfx.h"
#include "../src/PCTex.h"
#include "../src/panel.h"
#include "../src/post.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2pad.h"
#include "../src/spidey.h"
#include "../src/SpideyDX.h"
#include "../src/spool.h"
#include "../src/trig.h"
#include "../src/utils.h"

static CSm2Terminal* gTerminal;
static i32 gActive;

const u32 SOUND = 0x829E;
const i32 OPEN_STEP = 10;

// back to front, the drawing order only knows whole numbers
const f32 Z_BLACK = 10.0f;
const f32 Z_WINDOW = 8.0f;
const f32 Z_STRIPES = 7.0f;
const f32 Z_FRAME = 6.0f;
const f32 Z_PICTURE = 6.0f;
const f32 Z_FRONT = 5.0f;

// The buttons as they are drawn, see gButtons in sm2_script.cpp
static const char GLYPH_CIRCLE[] = "\xA9";
static const char GLYPH_TRIANGLE[] = "\xAA";
static const char GLYPH_SQUARE[] = "\xAB";

// --------------------------------------------------------------------- texts

// Pointers to the texts in the main program. We read them from the user's
// disc files.
enum
{
	TEXT_HEAT_HELP,
	TEXT_HEAT,
	TEXT_CONTAINMENT,
	TEXT_EXIT,
	TEXT_GRID,
	NUM_TEXTS
};
const u32 TEXT_POINTERS = 0x800A3DB8;
const u32 EXE_LOAD = 0x80010000;
const u32 EXE_HEADER = 0x800;

// @Ok
static const char* text(i32 index)
{
	static char texts[NUM_TEXTS][48];
	static i32 loaded = 0;
	if (!loaded)
	{
		loaded = 1;
		FILE* file = fopen("SLES_036.23", "rb");
		for (i32 i = 0; file && i < NUM_TEXTS; i++)
		{
			u8 p[4];
			if (fseek(file, TEXT_POINTERS + i * 4 - EXE_LOAD + EXE_HEADER, SEEK_SET)
					|| fread(p, 4, 1, file) != 1)
				break;
			u32 address = p[0] | p[1] << 8 | p[2] << 16 | static_cast<u32>(p[3]) << 24;
			if (address < EXE_LOAD || address >= EXE_LOAD + 0x200000
					|| fseek(file, address - EXE_LOAD + EXE_HEADER, SEEK_SET))
				break;
			if (fread(texts[i], 1, sizeof(texts[i]) - 1, file) == 0)
				texts[i][0] = 0;
			texts[i][sizeof(texts[i]) - 1] = 0;
		}
		if (file)
			fclose(file);
		else
			fprintf(stderr, "SM2: no terminal texts, SLES_036.23 is missing\n");
	}
	return texts[index];
}

// ------------------------------------------------------------------- drawing

// @Ok
// 0x806A01E0. The names of the PS1 buttons become the names of our keys.
// They can be longer, so the text gets smaller when it is wider than room.
static void drawText(i32 x, i32 y, const char* words, u8 r, u8 g, u8 b, i32 scale, i32 room)
{
	char* line = Sm2_KeyNamesInText(words);
	Mess_SetRGB(r, g, b, 0);
	Mess_SetRGBBottom(r, g, b);
	Mess_SetScale(scale);
	Mess_SetTextJustify(1);
	i32 width = Mess_TextWidth(line);
	if (room && width > room)
		Mess_SetScale(scale * room / width);
	Mess_DrawText(x, y, line, 0, 0x1000);
}

// @Ok
void Sm2_DrawPicture(f32 z, i32 x, i32 y, i32 w, i32 h, const Texture* texture)
{
	f32 sx = G_GAME_RESOLUTION_X / static_cast<f32>(G_XRES);
	f32 sy = G_GAME_RESOLUTION_Y / static_cast<f32>(G_YRES);
	f32 left = x * sx;
	f32 top = y * sy;
	f32 right = (x + w) * sx;
	f32 bottom = (y + h) * sy;
	f32 u0 = 0.01f;
	f32 v0 = 0.01f;
	f32 u1 = PCTex_GetTextureWScale(texture->clut);
	f32 v1 = PCTex_GetTextureHScale(texture->clut);
	const u32 white = 0xFF808080;
	PCGfx_UseTexture(texture->clut, DCGfx_BlendingMode_0);
	PCGfx_DrawQPoly2D(left, top, u0, v0, white, right, top, u1, v0, white,
			left, bottom, u0, v1, white, right, bottom, u1, v1, white, z);
}

// @Ok
// 0x806A06F4
static void drawPicture(f32 z, const SAnimFrame* frame, i32 x, i32 y)
{
	if (frame && frame->pTexture)
		Sm2_DrawPicture(z, x, y, frame->Width, frame->Height, frame->pTexture);
}

// @Ok
static void drawBox(f32 z, i32 x, i32 y, i32 w, i32 h, u8 r, u8 g, u8 b)
{
	DCPanel_DrawFlatShadedPoly(z, x, y, w, h, r, g, b, 0, 0);
}

// One window: a frame with a title, it grows from its middle.
struct SWindow
{
	i32 x;
	i32 y;
	i32 right;
	i32 bottom;
};

// @Ok
// 0x806A02B8 with the colours that all windows have (0x806A0784)
static void drawWindow(const SWindow* window, const char* title, i32 percent, i32 current)
{
	i32 halfW = (window->right - window->x) >> 1;
	i32 halfH = (window->bottom - window->y) >> 1;
	i32 left = window->x;
	i32 top = window->y;
	i32 w = window->right - window->x;
	i32 h = window->bottom - window->y;
	if (percent < 100)
	{
		left += halfW - halfW * percent / 100;
		top += halfH - halfH * percent / 100;
		w = 2 * (halfW * percent / 100);
		h = 2 * (halfH * percent / 100);
	}
	if (h < 0x15)
	{
		drawBox(Z_WINDOW, left, top, w, h, 0, 0, 0);
		return;
	}
	u8 green = static_cast<u8>(percent == 100 && current ? 200 : 100);
	drawBox(Z_WINDOW, left + 2, top + 0x14, w - 4, h - 0x16, 0, 0, 0);
	drawBox(Z_WINDOW, left, top, w, 0x14, 0x20, 0x20, 0x20);
	drawBox(Z_FRAME, left, top, w, 2, 0, green, 0);
	drawBox(Z_FRAME, left, top, 2, h, 0, green, 0);
	drawBox(Z_FRAME, left + w - 2, top, 2, h, 0, green, 0);
	drawBox(Z_FRAME, left, top + h - 2, w, 2, 0, green, 0);
	if (percent == 100)
		drawText(left + 10, top + 0xF, title, 0, 0xFF, 0, 0xDC, 0);
}

// ---------------------------------------------------------------------- base

// @Ok
// 0x806A0988
CSm2Terminal::CSm2Terminal(i32 node)
{
	this->mNode = node;
	this->mStarted = 0;
	this->mOpen = 0;
	this->mHeld = 1;
}

// @Ok
CSm2Terminal::~CSm2Terminal(void)
{
}

// @Ok
// 0x806A1F5C and 0x806A1A30
void CSm2Terminal::SendPulse(void) const
{
	Trig_SendPulse(Trig_GetLinksPointer(this->mNode));
}

// @Ok
void CSm2Terminal::Close(void)
{
	gActive = 0;
	this->mStarted = 0;
	if (G_MECHLIST_PLAYER)
		G_MECHLIST_PLAYER->SetIgnoreInputTimer(0xF);
}

// @Ok
static void clearButton(SButton* button)
{
	button->Pressed = 0;
	button->Triggered = 0;
}

// @Ok
// 0x806A0DC4, so that Spider-Man stands still. Only Start is left.
static void clearPad(void)
{
	SControl* pad = &G_SCONTROL[0];
	clearButton(&pad->Up);
	clearButton(&pad->Down);
	clearButton(&pad->Left);
	clearButton(&pad->Right);
	clearButton(&pad->Triangle);
	clearButton(&pad->Square);
	clearButton(&pad->Circle);
	clearButton(&pad->X);
	clearButton(&pad->LeftOne);
	clearButton(&pad->LeftTwo);
	clearButton(&pad->RightOne);
	clearButton(&pad->RightTwo);
	clearButton(&pad->Crouch);
	clearButton(&pad->Jump);
	clearButton(&pad->SmartBomb);
	clearButton(&pad->SelectWeapon);
}

// @Ok
// 0x806A0D08
void CSm2Terminal::Update(void)
{
	if (!this->mStarted)
	{
		this->Open();
		this->mStarted = 1;
	}
	this->Input();
	clearPad();
}

// @Ok
// 0x806A0A9C
void CSm2Terminal::Display(void)
{
	drawBox(Z_BLACK, 0, 0, 0x200, 0x100, 0, 0, 0);
	this->mOpen += OPEN_STEP;
	if (this->mOpen > 100)
		this->mOpen = 100;
	this->Draw();
}

// @Ok
static i32 triggered(const SButton* button)
{
	return button->Triggered != 0;
}

// --------------------------------------------------------- the laser grid, e5m1

// Three lights go around in circles. When all of them stop inside of the box
// in the middle the grid goes off.
class CSm2GridTerminal : public CSm2Terminal
{
	public:
		CSm2GridTerminal(i32 node);
		virtual i32 Hint(void) const;

	protected:
		virtual void Input(void);
		virtual void Draw(void);

	private:
		enum { LIGHTS = 3 };

		void Place(i32 light, i32 angle, i32* x, i32* y) const;
		i32 InBox(i32 angle, i32 light) const;
		i32 Solved(void) const;

		i32 mMoving[LIGHTS];
		i32 mAngle[LIGHTS];
		i32 mTime;
};

static const SWindow gGridWindow = { 0x14, 0x14, 0x1EC, 0xDC };
// the middle of the circles, inside of the window
static const i32 gCircles[3][2] = { { 0xE5, 0x4F }, { 0xAF, 0x81 }, { 0x11B, 0x81 } };
static const i32 gRings[3][2] = { { 0xAC, 0x28 }, { 0x76, 0x5A }, { 0xE2, 0x5A } };

// @Ok
// 0x806A1B2C
CSm2GridTerminal::CSm2GridTerminal(i32 node) : CSm2Terminal(node)
{
	for (i32 i = 0; i < LIGHTS; i++)
	{
		this->mMoving[i] = 1;
		this->mAngle[i] = Rnd(0x1000);
	}
	this->mTime = G_TIMER_RELATED;
}

// @Ok
void CSm2GridTerminal::Place(i32 light, i32 angle, i32* x, i32* y) const
{
	*x = gCircles[light][0] + (Cosine(angle) * 0x3C >> 12);
	*y = gCircles[light][1] + (Sine(angle) * 0x28 >> 12);
}

// @Ok
// The test in 0x806A298C, with the middle of the lights (14 and 10 dots).
i32 CSm2GridTerminal::InBox(i32 angle, i32 light) const
{
	i32 x;
	i32 y;
	this->Place(light, angle, &x, &y);
	x += 0xE;
	y += 10;
	return x > 0xCC && x < 0x10C && y > 0x5A && y < 0x88;
}

// @Ok
i32 CSm2GridTerminal::Solved(void) const
{
	for (i32 i = 0; i < LIGHTS; i++)
	{
		if (this->mMoving[i] || !this->InBox(this->mAngle[i], i))
			return 0;
	}
	return 1;
}

// @Bogus
i32 CSm2GridTerminal::Hint(void) const
{
	static const i32 buttons[LIGHTS] = { 0x80, 0x40, 0x20 };
	for (i32 i = 0; i < LIGHTS && !this->mHeld; i++)
	{
		// some frames ahead, and with room on both sides
		i32 in = this->InBox(this->mAngle[i] + 0x40, i) && this->InBox(this->mAngle[i] + 0x140, i);
		if (this->mMoving[i] ? in : !this->InBox(this->mAngle[i], i))
			return buttons[i];
	}
	return 0;
}

// @Ok
// 0x806A298C
void CSm2GridTerminal::Input(void)
{
	SControl* pad = &G_SCONTROL[0];
	i32 light = -1;
	i32 pan = 0;
	if (triggered(&pad->Square))
	{
		light = 1;
		pan = 2;
	}
	else if (triggered(&pad->Circle))
	{
		light = 2;
		pan = -2;
	}
	else if (triggered(&pad->Triangle))
		light = 0;

	if (this->mHeld)
	{
		if (light < 0 && !triggered(&pad->X))
			this->mHeld = 0;
		return;
	}
	if (light >= 0)
	{
		this->mHeld = 1;
		this->mMoving[light] ^= 1;
		SFX_Play(SOUND, 0x1000, pan);
		return;
	}
	i32 solved = this->Solved();
	if (!solved && !triggered(&pad->X))
		return;
	if (solved)
		this->SendPulse();
	this->Close();
	// not in the PS1 code: a new start for the next visit, and the button that
	// ended this one does not count
	this->mHeld = 1;
	SFX_Play(SOUND, 0x1000, -8);
}

// @Ok
// 0x806A26B4
void CSm2GridTerminal::Draw(void)
{
	i32 ticks = G_TIMER_RELATED - this->mTime;
	this->mTime = G_TIMER_RELATED;
	// the clock also runs while nobody is at the terminal
	if (ticks > 6)
		ticks = 6;
	drawWindow(&gGridWindow, text(TEXT_GRID), this->mOpen, 1);
	if (this->mOpen < 100)
		return;
	SAnimFrame* pictures = Spool_FindAnim(const_cast<char*>("terminal"), 1);
	for (i32 i = 0; i < LIGHTS; i++)
	{
		if (this->mMoving[i] && !G_POST_WATER_EFFECT)
			this->mAngle[i] = (this->mAngle[i] + (ticks << (G_DIFFICULTY_LEVEL ? 5 : 4))) & 0xFFF;
		if (!pictures)
			continue;
		i32 x;
		i32 y;
		this->Place(i, this->mAngle[i], &x, &y);
		drawPicture(Z_PICTURE, &pictures[0], gGridWindow.x + gRings[i][0], gGridWindow.y + gRings[i][1]);
		drawPicture(Z_FRONT, &pictures[2 + i], gGridWindow.x + x, gGridWindow.y + y);
	}
	if (pictures)
		drawPicture(Z_FRONT, &pictures[1], gGridWindow.x + 0xCC, gGridWindow.y + 0x5A);
	i32 x = gGridWindow.x;
	i32 y = gGridWindow.y;
	// the names would shine through the pause menu
	if (!gPausedMenu)
	{
		drawText(x + 0xE7, y + 0x59, GLYPH_TRIANGLE, 0x3C, 0xBE, 0x3C, 0x100, 0x20);
		drawText(x + 0xB1, y + 0x8B, GLYPH_SQUARE, 0xDC, 0x6E, 0x6E, 0x100, 0x20);
		drawText(x + 0x11D, y + 0x8B, GLYPH_CIRCLE, 0x78, 0x28, 0x28, 0x100, 0x20);
	}
	drawText(x + 0x14, y + 0xBE, text(TEXT_EXIT), 0xDC, 0xDC, 0xDC, 0x100, 0);
}

// ------------------------------------------------------- the reactor room, e5m2

// Heat against the rolling drones, and the containment that opens the door.
class CSm2HeatTerminal : public CSm2Terminal
{
	public:
		CSm2HeatTerminal(i32 node);

	protected:
		virtual void Open(void);
		virtual void Input(void);
		virtual void Draw(void);

	private:
		void SetContainment(i32 on);

		i32 mContained;
};

static const SWindow gHeatWindow = { 0xF0, 0x14, 500, 0xDC };
static const SWindow gContainmentWindow = { 0xF, 0x14, 0xE6, 0x6E };

// @Ok
// 0x806A155C
CSm2HeatTerminal::CSm2HeatTerminal(i32 node) : CSm2Terminal(node)
{
	this->mContained = 1;
}

// @Ok
// 0x806A1A5C. The drones leave him alone for a while.
void CSm2HeatTerminal::Open(void)
{
	for (CBaddy* baddy = G_BADDY_LIST; baddy; baddy = static_cast<CBaddy*>(baddy->mNextItem))
	{
		if ((baddy->mType == 339 || baddy->mType == 344 || baddy->mType == 345)
				&& !baddy->field_1A4)
			baddy->field_1A4 = 300;
	}
}

// @Ok
// 0x806A19AC
void CSm2HeatTerminal::SetContainment(i32 on)
{
	if (this->mContained == on)
		return;
	this->mContained = on;
	this->SendPulse();
	SFX_Play(SOUND, 0x1000, on ? 2 : -2);
}

// @Ok
// 0x806A305C
void CSm2HeatTerminal::Input(void)
{
	SControl* pad = &G_SCONTROL[0];
	i32 hot = triggered(&pad->Triangle);
	i32 close = triggered(&pad->Square);
	i32 open = triggered(&pad->Circle);
	i32 leave = triggered(&pad->X);
	if (!hot && !close && !open && !leave)
	{
		this->mHeld = 0;
		return;
	}
	if (this->mHeld)
		return;
	this->mHeld = 1;
	if (hot)
	{
		Sm2_SetTemperature(Sm2_GetTemperature() + 500);
		SFX_Play(SOUND, 0x1000, 8);
	}
	else if (close || open)
		this->SetContainment(close);
	else
		this->Close();
}

// @Ok
// 0x806A2EE8, 0x806A31F4 and 0x806A1AC8
void CSm2HeatTerminal::Draw(void)
{
	drawWindow(&gHeatWindow, text(TEXT_HEAT), this->mOpen, 1);
	drawWindow(&gContainmentWindow, text(TEXT_CONTAINMENT), this->mOpen, 0);
	drawText(0x2D, 0xAF, text(TEXT_EXIT), 0x80, 0x80, 0x80, 0x100, 0);
	if (this->mOpen < 100)
		return;

	i32 x = gHeatWindow.x;
	i32 y = gHeatWindow.y;
	drawText(x + 0xF, y + 0xC3, text(TEXT_HEAT_HELP), 0xDC, 0xDC, 0xDC, 0xC0, 0xE8);
	static const char* const scale[] = { "24", "27", "29", "32", "35", "38", "41" };
	for (i32 i = 0; i < 7; i++)
		drawText(x + 0x14, y + 0xA7 - i * 0x14, scale[i], 100, 100, 100, 0xC0, 0);
	for (i32 i = 0; i < 6; i++)
		drawBox(Z_STRIPES, x + 0x14, y + 0x2D + i * 0x14, 0xDC, 0x14,
				0, static_cast<u8>((i & 1) * 0x10 + 0x10), 0);

	SAnimFrame* pictures = Spool_FindAnim(const_cast<char*>("terminal"), 1);
	if (pictures)
	{
		// three tubes that fill up
		i32 top = 0x6C - (Sm2_GetTemperature() - SM2_TEMPERATURE_NORMAL) * 0x6C
				/ (SM2_TEMPERATURE_MAX - SM2_TEMPERATURE_NORMAL);
		for (i32 i = 0; i < 3; i++)
		{
			drawPicture(Z_PICTURE, &pictures[0], x + 0x2D + i * 0x50, y + 0x28);
			for (i32 level = 0x70; level > top; level -= 4)
				drawPicture(Z_FRONT, &pictures[1], x + 0x36 + i * 0x50, y + level + 0x2C);
		}
		x = gContainmentWindow.x;
		y = gContainmentWindow.y;
		drawPicture(Z_FRONT, &pictures[2], x + 0x1E, y + 0x28);
		drawPicture(Z_FRONT, &pictures[2], x + 0x78, y + 0x28);
	}
	x = gContainmentWindow.x;
	y = gContainmentWindow.y;
	drawText(x + 0x38, y + 0x3A, GLYPH_SQUARE, 0,
			static_cast<u8>(this->mContained ? 0x20 : 0xFF), 0, 0xC0, 0x22);
	drawText(x + 0x92, y + 0x3A, GLYPH_CIRCLE,
			static_cast<u8>(this->mContained ? 0xFF : 0x20), 0, 0, 0xC0, 0x22);
}

// ------------------------------------------------------------------ the module

// @Ok
// 0x806A006C. The one of level 0x504 belongs to the lizard fight.
void Sm2_CreateTerminal(i32 node)
{
	Sm2_DeleteTerminal();
	switch (Trig_GetLevelId())
	{
		case 0x501:
			gTerminal = new CSm2GridTerminal(node);
			break;
		case 0x502:
			gTerminal = new CSm2HeatTerminal(node);
			break;
		default:
			Sm2_LogMissingObject(420);
			break;
	}
}

// @Ok
void Sm2_DeleteTerminal(void)
{
	delete gTerminal;
	gTerminal = 0;
	gActive = 0;
}

// @Ok
i32 Sm2_TerminalIsActive(void)
{
	return gTerminal && gActive;
}

// @Ok
void Sm2_SetTerminalActive(i32 active)
{
	gActive = active != 0;
}

// @Ok
void Sm2_UpdateTerminal(void)
{
	if (Sm2_TerminalIsActive())
		gTerminal->Update();
}

// @Bogus
i32 Sm2_TerminalHint(void)
{
	return Sm2_TerminalIsActive() ? gTerminal->Hint() : 0;
}

// @Ok
void Sm2_DisplayTerminal(void)
{
	if (Sm2_TerminalIsActive())
		gTerminal->Display();
}
