#include "sm2_objects.h"
#include "sm2_chopper.h"
#include "sm2_e3m0hud.h"
#include "sm2_game.h"
#include "sm2_e2m1bomb.h"
#include "sm2_plane.h"
#include "sm2_shocker.h"
#include "sm2_hammerhead.h"
#include "sm2_sandman.h"
#include "sm2_beams.h"
#include "sm2_sentry.h"
#include "sm2_terminal.h"
#include "sm2_thermo.h"
#include "sm2_lizard.h"
#include "sm2_sandman2.h"
#include "sm2_smoke.h"
#include "sm2_turret.h"
#include "sm2_waterpump.h"
#include "sm2_electro.h"
#include "sm2_electroline.h"
#include "sm2_selectro.h"
#include "sm2_samurai.h"
#include "sm2_xmen.h"
#include "sm2_wad.h"
#include "game_id.h"

#include <cstring>

#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/bit2.h"
#include "../src/effects.h"
#include "../src/exp.h"
#include "../src/m3dcolij.h"
#include "../src/m3dzone.h"
#include "../src/mem.h"
#include "../src/message.h"
#include "../src/ob.h"
#include "../src/platform.h"
#include "../src/ps2m3d.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/switch.h"
#include "../src/thug.h"
#include "../src/trig.h"
#include "../src/turret.h"
#include "../src/utils.h"
#include "../src/web.h"

// @Ok
// CThug::SetThugType (0x806E1070). The type number of the node stays in the
// name only: our thug code knows 304 and 312.
const char* Sm2_ThugModel(i32 nodeType)
{
	i32 level = Trig_GetLevelId();
	switch (nodeType)
	{
		case 304:
			if (level == 0x301 || level == 0x302 || level == 0x505)
				return "yrdguard";
			if (level == 0x401)
				return "hamthug";
			return "thug";
		case 330:
			return "hgoon";
		case 334:
			return "mercthug";
		default:
			return "henchman";
	}
}

// @Ok
u16 Sm2_FromDiscAnim(i32 region, u16 anim)
{
	return Sm2_PcAnimNumber(PSXRegion[region].Filename, anim);
}

// @Ok
i32 Sm2_PlayerTouches(CPlatform* platform)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!player)
		return 0;
	const CVector* axes[3] = { &player->field_C6C, &player->field_C78, &player->field_C84 };
	for (i32 i = 0; i < 6; i++)
	{
		const CVector* axis = axes[i >> 1];
		i32 sign = (i & 1) ? -64 : 64;
		SLineInfo line;
		memset(&line, 0, sizeof(line));
		line.StartCoords = player->mPos;
		line.EndCoords.vx = player->mPos.vx + axis->vx * sign;
		line.EndCoords.vy = player->mPos.vy + axis->vy * sign;
		line.EndCoords.vz = player->mPos.vz + axis->vz * sign;
		M3dColij_InitLineInfo(&line);
		M3dZone_LineToItem(&line, 1);
		if (line.pItem == platform)
			return 1;
	}
	return 0;
}

// Points of a ribbon evenly between two ends (0x8002B830).
// @Bogus
static void ribbonLine(CGouraudRibbon* ribbon, const CVector* from, const CVector* to)
{
	i32 last = ribbon->mNumPoints - 1;
	if (last < 1)
		last = 1;
	for (i32 i = 0; i < ribbon->mNumPoints; i++)
	{
		CVector* pos = &ribbon->mpPoints[i].Pos;
		pos->vx = static_cast<i32>(from->vx + static_cast<long long>(to->vx - from->vx) * i / last);
		pos->vy = static_cast<i32>(from->vy + static_cast<long long>(to->vy - from->vy) * i / last);
		pos->vz = static_cast<i32>(from->vz + static_cast<long long>(to->vz - from->vz) * i / last);
	}
}

// The security beam of the Bio Tech levels, types 405 and 431 (0x8001AF54).
// Its links are up to seven end points (nodes of type 3) and the node that
// gets the pulse. With more than one end point the beam sweeps.
class CSm2TripWire : public CBody
{
	public:
		CSm2TripWire(i16* pData, i32 node, i32 colourInData);
		virtual ~CSm2TripWire(void);
		virtual void AI(void);
		void Switch(i32 on);

