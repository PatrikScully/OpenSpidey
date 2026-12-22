// Test aids for unattended play, all off unless the variable is set:
//   SPIDEY_FUZZ=seed     random movement and attacks; continues from pause
//                        and death screens, skips scripted scenes
//   SPIDEY_FUZZ_AT=ms    when the random input starts (default 6000)
//   SPIDEY_GOD=1         keep the player's health up
//   SPIDEY_WARP=ms       every ms, move the player to the next trigger node
//                        or living enemy, to reach more of a level
//   SPIDEY_WARP_FROM=n   first trigger node used by SPIDEY_WARP
// Warping can put the player in places normal play cannot, so check anything
// it turns up against normal play.

#include "plat.h"
#include "../spidey.h"
#include "../PCInput.h"
#include "../front.h"
#include "../baddy.h"
#include "../trig.h"
#include "../ps2gamefmv.h"

#include <cstdio>
#include <cstdlib>

static u32 gFuzzState;

// @Bogus
static u32 fuzzRand(u32 n)
{
	gFuzzState = gFuzzState * 1103515245u + 12345u;
	return (gFuzzState >> 8) % n;
}

// @Bogus
static void pressAction(u8 dikState[256], u32 action)
{
	u32 key;
	PCINPUT_GetKeyboardMappingForAction(action, &key);
	if (key < 256)
		dikState[key] = 0x80;
}

// @Bogus
static int warpTarget(CPlayer* player, CVector* pos)
{
	static int node, baddy, turn;
	static int started;
	if (!started)
	{
		started = 1;
		const char* from = getenv("SPIDEY_WARP_FROM");
		node = from ? atoi(from) : 0;
	}

	turn++;
	if (turn & 1)
	{
		for (int tries = 0; tries < G_NUMNODES; tries++)
		{
			int n = node++ % G_NUMNODES;
			u16 type = *reinterpret_cast<u16*>(G_OFFSETLIST[n]);
			if (type != 1 && type != 3 && type != 5 && type != 8 &&
				type != 1000 && type != 1001 && type != 1002)
				continue;
			Trig_GetPosition(pos, n);
			printf("FUZZ warp node %d type %d\n", n, type);
			return 1;
		}
		return 0;
	}

	int count = 0;
	for (CBaddy* p = G_BADDY_LIST; p; p = reinterpret_cast<CBaddy*>(p->mNextItem))
		count++;
	if (!count)
		return 0;
	int want = baddy++ % count;
	CBaddy* p = G_BADDY_LIST;
	while (want--)
		p = reinterpret_cast<CBaddy*>(p->mNextItem);
	*pos = p->mPos;
	pos->vx += (static_cast<i32>(fuzzRand(200)) - 100) << 12;
	pos->vz += (static_cast<i32>(fuzzRand(200)) - 100) << 12;
	printf("FUZZ warp baddy %d/%d type %d\n", baddy - 1, count, p->mType);
	(void)player;
	return 1;
}

// @Bogus
void Plat_InputFuzz(u8 dikState[256], u32 nowMs)
{
	static int parsed, on, god;
	static u32 startAt, warpEvery, nextWarp, nextLog;
	static u32 moveUntil, moveA, moveB;
	static u32 tapUntil, tapA, tapB, nextTap;
	static u32 nextPause, nextMenu, menuUntil, menuKey;
	static i16 maxHealth;

	if (!parsed)
	{
		parsed = 1;
		const char* seed = getenv("SPIDEY_FUZZ");
		on = seed != 0;
		gFuzzState = seed ? static_cast<u32>(atoi(seed)) * 2654435761u + 1 : 1;
		const char* at = getenv("SPIDEY_FUZZ_AT");
		startAt = at ? static_cast<u32>(atoi(at)) : 6000;
		const char* warp = getenv("SPIDEY_WARP");
		warpEvery = warp ? static_cast<u32>(atoi(warp)) : 0;
		god = getenv("SPIDEY_GOD") != 0;
		nextPause = startAt + 15000;
		nextWarp = startAt + warpEvery;
	}
	if (!on)
		return;

	CPlayer* player = G_MECHLIST_PLAYER;
	if (god && player)
	{
		if (player->mHealth > maxHealth)
			maxHealth = player->mHealth;
		else if (player->mHealth > 0)
			player->mHealth = maxHealth;
	}

	if (nowMs < startAt)
		return;

	if (nowMs >= nextLog)
	{
		nextLog = nowMs + 5000;
		if (player)
			printf("FUZZ t=%u pos=%d,%d,%d hp=%d paused=%d scripted=%d level=%s\n",
				nowMs, player->mPos.vx >> 12, player->mPos.vy >> 12,
				player->mPos.vz >> 12, player->mHealth, gPausedMenu != 0,
				player->field_1AC, G_SAVE_GAME.field_4);
		else
			printf("FUZZ t=%u no player\n", nowMs);
	}

	// menus: paused, dead, between levels
	if (!player || gPausedMenu)
	{
		if (nowMs >= nextMenu)
		{
			nextMenu = nowMs + 700;
			menuUntil = nowMs + 120;
			menuKey = 0x1C;
		}
		if (nowMs < menuUntil)
			dikState[menuKey] = 0x80;
		return;
	}

	// scripted scene: esc is mapped to the skip button
	if (player->field_1AC)
	{
		if (nowMs >= nextMenu)
		{
			nextMenu = nowMs + 1500;
			menuUntil = nowMs + 120;
			menuKey = 0x01;
		}
		if (nowMs < menuUntil)
			dikState[menuKey] = 0x80;
		return;
	}

	if (warpEvery && nowMs >= nextWarp)
	{
		nextWarp = nowMs + warpEvery;
		CVector pos;
		if (warpTarget(player, &pos))
		{
			pos.vy -= 100 << 12;
			player->mPos = pos;
			player->mVel.vx = player->mVel.vy = player->mVel.vz = 0;
		}
	}

	if (nowMs >= nextPause)
	{
		nextPause = nowMs + 12000 + fuzzRand(20000);
		nextMenu = nowMs + 900;
		dikState[0x1C] = 0x80;
		return;
	}

	if (nowMs >= moveUntil)
	{
		static const u32 dirs[4] = { 1, 4, 8, 2 };
		moveUntil = nowMs + 150 + fuzzRand(1800);
		u32 r = fuzzRand(10);
		moveA = r < 5 ? 1 : (r < 9 ? dirs[fuzzRand(4)] : 0);
		moveB = fuzzRand(3) == 0 ? dirs[1 + fuzzRand(2)] : 0;
	}
	if (moveA)
		pressAction(dikState, moveA);
	if (moveB)
		pressAction(dikState, moveB);

	if (nowMs >= nextTap)
	{
		static const u32 buttons[7] = { 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400 };
		tapUntil = nowMs + (fuzzRand(5) == 0 ? 500 + fuzzRand(1500) : 100);
		tapA = buttons[fuzzRand(7)];
		tapB = fuzzRand(4) == 0 ? buttons[fuzzRand(7)] : 0;
		nextTap = tapUntil + 60 + fuzzRand(500);
	}
	if (nowMs < tapUntil)
	{
		pressAction(dikState, tapA);
		if (tapB)
			pressAction(dikState, tapB);
	}
}
