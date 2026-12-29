// The front end of Enter Electro: title, main menu and the lists behind it.
// Addresses are the ones of the PS1 program, the shell module starts at
// SM2_SHELL_BASE. Texts and tables come from the user's program file.
#include "sm2_shell.h"
#include "language.h"
#include "sm2_costume.h"
#include "sm2_dummy.h"
#include "sm2_exe.h"
#include "sm2_gallery.h"
#include "sm2_game.h"
#include "sm2_movie.h"
#include "sm2_picture.h"
#include "sm2_records.h"
#include "sm2_save.h"
#include "plat.h"
#include "../src/bit.h"
#include "../src/db.h"
#include "../src/DXinit.h"
#include "../src/init.h"
#include "../src/m3dutils.h"
#include "../src/mess.h"
#include "../src/panel.h"
#include "../src/PCGfx.h"
#include "../src/PCInput.h"
#include "../src/PCShell.h"
#include "../src/ps2funcs.h"
#include "../src/ps2gamefmv.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2m3d.h"
#include "../src/ps2pad.h"
#include "../src/ps2redbook.h"
#include "../src/pshell.h"
#include "../src/shell.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/trig.h"
#include "../src/SpideyDX.h"
#include "../src/utils.h"
#include <cstring>

extern void gsub_430880(void);
extern void gsub_430680(void);
extern void CheckForPadUnplugged(void);
extern i32 gLevelStatus;
extern i32 gPshellArmorRealted;
extern i32 gShellFromGame;
extern SpideyIconRelated SpideyIcons[8];

#define G_SHOW_TITLE (*reinterpret_cast<i32*>(0x0054D38C))
#define G_QUIT_FLAG (*reinterpret_cast<u8*>(0x0060CF88))
#define G_FORCE_LEVEL_EXIT (*reinterpret_cast<i32*>(0x0068293C))

const u32 TRIG_ACCEPT = 0x10010, TRIG_START = 0x40000, TRIG_BACK = 0x20220, TRIG_CLICK = 0x100;
const u32 TRIG_UP = 4097, TRIG_DOWN = 8194, TRIG_LEFT = 16388, TRIG_RIGHT = 32776;

enum ESm2Choice
{
	CHOICE_NONE,
	CHOICE_NEW, CHOICE_CONTINUE, CHOICE_MEMORY, CHOICE_OPTIONS, CHOICE_TRAINING,
	CHOICE_RECORDS, CHOICE_GALLERY,
	CHOICE_SPECIAL = 13,
	CHOICE_QUIT = 18
};

static i32 gDemoLevel;        // 0x800C218C
static i32 gDemoCostume;      // 0x800C2A50
static i32 gSession = 1;      // 0x800C2A54: 1 training, 2 challenge, 3 city
static i32 gShowTitle;        // 0x800C217C
static i32 gLegalShown;       // 0x800C2180

const i32 IDLE_LIMIT = 900;

// ------------------------------------------------------------------- frame

// @Bogus
void Sm2Shell_Sync(void)
{
	gsub_430680();
}

// @Bogus
i32 Sm2Shell_Begin(void)
{
	gsub_430880();
	Db_FlipClear();
	CalcPolyBufferEnd();
	i32 vblanks = G_VBLANKS;
	if (!G_SCENE_RELATED)
		PCGfx_BeginScene(1, -1);
	return vblanks;
}

// @Bogus
void Sm2Shell_Input(void)
{
	PCSHELL_DrawMouseCursor();
	if (G_SCENE_RELATED)
		PCGfx_EndScene(1);
	Pad_Update();
	if (PCSHELL_MouseMoved())
		G_PAD_IDLE_TIME = 0;
	CheckForPadUnplugged();
}

// @Bogus
void Sm2Shell_End(i32 vblanks)
{
	if (G_VBLANKS == vblanks)
		Pause(1);
	DoVblankProcessing = 0;
	Pause(1);
	Sm2Shell_Sync();
	if (!DoVblankProcessing)
	{
		Utils_VblankProcessing();
		DoVblankProcessing = 1;
	}
	PCSHELL_Relax();
}

// @Bogus
void Sm2Shell_Title(i32 x, const char* title)
{
	const char* translated = Lang_Text(title);
	if (translated != title)
	{
		// Lang_Glyph has the hyphen of the translations
		Shell_DrawTitleBar(x, 0x26, translated, 1, 0, 0x96, -21, 0x1D);
		return;
	}
	// the big font has no hyphen
	char text[48];
	i32 i;
	for (i = 0; title[i] && i < 47; i++)
		text[i] = title[i] == '-' ? ' ' : title[i];
	text[i] = 0;
	Shell_DrawTitleBar(x, 0x26, text, 1, 0, 0x96, -21, 0x1D);
}

// @Bogus
void Sm2Shell_EaseTitle(i32* x)
{
	*x = PShell_MoveTowards(*x, 0x80);
	G_MENU_EASE = PShell_MoveTowards(G_MENU_EASE, 0x180);
}

// @Bogus
i32 Sm2Shell_Back(void)
{
	if (!PCSHELL_CheckTriggers(TRIG_BACK, 1, 1))
		return 0;
	G_SCONTROL[0].Circle.Triggered = 0;
	G_SCONTROL[0].Triangle.Triggered = 0;
	return 1;
}