		enum { MAX_ENDS = 8 };
		CVector mEnds[MAX_ENDS];
		i32 mNumEnds;
		i32 mEndIndex;
		CVector mStep;
		CVector mEnd;
		i32 mTicks;
		i32 mOn;
		i32 mTouched;
		u16 mTarget;
		u8 mColour[3];
		u8 mGoal[3];
		u8 mHigh[3];
		u8 mLow[3];
		CGouraudRibbon* mpRibbon;
		CGouraudRibbon* mpCore;

	private:
		CGouraudRibbon* MakeRibbon(i32 width);
		void SetLine(void);
};

const u16 SM2_TYPE_TRIP_WIRE = 405;

// @Ok
CGouraudRibbon* CSm2TripWire::MakeRibbon(i32 width)
{
	i32 length = (this->mEnds[0] - this->mPos).Length();
	i32 points = length / 175 + 1 + (length % 175 != 0);
	if (points < 2)
		points = 2;
	CGouraudRibbon* ribbon = new CGouraudRibbon(points, 0);
	ribbon->SetWidth(static_cast<u16>(width));
	ribbon->SetRGB(this->mColour[0], this->mColour[1], this->mColour[2]);
	ribbon->mProtected = 1;
	return ribbon;
}

// @Ok
void CSm2TripWire::SetLine(void)
{
	ribbonLine(this->mpRibbon, &this->mPos, &this->mEnd);
	ribbonLine(this->mpCore, &this->mPos, &this->mEnd);
}

// @Ok
CSm2TripWire::CSm2TripWire(i16* pData, i32 node, i32 colourInData)
{
	i16* p = this->SquirtAngles(this->SquirtPos(pData));
	this->AttachTo(&G_CONTROL_BADDY_LIST);
	this->mType = SM2_TYPE_TRIP_WIRE;
	this->mNode = static_cast<u16>(node);
	Trig_GetPosition(&this->mPos, node);

	this->mTarget = 0xFFFF;
	this->mNumEnds = 0;
	this->mEnds[0] = this->mPos;
	u16* links = Trig_GetLinksPointer(node);
	for (i32 i = links[0]; i > 0; i--)
	{
		if (*G_OFFSETLIST[links[i]] != 3)
			this->mTarget = links[i];
		else if (this->mNumEnds < MAX_ENDS)
			Trig_GetPosition(&this->mEnds[this->mNumEnds++], links[i]);
	}

	static const u8 red[6] = { 0xD0, 0, 0, 0x70, 0, 0 };
	for (i32 i = 0; i < 2; i++)
	{
		u8* colour = i ? this->mLow : this->mHigh;
		if (colourInData)
		{
			colour[0] = static_cast<u8>(p[i * 2]);
			colour[1] = static_cast<u8>(static_cast<u16>(p[i * 2 + 1]) >> 8);
			colour[2] = static_cast<u8>(p[i * 2 + 1]);
		}
		else
			memcpy(colour, red + i * 3, 3);
	}
	for (i32 i = 0; i < 3; i++)
	{
		i32 range = this->mHigh[i] - this->mLow[i];
		this->mColour[i] = static_cast<u8>(this->mHigh[i] - (range > 0 ? Rnd(range) : 0));
		this->mGoal[i] = this->mLow[i];
	}

	this->mEndIndex = 0;
	this->mStep.vx = 0;
	this->mStep.vy = 0;
	this->mStep.vz = 0;
	this->mEnd = this->mEnds[0];
	this->mTicks = 0;
	this->mTouched = 0;
	this->mOn = 1;
	this->mpRibbon = this->MakeRibbon(10);
	this->mpCore = this->MakeRibbon(5);
	this->SetLine();
}

// @Ok
CSm2TripWire::~CSm2TripWire(void)
{
	this->DeleteFrom(&G_CONTROL_BADDY_LIST);
	delete this->mpRibbon;
	delete this->mpCore;
}

// @Ok
// 0x8001B3CC
void CSm2TripWire::Switch(i32 on)
{
	on = on != 0;
	if (on == this->mOn)
		return;
	this->mOn = on;
	if (on)
	{
		this->mEndIndex = 0;
		this->mTicks = 0;
		this->mTouched = 0;
		this->mEnd = this->mEnds[0];
		this->mpRibbon = this->MakeRibbon(10);
		this->mpCore = this->MakeRibbon(5);
		this->SetLine();
	}
	else
	{
		delete this->mpRibbon;
		delete this->mpCore;
		this->mpRibbon = 0;
		this->mpCore = 0;
	}
}

