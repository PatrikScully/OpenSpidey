#pragma once

// Phase 2 platform API. The DirectX translation units (DXsound.cpp,
// DXinit.cpp, SpideyDX.cpp, PCTex.cpp, PCTimer.cpp) call these from their
// SPIDEY_STANDALONE branches instead of DirectDraw/D3D7/DirectInput/
// DirectSound. One backend is linked in: platform/null (headless, no-op
// renderer, scripted input) or platform/sdl3 (SDL3 + OpenGL).
//
// Plain C-style functions on purpose: the callers are 1999 C++ compiled as
// MSVC6 code on Windows, this header must stay trivial for them too.

#ifndef PLAT_H
#define PLAT_H

#include "../src/my_types.h"

struct SDXPolyField;

// ---------------------------------------------------------------- window

// Creates the window and the renderer. Returns 0 on failure.
i32 Plat_Init(i32 width, i32 height, i32 fullscreen);
void Plat_Shutdown(void);
// Pumps events. Returns 0 when the user asked to quit.
i32 Plat_Yield(void);
u32 Plat_Ticks(void);   // milliseconds
void Plat_Sleep(u32 ms);

// Camera yaw last set by mouse or right stick look, -1 before the first one.
// While the camera still has it, camera.cpp keeps Spidey's legs in view.
extern i32 gPlatManualCamYaw;

// Set while a level is drawn. The picture may then be wider than 4:3, and
// gPlatWideScale says how much (1.0 is the original width).
extern i32 gPlatWideScene;
// The same for the Enter Electro menus and pictures.
extern i32 gPlatWideMenu;
extern f32 gPlatWideScale;

// FPS of the display when the swap waits for it, else 0.
f32 Plat_GfxSyncRate(void);

// ----------------------------------------------------------------- timer

// Calls fn(user) every periodUs microseconds from a separate thread, like
// the Win32 multimedia timer PCTimer.cpp uses. Returns a handle, 0 on error.
typedef void (*PlatTimerFn)(void* user);
u32 Plat_TimerStart(u32 periodUs, PlatTimerFn fn, void* user);
void Plat_TimerStop(u32 handle);

// -------------------------------------------------------------- graphics

// Texture pixel formats the game produces (see PCTex.cpp, gPcTexContainer).
enum PlatTexFormat
{
	PLAT_TEX_RGB565 = 0,
	PLAT_TEX_ARGB1555 = 1,
	PLAT_TEX_ARGB4444 = 2,
	PLAT_TEX_ARGB8888 = 3,
};

struct PlatTexture;

PlatTexture* Plat_TexCreate(i32 width, i32 height, PlatTexFormat format);
// pitch in bytes. Uploads the whole image.
void Plat_TexUpload(PlatTexture*, const void* pixels, i32 pitch);
void Plat_TexDestroy(PlatTexture*);
// The checksum of the texture in the level file. It says if a surface is shiny.
void Plat_TexSetChecksum(PlatTexture*, u32 checksum);

// Frame
void Plat_GfxBeginScene(u32 clearColorARGB, i32 clearDepth);
void Plat_GfxEndScene(void);
void Plat_GfxFlip(void);

// State. Values follow the D3D7 numbers the game already uses so the
// DXsound.cpp callers stay one to one.
enum { PLAT_BLEND_SUBTRACT = 6 };                   // Enter Electro: takes the colour away
void Plat_GfxSetBlendMode(u32 gameBlendMode);      // 0..6, DXPOLY_SetBlendMode
void Plat_GfxSetDepthTest(i32 enable);             // D3DRENDERSTATE_ZENABLE
void Plat_GfxSetDepthWrite(i32 enable);            // D3DRENDERSTATE_ZWRITEENABLE
void Plat_GfxSetDepthFunc(u32 d3dCmpFunc);         // D3DCMP_* 1..8
void Plat_GfxSetFilter(i32 bilinear);
void Plat_GfxSetAddress(u32 d3dU, u32 d3dV);       // D3DTADDRESS_WRAP=1, CLAMP=3
void Plat_GfxSetTexAlpha(i32 modulateAlpha);       // D3DTSS_ALPHAOP modulate(4)/selectarg1(3)
void Plat_GfxSetTexture(PlatTexture*);             // 0 = untextured
void Plat_GfxSetFog(i32 enable, u32 colorRGB, f32 start, f32 end);

