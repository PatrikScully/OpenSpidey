# Microsoft Developer Studio Generated NMAKE File, Based on spider.dsp
!IF "$(CFG)" == ""
CFG=spider - Win32 Debug
!MESSAGE No configuration specified. Defaulting to spider - Win32 Debug.
!ENDIF 

!IF "$(CFG)" != "spider - Win32 Release" && "$(CFG)" != "spider - Win32 Debug"
!MESSAGE Invalid configuration "$(CFG)" specified.
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "spider.mak" CFG="spider - Win32 Debug"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "spider - Win32 Release" (based on "Win32 (x86) Dynamic-Link Library")
!MESSAGE "spider - Win32 Debug" (based on "Win32 (x86) Dynamic-Link Library")
!MESSAGE 
!ERROR An invalid configuration is specified.
!ENDIF 

!IF "$(OS)" == "Windows_NT"
NULL=
!ELSE 
NULL=nul
!ENDIF 

CPP=cl.exe
MTL=midl.exe
RSC=rc.exe

!IF  "$(CFG)" == "spider - Win32 Release"

OUTDIR=.\Release
INTDIR=.\Release
# Begin Custom Macros
OutDir=.\Release
# End Custom Macros

ALL : "$(OUTDIR)\spider.dll"


CLEAN :
	-@erase "$(INTDIR)\ai.obj"
	-@erase "$(INTDIR)\algebra.obj"
	-@erase "$(INTDIR)\backgrnd.obj"
	-@erase "$(INTDIR)\baddy.obj"
	-@erase "$(INTDIR)\bit.obj"
	-@erase "$(INTDIR)\bit2.obj"
	-@erase "$(INTDIR)\bitmap256.obj"
	-@erase "$(INTDIR)\blackcat.obj"
	-@erase "$(INTDIR)\bmr.obj"
	-@erase "$(INTDIR)\bullet.obj"
	-@erase "$(INTDIR)\camera.obj"
	-@erase "$(INTDIR)\carnage.obj"
	-@erase "$(INTDIR)\chain.obj"
	-@erase "$(INTDIR)\chopper.obj"
	-@erase "$(INTDIR)\chunk.obj"
	-@erase "$(INTDIR)\cinema.obj"
	-@erase "$(INTDIR)\cop.obj"
	-@erase "$(INTDIR)\crate.obj"
	-@erase "$(INTDIR)\db.obj"
	-@erase "$(INTDIR)\dcfileio.obj"
	-@erase "$(INTDIR)\dcmemcard.obj"
	-@erase "$(INTDIR)\dcmodel.obj"
	-@erase "$(INTDIR)\dcshellutils.obj"
	-@erase "$(INTDIR)\decomp.obj"
	-@erase "$(INTDIR)\docock.obj"
	-@erase "$(INTDIR)\DXinit.obj"
	-@erase "$(INTDIR)\DXsound.obj"
	-@erase "$(INTDIR)\effects.obj"
	-@erase "$(INTDIR)\exp.obj"
	-@erase "$(INTDIR)\flash.obj"
	-@erase "$(INTDIR)\FontTools.obj"
	-@erase "$(INTDIR)\friction.obj"
	-@erase "$(INTDIR)\front.obj"
	-@erase "$(INTDIR)\hostage.obj"
	-@erase "$(INTDIR)\Image.obj"
	-@erase "$(INTDIR)\init.obj"
	-@erase "$(INTDIR)\jonah.obj"
	-@erase "$(INTDIR)\l1a3bomb.obj"
	-@erase "$(INTDIR)\l2a1lsc.obj"
	-@erase "$(INTDIR)\l5a5lsc.obj"
	-@erase "$(INTDIR)\l5a6lsc.obj"
	-@erase "$(INTDIR)\l5a7lsc.obj"
	-@erase "$(INTDIR)\l6a1lsc.obj"
	-@erase "$(INTDIR)\l6a2lsc.obj"
	-@erase "$(INTDIR)\l6a3lsc.obj"
	-@erase "$(INTDIR)\lizard.obj"
	-@erase "$(INTDIR)\lizman.obj"
	-@erase "$(INTDIR)\localtxt.obj"
	-@erase "$(INTDIR)\LThread.obj"
	-@erase "$(INTDIR)\m3d.obj"
	-@erase "$(INTDIR)\m3dcolij.obj"
	-@erase "$(INTDIR)\m3dinit.obj"
	-@erase "$(INTDIR)\m3dutils.obj"
	-@erase "$(INTDIR)\m3dzone.obj"
	-@erase "$(INTDIR)\main.obj"
	-@erase "$(INTDIR)\manipob.obj"
	-@erase "$(INTDIR)\mem.obj"
	-@erase "$(INTDIR)\mess.obj"
	-@erase "$(INTDIR)\message.obj"
	-@erase "$(INTDIR)\mj.obj"
	-@erase "$(INTDIR)\music.obj"
	-@erase "$(INTDIR)\my_bink.obj"
	-@erase "$(INTDIR)\my_debug.obj"
	-@erase "$(INTDIR)\mysterio.obj"
	-@erase "$(INTDIR)\ob.obj"
	-@erase "$(INTDIR)\pack.obj"
	-@erase "$(INTDIR)\pal.obj"
	-@erase "$(INTDIR)\panel.obj"
	-@erase "$(INTDIR)\pcdcBkup.obj"
	-@erase "$(INTDIR)\pcdcFile.obj"
	-@erase "$(INTDIR)\pcdcMem.obj"
	-@erase "$(INTDIR)\pcdcPad.obj"
	-@erase "$(INTDIR)\PCGfx.obj"
	-@erase "$(INTDIR)\PCInput.obj"
	-@erase "$(INTDIR)\PCMovie.obj"
	-@erase "$(INTDIR)\PCMusic.obj"
	-@erase "$(INTDIR)\PCShell.obj"
	-@erase "$(INTDIR)\PCTex.obj"
	-@erase "$(INTDIR)\PCTimer.obj"
	-@erase "$(INTDIR)\physics.obj"
	-@erase "$(INTDIR)\pkr.obj"
	-@erase "$(INTDIR)\platform.obj"
	-@erase "$(INTDIR)\post.obj"
	-@erase "$(INTDIR)\powerup.obj"
	-@erase "$(INTDIR)\PRE.obj"
	-@erase "$(INTDIR)\ps2card.obj"
	-@erase "$(INTDIR)\ps2funcs.obj"
	-@erase "$(INTDIR)\ps2gamefmv.obj"
	-@erase "$(INTDIR)\ps2lowsfx.obj"
	-@erase "$(INTDIR)\ps2m3d.obj"
	-@erase "$(INTDIR)\ps2pad.obj"
	-@erase "$(INTDIR)\ps2redbook.obj"
	-@erase "$(INTDIR)\pshell.obj"
	-@erase "$(INTDIR)\quat.obj"
	-@erase "$(INTDIR)\reloc.obj"
	-@erase "$(INTDIR)\reloc_g.obj"
	-@erase "$(INTDIR)\rfront.obj"
	-@erase "$(INTDIR)\rhino.obj"
	-@erase "$(INTDIR)\Sbinit.obj"
	-@erase "$(INTDIR)\scorpion.obj"
	-@erase "$(INTDIR)\screen.obj"
	-@erase "$(INTDIR)\shatter.obj"
	-@erase "$(INTDIR)\shell.obj"
	-@erase "$(INTDIR)\simby.obj"
	-@erase "$(INTDIR)\smoke.obj"
	-@erase "$(INTDIR)\spclone.obj"
	-@erase "$(INTDIR)\spid_ai0.obj"
	-@erase "$(INTDIR)\spidey.obj"
	-@erase "$(INTDIR)\SpideyDX.obj"
	-@erase "$(INTDIR)\spool.obj"
	-@erase "$(INTDIR)\stubs.obj"
	-@erase "$(INTDIR)\submarin.obj"
	-@erase "$(INTDIR)\superock.obj"
	-@erase "$(INTDIR)\SwapTriggerData.obj"
	-@erase "$(INTDIR)\switch.obj"
	-@erase "$(INTDIR)\thug.obj"
	-@erase "$(INTDIR)\torch.obj"
	-@erase "$(INTDIR)\training.obj"
	-@erase "$(INTDIR)\trig.obj"
	-@erase "$(INTDIR)\turret.obj"
	-@erase "$(INTDIR)\tweak.obj"
	-@erase "$(INTDIR)\utils.obj"
	-@erase "$(INTDIR)\validate.obj"
	-@erase "$(INTDIR)\vc60.idb"
	-@erase "$(INTDIR)\vector.obj"
	-@erase "$(INTDIR)\venom.obj"
	-@erase "$(INTDIR)\vram.obj"
	-@erase "$(INTDIR)\weapons.obj"
	-@erase "$(INTDIR)\web.obj"
	-@erase "$(INTDIR)\wire.obj"
	-@erase "$(INTDIR)\zrhinog.obj"
	-@erase "$(OUTDIR)\spider.dll"
	-@erase "$(OUTDIR)\spider.exp"
	-@erase "$(OUTDIR)\spider.lib"

