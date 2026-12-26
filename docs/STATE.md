# Where the project stands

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

## Next

1. The window: your DQIX SDL frontend with its screen layouts, controls, sound, settings.ini and crash log: done (v0.1-nightly2/3).
2. A scripted route from New Game to the first town, recorded as the second baseline: done (tests/new_game.sh).
3. Party chat, with lines read from the player's own Android `main.obb`: done in v0.1-nightly4 (runtime/partychat.c, docs/partychat.md). Still to do: the two day-counter conditions (10 lines), scbroede's text fixes, and checking it over a real playthrough.
4. A one-click Windows build (`BUILD.bat`): done.
5. The USA ROM.
