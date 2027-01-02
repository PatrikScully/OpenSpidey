#include "plat.h"
#include "language.h"
#include "../src/spidey.h"
#include "../src/PCInput.h"
#include "../src/front.h"
#include "../src/ps2gamefmv.h"

#include <cstdio>
#include <cstring>

// @Bogus
void Plat_InputMapCutsceneSkip(u8 dikState[256])
{
	CPlayer* player = G_MECHLIST_PLAYER;
	// CPlayer::AI (0x4C65C0) uses Circle/X for normal scene skips.
	// The force-exit path at 0x4C6662 instead uses Start.
	static const i32* const forceExit = (i32*)0x0068293C;
	if (!dikState[1] || !player || !player->field_1AC ||
		!player->field_1A4 || gPausedMenu || G_GAME_FMV_ACTIVE || *forceExit)
		return;
	u32 key;
	PCINPUT_GetKeyboardMappingForAction(0x20, &key);
	if (key < 256 && key != 1)
	{
		dikState[1] = 0;
		dikState[key] = 0x80;
	}
}

// @Bogus
const char* Plat_InputPadButtonText(i32 button)
{
	const char* name = Plat_InputPadButtonName(button);
	// the names on the touch screen are words, see language.cpp
	if (name && !strncmp(name, "touch ", 6))
	{
		name = Lang_Text(name);
		if (!strncmp(name, "touch ", 6))
			name += 6;
	}
	return name;
}

// @Bogus
const char* Plat_InputPromptName(u32 action)
{
	if (!action || !Plat_InputPadInUse())
		return 0;
	u32 button = 0x4000;
	PCINPUT_GetControllerMappingForAction(action, &button);
	return Plat_InputPadButtonText(static_cast<i32>(button));
}

// @Bogus
const char* Plat_InputPromptText(const char* text)
{
	static const struct { const char* keyboard; const char* pad; u32 action; } texts[] =
	{
		{ "press enter to continue.", "press %s to continue.", 0x10 },
		{ "press esc key", "press %s", 0x20 },
	};
	static char buffer[128];
	for (u32 i = 0; i < sizeof(texts) / sizeof(texts[0]); i++)
	{
		if (strcmp(text, texts[i].keyboard))
			continue;
		const char* name = Plat_InputPromptName(texts[i].action);
		if (!name)
			return text;
		snprintf(buffer, sizeof(buffer), Lang_Text(texts[i].pad), name);
		return buffer;
	}
	return text;
}
