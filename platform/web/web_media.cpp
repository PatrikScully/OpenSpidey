// Movies and voices. Browsers have no Bink, so prepare_assets.py converts the
// files before, and the page plays them. The name of a converted file is its
// place in the original archive. The movies of Enter Electro keep their names,
// its voices have the number of the track. The PlayStation version of the first
// game has its own movies too. A dubbed language has all of this once more in
// its own folder, its voices have the place in COMPILED.XA in the name.

#include "web.h"
#include "../plat.h"
#include "../sdl3/audio_settings.h"
#include "../game_id.h"
#include "../sm2_audio.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

i32 gPlatPlayAnyMovie;

static i32 gMovie, gVoice;	// numbers of the last ones, 0 = none yet
static bool gMovieOn, gHoldLast, gHolding;

static char gDubbed[1024];	// disc file with the sound of the next movie

// Folder of a language on the server. Enter Electro has its own.
#define LANGUAGE_MEDIA (PLAT_IS_SM2 ? "lang/sm2/%.2s/media/" : "lang/%.2s/media/")

// "<folder>/fr/CINEMAS/L1M1.STR" becomes lang/fr/media/<prefix>l1m1.webm. False
// when the path is not in the folder of a language.
// @Bogus
static bool languageMovie(const char* path, const char* prefix, char file[64])
{
	const char* folder = strstr(path, "/CINEMAS/");
	if (!folder)
		folder = strstr(path, "/HEADLINE/");
	if (!folder || folder - path < 3 || folder[-3] != '/')
		return false;
	const char* name = strchr(folder + 1, '/') + 1;
	i32 start = snprintf(file, 64, LANGUAGE_MEDIA, folder - 2);
	start += snprintf(file + start, 64 - start, "%s", prefix);
	i32 length = start + snprintf(file + start, 64 - start, "%.*s.webm", (i32)strcspn(name, "."), name);
	for (i32 i = start; i < length; i++)
		file[i] = tolower(file[i]);
	return true;
}

static bool plays(i32 number, i32 done)
{
	return number && Web_Get(done) < number;
}

// @Bogus
i32 Plat_MovieOpen(const char* path, u32 offset, u32 bytes)
{
	Plat_MovieStop();
	if (!gPlatPlayAnyMovie && getenv("SPIDEY_SKIP_MOVIES") && atoi(getenv("SPIDEY_SKIP_MOVIES")))
		return 0;
	char file[64], dubbed[1024];
	snprintf(dubbed, sizeof(dubbed), "%s", gDubbed);
	gDubbed[0] = 0;
	if ((PLAT_IS_PS1 || PLAT_IS_SM2) && !bytes && languageMovie(path, PLAT_IS_SM2 ? "" : "ps1-", file))
		;	// the movie of the disc of that language
	else if (PLAT_IS_SM2 || (PLAT_IS_PS1 && !bytes))
	{
		// CINEMAS/E1M0.STR is media/e1m0.webm. HL_E1M0 is in the table of the
		// program, but not on the English disc.
		const char* name = strrchr(path, '/');
		if (!name || !strcmp(name, "/HL_E1M0.STR"))
			return 0;
		i32 length = snprintf(file, sizeof(file), "%s/media%.*s.webm", PLAT_IS_SM2 ? "sm2" : "ps1", (i32)strcspn(name, "."), name);
		for (i32 i = 0; i < length; i++)
			file[i] = tolower(file[i]);
	}
	else
	{
		if (!bytes)
			return 0;
		if (!languageMovie(dubbed, "", file))
			snprintf(file, sizeof(file), "media/movie-%u.webm", offset);
	}
	gMovieOn = true;
	spidey_play("movie", ++gMovie, file, Plat_AudioGain(0), 1.0, 1.0);
	return 1;
}

// prepare_assets.py already put the sound in its place
// @Bogus
void Plat_MovieSetSound(const char* path, i32)
{
	snprintf(gDubbed, sizeof(gDubbed), "%s", path);
}

// @Bogus
i32 Plat_MovieNextFrame(void)
{
	if (!gMovieOn)
		return 0;
	bool ended = !plays(gMovie, WEB_MOVIE_DONE);
	// the page keeps showing the last frame
	gHolding = ended && gHoldLast && Web_Get(WEB_MOVIE_FAILED) != gMovie;
	if (!Plat_Yield() || (ended && !gHolding))
	{
		Plat_MovieStop();
		return 0;
	}
	Plat_Sleep(gHolding ? 15 : 5);
	return 1;
}

// @Bogus
void Plat_MovieHoldLast(void) { gHoldLast = true; }

// @Bogus
i32 Plat_MovieHolding(void) { return gHolding; }

// @Bogus
void Plat_MovieStop(void)
{
	if (gMovieOn)
		spidey_tell("movie stop", gMovie, 0, 0.0);
	gMovieOn = gHoldLast = gHolding = false;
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
	char file[64];
	snprintf(file, sizeof(file), "media/voice-%u.mp3", offset);
	spidey_play("voice", ++gVoice, file, Plat_AudioGain("SPIDEY_MUSIC_VOLUME"), 1.0, 1.0);
	return 1;
}

// @Bogus
i32 Plat_MusicOpenXa(i32 track)
{
	Plat_MusicStop();
	if (!Sm2_XaExists(track >> 4, track & 15))
		return 0;
	char file[64];
	snprintf(file, sizeof(file), "sm2/media/voice-%d.mp3", track);
	i32 left, right;
	Sm2_XaGetMix(&left, &right);
	spidey_play("voice", ++gVoice, file, Plat_AudioGain("SPIDEY_MUSIC_VOLUME"), left / 4096.0, right / 4096.0);
	return 1;
}

// @Bogus
i32 Plat_MusicOpenXaFile(const char* path, u32 first, u32, i32 channel)
{
	Plat_MusicStop();
	const char* name = strrchr(path, '/');
	if (!name || name - path < 3)
		return 0;
	char file[64];
	i32 length = snprintf(file, sizeof(file), LANGUAGE_MEDIA, name - 2);
	snprintf(file + length, sizeof(file) - length, "voice-%u-%d.mp3", first, channel);
	i32 left = 4096, right = 4096;
	if (PLAT_IS_SM2)
		Sm2_XaGetMix(&left, &right);
	spidey_play("voice", ++gVoice, file, Plat_AudioGain("SPIDEY_MUSIC_VOLUME"), left / 4096.0, right / 4096.0);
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