"$(OUTDIR)" :
    if not exist "$(OUTDIR)/$(NULL)" mkdir "$(OUTDIR)"

CPP_PROJ=/nologo /MT /W3 /GX /O2 /Op /Ob2 /I "directx\include" /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /D "_MBCS" /Fp"$(INTDIR)\spider.pch" /YX /Fo"$(INTDIR)\\" /Fd"$(INTDIR)\\" /FD /c 
MTL_PROJ=/nologo /D "NDEBUG" /mktyplib203 /win32 
BSC32=bscmake.exe
BSC32_FLAGS=/nologo /o"$(OUTDIR)\spider.bsc" 
BSC32_SBRS= \
	
LINK32=link.exe
LINK32_FLAGS=kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib odbc32.lib odbccp32.lib zlib.lib winmm.lib dinput8.lib dxguid.lib dsound.lib ddraw.lib /nologo /dll /incremental:no /pdb:"$(OUTDIR)\spider.pdb" /machine:I386 /out:"$(OUTDIR)\spider.dll" /implib:"$(OUTDIR)\spider.lib" /libpath:"directx\lib" /libpath:"lib" 
LINK32_OBJS= \
	"$(INTDIR)\ai.obj" \
	"$(INTDIR)\algebra.obj" \
	"$(INTDIR)\backgrnd.obj" \
	"$(INTDIR)\baddy.obj" \
	"$(INTDIR)\bit.obj" \
	"$(INTDIR)\bit2.obj" \
	"$(INTDIR)\bitmap256.obj" \
	"$(INTDIR)\blackcat.obj" \
	"$(INTDIR)\bmr.obj" \
	"$(INTDIR)\bullet.obj" \
	"$(INTDIR)\camera.obj" \
	"$(INTDIR)\carnage.obj" \
	"$(INTDIR)\chain.obj" \
	"$(INTDIR)\chopper.obj" \
	"$(INTDIR)\chunk.obj" \
	"$(INTDIR)\cinema.obj" \
	"$(INTDIR)\cop.obj" \
	"$(INTDIR)\crate.obj" \
	"$(INTDIR)\db.obj" \
	"$(INTDIR)\dcfileio.obj" \
	"$(INTDIR)\dcmemcard.obj" \
	"$(INTDIR)\dcmodel.obj" \
	"$(INTDIR)\dcshellutils.obj" \
	"$(INTDIR)\decomp.obj" \
	"$(INTDIR)\docock.obj" \
	"$(INTDIR)\DXinit.obj" \
	"$(INTDIR)\DXsound.obj" \
	"$(INTDIR)\effects.obj" \
	"$(INTDIR)\exp.obj" \
	"$(INTDIR)\flash.obj" \
	"$(INTDIR)\FontTools.obj" \
	"$(INTDIR)\friction.obj" \
	"$(INTDIR)\front.obj" \
	"$(INTDIR)\hostage.obj" \
	"$(INTDIR)\Image.obj" \
	"$(INTDIR)\init.obj" \
	"$(INTDIR)\jonah.obj" \
	"$(INTDIR)\l1a3bomb.obj" \
	"$(INTDIR)\l2a1lsc.obj" \
	"$(INTDIR)\l5a5lsc.obj" \
	"$(INTDIR)\l5a6lsc.obj" \
	"$(INTDIR)\l5a7lsc.obj" \
	"$(INTDIR)\l6a1lsc.obj" \
	"$(INTDIR)\l6a2lsc.obj" \
	"$(INTDIR)\l6a3lsc.obj" \
	"$(INTDIR)\lizard.obj" \
	"$(INTDIR)\lizman.obj" \
	"$(INTDIR)\localtxt.obj" \
	"$(INTDIR)\LThread.obj" \
	"$(INTDIR)\m3d.obj" \
	"$(INTDIR)\m3dcolij.obj" \
	"$(INTDIR)\m3dinit.obj" \
	"$(INTDIR)\m3dutils.obj" \
	"$(INTDIR)\m3dzone.obj" \
	"$(INTDIR)\main.obj" \
	"$(INTDIR)\manipob.obj" \
	"$(INTDIR)\mem.obj" \
	"$(INTDIR)\mess.obj" \
	"$(INTDIR)\message.obj" \
	"$(INTDIR)\mj.obj" \
	"$(INTDIR)\music.obj" \
	"$(INTDIR)\my_bink.obj" \
	"$(INTDIR)\my_debug.obj" \
	"$(INTDIR)\mysterio.obj" \
	"$(INTDIR)\ob.obj" \
	"$(INTDIR)\pack.obj" \
	"$(INTDIR)\pal.obj" \
	"$(INTDIR)\panel.obj" \
	"$(INTDIR)\pcdcBkup.obj" \
	"$(INTDIR)\pcdcFile.obj" \
	"$(INTDIR)\pcdcMem.obj" \
	"$(INTDIR)\pcdcPad.obj" \
	"$(INTDIR)\PCGfx.obj" \
	"$(INTDIR)\PCInput.obj" \
	"$(INTDIR)\PCMovie.obj" \
	"$(INTDIR)\PCMusic.obj" \
	"$(INTDIR)\PCShell.obj" \
	"$(INTDIR)\PCTex.obj" \
	"$(INTDIR)\PCTimer.obj" \
	"$(INTDIR)\physics.obj" \
	"$(INTDIR)\pkr.obj" \
	"$(INTDIR)\platform.obj" \
	"$(INTDIR)\post.obj" \
	"$(INTDIR)\powerup.obj" \
	"$(INTDIR)\PRE.obj" \
	"$(INTDIR)\ps2card.obj" \
	"$(INTDIR)\ps2funcs.obj" \
	"$(INTDIR)\ps2gamefmv.obj" \
	"$(INTDIR)\ps2lowsfx.obj" \
	"$(INTDIR)\ps2m3d.obj" \
	"$(INTDIR)\ps2pad.obj" \
	"$(INTDIR)\ps2redbook.obj" \
	"$(INTDIR)\pshell.obj" \
	"$(INTDIR)\quat.obj" \
	"$(INTDIR)\reloc.obj" \
	"$(INTDIR)\reloc_g.obj" \
	"$(INTDIR)\rfront.obj" \
	"$(INTDIR)\rhino.obj" \
	"$(INTDIR)\Sbinit.obj" \
	"$(INTDIR)\scorpion.obj" \
	"$(INTDIR)\screen.obj" \
	"$(INTDIR)\shatter.obj" \
	"$(INTDIR)\shell.obj" \
	"$(INTDIR)\simby.obj" \
	"$(INTDIR)\smoke.obj" \
	"$(INTDIR)\spclone.obj" \
	"$(INTDIR)\spid_ai0.obj" \
	"$(INTDIR)\spidey.obj" \
	"$(INTDIR)\SpideyDX.obj" \
	"$(INTDIR)\spool.obj" \
	"$(INTDIR)\stubs.obj" \
	"$(INTDIR)\submarin.obj" \
	"$(INTDIR)\superock.obj" \
	"$(INTDIR)\SwapTriggerData.obj" \
	"$(INTDIR)\switch.obj" \
	"$(INTDIR)\thug.obj" \
	"$(INTDIR)\torch.obj" \
	"$(INTDIR)\training.obj" \
	"$(INTDIR)\trig.obj" \
	"$(INTDIR)\turret.obj" \
	"$(INTDIR)\tweak.obj" \
	"$(INTDIR)\utils.obj" \
	"$(INTDIR)\validate.obj" \
	"$(INTDIR)\vector.obj" \
	"$(INTDIR)\venom.obj" \
	"$(INTDIR)\vram.obj" \
	"$(INTDIR)\weapons.obj" \
	"$(INTDIR)\web.obj" \
	"$(INTDIR)\wire.obj" \
	"$(INTDIR)\zrhinog.obj" \
	".\src\font_draw.obj"

