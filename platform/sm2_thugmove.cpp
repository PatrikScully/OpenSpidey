#include "sm2_thugmove.h"

#include <cstring>

#include "../src/ai.h"
#include "../src/bit.h"
#include "../src/bit2.h"
#include "../src/chopper.h"
#include "../src/effects.h"
#include "../src/exp.h"
#include "../src/m3dcolij.h"
#include "../src/m3dutils.h"
#include "../src/m3dzone.h"
#include "../src/message.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2redbook.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/thug.h"
#include "../src/trig.h"
#include "../src/utils.h"

const i32 HAMMERHEAD_LEVEL = 0x401;
// from here on he looks for cover first
const u32 COVER_DISTANCE = 750;

// @Bogus
static i32 inYardLevel(CThug* thug)
{
	i32 level = thug->field_3B8;
	return level == 0x301 || level == 0x302 || level == 0x505;
}

// @Bogus
// mType is 304 for the types 304 and 334 and 312 for 312 and 330.
static i32 isThug(CThug* thug)
{
	return thug->mType == 304;
}

// @Bogus
static void setState(CThug* thug, i32 state)
{
	thug->field_31C.bothFlags = state;
	thug->dumbAssPad = 0;
}

// @Ok
void Sm2_InitThugMove(CThug* thug)
{
	memset(&thug->mMove, 0, sizeof(thug->mMove));
}

// @Ok
// The sounds are in the thug functions of the module: Hit 0x806E2CB0, Fall
// 0x806E9448, Caution 0x806E330C, PlaySounds 0x806EA784 and so on.
u32 Sm2_ThugSound(u32 sound)
{
	switch (sound)
	{
		case 0x2A:
			return 0x16;		// the grenade hits something
		case 0x8029:
			return 0x8288;		// and explodes
		case 0x800E:
		case 0x800F:
			return 0x82BC;		// caught in a web, or he saw the player
		case 0x8010:
			return 0x82BD;
		case 0x8015:
		case 0x8016:
			return 0x82BE;		// dead
		case 0x8017:
			return 0x82BF;
		case 0x8018:
			return 0x82C0;		// falls
		case 0x8019:
		case 0x801B:
		case 0x801C:
			return 0x82C1;
		case 0x801A:
			return 0x82C2;
		case 0x801F:
			return 0x801E;
		case 0x8021:
		case 0x8022:
		case 0x8023:
			return 0x8020;		// steps
		case 0x8024:
			return 0x82C4;		// Spider-Man is dead
		case 0x802B:
		case 0x802C:
			return 0x8000;		// the body falls down
		case 0x802D:
			return 0;			// a torn web, only in the first game
		case 0x8002:
		case 0x8003:
		case 0x8009:
		case 0x800A:
			return 0x81E2;		// a shot
		case 0x8006:
		case 0x8007:
		case 0x8025:
		case 0x8026:
			return 0;			// the shot hits the player
		case 0x800C:
		case 0x800D:
		case 0x8027:
		case 0x8028:
			return 0x81E6;		// and the wall
		case 0x8011:			// he spits
		case 0x8014:			// he hits
			return 0;
		default:
			return sound;
	}
}

// @Ok
// 0x806E446C, 0x806E38AC and 0x806E5000. The faster numbers of the first game
// are only left for the guards of e5m5.
i32 Sm2_ThugSpeed(CThug* thug, i32 run)
{
	if (isThug(thug) && thug->field_3B8 == 0x505)
		return run ? 192 : 120;
	return run ? 144 : 48;
}

// @Ok
// 0x806E161C with the numbers from 0x806E4AB8. The parts have another order in
// each model.
i32 Sm2_ThugAttackParts(CThug* thug, i32 attack)
{
	// thug, mercthug, yrdguard, hamthug
	static const i32 punch[4] = { 0x210, 0x210, 0x280, 0x3000 };
	static const i32 kick[4] = { 0x4000, 0x8000, 4, 0x40 };
	static const i32 longPunch[4] = { 0x600, 0x600, 0x600, 0x2400 };

	i32 model = 0;
	if (!isThug(thug))
		return 0x188D;
	if (inYardLevel(thug))
		model = 2;
	else if (thug->field_3B8 == HAMMERHEAD_LEVEL)
		model = 3;
	else if (!strncmp(PSXRegion[thug->mRegion].Filename, "merc", 4))
		model = 1;
	if (attack == 3)
		return kick[model];
	return attack == 4 ? longPunch[model] : punch[model];
}

// @Bogus
static i32 voiceIsOn(void)
{
	i32 state = Redbook_XAStat();
	return state != 0 && state != 4;
}

