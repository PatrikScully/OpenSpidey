// SDL3 + OpenGL backend for the standalone build.
//
// Rendering: the game hands us pre-transformed screen space triangle fans
// (D3D7 TL vertices: x, y in pixels, z in 0..1, rhw, ARGB, u, v). That maps
// onto fixed function GL with an orthographic projection one to one, so this
// uses immediate mode GL 1.x, the simplest thing that can possibly work.
// Input: SDL keyboard state translated to DirectInput DIK codes, relative
// mouse, first gamepad. Sound: a small software mixer feeding one SDL audio
// stream (volume/pan in DirectSound hundredths of dB, frequency changes by
// linear resampling), which is exactly the DirectSound buffer/duplicate
// model DXsound.cpp expects.
//
// Needs libsdl3-dev:i386 and libgl-dev:i386 (32 bit build).

#include "../plat.h"
#include "../game_id.h"
#include "../interp.h"
#include "../sm2_player.h"
#include "audio_settings.h"
#include "effects.h"
#include "shiny.h"
#include "../../src/DXsound.h"   // SDXPolyField
#include "../../src/PCInput.h"
#include "../../src/spidey.h"
#include "../../src/camera.h"
#include "../../src/ps2m3d.h"
#include "../../src/front.h"
#include "../../src/utils.h"
#include "../../src/ps2gamefmv.h"
#include "../../src/trig.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>

// Debugging aids, read once in Plat_GfxInit:
//   SPIDEY_NOCULL=1     no back face culling
//   SPIDEY_NODEPTH=1    depth test always off
//   SPIDEY_GLDEBUG=ms   from that many ms after start, log the GL state and
//                       vertices of the first 60 fans after each of the next
//                       4 clears to stderr
static i32 gDbgNoDepth = 0;
static i32 gDbgLogFrom = -1;
static i32 gDbgClears = 0;
static i32 gDbgSinceClear = 0;
#include <pthread.h>
#include <unistd.h>

// ---------------------------------------------------------------- window

static SDL_Window* gWindow;
static bool gShowFps;	// F3
static SDL_GLContext gGL;
// Zero means the current context has no anisotropic filtering support.
static GLfloat gTextureAnisotropy;
typedef void (APIENTRY *GenerateMipmapProc)(GLenum);
static GenerateMipmapProc gGenerateMipmap;
typedef void (APIENTRY *ClientActiveTextureProc)(GLenum);
static ClientActiveTextureProc gClientActiveTexture;
// what the game asked for. Smoke is drawn without the depth test, gDepthTestSet
// is what OpenGL has now.
static bool gDepthTest = true, gDepthTestSet = true, gDepthWrite = true, gBlend;
static i32 gWidth = 640, gHeight = 480;
static i32 gViewportX, gViewportY, gViewportWidth = 640, gViewportHeight = 480;
static i32 gQuit;

// Levels show more of the world on a wide screen. Everything flat (panel,
// text, menus) stays in the middle 640x480.
i32 gPlatWideScene;
i32 gPlatWideMenu;
f32 gPlatWideScale = 1.0f;
i32 gPlatPolyMark;
SPlatSmooth gPlatSmooth;
f32 gPlatPolyNearScale = 1.0f;
static i32 gDrawMark;
// extra game pixels on each side of the 640x480 picture
static f32 gWideMargin;

// @Bogus
static i32 VideoSetting(const char* name, i32 fallback, i32 minimum, i32 maximum)
{
	const char* setting = getenv(name);
	if (!setting || !*setting)
		return fallback;
	char* end = 0;
	long value = strtol(setting, &end, 10);
	if (*end || value < minimum || value > maximum)
		return fallback;
	return (i32)value;
}

// set when the window loses the focus, used to open the pause menu. The
// value is the number of tries left
static i32 gPauseForFocus;
static u32 gPauseKeyUntil;

static SDL_Gamepad* gPad;
static bool gPadInUse;	// and not the keyboard or the mouse, for the texts
static i32 gPadChecked;
// set by Alt+Enter so that the Enter does not reach the game
static i32 gSwallowEnter;
// zero when the game started fullscreen and never had a window yet
static i32 gHadWindow;

static void stepScriptedPad(void);
static void UpdateViewport(void);

// Alt+Enter. Fullscreen is borderless, at the desktop resolution.
// @Bogus
static void ToggleFullscreen(void)
{
	bool full = (SDL_GetWindowFlags(gWindow) & SDL_WINDOW_FULLSCREEN) != 0;
	if (!full)
		SDL_SetWindowFullscreenMode(gWindow, 0);
	if (!SDL_SetWindowFullscreen(gWindow, !full))
	{
		printf("Plat(sdl3): fullscreen toggle failed: %s\n", SDL_GetError());
		return;
	}
	SDL_SyncWindow(gWindow);
	if (full && !gHadWindow)
	{
		// else the window keeps the size of the whole screen
		i32 scale = VideoSetting("SPIDEY_SCALE", 2, 1, 8);
		i32 width = gWidth * scale, height = gHeight * scale;
		SDL_Rect usable;
		if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(gWindow), &usable))
		{
			while (scale > 1 && (width > usable.w || height > usable.h))
			{
				scale--;
				width = gWidth * scale;
				height = gHeight * scale;
			}
		}
		SDL_SetWindowSize(gWindow, width, height);
		SDL_SetWindowPosition(gWindow, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
		SDL_SyncWindow(gWindow);
		gHadWindow = 1;
	}
	UpdateViewport();
}

// @Bogus
static void UpdateViewport(void)
{
	i32 width = 0, height = 0;
	if (!gWindow || !SDL_GetWindowSizeInPixels(gWindow, &width, &height) || width <= 0 || height <= 0)
		return;
	gViewportWidth = width;
	gViewportHeight = height;
	// SPIDEY_WIDESCREEN=0 keeps the original 4:3 picture. Effects are only
	// drawn up to 320 pixels outside of it, so stop at 21:9.
	static i32 widescreen = VideoSetting("SPIDEY_WIDESCREEN", 1, 0, 1);
	f64 shownWidth = gWidth;
	if (widescreen && (gPlatWideScene || gPlatWideMenu))
	{
		shownWidth = (f64)width / height * gHeight;
		if (shownWidth < gWidth) shownWidth = gWidth;
		if (shownWidth > gHeight * 64.0 / 27.0) shownWidth = gHeight * 64.0 / 27.0;
	}
	gWideMargin = (f32)((shownWidth - gWidth) * 0.5);
	gPlatWideScale = (f32)(shownWidth / gWidth);
	if ((f64)width / height > shownWidth / gHeight)
		gViewportWidth = (i32)(height * shownWidth / gHeight + 0.5);
	else
		gViewportHeight = (i32)(width * gHeight / shownWidth + 0.5);
	if (gViewportWidth < 1) gViewportWidth = 1;
	if (gViewportHeight < 1) gViewportHeight = 1;
	gViewportX = (width - gViewportWidth) / 2;
	gViewportY = (height - gViewportHeight) / 2;
	glViewport(gViewportX, gViewportY, gViewportWidth, gViewportHeight);
	Effects_SetViewport(gViewportX, gViewportY, gViewportWidth, gViewportHeight);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	// D3D7 TL vertices address pixel centres, GL addresses pixel corners:
	// the half pixel shift keeps textured 2D quads crisp.
	glOrtho(-0.5 - gWideMargin, gWidth - 0.5 + gWideMargin, gHeight - 0.5, -0.5, 0.0, 1.0);
	glMatrixMode(GL_MODELVIEW);
}

static void attachScriptedPad(void);

// @Bogus
i32 Plat_Init(i32 width, i32 height, i32 fullscreen)
{
	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD))
	{
		printf("Plat(sdl3): SDL_Init failed: %s\n", SDL_GetError());
		return 0;
	}

	gWidth = width;
	gHeight = height;
	gQuit = 0;
	attachScriptedPad();

	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

	SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
	i32 scale = fullscreen ? 1 : VideoSetting("SPIDEY_SCALE", 2, 1, 8);
	i32 outputWidth = VideoSetting("SPIDEY_WIDTH", width * scale, 320, 7680);
	i32 outputHeight = VideoSetting("SPIDEY_HEIGHT", height * scale, 240, 4320);
	const char* windowMode = getenv("SPIDEY_WINDOW_MODE");
	i32 requestedMode = fullscreen ? 1 : 0;
	if (windowMode)
	{
		if (!strcmp(windowMode, "windowed")) requestedMode = 0;
		else if (!strcmp(windowMode, "borderless")) requestedMode = 1;
		else if (!strcmp(windowMode, "fullscreen")) requestedMode = 2;
	}
	// Let SDL choose the desktop size, including its pixel density.
	i32 windowWidth = outputWidth, windowHeight = outputHeight;
	if (requestedMode == 1)
	{
		flags |= SDL_WINDOW_FULLSCREEN;
		const SDL_DisplayMode* desktop = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
		windowWidth = desktop ? desktop->w : width;
		windowHeight = desktop ? desktop->h : height;
	}

	// SPIDEY_MSAA sets the requested samples; 0 disables antialiasing.
	i32 samples = VideoSetting("SPIDEY_MSAA", 4, 0, 16);

	for (;;)
	{
		bool attributes = SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, samples > 0 ? 1 : 0)
			&& SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, samples);
		gWindow = attributes ? SDL_CreateWindow("OpenSpidey", windowWidth, windowHeight, flags) : 0;
		gGL = gWindow ? SDL_GL_CreateContext(gWindow) : 0;
		if (gGL)
			break;

		printf("Plat(sdl3): OpenGL initialization failed with %d samples: %s\n", samples, SDL_GetError());
		if (gWindow)
			SDL_DestroyWindow(gWindow);
		gWindow = 0;
		if (!samples)
		{
			SDL_Quit();
			return 0;
		}
		samples = 0;
	}
	if (!requestedMode)
	{
		f32 density = SDL_GetWindowPixelDensity(gWindow);
		if (density > 0.0f && density != 1.0f)
		{
			SDL_SetWindowSize(gWindow, (i32)(outputWidth / density), (i32)(outputHeight / density));
			SDL_SyncWindow(gWindow);
		}
	}
	if (requestedMode)
	{
		SDL_DisplayMode mode;
		if (requestedMode == 2)
		{
			if (!SDL_GetClosestFullscreenDisplayMode(SDL_GetDisplayForWindow(gWindow),
				outputWidth, outputHeight, 0.0f, true, &mode)
				|| mode.w != outputWidth || mode.h != outputHeight
				|| !SDL_SetWindowFullscreenMode(gWindow, &mode))
			{
				printf("Plat(sdl3): fullscreen mode %dx%d unavailable, using borderless\n", outputWidth, outputHeight);
				requestedMode = 1;
			}
		}
		if (requestedMode == 1)
			SDL_SetWindowFullscreenMode(gWindow, 0);
		if (!SDL_SetWindowFullscreen(gWindow, true))
			printf("Plat(sdl3): fullscreen failed, using windowed: %s\n", SDL_GetError());
		SDL_SyncWindow(gWindow);
		// Some desktops only pretend to change the mode and return an odd size.
		i32 realWidth = 0, realHeight = 0;
		if (requestedMode == 2 && SDL_GetWindowSizeInPixels(gWindow, &realWidth, &realHeight)
			&& (realWidth != outputWidth || realHeight != outputHeight))
		{
			printf("Plat(sdl3): fullscreen gave %dx%d instead of %dx%d, using borderless\n",
				realWidth, realHeight, outputWidth, outputHeight);
			SDL_SetWindowFullscreenMode(gWindow, 0);
			SDL_SyncWindow(gWindow);
		}
	}
	gHadWindow = !requestedMode;
	SDL_GL_MakeCurrent(gWindow, gGL);
	// GLX updates resized drawables at the first swap.
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	SDL_GL_SwapWindow(gWindow);
	i32 vsync = VideoSetting("SPIDEY_VSYNC", 1, 0, 1);
	if (!SDL_GL_SetSwapInterval(vsync))
		printf("Plat(sdl3): requested vsync %d unavailable: %s\n", vsync, SDL_GetError());

	GLint sampleBuffers = 0, actualSamples = 0;
	glGetIntegerv(GL_SAMPLE_BUFFERS, &sampleBuffers);
	glGetIntegerv(GL_SAMPLES, &actualSamples);
	if (sampleBuffers && actualSamples > 1)
		glEnable(GL_MULTISAMPLE);
	else
		glDisable(GL_MULTISAMPLE);

	printf("Plat(sdl3): %dx%d, GL %s / %s, MSAA %d\n", width, height,
			(const char*)glGetString(GL_VERSION), (const char*)glGetString(GL_RENDERER),
			sampleBuffers ? actualSamples : 0);
	i32 drawableWidth = 0, drawableHeight = 0, actualVsync = 0;
	SDL_GetWindowSizeInPixels(gWindow, &drawableWidth, &drawableHeight);
	SDL_GL_GetSwapInterval(&actualVsync);
	const char* actualMode = (SDL_GetWindowFlags(gWindow) & SDL_WINDOW_FULLSCREEN)
		? (SDL_GetWindowFullscreenMode(gWindow) ? "fullscreen" : "borderless") : "windowed";
	printf("Plat(sdl3): output %dx%d, %s, vsync %d\n", drawableWidth, drawableHeight, actualMode, actualVsync);
	printf("Plat(sdl3): video driver %s, pixel density %.2f\n",
		SDL_GetCurrentVideoDriver(), SDL_GetWindowPixelDensity(gWindow));

	gTextureAnisotropy = 0.0f;
	i32 major = 0, minor = 0;
	sscanf((const char*)glGetString(GL_VERSION), "%d.%d", &major, &minor);
	if (major > 4 || (major == 4 && minor >= 6)
		|| SDL_GL_ExtensionSupported("GL_ARB_texture_filter_anisotropic")
		|| SDL_GL_ExtensionSupported("GL_EXT_texture_filter_anisotropic"))
	{
		GLfloat maximum = 1.0f;
		glGetFloatv(0x84FF, &maximum); // GL_MAX_TEXTURE_MAX_ANISOTROPY
		const char* setting = getenv("SPIDEY_ANISOTROPY");
		GLfloat requested = setting ? (GLfloat)strtod(setting, 0) : 8.0f;
		if (!(requested >= 1.0f))
			requested = 1.0f;
		if (requested > maximum)
			requested = maximum;
		gTextureAnisotropy = requested;
	}
	printf("Plat(sdl3): texture anisotropy %.1fx%s\n", gTextureAnisotropy ? gTextureAnisotropy : 1.0f,
		gTextureAnisotropy ? "" : " (unsupported)");
	gGenerateMipmap = 0;
	const char* mipmaps = getenv("SPIDEY_MIPMAPS");
	if (!mipmaps || atoi(mipmaps))
	{
		if (major >= 3 || SDL_GL_ExtensionSupported("GL_ARB_framebuffer_object"))
			gGenerateMipmap = (GenerateMipmapProc)SDL_GL_GetProcAddress("glGenerateMipmap");
		else if (SDL_GL_ExtensionSupported("GL_EXT_framebuffer_object"))
			gGenerateMipmap = (GenerateMipmapProc)SDL_GL_GetProcAddress("glGenerateMipmapEXT");
	}
	printf("Plat(sdl3): repeating world mipmaps %s\n", gGenerateMipmap ? "enabled" : "off");

	Effects_Init(major);

	UpdateViewport();
	glLoadIdentity();
	// glOrtho's near..far is along -z in eye space; the game's z (0 near ..
	// 1 far) is positive, so mirror it. Screen winding is unaffected.
	glScalef(1.0f, 1.0f, -1.0f);

	glDisable(GL_LIGHTING);
	glDisable(GL_DITHER);
	glShadeModel(GL_SMOOTH);
	glEnable(GL_TEXTURE_2D);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glDepthFunc(GL_LEQUAL);
	glEnable(GL_DEPTH_TEST);
	// D3D7 does not clip pretransformed (XYZRHW) vertices on z, it clamps
	// the depth. GL would drop every triangle that reaches past the far
	// plane, so clamp instead of clip.
