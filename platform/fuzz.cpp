// Test aids for unattended play, all off unless the variable is set:
//   SPIDEY_FUZZ=seed     random movement and attacks; continues from pause
//                        and death screens, skips scripted scenes
//   SPIDEY_FUZZ_AT=ms    when the random input starts (default 6000)
//   SPIDEY_GOD=1         keep the player's health up
//   SPIDEY_WARP=ms       every ms, move the player to the next trigger node
//                        or living enemy, to reach more of a level
//   SPIDEY_WARP_FROM=n   first trigger node used by SPIDEY_WARP
//   SPIDEY_SCRIPT=list   drive a level step by step, to check that it can be
//                        finished. "delay:command[:a[:b[:c]]],..." where the
//                        delay (ms) counts only while the player has control:
//                        pulse:node        send a pulse to a trigger node
//                        touch:node        fire a command point as if touched
//                        warp:node         move the player to a node
//                        near:node:dx      move the player next to a baddy, dx is
//                                          150 when left out
//                        place:x:y:z       move the player to a position
//                        on:node           drop the player onto an object
//                        tread:node        tell a platform it is stood on
//                        diff:n            set the difficulty, 0 is kid mode
//                        flick:node        flick a switch
//                        put:node:x:z      pick up an object and drop it at x,z
//                        tug:node          pull an object like a web does
//                        until:name        wait until this level runs, so one
//                                          list can drive several levels
//                        menus             from now on answer the menus between
//                                          levels with enter
//                        walk:node:ms      walk to a node with the real keys, jump
//                                          when stuck. Goes on after ms
//                        fight:type:ms     walk to the nearest baddy of a type
//                                          (0 is any), shoot web on the way and
//                                          hit it with the real keys until none
//                                          is left, or for ms
//                        goto:name         load a level such as l8a6_t, the
//                                          shell stays in use afterwards
//                        win:name          finish the level, name is the next
//                        hit:node:dmg:kind hit the object made by a node
//                        hittype:t:dmg:kind hit every baddy of a type.
//                                          kind is the flags of the hit, plus
//                                          256 times its number
//                        web:t:n           spray web on every baddy of a
//                                          type for n frames, without aiming
//                        shot              save a picture now
//                        view:pitch:yaw:up put the camera above the player, in
//                                          degrees, for good. up is 200 when
//                                          left out, pitch 90 looks down
//                        face:node         turn the player to an object
//                        state             print what the player does
//                        list              print baddies and their state
//                        key:code:ms       press a DirectInput key, for 120 ms
//                                          if no time is given
//                        button:mask       press the key of a pad button
//                        noskip            let scripted scenes run from now on
//                        terminal          press the buttons that solve the
//                                          Enter Electro terminal in use
//                        hold:actions:ms   keep the keys of a mask of actions down,
//                                          1 up, 2 down, 4 left, 8 right,
//                                          0x10 to 0x2000 the buttons
//                        shots:n:ms        save n pictures, one every ms
//                        special:n         kind of web in Enter Electro, 21
//                                          for antidote
// Warping can put the player in places normal play cannot, so check anything
// it turns up against normal play.

#include "plat.h"
#include "interp.h"
#include "sm2_terminal.h"
#include "game_id.h"
#include "sm2_specweb.h"
#include "../src/DXsound.h"
#include "../src/spidey.h"
#include "../src/PCInput.h"
#include "../src/front.h"
#include "../src/baddy.h"
#include "../src/trig.h"
#include "../src/ps2gamefmv.h"
#include "../src/platform.h"
#include "../src/utils.h"
#include "../src/switch.h"
#include "../src/manipob.h"
#include "../src/web.h"
#include "../src/powerup.h"
#include "../src/camera.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

static u32 gFuzzState;
static int gShots, gShotEvery;

// @Bogus
// True when the script wants a picture of this frame.
int Plat_ScriptShot(u32 nowMs)
{
	static u32 next;
	if (gShots <= 0 || nowMs < next)
		return 0;
	gShots--;
	next = nowMs + gShotEvery;
	return 1;
}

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
static CBody* scriptFind(CBody* list, i32 node)
{
	for (CBody* p = list; p; p = reinterpret_cast<CBody*>(p->mNextItem))
		if (p->mNode == node)
			return p;
	return 0;
}

