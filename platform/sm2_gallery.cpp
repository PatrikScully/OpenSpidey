// The gallery and the special screens of Enter Electro. Addresses are the
// ones of the PS1 program, the shell module starts at SM2_SHELL_BASE. Texts,
// tables and pictures come from the user's disc.
#include "sm2_gallery.h"
#include "language.h"
#include "sm2_costume.h"
#include "sm2_dummy.h"
#include "sm2_exe.h"
#include "sm2_game.h"
#include "sm2_movie.h"
#include "sm2_picture.h"
#include "sm2_records.h"
#include "sm2_save.h"
#include "sm2_shell.h"
#include "sm2_wad.h"
#include "plat.h"
#include "../src/bit.h"
#include "../src/bullet.h"
#include "../src/db.h"
#include "../src/init.h"
#include "../src/m3dinit.h"
#include "../src/mess.h"
#include "../src/panel.h"
#include "../src/PCGfx.h"
#include "../src/PCShell.h"
#include "../src/ps2funcs.h"
#include "../src/ps2gamefmv.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2m3d.h"
#include "../src/ps2pad.h"
#include "../src/pshell.h"
#include "../src/shell.h"
#include "../src/spool.h"
#include "../src/SpideyDX.h"
#include "../src/utils.h"
#include <cstdio>
#include <cstring>

extern i32 gPcIcons[5];
extern u8 gWhatIf;

const u32 TRIG_ACCEPT = 0x10010, TRIG_START = 0x40000, TRIG_BACK = 0x20220, TRIG_CLICK = 0x100;
const u32 TRIG_UP = 4097, TRIG_DOWN = 8194, TRIG_LEFT = 16388, TRIG_RIGHT = 32776;
const u32 TRIG_ZOOM_IN = 0x100000, TRIG_ZOOM_OUT = 0x200000;
const u32 TEXT_LOCKED = 0x800A3CC4;

// gShowAllLevels in shell.cpp, the level select reads it too (PS1 0x800C21D8)
static i32& gAllLevels = *reinterpret_cast<i32*>(0x0060CFD8);

// ---------------------------------------------------------------- the texts

const i32 BIO_WIDTH = 0xA7;

// A text of charbio.dat. The file is a list of {1, name, lines}. Null when
// there is none.
class CSm2Bios
{
	public:
		// @Ok
		CSm2Bios(void) : mData(0), mSize(0), mText(0), mAt(0)
		{
			mData = Lang_File("charbio.dat", &mSize);
			if (!mData)
				mData = Sm2_WadLoad("charbio.dat", &mSize);
			mBox = 0;
			mBoxDelay = 5;
			start(0);
		}
		// @Ok
		~CSm2Bios(void)
		{
			delete[] mData;
			delete mBox;
		}
		void Pick(const char* name);
		void Draw(void);

	private:
		void fit(void);
		// @Ok
		void start(const u8* text)
		{
			mText = text;
			mLines = 0;
			mScale = 0x100;
			mWait = 2;
			mWhite = 2;
		}

		u8* mData;
		u32 mSize;
		const u8* mText;
		u32 mAt;
		CExpandingBox* mBox;
		i32 mBoxDelay, mLines, mWait, mWhite, mScale;
};

// @Ok
// 0x805E59B0
void CSm2Bios::Pick(const char* name)
{
	start(0);
	for (u32 i = 0; mData && i + 1 < mSize; i++)
	{
		const char* at = reinterpret_cast<const char*>(mData + i + 1);
		if (mData[i] != 1 || !memchr(at, 0, mSize - i - 1) || !Utils_CompareStrings(at, name))
			continue;
		start(mData + i + 1 + strlen(at) + 1);
		fit();
		return;
	}
}

// @Bogus
// The font is a bit wider than the one on a PS1. A text with a line that is
// too long for the box gets smaller.
void CSm2Bios::fit(void)
{
	i32 widest = BIO_WIDTH;
	const u8* end = mData + mSize;
	Shell_VerySmallFont();
	for (const u8* p = mText; p < end && *p != 1 && *p != 0xFF; )
	{
		if (*p == 2)
		{
			p += 4;
			continue;
		}
		const u8* next = static_cast<const u8*>(memchr(p, 0, end - p));
		if (!next)
			break;
		i32 width = Mess_TextWidth(reinterpret_cast<const char*>(p));
		if (width > widest)
			widest = width;
		p = next + 1;
	}
	mScale = 0x100 * BIO_WIDTH / widest;
}

