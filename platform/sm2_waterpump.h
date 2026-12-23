#pragma once

#include "../src/my_types.h"

class CBody;

// Type 341, code module "waterpmp": the water tank of the second Sandman
// fight. Every pulse starts to fill or to empty it.
CBody* Sm2_CreateWaterPump(i16* pData, i32 node);

// The gauge at the right side of the screen.
void Sm2_DrawWaterPump(void);
