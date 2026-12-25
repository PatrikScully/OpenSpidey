// Stream the original Bink and PlayStation STR files through ffmpeg. Pipes and
// the audio queue bound decoded memory to one video frame and 250 ms of sound.
#include "plat.h"
#include "decoder_process.h"
#include "sm2_movie.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>

typedef PlatDecoder MovieDecoder;

struct MovieState
{
	MovieDecoder video, audio;
	char path[PLAT_DECODER_PATH_SIZE];
	u8* pixels;
	u32 width, height, fps, fpsDen, frames;
	u32 frame, filled, frameBytes, startedAt, openedAt, lastDataAt, traceAt;
	i32 started, audioEnded, audioEnabled, videoEnded, trace;
	i32 holdLast, holding;
	i32 audioSkip;   // bytes to drop from the sound, below 0 is silence to add
};

static MovieState gMovie;
// sound file and offset for the next movie, see Plat_MovieSetSound
static char gSoundPath[1024];
static i32 gSoundOffset;
i32 gPlatPlayAnyMovie;

// @Bogus
static void stopDecoder(MovieDecoder* decoder)
{
	Plat_DecoderStop(decoder);
}

// @Bogus
static i32 startDecoder(MovieDecoder* decoder, const char* path, i32 audio)
{
	const char* videoArgs[] = { "ffmpeg", "-nostdin", "-hide_banner", "-loglevel", "error",
		"-threads", "1", "-i", path, "-map", "0:v:0", "-an", "-threads", "1",
		"-fps_mode", "passthrough", "-pix_fmt", "bgra", "-f", "rawvideo", "pipe:1", 0 };
	const char* audioArgs[] = { "ffmpeg", "-nostdin", "-hide_banner", "-loglevel", "error",
		"-threads", "1", "-i", path, "-map", "0:a:0", "-vn", "-ac", "2", "-ar", "44100",
		"-f", "s16le", "pipe:1", 0 };
	return Plat_DecoderStart(decoder, audio ? audioArgs : videoArgs);
}

// @Bogus
void Plat_MovieStop(void)
{
	// No decoder owns fd 0 before the first movie is opened.
	if (gMovie.video.pid)
		stopDecoder(&gMovie.video);
	if (gMovie.audio.pid)
		stopDecoder(&gMovie.audio);
	Plat_MovieAudio(PLAT_MOVIE_AUDIO_CLOSE, 0, 0);
	Plat_MovieDrawFrame(0, 0, 0);
	if (gMovie.path[0])
		Plat_DecoderRemove(gMovie.path);
	free(gMovie.pixels);
	memset(&gMovie, 0, sizeof(gMovie));
#ifndef _WIN32
	gMovie.video.fd = gMovie.audio.fd = -1;
#endif
}

// @Bogus
void Plat_MovieSetSound(const char* path, i32 offset)
{
	snprintf(gSoundPath, sizeof(gSoundPath), "%s", path);
	gSoundOffset = offset;
}

// The scene with Thor from the website of Activision, a QuickTime file. There is
// only this one, so its size is enough to know it.
enum { THOR_BYTES = 4717862, THOR_WIDTH = 240, THOR_HEIGHT = 180, THOR_FPS = 15, THOR_FRAMES = 1140 };

// Start the decoders for path. name is only for the log.
// @Bogus
static i32 startMovie(const char* name, const char* path, i32 audio)
{
	gMovie.frameBytes = gMovie.width * gMovie.height * 4;
	gMovie.pixels = (u8*)malloc(gMovie.frameBytes);
	gMovie.audioEnded = !audio;
	gMovie.trace = getenv("SPIDEY_TRACE_MOVIES") != 0;
	if (!gMovie.pixels || !startDecoder(&gMovie.video, path, 0))
	{
		Plat_MovieStop();
		return 0;
	}
	if (audio)
	{
		gMovie.audioEnabled = Plat_MovieAudio(PLAT_MOVIE_AUDIO_OPEN, 0, 0);
		if (gSoundPath[0])
			gMovie.audioSkip = gSoundOffset * 441 / 10 * 4;
		if (!startDecoder(&gMovie.audio, gSoundPath[0] ? gSoundPath : path, 1))
		{
			Plat_MovieStop();
			return 0;
		}
	}
	if (gSoundPath[0])
		fprintf(stderr, "Movie: sound from %s, %d ms\n", gSoundPath, gSoundOffset);
	gSoundPath[0] = 0;
	gMovie.openedAt = gMovie.lastDataAt = Plat_Ticks();
	fprintf(stderr, "Movie: %s, %ux%u, %u/%u fps, %u frames\n",
		name, gMovie.width, gMovie.height, gMovie.fps, gMovie.fpsDen, gMovie.frames);
	return 1;
}

