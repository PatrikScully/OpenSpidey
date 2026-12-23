#include "sm2_sandman.h"
#include "sm2_boss.h"
#include "sm2_panel.h"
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

enum
{
	TYPE_SANDMAN = 335,
	TYPE_CRATE = 401,
	TYPE_PLATFORM = 402,
	TYPE_WALL_BLOCK = 429,
	TYPE_WALL = 430
};

// Heights of the train yard. All ground of this level is between the two.
const i32 GROUND_LOW = -0xE0B000;
const i32 GROUND_HIGH = -0xE34000;
const i32 ABOVE_GROUND = -0xE3E000;
const i32 WALL_BASE = -0xDD4000;

const u16 FLAG_HIDDEN = 1;
const u16 FLAG_SCALED = 0x200;
const u16 FLAGS_LIT = 0x480;
const u16 BODY_CAN_HIT = 0x10;

// player states
const u32 PLAYER_HURT = 0x800000;
const u32 PLAYER_SMASH_KICK = 0x1000000;

// 0x800A58D0
static SLight gSandLight =
{
	{ { 0, -3500, -2869 }, { 0, -2896, 2896 }, { 0, 0, -4096 } }, 0,
	{ { 2432, 2016, 0 }, { 2320, 1520, 0 }, { 2000, 672, 0 } }, 0,
	{ 1312, 1264, 1984 }
};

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

