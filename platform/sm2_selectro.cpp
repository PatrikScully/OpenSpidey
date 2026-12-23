#include "sm2_selectro.h"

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
#include "../src/m3dzone.h"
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
#include "../src/web.h"

enum { SUPER_ELECTRO = 0x157, PLATFORM = 0x192 };
enum { FLAG_SEE_THROUGH = 0x800, FLAG_HIDDEN = 0x1000 };
enum { PART_CHEST = 7, PART_HAND = 0xE, PART_CLAW_A = 0x16, PART_CLAW_B = 0x17 };
enum { SUIT_NO_SHOCK = 5 };
enum { RAIN_LINES = 180, PARTS = 21 };

enum
{
	MESSAGE_WEBBED = 5,
	MESSAGE_TRAPPED = 6,
	MESSAGE_BURST_WEB = 0xE,
	MESSAGE_BURST_YANK_WEB = 0xF
};

// CBaddy::field_31C.bothFlags
enum EState
{
	STATE_INIT,
	STATE_SCRIPT,
	STATE_WAIT,
	STATE_RING,
	STATE_CLAW,
	STATE_MINES,
	STATE_BOLT,
	STATE_TELEPORT,
	STATE_GROUNDED,
	STATE_RECHARGE,
	STATE_THROWN_OUT,
	STATE_DIE,
	STATE_CHOOSE
};

// mCharge
enum { CHARGE_NONE, CHARGE_BROKEN, CHARGE_OVER };

// The commands of the script in the node data (0x805A202C). The disc uses
// these five, the others of the PS1 code are left out.
enum
{
	SCRIPT_PLACE = 1,
	SCRIPT_TELEPORT = 5,
	SCRIPT_BOLT = 0xD,
	SCRIPT_END = 0xFF
};

// 0x805A62E8
static const i16 gLightDirections[9] = { -2430, -2228, -2430, 2509, -2896, 1447, -648, -3711, -1607 };
static const i16 gLightColours[9] = { 3200, 1040, 2048, 2720, 0, 1920, 0, 0, 0 };

// 0x805A61E8
#define LINK(part, parent) part, parent, 0, 0, 0, 0
static i16 gPose[] = { 0, 21, LINK(0, -1), LINK(2, 0), LINK(1, 2), LINK(3, 1), LINK(6, 0),
	LINK(5, 6), LINK(4, 5), LINK(8, 0), LINK(7, 8), LINK(11, 7), LINK(10, 11), LINK(9, 10),
	LINK(12, 9), LINK(13, 10), LINK(16, 7), LINK(15, 16), LINK(14, 15), LINK(17, 14),
	LINK(18, 15), LINK(19, 7), LINK(20, 19) };
#undef LINK

// The lightning on his body (0x805A6064). All of it is yellow.
struct SSkinArcs
{
	u8 part;
	u8 parent;
	u8 glow;
	u8 count;
	u8 width;
	u8 range;
};
static const SSkinArcs gSkin[] =
{
	{ 7, 0, 2, 1, 64, 32 }, { 8, 0, 2, 1, 64, 32 }, { 19, 7, 60, 2, 32, 16 },
	{ 16, 7, 2, 2, 64, 32 }, { 15, 16, 3, 2, 48, 16 }, { 14, 15, 8, 1, 32, 8 },
	{ 11, 7, 2, 2, 64, 32 }, { 10, 11, 3, 2, 48, 16 }, { 9, 10, 8, 1, 32, 8 },
	{ 6, 8, 2, 2, 64, 32 }, { 5, 6, 3, 2, 48, 16 }, { 4, 5, 8, 1, 32, 8 },
	{ 2, 8, 2, 2, 64, 32 }, { 1, 2, 3, 2, 48, 16 }, { 3, 1, 8, 1, 32, 8 }
};
enum { SKIN_PARTS = sizeof(gSkin) / sizeof(gSkin[0]) };
static const u8 gSkinColour[3] = { 240, 240, 16 };
static const u8 gSkinColourB[3] = { 240, 240, 80 };

// Voice lines: group and track on the disc.
struct SLine
{
	u8 group;
	u8 track;
};
static const SLine gDeathLines[4] = { { 37, 12 }, { 37, 13 }, { 37, 14 }, { 34, 15 } };
static const SLine gStrikeLines[2] = { { 36, 6 }, { 36, 8 } };
static const SLine gRingLines[3] = { { 37, 1 }, { 37, 3 }, { 37, 5 } };
static const SLine gPainLines[3] = { { 37, 10 }, { 27, 11 }, { 27, 12 } };
static const SLine gTouchLines[4] = { { 36, 13 }, { 36, 14 }, { 36, 15 }, { 37, 0 } };
static const SLine gClawLines[3] = { { 36, 10 }, { 36, 11 }, { 37, 2 } };
static const SLine gMineLines[2] = { { 36, 7 }, { 36, 9 } };

class CSm2SuperElectro;
static CSm2SuperElectro* gSuperElectro;

class CSm2SkinArcs;
class CSm2SuperStrike;
class CSm2RainLine;
class CSm2ElectroBody;

class CSm2SuperElectro : public CBaddy
{
	public:
		CSm2SuperElectro(i16* pData, i32 node);
		virtual ~CSm2SuperElectro(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo* hit);
		virtual u8 TugImpulse(CVector* from, CVector* dir, CVector* path);

		i32 IsGrounded(void) const { return this->field_31C.bothFlags == STATE_GROUNDED; }
		void PlayerWasHit(void);

		CVector mParts[PARTS];
		i32 mMaxHealth;
		i32 mMines;
		i32 mSaidRingLine;

	private:
		void SetState(i32 state);
		void NextStep(void) { this->dumbAssPad++; }
		void PlayAnim(i32 anim);
		void LookAt(CBody* body, CVector* pos);
		void Shock(i32 damage);
		void ReadMessages(void);
		void ShowThroughPlatforms(void);
		void MoveBySpeed(void);
		i32 PickPlaceNearPlayer(i32 distance);
		void TeleportTo(i32 next, i32 fromScale, i32 toScale);
		void TeleportNearPlayer(void);
		void TeleportToCharger(void);
		void TeleportToPlayer(void);
		void TeleportToPillar(void);
		void RainTo(CBody* to, CBody* from);
		i32 HitsPillar(void);

		void Script(void);
		void NextCommand(void);
		void Wait(void);
		void Ring(void);
		void Claw(void);
		void HoldClaw(void);
		void Mines(void);
		void Bolt(void);
		void Teleport(void);
		void Grounded(void);
		void Recharge(void);
		void StartCharge(void);
		void ThrownOut(void);
		void Dying(void);
		void Choose(void);

		SLight mLight;
		CSm2SkinArcs* mSkin[SKIN_PARTS];
		CSm2ElectroBody* mBody;
		CSm2RainLine* mRain[RAIN_LINES];
		CSm2SuperStrike* mGroundArc;
		CWibbly* mChargeArcs[3];
		CWibbly* mTeleportArcs[3];
		CWibbly* mClawArc;

		i32 mPlayerHitNode;
		i32 mChargeNode;
		i32 mDeathNode;
		i32 mPillarHitNode;
		i32 mChargeEndNode;
		i32 mBrokenNode;
		i32 mPillars[4];
		i32 mPillar;

		i32 mHits;
		i32 mHurtTime;
		i32 mVulnerable;
		i32 mBob;
		i32 mHover;
		i32 mCharge;
		i32 mTurn;
		i32 mViewTime;
		i32 mFromScale;
		i32 mToScale;
		i32 mAfterTeleport;
		i32 mSaidTouchLine;
		i32 mSaidClawLine;

		const i16* mScript;
		i32 mInScript;
		i32 mCommand;
		i32 mCommandStep;
		i32 mScriptTime;

		u32 mRainSound;
		u32 mSound;
};

