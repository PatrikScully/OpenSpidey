#pragma once

#include "../src/my_types.h"
#include "../src/mem.h"

class CBaddy;
class CThug;
struct SHitInfo;

// What the thugs of Enter Electro have on top of the first game (code module
// "thug"). CThug has one of these at its end in the standalone build.
struct SSm2Thug
{
	i32 mMinShoot;		// +0x330, closer than this they hit instead
	i32 mKeyColour;		// +0x334, the key he drops, -1 for none
	i32 mAwareness;		// +0x348, 100000 is the full sight of the script
	i32 mGuardTicks;	// +0x2F4, how long he stands at a waypoint
	i32 mAlertStill;	// +0x320, he notices the player this close
	i32 mAlertMoving;	// +0x31C, the same while he walks
	i32 mLauncher;		// +0x37C, shoots rockets from far away
	i32 mQuietTrap;		// +0x324, he warns nobody from a trap web
	i32 mWarnDelay;		// +0x328, ticks until he warns the others
	i32 mWarnTimer;		// +0x32C, -1 is off
	SHandle mTurret;	// +0x398, the machine gun he goes to
};

const i32 SM2_THUG_MAN_TURRET = 29;

void Sm2_InitThug(CThug* thug);
// Returns 0 if the parameter is not a new one.
i32 Sm2_SetThugParam(CThug* thug, i32 index, i32 value);

// The packets with the hooks and the joints, one for each model.
void* Sm2_ThugHooks(CThug* thug);
i16* Sm2_ThugJoints(CThug* thug);

void Sm2_UpdateThugAwareness(CThug* thug);
// Warns the next thug a while after he was hit, trapped, pulled or alarmed.
void Sm2_ThugStartWarning(CThug* thug);
void Sm2_ThugWarnOthers(CThug* thug);
// In src/thug.cpp: he is calm enough to listen.
i32 Sm2_ThugCanBeWarned(CThug* thug);
// A hostage is being freed next to him.
void Sm2_ThugWatchOut(CBaddy* thug);
// A part of a distance from the script, as far as he is awake.
i32 Sm2_ThugSees(CThug* thug, i32 distance);
i32 Sm2_ThugSightAngle(CThug* thug);
i32 Sm2_ThugAlertDistance(CThug* thug);
void Sm2_ThugCheckToShoot(CThug* thug, i32 distance, i32 pathClear);
void Sm2_ThugShootRocket(CThug* thug);
void Sm2_ThugDropKey(CThug* thug);

void Sm2_ThugManTurret(CThug* thug);
void Sm2_ThugLeaveTurret(CThug* thug);

// Script commands 225 and 226.
void Sm2_SetLauncherFlag(i32 node, i32 on);
void Sm2_SetTurretPair(i32 node, i32 on);
