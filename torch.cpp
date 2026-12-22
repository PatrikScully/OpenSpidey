#include "torch.h"
#include "my_patch.h"
#include "export.h"
#include "validate.h"
#include "trig.h"
#include "mem.h"
#include "m3dutils.h"
#include "m3dcolij.h"
#include "ps2m3d.h"
#include "ps2funcs.h"
#include "ps2redbook.h"
#include "utils.h"

// guess: the torch pose table, 16 joint records of 6 i16. Only CTorch::AI
// pushes this address. ApplyPose resolves it in place, so it has to be the
// exe's object.
static i16 * const gTorchPose = reinterpret_cast<i16*>(0x00557F20);

EXPORT SLight M3d_TorchLight =
{
  { { -2430, -2228, -2430 }, { 2509, -2896, 1447 }, { -648, -3711, -1607 } },
  0,
  { { 3200, 1040, 2048 }, { 2720, 1600, 1920 }, { 2400, 2560, 2048 } },
  0,
  { 1200, 1200, 960 }
};


// @Ok
// @Matching
void Torch_RelocatableModuleClear(void)
{
	CItem *pSearch = G_BADDY_LIST;

	while (pSearch)
	{
		CItem *pNext = pSearch->mNextItem;

		if (pSearch->mType == 328)
			delete pSearch;

		pSearch = pNext;
	}
}

// @Ok
// @Matching
void Torch_RelocatableModuleInit(reloc_mod *pMod)
{
	pMod->mClearFunc = Torch_RelocatableModuleClear;
	pMod->field_C[0] = Torch_CreateTorch;
}

// @Ok
INLINE i32* CTorch::GetNewCommandBlock(u32 a1)
{
	i32* res = static_cast<i32*>(DCMem_New(4 * a1, 0, 1, 0, 1));
	res[a1 - 1] = 0;

	if (!this->field_350)
	{
		this->field_350 = res;
	}
	else
	{
		i32* it = this->field_350;
		while (1)
		{
			if (!it[it[1] - 1])
				break;

			it = reinterpret_cast<i32*>(it[it[1] - 1]);
		}

		it[it[1] - 1] = reinterpret_cast<i32>(res);
	}

	return res;
}

// @Ok
// @Matching
CTorch::~CTorch(void)
{
	this->DeleteFrom(reinterpret_cast<CBody**>(&G_BADDY_LIST));
	delete this->gTorchQuadBit;
	this->KillAllCommandBlocks();
}

// @Ok
// Verified field by field against 0x4DC4F0: field_21E=100 (i16 store),
// field_330/334=2, RunAnim(4,0,-1), mFlags|=0x480, mpLight before
// AttachTo, mType=328 (0x148) then field_31C.bothFlags=1, mNode=a3,
// mRMinor=0, field_34C=SquirtAngles result, Die(0) guarded by
// G_SUBMARINER_DIE_RELATED (shared global at 0x60CFC4) and level id != 2051
// (0x803). All offsets and order match the original exactly.
CTorch::CTorch(i16* a2, i32 a3)
{
	this->InitItem("torch");
	i16 *v5 = this->SquirtAngles(reinterpret_cast<i16*>(this->SquirtPos(a2)));

	this->field_21E = 100;
	this->field_330 = 2;
	this->field_334 = 2;

	this->RunAnim(4, 0, -1);
	this->mFlags |= 0x480;

	this->mpLight = &M3d_TorchLight;

	this->AttachTo(reinterpret_cast<CBody**>(&G_BADDY_LIST));

	this->mType = 328;
	this->field_31C.bothFlags = 1;

	this->mNode = a3;
	this->mRMinor = 0;
	this->field_34C = reinterpret_cast<i32>(v5);

	if (G_SUBMARINER_DIE_RELATED && Trig_GetLevelID() != 2051)
		this->Die(0);
}

// @Ok
void Torch_CreateTorch(const u32 *stack, u32 *result)
{
	i16* v2 = reinterpret_cast<i16*>(*stack);
	i32 v3 = static_cast<i32>(stack[1]);

	*result = reinterpret_cast<u32>(new CTorch(v2, v3));
}

// @Ok
void CTorch::Shouldnt_DoPhysics_Be_Virtual(void)
{
	this->DoPhysics();
}

