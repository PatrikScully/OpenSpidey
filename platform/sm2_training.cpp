#include "sm2_training.h"
#include "sm2_game.h"

#include <cstdio>
#include <cstring>

#include "../src/bit.h"
#include "../src/front.h"
#include "../src/l1a3bomb.h"
#include "../src/mess.h"
#include "../src/pshell.h"
#include "../src/spidey.h"
#include "../src/trig.h"
#include "../src/utils.h"

#define G_LEVEL_STATUS (*reinterpret_cast<i32*>(0x0060CFA4))
#define G_KILL_COUNT (*reinterpret_cast<i32*>(0x0060CFBC))

// Trig_GetLevelId: 0x8801 to 0x8807 are tr01 to tr07, 0x8808 to 0x880E are
// wr01 to wr07, 0x8800 is xt01.
enum
{
	LARGE_CITY = 0x8800,
	LESSON_FIRST = 0x8801,
	LESSON_LAST = 0x8807,
	COUNT_THUGS = 0x8808,
	TARGETS = 0x880C,
	COMBAT = 0x880D,
	COURSE_LAST = 0x880E
};

enum { VAR_WON = 0x2502, VAR_LOST = 0x2503 };

const i32 NO_SCORE = -1000;
const i32 MAX_THUGS = 900;

static i32 gLevel;
static i32 gPlayerDied;
static i32 gFinish;
static i32 gLastAttack;
static i32 gScore;
static i32 gFullWebbing;

// @Ok
static void clock(i32 direction, i32 start)
{
	gBombRelated = static_cast<u32>(direction);
	gBombAIRelated = start;
	gBombDieRelatedOne = 1;
	gBombDieRelatedTwo = 1;
	gBombDieTimerRelated = G_TIMER_RELATED;
}

// @Ok
// 0x80700000
void Sm2_TrainingInit(void)
{
	gLevel = Trig_GetLevelId();
	gPlayerDied = 0;
	gFinish = 0;
	gLastAttack = 0;
	gScore = 0;
	G_KILL_COUNT = 0;
	gFullWebbing = 0;
	gBombRelated = 0x1000;
	switch (gLevel)
	{
		case 0x8801:
			clock(0x1000, 0x1C20);
			break;
		case 0x8802: case 0x8803: case 0x8804: case 0x8805: case 0x8806:
			gFullWebbing = 1;
			break;
		case 0x8809: case 0x880A: case 0x880B: case COMBAT:
			clock(-0x1000, 10);
			gFullWebbing = 1;
			break;
		case TARGETS:
			clock(0x1000, G_DIFFICULTY_LEVEL ? 0x12FC : 0x18D8);
			gFullWebbing = 1;
			break;
		case COURSE_LAST:
			clock(-0x1000, 10);
			break;
		default:
			break;
	}
}

// @Ok
// 0x80700214
void Sm2_TrainingClear(void)
{
	gBombRelated = 0x1000;
	gBombDieRelatedOne = 0;
	gBombDieRelatedTwo = 0;
	gBombDieTimerRelated = G_TIMER_RELATED;
	gFinish = 0;
	gFullWebbing = 0;
}

// @Ok
void Sm2_TrainingPlayerDied(void)
{
	gPlayerDied = 1;
}

// @Ok
static void endScreen(void)
{
	gBombDieRelatedOne = 0;
	gBombDieRelatedTwo = 0;
	gBombDieTimerRelated = G_TIMER_RELATED;
	gFinish = 0;
	gPlayerDied = 0;
	PShell_EndTrainingInit();
}

