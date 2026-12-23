#include "sm2_waterpump.h"

#include "../src/PCGfx.h"
#include "../src/ai.h"
#include "../src/baddy.h"
#include "../src/message.h"
#include "../src/panel.h"
#include "../src/ps2redbook.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/trig.h"
#include "../src/utils.h"
#include "sm2_specpanel.h"

const u16 TYPE_WATER_PUMP = 341;
const i32 FULL_LEVEL = 0x9C;

enum
{
	PUMP_IDLE = 0,
	PUMP_DRAIN = 1,
	PUMP_FILL = 2
};

class CSm2WaterPump : public CBaddy
{
	public:
		CSm2WaterPump(i16* pData, i32 node);
		virtual ~CSm2WaterPump(void);
		virtual void AI(void);
		void Draw(void);

	private:
		void Say(i32 line, i32* pFirstTime);

		i32 mLevel;
		i32 mAction;
		i32 mDelay;
		i32 mSayDrained;
		i32 mSayFilled;
};

static CSm2WaterPump* gWaterPump;

// @Ok
// 0x807400F8
CSm2WaterPump::CSm2WaterPump(i16* pData, i32 node)
{
	i16* script = this->SquirtAngles(this->SquirtPos(pData));
	this->mFlags |= 1;
	this->mCBodyFlags &= ~0x10;
	this->AttachTo(&G_CONTROL_BADDY_LIST);
	this->field_216 = 0x20;
	this->mType = TYPE_WATER_PUMP;
	this->mHealth = 100;
	this->mRMinor = 0;
	this->mNode = static_cast<u16>(node);
	this->mLevel = 0;
	this->mAction = PUMP_IDLE;
	this->mDelay = -5;
	this->mSayDrained = 1;
	this->mSayFilled = 1;
	this->field_2A8 |= 0x10201;
	this->ParseScript(reinterpret_cast<u16*>(script));
	gWaterPump = this;
}

// @Ok
// 0x80740220
CSm2WaterPump::~CSm2WaterPump(void)
{
	if (gWaterPump == this)
		gWaterPump = 0;
	this->DeleteFrom(&G_CONTROL_BADDY_LIST);
}

// @Ok
void CSm2WaterPump::Say(i32 line, i32* pFirstTime)
{
	if (*pFirstTime && G_MECHLIST_PLAYER)
	{
		*pFirstTime = 0;
		Redbook_XAPlayPos(0x15, line, &G_MECHLIST_PLAYER->mPos, 200);
	}
}

// @Ok
// 0x80740284. The drawing part is in Draw.
void CSm2WaterPump::AI(void)
{
	if (this->mInputFlags & 1)
	{
		this->mInputFlags &= ~1;
		if (this->mAction == PUMP_IDLE)
			this->mAction = this->mLevel < 1 ? PUMP_FILL : PUMP_DRAIN;
	}
	this->mDelay++;

	if (this->mAction == PUMP_DRAIN)
	{
		if (--this->mLevel <= 0)
		{
			this->mLevel = 0;
			this->mAction = PUMP_IDLE;
			Trig_SendPulse(Trig_GetLinksPointer(this->mNode));
			this->Say(4, &this->mSayDrained);
		}
	}
	else if (this->mAction == PUMP_FILL)
	{
		if (++this->mLevel >= FULL_LEVEL)
		{
			this->mLevel = FULL_LEVEL;
			this->mAction = PUMP_IDLE;
			this->Baddy_SendSignal();
			this->Say(2, &this->mSayFilled);
		}
	}

	if (this->pMessage)
	{
		for (CMessage* m = this->pMessage; m; m = m->mNext)
			m->field_10 |= 1;
		this->CleanUpMessages(0, 0);
	}
	if (this->mAIProcList)
		this->CleanUpAIProcList(1);
}

// @Ok
// 0x80740284, the gauge.
void CSm2WaterPump::Draw(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!player || player->field_1AC || player->field_E18 || this->mDelay <= 0)
		return;

	i32 angle = (this->mLevel * 0x18 + 0x4B0) & 0xFFF;
	i32 cosine = Cosine(angle);
	i32 sine = Sine(angle);
	i32 x[3] = { cosine * 5 >> 11, -(sine >> 11), sine >> 11 };
	i32 y[3] = { sine * 5 >> 11, cosine >> 11, -(cosine >> 11) };
	for (i32 i = 0; i < 3; i++)
	{
		x[i] = (x[i] * 0x1999 >> 12) + 0x1D8;
		y[i] += 0x40;
	}
	Sm2_DrawTriangle(1.0f, x, y, 0, 0, 0);

	i32 height = this->mLevel >> 2;
	Sm2_DrawBar(2.0f, 0x1D4, 0x74 - height, 9, height, 0x5E, 0x7C, 0xFC);
	Sm2_DrawPicture(3.0f, 0x39189E31, 0x1C2, 0x32);
	Sm2_DrawPicture(3.0f, 0x88918893, 0x1CC, 0x4D);
	Sm2_DrawPicture(3.0f, 0x88918893, 0x1CC, 0x5C);
	Sm2_DrawPicture(3.0f, 0x44F5317D, 0x1CC, 0x6B);
}

// @Ok
CBody* Sm2_CreateWaterPump(i16* pData, i32 node)
{
	return new CSm2WaterPump(pData, node);
}

// @Ok
void Sm2_DrawWaterPump(void)
{
	if (gWaterPump)
		gWaterPump->Draw();
}
