#pragma once

#include "../src/my_types.h"

class CBody;
class CKnottedWeb;
class CPlayer;
class CSVector;
class CSuper;
class CTrapWebEffect;
class CVector;

// Code module "specweb" of Enter Electro: the taser and the ice web, and the
// antidote shots of the Lizard fight.

// The kind of web in the cartridge (CPlayer::field_5E8).
enum ESm2Web
{
	SM2_WEB_PLAIN = 0,
	SM2_WEB_FIRE = 1,
	SM2_WEB_TASER = 2,
	SM2_WEB_ICE = 3
};

// The kinds of hits of the new webs, as the PS1 enemies know them. The PS1
// number of the antidote is 0x16, which the domes of the first game use, so
// it has a number of our own.
enum ESm2WebHit
{
	SM2_HIT_TASER_DOME = 0x20,
	SM2_HIT_ICE_DOME = 0x21,
	SM2_HIT_TASER = 0x22,
	SM2_HIT_ICE = 0x23,
	SM2_HIT_ANTIDOTE = 0x76
};

// 1 for a web only this module knows, never in the first game
i32 Sm2_IsSpecWeb(i32 type);

// A single shot from the hand (user functions 3 and 6).
void Sm2_ShootSpecWeb(i32 type, const CVector* from, const CSVector* aim, i32 damage);

// Sparks or ice for one point of a web, hand or dome (4 and 7).
void Sm2_SpecWebSparkle(i32 type, const CVector* pos);

// The look of a line of web: call it once when the line is made.
void Sm2_SpecWebLine(CKnottedWeb* web, i32 type);

// The web around an enemy (5 and 8). Slot 0 is a trap, 1 a yank.
CTrapWebEffect* Sm2_MakeSpecTrap(CSuper* body, i32 slot, i32 type);
void Sm2_SpecTrapStrand(CTrapWebEffect* trap);
void Sm2_SpecTrapBurst(CTrapWebEffect* trap);

// Hands of the player while his punches are doubled (end of 0x80045C0C).
void Sm2_SpecWebHands(CPlayer* player, const CVector* left, const CVector* right);
u32 Sm2_SpecWebFistColour(i32 type, u32 colour);
// Colours of the two rings of a punch (0x8005CDC0), 0 for the old colours
i32 Sm2_SpecWebImpact(i32 type, i32 strength, u8* inner, u8* outer);

// Power ups 19 to 21. Returns 0 if the player cannot take it now.
i32 Sm2_TakeSpecWeb(CPlayer* player, i32 type, i32 amount);

// Antidote shots left (PS1 player +0x61C).
i32 Sm2_AntidoteCount(void);
void Sm2_ResetAntidote(void);
// One frame of the shot animation while there are any
void Sm2_AntidoteShot(CPlayer* player);

// Flicks the switch a shot flew into.
void Sm2_FlickFromWeb(void* item, const u32* face);

// The hum of the taser dome.
void Sm2_TaserDomeSound(i32 on);

// Moving textures of the domes and rings (0x800316D8). ring is the web type
// of the ring that is alive. Returns 0 when that is work for the old code.
i32 Sm2_AnimateSpecWeb(i32 ring);