// @Ok
// The box on the right, 16 wider than on a PS1. A line comes every second frame, the new one is
// white.
void CSm2Bios::Draw(void)
{
	if (mBoxDelay && --mBoxDelay == 0)
		mBox = new CExpandingBox(0x14A, 0x3A, 0xB0, 0x75, 0, 0, 0x1E, 0xF, 0);
	if (!mBox)
		return;
	if (mBox->field_30 && mText)
	{
		Shell_VerySmallFont();
		Mess_SetTextJustify(1);
		Mess_SetRGB(0x45, 0x3C, 0x6B, 0);
		Mess_SetRGBBottom(0x45, 0x3C, 0x6B);
		if (mWait && --mWait == 0)
		{
			mLines++;
			mWait = 2;
			mWhite = 2;
		}
		if (mWhite)
			mWhite--;
		const u8* end = mData + mSize;
		i32 line = 0, y = 0x46;
		for (const u8* p = mText; p < end && *p != 1 && *p != 0xFF && line < mLines; )
		{
			if (*p == 2)
			{
				if (end - p < 4)
					break;
				Mess_SetRGB(p[1], p[2], p[3], 0);
				p += 4;
				continue;
			}
			const u8* next = static_cast<const u8*>(memchr(p, 0, end - p));
			if (!next)
				break;
			if (mWhite && line == mLines - 1)
				Mess_SetRGB(0xFF, 0xFF, 0xFF, 0);
			Mess_SetScale(mScale);
			Mess_DrawText(0x14F, y, reinterpret_cast<const char*>(p), 0, 0x1000);
			Mess_SetScale(0x100);
			y += 10;
			line++;
			p = next + 1;
		}
	}
	mBox->Display();
}

// ------------------------------------------------------------- the models

// The camera that goes around a model
struct SOrbit
{
	i32 zoom, least, most, step;
};

// @Ok
// The last part of 0x805E5A4C
static void orbitMove(SOrbit* orbit)
{
	if (PCSHELL_CheckTriggers(TRIG_ZOOM_IN, 0, 0))
		orbit->zoom -= orbit->step;
	if (PCSHELL_CheckTriggers(TRIG_ZOOM_OUT, 0, 0))
		orbit->zoom += orbit->step;
	if (orbit->zoom < orbit->least)
		orbit->zoom = orbit->least;
	if (orbit->zoom > orbit->most)
		orbit->zoom = orbit->most;
	i32 angle = G_MIKE_CAMERA[0].Angles.vy;
	if (PCSHELL_CheckTriggers(TRIG_LEFT, 0, 0))
		angle -= 0x40;
	else if (PCSHELL_CheckTriggers(TRIG_RIGHT, 0, 0))
		angle += 0x40;
	angle &= 0xFFF;
	G_MIKE_CAMERA[0].Angles.vy = static_cast<i16>(angle);
	G_MIKE_CAMERA[0].Position.vx = -(orbit->zoom * G_RCOSSIN_TBL[angle].sin) >> 12;
	G_MIKE_CAMERA[0].Position.vz = -(orbit->zoom * G_RCOSSIN_TBL[angle].cos) >> 12;
}

// The buttons of the model screens, at the places the first game has them
// @Bogus
static void orbitHelp(void)
{
	Shell_VerySmallFont();
	Mess_SetRGB(100, 100, 100, 0);
	Mess_SetRGBBottom(100, 100, 100);
	Mess_SetShadowRGB(0xFF);
	Mess_SetTextJustify(1);
	Mess_DrawText(75, 194, Sm2_ExeTextAt(0x800A3BF4), 0, 0x1000);
	Mess_DrawText(75, 211, Sm2_ExeTextAt(0x800A3BF8), 0, 0x1000);
	Mess_DrawText(75, 228, Sm2_ExeTextAt(0x800A3BFC), 0, 0x1000);
	PCGfx_DrawTexture2D(gPcIcons[0], 17, 181, 1.0f, 0xFF808080, 8, -3.0f);
	PCGfx_DrawTexture2D(gPcIcons[1], 45, 181, 1.0f, 0xFF808080, 8, -3.0f);
	PCGfx_DrawTexture2D(gPcIcons[3], 45, 198, 1.0f, 0xFF808080, 8, -3.0f);
	PCGfx_DrawTexture2D(gPcIcons[4], 45, 215, 1.0f, 0xFF808080, 8, -3.0f);
}

// @Bogus
static void orbitObjects(CSm2Dummy* dummy)
{
	dummy->AI();
	CallAI(BulletList);
	CallAI(MiscList);
	Bit_Move();
	Bit_RemoveDeadBits();
}

// @Bogus
static CMenu* listMenu(i32 x, i32 y, i32 step, i32 visible)
{
	CMenu* menu = new CMenu(x, y, 1, 0xC0, 0xC0, step);
	menu->scrollbar_one = 1;
	menu->scrollbar_zero = 0;
	if (visible)
		menu->field_1B = static_cast<u8>(visible);
	return menu;
}

// @Bogus
static void lockedLine(CMenu* menu)
{
	menu->AddEntry(Sm2_ExeTextAt(TEXT_LOCKED));
	menu->SetRedText(static_cast<u8>(menu->mNumLines - 1));
}

const i32 NUM_CHARACTERS = 20;
const u32 EXE_CHARACTERS = 0x805F3DFC, CHARACTER_SIZE = 0x44;
// i32 fields of a row
enum
{
	CHAR_TITLE, CHAR_MODEL, CHAR_TYPE, CHAR_BIO, CHAR_ZOOM,
	CHAR_ZOOM_MIN, CHAR_ZOOM_MAX,
	CHAR_STEP, CHAR_Y, CHAR_ANIM, CHAR_TRACKS, CHAR_VOICE = 15
};

// @Bogus
static u32 characterField(i32 character, i32 field)
{
	return EXE_CHARACTERS + CHARACTER_SIZE * character + 4 * field;
}

