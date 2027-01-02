#include "sm2_searchlight.h"
#include "sm2_smoke.h"
#include "sm2_script.h"
#include "language.h"
#include "plat.h"
#include "sm2_thug.h"
#include "sm2_credits.h"
#include "sm2_game.h"
#include "sm2_objects.h"
#include "sm2_ring.h"
#include "sm2_terminal.h"
#include "sm2_player.h"
#include "sm2_specweb.h"
#include "game_id.h"

#include <cstdio>
#include <cstring>

#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/camera.h"
#include "../src/exp.h"
#include "../src/flash.h"
#include "../src/mess.h"
#include "../src/platform.h"
#include "../src/spidey.h"
#include "../src/switch.h"
#include "../src/trig.h"
#include "../src/utils.h"
#include "../src/DXsound.h"
#include "../src/PCInput.h"

// SkipString is a local helper of trig.cpp: the text, its zero, and the next
// even address.
// @Bogus
static u16* nextString(u16* p)
{
	char* c = reinterpret_cast<char*>(p);
	while (*c)
		c++;
	c++;
	return reinterpret_cast<u16*>((reinterpret_cast<u32>(c) + 1) & ~1u);
}

// @Bogus
static u16* align4(u16* p)
{
	return reinterpret_cast<u16*>((reinterpret_cast<u32>(p) + 3) & ~3u);
}

// @Ok
// Sizes from the SkipCommand and ExecuteCommandList (0x80066D7C) of the PS1
// program.
u16* Sm2_SkipTriggerCommand(u32 command, u16* args)
{
	switch (command)
	{
		case 235: case 236: case 237: case 243: case 245: case 246: case 247:
			return args;
		case 225: case 226: case 227: case 230: case 233: case 234:
		case 238: case 239: case 240: case 244: case 306: case 307:
			return args + 1;
		case 224: case 242:
			return args + 2;
		case 231: case 232:
			return args + 6;
		case 241:
			return align4(args) + 2;
		case 248:
			return nextString(nextString(nextString(args))) + 3;
		default:
			return 0;
	}
}

// The flash of command 245 and 246: CGlowFlash with these numbers.
// @Bogus
static void smallFlash(CVector* pos)
{
	new CGlowFlash(pos, 5, 255, 255, 255, 8, 0x40, 0x40, 0x40, 2,
			0x40, 0, 1, 0x20, 0x20, 0x20, 0x20, 0, 0x1E);
}

// @Ok
void Sm2_KillWithFlash(CBody* body)
{
	smallFlash(&body->mPos);
	body->Die();
}

// PC actions behind the PS1 buttons of the texts. Aiming with L1 and cycling
// the targets with L2 are both the target key on PC (a guess for L2: the PC
// version finds targets for web pulls by itself).
struct SSm2Button
{
	const char* mName;
	u32 mAction;
};

static const SSm2Button gButtons[] =
{
	{ "R2", 0x400 },
	{ "R1", 0x200 },
	{ "L1", 0x100 },
	{ "L2", 0x100 },
	{ "l1", 0x100 },
	{ "l2", 0x100 },
	{ "\xA4", 0x10 },
	{ "\xA5", 0x20 },
	{ "\xA6", 0x80 },
	{ "\xA7", 0x40 },
	{ "\xA9", 0x20 },
	{ "\xAA", 0x80 },
	{ "\xAB", 0x40 },
	{ "X", 0x10 },
};

