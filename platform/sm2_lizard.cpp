#include "sm2_lizard.h"
#include "sm2_game.h"
#include "sm2_boss.h"
#include "sm2_specweb.h"
#include "plat.h"

#include <cstring>

#include "../src/ai.h"
#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/l1a3bomb.h"
#include "../src/m3dcolij.h"
#include "../src/m3dutils.h"
#include "../src/m3dzone.h"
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

// The Lizard, boss of e5m4, code module "lizard". His armour lets nearly no
// damage through. A dart with the antidote takes it off for a moment, and he
// staggers. He follows the player around the room and under the ceiling.

enum
{
	TYPE_LIZARD = 338,
	// a hit that never hurts him while the armour is on (0x804E1EFC)
	HIT_HARMLESS = 0x15
};

const u16 FLAGS_LIT = 0x480;
const u16 BODY_CAN_HIT = 0x10;
const i32 NO_SET_HEIGHT = 0x8000;
const i32 RADIUS = 200;
const i32 UPSIDE_DOWN = 0x800;
const i32 HOOK_HAND = 0xB;
const i32 HAND_TO_PLAYER = 0x32000;
const i32 HURT_TICKS = 60;
const i32 STAGGER_TICKS = 180;
const i32 ANTIDOTE_GOAL = 15;
const i32 GLOW_MAX = 0xD2;
const i32 GLOW_STEP = 0x1E;
const i32 NEAR_FIGHT = 0x1F5;
const i32 GRAVITY = 0x2000;
const i32 LEAP_GRAVITY = 0xC00;
const i32 NO_SECTOR = 3;
const i32 MESSAGE_WEBBED = 5;
const i32 MESSAGE_YANKED = 6;
const i32 MESSAGE_BURST_WEB = 0xE;
const i32 MESSAGE_BURST_YANK = 0xF;

// Set while the player skips a scene (PS1 0x800C21B4), the same byte that
// CPlayer::CutSceneSkipCleanup clears.
static u8 * const gSceneSkipped = reinterpret_cast<u8*>(0x0060CFC4);

// 0x804E6A28
static SLight gLight =
{
	{ { 0, -2896, -2896 }, { 0, -2896, 2896 }, { 0, 0, -4096 } }, 0,
	{ { 2880, 2240, 0 }, { 2880, 2560, 0 }, { 3040, 2880, 0 } }, 0,
	{ 1920, 2320, 2560 }
};

enum EAnim
{
	ANIM_TAUNT, ANIM_START, ANIM_RUN, ANIM_STOP, ANIM_TAIL_LEFT,
	ANIM_TAIL_RIGHT, ANIM_CLAW_LEFT, ANIM_CLAW_RIGHT, ANIM_HOP, ANIM_BITE,
	ANIM_WEBBED, ANIM_STRUGGLE, ANIM_FREE, ANIM_COUNT
};

// 0x804E681C and 0x804E6850
static const i32 ANIMS[2][ANIM_COUNT] =
{
	{ 0, 1, 2, 3, 4, 5, 7, 6, 8, 9, 25, 26, 27 },
	{ 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 42, 43, 44 }
};

// First frame and number of frames an attack hits: bite, claw, tail
// (0x804E6998 and 0x804E69B0)
static const i32 ATTACKS[2][3][2] =
{
	{ { 10, 8 }, { 10, 10 }, { 8, 10 } },
	{ { 15, 8 }, { 12, 10 }, { 5, 10 } }
};

// Two points on each of the borders between the four sides of the room
// (0x804E69C8), x and z
static const i16 BORDERS[3][2][2] =
{
	{ { 3110, -12685 }, { 3451, -12256 } },
	{ { 5565, -12396 }, { 5974, -12758 } },
	{ { 5933, -14881 }, { 5621, -15188 } }
};

// ------------------------------------------------------------------ helpers

// @Ok
// CVector::Normalize of the PS1 (0x80070B24)
static void normalize(CVector* v)
{
	i32 length = v->Length();
	if (length)
		*v /= length;
}

// @Bogus
static i32 absolute(i32 value)
{
	return value < 0 ? -value : value;
}