#ifdef GL_DEPTH_CLAMP
	glEnable(GL_DEPTH_CLAMP);
#else
	glEnable(0x864F);
#endif
	// D3D7 CULL_CCW keeps polygons that are clockwise on a y-down screen.
	// After the ortho y flip those are clockwise in GL window space too, so
	// clockwise is the front face here.
	glFrontFace(getenv("SPIDEY_FRONTCCW") ? GL_CCW : GL_CW);   // SPIDEY_FRONTCCW=1: test the other winding
	glCullFace(GL_BACK);
	glEnable(GL_CULL_FACE);
	if (getenv("SPIDEY_NOCULL"))   // debugging aid
		glDisable(GL_CULL_FACE);
	gDbgNoDepth = getenv("SPIDEY_NODEPTH") ? 1 : 0;
	if (gDbgNoDepth)
		glDisable(GL_DEPTH_TEST);
	gDepthTest = gDepthTestSet = !gDbgNoDepth;
	gClientActiveTexture = (ClientActiveTextureProc)SDL_GL_GetProcAddress("glClientActiveTexture");
	gDbgLogFrom = getenv("SPIDEY_GLDEBUG") ? atoi(getenv("SPIDEY_GLDEBUG")) : -1;
	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GEQUAL, 8.0f / 255.0f);   // ALPHAREF 8 / GREATEREQUAL, ALPHATESTENABLE is off by
	glDisable(GL_ALPHA_TEST);                 // default in DXPOLY_Init, matched below

	SDL_SetWindowRelativeMouseMode(gWindow, true);
	return 1;
}

void Plat_Shutdown(void)
{
	Plat_MusicStop();
	Plat_MovieStop();
	if (gGL)
		SDL_GL_DestroyContext(gGL);
	if (gWindow)
		SDL_DestroyWindow(gWindow);
	gGL = 0;
	gWindow = 0;
	SDL_Quit();
}

// @Bogus
i32 Plat_Yield(void)
{
	SDL_Event e;
	while (SDL_PollEvent(&e))
	{
		if (e.type == SDL_EVENT_QUIT)
			gQuit = 1;
		if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_F12)
			gQuit = 1;
		if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.scancode == SDL_SCANCODE_F1)
			SDL_SetWindowRelativeMouseMode(gWindow, !SDL_GetWindowRelativeMouseMode(gWindow));
		if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.scancode == SDL_SCANCODE_F3)
			gShowFps = !gShowFps;
		if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && (e.key.mod & SDL_KMOD_ALT) &&
			(e.key.scancode == SDL_SCANCODE_RETURN || e.key.scancode == SDL_SCANCODE_KP_ENTER))
		{
			gSwallowEnter = 1;
			ToggleFullscreen();
		}
		// a pad plugged in or out, do not wait for the next rescan
		if (e.type == SDL_EVENT_GAMEPAD_REMOVED && gPad && e.gdevice.which == SDL_GetGamepadID(gPad))
		{
			SDL_CloseGamepad(gPad);
			gPad = 0;
			gPadInUse = false;
			gPadChecked = 0;
		}
		if (e.type == SDL_EVENT_GAMEPAD_ADDED)
			gPadChecked = 0;
		if (e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)
			UpdateViewport();
		if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST || e.type == SDL_EVENT_WINDOW_MINIMIZED)
			gPauseForFocus = 5 * VideoSetting("SPIDEY_PAUSE_ON_FOCUS_LOSS", 1, 0, 1);
		if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED)
			gPauseForFocus = 0;
	}
	stepScriptedPad();
	return !gQuit;
}

u32 Plat_Ticks(void)
{
	return (u32)SDL_GetTicks();
}

void Plat_Sleep(u32 ms)
{
	SDL_Delay(ms);
}

// ----------------------------------------------------------------- timer

struct STimer
{
	pthread_t thread;
	u32 periodUs;
	PlatTimerFn fn;
	void* user;
	volatile i32 stop;
};

static STimer gTimers[4];

static void* timerThread(void* arg)
{
	STimer* t = (STimer*)arg;
	// Wait for fixed times. Waiting for a fixed length adds the length of the
	// call every time, and the game clock falls behind the display.
	Uint64 next = SDL_GetTicksNS();
	while (!t->stop)
	{
		next += SDL_US_TO_NS((Uint64)t->periodUs);
		Uint64 now = SDL_GetTicksNS();
		if (now < next)
			SDL_DelayNS(next - now);
		else if (now - next > SDL_MS_TO_NS(200))
			next = now;		// the computer was asleep or stopped
		if (!t->stop)
			t->fn(t->user);
	}
	return 0;
}

u32 Plat_TimerStart(u32 periodUs, PlatTimerFn fn, void* user)
{
	for (i32 i = 0; i < 4; i++)
	{
		if (!gTimers[i].fn)
		{
			gTimers[i].periodUs = periodUs ? periodUs : 1000;
			gTimers[i].fn = fn;
			gTimers[i].user = user;
			gTimers[i].stop = 0;
			pthread_create(&gTimers[i].thread, 0, timerThread, &gTimers[i]);
			return i + 1;
		}
	}
	return 0;
}

void Plat_TimerStop(u32 handle)
{
	if (handle < 1 || handle > 4 || !gTimers[handle - 1].fn)
		return;
	STimer* t = &gTimers[handle - 1];
	t->stop = 1;
	pthread_join(t->thread, 0);
	t->fn = 0;
}

// -------------------------------------------------------------- graphics

struct PlatTexture
{
	GLuint id;
	i32 width, height;
	PlatTexFormat format;
	i32 filter;     // last applied, -1 = none
	i32 wrapU, wrapV;
	GLfloat anisotropy;
	bool mipmapsReady;
	bool holes;     // fences and leaves
	f32 light[3];   // average color times alpha
	f32 shine;
};

static PlatTexture* gBoundTex;

// Polys with the same settings are collected and drawn with one call. The order
// stays the same. Everything that changes a setting draws the waiting ones first.
struct SBatchVertex
{
	f32 x, y, z;
	u8 color[4];
	f32 tex[4];
	f32 at[4];			// smooth light only
	f32 corner[3][4];	// smooth light of a quad only
};
static SBatchVertex gBatch[12288];
static i32 gBatchCount;
static i32 gBatchSmooth;	// what the vertices of this batch carry

static void texCoords(i32 unit, const f32* data)
{
	if (gClientActiveTexture)
		gClientActiveTexture(GL_TEXTURE0 + unit);
	glEnableClientState(GL_TEXTURE_COORD_ARRAY);
	glTexCoordPointer(4, GL_FLOAT, sizeof(SBatchVertex), data);
}

void Plat_GfxFlushPolys(void)
{
	if (!gBatchCount)
		return;
	i32 count = gBatchCount;
	gBatchCount = 0;
	glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
	glEnableClientState(GL_VERTEX_ARRAY);
	glVertexPointer(3, GL_FLOAT, sizeof(SBatchVertex), &gBatch[0].x);
	glEnableClientState(GL_COLOR_ARRAY);
	glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(SBatchVertex), gBatch[0].color);
	if (gBatchSmooth != PLAT_SMOOTH_NONE)
		texCoords(1, gBatch[0].at);
	for (i32 i = 0; gBatchSmooth == PLAT_SMOOTH_QUAD && i < 3; i++)
		texCoords(2 + i, gBatch[0].corner[i]);
	texCoords(0, gBatch[0].tex);
	glDrawArrays(GL_TRIANGLES, 0, count);
	glPopClientAttrib();
}
static i32 gFilter = 1;
static u32 gAddrU = 3, gAddrV = 3;
static i32 gTexAlphaModulate = 1;

PlatTexture* Plat_TexCreate(i32 width, i32 height, PlatTexFormat format)
{
	PlatTexture* t = new PlatTexture;
	memset(t, 0, sizeof(*t));
	t->width = width;
	t->height = height;
	t->format = format;
	t->filter = -1;
	t->wrapU = t->wrapV = -1;
	glGenTextures(1, &t->id);
	return t;
}

