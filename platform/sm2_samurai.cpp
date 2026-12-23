#include "sm2_samurai.h"

#include <cstring>

#include "sm2_boss.h"
#include "sm2_specweb.h"
#include "sm2_electricity.h"
#include "sm2_objects.h"
#include "sm2_script.h"

#include "../src/ai.h"
#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/bit2.h"
#include "../src/effects.h"
#include "../src/exp.h"
#include "../src/m3dcolij.h"
#include "../src/m3dutils.h"
#include "../src/manipob.h"
#include "../src/mem.h"
#include "../src/message.h"
#include "../src/panel.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2m3d.h"
#include "../src/ps2redbook.h"
#include "../src/spidey.h"
#include "../src/trig.h"
#include "../src/utils.h"
#include "../src/web.h"

enum { SAMURAI = 0x15A, SAMURAI_MACHINE = 0x15B };

// CBaddy::field_31C.bothFlags
enum EState
{
	STATE_INIT,
	STATE_ASLEEP,
	STATE_STAND,
	STATE_PATROL,
	STATE_CHASE,
	STATE_CUT,
	STATE_BEAM,
	STATE_HELD,
	STATE_OVERLOAD,
	STATE_TRAPPED,
	STATE_HURT,
	STATE_SHOCKED,
	STATE_DEAD,
	STATE_CHOOSE
};

enum EAnim
{
	ANIM_STAND,
	ANIM_START_WALK,
	ANIM_WALK,
	ANIM_STOP_WALK,
	ANIM_CUT,
	ANIM_BEAM_LEVEL,
	ANIM_BEAM_UP,
	ANIM_BEAM_STEEP,
	ANIM_KICK,
	ANIM_HURT,
	ANIM_TUGGED = 11,
	ANIM_BREAK_FREE = 12
};

enum { FULL_SPEED = 0x32, FULL_TURN = 0x37, WEB_TO_STOP = 0x3C };

enum
{
	MESSAGE_WEBBED = 5,
	MESSAGE_TRAPPED = 6,
	MESSAGE_BURST_WEB = 0xE,
	MESSAGE_BURST_YANK_WEB = 0xF
};

// 0x805431C8
static const i16 gLightDirections[9] = { 0, -1200, -2500, -2000, -1200, -600, 0, 0, 3000 };
static const i16 gLightColours[9] = { 2000, 2400, 2000, 2000, 2400, 2000, 2000, 2240, 2000 };

// Lines the player says once per level (+0x10A4 of the PS1 player).
enum { SAID_ON_BEAM = 2, SAID_ON_HIT = 4 };
static i32 gSaid;

// @Bogus
static i32 sayOnce(i32 line)
{
	if (gSaid & line)
		return 0;
	gSaid |= line;
	return 1;
}

class CSm2Samurai : public CBaddy
{
	public:
		CSm2Samurai(i16* pData, i32 node);
		virtual ~CSm2Samurai(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo* hit);
		virtual u8 Grab(CVector* pos);
		virtual u8 TugImpulse(CVector* from, CVector* dir, CVector* path);
		virtual void CreateCombatImpactEffect(CVector* pos, i32 kind);

	private:
		void SetState(i32 state);
		void SwitchOn(void);
		void PlaceLights(void);
		void ReadMessages(void);
		void SlowDownInWeb(void);
		void Fall(void);
		void BeKnockedBack(void);
		i32 IsFacingGoal(i32 toPlayer);
		i32 CanSeePlayer(void);
		i32 KeepDistance(void);
		i32 FindWayAround(CVector* goal);
		void BurstBothWebs(void);

		void Stand(void);
		void Patrol(void);
		void Chase(void);
		void Cut(void);
		void FireBeam(void);
		void BeHeld(void);
		void Overload(void);
		void BeTrapped(void);
		void BeHurt(void);
		void BeShocked(void);
		void BeDead(void);
		void Choose(void);

		SLight mLight;
		i32 mSpeed;
		i32 mTurn;
		i32 mDeathDelay;
		CVector mHeldAt;
		CVector mPush;
		i32 mPushTime;
		i32 mStruggle;
		i32 mMayFire;
		i32 mFireDelay;
		u32 mDropModel;
		u32 mDropItem;
		i32* mDropPulses;
		CWibbly* mBeam;
		CWibbly* mSwordArc;
		CGlow* mGlows[2];
};

