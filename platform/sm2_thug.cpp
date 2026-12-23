#include "sm2_thug.h"
#include "sm2_boss.h"
#include "sm2_e2m1bomb.h"
#include "sm2_objects.h"

#include <cstring>

#include "../src/ai.h"
#include "../src/bit.h"
#include "../src/bullet.h"
#include "../src/exp.h"
#include "../src/m3dcolij.h"
#include "../src/m3dzone.h"
#include "../src/message.h"
#include "../src/ob.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2m3d.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/thug.h"
#include "../src/trig.h"
#include "../src/utils.h"

const i32 TYPE_TURRET = 332;
const i32 NEAR_SHOT = 650;
const i32 FAR_SHOT = 1000;

// The joint list and the hooks of each model. The thugs have the barrel of the
// gun in hooks 0 and 1, the henchmen two guns in 0 to 3. The code also uses
// hook 13 of the thugs, which is behind the end of their list in the original
// and ends up near the middle of the body.
struct SSm2ThugModel
{
	const char* mName;
	i16 mNumParts;
	i8 mJoints[16][2];	// part and parent
	i16 mHooks[4][4];	// offset and part
	i16 mHook13[3];
};

// 0x806EDEDC to 0x806EE3FC
static const SSm2ThugModel gModels[] =
{
	{ "thug", 16,
		{ {0,-1},{4,0},{8,4},{11,4},{10,11},{9,10},{12,9},{7,4},{6,7},{5,6},
		  {13,0},{15,13},{14,15},{1,0},{3,1},{2,3} },
		{ {0,200,0,5}, {0,-150,-240,9} }, {7,4,0} },
	{ "mercthug", 16,
		{ {0,-1},{4,0},{8,4},{11,4},{10,11},{9,10},{13,9},{7,4},{6,7},{5,6},
		  {14,0},{16,14},{15,16},{1,0},{3,1},{2,3} },
		{ {0,200,0,5}, {0,-150,-240,9} }, {15,7,0} },
	{ "yrdguard", 16,
		{ {0,-1},{7,0},{8,7},{11,7},{10,11},{9,10},{12,9},{15,7},{14,15},{13,14},
		  {1,0},{3,1},{2,3},{4,0},{6,4},{5,6} },
		{ {0,200,0,13}, {0,-150,-240,9} }, {8,12,0} },
	{ "hamthug", 16,
		{ {5,-1},{12,5},{15,12},{11,12},{10,11},{13,10},{14,13},{8,12},{7,8},{9,7},
		  {4,5},{3,4},{6,3},{1,5},{0,1},{2,0} },
		{ {0,200,0,9}, {0,-150,-240,13} }, {8,7,0} },
	// also used for hgoon
	{ "henchman", 15,
		{ {0,-1},{12,0},{14,12},{11,12},{10,11},{13,10},{8,12},{7,8},{9,7},
		  {4,0},{5,4},{6,5},{1,0},{2,1},{3,2} },
		{ {-100,0,-350,7}, {0,0,-380,9}, {100,0,-350,10}, {0,0,-380,13} }, {0,0,0} },
};
const i32 NUM_MODELS = sizeof(gModels) / sizeof(gModels[0]);
const i32 HENCHMAN = NUM_MODELS - 1;

// @Bogus
static i32 modelOf(const CThug* thug)
{
	const char* file = PSXRegion[thug->mRegion].Filename;
	for (i32 i = 0; i < NUM_MODELS; i++)
	{
		const char* name = gModels[i].mName;
		i32 k = 0;
		while (name[k] && (file[k] | 0x20) == name[k])
			k++;
		if (!name[k])
			return i;
	}
	return thug->mType == 304 ? 0 : HENCHMAN;
}