// A bolt between two places. It hits the player once.
class CSm2SuperStrike : public CNonRenderedBit
{
	public:
		// out of the sky somewhere around a place
		CSm2SuperStrike(const CVector* around);
		// time 0 stays until it is deleted
		CSm2SuperStrike(const CVector* from, const CVector* to, i32 time, i32 damage);
		virtual ~CSm2SuperStrike(void);
		virtual void Move(void);
		void SetEnds(const CVector* from, const CVector* to);

	private:
		void Start(void);

		CVector mFrom;
		CVector mTo;
		i32 mTime;
		i32 mLastTime;
		i32 mDamage;
		i32 mHitPlayer;
		CWibbly* mArc;
};

// One arc on the body. The PC ribbon has no hidden flag, the PS1 one has.
class CSm2SkinArc : public CWibbly
{
	public:
		CSm2SkinArc(i32 width);
		virtual void Display(void);

		i32 mHidden;
};

class CSm2SkinArcs : public CNonRenderedBit
{
	public:
		CSm2SkinArcs(CSm2SuperElectro* electro, const SSkinArcs* info);
		virtual ~CSm2SkinArcs(void);
		virtual void Move(void);

	private:
		CSm2SuperElectro* mElectro;
		const SSkinArcs* mInfo;
		CSm2SkinArc* mArcs[2];
};

// Electro inside the lightning, the model "gelectro". It shows up when he is
// weak.
class CSm2ElectroBody : public CSuper
{
	public:
		CSm2ElectroBody(CSm2SuperElectro* electro, SLight* light);
		virtual ~CSm2ElectroBody(void);
		virtual void AI(void);

	private:
		CSm2SuperElectro* mElectro;
};

// The rings that throw the player back: "eshield2" round Electro and "sring"
// on the ground from a mine.
class CSm2SuperRing : public CSuper
{
	public:
		CSm2SuperRing(const char* model, const CVector* pos);
		virtual ~CSm2SuperRing(void);

	protected:
		void HitPlayer(i32 damage);

		i32 mHitPlayer;
};

class CSm2SuperShield : public CSm2SuperRing
{
	public:
		CSm2SuperShield(const CVector* pos) : CSm2SuperRing("eshield2", pos) {}
		virtual void AI(void);
};

class CSm2MineRing : public CSm2SuperRing
{
	public:
		CSm2MineRing(const CVector* pos);
		virtual void AI(void);
};

class CSm2Mine : public CGlowFlash
{
	public:
		CSm2Mine(CVector* pos);
		virtual ~CSm2Mine(void);
		virtual void Move(void);
};

// Rain in the air around a body.
class CSm2RainLine : public CGLineParticle
{
	public:
		CSm2RainLine(CBody* around);
		virtual void Move(void);
		void Follow(CBody* to, CBody* from);

	private:
		void Restart(void);

		CBody* mAround;
};

// ----------------------------------------------------------------- helpers

// @Ok
static void sayOneOf(const SLine* lines, i32 count, CVector* pos)
{
	const SLine* line = &lines[Rnd(count)];
	Redbook_XAPlayPos(line->group, line->track, pos, 0x80);
}

// @Ok
// Vector of length 1 (0x1000) from a to b.
static CVector directionTo(const CVector& a, const CVector& b)
{
	CVector way = (b - a) >> 12;
	if (!way.vx && !way.vy && !way.vz)
		way.vz = 1;
	VectorNormal(reinterpret_cast<VECTOR*>(&way), reinterpret_cast<VECTOR*>(&way));
	return way;
}

// @Ok
static CWibbly* newHeldArc(u8 blue, i32 segments, i32 width, i32 swing)
{
	CWibbly* arc = Sm2_NewArc(0xD0, 0xD0, blue, segments, width, swing, swing, 440, 110, 800, 147, 1);
	arc->mProtected = 1;
	return arc;
}

// @Ok
static void flash(CVector* pos)
{
	new CGlowFlash(pos, 5, 255, 255, 255, 1, 0x80, 100, 0,
			1, 0x28, 0, 1, 0x14, 0x18, 0x10, 0x14, 10, 10);
}

// @Ok
static void throwSparks(CSVector* direction, const CVector* pos)
{
	CSVector cone;
	cone.vx = 0x400;
	cone.vy = -0x1000;
	cone.vz = 0x400;
	Bit_SetSparkTrajectory(direction);
	Bit_SetSparkTrajectoryCone(&cone);
	Bit_SetSparkSize(1);
	Bit_SetSparkRGB(0xF7, 0xF8, 0);
	Bit_SetSparkFadeRGB(2, 2, 0);
	G_TOTALBITUSAGE = 0;
	CVector from = *pos;
	for (i32 i = 0; i < 50; i++)
		new CSpark(from, 0x40, 0x2000, 0x20);
	G_TOTALBITUSAGE = 1;
}

// ------------------------------------------------------------------ strike

// @Ok
// 0x805A0114
CSm2SuperStrike::CSm2SuperStrike(const CVector* around)
{
	this->mTime = Rnd(30) + 30;
	i32 angle = Rnd(0x1000) & 0xFFF;
	CVector side;
	side.vx = rcossin_tbl[angle].cos * 0x800;
	side.vy = 0;
	side.vz = rcossin_tbl[angle].sin * 0x800;
	this->mTo = *around + side;
	this->mTo.vy += 0x600000;
	this->mFrom = this->mTo;
	this->mFrom.vy -= 0xC00000;
	this->mDamage = Utils_GetValueFromDifficultyLevel(5, 5, 10, 15);
	this->Start();
}

// @Ok
// 0x805A02C8
CSm2SuperStrike::CSm2SuperStrike(const CVector* from, const CVector* to, i32 time, i32 damage)
{
	this->mFrom = *from;
	this->mTo = *to;
	this->mTime = time;
	this->mDamage = damage;
	this->Start();
}

// @Ok
// 0x805A036C
CSm2SuperStrike::~CSm2SuperStrike(void)
{
	delete this->mArc;
}

// @Ok
// 0x805A068C
void CSm2SuperStrike::Start(void)
{
	CVector wall;
	if (Sm2_LineToWall(&this->mFrom, &this->mTo, &wall))
	{
		this->mTo = wall;
		new CGlowFlash(&this->mTo, 5, 255, 255, 255, 0, 0x80, 100, 0,
				1, 0x28, 0, 1, 0x14, 0x18, 0x10, 0x14, 10, this->mTime ? this->mTime / 4 : 0x78);
	}
	this->mHitPlayer = 0;
	this->mLastTime = G_TIMER_RELATED;
	u8 blue = static_cast<u8>(Rnd(255));
	this->mArc = newHeldArc(blue, 8, Rnd(0x80) + 0x80, 0x40);
	this->mArc->SetEndPoints(&this->mFrom, &this->mTo);
}

// @Ok
// 0x805A0630
void CSm2SuperStrike::SetEnds(const CVector* from, const CVector* to)
{
	this->mFrom = *from;
	this->mTo = *to;
	this->mArc->SetEndPoints(&this->mFrom, &this->mTo);
}

// @Ok
// 0x805A03E8
void CSm2SuperStrike::Move(void)
{
	if (this->mTime)
	{
		i32 now = G_TIMER_RELATED;
		this->mTime -= now - this->mLastTime;
		this->mLastTime = now;
		if (this->mTime < 1)
		{
			this->mTime = 1;
			this->Die();
			return;
		}
	}
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->mHitPlayer || !this->mDamage || !player)
		return;
	CVector at;
	if (M3dColij_LineToSphere(&this->mFrom, &this->mTo, &at, player, 0, 0x1000) != player)
		return;
	this->mHitPlayer = 1;
	Sm2_HitPlayerFrom(&this->mFrom, 6, 0x15, this->mDamage);
	if (!gSuperElectro)
		return;
	gSuperElectro->PlayerWasHit();
	if (player->mHealth < 1)
		sayOneOf(gDeathLines, 4, &gSuperElectro->mPos);
	else if (!Sm2_IsVoicePlaying() && !gSuperElectro->IsGrounded() && !Rnd(3))
		sayOneOf(gStrikeLines, 2, &gSuperElectro->mPos);
}