// @Bogus
void Plat_MovieHoldLast(void)
{
	gMovie.holdLast = 1;
}

// @Bogus
i32 Plat_MovieHolding(void)
{
	return gMovie.holding;
}

// @Bogus
i32 Plat_MovieOpen(const char* path, u32 offset, u32 bytes)
{
	Plat_MovieStop();
	if (!gPlatPlayAnyMovie && getenv("SPIDEY_SKIP_MOVIES") && atoi(getenv("SPIDEY_SKIP_MOVIES")))
		return 0;
	FILE* source = fopen(path, "rb");
	if (!source)
	{
		fprintf(stderr, "Movie: cannot open %s: %s\n", path, strerror(errno));
		return 0;
	}
	if (!bytes)
	{
		fseek(source, 0, SEEK_END);
		long size = ftell(source);
		if (size < 44 || size > 0x7FFFFFFF)
		{
			fclose(source);
			return 0;
		}
		bytes = (u32)size;
	}
	if (!offset && bytes == THOR_BYTES)
	{
		fclose(source);
		gMovie.width = THOR_WIDTH;
		gMovie.height = THOR_HEIGHT;
		gMovie.fps = THOR_FPS;
		gMovie.fpsDen = 1;
		gMovie.frames = THOR_FRAMES;
		return startMovie(path, path, 1);
	}
	StrInfo str;
	i32 isStr = offset ? 0 : Str_Probe(source, bytes, &str);
	if (isStr)
	{
		fclose(source);
		if (isStr < 0)
		{
			fprintf(stderr, "Movie: %s is damaged or has no raw 2352 byte sectors\n", path);
			return 0;
		}
		gMovie.width = str.width;
		gMovie.height = str.height;
		gMovie.fps = str.fps;
		gMovie.fpsDen = str.fpsDen;
		gMovie.frames = str.frames;
		// A loose file, ffmpeg can read it in place.
		return startMovie(path, path, str.audio);
	}
	u32 header[11];
	if (fseek(source, offset, SEEK_SET) != 0 || bytes < sizeof(header) ||
		fread(header, sizeof(header), 1, source) != 1 ||
		memcmp(header, "BIK", 3) != 0 || !header[2] || header[2] > 1000000 ||
		!header[5] || header[5] > 4096 || !header[6] || header[6] > 4096 ||
		!header[7] || !header[8] || header[10] > 256 || header[1] > bytes - 8)
	{
		fprintf(stderr, "Movie: invalid Bink header in %s\n", path);
		fclose(source);
		return 0;
	}
	FILE* output = Plat_DecoderTemp(gMovie.path, "spidey-movie");
	if (!output)
	{
		fclose(source);
		Plat_MovieStop();
		return 0;
	}
	fseek(source, offset, SEEK_SET);
	u8 chunk[65536];
	u32 left = bytes;
	while (left)
	{
		u32 count = left < sizeof(chunk) ? left : sizeof(chunk);
		if (fread(chunk, 1, count, source) != count || fwrite(chunk, 1, count, output) != count)
			break;
		left -= count;
	}
	fclose(source);
	i32 closed = fclose(output);
	if (left || closed != 0)
	{
		Plat_MovieStop();
		return 0;
	}
	gMovie.width = header[5];
	gMovie.height = header[6];
	gMovie.fps = header[7];
	gMovie.fpsDen = header[8];
	gMovie.frames = header[2];
	return startMovie(path, gMovie.path, header[10] != 0);
}

