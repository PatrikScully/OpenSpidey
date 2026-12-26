// Sound of Enter Electro, see sm2_audio.h.
//
// Read from SLES_036.23 with Ghidra. The PS1 functions behind this file:
//   0x8006e8d8  loads a VAB: header 0x20, 128 programs, 16 tones of 0x20 bytes
//               per program, 256 sample sizes in 8 byte units, SPU data
//   0x8006e670  loads <level>.VAB and <level>.SFX
//   0x8006f598  starts the voices, one per bit of the tone mask
//   0x80095828  note to SPU pitch
//   0x800311e4  Redbook_XAPlay with the two XA tables
//   0x80068dfc  stops the XA track at its last sector
#include "sm2_audio.h"
#include "language.h"
#include "game_id.h"
#include "plat.h"
#include "../src/DXsound.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

// platform/sm2_wad.cpp
i32 Sm2_WadFind(const char* name, u32* offset, u32* size);

extern IDirectSoundBuffer* gDxSoundBuffers[0x80];
extern SDDXSoundHolder gDxSoundHolder[0x20];

enum
{
	VAB_HEADER = 0x20,
	VAB_PROGRAM_HEADER = 0x10,
	VAB_TONES = 0x820,       // header and 128 programs of 16 bytes
	VAB_PROGRAM_SIZE = 0x200,
	VAB_TONE_SIZE = 0x20,
	VAB_SIZE_TABLE = 0x200,
	VAB_MAX_PROGRAMS = 128,
	VAB_MAX_SAMPLES = 254,

	SPU_RATE = 44100,

	BANK_SLOTS = 0x40,       // buffers per bank, same split as DXSOUND_Load
	BANK_PROGRAMS = 16,
	BANK_TONES = 16,

	XA_GROUPS = 51,
	XA_CHANNELS = 16,
	XA_BLOCK = 16,           // the tables count in blocks of 16 sectors

	EXE_LOAD = 0x80010000,
	EXE_HEADER = 0x800,
	EXE_SFX_TABLE = 0x800A85E4,
	EXE_XA_STARTS = 0x800A47F8,
	EXE_XA_LENGTHS = 0x800A48C4
};

// @Bogus
static u32 readU16(const u8* p)
{
	return p[0] | p[1] << 8;
}

// @Bogus
static u32 readU32(const u8* p)
{
	return p[0] | p[1] << 8 | p[2] << 16 | static_cast<u32>(p[3]) << 24;
}

// @Bogus
static i32 clip16(i32 value)
{
	return value < -32768 ? -32768 : value > 32767 ? 32767 : value;
}

// ----------------------------------------------------------------- decoding

// @Bogus
i32 Sm2_VabOpen(Sm2Vab* vab, const void* data, u32 size)
{
	const u8* p = static_cast<const u8*>(data);
	memset(vab, 0, sizeof(*vab));
	if (!p || size < VAB_TONES + VAB_SIZE_TABLE || memcmp(p, "pBAV", 4))
		return 0;
	i32 programs = readU16(p + 0x12);
	i32 samples = readU16(p + 0x16);
	u32 body = VAB_TONES + programs * VAB_PROGRAM_SIZE + VAB_SIZE_TABLE;
	if (programs > VAB_MAX_PROGRAMS || samples > VAB_MAX_SAMPLES || body > size)
		return 0;
	vab->data = p;
	vab->size = size;
	vab->programs = programs;
	vab->samples = samples;
	vab->body = body;
	return 1;
}

// The size table has 256 entries, but only 1..samples are filled. The rest is
// left over data on the disc.
// @Bogus
i32 Sm2_VabTone(const Sm2Vab* vab, i32 program, i32 tone, Sm2VabTone* out)
{
	if (!vab->data || program < 0 || program >= vab->programs || tone < 0 || tone >= BANK_TONES)
		return 0;
	const u8* t = vab->data + VAB_TONES + program * VAB_PROGRAM_SIZE + tone * VAB_TONE_SIZE;
	i32 sample = readU16(t + 0x16);
	if (sample < 1 || sample > vab->samples)
		return 0;
	const u8* sizes = vab->data + vab->body - VAB_SIZE_TABLE;
	u32 start = vab->body;
	for (i32 i = 0; i < sample; i++)
		start += readU16(sizes + i * 2) * 8;
	u32 bytes = readU16(sizes + sample * 2) * 8;
	if (start >= vab->size)
		return 0;
	if (bytes > vab->size - start)
		bytes = vab->size - start;
	if (bytes < 16)
		return 0;
	out->listed = tone < vab->data[VAB_HEADER + program * VAB_PROGRAM_HEADER];
	out->adpcm = vab->data + start;
	out->bytes = bytes & ~15u;
	out->centre = t[4];
	out->shift = t[5];
	out->adsr1 = readU16(t + 0x10);
	return 1;
}