// @Bogus
static void measureTexture(PlatTexture* t, const void* pixels, i32 pitch)
{
	f32 sum[3] = { 0.0f, 0.0f, 0.0f };
	i32 holes = 0;
	for (i32 y = 0; y < t->height; y++)
	{
		const u8* row = (const u8*)pixels + y * pitch;
		for (i32 x = 0; x < t->width; x++)
		{
			u32 p = t->format == PLAT_TEX_ARGB8888 ? ((const u32*)row)[x] : ((const u16*)row)[x];
			f32 a = 1.0f, r, g, b;
			switch (t->format)
			{
				case PLAT_TEX_RGB565:
					r = (p >> 11) / 31.0f; g = ((p >> 5) & 0x3F) / 63.0f; b = (p & 0x1F) / 31.0f; break;
				case PLAT_TEX_ARGB1555:
					a = (f32)(p >> 15); r = ((p >> 10) & 0x1F) / 31.0f; g = ((p >> 5) & 0x1F) / 31.0f; b = (p & 0x1F) / 31.0f; break;
				case PLAT_TEX_ARGB4444:
					a = (p >> 12) / 15.0f; r = ((p >> 8) & 0xF) / 15.0f; g = ((p >> 4) & 0xF) / 15.0f; b = (p & 0xF) / 15.0f; break;
				default:
					a = (p >> 24) / 255.0f; r = ((p >> 16) & 0xFF) / 255.0f; g = ((p >> 8) & 0xFF) / 255.0f; b = (p & 0xFF) / 255.0f; break;
			}
			sum[0] += r * a;
			sum[1] += g * a;
			sum[2] += b * a;
			holes += a < 0.5f;
		}
	}
	for (i32 i = 0; i < 3; i++)
		t->light[i] = sum[i] / (t->width * t->height);
	t->holes = holes > 0;
}

// @Bogus
void Plat_TexUpload(PlatTexture* t, const void* pixels, i32 pitch)
{
	Plat_GfxFlushPolys();
	GLenum fmt, type;
	i32 bpp;
	switch (t->format)
	{
		case PLAT_TEX_RGB565:   fmt = GL_RGB;  type = GL_UNSIGNED_SHORT_5_6_5;        bpp = 2; break;
		case PLAT_TEX_ARGB1555: fmt = GL_BGRA; type = GL_UNSIGNED_SHORT_1_5_5_5_REV;  bpp = 2; break;
		case PLAT_TEX_ARGB4444: fmt = GL_BGRA; type = GL_UNSIGNED_SHORT_4_4_4_4_REV;  bpp = 2; break;
		default:                fmt = GL_BGRA; type = GL_UNSIGNED_INT_8_8_8_8_REV;    bpp = 4; break;
	}

	// SPIDEY_DUMPTEX=<dir>: write every uploaded texture as texNNNN_WxH_fF.ppm
	// (RGB, alpha 0 pixels painted green) so the decode path can be checked
	static const char* dumpDir = getenv("SPIDEY_DUMPTEX");
	if (dumpDir)
	{
		static i32 dumpIndex = 0;
		char name[512];
		snprintf(name, sizeof(name), "%s/tex%04d_%dx%d_f%d.ppm", dumpDir, dumpIndex++, t->width, t->height, t->format);
		FILE* f = fopen(name, "wb");
		if (f)
		{
			fprintf(f, "P6\n%d %d\n255\n", t->width, t->height);
			for (i32 y = 0; y < t->height; y++)
			{
				const u8* row = (const u8*)pixels + y * pitch;
				for (i32 x = 0; x < t->width; x++)
				{
					u32 r, g, b, a = 255;
					if (bpp == 4)
					{
						u32 p = ((const u32*)row)[x];
						a = p >> 24; r = (p >> 16) & 0xFF; g = (p >> 8) & 0xFF; b = p & 0xFF;
					}
					else
					{
						u32 p = ((const u16*)row)[x];
						switch (t->format)
						{
							case PLAT_TEX_RGB565:
								r = (p >> 11) * 255 / 31; g = ((p >> 5) & 0x3F) * 255 / 63; b = (p & 0x1F) * 255 / 31; break;
							case PLAT_TEX_ARGB1555:
								a = (p >> 15) * 255; r = ((p >> 10) & 0x1F) * 255 / 31; g = ((p >> 5) & 0x1F) * 255 / 31; b = (p & 0x1F) * 255 / 31; break;
							default:
								a = (p >> 12) * 17; r = ((p >> 8) & 0xF) * 17; g = ((p >> 4) & 0xF) * 17; b = (p & 0xF) * 17; break;
						}
					}
					if (a == 0) { r = 0; g = 255; b = 0; }
					u8 rgb[3] = { (u8)r, (u8)g, (u8)b };
					fwrite(rgb, 1, 3, f);
				}
			}
			fclose(f);
		}
	}

	if (Plat_GfxHasLights() || Plat_GfxHasWorldShadows())
		measureTexture(t, pixels, pitch);
	glBindTexture(GL_TEXTURE_2D, t->id);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, pitch / bpp);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t->width, t->height, 0, fmt, type, pixels);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	t->filter = -1;
	t->wrapU = t->wrapV = -1;
	t->mipmapsReady = false;
	if (gBoundTex)
		glBindTexture(GL_TEXTURE_2D, gBoundTex->id);
}

void Plat_TexSetChecksum(PlatTexture* t, u32 checksum)
{
	t->shine = Shiny_Find(checksum);
}

void Plat_TexDestroy(PlatTexture* t)
{
	if (!t)
		return;
	Plat_GfxFlushPolys();
	Effects_TexturesChanged();
	Interp_TexturesChanged();
	if (gBoundTex == t)
		gBoundTex = 0;
	glDeleteTextures(1, &t->id);
	delete t;
}

// @Bogus
void Plat_GfxBeginScene(u32 clearColorARGB, i32 clearDepth)
{
	Plat_GfxFlushPolys();
	UpdateViewport();
	GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
	GLint scissorBox[4];
	glGetIntegerv(GL_SCISSOR_BOX, scissorBox);
	glDisable(GL_SCISSOR_TEST);
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	glEnable(GL_SCISSOR_TEST);
	glScissor(gViewportX, gViewportY, gViewportWidth, gViewportHeight);
	gDbgSinceClear = 0;
	if (gDbgLogFrom >= 0 && (i32)SDL_GetTicks() >= gDbgLogFrom && gDbgClears < 4)
	{
		gDbgClears++;
		fprintf(stderr, "GLCLEAR #%d t=%u color=%08x depth=%d\n", gDbgClears, (u32)SDL_GetTicks(), clearColorARGB, clearDepth);
	}
	glClearColor(((clearColorARGB >> 16) & 0xFF) / 255.0f,
			((clearColorARGB >> 8) & 0xFF) / 255.0f,
			(clearColorARGB & 0xFF) / 255.0f, 1.0f);
	for (i32 i = 0; i < 3; i++)
		gEffectsSkyColor[i] = ((clearColorARGB >> (16 - 8 * i)) & 0xFF) / 255.0f;
	glClearDepth(1.0);
	// D3D's Clear ignores ZWRITEENABLE, GL's glClear honours glDepthMask. The
	// game often ends a frame with depth writes off (alpha polys), which left
	// the depth buffer uncleared here and every opaque poly of the next frame
	// failed the LEQUAL test against stale depth (the level rendered as the
	// bare sky colour, 2026-09-03).
	GLboolean depthMask = GL_TRUE;
	glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
	glDepthMask(GL_TRUE);
	glClear(GL_COLOR_BUFFER_BIT | (clearDepth ? GL_DEPTH_BUFFER_BIT : 0));
	glDepthMask(depthMask);
	glScissor(scissorBox[0], scissorBox[1], scissorBox[2], scissorBox[3]);
	if (!scissor)
		glDisable(GL_SCISSOR_TEST);
}

void Plat_GfxEndScene(void)
{
	Plat_GfxFlushPolys();
	Effects_EndSmooth();
}

// The title and legal screens flip in a loop without any wait of their own,
// the original relied on the vsync of its fullscreen Flip. Keep them at about
// 60 frames per second on any monitor and with vsync off. Gameplay and the
// menus already wait for 30. SPIDEY_MAX_FPS=0 removes the limit.
static void limitFrameRate(void)
{
	static i32 maxFps = -1;
	static Uint64 next;
	if (maxFps < 0)
		maxFps = VideoSetting("SPIDEY_MAX_FPS", 62, 0, 1000);
	if (!maxFps)
		return;
	Uint64 now = SDL_GetTicksNS();
	if (now < next)
	{
		SDL_DelayPrecise(next - now);
		now = next;
	}
	next = now + 1000000000ull / maxFps;
}

f32 Plat_GfxSyncRate(void)
{
	int interval = 0;
	if (!gWindow || !SDL_GL_GetSwapInterval(&interval) || !interval)
		return 0.0f;
	const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(gWindow));
	return mode ? mode->refresh_rate : 0.0f;
}

// The FPS counter in the bottom left corner, F3 shows and hides it. Drawn
// with small clears, so it needs no texture, shader or matrix.
static void drawFps(void)
{
	static Uint64 since;
	static u32 pictures, shown;
	pictures++;
	Uint64 now = SDL_GetTicksNS();
	if (now - since >= SDL_MS_TO_NS(500))
	{
		shown = (u32)((pictures * 1000000000.0) / (now - since) + 0.5);
		since = now;
		pictures = 0;
	}
	if (!gShowFps)
		return;

	// 5 x 7 points per letter, one byte per row, the left point is bit 4
	static const char letters[] = "0123456789FPS";
	static const u8 font[][7] = {
		{ 14, 17, 19, 21, 25, 17, 14 }, { 4, 12, 4, 4, 4, 4, 14 }, { 14, 17, 1, 2, 4, 8, 31 },
		{ 31, 2, 4, 2, 1, 17, 14 }, { 2, 6, 10, 18, 31, 2, 2 }, { 31, 16, 30, 1, 1, 17, 14 },
		{ 6, 8, 16, 30, 17, 17, 14 }, { 31, 1, 2, 4, 8, 8, 8 }, { 14, 17, 17, 14, 17, 17, 14 },
		{ 14, 17, 17, 15, 1, 2, 12 }, { 31, 16, 16, 30, 16, 16, 16 }, { 30, 17, 17, 30, 16, 16, 16 },
		{ 15, 16, 16, 14, 1, 1, 30 },
	};
	char text[16];
	snprintf(text, sizeof(text), "%u FPS", shown > 9999 ? 9999 : shown);

	i32 width = 0, height = 0;
	SDL_GetWindowSizeInPixels(gWindow, &width, &height);
	i32 dot = height / 360 > 1 ? height / 360 : 1;
	i32 left = dot * 6, bottom = dot * 6;

	Effects_EndSmooth();
	glPushAttrib(GL_COLOR_BUFFER_BIT | GL_SCISSOR_BIT);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glEnable(GL_SCISSOR_TEST);
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glScissor(left - dot * 2, bottom - dot * 2, dot * ((i32)strlen(text) * 6 + 3), dot * 11);
	glClear(GL_COLOR_BUFFER_BIT);
	glClearColor(1.0f, 0.85f, 0.2f, 1.0f);
	for (const char* c = text; *c; c++, left += dot * 6)
	{
		const char* at = strchr(letters, *c);
		if (!at)
			continue;
		for (i32 y = 0; y < 7; y++)
			for (i32 x = 0; x < 5; x++)
				if (font[at - letters][y] >> (4 - x) & 1)
				{
					glScissor(left + x * dot, bottom + (6 - y) * dot, dot, dot);
					glClear(GL_COLOR_BUFFER_BIT);
				}
	}
	glPopAttrib();
}

void Plat_GfxFlip(void)
{
	Plat_GfxFlushPolys();
	drawFps();
	limitFrameRate();
	SDL_GL_SwapWindow(gWindow);

	// SPIDEY_TRACE_FPS=1: presented frames and game vblanks per second (test aid)
	static i32 trace = -1;
	static Uint64 since;
	static u32 flips, vblanks;
	if (trace < 0)
		trace = getenv("SPIDEY_TRACE_FPS") ? 1 : 0;
	if (trace)
	{
		flips++;
		Uint64 now = SDL_GetTicks();
		static Uint64 lastNs;
		static u32 uneven, worst;
		Uint64 ns = SDL_GetTicksNS();
		u32 us = (u32)((ns - lastNs) / 1000);
		lastNs = ns;
		if (us > worst)
			worst = us;
		if (us < 12000 || us > 21000)
			uneven++;
		if (now - since >= 1000)
		{
			if (since)
				fprintf(stderr, "FPS t=%u flips=%u vblanks=%u ms=%u not60=%u worst=%.1f half=%u cuts=%u jumps=%u\n",
					(u32)now, flips, G_VBLANKS - vblanks, (u32)(now - since), uneven, worst / 1000.0f,
					gInterpCount[0], gInterpCount[1], gInterpCount[2]);
			uneven = worst = 0;
			gInterpCount[0] = gInterpCount[1] = gInterpCount[2] = 0;
			since = now;
			flips = 0;
			vblanks = G_VBLANKS;
		}
	}
}

