#pragma once

#include "../src/my_types.h"

class CBody;

// The figures that talk to the player in the first level and in the lessons
// (code module "xmen"): 348 Beast, 349 Rogue, 350 Professor X.
CBody* Sm2_CreateXMan(i32 type, i16* pData, i32 node);
