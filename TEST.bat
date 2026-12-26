@echo off
rem DQIV Enhanced: test where the game is at. Double-click this.
rem Builds the game from your own ROM (headless: no window yet), checks the
rem title-screen baseline, and opens a picture of the first 3000 frames.
rem Uses the same MSYS2 build tools as DQIX Enhanced (installs them if missing).
setlocal
cd /d "%~dp0"
title DQIV Enhanced - test

set "ROM="
for %%f in ("%~dp0rom\*.nds") do if not defined ROM set "ROM=%%~ff"
if defined ROM goto have_rom
if exist "%~dp0rom\last-rom.txt" set /p ROM=<"%~dp0rom\last-rom.txt"
if defined ROM if exist "%ROM%" goto have_rom
set "ROM="
echo Choose your DQ IV ROM (.nds) in the window that opens...
for /f "usebackq delims=" %%i in (`powershell -NoProfile -STA -Command "Add-Type -AssemblyName System.Windows.Forms; $d = New-Object System.Windows.Forms.OpenFileDialog; $d.Filter = 'DS ROM (*.nds)|*.nds'; $d.Title = 'Choose your DQ IV ROM'; if ($d.ShowDialog() -eq 'OK') { $d.FileName }"`) do set "ROM=%%i"
if not defined ROM ( echo No ROM chosen. & pause & exit /b 1 )

:have_rom
echo ROM: "%ROM%"
if not exist "%~dp0rom" mkdir "%~dp0rom"
>"%~dp0rom\last-rom.txt" echo %ROM%

echo Checking the build tools...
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
"%MSYSROOT%\usr\bin\bash.exe" -lc "./tools/test-title.sh \"$(cygpath -u \"$DQIV_ROM\")\""
if errorlevel 1 goto failed
echo.
echo Done. The picture is test-results\title.png (opening it now).
start "" "%~dp0test-results\title.png"
pause
exit /b 0

:failed
echo.
echo Stopped. Send Claude the text above if it isn't clear why.
pause
exit /b 1