// @Ok
// inlined in 0x80561A34, 0x805620F8 and more
static i32 groundAt(i32 x, i32 z)
{
	CVector pos;
	pos.vx = x;
	pos.vy = ABOVE_GROUND;
	pos.vz = z;
	i32 ground = Utils_GetGroundHeight(&pos, 0, 100, 0);
	if (ground == -1 || ground > GROUND_LOW)
		return GROUND_LOW;
	return ground < GROUND_HIGH ? GROUND_HIGH : ground;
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
static void say(i32 group, i32 channel, CBody* from)
{
	Redbook_XAPlayPos(group, channel, &from->mPos, 0x8C);
}

// @Bogus
static i32 isQuiet(void)
{
	return G_REDBOOK_XA_CURRENT_PRIORITY == -1;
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
static void cleanUp(CBaddy* baddy)
{
	if (baddy->pMessage)
	{
		for (CMessage* message = baddy->pMessage; message;
				message = message->mNext)
			message->field_10 |= 1;
		baddy->CleanUpMessages(0, 0);
	}
	if (baddy->mAIProcList)
	{
		baddy->mAIProcList->Execute();
		baddy->CleanUpAIProcList(0);
	}
}

// ---------------------------------------------------------------- the walls

// 429 is not drawn and stops the player. 430 is the moving sand he sees. The
// two share their health.
class CSm2SandWall : public CBaddy
{
	public:
		CSm2SandWall(i32 type, i32 node);
		virtual ~CSm2SandWall(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo*);

	private:
		enum { GROW, STAND, FALL };

		void PushPlayer(void);

		i32 mTimer;
		u32 mSound;
};

// @Ok
// 0x805601D8 and 0x80560A78
CSm2SandWall::CSm2SandWall(i32 type, i32 node)
{
	i32 isBlock = type == TYPE_WALL_BLOCK;
	this->InitItem(isBlock ? "swall" : "swall1");
	this->mFlags |= FLAGS_LIT | FLAG_SCALED;
	this->mpLight = &gSandLight;
	this->field_1F4 = node;
	this->mNode = static_cast<u16>(node);
	Trig_GetPosition(&this->mPos, node);
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->field_21E = isBlock ? 0x6E : 0x28;
	this->mRMinor = 0x78;
	this->field_216 = 500;
	this->mType = static_cast<u16>(type);
	this->field_230 = 0;
	this->mPushVal = 0x40;
	this->field_2A8 |= 0x10201;
	this->mHealth = static_cast<i16>(Utils_GetValueFromDifficultyLevel(1, 2, 3, 4) * 100);
	setScale(this, 0x1000);
	this->mScale.vy = 10;
	this->mPos.vy = this->field_21E * -0x1000 + WALL_BASE;
	this->field_31C.bothFlags = GROW;
	if (isBlock)
		this->mFlags |= FLAG_HIDDEN;
	else
	{
		this->mCBodyFlags &= ~BODY_CAN_HIT;
		this->mSound = SFX_PlayPos(0x8384, &this->mPos, 0);
	}
}

// @Ok
// 0x80560328 and 0x80560BF4
CSm2SandWall::~CSm2SandWall(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	if (this->mSound)
		SFX_Stop(this->mSound);
}

// @Ok
// first half of 0x8056038C: throws a player back who touches the wall
void CSm2SandWall::PushPlayer(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	i32 away = player->mPos.vz - this->mPos.vz;
	i32 distance = away < 0 ? -away : away;
	if (this->mScale.vy * -0x400 + WALL_BASE >= player->mPos.vy || distance >= 0xFA000)
		return;

	if (player->field_E1C == PLAYER_SMASH_KICK)
		player->DestroyJumpingSmashKickTrail();
	if (playerHoldsWall())
		player->KnockSpideyFromCrawlPosition();

	CVector push;
	push.vx = 0;
	push.vy = -10;
	push.vz = away >> 12;
	if (push.vz > -10 && push.vz < 10)
		push.vz = push.vz > 0 ? 10 : -10;
	VectorNormal(reinterpret_cast<VECTOR*>(&push), reinterpret_cast<VECTOR*>(&push));
	push *= 8;
	CVector goal = player->mPos + push;
	if (!Utils_LineOfSight(&player->mPos, &goal, &goal, 0))
		push = (goal - player->mPos) >> 1;

	SFX_Play(0x8385, 0x700, 0);
	player->mVel = push;
	player->mPos.vz -= 0xA000;
	CVector pos = player->mPos;
	pos.vy -= Rnd(100) << 12;
	sandSparks(pos, &this->mAngles, 10, 0x20, 0x28, 0x1000);

	if (this->mTimer > 0)
		return;
	for (CBaddy* baddy = G_BADDY_LIST; baddy;
			baddy = reinterpret_cast<CBaddy*>(baddy->mNextItem))
		if (baddy->mType == TYPE_WALL_BLOCK)
			static_cast<CSm2SandWall*>(baddy)->mTimer = 0x78;
	hitPlayer(6, 8, 5, 0);
	CVector up;
	up.vx = 0;
	up.vy = 0;
	up.vz = -1;
	player->PriorToVenomDistanceAttack(up);
	player->PlaySingleAnim(0xAC, 0, -1);
	player->field_E1C = PLAYER_HURT;
}

// @Ok
// 0x8056038C and 0x80560C60
void CSm2SandWall::AI(void)
{
	i32 isBlock = this->mType == TYPE_WALL_BLOCK;
	this->RunTimer(&this->mTimer);
	if (isBlock)
		this->PushPlayer();

	switch (this->field_31C.bothFlags)
	{
		case GROW:
			if (this->mScale.vy < 0x1000)
			{
				this->mScale.vy += 200;
				break;
			}
			this->mScale.vy = 0x1000;
			this->field_31C.bothFlags = STAND;
			this->mFlags &= ~FLAG_SCALED;
			this->mCBodyFlags |= BODY_CAN_HIT;
			break;
		case STAND:
			if (this->mHealth > 0)
				break;
			for (CBaddy* baddy = G_BADDY_LIST; isBlock && baddy;
					baddy = reinterpret_cast<CBaddy*>(baddy->mNextItem))
			{
				if (baddy->mType == TYPE_WALL)
				{
					baddy->mHealth = 0;
					break;
				}
			}
			this->field_31C.bothFlags = FALL;
			this->mHealth = 0;
			this->mCBodyFlags &= ~BODY_CAN_HIT;
			this->mFlags |= FLAG_SCALED;
			break;
		case FALL:
			if (this->mScale.vy < 0x65)
				this->Die(0);
			else
				this->mScale.vy -= 100;
			break;
	}

	cleanUp(this);
	if (!isBlock)
		M3d_PreprocessWibblyTextures(this->mRegion);
	M3d_BuildTransform(this);
}

// @Ok
// 0x80560934 and 0x80560F64
i32 CSm2SandWall::Hit(SHitInfo* hit)
{
	if (this->mType != TYPE_WALL_BLOCK)
		return 0;
	i32 kind = Sm2_BossHitKind(hit);
	this->field_318 = kind;
	SFX_PlayPos(0x8385, &this->mPos, 0);
	switch (kind)
	{
		case SM2_HIT_WEB:
			this->mHealth -= 10;
			break;
		case SM2_HIT_DOME:
			this->mHealth -= 2;
			break;
		case SM2_HIT_THROWN:
			if (hit->field_8 == 200)
				this->mHealth = 0;
			else
				this->mHealth -= 50;
			break;
		case 0x12:
			this->mHealth -= 100;
			break;
		default:
			this->mHealth -= 15;
			break;
	}
	for (CBaddy* baddy = G_BADDY_LIST; baddy;
			baddy = reinterpret_cast<CBaddy*>(baddy->mNextItem))
		if (baddy->mType == TYPE_WALL_BLOCK || baddy->mType == TYPE_WALL)
			baddy->mHealth = this->mHealth;
	return 1;
}

// ------------------------------------------------------------- his models

// A model without a mind of its own.
class CSandModel : public CSuper
{
	public:
		CSandModel(const char* model, i32 node, i32 canHit);
		virtual ~CSandModel(void);
		virtual void AI(void);
};

// @Ok
// 0x80561934, 0x80561B20 and 0x80561D88
CSandModel::CSandModel(const char* model, i32 node, i32 canHit)
{
	this->InitItem(model);
	this->AttachTo(&MiscList);
	this->mNode = static_cast<u16>(node);
	if (!canHit)
		this->mCBodyFlags &= ~BODY_CAN_HIT;
}

// @Ok
CSandModel::~CSandModel(void)
{
	this->DeleteFrom(&MiscList);
}

// @Ok
// 0x80561B00
void CSandModel::AI(void)
{
	M3d_BuildTransform(this);
}

// The hill he sinks into.
class CSandBase : public CSandModel
{
	public:
		CSandBase(i32 node);
		void Place(const CVector* pos);
};

// @Ok
// 0x80561934
CSandBase::CSandBase(i32 node)
	: CSandModel("sbase2", node, 1)
{
	this->mFlags |= FLAGS_LIT;
	this->mpLight = &gSandLight;
	PSXRegion[this->mRegion].LowRes = 0;
}

// @Ok
// 0x80561A34
void CSandBase::Place(const CVector* pos)
{
	this->mPos.vx = pos->vx;
	this->mPos.vy = groundAt(pos->vx, pos->vz);
	this->mPos.vz = pos->vz;
}

// The hammer that his arm turns into.
class CSandHammer : public CSandModel
{
	public:
		CSandHammer(const char* model, i32 node)
			: CSandModel(model, node, 0) {}
		virtual void AI(void);
};

// @Ok
// 0x80561E64
void CSandHammer::AI(void)
{
	if (this->mAnimFinished)
		this->RunAnim(0, 0, -1);
	M3d_BuildTransform(this);
}

// Sand that flies up where a hammer comes down.
class CSandBurst : public CSandModel
{
	public:
		CSandBurst(const CVector* pos, i32 node);
		virtual void AI(void);
};

// @Ok
// 0x80561B20
CSandBurst::CSandBurst(const CVector* pos, i32 node)
	: CSandModel("sburst", node, 0)
{
	this->mHealth = 0;
	this->mPos = *pos;
}

// @Ok
// 0x80561C1C
void CSandBurst::AI(void)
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

// The whirlwind he travels in.
class CSandSpiral : public CSandModel
{
	public:
		enum EKind { COMES_DOWN, GOES_UP };

		CSandSpiral(const CVector* pos, i32 kind, i32 node);
		virtual void AI(void);

	private:
		enum { START, GROW, TURN, SHRINK };

		void ComeDown(void);
		void GoUp(void);

		i32 mKind;
		i32 mStep;
};

// @Ok
// 0x80560F6C
CSandSpiral::CSandSpiral(const CVector* pos, i32 kind, i32 node)
	: CSandModel("spiral", node, 0)
{
	this->mFlags |= 0x800 | FLAGS_LIT;
	this->mpLight = &gSandLight;
	this->mKind = kind;
	this->mStep = START;
	this->mPos = *pos;
	Spool_MaskFaceFlags(this->mRegion, 0x140, -1);
	PSXRegion[this->mRegion].LowRes = 0;
}

// @Ok
// 0x80561314
void CSandSpiral::ComeDown(void)
{
	switch (this->mStep)
	{
		case START:
			this->mPos.vy = groundAt(this->mPos.vx, this->mPos.vz) - 0x384000;
			sandSparks(this->mPos, &this->mAngles, 10, 0x20, 0x28, 0x1000);
			this->RunAnim(0, -1, -1);
			setScale(this, 0);
			this->mAngVel.vy = 0;
			this->mAngAcc.vy = 0x14;
			this->mFlags |= FLAG_SCALED;
			this->mStep++;
			break;
		case GROW:
			if (this->mScale.vy < 0x1000)
			{
				addScale(this, 0x800);
				this->mPos.vy += 0x1C2000;
				break;
			}
			this->mFlags &= ~FLAG_SCALED;
			this->RunAnim(0, -1, 0);
			this->mStep++;
			break;
		case TURN:
			if (!this->mAnimFinished)
				break;
			this->mStep = SHRINK;
			this->mFlags |= FLAG_SCALED;
			break;
		case SHRINK:
			if (this->mScale.vy > 0x400)
			{
				addScale(this, -0x400);
				break;
			}
			if (isQuiet())
			{
				i32 pick = Rnd(8);
				if (pick == 3 || pick == 5)
					say(0xF, pick == 3 ? 1 : 2, G_MECHLIST_PLAYER);
			}
			this->Die();
			break;
	}
}

// @Ok
// 0x80561658
void CSandSpiral::GoUp(void)
{
	switch (this->mStep)
	{
		case START:
			this->RunAnim(0, 0, 0);
			this->mPos.vy = groundAt(this->mPos.vx, this->mPos.vz);
			this->mAngVel.vy = 0;
			this->mAngAcc.vy = -0x14;
			setScale(this, 0x400);
			this->mFlags |= FLAG_SCALED;
			this->mStep++;
			break;
		case GROW:
			if (this->mScale.vy < 0x1000)
			{
				addScale(this, 0x400);
				break;
			}
			this->mFlags &= ~FLAG_SCALED;
			this->RunAnim(0, 0, -1);
			this->mStep++;
			break;
		case TURN:
			if (!this->mAnimFinished)
				break;
			this->mAngAcc.vy = 0;
			this->mStep = SHRINK;
			this->mFlags |= FLAG_SCALED;
			break;
		case SHRINK:
			if (this->mScale.vy > 0)
			{
				addScale(this, -0x800);
				this->mPos.vy -= 0x1C2000;
				break;
			}
			sandSparks(this->mPos, &this->mAngles, 10, 0x20, 0x28, 0x1000);
			this->Die();
			break;
	}
}

// @Ok
// 0x805610CC
void CSandSpiral::AI(void)
{
	if (this->mKind == COMES_DOWN)
		this->ComeDown();
	else
		this->GoUp();

	if (Rnd(100) < 15)
	{
		CVector pos = this->mPos;
		pos.vy -= Rnd(900) << 12;
		sandSparks(pos, &this->mAngles, 8, 0x20, 0x28, 0x1000);
	}

	if (this->mKind == COMES_DOWN && this->mFrame < 0x1E)
	{
		CPlayer* player = G_MECHLIST_PLAYER;
		u32 distance = Utils_CrapXZDist(this->mPos, player->mPos);
		if (distance < 300)
		{
			CVector away = player->mPos - this->mPos;
			i32 damage = ((0x1000 - (distance << 12) / 300) * 50 & 0xFFFF) >> 12;
			hitPlayer(0xE, 9, damage + 20, &away);
		}
	}
	this->mAngles.vy += this->mAngVel.vy;
	this->mAngVel.vy += this->mAngAcc.vy;
	M3d_BuildTransform(this);
}

// ------------------------------------------------------------ Sandman

const i32 HOOK_LEFT_HAMMER = 6;
const i32 HOOK_RIGHT_HAMMER = 10;
const i32 HOOK_LEFT_ARM = 7;
const i32 HOOK_RIGHT_ARM = 11;
const i32 HURT_TICKS = 60;
const i32 HOLD_TICKS = 240;
const i32 MAX_LIVES = 3;

class CSm2Sandman : public CBaddy
{
	public:
		CSm2Sandman(i16* pData, i32 node);
		virtual ~CSm2Sandman(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo*);
		void Draw(void);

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
			KNOCKED = 11
		};
		enum { MAX_PLATFORMS = 10 };

		void Next(i32 state);
		void Look(i32 speed, i32 margin);
		void Stop(void);
		void Start(void);
		void Decide(void);
		void Hammer(void);
		void HammerBoth(void);
		void Sink(void);
		void Rise(void);
		void GoAway(void);
		void Recover(void);
		void ComeBack(void);
		void Walk(void);
		void Roar(void);
		void Knocked(void);
		void MoveInAttack(i32 lastFrame, u32 tooNear, u32 tooFar);
		void HammerLands(CVector* pos, i32 hook, u32 crateRange);
		void KnockFromWall(const CVector* pos);
		i32 HammerTouches(const CVector* pos, u32 range) const;
		void Warn(const CVector* pos);
		void AvoidWalls(void);
		i32 IsClear(const CVector* to);
		i32 PlayerIsOnTrain(void);
		void MoveMapMark(void);

		i32 mHurtTimer;
		CBaddy* mPlatforms[MAX_PLATFORMS];
		CSandModel* mHammer;
		CSandBase* mBase;
		i32 mWait;
		i32 mWalks;
		i32 mAttacks;
		i32 mLives;
		i32 mGrey;
		i32 mGreyStep;
		i32 mRageTimer;
		i32 mHoldTimer;
		i32 mWantsRoar;
		i32 mGivesUp;
		i32 mPlayerWon;
		i32 mMapMark;
		i32 mKnockAnim;
};

static CSm2Sandman* gSandman;

// @Ok
// 0x80561F00
CSm2Sandman::CSm2Sandman(i16* pData, i32 node)
{
	i16* script = this->SquirtAngles(this->SquirtPos(pData));
	this->InitItem("sandman");
	this->mFlags |= FLAGS_LIT;
	this->mpLight = &gSandLight;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->field_21E = 0xAA;
	this->mRMinor = 0x7D;
	this->field_216 = 0x20;
	this->mPushVal = 0x40;
	this->mType = TYPE_SANDMAN;
	this->field_1F4 = node;
	this->mNode = static_cast<u16>(node);
	this->field_230 = 0;
	this->mLives = 2;
	this->mHealth = 200;
	this->field_2A8 |= 0x10201;
	this->ParseScript(reinterpret_cast<u16*>(script));
	Panel_CreateHealthBar(this, TYPE_SANDMAN);

	static const i16 box[6] = { 630, -630, 200, -200, 630, -630 };
	SModel* model = PSXRegion[this->mRegion].ppModels[0];
	model->Radius = 0x276000;
	memcpy(&model->Box, box, sizeof(box));
	this->field_31C.bothFlags = START;
	gSandman = this;
}

// @Ok
// 0x8056206C
CSm2Sandman::~CSm2Sandman(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	Panel_DestroyHealthBar();
	gBombDieRelatedTwo = 0;
	gBombDieTimerRelated = G_TIMER_RELATED;
	gBossRelated = 0;
	if (gSandman == this)
		gSandman = 0;
}

// @Bogus
void CSm2Sandman::Next(i32 state)
{
	this->field_31C.bothFlags = state;
	this->dumbAssPad = 0;
}

// @Bogus
void CSm2Sandman::Look(i32 speed, i32 margin)
{
	new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 0, speed, margin);
}

