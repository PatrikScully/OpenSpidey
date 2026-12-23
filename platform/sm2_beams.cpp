#include "sm2_beams.h"

#include <cstring>

#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/m3dcolij.h"
#include "../src/m3dutils.h"
#include "../src/m3dzone.h"
#include "../src/ob.h"
#include "../src/ps2lowsfx.h"
#include "../src/shell.h"
#include "../src/spidey.h"
#include "../src/trig.h"
#include "../src/utils.h"
#include "../src/web.h"

static i32 gLaserOnPlayer;

// @Ok
i32 Sm2_GetLaserOnPlayer(void)
{
	return gLaserOnPlayer;
}

// @Ok
void Sm2_SetLaserOnPlayer(i32 on)
{
	gLaserOnPlayer = on;
}

// @Ok
static void setLength(CVector* v, i32 length)
{
	i32 now = v->Length();
	if (now)
		*v /= now;
	*v *= length;
}

// @Ok
static i32 hitsLevel(const CVector* from, const CVector* to, CVector* where)
{
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = *from;
	line.EndCoords = *to;
	M3dColij_InitLineInfo(&line);
	M3dZone_LineToItem(&line, 1);
	if (line.pItem && where)
		*where = line.Position;
	return line.pItem != 0;
}

// ----------------------------------------------------------------------- 421

class CSm2SearchLaser : public CBody
{
	public:
		CSm2SearchLaser(i32 node);
		virtual ~CSm2SearchLaser(void);
		virtual void AI(void);

	private:
		void SearchAround(void);
		void KeepNear(CVector* end, const CVector* player);

		CGouraudRibbon* mpRibbon;
		CVector mTarget;
		CVector mAt;
		i32 mFirst;
		i32 mSaw;
		i32 mOn;
};

// @Ok
// 0x8001B998
CSm2SearchLaser::CSm2SearchLaser(i32 node)
{
	this->mType = 421;
	this->mNode = static_cast<u16>(node);
	Trig_GetPosition(&this->mPos, node);
	this->AttachTo(&G_CONTROL_BADDY_LIST);
	this->mpRibbon = new CGouraudRibbon(0x20, 0);
	this->mpRibbon->SetWidth(4);
	this->mpRibbon->SetRGB(0xFA, 0, 0);
	this->mSaw = 1;
	this->mFirst = 1;
	this->mOn = 1;
	// the ribbon is on the screen before the first AI
	for (i32 i = 0; i < this->mpRibbon->mNumPoints; i++)
		this->mpRibbon->mpPoints[i].Pos = this->mPos;
}

// @Ok
// 0x8001BA64
CSm2SearchLaser::~CSm2SearchLaser(void)
{
	this->DeleteFrom(&G_CONTROL_BADDY_LIST);
	delete this->mpRibbon;
}

// @Ok
// 0x8001BAF4
void CSm2SearchLaser::SearchAround(void)
{
	this->mTarget = G_MECHLIST_PLAYER->mPos;
	this->mTarget.vx += (Rnd(400) - 200) << 12;
	this->mTarget.vy += (Rnd(400) - 200) << 12;
	this->mTarget.vz += (Rnd(400) - 200) << 12;
}

// @Ok
// Only the part of the beam near the player is drawn.
void CSm2SearchLaser::KeepNear(CVector* end, const CVector* player)
{
	if (Utils_CrapDist(*end, *player) <= 0x800)
		return;
	CVector way = *end - *player;
	setLength(&way, 0x800);
	*end = way + *player;
}

// @Ok
// 0x8001BBA4. The PS1 code also shakes the end, by less than one unit, so that
// is left out.
void CSm2SearchLaser::AI(void)
{
	if (this->mFirst)
	{
		this->SearchAround();
		this->mAt = this->mTarget;
		this->mFirst = 0;
	}
	if (this->mInputFlags & 1)
	{
		this->mInputFlags &= ~1;
		this->mOn ^= 1;
	}
	if (!this->mOn)
		return;

	CPlayer* player = G_MECHLIST_PLAYER;
	CVector body;
	memset(&body, 0, sizeof(body));
	SHook hook;
	hook.Part.vx = 0;
	hook.Part.vy = 0;
	hook.Part.vz = 0;
	hook.Offset = 2;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&body), player, &hook);

	i32 sees = !hitsLevel(&this->mPos, &this->mTarget, 0);
	if (sees)
		this->mTarget = body;
	else if (this->mSaw)
		this->SearchAround();

	i32 step = (sees ? 20 : 10) * this->field_80;
	CVector way = this->mTarget - this->mAt;
	if (way.Length() > step)
	{
		setLength(&way, step);
		this->mAt += way;
	}
	else
	{
		this->mAt = this->mTarget;
		if (!sees)
			this->SearchAround();
	}

	CVector end;
	memset(&end, 0, sizeof(end));
	if (sees && M3dColij_LineToSphere(&this->mPos, &this->mAt, &end, player, 0, 0x1000))
	{
		Sm2_SetLaserOnPlayer(1);
		end = this->mAt;
	}
	else
	{
		end = (this->mAt - this->mPos) * 2 + this->mPos;
		hitsLevel(&this->mPos, &end, &end);
		Sm2_SetLaserOnPlayer(0);
	}

	CVector start = this->mPos;
	this->KeepNear(&end, &body);
	this->KeepNear(&start, &body);

	i32 last = this->mpRibbon->mNumPoints - 1;
	CVector whole = end - start;
	for (i32 i = 0; i <= last; i++)
		this->mpRibbon->mpPoints[i].Pos = start + whole / last * i;
	this->mSaw = sees;
}