// @Bogus
i32 Sm2Shell_Picked(CMenu* menu)
{
	if (menu->mLine >= menu->mNumLines)
		return 0;
	i32 picked = PCSHELL_CheckTriggers(TRIG_ACCEPT, 1, 1);
	if (PCSHELL_CheckTriggers(TRIG_CLICK, 1, 1))
	{
		i32 x, y;
		const char* name = menu->mEntry[menu->mLine].name;
		menu->GetEntryXY(name, &x, &y);
		picked |= PCSHELL_IsMouseOverText(name, x, y, menu->mJustification);
	}
	if (picked)
	{
		G_SCONTROL[0].Start.Triggered = 0;
		G_SCONTROL[0].X.Triggered = 0;
	}
	return picked;
}

// @Bogus
void Sm2Shell_CloseMenu(CMenu* menu)
{
	delete menu;
	Pause(1);
	Sm2Shell_Sync();
	Pad_ClearTriggers(G_SCONTROL);
}

// The frame all list menus of the module have, for example 0x805EDC88
// @Ok
i32 Sm2Shell_List(const char* title, const SSm2ListLine* lines, i32 count, i32 line)
{
	// a menu without an open line never finds one
	i32 open = 0;
	while (open < count && lines[open].off)
		open++;
	if (open == count)
		return -1;
	if (line < 0 || line >= count || lines[line].off)
		line = open;

	PShell_NormalFont();
	CMenu* menu = new CMenu(256, 0, 0, 256, 256, 16);
	for (i32 i = 0; i < count; i++)
	{
		menu->AddEntry(lines[i].name);
		if (lines[i].off)
			menu->EntryEnable(i, 0);
		if (lines[i].locked)
			menu->SetRedText(static_cast<u8>(i));
	}
	menu->CentreY();
	menu->SetLine(static_cast<char>(line));
	menu->Zoom(0);

	i32 titleX = 0, picked = -1;
	while (1)
	{
		i32 vblanks = Sm2Shell_Begin();
		Shell_DrawBackground();
		Sm2Shell_Title(titleX, title);
		menu->Display();
		if (menu->FinishedZooming() && menu->mLine < count)
		{
			const SSm2ListLine* at = &lines[menu->mLine];
			PShell_InstructionalText();
			for (i32 i = 0; i < 2; i++)
				if (at->hint[i])
					Mess_DrawText(256, at->hintY[i], at->hint[i], 0, 0x1000);
			PShell_DefaultText();
		}
		Sm2Shell_EaseTitle(&titleX);
		Sm2Shell_Input();
		menu->Update();
		if (Sm2Shell_Back())
		{
			SFX_Play(0x23, 0x2000, 0);
			break;
		}
		if (Sm2Shell_Picked(menu))
		{
			if (!lines[menu->mLine].locked)
			{
				SFX_Play(0x1F, 0x2000, 0);
				picked = menu->mLine;
				break;
			}
			SFX_Play(0x1B, 0x2000, 0);
		}
		Sm2Shell_End(vblanks);
	}
	Sm2Shell_CloseMenu(menu);
	return picked;
}

// @Bogus
static void listLine(SSm2ListLine* line, u32 name, u32 hint, i32 y)
{
	memset(line, 0, sizeof(*line));
	line->name = Sm2_ExeTextAt(name);
	line->hint[0] = hint ? Sm2_ExeTextAt(hint) : 0;
	line->hintY[0] = y;
}

// @Bogus
void Sm2Shell_ResetCamera(void)
{
	G_MIKE_CAMERA[0].Position.vx = 0;
	G_MIKE_CAMERA[0].Position.vy = 0;
	G_MIKE_CAMERA[0].Position.vz = 0;
	G_MIKE_CAMERA[0].Angles.vx = 0;
	G_MIKE_CAMERA[0].Angles.vy = 0;
	G_MIKE_CAMERA[0].Angles.vz = 0;
	G_MIKE_CAMERA[0].Style = 0;
}

// @Bogus
void Sm2Shell_RenderItem(CItem* item)
{
	M3dMaths_RotMatrixYXZ(&G_MIKE_CAMERA[0].Angles, &G_MIKE_CAMERA[0].Transform);
	TransMatrix(&G_MIKE_CAMERA[0].Transform, &G_MIKE_CAMERA[0].Position);
	M3d_RenderSetup(G_MIKE_CAMERA, &G_VIEWPORT, G_PDOUBLE_BUFFER->OrderingTable);
	if (item)
		M3d_Render(item);
	M3d_RenderCleanup();
	Bit_Display();
}

// ------------------------------------------------------------------- title

// Shows a picture. Returns 1 for a button, 0 when the time is over.
// @Bogus
static i32 showPicture(const char* name, i32 vblankCount, u32 triggers)
{
	i32 picture = Sm2_PictureLoad(name);
	if (picture < 0)
		return 0;
	i32 kept = gPlatWideMenu;
	gPlatWideMenu = 1;
	Pad_ClearTriggers(G_SCONTROL);
	Pad_Update();
	Pad_ClearTriggers(G_SCONTROL);
	i32 start = G_VBLANKS, pressed = 0;
	while (static_cast<i32>(G_VBLANKS - start) < vblankCount)
	{
		i32 vblanks = Sm2Shell_Begin();
		Sm2_PictureDraw(picture, 128);
		if (G_SCENE_RELATED)
			PCGfx_EndScene(1);
		Pad_Update();
		if (triggers && PCSHELL_CheckTriggers(triggers, 1, 1))
		{
			pressed = 1;
			break;
		}
		Sm2Shell_End(vblanks);
	}
	Pad_ClearTriggers(G_SCONTROL);
	Pause(1);
	Sm2Shell_Sync();
	Sm2_PictureFree(&picture);
	gPlatWideMenu = kept;
	return pressed;
}

