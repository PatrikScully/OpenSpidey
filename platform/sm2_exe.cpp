#include "sm2_exe.h"
#include "sm2_wad.h"
#include <cstdio>
#include <cstring>

static const u32 EXE_LOAD = 0x80010000u;
static const u32 EXE_HEADER = 0x800;
static const u32 EXE_MAX = 0x200000;

struct SExePart
{
	u32 base;
	u32 size;
	u8* data;
};
static SExePart gMain, gModule;

// @Bogus
static u32 exeU32(const u8* p)
{
	return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<u32>(p[3]) << 24);
}

// @Bogus
static void exePutU32(u8* p, u32 v)
{
	p[0] = static_cast<u8>(v);
	p[1] = static_cast<u8>(v >> 8);
	p[2] = static_cast<u8>(v >> 16);
	p[3] = static_cast<u8>(v >> 24);
}

// @Bogus
static void exeLoadMain(void)
{
	FILE* file = fopen("SLES_036.23", "rb");
	if (!file)
		return;
	u8 header[0x20];
	if (fread(header, sizeof(header), 1, file) == 1 && !memcmp(header, "PS-X EXE", 8) &&
		exeU32(header + 0x18) == EXE_LOAD && exeU32(header + 0x1C) <= EXE_MAX)
	{
		u32 size = exeU32(header + 0x1C);
		u8* data = new u8[size];
		if (fseek(file, EXE_HEADER, SEEK_SET) == 0 && fread(data, 1, size, file) == size)
		{
			gMain.base = EXE_LOAD;
			gMain.size = size;
			gMain.data = data;
		}
		else
			delete[] data;
	}
	fclose(file);
}

// Reloc_Load of the PS1 program (0x8001E8AC, relocation at 0x8001EEB8). Only
// whole words matter here, the other kinds are parts of instructions.
// @Bogus
static void exeLoadModule(void)
{
	u32 size = 0, relSize = 0;
	u8* data = Sm2_WadLoad("shell.bin", &size);
	u8* rel = Sm2_WadLoad("shell.rel", &relSize);
	if (data && rel)
	{
		for (u32 p = 0; p + 4 <= relSize; p += 4)
		{
			u32 entry = exeU32(rel + p);
			if (entry == 0xFFFFFFFFu)
				break;
			u32 at = entry & ~3u;
			if ((entry & 3) == 1)
				p += 4;
			else if ((entry & 3) == 0 && at + 4 <= size)
				exePutU32(data + at, exeU32(data + at) + SM2_SHELL_BASE);
		}
		gModule.base = SM2_SHELL_BASE;
		gModule.size = size;
		gModule.data = data;
		data = 0;
	}
	delete[] data;
	delete[] rel;
}

// @Bogus
const u8* Sm2_ExeData(u32 address, u32 size)
{
	const SExePart* parts[2] = { &gMain, &gModule };
	Sm2_ExeReady();
	for (i32 i = 0; i < 2; i++)
	{
		const SExePart* part = parts[i];
		if (part->data && address >= part->base && address - part->base < part->size &&
			size <= part->size - (address - part->base))
			return part->data + (address - part->base);
	}
	return 0;
}

// @Bogus
i32 Sm2_ExeWord(u32 address)
{
	const u8* p = Sm2_ExeData(address, 4);
	return p ? static_cast<i32>(exeU32(p)) : 0;
}

// @Bogus
i32 Sm2_ExeHalf(u32 address)
{
	const u8* p = Sm2_ExeData(address, 2);
	return p ? static_cast<i16>(p[0] | (p[1] << 8)) : 0;
}

// @Bogus
const char* Sm2_ExeText(u32 address)
{
	for (u32 size = 1; size < 0x1000; size++)
	{
		const u8* p = Sm2_ExeData(address, size);
		if (!p)
			break;
		if (!p[size - 1])
			return reinterpret_cast<const char*>(p);
	}
	return "";
}

// @Bogus
const char* Sm2_ExeTextAt(u32 address)
{
	return Sm2_ExeText(static_cast<u32>(Sm2_ExeWord(address)));
}

// @Bogus
i32 Sm2_ExeReady(void)
{
	static i32 state;
	if (!state)
	{
		state = -1;
		exeLoadMain();
		exeLoadModule();
		// one text of each file, another version has other data there
		if (!strcmp(Sm2_ExeTextAt(0x800A3D84), "new costume unlocked!") &&
			!strcmp(Sm2_ExeText(0x805F4638), "spidey"))
			state = 1;
		else
			puts("SM2: SLES_036.23 or shell.bin is missing or another version, using the first game's menus");
	}
	return state > 0;
}
