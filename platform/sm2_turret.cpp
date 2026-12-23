#include "sm2_turret.h"
#include "sm2_beams.h"
#include "sm2_script.h"
#include "sm2_objects.h"

#include <cstring>

#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/bit2.h"
#include "../src/chopper.h"
#include "../src/exp.h"
#include "../src/m3dcolij.h"
#include "../src/m3dutils.h"
#include "../src/m3dzone.h"
#include "../src/mem.h"
#include "../src/message.h"
#include "../src/ps2funcs.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2m3d.h"
#include "../src/spidey.h"
#include "../src/trig.h"
#include "../src/turret.h"
#include "../src/utils.h"

// The turrets were rewritten for the second game: other models and poses, a
// range and turn limits from the object script, and they can be webbed up.
// So this is a class of its own next to CTurret in src/turret.cpp.

enum
{
	TYPE_LASER = 325,
	TYPE_MACHINE_GUN = 332,
	TYPE_LARGE = 351
};

enum
{
	PATTERN_WAIT = 0,
	PATTERN_AIM = 1,
	PATTERN_FIRE = 2
};

const i32 RANGE = 0x1194;
const u32 WEBS_TO_STOP = 8;

// hook points (0x80722508, 0x8072252C, 0x80722550): count, then x y z part
static i16 gLaserHooks[] = { 0, 4, 0, -2848, 0, 0, 7, -7, -3143, 1,
	0, 0, 0, 0, 0, 0, 0, 1 };
static i16 gLargeHooks[] = { 0, 4, 0, 0, 0, 0, 0, 0, 0, 1,
	0, 0, 0, 0, 0, 0, 0, 1 };
static i16 gGunHooks[] = { 0, 5, 0, -2848, 0, 1, 7, -7, -3143, 6,
	0, 0, 0, 1, 0, 0, 0, 6, 0, 0, 1000, 0 };

// joint links (0x8072257C, 0x80722598, 0x807225B4)
static i16 gLaserPose[] = { 0, 2, 0, -1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0 };
static i16 gLargePose[] = { 0, 2, 0, -1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0 };
static i16 gGunPose[] = { 0, 7,
	1, -1, 0, 0, 0, 0,
	0, 1, 0, 0, 0, 0,
	2, 0, 0, 0, 0, 0,
	3, 2, 0, 0, 0, 0,
	5, 1, 0, 0, 0, 0,
	6, 5, 0, 0, 0, 0,
	8, 6, 0, 0, 0, 0 };

// @Ok
static const char* modelOf(i32 type)
{
	if (type == TYPE_MACHINE_GUN)
		return "mgun";
	return type == TYPE_LARGE ? "lturret" : "turret";
}

class CSm2Turret : public CBaddy
{
	public:
		CSm2Turret(i16* pData, i32 node, i32 type);
		virtual ~CSm2Turret(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo*);
		virtual void DeleteStuff(void);
		virtual int ExecuteCommand(u16 command);

	private:
		void ReadMessages(void);
		void TaserSparks(void);
		void ChooseSweep(void);
		void Pattern(void);
		void Aim(void);
		void FireLaser(void);
		void FireGun(void);

		CVector mSweepStart;
		CVector mSweepStep;
		CVector mTarget;
		i32 mSweepTime;
		i32 mTimer;
		i32 mOn;
		i32 mCanAim;
		i32 mRange;
		i32 mTurnLimit;
		i32 mTiltLimit;
		u32 mWebs;
		i32 mWebTimer;
		u32 mSound;
		CSVector mGun;
		CSVector mGunVel;
		CSVector mGunAcc;
		SHandle mLaser;
};