// @Ok
// 0x804E65A8. 1 if something is in the way. With hitsTriggers it also sets off the
// trigger faces for impacts.
static i32 lineTest(const CVector* from, const CVector* to, CVector* where,
		i32 hitsTriggers, i32 seesBodies)
{
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = *from;
	line.EndCoords = *to;
	M3dColij_InitLineInfo(&line);
	gSm2ImpactTriggers = hitsTriggers;
	G_BADDY_COLLISION_CHECK = seesBodies;
	M3dZone_LineToItem(&line, 1);
	gSm2ImpactTriggers = 0;
	G_BADDY_COLLISION_CHECK = 0;
	if (!line.pItem)
		return 0;
	if (where)
		*where = line.Position;
	return 1;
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

// --------------------------------------------------------------- the Lizard

class CSm2Lizard : public CBaddy
{
	public:
		CSm2Lizard(i16* pData, i32 node);
		virtual ~CSm2Lizard(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo* hit);
		virtual void CreateCombatImpactEffect(CVector* pos, i32 kind);

		void PlayerHitWall(void);

		i32 mShielded;
		i32 mGlow;

	private:
		enum EState
		{
			START = 0,
			SCENE = 1,
			CHASE = 2,
			FOLLOW_WALL = 3,
			CLIMB = 4,
			DROP = 5,
			HOP = 6,
			LEAP_ALONG = 7,
			LEAP_NEAR = 8,
			BITE = 9,
			CLAW = 10,
			TAIL = 11,
			GRAB = 12,
			MISSED = 13,
			THROW = 14,
			JUMP_BACK = 15,
			POUNCE = 16,
			POUNCE_UP = 17,
			TAUNT = 18,
			SECRET_END = 19,
			DEFEATED = 20,
			STAGGER = 21,
			FALL_OFF = 22,
			WEBBED = 23,
			DECIDE = 24
		};

		enum EScene
		{
			SCENE_PUT = 1,
			SCENE_WALK = 2,
			SCENE_VOICE = 4,
			SCENE_FLY = 5,
			SCENE_ANIM = 6,
			SCENE_JUMP = 10,
			SCENE_THROW = 11,
			SCENE_WAIT = 15,
			SCENE_SKIP_NODE = 16,
			SCENE_END = 255
		};

		// a scene command that takes time
		struct STask
		{
			i32 kind;
			CVector target;
			i32 value;
			i32 time;
		};

		enum { MAX_TASKS = 8, MAX_PATH = 32 };

		void Next(i32 state, i32 step = 0);
		void Look(void);
		void Play(EAnim anim);
		void Attack(i32 attack, i32 hooks, i32 done);
		void Send(i32 message);
		i32 IsBlocked(const CVector* from, const CVector* to, CVector* where = 0, i32 hitsTriggers = 0);
		i32 PlayerBlocked(void);
		i32 FindWay(void);
		void StayInside(void);
		void FindSectors(void);
		void ShieldOn(void);
		void DrawShadow(i32 height);
		void SetShadow(void);

		void JumpTo(const CVector* target, i32 ticks, i32 gravity);
		void FallTo(i32 y, i32 ticks);
		void FallToGround(i32 ticks);
		i32 FollowPath(i32 holdFrame, i32 ticksLeft);
		void LeaveGround(void);
		void Land(void);
		void OnFloor(void);
		void AheadOfPlayer(i32 ticks);
		void TurnOver(i32 goal, i32 ticks);
		void HoldPlayer(void);
		void ThrowPlayer(const CVector* speed);
		i32 TryGrab(i32 isSure = 0);
		void LetGo(i32 anim);
		void PounceHits(void);

		STask* AddTask(i32 kind);
		void RemoveTask(i32 index);
		void TurnTo(const CVector* target);
		void StopMoving(void);
		void ReadScene(void);
		i32 SceneWalk(STask* task);
		i32 SceneFly(STask* task);
		i32 SceneJump(STask* task);
		i32 SceneThrow(STask* task);
		void RunScene(void);

		void Choose(void);
		i32 ChooseFight(void);
		void ChangeSector(void);
		void Scene(void);
		void Chase(void);
		void FollowWall(void);
		void Climb(void);
		void Drop(void);
		void Hop(void);
		void LeapAlong(void);
		void LeapNear(void);
		void Bite(void);
		void Claw(void);
		void Tail(void);
		void Grab(void);
		void Throw(void);
		void JumpBack(void);
		void Pounce(void);
		void PounceUp(void);
		void PlayOnce(i32 anim);
		void Defeated(i32 forGood);
		void Stagger(void);
		void FallOff(void);
		void Webbed(void);
		void ReadMessages(void);

		CVector mCentre;
		CVector mCorners[4];
		CVector mLastPos;
		CVector mPath[MAX_PATH];
		i32 mPathLength;
		i32 mPathTime;
		STask mTasks[MAX_TASKS];
		i32 mTaskCount;
		i16* mScene;
		i32 mSceneTime;
		i32 mReading;
		i32 mInScene;
		i32 mSkipNode;
		i32 mAntidotes;
		i32 mOnlyAntidote;
		i32 mSecretTimer;
		i32 mGlowStep;
		i32 mHitsLeft;
		i32 mHitsTaken;
		i32 mStaggerTimer;
		i32 mHurtTimer;
		i32 mClimbWait;
		i32 mClimbs;
		i32 mOnCeiling;
		i32 mWebTimer;
		i32 mWebAmount;
		i32 mTouchWait;
		i32 mHolds;
		void (*mPlayerCallback)(CPlayer*);
		i32 mFloor;
		i32 mPlayerFloor;
		i32 mCeiling;
		i32 mPlayerSector;
		i32 mSector;
		i32 mNextSector;
		i32 mFarFromWall;
		CQuadBit* mQuad;
};

static CSm2Lizard* gLizard;

// @Ok
// 0x804E01A0
CSm2Lizard::CSm2Lizard(i16* pData, i32 node)
{
	i16* data = this->SquirtAngles(this->SquirtPos(pData));
	this->InitItem("lizard");
	this->mFlags |= FLAGS_LIT;
	this->mpLight = &gLight;
	this->field_2A8 |= 0x2000001;
	Trig_GetPosition(&this->mCentre, data[0]);
	for (i32 i = 0; i < 4; i++)
		Trig_GetPosition(&this->mCorners[i], data[1 + i]);
	this->mScene = data + 5;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->mType = TYPE_LIZARD;
	this->field_21E = 0x66;
	this->mRMinor = RADIUS;
	this->field_1F4 = node;
	this->mNode = static_cast<u16>(node);
	this->field_230 = 0;
	this->field_216 = 0x20;
	this->mPushVal = 0x40;
	this->field_310 = 100;
	this->mHealth = static_cast<i16>(Utils_GetValueFromDifficultyLevel(300, 500, 650, 700));
	gBossRelated = reinterpret_cast<i32>(this);
	Panel_CreateHealthBar(this, TYPE_LIZARD);

	this->mShielded = 1;
	this->mOnlyAntidote = 1;
	this->mAntidotes = 0;
	this->mSecretTimer = 0;
	this->mGlow = GLOW_MAX;
	this->mGlowStep = -GLOW_STEP;
	this->mHitsLeft = 0;
	this->mHitsTaken = 0;
	this->mStaggerTimer = 0;
	this->mHurtTimer = 0;
	this->mClimbWait = 0;
	this->mClimbs = 0;
	this->mOnCeiling = 0;
	this->mWebTimer = 0;
	this->mWebAmount = 0;
	this->mTouchWait = 0;
	this->mHolds = 0;
	this->mPlayerCallback = 0;
	this->mPathLength = 0;
	this->mPathTime = 0;
	this->mTaskCount = 0;
	this->mSceneTime = 0;
	this->mReading = 0;
	this->mInScene = 0;
	this->mSkipNode = 0;
	this->mPlayerSector = NO_SECTOR;
	this->mSector = NO_SECTOR;
	this->mNextSector = NO_SECTOR;
	this->mFarFromWall = 0;
	this->mQuad = 0;
	this->mLastPos = this->mPos;

	// The PS1 code asks at his own place. That is the raised floor behind the
	// door in our engine, 62 units above the room he fights in.
	CVector inRoom;
	inRoom.vx = BORDERS[0][0][0] << 12;
	inRoom.vy = this->mPos.vy;
	inRoom.vz = BORDERS[0][0][1] << 12;
	i32 ground = Utils_GetGroundHeight(&inRoom, 0, 0x800, 0);
	this->field_2A0 = ground;
	this->mFloor = ground - (this->field_21E << 12);
	this->mPlayerFloor = ground - (G_MECHLIST_PLAYER->field_EA8 << 12);
	CVector above = this->mPos;
	above.vy -= 0x400000;
	CVector start = this->mPos;
	lineTest(&start, &above, &above, 0, 0);
	this->mCeiling = above.vy;
	this->Next(START);
	gLizard = this;
}

// @Ok
// 0x804E0454
CSm2Lizard::~CSm2Lizard(void)
{
	if (this->mPlayerCallback && G_MECHLIST_PLAYER)
		G_MECHLIST_PLAYER->field_554 = this->mPlayerCallback;
	delete this->mQuad;
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	Panel_DestroyHealthBar();
	gBossRelated = 0;
	gLizard = 0;
}

// @Bogus
void CSm2Lizard::Next(i32 state, i32 step)
{
	this->field_31C.bothFlags = state;
	this->dumbAssPad = step;
}

// @Bogus
void CSm2Lizard::Look(void)
{
	new CAIProc_LookAt(this, G_MECHLIST_PLAYER, 0, 0, 0x50, 0x10);
}

// @Bogus
void CSm2Lizard::Play(EAnim anim)
{
	this->RunAnim(ANIMS[this->mOnCeiling][anim], 0, -1);
}

// @Bogus
void CSm2Lizard::Attack(i32 attack, i32 hooks, i32 done)
{
	const i32* frames = ATTACKS[this->mOnCeiling][attack];
	new CAIProc_MonitorAttack(this, frames[0], hooks, frames[1], done);
}

// @Bogus
void CSm2Lizard::Send(i32 message)
{
	new CMessage(this, this, message, 0);
}

// @Bogus
i32 CSm2Lizard::IsBlocked(const CVector* from, const CVector* to, CVector* where, i32 hitsTriggers)
{
	i32 state = this->field_31C.bothFlags;
	if (state == SCENE)
		return 0;
	return lineTest(from, to, where, hitsTriggers, state != FOLLOW_WALL);
}

// @Bogus
i32 CSm2Lizard::PlayerBlocked(void)
{
	return this->IsBlocked(&this->mPos, &G_MECHLIST_PLAYER->mPos);
}

// @Ok
// 0x804E5E18. If the way to field_240 is blocked he looks for a free one to
// the left and right. Returns how far that is turned, 0x1C7 if there is none.
i32 CSm2Lizard::FindWay(void)
{
	if (!this->IsBlocked(&this->mPos, &this->field_240))
		return 0;
	CVector way = this->field_240 - this->mPos;
	for (i32 angle = 0; angle < 0x1C8; angle += 0x2D)
	{
		for (i32 side = -1; side <= 1; side += 2)
		{
			CVector turned;
			Utils_RotateY(&turned, &way, -side * angle);
			CVector target = this->mPos + turned;
			if (!this->IsBlocked(&this->mPos, &target))
			{
				this->field_240 = target;
				return angle;
			}
		}
	}
	return 0x1C7;
}

// @Ok
// 0x804E64D4
void CSm2Lizard::StayInside(void)
{
	CVector ahead = this->mPos - this->mLastPos;
	normalize(&ahead);
	ahead <<= 5;
	ahead += this->mPos;
	if (this->IsBlocked(&this->mLastPos, &ahead, 0, 1))
		this->mPos = this->mLastPos;
	this->mLastPos = this->mPos;
}

// @Ok
// 0x804E605C. The room is a ring around a centre. Three sides of it count, the
// fourth one is NO_SECTOR.
void CSm2Lizard::FindSectors(void)
{
	CSVector player;
	CSVector own;
	CSVector last;
	Utils_CalcAim(&player, &this->mCentre, &G_MECHLIST_PLAYER->mPos);
	Utils_CalcAim(&own, &this->mCentre, &this->mPos);
	this->mPlayerSector = NO_SECTOR;
	this->mSector = NO_SECTOR;
	this->mFarFromWall = 0;
	for (i32 i = 0; i < 4; i++)
	{
		CSVector corner;
		Utils_CalcAim(&corner, &this->mCentre, &this->mCorners[i]);
		if (i)
		{
			if ((player.vy < corner.vy) != (player.vy < last.vy))
				this->mPlayerSector = i - 1;
			if ((own.vy < corner.vy) != (own.vy < last.vy))
			{
				this->mSector = i - 1;
				i32 angle = absolute(last.vy - own.vy);
				i32 other = absolute(corner.vy - own.vy);
				if (other < angle)
					angle = other;
				i32 distance = Utils_Dist(this->mCentre, this->mPos);
				if ((distance * Sine(angle & 0xFFF)) >> 12 > 200)
					this->mFarFromWall = 1;
			}
		}
		last = corner;
	}
}

// @Ok
// 0x804E1EB4
void CSm2Lizard::ShieldOn(void)
{
	this->mShielded = 1;
	SFX_PlayPos(0x835E, &this->mPos, 0);
	this->mGlow = GLOW_MAX;
	this->mGlowStep = -GLOW_STEP;
}

// @Ok
// 0x804E2194. A dark square under him, as wide as his hands, feet and tail
// reach. height is the way down along his own axis.
void CSm2Lizard::DrawShadow(i32 height)
{
	static const i32 HOOKS[4] = { 0xB, 5, 0xF, 0x1D };
	i32 minX = -0x20;
	i32 maxX = 0x20;
	i32 minZ = -0x40;
	i32 maxZ = 0x40;
	const i16 (*turn)[3] = this->mTransform.m;
	for (i32 i = 0; i < 4; i++)
	{
		CVector pos;
		Sm2_HookPosition(&pos, this, HOOKS[i]);
		pos -= this->mPos;
		pos >>= 12;
		i32 x = (turn[0][0] * pos.vx + turn[1][0] * pos.vy + turn[2][0] * pos.vz) >> 12;
		i32 z = (turn[0][2] * pos.vx + turn[1][2] * pos.vy + turn[2][2] * pos.vz) >> 12;
		if (x < minX)
			minX = x;
		if (x > maxX)
			maxX = x;
		if (z < minZ)
			minZ = z;
		if (z > maxZ)
			maxZ = z;
	}
	i32 downX = (height * Sine(this->mAngles.vz & 0xFFF)) >> 12;
	i32 downY = (height * Cosine(this->mAngles.vz & 0xFFF)) >> 12;
	i32 y = (turn[0][1] * downX + turn[1][1] * downY) >> 12;

	CVector corners[4];
	for (i32 i = 0; i < 4; i++)
	{
		i32 x = i & 2 ? maxX : minX;
		i32 z = i & 1 ? minZ : maxZ;
		corners[i].vx = (turn[0][0] * x + turn[0][1] * y + turn[0][2] * z) >> 12;
		corners[i].vy = (turn[1][0] * x + turn[1][1] * y + turn[1][2] * z) >> 12;
		corners[i].vz = (turn[2][0] * x + turn[2][1] * y + turn[2][2] * z) >> 12;
		corners[i] <<= 12;
		corners[i] += this->mPos;
	}

	if (!this->mQuad)
	{
		this->mQuad = new CQuadBit();
		this->mQuad->mProtected = 1;
		this->mQuad->SetTexture(0, 0);
		this->mQuad->mFrigDeltaZ = 0x20;
		this->mQuad->SetSemiTransparent();
		this->mQuad->SetSubtractiveTransparency();
	}
	this->mQuad->SetTransparency(0x40);
	this->mQuad->SetCorners(corners[0], corners[1], corners[2], corners[3]);
}

// @Ok
// The end of 0x804E1714
void CSm2Lizard::SetShadow(void)
{
	if (this->mAngles.vz != 0 && this->mAngles.vz != UPSIDE_DOWN)
	{
		delete this->mQuad;
		this->mQuad = 0;
		return;
	}
	switch (this->field_31C.bothFlags)
	{
		case SCENE:
		case CLIMB:
		case DROP:
		case HOP:
		case LEAP_ALONG:
		case LEAP_NEAR:
		case JUMP_BACK:
		case POUNCE:
		case POUNCE_UP:
		case FALL_OFF:
		{
			i32 ground = Utils_GetGroundHeight(&this->mPos, 0, 0x800, 0);
			if (ground != -1)
				this->DrawShadow((ground - this->mPos.vy) >> 12);
			break;
		}
		default:
			this->DrawShadow(0x66);
			break;
	}
}

// ----------------------------------------------------------- jumps and falls

// @Ok
// 0x804E5B74. The way of a jump, one point per tick.
void CSm2Lizard::JumpTo(const CVector* target, i32 ticks, i32 gravity)
{
	CVector step = *target - this->mPos;
	step /= ticks;
	CVector pos = this->mPos;
	i32 lift = 0;
	for (i32 i = 0; i < ticks; i++)
	{
		pos += step;
		this->mPath[i] = pos;
		this->mPath[i].vy += ((gravity * i * i) >> 1) - lift;
		lift += (gravity * (ticks - 1)) >> 1;
	}
	this->mPathLength = ticks;
	this->mPathTime = 0;
}

// @Ok
// 0x804E5CE0
void CSm2Lizard::FallTo(i32 y, i32 ticks)
{
	i32 speed = 0;
	i32 gravity = (y - this->mPos.vy) * 2 / (ticks * ticks);
	CVector pos = this->mPos;
	for (i32 i = 0; i < ticks; i++)
	{
		speed += gravity;
		pos.vy += speed;
		this->mPath[i] = pos;
	}
	this->mPath[ticks - 1].vy = y;
	this->mPathLength = ticks;
	this->mPathTime = 0;
}

// @Bogus
void CSm2Lizard::FallToGround(i32 ticks)
{
	i32 ground = Utils_GetGroundHeight(&this->mPos, 0, 0x800, 0);
	// no floor under him never happens in his level
	i32 y = ground == -1 ? this->mFloor : ground - (this->field_21E << 12);
	this->FallTo(y, ticks);
}

// @Ok
// The lines all jumps share. Returns 1 at the end of the way. The animation
// stays at holdFrame until ticksLeft are left.
i32 CSm2Lizard::FollowPath(i32 holdFrame, i32 ticksLeft)
{
	if (!this->mPathLength)
		return 1;
	this->mPathTime += this->field_80;
	i32 isOver = this->mPathTime >= this->mPathLength;
	if (isOver)
		this->mPathTime = this->mPathLength - 1;
	this->mPos = this->mPath[this->mPathTime];
	if (isOver)
		this->mPathLength = 0;
	else if (this->mFrame > holdFrame && this->mPathLength - this->mPathTime > ticksLeft)
		this->mFrame = static_cast<i16>(holdFrame);
	return isOver;
}

// @Bogus
void CSm2Lizard::LeaveGround(void)
{
	this->mRMinor = 0;
	this->mCBodyFlags &= ~BODY_CAN_HIT;
	this->dumbAssPad++;
}

// @Bogus
void CSm2Lizard::Land(void)
{
	this->mRMinor = RADIUS;
	this->mCBodyFlags |= BODY_CAN_HIT;
	this->dumbAssPad++;
}

// @Bogus
void CSm2Lizard::OnFloor(void)
{
	this->field_2A0 = this->mPos.vy + (this->field_21E << 12);
	this->field_2A8 &= ~NO_SET_HEIGHT;
}

// @Ok
// Turns him over in that many ticks. Not past the goal, the PS1 code can do that.
void CSm2Lizard::TurnOver(i32 goal, i32 ticks)
{
	i32 step = UPSIDE_DOWN / ticks * this->field_80;
	i32 angle = this->mAngles.vz;
	if (goal > angle)
		angle = angle + step < goal ? angle + step : goal;
	else
		angle = angle - step > goal ? angle - step : goal;
	this->mAngles.vz = static_cast<i16>(angle);
}

// @Ok
// The start of 0x804E2E98 and 0x804E3180: a point 400 units away in the
// direction where the player will be.
void CSm2Lizard::AheadOfPlayer(i32 ticks)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	CVector way = player->mPos + player->mVel * ticks - this->mPos;
	normalize(&way);
	way *= 400;
	this->field_240 = way + this->mPos;
}