// @Ok
void CTorch::DoPhysics(void)
{
	this->mAcc.vy = this->field_32C - (this->mVel.vy / 16);
	this->mAcc.vx = 0;
	this->mAcc.vz = 0;

	CVector accStep = this->mAcc * 12;
	accStep >>= this->field_338;
	this->mVel += accStep;

	i32 dtSq = (this->field_338 * this->field_338) >> 12;
	CVector accTerm = (this->mAcc * dtSq) / 12;
	accTerm >>= this->field_338;

	CVector velTerm = this->mVel * 12;
	velTerm >>= this->field_338;

	CVector posStep = accTerm + velTerm;
	this->mPos += posStep;

	this->mAngles.vy += static_cast<i16>((this->mAngVel.vy * this->field_338) >> 12);
	this->mAngles.Mask();

	this->mAngVel.vy += static_cast<i16>((this->mAngAcc.vy * this->field_338) >> 12);

	this->mAngVel.vx -= this->mAngVel.vx >> this->mAngFric.vx;
	this->mAngVel.vy -= this->mAngVel.vy >> this->mAngFric.vy;
	this->mAngVel.vz -= this->mAngVel.vz >> this->mAngFric.vz;

	this->mAngVel.KillSmall();
}

// @Ok
// @Matching
INLINE i32* CTorch::KillCommandBlock(i32* a1)
{
	i32* res = reinterpret_cast<i32*>(a1[a1[1]-1]);

	if (this->field_350 == a1)
	{
		this->field_350 = res;
	}
	else
	{
		i32* it = this->field_350;

		while (it)
		{
			if (a1 == reinterpret_cast<i32*>(it[it[1]-1]))
			{
				it[it[1]-1] = reinterpret_cast<i32>(res);
				break;
			}

			it = reinterpret_cast<i32*>(it[it[1]-1]);
		}
	}

	Mem_Delete(reinterpret_cast<void*>(a1));
	return res;
}

// @Ok
// @Matching
INLINE void CTorch::KillAllCommandBlocks(void)
{
	for (i32* cur = this->field_350; cur; cur = this->KillCommandBlock(cur))
		;
	this->field_350 = 0;
}

