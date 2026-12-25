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
static void readFolder(const char* variable, char* path, u32 room)
{
	const char* value = getenv(variable);
	if (!value || !value[0] || strlen(value) >= room - 1)
		return;
	strcpy(path, value);
	char last = path[strlen(path) - 1];
	if (last != '/' && last != '\\')
		strcat(path, "/");
}

// @Bogus
const char* Plat_BaseDir(void)
{
	static char path[1024];
	static i32 ready;
	if (!ready)
	{
		ready = 1;
		readFolder("SPIDEY_BASE_DIR", path, sizeof(path));
	}
	return path;
}

// @Bogus
const char* Plat_Ps1Dir(void)
{
	static char path[1024];
	static i32 ready;
	if (!ready)
	{
		ready = 1;
		if (!PLAT_IS_SM2)
			readFolder("SPIDEY_PS1_DIR", path, sizeof(path));
	}
	return path;
}
