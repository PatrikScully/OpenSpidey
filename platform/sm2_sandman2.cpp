#include "sm2_sandman2.h"
#include "sm2_boss.h"
#include "sm2_smoke.h"
#include "plat.h"

#include <cstring>

#include "../src/ai.h"
#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/camera.h"
#include "../src/exp.h"
#include "../src/l1a3bomb.h"
#include "../src/m3dcolij.h"
#include "../src/m3dzone.h"
#include "../src/manipob.h"
#include "../src/message.h"
#include "../src/panel.h"
#include "../src/ps2funcs.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2m3d.h"
#include "../src/ps2redbook.h"
#include "../src/shell.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/trig.h"
#include "../src/utils.h"

// Sandman comes back at the end of chapter 5, code module "sandman2". Dry he
// takes nearly no damage. A water spray (type 417) soaks him, then hits count
// in full until he melts.

enum
{
	TYPE_SANDMAN2 = 340,
	TYPE_CRATE = 401
};

const u16 FLAG_HIDDEN = 1;
const u16 FLAG_SCALED = 0x200;
const u16 FLAGS_LIT = 0x480;
const u16 BODY_CAN_HIT = 0x10;

// player states
const u32 PLAYER_HURT = 0x800000;
const u32 PLAYER_DOME = 0x20000000;

// the building site: the street and the pit
const i32 STREET = 0x70000;
const i32 PIT_FLOOR = -0xCD000;
const i32 PIT_LEDGE = -0x16E000;
const i32 ABOVE_HIM = -0x167FFF;

const i32 HOOK_LEFT = 6;
const i32 HOOK_RIGHT = 10;
const i32 HOOK_LEFT_ARM = 7;
const i32 HOOK_RIGHT_ARM = 11;
const i32 HURT_TICKS = 60;
const i32 HOLD_TICKS = 240;
const i32 SOAK_STEPS = 30;
const i32 GRAB_ARM_PARTS = 0x40;

// 0x800A5904
static const SLight SAND_LIGHT =
{
	{ { 0, -3500, -2869 }, { 0, -2896, 2896 }, { 0, 0, -4096 } }, 0,
	{ { 2432, 2016, 0 }, { 2320, 1520, 0 }, { 2000, 672, 0 } }, 0,
	{ 1312, 1264, 1984 }
};

// for the models that never change colour
static SLight gLight = SAND_LIGHT;

// @Bogus
static void setScale(CItem* item, i32 scale)
{
	item->mScale.vx = scale;
	item->mScale.vy = scale;
	item->mScale.vz = scale;
}

// @Bogus
static void addScale(CItem* item, i32 step)
{
	item->mScale.vx += step;
	item->mScale.vy += step;
	item->mScale.vz += step;
}

// @Bogus
static void addColour(SLight* light, i32 row, i32 step)
{
	for (i32 i = 0; i < 3; i++)
		light->ColorMatrix[row][i] += step;
}

// @Ok
static void sandSparks(CVector pos, const CSVector* angles, i32 count, i32 speed,
		i32 life, i32 coneY)
{
	CSVector cone;
	cone.vx = 0x400;
	cone.vy = static_cast<i16>(coneY);
	cone.vz = 0x400;
	Bit_SetSparkTrajectory(angles);
	Bit_SetSparkTrajectoryCone(&cone);
	Bit_SetSparkSize(1);
	Bit_SetSparkRGB(0xF7, 0xF8, 100);
	Bit_SetSparkFadeRGB(1, 1, 1);
	G_TOTALBITUSAGE = 0;
	for (i32 i = 0; i < count; i++)
		new CSpark(pos, speed, 0x2000, life);
	G_TOTALBITUSAGE = 1;
}

// @Bogus
static void hitPlayer(i32 flags, i32 kind, i32 damage, const CVector* direction)
{
	SHitInfo hit;
	memset(&hit, 0, sizeof(hit));
	hit.field_0 = static_cast<u8>(flags);
	hit.field_4 = kind;
	hit.field_8 = static_cast<i16>(damage);
	if (direction)
		hit.field_C = *direction;
	G_MECHLIST_PLAYER->Hit(&hit);
}

// @Bogus
static i32 playerHoldsWall(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	return player->field_AD4 && (player->field_8E8 || player->field_8E9);
}

// @Bogus
static i32 playerOnLedge(void)
{
	u32 above = G_MECHLIST_PLAYER->mPos.vy - PIT_LEDGE;
	return above < 2;
}

// @Ok
// The test that 0x8058224C and 0x80582A60 share: he stands on something high,
// and neither runs nor jumps nor swings.
static i32 playerStandsHigh(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (player->mPos.vy >= ABOVE_HIM)
		return 0;
	switch (player->field_E1C)
	{
		case 2:
		case 4:
		case 8:
		case 0x100:
		case 0x200:
		case 0x400:
			return 0;
		default:
			return 1;
	}
}

// @Ok
// The push that comes before a hit that throws the player.
static void pushPlayer(const CVector* from)
{
	CSVector aim;
	CVector push;
	Utils_CalcAim(&aim, const_cast<CVector*>(from), &G_MECHLIST_PLAYER->mPos);
	aim.vx = 0;
	Utils_GetVecFromMagDir(&push, 0x1000, &aim);
	push >>= 12;
	G_MECHLIST_PLAYER->PriorToVenomDistanceAttack(push);
}

// ------------------------------------------------------------- his models

// A model without a mind of its own. The list these are in runs before the
// one Sandman is in, so whoever moves one builds its transform too. Otherwise
// it is drawn one frame late.
class CSm2Sand : public CSuper
{
	public:
		CSm2Sand(const char* model, i32 node, i32 canHit, i32 isLit = 1);
		virtual ~CSm2Sand(void);
		virtual void AI(void);
};

// @Ok
// 0x80580D00 and the same lines in 0x80580114, 0x80580A6C and more
CSm2Sand::CSm2Sand(const char* model, i32 node, i32 canHit, i32 isLit)
{
	this->InitItem(model);
	this->AttachTo(&MiscList);
	if (isLit)
	{
		this->mFlags |= FLAGS_LIT;
		this->mpLight = &gLight;
		PSXRegion[this->mRegion].LowRes = 0;
	}
	this->mNode = static_cast<u16>(node);
	this->mRMinor = 5;
	if (!canHit)
		this->mCBodyFlags &= ~BODY_CAN_HIT;
}

// @Ok
// 0x80580DA4
CSm2Sand::~CSm2Sand(void)
{
	this->DeleteFrom(&MiscList);
}

// @Ok
// 0x80580E08
void CSm2Sand::AI(void)
{
	M3d_BuildTransform(this);
}

// The heap he sinks into. It gets wet with him.
class CSm2SandHeap : public CSm2Sand
{
	public:
		CSm2SandHeap(i32 node, const SLight* light)
			: CSm2Sand("sbase2", node, 1)
		{
			this->mLight = *light;
			this->mpLight = &this->mLight;
		}

		void Grow(i32 sign)
		{
			this->mScale.vx += sign * 0x80;
			this->mScale.vy += sign * 0x20;
			this->mScale.vz += sign * 0x80;
		}

		SLight mLight;
};