static const i32 gFilter[5][2] = { { 0, 0 }, { 60, 0 }, { 115, -52 }, { 98, -55 }, { 122, -60 } };

// One nibble of SPU or XA ADPCM. hist[0] is the newer sample.
// @Bogus
static i32 adpcmSample(i32 nibble, i32 shift, i32 filter, i32 hist[2])
{
	i32 value = static_cast<i16>(nibble << 12) >> shift;
	value += (hist[0] * gFilter[filter][0] + hist[1] * gFilter[filter][1] + 32) >> 6;
	value = clip16(value);
	hist[1] = hist[0];
	hist[0] = value;
	return value;
}

// @Bogus
i32 Sm2_SpuDecode(const u8* adpcm, u32 bytes, i16* pcm, i32* loopStart)
{
	i32 count = 0, start = 0;
	i32 hist[2] = { 0, 0 };
	*loopStart = -1;
	for (u32 pos = 0; pos + 16 <= bytes; pos += 16)
	{
		const u8* block = adpcm + pos;
		i32 shift = block[0] & 15;
		i32 filter = block[0] >> 4 & 7;
		if (shift > 12)
			shift = 9;
		if (filter > 4)
			filter = 4;
		if (block[1] & 4)
			start = count;
		for (i32 i = 0; i < 28; i++)
		{
			i32 nibble = block[2 + i / 2] >> (i & 1 ? 4 : 0) & 15;
			pcm[count++] = adpcmSample(nibble, shift, filter, hist);
		}
		if (block[1] & 1)
		{
			if (block[1] & 2)
				*loopStart = start;
			break;
		}
	}
	return count;
}

// The PS1 uses two tables for the power of two, the result differs by less
// than one step of the register or 0.25 percent.
// @Bogus
i32 Sm2_SpuPitch(i32 note, i32 centre, i32 shift)
{
	f64 semitones = note - centre + shift / 128.0;
	if (semitones >= 24.0)
		return 0x3FFF;
	i32 pitch = static_cast<i32>(4096.0 * pow(2.0, semitones / 12.0) + 0.5);
	return pitch > 0x3FFF ? 0x3FFF : pitch;
}

// @Bogus
i32 Sm2_SpuPitchHz(i32 pitch)
{
	return static_cast<i32>(static_cast<f64>(pitch) * SPU_RATE / 4096.0 + 0.5);
}

// The attack runs at 44100 steps per second whatever the pitch is. Returns how
// many samples it takes. pcm can be 0 to only ask for that.
// @Bogus
i32 Sm2_SpuAttack(i16* pcm, i32 count, i32 hz, u16 adsr1)
{
	i32 shift = adsr1 >> 10 & 31;
	i32 step = 7 - (adsr1 >> 8 & 3);
	i32 wait = shift > 11 ? 1 << (shift - 11) : 1;
	if (shift < 11)
		step <<= 11 - shift;
	if (hz <= 0)
		return 0;

	i32 level = 0, ticks = 0;
	f64 done = 0.0;
	i32 i;
	for (i = 0; i < count && level < 0x7FFF; i++)
	{
		for (f64 until = (i + 1.0) * SPU_RATE / hz; done < until && level < 0x7FFF; done += 1.0)
		{
			i32 slow = (adsr1 & 0x8000) && level > 0x6000 ? wait * 4 : wait;
			if (++ticks >= slow)
			{
				ticks = 0;
				level += step;
			}
		}
		if (level > 0x7FFF)
			level = 0x7FFF;
		if (pcm)
			pcm[i] = pcm[i] * level >> 15;
	}
	return i;
}

