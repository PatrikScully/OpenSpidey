#pragma once

#include "../src/my_types.h"

class CBody;
class CVector;

// The bomb with four locks and the keys for it, level E2M1 (code module
// "e2m1bomb"). Type 426 is the bomb, 427 a key.
CBody* Sm2_CreateBomb(i16* pData, i32 node);
CBody* Sm2_CreateKey(i16* pData, i32 node);

// A thug drops his key. node is the node of the thug: the key sends its pulse
// and gets its signal.
void Sm2_DropKey(const CVector* pos, i32 colour, i32 node);

// The keys the player has, next to the clock.
void Sm2_DrawKeys(void);
