@echo off
rem Builds GrayScott.exe (Debug and Release) with the Visual Studio C++ toolchain.
rem Usage: build.cmd [Debug|Release]   (no argument builds both)
rem Outputs: bin\Debug\GrayScott.exe and bin\Release\GrayScott.exe
rem Intermediates: obj\<Configuration>\
setlocal
set "ROOT=%~dp0"
set "ROOT=%ROOT:~0,-1%"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS (echo Visual Studio C++ tools not found & exit /b 1)
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1

set "SRC=%ROOT%\src"
set SOURCES="%SRC%\main.cpp" "%SRC%\gl\*.cpp" "%SRC%\render\*.cpp" "%SRC%\sim\*.cpp" "%SRC%\core\*.cpp" "%SRC%\ui\*.cpp" "%SRC%\app\*.cpp" "%SRC%\saver\*.cpp"

set "CFG=%~1"
if /i "%CFG%"=="Debug"   (call :build Debug "/Od /Zi /MDd /D_DEBUG /RTC1" "" & exit /b)
if /i "%CFG%"=="Release" (call :build Release "/O2 /MD /DNDEBUG /GL" "/LTCG" & exit /b)
call :build Debug "/Od /Zi /MDd /D_DEBUG /RTC1" "" || exit /b 1
call :build Release "/O2 /MD /DNDEBUG /GL" "/LTCG" || exit /b 1
exit /b 0

:build
set "OUT=%ROOT%\bin\%1"
set "OBJ=%ROOT%\obj\%1"
if not exist "%OUT%" mkdir "%OUT%"
if not exist "%OBJ%" mkdir "%OBJ%"
cl /nologo /std:c++17 /utf-8 /EHsc /W4 /MP /DUNICODE /D_UNICODE /I"%SRC%" %~2 /Fo"%OBJ%\\" /Fd"%OBJ%\\" %SOURCES% /Fe"%OUT%\GrayScott.exe" /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /PDB:"%OBJ%\GrayScott.pdb" %~3 || exit /b 1
echo Built %1: %OUT%\GrayScott.exe
exit /b 0