// @Bogus
static CSm2Dummy* characterModel(i32 character, SOrbit* orbit)
{
	u32 tracks[5];
	for (i32 i = 0; i < 5; i++)
		tracks[i] = Sm2_ExeWord(characterField(character, CHAR_TRACKS + i));
	orbit->zoom = Sm2_ExeWord(characterField(character, CHAR_ZOOM));
	orbit->least = Sm2_ExeWord(characterField(character, CHAR_ZOOM_MIN));
	orbit->most = Sm2_ExeWord(characterField(character, CHAR_ZOOM_MAX));
	orbit->step = Sm2_ExeWord(characterField(character, CHAR_STEP));
	Sm2Shell_ResetCamera();
	return new CSm2Dummy(Sm2_ExeTextAt(characterField(character, CHAR_MODEL)),
		Sm2_ExeWord(characterField(character, CHAR_TYPE)),
		Sm2_ExeWord(characterField(character, CHAR_Y)),
		Sm2_ExeWord(characterField(character, CHAR_ANIM)), tracks,
		Sm2_ExeWord(characterField(character, CHAR_VOICE)));
}

// @Ok
// 0x805E5A4C
void Sm2_CharacterViewer(void)
{
	Shell_VerySmallFont();
	CMenu* menu = listMenu(0x28, 0x48, 9, 12);
	i32 i;
	for (i = 0; i < NUM_CHARACTERS; i++)
	{
		if (SM2_CHARACTER_MASK & (1 << i))
		{
			menu->AddEntry(Sm2_ExeTextAt(characterField(i, CHAR_TITLE)));
			menu->mEntry[i].unk_c = 0x69;
			menu->mEntry[i].unk_d = 0x69;
			menu->mEntry[i].unk_e = 0;
		}
		else
			lockedLine(menu);
	}
	menu->NonGouraud();
	menu->Zoom(2);

	SOrbit orbit;
	i32 character = 0, change = 0, titleX = 0;
	CSm2Dummy* dummy = characterModel(character, &orbit);
	CSm2Bios* bios = new CSm2Bios();
	bios->Pick(Sm2_ExeTextAt(characterField(character, CHAR_MODEL)));
	G_MENU_EASE = 0x180;
	while (1)
	{
		i32 vblanks = Sm2Shell_Begin();
		Mess_SetSort(0xFFF);
		if (menu->FinishedZooming())
			orbitHelp();
		Shell_VerySmallFont();
		menu->Display();
		if (!change)
			dummy->Render();
		bios->Draw();
		Sm2Shell_Title(titleX, Sm2_ExeTextAt(0x800A3D28));
		Shell_DrawBackground();
		titleX = PShell_MoveTowards(titleX, 0xA0);
		if (change && --change == 0)
		{
			delete dummy;
			Init_KillAll();
			dummy = characterModel(character, &orbit);
		}
		Mess_Update();
		Sm2Shell_Input();
		if (Sm2Shell_Back())
			break;
		Shell_VerySmallFont();
		menu->Update();
		if (Sm2Shell_Picked(menu))
		{
			i32 line = menu->mLine;
			if (line >= NUM_CHARACTERS || !(SM2_CHARACTER_MASK & (1 << line)))
				SFX_Play(0x1B, 0x2000, 0);
			else
			{
				SFX_Play(0x1F, 0x2000, 0);
				character = line;
				change = 3;
				bios->Pick(Sm2_ExeTextAt(characterField(character, CHAR_MODEL)));
			}
		}
		orbitObjects(dummy);
		orbitMove(&orbit);
		Sm2Shell_End(vblanks);
	}
	SFX_Play(0x23, 0x2000, 0);
	delete dummy;
	delete bios;
	Sm2Shell_CloseMenu(menu);
	Init_KillAll();
	PShell_NormalFont();
}

// ------------------------------------------------------------- the costumes

const u32 EXE_COSTUMES = 0x805F4514;   // {title, text, voice}
static const u32 gSpideyTracks[5] = { 0x805F3990, 0x805F39A0, 0x805F39B4, 0, 0 };

// The names the texts have in charbio.dat, by costume (0x805F1EE8)
static const u32 gCostumeTexts[SM2_NUM_COSTUMES] =
{
	0x805F2FA8, 0x805F4A54, 0x805F4A5C, 0x805F4A64, 0x805F2FB4, 0x805F2FC0, 0x805F2FCC,
	0x805F4A6C, 0x805F4A74, 0x805F2FD8, 0x805F2E18, 0x805F2E28, 0x805F2E3C, 0x805F2E50,
	0x805F2E60, 0x805F2FEC, 0x805F2E7C, 0x805F2E90, 0x805F2EA0
};

// The powers a costume comes with, switch at the end of 0x805EC230
// @Ok
static void costumePowers(i32 costume)
{
	static const u8 powers[SM2_NUM_COSTUMES][3] =
	{
		{ 0, 0, 0 }, { 4, 6, 2 }, { 4, 6, 5 }, { 1, 0, 0 }, { 4, 0, 0 }, { 5, 0, 0 },
		{ 6, 0, 0 }, { 4, 3, 0 }, { 0, 0, 0 }, { 3, 0, 0 }, { 4, 0, 0 }, { 4, 3, 2 },
		{ 1, 0, 0 }, { 7, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 7, 0, 0 }, { 7, 0, 0 },
		{ 0, 0, 0 }
	};
	memcpy(SM2_PROGRESS->mPowers, powers[costume], 3);
	Sm2_ApplyPowers();
}

