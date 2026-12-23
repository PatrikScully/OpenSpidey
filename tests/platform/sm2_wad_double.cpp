// Stands in for platform/sm2_wad.cpp in tests and in builds of this branch
// alone. Reads CD.HED again for every call.
#include "../../src/my_types.h"
#include <cstdio>
#include <cstring>

// @Bogus
i32 Sm2_WadFind(const char* name, u32* offset, u32* size)
{
	static u8 hed[0x10000];
	FILE* file = fopen("CD.HED", "rb");
	if (!file)
		return 0;
	u32 length = fread(hed, 1, sizeof(hed) - 12, file);
	fclose(file);
	memset(hed + length, 0xFF, 12);
	for (u32 p = 0; p < length && hed[p] != 0xFF;)
	{
		const char* entry = reinterpret_cast<char*>(hed + p);
		p += (strlen(entry) + 4) & ~3u;
		if (!strcasecmp(entry, name))
		{
			memcpy(offset, hed + p, 4);
			memcpy(size, hed + p + 4, 4);
			return 1;
		}
		p += 8;
	}
	return 0;
}