// The torso of an overloaded samurai, flies at the player.
class CSm2SamuraiPart : public CBaddy
{
	public:
		CSm2SamuraiPart(const CVector* pos, const CSVector* angles, const CVector* push);
		virtual ~CSm2SamuraiPart(void);
		virtual void AI(void);

	private:
		SLight mLight;
};

class CSm2SamuraiMachine : public CBody
{
	public:
		CSm2SamuraiMachine(i16* pData, i32 node);
		virtual ~CSm2SamuraiMachine(void);
		virtual void AI(void);

	private:
		i32 mAwake;
};

// ------------------------------------------------------------------- parts

// @Ok
// 0x805401B8
CSm2SamuraiPart::CSm2SamuraiPart(const CVector* pos, const CSVector* angles, const CVector* push)
{
	this->InitItem("samurai");
	this->mPos = *pos;
	this->mAngles = *angles;
	this->mAcc = *push;
	this->mFlags |= 0x480;
	Sm2_SetLight(&this->mLight, gLightDirections, gLightColours, 1200, 1200, 1200);
	this->mpLight = &this->mLight;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->field_21E = 100;
	this->mRMinor = 0;
	this->field_194 = 0xFFFD807F;
}

// @Ok
// 0x805402B0
CSm2SamuraiPart::~CSm2SamuraiPart(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
}

// @Ok
// 0x80540314
void CSm2SamuraiPart::AI(void)
{
	for (CMessage* message = this->pMessage; message; message = message->mNext)
		message->field_10 |= 1;

	CVector from = this->mPos;
	this->DoPhysics(0);
	if (Sm2_LineToWall(&from, &this->mPos, 0))
	{
		new CWibbling3DExplosion(&this->mPos, "expgrnd", 1, 0, 0x8CA, 800, 0xC0, 2, 8, 0, 0);
		this->Die(0);
	}
	M3d_BuildTransform(this);
}

// ----------------------------------------------------------------- samurai

// @Ok
// 0x80540498
CSm2Samurai::CSm2Samurai(i16* pData, i32 node)
{
	this->InitItem("samurai");
	i16* p = this->SquirtAngles(this->SquirtPos(pData));
	i32* data = reinterpret_cast<i32*>((reinterpret_cast<u32>(p) + 3) & ~3u);
	this->mDropModel = *data++;
	this->mDropItem = *data ? *data++ : 0;
	this->mDropPulses = data;
	while (*data++)
		;

	this->mFlags |= 0x480;
	Sm2_SetLight(&this->mLight, gLightDirections, gLightColours, 1200, 1200, 1200);
	this->mpLight = &this->mLight;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->mType = SAMURAI;
	this->field_21E = 100;
	this->field_1F4 = node;
	this->mNode = static_cast<i16>(node);
	this->mRMinor = 0x82;
	i32 ground = Utils_GetGroundHeight(&this->mPos, 0, 0x200, 0);
	if (ground != -1)
		this->mPos.vy = ground - (this->field_21E << 12);
	this->field_230 = 0;
	this->field_216 = 0x20;
	this->mPushVal = 0x40;
	this->field_2A8 |= 1;
	this->ShadowOn();
	this->mShadowScale = 0x32;
	this->mHealth = 1;
	this->mMayFire = 1;
	this->mTurn = FULL_TURN;
	this->mSpeed = FULL_SPEED;
	this->SetState(STATE_INIT);
	this->ParseScript(reinterpret_cast<u16*>(data));
}

// @Ok
// 0x80540630
CSm2Samurai::~CSm2Samurai(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	delete this->mBeam;
	delete this->mSwordArc;
	delete this->mGlows[0];
	delete this->mGlows[1];
}

// @Ok
void CSm2Samurai::SetState(i32 state)
{
	this->field_31C.bothFlags = state;
	this->dumbAssPad = 0;
}

