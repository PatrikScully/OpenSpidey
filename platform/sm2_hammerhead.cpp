#include "sm2_hammerhead.h"
#include "sm2_boss.h"
#include "plat.h"

#include <cstring>

#include "../src/ai.h"
#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/chopper.h"
#include "../src/effects.h"
#include "../src/exp.h"
#include "../src/m3dcolij.h"
#include "../src/m3dutils.h"
#include "../src/m3dzone.h"
#include "../src/mem.h"
#include "../src/message.h"
#include "../src/panel.h"
#include "../src/ps2funcs.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2m3d.h"
#include "../src/ps2redbook.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/trig.h"
#include "../src/utils.h"

enum
{
	TYPE_CHOPPER = 318,
	TYPE_HAMMERHEAD = 337
};

enum
{
	XA_PLAYER = 0x11,
	XA_HAMMERHEAD = 0x20
};

enum
{
	SOUND_IMPACT = 0x11,
	SOUND_SMACK_FIRST = 0x823D,
	SOUND_PUNCH = 0x823C,
	SOUND_HITS_WALL = 0x8240,
	SOUND_GRAB = 0x8241,
	SOUND_SHOOT = 0x8242,
	SOUND_SHOOT_RUNNING = 0x8243,
	SOUND_BURST = 0x8244,
	SOUND_HURT_FIRST = 0x8245,
	SOUND_TAUNT_FIRST = 0x8248,
	SOUND_DIE = 0x824A,
	SOUND_STEP = 0x824B,
	SOUND_LOSES_GUN = 0x8257
};

// hooks of his model
enum
{
	HOOK_HAND = 9,
	HOOK_MUZZLE = 0xF,
	HOOK_BARREL = 0x10,
	HOOK_GUN = 0x11,
	HOOK_HEAD = 0x12,
	HOOK_PLAYER_HEAD = 7
};

const u16 FLAGS_LIT = 0x480;
const u16 BODY_CAN_HIT = 0x10;
// in field_2A8
const i32 SAW_PLAYER = 0x800;

// player states
const u32 PLAYER_SWINGS = 0x800;
const u32 PLAYER_AIMS_WEB = 0x4000;
const u32 PLAYER_PULLS_WEB = 0x8000;
const u32 PLAYER_SHOOTS_WEB = 0x10000;
const u32 PLAYER_THROWS_WITH_WEB = 0x20000;
const u32 PLAYER_HURT = 0x800000;
const u32 PLAYER_LIES = 0x20000000;

// The ground of the room behind the window, and of the roof around it.
const i32 GROUND_INSIDE = -0x2000;
const i32 GROUND_OUTSIDE = 0xA8000;
const i32 FEET = 0x64000;
const i32 HEIGHT_INSIDE = GROUND_INSIDE - FEET;
const i32 HEIGHT_OUTSIDE = GROUND_OUTSIDE - FEET;

// 0x800A5938
static SLight gHammerheadLight =
{
	{ { -2047, -2047, -2047 }, { 0, -2047, 0 }, { 1200, -2047, 3000 } }, 0,
	{ { 2336, 2000, 2400 }, { 2608, 2000, 2400 }, { 2592, 2000, 2400 } }, 0,
	{ 1920, 1920, 1920 }
};

// @Bogus
static i32 isQuiet(void)
{
	return G_REDBOOK_XA_CURRENT_PRIORITY == -1;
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
		for (CMessage* message = baddy->pMessage; message; message = message->mNext)
			message->field_10 |= 1;
		baddy->CleanUpMessages(0, 0);
	}
	if (baddy->mAIProcList)
	{
		baddy->mAIProcList->Execute();
		baddy->CleanUpAIProcList(0);
	}
}

// @Bogus
static void normalise(CVector* v)
{
	VectorNormal(reinterpret_cast<VECTOR*>(v), reinterpret_cast<VECTOR*>(v));
}

// @Bogus
static void hitPlayer(i32 damage)
{
	SHitInfo hit;
	memset(&hit, 0, sizeof(hit));
	hit.field_0 = 4;
	hit.field_8 = static_cast<u16>(damage);
	G_MECHLIST_PLAYER->Hit(&hit);
}

// @Ok
// 0x804A7400. 1 when nothing is in between, else the place of the wall.
static i32 lineIsFree(const CVector* from, const CVector* to, i32 withBaddies, CVector* wall)
{
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = *from;
	line.EndCoords = *to;
	M3dColij_InitLineInfo(&line);
	// also sets off the trigger faces for impacts (byte 0x89 of the line)
	gSm2ImpactTriggers = 1;
	G_TRIGGER_COLLISION_CHECK = 0;
	G_LINE_OF_SIGHT_CHECK = 1;
	G_BADDY_COLLISION_CHECK = withBaddies;
	M3dZone_LineToItem(&line, 1);
	gSm2ImpactTriggers = 0;
	G_LINE_OF_SIGHT_CHECK = 0;
	G_BADDY_COLLISION_CHECK = 0;
	if (!line.pItem)
		return 1;
	if (wall)
		*wall = line.Position;
	return 0;
}

// @Ok
// 0x804A74E4. The level has only two heights he can stand on.
static i32 floorAt(CVector* pos)
{
	i32 ground = Utils_GetGroundHeight(pos, 300, 300, 0);
	if (ground == -1)
		return -1;
	return ground < 1 ? GROUND_INSIDE : GROUND_OUTSIDE;
}

// @Bogus
static i32 isBetween(i32 value, i32 low, i32 high)
{
	return value > low && value < high;
}

// @Ok
// In 0x804A1528. The room is a rectangle without its four corners.
static i32 isInsideRoom(const CVector* pos)
{
	if (!isBetween(pos->vx, -0x3135000, -0x1DAF000) || !isBetween(pos->vz, -0x472000, 0xF12000))
		return 0;
	i32 inSideStrip = pos->vx <= -0x2FAC001 || pos->vx >= -0x1F36FFF;
	i32 inEndStrip = pos->vz >= 0xD89001 || pos->vz <= -0x2EA001;
	return !(inSideStrip && inEndStrip);
}

// ------------------------------------------------------------- effects

// A trail that hangs on one hook of a body.
class CHookTrail : public CSmokeTrail
{
	public:
		CHookTrail(CSuper* body, i32 hook, i32 life, i32 r, i32 g, i32 b);
		virtual void Move(void);

	private:
		i32 mCount;
		i32 mHook;
		CSuper* mBody;
		i32 mLife;
};

// @Ok
// 0x804A0E20
CHookTrail::CHookTrail(CSuper* body, i32 hook, i32 life, i32 r, i32 g, i32 b)
	: CSmokeTrail(&body->mPos, life, r, g, b)
{
	this->mCount = 1;
	this->mBody = body;
	this->mHook = hook;
	this->mLife = life;
	this->field_48--;
	CVector pos;
	Sm2_HookPosition(&pos, body, hook);
	this->SetPos(pos);
}

// @Ok
// 0x804A0ECC
void CHookTrail::Move(void)
{
	if (this->mCount++ == this->mLife)
	{
		this->Die();
		return;
	}
	CVector pos;
	Sm2_HookPosition(&pos, this->mBody, this->mHook);
	this->SetPos(pos);
}

// frames until the next bullet can hurt the player, his field 0x2CC
static i32 gBulletPause;

class CHammerheadBullet : public CGLine
{
	public:
		CHammerheadBullet(const CVector* from, const CVector* to, i32 damage);
		virtual void Move(void);

	private:
		enum { SPEED = 300, MIN_LENGTH = 5000, PAUSE = 0x12 };

		CVector PointAt(i32 distance) const;

		CVector mFrom;
		CVector mDirection;
		i32 mTail;
		i32 mHead;
		i32 mLength;
		SVECTOR mNormal;
		i32 mHitsWall;
		i32 mDamage;
};

// @Ok
// 0x804A02A0 and 0x804A031C
CHammerheadBullet::CHammerheadBullet(const CVector* from, const CVector* to, i32 damage)
{
	this->mDamage = damage;
	this->mHitsWall = 0;
	this->SetRGB0(0x10, 0x10, 0x10);
	this->SetRGB1(0xFF, 0xFF, 0xFF);
	this->mCodeBGR0 |= 0x2000000;

	this->mFrom = *from;
	this->mStart = *from;
	this->mEnd = *from;
	CVector way = *to - *from;
	this->mLength = way.Length();
	if (!this->mLength)
	{
		this->Die();
		return;
	}
	this->mDirection = way / this->mLength;
	if (this->mLength < MIN_LENGTH)
		this->mLength = MIN_LENGTH;

	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = *from;
	line.EndCoords = *from + this->mDirection * this->mLength;
	M3dColij_InitLineInfo(&line);
	G_LINE_OF_SIGHT_CHECK = 1;
	M3dZone_LineToItem(&line, 1);
	G_LINE_OF_SIGHT_CHECK = 0;
	if (line.pItem)
	{
		this->mHitsWall = 1;
		this->mNormal.vx = line.Normal.vx;
		this->mNormal.vy = line.Normal.vy;
		this->mNormal.vz = line.Normal.vz;
		way = line.Position - *from;
		this->mLength = way.Length();
	}
	this->mHead = -Rnd(200);
	this->mTail = this->mHead - 250;
}

// @Bogus
CVector CHammerheadBullet::PointAt(i32 distance) const
{
	if (distance < 0)
		distance = 0;
	else if (distance > this->mLength)
		distance = this->mLength;
	return this->mFrom + this->mDirection * distance;
}