// The hammer that his arm turns into.
class CSm2SandHammer : public CSm2Sand
{
	public:
		CSm2SandHammer(const char* model, i32 node)
			: CSm2Sand(model, node, 0) {}
		virtual void AI(void);
};

// @Ok
// 0x805811B4
void CSm2SandHammer::AI(void)
{
	if (this->mAnimFinished)
		this->RunAnim(0, 0, -1);
	M3d_BuildTransform(this);
}

// The big hand that reaches for the player.
class CSm2SandHand : public CSm2Sand
{
	public:
		CSm2SandHand(i32 node);
		virtual void AI(void);
};

// @Ok
// 0x805811F8
CSm2SandHand::CSm2SandHand(i32 node)
	: CSm2Sand("sgrbhnd2", node, 0)
{
	this->mFlags |= FLAG_SCALED;
	setScale(this, 0x1000);
}

// @Ok
// 0x8058132C
void CSm2SandHand::AI(void)
{
	if (this->mAnim < 2)
	{
		if (this->mFrame <= 0x32)
			addScale(this, 0x9B);
	}
	else if (this->mAnim == 3 || (this->mAnim == 2 && this->mFrame >= 0x36))
		addScale(this, -0x136);
	M3d_BuildTransform(this);
}

// Sand that flies up where a hammer comes down.
class CSm2SandBurst : public CSm2Sand
{
	public:
		CSm2SandBurst(const CVector* pos, i32 node);
		virtual void AI(void);
};

// @Ok
// 0x80580E28
CSm2SandBurst::CSm2SandBurst(const CVector* pos, i32 node)
	: CSm2Sand("sburst", node, 0, 0)
{
	this->mHealth = 0;
	this->mPos = *pos;
	M3d_BuildTransform(this);
}

// @Ok
// 0x80580F2C
void CSm2SandBurst::AI(void)
{
	if (!this->mHealth)
		setScale(this, 0x400);
	else
	{
		addScale(this, 0x400);
		if (this->mHealth == 4 || this->mHealth == 5)
			sandSparks(this->mPos, &this->mAngles, 30, 0x40, 0x20, -0x1000);
	}
	this->mFlags |= FLAG_SCALED;
	if (++this->mHealth > 5)
		this->Die();
	M3d_BuildTransform(this);
}

// A spike that comes out of the heap when it reaches the player.
class CSm2SandSpike : public CSm2Sand
{
	public:
		CSm2SandSpike(const CVector* pos, i32 radius, i32 node);
		virtual void AI(void);

	private:
		i32 mGrows;
};

// @Ok
// 0x80580A6C
CSm2SandSpike::CSm2SandSpike(const CVector* pos, i32 radius, i32 node)
	: CSm2Sand("sspike", node, 0)
{
	i32 x = radius - Rnd(radius * 2);
	i32 z = radius - Rnd(radius * 2);
	this->mPos = *pos;
	this->mPos.vx += x << 12;
	this->mPos.vz += z << 12;
	this->mAngles.vx = static_cast<i16>(-z * 3);
	this->mAngles.vy = 0;
	this->mAngles.vz = static_cast<i16>(x * 3);
	this->mFlags |= FLAG_SCALED;
	setScale(this, 0x400);
	this->mGrows = 1;
	M3d_BuildTransform(this);
}

// @Ok
// 0x80580C3C
void CSm2SandSpike::AI(void)
{
	addScale(this, this->mGrows ? 0x100 : -0x100);
	if (this->mGrows)
		this->mGrows = this->mScale.vy < 0x1000;
	else if (this->mScale.vy <= 0x400)
		this->Die();
	M3d_BuildTransform(this);
}

// ------------------------------------------------------------ the long arm

class CSm2Sandman2;

// His arm shoots out in a straight line and comes back again.
class CSm2SandBlast : public CNonRenderedBit
{
	public:
		CSm2SandBlast(CSm2Sandman2* owner, const CVector* from, const CVector* to);
		virtual void Move(void);

	private:
		enum { SPLASH, FLY, RETURN };
		enum { STEPS = 7, MAX_AGE = 0x1F, MAX_PARTS = STEPS * MAX_AGE };

		void PlaceFist(const CVector* pos);
		i32 HitsWall(void) const;
		void Fly(void);
		void Return(void);

		CSm2Sandman2* mOwner;
		CSm2Sand* mFist;
		CSm2Sand* mParts[MAX_PARTS];
		i32 mCount;
		CVector mStart;
		CSVector mAim;
		i32 mSize;
		i32 mPhase;
		i32 mSplash;
};

// ---------------------------------------------------------------- Sandman

class CSm2Sandman2 : public CBaddy
{
	public:
		CSm2Sandman2(i16* pData, i32 node);
		virtual ~CSm2Sandman2(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo*);
		void ArmIsBack(void) { this->dumbAssPad++; }

	private:
		enum EState
		{
			START = 0,
			DECIDE = 1,
			HAMMER_LEFT = 2,
			HAMMER_RIGHT = 3,
			HAMMER_BOTH = 4,
			SINK = 5,
			RISE = 6,
			GO_AWAY = 7,
			COME_BACK = 8,
			WALK = 9,
			ROAR = 10,
			KNOCKED = 11,
			CHASE = 12,
			// left arm, then right arm, each one low, middle and high
			ARM_FIRST = 13,
			ARM_RIGHT = 16,
			ARM_LAST = 18,
			SOAKED = 19,
			GRAB_NEAR = 20,
			GRAB_FAR = 21,
			SLAM = 22,
			MISSED = 23,
			DEAD = 24
		};

		void Next(i32 state);
		void Look(i32 speed, i32 margin);
		void Stop(void);
		void Start(void);
		i32 Choose(void);
		void Hammer(void);
		void HammerBoth(void);
		void Sink(void);
		void Rise(void);
		void GoAway(void);
		void ComeBack(void);
		void Walk(void);
		void Roar(void);
		void Knocked(void);
		void Chase(void);
		void ShootArm(void);
		void Soaked(void);
		void Grab(void);
		void HoldPlayer(void);
		void LetGo(void);
		void Slam(void);
		void Missed(void);

		void LookForWater(void);
		void GetWetter(void);
		void HammerLands(CVector* pos, i32 hook, u32 crateRange);
		void HammerCry(void);
		i32 KnockFromWall(const CVector* pos);
		void DropHand(void);
		void DropHammer(void);
		void AvoidWalls(void);
		void DeathCamera(void);
		void Drizzle(void);
		void MoveModels(void);
		i32 IsClear(const CVector* from, const CVector* to);
		i32 SeesPlayerFrom(const CVector* from);
		i32 InPitArea(const CVector* pos);
		i32 PlayerInPit(void);
		i32 GroundAt(const CVector* pos);
		i32 NearestWaypoint(CVector* pos);

		i32 mHurtTimer;
		CVector mFirstWaypoint;
		CSm2SandHand* mHand;
		CSm2SandHammer* mHammer;
		CSm2SandHeap* mHeap;
		i32 mRageTimer;
		i32 mHoldTimer;
		i32 mTalkTimer;
		i32 mCryTimer;
		i32 mWantsRoar;
		i32 mWet;
		i32 mInSpray;
		i32 mHolds;
		i32 mFirstWetHit;
		i32 mChaseCount;
		i32 mStaggers;
		i32 mSoakStep;
		u32 mSplashSound;
		i32 mPlayerParts;
		void (*mPlayerCallback)(CPlayer*);
		SLight mLight;
};

