#include "sm2_shocker.h"
#include "sm2_boss.h"

#include <cstring>

#include "../src/ai.h"
#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/camera.h"
#include "../src/exp.h"
#include "../src/flash.h"
#include "../src/m3dcolij.h"
#include "../src/m3dutils.h"
#include "../src/manipob.h"
#include "../src/mem.h"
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
#include "../src/web.h"

const i32 TYPE_SHOCKER = 0x14B;
const i32 HOOK_LEFT = 0xB;
const i32 HOOK_RIGHT = 0xF;
const i32 FLOOR_Y = -0x61000;		// 0xFFF9F000, he never leaves the floor
const i32 PATH_RADIUS = 0x37;
const i32 VOICE_PAUSE = 0xF0;

enum EState
{
	STATE_INIT = 0,
	STATE_CHOOSE = 1,
	STATE_TAUNT = 2,
	STATE_WHIRL = 3,
	STATE_RUN = 4,
	STATE_CHARGE_GLOVES = 5,
	STATE_BLAST = 6,
	STATE_GROUND = 7,
	STATE_DOUBLE_BLAST = 8,
	STATE_WEBBED = 9,
	STATE_TUGGED = 10,
	STATE_HURT = 11,
	STATE_DEAD = 12,
	STATE_SIDE_LEFT = 13,
	STATE_SIDE_RIGHT = 14
};

// player states (CPlayer 0xE1C)
const u32 PLAYER_KNOCKED_DOWN = 0x800000;
const u32 PLAYER_CUTSCENE = 0x20000000;

// @Bogus
static i32 onWall(CPlayer* player)
{
	return player->field_AD4 && (player->field_8E8 || player->field_8E9);
}

// @Bogus
static CSVector turned(const CSVector& angles, i32 turn)
{
	CSVector result = angles;
	result.vy = static_cast<i16>(result.vy + turn);
	return result;
}

// @Bogus
// Direction in the floor plane, length 4096.
static CVector flatDirection(const CVector& from, const CVector& to)
{
	CVector result;
	result.vx = (to.vx - from.vx) >> 12;
	result.vy = 0;
	result.vz = (to.vz - from.vz) >> 12;
	VectorNormal(reinterpret_cast<VECTOR*>(&result), reinterpret_cast<VECTOR*>(&result));
	return result;
}

class CShocker;

// One of the glowing balls around the hands (0x80600114).
class CShockerGlove : public CSuper
{
	public:
		CShockerGlove(i32 node, const CVector* pos);
		virtual ~CShockerGlove(void);
		virtual void AI(void);
		void Charge(void);

		i32 mFade;
		i32 mTicks;
		i32 mCharging;
};

// The boss himself.
class CShocker : public CBaddy
{
	public:
		CShocker(i16* pData, i32 node);
		virtual ~CShocker(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo*);
		virtual u8 TugImpulse(CVector*, CVector*, CVector*);

		void RunGauge(void);

		// a blast wave hits only once
		i32 mHitDone;
		i32 mGaugeTicks;
		i32 mGaugeStage;
		i32 mGaugePicture;

	private:
		void NextState(i32 state);
		void Send(i32 message);
		void LookAtPlayer(void);
		void Attack(i32 anim);
		void EndAtAnimEnd(void);
		i32 Voice(i32 chance, i32 track, i32 volume);
		void RunToPlayer(void);
		void FindFreePath(void);
		i32 ClearSide(i32 turn, i32 distance);
		void Blast(const CVector* pos, CVector* vel, i32 damage, i32 speed, i32 frames,
				i32 green, i32 grow, i32 size);
		void BlastFromHand(i32 hook, i32 damage, i32 speed, i32 frames, i32 turn, i32 green);
		void WhirlHands(void);

		void Choose(void);
		void Init(void);
		void Taunt(void);
		void Whirl(void);
		void Run(void);
		void ChargeGloves(void);
		void SingleBlast(void);
		void GroundBlast(void);
		void DoubleBlast(void);
		void Webbed(void);
		void Tugged(void);
		void Hurt(void);
		void Dead(void);
		void SideLeft(void);
		void SideRight(void);

		void ReadMessages(void);
		void DrawShadow(void);

		SLight mLight;
		i32 mHurtTimer;
		CShockerGlove* mGloves[2];
		CQuadBit* mFloorShadow;
		i32 mVoiceTimer;
		i32 mWebTimer;
		i32 mPainTimer;
		i32 mWaits;
		i32 mLastWeb;
		i32 mHits;
		i32 mTugTimer;
		i32 mOtherHand;
		i32 mHitKind;
		CVector mGoal;
};

// @Bogus
static CShocker* shocker(void)
{
	CBody* boss = reinterpret_cast<CBody*>(gBossRelated);
	return boss && boss->mType == TYPE_SHOCKER ? static_cast<CShocker*>(boss) : 0;
}

// ---------------------------------------------------------------------------

// @Ok
// 0x80600114
CShockerGlove::CShockerGlove(i32 node, const CVector* pos)
{
	this->mFlags |= 0x800;
	this->InitItem("shglove");
	this->AttachTo(&MiscList);
	this->mNode = static_cast<u16>(node);
	Spool_MaskFaceFlags(this->mRegion, 0x140, 0xFFFFFFFF);
	this->mRMinor = 5;
	this->mPos = *pos;
	this->mAngles.vx = static_cast<i16>(Rnd(0x1000));
	this->mAngles.vy = static_cast<i16>(Rnd(0x1000));
	this->mAngles.vz = static_cast<i16>(Rnd(0x1000));
	this->mCharging = 0;
	this->mFade = 0;
	this->mTicks = 0;
	this->mCBodyFlags &= ~0x10;
}

// @Ok
CShockerGlove::~CShockerGlove(void)
{
	this->DeleteFrom(&MiscList);
}

