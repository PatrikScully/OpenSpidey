// The player of Enter Electro: what its CPlayer does and the first game's
// does not. The common parts stay in src/spidey.cpp and src/spid_ai0.cpp.
#include "sm2_player.h"

#include <cstring>

#include "game_id.h"
#include "sm2_specweb.h"
#include "../src/baddy.h"
#include "../src/bit.h"
#include "../src/bit2.h"
#include "../src/camera.h"
#include "../src/DXsound.h"
#include "../src/front.h"
#include "../src/m3dcolij.h"
#include "../src/m3dutils.h"
#include "../src/m3dzone.h"
#include "../src/ob.h"
#include "../src/PCInput.h"
#include "../src/ps2funcs.h"
#include "../src/ps2lowsfx.h"
#include "../src/ps2pad.h"
#include "../src/screen.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/switch.h"
#include "../src/trig.h"
#include "../src/utils.h"
#include "../src/web.h"

SSm2Player gSm2Player;

const i32 SWITCH_TYPE = 407;
// The energy ball of Electro, its hit area is bigger than its model.
const i32 LARGE_TARGET_TYPE = 0x1A3;

// gSaveGame + 0x7C, the costume.
static u8* const gCostume = reinterpret_cast<u8*>(0x006828D4);
// The boss of the level (0x0056E998 in the exe).
#define G_LEVEL_BOSS (*reinterpret_cast<CBody**>(0x0056E998))

// Three powers for each costume (0x805EC118 and the texts next to it).
static const u8 gSuitPowers[19][3] =
{
	{ 0, 0, 0 }, { 4, 6, 2 }, { 4, 6, 5 }, { 1, 0, 0 }, { 4, 0, 0 },
	{ 5, 0, 0 }, { 6, 0, 0 }, { 4, 3, 0 }, { 0, 0, 0 }, { 3, 0, 0 },
	{ 4, 0, 0 }, { 4, 3, 2 }, { 1, 0, 0 }, { 7, 0, 0 }, { 0, 0, 0 },
	{ 0, 0, 0 }, { 7, 0, 0 }, { 7, 0, 0 }, { 0, 0, 0 }
};

// @Ok
i32 Sm2_PlayerHasPower(i32 power)
{
	if (*gCostume >= 19)
		return 0;
	const u8* powers = gSuitPowers[*gCostume];
	return powers[0] == power || powers[1] == power || powers[2] == power;
}

// The player cameras (XZ and Y distance, Y offset), same names in spidey.cpp.
#define CAM_VALUE(address) (*reinterpret_cast<i16*>(address))

// @Ok
// 0x8004F69C, from the camera values on.
void Sm2_PlayerInit(CPlayer* player)
{
	memset(static_cast<void*>(&gSm2Player), 0, sizeof(gSm2Player));
	i32 level = Trig_GetLevelId();
	gSm2Player.mLevel = level;
	gSm2Player.mTargetDistance = level == 0x104 ? 0x1800 : 0x800;
	gSm2Player.mWebReach = Sm2_PlayerHasPower(SM2_PLAYER_SWING) ? 0x2000 : 0x1000;
	gSm2Player.mThrowSpeed = level == 0x601 ? 0x14 : 0x20;
	gSm2Player.mJumpVelocity = level == 0x303 ? -0x30000 : -0x3C000;
	if (Sm2_PlayerHasPower(SM2_PLAYER_JUMP))
		gSm2Player.mJumpVelocity = gSm2Player.mJumpVelocity * 9 / 5;
	gSm2Player.mDeathValue = -1;
	gSm2Player.mChargeColour[0] = gSm2Player.mChargeColour[1] = gSm2Player.mChargeColour[2] = 0x80;
	player->field_34C = level == 0x501 || level == 0x502;

	i32 indoors = level == 0x103 || level == 0x104 || level == 0x401
		|| (level >= 0x501 && level <= 0x504) || (level >= 0x601 && level <= 0x603);
	i16 distance = indoors ? 300 : 512;
	i16 height = indoors ? -25 : -64;
	i16 offset = indoors ? -25 : 0;
	gSm2Player.mCameraTicks = indoors ? 10 : 20;
	gSm2Player.mCameraDivisor = indoors ? 2 : 1;
	CAM_VALUE(0x006A81DE) = offset;     // floor
	CAM_VALUE(0x006A81FA) = distance;
	CAM_VALUE(0x006A8274) = height;
	CAM_VALUE(0x006A81F8) = indoors ? 350 : 700;     // wall
	CAM_VALUE(0x006A8C66) = indoors ? 0 : -500;
	CAM_VALUE(0x006A825C) = indoors ? 400 : 800;     // ceiling
	CAM_VALUE(0x006A8C56) = offset;     // swing
	CAM_VALUE(0x006A8C68) = distance;
	CAM_VALUE(0x006A8196) = height;
	CAM_VALUE(0x006A8192) = offset;     // falling
	CAM_VALUE(0x006A82A0) = distance;
	CAM_VALUE(0x006A8190) = height;
}

