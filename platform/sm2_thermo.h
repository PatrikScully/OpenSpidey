#pragma once

#include "../src/my_types.h"

class CBody;

// 416: the heat in level e5m2 and its meter (code module "thermo").
CBody* Sm2_CreateThermo(i16* pData, i32 node);

// Draws the meter, called with the other panels.
void Sm2_DisplayThermo(void);

// The heat (PS1 global 0x800C2570). 120 is normal, 2500 the most.
const i32 SM2_TEMPERATURE_NORMAL = 0x78;
const i32 SM2_TEMPERATURE_MAX = 0x9C4;
i32 Sm2_GetTemperature(void);
void Sm2_SetTemperature(i32 value);
