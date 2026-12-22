#include "l6a2lsc.h"
#include "spidey.h"
#include "trig.h"
#include <string.h>

// @Ok
// @Matching
void L6A2LSC_RelocatableModuleClear(void)
{
}

// @Ok
void L6A2LSC_MonitorSpideyinWater(u32 const *,u32 *)
{
    static i32 * const gWaterTimer = (i32*)0x5FB88C;
    static i32 * const gWaterTargetY = (i32*)0x5FCDA8;

    G_MECHLIST_PLAYER->mFlags &= ~8u;
    if (G_MECHLIST_PLAYER->mPos.vy >> 12 <= 6800)
    {
        *gWaterTimer = 0;
    }
    else
    {
        G_MECHLIST_PLAYER->mFlags |= 8u;
        *gWaterTargetY = 6800;
        *gWaterTimer += G_MECHLIST_PLAYER->field_80;
        if (*gWaterTimer > 10)
        {
            u8 found = 0;
            if (G_NUMNODES > 1)
            {
                i32 nodeIdx = 1;
                CVector pos;
                while (1)
                {
                    if (*G_OFFSETLIST[nodeIdx] == 1)
                    {
                        memset(&pos, 0, sizeof(pos));
                        Trig_GetPosition(&pos, nodeIdx);
                        if (pos.vx == -22315008 && pos.vy == 0x532000 && pos.vz == -30212096)
                            break;
                    }
                    if (++nodeIdx >= G_NUMNODES)
                        break;
                }
                if (nodeIdx < G_NUMNODES)
                {
                    found = 1;
                    *gWaterTimer = 0;
                    Trig_SendPulseToNode(nodeIdx);
                    G_MECHLIST_PLAYER->mPos = pos;
                }
            }
            print_if_false(found, "No TRG_Drowning node");
        }
    }
}

// @Ok
// @Matching
void L6A2LSC_RelocatableModuleInit(reloc_mod *pMod)
{
	pMod->mClearFunc = L6A2LSC_RelocatableModuleClear;
	pMod->field_C[0] = L6A2LSC_MonitorSpideyinWater;
	Spidey_SetUserFunction("l6a2lsc", 1u);
}