// ------------------------------------------------------ holding the player

// @Ok
// 0x804E3CF8. Runs in place of the player's own code.
static void heldPlayerAI(CPlayer* player)
{
	player->mFlags &= ~0x800;
	player->mPos += player->mVel;
	player->mVel += player->mAcc;
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = player->field_E8;
	line.EndCoords = player->mPos;
	M3dColij_InitLineInfo(&line);
	// in a scene he flies through trigger zones, one breaks the glass door and
	// gives the camera back
	if (player->field_1AC)
		line.RecordTriggerZoneHits = 1;
	else
		G_BADDY_COLLISION_CHECK = 1;
	M3dZone_LineToItem(&line, 1);
	G_BADDY_COLLISION_CHECK = 0;
	i32 isBlocked = line.pItem != 0;
	i32 ground = Utils_GetGroundHeight(&player->mPos, 300, 400, 0);
	if (isBlocked)
	{
		player->mVel.vx = player->mVel.vy = player->mVel.vz = 0;
		player->mAcc.vx = player->mAcc.vy = player->mAcc.vz = 0;
		player->mPos = player->field_E8;
		if (ground != -1)
			player->mPos.vy = ground - (player->field_EA8 << 12);
		if (gLizard)
			gLizard->PlayerHitWall();
	}
	if (player->mAnimFinished)
		player->PlaySingleAnim(0xB9, 0, -1);
	if (player->mFlags & 4)
		player->ApplyPose(G_UNK_POSE);
	else
		M3d_BuildTransform(player);
	player->field_158 = ground != -1;
	if (ground != -1)
	{
		player->mShadowPos = player->mPos;
		player->mShadowPos.vy = ground;
	}
	player->field_E8 = player->mPos;
	player->DoMGSShadow();
}

