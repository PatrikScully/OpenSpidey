#include "sm2_electro.h"

#include <cstring>

#include "sm2_boss.h"
#include "sm2_electricity.h"

#include "../src/ai.h"
#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/bit2.h"
#include "../src/camera.h"
#include "../src/exp.h"
#include "../src/m3dcolij.h"
#include "../src/m3dutils.h"
#include "../src/mem.h"
#include "../src/message.h"
#include "../src/panel.h"
#include "../src/platform.h"
#include "../src/ps2funcs.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2m3d.h"
#include "../src/ps2redbook.h"
#include "../src/shell.h"
#include "../src/spidey.h"
#include "../src/trig.h"
#include "../src/utils.h"

enum { ELECTRO = 0x156, PLATFORM = 0x192 };
enum { RIGHT_HAND = 0x10, LEFT_HAND = 9 };

// CBaddy::field_31C.bothFlags
enum EState
{
	STATE_INIT,
	STATE_WAVE,
	STATE_PLATFORM,
	STATE_POWER_UP,
	STATE_SIGNAL,
	STATE_SPIN,
	STATE_BOLT_FAR,
	STATE_BOLT_NEAR,
	STATE_HAND_BOLT_FAR,
	STATE_HAND_BOLT_NEAR,
	STATE_RISE,
	STATE_LAND,
	STATE_SHOT_DOWN,
	STATE_TAUNT,
	STATE_DIE,
	STATE_DIE_IN_AIR,
	STATE_CHOOSE
};

// Heights of the room of e6m3.
enum { STAND_Y = -0x33E000, FLOOR_Y = -0x2D5000, HOVER_HEIGHT = 0xFA000 };

// 0x80485004
static const i16 gLightDirections[9] = { -2047, 0, 0, 0, 0, 4096, 0, 0, -4096 };
static const i16 gLightColours[9] = { 2400, 1600, 1200, 1200, 2000, 1200, 1200, 1600, 2400 };

static class CSm2Electro* gElectro;

class CSm2Electro : public CBaddy
{
	public:
		CSm2Electro(i16* pData, i32 node);
		virtual ~CSm2Electro(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo* hit);

	private:
		void SetState(i32 state);
		i32 GoDownFirst(void);
		i32 GoUpFirst(void);
		void NextStep(void) { this->dumbAssPad++; }
		void DropEffects(void);
		void ReadPlaces(void);
		void Choose(void);
		void WatchPlayer(i32 speed);
		void AimAtPlayer(void);
		i32 HitsPlayer(const CVector* end, i32 damage);
		void DrawShadow(void);
		void FireRoomBeams(void);
		void SayBeforeBolt(void);

		void Wave(void);
		void ThrowPlatform(void);
		void MovePlatform(void);
		void PowerUp(void);
		void Signal(void);
		void Spin(void);
		void Bolt(void);
		void HandBolt(void);
		void Rise(void);
		void Land(void);
		void ShotDown(void);
		void Taunt(void);
		void Dying(i32 inAir);

		SLight mLight;
		i32 mPulseNode;
		CVector mBeamFrom[8];
		CVector mBeamTo[8];
		CPlatform* mPlatforms[3];
		i32 mPlatform;
		i32 mHurtTime;
		i32 mHurtSound;
		CQuadBit* mShadow;
		// 4 for the attacks, 2 for the way up
		CWibbly* mArcs[4];
		CWibbly* mLiftArcs[2];
		CSuper* mTauntRing;
		CSuper* mBall;
		i32 mHeight;
		i32 mInAir;
		i32 mLiftEnd;
		i32 mBeamSet;
		i32 mBeamTime;
		i32 mSpins;
		i32 mDelay;
		i32 mNextState;
		i32 mPoweredUp;
		i32 mPlatformPhase;
		i32 mFirstPlatform;
		i32 mTurnGoal;
		u32 mChargeSound;
		u32 mBallSound;
};

// The bolt of type 424.
class CSm2ElectroStrike : public CNonRenderedBit
{
	public:
		CSm2ElectroStrike(i32 node);
		virtual ~CSm2ElectroStrike(void);
		virtual void Move(void);

	private:
		SHandle mElectro;
		CVector mFrom;
		CVector mTarget;
		CWibbly* mArcs[2];
		i32 mDone;
		i32 mAtPlayer;
};

// A beam across the room.
class CSm2RoomBeam : public CNonRenderedBit
{
	public:
		CSm2RoomBeam(const CVector* from, const CVector* to);
		virtual ~CSm2RoomBeam(void);
		virtual void Move(void);

	private:
		void Flicker(void);
		void Draw(void);

		enum { POINTS = 9 };
		CVector mFrom;
		CVector mTo;
		CVector mLastEnd;
		CGouraudRibbon* mOuter;
		CGouraudRibbon* mInner;
		u32 mHitTime;
		i32 mStarted;
		u32 mSound;
};

// The model "eshield": the wave that pushes the player away or the ball around
// a platform that Electro moves.
class CSm2ElectroShield : public CSuper
{
	public:
		CSm2ElectroShield(i32 node, const CVector* pos, const CSVector* angles, i32 scale);
		virtual ~CSm2ElectroShield(void);
};

class CSm2ElectroWave : public CSm2ElectroShield
{
	public:
		CSm2ElectroWave(i32 node, const CVector* pos, const CSVector* angles);
		virtual void AI(void);

	private:
		i32 mPushed;
		i32 mFrames;
};

class CSm2ElectroBall : public CSm2ElectroShield
{
	public:
		CSm2ElectroBall(i32 node, const CVector* pos, i32 radius);
		virtual void AI(void);
};

class CSm2TauntRing : public CSuper
{
	public:
		CSm2TauntRing(i32 node, const CVector* pos, const CSVector* angles);
		virtual ~CSm2TauntRing(void);
		virtual void AI(void);

	private:
		SLight mLight;
};

// ------------------------------------------------------------------ strike

// @Ok
// 0x80480170
CSm2ElectroStrike::CSm2ElectroStrike(i32 node)
{
	this->mArcs[0] = 0;
	this->mArcs[1] = 0;
	this->mDone = 0;
	this->mAtPlayer = Rnd(10) == 1;
	if (this->mAtPlayer)
		this->mTarget = G_MECHLIST_PLAYER->mPos;
	else
		Trig_GetPosition(&this->mTarget, node);
	this->mElectro = Mem_MakeHandle(gElectro);
	this->mFrom = gElectro->mPos;
}

// @Ok
// 0x80480268
CSm2ElectroStrike::~CSm2ElectroStrike(void)
{
	delete this->mArcs[0];
	delete this->mArcs[1];
}