// @Ok
// 0x804A0698
void CHammerheadBullet::Move(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	this->mTail += SPEED;
	this->mHead += SPEED;
	this->mStart = this->PointAt(this->mTail);
	this->mEnd = this->PointAt(this->mHead);

	if (this->mTail <= this->mLength)
	{
		CVector place;
		if (!M3dColij_LineToSphere(&this->mStart, &this->mEnd, &place, player, 0, 0x1000))
			return;
		if (gBulletPause < 1)
		{
			gBulletPause = PAUSE;
			hitPlayer(this->mDamage);
			if (playerHoldsWall())
				player->KnockSpideyFromCrawlPosition();
		}
	}
	else if (this->mHitsWall)
	{
		// the same mark and bouncing line as the bullets of the chopper
		new CSniperSplat(&this->mEnd, &this->mNormal);
		if (Rnd(9) == 0)
		{
			i32 dot = ((this->mDirection.vx >> 6) * (this->mNormal.vx >> 6)
				+ (this->mDirection.vy >> 6) * (this->mNormal.vy >> 6)
				+ (this->mDirection.vz >> 6) * (this->mNormal.vz >> 6)) >> 6;
			i32 scale = 11 * dot / 10;
			CVector bounce;
			bounce.vx = 1000 * (this->mDirection.vx - ((scale * this->mNormal.vx) >> 6));
			bounce.vy = 1000 * (this->mDirection.vy - ((scale * this->mNormal.vy) >> 6));
			bounce.vz = 1000 * (this->mDirection.vz - ((scale * this->mNormal.vz) >> 6));
			i32 length = bounce.Length();
			if (length)
				bounce /= length;
			bounce.vx += Rnd(2001) - 1000;
			bounce.vy += Rnd(2001) - 1000;
			bounce.vz += Rnd(2001) - 1000;
			new CPingLine(&this->mEnd, &bounce, 255, 255, 255, 100, 150, 150);
			SFX_PlayPos(0x81E6, &this->mEnd, 6);
		}
	}
	this->Die();
}

// ------------------------------------------------------------- the gun

// The gun is a body of its own, so a web can pull it out of his hands.
class CHammerheadGun : public CBaddy
{
	public:
		CHammerheadGun(void);
		virtual ~CHammerheadGun(void);
		virtual void AI(void);
		virtual u8 TugImpulse(CVector*, CVector*, CVector*);

		i32 IsPulled(void) const;
		void BurstWebs(void);
		i32 IsFlying(void) const;
		void Fly(void);
		void ChooseLanding(void);
};

// @Ok
// 0x804A0B1C
CHammerheadGun::CHammerheadGun(void)
{
	this->InitItem("hamgun");
	this->mFlags |= FLAGS_LIT;
	this->mpLight = &gHammerheadLight;
	PSXRegion[this->mRegion].LowRes = 0;
	this->mRMinor = 5;
	this->field_216 = 0x20;
	this->field_21E = 10;
	this->field_230 = 0;
	this->mPushVal = 0;
	this->mHealth = 100;
	this->field_2A8 |= 0x4000;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
}

// @Ok
// 0x804A0BDC
CHammerheadGun::~CHammerheadGun(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
}

// @Ok
// 0x804A0C40
void CHammerheadGun::AI(void)
{
	cleanUp(this);
	M3d_BuildTransform(this);
}

// @Ok
// 0x804A0D9C
u8 CHammerheadGun::TugImpulse(CVector*, CVector*, CVector* path)
{
	if (path)
		Mem_Delete(path);
	this->field_2A8 &= ~8;
	if (!isQuiet() && G_REDBOOK_XA_RELATED_ONE == XA_HAMMERHEAD)
		Redbook_XAStop();
	if (gBossRelated)
		SFX_PlayPos(SOUND_LOSES_GUN, &reinterpret_cast<CBody*>(gBossRelated)->mPos, 0);
	return 1;
}

// @Ok
// 0x804A0CDC
i32 CHammerheadGun::IsPulled(void) const
{
	return this->field_10C.pWhatever != 0;
}

// @Ok
// 0x804A0CF4
void CHammerheadGun::BurstWebs(void)
{
	Sm2_BurstWeb(&this->field_104);
	Sm2_BurstWeb(&this->field_10C);
}

// @Ok
i32 CHammerheadGun::IsFlying(void) const
{
	return this->mAnim == 0x1E && this->mFrame < 0x19;
}

// @Ok
// in 0x804A1528
void CHammerheadGun::Fly(void)
{
	if (Utils_CrapDist(this->mPos, this->field_240) < 0x15)
	{
		this->mVel.vx = 0;
		this->mVel.vy = 0;
		this->mVel.vz = 0;
		this->mPos = this->field_240;
		return;
	}
	this->mPos += this->mVel;
	if (this->mPos.vy > this->field_240.vy)
		this->mPos.vy = this->field_240.vy;
	this->mAngles.vy += static_cast<i16>(100 + Rnd(200));
}

// @Ok
// Start of 0x804A505C and 0x804A53AC: it lands behind or beside the player.
void CHammerheadGun::ChooseLanding(void)
{
	CVector way = G_MECHLIST_PLAYER->mPos - this->mPos;
	way >>= 12;
	way.vy = 0;
	normalise(&way);
	this->field_240 = this->mPos + way * 0x28A;
	CVector wall;
	if (!lineIsFree(&this->mPos, &this->field_240, 0, &wall))
		this->field_240 = wall;
	i32 ground = floorAt(&this->field_240);
	if (ground != -1)
		this->field_240.vy = ground;
	this->mVel = (this->field_240 - this->mPos) / 12;
}

// ---------------------------------------------------------- Hammerhead

class CSm2Hammerhead : public CBaddy
{
	public:
		CSm2Hammerhead(i16* pData, i32 node);
		virtual ~CSm2Hammerhead(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo*);
		virtual void CreateCombatImpactEffect(CVector*, i32);

	private:
		enum EState
		{
			START,
			SHOOT,
			SHOOT_UP,
			SHOOT_HIGH,
			BURST,
			BLOCK,
			STAGGER,
			GRAB,
			THROW_DOWN,
			THROW_BACK,
			MISSED_GRAB,
			PUNCH,
			WALK,
			RUN,
			JUMP,
			FETCH_GUN,
			RAM_AND_FETCH_GUN,
			CHARGE,
			LONG_CHARGE,
			RAM,
			TAUNT,
			HIT_WALL,
			DIE,
			DECIDE
		};
		enum { STARS = 5, STAR_LAYERS = 3 };

		void Next(i32 state);
		void Play(i32 anim, i32 end);
		void Look(CBody* body, CVector* pos, i32 speed);
		void Say(i32 channel);
		void SayThreat(void);
		void Threaten(void);
		i32 Passed(i32 frame) const;
		void StopWalking(void);
		void Halt(void);
		void Forward(i32 speed);
		void Smack(i32 hook);
		void Ram(i32 damage);
		void Trails(i32 r, i32 g, i32 b);
		void MuzzleFlash(CVector* pos);
		void Shoot(CVector* from, CVector* to, i32 damage);
		void ShootAhead(i32 flashAhead);
		void StopGunSound(void);
		void GunSound(i32 sound);
		i32 AngleState(void);
		i32 IsNearEnoughToRam(void) const;

		void Steps(void);
		void StandOnFloor(void);
		void WatchRoom(void);
		void WatchPlayer(void);
		void WatchWebs(void);
		void Start(void);
		void Decide(void);
		void DecideAttack(void);
		i32 TryToCharge(i32 state, u32 nearest, i32 chance);
		void GoTo(const CVector* pos, u32 runFrom);

		void DoShoot(void);
		void DoBurst(void);
		void DoBlock(void);
		void DoStagger(void);
		void DoGrab(void);
		void HoldPlayer(void);
		void LetPlayerGo(i32 anim);
		void DoThrowDown(void);
		void DoThrowBack(void);
		void DoMissedGrab(void);
		void DoPunch(void);
		void DoWalk(void);
		void DoRun(void);
		void DoJump(void);
		void DoFetchGun(void);
		void DoRamAndFetchGun(void);
		void PickGunUp(void);
		void WalkToGun(void);
		void DoCharge(void);
		void DoLongCharge(void);
		i32 EndOfCharge(void);
		void DoRam(void);
		void DoTaunt(void);
		void DoHitWall(void);
		void DoDie(void);

		i32 AvoidWalls(void);
		void MoveGun(void);
		void DrawShadow(void);
		void UpdateStars(CSuper* body, i32 hook, i32 isOn);

		i32 mHurtTimer;
		CVector mLastSeen;
		CVector mNextSeen;
		CVector mWindow;
		CVector mJumpFromInside;
		CVector mJumpFromOutside;
		CVector mBehindWindow;
		CHammerheadGun* mGun;
		CQuadBit* mShadow;
		CVector mChargeStart;
		i32 mChargeLength;
		CSVector mThrowAngles;
		i32 mMustBlock;
		i32 mPlayerPulls;
		i32 mHasPlayer;
		i32 mHasAttacked;
		i32 mSentSignal;
		i32 mCanFollow;
		i32 mPlayerInside;
		i32 mMayCharge;
		i32 mMayMentionRoof;
		i32 mShots;
		i32 mSteps;
		i32 mTurn;
		i32 mHits;
		i32 mHitsToBurst;
		i32 mWebHits;
		i32 mTimer;
		i32 mNextAnim;
		CSuper* mStarsBody;
		CFlatBit* mStars[STAR_LAYERS][STARS];
		i32 mStarLight[STAR_LAYERS];
		u16 mStarAngle[STARS];
		u16 mStarPhase[STARS];
		u32 mGunSound;
		void (*mPlayerCallback)(CPlayer*);
		i32 mLastFrame;
};

// @Bogus
static i32 fullHealth(void)
{
	return Utils_GetValueFromDifficultyLevel(500, 550, 650, 675);
}

// @Bogus
static CVector point(i32 x, i32 y, i32 z)
{
	return CVector(x, y, z);
}