// @Bogus
void CSm2Lizard::HoldPlayer(void)
{
	Sm2_HookPosition(&G_MECHLIST_PLAYER->mPos, this, HOOK_HAND);
	G_MECHLIST_PLAYER->mPos.vy += HAND_TO_PLAYER;
}

// @Bogus
void CSm2Lizard::ThrowPlayer(const CVector* speed)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	player->mVel = *speed;
	player->mVel.vy = -0x3E000;
	player->mAcc.vx = 0;
	player->mAcc.vy = 0xA000;
	player->mAcc.vz = 0;
}

// @Ok
// 0x804E3B38
i32 CSm2Lizard::TryGrab(i32 isSure)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	CVector hand;
	Sm2_HookPosition(&hand, this, HOOK_HAND);
	CVector between = (hand + this->mPos) >> 1;
	if (!isSure && Utils_CrapXZDist(hand, player->mPos) >= 0x4B
			&& Utils_CrapXZDist(between, player->mPos) >= 0x4B)
		return 0;
	if (!isSure && absolute(hand.vy - player->mPos.vy) >= 0x50000)
		return 0;
	this->mHolds = 1;
	this->Neutralize();
	player->mVel.vx = player->mVel.vy = player->mVel.vz = 0;
	player->mAcc.vx = player->mAcc.vy = player->mAcc.vz = 0;
	player->PlaySingleAnim(0x97, 0, -1);
	CSVector aim;
	CVector push;
	Utils_CalcAim(&aim, &this->mPos, &player->mPos);
	aim.vx = 0;
	Utils_GetVecFromMagDir(&push, 0x1000, &aim);
	push >>= 12;
	this->mPlayerCallback = player->field_554;
	player->field_554 = heldPlayerAI;
	player->PriorToVenomDistanceAttack(push);
	return 1;
}

// @Bogus
void CSm2Lizard::LetGo(i32 anim)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	player->field_554 = this->mPlayerCallback;
	this->mPlayerCallback = 0;
	player->field_E1C = 4;
	player->PlaySingleAnim(anim, 0, -1);
}

// @Ok
// 0x804E3F60
void CSm2Lizard::PlayerHitWall(void)
{
	if (!this->mPlayerCallback)
		return;
	this->LetGo(0xAC);
	hitPlayer(4, 0, 10, 0);
}

// ---------------------------------------------------------------- the scene

// @Bogus
CSm2Lizard::STask* CSm2Lizard::AddTask(i32 kind)
{
	// the one scene of the game never has more than two
	if (this->mTaskCount == MAX_TASKS)
		this->mTaskCount--;
	STask* task = &this->mTasks[this->mTaskCount++];
	memset(task, 0, sizeof(*task));
	task->kind = kind;
	return task;
}

// @Ok
// 0x804E0514
void CSm2Lizard::RemoveTask(i32 index)
{
	this->mTaskCount--;
	for (i32 i = index; i < this->mTaskCount; i++)
		this->mTasks[i] = this->mTasks[i + 1];
}

// @Bogus
void CSm2Lizard::TurnTo(const CVector* target)
{
	CVector from = this->mPos;
	CVector to = *target;
	from.vy = 0;
	to.vy = 0;
	CSVector aim;
	Utils_CalcAim(&aim, &from, &to);
	Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, aim, 8);
}

// @Bogus
void CSm2Lizard::StopMoving(void)
{
	this->mVel.vx = this->mVel.vy = this->mVel.vz = 0;
	this->mAngVel.vx = this->mAngVel.vy = this->mAngVel.vz = 0;
	this->mAngAcc.vx = this->mAngAcc.vy = this->mAngAcc.vz = 0;
}

// @Ok
// The first half of 0x804E06D8. Each command is the time to wait, a number and
// what that command needs.
void CSm2Lizard::ReadScene(void)
{
	while (this->mReading)
	{
		i32 wait = *this->mScene;
		if (wait != -1 && this->mSceneTime < wait)
			break;
		this->mScene++;
		this->mSceneTime = 0;
		i32 command = *this->mScene++;
		CVector pos;
		if (command == SCENE_WALK || command == SCENE_JUMP || command == SCENE_THROW)
			for (i32 i = this->mTaskCount - 1; i >= 0; i--)
				if (this->mTasks[i].kind == SCENE_ANIM)
					this->RemoveTask(i);
		switch (command)
		{
			case SCENE_PUT:
				Trig_GetPosition(&pos, *this->mScene++);
				this->mPos = pos;
				this->mPos.vy = Utils_GetGroundHeight(&pos, 0, 0x800, 0) - (this->field_21E << 12);
				break;
			case SCENE_WALK:
				Trig_GetPosition(&this->AddTask(command)->target, *this->mScene++);
				this->mReading = 0;
				this->RunAnim(1, 0, -1);
				break;
			case SCENE_VOICE:
				Redbook_XAPlay(this->mScene[0], this->mScene[1], this->mScene[2]);
				this->mScene += 3;
				break;
			case SCENE_FLY:
			{
				STask* task = this->AddTask(command);
				Trig_GetPosition(&task->target, *this->mScene++);
				task->value = *this->mScene++;
				this->mReading = 0;
				break;
			}
			case SCENE_ANIM:
			{
				STask* task = this->AddTask(command);
				task->value = *this->mScene++;
				task->time = *this->mScene++ + this->field_80;
				break;
			}
			case SCENE_JUMP:
			{
				Trig_GetPosition(&pos, *this->mScene++);
				i32 ground = Utils_GetGroundHeight(&pos, 0, 0x100, 0);
				if (ground != -1)
					pos.vy = ground - (this->field_21E << 12);
				this->JumpTo(&pos, 0x1E, GRAVITY);
				this->AddTask(command)->target = pos;
				this->mReading = 0;
				this->RunAnim(12, 0, -1);
				break;
			}
			case SCENE_THROW:
				Trig_GetPosition(&this->AddTask(command)->target, *this->mScene++);
				this->mReading = 0;
				this->RunAnim(0x12, 0, -1);
				this->mHolds = 0;
				break;
			case SCENE_WAIT:
			{
				i32 anim = *this->mScene++;
				this->AddTask(command);
				this->mReading = 0;
				if (this->mAnim != anim)
					this->RunAnim(anim, 0, -1);
				break;
			}
			case SCENE_SKIP_NODE:
				this->mSkipNode = *this->mScene++;
				break;
			case SCENE_END:
				this->mReading = 0;
				break;
		}
	}
}

// @Ok
// 0x804E0E58. These return 1 when they are done.
i32 CSm2Lizard::SceneWalk(STask* task)
{
	if (Utils_XZDist(&task->target, &this->mPos) < 0x40)
	{
		this->StopMoving();
		this->mReading = 1;
		this->RunAnim(3, 0, -1);
		return 1;
	}
	CVector from = this->mPos;
	CVector to = task->target;
	from.vy = 0;
	to.vy = 0;
	CSVector aim;
	Utils_CalcAim(&aim, &from, &to);
	Utils_GetVecFromMagDir(&this->mVel, 9, &aim);
	this->TurnTo(&task->target);
	if (this->mAnim == 1 && this->mAnimFinished)
		this->CycleAnim(2, 1);
	return 0;
}

// @Ok
// 0x804E15D8
i32 CSm2Lizard::SceneFly(STask* task)
{
	if (Utils_Dist(task->target, this->mPos) < 0x40)
	{
		this->mReading = 1;
		return 1;
	}
	CVector way = (task->target - this->mPos) >> 12;
	VectorNormal(reinterpret_cast<VECTOR*>(&way), reinterpret_cast<VECTOR*>(&this->mVel));
	this->mVel *= task->value;
	return 0;
}

// @Ok
// 0x804E0FE4. value is 1 once he landed.
i32 CSm2Lizard::SceneJump(STask* task)
{
	if (this->mFrame >= 4)
	{
		if (task->value)
		{
			if (!this->mAnimFinished)
				return 0;
			this->mReading = 1;
			return 1;
		}
		if (this->FollowPath(0xE, 0))
		{
			task->value = 1;
			this->StopMoving();
			return 0;
		}
	}
	this->TurnTo(&task->target);
	return 0;
}

