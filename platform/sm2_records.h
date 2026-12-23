#pragma once

#include "../src/my_types.h"

// The records of Enter Electro in the tables of the first game: seven rows
// for kid mode, seven for the others, one row for each challenge.
const i32 SM2_RECORD_ROWS = 14;

// Fills the tables with the texts and the first scores of the user's program.
// Only the first call does something.
void Sm2_RecordsPrepare(void);
// Row of a challenge (0 to 6) for the mode that is picked.
i32 Sm2_RecordRow(i32 course);
// The scores of the "VV High Scores" cheat
void Sm2_RecordsCheat(void);

struct STrainingMission;
STrainingMission* Sm2_RecordMission(i32 row);
