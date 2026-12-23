#pragma once

#include "../src/my_types.h"

class CBody;

// The robots of Enter Electro (code module "sentry"): 339 the flying drone,
// 345 the scout that calls the others, 344 the rolling drone with rockets, and
// 412, a machine that blows up and sends its pulse.
CBody* Sm2_CreateDrone(i16* pData, i32 node, i32 type);
CBody* Sm2_CreateRollingDrone(i16* pData, i32 node);
CBody* Sm2_CreateSentryItem(i16* pData, i32 node);