// @NotOk
// 0x4DC6B0. Same shape as CSpClone::AI, follows the original behaviour,
// 167 mnemonic diffs left.
// field_31C: 1 = drop to the ground below, 2 = run the script, 4 = idle
// (level 0x803 only, after the script ends).
void CTorch::AI(void)
{
	if (G_SUBMARINER_DIE_RELATED && Trig_GetLevelId() != 2051)
	{
		this->Die(0);
		return;
	}

	if (this->pMessage)
		this->CleanUpMessages(1, 0);

	M3d_PreprocessWibblyTextures(this->mRegion);

	if (this->mAnim != 1)
		this->field_218 &= ~1;
	else if (!(this->field_218 & 1) && this->mFrame >= 18)
		this->field_218 |= 1;

	this->field_338 = 1365 * (this->field_80 + this->field_334 + this->field_330);
	this->DoPhysics();

	switch (this->field_31C.bothFlags)
	{
		case 1:
			switch (this->dumbAssPad)
			{
				case 0:
				{
					CVector aimTarget;
					aimTarget.vx = G_MECHLIST->mPos.vx;
					aimTarget.vy = this->mPos.vy;
					aimTarget.vz = G_MECHLIST->mPos.vz;
					Utils_CalcAim(&this->mAngles, &this->mPos, &aimTarget);

					i32 groundHeight = Utils_GetGroundHeight(&this->mPos, 0, 0x800, 0);
					if (groundHeight != -1)
					{
						this->field_32C = 0x2000;
						print_if_false(1, "Bad register index");
						this->realRegisterArr[0] = groundHeight >> 12;
						this->dumbAssPad++;
					}
					break;
				}

				case 1:
				{
					print_if_false(1, "Bad register index");
					i32 landingY = (this->realRegisterArr[0] - this->field_21E) << 12;
					if (this->mPos.vy > landingY)
					{
						this->RunAnim(5, 0, -1);
						this->mPos.vy = landingY;
						this->field_32C = 0;
						this->mVel.vz = 0;
						this->mVel.vy = 0;
						this->mVel.vx = 0;
						this->dumbAssPad++;
					}
					break;
				}

				case 2:
					if (this->mAnimFinished)
					{
						this->field_31C.bothFlags = 2;
						this->dumbAssPad = 0;
					}
					break;

				default:
					print_if_false(0, "Unknown substate");
					break;
			}
			break;

		case 2:
			switch (this->dumbAssPad)
			{
				case 0:
					this->field_340 = 1;
					this->field_348 = 1;
					this->dumbAssPad = 1;
					// fall through

				case 1:
					if (this->field_340)
					{
						this->SynthesizeAnalogueInput();
					}
					else if (Trig_GetLevelId() == 2051)
					{
						this->field_31C.bothFlags = 4;
						this->dumbAssPad = 0;
					}
					else
					{
						this->Die(0);
					}
					break;

				default:
					print_if_false(0, "Unknown substate");
					break;
			}
			break;

		case 4:
			if (this->mAnim != 0 || this->mAnimFinished)
				this->RunAnim(0, 0, -1);
			break;

		default:
			print_if_false(0, "Unknown state");
			break;
	}

	i32 prevDelta = this->field_330;
	this->field_330 = this->field_80;
	this->field_334 = prevDelta;

	CSVector lookAngle;
	lookAngle.vx = 0;
	lookAngle.vy = 0;
	lookAngle.vz = 0;

	if (this->field_324)
	{
		CVector hookPos;
		hookPos.vx = 0;
		hookPos.vy = 0;
		hookPos.vz = 0;

		SHook hook;
		hook.Part.vx = 0;
		hook.Part.vy = 0;
		hook.Part.vz = 0;
		hook.Offset = 19;
		M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&hookPos), this, &hook);

		CVector trigPos;
		trigPos.vx = 0;
		trigPos.vy = 0;
		trigPos.vz = 0;
		Trig_GetPosition(&trigPos, this->field_324);

		MATRIX localMat;
		M3dMaths_TransposeMatrix1(&this->mTransform, &localMat);
		gte_SetRotMatrix(&localMat);

		trigPos.vx = (trigPos.vx - hookPos.vx) >> 12;
		trigPos.vy = (trigPos.vy - hookPos.vy) >> 12;
		trigPos.vz = (trigPos.vz - hookPos.vz) >> 12;

		gte_ldlvl(reinterpret_cast<VECTOR*>(&trigPos));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&trigPos));

		CVector zero;
		zero.vx = 0;
		zero.vy = 0;
		zero.vz = 0;
		trigPos <<= 12;
		Utils_CalcAim(&lookAngle, &zero, &trigPos);
	}

	if (!this->mpJoints)
		this->ApplyPose(gTorchPose);

	i16* panTilt = reinterpret_cast<i16*>(this->mpJoints) + 0x12;

	i32 dx = lookAngle.vx - panTilt[0];
	if (dx > 0x800)
		dx -= 0x1000;
	else if (dx < -0x800)
		dx += 0x1000;

	if (dx != 0)
	{
		if (dx > 0x30)
			dx = 0x30;
		else if (dx < -0x30)
			dx = -0x30;
		panTilt[0] = static_cast<i16>(panTilt[0] + dx);
	}

	panTilt = reinterpret_cast<i16*>(this->mpJoints) + 0x12;

	i32 dy = lookAngle.vy - panTilt[1];
	if (dy > 0x800)
		dy -= 0x1000;
	else if (dy < -0x800)
		dy += 0x1000;

	if (dy != 0)
	{
		if (dy > 0x30)
			dy = 0x30;
		else if (dy < -0x30)
			dy = -0x30;
		panTilt[1] = static_cast<i16>(panTilt[1] + dy);
	}

	if ((this->mFlags & 4) && this->field_340)
	{
		panTilt = reinterpret_cast<i16*>(this->mpJoints) + 0x12;
		if ((panTilt[1] | panTilt[0]) == 0)
			this->mFlags &= ~4;
	}

	if (this->mFlags & 4)
		this->ApplyPose(gTorchPose);
	else
		M3d_BuildTransform(this);

	this->DoMGSShadow();
}

// @Ok
// Vtable slot 3 (0x4B0D60) is a folded "return 0". The torch takes no hits.
i32 CTorch::Hit(SHitInfo*)
{
	return 0;
}

