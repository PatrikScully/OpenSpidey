#pragma once
#ifndef BOSS_PACE_H
#define BOSS_PACE_H

#include "../src/ob.h"
#include "../src/trig.h"

// The game counts some things in steps and not in time. A PlayStation makes a
// step every 2 blanks in most levels, and so do we. The Mysterio fight was too
// heavy for it: measured there, a step takes 3 blanks. We are faster, so these
// things need the time of the original step in this level.
enum { BOSS_PACE_BLANKS = 3 };

inline bool BossPace_IsSlowLevel(void)
{
	return Trig_GetFirstGameLevelId() == 0x705;	// l7a5, Mysterio
}

// Blanks of this step that count, at most one original step.
inline i32 BossPace_Blanks(const CBody* body)
{
	return body->field_80 < BOSS_PACE_BLANKS ? body->field_80 : BOSS_PACE_BLANKS;
}

// True when an original step ends in this step of the body.
inline bool BossPace_StepEnds(const CBody* body)
{
	u32 now = body->field_7C;
	return now / BOSS_PACE_BLANKS != (now - body->field_80) / BOSS_PACE_BLANKS;
}

#endif
