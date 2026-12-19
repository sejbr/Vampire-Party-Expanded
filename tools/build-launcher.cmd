@echo off
setlocal
cd /d "%~dp0.."
set "CSC=%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
if not exist "%CSC%" (
    echo The launcher needs the Windows .NET Framework 4.8 compiler.
    exit /b 1
)
if not exist build mkdir build
set "FLAGS=/nologo /codepage:65001 /optimize+ /platform:x64 /r:System.Windows.Forms.dll /r:System.Drawing.dll /r:System.Net.Http.dll /r:System.Runtime.Serialization.dll /r:System.Xml.dll /r:System.IO.Compression.dll"
set "CS=src\Launcher.cs src\UpdateFeed.cs src\UpdateInstall.cs"
"%CSC%" %FLAGS% /target:winexe /out:build\PartyExpandedLauncher.exe %CS% || exit /b 1
"%CSC%" %FLAGS% /target:exe /main:PartyExpanded.LauncherTests /out:build\LauncherTests.exe %CS% tests\LauncherTests.cs tests\UpdateFeedTests.cs tests\UpdateInstallTests.cs || exit /b 1
build\LauncherTests.exe || exit /b 1
echo Built build\PartyExpandedLauncher.exe
