# Microsoft Developer Studio Project File - Name="spider" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 6.00
# ** DO NOT EDIT **

# TARGTYPE "Win32 (x86) Dynamic-Link Library" 0x0102

CFG=spider - Win32 Debug
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "spider.mak".
!MESSAGE 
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

# Begin Project
# PROP AllowPerConfigDependencies 0
# PROP Scc_ProjName ""
# PROP Scc_LocalPath ""
CPP=cl.exe
MTL=midl.exe
RSC=rc.exe

!IF  "$(CFG)" == "spider - Win32 Release"

# PROP BASE Use_MFC 0
# PROP BASE Use_Debug_Libraries 0
# PROP BASE Output_Dir "Release"
# PROP BASE Intermediate_Dir "Release"
# PROP BASE Target_Dir ""
# PROP Use_MFC 0
# PROP Use_Debug_Libraries 0
# PROP Output_Dir "Release"
# PROP Intermediate_Dir "Release"
# PROP Ignore_Export_Lib 0
# PROP Target_Dir ""
# ADD BASE CPP /nologo /W3 /GX /O2 /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /D "_MBCS" /YX /FD /c
# ADD CPP /nologo /MT /W3 /GX /O2 /Op /Ob2 /I "directx\include" /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /D "_MBCS" /YX /FD /c
# ADD BASE MTL /nologo /D "NDEBUG" /mktyplib203 /win32
# ADD MTL /nologo /D "NDEBUG" /mktyplib203 /win32
# ADD BASE RSC /l 0x409 /d "NDEBUG"
# ADD RSC /l 0x409 /d "NDEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib odbc32.lib odbccp32.lib /nologo /dll /machine:I386
# ADD LINK32 kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib odbc32.lib odbccp32.lib zlib.lib winmm.lib dinput8.lib dxguid.lib dsound.lib ddraw.lib /nologo /dll /machine:I386 /libpath:"directx\lib" /libpath:"lib"

!ELSEIF  "$(CFG)" == "spider - Win32 Debug"

# PROP BASE Use_MFC 0
# PROP BASE Use_Debug_Libraries 1
# PROP BASE Output_Dir "Debug"
# PROP BASE Intermediate_Dir "Debug"
# PROP BASE Target_Dir ""
# PROP Use_MFC 0
# PROP Use_Debug_Libraries 1
# PROP Output_Dir "Debug"
# PROP Intermediate_Dir "Debug"
# PROP Ignore_Export_Lib 0
# PROP Target_Dir ""
# ADD BASE CPP /nologo /W3 /Gm /GX /ZI /Od /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /D "_MBCS" /YX /FD /GZ /c
# ADD CPP /nologo /MT /W3 /GX /O2 /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /D "_MBCS" /YX /FD /c
# ADD BASE MTL /nologo /D "_DEBUG" /mktyplib203 /win32
# ADD MTL /nologo /D "_DEBUG" /mktyplib203 /win32
# ADD BASE RSC /l 0x409 /d "_DEBUG"
# ADD RSC /l 0x409 /d "_DEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib odbc32.lib odbccp32.lib /nologo /dll /debug /machine:I386 /pdbtype:sept
# ADD LINK32 kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib odbc32.lib odbccp32.lib /nologo /dll /incremental:no /debug /machine:I386 /pdbtype:sept

!ENDIF 

# Begin Target

# Name "spider - Win32 Release"
# Name "spider - Win32 Debug"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=.\src\ai.cpp
# End Source File
# Begin Source File

SOURCE=.\src\algebra.cpp
# End Source File
# Begin Source File

SOURCE=.\src\backgrnd.cpp
# End Source File
# Begin Source File

SOURCE=.\src\baddy.cpp
# End Source File
# Begin Source File

SOURCE=.\src\bit.cpp
# End Source File
# Begin Source File

SOURCE=.\src\bit2.cpp
# End Source File
# Begin Source File

SOURCE=.\src\bitmap256.cpp
# End Source File
# Begin Source File

SOURCE=.\src\blackcat.cpp
# End Source File
# Begin Source File

