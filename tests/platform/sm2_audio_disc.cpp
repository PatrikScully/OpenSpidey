// Runs the Enter Electro sound code over the user's own files and prints
// numbers to check by eye or script. Run it inside the games/sm2 folder:
//   sm2_audio_disc <list of .vab names> [-d <folder>]
// -d also writes every XA track as <group>_<channel>.xa (its raw sectors) and
// .pcm (our samples, S16 mono), and every tone as .adpcm and .pcm.
#include "../../platform/sm2_audio.cpp"
#include "sm2_wad_double.cpp"
// the sound banks of another language, there is none here
// @Bogus
const char* Lang_Suffix(void) { return 0; }
// @Bogus
u8* Lang_File(const char*, u32*) { return 0; }

IDirectSoundBuffer* gDxSoundBuffers[0x80];
SDDXSoundHolder gDxSoundHolder[0x20];

// @Bogus
PlatSoundBuffer* Plat_SndCreateBuffer(const void*, i32, i32, i32, i32) { return 0; }
// @Bogus
void Plat_SndDestroyBuffer(PlatSoundBuffer*) {}
// @Bogus
void Plat_SndSetVolume(PlatSoundVoice*, i32) {}
// @Bogus
void Plat_SndSetPan(PlatSoundVoice*, i32) {}
// @Bogus
void Plat_SndSetFrequency(PlatSoundVoice*, i32) {}

struct Stats
{
	i32 count, clipped, peak, jumps;
	f64 power, dc;
};

// jumps counts steps of more than half the range: decoding noise has many.
// @Bogus
static Stats measure(const i16* pcm, i32 count, i32 step)
{
	Stats s;
	memset(&s, 0, sizeof(s));
	s.count = count;
	i32 last = 0;
	for (i32 i = 0; i < count; i++)
	{
		i32 v = pcm[i * step];
		if (v == 32767 || v == -32768)
			s.clipped++;
		if (abs(v) > s.peak)
			s.peak = abs(v);
		if (abs(v - last) > 32768)
			s.jumps++;
		s.power += static_cast<f64>(v) * v;
		s.dc += v;
		last = v;
	}
	if (count)
	{
		s.power = sqrt(s.power / count);
		s.dc /= count;
	}
	return s;
}

// @Bogus
static void printStats(const char* name, const Stats& s, f64 seconds)
{
	printf("%s seconds=%.2f peak=%d rms=%.0f dc=%.0f clipped=%.5f jumps=%.5f\n", name, seconds, s.peak,
		s.power, s.dc, s.clipped / (s.count + 1e-9), s.jumps / (s.count + 1e-9));
}

// @Bogus
static void save(const char* folder, const char* name, const void* data, u32 size)
{
	char path[512];
	snprintf(path, sizeof(path), "%s/%s", folder, name);
	FILE* f = fopen(path, "ab");
	if (f)
	{
		fwrite(data, 1, size, f);
		fclose(f);
	}
}

// @Bogus
static i32 checkVab(const char* name, const char* folder)
{
	u32 size;
	u8* data = wadRead(name, &size);
	Sm2Vab vab;
	if (!data || !Sm2_VabOpen(&vab, data, size))
	{
		printf("BAD %s\n", name);
		return 0;
	}
	u32 end = vab.body;
	for (i32 i = 0; i <= vab.samples; i++)
		end += readU16(vab.data + vab.body - VAB_SIZE_TABLE + i * 2) * 8;
	i32 tones = 0, loops = 0, slow = 0;
	for (i32 p = 0; p < vab.programs; p++)
	{
		for (i32 t = 0; t < 16; t++)
		{
			Sm2VabTone tone;
			if (!Sm2_VabTone(&vab, p, t, &tone))
				continue;
			i16* pcm = static_cast<i16*>(malloc(tone.bytes / 16 * 56));
			i32 loop, count = Sm2_SpuDecode(tone.adpcm, tone.bytes, pcm, &loop);
			char label[64];
			snprintf(label, sizeof(label), "%s %s %d %d loop=%d", tone.listed ? "tone" : "leftover", name, p, t, loop);
			i32 hz = Sm2_SpuPitchHz(Sm2_SpuPitch(60, tone.centre, tone.shift));
			printStats(label, measure(pcm, count, 1), static_cast<f64>(count) / hz);
			if (folder)
			{
				snprintf(label, sizeof(label), "%s_%d_%d_%d.pcm", name, p, t, hz);
				save(folder, label, pcm, count * 2);
				strcpy(strrchr(label, '.'), ".adpcm");
				save(folder, label, tone.adpcm, count / 28 * 16);
			}
			tones++;
			loops += loop >= 0;
			if (loop >= 0 && (tone.adsr1 >> 8 & 0x7F) > 0x10)
				slow++;
			free(pcm);
		}
	}
	// every entry of the .sfx file has to find its tone
	char sfx[32];
	strcpy(sfx, name);
	strcpy(strrchr(sfx, '.'), ".sfx");
	static u8 list[0x800];
	i32 entries = 0, missing = 0;
	memset(list, 0xFF, sizeof(list));
	if (Sm2_SfxReadFile(sfx, list, sizeof(list)))
	{
		for (u8* e = list; e + 16 <= list + sizeof(list) && readU32(e) != 0xFFFFFFFF; e += 16)
		{
			Sm2VabTone tone;
			entries++;
			if (!Sm2_VabTone(&vab, e[1], e[2], &tone))
			{
				missing++;
				printf("missing %s alias %u program %d tone %d\n", sfx, readU16(e + 8), e[1], e[2]);
			}
		}
	}
	printf("bank %s end=%s tones=%d loops=%d loops_with_attack=%d sfx=%d missing=%d\n", name,
		end == size ? "exact" : "DIFFERENT", tones, loops, slow, entries, missing);
	free(data);
	return end == size;
}