"$(OUTDIR)\spider.dll" : "$(OUTDIR)" $(DEF_FILE) $(LINK32_OBJS)
    $(LINK32) @<<
  $(LINK32_FLAGS) $(LINK32_OBJS)
<<

!ELSEIF  "$(CFG)" == "spider - Win32 Debug"

OUTDIR=.\Debug
INTDIR=.\Debug
# Begin Custom Macros
OutDir=.\Debug
# End Custom Macros

ALL : "$(OUTDIR)\spider.dll"


CLEAN :
	-@erase "$(INTDIR)\ai.obj"
	-@erase "$(INTDIR)\algebra.obj"
	-@erase "$(INTDIR)\backgrnd.obj"
	-@erase "$(INTDIR)\baddy.obj"
	-@erase "$(INTDIR)\bit.obj"
	-@erase "$(INTDIR)\bit2.obj"
	-@erase "$(INTDIR)\bitmap256.obj"
	-@erase "$(INTDIR)\blackcat.obj"
	-@erase "$(INTDIR)\bmr.obj"
	-@erase "$(INTDIR)\bullet.obj"
	-@erase "$(INTDIR)\camera.obj"
	-@erase "$(INTDIR)\carnage.obj"
	-@erase "$(INTDIR)\chain.obj"
	-@erase "$(INTDIR)\chopper.obj"
	-@erase "$(INTDIR)\chunk.obj"
	-@erase "$(INTDIR)\cinema.obj"
	-@erase "$(INTDIR)\cop.obj"
	-@erase "$(INTDIR)\crate.obj"
	-@erase "$(INTDIR)\db.obj"
	-@erase "$(INTDIR)\dcfileio.obj"
	-@erase "$(INTDIR)\dcmemcard.obj"
	-@erase "$(INTDIR)\dcmodel.obj"
	-@erase "$(INTDIR)\dcshellutils.obj"
	-@erase "$(INTDIR)\decomp.obj"
	-@erase "$(INTDIR)\docock.obj"
	-@erase "$(INTDIR)\DXinit.obj"
	-@erase "$(INTDIR)\DXsound.obj"
	-@erase "$(INTDIR)\effects.obj"
	-@erase "$(INTDIR)\exp.obj"
	-@erase "$(INTDIR)\flash.obj"
	-@erase "$(INTDIR)\FontTools.obj"
	-@erase "$(INTDIR)\friction.obj"
	-@erase "$(INTDIR)\front.obj"
	-@erase "$(INTDIR)\hostage.obj"
	-@erase "$(INTDIR)\Image.obj"
	-@erase "$(INTDIR)\init.obj"
	-@erase "$(INTDIR)\jonah.obj"
	-@erase "$(INTDIR)\l1a3bomb.obj"
	-@erase "$(INTDIR)\l2a1lsc.obj"
	-@erase "$(INTDIR)\l5a5lsc.obj"
	-@erase "$(INTDIR)\l5a6lsc.obj"
	-@erase "$(INTDIR)\l5a7lsc.obj"
	-@erase "$(INTDIR)\l6a1lsc.obj"
	-@erase "$(INTDIR)\l6a2lsc.obj"
	-@erase "$(INTDIR)\l6a3lsc.obj"
	-@erase "$(INTDIR)\lizard.obj"
	-@erase "$(INTDIR)\lizman.obj"
	-@erase "$(INTDIR)\localtxt.obj"
	-@erase "$(INTDIR)\LThread.obj"
	-@erase "$(INTDIR)\m3d.obj"
	-@erase "$(INTDIR)\m3dcolij.obj"
	-@erase "$(INTDIR)\m3dinit.obj"
	-@erase "$(INTDIR)\m3dutils.obj"
	-@erase "$(INTDIR)\m3dzone.obj"
	-@erase "$(INTDIR)\main.obj"
	-@erase "$(INTDIR)\manipob.obj"
	-@erase "$(INTDIR)\mem.obj"
	-@erase "$(INTDIR)\mess.obj"
	-@erase "$(INTDIR)\message.obj"
	-@erase "$(INTDIR)\mj.obj"
	-@erase "$(INTDIR)\music.obj"
	-@erase "$(INTDIR)\my_bink.obj"
	-@erase "$(INTDIR)\my_debug.obj"
	-@erase "$(INTDIR)\mysterio.obj"
	-@erase "$(INTDIR)\ob.obj"
	-@erase "$(INTDIR)\pack.obj"
	-@erase "$(INTDIR)\pal.obj"
	-@erase "$(INTDIR)\panel.obj"
	-@erase "$(INTDIR)\pcdcBkup.obj"
	-@erase "$(INTDIR)\pcdcFile.obj"
	-@erase "$(INTDIR)\pcdcMem.obj"
	-@erase "$(INTDIR)\pcdcPad.obj"
	-@erase "$(INTDIR)\PCGfx.obj"
	-@erase "$(INTDIR)\PCInput.obj"
	-@erase "$(INTDIR)\PCMovie.obj"
	-@erase "$(INTDIR)\PCMusic.obj"
	-@erase "$(INTDIR)\PCShell.obj"
	-@erase "$(INTDIR)\PCTex.obj"
	-@erase "$(INTDIR)\PCTimer.obj"
	-@erase "$(INTDIR)\physics.obj"
	-@erase "$(INTDIR)\pkr.obj"
	-@erase "$(INTDIR)\platform.obj"
	-@erase "$(INTDIR)\post.obj"
	-@erase "$(INTDIR)\powerup.obj"
	-@erase "$(INTDIR)\PRE.obj"
	-@erase "$(INTDIR)\ps2card.obj"
	-@erase "$(INTDIR)\ps2funcs.obj"
	-@erase "$(INTDIR)\ps2gamefmv.obj"
	-@erase "$(INTDIR)\ps2lowsfx.obj"
	-@erase "$(INTDIR)\ps2m3d.obj"
	-@erase "$(INTDIR)\ps2pad.obj"
	-@erase "$(INTDIR)\ps2redbook.obj"
	-@erase "$(INTDIR)\pshell.obj"
	-@erase "$(INTDIR)\quat.obj"
	-@erase "$(INTDIR)\reloc.obj"
	-@erase "$(INTDIR)\reloc_g.obj"
	-@erase "$(INTDIR)\rfront.obj"
	-@erase "$(INTDIR)\rhino.obj"
	-@erase "$(INTDIR)\Sbinit.obj"
	-@erase "$(INTDIR)\scorpion.obj"
	-@erase "$(INTDIR)\screen.obj"
	-@erase "$(INTDIR)\shatter.obj"
	-@erase "$(INTDIR)\shell.obj"
	-@erase "$(INTDIR)\simby.obj"
	-@erase "$(INTDIR)\smoke.obj"
	-@erase "$(INTDIR)\spclone.obj"
	-@erase "$(INTDIR)\spid_ai0.obj"
	-@erase "$(INTDIR)\spidey.obj"
	-@erase "$(INTDIR)\SpideyDX.obj"
	-@erase "$(INTDIR)\spool.obj"
	-@erase "$(INTDIR)\stubs.obj"
	-@erase "$(INTDIR)\submarin.obj"
	-@erase "$(INTDIR)\superock.obj"
	-@erase "$(INTDIR)\SwapTriggerData.obj"
	-@erase "$(INTDIR)\switch.obj"
	-@erase "$(INTDIR)\thug.obj"
	-@erase "$(INTDIR)\torch.obj"
	-@erase "$(INTDIR)\training.obj"
	-@erase "$(INTDIR)\trig.obj"
	-@erase "$(INTDIR)\turret.obj"
	-@erase "$(INTDIR)\tweak.obj"
	-@erase "$(INTDIR)\utils.obj"
	-@erase "$(INTDIR)\validate.obj"
	-@erase "$(INTDIR)\vc60.idb"
	-@erase "$(INTDIR)\vector.obj"
	-@erase "$(INTDIR)\venom.obj"
	-@erase "$(INTDIR)\vram.obj"
	-@erase "$(INTDIR)\weapons.obj"
	-@erase "$(INTDIR)\web.obj"
	-@erase "$(INTDIR)\wire.obj"
	-@erase "$(INTDIR)\zrhinog.obj"
	-@erase "$(OUTDIR)\spider.dll"
	-@erase "$(OUTDIR)\spider.exp"
	-@erase "$(OUTDIR)\spider.lib"
	-@erase "$(OUTDIR)\spider.pdb"

