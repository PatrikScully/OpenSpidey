#include "sm2_plane.h"
#include "sm2_boss.h"
#include "sm2_objects.h"

#include <cstring>

#include "../src/ai.h"
#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/camera.h"
#include "../src/exp.h"
#include "../src/m3dcolij.h"
#include "../src/m3dzone.h"
#include "../src/manipob.h"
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
#include "../src/spool.h"
#include "../src/trig.h"
#include "../src/utils.h"

const i32 TYPE_PLANE = 0x14D;
const i32 TYPE_BREAKABLE = 401;
const i32 TYPE_PLATFORM = 402;
const i32 HIT_DAMAGE = 150;
const u32 WEBS_FOR_A_HIT = 16;

// @Bogus
static i32 engineHealth(void)
{
	return Utils_GetValueFromDifficultyLevel(2, 3, 3, 4);
}

// @Bogus
static i32 planeHealth(void)
{
	return Utils_GetValueFromDifficultyLevel(790, 790, 630, 470);
}

// @Bogus
static i32 hasRudder(void)
{
	return Utils_GetValueFromDifficultyLevel(0, 0, 1, 1);
}

// @Bogus
static i32 health(const CBody* body)
{
	return static_cast<i16>(body->mHealth);
}

// @Ok
// The models are bigger than their data says once they are put together, so
// they would vanish at the edge of the screen. The code widens the bounds.
static void widenBounds(const CItem* item, i32 radius, i32 xz, i32 y)
{
	SModel* model = PSXRegion[item->mRegion].ppModels[0];
	model->Radius = radius;
	model->Box.vx = static_cast<i32>((static_cast<u32>(-xz) << 16) | xz);
	model->Box.vy = static_cast<i32>((static_cast<u32>(-y) << 16) | y);
	model->Box.vz = model->Box.vx;
}

// @Ok
// Smoke that goes up from a damaged place, and sometimes sparks.
static void burn(const CVector* pos, const CSVector* angles, i32 sparks)
{
	CVector vel;
	vel.vx = 0;
	vel.vy = -0x7530;
	vel.vz = 0;
	Sm2_MakeMovingSmoke(pos, &vel, 0xFFFFFF);
	if (!sparks)
		return;
	Bit_SetSparkTrajectory(angles);
	CSVector cone;
	cone.vx = 0x200;
	cone.vy = 0x1000;
	cone.vz = 0;
	Bit_SetSparkTrajectoryCone(&cone);
	Bit_SetSparkSize(3);
	Bit_SetSparkRGB(0xFF, 0x5A, 0x5A);
	Bit_SetSparkFadeRGB(2, 2, 2);
	CVector from = *pos;
	G_TOTALBITUSAGE = 0;
	for (i32 i = 0; i < 10; i++)
		new CSpark(from, 0x20, 0x2000, 0x20);
	G_TOTALBITUSAGE = 1;
}

// What the engines and the tail share.
class CPlanePart : public CBaddy
{
	public:
		CPlanePart(const char* model, i16* pData, i32 node, i32 partHealth);
		virtual ~CPlanePart(void);

		void ClearWeb(void);
		void FinishAI(void);

		i32 mWebs;

	private:
		SLight mLight;
};

class CPlaneEngine : public CPlanePart
{
	public:
		CPlaneEngine(const char* model, i16* pData, i32 node);
		virtual ~CPlaneEngine(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo*);
		void Damage(void);

	private:
		void Sound(void);

		u32 mSound;
		i32 mSoundHealth;
		i32 mDamaged;
		CVector mLastPos;
		CVector mLastPlayerPos;
};

enum ERudder
{
	RUDDER_BACK = 0,
	RUDDER_LEFT = 1,
	RUDDER_RIGHT = 2,
	RUDDER_JAMMED = 3
};

class CPlaneTail : public CPlanePart
{
	public:
		CPlaneTail(i16* pData, i32 node);
		virtual ~CPlaneTail(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo*);
		i32 Turn(void);
		void Steer(i32 rudder);

	private:
		i32 mRudder;
};

