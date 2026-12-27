@echo off
rem Uploads this project to your GitHub repo sackchief/dqiv-enhanced.
rem   - installs Git for Windows and the GitHub command line tool if needed (winget)
rem   - rebuilds this folder's history from history.bundle (anonymous: dqiv-recomp)
rem   - asks you to sign in to GitHub in your browser (first time only)
rem   - creates the repo (private) if it doesn't exist, then uploads main, stable (once there is one) and the version tags
rem   - while the repo is private, asks whether to make it public (nothing changes unless you say Y)
rem Only what is in the history is uploaded: no ROM, no game files, no saves, no settings.
rem Run it again after an update to upload the new history.
setlocal
cd /d "%~dp0"
set OWNER=sackchief
set REPO=dqiv-enhanced
set GIT=C:\Program Files\Git\cmd\git.exe
set GH=C:\Program Files\GitHub CLI\gh.exe

if not exist "%GIT%" (
  echo Installing Git for Windows...
  winget install --id Git.Git -e --silent --accept-source-agreements --accept-package-agreements
)
if not exist "%GH%" (
  echo Installing the GitHub command line tool...
  winget install --id GitHub.cli -e --silent --accept-source-agreements --accept-package-agreements
)
if not exist "%GIT%" ( echo Git could not be installed. Get it from https://git-scm.com and run this again. & goto fail )
if not exist "%GH%" ( echo The GitHub tool could not be installed. Get it from https://cli.github.com and run this again. & goto fail )
set PATH=C:\Program Files\Git\cmd;C:\Program Files\GitHub CLI;%PATH%

if not exist history.bundle ( echo history.bundle is missing from this folder. & goto fail )
echo.
echo == Rebuilding the history from history.bundle (your files are not changed)
if exist .git rmdir /s /q .git
"%GIT%" init -q -b main || goto fail
"%GIT%" config core.autocrlf false
"%GIT%" config user.name dqiv-recomp
"%GIT%" config user.email dqiv-recomp@users.noreply.invalid
"%GIT%" fetch -q history.bundle "+refs/heads/main:refs/heads/bundle-main" "+refs/tags/*:refs/tags/*" || goto fail
"%GIT%" fetch -q history.bundle "+refs/heads/stable:refs/heads/stable" >nul 2>&1
"%GIT%" reset -q bundle-main || goto fail
"%GIT%" branch -q -D bundle-main
echo Authors in the history (should only be dqiv-recomp):
"%GIT%" log --all --format="   %%an <%%ae>" | sort /unique

echo.
echo == Signing in to GitHub
"%GH%" auth status -h github.com >nul 2>&1
if errorlevel 1 (
  echo A browser window will open: copy the one-time code shown here into it and approve.
  "%GH%" auth login -h github.com -p https -w -s workflow || goto fail
)
rem pushing .github\workflows (the release zip) needs the "workflow" permission: ask for it once if the sign-in lacks it
"%GH%" auth status -h github.com 2>&1 | findstr /i /c:"workflow" >nul
if errorlevel 1 (
  echo GitHub needs one more permission ^(workflow: to upload the job that attaches the download zip to each release^).
  echo A browser window will open: copy the one-time code shown here into it and approve.
  "%GH%" auth refresh -h github.com -s workflow || goto fail
)
"%GH%" auth setup-git -h github.com || goto fail

echo.
echo == The repo %OWNER%/%REPO%
"%GH%" repo view %OWNER%/%REPO% --json visibility -q .visibility >nul 2>&1
if errorlevel 1 (
  echo Creating it as PRIVATE ^(make it public on GitHub when you're ready^)...
  "%GH%" repo create %OWNER%/%REPO% --private || goto fail
)

rem the repo's description, website (the series page) and topics, shown on its GitHub page
"%GH%" repo edit %OWNER%/%REPO% --description "Dragon Quest IV (DS) as a native PC game, with party chat back in English. Built from your own European ROM. Part of the Dragon Quest Enhanced series." --homepage "https://github.com/%OWNER%/dragon-quest-enhanced" --add-topic dragon-quest --add-topic nintendo-ds --add-topic static-recompilation --add-topic pc-port --enable-wiki=false >nul 2>&1

echo.
echo == Uploading
"%GIT%" remote remove origin >nul 2>&1
"%GIT%" remote add origin https://github.com/%OWNER%/%REPO%.git || goto fail
"%GIT%" push -u origin main --force || goto fail
"%GIT%" rev-parse -q --verify refs/heads/stable >nul 2>&1
if not errorlevel 1 ( "%GIT%" push origin stable --force || goto fail )
"%GIT%" tag -l | findstr . >nul && ( "%GIT%" push origin --tags --force || goto fail )

echo.
echo == Releases
rem the earlier versions' releases ("for the record") are not wanted: remove any that exist (their tags stay)
if exist "release-notes\past\index.txt" (
  for /f "usebackq eol=# tokens=1" %%a in ("release-notes\past\index.txt") do (
    call :unpast %%a || goto fail
  )
)
"%GIT%" rev-parse -q --verify refs/heads/stable >nul 2>&1
if errorlevel 1 ( echo    stable: none yet & goto nightly )
rem stable: a release for the version on the stable branch (its tag, e.g. v26), notes from release-notes\<version>.md
set "SV="
for /f "tokens=3" %%v in ('git show stable:runtime/version.h ^| findstr /c:"define DQIV_VERSION "') do set "SV=%%~v"
if not defined SV ( echo Could not read the stable version. & goto fail )
"%GIT%" rev-parse -q --verify "refs/tags/%SV%" >nul 2>&1
if errorlevel 1 (
  "%GIT%" tag -a "%SV%" stable -m "Stable %SV%" || goto fail
  "%GIT%" push origin "%SV%" || goto fail
)
"%GIT%" show "main:release-notes/%SV%.md" >release-notes.tmp 2>nul
if errorlevel 1 echo Stable version %SV%.>release-notes.tmp
"%GH%" release view "%SV%" -R %OWNER%/%REPO% >nul 2>&1
if errorlevel 1 (
  "%GH%" release create "%SV%" -R %OWNER%/%REPO% --verify-tag --latest --title "%SV% (stable)" --notes-file release-notes.tmp || goto fail
) else (
  "%GH%" release edit "%SV%" -R %OWNER%/%REPO% --latest --title "%SV% (stable)" --notes-file release-notes.tmp || goto fail
)
rem its download zip is made on GitHub when the release is created; one that existed before (or lost it) gets it made now
"%GH%" release view "%SV%" -R %OWNER%/%REPO% --json assets -q ".assets[].name" 2>nul | findstr /i /c:"DQIV-Enhanced-" >nul
if errorlevel 1 (
  echo    stable: asking GitHub to make its download zip ^(it appears under Assets in a minute or two^)
  "%GH%" workflow run release-zip.yml -R %OWNER%/%REPO% --ref main -f tag=%SV% || echo    Could not start it: on GitHub, Actions, Release zip, Run workflow, tag %SV%.
)
echo    stable: %SV%
:nightly
rem nightly: one pre-release on the tag "nightly", moved to the newest main each time
set "NV="
for /f "tokens=3" %%v in ('git show main:runtime/version.h ^| findstr /c:"define DQIV_VERSION "') do set "NV=%%~v"
"%GIT%" tag -f nightly main >nul || goto fail
"%GIT%" push -f origin nightly || goto fail
"%GIT%" show "main:release-notes/nightly.md" >release-notes.tmp 2>nul
if errorlevel 1 echo Nightly %NV%.>release-notes.tmp
rem made again each time (the tag stays), so it is the newest release and sits at the top of the list
"%GH%" release view nightly -R %OWNER%/%REPO% >nul 2>&1
if not errorlevel 1 "%GH%" release delete nightly -R %OWNER%/%REPO% --yes || goto fail
"%GH%" release create nightly -R %OWNER%/%REPO% --verify-tag --prerelease --latest=false --title "Nightly (%NV%)" --notes-file release-notes.tmp || goto fail
echo    nightly: %NV%
del release-notes.tmp >nul 2>&1

echo.
echo == Who can see it
set "VIS="
for /f "usebackq delims=" %%v in (`gh repo view %OWNER%/%REPO% --json visibility -q .visibility`) do set "VIS=%%v"
if /i "%VIS%"=="PUBLIC" ( echo    public: anyone can see and download it & goto visdone )
echo    private: only you and the people you add can see it.
echo    Public means anyone can see the code and download the releases (the code only: no ROM, no game files).
choice /c YN /n /m "   Make %OWNER%/%REPO% public now? [Y/N] "
if errorlevel 2 ( echo    It stays private. Run this again to make it public later. & goto visdone )
"%GH%" repo edit %OWNER%/%REPO% --visibility public --accept-visibility-change-consequences || goto fail
set "VIS=PUBLIC"
echo    It is public now.
:visdone

echo.
echo Done: https://github.com/%OWNER%/%REPO%
echo Releases: https://github.com/%OWNER%/%REPO%/releases
if /i not "%VIS%"=="PUBLIC" echo To let a friend in while it's private: on that page, Settings, Collaborators, Add people.
pause
exit /b 0
:unpast
rem remove the release of one earlier version, if there is one (never v26 or the nightly: not in the list)
"%GH%" release view "%~1" -R %OWNER%/%REPO% >nul 2>&1
if errorlevel 1 exit /b 0
echo    removing the release %~1
"%GH%" release delete "%~1" -R %OWNER%/%REPO% --yes
exit /b %errorlevel%

:fail
del release-notes.tmp >nul 2>&1
echo.
echo Stopped - nothing else was changed. Send Claude the text above if it isn't clear why.
pause
exit /b 1