// @Bogus
i32 Sm2_XaDecodeSector(const u8* sector, i32 hist[4], i16* pcm, i32* rate)
{
	const u8* sub = sector + 16;
	i32 stereo = sub[3] & 3;
	// submode: audio. coding: 4 bits per sample, 37800 or 18900 Hz.
	if (!(sub[2] & 4) || stereo > 1 || (sub[3] & 0x30) || (sub[3] & 0x0C) > 4)
		return 0;
	*rate = sub[3] & 4 ? 18900 : 37800;

	i32 frames = 0;
	for (i32 g = 0; g < 18; g++)
	{
		const u8* group = sector + 24 + g * 128;
		for (i32 unit = 0; unit < 8; unit++)
		{
			i32 shift = group[4 + unit] & 15;
			i32 filter = group[4 + unit] >> 4 & 3;
			if (shift > 12)
				shift = 9;
			i32 side = stereo ? unit & 1 : 0;
			i16* out = pcm + 2 * (frames + 28 * (stereo ? unit >> 1 : unit)) + side;
			for (i32 i = 0; i < 28; i++)
			{
				i32 nibble = group[16 + i * 4 + unit / 2] >> (unit & 1 ? 4 : 0) & 15;
				i32 value = adpcmSample(nibble, shift, filter, hist + side * 2);
				out[i * 2] = value;
				if (!stereo)
					out[i * 2 + 1] = value;
			}
		}
		frames += stereo ? 112 : 224;
	}
	return frames;
}

// --------------------------------------------------------------- XA tracks

static i32 gXaMix[2] = { 0x1000, 0x1000 };

// @Bogus
void Sm2_XaSetMix(i32 left, i32 right)
{
	gXaMix[0] = left;
	gXaMix[1] = right;
}

// @Bogus
void Sm2_XaGetMix(i32* left, i32* right)
{
	*left = gXaMix[0];
	*right = gXaMix[1];
}

// Reads the next sector of the channel into pcm.
// @Bogus
static i32 xaNextSector(Sm2XaStream* xa)
{
	u8 sector[SM2_XA_SECTOR];
	while (xa->file && xa->sector < xa->end)
	{
		xa->sector++;
		if (fread(sector, sizeof(sector), 1, xa->file) != 1)
			return 0;
		if (sector[17] != xa->channel)
			continue;
		i32 rate;
		i32 frames = Sm2_XaDecodeSector(sector, xa->hist, xa->pcm, &rate);
		if (!frames)
			continue;
		if (xa->rate && rate != xa->rate)
			return 0;
		xa->rate = rate;
		if (xa->mix[0] != 0x1000 || xa->mix[1] != 0x1000)
		{
			for (i32 i = 0; i < frames * 2; i++)
				xa->pcm[i] = clip16(xa->pcm[i] * xa->mix[i & 1] >> 12);
		}
		xa->have = frames * 4;
		xa->used = 0;
		return 1;
	}
	return 0;
}

// @Bogus
i32 Sm2_XaOpenFile(Sm2XaStream* xa, const char* path, u32 first, u32 end, i32 channel)
{
	memset(xa, 0, sizeof(*xa));
	xa->file = fopen(path, "rb");
	if (!xa->file)
	{
		fprintf(stderr, "Music: cannot open %s\n", path);
		return 0;
	}
	xa->sector = first;
	xa->end = end;
	xa->channel = channel;
	xa->mix[0] = gXaMix[0];
	xa->mix[1] = gXaMix[1];
	// the first sector also tells the sample rate
	if (fseek(xa->file, first * SM2_XA_SECTOR, SEEK_SET) != 0 || !xaNextSector(xa))
	{
		fprintf(stderr, "Music: no XA audio in %s at sector %u, channel %d\n", path, first, channel);
		Sm2_XaClose(xa);
		return 0;
	}
	return 1;
}

// @Bogus
i32 Sm2_XaOpen(Sm2XaStream* xa, i32 track)
{
	u32 first, end;
	memset(xa, 0, sizeof(*xa));
	if (!Sm2_XaTrack(track, &first, &end))
		return 0;
	return Sm2_XaOpenFile(xa, "COMPILED.XA", first, end, track % XA_CHANNELS);
}