SOURCE=.\src\bmr.cpp
# End Source File
# Begin Source File

SOURCE=.\src\bullet.cpp
# End Source File
# Begin Source File

SOURCE=.\src\camera.cpp
# End Source File
# Begin Source File

SOURCE=.\src\carnage.cpp
# End Source File
# Begin Source File

SOURCE=.\src\chain.cpp
# End Source File
# Begin Source File

SOURCE=.\src\chopper.cpp
# End Source File
# Begin Source File

SOURCE=.\src\chunk.cpp
# End Source File
# Begin Source File

SOURCE=.\src\cinema.cpp
# End Source File
# Begin Source File

SOURCE=.\src\cop.cpp
# End Source File
# Begin Source File

SOURCE=.\src\crate.cpp
# End Source File
# Begin Source File

SOURCE=.\src\db.cpp
# End Source File
# Begin Source File

SOURCE=.\src\dcfileio.cpp
# End Source File
# Begin Source File

SOURCE=.\src\dcmemcard.cpp
# End Source File
# Begin Source File

SOURCE=.\src\dcmodel.cpp
# End Source File
# Begin Source File

SOURCE=.\src\dcshellutils.cpp
# End Source File
# Begin Source File

SOURCE=.\src\decomp.cpp
# End Source File
# Begin Source File

SOURCE=.\src\docock.cpp
# End Source File
# Begin Source File

SOURCE=.\src\DXinit.cpp
# End Source File
# Begin Source File

SOURCE=.\src\DXsound.cpp
# End Source File
# Begin Source File

SOURCE=.\src\effects.cpp
# End Source File
# Begin Source File

SOURCE=.\src\exp.cpp
# End Source File
# Begin Source File

SOURCE=.\src\flash.cpp
# End Source File
# Begin Source File

SOURCE=.\src\FontTools.cpp
# End Source File
# Begin Source File

SOURCE=.\src\friction.cpp
# End Source File
# Begin Source File

SOURCE=.\src\front.cpp
# End Source File
# Begin Source File

SOURCE=.\src\hostage.cpp
# End Source File
# Begin Source File

SOURCE=.\src\Image.cpp
# End Source File
# Begin Source File

SOURCE=.\src\init.cpp
# End Source File
# Begin Source File

SOURCE=.\src\jonah.cpp
# End Source File
# Begin Source File

SOURCE=.\src\l1a3bomb.cpp
# End Source File
# Begin Source File

SOURCE=.\src\l2a1lsc.cpp
# End Source File
# Begin Source File

SOURCE=.\src\l5a5lsc.cpp
# End Source File
# Begin Source File

SOURCE=.\src\l5a6lsc.cpp
# End Source File
# Begin Source File

SOURCE=.\src\l5a7lsc.cpp
# End Source File
# Begin Source File

SOURCE=.\src\l6a1lsc.cpp
# End Source File
# Begin Source File

SOURCE=.\src\l6a2lsc.cpp
# End Source File
# Begin Source File

SOURCE=.\src\l6a3lsc.cpp
# End Source File
# Begin Source File

SOURCE=.\src\lizard.cpp
# End Source File
# Begin Source File

SOURCE=.\src\lizman.cpp
# End Source File
# Begin Source File

SOURCE=.\src\localtxt.cpp
# End Source File
# Begin Source File

SOURCE=.\src\LThread.cpp
# End Source File
# Begin Source File

SOURCE=.\src\m3d.cpp
# End Source File
# Begin Source File

SOURCE=.\src\m3dcolij.cpp
# End Source File
# Begin Source File

SOURCE=.\src\m3dinit.cpp
# End Source File
# Begin Source File

SOURCE=.\src\m3dutils.cpp
# End Source File
# Begin Source File

SOURCE=.\src\m3dzone.cpp
# End Source File
# Begin Source File

SOURCE=.\src\main.cpp
# End Source File
# Begin Source File

SOURCE=.\src\manipob.cpp
# End Source File
# Begin Source File

SOURCE=.\src\mem.cpp
# End Source File
# Begin Source File