// glBlendEquation is newer than the OpenGL 1.1 of the system library. Without
// it the subtracting faces of Enter Electro darken like blend 3.
static void setSubtract(bool on)
{
	static bool active = false;
	static PFNGLBLENDEQUATIONPROC equation =
			reinterpret_cast<PFNGLBLENDEQUATIONPROC>(SDL_GL_GetProcAddress("glBlendEquation"));
	if (active != on && equation)
		equation(on ? GL_FUNC_REVERSE_SUBTRACT : GL_FUNC_ADD);
	active = on;
	if (on && !equation)
		glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR);
}

// DXPOLY_SetBlendMode's cases, D3DBLEND numbers in the comments
static u32 gBlendMode;

void Plat_GfxSetBlendMode(u32 mode)
{
	Plat_GfxFlushPolys();
	gBlendMode = mode;
	gBlend = mode >= 1 && mode <= 5;
	switch (mode)
	{
		case 3:   // ZERO(1), INVSRCCOLOR(4): darken
			glEnable(GL_BLEND);
			glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR);
			break;
		case 1:
		case 5:   // SRCALPHA(5), INVSRCALPHA(6)
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			break;
		case 2:
		case 4:   // SRCALPHA(5), ONE(2): additive
		case PLAT_BLEND_SUBTRACT:
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			break;
		default:  // ONE, ZERO, blend off
			glDisable(GL_BLEND);
			break;
	}
	setSubtract(mode == PLAT_BLEND_SUBTRACT);
}

static void applyDepthTest(bool enable)
{
	if (enable == gDepthTestSet)
		return;
	Plat_GfxFlushPolys();
	gDepthTestSet = enable;
	if (enable)
		glEnable(GL_DEPTH_TEST);
	else
		glDisable(GL_DEPTH_TEST);
}

void Plat_GfxSetDepthTest(i32 enable)
{
	if (gDbgNoDepth)
		enable = 0;
	gDepthTest = enable != 0;
	applyDepthTest(gDepthTest);
}

void Plat_GfxSetDepthWrite(i32 enable)
{
	Plat_GfxFlushPolys();
	gDepthWrite = enable != 0;
	glDepthMask(enable ? GL_TRUE : GL_FALSE);
}

void Plat_GfxSetDepthFunc(u32 d3dCmp)
{
	Plat_GfxFlushPolys();
	static const GLenum table[9] = { GL_LEQUAL, GL_NEVER, GL_LESS, GL_EQUAL, GL_LEQUAL,
		GL_GREATER, GL_NOTEQUAL, GL_GEQUAL, GL_ALWAYS };
	glDepthFunc(table[d3dCmp < 9 ? d3dCmp : 0]);
}

void Plat_GfxSetPolyMark(i32 mark)
{
	gDrawMark = mark;
}

void Plat_GfxSetFilter(i32 bilinear)
{
	gFilter = bilinear ? 1 : 0;
}

void Plat_GfxSetAddress(u32 u, u32 v)
{
	gAddrU = u;
	gAddrV = v;
}

void Plat_GfxSetTexAlpha(i32 modulate)
{
	gTexAlphaModulate = modulate;
}

void Plat_GfxSetTexture(PlatTexture* t)
{
	Plat_GfxFlushPolys();
	gBoundTex = t;
	if (t)
	{
		glEnable(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, t->id);
	}
	else
	{
		glDisable(GL_TEXTURE_2D);
	}
}

void Plat_GfxSetFog(i32, u32, f32, f32)
{
	// PCGfx does its fog in software (colour tables), nothing to do here
}

// tiled: a texture that repeats many times, drawn with mipmaps
static void applyTextureState(bool tiled)
{
	PlatTexture* t = gBoundTex;
	if (!t)
		return;
	i32 filter = tiled ? 2 : gFilter;
	GLfloat anisotropy = tiled ? gTextureAnisotropy : 1.0f;
	static i32 texAlpha = -1;
	if (t->filter == filter && t->wrapU == (i32)gAddrU && t->wrapV == (i32)gAddrV && texAlpha == gTexAlphaModulate
		&& (!gTextureAnisotropy || t->anisotropy == anisotropy))
		return;
	Plat_GfxFlushPolys();
	if (t->filter != filter)
	{
		if (tiled && !t->mipmapsReady)
		{
			gGenerateMipmap(GL_TEXTURE_2D);
			t->mipmapsReady = true;
		}
		GLint f = filter ? GL_LINEAR : GL_NEAREST;
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, tiled ? GL_LINEAR_MIPMAP_LINEAR : f);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
		t->filter = filter;
	}
	if (t->wrapU != (i32)gAddrU)
	{
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, gAddrU == 1 ? GL_REPEAT : GL_CLAMP_TO_EDGE);
		t->wrapU = gAddrU;
	}
	if (t->wrapV != (i32)gAddrV)
	{
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, gAddrV == 1 ? GL_REPEAT : GL_CLAMP_TO_EDGE);
		t->wrapV = gAddrV;
	}
	if (gTextureAnisotropy && t->anisotropy != anisotropy)
	{
		glTexParameterf(GL_TEXTURE_2D, 0x84FE, anisotropy); // GL_TEXTURE_MAX_ANISOTROPY
		t->anisotropy = anisotropy;
	}

	// COLOROP MODULATE always; ALPHAOP MODULATE (texture * diffuse) or
	// SELECTARG1 (texture alpha only)
	texAlpha = gTexAlphaModulate;
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
	glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_MODULATE);
	glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB, GL_TEXTURE);
	glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_RGB, GL_PRIMARY_COLOR);
	glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, gTexAlphaModulate ? GL_MODULATE : GL_REPLACE);
	glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA, GL_TEXTURE);
	glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_ALPHA, GL_PRIMARY_COLOR);
}

static SShadowPoint pointOf(const SDXPolyField& v, f32 nearScale)
{
	SShadowPoint point = { v.field_0, v.field_4, v.field_8, v.field_C / nearScale,
		(v.field_0 + 0.5f + gWideMargin) / (gWidth + 2.0f * gWideMargin) - 0.5f,
		0.5f - (v.field_4 + 0.5f) / gHeight, false, 0.0f };
	return point;
}

void Plat_GfxAddLight(const SDXPolyField* v, i32 count, PlatTexture* t, f32 rhwScale, f32 focal)
{
	SShadowPoint points[8];
	f32 color[3] = { 0.0f, 0.0f, 0.0f };
	if (count > 8)
		count = 8;
	for (i32 i = 0; i < count; i++)
	{
		u32 c = v[i].field_10;
		points[i] = pointOf(v[i], 1.0f);
		for (i32 n = 0; n < 3; n++)
			color[n] += ((c >> (16 - 8 * n)) & 0xFF) / 255.0f * (c >> 24) / 255.0f / count;
	}
	for (i32 n = 0; t && n < 3; n++)
		color[n] *= t->light[n];
	Effects_AddLight(points, count, color, rhwScale, focal);
}

void Plat_GfxWorldFace(PlatTexture* t, const SPlatWorldPoint* corners)
{
	Effects_AddWorldFace(t && t->holes ? t->id : 0, corners);
}

// @Bogus
void Plat_GfxDrawFan(const SDXPolyField* v, i32 count)
{
	if (count < 3)
		return;
	// Flat screen shapes (bars, screen wipe) end at integer pixel edges.
	// Cancel the centre offset on every vertex, so the bars stay exact and
	// the rectangles and curves of the wipe move together.
	bool flatShape = !gBoundTex;
	for (i32 i = 1; flatShape && i < count; i++)
		flatShape = v[i].field_8 == v[0].field_8;
	bool tiled = false;
	const u32 addrU = gAddrU, addrV = gAddrV;
	if (gBoundTex && gBlend && gFilter && gDepthTest)
	{
		// A cut-out picture that is shown once, like a piece of the far city.
		// With repeat on, the filter mixes the last row into the first one and
		// a thin line hangs in the sky.
		static i32 once = VideoSetting("SPIDEY_CLEAN_EDGES", 1, 0, 1);
		bool onceU = once != 0, onceV = onceU;
		for (i32 i = 0; i < count; i++)
		{
			onceU = onceU && v[i].field_14 >= -0.001f && v[i].field_14 <= 1.001f;
			onceV = onceV && v[i].field_18 >= -0.001f && v[i].field_18 <= 1.001f;
		}
		if (onceU)
			gAddrU = 3;
		if (onceV)
			gAddrV = 3;
	}
	if (gBoundTex && gGenerateMipmap && gFilter && gAddrU == 1 && gAddrV == 1 && gDepthTest)
	{
		// Atlas UVs can carry whole-period offsets. Only a span larger than a
		// complete texture proves repetition, with tolerance for texel offsets.
		f32 paddingU = 1.0f / gBoundTex->width, paddingV = 1.0f / gBoundTex->height;
		f32 minU = v[0].field_14, maxU = minU, minV = v[0].field_18, maxV = minV;
		for (i32 i = 1; i < count; i++)
		{
			if (v[i].field_14 < minU) minU = v[i].field_14;
			if (v[i].field_14 > maxU) maxU = v[i].field_14;
			if (v[i].field_18 < minV) minV = v[i].field_18;
			if (v[i].field_18 > maxV) maxV = v[i].field_18;
		}
		tiled = maxU - minU > 1.0f + paddingU || maxV - minV > 1.0f + paddingV;
	}
	// See-through polys come after the haze. What is far away fades out here.
	f32 clear[16];
	SShadowPoint points[16];
	bool hazy = false;
	bool canFade = gBlend && gDepthTest && gPlatWideScene && !flatShape && count <= 16
		&& gDrawMark != PLAT_POLY_PANEL_LEFT && gDrawMark != PLAT_POLY_PANEL_RIGHT && gDrawMark != PLAT_POLY_SIGN;
	for (i32 i = 0; canFade && i < count; i++)
	{
		points[i] = pointOf(v[i], 1.0f);
		clear[i] = Effects_HazeClear(points[i]);
		hazy = hazy || clear[i] < 0.999f;
	}
	if (hazy && gBlendMode == 1)
	{
		bool plain = true;
		for (i32 i = 1; plain && i < count; i++)
			plain = v[i].field_10 == v[0].field_10;
		if (plain && Effects_LooseMist(points, count))
		{
			gAddrU = addrU;
			gAddrV = addrV;
			return;
		}
	}
	// the vertex alpha has to count for that
	const i32 texAlpha = gTexAlphaModulate;
	if (hazy)
		gTexAlphaModulate = 1;
	applyTextureState(tiled);
	gAddrU = addrU;
	gAddrV = addrV;
	gDbgSinceClear++;
	if (gDbgLogFrom >= 0 && gDbgClears > 0 && gDbgClears <= 4 && (i32)SDL_GetTicks() >= gDbgLogFrom && gDbgSinceClear <= (getenv("SPIDEY_GLDEBUG_N") ? atoi(getenv("SPIDEY_GLDEBUG_N")) : 60))
	{
		GLint tex = 0, dfunc = 0, dmask = 0;
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
		glGetIntegerv(GL_DEPTH_FUNC, &dfunc);
		glGetIntegerv(GL_DEPTH_WRITEMASK, &dmask);
		extern i32 gDbgFanBlend, gDbgFanTex, gDbgFanBucket;
		fprintf(stderr, "GLFAN #%d n=%d tex=%d cull=%d depth=%d/%d mask=%d alpha=%d blend=%d poly(blend=%d tex=%p bucket=%d) v0=(%.1f,%.1f,%.4f c=%08x) v1=(%.1f,%.1f,%.4f) v2=(%.1f,%.1f,%.4f)\n",
			gDbgSinceClear, count, tex, glIsEnabled(GL_CULL_FACE), glIsEnabled(GL_DEPTH_TEST), dfunc, dmask,
			glIsEnabled(GL_ALPHA_TEST), glIsEnabled(GL_BLEND), gDbgFanBlend, (void*)(size_t)gDbgFanTex, gDbgFanBucket,
			v[0].field_0, v[0].field_4, v[0].field_8, v[0].field_10, v[1].field_0, v[1].field_4, v[1].field_8, v[2].field_0, v[2].field_4, v[2].field_8);
	}

	// SPIDEY_WIDE_PANEL=0 keeps the panel in the middle 4:3 part
	static i32 widePanel = VideoSetting("SPIDEY_WIDE_PANEL", 1, 0, 1);
	f32 panelShift = 0.0f;
	bool panel = widePanel && (gDrawMark == PLAT_POLY_PANEL_LEFT || gDrawMark == PLAT_POLY_PANEL_RIGHT);
	if (panel)
		panelShift = gDrawMark == PLAT_POLY_PANEL_LEFT ? -gWideMargin : gWideMargin;
	bool solid = gDepthWrite;
	if (solid && gPlatWideScene && Effects_WantPoints() && gDepthTest && !gBlend)
	{
		bool player = gDrawMark == PLAT_POLY_CASTER_PLAYER;
		bool caster = player || gDrawMark == PLAT_POLY_CASTER;
		bool model = caster || gDrawMark == PLAT_POLY_WORLD;
		f32 nearScale = model && gPlatPolyNearScale > 0.0f ? gPlatPolyNearScale : 1.0f;
		for (i32 i = 2; i < count; i++)
		{
			const SDXPolyField* corner[3] = { &v[0], &v[i - 1], &v[i] };
			for (i32 k = 0; k < 3; k++)
			{
				SShadowPoint point = pointOf(*corner[k], nearScale);
				point.player = player;
				point.shine = gBoundTex && gDrawMark == PLAT_POLY_WORLD ? gBoundTex->shine : 0.0f;
				Effects_AddShadowPoint(point, caster);
			}
		}
	}
	bool smoke = gDrawMark == PLAT_POLY_SMOKE && gBlend
		&& Effects_BeginSmoke(gBoundTex != 0, gTexAlphaModulate != 0);
	// the smoke shader compares the depth itself
	applyDepthTest(gDepthTest && !smoke);

	bool smooth = !smoke && solid && count <= 4 && gPlatWideScene
		&& Effects_BeginSmooth(gBoundTex != 0, gTexAlphaModulate != 0);
	if (!smoke && !smooth)
		Effects_EndSmooth();
	gTexAlphaModulate = texAlpha;

	const i32 room = sizeof(gBatch) / sizeof(gBatch[0]);
	i32 needed = (count - 2) * 3;
	if (needed > room)
		return;
	i32 kind = smooth ? gPlatSmooth.kind : PLAT_SMOOTH_NONE;
	if (gBatchCount + needed > room || kind != gBatchSmooth)
		Plat_GfxFlushPolys();
	gBatchSmooth = kind;

	// first, last and new corner of each triangle of the fan
	SBatchVertex corner[3];
	SBatchVertex* out = &gBatch[gBatchCount];
	for (i32 i = 0; i < count; i++)
	{
		SBatchVertex& at = corner[i < 2 ? i : 2];
		u32 c = v[i].field_10;
		at.color[0] = (c >> 16) & 0xFF;
		at.color[1] = (c >> 8) & 0xFF;
		at.color[2] = c & 0xFF;
		at.color[3] = (c >> 24) & 0xFF;
		if (hazy)
		{
			if (gBoundTex && !texAlpha)
				at.color[3] = 255;
			// blend mode 3 darkens by the color and has no alpha
			for (i32 n = gBlendMode == 3 ? 0 : 3; n < (gBlendMode == 3 ? 3 : 4); n++)
				at.color[n] = (u8)(at.color[n] * clear[i] + 0.5f);
		}
		// D3D XYZRHW vertices carry reciprocal depth at offset 0xC.
		// Projective texture coordinates preserve it with our screen-space vertices.
		f32 rhw = v[i].field_C;
		at.tex[0] = v[i].field_14 * rhw;
		at.tex[1] = v[i].field_18 * rhw;
		at.tex[2] = 0.0f;
		at.tex[3] = rhw;
		for (i32 k = 0; smooth && k < 4; k++)
			at.at[k] = gPlatSmooth.at[i][k] * rhw;
		if (kind == PLAT_SMOOTH_QUAD)
			memcpy(at.corner, gPlatSmooth.corner, sizeof(at.corner));
		f32 x = v[i].field_0, y = v[i].field_4;
		if (flatShape)
			x -= 0.5f;
		if (flatShape)
			y -= 0.5f;
		// fades, bars and the wipe reach the edges of the wide picture too
		if (panel)
			x += panelShift;
		else if (flatShape && v[i].field_0 <= 0.0f)
			x -= gWideMargin;
		else if (flatShape && v[i].field_0 >= gWidth)
			x += gWideMargin;
		at.x = x;
		at.y = y;
		at.z = v[i].field_8;
		if (i >= 2)
		{
			*out++ = corner[0];
			*out++ = corner[1];
			*out++ = corner[2];
			corner[1] = corner[2];
		}
	}
	gBatchCount += needed;
}

