#include "game_id.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

// Read during static initialization too, so nothing here may depend on
// another file's constructors.

// @Bogus
i32 Plat_GameId(void)
{
	static i32 game;
	if (!game)
	{
		const char* name = getenv("SPIDEY_GAME");
		game = name && strcmp(name, "sm2") == 0 ? PLAT_GAME_SM2 : PLAT_GAME_SM1;
	}
	return game;
}

// @Bogus
const char* Plat_BaseDir(void)
{
	static char path[1024];
	static i32 ready;
	if (!ready)
	{
		ready = 1;
		const char* base = getenv("SPIDEY_BASE_DIR");
		if (base && base[0] && strlen(base) < sizeof(path) - 1)
		{
			strcpy(path, base);
			char last = path[strlen(path) - 1];
			if (last != '/' && last != '\\')
				strcat(path, "/");
		}
	}
	return path;
}