// @Ok
void* Sm2_ThugHooks(CThug* thug)
{
	static i16 packets[NUM_MODELS][2 + 4 * 14];
	i32 number = modelOf(thug);
	i16* packet = packets[number];
	packet[1] = number == HENCHMAN ? 4 : 2;
	memcpy(packet + 2, gModels[number].mHooks, sizeof(gModels[number].mHooks));
	memcpy(packet + 2 + 4 * 13, gModels[number].mHook13, sizeof(gModels[number].mHook13));
	return packet;
}

// @Ok
// 0x806E15BC
i16* Sm2_ThugJoints(CThug* thug)
{
	static i16 packets[NUM_MODELS][2 + 6 * 16];
	i32 number = modelOf(thug);
	i16* packet = packets[number];
	// the game writes into it after the first use
	if (packet[1])
		return packet;
	packet[1] = gModels[number].mNumParts;
	for (i32 i = 0; i < packet[1]; i++)
	{
		packet[2 + 6 * i] = gModels[number].mJoints[i][0];
		packet[3 + 6 * i] = gModels[number].mJoints[i][1];
	}
	return packet;
}

// @Ok
// From the constructor, 0x806E0E54
void Sm2_InitThug(CThug* thug)
{
	SSm2Thug* data = &thug->mSm2;
	memset(data, 0, sizeof(*data));
	data->mMinShoot = NEAR_SHOT;
	data->mKeyColour = -1;
	data->mAwareness = 25000;
	data->mGuardTicks = 50;
	data->mAlertStill = 300;
	data->mAlertMoving = 300;
	data->mWarnTimer = -1;
}

// @Ok
// The new numbers of 0x806E20E8
i32 Sm2_SetThugParam(CThug* thug, i32 index, i32 value)
{
	switch (index)
	{
		case 13: thug->mSm2.mAlertStill = value; return 1;
		case 14: thug->mSm2.mAlertMoving = value; return 1;
		case 15: thug->mSm2.mQuietTrap = value; return 1;
		case 16: thug->mSm2.mWarnDelay = value; return 1;
		case 17: thug->mSm2.mKeyColour = value; return 1;
		case 18: thug->mSm2.mGuardTicks = value; return 1;
		default: return 0;
	}
}

// @Ok
// The start of 0x806EBD50. The value moves by one for each tick, so it hardly
// leaves its first value of 25000 in play.
void Sm2_UpdateThugAwareness(CThug* thug)
{
	i32 target = 75000;
	switch (thug->field_31C.bothFlags)
	{
		case 0: case 1: case 21: target = 25000; break;
		case 2: case 13: case 25: case 28: case 29: target = 50000; break;
	}
	i32 now = thug->mSm2.mAwareness;
	i32 step = thug->field_80;
	if (now < target)
		now = target - now < step ? target : now + step;
	else if (now > target)
		now = now - target < step ? target : now - step;
	thug->mSm2.mAwareness = now;
}

// @Ok
// The new part of 0x804C09F4
void Sm2_ThugWatchOut(CBaddy* thug)
{
	if (!thug || thug->mType != 304)
		return;
	SSm2Thug* data = &static_cast<CThug*>(thug)->mSm2;
	if (data->mAwareness < 75000)
		data->mAwareness = 75000;
}

// @Ok
i32 Sm2_ThugSees(CThug* thug, i32 distance)
{
	return distance * (thug->mSm2.mAwareness / 500) / 100;
}

// @Ok
// From 0x806E9C6C
i32 Sm2_ThugSightAngle(CThug* thug)
{
	i32 angle = Sm2_ThugSees(thug, thug->field_378);
	if (angle > 0xFFF)
		return 0xFFF;
	if (angle < 0x7FF && thug->field_378 > 0x7FE)
		return 0x7FF;
	return angle;
}

// @Ok
// 0x806E9AF4
i32 Sm2_ThugAlertDistance(CThug* thug)
{
	i32 step = thug->dumbAssPad;
	switch (thug->field_31C.bothFlags)
	{
		case 2:
			if (step == 3 || step == 5)
				break;
		case 4: case 23: case 24:
			return thug->mSm2.mAlertMoving;
	}
	return thug->mSm2.mAlertStill;
}