// @Bogus
static i32 costumeOpen(i32 costume)
{
	return costume >= 0 && costume < SM2_NUM_COSTUMES && ((SM2_COSTUME_MASK >> costume) & 1);
}

// @Bogus
static i32 costumeInUse(void)
{
	i32 costume = static_cast<u8>(SM2_COSTUME);
	return costume < SM2_NUM_COSTUMES ? costume : 0;
}

// @Ok
// 0x805EC230
void Sm2_CostumeViewer(void)
{
	Shell_VerySmallFont();
	CMenu* menu = listMenu(0x18, 0x4B, 10, 10);
	for (i32 i = 0; i < SM2_NUM_COSTUMES; i++)
	{
		if (!costumeOpen(i))
		{
			lockedLine(menu);
			continue;
		}
		menu->AddEntry(Sm2_ExeTextAt(EXE_COSTUMES + 12 * i));
		SEntry* entry = &menu->mEntry[i];
		entry->field_14 = entry->field_15 = entry->field_16 = 0x80;
		entry->field_17 = 0x45;
		entry->field_18 = 0x3C;
		entry->field_19 = 0x6B;
	}
	menu->Zoom(2);
	menu->SetLine(static_cast<char>(costumeInUse()));

	SOrbit orbit = { 0x1C6, 300, 800, 10 };
	i32 change = 0, changed = 0, titleX = 0;
	Sm2Shell_ResetCamera();
	CSm2Dummy* dummy = new CSm2Dummy("spidey", 50, -32, 0, gSpideyTracks, 0);
	CSm2Bios* bios = new CSm2Bios();
	bios->Pick(Sm2_ExeText(gCostumeTexts[costumeInUse()]));
	G_MENU_EASE = 0x180;
	while (1)
	{
		i32 vblanks = Sm2Shell_Begin();
		Mess_SetSort(0xFFF);
		if (menu->FinishedZooming())
			orbitHelp();
		Shell_VerySmallFont();
		menu->Display();
		if (!change)
			dummy->Render();
		bios->Draw();
		Sm2Shell_Title(titleX, Sm2_ExeTextAt(0x800A3D40));
		Shell_DrawBackground();
		titleX = PShell_MoveTowards(titleX, 0x80);
		if (change && --change == 0)
		{
			Sm2_SetCostume(costumeInUse());
			dummy->ModelLoaded();
		}
		Mess_Update();
		Sm2Shell_Input();
		if (Sm2Shell_Back())
			break;
		Shell_VerySmallFont();
		menu->Update();
		if (Sm2Shell_Picked(menu))
		{
			i32 line = menu->mLine;
			if (!costumeOpen(line))
				SFX_Play(0x1B, 0x2000, 0);
			else if (line != costumeInUse())
			{
				SFX_Play(0x1F, 0x2000, 0);
				SM2_COSTUME = static_cast<char>(line);
				change = 2;
				changed = 1;
				bios->Pick(Sm2_ExeText(gCostumeTexts[line]));
				dummy->field_1C4 = Sm2_ExeWord(EXE_COSTUMES + 12 * line + 8);
				dummy->field_1C8 = G_VBLANKS;
				dummy->field_1CC = 0;
			}
		}
		orbitObjects(dummy);
		orbitMove(&orbit);
		Sm2Shell_End(vblanks);
	}
	SFX_Play(0x23, 0x2000, 0);
	delete dummy;
	delete bios;
	Sm2Shell_CloseMenu(menu);
	Sm2_SetCostume(costumeInUse());
	if (changed)
		costumePowers(costumeInUse());
	Init_KillAll();
	PShell_NormalFont();
}

const u32 EXE_POWERS = 0x805F45F8;   // eight names, the first one is "none"

// The list on the right side of create a spider: the costumes (slot 0) or
// the powers.
// @Bogus
static CMenu* createList(i32 slot)
{
	Shell_VerySmallFont();
	CMenu* menu = listMenu(0x136, 0x4B, 10, slot ? 0 : 11);
	i32 count = slot ? static_cast<i32>(SM2_NUM_POWERS) : SM2_NUM_COSTUMES;
	i32 now = slot ? SM2_PROGRESS->mPowers[slot - 1] : costumeInUse();
	for (i32 i = 0; i < count; i++)
	{
		i32 open = slot ? i == 0 || ((SM2_PROGRESS->mPowerMask >> (i - 1)) & 1) : costumeOpen(i);
		if (open)
			menu->AddEntry(Sm2_ExeTextAt(slot ? EXE_POWERS + 4 * i : EXE_COSTUMES + 12 * i));
		else
			lockedLine(menu);
	}
	menu->Zoom(slot ? 1 : 2);
	menu->SetLine(static_cast<char>(now));
	return menu;
}

// @Ok
// The pick of a line in that list, from 0x805ECEB4. Returns 0 when it is not
// allowed: locked, or a power that another slot has.
static i32 createPick(i32 slot, i32 line, i32* change)
{
	if (slot == 0)
	{
		if (!costumeOpen(line))
			return 0;
		if (line != costumeInUse())
		{
			SM2_COSTUME = static_cast<char>(line);
			*change = 2;
		}
		return 1;
	}
	if (line < 0 || line >= SM2_NUM_POWERS)
		return 0;
	if (line && !((SM2_PROGRESS->mPowerMask >> (line - 1)) & 1))
		return 0;
	for (i32 i = 0; i < 3 && line; i++)
		if (i != slot - 1 && SM2_PROGRESS->mPowers[i] == line)
			return 0;
	SM2_PROGRESS->mPowers[slot - 1] = static_cast<u8>(line);
	return 1;
}

