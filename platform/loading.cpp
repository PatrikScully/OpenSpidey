#include "loading.h"
#include "plat.h"
#include "language.h"
#include "../src/DXsound.h"
#include "../src/PCGfx.h"
#include "../src/db.h"
#include "../src/main.h"
#include "../src/mess.h"
#include "../src/pshell.h"
#include "../src/trig.h"
#include "../src/utils.h"

#include <cstdio>
#include <cstdlib>

const u32 STEP_MS = 33;         // while files are read
const u32 APPEAR_MS = 350;      // the web fades in
const u32 SHORTEST_MS = 900;    // a shorter web would only flash
const i32 QUICK_TICKS = 30;

static bool gLoading, gDrawing, gHavePicture;
static u32 gWebSince, gWebLast, gLoadSince, gLongestGap;
static i32 gPictures;

static bool tracing(void)
{
	static i32 on = -1;
	if (on < 0)
		on = getenv("SPIDEY_TRACE_LOADING") != 0;
	return on != 0;
}

static const char* word(void)
{
	const char* suffix = Lang_Suffix();
	switch (suffix && suffix[0] ? suffix[1] : 0)
	{
		case 'f': return "chargement";
		case 'g': return "laden";
		case 'i': return "caricamento";
		case 's': return "cargando";
		default: return "loading";
	}
}

// The word is drawn once with the font of the game. The game cannot draw
// while a level is loaded.
static void prepareText(void)
{
	static const char* drawn;
	static i32 drawnHeight;
	i32 width, height;
	Plat_GfxOutputSize(&width, &height);
	const char* text = word();
	if ((drawn == text && drawnHeight == height) || G_SCENE_RELATED)
		return;
	drawn = text;
	drawnHeight = height;

	Db_FlipClear();
	CalcPolyBufferEnd();
	u32 sky = G_DB_SKY_COLOR;
	G_DB_SKY_COLOR = 0;
	Db_UpdateSky();
	PCGfx_BeginScene(1, -1);
	PShell_DefaultText();
	Mess_DrawText(256, 120, text, 0, 0x1000);
	PCGfx_EndScene(0);
	Plat_LoadingKeepText();
	G_DB_SKY_COLOR = sky;
	Db_UpdateSky();
}

static void draw(f32 picture, bool web)
{
	u32 now = Plat_Ticks();
	f32 bright = 0.0f;
	if (web)
	{
		// goes on where it was when a level is loaded right after the fade
		if (!gWebSince || now - gWebLast > 400)
			gWebSince = now ? now : 1;
		gWebLast = now;
		bright = (now - gWebSince) / static_cast<f32>(APPEAR_MS);
		if (bright > 1.0f)
			bright = 1.0f;
	}
	gDrawing = true;
	Plat_LoadingDraw(picture, bright, now - gWebSince);
	DXPOLY_Flip();
	gDrawing = false;
	gPictures++;
}

void Loading_BeforeFlip(void)
{
	if (gDrawing)
		return;
	if (tracing() && gLoadSince)
	{
		printf("LOADING first picture of the game after ms=%u%s\n", Plat_Ticks() - gLoadSince, gLoading ? ", ends the loading" : "");
		gLoadSince = 0;
	}
	gLoading = false;
	if (!gPlatWideScene)
		gHavePicture = false;
	else if (!gLevelStatus)
	{
#ifndef __EMSCRIPTEN__
		Plat_LoadingKeepPicture();
#endif
		gHavePicture = true;
	}
}

void Loading_MovieStarts(void)
{
	if (tracing())
		printf("LOADING movie\n");
	gLoading = gHavePicture = false;
}

void Loading_FadeQuick(void)
{
	G_GAME_FADE = QUICK_TICKS;
	Loading_FadeOut(true);
}

void Loading_FadeOut(bool web)
{
	i32 all = G_GAME_FADE & 0xFFFF;
	if (!all)
		return;
	gLoading = false;
	u32 start = Plat_Ticks();
	gPictures = 0;
#ifdef __EMSCRIPTEN__
	// the last picture is still there, one copy is enough
	if (gHavePicture)
		Plat_LoadingKeepPicture();
#endif
	if (web)
		prepareText();
	Plat_LoadingUsePicture();
	bool have = gHavePicture;
	gHavePicture = false;
	for (;;)
	{
		i32 left = G_GAME_FADE;
		if (!left)
			break;
		// the upper half counts down first, the picture stays that long
		draw(have ? (left & 0xFFFF) / static_cast<f32>(all) : 0.0f, web);
	}
	draw(0.0f, web);
	if (tracing())
		printf("LOADING fade ms=%u pictures=%d\n", Plat_Ticks() - start, gPictures);
}

void Loading_Start(void)
{
	gLoadSince = Plat_Ticks();
	gPictures = 0;
	gLongestGap = 0;
	prepareText();
	draw(0.0f, true);
	gLoading = true;
}

void Loading_Step(void)
{
	if (!gLoading || G_SCENE_RELATED)
		return;
	u32 gap = Plat_Ticks() - gWebLast;
	if (gap < STEP_MS)
		return;
	if (gap > gLongestGap)
		gLongestGap = gap;
	draw(0.0f, true);
}

void Loading_End(void)
{
	if (!gLoading)
		return;
	u32 loaded = Plat_Ticks() - gLoadSince;
	while (Plat_Ticks() - gWebSince < SHORTEST_MS)
		draw(0.0f, true);
	gLoading = false;
	if (tracing())
		printf("LOADING level ms=%u shown=%u pictures=%d longest gap=%u\n", loaded,
			Plat_Ticks() - gLoadSince, gPictures, gLongestGap);
}