// @Ok
// 0x8060025C
void CShockerGlove::AI(void)
{
	i32 grow = 0;
	if (this->mFade)
	{
		this->mFlags |= 0x200;
		if (this->mScale.vy > 0x80)
			grow = -0x40;
	}
	else
	{
		this->mAngles.vx += 200;
		this->mAngles.vy -= 200;
		this->mAngles.vz += 200;
		if (this->mCharging)
		{
			this->mTicks--;
			if (this->mTicks < 1)
			{
				this->mCharging = 0;
				this->mFlags &= ~0x200;
				this->mScale.vx = 0x1000;
				this->mScale.vy = 0x1000;
				this->mScale.vz = 0x1000;
			}
			else if (this->mTicks < 20)
				grow = -200;
			else
			{
				// The PS1 code adds the 25 without the shift.
				CVector pos = this->mPos;
				pos.vx += (25 - Rnd(50)) << 12;
				pos.vy += (25 - Rnd(50)) << 12;
				pos.vz += (25 - Rnd(50)) << 12;
				new CGlowFlash(&pos, 5, 255, 255, 255, 0, 0x40, 0x40, 0x50, 1,
						0x28, 0, 1, 0x14, 0x18, 0x10, 0x14, 10, 5);
				grow = 200;
			}
		}
	}
	this->mScale.vx = static_cast<i16>(this->mScale.vx + grow);
	this->mScale.vy = static_cast<i16>(this->mScale.vy + grow);
	this->mScale.vz = static_cast<i16>(this->mScale.vz + grow);
	M3d_BuildTransform(this);
}

// @Ok
// 0x80600484
void CShockerGlove::Charge(void)
{
	if (this->mCharging)
		return;
	this->mCharging = 1;
	this->mTicks = 0x28;
	this->mFlags |= 0x200;
	this->mScale.vx = 0x1000;
	this->mScale.vy = 0x1000;
	this->mScale.vz = 0x1000;
}

// ---------------------------------------------------------------------------

// One ring of a blast. The ones near the player hit him.
class CShockerRing : public CImpactRing
{
	public:
		CShockerRing(i32 damage, const CVector* pos, const CVector* vel, i32 frames,
				u8 r, u8 g, u8 b, i32 grow, i32 size);
		virtual void Move(void);

	private:
		void Finish(void);
		void HitPlayer(CPlayer* player);

		CVector mStart;
		i32 mFrames;
		i32 mMaxFrames;
		i32 mDamage;
		i32 mDone;
};

// @Ok
// 0x806004CC
CShockerRing::CShockerRing(i32 damage, const CVector* pos, const CVector* vel, i32 frames,
		u8 r, u8 g, u8 b, i32 grow, i32 size)
	: CImpactRing(*pos, r, g, b, size, grow)
{
	this->mStart = *pos;
	this->mVel = *vel;
	this->mDamage = damage;
	this->mMaxFrames = frames;
	this->mFrames = 0;
	this->mDone = 0;
}

// @Ok
// The end of 0x806005E8: some rings bounce back or stay for a moment.
void CShockerRing::Finish(void)
{
	this->mDone = 1;
	if (Rnd(100) < 2)
		this->mVel = this->mVel * -1;
	else if (Rnd(100) < 8)
	{
		this->mVel.vx = 0;
		this->mVel.vy = 0;
		this->mVel.vz = 0;
	}
	else
		this->Die();
}

// @Ok
void CShockerRing::HitPlayer(CPlayer* player)
{
	CShocker* boss = shocker();
	if (static_cast<u32>(player->field_E1C) == PLAYER_KNOCKED_DOWN
			|| static_cast<u32>(player->field_E1C) == PLAYER_CUTSCENE
			|| !boss || boss->mHitDone)
		return;
	boss->mHitDone = 1;
	if (onWall(player))
	{
		player->KnockSpideyFromCrawlPosition();
		return;
	}
	CVector dir = flatDirection(this->mStart, player->mPos);
	player->PriorToVenomDistanceAttack(dir);

	SHitInfo info;
	memset(&info, 0, sizeof(info));
	info.field_0 = 0xE;
	info.field_4 = 0x1E;
	info.field_8 = static_cast<u16>(this->mDamage);
	info.field_C = (player->mPos - this->mStart) >> 12;
	VectorNormal(reinterpret_cast<VECTOR*>(&info.field_C),
			reinterpret_cast<VECTOR*>(&info.field_C));
	player->Hit(&info);
}

// @Ok
// 0x806005E8
void CShockerRing::Move(void)
{
	this->mFrames++;
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!this->mDone && player && Utils_CrapDist(this->mPos, player->mPos) < 0x3C)
	{
		this->HitPlayer(player);
		this->Finish();
	}
	if (!this->mDone && this->mFrames >= this->mMaxFrames)
		this->Finish();
	this->mPos += this->mVel;
	CImpactRing::Move();
}

// ---------------------------------------------------------------------------

// The head of a blast. It flies forward and leaves four rings every frame.
class CShockerBlast : public CNonRenderedBit
{
	public:
		CShockerBlast(i32 damage, const CVector* pos, const CVector* vel, i32 speed,
				i32 frames, u8 r, u8 g, u8 b, i32 grow, i32 size);
		virtual void Move(void);

	private:
		CVector mTip;
		CVector mStep;
		u8 mR, mG, mB;
		i32 mGrow;
		i32 mSize;
		i32 mRingFrames;
		i32 mDamage;
};

// @Ok
// 0x806008C8. The rings stop at the first wall in front of the hand.
CShockerBlast::CShockerBlast(i32 damage, const CVector* pos, const CVector* vel, i32 speed,
		i32 frames, u8 r, u8 g, u8 b, i32 grow, i32 size)
{
	this->mPos = *pos;
	this->mTip = *pos;
	this->mVel = *vel;
	this->mStep = this->mVel >> 2;
	this->mR = r;
	this->mG = g;
	this->mB = b;
	this->mGrow = grow;
	this->mSize = size;
	this->mAge = static_cast<i16>(frames);
	CVector end = this->mPos + (this->mVel << 6);
	Utils_LineOfSight(&this->mPos, &end, &end, 0);
	this->mDamage = damage;
	this->mRingFrames = static_cast<i32>(Utils_CrapDist(this->mPos, end)) / speed;
}

// @Ok
// 0x80600AB0
void CShockerBlast::Move(void)
{
	new CGlowFlash(&this->mPos, 5, 255, 255, 255, 0, this->mR, this->mG, this->mB, 1,
			0x28, 0, 1, 0x14, 0x18, 0x10, 0x14, 10, 7);
	if (this->mAge == 0)
	{
		this->Die();
		return;
	}
	if (this->mAge > 0)
		this->mAge--;

	CVector pos = this->mPos;
	for (i32 i = 0; i < 4; i++)
	{
		u8 r = static_cast<u8>(this->mR + (i == 1 ? 16 : 0));
		u8 g = static_cast<u8>(this->mG + (i == 2 ? 16 : 0));
		u8 b = static_cast<u8>(this->mB + (i == 3 ? 16 : 0));
		new CShockerRing(this->mDamage, &pos, &this->mVel, this->mRingFrames, r, g, b,
				this->mGrow, this->mSize);
		pos += this->mStep;
		pos.vy += 0x5000 - Rnd(10) * 0x1000;
	}

	this->mTip += this->mVel;
	CVector hit;
	CBody* body = M3dColij_LineToSphere(&this->mPos, &this->mTip, &hit,
			G_ENVIRONMENTAL_OBJECT_LIST, 0, 0x1000);
	if (body && body->mType == 401)
		static_cast<CManipOb*>(body)->Smash();
}