// @Ok
// 0x80720E2C
CSm2Turret::CSm2Turret(i16* pData, i32 node, i32 type)
{
	if (Trig_GetLevelId() == 0x502)
		type = TYPE_LARGE;
	i16* script = this->SquirtAngles(this->SquirtPos(pData));
	this->mNode = static_cast<u16>(node);
	this->mType = static_cast<u16>(type);
	this->dumbAssPad = PATTERN_WAIT;
	this->InitItem(modelOf(type));

	memset(&this->mSweepStart, 0, sizeof(CVector));
	memset(&this->mSweepStep, 0, sizeof(CVector));
	memset(&this->mTarget, 0, sizeof(CVector));
	memset(&this->mGun, 0, sizeof(CSVector));
	memset(&this->mGunVel, 0, sizeof(CSVector));
	memset(&this->mGunAcc, 0, sizeof(CSVector));
	memset(&this->mLaser, 0, sizeof(SHandle));
	this->mTimer = 0;
	this->mCanAim = 0;
	this->mWebs = 0;
	this->mWebTimer = 0;
	this->mSound = 0;
	this->mRange = 0x800;

	if (type == TYPE_MACHINE_GUN)
	{
		M3dUtils_ReadHooksPacket(this, gGunHooks);
		this->field_21E = 0x61;
		this->mRMinor = 0xC4;
		this->mTurnLimit = 0x400;
		this->mTiltLimit = 0x155;
		this->mOn = 0;
		this->mSweepTime = 30;
	}
	else
	{
		M3dUtils_ReadHooksPacket(this, type == TYPE_LARGE ? gLargeHooks : gLaserHooks);
		this->field_21E = type == TYPE_LARGE ? 0x23 : 0xAA;
		this->mRMinor = 0x80;
		this->mTurnLimit = 0x1000;
		this->mTiltLimit = 0x1000;
		this->mOn = 1;
		this->mSweepTime = 90;
	}
	this->field_2A8 |= 0x200;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->mAngFric.vx = 2;
	this->mAngFric.vy = 2;
	this->mAngFric.vz = 2;
	this->RunAnim(0, 0, -1);

	i32 ground = Utils_GetGroundHeight(&this->mPos, 0x100, 0x1000, 0);
	if (ground != -1)
		this->mPos.vy = ground - (this->field_21E << 12);

	this->field_24C = script;
	this->field_20C = 1;
	this->ParseScript(reinterpret_cast<u16*>(script));
}

// @Ok
void CSm2Turret::DeleteStuff(void)
{
	CTurretLaser* laser = reinterpret_cast<CTurretLaser*>(Mem_RecoverPointer(&this->mLaser));
	if (laser)
	{
		delete laser;
		this->mLaser.pWhatever = 0;
	}
	if (this->mSound)
	{
		SFX_Stop(this->mSound);
		this->mSound = 0;
	}
}

// @Ok
CSm2Turret::~CSm2Turret(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->DeleteStuff();
}

// @Ok
// 0x80721080
int CSm2Turret::ExecuteCommand(u16 command)
{
	i32* value;
	switch (command)
	{
		case 0x4714: value = &this->mRange; break;
		case 0x4715: value = &this->mTurnLimit; break;
		case 0x4716: value = &this->mTiltLimit; break;
		default:
			return CBaddy::ExecuteCommand(command);
	}
	*value = static_cast<u16>(*this->field_24C++);
	return 1;
}

// @Ok
// inside of 0x80721384
void CSm2Turret::TaserSparks(void)
{
	Bit_SetSparkTrajectory(&this->mAngles);
	CSVector cone;
	cone.vx = 0x400;
	cone.vy = -0x1000;
	cone.vz = 0x400;
	Bit_SetSparkTrajectoryCone(&cone);
	Bit_SetSparkSize(1);
	Bit_SetSparkRGB(0xF7, 0xF8, 0);
	Bit_SetSparkFadeRGB(2, 2, 0);
	G_TOTALBITUSAGE = 0;
	for (i32 i = 0; i < 0x32; i++)
		new CSpark(this->mPos, 0x20, 0x2000, 0x20);
	G_TOTALBITUSAGE = 1;
}

// @NotOk
// 0x80721384. Messages 0x15 and 0x16 switch the gun on and off, message 5 is
// web that hit it. A laser turret goes down only from taser web. That web has
// no class of its own here yet, so the type comes from the player.
void CSm2Turret::ReadMessages(void)
{
	if (!this->pMessage)
		return;
	for (CMessage* m = this->pMessage; m; m = m->mNext)
	{
		if (m->field_14 == 0x15)
			this->mOn = 1;
		else if (m->field_14 == 0x16)
			this->mOn = 0;
		else if (m->field_14 == 5)
		{
			CItem* web = reinterpret_cast<CItem*>(Mem_RecoverPointer(&this->field_104));
			i32 taser = web && Sm2_GetSpecialWeb() == 2;
			if (web && (this->mType == TYPE_MACHINE_GUN || taser))
			{
				this->mWebs++;
				this->mWebTimer = this->mWebs * 30;
				if (this->mWebs >= WEBS_TO_STOP && !(this->field_218 & 0x80))
				{
					this->mCBodyFlags &= ~0x10;
					this->field_2A8 |= 0x10000;
					this->field_218 |= 0x80;
					this->SendDeathPulse();
					this->field_2A8 |= 0x4000;
					if (taser)
					{
						this->TaserSparks();
						reinterpret_cast<CBit*>(web)->Die();
					}
				}
			}
			else if (web)
				reinterpret_cast<CBit*>(web)->Die();
		}
		else
			continue;
		m->field_10 |= 1;
	}
	this->CleanUpMessages(1, 0);
}

