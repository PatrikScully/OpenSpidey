// The functions of SDL that platform/sdl3 uses, for the browser. The real SDL
// gets its events from the event loop, and the game never goes back to it.
// Here the page writes everything into gWebState, see web.h.

#include "web.h"

#include <SDL3/SDL.h>
#include <emscripten.h>

#include <cstdlib>
#include <cstring>
#include <pthread.h>
#include <unistd.h>

struct SDL_Window
{
	i32 width, height;
};
static SDL_Window gWindow;
static i32 gSamples;
static bool gRelativeMouse, gVsync = true;

bool SDL_Init(SDL_InitFlags) { return true; }
void SDL_Quit(void) {}
const char* SDL_GetError(void) { return "not possible in a browser"; }
void SDL_free(void* p) { free(p); }

// ------------------------------------------------------------------- time

Uint64 SDL_GetTicksNS(void)
{
	static f64 start = emscripten_get_now();
	return (Uint64)((emscripten_get_now() - start) * 1000000.0);
}

Uint64 SDL_GetTicks(void) { return SDL_GetTicksNS() / 1000000; }
void SDL_DelayNS(Uint64 ns) { usleep((useconds_t)(ns / 1000)); }
void SDL_DelayPrecise(Uint64 ns) { SDL_DelayNS(ns); }
void SDL_Delay(Uint32 ms) { usleep(ms * 1000); }

// ----------------------------------------------------------------- window

static void readSize(void)
{
	i32 width = Web_Get(WEB_WIDTH), height = Web_Get(WEB_HEIGHT);
	gWindow.width = width > 0 ? width : 640;
	gWindow.height = height > 0 ? height : 480;
}

SDL_Window* SDL_CreateWindow(const char*, int, int, SDL_WindowFlags)
{
	readSize();
	return &gWindow;
}

void SDL_DestroyWindow(SDL_Window*) {}

bool SDL_GetWindowSizeInPixels(SDL_Window* window, int* width, int* height)
{
	*width = window->width;
	*height = window->height;
	return true;
}

SDL_WindowFlags SDL_GetWindowFlags(SDL_Window*) { return Web_Get(WEB_FULLSCREEN) ? SDL_WINDOW_FULLSCREEN : 0; }
float SDL_GetWindowPixelDensity(SDL_Window*) { return 1.0f; }
bool SDL_SyncWindow(SDL_Window*) { return true; }
bool SDL_SetWindowSize(SDL_Window*, int, int) { return true; }
bool SDL_SetWindowPosition(SDL_Window*, int, int) { return true; }
bool SDL_SetWindowFullscreenMode(SDL_Window*, const SDL_DisplayMode*) { return true; }
const SDL_DisplayMode* SDL_GetWindowFullscreenMode(SDL_Window*) { return 0; }

bool SDL_SetWindowFullscreen(SDL_Window*, bool on)
{
	spidey_tell("fullscreen", on, 0, 0.0);
	return true;
}

SDL_DisplayID SDL_GetPrimaryDisplay(void) { return 1; }
SDL_DisplayID SDL_GetDisplayForWindow(SDL_Window*) { return 1; }

const SDL_DisplayMode* SDL_GetCurrentDisplayMode(SDL_DisplayID)
{
	static SDL_DisplayMode mode;
	mode.w = gWindow.width;
	mode.h = gWindow.height;
	mode.refresh_rate = Web_Get(WEB_REFRESH) / 1000.0f;
	return &mode;
}

const SDL_DisplayMode* SDL_GetDesktopDisplayMode(SDL_DisplayID id) { return SDL_GetCurrentDisplayMode(id); }
bool SDL_GetClosestFullscreenDisplayMode(SDL_DisplayID, int, int, float, bool, SDL_DisplayMode*) { return false; }

bool SDL_GetDisplayUsableBounds(SDL_DisplayID, SDL_Rect* out)
{
	out->x = out->y = 0;
	out->w = gWindow.width;
	out->h = gWindow.height;
	return true;
}

const char* SDL_GetCurrentVideoDriver(void) { return "browser"; }

// ----------------------------------------------------------------- OpenGL

bool SDL_GL_SetAttribute(SDL_GLAttr attribute, int value)
{
	if (attribute == SDL_GL_MULTISAMPLESAMPLES)
		gSamples = value;
	return true;
}