// @Ok
// 0x80540744
void CSm2Samurai::AI(void)
{
	if (this->field_31C.bothFlags != STATE_ASLEEP)
		this->Fall();
	this->SlowDownInWeb();
	this->BeKnockedBack();

	if (!G_MECHLIST_PLAYER->field_1AC)
	{
		if (!this->mMayFire && !this->RunTimer(&this->mFireDelay))
			this->mMayFire = 1;
	}
	else
	{
		this->mFireDelay = 300;
		this->mMayFire = 0;
	}

	i32 state = this->field_31C.bothFlags;
	this->field_310 = state >= STATE_CHASE && state <= STATE_SHOCKED ? 100 : 0;
	switch (state)
	{
		case STATE_INIT:
			// the step is not reset
			this->field_31C.bothFlags = STATE_ASLEEP;
			break;
		case STATE_ASLEEP:
			if (this->mInputFlags & 1)
			{
				SFX_PlayPos(0x8314, &this->mPos, 0);
				this->mInputFlags &= ~1;
				this->SwitchOn();
				this->field_31C.bothFlags = STATE_PATROL;
			}
			break;
		case STATE_STAND: this->Stand(); break;
		case STATE_PATROL: this->Patrol(); break;
		case STATE_CHASE: this->Chase(); break;
		case STATE_CUT: this->Cut(); break;
		case STATE_BEAM: this->FireBeam(); break;
		case STATE_HELD: this->BeHeld(); break;
		case STATE_OVERLOAD: this->Overload(); break;
		case STATE_TRAPPED: this->BeTrapped(); break;
		case STATE_HURT: this->BeHurt(); break;
		case STATE_SHOCKED: this->BeShocked(); break;
		case STATE_DEAD: this->BeDead(); break;
		case STATE_CHOOSE: this->Choose(); break;
	}

	if (this->mAnim == ANIM_WALK && (this->mFrame == 0 || this->mFrame == 0x10))
		SFX_PlayPos(0x8311, &this->mPos, 2);

	this->ReadMessages();
	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}
	this->PlaceLights();
	M3d_BuildTransform(this);
}

// @Ok
// 0x80540AC0
void CSm2Samurai::SwitchOn(void)
{
	if (!this->mSwordArc)
		this->mSwordArc = Sm2_NewArc(Rnd(0x40) + 0x40, Rnd(0x40) + 0x40, 0xF0,
				5, 0x40, 8, 8, 0x1B8, 0x6E, 800, 0x93, 0);
	for (i32 i = 0; i < 2; i++)
	{
		if (this->mGlows[i])
			continue;
		CGlow* glow = new CGlow(4, 1);
		glow->SetCentreRGB(0xFF, 0x32, 0x32);
		glow->SetRGB(200, 0, 0);
		glow->SetFringeRGB(0, 0, 0, 0);
		glow->SetFringeWidth(0, 2);
		glow->SetRadius(2);
		this->mGlows[i] = glow;
	}
}

// @Ok
// 0x80540CB0
void CSm2Samurai::PlaceLights(void)
{
	if (this->mSwordArc)
	{
		CVector from, to;
		Sm2_HookPosition(&from, this, 0x10);
		Sm2_HookPosition(&to, this, 0xF);
		this->mSwordArc->SetEndPoints(&from, &to);
	}
	for (i32 i = 0; i < 2; i++)
		if (this->mGlows[i])
			Sm2_HookPosition(&this->mGlows[i]->mPos, this, 0x12 + i);
}

// @Ok
void CSm2Samurai::BurstBothWebs(void)
{
	new CMessage(this, this, MESSAGE_BURST_WEB, 0);
	new CMessage(this, this, MESSAGE_BURST_YANK_WEB, 0);
}

// @Ok
// 0x80540DD8
void CSm2Samurai::ReadMessages(void)
{
	if (!this->pMessage)
		return;
	for (CMessage* message = this->pMessage; message; message = message->mNext)
	{
		if (this->field_31C.bothFlags != STATE_DEAD)
		{
			switch (message->field_14)
			{
				case MESSAGE_WEBBED:
				{
					// the taser web, the PS1 web effect knows its kind
					if (Sm2_WebAmount(this) && Sm2_TrapKind(this) == SM2_WEB_TASER)
					{
						this->mHealth -= 25;
						if (this->mHealth <= 0)
							this->SetState(STATE_DEAD);
					}
					break;
				}
				case MESSAGE_TRAPPED:
				{
					i32 state = this->mHealth > 24 ? STATE_TRAPPED : STATE_OVERLOAD;
					if (this->field_31C.bothFlags != state)
						this->SetState(state);
					this->BurstBothWebs();
					break;
				}
				case MESSAGE_BURST_WEB:
					Sm2_BurstWeb(&this->field_104);
					break;
				case MESSAGE_BURST_YANK_WEB:
					Sm2_BurstWeb(&this->field_10C);
					break;
			}
		}
		message->field_10 |= 1;
	}
	this->CleanUpMessages(0, 0);
}