// @Ok
// 0x80480310
void CSm2ElectroStrike::Move(void)
{
	CSuper* electro = reinterpret_cast<CSuper*>(Mem_RecoverPointer(&this->mElectro));
	this->mAge++;
	if (this->mAge == 1 && electro)
	{
		CVector hand;
		this->mArcs[0] = Sm2_NewArc(255, 255, 137, 15, 350, 0x80, 0xC0, 440, 110, 800, 147, 0);
		this->mArcs[1] = Sm2_NewArc(255, 234, 255, 15, 350, 0x80, 0xC0, 440, 110, 800, 147, 0);
		Sm2_HookPosition(&hand, electro, RIGHT_HAND);
		this->mArcs[0]->SetEndPoints(&hand, &this->mTarget);
		Sm2_HookPosition(&hand, electro, LEFT_HAND);
		this->mArcs[1]->SetEndPoints(&hand, &this->mTarget);
	}
	else if (this->mAge == 10)
	{
		CVector place = ((this->mFrom - this->mTarget) >> 3) + this->mTarget;
		SFX_PlayPos(0x82A8, &place, 0);
		new CGrenadeExplosion(&place);
		G_CAMERA_LIST->Shake(place, CAMERASHAKE_MEDIUM);
	}
	else if (this->mAge == 15)
	{
		Sm2_EndArc(&this->mArcs[0]);
		Sm2_EndArc(&this->mArcs[1]);
		this->Die();
	}

	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->mDone || !player)
		return;

	CVector at;
	if (M3dColij_LineToSphere(&this->mFrom, &this->mTarget, &at, player, 0, 0x1000))
	{
		Sm2_HitPlayerFrom(&this->mFrom, 6, 0x15, 10);
		this->mDone = 1;
	}
	if (this->mAge <= 10)
		return;
	i32 dist = Utils_CrapDist(this->mTarget, player->mPos);
	if (dist < 700)
	{
		i32 damage = (700 - dist) / 28;
		if (this->mAtPlayer)
			damage >>= 2;
		Sm2_HitPlayerFrom(&this->mTarget, 4, 0, damage);
		player->KnockSpideyFromCrawlPosition();
		this->mDone = 1;
		if (electro)
			Sm2_Say(36, (Rnd(11) & 1) + 1, &electro->mPos);
	}
}

// --------------------------------------------------------------- room beam

// @Ok
// 0x80480694
CSm2RoomBeam::CSm2RoomBeam(const CVector* from, const CVector* to)
{
	this->mFrom = *from;
	this->mTo = *to;
	this->mHitTime = 0;
	this->mStarted = 0;
	this->mOuter = new CGouraudRibbon(POINTS, 0);
	this->mOuter->SetWidth(0x14);
	this->mOuter->mProtected = 1;
	this->mInner = new CGouraudRibbon(POINTS, 0);
	this->mInner->SetWidth(5);
	this->mInner->mProtected = 1;
	this->mOuter->SetRGB(0xCC, 0, 0xFF);
	this->Flicker();
	// both start at the wall, the first Move draws them
	for (i32 i = 0; i < POINTS; i++)
	{
		this->mOuter->mpPoints[i].Pos = *from;
		this->mInner->mpPoints[i].Pos = *from;
	}
	this->mSound = SFX_Play(0x8014, 0x2000, 0);
}

// @Ok
// 0x804807A0
CSm2RoomBeam::~CSm2RoomBeam(void)
{
	delete this->mOuter;
	delete this->mInner;
	SFX_Stop(this->mSound);
}

// @Ok
// 0x80480888
void CSm2RoomBeam::Flicker(void)
{
	for (i32 i = 0; i < POINTS; i++)
	{
		u8 grey = static_cast<u8>((Rnd(256) * 0xFF) >> 8);
		SRibbonPoint* point = &this->mInner->mpPoints[i];
		point->r = grey;
		point->g = grey;
		point->b = grey;
	}
}

// @Ok
// 0x804808EC
void CSm2RoomBeam::Draw(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	CVector end;
	if (!player || !M3dColij_LineToSphere(&this->mFrom, &this->mTo, &end, player, 0, 0x1000))
	{
		end = this->mTo;
	}
	else if (static_cast<u32>(G_TIMER_RELATED) - this->mHitTime > 0x3C)
	{
		this->mHitTime = G_TIMER_RELATED;
		Sm2_HitPlayerFrom(&this->mFrom, 6, 0x19, 5);
		player->KnockSpideyFromCrawlPosition();
	}

	CVector smoke = end;
	if (this->mStarted)
		smoke = this->mLastEnd + (((end - this->mLastEnd) * Rnd(256)) >> 8);
	this->mLastEnd = end;
	this->mStarted = 1;
	CSmokeGenerator* puff = new CSmokeGenerator(&smoke, 1, 2, 100, 0, 0x80, 5, 20, 1000, 700);
	puff->mFrigDeltaZ = 0;

	CVector step = (end - this->mFrom) >> 3;
	CVector pos = this->mFrom;
	for (i32 i = 0; i < POINTS; i++)
	{
		this->mOuter->mpPoints[i].Pos = pos;
		this->mInner->mpPoints[i].Pos = pos;
		pos += step;
	}
	this->Flicker();
}

// @Ok
// 0x80480C1C
void CSm2RoomBeam::Move(void)
{
	this->mAge++;
	this->Draw();
	if (this->mAge > 25)
		this->Die();
}

// ----------------------------------------------------------------- shields

// @Ok
CSm2ElectroShield::CSm2ElectroShield(i32 node, const CVector* pos, const CSVector* angles, i32 scale)
{
	this->InitItem("eshield");
	this->AttachTo(&MiscList);
	this->mNode = static_cast<i16>(node);
	this->mRMinor = 5;
	this->mPos = *pos;
	if (angles)
		this->mAngles = *angles;
	this->mFlags |= 0x200;
	this->mCBodyFlags &= ~0x10;
	this->mScale.vx = scale;
	this->mScale.vy = scale;
	this->mScale.vz = scale;
}

// @Ok
CSm2ElectroShield::~CSm2ElectroShield(void)
{
	this->DeleteFrom(&MiscList);
}

// @Ok
// 0x80480C6C
CSm2ElectroWave::CSm2ElectroWave(i32 node, const CVector* pos, const CSVector* angles)
	: CSm2ElectroShield(node, pos, angles, 0x100)
{
	this->mPushed = 0;
	this->mFrames = -2;
}

