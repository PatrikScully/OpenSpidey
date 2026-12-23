#include "sm2_xmen.h"

#include <cstring>

#include "../src/baddy.h"
#include "../src/m3dutils.h"
#include "../src/ps2funcs.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2m3d.h"
#include "../src/ps2redbook.h"
#include "../src/spidey.h"
#include "../src/trig.h"
#include "../src/utils.h"

// Set while the player skips a scene (gSubmarinerDieRelated in baddy.cpp).
#define G_SKIP_CUTSCENE (*reinterpret_cast<u8*>(0x0060CFC4))
// Shows the compass while the rest of the panel is off (panel.cpp).
static u8* const gSynthInputScriptFlag = reinterpret_cast<u8*>(0x0060F770);

enum { BEAST = 348, ROGUE = 349, XAVIER = 350 };

enum EState { STATE_ARRIVE, STATE_SCRIPT, STATE_WAIT, STATE_LEAVE };

// Commands of the timed script in the node: i16 delay (-1 = at once), i16
// command, arguments.
enum ECommand
{
	CMD_PUT = 1,
	CMD_WALK = 2,
	CMD_VOICE = 4,
	CMD_FLY = 5,
	CMD_ANIM_FOR = 6,
	CMD_LOOK = 8,
	CMD_ANIM_UNTIL_SIGNAL = 0xF,
	CMD_SKIP_NODE = 0x10,
	CMD_COMPASS = 0x12,
	CMD_PULSE = 0x18,
	CMD_END = 0xFF
};

// Joint links and light of the models (0x80761A38 and up).
#define LINK(part, parent) part, parent, 0, 0, 0, 0
static i16 gBeastPose[] = { 0, 16, LINK(0, -1), LINK(8, 0), LINK(7, 8), LINK(12, 7),
	LINK(5, 0), LINK(4, 5), LINK(6, 4), LINK(2, 0), LINK(1, 2), LINK(3, 1),
	LINK(11, 7), LINK(10, 11), LINK(9, 10), LINK(14, 7), LINK(13, 14), LINK(15, 13) };
static i16 gRoguePose[] = { 0, 19, LINK(0, -1), LINK(7, 0), LINK(14, 7), LINK(6, 0),
	LINK(5, 6), LINK(4, 5), LINK(3, 0), LINK(2, 3), LINK(1, 2), LINK(10, 7),
	LINK(9, 10), LINK(8, 9), LINK(13, 7), LINK(12, 13), LINK(11, 12), LINK(15, 14),
	LINK(16, 15), LINK(17, 16), LINK(18, 17) };
static i16 gXavierPose[] = { 0, 12, LINK(0, -1), LINK(4, 0), LINK(3, 4), LINK(8, 3),
	LINK(1, 0), LINK(2, 0), LINK(7, 3), LINK(6, 7), LINK(5, 6), LINK(11, 3),
	LINK(10, 11), LINK(9, 10) };
#undef LINK

struct SFigure
{
	const char* model;
	i16* pose;
	i32 headPart;
	i32 headJoint;
	i32 height;
	i32 shadow;
	i32 backLight;
};
static const SFigure gFigures[3] =
{
	{ "beast", gBeastPose, 12, 3, 0x23, 0, 1100 },
	{ "rogue", gRoguePose, 14, 2, 100, 0x2D, 1920 },
	{ "xavier", gXavierPose, 8, 3, 0x4B, 0x4B, 1920 },
};

// A command that is still running.
struct SRunning
{
	i32 command;
	i32 value;
	i32 ticks;
	CVector goal;
};

class CSm2XMan : public CBaddy
{
	public:
		CSm2XMan(i32 type, i16* pData, i32 node);
		virtual ~CSm2XMan(void);
		virtual void AI(void);
		virtual i32 Hit(SHitInfo*);

	private:
		enum { MAX_RUNNING = 16 };

		void Physics(void);
		void Halt(void);
		void NextState(i32 state);
		void Arrive(void);
		void Leave(void);
		void SkipToEnd(void);
		void ReadScript(void);
		void RunScript(void);
		i32 RunOne(SRunning* running);
		i32 Walk(SRunning* running);
		void Add(i32 command, i32 value, i32 ticks, const CVector* goal);
		void Remove(i32 index);
		void TurnHead(void);
		void Shadow(void);

