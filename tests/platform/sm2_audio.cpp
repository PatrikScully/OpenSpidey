// Enter Electro sound code with made up VAB, XA and program files. Needs no
// game assets and no audio device. See README.md for the build command.
#include "../../src/ps2lowsfx.cpp"
#include "../../platform/sm2_audio.cpp"
#include "sm2_wad_double.cpp"
// the sound banks of another language, there is none here
const char* Lang_Suffix(void) { return 0; }
u8* Lang_File(const char*, u32*) { return 0; }
#include <cassert>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#undef assert
#define assert(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

IDirectSoundBuffer* gDxSoundBuffers[0x80];
SDDXSoundHolder gDxSoundHolder[0x20];
u8 gSfxVolArr[256];

struct TestBuffer
{
	i32 loopStart;
	i32 frames, rate;
	i16 first, second, last;
};

struct TestVoice
{
	TestBuffer* buffer;
	i32 volume, pan, hz, playing, loop;
};

static i32 gBuffers;
static u32 gAttenuation;
static i32 gNear, gFar;

// @Bogus
i32 Plat_GameId(void) { return PLAT_GAME_SM2; }
// @Bogus
PlatSoundBuffer* Plat_SndCreateBuffer(const void* pcm, i32 bytes, i32 rate, i32, i32)
{
	const i16* p = static_cast<const i16*>(pcm);
	TestBuffer* b = new TestBuffer;
	b->frames = bytes / 2;
	b->rate = rate;
	b->loopStart = 0;
	b->first = p[0];
	b->second = p[1];
	b->last = p[b->frames - 1];
	gBuffers++;
	return reinterpret_cast<PlatSoundBuffer*>(b);
}
// @Bogus
void Plat_SndSetLoopStart(PlatSoundBuffer* b, i32 frame) { reinterpret_cast<TestBuffer*>(b)->loopStart = frame; }
// @Bogus
void Plat_SndDestroyBuffer(PlatSoundBuffer* b) { delete reinterpret_cast<TestBuffer*>(b); gBuffers--; }
// @Bogus
void Plat_SndSetVolume(PlatSoundVoice* v, i32 x) { reinterpret_cast<TestVoice*>(v)->volume = x; }
// @Bogus
void Plat_SndSetPan(PlatSoundVoice* v, i32 x) { reinterpret_cast<TestVoice*>(v)->pan = x; }
// @Bogus
void Plat_SndSetFrequency(PlatSoundVoice* v, i32 x) { reinterpret_cast<TestVoice*>(v)->hz = x; }
// @Bogus
static TestVoice* voiceOf(i32 i) { return reinterpret_cast<TestVoice*>(gDxSoundHolder[i].pDSB); }

// @Bogus
void DXSOUND_Open(i32 voice, i32 asset, i32 level)
{
	TestVoice* v = new TestVoice;
	memset(v, 0, sizeof(*v));
	v->buffer = reinterpret_cast<TestBuffer*>(gDxSoundBuffers[asset + (level ? 64 : 0)]);
	assert(v->buffer);
	gDxSoundHolder[voice].pDSB = reinterpret_cast<LPDIRECTSOUNDBUFFER>(v);
}
// @Bogus
i32 DXSOUND_IsPlaying(i32 voice) { return voiceOf(voice) && voiceOf(voice)->playing; }
// @Bogus
void DXSOUND_Play(i32 voice, i32 loop) { voiceOf(voice)->playing = 1; voiceOf(voice)->loop = loop; }
// @Bogus
void DXSOUND_Stop(i32 voice) { voiceOf(voice)->playing = 0; }
// @Bogus
void DXSOUND_Close(i32 voice) { delete voiceOf(voice); gDxSoundHolder[voice].pDSB = 0; }

// The PC paths must not run at all.
// @Bogus
void DXSOUND_Load(char*) { assert(0); }
// @Bogus
void DXSOUND_Unload(char*, i32) { assert(0); }
// @Bogus
void DXSOUND_SetVolume(i32, i32) { assert(0); }
// @Bogus
void DXSOUND_SetPan(i32, i32) { assert(0); }
// @Bogus
void DXSOUND_SetPitch(i32, i32) { assert(0); }
// @Bogus
u8 FileIO_FileExists(const char*) { assert(0); return 0; }
// @Bogus
i32 FileIO_Open(const char*) { assert(0); return 0; }
// @Bogus
void FileIO_Load(void*) { assert(0); }
// @Bogus
void FileIO_Sync(void) {}
// @Bogus
i32 AUDIOGROUPS_GetGroup(char*) { assert(0); return 0; }
// @Bogus
void* DCMem_New(u32 size, i32, i32, void*, bool) { return malloc(size); }
// @Bogus
void Mem_AlignedDelete(void* memory) { free(memory); }
// @Bogus
void Mem_Delete(void* memory) { free(memory); }
// @Bogus
void DebugPrintfX(char*, ...) {}
// @Bogus
void DoAssert(u8, const char*, ...) {}
// @Bogus
i32 amHeapFree(i32) { return 0; }
// @Bogus
void Redbook_XAPause(bool) {}
// @Bogus
i32 acDspSetMixerChannel(i32, i32, i32, i32) { return 0; }
// @Bogus
i32 Rnd(i32 n) { return n - 1; }
// @Bogus
u32 Utils_CalculateSpatialAttenuation(CVector const*, i32 a, i32 b)
{
	gNear = a;
	gFar = b;
	return gAttenuation;
}