// ---------------------------------------------------------------------------

// The wave that runs over the floor from a ground blast.
class CShockerWave : public CSuper
{
	public:
		CShockerWave(i32 node, const CVector* pos, CSVector* angles);
		virtual ~CShockerWave(void);
		virtual void AI(void);

	private:
		void PushPlayer(CPlayer* player);

		i32 mHitDone;
};

// @Ok
// 0x80600E0C
CShockerWave::CShockerWave(i32 node, const CVector* pos, CSVector* angles)
{
	this->mFlags |= 0x800;
	this->InitItem("fblst");
	this->AttachTo(&MiscList);
	this->mNode = static_cast<u16>(node);
	Spool_MaskFaceFlags(this->mRegion, 0x140, 0xFFFFFFFF);
	this->mRMinor = 5;
	this->mPos = *pos;
	this->mPos.vy = 0x3000;
	this->mAngles = *angles;
	this->mScale.vx = 0x100;
	this->mScale.vy = 0x100;
	this->mScale.vz = 0x100;
	this->mCBodyFlags &= ~0x10;
	this->mFlags |= 0x200;
	this->mHitDone = 0;
	Utils_GetVecFromMagDir(&this->mVel, 0x40, angles);
}

// @Ok
CShockerWave::~CShockerWave(void)
{
	this->DeleteFrom(&MiscList);
}

// @Ok
void CShockerWave::PushPlayer(CPlayer* player)
{
	// away from the middle of the wave, up to the next wall
	CVector push = flatDirection(this->mPos, player->mPos) * 0x100;
	CVector to = player->mPos + push;
	if (!Utils_LineOfSight(&player->mPos, &to, &to, 0))
		push = (to - player->mPos) / (player->field_80 + 4);
	player->mPos += push >> 1;

	u32 state = static_cast<u32>(player->field_E1C);
	if (this->mHitDone || state == PLAYER_CUTSCENE || state == 2 || state == 0x100
			|| state == 0x200 || state == 0x400 || state == 4 || state == 8)
		return;
	this->mHitDone = 1;
	if (onWall(player))
	{
		player->KnockSpideyFromCrawlPosition();
		return;
	}
	SHitInfo info;
	memset(&info, 0, sizeof(info));
	info.field_0 = 4;
	info.field_8 = 7;
	player->Hit(&info);
	player->PriorToVenomDistanceAttack(flatDirection(this->mPos, player->mPos));
	player->PlaySingleAnim(0xB0, 0, -1);
	player->field_E1C = PLAYER_KNOCKED_DOWN;
}

// @Ok
// 0x80600FA0
void CShockerWave::AI(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->mScale.vx > 0x5800)
	{
		this->Die();
		return;
	}
	this->mScale.vx += 0x300;
	this->mScale.vy += 0x300;
	this->mScale.vz += 0x300;
	if (player && Utils_CrapXZDist(this->mPos, player->mPos)
				< static_cast<u32>(this->mScale.vx * 25 >> 9)
			&& this->mPos.vy - player->mPos.vy < 0xC8000)
		this->PushPlayer(player);
	this->mPos += this->mVel;
	M3d_PreprocessWibblyTextures(this->mRegion);
	M3d_BuildTransform(this);
}

// ---------------------------------------------------------------------------

// The ground blast: rings down into the floor, then three waves.
class CShockerGroundBlast : public CNonRenderedBit
{
	public:
		CShockerGroundBlast(i32 node, const CVector* pos, CSVector* angles);
		virtual void Move(void);

	private:
		i32 mNode;
		CVector mTarget;
		CSVector mAngles;
};

// @Ok
// 0x80601348
CShockerGroundBlast::CShockerGroundBlast(i32 node, const CVector* pos, CSVector* angles)
{
	this->mNode = node;
	this->mPos = *pos;
	this->mAngles = *angles;
	Utils_GetVecFromMagDir(&this->mTarget, 100, angles);
	this->mTarget += *pos;
	this->mTarget.vy = 0x3000;
	this->mAge = 0;
}

// @Ok
// 0x8060145C
void CShockerGroundBlast::Move(void)
{
	this->mAge++;
	if (this->mAge == 1)
	{
		CVector vel = (this->mTarget - this->mPos) >> 12;
		VectorNormal(reinterpret_cast<VECTOR*>(&vel), reinterpret_cast<VECTOR*>(&vel));
		vel = vel * 0x28;
		new CShockerBlast(0x19, &this->mPos, &vel, 0x28, 0xF, 0x50, 0x50, 0xA0, 0x80, 0x800);
		return;
	}
	if (this->mAge != 10 && this->mAge != 14 && this->mAge != 18)
		return;
	Sm2_ShakePad(9);
	G_CAMERA_LIST->Shake(this->mPos, CAMERASHAKE_BIG);
	new CShockerWave(this->mNode, &this->mTarget, &this->mAngles);
	if (this->mAge != 18)
		return;
	CPlayer* player = G_MECHLIST_PLAYER;
	if (player && onWall(player))
		player->KnockSpideyFromCrawlPosition();
	this->Die();
}

// ---------------------------------------------------------------------------