// @Ok
// 0x80540FE4
void CSm2Samurai::SlowDownInWeb(void)
{
	CTrapWebEffect* web = 0;
	if (this->field_104.pWhatever && this->field_31C.bothFlags != STATE_DEAD)
		web = static_cast<CTrapWebEffect*>(Mem_RecoverPointer(&this->field_104));
	if (!web)
	{
		this->mSpeed = FULL_SPEED;
		this->mTurn = FULL_TURN;
		this->mAnimSpeed = 0x10000;
		return;
	}
	i32 left = WEB_TO_STOP - Sm2_WebAmount(this);
	if (left < 0)
	{
		this->CleanUpAIProcList(1);
		this->mDeathDelay = 100;
		this->mHealth = 0;
		this->SetState(STATE_DEAD);
		return;
	}
	this->mSpeed = left * FULL_SPEED / WEB_TO_STOP;
	this->mTurn = left * FULL_TURN / WEB_TO_STOP;
	this->mAnimSpeed = (left << 16) / WEB_TO_STOP;
	if (Rnd(100) < 15)
		Sm2_DropWebStrands(web, 1);
}

// @Ok
// 0x8054116C
void CSm2Samurai::Fall(void)
{
	i32 ground = Utils_GetGroundHeight(&this->mPos, 0x20, 0x400, 0);
	if (ground == -1)
		return;
	i32 y = ground - (this->field_21E << 12);
	if (this->mPos.vy < y)
	{
		this->mVel.vy += 0x1000;
		this->mPos.vy += this->mVel.vy * this->field_80;
		if (this->mPos.vy > y)
			this->mPos.vy = y;
	}
	else
	{
		this->mPos.vy = y;
		this->mVel.vy = 0;
	}
	this->mShadowPos.vx = this->mPos.vx;
	this->mShadowPos.vy = ground;
	this->mShadowPos.vz = this->mPos.vz;
}

// @Ok
// the start of 0x80540744
void CSm2Samurai::BeKnockedBack(void)
{
	i32 state = this->field_31C.bothFlags;
	if (this->mPushTime <= 0 || state == STATE_DEAD || state == STATE_ASLEEP || state == STATE_INIT)
		return;
	CVector before = this->mPos;
	this->mPos += this->mPush * this->field_80;
	this->RunTimer(&this->mPushTime);
	if (Sm2_PathBlocked(this, &before, &this->mPos))
	{
		this->mPush = CVector(0, 0, 0);
		this->mPushTime = 0;
		this->mPos = before;
	}
}

// @Ok
// 0x805412DC
i32 CSm2Samurai::Hit(SHitInfo* hit)
{
	static const u8 voices[5] = { 3, 4, 5, 7, 8 };

	Sm2_BurstWeb(&this->field_104);
	delete this->mBeam;
	this->mBeam = 0;
	this->CleanUpAIProcList(1);

	i32 damage = static_cast<i16>(hit->field_8);
	if ((hit->field_0 & 2) && (hit->field_4 == 0x20 || hit->field_4 == 0x22))
		damage *= 3;
	SFX_PlayPos(Rnd(2) ? 0x830C : 0x830D, &this->mPos, 0);
	if (hit->field_0 & 4)
		this->mHealth = static_cast<i16>(this->mHealth - damage);
	if (this->mHealth <= 0)
		this->SendDeathPulse();

	i32 state = this->field_31C.bothFlags;
	if (state != STATE_HELD)
	{
		if (state == STATE_ASLEEP)
			this->Baddy_SendSignal();
		else if (!Sm2_IsVoicePlaying() && !Rnd(4))
			Redbook_XAPlay(23, voices[Rnd(5)], 100);
		this->SwitchOn();
		if (hit->field_4 == 0x20)
			this->SetState(STATE_SHOCKED);
		else
			this->SetState(this->mHealth > 0 ? STATE_HURT : STATE_DEAD);
	}

	this->mPush = CVector(0, 0, 0);
	this->mPushTime = 0;
	if ((hit->field_0 & 0x18) && hit->field_1A)
	{
		this->mPushTime = hit->field_1A;
		this->mPush = hit->field_C * static_cast<i16>(hit->field_18) / this->mPushTime;
		this->mPush.vy = 0;
	}
	return 1;
}

// @Ok
// 0x80542310
u8 CSm2Samurai::Grab(CVector* pos)
{
	if (this->mHealth <= 0)
		return 0;
	this->mHeldAt = *pos;
	this->SetState(STATE_HELD);
	return 1;
}