// @Ok
// 0x806E9B50. pathClear is -1 if nobody looked yet.
void Sm2_ThugCheckToShoot(CThug* thug, i32 distance, i32 pathClear)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (player->field_57C || G_THUG_LIST || player->mHeldObject)
		return;
	if (distance <= thug->mSm2.mMinShoot)
		return;
	if (!(thug->field_218 & 0x800) || distance >= thug->field_394)
	{
		if (!thug->field_330 || distance >= 1500)
			return;
		if (pathClear == -1)
			pathClear = thug->PathCheck(&thug->mPos, &player->mPos, 0, 55);
		if (!pathClear)
			return;
	}
	thug->Neutralize();
	G_THUG_LIST = thug;
	thug->ClearAttackFlags();
	thug->field_31C.bothFlags = 9;
	thug->dumbAssPad = 0;
}

// @Ok
// 0x806E8FC8
void Sm2_ThugDropKey(CThug* thug)
{
	if (thug->mSm2.mKeyColour >= 0)
		Sm2_DropKey(&thug->mPos, thug->mSm2.mKeyColour, thug->mNode);
}

// @Bogus
static void runAnim(CThug* thug, u16 anim)
{
	thug->RunAnim(Sm2_FromDiscAnim(thug->mRegion, anim), 0, -1);
}

// ---------------------------------------------------------------------------

// The rocket of a launcher (0x8009F508). It flies to where the player was, not
// after him. The missile of the first game's helicopter is the same class, but
// it follows trigger nodes and goes through walls.
class CSm2Rocket : public CBody
{
	public:
		CSm2Rocket(const CVector* from, const CVector* target);
		virtual ~CSm2Rocket(void);
		virtual void AI(void);

	private:
		void Explode(void);

		CSmokeTrail* mTrail;
		CVector mTarget;
		i32 mSpeed;
		u32 mSound;
};

// @Ok
// 0x8002DE80 and 0x8002DF14
CSm2Rocket::CSm2Rocket(const CVector* from, const CVector* target)
{
	this->mPos = *from;
	this->mTarget = *target;
	this->mSpeed = 0;
	this->mType = 321;
	this->InitItem(G_OBJ_FILE);
	this->mFlags &= ~2;
	this->mModel = static_cast<u16>(Spool_GetModel(0x8CEF63CD, G_OBJ_FILE_REGION));
	this->mRMinor = 0;
	this->mCBodyFlags &= ~0x10;
	this->AttachTo(&G_BULLET_LIST);
	this->mTrail = new CSmokeTrail(&this->mPos, 6, 0x50, 0x50, 0x60);
	this->mTrail->mProtected = 1;
	this->mTrail->SetScale(0x300);
	this->mSound = SFX_PlayPos(0x8291, &this->mPos, 0);
}

// @Ok
// 0x8002DFFC
CSm2Rocket::~CSm2Rocket(void)
{
	this->DeleteFrom(&G_BULLET_LIST);
	if (this->mSound)
		SFX_Stop(this->mSound);
	if (this->mTrail)
		delete this->mTrail;
}

// @Ok
// 0x8002E560
void CSm2Rocket::Explode(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (player)
	{
		i32 distance = Utils_Dist(this->mPos, player->mPos);
		if (distance < 300)
		{
			SHitInfo hit;
			memset(&hit, 0, sizeof(hit));
			hit.field_0 = 6;
			hit.field_4 = 0x13;
			hit.field_8 = 44;
			if (distance >= 100)
				hit.field_8 = static_cast<u16>(44 - (distance - 100) * 39 / 200);
			player->Hit(&hit);
		}
	}
	static char model[] = "expgrnd";
	new CWibbling3DExplosion(&this->mPos, model, 1, 0, 800, 400, 0x80, 2, 10, 2, 4);
	new CWibbling3DExplosion(&this->mPos, model, 1, 0, 800, 400, 0x80, 2, 10, 2, 4);
	new CWibbling3DExplosion(&this->mPos, model, 1, 0, 500, 100, 0x10, 4, 4, 8, 5);
	SFX_PlayPos(0x806A, &this->mPos, 0);
	// the smoke fades by itself
	this->mTrail->mFadeAway = 1;
	this->mTrail->mProtected = 0;
	this->mTrail = 0;
	this->Die();
}