// @Ok
// 0x80480DBC
void CSm2ElectroWave::AI(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->mScale.vx > 0x5800)
	{
		this->Die();
	}
	else if (this->mFrames > 4)
	{
		this->mScale.vx += 0x400;
		this->mScale.vy += 0x400;
		this->mScale.vz += 0x400;
		i32 radius = (this->mScale.vx * 75) >> 10;
		if (player && Utils_CrapDist(this->mPos, player->mPos) < radius)
		{
			CVector way = player->mPos - this->mPos;
			way.vy = 0;
			way >>= 12;
			if (!way.vx && !way.vz)
				way.vz = 1;
			VectorNormal(reinterpret_cast<VECTOR*>(&way), reinterpret_cast<VECTOR*>(&way));
			way *= 0x80;
			CVector to = player->mPos + way;
			CVector from = player->mPos;
			if (!Utils_LineOfSight(&from, &to, &to, 0))
				way = to - player->mPos;
			player->mPos += way >> 1;
			if (!this->mPushed)
			{
				this->mPushed = 1;
				Sm2_ThrowPlayerBack(&this->mPos, 0xAC);
			}
		}
	}
	this->mFrames++;
	M3d_PreprocessWibblyTextures(this->mRegion);
	M3d_BuildTransform(this);
}

// @Ok
// 0x80481058
CSm2ElectroBall::CSm2ElectroBall(i32 node, const CVector* pos, i32 radius)
	: CSm2ElectroShield(node, pos, 0, (radius << 12) / 300)
{
}

// @Ok
// 0x804811A8
void CSm2ElectroBall::AI(void)
{
	this->mAngles.vx += 0x80;
	this->mAngles.vy -= 0x80;
	this->mAngles.vz += 0x80;
	M3d_PreprocessWibblyTextures(this->mRegion);
	M3d_BuildTransform(this);
}

// @Ok
// 0x804811FC
CSm2TauntRing::CSm2TauntRing(i32 node, const CVector* pos, const CSVector* angles)
{
	this->InitItem("etaunt");
	this->AttachTo(&MiscList);
	this->mFlags |= 0x480;
	Sm2_SetLight(&this->mLight, gLightDirections, gLightColours, 1920, 1920, 1920);
	this->mpLight = &this->mLight;
	this->mNode = static_cast<i16>(node);
	this->mRMinor = 5;
	this->mPos = *pos;
	this->mAngles = *angles;
	this->mCBodyFlags &= ~0x10;
}

// @Ok
// 0x804812F4
CSm2TauntRing::~CSm2TauntRing(void)
{
	this->DeleteFrom(&MiscList);
}

// @Ok
// 0x80481358
void CSm2TauntRing::AI(void)
{
	M3d_PreprocessWibblyTextures(this->mRegion);
	M3d_BuildTransform(this);
}

// ----------------------------------------------------------------- Electro

// @Ok
// 0x80481420
CSm2Electro::CSm2Electro(i16* pData, i32 node)
{
	this->InitItem("electro");
	i16* p = this->SquirtAngles(this->SquirtPos(pData));
	this->mPulseNode = static_cast<u16>(*p);
	this->mFlags |= 0x480;
	Sm2_SetLight(&this->mLight, gLightDirections, gLightColours, 1920, 1920, 1920);
	this->mpLight = &this->mLight;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->mType = ELECTRO;
	this->field_21E = 0x69;
	u16* links = Trig_GetLinksPointer(node);
	for (i32 i = links[0]; i > 0; i--)
	{
		if (*reinterpret_cast<i16*>(G_OFFSETLIST[links[i]]) == 3)
			this->field_1F4 = links[i];
	}
	this->mRMinor = 200;
	this->mPushVal = 0x40;
	this->mNode = static_cast<i16>(node);
	this->field_230 = 0;
	this->field_216 = 0x20;
	this->field_2A8 |= 0x10201;
	this->mHealth = static_cast<i16>(Utils_GetValueFromDifficultyLevel(550, 650, 850, 950));
	gBossRelated = reinterpret_cast<i32>(this);
	gElectro = this;
	Panel_CreateHealthBar(this, ELECTRO);
	this->SetState(STATE_INIT);
}

// @Ok
// 0x804815E0
CSm2Electro::~CSm2Electro(void)
{
	this->DropEffects();
	delete this->mShadow;
	this->mShadow = 0;
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	Panel_DestroyHealthBar();
	gBossRelated = 0;
	gElectro = 0;
	Sm2_SetBossHurt(0);
}

// @Ok
void CSm2Electro::SetState(i32 state)
{
	this->field_31C.bothFlags = state;
	this->dumbAssPad = 0;
}

// @Ok
// Attacks from the ground: land first and come back to this state.
i32 CSm2Electro::GoDownFirst(void)
{
	if (!this->mInAir)
		return 0;
	this->mNextState = this->field_31C.bothFlags;
	this->SetState(STATE_LAND);
	return 1;
}

// @Ok
i32 CSm2Electro::GoUpFirst(void)
{
	if (this->mInAir)
		return 0;
	this->mNextState = this->field_31C.bothFlags;
	this->SetState(STATE_RISE);
	return 1;
}

// @Ok
// The end of all arcs and models, from 0x80481A9C.
void CSm2Electro::DropEffects(void)
{
	i32 i;
	for (i = 0; i < 4; i++)
		Sm2_EndArc(&this->mArcs[i]);
	for (i = 0; i < 2; i++)
		Sm2_EndArc(&this->mLiftArcs[i]);
	if (this->mTauntRing)
		this->mTauntRing->Die();
	this->mTauntRing = 0;
	if (this->mBall)
		this->mBall->Die();
	this->mBall = 0;
}

// @Ok
// 0x80482258 and 0x804822DC
void CSm2Electro::ReadPlaces(void)
{
	i32 i;
	for (i = 0; i < 8; i++)
	{
		this->GetNextWaypoint();
		Trig_GetPosition(&this->mBeamTo[i], this->field_1F4);
		this->GetNextWaypoint();
		Trig_GetPosition(&this->mBeamFrom[i], this->field_1F4);
	}
	i = 0;
	for (CItem* item = G_ENVIRONMENTAL_OBJECT_LIST; item; item = item->mNextItem)
	{
		if (item->mType == PLATFORM && i < 3
			&& (static_cast<CPlatform*>(item)->field_218 & 0x10))
			this->mPlatforms[i++] = static_cast<CPlatform*>(item);
	}
}

// @Ok
void CSm2Electro::WatchPlayer(i32 speed)
{
	new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 0, speed, 0x10);
}

// @Ok
// Turns to the player at once.
void CSm2Electro::AimAtPlayer(void)
{
	CSVector aim;
	aim.vx = 0;
	aim.vy = 0;
	aim.vz = 0;
	Utils_CalcAim(&aim, &this->mPos, &G_MECHLIST_PLAYER->mPos);
	this->mAngles.vy = aim.vy;
}