// @Ok
// 0x80542674
u8 CSm2Samurai::TugImpulse(CVector*, CVector*, CVector* path)
{
	if (path)
		Mem_Delete(path);
	this->field_2A8 &= ~8;
	return 1;
}

// @Ok
// 0x80542D58
void CSm2Samurai::CreateCombatImpactEffect(CVector* pos, i32)
{
	if (G_MECHLIST_PLAYER->field_E1C == 0x20000000 && G_MECHLIST_PLAYER->field_5E8 == SM2_WEB_TASER)
		this->SetState(STATE_SHOCKED);
	else if (!Sm2_IsVoicePlaying() && sayOnce(SAID_ON_HIT))
		Redbook_XAPlay(23, 6, 100);
	new CCombatImpactRing(pos, 0x6C, 0x12, 0x12, 0x180, 0x700, 0x90);
	new CCombatImpactRing(pos, 0x90, 0x48, 0x48, 0xC0, 0x380, 0x48);
}

// @Ok
// 0x80541918
i32 CSm2Samurai::IsFacingGoal(i32 toPlayer)
{
	CSVector aim;
	Utils_CalcAim(&aim, &this->mPos, toPlayer ? &G_MECHLIST_PLAYER->mPos : &this->field_240);
	i32 turn = (aim.vy - this->mAngles.vy) & 0xFFF;
	// a small turn to the other side does not count, as in the original
	return turn >= 1 && turn < 700;
}

// @Ok
i32 CSm2Samurai::CanSeePlayer(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	return !player->field_57C && !Sm2_PathBlocked(this, &this->mPos, &player->mPos)
		&& this->CheckSightCone(0x800, 0x4B0, 0xDAC, 2000, player);
}

// @Ok
// 0x805429EC
// Steps back from another enemy that is too close.
i32 CSm2Samurai::KeepDistance(void)
{
	for (CBody* other = G_BADDY_LIST; other; other = static_cast<CBody*>(other->mNextItem))
	{
		if (other == this || Utils_CrapDist(this->mPos, other->mPos)
				>= static_cast<u32>(this->mRMinor + other->mRMinor))
			continue;
		CVector place = this->mPos + ((this->mPos - other->mPos) >> 4);
		if (Sm2_LineToWall(&this->mPos, &place, 0))
			continue;
		this->mPos = place;
		return 1;
	}
	return 0;
}

// @Ok
// 0x80542BEC
// Turns the way to the goal until it is free. The result is the angle.
i32 CSm2Samurai::FindWayAround(CVector* goal)
{
	if (!Sm2_PathBlocked(this, &this->mPos, goal))
		return 0;
	CVector way = *goal - this->mPos;
	for (i32 angle = 0; angle < 0x2AB; angle += 0x44)
	{
		for (i32 side = 1; side >= -1; side -= 2)
		{
			CVector turned;
			Utils_RotateY(&turned, &way, angle * side);
			turned += this->mPos;
			if (!Sm2_PathBlocked(this, &this->mPos, &turned))
			{
				*goal = turned;
				return angle;
			}
		}
	}
	return 0x2AA;
}

// @Ok
// 0x80541634
void CSm2Samurai::Stand(void)
{
	if (this->dumbAssPad == 0)
	{
		this->RunAnim(ANIM_STAND, 0, -1);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
		this->SetState(STATE_CHOOSE);
}

// @Ok
// 0x805416B4
void CSm2Samurai::Patrol(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			if (this->field_1F4 < 0)
			{
				this->SetState(STATE_STAND);
				return;
			}
			Trig_GetPosition(&this->field_240, this->field_1F4);
			this->field_240.vy = this->mPos.vy;
			if (Sm2_PathBlocked(this, &this->mPos, &this->field_240))
			{
				this->SetState(STATE_STAND);
				return;
			}
			SMoveToInfo way;
			way.field_0 = this->field_240;
			way.field_C = this->mSpeed;
			way.field_10 = this->mTurn;
			way.field_14 = 0x10;
			new CAIProc_MoveTo(this, &way, 1);
			this->RunAnim(ANIM_START_WALK, 0, -1);
			this->field_1F8 = 0;
			this->dumbAssPad++;
			break;
		}
		case 1:
			if (this->field_288 & 1)
			{
				this->field_288 &= ~1;
				this->RunAnim(ANIM_STOP_WALK, 0, -1);
				this->dumbAssPad++;
			}
			else if (this->mAnimFinished)
				this->RunAnim(ANIM_WALK, 0, -1);
			else if (!this->RunTimer(&this->field_1F8))
			{
				if (this->CanSeePlayer())
				{
					this->SetState(STATE_CHASE);
					this->CleanUpAIProcList(1);
				}
				else
					this->field_1F8 = 30;
			}
			break;
		case 2:
			if (!this->mAnimFinished)
				return;
			if (!this->GetNextWaypoint())
				this->field_1F4 = -1;
			this->SetState(STATE_CHOOSE);
			break;
	}
}