// @Bogus
int main(int argc, char** argv)
{
	const char* folder = 0;
	i32 good = 0, bad = 0;
	for (i32 i = 1; i < argc; i++)
	{
		if (!strcmp(argv[i], "-d") && i + 1 < argc)
			folder = argv[++i];
	}
	for (i32 i = 1; i < argc; i++)
	{
		if (!strcmp(argv[i], "-d"))
			i++;
		else if (checkVab(argv[i], folder))
			good++;
		else
			bad++;
	}
	printf("banks good=%d bad=%d\n", good, bad);

	u32 table[64 * 3];
	if (Sm2_SfxReadGlobalTable(table))
	{
		u32 size;
		u8* data = wadRead("sfx.vab", &size);
		Sm2Vab vab;
		Sm2VabTone tone;
		i32 found = 0, missing = 0;
		if (data && Sm2_VabOpen(&vab, data, size))
		{
			for (i32 i = 0; i < 64; i++)
			{
				for (i32 t = 0; t < 16; t++)
				{
					if (table[i * 3] >> t & 1)
						Sm2_VabTone(&vab, table[i * 3] >> 16 & 0x7F, t, &tone) ? found++ : missing++;
				}
			}
		}
		printf("global sounds found=%d missing=%d\n", found, missing);
	}

	i32 tracks = 0, wrong = 0;
	f64 total = 0;
	static Sm2XaStream xa;
	for (i32 track = 0; track < XA_GROUPS * XA_CHANNELS; track++)
	{
		u32 first, end;
		if (!Sm2_XaTrack(track, &first, &end))
			continue;
		tracks++;
		if (!Sm2_XaOpen(&xa, track))
		{
			wrong++;
			continue;
		}
		i32 want = (end - first) / 16 * 4032 * 4;
		i16* pcm = static_cast<i16*>(malloc(want + 4));
		i32 bytes = Sm2_XaRead(&xa, pcm, want + 4);
		i32 rate = xa.rate;
		Sm2_XaClose(&xa);
		char label[64];
		snprintf(label, sizeof(label), "xa %02d_%02d rate=%d", track / 16, track % 16, rate);
		printStats(label, measure(pcm, bytes / 4, 2), bytes / 4.0 / rate);
		if (bytes != want)
			wrong++;
		total += bytes / 4.0 / rate;
		if (folder)
		{
			for (i32 i = 0; i < bytes / 4; i++)
				pcm[i] = pcm[i * 2];
			snprintf(label, sizeof(label), "%02d_%02d.pcm", track / 16, track % 16);
			save(folder, label, pcm, bytes / 2);
			strcpy(strrchr(label, '.'), ".xa");
			FILE* f = fopen("COMPILED.XA", "rb");
			u8 sector[SM2_XA_SECTOR];
			fseek(f, first * SM2_XA_SECTOR, SEEK_SET);
			for (u32 s = first; s < end && fread(sector, sizeof(sector), 1, f) == 1; s++)
			{
				if (sector[17] == track % 16)
					save(folder, label, sector, sizeof(sector));
			}
			fclose(f);
		}
		free(pcm);
	}
	printf("xa tracks=%d wrong=%d seconds=%.0f\n", tracks, wrong, total);
	return bad || wrong;
}