SOURCE=.\src\mess.cpp
# End Source File
# Begin Source File

SOURCE=.\src\message.cpp
# End Source File
# Begin Source File

SOURCE=.\src\mj.cpp
# End Source File
# Begin Source File

SOURCE=.\src\music.cpp
# End Source File
# Begin Source File

SOURCE=.\src\my_bink.cpp
# End Source File
# Begin Source File

SOURCE=.\src\my_debug.cpp
# End Source File
# Begin Source File

SOURCE=.\src\mysterio.cpp
# End Source File
# Begin Source File

SOURCE=.\src\ob.cpp
# End Source File
# Begin Source File

SOURCE=.\src\pack.cpp
# End Source File
# Begin Source File

SOURCE=.\src\pal.cpp
# End Source File
# Begin Source File

SOURCE=.\src\panel.cpp
# End Source File
# Begin Source File

SOURCE=.\src\pcdcBkup.cpp
# End Source File
# Begin Source File

SOURCE=.\src\pcdcFile.cpp
# End Source File
# Begin Source File

SOURCE=.\src\pcdcMem.cpp
# End Source File
# Begin Source File

SOURCE=.\src\pcdcPad.cpp
# End Source File
# Begin Source File

SOURCE=.\src\PCGfx.cpp
# End Source File
# Begin Source File

SOURCE=.\src\PCInput.cpp
# End Source File
# Begin Source File

SOURCE=.\src\PCMovie.cpp
# End Source File
# Begin Source File

SOURCE=.\src\PCMusic.cpp
# End Source File
# Begin Source File

SOURCE=.\src\PCShell.cpp
# End Source File
# Begin Source File

SOURCE=.\src\PCTex.cpp
# End Source File
# Begin Source File

SOURCE=.\src\PCTimer.cpp
# End Source File
# Begin Source File

SOURCE=.\src\physics.cpp
# End Source File
# Begin Source File

SOURCE=.\src\pkr.cpp
# End Source File
# Begin Source File

SOURCE=.\src\platform.cpp
# End Source File
# Begin Source File

SOURCE=.\src\post.cpp
# End Source File
# Begin Source File

SOURCE=.\src\powerup.cpp
# End Source File
# Begin Source File

SOURCE=.\src\PRE.cpp
# End Source File
# Begin Source File

SOURCE=.\src\ps2card.cpp
# End Source File
# Begin Source File

SOURCE=.\src\ps2funcs.cpp
# End Source File
# Begin Source File

SOURCE=.\src\ps2gamefmv.cpp
# End Source File
# Begin Source File

SOURCE=.\src\ps2lowsfx.cpp
# End Source File
# Begin Source File

SOURCE=.\src\ps2m3d.cpp
# End Source File
# Begin Source File

SOURCE=.\src\ps2pad.cpp
# End Source File
# Begin Source File

SOURCE=.\src\ps2redbook.cpp
# End Source File
# Begin Source File

SOURCE=.\src\pshell.cpp
# End Source File
# Begin Source File

SOURCE=.\src\quat.cpp
# End Source File
# Begin Source File

SOURCE=.\src\reloc.cpp
# End Source File
# Begin Source File

SOURCE=.\src\reloc_g.cpp
# End Source File
# Begin Source File

SOURCE=.\src\rfront.cpp
# End Source File
# Begin Source File

SOURCE=.\src\rhino.cpp
# End Source File
# Begin Source File

SOURCE=.\src\Sbinit.cpp
# End Source File
# Begin Source File

SOURCE=.\src\scorpion.cpp
# End Source File
# Begin Source File

SOURCE=.\src\screen.cpp
# End Source File
# Begin Source File

SOURCE=.\src\shatter.cpp
# End Source File
# Begin Source File

SOURCE=.\src\shell.cpp
# End Source File
# Begin Source File

SOURCE=.\src\simby.cpp
# End Source File
# Begin Source File

SOURCE=.\src\smoke.cpp
# End Source File
# Begin Source File

SOURCE=.\src\spclone.cpp
# End Source File
# Begin Source File

