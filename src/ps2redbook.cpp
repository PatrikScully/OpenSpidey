#include "ps2redbook.h"
#include "utils.h"
#include "stubs.h"
#include "dcfileio.h"
#include "ps2gamefmv.h"
#include "tweak.h"

#include <cstring>

#ifdef SPIDEY_STANDALONE
#include "utils.h"
#include "../platform/plat.h"
#include "../platform/game_id.h"
#include "../platform/sm2_audio.h"
#endif

#ifndef SPIDEY_STANDALONE
EXPORT i32 gADXT;
#else
extern i32 gADXT;
#endif
#ifndef SPIDEY_STANDALONE
EXPORT bool gXAAllowed;
#else
extern bool gXAAllowed;
#endif

#ifndef SPIDEY_STANDALONE
u8 gCarnageXaRelated = 1;
#else
extern u8 gCarnageXaRelated;
#endif
#ifndef SPIDEY_STANDALONE
u32 gCarnageXaRelatedTwo;
#else
extern u32 gCarnageXaRelatedTwo;
#endif

// @Ok
#ifndef SPIDEY_STANDALONE
i32 gRedbookXaRelatedOne;
#else
extern i32 gRedbookXaRelatedOne;
#endif
// @Ok
#ifndef SPIDEY_STANDALONE
i32 gRedbookXaRelatedTwo;
#else
extern i32 gRedbookXaRelatedTwo;
#endif

// set by Redbook_XAAllow, forced back to 1 on every reset
//#define G_XA_ALLOWED (gXAAllowed)
#define G_XA_ALLOWED (*reinterpret_cast<u8*>(0x00550D80))
// his IDB names 0x682771 Redbook_XAPaused
//#define G_REDBOOK_XA_PAUSED (Redbook_XAPaused)
#define G_REDBOOK_XA_PAUSED (*reinterpret_cast<u8*>(0x00682771))
// cleared on reset, no known reader yet
//#define G_REDBOOK_RELATED_ONE (gRedbookRelatedOne)
#define G_REDBOOK_RELATED_ONE (*reinterpret_cast<u8*>(0x00682772))
//#define G_REDBOOK_RELATED_TWO (gRedbookRelatedTwo)
#define G_REDBOOK_RELATED_TWO (*reinterpret_cast<u32*>(0x00682774))
//#define G_REDBOOK_RELATED_THREE (gRedbookRelatedThree)
#define G_REDBOOK_RELATED_THREE (*reinterpret_cast<u32*>(0x00682778))
// set once Redbook_XAInit created the ADXT handle
//#define G_ADXT_INITIALIZED (gAdxtInitialized)
#define G_ADXT_INITIALIZED (*reinterpret_cast<u8*>(0x0068277C))
// last error text from the CRI callback, 0x100 bytes
//#define G_REDBOOK_ERROR_MSG (gRedbookErrorMsg)
#define G_REDBOOK_ERROR_MSG (reinterpret_cast<char*>(0x006612E4))
// speech.str partition directory for ADXF_LoadPartition, 0x4F0 bytes
//#define G_ADXF_PARTITION_INFO (gAdxfPartitionInfo)
#define G_ADXF_PARTITION_INFO (reinterpret_cast<void*>(0x00681D74))
// work memory for ADXT_Create, 0x208C4 bytes
//#define G_ADXT_WORK (gAdxtWork)
#define G_ADXT_WORK (reinterpret_cast<void*>(0x006613E4))
// 16 ids per track into speech.str, -1 means no XA there
//#define G_XA_TRACK_IDS (gXATrackIds)
#define G_XA_TRACK_IDS (reinterpret_cast<i16*>(0x0055039C))
// two semaphore handles and an enable flag right after gSbInitRelated (0x2E09BE0),
// they guard the ADXT calls, leftovers from the DC sound code
//#define G_SB_SEMAPHORE_ONE (gSbSemaphoreOne)
#define G_SB_SEMAPHORE_ONE (*reinterpret_cast<i32*>(0x02E09BE4))
//#define G_SB_SEMAPHORE_TWO (gSbSemaphoreTwo)
#define G_SB_SEMAPHORE_TWO (*reinterpret_cast<i32*>(0x02E09BE8))
//#define G_SB_USE_SEMAPHORES (gSbUseSemaphores)
#define G_SB_USE_SEMAPHORES (*reinterpret_cast<i32*>(0x02E09BEC))


// @Ok
// @Matching
void RedBook_MwErrFunc(void* obj, char* msg)
{
	strncpy(G_REDBOOK_ERROR_MSG, msg, 0x100);
	printf_fancy("Redbook Error: Code %p, Msg: %s", obj, G_REDBOOK_ERROR_MSG);
}

// @Ok
// @Matching
void Redbook_XAExit(void)
{
	if (!G_ADXT_INITIALIZED)
		return;

	if (G_SB_USE_SEMAPHORES)
		Sb_SemWait(G_SB_SEMAPHORE_ONE);

	ADXT_Stop(G_ADXT);

	if (G_SB_USE_SEMAPHORES)
		Sb_SemSignal(G_SB_SEMAPHORE_ONE);

	ADXT_Destroy(G_ADXT);

	if (G_SB_USE_SEMAPHORES)
		Sb_SemSignal(G_SB_SEMAPHORE_ONE);

	ADXT_Finish();
	G_ADXT_INITIALIZED = 0;
}