// @Bogus
void Plat_GfxOutputSize(i32* width, i32* height)
{
	*width = gViewportWidth;
	*height = gViewportHeight;
}

// @Bogus
i32 Plat_GfxReadPixels(u8* dst, i32 width, i32 height)
{
	Plat_GfxFlushPolys();
	if (!dst || width <= 0 || height <= 0)
		return 0;
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	if (gViewportWidth == width && gViewportHeight == height)
	{
		glReadPixels(gViewportX, gViewportY, width, height, GL_BGR, GL_UNSIGNED_BYTE, dst);
	}
	else
	{
		i32 fw = gViewportWidth, fh = gViewportHeight;
		u8* big = (u8*)malloc(fw * fh * 3);
		if (!big)
			return 0;
		glReadPixels(gViewportX, gViewportY, fw, fh, GL_BGR, GL_UNSIGNED_BYTE, big);
		for (i32 y = 0; y < height; y++)
			for (i32 x = 0; x < width; x++)
				memcpy(dst + (y * width + x) * 3, big + ((y * fh / height) * fw + x * fw / width) * 3, 3);
		free(big);
	}
	// GL rows are bottom up, the caller wants top down
	i32 rowBytes = width * 3;
	u8* tmp = (u8*)malloc(rowBytes);
	if (!tmp)
		return 0;
	for (i32 y = 0; y < height / 2; y++)
	{
		memcpy(tmp, dst + y * rowBytes, rowBytes);
		memcpy(dst + y * rowBytes, dst + (height - 1 - y) * rowBytes, rowBytes);
		memcpy(dst + (height - 1 - y) * rowBytes, tmp, rowBytes);
	}
	free(tmp);
	return 1;
}

// ----------------------------------------------------------------- input

// SDL scancode -> DirectInput DIK_* (PC/AT set 1 make codes)
static u8 gDikTable[SDL_SCANCODE_COUNT];

static void buildDikTable(void)
{
	static i32 built;
	if (built)
		return;
	built = 1;
	struct { SDL_Scancode sc; u8 dik; } map[] = {
		{ SDL_SCANCODE_ESCAPE, 0x01 }, { SDL_SCANCODE_1, 0x02 }, { SDL_SCANCODE_2, 0x03 },
		{ SDL_SCANCODE_3, 0x04 }, { SDL_SCANCODE_4, 0x05 }, { SDL_SCANCODE_5, 0x06 },
		{ SDL_SCANCODE_6, 0x07 }, { SDL_SCANCODE_7, 0x08 }, { SDL_SCANCODE_8, 0x09 },
		{ SDL_SCANCODE_9, 0x0A }, { SDL_SCANCODE_0, 0x0B }, { SDL_SCANCODE_MINUS, 0x0C },
		{ SDL_SCANCODE_EQUALS, 0x0D }, { SDL_SCANCODE_BACKSPACE, 0x0E }, { SDL_SCANCODE_TAB, 0x0F },
		{ SDL_SCANCODE_Q, 0x10 }, { SDL_SCANCODE_W, 0x11 }, { SDL_SCANCODE_E, 0x12 },
		{ SDL_SCANCODE_R, 0x13 }, { SDL_SCANCODE_T, 0x14 }, { SDL_SCANCODE_Y, 0x15 },
		{ SDL_SCANCODE_U, 0x16 }, { SDL_SCANCODE_I, 0x17 }, { SDL_SCANCODE_O, 0x18 },
		{ SDL_SCANCODE_P, 0x19 }, { SDL_SCANCODE_LEFTBRACKET, 0x1A }, { SDL_SCANCODE_RIGHTBRACKET, 0x1B },
		{ SDL_SCANCODE_RETURN, 0x1C }, { SDL_SCANCODE_LCTRL, 0x1D }, { SDL_SCANCODE_A, 0x1E },
		{ SDL_SCANCODE_S, 0x1F }, { SDL_SCANCODE_D, 0x20 }, { SDL_SCANCODE_F, 0x21 },
		{ SDL_SCANCODE_G, 0x22 }, { SDL_SCANCODE_H, 0x23 }, { SDL_SCANCODE_J, 0x24 },
		{ SDL_SCANCODE_K, 0x25 }, { SDL_SCANCODE_L, 0x26 }, { SDL_SCANCODE_SEMICOLON, 0x27 },
		{ SDL_SCANCODE_APOSTROPHE, 0x28 }, { SDL_SCANCODE_GRAVE, 0x29 }, { SDL_SCANCODE_LSHIFT, 0x2A },
		{ SDL_SCANCODE_BACKSLASH, 0x2B }, { SDL_SCANCODE_Z, 0x2C }, { SDL_SCANCODE_X, 0x2D },
		{ SDL_SCANCODE_C, 0x2E }, { SDL_SCANCODE_V, 0x2F }, { SDL_SCANCODE_B, 0x30 },
		{ SDL_SCANCODE_N, 0x31 }, { SDL_SCANCODE_M, 0x32 }, { SDL_SCANCODE_COMMA, 0x33 },
		{ SDL_SCANCODE_PERIOD, 0x34 }, { SDL_SCANCODE_SLASH, 0x35 }, { SDL_SCANCODE_RSHIFT, 0x36 },
		{ SDL_SCANCODE_KP_MULTIPLY, 0x37 }, { SDL_SCANCODE_LALT, 0x38 }, { SDL_SCANCODE_SPACE, 0x39 },
		{ SDL_SCANCODE_CAPSLOCK, 0x3A }, { SDL_SCANCODE_F1, 0x3B }, { SDL_SCANCODE_F2, 0x3C },
		{ SDL_SCANCODE_F3, 0x3D }, { SDL_SCANCODE_F4, 0x3E }, { SDL_SCANCODE_F5, 0x3F },
		{ SDL_SCANCODE_F6, 0x40 }, { SDL_SCANCODE_F7, 0x41 }, { SDL_SCANCODE_F8, 0x42 },
		{ SDL_SCANCODE_F9, 0x43 }, { SDL_SCANCODE_F10, 0x44 }, { SDL_SCANCODE_NUMLOCKCLEAR, 0x45 },
		{ SDL_SCANCODE_SCROLLLOCK, 0x46 }, { SDL_SCANCODE_KP_7, 0x47 }, { SDL_SCANCODE_KP_8, 0x48 },
		{ SDL_SCANCODE_KP_9, 0x49 }, { SDL_SCANCODE_KP_MINUS, 0x4A }, { SDL_SCANCODE_KP_4, 0x4B },
		{ SDL_SCANCODE_KP_5, 0x4C }, { SDL_SCANCODE_KP_6, 0x4D }, { SDL_SCANCODE_KP_PLUS, 0x4E },
		{ SDL_SCANCODE_KP_1, 0x4F }, { SDL_SCANCODE_KP_2, 0x50 }, { SDL_SCANCODE_KP_3, 0x51 },
		{ SDL_SCANCODE_KP_0, 0x52 }, { SDL_SCANCODE_KP_PERIOD, 0x53 }, { SDL_SCANCODE_F11, 0x57 },
		{ SDL_SCANCODE_F12, 0x58 }, { SDL_SCANCODE_KP_ENTER, 0x9C }, { SDL_SCANCODE_RCTRL, 0x9D },
		{ SDL_SCANCODE_KP_DIVIDE, 0xB5 }, { SDL_SCANCODE_RALT, 0xB8 }, { SDL_SCANCODE_HOME, 0xC7 },
		{ SDL_SCANCODE_UP, 0xC8 }, { SDL_SCANCODE_PAGEUP, 0xC9 }, { SDL_SCANCODE_LEFT, 0xCB },
		{ SDL_SCANCODE_RIGHT, 0xCD }, { SDL_SCANCODE_END, 0xCF }, { SDL_SCANCODE_DOWN, 0xD0 },
		{ SDL_SCANCODE_PAGEDOWN, 0xD1 }, { SDL_SCANCODE_INSERT, 0xD2 }, { SDL_SCANCODE_DELETE, 0xD3 },
	};
	for (u32 i = 0; i < sizeof(map) / sizeof(map[0]); i++)
		gDikTable[map[i].sc] = map[i].dik;
}