// @Bogus
static CBody* scriptFindNode(i32 node)
{
	CBody* p = scriptFind(reinterpret_cast<CBody*>(G_BADDY_LIST), node);
	if (!p)
		p = scriptFind(G_CONTROL_BADDY_LIST, node);
	if (!p)
		p = scriptFind(G_ENVIRONMENTAL_OBJECT_LIST, node);
	// far away objects are suspended, move near one to wake it up
	if (!p)
		p = scriptFind(G_SUSPENEDED_LIST, node);
	return p;
}

// @Bogus
static void scriptPrint(const char* list, CBody* p)
{
	for (; p; p = reinterpret_cast<CBody*>(p->mNextItem))
	{
		printf("SCRIPT %s type=%d node=%d hp=%d flags=%x pos=%d,%d,%d", list,
			p->mType, p->mNode, p->mHealth, p->mCBodyFlags, p->mPos.vx >> 12,
			p->mPos.vy >> 12, p->mPos.vz >> 12);
		if (p->mType == 304 || p->mType == 312)
			printf(" state=%d:%d", static_cast<CBaddy*>(p)->field_31C.bothFlags,
				static_cast<CBaddy*>(p)->dumbAssPad);
		printf("\n");
	}
}

// @Bogus
static void scriptHit(CBody* p, i32 damage, i32 kind, CPlayer* player)
{
	SHitInfo hit;
	memset(&hit, 0, sizeof(hit));
	// low byte: the flags, above it the kind of the hit
	hit.field_0 = static_cast<u8>(kind);
	hit.field_4 = kind >> 8;
	hit.field_8 = static_cast<u16>(damage);
	hit.field_C.vx = p->mPos.vx - player->mPos.vx;
	hit.field_C.vz = p->mPos.vz - player->mPos.vz;
	p->Hit(&hit);
}

// @Bogus
static void scriptMove(CPlayer* player, const CVector& pos)
{
	player->mPos = pos;
	player->mVel.vx = player->mVel.vy = player->mVel.vz = 0;
}

// @Bogus
static CBody* scriptNearest(CPlayer* player, i32 type)
{
	CBody* best = 0;
	i32 bestAt = 0x7FFFFFFF;
	for (CBody* p = reinterpret_cast<CBody*>(G_BADDY_LIST); p;
		p = reinterpret_cast<CBody*>(p->mNextItem))
	{
		if (p->mHealth <= 0 || (type && p->mType != type))
			continue;
		i32 at = Utils_XZDist(&player->mPos, &p->mPos);
		if (at < bestAt)
		{
			bestAt = at;
			best = p;
		}
	}
	return best;
}

// @Bogus
// Hold the direction keys that lead to a place, as seen by the camera.
static void scriptSteer(u8 dikState[256], CPlayer* player, CVector* to, u32 nowMs)
{
	static CVector old;
	static u32 check, jumpUntil;
	CSVector view, aim;
	Utils_CalcAim(&view, &G_CAMERA_LIST->mPos, &player->mPos);
	Utils_CalcAim(&aim, &player->mPos, to);
	static const u32 dirs[8] = { 1, 1 | 4, 4, 2 | 4, 2, 2 | 8, 8, 1 | 8 };
	u32 dir = dirs[((aim.vy - view.vy + 256) >> 9) & 7];
	for (u32 bit = 1; bit < 16; bit <<= 1)
		if (dir & bit)
			pressAction(dikState, bit);
	if (nowMs >= check)
	{
		check = nowMs + 700;
		if (Utils_XZDist(&player->mPos, &old) < 40)
			jumpUntil = nowMs + 250;
		old = player->mPos;
	}
	if (nowMs < jumpUntil)
		pressAction(dikState, 0x10);
}