// @Ok
// 0x80058B80. isSwitch: the target takes the colour of a switch.
static i32 targetUsable(CPlayer* player, CBody* target, i32* isSwitch)
{
	*isSwitch = 0;
	if (!target)
		return 0;
	if (gSm2Player.mTargetList == 1)
	{
		if (target->mType != SWITCH_TYPE || !static_cast<CSwitch*>(target)->CanFlick())
			return 0;
	}
	else if ((target->mCBodyFlags & 0x50) != 0x10)
		return 0;
	if (Utils_CrapDist(target->mPos, player->mPos) >= gSm2Player.mTargetDistance
		|| !Utils_CanSee(player, target, 0x2E4, 0x2E4, gSm2Player.mTargetDistance))
		return 0;

	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = player->mPos;
	line.EndCoords = target->mPos;
	M3dColij_InitLineInfo(&line);
	M3dZone_LineToItem(&line, 1);
	if (!line.pItem || line.pItem == target)
	{
		*isSwitch = target->mType == SWITCH_TYPE;
		return 1;
	}
	if (target->mType == LARGE_TARGET_TYPE
		&& Utils_CrapDist(target->mPos, line.Position) < static_cast<u32>(target->mRMinor << 2))
		return 1;
	if (!(line.pFace[3] & 0x2000000))
		return 0;
	CSwitch* found = Switch_GetCSwitchObjectFromItem(line.pItem);
	if (found != target || !found->CanFlick())
		return 0;
	*isSwitch = 1;
	return 1;
}

// @Ok
// 0x80058D54: the first object of the next list that has one.
static CBody* nextTargetList(void)
{
	i32 start = gSm2Player.mTargetList;
	for (;;)
	{
		if (++gSm2Player.mTargetList > 2)
			gSm2Player.mTargetList = 0;
		CBody* first = gSm2Player.mTargetList == 0 ? G_BADDY_LIST
			: gSm2Player.mTargetList == 1 ? G_CONTROL_BADDY_LIST : G_ENVIRONMENTAL_OBJECT_LIST;
		if (first)
			return first;
		if (gSm2Player.mTargetList == start)
			return 0;
	}
}

// @Ok
// 0x80058E04
static void selectNextTarget(CPlayer* player)
{
	CBody* old = static_cast<CBody*>(Mem_RecoverPointer(&gSm2Player.mTarget));
	CBody* first = old ? static_cast<CBody*>(old->mNextItem) : 0;
	if (!first)
		first = nextTargetList();
	CBody* target = 0;
	CBody* body = first;
	i32 laps = 0, isSwitch;
	while (first)
	{
		if (!body)
			body = nextTargetList();
		if (body == first && laps++ == 1)
			break;
		if (targetUsable(player, body, &isSwitch))
		{
			target = body;
			break;
		}
		body = static_cast<CBody*>(body->mNextItem);
	}
	gSm2Player.mTarget = Mem_MakeHandle(target);
}

// @Ok
// The target key in CPlayer::AI with 0x80058EE8 and 0x8005901C.
void Sm2_PlayerTargetLock(CPlayer* player)
{
	u8* pad = reinterpret_cast<u8*>(player->field_E0C);
	if (pad[0x51] && player->field_8EB)
	{
		CBody* boss = G_LEVEL_BOSS;
		if (gSm2Player.mLevel == 0x402 && !player->field_8E8 && !player->field_8E9
			&& boss && boss->mType == 0x151
			&& Utils_CrapDist(boss->mPos, player->mPos) < gSm2Player.mTargetDistance)
		{
			// turns to the boss and puts the camera behind
			gSm2Player.mTarget = Mem_MakeHandle(boss);
			player->field_DCC = boss;
			i32 angle = 0x400 - ratan2(-((boss->mPos.vz - player->mPos.vz) >> 12),
				-((boss->mPos.vx - player->mPos.vx) >> 12));
			player->field_548 = ((angle & 0xFFF) - player->GetEffectiveHeading()) & 0xFFF;
			CVector zero;
			zero.vx = zero.vy = zero.vz = 0;
			player->OrientToNormal(false, &zero);
			player->field_548 = 0;
			player->PutCameraBehind(10);
		}
		else
			selectNextTarget(player);
		pad[0x51] = 0;
	}

	if (!player->field_8EA)
	{
		Screen_TargetOn(false);
		CBody* target = static_cast<CBody*>(Mem_RecoverPointer(&gSm2Player.mTarget));
		i32 isSwitch;
		if (targetUsable(player, target, &isSwitch))
		{
			Screen_TargetOn(true);
			gSm2Player.mTargetSwitch = isSwitch;
			Screen_SetTarget(&target->mPos, 0x18, (G_TIMER_RELATED & 0x7F) << 5);
			player->field_DCC = target;
			CSVector aim;
			Utils_CalcAim(&aim, &player->mPos, &target->mPos);
			if (G_CAMERA_LIST)
				G_CAMERA_LIST->SetCamAngle(aim.vy, 0);
			return;
		}
	}
	gSm2Player.mTarget = Mem_MakeHandle(0);
}

// A ring of 10 lines that grows to 64 units (0x8001FCE8, 0x8001FE88).
class CSm2ChargeRing : public CPolyLine
{
	public:
		CSm2ChargeRing(const CVector* pos, i32 r, i32 g, i32 b);
		virtual void Move(void) OVERRIDE;

		CVector mCentre;
		i32 mRadius;
};