// @Ok
// 0x80541980
void CSm2Samurai::Chase(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	switch (this->dumbAssPad)
	{
		case 0:
			this->RunAnim(ANIM_START_WALK, 0, -1);
			this->field_1F8 = 0;
			this->dumbAssPad++;
			return;
		case 2:
			if (this->mAnimFinished)
			{
				this->RunAnim(ANIM_STOP_WALK, 0, -1);
				this->dumbAssPad++;
			}
			return;
		case 3:
			this->SetState(STATE_CHOOSE);
			return;
		case 1:
			break;
		default:
			return;
	}

	if (this->mAnimFinished)
		this->RunAnim(ANIM_WALK, 0, -1);
	if (player->field_57C)
	{
		this->dumbAssPad++;
		return;
	}
	if (!this->RunTimer(&this->field_1F8))
	{
		if (this->KeepDistance())
		{
			this->dumbAssPad++;
			return;
		}
		this->field_240 = player->mPos;
		if (!this->CheckSightCone(0x800, 0x4B0, 0xDAC, 0xDAC, player)
				|| this->FindWayAround(&this->field_240) >= 0x1C8)
		{
			this->dumbAssPad++;
			return;
		}
		// only when the straight way is free, FindWayAround moves the goal
		if (this->mMayFire && Rnd(100) < 15 && !(this->field_240 != player->mPos)
				&& (this->DistanceToPlayer(5) > 300 || player->field_8E8 || player->field_8E9)
				&& this->IsFacingGoal(0)
				&& !Sm2_PathBlocked(this, &this->mPos, &player->mPos))
		{
			this->SetState(STATE_BEAM);
			return;
		}
		this->field_1F8 = 30;
	}

	if (this->IsFacingGoal(0) && this->DistanceToPlayer(1) < 0xB4
			&& my_abs(player->mPos.vy - this->mPos.vy) < 0xC8000
			&& !Sm2_PathBlocked(this, &this->mPos, &player->mPos))
		this->SetState(STATE_CUT);

	CSVector aim;
	Utils_CalcAim(&aim, &this->mPos, &this->field_240);
	this->YawTowards(aim.vy, this->mTurn);
	CVector step;
	Utils_GetVecFromMagDir(&step, this->mSpeed, &this->mAngles);
	this->mPos += (step >> 4) * this->field_80;
}

// @Ok
// 0x80541CCC
void CSm2Samurai::FireBeam(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->dumbAssPad == 0)
	{
		SFX_PlayPos(0x8310, &this->mPos, 0);
		i32 flat = Utils_XZDist(&this->mPos, &player->mPos);
		i32 dist = Utils_Dist(this->mPos, player->mPos);
		i32 slope = dist ? Utils_ArcCos((flat << 12) / dist) : 0;
		i32 anim = ANIM_BEAM_LEVEL;
		if (slope >= 0x2AA)
			anim = ANIM_BEAM_STEEP;
		else if (slope >= 0xAA)
			anim = ANIM_BEAM_UP;
		this->RunAnim(anim, 0, -1);
		this->dumbAssPad++;
	}
	else if (this->dumbAssPad == 1)
	{
		if (this->mFrame < 0xE)
			return;
		delete this->mBeam;
		this->mBeam = Sm2_NewArc(Rnd(0x40) + 0x40, Rnd(0x40) + 0x40, 0xF0,
				8, 0x40, 0x20, 0x20, 0x1B8, 0x6E, 800, 0x93, 1);
		CVector from;
		Sm2_HookPosition(&from, this, 0xF);
		CVector to = this->field_240 - from;
		i32 length = to.Length();
		if (length)
			to /= length;
		to *= 0x1000;
		to += from;
		CVector hit;
		if (Sm2_LineToWall(&from, &to, &hit))
			to = hit;
		this->field_240 = to;

		// The original has the test the wrong way round: the beam hurts when
		// it misses the player (0x80541F68). Turned here.
		if (M3dColij_LineToSphere(&from, &to, &hit, player, 0, 0x1000))
		{
			Sm2_HitPlayerFrom(&this->mPos, 6, 0x15,
					Utils_GetValueFromDifficultyLevel(10, 15, 20, 30));
			SFX_PlayPos(0x8284, &player->mPos, 0);
			if (!Sm2_IsVoicePlaying() && sayOnce(SAID_ON_BEAM))
				Redbook_XAPlay(21, 8, 100);
			if (player->field_8E8 || player->field_8E9)
				player->KnockSpideyFromCrawlPosition();
		}
		this->mBeam->SetEndPoints(&from, &to);
		this->mBeam->mProtected = 1;
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
	{
		delete this->mBeam;
		this->mBeam = 0;
		this->SetState(STATE_CHASE);
	}
}