// @Ok
// 0x804E1244. He takes the player and throws him.
i32 CSm2Lizard::SceneThrow(STask* task)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!this->mHolds)
	{
		// The PS1 code goes on without a throw when he misses. Then the player
		// never breaks the door and the camera stays where the scene put it,
		// so here the grab is sure at the end.
		this->TurnTo(&player->mPos);
		if (this->TryGrab(this->mAnimFinished) && this->mAnimFinished)
			this->RunAnim(0x14, 0, -1);
		return 0;
	}
	this->TurnTo(&task->target);
	if (this->mAnim == 0x12 || (this->mAnim == 0x14 && this->mFrame < 0x1C))
		this->HoldPlayer();
	else if (this->mPlayerCallback && !player->mAcc.vy)
	{
		CVector way = task->target - player->mPos;
		way.vy = 0;
		i32 speed = way.Length() / 12;
		normalize(&way);
		way *= speed;
		this->ThrowPlayer(&way);
	}
	if (this->mAnim == 0x14 && this->mFrame > 0x27 && this->mPlayerCallback)
		this->LetGo(0xB6);
	if (this->mAnimFinished)
	{
		if (this->mAnim != 0x12)
		{
			// stays 1 in the PS1 code, then Grab moves the player for a frame
			this->mHolds = 0;
			this->mReading = 1;
			return 1;
		}
		this->RunAnim(0x14, 0, -1);
	}
	return 0;
}

// @Ok
// 0x804E06D8
void CSm2Lizard::RunScene(void)
{
	i32 isSkipped = *gSceneSkipped;
	this->mSceneTime += this->field_80;
	if (isSkipped)
	{
		this->mReading = 0;
		this->mTaskCount = 0;
		this->mVel.vx = this->mVel.vy = this->mVel.vz = 0;
		// he may hold the player right now, the PS1 game never lets go then
		if (this->mPlayerCallback)
			this->LetGo(0xB6);
		this->mHolds = 0;
		if (this->mSkipNode)
		{
			Trig_GetPosition(&this->mPos, this->mSkipNode);
			u16* links = Trig_GetLinksPointer(this->mSkipNode);
			if (links[0])
			{
				CVector target;
				Trig_GetPosition(&target, links[1]);
				target.vy = this->mPos.vy;
				Utils_CalcAim(&this->mAngles, &this->mPos, &target);
			}
		}
	}
	this->ReadScene();

	for (i32 i = 0; i < this->mTaskCount;)
	{
		STask* task = &this->mTasks[i];
		i32 isDone = 0;
		switch (task->kind)
		{
			case SCENE_WALK: isDone = this->SceneWalk(task); break;
			case SCENE_FLY: isDone = this->SceneFly(task); break;
			case SCENE_JUMP: isDone = this->SceneJump(task); break;
			case SCENE_THROW: isDone = this->SceneThrow(task); break;
			case SCENE_ANIM:
				task->time -= this->field_80;
				if (task->time < 0)
					isDone = 1;
				else if (this->mAnimFinished || this->mAnim != task->value)
					this->RunAnim(task->value, 0, -1);
				break;
			case SCENE_WAIT:
				if (this->mInputFlags & 1)
				{
					this->mInputFlags &= ~1;
					this->mReading = 1;
					isDone = 1;
				}
				else if (this->mAnimFinished)
					this->RunAnim(this->mAnim, 0, -1);
				break;
		}
		if (isDone)
			this->RemoveTask(i);
		else
			i++;
	}
	if (!this->mTaskCount && !this->mReading)
	{
		this->mInScene = 0;
		if (isSkipped && this->mSkipNode)
			Trig_GetPosition(&this->mPos, this->mSkipNode);
	}

	i32 ticks = this->field_80;
	this->mVel += this->mAcc * ticks;
	this->mPos += this->mVel * ticks + (this->mAcc * (ticks * ticks)) / 2;
	this->mAngles.vy += static_cast<i16>(this->mAngVel.vy * ticks);
	this->mAngles.Mask();
	this->mAngVel.vy += static_cast<i16>(this->mAngAcc.vy * ticks);
	this->mAngVel %= this->mAngFric;
	this->mAngVel.KillSmall();
}

// ----------------------------------------------------------- what comes next

// @Ok
// The middle of 0x804E25B8: the player is on another side of the room. He runs
// along the wall and takes the two points at the border. Two sides away the
// way starts at the border already.
// If a closed door is in between, StayInside puts him back, so he waits where
// he is until the player comes or opens it.
void CSm2Lizard::ChangeSector(void)
{
	i32 isBack = this->mPlayerSector < this->mSector;
	i32 border = isBack ? this->mSector - 1 : this->mSector;
	for (i32 i = 0; i < 2; i++)
	{
		const i16* point = BORDERS[border][isBack ? 1 - i : i];
		CVector* way = &this->field_1A8[2 - i];
		way->vx = point[0] << 12;
		// 0 on the PS1, but the sills of the doors block a line down there
		way->vy = this->mPos.vy;
		way->vz = point[1] << 12;
	}
	this->mNextSector = isBack ? border : border + 1;
	this->field_1F0 = 2;
	i32 sides = absolute(this->mSector - this->mPlayerSector);
	if (sides > 2)
	{
		this->mPos = this->field_1A8[1];
		this->mSector = this->mNextSector;
		return;
	}
	if (sides > 1)
	{
		this->mPos = this->field_1A8[2];
		this->field_1F0--;
	}
	this->Next(FOLLOW_WALL);
}

// @Ok
// The end of 0x804E25B8, player and Lizard on the same side.
i32 CSm2Lizard::ChooseFight(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	i32 distance = this->DistanceToPlayer(5);
	if (player->field_8E9 && !this->mOnCeiling)
	{
		if (distance <= 500 && absolute(this->mCeiling - player->mPos.vy
				+ (this->field_21E << 12)) > 0x20000)
			return POUNCE_UP;
		if (this->mClimbs >= 3 && this->mClimbWait)
			return POUNCE_UP;
	}
	if (distance < NEAR_FIGHT && !player->field_8E9 != !this->mOnCeiling)
	{
		this->mClimbWait = 2;
		this->mClimbs++;
		return this->mOnCeiling ? DROP : CLIMB;
	}
	if (player->field_8E8 && distance < NEAR_FIGHT)
		return POUNCE_UP;
	if (!this->mOnCeiling && absolute(player->mPos.vy - this->mPlayerFloor) > 0x18000)
		return distance < NEAR_FIGHT ? POUNCE : CHASE;

	// The PS1 code only takes the left side as ahead.
	CSVector aim;
	Utils_CalcAim(&aim, &this->mPos, &player->mPos);
	i32 turn = (aim.vy - this->mAngles.vy) & 0xFFF;
	i32 isAhead = turn < 0x2BD;
	i32 canHit = turn < 0x401;
	if (distance <= 100 && !this->mOnCeiling)
		return JUMP_BACK;
	if (distance < 0xAB)
		return canHit ? BITE : HOP;
	if (distance < NEAR_FIGHT)
	{
		if (this->PlayerBlocked())
			return this->mOnCeiling ? CHASE : POUNCE;
		if (!canHit)
			return HOP;
		if (distance < 0x10F)
			return !this->mOnCeiling && distance < 0xF1 && Rnd(2) ? GRAB : CLAW;
		return !this->mOnCeiling && Rnd(4) == 3 ? POUNCE : TAIL;
	}
	if (this->mOnCeiling)
		return isAhead ? CHASE : HOP;
	return isAhead && !Rnd(3) ? CHASE : LEAP_NEAR;
}

// @Ok
// 0x804E25B8
void CSm2Lizard::Choose(void)
{
	if (!this->mOnCeiling && absolute(this->mPos.vy - this->mFloor) > 0x18000)
	{
		this->field_240 = this->mPos;
		this->Next(JUMP_BACK, 1);
		return;
	}
	if (this->mPlayerSector != this->mSector)
	{
		if (this->mOnCeiling)
			this->Next(DROP);
		else
			this->ChangeSector();
		return;
	}
	if (G_MECHLIST_PLAYER->mHealth <= 0)
	{
		this->Next(TAUNT);
		return;
	}
	if (this->mClimbWait < 1)
		this->mClimbs = 0;
	else
		this->mClimbWait--;
	this->Next(this->ChooseFight());
}

// ------------------------------------------------------------------- states

// @Ok
// 0x804E2C38
void CSm2Lizard::Scene(void)
{
	if (!this->dumbAssPad)
	{
		this->mInScene = 1;
		this->mReading = 1;
		this->dumbAssPad = 1;
	}
	if (this->mInScene)
		this->RunScene();
	else
		this->Next(DECIDE);
}