// @Ok
// 0x80580408
CSm2SandBlast::CSm2SandBlast(CSm2Sandman2* owner, const CVector* from, const CVector* to)
{
	this->mOwner = owner;
	this->mStart = *from;
	this->mPos = *from;
	Utils_CalcAim(&this->mAim, const_cast<CVector*>(from), const_cast<CVector*>(to));
	CVector way = (*to - *from) >> 12;
	VectorNormal(reinterpret_cast<VECTOR*>(&way), reinterpret_cast<VECTOR*>(&way));
	this->mVel = way * 50;
	this->mFist = 0;
	this->mCount = 0;
	this->mSize = 0x1000;
	this->mPhase = FLY;
	this->mSplash = 0;
}

// @Bogus
void CSm2SandBlast::PlaceFist(const CVector* pos)
{
	if (pos)
		this->mFist->mPos = *pos;
	setScale(this->mFist, this->mSize >> 1);
	M3d_BuildTransform(this->mFist);
}

// @Ok
// 0x80580A04
i32 CSm2SandBlast::HitsWall(void) const
{
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = this->mStart;
	line.EndCoords = this->mPos;
	M3dColij_InitLineInfo(&line);
	M3dZone_LineToItem(&line, 1);
	return line.pItem != 0;
}

// @Ok
// phase 1 of 0x80580584
void CSm2SandBlast::Fly(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->mAge >= MAX_AGE)
	{
		this->mPhase = SPLASH;
		return;
	}
	for (i32 i = 0; i < STEPS; i++)
	{
		this->mPos += this->mVel;
		if (Utils_CrapDist(this->mPos, player->mPos) < 100)
		{
			this->mPhase = SPLASH;
			if (player->field_E1C == PLAYER_HURT || player->field_E1C == PLAYER_DOME)
				return;
			pushPlayer(&this->mOwner->mPos);
			CVector push;
			push.vx = this->mVel.vx >> 12;
			push.vy = 0;
			push.vz = this->mVel.vz >> 12;
			VectorNormal(reinterpret_cast<VECTOR*>(&push), reinterpret_cast<VECTOR*>(&push));
			hitPlayer(0xE, 0x1E, 15, &push);
			return;
		}
		if (this->mCount >= MAX_PARTS || this->HitsWall())
		{
			this->mPhase = SPLASH;
			return;
		}
		// 0x80580114
		CSm2Sand* part = new CSm2Sand("sblast2", this->mOwner->mNode, 0);
		part->mPos = this->mPos;
		part->mAngles = this->mAim;
		part->mFlags |= FLAG_SCALED;
		setScale(part, this->mSize);
		M3d_BuildTransform(part);
		this->mParts[this->mCount++] = part;
		CVector next = this->mPos + this->mVel;
		this->PlaceFist(&next);
		this->mSize += 0x40;
	}
}

// @Ok
// phase 2 of 0x80580584
void CSm2SandBlast::Return(void)
{
	for (i32 i = 0; i < STEPS; i++)
	{
		if (!this->mCount)
		{
			this->mFist->Die();
			this->mOwner->ArmIsBack();
			this->Die();
			return;
		}
		CSm2Sand* part = this->mParts[--this->mCount];
		part->mFlags |= FLAG_HIDDEN;
		part->Die();
		this->PlaceFist(&this->mPos);
		this->mSize -= 0x40;
		this->mPos -= this->mVel;
	}
}

// @Ok
// 0x80580584
void CSm2SandBlast::Move(void)
{
	if (++this->mAge == 1)
	{
		// 0x805802B0
		this->mFist = new CSm2Sand("sburst3", this->mOwner->mNode, 0, 0);
		this->mFist->mFlags |= FLAG_SCALED;
		this->mFist->mAngles = this->mAim;
		this->PlaceFist(&this->mPos);
	}
	// every part does this on the PS1 (0x8058027C)
	if (this->mCount)
		M3d_PreprocessWibblyTextures(this->mParts[0]->mRegion);

	switch (this->mPhase)
	{
		case FLY:
			this->Fly();
			break;
		case SPLASH:
			if (++this->mSplash < 4)
			{
				this->mSize += 0x600;
				this->PlaceFist(0);
				break;
			}
			this->mPos += this->mVel;
			this->mSize = 0x1000;
			this->mPhase = RETURN;
			break;
		case RETURN:
			this->Return();
			break;
	}
}

// @Ok
// 0x80581440
CSm2Sandman2::CSm2Sandman2(i16* pData, i32 node)
{
	i16* script = this->SquirtAngles(this->SquirtPos(pData));
	this->InitItem("sandman2");
	this->mFlags |= FLAGS_LIT;
	this->mLight = SAND_LIGHT;
	this->mpLight = &this->mLight;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->field_21E = 0xAA;

	u16* links = Trig_GetLinksPointer(node);
	for (i32 i = 1; i <= links[0]; i++)
		if (*G_OFFSETLIST[links[i]] == 3)
			this->field_1F4 = links[i];

	this->mRMinor = 0x7D;
	this->field_216 = 0x20;
	this->mType = TYPE_SANDMAN2;
	this->mNode = static_cast<u16>(node);
	this->field_230 = 0;
	this->mPushVal = 0x40;
	this->field_2A8 |= 0x10201;
	this->mHealth = static_cast<i16>(Utils_GetValueFromDifficultyLevel(900, 1200, 1650, 1900));
	this->ParseScript(reinterpret_cast<u16*>(script));
	Panel_CreateHealthBar(this, TYPE_SANDMAN2);

	static const i16 box[6] = { 0x2DA, -0x2DA, 200, -200, 0x2DA, -0x2DA };
	SModel* model = PSXRegion[this->mRegion].ppModels[0];
	model->Radius = 0x2DA000;
	memcpy(&model->Box, box, sizeof(box));
	this->Next(START);
}

// @Ok
// 0x80581628
CSm2Sandman2::~CSm2Sandman2(void)
{
	if (this->mHolds && G_MECHLIST_PLAYER)
		this->LetGo();
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	Panel_DestroyHealthBar();
	gBossRelated = 0;
}

// @Bogus
void CSm2Sandman2::Next(i32 state)
{
	this->field_31C.bothFlags = state;
	this->dumbAssPad = 0;
}

// @Bogus
void CSm2Sandman2::Look(i32 speed, i32 margin)
{
	new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 0, speed, margin);
}

// @Bogus
void CSm2Sandman2::Stop(void)
{
	this->mVel.vx = 0;
	this->mVel.vy = 0;
	this->mVel.vz = 0;
}

// @Ok
// 0x80585220
i32 CSm2Sandman2::IsClear(const CVector* from, const CVector* to)
{
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = *from;
	line.EndCoords = *to;
	M3dColij_InitLineInfo(&line);
	// also sets off the trigger faces for impacts (byte 0x89 of the line)
	gSm2ImpactTriggers = 1;
	M3dZone_LineToItem(&line, 1);
	gSm2ImpactTriggers = 0;
	return line.pItem == 0;
}

// @Ok
// 0x805854B4
i32 CSm2Sandman2::SeesPlayerFrom(const CVector* from)
{
	CVector start = *from;
	start.vy = -0x44000;
	CVector end = G_MECHLIST_PLAYER->mPos;
	end.vy -= 0x32000;
	return this->IsClear(&start, &end);
}

