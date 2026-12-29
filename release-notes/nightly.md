DQIV Enhanced nightly: the newest work towards v0.2, less tested than the stable release. Keep it in its own folder with its own saves. Built from your own European DQ IV ROM (README: Playing on Windows).

**Since v0.1**
- **Fixed: "failed loading SDL3 library" (0xc0000142)** when starting a game set up on a fresh PC: SDL3.dll and its DLLs now go next to the game (also in stable v0.1.1).
- **Enhanced mode (F5): sharper 3D.** The towns, the field, battle backgrounds and the world map are drawn on the graphics card at up to 12x the DS's resolution (Screen > 3D resolution), with clean edges and smooth surfaces. Characters, monsters, windows and text stay the DS's own pixels, and the screens keep their framing: nothing is widened or zoomed. DQ IV shows its 3D only through copies in video memory (display capture), so Enhanced redraws each copy at high resolution and shows it wherever the game does. It's new: press F10 if a screen looks wrong in it.

For everything in v0.1, see its release notes. Found a problem? Press F10 in the game and attach the zip to an issue ([how to help test](https://github.com/sackchief/dqiv-enhanced/blob/main/docs/TESTING.md)).
