// Sound mixer levels compared with the DirectSound rules, no audio device and
// no game assets needed.
#include "../../platform/sdl3/plat_sdl3.cpp"
#include <cmath>

i32 gWideScreen;
CMenu* gPausedMenu;

// @Bogus
void Plat_MusicStop(void) {}

// @Bogus
void Plat_MovieStop(void) {}

// @Bogus
void Plat_InputMapCutsceneSkip(u8*) {}

// @Bogus
void PCINPUT_GetKeyboardMappingForAction(u32, u32*) {}

static SDL_AudioStream* gOut;
static i32 gFailed;

// @Bogus
static void mix(f32 out[2])
{
	f32 data[128 * 2];
	mixCallback(0, gOut, sizeof(data), sizeof(data));
	if (SDL_GetAudioStreamData(gOut, data, sizeof(data)) != sizeof(data))
	{
		printf("FAIL no audio data: %s\n", SDL_GetError());
		exit(1);
	}
	out[0] = data[0];
	out[1] = data[1];
}

// @Bogus
static void check(const char* name, f32 left, f32 right, const f32 got[2])
{
	bool ok = fabsf(got[0] - left) < 0.001f && fabsf(got[1] - right) < 0.001f;
	printf("%s %s: left %.4f right %.4f, expected %.4f %.4f\n",
		ok ? "PASS" : "FAIL", name, got[0], got[1], left, right);
	if (!ok)
		gFailed = 1;
}

// @Bogus
int main(void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	SDL_AudioSpec spec;
	spec.format = SDL_AUDIO_F32;
	spec.channels = 2;
	spec.freq = MIX_RATE;
	gMixLock = SDL_CreateMutex();
	gOut = SDL_CreateAudioStream(&spec, &spec);
	if (!gMixLock || !gOut)
		return 1;

	i16 pcm[512];
	for (i32 i = 0; i < 512; i++)
		pcm[i] = 16384;   // 0.5
	PlatSoundBuffer* buf = Plat_SndCreateBuffer(pcm, sizeof(pcm), MIX_RATE, 1, 16);
	PlatSoundVoice* voice = Plat_SndCreateVoice(buf);
	Plat_SndPlay(voice, 1);

	// DirectSound: pan and volume are hundredths of a decibel. A negative pan
	// lowers the right channel by that much, a positive pan the left one.
	static const struct { const char* name; i32 volume, pan; f32 left, right; } cases[] = {
		{ "full centre", 0, 0, 0.5f, 0.5f },
		{ "volume -600", -600, 0, 0.2506f, 0.2506f },
		{ "pan -2000", 0, -2000, 0.5f, 0.05f },
		{ "pan 2000", 0, 2000, 0.05f, 0.5f },
		{ "pan -325 (game pan 15)", 0, -325, 0.5f, 0.3440f },
		{ "pan -4840 (game pan 8)", 0, -4840, 0.5f, 0.0019f },
		{ "pan 6125 (game pan 25)", 0, 6125, 0.0004f, 0.5f },
		{ "pan -10000", 0, -10000, 0.5f, 0.0f },
	};
	f32 got[2];
	for (u32 i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		Plat_SndSetVolume(voice, cases[i].volume);
		Plat_SndSetPan(voice, cases[i].pan);
		mix(got);
		check(cases[i].name, cases[i].left, cases[i].right, got);
	}

	// a voice whose buffer is unloaded must not stay busy
	Plat_SndDestroyBuffer(buf);
	if (Plat_SndIsPlaying(voice))
	{
		printf("FAIL unloaded buffer: voice still reports playing\n");
		gFailed = 1;
	}
	else
		printf("PASS unloaded buffer stops the voice\n");

	Plat_SndDestroyVoice(voice);

	// 128 quiet frames once, then only the 64 loud ones
	for (i32 i = 0; i < 192; i++)
		pcm[i] = i < 128 ? 0 : 16384;
	buf = Plat_SndCreateBuffer(pcm, 192 * sizeof(i16), MIX_RATE, 1, 16);
	Plat_SndSetLoopStart(buf, 128);
	voice = Plat_SndCreateVoice(buf);
	Plat_SndPlay(voice, 1);
	mix(got);
	check("loop start, first turn", 0.0f, 0.0f, got);
	for (i32 turn = 0; turn < 4; turn++)
	{
		mix(got);
		check("loop start, later turns", 0.5f, 0.5f, got);
	}
	Plat_SndDestroyVoice(voice);
	Plat_SndDestroyBuffer(buf);
	SDL_DestroyAudioStream(gOut);
	return gFailed;
}