class CPlaneShadow : public CSuper
{
	public:
		CPlaneShadow(i32 node, const CVector* pos);
		virtual ~CPlaneShadow(void);
		virtual void AI(void);
};

enum
{
	WING_LEFT, WING_RIGHT, INNER_LEFT, INNER_RIGHT, NOSE, ENGINE_LEFT, ENGINE_RIGHT,
	NUM_FEELERS
};

class CPlane : public CBaddy
{
	public:
		CPlane(i16* pData, i32 node);
		virtual ~CPlane(void);
		virtual void AI(void);

		CPlaneEngine* mEngines[2];
		CPlaneTail* mTail;

	private:
		void Place(CBaddy* part, i32 hook);
		void Steer(void);
		void Collide(void);
		void TouchPlayer(void);
		void BumpInto(CBody* body);
		i32 Feel(const CVector& from, const CVector& to);
		void HitWing(i32 side, const CVector* pos);
		void Crash(void);
		void Burning(void);
		void TakeCamera(i32 ticks);
		void RepairAfterBump(const CVector* pos);
		i32 EnginesRunning(void);

		SLight mLight;
		CVector mFeelers[NUM_FEELERS];
		CPlaneShadow* mFloorShadow;
		i32 mHurtTimer;
		i32 mCountdown;
		i32 mWingHit[2];
		i32 mSparks[2];
		i32 mCrashed;
};

// @Ok
// 0x800A596C
static void planeLight(SLight* light)
{
	static const i16 direction[3][3] = { { 2000, 1200, -2500 }, { -2000, -2000, -2000 }, { 0, 0, 3000 } };
	static const i16 colour[3][3] = { { 2500, 3200, 2400 }, { 1500, 3200, 2400 }, { 2500, 3200, 2400 } };
	memset(light, 0, sizeof(SLight));
	memcpy(light->LightMatrix, direction, sizeof(direction));
	memcpy(light->ColorMatrix, colour, sizeof(colour));
	light->BackColor[0] = 2200;
	light->BackColor[1] = 2200;
	light->BackColor[2] = 3500;
}

// ---------------------------------------------------------------------------

// @Ok
CPlanePart::CPlanePart(const char* model, i16* pData, i32 node, i32 partHealth)
{
	i16* script = this->SquirtAngles(this->SquirtPos(pData));
	this->InitItem(model);
	this->mFlags |= 0x480;
	planeLight(&this->mLight);
	this->mpLight = &this->mLight;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->field_21E = 200;
	this->mRMinor = 300;
	this->field_216 = 0x20;
	this->mType = TYPE_PLANE;
	this->field_1F4 = node;
	this->mNode = static_cast<u16>(node);
	this->field_230 = 0;
	this->mPushVal = 0x40;
	this->field_2A8 |= 0x2004001;
	this->mHealth = static_cast<i16>(partHealth);
	this->mWebs = 0;
	this->ParseScript(reinterpret_cast<u16*>(script));
}

// @Ok
CPlanePart::~CPlanePart(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
}

// @Ok
// 0x80520FEC
void CPlanePart::ClearWeb(void)
{
	Sm2_BurstWeb(&this->field_104);
	this->mWebs = 0;
}

// @Ok
void CPlanePart::FinishAI(void)
{
	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}
	this->DoPhysics(0);
	M3d_BuildTransform(this);
}

// @Ok
// 0x80520260
CPlaneEngine::CPlaneEngine(const char* model, i16* pData, i32 node)
	: CPlanePart(model, pData, node, engineHealth())
{
	this->mSound = 0;
	this->mSoundHealth = 0;
	this->mDamaged = 0;
	this->mLastPos = this->mPos;
	this->mLastPlayerPos = this->mPos;
}

// @Ok
// 0x8052038C
CPlaneEngine::~CPlaneEngine(void)
{
	if (this->mSound)
		SFX_Stop(this->mSound);
}

// @Ok
// 0x805208A4
void CPlaneEngine::Damage(void)
{
	this->ClearWeb();
	this->mDamaged = 1;
}

