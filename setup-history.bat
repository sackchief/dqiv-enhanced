@echo off
rem Makes this folder's git history from history.bundle, fresh every time: the
rem old .git folder is replaced. Your files are not changed. Nothing is uploaded.
setlocal
set MSYS=C:\msys64
cd /d "%~dp0"
if not exist "%MSYS%\usr\bin\git.exe" (
  echo Installing git into MSYS2...
  "%MSYS%\usr\bin\bash.exe" -lc "pacman -S --noconfirm --needed git"
)
set GIT=%MSYS%\usr\bin\git.exe
if exist .git rmdir /s /q .git
"%GIT%" init -q -b main || goto fail
"%GIT%" config core.autocrlf false
"%GIT%" config user.name dqiv-recomp
"%GIT%" config user.email dqiv-recomp@users.noreply.invalid
"%GIT%" fetch -q history.bundle "+refs/heads/main:refs/heads/bundle-main" "+refs/tags/*:refs/tags/*" || goto fail
"%GIT%" fetch -q history.bundle "+refs/heads/stable:refs/heads/stable" >nul 2>&1
"%GIT%" reset -q bundle-main || goto fail
"%GIT%" branch -q -D bundle-main
rem files the history has that this folder doesn't (.github can't be written by Claude's file tools)
"%GIT%" checkout -q -- .github
echo.
echo Done. Latest history:
"%GIT%" log --oneline -10
echo.
echo Files that differ from the saved version (should be none):
"%GIT%" status --short
pause
exit /b 0
:fail
echo Something went wrong. Your files were not changed.
pause
exit /b 1
