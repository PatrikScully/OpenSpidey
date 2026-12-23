#pragma once

#include "../src/my_types.h"

class CBody;

// The samurai of chapter 6 (code module "samurai").
CBody* Sm2_CreateSamurai(i16* pData, i32 node);

// Type 347: the big samurai machine of the first level of chapter 6. It is
// only a health bar, the level script sends it a signal for every hit.
CBody* Sm2_CreateSamuraiMachine(i16* pData, i32 node);

// Every level start loads the module.
void Sm2_SamuraiModuleLoaded(void);
