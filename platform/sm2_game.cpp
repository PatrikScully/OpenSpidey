#include "sm2_game.h"
#include "sm2_training.h"
#include "sm2_samurai.h"
#include "game_id.h"
#include "sm2_exe.h"
#include "sm2_movie.h"
#include "sm2_save.h"
#include "sm2_shell.h"

#include <cstdio>
#include <cstring>

#include "../src/front.h"
#include "../src/shell.h"
#include "../src/trig.h"
#include "../src/utils.h"

struct SSm2Level
{
	const char* mDisplayName;
	const char* mName;
	i32 field_8;
	i32 field_C;
	i32 field_10;
};

// 0x800A3838, same record layout as the first game. field_8 bit 1 = offer to
// save after the level, field_C = character viewer bits the level unlocks.
static const SSm2Level gSm2Levels[SM2_NUM_LEVELS] =
{
	{ "Enter the Web-Head", "e1m0_t", 1, 0x2, 1 },
	{ "Burglary Interrupted", "e1m1_t", 1, 0, 1 },
	{ "Rooftops by Night", "e1m2_t", 1, 0x4, 1 },
	{ "Warehouse 66", "e1m3_t", 1, 0, 1 },
	{ "Spidey vs. Shocker", "e1m4_t", 1, 0x8, 1 },
	{ "Smoke Screen", "e2m1_t", 3, 0x10, 0 },
	{ "Hangar 18", "e2m2_t", 1, 0, 1 },
	{ "Crash Flight!", "e2m3_t", 1, 0, 1 },
	{ "To Catch a Thief", "e3m0_t", 3, 0, 1 },
	{ "In Darkest Night", "e3m1_t", 1, 0x20, 1 },
	{ "Heart of Darkness", "e3m2_t", 1, 0, 1 },
	{ "Catch That Train!", "e3m3_t", 1, 0x40, 1 },
	{ "Gangland", "e4m1_t", 3, 0x80, 0 },
	{ "Spidey vs. Hammerhead", "e4m2_t", 1, 0x10100, 1 },
	{ "Spidey in the Machine", "e5m1_t", 3, 0xA00, 1 },
	{ "Mission: Spidey", "e5m2_t", 1, 0x400, 1 },
	{ "Downward Spiral", "e5m3_t", 1, 0, 1 },
	{ "Spidey vs. Lizard", "e5m4_t", 1, 0x1000, 1 },
	{ "Aces High", "e5m5_t", 3, 0, 1 },
	{ "Spidey vs. Sandman Again", "e5m6_t", 1, 0, 1 },
	{ "Konichi-wa Spider-San", "e6m1_t", 3, 0x2000, 0 },
	{ "Rock of Ages", "e6m2_t", 1, 0, 1 },
	{ "Spidey vs. Electro", "e6m3_t", 1, 0x4000, 1 },
	{ "Top of the World", "e6m4_t", 3, 0x8000, 1 },
};

// 0x800B3274 and 0x800B32AC, in the menu order of 0x805F4A18 (shell module)
const SSm2Course gSm2Courses[SM2_NUM_COURSE_GROUPS][SM2_COURSES_PER_GROUP] =
{
	{
		{ "web swinging", "tr02_t" },
		{ "web yank", "tr06_t" },
		{ "l1 targeting", "tr04_t" },
		{ "l2 targeting", "tr05_t" },
		{ "zip line", "tr03_t" },
		{ "stealth", "tr07_t" },
		{ "attack", "tr01_t" },
	},
	{
		{ "web swinging", "wr02_t" },
		{ "web yank", "wr06_t" },
		{ "l1 targeting", "wr04_t" },
		{ "l2 targeting", "wr05_t" },
		{ "zip line", "wr03_t" },
		{ "stealth", "wr07_t" },
		{ "attack", "wr01_t" },
	},
};

// 0x800B326C
const SSm2Course gSm2LargeCity = { "large city", "xt01_t" };

// @Ok
void Sm2_ApplyExeData(void)
{
	// the first game's table has 34 records and an empty one. The last
	// slots of Levels are other data, leave them alone.
	const i32 numOld = 34;
	static char empty[] = "";
	for (i32 i = 0; i < numOld; i++)
	{
		u8* record = reinterpret_cast<u8*>(&Levels[i]);
		memset(record, 0, sizeof(SLevel));
		Levels[i].mDisplayName = empty;
		Levels[i].mName = empty;
		if (i >= SM2_NUM_LEVELS)
			continue;
		const SSm2Level* level = &gSm2Levels[i];
		Levels[i].mDisplayName = const_cast<char*>(level->mDisplayName);
		Levels[i].mName = const_cast<char*>(level->mName);
		memcpy(record + 0x8, &level->field_8, sizeof(i32));
		memcpy(record + 0xC, &level->field_C, sizeof(i32));
		memcpy(record + 0x10, &level->field_10, sizeof(i32));
	}
}

// @Ok
i32 Sm2_LevelIdFromName(const char* name)
{
	switch (name[0])
	{
		case 'c':
		case 'C':
			return 0xFFFE;
		case 'd':
		case 'D':
			return (name[3] - '0') | 0x9900;
		case 'e':
		case 'E':
			return ((name[1] - '0') << 8) | (name[3] - '0');
		case 't':
		case 'T':
			return (name[3] - '0') | 0x8800;
		case 'w':
		case 'W':
			// challenge courses follow the 7 training courses
			return (name[3] - '0' + 7) | 0x8800;
		case 'x':
		case 'X':
			return 0x8800;
		default:
			return 0xFFFF;
	}
}