// @Bogus
void CSm2Sandman::Stop(void)
{
	this->mVel.vx = 0;
	this->mVel.vy = 0;
	this->mVel.vz = 0;
}

// @Ok
// 0x805647E4 and state 0 of 0x805620F8
void CSm2Sandman::Start(void)
{
	gBossRelated = reinterpret_cast<i32>(this);
	i32 count = 0;
	for (CBody* body = G_ENVIRONMENTAL_OBJECT_LIST; body && count < MAX_PLATFORMS;
			body = reinterpret_cast<CBody*>(body->mNextItem))
	{
		if (body->mType != TYPE_PLATFORM)
			continue;
		CBaddy* platform = static_cast<CBaddy*>(body);
		if (platform->field_218 & 0x10)
			this->mPlatforms[count++] = platform;
	}
	this->mHoldTimer = HOLD_TICKS;
	this->mMapMark = this->mPlatforms[0] ? this->mPlatforms[0]->mPos.vz : 0;
	G_CAMERA_LIST->SetMode(CAMERAMODE_UPSIDETEST);
	G_CAMERA_LIST->field_2A4 = 100;
	G_CAMERA_LIST->field_2A8 = 10;
	this->Next(DECIDE);
}

// @Ok
// 0x805648E0
i32 CSm2Sandman::PlayerIsOnTrain(void)
{
	for (i32 i = 0; i < MAX_PLATFORMS && this->mPlatforms[i]; i++)
	{
		if (G_MECHLIST_PLAYER->field_DBC == this->mPlatforms[i])
		{
			this->SendDeathPulse();
			return 1;
		}
	}
	return 0;
}