// ---------------------------------------------------------- body lightning

// @Ok
CSm2SkinArc::CSm2SkinArc(i32 width)
	: CWibbly(gSkinColour[0], gSkinColour[1], gSkinColour[2], 1, 3, 0, width, width / 4, width / 4,
			440, 110, 800, 147)
{
	this->mTrail = 0;
	this->mHidden = 1;
	this->mProtected = 1;
	Sm2_RemoveArcCore(this);
}

// @Ok
void CSm2SkinArc::Display(void)
{
	if (!this->mHidden)
		CWibbly::Display();
}

// @Ok
// 0x805A5410
CSm2SkinArcs::CSm2SkinArcs(CSm2SuperElectro* electro, const SSkinArcs* info)
{
	this->mElectro = electro;
	this->mInfo = info;
	this->mProtected = 1;
	for (i32 i = 0; i < 2; i++)
	{
		this->mArcs[i] = 0;
		if (i >= info->count)
			continue;
		i32 width = (i ? info->width * 2 : info->width) + Rnd(info->range) - info->range / 2;
		CSm2SkinArc* arc = new CSm2SkinArc(width);
		arc->SetEndPoints(&electro->mPos, &electro->mPos);
		this->mArcs[i] = arc;
	}
}

// @Ok
// 0x805A55F4
CSm2SkinArcs::~CSm2SkinArcs(void)
{
	delete this->mArcs[0];
	delete this->mArcs[1];
}

// @Ok
static u8 shade(i32 value, i32 length)
{
	value += Rnd(length / 4) - length / 8;
	return static_cast<u8>(value < 0 ? 0 : value > 255 ? 255 : value);
}

// @Ok
// 0x805A56AC. The arcs get fewer when his health goes down.
void CSm2SkinArcs::Move(void)
{
	CSm2SuperElectro* electro = this->mElectro;
	CVector* from = &electro->mParts[this->mInfo->part];
	CVector* to = &electro->mParts[this->mInfo->parent];
	i32 shown = electro->mScale.vx == 0x1000 && !electro->IsGrounded();
	for (i32 i = 0; i < this->mInfo->count; i++)
	{
		CSm2SkinArc* arc = this->mArcs[i];
		arc->mHidden = 1;
		if (shown)
			arc->mHidden = electro->mHealth * 50 / electro->mMaxHealth < Rnd(100);
		if (arc->mHidden)
			continue;
		if (Rnd(100) != 1)
		{
			Sm2_SetArcEnds(arc, from, to);
			continue;
		}
		const u8* c = Rnd(3) == 2 ? gSkinColourB : gSkinColour;
		i32 length = M3dMaths_SquareRoot0(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
		u8 r = shade(c[0], length);
		u8 g = shade(c[1], length);
		u8 b = shade(c[2], length);
		arc->SetRGB(r, g, b);
		arc->SetEndPoints(from, to);
	}
	if (!electro->IsGrounded()
		&& Rnd(100) < this->mInfo->glow * electro->mHealth / electro->mMaxHealth)
	{
		new CGlowFlash(from, 5, 255, 255, 255, 1, 0x80, 100, 0,
				1, 0x28, 0, 1, 10, 12, 8, 10, 10, 4);
	}
}

// ---------------------------------------------------------- body in the arcs

// @Ok
// 0x805A0894
CSm2ElectroBody::CSm2ElectroBody(CSm2SuperElectro* electro, SLight* light)
{
	this->mElectro = electro;
	this->InitItem("gelectro");
	this->mpLight = light;
	this->mFlags |= 0x480;
	this->mPos = electro->mPos;
	this->mAngles = electro->mAngles;
	this->AttachTo(&MiscList);
	this->mType = 0;
	this->mRMinor = 0;
	this->mCBodyFlags &= ~2;
}

// @Ok
// 0x805A0948
CSm2ElectroBody::~CSm2ElectroBody(void)
{
	this->DeleteFrom(&MiscList);
}

// @Ok
// 0x805A09AC
void CSm2ElectroBody::AI(void)
{
	CSm2SuperElectro* electro = this->mElectro;
	this->mFlags &= ~(FLAG_SEE_THROUGH | FLAG_HIDDEN);
	if (electro->IsGrounded())
	{
		if (!Rnd(2))
			this->mFlags |= FLAG_SEE_THROUGH;
	}
	else if (electro->mHealth >= 1)
	{
		this->mFlags |= electro->mHealth < Rnd(electro->mMaxHealth / 4)
			? FLAG_SEE_THROUGH : FLAG_HIDDEN;
	}

	this->mPos = electro->mPos;
	this->mAngles = electro->mAngles;
	this->mScale = electro->mScale;
	this->mFlags = (this->mFlags & ~0x200) | (electro->mFlags & 0x200);
	this->mNumFrames = electro->mNumFrames;
	this->mAnimMode = electro->mAnimMode;
	this->mAnimDir = electro->mAnimDir;
	this->mFrame = electro->mFrame;
	this->mTargetFrame = electro->mTargetFrame;
	this->mFrameFrac = electro->mFrameFrac;
	this->mAnimFinished = electro->mAnimFinished;
	if (!(this->mFlags & FLAG_HIDDEN))
		M3d_BuildTransform(this);
}

// ------------------------------------------------------------------- rings

// @Ok
CSm2SuperRing::CSm2SuperRing(const char* model, const CVector* pos)
{
	this->InitItem(model);
	this->AttachTo(&MiscList);
	this->mRMinor = 5;
	this->mPos = *pos;
	this->mFlags |= 0x200;
	this->mCBodyFlags &= ~0x10;
	this->mScale.vx = 0x100;
	this->mScale.vy = 0x100;
	this->mScale.vz = 0x100;
	this->mHitPlayer = 0;
}

// @Ok
CSm2SuperRing::~CSm2SuperRing(void)
{
	this->DeleteFrom(&MiscList);
}

// @Ok
void CSm2SuperRing::HitPlayer(i32 damage)
{
	if (G_CURRENTSUIT == SUIT_NO_SHOCK)
		damage >>= 1;
	Sm2_HitPlayerFrom(&this->mPos, 0xE, 0x1E, damage);
	this->mHitPlayer = 1;
}

// @Ok
// 0x805A0CCC
void CSm2SuperShield::AI(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->mScale.vx > 0x5000)
	{
		this->Die();
	}
	else
	{
		this->mScale.vx += 0x1000;
		this->mScale.vy += 0x1000;
		this->mScale.vz += 0x1000;
		if (!this->mHitPlayer && player && Utils_CrapDist(this->mPos, player->mPos)
				< static_cast<u32>((this->mScale.vx * 25) >> 9))
		{
			if (player->field_8E8 || player->field_8E9)
				player->KnockSpideyFromCrawlPosition();
			this->HitPlayer(Utils_GetValueFromDifficultyLevel(10, 15, 20, 25));
			player->mVel.vy = -0x2D000;
			throwSparks(&player->mAngles, &player->mPos);
			if (gSuperElectro)
			{
				gSuperElectro->PlayerWasHit();
				if (player->mHealth < 1)
					sayOneOf(gDeathLines, 4, &gSuperElectro->mPos);
				else if (!Sm2_IsVoicePlaying() && !Rnd(2))
					sayOneOf(gRingLines, 3, &gSuperElectro->mPos);
			}
		}
	}
	M3d_PreprocessWibblyTextures(this->mRegion);
	M3d_BuildTransform(this);
}

