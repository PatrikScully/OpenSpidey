#include "sm2_e3m0hud.h"
#include "sm2_boss.h"
#include "sm2_panel.h"

#include "../src/baddy.h"
#include "../src/mess.h"
#include "../src/panel.h"
#include "../src/ps2funcs.h"
#include "../src/ps2redbook.h"
#include "../src/spidey.h"
#include "../src/trig.h"
#include "../src/utils.h"

const i32 TYPE_E3M0_HUD = 352;

// 0x800C28B4, the arrow to the goal is on the screen
#define G_COMPASS_IS_ON (*reinterpret_cast<u8*>(0x0060F77C))

// The thieves drive away: the wanted distance to the goal gets smaller all
// the time. A player who is too far behind it fails.
class CSm2E3M0Hud : public CBaddy
{
	public:
		CSm2E3M0Hud(i16* pData, i32 node);
		virtual ~CSm2E3M0Hud(void);
		virtual void AI(void);
		void Draw(void);

		u32 mLastWarning;
		i32 mTarget;
		i32 mSignal;
		i32 mRate;
		i32 mRange;
		i32 mValue;
		i32 mFailed;
};

static CSm2E3M0Hud* gHud;

// @Ok
// 0x804600F8
CSm2E3M0Hud::CSm2E3M0Hud(i16* pData, i32 node)
{
	i16* script = this->SquirtAngles(this->SquirtPos(pData));
	this->mFlags |= 1;
	this->mCBodyFlags &= ~0x10;
	this->AttachTo(&G_CONTROL_BADDY_LIST);
	this->mRMinor = 0;
	this->mNode = static_cast<u16>(node);
	this->mType = TYPE_E3M0_HUD;
	this->mHealth = 100;

	this->mTarget = script[0];
	Trig_GetPosition(&this->field_240, this->mTarget);
	this->mLastWarning = G_VBLANKS + 0x708;
	i32 distance = Utils_CrapXZDist(this->field_240, this->mPos) << 8;
	this->mSignal = distance;
	this->mRate = distance / 18000;
	this->mRange = this->mRate * 0xE10;
	if (this->mRange < 1)
		this->mRange = 1;
	this->mValue = 0;
	this->mFailed = 0;
	gHud = this;
}

// @Ok
// 0x8046024C
CSm2E3M0Hud::~CSm2E3M0Hud(void)
{
	this->DeleteFrom(&G_CONTROL_BADDY_LIST);
	if (gHud == this)
		gHud = 0;
}

// @Ok
// 0x804602B0. The drawing is in Draw: the PC panel is drawn later.
void CSm2E3M0Hud::AI(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!player || G_SCENE_BARS > 0 || !G_COMPASS_IS_ON || player->field_1AC)
		return;
	this->mSignal -= this->mRate * this->field_80;
	if (this->mSignal < 0)
		this->mSignal = 0;
	i32 value = this->mSignal - static_cast<i32>(Utils_CrapXZDist(player->mPos, this->field_240) << 8);
	if (value < -this->mRange)
	{
		value = -this->mRange;
		if (!this->mFailed)
		{
			Trig_SendPulseToNode(this->mTarget);
			this->mFailed = 1;
		}
	}
	else if (value > this->mRange)
		value = this->mRange;
	this->mValue = value;

	if (value < -this->mRange / 3
			&& static_cast<i32>(G_VBLANKS - this->mLastWarning) > 0xE10
			&& G_REDBOOK_XA_CURRENT_PRIORITY == -1)
	{
		this->mLastWarning = G_VBLANKS;
		Redbook_XAPlay(11, Rnd(3) + 8, 0x80);
	}
	this->CleanUpMessages(1, 0);
}

// @NotOk
// The rest of 0x804602B0, 6 lines higher: the PAL picture of the PS1 has 256
// lines, ours 240. The frame of the PS1 bar also blinks for 300 ticks
// after a new goal (0x800C2880), our compass does not have that yet.
void CSm2E3M0Hud::Draw(void)
{
	if (G_SCENE_BARS > 0 || !G_COMPASS_IS_ON)
		return;
	i32 width = this->mValue * 110 / this->mRange + 110;
	if (width < 0)
		width = 0;
	else if (width > 220)
		width = 220;
	u32 left = ((width * 0xFF / 220) << 8) | 0xFF;
	if (width)
		DCDrawGouraudPoly(4.0f, 0x177 - width, 0xCC, width, 9, left, 0xFF, left, 0xFF);

	const u32 RED = 0x323280;
	Sm2_DrawPicture(0x143AC4E2, 0x7D, 0xC8, 1.0f, RED);
	Sm2_DrawPicture(0x8DEEF873, 0x172, 0xC8, 1.0f, RED);
	for (i32 i = 0; i < 13; i++)
		Sm2_DrawPicture(0xB886B6AE, 0x9B + i * 0x10, 0xC8, 1.0f, RED);

	static char text[32];
	if (!text[0])
		Sm2_ExeText(0x800A3DCC, text, sizeof(text));
	Mess_SetScale(0xC0);
	Mess_SetRGB(0x80, 0x80, 0x80, 0);
	Mess_SetRGBBottom(0x40, 0x30, 0x30);
	Mess_SetTextJustify(1);
	Mess_DrawText(0xB4, 0xE2, text, 0, 0x1000);
}

// @Ok
CBody* Sm2_CreateE3M0Hud(i16* pData, i32 node)
{
	return new CSm2E3M0Hud(pData, node);
}

// @Ok
void Sm2_DrawSignalBar(void)
{
	if (gHud)
		gHud->Draw();
}