// @Ok
// 0x80562938
void CSm2Sandman::Decide(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	this->Neutralize();
	if (this->mPlayerWon || this->mHealth < 1)
	{
		this->Next(SINK);
		return;
	}
	if (player->mHealth < 1 || (this->mPlayerDist < 800 && player->field_E1C == PLAYER_HURT))
		this->mWantsRoar = 1;
	if (this->mGivesUp || this->mWantsRoar)
	{
		this->Next(this->mGivesUp ? SINK : ROAR);
		return;
	}
	if (this->mWalks > 2 || this->mAttacks > 6 || this->mPlayerDist >= 2000)
	{
		this->mWalks = 0;
		this->mAttacks = 0;
		this->Next(SINK);
		return;
	}
	if (this->mPlayerDist >= 800)
	{
		if (isQuiet())
		{
			switch (Rnd(9))
			{
				case 1: say(0x22, 3, this); break;
				case 3: say(0x22, 4, this); break;
				case 5: say(0x21, 0xD, this); break;
				case 7: say(0xE, 0xE, player); break;
			}
		}
		this->mWalks++;
		this->Next(WALK);
		return;
	}
	this->mWalks = 0;
	this->mAttacks++;
	if (isQuiet())
	{
		i32 pick = Rnd(6);
		if (pick == 3)
			say(0x21, 0xF, this);
		else if (pick == 4)
			say(0x22, 0xE, this);
	}
	if (Rnd(100) >= 70)
		this->Next(HAMMER_BOTH);
	else
		this->Next(Rnd(10) > 4 ? HAMMER_RIGHT : HAMMER_LEFT);
}

