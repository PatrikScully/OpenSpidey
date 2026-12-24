#include "sm2_boss.h"
#include "sm2_e2m1bomb.h"
#include "sm2_shocker.h"

#include "sm2_panel.h"

#include "../src/PCGfx.h"
#include "../src/PCTex.h"
#include "../src/SpideyDX.h"
#include "../src/bit2.h"
#include "../src/m3dinit.h"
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
#include "../src/thug.h"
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
// 0x8004ED38 with 0 for the kind of the buzz
void Sm2_SpiderSense(i32 ticks)
{
	if (!G_MECHLIST_PLAYER)
		return;
	i32 isSeen = 0;
	for (CBaddy* baddy = G_BADDY_LIST; baddy && !isSeen;
			baddy = reinterpret_cast<CBaddy*>(baddy->mNextItem))
	{
		if (baddy->mType != 304)
			continue;
		CThug* thug = static_cast<CThug*>(baddy);
		isSeen = thug->CheckSightCone(thug->field_378, thug->field_374, thug->field_370,
				thug->field_37C, G_MECHLIST_PLAYER) != 0;
	}
	// the first of the two has no name in CPlayer, script command 196 also
	// writes both
	u8* player = reinterpret_cast<u8*>(G_MECHLIST_PLAYER);
	*reinterpret_cast<i32*>(player + 0xEC8) = isSeen;
	G_MECHLIST_PLAYER->field_ECC = ticks;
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

// The place is for a 512 by 240 screen. With a width of 0 the size is that of
// the texture, else its last column is drawn that wide.
// @Bogus
static i32 drawTexture(Texture* texture, i32 x, i32 y, i32 width, f32 depth, u32 bgr)
{
	if (!texture)
		return x;
	POLY_FT4* poly = reinterpret_cast<POLY_FT4*>(Panel_DrawTexturedPoly(texture, 0));
	if (!poly)
		return x;
	poly->r0 = static_cast<u8>(bgr);
	poly->g0 = static_cast<u8>(bgr >> 8);
	poly->b0 = static_cast<u8>(bgr >> 16);
	Panel_SetStretchedScreenCoords(x, y, poly, texture, 0, 0);
	if (width)
		poly->x1 = poly->x3 = static_cast<i16>(x + width);

	f32 sx = G_GAME_RESOLUTION_X / static_cast<f32>(G_XRES);
	f32 sy = G_GAME_RESOLUTION_Y / static_cast<f32>(G_YRES);
	// Half a pixel less on each side, or the filter mixes the edge with an
	// empty border or with the other side.
	f32 halfU = PCTex_GetTextureWScale(texture->clut) * 0.5f / (texture->u1 - texture->u0 + 1);
	f32 halfV = PCTex_GetTextureHScale(texture->clut) * 0.5f / (texture->v2 - texture->v0 + 1);
	f32 u = PCTex_GetTextureWScale(texture->clut) - halfU;
	f32 v = PCTex_GetTextureHScale(texture->clut) - halfV;
	f32 left = width ? u : halfU;
	u32 colour = 0xFF000000 | (poly->r0 << 16) | (poly->g0 << 8) | poly->b0;
	PCGfx_UseTexture(texture->clut, DCGfx_BlendingMode_1);
	PCGfx_DrawQPoly2D(
			poly->x0 * sx, poly->y0 * sy, left, halfV, colour,
			poly->x1 * sx, poly->y1 * sy, u, halfV, colour,
			poly->x2 * sx, poly->y2 * sy, left, v, colour,
			poly->x3 * sx, poly->y3 * sy, u, v, colour, depth);
	return poly->x1;
}

// @Ok
// The place is for a 512 by 240 screen, the size is that of the texture.
void Sm2_DrawPicture(u32 name, i32 x, i32 y, f32 depth, u32 bgr)
{
	drawTexture(Spool_FindTextureEntry(name), x, y, 0, depth, bgr);
}

// @Ok
// The places are from 0x80072978. It draws the rails with frame 3 of "Sp" in
// the disc's bits.psx. We load the bits.psx of the first game, where that
// picture is another one. Each line of the disc's picture has one colour, the
// one at the right side of the left end, so that column is used here.
void Sm2_DrawBossFrame(Texture* face, Texture* end)
{
	const i32 faceX = 448;
	const u32 grey = 0x808080;
	drawTexture(face, faceX, G_SCENE_BARS + 17, 0, 1.0f, grey);
	i32 x = drawTexture(end, 281, G_SCENE_BARS + 25, 0, 1.0f, grey);
	drawTexture(end, x, G_SCENE_BARS + 25, faceX - x, 1.0f, grey);
}

// @Ok
void Sm2_DrawBossPanel(void)
{
	Sm2_DrawShockerGauge();
	Sm2_DrawKeys();
	Sm2_PanelDisplay();
}

// @Bogus
static void dropFromWall(CPlayer* player)
{
	player->field_8E9 = 0;
	player->field_8E8 = 0;
	player->field_AD4 = 0;
	player->field_A8.vx = 0;
	player->field_A8.vy = -4096;
	player->field_A8.vz = 0;
	player->field_C6C.vy = 0;
	VECTOR* normal = reinterpret_cast<VECTOR*>(&player->field_C6C);
	VectorNormal(normal, normal);
	player->OrientToNormal(1, &player->field_C6C);
	player->PlaySingleAnim(0xB0, 0, -1);
}

// @Bogus
static i32 clearLine(CPlayer* player, const CVector* dir, i32 back, i32 forward)
{
	CVector from = player->mPos;
	from.vx -= dir->vx * back;
	from.vz -= dir->vz * back;
	CVector to = player->mPos;
	to.vx += dir->vx * forward;
	to.vz += dir->vz * forward;
	return Utils_LineOfSight(&from, &to, 0, 0);
}

// @Ok
// The reactions at the end of 0x80052D18. The caller has played the plain hit
// animation.
i32 Sm2_PlayerHitReaction(CPlayer* player, const SHitInfo* hit)
{
	const CVector* dir = &hit->field_C;
	i32 directed = (hit->field_0 & 8) != 0;
	i32 ticks = player->field_80;
	i32 onWall = player->field_8E8 || player->field_8E9;
	i32 kind = hit->field_4;

	switch (kind)
	{
		// electric shock and the push of the plane
		case 0x15:
		case 0x1F:
		{
			if (onWall)
			{
				dropFromWall(player);
				return 1;
			}
			CVector normal;
			normal.vx = dir->vx >> 12;
			normal.vy = 0;
			normal.vz = dir->vz >> 12;
			VectorNormal(reinterpret_cast<VECTOR*>(&normal), reinterpret_cast<VECTOR*>(&normal));
			player->OrientToNormal(1, &normal);
			player->PlaySingleAnim(kind == 0x1F ? 0xB0 : 0xAC, 0, -1);
			player->field_DF8 = 0;
			if (kind == 0x15 && directed)
			{
				player->mVel.vx = dir->vx * 0x30;
				player->mVel.vz = dir->vz * 0x30;
			}
			return 1;
		}

		case 0x1C:
		case 0x1D:
			if (onWall)
				dropFromWall(player);
			else if (kind == 0x1D && directed && clearLine(player, dir, 0, ticks * 0x40))
			{
				player->mVel.vx = dir->vx * 0x40;
				player->mVel.vz = dir->vz * 0x40;
			}
			return 1;

		case 0x1E:
			if (!directed)
				return 1;
			player->mVel.vy = 0;
			if (clearLine(player, dir, ticks * 300, ticks * 300))
			{
				player->mVel.vx = dir->vx * 300;
				player->mVel.vz = dir->vz * 300;
			}
			else
			{
				player->mVel.vx = 0;
				player->mVel.vz = 0;
			}
			player->PlaySingleAnim(0xAC, 0, -1);
			return 1;

		default:
			return 0;
	}
}
