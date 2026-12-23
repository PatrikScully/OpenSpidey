#include "sm2_boss.h"

#include "../src/bit2.h"
#include "../src/m3dutils.h"
#include "../src/mem.h"
#include "../src/front.h"
#include "../src/ob.h"
#include "../src/panel.h"
#include "../src/ps2funcs.h"
#include "../src/ps2pad.h"
#include "../src/texture.h"
#include "../src/spidey.h"
#include "../src/spool.h"
#include "../src/utils.h"
#include "../src/web.h"

struct SBossBar
{
	i32 type;
	u32 face;
	u32 hurt;
};

// from the switch in 0x80072150
static const SBossBar gBars[] =
{
	{ 0x14B, 0x7B9641D4, 0x9C5ABFED },
	{ 0x14D, 0xD0D0309B, 0xA5BBAE88 },
	{ 0x14F, 0xC0AB4B87, 0x072E5927 },
	{ 0x151, 0x2A24F92C, 0x284221CA },
	{ 0x152, 0xC6ED5D3F, 0x67DF954F },
	{ 0x154, 0xC0AB4B87, 0x072E5927 },
	{ 0x156, 0x41AEA701, 0x652B2760 },
	{ 0x157, 0xC32A695F, 0xCFCE2534 },
	{ 0x15B, 0x3C9D2A0F, 0x7E0B5CBE },
};
const u32 BOSS_WORD = 0x88246D95;

static i32 gHurt;

// @Ok
i32 Sm2_BossBarTextures(i32 type, Texture** textures)
{
	for (u32 i = 0; i < sizeof(gBars) / sizeof(gBars[0]); i++)
	{
		if (gBars[i].type != type)
			continue;
		textures[0] = Spool_FindTextureEntry(gBars[i].face);
		textures[1] = Spool_FindTextureEntry(BOSS_WORD);
		textures[2] = Spool_FindTextureEntry(gBars[i].hurt);
		gHurt = 0;
		return textures[0] && textures[1] && textures[2];
	}
	return 0;
}

// @Ok
void Sm2_SetBossHurt(i32 hurt)
{
	gHurt = hurt;
}

// @Ok
i32 Sm2_BossHurt(void)
{
	return gHurt;
}

// @Ok
i32 Sm2_BossHitKind(const SHitInfo* hit)
{
	// CManipOb::Chunk writes the kind of an explosion, but without the flag
	if (!(hit->field_0 & 2))
		return hit->field_0 == 28 ? hit->field_4 : 0;
	switch (hit->field_4)
	{
		// dome shock wave
		case 21:
		case 22:
			return SM2_HIT_DOME;
		// thrown object
		case 23:
			return SM2_HIT_THROWN;
		default:
			return hit->field_4;
	}
}

// @Ok
i32 Sm2_ThrownObjectHits(i32 type)
{
	switch (type)
	{
		case 0x130: case 0x132: case 0x138: case 0x13D: case 0x140:
		case 0x14A: case 0x14B: case 0x14D: case 0x14E: case 0x14F:
		case 0x151: case 0x152: case 0x153: case 0x154: case 0x156:
		case 0x157: case 0x158: case 0x159: case 0x15A: case 0x19C:
		case 0x1AD:
			return 1;
		default:
			return 0;
	}
}

// @Ok
void Sm2_SpiderSense(i32 ticks)
{
	if (G_MECHLIST_PLAYER)
		G_MECHLIST_PLAYER->field_ECC = ticks;
}

// @Ok
void Sm2_ShakePad(i32 time)
{
	if (!G_SAVE_GAME.field_7B)
		return;
	if (Pad_GetActuatorTime(0, 0) < 3)
		Pad_ActuatorOn(0, static_cast<u16>(time), 0, 1);
	if (Pad_GetActuatorTime(0, 1) < 3)
		Pad_ActuatorOn(0, static_cast<u16>(time), 1, 200);
}

// @Ok
void Sm2_HookPosition(CVector* pos, CSuper* body, i32 hook)
{
	SHook at;
	at.Part.vx = 0;
	at.Part.vy = 0;
	at.Part.vz = 0;
	at.Offset = static_cast<i16>(hook);
	VECTOR out;
	M3dUtils_GetDynamicHookPosition(&out, body, &at);
	pos->vx = out.vx;
	pos->vy = out.vy;
	pos->vz = out.vz;
}

// @Bogus
static CTrapWebEffect* webOf(SHandle* handle)
{
	if (!handle->pWhatever)
		return 0;
	return static_cast<CTrapWebEffect*>(Mem_RecoverPointer(handle));
}

// @Ok
i32 Sm2_WebAmount(CSuper* body)
{
	CTrapWebEffect* web = webOf(&body->field_104);
	return web && web->field_44 ? web->field_44->mNumSegs : 0;
}

// @Ok
void Sm2_BurstWeb(SHandle* handle)
{
	CTrapWebEffect* web = webOf(handle);
	if (web)
		web->Burst();
	handle->pWhatever = 0;
}