// @Ok
// 0x805A1090
CSm2MineRing::CSm2MineRing(const CVector* pos)
	: CSm2SuperRing("sring", pos)
{
	this->mScale.vy = 0x200;
}

// @Ok
// 0x805A11B8
void CSm2MineRing::AI(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (this->mScale.vx > 0x4000)
	{
		this->Die();
	}
	else
	{
		this->mScale.vx += 0x1000;
		this->mScale.vz += 0x1000;
		if (!this->mHitPlayer && player
			&& Utils_CrapXZDist(this->mPos, player->mPos)
				< static_cast<u32>((this->mScale.vx * 25) >> 9)
			&& my_abs(this->mPos.vy - player->mPos.vy) <= 0x95FFF)
		{
			this->HitPlayer(Utils_GetValueFromDifficultyLevel(5, 8, 10, 12));
			if (gSuperElectro && player->mHealth < 1)
			{
				sayOneOf(gDeathLines, 4, &this->mPos);
			}
			else if (gSuperElectro && !Sm2_IsVoicePlaying() && !gSuperElectro->mSaidRingLine)
			{
				Redbook_XAPlay(26, 11, 0x80);
				gSuperElectro->mSaidRingLine = 1;
			}
		}
	}
	M3d_PreprocessWibblyTextures(this->mRegion);
	M3d_BuildTransform(this);
}

// ------------------------------------------------------------------- mines

// @Ok
// 0x805A1484
CSm2Mine::CSm2Mine(CVector* pos)
	: CGlowFlash(pos, 3, 255, 255, 255, 0, 0x80, 100, 0,
			0, 0x28, 0, 0, 0x14, 0x18, 0x10, 0x14, 0, 900)
{
	if (gSuperElectro)
		gSuperElectro->mMines++;
}

// @Ok
// 0x805A1534
CSm2Mine::~CSm2Mine(void)
{
	if (gSuperElectro)
		gSuperElectro->mMines--;
}

// @Ok
// 0x805A15A8
void CSm2Mine::Move(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!player || Utils_CrapDist(this->mPos, player->mPos) >= 500)
	{
		CGlowFlash::Move();
		return;
	}
	SFX_PlayPos(0x8323, &this->mPos, 0);
	new CGlowFlash(&this->mPos, 5, 255, 255, 255, 1, 0x80, 100, 0,
			1, 0x80, 0, 1, 0x80, 0x18, 0x60, 0x14, 10, 10);
	new CSm2MineRing(&this->mPos);
	this->Die();
}

// -------------------------------------------------------------------- rain

static CVector gNoVector(0, 0, 0);

// @Ok
// 0x805A16B0
CSm2RainLine::CSm2RainLine(CBody* around)
	: CGLineParticle(gNoVector, gNoVector, 0, 0)
{
	this->mAround = around;
	this->Restart();
	this->mEnd = this->mStart;
	this->mLifetime = static_cast<u16>(Rnd(this->mLifetime));
	i32 speed = Rnd(20) + 60;
	this->mVel.vx = speed * 0x400;
	this->mVel.vy = speed * 0xC00;
	this->mVel.vz = 0;
	this->SetRGB0(125, 125, 125);
	this->SetRGB1(50, 50, 125);
}

// @Ok
// 0x805A17B0
void CSm2RainLine::Restart(void)
{
	i32 x = Rnd(6000);
	i32 z = Rnd(6000);
	this->mStart.vx = this->mAround->mPos.vx + (x - 3000) * 0x1000;
	this->mStart.vy = this->mAround->mPos.vy - 0x5DC000;
	this->mStart.vz = this->mAround->mPos.vz + (z - 3000) * 0x1000;
	this->mDead = 0;
	this->mAge = 0;
	this->field_5C = G_TIMER_RELATED;
	this->mLifetime = static_cast<u16>(Rnd(8) + 45);
}

// @Ok
// 0x805A185C
void CSm2RainLine::Move(void)
{
	CGLineParticle::Move();
	if (this->mDead)
	{
		this->Restart();
		this->mEnd = this->mStart;
	}
}

// @Ok
// 0x805A18B0
void CSm2RainLine::Follow(CBody* to, CBody* from)
{
	this->mStart += to->mPos - from->mPos;
	this->mAround = to;
}

// ----------------------------------------------------------- Super Electro

// @Ok
// 0x805A1A1C
CSm2SuperElectro::CSm2SuperElectro(i16* pData, i32 node)
{
	this->InitItem("selectro");
	this->field_194 = 0xE00000;
	i16* p = this->SquirtAngles(this->SquirtPos(pData));
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->mType = SUPER_ELECTRO;
	// the PS1 module writes over the default light of all models
	Sm2_SetLight(&this->mLight, gLightDirections, gLightColours, 3000, 3000, 400);
	this->mpLight = &this->mLight;
	this->mFlags |= 0x480;
	this->field_216 = 0x20;
	this->field_21E = 100;
	this->mRMinor = 100;
	this->mPushVal = 0x40;
	this->field_1F4 = node;
	this->mNode = static_cast<i16>(node);
	this->field_230 = 0;
	this->field_2A8 |= 1;
	this->mFric.vx = 12;
	this->mFric.vy = 12;
	this->mFric.vz = 12;
	this->mMaxHealth = Utils_GetValueFromDifficultyLevel(600, 700, 850, 1000);
	this->mHealth = static_cast<i16>(this->mMaxHealth);
	gBossRelated = reinterpret_cast<i32>(this);
	gSuperElectro = this;

	i32 i;
	for (i = 0; i < PARTS; i++)
		this->mParts[i] = this->mPos;
	for (i = 0; i < SKIN_PARTS; i++)
		this->mSkin[i] = new CSm2SkinArcs(this, &gSkin[i]);

	this->mChargeNode = *p++;
	this->mDeathNode = *p++;
	this->mPillarHitNode = *p++;
	this->mChargeEndNode = *p++;
	this->mBrokenNode = *p++;
	for (i = 0; i < 4; i++)
		this->mPillars[i] = *p++;
	this->mPlayerHitNode = *p++;
	this->mScript = p;

	Panel_CreateHealthBar(this, SUPER_ELECTRO);
	this->mBody = new CSm2ElectroBody(this, &this->mLight);
	this->mHover = 180;
	this->SetState(STATE_INIT);
}

// @Ok
// 0x805A1C84
CSm2SuperElectro::~CSm2SuperElectro(void)
{
	SFX_Stop(this->mRainSound);
	SFX_Stop(this->mSound);
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	Panel_DestroyHealthBar();
	i32 i;
	for (i = 0; i < 3; i++)
	{
		delete this->mChargeArcs[i];
		delete this->mTeleportArcs[i];
	}
	delete this->mGroundArc;
	delete this->mClawArc;
	for (i = 0; i < SKIN_PARTS; i++)
		delete this->mSkin[i];
	delete this->mBody;
	gBossRelated = 0;
	gSuperElectro = 0;
	Sm2_SetBossHurt(0);
}

// @Ok
void CSm2SuperElectro::SetState(i32 state)
{
	this->field_31C.bothFlags = state;
	this->dumbAssPad = 0;
}

// @Ok
// 0x805A5380
void CSm2SuperElectro::PlayAnim(i32 anim)
{
	this->RunAnim(anim, 0, -1);
	this->mBody->RunAnim(anim, 0, -1);
}

// @Ok
void CSm2SuperElectro::LookAt(CBody* body, CVector* pos)
{
	new CAIProc_LookAt(this, body, pos, 0, 0x37, 0x10);
}

// @Ok
// Every hit on the player makes the attack from close by come sooner.
void CSm2SuperElectro::PlayerWasHit(void)
{
	Trig_SendPulseToNode(this->mPlayerHitNode);
	this->mHits++;
}

// @Ok
void CSm2SuperElectro::MoveBySpeed(void)
{
	this->mPos += this->mVel * this->field_80;
}