// @Ok
// The two beams on, every 180 ticks, once Electro is powered up.
void CSm2Electro::FireRoomBeams(void)
{
	if (!this->mPoweredUp || this->RunTimer(&this->mBeamTime))
		return;
	this->mBeamTime = 180;
	this->mBeamSet++;
	for (i32 i = this->mBeamSet & 1; i < 8; i += 2)
		new CSm2RoomBeam(&this->mBeamFrom[i], &this->mBeamTo[i]);
}

// @Ok
// 0x80481680
void CSm2Electro::AI(void)
{
	this->RunTimer(&this->mHurtTime);
	this->RunTimer(&this->mHurtSound);
	Sm2_SetBossHurt(this->mHurtTime > 0);
	if (this->mInputFlags & 1)
	{
		this->mInputFlags &= ~1;
		this->mPlatformPhase ^= 1;
	}
	this->FireRoomBeams();
	if (this->field_31C.bothFlags == STATE_CHOOSE)
		this->Choose();

	CCamera* camera = G_CAMERA_LIST;
	if (this->field_31C.bothFlags == STATE_INIT
		|| (!G_MECHLIST_PLAYER->field_1AC && !G_MECHLIST_PLAYER->field_8EA
			&& camera->mCameraMode != CAMERAMODE_BOSSBEAST))
	{
		camera->SetMode(CAMERAMODE_BOSSBEAST);
		camera->field_2A4 = 100;
		camera->field_2A8 = 10;
	}

	switch (this->field_31C.bothFlags)
	{
		case STATE_INIT:
			this->ReadPlaces();
			this->mFirstPlatform = 1;
			this->mNextState = STATE_TAUNT;
			this->SetState(STATE_TAUNT);
			break;
		case STATE_WAVE: this->Wave(); break;
		case STATE_PLATFORM: this->ThrowPlatform(); break;
		case STATE_POWER_UP: this->PowerUp(); break;
		case STATE_SIGNAL: this->Signal(); break;
		case STATE_SPIN: this->Spin(); break;
		case STATE_BOLT_FAR:
		case STATE_BOLT_NEAR: this->Bolt(); break;
		case STATE_HAND_BOLT_FAR:
		case STATE_HAND_BOLT_NEAR: this->HandBolt(); break;
		case STATE_RISE: this->Rise(); break;
		case STATE_LAND: this->Land(); break;
		case STATE_SHOT_DOWN: this->ShotDown(); break;
		case STATE_TAUNT: this->Taunt(); break;
		case STATE_DIE: this->Dying(0); break;
		case STATE_DIE_IN_AIR: this->Dying(1); break;
	}

	for (CMessage* message = this->pMessage; message; message = message->mNext)
		message->field_10 |= 1;
	if (this->pMessage)
		this->CleanUpMessages(0, 0);
	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}

	this->mPos.vy = STAND_Y - this->mHeight;
	this->DoPhysics(0);
	M3d_PreprocessWibblyTextures(this->mRegion);
	M3d_BuildTransform(this);
	this->DrawShadow();
}

// @Ok
// 0x80481A9C
i32 CSm2Electro::Hit(SHitInfo* hit)
{
	i32 state = this->field_31C.bothFlags;
	if (state == STATE_DIE || state == STATE_DIE_IN_AIR)
		return 0;
	if (this->mBallSound)
	{
		SFX_Stop(this->mBallSound);
		this->mBallSound = 0;
	}

	i32 kind = Sm2_BossHitKind(hit);
	i32 web = kind == SM2_HIT_WEB || kind == SM2_HIT_DOME;
	i32 damage = hit->field_0 & 4 ? hit->field_8 : 0;
	this->field_318 = kind;
	this->mHurtTime = 60;
	if (web)
	{
		damage >>= 3;
		Sm2_Say(35, Rnd(17) % 3 + 10, &this->mPos);
	}
	else
	{
		i32 group = G_REDBOOK_XA_RELATED_ONE;
		if (Sm2_IsVoicePlaying() && group >= 35 && group <= 37)
			Redbook_XAStop();
		if (this->mHurtSound < 1)
		{
			this->mHurtSound = 60;
			SFX_PlayPos(0x824C, &this->mPos, 0);
		}
	}
	this->mHealth = static_cast<i16>(this->mHealth - damage);

	i32 steady = web || state == STATE_WAVE || state == STATE_SHOT_DOWN || state == STATE_LAND
		|| state == STATE_RISE || state == STATE_POWER_UP;
	if (steady && this->mHealth > 0)
		return 1;

	this->DropEffects();
	this->Neutralize();
	if (this->mHealth <= 0)
	{
		this->mHealth = 0;
		this->SetState(this->mInAir ? STATE_DIE_IN_AIR : STATE_DIE);
	}
	else
	{
		this->SetState(this->mInAir ? STATE_SHOT_DOWN : STATE_WAVE);
	}
	return 1;
}

// @Ok
// 0x80481E0C. A dark patch under Electro that gets smaller with the height.
void CSm2Electro::DrawShadow(void)
{
	static const i32 hooks[4] = { 4, 1, RIGHT_HAND, LEFT_HAND };

	i32 size = 0x1000 - (this->mHeight >> 9);
	if (size < 0)
	{
		delete this->mShadow;
		this->mShadow = 0;
		return;
	}

	MATRIX local;
	M3dMaths_TransposeMatrix1(&this->mTransform, &local);
	gte_SetRotMatrix(&local);
	i32 minX = -0x20, maxX = 0x20, minZ = -0x40, maxZ = 0x40;
	i32 i;
	for (i = 0; i < 4; i++)
	{
		CVector at;
		Sm2_HookPosition(&at, this, hooks[i]);
		at -= this->mPos;
		at >>= 12;
		gte_ldlvl(reinterpret_cast<VECTOR*>(&at));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&at));
		if (at.vx > maxX)
			maxX = at.vx;
		if (at.vx < minX)
			minX = at.vx;
		if (at.vz > maxZ)
			maxZ = at.vz;
		if (at.vz < minZ)
			minZ = at.vz;
	}

	CVector corners[4];
	gte_SetRotMatrix(&this->mTransform);
	for (i = 0; i < 4; i++)
	{
		CVector* corner = &corners[i];
		corner->vx = ((i < 2 ? minX : maxX) * size) >> 12;
		corner->vy = 0;
		corner->vz = ((i & 1 ? minZ : maxZ) * size) >> 12;
		gte_ldlvl(reinterpret_cast<VECTOR*>(corner));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(corner));
		*corner <<= 12;
		*corner += this->mPos;
		corner->vy = FLOOR_Y;
	}

	if (!this->mShadow)
	{
		G_TOTALBITUSAGE = 0;
		this->mShadow = new CQuadBit();
		G_TOTALBITUSAGE = 1;
		this->mShadow->mProtected = 1;
		this->mShadow->SetTexture(0, 0);
		this->mShadow->mFrigDeltaZ = 0x20;
		this->mShadow->SetSemiTransparent();
		this->mShadow->SetSubtractiveTransparency();
	}
	this->mShadow->SetTransparency(0x40);
	this->mShadow->SetCorners(corners[0], corners[1], corners[2], corners[3]);
}