// @Ok
// 0x80721874. The burst goes from one side of the player to the other.
void CSm2Turret::ChooseSweep(void)
{
	CVector aim = G_MECHLIST_PLAYER->mPos;
	aim.vy += 600;
	CVector delta = (aim - this->mPos) >> 12;
	VECTOR dir;
	dir.vx = delta.vx;
	dir.vy = delta.vy;
	dir.vz = delta.vz;
	VectorNormal(&dir, &dir);
	CVector perpA, perpB;
	memset(&perpA, 0, sizeof(perpA));
	memset(&perpB, 0, sizeof(perpB));
	Utils_CalcPerps(reinterpret_cast<CVector*>(&dir), &perpA, &perpB);
	i32 angle = Rnd(0x1000) & 0xFFF;
	CVector side = Sine(angle) * ((perpA * 0xC0) >> 12) + Cosine(angle) * ((perpB * 0xC0) >> 12);
	this->mSweepStart = aim + side;
	// the other end is on the opposite side, half a turn further
	this->mSweepStep = (side * -2) / this->mSweepTime;
}

// @Ok
// 0x80721E44
void CSm2Turret::Pattern(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!player || !this->mOn || (this->field_218 & 0x80) || player->field_57C)
	{
		this->dumbAssPad = PATTERN_WAIT;
		this->mCanAim = 0;
		return;
	}
	if (this->dumbAssPad == PATTERN_WAIT)
	{
		this->RunTimer(&this->mTimer);
		this->mTarget = player->mPos;
		if (this->mCanAim && !this->mTimer && this->DistanceToPlayer(0) < RANGE
				&& Utils_LineOfSight(&this->mPos, &player->mPos, 0, 0))
		{
			this->ChooseSweep();
			this->dumbAssPad = PATTERN_AIM;
			this->mTimer = 20;
		}
	}
	else if (this->dumbAssPad == PATTERN_AIM)
	{
		this->mTarget = this->mSweepStart;
		if (!this->RunTimer(&this->mTimer))
		{
			this->Baddy_SendSignal();
			this->dumbAssPad = PATTERN_FIRE;
		}
	}
	else
	{
		this->mTarget = this->mSweepStart + this->mSweepStep * this->mTimer;
		this->mTimer += this->field_80;
		if (this->mTimer > this->mSweepTime)
		{
			if (this->mType == TYPE_MACHINE_GUN)
				this->mTimer = Utils_GetValueFromDifficultyLevel(90, 60, 45, 30);
			else
				this->mTimer = 130;
			this->dumbAssPad = PATTERN_WAIT;
		}
	}
	this->Aim();
}

// @Ok
// 0x80721B8C. The range is three times as long while a laser is on the player.
void CSm2Turret::Aim(void)
{
	this->mCanAim = 0;
	i32 distance = Utils_CrapDist(this->mTarget, this->mPos);
	i32 range = Sm2_GetLaserOnPlayer() ? this->mRange * 3 : this->mRange;
	if (distance > range || distance < 300)
	{
		memset(&this->mGunVel, 0, sizeof(CSVector));
		memset(&this->mGunAcc, 0, sizeof(CSVector));
		return;
	}
	CVector target = this->mTarget;
	if (this->dumbAssPad == PATTERN_FIRE && this->mType == TYPE_MACHINE_GUN)
	{
		target.vx += (100 - Rnd(200)) << 12;
		target.vy += (100 - Rnd(200)) << 12;
		target.vz += (100 - Rnd(200)) << 12;
	}
	CVector hook;
	memset(&hook, 0, sizeof(hook));
	M3dUtils_GetHookPosition(reinterpret_cast<VECTOR*>(&hook), this, 1);
	CSVector aim;
	memset(&aim, 0, sizeof(aim));
	Utils_CalcAim(&aim, &hook, &target);
	i32 turn = (aim.vy - this->mAngles.vy) & 0xFFF;
	if (turn > this->mTurnLimit && turn < 0x1000 - this->mTurnLimit)
		aim.vy = 0;
	else
	{
		aim.vy = static_cast<i16>(turn);
		if (aim.vx > this->mTiltLimit && aim.vx < 0x1000 - this->mTiltLimit)
			aim.vx = 0;
		else
			this->mCanAim = 1;
	}
	Utils_TurnTowards(this->mGun, &this->mGunVel, &this->mGunAcc, aim, 25);

	if (this->mpJoints)
	{
		SJoint* gun = &this->mpJoints[this->mType == TYPE_MACHINE_GUN ? 4 : 1];
		gun->Angles.vy = this->mGun.vy;
		gun->Angles.vx = this->mGun.vx;
	}
	this->mGun += this->mGunVel;
	this->mGun.Mask();
	this->mGunVel += this->mGunAcc;
	this->mGunVel %= this->mAngFric;
	this->mGunVel.KillSmall();
}