// @Ok
// 0x805A2738
void CSm2SuperElectro::AI(void)
{
	i32 i;
	this->RunTimer(&this->mHurtTime);
	Sm2_SetBossHurt(this->mHurtTime > 0);
	if (this->mInputFlags & 1)
	{
		// the generators that feed him are gone
		this->mInputFlags &= ~1;
		if (this->mCharge < CHARGE_BROKEN)
			this->mCharge = CHARGE_BROKEN;
	}
	this->ShowThroughPlatforms();

	switch (this->field_31C.bothFlags)
	{
		case STATE_INIT:
			for (i = 0; i < RAIN_LINES; i++)
				this->mRain[i] = new CSm2RainLine(G_MECHLIST_PLAYER);
			this->mRainSound = SFX_Play(0x806A, 0x2000, 0);
			this->SetState(STATE_SCRIPT);
			break;
		case STATE_SCRIPT: this->Script(); break;
		case STATE_WAIT: this->Wait(); break;
		case STATE_RING: this->Ring(); break;
		case STATE_CLAW: this->Claw(); break;
		case STATE_MINES: this->Mines(); break;
		case STATE_BOLT: this->Bolt(); break;
		case STATE_TELEPORT: this->Teleport(); break;
		case STATE_GROUNDED: this->Grounded(); break;
		case STATE_RECHARGE: this->Recharge(); break;
		case STATE_THROWN_OUT: this->ThrownOut(); break;
		case STATE_DIE: this->Dying(); break;
		case STATE_CHOOSE: this->Choose(); break;
	}

	for (i = 0; i < SKIN_PARTS; i++)
		Sm2_HookPosition(&this->mParts[gSkin[i].part], this, gSkin[i].part);
	Sm2_HookPosition(&this->mParts[0], this, 0);

	// 0x805A2DCC
	if (this->field_31C.bothFlags == STATE_WAIT || this->field_31C.bothFlags == STATE_BOLT)
	{
		this->mBob = (this->mBob + this->field_80 * 0x40) & 0xFFF;
		this->mPos.vy += rcossin_tbl[this->mBob].sin * 4;
	}

	this->ReadMessages();
	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}
	M3d_PreprocessWibblyTextures(this->mRegion);
	M3d_BuildTransform(this);
}

// @Ok
// 0x805A29B8. Only a hit on one of the pillars makes him weak for a while,
// before that everybody who touches him gets a shock.
i32 CSm2SuperElectro::Hit(SHitInfo* hit)
{
	if (this->field_31C.bothFlags == STATE_DIE)
		return 1;
	i32 kind = Sm2_BossHitKind(hit);
	i32 web = kind == SM2_HIT_WEB || kind == SM2_HIT_DOME;
	if (!this->mVulnerable)
	{
		if (!web)
			this->Shock(-1);
		return 1;
	}

	SFX_PlayPos(0x8320, &this->mPos, 0);
	this->mHurtTime = 60;
	if (web)
	{
		this->field_1F8 = 0;
		this->mVel = hit->field_C * 50;
	}
	if (hit->field_0 & 4)
		this->mHealth = static_cast<i16>(this->mHealth - hit->field_8);
	if (this->mHealth < 1)
	{
		this->mHealth = 0;
		this->SetState(STATE_DIE);
	}
	else if (!Sm2_IsVoicePlaying() && this->mHealth < this->mMaxHealth / 4 && !Rnd(2))
	{
		const SLine* line = &gPainLines[Rnd(3)];
		Redbook_XAPlay(line->group, line->track, 0x80);
	}
	return 1;
}

// @Ok
// 0x805A2B80
u8 CSm2SuperElectro::TugImpulse(CVector*, CVector* direction, CVector* path)
{
	if (path)
		Mem_Delete(path);
	if (this->mVulnerable)
	{
		this->field_1F8 = 0;
		this->mVel = *direction;
	}
	return 1;
}

// @Ok
// 0x805A2BEC
void CSm2SuperElectro::ReadMessages(void)
{
	if (!this->pMessage)
		return;
	i32 state = this->field_31C.bothFlags;
	for (CMessage* message = this->pMessage; message; message = message->mNext)
	{
		switch (message->field_14)
		{
			case MESSAGE_WEBBED:
			case MESSAGE_TRAPPED:
				if (state != STATE_GROUNDED && state != STATE_DIE)
					this->Shock(-1);
				if (message->field_14 == MESSAGE_TRAPPED)
					new CMessage(this, this, MESSAGE_BURST_YANK_WEB, 0);
				new CMessage(this, this, MESSAGE_BURST_WEB, 0);
				break;
			case MESSAGE_BURST_WEB:
				Sm2_BurstWeb(&this->field_104);
				break;
			case MESSAGE_BURST_YANK_WEB:
				Sm2_BurstWeb(&this->field_10C);
				break;
		}
		message->field_10 |= 1;
	}
	this->CleanUpMessages(0, 0);
}

// @Ok
// 0x805A2E2C. The player touched him.
void CSm2SuperElectro::Shock(i32 damage)
{
	if (damage == -1)
		damage = Utils_GetValueFromDifficultyLevel(3, 5, 5, 8);
	Sm2_HitPlayerFrom(&this->mPos, 6, 0x15, damage);
	if (G_MECHLIST_PLAYER->mHealth < 1)
	{
		sayOneOf(gDeathLines, 4, &this->mPos);
		return;
	}
	if (Sm2_IsVoicePlaying() || this->IsGrounded())
		return;
	if (!this->mSaidTouchLine)
	{
		Redbook_XAPlay(26, 5, 100);
		this->mSaidTouchLine = 1;
	}
	else if (!Rnd(2))
	{
		sayOneOf(gTouchLines, 4, &this->mPos);
	}
}

// @Ok
// 0x805A3C98. The platform between the camera and him or the player becomes
// see through.
void CSm2SuperElectro::ShowThroughPlatforms(void)
{
	if (this->RunTimer(&this->mViewTime))
		return;
	this->mViewTime = 30;
	for (CItem* item = G_ENVIRONMENTAL_OBJECT_LIST; item; item = item->mNextItem)
	{
		if (item->mType == PLATFORM)
			item->mFlags &= ~FLAG_SEE_THROUGH;
	}
	CVector goals[2];
	goals[0] = this->mPos;
	goals[1] = G_MECHLIST_PLAYER->mPos;
	for (i32 i = 0; i < 2; i++)
	{
		SLineInfo line;
		memset(&line, 0, sizeof(line));
		line.StartCoords = G_CAMERA_LIST->mPos;
		line.EndCoords = goals[i];
		M3dColij_InitLineInfo(&line);
		M3dZone_LineToItem(&line, 1);
		if (line.pItem && line.pItem->mType == PLATFORM)
		{
			line.pItem->mFlags |= FLAG_SEE_THROUGH;
			return;
		}
	}
}

// ------------------------------------------------------------------ script

// @Ok
// 0x805A26B4 and 0x805A202C
void CSm2SuperElectro::Script(void)
{
	if (this->dumbAssPad == 0)
	{
		this->mInScript = 1;
		this->mCommand = 0;
		this->mCBodyFlags &= ~0x10;
		this->NextStep();
	}
	if (*reinterpret_cast<i32*>(0x0060CFC4))
	{
		// the scene is skipped
		this->mInScript = 0;
		for (i32 i = 0; i < 3; i++)
		{
			delete this->mTeleportArcs[i];
			this->mTeleportArcs[i] = 0;
		}
	}
	if (!this->mInScript)
	{
		this->mCBodyFlags |= 0x10;
		this->SetState(STATE_CHOOSE);
		return;
	}

	this->mScriptTime += this->field_80;
	if (!this->mCommand)
		this->NextCommand();
	if (!this->mCommand)
		return;

	// the command is one of the attacks and has its own step
	i32 step = this->dumbAssPad;
	this->dumbAssPad = this->mCommandStep;
	if (this->mCommand == SCRIPT_TELEPORT)
	{
		this->mFromScale = 0x1000;
		this->mToScale = 0x1000;
		this->mAfterTeleport = STATE_CHOOSE;
		this->Teleport();
	}
	else
	{
		this->Bolt();
	}
	if (this->field_31C.bothFlags == STATE_GROUNDED)
	{
		// his own bolt hit a pillar, the fight starts at once
		this->mInScript = 0;
		this->mCBodyFlags |= 0x10;
		return;
	}
	this->mCommandStep = this->dumbAssPad;
	this->dumbAssPad = step;
	if (this->field_31C.bothFlags == STATE_CHOOSE)
	{
		this->field_31C.bothFlags = STATE_SCRIPT;
		this->mCommand = 0;
		this->NextCommand();
	}
}