// SPIDEY_KEYS="ms:enter,ms:down,..." scripted presses (same syntax as the
// null backend, delays are relative to the previous key), merged with the
// real keyboard so automated runs can drive the menus.
struct SScriptKey { u32 atMs; u32 holdMs; u8 dik; };
static SScriptKey gScript[64];
static i32 gScriptCount = -1, gScriptNext;
static u32 gKeyDownUntil;
static u8 gScriptKeyDown;

static void parseScript(void)
{
	gScriptCount = 0;
	const char* s = getenv("SPIDEY_KEYS");
	if (!s)
		return;
	char buf[512];
	strncpy(buf, s, sizeof(buf) - 1);
	buf[sizeof(buf) - 1] = 0;
	u32 t = 0;
	for (char* tok = strtok(buf, ","); tok && gScriptCount < 64; tok = strtok(0, ","))
	{
		char* colon = strchr(tok, ':');
		if (!colon)
			continue;
		*colon = 0;
		t += (u32)atoi(tok);
		char* name = colon + 1;
		u32 hold = 120;
		char* colon2 = strchr(name, ':');
		if (colon2)
		{
			*colon2 = 0;
			hold = (u32)atoi(colon2 + 1);
		}
		u8 dik;
		if (!strcmp(name, "enter")) dik = 0x1C;
		else if (!strcmp(name, "esc")) dik = 0x01;
		else if (!strcmp(name, "up")) dik = 0xC8;
		else if (!strcmp(name, "down")) dik = 0xD0;
		else if (!strcmp(name, "left")) dik = 0xCB;
		else if (!strcmp(name, "right")) dik = 0xCD;
		else if (!strcmp(name, "space")) dik = 0x39;
		else dik = (u8)strtol(name, 0, 0);
		gScript[gScriptCount].atMs = t;
		gScript[gScriptCount].dik = dik;
		gScript[gScriptCount].holdMs = hold;
		gScriptCount++;
	}
}

void Plat_InputPollKeyboard(u8 dikState[256])
{
	// Comic-cover waits poll input without entering the normal frame loop.
	Plat_Yield();
	buildDikTable();
	memset(dikState, 0, 256);
	int numKeys = 0;
	const bool* keys = SDL_GetKeyboardState(&numKeys);
	for (int sc = 0; sc < numKeys && sc < SDL_SCANCODE_COUNT; sc++)
	{
		if (keys[sc] && gDikTable[sc])
		{
			dikState[gDikTable[sc]] = 0x80;
			gPadInUse = false;
		}
	}

	// Modern bindings feed the current action map, so remapped actions work too.
	const char* modern = getenv("SPIDEY_MODERN_CONTROLS");
	if ((!modern || atoi(modern)) && G_MECHLIST_PLAYER &&
		!G_MECHLIST_PLAYER->field_1AC && !gWideScreen && !gPausedMenu &&
		SDL_GetKeyboardFocus() == gWindow)
	{
		const SDL_Scancode source[] = { SDL_SCANCODE_W, SDL_SCANCODE_S,
			SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_SPACE, SDL_SCANCODE_F,
			SDL_SCANCODE_Q, SDL_SCANCODE_E, SDL_SCANCODE_LSHIFT };
		const u32 action[] = { 1, 2, 4, 8, 0x10, 0x20, 0x100, 0x200, 0x400 };
		for (i32 j = 0; j < 9; ++j)
		{
			// a key the player bound in the keyboard menu keeps only that
			// meaning, or W bound to kick would also walk forward
			u32 own = gDikTable[source[j]];
			i32 bound = 0;
			for (u32 i = 0; i < 11; ++i)
			{
				u32 used = 0x4000;
				PCINPUT_GetKeyboardMappingForAction(1 << i, &used);
				bound |= used == own;
			}
			if (bound)
				continue;

			u32 key;
			PCINPUT_GetKeyboardMappingForAction(action[j], &key);
			if (keys[source[j]] && key < 256)
				dikState[key] = 0x80;
		}
		SDL_MouseButtonFlags mouse = SDL_GetMouseState(0, 0);
		u32 punch, web;
		PCINPUT_GetKeyboardMappingForAction(0x40, &punch);
		PCINPUT_GetKeyboardMappingForAction(0x80, &web);
		if ((mouse & SDL_BUTTON_LMASK) && punch < 256) dikState[punch] = 0x80;
		if ((mouse & SDL_BUTTON_RMASK) && web < 256) dikState[web] = 0x80;
	}

	if (!keys[SDL_SCANCODE_RETURN] && !keys[SDL_SCANCODE_KP_ENTER])
		gSwallowEnter = 0;
	else if (keys[SDL_SCANCODE_LALT] || keys[SDL_SCANCODE_RALT])
		gSwallowEnter = 1;
	if (gSwallowEnter)
		dikState[0x1C] = dikState[0x9C] = 0;

	// Movies are skipped with Escape. Let a gamepad do it too, the original
	// only took keyboard keys.
	// gPad first: the input test runs without the game's memory.
	if (gPad && G_GAME_FMV_ACTIVE &&
		(SDL_GetGamepadButton(gPad, SDL_GAMEPAD_BUTTON_SOUTH) ||
		 SDL_GetGamepadButton(gPad, SDL_GAMEPAD_BUTTON_EAST) ||
		 SDL_GetGamepadButton(gPad, SDL_GAMEPAD_BUTTON_START)))
		dikState[0x01] = 0x80;

	// Alt tab and the like: the original kept running, open the pause menu
	// instead. Wait for gameplay (not a scene or a movie, Escape would skip
	// those) as long as the window stays in the background.
	// The game can miss the key (the first frame after a scene does), so try
	// again until the menu is there.
	if (gPausedMenu)
		gPauseForFocus = 0;
	if (gPauseForFocus && G_MECHLIST_PLAYER && !G_MECHLIST_PLAYER->field_1AC &&
		!gWideScreen && !G_GAME_FMV_ACTIVE && !gLevelStatus &&
		(u32)SDL_GetTicks() >= gPauseKeyUntil + 500)
	{
		gPauseForFocus--;
		gPauseKeyUntil = (u32)SDL_GetTicks() + 120;
	}
	if ((u32)SDL_GetTicks() < gPauseKeyUntil)
		dikState[0x01] = 0x80;

	if (gScriptCount < 0)
		parseScript();
	u32 now = Interp_InputTicks((u32)SDL_GetTicks());
	if (gScriptKeyDown && now < gKeyDownUntil)
	{
		dikState[gScriptKeyDown] = 0x80;
		Plat_InputMapCutsceneSkip(dikState);
		return;
	}
	gScriptKeyDown = 0;
	if (gScriptNext < gScriptCount && now >= gScript[gScriptNext].atMs)
	{
		gScriptKeyDown = gScript[gScriptNext].dik;
		gKeyDownUntil = now + gScript[gScriptNext].holdMs;
		gScriptNext++;
		dikState[gScriptKeyDown] = 0x80;
		gPadInUse = false;
	}
	Plat_InputFuzz(dikState, now);
	Plat_InputMapCutsceneSkip(dikState);
}

// Right stick position from -1 to 1, the middle is dead.
// @Bogus
static f32 lookAxis(SDL_GamepadAxis axis)
{
	f32 value = SDL_GetGamepadAxis(gPad, axis) / 32767.0f;
	f32 dead = 0.25f;
	if (value > dead)
		return (value - dead) / (1.0f - dead);
	if (value < -dead)
		return (value + dead) / (1.0f - dead);
	return 0.0f;
}

i32 gPlatManualCamYaw = -1;

// T, the middle mouse button or the right stick puts the camera behind Spidey.
// T and the stick can have another action, set in the options of the game.
// @Bogus
static bool behindButtonDown(SDL_MouseButtonFlags mouse)
{
	static const u32 KEY_T = 0x14, STICK_BUTTONS = 8;
	bool key = (DXINPUT_GetKeyState(KEY_T) & 0x7F) != 0;
	bool stick = gPad && SDL_GetGamepadButton(gPad, SDL_GAMEPAD_BUTTON_RIGHT_STICK);
	for (i32 i = 0; i < 14 && (key || stick); i++)
	{
		u32 used = 0x4000;
		PCINPUT_GetKeyboardMappingForAction(1 << i, &used);
		if (used == KEY_T)
			key = false;
		used = 0x4000;
		PCINPUT_GetControllerMappingForAction(1 << i, &used);
		if (used == STICK_BUTTONS)
			stick = false;
	}
	return key || stick || ((mouse & SDL_BUTTON_MMASK) && SDL_GetWindowRelativeMouseMode(gWindow));
}

// Height of the camera after the last look up or down, and the height that the
// game had before it.
static const i32 NO_HEIGHT = 0x10000;
static i32 gLookHeight = NO_HEIGHT;
static i32 gGameHeight;

// The height that the game wants, without the looks of the player.
// @Bogus
static i32 gameHeight(CCamera* camera)
{
	if (gCamYDistanceRelated)
		return gCamYDistanceRelatedTwo;
	i32 height = camera->GetCamYDistance();
	return height == gLookHeight ? gGameHeight : height;
}

// Turns the camera behind Spidey, with the function of the game. The game stops slow turns of CCamera while he stands or runs, so
// the steps are done here. True while it turns.
// @Bogus
static bool lookBehind(CCamera* camera, bool start, i32 elapsed)
{
	static const i32 TURN_MS = 200;
	static i32 left, yaw, yawWay, height, heightWay, lastHeight;

	// a locked enemy of Enter Electro keeps the camera
	if (!camera || (PLAT_IS_SM2 && Mem_RecoverPointer(&gSm2Player.mTarget)))
		left = 0;
	else if (start)
	{
		i32 oldYaw = camera->field_236;
		i32 oldHeight = camera->GetCamYDistance();
		height = gameHeight(camera);
		G_MECHLIST_PLAYER->PutCameraBehind(0);

		yaw = camera->field_236;
		yawWay = ((yaw - oldYaw + 2048) & 0xFFF) - 2048;
		// it also sets the height for walls, even on the way to the floor
		if (G_MECHLIST_PLAYER->field_540 == 1)
			height = camera->GetCamYDistance();
		heightWay = height - oldHeight;
		camera->SetCamYDistance((i16)oldHeight, 0);
		lastHeight = oldHeight;
		left = TURN_MS;
	}
	if (!left)
		return false;

	left = left > elapsed ? left - elapsed : 0;
	f32 rest = (f32)left / TURN_MS;
	rest *= rest;
	camera->SetCamAngle((i16)(yaw - (i32)(yawWay * rest)), 0);
	// the game changes the height itself when he lands or takes a wall
	if (!gCamYDistanceRelated && camera->GetCamYDistance() == lastHeight)
	{
		lastHeight = height - (i32)(heightWay * rest);
		camera->SetCamYDistance((i16)lastHeight, 0);
	}
	return true;
}