// @Bogus
static void feedMovieAudio(void)
{
	if (gMovie.audioEnded)
		return;
	i32 queued = Plat_MovieAudio(PLAT_MOVIE_AUDIO_QUEUED, 0, 0);
	if (queued < 0)
		queued = 0;
	u8 pcm[8192];
	while (gMovie.audioSkip < 0)
	{
		i32 count = -gMovie.audioSkip < (i32)sizeof(pcm) ? -gMovie.audioSkip : sizeof(pcm);
		memset(pcm, 0, count);
		if (gMovie.audioEnabled)
			Plat_MovieAudio(PLAT_MOVIE_AUDIO_QUEUE, pcm, count);
		gMovie.audioSkip += count;
		queued += count;
	}
	while (queued < 44100)
	{
		i32 room = (44100 - queued) & ~3;
		if (room <= 0)
			break;
		if (gMovie.audioSkip && room > gMovie.audioSkip)
			room = gMovie.audioSkip;
		i32 count = Plat_DecoderRead(&gMovie.audio, pcm, room < sizeof(pcm) ? room : sizeof(pcm));
		if (count == 0 || (count < 0 && errno != EAGAIN && errno != EINTR))
		{
			gMovie.audioEnded = 1;
			break;
		}
		if (count < 0)
			break;
		if (gMovie.audioSkip)
		{
			gMovie.audioSkip -= count;
			continue;
		}
		if (gMovie.audioEnabled)
			Plat_MovieAudio(PLAT_MOVIE_AUDIO_QUEUE, pcm, count);
		queued += count;
	}
}

// @Bogus
i32 Plat_MovieNextFrame(void)
{
	if (!gMovie.pixels || !Plat_Yield())
	{
		Plat_MovieStop();
		return 0;
	}
	feedMovieAudio();
	if (gMovie.holding)
	{
		Plat_MovieDrawFrame(gMovie.pixels, gMovie.width, gMovie.height);
		Plat_Sleep(15);
		return 1;
	}
	u32 now = Plat_Ticks();
	while (gMovie.filled < gMovie.frameBytes && !gMovie.videoEnded)
	{
		i32 count = Plat_DecoderRead(&gMovie.video, gMovie.pixels + gMovie.filled,
			gMovie.frameBytes - gMovie.filled);
		if (count == 0 || (count < 0 && errno != EAGAIN && errno != EINTR))
		{
			gMovie.videoEnded = 1;
			break;
		}
		if (count < 0)
		{
			// A frame is much bigger than the pipe buffer. Keep reading while
			// the decoder writes, one buffer per call was too slow for 30
			// frames per second.
			if (errno != EAGAIN || (u32)(Plat_Ticks() - now) >= 20)
				break;
			Plat_DecoderWait(&gMovie.video, 5);
			continue;
		}
		gMovie.filled += count;
		gMovie.lastDataAt = now;
	}
	if (!gMovie.started && gMovie.filled == gMovie.frameBytes &&
		(gMovie.audioEnded || !gMovie.audioEnabled ||
		 Plat_MovieAudio(PLAT_MOVIE_AUDIO_QUEUED, 0, 0) >= 17640))
	{
		gMovie.started = 1;
		gMovie.startedAt = now;
		Plat_MovieAudio(PLAT_MOVIE_AUDIO_START, 0, 0);
	}
	f64 elapsed = (u32)(now - gMovie.startedAt);
	f64 frameTime = (f64)gMovie.frame * 1000.0 * gMovie.fpsDen / gMovie.fps;
	if (gMovie.started && elapsed >= frameTime && gMovie.filled == gMovie.frameBytes)
	{
		Plat_MovieDrawFrame(gMovie.pixels, gMovie.width, gMovie.height);
		gMovie.filled = 0;
		gMovie.frame++;
		if (gMovie.trace && (gMovie.frame == 1 || (u32)(now - gMovie.traceAt) >= 1000))
		{
			fprintf(stderr, "MOVIE frame=%u/%u time=%.0f audio=%d\n", gMovie.frame,
				gMovie.frames, elapsed, Plat_MovieAudio(PLAT_MOVIE_AUDIO_QUEUED, 0, 0));
			gMovie.traceAt = now;
		}
	}
	if ((gMovie.videoEnded && (!gMovie.started || elapsed >= frameTime)) ||
		(!gMovie.started && (u32)(now - gMovie.openedAt) > 10000) ||
		(gMovie.started && gMovie.frame < gMovie.frames &&
		 gMovie.filled < gMovie.frameBytes && (u32)(now - gMovie.lastDataAt) > 10000))
	{
		if (gMovie.frame != gMovie.frames)
			fprintf(stderr, "Movie: decoder stopped at frame %u of %u\n", gMovie.frame, gMovie.frames);
		else if (gMovie.holdLast)
		{
			gMovie.holding = 1;
			return 1;
		}
		Plat_MovieStop();
		return 0;
	}
	Plat_Sleep(2);
	return 1;
}

// @Bogus
void Plat_MovieSetVolume(i32 volume)
{
	if (volume < 0) volume = 0;
	if (volume > 255) volume = 255;
	Plat_MovieAudio(PLAT_MOVIE_AUDIO_VOLUME, 0, volume);
}