// @Ok
void CSm2SuperElectro::NextCommand(void)
{
	while (!this->mCommand && this->mInScript)
	{
		if (this->mScript[0] != -1 && this->mScriptTime < this->mScript[0])
			return;
		this->mScriptTime = 0;
		i32 command = this->mScript[1];
		this->mScript += 2;
		switch (command)
		{
			case SCRIPT_PLACE:
				Trig_GetPosition(&this->mPos, *this->mScript++);
				break;
			case SCRIPT_TELEPORT:
				Trig_GetPosition(&this->field_240, *this->mScript);
				// the second value is the speed the PS1 code reads and never uses
				this->mScript += 2;
				this->mCommand = command;
				this->mCommandStep = 0;
				break;
			case SCRIPT_BOLT:
				this->mCommand = command;
				this->mCommandStep = 0;
				break;
			default:
				this->mInScript = 0;
				break;
		}
	}
}

// ---------------------------------------------------------------- movement

// @Ok
// 0x805A3028
i32 CSm2SuperElectro::PickPlaceNearPlayer(i32 distance)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	i32 angle = Rnd(0x1000) & 0xFFF;
	this->field_240.vx = player->mPos.vx + rcossin_tbl[angle].cos * distance;
	this->field_240.vz = player->mPos.vz + rcossin_tbl[angle].sin * distance;
	this->field_240.vy = player->mPos.vy
		- ((this->field_21E - player->field_EA8 + this->mHover) << 12);
	return Utils_GetGroundHeight(&this->field_240, 0, 0x1000, 0) != -1;
}

// @Ok
void CSm2SuperElectro::TeleportTo(i32 next, i32 fromScale, i32 toScale)
{
	this->mFromScale = fromScale;
	this->mToScale = toScale;
	this->mAfterTeleport = next;
	this->SetState(STATE_TELEPORT);
}

// @Ok
// 0x805A404C
void CSm2SuperElectro::TeleportNearPlayer(void)
{
	if (this->PickPlaceNearPlayer(450))
		this->TeleportTo(STATE_CHOOSE, 0x1000, 0x1000);
	else
		this->SetState(STATE_CHOOSE);
}

// @Ok
// 0x805A40A8
void CSm2SuperElectro::TeleportToCharger(void)
{
	Trig_GetPosition(&this->field_240, this->mChargeNode);
	Trig_SendPulseToNode(this->mChargeNode);
	this->TeleportTo(STATE_RECHARGE, 0x1000, 0x1000);
}

// @Ok
// 0x805A4100
void CSm2SuperElectro::TeleportToPillar(void)
{
	i32 best = 100000000;
	this->mPillar = 0;
	for (i32 i = 0; i < 4; i++)
	{
		CVector pos;
		Trig_GetPosition(&pos, this->mPillars[i]);
		i32 dist = Utils_CrapXZDist(this->mPos, pos);
		if (dist < best)
		{
			best = dist;
			this->mPillar = i;
		}
	}
	Trig_GetPosition(&this->field_240, this->mPillars[this->mPillar]);
	this->TeleportTo(STATE_MINES, 0x1000, 0x400);
}

// @Ok
// 0x805A41E0
void CSm2SuperElectro::TeleportToPlayer(void)
{
	this->mHover = 0;
	if (this->PickPlaceNearPlayer(120))
		this->TeleportTo(STATE_CLAW, 0x1000, 0x1000);
	else
		this->SetState(STATE_CHOOSE);
}

// @Ok
// 0x805A4234
void CSm2SuperElectro::Teleport(void)
{
	i32 i;
	i32 scale = this->mScale.vx;
	switch (this->dumbAssPad)
	{
		case 0:
			for (i = 0; i < 3; i++)
			{
				delete this->mTeleportArcs[i];
				this->mTeleportArcs[i] = newHeldArc(0x30, 5, 0x80, 0x20);
				this->mTeleportArcs[i]->SetEndPoints(&this->mPos, &this->field_240);
			}
			flash(&this->mPos);
			flash(&this->field_240);
			this->mFlags |= 0x200;
			scale = this->mFromScale;
			SFX_PlayPos(0x8322, &this->field_240, 0);
			this->NextStep();
			break;
		case 1:
			scale -= this->field_80 * 0x100;
			if (scale < 0x400)
			{
				this->mPos = this->field_240;
				scale = 0x400;
				this->PlayAnim(0);
				this->NextStep();
			}
			break;
		case 2:
			scale += this->field_80 * 0x100;
			if (scale < this->mToScale)
				break;
			scale = this->mToScale;
			if (scale == 0x1000)
				this->mFlags &= ~0x200;
			for (i = 0; i < 3; i++)
			{
				delete this->mTeleportArcs[i];
				this->mTeleportArcs[i] = 0;
			}
			this->SetState(this->mAfterTeleport);
			break;
	}
	this->mScale.vx = static_cast<i16>(scale);
	this->mScale.vy = static_cast<i16>(scale);
	this->mScale.vz = static_cast<i16>(scale);
}

// ----------------------------------------------------------------- attacks

// @Ok
// 0x805A5248
void CSm2SuperElectro::Choose(void)
{
	if (this->mHealth < this->mMaxHealth / 2 && this->mCharge < CHARGE_OVER)
	{
		this->mTurn = 0;
		this->TeleportToCharger();
		return;
	}
	if (this->mHits > 3)
	{
		this->mHits = 0;
		this->mTurn = 0;
		this->TeleportToPlayer();
		return;
	}
	switch (this->mTurn++)
	{
		case 0:
			this->TeleportNearPlayer();
			break;
		case 1:
		case 3:
			this->SetState(STATE_WAIT);
			break;
		case 2:
			this->SetState(Rnd(100) < 30 ? STATE_RING : STATE_BOLT);
			break;
		default:
			this->SetState(Rnd(100) < 30 ? STATE_RING : STATE_BOLT);
			this->mTurn = 0;
			break;
	}
}

// @Ok
// 0x805A30F4
void CSm2SuperElectro::Wait(void)
{
	if (this->dumbAssPad == 0)
	{
		this->PlayAnim(0);
		this->field_1F8 = 60;
		this->mFlags |= 4;
		this->ApplyPose(gPose);
		this->NextStep();
	}
	else if (!this->RunTimer(&this->field_1F8))
	{
		this->mFlags &= ~4;
		this->SetState(STATE_CHOOSE);
	}
	else
	{
		CSVector aim;
		aim.vx = 0;
		aim.vy = 0;
		aim.vz = 0;
		Utils_CalcAim(&aim, &this->mPos, &G_MECHLIST_PLAYER->mPos);
		this->YawTowards(aim.vy, 0x37);
	}
}