		const SFigure* mFigure;
		SLight mLight;
		i32 mStep;
		i32 mStay;
		i32 mLookNode;
		i32 mSkipNode;
		i32 mGravity;
		i32 mGround;
		i32 mReading;
		u32 mClock;
		i16* mScript;
		SRunning mRunning[MAX_RUNNING];
		i32 mNumRunning;
};

// @Ok
// 0x80760104
CSm2XMan::CSm2XMan(i32 type, i16* pData, i32 node)
{
	this->mFigure = &gFigures[type - BEAST];
	this->InitItem(this->mFigure->model);

	static const i16 direction[3][3] = { { -2047, -2896, -2047 }, { 0, 0, 4096 }, { 0, 0, -4096 } };
	static const i16 colour[3][3] = { { 2400, 1600, 1200 }, { 1200, 2000, 1200 }, { 1200, 1600, 2400 } };
	memset(&this->mLight, 0, sizeof(SLight));
	memcpy(this->mLight.LightMatrix, direction, sizeof(direction));
	memcpy(this->mLight.ColorMatrix, colour, sizeof(colour));
	for (i32 i = 0; i < 3; i++)
		this->mLight.BackColor[i] = this->mFigure->backLight;
	this->mpLight = &this->mLight;

	i16* p = this->SquirtAngles(this->SquirtPos(pData));
	this->mFlags |= 0x480;
	this->ShadowOn();
	this->mShadowScale = static_cast<u16>(this->mFigure->shadow);
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	this->mType = static_cast<u16>(type);
	this->mNode = static_cast<u16>(node);
	this->mRMinor = 0;
	this->field_21E = static_cast<i16>(this->mFigure->height);

	this->mStay = p[0] != 0;
	this->mScript = p + 1;
	this->mLookNode = 0;
	this->mSkipNode = 0;
	this->mGravity = 0;
	this->mGround = 0;
	this->mReading = 0;
	this->mClock = 0;
	this->mNumRunning = 0;
	this->NextState(STATE_ARRIVE);
	if (G_SKIP_CUTSCENE)
		this->CBaddy::Die(0);
}

// @Ok
CSm2XMan::~CSm2XMan(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	// the panel comes back when Beast is gone
	if (this->mType == BEAST)
		*gSynthInputScriptFlag = 1;
}

// @Ok
i32 CSm2XMan::Hit(SHitInfo*)
{
	return 0;
}

// @Ok
void CSm2XMan::NextState(i32 state)
{
	this->dumbAssPad = state;
	this->mStep = 0;
}

// @Ok
void CSm2XMan::Halt(void)
{
	this->mVel.vx = 0;
	this->mVel.vy = 0;
	this->mVel.vz = 0;
}

// @Ok
// 0x80761804
void CSm2XMan::Physics(void)
{
	i32 t = this->field_80;
	this->mAcc.vx = 0;
	this->mAcc.vz = 0;
	this->mAcc.vy = this->mGravity - this->mVel.vy / 16;
	this->mVel += this->mAcc * t;
	this->mPos += this->mVel * t + this->mAcc * (t * t) / 2;
	this->mAngles.vy = static_cast<i16>(this->mAngles.vy + this->mAngVel.vy * t);
	this->mAngles.Mask();
	this->mAngVel.vy = static_cast<i16>(this->mAngVel.vy + this->mAngAcc.vy * t);
	this->mAngVel %= this->mAngFric;
	this->mAngVel.KillSmall();
}

// @Ok
// State 0 of 0x80760418: Beast jumps down, the other two are just there.
void CSm2XMan::Arrive(void)
{
	CVector look = this->mPos;
	if (G_MECHLIST_PLAYER)
	{
		look.vx = G_MECHLIST_PLAYER->mPos.vx;
		look.vz = G_MECHLIST_PLAYER->mPos.vz;
		Utils_CalcAim(&this->mAngles, &this->mPos, &look);
	}
	if (this->mType == BEAST)
	{
		if (this->mStep == 0)
		{
			i32 ground = Utils_GetGroundHeight(&this->mPos, 0, 0x800, 0);
			if (ground == -1)
			{
				this->NextState(STATE_SCRIPT);
				return;
			}
			this->mGravity = 0x2000;
			this->mGround = (ground >> 12) - this->mFigure->height;
			this->RunAnim(2, 0, -1);
			this->mStep++;
			return;
		}
		if (this->mStep == 1)
		{
			// holds the landing frame until it is down
			if (this->mFrame > 9)
				this->mFrame = 9;
			if (this->mGround << 12 < this->mPos.vy)
			{
				SFX_PlayPos(9, &this->mPos, 0);
				this->mPos.vy = this->mGround << 12;
				this->mGravity = 0;
				this->Halt();
				this->mStep++;
			}
			return;
		}
		if (!this->mAnimFinished)
			return;
	}
	else
	{
		if (this->mType == XAVIER)
		{
			i32 ground = Utils_GetGroundHeight(&this->mPos, 0x100, 0x400, 0);
			if (ground != -1)
				this->mPos.vy = ground - (this->mFigure->height << 12);
		}
		this->mAnim = 99;
	}
	this->CycleAnim(0, 1);
	this->NextState(STATE_SCRIPT);
}

