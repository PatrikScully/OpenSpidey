#pragma once

#include "../src/my_types.h"

class CBody;

// 421: a laser that searches for the player and follows him (0x8001B998).
CBody* Sm2_CreateSearchLaser(i32 node);

// 507: electric arcs between two rings (0x80014CB4).
CBody* Sm2_CreateArc(i16* pData, i32 node);

// Set while a laser of type 421 is on the player, and by a scout that saw him.
// Drones and turrets then see three times as far (PS1 global 0x800C1AE4).
i32 Sm2_GetLaserOnPlayer(void);
void Sm2_SetLaserOnPlayer(i32 on);