// @Ok
// 0x805853F4. The waypoints are a ring. Takes the one next to the player from
// where he can be seen.
i32 CSm2Sandman2::NearestWaypoint(CVector* pos)
{
	i32 best = 100000;
	i32 found = 0;
	CVector point;
	// the PS1 code has no limit and trusts the level
	for (i32 i = 0; i < 64; i++)
	{
		this->GetNextWaypoint();
		Trig_GetPosition(&point, this->field_1F4);
		i32 distance = Utils_CrapXZDist(point, G_MECHLIST_PLAYER->mPos);
		if (distance < best && this->SeesPlayerFrom(&point))
		{
			found = 1;
			best = distance;
			*pos = point;
		}
		if (point.vx == this->mFirstWaypoint.vx)
			break;
	}
	return found;
}

// @Ok
// 0x805852A0 and 0x80585324
i32 CSm2Sandman2::InPitArea(const CVector* pos)
{
	if (pos->vx < -0x1937000 && pos->vx > -0x1FD1000
			&& pos->vz < 0x852000 && pos->vz > 0x1B9000)
		return 1;
	CVector unused;
	return G_MECHLIST_PLAYER->mPos.vy < -0x640000 && !this->NearestWaypoint(&unused);
}

// @Ok
// 0x805853A0
i32 CSm2Sandman2::PlayerInPit(void)
{
	return this->InPitArea(&G_MECHLIST_PLAYER->mPos)
			&& G_MECHLIST_PLAYER->mPos.vy > -0x186000;
}

// @Ok
// 0x80585370
i32 CSm2Sandman2::GroundAt(const CVector* pos)
{
	return this->InPitArea(pos) ? PIT_FLOOR : STREET;
}

// @Ok
// state 0 of 0x80581698
void CSm2Sandman2::Start(void)
{
	gBossRelated = reinterpret_cast<i32>(this);
	this->field_310 = 0;
	this->GetNextWaypoint();
	Trig_GetPosition(&this->mFirstWaypoint, this->field_1F4);
	this->mFirstWetHit = 1;
	this->mHoldTimer = HOLD_TICKS;
	this->Next(DECIDE);
}

// @Ok
// 0x8058224C
i32 CSm2Sandman2::Choose(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->mHealth < 1)
		return SINK;
	if (player->mHealth < 1)
		this->mWantsRoar = 1;
	if (this->mWet)
		return SOAKED;
	if (this->InPitArea(&player->mPos))
	{
		if (this->PlayerInPit())
			return SINK;
		Sm2_SpiderSense(90);
		return HAMMER_BOTH;
	}
	if (this->mWantsRoar)
		return ROAR;

	i32 distance = Utils_CrapXZDist(this->mPos, player->mPos);
	if (!this->SeesPlayerFrom(&this->mPos))
		return distance < 800 && playerStandsHigh() ? HAMMER_BOTH : SINK;

	if (this->mPlayerDist > 1000 && Rnd(100) < 33)
	{
		i32 whole = Utils_Dist(this->mPos, player->mPos);
		i32 flat = Utils_XZDist(&this->mPos, &player->mPos);
		i32 angle = whole ? Utils_ArcCos((flat << 12) / whole) : 0;
		i32 arm = Rnd(10) < 5 ? ARM_FIRST : ARM_RIGHT;
		if (angle < 0xAA)
			return arm;
		return angle < 0x2AA ? arm + 1 : arm + 2;
	}
	if (distance >= 3000)
		return SINK;
	if (distance >= 800)
		return WALK;
	if (playerStandsHigh())
		return HAMMER_BOTH;
	if (Rnd(10) < 5)
		return distance < 500 ? GRAB_NEAR : GRAB_FAR;
	return Rnd(10) < 5 ? HAMMER_LEFT : HAMMER_RIGHT;
}

// @Ok
// The words that go with a hammer in 0x80582564 and 0x80582A60.
void CSm2Sandman2::HammerCry(void)
{
	if (G_REDBOOK_BUSY)
		return;
	i32 pick = Rnd(17);
	if (pick < 9)
		Redbook_XAPlayPos(0x22, pick % 3 + 8, &this->mPos, 0x97);
	else if (pick == 11)
		Redbook_XAPlayPos(0x26, 1, &this->mPos, 0x97);
	else if (pick == 14)
		Redbook_XAPlayPos(0x26, 4, &this->mPos, 0x97);
}

// @Ok
// 0x80584ED8 and the parts around its calls
void CSm2Sandman2::HammerLands(CVector* pos, i32 hook, u32 crateRange)
{
	Sm2_HookPosition(pos, this, hook);
	pos->vy = STREET;
	CGrenadeWave* wave = new CGrenadeWave(pos, 200, 200, 0x50, 300, 10);
	wave->mAngle = 0x400;
	wave->mMask = -0x40;
	new CSm2SandBurst(pos, this->mNode);

	for (CBody* body = G_ENVIRONMENTAL_OBJECT_LIST; body;
			body = reinterpret_cast<CBody*>(body->mNextItem))
	{
		if (body->mType == TYPE_CRATE && Utils_CrapXZDist(*pos, body->mPos) <= crateRange
				&& body != G_MECHLIST_PLAYER->mHeldObject)
		{
			static_cast<CManipOb*>(body)->Smash();
			break;
		}
	}
}

// @Ok
// The blow shakes a player off a wall.
i32 CSm2Sandman2::KnockFromWall(const CVector* pos)
{
	if (!playerHoldsWall() || Utils_CrapXZDist(*pos, G_MECHLIST_PLAYER->mPos) >= 800)
		return 0;
	hitPlayer(4, 0, 3, 0);
	G_MECHLIST_PLAYER->KnockSpideyFromCrawlPosition();
	return 1;
}