// @Ok
// 0x80601654
CShocker::CShocker(i16* pData, i32 node)
{
	i16* script = this->SquirtAngles(this->SquirtPos(pData));
	this->InitItem("shocker");
	this->mFlags |= 0x480;

	// 0x800A59A0
	static const i16 direction[3][3] = { { -2047, -2896, -2047 }, { 0, 0, 4096 }, { 0, 0, -4096 } };
	static const i16 colour[3][3] = { { 2400, 1600, 1200 }, { 1200, 2000, 1200 }, { 1200, 1600, 2400 } };
	memset(&this->mLight, 0, sizeof(SLight));
	memcpy(this->mLight.LightMatrix, direction, sizeof(direction));
	memcpy(this->mLight.ColorMatrix, colour, sizeof(colour));
	for (i32 i = 0; i < 3; i++)
		this->mLight.BackColor[i] = 1920;
	this->mpLight = &this->mLight;

	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->field_21E = 100;
	this->mRMinor = 0xA0;
	this->field_216 = 0x20;
	this->mType = TYPE_SHOCKER;
	this->field_1F4 = node;
	this->mNode = static_cast<u16>(node);
	this->field_230 = 0;
	this->mPushVal = 0x40;
	this->field_2A8 |= 0x2000001;
	this->mHealth = static_cast<i16>(Utils_GetValueFromDifficultyLevel(600, 700, 800, 900));

	this->mHitDone = 0;
	this->mHurtTimer = 0;
	this->mGloves[0] = 0;
	this->mGloves[1] = 0;
	this->mFloorShadow = 0;
	this->mVoiceTimer = 0;
	this->mWebTimer = 0;
	this->mPainTimer = 0;
	this->mWaits = 0;
	this->mLastWeb = 0;
	this->mHits = 0;
	this->mTugTimer = 0;
	this->mOtherHand = 0;
	this->mHitKind = 0;
	this->mGoal = this->mPos;
	this->mGaugeTicks = 0;
	this->mGaugeStage = -1;
	this->mGaugePicture = 0;

	this->ParseScript(reinterpret_cast<u16*>(script));
	Panel_CreateHealthBar(this, TYPE_SHOCKER);
	this->field_31C.bothFlags = STATE_INIT;
	this->dumbAssPad = 0;
}

// @Ok
// 0x80601788
CShocker::~CShocker(void)
{
	delete this->mFloorShadow;
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	Panel_DestroyHealthBar();
	gBossRelated = 0;
}

// @Ok
void CShocker::NextState(i32 state)
{
	this->field_31C.bothFlags = state;
	this->dumbAssPad = 0;
}

// @Ok
void CShocker::Send(i32 message)
{
	new CMessage(this, this, message, 0);
}

// @Ok
void CShocker::LookAtPlayer(void)
{
	new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 0, 0x50, 0x10);
}

// @Ok
// The start all attacks share, with the warning to the player (0x8004ED38).
void CShocker::Attack(i32 anim)
{
	Sm2_SpiderSense(0x32);
	this->field_2A8 &= ~0x10000;
	this->RunAnim(anim, 0, -1);
	this->LookAtPlayer();
	this->dumbAssPad++;
}

// @Ok
void CShocker::EndAtAnimEnd(void)
{
	if (this->mAnimFinished)
		this->NextState(STATE_CHOOSE);
}

// @Ok
// Says something, but not more often than every four seconds.
i32 CShocker::Voice(i32 chance, i32 track, i32 volume)
{
	if (this->mVoiceTimer > 0)
		return 0;
	this->mVoiceTimer = VOICE_PAUSE;
	if (Rnd(100) >= chance)
		return 0;
	Redbook_XAPlayPos(0, track, &this->mPos, volume);
	return 1;
}

// @Ok
// 0x806044CC: turns the goal around him until the way there is free.
void CShocker::FindFreePath(void)
{
	if (!this->PathCheck(&this->mPos, &this->mGoal, 0, PATH_RADIUS))
		return;
	CVector way = this->mGoal - this->mPos;
	for (i32 angle = 0; angle < 0x801; angle += 0xCC)
	{
		for (i32 side = 1; side >= -1; side -= 2)
		{
			CVector turnedWay;
			Utils_RotateY(&turnedWay, &way, angle * side);
			CVector goal = this->mPos + turnedWay;
			if (!this->PathCheck(&this->mPos, &goal, 0, PATH_RADIUS))
			{
				this->mGoal = goal;
				return;
			}
		}
	}
}

// @Ok
void CShocker::RunToPlayer(void)
{
	CVector way = (G_MECHLIST_PLAYER->mPos - this->mPos) >> 12;
	VectorNormal(reinterpret_cast<VECTOR*>(&way), reinterpret_cast<VECTOR*>(&way));
	this->mGoal = this->mPos + way * 600;
	this->FindFreePath();
	this->NextState(STATE_RUN);
}

// @Ok
i32 CShocker::ClearSide(i32 turn, i32 distance)
{
	CSVector angles = turned(this->mAngles, turn);
	CVector to;
	Utils_GetVecFromMagDir(&to, distance, &angles);
	to += this->mPos;
	return Utils_LineOfSight(&this->mPos, &to, 0, 0);
}

// @Ok
// 0x80603DB8: what to do next.
void CShocker::Choose(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	this->Neutralize();
	this->field_2A8 &= ~0x10000;
	this->Send(0xE);
	this->Send(0xF);

	if (static_cast<i16>(player->mHealth) < 1)
	{
		this->NextState(STATE_CHARGE_GLOVES);
		return;
	}
	i32 distance = static_cast<i32>(Utils_CrapXZDist(this->mPos, player->mPos));
	if (static_cast<u32>(player->field_E1C) == PLAYER_KNOCKED_DOWN)
	{
		if (distance > 1200 && Rnd(100) > 55)
		{
			this->Voice(33, 2, 10);
			this->RunToPlayer();
			return;
		}
		this->NextState(Rnd(100) > 49 ? STATE_CHARGE_GLOVES : STATE_TAUNT);
		return;
	}
	if (player->field_AD4 && player->field_8E9)
	{
		this->Voice(70, 4, 0x80);
		this->NextState(STATE_GROUND);
		return;
	}

	// he waits while the player holds something to throw
	if (!player->mHeldObject)
		this->mWaits = 0;
	else if (++this->mWaits <= Utils_GetValueFromDifficultyLevel(3, 3, 2, 1))
	{
		this->NextState(STATE_TAUNT);
		return;
	}

	i32 left = this->ClearSide(-0x400, 300);
	if (left && Rnd(100) < 20)
	{
		this->NextState(STATE_SIDE_LEFT);
		return;
	}
	i32 right = this->ClearSide(0x400, 220);
	if (right && Rnd(100) >= 80)
	{
		this->NextState(STATE_SIDE_RIGHT);
		return;
	}

	if (distance > 1800)
	{
		if (Rnd(100) < 65)
		{
			this->Voice(35, 2, 0x80);
			this->RunToPlayer();
			return;
		}
		this->Voice(35, 6, 0x80);
		this->NextState(STATE_DOUBLE_BLAST);
	}
	else if (distance >= 1200)
	{
		if (Rnd(100) > 80)
		{
			this->Voice(35, 2, 0x80);
			this->RunToPlayer();
			return;
		}
		this->NextState(player->mPos.vy > -0x75001 ? STATE_GROUND : STATE_DOUBLE_BLAST);
	}
	else if (distance >= 350)
		this->NextState(STATE_BLAST);
	else if (this->mHits > 5 || (!left && !right))
		this->NextState(STATE_WHIRL);
	else if (left && right)
	{
		this->Voice(35, 1, 10);
		this->NextState(Rnd(100) > 49 ? STATE_SIDE_RIGHT : STATE_SIDE_LEFT);
	}
	else
		this->NextState(left ? STATE_SIDE_LEFT : STATE_SIDE_RIGHT);
}