// @Ok
// State 3 of 0x80760418
void CSm2XMan::Leave(void)
{
	if (this->mType == BEAST)
	{
		if (this->mStep == 0)
		{
			this->RunAnim(1, 0, -1);
			this->mStep++;
		}
		else if (this->mStep == 1)
		{
			if (this->mFrame > 10)
			{
				this->Halt();
				this->mVel.vy = static_cast<i32>(0xFFFC4000);
				this->mGravity = 0x1000;
				this->mStep++;
			}
		}
		else if (this->mAnimFinished)
			this->CBaddy::Die(0);
		return;
	}
	if (this->mStep == 0)
	{
		this->mRGB = 0x202020;
		this->mScale.vx = 0x1000;
		this->mScale.vy = 0x1000;
		this->mScale.vz = 0x1000;
		this->mFlags = static_cast<u16>((this->mFlags & 0xFB7F) | 0xC00);
		this->mStep++;
		return;
	}
	i32 level = static_cast<i32>(this->mRGB & 0xFF) - this->field_80;
	if (level < 0)
		this->CBaddy::Die(0);
	else
		this->mRGB = level * 0x10101;
}

// @Ok
// 0x80760D8C
void CSm2XMan::Add(i32 command, i32 value, i32 ticks, const CVector* goal)
{
	if (this->mNumRunning >= MAX_RUNNING)
		return;
	SRunning* running = &this->mRunning[this->mNumRunning++];
	memset(running, 0, sizeof(SRunning));
	running->command = command;
	running->value = value;
	running->ticks = ticks;
	if (goal)
		running->goal = *goal;
}

// @Ok
// 0x80760C50
void CSm2XMan::Remove(i32 index)
{
	for (i32 i = index; i + 1 < this->mNumRunning; i++)
		this->mRunning[i] = this->mRunning[i + 1];
	this->mNumRunning--;
}

// @Ok
void CSm2XMan::ReadScript(void)
{
	while (this->mReading)
	{
		i16* p = this->mScript;
		if (p[0] != -1 && this->mClock < static_cast<u32>(static_cast<i32>(p[0])))
			return;
		this->mClock = 0;
		i32 command = p[1];
		p += 2;
		CVector pos;
		memset(&pos, 0, sizeof(pos));
		switch (command)
		{
			case CMD_PUT:
				Trig_GetPosition(&pos, p[0]);
				this->mPos = pos;
				this->mPos.vy = Utils_GetGroundHeight(&pos, 0, 0x800, 0)
					- (this->mFigure->height << 12);
				p++;
				break;
			case CMD_WALK:
				for (i32 i = this->mNumRunning - 1; i >= 0; i--)
					if (this->mRunning[i].command == CMD_ANIM_FOR)
						this->Remove(i);
				Trig_GetPosition(&pos, p[0]);
				this->Add(CMD_WALK, p[1], 0, &pos);
				p += 2;
				this->mReading = 0;
				if (this->mType == ROGUE && (this->mAnim == 4 || this->mAnim == 0))
					this->RunAnim(this->mAnim == 4 ? 5 : 1, 0, -1);
				break;
			case CMD_VOICE:
				Redbook_XAPlay(p[0], p[1], p[2]);
				p += 3;
				break;
			case CMD_FLY:
				Trig_GetPosition(&pos, p[0]);
				this->Add(CMD_FLY, p[1], 0, &pos);
				p += 2;
				this->mReading = 0;
				break;
			case CMD_ANIM_FOR:
				this->Add(CMD_ANIM_FOR, p[0], p[1] + this->field_80, 0);
				p += 2;
				break;
			case CMD_LOOK:
				this->Add(CMD_LOOK, p[0], p[1] + this->field_80, 0);
				p += 2;
				this->ApplyPose(this->mFigure->pose);
				break;
			case CMD_ANIM_UNTIL_SIGNAL:
				this->Add(CMD_ANIM_UNTIL_SIGNAL, 0, 0, 0);
				this->mReading = 0;
				if (this->mAnim != p[0])
					this->RunAnim(p[0], 0, -1);
				p++;
				break;
			case CMD_SKIP_NODE:
				this->mSkipNode = *p++;
				break;
			case CMD_COMPASS:
				*gSynthInputScriptFlag = *p++ != 0;
				break;
			case CMD_PULSE:
				Trig_SendPulseToNode(*p++);
				break;
			case CMD_END:
				this->mReading = 0;
				break;
			default:
				break;
		}
		this->mScript = p;
	}
}