// @Bogus
i32 Sm2_XaRead(Sm2XaStream* xa, void* pcm, i32 bytes)
{
	i32 done = 0;
	bytes &= ~3;
	while (done < bytes)
	{
		if (xa->used == xa->have && !xaNextSector(xa))
			break;
		i32 count = xa->have - xa->used;
		if (count > bytes - done)
			count = bytes - done;
		memcpy(static_cast<u8*>(pcm) + done, reinterpret_cast<u8*>(xa->pcm) + xa->used, count);
		xa->used += count;
		done += count;
	}
	return done;
}

// @Bogus
void Sm2_XaClose(Sm2XaStream* xa)
{
	if (xa->file)
		fclose(xa->file);
	memset(xa, 0, sizeof(*xa));
}

// ------------------------------------------------- tables in SLES_036.23

static u32 gSfxTable[64 * 3];
static i32 gXaStarts[XA_GROUPS];
static i32 gXaLengths[XA_GROUPS * XA_CHANNELS];

// @Bogus
static i32 exeRead(FILE* file, u32 address, void* out, i32 words)
{
	u8 bytes[4];
	if (fseek(file, address - EXE_LOAD + EXE_HEADER, SEEK_SET) != 0)
		return 0;
	for (i32 i = 0; i < words; i++)
	{
		if (fread(bytes, 4, 1, file) != 1)
			return 0;
		static_cast<u32*>(out)[i] = readU32(bytes);
	}
	return 1;
}

// @Bogus
static i32 exeTables(void)
{
	static i32 state;
	if (state)
		return state > 0;
	state = -1;
	FILE* file = fopen("SLES_036.23", "rb");
	u8 header[0x20];
	if (file && fread(header, sizeof(header), 1, file) == 1 &&
		!memcmp(header, "PS-X EXE", 8) && readU32(header + 0x18) == EXE_LOAD &&
		exeRead(file, EXE_SFX_TABLE, gSfxTable, 64 * 3) &&
		exeRead(file, EXE_XA_STARTS, gXaStarts, XA_GROUPS) &&
		exeRead(file, EXE_XA_LENGTHS, gXaLengths, XA_GROUPS * XA_CHANNELS))
	{
		state = 1;
		// another program version would have other data here
		for (i32 i = 0; i < XA_GROUPS; i++)
		{
			if (gXaStarts[i] < 0 || gXaStarts[i] > 0x10000 || (i && gXaStarts[i] <= gXaStarts[i - 1]))
				state = -1;
		}
		for (i32 i = 0; i < XA_GROUPS * XA_CHANNELS; i++)
		{
			if (gXaLengths[i] < -1 || gXaLengths[i] > 0x10000)
				state = -1;
		}
	}
	if (file)
		fclose(file);
	if (state < 0)
		fprintf(stderr, "SM2: no sound tables in SLES_036.23\n");
	return state > 0;
}

// @Bogus
i32 Sm2_XaTrack(i32 track, u32* first, u32* end)
{
	if (track < 0 || track >= XA_GROUPS * XA_CHANNELS || !exeTables() || gXaLengths[track] <= 0)
		return 0;
	*first = gXaStarts[track / XA_CHANNELS] * XA_BLOCK;
	*end = *first + gXaLengths[track] * XA_BLOCK;
	return 1;
}

// @Bogus
i32 Sm2_XaExists(i32 group, i32 channel)
{
	u32 first, end;
	return group >= 0 && group < XA_GROUPS && channel >= 0 && channel < XA_CHANNELS &&
		Sm2_XaTrack(group * XA_CHANNELS + channel, &first, &end);
}

// ----------------------------------------------------------- sound effects

struct Sm2Tone
{
	i32 used, loops;
	i32 slot;
	i32 centre, shift;
};

struct Sm2Voice
{
	i32 left, right, pitch, held;
};

static Sm2Tone gTones[2][BANK_PROGRAMS][BANK_TONES];
static Sm2Voice gSm2Voices[0x20];

// @Bogus
static u8* wadRead(const char* name, u32* size)
{
	u32 offset;
	if (!Sm2_WadFind(name, &offset, size) || !*size)
		return 0;
	FILE* file = fopen("CD.WAD", "rb");
	if (!file)
		return 0;
	u8* data = static_cast<u8*>(malloc(*size));
	if (data && (fseek(file, offset, SEEK_SET) != 0 || fread(data, *size, 1, file) != 1))
	{
		free(data);
		data = 0;
	}
	fclose(file);
	return data;
}