// @Ok
// 0x80520820. The web ball and the web dome tear the web off again.
i32 CPlaneEngine::Hit(SHitInfo* info)
{
	i32 kind = Sm2_BossHitKind(info);
	if (kind != SM2_HIT_WEB && kind != SM2_HIT_DOME)
		return 0;
	this->Damage();
	new CGrenadeExplosion(&this->mPos);
	SFX_PlayPos(0x8220, &this->mPos, 0);
	this->mHealth = static_cast<i16>(engineHealth());
	return 0;
}

// @Ok
// The sound gets deeper with the engine, and changes when the player gets
// closer.
void CPlaneEngine::Sound(void)
{
	i32 now = health(this);
	if (this->mSoundHealth == now)
	{
		if (this->mSound)
			SFX_ModifyPos(this->mSound, &this->mPos,
					static_cast<i32>(Utils_CrapDist(this->mLastPos, this->mLastPlayerPos)
						- Utils_CrapDist(this->mPos, G_MECHLIST_PLAYER->mPos)));
		return;
	}
	if (this->mSound)
		SFX_Stop(this->mSound);
	this->mSound = 0;
	this->mSoundHealth = now;
	if (now > 0)
		this->mSound = SFX_PlayPos(now == 1 ? 0x821E : now == 2 ? 0x821D : 0x821C, &this->mPos, 0);
}

// @Ok
// 0x80520404
void CPlaneEngine::AI(void)
{
	if (!G_MECHLIST_PLAYER)
		return;
	this->SetHeight(0, 100, 600);
	if (Utils_GetValueFromDifficultyLevel(1, 0, 0, 0))
		this->mCBodyFlags &= ~0x10;
	else
		this->mCBodyFlags |= 0x10;
	this->Sound();
	this->mLastPos = this->mPos;
	this->mLastPlayerPos = G_MECHLIST_PLAYER->mPos;
	if (this->mDamaged)
		burn(&this->mPos, &this->mAngles, Rnd(0x28) < 2);

	if (this->mAnimFinished)
	{
		i32 now = health(this);
		if (now >= 3)
			this->RunAnim(1, 0, -1);
		else if (now > 0)
			this->RunAnim(now == 2 ? 2 : 3, 0, -1);
		else
			this->RunAnim(this->mAnim, this->mFrame, this->mFrame);
		this->mAnimSpeed = 0xAAAA;
	}

	if (this->pMessage)
	{
		for (CMessage* m = this->pMessage; m; m = m->mNext)
		{
			m->field_10 |= 1;
			if (m->field_14 != 5 || !this->field_104.pWhatever
					|| !Mem_RecoverPointer(&this->field_104))
				continue;
			if (static_cast<u32>(++this->mWebs) < WEBS_FOR_A_HIT)
				continue;
			this->mWebs = 0;
			if (health(this) > 0)
				this->mHealth--;
		}
		this->CleanUpMessages(0, 0);
	}
	this->FinishAI();
}

// ---------------------------------------------------------------------------

// @Ok
// 0x80520A50
CPlaneTail::CPlaneTail(i16* pData, i32 node)
	: CPlanePart("tail01", pData, node, 1)
{
	this->mRudder = RUDDER_BACK;
	widenBounds(this, 0x200000, 400, 400);
}

// @Ok
CPlaneTail::~CPlaneTail(void)
{
}

// @Ok
// 0x80520FCC
void CPlaneTail::Steer(i32 rudder)
{
	this->mRudder = health(this) < 1 ? RUDDER_JAMMED : rudder;
}

// @Ok
// 0x80520F98: how far the rudder is turned.
i32 CPlaneTail::Turn(void)
{
	if (!this->mNumFrames)
		return 0;
	i32 turn = this->mFrame * 3 / static_cast<i32>(this->mNumFrames);
	return this->mAnim == 4 ? -turn : turn;
}

// @Ok
// 0x80520F30
i32 CPlaneTail::Hit(SHitInfo* info)
{
	i32 kind = Sm2_BossHitKind(info);
	if (kind != SM2_HIT_WEB && kind != SM2_HIT_DOME)
		return 0;
	this->ClearWeb();
	this->mHealth = 1;
	this->Steer(RUDDER_BACK);
	return 0;
}

