#include "sm2_sentry.h"
#include "sm2_beams.h"
#include "sm2_objects.h"
#include "sm2_script.h"
#include "sm2_thermo.h"

#include <cstdlib>
#include <cstring>

#include "../src/ai.h"
#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/bullet.h"
#include "../src/chopper.h"
#include "../src/exp.h"
#include "../src/m3dcolij.h"
#include "../src/m3dutils.h"
#include "../src/m3dzone.h"
#include "../src/mem.h"
#include "../src/message.h"
#include "../src/ob.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2m3d.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/trig.h"
#include "../src/utils.h"

enum
{
	TYPE_ROCKET = 0x43,
	TYPE_FLYING = 339,
	TYPE_ROLLING = 344,
	TYPE_SCOUT = 345,
	TYPE_ITEM = 412
};

// the states, field_31C.bothFlags. The step inside of a state is dumbAssPad.
enum
{
	STATE_START = 0,
	STATE_IDLE = 1,
	STATE_PATROL = 2,
	STATE_CHASE = 3,
	STATE_SHOOT = 4,
	STATE_PULLED = 5,
	STATE_WEBBED = 6,
	STATE_DOWN = 7
};

enum
{
	MESSAGE_WEBBED = 5,
	MESSAGE_PULLED = 6,
	MESSAGE_DROP_WEB = 0xE,
	MESSAGE_DROP_TRAP = 0xF
};

const u32 RANGE = 0x800;
const u32 RANGE_LASER = 0x1800;
const i32 ALARM_TIME = 0xF0;
const i32 WEB_TIME = 0x78;
const i32 WEBS_TO_KILL = 0x50;
const i32 TOO_HOT = 0x6A4;
const i32 BLAST_RADIUS = 300;

// 0x805C3A60
static SLight gDroneLight =
{
	{ { 0, -1200, -2500 }, { -2000, -1200, -600 }, { 0, 0, 0 } },
	0,
	{ { 2000, 2400, 2000 }, { 2000, 2400, 2000 }, { 2000, 2240, 2000 } },
	0,
	{ 1200, 1200, 1200 }
};

// @Ok
// 0x80070B24 divides a vector by its length. A zero vector stays as it is.
static void normalize(CVector* v)
{
	i32 length = v->Length();
	if (length)
		*v /= length;
}

// @Ok
static i32 hitsLevel(const CVector* from, const CVector* to, CVector* where)
{
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = *from;
	line.EndCoords = *to;
	M3dColij_InitLineInfo(&line);
	M3dZone_LineToItem(&line, 1);
	if (line.pItem && where)
		*where = line.Position;
	return line.pItem != 0;
}

// @Ok
// 0x805C0B5C, looks in both directions because walls have only one side
static i32 lineBlocked(const CVector* from, const CVector* to)
{
	return hitsLevel(from, to, 0) || hitsLevel(to, from, 0);
}

// @Ok
// 0x805C220C, the rolling drone also sees the invisible walls for enemies
static i32 rollBlocked(const CVector* from, const CVector* to)
{
	G_BADDY_COLLISION_CHECK = 1;
	i32 blocked = hitsLevel(from, to, 0);
	G_BADDY_COLLISION_CHECK = 0;
	return blocked;
}

// @Ok
static void explode(CBaddy* baddy)
{
	char model[] = "expgrnd";
	new CWibbling3DExplosion(&baddy->mPos, model, 1, 0, 2000, 500, 0xC0, 2, 0xC, 0, 0);
	SFX_PlayPos(0x82F3, &baddy->mPos, 0);
	baddy->Die(0);
}

// @Ok
static void partPosition(CVector* pos, CSuper* body, i32 part)
{
	SHook hook;
	hook.Part.vx = 0;
	hook.Part.vy = 0;
	hook.Part.vz = 0;
	hook.Offset = static_cast<i16>(part);
	memset(pos, 0, sizeof(CVector));
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(pos), body, &hook);
}

// What the flying and the rolling drones have in common.
class CSm2Robot : public CBaddy
{
	public:
		virtual ~CSm2Robot(void);
		virtual u8 TugImpulse(CVector*, CVector*, CVector* path);

	protected:
		void SetState(i32 state);
		i32 State(void) const { return this->field_31C.bothFlags; }
		u32 Range(void) const;
		void DropWebs(void);
		void ReleaseWeb(SHandle* web);
		void Down(void);
		i32 TakeHit(SHitInfo* info);
		void RunProcs(void);

		i32 mAlarm;
		i32 mWebTimer;
};

// @Ok
CSm2Robot::~CSm2Robot(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
}

// @Ok
void CSm2Robot::SetState(i32 state)
{
	this->field_31C.bothFlags = state;
	this->dumbAssPad = 0;
}

// @Ok
// They see further while a laser is on the player.
u32 CSm2Robot::Range(void) const
{
	return Sm2_GetLaserOnPlayer() ? RANGE_LASER : RANGE;
}

