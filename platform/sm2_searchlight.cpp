#include "sm2_searchlight.h"

#include <cstring>

#include "../src/baddy.h"
#include "../src/chopper.h"
#include "../src/message.h"
#include "../src/ps2funcs.h"
#include "../src/ps2lowsfx.h"
#include "../src/spidey.h"
#include "../src/trig.h"
#include "../src/utils.h"

// No level of Enter Electro has a searchlight (type 322) or a sniper (type
// 323). Their code is on the disc, but only this shot is ever used.

const i32 BULLET_DAMAGE = 15;

// @Ok
// 0x80040990: tells the enemies around a place that something happened there
static void alertBaddies(CVector* pos, u32 radius)
{
	for (CBaddy* baddy = G_BADDY_LIST; baddy;
			baddy = reinterpret_cast<CBaddy*>(baddy->mNextItem))
	{
		if (!(baddy->mCBodyFlags & 0x200) || Utils_CrapXZDist(*pos, baddy->mPos) >= radius)
			continue;
		i32 height = baddy->mPos.vy - pos->vy;
		if (height >= 400 << 12 || height <= -(400 << 12))
			continue;
		SMessageData data;
		memset(&data, 0, sizeof(data));
		data.mNumVects = 1;
		data.pVects[0] = reinterpret_cast<i32*>(pos);
		new CMessage(0, baddy, 10, &data);
	}
}

// @Ok
// 0x806800EC and 0x80680124
void Sm2_ShootFromNode(i32 node)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!player)
		return;
	CVector from;
	Trig_GetPosition(&from, node);
	i32 spread = Rnd(16);

	CVector perpA, perpB;
	memset(&perpA, 0, sizeof(perpA));
	memset(&perpB, 0, sizeof(perpB));
	Utils_CalcPerps(&player->field_C84, &perpA, &perpB);
	i32 angle = Rnd(0x1000) & 0xFFF;
	CVector to = player->mPos;
	to += perpA * ((spread * Sine(angle)) >> 12);
	to += perpB * ((spread * Cosine(angle)) >> 12);

	SFX_Play(0x8292, 0x2000, 0);
	CMachineGunBullet* bullet = new CMachineGunBullet(&from, &to);
	bullet->field_A4 = BULLET_DAMAGE;
	alertBaddies(&to, 0x800);
}