const i32 RING_SIZE = 0x40, RING_STEP = 4;

// @Ok
CSm2ChargeRing::CSm2ChargeRing(const CVector* pos, i32 r, i32 g, i32 b)
	: CPolyLine(10), mCentre(*pos), mRadius(0)
{
	this->mPos = this->mStart = *pos;
	this->SetSemiTransparent();
	for (i32 i = 0; i < this->mNumSegs; i++)
	{
		this->mSegs[i].End = *pos;
		this->mSegs[i].r = static_cast<u8>(r);
		this->mSegs[i].g = static_cast<u8>(g);
		this->mSegs[i].b = static_cast<u8>(b);
	}
}

// @Ok
void CSm2ChargeRing::Move(void)
{
	this->mRadius += RING_STEP;
	if (this->mRadius >= RING_SIZE)
	{
		this->Die();
		return;
	}
	this->mStart = this->mCentre;
	this->mStart.vz -= this->mRadius * 0x1000;
	CSVector angle;
	angle.vx = angle.vy = angle.vz = 0;
	const i32 steps = RING_SIZE / RING_STEP;
	for (i32 i = 0; i < this->mNumSegs; i++)
	{
		SLineSeg* seg = &this->mSegs[i];
		angle.vy = static_cast<i16>(angle.vy + 0x1000 / this->mNumSegs);
		Utils_GetVecFromMagDir(&seg->End, this->mRadius, &angle);
		seg->End += this->mCentre;
		seg->r = static_cast<u8>(seg->r - gSm2Player.mChargeColour[0] / steps);
		seg->g = static_cast<u8>(seg->g - gSm2Player.mChargeColour[1] / steps);
		seg->b = static_cast<u8>(seg->b - gSm2Player.mChargeColour[2] / steps);
	}
}

// A footprint that stays for 600 frames (0x80010FF8, 0x80011240).
class CSm2Footprint : public CQuadBit
{
	public:
		CSm2Footprint(const CVector* pos, i32 heading);
		virtual void Move(void) OVERRIDE;

		i32 mFrames;
};

// @Ok
CSm2Footprint::CSm2Footprint(const CVector* pos, i32 heading) : mFrames(600)
{
	this->SetTexture(gSm2Player.mFootprint);
	this->SetSubtractiveTransparency();
	this->SetTint(0x12, 0x12, 0x12);
	i32 s = Sine(heading) * 20, c = Cosine(heading) * 20;
	CVector a = *pos, b = *pos, d = *pos, e = *pos;
	a.vx += s - c;
	a.vz += s + c;
	b.vx += s + c;
	b.vz += c - s;
	d.vx -= s + c;
	d.vz += s - c;
	e.vx += c - s;
	e.vz -= s + c;
	this->SetCorners(a, b, d, e);
}

// @Ok
void CSm2Footprint::Move(void)
{
	if (this->mFrames)
	{
		this->mFrames--;
		return;
	}
	u32 r = this->mTint & 0xFF, g = (this->mTint >> 8) & 0xFF, b = (this->mTint >> 16) & 0xFF;
	if (!(r | g | b))
	{
		this->Die();
		return;
	}
	this->SetTint(static_cast<u8>(r ? r - 1 : 0), static_cast<u8>(g ? g - 1 : 0),
		static_cast<u8>(b ? b - 1 : 0));
}

// @Ok
// 0x8001140C, at the lower one of the two feet.
void Sm2_ChargedFootstep(CPlayer* player)
{
	if (!gSm2Player.mChargeTicks)
		return;
	SHook hook;
	memset(&hook, 0, sizeof(hook));
	hook.Part.vy = 400;
	CVector foot, other;
	hook.Offset = 0x11;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&foot), player, &hook);
	hook.Offset = 0xE;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&other), player, &hook);
	if (other.vy > foot.vy)
		foot = other;
	foot.vy = Web_GetGroundY(&player->mPos);
	if (gSm2Player.mChargeOn)
		new CSm2ChargeRing(&foot, gSm2Player.mChargeColour[0],
			gSm2Player.mChargeColour[1], gSm2Player.mChargeColour[2]);
	else if (gSm2Player.mFootprint)
		new CSm2Footprint(&foot, player->mAngles.vy);
}

// @Ok
// 0x80057580 and 0x8005F5E4
void Sm2_FootstepSound(CPlayer* player, i32 landing)
{
	static const u16 sounds[4] = { 0, 0x8050, 0x825D, 0x826D };
	i32 surface = player->field_34C;
	i32 special = surface >= 1 && surface <= 3;
	if (landing)
		SFX_PlayPos(special ? sounds[surface] : 9, &player->mPos, special ? 8 : 0);
	else if (special)
		SFX_Play(sounds[surface], 0x2000, Rnd(8) - 4);
	else
		SFX_Play(Rnd(4) + 1, 0x2000, 0);
}

// @Ok
// 0x80011548: a blue spark from any part of the body.
static void bodySpark(CSuper* body)
{
	SHook hook;
	memset(&hook, 0, sizeof(hook));
	hook.Offset = static_cast<i16>(Rnd(G_PSXREGION[body->mRegion].NumParts));
	CVector pos;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&pos), body, &hook);
	CSVector angle;
	angle.vx = 0x300;
	angle.vy = angle.vz = 0;
	Bit_SetSparkTrajectory(&angle);
	angle.vx = 0x400;
	angle.vy = 0x1000;
	Bit_SetSparkTrajectoryCone(&angle);
	Bit_SetSparkRGB(0x20, 0x20, 0xF0);
	Bit_SetSparkFadeRGB(0, 0, 0);
	new CSpark(pos, 2, 0x2000, 0x10);
}