// @Ok
// 0x800776D4. The PS1 shows it until everything is loaded, here it stays
// for two seconds or until a button.
void Sm2_BootPicture(void)
{
	showPicture("marvelpe.rle", 120, TRIG_START | TRIG_ACCEPT | TRIG_BACK | TRIG_CLICK);
}

// @Ok
// 0x805F1DBC. Returns 1 when nobody pressed Start.
static i32 titleScreen(void)
{
	if (!gLegalShown)
	{
		gLegalShown = 1;
		showPicture("legalpe.rle", 300, TRIG_START | TRIG_ACCEPT | TRIG_CLICK);
	}
	i32 pressed = showPicture("titlepe.bmr", 2 * IDLE_LIMIT, TRIG_START | TRIG_ACCEPT | TRIG_CLICK);
	Redbook_XAStop();
	Mess_DeleteAll();
	Utils_InitialRand(G_VBLANKS);
	for (i32 i = 0; i < 10000; i++)
		Rnd(10);
	Pad_ClearTriggers(G_SCONTROL);
	return !pressed;
}

// ---------------------------------------------------------------- main menu

const u32 EXE_MAIN_MENU = 0x805F3664;
const i32 MAIN_LINES = 8;
const i32 QUIT_LINE = 8;      // only here, a PS1 has no exit
const i32 QUIT_X = 256, QUIT_Y = 226;

struct SMainLine
{
	i32 x, y;
	const char* text;
	i32 choice;
};

// @Bogus
static void mainMenuLines(SMainLine* lines)
{
	for (i32 i = 0; i < MAIN_LINES; i++)
	{
		u32 row = EXE_MAIN_MENU + 40 * i;
		lines[i].x = Sm2_ExeWord(row);
		lines[i].y = Sm2_ExeWord(row + 4);
		lines[i].text = Sm2_ExeTextAt(row + 8);
		lines[i].choice = Sm2_ExeWord(row + 12);

		// Spidey_CIcon reads the models from here. The two files with a
		// name of the first game are loaded under a second name.
		const char* file = Sm2_ExeTextAt(row + 16);
		static char items[] = "items", icons[] = "sm2icons", control[] = "sm2ctrl";
		SpideyIcons[i].Name = !strcmp(file, "icons") ? icons : !strcmp(file, "control") ? control : items;
		SpideyIcons[i].IconModel = Sm2_ExeWord(row + 20);
		SpideyIcons[i].field_8 = static_cast<i16>(Sm2_ExeWord(row + 24));
		SpideyIcons[i].field_C = static_cast<i16>(Sm2_ExeWord(row + 28));
		SpideyIcons[i].field_10 = Sm2_ExeWord(row + 32);
		SpideyIcons[i].field_14 = Sm2_ExeWord(row + 36);
	}
	lines[QUIT_LINE].x = QUIT_X;
	lines[QUIT_LINE].y = QUIT_Y;
	lines[QUIT_LINE].text = Sm2_ExeTextAt(0x800A3CC0);
	lines[QUIT_LINE].choice = CHOICE_QUIT;
}

// @Bogus
static u16* track(u32 address)
{
	return reinterpret_cast<u16*>(const_cast<u8*>(Sm2_ExeData(address, 32)));
}

// A translation must not run off the side of the screen. 0 ends this.
// @Bogus
static void fitLine(const SMainLine* line)
{
	Lang_SetMaxWidth(line ? 2 * (line->x < 256 ? line->x : 512 - line->x) - 16 : 0);
}

// The animation of the marked line
// @Bogus
static void mainMenuTrack(CDummy* dummy, i32 choice)
{
	i32 type;
	u32 a, b, c;
	switch (choice)
	{
		case CHOICE_NEW: type = 1001; a = 0x805F3950; b = 0x805F3964; c = 0x805F3980; break;
		case CHOICE_CONTINUE: type = 1000; a = 0x805F3904; b = 0x805F3920; c = 0x805F3938; break;
		case CHOICE_TRAINING: type = 1002; a = 0x805F38DC; b = 0x805F38EC; c = 0x805F38F8; break;
		default: return;
	}
	if (dummy->mType == type)
		return;
	dummy->field_1A4 = track(a);
	dummy->field_1A8 = track(b);
	dummy->field_1AC = track(c);
	dummy->SelectNewTrack(1);
	dummy->mType = static_cast<u16>(type);
}

// The picture of a spider next to the marked line
// @Bogus
static void mainMenuSpider(i32 line, i32 y, i32 frame)
{
	SAnimFrame* anim = Spool_FindAnim("spider", 1);
	if (!anim || line == QUIT_LINE)
		return;
	i32 right = line >= 4, x = right ? 0x1DC : 1;
	i32 s = G_RCOSSIN_TBL[(frame & 63) * 64].sin;
	i32 red = (abs(s * 0x7F) >> 12) + 0x80, green = (abs(s * 0xCD) >> 12) + 0x32;
	for (i32 i = 0; i < 2; i++)
	{
		POLY_FT4* poly = reinterpret_cast<POLY_FT4*>(Panel_DrawTexturedPoly(&anim[(right ? 2 : 0) + i], x, y - 20, 0));
		if (!poly)
			continue;
		if (i)
		{
			poly->code |= 2;
			poly->tpage &= 0xFF9F;
			poly->r0 = static_cast<u8>(red);
			poly->g0 = static_cast<u8>(green);
			poly->b0 = 0;
		}
	}
}