// @Ok
// @Matching
void Redbook_XAPause(bool pause)
{
	if (G_REDBOOK_BUSY != 1)
		return;

	if (pause)
	{
		if (G_REDBOOK_XA_PAUSED)
			return;

		G_REDBOOK_XA_PAUSED = 1;

		if (G_SB_USE_SEMAPHORES)
			Sb_SemWait(G_SB_SEMAPHORE_ONE);

		ADXT_Pause(G_ADXT, 1);

		if (G_SB_USE_SEMAPHORES)
			Sb_SemSignal(G_SB_SEMAPHORE_TWO); // the original signals the wrong semaphore here
	}
	else
	{
		if (G_REDBOOK_XA_PAUSED != 1)
			return;

		G_REDBOOK_XA_PAUSED = 0;

		if (G_SB_USE_SEMAPHORES)
			Sb_SemWait(G_SB_SEMAPHORE_ONE);

		ADXT_Pause(G_ADXT, 0);

		if (G_SB_USE_SEMAPHORES)
			Sb_SemSignal(G_SB_SEMAPHORE_ONE);
	}
}

// @Ok
// @Matching
void Redbook_XASetVol(i32 vol)
{
	print_if_false(G_ADXT_INITIALIZED, "ADXT not initialized.");
	print_if_false(vol >= 0 && vol <= 0xFF, "Strange XA Volume.");

#ifdef SPIDEY_STANDALONE
	// Enter Electro gives the volume to the CD mixer, 0x80 is 1.0 (0x800311e4)
	if (PLAT_IS_SM2)
	{
		Plat_MusicSetVolume(vol << 8);
		return;
	}
#endif

	if (vol == 0)
	{
		ADXT_SetOutVol(G_ADXT, -999);
		return;
	}

	f32 v = static_cast<f32>(0x100 - vol);
	v *= 0.7f;
	ADXT_SetOutVol(G_ADXT, -static_cast<i32>(v));
}

// @Ok
// @Matching
i32 Redbook_XAStat(void)
{
	return ADXT_GetStat(G_ADXT);
}

EXPORT i32 gPlayPosOne;
EXPORT i32 gPlayPosTwo;
EXPORT i32 gRedbookVblanks;

// @Ok
// @Matching
u8 Redbook_XAPlayPos(i32 a1, i32 a2, CVector* a3, i32 a4)
{
#ifdef SPIDEY_STANDALONE
	// 0x80030e6c: the voice gets quieter with the distance, between 0x400
	// and 0x2000
	if (PLAT_IS_SM2)
	{
		u32 mix = Utils_CalculateSpatialAttenuation(a3, 0x400, 0x2000);
		Sm2_XaSetMix(mix & 0xFFF, (mix >> 16) & 0xFFF);
		u8 playing = Redbook_XAPlay(a1, a2, a4);
		Sm2_XaSetMix(0x1000, 0x1000);
		return playing;
	}
#endif
	if (Redbook_XAPlay(a1, a2, a4) )
	{
		gPlayPosOne = a1;
		gPlayPosTwo = a2;
		gRedbookVblanks = G_VBLANKS;
		return 1;
	}

	return 0;
}

// @Ok
// @Matching
void Redbook_XAStop(void)
{
	if (G_ADXT_INITIALIZED)
	{
		if (G_SB_USE_SEMAPHORES)
			Sb_SemWait(G_SB_SEMAPHORE_ONE);

		ADXT_Stop(G_ADXT);

		if (G_SB_USE_SEMAPHORES)
			Sb_SemSignal(G_SB_SEMAPHORE_ONE);
	}

	if (!G_REDBOOK_BUSY)
	{
		if (G_PENDING_XA_THREE | G_PENDING_XA_TWO | G_PENDING_XA_ONE)
		{
			G_PENDING_XA_THREE = 0;
			G_PENDING_XA_TWO = 0;
			G_PENDING_XA_ONE = 0;
		}
	}

	G_REDBOOK_XA_PAUSED = 0;
	G_REDBOOK_BUSY = 0;
	G_CARNAGE_XA_RELATED = 1;
	G_REDBOOK_XA_CURRENT_PRIORITY = -1;
	G_CARNAGE_XA_RELATED_TWO = 30;
}