// @Ok
// In CPlayer::AI (0x80045C0C) behind the sounds.
void Sm2_PlayerCharge(CPlayer* player)
{
	if (gSm2Player.mChargeOn)
	{
		gSm2Player.mChargeTicks = 0x96;
		if (gSm2Player.mChargeLevel < 1)
			gSm2Player.mChargeLevel = 1;
	}
	if (gSm2Player.mChargeTicks > 0)
	{
		if (gSm2Player.mChargeLevel > 1 && Rnd(600) < Rnd(gSm2Player.mChargeTicks))
			bodySpark(player);
		gSm2Player.mChargeTicks -= player->field_80;
		if (gSm2Player.mChargeTicks < 0)
			gSm2Player.mChargeTicks = 0;
	}
}

// @Ok
// The same block in the states 2, 4 and 0x400 of 0x80045C0C.
void Sm2_PlayerAirShot(CPlayer* player, i32 state)
{
	if (gSm2Player.mAirShotWait)
	{
		gSm2Player.mAirShotWait--;
		return;
	}
	if (state == 0x400)
	{
		// only late in the swing
		i32 ready = (player->mAnim == 0x113 && player->mFrame > 11)
			|| (player->mAnim == 0x118 && player->mFrame > 21);
		if (!ready)
			return;
	}
	if (!player->CheckWebShot() || player->field_552)
		return;
	gSm2Player.mAirShotWait = 8;
	player->field_552 = 1;
	CVector zero;
	zero.vx = zero.vy = zero.vz = 0;
	static CSVector normal;
	player->FireWeb(true, 0x100, &zero, false, &normal);
	if (state == 0x400)
	{
		player->field_E1C = 0x400;
		return;
	}
	player->field_E1C = 4;
	switch (player->mAnim)
	{
		case 0xD3:
		case 0xE0:
			player->mAnim = 0xF2;
			break;
		case 0xD4:
		case 0xE1:
			player->mAnim = 0xF3;
			break;
		default:
			break;
	}
}

// @Ok
// 0x8005729C. 1 when the player can not swing now, or does.
i32 Sm2_PlayerForcedSwing(CPlayer* player)
{
	if (player->field_E1C != 4 && player->field_E1C != 2)
		return 1;
	for (i32 i = 0; i < 32; i++)
	{
		// The PS1 code takes the step from i & 1 and not from the angle, so
		// it tries straight up and the angle of i / 2 steps in turn.
		i32 angle = (-(i & 1) * (i / 2) * 0x80) & 0xFFF;
		i32 s = Sine(angle), c = Cosine(angle), reach = gSm2Player.mWebReach;
		SLineInfo line;
		memset(&line, 0, sizeof(line));
		line.StartCoords = player->mPos;
		line.StartCoords.vy -= 0x40000;
		line.EndCoords.vx = player->mPos.vx + (player->field_C78.vx * s >> 12) * reach
			- (player->field_C6C.vx * c >> 12) * reach;
		line.EndCoords.vy = player->mPos.vy + (player->field_C78.vy * s >> 12) * reach - 0x40000
			- (player->field_C6C.vy * c >> 12) * reach;
		line.EndCoords.vz = player->mPos.vz + (player->field_C78.vz * s >> 12) * reach
			- (player->field_C6C.vz * c >> 12) * reach;
		M3dColij_InitLineInfo(&line);
		M3dZone_LineToItem(&line, 1);
		if (!line.pItem || (line.pFace && (line.pFace[3] & 0x40000) && line.Normal.vy >= -2600)
			|| !player->CheckSwingWebAvailability(&line))
			continue;
		player->field_8ED = 0;
		player->field_AD4 = 0;
		player->field_DC0 = line.Position;
		player->field_DAC = line.Position;
		CVector aim = line.Position;
		player->SetTargetTorsoAngleToThisPoint(&aim);
		player->field_54C = 1;
		player->field_E1C = 0x200;
		player->field_E20 = 0;
		player->PlaySingleAnim(0x11A, 0, -1);
		if (player->mVel.vy > 0)
			player->mVel.vy = 0;
		reinterpret_cast<u8*>(player->field_E0C)[0x41] = 1;
		player->field_201 = 1;
		return 1;
	}
	return 0;
}

// One attack of the player: number and animation, then damage, 0, first and
// last frame that hits, launch, first and last frame for the next move, the
// same two for a late one, slide distance and time.
struct SSm2Move
{
	u16 mNumber;
	u16 mAnim;
	u16 mValues[11];
	u16 mNumNext;
	struct
	{
		u16 mMove;
		u16 mFrame;
		u16 mAnim;
		u16 mLast;
	} mNext[3];
	const char* mInput;    // the button and the parts of the body that hit
	const char* mFrames;   // both lists end with 0xFF
};

