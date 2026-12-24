#pragma once

// The road of the bridge in e1m2. Call it while the platform objects are drawn.
void Sm2_DrawBridgeRoad(void);

// Lets a line of the game hit the road. Call it before the level is tested.
struct SLineInfo;
void Sm2_BridgeLine(SLineInfo* line);