// @NotOk
// 0x4DCB60, follows the original behaviour, 548 mnemonic diffs left.
// field_34C is the script stream,
// field_350 the list of running command blocks (type, size, data, next).
// Script ids: 1 teleport, 2 walk to node, 4 XA, 5 fly to node, 6 hold anim,
// 8 look at node, 15 play anim once, 16 respawn node, 255 stop reading.
void CTorch::SynthesizeAnalogueInput(void)
{
	this->field_344 += this->field_80;

	if (G_SUBMARINER_DIE_RELATED)
	{
		this->field_348 = 0;
		this->KillAllCommandBlocks();

		if (this->field_328)
		{
			Trig_GetPosition(&this->mPos, this->field_328);
			u16* links = Trig_GetLinksPointer(this->field_328);
			if (*links)
			{
				CVector linkPos;
				linkPos.vx = 0;
				linkPos.vy = 0;
				linkPos.vz = 0;
				Trig_GetPosition(&linkPos, links[1]);
				linkPos.vy = this->mPos.vy;
				Utils_CalcAim(&this->mAngles, &this->mPos, &linkPos);
			}
		}
	}

	while (this->field_348)
	{
		i16* stream = reinterpret_cast<i16*>(this->field_34C);
		i32 dueTime = stream[0];
		if (dueTime != -1 && static_cast<u32>(dueTime) > static_cast<u32>(this->field_344))
			break;

		stream++;
		this->field_344 = 0;
		i32 opcode = stream[0];
		stream++;
		this->field_34C = reinterpret_cast<i32>(stream);

		switch (opcode)
		{
			case 1:
			{
				i16 trigId = *stream++;
				this->field_34C = reinterpret_cast<i32>(stream);

				CVector target;
				target.vx = 0;
				target.vy = 0;
				target.vz = 0;
				Trig_GetPosition(&target, trigId);

				i32 groundHeight = Utils_GetGroundHeight(&target, 0, 0x800, 0);
				this->mPos.vx = target.vx;
				this->mPos.vy = groundHeight - (this->field_21E << 12);
				this->mPos.vz = target.vz;
				break;
			}

			case 2:
			{
				i32* block = this->field_350;
				while (block)
				{
					i32* next = reinterpret_cast<i32*>(block[block[1] - 1]);
					if (block[0] == 6)
						this->KillCommandBlock(block);
					block = next;
				}

				i16 trigId = *stream++;
				this->field_34C = reinterpret_cast<i32>(stream);

				CVector trigPos;
				trigPos.vx = 0;
				trigPos.vy = 0;
				trigPos.vz = 0;
				Trig_GetPosition(&trigPos, trigId);

				i32* newBlock = this->GetNewCommandBlock(5);
				newBlock[0] = 2;
				newBlock[1] = 5;
				newBlock[2] = trigPos.vx;
				newBlock[3] = trigPos.vz;

				this->field_348 = 0;
				this->RunAnim(0, 0, -1);
				break;
			}

			case 4:
			{
				i16 group = *stream++;
				i16 channel = *stream++;
				i16 priority = *stream++;
				this->field_34C = reinterpret_cast<i32>(stream);

				Redbook_XAPlay(group, channel, priority);
				break;
			}

			case 5:
			{
				i16 trigId = *stream++;
				i16 speed = *stream++;
				this->field_34C = reinterpret_cast<i32>(stream);

				CVector target;
				target.vx = 0;
				target.vy = 0;
				target.vz = 0;
				Trig_GetPosition(&target, trigId);

				i32* block = this->GetNewCommandBlock(7);
				block[0] = 5;
				block[1] = 7;
				block[2] = target.vx;
				block[3] = target.vy;
				block[4] = target.vz;
				block[5] = speed;

				this->field_348 = 0;
				break;
			}

			case 6:
			case 8:
			{
				i16 param1 = *stream++;
				i16 param2 = *stream++;
				this->field_34C = reinterpret_cast<i32>(stream);

				i32* block = this->GetNewCommandBlock(5);
				block[0] = opcode;
				block[1] = 5;
				block[2] = param1;
				block[3] = param2 + this->field_80;
				break;
			}

			case 15:
			{
				i16 animId = *stream++;
				this->field_34C = reinterpret_cast<i32>(stream);

				i32* block = this->GetNewCommandBlock(3);
				block[0] = 15;
				block[1] = 3;

				this->field_348 = 0;
				if (this->mAnim != animId)
					this->RunAnim(animId, 0, -1);
				break;
			}

			case 16:
				this->field_328 = *stream++;
				this->field_34C = reinterpret_cast<i32>(stream);
				break;

			case 255:
				this->field_348 = 0;
				break;
		}
	}

	i32* block = this->field_350;
	while (block)
	{
		switch (block[0])
		{
			case 2:
			{
				CVector target;
				target.vx = block[2];
				target.vy = 0;
				target.vz = block[3];

				if (Utils_XZDist(&target, &this->mPos) >= 64)
				{
					CVector flatPos;
					flatPos.vx = this->mPos.vx;
					flatPos.vy = 0;
					flatPos.vz = this->mPos.vz;

					CSVector dir;
					dir.vx = 0;
					dir.vy = 0;
					dir.vz = 0;
					Utils_CalcAim(&dir, &flatPos, &target);
					Utils_GetVecFromMagDir(&this->mVel, 3, &dir);

					Utils_TurnTowards(this->mAngles, &this->mAngVel, &this->mAngAcc, dir, 8);

					if (this->mAnim == 0 && this->mAnimFinished)
						this->CycleAnim(0, 1);

					block = reinterpret_cast<i32*>(block[4]);
				}
				else
				{
					block = this->KillCommandBlock(block);

					this->mVel.vz = 0;
					this->mVel.vy = 0;
					this->mVel.vx = 0;
					this->mAngVel.vz = 0;
					this->mAngVel.vy = 0;
					this->mAngVel.vx = 0;
					this->mAngAcc.vz = 0;
					this->mAngAcc.vy = 0;
					this->mAngAcc.vx = 0;

					this->field_348 = 1;
					this->RunAnim(0, 0, -1);
				}
				break;
			}

			case 5:
			{
				i32 x = block[2];
				i32 y = block[3];
				i32 z = block[4];
				i32 speed = block[5];

				CVector target;
				target.vx = x;
				target.vy = y;
				target.vz = z;

				if (static_cast<i32>(Utils_Dist(target, this->mPos)) < 64)
				{
					block = this->KillCommandBlock(block);
					this->field_348 = 1;
					break;
				}

				CVector dest;
				dest.vx = x;
				dest.vy = y;
				dest.vz = z;

				CVector delta = (dest - this->mPos) >> 12;
				VectorNormal(reinterpret_cast<VECTOR*>(&delta), reinterpret_cast<VECTOR*>(&this->mVel));
				this->mVel *= speed;

				block = reinterpret_cast<i32*>(block[block[1] - 1]);
				break;
			}

			case 6:
			{
				i32 anim = block[2];
				i32 timeLeft = block[3] - this->field_80;

				if (timeLeft >= 0)
				{
					block[3] = timeLeft;
					if (this->mAnimFinished || this->mAnim != anim)
						this->RunAnim(anim, 0, -1);
					block = reinterpret_cast<i32*>(block[block[1] - 1]);
				}
				else
				{
					block = this->KillCommandBlock(block);
				}
				break;
			}

			case 8:
			{
				i32 timeLeft = block[3] - this->field_80;

				if (timeLeft >= 0)
				{
					this->mFlags |= 4;
					block[3] = timeLeft;
					this->field_324 = block[2];
					block = reinterpret_cast<i32*>(block[block[1] - 1]);
				}
				else
				{
					block = this->KillCommandBlock(block);
					this->field_324 = 0;
				}
				break;
			}

			case 15:
				if (this->mInputFlags & 1)
				{
					this->mInputFlags &= ~1;
					block = this->KillCommandBlock(block);
					this->field_348 = 1;
				}
				else
				{
					if (this->mAnimFinished)
						this->RunAnim(this->mAnim, 0, -1);
					block = reinterpret_cast<i32*>(block[block[1] - 1]);
				}
				break;

			default:
				print_if_false(0, "Bad command");
				break;
		}
	}

	if (!this->field_350 && !this->field_348)
		this->field_340 = 0;
}

