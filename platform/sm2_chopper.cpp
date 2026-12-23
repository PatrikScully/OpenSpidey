#include "sm2_chopper.h"

#include <cstring>

#include "../src/ai.h"
#include "../src/chopper.h"
#include "../src/exp.h"
#include "../src/m3dutils.h"
#include "../src/ps2funcs.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2m3d.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/trig.h"
#include "../src/utils.h"

// The chopper code of the first game with an animated model, guns at other
// places and one new state: it follows the player along a ring of waypoints.

enum
{
	STATE_START = 0,
	STATE_TRACK = 1,
	STATE_WAYPOINTS = 2,
	STATE_WAIT = 3,
	STATE_SHOOT_WAYPOINT = 4,
	STATE_CIRCLE = 5
};

const u32 CIRCLE_NEAR = 5000;
const u32 BOSS_NEAR = 800;
const i16 GUN_LEFT = 3;
const i16 GUN_RIGHT = 4;

class CSm2Chopper : public CChopper
{
	public:
		CSm2Chopper(i16* pData, i32 node);
		virtual void AI(void);

	private:
		enum { MAX_RING = 256 };

		void FindRing(void);
		void GoToWaypoint(void);
		i32 ArriveAtWaypoint(void);
		void Circle(void);
		void Track(void);
		void ShootGun(void);
		void Shot(i16 gun, CVector* target);
		i32 BossIsNear(void) const;
		void LookAtPlayer(void);

		u16 mRing[MAX_RING];
		i32 mRingSize;
};

// @Ok
// 0x804000F4
CSm2Chopper::CSm2Chopper(i16* pData, i32 node)
	: CChopper(pData, node)
{
	SModel* model = PSXRegion[this->mRegion].ppModels[0];
	model->Radius = 0x400000;
	i16* box = reinterpret_cast<i16*>(&model->Box);
	for (i32 i = 0; i < 3; i++)
	{
		box[i * 2] = 940;
		box[i * 2 + 1] = -940;
	}

	// the model has animations, the pose code of the first game is not used
	this->mFlags &= ~4;
	this->FindRing();
	this->mAnim = 0xFF;
	this->CycleAnim(0, 1);
}

// @Ok
// 0x804002FC. The nodes linked one after the other from the chopper on. Only
// the part that closes to a ring is kept.
void CSm2Chopper::FindRing(void)
{
	this->mRingSize = 0;
	i32 count = 0;
	u16* links = Trig_GetLinksPointer(this->field_1F4);
	while (links[0] && count < MAX_RING)
	{
		u16 next = links[1];
		for (i32 i = 0; i < count; i++)
		{
			if (this->mRing[i] != next)
				continue;
			this->mRingSize = count - i;
			memmove(this->mRing, this->mRing + i, this->mRingSize * sizeof(this->mRing[0]));
			return;
		}
		this->mRing[count++] = next;
		links = Trig_GetLinksPointer(next);
	}
}

// @Ok
i32 CSm2Chopper::BossIsNear(void) const
{
	return gBossRelated && Utils_CrapDist(
			reinterpret_cast<CBody*>(gBossRelated)->mPos, G_MECHLIST_PLAYER->mPos) < BOSS_NEAR;
}

// @Ok
void CSm2Chopper::LookAtPlayer(void)
{
	new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 0, 55, 200);
}

// @Ok
void CSm2Chopper::GoToWaypoint(void)
{
	this->MarkAIProcList(0, 0x100, 0);
	Trig_GetPosition(&this->field_33C, this->field_1F4);
	this->SetHeightMode(4);
	this->field_34C = this->field_33C.vy;
	this->DoWaypointAction();
	if (this->field_218 & 8)
		this->SetTargetAngleFromPos(&this->field_33C);
	else if (this->field_218 & 0x10)
		this->LookAtPlayer();
}

// @Ok
// 1 when it is there and does not have to wait.
i32 CSm2Chopper::ArriveAtWaypoint(void)
{
	if (!this->GetToPos(&this->field_33C))
	{
		if (!(this->field_218 & 0x10))
			this->field_35C |= 1;
		return 0;
	}
	this->SetHeightMode(5);
	return !this->DoArrivalAction();
}

