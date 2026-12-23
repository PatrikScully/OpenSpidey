#include "jonah.h"
#include "my_patch.h"
#include "validate.h"
#include "panel.h"
#include "utils.h"
#include "ai.h"
#include "my_assert.h"
#include "scorpion.h"
#include "message.h"
#include "ps2lowsfx.h"
#include "ps2redbook.h"
#include "ps2funcs.h"
#include "ps2m3d.h"
#include "m3dutils.h"
#include "camera.h"
#include "spidey.h"
#include "bit.h"

// @Ok
// Nonzero when the Joel Jewett cheat is on. shell.cpp is the only writer and
// it is still in the exe, so ours has to be the same memory. Address
// 0x60D004, the same one shell.cpp already reads through gJoelJewtCheatCode,
// named JoelJewtCheatCode in the maintainer IDB.
#ifndef SPIDEY_STANDALONE
EXPORT i32 JoelJewtCheatCode;
#else
extern i32 JoelJewtCheatCode;
#endif
//#define G_JOEL_JEWT_CHEAT_CODE (JoelJewtCheatCode)
#define G_JOEL_JEWT_CHEAT_CODE (*reinterpret_cast<i32*>(0x0060D004))

// @Ok
EXPORT i32 gJonahSetup[2] = { 33686018, 258 };

// @Ok
// 0x552000. field_294 and field_298 of the run anims (guess: anim 10, AI
// plays the step sounds for it).
EXPORT i32 gJonahRunSetup[2] = { 0x0A0A0A0A, 0x0A };

// 0x54B1A8
static SStateFlags gJonahStateFlags[3] = { {{8, 1}}, {{6, 1}}, {{666, 1}} };


// @Ok
EXPORT SLight M3d_JonahLight =
{
  { { -2430, -2228, -2430 }, { 2509, -2896, 1447 }, { -648, -3711, -1607 } },
  0,
  { { 3200, 1040, 2048 }, { 2720, 1600, 1920 }, { 2400, 2560, 2048 } },
  0,
  { 1200, 1200, 960 }
};

// @Ok
// @Matching
INLINE u32 CJonah::WhatShouldScorpDo(void)
{
	i32 v = this->field_31C.bothFlags;
	if (v != 5)
	{
		return v != 8;
	}

	return 2;
}

// @Ok
// @Matching
void Jonah_WhatShouldScorpDo(const u32* stack, u32 *res)
{
	CJonah *pJonah = reinterpret_cast<CJonah*>(stack[0]);
	*res = pJonah->WhatShouldScorpDo();
}

// @Ok
// @Matching
INLINE void CJonah::ShouldPlead(void)
{
	this->field_218 |= 0xCu;
}

// @Ok
// @Matching
void Jonah_ShouldPlead(const u32 *stack, u32*)
{
	CJonah *pJonah = reinterpret_cast<CJonah*>(stack[0]);
	pJonah->ShouldPlead();
}

// @Ok
// @Matching
void Jonah_RelocatableModuleClear(void)
{
	CItem *pSearch = G_BADDY_LIST;

	while (pSearch)
	{
		CItem *pNext = pSearch->mNextItem;

		if (pSearch->mType == 316)
			delete pSearch;

		pSearch = pNext;
	}
}

// @Ok
// @Matching
void Jonah_RelocatableModuleInit(reloc_mod *pMod)
{
	pMod->mClearFunc = Jonah_RelocatableModuleClear;
	pMod->field_C[0] = Jonah_CreateJonah;
	pMod->field_C[1] = Jonah_WhatShouldScorpDo;
	pMod->field_C[2] = Jonah_ShouldPlead;
}

// @Ok
CJonah::CJonah(void)
{
	if (G_JOEL_JEWT_CHEAT_CODE)
	{
		this->InitItem("jjjj");
	}
	else
	{
		this->InitItem("jameson");
	}

	this->mFlags |= 0x480;
	this->mpLight = &M3d_JonahLight;
	this->mType = 316;

}

// @Ok
// @AlmostMatching: array assingment after vtable
CJonah::CJonah(i16* a2, i32 a3)
{
	i16 *v5 = this->SquirtAngles(reinterpret_cast<i16*>(this->SquirtPos(a2)));


	if (G_JOEL_JEWT_CHEAT_CODE)
	{
		this->InitItem("jjjj");
	}
	else
	{
		this->InitItem("jameson");
	}

	this->mFlags |= 0x480;

	this->mpLight = &M3d_JonahLight;
	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));

	this->field_1F4 = a3;
	this->mNode = a3;
	this->mType = 316;
	this->field_21E = 100;
	this->mRMinor = 100;

	this->field_230 = 0;
	this->field_216 = 32;
	this->mPushVal = 64;
	this->field_31C.bothFlags = 0;

	this->field_2A8 |= 0x2002001;
	this->mHealth = 120;

	this->field_294.Int = gJonahSetup[0];
	this->field_298.Int = gJonahSetup[1];

	this->mCBodyFlags &= 0xFFEF;
	this->ParseScript(reinterpret_cast<u16*>(v5));
	Panel_CreateHealthBar(this, 316);
}

// @Ok
// 0x444530. Without it a dead Jonah stays linked in BaddyList.
CJonah::~CJonah(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	Panel_DestroyHealthBar();
}