// @Ok
// 0x804A0FC8
CSm2Hammerhead::CSm2Hammerhead(i16* pData, i32 node)
{
	i16* script = this->SquirtAngles(this->SquirtPos(pData));
	this->InitItem("hamhead");
	this->mFlags |= FLAGS_LIT;
	this->mpLight = &gHammerheadLight;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->field_21E = 100;
	this->mRMinor = 0xA0;
	this->field_216 = 0x20;
	this->mType = TYPE_HAMMERHEAD;
	this->field_1F4 = node;
	this->mNode = static_cast<u16>(node);
	this->field_230 = 0;
	this->mPushVal = 0x40;
	this->field_2A8 |= 1;
	this->mHealth = static_cast<i16>(fullHealth());
	this->ParseScript(reinterpret_cast<u16*>(script));
	Panel_CreateHealthBar(this, TYPE_HAMMERHEAD);

	this->mWindow = point(-0x2797000, GROUND_INSIDE, 0xEF6000);
	this->mJumpFromInside = point(-0x2797000, GROUND_INSIDE, 0xE3F000);
	this->mJumpFromOutside = point(-0x2797000, GROUND_OUTSIDE, 0xFAD000);
	this->mBehindWindow = point(-0x2778000, HEIGHT_INSIDE, 0x753000);
	this->mCanFollow = 1;
	this->mMayMentionRoof = 1;
	this->field_31C.bothFlags = START;
}

// @Ok
// 0x804A1164
CSm2Hammerhead::~CSm2Hammerhead(void)
{
	delete this->mShadow;
	for (i32 layer = 0; layer < STAR_LAYERS; layer++)
		for (i32 i = 0; i < STARS; i++)
			delete this->mStars[layer][i];
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	Panel_DestroyHealthBar();
	gBossRelated = 0;
}

// @Bogus
// Lets the player go when a hit ends the grab. The PS1 has no check for that.
void CSm2Hammerhead::Next(i32 state)
{
	if (this->mPlayerCallback && state != THROW_DOWN && state != THROW_BACK)
		this->LetPlayerGo(0xAC);
	this->field_31C.bothFlags = state;
	this->dumbAssPad = 0;
}

// @Ok
// 0x804A75F8. The gun has the same animations.
void CSm2Hammerhead::Play(i32 anim, i32 end)
{
	this->RunAnim(anim, 0, end);
	if (this->mGun)
		this->mGun->RunAnim(anim, 0, end);
	this->mLastFrame = 0;
}

// @Bogus
void CSm2Hammerhead::Look(CBody* body, CVector* pos, i32 speed)
{
	new CAIProc_LookAt(this, body, pos, 0, speed, 0x10);
}

// @Bogus
void CSm2Hammerhead::Say(i32 channel)
{
	Redbook_XAPlayPos(XA_HAMMERHEAD, channel, &this->mPos, 0xA0);
}

// @Bogus
void CSm2Hammerhead::SayThreat(void)
{
	if (G_MECHLIST_PLAYER->mHealth >= 0x1E)
		this->Say(8);
	else
		this->Say(Rnd(10) < 5 ? 0xF : 9);
}

// @Bogus
void CSm2Hammerhead::Threaten(void)
{
	if (isQuiet() && Rnd(100) > 0x4B)
		this->SayThreat();
}

// @Ok
// 0x804A240C
i32 CSm2Hammerhead::Passed(i32 frame) const
{
	return this->mLastFrame < frame && frame <= this->mFrame;
}

// @Bogus
void CSm2Hammerhead::StopWalking(void)
{
	this->mVel.vx = 0;
	this->mVel.vy = 0;
	this->mVel.vz = 0;
}

// @Bogus
// Stops the turn but not the movement.
void CSm2Hammerhead::Halt(void)
{
	this->MarkAIProcList(1, 0, 0);
	this->mAcc.vx = 0;
	this->mAcc.vy = 0;
	this->mAcc.vz = 0;
}

// @Bogus
void CSm2Hammerhead::Forward(i32 speed)
{
	Utils_GetVecFromMagDir(&this->mVel, speed, &this->mAngles);
}

// @Ok
// 0x804A27A8
void CSm2Hammerhead::CreateCombatImpactEffect(CVector* pos, i32 size)
{
	G_MECHLIST_PLAYER->CreateCombatImpactEffect(pos, size);
}

// @Bogus
void CSm2Hammerhead::Smack(i32 hook)
{
	CVector pos;
	Sm2_HookPosition(&pos, this, hook);
	this->CreateCombatImpactEffect(&pos, 0);
	SFX_PlayPos(SOUND_IMPACT, &pos, 0);
}

// @Bogus
static void turnPlayerFrom(CVector* from)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	CSVector angles;
	Utils_CalcAim(&angles, from, &player->mPos);
	angles.vx = 0;
	CVector away;
	Utils_GetVecFromMagDir(&away, 0x1000, &angles);
	away >>= 12;
	player->PriorToVenomDistanceAttack(away);
}

// @Ok
// In 0x804A53AC and 0x804A6294: his head hits the player.
void CSm2Hammerhead::Ram(i32 damage)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (player->field_E1C != PLAYER_LIES)
	{
		SHitInfo hit;
		memset(&hit, 0, sizeof(hit));
		hit.field_0 = 0xE;
		hit.field_4 = 0x1E;
		hit.field_8 = static_cast<u16>(damage);
		hit.field_C.vx = this->mVel.vx >> 12;
		hit.field_C.vy = 0;
		hit.field_C.vz = this->mVel.vz >> 12;
		normalise(&hit.field_C);
		player->Hit(&hit);
		turnPlayerFrom(&this->mPos);
	}
	this->Smack(HOOK_HEAD);
}

// @Bogus
void CSm2Hammerhead::Trails(i32 r, i32 g, i32 b)
{
	static const i32 hooks[4] = { 0, 3, 9, 0xC };
	for (i32 i = 0; i < 4; i++)
		new CHookTrail(this, hooks[i], 0xE, r, g, b);
}

// @Bogus
void CSm2Hammerhead::MuzzleFlash(CVector* pos)
{
	new CGlowFlash(pos, 3, 0xFF, 0xFF, 0xFF, 0, 200, 0x50, 0,
			1, 0x14, 0, 1, 0x14, 0x18, 0x10, 0x14, 10, 3);
}

// @Bogus
void CSm2Hammerhead::Shoot(CVector* from, CVector* to, i32 damage)
{
	new CHammerheadBullet(from, to, damage);
	if (this->mGun)
		this->mGun->BurstWebs();
}

// @Bogus
// Shoots where the barrel points.
void CSm2Hammerhead::ShootAhead(i32 flashAhead)
{
	CVector muzzle, barrel;
	Sm2_HookPosition(&muzzle, this, HOOK_MUZZLE);
	Sm2_HookPosition(&barrel, this, HOOK_BARREL);
	CVector ahead = muzzle + (muzzle - barrel);
	this->MuzzleFlash(flashAhead ? &ahead : &muzzle);
	this->Shoot(&muzzle, &ahead, 10);
}

// @Bogus
void CSm2Hammerhead::StopGunSound(void)
{
	if (this->mGunSound)
		SFX_Stop(this->mGunSound);
	this->mGunSound = 0;
}

// @Bogus
void CSm2Hammerhead::GunSound(i32 sound)
{
	if (!this->mGunSound)
		this->mGunSound = SFX_PlayPos(sound, &this->mPos, 0);
}

// @Ok
// In 0x804A30B4 and 0x804A69C4: which way of shooting fits the height.
i32 CSm2Hammerhead::AngleState(void)
{
	i32 flat = Utils_XZDist(&this->mPos, &G_MECHLIST_PLAYER->mPos);
	u32 distance = Utils_Dist(this->mPos, G_MECHLIST_PLAYER->mPos);
	i32 angle = distance ? Utils_ArcCos(static_cast<u32>(flat << 12) / distance) : 0;
	if (angle < 0xAA)
		return SHOOT;
	return angle > 0x2A9 ? SHOOT_HIGH : SHOOT_UP;
}

// @Bogus
i32 CSm2Hammerhead::IsNearEnoughToRam(void) const
{
	return this->mPlayerDist
			< static_cast<u32>(G_MECHLIST_PLAYER->mRMinor + this->mRMinor) >> 1;
}

// @Ok
// 0x804A12DC
i32 CSm2Hammerhead::Hit(SHitInfo* hit)
{
	i32 kind = Sm2_BossHitKind(hit);
	i32 state = this->field_31C.bothFlags;
	i32 isWeb = kind == SM2_HIT_WEB || kind == SM2_HIT_DOME;
	i32 damage = hit->field_0 & 4 ? hit->field_8 : 0;
	this->field_318 = kind;
	if (state == DIE)
		return 0;
	this->mHurtTimer = 0x3C;
	this->mHits++;
	this->mWebHits = isWeb ? this->mWebHits + 1 : 0;

	if (state == BURST || state == BLOCK)
	{
		this->mHealth -= isWeb ? 4 : damage >> 2;
		return 1;
	}
	if (isWeb)
		this->mHealth -= 9;
	else if (state == HIT_WALL || state == FETCH_GUN || state == RAM_AND_FETCH_GUN)
		this->mHealth -= hit->field_0 & 4 ? damage * 2 + 10 : 0;
	else
		this->mHealth -= damage;

	if (this->mHealth < 1)
	{
		this->mHealth = 0;
		this->Next(DIE);
		return 1;
	}
	switch (state)
	{
		case SHOOT:
		case BURST:
		case STAGGER:
		case FETCH_GUN:
		case RAM_AND_FETCH_GUN:
		case LONG_CHARGE:
			return 1;
		case HIT_WALL:
			if (isQuiet())
				this->Say(0xD);
			break;
		default:
			if (kind != SM2_HIT_THROWN && fullHealth() >> 2 < this->mHealth)
				return 1;
			break;
	}
	this->Next(STAGGER);
	return 1;
}