// @Bogus
static void scriptRun(CPlayer* player, const char* command)
{
	char name[16] = "";
	int a = 0, b = 1000, c = 4;
	sscanf(command, "%15[a-z]:%i:%i:%i", name, &a, &b, &c);
	printf("SCRIPT %s level=%s\n", command, G_SAVE_GAME.field_4);

	if (!strcmp(name, "pulse"))
		Trig_SendPulseToNode(a);
	else if (!strcmp(name, "touch"))
	{
		// the checksum of a command point (node type 6) follows its links
		u16* node = reinterpret_cast<u16*>(G_OFFSETLIST[a]);
		u32 at = reinterpret_cast<u32>(&node[node[1] + 2]);
		if (at & 2)
			at += 2;
		u32 checksum = *reinterpret_cast<u32*>(at);
		SCommandPoint* point = Trig_TriggerCommandPoint(checksum, false);
		printf("SCRIPT touch node %d type %d checksum %08x %s\n", a, node[0],
			checksum, point ? "fired" : "did nothing");
	}
	else if (!strcmp(name, "warp"))
	{
		CVector pos;
		Trig_GetPosition(&pos, a);
		scriptMove(player, pos);
	}
	else if (!strcmp(name, "place"))
	{
		CVector pos;
		pos.vx = a << 12;
		pos.vy = b << 12;
		pos.vz = c << 12;
		scriptMove(player, pos);
	}
	else if (!strcmp(name, "die"))
	{
		// lethal damage, for the retry screen (SPIDEY_GOD=2 keeps it working)
		SHitInfo hit;
		memset(&hit, 0, sizeof(hit));
		hit.field_0 = 4;
		hit.field_8 = 10000;
		hit.field_C.vx = 1 << 12;
		player->Hit(&hit);
		printf("SCRIPT die hp now %d\n", player->mHealth);
	}
	else if (!strcmp(name, "special") && PLAT_IS_SM2)
	{
		if (a > 3)
			Sm2_TakeSpecWeb(player, 21, 3);
		else
			player->field_5E8 = static_cast<char>(a);
		player->mWebbing = 0x1000;
		printf("SCRIPT special %d\n", a);
	}
	else if (!strcmp(name, "diff"))
		G_DIFFICULTY_LEVEL = a;
	else if (!strcmp(name, "face"))
	{
		CBody* p = scriptFindNode(a);
		if (p)
		{
			CSVector aim;
			Utils_CalcAim(&aim, &player->mPos, &p->mPos);
			CVector zero(0, 0, 0);
			player->field_548 = (aim.vy - player->GetEffectiveHeading()) & 0xFFF;
			player->OrientToNormal(false, &zero);
			player->field_548 = 0;
			player->PutCameraBehind(10);
		}
	}
	else if (!strcmp(name, "view"))
	{
		CVector pos = player->mPos;
		pos.vy -= (c == 4 ? 200 : c) << 12;
		CSVector angles;
		angles.vx = static_cast<i16>(a * 4096 / 360);
		angles.vy = static_cast<i16>((b == 1000 ? 0 : b) * 4096 / 360);
		angles.vz = 0;
		G_CAMERA_LIST->SetFixedPosAnglesMode(pos, angles, 0);
	}
	else if (!strcmp(name, "shot"))
	{
		// saved at the next flip, like SPIDEY_SHOTS
		DXPOLY_SaveScreen();
	}
	else if (!strcmp(name, "state"))
		printf("SCRIPT state %x anim %x:%d pos %d,%d,%d web %d hp %d type %d darts %d lock %d\n", player->field_E1C, player->mAnim, player->mFrame,
			player->mPos.vx >> 12, player->mPos.vy >> 12, player->mPos.vz >> 12, player->mWebbing, player->mHealth, player->field_5E8, Sm2_AntidoteCount(),
			Mem_RecoverPointer(&gSm2Player.mTarget) != 0);
	else if (!strncmp(command, "goto:", 5) || !strncmp(command, "win:", 4))
	{
		// restart into another level, the same way a level restart does
		char* save = reinterpret_cast<char*>(&G_SAVE_GAME);
		strncpy(G_SAVE_GAME.field_4, strchr(command, ':') + 1, 8);
		G_SAVE_GAME.field_4[8] = 0;
		G_SAVE_GAME.mRestartPointName[0] = 0;
		memset(save + 0x48, 0, 12);
		save[0x79] = 0;
		gLevelStatus = command[0] == 'w' ? 3 : 1;
	}
	else if (!strcmp(name, "put"))
	{
		// pick an object up and let it fall somewhere else
		CBody* p = scriptFindNode(a);
		if (p && p->mType == 401)
		{
			CManipOb* ob = reinterpret_cast<CManipOb*>(p);
			ob->Pickup();
			ob->mPos.vx = b << 12;
			ob->mPos.vz = c << 12;
			ob->mFlags &= ~0x20;
			CVector still;
			still.vx = 0;
			still.vy = 0;
			still.vz = 0;
			ob->Drop(&still);
		}
		else
			printf("SCRIPT node %d is not a live object\n", a);
	}
	else if (!strcmp(name, "tug"))
	{
		// what CWeb::SwitchToSnap does when a web pulls an object
		CBody* p = scriptFindNode(a);
		if (p && p->mType == 401)
		{
			CVector pull = (player->mPos - p->mPos) >> 5;
			CVector at = p->mPos;
			reinterpret_cast<CManipOb*>(p)->TugImpulse(&at, &pull);
		}
		else
			printf("SCRIPT node %d is not a live object\n", a);
	}
	else if (!strcmp(name, "flick"))
	{
		CBody* p = scriptFindNode(a);
		if (p && p->mType == 407)
		{
			CSwitch* sw = reinterpret_cast<CSwitch*>(p);
			printf("SCRIPT switch %d state %d\n", a, sw->field_100);
			sw->Flick();
		}
		else
			printf("SCRIPT node %d is not a live switch\n", a);
	}
	else if (!strcmp(name, "tread"))
	{
		CBody* p = scriptFindNode(a);
		if (p && p->mType == 402)
			reinterpret_cast<CPlatform*>(p)->NotifyTrodUpon(player, 0, 0);
		else
			printf("SCRIPT node %d is not a live platform\n", a);
	}
	else if (!strcmp(name, "near") || !strcmp(name, "hit") ||
		!strcmp(name, "on"))
	{
		CBody* p = scriptFindNode(a);
		if (!p)
			printf("SCRIPT node %d has no live object\n", a);
		else if (name[0] == 'o')
		{
			// just above it, so that the player lands on it
			CVector pos = p->mPos;
			pos.vy -= 150 << 12;
			scriptMove(player, pos);
		}
		else if (name[0] == 'n')
		{
			CVector pos = p->mPos;
			pos.vx += (b ? b : 150) * 4096;
			pos.vy -= 50 << 12;
			scriptMove(player, pos);
		}
		else
		{
			scriptHit(p, b, c, player);
			printf("SCRIPT hit node %d type %d hp now %d\n", a, p->mType,
				p->mHealth);
		}
	}
	else if (!strcmp(name, "hittype"))
	{
		CBody* p = reinterpret_cast<CBody*>(G_BADDY_LIST);
		while (p)
		{
			CBody* next = reinterpret_cast<CBody*>(p->mNextItem);
			if (p->mType == a && p->mHealth > 0)
			{
				scriptHit(p, b, c, player);
				printf("SCRIPT hit type %d node %d hp now %d\n", a, p->mNode,
					p->mHealth);
			}
			p = next;
		}
	}
	else if (!strcmp(name, "web"))
	{
		// what CPlayer does for each frame of the web spray
		for (CBody* p = reinterpret_cast<CBody*>(G_BADDY_LIST); p;
			p = reinterpret_cast<CBody*>(p->mNextItem))
		{
			if (p->mType != a)
				continue;
			i32 stuck = 0;
			for (i32 i = 0; i < b; i++)
			{
				if (!reinterpret_cast<CBaddy*>(p)->TrapWeb())
					break;
				Web_Trap(reinterpret_cast<CSuper*>(p), 0);
				stuck++;
			}
			printf("SCRIPT web type %d node %d hp %d, %d frames\n", a, p->mNode,
				p->mHealth, stuck);
		}
	}
	else if (!strcmp(name, "list"))
	{
		printf("SCRIPT player pos=%d,%d,%d hp=%d\n", player->mPos.vx >> 12,
			player->mPos.vy >> 12, player->mPos.vz >> 12, player->mHealth);
		scriptPrint("baddy", reinterpret_cast<CBody*>(G_BADDY_LIST));
		scriptPrint("control", G_CONTROL_BADDY_LIST);
		scriptPrint("env", G_ENVIRONMENTAL_OBJECT_LIST);
		scriptPrint("suspended", G_SUSPENEDED_LIST);
		scriptPrint("powerup", reinterpret_cast<CBody*>(G_POWER_UP_LIST));
	}
}

