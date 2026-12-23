// Drive through input_sdl.py on a private X11 display; no game assets needed.
#include "../../platform/sdl3/plat_sdl3.cpp"
#include <cassert>

i32 gWideScreen;
i32 gLevelStatus;
CMenu* gPausedMenu;

// @Bogus
void Plat_MusicStop(void) {}

// @Bogus
void Plat_MovieStop(void) {}

// @Bogus
u32 Interp_InputTicks(u32 now) { return now; }

// @Bogus
void Plat_InputMapCutsceneSkip(u8*) {}

// @Bogus
void Plat_InputFuzz(u8*, u32) {}

// @Bogus
void PCINPUT_GetKeyboardMappingForAction(u32, u32*)
{
	assert(false); // Modern action remapping is disabled in this fixture.
}

// @Bogus
int main(void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	setenv("SPIDEY_MODERN_CONTROLS", "0", 1);
	unsetenv("SPIDEY_KEYS");
	assert(Plat_Init(640, 480, 0));
	assert(SDL_SetWindowRelativeMouseMode(gWindow, false));
	SDL_PropertiesID properties = SDL_GetWindowProperties(gWindow);
	Sint64 window = SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
	assert(window);
	printf("READY %lld\n", (long long)window);

	// the size Alt+Enter has to give back, or the default when the run
	// started fullscreen and never had a window
	int windowWidth = 0, windowHeight = 0;
	assert(SDL_GetWindowSize(gWindow, &windowWidth, &windowHeight));
	if (SDL_GetWindowFlags(gWindow) & SDL_WINDOW_FULLSCREEN)
	{
		windowWidth = 1280;
		windowHeight = 960;
	}
	char command[32];
	unsigned key, down, quit, full;
	while (scanf("%31s %u %u %u %u", command, &key, &down, &quit, &full) == 5)
	{
		assert(key < 256);
		u8 state[256];
		u32 deadline = Plat_Ticks() + 1500;
		do
		{
			// No render, WinYield, SDL event calls or separate platform yield.
			Plat_InputPollKeyboard(state);
			i32 isFull = (SDL_GetWindowFlags(gWindow) & SDL_WINDOW_FULLSCREEN) != 0;
			int width = 0, height = 0;
			SDL_GetWindowSize(gWindow, &width, &height);
			if ((state[key] != 0) == (down != 0) && (gQuit != 0) == (quit != 0)
					&& isFull == (i32)full
					&& (full || (width == windowWidth && height == windowHeight)))
				break;
			Plat_Sleep(2);
		} while (Plat_Ticks() < deadline);
		i32 isFull = (SDL_GetWindowFlags(gWindow) & SDL_WINDOW_FULLSCREEN) != 0;
		int width = 0, height = 0;
		SDL_GetWindowSize(gWindow, &width, &height);
		printf("CHECK %s key=%u down=%u quit=%u fullscreen=%d size=%dx%d\n", command, key,
				state[key] != 0, gQuit != 0, isFull, width, height);
		assert((state[key] != 0) == (down != 0));
		assert((gQuit != 0) == (quit != 0));
		assert(isFull == (i32)full);
		assert(full || (width == windowWidth && height == windowHeight));
		printf("PASS %s\n", command);
	}
	Plat_Shutdown();
	return 0;
}