// @Ok
// 0x804A2438
void CSm2Hammerhead::Steps(void)
{
	// the frames on which a foot is put down
	static const struct { u8 anim; u8 frames[5]; } steps[] =
	{
		{ 0x01, { 9 } }, { 0x02, { 0xF, 0x1C } }, { 0x03, { 8 } },
		{ 0x05, { 1, 10 } }, { 0x06, { 1, 6 } }, { 0x07, { 0xC } },
		{ 0x08, { 1, 0xD, 0x16 } }, { 0x0A, { 1, 9 } }, { 0x0B, { 1, 9 } },
		{ 0x0C, { 1, 10 } }, { 0x0D, { 2, 10 } }, { 0x0E, { 0xD } },
		{ 0x0F, { 1, 0xE, 0x19 } }, { 0x15, { 0xD, 0x1B } },
		{ 0x16, { 1, 10, 0x15 } }, { 0x20, { 0x11 } },
		{ 0x21, { 0x11, 0x1B, 0x37 } }, { 0x2E, { 1, 9, 0x12, 0x1D, 0x7A } },
		{ 0x30, { 0xB, 0x2B, 0x32, 0x3D } }, { 0x3B, { 2, 0xB } },
		{ 0x3C, { 2, 8 } }, { 0x3D, { 2, 8 } }, { 0x3E, { 10, 0x2F, 0x31, 0x3B } }
	};
	for (u32 i = 0; i < sizeof(steps) / sizeof(steps[0]); i++)
	{
		if (steps[i].anim != this->mAnim)
			continue;
		for (i32 j = 0; j < 5 && steps[i].frames[j]; j++)
		{
			if (this->Passed(steps[i].frames[j]))
			{
				SFX_PlayPos(SOUND_STEP, &this->mPos, 0);
				break;
			}
		}
		break;
	}
	this->mLastFrame = this->mFrame;
}

// @Ok
// 0x804A7534
void CSm2Hammerhead::StandOnFloor(void)
{
	i32 ground = floorAt(&this->mPos);
	if (ground != -1)
		this->mPos.vy = ground - FEET;
}

// @Ok
// In 0x804A1528. The chopper outside waits for the player to come out.
void CSm2Hammerhead::WatchRoom(void)
{
	i32 isInside = isInsideRoom(&G_MECHLIST_PLAYER->mPos);
	if (this->field_31C.bothFlags == START || isInside == this->mPlayerInside)
		return;
	this->mPlayerInside = isInside;
	for (CBaddy* baddy = G_BADDY_LIST; baddy;
			baddy = reinterpret_cast<CBaddy*>(baddy->mNextItem))
		if (baddy->mType == TYPE_CHOPPER)
			baddy->mInputFlags |= 1;
}

// @Ok
// In 0x804A1528. When he loses sight of the player he follows over the places
// where he saw him.
void CSm2Hammerhead::WatchPlayer(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (lineIsFree(&this->mPos, &player->mPos, 0, 0)
			|| this->field_31C.bothFlags == START || !this->mCanFollow || this->mPlayerCallback)
	{
		this->field_2A8 |= SAW_PLAYER;
		this->field_1A8[0] = player->mPos;
		return;
	}
	if (this->field_2A8 & SAW_PLAYER)
	{
		this->field_2A8 &= ~SAW_PLAYER;
		this->mLastSeen = this->field_1A8[0];
		if (isQuiet())
		{
			i32 pick = Rnd(0xF);
			if (pick < 3)
				this->Say(7);
			else if (pick == 3)
				Redbook_XAPlayPos(XA_PLAYER, 6, &player->mPos, 0xA0);
		}
		return;
	}
	if (lineIsFree(&this->mLastSeen, &player->mPos, 0, 0))
	{
		this->mNextSeen = player->mPos;
		return;
	}
	if (isQuiet())
	{
		i32 pick = Rnd(0xF);
		if (pick < 3)
			Redbook_XAPlayPos(XA_HAMMERHEAD, 10, &this->mPos, 0xAA);
		else if (pick == 3)
			Redbook_XAPlayPos(XA_PLAYER, 6, &player->mPos, 0xA0);
	}
	this->Neutralize();
	this->Play(0, 0);
	this->Next(DECIDE);
	this->mPos.vx = this->mLastSeen.vx;
	this->mPos.vz = this->mLastSeen.vz;
	this->mLastSeen = this->mNextSeen;
}

// @Ok
// In 0x804A1528. A web line sticks to the gun and not to him.
void CSm2Hammerhead::WatchWebs(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	u32 playerState = player->field_E1C;
	i32 state = this->field_31C.bothFlags;

	this->mPlayerPulls = 0;
	switch (playerState)
	{
		case PLAYER_PULLS_WEB:
		case PLAYER_THROWS_WITH_WEB:
			this->mPlayerPulls = 1;
			this->mMustBlock = 1;
			break;
		case PLAYER_AIMS_WEB:
		case PLAYER_SHOOTS_WEB:
			this->mMustBlock = 1;
			break;
		case PLAYER_SWINGS:
			if (this->mPlayerDist < 0x15E)
				this->mMustBlock = 1;
			break;
	}

	i32 aimsAtGun = playerState == PLAYER_AIMS_WEB || playerState == PLAYER_PULLS_WEB
			|| playerState == PLAYER_THROWS_WITH_WEB;
	if (aimsAtGun)
		this->mCBodyFlags &= ~BODY_CAN_HIT;
	else
		this->mCBodyFlags |= BODY_CAN_HIT;
	if (this->mGun)
	{
		if (aimsAtGun && state != FETCH_GUN && state != RAM_AND_FETCH_GUN && state != HIT_WALL
				&& lineIsFree(&this->mPos, &player->mPos, 1, 0))
			this->mGun->mCBodyFlags |= BODY_CAN_HIT;
		else
		{
			this->mGun->mCBodyFlags &= ~BODY_CAN_HIT;
			this->mGun->BurstWebs();
		}
	}
	Sm2_BurstWeb(&this->field_104);
	Sm2_BurstWeb(&this->field_10C);
}

// @Ok
// State 0 in 0x804A1528. He starts with a run at the player.
void CSm2Hammerhead::Start(void)
{
	this->field_310 = 100;
	gBossRelated = reinterpret_cast<i32>(this);
	this->mMayCharge = 1;
	this->mPlayerInside = 1;
	gBulletPause = 0;
	this->mWebHits = 0;
	this->mHitsToBurst = 5;
	this->mPlayerCallback = 0;
	this->mHits = 0;
	this->mMustBlock = 0;
	this->mPlayerPulls = 0;
	this->mHasAttacked = 1;
	this->mHasPlayer = 0;
	this->mSentSignal = 0;
	this->mGun = new CHammerheadGun();
	this->mStarsBody = 0;
	for (i32 i = 0; i < STARS; i++)
	{
		this->mStarAngle[i] = static_cast<u16>(i * 0x333);
		this->mStarPhase[i] = static_cast<u16>(Rnd(0x1000));
	}
	this->TryToCharge(LONG_CHARGE, 0, 100);
}

// @Ok
// In 0x804A69C4. Runs at a point some way behind the player.
i32 CSm2Hammerhead::TryToCharge(i32 state, u32 nearest, i32 chance)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (nearest)
	{
		if (this->mPlayerDist - nearest >= 999 || !this->PlayerIsVisible() || Rnd(100) >= chance
				|| floorAt(&this->mPos) != floorAt(&player->mPos) || playerHoldsWall())
			return 0;
	}
	CVector way = player->mPos - this->mPos;
	way >>= 12;
	normalise(&way);
	this->field_240 = player->mPos + way * 0x1C2;
	this->mChargeStart = this->mPos;
	this->mChargeLength = this->mPlayerDist + 0x1C2;
	this->Next(state);
	return 1;
}

// @Bogus
void CSm2Hammerhead::GoTo(const CVector* pos, u32 runFrom)
{
	this->field_240 = *pos;
	this->Next(Utils_CrapXZDist(this->mPos, this->field_240) >= runFrom ? RUN : WALK);
}

// @Ok
// 0x804A69C4
void CSm2Hammerhead::Decide(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!this->mSentSignal && player->mHealth > 0 && this->mHealth <= fullHealth() >> 1)
	{
		// half of his health is gone: he breaks through the window
		this->Baddy_SendSignal();
		this->mSentSignal = 1;
		this->mCanFollow = 0;
		this->mPos = this->mBehindWindow;
		this->field_240 = this->mWindow;
		this->mChargeStart = this->mBehindWindow;
		this->mChargeLength = Utils_CrapXZDist(this->mPos, this->mWindow) + 0x1C2;
		this->Next(LONG_CHARGE);
		return;
	}

	i32 isInside = this->mPos.vy == HEIGHT_INSIDE;
	if (this->mPlayerInside != isInside)
	{
		// the player is on the other floor
		const CVector* from = isInside ? &this->mJumpFromInside : &this->mJumpFromOutside;
		const CVector* other = isInside ? &this->mJumpFromOutside : &this->mJumpFromInside;
		if (Utils_CrapXZDist(this->mPos, this->mWindow) < 0x16E)
		{
			this->field_240 = *other;
			this->Next(JUMP);
			return;
		}
		this->mHasAttacked = 0;
		this->GoTo(from, 1100);
		return;
	}
	if (!(this->field_2A8 & SAW_PLAYER))
	{
		if (this->mGun && lineIsFree(&this->mGun->mPos, &player->mPos, 0, 0))
			this->Next(Rnd(100) > 0x4A ? BURST : SHOOT_UP);
		else
			this->GoTo(&this->mLastSeen, 0x371);
		return;
	}
	if (this->mHasAttacked && this->mPlayerDist > 0x15E)
	{
		this->mHasAttacked = 0;
		this->GoTo(&player->mPos, 1100);
		return;
	}
	if (player->mHealth < 1 || player->field_E1C == PLAYER_HURT)
	{
		this->mHasAttacked = 0;
		this->Next(TAUNT);
		return;
	}
	if (player->field_E1C == PLAYER_LIES)
	{
		this->mHasAttacked = 0;
		this->Next(SHOOT);
		return;
	}
	this->DecideAttack();
}