"$(OUTDIR)" :
    if not exist "$(OUTDIR)/$(NULL)" mkdir "$(OUTDIR)"

CPP_PROJ=/nologo /MT /W3 /GX /O2 /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /D "_MBCS" /Fp"$(INTDIR)\spider.pch" /YX /Fo"$(INTDIR)\\" /Fd"$(INTDIR)\\" /FD /c 
MTL_PROJ=/nologo /D "_DEBUG" /mktyplib203 /win32 
BSC32=bscmake.exe
BSC32_FLAGS=/nologo /o"$(OUTDIR)\spider.bsc" 
BSC32_SBRS= \
	
LINK32=link.exe
LINK32_FLAGS=kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib odbc32.lib odbccp32.lib /nologo /dll /incremental:no /pdb:"$(OUTDIR)\spider.pdb" /debug /machine:I386 /out:"$(OUTDIR)\spider.dll" /implib:"$(OUTDIR)\spider.lib" /pdbtype:sept 
LINK32_OBJS= \
	"$(INTDIR)\ai.obj" \
	"$(INTDIR)\algebra.obj" \
	"$(INTDIR)\backgrnd.obj" \
	"$(INTDIR)\baddy.obj" \
	"$(INTDIR)\bit.obj" \
	"$(INTDIR)\bit2.obj" \
	"$(INTDIR)\bitmap256.obj" \
	"$(INTDIR)\blackcat.obj" \
	"$(INTDIR)\bmr.obj" \
	"$(INTDIR)\bullet.obj" \
	"$(INTDIR)\camera.obj" \
	"$(INTDIR)\carnage.obj" \
	"$(INTDIR)\chain.obj" \
	"$(INTDIR)\chopper.obj" \
	"$(INTDIR)\chunk.obj" \
	"$(INTDIR)\cinema.obj" \
	"$(INTDIR)\cop.obj" \
	"$(INTDIR)\crate.obj" \
	"$(INTDIR)\db.obj" \
	"$(INTDIR)\dcfileio.obj" \
	"$(INTDIR)\dcmemcard.obj" \
	"$(INTDIR)\dcmodel.obj" \
	"$(INTDIR)\dcshellutils.obj" \
	"$(INTDIR)\decomp.obj" \
	"$(INTDIR)\docock.obj" \
	"$(INTDIR)\DXinit.obj" \
	"$(INTDIR)\DXsound.obj" \
	"$(INTDIR)\effects.obj" \
	"$(INTDIR)\exp.obj" \
	"$(INTDIR)\flash.obj" \
	"$(INTDIR)\FontTools.obj" \
	"$(INTDIR)\friction.obj" \
	"$(INTDIR)\front.obj" \
	"$(INTDIR)\hostage.obj" \
	"$(INTDIR)\Image.obj" \
	"$(INTDIR)\init.obj" \
	"$(INTDIR)\jonah.obj" \
	"$(INTDIR)\l1a3bomb.obj" \
	"$(INTDIR)\l2a1lsc.obj" \
	"$(INTDIR)\l5a5lsc.obj" \
	"$(INTDIR)\l5a6lsc.obj" \
	"$(INTDIR)\l5a7lsc.obj" \
	"$(INTDIR)\l6a1lsc.obj" \
	"$(INTDIR)\l6a2lsc.obj" \
	"$(INTDIR)\l6a3lsc.obj" \
	"$(INTDIR)\lizard.obj" \
	"$(INTDIR)\lizman.obj" \
	"$(INTDIR)\localtxt.obj" \
	"$(INTDIR)\LThread.obj" \
	"$(INTDIR)\m3d.obj" \
	"$(INTDIR)\m3dcolij.obj" \
	"$(INTDIR)\m3dinit.obj" \
	"$(INTDIR)\m3dutils.obj" \
	"$(INTDIR)\m3dzone.obj" \
	"$(INTDIR)\main.obj" \
	"$(INTDIR)\manipob.obj" \
	"$(INTDIR)\mem.obj" \
	"$(INTDIR)\mess.obj" \
	"$(INTDIR)\message.obj" \
	"$(INTDIR)\mj.obj" \
	"$(INTDIR)\music.obj" \
	"$(INTDIR)\my_bink.obj" \
	"$(INTDIR)\my_debug.obj" \
	"$(INTDIR)\mysterio.obj" \
	"$(INTDIR)\ob.obj" \
	"$(INTDIR)\pack.obj" \
	"$(INTDIR)\pal.obj" \
	"$(INTDIR)\panel.obj" \
	"$(INTDIR)\pcdcBkup.obj" \
	"$(INTDIR)\pcdcFile.obj" \
	"$(INTDIR)\pcdcMem.obj" \
	"$(INTDIR)\pcdcPad.obj" \
	"$(INTDIR)\PCGfx.obj" \
	"$(INTDIR)\PCInput.obj" \
	"$(INTDIR)\PCMovie.obj" \
	"$(INTDIR)\PCMusic.obj" \
	"$(INTDIR)\PCShell.obj" \
	"$(INTDIR)\PCTex.obj" \
	"$(INTDIR)\PCTimer.obj" \
	"$(INTDIR)\physics.obj" \
	"$(INTDIR)\pkr.obj" \
	"$(INTDIR)\platform.obj" \
	"$(INTDIR)\post.obj" \
	"$(INTDIR)\powerup.obj" \
	"$(INTDIR)\PRE.obj" \
	"$(INTDIR)\ps2card.obj" \
	"$(INTDIR)\ps2funcs.obj" \
	"$(INTDIR)\ps2gamefmv.obj" \
	"$(INTDIR)\ps2lowsfx.obj" \
	"$(INTDIR)\ps2m3d.obj" \
	"$(INTDIR)\ps2pad.obj" \
	"$(INTDIR)\ps2redbook.obj" \
	"$(INTDIR)\pshell.obj" \
	"$(INTDIR)\quat.obj" \
	"$(INTDIR)\reloc.obj" \
	"$(INTDIR)\reloc_g.obj" \
	"$(INTDIR)\rfront.obj" \
	"$(INTDIR)\rhino.obj" \
	"$(INTDIR)\Sbinit.obj" \
	"$(INTDIR)\scorpion.obj" \
	"$(INTDIR)\screen.obj" \
	"$(INTDIR)\shatter.obj" \
	"$(INTDIR)\shell.obj" \
	"$(INTDIR)\simby.obj" \
	"$(INTDIR)\smoke.obj" \
	"$(INTDIR)\spclone.obj" \
	"$(INTDIR)\spid_ai0.obj" \
	"$(INTDIR)\spidey.obj" \
	"$(INTDIR)\SpideyDX.obj" \
	"$(INTDIR)\spool.obj" \
	"$(INTDIR)\stubs.obj" \
	"$(INTDIR)\submarin.obj" \
	"$(INTDIR)\superock.obj" \
	"$(INTDIR)\SwapTriggerData.obj" \
	"$(INTDIR)\switch.obj" \
	"$(INTDIR)\thug.obj" \
	"$(INTDIR)\torch.obj" \
	"$(INTDIR)\training.obj" \
	"$(INTDIR)\trig.obj" \
	"$(INTDIR)\turret.obj" \
	"$(INTDIR)\tweak.obj" \
	"$(INTDIR)\utils.obj" \
	"$(INTDIR)\validate.obj" \
	"$(INTDIR)\vector.obj" \
	"$(INTDIR)\venom.obj" \
	"$(INTDIR)\vram.obj" \
	"$(INTDIR)\weapons.obj" \
	"$(INTDIR)\web.obj" \
	"$(INTDIR)\wire.obj" \
	"$(INTDIR)\zrhinog.obj" \
	".\src\font_draw.obj"