// @Ok
// 0x805ECEB4
void Sm2_CreateSpider(void)
{
	PShell_SmallFont();
	CMenu* menu = listMenu(0x18, 0x4B, 0x19, 0);
	CMenu* list = 0;
	i32 i;
	for (i = 0; i < 4; i++)
		menu->AddEntry(Sm2_ExeTextAt(0x800A3D48 + 4 * i));
	menu->AddEntry("");   // room for the last power
	menu->menu_width = 0xA5;   // 0x800183F8
	menu->Zoom(1);

	SOrbit orbit = { 0x1C6, 300, 800, 10 };
	i32 change = 0, titleX = 0;
	Sm2Shell_ResetCamera();
	CSm2Dummy* dummy = new CSm2Dummy("spidey", 50, -32, 0, gSpideyTracks, 0);
	G_MENU_EASE = 0x180;
	while (1)
	{
		i32 vblanks = Sm2Shell_Begin();
		Mess_SetSort(0xFFF);
		if (menu->FinishedZooming())
		{
			Shell_VerySmallFont();
			Mess_SetTextJustify(1);
			Mess_SetRGB(0x45, 0x3C, 0x6B, 0);
			Mess_SetRGBBottom(0x45, 0x3C, 0x6B);
			Mess_DrawText(0x23, 0x55, Sm2_ExeTextAt(EXE_COSTUMES + 12 * costumeInUse()), 0, 0x1000);
			for (i = 0; i < 3; i++)
			{
				i32 power = SM2_PROGRESS->mPowers[i];
				Mess_DrawText(0x23, 0x55 + 0x19 * (i + 1),
					Sm2_ExeTextAt(EXE_POWERS + 4 * (power < SM2_NUM_POWERS ? power : 0)), 0, 0x1000);
			}
			orbitHelp();
		}
		PShell_SmallFont();
		menu->Display();
		if (list)
		{
			Shell_VerySmallFont();
			list->Display();
		}
		if (!change)
			dummy->Render();
		Sm2Shell_Title(titleX, Sm2_ExeTextAt(0x800A3D44));
		Shell_DrawBackground();
		titleX = PShell_MoveTowards(titleX, 0x80);
		if (change && --change == 0)
		{
			Sm2_SetCostume(costumeInUse());
			dummy->ModelLoaded();
		}
		Mess_Update();
		Sm2Shell_Input();
		if (Sm2Shell_Back())
		{
			// The PS1 leaves the screen here also from the list, that
			// loses the way back, so the list closes first.
			SFX_Play(0x23, 0x2000, 0);
			if (!list)
				break;
			delete list;
			list = 0;
		}
		if (list)
		{
			Shell_VerySmallFont();
			list->Update();
			if (Sm2Shell_Picked(list))
			{
				SFX_Play(createPick(menu->mLine, list->mLine, &change) ? 0x1F : 0x1B, 0x2000, 0);
				delete list;
				list = 0;
			}
		}
		else
		{
			PShell_SmallFont();
			i32 old = menu->mLine;
			menu->Update();
			if (menu->mLine > 3)
				menu->SetLine(static_cast<char>(old == 3 ? 0 : 3));
			if (Sm2Shell_Picked(menu))
			{
				SFX_Play(0x1F, 0x2000, 0);
				list = createList(menu->mLine);
			}
		}
		orbitObjects(dummy);
		orbitMove(&orbit);
		Sm2Shell_End(vblanks);
	}
	delete dummy;
	Sm2Shell_CloseMenu(menu);
	Sm2_SetCostume(costumeInUse());
	Sm2_ApplyPowers();
	Init_KillAll();
	PShell_NormalFont();
}

// ------------------------------------------------------------- the pictures

enum EPictureKey { PICTURE_BACK, PICTURE_NEXT, PICTURE_LAST };

// Shows a picture until a button. Left and right only count when pages is 1.
// @Bogus
static i32 showPicture(const char* name, i32 pages)
{
	i32 picture = Sm2_PictureLoad(name);
	i32 result = PICTURE_BACK;
	Pad_ClearTriggers(G_SCONTROL);
	while (picture >= 0)
	{
		i32 vblanks = Sm2Shell_Begin();
		Sm2_PictureDraw(picture, 128);
		if (G_SCENE_RELATED)
			PCGfx_EndScene(1);
		Pad_Update();
		if (pages && PCSHELL_CheckTriggers(TRIG_RIGHT, 1, 1))
		{
			result = PICTURE_NEXT;
			break;
		}
		if (pages && PCSHELL_CheckTriggers(TRIG_LEFT, 1, 1))
		{
			result = PICTURE_LAST;
			break;
		}
		if (PCSHELL_CheckTriggers(TRIG_BACK | TRIG_ACCEPT | TRIG_START | TRIG_CLICK, 1, 1))
			break;
		Sm2Shell_End(vblanks);
	}
	Pad_ClearTriggers(G_SCONTROL);
	Pause(1);
	Sm2Shell_Sync();
	Sm2_PictureFree(&picture);
	return result;
}