// @Ok
// second half of 0x804A69C4
void CSm2Hammerhead::DecideAttack(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->mHits >= this->mHitsToBurst && this->mWebHits < 8)
	{
		this->mHits = 0;
		this->Next(BURST);
		return;
	}
	if (!this->mPlayerPulls && this->mWebHits > 7)
	{
		this->mHits = 0;
		this->Next(SHOOT);
		return;
	}
	if (lineIsFree(&this->mPos, &player->mPos, 1, 0) != lineIsFree(&this->mPos, &player->mPos, 0, 0))
	{
		// somebody else is in the way
		if (this->mPlayerDist > 0x28A)
			this->mHasAttacked = 1;
		this->Next(SHOOT);
		return;
	}
	if (!this->mMustBlock && this->mMayCharge)
	{
		if (this->TryToCharge(LONG_CHARGE, 0x641, 0x1E) || this->TryToCharge(CHARGE, 0x259, 0x50))
		{
			this->mMayCharge = 0;
			return;
		}
	}
	this->mMayCharge = 1;
	if (this->mMustBlock)
	{
		this->mHasAttacked = 0;
		this->Next(BLOCK);
		return;
	}
	this->mHasAttacked = 1;
	if (this->mPlayerDist < 0xAF && this->mPos.vy <= player->mPos.vy)
		this->Next(Rnd(100) > 0x59 ? PUNCH : GRAB);
	else if (this->mPlayerDist < 0x6A4 && playerHoldsWall())
		this->Next(this->AngleState());
	else
		this->Next(SHOOT);
}