// @Ok
void CSm2Robot::Down(void)
{
	this->mHealth = 0;
	this->SetState(STATE_DOWN);
}

// @Ok
void CSm2Robot::DropWebs(void)
{
	new CMessage(this, this, MESSAGE_DROP_WEB, 0);
	new CMessage(this, this, MESSAGE_DROP_TRAP, 0);
}

// @Ok
void CSm2Robot::ReleaseWeb(SHandle* web)
{
	if (!web->pWhatever)
		return;
	CBit* bit = reinterpret_cast<CBit*>(Mem_RecoverPointer(web));
	if (bit)
		bit->Die();
	web->pWhatever = 0;
}

// @Ok
// The damage part of 0x805C0E5C and 0x805C2280
i32 CSm2Robot::TakeHit(SHitInfo* info)
{
	SFX_PlayPos(0x82F1, &this->mPos, 0);
	if ((info->field_0 & 2) && (info->field_4 == 0x20 || info->field_4 == 0x22))
		info->field_8 = static_cast<u16>(info->field_8 * 3);
	return (info->field_0 & 4) != 0;
}

// @Ok
void CSm2Robot::RunProcs(void)
{
	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}
}

// @Ok
// 0x805C1748 and 0x805C2968
u8 CSm2Robot::TugImpulse(CVector*, CVector*, CVector* path)
{
	if (path)
		Mem_Delete(path);
	this->field_2A8 &= ~8;
	return 1;
}

// ------------------------------------------------------------------ 339, 345

class CSm2Drone : public CSm2Robot
{
	public:
		CSm2Drone(i16* pData, i32 node, i32 type);
		virtual ~CSm2Drone(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo*);
		virtual void DeleteStuff(void);

	private:
		void ReadMessages(void);
		void Physics(void);
		void Bob(void);
		void Tilt(void);
		i32 PathClear(void);
		void LookAtGoal(void);
		void FlyToGoal(void);
		void Patrol(void);
		void Chase(void);
		void Shoot(void);
		void OneShot(i32 part);
		void Pulled(void);
		void Webbed(void);
		void Fall(void);

		i32 mBob;
		u32 mHum;
		CVector mLastPlayerPos;
};

// @Ok
// 0x805C0378
CSm2Drone::CSm2Drone(i16* pData, i32 node, i32 type)
{
	this->mType = static_cast<u16>(type);
	this->InitItem(type == TYPE_SCOUT ? "scout" : "flydrone");
	i16* p = this->SquirtAngles(this->SquirtPos(pData));
	this->mFlags |= 0x480;
	this->mpLight = &gDroneLight;
	this->field_2A8 |= 0x2000000;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->mRMinor = 0xFA;
	this->field_1F4 = node;
	this->mNode = static_cast<u16>(node);
	this->mFric.vx = 0x1F;
	this->mFric.vy = 0x1F;
	this->mFric.vz = 0x1F;
	this->mAngFric.vx = 0x1F;
	this->mAngFric.vy = 0x1F;
	this->mAngFric.vz = 0x1F;
	this->mAlarm = 0;
	this->mWebTimer = 0;
	this->mHum = 0;
	memset(&this->mLastPlayerPos, 0, sizeof(CVector));
	this->ParseScript(reinterpret_cast<u16*>(p + 1));
	this->SetState(STATE_START);
	this->mBob = Rnd(0x1000);
}

// @Ok
void CSm2Drone::DeleteStuff(void)
{
	if (this->mHum)
	{
		SFX_Stop(this->mHum);
		this->mHum = 0;
	}
}

// @Ok
// 0x805C04F4
CSm2Drone::~CSm2Drone(void)
{
	this->DeleteStuff();
}

// @Ok
// 0x805C0570
void CSm2Drone::AI(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	this->RunTimer(&this->field_1A4);
	if (!this->RunTimer(&this->mAlarm))
	{
		if ((this->State() == STATE_IDLE || this->State() == STATE_PATROL)
				&& this->mPlayerDist < this->Range() && !player->field_57C && !this->field_1A4
				&& !lineBlocked(&this->mPos, &player->mPos))
		{
			if (this->mType == TYPE_SCOUT)
				Sm2_SetLaserOnPlayer(1);
			SFX_PlayPos(0x82EF, &this->mPos, 0);
			this->mAlarm = ALARM_TIME;
			this->SetState(STATE_CHASE);
		}
		else
			this->mAlarm = Rnd(0x3C);
	}

	switch (this->State())
	{
		case STATE_START:
			this->mLastPlayerPos = player->mPos;
			this->SetState(STATE_PATROL);
			break;
		case STATE_IDLE:
			this->field_310 = 0;
			break;
		case STATE_PATROL:
			this->field_310 = 0;
			this->Patrol();
			break;
		case STATE_CHASE:
			this->field_310 = this->mPlayerDist <= RANGE ? 100 : 0;
			this->Chase();
			break;
		case STATE_SHOOT:
			this->field_310 = 100;
			this->Shoot();
			break;
		case STATE_PULLED:
			this->field_310 = 100;
			this->Pulled();
			break;
		case STATE_WEBBED:
			this->field_310 = 100;
			this->Webbed();
			break;
		case STATE_DOWN:
			this->field_310 = 0;
			this->Fall();
			break;
	}
	// Fall can end it. The PS1 code goes on for this frame, with a second
	// explosion if it is also inside a wall.
	if (this->IsDead())
		return;

	this->ReadMessages();
	this->RunProcs();
	if (this->mHealth > 0)
	{
		this->Bob();
		this->Tilt();
	}
	this->Physics();
	M3d_BuildTransform(this);
}

