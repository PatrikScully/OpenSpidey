#include "sm2_thermo.h"
#include "sm2_terminal.h"

#include "../src/flash.h"
#include "../src/baddy.h"
#include "../src/ob.h"
#include "../src/panel.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/utils.h"

static i32 gTemperature = SM2_TEMPERATURE_NORMAL;

// where the panels start, 0x0060F76C in panel.cpp
static i32* const gPanelScreenY = reinterpret_cast<i32*>(0x0060F76C);

// @Ok
i32 Sm2_GetTemperature(void)
{
	return gTemperature;
}

// @Ok
void Sm2_SetTemperature(i32 value)
{
	gTemperature = value > SM2_TEMPERATURE_MAX ? SM2_TEMPERATURE_MAX : value;
}

class CSm2Thermo : public CBody
{
	public:
		CSm2Thermo(i16* pData, i32 node);
		virtual ~CSm2Thermo(void);
		virtual void AI(void);

		void Draw(void) const;

	private:
		void Piece(i32 x, i32 y, Texture* texture) const;

		i32 mOn;
		Texture* mpTube;
		Texture* mpTop;
		Texture* mpFoot;
};

static CSm2Thermo* gThermo;

// @Ok
// 0x806C00F4
CSm2Thermo::CSm2Thermo(i16* pData, i32 node)
{
	this->mType = 416;
	this->mRMinor = 0;
	this->mNode = static_cast<u16>(node);
	this->mCBodyFlags &= ~0x10;
	this->AttachTo(&G_CONTROL_BADDY_LIST);
	this->SquirtAngles(this->SquirtPos(pData));
	this->mpTube = Spool_FindTextureEntry(0xE43F2D6Eu);
	this->mpTop = Spool_FindTextureEntry(0x6E73120Bu);
	this->mpFoot = Spool_FindTextureEntry(0x3D101F8Eu);
	this->mOn = 0;
	gTemperature = SM2_TEMPERATURE_NORMAL;
	gThermo = this;
}

// @Ok
// 0x806C01C4
CSm2Thermo::~CSm2Thermo(void)
{
	this->DeleteFrom(&G_CONTROL_BADDY_LIST);
	gTemperature = SM2_TEMPERATURE_NORMAL;
	if (gThermo == this)
		gThermo = 0;
}

// @Ok
// 0x806C0234. In kid mode the heat never goes away.
void CSm2Thermo::AI(void)
{
	if (G_DIFFICULTY_LEVEL == 0)
		return;
	if (this->mInputFlags & 1)
	{
		this->mInputFlags &= ~1;
		this->mOn ^= 1;
		Flash_Reset();
	}
	i32 before = gTemperature;
	if (gTemperature > SM2_TEMPERATURE_NORMAL)
	{
		gTemperature -= this->field_80;
		if (gTemperature < SM2_TEMPERATURE_NORMAL)
			gTemperature = SM2_TEMPERATURE_NORMAL;
	}
	if (!this->mOn)
		return;
	if (gTemperature > SM2_TEMPERATURE_NORMAL)
		Flash_Screen(static_cast<u8>((gTemperature - SM2_TEMPERATURE_NORMAL) * 0x80
				/ (SM2_TEMPERATURE_MAX - SM2_TEMPERATURE_NORMAL)), 0, 0, 1000000, 0, 0);
	else if (before > SM2_TEMPERATURE_NORMAL)
		Flash_Reset();
}

// @Ok
void CSm2Thermo::Piece(i32 x, i32 y, Texture* texture) const
{
	if (!texture)
		return;
	// the picture is for a screen that is 320 dots wide
	i32 width = ((texture->u1 - texture->u0) * 8 + 2) / 5;
	Sm2_DrawPicture(1.0f, x, y, width, texture->v2 - texture->v0, texture);
}

// @Ok
void CSm2Thermo::Draw(void) const
{
	if (G_DIFFICULTY_LEVEL == 0 || !this->mOn || G_MECHLIST_PLAYER->field_1AC
			|| Sm2_TerminalIsActive())
		return;
	i32 y = *gPanelScreenY;
	DCPanel_DrawFlatShadedPoly(2.0f, 0x1CA, y + (SM2_TEMPERATURE_MAX - gTemperature) / 0x44 + 0x19,
			9, gTemperature / 0x44, 0xFF, 0, 0, 0, 0);
	this->Piece(0x1C2, y + 0x1E, this->mpTube);
	this->Piece(0x1C2, y + 0x2D, this->mpTube);
	this->Piece(0x1C2, y + 0x13, this->mpTop);
	this->Piece(0x1B8, y + 0x3C, this->mpFoot);
}

// @Ok
void Sm2_DisplayThermo(void)
{
	if (gThermo)
		gThermo->Draw();
}

// @Ok
CBody* Sm2_CreateThermo(i16* pData, i32 node)
{
	return new CSm2Thermo(pData, node);
}