// One pre-transformed triangle fan (x, y in pixels, z in 0..1, rhw, ARGB, u, v).
void Plat_GfxDrawFan(const SDXPolyField* verts, i32 count);

// Marks what the game draws now. DXPOLY_DrawPoly keeps the mark with every poly
// and Plat_GfxSetPolyMark gets it back when the poly is drawn.
enum EPlatPolyMark
{
	PLAT_POLY_NORMAL = 0,
	PLAT_POLY_PANEL_LEFT = 1,	// moves to the left edge of a wide picture
	PLAT_POLY_PANEL_RIGHT = 2,	// moves to the right edge
	PLAT_POLY_SMOKE = 3,		// fades where it touches a surface
	PLAT_POLY_CASTER = 4,		// a character, throws a shadow
	PLAT_POLY_CASTER_PLAYER = 5,	// the same for Spider-Man, who floats a bit
	PLAT_POLY_WORLD = 6,		// the level itself
	PLAT_POLY_SIGN = 7			// a pointer for the player, gives no light
};
extern i32 gPlatPolyMark;
// The game draws characters a bit nearer to the camera than they are. This is
// the factor on 1 / distance of the model that is drawn now.
extern f32 gPlatPolyNearScale;
void Plat_GfxSetPolyMark(i32 mark);

// Smoother light for the next fan. Set by PCGfx_ClipSendIndexedVertList for
// the solid polys of models, kind goes back to 0 after the fan.
enum EPlatSmooth
{
	PLAT_SMOOTH_NONE = 0,
	PLAT_SMOOTH_QUAD = 1,	// the light of four corners spread over a quad
	PLAT_SMOOTH_LIT = 2		// lights worked out for every pixel
};
struct SPlatSmooth
{
	i32 kind;
	f32 at[4][4];			// for every vertex. QUAD: place in the quad, LIT: normal, fog
	f32 corner[4][3];		// QUAD: colors
	f32 light[3][3];		// LIT: directions, in the space of the normals
	f32 color[3][3];		// LIT: r, g, b for every light
	f32 ambient[3];
	f32 fogColor[3];
	f32 power;				// LIT: brightness setting, an exponent
};
extern SPlatSmooth gPlatSmooth;
bool Plat_GfxHasSmoothLight(void);

#ifdef SPIDEY_STANDALONE
struct PlatMarkPolys
{
	i32 mOld;
	PlatMarkPolys(i32 mark) : mOld(gPlatPolyMark) { gPlatPolyMark = mark; }
	~PlatMarkPolys() { gPlatPolyMark = mOld; }
};
#endif