// @NotOk
// 0x805C07F8. The taser web makes it lose health. That web has no class of its
// own here yet, so the type comes from the player.
void CSm2Drone::ReadMessages(void)
{
	if (!this->pMessage)
		return;
	for (CMessage* m = this->pMessage; m; m = m->mNext)
	{
		if (this->State() != STATE_DOWN)
		{
			if (m->field_14 == MESSAGE_PULLED)
			{
				if (this->State() != STATE_PULLED)
					this->SetState(STATE_PULLED);
			}
			else if (m->field_14 == MESSAGE_WEBBED)
			{
				this->mWebTimer = WEB_TIME;
				if (this->State() != STATE_WEBBED)
					this->SetState(STATE_WEBBED);
				if (Mem_RecoverPointer(&this->field_104) && Sm2_GetSpecialWeb() == 2)
				{
					this->mHealth -= 0x32;
					if (this->mHealth <= 0)
						this->SetState(STATE_DOWN);
				}
			}
			else if (m->field_14 == MESSAGE_DROP_WEB)
				this->ReleaseWeb(&this->field_104);
			else if (m->field_14 == MESSAGE_DROP_TRAP)
				this->ReleaseWeb(&this->field_10C);
		}
		m->field_10 |= 1;
	}
	this->CleanUpMessages(0, 0);
}

// @Ok
// 0x805C09B8. The hum gets higher when it comes closer.
void CSm2Drone::Physics(void)
{
	CVector before = this->mPos;
	this->DoPhysics(0);
	CPlayer* player = G_MECHLIST_PLAYER;
	i32 distance = Utils_CrapDist(this->mPos, player->mPos);
	if (distance < 0x2000)
	{
		if (!this->mHum)
			this->mHum = SFX_PlayPos(0x82EE, &this->mPos, 0);
		i32 last = Utils_CrapDist(before, this->mLastPlayerPos);
		SFX_ModifyPos(this->mHum, &this->mPos, (distance - last) * 4);
		this->mLastPlayerPos = player->mPos;
	}
	else
		this->DeleteStuff();
	if (lineBlocked(&before, &this->mPos))
		explode(this);
}

// @Ok
// 0x805C0C2C
void CSm2Drone::Bob(void)
{
	this->mBob = (this->mBob + this->field_80 * 0x40) & 0xFFF;
	this->mPos.vy += Sine(this->mBob) * 4;
}

// @Ok
static void turnBack(i16* angle, i32 step)
{
	i32 value = *angle & 0xFFF;
	if (!value)
		return;
	if (value < 0x800)
		value = value > step ? value - step : 0;
	else
		value = value + step < 0x1000 ? value + step : 0;
	*angle = static_cast<i16>(value);
}

// @Ok
static void leanUp(i16* angle, i32 step)
{
	i32 value = *angle & 0xFFF;
	if (value >= 0x800)
		value -= 0x1000;
	value += step;
	*angle = static_cast<i16>(value > 200 ? 200 : value);
}

// @Ok
static void leanDown(i16* angle, i32 step)
{
	i32 value = *angle & 0xFFF;
	if (value >= 0x800)
		value -= 0x1000;
	value -= step;
	*angle = static_cast<i16>((value < -196 ? -196 : value) & 0xFFF);
}

// @Ok
// 0x805C0C6C. Leans into turns, and forward or back when the goal is higher
// or lower. The PS1 code jumps from one limit to the other when the direction
// changes, because it compares the angles without a sign. This one does not.
void CSm2Drone::Tilt(void)
{
	i32 step = this->field_80 * 8;
	if (this->field_2AC & 0x10000)
		leanUp(&this->mAngles.vz, step);
	else if (this->field_2AC & 0x20000)
		leanDown(&this->mAngles.vz, step);
	else
		turnBack(&this->mAngles.vz, step);

	i32 goal = this->field_240.vy >> 19;
	i32 now = this->mPos.vy >> 19;
	if (goal < now)
		leanDown(&this->mAngles.vx, step);
	else if (goal > now)
		leanUp(&this->mAngles.vx, step);
	else
		turnBack(&this->mAngles.vx, step);
}