// ---------------------------------------------------------------- file makers

static u8 gVab[0x8000];
static u32 gVabSize;

// @Bogus
static void put16(u8* p, u32 v) { p[0] = v; p[1] = v >> 8; }
// @Bogus
static void put32(u8* p, u32 v) { put16(p, v); put16(p + 2, v >> 16); }

// @Bogus
static void setTone(i32 program, i32 tone, i32 sample, i32 centre, i32 shift, u32 adsr1)
{
	u8* t = gVab + 0x820 + program * 0x200 + tone * 0x20;
	t[4] = centre;
	t[5] = shift;
	put16(t + 0x10, adsr1);
	put16(t + 0x16, sample);
}

// Two programs. Sample 1: 4 blocks, plays once. Sample 2: silent block, then
// a loop of 2 blocks.
// @Bogus
static void makeVab(void)
{
	memset(gVab, 0, sizeof(gVab));
	memcpy(gVab, "pBAV", 4);
	put16(gVab + 0x12, 2);
	put16(gVab + 0x16, 2);
	gVab[0x20] = 2;
	gVab[0x30] = 2;
	setTone(0, 0, 1, 60, 0, 0x80FF);
	setTone(0, 1, 2, 72, 0, 0x80FF);
	setTone(1, 0, 1, 60, 64, 0xACFF);
	setTone(1, 1, 9, 60, 0, 0x80FF);        // no such sample
	setTone(0, 2, 1, 60, 0, 0x80FF);         // behind the tone count
	u8* sizes = gVab + 0x820 + 2 * 0x200;
	for (i32 i = 0; i < 256; i++)
		put16(sizes + i * 2, 0x1234);        // rubbish behind the used part
	put16(sizes, 0);
	put16(sizes + 2, 64 / 8);
	put16(sizes + 4, 48 / 8);
	u8* body = sizes + 0x200;
	for (i32 b = 0; b < 3; b++)
	{
		body[b * 16] = 0;                    // filter 0, shift 0
		memset(body + b * 16 + 2, 0x11, 14); // every sample 0x1000
	}
	body[2 * 16 + 1] = 1;
	memset(body + 48, 0x77, 16);
	body += 64;
	body[16 + 1] = 4;
	memset(body + 18, 0x22, 14);
	body[32 + 1] = 3;
	memset(body + 34, 0x33, 14);
	gVabSize = body + 48 - gVab;
}

// @Bogus
static void writeFile(const char* name, const void* data, u32 size)
{
	FILE* f = fopen(name, "wb");
	assert(f && fwrite(data, size, 1, f) == 1);
	fclose(f);
}

// @Bogus
static void makeXaSector(u8* s, i32 channel, i32 coding, u8 param, u8 nibbles)
{
	memset(s, 0, SM2_XA_SECTOR);
	memset(s + 1, 0xFF, 10);
	s[16] = s[20] = 1;
	s[17] = s[21] = channel;
	s[18] = s[22] = 0x64;
	s[19] = s[23] = coding;
	for (i32 g = 0; g < 18; g++)
	{
		memset(s + 24 + g * 128, param, 16);
		memset(s + 40 + g * 128, nibbles, 112);
	}
}

// ---------------------------------------------------------------------- tests

