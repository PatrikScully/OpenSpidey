#pragma once

#include "../src/my_types.h"

class CBody;
class CSuper;
class CVector;
struct SHitInfo;
struct SHandle;
struct Texture;

// Things all bosses of Enter Electro share.

// The three pictures of a boss health bar: face, the word, hurt face.
// Returns 0 for a type without a bar (0x80072150).
i32 Sm2_BossBarTextures(i32 type, Texture** textures);
// The face, the left end and the rails of the bar.
void Sm2_DrawBossFrame(Texture* face, Texture* end);

// The hurt face shows while this is not 0. Each boss sets it every frame.
void Sm2_SetBossHurt(i32 hurt);
i32 Sm2_BossHurt(void);

// The kinds of hits the PS1 bosses ask for. The player code and the objects
// still send the numbers of the first game.
enum ESm2HitKind
{
	SM2_HIT_WEB = 6,
	SM2_HIT_DOME = 0xF,
	SM2_HIT_THROWN = 0x11,
	SM2_HIT_EXPLOSION = 0x25,
	SM2_HIT_BIG_EXPLOSION = 0x26
};
i32 Sm2_BossHitKind(const SHitInfo* hit);

// The thrown object code knows its targets by type (0x80061DBC).
i32 Sm2_ThrownObjectHits(i32 type);

// Warns the player for some ticks, like trigger command 196 (0x8004ED38).
void Sm2_SpiderSense(i32 ticks);

// Shakes the pad if the player wants that (0x80604658, 0x80522698).
void Sm2_ShakePad(i32 time);

// Place of a hook of a model right now.
void Sm2_HookPosition(CVector* pos, CSuper* body, i32 hook);

// How many strands of web are on a body (entry 7 of the web's vtable), and
// taking the web away again (entry 5).
i32 Sm2_WebAmount(CSuper* body);
void Sm2_BurstWeb(SHandle* web);

// Pictures the bosses add to the panel: called once per frame when the panel
// is drawn, before the clock.
void Sm2_DrawBossPanel(void);
void Sm2_DrawPicture(u32 texture, i32 x, i32 y, f32 depth, u32 bgr);

// The hits of SM2 that the first game does not have or shows in another way
// (0x80052D18). Returns 1 when the hit was handled.
class CPlayer;
i32 Sm2_PlayerHitReaction(CPlayer* player, const SHitInfo* hit);