// @Ok
// 0x8001B4D0. A sweeping beam moves three world units per tick to its next end.
void CSm2TripWire::AI(void)
{
	if (!this->mOn)
		return;

	if (this->mNumEnds > 1)
	{
		CVector goal = this->mEnds[this->mEndIndex];
		this->mTicks -= this->field_80;
		if (this->mTicks <= 0)
		{
			this->mEnd = goal;
			this->mEndIndex++;
			if (this->mEndIndex >= this->mNumEnds)
				this->mEndIndex = 0;
			CVector way = this->mEnds[this->mEndIndex] - this->mEnd;
			i32 length = way.Length();
			this->mTicks = length / 3;
			if (this->mTicks < 1)
				this->mTicks = 1;
			this->mStep = way / this->mTicks;
		}
		else
			this->mEnd = goal - this->mStep * this->mTicks;
		this->SetLine();
	}

	SHook hook;
	memset(&hook, 0, sizeof(hook));
	if (G_MECHLIST_PLAYER
			&& Web_CollideWithSuper(G_MECHLIST_PLAYER, &this->mPos, &this->mEnd, &hook, 0x1000))
	{
		VECTOR at;
		memset(&at, 0, sizeof(at));
		M3dUtils_GetDynamicHookPosition(&at, G_MECHLIST_PLAYER, &hook);
		CVector stop;
		stop.vx = at.vx;
		stop.vy = at.vy;
		stop.vz = at.vz;
		ribbonLine(this->mpRibbon, &this->mPos, &stop);
		ribbonLine(this->mpCore, &this->mPos, &stop);
		if (!this->mTouched)
		{
			this->mTouched = 1;
			if (this->mTarget != 0xFFFF)
				Trig_SendPulseToNode(this->mTarget);
			this->mpRibbon->SetRGB(0xF0, 0x40, 0);
		}
		return;
	}

	if (this->mTouched)
	{
		this->mTouched = 0;
		this->SetLine();
	}

	// pulses between the two colours, 9 per frame
	i32 arrived = 1;
	for (i32 i = 0; i < 3; i++)
	{
		i32 diff = this->mGoal[i] - this->mColour[i];
		if (diff > 9)
			diff = 9;
		if (diff < -9)
			diff = -9;
		this->mColour[i] = static_cast<u8>(this->mColour[i] + diff);
		if (this->mColour[i] != this->mGoal[i])
			arrived = 0;
	}
	if (arrived)
		memcpy(this->mGoal, memcmp(this->mGoal, this->mLow, 3) ? this->mLow : this->mHigh, 3);
	this->mpRibbon->SetRGB(this->mColour[0], this->mColour[1], this->mColour[2]);
}

// @Ok
void Sm2_SwitchTripWire(i32 node, i32 on)
{
	for (CBody* body = G_CONTROL_BADDY_LIST; body;
			body = reinterpret_cast<CBody*>(body->mNextItem))
	{
		if (body->mNode == node && body->mType == SM2_TYPE_TRIP_WIRE)
			static_cast<CSm2TripWire*>(body)->Switch(on);
	}
}

// Type 419: a model that stands in the level, runs an object script and sends
// its pulse once enough web is on it (0x800602CC).
class CSm2Statue : public CBaddy
{
	public:
		CSm2Statue(i16* pData, i32 node);
		virtual ~CSm2Statue(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo*);

		i32 mSent;
		i32 mStrands;
};

// @Ok
CSm2Statue::CSm2Statue(i16* pData, i32 node)
{
	char* name = reinterpret_cast<char*>(this->SquirtAngles(this->SquirtPos(pData)));
	this->InitItem(name);
	char* end = name + strlen(name) + 1;
	i16* p = reinterpret_cast<i16*>((reinterpret_cast<u32>(end) + 1) & ~1u);
	this->mRMinor = static_cast<u16>(p[0]);
	this->mStrands = p[1];
	this->field_13E = 0x5A;
	this->field_13F = 0x5A;
	this->mFlags |= 0x800;
	this->mCBodyFlags |= 0x10;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->mType = 419;
	this->mNode = static_cast<u16>(node);
	this->field_1F4 = node;
	this->mHealth = 1;
	this->mSent = 0;
	this->ParseScript(reinterpret_cast<u16*>(p + 2));
}