// ----------------------------------------------------------------------- 507

class CSm2Arc : public CBody
{
	public:
		CSm2Arc(i16* pData, i32 node);
		virtual ~CSm2Arc(void);
		virtual void AI(void);

	private:
		enum { WAITS = 1, BURNS = 2 };
		enum { REACH = 0x15E };

		void Start(void);
		void Stop(void);
		void Strike(void);

		CWibbly* mpWibbly;
		CVector mFrom;
		CVector mTo;
		i32 mInner;
		i32 mOuter;
		i32 mTop;
		i32 mBottom;
		i32 mState;
		i32 mTimer;
		i32 mStrikeTimer;
		i32 mAimed;
		u32 mSounds[2];
};

// @Ok
// 0x80014CB4. Four nodes in a chain give the height of both ends of the
// column and the radius of both rings.
CSm2Arc::CSm2Arc(i16* pData, i32 node)
{
	i32* place = reinterpret_cast<i32*>((reinterpret_cast<u32>(pData) + 3) & ~3u);
	this->mType = 507;
	this->mPos.vx = place[0] << 12;
	this->mPos.vy = place[1] << 12;
	this->mPos.vz = place[2] << 12;
	this->mCBodyFlags &= ~0x10;
	this->mNode = static_cast<u16>(node);
	this->mRMinor = 0;
	this->mScale.vx = 0x100;
	this->mScale.vy = 0x100;
	this->mScale.vz = 0x100;
	this->mFlags = static_cast<u16>((this->mFlags & ~2) | 0x200);

	this->mpWibbly = 0;
	this->mInner = 0;
	this->mOuter = 0;
	this->mTop = 0;
	this->mBottom = 0;
	this->mStrikeTimer = 0;
	this->mAimed = 0;
	this->mSounds[0] = 0;
	this->mSounds[1] = 0;
	memset(&this->mFrom, 0, sizeof(CVector));
	memset(&this->mTo, 0, sizeof(CVector));
	for (i32 i = 0; i < 4; i++)
	{
		u16* links = Trig_GetLinksPointer(node);
		if (!links[0])
			break;
		node = links[1];
		CVector pos;
		memset(&pos, 0, sizeof(pos));
		Trig_GetPosition(&pos, node);
		switch (i)
		{
			case 0: this->mTop = (pos.vy - this->mPos.vy) >> 12; break;
			case 1: this->mBottom = (pos.vy - this->mPos.vy) >> 12; break;
			case 2: this->mInner = Utils_XZDist(&pos, &this->mPos); break;
			case 3: this->mOuter = Utils_XZDist(&pos, &this->mPos); break;
		}
	}
	this->AttachTo(&MiscList);
	this->mState = WAITS;
	this->mTimer = 0x3C;
}

// @Ok
void CSm2Arc::Stop(void)
{
	delete this->mpWibbly;
	this->mpWibbly = 0;
	for (i32 i = 0; i < 2; i++)
	{
		if (this->mSounds[i])
			SFX_Stop(this->mSounds[i]);
		this->mSounds[i] = 0;
	}
}

// @Ok
// 0x80014E54
CSm2Arc::~CSm2Arc(void)
{
	this->DeleteFrom(&MiscList);
	this->Stop();
}