struct SPictureGrid
{
	const char* title;
	char* anim;           // the small pictures
	const char* file;     // name with %02d
	i32 first;            // number of the first file
	i32 count, columns, x;
	u32 open;             // a bit for each picture
};
const i32 GRID_Y = 0x32, GRID_W = 0x2D, GRID_H = 0x22, GRID_DX = 0x3A, GRID_DY = 0x28;
const i32 GRID_MOST = 32;

// The icon of a closed picture. The projection moves to the cell, the same
// way Shell_ComicCollection does it.
// @Bogus
static void drawIconAt(CItem* icon, i32 x, i32 y)
{
	matrix4x4* view = reinterpret_cast<matrix4x4*>(0x0056E570);
	matrix4x4* proj = reinterpret_cast<matrix4x4*>(0x0056E6F8);
	matrix4x4* cam = reinterpret_cast<matrix4x4*>(0x0056E778);
	matrix4x4 keptView = *view, keptProj = *proj;
	const u16* port = reinterpret_cast<const u16*>(&G_VIEWPORT);
	f32 aspectX = static_cast<f32>(G_GAME_RESOLUTION_X) / G_XRES;
	f32 aspectY = static_cast<f32>(G_GAME_RESOLUTION_Y) / G_YRES;
	f32 halfW = (port[0] - port[2]) * aspectX * 0.5f, halfH = (port[1] - port[3]) * aspectY * 0.5f;
	f32 hither = port[4], yon = port[5];
	f32 scale = halfW * *reinterpret_cast<f32*>(0x00550064) * 4096.0f / port[6];
	f32 depth = yon / (yon - hither);
	matrix4x4 moved(scale, 0, 0, 0,
		0, scale, 0, 0,
		(x - 233) * aspectX + halfW, (y - 89) * aspectY + halfH, depth, 1,
		0, 0, -depth * hither, 0);
	*view = moved;
	gsub_476A00(proj, cam, view);
	M3d_Render(icon);
	*view = keptView;
	*proj = keptProj;
}

// @Ok
// 0x805EA4F8 and 0x805F0810, the same screen for the comics and the
// portfolio
static void pictureGrid(const SPictureGrid* grid)
{
	CExpandingBox* box = new CExpandingBox(grid->x, GRID_Y, GRID_W, GRID_H, 0, 0, 0x1E, 0xF, 0);
	SAnimFrame* small = Spool_FindAnim(grid->anim, 1);
	i32 size[GRID_MOST], i;
	for (i = 0; i < grid->count; i++)
		size[i] = -0x3C * i;
	CShellPreviewIcon* icon = new CShellPreviewIcon(0, 0, 500);
	icon->mScale.vx = icon->mScale.vy = icon->mScale.vz = 0x400;
	Sm2Shell_ResetCamera();

	i32 cell = 0, repeat = 0, titleX = 0;
	G_MENU_EASE = 0x180;
	while (1)
	{
		i32 vblanks = Sm2Shell_Begin();
		Shell_DrawBackground();
		Sm2Shell_Title(titleX, grid->title);
		M3dMaths_RotMatrixYXZ(&G_MIKE_CAMERA[0].Angles, &G_MIKE_CAMERA[0].Transform);
		TransMatrix(&G_MIKE_CAMERA[0].Transform, &G_MIKE_CAMERA[0].Position);
		M3d_RenderSetup(G_MIKE_CAMERA, &G_VIEWPORT, G_PDOUBLE_BUFFER->OrderingTable);
		if (box)
			box->Display();
		for (i = 0; i < grid->count && !box; i++)
		{
			i32 x = grid->x + GRID_DX * (i % grid->columns), y = GRID_Y + GRID_DY * (i / grid->columns);
			if (i == cell)
				PShell_DrawMenuBox(x, y, GRID_W, GRID_H, 0, 0, 0, 0);
			if (size[i] < 0)
				continue;
			if (((grid->open >> i) & 1) && small)
				Shell_DrawComicHighlightBox(static_cast<i16>(x + 3), static_cast<i16>(y + 1), &small[i], size[i]);
			else
			{
				i32 w = GRID_W * size[i] >> 9, h = GRID_H * size[i] >> 9;
				DCPanel_DrawFlatShadedPoly(-2.0f, x - w + 22, y - h + 17, 2 * w, 2 * h, 5, 5, 15, 4094, 1);
				if (size[i] == 0x100)
					drawIconAt(icon, x, y);
			}
		}
		M3d_RenderCleanup();
		titleX = PShell_MoveTowards(titleX, 0xA0);
		for (i = 0; i < grid->count; i++)
			size[i] = size[i] + 0x3C > 0x100 ? 0x100 : size[i] + 0x3C;
		Sm2Shell_Input();
		if (Sm2Shell_Back())
			break;
		if (box && box->field_30)
		{
			delete box;
			box = 0;
		}
		if (!box)
		{
			i32 old = cell, clicked = 0;
			for (i = 0; i < grid->count; i++)
			{
				i32 x = grid->x + GRID_DX * (i % grid->columns), y = GRID_Y + GRID_DY * (i / grid->columns);
				if (!PCSHELL_IsMouseOver(x, y, x + GRID_W, y + GRID_H))
					continue;
				if (PCSHELL_MouseMoved())
					cell = i;
				if (i == cell && PCSHELL_CheckTriggers(TRIG_CLICK, 1, 1))
					clicked = 1;
			}
			if (PCSHELL_CheckTriggers(TRIG_UP | TRIG_DOWN | TRIG_LEFT | TRIG_RIGHT, 0, 0))
			{
				if (repeat == 0 || (repeat > 5 && !(repeat & 1)))
				{
					i32 column = cell % grid->columns;
					if (PCSHELL_CheckTriggers(TRIG_LEFT, 0, 0) && column)
						cell--;
					if (PCSHELL_CheckTriggers(TRIG_RIGHT, 0, 0) && column != grid->columns - 1)
						cell++;
					if (PCSHELL_CheckTriggers(TRIG_UP, 0, 0) && cell >= grid->columns)
						cell -= grid->columns;
					if (PCSHELL_CheckTriggers(TRIG_DOWN, 0, 0) && cell + grid->columns < grid->count)
						cell += grid->columns;
				}
				repeat++;
			}
			else
				repeat = 0;
			if (cell != old)
				SFX_Play(0x29, 0x3FFF, 0);
			if (clicked || PCSHELL_CheckTriggers(TRIG_ACCEPT | TRIG_START, 1, 1))
			{
				i32 open = (grid->open >> cell) & 1;
				if (!open)
					SFX_Play(0x1B, 0x2000, 0);
				while (open)
				{
					char file[24];
					sprintf(file, grid->file, grid->first + cell);
					SFX_Play(0x1F, 0x2000, 0);
					i32 key, next = cell;
					do
					{
						key = showPicture(file, 1);
						if (key == PICTURE_BACK)
							break;
						next = cell + (key == PICTURE_NEXT ? 1 : -1);
						if (next >= 0 && next < grid->count && ((grid->open >> next) & 1))
							break;
						SFX_Play(0x1B, 0x2000, 0);
					} while (1);
					if (key == PICTURE_BACK)
						break;
					cell = next;
				}
				if (open)
					SFX_Play(0x23, 0x2000, 0);
				Pad_ClearTriggers(G_SCONTROL);
			}
		}
		icon->AI();
		Sm2Shell_End(vblanks);
	}
	SFX_Play(0x23, 0x2000, 0);
	delete box;
	delete icon;
	Pause(1);
	Sm2Shell_Sync();
	Pad_ClearTriggers(G_SCONTROL);
}