// @Ok
// 0x80482384
void CSm2Electro::Choose(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	this->Neutralize();
	i32 next = STATE_TAUNT;
	if (player->mHealth > 0)
	{
		if (!this->mPoweredUp
			&& this->mHealth < Utils_GetValueFromDifficultyLevel(250, 300, 400, 550))
		{
			next = STATE_POWER_UP;
		}
		else if (Sm2_IsPlayerKnockedBack())
		{
			next = STATE_TAUNT;
		}
		else if (this->mPlatformPhase)
		{
			next = STATE_PLATFORM;
			if (Rnd(100) < 25)
				next = Rnd(100) < 40 ? STATE_SIGNAL : STATE_SPIN;
		}
		else
		{
			i32 dist = Utils_CrapXZDist(this->mPos, player->mPos);
			if (dist < 600)
				next = STATE_WAVE;
			else if (dist < 1150)
				next = Rnd(100) < 60 ? STATE_HAND_BOLT_NEAR : STATE_BOLT_NEAR;
			else if (dist < 1550)
				next = Rnd(100) < 40 ? STATE_HAND_BOLT_FAR : STATE_BOLT_FAR;
			else if (Rnd(100) >= 10)
				next = Rnd(100) < 30 ? STATE_BOLT_FAR : STATE_SIGNAL;
		}
	}
	this->SetState(next);
}

// @Ok
// 0x8048252C
void CSm2Electro::Wave(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			if (this->GoDownFirst())
				break;
			i32 voice = Rnd(11);
			if (voice < 8)
				Sm2_Say(35, (voice & 1) + 1, &this->mPos);
			this->Neutralize();
			this->RunAnim(4, 0, 0x14);
			this->mChargeSound = SFX_PlayPos(0x82A5, &this->mPos, 0);
			this->NextStep();
			break;
		}
		case 1:
		{
			if (!this->mAnimFinished)
				break;
			CVector hand;
			Sm2_HookPosition(&hand, this, RIGHT_HAND);
			SFX_Stop(this->mChargeSound);
			SFX_PlayPos(0x82A6, &this->mPos, 0);
			new CSm2ElectroWave(this->mNode, &hand, &this->mAngles);
			this->mDelay = 0;
			this->NextStep();
			break;
		}
		case 2:
			if (this->mDelay++ < 5)
				break;
			this->RunAnim(4, 0x14, -1);
			this->NextStep();
			break;
		case 3:
			if (!this->mAnimFinished)
				break;
			this->RunAnim(5, 0, -1);
			this->NextStep();
			break;
		case 4:
			if (!this->mAnimFinished)
				break;
			if (!this->mPoweredUp
				&& this->mHealth < Utils_GetValueFromDifficultyLevel(250, 300, 400, 550))
				this->SetState(STATE_POWER_UP);
			else if (Rnd(100) < 20)
				this->SetState(STATE_SPIN);
			else
				this->SetState(Rnd(100) <= 70 ? STATE_CHOOSE : STATE_BOLT_FAR);
			break;
	}
}

// @Ok
// 0x8048275C. Takes the platform the player is closest to (by height), holds
// it with an arc and swings it round.
void CSm2Electro::ThrowPlatform(void)
{
	static const i32 radii[3] = { 160, 400, 360 };

	CPlayer* player = G_MECHLIST_PLAYER;
	i32 i;
	switch (this->dumbAssPad)
	{
		case 0:
		{
			if (this->GoUpFirst())
				break;
			// the platforms of the level are gone: nothing to throw
			if (!this->mPlatforms[2])
			{
				this->SetState(STATE_SIGNAL);
				break;
			}
			if (!this->mFirstPlatform && !Sm2_IsVoicePlaying())
			{
				i32 voice = Rnd(11);
				if (voice < 8)
					Sm2_Say(35, voice % 3 + 3, &this->mPos);
			}
			i32 best = 0x7D0000;
			this->mPlatform = 2;
			for (i = 0; i < 3; i++)
			{
				i32 dist = my_abs(this->mPlatforms[i]->mPos.vy - player->mPos.vy);
				if (dist < best)
				{
					best = dist;
					this->mPlatform = i;
				}
			}
			CVector* goal = &this->mPlatforms[this->mPlatform]->mPos;
			new CAIProc_LookAt(this, 0, goal, 0, 0x50, 0x10);
			CSVector aim;
			aim.vx = 0;
			aim.vy = 0;
			aim.vz = 0;
			Utils_CalcAim(&aim, &this->mPos, goal);
			this->RunAnim(my_abs(aim.vy - 0x960) < my_abs(aim.vy - 0xE74) ? 0x15 : 0x12, 0, -1);
			this->mBallSound = SFX_PlayPos(0x8254, &this->mPos, 0);
			this->NextStep();
			break;
		}
		case 1:
			if (!this->mAnimFinished)
				break;
			this->Neutralize();
			if (this->mFirstPlatform)
			{
				this->mFirstPlatform = 0;
				Redbook_XAPlayPos(25, 5, &player->mPos, 200);
			}
			this->RunAnim(this->mAnim == 0x15 ? 0x16 : 0x13, 0, -1);
			this->mArcs[0] = Sm2_NewArc(255, 255, 137, 25, 350, 0x40, 0x40, 100, 100, 100, 100, 0);
			this->mBall = new CSm2ElectroBall(this->mNode,
					&this->mPlatforms[this->mPlatform]->mPos, radii[this->mPlatform]);
			if (my_abs(this->mAngles.vy - 0x960) < my_abs(this->mAngles.vy - 0xE74))
			{
				this->mTurnGoal = 0xE74;
				this->mAngVel.vy = -30;
				this->mAngAcc.vy = -1;
			}
			else
			{
				this->mTurnGoal = 0x960;
				this->mAngVel.vy = 30;
				this->mAngAcc.vy = 1;
			}
			this->NextStep();
			break;
		case 2:
			if (my_abs(this->mAngles.vy - this->mTurnGoal) >= 0x24)
			{
				this->MovePlatform();
				break;
			}
			this->mAngVel.vy = 0;
			this->mAngAcc.vy = 0;
			if (!this->mAnimFinished)
				break;
			Sm2_EndArc(&this->mArcs[0]);
			if (this->mBall)
				this->mBall->Die();
			this->mBall = 0;
			this->RunAnim(this->mAnim == 0x16 ? 0x17 : 0x14, 0, -1);
			this->NextStep();
			break;
		case 3:
			if (!this->mAnimFinished)
				break;
			SFX_Stop(this->mBallSound);
			this->mBallSound = 0;
			this->SetState(STATE_CHOOSE);
			break;
	}
}

