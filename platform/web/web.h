#pragma once

#ifndef PLAT_WEB_H
#define PLAT_WEB_H

#include "../../src/my_types.h"

// The game runs in a worker and never goes back to the event loop of the
// browser, so the page writes input and sizes straight into this block. The
// page is site/app.js, it has the same numbers.
enum EWebState
{
	WEB_WIDTH,			// size of the picture in real pixels
	WEB_HEIGHT,
	WEB_SHOWN,			// pictures the page has shown
	WEB_REFRESH,		// of the display, in 1/1000 Hz
	WEB_FULLSCREEN,
	WEB_FOCUS,
	WEB_MOUSE_X,		// movement since the start, in 1/16 pixels
	WEB_MOUSE_Y,
	WEB_MOUSE_BUTTONS,	// left 1, middle 2, right 4
	WEB_MOVIE_DONE,		// number of the last movie that ended
	WEB_VOICE_DONE,
	WEB_PAD,			// EWebPad, 0 without a gamepad
	WEB_PAD_BUTTONS,	// bits by SDL_GamepadButton
	WEB_PAD_AXES,		// six, by SDL_GamepadAxis
	WEB_EVENT_COUNT = WEB_PAD_AXES + 6,
	WEB_AUDIO_READ,		// stereo frames since the start
	WEB_AUDIO_WRITTEN,
	WEB_MOVIE_FAILED,	// number of the last movie that could not play

	WEB_KEYS = 64,		// by SDL_Scancode
	WEB_EVENTS = WEB_KEYS + 512,
	WEB_AUDIO = 1024,

	WEB_EVENTS_KEPT = 64,	// four numbers each
	WEB_AUDIO_FRAMES = 8192,
	WEB_STATE_SIZE = WEB_AUDIO + WEB_AUDIO_FRAMES * 2,
};

// which names the buttons have
enum EWebPad
{
	WEB_PAD_TOUCH = 1,
	WEB_PAD_XBOX,
	WEB_PAD_PLAYSTATION,
	WEB_PAD_NINTENDO,
	WEB_PAD_NINTENDO_APPLE,		// Safari, its first button is the one with the A
	WEB_PAD_PS4,
	WEB_PAD_PS3,
};

enum EWebEvent
{
	WEB_EVENT_KEY = 1,		// scancode, down, bits: repeat 1, alt 2
	WEB_EVENT_FOCUS,		// 1 or 0
	WEB_EVENT_PAD,			// 1 or 0
};

extern i32 gWebState[WEB_STATE_SIZE];

static inline i32 Web_Get(i32 index)
{
	return __atomic_load_n(&gWebState[index], __ATOMIC_SEQ_CST);
}

// waits until the number is not the old one any more, or for that many ms
void Web_Wait(i32 index, i32 old, f64 ms);

// gl_compat.cpp
i32 WebGl_Start(i32 width, i32 height, i32 samples);
void WebGl_Resize(i32 width, i32 height);
void WebGl_Present(void);
i32 WebGl_Samples(void);
void* WebGl_Find(const char* name);
bool WebGl_HasAnisotropy(void);

// library_spidey.js
extern "C"
{
	i32 spidey_gl_create(i32 width, i32 height);
	void spidey_gl_resize(i32 width, i32 height);
	i32 spidey_gl_extension(const char* name);
	void spidey_present(void);
	// what: see the switch in site/app.js
	void spidey_tell(const char* what, i32 a, i32 b, f64 c);
	// starts a movie or a voice, file is below assets/
	void spidey_play(const char* what, i32 number, const char* file, f64 volume, f64 left, f64 right);
	void spidey_save(const char* path, const void* data, i32 size);
	// downloads data.pkr, and CD.WAD for the second game
	void spidey_prepare_files(i32 archive, void (*ready)(void));
	// which: 0 = data.pkr, 1 = CD.WAD
	void spidey_register_backend(void* backend, i32 which);
}

#endif