// @Ok
// The lines are only spoken in the first three chapters and not while another
// voice is heard.
void Sm2_ThugSay(CThug* thug, i32 line)
{
	if (thug->field_3B8 < 0x400 && !voiceIsOn())
		Redbook_XAPlayPos(0x28, line, &thug->mPos, 5);
}

// @Ok
// From 0x806EA42C
void Sm2_ThugGuardTalk(CThug* thug)
{
	if (thug->mPlayerDist >= 0x400 || voiceIsOn() || Rnd(4))
		return;
	if (thug->field_3B8 == HAMMERHEAD_LEVEL)
		Redbook_XAPlayPos(0x2A, 10 + Rnd(3), &thug->mPos, 5);
	else
		Sm2_ThugSay(thug, 14);
}

// @Ok
// 0x806E55B4
void Sm2_ThugStartWarning(CThug* thug)
{
	if (thug->mSm2.mWarnTimer < 1)
		thug->mSm2.mWarnTimer = thug->mSm2.mWarnDelay;
}

// @Ok
// 0x806E55D8, runs in each frame
void Sm2_ThugWarnOthers(CThug* thug)
{
	static const i32 types[4] = { 304, 312, 334, 330 };
	SSm2Thug* data = &thug->mSm2;
	if (data->mWarnTimer > 0)
	{
		data->mWarnTimer -= thug->field_80;
		if (data->mWarnTimer < 0)
			data->mWarnTimer = 0;
	}
	if (data->mWarnTimer)
		return;
	data->mWarnTimer = -1;

	CBaddy* other = 0;
	for (i32 i = 0; i < 4 && !other; i++)
		other = thug->GetClosest(types[i], 0);
	if (!other)
		return;
	if (!Sm2_ThugCanBeWarned(static_cast<CThug*>(other)))
		return;
	if (!voiceIsOn() && thug->mPlayerDist < 0x400 && thug->mHealth > 5)
	{
		i32 pick = Rnd(15);
		if (pick < 2)
			Redbook_XAPlayPos(0x28, pick ? 11 : 0, &thug->mPos, 5);
	}
	new CMessage(thug, other, 7, 0);
}

// ---------------------------------------------------------------------------

// @Bogus
static i32 lineHits(SLineInfo* line, const CVector& from, const CVector& to)
{
	memset(line, 0, sizeof(*line));
	line->StartCoords = from;
	line->EndCoords = to;
	M3dColij_InitLineInfo(line);
	M3dZone_LineToItem(line, 1);
	return line->pItem != 0;
}

// @Ok
// 0x806E3420. He saw the player from far away: a place behind something, and
// next to it a place from where he can shoot.
i32 Sm2_ThugFindCover(CThug* thug)
{
	thug->mMove.mInCover = 0;
	if (thug->mPlayerDist < COVER_DISTANCE)
		return 0;

	SLineInfo line;
	CVector* player = &G_MECHLIST_PLAYER->mPos;
	if (lineHits(&line, thug->mPos, *player))
		return 0;

	CVector away = thug->mPos - *player;
	i32 length = away.Length();
	if (!length)
		return 0;
	away /= length;
	CSVector aim;
	aim.vx = aim.vy = aim.vz = 0;
	Utils_CalcAim(&aim, &thug->mPos, player);

	for (i32 i = 2; i < 10; i++)
	{
		CSVector angle = aim;
		angle.vy = static_cast<i16>((aim.vy - (i & 1) * (i / 2) * 0x80) & 0xFFF);
		CVector end;
		Utils_GetVecFromMagDir(&end, thug->mPlayerDist, &angle);
		end += thug->mPos;
		if (!lineHits(&line, thug->mPos, end))
			continue;

		i32 distance = line.Distance - 250;
		if (distance < 1)
			distance = 1;
		CVector cover = line.Position;
		CVector back = cover - *player;
		length = back.Length();
		if (!length)
			continue;
		back /= length;
		back *= 250;
		cover += back;

		CVector side = (thug->mPos - away * distance) - cover;
		for (i32 step = 1; step < 5; step++)
		{
			CVector peek = cover + (side * step) / 4;
			if (lineHits(&line, *player, peek))
				continue;
			CVector hit;
			i32 path = thug->PathCheck(&thug->mPos, &cover, &hit, 55);
			if (path && (path != 2 || Utils_CrapDist(hit, cover) >= 100))
				continue;
			path = thug->PathCheck(&cover, &peek, &hit, 55);
			if (path && path != 4)
				continue;
			thug->mMove.mCover = cover;
			thug->mMove.mPeek = peek;
			thug->mMove.mInCover = 1;
			return 1;
		}
	}
	return 0;
}