// @Ok
// The step of 0x8048275C while Electro turns: the platform moves along the
// wall he looks at.
void CSm2Electro::MovePlatform(void)
{
	static const i32 radii[3] = { 160, 400, 360 };
	static const i32 wallSpace[3] = { 115, 325, 300 };

	CPlayer* player = G_MECHLIST_PLAYER;
	CPlatform* platform = this->mPlatforms[this->mPlatform];
	if (my_abs(this->mAngVel.vy) < 45)
		this->mAngVel.vy += this->mAngAcc.vy;
	if (this->mAngles.vy >= 0x1000)
		this->mAngles.vy -= 0x1000;
	else if (this->mAngles.vy < 0)
		this->mAngles.vy += 0x1000;

	CVector farSide;
	Utils_GetVecFromMagDir(&farSide, 3000, &this->mAngles);
	farSide += this->mPos;
	farSide.vy = platform->mPos.vy;
	CVector nearSide;
	Utils_GetVecFromMagDir(&nearSide, 1500, &this->mAngles);
	nearSide += this->mPos;
	nearSide.vy = platform->mPos.vy;
	Utils_LineOfSight(&nearSide, &farSide, &farSide, 0);
	CVector back = (nearSide - farSide) >> 12;
	VectorNormal(reinterpret_cast<VECTOR*>(&back), reinterpret_cast<VECTOR*>(&back));
	farSide += back * wallSpace[this->mPlatform];
	platform->MoveTo(&farSide);

	CVector hand;
	Sm2_HookPosition(&hand, this, this->mAnim == 0x16 ? RIGHT_HAND : LEFT_HAND);
	if (this->mArcs[0])
		this->mArcs[0]->SetEndPoints(&hand, &farSide);
	if (this->mBall)
		this->mBall->mPos = platform->mPos;

	if (Utils_CrapDist(platform->mPos, player->mPos) < static_cast<u32>(radii[this->mPlatform])
		&& !Sm2_IsPlayerKnockedBack())
	{
		Sm2_ThrowPlayerBack(&platform->mPos, 0);
		Sm2_HitPlayerFrom(&platform->mPos, 0xE, 0x1E, 25);
		Sm2_Say(35, 14, &this->mPos);
	}
	if (this->mAnimFinished)
		this->RunAnim(this->mAnim, 0, -1);
}

// @Ok
// 0x80482FAC
void CSm2Electro::PowerUp(void)
{
	i32 i;
	switch (this->dumbAssPad)
	{
		case 0:
			if (this->GoDownFirst())
				break;
			Trig_SendPulseToNode(this->mPulseNode);
			this->Neutralize();
			this->RunAnim(6, 0, -1);
			this->NextStep();
			break;
		case 1:
			if (!this->mAnimFinished)
				break;
			SFX_PlayPos(0x824F, &this->mPos, 0);
			this->RunAnim(7, 0, -1);
			this->NextStep();
			break;
		case 2:
		{
			if (this->mFrame < 8)
				break;
			G_CAMERA_LIST->Shake(this->mPos, CAMERASHAKE_BIG);
			this->mArcs[0] = Sm2_NewArc(255, 255, 137, 15, 250, 0x80, 0xC0, 440, 110, 800, 147, 0);
			this->mArcs[1] = Sm2_NewArc(161, 192, 255, 15, 250, 0x80, 0xC0, 440, 110, 800, 147, 0);
			this->mArcs[2] = Sm2_NewArc(255, 234, 255, 15, 250, 0x80, 0xC0, 440, 110, 800, 147, 0);
			CVector from = this->mPos;
			from.vy -= 0x64000;
			for (i = 0; i < 3; i++)
				this->mArcs[i]->SetEndPoints(&from, &this->mBeamFrom[Rnd(8)]);
			this->NextStep();
			break;
		}
		case 3:
			if (this->mFrame < 0x1F)
				break;
			for (i = 0; i < 3; i++)
				Sm2_EndArc(&this->mArcs[i]);
			this->NextStep();
			break;
		case 4:
			if (!this->mAnimFinished)
				break;
			this->mPoweredUp = 1;
			this->SetState(STATE_TAUNT);
			break;
	}
}

// @Ok
// 0x8048334C. The level makes the strikes (type 424).
void CSm2Electro::Signal(void)
{
	if (this->dumbAssPad == 0)
	{
		if (this->GoUpFirst())
			return;
		if (!Sm2_IsVoicePlaying())
		{
			i32 voice = Rnd(11);
			if (voice < 3)
				Sm2_Say(35, 7, &this->mPos);
			else if (voice >= 8)
				Sm2_Say(36, 4, &this->mPos);
		}
		this->WatchPlayer(0x50);
		this->RunAnim(0xE, 0, -1);
		this->NextStep();
		return;
	}
	if (!this->mAnimFinished)
		return;
	switch (this->dumbAssPad)
	{
		case 1:
			SFX_PlayPos(0x8251, &this->mPos, 0);
			this->Neutralize();
			this->Baddy_SendSignal();
			this->RunAnim(0xF, 0, -1);
			this->NextStep();
			break;
		case 2:
			this->RunAnim(0x10, 0, -1);
			this->NextStep();
			break;
		case 3:
			this->SetState(STATE_CHOOSE);
			break;
	}
}

// @Ok
// The electric hit most attacks end with. Returns 1 when the player was in
// the line.
i32 CSm2Electro::HitsPlayer(const CVector* end, i32 damage)
{
	if (Sm2_IsPlayerKnockedBack())
		return 0;
	CVector from = this->mPos;
	CVector to = *end;
	CVector at;
	if (!M3dColij_LineToSphere(&from, &to, &at, G_MECHLIST_PLAYER, 0, 0x1000))
		return 0;
	Sm2_HitPlayerFrom(&this->mPos, 6, 0x15, damage);
	G_MECHLIST_PLAYER->KnockSpideyFromCrawlPosition();
	return 1;
}

