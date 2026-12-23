// Movies and voices. Browsers have no Bink, so prepare_assets.py converts the
// files before, and the page plays them. The name of a converted file is its
// place in the original archive.

#include "web.h"
#include "../plat.h"
#include "../sdl3/audio_settings.h"

#include <cstdlib>

i32 gPlatPlayAnyMovie;

static i32 gMovie, gVoice;	// numbers of the last ones, 0 = none yet
static bool gMovieOn;

static bool plays(i32 number, i32 done)
{
	return number && Web_Get(done) < number;
}

// @Bogus
i32 Plat_MovieOpen(const char*, u32 offset, u32 bytes)
{
	Plat_MovieStop();
	if (!gPlatPlayAnyMovie && getenv("SPIDEY_SKIP_MOVIES") && atoi(getenv("SPIDEY_SKIP_MOVIES")))
		return 0;
	if (!bytes)
		return 0;
	gMovieOn = true;
	spidey_tell("movie", ++gMovie, offset, Plat_AudioGain(0));
	return 1;
}

// @Bogus
i32 Plat_MovieNextFrame(void)
{
	if (!gMovieOn)
		return 0;
	if (!Plat_Yield() || !plays(gMovie, WEB_MOVIE_DONE))
	{
		Plat_MovieStop();
		return 0;
	}
	Plat_Sleep(5);
	return 1;
}

// @Bogus
void Plat_MovieStop(void)
{
	if (gMovieOn)
		spidey_tell("movie stop", gMovie, 0, 0.0);
	gMovieOn = false;
}

// @Bogus
void Plat_MovieSetVolume(i32 volume)
{
	if (volume < 0) volume = 0;
	if (volume > 255) volume = 255;
	if (gMovieOn)
		spidey_tell("movie volume", gMovie, 0, volume / 255.0f * Plat_AudioGain(0));
}

// @Bogus
i32 Plat_MusicOpen(const char*, u32 offset, u32 bytes)
{
	Plat_MusicStop();
	if (!bytes)
		return 0;
	spidey_tell("voice", ++gVoice, offset, Plat_AudioGain("SPIDEY_MUSIC_VOLUME"));
	return 1;
}

// @Bogus
i32 Plat_MusicIsPlaying(void) { return plays(gVoice, WEB_VOICE_DONE); }

// @Bogus
void Plat_MusicStop(void)
{
	if (!plays(gVoice, WEB_VOICE_DONE))
		return;
	spidey_tell("voice stop", gVoice, 0, 0.0);
	__atomic_store_n(&gWebState[WEB_VOICE_DONE], gVoice, __ATOMIC_SEQ_CST);
}

// @Bogus
void Plat_MusicPause(i32 paused)
{
	if (Plat_MusicIsPlaying())
		spidey_tell("voice pause", gVoice, paused != 0, 0.0);
}

// @Bogus
void Plat_MusicSetVolume(i32 volume)
{
	if (volume < 0)
		volume = 0;
	if (Plat_MusicIsPlaying())
		spidey_tell("voice volume", gVoice, 0, volume / 32768.0f * Plat_AudioGain("SPIDEY_MUSIC_VOLUME"));
}