// @Bogus
i32 Sm2_SfxReadFile(const char* name, void* buffer, u32 size)
{
	u32 length;
	u8* data = wadRead(name, &length);
	if (!data || length > size)
	{
		free(data);
		return 0;
	}
	memcpy(buffer, data, length);
	free(data);
	return 1;
}

// @Bogus
i32 Sm2_SfxReadGlobalTable(u32* array)
{
	if (!exeTables())
		return 0;
	memcpy(array, gSfxTable, sizeof(gSfxTable));
	return 1;
}

// @Bogus
void Sm2_SfxUnloadBank(i32 level)
{
	i32 first = level ? BANK_SLOTS : 0;
	for (i32 i = first; i < first + BANK_SLOTS; i++)
	{
		if (gDxSoundBuffers[i])
			Plat_SndDestroyBuffer(reinterpret_cast<PlatSoundBuffer*>(gDxSoundBuffers[i]));
		gDxSoundBuffers[i] = 0;
	}
	memset(gTones[level != 0], 0, sizeof(gTones[0]));
}

// One buffer per tone: a tone has its own attack, also when it shares the
// sample. The attack must not come back in every turn of a loop, so a looped
// buffer has as many turns as the attack takes and then one at full volume,
// and only that one is played again and again.
// @Bogus
i32 Sm2_SfxLoadBank(const char* name, i32 level)
{
	Sm2_SfxUnloadBank(level);

	char file[32];
	strncpy(file, strncmp(name, "spidey.", 7) ? name : "sfx.vab", sizeof(file) - 5);
	file[sizeof(file) - 5] = 0;
	char* dot = strrchr(file, '.');
	if (dot)
		*dot = 0;
	strcat(file, ".vab");

	// "e1m0.vab" is e1m0f.vab on the French disc, thugs talk in some of them
	u32 size = 0;
	u8* data = 0;
	if (const char* suffix = Lang_Suffix())
	{
		char translated[40];
		snprintf(translated, sizeof(translated), "%.*s%c.vab", static_cast<i32>(strlen(file) - 4), file, suffix[1]);
		if (u8* bank = Lang_File(translated, &size))
		{
			data = static_cast<u8*>(malloc(size));
			if (data)
				memcpy(data, bank, size);
			delete[] bank;
		}
	}
	if (!data)
		data = wadRead(file, &size);
	Sm2Vab vab;
	if (!data || !Sm2_VabOpen(&vab, data, size))
	{
		fprintf(stderr, "SM2: no sound bank %s\n", file);
		free(data);
		return 0;
	}

	// Tones behind the count of their program are left over data, but the PS1
	// does not look at the count and e1m0.sfx uses one. They come last, so they
	// never take the place of a real tone.
	i32 slot = 0;
	for (i32 n = 0; n < BANK_PROGRAMS * 2; n++)
	{
		i32 p = n % BANK_PROGRAMS;
		for (i32 t = 0; t < BANK_TONES && slot < BANK_SLOTS; t++)
		{
			Sm2VabTone tone;
			if (!Sm2_VabTone(&vab, p, t, &tone) || tone.listed != (n < BANK_PROGRAMS))
				continue;
			i16* pcm = static_cast<i16*>(malloc(tone.bytes / 16 * 28 * sizeof(i16)));
			if (!pcm)
				continue;
			i32 loop;
			i32 count = Sm2_SpuDecode(tone.adpcm, tone.bytes, pcm, &loop);
			i32 hz = Sm2_SpuPitchHz(Sm2_SpuPitch(60, tone.centre, tone.shift));
			i32 again = 0;
			if (loop >= 0 && loop < count)
			{
				i32 attack = Sm2_SpuAttack(0, SPU_RATE * 4, hz, tone.adsr1);
				i32 turn = count - loop;
				again = loop;
				while (again < attack)
					again += turn;
				i16* longer = static_cast<i16*>(realloc(pcm, (again + turn) * sizeof(i16)));
				if (!longer)
				{
					free(pcm);
					continue;
				}
				pcm = longer;
				for (; count < again + turn; count++)
					pcm[count] = pcm[count - turn];
			}
			Sm2_SpuAttack(pcm, count, hz, tone.adsr1);
			PlatSoundBuffer* buffer = Plat_SndCreateBuffer(pcm, count * sizeof(i16), SPU_RATE, 1, 16);
			if (buffer && again)
				Plat_SndSetLoopStart(buffer, again);
			free(pcm);
			if (!buffer)
				continue;
			gDxSoundBuffers[(level ? BANK_SLOTS : 0) + slot] = reinterpret_cast<IDirectSoundBuffer*>(buffer);
			Sm2Tone* out = &gTones[level != 0][p][t];
			out->used = 1;
			out->loops = loop >= 0;
			out->slot = slot++;
			out->centre = tone.centre;
			out->shift = tone.shift;
		}
	}
	free(data);
	if (getenv("SPIDEY_TRACE_SFX"))
		fprintf(stderr, "SFX bank %s tones=%d\n", file, slot);
	return slot > 0;
}