// @Ok
// 0x805EA4F8
void Sm2_ComicViewer(void)
{
	static char anim[] = "comics2";   // renamed by sm2_wad.cpp
	SPictureGrid grid = { Sm2_ExeTextAt(0x800A3CF8), anim, "cb%02dpe.rle", 1, 32, 8, 0x20,
		static_cast<u32>(SM2_COMIC_MASK) };
	pictureGrid(&grid);
}

// @Ok
// 0x805F0810
void Sm2_PortfolioViewer(void)
{
	static char anim[] = "portfoli";
	SPictureGrid grid = { Sm2_ExeTextAt(0x800A3D08), anim, "port%02dpe.rle", 0, 24, 6, 0x5A,
		Sm2_GetPortfolio() };
	pictureGrid(&grid);
}

// --------------------------------------------------------- movies and boards

const u32 EXE_MOVIES = 0x805F434C;      // {title, number, boards} x 25
const u32 EXE_HEADLINES = 0x805F4478;   // {title, number, 0} x 13
const i32 NUM_MOVIES = 25, NUM_HEADLINES = 13;

enum { LIST_MOVIES, LIST_HEADLINES, LIST_BOARDS };

// @Bogus
static void showBoards(i32 movie, i32 count)
{
	for (i32 board = 1; ; )
	{
		char file[24];
		sprintf(file, "sb%02d%02dpe.rle", movie, board);
		i32 key = showPicture(file, 1);
		if (key == PICTURE_BACK)
			return;
		board += key == PICTURE_NEXT ? 1 : -1;
		if (board < 1)
			board = count;
		else if (board > count)
			board = 1;
	}
}

