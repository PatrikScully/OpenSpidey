#include "sm2_e2m1bomb.h"
#include "sm2_boss.h"
#include "sm2_game.h"

#include "../src/baddy.h"
#include "../src/bit2.h"
#include "../src/camera.h"
#include "../src/exp.h"
#include "../src/front.h"
#include "../src/l1a3bomb.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2m3d.h"
#include "../src/shatter.h"
#include "../src/spidey.h"
#include "../src/trig.h"
#include "../src/utils.h"

const i32 TYPE_BOMB = 0x1AA;
const i32 TYPE_KEY = 0x1AB;
const i32 NUM_LOCKS = 4;
const i32 LOCK_TICKS = 0x10;

// Copy of gWideScreen that moves the panel (baddy.cpp).
static i32* const gPanelScreenY = reinterpret_cast<i32*>(0x0060F76C);

enum EBombState
{
	BOMB_INIT = 0,
	BOMB_WAIT = 1,
	BOMB_LOCK = 2,		// up to 5, the four locks close one by one
	BOMB_START = 6,
	BOMB_TICK = 7,
	BOMB_EXPLODE = 8,
	BOMB_DONE = 9
};

// CPlayer +0x620 and +0x624
static i32 gNumKeys;
static i32 gKeys[NUM_LOCKS];

// One of the four locks, only a model on the bomb.
class CBombLock : public CBaddy
{
	public:
		CBombLock(i32 number, const CBody* bomb);
		virtual ~CBombLock(void);
		virtual void AI(void);
};

class CE2M1Bomb : public CBaddy
{
	public:
		CE2M1Bomb(i16* pData, i32 node);
		virtual ~CE2M1Bomb(void);
		virtual void AI(void);

		void Unlock(i32 colour);

	private:
		void Explode(void);
		void WatchPlayer(void);

		i32 mLocksLeft;
		i32 mTimeLeft;
		i32 mBonus;
		CBombLock* mLocks[NUM_LOCKS];
		i32 mCameraOn;
};

class CBombKey : public CBody
{
	public:
		CBombKey(i16* pData, i32 node);
		CBombKey(const CVector* pos, i32 colour, i32 node);
		virtual ~CBombKey(void);
		virtual void AI(void);

	private:
		void Setup(void);

		i32 mColour;
		i32 mTaken;
};

// @Ok
// 0x80440AD0
CBombLock::CBombLock(i32 number, const CBody* bomb)
{
	static const char* const names[NUM_LOCKS] = { "e2m1bmb2", "e2m1bmb3", "e2m1bmb4", "e2m1bmb5" };
	this->InitItem(names[number]);
	this->mType = TYPE_BOMB;
	this->mRMinor = 200;
	this->mCBodyFlags &= 0xFFED;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->mPos = bomb->mPos;
	this->mAngles = bomb->mAngles;
}

// @Ok
CBombLock::~CBombLock(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
}

// @Ok
// 0x80440C0C
void CBombLock::AI(void)
{
	M3d_PreprocessPulsingColours(this->mRegion);
	M3d_BuildTransform(this);
}

// @Ok
// 0x804401F4
CE2M1Bomb::CE2M1Bomb(i16* pData, i32 node)
{
	this->InitItem("e2m1bmb1");
	this->mType = TYPE_BOMB;
	this->mRMinor = 200;
	this->mNode = static_cast<u16>(node);
	this->mCBodyFlags &= 0xFFED;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	i16* p = this->SquirtAngles(this->SquirtPos(pData));
	gBombAIRelated = p[0];
	this->mTimeLeft = p[0];
	this->mLocksLeft = NUM_LOCKS;
	gBossRelated = reinterpret_cast<i32>(this);
	this->mBonus = Utils_GetValueFromDifficultyLevel(300, 150, 100, 75) * 0x24;
	for (i32 i = 0; i < NUM_LOCKS; i++)
		this->mLocks[i] = 0;
	this->mCameraOn = 0;
	this->field_31C.bothFlags = BOMB_INIT;
	this->field_1F8 = 0;
	gNumKeys = 0;
}

// @Ok
// 0x80440360
CE2M1Bomb::~CE2M1Bomb(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	gBossRelated = 0;
	gWideScreen = 0;
}

// @Ok
// 0x804409E0
void CE2M1Bomb::Unlock(i32 colour)
{
	SFX_PlayPos(0x8289, &this->mPos, 0);
	gBombAIRelated += this->mBonus;
	if (colour >= 0 && colour < NUM_LOCKS && this->mLocks[colour])
		this->mLocks[colour]->RunAnim(1, -1, 0);
	SFX_PlayPos(0x828D, &this->mPos, 0);
	if (--this->mLocksLeft > 0)
		return;
	Trig_SendSignalToLinks(Trig_GetLinksPointer(this->mNode));
	gBombDieRelatedTwo = 0;
	gBombDieRelatedOne = 0;
	gBombDieTimerRelated = G_TIMER_RELATED;
	SFX_PlayPos(0x828B, &this->mPos, 0);
	this->field_31C.bothFlags = BOMB_DONE;
}