// @Ok
// 0x804834E8. Turns three times with a beam to each side.
void CSm2Electro::Spin(void)
{
	i32 i;
	switch (this->dumbAssPad)
	{
		case 0:
			if (this->GoUpFirst())
				break;
			this->RunAnim(0x11, 0, -1);
			this->NextStep();
			break;
		case 1:
			if (!this->mAnimFinished)
				break;
			if (!Sm2_IsVoicePlaying())
			{
				i32 voice = Rnd(11);
				if (voice < 4)
					Sm2_Say(35, 7, &this->mPos);
				else if (voice >= 7)
					Sm2_Say(36, 4, &this->mPos);
			}
			SFX_PlayPos(0x8250, &this->mPos, 0);
			G_CAMERA_LIST->Shake(this->mPos, CAMERASHAKE_MEDIUM);
			this->RunAnim(0xF, 0, -1);
			this->mArcs[0] = Sm2_NewArc(161, 192, 255, 15, 250, 0x40, 0x60, 440, 110, 600, 247, 0);
			this->mArcs[1] = Sm2_NewArc(255, 234, 255, 15, 250, 0x40, 0x60, 440, 110, 800, 147, 0);
			this->mArcs[2] = Sm2_NewArc(255, 234, 255, 15, 250, 100, 100, 440, 110, 400, 207, 1);
			this->mArcs[3] = Sm2_NewArc(161, 192, 255, 15, 250, 100, 100, 440, 110, 600, 347, 1);
			this->mSpins = 3;
			this->mAngVel.vy = 0x10E;
			this->NextStep();
			break;
		case 2:
			if (!this->mAnimFinished)
			{
				for (i = 0; i < 2; i++)
				{
					CSVector side = this->mAngles;
					side.vx = 0;
					side.vy += i ? -0x400 : 0x400;
					Utils_GetVecFromMagDir(&this->field_240, 2400, &side);
					this->field_240 += this->mPos;
					CVector hand;
					Sm2_HookPosition(&hand, this, i ? LEFT_HAND : RIGHT_HAND);
					// one beam goes up while the other one goes down
					this->field_240.vy = i ? this->mFrame * 0x56F4D - 0x7D0000 : this->mFrame * -0x56F4D;
					if (this->mArcs[i])
						this->mArcs[i]->SetEndPoints(&hand, &this->field_240);
					if (this->mArcs[i + 2])
						this->mArcs[i + 2]->SetEndPoints(&hand, &this->field_240);
					this->HitsPlayer(&this->field_240, 30);
				}
				break;
			}
			if (--this->mSpins > 0)
			{
				G_CAMERA_LIST->Shake(this->field_240, CAMERASHAKE_SMALL);
				this->RunAnim(0xF, 0, -1);
				break;
			}
			for (i = 0; i < 4; i++)
				Sm2_EndArc(&this->mArcs[i]);
			this->RunAnim(0x10, 0, -1);
			this->mAngVel.vy = 0;
			this->NextStep();
			break;
		case 3:
			if (this->mAnimFinished)
				this->SetState(STATE_CHOOSE);
			break;
	}
}

// @Ok
void CSm2Electro::SayBeforeBolt(void)
{
	if (Sm2_IsVoicePlaying())
		return;
	switch (Rnd(11))
	{
		case 1: Sm2_Say(37, 15, &this->mPos); break;
		case 2: Sm2_Say(35, 0, &this->mPos); break;
		case 3: Sm2_Say(35, 6, &this->mPos); break;
		case 4: Sm2_Say(35, 9, &this->mPos); break;
		case 5: Sm2_Say(36, 3, &this->mPos); break;
	}
}

// @Ok
// Near the player, not exactly at him (0x80483B9C).
static void aimNearPlayer(CVector* goal)
{
	const CVector* pos = &G_MECHLIST_PLAYER->mPos;
	goal->vx = pos->vx - (Rnd(400) - 200) * 0x1000;
	goal->vy = pos->vy - (Rnd(300) - 150) * 0x1000;
	goal->vz = pos->vz - (Rnd(400) - 200) * 0x1000;
}

// @Ok
// The player hangs on a web or a wall when the bolt gets him.
static i32 isPlayerClimbing(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	return player->field_AD4 && (player->field_8E8 || player->field_8E9);
}

// @Ok
// 0x80483B9C. A bolt from both hands.
void CSm2Electro::Bolt(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			if (this->GoDownFirst())
				break;
			this->SayBeforeBolt();
			this->WatchPlayer(0x50);
			this->RunAnim(this->field_31C.bothFlags == STATE_BOLT_FAR ? 0xC : 0xD, 0, -1);
			this->NextStep();
			break;
		case 1:
		{
			if (this->mFrame < 0x3E)
				break;
			SFX_PlayPos(0x824F, &this->mPos, 0);
			this->Neutralize();
			this->mArcs[0] = Sm2_NewArc(161, 192, 255, 15, 250, 0x40, 0x60, 440, 110, 600, 247, 0);
			this->mArcs[1] = Sm2_NewArc(255, 234, 255, 15, 250, 0x40, 0x60, 440, 110, 800, 147, 0);
			aimNearPlayer(&this->field_240);
			CVector hand;
			Sm2_HookPosition(&hand, this, RIGHT_HAND);
			this->mArcs[0]->SetEndPoints(&hand, &this->field_240);
			Sm2_HookPosition(&hand, this, LEFT_HAND);
			this->mArcs[1]->SetEndPoints(&hand, &this->field_240);
			this->NextStep();
			break;
		}
		case 2:
			if (this->mFrame < 0x4A)
			{
				i32 climbing = isPlayerClimbing();
				if (this->HitsPlayer(&this->field_240, 20) && climbing && Rnd(100) < 50)
					Sm2_Say(35, 8, &this->mPos);
				break;
			}
			Sm2_EndArc(&this->mArcs[0]);
			Sm2_EndArc(&this->mArcs[1]);
			this->NextStep();
			break;
		case 3:
			if (this->mAnimFinished)
				this->SetState(STATE_CHOOSE);
			break;
	}
}