SDL_GLContext SDL_GL_CreateContext(SDL_Window* window)
{
	return WebGl_Start(window->width, window->height, gSamples) ? (SDL_GLContext)window : 0;
}

bool SDL_GL_DestroyContext(SDL_GLContext) { return true; }
bool SDL_GL_MakeCurrent(SDL_Window*, SDL_GLContext) { return true; }
SDL_FunctionPointer SDL_GL_GetProcAddress(const char* name) { return (SDL_FunctionPointer)WebGl_Find(name); }

bool SDL_GL_ExtensionSupported(const char* name)
{
	return !strcmp(name, "GL_EXT_texture_filter_anisotropic") && WebGl_HasAnisotropy();
}

bool SDL_GL_SetSwapInterval(int interval)
{
	gVsync = interval != 0;
	return true;
}

bool SDL_GL_GetSwapInterval(int* interval)
{
	*interval = gVsync;
	return true;
}

static bool gSizeChanged;

bool SDL_GL_SwapWindow(SDL_Window* window)
{
	static i32 sent;
	WebGl_Present();
	sent++;
	// Wait for the display like a real swap, with one picture on its way. The
	// page stops showing pictures when its tab is hidden, so not forever.
	f64 start = emscripten_get_now(), left = 100.0;
	for (i32 shown = Web_Get(WEB_SHOWN); gVsync && sent - shown > 1 && left > 0.0; shown = Web_Get(WEB_SHOWN))
	{
		Web_Wait(WEB_SHOWN, shown, left);
		left = start + 100.0 - emscripten_get_now();
	}
	i32 oldWidth = window->width, oldHeight = window->height;
	readSize();
	if (oldWidth != window->width || oldHeight != window->height)
	{
		WebGl_Resize(window->width, window->height);
		gSizeChanged = true;
	}
	return true;
}

// ----------------------------------------------------------------- events

static i32 gEventsRead;

bool SDL_PollEvent(SDL_Event* e)
{
	memset(e, 0, sizeof(*e));
	if (gSizeChanged)
	{
		gSizeChanged = false;
		e->type = SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED;
		return true;
	}
	i32 count = Web_Get(WEB_EVENT_COUNT);
	if (count - gEventsRead > WEB_EVENTS_KEPT)
		gEventsRead = count - WEB_EVENTS_KEPT;
	if (gEventsRead == count)
		return false;
	const i32* from = &gWebState[WEB_EVENTS + gEventsRead++ % WEB_EVENTS_KEPT * 4];
	switch (from[0])
	{
		case WEB_EVENT_KEY:
			e->type = from[2] ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
			e->key.scancode = (SDL_Scancode)from[1];
			e->key.down = from[2] != 0;
			e->key.repeat = (from[3] & 1) != 0;
			e->key.mod = from[3] & 2 ? SDL_KMOD_LALT : SDL_KMOD_NONE;
			break;
		case WEB_EVENT_FOCUS:
			e->type = from[1] ? SDL_EVENT_WINDOW_FOCUS_GAINED : SDL_EVENT_WINDOW_FOCUS_LOST;
			break;
		case WEB_EVENT_PAD:
			e->type = from[1] ? SDL_EVENT_GAMEPAD_ADDED : SDL_EVENT_GAMEPAD_REMOVED;
			e->gdevice.which = 1;
			break;
	}
	return true;
}

// ------------------------------------------------------ keyboard and mouse

const bool* SDL_GetKeyboardState(int* count)
{
	static bool keys[SDL_SCANCODE_COUNT];
	for (i32 i = 0; i < SDL_SCANCODE_COUNT; i++)
		keys[i] = Web_Get(WEB_KEYS + i) != 0;
	if (count)
		*count = SDL_SCANCODE_COUNT;
	return keys;
}

SDL_Window* SDL_GetKeyboardFocus(void) { return Web_Get(WEB_FOCUS) ? &gWindow : 0; }

SDL_MouseButtonFlags SDL_GetMouseState(float* x, float* y)
{
	if (x) *x = 0.0f;
	if (y) *y = 0.0f;
	return Web_Get(WEB_MOUSE_BUTTONS);
}

SDL_MouseButtonFlags SDL_GetRelativeMouseState(float* x, float* y)
{
	static i32 lastX, lastY;
	i32 nowX = Web_Get(WEB_MOUSE_X), nowY = Web_Get(WEB_MOUSE_Y);
	*x = (nowX - lastX) / 16.0f;
	*y = (nowY - lastY) / 16.0f;
	lastX = nowX;
	lastY = nowY;
	return Web_Get(WEB_MOUSE_BUTTONS);
}

