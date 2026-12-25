// Phase 2 entry point. Replaces RealWinMain (SpideyDX.cpp) for the
// standalone build: no window class, no CD check, no SEH filter. The order
// of the game side calls is RealWinMain's.
//
//   spider [game-dir]      (or SPIDEY_GAME_DIR=...)
//   SPIDEY_EXE=path        SpideyPC.exe used to seed the exe data block,
//                          default <base-dir>/SpideyPC.exe, see game_id.h

#include "exemem.h"
#include "plat.h"
#include "launcher.h"
#include "game_id.h"
#include "sm2_wad.h"

#include "../src/SpideyDX.h"
#include "../src/DXinit.h"
#include "../src/PCTimer.h"
#include "../src/main.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <signal.h>
#ifdef _WIN32
#include <direct.h>
#define chdir _chdir
#else
#include <unistd.h>
#ifndef __EMSCRIPTEN__
#include <execinfo.h>
#include <sys/prctl.h>
#endif
#endif

void compile_time_assertions(void);   // main.cpp

// Debug aid: "kill -QUIT <pid>" (or timeout -s QUIT) prints where the main
// thread is, for hangs the null backend cannot show otherwise.
// @Bogus
static void onQuitSignal(int)
{
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
	void* frames[64];
	int n = backtrace(frames, 64);
	fputs("---- SIGQUIT backtrace ----\n", stderr);
	backtrace_symbols_fd(frames, n, 2);
	_exit(3);
#endif
}

// The game code does not check for missing files, it would crash later.
// @Bogus
static int enterElectroFilesOk(void)
{
	char name[1100];
	snprintf(name, sizeof(name), "%sdata.pkr", Plat_BaseDir());
	FILE* pkr = fopen(name, "rb");
	if (!pkr)
	{
		fprintf(stderr, "Enter Electro needs the files of the first game, "
				"%s is missing (see SPIDEY_BASE_DIR)\n", name);
		return 0;
	}
	fclose(pkr);
	if (!Sm2_WadIsWhole())
	{
		fputs("CD.HED or CD.WAD of Enter Electro is missing or damaged\n", stderr);
		return 0;
	}
	const char* level = getenv("SPIDEY_LEVEL");
	if (level && level[0])
	{
		snprintf(name, sizeof(name), "%s.trg", level);
		if (!Sm2_WadFind(name, 0, 0))
		{
			fputs("SPIDEY_LEVEL: no such level\n", stderr);
			return 0;
		}
	}
	return 1;
}

// @Bogus
int main(int argc, char** argv)
{
	setvbuf(stdout, 0, _IONBF, 0);   // logs survive a crash
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
	signal(SIGQUIT, onQuitSignal);
	prctl(PR_SET_PTRACER, PR_SET_PTRACER_ANY, 0, 0, 0);   // let gdb -p attach
#endif
	Launcher_Bootstrap(argc, argv);

	const char* gameDir = argc > 1 ? argv[1] : getenv("SPIDEY_GAME_DIR");
	if (gameDir && chdir(gameDir) != 0)
	{
		perror(gameDir);
		return 1;
	}

	if (PLAT_IS_SM2 && !enterElectroFilesOk())
		return 1;

	if (PLAT_IS_PS1 && !Sm2_WadIsWhole())
	{
		fprintf(stderr, "CD.HED or CD.WAD of the PlayStation version is missing or damaged in %s\n", Plat_Ps1Dir());
		return 1;
	}

	const char* exe = getenv("SPIDEY_EXE");
	char basePath[1100];
	if (!exe)
	{
		snprintf(basePath, sizeof(basePath), "%sSpideyPC.exe", Plat_BaseDir());
		exe = basePath;
	}

	// normally already done by exemem.cpp's early constructor
	if (!ExeMem_Init(exe))
		return 1;
	if (!ExeMem_IsSeeded())
		puts("WARNING: exe data block not seeded, menus and tables will be empty");

	compile_time_assertions();

	// RealWinMain from here on
	SPIDEYDX_LoadSettings();

	gRenderTest = 0;
	G_GAME_RESOLUTION_X = 640;
	gDxResolutionX = 640;
	G_GAME_RESOLUTION_Y = 480;
	gDxResolutionY = 480;
	gMMXSupport = 1;

	PCTIMER_Init();
	// bit 0 of the flags is the game's "windowed" option (gDxOptionRelated:
	// Blt to the window instead of a fullscreen Flip). Windowed by default,
	// SPIDEY_FULLSCREEN=1 for fullscreen. Bit 1 = depth buffer.
	i32 dxFlags = getenv("SPIDEY_FULLSCREEN") ? 2 : 3;
	DXINIT_DirectX8(0, 0, dxFlags);   // creates the window in the standalone build

	SpideyMain();

	SPIDEYDX_Shutdown();
	return 0;
}