// @Bogus
static i32 storyDone(void)
{
	for (i32 i = 0; i < SM2_NUM_LEVELS; i++)
		if (!G_SAVE_GAME.field_56[i])
			return 0;
	return 1;
}

// The first of the levels that were won the fewest times (0x8007A9B4)
// @Ok
static i32 nextLevel(void)
{
	i32 best = 0;
	for (i32 i = 1; i < SM2_NUM_LEVELS; i++)
		if (static_cast<u8>(G_SAVE_GAME.field_56[i]) < static_cast<u8>(G_SAVE_GAME.field_56[best]))
			best = i;
	return best;
}

// @Ok
// 0x805E4DEC. Returns CHOICE_NONE when nobody touched the controls.
static i32 mainMenu(i32 choice)
{
	SMainLine lines[MAIN_LINES + 1];
	mainMenuLines(lines);
	i32 line = 1;
	for (i32 i = 0; i <= MAIN_LINES; i++)
		if (lines[i].choice == choice)
			line = i;

	i32 next = nextLevel();
	i32 again = storyDone() && next == 0;
	Utils_CopyString(Levels[next].mName, G_SAVE_GAME.field_4, 9);

	i32 music = SFX_Play(0x812C, 0x2000, 0);
	Mess_SetTextJustify(0);
	Sm2Shell_ResetCamera();
	Spidey_CIcon* icon = new Spidey_CIcon(line < MAIN_LINES ? line : 1);
	static const u32 tracks[5] = { 0x805F3950, 0x805F3964, 0x805F3980, 0, 0 };
	CSm2Dummy* dummy = new CSm2Dummy("spidey", 50, -32, 0, tracks, 0);
	dummy->mPos.vz = 0x198000;
	dummy->mAngles.vy = 3584;
	G_MENU_EASE = 512;

	i32 repeat = 0, frame = 0, result = CHOICE_NONE;
	while (1)
	{
		i32 vblanks = Sm2Shell_Begin();
		i32 at = lines[line].choice;
		if (at == CHOICE_NEW || at == CHOICE_TRAINING || at == CHOICE_QUIT ||
			(at == CHOICE_CONTINUE && SM2_CAN_CONTINUE))
			dummy->Render();
		else
			Sm2Shell_RenderItem(at == CHOICE_CONTINUE ? 0 : static_cast<CItem*>(icon));
		Shell_DrawBackground();
		mainMenuSpider(line, lines[line].y, frame++);

		PShell_DefaultText();
		Mess_SetRGB(0x6B, 0x5D, 0xA7, 0);
		Mess_SetRGBBottom(0x3E, 0x36, 0x60);
		if (at == CHOICE_CONTINUE)
		{
			if (!SM2_CAN_CONTINUE)
			{
				Mess_DrawText(256, 0x6E, Sm2_ExeTextAt(0x800A3BE0), 0, 0x1000);
				Mess_DrawText(256, 0x82, Sm2_ExeTextAt(0x800A3BE4), 0, 0x1000);
			}
			else if (again)
				Mess_DrawText(256, 0xA2, Sm2_ExeTextAt(0x800A3BE8), 0, 0x1000);
			else
				Mess_DrawText(256, 0xB2, Levels[next].mDisplayName, 0, 0x1000);
		}

		const char* card = Sm2_ExeTextAt(0x800A3BF0);
		PShell_SmallFont();
		PShell_LowText();
		Mess_ShadowsOff();
		for (i32 i = 0; i <= MAIN_LINES; i++)
		{
			if (i == line)
				continue;
			fitLine(&lines[i]);
			Mess_DrawText(lines[i].x, lines[i].y, lines[i].text, 0, 0x1000);
			if (lines[i].choice == CHOICE_MEMORY)
				Mess_DrawText(lines[i].x, lines[i].y + 11, card, 0, 0x1000);
		}
		PShell_NormalFont();
		PShell_DefaultText();
		Mess_ShadowsOn();
		i32 memory = at == CHOICE_MEMORY;
		fitLine(&lines[line]);
		if (line == QUIT_LINE)
			Mess_DrawText(lines[line].x, lines[line].y, lines[line].text, 0, 0x1000);
		else
			Shell_DrawTitleBar(lines[line].x, lines[line].y, lines[line].text, 0,
				line >= 4 ? 512 : 0, 0x50, memory ? -19 : -20, memory ? 0x26 : 0x1D);
		if (memory)
			Mess_DrawText(lines[line].x, lines[line].y + 13, card, 0, 0x1000);
		fitLine(0);

		Sm2Shell_Input();
		if (G_PAD_IDLE_TIME > IDLE_LIMIT)
			break;

		i32 old = line;
		if (PCSHELL_MouseMoved())
		{
			for (i32 i = 0; i <= MAIN_LINES; i++)
				if (PCSHELL_IsMouseOverText(lines[i].text, lines[i].x, lines[i].y, 0))
					line = i;
		}
		i32 picked = PCSHELL_CheckTriggers(TRIG_ACCEPT | TRIG_START, 1, 1);
		if (PCSHELL_CheckTriggers(TRIG_CLICK, 1, 1))
			picked |= PCSHELL_IsMouseOverText(lines[line].text, lines[line].x, lines[line].y, 0);
		if (picked)
		{
			if (lines[line].choice != CHOICE_CONTINUE || SM2_CAN_CONTINUE)
			{
				SFX_Play(0x1F, 0x2000, 0);
				result = lines[line].choice;
				break;
			}
			SFX_Play(0x1B, 0x2000, 0);
		}
		if (Sm2Shell_Back())
			line = QUIT_LINE;

		if (PCSHELL_CheckTriggers(TRIG_UP | TRIG_DOWN, 0, 0))
		{
			if (repeat == 0 || (repeat > 20 && !(repeat & 1)))
			{
				if (PCSHELL_CheckTriggers(TRIG_UP, 0, 0))
					line = line ? line - 1 : MAIN_LINES;
				else
					line = line < MAIN_LINES ? line + 1 : 0;
			}
			repeat++;
		}
		else
			repeat = 0;
		if (PCSHELL_CheckTriggers(TRIG_RIGHT, 1, 1) && line < 4)
			line += 4;
		else if (PCSHELL_CheckTriggers(TRIG_LEFT, 1, 1) && line >= 4 && line < MAIN_LINES)
			line -= 4;
		if (line != old)
			SFX_Play(0x29, 0x3FFF, 0);

		mainMenuTrack(dummy, lines[line].choice);
		dummy->AI();
		if (line < MAIN_LINES)
			icon->SetIcon(line);
		icon->AI();
		Bit_Move();
		Bit_RemoveDeadBits();
		Sm2Shell_End(vblanks);
	}
	delete icon;
	delete dummy;
	Init_KillAll();
	Pause(1);
	Sm2Shell_Sync();
	Pad_ClearTriggers(G_SCONTROL);
	SFX_Stop(music);
	return result;
}

