@echo off
rem Build and test @pocketkit/win32-x64 on Windows, from a copy of the committed tree (git archive).
rem Needs Python (py), Node.js, Visual Studio 2022 or its Build Tools (C++), and MSYS2's MinGW gcc in
rem C:\msys64\mingw64 (or set MINGW_BIN). Run from anywhere:  pocketkit\scripts\release\build-windows.cmd
rem Leaves pocketkit\npm\win32-x64\pocketkit-win32-x64-<version>.tgz.
setlocal
set ROOT=%~dp0..\..\..
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set VS=%%i
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not defined MINGW_BIN set MINGW_BIN=C:\msys64\mingw64\bin
cd /d %ROOT%
py pocketkit\scripts\build_native.py || exit /b 2
node pocketkit\scripts\platforms.mjs || exit /b 3
set B=%CD%\pocketkit\npm\win32-x64\bin
set PATH=%B%;%PATH%
set POCKET_PKFORTH=%B%\pkforth.exe
set POCKET_Z80ASM=%B%\z88dk-z80asm.exe
set POCKET_RT850=%B%\rt850.exe
cd pocketkit
call npm install --no-audit --no-fund || exit /b 4
call npm test || exit /b 5
cd npm\win32-x64
call npm pack || exit /b 6