// @Ok
// 0x80520C04
void CPlaneTail::AI(void)
{
	this->SetHeight(0, 100, 600);
	if (hasRudder() && health(this) > 0)
		this->mCBodyFlags |= 0x10;
	else
		this->mCBodyFlags &= ~0x10;
	if (health(this) < 1)
		this->Steer(RUDDER_JAMMED);

	i32 frame = this->mFrame;
	if (this->mRudder == RUDDER_LEFT || this->mRudder == RUDDER_RIGHT)
	{
		i32 anim = this->mRudder == RUDDER_LEFT ? 4 : 5;
		if (this->mAnim == anim)
			this->RunAnim(anim, frame, -1);
		else if (this->mAnimFinished)
			this->RunAnim(anim, 0, -1);
		else
			this->RunAnim(this->mAnim, frame, 0);
	}
	else if (this->mRudder == RUDDER_BACK)
	{
		if (this->mAnimFinished)
		{
			if (frame < 1)
				this->RunAnim(5, 0, 0);
			else
				this->RunAnim(this->mAnim, frame, 0);
		}
	}
	else if (Utils_GetValueFromDifficultyLevel(1, 1, 1, 0))
		this->RunAnim(this->mAnim, frame, 0);
	else
		this->RunAnim(this->mAnim, frame, frame);

	if (this->pMessage)
	{
		for (CMessage* m = this->pMessage; m; m = m->mNext)
		{
			m->field_10 |= 1;
			if (m->field_14 != 5)
				continue;
			i32 amount = Sm2_WebAmount(this);
			if (amount - this->mWebs <= 3)
				continue;
			if (health(this) > 0)
				this->mHealth--;
			this->mWebs = amount;
		}
		this->CleanUpMessages(0, 0);
	}
	this->FinishAI();
}

// ---------------------------------------------------------------------------

// @Ok
// 0x80521054
CPlaneShadow::CPlaneShadow(i32 node, const CVector* pos)
{
	this->InitItem("plnshadw");
	this->AttachTo(&MiscList);
	this->mNode = static_cast<u16>(node);
	this->mRMinor = 5;
	this->mPos = *pos;
	this->mCBodyFlags &= ~0x10;
	Spool_MaskFaceFlags(this->mRegion, 0x340, 0xFFFFFF7F);
	widenBounds(this, 0x400000, 0x3AC, 100);
}

// @Ok
CPlaneShadow::~CPlaneShadow(void)
{
	this->DeleteFrom(&MiscList);
}

// @Ok
// 0x805211A4
void CPlaneShadow::AI(void)
{
	M3d_BuildTransform(this);
}

// ---------------------------------------------------------------------------

// the hooks of the wing tips, the wings, the nose and the engines
static const i32 gFeelerHooks[NUM_FEELERS] = { 9, 7, 10, 8, 3, 0, 2 };

// @Ok
// 0x8052121C
CPlane::CPlane(i16* pData, i32 node)
{
	i16* script = this->SquirtAngles(this->SquirtPos(pData));
	this->InitItem("plane01");
	this->mFlags |= 0x480;
	planeLight(&this->mLight);
	this->mpLight = &this->mLight;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->field_21E = 200;
	this->mRMinor = 0x348;
	this->field_216 = 0x20;
	this->mType = TYPE_PLANE;
	this->field_1F4 = node;
	this->mNode = static_cast<u16>(node);
	this->field_230 = 0;
	this->mPushVal = 0x40;
	this->field_2A8 |= 0x2000001;
	this->mHealth = static_cast<i16>(planeHealth());
	this->ParseScript(reinterpret_cast<u16*>(script));
	Panel_CreateHealthBar(this, TYPE_PLANE);

	for (i32 i = 0; i < NUM_FEELERS; i++)
		Sm2_HookPosition(&this->mFeelers[i], this, gFeelerHooks[i]);
	this->mHurtTimer = 0;
	this->mCountdown = 0x5A;
	for (i32 i = 0; i < 2; i++)
	{
		this->mWingHit[i] = 0;
		this->mSparks[i] = 0;
		this->mEngines[i] = 0;
	}
	this->mTail = 0;
	this->mCrashed = 0;
	this->mFloorShadow = new CPlaneShadow(node, &this->mPos);
	widenBounds(this, 0x400000, 0x3AC, 300);
}