// @Ok
// 0x805A31C8. Sparks all round, then a shield that grows.
void CSm2SuperElectro::Ring(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->PlayAnim(5);
			this->NextStep();
			break;
		case 1:
			if (this->mFrame < 0x14)
				break;
			this->field_1F8 = 60;
			SFX_PlayPos(0x8071, &this->mPos, 0);
			this->NextStep();
			break;
		case 2:
		{
			this->mFrame = 0x14;
			CVector end;
			end.vx = Rnd(0x7FFF) - 0x3FFF;
			end.vy = Rnd(0x7FFF) - 0x3FFF;
			end.vz = Rnd(0x7FFF) - 0x3FFF;
			VectorNormal(reinterpret_cast<VECTOR*>(&end), reinterpret_cast<VECTOR*>(&end));
			end *= 0x800;
			end += this->mPos;
			new CSm2SuperStrike(&this->mParts[PART_CHEST], &end, 10, 1);
			if (!this->RunTimer(&this->field_1F8))
				this->NextStep();
			break;
		}
		case 3:
			if (!this->mAnimFinished)
				break;
			SFX_PlayPos(0x8327, &this->mPos, 0);
			new CGlowFlash(&this->mPos, 5, 255, 255, 255, 1, 0x80, 100, 0,
					1, 0x80, 0, 1, 0x100, 0x18, 0xC0, 0x14, 10, 10);
			new CSm2SuperShield(&this->mParts[PART_CHEST]);
			this->PlayAnim(6);
			this->NextStep();
			break;
		case 4:
			if (this->mAnimFinished)
				this->SetState(STATE_CHOOSE);
			break;
	}
}

// @Ok
// The blade of 0x805A3420 grows out of the hand while he lifts it.
void CSm2SuperElectro::HoldClaw(void)
{
	CVector hand, a, b;
	Sm2_HookPosition(&a, this, PART_CLAW_A);
	Sm2_HookPosition(&b, this, PART_CLAW_B);
	Sm2_HookPosition(&hand, this, PART_HAND);
	if (!this->mClawArc)
	{
		this->mClawArc = Sm2_NewArc(0xF0, 0xF0, 0x80, 5, 0x10, 8, 8, 440, 110, 800, 147, 1);
		this->mClawArc->mProtected = 1;
		flash(&hand);
	}
	i32 done = this->mFrame - 15;
	i32 all = this->mNumFrames - 15;
	if (all < 1)
		all = 1;
	a = (a - hand) * done / all + hand;
	b = (b - hand) * done / all + hand;
	this->mClawArc->SetEndPoints(&a, &b);
}

// @Ok
// 0x805A3420
void CSm2SuperElectro::Claw(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	switch (this->dumbAssPad)
	{
		case 0:
			this->PlayAnim(7);
			this->LookAt(player, 0);
			this->NextStep();
			break;
		case 1:
			if (!this->mAnimFinished)
			{
				if (this->mFrame >= 0x10)
					this->HoldClaw();
				break;
			}
			if (Utils_CrapXZDist(this->mPos, player->mPos) > 150)
			{
				this->dumbAssPad = 3;
				break;
			}
			this->PlayAnim(8);
			if (!Sm2_IsVoicePlaying())
			{
				if (!this->mSaidClawLine)
				{
					Redbook_XAPlay(26, 12, 0x80);
					this->mSaidClawLine = 1;
				}
				else
				{
					sayOneOf(gClawLines, 3, &this->mPos);
				}
			}
			this->NextStep();
			break;
		case 2:
		{
			CVector a, b;
			Sm2_HookPosition(&a, this, PART_CLAW_A);
			Sm2_HookPosition(&b, this, PART_CLAW_B);
			if (this->mClawArc)
				this->mClawArc->SetEndPoints(&a, &b);
			SHook hook;
			memset(&hook, 0, sizeof(hook));
			if (Web_CollideWithSuper(player, &a, &b, &hook, 0x1000))
				this->Shock(Utils_GetValueFromDifficultyLevel(10, 10, 15, 20));
			if (this->mAnimFinished)
				this->NextStep();
			break;
		}
		case 3:
			this->mHover = 180;
			if (!this->PickPlaceNearPlayer(450))
				break;
			delete this->mClawArc;
			this->mClawArc = 0;
			this->TeleportTo(STATE_CHOOSE, 0x1000, 0x1000);
			break;
	}
}

// @Ok
// 0x805A398C. He sits in one of the pillars and drops mines around it.
void CSm2SuperElectro::Mines(void)
{
	if (this->dumbAssPad == 0)
	{
		// half of the glows go, so there is room for new mines
		for (CBit* glow = G_GLOW_LIST; glow; glow = glow->mNext)
		{
			if (Rnd(2))
				glow->Die();
		}
		this->field_1F8 = 180;
		SFX_PlayPos(0x8071, &this->mPos, 0);
		if (!Sm2_IsVoicePlaying() && !Rnd(2))
			sayOneOf(gMineLines, 2, &this->mPos);
		this->NextStep();
		return;
	}
	if (!this->RunTimer(&this->field_1F8))
	{
		if (this->PickPlaceNearPlayer(450))
			this->TeleportTo(STATE_CHOOSE, 0x400, 0x1000);
		return;
	}
	if (this->mMines >= 16)
		return;
	CVector from;
	Trig_GetPosition(&from, this->mPillars[this->mPillar]);
	CVector mine;
	mine.vx = (Rnd(0x1000) - 0x800) << 12;
	mine.vy = 0;
	mine.vz = (Rnd(0x1000) - 0x800) << 12;
	mine += from;
	i32 ground = Utils_GetGroundHeight(&mine, 0x400, 0x400, 0);
	if (ground == -1)
		return;
	mine.vy = ground - 0x5000;
	new CSm2SuperStrike(&from, &mine, 10, 1);
	new CSm2Mine(&mine);
}

// @Ok
// 0x805A3BE0. A platform with the pillar flag stops the bolt.
i32 CSm2SuperElectro::HitsPillar(void)
{
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = this->mPos;
	line.EndCoords = this->field_240;
	M3dColij_InitLineInfo(&line);
	M3dZone_LineToItem(&line, 1);
	if (!line.pItem || line.pItem->mType != PLATFORM
		|| !(static_cast<CPlatform*>(line.pItem)->field_218 & 0x10))
		return 0;
	this->field_240 = line.Position;
	return 1;
}

// @Ok
// 0x805A3E00
void CSm2SuperElectro::Bolt(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->PlayAnim(1);
			if (this->mInScript)
				Sm2_HookPosition(&this->field_240, G_MECHLIST_PLAYER, 0x11);
			else
				this->field_240 = G_MECHLIST_PLAYER->mPos;
			this->LookAt(0, &this->field_240);
			this->NextStep();
			break;
		case 1:
		{
			if (this->mFrame < 0x14)
				break;
			SFX_PlayPos(0x8321, &this->mPos, 0);
			this->field_1F8 = 60;
			this->mFrame = 0x14;
			CVector hand;
			Sm2_HookPosition(&hand, this, PART_HAND);
			this->field_240 = directionTo(hand, this->field_240) * 0x800 + hand;
			if (this->HitsPillar())
			{
				this->SetState(STATE_GROUNDED);
				break;
			}
			new CSm2SuperStrike(&hand, &this->field_240, 60,
					Utils_GetValueFromDifficultyLevel(10, 10, 15, 20));
			this->NextStep();
			break;
		}
		case 2:
			this->mFrame = 0x14;
			if (!this->RunTimer(&this->field_1F8))
				this->NextStep();
			break;
		case 3:
			if (this->mAnimFinished)
				this->SetState(STATE_CHOOSE);
			break;
	}
}

// ------------------------------------------------------------- weak phases

