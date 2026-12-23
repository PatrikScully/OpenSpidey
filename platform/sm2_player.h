#pragma once

#include "../src/my_types.h"
#include "../src/mem.h"
#include "../src/vector.h"

class CPlayer;
class CBody;
class CSuper;

// What the player of Enter Electro has on top of the first game's CPlayer.
// The numbers in the comments are the PS1 offsets in CPlayer.
struct SSm2Player
{
	i32 mLevel;            // 0x10A0 Trig_GetLevelId
	SHandle mTarget;       // 0x58C the object that is locked with the target key
	i32 mTargetList;       // 0x594 0 baddies, 1 switches, 2 objects
	i32 mTargetSwitch;     // the target is a switch
	u32 mTargetDistance;   // 0x598
	i32 mWebReach;         // 0x564 for the swing web
	i32 mDartShots;        // 0x61C taser darts, 0 to 3
	i32 mJumpVelocity;     // 0x1014
	i32 mThrowSpeed;       // 0xFE4
	i32 mAirShotWait;      // 0x1098 frames until the next web shot in the air
	i32 mTurnWait;         // 0x1084 frames the stick was held straight back
	i32 mCameraTicks;      // 0xF98 time to go behind the player
	i32 mCameraDivisor;    // 0xF9C
	i32 mChargeTicks;      // 0x4FC the electric suit
	i32 mChargeLevel;      // 0x500
	i32 mChargeOn;         // 0x504 command 240
	i32 mChargeColour[3];  // 0x508 command 242
	u32 mFootprint;        // 0x330 command 241, a texture
	i32 mDeathValue;       // 0xF80 command 306
	i32 mHasThirdSwing;    // the third point of the list at 0xECC
	CVector mThirdSwing;
};
extern SSm2Player gSm2Player;

// Costume powers, the numbers in the PS1 costume tables (0x805EC118).
enum ESm2PlayerPower
{
	SM2_PLAYER_STEALTH = 1,
	SM2_PLAYER_INVULNERABLE,
	SM2_PLAYER_WEBBING,
	SM2_PLAYER_STRENGTH,
	SM2_PLAYER_JUMP,
	SM2_PLAYER_SWING,
	SM2_PLAYER_TWO_CARTRIDGES
};
i32 Sm2_PlayerHasPower(i32 power);

// The end of the CPlayer constructor (0x8004F69C).
void Sm2_PlayerInit(CPlayer* player);
// The target key: T, the middle mouse button or a click on a stick. The PC game
// has no button for L2 of the PS1.
i32 Sm2_TargetKeyDown(void);
// Once per frame from the player AI.
void Sm2_PlayerTargetLock(CPlayer* player);
void Sm2_PlayerCharge(CPlayer* player);
// Web shot while the player jumps, falls or swings.
void Sm2_PlayerAirShot(CPlayer* player, i32 state);
// CPlayer::CheckWebShot (0x8005564C).
i32 Sm2_CheckWebShot(CPlayer* player);
// The taser dart in state 0x4000 of the player AI.
void Sm2_PlayerDart(CPlayer* player);
// 0x8005EAD4: the object that a web can pull.
CVector* Sm2_SelectTargetObject(CPlayer* player);
// A step to the wall with the switch in CPlayer::CheckKick (0x80055168).
void Sm2_StepToSwitch(CPlayer* player);
// Virtual function 6 of the enemies: only the thugs slide when they are hit.
i32 Sm2_SlidesWhenHit(CBody* body);
// The player goes back from the others.
void Sm2_PushedBack(CPlayer* player, CBody* body);
// The enemies a kick from the air hits, and room behind him to jump off.
i32 Sm2_DiveKickHits(i32 type);
i32 Sm2_WallBehind(CPlayer* player, i32 distance);
// A web pull at the wall or object the player looks at, command 236.
i32 Sm2_PlayerForcedSwing(CPlayer* player);
// The electric footstep, or the burnt print of a charged player.
void Sm2_ChargedFootstep(CPlayer* player);
void Sm2_FootstepSound(CPlayer* player, i32 landing);
// Changes the attack tables of the first game after they were sorted, and the
// list of attacks in the format of the exe.
void Sm2_PatchFightData(void);
u8* Sm2_GetComboMoves(void);
// CPlayer::CreateCombatImpactEffect (0x8005CDC0), the rings.
void Sm2_CombatImpactRings(CPlayer* player, CVector* pos, i32 kind);
// The web fists with the taser or ice web, and their sparks.
void Sm2_ColourFist(CBody* fist, i32 type);
void Sm2_FistEffects(CPlayer* player, const CVector* left, const CVector* right);
