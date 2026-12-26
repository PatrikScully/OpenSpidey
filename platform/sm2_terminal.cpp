#include "sm2_terminal.h"
#include "language.h"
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
#include "../src/ob.h"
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
const u32 SOUND_OVERRIDE = 0x82B1;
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
	TEXT_SELECT,
	TEXT_CHEMICAL,
	TEXT_VAT,
	TEXT_OVERRIDE = TEXT_VAT + 3,
	TEXT_LEAVE_MENU,
	TEXT_SCHEMATIC,
	TEXT_MENU,
	TEXT_MAP,
	TEXT_VATS,
	TEXT_LAB,
	TEXT_HEAT_HELP,
	TEXT_HEAT,
	TEXT_CONTAINMENT,
	TEXT_EXIT,
	TEXT_GRID,
	NUM_TEXTS
};
const u32 TEXT_POINTERS = 0x800A3D88;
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
	char* line = Sm2_KeyNamesInText(Lang_Text(words));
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
static void drawTexture(f32 z, i32 x, i32 y, i32 w, i32 h, const Texture* texture, i32 upsideDown)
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
	if (upsideDown)
	{
		f32 v = v0;
		v0 = v1;
		v1 = v;
	}
	const u32 white = 0xFF808080;
	PCGfx_UseTexture(texture->clut, DCGfx_BlendingMode_0);
	PCGfx_DrawQPoly2D(left, top, u0, v0, white, right, top, u1, v0, white,
			left, bottom, u0, v1, white, right, bottom, u1, v1, white, z);
}

// @Ok
void Sm2_DrawPicture(f32 z, i32 x, i32 y, i32 w, i32 h, const Texture* texture)
{
	drawTexture(z, x, y, w, h, texture, 0);
}