// Extra lighting for levels. Shadows go after the solid polys, the glow goes
// before the panel. focal is the focal length in pixels of the 640x480 picture.
// Shadows of the PLAT_POLY_CASTER polys drawn since the last call. The light
// direction is in camera space: x right, y up, z into the picture. down is the way to the
// ground, one unit long. rhwScale / rhw is the distance of a vertex.
void Plat_GfxCastShadows(f32 rhwScale, f32 focal, const f32* light, const f32* down);
bool Plat_GfxHasCastShadows(void);
// Shadows of the level itself. The level is sent once with Begin, Face and End,
// and again when something in it changed. Then every frame asks for the
// shadows. axes is the world to camera matrix of the game (rows of four, y
// points down), light is the direction in the world.
struct SPlatWorldPoint
{
	f32 x, y, z, u, v;
};
bool Plat_GfxHasWorldShadows(void);
bool Plat_GfxWorldChanged(u32 key);
void Plat_GfxWorldBegin(void);
void Plat_GfxWorldFace(PlatTexture* texture, const SPlatWorldPoint* corners);	// four, like the game sends a quad
void Plat_GfxWorldEnd(u32 key);
void Plat_GfxWorldShadows(f32 rhwScale, f32 focal, const f32* light, const f32* axes);
// Shiny floors and water mirror what is in the picture. down as above.
void Plat_GfxReflections(f32 nearPlane, f32 depthRange, f32 rhwScale, f32 focal, const f32* down);
// Fire, explosions and energy light up what is near them. AddLight takes a
// see-through poly that adds light, Lights draws them all.
bool Plat_GfxHasLights(void);
void Plat_GfxAddLight(const SDXPolyField* verts, i32 count, PlatTexture* texture, f32 rhwScale, f32 focal);
void Plat_GfxLights(f32 nearPlane, f32 depthRange, f32 focal);
// All effects that need the solid polys of this frame are done.
void Plat_GfxSolidDone(void);
void Plat_GfxContactShadows(f32 nearPlane, f32 depthRange, f32 focal);
// Levels without fog of the game. up is the world's up direction seen from the
// camera (x right, y up, z forward). ground is for the mist at the foot of the
// buildings, 0 for none: the way up from the street, which may be a slope, and
// the height of the camera above it.
// foot: what is below the painted sky, 0 for the clear color.
struct SPlatSkyFoot
{
	f32 color[2][3];	// the second one is on the side of the sun
	f32 sun[3];			// direction like up
	f32 from, to;		// sine of the angle below the horizon, start and full
	bool alone;			// the level has fog of the game, so no haze on it
	// Buildings that end above the mist get it higher up. A place in the world
	// is dot(axis, point seen from the camera) + axis[3], for x and for z.
	enum { MAX_RAISED = 4 };
	i32 numRaised;
	f32 axisX[4], axisZ[4];
	f32 raised[MAX_RAISED][4];		// x from, x to, z from, z to
	f32 raisedBy[MAX_RAISED];
};
void Plat_GfxHaze(f32 nearPlane, f32 depthRange, f32 rhwScale, f32 focal, const f32* up, const f32* ground, const SPlatSkyFoot* foot);
// The glow is the light that the see-through polys add between these two calls,
// and a little of everything that is bright.
// after the painted city, before all that is closer
void Plat_GfxCityMist(void);
void Plat_GfxGlowStart(void);
void Plat_GfxGlow(void);

// Size of the picture on the screen, in real pixels.
void Plat_GfxOutputSize(i32* width, i32* height);
// Reads back the frame as 24 bit BGR rows, top down. Returns 0 if unsupported.
i32 Plat_GfxReadPixels(u8* dstBGR, i32 width, i32 height);

// ----------------------------------------------------------------- input

// Keyboard state indexed by DirectInput DIK_* scancode, 0x80 bit = down,
// same contract as DXINPUT_PollKeyboard / gKeyState.
void Plat_InputPollKeyboard(u8 dikState[256]);
// Escape feeds the original skip action during an in-engine scene.
void Plat_InputMapCutsceneSkip(u8 dikState[256]);
// Test aid: random play input behind SPIDEY_FUZZ (see platform/fuzz.cpp).
void Plat_InputFuzz(u8 dikState[256], u32 nowMs);
// The SPIDEY_SCRIPT command "shots" asks for a picture of this frame.
int Plat_ScriptShot(u32 nowMs);
// Relative mouse motion since the last call, 3 buttons (0x80 = down).
void Plat_InputPollMouse(i32* dx, i32* dy, u8 buttons[3]);
// Game controller. Returns 0 if none. Axes are -1000..1000 (the DIPROP_RANGE
// DXINPUT_SetupController asks DirectInput for), pov is a DirectInput POV
// (0xFFFFFFFF centred, else hundredths of degrees).
i32 Plat_InputPollController(i32* x, i32* y, u32* pov, u8 buttons[32], i32* numButtons);
void Plat_InputRumble(i32 on, f32 strength);
// The player used the gamepad last, not the keyboard or the mouse.
i32 Plat_InputPadInUse(void);
// What is printed on a button of Plat_InputPollController, for example "A",
// "Cross" or "RT". 0 without a gamepad or for a button it does not know.
const char* Plat_InputPadButtonName(i32 button);
// The same for a text on the screen, in the language of the game.
const char* Plat_InputPadButtonText(i32 button);
// The gamepad button of an action (0x10 jump, 0x20 kick...) for a text on the
// screen. 0 when the text should have the key.
const char* Plat_InputPromptName(u32 action);
// "press enter to continue." and "press esc key" with the gamepad button.
const char* Plat_InputPromptText(const char* text);

// ----------------------------------------------------------------- sound

struct PlatSoundBuffer;    // a loaded static sample (DXSOUND buffer)
struct PlatSoundVoice;     // a playing instance (DXSOUND holder)