// @Ok
// 0x80542100
void CSm2Samurai::Cut(void)
{
	if (this->dumbAssPad == 0)
	{
		if (!Rnd(2))
		{
			SFX_PlayPos(0x830F, &this->mPos, 0);
			this->field_1F8 = 0;
			this->field_1FC = static_cast<u16>(Utils_GetValueFromDifficultyLevel(10, 15, 20, 30));
			this->RunAnim(ANIM_CUT, 0, -1);
			new CAIProc_MonitorAttack(this, 0, 0x4000, 0x28, 0);
		}
		else
		{
			SFX_PlayPos(0x830E, &this->mPos, 0);
			this->field_1FC = static_cast<u16>(Utils_GetValueFromDifficultyLevel(3, 8, 10, 15));
			this->RunAnim(ANIM_KICK, 0, -1);
			new CAIProc_MonitorAttack(this, 0, 0x30, 0x23, 0);
		}
		this->dumbAssPad++;
		return;
	}
	// the second swing
	if (this->mAnim == ANIM_CUT && this->mFrame > 0xD && !this->field_1F8)
	{
		SFX_PlayPos(0x830F, &this->mPos, 0);
		this->field_1F8 = 1;
	}
	if (!this->mAnimFinished)
		return;
	if (this->IsFacingGoal(1) && this->DistanceToPlayer(1) < 0xB4)
		this->dumbAssPad = 0;
	else
		this->SetState(STATE_CHASE);
}

// @Ok
// 0x80542350
void CSm2Samurai::BeHeld(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (player->mAnim == 0x7C && this->mAnim != ANIM_STAND)
		this->RunAnim(ANIM_STAND, 0, -1);

	if (this->dumbAssPad == 0)
	{
		this->Neutralize();
		this->RunAnim(ANIM_STAND, 0, -1);
		this->dumbAssPad++;
		return;
	}
	if (this->mAnimFinished)
		this->RunAnim(ANIM_STAND, 0, -1);
	if (this->dumbAssPad == 1)
	{
		if (my_abs(this->mPos.vx - this->mHeldAt.vx) < 0x14
				&& my_abs(this->mPos.vz - this->mHeldAt.vz) < 0x14)
		{
			this->mAngVel.vy = 0;
			this->mAngAcc.vy = 0;
			this->mAngles.vy = player->mAngles.vy;
			this->dumbAssPad++;
			return;
		}
		this->YawTowards(player->mAngles.vy, this->mTurn);
		this->mPos.vx += (this->mHeldAt.vx - this->mPos.vx) >> 1;
		this->mPos.vz += (this->mHeldAt.vz - this->mPos.vz) >> 1;
	}
	else if (!player->GrabUpdate(&this->mPos, &this->mAngles.vy))
		this->SetState(STATE_CHASE);
}

// @Ok
// 0x80542534
void CSm2Samurai::Overload(void)
{
	if (this->dumbAssPad == 0)
	{
		this->field_194 = 0x27F80;
		this->field_1F8 = 30;
		CVector push = G_MECHLIST_PLAYER->mPos - this->mPos;
		i32 length = push.Length();
		if (length)
			push /= length;
		push *= 0x14;
		push.vy = 0x6000;
		new CSm2SamuraiPart(&this->mPos, &this->mAngles, &push);
		this->dumbAssPad++;
	}
	else if (!this->RunTimer(&this->field_1F8))
	{
		this->mHealth = 0;
		this->SetState(STATE_DEAD);
		return;
	}
	Sm2_MakeSmoke(&this->mPos, 0xAAAAAA);
}