// @Ok
// 0x80521428
CPlane::~CPlane(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	Panel_DestroyHealthBar();
	gBossRelated = 0;
}

// @Ok
// 0x80521C04
void CPlane::Place(CBaddy* part, i32 hook)
{
	Sm2_HookPosition(&part->mPos, this, hook);
	part->mAngles = this->mAngles;
}

// @Ok
i32 CPlane::EnginesRunning(void)
{
	return health(this->mEngines[0]) + health(this->mEngines[1]);
}

// @Ok
// 0x80521C54. A web on one engine turns the plane, webs on both stop it.
void CPlane::Steer(void)
{
	i32 fast = Utils_GetValueFromDifficultyLevel(6, 7, 8, 8);
	if (health(this) < 0x97)
		fast--;
	i32 speed = fast * this->EnginesRunning() / (engineHealth() * 2);

	// kid mode: the plane runs out of steam before the end of the runway
	const i32 kidEnd = 0x3458000;
	if (Utils_GetValueFromDifficultyLevel(1, 0, 0, 0) && this->mPos.vx > kidEnd)
	{
		speed = 6 - ((this->mPos.vx - kidEnd) >> 21);
		this->mEngines[0]->mHealth = 1;
		this->mEngines[1]->mHealth = 1;
	}
	if (speed < 1)
	{
		this->mEngines[0]->mHealth = 0;
		this->mEngines[1]->mHealth = 0;
		this->mTail->Steer(RUDDER_JAMMED);
		this->Neutralize();
		return;
	}
	i32 difference = health(this->mEngines[0]) - health(this->mEngines[1]);
	this->mTail->Steer(difference < 0 ? RUDDER_LEFT : difference > 0 ? RUDDER_RIGHT : RUDDER_BACK);
	i32 turn = difference * 4;
	if (hasRudder())
		turn += this->mTail->Turn();
	this->mAngles.vy = static_cast<i16>(this->mAngles.vy + turn);
	if (Utils_GetValueFromDifficultyLevel(0, 0, 0, 1) && health(this->mTail) > 0 && speed < fast)
		speed++;
	Utils_GetVecFromMagDir(&this->mVel, speed, &this->mAngles);
}

// @Ok
// The camera looks at the plane, and the player can only watch.
void CPlane::TakeCamera(i32 ticks)
{
	gBossRelated = reinterpret_cast<i32>(this);
	G_CAMERA_LIST->SetMode(CAMERAMODE_LOOSE);
	G_CAMERA_LIST->field_2A4 = 100;
	G_CAMERA_LIST->field_2A8 = 100;
	G_MECHLIST_PLAYER->SetIgnoreInputTimer(ticks);
	this->Neutralize();
}

// @Ok
void CPlane::Crash(void)
{
	this->mHealth = 0;
	this->mCrashed = 1;
	SFX_PlayPos(0x8221, &this->mPos, 0);
	G_CAMERA_LIST->Shake(this->mPos, CAMERASHAKE_BIG);
	Sm2_ShakePad(0xF);
}

// @Ok
// The crashed part of 0x80521498: smoke and explosions on all hooks.
void CPlane::Burning(void)
{
	this->mCountdown -= 3;
	if (this->mCountdown < 1)
		this->Baddy_SendSignal();
	for (i32 hook = 0; hook < 13; hook++)
	{
		CVector pos;
		Sm2_HookPosition(&pos, this, hook);
		if (Rnd(100) > 0x23)
		{
			CVector vel;
			vel.vx = 0;
			vel.vy = -0x11170;
			vel.vz = 0;
			Sm2_MakeMovingSmoke(&pos, &vel, 0xFFFFFF);
		}
		if (this->mCountdown > 0xF && Rnd(0x19) < 2)
		{
			SFX_PlayPos(0x8220, &pos, 0);
			new CGlowFlash(&pos, 5, 255, 255, 255, 1, 0x80, 100, 0, 1, 0x3C, 0, 1,
					100, 0x78, 0x50, 100, 10, 4);
			Sm2_ShakePad(2);
		}
	}
}