// 0x800BA580
static const SSm2Move gMoves[] =
{
	{ 0, 100, { 8, 0, 6, 18, 0, 0, 20, 0, 0, 60, 3 }, 3, { { 8, 18, 103, 0 },  { 12, 18, 117, 0 },  { 3, 18, 155, 1 }},
		"\x02\xFF\x0A\x08\x09\xFF",
		"\x00\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0A\x0B\x0C\x0D\x0E\x0F\x10\x11\xFF" },
	{ 8, 104, { 15, 0, 4, 14, 0, 0, 14, 0, 0, 90, 5 }, 2, { { 10, 14, 105, 0 },  { 17, 14, 119, 0 }},
		"\x02\xFF\x05\x03\x04\xFF",
		"\x00\x01\x02\x03\x04\x05\x05\x06\x07\x08\x09\x0A\x0B\x0C\x0D\xFF" },
	{ 10, 106, { 25, 0, 0, 22, 256, 0, 0, 0, 0, 600, 16 }, 0, {},
		"\x02\xFF\x05\x03\x04\x0A\x08\x09\xFF",
		"\x00\x01\x02\x03\x04\x05\x06\x07\x07\x07\x07\x08\x09\x0A\x0B\x0C\x0D\x0E\x0F\x10\x11\xFF" },
	{ 9, 102, { 25, 0, 2, 20, 1, 0, 0, 0, 0, 300, 10 }, 0, {},
		"\x02\xFF\x05\x03\x04\x00\xFF",
		"\x00\x01\x02\x03\x04\x04\x04\x04\x04\x04\x05\x06\x07\x08\x09\x0A\x0B\xFF" },
	{ 16, 106, { 30, 0, 0, 22, 1, 0, 0, 0, 0, 600, 16 }, 0, {},
		"\x02\xFF\x05\x03\x04\x0A\x08\x09\xFF",
		"\x00\x01\x02\x03\x04\x05\x06\x07\x07\x07\x07\x08\x09\x0A\x0B\x0C\x0D\x0E\x0F\x10\x11\xFF" },
	{ 1, 107, { 15, 0, 12, 25, 0, 0, 20, 0, 0, 35, 4 }, 3, { { 9, 15, 114, 0 },  { 11, 15, 110, 0 },  { 3, 15, 156, 1 }},
		"\x01\xFF\x0E\x0C\x0D\xFF",
		"\x00\x00\x01\x01\x02\x03\x04\x05\x06\x07\x08\x08\x09\x09\x09\x0A\x0B\x0C\x0D\x0E\x0F\x10\xFF" },
	{ 11, 111, { 25, 0, 1, 12, 0, 0, 12, 0, 0, 90, 4 }, 2, { { 16, 12, 116, 0 },  { 13, 12, 112, 0 }},
		"\x01\xFF\x11\x0F\x10\xFF",
		"\x00\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0A\x0B\xFF" },
	{ 13, 113, { 40, 0, 14, 32, 256, 0, 0, 0, 0, 600, 16 }, 0, {},
		"\x01\xFF\x11\x0F\x10\x00\x05\xFF",
		"\x00\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0A\x0B\x0C\x0D\x0E\x0F\x10\x11\x12\x13\x14\x15\x16\x17\x18\x18\x19\x1A\x1B\x1C\x1D\x1E\x1F\x20\x21\x22\x23\x24\x25\x26\xFF" },
	{ 12, 109, { 25, 0, 0, 20, 1, 0, 0, 0, 0, 300, 10 }, 0, {},
		"\x01\xFF\x11\x0F\x10\x00\xFF",
		"\x00\x01\x02\x03\x04\x04\x04\x04\x04\x04\x05\x06\x07\x08\x09\x0A\x0B\x0C\x0D\x0E\xFF" },
	{ 17, 113, { 40, 0, 14, 32, 1, 0, 0, 0, 0, 600, 16 }, 0, {},
		"\x01\xFF\x11\x0F\x10\x05\x00\xFF",
		"\x00\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0A\x0B\x0C\x0D\x0E\x0F\x10\x11\x12\x13\x14\x15\x16\x17\x18\x18\x19\x1A\x1B\x1C\x1D\x1E\x1F\x20\x21\x22\x23\x24\x25\x26\xFF" },
	{ 3, 148, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, 0, {},
		"\x00\xFF\x05\xFF",
		"\x00\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0A\x0B\x0C\x0D\x0E\x0F\x10\x11\x12\x13\x14\x15\x16\x17\x18\x19\x1A\x1B\x1C\x1C\x1E\x1F\xFF" },
};

// @Bogus
static u8* copyBytes(u8* to, const char* from, i32 lists)
{
	while (lists)
	{
		if (static_cast<u8>(*from) == 0xFF)
			lists--;
		*to++ = static_cast<u8>(*from++);
	}
	return to;
}