// @Ok
// 0x805426B8
void CSm2Samurai::BeTrapped(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->mStruggle = 60;
			this->dumbAssPad++;
			break;
		case 1:
			// TugImpulse takes the flag away
			if (!(this->field_2A8 & 8))
			{
				this->dumbAssPad++;
				break;
			}
			if (this->RunTimer(&this->mStruggle))
				break;
			this->field_2A8 &= ~8;
			this->BurstBothWebs();
			this->SetState(STATE_CHOOSE);
			break;
		case 2:
			this->mHealth -= 10;
			if (this->mHealth <= 0)
			{
				this->SetState(STATE_DEAD);
				break;
			}
			this->RunAnim(ANIM_TUGGED, 0, -1);
			this->dumbAssPad++;
			break;
		case 3:
			if (this->mAnimFinished)
			{
				this->RunAnim(ANIM_BREAK_FREE, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 4:
			if (this->mAnimFinished)
			{
				this->BurstBothWebs();
				this->SetState(STATE_CHOOSE);
			}
			break;
	}
}

// @Ok
// 0x80542828
void CSm2Samurai::BeHurt(void)
{
	if (this->dumbAssPad == 0)
	{
		this->RunAnim(ANIM_HURT, 0, -1);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
		this->SetState(STATE_CHOOSE);
}

// @Ok
// 0x80541594
void CSm2Samurai::BeShocked(void)
{
	if (this->dumbAssPad == 0)
	{
		this->CleanUpAIProcList(1);
		Effects_Electrify(this);
		this->RunAnim(ANIM_HURT, 0, -1);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
	{
		Effects_UnElectrify(this);
		this->SetState(STATE_CHOOSE);
	}
}

// @Ok
// 0x805428A8
void CSm2Samurai::BeDead(void)
{
	if (this->RunTimer(&this->mDeathDelay))
		return;
	SFX_PlayPos(0x8312, &this->mPos, 0);
	new CWibbling3DExplosion(&this->mPos, "expgrnd", 1, 0, 0x8CA, 800, 0xC0, 2, 8, 0, 0);
	if (this->mDropModel)
	{
		CVector place = this->mPos;
		i32 ground = Utils_GetGroundHeight(&place, 100, 200, 0);
		if (ground != -1)
			place.vy = ground - 0x5000;
		Sm2_DropItem(&place, this->mNode, this->mDropModel, this->mDropItem, this->mDropPulses);
	}
	this->Die(0);
}

// @Ok
// 0x80542B44
void CSm2Samurai::Choose(void)
{
	this->CleanUpAIProcList(1);
	if (!this->KeepDistance())
		this->SetState(this->CanSeePlayer() ? STATE_CHASE : STATE_PATROL);
}

// ----------------------------------------------------------------- machine

// @Ok
// 0x80542E74
CSm2SamuraiMachine::CSm2SamuraiMachine(i16* pData, i32 node)
{
	this->mType = SAMURAI_MACHINE;
	this->mNode = static_cast<i16>(node);
	this->mHealth = static_cast<i16>(Utils_GetValueFromDifficultyLevel(3, 5, 7, 9) * 50);
	this->SquirtAngles(this->SquirtPos(pData));
	this->AttachTo(&G_CONTROL_BADDY_LIST);
	Panel_CreateHealthBar(this, SAMURAI_MACHINE);
	Sm2_SetBossHurt(1);
}

// @Ok
// 0x80542F2C
CSm2SamuraiMachine::~CSm2SamuraiMachine(void)
{
	this->DeleteFrom(&G_CONTROL_BADDY_LIST);
	Panel_DestroyHealthBar();
}

// @Ok
// 0x80542F94
void CSm2SamuraiMachine::AI(void)
{
	if (this->mInputFlags & 1)
	{
		this->mInputFlags &= ~1;
		// the first signal starts the fight
		if (!this->mAwake)
			this->mAwake = 1;
		else if (this->mHealth > 0)
			this->mHealth -= 50;
	}
	Sm2_SetBossHurt(!this->mAwake);
}

// ----------------------------------------------------------------- factory

// @Ok
void Sm2_SamuraiModuleLoaded(void)
{
	gSaid = 0;
}

// @Ok
// 0x805400F0
CBody* Sm2_CreateSamurai(i16* pData, i32 node)
{
	return new CSm2Samurai(pData, node);
}

// @Ok
// 0x8054016C
CBody* Sm2_CreateSamuraiMachine(i16* pData, i32 node)
{
	return new CSm2SamuraiMachine(pData, node);
}