// ------------------------------------------------- screens around a level

// @Ok
// 0x80079FB8
void Sm2_ShowMessage(const char* text)
{
	Pad_ClearTriggers(G_SCONTROL);
	while (1)
	{
		i32 vblanks = Sm2Shell_Begin();
		PShell_NormalFont();
		Mess_SetTextJustify(0);
		Mess_SetRGB(0x80, 0x80, 0x80, 0);
		Mess_SetRGBBottom(0x45, 0x3C, 0x6B);
		Mess_DrawText(0x100, 0x6E, text, 0, 0x1000);
		Mess_DrawText(0x100, 0x8C, Sm2_ExeTextAt(0x800A3A34), 0, 0x1000);
		if (G_SCENE_RELATED)
			PCGfx_EndScene(1);
		Pad_Update();
		if (PCSHELL_CheckTriggers(TRIG_ACCEPT | TRIG_START | TRIG_CLICK, 1, 1))
			break;
		Sm2Shell_End(vblanks);
	}
	SFX_Play(0x1F, 0x2000, 0);
	Pause(1);
	Sm2Shell_Sync();
	Pad_ClearTriggers(G_SCONTROL);
}

// @Ok
// 0x8007B858
i32 Sm2_FirstLevelMenu(void)
{
	PShell_NormalFont();
	Pad_ClearTriggers(G_SCONTROL);
	CMenu* menu = new CMenu(0x100, 0, 0, 0x100, 0x100, 0x10);
	menu->mLineSep = 0xE;
	menu->AddEntry(Sm2_ExeTextAt(0x800A3A34));
	menu->AddEntry(Sm2_ExeTextAt(0x800A3CB4));
	menu->CentreY();
	menu->Zoom(0);
	while (1)
	{
		i32 vblanks = Sm2Shell_Begin();
		PShell_NormalFont();
		menu->Display();
		Sm2Shell_Input();
		menu->Update();
		if (Sm2Shell_Picked(menu))
			break;
		Sm2Shell_End(vblanks);
	}
	SFX_Play(0x1F, 0x2000, 0);
	i32 line = menu->mLine;
	Sm2Shell_CloseMenu(menu);
	return line == 1;
}

// 1 = lesson, 2 = challenge
// @Bogus
static i32 trainingLevel(void)
{
	i32 level = Trig_GetLevelId();
	if (level >= 0x8801 && level <= 0x8807)
		return 1;
	return level >= 0x8808 && level <= 0x880E ? 2 : 0;
}

// @Ok
void Sm2_PauseMenu(CMenu* menu)
{
	menu->AddEntry(Sm2_ExeTextAt(0x800A3CBC));
	i32 kind = trainingLevel();
	if (kind)
		menu->AddEntry(Sm2_ExeTextAt(kind == 2 ? 0x800A3CB8 : 0x800A3CB4));
}

// @Ok
i32 Sm2_PauseMenuExit(CMenu* menu)
{
	if (menu->ChoiceIs(Sm2_ExeTextAt(0x800A3CBC)))
		return 7;
	return menu->ChoiceIs(Sm2_ExeTextAt(0x800A3CB4)) || menu->ChoiceIs(Sm2_ExeTextAt(0x800A3CB8)) ? 10 : 0;
}

// ----------------------------------------------------- training and records