// @Ok
// 0x8002E798
void CSm2Rocket::AI(void)
{
	i32 max = G_DIFFICULTY_LEVEL < 2 ? 0x2A000 : 0x40000;
	if (this->mSpeed < max)
	{
		this->mSpeed += this->field_80 * 0x2000;
		if (this->mSpeed > max)
			this->mSpeed = max;
	}
	CSVector aim;
	aim.vx = 0;
	aim.vy = 0;
	aim.vz = 0;
	Utils_CalcAim(&aim, &this->mPos, &this->mTarget);
	if (Utils_CrapDist(this->mPos, this->mTarget) > 0x200)
		Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, aim, (this->mSpeed >> 12) * 2);
	else
		this->mAngles = aim;
	Utils_GetVecFromMagDir(&this->mVel, this->mSpeed >> 12, &this->mAngles);

	CVector next = this->mPos + this->mVel * this->field_80;
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = this->mPos;
	line.EndCoords = next;
	M3dColij_InitLineInfo(&line);
	M3dZone_LineToItem(&line, 1);
	if (line.pItem)
	{
		this->Explode();
		return;
	}
	this->mPos = next;
	this->mAngles += this->mAngVel;
	this->mAngles.Mask();
	i16 turnX = static_cast<i16>(this->mAngVel.vx + this->mAngAcc.vx);
	i16 turnY = static_cast<i16>(this->mAngVel.vy + this->mAngAcc.vy);
	this->mAngVel.vx = static_cast<i16>(turnX - (turnX >> this->mAngFric.vx));
	this->mAngVel.vy = static_cast<i16>(turnY - (turnY >> this->mAngFric.vy));
	this->mAngVel.KillSmall();

	CVector back;
	Utils_GetVecFromMagDir(&back, 0x80, &this->mAngles);
	CVector tail = this->mPos - back;
	this->mTrail->SetPos(tail);
	SFX_ModifyPos(this->mSound, &this->mPos, 0);
	if (Utils_Dist(this->mPos, this->mTarget) < 0x80)
		this->Explode();
}

// ---------------------------------------------------------------------------

