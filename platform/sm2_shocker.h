#pragma once

#include "../src/my_types.h"

class CBody;

// Shocker, the boss of E1M4 (type 331, code module "shocker").
CBody* Sm2_CreateShocker(i16* pData, i32 node);

// The bar at the bottom of the screen that shows how far the fire is. Called
// when the panel is drawn.
void Sm2_DrawShockerGauge(void);
