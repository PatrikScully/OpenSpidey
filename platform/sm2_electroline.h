#pragma once

#include "../src/my_types.h"

// The bolts of Enter Electro (types 409 and 425). They stop at the player,
// throw sparks there and can have a life time.

// 409: a chain of nodes with a bolt over every link (0x80014AAC).
void Sm2_CreateElectroLines(i32 node);

// 425: one short bolt from the node to the player (0x800149D0).
void Sm2_CreateBoltToPlayer(i32 node);
