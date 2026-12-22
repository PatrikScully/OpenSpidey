// SDL virtual gamepad against the controller poll, no game assets needed.
#include "../../platform/sdl3/plat_sdl3.cpp"
#include <cassert>

i32 gWideScreen;
CMenu* gPausedMenu;

// @Bogus
void Plat_MusicStop(void) {}

// @Bogus
void Plat_MovieStop(void) {}

// @Bogus
void Plat_InputMapCutsceneSkip(u8*) {}

// @Bogus
void PCINPUT_GetKeyboardMappingForAction(u32, u32*) {}

static u8 gButtons[32];
static i32 gX, gY, gCount;
static u32 gPov;

// @Bogus
static void poll(void)
{
	SDL_UpdateJoysticks();
	assert(Plat_InputPollController(&gX, &gY, &gPov, gButtons, &gCount));
}

// @Bogus
static void expectOnly(const char* name, i32 index)
{
	for (i32 i = 0; i < 32; i++)
	{
		if ((gButtons[i] != 0) != (i == index))
		{
			printf("FAIL %s: button %d is %u\n", name, i, gButtons[i]);
			exit(1);
		}
	}
	printf("PASS %s -> %d\n", name, index);
}

// @Bogus
int main(void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	setenv("SPIDEY_PAD", "", 1);
	// SDL drops new presses while no window of ours has the focus, the test
	// must not depend on the window manager
	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
	assert(Plat_Init(640, 480, 0));
	poll();
	assert(gCount == 12);

	// expected numbers come from the default controller mapping (0x53C8EC)
	static const struct { const char* name; SDL_GamepadButton button; i32 index; } cases[] = {
		{ "west (punch)", SDL_GAMEPAD_BUTTON_WEST, 0 },
		{ "north (web)", SDL_GAMEPAD_BUTTON_NORTH, 1 },
		{ "south (jump, confirm)", SDL_GAMEPAD_BUTTON_SOUTH, 3 },
		{ "east (kick, back)", SDL_GAMEPAD_BUTTON_EAST, 4 },
		{ "left shoulder (aim)", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 6 },
		{ "right shoulder (zip line)", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 9 },
		{ "start (pause)", SDL_GAMEPAD_BUTTON_START, 11 },
	};
	for (u32 i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		assert(SDL_SetJoystickVirtualButton(gVirtualPad, cases[i].button, true));
		poll();
		expectOnly(cases[i].name, cases[i].index);
		assert(SDL_SetJoystickVirtualButton(gVirtualPad, cases[i].button, false));
		poll();
		expectOnly("release", -1);
	}

	SDL_SetJoystickVirtualAxis(gVirtualPad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 32767);
	poll();
	expectOnly("left trigger (aim)", 6);
	SDL_SetJoystickVirtualAxis(gVirtualPad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768);
	SDL_SetJoystickVirtualAxis(gVirtualPad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
	poll();
	expectOnly("right trigger (swing)", 7);
	SDL_SetJoystickVirtualAxis(gVirtualPad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768);

	SDL_SetJoystickVirtualAxis(gVirtualPad, SDL_GAMEPAD_AXIS_LEFTX, -32767);
	SDL_SetJoystickVirtualButton(gVirtualPad, SDL_GAMEPAD_BUTTON_DPAD_UP, true);
	poll();
	assert(gX == -1000 && gY == 0 && gPov == 0);
	printf("PASS stick and dpad\n");

	// unplugged while a button is held: the poll fails with no buttons, and
	// a pad plugged back in is found on the very next poll
	SDL_SetJoystickVirtualButton(gVirtualPad, SDL_GAMEPAD_BUTTON_SOUTH, true);
	poll();
	unplugVirtualPad();
	Plat_Yield();
	gCount = 99;
	assert(!Plat_InputPollController(&gX, &gY, &gPov, gButtons, &gCount));
	assert(gCount == 0);
	printf("PASS unplug\n");
	for (i32 i = 0; i < 3; i++)
		assert(!Plat_InputPollController(&gX, &gY, &gPov, gButtons, &gCount));
	plugVirtualPad();
	Plat_Yield();
	poll();
	assert(gCount == 12 && gX == 0 && gY == 0 && gPov == 0xFFFFFFFF);
	expectOnly("plugged back in, nothing held", -1);
	SDL_SetJoystickVirtualButton(gVirtualPad, SDL_GAMEPAD_BUTTON_SOUTH, true);
	poll();
	expectOnly("south after replug", 3);

	Plat_Shutdown();
	return 0;
}