// @Ok
// Returns 1 when it is there.
i32 CSm2XMan::Walk(SRunning* running)
{
	i32 flies = this->mType == ROGUE;
	CVector goal = running->goal;
	CVector from = this->mPos;
	if (!flies)
	{
		goal.vy = 0;
		from.vy = 0;
	}
	i32 distance = flies ? static_cast<i32>(Utils_Dist(goal, this->mPos))
		: Utils_XZDist(&goal, &this->mPos);
	if (distance >= 0x40)
	{
		CSVector aim;
		memset(&aim, 0, sizeof(aim));
		Utils_CalcAim(&aim, &from, &goal);
		Utils_GetVecFromMagDir(&this->mVel, 10, &aim);
		Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, aim, 8);
		if (flies && this->mAnimFinished)
		{
			if (this->mAnim == 5 || (this->mAnim == 1 && this->mAnimDir != 1))
				this->RunAnim(1, 0, -1);
			else
				this->CycleAnim(2, 1);
		}
		return 0;
	}

	this->Halt();
	memset(&this->mAngVel, 0, sizeof(CSVector));
	memset(&this->mAngAcc, 0, sizeof(CSVector));
	if (!flies)
		return 1;
	// Rogue lands first (1 backwards) or takes the hover pose (3)
	if (this->mAnimMode == 1)
	{
		if (running->value)
			this->RunAnim(3, 0, -1);
		else
			this->RunAnim(1, -1, 0);
		return 0;
	}
	if (!this->mAnimFinished)
		return 0;
	if (running->value)
	{
		if (this->mAnim == 3)
			this->CycleAnim(4, 1);
	}
	else if (this->mAnim == 1 && this->mAnimDir == -1)
		this->CycleAnim(0, 1);
	return 1;
}

// @Ok
// Returns 1 when the command is over.
i32 CSm2XMan::RunOne(SRunning* running)
{
	switch (running->command)
	{
		case CMD_WALK:
			if (!this->Walk(running))
				return 0;
			this->mReading = 1;
			return 1;
		case CMD_FLY:
		{
			if (Utils_Dist(running->goal, this->mPos) < 0x40)
			{
				this->mReading = 1;
				return 1;
			}
			CVector way = (running->goal - this->mPos) >> 12;
			VECTOR dir;
			dir.vx = way.vx;
			dir.vy = way.vy;
			dir.vz = way.vz;
			VectorNormal(&dir, &dir);
			this->mVel.vx = dir.vx * running->value;
			this->mVel.vy = dir.vy * running->value;
			this->mVel.vz = dir.vz * running->value;
			return 0;
		}
		case CMD_ANIM_FOR:
			running->ticks -= this->field_80;
			if (running->ticks < 0)
				return 1;
			if (this->mAnimFinished || this->mAnim != running->value)
				this->RunAnim(running->value, 0, -1);
			return 0;
		case CMD_LOOK:
			running->ticks -= this->field_80;
			if (running->ticks < 0)
			{
				this->mLookNode = 0;
				return 1;
			}
			this->mFlags |= 4;
			this->mLookNode = running->value;
			return 0;
		default:
			if (this->mInputFlags & 1)
			{
				this->mInputFlags &= ~1;
				this->mReading = 1;
				return 1;
			}
			if (this->mAnimFinished)
				this->RunAnim(this->mAnim, 0, -1);
			return 0;
	}
}