// @Ok
void CShocker::Init(void)
{
	gBossRelated = reinterpret_cast<i32>(this);
	G_CAMERA_LIST->field_2A4 = 100;
	G_CAMERA_LIST->field_2A8 = 10;
	this->field_310 = 100;
	this->mHits = 0;
	this->mHitDone = 0;
	this->mGloves[0] = new CShockerGlove(this->mNode, &this->mPos);
	this->mGloves[1] = new CShockerGlove(this->mNode, &this->mPos);
	this->mVoiceTimer = 0;
	this->mPainTimer = 0;
	this->RunToPlayer();
}

// @Ok
// 0x80602930
void CShocker::Taunt(void)
{
	if (this->dumbAssPad)
	{
		this->EndAtAnimEnd();
		return;
	}
	this->field_2A8 &= ~0x10000;
	if (this->mVoiceTimer < 1)
	{
		this->mVoiceTimer = VOICE_PAUSE;
		if (static_cast<i16>(G_MECHLIST_PLAYER->mHealth) < 40 && Rnd(100) < 60)
			Redbook_XAPlayPos(0, 5, &this->mPos, 0x80);
		else if (Rnd(100) < 91)
			SFX_PlayPos(0x820C, &this->mPos, 0);
		else
			Redbook_XAPlayPos(0, 4, &this->mPos, 10);
	}
	this->RunAnim(0, 0, -1);
	this->dumbAssPad++;
}

// @Ok
// 0x80602BF0
void CShocker::ChargeGloves(void)
{
	if (this->dumbAssPad)
	{
		this->EndAtAnimEnd();
		return;
	}
	this->field_2A8 &= ~0x10000;
	if (this->mVoiceTimer < 1)
	{
		this->mVoiceTimer = VOICE_PAUSE;
		if (static_cast<i16>(G_MECHLIST_PLAYER->mHealth) < 40 && Rnd(100) < 40)
			Redbook_XAPlayPos(0, 5, &this->mPos, 0x80);
		else if (Rnd(100) < 91)
			SFX_PlayPos(0x820B, &this->mPos, 0);
		else
			Redbook_XAPlayPos(0, 4, &this->mPos, 10);
	}
	this->RunAnim(0x14, 0, -1);
	this->mGloves[0]->Charge();
	this->mGloves[1]->Charge();
	this->dumbAssPad++;
}

// @Ok
void CShocker::Blast(const CVector* pos, CVector* vel, i32 damage, i32 speed, i32 frames,
		i32 green, i32 grow, i32 size)
{
	new CShockerBlast(damage, pos, vel, speed, frames, 0x50, static_cast<u8>(green), 0xA0,
			grow, size);
}

// @Ok
// A blast from a hand to the player.
void CShocker::BlastFromHand(i32 hook, i32 damage, i32 speed, i32 frames, i32 turn, i32 green)
{
	CVector hand;
	Sm2_HookPosition(&hand, this, hook);
	CSVector aim;
	memset(&aim, 0, sizeof(aim));
	Utils_CalcAim(&aim, &hand, &G_MECHLIST_PLAYER->mPos);
	aim.vy = static_cast<i16>(aim.vy + turn);
	CVector vel;
	Utils_GetVecFromMagDir(&vel, speed, &aim);
	this->Blast(&hand, &vel, damage, speed, frames, green, 0x40, 0x1000);
}

// @Ok
// While he turns, both hands send short blasts away from him.
void CShocker::WhirlHands(void)
{
	static const i32 hooks[2] = { HOOK_RIGHT, HOOK_LEFT };
	static const i32 first[2] = { 4, 15 };
	static const i32 count[2] = { 8, 6 };
	for (i32 i = 0; i < 2; i++)
	{
		if (static_cast<u16>(this->mFrame - first[i]) >= count[i])
			continue;
		CVector hand;
		Sm2_HookPosition(&hand, this, hooks[i]);
		CSVector aim;
		memset(&aim, 0, sizeof(aim));
		Utils_CalcAim(&aim, &this->mPos, &hand);
		CVector vel;
		Utils_GetVecFromMagDir(&vel, 0x28, &aim);
		this->Blast(&hand, &vel, 3, 0x28, 4, 0x50, 0x40, 0x555);
	}
}

// @Ok
// 0x80602524
void CShocker::Whirl(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->mHits = 0;
			this->Attack(0xF);
			SFX_PlayPos(0x8206, &this->mPos, 0);
			break;
		case 1:
			if (!this->mAnimFinished)
			{
				this->WhirlHands();
				break;
			}
			{
				CVector vel;
				Utils_GetVecFromMagDir(&vel, 0x28, &this->mAngles);
				this->Blast(&this->mPos, &vel, 3, 0x28, 8, 0x50, 0x40, 0x555);
			}
			Sm2_ShakePad(0xB);
			this->RunAnim(0x10, 0, -1);
			this->dumbAssPad++;
			break;
		case 2:
			if (!this->mAnimFinished)
			{
				this->WhirlHands();
				break;
			}
			this->RunAnim(0x11, 0, -1);
			this->dumbAssPad++;
			break;
		case 3:
			if (this->mAnimFinished)
			{
				this->Neutralize();
				this->NextState(STATE_CHOOSE);
			}
			break;
	}
}