// @NotOk
// 0x80700278. The PS1 code also marks the finished lesson in the menu.
void Sm2_TrainingMonitor(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	i32 dead = gPlayerDied || (player && player->mHealth <= 0);
	if (player && gFullWebbing)
		player->mWebbing = 0x1000;

	// which way the player pulls with his web
	if (player && player->field_E1C == 0x20000)
	{
		if (player->field_544 == 1 || player->field_544 == 2)
			gLastAttack = player->field_544;
		else if (player->field_544 == 0)
			gLastAttack = player->mAnim == 0x94 ? 3 : 4;
	}
	// one spare cartridge is enough where the thugs are counted
	if (player && (gLevel == LESSON_FIRST || gLevel == COUNT_THUGS) && player->field_5D8 > 1)
		player->field_5D8 = 1;

	if (gLevel == LARGE_CITY)
	{
		if (dead || gFinish == VAR_LOST)
			G_LEVEL_STATUS = 8;
		else if (gFinish == VAR_WON)
			G_LEVEL_STATUS = 10;
		return;
	}
	if (gLevel >= LESSON_FIRST && gLevel <= LESSON_LAST)
	{
		if (gFinish == VAR_WON)
			G_LEVEL_STATUS = 10;
		else if (gFinish == VAR_LOST || (dead && gLevel == LESSON_FIRST))
			endScreen();
		return;
	}
	if (gLevel < COUNT_THUGS || gLevel > COURSE_LAST)
		return;

	if (gLevel == COUNT_THUGS || gLevel == TARGETS)
	{
		char text[32];
		if (gLevel == COUNT_THUGS)
			sprintf(text, "Thugs defeated: %03d", G_KILL_COUNT);
		else
			sprintf(text, "Total points: %s%03d", gScore < 0 ? "-" : "",
					gScore < 0 ? -gScore : gScore);
		Mess_SetScale(0x100);
		Mess_SetTextJustify(0);
		Mess_DrawText(256, 236, text, 0, 0x1000);
	}
	if (gLevel == COUNT_THUGS)
	{
		if (dead || G_KILL_COUNT >= MAX_THUGS)
		{
			gScore = G_KILL_COUNT;
			endScreen();
		}
	}
	else if (gFinish == VAR_WON)
	{
		if (gLevel != TARGETS)
			gScore = gBombAIRelated;
		endScreen();
	}
	else if (gFinish == VAR_LOST || (dead && gLevel == COMBAT))
	{
		gScore = NO_SCORE;
		endScreen();
	}
}

// @NotOk
// The new cases of CBaddy::GetVariable (0x80044F30).
i32 Sm2_GetScriptVariable(u16 variable, i16* value)
{
	*value = 0;
	switch (variable)
	{
		case 0x2500:
			*value = G_DIFFICULTY_LEVEL ? 2 : 0;
			return 1;
		case 0x2501:   // 1 while there is time left
			if (static_cast<i32>(gBombRelated) < 0)
				*value = static_cast<u32>(gBombAIRelated) <= 0x34B83;
			else
				*value = gBombAIRelated != 0;
			return 1;
		case VAR_WON:
		case VAR_LOST:
			gFinish = variable;
			return 1;
		case 0x2504:
			*value = static_cast<i16>(gLastAttack);
			return 1;
		case 0x2505:   // stops the clock, a point for every second left
			gBombDieRelatedTwo = 0;
			gBombDieTimerRelated = G_TIMER_RELATED;
			gScore += gBombAIRelated / 60;
			return 1;
		case 0x2506:
			gScore -= 5;
			*value = static_cast<i16>(gScore);
			return 1;
		case 0x2507:
			gScore += 5;
			*value = static_cast<i16>(gScore);
			return 1;
		default:
			return 0;
	}
}

// @Bogus
void Sm2_TrainingDrawResult(void)
{
	i32 challenge = gLevel - COUNT_THUGS;
	const char* title = "training";
	for (i32 g = 0; g < SM2_NUM_COURSE_GROUPS; g++)
		for (i32 i = 0; i < SM2_COURSES_PER_GROUP; i++)
			if (Sm2_LevelIdFromName(gSm2Courses[g][i].mLevel) == gLevel)
				title = gSm2Courses[g][i].mTitle;
	Mess_DrawText(256, 29, title, 0, 0x1000);
	if (challenge < 0)
		return;
	char text[32];
	if (gScore == NO_SCORE)
		strcpy(text, "failed");
	else if (gLevel == COUNT_THUGS || gLevel == TARGETS)
		sprintf(text, "score: %d", gScore);
	else
		sprintf(text, "time: %d:%02d.%02d", gScore / 3600, gScore / 60 % 60, gScore % 60 * 100 / 60);
	Mess_DrawText(256, 120, text, 0, 0x1000);
}