// @Bogus
void Plat_InputPollMouse(i32* dx, i32* dy, u8 buttons[3])
{
	float fx = 0.0f, fy = 0.0f;
	SDL_MouseButtonFlags b = SDL_GetRelativeMouseState(&fx, &fy);
	// a push against the desk moves the mouse too, so only buttons count
	if (b)
		gPadInUse = false;
	static u32 lastLook;
	u32 now = (u32)SDL_GetTicks();
	u32 elapsed = now - lastLook;
	lastLook = now;
	if (elapsed > 50)
		elapsed = 50;

	static bool behindWasDown;
	bool behindDown = behindButtonDown(b);
	bool behind = behindDown && !behindWasDown;
	behindWasDown = behindDown;

	const char* modern = getenv("SPIDEY_MODERN_CONTROLS");
	CCamera* camera = G_CAMERA_LIST;
	if ((!modern || atoi(modern)) && camera && G_MECHLIST_PLAYER &&
		!G_MECHLIST_PLAYER->field_1AC && !gWideScreen && !gPausedMenu &&
		camera->mCameraMode == CAMERAMODE_DEMO &&
		// the level holds the camera at one angle, like in Tunnel Crawl
		!G_MECHLIST_PLAYER->gCamAngleLock &&
		SDL_GetKeyboardFocus() == gWindow)
	{
		const char* value = getenv("SPIDEY_MOUSE_SENSITIVITY");
		f32 sensitivity = value ? (f32)atof(value) : 3.0f;
		if (sensitivity < 0.1f) sensitivity = 0.1f;
		if (sensitivity > 20.0f) sensitivity = 20.0f;
		f32 lookX = 0.0f, lookY = 0.0f;
		if (SDL_GetWindowRelativeMouseMode(gWindow))
		{
			lookX = fx * sensitivity;
			lookY = fy * sensitivity;
		}
		// the original has no camera on the right stick
		if (gPad)
		{
			lookX += lookAxis(SDL_GAMEPAD_AXIS_RIGHTX) * elapsed * 1.6f;
			lookY += lookAxis(SDL_GAMEPAD_AXIS_RIGHTY) * elapsed * 0.6f;
		}
		// a finger that clicks the stick also moves it a bit
		if (lookBehind(camera, behind, elapsed))
			lookX = lookY = 0.0f;
		if (lookX) camera->SetCamAngle((i16)(camera->field_236 + lookX), 0);
		if (lookY)
		{
			if (VideoSetting("SPIDEY_INVERT_MOUSE_Y", 0, 0, 1))
				lookY = -lookY;
			i32 height = camera->GetCamYDistance() - (i32)lookY;
			if (height < -600) height = -600;
			if (height > 600) height = 600;
			gGameHeight = gameHeight(camera);
			camera->SetCamYDistance((i16)height, 0);
			gLookHeight = height;
		}
		if (lookX || lookY)
			gPlatManualCamYaw = camera->field_236;
	}
	else
	{
		lookBehind(0, false, 0);
		if (!camera)
			gLookHeight = NO_HEIGHT;
	}

	*dx = (i32)fx;
	*dy = (i32)fy;
	buttons[0] = (b & SDL_BUTTON_LMASK) ? 0x80 : 0;
	buttons[1] = (b & SDL_BUTTON_RMASK) ? 0x80 : 0;
	buttons[2] = (b & SDL_BUTTON_MMASK) ? 0x80 : 0;
}

// SPIDEY_PAD="ms:a,ms:start,..." scripted gamepad, same timing as SPIDEY_KEYS.
// Attaches an SDL virtual gamepad so that automated runs go through the normal
// gamepad code. Rumble requests are printed. "unplug" and "plug" remove the
// pad and attach it again.
static SDL_Joystick* gVirtualPad;
static SDL_JoystickID gVirtualPadId;
static struct { u32 atMs; u32 holdMs; i32 button; i32 axis; } gPadScript[64];
static i32 gPadScriptCount, gPadScriptNext;
static i32 gPadScriptActive = -1;
static u32 gPadScriptUntil;

static bool SDLCALL virtualRumble(void*, Uint16 low, Uint16 high)
{
	printf("Plat(sdl3): virtual rumble %u %u\n", low, high);
	return true;
}

static void plugVirtualPad(void)
{
	if (gVirtualPad)
		return;
	SDL_VirtualJoystickDesc desc;
	SDL_INIT_INTERFACE(&desc);
	desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
	desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
	desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
	desc.name = "OpenSpidey scripted pad";
	desc.Rumble = virtualRumble;
	gVirtualPadId = SDL_AttachVirtualJoystick(&desc);
	if (gVirtualPadId)
		gVirtualPad = SDL_OpenJoystick(gVirtualPadId);
	if (!gVirtualPad)
	{
		printf("Plat(sdl3): virtual gamepad failed: %s\n", SDL_GetError());
		return;
	}
	// triggers rest at the bottom of the axis range
	SDL_SetJoystickVirtualAxis(gVirtualPad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768);
	SDL_SetJoystickVirtualAxis(gVirtualPad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768);
	SDL_UpdateJoysticks();
}

static void unplugVirtualPad(void)
{
	if (!gVirtualPad)
		return;
	SDL_CloseJoystick(gVirtualPad);
	SDL_DetachVirtualJoystick(gVirtualPadId);
	gVirtualPad = 0;
}

static void attachScriptedPad(void)
{
	const char* s = getenv("SPIDEY_PAD");
	if (!s)
		return;

	static const struct { const char* name; i32 button; i32 axis; } names[] = {
		{ "a", SDL_GAMEPAD_BUTTON_SOUTH, -1 }, { "b", SDL_GAMEPAD_BUTTON_EAST, -1 },
		{ "x", SDL_GAMEPAD_BUTTON_WEST, -1 }, { "y", SDL_GAMEPAD_BUTTON_NORTH, -1 },
		{ "back", SDL_GAMEPAD_BUTTON_BACK, -1 }, { "start", SDL_GAMEPAD_BUTTON_START, -1 },
		{ "l1", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, -1 }, { "r1", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, -1 },
		{ "l2", -1, SDL_GAMEPAD_AXIS_LEFT_TRIGGER }, { "r2", -1, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER },
		{ "up", SDL_GAMEPAD_BUTTON_DPAD_UP, -1 }, { "down", SDL_GAMEPAD_BUTTON_DPAD_DOWN, -1 },
		{ "left", SDL_GAMEPAD_BUTTON_DPAD_LEFT, -1 }, { "right", SDL_GAMEPAD_BUTTON_DPAD_RIGHT, -1 },
		{ "r3", SDL_GAMEPAD_BUTTON_RIGHT_STICK, -1 },
		{ "rright", -1, SDL_GAMEPAD_AXIS_RIGHTX }, { "rdown", -1, SDL_GAMEPAD_AXIS_RIGHTY },
		{ "unplug", -2, -1 }, { "plug", -3, -1 },
	};

	char buf[512];
	strncpy(buf, s, sizeof(buf) - 1);
	buf[sizeof(buf) - 1] = 0;
	u32 t = 0;
	for (char* tok = strtok(buf, ","); tok && gPadScriptCount < 64; tok = strtok(0, ","))
	{
		char* colon = strchr(tok, ':');
		if (!colon)
			continue;
		*colon = 0;
		t += (u32)atoi(tok);
		char* name = colon + 1;
		u32 hold = 120;
		char* colon2 = strchr(name, ':');
		if (colon2)
		{
			*colon2 = 0;
			hold = (u32)atoi(colon2 + 1);
		}
		for (u32 i = 0; i < sizeof(names) / sizeof(names[0]); i++)
		{
			if (strcmp(name, names[i].name))
				continue;
			gPadScript[gPadScriptCount].atMs = t;
			gPadScript[gPadScriptCount].holdMs = hold;
			gPadScript[gPadScriptCount].button = names[i].button;
			gPadScript[gPadScriptCount].axis = names[i].axis;
			gPadScriptCount++;
		}
	}

	plugVirtualPad();
}

static void pressScripted(i32 button, i32 axis, bool down)
{
	if (button == -2 && down)
		unplugVirtualPad();
	if (button == -3 && down)
		plugVirtualPad();
	if (!gVirtualPad || button < -1)
		return;
	if (button >= 0)
		SDL_SetJoystickVirtualButton(gVirtualPad, button, down);
	else
		// sticks rest in the middle, triggers at the bottom
		SDL_SetJoystickVirtualAxis(gVirtualPad, axis, down ? 32767 :
			(axis == SDL_GAMEPAD_AXIS_RIGHTX || axis == SDL_GAMEPAD_AXIS_RIGHTY) ? 0 : -32768);
}

static void stepScriptedPad(void)
{
	if (!gPadScriptCount)
		return;
	u32 now = (u32)SDL_GetTicks();
	// unplug and plug do not wait for a held button
	if (gPadScriptNext < gPadScriptCount && gPadScript[gPadScriptNext].button < -1 &&
		now >= gPadScript[gPadScriptNext].atMs)
	{
		pressScripted(gPadScript[gPadScriptNext++].button, -1, true);
	}
	else if (gPadScriptActive >= 0 && now >= gPadScriptUntil)
	{
		pressScripted(gPadScript[gPadScriptActive].button, gPadScript[gPadScriptActive].axis, false);
		gPadScriptActive = -1;
	}
	else if (gPadScriptActive < 0 && gPadScriptNext < gPadScriptCount &&
		now >= gPadScript[gPadScriptNext].atMs)
	{
		gPadScriptActive = gPadScriptNext++;
		gPadScriptUntil = now + gPadScript[gPadScriptActive].holdMs;
		pressScripted(gPadScript[gPadScriptActive].button, gPadScript[gPadScriptActive].axis, true);
	}
	SDL_UpdateJoysticks();
}

static SDL_Gamepad* openPad(void)
{
	if (gPad)
		return gPad;
	if (gPadChecked++ % 120)   // rescan every couple of seconds only
		return 0;
	int count = 0;
	SDL_JoystickID* ids = SDL_GetGamepads(&count);
	if (ids)
	{
		if (count > 0)
			gPad = SDL_OpenGamepad(ids[0]);
		SDL_free(ids);
	}
	if (gPad)
		printf("Plat(sdl3): gamepad %s\n", SDL_GetGamepadName(gPad));
	return gPad;
}

// DirectInput gave the game X/Y in -1000..1000 (DIPROP_RANGE in
// DXINPUT_SetupController) and a POV hat in hundredths of degrees.
i32 Plat_InputPollController(i32* x, i32* y, u32* pov, u8 buttons[32], i32* numButtons)
{
	SDL_Gamepad* pad = openPad();
	if (!pad)
	{
		*numButtons = 0;
		return 0;
	}
	if (!SDL_GamepadConnected(pad))
	{
		SDL_CloseGamepad(pad);
		gPad = 0;
		gPadInUse = false;
		*numButtons = 0;
		return 0;
	}

	*x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX) * 1000 / 32767;
	*y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY) * 1000 / 32767;

	// Button numbers that give PlayStation controls with the game's default
	// mapping (0x53C8EC): jump 3, kick 4, punch 0, web 1, aim 6, zip line 9,
	// swing 7, pause 11. Menus confirm with 3 and go back with 4.
	static const SDL_GamepadButton order[] = {
		SDL_GAMEPAD_BUTTON_WEST,           // 0 punch
		SDL_GAMEPAD_BUTTON_NORTH,          // 1 web
		SDL_GAMEPAD_BUTTON_MISC1,          // 2
		SDL_GAMEPAD_BUTTON_SOUTH,          // 3 jump
		SDL_GAMEPAD_BUTTON_EAST,           // 4 kick
		SDL_GAMEPAD_BUTTON_BACK,           // 5
		SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,  // 6 aim (or left trigger)
		SDL_GAMEPAD_BUTTON_INVALID,        // 7 swing, right trigger
		SDL_GAMEPAD_BUTTON_RIGHT_STICK,    // 8
		SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, // 9 zip line
		SDL_GAMEPAD_BUTTON_GUIDE,          // 10
		SDL_GAMEPAD_BUTTON_START,          // 11 pause
	};
	memset(buttons, 0, 32);
	for (u32 i = 0; i < sizeof(order) / sizeof(order[0]); i++)
		buttons[i] = SDL_GetGamepadButton(pad, order[i]) ? 0x80 : 0;
	buttons[6] |= SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 16000 ? 0x80 : 0;
	buttons[7] = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 16000 ? 0x80 : 0;
	buttons[8] |= SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_LEFT_STICK) ? 0x80 : 0;
	*numButtons = 12;

	i32 up = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP);
	i32 down = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
	i32 left = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
	i32 right = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
	if (up && right) *pov = 4500;
	else if (right && down) *pov = 13500;
	else if (down && left) *pov = 22500;
	else if (left && up) *pov = 31500;
	else if (up) *pov = 0;
	else if (right) *pov = 9000;
	else if (down) *pov = 18000;
	else if (left) *pov = 27000;
	else *pov = 0xFFFFFFFF;

	bool used = *pov != 0xFFFFFFFF || abs(*x) > 500 || abs(*y) > 500
		|| lookAxis(SDL_GAMEPAD_AXIS_RIGHTX) != 0.0f || lookAxis(SDL_GAMEPAD_AXIS_RIGHTY) != 0.0f;
	for (i32 i = 0; i < *numButtons; i++)
		used |= buttons[i] != 0;
	if (used)
		gPadInUse = true;
	return 1;
}