// @Ok
void CPlane::TouchPlayer(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->mPlayerDist >= static_cast<u32>(this->mRMinor + player->mRMinor))
		return;
	i32 state = player->field_E1C;
	if (state == 2 || state == 4 || state == 8 || state == 0x100 || state == 0x200 || state == 0x400)
		return;
	SHitInfo info;
	memset(&info, 0, sizeof(info));
	info.field_0 = 0xE;
	info.field_4 = 0x1F;
	info.field_8 = 10;
	info.field_C = player->mPos - this->mPos;
	player->Hit(&info);
	G_CAMERA_LIST->Shake(this->mPos, CAMERASHAKE_BIG);
	Sm2_ShakePad(0xF);
}

// @Ok
// 0x805224D8. In hard mode the shock of a bump frees one part from web.
void CPlane::RepairAfterBump(const CVector* pos)
{
	if (!Utils_GetValueFromDifficultyLevel(0, 0, 0, 1))
		return;
	i32 full = engineHealth();
	i32 slow[2];
	slow[0] = health(this->mEngines[0]) < full;
	slow[1] = health(this->mEngines[1]) < full;
	if (!slow[0] && !slow[1])
	{
		if (health(this->mTail) < 1)
			this->mTail->ClearWeb();
		return;
	}
	i32 side = slow[0] ? 0 : 1;
	if (slow[0] && slow[1] && Utils_CrapXZDist(this->mEngines[0]->mPos, *pos)
			>= Utils_CrapXZDist(this->mEngines[1]->mPos, *pos))
		side = 1;
	this->mEngines[side]->Damage();
	new CGrenadeExplosion(&this->mEngines[side]->mPos);
	SFX_PlayPos(0x821F, &this->mEngines[side]->mPos, 0);
}

// @Ok
void CPlane::BumpInto(CBody* body)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	i32 now = health(this);
	if (now >= 0x97 && now < 0x97 + 0x96)
		Redbook_XAPlayPos(0xB, 1, &player->mPos, 200);
	else if (this->mHurtTimer < 1)
		Redbook_XAPlayPos(10, Rnd(100) < 50 ? 0xE : 0xF, &player->mPos, 0xA0);

	CVector pos = body->mPos;
	if (body->mType == TYPE_BREAKABLE)
		static_cast<CManipOb*>(body)->Smash();
	else
	{
		SHitInfo info;
		memset(&info, 0, sizeof(info));
		info.field_0 = 6;
		info.field_4 = 0x1A;
		info.field_8 = 500;
		body->Hit(&info);
	}
	this->mHurtTimer = 100;
	this->mHealth = static_cast<i16>(now - HIT_DAMAGE);
	if (now - HIT_DAMAGE < 1)
		this->Crash();
	this->RepairAfterBump(&pos);
	Sm2_ShakePad(5);
}

// @Ok
// 0x80522410: did this part of the plane go through a wall since the last
// frame? Platforms stop where they are.
i32 CPlane::Feel(const CVector& from, const CVector& to)
{
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = from;
	line.EndCoords = to;
	M3dColij_InitLineInfo(&line);
	M3dZone_LineToItem(&line, 1);
	if (!line.pItem)
		return 0;
	for (CBody* p = G_ENVIRONMENTAL_OBJECT_LIST; p; p = static_cast<CBody*>(p->mNextItem))
		if (p == line.pItem && p->mType == TYPE_PLATFORM)
			static_cast<CPlatform*>(p)->MoveTo(&p->mPos);
	return 1;
}

// @Ok
// The PS1 code sets the flag of the left wing for both, so the right wing
// never smokes there.
void CPlane::HitWing(i32 side, const CVector* pos)
{
	this->mWingHit[side] = 1;
	this->mSparks[side] = 0;
	CVector at = *pos;
	SFX_PlayPos(0x8222, &at, 0);
	new CGrenadeExplosion(&at);
	G_CAMERA_LIST->Shake(at, CAMERASHAKE_SMALL);
	Sm2_ShakePad(6);
}