// @Ok
// 0x806E675C for a thug with a launcher: kneel, aim, one rocket.
void Sm2_ThugShootRocket(CThug* thug)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	i32 noTarget = player->mHealth <= 0 || player->mHeldObject;
	i32 stop = 0;
	switch (thug->dumbAssPad)
	{
		case 0:
			thug->field_330 = 600;
			thug->field_310 = 160;
			thug->Neutralize();
			if (thug->SetAnimMode(1, 1))
			{
				thug->dumbAssPad = 8;
				break;
			}
			thug->field_218 &= ~0x7000;
			new CAIProc_StateSwitchSendMessage(thug, 12);
			new CAIProc_StateSwitchSendMessage(thug, 17);
			runAnim(thug, 0x2A);
			thug->dumbAssPad = 1;
			break;
		case 1:
			if (thug->mAnimFinished)
				thug->dumbAssPad++;
			break;
		case 2:
			new CAIProc_LookAt(thug, player, 0, 2, 0x82, 4);
			thug->CycleAnim(Sm2_FromDiscAnim(thug->mRegion, 0x2B), 1);
			thug->field_1F8 = 120;
			thug->dumbAssPad++;
			break;
		case 3:
			if (!thug->RunTimer(&thug->field_1F8))
			{
				thug->Neutralize();
				thug->field_31C.bothFlags = 4;
				thug->dumbAssPad = 0;
				break;
			}
			if (noTarget)
			{
				stop = 1;
				break;
			}
			thug->DrawLaserSiteThingie(1, 0);
			if (!(thug->field_288 & 2))
				break;
			thug->field_288 &= ~2;
			thug->field_3A8 = player->mPos.vy;
			thug->field_230 = 30;
			thug->dumbAssPad++;
			break;
		case 4:
			if (noTarget)
			{
				stop = 1;
				break;
			}
			thug->DrawLaserSiteThingie(1, 0);
			if (--thug->field_230 == 0)
				thug->dumbAssPad++;
			break;
		case 5:
			runAnim(thug, 0x2C);
			thug->dumbAssPad++;
			break;
		case 6:
		{
			if (player->mHeldObject || player->field_57C)
			{
				stop = 1;
				break;
			}
			CVector from;
			Sm2_HookPosition(&from, thug, 13);
			i32 spread = thug->field_380;
			CVector target = player->mPos;
			target.vx += (Rnd(spread) - spread / 2) * 0x1000;
			target.vy += (Rnd(spread) - spread / 2) * 0x1000;
			target.vz += (Rnd(spread) - spread / 2) * 0x1000;
			new CSm2Rocket(&from, &target);
			SFX_PlayPos(0x806D, &from, 0);
			Sm2_SpiderSense(0x2D);
			thug->dumbAssPad++;
			break;
		}
		case 7:
			delete thug->field_3A0;
			thug->field_3A0 = 0;
			stop = 1;
			break;
		case 8:
			if (thug->mAnimFinished)
				thug->dumbAssPad = 0;
			break;
	}
	if (stop)
	{
		thug->field_31C.bothFlags = 10;
		thug->dumbAssPad = 0;
	}
}

// @Ok
// 0x806EB1FC
void Sm2_ThugLeaveTurret(CThug* thug)
{
	if (thug->field_31C.bothFlags != SM2_THUG_MAN_TURRET)
		return;
	CBaddy* turret = static_cast<CBaddy*>(Mem_RecoverPointer(&thug->mSm2.mTurret));
	if (turret)
		new CMessage(thug, turret, 0x16, 0);
	memset(&thug->mSm2.mTurret, 0, sizeof(SHandle));
	thug->field_31C.bothFlags = 1;
	thug->dumbAssPad = 0;
	runAnim(thug, 0x27);
}