// @Ok
// The first half of 0x80014F14. When the player hangs on one of the rings the
// arc goes to him, otherwise it is somewhere in front of him.
void CSm2Arc::Start(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	i32 distance = Utils_XZDist(&this->mPos, &player->mPos);
	if (distance <= this->mInner - REACH || distance >= this->mOuter + REACH)
		return;
	this->mTimer = 0x3C;
	this->mStrikeTimer = 0;
	this->mState = BURNS;
	this->mpWibbly = new CWibbly(0xF0, 0xF0, 0x10, 1, 5, 0, 0xFA, 0x80, 0xC0, 0x1B8, 0x6E, 800, 0x93);

	i32 nearOuter = distance > this->mOuter - REACH;
	i32 nearInner = distance < this->mInner + REACH;
	if (player->field_8E8 && (nearInner || nearOuter))
	{
		CVector ring = player->mPos - this->mPos;
		ring.vy = 0;
		setLength(&ring, this->mInner);
		ring += this->mPos;
		ring.vy = player->mPos.vy;
		// The PS1 code wants a random place near the player for the first two,
		// but it shifts the numbers down twice and gets the player's place.
		if (this->mAimed < 2)
			this->mAimed++;
		if (nearOuter)
		{
			this->mFrom = ring;
			this->mTo = player->mPos;
		}
		else
		{
			this->mTo = ring;
			this->mFrom = player->mPos;
		}
	}
	else
	{
		CSVector aim;
		memset(&aim, 0, sizeof(aim));
		Utils_CalcAim(&aim, &this->mPos, &player->mPos);
		aim.vx = 0;
		aim.vz = 0;
		aim.vy = static_cast<i16>(aim.vy - 0x200 + Rnd(0x400));
		Utils_GetVecFromMagDir(&this->mFrom, this->mInner, &aim);
		i32 height = this->mTop - this->mBottom;
		i32 up = height > 0 ? Rnd(height) : height < 0 ? -Rnd(-height) : 0;
		this->mFrom.vy = (up - height / 2) << 12;
		Utils_GetVecFromMagDir(&this->mTo, this->mOuter, &aim);
		this->mTo.vy = this->mFrom.vy;
		this->mFrom += this->mPos;
		this->mTo += this->mPos;
		this->mAimed = 0;
	}
	this->mpWibbly->SetEndPoints(&this->mFrom, &this->mTo);
	this->mSounds[0] = SFX_PlayPos(0x82A0, &this->mFrom, 0);
	this->mSounds[1] = SFX_PlayPos(0x82A0, &this->mTo, 0);
}

// @Ok
// The second half of 0x80014F14
void CSm2Arc::Strike(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	CVector end = this->mTo;
	end.vx += (Rnd(300) - 150) << 12;
	end.vy += (Rnd(300) - 150) << 12;
	end.vz += (Rnd(300) - 150) << 12;
	CVector where;
	memset(&where, 0, sizeof(where));
	i32 touched = 0;
	if (M3dColij_LineToSphere(&this->mFrom, &end, &where, player, 0, 0x1000))
	{
		touched = 1;
		end = where;
		SHitInfo hit;
		memset(&hit, 0, sizeof(hit));
		hit.field_0 = 6;
		hit.field_4 = 0x15;
		hit.field_8 = static_cast<u16>(Utils_GetValueFromDifficultyLevel(4, 8, 10, 0xF));
		player->Hit(&hit);
		SFX_PlayPos(0x8284, &player->mPos, 0);
	}
	else if (hitsLevel(&this->mFrom, &end, &where))
	{
		touched = 1;
		end = where;
	}
	this->mpWibbly->SetEndPoints(&this->mFrom, &end);
	if (!touched)
		return;

	CSVector direction;
	memset(&direction, 0, sizeof(direction));
	Bit_SetSparkTrajectory(&direction);
	direction.vx = 0x200;
	direction.vy = 0x1000;
	Bit_SetSparkTrajectoryCone(&direction);
	Bit_SetSparkSize(1);
	Bit_SetSparkRGB(0x80, 0x80, 0x80);
	Bit_SetSparkFadeRGB(4, 4, 4);
	G_TOTALBITUSAGE = 0;
	for (i32 i = 0; i < 10; i++)
		new CSpark(end, 0x20, 0x2000, 0x20);
	G_TOTALBITUSAGE = 1;
	new CImpactRing(end, 0xD0, 0xD0, 0x10, 0x9C4, 0xFA);
}

// @Ok
// 0x80014F14
void CSm2Arc::AI(void)
{
	this->mTimer -= this->field_80;
	if (this->mState == WAITS)
	{
		if (this->mTimer < 1)
			this->Start();
		return;
	}
	if (this->mTimer < 1)
	{
		this->mTimer = Rnd(0x78) + 0x3C;
		this->mState = WAITS;
		this->Stop();
		return;
	}
	this->mStrikeTimer -= this->field_80;
	if (this->mStrikeTimer < 1)
	{
		this->mStrikeTimer = Rnd(10) + 5;
		this->Strike();
	}
}

// @Ok
CBody* Sm2_CreateSearchLaser(i32 node)
{
	return new CSm2SearchLaser(node);
}

// @Ok
CBody* Sm2_CreateArc(i16* pData, i32 node)
{
	return new CSm2Arc(pData, node);
}