// @Ok
// 0x805C0E5C
i32 CSm2Drone::Hit(SHitInfo* info)
{
	i32 hurts = this->TakeHit(info);
	if (info->field_0 & 8)
	{
		CVector dir = info->field_C;
		normalize(&dir);
		this->mVel = dir << 6;
	}
	if (hurts)
		this->mHealth -= info->field_8;
	if (this->mHealth <= 0)
		this->SetState(STATE_DOWN);
	return 1;
}

// @Ok
// 0x805C0F68
i32 CSm2Drone::PathClear(void)
{
	if (this->mType == TYPE_SCOUT)
		return !lineBlocked(&this->mPos, &this->field_240);
	CVector side;
	partPosition(&side, this, 4);
	if (lineBlocked(&side, &this->field_240))
		return 0;
	partPosition(&side, this, 1);
	return !lineBlocked(&side, &this->field_240);
}

// @Ok
void CSm2Drone::LookAtGoal(void)
{
	CSVector aim;
	memset(&aim, 0, sizeof(aim));
	Utils_CalcAim(&aim, &this->mPos, &this->field_240);
	new CAIProc_LookAt(this, aim.vy, 2, 0x1E, 0x10);
}

// @Ok
void CSm2Drone::FlyToGoal(void)
{
	this->mVel = this->field_240 - this->mPos;
	normalize(&this->mVel);
	this->mVel *= Utils_GetValueFromDifficultyLevel(0x40, 0x5C, 0x80, 0x80);
	this->mVel >>= 4;
}

// @Ok
// 0x805C1064
void CSm2Drone::Patrol(void)
{
	if (this->dumbAssPad == 0)
	{
		if (this->field_1F4 >= 0)
		{
			Trig_GetPosition(&this->field_240, this->field_1F4);
			if (this->PathClear())
			{
				this->LookAtGoal();
				this->dumbAssPad++;
				return;
			}
		}
		this->SetState(STATE_IDLE);
	}
	else if (this->dumbAssPad == 1)
	{
		this->FlyToGoal();
		if (Utils_CrapDist(this->mPos, this->field_240) > 99)
			return;
		memset(&this->mVel, 0, sizeof(CVector));
		memset(&this->mAcc, 0, sizeof(CVector));
		if (!this->GetNextWaypoint())
			this->field_31C.bothFlags = STATE_IDLE;
		this->dumbAssPad = 0;
	}
}

// @Ok
// 0x805C1200. It takes a random place around the player, and the drone then
// turns to the player and shoots. The scout only keeps circling.
void CSm2Drone::Chase(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->dumbAssPad == 0)
	{
		if (this->mPlayerDist <= this->Range() && !this->field_1A4
				&& !lineBlocked(&this->mPos, &player->mPos) && !player->field_57C)
		{
			i32 angle = Rnd(0x1000);
			this->field_240.vx = Cosine(angle);
			this->field_240.vy = 0;
			this->field_240.vz = Sine(angle);
			this->field_240 *= 0x300;
			this->field_240 += player->mPos;
			if (this->PathClear())
			{
				this->dumbAssPad++;
				this->LookAtGoal();
				return;
			}
		}
		this->SetState(STATE_PATROL);
	}
	else if (this->dumbAssPad == 1)
	{
		this->FlyToGoal();
		if (Utils_CrapDist(this->mPos, this->field_240) > 99)
			return;
		if (this->mType == TYPE_FLYING)
		{
			memset(&this->mVel, 0, sizeof(CVector));
			memset(&this->mAcc, 0, sizeof(CVector));
			this->field_240 = player->mPos;
			this->LookAtGoal();
			this->dumbAssPad++;
			return;
		}
		this->dumbAssPad = 0;
	}
	else if (this->dumbAssPad == 2)
	{
		if (!(this->field_288 & 2))
			return;
		this->field_288 &= ~2;
		if (this->mPlayerDist - 0x200 <= 0x200)
			this->field_31C.bothFlags = STATE_SHOOT;
		this->dumbAssPad = 0;
	}
}

// @Ok
// 0x805C1540
void CSm2Drone::OneShot(i32 part)
{
	CVector from;
	partPosition(&from, this, part);
	new CGlowFlash(&from, 6, 255, 255, 255, 0, 255, 128, 0, 0, 7, 0, 1, 10, 32, 5, 16, 1, 1);
	if ((this->field_240 - from).Length() != 0)
	{
		CMachineGunBullet* bullet = new CMachineGunBullet(&from, &this->field_240);
		bullet->field_A4 = static_cast<i16>(Utils_GetValueFromDifficultyLevel(2, 4, 6, 8));
	}
	SFX_PlayPos(0x82F2, &this->mPos, 0);
}