// @Ok
void CE2M1Bomb::Explode(void)
{
	static char model[] = "expgrnd";
	CWibbling3DExplosion* fire = new CWibbling3DExplosion(&this->mPos, model, 1, 0, 0xDAC,
			400, 200, 0x14, 5, 6, 0);
	fire->mCBodyFlags &= ~2;
	for (i32 i = 0; i < 5; i++)
	{
		CVector pos = this->mPos;
		pos.vx += (Rnd(200) - 100) * 0x1000;
		pos.vz += (Rnd(200) - 100) * 0x1000;
		i32 size = Rnd(2000) + 500;
		i32 grow = Rnd(500);
		i32 speed = Rnd(0x80) + 0x40;
		i32 turn = Rnd(0x10);
		i32 frames = Rnd(10) + 4;
		fire = new CWibbling3DExplosion(&pos, model, 1, 0, size, grow, speed, turn, frames, 10, 8);
		fire->mCBodyFlags &= ~2;
	}
	for (i32 i = 0; i < NUM_LOCKS; i++)
		if (this->mLocks[i])
			Shatter_Item(this->mLocks[i], 0, 1);
	SFX_PlayPos(0x806A, &this->mPos, 0);
	SFX_PlayPos(0x8288, &this->mPos, 0);
	this->CBaddy::Die(0);
}

// @Ok
// While the player is above the bomb, the camera looks at it.
void CE2M1Bomb::WatchPlayer(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	i32 above = this->mPos.vy - player->mPos.vy > 0x20000
			&& Utils_CrapXZDist(this->mPos, player->mPos) < 800;
	if (!above)
	{
		if (!this->mCameraOn)
			return;
		G_CAMERA_LIST->SetMode(CAMERAMODE_DEMO);
		*gPanelScreenY = 0;
		gWideScreen = 0;
		this->mCameraOn = 0;
	}
	else if (!this->mCameraOn && this->field_31C.bothFlags != BOMB_DONE)
	{
		G_CAMERA_LIST->SetMode(CAMERAMODE_USER);
		*gPanelScreenY = 0x1E;
		gWideScreen = 0x1E;
		G_CAMERA_LIST->field_2A4 = 100;
		G_CAMERA_LIST->field_2A8 = 10;
		this->mCameraOn = 1;
	}
}

// @Ok
// 0x804403D4
void CE2M1Bomb::AI(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!player || !G_CAMERA_LIST)
		return;
	i32 state = this->field_31C.bothFlags;
	switch (state)
	{
		case BOMB_INIT:
			for (i32 i = 0; i < NUM_LOCKS; i++)
				this->mLocks[i] = new CBombLock(i, this);
			this->field_31C.bothFlags++;
			break;
		case BOMB_WAIT:
			if (!(this->mInputFlags & 1))
				break;
			this->mInputFlags &= ~1;
			this->field_31C.bothFlags++;
			break;
		case BOMB_LOCK: case BOMB_LOCK + 1: case BOMB_LOCK + 2: case BOMB_LOCK + 3:
			if (this->RunTimer(&this->field_1F8))
				break;
			this->mLocks[state - BOMB_LOCK]->RunAnim(1, 0, -1);
			SFX_PlayPos(0x828D, &this->mPos, 0);
			this->field_1F8 = LOCK_TICKS;
			this->field_31C.bothFlags++;
			break;
		case BOMB_START:
			if (this->RunTimer(&this->field_1F8))
				break;
			// kid mode has no clock
			if (G_DIFFICULTY_LEVEL != 0)
			{
				gBombDieRelatedTwo = 1;
				gBombRelated = 0x1000;
				gBombDieRelatedOne = 1;
				gBombDieTimerRelated = G_TIMER_RELATED;
			}
			this->field_31C.bothFlags++;
			break;
		case BOMB_TICK:
			if (gBombDieRelatedTwo && !player->field_E18 && !player->field_1AC)
				this->RunTimer(&this->mTimeLeft);
			if (gBombAIRelated)
				break;
			Trig_SendPulse(Trig_GetLinksPointer(this->mNode));
			this->field_31C.bothFlags++;
			break;
		case BOMB_EXPLODE:
			this->Explode();
			this->field_31C.bothFlags++;
			break;
		case BOMB_DONE:
			// a costume (0x800C2B14)
			if (this->mTimeLeft && G_DIFFICULTY_LEVEL == 2)
				gSm2BombBeaten = 1;
			break;
	}
	this->WatchPlayer();
	M3d_PreprocessPulsingColours(this->mRegion);
	M3d_BuildTransform(this);
}