// @Ok
CSm2Statue::~CSm2Statue(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
}

// @Ok
// 0x80060474. Message 5 comes from CBaddy::TrapWeb.
void CSm2Statue::AI(void)
{
	if (this->pMessage)
	{
		for (CMessage* message = this->pMessage; message; message = message->mNext)
		{
			if (message->field_14 == 5 && !this->mSent)
			{
				CTrapWebEffect* web = static_cast<CTrapWebEffect*>(
						Mem_RecoverPointer(&this->field_104));
				if (web && web->field_42C > this->mStrands)
				{
					this->mSent = 1;
					this->mCBodyFlags &= ~0x10;
					Trig_SendPulse(Trig_GetLinksPointer(this->mNode));
				}
			}
			message->field_10 |= 1;
		}
		this->CleanUpMessages(0, 0);
	}
	M3d_BuildTransform(this);
}

// @Ok
// 0x8006046C
i32 CSm2Statue::Hit(SHitInfo*)
{
	return 1;
}

// Type 422: a level part that gets darker after a pulse and then sends its
// signal (0x80012FD8, 0x80013144).
class CSm2FadingObject : public CBaddy
{
	public:
		CSm2FadingObject(i16* pData, i32 node);
		virtual ~CSm2FadingObject(void);
		virtual void AI(void);

		i32 mTime;
		i32 mLeft;
		i32 mLevel;
		i32 mRunning;
};

// @Ok
CSm2FadingObject::CSm2FadingObject(i16* pData, i32 node)
{
	this->InitItem(gObjFile);
	this->mType = 422;
	this->mNode = static_cast<u16>(node);
	this->mFlags = static_cast<u16>((this->mFlags & ~2) | 0xC10);
	i16* p = this->SquirtAngles(this->SquirtPos(pData));
	u32* model = reinterpret_cast<u32*>((reinterpret_cast<u32>(p) + 3) & ~3u);
	this->mModel = static_cast<u16>(Spool_GetModel(*model, gObjFileRegion));
	p = reinterpret_cast<i16*>(model + 1);
	this->mRMinor = 0;
	this->mCBodyFlags &= ~0x10;
	this->mTime = p[0];
	this->mLeft = p[0];
	this->mLevel = p[1];
	this->mRunning = 0;
	this->mRGB = this->mLevel * 0x10101;
	this->AttachTo(&G_ENVIRONMENTAL_OBJECT_LIST);
}

// @Ok
CSm2FadingObject::~CSm2FadingObject(void)
{
	this->DeleteFrom(&G_ENVIRONMENTAL_OBJECT_LIST);
}

// @Ok
void CSm2FadingObject::AI(void)
{
	if (!this->mRunning)
	{
		if (this->mInputFlags & 1)
		{
			this->mInputFlags &= ~1;
			this->mRunning = 1;
		}
		return;
	}
	i32 before = this->mLeft;
	if (this->RunTimer(&this->mLeft))
		this->mRGB = (this->mLeft * this->mLevel / this->mTime) * 0x10101;
	else if (before)
		this->Baddy_SendSignal();
}

// Types 415 and 418: a place that lets out smoke (0x8001766C). 418 has the
// colour in its data.
class CSm2SmokeBit : public CFlatBit
{
	public:
		CSm2SmokeBit(const CVector* pos, const CVector* vel, u32 colour, i32 life, i32 scale);
		virtual ~CSm2SmokeBit(void);
		virtual void Move(void);

		u32 mColour;
		i32 mFirstScale;
};

const i32 SMOKE_LIFE = 30;
const i32 SMOKE_SCALE = 0x300;

// @Ok
// 0x800173B4
CSm2SmokeBit::CSm2SmokeBit(const CVector* pos, const CVector* vel, u32 colour, i32 life, i32 scale)
{
	this->mPos = *pos;
	this->mVel = *vel;
	this->SetAnim(1);
	this->SetSemiTransparent();
	this->SetAnimSpeed(0x80);
	this->SetScale(static_cast<u16>(scale));
	this->mFirstScale = scale;
	this->mLifetime = static_cast<u16>(life);
	this->mAngle = static_cast<i16>(Rnd(0x1000));
	this->mColour = colour;
}