// @Ok
// 0x805C164C
void CSm2Drone::Shoot(void)
{
	if (G_MECHLIST_PLAYER->field_1AC)
	{
		this->SetState(STATE_CHASE);
		return;
	}
	if (this->dumbAssPad == 0)
	{
		this->RunAnim(2, 0, -1);
		this->OneShot(3);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
	{
		if (this->dumbAssPad == 1)
		{
			this->RunAnim(1, 0, -1);
			this->OneShot(6);
			this->dumbAssPad++;
		}
		else
			this->SetState(STATE_CHASE);
	}
}

// @Ok
// 0x805C178C, the player pulls it with a web line
void CSm2Drone::Pulled(void)
{
	if (this->dumbAssPad == 0)
	{
		this->Neutralize();
		if (this->field_2A8 & 8)
			return;
		this->dumbAssPad++;
	}
	else if (this->dumbAssPad == 1)
	{
		this->mVel = G_MECHLIST_PLAYER->mPos - this->mPos;
		normalize(&this->mVel);
		this->mVel *= 0x10;
		this->field_1F8 = 0x2D;
		this->mHealth -= Utils_GetValueFromDifficultyLevel(0x20, 0x10, 8, 4);
		if (this->mHealth <= 0)
			this->SetState(STATE_DOWN);
		else
			this->dumbAssPad++;
	}
	else if (!this->RunTimer(&this->field_1F8))
	{
		this->DropWebs();
		this->SetState(STATE_PATROL);
	}
}

// @Ok
// 0x805C1918. It spins faster and faster, and breaks when it is not let go.
void CSm2Drone::Webbed(void)
{
	if (!this->RunTimer(&this->mWebTimer))
	{
		this->DropWebs();
		memset(&this->mAngVel, 0, sizeof(CSVector));
		memset(&this->mAngAcc, 0, sizeof(CSVector));
		this->SetState(STATE_PATROL);
		return;
	}
	this->CleanUpAIProcList(1);
	this->mAngAcc.vy = 2;
	if (this->mAngVel.vy >= 0xFA)
		this->Down();
}

// @Ok
// 0x805C19E4
void CSm2Drone::Fall(void)
{
	this->mAcc.vy = 0x1000;
	this->mAngVel.vz = 0x32;
	if (abs(this->mVel.vy >> 12) > 100)
		explode(this);
}

// ----------------------------------------------------------------------- 344

// One of the two rockets of a shot. It flies to where the player was.
class CSm2DroneRocket : public CBody
{
	public:
		CSm2DroneRocket(const CVector* from, const CVector* target, i32 damage);
		virtual ~CSm2DroneRocket(void);
		virtual void AI(void);

	private:
		void Blast(const CVector* where);
		void HitOne(CBody* body);

		CVector mTarget;
		i32 mDamage;
		i32 mLife;
};

// @Ok
// inside of 0x805C275C
CSm2DroneRocket::CSm2DroneRocket(const CVector* from, const CVector* target, i32 damage)
{
	this->mType = TYPE_ROCKET;
	this->mPos = *from;
	this->mTarget = *target;
	this->mDamage = damage;
	this->mVel.vx = Rnd(0x8000) - 0x4000;
	this->mVel.vy = Rnd(0x8000) - 0x4000;
	this->mVel.vz = Rnd(0x8000) - 0x4000;
	this->mLife = 200;
	this->InitItem("rocket");
	this->mRMinor = 0;
	this->mFlags &= ~2;
	this->mCBodyFlags &= ~0x10;
	this->AttachTo(&G_BULLET_LIST);
}

// @Ok
// 0x805C37DC
CSm2DroneRocket::~CSm2DroneRocket(void)
{
	this->DeleteFrom(&G_BULLET_LIST);
}

// @Ok
void CSm2DroneRocket::HitOne(CBody* body)
{
	i32 distance = Utils_Dist(this->mPos, body->mPos);
	if (distance >= BLAST_RADIUS)
		return;
	SHitInfo hit;
	memset(&hit, 0, sizeof(hit));
	hit.field_0 = 6;
	hit.field_4 = 0x24;
	hit.field_8 = static_cast<u16>(distance < 100 ? this->mDamage
			: this->mDamage * (BLAST_RADIUS - distance) / 200);
	body->Hit(&hit);
}

// @Ok
void CSm2DroneRocket::Blast(const CVector* where)
{
	this->HitOne(G_MECHLIST_PLAYER);
	CBody* next;
	for (CBody* body = G_ENVIRONMENTAL_OBJECT_LIST; body; body = next)
	{
		next = static_cast<CBody*>(body->mNextItem);
		this->HitOne(body);
	}
	char model[] = "expgrnd";
	new CWibbling3DExplosion(where, model, 1, 0, 0x8CA, 400, 0x80, 2, 10, 10, 8);
	SFX_PlayPos(0x82F5, &this->mPos, 0);
	this->Die();
}

// @Ok
// 0x805C30CC. The PS1 code goes on after the time is over and can blow up
// twice in that frame, here it stops.
void CSm2DroneRocket::AI(void)
{
	this->mLife -= this->field_80;
	if (this->mLife < 1)
	{
		this->Blast(&this->mPos);
		return;
	}
	CVector back = this->mVel * -1;
	Sm2_MakeMovingSmoke(&this->mPos, &back, 0xFFFFFF);
	this->mAcc = this->mTarget - this->mPos;
	normalize(&this->mAcc);
	this->mAcc *= 2;
	if (this->mVel.Length() < 100)
		this->mVel += this->mAcc;
	CVector next = this->mPos + this->mVel * this->field_80;
	Utils_CalcAim(&this->mAngles, &this->mPos, &next);

	CVector where;
	memset(&where, 0, sizeof(where));
	if (hitsLevel(&this->mPos, &next, &where)
			|| M3dColij_LineToSphere(&this->mPos, &next, &where, G_MECHLIST_PLAYER, 0, 0x1000)
			|| M3dColij_LineToSphere(&this->mPos, &next, &where, G_ENVIRONMENTAL_OBJECT_LIST,
				0, 0x1000))
		this->Blast(&where);
	this->mPos = next;
}

class CSm2RollingDrone : public CSm2Robot
{
	public:
		CSm2RollingDrone(i16* pData, i32 node);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo*);

	private:
		void ReadMessages(void);
		i32 PathClear(void);
		void Patrol(void);
		void Chase(void);
		void Shoot(void);
		void Pulled(void);
		void Webbed(void);

		CVector mLastPos;
		i32 mWebs;
};