// @Ok
// Start of 0x80562B80 and 0x80563074: keeps the distance his arms need.
void CSm2Sandman::MoveInAttack(i32 lastFrame, u32 tooNear, u32 tooFar)
{
	if (this->dumbAssPad > 0 && this->mFrame <= lastFrame)
	{
		if (this->mPlayerDist < tooNear)
		{
			Utils_GetVecFromMagDir(&this->mVel, -14, &this->mAngles);
			return;
		}
		if (this->mPlayerDist >= tooFar)
		{
			Utils_GetVecFromMagDir(&this->mVel, 14, &this->mAngles);
			return;
		}
	}
	this->Stop();
}

// @Ok
// 0x8004ED38: spider sense
void CSm2Sandman::Warn(const CVector* pos)
{
	if (pos && Utils_CrapXZDist(*pos, G_MECHLIST_PLAYER->mPos) >= 800)
		return;
	Sm2_SpiderSense(pos ? 90 : 120);
}

// @Bogus
i32 CSm2Sandman::HammerTouches(const CVector* pos, u32 range) const
{
	return Utils_Dist(*pos, G_MECHLIST_PLAYER->mPos) < range;
}

// @Ok
// 0x8056440C and the parts around its calls
void CSm2Sandman::HammerLands(CVector* pos, i32 hook, u32 crateRange)
{
	Sm2_HookPosition(pos, this, hook);
	pos->vy = groundAt(pos->vx, pos->vz);
	CGrenadeWave* wave = new CGrenadeWave(pos, 200, 200, 0x50, 300, 10);
	wave->mAngle = 0x400;
	wave->mMask = -0x40;
	new CSandBurst(pos, this->mNode);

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
void CSm2Sandman::KnockFromWall(const CVector* pos)
{
	if (!playerHoldsWall() || Utils_CrapXZDist(*pos, G_MECHLIST_PLAYER->mPos) >= 800)
		return;
	hitPlayer(4, 0, 3, 0);
	G_MECHLIST_PLAYER->KnockSpideyFromCrawlPosition();
}

// @Ok
// 0x80562B80
void CSm2Sandman::Hammer(void)
{
	i32 isLeft = this->field_31C.bothFlags == HAMMER_LEFT;
	i32 hook = isLeft ? HOOK_LEFT_HAMMER : HOOK_RIGHT_HAMMER;
	CVector pos;
	this->MoveInAttack(0x22, 400, 0x227);
	if ((this->mAnim == 5 || this->mAnim == 6) && this->mFrame < 0x24)
	{
		Sm2_HookPosition(&pos, this, hook);
		this->Warn(&pos);
		if (this->mFrame > 0x14 && this->HammerTouches(&pos, 0x8D))
			hitPlayer(6, 8, 20, 0);
	}

	switch (this->dumbAssPad)
	{
		case 0:
			this->Look(0x50, 0x10);
			this->RunAnim(isLeft ? 5 : 6, 0, -1);
			this->mHammer = new CSandHammer(isLeft ? "slhammer" : "srhammer", this->mNode);
			SFX_PlayPos(0x8230, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame > 0x22)
			{
				this->Neutralize();
				this->HammerLands(&pos, hook, 0x8C);
				this->KnockFromWall(&pos);
				G_CAMERA_LIST->Shake(pos, CAMERASHAKE_MEDIUM);
				Sm2_ShakePad(6);
				this->dumbAssPad++;
			}
			// falls through
		case 2:
			if (!this->mAnimFinished)
				break;
			if (this->mHammer)
				this->mHammer->Die();
			this->mHammer = 0;
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x80563074
void CSm2Sandman::HammerBoth(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	CVector left, right;
	this->MoveInAttack(0x23, 500, 0x2BD);
	if (this->mAnim == 7 && this->mFrame < 0x25)
	{
		Sm2_HookPosition(&left, this, HOOK_LEFT_HAMMER);
		Sm2_HookPosition(&right, this, HOOK_RIGHT_HAMMER);
		this->Warn(&left);
		if (this->mFrame > 0x1B
				&& (this->HammerTouches(&left, 0x4E) || this->HammerTouches(&right, 0x4E)))
		{
			CVector away = player->mPos - this->mPos;
			hitPlayer(0xE, 0x1F, 30, &away);
			this->mWantsRoar = 1;
		}
	}

	switch (this->dumbAssPad)
	{
		case 0:
			this->Look(0x50, 0x10);
			this->RunAnim(7, 0, -1);
			SFX_PlayPos(0x8230, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 1:
		{
			if (this->mFrame <= 0x23)
				break;
			this->HammerLands(&left, HOOK_LEFT_HAMMER, 0x4D);
			this->HammerLands(&right, HOOK_RIGHT_HAMMER, 0x4D);
			CVector middle;
			middle.vx = (left.vx + right.vx) >> 1;
			middle.vz = (left.vz + right.vz) >> 1;
			middle.vy = groundAt(middle.vx, middle.vz);
			this->Neutralize();
			this->KnockFromWall(&middle);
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

// @Bogus
static void growBase(CItem* base, i32 sign)
{
	base->mScale.vx += sign * 0x80;
	base->mScale.vy += sign * 0x40;
	base->mScale.vz += sign * 0x80;
}

// @Ok
// 0x8056370C
void CSm2Sandman::Sink(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			setScale(this, 0x1000);
			this->mFlags &= ~(FLAG_SCALED | FLAG_HIDDEN);
			this->RunAnim(3, 0, -1);
			this->mBase = new CSandBase(this->mNode);
			this->mBase->Place(&this->mPos);
			this->mBase->mAngles = this->mAngles;
			this->mBase->mFlags |= FLAG_SCALED;
			setScale(this->mBase, 0x1000);
			this->mBase->mScale.vy = 0xA00;
			SFX_PlayPos(0x8231, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 1:
			if (!this->mAnimFinished)
			{
				growBase(this->mBase, 1);
				break;
			}
			this->mFlags |= FLAG_SCALED;
			this->dumbAssPad = 2;
			break;
		case 2:
			if (this->mScale.vy > 0x400)
			{
				addScale(this, -0x200);
				growBase(this->mBase, 1);
				break;
			}
			this->mFlags |= FLAG_HIDDEN;
			this->mCBodyFlags &= ~BODY_CAN_HIT;
			this->Next(GO_AWAY);
			break;
	}
}

// @Ok
// 0x80563968
void CSm2Sandman::Rise(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->mFlags &= ~FLAG_HIDDEN;
			this->mCBodyFlags |= BODY_CAN_HIT;
			this->RunAnim(4, 0, -1);
			setScale(this, 0x400);
			this->mFlags |= FLAG_SCALED;
			SFX_PlayPos(0x8231, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame < 0x14)
			{
				addScale(this, 0x96);
				growBase(this->mBase, -1);
				break;
			}
			setScale(this, 0x1000);
			this->mFlags &= ~FLAG_SCALED;
			this->mBase->Die();
			this->mBase = 0;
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
// 0x80563B14
void CSm2Sandman::GoAway(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			SFX_PlayPos(0x8235, &this->mPos, 0);
			new CSandSpiral(&this->mPos, CSandSpiral::GOES_UP, this->mNode);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mBase->mScale.vy > 0x400)
			{
				growBase(this->mBase, -1);
				break;
			}
			this->mBase->mFlags |= FLAG_HIDDEN;
			this->mBase->mCBodyFlags &= ~BODY_CAN_HIT;
			this->mWait = 0;
			this->dumbAssPad++;
			break;
		case 2:
			this->mWait++;
			if (this->mPlayerWon)
			{
				this->Die(0);
				this->Next(DECIDE);
				break;
			}
			this->mGrey = 0xD2;
			this->mGreyStep = -0x1E;
			if (this->mWait < 20)
			{
				if (this->mHealth > 0 && this->mWait > 9)
					this->Warn(0);
				break;
			}
			this->mPos = G_MECHLIST_PLAYER->mPos;
			if (this->mHealth > 0)
			{
				this->Next(COME_BACK);
				break;
			}
			Panel_DestroyHealthBar();
			if (++this->mLives > MAX_LIVES)
				this->mLives = MAX_LIVES;
			this->mHealth = static_cast<i16>(this->mLives * 100);
			Panel_CreateHealthBar(this, TYPE_SANDMAN);
			this->mHealth = 0;
			this->dumbAssPad++;
			break;
		case 3:
			this->Recover();
			break;
	}
}

// @Ok
// The last part of 0x80563B14: he is gone and gets his health back.
void CSm2Sandman::Recover(void)
{
	if (this->mGivesUp)
		return;
	this->mHealth += this->mLives >> 1;
	this->mGrey += this->mGreyStep;
	if (this->mGrey < 0x1E && this->mGreyStep < 0)
		this->mGreyStep = 0x1E;
	if (this->mGrey > 0xD2 && this->mGreyStep > 0)
		this->mGreyStep = -0x1E;
	if (this->mHealth >= this->mLives * 100)
	{
		this->Baddy_SendSignal();
		this->mHealth = static_cast<i16>(this->mLives * 100);
		this->mPos = G_MECHLIST_PLAYER->mPos;
		this->Next(COME_BACK);
	}
	else if (this->mHealth >= this->mLives * 90)
		this->Warn(0);
}

// @Ok
// 0x80563ED4
void CSm2Sandman::ComeBack(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Look(0x50, 0x10);
			SFX_PlayPos(0x8235, &this->mPos, 0);
			new CSandSpiral(&this->mPos, CSandSpiral::COMES_DOWN, this->mNode);
			this->mWait = 0;
			this->dumbAssPad++;
			break;
		case 1:
			if (++this->mWait != 20)
				break;
			this->mBase->mFlags &= ~FLAG_HIDDEN;
			this->mBase->mCBodyFlags |= BODY_CAN_HIT;
			this->dumbAssPad++;
			break;
		case 2:
			if (this->mBase->mScale.vy < 0x1040)
			{
				growBase(this->mBase, 1);
				break;
			}
			this->Neutralize();
			this->Next(RISE);
			break;
	}
}

// @Ok
// 0x80564088
void CSm2Sandman::Walk(void)
{
	if (this->mPlayerDist < 400)
		this->Stop();
	else if (this->mPlayerDist < 800)
	{
		Utils_GetVecFromMagDir(&this->mVel, 3, &this->mAngles);
		if (isQuiet())
		{
			i32 pick = Rnd(15);
			if (pick < 4)
				say(0x22, 0, this);
			else if (pick == 4)
				say(0x21, 0xE, this);
		}
	}
	else
		Utils_GetVecFromMagDir(&this->mVel, 10, &this->mAngles);

	switch (this->dumbAssPad)
	{
		case 0:
			this->RunAnim(0, 0, -1);
			this->Look(0x37, 500);
			this->dumbAssPad++;
			break;
		case 1:
		case 2:
			if (this->mAnimFinished)
			{
				this->RunAnim(this->dumbAssPad, 0, -1);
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
// 0x80564240
void CSm2Sandman::Roar(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Look(0x1E, 0x10);
			this->RunAnim(8, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame > 0xE)
			{
				SFX_PlayPos((Rnd(2) + 0x237) | 0x8000, &this->mPos, 0);
				this->dumbAssPad++;
			}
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
// 0x80564378
void CSm2Sandman::Knocked(void)
{
	if (this->dumbAssPad == 0)
	{
		this->Stop();
		this->RunAnim(this->mKnockAnim, 0, -1);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
	{
		this->mWantsRoar = 1;
		this->Next(DECIDE);
	}
}

// @Ok
// 0x80564764
i32 CSm2Sandman::IsClear(const CVector* to)
{
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = this->mPos;
	line.EndCoords = *to;
	M3dColij_InitLineInfo(&line);
	// also sets off the trigger faces for impacts (byte 0x89 of the line)
	gSm2ImpactTriggers = 1;
	M3dZone_LineToItem(&line, 1);
	gSm2ImpactTriggers = 0;
	return line.pItem == 0;
}

// @Ok
// 0x80564584
void CSm2Sandman::AvoidWalls(void)
{
	CVector step = this->mVel << 4;
	CVector goal = this->mPos + step;
	this->field_240 = goal;
	if (this->IsClear(&goal))
		return;
	for (i32 angle = 0; angle <= 0x800; angle += 0xCC)
	{
		for (i32 side = 0; side < 2; side++)
		{
			CVector turned;
			Utils_RotateY(&turned, &step, side ? -angle : angle);
			goal = this->mPos + turned;
			if (this->IsClear(&goal))
			{
				this->mVel = turned >> 4;
				return;
			}
		}
	}
}

// @Ok
// From 0x8056494C. The mark follows the train with a limited speed.
void CSm2Sandman::MoveMapMark(void)
{
	if (!this->mPlatforms[0])
		return;
	i32 most = this->field_80 << 15;
	i32 step = this->mPlatforms[0]->mPos.vz - this->mMapMark;
	this->mMapMark += step > most ? most : step;
}

// @Ok
// 0x805620F8
void CSm2Sandman::AI(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	this->RunTimer(&this->mHurtTimer);
	this->RunTimer(&this->mRageTimer);
	Sm2_SetBossHurt(this->mHurtTimer);
	if (this->mInputFlags & 1)
	{
		this->mInputFlags &= ~1;
		this->mGivesUp = 1;
	}

	if (this->field_31C.bothFlags == DECIDE)
		this->Decide();
	switch (this->field_31C.bothFlags)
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
	}
	if (!this->mPlayerWon)
		this->mPlayerWon = this->PlayerIsOnTrain();

	i32 state = this->field_31C.bothFlags;
	if (((state >= HAMMER_LEFT && state <= HAMMER_BOTH) || (state >= WALK && state <= KNOCKED))
			&& Rnd(100) < 15)
	{
		CVector pos;
		Sm2_HookPosition(&pos, this, Rnd(100) < 50 ? HOOK_LEFT_ARM : HOOK_RIGHT_ARM);
		sandSparks(pos, &this->mAngles, 8, 0x10, 0x19, 0x1000);
	}
	if (this->mHealth < 1)
		this->mHealth = 0;

	cleanUp(this);
	this->mVel.vy = 0;
	this->AvoidWalls();
	// slower while the player aims something at him
	if (!player->mHeldObject || this->mPlayerDist > 0x5DB)
		this->mHoldTimer = HOLD_TICKS;
	else if (this->RunTimer(&this->mHoldTimer))
		this->mVel = this->mVel >> 1;
	this->DoPhysics(0);
	this->mPos.vy = groundAt(this->mPos.vx, this->mPos.vz) + this->mScale.vy * -0xAA;

	if (this->mBase)
	{
		this->mBase->Place(&this->mPos);
		this->mBase->mAngles = this->mAngles;
	}
	if (this->mHammer)
	{
		this->mHammer->mPos = this->mPos;
		this->mHammer->mAngles = this->mAngles;
	}
	this->MoveMapMark();
	M3d_BuildTransform(this);
}

// @Ok
// 0x80562630
i32 CSm2Sandman::Hit(SHitInfo* hit)
{
	i32 state = this->field_31C.bothFlags;
	if (state >= SINK && state <= COME_BACK)
		return 0;
	this->mHurtTimer = HURT_TICKS;
	this->mWalks = 0;
	this->mAttacks = 0;
	i32 kind = Sm2_BossHitKind(hit);
	i32 damage = hit->field_0 & 4 ? hit->field_8 : 0;
	this->field_318 = kind;

	switch (kind)
	{
		case 0:
		case 2:
		case SM2_HIT_WEB:
		case SM2_HIT_DOME:
			if (!this->mRageTimer)
				this->mWantsRoar = 1;
			else if (isQuiet() && Rnd(10) < 4)
				say(0x22, 5, this);
			this->mHealth -= damage >> (Utils_GetValueFromDifficultyLevel(0, 1, 1, 1) ? 3 : 2);
			if (this->mHealth < 0)
				this->mHealth = 0;
			return 1;
		case SM2_HIT_THROWN:
		case 0x12:
			break;
		default:
			return 1;
	}

	SFX_PlayPos((Rnd(3) + 0x22D) | 0x8000, &this->mPos, 0);
	if (isQuiet())
	{
		i32 pick = Rnd(10);
		if (pick == 2)
			say(0x22, 1, this);
		else if (pick >= 6)
			say(0xF, 3, G_MECHLIST_PLAYER);
	}
	if (this->mHammer)
	{
		this->mHammer->Die();
		this->mHammer = 0;
	}
	if (state == KNOCKED)
		return 1;
	if (kind == SM2_HIT_THROWN && damage == 200)
		this->mHealth = 0;
	else
		this->mHealth -= kind == SM2_HIT_THROWN ? 50 : 100;
	if (this->mHealth < 0)
		this->mHealth = 0;

	CVector facing;
	Utils_GetVecFromMagDir(&facing, 10, &this->mAngles);
	i32 fromBehind = hit->field_C.vx * facing.vx + hit->field_C.vz * facing.vz >= 1;
	this->mKnockAnim = fromBehind ? 10 : 9;
	this->Next(KNOCKED);
	return 1;
}

// ------------------------------------------------------------ the panel

// @Bogus
static i32 mapX(i32 z)
{
	i32 x = ((z >> 12) + 0x37DC) * 0x1A4 / 0x115F8;
	if (x < 0)
		x = 0;
	else if (x > 0x1A4)
		x = 0x1A4;
	return x + 0x26;
}

// @Ok
// 0x8056494C, and the bar from 0x80563B14
void CSm2Sandman::Draw(void)
{
	if (this->field_31C.bothFlags == GO_AWAY && this->dumbAssPad == 3 && !this->mGivesUp)
	{
		PlatMarkPolys mark(PLAT_POLY_PANEL_RIGHT);
		u8 grey = static_cast<u8>(this->mGrey);
		DCPanel_DrawFlatShadedPoly(2.0f, 0x129, 0x1D, 0x9A, 7, grey, grey, grey, 0, 3);
	}
	if (gBossRelated != reinterpret_cast<i32>(this) || G_SCENE_BARS > 0)
		return;
	// the PAL picture of the PS1 has 256 lines, ours 240
	const i32 LIFT = 14;
	const u32 GREY = 0x808080;
	Sm2_DrawPicture(0x8C5F1F80, mapX(this->mMapMark), 0xE3 - LIFT, 1.0f, GREY);
	Sm2_DrawPicture(0x97A982BB, mapX(G_MECHLIST_PLAYER->mPos.vz), 0xE3 - LIFT, 1.0f, GREY);
	for (i32 i = 0; i < 14; i++)
		Sm2_DrawPicture(0xC5DA35C0, 0x26 + i * 0x1E, 0xE9 - LIFT, 2.0f, GREY);
	Sm2_DrawPicture(0x15BC9BF6, 0xB, 0xE7 - LIFT, 2.0f, GREY);
	Sm2_DrawPicture(0x08F6B2B9, 0x1CA, 0xE7 - LIFT, 2.0f, GREY);
}

// @Ok
// The drawing in 0x80560C60. All walls at one place show the same health.
static void drawWallHealth(const CBaddy* wall)
{
	PlatMarkPolys mark(PLAT_POLY_PANEL_RIGHT);
	Sm2_DrawPicture(0x2E759205, 0x1C1, G_SCENE_BARS + 0x37, 2.9999f, 0x808080);
	for (i32 i = 0; i < 3; i++)
		Sm2_DrawPanelFrame(1, 0x1D7, G_SCENE_BARS + 0x5A + i * 0x10, 3.0f);
	Sm2_DrawPanelFrame(2, 0x1D7, G_SCENE_BARS + 0x88, 3.0f);
	i32 height = wall->mHealth / Utils_GetValueFromDifficultyLevel(1, 2, 3, 4) * 0x38 / 100;
	if (height < 0)
		height = 0;
	if (height < 0x38)
		DCPanel_DrawFlatShadedPoly(3.0f, 0x1D3, G_SCENE_BARS + 0x52, 9, 0x38 - height, 0, 0, 0, 0, 0);
	if (height)
		DCPanel_DrawFlatShadedPoly(3.0f, 0x1D3, G_SCENE_BARS + 0x8A - height, 9, height, 0xA0, 0xA0, 0, 0, 0);
}

// @Ok
void Sm2_DrawSandmanPanel(void)
{
	if (gSandman)
		gSandman->Draw();
	for (CBaddy* baddy = G_BADDY_LIST; baddy;
			baddy = reinterpret_cast<CBaddy*>(baddy->mNextItem))
	{
		if (baddy->mType == TYPE_WALL)
		{
			drawWallHealth(baddy);
			break;
		}
	}
}

// ------------------------------------------------------------ the camera

#define G_CAMERA_LOOK_ANGLE (*reinterpret_cast<i32*>(0x00548858))
#define G_CAMERA_DISTANCE (*reinterpret_cast<i32*>(0x0054885C))
#define G_CAMERA_OFFSET (*reinterpret_cast<CVector*>(0x0056F260))

// @Ok
// 0x8007EF50. The tripod stands beside the trains and moves along with the
// player.
void Sm2_CameraSandman(CCamera* camera)
{
	const i32 YAW_MIN = 0x738, YAW_MAX = 0x8C8;
	const i32 PITCH_MIN = 0xAF, PITCH_MAX = 0x1F4;
	CPlayer* player = G_MECHLIST_PLAYER;
	camera->field_13C = camera->mTripod;
	if (camera->field_100)
	{
		camera->field_104.vx = 0xDE8000;
		camera->field_104.vy = -0x106D000;
		camera->field_104.vz = camera->mTripod->mPos.vz - 0x384000;
		if (player->field_1AC)
			camera->SetFixedPosAnglesMode(&camera->mPos, &camera->field_1E4, 0);
	}
	G_CAMERA_OFFSET.vx = 0;
	G_CAMERA_OFFSET.vz = 0;

	CSVector aim;
	Utils_CalcAim(&aim, &camera->field_104, &camera->field_13C->mPos);
	i32 pitch = aim.vx & 0xFFF;
	i32 yaw = aim.vy & 0xFFF;
	camera->field_234 = static_cast<i16>(pitch < PITCH_MIN || pitch > PITCH_MAX ? PITCH_MIN : pitch);
	camera->field_236 = static_cast<i16>(yaw < YAW_MIN ? YAW_MIN : yaw > YAW_MAX ? YAW_MAX : yaw);
	G_CAMERA_DISTANCE = 0x400;
	G_CAMERA_LOOK_ANGLE = 0;
	camera->CM_Normal();
	camera->field_100 = player->field_1AC == 0;
}

// @Ok
CBody* Sm2_CreateSandman(i16* pData, i32 node)
{
	return new CSm2Sandman(pData, node);
}

// @Ok
CBody* Sm2_CreateSandWall(i32 type, i32 node)
{
	return new CSm2SandWall(type, node);
}