// @Ok
// @Matching
void Jonah_CreateJonah(const u32 *stack, u32 *result)
{
	i16* v2 = reinterpret_cast<i16*>(*stack);
	i32 v3 = static_cast<i32>(stack[1]);

	if (v3)
	{
		*result = reinterpret_cast<u32>(new CJonah(v2, v3));
	}
	else
	{
		*result = reinterpret_cast<u32>(new CJonah());
	}
}

// @Ok
// @Matching
INLINE void CJonah::GraspWaypoint(SLinkInfo* a2)
{
	this->field_2F8 = a2->field_8;
	this->field_1F4 = a2->field_0;
}

// @Ok
int CJonah::LinkedHidingPlaceStillExists(i32 a2)
{

	SLinkInfo infos[4];

	i32 v3 = this->field_1F4;
	this->field_364.pWhatever = 0;

	if (a2)
	{
		i32 LinksPointer = reinterpret_cast<i32>(Trig_GetLinkInfoList(this->field_1F4, infos, 4));

		if (!LinksPointer)
			return 0;

		for (i32 i = 0; i < LinksPointer; i++)
		{
			if (infos[i].field_8 == 2)
			{
				v3 = infos[i].field_0;
				i = LinksPointer + 1;
			}
		}
	}

	i32 v6 = reinterpret_cast<i32>(Trig_GetLinkInfoList(v3, infos, 4));
	if (!v6 || v6 <= 0)
		return 0;

	for (i32 i = 0; i<v6 ; i++)
	{
		if (infos[i].field_4 == 1 || infos[i].field_4 == 2)
		{
			CBody *BodyByNode = this->FindBodyByNode(infos[i].field_0, G_ENVIRONMENTAL_OBJECT_LIST);

			if (BodyByNode)
			{
				print_if_false(BodyByNode->mType == 401, "Hiding place is not a MANIPOB!");
				this->field_364 = Mem_MakeHandle(BodyByNode);
				return 1;
			}
		}

	}

	return 0;
}

// @Ok
int INLINE CJonah::StartRunningToNextRoom(void)
{
	if (this->field_370)
	{
		if ((this->field_218 & 0x200) || (this->field_330 >= 80 && !this->LinkedHidingPlaceStillExists(0)))
		{
			SLinkInfo linkInfo;
			linkInfo.field_8 = 4;
			linkInfo.field_0 = this->field_36C;
			this->GraspWaypoint(&linkInfo);

			this->field_31C.bothFlags = 7;
			this->dumbAssPad = 0;
			this->field_218 |= 0x102;

			return 1;
		}
	}

	return 0;
}

// @Ok
// @Matching
void CJonah::TakeHit(void)
{

	CBaddy* v3;
	switch (this->dumbAssPad)
	{
		case 0:
			v3 = this->FindScorp();
			if (v3)
			{
				new CAIProc_LookAt(
						this,
						v3,
						0,
						2,
						80,
						200);
			}
			this->dumbAssPad++;
			break;
		case 1:
			if (this->mAnimFinished)
			{
				this->field_318 = 0;
				if (!this->StartRunningToNextRoom())
				{
					this->field_31C.bothFlags = 1;
					this->dumbAssPad = 0;
				}
			}
			break;
		default:
			DoAssert(0, "Unknown substate!");
	}
}

// @Ok
// @Matching: the DoAssert part was the trickiest, had 2 deref twich
INLINE CBaddy* CJonah::FindScorp(void)
{
	if (!Mem_RecoverPointer(&this->field_35C))
	{
		for (CBaddy* cur = G_BADDY_LIST; cur; cur = reinterpret_cast<CBaddy*>(cur->mNextItem))
		{
			if (cur->mType == 310)
			{
				this->field_35C = Mem_MakeHandle(cur);
				return cur;
			}
		}

		return 0;
	}

	DoAssert(reinterpret_cast<CBaddy*>(this->field_35C.pWhatever)->mType == 310, "What the fuck? Scorp ptr isn't scorp.");
	return reinterpret_cast<CBaddy*>(this->field_35C.pWhatever);
}

// @Ok
u16 CJonah::DistToScorp(void)
{
	CBaddy* pScorp = this->FindScorp();
	if (!pScorp)
		return 0xFFFF;

	return Utils_CrapDist(pScorp->mPos, this->mPos);
}

// @Ok
// @Matching
// 0x444B20.
// Says one of range lines, not the same one twice.
void CJonah::PlayXA_NoRepeat(i32 group, i32 base, i32 range, i32* pLast)
{
	i32 line = Rnd(range) + base;
	if (line == *pLast && ++line >= base + range)
		line = base;
	*pLast = line;

	if (!this->field_328)
		Redbook_XAPlayPos(group, line, &this->mPos, 0);
}

// @NotOk
// 0x444590. Behaviour follows the original.
// Sends Scorpion to the wall that is linked to Jonah's node.
// 79 mnemonic diffs left.
void CJonah::TellScorpToSmashWall(void)
{
	SLinkInfo links[4];

	i32 num = reinterpret_cast<i32>(Trig_GetLinkInfoList(this->field_1F4, links, 4));
	if (!num)
	{
		print_if_false(0, "No linked nodes to TO_NEXT_ROOM IDSCRIPTPOINT...");
		return;
	}

	i32 i;
	for (i = 0; i < num; i++)
	{
		if (links[i].field_8 == 5)
			break;
	}

	if (i >= num)
	{
		print_if_false(0, "Can't find ID_BREAK_WALL IDSCRIPTPOINT attached to TO_NEXT_ROOM IDSCRIPTPOINT");
		return;
	}

	CBaddy* pScorp = this->FindScorp();
	if (pScorp)
	{
		SMessageData data;
		data.mNumParams = 1;
		data.mNumVects = 0;
		data.mParams[0] = links[i].field_0;
		new CMessage(this, pScorp, 8, &data);
	}
}