// @Ok
// 0x806A06F4
static void drawPicture(f32 z, const SAnimFrame* frame, i32 x, i32 y, i32 upsideDown = 0)
{
	if (frame && frame->pTexture)
		drawTexture(z, x, y, frame->Width, frame->Height, frame->pTexture, upsideDown);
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
	// flat boxes do not start the scene on their own
	PCGfx_BeginScene(1, -1);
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

// ------------------------------------------------------ the paddle duel, e5m1

// The what if mode has this instead of the laser grid. The player has the
// lower paddle, the computer the upper one. Enough points turn the grid off,
// and when the computer has them first the terminal closes.
class CSm2DuelTerminal : public CSm2Terminal
{
	public:
		CSm2DuelTerminal(i32 node);
		virtual i32 Hint(void) const;

	protected:
		virtual void Open(void);
		virtual void Input(void);
		virtual void Draw(void);

	private:
		void Serve(void);
		void MissedBall(void);
		void Bounce(i32 y, i32 paddleSpeed);
		void Move(i32 ticks);

		i32 mTime;
		i32 mReady;         // ticks until the ball moves
		i32 mScore;
		i32 mEnemyScore;
		i32 mPaddle;        // the middle of the paddles
		i32 mPaddleSpeed;
		i32 mEnemy;
		i32 mEnemySpeed;
		i32 mBallX;
		i32 mBallY;
		i32 mBallSpeedX;
		i32 mBallSpeedY;
};

static const SWindow gDuelWindow = { 0x14, 0x14, 0x1EC, 0xDC };
const i32 PADDLE_HALF = 0x19;
const i32 DUEL_READY = 0x5A;

// @Ok
// 0x806A1B2C
CSm2DuelTerminal::CSm2DuelTerminal(i32 node) : CSm2Terminal(node)
{
	this->mTime = G_TIMER_RELATED;
	this->mReady = DUEL_READY;
	this->mScore = 0;
	this->mEnemyScore = 0;
	this->Serve();
}

// @Ok
// The end of the wait in 0x806A1FBC
void CSm2DuelTerminal::Serve(void)
{
	this->mPaddle = 0x100;
	this->mPaddleSpeed = 0;
	this->mEnemy = 0x100;
	this->mEnemySpeed = 0;
	this->mBallX = 0x100;
	this->mBallY = 0x78;
	this->mBallSpeedX = Rnd(5) - 2;
	if (!this->mBallSpeedX)
		this->mBallSpeedX = 1;
	this->mBallSpeedY = 1;
}

// @Ok
// 0x806A1F90. The PS1 only clears the points, so a second visit went on with
// the old ball. Here it starts with a new one.
void CSm2DuelTerminal::Open(void)
{
	this->mScore = 0;
	this->mEnemyScore = 0;
	this->mReady = DUEL_READY;
	// the button that led here must not close it
	this->mHeld = 1;
	SFX_Play(SOUND, 0x1000, 8);
}

// @Ok
// 0x806A2684 and the sound after it
void CSm2DuelTerminal::MissedBall(void)
{
	this->mReady = DUEL_READY;
	SFX_Play(SOUND, 0x1000, 8);
	SFX_Play(SOUND, 0x1000, -0x10);
}

// @Ok
// A paddle hits the ball back and gives it some of its own speed.
void CSm2DuelTerminal::Bounce(i32 y, i32 paddleSpeed)
{
	this->mBallY = y;
	this->mBallSpeedY = -this->mBallSpeedY;
	i32 difference = paddleSpeed - this->mBallSpeedX;
	this->mBallSpeedX += difference > 0 ? 1 : difference < 0 ? -1 : 0;
	SFX_Play(SOUND, 0x1000, -8);
}

// @Ok
static i32 limit(i32 value, i32 low, i32 high)
{
	return value < low ? low : value > high ? high : value;
}

// @Ok
// 0x806A1FBC
void CSm2DuelTerminal::Move(i32 ticks)
{
	const SWindow* w = &gDuelWindow;
	this->mBallX += this->mBallSpeedX * ticks;
	this->mBallY += this->mBallSpeedY * ticks;
	if (this->mBallX < w->x || this->mBallX > w->right - 0xE)
	{
		this->mBallX = limit(this->mBallX, w->x, w->right - 0xE);
		this->mBallSpeedX = -this->mBallSpeedX;
		SFX_Play(SOUND, 0x1000, -8);
	}

	i32 middle = this->mBallX + 7;
	i32 bottom = w->bottom - 0x16;
	i32 top = w->y + 0x20;
	if (this->mBallY > bottom)
	{
		if (middle < this->mPaddle + PADDLE_HALF && middle > this->mPaddle - PADDLE_HALF)
			this->Bounce(bottom, this->mPaddleSpeed);
		else
		{
			this->mEnemyScore++;
			this->MissedBall();
		}
	}
	else if (this->mBallY < top)
	{
		if (middle < this->mEnemy + PADDLE_HALF && middle > this->mEnemy - PADDLE_HALF)
			this->Bounce(top, this->mEnemySpeed);
		else
		{
			this->mScore++;
			this->MissedBall();
		}
	}
	this->mBallSpeedX = limit(this->mBallSpeedX, -3, 3);

	i32 left = w->x + 0x1B;
	i32 right = w->right - 0x1B;
	this->mEnemySpeed = limit(this->mBallX - (this->mEnemy - 7), -2, 2);
	this->mEnemy = limit(this->mEnemy + this->mEnemySpeed * ticks, left, right);

	i32 paddle = this->mPaddle + this->mPaddleSpeed * ticks;
	this->mPaddle = limit(paddle, left, right);
	if (paddle != this->mPaddle)
		SFX_Play(SOUND, 0x1000, -4);
}

// @Bogus
i32 CSm2DuelTerminal::Hint(void) const
{
	if (this->mReady)
		return 0;
	// the paddle must still move when it hits the ball, that makes the ball
	// faster: wait beside the place where the ball comes down
	const SWindow* w = &gDuelWindow;
	i32 time = 0;
	i32 target = this->mBallX;
	i32 side = this->mBallSpeedX < 0 ? -1 : 1;
	if (this->mBallSpeedY > 0)
	{
		time = w->bottom - 0x16 - this->mBallY;
		target += this->mBallSpeedX * time;
		if (target < w->x)
		{
			target = 2 * w->x - target;
			side = 1;
		}
		else if (target > w->right - 0xE)
		{
			target = 2 * (w->right - 0xE) - target;
			side = -1;
		}
		if (time <= 12)
			return side > 0 ? 8 : 4;
		target -= side * 44;
	}
	i32 away = limit(target + 7, w->x + 0x1B, w->right - 0x1B) - this->mPaddle;
	return away > 12 ? 8 : away < -12 ? 4 : 0;
}

// @Ok
// 0x806A254C
void CSm2DuelTerminal::Input(void)
{
	SControl* pad = &G_SCONTROL[0];
	this->mPaddleSpeed = pad->Left.Pressed ? -4 : pad->Right.Pressed ? 4 : 0;
	i32 leave = triggered(&pad->X);
	if (!leave)
		this->mHeld = 0;
	i32 points = Utils_GetValueFromDifficultyLevel(1, 2, 4, 6);
	i32 won = this->mScore >= points;
	if (!won && this->mEnemyScore < points && (!leave || this->mHeld))
		return;
	if (won)
		this->SendPulse();
	this->Close();
	SFX_Play(SOUND, 0x1000, -8);
}

// @Ok
// 0x806A1FBC
void CSm2DuelTerminal::Draw(void)
{
	i32 ticks = G_TIMER_RELATED - this->mTime;
	this->mTime = G_TIMER_RELATED;
	// the clock also runs while nobody is at the terminal
	if (ticks > 6)
		ticks = 6;
	const SWindow* w = &gDuelWindow;
	// both names are from the code module, not texts of the main program
	drawWindow(w, "Paddle Duel", this->mOpen, 1);
	if (this->mOpen < 100)
		return;

	// the PS1 starts a new ball after a pause, here the game just stands still
	if (!G_POST_WATER_EFFECT)
	{
		if (!this->mReady)
			this->Move(ticks);
		else
		{
			this->mReady -= ticks;
			if (this->mReady <= 0)
			{
				this->mReady = 0;
				this->Serve();
				SFX_Play(SOUND, 0x1000, 4);
			}
		}
	}
	// the text would shine through the pause menu
	if (this->mReady && !gPausedMenu)
	{
		Mess_SetRGB(0x40, 100, 0x40, 0);
		Mess_SetRGBBottom(0x40, 100, 0x40);
		Mess_SetScale(0x180);
		Mess_SetTextJustify(0);
		Mess_DrawText(0x100, 0x78, "Ready", 0, 0x1000);
	}

	SAnimFrame* pictures = Spool_FindAnim(const_cast<char*>("terminal"), 1);
	if (pictures)
		drawPicture(Z_FRONT, &pictures[2], this->mBallX, this->mBallY);
	drawBox(Z_FRONT, this->mPaddle - PADDLE_HALF, w->bottom - 0xF, 2 * PADDLE_HALF, 10, 0, 100, 0);
	drawBox(Z_FRONT, this->mEnemy - PADDLE_HALF, w->y + 0x19, 2 * PADDLE_HALF, 10, 0, 100, 0);

	char number[2] = { static_cast<char>('0' + this->mScore), 0 };
	drawText(w->right - 0x1E, w->bottom - 10, number, 0x40, 100, 0x40, 0xFA, 0);
	number[0] = static_cast<char>('0' + this->mEnemyScore);
	drawText(w->right - 0x1E, w->y + 0x28, number, 0x40, 100, 0x40, 0xFA, 0);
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

// ---------------------------------------------------- the lab of Connors, e5m4

// The antidote against the Lizard. For every vat three sliders must stop at
// their marks. With one good vat and the containment override, leaving the
// menu starts the fight and brings the antidote. Without them a warning comes.
class CSm2VatTerminal : public CSm2Terminal
{
	public:
		CSm2VatTerminal(i32 node, i32 warning);
		virtual i32 Hint(void) const;

	protected:
		virtual void Open(void);
		virtual void Input(void);
		virtual void Draw(void);

	private:
		enum { VATS = 3, SLIDERS = 3, ENTRIES = 5, ENTRY_OVERRIDE = 3, ENTRY_EXIT = 4 };
		enum { VAT_UNTOUCHED, VAT_WRONG, VAT_GOOD };

		struct SSlider
		{
			i32 mMark;
			i32 mPos;
			i32 mStep;
			i32 mMoving;
		};

		void Choose(i32 entry);
		void InputVat(void);
		void DrawVats(const SAnimFrame* pictures) const;
		void DrawMap(const SAnimFrame* pictures) const;
		void DrawSliders(const SAnimFrame* pictures);
		i32 InMark(const SSlider* slider, i32 pos) const;

		i32 mWarning;
		i32 mVats[VATS];
		i32 mOverride;
		i32 mEntry;
		i32 mUpDown;
		i32 mVat;           // the vat in the schematic, -1 when it is closed
		i32 mVatClosing;
		i32 mVatOpen;       // percent
		SSlider mSliders[SLIDERS];
};

static const SWindow gMenuWindow = { 0x16, 0xF, 0xDC, 0x78 };
static const SWindow gMapWindow = { 0x16, 0x7D, 0xDC, 0xD2 };
static const SWindow gVatsWindow = { 0xE6, 0x9B, 0x1EA, 0xD2 };
static const SWindow gSchematicWindow = { 0xF5, 0xF, 0x1EA, 0x96 };
static const i32 gVatX[3] = { 0x14, 100, 0xB4 };
static const i32 gSliderX[3] = { 0x1E, 0x6E, 0xBE };
const i32 SLIDER_TOP = 0x16;

// @Ok
// 0x806A0E58
CSm2VatTerminal::CSm2VatTerminal(i32 node, i32 warning) : CSm2Terminal(node)
{
	this->mWarning = warning;
	for (i32 i = 0; i < VATS; i++)
		this->mVats[i] = VAT_UNTOUCHED;
	this->mOverride = 0;
	this->mEntry = 0;
	this->mUpDown = 0;
	this->mVat = -1;
	this->mVatClosing = 0;
	this->mVatOpen = 0;
	memset(this->mSliders, 0, sizeof(this->mSliders));
}

// @Ok
// Not in the PS1 code: the button that led here must not choose something.
void CSm2VatTerminal::Open(void)
{
	this->mHeld = 1;
}

// @Ok
// The test in 0x806A44C0
i32 CSm2VatTerminal::InMark(const SSlider* slider, i32 pos) const
{
	return pos <= slider->mMark + 0x12 && slider->mMark - 7 <= pos;
}

// @Bogus
i32 CSm2VatTerminal::Hint(void) const
{
	static const i32 buttons[SLIDERS] = { 0x40, 0x80, 0x20 };
	if (this->mOpen < 100 || this->mVatClosing)
		return 0;
	if (this->mVat >= 0)
	{
		for (i32 i = 0; i < SLIDERS; i++)
		{
			const SSlider* s = &this->mSliders[i];
			// the key may arrive some frames later
			if (s->mMoving)
				return this->InMark(s, s->mPos) && this->InMark(s, s->mPos + s->mStep * 4)
						? buttons[i] : 0;
		}
		return 0;
	}
	i32 want = 0;
	while (want < VATS && this->mVats[want] == VAT_GOOD)
		want++;
	if (want == VATS && this->mOverride)
		want = ENTRY_EXIT;
	if (this->mEntry != want)
		return this->mUpDown ? 0 : 2;
	return this->mHeld ? 0 : 0x10;
}

// @Ok
// 0x806A3744
void CSm2VatTerminal::Choose(i32 entry)
{
	if (entry == ENTRY_OVERRIDE)
	{
		this->mOverride = 1;
		SFX_Play(SOUND_OVERRIDE, 0x2000, 0);
	}
	else if (entry < VATS && this->mVats[entry] != VAT_GOOD)
	{
		static const i32 marks[SLIDERS] = { 0x2D, 0x50, 0x3C };
		for (i32 i = 0; i < SLIDERS; i++)
		{
			this->mSliders[i].mMark = marks[i];
			this->mSliders[i].mPos = Rnd(0x46) + 0x20;
			this->mSliders[i].mStep = Rnd(2) ? -1 : 1;
			this->mSliders[i].mMoving = 1;
		}
		this->mVat = entry;
		this->mVatOpen = 0;
		this->mVatClosing = 0;
	}
	else if (entry == ENTRY_EXIT)
	{
		// 0x806A14B0
		i32 good = 0;
		for (i32 i = 0; i < VATS; i++)
			good |= this->mVats[i] == VAT_GOOD;
		if (good && this->mOverride)
			this->SendPulse();
		else
			Trig_SendPulseToNode(this->mWarning);
		this->Close();
	}
}

// @Ok
// 0x806A44C0
void CSm2VatTerminal::InputVat(void)
{
	SControl* pad = &G_SCONTROL[0];
	const SButton* buttons[SLIDERS] = { &pad->Square, &pad->Triangle, &pad->Circle };
	i32 moving = 0;
	for (i32 i = 0; i < SLIDERS; i++)
	{
		if (triggered(buttons[i]) && this->mSliders[i].mMoving)
		{
			this->mSliders[i].mMoving = 0;
			SFX_Play(SOUND, 0x1000, i - 5);
		}
		moving |= this->mSliders[i].mMoving;
	}
	if (moving)
		return;

	i32 good = 1;
	for (i32 i = 0; i < SLIDERS; i++)
		good &= this->InMark(&this->mSliders[i], this->mSliders[i].mPos);
	if (good)
		Trig_SendSignalToLinks(Trig_GetLinksPointer(this->mNode));
	this->mVats[this->mVat] = good ? VAT_GOOD : VAT_WRONG;
	this->mVatClosing = 1;
}

// @Ok
// 0x806A3CEC
void CSm2VatTerminal::Input(void)
{
	if (this->mVat >= 0 && !this->mVatClosing)
	{
		this->InputVat();
		return;
	}
	SControl* pad = &G_SCONTROL[0];
	i32 step = pad->Up.Pressed ? -1 : pad->Down.Pressed ? 1 : 0;
	if (step && !this->mUpDown)
	{
		this->mEntry = (this->mEntry + step + ENTRIES) % ENTRIES;
		SFX_Play(SOUND, 0x2000, 0);
	}
	this->mUpDown = step;
	if (!triggered(&pad->X))
		this->mHeld = 0;
	else if (!this->mHeld)
	{
		this->mHeld = 1;
		SFX_Play(SOUND, 0x1000, -8);
		this->Choose(this->mEntry);
	}
}

// @Ok
// 0x806A3374: grey, red for a wrong and green for a good mixture
void CSm2VatTerminal::DrawVats(const SAnimFrame* pictures) const
{
	static const char* const names[VATS] = { "A", "B", "C" };
	for (i32 i = 0; i < VATS; i++)
	{
		if (pictures)
			drawPicture(Z_PICTURE, &pictures[3], gVatsWindow.x + gVatX[i], gVatsWindow.y + 0x16);
		u8 r = this->mVats[i] == VAT_UNTOUCHED ? 0x80 : this->mVats[i] == VAT_WRONG ? 0xFF : 0;
		u8 g = this->mVats[i] == VAT_UNTOUCHED ? 0x80 : this->mVats[i] == VAT_GOOD ? 0xFF : 0;
		u8 b = this->mVats[i] == VAT_UNTOUCHED ? 0x80 : 0;
		drawText(gVatsWindow.x + gVatX[i] + 0x10, gVatsWindow.y + 0x26, names[i], r, g, b, 0xC0, 0);
	}
}

// @Ok
// 0x806A3F1C: the doors of the laboratory, one stays closed
void CSm2VatTerminal::DrawMap(const SAnimFrame* pictures) const
{
	static const i32 doors[4][2] = { { 0x4C, 0x31 }, { 0x4C, 0x25 }, { 0x6C, 0x25 }, { 0x6C, 0x31 } };
	if (pictures)
		drawPicture(Z_PICTURE, &pictures[4], gMapWindow.x + 6, gMapWindow.y + 0x15);
	for (i32 i = 0; i < 4; i++)
	{
		i32 open = this->mOverride && i < 3;
		drawBox(Z_FRONT, gMapWindow.x + doors[i][0], gMapWindow.y + doors[i][1], 10, 5,
				open ? 0 : 0xFF, open ? 0xFF : 0, 0);
	}
}

// @Ok
// 0x806A426C, it also moves them
void CSm2VatTerminal::DrawSliders(const SAnimFrame* pictures)
{
	static const char* const names[SLIDERS] = { GLYPH_SQUARE, GLYPH_TRIANGLE, GLYPH_CIRCLE };
	for (i32 i = 0; i < SLIDERS; i++)
	{
		SSlider* s = &this->mSliders[i];
		if (s->mMoving && !G_POST_WATER_EFFECT)
		{
			s->mPos += s->mStep;
			i32 low = SLIDER_TOP + 10;
			i32 high = SLIDER_TOP + 0x46;
			if (s->mPos < low || s->mPos > high)
			{
				s->mPos = s->mPos < low ? low : high;
				s->mStep = -s->mStep;
			}
		}
		i32 x = gSchematicWindow.x + gSliderX[i];
		i32 y = gSchematicWindow.y;
		if (pictures)
		{
			drawPicture(Z_STRIPES, &pictures[0], x - 10, y + SLIDER_TOP, 1);
			drawPicture(Z_STRIPES, &pictures[0], x - 10, y + SLIDER_TOP + 0x30);
			drawPicture(Z_PICTURE, &pictures[1], x, y + s->mMark);
			drawPicture(Z_FRONT, &pictures[2], x, y + s->mPos);
		}
		// the names would shine through the pause menu
		if (!gPausedMenu)
			drawText(x + 5, y + 0x82, names[i], 0xDC, 0xDC, 0, 0xFF, 0x28);
	}
}

// @Ok
// 0x806A0A9C, 0x806A3654 and 0x806A13C4
void CSm2VatTerminal::Draw(void)
{
	drawText(0x16, 0xDE, text(TEXT_LAB), 0x80, 0x80, 0x80, 0xC0, 0);
	// a name from the code module, not a text of the main program
	drawText(0x17C, 0xDE, "Dr. Connors", 0x80, 0x80, 0x80, 0xC0, 0);

	i32 inMenu = this->mVat < 0 || this->mVatClosing;
	drawWindow(&gMenuWindow, text(TEXT_MENU), this->mOpen, inMenu);
	drawWindow(&gMapWindow, text(TEXT_MAP), this->mOpen, 0);
	drawWindow(&gVatsWindow, text(TEXT_VATS), this->mOpen, 0);
	if (this->mOpen < 100)
		return;

	const SAnimFrame* pictures = Spool_FindAnim(const_cast<char*>("terminal"), 1);
	drawBox(Z_STRIPES, gMenuWindow.x + 2, gMenuWindow.y + 0x23,
			gMenuWindow.right - gMenuWindow.x - 4, gMenuWindow.bottom - gMenuWindow.y - 0x25, 0, 0x32, 0);
	drawText(gMenuWindow.x + 5, gMenuWindow.y + 0x1E, text(TEXT_SELECT), 0xDC, 0xDC, 0xDC, 0xC0, 0xB8);
	drawText(gMenuWindow.x + 5, gMenuWindow.y + 0x2F, text(TEXT_CHEMICAL), 0, 0x5A, 0x7D, 0xC0, 0xBC);
	static const i32 places[ENTRIES][2] = { { 0x14, 0x39 }, { 0x14, 0x43 }, { 0x14, 0x4D }, { 5, 0x57 }, { 5, 100 } };
	for (i32 i = 0; i < ENTRIES; i++)
	{
		u8 r = 0;
		u8 g = i == ENTRY_EXIT ? 0xAF : 0x5A;
		u8 b = i == ENTRY_EXIT ? 0 : 0x7D;
		if (i == this->mEntry)
			r = g = b = 0xFF;
		drawText(gMenuWindow.x + places[i][0], gMenuWindow.y + places[i][1], text(TEXT_VAT + i),
				r, g, b, i == ENTRY_EXIT ? 0xFF : 0xC0, 0xBC);
	}
	this->DrawMap(pictures);
	this->DrawVats(pictures);

	if (this->mVat < 0)
		return;
	this->mVatOpen += this->mVatClosing ? -OPEN_STEP : OPEN_STEP;
	if (this->mVatOpen > 100)
		this->mVatOpen = 100;
	if (this->mVatOpen <= 0)
	{
		this->mVat = -1;
		this->mVatClosing = 0;
		return;
	}
	drawWindow(&gSchematicWindow, text(TEXT_SCHEMATIC), this->mVatOpen, !this->mVatClosing);
	if (this->mVatOpen == 100)
		this->DrawSliders(pictures);
}

// ------------------------------------------------------------------ the module

// @Ok
// 0x806A006C
void Sm2_CreateTerminal(const i16* pData, i32 node)
{
	Sm2_DeleteTerminal();
	switch (Trig_GetLevelId())
	{
		case 0x501:
			if (gWhatIf)
				gTerminal = new CSm2DuelTerminal(node);
			else
				gTerminal = new CSm2GridTerminal(node);
			break;
		case 0x502:
			gTerminal = new CSm2HeatTerminal(node);
			break;
		case 0x504:
			// the word after the place and the angles is the node of the warning
			gTerminal = new CSm2VatTerminal(node, pData[9]);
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