// @Ok
// 0x80401C9C and 0x80401D50
void CSm2Chopper::Circle(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	u32 distance = Utils_CrapXZDist(this->mPos, player->mPos);
	switch (this->dumbAssPad)
	{
		case 0:
			if (!this->mRingSize)
			{
				this->field_31C.bothFlags = STATE_TRACK;
				break;
			}
			this->dumbAssPad = 1;
		case 1:
			if (distance < CIRCLE_NEAR)
			{
				this->dumbAssPad = 3;
				break;
			}
			this->GoToWaypoint();
			this->dumbAssPad = 2;
		case 2:
			if (this->ArriveAtWaypoint())
			{
				if (!this->GetNextWaypoint())
					this->field_31C.bothFlags = STATE_TRACK;
				this->dumbAssPad = 0;
			}
			break;
		case 3:
			if (distance > CIRCLE_NEAR)
			{
				this->dumbAssPad = 0;
				break;
			}
			if (this->field_380 && !this->BossIsNear())
			{
				this->StartStrafeOnslaught();
				this->MarkAIProcList(0, 0x100, 0);
				this->LookAtPlayer();
			}
			this->dumbAssPad = 4;
		case 4:
			if (!this->field_384 || !this->field_380)
				this->dumbAssPad = 3;
			break;
	}
}

// @Ok
// 0x80401AD4
void CSm2Chopper::Track(void)
{
	if (this->dumbAssPad == 2 && !(this->field_218 & 1)
			&& this->field_1F8 + this->field_80 > 30 && this->BossIsNear())
	{
		// no shots at a player who fights the boss
		this->field_35C |= 1;
		this->field_1F8 += this->field_80;
		this->dumbAssPad++;
		return;
	}
	this->TrackSpidey();
}

// @Ok
// 0x80401240
void CSm2Chopper::Shot(i16 gun, CVector* target)
{
	SHook hook;
	memset(&hook, 0, sizeof(hook));
	hook.Offset = gun;
	CVector from;
	memset(&from, 0, sizeof(from));
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&from), this, &hook);
	if (this->field_384 == 1)
	{
		// aims as far behind the target as the gun is in front of it
		*target += *target - from;
		this->field_3A8 = *target;
	}
	this->ShotCollision(&from, target);
}

// @Ok
// 0x80401310
void CSm2Chopper::ShootGun(void)
{
	if (!this->field_328)
		this->field_328 = SFX_PlayPos(0x81FB, &this->mPos, 0);
	if (G_ATTACK_RELATED & 3)
		return;
	if (this->field_384 == 1)
	{
		CVector target = this->field_394 * this->field_3A0 + this->field_388;
		this->Shot(this->field_3A0 & 1 ? GUN_RIGHT : GUN_LEFT, &target);
		if (++this->field_3A0 > this->field_3A4 || this->BossIsNear())
			this->field_384 = 0;
	}
	else if (this->field_384 == 2)
	{
		this->Shot(GUN_RIGHT, &this->field_3B8);
		this->field_3C4 = 1;
	}
}

// @Ok
// 0x80400E04
void CSm2Chopper::AI(void)
{
	M3d_BuildTransform(this);
	if (this->pMessage)
		this->CleanUpMessages(1, 0);

	// the signal of Hammerhead: the player went out of the window or back in
	if (this->mInputFlags & 1)
	{
		this->mInputFlags &= ~1;
		if (this->field_31C.bothFlags == STATE_CIRCLE)
		{
			this->field_31C.bothFlags = STATE_WAYPOINTS;
			this->dumbAssPad = 0;
		}
		else if (this->field_31C.bothFlags == STATE_WAYPOINTS)
		{
			this->field_31C.bothFlags = STATE_CIRCLE;
			this->dumbAssPad = 0;
		}
	}

	if (!(G_ATTACK_RELATED & 3))
	{
		if (this->field_328)
		{
			if (this->field_384)
				SFX_ModifyPos(this->field_328, &this->mPos, 0);
			else
			{
				SFX_Stop(this->field_328);
				this->field_328 = 0;
			}
		}
		if (this->field_324)
			SFX_ModifyPos(this->field_324, &this->mPos, 0);
		else
			this->field_324 = SFX_PlayPos(0x8054, &this->mPos, 0);
	}

	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}
	this->DoChopperPhysics();
	if (this->field_384)
		this->ShootGun();
	else
		memset(&this->field_3A8, 0, sizeof(CVector));

	switch (this->field_31C.bothFlags)
	{
		case STATE_START:
			this->field_348 = 45;
			this->field_31C.bothFlags = STATE_WAYPOINTS;
			this->dumbAssPad = 0;
			break;
		case STATE_TRACK:
			this->Track();
			break;
		case STATE_WAYPOINTS:
			this->FollowWaypoints();
			break;
		case STATE_WAIT:
			this->WaitForTrigger();
			break;
		case STATE_SHOOT_WAYPOINT:
			this->FireMachineGunAtWaypointV();
			break;
		case STATE_CIRCLE:
			this->Circle();
			break;
	}
}

// @Ok
CBody* Sm2_CreateChopper(i16* pData, i32 node)
{
	return new CSm2Chopper(pData, node);
}