// @Ok
// 0x805E9BE0: kid mode or normal, for the lessons and the records. 0 = back.
static i32 chooseKidMode(void)
{
	PShell_NormalFont();
	CMenu* menu = new CMenu(256, 0, 0, 256, 256, 16);
	menu->AddEntry(Sm2_ExeTextAt(0x800A3AB4));
	menu->AddEntry(Sm2_ExeTextAt(0x800A3ABC));
	menu->CentreY();
	menu->SetLine(SM2_TRAINING_KID ? 0 : 1);
	menu->Zoom(0);
	SAnimFrame* kiddy = Spool_FindAnim("kiddy", 1);

	// The little Spider-Man comes down while kid mode is marked. When it is
	// picked he bounces once and falls out of the picture.
	i32 titleX = 0, y = 0, scale = 0x100, angle = 0, leaving = 0, picked = 0;
	while (1)
	{
		i32 vblanks = Sm2Shell_Begin();
		if (kiddy)
			Shell_DrawKiddy(kiddy, 0x14A, y, menu->mLine == 0 && !leaving, scale);
		Shell_DrawBackground();
		Sm2Shell_Title(titleX, Sm2_ExeTextAt(0x800A3D68));
		menu->Display();
		if (menu->FinishedZooming())
		{
			PShell_InstructionalText();
			Mess_DrawText(256, 0xA8, Sm2_ExeTextAt(0x800A3CAC), 0, 0x1000);
			PShell_DefaultText();
		}
		Sm2Shell_EaseTitle(&titleX);
		if (leaving || y > 0x90)
		{
			angle += 400;
			if (angle <= 0x800)
				scale = 0x100 - (G_RCOSSIN_TBL[angle & 0xFFF].sin >> 5);
			else
			{
				angle = 0x800;
				scale = 0x100;
				if (leaving)
					y -= 15;
			}
		}
		if (!leaving)
			y = y + 15 > 0x90 ? 0x90 : y + 15;
		else if (y < -15)
			break;
		Sm2Shell_Input();
		if (!leaving)
		{
			menu->Update();
			if (Sm2Shell_Back())
			{
				SFX_Play(0x23, 0x2000, 0);
				break;
			}
			if (Sm2Shell_Picked(menu))
			{
				SFX_Play(0x1F, 0x2000, 0);
				picked = 1;
				SM2_TRAINING_KID = menu->mLine == 0;
				DifficultyLevel = menu->mLine == 0 ? 0 : 2;
				if (menu->mLine != 0)
					break;
				leaving = 1;
				angle = 0;
			}
		}
		Sm2Shell_End(vblanks);
	}
	Sm2Shell_CloseMenu(menu);
	return picked;
}

// @Bogus
static i32 trainingMask(void)
{
	// both bytes start with the first lesson open
	return SM2_TRAINING_DONE[SM2_TRAINING_KID ? 0 : 1] | 1;
}

// @Ok
// 0x805EA0A4. 0 = back.
static i32 chooseSession(void)
{
	SSm2ListLine lines[3];
	for (i32 i = 0; i < 3; i++)
		listLine(&lines[i], 0x800A3D6C + 4 * i, 0x800A3D7C, 0xA8);
	lines[1].off = !(trainingMask() & 2);
	i32 line = gSession - 1;
	if (lines[line].off)
		line = 0;
	return Sm2Shell_List(Sm2_ExeTextAt(0x800A3D78), lines, 3, line) + 1;
}

const u32 EXE_COURSES = 0x800B326C;       // {title, level}: city, 7, 7
const u32 EXE_COURSE_ORDER = 0x805F4A18;

// @Ok
// 0x805E9748. The lessons in the order they open. A won lesson opens the
// next one and its challenge. Returns 1 when a level was picked.
static i32 chooseCourse(i32 records, i32 challenge)
{
	const u8* order = Sm2_ExeData(EXE_COURSE_ORDER, 7);
	SSm2ListLine lines[7];
	for (i32 i = 0; i < 7; i++)
	{
		listLine(&lines[i], EXE_COURSES + 8 * (1 + 7 * challenge + order[i]),
			challenge ? 0x800A3C6C : 0x800A3C68, 200);
		lines[i].off = !records && !((trainingMask() >> (i + challenge)) & 1);
	}
	const char* title = Sm2_ExeTextAt(records ? 0x800A3D30 : challenge ? 0x800A3D38 : 0x800A3D34);
	i32 line = 0;
	while (1)
	{
		line = Sm2Shell_List(title, lines, 7, line);
		if (line < 0)
			return 0;
		u32 row = EXE_COURSES + 8 * (1 + 7 * challenge + order[line]);
		if (!records)
		{
			Utils_CopyString(Sm2_ExeTextAt(row + 4), G_SAVE_GAME.field_4, 9);
			G_SAVE_GAME.mRestartPointName[0] = 0;
			return 1;
		}
		Sm2_ShowRecord(order[line]);
	}
}

// @Ok
// From 0x80019810 and 0x80031F30
void Sm2_LeaveForTraining(i32 challenge)
{
	gSession = challenge ? 2 : 1;
	SM2_TRAINING_KID = DifficultyLevel == 0;
	*reinterpret_cast<u8*>(0x0060CFC7) = DifficultyLevel == 0;
	DifficultyLevel = DifficultyLevel == 0 ? 0 : 2;
}

// @Ok
// The training part of 0x805F1EE8. Returns 1 when a level was picked.
static i32 training(i32 fromGame)
{
	while (fromGame || chooseKidMode())
	{
		while (fromGame || (gSession = chooseSession()) > 0)
		{
			fromGame = 0;
			i32 picked = 1;
			if (gSession == 3)
			{
				Utils_CopyString(Sm2_ExeTextAt(EXE_COURSES + 4), G_SAVE_GAME.field_4, 9);
				G_SAVE_GAME.mRestartPointName[0] = 0;
			}
			else
				picked = chooseCourse(0, gSession - 1);
			if (picked)
			{
				memset(SM2_PROGRESS->mPowers, 0, 3);
				Sm2_ApplyPowers();
				if (SM2_COSTUME != 0)
				{
					SM2_COSTUME = 0;
					Sm2_SetCostume(0);
				}
				return 1;
			}
		}
		gSession = 1;
	}
	return 0;
}

// ------------------------------------------------------ gallery and special

