@echo off
setlocal
cd /d "%~dp0"
if not defined VCToolsInstallDir (
    for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
)
if not defined VCToolsInstallDir exit /b 1
if not exist build mkdir build
if not exist dist mkdir dist
set "GAME=%~1"
if not defined GAME if defined VAMPIRE_PARTY_DIR set "GAME=%VAMPIRE_PARTY_DIR%"
set "MH=third_party\minhook"
set "OPTS=/nologo /std:c++20 /utf-8 /EHsc /O2 /MT /W4 /wd4191 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS /Isrc /I%MH%\include"
set "SOURCES=src\party.cpp src\network.cpp src\steam.cpp src\menus.cpp src\hud.cpp src\settings.cpp src\sim.cpp src\arena.cpp src\stageprops.cpp src\unity.cpp src\cheer.cpp src\celebration.cpp"
set "OBJECTS=build\party.obj build\network.obj build\steam.obj build\menus.obj build\hud.obj build\settings.obj build\sim.obj build\arena.obj build\stageprops.obj build\unity.obj build\buffer.obj build\hook.obj build\trampoline.obj build\hde64.obj build\cheer.obj build\celebration.obj build\celebration.res"
set "ART="
if exist "assets\Haru_Urara_Umamusume.png" set "ART=/d VP_WITH_ART"
rc /nologo %ART% /fo build\celebration.res src\celebration.rc || exit /b 1
cl /nologo /O2 /MT /c /Fobuild\ %MH%\src\buffer.c %MH%\src\hook.c %MH%\src\trampoline.c %MH%\src\hde\hde64.c || exit /b 1
cl %OPTS% /MP /c /Fobuild\ %SOURCES% || exit /b 1
cl %OPTS% /DVP_VERIFY /Fobuild\verify.obj /Febuild\verify.exe src\mod.cpp %OBJECTS% user32.lib || exit /b 1
if defined GAME (
    build\verify.exe "%GAME%" || exit /b 1
) else (
    echo No game path supplied. Skipping verification against the installed game.
)
for %%T in (tests\*_test.cpp) do (
    cl %OPTS% /DVP_UNIT_TEST /Fobuild\%%~nT.obj /Febuild\%%~nT.exe %%T || exit /b 1
    build\%%~nT.exe || exit /b 1
)
cl %OPTS% /c /Fobuild\mod.obj src\mod.cpp || exit /b 1
link /nologo /dll /out:build\PartyExpanded.asi /implib:build\PartyExpanded.lib build\mod.obj %OBJECTS% user32.lib || exit /b 1
echo Built build\PartyExpanded.asi
call tools\build-launcher.cmd || exit /b 1
if /i "%~2"=="playtest" (
    cl %OPTS% /DVP_PLAYTEST /c /Fobuild\modtest.obj src\mod.cpp || exit /b 1
    cl %OPTS% /DVP_PLAYTEST /c /Fobuild\playtest.obj tests\playtest.cpp || exit /b 1
    link /nologo /dll /out:build\Playtest.asi /implib:build\Playtest.lib build\modtest.obj build\playtest.obj %OBJECTS:build\network.obj=% user32.lib || exit /b 1
)
