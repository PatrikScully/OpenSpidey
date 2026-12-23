#pragma once

#include "../src/my_types.h"

// Enter Electro's game data and rules that the first game's exe does not
// have. Everything here is only used when PLAT_IS_SM2 is true.
// Addresses in the comments are from the PS1 program SLES-03623.

// Writes the second game's level table over the one from SpideyPC.exe.
void Sm2_ApplyExeData(void);

const i32 SM2_NUM_LEVELS = 24;

// Trig_GetLevelId of the PS1 program (0x8006465C) for a level name.
i32 Sm2_LevelIdFromName(const char* name);

// PShell_MaybeUnlockStuff of the PS1 program (0x8007A1D4).
void Sm2_MaybeUnlockStuff(void);
// Two costumes for a special win. Set by the enemies, read and cleared when
// a level is finished: 0x800C2B14 by the bomb in e2m1 (normal difficulty
// only), 0x800C2B18 by the Lizard in e5m4.
extern i32 gSm2BombBonus;
extern i32 gSm2LizardBonus;

struct SSm2Course
{
	const char* mTitle;
	const char* mLevel;
};

// Menu groups of the training screen (table at 0x800B326C).
enum ESm2CourseGroup
{
	SM2_COURSE_TRAINING,
	SM2_COURSE_CHALLENGE,
	SM2_NUM_COURSE_GROUPS
};
const i32 SM2_COURSES_PER_GROUP = 7;
extern const SSm2Course gSm2Courses[SM2_NUM_COURSE_GROUPS][SM2_COURSES_PER_GROUP];
extern const SSm2Course gSm2LargeCity;

// Prints one line the first time a command or object type without an
// implementation is met.
void Sm2_LogMissingCommand(i32 command);
void Sm2_LogMissingObject(i32 type);
void Sm2_LogMissingModule(const char* name);