// @Ok
// 0x804E4DE4
void CSm2Lizard::Chase(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_240 = player->mPos;
			this->field_240.vy = this->mPos.vy;
			if (this->FindWay() < 0xE4)
			{
				new CAIProc_LookAt(this, 0, &this->field_240, 0, 0x50, 0x10);
				this->Play(ANIM_START);
				this->dumbAssPad++;
				break;
			}
			// 0x804E6458: no way there, so jump along or off the wall
			this->field_240 = player->mPos;
			this->field_240.vy = this->mPos.vy;
			{
				CVector where = this->mPos;
				i32 isBlocked = this->IsBlocked(&this->field_240, &this->mPos, &where);
				this->field_240 = where;
				this->Next(isBlocked ? LEAP_ALONG : JUMP_BACK, 1);
			}
			break;
		case 1:
			if (!this->mAnimFinished)
				break;
			this->field_1F8 = 0x1E;
			this->CycleAnim(ANIMS[this->mOnCeiling][ANIM_RUN], 1);
			this->dumbAssPad++;
			break;
		case 2:
		{
			CVector way = this->field_240 - this->mPos;
			normalize(&way);
			way *= this->mOnCeiling ? 12 : 9;
			this->mPos += way * this->field_80;
			if (this->mPlayerDist < 500)
			{
				// The PS1 game goes on here and can count the step twice,
				// then he is stuck.
				this->Play(ANIM_STOP);
				this->dumbAssPad++;
				break;
			}
			if (this->RunTimer(&this->field_1F8))
				break;
			this->StayInside();
			this->field_240 = player->mPos;
			this->field_240.vy = this->mPos.vy;
			i32 turned = this->FindWay();
			if (this->mSector == this->mPlayerSector && turned < 0xE4)
			{
				new CAIProc_LookAt(this, 0, &this->field_240, 0, 0x50, 0x10);
				this->field_1F8 = 0x1E;
				break;
			}
			this->Play(ANIM_STOP);
			this->dumbAssPad++;
			break;
		}
		case 3:
			if (this->mAnimFinished)
				this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804E6214
void CSm2Lizard::FollowWall(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->field_240 = this->field_1A8[this->field_1F0];
			if (this->field_1F0 > 1 && this->mFarFromWall
					&& Utils_CrapDist(this->field_240, this->mPos) > 800)
			{
				this->Next(LEAP_ALONG, 1);
				break;
			}
			if (this->FindWay() >= 0x39)
			{
				this->Next(TAUNT);
				break;
			}
			this->Play(ANIM_START);
			SMoveToInfo info;
			info.field_0 = this->field_240;
			info.field_C = 0x90;
			info.field_10 = 0x50;
			info.field_14 = 0x10;
			new CAIProc_MoveTo(this, &info, 1);
			this->dumbAssPad++;
			break;
		}
		case 1:
			if (this->mAnimFinished)
				this->Play(ANIM_RUN);
			// only when he is clear of the door, else he gets caught on its frame
			if (this->mSector == this->mPlayerSector && this->mFarFromWall)
			{
				this->Next(DECIDE);
				break;
			}
			if (!(this->field_288 & 1))
				break;
			this->field_288 &= ~1;
			if (this->field_1F0 > 1)
			{
				this->field_1F0--;
				this->dumbAssPad--;
				break;
			}
			this->Play(ANIM_STOP);
			this->dumbAssPad++;
			break;
		case 2:
			if (this->mAnimFinished)
				this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804E50F0
void CSm2Lizard::Climb(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			CVector target = this->mPos;
			target.vy = G_MECHLIST_PLAYER->mPos.vy;
			this->JumpTo(&target, 0x11, GRAVITY);
			SFX_PlayPos(0x835A, &this->mPos, 0);
			this->RunAnim(0x1C, 0, -1);
			this->dumbAssPad++;
			break;
		}
		case 1:
			if (this->mFrame > 1)
				this->LeaveGround();
			break;
		case 2:
			this->TurnOver(UPSIDE_DOWN, 0x11);
			if (this->FollowPath(0x7FFF, 0))
			{
				this->mOnCeiling = 1;
				this->field_2A8 |= NO_SET_HEIGHT;
				this->dumbAssPad++;
			}
			break;
		case 3:
			if (!this->mAnimFinished)
				break;
			this->mAngles.vz = UPSIDE_DOWN;
			this->Land();
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804E52F8
void CSm2Lizard::Drop(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->LeaveGround();
			this->mOnCeiling = 0;
			this->FallToGround(0xB);
			SFX_PlayPos(0x835B, &this->mPos, 0);
			this->RunAnim(0x1D, 0, -1);
			break;
		case 1:
			if (this->mFrame >= 1)
				this->dumbAssPad++;
			break;
		case 2:
			this->TurnOver(0, 0xB);
			if (this->FollowPath(0x7FFF, 0))
				this->dumbAssPad++;
			break;
		case 3:
			if (!this->mAnimFinished)
				break;
			this->mAngles.vz = 0;
			this->Land();
			this->OnFloor();
			this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804E2CA4
void CSm2Lizard::Hop(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->JumpTo(&this->mPos, 0x14, GRAVITY);
			this->Play(ANIM_HOP);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame <= 5)
				break;
			this->Look();
			this->LeaveGround();
			break;
		case 2:
			if (this->FollowPath(10, 4))
				this->Land();
			break;
		case 3:
			if (this->mAnimFinished)
				this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804E2E98
void CSm2Lizard::LeapAlong(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->AheadOfPlayer(0xF);
			this->dumbAssPad++;
			// and right on
		case 1:
		{
			i32 ground = Utils_GetGroundHeight(&this->field_240, 0x100, 0x800, 0);
			if (ground != -1)
				this->field_240.vy = ground - (this->field_21E << 12);
			this->JumpTo(&this->field_240, 0x1E, GRAVITY);
			SFX_PlayPos(0x8359, &this->mPos, 0);
			this->RunAnim(0xC, 0, -1);
			this->dumbAssPad++;
			break;
		}
		case 2:
			if (this->mFrame <= 4)
				break;
			this->Look();
			this->LeaveGround();
			break;
		case 3:
			if (this->FollowPath(0xD, 8))
				this->Land();
			break;
		case 4:
			if (this->mAnimFinished)
				this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804E3180
void CSm2Lizard::LeapNear(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->AheadOfPlayer(0xB);
			i32 ground = Utils_GetGroundHeight(&this->field_240, 0x100, 0x800, 0);
			if (ground != -1)
				this->field_240.vy = ground - (this->field_21E << 12);
			this->JumpTo(&this->field_240, 0x16, LEAP_GRAVITY);
			SFX_PlayPos(0x8359, &this->mPos, 0);
			this->RunAnim(0x2D, 0, -1);
			this->dumbAssPad++;
			break;
		}
		case 1:
			if (this->mFrame <= 4)
				break;
			this->Look();
			this->LeaveGround();
			break;
		case 2:
			if (this->FollowPath(10, 5))
				this->Land();
			break;
		case 3:
			if (this->mAnimFinished)
				this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804E3464
void CSm2Lizard::Bite(void)
{
	if (!this->dumbAssPad)
	{
		this->field_1FC = 25;
		this->Play(ANIM_BITE);
		SFX_PlayPos(0x8355, &this->mPos, 0);
		this->Look();
		this->Attack(0, 0x8000, 0);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
		this->Next(DECIDE);
}

// @Ok
// 0x804E357C
void CSm2Lizard::Claw(void)
{
	if (!this->dumbAssPad)
	{
		this->field_1FC = 10;
		SFX_PlayPos(0x8356, &this->mPos, 0);
		this->Look();
		i32 isRight = Rnd(2);
		this->Play(isRight ? ANIM_CLAW_RIGHT : ANIM_CLAW_LEFT);
		this->Attack(1, isRight ? 0x7A00 : 0x1E8, 0);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
		this->Next(DECIDE);
}

// @Ok
// 0x804E3704
void CSm2Lizard::Tail(void)
{
	if (!this->dumbAssPad)
	{
		this->Play(Rnd(2) ? ANIM_TAIL_RIGHT : ANIM_TAIL_LEFT);
		SFX_PlayPos(0x8357, &this->mPos, 0);
		this->Look();
		this->field_1FC = 0;
		this->Attack(2, 0x3E000000, 2);
		this->dumbAssPad++;
		return;
	}
	if (this->field_288 & 2)
	{
		this->field_288 &= ~2;
		CVector way = G_MECHLIST_PLAYER->mPos - this->mPos;
		hitPlayer(0xE, 9, 15, &way);
	}
	if (this->mAnimFinished)
		this->Next(DECIDE);
}

// @Ok
// 0x804E39B4
void CSm2Lizard::Grab(void)
{
	if (this->mHolds)
		this->HoldPlayer();
	switch (this->dumbAssPad)
	{
		case 0:
			// 0x804E38F8: he needs room around him
			for (i32 angle = 0; angle < 0x1000; angle += 0x400)
			{
				CVector end = this->mPos;
				end.vx += Cosine(angle) * 0x100;
				end.vz += Sine(angle) * 0x100;
				if (lineTest(&this->mPos, &end, 0, 0, 0))
				{
					this->Next(DECIDE);
					return;
				}
			}
			this->mHolds = 0;
			this->Look();
			this->RunAnim(0x12, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (!this->mAnimFinished)
			{
				if (!this->mHolds)
					this->TryGrab();
				break;
			}
			if (!this->mHolds)
			{
				this->Next(MISSED);
				break;
			}
			this->RunAnim(0x13, 0, -1);
			this->dumbAssPad++;
			break;
		case 2:
			if (!this->mAnimFinished)
				break;
			this->mHolds = 0;
			this->Next(THROW);
			break;
	}
}

// @Ok
// 0x804E407C
void CSm2Lizard::Throw(void)
{
	if (this->mPlayerCallback && this->mAnim == 0x14)
	{
		if (this->mFrame < 0x1C)
			this->HoldPlayer();
		else if (!G_MECHLIST_PLAYER->mAcc.vy)
		{
			CVector speed;
			Utils_GetVecFromMagDir(&speed, 0x30, &this->mAngles);
			this->ThrowPlayer(&speed);
		}
	}
	if (!this->dumbAssPad)
	{
		this->Neutralize();
		SFX_PlayPos(0x8358, &this->mPos, 0);
		this->RunAnim(0x14, 0, -1);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
	{
		this->PlayerHitWall();
		this->Next(DECIDE);
	}
}

// @Ok
// 0x804E41EC. Step 1 starts it with a place in field_240.
void CSm2Lizard::JumpBack(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->field_240 = G_MECHLIST_PLAYER->mPos;
			// and right on
		case 1:
		{
			// The PS1 code wants to go straight away from there, but tests
			// the length of the normalized way, so it is a random one.
			i32 angle = Rnd(0x1000);
			CVector target = this->field_240;
			target.vx += Sine(angle) * 0xFA;
			target.vz += Cosine(angle) * 0xFA;
			if (this->IsBlocked(&this->mPos, &target))
			{
				this->Next(DECIDE);
				break;
			}
			i32 ground = Utils_GetGroundHeight(&target, 0x100, 0x800, 0);
			if (ground != -1)
				target.vy = ground - (this->field_21E << 12);
			this->JumpTo(&target, 0x19, GRAVITY);
			SFX_PlayPos(0x8359, &this->mPos, 0);
			this->RunAnim(0x16, 0, -1);
			this->dumbAssPad = 2;
			break;
		}
		case 2:
			if (this->mFrame <= 8)
				break;
			this->LeaveGround();
			this->field_2A8 |= NO_SET_HEIGHT;
			this->Look();
			break;
		case 3:
			if (this->FollowPath(0x20, 8))
			{
				this->Land();
				this->OnFloor();
			}
			break;
		case 4:
			if (this->mAnimFinished)
				this->Next(DECIDE);
			break;
	}
}

// @Ok
// The hit both kinds of pounce share: not again until he was away a while.
void CSm2Lizard::PounceHits(void)
{
	if (this->DistanceToPlayer(0) >= 200)
	{
		if (this->mTouchWait > 0)
			this->mTouchWait--;
		return;
	}
	if (this->mTouchWait < 1)
	{
		CVector way = G_MECHLIST_PLAYER->mPos - this->mPos;
		hitPlayer(0xE, 9, this->field_1FC, &way);
	}
	this->mTouchWait = 5;
}

// @Ok
// 0x804E455C
void CSm2Lizard::Pounce(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	switch (this->dumbAssPad)
	{
		case 0:
		{
			this->field_240 = player->mPos + player->mVel * 0xB;
			if ((player->mVel.vx || player->mVel.vy || player->mVel.vz)
					&& this->IsBlocked(&this->mPos, &this->field_240))
			{
				this->field_240 = player->mPos;
				if (this->IsBlocked(&this->mPos, &this->field_240))
				{
					this->Next(TAUNT);
					break;
				}
			}
			this->field_1FC = 15;
			this->mTouchWait = 0;
			i32 ground = Utils_GetGroundHeight(&this->field_240, 0x100, 0x800, 0);
			if (ground != -1)
				this->field_240.vy = ground - (this->field_21E << 12);
			this->JumpTo(&this->field_240, 0x16, LEAP_GRAVITY);
			SFX_PlayPos(0x8359, &this->mPos, 0);
			this->RunAnim(0x2D, 0, -1);
			this->dumbAssPad++;
			break;
		}
		case 1:
			if (this->mFrame < 5)
				break;
			this->LeaveGround();
			this->field_2A8 |= NO_SET_HEIGHT;
			this->Look();
			break;
		case 2:
			if (this->FollowPath(10, 5))
			{
				this->Land();
				this->OnFloor();
			}
			this->PounceHits();
			break;
		case 3:
			if (this->mAnimFinished)
				this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804E49A0. At a player who hangs on a wall, then down again.
void CSm2Lizard::PounceUp(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			if (this->PlayerBlocked())
			{
				this->Next(CHASE);
				break;
			}
			this->field_1FC = 15;
			this->mTouchWait = 0;
			this->JumpTo(&G_MECHLIST_PLAYER->mPos, 2, GRAVITY);
			this->RunAnim(0x2D, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame <= 4)
				break;
			this->LeaveGround();
			this->field_2A8 |= NO_SET_HEIGHT;
			break;
		case 2:
			if (this->FollowPath(10, 5))
				this->dumbAssPad++;
			this->PounceHits();
			break;
		case 3:
			this->FallToGround(2);
			this->dumbAssPad++;
			break;
		case 4:
			if (this->FollowPath(10, 0))
			{
				this->Land();
				this->OnFloor();
			}
			break;
		case 5:
			if (this->mAnimFinished)
				this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804E4D60 and 0x804E3FFC
void CSm2Lizard::PlayOnce(i32 anim)
{
	if (!this->dumbAssPad)
	{
		this->RunAnim(anim, 0, -1);
		this->dumbAssPad++;
	}
	else if (this->mAnimFinished)
		this->Next(DECIDE);
}

// @Ok
// 0x804E5508. With the secret end he gives up after 15 darts and no other hit.
// The PS1 code never leaves step 1 when the last hit finds him at the ceiling.
// Here he falls down first, as he does in FallOff.
void CSm2Lizard::Defeated(i32 forGood)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->dumbAssPad = this->mOnCeiling ? 1 : 3;
			break;
		case 1:
			this->RunAnim(0x1D, 0, -1);
			SFX_PlayPos(0x835B, &this->mPos, 0);
			this->FallToGround(0xB);
			this->mOnCeiling = 0;
			this->dumbAssPad++;
			break;
		case 2:
			if (this->mPathLength)
			{
				this->TurnOver(0, 0xB);
				this->FollowPath(0x7FFF, 0);
				break;
			}
			this->mAngles.vz = 0;
			if (!this->mAnimFinished)
				break;
			this->OnFloor();
			this->dumbAssPad++;
			break;
		case 3:
			// he may have been hit in the middle of a jump
			this->mAngles.vz = 0;
			this->field_2A8 &= ~NO_SET_HEIGHT;
			this->RunAnim(0x11, 0, -1);
			SFX_PlayPos(0x835F, &this->mPos, 0);
			this->dumbAssPad++;
			break;
		case 4:
			if (!this->mAnimFinished)
				break;
			if (forGood)
			{
				this->SendDeathPulse();
				this->field_2A8 |= 0x4000;
			}
			else
				this->Baddy_SendSignal();
			this->field_2A8 |= 0x10000;
			this->dumbAssPad++;
			break;
	}
}

// @Ok
// 0x804E5654. The armour is off as long as this takes.
void CSm2Lizard::Stagger(void)
{
	i32 step = this->dumbAssPad;
	if (step && !this->mAnimFinished)
		return;
	switch (step)
	{
		case 0:
			// not in the PS1 code: he can be hit in the turn of a climb
			this->mAngles.vz = 0;
			this->mRMinor = RADIUS;
			this->mCBodyFlags |= BODY_CAN_HIT;
			this->RunAnim(0xD, 0, -1);
			break;
		case 1:
			if (this->mShielded)
			{
				this->Next(DECIDE);
				return;
			}
			this->RunAnim(0xE, 0, -1);
			break;
		case 2:
		case 3:
		case 4:
			if (this->mShielded)
			{
				this->dumbAssPad = 5;
				return;
			}
			this->RunAnim(0xF, 0, -1);
			break;
		case 5:
			this->RunAnim(0x10, 0, -1);
			break;
		case 6:
			this->Next(DECIDE);
			this->ShieldOn();
			return;
	}
	this->dumbAssPad++;
}

// @Ok
// 0x804E57E4
void CSm2Lizard::FallOff(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->FallToGround(5);
			this->RunAnim(0x28, 0, -1);
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mFrame <= 0)
				break;
			this->mOnCeiling = 0;
			this->LeaveGround();
			break;
		case 2:
			this->TurnOver(0, 5);
			if (this->FollowPath(0x7FFF, 0))
				this->dumbAssPad++;
			break;
		case 3:
			if (!this->mAnimFinished)
				break;
			this->mAngles.vz = 0;
			this->Land();
			this->OnFloor();
			this->RunAnim(0x29, 0, -1);
			break;
		case 4:
			if (this->mAnimFinished)
				this->Next(DECIDE);
			break;
	}
}

// @Ok
// 0x804E59F0
void CSm2Lizard::Webbed(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->Play(ANIM_WEBBED);
			this->dumbAssPad = 1;
			break;
		case 1:
			this->RunTimer(&this->mWebTimer);
			if (!this->mAnimFinished)
				break;
			if (this->mWebTimer < 1)
			{
				SFX_PlayPos(0x835C, &this->mPos, 0);
				this->Play(ANIM_FREE);
				this->dumbAssPad = 2;
			}
			else
				this->Play(ANIM_STRUGGLE);
			break;
		case 2:
			if (this->mAnimFinished || this->mFrame > 5)
				this->Send(MESSAGE_BURST_WEB);
			if (this->mAnimFinished)
				this->Next(DECIDE);
			break;
	}
}

// @Ok
// The messages of 0x804E1714
void CSm2Lizard::ReadMessages(void)
{
	if (!this->pMessage)
		return;
	for (CMessage* message = this->pMessage; message; message = message->mNext)
	{
		i32 state = this->field_31C.bothFlags;
		message->field_10 |= 1;
		if (state == SECRET_END || state == DEFEATED)
			continue;
		switch (message->field_14)
		{
			case MESSAGE_YANKED:
				this->Send(MESSAGE_BURST_YANK);
				this->Send(MESSAGE_BURST_WEB);
				break;
			case MESSAGE_WEBBED:
			{
				// the PS1 code only asks for mReading here, and a web in the
				// scene would stop it for good
				if (this->mInScene)
				{
					this->Send(MESSAGE_BURST_WEB);
					break;
				}
				if (state == WEBBED)
					this->dumbAssPad = 1;
				else
				{
					this->CleanUpAIProcList(1);
					this->Next(WEBBED);
					this->mWebAmount = 0;
				}
				i32 amount = Sm2_WebAmount(this);
				if (amount)
				{
					i32 ticks = Utils_GetValueFromDifficultyLevel(200, 150, 100, 75);
					this->mWebTimer += (amount - this->mWebAmount) * ticks * 0x28 >> 12;
					this->mWebAmount = amount;
				}
				break;
			}
			case MESSAGE_BURST_WEB:
				Sm2_BurstWeb(&this->field_104);
				break;
			case MESSAGE_BURST_YANK:
				Sm2_BurstWeb(&this->field_10C);
				break;
		}
	}
	this->CleanUpMessages(0, 0);
}

// @Ok
// 0x804E1714
void CSm2Lizard::AI(void)
{
	this->RunTimer(&this->mHurtTimer);
	Sm2_SetBossHurt(this->mHurtTimer);
	if ((this->mAnim == 2 && (this->mFrame == 0 || this->mFrame == 9 || this->mFrame == 10
				|| this->mFrame == 0x14))
			|| (this->mAnim == 0x20 && (this->mFrame == 0 || this->mFrame == 7
				|| this->mFrame == 8 || this->mFrame == 0x13)))
		SFX_PlayPos(0x8360, &this->mPos, 3);
	if (!this->RunTimer(&this->mStaggerTimer) && this->mHitsTaken > 1)
		this->mHitsTaken = 0;
	if (this->mSecretTimer && !this->RunTimer(&this->mSecretTimer) && this->mOnlyAntidote)
	{
		gSm2LizardBonus = 1;
		this->Next(SECRET_END);
	}
	if (this->mShielded)
	{
		this->mGlow += this->mGlowStep;
		if (this->mGlow < GLOW_STEP)
			this->mGlowStep = GLOW_STEP;
		if (this->mGlow > GLOW_MAX)
		{
			this->mGlow = GLOW_MAX;
			this->mGlowStep = -GLOW_STEP;
		}
	}
	else if (this->field_31C.bothFlags != STAGGER)
		this->ShieldOn();
	this->FindSectors();
	// looks for the floor all the time while he runs in
	this->SetHeight(this->mInScene, 100, 600);

	if (this->field_31C.bothFlags == DECIDE)
	{
		this->Neutralize();
		this->Choose();
	}
	switch (this->field_31C.bothFlags)
	{
		case START: this->Next(SCENE); break;
		case SCENE: this->Scene(); break;
		case CHASE: this->Chase(); break;
		case FOLLOW_WALL: this->FollowWall(); break;
		case CLIMB: this->Climb(); break;
		case DROP: this->Drop(); break;
		case HOP: this->Hop(); break;
		case LEAP_ALONG: this->LeapAlong(); break;
		case LEAP_NEAR: this->LeapNear(); break;
		case BITE: this->Bite(); break;
		case CLAW: this->Claw(); break;
		case TAIL: this->Tail(); break;
		case GRAB: this->Grab(); break;
		case MISSED: this->PlayOnce(0x15); break;
		case THROW: this->Throw(); break;
		case JUMP_BACK: this->JumpBack(); break;
		case POUNCE: this->Pounce(); break;
		case POUNCE_UP: this->PounceUp(); break;
		case TAUNT: this->PlayOnce(ANIMS[this->mOnCeiling][ANIM_TAUNT]); break;
		case SECRET_END: this->Defeated(0); break;
		case DEFEATED: this->Defeated(1); break;
		case STAGGER: this->Stagger(); break;
		case FALL_OFF: this->FallOff(); break;
		case WEBBED: this->Webbed(); break;
	}

	this->ReadMessages();
	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}
	this->StayInside();
	M3d_BuildTransform(this);
	this->SetShadow();
}

// @Ok
// 0x804E1EFC
i32 CSm2Lizard::Hit(SHitInfo* hit)
{
	i32 state = this->field_31C.bothFlags;
	if (this->mInScene || state == SECRET_END || state == DEFEATED || this->mPlayerCallback)
		return 1;
	if (this->field_104.pWhatever)
		this->Send(MESSAGE_BURST_WEB);
	i32 kind = Sm2_BossHitKind(hit);
	if (kind == SM2_HIT_ANTIDOTE)
	{
		this->mShielded = 0;
		this->mHitsLeft = Utils_GetValueFromDifficultyLevel(8, 6, 5, 4);
		this->mHurtTimer = HURT_TICKS;
		if (++this->mAntidotes == ANTIDOTE_GOAL && this->mOnlyAntidote)
			this->mSecretTimer = 0xE10;
		SFX_PlayPos(0x835D, &this->mPos, 0);
	}
	else
	{
		this->mOnlyAntidote = 0;
		this->mHitsLeft--;
		if (!this->mShielded && this->mHitsLeft < 1)
			this->ShieldOn();
		this->mHitsTaken++;
	}

	if (!this->mShielded)
	{
		if (kind != SM2_HIT_ANTIDOTE && !this->mHurtTimer)
			SFX_PlayPos((Rnd(3) + 0x352) | 0x8000, &this->mPos, 0);
		this->mHurtTimer = HURT_TICKS;
		i32 damage = static_cast<u16>(hit->field_8);
		if (kind == SM2_HIT_WEB || kind == SM2_HIT_DOME)
			damage >>= 1;
		if (hit->field_0 & 4)
			this->mHealth -= static_cast<i16>(damage);
	}
	else if (hit->field_8 && kind != HIT_HARMLESS)
		this->mHealth--;

	if (this->mHealth < 1)
	{
		this->mHealth = 0;
		this->Next(DEFEATED);
		return 1;
	}
	if (this->mHitsTaken > 1)
		this->mStaggerTimer = STAGGER_TICKS;
	if (!this->mStaggerTimer)
	{
		this->CleanUpAIProcList(1);
		this->Next(this->mOnCeiling ? FALL_OFF : STAGGER);
	}
	return 1;
}

// @Ok
// 0x804E5F94
void CSm2Lizard::CreateCombatImpactEffect(CVector* pos, i32)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (player->field_8E8 || player->field_8E9)
		player->KnockSpideyFromCrawlPosition();
	new CCombatImpactRing(pos, 0x12, 0x6C, 0x12, 0x180, 0x700, 0x90);
	new CCombatImpactRing(pos, 0x48, 0x90, 0x48, 0xC0, 0x380, 0x48);
}

// @Ok
// 0x804E00A4
CBody* Sm2_CreateLizard(i16* pData, i32 node)
{
	return node ? new CSm2Lizard(pData, node) : 0;
}

// @Ok
CBody* Sm2_FindLizard(void)
{
	return gLizard;
}

// @Ok
// 0x804E6778
i32 Sm2_LizardIsShielded(void)
{
	return gLizard && gLizard->mShielded;
}

// @Ok
i32 Sm2_LizardGlow(void)
{
	return gLizard ? gLizard->mGlow : 0;
}
