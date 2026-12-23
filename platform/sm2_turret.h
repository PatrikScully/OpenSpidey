#pragma once

#include "../src/my_types.h"

class CBody;

// Gun turrets of Enter Electro (code module "turret"). Types 325 and 351 are
// laser turrets, 332 is the machine gun.
CBody* Sm2_CreateTurret(i16* pData, i32 node, i32 type);