// @Bogus
static void testSpu(void)
{
	i16 pcm[28 * 4];
	i32 loop;
	u8 a[64];
	memset(a, 0, sizeof(a));
	a[0] = 0x14;                 // filter 1, shift 4
	a[2] = 0x81;                 // low nibble first: 1, then -8
	a[1] = 1;
	assert(Sm2_SpuDecode(a, 64, pcm, &loop) == 28 && loop == -1);
	assert(pcm[0] == 256);
	assert(pcm[1] == -2048 + 240);
	assert(pcm[2] == (-1808 * 60 + 32) >> 6);

	a[0] = 0x20;                 // filter 2 uses two old samples
	assert(Sm2_SpuDecode(a, 16, pcm, &loop) == 28);
	assert(pcm[0] == 4096 && pcm[1] == -32768 + ((4096 * 115 + 32) >> 6));
	i32 third = (pcm[1] * 115 - 4096 * 52 + 32) >> 6;
	assert(pcm[2] == (third < -32768 ? -32768 : third));

	a[0] = 0;                    // clipping
	memset(a + 2, 0x77, 14);
	a[16] = 0x10;
	memset(a + 18, 0x77, 14);
	a[1] = 0;
	a[17] = 3;                   // loop without a start mark: from the first
	assert(Sm2_SpuDecode(a, 64, pcm, &loop) == 56 && loop == 0);
	assert(pcm[0] == 0x7000 && pcm[29] == 32767);

	assert(Sm2_SpuPitch(60, 60, 0) == 0x1000 && Sm2_SpuPitch(48, 60, 0) == 0x800);
	assert(Sm2_SpuPitch(60, 60, 128) == Sm2_SpuPitch(61, 60, 0));
	assert(Sm2_SpuPitch(100, 60, 0) == 0x3FFF && Sm2_SpuPitchHz(0x1000) == 44100);

	static i16 loud[20000];
	for (i32 i = 0; i < 20000; i++)
		loud[i] = 32767;
	assert(Sm2_SpuAttack(0, 20000, 44100, 0xACFF) == Sm2_SpuAttack(loud, 20000, 44100, 0xACFF));
	// rate 0x2C: 7 per step to 0x6000, then four times slower
	assert(loud[0] < 16 && loud[3510] > 0x5F00 && loud[3510] < 0x6010);
	assert(loud[8000] < 32700 && loud[8300] == 32767);
	printf("PASS SPU ADPCM, pitch and attack\n");
}

// @Bogus
static void testVab(void)
{
	Sm2Vab vab;
	Sm2VabTone tone;
	makeVab();
	assert(Sm2_VabOpen(&vab, gVab, gVabSize) && vab.programs == 2 && vab.samples == 2);
	assert(Sm2_VabTone(&vab, 0, 0, &tone) && tone.bytes == 64 && tone.adpcm == gVab + vab.body);
	assert(Sm2_VabTone(&vab, 0, 1, &tone) && tone.bytes == 48 && tone.adpcm == gVab + vab.body + 64);
	assert(!Sm2_VabTone(&vab, 1, 1, &tone) && Sm2_VabTone(&vab, 0, 2, &tone) && !tone.listed && !Sm2_VabTone(&vab, 0, 5, &tone));
	assert(!Sm2_VabTone(&vab, 2, 0, &tone) && !Sm2_VabTone(&vab, 0, 16, &tone));
	assert(Sm2_VabOpen(&vab, gVab, gVabSize - 20) && Sm2_VabTone(&vab, 0, 1, &tone) && tone.bytes == 16);
	assert(!Sm2_VabOpen(&vab, gVab, 0x900) && !Sm2_VabOpen(&vab, gVab, 10));
	gVab[0] = 'x';
	assert(!Sm2_VabOpen(&vab, gVab, gVabSize));
	gVab[0] = 'p';
	printf("PASS VAB layout, rubbish sizes and cut files\n");
}

