// Start of the browser version: gets the big game files, then runs the normal
// main().
// Saves go to the page, where the player can download them.

#include "web.h"
#include "../game_id.h"

#include <emscripten.h>
#include <emscripten/threading.h>
#include <emscripten/wasmfs.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

i32 gWebState[WEB_STATE_SIZE];

extern "C" EMSCRIPTEN_KEEPALIVE i32* spidey_state(void) { return gWebState; }

void Web_Wait(i32 index, i32 old, f64 ms)
{
	if (Web_Get(index) == old)
		emscripten_futex_wait(&gWebState[index], old, ms);
}

int SpideyMain_Standalone(int argc, char** argv);	// main_standalone.cpp

// @Bogus
static void createFile(const char* path, i32 which)
{
	backend_t backend = wasmfs_create_jsimpl_backend();
	spidey_register_backend(backend, which);
	i32 file = wasmfs_create_file(path, 0777, backend);
	if (file < 0)
		printf("Plat(web): cannot create %s\n", path);
	else
		close(file);
}

// @Bogus
static void ready(void)
{
	createFile("/data.pkr", 0);
	if (PLAT_IS_SM2)
		createFile("/CD.WAD", 1);
	else if (PLAT_IS_PS1)
		createFile("/ps1/CD.WAD", 1);	// the page makes the folder
	spidey_tell("started", 0, 0, 0.0);
	static char name[] = "spider";
	static char* arguments[] = { name, 0 };
	exit(SpideyMain_Standalone(1, arguments));
}

// @Bogus
int main(void)
{
	spidey_prepare_files(PLAT_IS_SM2 ? 1 : PLAT_IS_PS1 ? 2 : 0, ready);
	emscripten_exit_with_live_runtime();
	return 0;
}

// The page ends this thread and all others, so nothing is cleaned up here.
// (--wrap, like the functions below)
extern "C" void __wrap_exit(int code)
{
	spidey_tell("ended", code, 0, 0.0);
	emscripten_exit_with_live_runtime();
}

// The files that belong to the player. Each game has its own save. The linker sends all fopen and
// fclose calls here (--wrap).
extern "C" FILE* __real_fopen(const char* path, const char* mode);
extern "C" int __real_fclose(FILE* file);

static struct { FILE* file; const char* path; } gWritten[3] = {
	{ 0, "save/SPIDRMAN.DAT" }, { 0, "save/SPIDRMN2.DAT" }, { 0, "Spidey.cfg" }
};

extern "C" FILE* __wrap_fopen(const char* path, const char* mode)
{
	FILE* file = __real_fopen(path, mode);
	for (i32 i = 0; file && i < 3; i++)
		if (strchr(mode, 'w') && !strcasecmp(path, gWritten[i].path))
			gWritten[i].file = file;
	return file;
}

extern "C" int __wrap_fclose(FILE* file)
{
	i32 which = -1;
	for (i32 i = 0; file && i < 3; i++)
		if (gWritten[i].file == file)
			which = i;
	int result = __real_fclose(file);
	if (which < 0)
		return result;
	gWritten[which].file = 0;
	FILE* again = __real_fopen(gWritten[which].path, "rb");
	if (!again)
		return result;
	static u8 data[1 << 18];
	i32 size = (i32)fread(data, 1, sizeof(data), again);
	__real_fclose(again);
	spidey_save(gWritten[which].path, data, size);
	return result;
}