// @NotOk
// 0x444B70. Behaviour follows the original.
// 57 mnemonic diffs left.
i32 CJonah::GetNextWaypointPlease(void)
{
	SLinkInfo links[4];

	i32 num = reinterpret_cast<i32>(Trig_GetLinkInfoList(this->field_1F4, links, 4));
	if (!num)
		return 0;

	i32 i;
	i32 count = 0;

	// running: only take the run links
	if (this->field_218 & 1)
	{
		for (i = 0; i < num; i++)
		{
			if (links[i].field_8 == 4)
				count++;
		}

		if (!count)
			return 0;

		i32 pick = Rnd(count);
		for (i = 0; i < num; i++)
		{
			if (links[i].field_8 == 4 && !pick--)
			{
				this->GraspWaypoint(&links[i]);
				return 1;
			}
		}

		return 0;
	}

	if (num == 1)
	{
		this->GraspWaypoint(&links[0]);
		return 1;
	}

	for (i = 0; i < num; i++)
	{
		if (links[i].field_8 != 4 && (links[i].field_4 == 1000 || links[i].field_4 == 1002) && links[i].field_8 != 5)
			count++;
	}

	i32 pick = Rnd(count);
	for (i = 0; i < num; i++)
	{
		if (links[i].field_8 != 4 && (links[i].field_4 == 1000 || links[i].field_4 == 1002) && links[i].field_8 != 5 && !pick--)
		{
			this->GraspWaypoint(&links[i]);
			return 1;
		}
	}

	print_if_false(0, "How'd we get here?\n");
	return 0;
}

// @NotOk
// 0x444840. Behaviour follows the original.
// What to do at the waypoint Jonah just reached. 1 if it took over.
// 140 mnemonic diffs left.
i32 CJonah::DoArrivalActionPlease(void)
{
	switch (this->field_2F8)
	{
		case 1:
			if (this->LinkedHidingPlaceStillExists(1) && this->field_298.Bytes[1] != 1)
			{
				this->field_218 |= 0x80;
				this->RunAnim(0xB, 0, -1);
				this->field_294.Int = gJonahSetup[0];
				this->field_298.Int = gJonahSetup[1];
				this->dumbAssPad = 5;
				return 1;
			}
			break;
		case 2:
		{
			SLinkInfo links[4];

			i32 num = reinterpret_cast<i32>(Trig_GetLinkInfoList(this->field_1F4, links, 4));
			i32 i;
			for (i = 0; i < num; i++)
			{
				if (links[i].field_8 == 4)
					break;
			}

			if (i < num)
			{
				this->field_370 = 1;
				this->field_36C = links[i].field_0;
			}
			else
			{
				print_if_false(0, "No path to next room in hiding place!");
			}

			this->Neutralize();

			i32 hiding = this->LinkedHidingPlaceStillExists(0);
			if (!(this->field_218 & 0x200) && hiding)
			{
				this->field_218 &= ~0x20;
				this->field_31C.bothFlags = 5;
				this->dumbAssPad = 0;
				return 1;
			}

			if (this->field_218 & 0x220)
			{
				if (!this->field_370)
					print_if_false(0, "Missing next room node!");

				this->field_218 = (this->field_218 & ~0x20) | 2;
				if (this->StartRunningToNextRoom())
					return 1;
			}

			this->field_218 |= 0x20;
			this->RunAnim(0x14, 0, -1);
			this->dumbAssPad = 5;
			return 1;
		}
		case 6:
			this->field_218 &= ~0x80;
			this->TellScorpToSmashWall();
			this->field_218 = (this->field_218 & ~0x222) | 0x400;
			SFX_PlayPos(0x80B5, &this->mPos, 0);
			this->field_218 |= 0x2000;
			this->field_330 = 0;
			return 0;
		case 3:
			if (!(this->field_218 & 8))
				return 0;
		case 4:
			this->field_218 &= ~0x80;
			if (this->field_298.Bytes[1])
			{
				this->RunAnim(9, 0, -1);
				this->field_294.Int = gJonahRunSetup[0];
				this->field_298.Int = gJonahRunSetup[1];
				this->dumbAssPad = 5;
				return 1;
			}
			break;
	}

	return 0;
}