// @Bogus
static bool touchControls(void)
{
	// the touch controls of the browser version, see web_sdl.cpp
	const char* device = gPad ? SDL_GetGamepadName(gPad) : 0;
	return device && !strcmp(device, "touch controls");
}

// @Bogus
i32 Plat_InputPadInUse(void)
{
	// the pause button on the touch screen is an Escape key for the game
	return gPad && (gPadInUse || touchControls());
}

// The buttons under the right thumb. SDL knows their places, the names are
// different on every make: the lower one is A, Cross or B.
// @Bogus
static const char* faceName(SDL_GamepadButton button, const char* other)
{
	switch (SDL_GetGamepadButtonLabel(gPad, button))
	{
		case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
		case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
		case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
		case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
		case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "Cross";
		case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "Circle";
		case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "Square";
		case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "Triangle";
		default: return other;
	}
}

// @Bogus
const char* Plat_InputPadButtonName(i32 button)
{
	if (!gPad || button < 0 || button > 11)
		return 0;

	static const char* const touch[12] = { "touch Punch", "touch Web", 0, "touch Jump", "touch Kick", 0,
		"touch Aim", "touch Swing", 0, "touch Zip", 0, 0 };
	if (touchControls())
		return touch[button];

	switch (button)
	{
		case 0: return faceName(SDL_GAMEPAD_BUTTON_WEST, "X");
		case 1: return faceName(SDL_GAMEPAD_BUTTON_NORTH, "Y");
		case 3: return faceName(SDL_GAMEPAD_BUTTON_SOUTH, "A");
		case 4: return faceName(SDL_GAMEPAD_BUTTON_EAST, "B");
	}

	// 2, 5 to 11: see the order in Plat_InputPollController
	static const char* const xbox[12] = { 0, 0, "Share", 0, 0, "View", "LT", "RT", "RS", "RB", "Guide", "Start" };
	static const char* const ps3[12] = { 0, 0, 0, 0, 0, "Select", "L2", "R2", "R3", "R1", "PS", "Start" };
	static const char* const ps4[12] = { 0, 0, 0, 0, 0, "Share", "L2", "R2", "R3", "R1", "PS", "Options" };
	static const char* const ps5[12] = { 0, 0, "Mic", 0, 0, "Create", "L2", "R2", "R3", "R1", "PS", "Options" };
	static const char* const nintendo[12] = { 0, 0, "Capture", 0, 0, "Minus", "ZL", "ZR", "R Stick", "R", "Home", "Plus" };
	switch (SDL_GetGamepadType(gPad))
	{
		case SDL_GAMEPAD_TYPE_PS3: return ps3[button];
		case SDL_GAMEPAD_TYPE_PS4: return ps4[button];
		case SDL_GAMEPAD_TYPE_PS5: return ps5[button];
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return nintendo[button];
#if SDL_VERSION_ATLEAST(3, 4, 0)
		case SDL_GAMEPAD_TYPE_GAMECUBE:
		{
			static const char* const gamecube[12] = { 0, 0, 0, 0, 0, 0, "L", "R", 0, "Z", 0, "Start" };
			return gamecube[button];
		}
#endif
		case SDL_GAMEPAD_TYPE_XBOX360: return button == 5 ? "Back" : button == 2 ? 0 : xbox[button];
		default: return xbox[button];
	}
}

void Plat_InputRumble(i32 on, f32 strength)
{
	if (!gPad)
		return;
	u16 s = on ? (u16)(strength * 65535.0f) : 0;
	SDL_RumbleGamepad(gPad, s, s, on ? 60000 : 0);
}

// ----------------------------------------------------------------- sound

#define MIX_RATE 44100
#define MAX_VOICES 64

struct PlatSoundBuffer
{
	f32* samples;    // interleaved stereo, -1..1
	i32 frames;
	i32 rate;
	i32 loopStart;
};

struct PlatSoundVoice
{
	PlatSoundBuffer* buf;
	f64 pos;         // in source frames
	i32 rate;        // current playback rate in Hz
	i32 playing;
	i32 loop;
	f32 gain;        // linear
	f32 panLeft;     // linear, from the DirectSound pan value
	f32 panRight;
};

static SDL_AudioStream* gStream;
static PlatSoundVoice* gVoices[MAX_VOICES];
static SDL_Mutex* gMixLock;

static void SDLCALL mixCallback(void*, SDL_AudioStream* stream, int additional, int)
{
	i32 frames = additional / (i32)(2 * sizeof(f32));
	if (frames <= 0)
		return;
	f32* out = (f32*)calloc(frames * 2, sizeof(f32));

	SDL_LockMutex(gMixLock);
	for (i32 v = 0; v < MAX_VOICES; v++)
	{
		PlatSoundVoice* voice = gVoices[v];
		if (!voice || !voice->playing || !voice->buf)
			continue;
		PlatSoundBuffer* b = voice->buf;
		f64 step = (f64)voice->rate / MIX_RATE;
		f32 gl = voice->gain * voice->panLeft;
		f32 gr = voice->gain * voice->panRight;
		for (i32 i = 0; i < frames; i++)
		{
			i32 p = (i32)voice->pos;
			if (p >= b->frames)
			{
				if (!voice->loop)
				{
					voice->playing = 0;
					break;
				}
				voice->pos -= b->frames - b->loopStart;
				p = (i32)voice->pos;
				if (p >= b->frames)
					p = b->loopStart;
			}
			f32 frac = (f32)(voice->pos - p);
			i32 p1 = p + 1 < b->frames ? p + 1 : (voice->loop ? b->loopStart : p);
			f32 l = b->samples[p * 2] + (b->samples[p1 * 2] - b->samples[p * 2]) * frac;
			f32 r = b->samples[p * 2 + 1] + (b->samples[p1 * 2 + 1] - b->samples[p * 2 + 1]) * frac;
			out[i * 2] += l * gl;
			out[i * 2 + 1] += r * gr;
			voice->pos += step;
		}
	}
	SDL_UnlockMutex(gMixLock);

	SDL_PutAudioStreamData(stream, out, frames * 2 * sizeof(f32));
	free(out);
}

// @Bogus
i32 Plat_SndInit(void)
{
	SDL_AudioSpec spec;
	spec.format = SDL_AUDIO_F32;
	spec.channels = 2;
	spec.freq = MIX_RATE;
	gMixLock = SDL_CreateMutex();
	if (!gMixLock)
	{
		printf("Plat(sdl3): audio mixer setup failed: %s\n", SDL_GetError());
		return 0;
	}
	gStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, mixCallback, 0);
	if (!gStream)
	{
		printf("Plat(sdl3): no audio device: %s\n", SDL_GetError());
		SDL_DestroyMutex(gMixLock);
		gMixLock = 0;
		return 0;
	}
	if (!SDL_SetAudioStreamGain(gStream, Plat_AudioGain("SPIDEY_SFX_VOLUME"))
		|| !SDL_ResumeAudioStreamDevice(gStream))
	{
		printf("Plat(sdl3): audio playback setup failed: %s\n", SDL_GetError());
		SDL_DestroyAudioStream(gStream);
		gStream = 0;
		SDL_DestroyMutex(gMixLock);
		gMixLock = 0;
		return 0;
	}
	const char* driver = SDL_GetCurrentAudioDriver();
	const char* device = SDL_GetAudioDeviceName(SDL_GetAudioStreamDevice(gStream));
	printf("Plat(sdl3): audio %s, device %s, stream gain %.2f\n",
		driver ? driver : "unknown", device ? device : "unknown", SDL_GetAudioStreamGain(gStream));
	return 1;
}

void Plat_SndShutdown(void)
{
	if (gStream)
		SDL_DestroyAudioStream(gStream);
	gStream = 0;
}

PlatSoundBuffer* Plat_SndCreateBuffer(const void* pcm, i32 bytes, i32 rate, i32 channels, i32 bits)
{
	i32 bps = (bits / 8) * channels;
	if (bps <= 0)
		return 0;
	PlatSoundBuffer* b = new PlatSoundBuffer;
	b->frames = bytes / bps;
	b->rate = rate;
	b->loopStart = 0;
	b->samples = (f32*)malloc(b->frames * 2 * sizeof(f32));
	const u8* p8 = (const u8*)pcm;
	const i16* p16 = (const i16*)pcm;
	for (i32 i = 0; i < b->frames; i++)
	{
		f32 l, r;
		if (bits == 8)
		{
			l = (p8[i * channels] - 128) / 128.0f;
			r = channels > 1 ? (p8[i * channels + 1] - 128) / 128.0f : l;
		}
		else
		{
			l = p16[i * channels] / 32768.0f;
			r = channels > 1 ? p16[i * channels + 1] / 32768.0f : l;
		}
		b->samples[i * 2] = l;
		b->samples[i * 2 + 1] = r;
	}
	return b;
}

// @Ok
void Plat_SndSetLoopStart(PlatSoundBuffer* b, i32 frame)
{
	if (frame >= 0 && frame < b->frames)
		b->loopStart = frame;
}

void Plat_SndDestroyBuffer(PlatSoundBuffer* b)
{
	if (!b)
		return;
	SDL_LockMutex(gMixLock);
	for (i32 v = 0; v < MAX_VOICES; v++)
	{
		if (gVoices[v] && gVoices[v]->buf == b)
		{
			gVoices[v]->buf = 0;
			gVoices[v]->playing = 0;
		}
	}
	SDL_UnlockMutex(gMixLock);
	free(b->samples);
	delete b;
}

PlatSoundVoice* Plat_SndCreateVoice(PlatSoundBuffer* b)
{
	PlatSoundVoice* v = new PlatSoundVoice;
	v->buf = b;
	v->pos = 0.0;
	v->rate = b->rate;
	v->playing = 0;
	v->loop = 0;
	v->gain = 1.0f;
	v->panLeft = 1.0f;
	v->panRight = 1.0f;
	SDL_LockMutex(gMixLock);
	for (i32 i = 0; i < MAX_VOICES; i++)
	{
		if (!gVoices[i])
		{
			gVoices[i] = v;
			break;
		}
	}
	SDL_UnlockMutex(gMixLock);
	return v;
}

void Plat_SndDestroyVoice(PlatSoundVoice* v)
{
	if (!v)
		return;
	SDL_LockMutex(gMixLock);
	for (i32 i = 0; i < MAX_VOICES; i++)
		if (gVoices[i] == v)
			gVoices[i] = 0;
	SDL_UnlockMutex(gMixLock);
	delete v;
}

void Plat_SndPlay(PlatSoundVoice* v, i32 loop)
{
	SDL_LockMutex(gMixLock);
	v->pos = 0.0;
	v->loop = loop;
	v->playing = 1;
	SDL_UnlockMutex(gMixLock);
}

void Plat_SndStop(PlatSoundVoice* v)
{
	v->playing = 0;
}

i32 Plat_SndIsPlaying(PlatSoundVoice* v)
{
	return v->playing;
}

void Plat_SndSetVolume(PlatSoundVoice* v, i32 hundredthsDb)
{
	if (hundredthsDb > 0) hundredthsDb = 0;
	if (hundredthsDb < -10000) hundredthsDb = -10000;
	v->gain = powf(10.0f, hundredthsDb / 2000.0f);
}

void Plat_SndSetPan(PlatSoundVoice* v, i32 hundredthsDb)
{
	if (hundredthsDb < -10000) hundredthsDb = -10000;
	if (hundredthsDb > 10000) hundredthsDb = 10000;
	// DirectSound: the value is the attenuation of one channel in hundredths
	// of a decibel, negative lowers the right one, positive the left one
	v->panLeft = hundredthsDb > 0 ? powf(10.0f, -hundredthsDb / 2000.0f) : 1.0f;
	v->panRight = hundredthsDb < 0 ? powf(10.0f, hundredthsDb / 2000.0f) : 1.0f;
}

void Plat_SndSetFrequency(PlatSoundVoice* v, i32 hz)
{
	SDL_LockMutex(gMixLock);
	// DirectSound uses zero to restore the buffer's original sample rate.
	if (hz == 0 && v->buf)
		hz = v->buf->rate;
	if (hz < 100) hz = 100;
	if (hz > 200000) hz = 200000;
	v->rate = hz;
	SDL_UnlockMutex(gMixLock);
}

i32 Plat_SndGetFrequency(PlatSoundVoice* v)
{
	return v->rate;
}

i32 Plat_SndBufferRate(PlatSoundBuffer* b)
{
	return b->rate;
}