// @Bogus
static i32 isLetter(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

// @Ok
char* Sm2_KeyNamesInText(const char* text)
{
	// messages stay on screen for a while, the game keeps the pointer
	static char buffers[8][256];
	static i32 next = 0;
	char* out = buffers[next];
	next = (next + 1) & 7;

	const i32 max = 255;
	i32 n = 0;
	const char* p = text;
	while (*p && n < max)
	{
		const SSm2Button* button = 0;
		for (u32 i = 0; i < sizeof(gButtons) / sizeof(gButtons[0]); i++)
		{
			i32 length = static_cast<i32>(strlen(gButtons[i].mName));
			if (strncmp(p, gButtons[i].mName, length))
				continue;
			i32 isGlyph = (gButtons[i].mName[0] & 0x80) != 0;
			if (!isGlyph && ((p != text && isLetter(p[-1])) || isLetter(p[length])))
				continue;
			button = &gButtons[i];
			p += length;
			break;
		}
		if (button)
		{
			u32 key = 0;
			char name[64] = "";
			PCINPUT_GetKeyboardMappingForAction(button->mAction, &key);
			if (key && key != 0x4000)
				DXINPUT_GetKeyName(static_cast<u8>(key), name);
			const char* pad = Plat_InputPromptName(button->mAction);
			const char* shown = pad ? pad : Lang_Text(name);
			for (i32 i = 0; shown[i] && n < max; i++)
				out[n++] = shown[i];
			// 0xFF is the space behind a glyph
			if (*reinterpret_cast<const u8*>(p) == 0xFF)
			{
				p++;
				if (n < max && *p != ' ')
					out[n++] = ' ';
			}
			continue;
		}
		out[n++] = *reinterpret_cast<const u8*>(p) == 0xFF ? ' ' : *p;
		p++;
	}
	out[n] = 0;
	return out;
}

// The nodes linked to a node: count, then the numbers.
// @Bogus
static u16 firstLink(i32 node)
{
	u16* links = Trig_GetLinksPointer(node);
	return *links ? links[1] : 0xFFFF;
}

// @NotOk
// Commands without an effect here are stepped over and logged once.
u16* Sm2_RunTriggerCommand(u32 command, u16* args, i32 node, SCommandPoint* point)
{
	u16* next = Sm2_SkipTriggerCommand(command, args);
	if (!next)
		return 0;

	switch (command)
	{
		case 225:
			Sm2_SetLauncherFlag(node, args[0]);
			break;
		case 226:
			Sm2_SetTurretPair(node, args[0]);
			break;
		case 227:
			Sm2_SwitchTripWire(firstLink(node), args[0]);
			break;

		// A movie for when the player dies (0x800536B4). E1M4, the only level
		// with it, gives 13. That is not the number of a movie (they start at
		// 0x100 and 0x200), so nothing plays; the headline for a lost boss
		// fight comes from Sm2Movie_LevelFailed.
		case 306:
			break;

		// 0x80052B80
		case 233:
		{
			i32 value = static_cast<i16>(args[0]);
			CPlayer* player = G_MECHLIST_PLAYER;
			if (!player)
				break;
			if (value >= 0)
			{
				player->IncHealth(value);
				break;
			}
			SHitInfo info;
			memset(&info, 0, sizeof(info));
			info.field_0 = 6;
			info.field_4 = 8;
			info.field_8 = static_cast<i16>(-value);
			player->Hit(&info);
			break;
		}

		// 0x8001DDD0 and 0x8001DDA8: a tint that stays until 235
		case 234:
		{
			u8 grey = static_cast<u8>(args[0]);
			Flash_Screen(grey, grey, grey, 1000000, 0, 0);
			Flash_Subtract();
			break;
		}
		case 235:
			Flash_Reset();
			break;

		case 237:
			Sm2_ShootFromNode(firstLink(node));
			break;

		// a web pull with the object in front of the player (0x8005729C)
		case 236:
			if (G_MECHLIST_PLAYER && !Sm2_PlayerForcedSwing(G_MECHLIST_PLAYER))
				Trig_SendPulse(Trig_GetLinksPointer(node));
			break;

		// the electric suit: on or off, the footprint and the colour of the
		// sparks
		case 240:
			gSm2Player.mChargeOn = args[0] != 0;
			break;
		case 241:
			gSm2Player.mFootprint = *reinterpret_cast<u32*>(align4(args));
			break;
		case 242:
			gSm2Player.mChargeColour[0] = args[0] & 0xFF;
			gSm2Player.mChargeColour[1] = args[1] >> 8;
			gSm2Player.mChargeColour[2] = args[1] & 0xFF;
			break;

		// 0x8001C614: keeps the camera where it is
		case 243:
			if (G_CAMERA_LIST)
				G_CAMERA_LIST->SetFixedPosAnglesMode(
						G_CAMERA_LIST->mPos, G_CAMERA_LIST->mAngles, 0);
			break;

		case 245:
			SendKillFromNode(node, 2);
			break;

		case 246:
		{
			if (point && point->NumPulses == 0)
				break;
			u16* links = Trig_GetLinksPointer(node);
			for (i32 i = 0; i < links[0]; i++)
			{
				CVector pos;
				Trig_GetPosition(&pos, links[1 + i]);
				smallFlash(&pos);
			}
			Trig_SendPulse(links);
			if (point && point->NumPulses != 0xFFFF)
				point->NumPulses--;
			break;
		}

		case 247:
			Sm2_StartCredits();
			break;

		case 307:
			if (G_MECHLIST_PLAYER)
				Sm2_AlertBaddies(&G_MECHLIST_PLAYER->mPos, args[0]);
			break;

		case 248:
		{
			// the text in English, German and French
			const char* texts[3];
			texts[0] = reinterpret_cast<char*>(args);
			texts[1] = reinterpret_cast<char*>(nextString(args));
			texts[2] = reinterpret_cast<char*>(nextString(nextString(args)));
			u16* numbers = next - 3;
			Mess_SimpleMessage(Sm2_KeyNamesInText(Lang_ScriptText(texts)),
					numbers[0], numbers[1], numbers[2]);
			break;
		}

		default:
			Sm2_LogMissingCommand(command);
			break;
	}
	return next;
}

// @Bogus
static u16 readWord(CBaddy* baddy)
{
	return static_cast<u16>(*baddy->field_24C++);
}

// maybe_CBaddy::SkipToEndif, the PC version is a local function of baddy.cpp.
// Like on PS1 only 0x4112 to 0x4119 open a block here.
// @Bogus
static void skipToEndif(CBaddy* baddy)
{
	i32 depth = 0;
	while (1)
	{
		u16 op = readWord(baddy);
		if (op == 0x4100)
			return;
		if (op == 0x4120)
		{
			if (depth == 0)
				return;
			depth--;
		}
		else if (op >= 0x4112 && op <= 0x4119)
			depth++;
	}
}

// @NotOk
// CBaddy::ExecuteCommand (0x80042BE0) and CThug::ExecuteCommand.
i32 Sm2_RunBaddyCommand(CBaddy* baddy, u16 command)
{
	switch (command)
	{
		// IF the player has the taser web
		case 0x4121:
			if (!G_MECHLIST_PLAYER || G_MECHLIST_PLAYER->field_5E8 != 2)
				skipToEndif(baddy);
			return 1;

		// IF NOT the what if mode, the opposite of 0x4117
		case 0x4122:
			if (gWhatIf)
				skipToEndif(baddy);
			return 1;

		// the disc numbers the animations of some models in another way
		case 0x4201:
		{
			u16 anim = readWord(baddy);
			u16 direction = readWord(baddy);
			baddy->CycleAnim(Sm2_FromDiscAnim(baddy->mRegion, anim), static_cast<i8>(direction));
			return 1;
		}
		case 0x4202:
			baddy->RunAnim(Sm2_FromDiscAnim(baddy->mRegion, readWord(baddy)), 0, -1);
			return 1;

		// explosion of kind 5, a flash with its size in the script
		case 0x42A6:
		{
			if (*baddy->field_24C != 5)
				return -1;
			baddy->field_24C++;
			i32 size = readWord(baddy);
			new CGlowFlash(&baddy->mPos, 6, 255, 255, 255, 0, 255, 128, 0, 0, 7, 0, 1,
					size, 0x20, size * 3 >> 2, 0x10, 1, 1);
			return 1;
		}

		// sets the state of the linked switches
		case 0x42BB:
		{
			u16 state = readWord(baddy);
			u16* links = Trig_GetLinksPointer(baddy->mNode);
			for (i32 i = 0; i < links[0]; i++)
			{
				CBody* body = G_CONTROL_BADDY_LIST;
				while (body)
				{
					CBody* next = reinterpret_cast<CBody*>(body->mNextItem);
					if (body->mNode == links[1 + i] && body->mType == 407)
						reinterpret_cast<CSwitch*>(body)->SetState(state);
					body = next;
				}
			}
			return 1;
		}

		case 0x4311:
		{
			i32 value = static_cast<i16>(readWord(baddy));
			SHitInfo info;
			memset(&info, 0, sizeof(info));
			info.field_0 = 6;
			info.field_4 = 0x15;
			info.field_8 = static_cast<i16>(-value);
			if (G_MECHLIST_PLAYER)
				G_MECHLIST_PLAYER->Hit(&info);
			return 1;
		}

		// Lights, smoke module, and a setting the damage code reads.
		case 0x4717:
			baddy->field_24C += 6;
			Sm2_LogMissingCommand(command);
			return 1;
		case 0x4718:
			Sm2_MakeDriftingSmoke(&baddy->mPos, reinterpret_cast<const u16*>(baddy->field_24C));
			baddy->field_24C += 5;
			return 1;
		// the player starts to use the terminal of the level
		case 0x4719:
			Sm2_SetTerminalActive(*baddy->field_24C++);
			return 1;

		// a coloured ring that grows and fades, the two words are r and gb
		case 0x4721:
		{
			u8 r = static_cast<u8>(baddy->field_24C[0]);
			u16 gb = baddy->field_24C[1];
			baddy->field_24C += 2;
			new CSm2Ring(&baddy->mPos, 0x40, r, static_cast<u8>(gb >> 8),
					static_cast<u8>(gb), 10, 4);
			return 1;
		}

		// thugs: the body stays on the ground (0x806E9058)
		case 0x4720:
			baddy->field_218 |= 0x100000;
			return 1;
		// thugs: moves the shadow in the drawing order of the PS1 (0x806EC5E4),
		// which nothing here needs
		case 0x4722:
			baddy->field_218 |= 0x200000;
			return 1;

		default:
			return -1;
	}
}

// @NotOk
// The new cases of CPlatform::ExecuteCommand (0x8003E0FC).
i32 Sm2_RunPlatformCommand(CPlatform* platform, u16 command)
{
	switch (command)
	{
		// Wait until one of six short lines around the player's body ends on
		// this platform (0x8003ED40).
		case 0x430E:
			if (Sm2_PlayerTouches(platform))
				return 1;
			platform->field_24C--;
			return 0;

		// wait a number of calls
		case 0x430F:
		{
			u16 count = readWord(platform);
			if (platform->mSm2Wait < count)
			{
				platform->mSm2Wait++;
				platform->field_24C -= 2;
				return 0;
			}
			platform->mSm2Wait = 0;
			return 1;
		}

		// wait until nobody stands on it
		case 0x4310:
			if (platform->field_334 == 0)
				return 1;
			platform->field_24C--;
			return 0;

		// fade out: ticks, brightness at the start
		case 0x4312:
			platform->mSm2FadeTime = readWord(platform);
			platform->mSm2FadeLeft = platform->mSm2FadeTime;
			platform->mSm2FadeLevel = readWord(platform);
			platform->mSm2Fading = 1;
			platform->mFlags |= 0xC00;
			platform->mRGB = platform->mSm2FadeLevel * 0x10101;
			return 1;

		// can be hit or not (body flag 0x10)
		case 0x4407:
			if (readWord(platform))
				platform->mCBodyFlags |= 0x10;
			else
				platform->mCBodyFlags &= ~0x10;
			return 1;

		case 0x4707:
			if (readWord(platform) == 1)
				platform->field_218 |= 0x10;
			return 1;

		default:
			return -1;
	}
}

// @Ok
// 0x80065E14
void Sm2_PulseOneLink(const u16* links, i32 kind)
{
	i32 best = -1;
	u32 bestDist = 0;
	for (i32 i = 1; i <= links[0]; i++)
	{
		CVector pos;
		Trig_GetPosition(&pos, links[i]);
		u32 dist = Utils_CrapDist(pos, G_MECHLIST_PLAYER->mPos);
		if (best < 0 || (kind == SM2_PULSE_FARTHEST ? dist > bestDist : dist < bestDist))
		{
			best = links[i];
			bestDist = dist;
		}
	}
	if (best >= 0)
		Trig_SendPulseToNode(best);
}