// @Bogus
static const Sm2Tone* findTone(i32 level, i32 program, i32 tone)
{
	if (program < 0 || program >= BANK_PROGRAMS || tone < 0 || tone >= BANK_TONES)
		return 0;
	const Sm2Tone* out = &gTones[level != 0][program][tone];
	return out->used ? out : 0;
}

// @Bogus
i32 Sm2_SfxTone(i32 level, i32 program, i32 tone, i32* loops)
{
	const Sm2Tone* found = findTone(level, program, tone);
	if (!found)
		return -1;
	*loops = found->loops;
	return found->slot;
}

// @Bogus
i32 Sm2_SfxPitch(i32 level, i32 program, i32 tone, i32 note)
{
	const Sm2Tone* found = findTone(level, program, tone);
	return found ? Sm2_SpuPitch(note, found->centre, found->shift) : 0;
}

// @Bogus
i32 Sm2_SfxIsMusic(u32 sound)
{
	return sound == 4 || sound == 5 || sound == 0x1F7 || (sound >= 300 && sound <= 306);
}

// @Bogus
static void applyVoice(i32 voice)
{
	PlatSoundVoice* out = reinterpret_cast<PlatSoundVoice*>(gDxSoundHolder[voice].pDSB);
	const Sm2Voice* v = &gSm2Voices[voice];
	if (!out)
		return;
	if (v->held)
	{
		// The PS1 sets the pitch to 0. The slowest rate here is 100 Hz.
		Plat_SndSetVolume(out, -10000);
		Plat_SndSetFrequency(out, 1);
		return;
	}
	i32 loud = v->left > v->right ? v->left : v->right;
	i32 volume = -10000, pan = 0;
	if (loud > 0)
	{
		i32 soft = v->left > v->right ? v->right : v->left;
		volume = static_cast<i32>(2000.0 * log10(loud / 16383.0));
		pan = soft > 0 ? static_cast<i32>(2000.0 * log10(static_cast<f64>(soft) / loud)) : -10000;
		if (v->right > v->left)
			pan = -pan;
	}
	Plat_SndSetVolume(out, volume);
	Plat_SndSetPan(out, pan);
	Plat_SndSetFrequency(out, Sm2_SpuPitchHz(v->pitch));
}

// @Bogus
static i32 clipVolume(i32 volume)
{
	return volume < 0 ? 0 : volume > 0x3FFF ? 0x3FFF : volume;
}

// @Bogus
void Sm2_SfxStart(i32 voice, i32 left, i32 right, i32 pitch)
{
	gSm2Voices[voice].held = 0;
	gSm2Voices[voice].pitch = pitch;
	Sm2_SfxSetVolume(voice, left, right);
}

// @Bogus
void Sm2_SfxSetVolume(i32 voice, i32 left, i32 right)
{
	gSm2Voices[voice].left = clipVolume(left);
	gSm2Voices[voice].right = clipVolume(right);
	applyVoice(voice);
}

// @Bogus
void Sm2_SfxSetPitch(i32 voice, i32 pitch)
{
	gSm2Voices[voice].pitch = pitch < 1 ? 1 : pitch > 0x3FFF ? 0x3FFF : pitch;
	applyVoice(voice);
}

// @Bogus
void Sm2_SfxHold(i32 voice, i32 hold)
{
	gSm2Voices[voice].held = hold;
	applyVoice(voice);
}