// @NotOk
// 0x4DD760, same MGS shadow as CSpClone::DoMGSShadow with its own hooks and
// minimum box (x -32..32, z -64..64). The original also rotates a height
// vector that it never uses. That dead math is left out. 182 mnemonic diffs
// left.
void CTorch::DoMGSShadow(void)
{
	CVector box[4];
	i32 i;
	for (i = 0; i < 4; i++)
	{
		box[i].vx = 0;
		box[i].vy = 0;
		box[i].vz = 0;
	}

	SHook hook;
	hook.Part.vx = 0;
	hook.Part.vy = 0;
	hook.Part.vz = 0;

	hook.Offset = 3;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&box[0]), this, &hook);
	hook.Offset = 7;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&box[1]), this, &hook);
	hook.Offset = 17;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&box[2]), this, &hook);
	hook.Offset = 13;
	M3dUtils_GetDynamicHookPosition(reinterpret_cast<VECTOR*>(&box[3]), this, &hook);

	box[0] -= this->mPos;
	box[1] -= this->mPos;
	box[2] -= this->mPos;
	box[3] -= this->mPos;

	i32 maxX = 32;
	i32 maxZ = 64;
	i32 minX = -32;
	i32 minZ = -64;

	MATRIX localMat;
	M3dMaths_TransposeMatrix1(&this->mTransform, &localMat);
	gte_SetRotMatrix(&localMat);

	for (i = 0; i < 4; i++)
	{
		box[i] >>= 12;
		gte_ldlvl(reinterpret_cast<VECTOR*>(&box[i]));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&box[i]));

		if (box[i].vx > maxX)
			maxX = box[i].vx;
		else if (box[i].vx < minX)
			minX = box[i].vx;

		if (box[i].vz > maxZ)
			maxZ = box[i].vz;
		else if (box[i].vz < minZ)
			minZ = box[i].vz;
	}

	box[0].vx = minX;
	box[0].vy = 0;
	box[0].vz = maxZ;
	box[1].vx = minX;
	box[1].vy = 0;
	box[1].vz = minZ;
	box[2].vx = maxX;
	box[2].vy = 0;
	box[2].vz = maxZ;
	box[3].vx = maxX;
	box[3].vy = 0;
	box[3].vz = minZ;

	print_if_false(1, "Bad register index");
	i32 groundY = this->realRegisterArr[0] << 12;

	gte_SetRotMatrix(&this->mTransform);

	for (i = 0; i < 4; i++)
	{
		gte_ldlvl(reinterpret_cast<VECTOR*>(&box[i]));
		gte_rtir();
		gte_stlvnl(reinterpret_cast<VECTOR*>(&box[i]));

		box[i] <<= 12;
		box[i].vx += this->mPos.vx;
		box[i].vy = groundY;
		box[i].vz += this->mPos.vz;
	}

	if (!this->gTorchQuadBit)
	{
		this->gTorchQuadBit = new CQuadBit();
		this->gTorchQuadBit->SetTexture(0, 0);
		this->gTorchQuadBit->mFrigDeltaZ = 32;
	}

	this->gTorchQuadBit->SetTransparency(0x40);
	this->gTorchQuadBit->SetSubtractiveTransparency();
	this->gTorchQuadBit->SetCorners(box[0], box[1], box[2], box[3]);
}