// @Bogus
static i32 sm2IsDone(const char* name)
{
	i32 index = Front_GetLevelIndex(const_cast<char*>(name));
	return index != -1 && G_SAVE_GAME.field_56[index] != 0;
}

i32 gSm2BombBonus;
i32 gSm2LizardBonus;

// @Ok
// 0x8007A1D4. The bits of the costumes, of the powers for create a spider and
// of the pictures in the portfolio.
void Sm2_MaybeUnlockStuff(void)
{
	SSm2Progress* progress = SM2_PROGRESS;
	i32 allDone = 1;
	i32 allTwice = 1;
	i32 i;
	for (i = 0; i < SM2_NUM_LEVELS; i++)
	{
		if (G_SAVE_GAME.field_56[i] == 0)
			allDone = 0;
		if (G_SAVE_GAME.field_56[i] < 2)
			allTwice = 0;
	}

	i32 difficulty = G_SAVE_GAME.mDifficulty;
	i32 oldCostumes = SM2_COSTUME_MASK, costumes = 0, powers = 0;
	if (allDone && difficulty >= 0 && difficulty < 4)
	{
		static const i32 byDifficulty[4][2] =
			{ { 0x40, 0x20 }, { 0x200, 4 }, { 0x80, 0xC }, { 0x2, 0x2A } };
		costumes |= byDifficulty[difficulty][0];
		powers |= byDifficulty[difficulty][1];
	}

	// six boss fights, one picture of each for every difficulty
	static const char* const bosses[6] = { "e1m4_t", "e4m2_t", "e5m4_t", "e5m6_t", "e6m3_t", "e6m4_t" };
	u32 oldPictures = Sm2_GetPortfolio();
	for (i = 0; i < 6; i++)
		if (sm2IsDone(bosses[i]) && difficulty >= 0 && difficulty < 4)
			Sm2_AddPortfolio(1 << (6 * difficulty + i));

	if (Trig_GetLevelId() == 0x8808 && *reinterpret_cast<i32*>(0x0060CFBC) > 74)
	{
		// 75 thugs in the attack challenge
		costumes |= 0x4;
		powers |= 0x38;
	}
	if (SM2_COMIC_MASK == -1)
	{
		costumes |= 0x8;
		powers |= 1;
	}
	if (sm2IsDone("e2m1_t") && gSm2BombBonus)
	{
		gSm2BombBonus = 0;
		costumes |= 0x100;
	}
	if (sm2IsDone("e5m4_t") && gSm2LizardBonus)
	{
		gSm2LizardBonus = 0;
		costumes |= 0x10;
		powers |= 8;
	}
	if (sm2IsDone("e5m6_t") && difficulty == 3)
	{
		costumes |= 0x20;
		powers |= 0x10;
	}
	if (sm2IsDone("e6m3_t"))
		costumes |= 0x40000;
	if (allTwice && (difficulty == 2 || difficulty == 3))
	{
		costumes |= 0x3FC00;
		powers |= 0x4F;
	}
	SM2_COSTUME_MASK |= costumes;
	progress->mPowerMask |= static_cast<u8>(powers);

	// the newspaper pages that were shown since the last time
	Sm2_AddHeadlines(gSm2HeadlinesSeen);
	gSm2HeadlinesSeen = 0;

	if (!Sm2_ExeReady())
		return;
	if (Sm2_GetPortfolio() != oldPictures)
		Sm2_ShowMessage(Sm2_ExeTextAt(0x800A3D80));
	i32 now = SM2_COSTUME_MASK;
	if (now != oldCostumes && (now & oldCostumes) != 0x40000)
		Sm2_ShowMessage(Sm2_ExeTextAt(0x800A3D84));
}

// @Bogus
static void sm2LogOnce(u8* seen, i32 id, i32 max, const char* what)
{
	if (id < 0 || id >= max || seen[id])
		return;
	seen[id] = 1;
	fprintf(stderr, "SM2: %s %d is not implemented (level %s)\n", what, id,
			G_SAVE_GAME.field_4);
}

// @Bogus
void Sm2_LogMissingCommand(i32 command)
{
	static u8 seen[0x4800];
	sm2LogOnce(seen, command, 0x4800, "script command");
}

// @Bogus
void Sm2_LogMissingObject(i32 type)
{
	static u8 seen[1024];
	sm2LogOnce(seen, type, 1024, "object type");
}

// @Bogus
void Sm2_LogMissingModule(const char* name)
{
	// these are built in, see platform/sm2_<name>.cpp
	static const char* const builtIn[] = { "xmen", "credits", "shocker", "e2m1bomb", "plane",
			"e3m0hud", "srchlght", "sandman", "hamhead", "sentry", "terminal", "thermo", "lizard", "sandman2",
			"waterpmp", "smoke", "specweb", "electro", "selectro" };
	for (u32 i = 0; i < sizeof(builtIn) / sizeof(builtIn[0]); i++)
		if (!strcmp(name, builtIn[i]))
			return;
	if (!strcmp(name, "samurai"))
	{
		Sm2_SamuraiModuleLoaded();
		return;
	}
	fprintf(stderr, "SM2: code module %s is not implemented (level %s)\n", name,
			G_SAVE_GAME.field_4);
}