// @Ok
// 0x80722260
void CSm2Turret::FireLaser(void)
{
	if (this->dumbAssPad != PATTERN_FIRE)
	{
		this->DeleteStuff();
		return;
	}
	CTurretLaser* laser = reinterpret_cast<CTurretLaser*>(Mem_RecoverPointer(&this->mLaser));
	if (!laser)
	{
		laser = new CTurretLaser();
		this->mLaser = Mem_MakeHandle(laser);
		if (!this->mSound)
			this->mSound = SFX_PlayPos(0x8014, &this->mPos, 0);
	}
	CSVector dir;
	dir.vx = this->mGun.vx;
	dir.vy = static_cast<i16>(this->mGun.vy + this->mAngles.vy);
	dir.vz = 0;
	SHook hook;
	hook.Part.vx = 0;
	hook.Part.vy = 0;
	hook.Part.vz = -2300;
	hook.Offset = 1;
	CVector from;
	memset(&from, 0, sizeof(from));
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&from), this, &hook);
	laser->SetPos(&from, &dir);
}

// @Ok
// 0x8072206C, one bullet per frame while it fires.
void CSm2Turret::FireGun(void)
{
	if (this->dumbAssPad != PATTERN_FIRE)
	{
		this->DeleteStuff();
		return;
	}
	if (!this->mSound)
		this->mSound = SFX_PlayPos(0x81FB, &this->mPos, 0);
	CVector from;
	memset(&from, 0, sizeof(from));
	M3dUtils_GetHookPosition(reinterpret_cast<VECTOR*>(&from), this, 1);
	CSVector dir;
	dir.vx = this->mGun.vx;
	dir.vy = static_cast<i16>(this->mGun.vy + this->mAngles.vy);
	dir.vz = 0;
	CVector way;
	memset(&way, 0, sizeof(way));
	Utils_GetVecFromMagDir(&way, RANGE, &dir);
	CVector to = from + way;
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = from;
	line.EndCoords = to;
	M3dColij_InitLineInfo(&line);
	M3dZone_LineToItem(&line, 1);
	if (line.pItem)
		to = line.Position;
	new CGlowFlash(&from, 6, 255, 255, 255, 0, 255, 128, 0, 0, 7, 0, 1, 20, 32, 10, 16, 1, 1);
	if ((to - from).Length() == 0)
		return;
	CMachineGunBullet* bullet = new CMachineGunBullet(&from, &to);
	bullet->field_A4 = static_cast<i16>(this->field_1FC);
}

// @Ok
// 0x80721214
void CSm2Turret::AI(void)
{
	if (this->mInputFlags & 1)
	{
		this->mInputFlags &= ~1;
		this->mOn ^= 1;
	}
	this->RunTimer(&this->mWebTimer);
	if (this->mWebs && !this->mWebTimer && !(this->field_218 & 0x80))
	{
		CBit* web = reinterpret_cast<CBit*>(Mem_RecoverPointer(&this->field_104));
		if (web)
			web->Die();
		this->mWebs = 0;
	}
	this->ReadMessages();
	this->Pattern();
	if (this->mpJoints)
	{
		if (this->mType == TYPE_MACHINE_GUN)
			this->FireGun();
		else
			this->FireLaser();
	}
	this->mFlags |= 4;
	this->ApplyPose(this->mType == TYPE_MACHINE_GUN ? gGunPose
			: this->mType == TYPE_LARGE ? gLargePose : gLaserPose);
}