// @Ok
// 0x804A2BA8, the states SHOOT, SHOOT_UP and SHOOT_HIGH
void CSm2Hammerhead::DoShoot(void)
{
	// first shot from standing, first shot, next shots, end
	static const u8 anims[3][4] =
	{
		{ 0x10, 0x25, 0x11, 0x26 },
		{ 0x32, 0x33, 0x34, 0x35 },
		{ 0x36, 0x37, 0x38, 0x39 }
	};
	CPlayer* player = G_MECHLIST_PLAYER;
	const u8* anim = anims[this->field_31C.bothFlags - SHOOT];
	switch (this->dumbAssPad)
	{
		case 0:
			this->Look(player, 0, 0x50);
			this->Play(this->mAnim == 0 ? anim[0] : anim[1], -1);
			this->mShots = Utils_GetValueFromDifficultyLevel(2, 2, 2, 3);
			Sm2_SpiderSense(0x5A);
			this->Threaten();
			this->dumbAssPad++;
			break;
		case 1:
		{
			if (!this->mAnimFinished)
				break;
			if (this->mShots <= 0)
			{
				this->StopGunSound();
				this->Play(anim[3], -1);
				this->dumbAssPad++;
				break;
			}
			this->GunSound(SOUND_SHOOT);
			this->mShots--;
			this->Play(anim[2], -1);
			CVector muzzle;
			Sm2_HookPosition(&muzzle, this, HOOK_MUZZLE);
			CVector target = player->mPos;
			if (this->mWebHits < 8)
			{
				i32 spread = this->mPlayerDist + 500;
				target.vx += (200 - Rnd(400)) * spread;
				target.vy += (0x96 - Rnd(300)) * spread;
				target.vz += (200 - Rnd(400)) * spread;
			}
			this->MuzzleFlash(&muzzle);
			this->Shoot(&muzzle, &target, 7);
			break;
		}
		case 2:
			if (!this->mAnimFinished)
				break;
			this->mWebHits = 0;
			this->Play(0x23, 0);
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804A30B4
void CSm2Hammerhead::DoBurst(void)
{
	if (this->mMustBlock && this->mPlayerPulls)
	{
		this->Neutralize();
		this->Next(BLOCK);
		return;
	}
	switch (this->dumbAssPad)
	{
		case 0:
			if (this->mPlayerDist < 1000)
			{
				this->Next(this->AngleState());
				break;
			}
			this->Look(G_MECHLIST_PLAYER, 0, 0x50);
			this->Play(this->mAnim == 0 ? 0x17 : 0x28, -1);
			this->mShots = Utils_GetValueFromDifficultyLevel(2, 2, 2, 3);
			Sm2_SpiderSense(0x5A);
			this->Threaten();
			this->dumbAssPad++;
			break;
		case 1:
			if (!this->mAnimFinished)
			{
				if (this->mAnim != 0x18)
					break;
				this->GunSound(SOUND_BURST);
				if (Rnd(100) <= 0x31)
					this->ShootAhead(0);
				break;
			}
			this->StopGunSound();
			if (this->mShots > 0)
			{
				this->mShots--;
				this->Play(0x18, -1);
				break;
			}
			this->Play(0x19, -1);
			this->dumbAssPad++;
			break;
		case 2:
			if (!this->mAnimFinished)
				break;
			this->Play(0x23, 0);
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804A34DC. He holds the gun in front of him. A web line on it pulls it out
// of his hands.
void CSm2Hammerhead::DoBlock(void)
{
	if (this->mGun && this->mGun->IsPulled() && this->mAnim == 0x13)
	{
		if (this->mHitsToBurst > 3)
			this->mHitsToBurst--;
		this->Neutralize();
		this->Next(this->mPlayerDist > 0x28A ? FETCH_GUN : RAM_AND_FETCH_GUN);
		return;
	}
	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->Look(G_MECHLIST_PLAYER, 0, 0x50);
			i32 anim = 0x12;
			switch (this->mAnim)
			{
				case 2: anim = 0x15; break;
				case 5: anim = 0x16; break;
				case 0x18: anim = 0x2D; break;
				case 0x23: anim = 0x27; break;
			}
			this->Play(anim, -1);
			this->mTimer = 0x3C;
			this->dumbAssPad++;
			break;
		}
		case 1:
			this->RunTimer(&this->mTimer);
			if (!this->mAnimFinished)
				break;
			if (this->mMustBlock && this->mTimer > 0)
			{
				this->mMustBlock = 0;
				this->Play(0x13, -1);
				break;
			}
			this->Play(0x14, -1);
			this->dumbAssPad++;
			break;
		case 2:
			if (!this->mAnimFinished)
				break;
			if (this->mPlayerDist <= 0xAF)
			{
				this->Next(PUNCH);
				break;
			}
			this->Play(0, 0);
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804A3708
void CSm2Hammerhead::DoStagger(void)
{
	if (this->dumbAssPad == 0)
	{
		this->Neutralize();
		this->Play(0x1F, -1);
		SFX_PlayPos(SOUND_HURT_FIRST + Rnd(3), &this->mPos, 0);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
	{
		if (this->mPlayerDist <= 0xAF)
		{
			this->Next(PUNCH);
			return;
		}
		this->Play(0, 0);
		this->Next(DECIDE);
	}
}

// @Ok
// 0x804A3C30. Runs in place of the player code while he holds the player.
static void playerIsHeld(CPlayer* self)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	player->mFlags &= 0xF7FF;
	player->field_E8 = player->mPos;
	player->mPos += player->mVel;
	player->mVel.vy += player->mAcc.vy;
	i32 ground = floorAt(&player->mPos);
	if (ground != -1 && ground < player->mPos.vy)
		player->mPos.vy = ground;
	if (!Utils_LineOfSight(&player->field_E8, &player->mPos, 0, 0))
	{
		player->mPos.vx = player->field_E8.vx - player->mVel.vx;
		player->mPos.vz = player->field_E8.vz - player->mVel.vz;
		player->mVel.vx = 0;
		player->mVel.vz = 0;
	}
	if (player->mAnimFinished)
		player->PlaySingleAnim(0xB9, 0, -1);
	if (self->mFlags & 4)
		self->ApplyPose(G_UNK_POSE);
	else
		M3d_BuildTransform(self);

	ground = Utils_GetGroundHeight(&self->mPos, 0, 400, 0);
	self->field_158 = ground != -1;
	if (ground != -1)
	{
		self->mShadowPos.vx = self->mPos.vx;
		self->mShadowPos.vy = ground;
		self->mShadowPos.vz = self->mPos.vz;
	}
	self->DoMGSShadow();
}

// @Bogus
void CSm2Hammerhead::HoldPlayer(void)
{
	Sm2_HookPosition(&G_MECHLIST_PLAYER->mPos, this, HOOK_HAND);
	G_MECHLIST_PLAYER->mPos.vy += 0x20000;
}

// @Bogus
void CSm2Hammerhead::LetPlayerGo(i32 anim)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	player->field_554 = this->mPlayerCallback;
	this->mPlayerCallback = 0;
	player->field_E1C = PLAYER_HURT;
	player->PlaySingleAnim(anim, 0, -1);
}

// @Ok
// 0x804A37D8
void CSm2Hammerhead::DoGrab(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->mAnim == 0x31)
		this->StopWalking();
	else
		this->Forward(1);
	if (this->mHasPlayer)
		this->HoldPlayer();

	switch (this->dumbAssPad)
	{
		case 0:
			this->mHasPlayer = 0;
			this->Look(player, 0, 0x50);
			this->Play(0x1A, -1);
			if (isQuiet() && Rnd(100) > 0x4B)
			{
				if (player->mHealth < 0x1E)
					this->SayThreat();
			}
			else
				SFX_PlayPos(SOUND_GRAB, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 1:
		{
			if (this->mAnimFinished)
			{
				if (this->mHasPlayer)
				{
					this->dumbAssPad = 2;
					this->Play(0x31, -1);
				}
				else
					this->Next(MISSED_GRAB);
				break;
			}
			if (this->mHasPlayer)
				break;
			CVector hand;
			Sm2_HookPosition(&hand, this, HOOK_HAND);
			CVector middle = (hand + this->mPos) >> 1;
			if (Utils_CrapXZDist(hand, player->mPos) > 0x31
					&& Utils_CrapXZDist(middle, player->mPos) > 0x31)
				break;
			i32 height = hand.vy - player->mPos.vy;
			if (height > 0x4FFFF || height < -0x4FFFF)
				break;
			this->mHasPlayer = 1;
			if (isQuiet() && Rnd(100) > 0x4B)
				this->Say(8);
			this->Neutralize();
			player->mVel.vx = 0;
			player->mVel.vy = 0;
			player->mVel.vz = 0;
			player->mAcc.vx = 0;
			player->mAcc.vy = 0;
			player->mAcc.vz = 0;
			player->PlaySingleAnim(0x97, 0, -1);
			turnPlayerFrom(&this->mPos);
			this->mPlayerCallback = player->field_554;
			player->field_554 = playerIsHeld;
			break;
		}
		case 2:
		{
			if (!this->mAnimFinished)
				break;
			// 0x804A7578: is there room to throw the player over his back
			CVector ahead;
			Utils_GetVecFromMagDir(&ahead, 600, &this->mAngles);
			ahead.vy = 0;
			CVector behind = this->mPos - ahead;
			i32 throwsBack = lineIsFree(&this->mPos, &behind, 0, 0)
					&& this->mHealth >= Utils_GetValueFromDifficultyLevel(100, 0x96, 200, 0xFA)
					&& Rnd(100) <= 0x31;
			this->mHasPlayer = 0;
			this->Next(throwsBack ? THROW_BACK : THROW_DOWN);
			break;
		}
	}
}

// @Ok
// 0x804A3E00
void CSm2Hammerhead::DoThrowDown(void)
{
	if (this->mPlayerCallback)
		this->HoldPlayer();
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->Play(0x1B, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame < 0x15)
				break;
			hitPlayer(0x15);
			this->Smack(HOOK_HEAD);
			this->UpdateStars(G_MECHLIST_PLAYER, HOOK_PLAYER_HEAD, 1);
			this->dumbAssPad++;
			break;
		case 2:
			if (this->mFrame < 0x1E)
				break;
			this->LetPlayerGo(0xAC);
			this->dumbAssPad++;
			break;
		case 3:
			if (!this->mAnimFinished)
				break;
			this->Play(0, 0);
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804A3FFC
void CSm2Hammerhead::DoThrowBack(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->mPlayerCallback && this->mAnim == 0x1C)
	{
		if (this->mFrame < 0xF)
			this->HoldPlayer();
		else if (player->mAcc.vy == 0)
		{
			Utils_GetVecFromMagDir(&player->mVel, 0x24, &this->mThrowAngles);
			player->mVel.vy = -0x3E000;
			player->mAcc.vy = 0xA000;
		}
	}
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->mThrowAngles = this->mAngles;
			this->mThrowAngles.vy += 0x800;
			this->Play(0x1C, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame <= 0x21)
				break;
			this->LetPlayerGo(0xB0);
			hitPlayer(0xE);
			this->dumbAssPad++;
			break;
		case 2:
		{
			if (!this->mAnimFinished)
				break;
			// the animation ends turned around and one step away
			this->mAngles.vy = this->mThrowAngles.vy;
			CVector step;
			Utils_GetVecFromMagDir(&step, 0xCD, &this->mAngles);
			this->mPos += step;
			this->Play(0, 0);
			this->Next(DECIDE);
			break;
		}
	}
}

// @Ok
// 0x804A445C
void CSm2Hammerhead::DoMissedGrab(void)
{
	this->Forward(1);
	if (this->dumbAssPad == 0)
	{
		this->Play(0x1D, -1);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
	{
		this->Play(0, 0);
		this->Next(DECIDE);
	}
}

// @Ok
// 0x804A422C
void CSm2Hammerhead::DoPunch(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	switch (this->dumbAssPad)
	{
		case 0:
			this->Look(player, 0, 0x50);
			this->mNextAnim = 0x23;
			this->Play(this->mAnim == 0x23 ? 0x2B : 0x2C, -1);
			SFX_PlayPos(SOUND_PUNCH, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame < 7)
			{
				CVector gun;
				Sm2_HookPosition(&gun, this, HOOK_GUN);
				i32 height = gun.vy - player->mPos.vy;
				if (Utils_CrapXZDist(gun, player->mPos) > 99 || height > 0x63FFF || height < -0x63FFF)
					break;
				this->Neutralize();
				hitPlayer(0x13);
				this->Smack(HOOK_GUN);
				this->UpdateStars(player, HOOK_PLAYER_HEAD, 1);
			}
			else
				this->Neutralize();
			this->dumbAssPad++;
			break;
		case 2:
			if (!this->mAnimFinished)
				break;
			this->Play(this->mNextAnim, 0);
			this->Next(DECIDE);
			break;
	}
}

// @Bogus
static void slowNearPlayer(CVector* speed, u32 distance)
{
	if (distance < 0xA0)
		*speed >>= 2;
	else if (distance < 0x15E)
		*speed >>= 1;
}

// @Ok
// 0x804A4500
void CSm2Hammerhead::DoWalk(void)
{
	if (this->mMustBlock)
	{
		this->Neutralize();
		this->Next(BLOCK);
		return;
	}
	if (this->mAnim == 2)
	{
		this->Forward(5);
		slowNearPlayer(&this->mVel, this->mPlayerDist);
	}
	else
		this->StopWalking();

	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->Look(0, &this->field_240, 0x50);
			i32 anim = 1;
			if (this->mAnim == 0x23)
			{
				this->Play(0x24, -1);
				break;
			}
			if (this->mAnim == 0x24 && !this->mAnimFinished)
				break;
			if (this->mAnim == 5)
				anim = 8;
			else if (this->mAnim == 10)
				anim = 0xF;
			this->Play(anim, -1);
			this->Threaten();
			this->dumbAssPad++;
			break;
		}
		case 1:
		{
			if (!this->mAnimFinished)
				break;
			this->Halt();
			this->Play(2, -1);
			i32 way = Utils_CrapXZDist(this->mPos, this->field_240);
			if (this->field_2A8 & SAW_PLAYER)
			{
				this->mSteps = way / 0x276 + 1;
				if (this->mSteps > 3)
					this->mSteps = 3;
			}
			else
				this->mSteps = way / 0x13B + 1;
			this->dumbAssPad++;
			break;
		}
		case 2:
			if (!this->mAnimFinished)
				break;
			if (--this->mSteps > 0)
			{
				this->Play(2, -1);
				break;
			}
			this->Play(3, -1);
			this->dumbAssPad++;
			break;
		case 3:
			if (!this->mAnimFinished)
				break;
			this->Play(0, 0);
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804A48B0
void CSm2Hammerhead::DoRun(void)
{
	if (this->mMustBlock)
	{
		this->Neutralize();
		this->Next(BLOCK);
		return;
	}
	if (this->mAnim == 0x3B)
	{
		this->Forward(0x14);
		slowNearPlayer(&this->mVel, this->mPlayerDist);
	}
	else
		this->StopWalking();

	switch (this->dumbAssPad)
	{
		case 0:
			this->Look(0, &this->field_240, 0x50);
			if (this->mAnim == 0x23)
			{
				this->Play(0x24, -1);
				break;
			}
			if (this->mAnim == 0x24 && !this->mAnimFinished)
				break;
			this->Play(0x3A, -1);
			this->dumbAssPad++;
			break;
		case 1:
		{
			if (!this->mAnimFinished)
				break;
			this->Halt();
			this->Play(0x3B, -1);
			i32 way = Utils_CrapXZDist(this->mPos, this->field_240);
			if (this->field_2A8 & SAW_PLAYER)
			{
				this->mSteps = way / 0x6E0 + 1;
				if (this->mSteps > 3)
					this->mSteps = 3;
			}
			else
				this->mSteps = way / 0x370 + 1;
			this->dumbAssPad++;
			break;
		}
		case 2:
			if (!this->mAnimFinished)
			{
				if (Rnd(100) > 0x2C)
					break;
				this->GunSound(SOUND_SHOOT_RUNNING);
				this->ShootAhead(1);
				break;
			}
			this->StopGunSound();
			if (--this->mSteps > 0)
			{
				this->Trails(8, 8, 0x30);
				this->Play(0x3B, -1);
				break;
			}
			this->Play(0x3C, -1);
			this->dumbAssPad++;
			break;
		case 3:
			if (!this->mAnimFinished)
				break;
			this->Play(0, 0);
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804A4DE0. Up into the room or down to the roof.
void CSm2Hammerhead::DoJump(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			new CAIProc_LookAt(this, 0, &this->field_240, 0, 0x50, 0);
			if (this->mAnim == 0x23)
			{
				this->Play(0x24, -1);
				break;
			}
			if (this->mAnim == 0x24 && !this->mAnimFinished)
				break;
			i32 anim = 1;
			if (this->mAnim == 5)
				anim = 8;
			else if (this->mAnim == 10)
				anim = 0xF;
			this->Play(anim, -1);
			this->dumbAssPad++;
			break;
		}
		case 1:
		{
			if (!this->mAnimFinished)
				break;
			this->Neutralize();
			i32 goesDown = this->mPos.vy + FEET < this->field_240.vy;
			this->Play(goesDown ? 0x3E : 0x30, -1);
			CVector way;
			Utils_GetVecFromMagDir(&way, 0x1D7, &this->mAngles);
			this->field_240 = way + this->mPos;
			this->field_240.vy += goesDown ? 0xAF000 : -0xAF000;
			this->dumbAssPad++;
			break;
		}
		case 2:
			if (!this->mAnimFinished)
				break;
			if (isQuiet() && (this->field_2A8 & SAW_PLAYER))
				this->Say(0xE);
			this->mPos = this->field_240;
			this->Play(0, 0);
			this->Next(DECIDE);
			break;
	}
}

// @Bogus
void CSm2Hammerhead::WalkToGun(void)
{
	SMoveToInfo info;
	info.field_0 = this->mGun->field_240;
	info.field_C = 0x73;
	info.field_10 = 0x50;
	info.field_14 = 0x10;
	new CAIProc_MoveTo(this, &info, 0);
}

// @Bogus
// The last two steps of 0x804A505C and 0x804A53AC.
void CSm2Hammerhead::PickGunUp(void)
{
	if (!this->mAnimFinished)
		return;
	if (this->mAnim != 0x1E)
	{
		if (Utils_CrapXZDist(this->mPos, this->mGun->mPos) > 99)
			this->RunAnim(5, 0, -1);
		else
		{
			this->Play(0x1E, -1);
			this->dumbAssPad++;
		}
		return;
	}
	this->Neutralize();
	this->mMustBlock = 0;
	this->mGun->BurstWebs();
	this->Play(0x23, 0);
	this->Next(DECIDE);
}

// @Ok
// 0x804A505C. The player pulled the gun away from far, he runs after it.
void CSm2Hammerhead::DoFetchGun(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->mGun->ChooseLanding();
			this->Look(0, &this->mGun->field_240, 0x50);
			this->RunAnim(0x21, 0, -1);
			this->mGun->RunAnim(0x1E, 0, 0);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame < 0x1F)
				break;
			this->WalkToGun();
			this->dumbAssPad++;
			break;
		default:
			this->PickGunUp();
			break;
	}
}

// @Ok
// 0x804A53AC. The player was near: he runs into him first.
void CSm2Hammerhead::DoRamAndFetchGun(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->mGun->ChooseLanding();
			this->Look(player, 0, 0x82);
			this->RunAnim(0x20, 0, -1);
			this->mGun->RunAnim(0x1E, 0, 0);
			Sm2_SpiderSense(0x5A);
			this->dumbAssPad++;
			break;
		case 1:
			this->dumbAssPad++;
			// falls through
		case 2:
			if (!this->mAnimFinished)
				break;
			this->Halt();
			this->Forward(0x20);
			this->Trails(0x10, 0x10, 0x40);
			this->RunAnim(10, 0, -1);
			this->dumbAssPad++;
			break;
		case 3:
			if (!this->mAnimFinished)
			{
				if (!this->IsNearEnoughToRam())
					break;
				this->Neutralize();
				SFX_PlayPos(SOUND_SMACK_FIRST + Rnd(3), &this->mPos, 0);
				this->RunAnim(0xB, 0, -1);
				this->dumbAssPad++;
				this->Ram(0xE);
				break;
			}
			if (isQuiet())
			{
				i32 pick = Rnd(10);
				if (pick >= 2 && pick <= 4)
					Redbook_XAPlayPos(XA_PLAYER, pick, &player->mPos, 0xA0);
			}
			this->Neutralize();
			this->RunAnim(0xB, 0, -1);
			this->dumbAssPad++;
			break;
		case 4:
			if (!this->mAnimFinished)
				break;
			this->WalkToGun();
			this->RunAnim(4, 0, -1);
			this->dumbAssPad++;
			break;
		default:
			this->PickGunUp();
			break;
	}
}