SOURCE=.\src\spid_ai0.cpp
# End Source File
# Begin Source File

SOURCE=.\src\spidey.cpp
# End Source File
# Begin Source File

SOURCE=.\src\SpideyDX.cpp
# End Source File
# Begin Source File

SOURCE=.\src\spool.cpp
# End Source File
# Begin Source File

SOURCE=.\src\stubs.cpp
# End Source File
# Begin Source File

SOURCE=.\src\submarin.cpp
# End Source File
# Begin Source File

SOURCE=.\src\superock.cpp
# End Source File
# Begin Source File

SOURCE=.\src\SwapTriggerData.cpp
# End Source File
# Begin Source File

SOURCE=.\src\switch.cpp
# End Source File
# Begin Source File

SOURCE=.\src\thug.cpp
# End Source File
# Begin Source File

SOURCE=.\src\torch.cpp
# End Source File
# Begin Source File

SOURCE=.\src\training.cpp
# End Source File
# Begin Source File

SOURCE=.\src\trig.cpp
# End Source File
# Begin Source File

SOURCE=.\src\turret.cpp
# End Source File
# Begin Source File

SOURCE=.\src\tweak.cpp
# End Source File
# Begin Source File

SOURCE=.\src\utils.cpp
# End Source File
# Begin Source File

SOURCE=.\src\validate.cpp
# End Source File
# Begin Source File

SOURCE=.\src\vector.cpp
# End Source File
# Begin Source File

SOURCE=.\src\venom.cpp
# End Source File
# Begin Source File

SOURCE=.\src\vram.cpp
# End Source File
# Begin Source File

SOURCE=.\src\weapons.cpp
# End Source File
# Begin Source File

SOURCE=.\src\web.cpp
# End Source File
# Begin Source File

SOURCE=.\src\wire.cpp
# End Source File
# Begin Source File

SOURCE=.\src\zrhinog.cpp
# End Source File
# Begin Source File

SOURCE=.\src\font_draw.obj
# End Source File
# End Group
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# Begin Source File

SOURCE=.\src\ai.h
# End Source File
# Begin Source File

SOURCE=.\src\algebra.h
# End Source File
# Begin Source File

SOURCE=.\src\backgrnd.h
# End Source File
# Begin Source File

SOURCE=.\src\baddy.h
# End Source File
# Begin Source File

SOURCE=.\src\bit.h
# End Source File
# Begin Source File

SOURCE=.\src\bit2.h
# End Source File
# Begin Source File

SOURCE=.\src\bitmap256.h
# End Source File
# Begin Source File

SOURCE=.\src\blackcat.h
# End Source File
# Begin Source File

SOURCE=.\src\bmr.h
# End Source File
# Begin Source File

SOURCE=.\src\bullet.h
# End Source File
# Begin Source File

SOURCE=.\src\camera.h
# End Source File
# Begin Source File

SOURCE=.\src\carnage.h
# End Source File
# Begin Source File

SOURCE=.\src\chain.h
# End Source File
# Begin Source File

SOURCE=.\src\chopper.h
# End Source File
# Begin Source File

SOURCE=.\src\chunk.h
# End Source File
# Begin Source File

SOURCE=.\src\cinema.h
# End Source File
# Begin Source File

SOURCE=.\src\cop.h
# End Source File
# Begin Source File

SOURCE=.\src\crate.h
# End Source File
# Begin Source File

SOURCE=.\src\db.h
# End Source File
# Begin Source File

SOURCE=.\src\dcfileio.h
# End Source File
# Begin Source File

SOURCE=.\src\dcmemcard.h
# End Source File
# Begin Source File

SOURCE=.\src\dcmodel.h
# End Source File
# Begin Source File

SOURCE=.\src\dcshellutils.h
# End Source File
# Begin Source File

SOURCE=.\src\decomp.h
# End Source File
# Begin Source File

SOURCE=.\src\docock.h
# End Source File
# Begin Source File

SOURCE=.\src\DXinit.h
# End Source File
# Begin Source File

