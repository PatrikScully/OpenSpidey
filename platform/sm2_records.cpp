// The records of the challenges. Addresses are the ones of the PS1 program.
#include "sm2_records.h"
#include "sm2_exe.h"
#include "sm2_game.h"
#include "sm2_save.h"
#include "../src/shell.h"
#include <cstring>

extern SRecords gGlobalRecords;
extern SRecordRelated gChallenges[NUM_CHALLS];

const u32 EXE_RECORDS = 0x800B2FA4;      // name of the player, then 14 x 5
const u32 EXE_CHEAT_RECORDS = 0x800B3108;
const u32 EXE_CHALLENGES = 0x800B326C + 8 * 8;
const u32 RECORDS_SIZE = 3 + SM2_RECORD_ROWS * NUM_RECORDS_PER_CHALL * 5;
enum { UNITS_TIME, UNITS_THUGS, UNITS_ITEMS, UNITS_POINTS };

// @Ok
STrainingMission* Sm2_RecordMission(i32 row)
{
	return &reinterpret_cast<STrainingMission*>(gChallenges)[row];
}

// @Ok
i32 Sm2_RecordRow(i32 course)
{
	return (SM2_TRAINING_KID ? 0 : 7) + course;
}

// The PS1 counts time in 1/50 seconds, this version in 1/60.
// @Ok
static void copyRecords(u32 address)
{
	const u8* data = Sm2_ExeData(address, RECORDS_SIZE);
	if (!data)
		return;
	u8* out = reinterpret_cast<u8*>(&gGlobalRecords);
	memset(out, 0, sizeof(gGlobalRecords));
	memcpy(out, data, RECORDS_SIZE);
	for (i32 i = 0; i < SM2_RECORD_ROWS * NUM_RECORDS_PER_CHALL; i++)
	{
		SScore* score = &gGlobalRecords.mScores[i];
		if (Sm2_RecordMission(i / NUM_RECORDS_PER_CHALL)->mScoreUnits != UNITS_TIME)
			continue;
		i32 time = (score->field_3 | (score->field_4 << 8)) * 6 / 5;
		score->field_3 = static_cast<u8>(time);
		score->field_4 = static_cast<u8>(time >> 8);
	}
}

// @Ok
void Sm2_RecordsPrepare(void)
{
	static i32 done;
	if (done || !Sm2_ExeReady())
		return;
	done = 1;
	static char none[] = "";
	for (i32 i = 0; i < NUM_CHALLS; i++)
	{
		STrainingMission* row = Sm2_RecordMission(i);
		memset(row, 0, sizeof(*row));
		row->field_0 = none;
		row->mLevelId = -1;
		row->mAreaId = -1;
		if (i >= SM2_RECORD_ROWS)
			continue;
		i32 course = i % 7;
		row->field_0 = const_cast<char*>(Sm2_ExeTextAt(EXE_CHALLENGES + 8 * course));
		row->mLevelId = static_cast<i16>(0x8808 + course);
		row->mScoreUnits = course == 0 ? UNITS_THUGS : course == 4 ? UNITS_POINTS : UNITS_TIME;
		row->mHigherIsBetter = row->mScoreUnits != UNITS_TIME;
	}
	// the title of the column, "Kills" in the first game
	*reinterpret_cast<char**>(0x0054B8D4) = const_cast<char*>(Sm2_ExeTextAt(0x800A3BB0));
	copyRecords(EXE_RECORDS);
}

// @Ok
void Sm2_RecordsCheat(void)
{
	copyRecords(EXE_CHEAT_RECORDS);
}