// @Ok
// 0x80602A58. The other steps are the sounds of his feet.
void CShocker::Run(void)
{
	static const i16 stepFrame[8] = { -1, 13, -1, 13, 27, -1, 14, -1 };
	i32 step = this->dumbAssPad;
	switch (step)
	{
		case 0:
		{
			this->field_2A8 &= ~0x10000;
			this->RunAnim(1, 0, -1);
			SMoveToInfo info;
			info.field_0 = this->mGoal;
			info.field_C = 0x50;
			info.field_10 = 0x37;
			info.field_14 = 500;
			new CAIProc_MoveTo(this, &info, 1);
			this->dumbAssPad++;
			break;
		}
		case 2:
		case 5:
			if (this->mAnimFinished)
			{
				this->RunAnim(step == 2 ? 2 : 3, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 1: case 3: case 4: case 6:
			if (this->mFrame >= stepFrame[step])
			{
				SFX_PlayPos(0x820E, &this->mPos, 0);
				this->dumbAssPad++;
			}
			break;
		case 7:
			if (this->mAnimFinished)
			{
				this->Neutralize();
				this->NextState(STATE_CHOOSE);
			}
			break;
	}
}

// @Ok
// 0x80602D30
void CShocker::SingleBlast(void)
{
	if (this->dumbAssPad == 0)
	{
		this->Attack(this->mOtherHand ? 4 : 5);
		this->mOtherHand ^= 1;
	}
	else if (this->dumbAssPad == 1)
	{
		if (this->mFrame <= 24)
			return;
		this->Neutralize();
		this->BlastFromHand(this->mAnim == 4 ? HOOK_LEFT : HOOK_RIGHT, 8, 0x60, 6, 0, 0x50);
		SFX_PlayPos(0x8208, &this->mPos, 0);
		this->dumbAssPad++;
	}
	else
		this->EndAtAnimEnd();
}

// @Ok
// 0x80602F48
void CShocker::GroundBlast(void)
{
	if (this->dumbAssPad == 0)
		this->Attack(0xC);
	else if (this->dumbAssPad == 1)
	{
		if (this->mFrame <= 14)
			return;
		this->Neutralize();
		CVector left, right;
		Sm2_HookPosition(&left, this, HOOK_LEFT);
		Sm2_HookPosition(&right, this, HOOK_RIGHT);
		CVector middle = (left + right) >> 1;
		new CShockerGroundBlast(this->mNode, &middle, &this->mAngles);
		SFX_PlayPos(0x8209, &this->mPos, 0);
		this->dumbAssPad++;
	}
	else
		this->EndAtAnimEnd();
}

// @Ok
// 0x80603108. The pose depends on how high the player is.
void CShocker::DoubleBlast(void)
{
	if (this->dumbAssPad == 0)
	{
		CVector* target = &G_MECHLIST_PLAYER->mPos;
		u32 flat = Utils_CrapXZDist(this->mPos, *target);
		u32 full = Utils_CrapDist(this->mPos, *target);
		i32 angle = full ? Utils_ArcCos((flat << 12) / full) : 0;
		this->Attack(angle < 0xAA ? 6 : angle < 0x2AA ? 7 : 8);
	}
	else if (this->dumbAssPad == 1)
	{
		if (this->mFrame <= 21)
			return;
		this->Neutralize();
		this->BlastFromHand(HOOK_LEFT, 9, 0x80, 5, -10, 0x50);
		this->BlastFromHand(HOOK_RIGHT, 9, 0x80, 5, 10, 100);
		SFX_PlayPos(0x8207, &this->mPos, 0);
		this->dumbAssPad++;
	}
	else
		this->EndAtAnimEnd();
}

// @Ok
// 0x806033F8
void CShocker::Webbed(void)
{
	if (this->dumbAssPad == 0)
	{
		this->Neutralize();
		this->RunAnim(9, 0, -1);
		this->dumbAssPad++;
	}
	else if (this->dumbAssPad == 1)
	{
		this->RunTimer(&this->mWebTimer);
		if (!this->mAnimFinished)
			return;
		if (this->mWebTimer > 0)
		{
			this->RunAnim(10, 0, -1);
			return;
		}
		this->Voice(40, 4, 10);
		this->RunAnim(11, 0, -1);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
	{
		this->NextState(STATE_CHOOSE);
		this->field_2A8 &= ~0x10000;
	}
	else if (this->mFrame >= 6)
	{
		this->Send(0xE);
		this->field_2A8 |= 0x10000;
	}
}

// @Ok
// 0x80603584
u8 CShocker::TugImpulse(CVector*, CVector*, CVector* path)
{
	if (path)
		Mem_Delete(path);
	this->field_2A8 &= ~8;
	SFX_PlayPos(0x8212, &this->mPos, 0);
	return 1;
}

// @Ok
// 0x806035D8. He pulls against the web, then stumbles to the player.
void CShocker::Tugged(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->mTugTimer = 0x17;
			this->dumbAssPad++;
			break;
		case 1:
			if (!(this->field_2A8 & 8))
			{
				this->dumbAssPad++;
				break;
			}
			if (--this->mTugTimer > 0)
				break;
			this->field_2A8 &= ~8;
			this->Send(0xE);
			this->Send(0xF);
			this->NextState(STATE_CHOOSE);
			break;
		case 2:
		{
			this->RunAnim(0x12, 0, -1);
			CVector way = (G_MECHLIST_PLAYER->mPos - this->mPos) >> 12;
			VectorNormal(reinterpret_cast<VECTOR*>(&way), reinterpret_cast<VECTOR*>(&way));
			SMoveToInfo info;
			info.field_0 = this->mPos + way * 100;
			info.field_C = 100;
			info.field_10 = 0x50;
			info.field_14 = 500;
			new CAIProc_MoveTo(this, &info, 1);
			this->dumbAssPad++;
			break;
		}
		case 3:
			if (!this->mAnimFinished)
				break;
			this->Voice(40, 4, 10);
			this->Send(0xE);
			this->Send(0xF);
			this->RunAnim(0x13, 0, -1);
			this->dumbAssPad++;
			break;
		case 4:
			if (!this->mAnimFinished)
				break;
			this->mWebTimer = 0;
			this->NextState(STATE_CHOOSE);
			break;
	}
}

// @Ok
// 0x80603880
void CShocker::Hurt(void)
{
	if (this->dumbAssPad)
	{
		this->EndAtAnimEnd();
		return;
	}
	this->Neutralize();
	this->field_2A8 &= ~0x10000;
	CSVector aim;
	memset(&aim, 0, sizeof(aim));
	Utils_CalcAim(&aim, &this->mPos, &G_MECHLIST_PLAYER->mPos);
	this->mAngles.vy = aim.vy;
	this->RunAnim(0xD, 0, -1);
	this->dumbAssPad++;
}

// @Ok
// 0x80601EC8
void CShocker::Dead(void)
{
	if (this->dumbAssPad == 0)
	{
		this->Neutralize();
		this->mCBodyFlags &= ~0x10;
		CSVector aim;
		memset(&aim, 0, sizeof(aim));
		Utils_CalcAim(&aim, &this->mPos, &G_MECHLIST_PLAYER->mPos);
		this->mAngles.vy = aim.vy;
		for (i32 i = 0; i < 2; i++)
			if (this->mGloves[i])
				this->mGloves[i]->mFade = 1;
		this->RunAnim(0xE, 0, -1);
		this->dumbAssPad++;
	}
	else if (this->dumbAssPad == 1 && this->mAnimFinished)
		this->SendDeathPulse();
}

// @Ok
// 0x8060393C
void CShocker::SideLeft(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			CSVector angles = turned(this->mAngles, -0x400);
			Utils_GetVecFromMagDir(&this->mVel, 5, &angles);
			this->Attack(0x15);
			break;
		}
		case 1:
			if (this->mFrame < 28)
				break;
			this->mVel.vx = 0;
			this->mVel.vy = 0;
			this->mVel.vz = 0;
			this->dumbAssPad++;
			break;
		case 2:
			if (this->mFrame < 35)
				break;
			this->Neutralize();
			this->BlastFromHand(HOOK_LEFT, 7, 0x40, 6, 0, 0x50);
			SFX_PlayPos(0x8207, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 3:
			this->EndAtAnimEnd();
			break;
	}
}

// @Ok
// 0x80603B78
void CShocker::SideRight(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Attack(0x16);
			break;
		case 1:
		{
			if (this->mFrame < 5)
				break;
			CSVector angles = turned(this->mAngles, 0x400);
			Utils_GetVecFromMagDir(&this->mVel, 4, &angles);
			this->dumbAssPad++;
			break;
		}
		case 2:
			if (this->mFrame < 17)
				break;
			this->BlastFromHand(HOOK_RIGHT, 7, 0x40, 9, 0, 0x50);
			SFX_PlayPos(0x8208, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 3:
			if (this->mFrame < 31)
				break;
			SFX_PlayPos(0x820E, &this->mPos, 0);
			this->Neutralize();
			this->dumbAssPad++;
			break;
		case 4:
			this->EndAtAnimEnd();
			break;
	}
}

// @Ok
// The message loop in 0x80601F90. 5 is web that hit him, 6 a pull on the web,
// 0xE and 0xF take the webs away.
void CShocker::ReadMessages(void)
{
	if (!this->pMessage)
		return;
	for (CMessage* m = this->pMessage; m; m = m->mNext)
	{
		i32 state = this->field_31C.bothFlags;
		i32 kind = m->field_14;
		m->field_10 |= 1;
		if (state == STATE_DEAD && kind <= 10)
			continue;
		if (kind == 6)
		{
			if (state != STATE_TUGGED)
				this->NextState(STATE_TUGGED);
		}
		else if (kind == 5)
		{
			if (state == STATE_WEBBED)
				this->dumbAssPad = 1;
			else if (state != STATE_TUGGED)
			{
				this->NextState(STATE_WEBBED);
				this->mLastWeb = 0;
			}
			if (!this->field_104.pWhatever || !Mem_RecoverPointer(&this->field_104))
				continue;
			i32 amount = Sm2_WebAmount(this);
			i32 value = Utils_GetValueFromDifficultyLevel(200, 150, 100, 75);
			this->mWebTimer += (amount - this->mLastWeb) * value * 0x28 >> 12;
			if (this->mWebTimer < 5)
				this->mWebTimer = 5;
			this->mLastWeb = amount;
		}
		else if (kind == 0xE)
			Sm2_BurstWeb(&this->field_104);
		else if (kind == 0xF)
			Sm2_BurstWeb(&this->field_10C);
	}
	this->CleanUpMessages(0, 0);
}

// @Ok
// 0x80601828: a dark patch on the floor under his hands and feet.
void CShocker::DrawShadow(void)
{
	static const i32 hooks[4] = { 6, 3, HOOK_RIGHT, HOOK_LEFT };
	CSVector angles;
	angles.vx = 0;
	angles.vy = this->mAngles.vy;
	angles.vz = 0;
	CVector front;
	Utils_GetVecFromMagDir(&front, 1, &angles);
	CVector side;
	side.vx = front.vz;
	side.vy = 0;
	side.vz = -front.vx;

	i32 low[2] = { -0x20, -0x40 };
	i32 high[2] = { 0x20, 0x40 };
	for (i32 i = 0; i < 4; i++)
	{
		CVector pos;
		Sm2_HookPosition(&pos, this, hooks[i]);
		i32 x = (pos.vx - this->mPos.vx) >> 12;
		i32 z = (pos.vz - this->mPos.vz) >> 12;
		i32 at[2] = { (x * side.vx + z * side.vz) >> 12, (x * front.vx + z * front.vz) >> 12 };
		for (i32 axis = 0; axis < 2; axis++)
		{
			if (at[axis] < low[axis])
				low[axis] = at[axis];
			if (at[axis] > high[axis])
				high[axis] = at[axis];
		}
	}

	CVector floor = this->mPos;
	floor.vy += this->field_21E << 12;
	if (!this->mFloorShadow)
	{
		this->mFloorShadow = new CQuadBit();
		this->mFloorShadow->SetTexture(0, 0);
		this->mFloorShadow->mFrigDeltaZ = 0x20;
		this->mFloorShadow->SetSemiTransparent();
		this->mFloorShadow->SetSubtractiveTransparency();
	}
	this->mFloorShadow->SetTransparency(0x40);
	this->mFloorShadow->SetCorners(
			floor + side * low[0] + front * high[1],
			floor + side * low[0] + front * low[1],
			floor + side * high[0] + front * high[1],
			floor + side * high[0] + front * low[1]);
}

// @Ok
// 0x80604710, the part that runs with the game. Every fire stage sends him a
// signal, and the bar moves on to the next mark.
const i32 GAUGE_STEP = 1400;
const i32 GAUGE_FULL = GAUGE_STEP * 6;
void CShocker::RunGauge(void)
{
	if (this->mGaugeStage < 0)
	{
		this->mGaugeTicks = GAUGE_FULL;
		this->mGaugeStage = 5;
	}
	if (gWideScreen > 0)
		return;
	if (this->mInputFlags & 1)
	{
		this->mInputFlags &= ~1;
		if (this->mGaugeStage > 0)
			this->mGaugeStage--;
	}
	if (this->mGaugeTicks > this->mGaugeStage * GAUGE_STEP)
		this->mGaugeTicks -= this->field_80;
	if (this->mGaugeStage < 4)
		Flash_Screen(static_cast<u8>((3 - this->mGaugeStage) * 0x40 / 3), 0, 0, 1000000, 0, 0);
}

// @Ok
// The part of 0x80604710 that draws.
void Sm2_DrawShockerGauge(void)
{
	static const u32 names[6] = { 0xAFE35503, 0x1C3E4CE9, 0x467613BE, 0xFCBF1FC0,
		0x98465B83, 0x1DB0794C };
	CShocker* boss = shocker();
	if (!boss || boss->mGaugeStage < 0 || gWideScreen > 0)
		return;
	i32 x = (GAUGE_FULL - boss->mGaugeTicks) / (GAUGE_FULL / 420) + 30;
	if (x < 30)
		x = 30;
	else if (x > 450)
		x = 450;
	Sm2_DrawPicture(names[boss->mGaugePicture], x, 225, 2.0f, 0x808080);
	boss->mGaugePicture = (boss->mGaugePicture + 1) % 3;
	Sm2_DrawPicture(names[3], 454, 219, 3.0f, 0x808080);
	for (i32 i = 0; i < 35; i++)
		Sm2_DrawPicture(names[4], 38 + i * 12, 233, 4.0f, 0x808080);
	Sm2_DrawPicture(names[5], 34, 234, 4.0f, 0x808080);
	// The PS1 code asks for an end piece at 462, 233 as well (0x6F11D1B0). No
	// file on the disc has it.
}

// @Ok
// 0x80601C04
i32 CShocker::Hit(SHitInfo* info)
{
	this->mHurtTimer = 0x3C;
	this->mWaits = 1000;
	this->mHitKind = Sm2_BossHitKind(info);
	i32 damage = (info->field_0 & 4) ? info->field_8 : 0;
	i32 health = static_cast<i16>(this->mHealth);
	switch (this->mHitKind)
	{
		case SM2_HIT_WEB:
		case SM2_HIT_DOME:
		case SM2_HIT_EXPLOSION:
			if (info->field_0 & 4)
				health -= 2 + (damage >> 3);
			break;
		case SM2_HIT_THROWN:
			health -= damage * 2;
			this->mHits++;
			break;
		case SM2_HIT_BIG_EXPLOSION:
			health -= damage * 4;
			this->mHits++;
			break;
		default:
			health -= damage;
			this->mHits++;
			break;
	}
	this->mHealth = static_cast<i16>(health < 0 ? 0 : health);
	this->Send(0xE);
	this->Send(0xF);

	i32 state = this->field_31C.bothFlags;
	if (health < 1)
	{
		if (state == STATE_DEAD)
			return 1;
		Redbook_XAStop();
		SFX_PlayPos(0x820D, &this->mPos, 0);
		this->Neutralize();
		this->NextState(STATE_DEAD);
		return 1;
	}
	Redbook_XAStop();
	if (this->mPainTimer < 1)
	{
		this->mPainTimer = 0x3C;
		SFX_PlayPos((Rnd(3) + 0x203) | 0x8000, &this->mPos, 0);
	}
	// his attacks go on, only a thrown object stops them
	if (state != STATE_RUN && state != STATE_CHARGE_GLOVES && state != STATE_TAUNT
			&& this->mHitKind != SM2_HIT_THROWN)
		return 1;
	if (this->mHitKind == SM2_HIT_WEB || this->mHitKind == SM2_HIT_DOME)
		return 1;
	this->Neutralize();
	this->NextState(STATE_HURT);
	return 1;
}

// @Ok
// 0x80601F90
void CShocker::AI(void)
{
	if (!G_MECHLIST_PLAYER || !G_CAMERA_LIST)
		return;
	this->RunTimer(&this->mPainTimer);
	this->mPos.vy = FLOOR_Y;
	this->field_2A8 &= ~0x20;
	if (this->field_31C.bothFlags == STATE_CHOOSE)
	{
		this->mHitDone = 0;
		this->Choose();
	}
	this->RunGauge();
	this->RunTimer(&this->mHurtTimer);
	Sm2_SetBossHurt(this->mHurtTimer);

	switch (this->field_31C.bothFlags)
	{
		case STATE_WHIRL:
		case STATE_BLAST:
		case STATE_GROUND:
		case STATE_DOUBLE_BLAST:
			this->field_2A8 |= 0x20;
			break;
	}
	switch (this->field_31C.bothFlags)
	{
		case STATE_INIT: this->Init(); break;
		case STATE_TAUNT: this->Taunt(); break;
		case STATE_WHIRL: this->Whirl(); break;
		case STATE_RUN: this->Run(); break;
		case STATE_CHARGE_GLOVES: this->ChargeGloves(); break;
		case STATE_BLAST: this->SingleBlast(); break;
		case STATE_GROUND: this->GroundBlast(); break;
		case STATE_DOUBLE_BLAST: this->DoubleBlast(); break;
		case STATE_WEBBED: this->Webbed(); break;
		case STATE_TUGGED: this->Tugged(); break;
		case STATE_HURT: this->Hurt(); break;
		case STATE_DEAD:
			this->field_310 = 0;
			this->Dead();
			break;
		case STATE_SIDE_LEFT: this->SideLeft(); break;
		case STATE_SIDE_RIGHT: this->SideRight(); break;
	}

	this->RunTimer(&this->mVoiceTimer);
	this->ReadMessages();
	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}
	this->DoPhysics(0);
	if (this->mGloves[0])
		Sm2_HookPosition(&this->mGloves[0]->mPos, this, HOOK_LEFT);
	if (this->mGloves[1])
		Sm2_HookPosition(&this->mGloves[1]->mPos, this, HOOK_RIGHT);
	if (this->field_31C.bothFlags != STATE_DEAD)
		M3d_PreprocessWibblyTextures(this->mRegion);
	M3d_BuildTransform(this);
	this->DrawShadow();
}

// @Ok
// 0x80600098
CBody* Sm2_CreateShocker(i16* pData, i32 node)
{
	return new CShocker(pData, node);
}