// @Ok
// 0x80582564
void CSm2Sandman2::Hammer(void)
{
	i32 isLeft = this->field_31C.bothFlags == HAMMER_LEFT;
	i32 hook = isLeft ? HOOK_LEFT : HOOK_RIGHT;
	CVector pos;
	this->Stop();
	if (this->dumbAssPad > 0 && this->mFrame <= 0x22)
	{
		if (this->mPlayerDist < 400)
			Utils_GetVecFromMagDir(&this->mVel, -14, &this->mAngles);
		else if (this->mPlayerDist >= 0x227)
			Utils_GetVecFromMagDir(&this->mVel, 14, &this->mAngles);
	}
	if ((this->mAnim == 6 || this->mAnim == 7) && this->mFrame < 0x24)
	{
		Sm2_HookPosition(&pos, this, hook);
		if (Utils_CrapXZDist(pos, G_MECHLIST_PLAYER->mPos) < 800)
			Sm2_SpiderSense(90);
		if (this->mFrame > 0x14 && Utils_Dist(pos, G_MECHLIST_PLAYER->mPos) < 0x9C)
			hitPlayer(6, 8, 20, 0);
	}

	switch (this->dumbAssPad)
	{
		case 0:
			this->Look(0x50, 0x10);
			this->RunAnim(isLeft ? 6 : 7, 0, -1);
			this->mHammer = new CSm2SandHammer(isLeft ? "slhmmer2" : "srhmmer2", this->mNode);
			this->HammerCry();
			SFX_PlayPos(0x8230, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame > 0x22)
			{
				this->Neutralize();
				this->HammerLands(&pos, hook, 0x9B);
				this->KnockFromWall(&pos);
				G_CAMERA_LIST->Shake(pos, CAMERASHAKE_MEDIUM);
				Sm2_ShakePad(6);
				this->dumbAssPad++;
			}
			// falls through
		case 2:
			if (!this->mAnimFinished)
				break;
			this->DropHammer();
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x80582A60. In the pit this is what breaks the floor: the script counts the
// signals.
void CSm2Sandman2::HammerBoth(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	CVector left, right;
	this->Stop();
	if (this->dumbAssPad > 0 && this->mFrame <= 0x23 && !playerOnLedge())
	{
		if (this->mPlayerDist < 500)
			Utils_GetVecFromMagDir(&this->mVel, -14, &this->mAngles);
		else if (this->mPlayerDist >= 0x2BD)
			Utils_GetVecFromMagDir(&this->mVel, 14, &this->mAngles);
	}
	if (this->mAnim == 8 && this->mFrame < 0x25)
	{
		Sm2_HookPosition(&left, this, HOOK_LEFT);
		Sm2_HookPosition(&right, this, HOOK_RIGHT);
		if (Utils_CrapXZDist(left, player->mPos) < 800)
			Sm2_SpiderSense(90);
		if (this->mFrame > 0x1B && (Utils_Dist(left, player->mPos) < 0x4E
				|| Utils_Dist(right, player->mPos) < 0x4E))
		{
			CVector away = player->mPos - this->mPos;
			hitPlayer(0xE, 0x1F, 30, &away);
			this->mWantsRoar = 1;
		}
	}

	switch (this->dumbAssPad)
	{
		case 0:
			if (playerOnLedge())
			{
				CVector goal = this->mPos;
				goal.vz += goal.vz <= 0x514000 ? 0x64000 : -0x64000;
				new CAIProc_LookAt(this, 0, &goal, 0, 0x50, 0x10);
			}
			else
				this->Look(0x50, 0x10);
			this->RunAnim(8, 0, -1);
			this->HammerCry();
			SFX_PlayPos(0x8233, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 1:
		{
			if (this->mFrame < 0x24)
				break;
			this->HammerLands(&left, HOOK_LEFT, 0x4D);
			this->HammerLands(&right, HOOK_RIGHT, 0x4D);
			CVector middle;
			middle.vx = (left.vx + right.vx) >> 1;
			middle.vy = STREET;
			middle.vz = (left.vz + right.vz) >> 1;
			this->Neutralize();
			if (this->InPitArea(&player->mPos) && !this->PlayerInPit())
				this->Baddy_SendSignal();
			if (!this->KnockFromWall(&middle) && playerStandsHigh())
			{
				hitPlayer(4, 0, 3, 0);
				player->field_E1C = PLAYER_HURT;
				player->PlaySingleAnim(0xB0, 0, -1);
			}
			G_CAMERA_LIST->Shake(middle, CAMERASHAKE_BIG);
			Sm2_ShakePad(9);
			this->dumbAssPad++;
			break;
		}
		case 2:
			if (this->mAnimFinished)
				this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x80583170
void CSm2Sandman2::Sink(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			setScale(this, 0x1000);
			this->mFlags &= ~(FLAG_SCALED | FLAG_HIDDEN);
			this->RunAnim(4, 0, -1);
			this->mHeap = new CSm2SandHeap(this->mNode, &this->mLight);
			this->mHeap->mFlags |= FLAG_SCALED;
			setScale(this->mHeap, 0x1000);
			this->mHeap->mScale.vy = 0x800;
			SFX_PlayPos(this->mHealth ? 0x8231 : 0x8239, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 1:
			if (!this->mAnimFinished)
			{
				this->mHeap->Grow(1);
				break;
			}
			this->mFlags |= FLAG_SCALED;
			this->dumbAssPad = 2;
			break;
		case 2:
			if (this->mScale.vy > 0x400)
			{
				addScale(this, -0x200);
				this->mHeap->Grow(1);
				break;
			}
			this->mFlags |= FLAG_HIDDEN;
			this->mCBodyFlags &= ~BODY_CAN_HIT;
			if (!this->mWet && !this->InPitArea(&G_MECHLIST_PLAYER->mPos) && this->mHealth > 0
					&& this->SeesPlayerFrom(&this->mPos) && this->mPlayerDist < 3000)
			{
				this->field_240 = G_MECHLIST_PLAYER->mPos;
				this->Next(CHASE);
			}
			else
				this->Next(GO_AWAY);
			break;
	}
}

// @Ok
// 0x8058343C
void CSm2Sandman2::Rise(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->mFlags &= ~FLAG_HIDDEN;
			this->mCBodyFlags |= BODY_CAN_HIT;
			this->RunAnim(5, 0, -1);
			setScale(this, 0x400);
			this->mFlags |= FLAG_SCALED;
			SFX_PlayPos(0x8386, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame < 0x14)
			{
				addScale(this, 0x96);
				this->mHeap->Grow(-1);
				break;
			}
			setScale(this, 0x1000);
			this->mFlags &= ~FLAG_SCALED;
			this->mHeap->Die();
			this->mHeap = 0;
			this->dumbAssPad++;
			break;
		case 2:
			if (!this->mAnimFinished)
				break;
			this->mWantsRoar = 0;
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x805835E8
void CSm2Sandman2::GoAway(void)
{
	// he is a puddle now
	if (this->mWet && this->mPlayerDist < 150)
		Sm2_SetPlayerWet(600);
	SLight* light = &this->mHeap->mLight;
	switch (this->dumbAssPad)
	{
		case 0:
			SFX_PlayPos(0x8231, &this->mPos, 0);
			this->dumbAssPad++;
			// falls through
		case 1:
			if (this->mHeap->mScale.vy <= 0x80)
			{
				this->mHeap->mCBodyFlags &= ~BODY_CAN_HIT;
				this->dumbAssPad++;
				break;
			}
			this->mHeap->mScale.vy -= 0x80;
			if (this->mWet)
				addColour(light, 2, 0x14);
			break;
		case 2:
			if (this->mHeap->mScale.vx <= 0x80)
			{
				this->mHeap->mFlags |= FLAG_HIDDEN;
				this->Next(COME_BACK);
				break;
			}
			addColour(light, 0, -0x19);
			addColour(light, 1, -0x19);
			if (!this->mWet)
				addColour(light, 2, -0x23);
			this->mHeap->mScale.vx -= 0x80;
			this->mHeap->mScale.vz -= 0x80;
			break;
	}
}

// @Ok
// 0x805838E0
void CSm2Sandman2::ComeBack(void)
{
	if (this->dumbAssPad == 0)
	{
		if (this->mHealth < 1)
		{
			this->field_310 = 0;
			this->Die(0);
			this->mHeap->Die();
			this->mHeap = 0;
			this->Next(DEAD);
			return;
		}
		this->mWet = 0;
		this->mSoakStep = 0;
		this->mLight = SAND_LIGHT;
		this->mHeap->mLight = SAND_LIGHT;
		if (this->PlayerInPit())
		{
			this->mPos.vx = -0x1C84000;
			this->mPos.vz = 0x505800;
		}
		else
			this->NearestWaypoint(&this->mPos);
		this->Look(0x50, 0x10);
		this->mHeap->mFlags &= ~FLAG_HIDDEN;
		this->mHeap->mCBodyFlags |= BODY_CAN_HIT;
		this->mHeap->mScale.vx = 0x1780;
		this->mHeap->mScale.vz = 0x1780;
		SFX_PlayPos(0x8386, &this->mPos, 0);
		this->dumbAssPad++;
		return;
	}

	if (this->mHeap->mScale.vy < 0x9E0)
	{
		this->mHeap->mScale.vy += 0x80;
		return;
	}
	if (this->PlayerInPit())
	{
		this->field_240 = G_MECHLIST_PLAYER->mPos;
		this->Next(CHASE);
	}
	else
		this->Next(this->InPitArea(&this->mPos) ? GO_AWAY : RISE);
}

// @Ok
// 0x80583B00
void CSm2Sandman2::Walk(void)
{
	if (this->mPlayerDist < 400)
		this->Stop();
	else
		Utils_GetVecFromMagDir(&this->mVel, this->mPlayerDist < 800 ? 3 : 10, &this->mAngles);

	switch (this->dumbAssPad)
	{
		case 0:
			this->RunAnim(1, 0, -1);
			this->Look(0x37, 500);
			this->dumbAssPad++;
			break;
		case 1:
		case 2:
			if (this->mAnimFinished)
			{
				this->RunAnim(this->dumbAssPad + 1, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 3:
			if (this->mAnimFinished)
				this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x80583C5C
void CSm2Sandman2::Roar(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Look(0x1E, 0x10);
			this->RunAnim(11, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame < 0xF)
				break;
			if (!G_REDBOOK_BUSY && Rnd(100) < 30)
			{
				if (this->mPlayerDist <= 1000)
					Redbook_XAPlayPos(0x21, 0xC, &this->mPos, 0x96);
				else
					Redbook_XAPlayPos(0x22, 7, &this->mPos, 0x96);
			}
			else
				SFX_PlayPos((Rnd(2) + 0x237) | 0x8000, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 2:
			if (!this->mAnimFinished)
				break;
			this->mWantsRoar = 0;
			this->mRageTimer = Utils_GetValueFromDifficultyLevel(180, 300, 420, 540);
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x80583DE8. Nothing in the module starts this state.
void CSm2Sandman2::Knocked(void)
{
	if (this->dumbAssPad == 0)
	{
		this->Stop();
		this->RunAnim(this->mAnim, 0, -1);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
	{
		this->mWantsRoar = 1;
		this->Next(DECIDE);
	}
}

// @Ok
// 0x80583E7C. The heap glides to where the player stood and throws spikes up.
void CSm2Sandman2::Chase(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	switch (this->dumbAssPad)
	{
		case 0:
		{
			if (this->GroundAt(&this->mPos) == this->GroundAt(&player->mPos))
				Sm2_SpiderSense(90);
			SMoveToInfo move;
			move.field_0 = this->field_240;
			move.field_C = 300;
			move.field_10 = 0x50;
			move.field_14 = 0x10;
			new CAIProc_MoveTo(this, &move, 1);
			this->dumbAssPad++;
			return;
		}
		case 1:
			if (Utils_CrapXZDist(this->mPos, player->mPos) < 0x32)
			{
				this->Neutralize();
				this->mChaseCount = 0;
				SFX_PlayPos(0x8234, &this->mPos, 0);
				this->dumbAssPad++;
				return;
			}
			if (!(this->field_288 & 1))
				return;
			this->field_288 &= ~1;
			this->Neutralize();
			break;
		case 2:
			if (++this->mChaseCount > 0xE)
				this->dumbAssPad = 3;
			else
				new CSm2SandSpike(&this->mPos, 0x78, this->mNode);
			return;
		case 3:
			if (++this->mChaseCount < 0x29)
			{
				if (Utils_CrapDist(this->mPos, player->mPos) < 0xA0)
				{
					CVector away = player->mPos - this->mPos;
					hitPlayer(0xE, 0x1F, 15, &away);
					this->mWantsRoar = 1;
				}
				return;
			}
			break;
		default:
			return;
	}
	this->Next(this->PlayerInPit() || this->InPitArea(&this->mPos) ? GO_AWAY : RISE);
}

// @Ok
// 0x8058417C
void CSm2Sandman2::ShootArm(void)
{
	static const u8 anims[ARM_LAST - ARM_FIRST + 1] = { 10, 0x15, 0x17, 9, 0x14, 0x16 };
	CPlayer* player = G_MECHLIST_PLAYER;
	i32 state = this->field_31C.bothFlags;
	i32 anim = anims[state - ARM_FIRST];
	switch (this->dumbAssPad)
	{
		case 0:
			Sm2_SpiderSense(90);
			this->Look(0x50, 0x10);
			this->RunAnim(anim, 0, 0x26);
			if (!G_REDBOOK_BUSY && Rnd(100) < 35)
			{
				i32 pick = Rnd(100);
				if (player->field_54C)
					Redbook_XAPlayPos(0x26, 6, &this->mPos, 0x96);
				else if (pick < 20)
					Redbook_XAPlayPos(0x26, 7, &this->mPos, 0x96);
				else
					Redbook_XAPlayPos(0x22, pick < 61 ? 9 : 8, &this->mPos, 0x96);
			}
			this->dumbAssPad++;
			break;
		case 1:
		{
			if (!this->mAnimFinished)
				break;
			this->Neutralize();
			CVector from;
			Sm2_HookPosition(&from, this, state < ARM_RIGHT ? HOOK_LEFT : HOOK_RIGHT);
			i32 spread = this->mPlayerDist + 300;
			CVector to = player->mPos;
			to.vx += (200 - Rnd(400)) * spread;
			to.vy += (150 - Rnd(300)) * spread;
			to.vz += (200 - Rnd(400)) * spread;
			SFX_PlayPos(0x8232, &from, 0);
			new CSm2SandBlast(this, &from, &to);
			this->dumbAssPad++;
			break;
		}
		case 2:
			// waits here until the arm is back
			this->RunAnim(anim, 0x26, 0x26);
			break;
		case 3:
			this->RunAnim(anim, 0x26, -1);
			this->dumbAssPad++;
			break;
		case 4:
			if (this->mAnimFinished)
				this->Next(DECIDE);
			break;
	}
}

// @Ok
// The light goes from yellow to blue while water runs over him.
void CSm2Sandman2::GetWetter(void)
{
	if (this->mSoakStep >= SOAK_STEPS)
		return;
	this->mSoakStep++;
	addColour(&this->mLight, 2, 0x1E);
	addColour(&this->mLight, 0, -0x14);
}

// @Ok
// 0x805844C4
void CSm2Sandman2::Soaked(void)
{
	if (!this->mInSpray)
		this->GetWetter();
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->RunAnim(0x18, 0, -1);
			this->mSplashSound = SFX_PlayPos(0x822F, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 1:
			if (!this->mAnimFinished)
				break;
			if (this->mInSpray)
			{
				this->RunAnim(0x10, 0, -1);
				break;
			}
			this->RunAnim(0x19, 0, -1);
			SFX_Stop(this->mSplashSound);
			this->mStaggers = 0;
			this->dumbAssPad++;
			break;
		case 2:
			if (!this->mAnimFinished)
				break;
			if (++this->mStaggers < 2)
				this->RunAnim(0x11, 0, -1);
			else
			{
				this->RunAnim(0x12, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 3:
			if (this->mAnimFinished)
				this->Next(SINK);
			break;
	}
}

// @Bogus
void CSm2Sandman2::DropHand(void)
{
	this->field_194 &= ~GRAB_ARM_PARTS;
	if (this->mHand)
		this->mHand->Die();
	this->mHand = 0;
}

// @Bogus
void CSm2Sandman2::DropHammer(void)
{
	if (this->mHammer)
		this->mHammer->Die();
	this->mHammer = 0;
}

// @Ok
// 0x80584A8C. The player code while he hangs in the hand.
static void heldPlayerAI(CPlayer* player)
{
	player->mFlags &= ~0x800;
	if (!Utils_LineOfSight(&player->field_E8, &player->mPos, 0, 0))
		player->mPos = player->field_E8;
	player->field_E8 = player->mPos;
	if (player->mAnimFinished)
		player->PlaySingleAnim(0xB9, 0, -1);
	if (player->mFlags & 4)
		player->ApplyPose(G_UNK_POSE);
	else
		M3d_BuildTransform(player);
	i32 ground = Utils_GetGroundHeight(&player->mPos, 0, 400, 0);
	player->field_158 = ground != -1;
	if (ground != -1)
	{
		player->mShadowPos = player->mPos;
		player->mShadowPos.vy = ground;
	}
	player->DoMGSShadow();
}

// @Ok
// The end of 0x805846EC
void CSm2Sandman2::HoldPlayer(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	this->mHolds = 1;
	this->Neutralize();
	player->mVel.vx = player->mVel.vy = player->mVel.vz = 0;
	player->mAcc.vx = player->mAcc.vy = player->mAcc.vz = 0;
	player->PlaySingleAnim(0x97, 0, -1);
	pushPlayer(&this->mPos);
	this->mPlayerParts = player->field_194;
	this->mPlayerCallback = player->field_554;
	player->field_194 = 0x12007;
	player->field_554 = heldPlayerAI;
}

// @Bogus
void CSm2Sandman2::LetGo(void)
{
	G_MECHLIST_PLAYER->field_194 = this->mPlayerParts;
	G_MECHLIST_PLAYER->field_554 = this->mPlayerCallback;
	this->mHolds = 0;
}

// @Ok
// 0x805846EC
void CSm2Sandman2::Grab(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	i32 isNear = this->field_31C.bothFlags == GRAB_NEAR;
	i32 distance = Utils_CrapXZDist(this->mPos, player->mPos);
	this->Stop();
	if (!this->mHolds)
	{
		i32 nearest = this->mAnim == 0xD ? 300 : 650;
		i32 farthest = this->mAnim == 0xD ? 450 : 750;
		if (distance < nearest)
			Utils_GetVecFromMagDir(&this->mVel, -14, &this->mAngles);
		else if (distance > farthest)
			Utils_GetVecFromMagDir(&this->mVel, 14, &this->mAngles);
	}

	switch (this->dumbAssPad)
	{
		case 0:
			Sm2_SpiderSense(90);
			this->mHolds = 0;
			this->Look(0x50, 0x10);
			SFX_PlayPos(0x8387, &this->mPos, 0);
			this->RunAnim(isNear ? 0xD : 0xE, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame < 0x11)
				break;
			this->mHand = new CSm2SandHand(this->mNode);
			this->mHand->RunAnim(isNear ? 0 : 1, 0x11, -1);
			this->dumbAssPad++;
			break;
		case 2:
			if (this->mFrame < 0x18)
				break;
			this->field_194 |= GRAB_ARM_PARTS;
			this->dumbAssPad = 3;
			break;
		case 3:
		{
			if (this->mAnimFinished)
			{
				this->Next(this->mHolds ? SLAM : MISSED);
				break;
			}
			if (this->mHolds || player->field_E1C == PLAYER_DOME)
				break;
			CVector hand;
			Sm2_HookPosition(&hand, this, HOOK_LEFT);
			if (Utils_Dist(hand, player->mPos) < 0xBE)
				this->HoldPlayer();
			break;
		}
	}
}

// @Ok
// 0x80584BC4
void CSm2Sandman2::Slam(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->Neutralize();
			this->RunAnim(0xF, 0, -1);
			this->mHand->RunAnim(2, 0, -1);
			i32 pick = Rnd(6);
			if (!G_REDBOOK_BUSY && (pick == 2 || pick == 3 || pick == 5))
				Redbook_XAPlayPos(0x26, pick, &this->mPos, 0x97);
			SFX_PlayPos(0x8233, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		}
		case 1:
			if (this->mFrame <= 0x22)
				break;
			this->LetGo();
			hitPlayer(4, 0, 15, 0);
			player->field_E1C = PLAYER_HURT;
			player->PlaySingleAnim(0xB0, 0, -1);
			G_CAMERA_LIST->Shake(player->mPos, CAMERASHAKE_MEDIUM);
			Sm2_ShakePad(6);
			this->dumbAssPad++;
			break;
		case 2:
			if (this->mFrame <= 0x34)
				break;
			this->field_194 &= ~GRAB_ARM_PARTS;
			this->dumbAssPad = 3;
			break;
		case 3:
			if (!this->mAnimFinished)
				break;
			this->DropHand();
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x80584E00
void CSm2Sandman2::Missed(void)
{
	if (this->dumbAssPad == 0)
	{
		this->Neutralize();
		this->RunAnim(0x1A, 0, -1);
		this->mHand->RunAnim(3, 0, -1);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
	{
		this->DropHand();
		this->Next(DECIDE);
	}
}

// @Ok
// the first loop of 0x80581698
void CSm2Sandman2::LookForWater(void)
{
	this->mInSpray = 0;
	if (this->mHeap)
		return;
	for (CBody* body = MiscList; body; body = reinterpret_cast<CBody*>(body->mNextItem))
	{
		if (body->mType != SM2_TYPE_SPRAY || Utils_CrapXZDist(body->mPos, this->mPos) >= 0x15E)
			continue;
		this->Neutralize();
		this->mWet = 1;
		this->mInSpray = 1;
		this->mAngles = body->mAngles;
		this->GetWetter();
		i32 state = this->field_31C.bothFlags;
		if (state == SOAKED || (state >= SINK && state <= COME_BACK)
				|| (state >= CHASE && state <= ARM_LAST) || this->mHolds)
			continue;
		this->DropHand();
		this->DropHammer();
		this->Next(SOAKED);
	}
}

// @Ok
// 0x80585050
void CSm2Sandman2::AvoidWalls(void)
{
	CVector step = this->mVel << 4;
	CVector goal = this->mPos + step;
	if (this->IsClear(&this->mPos, &goal))
		return;
	for (i32 angle = 0; angle <= 0x800; angle += 0xCC)
	{
		for (i32 side = 0; side < 2; side++)
		{
			CVector turned;
			Utils_RotateY(&turned, &step, side ? -angle : angle);
			goal = this->mPos + turned;
			if (this->IsClear(&this->mPos, &goal))
			{
				this->mVel = turned >> 4;
				return;
			}
		}
	}
}

// @Ok
// The camera goes round the place where he fell.
void CSm2Sandman2::DeathCamera(void)
{
	this->mHealth = 0;
	CCamera* camera = G_CAMERA_LIST;
	camera->field_140 = 0;
	camera->field_13C = 0;
	camera->field_144 = this->mPos;
	camera->SetCamAngle(static_cast<i16>(camera->field_236 + 0x18), 0);
	G_MECHLIST_PLAYER->SetIgnoreInputTimer(0x708);
}

// @Ok
// Sand falls from his arms.
void CSm2Sandman2::Drizzle(void)
{
	i32 state = this->field_31C.bothFlags;
	if (state < HAMMER_LEFT || state >= DEAD || (state >= SINK && state <= COME_BACK)
			|| (state >= CHASE && state <= SOAKED) || Rnd(100) >= 15)
		return;
	CVector pos;
	Sm2_HookPosition(&pos, this, Rnd(100) < 50 ? HOOK_LEFT_ARM : HOOK_RIGHT_ARM);
	sandSparks(pos, &this->mAngles, 8, 0x10, 0x19, 0x1000);
}

// @Ok
void CSm2Sandman2::MoveModels(void)
{
	if (this->mHeap)
	{
		this->mHeap->mPos = this->mPos;
		this->mHeap->mPos.vy = this->GroundAt(&this->mPos);
		this->mHeap->mAngles = this->mAngles;
		M3d_BuildTransform(this->mHeap);
	}
	if (this->mHammer)
	{
		this->mHammer->mPos = this->mPos;
		this->mHammer->mAngles = this->mAngles;
		M3d_BuildTransform(this->mHammer);
	}
	if (this->mHand)
	{
		Sm2_HookPosition(&this->mHand->mPos, this, HOOK_LEFT);
		this->mHand->mAngles = this->mAngles;
		M3d_BuildTransform(this->mHand);
	}
	if (this->mHolds)
	{
		Sm2_HookPosition(&G_MECHLIST_PLAYER->mPos, this, HOOK_LEFT);
		G_MECHLIST_PLAYER->mPos.vy -= 0x20000;
	}
}

// @Ok
// 0x80581698
void CSm2Sandman2::AI(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	this->RunTimer(&this->mHurtTimer);
	this->RunTimer(&this->mCryTimer);
	Sm2_SetBossHurt(this->mHurtTimer);
	this->LookForWater();
	this->RunTimer(&this->mRageTimer);
	this->mInputFlags &= ~1;

	if (this->field_31C.bothFlags == DECIDE)
	{
		this->Neutralize();
		this->Next(this->Choose());
	}
	i32 state = this->field_31C.bothFlags;
	if ((state >= HAMMER_LEFT && state <= HAMMER_BOTH) || state == RISE || state == WALK
			|| (state >= CHASE && state <= ARM_LAST) || state == GRAB_NEAR || state == GRAB_FAR)
		this->field_310 = 100;
	switch (state)
	{
		case START: this->Start(); break;
		case HAMMER_LEFT:
		case HAMMER_RIGHT: this->Hammer(); break;
		case HAMMER_BOTH: this->HammerBoth(); break;
		case SINK: this->Sink(); break;
		case RISE: this->Rise(); break;
		case GO_AWAY: this->GoAway(); break;
		case COME_BACK: this->ComeBack(); break;
		case WALK: this->Walk(); break;
		case ROAR: this->Roar(); break;
		case KNOCKED: this->Knocked(); break;
		case CHASE: this->Chase(); break;
		case SOAKED: this->Soaked(); break;
		case GRAB_NEAR:
		case GRAB_FAR: this->Grab(); break;
		case SLAM: this->Slam(); break;
		case MISSED: this->Missed(); break;
		case DEAD: break;
		default: this->ShootArm(); break;
	}

	if (this->mHealth < 1)
		this->DeathCamera();
	if (this->mWet && !this->mInSpray && this->field_31C.bothFlags != GO_AWAY)
		Sm2_Drip(this);
	this->Drizzle();

	if (this->pMessage)
	{
		for (CMessage* message = this->pMessage; message; message = message->mNext)
			message->field_10 |= 1;
		this->CleanUpMessages(0, 0);
	}
	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}

	if (this->mWet)
		this->Stop();
	this->mVel.vy = 0;
	this->AvoidWalls();
	// slower while the player aims something at him
	if (!player->mHeldObject || this->mPlayerDist > 0x5DB)
		this->mHoldTimer = HOLD_TICKS;
	else if (this->RunTimer(&this->mHoldTimer))
		this->mVel >>= 1;
	this->DoPhysics(0);
	this->mPos.vy = this->GroundAt(&this->mPos) + this->mScale.vy * -0xAA;
	this->MoveModels();

	// he laughs when the player falls into the pit
	this->RunTimer(&this->mTalkTimer);
	if (!G_REDBOOK_BUSY && this->mTalkTimer < 1 && player->field_E1C == PLAYER_HURT
			&& this->InPitArea(&player->mPos))
	{
		this->mTalkTimer = 0xF0;
		Redbook_XAPlayPos(0x26, 0, &this->mPos, 0x97);
	}
	M3d_BuildTransform(this);
}

// @Ok
// 0x80581FEC
i32 CSm2Sandman2::Hit(SHitInfo* hit)
{
	i32 state = this->field_31C.bothFlags;
	i32 kind = Sm2_BossHitKind(hit);
	this->field_318 = kind;
	if (state == GO_AWAY || state == COME_BACK || state == CHASE)
		return 0;
	this->mHurtTimer = HURT_TICKS;
	switch (kind)
	{
		case 0:
		case 2:
		case SM2_HIT_WEB:
		case SM2_HIT_DOME:
		case SM2_HIT_THROWN:
		case 0x12:
			break;
		default:
			return 1;
	}

	if (!this->mRageTimer)
		this->mWantsRoar = 1;
	i32 hurts = hit->field_0 & 4;
	i32 damage = static_cast<u16>(hit->field_8);
	if (!this->mWet)
	{
		i32 pick = Rnd(11);
		if (!G_REDBOOK_BUSY && pick < 9)
			Redbook_XAPlayPos(0x22, pick % 3 + 11, &this->mPos, 0x96);
		if (hurts)
			this->mHealth -= 4 + (damage >> 3);
	}
	else
	{
		if (this->mFirstWetHit)
		{
			this->mFirstWetHit = 0;
			Redbook_XAPlayPos(0x15, 5, &G_MECHLIST_PLAYER->mPos, 200);
		}
		if (this->mCryTimer < 1)
		{
			this->mCryTimer = 60;
			SFX_PlayPos((Rnd(2) + 0x22D) | 0x8000, &this->mPos, 0);
		}
		if (hurts && (kind == SM2_HIT_WEB || kind == SM2_HIT_DOME))
			this->mHealth -= 2 + (damage >> 2);
		else if (hurts)
			this->mHealth -= damage;
		if (this->mAnim == 0x11)
			this->RunAnim(0x13, 0, -1);
	}
	if (this->mHealth < 0)
		this->mHealth = 0;
	return 1;
}

// @Ok
CBody* Sm2_CreateSandman2(i16* pData, i32 node)
{
	return new CSm2Sandman2(pData, node);
}