// What is left of a destroyed turret: the gun part flies off and the foot
// stays and smokes. hidden is the mask of the parts that are not drawn.
class CSm2TurretWreck : public CSuper
{
	public:
		CSm2TurretWreck(const CVector* pos, const CSVector* angles, i32 type, i32 isGun);
		virtual ~CSm2TurretWreck(void);
		virtual void AI(void);

		i32 mIsGun;
		i32 mTicks;
};

// @Ok
// 0x80720858 (gun) and 0x80720BB8 (foot)
CSm2TurretWreck::CSm2TurretWreck(const CVector* pos, const CSVector* angles, i32 type, i32 isGun)
{
	this->InitItem(modelOf(type));
	if (type == TYPE_MACHINE_GUN)
		this->field_194 = isGun ? 0xFFFFFFBF : 0xFFFFFFFD;
	else
		this->field_194 = isGun ? 0xFFFFFFFD : 0xFFFFFFFE;
	this->AttachTo(&G_CONTROL_BADDY_LIST);
	this->mCBodyFlags &= ~0x10;
	this->mRMinor = 0;
	this->mType = static_cast<u16>(type);
	this->mPos = *pos;
	this->mAngles = *angles;
	this->mIsGun = isGun;
	this->mTicks = 0;
	if (isGun)
	{
		this->mFric.vx = 12;
		this->mFric.vy = 12;
		this->mFric.vz = 12;
		this->mVel.vx = 0;
		this->mVel.vy = -0x20000;
		this->mVel.vz = 0;
		this->mAcc.vy = 0x1000;
		this->mAngVel.vx = static_cast<i16>(64 - Rnd(32));
		this->mAngVel.vy = static_cast<i16>(64 - Rnd(32));
	}
}

// @Ok
CSm2TurretWreck::~CSm2TurretWreck(void)
{
	this->DeleteFrom(&G_CONTROL_BADDY_LIST);
}

// @Ok
// 0x80720A48 and 0x80720D40
void CSm2TurretWreck::AI(void)
{
	this->mTicks += this->field_80;
	if (this->mIsGun)
	{
		if (this->mTicks >= 120)
		{
			this->Die();
			return;
		}
		for (i32 i = 0; i < this->field_80; i++)
		{
			this->mVel += this->mAcc;
			this->mVel %= this->mFric;
			this->mPos += this->mVel;
			this->mAngles += this->mAngVel;
		}
	}
	else if (this->mTicks < 300)
	{
		CVector from = this->mPos;
		from.vy += (this->mType == TYPE_LASER ? 10 : -40) << 12;
		Sm2_MakeSmoke(&from, 0xFFFFFF);
	}
	M3d_BuildTransform(this);
}

// @Ok
// 0x807215DC
i32 CSm2Turret::Hit(SHitInfo* info)
{
	if (static_cast<i16>(this->mHealth) <= 0 || !(info->field_0 & 4))
		return 1;
	this->mHealth -= info->field_8;
	if (static_cast<i16>(this->mHealth) > 0)
		return 1;

	CVector pos = this->mPos;
	pos.vy += 0x80000;
	char model[] = "expgrnd";
	new CWibbling3DExplosion(&pos, model, 1, 0, 2250, 800, 192, 2, 8, 0, 0);
	new CWibbling3DExplosion(&pos, model, 1, 0, 2250, 400, 128, 2, 10, 10, 8);
	new CWibbling3DExplosion(&pos, model, 1, 2, 2250, 400, 128, 2, 10, 10, 8);

	M3dUtils_GetHookPosition(reinterpret_cast<VECTOR*>(&pos), this, 1);
	new CSm2TurretWreck(&pos, &this->mAngles, this->mType, 1);
	new CSm2TurretWreck(&this->mPos, &this->mAngles, this->mType, 0);

	i32 level = Trig_GetLevelId();
	SFX_PlayPos(level == 0x502 || level == 0x505 ? 0x82A8 : 0x8288, &this->mPos, 0);
	CBit* web = reinterpret_cast<CBit*>(Mem_RecoverPointer(&this->field_104));
	if (web)
		web->Die();
	this->CBaddy::Die(0);
	return 1;
}

// @Ok
CBody* Sm2_CreateTurret(i16* pData, i32 node, i32 type)
{
	return new CSm2Turret(pData, node, type);
}
