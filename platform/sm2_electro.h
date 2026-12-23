#pragma once

#include "../src/my_types.h"

class CBody;

// Electro, the boss of the third level of chapter 6 (code module "electro").
CBody* Sm2_CreateElectro(i16* pData, i32 node);

// Type 424: a lightning strike from Electro to the node.
void Sm2_CreateElectroStrike(i32 node);