// @Ok
// Functional decomp verified against IDA decompilation of 0x479EE0: same
// field offsets, same globals, same branch order and same argument use
// (0x4F track limit, G_XA_TRACK_IDS lookup, priority gate, file-io/fmv
// gates, pending-play latch, ADXT init-on-demand, volume from
// G_GAMESTATE[13], priority/busy/track bookkeeping, print_if_false range
// check). Known register-scheduling residue only (12 mnemonic diffs,
// instruction and byte counts match exactly, see ps2redbook.attempts.md);
// not chasing byte-match per current session goal (functional parity).
u8 Redbook_XAPlay(int a1, int a2, int a3)
{
#ifdef SPIDEY_STANDALONE
	// Enter Electro has its own track table
	if (PLAT_IS_SM2)
	{
		if (!Sm2_XaExists(a1, a2))
			return 0;
	}
	else
#endif
	{
	if (a1 >= 0x4F)
		return 0;

	if (G_XA_TRACK_IDS[a1 * 16 + a2] == -1)
		return 0;
	}

	if (a3 <= G_REDBOOK_XA_CURRENT_PRIORITY)
		return 0;

	if (G_FILE_IO_STATUS)
		return 0;

	if (G_GAME_FMV_ACTIVE)
		return 0;

	if (G_CARNAGE_XA_RELATED_TWO)
	{
		if (!(G_PENDING_XA_THREE | G_PENDING_XA_TWO | G_PENDING_XA_ONE))
		{
			G_PENDING_XA_ONE = a1;
			G_PENDING_XA_TWO = a2;
			G_PENDING_XA_THREE = a3;
		}

		return 0;
	}

	if (!G_ADXT_INITIALIZED)
	{
		Redbook_XAInit();
	}

	ADXT_StartAfs(G_ADXT, 0, static_cast<u16>(a1 * 16 + a2));
	Redbook_XASetVol(G_GAMESTATE[13]); // 13 is the XA volume, 0 to 255

	G_REDBOOK_XA_CURRENT_PRIORITY = a3;
	G_REDBOOK_BUSY = 1;
	G_CARNAGE_XA_RELATED = 0;
	G_REDBOOK_XA_RELATED_ONE = a1;
	G_REDBOOK_XA_RELATED_TWO = a2;

	print_if_false(a3 <= 0x100 || a3 == -1 || a3 == 0x29A, "Strange priority value.");

	return 1;
}

// @Ok
// @Matching
void Redbook_XAAllow(bool allowed)
{
	G_XA_ALLOWED = allowed;
}

// @Ok
// @Matching
void Redbook_XAReset(void)
{
	G_REDBOOK_XA_RELATED_ONE = 0;
	G_REDBOOK_XA_RELATED_TWO = 0;
	G_REDBOOK_XA_CURRENT_PRIORITY = -1;
	G_CARNAGE_XA_RELATED_TWO = 0;
	G_PENDING_XA_THREE = 0;
	G_PENDING_XA_TWO = 0;
	G_PENDING_XA_ONE = 0;
	G_XA_ALLOWED = 1;
	G_REDBOOK_BUSY = 0;
	G_CARNAGE_XA_RELATED = 1;
	G_REDBOOK_XA_PAUSED = 0;
	G_REDBOOK_RELATED_ONE = 0;
	G_REDBOOK_RELATED_TWO = 0;
	G_REDBOOK_RELATED_THREE = 0;
}

// @Ok
// Functional decomp verified against IDA decompilation of 0x479B70: guard
// on G_ADXT_INITIALIZED, Redbook_XAReset field-store block (matches
// Redbook_XAReset exactly), semaphore-guarded ADXT_Init / error-func
// registration / speech.str partition load / FileIO_Sync / ADXT_Create,
// G_ADXT_INITIALIZED set at the end. Known register-scheduling residue
// only (2 mnemonic diffs, instruction and byte counts match exactly, see
// ps2redbook.attempts.md); not chasing byte-match per current session goal.
void Redbook_XAInit(void)
{
	if (G_ADXT_INITIALIZED)
		return;

	i32 useSem = G_SB_USE_SEMAPHORES;

	Redbook_XAReset();

	if (useSem)
		Sb_SemWait(G_SB_SEMAPHORE_ONE);

	ADXT_Init();

	if (G_SB_USE_SEMAPHORES)
		Sb_SemSignal(G_SB_SEMAPHORE_ONE);

	ADXERR_EntryErrFunc(RedBook_MwErrFunc, 0);

	if (G_SB_USE_SEMAPHORES)
		Sb_SemWait(G_SB_SEMAPHORE_ONE);

	ADXF_LoadPartition(0, "speech.str", G_ADXF_PARTITION_INFO, 0x4F0);
	FileIO_Sync();

	if (G_SB_USE_SEMAPHORES)
		Sb_SemSignal(G_SB_SEMAPHORE_ONE);

	G_ADXT = ADXT_Create(2, G_ADXT_WORK, 0x208C4);

	if (G_SB_USE_SEMAPHORES)
		Sb_SemSignal(G_SB_SEMAPHORE_ONE);

	G_ADXT_INITIALIZED = 1;
}

// @Ok
// Functional decomp verified against IDA decompilation of 0x4799B0: calls
// Redbook_XAReset() then Redbook_XAInit() (both inlined in the original,
// same as here), field stores and guard match both callees exactly. Known
// register-scheduling residue only (7 mnemonic diffs, instruction and byte
// counts match exactly once the comparison window is corrected for the
// 1-byte function-length difference, see ps2redbook.attempts.md); not
// chasing byte-match per current session goal.
void Redbook_XAInitAtStart(void)
{
	Redbook_XAReset();
	Redbook_XAInit();
}