"$(OUTDIR)\spider.dll" : "$(OUTDIR)" $(DEF_FILE) $(LINK32_OBJS)
    $(LINK32) @<<
  $(LINK32_FLAGS) $(LINK32_OBJS)
<<

!ENDIF 

{src}.c{$(INTDIR)}.obj::
   $(CPP) @<<
   $(CPP_PROJ) $< 
<<

{src}.cpp{$(INTDIR)}.obj::
   $(CPP) @<<
   $(CPP_PROJ) $< 
<<

{src}.cxx{$(INTDIR)}.obj::
   $(CPP) @<<
   $(CPP_PROJ) $< 
<<

{src}.c{$(INTDIR)}.sbr::
   $(CPP) @<<
   $(CPP_PROJ) $< 
<<

{src}.cpp{$(INTDIR)}.sbr::
   $(CPP) @<<
   $(CPP_PROJ) $< 
<<

{src}.cxx{$(INTDIR)}.sbr::
   $(CPP) @<<
   $(CPP_PROJ) $< 
<<


!IF "$(NO_EXTERNAL_DEPS)" != "1"
!IF EXISTS("spider.dep")
!INCLUDE "spider.dep"
!ELSE 
!MESSAGE Warning: cannot find "spider.dep"
!ENDIF 
!ENDIF 