// @Ok
// In 0x804A5A68 and 0x804A5E10: 1 when he ran into the player or a wall.
i32 CSm2Hammerhead::EndOfCharge(void)
{
	if (this->IsNearEnoughToRam())
	{
		this->Neutralize();
		SFX_PlayPos(SOUND_SMACK_FIRST + Rnd(3), &this->mPos, 0);
		this->Next(RAM);
		return 1;
	}
	if (this->mTurn)
	{
		this->Neutralize();
		SFX_PlayPos(SOUND_HITS_WALL, &this->mPos, 0);
		this->Next(HIT_WALL);
		return 1;
	}
	return 0;
}

// @Ok
// 0x804A5A68
void CSm2Hammerhead::DoCharge(void)
{
	this->Forward(this->mAnim == 10 ? 0x20 : 0x14);
	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->Neutralize();
			i32 anim = this->mAnim;
			switch (anim)
			{
				case 0: anim = 9; break;
				case 2: anim = 0xE; break;
				case 5: anim = 0xC; break;
				case 0x23: anim = 0x29; break;
			}
			this->Look(0, &this->field_240, 0x82);
			this->Play(anim, -1);
			Sm2_SpiderSense(0x5A);
			this->dumbAssPad++;
			break;
		}
		case 1:
			if (isQuiet() && Rnd(10) < 5)
				this->Say(0xB);
			this->dumbAssPad++;
			// falls through
		case 2:
			if (!this->mAnimFinished)
			{
				this->EndOfCharge();
				break;
			}
			this->Halt();
			if (this->mChargeLength - static_cast<i32>(
					Utils_CrapXZDist(this->mPos, this->mChargeStart)) > 399)
			{
				this->Trails(0x10, 0x10, 0x40);
				this->Play(10, -1);
				break;
			}
			this->Play(0xB, -1);
			this->dumbAssPad++;
			break;
		case 3:
			if (!this->mAnimFinished)
				break;
			this->Play(0, 0);
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804A5E10
void CSm2Hammerhead::DoLongCharge(void)
{
	if (this->mAnim == 10)
		this->Forward(0x20);
	else if (this->mAnim == 5 || this->mAnim == 0xC || this->mAnim == 0xD)
		this->Forward(0x14);
	else
		this->StopWalking();

	i32 next = -1;
	switch (this->dumbAssPad)
	{
		case 0:
			this->Look(0, &this->field_240, 0x82);
			next = 4;
			Sm2_SpiderSense(0x5A);
			break;
		case 1:
			if (isQuiet() && Rnd(10) > 3)
				this->Say(0xB);
			this->dumbAssPad++;
			// falls through
		case 2:
			if (this->mAnimFinished)
				next = 5;
			break;
		case 3:
			if (this->mAnimFinished)
				next = 0xC;
			break;
		case 4:
			if (!this->mAnimFinished)
			{
				this->EndOfCharge();
				break;
			}
			this->Halt();
			if (this->mChargeLength - static_cast<i32>(
					Utils_CrapXZDist(this->mPos, this->mChargeStart)) > 399)
			{
				this->Trails(0x10, 0x10, 0x40);
				this->Play(10, -1);
				break;
			}
			next = 0xD;
			break;
		case 5:
			if (!this->mAnimFinished)
				break;
			if (isQuiet())
			{
				i32 pick = Rnd(10);
				if (pick >= 2 && pick <= 4)
					Redbook_XAPlayPos(XA_PLAYER, pick, &G_MECHLIST_PLAYER->mPos, 0xA0);
			}
			next = 5;
			break;
		case 6:
			if (this->mAnimFinished)
				next = 6;
			break;
		case 7:
			if (!this->mAnimFinished)
				break;
			this->mCanFollow = 1;
			this->Play(0, 0);
			this->Next(DECIDE);
			break;
	}
	if (next == -1)
		return;
	this->Play(next, -1);
	this->dumbAssPad++;
}

// @Ok
// 0x804A6294
void CSm2Hammerhead::DoRam(void)
{
	if (this->dumbAssPad == 0)
	{
		this->Neutralize();
		this->Play(0xB, -1);
		this->dumbAssPad++;
		this->Ram(0x1D);
	}
	else if (this->mAnimFinished)
	{
		this->mCanFollow = 1;
		this->Play(0, 0);
		this->Next(DECIDE);
	}
}

// @Ok
// 0x804A6480. He laughs at a player who lies on the ground.
void CSm2Hammerhead::DoTaunt(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->dumbAssPad == 0)
	{
		this->Look(player, 0, 0x1E);
		this->Play(0x2A, -1);
		if (isQuiet() || G_REDBOOK_XA_RELATED_ONE != XA_HAMMERHEAD)
			SFX_PlayPos(SOUND_TAUNT_FIRST + Rnd(2), &this->mPos, 0);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
	{
		if (player->mHealth < 1)
		{
			SHitInfo hit;
			memset(&hit, 0, sizeof(hit));
			hit.field_0 = 6;
			hit.field_4 = 0x1E;
			hit.field_8 = 1;
			player->Hit(&hit);
		}
		this->Play(0, 0);
		this->Next(DECIDE);
	}
}

// @Ok
// 0x804A65DC. He ran his head into a wall and sees stars.
void CSm2Hammerhead::DoHitWall(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->mAnim == 0x2E && this->mFrame < 0x1E)
	{
		this->Forward(3);
		this->mVel.vx = -this->mVel.vx;
		this->mVel.vz = -this->mVel.vz;
	}
	else
		this->StopWalking();

	if (this->dumbAssPad == 0)
	{
		this->Neutralize();
		this->Smack(HOOK_HEAD);
		if (playerHoldsWall() && this->mPlayerDist < 700)
			player->KnockSpideyFromCrawlPosition();
		this->mHealth -= 5;
		this->Play(0x2E, -1);
		this->UpdateStars(this, HOOK_HEAD, 1);
		if (isQuiet() && Rnd(100) < 0x37)
		{
			i32 pick = Rnd(10);
			if (pick >= 8)
				this->Say(0xC);
			else if (pick == 1)
				Redbook_XAPlayPos(XA_PLAYER, 8, &player->mPos, 0xA0);
			else
			{
				i32 line = Rnd(0xF) % 7 + 0xB;
				Redbook_XAPlayPos((line >> 4) + 0x10, line & 0xF, &player->mPos, 0xA0);
			}
		}
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
	{
		this->mCanFollow = 1;
		this->Play(0, 0);
		this->Next(DECIDE);
	}
}

