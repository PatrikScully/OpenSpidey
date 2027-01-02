// SDL virtual gamepad against the controller poll, no game assets needed.
#include "../../platform/sdl3/plat_sdl3.cpp"
#include <cassert>
#include <sys/mman.h>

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
void PCINPUT_GetKeyboardMappingForAction(u32, u32*) {}

static SDL_GamepadType gType;
static bool gTouch;

// @Bogus
extern "C" SDL_GamepadType __wrap_SDL_GetGamepadType(SDL_Gamepad*) { return gType; }

// @Bogus
extern "C" const char* __wrap_SDL_GetGamepadName(SDL_Gamepad*) { return gTouch ? "touch controls" : "test pad"; }

// The real pad is a virtual one without a make.
// @Bogus
extern "C" SDL_GamepadButtonLabel __wrap_SDL_GetGamepadButtonLabel(SDL_Gamepad*, SDL_GamepadButton button)
{
	return SDL_GetGamepadButtonLabelForType(gType, button);
}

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

// Focus lost in gameplay must press Escape until the pause menu is there.
// The pause code reads two game addresses, map zero pages for them.
// @Bogus
static void testFocusPause(void)
{
	static u8 player[0x2000];
	const u32 pages[2] = { 0x6A9000, 0x615000 };
	for (i32 i = 0; i < 2; i++)
		assert(mmap((void*)pages[i], 0x1000, PROT_READ | PROT_WRITE,
				MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == (void*)pages[i]);
	G_MECHLIST_PLAYER = reinterpret_cast<CPlayer*>(player);

	u8 dik[256];
	SDL_Delay(600);
	Plat_InputPollKeyboard(dik);
	assert(!dik[0x01]);

	SDL_Event e;
	memset(&e, 0, sizeof(e));
	e.type = SDL_EVENT_WINDOW_FOCUS_LOST;
	assert(SDL_PushEvent(&e));
	Plat_InputPollKeyboard(dik);
	assert(dik[0x01]);
	SDL_Delay(200);
	Plat_InputPollKeyboard(dik);
	assert(!dik[0x01]);
	// the game missed it, so it is pressed again
	SDL_Delay(500);
	Plat_InputPollKeyboard(dik);
	assert(dik[0x01]);
	printf("PASS focus lost presses Escape again\n");

	// the menu is up: no more presses, also after it is closed
	gPausedMenu = reinterpret_cast<CMenu*>(player);
	SDL_Delay(700);
	Plat_InputPollKeyboard(dik);
	assert(!dik[0x01]);
	gPausedMenu = 0;
	SDL_Delay(700);
	Plat_InputPollKeyboard(dik);
	assert(!dik[0x01]);
	printf("PASS no Escape after the pause menu\n");
	G_MECHLIST_PLAYER = 0;
}

// @Bogus
static void checkNames(void)
{
	// punch, web, jump, kick, aim, swing, zip line, pause
	static const i32 buttons[8] = { 0, 1, 3, 4, 6, 7, 9, 11 };
	static const struct { SDL_GamepadType type; const char* names[8]; } makes[] = {
		{ SDL_GAMEPAD_TYPE_UNKNOWN, { "X", "Y", "A", "B", "LT", "RT", "RB", "Start" } },
		{ SDL_GAMEPAD_TYPE_STANDARD, { "X", "Y", "A", "B", "LT", "RT", "RB", "Start" } },
		{ SDL_GAMEPAD_TYPE_XBOX360, { "X", "Y", "A", "B", "LT", "RT", "RB", "Start" } },
		{ SDL_GAMEPAD_TYPE_XBOXONE, { "X", "Y", "A", "B", "LT", "RT", "RB", "Start" } },
		{ SDL_GAMEPAD_TYPE_PS3, { "Square", "Triangle", "Cross", "Circle", "L2", "R2", "R1", "Start" } },
		{ SDL_GAMEPAD_TYPE_PS4, { "Square", "Triangle", "Cross", "Circle", "L2", "R2", "R1", "Options" } },
		{ SDL_GAMEPAD_TYPE_PS5, { "Square", "Triangle", "Cross", "Circle", "L2", "R2", "R1", "Options" } },
		// A and B, X and Y are the other way round
		{ SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO, { "Y", "X", "B", "A", "ZL", "ZR", "R", "Plus" } },
		{ SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR, { "Y", "X", "B", "A", "ZL", "ZR", "R", "Plus" } },
	};
	for (u32 i = 0; i < sizeof(makes) / sizeof(makes[0]); i++)
	{
		gType = makes[i].type;
		for (i32 j = 0; j < 8; j++)
		{
			const char* name = Plat_InputPadButtonName(buttons[j]);
			if (!name || strcmp(name, makes[i].names[j]))
			{
				printf("FAIL make %d button %d is %s, not %s\n", gType, buttons[j], name ? name : "nothing", makes[i].names[j]);
				exit(1);
			}
		}
		assert(!Plat_InputPadButtonName(-1) && !Plat_InputPadButtonName(12) && !Plat_InputPadButtonName(0x4000));
	}
	gTouch = true;
	gPadInUse = false;	// the pause button on the touch screen sends Escape
	assert(Plat_InputPadInUse());
	assert(!strcmp(Plat_InputPadButtonName(3), "touch Jump") && !Plat_InputPadButtonName(11));
	gTouch = false;
	gType = SDL_GAMEPAD_TYPE_XBOX360;
	assert(!strcmp(Plat_InputPadButtonName(5), "Back"));
	printf("PASS names of the buttons\n");
}

// The texts follow the device that was used last.
// @Bogus
static void checkLastUsed(void)
{
	u8 dik[256];
	SDL_SetJoystickVirtualButton(gVirtualPad, SDL_GAMEPAD_BUTTON_SOUTH, false);
	SDL_SetJoystickVirtualAxis(gVirtualPad, SDL_GAMEPAD_AXIS_LEFTX, 9000);	// a worn stick
	gPadInUse = false;
	poll();
	assert(!Plat_InputPadInUse());
	SDL_SetJoystickVirtualAxis(gVirtualPad, SDL_GAMEPAD_AXIS_LEFTX, 0);
	SDL_SetJoystickVirtualButton(gVirtualPad, SDL_GAMEPAD_BUTTON_SOUTH, true);
	poll();
	assert(Plat_InputPadInUse());
	SDL_SetJoystickVirtualButton(gVirtualPad, SDL_GAMEPAD_BUTTON_SOUTH, false);
	poll();
	Plat_InputPollKeyboard(dik);
	assert(Plat_InputPadInUse());
	gScriptCount = 1;	// SPIDEY_KEYS
	gScriptNext = 0;
	gScript[0].atMs = 0;
	gScript[0].dik = 0x1C;
	gScript[0].holdMs = 0;
	Plat_InputPollKeyboard(dik);
	assert(dik[0x1C] && !Plat_InputPadInUse());
	gScriptCount = 0;
	gScriptKeyDown = 0;
	printf("PASS last used device\n");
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
	assert(!Plat_InputPadInUse());
	checkNames();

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

	testFocusPause();
	checkLastUsed();

	Plat_Shutdown();
	return 0;
}