// @NotOk
// 0x445330. Behaviour follows the original.
// 242 mnemonic diffs left.
void CJonah::FollowWaypoints(void)
{
	SMoveToInfo info;
	info.field_0.vx = 0;
	info.field_0.vy = 0;
	info.field_0.vz = 0;

	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();

			if (this->field_298.Bytes[1] && !(this->field_218 & 0x80))
			{
				this->field_218 &= ~0x40;
				this->RunAnim(9, 0, -1);
				this->dumbAssPad = 10;
				return;
			}

			if (this->field_31C.bothFlags != 7 && (this->field_218 & 2))
			{
				this->field_218 &= ~0x80;
				this->field_31C.bothFlags = 7;
				this->dumbAssPad = 0;
				return;
			}

			this->field_218 &= ~1;
			this->field_310 = 0;

			if (this->field_1F0)
			{
				this->field_2A8 &= ~0x10000000;
				info.field_0 = this->field_1A8[this->field_1F0];
			}
			else
			{
				this->field_2A8 |= 0x10000000;
				Trig_GetPosition(&info.field_0, this->field_1F4);
			}

			if (!(this->field_218 & 0x2000))
			{
				CBaddy* pScorp = this->FindScorp();
				if (pScorp && Utils_CheckObjectCollision(&this->mPos, &info.field_0, pScorp, this) == pScorp)
				{
					this->field_31C.bothFlags = 4;
					this->dumbAssPad = 0;
					return;
				}
			}

			if (this->field_298.Bytes[1] == 1)
			{
				info.field_C = 80;
				info.field_10 = 100;
				info.field_14 = 568;
			}
			else
			{
				info.field_C = 160;
				info.field_10 = 140;
				info.field_14 = 910;
			}

			this->CycleAnim(this->field_294.Bytes[1], 1);
			new CAIProc_MoveTo(this, &info, 1);
			this->dumbAssPad++;
			break;
		case 1:
			if (!(this->field_288 & 1))
			{
				if (!(this->field_218 & 0x2000))
				{
					// the original checks towards (0,0,0) here, info is not set
					CBaddy* pScorp = this->FindScorp();
					if (pScorp && Utils_CheckObjectCollision(&this->mPos, &info.field_0, pScorp, this) == pScorp)
					{
						this->Neutralize();
						this->field_31C.bothFlags = 4;
						this->dumbAssPad = 0;
					}
				}
				break;
			}

			this->field_288 &= ~1;
			this->field_218 &= ~0x2000;
			this->dumbAssPad = 2;

			if (!this->field_1F0)
			{
				if (G_MECHLIST_PLAYER->mHealth <= 0)
				{
					this->field_31C.bothFlags = 4;
					this->dumbAssPad = 0;
					return;
				}

				this->RunCurrentScript();
				if (this->DoArrivalActionPlease())
					return;
			}
		case 2:
			if (this->field_1F0)
			{
				this->dumbAssPad = 0;
				this->field_1F0--;
			}
			else if (this->GetNextWaypointPlease())
			{
				this->dumbAssPad = 0;
			}
			else
			{
				this->CycleAnim(this->field_298.Bytes[0], 1);
				this->field_31C.bothFlags = 2;
				this->dumbAssPad = 0;
			}
			break;
		case 5:
			if (this->mAnimFinished)
				this->dumbAssPad = 2;
			break;
		case 10:
			if (this->mAnimFinished)
			{
				this->field_294.Int = gJonahRunSetup[0];
				this->field_298.Int = gJonahRunSetup[1];
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @Bogus
// Inlined in the original (PleadForYourLife), Mac has it on its own.
// Lines 7 to 10 when field_218 has 0x100, else lines 4 to 6.
INLINE void CJonah::PleadOrBargain(void)
{
	if (this->field_218 & 0x100)
	{
		if (G_VBLANKS - this->field_378 > 300)
		{
#ifdef SPIDEY_STANDALONE
			// the original keeps the last line in field_378, which is the
			// time, so it can repeat lines
			this->PlayXA_NoRepeat(14, 7, 4, &this->field_37C);
#else
			i32 line = Rnd(4) + 7;
			if (line == this->field_378 && ++line >= 11)
				line = 7;
			this->field_378 = line;
			if (!this->field_328)
				Redbook_XAPlayPos(14, line, &this->mPos, 0);
#endif
			this->field_378 = G_VBLANKS;
		}

		this->RunAnim(5, 0, -1);
	}
	else
	{
		if (G_VBLANKS - this->field_378 > 300)
		{
			this->PlayXA_NoRepeat(14, 4, 3, &this->field_37C);
			this->field_378 = G_VBLANKS;
		}

		this->RunAnim(0x19, 0, -1);
	}
}

// @NotOk
// 0x444CF0. Behaviour follows the original.
// 143 mnemonic diffs left.
void CJonah::PleadForYourLife(void)
{
	CBaddy* pScorp = this->FindScorp();
	if (pScorp)
	{
		u32 arg = reinterpret_cast<u32>(pScorp);
		u32 target;
		Reloc_CallUserFunction("scorpion", 1, &arg, &target);

		// Scorpion went for someone else
		if (reinterpret_cast<u32>(this) != target)
		{
			this->field_31C.bothFlags = 1;
			this->dumbAssPad = 0;
			return;
		}
	}

	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();

			if (pScorp)
				new CAIProc_LookAt(this, pScorp, 0, 0, 100, 10);

			if (!this->field_298.Bytes[1])
			{
				this->RunAnim(0xB, 0, -1);
				this->dumbAssPad = 5;
				break;
			}

			switch (this->mAnim)
			{
				case 2:
					this->RunAnim(3, 0, -1);
					this->dumbAssPad = 5;
					break;
				case 6:
					this->RunAnim(6, this->mFrame, -1);
					this->dumbAssPad++;
					break;
				case 8:
					this->RunAnim(4, 0, -1);
					this->dumbAssPad = 6;
					break;
				default:
					this->PleadOrBargain();
					this->dumbAssPad++;
					break;
			}
			break;
		case 1:
			if (this->mAnimFinished)
			{
				CBaddy* pOther = this->FindScorp();
				if (!this->field_328 && pOther && static_cast<CScorpion*>(pOther)->IsGoingForJonah())
					this->PleadOrBargain();
				else
					this->RunAnim(6, 0, -1);
			}

			this->field_1F8 -= this->field_80;
			if (this->field_1F8 <= 0 && this->mAnim == 6)
			{
				this->field_294.Int = gJonahSetup[0];
				this->field_298.Int = gJonahSetup[1];
				this->RunAnim(7, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 2:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 1;
				this->dumbAssPad = 0;
			}
			break;
		case 5:
			if (this->mAnimFinished)
			{
				this->field_294.Int = gJonahSetup[0];
				this->field_298.Int = gJonahSetup[1];
				this->RunAnim(4, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 6:
			if (this->mAnimFinished)
			{
				this->PleadOrBargain();
				this->dumbAssPad = 1;
			}
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @Ok
// @Matching
// 0x445950.
void CJonah::DieJonah(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
			this->mRMinor = 0;
			this->dumbAssPad = 1;
		case 1:
			if (this->mAnimFinished)
			{
				this->RunAnim(0xF, 0, -1);
				this->field_1F8 = 0;
				this->dumbAssPad++;
				G_MECHLIST_PLAYER->SetIgnoreInputTimer(0x8000);

				CCamera* pCamera = G_CAMERA_LIST;
				if (pCamera)
				{
					pCamera->SetMode(static_cast<ECameraMode>(3));
					pCamera->field_100 = 1;
					pCamera->mTripod = this;
					pCamera->field_140 = 1;
					pCamera->field_13C = this;
					pCamera->SetCamXOffset(0, 0);
					pCamera->SetCamYOffset(0, 0);
					pCamera->SetCamZOffset(0, 0);
					pCamera->SetCamXZDistance(0x4B, 0);
					pCamera->SetCamYDistance(-300, 0);
				}
			}
			break;
		case 2:
			if (G_CAMERA_LIST)
			{
				G_CAMERA_LIST->SetCamAngle(
						static_cast<i16>(G_CAMERA_LIST->field_236 + (this->field_80 << 5)), 16);
			}

			this->field_1F8 += this->field_80;
			if (this->field_1F8 >= 180)
				gLevelStatus = 2;
			break;
		default:
			print_if_false(0, "Unknown substate!");
			break;
	}
}

// @Bogus
// Inlined in the original (FretPussFace), Mac has it on its own.
INLINE void CJonah::TellScorpToGetOutOfMyPath(CBaddy* pScorp)
{
	CVector node;
	node.vx = 0;
	node.vy = 0;
	node.vz = 0;

	SMessageData data;
	data.mNumParams = 0;
	data.mNumVects = 2;
	data.pVects[0] = reinterpret_cast<i32*>(&this->mPos);
	Trig_GetPosition(&node, this->field_1F4);
	data.pVects[1] = reinterpret_cast<i32*>(&node);

	new CMessage(this, pScorp, 9, &data);
}

// @NotOk
// 0x445B80. Behaviour follows the original.
// Scorpion is in the way.
// 230 mnemonic diffs left.
void CJonah::FretPussFace(void)
{
	CBaddy* pScorp = this->FindScorp();

	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();

			if (pScorp)
			{
				new CAIProc_LookAt(this, pScorp, 0, 0, 100, 10);
				this->TellScorpToGetOutOfMyPath(pScorp);
			}

			if (!this->field_32C)
			{
				SFX_PlayPos(0x80B1, &this->mPos, 0);
				this->field_32C = 120;
			}

			this->field_218 &= ~0x1000;
		case 1:
			switch (this->field_298.Bytes[1])
			{
				case 0:
					this->RunAnim(0x13, 0, -1);
					this->dumbAssPad = 5;
					break;
				case 1:
					this->RunAnim(9, 0, -1);
					this->dumbAssPad = 7;
					break;
				default:
					print_if_false(0, "unspecified anim mode in fret state");
					break;
			}
			break;
		case 2:
		{
			this->field_1F8++;

			// look for a spot to step aside to
			if (!(this->field_218 & 0x1000))
			{
				CVector target = this->mPos;
				i32 angle = Rnd(4096) & 0xFFF;
				CVector hit;
				hit.vx = 0;
				hit.vy = 0;
				hit.vz = 0;

				target.vx += 400 * G_RCOSSIN_TBL[angle].cos;
				target.vz += 400 * G_RCOSSIN_TBL[angle].sin;

				i32 result = this->PathCheck(&this->mPos, &target, &hit, 55);
				if (!result)
				{
					this->field_34C = target;
					this->field_218 |= 0x1000;
				}
				else if (result == 2 && Utils_Dist(this->mPos, hit) > 100)
				{
					this->field_34C = hit;
					this->field_218 |= 0x1000;
				}
			}

			if (this->field_1F8 <= 10)
				break;

			CVector node;
			node.vx = 0;
			node.vy = 0;
			node.vz = 0;
			this->field_1F8 = 0;
			Trig_GetPosition(&node, this->field_1F4);

			if (!(this->field_218 & 0x2000))
			{
				CBaddy* pOther = this->FindScorp();
				if (pOther && Utils_CheckObjectCollision(&this->mPos, &node, pOther, this) == pOther)
				{
					// still in the way
					if (pScorp)
						this->TellScorpToGetOutOfMyPath(pScorp);

					if ((this->field_218 & 0x1000)
							&& this->AddPointToPath(&this->mPos, 0)
							&& this->AddPointToPath(&this->field_34C, 0))
					{
						this->field_31C.bothFlags = 1;
						this->dumbAssPad = 0;
					}
					break;
				}
			}

			this->RunAnim(0x14, this->mFrame, -1);
			this->dumbAssPad = 10;
			break;
		}
		case 5:
			if (this->mAnimFinished)
			{
				this->CycleAnim(20, 1);
				this->dumbAssPad = 2;
			}
			break;
		case 7:
			if (this->mAnimFinished)
			{
				this->field_294.Int = gJonahRunSetup[0];
				this->field_298.Int = gJonahRunSetup[1];
				this->dumbAssPad = 1;
			}
			break;
		case 10:
			if (this->mAnimFinished)
			{
				this->RunAnim(0x15, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 11:
			if (this->mAnimFinished)
			{
				this->field_31C.bothFlags = 1;
				this->dumbAssPad = 0;
			}
			break;
	}
}

// @NotOk
// 0x446130. Behaviour follows the original.
// Waits behind the hiding place until Spidey picks it up.
// 1 mnemonic diffs left.
void CJonah::HideLikeThePussyYouAre(void)
{
	i32 hiding = this->LinkedHidingPlaceStillExists(0);

	switch (this->dumbAssPad)
	{
		case 0:
			this->Neutralize();
			this->field_1F8 = 0;
			this->field_218 &= ~0x1C;

			if (!this->field_298.Bytes[1])
			{
				this->RunAnim(0xB, 0, -1);
				this->dumbAssPad = 5;
				break;
			}

			this->dumbAssPad++;
		case 1:
			this->CycleAnim(8, 1);
			this->dumbAssPad++;
			break;
		case 2:
			if (hiding && !(this->field_218 & 0x200)
					&& (!Mem_RecoverPointer(&this->field_364)
						|| this->field_364.pWhatever != G_MECHLIST_PLAYER->mHeldObject))
				return;

			if (this->field_218 & 0x200)
				this->field_218 = (this->field_218 & ~4) | 1;
			else
				this->field_218 &= ~1;

			if (!(this->field_218 & 4))
			{
				CBaddy* pScorp = this->FindScorp();
				if (!pScorp || static_cast<i32>(Utils_CrapDist(pScorp->mPos, this->mPos)) >= 500)
				{
					if (this->GetNextWaypointPlease())
					{
						this->field_31C.bothFlags = 1;
						this->dumbAssPad = 0;
					}
					else
					{
						this->dumbAssPad++;
					}
					break;
				}
			}

			this->GetNextWaypointPlease();
			this->field_1F8 = 100;
			this->field_31C.bothFlags = 3;
			this->dumbAssPad = 0;
			break;
		case 3:
			break;
		case 5:
			if (this->mAnimFinished)
			{
				this->field_294.Int = gJonahSetup[0];
				this->field_298.Int = gJonahSetup[1];
				this->dumbAssPad = 1;
			}
			break;
		default:
			print_if_false(0, "Unknown substate.");
			break;
	}
}

// @Ok
// @Matching
// 0x446340.
void CJonah::InitState(void)
{
	switch (this->dumbAssPad)
	{
		case 0:
		{
			i32 ground = Utils_GetGroundHeight(&this->mPos, 300, 300, 0);
			if (ground != -1)
			{
				this->mPos.vy = ground - (this->field_21E << 12);
				this->field_29C = this->mPos.vy;
				this->field_2A0 = ground;
				this->dumbAssPad++;
				this->field_328 = 700;
				this->CycleAnim(6, 1);
				this->field_1F8 = 550;
				this->field_218 |= 0x40;
			}
			break;
		}
		case 1:
			this->RunTimer(&this->field_1F8);
			if (this->mInputFlags & 1)
			{
				this->mInputFlags &= ~1;
				this->RunAnim(0x19, 0, -1);
				this->dumbAssPad++;
			}
			break;
		case 2:
			this->RunTimer(&this->field_1F8);
			if (this->mAnimFinished)
				this->CycleAnim(6, 1);

			if (!this->field_1F8)
			{
				this->field_1F8 = 120;
				this->field_31C.bothFlags = 3;
				this->dumbAssPad = 0;
			}
			break;
		default:
			print_if_false(0, "Unknown sub-state!");
			break;
	}
}

// @Bogus
// One step of the offset towards the target, used by GoAroundScorp.
static INLINE i32 Jonah_Ease(i32 cur, i32 target)
{
	return cur + (((((target - cur) >> 6) * 800) >> 6) & ~0x3F);
}

// @NotOk
// 0x446770. Behaviour follows the original.
// Slides Jonah around Scorpion. field_334 and field_338 are the offset from
// the real path, AI takes it off again before the physics.
// 144 mnemonic diffs left.
void CJonah::GoAroundScorp(CBody* pScorp)
{
	i32 dx = this->mPos.vx - pScorp->mPos.vx;
	i32 dz = this->mPos.vz - pScorp->mPos.vz;

	if (my_abs(dx) < 0x64000 && my_abs(dz) < 0x64000)
	{
		CVector push;
		push.vx = dx >> 12;
		push.vy = 0;
		push.vz = dz >> 12;
		VectorNormal(reinterpret_cast<VECTOR*>(&push), reinterpret_cast<VECTOR*>(&push));
		push *= 100;

		this->field_33C = push.vx + this->mPos.vx;
		this->field_340 = Jonah_Ease(this->field_334 + this->mPos.vx, this->field_33C);
		this->field_334 = this->field_340 - this->mPos.vx;
		this->mPos.vx = this->field_340;

		this->field_344 = push.vz + this->mPos.vz;
		this->field_348 = Jonah_Ease(this->field_338 + this->mPos.vz, this->field_344);
		this->field_338 = this->field_348 - this->mPos.vz;
		this->mPos.vz = this->field_348;
		return;
	}

	// far away, ease the offset back to zero
	if (this->field_334)
	{
		this->field_33C = this->mPos.vx;
		this->field_340 = Jonah_Ease(this->mPos.vx + this->field_334, this->field_33C);
		this->field_334 = this->field_340 - this->mPos.vx;

		i32 left = this->field_334;
		if (my_abs(left) < 0x2000)
		{
			this->field_334 = 0;
		}
		else
		{
			this->field_334 = this->field_340 - this->mPos.vx;
			this->mPos.vx = this->field_340;
		}
	}

	if (this->field_338)
	{
		this->field_344 = this->mPos.vz;
		this->field_348 = Jonah_Ease(this->mPos.vz + this->field_338, this->field_344);
		this->field_338 = this->field_348 - this->mPos.vz;

		i32 left = this->field_338;
		if (my_abs(left) < 0x2000)
		{
			this->field_338 = 0;
		}
		else
		{
			this->field_338 = this->field_348 - this->mPos.vz;
			this->mPos.vz = this->field_348;
		}
	}
}

// @NotOk
// 0x446980. Behaviour follows the original.
// 15 mnemonic diffs left.
void CJonah::DoMGSShadow(void)
{
	CVector points[4];
	SHook h;

	h.Part.vx = 0;
	h.Part.vy = 0;
	h.Part.vz = 0;

	h.Offset = 3;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&points[0]), this, &h);
	h.Offset = 6;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&points[1]), this, &h);
	h.Offset = 10;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&points[2]), this, &h);
	h.Offset = 15;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&points[3]), this, &h);

	CVector plane(0, this->field_21E << 12, 0);
	points[0] -= this->mPos;
	points[1] -= this->mPos;
	points[2] -= this->mPos;
	points[3] -= this->mPos;

	MATRIX localMtx;
	M3dMaths_TransposeMatrix1(&this->mTransform, &localMtx);
	gte_SetRotMatrix(&localMtx);

	i32 maxX = 0x20, maxZ = 0x40, minX = -0x20, minZ = -0x40;
	i32 i;

	for (i = 0; i < 4; i++)
	{
		points[i] >>= 12;
		gte_ldlvl(reinterpret_cast<VECTOR*>(&points[i]));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&points[i]));

		if (points[i].vx > maxX) maxX = points[i].vx;
		else if (points[i].vx < minX) minX = points[i].vx;

		if (points[i].vz > maxZ) maxZ = points[i].vz;
		else if (points[i].vz < minZ) minZ = points[i].vz;
	}

	// rotated like the original does, the result is not used
	plane >>= 12;
	gte_ldlvl(reinterpret_cast<VECTOR*>(&plane));
	gte_rtir();
	gte_stlvnl(reinterpret_cast<VECTOR*>(&plane));

	points[0].vx = minX; points[0].vy = 0; points[0].vz = maxZ;
	points[1].vx = minX; points[1].vy = 0; points[1].vz = minZ;
	points[2].vx = maxX; points[2].vy = 0; points[2].vz = maxZ;
	points[3].vx = maxX; points[3].vy = 0; points[3].vz = minZ;

	print_if_false(1, "Bad register index");
	i32 ground = this->realRegisterArr[0] << 12;

	gte_SetRotMatrix(&this->mTransform);
	for (i = 0; i < 4; i++)
	{
		gte_ldlvl(reinterpret_cast<VECTOR*>(&points[i]));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&points[i]));
		points[i] <<= 12;
		points[i].vx += this->mPos.vx;
		points[i].vy = ground;
		points[i].vz += this->mPos.vz;
	}

	if (!this->field_374)
	{
		this->field_374 = new CQuadBit();
		this->field_374->SetTexture(0, 0);
		this->field_374->mFrigDeltaZ = 0x20;
	}

	this->field_374->SetTransparency(0x40);
	this->field_374->SetSubtractiveTransparency();
	this->field_374->SetCorners(points[0], points[1], points[2], points[3]);
}