// @Ok
// 0x805EB12C and the loop in 0x805F1EE8
static void gallery(void)
{
	i32 line = 0;
	while (1)
	{
		SSm2ListLine lines[6];
		listLine(&lines[0], 0x800A3CF0, 0x800A3C70, 200);
		listLine(&lines[1], 0x800A3CF4, 0x800A3C74, 200);
		listLine(&lines[2], 0x800A3CF8, 0x800A3C78, 200);
		listLine(&lines[3], 0x800A3CFC, 0x800A3C7C, 200);
		listLine(&lines[4], 0x800A3D00, 0x800A3C80, 0xBB);
		lines[4].hint[1] = Sm2_ExeTextAt(0x800A3C84);
		lines[4].hintY[1] = 200;
		listLine(&lines[5], 0x800A3D08, 0x800A3CA0, 0xBB);
		lines[1].locked = SM2_MOVIE_MASK == 0;
		lines[2].locked = SM2_COMIC_MASK == 0;
		lines[3].locked = Sm2_GetHeadlines() == 0;
		lines[4].locked = !SM2_STORYBOARDS;
		lines[5].locked = Sm2_GetPortfolio() == 0;
		line = Sm2Shell_List(Sm2_ExeTextAt(0x800A3D3C), lines, 6, line);
		switch (line)
		{
			case 0: Sm2_CharacterViewer(); break;
			case 1: Sm2_MovieViewer(); break;
			case 2: Sm2_ComicViewer(); break;
			case 3: Sm2_HeadlineViewer(); break;
			case 4: Sm2_StoryboardViewer(); break;
			case 5: Sm2_PortfolioViewer(); break;
			default: return;
		}
	}
}

// @Ok
// 0x805EDB00
static void cheats(void)
{
	const u32 EXE_CHEATS = 0x800B3330;   // {code, title} x 10
	char name[INPUT_MAX_SIZE];
	const char* text = 0;
	while (1)
	{
		memset(name, 0, sizeof(name));
		if (!Shell_InputName(name, 1, 1, text))
			return;
		i32 found = -1;
		for (i32 i = 0; i < 10; i++)
			if (Utils_CompareStrings(name, Sm2_ExeTextAt(EXE_CHEATS + 8 * i)))
				found = i;
		if (found < 0)
		{
			SFX_Play(0x1B, 0x2000, 0);
			text = 0;
			continue;
		}
		SFX_Play(0x1D, 0x2000, 0);
		Redbook_XAPlay(0x1E, 9, 0);
		text = Sm2_ExeTextAt(EXE_CHEATS + 8 * found + 4);
		Sm2_Cheat(found);
	}
}

// @Ok
// 0x805EDC88 and the loop in 0x805F1EE8. Returns 1 when a level was picked.
static i32 special(void)
{
	i32 line = 0;
	while (1)
	{
		SSm2ListLine lines[5];
		for (i32 i = 0; i < 2; i++)
		{
			listLine(&lines[i], i ? 0x800A3D44 : 0x800A3A9C, 0x800A3C88, 0xB4);
			lines[i].hint[1] = Sm2_ExeTextAt(0x800A3C8C);
			lines[i].hintY[1] = 0xC1;
		}
		listLine(&lines[2], 0x800A3AA0, 0x800A3C90, 0xB4);
		lines[2].hint[1] = Sm2_ExeTextAt(0x800A3C94);
		lines[2].hintY[1] = 0xC1;
		listLine(&lines[3], 0x800A3D0C, 0x800A3C98, 0xB4);
		listLine(&lines[4], 0x800A3D04, 0x800A3C9C, 0xB4);
		lines[1].locked = !SM2_PROGRESS->mCreateSpider;
		i32 anyDone = Sm2_AllLevelsCheat();
		for (i32 i = 0; i < SM2_NUM_LEVELS; i++)
			anyDone |= G_SAVE_GAME.field_56[i];
		lines[4].off = !anyDone;
		line = Sm2Shell_List(Sm2_ExeTextAt(0x800A3D58), lines, 5, line);
		switch (line)
		{
			case 0: Sm2_CostumeViewer(); break;
			case 1: Sm2_CreateSpider(); break;
			case 2:
				Utils_CopyString("cred_t", G_SAVE_GAME.field_4, 9);
				G_SAVE_GAME.mRestartPointName[0] = 0;
				return 2;
			case 3: cheats(); break;
			case 4:
				while (Shell_LevelSelect())
				{
					if (!Sm2_AllLevelsCheat())
					{
						DifficultyLevel = G_SAVE_GAME.mDifficulty;
						return 1;
					}
					if (Shell_Difficulty(0))
						return 1;
				}
				break;
			default: return 0;
		}
	}
}

// -------------------------------------------------------------------- shell

// @Bogus
static void memoryCard(void)
{
	i32 choice = 20;
	while ((choice = Shell_MemoryCard(static_cast<EShellResult>(choice))) != 0)
	{
		if (choice == 20 && Shell_LoadGame())
		{
			DifficultyLevel = G_SAVE_GAME.mDifficulty;
			Sm2_ApplyPowers();
			Sm2_SetCostume(static_cast<u8>(SM2_COSTUME));
			return;
		}
		if (choice == 21)
		{
			i32 fromGame = 0;
			u32 saved = 0;
			Shell_SaveGame(reinterpret_cast<const u32*>(&fromGame), &saved);
			if (saved)
				return;
		}
	}
}