// @Ok
// 0x805C1B10
CSm2RollingDrone::CSm2RollingDrone(i16* pData, i32 node)
{
	this->mType = TYPE_ROLLING;
	this->InitItem("rlldrone");
	i16* p = this->SquirtAngles(this->SquirtPos(pData));
	this->mFlags |= 0x480;
	this->mpLight = &gDroneLight;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->mRMinor = 0x96;
	this->field_21E = 0x1A;
	this->field_1F4 = node;
	this->mNode = static_cast<u16>(node);
	this->mAlarm = 0;
	this->mWebTimer = 0;
	this->mWebs = 0;
	memset(&this->mLastPos, 0, sizeof(CVector));
	this->ParseScript(reinterpret_cast<u16*>(p + 1));
	this->SetState(STATE_START);
}

// @Ok
// 0x805C1C50. field_2A8 bit 0x8000000 says that it moves.
void CSm2RollingDrone::AI(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	this->RunTimer(&this->field_1A4);
	i32 ground = Utils_GetGroundHeight(&this->mPos, 0, 0x200, 0);
	if (ground == -1)
		this->Down();
	else
		this->mPos.vy = ground - (this->field_21E << 12);
	this->field_2A8 &= ~0x8000000;

	if (!this->RunTimer(&this->mAlarm))
	{
		if ((this->State() == STATE_IDLE || this->State() == STATE_PATROL)
				&& this->mPlayerDist < this->Range() && !player->field_57C && !this->field_1A4
				&& !rollBlocked(&this->mPos, &player->mPos))
		{
			this->SetState(STATE_CHASE);
			SFX_PlayPos(0x82EF, &this->mPos, 0);
			this->mAlarm = ALARM_TIME;
			this->CleanUpAIProcList(1);
		}
		else
			this->mAlarm = Rnd(0x3C);
	}
	// the heat from the terminal stops them, also one that is going down
	if (Sm2_GetTemperature() > TOO_HOT && this->State() != STATE_IDLE)
		this->SetState(STATE_IDLE);

	switch (this->State())
	{
		case STATE_START:
			this->mLastPos = this->mPos;
			this->SetState(STATE_PATROL);
			break;
		case STATE_IDLE:
			this->field_310 = 0;
			break;
		case STATE_PATROL:
			this->field_310 = 0;
			this->Patrol();
			break;
		case STATE_CHASE:
			this->field_310 = this->mPlayerDist <= RANGE ? 100 : 0;
			this->Chase();
			break;
		case STATE_SHOOT:
			this->field_310 = 100;
			this->Shoot();
			break;
		case STATE_PULLED:
			this->field_310 = 100;
			this->Pulled();
			break;
		case STATE_WEBBED:
			this->field_310 = 100;
			this->Webbed();
			break;
		case STATE_DOWN:
			this->field_310 = 0;
			explode(this);
			return;
	}
	this->ReadMessages();
	this->RunProcs();

	// 0x805C2140
	if (rollBlocked(&this->mLastPos, &this->mPos))
		explode(this);
	this->mLastPos = this->mPos;
	M3d_BuildTransform(this);
}