// @Ok
CSm2SmokeBit::~CSm2SmokeBit(void)
{
}

// @Ok
// 0x800174EC
void CSm2SmokeBit::Move(void)
{
	if (this->mAnimSpeed)
	{
		i32 frame = ((this->mFrame << 8) | static_cast<u8>(this->mFrameFrac)) + this->mAnimSpeed;
		this->mFrameFrac = static_cast<u8>(frame);
		frame >>= 8;
		if (frame >= this->mNumFrames)
		{
			frame = this->mNumFrames - 1;
			this->mAnimSpeed = 0;
		}
		this->mFrame = static_cast<i8>(frame);
		this->mpPSXFrame = &this->mpPSXAnim[frame];
	}
	this->mPos += this->mVel;
	this->mVel.vy -= 0x400;
	const i32 life = this->mLifetime;
	if (++this->mAge > life)
	{
		this->Die();
		return;
	}
	this->SetScale(static_cast<u16>(this->mFirstScale + Rnd(8) + this->mAge * 8));
	i32 left = life - this->mAge;
	this->SetTint(static_cast<u8>((this->mColour & 0xFF) * left / life),
			static_cast<u8>(((this->mColour >> 8) & 0xFF) * left / life),
			static_cast<u8>(((this->mColour >> 16) & 0xFF) * left / life));
}

// @Ok
void Sm2_MakeSmokePuff(const CVector* pos, const CVector* vel, u32 colour, i32 life, i32 scale)
{
	new CSm2SmokeBit(pos, vel, colour, life, scale);
}

// @Ok
void Sm2_MakeSmoke(const CVector* pos, u32 colour)
{
	i32 angle = Rnd(0x1000);
	CVector vel;
	vel.vx = Sine(angle) * 2;
	vel.vy = -0x8000;
	vel.vz = Cosine(angle) * 2;
	Sm2_MakeSmokePuff(pos, &vel, colour, SMOKE_LIFE, SMOKE_SCALE);
}

// @Ok
void Sm2_MakeMovingSmoke(const CVector* pos, const CVector* vel, u32 colour)
{
	Sm2_MakeSmokePuff(pos, vel, colour, SMOKE_LIFE, SMOKE_SCALE);
}

class CSm2SmokePlace : public CBody
{
	public:
		CSm2SmokePlace(i16* pData, i32 node, i32 colourInData);
		virtual ~CSm2SmokePlace(void);
		virtual void AI(void);

		u32 mColour;
};

// @Ok
CSm2SmokePlace::CSm2SmokePlace(i16* pData, i32 node, i32 colourInData)
{
	this->mType = 415;
	this->mNode = static_cast<u16>(node);
	this->mCBodyFlags &= ~0x10;
	i16* p = this->SquirtPos(pData);
	this->mColour = 0xFFFFFF;
	if (colourInData)
		this->mColour = (static_cast<u32>(p[0]) << 16) + p[1];
	this->AttachTo(&G_CONTROL_BADDY_LIST);
}

// @Ok
CSm2SmokePlace::~CSm2SmokePlace(void)
{
	this->DeleteFrom(&G_CONTROL_BADDY_LIST);
}

// @Ok
// 0x80017870
void CSm2SmokePlace::AI(void)
{
	if (this->mPlayerDist > 8000)
		return;
	Sm2_MakeSmoke(&this->mPos, this->mColour);
}

// @Ok
// Type 508, a light that stays (0x8001F484).
static void createGlow(i16* pData)
{
	i32* p = reinterpret_cast<i32*>((reinterpret_cast<u32>(pData) + 3) & ~3u);
	CVector pos;
	pos.vx = p[0] << 12;
	pos.vy = p[1] << 12;
	pos.vz = p[2] << 12;
	i16* w = reinterpret_cast<i16*>(p + 3);
	i32 frames = w[0];
	if (frames < 1)
		frames = 1;
	u8 r = static_cast<u8>(w[1]);
	u8 g = static_cast<u8>(static_cast<u16>(w[2]) >> 8);
	u8 b = static_cast<u8>(w[2]);
	i32 size = w[3];
	CGlowFlash* glow = new CGlowFlash(&pos, 5, 255, 255, 255, 255 / frames, r, g, b,
			(r + g + b) / (frames * 3), size, 0, 1, size / 2, size / 2, size / 2, size / 2,
			0, frames);
	(void)glow;
}

