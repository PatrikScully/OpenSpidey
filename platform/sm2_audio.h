#pragma once

// Sound of Enter Electro: VAB sample banks and the XA voices and music in
// COMPILED.XA. All facts about the format come from the PS1 program
// (SLES_036.23, functions are named by address in sm2_audio.cpp).

#include "../src/my_types.h"
#include <cstdio>

// ----------------------------------------------------------------- decoding

// A checked VAB file. The data stays with the caller.
struct Sm2Vab
{
	const u8* data;
	u32 size;
	i32 programs;
	i32 samples;
	u32 body;            // first byte of the SPU data
};

struct Sm2VabTone
{
	i32 listed;          // inside the tone count of the program
	const u8* adpcm;
	u32 bytes;
	i32 centre;          // note that plays at 44100 Hz
	i32 shift;           // fine tune, 1/128 semitone
	u16 adsr1;
};

i32 Sm2_VabOpen(Sm2Vab* vab, const void* data, u32 size);
// 0 if the bank has no such tone or no data for it.
i32 Sm2_VabTone(const Sm2Vab* vab, i32 program, i32 tone, Sm2VabTone* out);

// SPU ADPCM, 16 bytes to 28 samples. pcm needs room for bytes / 16 * 28.
// Stops after the block with the end flag. Returns the number of samples.
// loopStart is the first sample of the loop, -1 if the sample plays once.
i32 Sm2_SpuDecode(const u8* adpcm, u32 bytes, i16* pcm, i32* loopStart);

// SPU pitch register, 0x1000 = 44100 Hz.
i32 Sm2_SpuPitch(i32 note, i32 centre, i32 shift);
i32 Sm2_SpuPitchHz(i32 pitch);

// Applies the attack part of the envelope to samples played at hz.
void Sm2_SpuAttack(i16* pcm, i32 count, i32 hz, u16 adsr1);

enum
{
	SM2_XA_SECTOR = 2352,
	SM2_XA_MAX_FRAMES = 4032    // sample frames of a mono sector
};

// hist holds the last two samples of the left and of the right channel, all
// zero before the first sector. pcm gets stereo frames, also for mono data.
// Returns the frame count, 0 if this is not 4 bit XA audio.
i32 Sm2_XaDecodeSector(const u8* sector, i32 hist[4], i16* pcm, i32* rate);

struct Sm2XaStream
{
	FILE* file;
	u32 sector, end;
	i32 channel;
	i32 rate;
	i32 hist[4];
	i32 mix[2];          // left and right, 0x1000 = full
	i32 have, used;      // bytes in pcm
	i16 pcm[SM2_XA_MAX_FRAMES * 2];
};

// Plays the sectors first..end-1 of a raw XA file that belong to channel.
i32 Sm2_XaOpenFile(Sm2XaStream* xa, const char* path, u32 first, u32 end, i32 channel);
// Track number of Redbook_XAPlay: group * 16 + channel.
i32 Sm2_XaOpen(Sm2XaStream* xa, i32 track);
// Reads whole stereo S16 frames. 0 at the end.
i32 Sm2_XaRead(Sm2XaStream* xa, void* pcm, i32 bytes);
void Sm2_XaClose(Sm2XaStream* xa);

// 1 if the tables in SLES_036.23 have this track.
i32 Sm2_XaTrack(i32 track, u32* first, u32* end);
i32 Sm2_XaExists(i32 group, i32 channel);
// Volume of the next track for voices with a position, 0x1000 = full.
void Sm2_XaSetMix(i32 left, i32 right);
void Sm2_XaGetMix(i32* left, i32* right);

// ------------------------------------------------------------ sound effects

// Loads the VAB that belongs to a .kat bank name. level: 1 = level bank.
i32 Sm2_SfxLoadBank(const char* name, i32 level);
void Sm2_SfxUnloadBank(i32 level);
// Reads a .sfx file. spidey.sfx is the table inside SLES_036.23, stored as
// 64 * 3 words in the form SFX_ParseSFXFile makes. Returns 0 if not found.
i32 Sm2_SfxReadFile(const char* name, void* buffer, u32 size);
i32 Sm2_SfxReadGlobalTable(u32* array);

// Buffer index inside the bank, -1 if there is no such tone.
i32 Sm2_SfxTone(i32 level, i32 program, i32 tone, i32* loops);
i32 Sm2_SfxPitch(i32 level, i32 program, i32 tone, i32 note);
// These sounds are music and follow the music volume (0x8006e9dc).
i32 Sm2_SfxIsMusic(u32 sound);

// left and right are 0..0x3FFF, pitch is the SPU register.
void Sm2_SfxStart(i32 voice, i32 left, i32 right, i32 pitch);
void Sm2_SfxSetVolume(i32 voice, i32 left, i32 right);
void Sm2_SfxSetPitch(i32 voice, i32 pitch);
void Sm2_SfxHold(i32 voice, i32 hold);