i32 Plat_SndInit(void);
void Plat_SndShutdown(void);
// PCM only. channels 1/2, bits 8/16.
PlatSoundBuffer* Plat_SndCreateBuffer(const void* pcm, i32 bytes, i32 rate, i32 channels, i32 bits);
// A looped sound plays from its start once, then from this frame on.
void Plat_SndSetLoopStart(PlatSoundBuffer*, i32 frame);
void Plat_SndDestroyBuffer(PlatSoundBuffer*);
PlatSoundVoice* Plat_SndCreateVoice(PlatSoundBuffer*);
void Plat_SndDestroyVoice(PlatSoundVoice*);
void Plat_SndPlay(PlatSoundVoice*, i32 loop);
void Plat_SndStop(PlatSoundVoice*);
i32 Plat_SndIsPlaying(PlatSoundVoice*);
void Plat_SndSetVolume(PlatSoundVoice*, i32 hundredthsDb);  // DirectSound scale, 0 .. -10000
void Plat_SndSetPan(PlatSoundVoice*, i32 hundredthsDb);     // -10000 .. 10000
void Plat_SndSetFrequency(PlatSoundVoice*, i32 hz);
i32 Plat_SndGetFrequency(PlatSoundVoice*);
i32 Plat_SndBufferRate(PlatSoundBuffer*);

// ---------------------------------------------------------------- movies

// Bink files are decoded by the ffmpeg executable. offset/bytes select a
// stored file inside media.pkr; bytes == 0 selects a loose file.
// SPIDEY_SKIP_MOVIES does not apply while this is set (movie viewer)
extern i32 gPlatPlayAnyMovie;
i32 Plat_MovieOpen(const char* path, u32 offset, u32 bytes);
// Sound for the next movie from another file. offset is how much later (in ms)
// things happen in that file.
void Plat_MovieSetSound(const char* path, i32 offset);
i32 Plat_MovieNextFrame(void);
// Keep showing the last frame of the open movie until Plat_MovieStop.
void Plat_MovieHoldLast(void);
i32 Plat_MovieHolding(void);  // 1 once all frames were shown
void Plat_MovieStop(void);
void Plat_MovieSetVolume(i32 volume);  // 0..255

// Backend movie sinks. PCM is stereo S16 at 44100 Hz. Queue size is bytes.
enum PlatMovieAudioOp
{
	PLAT_MOVIE_AUDIO_OPEN,
	PLAT_MOVIE_AUDIO_CLOSE,
	PLAT_MOVIE_AUDIO_QUEUE,
	PLAT_MOVIE_AUDIO_QUEUED,
	PLAT_MOVIE_AUDIO_START,
	PLAT_MOVIE_AUDIO_VOLUME,
};
i32 Plat_MovieAudio(PlatMovieAudioOp op, const void* pcm, i32 value);
void Plat_MovieDrawFrame(const u8* bgra, i32 width, i32 height);

// Bink voice playback is independent of FMV and sound effect channels.
i32 Plat_MusicOpen(const char* path, u32 offset, u32 bytes);
// Enter Electro: a track of COMPILED.XA, numbered group * 16 + channel.
i32 Plat_MusicOpenXa(i32 track);
// Sectors first..end-1 of a raw XA file.
i32 Plat_MusicOpenXaFile(const char* path, u32 first, u32 end, i32 channel);
i32 Plat_MusicIsPlaying(void);
void Plat_MusicStop(void);
void Plat_MusicPause(i32 paused);
void Plat_MusicSetVolume(i32 volume); // Bink scale, 32768 is full volume.

enum PlatMusicAudioOp
{
	PLAT_MUSIC_AUDIO_OPEN,     // value: sample rate, 0 is 44100
	PLAT_MUSIC_AUDIO_CLOSE,
	PLAT_MUSIC_AUDIO_QUEUE,
	PLAT_MUSIC_AUDIO_QUEUED,
	PLAT_MUSIC_AUDIO_START,
	PLAT_MUSIC_AUDIO_PAUSE,
	PLAT_MUSIC_AUDIO_VOLUME,
	PLAT_MUSIC_AUDIO_FLUSH,
};
i32 Plat_MusicAudio(PlatMusicAudioOp op, const void* pcm, i32 value);

#endif