// @Ok
// 0x80440C40
CBombKey::CBombKey(i16* pData, i32 node)
{
	i16* p = this->SquirtAngles(this->SquirtPos(pData));
	this->mColour = p[0];
	this->mNode = static_cast<u16>(node);
	this->Setup();
}

// @Ok
// 0x80440CB8
CBombKey::CBombKey(const CVector* pos, i32 colour, i32 node)
{
	this->mPos = *pos;
	this->mColour = colour;
	this->mNode = static_cast<u16>(node);
	this->Setup();
}

// @Ok
// 0x80440D38
void CBombKey::Setup(void)
{
	this->mTaken = 0;
	this->InitItem("e2m1key");
	this->mType = TYPE_KEY;
	this->mRMinor = 0x7D;
	this->mFlags = (this->mFlags & ~2) | 0x400;
	this->mCBodyFlags &= 0xFFED;
	i32 ground = Utils_GetGroundHeight(&this->mPos, 0x200, 8000, 0);
	if (ground != -1)
	{
		this->mPos.vy = ground - 0x40000;
		this->mShadowPos.vx = this->mPos.vx;
		this->mShadowPos.vy = ground;
		this->mShadowPos.vz = this->mPos.vz;
		this->mShadowThreshold = 300;
		this->mShadowScale = 0x20;
		this->ShadowOn();
	}
	this->AttachTo(&G_ENVIRONMENTAL_OBJECT_LIST);
	static const u32 colours[NUM_LOCKS] = { 0x101080, 0x108010, 0x801010, 0x108080 };
	if (this->mColour >= 0 && this->mColour < NUM_LOCKS)
		this->mRGB = colours[this->mColour];
}

// @Ok
CBombKey::~CBombKey(void)
{
	this->DeleteFrom(&G_ENVIRONMENTAL_OBJECT_LIST);
}

// @Ok
// 0x80440ED8. The key stays, hidden, until the level tells it that the player
// is at the bomb.
void CBombKey::AI(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!player)
		return;
	if (!this->mTaken)
	{
		this->mAngles.vy = static_cast<i16>((this->mAngles.vy + this->field_80 * 0x20) & 0xFFF);
		// 0x7D in the original. Raised here: the key is solid, and a player who
		// lands on top of it is exactly 0x7D away and would get nothing
		if (Utils_CrapDist(this->mPos, player->mPos) >= 0x90)
			return;
		if (gNumKeys < NUM_LOCKS)
			gKeys[gNumKeys++] = this->mColour;
		Trig_SendPulse(Trig_GetLinksPointer(this->mNode));
		this->mFlags |= 1;
		this->KillShadow();
		SFX_PlayPos(0x828C, &this->mPos, 0);
		this->mTaken = 1;
		return;
	}
	if (!(this->mInputFlags & 1))
		return;
	this->mInputFlags &= ~1;
	CBody* boss = reinterpret_cast<CBody*>(gBossRelated);
	if (boss && boss->mType == TYPE_BOMB)
		static_cast<CE2M1Bomb*>(boss)->Unlock(this->mColour);
	for (i32 i = 0; i < gNumKeys; i++)
	{
		if (gKeys[i] != this->mColour)
			continue;
		gNumKeys--;
		for (; i < gNumKeys; i++)
			gKeys[i] = gKeys[i + 1];
	}
	this->Die();
}

// @Ok
CBody* Sm2_CreateBomb(i16* pData, i32 node)
{
	return new CE2M1Bomb(pData, node);
}

// @Ok
CBody* Sm2_CreateKey(i16* pData, i32 node)
{
	return new CBombKey(pData, node);
}

// @Ok
void Sm2_DropKey(const CVector* pos, i32 colour, i32 node)
{
	new CBombKey(pos, colour, node);
}

// @Ok
// 0x80441098
void Sm2_DrawKeys(void)
{
	static const u32 colours[NUM_LOCKS] = { 0x2020D0, 0x20D020, 0xD02020, 0x20D0D0 };
	if (Trig_GetLevelId() != 0x201)
		return;
	for (i32 i = 0; i < gNumKeys; i++)
		if (gKeys[i] >= 0 && gKeys[i] < NUM_LOCKS)
			Sm2_DrawPicture(0x53D39FEA, 0x46 + i * 0x16, *gPanelScreenY + 0x40, 1.0f,
					colours[gKeys[i]]);
}