// @Ok
u8* Sm2_GetComboMoves(void)
{
	static u32 buffer[300];
	const i32 count = sizeof(gMoves) / sizeof(gMoves[0]);
	memset(buffer, 0, sizeof(buffer));
	u8* p = reinterpret_cast<u8*>(buffer);
	for (i32 i = 0; i < count; i++)
	{
		const SSm2Move* move = &gMoves[i];
		u16* head = reinterpret_cast<u16*>(p);
		head[0] = move->mNumber;
		head[1] = move->mAnim;
		memcpy(head + 4, move->mValues, sizeof(move->mValues));
		head[16] = move->mNumNext;
		p += 36;
		for (i32 k = 0; k < move->mNumNext; k++, p += 12)
		{
			*reinterpret_cast<u32*>(p) = move->mNext[k].mMove;
			u16* next = reinterpret_cast<u16*>(p + 4);
			next[0] = move->mNext[k].mFrame;
			next[2] = move->mNext[k].mAnim;
			next[3] = move->mNext[k].mLast;
		}
		p = copyBytes(p, move->mInput, 2);
		p = copyBytes(p, move->mFrames, 1);
		while ((p - reinterpret_cast<u8*>(buffer)) & 3)
			p++;
	}
	*reinterpret_cast<u32*>(p) = 6666;
	return reinterpret_cast<u8*>(buffer);
}

// @Ok
void Sm2_PatchFightData(void)
{
	// the fists: animation, two bits for the hands (0x800A5A30)
	u16* fists = reinterpret_cast<u16*>(0x00555A14);
	static const u8 fistAnims[8] = { 0xA5, 0xA6, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7 };
	for (i32 i = 0; i < 8; i++)
		fists[fistAnims[i]] = static_cast<u16>(0xC000 | fistAnims[i]);

	// the animation that follows (0x800A5C88)
	u16* follow = reinterpret_cast<u16*>(0x00555C6C);
	static const u16 followAnims[6][2] =
		{ { 165, 0 }, { 166, 0 }, { 243, 226 }, { 244, 228 }, { 245, 19 }, { 246, 21 } };
	for (i32 k = 0; k < 6; k++)
	{
		follow[followAnims[k][0] * 2] = followAnims[k][0];
		follow[followAnims[k][0] * 2 + 1] = followAnims[k][1];
	}
	follow[134 * 2] = follow[134 * 2 + 1] = 0;

	// steps of the attack animations for each frame (0x800BA484)
	static u8 kick[] = "\x85\x85\x85\x85\x85\x85\x85\x85\x85\x85\xFF";
	static u8 bigKick[] = "\0\0\0\0\0\0\0\0\0\0\x10\x20\x20\x10"
		"\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\xFF";
	u8** distances = reinterpret_cast<u8**>(0x006A8768);
	distances[111] = kick;
	distances[113] = bigKick;
	distances[139] = 0;
}

// @Ok
void Sm2_CombatImpactRings(CPlayer* player, CVector* pos, i32 kind)
{
	// weak and strong part of a ring for a normal and a hard hit
	static const u8 low[2] = { 0x12, 0x19 }, middle[2] = { 0x48, 0x65 }, high[2] = { 0x90, 0xA2 };
	i32 hard = kind == 2;
	u8 a[3] = { 0x6C, low[hard], low[hard] };
	u8 b[3] = { high[hard], middle[hard], middle[hard] };
	switch (player->field_5E8)
	{
		case 1:
			b[1] = b[2] = hard ? 0x32 : 0x19;
			break;
		case 2:
			a[1] = 0x6C;
			b[1] = high[hard];
			break;
		case 3:
			a[0] = low[hard];
			a[2] = 0x6C;
			b[0] = middle[hard];
			b[2] = high[hard];
			break;
		default:
			break;
	}
	static const i16 sizes[3][3] =
		{ { 0x180, 0x600, 0x90 }, { 0x180, 0x700, 0x90 }, { 0x200, 0x700, 0x80 } };
	const i16* size = sizes[kind];
	new CCombatImpactRing(pos, a[0], a[1], a[2], size[0], size[1], size[2]);
	new CCombatImpactRing(pos, b[0], b[1], b[2], size[0] / 2, size[1] / 2, size[2] / 2);
}

// @Ok
// The end of 0x8005564C: the body turns to what the web aims at.
static void aimTorso(CPlayer* player, i32 lookaround)
{
	static i32* const gLookaroundYawOffset = reinterpret_cast<i32*>(0x006A7FFC);
	if (lookaround)
	{
		i32 offset = player->field_8E9 ? -*gLookaroundYawOffset : *gLookaroundYawOffset;
		player->SetTargetTorsoAngle(static_cast<i16>(player->GetEffectiveHeading() + offset), false);
	}
	else if (player->field_DCC)
		player->SetTargetTorsoAngleToThisPoint(&player->field_DCC->mPos);
	else
		player->field_DF8 = 0;
	reinterpret_cast<u8*>(player)[0xAE] &= 0xFE;
}

