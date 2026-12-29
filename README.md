# DQIV Enhanced

**Dragon Quest IV: Chapters of the Chosen (Nintendo DS), as a native PC game, with party chat back in English.** Part of the **[Dragon Quest Enhanced](https://github.com/sackchief/dragon-quest-enhanced)** series, with [DQIX Enhanced](https://github.com/sackchief/dqix-enhanced).

**[Download](https://github.com/sackchief/dqiv-enhanced/releases)** · [Help test it](docs/TESTING.md) · [Report a bug](https://github.com/sackchief/dqiv-enhanced/issues/new?template=bug_report.md)

The game's ARM9 and ARM7 machine code is statically recompiled into C. It runs on a DS hardware layer taken from DQIX Enhanced.

Its first feature is **party chat**, which was cut from the Western DS release. It uses the English lines from the mobile version.

**No game content is in this project.** You build it from your own ROM. Everything made from the ROM goes into `build/`, which you must never share.

## Status

| | |
|---|---|
| ROM versions | European only (`YIVP`, sha1 `a9842d8d…`), by choice: its five languages and party chat are what the project is built around. USA saves load in it. |
| Recompiled | 9,490 ARM9 functions (main, ITCM, 38 overlays) and 946 ARM7 functions |
| Plays | From the title screen into chapter 5 and 6 on a real save: towns, the field, battles, party chat, saving and loading (DS save format). Not everything has been played yet: [help test it](docs/TESTING.md). |
| Window | Two screens: stacked, side by side, or one large and one small. Sharp scaling, full screen, keyboard, mouse touch, controller, sound, save states, screenshots, bug reports, menu bar on Windows. |
| Party chat | Works (English), with the lines from your own Android `main.obb`. Press **B** while walking about, or choose **Talk** with no one in front of you. |

## Playing on Windows

You need your own European DQ IV ROM, Windows 10 or 11 (64-bit), about 4 GB of free space and the internet the first time. For party chat, also the `main.obb` of your own Android DQ IV (see [Party chat](#party-chat)).

1. On the **[Releases page](https://github.com/sackchief/dqiv-enhanced/releases)**, download **`DQIV-Enhanced-<version>.zip`** from the latest stable release (under *Assets*, e.g. `DQIV-Enhanced-v0.1.1.zip`) and unzip it. The **Nightly** release there has the newest work, less tested.
2. Double-click **`Install DQIV Enhanced.bat`**. A window walks you through it: choose your ROM, your main.obb (or skip it), where to put the game and which shortcuts to make. Then it builds the game (10-20 minutes the first time) and offers to play. It also adds an uninstaller to Windows' list of apps.
3. Next time, start it from the desktop or the Start menu. Updates come from inside the game: Help > Check for updates.

**`BUILD.bat`** does the same without the window. It asks for your ROM once, or takes the first `.nds` in a `rom` folder. Both build with the same MSYS2 tools as DQIX Enhanced, which they install if they're missing. Then play **`game\dqiv.exe`**.

**Controls:** X = A, Z = B (party chat while walking), S = X, A = Y, Q = L, W = R, Enter = Start, Right Shift = Select, arrows = D-pad, and the mouse on the bottom screen is the stylus. A controller works too, by position like a DS: the right face button is A.
- Tab: fast forward on and off, with ▶▶▶ in the corner. For hold-only, use Game > Fast forward only while held.
- P: pause. Ctrl+R: reset.
- F1: the controls list. F2: layout. F3: window size. F6: DS Lite screen. F9: swap screens. K: where the small screen sits. F11: full screen.
- A touchscreen works as the stylus too (a finger on the bottom screen).
- Ctrl+F5 / Ctrl+F7: save / load state. F12: screenshot. F10: bug report.

Every key and button can be changed in **Game > Controls**, which writes `controls.ini`.

**The menu bar (Windows):**
- **Game:**
  - save states;
  - save slots: up to ten adventures side by side, and *Use a save file* for one from an emulator or a DS;
  - reset, pause, controls, screenshots.
- **Screen:**
  - Classic;
  - the DS Lite screen (DQIX Enhanced's): its colours, the pixel grid of a real DS Lite, motion blur and backlight;
  - the four layouts, and where the small screen sits when one is large (top left at first);
  - swap, gap, sharp scaling, window size, full screen.
- **Sound:** a volume window, louder, quieter and mute.
- **Help:**
  - the controls list;
  - bug reports;
  - *Check for updates*: stable or nightly, installed and built again from your ROM, keeping your saves and settings.

**Graphics:** **Classic** shows every frame as a DS draws it. **Enhanced** (F5) draws the 3D on the graphics card at a higher resolution (Screen > 3D resolution, up to 12x): the towns, the field, battle backgrounds and the world map get clean edges and smooth surfaces, while the characters, monsters, windows and text stay the DS's own pixels. DQ IV never shows its 3D directly: each frame it copies one screen's picture into video memory (display capture) and both screens show those copies, so Enhanced redraws each copy at high resolution and shows it wherever the game shows that copy. Nothing is widened or zoomed. Enhanced is new: if a screen looks wrong in it, press F10.

**Bug reports:** F10 saves a bug report (a zip) in the `reports` folder, and says where. If the game stops by itself, it saves one too. Send the zip with a few words: it replays the moment exactly.

## Saves

The game keeps its save in `game\dqiv.sav`, in the DS format (64 KB). A save from a DS emulator works: copy it there under that name. Saves padded to 512 KB, and DeSmuME's `.dsv`, are read too. A save from the USA version loads in the European game.

## Party chat

In the Japanese DS game, choosing **Talk** with no one in front of you lets you hear what your companions think. The Western release cut it: Talk only says "There's no one there." Here it's back. Press **B** while walking about (or choose Talk with no one in front of you), and a companion answers in the game's own message window, chosen by the game's own rules (the chapter, the place, the story so far, who is walking with you, who you last spoke to, what you just picked up, the time of day).

The European card still has the rules (the chat tables) but not the English lines. Those come from the Android, iOS or Vita version, which you need to own:

- On an Android phone with the game, the file is `Android/obb/com.square_enix.android_googleplay.dq4/main.<number>.com.square_enix.android_googleplay.dq4.obb` (copy it to your PC with a cable).
- The setup window or `BUILD.bat` asks for it once (or put it in the `rom` folder). Cancel builds without party chat. To be asked again, delete `rom\last-obb.txt`.

Only the 46 party chat files are copied out of it, into `game\data\partychat`. Never share them. With the game set to French, German, Spanish or Italian the companions still speak English, because the mobile versions have no other European languages.

## Testing on Windows

Double-click **`TEST.bat`**. It asks for your ROM once, or takes the first `.nds` in a `rom` folder. Then it builds the game with the same MSYS2 tools as DQIX Enhanced and checks the title-screen baseline. Last, it opens `test-results\title.png`, which shows every 150th frame of the first 3000. The first build takes a while because it compiles about 10,000 functions.

## Building (headless, Linux or MSYS2)

```
tools/build-game.sh "your DQ IV ROM.nds"
./dqiv-headless build/dqiv.nds build/extract 3000        # run 3000 frames without a window
DQIV_DUMP=frames,60 ./dqiv-headless build/dqiv.nds build/extract 3000   # save every 60th frame as .ppm
tests/run_all.sh                                 # the determinism baselines
```

You need Python 3, GCC and make. The build checks that the ROM is a clean dump of a known version.

## Versions

`stable` holds the version to play a main save on (`v0.1`, the first). `main` is the nightly, the newest work (`v0.2-nightly1` onwards). Both are on the [Releases page](https://github.com/sackchief/dqiv-enhanced/releases). The rules, as in DQIX Enhanced, are in `docs/STATE.md`.

## Helping

Play it and press F10 when something goes wrong: [docs/TESTING.md](docs/TESTING.md) says what's most useful to try. For code, see [CONTRIBUTING.md](CONTRIBUTING.md).

## How it works

1. `tools/extract_rom.py` takes the code out of the ROM.
2. `games/dqiv/<version>/arm9/` is the map of every function: address, size, ARM/Thumb mode and call targets. It was generated by `tools/make_map.sh` from the ROM with [dsd](https://github.com/AetiasHax/ds-decomp) (MIT). `tools/fill_gaps.py` then adds the functions dsd misses, which are code only reached through pointers, mostly in overlay 3's battle classes. The map contains addresses only, no game code.
3. `tools/find_sdk.py` finds the Nitro SDK's thread routines in this ROM by their instructions. The runtime replaces them to run the game's threads as native coroutines.
4. `recomp/build.py` and `recomp/arm7.py` turn every function into C, and `build.mk` compiles it with the runtime.

Runtime C never contains game addresses. Anything the runtime needs from the game is found in the ROM by the build, or listed per version under `games/`.

## Design rules

These are fixed and settled. New features follow them.

- **The two DS screens stay two screens.** They are never merged into one picture. The layouts are stacked, side by side, or one large and one small, at sharp whole-number scaling.
- **The game's own camera, untouched.** There is no zoom on the stick, the mouse wheel or anywhere else.
- **Original DS look by default.** Higher-resolution 3D is an option that sharpens the picture without changing the framing.
- **Party chat looks like part of the game.** It uses the game's own message window and the game's own logic for picking lines.
- **Never modify the ROM.** Patches apply to the translated code only. Never commit ROMs, extracted code, generated C, game text or assets.

## Credits

- The DS hardware layer, recompiler and tools come from **DQIX Enhanced** (sackchief), GPL-3.0. Its wireless chip emulation follows melonDS.
- Function maps are generated with **dsd / ds-decomp** by AetiasHax (MIT).
- The party chat's English lines are the mobile version's, from your own copy. Their text fixes follow **scbroede's dq4-partychat-patcher** (reimplemented, not copied).

## Licence

GPL-3.0 (see `LICENSE`), like DQIX Enhanced.