// @NotOk
// 0x805C1F44. A taser web kills it when it is charged enough (its value is
// over 199). We do not know that value yet, so every taser web does.
void CSm2RollingDrone::ReadMessages(void)
{
	if (!this->pMessage)
		return;
	for (CMessage* m = this->pMessage; m; m = m->mNext)
	{
		if (this->State() != STATE_DOWN)
		{
			if (m->field_14 == MESSAGE_PULLED)
			{
				if (this->State() != STATE_PULLED)
					this->SetState(STATE_PULLED);
			}
			else if (m->field_14 == MESSAGE_WEBBED)
			{
				this->mWebTimer = WEB_TIME;
				if (this->State() != STATE_WEBBED)
					this->SetState(STATE_WEBBED);
				if (Mem_RecoverPointer(&this->field_104) && Sm2_GetSpecialWeb() == 2)
					this->Down();
				if (++this->mWebs > WEBS_TO_KILL)
					this->Down();
			}
			else if (m->field_14 == MESSAGE_DROP_WEB)
				this->ReleaseWeb(&this->field_104);
			else if (m->field_14 == MESSAGE_DROP_TRAP)
				this->ReleaseWeb(&this->field_10C);
		}
		m->field_10 |= 1;
	}
	this->CleanUpMessages(0, 0);
}

// @Ok
// 0x805C2280
i32 CSm2RollingDrone::Hit(SHitInfo* info)
{
	if (this->TakeHit(info))
		this->mHealth -= info->field_8;
	if (this->mHealth <= 0)
		this->SetState(STATE_DOWN);
	return 1;
}

// @Ok
// 0x805C233C
i32 CSm2RollingDrone::PathClear(void)
{
	CVector side;
	partPosition(&side, this, 2);
	if (rollBlocked(&side, &this->field_240))
		return 0;
	partPosition(&side, this, 6);
	return !rollBlocked(&side, &this->field_240);
}

// @Ok
// 0x805C2400
void CSm2RollingDrone::Patrol(void)
{
	this->field_2A8 |= 0x8000000;
	if (this->dumbAssPad == 0)
	{
		if (this->field_1F4 >= 0)
		{
			Trig_GetPosition(&this->field_240, this->field_1F4);
			if (this->PathClear())
			{
				SMoveToInfo info;
				info.field_0 = this->field_240;
				info.field_C = Utils_GetValueFromDifficultyLevel(0x40, 0x60, 0x80, 0x80);
				info.field_10 = 0x1E;
				info.field_14 = 0x10;
				new CAIProc_MoveTo(this, &info, 1);
				this->dumbAssPad++;
				return;
			}
		}
	}
	else
	{
		if (this->dumbAssPad != 1 || !(this->field_288 & 1))
			return;
		this->field_288 &= ~1;
		if (this->GetNextWaypoint())
		{
			this->dumbAssPad = 0;
			return;
		}
	}
	this->CleanUpAIProcList(1);
	this->SetState(STATE_IDLE);
}

// @Ok
// 0x805C2548. Stays between 0x200 and 0x400 from the player and shoots.
void CSm2RollingDrone::Chase(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	CSVector aim;
	memset(&aim, 0, sizeof(aim));
	if (static_cast<u32>(this->DistanceToPlayer(0)) > this->Range() || this->field_1A4
			|| player->field_57C)
	{
		this->SetState(STATE_PATROL);
		return;
	}
	if (this->mPlayerDist - 0x200 <= 0x200)
	{
		Utils_CalcAim(&aim, &this->mPos, &player->mPos);
		this->YawTowards(aim.vy, 0x1E);
		if (this->mAngles.vy != aim.vy)
			this->field_2A8 |= 0x8000000;
		if (Rnd(100) <= 2)
			this->SetState(STATE_SHOOT);
		return;
	}
	CVector away = this->mPos - player->mPos;
	normalize(&away);
	this->field_240 = away * 0x300 + player->mPos;
	this->field_240.vy = this->mPos.vy;
	if (!this->PathClear())
	{
		this->SetState(STATE_PATROL);
		return;
	}
	Utils_CalcAim(&aim, &this->mPos, &this->field_240);
	this->YawTowards(aim.vy, 0x1E);
	CVector step;
	memset(&step, 0, sizeof(step));
	Utils_GetVecFromMagDir(&step, Utils_GetValueFromDifficultyLevel(0x40, 0x60, 0x80, 0x80),
			&this->mAngles);
	step >>= 4;
	this->mPos += step * this->field_80;
	this->field_2A8 |= 0x8000000;
}

// @Ok
// 0x805C28D8 and 0x805C275C
void CSm2RollingDrone::Shoot(void)
{
	if (!G_MECHLIST_PLAYER->field_1AC)
	{
		CVector from;
		partPosition(&from, this, Rnd(2) == 0 ? 4 : 5);
		for (i32 i = 0; i < 2; i++)
			new CSm2DroneRocket(&from, &G_MECHLIST_PLAYER->mPos,
					Utils_GetValueFromDifficultyLevel(10, 0xC, 0xF, 0x14));
		SFX_PlayPos(0x82F4, &this->mPos, 0);
	}
	this->SetState(STATE_CHASE);
}