// @Ok
// The end of the states that shoot or throw.
i32 Sm2_ThugAfterShot(CThug* thug)
{
	return thug->mMove.mInCover ? SM2_THUG_COVER : 28;
}

// @Bogus
static void runTo(CThug* thug, const CVector& target)
{
	SMoveToInfo move;
	move.field_0 = target;
	move.field_C = Sm2_ThugSpeed(thug, 1);
	move.field_10 = 70;
	move.field_14 = 193;
	new CAIProc_MoveTo(thug, &move, 1);
}

// @Bogus
static i32 arrived(CThug* thug, i32 message)
{
	if (!(thug->field_288 & message))
		return 0;
	thug->field_288 &= ~message;
	return 1;
}

// @Ok
// 0x806E5000. State 31: run into the cover, wait, step out and shoot.
void Sm2_ThugInCover(CThug* thug)
{
	SLineInfo line;
	i32 distance;

	if (thug->mPlayerDist < COVER_DISTANCE)
	{
		thug->mMove.mInCover = 0;
		setState(thug, 23);
		return;
	}
	thug->mMove.mInCover = 1;
	switch (thug->dumbAssPad)
	{
		case 0:
			if (!lineHits(&line, thug->mMove.mCover, G_MECHLIST_PLAYER->mPos))
			{
				thug->mMove.mInCover = 0;
				setState(thug, 23);
				break;
			}
			thug->SetAnimMode(1, 0);
			runTo(thug, thug->mMove.mCover);
			thug->dumbAssPad++;
			break;
		case 1:
			thug->RunAppropriateAnim();
			if (!arrived(thug, 1))
				break;
			thug->dumbAssPad++;
			thug->field_1F8 = Rnd(60) + 30;
			// the PC number of animation 3 or 1
			thug->CycleAnim(isThug(thug) ? 4 : 1, 1);
			break;
		case 2:
			if (!thug->RunTimer(&thug->field_1F8))
				thug->dumbAssPad++;
			break;
		case 3:
			thug->SetAnimMode(1, 0);
			runTo(thug, thug->mMove.mPeek);
			thug->dumbAssPad++;
			break;
		case 4:
			thug->RunAppropriateAnim();
			if (!arrived(thug, 1))
				break;
			new CAIProc_LookAt(thug, G_MECHLIST_PLAYER, 0, 2, 100, 0);
			thug->dumbAssPad++;
			break;
		case 5:
			thug->RunAppropriateAnim();
			if (!arrived(thug, 2))
				break;
			distance = thug->DistanceToPlayer(4);
			if (!isThug(thug) && !thug->field_32C && distance > 500 && distance < thug->field_384)
			{
				setState(thug, 11);
				break;
			}
			thug->CheckToShoot(thug->DistanceToPlayer(2), 2);
			if (thug->field_31C.bothFlags == SM2_THUG_COVER)
			{
				thug->mMove.mInCover = 0;
				setState(thug, 23);
			}
			break;
	}
}

// ---------------------------------------------------------------------------

// A bullet that takes time to arrive (0x8009F540).
class CSm2ThugBullet : public CGLine
{
	public:
		CSm2ThugBullet(const CVector* from, const CVector* to, i32 damage);
		virtual void Move(void);

