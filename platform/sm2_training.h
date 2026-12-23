#pragma once

#include "../src/my_types.h"

// The lessons and challenges of Enter Electro (code module "training" and the
// script variables 0x2500 to 0x2507).

// thugs beaten in this level
#define G_KILL_COUNT (*reinterpret_cast<i32*>(0x0060CFBC))

void Sm2_TrainingInit(void);
void Sm2_TrainingClear(void);
// Once per frame.
void Sm2_TrainingMonitor(void);
void Sm2_TrainingPlayerDied(void);

// Returns 1 when the script variable is one of ours.
i32 Sm2_GetScriptVariable(u16 variable, i16* value);

// Row of the played challenge in the records and its score. -1 for a lesson.
i32 Sm2_TrainingRecordRow(i32* score);
// Title of the end screen. Returns 0 for a lesson, that has no records.
i32 Sm2_TrainingDrawResult(void);
class CMenu;
// The lines of the end menu
void Sm2_TrainingMenu(CMenu* menu);