// @Ok
// 0x805C29AC
void CSm2RollingDrone::Pulled(void)
{
	if (this->dumbAssPad == 0)
	{
		this->Neutralize();
		if (this->field_2A8 & 8)
			return;
		this->dumbAssPad++;
	}
	else if (this->dumbAssPad == 1)
	{
		this->mVel = G_MECHLIST_PLAYER->mPos - this->mPos;
		normalize(&this->mVel);
		this->mVel *= 4;
		this->field_1F8 = 0x10;
		this->mHealth -= Utils_GetValueFromDifficultyLevel(0x20, 0x10, 8, 4);
		if (this->mHealth <= 0)
			this->SetState(STATE_DOWN);
		else
			this->dumbAssPad++;
	}
	else
	{
		this->mPos += this->mVel * this->field_80;
		if (this->RunTimer(&this->field_1F8))
			return;
		this->DropWebs();
		this->SetState(STATE_PATROL);
		memset(&this->mVel, 0, sizeof(CVector));
	}
}

// @Ok
// 0x805C2B70
void CSm2RollingDrone::Webbed(void)
{
	if (this->RunTimer(&this->mWebTimer))
		return;
	this->DropWebs();
	this->SetState(STATE_PATROL);
	this->mWebs = 0;
}

// ----------------------------------------------------------------------- 412

class CSm2SentryItem : public CBaddy
{
	public:
		CSm2SentryItem(i16* pData, i32 node);
		virtual ~CSm2SentryItem(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo*);

		i32 mSent;
};

// @Ok
// 0x805C2C8C. The radius is the one of the largest part and a quarter more.
// The PS1 code also adds how far away the part is, but as units to a 20.12
// number, so that adds nothing.
CSm2SentryItem::CSm2SentryItem(i16* pData, i32 node)
{
	char* name = reinterpret_cast<char*>(this->SquirtAngles(this->SquirtPos(pData)));
	this->InitItem(name);
	char* end = name + strlen(name) + 1;
	u16* script = reinterpret_cast<u16*>((reinterpret_cast<u32>(end) + 1) & ~1u);

	i32 radius = this->mRMinor;
	SPSXRegion* region = &PSXRegion[this->mRegion];
	i32 parts = region->pSuper ? region->NumParts : 0;
	for (i32 i = 1; i < parts; i++)
	{
		i32 reach = region->ppModels[i]->Radius >> 12;
		if (radius < reach)
			radius = reach;
	}
	this->mRMinor = static_cast<u16>(radius * 5 >> 2);

	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->mType = TYPE_ITEM;
	this->mNode = static_cast<u16>(node);
	this->field_2A8 |= 0x200;
	this->mCBodyFlags |= 0x10;
	this->RunAnim(0, 0, -1);
	this->mHealth = 1;
	this->mSent = 0;
	this->ParseScript(script);
}

// @Ok
// 0x805C2E34
CSm2SentryItem::~CSm2SentryItem(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
}

// @Ok
// 0x805C2F7C
void CSm2SentryItem::AI(void)
{
	if (this->pMessage)
		this->CleanUpMessages(1, 0);
	if (this->mAnimFinished)
		this->RunAnim(0, 0, -1);
	M3d_BuildTransform(this);

	if (this->field_31C.bothFlags != 1 && Mem_RecoverPointer(&this->field_104))
	{
		this->field_31C.bothFlags = 1;
		this->dumbAssPad = 0;
	}
	if (this->field_31C.bothFlags == 1)
	{
		this->field_1F8 += this->field_80;
		if (this->field_1F8 > 0xB4)
		{
			CBit* web = reinterpret_cast<CBit*>(Mem_RecoverPointer(&this->field_104));
			if (web)
				web->Die();
			this->field_31C.bothFlags = 0;
			this->dumbAssPad = 0;
			this->field_1F8 = 0;
		}
	}
	if (this->mInputFlags & 1)
	{
		SHitInfo hit;
		memset(&hit, 0, sizeof(hit));
		hit.field_0 = 4;
		hit.field_8 = static_cast<u16>(this->mHealth);
		this->Hit(&hit);
	}
}

// @Ok
// 0x805C2ED8
i32 CSm2SentryItem::Hit(SHitInfo* info)
{
	if (this->mHealth <= 0)
		return 0;
	if ((info->field_0 & 2) && info->field_4 == 7)
		info->field_8 = static_cast<u16>(this->mHealth);
	if (info->field_0 & 4)
	{
		this->mHealth -= info->field_8;
		if (this->mHealth <= 0)
		{
			Exp_Big3DExplosion(&this->mPos);
			if (!this->mSent)
			{
				this->mSent = 1;
				Trig_SendPulse(Trig_GetLinksPointer(this->mNode));
			}
			this->CBaddy::Die(0);
		}
	}
	return 1;
}

// @Ok
CBody* Sm2_CreateDrone(i16* pData, i32 node, i32 type)
{
	return new CSm2Drone(pData, node, type);
}

// @Ok
CBody* Sm2_CreateRollingDrone(i16* pData, i32 node)
{
	return new CSm2RollingDrone(pData, node);
}

// @Ok
CBody* Sm2_CreateSentryItem(i16* pData, i32 node)
{
	return new CSm2SentryItem(pData, node);
}