// @Ok
i32 Sm2_CreateObject(i32 type, i16* pData, i32 node, CBody** result)
{
	*result = 0;
	switch (type)
	{
		case 304: case 312: case 330: case 334:
		{
			CThug* thug = new CThug(pData, node);
			thug->SetThugType(type);
			*result = thug;
			return 1;
		}

		case 405:
		case 431:
			G_TOTALBITUSAGE = 0;
			*result = new CSm2TripWire(pData, node, type == 431);
			G_TOTALBITUSAGE = 1;
			return 1;

		// the modes are in switch.h
		case 407:
			*result = new CSwitch(pData, node, 0);
			return 1;
		case 414:
			*result = new CSwitch(pData, node, 1);
			return 1;
		case 423:
			*result = new CSwitch(pData, node, 2);
			return 1;
		case 428:
			*result = new CSwitch(pData, node, 4);
			return 1;
		case 432:
			*result = new CSwitch(pData, node, SWITCH_MODE_FROM_DATA);
			return 1;

		case 338:
			*result = Sm2_CreateLizard(pData, node);
			return 1;
		case 340:
			*result = Sm2_CreateSandman2(pData, node);
			return 1;
		case 341:
			*result = Sm2_CreateWaterPump(pData, node);
			return 1;
		case 417:
			*result = Sm2_CreateSpray(pData, node);
			return 1;
		case 348:
		case 349:
		case 350:
			*result = Sm2_CreateXMan(type, pData, node);
			return 1;
		case 325:
		case 332:
			*result = Sm2_CreateTurret(pData, node, type);
			return 1;
		case 339:
		case 345:
			*result = Sm2_CreateDrone(pData, node, type);
			return 1;
		case 344:
			*result = Sm2_CreateRollingDrone(pData, node);
			return 1;
		case 412:
			*result = Sm2_CreateSentryItem(pData, node);
			return 1;
		case 416:
			*result = Sm2_CreateThermo(pData, node);
			return 1;
		case 420:
			Sm2_CreateTerminal(pData, node);
			return 1;
		case 421:
			*result = Sm2_CreateSearchLaser(node);
			return 1;
		case 507:
			*result = Sm2_CreateArc(pData, node);
			return 1;
		case 415:
		case 418:
			*result = new CSm2SmokePlace(pData, node, type == 418);
			return 1;
		case 419:
			*result = new CSm2Statue(pData, node);
			return 1;
		case 422:
			*result = new CSm2FadingObject(pData, node);
			return 1;
		case 508:
			createGlow(pData);
			return 1;

		case 318:
			*result = Sm2_CreateChopper(pData, node);
			return 1;
		case 335:
			*result = Sm2_CreateSandman(pData, node);
			return 1;
		case 337:
			*result = Sm2_CreateHammerhead(pData, node);
			return 1;
		case 352:
			*result = Sm2_CreateE3M0Hud(pData, node);
			return 1;
		case 429:
		case 430:
			*result = Sm2_CreateSandWall(type, node);
			return 1;
		case 331:
			*result = Sm2_CreateShocker(pData, node);
			return 1;
		case 333:
			*result = Sm2_CreatePlane(pData, node);
			return 1;
		case 426:
			*result = Sm2_CreateBomb(pData, node);
			return 1;
		case 427:
			*result = Sm2_CreateKey(pData, node);
			return 1;

		case 409:
			Sm2_CreateElectroLines(node);
			return 1;
		case 342:
			*result = Sm2_CreateElectro(pData, node);
			return 1;
		case 343:
			*result = Sm2_CreateSuperElectro(pData, node);
			return 1;
		case 424:
			Sm2_CreateElectroStrike(node);
			return 1;
		case 425:
			Sm2_CreateBoltToPlayer(node);
			return 1;
		case 346:
			*result = Sm2_CreateSamurai(pData, node);
			return 1;
		case 347:
			*result = Sm2_CreateSamuraiMachine(pData, node);
			return 1;

		// types that mean the same in both games
		case 203: case 303: case 305: case 315: case 322: case 323:
		case 401: case 402: case 404: case 408:
			return 0;

		default:
			Sm2_LogMissingObject(type);
			return 1;
	}
}
