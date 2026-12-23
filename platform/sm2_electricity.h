#pragma once

#include "../src/my_types.h"

class CBit;
class CBody;
class CPlayer;
class CVector;
class CWibbly;
class CManipOb;
class CGlow;
class CTrapWebEffect;
struct SLight;

// Small things the enemies of chapter 6 share: their arcs, lights, voices and
// electric hits.

// CWibbly (0x80039E24). The PS1 constructor has one more argument than the PC
// one: trail keeps the picture of the last two frames visible.
CWibbly* Sm2_NewArc(u8 r, u8 g, u8 b, i32 segments, i32 width, i32 swingA, i32 swingB,
		i32 waveA, i32 speedA, i32 waveB, i32 speedB, i32 trail);

// Ends an arc or another bit in the next frame and forgets it.
void Sm2_EndArc(CWibbly** arc);

// Moves the ends without the new swing directions (0x8003A1C8).
void Sm2_SetArcEnds(CWibbly* arc, const CVector* from, const CVector* to);
void Sm2_RemoveArcCore(CWibbly* arc);

// Light of a model: directions, colours, back colour as in the PS1 modules.
void Sm2_SetLight(SLight* light, const i16* directions, const i16* colours,
		i32 r, i32 g, i32 b);

// A voice line, only when no other line is playing.
void Sm2_Say(i32 group, i32 track, CVector* pos);
i32 Sm2_IsVoicePlaying(void);

// Hits the player. The push goes away from the given place. The PS1 modules
// leave the direction of an electric hit unset.
void Sm2_HitPlayerFrom(const CVector* from, i32 flags, i32 kind, i32 damage);

// The first body in the way that a flying kick can hit (0x80045C0C).
i32 Sm2_FlyingKickHits(i32 type);

// 1 while the hit reaction of the player runs.
i32 Sm2_IsPlayerKnockedBack(void);

// Pushes the player away from a place and lets him fall over (0x80480DBC).
void Sm2_ThrowPlayerBack(CVector* from, i32 discAnim);

// Takes some strands off a web, all of them ends it (0x80027990).
void Sm2_DropWebStrands(CTrapWebEffect* web, i32 count);

// Something an enemy leaves behind that the player can pick up (0x80060D20).
// pulseList is the list of node checksums in the level data, the pick up
// sends them.
void Sm2_DropItem(const CVector* pos, i32 node, u32 model, u32 item, const i32* pulseList);

// 1 when a wall is in the way, 2 for another enemy, 0 for a free path
// (0x80541220).
i32 Sm2_PathBlocked(CBody* self, const CVector* from, const CVector* to);

// First wall between two places. 0 when there is none.
i32 Sm2_LineToWall(const CVector* from, const CVector* to, CVector* hit);