SOURCE=.\src\DXsound.h
# End Source File
# Begin Source File

SOURCE=.\src\effects.h
# End Source File
# Begin Source File

SOURCE=.\src\exp.h
# End Source File
# Begin Source File

SOURCE=.\src\export.h
# End Source File
# Begin Source File

SOURCE=.\src\flash.h
# End Source File
# Begin Source File

SOURCE=.\src\FontTools.h
# End Source File
# Begin Source File

SOURCE=.\src\friction.h
# End Source File
# Begin Source File

SOURCE=.\src\front.h
# End Source File
# Begin Source File

SOURCE=.\src\hostage.h
# End Source File
# Begin Source File

SOURCE=.\src\Image.h
# End Source File
# Begin Source File

SOURCE=.\src\init.h
# End Source File
# Begin Source File

SOURCE=.\src\jonah.h
# End Source File
# Begin Source File

SOURCE=.\src\l1a3bomb.h
# End Source File
# Begin Source File

SOURCE=.\src\l2a1lsc.h
# End Source File
# Begin Source File

SOURCE=.\src\l5a5lsc.h
# End Source File
# Begin Source File

SOURCE=.\src\l5a6lsc.h
# End Source File
# Begin Source File

SOURCE=.\src\l5a7lsc.h
# End Source File
# Begin Source File

SOURCE=.\src\l6a1lsc.h
# End Source File
# Begin Source File

SOURCE=.\src\l6a2lsc.h
# End Source File
# Begin Source File

SOURCE=.\src\l6a3lsc.h
# End Source File
# Begin Source File

SOURCE=.\src\lizard.h
# End Source File
# Begin Source File

SOURCE=.\src\lizman.h
# End Source File
# Begin Source File

SOURCE=.\src\localtxt.h
# End Source File
# Begin Source File

SOURCE=.\src\LThread.h
# End Source File
# Begin Source File

SOURCE=.\src\m3d.h
# End Source File
# Begin Source File

SOURCE=.\src\m3dcolij.h
# End Source File
# Begin Source File

SOURCE=.\src\m3dinit.h
# End Source File
# Begin Source File

SOURCE=.\src\m3dutils.h
# End Source File
# Begin Source File

SOURCE=.\src\m3dzone.h
# End Source File
# Begin Source File

SOURCE=.\src\main.h
# End Source File
# Begin Source File

SOURCE=.\src\manipob.h
# End Source File
# Begin Source File

SOURCE=.\src\mem.h
# End Source File
# Begin Source File

SOURCE=.\src\mess.h
# End Source File
# Begin Source File

SOURCE=.\src\message.h
# End Source File
# Begin Source File

SOURCE=.\src\mj.h
# End Source File
# Begin Source File

SOURCE=.\src\music.h
# End Source File
# Begin Source File

SOURCE=.\src\my_assert.h
# End Source File
# Begin Source File

SOURCE=.\src\my_bink.h
# End Source File
# Begin Source File

SOURCE=.\src\my_patch.h
# End Source File
# Begin Source File

SOURCE=.\src\mysterio.h
# End Source File
# Begin Source File

SOURCE=.\src\ob.h
# End Source File
# Begin Source File

SOURCE=.\src\pack.h
# End Source File
# Begin Source File

SOURCE=.\src\pal.h
# End Source File
# Begin Source File

SOURCE=.\src\panel.h
# End Source File
# Begin Source File

SOURCE=.\src\pcdcBkup.h
# End Source File
# Begin Source File

SOURCE=.\src\pcdcFile.h
# End Source File
# Begin Source File

SOURCE=.\src\pcdcMem.h
# End Source File
# Begin Source File

SOURCE=.\src\pcdcPad.h
# End Source File
# Begin Source File

SOURCE=.\src\PCGfx.h
# End Source File
# Begin Source File

SOURCE=.\src\PCInput.h
# End Source File
# Begin Source File

SOURCE=.\src\PCMovie.h
# End Source File
# Begin Source File

SOURCE=.\src\PCMusic.h
# End Source File
# Begin Source File