// @Ok
// 0x804A6864
void CSm2Hammerhead::DoDie(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->mCBodyFlags &= ~BODY_CAN_HIT;
			if (this->mGun)
				this->mGun->mCBodyFlags &= ~BODY_CAN_HIT;
			if (this->mGun && this->mGun->IsFlying())
				this->RunAnim(0x2F, 0, -1);
			else
				this->Play(0x2F, -1);
			SFX_PlayPos(SOUND_DIE, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mAnimFinished)
			{
				this->mTimer = 0xB4;
				this->dumbAssPad = 2;
			}
			break;
		case 2:
			this->RunTimer(&this->mTimer);
			if (this->mTimer)
				break;
			if (this->mGun)
				this->mGun->Die(0);
			this->mGun = 0;
			this->Die(0);
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804A71E8. Turns the step away from a wall and returns how far.
i32 CSm2Hammerhead::AvoidWalls(void)
{
	i32 state = this->field_31C.bothFlags;
	i32 ahead = state == RUN || (state >= FETCH_GUN && state <= LONG_CHARGE) ? 3 : 4;
	CVector step = this->mVel << ahead;
	CVector goal = this->mPos + step;
	if (lineIsFree(&this->mPos, &goal, 1, 0))
		return 0;
	for (i32 angle = 0; angle <= 0x800; angle += 0xCC)
	{
		for (i32 side = 0; side < 2; side++)
		{
			CVector turned;
			Utils_RotateY(&turned, &step, side ? -angle : angle);
			goal = this->mPos + turned;
			if (lineIsFree(&this->mPos, &goal, 1, 0))
			{
				this->mVel = turned >> ahead;
				return angle;
			}
		}
	}
	return 0;
}

// @Ok
// end of 0x804A1528
void CSm2Hammerhead::MoveGun(void)
{
	if (!this->mGun)
		return;
	if (this->mGun->IsFlying())
	{
		this->mGun->Fly();
		return;
	}
	Sm2_HookPosition(&this->mGun->mPos, this, HOOK_GUN);
	this->mGun->mAngles = this->mAngles;
}

// @Ok
// 0x804A27D0, the shadow the scorpion of the first game has too
void CSm2Hammerhead::DrawShadow(void)
{
	static const i32 hooks[4] = { 3, 0, 0xC, 9 };
	i32 maxX = 0x20, minX = -0x20, maxZ = 0x40, minZ = -0x40;
	CVector corner;
	MATRIX toModel;
	i32 i;
	M3dMaths_TransposeMatrix1(&this->mTransform, &toModel);
	gte_SetRotMatrix(&toModel);
	for (i = 0; i < 4; i++)
	{
		Sm2_HookPosition(&corner, this, hooks[i]);
		gte_SetRotMatrix(&toModel);
		corner -= this->mPos;
		corner >>= 12;
		gte_ldlvl(reinterpret_cast<VECTOR*>(&corner));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&corner));
		if (corner.vx > maxX) maxX = corner.vx;
		if (corner.vx < minX) minX = corner.vx;
		if (corner.vz > maxZ) maxZ = corner.vz;
		if (corner.vz < minZ) minZ = corner.vz;
	}

	CVector corners[4];
	gte_SetRotMatrix(&this->mTransform);
	for (i = 0; i < 4; i++)
	{
		corner.vx = i < 2 ? minX : maxX;
		corner.vy = 0;
		corner.vz = i & 1 ? minZ : maxZ;
		gte_ldlvl(reinterpret_cast<VECTOR*>(&corner));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&corner));
		corner <<= 12;
		corners[i] = this->mPos + corner;
		corners[i].vy = this->mPos.vy + (this->field_21E << 12);
	}
	if (!this->mShadow)
	{
		this->mShadow = new CQuadBit();
		this->mShadow->SetTexture(0, 0);
		this->mShadow->mFrigDeltaZ = 0x20;
		this->mShadow->SetSemiTransparent();
		this->mShadow->SetSubtractiveTransparency();
	}
	this->mShadow->SetTransparency(0x40);
	this->mShadow->SetCorners(corners[0], corners[1], corners[2], corners[3]);
}

// @Ok
// 0x804A7660. Stars that turn around a head, each with two that follow. They
// fade when isOn is 0.
void CSm2Hammerhead::UpdateStars(CSuper* body, i32 hook, i32 isOn)
{
	static const struct { u16 scale; u8 light; } layers[STAR_LAYERS] =
	{
		{ 0xC0, 0x80 }, { 0xA0, 0x60 }, { 0x80, 0x40 }
	};
	if (isOn)
		this->mStarsBody = body;
	else if (!this->mStars[0][0])
		return;

	// the last layer first, it takes the old places of the one before
	for (i32 layer = STAR_LAYERS - 1; layer >= 0; layer--)
	{
		CFlatBit** stars = this->mStars[layer];
		if (layer && !this->mStars[layer - 1][0])
			continue;
		if (isOn && !stars[0])
			this->mStarLight[layer] = layers[layer].light;
		else if (!isOn)
			this->mStarLight[layer] -= 10;
		u8 light = static_cast<u8>(this->mStarLight[layer]);
		for (i32 i = 0; i < STARS; i++)
		{
			if (!isOn && this->mStarLight[layer] <= 0)
			{
				delete stars[i];
				stars[i] = 0;
			}
			else if (isOn && !stars[i])
			{
				stars[i] = new CFlatBit();
				stars[i]->SetAnim(0);
				stars[i]->SetScale(layers[layer].scale);
				if (!layer)
					stars[i]->SetAnimSpeed(0);
				stars[i]->SetSemiTransparent();
			}
			if (stars[i])
				stars[i]->SetTint(light, light >> 1, 0);

			CVector pos;
			if (layer)
				pos = this->mStars[layer - 1][i]->mPos;
			else
			{
				SHook at;
				u32 angle = this->mStarAngle[i] & 0xFFF;
				at.Part.vx = static_cast<i16>(Sine(angle) * 3 >> 4);
				at.Part.vy = static_cast<i16>((Sine(this->mStarPhase[i] & 0xFFF) >> 5) - 0x140);
				at.Part.vz = static_cast<i16>((Cosine(angle) * 3 >> 4) - 0x1A0);
				at.Offset = static_cast<i16>(hook);
				this->mStarAngle[i] = (this->mStarAngle[i] + this->field_80 * 0x40) & 0xFFF;
				this->mStarPhase[i] = (this->mStarPhase[i] + Rnd(0x40) + 0x40) & 0xFFF;
				VECTOR place;
				M3dUtils_GetDynamicHookPosition(&place, body, &at);
				pos = point(place.vx, place.vy, place.vz);
			}
			if (stars[i])
				stars[i]->SetPos(pos);
		}
	}
}

// @Ok
// 0x804A1528
void CSm2Hammerhead::AI(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	this->RunTimer(&this->mHurtTimer);
	Sm2_SetBossHurt(this->mHurtTimer);
	i32 state = this->field_31C.bothFlags;
	if (!(state >= SHOOT && state <= BURST) && state != RUN)
		this->StopGunSound();
	this->Steps();
	this->StandOnFloor();
	this->WatchRoom();
	if (this->mHealth < 1)
	{
		this->mHealth = 0;
		if (state != DIE)
			this->Next(DIE);
	}
	if (player->mHealth < 1)
		player->mHealth = 0;
	this->WatchPlayer();
	this->WatchWebs();

	if (this->field_31C.bothFlags == DECIDE)
	{
		this->Neutralize();
		this->Decide();
	}
	switch (this->field_31C.bothFlags)
	{
		case START: this->Start(); break;
		case SHOOT:
		case SHOOT_UP:
		case SHOOT_HIGH: this->DoShoot(); break;
		case BURST: this->DoBurst(); break;
		case BLOCK: this->DoBlock(); break;
		case STAGGER: this->DoStagger(); break;
		case GRAB: this->DoGrab(); break;
		case THROW_DOWN: this->DoThrowDown(); break;
		case THROW_BACK: this->DoThrowBack(); break;
		case MISSED_GRAB: this->DoMissedGrab(); break;
		case PUNCH: this->DoPunch(); break;
		case WALK: this->DoWalk(); break;
		case RUN: this->DoRun(); break;
		case JUMP: this->DoJump(); break;
		case FETCH_GUN: this->DoFetchGun(); break;
		case RAM_AND_FETCH_GUN: this->DoRamAndFetchGun(); break;
		case CHARGE: this->DoCharge(); break;
		case LONG_CHARGE: this->DoLongCharge(); break;
		case RAM: this->DoRam(); break;
		case TAUNT: this->DoTaunt(); break;
		case HIT_WALL: this->DoHitWall(); break;
		case DIE:
			this->field_310 = 0;
			this->DoDie();
			break;
	}

	if (!this->mPlayerInside && this->mMayMentionRoof && isQuiet())
	{
		this->mMayMentionRoof = 0;
		Redbook_XAPlayPos(XA_PLAYER, 9, &player->mPos, 0x96);
	}
	if (gBulletPause > 0)
		gBulletPause--;
	cleanUp(this);

	state = this->field_31C.bothFlags;
	if (state != JUMP)
	{
		if (state >= GRAB && state <= THROW_BACK)
		{
			// keeps the hand and the player out of the wall
			CVector hand;
			Sm2_HookPosition(&hand, this, HOOK_HAND);
			if (!lineIsFree(&this->mPos, &hand, 0, 0))
			{
				this->mPos.vx = this->mPos.vx * 2 - hand.vx;
				this->mPos.vz = this->mPos.vz * 2 - hand.vz;
			}
		}
		this->mVel.vy = 0;
		this->mTurn = this->AvoidWalls();
	}
	this->DoPhysics(0);
	this->MoveGun();
	M3d_BuildTransform(this);
	if (state != JUMP)
		this->DrawShadow();

	if (this->mStarsBody == this)
		this->UpdateStars(this, HOOK_HEAD, this->mAnim == 0x2E && this->mFrame < 0x46);
	else if (this->mStarsBody == player)
		this->UpdateStars(player, HOOK_PLAYER_HEAD, 0);
}

// @Ok
CBody* Sm2_CreateHammerhead(i16* pData, i32 node)
{
	return new CSm2Hammerhead(pData, node);
}