// @Ok
// The parts that differ from the first game: a jump or a swing (states 2, 4
// and 0x400) allows only the web ball and the web to the back, the dome
// costs more, and a loaded taser dart takes the place of the web line.
i32 Sm2_CheckWebShot(CPlayer* player)
{
	u8* pad = reinterpret_cast<u8*>(player->field_E0C);
	const i32 down = pad[0x110], air = player->field_E1C & 0x406;
	if (!pad[0x111] || (player->field_8E0 && !down) || player->mHeldObject)
	{
		player->field_8E0 = 0;
		return 0;
	}
	const i32 stickY = player->field_E2D, stickX = player->field_E2E;
	if (down && !player->field_8E0)
	{
		player->field_8E0 = 1;
		player->field_8E1 = !(player->field_E1C & 1) && (stickY || stickX) && player->field_EBC >= 7;
	}
	if (!player->field_8E0)
		return 0;
	gSm2Player.mTurnWait = 0;
	player->field_8E4 = !player->field_8E1 ? 0
		: (stickY > 0 ? 1 : 0) | (stickY < 0 ? 2 : 0) | (stickX > 0 ? 4 : 0) | (stickX < 0 ? 8 : 0);
	const i32 used = player->field_8E4, crawl = player->field_AD4;
	const i32 rested = static_cast<u32>(G_TIMER_RELATED - player->field_5B4) > 0x1E;

	if (stickY > 0 && !(used & 1) && !air)
	{
		player->field_8F8 = 2;
		player->field_552 = 0;
		player->field_E1C = 0x8000;
		player->PlaySingleAnim(crawl ? 0x106 : 0xFC, 0, -1);
		player->field_544 = stickX > 0 ? 2 : stickX < 0 ? 1 : 0;
		player->field_8ED = player->field_8EA;
		aimTorso(player, player->field_8EA);
		return 1;
	}
	if (stickY < 0 && (!(used & 2) || air))
	{
		player->field_8F8 = 4;
		player->field_552 = 0;
		if (!air)
		{
			player->field_E1C = 0x10000;
			player->PlaySingleAnim(crawl ? 0x109 : 0xFF, 0, -1);
		}
		player->field_8ED = player->field_8EA;
		aimTorso(player, player->field_8EA);
		return 1;
	}
	if (stickX < 0 && !(used & 8) && rested && !crawl && !air)
	{
		if (!player->DecreaseWebbing(0x400))
			return 0;
		player->PlaySingleAnim(0x11D, 0, -1);
		player->field_E1C = 0x800000;
		return 1;
	}
	if (!player->field_8EA && !air)
	{
		if (stickX > 0 && !(used & 4))
		{
			if (crawl || !player->DecreaseWebbing(DOME_COST))
				return 0;
			player->field_E1C = 0x20000000;
			player->PlaySingleAnim(0x11B, 0, -1);
			player->field_374 = G_TIMER_RELATED;
			SFX_PlayPos(0x22, &player->mPos, 0);
			player->field_AB8 = Mem_MakeHandle(new CDome(player, static_cast<u8>(player->field_5E8)));
			return 1;
		}
		if (!crawl && (pad[0x120] || pad[0x130]))
		{
			player->field_DD8 = Mem_MakeHandle(player->SelectTargetBaddy(0xBE, -0x1000, 0x1000, 0));
			player->field_DE0 = G_TIMER_RELATED;
			player->field_E1C = 0x2000000;
			player->PlaySingleAnim(0x78, 0, -1);
			return 1;
		}
	}
	if (!down || !rested || air)
		return 0;
	player->field_E1C = 0x4000;
	player->PlaySingleAnim(crawl ? 0x104 : 0xFA, 0, -1);
	player->field_552 = 0;
	if (!gSm2Player.mDartShots)
	{
		player->field_8F8 = 1;
		player->field_8ED = player->field_8EA;
	}
	aimTorso(player, player->field_8EA);
	return 1;
}

// @Ok
// In state 0x4000 of 0x80045C0C.
void Sm2_PlayerDart(CPlayer* player)
{
	if (player->mFrame > 4 && !player->field_552)
	{
		CVector hand, target;
		M3dUtils_GetHookPosition(reinterpret_cast<VECTOR*>(&hand), player, 0);
		if (player->field_8EA)
			target = player->field_DC0;
		else if (player->field_DCC)
			target = player->field_DCC->mPos;
		else
		{
			M3dUtils_GetHookPosition(reinterpret_cast<VECTOR*>(&target), player, 2);
			target -= player->field_C6C * 0x800;
		}
		player->field_552 = 1;
		Sm2_FireTaserDart(&hand, &target);
		gSm2Player.mDartShots--;
	}
	if (player->mAnimFinished)
		player->PlaySingleAnim(player->field_AD4 ? 0x105 : 0xFB, 0, -1);
}

// @Ok
CVector* Sm2_SelectTargetObject(CPlayer* player)
{
	const i32 reach = 0xC00, cone = 0xB50, weight = 0x1000;
	const i32 OBJECT_TYPE = 401;
	CBody* best = 0;
	i32 bestScore = 0;
	for (CBody* body = G_ENVIRONMENTAL_OBJECT_LIST; body; body = static_cast<CBody*>(body->mNextItem))
	{
		if (body->mType != OBJECT_TYPE || !(body->mCBodyFlags & 0x10))
			continue;
		i32 distance = Utils_CrapDist(player->mPos, body->mPos);
		if (distance >= reach)
			continue;
		VECTOR dir;
		dir.vx = (body->mPos.vx - player->mPos.vx) >> 12;
		dir.vy = (body->mPos.vy - player->mPos.vy) >> 12;
		dir.vz = (body->mPos.vz - player->mPos.vz) >> 12;
		gte_SetRotMatrix(&player->field_89C);
		gte_ldlvl(&dir);
		gte_rtir();
		gte_stlvnl(&dir);
		dir.vy = 0;
		VectorNormal(&dir, &dir);
		if (-dir.vz < cone)
			continue;
		i32 score = ((((reach - distance) << 12) / reach) * weight >> 12)
			+ (((0x1000 - dir.vz) / 2) * weight >> 12);
		if (score <= bestScore)
			continue;
		SLineInfo line;
		memset(static_cast<void*>(&line), 0, sizeof(line));
		line.StartCoords = player->mPos;
		line.EndCoords = body->mPos;
		M3dColij_InitLineInfo(&line);
		M3dZone_LineToItem(&line, 1);
		if (line.pItem && line.pItem != body)
			continue;
		bestScore = score;
		best = body;
	}
	if (best)
		player->field_DCC = best;
	player->field_E4C = Mem_MakeHandle(player->field_DCC);
	return best ? &best->mPos : 0;
}