// @Bogus
static void scriptStep(u8 dikState[256], u32 nowMs)
{
	static const char* next;
	static int parsed, waiting, solving, noSkip;
	static u32 last, waited, keyUntil, key, nextSkip, holdUntil, holdAction;
	static char level[16];
	static int menus, goal;      // goal: 1 walk, 2 fight
	static i32 goalArg;
	static u32 goalUntil, nextMenu, goalLog;

	if (!parsed)
	{
		parsed = 1;
		next = getenv("SPIDEY_SCRIPT");
		last = nowMs;
	}
	if (!next)
		return;
	// the end of the log must survive when the run is stopped
	static u32 nextFlush;
	if (nowMs >= nextFlush)
	{
		nextFlush = nowMs + 200;
		fflush(stdout);
	}

	if (strncmp(level, G_SAVE_GAME.field_4, sizeof(level) - 1))
	{
		strncpy(level, G_SAVE_GAME.field_4, sizeof(level) - 1);
		printf("SCRIPT t=%u level is now %s\n", nowMs, level);
	}

	if (nowMs < keyUntil)
		dikState[key] = 0x80;
	if (solving && !gPausedMenu && Sm2_TerminalHint())
		pressAction(dikState, static_cast<u32>(Sm2_TerminalHint()));

	if (nowMs < holdUntil)
		for (u32 bit = 1; bit; bit <<= 1)
			if (holdAction & bit)
				pressAction(dikState, bit);

	u32 elapsed = nowMs - last;
	last = nowMs;
	CPlayer* player = G_MECHLIST_PLAYER;
	static u32 skipWait = 1000;
	if (gPausedMenu)
	{
		// this scene can not be skipped here, let it run for longer
		if (skipWait < 6000)
			skipWait = 6000;
		// esc did not skip a scene and paused instead: continue
		if (nowMs >= keyUntil + 300)
		{
			nextSkip = nowMs + skipWait;
			keyUntil = nowMs + 120;
			key = 0x1C;
		}
		return;
	}
	if (!player)
	{
		if (menus && nowMs >= nextMenu)
		{
			nextMenu = nowMs + 1500;
			keyUntil = nowMs + 120;
			key = 0x1C;
		}
		return;
	}
	nextMenu = nowMs + 3000;
	static u32 nextState, frames;
	frames++;
	if (nowMs >= nextState)
	{
		nextState = nowMs + 1000;
		printf("SCRIPT t=%u frames=%u wait=%u scripted=%d paused=%d hp=%d pos=%d,%d,%d diff=%d blocked=%d,%d status=%d restart=%d/%.20s\n", nowMs, frames, waited,
			player->field_1AC, gPausedMenu != 0, player->mHealth,
			player->mPos.vx >> 12, player->mPos.vy >> 12, player->mPos.vz >> 12,
			G_DIFFICULTY_LEVEL, *reinterpret_cast<i32*>(0x0068293C),
			*reinterpret_cast<i32*>(0x00682950), gLevelStatus, G_RESTARTNODE,
			G_SAVE_GAME.mRestartPointName);
	}

	if (player->field_1AC)
	{
		// scripted scene: skip it with esc
		if (!noSkip && nowMs >= nextSkip)
		{
			nextSkip = nowMs + skipWait;
			keyUntil = nowMs + 120;
			key = 0x01;
		}
		return;
	}

	if (goal)
	{
		CVector to;
		i32 done = nowMs >= goalUntil;
		if (goal == 1)
		{
			Trig_GetPosition(&to, goalArg);
			i32 dy = (player->mPos.vy - to.vy) >> 12;
			if (Utils_XZDist(&player->mPos, &to) < 100 && dy > -400 && dy < 400)
				done = 1;
			if (!done)
				scriptSteer(dikState, player, &to, nowMs);
		}
		else
		{
			CBody* p = scriptNearest(player, goalArg);
			if (!p)
				done = 1;
			else if (!done)
			{
				i32 distance = Utils_XZDist(&player->mPos, &p->mPos);
				if (distance > 130 || nowMs % 600 < 120)
					scriptSteer(dikState, player, &p->mPos, nowMs);
				if (distance < 220 && nowMs % 300 < 120)
					pressAction(dikState, nowMs % 1800 < 1200 ? 0x40 : 0x20);
				else if (distance >= 220 && distance < 1500 && nowMs % 2000 < 150)
					pressAction(dikState, 0x80);
				if (nowMs >= goalLog)
				{
					goalLog = nowMs + 2000;
					printf("SCRIPT fight type %d node %d hp %d far %d, player hp %d\n",
						p->mType, p->mNode, p->mHealth, distance, player->mHealth);
				}
			}
		}
		if (!done)
			return;
		printf("SCRIPT t=%u goal %d:%d ended at %d,%d,%d %s\n", nowMs, goal, goalArg,
			player->mPos.vx >> 12, player->mPos.vy >> 12, player->mPos.vz >> 12,
			nowMs >= goalUntil ? "by time" : "reached");
		goal = 0;
	}

	// elapsed is capped so that loading screens do not use up a delay
	waited += elapsed > 100 ? 100 : elapsed;

	char command[64];
	int delay, used;
	if (sscanf(next, "%d:%63[^,]%n", &delay, command, &used) != 2)
		return;
	if (waited < static_cast<u32>(delay))
		return;
	if (!strncmp(command, "until:", 6) && strcasecmp(command + 6, G_SAVE_GAME.field_4))
		return;
	waited = 0;
	next += used;
	if (*next == ',')
		next++;

	// hand the input back to SPIDEY_KEYS, so menus can be tested
	if (!strcmp(command, "stop"))
	{
		next = 0;
		return;
	}

	if (!strncmp(command, "until:", 6))
	{
		printf("SCRIPT %s reached\n", command);
		return;
	}

	if (!strcmp(command, "noskip"))
	{
		noSkip = 1;
		return;
	}
	if (!strcmp(command, "terminal"))
	{
		solving = 1;
		return;
	}
	if (!strncmp(command, "button:", 7))
	{
		u32 code;
		PCINPUT_GetKeyboardMappingForAction(
			static_cast<u32>(strtol(command + 7, 0, 0)), &code);
		if (code < 256)
		{
			key = code;
			keyUntil = nowMs + 120;
		}
		printf("SCRIPT %s\n", command);
		return;
	}
	if (!strcmp(command, "menus"))
	{
		menus = 1;
		return;
	}
	int ms;
	if (sscanf(command, "walk:%d:%d", &goalArg, &ms) == 2 ||
		sscanf(command, "fight:%d:%d", &goalArg, &ms) == 2)
	{
		goal = command[0] == 'w' ? 1 : 2;
		goalUntil = nowMs + ms;
		printf("SCRIPT t=%u %s\n", nowMs, command);
		return;
	}
	if (sscanf(command, "shots:%d:%d", &gShots, &gShotEvery) == 2)
	{
		printf("SCRIPT t=%u %s\n", nowMs, command);
		return;
	}
	if (sscanf(command, "hold:%i:%d", reinterpret_cast<int*>(&holdAction), &ms) == 2)
	{
		holdUntil = nowMs + ms;
		printf("SCRIPT %s\n", command);
		return;
	}
	if (!strncmp(command, "key:", 4))
	{
		char* rest;
		key = static_cast<u32>(strtol(command + 4, &rest, 0)) & 0xFF;
		keyUntil = nowMs + (*rest == ':' ? atoi(rest + 1) : 120);
		printf("SCRIPT %s\n", command);
		return;
	}
	scriptRun(player, command);
}

