#include "PCMusic.h"
#include "SpideyDX.h"
#include "my_bink.h"
#include "DXinit.h"
#include "pcdcFile.h"
#include "pcdcBkup.h"

#include <cstring>

#ifdef SPIDEY_STANDALONE
#include "../platform/plat.h"
#include "../platform/game_id.h"
#include "../platform/language.h"

#include "../platform/interp.h"
#include "pkr.h"
#endif

#ifdef _WIN32
#include "process.h"
#else
void _endthread(void)
{
}
void _beginthread(void (*fptr)(void*), i32, i32)
{
}
#endif

EXPORT u8 gPcMusicInited;
EXPORT volatile HBINK gMusicBinkHandle;
EXPORT u8 gPcMusicStatusTwo;
EXPORT u8 gPcMusicStatusThree;
#ifndef SPIDEY_STANDALONE
EXPORT u8 gPcMusicStatusFour;
#else
extern u8 gPcMusicStatusFour;
#endif

EXPORT HANDLE gMusicFileHandle;

// @Ok
// @Matching
INLINE void CloseMusicFile(void)
{
	if (gMusicBinkHandle)
	{
		BinkClose(gMusicBinkHandle);
		gdFsClose(gMusicFileHandle);
		gMusicBinkHandle = 0;
	}
}

// @Ok
// @AlmostMatching: because not using imported bink
void MusicThreadProc(void *)
{
	while (!gPcMusicStatusFour)
	{
		if (!BinkWait(gMusicBinkHandle))
		{
			if (!gMusicBinkHandle || !NextFrame())
				gPcMusicStatusFour = 1;
		}

		Sleep(0x1Eu);
		BinkService(gMusicBinkHandle);
	}

	DXERR_printf("\t\tMusicThread stopped...\r\n");
	if (!gPcMusicStatusTwo)
	{
		if (gMusicBinkHandle)
		{
			BinkClose(gMusicBinkHandle);
			gdFsClose(gMusicFileHandle);
			gMusicBinkHandle = 0;
		}
	}
	gPcMusicStatusFour = 0;
	gPcMusicStatusThree = 0;
	_endthread();
}

// @Ok
INLINE i32 NextFrame(void)
{
	if (!gMusicBinkHandle)
		return 0;
	BinkDoFrame(gMusicBinkHandle);

	if (gMusicBinkHandle->FrameNum == gMusicBinkHandle->Frames)
		return 0;

	BinkNextFrame(gMusicBinkHandle);
	return 1;
}

// @Ok
INLINE u8 OpenMusicFile(char *pName, bool a2)
{
	char v2[256];

	strcpy(v2, "Voice\\");
	strcat(v2, pName);
	DXERR_printf("\t\tMUSIC PLAYING %s\r\n", pName);

	gMusicFileHandle = gdFsOpen(v2, 0);
	gMusicBinkHandle = BinkOpen(gMusicFileHandle, BINKFILEHANDLE | BINKIOSIZE);

	if (!gMusicBinkHandle)
		return 0;

	if (a2)
		BinkSetVideoOnOff(gMusicBinkHandle, 0);
	else
		BinkSetVideoOnOff(gMusicBinkHandle, 1);
	return 1;
}

// @Ok
// @Matching
void PCMUSIC_Finish(void)
{
	WinYield();
}

// @Ok
// @Matching
i32 PCMUSIC_GetStatus(void)
{
#ifdef SPIDEY_STANDALONE
	return Interp_FixedStep() || Plat_MusicIsPlaying() == 0;
#endif
	if (gMusicBinkHandle)
	{
		if (gPcMusicStatusTwo || gPcMusicStatusThree && !gPcMusicStatusFour)
			return gMusicBinkHandle->FrameNum == gMusicBinkHandle->Frames;

		return 0;
	}

	return 1;
}

// @Ok
// @Matching
INLINE void PCMUSIC_Init(void)
{
	if (g_pDS)
	{
		if (!gPcMusicInited)
		{
#ifndef SPIDEY_STANDALONE
			BinkSetSoundSystem(BinkOpenDirectSound, g_pDS);
			BinkSetIOSize(256);
#endif

			gPcMusicInited = 1;
		}
	}
}