// @Ok
// 0x80484074. A bolt from one hand.
void CSm2Electro::HandBolt(void)
{
	i32 left = this->field_31C.bothFlags == STATE_HAND_BOLT_FAR;
	switch (this->dumbAssPad)
	{
		case 0:
			if (this->GoDownFirst())
				break;
			this->SayBeforeBolt();
			this->WatchPlayer(0x50);
			this->RunAnim(left ? 8 : 10, 0, -1);
			this->NextStep();
			break;
		case 1:
			if (!this->mAnimFinished)
				break;
			SFX_PlayPos(0x824F, &this->mPos, 0);
			this->RunAnim(left ? 9 : 0xB, 0, -1);
			this->NextStep();
			break;
		case 2:
		{
			if (this->mFrame < 0xC)
				break;
			this->Neutralize();
			this->mArcs[0] = Sm2_NewArc(161, 192, 255, 15, 250, 0x40, 0x60, 440, 110, 800, 147, 0);
			aimNearPlayer(&this->field_240);
			CVector hand;
			Sm2_HookPosition(&hand, this, left ? LEFT_HAND : RIGHT_HAND);
			this->mArcs[0]->SetEndPoints(&hand, &this->field_240);
			this->NextStep();
			break;
		}
		case 3:
			if (this->mFrame > 0x1B)
			{
				Sm2_EndArc(&this->mArcs[0]);
				this->NextStep();
			}
			else
			{
				i32 climbing = isPlayerClimbing();
				if (this->HitsPlayer(&this->field_240, 10) && climbing)
					Sm2_Say(35, 8, &this->mPos);
			}
			break;
		case 4:
			if (this->mAnimFinished)
				this->SetState(STATE_CHOOSE);
			break;
	}
}

// @Ok
// 0x804844E0
void CSm2Electro::Rise(void)
{
	static const i32 hands[2] = { RIGHT_HAND, LEFT_HAND };

	i32 i;
	switch (this->dumbAssPad)
	{
		case 0:
			this->RunAnim(1, 0, -1);
			this->NextStep();
			break;
		case 1:
			if (this->mFrame < 9)
				break;
			SFX_PlayPos(0x8255, &this->mPos, 0);
			this->mLiftEnd = FLOOR_Y;
			for (i = 0; i < 2; i++)
				this->mLiftArcs[i] = Sm2_NewArc(255, 255, 137, 5, 150, 0x30, 0x30, 440, 110, 800, 147, 1);
			this->NextStep();
			break;
		case 2:
			this->mHeight += 0x12000;
			if (this->mHeight > HOVER_HEIGHT)
			{
				Sm2_EndArc(&this->mLiftArcs[0]);
				Sm2_EndArc(&this->mLiftArcs[1]);
				this->mHeight = HOVER_HEIGHT;
				this->mInAir = 1;
				this->SetState(this->mNextState);
				break;
			}
			if (this->mAnimFinished)
				this->mLiftEnd -= 0x36000;
			for (i = 0; i < 2; i++)
			{
				CVector hand;
				Sm2_HookPosition(&hand, this, hands[i]);
				this->field_240 = hand;
				this->field_240.vy = this->mLiftEnd;
				if (this->mLiftArcs[i])
					this->mLiftArcs[i]->SetEndPoints(&hand, &this->field_240);
			}
			break;
	}
}

// @Ok
// 0x80484764
void CSm2Electro::Land(void)
{
	if (this->dumbAssPad == 0)
	{
		this->RunAnim(3, 0, 0);
		this->mHeight -= 0x17000;
		if (this->mHeight < 0x3C000)
		{
			this->RunAnim(3, 1, -1);
			this->NextStep();
		}
	}
	else if (!this->mAnimFinished)
	{
		if (this->mFrame < 8)
			this->mHeight -= 0x17000;
		if (this->mHeight < 0)
			this->mHeight = 0;
	}
	else
	{
		SFX_PlayPos(0x8256, &this->mPos, 0);
		this->mHeight = 0;
		this->mInAir = 0;
		this->SetState(this->mNextState);
	}
}

// @Ok
// 0x80484864
void CSm2Electro::ShotDown(void)
{
	if (this->dumbAssPad == 0)
	{
		this->AimAtPlayer();
		this->RunAnim(0x19, 0, -1);
		this->NextStep();
	}
	else if (!this->mAnimFinished)
	{
		if (this->mFrame >= 12 && this->mFrame < 26)
			this->mHeight -= 0x35000;
		if (this->mHeight < 0)
			this->mHeight = 0;
	}
	else
	{
		this->mHeight = 0;
		this->mInAir = 0;
		this->SetState(this->mPlayerDist < 600 ? STATE_WAVE : STATE_CHOOSE);
	}
}

// @Ok
// 0x8048495C
void CSm2Electro::Taunt(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			if (this->GoDownFirst())
				break;
			this->WatchPlayer(0x1E);
			this->RunAnim(0x18, 0, -1);
			this->NextStep();
			break;
		case 1:
		{
			if (this->mFrame < 0x15)
				break;
			i32 group = G_REDBOOK_XA_RELATED_ONE;
			if (!Sm2_IsVoicePlaying() || group < 35 || group > 37)
				SFX_PlayPos(0x8252, &this->mPos, 0);
			this->mTauntRing = new CSm2TauntRing(this->mNode, &this->mPos, &this->mAngles);
			this->NextStep();
			break;
		}
		case 2:
			if (this->mFrame < 0x32)
			{
				CVector at = this->mPos;
				at.vx += (Rnd(200) - 100) * 0x1000;
				at.vy += (Rnd(80) - 200) * 0x1000;
				at.vz += (Rnd(200) - 100) * 0x1000;
				new CGlowFlash(&at, 5, 255, 255, 255, 0, 0x80, 100, 0,
						1, 0x28, 0, 1, 0x14, 0x18, 0x10, 0x14, 10, 5);
				break;
			}
			if (this->mTauntRing)
				this->mTauntRing->Die();
			this->mTauntRing = 0;
			this->NextStep();
			break;
		case 3:
			if (!this->mAnimFinished)
				break;
			this->Neutralize();
			this->SetState(STATE_CHOOSE);
			break;
	}
}

// @Ok
// 0x80484C34 and 0x80484D10
void CSm2Electro::Dying(i32 inAir)
{
	if (this->dumbAssPad == 0)
	{
		this->Neutralize();
		this->mCBodyFlags &= ~0x10;
		this->AimAtPlayer();
		SFX_PlayPos(0x8253, &this->mPos, 0);
		this->RunAnim(inAir ? 0x1B : 0x1A, 0, -1);
		this->NextStep();
	}
	else if (!this->mAnimFinished)
	{
		if (inAir && this->mFrame > 10)
			this->mHeight -= 0x14000;
		if (this->mHeight < 0)
			this->mHeight = 0;
	}
	else
	{
		this->mHeight = 0;
		this->Die(0);
		this->SetState(STATE_CHOOSE);
	}
}

// @Ok
// 0x804800A4
CBody* Sm2_CreateElectro(i16* pData, i32 node)
{
	return new CSm2Electro(pData, node);
}

// @Ok
// 0x80480120
void Sm2_CreateElectroStrike(i32 node)
{
	if (gElectro && G_MECHLIST_PLAYER)
		new CSm2ElectroStrike(node);
}