	private:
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
// 0x8002ED44 and 0x8002EDB0
CSm2ThugBullet::CSm2ThugBullet(const CVector* from, const CVector* to, i32 damage)
{
	this->mDamage = damage;
	this->mHitsWall = 0;
	this->mTail = 0;
	this->mHead = 0;
	this->SetRGB0(0, 0, 0);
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
	if (this->mLength < 5000)
		this->mLength = 5000;

	SLineInfo line;
	if (lineHits(&line, *from, *from + this->mDirection * this->mLength))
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

// @Ok
CVector CSm2ThugBullet::PointAt(i32 distance) const
{
	if (distance < 0)
		distance = 0;
	else if (distance > this->mLength)
		distance = this->mLength;
	return this->mFrom + this->mDirection * distance;
}

// @Ok
// 0x8002F124
void CSm2ThugBullet::Move(void)
{
	this->mTail += 300;
	this->mHead += 300;
	this->mStart = this->PointAt(this->mTail);
	this->mEnd = this->PointAt(this->mHead);

	if (this->mTail <= this->mLength)
	{
		CPlayer* player = G_MECHLIST_PLAYER;
		CVector place;
		if (!M3dColij_LineToSphere(&this->mStart, &this->mEnd, &place, player, 0, 0x1000))
			return;
		SHitInfo hit;
		memset(&hit, 0, sizeof(hit));
		hit.field_0 = 4;
		hit.field_8 = static_cast<u16>(this->mDamage);
		player->Hit(&hit);
	}
	else if (this->mHitsWall)
	{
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
			SFX_PlayPos(0x81E6, &this->mEnd, 0);
		}
	}
	this->Die();
}

// @Ok
void Sm2_ThugStopGunSound(CThug* thug)
{
	if (thug->mMove.mGunSound)
		SFX_Stop(thug->mMove.mGunSound);
	thug->mMove.mGunSound = 0;
}

// @Ok
// 0x806E6E9C. State 9 of the men of Hammerhead: a burst of slow bullets.
void Sm2_ThugMachineGun(CThug* thug)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	i32 noTarget = player->mHealth <= 0 || player->mHeldObject;
	switch (thug->dumbAssPad)
	{
		case 0:
			thug->field_330 = 600;
			thug->field_310 = 160;
			thug->Neutralize();
			if (thug->SetAnimMode(1, 1))
			{
				thug->dumbAssPad = 7;
				break;
			}
			thug->field_218 &= ~0x7000;
			new CAIProc_StateSwitchSendMessage(thug, 12);
			new CAIProc_StateSwitchSendMessage(thug, 17);
			thug->dumbAssPad++;
			break;
		case 1:
			new CAIProc_LookAt(thug, player, 0, 2, 130, 4);
			thug->CycleAnim(4, 1);
			thug->field_1F8 = 120;
			thug->dumbAssPad++;
			break;
		case 2:
			if (!thug->RunTimer(&thug->field_1F8))
			{
				thug->Neutralize();
				setState(thug, 4);
			}
			else if (noTarget)
				setState(thug, 10);
			else if (arrived(thug, 2))
			{
				thug->field_3A8 = player->mPos.vy;
				thug->dumbAssPad++;
			}
			break;
		case 3:
			if (noTarget)
			{
				setState(thug, 10);
				break;
			}
			thug->dumbAssPad++;
			thug->RunAnim(8, thug->mAnim == 8 ? thug->mFrame : 0, -1);
			break;
		case 4:
			if (!thug->mAnimFinished)
				break;
			thug->RunAnim(7, 0, -1);
			thug->dumbAssPad++;
			if (!thug->mMove.mGunSound)
				thug->mMove.mGunSound = SFX_PlayPos(0x81E2, &thug->mPos, 0);
			thug->field_1F8 = 5;
			break;
		case 5:
			if (thug->mAnimFinished)
			{
				if (player->mHealth <= 0)
					thug->Victorious();
				thug->dumbAssPad++;
				break;
			}
			if (!thug->RunTimer(&thug->field_1F8))
			{
				CVector from, to;
				M3dUtils_GetHookPosition(reinterpret_cast<VECTOR*>(&from), thug, 1);
				M3dUtils_GetHookPosition(reinterpret_cast<VECTOR*>(&to), thug, 0);
				CVector way = to - from;
				from += way;
				way *= 6;
				to += way;
				thug->RotateTorsoToAimAtPlayer(from);
				thug->AutoAimPlease(&from, &to, &way, thug->field_380);
				new CGlowFlash(&from, 5, 100, 100, 255, 0x20, 0, 0, 0, 0, 50, 20, 1, 20, 10, 40, 20, 10, 1);
				new CSm2ThugBullet(&from, &to, thug->field_38C);
				thug->field_1F8 = 4;
			}
			if (player->mHeldObject || player->field_57C)
				setState(thug, 10);
			break;
		case 6:
			setState(thug, 10);
			break;
		case 7:
			if (thug->mAnimFinished)
				thug->dumbAssPad = 0;
			break;
	}
}

// @Ok
// 0x806E30F8. The talk of two thugs: what this one says and the answer.
i32 Sm2_ThugTalk(CThug* thug, i32* line, i32* disc, i32* answer, i32* answerDisc)
{
	static const u8 talks[6][3] =
	{
		{ 2, 0x2F, 13 }, { 8, 0x2E, 5 }, { 9, 0x2E, 9 },
		{ 15, 0x2E, 11 }, { 13, 0x2F, 8 }, { 14, 0x2E, 6 },
	};
	(void)thug;
	i32 talk = Rnd(6);
	*line = -talks[talk][0];
	*disc = talks[talk][1];
	*answer = talks[talk][2];
	*answerDisc = 0x2F;
	return 160;
}
