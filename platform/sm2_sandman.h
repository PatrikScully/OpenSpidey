#pragma once

#include "../src/my_types.h"

class CBody;
class CCamera;

// Sandman on the trains and his walls of sand (module sandman).

CBody* Sm2_CreateSandman(i16* pData, i32 node);
// type 429, stops the player, or 430, the part that shows
CBody* Sm2_CreateSandWall(i32 type, i32 node);

// Camera mode 0x12, looks at the player from beside the trains.
void Sm2_CameraSandman(CCamera* camera);

// The bar with the place of the train, and the health of a wall.
void Sm2_DrawSandmanPanel(void);