// @Ok
// 0x806EADF4. State 29: he runs to a machine gun and shoots with it until the
// player comes close.
void Sm2_ThugManTurret(CThug* thug)
{
	CBaddy* turret = static_cast<CBaddy*>(Mem_RecoverPointer(&thug->mSm2.mTurret));
	i32 done = 0;
	switch (thug->dumbAssPad)
	{
		case 0:
		{
			if (!turret)
				turret = thug->GetClosest(TYPE_TURRET, 0);
			if (!turret)
			{
				thug->field_31C.bothFlags = 1;
				thug->dumbAssPad = 0;
				return;
			}
			thug->mSm2.mTurret = Mem_MakeHandle(turret);
			runAnim(thug, 0x16);
			CVector seat;
			Sm2_HookPosition(&seat, turret, 4);
			thug->AddPointToPath(&seat, 0);
			SMoveToInfo move;
			move.field_0 = thug->field_1A8[thug->field_1F0];
			move.field_C = thug->mType != 304 || modelOf(thug) != 0 ? 0x90 : 0xC0;
			move.field_10 = 0x46;
			move.field_14 = 0xC1;
			new CAIProc_MoveTo(thug, &move, 8);
			thug->dumbAssPad++;
			break;
		}
		case 1:
			if (thug->mAnimFinished)
				runAnim(thug, 0x16);
			if (thug->field_288 & 8)
			{
				thug->field_288 &= ~8;
				done = 1;
			}
			break;
		case 2:
			if (!turret)
			{
				Sm2_ThugLeaveTurret(thug);
				break;
			}
			runAnim(thug, 0x25);
			thug->dumbAssPad++;
			new CAIProc_LookAt(thug, turret, 0, 2, 0x50, 200);
			break;
		case 3:
			if (thug->mAnimFinished)
				runAnim(thug, 0x26);
			if (thug->field_288 & 2)
			{
				thug->field_288 &= ~2;
				done = 1;
			}
			break;
		case 4:
			if (!thug->mAnimFinished)
				break;
			runAnim(thug, 0x26);
			thug->dumbAssPad++;
			if (turret)
				new CMessage(thug, turret, 0x15, 0);
			else
				Sm2_ThugLeaveTurret(thug);
			break;
		case 5:
			if (thug->mAnimFinished)
				runAnim(thug, 0x26);
			// the original goes on with the empty pointer here
			if (!turret)
			{
				thug->field_31C.bothFlags = 17;
				thug->dumbAssPad = 0;
				break;
			}
			if (turret->field_218 & 0x80)
				Sm2_ThugLeaveTurret(thug);
			if (G_MECHLIST_PLAYER->field_57C || thug->mPlayerDist > 249
					|| turret->field_31C.bothFlags == 2)
				break;
			Sm2_ThugLeaveTurret(thug);
			thug->field_31C.bothFlags = 5;
			thug->dumbAssPad = 0;
			break;
	}
	if (done)
	{
		thug->dumbAssPad++;
		thug->MarkAIProcList(1, 0, 0);
		thug->mAcc.vx = 0;
		thug->mAcc.vy = 0;
		thug->mAcc.vz = 0;
	}
}

// ---------------------------------------------------------------------------

// @Bogus
static CBaddy* linkedBaddy(const u16* links, i32 number)
{
	if (number >= links[0])
		return 0;
	for (CBody* p = G_BADDY_LIST; p; p = static_cast<CBody*>(p->mNextItem))
		if (p->mNode == links[1 + number])
			return static_cast<CBaddy*>(p);
	return 0;
}

// @Ok
// Command 225 and 0x806EC8F8. Only the first link counts.
void Sm2_SetLauncherFlag(i32 node, i32 on)
{
	const u16* links = Trig_GetLinksPointer(node);
	CBaddy* baddy = linkedBaddy(links, 0);
	if (!baddy || (baddy->mType != 304 && baddy->mType != 312))
		return;
	CThug* thug = static_cast<CThug*>(baddy);
	thug->mSm2.mLauncher = on != 0;
	thug->mSm2.mMinShoot = on ? FAR_SHOT : NEAR_SHOT;
	thug->field_194 &= ~0x3000;
	thug->field_194 |= on ? 0x2000 : 0x1000;
}

// @Ok
// Command 226 and 0x806EAD70. Links to a thug and a gun, in any order.
void Sm2_SetTurretPair(i32 node, i32 on)
{
	const u16* links = Trig_GetLinksPointer(node);
	CBaddy* thug = linkedBaddy(links, 0);
	CBaddy* turret = linkedBaddy(links, 1);
	if (thug && thug->mType != 304 && thug->mType != 312)
	{
		CBaddy* swap = thug;
		thug = turret;
		turret = swap;
	}
	if (!thug || (thug->mType != 304 && thug->mType != 312))
		return;
	CThug* man = static_cast<CThug*>(thug);
	memset(&man->mSm2.mTurret, 0, sizeof(SHandle));
	if (turret)
		man->mSm2.mTurret = Mem_MakeHandle(turret);
	if (!on)
		Sm2_ThugLeaveTurret(man);
	else if (man->field_31C.bothFlags != SM2_THUG_MAN_TURRET)
	{
		man->field_31C.bothFlags = SM2_THUG_MAN_TURRET;
		man->dumbAssPad = 0;
	}
}