!IF "$(CFG)" == "spider - Win32 Release" || "$(CFG)" == "spider - Win32 Debug"
SOURCE=.\src\ai.cpp

"$(INTDIR)\ai.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\algebra.cpp

"$(INTDIR)\algebra.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\backgrnd.cpp

"$(INTDIR)\backgrnd.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\baddy.cpp

"$(INTDIR)\baddy.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\bit.cpp

"$(INTDIR)\bit.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\bit2.cpp

"$(INTDIR)\bit2.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\bitmap256.cpp

"$(INTDIR)\bitmap256.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\blackcat.cpp

"$(INTDIR)\blackcat.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\bmr.cpp

"$(INTDIR)\bmr.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\bullet.cpp

"$(INTDIR)\bullet.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\camera.cpp

"$(INTDIR)\camera.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\carnage.cpp

"$(INTDIR)\carnage.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\chain.cpp

"$(INTDIR)\chain.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\chopper.cpp

"$(INTDIR)\chopper.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\chunk.cpp

"$(INTDIR)\chunk.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\cinema.cpp

"$(INTDIR)\cinema.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\cop.cpp

"$(INTDIR)\cop.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\crate.cpp

"$(INTDIR)\crate.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\db.cpp

"$(INTDIR)\db.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\dcfileio.cpp