// @Bogus
static void testXa(void)
{
	static u8 file[SM2_XA_SECTOR * 48];
	static i16 pcm[SM2_XA_MAX_FRAMES * 2 * 3];
	i32 hist[4] = { 0, 0, 0, 0 }, rate = 0;

	makeXaSector(file, 0, 0, 0x04, 0x21);
	assert(Sm2_XaDecodeSector(file, hist, pcm, &rate) == 4032 && rate == 37800);
	// unit 0 is the low nibble, unit 1 the high one, 28 samples each
	assert(pcm[0] == 256 && pcm[1] == 256 && pcm[27 * 2] == 256 && pcm[28 * 2] == 512);
	makeXaSector(file, 0, 5, 0x04, 0x21);
	assert(Sm2_XaDecodeSector(file, hist, pcm, &rate) == 2016 && rate == 18900);
	assert(pcm[0] == 256 && pcm[1] == 512 && pcm[4030] == 256 && pcm[4031] == 512);
	file[18] = 0x48;
	assert(!Sm2_XaDecodeSector(file, hist, pcm, &rate));
	file[18] = 0x64;
	file[19] = 0x10;
	assert(!Sm2_XaDecodeSector(file, hist, pcm, &rate));

	// 3 blocks of 16 channels, the level tells the channel and the block
	for (i32 s = 0; s < 48; s++)
		makeXaSector(file + s * SM2_XA_SECTOR, s % 16, 0, 0x0C - s / 16, (s % 16 % 7 + 1) * 0x11);
	writeFile("COMPILED.XA", file, sizeof(file));

	static u8 exe[0x800 + 0x985E4 + 64 * 12];
	memcpy(exe, "PS-X EXE", 8);
	put32(exe + 0x18, 0x80010000);
	u8* image = exe + 0x800;
	for (i32 i = 0; i < 51; i++)
		put32(image + 0x947F8 + i * 4, i * 2);
	memset(image + 0x948C4, 0xFF, 51 * 64);
	put32(image + 0x948C4 + 3 * 4, 2);              // group 0, channel 3
	put32(image + 0x948C4 + 64 + 5 * 4, 1);         // group 1, channel 5
	put32(image + 0x985E4, 0x00000003);    // sound 1: two tones
	put32(image + 0x985E4 + 4, 0x0800003C);
	put32(image + 0x985E4 + 8, 0x2000);
	put32(image + 0x985E4 + 3 * 12, 0x00010001);   // sound 4: music
	put32(image + 0x985E4 + 3 * 12 + 4, 0x1000003C);
	writeFile("SLES_036.23", exe, sizeof(exe));

	assert(Sm2_XaExists(0, 3) && Sm2_XaExists(1, 5));
	assert(!Sm2_XaExists(0, 4) && !Sm2_XaExists(51, 0) && !Sm2_XaExists(-1, 3) && !Sm2_XaExists(0, 16));

	static Sm2XaStream xa;
	assert(!Sm2_XaOpen(&xa, 4));
	assert(Sm2_XaOpen(&xa, 3) && xa.rate == 37800);
	i32 bytes = 0, count;
	while ((count = Sm2_XaRead(&xa, reinterpret_cast<u8*>(pcm) + bytes, 1000)) != 0)
		bytes += count;
	assert(bytes == 2 * 4032 * 4);                  // block 2 is not part of it
	assert(pcm[0] == 4 && pcm[4032 * 2] == 8);
	Sm2_XaClose(&xa);

	Sm2_XaSetMix(0x800, 0);
	assert(Sm2_XaOpen(&xa, 16 + 5) && Sm2_XaRead(&xa, pcm, sizeof(pcm)) == 4032 * 4);
	assert(pcm[0] == 6 * 4 / 2 && pcm[1] == 0);
	Sm2_XaClose(&xa);
	Sm2_XaSetMix(0x1000, 0x1000);
	printf("PASS XA mono, stereo, tracks, channels and mix\n");
}

// @Bogus
static i32 playing(u32 voices, i32 index)
{
	for (i32 i = 0; i < 32; i++)
	{
		if ((voices & (1u << i)) && index-- == 0)
			return i;
	}
	return -1;
}