// @NotOk
// 0x4446E0. Behaviour follows the original.
// 90 mnemonic diffs left.
i32 CJonah::Hit(SHitInfo* pHit)
{
	i32 oldHealth = this->mHealth;
	if (oldHealth < 0)
		return 0;

	this->field_218 &= ~0x80;
	this->field_318 = (pHit->field_0 & 2) ? pHit->field_4 : 0;
	if (this->field_318 == 6)
		return 0;

	if (!(pHit->field_0 & 4) || (this->mHealth -= pHit->field_8, this->mHealth > 0))
		SFX_PlayPos((Rnd(2) + 179) | 0x8000, &this->mPos, 0);

	if (this->mHealth > 0)
	{
		if (!(this->field_218 & 0x400))
			this->field_330 += oldHealth - this->mHealth;

		this->Neutralize();

		if (this->field_31C.bothFlags == 3)
			this->RunAnim(0x11, 0, -1);
		else
			this->RunAnim(this->field_298.Bytes[1] != 1 ? 18 : 16, 0, -1);

		this->field_31C.bothFlags = 6;
		this->dumbAssPad = 0;
		return 0;
	}

	SFX_PlayPos(0x80B2, &this->mPos, 0);
	this->Neutralize();

	if (this->field_31C.bothFlags == 3)
		this->RunAnim(0xD, 0, -1);
	else
		this->RunAnim(this->field_298.Bytes[1] != 1 ? 14 : 12, 0, -1);

	this->field_31C.bothFlags = 8;
	this->dumbAssPad = 0;
	return 0;
}

