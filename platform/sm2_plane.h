#pragma once

#include "../src/my_types.h"

class CBody;

// The cargo plane of E2M3 with its two engines and the tail (type 333, code
// module "plane").
CBody* Sm2_CreatePlane(i16* pData, i32 node);