// @Bogus
static void testGame(void)
{
	void* memory = mmap(reinterpret_cast<void*>(0x00530000), 0x190000,
		PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	assert(memory == reinterpret_cast<void*>(0x00530000));
	G_GAMESTATE[12] = 0x4000;
	G_GAMESTATE[13] = 128;
	G_VOICE_INDEX = 1;

	// one level sound, alias 300: tone 1 of program 0, looped
	u8 sfx[36];
	memset(sfx, 0xFF, sizeof(sfx));
	put32(sfx, 0x3C0100FE);
	put32(sfx + 4, 0x10001000);
	put32(sfx + 8, 300);
	put32(sfx + 12, 0);
	put32(sfx + 16, 0x3C010100);                    // no such sample
	put32(sfx + 20, 0x10001000);
	put32(sfx + 24, 301);
	put32(sfx + 28, 0);

	static u8 wad[0x10000];
	memcpy(wad, gVab, gVabSize);
	memcpy(wad + 0x8000, sfx, sizeof(sfx));
	writeFile("CD.WAD", wad, sizeof(wad));
	u8 hed[64];
	memset(hed, 0xFF, sizeof(hed));
	memcpy(hed, "sfx.vab\0\0\0\0\0", 8);
	put32(hed + 8, 0);
	put32(hed + 12, gVabSize);
	memcpy(hed + 16, "e1m1.vab\0\0\0", 12);
	put32(hed + 28, 0);
	put32(hed + 32, gVabSize);
	memcpy(hed + 36, "e1m1.sfx\0\0\0", 12);
	put32(hed + 48, 0x8000);
	put32(hed + 52, sizeof(sfx));
	writeFile("CD.HED", hed, sizeof(hed));

	char bank[] = "spidey.kat";
	SFX_Init(bank);
	assert(gBuffers == 4 && G_SOUND_BANK.field_4 == 1);
	SFX_SpoolInLevelSFX("e1m1");
	assert(gBuffers == 8 && G_SFX_RELATED_OUT_LEVEL.field_4 == 1);

	// two tones, volume 0x800 / 0x1000 of the entry: half, 6 dB
	u32 voices = SFX_Play(1, 0x3FFF, 0);
	i32 a = playing(voices, 0), b = playing(voices, 1);
	assert(a > 0 && b > a && playing(voices, 2) < 0);
	assert(voiceOf(a)->hz == 44100 && voiceOf(b)->hz == 22050);
	assert(voiceOf(a)->volume < -590 && voiceOf(a)->volume > -610 && voiceOf(a)->pan == 0);
	assert(!voiceOf(a)->loop && voiceOf(b)->loop);
	assert(voiceOf(a)->buffer->frames == 84);       // stops at the end flag
	// the silent block and one turn, the attack is over before the loop
	assert(voiceOf(b)->buffer->frames == 84 && voiceOf(b)->buffer->first == 0);
	assert(voiceOf(b)->buffer->loopStart == 28 && voiceOf(b)->buffer->last == 0x3000);

	// level sound, half an octave up, music volume 128 of 256
	u32 music = SFX_Play(0x8000 | 300, 0x3FFF, 6);
	i32 m = playing(music, 0);
	assert(m > 0 && voiceOf(m)->hz > 31100 && voiceOf(m)->hz < 31300);
	assert(voiceOf(m)->volume < -590 && voiceOf(m)->volume > -610);
	i32 g = playing(SFX_Play(4, 0x3FFF, 0), 0);
	assert(g > 0 && voiceOf(g)->hz > 45300 && voiceOf(g)->hz < 45450 && voiceOf(g)->volume == voiceOf(m)->volume);
	assert(SFX_Play(0x8000 | 301, 0x2000, 0) == 0 && SFX_Play(0x8000 | 999, 0x2000, 0) == 0);

	// position: left only half as loud
	CVector pos;
	gAttenuation = 0x0FFF07FF;
	u32 at = SFX_PlayPos(1, &pos, 0);
	i32 p = playing(at, 0);
	assert(gNear == 0x400 && gFar == 0x2000);
	assert(voiceOf(p)->pan > 590 && voiceOf(p)->pan < 610);
	assert(voiceOf(p)->volume < -590 && voiceOf(p)->volume > -610);
	i32 q = playing(SFX_PlayPos(1, &pos, 4), 0);
	assert(voiceOf(q)->hz > 52300 && voiceOf(q)->hz < 52600);     // 3 semitones up
	q = playing(SFX_PlayPos(1, &pos, 500), 0);
	assert(voiceOf(q)->hz == 44100);                // first game value, ignored
	gAttenuation = 0;
	SFX_ModifyPos(1u << p, &pos, 0x1000);
	assert(gNear == 0x400 && gFar == 0x2000);
	assert(voiceOf(p)->volume == -10000 && voiceOf(p)->hz == 22050);

	SFX_Pause();
	assert(voiceOf(a)->hz == 1 && voiceOf(a)->volume == -10000);
	for (i32 i = 0; i < 32; i++)
	{
		if (G_SFX_ENTRIES[i].field_1A)
			Sm2_SfxHold(i, 0);
	}
	assert(voiceOf(a)->hz == 44100 && voiceOf(a)->volume > -610 && voiceOf(p)->hz == 22050);

	SFX_CloseBank(&G_SOUND_BANK);
	assert(gBuffers == 0 && !G_SFX_RELATED_OUT_LEVEL.field_4 && !G_NUM_VOICES);
	assert(SFX_Play(1, 0x2000, 0) == 0xFFFFFFFF);
	SFX_SpoolInLevelSFX("none");
	assert(gBuffers == 0 && !G_SFX_RELATED_OUT_LEVEL.field_4);
	printf("PASS banks, tone masks, volume, pan, pitch, pause and unload\n");
}

// @Bogus
int main(void)
{
	char folder[] = "/tmp/sm2-audio-XXXXXX";
	assert(mkdtemp(folder) && chdir(folder) == 0);
	testSpu();
	testVab();
	testXa();
	testGame();
	unlink("CD.HED");
	unlink("CD.WAD");
	unlink("COMPILED.XA");
	unlink("SLES_036.23");
	assert(chdir("/") == 0 && rmdir(folder) == 0);
	return 0;
}