// @Ok
// The player skips the talk: go to the place it would end at.
void CSm2XMan::SkipToEnd(void)
{
	this->mReading = 0;
	this->mNumRunning = 0;
	this->Halt();
	if (!this->mSkipNode)
		return;
	Trig_GetPosition(&this->mPos, this->mSkipNode);
	u16* links = Trig_GetLinksPointer(this->mSkipNode);
	if (links[0])
	{
		CVector look;
		memset(&look, 0, sizeof(look));
		Trig_GetPosition(&look, links[1]);
		look.vy = this->mPos.vy;
		Utils_CalcAim(&this->mAngles, &this->mPos, &look);
	}
}

// @Ok
// 0x80760E14
void CSm2XMan::RunScript(void)
{
	this->mClock += this->field_80;
	if (G_SKIP_CUTSCENE)
		this->SkipToEnd();
	this->ReadScript();
	for (i32 i = 0; i < this->mNumRunning; )
	{
		if (this->RunOne(&this->mRunning[i]))
			this->Remove(i);
		else
			i++;
	}
	if (!this->mNumRunning && !this->mReading)
		this->NextState(this->mStay ? STATE_WAIT : STATE_LEAVE);
}

// @Ok
static i16 turnBy(i32 want, i32 have)
{
	i32 diff = static_cast<i16>(want) - have;
	if (diff > 0x800)
		diff -= 0x1000;
	else if (diff < -0x800)
		diff += 0x1000;
	if (diff > 0x30)
		diff = 0x30;
	if (diff < -0x30)
		diff = -0x30;
	return static_cast<i16>(have + diff);
}

// @Ok
void CSm2XMan::TurnHead(void)
{
	if (!this->mpJoints)
		return;
	CSVector aim;
	memset(&aim, 0, sizeof(aim));
	if (this->mLookNode)
	{
		SHook hook;
		memset(&hook, 0, sizeof(hook));
		hook.Offset = static_cast<i16>(this->mFigure->headPart);
		CVector head, target;
		memset(&head, 0, sizeof(head));
		memset(&target, 0, sizeof(target));
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&head), this, &hook);
		Trig_GetPosition(&target, this->mLookNode);
		CVector way = (target - head) >> 12;
		// into the axes of the figure
		CVector local, zero;
		memset(&zero, 0, sizeof(zero));
		i32 out[3];
		for (i32 i = 0; i < 3; i++)
			out[i] = this->mTransform.m[0][i] * way.vx + this->mTransform.m[1][i] * way.vy
				+ this->mTransform.m[2][i] * way.vz;
		local.vx = out[0];
		local.vy = out[1];
		local.vz = out[2];
		Utils_CalcAim(&aim, &zero, &local);
	}
	SJoint* joint = &this->mpJoints[this->mFigure->headJoint];
	joint->Angles.vx = turnBy(aim.vx, joint->Angles.vx);
	joint->Angles.vy = turnBy(aim.vy, joint->Angles.vy);
}

// @Ok
void CSm2XMan::Shadow(void)
{
	if (!this->mGround)
	{
		this->KillShadow();
		return;
	}
	this->ShadowOn();
	i32 height = this->mGround - (this->mPos.vy >> 12);
	if (height > 0x400)
		height = 0x400;
	if (height < 0)
		height = 0;
	this->mShadowScale = static_cast<u16>(((0x400 - height) * 0x41) >> 10);
	this->mShadowPos = this->mPos;
	this->mShadowPos.vy = (this->mGround + this->mFigure->height) << 12;
}

// @Ok
// 0x80760418
void CSm2XMan::AI(void)
{
	if (G_SKIP_CUTSCENE)
	{
		this->CBaddy::Die(0);
		return;
	}
	this->Physics();
	if (this->pMessage)
		this->CleanUpMessages(1, 0);

	switch (this->dumbAssPad)
	{
		case STATE_ARRIVE:
			this->Arrive();
			break;
		case STATE_SCRIPT:
			if (this->mStep == 0)
			{
				this->mReading = 1;
				this->mStep = 1;
			}
			this->RunScript();
			break;
		case STATE_WAIT:
			if (this->mAnimFinished)
				this->CycleAnim(0, 1);
			if (this->mInputFlags & 1)
			{
				this->mInputFlags &= ~1;
				this->NextState(STATE_LEAVE);
			}
			break;
		default:
			this->Leave();
			break;
	}

	this->TurnHead();
	if (this->mFlags & 4)
		this->ApplyPose(this->mFigure->pose);
	else
		M3d_BuildTransform(this);
	this->Shadow();
}

// @Ok
CBody* Sm2_CreateXMan(i32 type, i16* pData, i32 node)
{
	return new CSm2XMan(type, pData, node);
}
