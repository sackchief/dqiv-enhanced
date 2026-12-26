@echo off
rem DQIV Enhanced: turns your own Dragon Quest IV DS ROM into the PC game. Double-click this.
rem The first time it gets the free MSYS2 build tools if they're missing (DQIX Enhanced's
rem are used if you have them). The result goes in the "game" folder next to this file.
setlocal
cd /d "%~dp0"
title DQIV Enhanced - build

set "ROM="
for %%f in ("%~dp0rom\*.nds") do if not defined ROM set "ROM=%%~ff"
if defined ROM goto have_rom
if exist "%~dp0rom\last-rom.txt" set /p ROM=<"%~dp0rom\last-rom.txt"
if defined ROM if exist "%ROM%" goto have_rom
set "ROM="
echo Choose your Dragon Quest IV ROM (.nds) in the window that opens...
for /f "usebackq delims=" %%i in (`powershell -NoProfile -STA -Command "Add-Type -AssemblyName System.Windows.Forms; $d = New-Object System.Windows.Forms.OpenFileDialog; $d.Filter = 'DS ROM (*.nds)|*.nds'; $d.Title = 'Choose your Dragon Quest IV ROM'; if ($d.ShowDialog() -eq 'OK') { $d.FileName }"`) do set "ROM=%%i"
if not defined ROM ( echo No ROM chosen. Put it in the "rom" folder, or choose it, and run this again. & pause & exit /b 1 )

:have_rom
echo ROM: "%ROM%"
if not exist "%~dp0rom" mkdir "%~dp0rom"
>"%~dp0rom\last-rom.txt" echo %ROM%

rem Party chat: its English lines come from your own Android version's main.obb (README: Party chat).
set "OBB="
for %%f in ("%~dp0rom\*.obb") do if not defined OBB set "OBB=%%~ff"
if defined OBB goto have_obb
if exist "%~dp0rom\last-obb.txt" set /p OBB=<"%~dp0rom\last-obb.txt"
if "%OBB%"=="none" goto have_obb
if defined OBB if exist "%OBB%" goto have_obb
set "OBB="
echo For party chat, choose the main.obb of your Android Dragon Quest IV in the window that opens
echo (Cancel to build without party chat; you won't be asked again: see README)...
for /f "usebackq delims=" %%i in (`powershell -NoProfile -STA -Command "Add-Type -AssemblyName System.Windows.Forms; $d = New-Object System.Windows.Forms.OpenFileDialog; $d.Filter = 'Android game data (*.obb)|*.obb'; $d.Title = 'Party chat: choose your Dragon Quest IV main.obb (or Cancel)'; if ($d.ShowDialog() -eq 'OK') { $d.FileName }"`) do set "OBB=%%i"
if not defined OBB set "OBB=none"

:have_obb
>"%~dp0rom\last-obb.txt" echo %OBB%
if "%OBB%"=="none" echo Party chat: off
if not "%OBB%"=="none" echo Party chat from: "%OBB%"

echo Checking the build tools (the first time can download them)...
set "MSYSROOT="
set "MSYSRES=%TEMP%\dqiv-msys2-%RANDOM%.txt"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\msys2-setup.ps1" -Out "%MSYSRES%"
if errorlevel 1 goto failed
set /p MSYSROOT=<"%MSYSRES%"
del "%MSYSRES%" >nul 2>&1
if not defined MSYSROOT goto failed

set MSYSTEM=UCRT64
set CHERE_INVOKING=1
set "DQIV_ROM=%ROM%"
set "OBB=%OBB%"
if "%OBB%"=="none" set "OBB="
"%MSYSROOT%\usr\bin\bash.exe" -lc "./tools/build-game.sh \"$(cygpath -u \"$DQIV_ROM\")\""
if errorlevel 1 goto failed
echo.
echo Finished. Play with game\dqiv.exe (you can make a shortcut to it).
echo F1 in the game shows the controls.
if not defined DQIV_NOPAUSE pause
exit /b 0

:failed
echo.
echo Stopped. Send Claude the text above if it isn't clear why (all of it is in build\build.log).
if not defined DQIV_NOPAUSE pause
exit /b 1