void validate_CTorch(void){
	VALIDATE_SIZE(CTorch, 0x354);

	VALIDATE(CTorch, field_324, 0x324);
	VALIDATE(CTorch, field_328, 0x328);
	VALIDATE(CTorch, field_32C, 0x32C);
	VALIDATE(CTorch, field_330, 0x330);
	VALIDATE(CTorch, field_334, 0x334);
	VALIDATE(CTorch, field_338, 0x338);


	VALIDATE(CTorch, gTorchQuadBit, 0x33C);

	VALIDATE(CTorch, field_340, 0x340);
	VALIDATE(CTorch, field_344, 0x344);
	VALIDATE(CTorch, field_348, 0x348);

	VALIDATE(CTorch, field_34C, 0x34C);
	VALIDATE(CTorch, field_350, 0x350);
}

// @Bogus
// Torch_CreateTorch is not hooked, but the hooked module init installs our
// creator, so the DLL builds CTorch objects from this file too.
// GetNewCommandBlock, KillCommandBlock and KillAllCommandBlocks have no
// standalone address, they are inlined at the call sites.
void patch_torch(void)
{
	PATCH_PUSH_RET(0x004DC400, Torch_RelocatableModuleInit);
	PATCH_PUSH_RET(0x004DC420, Torch_RelocatableModuleClear);

	PATCH_PUSH_RET_POLY(0x004DD5E0, CTorch::Shouldnt_DoPhysics_Be_Virtual, "?Shouldnt_DoPhysics_Be_Virtual@CTorch@@UAEXXZ");
	PATCH_PUSH_RET_POLY(0x004DD5F0, CTorch::DoPhysics, "?DoPhysics@CTorch@@QAEXXZ");
}
