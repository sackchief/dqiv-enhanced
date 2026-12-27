# Where the project stands

The project is **DQIV Enhanced**, for the European ROM only (the owner's decision), part of the owner's **Dragon Quest Enhanced** series (with DQIX Enhanced). Its GitHub repo is `dqiv-enhanced` (upload-to-github.bat). The commit author stays `dqiv-recomp`, as DQIX's stays `dqix-recomp`.

Current version: **v0.1-nightly1** (branch `main`). There is no stable version yet.

## Stable and nightly (as in DQIX Enhanced)

- **Nightly** = branch `main`, with versions `v0.1-nightly1`, `-nightly2` and so on. It is experimental, so keep it in its own folder with its own saves.
- **Stable** = branch `stable`, the version to play a main save on. It changes only by promoting a proven nightly, or by a small safe fix made on `stable` and then merged into `main`. It starts with the first playable version.
- **Promoting:** when a nightly is solid, set the version to the next stable (for example `v1.0`), tag it, move `stable` to it, and write `release-notes/<version>.md`.
- **Version names:** `vMAJOR.MINOR`, with nightlies as `vMAJOR.MINOR-nightlyN`. The updater compares the two numbers, so a hotfix must raise MINOR.
- **Uploading:** `upload-to-github.bat` rebuilds the history from `history.bundle`. It pushes `main`, `stable` (once it exists) and the tags to `sackchief/dqiv-recomp`, which starts private. It then makes the releases: one for the stable version, and a "nightly" pre-release moved to the newest `main` each time.

## Working rules

- Never modify a ROM. Never commit or share ROMs, extracted code, generated C, game text or game assets. Patches apply to the translated code only.
- Players supply their own ROM. The build checks it against `games/dqiv/<version>/rom.sha1`.
- Commits use the author `dqiv-recomp <dqiv-recomp@users.noreply.invalid>`, `TZ=UTC`, and a `Co-Authored-By` line. Claude never pushes: the owner uploads with `upload-to-github.bat`.
- Runtime C contains no game addresses. Anything taken from the game is found in the ROM by the build (`tools/find_sdk.py`) or listed per version under `games/`.
- Run `tests/boot_title.sh` after every change. The window, menus and Windows-only code will need tests of their own, because headless runs only cover the game logic.
- Keep the owner's saves safe: test with copies.
- Secrets (keys) stay gitignored and are never printed. Bug reports can hold personal data, so keep them private.
- Credit everything taken from elsewhere (see the README).

## Design rules

The README's design rules are fixed: two DS screens, never merged; the game's own camera with no zoom; the original look by default; and party chat in the game's own message window.

## Releases

- **v0.1** (2026-12-27): the first stable release, branch `stable`. `main` went on as `v0.2-nightly1`.
- The repo is `sackchief/dqiv-enhanced`. The series page is `sackchief/dragon-quest-enhanced` (its own folder and upload script).
- `upload-to-github.bat` asks before making a private repo public, and sets the description, website and topics.
- Help from others: testing first (docs/TESTING.md, the bug report template), code under CONTRIBUTING.md.

## Next

1. The window: your DQIX SDL frontend with its screen layouts, controls, sound, settings.ini and crash log: done (v0.1-nightly2/3).
2. A scripted route from New Game to the first town, recorded as the second baseline: done (tests/new_game.sh).
3. Party chat, with lines read from the player's own Android `main.obb`: done in v0.1-nightly4 (runtime/partychat.c, docs/partychat.md). B while walking starts it too (v0.1-nightly5), the day counters and the text fixes are in. Voice blips are in too (nightly6). Still to do: more play.
4. A one-click Windows build (`BUILD.bat`): done.
5. ~~The USA ROM.~~ Decided against (2026-12-26): DQIV Enhanced is European only. USA saves load in it.
6. From DQIX Enhanced (v0.1-nightly7):
   - Done: the controls window (controls.c, winui.c), save slots (saveslots.c), reset, the volume window, the fast forward toggle, the OpenGL presentation with the DS Lite screen (gl_render.c), the updater (update.c, tools/update), the setup window (tools/setup-wizard.ps1), the release zip (tools/make-release.py), and bug reports with replays (tools/replay-report.sh, tests/report_replay.sh).
   - Not yet: **Enhanced mode**. DQ IV never shows its 3D directly. Every frame it draws the 3D, display capture copies the picture into VRAM bank C or D (DISPCAPCNT c032/c033_0010: the whole 2D+3D picture, 256x192), and the screens show those copies (engine A in VRAM display mode, engine B a bitmap BG). gl_render.c sharpens only 3D shown directly, so here everything 3D is black (frontend_sdl.c: k_enhanced_ready = 0). It needs the capture made in OpenGL at the 3D's resolution, kept per bank, and drawn wherever that bank is shown.
   - The setup window isn't tested on Windows yet (no PowerShell here).
7. Battles (v0.1-nightly9): the owner's first battles showed "Slime ×12" and crashed on the first Attack. The function map had two ov003 constructors with size 0 (0212c118, 0212e274, from the first dsd run), which the recompiler turned into empty functions; 0212e274 builds the battle's 12 monster slots (empty = -1 at +0x4d4), so all 12 looked full. Fixed in the map; the recompiler now interprets any size-0 function and warns, and tests/function_map.sh checks the map. Tiny stubs only reached through pointer tables (ov003 02125da0, 02125e90, 02130640..., ov015 0216c4e8) are interpreted: correct, just slower; worth adding to the map later.