// @Ok
void Sm2_StepToSwitch(CPlayer* player)
{
	SLineInfo line;
	memset(static_cast<void*>(&line), 0, sizeof(line));
	line.StartCoords = player->mPos;
	line.EndCoords = player->mPos - player->field_C6C * 0x80;
	M3dColij_InitLineInfo(&line);
	M3dZone_LineToItem(&line, 1);
	if (line.pItem)
		player->mVel += player->field_C6C * 0x30;
}

// @Ok
i32 Sm2_SlidesWhenHit(CBody* body)
{
	return body->mType == 304 || body->mType == 312 || body->mType == 330 || body->mType == 334;
}

// @Ok
void Sm2_PushedBack(CPlayer* player, CBody* body)
{
	CVector away = (player->mPos - body->mPos) >> 6;
	VectorNormal(reinterpret_cast<VECTOR*>(&away), reinterpret_cast<VECTOR*>(&away));
	away.vy = 0;
	away = away << 6;
	CVector to = player->mPos + away * player->field_80;
	if (Utils_LineOfSight(&player->mPos, &to, 0, 0))
		player->mVel = away;
}

// @Ok
// 0x80045C0C, the block at 0x8004DA10. Taser fists flicker yellow, ice fists blue.
void Sm2_ColourFist(CBody* fist, i32 type)
{
	fist->mFlags |= 0x400;
	u32 blue = fist->mRGB & 0xFF0000;
	u32 level = Rnd(fist->mRGB & 0xFF);
	if (type == SM2_WEB_TASER)
		fist->mRGB = blue | level * 2 << 8 | level * 2;
	else
		fist->mRGB = blue | level / 2 << 8 | level / 2;
}

// @Ok
// The same function, the block after 0x8004DAA0.
void Sm2_FistEffects(CPlayer* player, const CVector* left, const CVector* right)
{
	i32 type = player->field_5E8;
	if (!type)
		return;
	i32 anim = player->mAnim;
	i32 both = anim == 0x6A || anim == 0xD5;
	i32 punch[2] = { both || anim == 0x66 || anim == 0x68, both || anim == 0x64 };
	for (i32 hand = 0; hand < 2; hand++)
	{
		i32 count;
		if (type == SM2_WEB_FIRE)
			count = punch[hand] ? 3 : Rnd(4) == 0;
		else
			count = punch[hand] || Rnd(0x3C) == 1;
		while (count-- > 0)
			Sm2_SpecialWebSparkle(type, hand ? right : left);
	}
}

// @Ok
// The jump table 0x800A0470 of the player AI (0x80045C0C). The types 0x131 and 0x13B
// are passed through and not in the list.
i32 Sm2_DiveKickHits(i32 type)
{
	switch (type)
	{
		case 0x130: case 0x138: case 0x13D: case 0x145:
		case 0x14A: case 0x14B: case 0x14C: case 0x14E: case 0x14F:
		case 0x151: case 0x152: case 0x153: case 0x154:
		case 0x156: case 0x157: case 0x158: case 0x159: case 0x15A:
		case 0x15F:
			return 1;
		default:
			return 0;
	}
}

// @Ok
// The player AI, state 0x8000000: the line before he jumps off a thug.
i32 Sm2_WallBehind(CPlayer* player, i32 distance)
{
	SLineInfo line;
	memset(&line, 0, sizeof(line));
	line.StartCoords = player->mPos;
	line.EndCoords = player->mPos + player->field_C6C * distance;
	M3dColij_InitLineInfo(&line);
	M3dZone_LineToItem(&line, 1);
	return line.pItem != 0;
}

// @Bogus
// A key or button that the player gave to an action in the menu keeps it.
i32 Sm2_TargetKeyDown(void)
{
	if (gPausedMenu)
		return 0;
	i32 keyBound = 0;
	i32 buttonBound = 0;
	for (i32 i = 0; i < 11; i++)
	{
		u32 used = 0x4000;
		PCINPUT_GetKeyboardMappingForAction(1 << i, &used);
		keyBound |= used == 0x14;
		used = 0x4000;
		PCINPUT_GetControllerMappingForAction(1 << i, &used);
		buttonBound |= used == 8;
	}
	return (!keyBound && (DXINPUT_GetKeyState(0x14) & 0x7F))
		|| (DXINPUT_GetMouseButtonState(2) & 0x7F)
		|| (!buttonBound && (DXINPUT_GetControllerButtonState(8) & 0x7F));
}