// @Ok
// 0x80521E70
void CPlane::Collide(void)
{
	this->TouchPlayer();
	CBody* next;
	for (CBody* p = G_ENVIRONMENTAL_OBJECT_LIST; p; p = next)
	{
		next = static_cast<CBody*>(p->mNextItem);
		if (p->IsDead() || p->mType == TYPE_PLATFORM)
			continue;
		if (Utils_CrapXZDist(this->mPos, p->mPos) < static_cast<u32>(this->mRMinor + p->mRMinor))
			this->BumpInto(p);
	}

	CVector now[NUM_FEELERS];
	for (i32 i = 0; i < ENGINE_LEFT; i++)
		Sm2_HookPosition(&now[i], this, gFeelerHooks[i]);
	now[ENGINE_LEFT] = this->mEngines[0]->mPos;
	now[ENGINE_RIGHT] = this->mEngines[1]->mPos;
	for (i32 i = INNER_LEFT; i < NUM_FEELERS; i++)
	{
		if (this->Feel(this->mFeelers[i], now[i]))
		{
			this->Crash();
			break;
		}
	}
	for (i32 side = 0; side < 2; side++)
		if (this->Feel(this->mFeelers[WING_LEFT + side], now[WING_LEFT + side]))
			this->HitWing(side, &now[WING_LEFT + side]);
	for (i32 i = 0; i < NUM_FEELERS; i++)
		this->mFeelers[i] = now[i];
}

// @Ok
// 0x80521498
void CPlane::AI(void)
{
	if (!G_MECHLIST_PLAYER || !G_CAMERA_LIST || !this->mTail)
		return;
	this->RunTimer(&this->mHurtTimer);
	Sm2_SetBossHurt(this->mHurtTimer);
	this->SetHeight(0, 100, 600);
	this->mCBodyFlags &= ~0x10;
	if (this->mAnimFinished)
		this->RunAnim(0, 0, -1);
	this->Place(this->mEngines[0], 0);
	this->Place(this->mEngines[1], 2);
	this->Place(this->mTail, 1);

	if (!this->mCrashed)
		this->Steer();
	else
	{
		if (G_CAMERA_LIST->mCameraMode != CAMERAMODE_LOOSE)
			this->TakeCamera(0xF0);
		this->Burning();
	}

	if (this->pMessage)
	{
		for (CMessage* m = this->pMessage; m; m = m->mNext)
			m->field_10 |= 1;
		this->CleanUpMessages(0, 0);
	}
	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}
	this->DoPhysics(0);
	if (!this->mCrashed && this->EnginesRunning() > 0)
		this->Collide();

	for (i32 side = 0; side < 2; side++)
	{
		if (!this->mWingHit[side])
			continue;
		i32 sparks = this->mSparks[side] < 3 && Rnd(0x28) < 2;
		if (sparks)
			this->mSparks[side]++;
		burn(&this->mFeelers[WING_LEFT + side], &this->mAngles, sparks);
	}

	if (this->EnginesRunning() < 1)
	{
		if (G_CAMERA_LIST->mCameraMode != CAMERAMODE_LOOSE)
		{
			this->TakeCamera(0x21C);
			Redbook_XAPlayPos(0xB, Rnd(0x12) % 5 + 2, &G_MECHLIST_PLAYER->mPos, 200);
		}
		if (--this->mCountdown < 1)
			this->SendDeathPulse();
	}
	if (this->mFloorShadow)
	{
		this->mFloorShadow->mPos = this->mPos;
		this->mFloorShadow->mPos.vy += 0xAF000;
		this->mFloorShadow->mAngles = this->mAngles;
	}
	M3d_BuildTransform(this);
}

// @Ok
// 0x80520098
CBody* Sm2_CreatePlane(i16* pData, i32 node)
{
	CPlane* plane = new CPlane(pData, node);
	plane->mEngines[0] = new CPlaneEngine("engine01", pData, node);
	plane->mEngines[1] = new CPlaneEngine("engine02", pData, node);
	plane->mTail = new CPlaneTail(pData, node);
	return plane;
}