"$(INTDIR)\dcfileio.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\dcmemcard.cpp

"$(INTDIR)\dcmemcard.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\dcmodel.cpp

"$(INTDIR)\dcmodel.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\dcshellutils.cpp

"$(INTDIR)\dcshellutils.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\decomp.cpp

"$(INTDIR)\decomp.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\docock.cpp

"$(INTDIR)\docock.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\DXinit.cpp

"$(INTDIR)\DXinit.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\DXsound.cpp

"$(INTDIR)\DXsound.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\effects.cpp

"$(INTDIR)\effects.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\exp.cpp

"$(INTDIR)\exp.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\flash.cpp

"$(INTDIR)\flash.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\FontTools.cpp

"$(INTDIR)\FontTools.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\friction.cpp

"$(INTDIR)\friction.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\front.cpp

"$(INTDIR)\front.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\hostage.cpp

"$(INTDIR)\hostage.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\Image.cpp

"$(INTDIR)\Image.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\init.cpp

"$(INTDIR)\init.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\jonah.cpp

"$(INTDIR)\jonah.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\l1a3bomb.cpp

"$(INTDIR)\l1a3bomb.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\l2a1lsc.cpp

"$(INTDIR)\l2a1lsc.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\l5a5lsc.cpp

"$(INTDIR)\l5a5lsc.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\l5a6lsc.cpp

"$(INTDIR)\l5a6lsc.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\l5a7lsc.cpp

"$(INTDIR)\l5a7lsc.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\l6a1lsc.cpp

"$(INTDIR)\l6a1lsc.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\l6a2lsc.cpp

"$(INTDIR)\l6a2lsc.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\l6a3lsc.cpp

"$(INTDIR)\l6a3lsc.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\lizard.cpp

"$(INTDIR)\lizard.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\lizman.cpp

