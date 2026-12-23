#pragma once

#include "../src/my_types.h"

class CBody;

// Type 338, code module "lizard": the Lizard of e5m4. The first node of a
// level with links to nothing only loads his model.
CBody* Sm2_CreateLizard(i16* pData, i32 node);

// Null when he is not in this level
CBody* Sm2_FindLizard(void);
// Normal hits do nearly nothing now, only the antidote helps.
i32 Sm2_LizardIsShielded(void);

// How much darker the bar of his armour is right now, it pulses.
i32 Sm2_LizardGlow(void);