// @Bogus
static void options(void)
{
	i32 choice = 14;
	while ((choice = Shell_Options(static_cast<EShellResult>(choice))) != 0)
	{
		switch (choice)
		{
			case 3: memoryCard(); break;
			case 14: PCSHELL_DoControllerConfig(1); break;
			case 15: PCSHELL_DoControllerConfig(0); break;
			case 16: Shell_SFXMusic(); break;
			case 17: PCSHELL_DoDisplayOptions(); break;
			case 19: Shell_ScreenAdjust(); break;
			case SHELL_LANGUAGE: Shell_Language(); break;
			default: break;
		}
	}
}

// What the player carries from one level to the next
// @Bogus
static void clearCarried(void)
{
	u8* save = reinterpret_cast<u8*>(&G_SAVE_GAME);
	memset(save + 0x48, 0, 12);
	save[0x79] = 0;
	save[0x7A] = 0;
}

// @Ok
static void newGame(void)
{
	Utils_CopyString(Sm2_ExeText(0x800A1CE4), G_SAVE_GAME.field_4, 9);
	Utils_CopyString(Sm2_ExeText(0x800A1CED), G_SAVE_GAME.mRestartPointName, 50);
	Utils_CopyString("", reinterpret_cast<char*>(&G_SAVE_GAME.field_3F), 9);
	clearCarried();
	memset(G_SAVE_GAME.field_56, 0, SM2_NUM_LEVELS);
	SM2_CAN_CONTINUE = 1;
	G_SAVE_GAME.mDifficulty = static_cast<i8>(DifficultyLevel);
}

// @Ok
static void startDemo(void)
{
	Utils_CopyString(Sm2_ExeTextAt(0x805F31BC + 4 * gDemoLevel), G_SAVE_GAME.field_4, 9);
	G_SAVE_GAME.mRestartPointName[0] = 0;
	if (++gDemoLevel > 3)
		gDemoLevel = 0;
	G_FORCE_LEVEL_EXIT = 1;
	gDemoCostume = static_cast<u8>(SM2_COSTUME);
	SM2_COSTUME = 0;
	Sm2_ClearPowers();
	Sm2_SetCostume(0);
}

// The loop of 0x805F1EE8. Returns when a level was picked or the game ends.
// @Ok
static void shellLoop(i32 fromGame)
{
	if (G_SHOW_TITLE)
		gShowTitle = 1;
	G_SHOW_TITLE = 0;
	if (gShowTitle)
	{
		if (titleScreen())
		{
			startDemo();
			return;
		}
		gShowTitle = 0;
		GameFMV_PlayMovie(SM2_HELLO, 1, 1, 1.0f);
		// a movie takes the fonts and the picture setup away
		PShell_NormalFont();
	}
	G_PAD_IDLE_TIME = 0;
	i32 choice = SM2_CAN_CONTINUE ? CHOICE_CONTINUE : CHOICE_NEW;
	while (1)
	{
		if (fromGame)
			choice = CHOICE_TRAINING;
		else
			choice = mainMenu(choice);
		switch (choice)
		{
			case CHOICE_NONE:
				startDemo();
				return;
			case CHOICE_NEW:
				if (Shell_Difficulty(1))
				{
					newGame();
					return;
				}
				break;
			case CHOICE_CONTINUE:
				DifficultyLevel = G_SAVE_GAME.mDifficulty;
				G_SAVE_GAME.mRestartPointName[0] = 0;
				return;
			case CHOICE_MEMORY:
				memoryCard();
				choice = SM2_CAN_CONTINUE ? CHOICE_CONTINUE : CHOICE_NEW;
				break;
			case CHOICE_OPTIONS:
				options();
				break;
			case CHOICE_TRAINING:
				if (training(fromGame))
				{
					gPshellArmorRealted = 1;
					return;
				}
				fromGame = 0;
				break;
			case CHOICE_RECORDS:
				while (chooseKidMode())
					chooseCourse(1, 1);
				break;
			case CHOICE_GALLERY:
				gallery();
				break;
			case CHOICE_SPECIAL:
			{
				i32 picked = special();
				if (picked == 2)
					clearCarried();
				if (picked)
					return;
				break;
			}
			case CHOICE_QUIT:
				G_QUIT_FLAG = 1;
				return;
			default:
				break;
		}
	}
}

// @Ok
// 0x805F1EE8
void Sm2_DoShell(const i32* flags)
{
	DXINIT_SetDisplayOptions(640, 480, 16, gLowGraphics, gBrightnessRelated);
	PCINPUT_SetMouseBounds(0, 0, 608, 448);
	PCINPUT_SetMousePosition(304, 224);
	gShellFromGame = 0;
	Sm2_RecordsPrepare();
	if (G_FORCE_LEVEL_EXIT)
	{
		// the demo ran without the costume of the player
		G_FORCE_LEVEL_EXIT = 0;
		SM2_COSTUME = static_cast<char>(gDemoCostume);
	}
	Sm2_ApplyPowers();
	PShell_Initialise();
	// after PShell_Initialise, or its unlock messages come before the title
	Shell_LoadLastSave();
	Sm2_ApplyPowers();
	Sm2_SetCostume(static_cast<u8>(SM2_COSTUME));
	gPshellArmorRealted = 0;
	G_FORCE_LEVEL_EXIT = 0;
	G_PAD_IDLE_TIME = 0;

	shellLoop(flags[0]);

	if (gPshellArmorRealted == 0)
		*reinterpret_cast<u8*>(0x0060CFC7) = DifficultyLevel == 0;
	Utils_InitialRand(G_VBLANKS);
	for (i32 i = 0; i < 10000; i++)
		Rnd(10);
	PShell_Cleanup();
}