// @Ok
// @Matching
void PCMUSIC_Pause(i32 a1)
{
#ifdef SPIDEY_STANDALONE
	Plat_MusicPause(a1);
	return;
#endif
	if (gMusicBinkHandle)
	{
		BinkPause(gMusicBinkHandle, a1);
		if (gPcMusicStatusThree)
		{
			if ( a1 )
			{
				if (!gPcMusicStatusTwo)
				{
					gPcMusicStatusTwo = 1;
					gPcMusicStatusFour = 1;
					do
						Sleep(0xA);
					while (gPcMusicStatusThree);
					gPcMusicStatusThree = 1;
				}
			}
			else if (gPcMusicStatusTwo)
			{
				gPcMusicStatusTwo = 0;
				gPcMusicStatusFour = 0;
				_beginthread(MusicThreadProc, 0, 0);
				WinYield();
			}

		}
	}
}

// @Ok
// @AlmostMatching: now sure why reg allocation is slightly diff
u8 PCMUSIC_Play(i32 a1)
{
	PCMUSIC_Init();
	if (!g_pDS)
		return 0;
#ifdef SPIDEY_STANDALONE
	PCMUSIC_Stop();
	if (PLAT_IS_SM2)
		return Plat_MusicOpenXa(a1) != 0;
	if (a1 < 0 || a1 >= 1264)
		return 0;
#ifndef __EMSCRIPTEN__
	char voice[1024];
	u32 first, end;
	if (Lang_Voice(a1, voice, &first, &end) && Plat_MusicOpenXaFile(voice, first, end, a1 % 16))
		return 1;
#endif
	char* name = MUSICTRACKS_GetTrackName(a1);
	if (!strcmp(name, "blank.bik"))
		return 0;
	if (getenv("SPIDEY_TRACE_MUSIC"))
		fprintf(stderr, "MUSIC track=%d file=%s\n", a1, name);
	if (G_DATA_PKR)
	{
		PKR_FILEINFO info;
		if (PKR_GetFileInfo(G_DATA_PKR, "data\\Voice\\", name, &info) && info.compressed == -2)
			return Plat_MusicOpen(G_DATA_PKR->name, info.fileOffset, info.uncompressedSize) != 0;
	}
	char path[256];
	snprintf(path, sizeof(path), "data/Voice/%s", name);
	return Plat_MusicOpen(path, 0, 0) != 0;
#endif
	PCMUSIC_Stop();

	char* v2 = MUSICTRACKS_GetTrackName(a1);
	if (!strcmp(v2, "blank.bik"))
	{
		DXERR_printf("\t\tMUSIC ATTEMPT TO PLAY BLANK TRACK!\r\n");
		return 0;
	}

	if (!OpenMusicFile(v2, 1))
		return 0;
	
	gPcMusicStatusFour = 0;
	_beginthread(MusicThreadProc, 0, 0);
	gPcMusicStatusThree = 1;
	WinYield();

	return 1;
}

// @Ok
// @Matching
void PCMUSIC_SetVolume(i32 vol)
{
#ifdef SPIDEY_STANDALONE
	if (vol < -179)
		vol = -179;
	f32 volume = static_cast<f32>(vol);
	Plat_MusicSetVolume(static_cast<i32>(((volume + 179.0) / 179.0 * 49152.0)));
	return;
#endif
	if (g_pDS)
	{
		if (vol < -179)
			vol = -179;

		f32 v1 = static_cast<f32>(vol);
		BinkSetVolume(
				gMusicBinkHandle,
				static_cast<i32>(((v1 + 179.0) / 179.0 * 49152.0)));
		BinkSetPan(gMusicBinkHandle, 0x8000);
	}
}

// @Ok
// @Matching
INLINE void PCMUSIC_Stop(void)
{
#ifdef SPIDEY_STANDALONE
	Plat_MusicStop();
	return;
#endif
	if (gPcMusicStatusThree)
	{
		if (gPcMusicStatusTwo)
		{
			gPcMusicStatusTwo = 0;
			gPcMusicStatusThree = 0;
			gPcMusicStatusFour = 0;
			CloseMusicFile();
		}
		else
		{
			gPcMusicStatusFour = 1;
			do
				Sleep(10);
			while (gPcMusicStatusThree);
		}
	}
}