// @NotOk
// 0x446470. Behaviour follows the original.
// 175 mnemonic diffs left.
void CJonah::AI(void)
{
	CBaddy* pScorp = this->FindScorp();

	this->RunTimer(&this->field_328);
	this->RunTimer(&this->field_32C);

	if (this->field_31C.bothFlags == 5)
		this->field_218 |= 0x800;
	else
		this->field_218 &= ~0x800;

	// take off what GoAroundScorp added
	this->mPos.vx -= this->field_334;
	this->mPos.vz -= this->field_338;

	if (!(this->CheckStateFlags(gJonahStateFlags, 3) & 2))
		this->DoPhysics(0);

	M3d_BuildTransform(this);

	CMessage* pMessage = this->pMessage;
	if (pMessage)
	{
		for (; pMessage; pMessage = pMessage->mNext)
		{
			if (!(this->field_31C.bothFlags == 8 && pMessage->field_14 < 11) && pMessage->field_14 == 8)
			{
				// Scorpion is coming for us
				if (this->field_31C.bothFlags != 6
						&& (!pScorp || !static_cast<CScorpion*>(pScorp)->field_BDC))
					continue;

				if (!(this->field_218 & 0x400))
					this->field_218 |= 0x202;
			}

			pMessage->field_10 |= 1;
		}

		this->CleanUpMessages(0, 0);
	}

	if (this->mAIProcList)
	{
		this->mAIProcList->Execute();
		this->CleanUpAIProcList(0);
	}

	// steps
	if (this->mAnim == 10 && (this->mFrame == 4 || this->mFrame == 14))
	{
		i32 sound = Rnd(4) + 173;
		if (sound == this->field_358 && ++sound == 177)
			sound = 173;
		this->field_358 = sound;
		SFX_PlayPos(sound | 0x8000, &this->mPos, 0);
	}

	switch (this->field_31C.bothFlags)
	{
		case 0:
			if (G_MECHLIST_PLAYER->field_1AC)
			{
				this->InitState();
				this->SetHeight(0, 100, 600);
			}
			else
			{
				this->field_1F8 = 120;
				this->field_31C.bothFlags = 3;
				this->dumbAssPad = 0;
			}
			break;
		case 1:
		case 7:
			this->FollowWaypoints();
			this->SetHeight(0, 100, 600);
			break;
		case 2:
			switch (this->dumbAssPad)
			{
				case 0:
					this->Neutralize();
					this->CycleAnim(this->field_298.Bytes[0], 1);
					this->dumbAssPad++;
					break;
				case 1:
					break;
				default:
					print_if_false(0, "Unknown substate.");
					break;
			}
			break;
		case 3:
			this->PleadForYourLife();
			break;
		case 4:
			this->FretPussFace();
			break;
		case 5:
			this->HideLikeThePussyYouAre();
			break;
		case 6:
			this->TakeHit();
			break;
		case 8:
			this->DieJonah();
			break;
		default:
			print_if_false(0, "Unknown state!");
			break;
	}

	if (pScorp)
		this->GoAroundScorp(pScorp);

	this->DoMGSShadow();
}