// @Ok
// 0x805A45F8. His bolt hit a pillar: he is stuck to it and can be hurt.
void CSm2SuperElectro::Grounded(void)
{
	i32 ground;
	switch (this->dumbAssPad)
	{
		case 0:
			this->mHits = 0;
			this->mFlags |= FLAG_HIDDEN;
			Trig_SendPulseToNode(this->mPillarHitNode);
			this->PlayAnim(2);
			this->mGroundArc = new CSm2SuperStrike(&this->mParts[PART_CHEST], &this->field_240, 0,
					Utils_GetValueFromDifficultyLevel(0, 0, 0, 15));
			this->mGroundArc->mProtected = 1;
			ground = Utils_GetGroundHeight(&this->mPos, 0, 0x800, 0);
			if (ground == -1)
				ground = G_MECHLIST_PLAYER->mPos.vy;
			this->mVel.vx = 0;
			this->mVel.vy = (ground - (this->field_21E << 12) - this->mPos.vy) / 12;
			this->mVel.vz = 0;
			this->NextStep();
			break;
		case 1:
			if (!this->mAnimFinished)
			{
				this->MoveBySpeed();
				this->mGroundArc->SetEnds(&this->mParts[PART_CHEST], &this->field_240);
				break;
			}
			this->mVulnerable = 1;
			this->mVel.vx = 0;
			this->mVel.vy = 0;
			this->mVel.vz = 0;
			this->field_1F8 = Utils_GetValueFromDifficultyLevel(600, 420, 300, 240);
			ground = Utils_GetGroundHeight(&this->mPos, 0x800, 0x800, 0);
			if (ground == -1)
				ground = G_MECHLIST_PLAYER->mPos.vy;
			this->mPos.vy = ground - (this->field_21E << 12);
			this->CycleAnim(3, 1);
			this->mBody->CycleAnim(3, 1);
			this->mSound = SFX_PlayPos(0x8324, &this->mPos, 0);
			this->NextStep();
			break;
		case 2:
			this->mGroundArc->SetEnds(&this->mParts[PART_CHEST], &this->field_240);
			if (this->RunTimer(&this->field_1F8)
				&& (this->mHealth >= this->mMaxHealth / 2 || this->mCharge >= CHARGE_OVER))
				break;
			SFX_Stop(this->mSound);
			this->mSound = 0;
			this->mVulnerable = 0;
			delete this->mGroundArc;
			this->mGroundArc = 0;
			this->NextStep();
			break;
		case 3:
			// a web or a pull threw him
			if (this->mVel.Length())
			{
				this->MoveBySpeed();
				this->mVel /= 2;
				break;
			}
			this->mFlags &= ~FLAG_HIDDEN;
			this->TeleportToPillar();
			break;
	}
}

// @Ok
void CSm2SuperElectro::RainTo(CBody* to, CBody* from)
{
	for (i32 i = 0; i < RAIN_LINES; i++)
		this->mRain[i]->Follow(to, from);
}

// @Ok
// The arcs of 0x805A4924 between the machine, its tip and him.
void CSm2SuperElectro::StartCharge(void)
{
	CVector base, tip;
	Trig_GetPosition(&base, this->mChargeEndNode);
	Trig_GetPosition(&tip, this->mBrokenNode);
	CVector top = base;
	top.vy -= 0x800000;
	this->mChargeArcs[0] = newHeldArc(static_cast<u8>(Rnd(255)), 8, 0x100, 0x80);
	this->mChargeArcs[0]->SetEndPoints(&top, &base);
	this->mChargeArcs[1] = newHeldArc(static_cast<u8>(Rnd(255)), 16, 0x400, 0x200);
	this->mChargeArcs[1]->SetEndPoints(&base, &tip);
	this->mChargeArcs[2] = newHeldArc(static_cast<u8>(Rnd(255)), 8, 0x100, 0x80);
	this->mChargeArcs[2]->SetEndPoints(&tip, &this->mParts[PART_CHEST]);
	this->mSound = SFX_Play(0x8325, 0x2000, 0);
}

// @Ok
// 0x805A4924. His health grows until it is full or the player breaks the
// generators.
void CSm2SuperElectro::Recharge(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	i32 i;
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_1F8 = 240;
			this->RainTo(this, player);
			this->NextStep();
			break;
		case 1:
			if (this->mHealth >= this->mMaxHealth)
			{
				SFX_Stop(this->mSound);
				this->mSound = 0;
				this->NextStep();
				break;
			}
			if (this->field_1F8)
			{
				if (!this->RunTimer(&this->field_1F8))
					this->StartCharge();
			}
			else
			{
				this->mHealth = static_cast<i16>(this->mHealth + this->field_80);
				if (this->mCharge == CHARGE_BROKEN && this->mHealth > this->mMaxHealth / 2 + 30)
				{
					SFX_Stop(this->mSound);
					this->mSound = 0;
					this->SetState(STATE_THROWN_OUT);
				}
				if (this->mHealth > this->mMaxHealth)
					this->mHealth = static_cast<i16>(this->mMaxHealth);
			}
			if (Rnd(100) < 50)
				new CSm2SuperStrike(&this->mPos);
			break;
		case 2:
			if (!this->PickPlaceNearPlayer(450))
				break;
			for (i = 0; i < 3; i++)
			{
				delete this->mChargeArcs[i];
				this->mChargeArcs[i] = 0;
			}
			Trig_SendPulseToNode(this->mChargeEndNode);
			player->field_1AC = 0;
			player->field_1B4 = 0;
			player->KillAllCommandBlocks();
			this->RainTo(player, this);
			this->TeleportTo(STATE_CHOOSE, 0x400, 0x1000);
			break;
	}
}

// @Ok
// 0x805A4DE8. The machine blows up.
void CSm2SuperElectro::ThrownOut(void)
{
	i32 i;
	switch (this->dumbAssPad)
	{
		case 0:
		{
			throwSparks(&this->mAngles, &this->mPos);
			CVector machine;
			Trig_GetPosition(&machine, this->mBrokenNode);
			this->mVel = directionTo(machine, this->mPos) * 25;
			this->PlayAnim(1);
			this->NextStep();
			break;
		}
		case 1:
			this->MoveBySpeed();
			this->mVel %= this->mFric;
			if (!this->mAnimFinished)
				break;
			for (i = 0; i < 3; i++)
			{
				delete this->mChargeArcs[i];
				this->mChargeArcs[i] = 0;
			}
			Trig_SendPulseToNode(this->mBrokenNode);
			this->mCharge = CHARGE_OVER;
			this->RainTo(G_CAMERA_LIST, this);
			this->field_1F8 = 400;
			this->NextStep();
			break;
		case 2:
			if (this->RunTimer(&this->field_1F8))
				break;
			this->RainTo(G_MECHLIST_PLAYER, G_CAMERA_LIST);
			this->SetState(STATE_CHOOSE);
			break;
	}
}

// @Ok
// 0x805A508C
void CSm2SuperElectro::Dying(void)
{
	i32 ground;
	if (this->dumbAssPad == 0)
	{
		SFX_Stop(this->mSound);
		this->mSound = 0;
		SFX_PlayPos(0x8326, &this->mPos, 0);
		delete this->mGroundArc;
		this->mGroundArc = 0;
		this->PlayAnim(9);
		ground = Utils_GetGroundHeight(&this->mPos, 0, 0x800, 0);
		this->mVel.vx = 0;
		this->mVel.vy = ground == -1 ? 0
			: (ground - (this->field_21E << 12) - this->mPos.vy) / 20;
		this->mVel.vz = 0;
		this->NextStep();
	}
	else if (this->dumbAssPad == 1)
	{
		if (this->mFrame < 0x14)
		{
			this->MoveBySpeed();
		}
		else
		{
			ground = Utils_GetGroundHeight(&this->mPos, 0x200, 0x200, 0);
			if (ground != -1)
				this->mPos.vy = ground - (this->field_21E << 12);
		}
		if (this->mAnimFinished)
		{
			Trig_SendPulseToNode(this->mDeathNode);
			this->NextStep();
		}
	}
}

// @Ok
// 0x805A0098
CBody* Sm2_CreateSuperElectro(i16* pData, i32 node)
{
	return new CSm2SuperElectro(pData, node);
}