bool SDL_SetWindowRelativeMouseMode(SDL_Window*, bool on)
{
	gRelativeMouse = on;
	spidey_tell("mouse", on, 0, 0.0);
	return true;
}

bool SDL_GetWindowRelativeMouseMode(SDL_Window*) { return gRelativeMouse; }

// ---------------------------------------------------------------- gamepad

SDL_JoystickID* SDL_GetGamepads(int* count)
{
	SDL_JoystickID* ids = (SDL_JoystickID*)calloc(2, sizeof(SDL_JoystickID));
	*count = Web_Get(WEB_PAD) != 0;
	ids[0] = *count;
	return ids;
}

SDL_Gamepad* SDL_OpenGamepad(SDL_JoystickID) { return (SDL_Gamepad*)&gWebState[WEB_PAD]; }
void SDL_CloseGamepad(SDL_Gamepad*) {}
bool SDL_GamepadConnected(SDL_Gamepad*) { return Web_Get(WEB_PAD) != 0; }
SDL_JoystickID SDL_GetGamepadID(SDL_Gamepad*) { return 1; }
// plat_sdl3.cpp looks for the first name
const char* SDL_GetGamepadName(SDL_Gamepad*) { return Web_Get(WEB_PAD) == WEB_PAD_TOUCH ? "touch controls" : "browser gamepad"; }

SDL_GamepadType SDL_GetGamepadType(SDL_Gamepad*)
{
	switch (Web_Get(WEB_PAD))
	{
		case WEB_PAD_PLAYSTATION: return SDL_GAMEPAD_TYPE_PS5;
		case WEB_PAD_PS4: return SDL_GAMEPAD_TYPE_PS4;
		case WEB_PAD_PS3: return SDL_GAMEPAD_TYPE_PS3;
		case WEB_PAD_NINTENDO:
		case WEB_PAD_NINTENDO_APPLE: return SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO;
		default: return SDL_GAMEPAD_TYPE_XBOXONE;
	}
}

SDL_GamepadButtonLabel SDL_GetGamepadButtonLabel(SDL_Gamepad*, SDL_GamepadButton button)
{
	// south, east, west, north
	static const SDL_GamepadButtonLabel labels[3][4] = {
		{ SDL_GAMEPAD_BUTTON_LABEL_A, SDL_GAMEPAD_BUTTON_LABEL_B, SDL_GAMEPAD_BUTTON_LABEL_X, SDL_GAMEPAD_BUTTON_LABEL_Y },
		{ SDL_GAMEPAD_BUTTON_LABEL_CROSS, SDL_GAMEPAD_BUTTON_LABEL_CIRCLE,
			SDL_GAMEPAD_BUTTON_LABEL_SQUARE, SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE },
		{ SDL_GAMEPAD_BUTTON_LABEL_B, SDL_GAMEPAD_BUTTON_LABEL_A, SDL_GAMEPAD_BUTTON_LABEL_Y, SDL_GAMEPAD_BUTTON_LABEL_X },
	};
	if (button < SDL_GAMEPAD_BUTTON_SOUTH || button > SDL_GAMEPAD_BUTTON_NORTH)
		return SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
	switch (Web_Get(WEB_PAD))
	{
		case WEB_PAD_PLAYSTATION:
		case WEB_PAD_PS4:
		case WEB_PAD_PS3: return labels[1][button];
		case WEB_PAD_NINTENDO: return labels[2][button];
		default: return labels[0][button];
	}
}

bool SDL_GetGamepadButton(SDL_Gamepad*, SDL_GamepadButton button)
{
	return button >= 0 && button < 31 && (Web_Get(WEB_PAD_BUTTONS) >> button & 1);
}

Sint16 SDL_GetGamepadAxis(SDL_Gamepad*, SDL_GamepadAxis axis)
{
	return axis >= 0 && axis < 6 ? (Sint16)Web_Get(WEB_PAD_AXES + axis) : 0;
}

bool SDL_RumbleGamepad(SDL_Gamepad*, Uint16 low, Uint16, Uint32 ms)
{
	static i32 last = -1;
	if (last != low)
		spidey_tell("rumble", ms, 0, low / 65535.0);
	last = low;
	return true;
}