void validate_CJonah(void){
	VALIDATE_SIZE(CJonah, 0x380);

	VALIDATE(CJonah, dumbAssPad, 0x320);
	VALIDATE(CJonah, field_328, 0x328);
	VALIDATE(CJonah, field_330, 0x330);
	VALIDATE(CJonah, field_334, 0x334);
	VALIDATE(CJonah, field_34C, 0x34C);
	VALIDATE(CJonah, field_358, 0x358);

	VALIDATE(CJonah, field_35C, 0x35C);
	VALIDATE(CJonah, field_364, 0x364);

	VALIDATE(CJonah, field_36C, 0x36C);
	VALIDATE(CJonah, field_370, 0x370);
	VALIDATE(CJonah, field_374, 0x374);
	VALIDATE(CJonah, field_37C, 0x37C);
}

// @Bogus
// What stays in the exe here.
// Both constructors. A Jonah built by our code runs all of our AI and Hit,
// which are not tested in the hooked dll yet. Jonah_CreateJonah and
// Jonah_RelocatableModuleInit go with them.
// TakeHit and LinkedHidingPlaceStillExists, because they walk the trig links
// through Trig_GetLinkInfoList, which bounds-checks against NumNodes
// (0x6B4670, trig.h). Nothing in our dll writes NumNodes, so our copy is
// always 0 and the walk always comes back empty. Same for the other Jonah
// functions that walk links.
void patch_jonah(void)
{
	PATCH_PUSH_RET(0x00444250, Jonah_RelocatableModuleClear);
	PATCH_PUSH_RET(0x00444390, Jonah_WhatShouldScorpDo);
	PATCH_PUSH_RET(0x004443C0, Jonah_ShouldPlead);
}