"$(INTDIR)\lizman.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\localtxt.cpp

"$(INTDIR)\localtxt.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\LThread.cpp

"$(INTDIR)\LThread.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\m3d.cpp

"$(INTDIR)\m3d.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\m3dcolij.cpp

"$(INTDIR)\m3dcolij.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\m3dinit.cpp

"$(INTDIR)\m3dinit.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\m3dutils.cpp

"$(INTDIR)\m3dutils.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\m3dzone.cpp

"$(INTDIR)\m3dzone.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\main.cpp

"$(INTDIR)\main.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\manipob.cpp

"$(INTDIR)\manipob.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\mem.cpp

"$(INTDIR)\mem.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\mess.cpp

"$(INTDIR)\mess.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\message.cpp

"$(INTDIR)\message.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\mj.cpp

"$(INTDIR)\mj.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\music.cpp

"$(INTDIR)\music.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\my_bink.cpp

"$(INTDIR)\my_bink.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\my_debug.cpp

"$(INTDIR)\my_debug.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\mysterio.cpp

"$(INTDIR)\mysterio.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\ob.cpp

"$(INTDIR)\ob.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\pack.cpp

"$(INTDIR)\pack.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\pal.cpp

"$(INTDIR)\pal.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\panel.cpp

"$(INTDIR)\panel.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\pcdcBkup.cpp

"$(INTDIR)\pcdcBkup.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\pcdcFile.cpp

"$(INTDIR)\pcdcFile.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\pcdcMem.cpp

"$(INTDIR)\pcdcMem.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\pcdcPad.cpp

"$(INTDIR)\pcdcPad.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\PCGfx.cpp

"$(INTDIR)\PCGfx.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\PCInput.cpp

"$(INTDIR)\PCInput.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\PCMovie.cpp

"$(INTDIR)\PCMovie.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\PCMusic.cpp

"$(INTDIR)\PCMusic.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\PCShell.cpp

"$(INTDIR)\PCShell.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\PCTex.cpp

"$(INTDIR)\PCTex.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\PCTimer.cpp

"$(INTDIR)\PCTimer.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\physics.cpp

"$(INTDIR)\physics.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\pkr.cpp

"$(INTDIR)\pkr.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\platform.cpp

"$(INTDIR)\platform.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\post.cpp

"$(INTDIR)\post.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\powerup.cpp

"$(INTDIR)\powerup.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\PRE.cpp

"$(INTDIR)\PRE.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\ps2card.cpp

"$(INTDIR)\ps2card.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\ps2funcs.cpp

"$(INTDIR)\ps2funcs.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\ps2gamefmv.cpp

"$(INTDIR)\ps2gamefmv.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\ps2lowsfx.cpp

"$(INTDIR)\ps2lowsfx.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\ps2m3d.cpp

"$(INTDIR)\ps2m3d.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\ps2pad.cpp

"$(INTDIR)\ps2pad.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\ps2redbook.cpp

"$(INTDIR)\ps2redbook.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\pshell.cpp

"$(INTDIR)\pshell.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\quat.cpp

"$(INTDIR)\quat.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\reloc.cpp

"$(INTDIR)\reloc.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\reloc_g.cpp

"$(INTDIR)\reloc_g.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\rfront.cpp

"$(INTDIR)\rfront.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\rhino.cpp

"$(INTDIR)\rhino.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\Sbinit.cpp

"$(INTDIR)\Sbinit.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\scorpion.cpp

"$(INTDIR)\scorpion.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\screen.cpp

"$(INTDIR)\screen.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\shatter.cpp

"$(INTDIR)\shatter.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\shell.cpp

"$(INTDIR)\shell.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\simby.cpp

"$(INTDIR)\simby.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\smoke.cpp

"$(INTDIR)\smoke.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\spclone.cpp

"$(INTDIR)\spclone.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\spid_ai0.cpp

"$(INTDIR)\spid_ai0.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\spidey.cpp

"$(INTDIR)\spidey.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\SpideyDX.cpp

"$(INTDIR)\SpideyDX.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\spool.cpp

"$(INTDIR)\spool.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\stubs.cpp

"$(INTDIR)\stubs.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\submarin.cpp

"$(INTDIR)\submarin.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\superock.cpp

"$(INTDIR)\superock.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\SwapTriggerData.cpp

"$(INTDIR)\SwapTriggerData.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\switch.cpp

"$(INTDIR)\switch.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\thug.cpp

"$(INTDIR)\thug.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\torch.cpp

"$(INTDIR)\torch.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\training.cpp

"$(INTDIR)\training.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\trig.cpp

"$(INTDIR)\trig.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\turret.cpp

"$(INTDIR)\turret.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\tweak.cpp

"$(INTDIR)\tweak.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\utils.cpp

"$(INTDIR)\utils.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\validate.cpp

"$(INTDIR)\validate.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\vector.cpp

"$(INTDIR)\vector.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\venom.cpp

"$(INTDIR)\venom.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\vram.cpp

"$(INTDIR)\vram.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\weapons.cpp

"$(INTDIR)\weapons.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\web.cpp

"$(INTDIR)\web.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\wire.cpp

"$(INTDIR)\wire.obj" : $(SOURCE) "$(INTDIR)"


SOURCE=.\src\zrhinog.cpp

"$(INTDIR)\zrhinog.obj" : $(SOURCE) "$(INTDIR)"



!ENDIF 