// @Ok
// 0x805EB728, 0x805EAD48 and 0x805EBB0C
static void movieList(i32 kind, const char* title)
{
	u32 table = kind == LIST_HEADLINES ? EXE_HEADLINES : EXE_MOVIES;
	i32 count = kind == LIST_HEADLINES ? NUM_HEADLINES : NUM_MOVIES;
	u32 open = kind == LIST_HEADLINES ? Sm2_GetHeadlines() : static_cast<u32>(SM2_MOVIE_MASK);
	i32 rows[25], line = 0;
	while (1)
	{
		PShell_NormalFont();
		CMenu* menu = listMenu(0xBC, 0x49, 0xD, 9);
		i32 n = 0;
		for (i32 i = 0; i < count; i++)
		{
			i32 number = Sm2_ExeWord(table + 12 * i + 4);
			if (number < 0 || !((open >> number) & 1))
				continue;
			if (kind == LIST_BOARDS && !Sm2_ExeWord(table + 12 * i + 8))
				continue;
			menu->AddEntry(Sm2_ExeTextAt(table + 12 * i));
			rows[n++] = i;
		}
		menu->CentreX();
		menu->CentreY();
		menu->SetLine(static_cast<char>(line));
		menu->Zoom(n < 10 ? 1 : 2);
		i32 titleX = 0, picked = -1;
		G_MENU_EASE = 0x180;
		while (1)
		{
			i32 vblanks = Sm2Shell_Begin();
			Shell_DrawBackground();
			Sm2Shell_Title(titleX, title);
			menu->Display();
			titleX = PShell_MoveTowards(titleX, 0x80);
			Sm2Shell_Input();
			menu->Update();
			if (Sm2Shell_Back())
			{
				SFX_Play(0x23, 0x2000, 0);
				break;
			}
			if (Sm2Shell_Picked(menu) && menu->mLine < n)
			{
				SFX_Play(0x1F, 0x2000, 0);
				line = menu->mLine;
				picked = rows[line];
				break;
			}
			Sm2Shell_End(vblanks);
		}
		Sm2Shell_CloseMenu(menu);
		if (picked < 0)
			return;
		i32 number = Sm2_ExeWord(table + 12 * picked + 4);
		if (kind == LIST_BOARDS)
		{
			showBoards(number, Sm2_ExeWord(table + 12 * picked + 8));
			SFX_Play(0x23, 0x2000, 0);
			continue;
		}
		gPlatPlayAnyMovie = 1;
		GameFMV_PlayMovie(static_cast<u8>(kind == LIST_HEADLINES ? SM2_MOVIE_HEADLINE + number : number),
			1, 1, 1.0f);
		gPlatPlayAnyMovie = 0;
		Pad_ClearTriggers(G_SCONTROL);
	}
}

// @Ok
void Sm2_MovieViewer(void)
{
	movieList(LIST_MOVIES, Sm2_ExeTextAt(0x800A3CF4));
}

// @Ok
void Sm2_HeadlineViewer(void)
{
	movieList(LIST_HEADLINES, Sm2_ExeTextAt(0x800A3CFC));
}

// @Ok
void Sm2_StoryboardViewer(void)
{
	movieList(LIST_BOARDS, Sm2_ExeTextAt(0x800A3D00));
}

// ------------------------------------------------------- records and cheats

// @Ok
// 0x805E94BC
void Sm2_ShowRecord(i32 course)
{
	Sm2_RecordsPrepare();
	STrainingMission* mission = Sm2_RecordMission(Sm2_RecordRow(course));
	CRecordBox* box = new CRecordBox(0x75, 0x50, mission);
	G_MENU_EASE = 0x200;
	while (1)
	{
		i32 vblanks = Sm2Shell_Begin();
		Shell_DrawBackground();
		Sm2Shell_Title(0x80, Sm2_ExeTextAt(0x800A3D30));
		Mess_SetRGB(0x60, 0x60, 0x60, 0);
		Mess_SetTextJustify(0);
		Mess_DrawText(0x100, 0x41, mission->field_0, 0, 0x1000);
		box->Display();
		G_MENU_EASE = PShell_MoveTowards(G_MENU_EASE, 0x180);
		Sm2Shell_Input();
		if (Sm2Shell_Back())
			break;
		Sm2Shell_End(vblanks);
	}
	SFX_Play(0x23, 0x2000, 0);
	delete box;
	Pause(1);
	Sm2Shell_Sync();
	Pad_ClearTriggers(G_SCONTROL);
}

// @Ok
i32 Sm2_AllLevelsCheat(void)
{
	return gAllLevels;
}

// @Ok
// 0x8007AC34
void Sm2_Cheat(i32 n)
{
	SSm2Progress* progress = SM2_PROGRESS;
	switch (n)
	{
		case 0:
			// "Debug Mode" shows numbers for the developers on a PS1
			break;
		case 1:
			SM2_COSTUME_MASK = -1;
			progress->mPowerMask = 0xFF;
			SM2_CHARACTER_MASK = -1;
			SM2_MOVIE_MASK = -1;
			SM2_COMIC_MASK = -1;
			Sm2_AddHeadlines(0xFFFF);
			Sm2_AddPortfolio(0xFFFFFF);
			SM2_TRAINING_DONE[0] = SM2_TRAINING_DONE[1] = 0xFF;
			SM2_CAN_CONTINUE = 1;
			SM2_STORYBOARDS = 1;
			progress->mCreateSpider = 1;
			gAllLevels = 1;
			break;
		case 2:
			Sm2_RecordsPrepare();
			Sm2_RecordsCheat();
			break;
		case 3:
			gSm2BigFeet = !gSm2BigFeet;
			break;
		case 4:
			gWhatIf = !gWhatIf;
			break;
		case 5:
			SM2_COSTUME_MASK = -1;
			progress->mPowerMask = 0xFF;
			break;
		case 6:
			SM2_CHARACTER_MASK = -1;
			SM2_COMIC_MASK = -1;
			SM2_MOVIE_MASK = -1;
			Sm2_AddHeadlines(0xFFFF);
			Sm2_AddPortfolio(0xFFFFFF);
			SM2_STORYBOARDS = 1;
			break;
		case 7:
			gAllLevels = 1;
			break;
		case 8:
			SM2_TRAINING_DONE[0] = SM2_TRAINING_DONE[1] = 0xFF;
			break;
		case 9:
			gSm2BigHead = !gSm2BigHead;
			break;
		default:
			break;
	}
	Sm2_SetCostume(costumeInUse());
}
