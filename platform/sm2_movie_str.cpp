// Reads the size, length and speed of a PlayStation STR movie from its raw
// sectors. ffmpeg does the decoding, but it always reports 15 fps.
#include "sm2_movie.h"

#include <cstring>

enum
{
	STR_SECTOR = 2352,
	STR_WINDOW = 64,
	STR_SECTORS_PER_SECOND = 150 // double speed drive
};

struct StrSpan
{
	u32 firstFrame, firstSector, lastFrame, lastSector;
	u32 width, height;
	i32 found, audio;
};

// @Bogus
static u32 read16(const u8* p)
{
	return p[0] | p[1] << 8;
}

// @Bogus
static u32 read32(const u8* p)
{
	return read16(p) | read16(p + 2) << 16;
}

// @Bogus
static i32 isRawSector(const u8* p)
{
	static const u8 sync[12] = { 0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0 };
	return memcmp(p, sync, sizeof(sync)) == 0;
}

// Collects the frame starts of some sectors.
// @Bogus
static i32 scan(FILE* file, u32 start, u32 count, StrSpan* span)
{
	u8 head[44];
	for (u32 i = start; i < start + count; i++)
	{
		if (fseek(file, (long)(i * STR_SECTOR), SEEK_SET) != 0 ||
			fread(head, sizeof(head), 1, file) != 1 || !isRawSector(head))
			return 0;
		if (head[18] & 4)
		{
			span->audio = 1;
			continue;
		}
		// 0x80010160 marks video, then chunk number, chunk count, frame
		if (read32(head + 24) != 0x80010160 || read16(head + 28) != 0)
			continue;
		u32 frame = read32(head + 32);
		if (!span->found)
		{
			span->found = 1;
			span->firstFrame = frame;
			span->firstSector = i;
			span->width = read16(head + 40);
			span->height = read16(head + 42);
		}
		span->lastFrame = frame;
		span->lastSector = i;
	}
	return 1;
}

// @Bogus
i32 Str_Probe(FILE* file, u32 bytes, StrInfo* info)
{
	u8 head[16];
	if (bytes < STR_SECTOR || fseek(file, 0, SEEK_SET) != 0 ||
		fread(head, sizeof(head), 1, file) != 1)
		return 0;
	if (!isRawSector(head))
		return read32(head) == 0x80010160 ? -1 : 0;
	u32 sectors = bytes / STR_SECTOR;
	u32 window = sectors < STR_WINDOW ? sectors : STR_WINDOW;
	StrSpan span;
	memset(&span, 0, sizeof(span));
	// The first and the last sectors are enough, movies are up to 30 MB.
	if (!scan(file, 0, window, &span) || !scan(file, sectors - window, window, &span) ||
		!span.found || span.lastFrame <= span.firstFrame ||
		span.lastFrame - span.firstFrame >= sectors ||
		!span.width || span.width > 4096 || !span.height || span.height > 4096)
		return -1;
	info->width = span.width;
	info->height = span.height;
	info->frames = span.lastFrame - span.firstFrame + 1;
	info->fps = (span.lastFrame - span.firstFrame) * STR_SECTORS_PER_SECOND;
	info->fpsDen = span.lastSector - span.firstSector;
	info->audio = span.audio;
	return 1;
}