SOURCE=.\src\PCShell.h
# End Source File
# Begin Source File

SOURCE=.\src\PCTex.h
# End Source File
# Begin Source File

SOURCE=.\src\PCTimer.h
# End Source File
# Begin Source File

SOURCE=.\src\physics.h
# End Source File
# Begin Source File

SOURCE=.\src\pkr.h
# End Source File
# Begin Source File

SOURCE=.\src\platform.h
# End Source File
# Begin Source File

SOURCE=.\src\post.h
# End Source File
# Begin Source File

SOURCE=.\src\powerup.h
# End Source File
# Begin Source File

SOURCE=.\src\PRE.h
# End Source File
# Begin Source File

SOURCE=.\src\ps2card.h
# End Source File
# Begin Source File

SOURCE=.\src\ps2funcs.h
# End Source File
# Begin Source File

SOURCE=.\src\ps2gamefmv.h
# End Source File
# Begin Source File

SOURCE=.\src\ps2lowsfx.h
# End Source File
# Begin Source File

SOURCE=.\src\ps2m3d.h
# End Source File
# Begin Source File

SOURCE=.\src\ps2pad.h
# End Source File
# Begin Source File

SOURCE=.\src\ps2redbook.h
# End Source File
# Begin Source File

SOURCE=.\src\pshell.h
# End Source File
# Begin Source File

SOURCE=.\src\quat.h
# End Source File
# Begin Source File

SOURCE=.\src\reloc.h
# End Source File
# Begin Source File

SOURCE=.\src\reloc_g.h
# End Source File
# Begin Source File

SOURCE=.\src\rfront.h
# End Source File
# Begin Source File

SOURCE=.\src\rhino.h
# End Source File
# Begin Source File

SOURCE=.\src\runtime_version.h
# End Source File
# Begin Source File

SOURCE=.\src\Sbinit.h
# End Source File
# Begin Source File

SOURCE=.\src\scorpion.h
# End Source File
# Begin Source File

SOURCE=.\src\screen.h
# End Source File
# Begin Source File

SOURCE=.\src\shatter.h
# End Source File
# Begin Source File

SOURCE=.\src\shell.h
# End Source File
# Begin Source File

SOURCE=.\src\simby.h
# End Source File
# Begin Source File

SOURCE=.\src\smoke.h
# End Source File
# Begin Source File

SOURCE=.\src\spclone.h
# End Source File
# Begin Source File

SOURCE=.\src\spid_ai0.h
# End Source File
# Begin Source File

SOURCE=.\src\spidey.h
# End Source File
# Begin Source File

SOURCE=.\src\SpideyDX.h
# End Source File
# Begin Source File

SOURCE=.\src\spool.h
# End Source File
# Begin Source File

SOURCE=.\src\stateflags.h
# End Source File
# Begin Source File

SOURCE=.\src\submarin.h
# End Source File
# Begin Source File

SOURCE=.\src\superock.h
# End Source File
# Begin Source File

SOURCE=.\src\texture.h
# End Source File
# Begin Source File

SOURCE=.\src\thug.h
# End Source File
# Begin Source File

SOURCE=.\src\torch.h
# End Source File
# Begin Source File

SOURCE=.\src\trig.h
# End Source File
# Begin Source File

SOURCE=.\src\turret.h
# End Source File
# Begin Source File

SOURCE=.\src\utils.h
# End Source File
# Begin Source File

SOURCE=.\src\validate.h
# End Source File
# Begin Source File

SOURCE=.\src\vector.h
# End Source File
# Begin Source File

SOURCE=.\src\venom.h
# End Source File
# Begin Source File

SOURCE=.\src\vram.h
# End Source File
# Begin Source File

SOURCE=.\src\web.h
# End Source File
# Begin Source File

SOURCE=.\src\wire.h
# End Source File
# End Group
# Begin Group "Resource Files"

# PROP Default_Filter "ico;cur;bmp;dlg;rc2;rct;bin;rgs;gif;jpg;jpeg;jpe"
# End Group
# End Target
# End Project
