#pragma once

#include "../src/my_types.h"

class CBody;

// The signal strength bar of e3m0 (code module "e3m0hud"), type 352.
CBody* Sm2_CreateE3M0Hud(i16* pData, i32 node);
void Sm2_DrawSignalBar(void);