// @Bogus
void Plat_InputFuzz(u8 dikState[256], u32 nowMs)
{
	static int parsed, on, god;
	static u32 startAt, warpEvery, nextWarp, nextLog;
	static u32 moveUntil, moveA, moveB;
	static u32 tapUntil, tapA, tapB, nextTap;
	static u32 sceneAt, nextSkip, nextPause, nextMenu, menuUntil, menuKey;
	static i16 maxHealth;

	// the test mode counts steps, so play only in the level and start again
	// with every level
	static const bool fixedStep = getenv("SPIDEY_FIXED_STEP") != 0;
	static u32 lastMs;
	if (fixedStep && !Interp_FixedStep())
		return;
	if (fixedStep && nowMs < lastMs)
		parsed = 0;
	lastMs = nowMs;

	if (!parsed)
	{
		parsed = 1;
		moveUntil = tapUntil = nextTap = sceneAt = nextSkip = nextMenu = menuUntil = nextLog = 0;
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

	CPlayer* guarded = G_MECHLIST_PLAYER;
	if (god && !on && guarded)
	{
		if (guarded->mHealth > maxHealth)
			maxHealth = guarded->mHealth;
		else if (guarded->mHealth > 0)
			guarded->mHealth = maxHealth;
	}
	scriptStep(dikState, nowMs);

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

	// scripted scene: esc is mapped to the skip button. In a scene that can
	// not be skipped it opens the pause menu, so give up after a few presses
	// and let the scene run.
	if (!player->field_1AC)
		sceneAt = nextSkip = nowMs;
	else
	{
		if (nowMs >= nextSkip)
		{
			nextSkip = nowMs + (nowMs - sceneAt < 5000 ? 1500 : 60000);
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