// SPIDEY_PAD needs a virtual gamepad, there is none
SDL_JoystickID SDL_AttachVirtualJoystick(const SDL_VirtualJoystickDesc*) { return 0; }
bool SDL_DetachVirtualJoystick(SDL_JoystickID) { return false; }
SDL_Joystick* SDL_OpenJoystick(SDL_JoystickID) { return 0; }
void SDL_CloseJoystick(SDL_Joystick*) {}
bool SDL_SetJoystickVirtualAxis(SDL_Joystick*, int, Sint16) { return false; }
bool SDL_SetJoystickVirtualButton(SDL_Joystick*, int, bool) { return false; }
void SDL_UpdateJoysticks(void) {}

// ------------------------------------------------------------------ sound

struct SDL_Mutex
{
	pthread_mutex_t mutex;
};

SDL_Mutex* SDL_CreateMutex(void)
{
	SDL_Mutex* m = new SDL_Mutex;
	pthread_mutex_init(&m->mutex, 0);
	return m;
}

void SDL_DestroyMutex(SDL_Mutex* m) { delete m; }
void SDL_LockMutex(SDL_Mutex* m) { pthread_mutex_lock(&m->mutex); }
void SDL_UnlockMutex(SDL_Mutex* m) { pthread_mutex_unlock(&m->mutex); }

// One stream, the mixer of the game. A thread keeps the ring in gWebState
// filled, and site/audio.js plays it.
struct SDL_AudioStream
{
	SDL_AudioStreamCallback mix;
	void* user;
	f32 gain;
	pthread_t thread;
	volatile bool stop, on;
};

static const i32 AUDIO_AHEAD = 2048;	// 46 ms

static void* audioThread(void* argument)
{
	SDL_AudioStream* s = (SDL_AudioStream*)argument;
	while (!s->stop)
	{
		i32 waiting = gWebState[WEB_AUDIO_WRITTEN] - Web_Get(WEB_AUDIO_READ);
		if (s->on && waiting < AUDIO_AHEAD)
			s->mix(s->user, s, (AUDIO_AHEAD - waiting) * 8, (AUDIO_AHEAD - waiting) * 8);
		else
			usleep(4000);
	}
	return 0;
}

SDL_AudioStream* SDL_OpenAudioDeviceStream(SDL_AudioDeviceID, const SDL_AudioSpec* spec, SDL_AudioStreamCallback mix, void* user)
{
	if (!mix)
		return 0;
	SDL_AudioStream* s = new SDL_AudioStream;
	s->mix = mix;
	s->user = user;
	s->gain = 1.0f;
	s->stop = s->on = false;
	spidey_tell("audio", spec->freq, 0, 0.0);
	if (pthread_create(&s->thread, 0, audioThread, s))
	{
		delete s;
		return 0;
	}
	return s;
}

void SDL_DestroyAudioStream(SDL_AudioStream* s)
{
	s->stop = true;
	pthread_join(s->thread, 0);
	delete s;
}

bool SDL_ResumeAudioStreamDevice(SDL_AudioStream* s) { return s->on = true; }
float SDL_GetAudioStreamGain(SDL_AudioStream* s) { return s->gain; }
SDL_AudioDeviceID SDL_GetAudioStreamDevice(SDL_AudioStream*) { return 1; }
const char* SDL_GetAudioDeviceName(SDL_AudioDeviceID) { return "browser"; }
const char* SDL_GetCurrentAudioDriver(void) { return "browser"; }

bool SDL_SetAudioStreamGain(SDL_AudioStream* s, float gain)
{
	s->gain = gain;
	return true;
}

// two floats per frame, the format plat_sdl3.cpp asks for
bool SDL_PutAudioStreamData(SDL_AudioStream* s, const void* data, int bytes)
{
	const f32* from = (const f32*)data;
	f32* ring = (f32*)&gWebState[WEB_AUDIO];
	i32 written = gWebState[WEB_AUDIO_WRITTEN], frames = bytes / 8;
	for (i32 i = 0; i < frames; i++)
	{
		u32 at = (u32)(written + i) % WEB_AUDIO_FRAMES * 2;
		ring[at] = from[i * 2] * s->gain;
		ring[at + 1] = from[i * 2 + 1] * s->gain;
	}
	__atomic_store_n(&gWebState[WEB_AUDIO_WRITTEN], written + frames, __ATOMIC_SEQ_CST);
	return true;
}
