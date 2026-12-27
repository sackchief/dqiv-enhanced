# Helping test DQIV Enhanced

The most useful thing anyone can do right now is **play the game and report what goes wrong**.
DQ IV is long: five chapters, a sixth for the remake, the casino, the carriage, dozens of towns
and hundreds of battle setups. Most problems that are left only show up when someone reaches that
part of the game, and every report that reaches a new part helps.

## What you need

- Your own **European** Dragon Quest IV ROM (`YIVP`), dumped from your cartridge. The USA version
  won't build, but a USA save loads in the European game.
- For party chat: the `main.obb` of your own Android Dragon Quest IV (optional, but party chat is
  the main reason this project exists).
- Windows 10 or 11 (64-bit). Linux works for builds without a window (see the README).

Install it as the [README](../README.md#playing-on-windows) says. Use **stable** for a save you
care about, **nightly** to test the newest changes (in its own folder, with its own saves).

## What to try

Just play. Some parts are worth a special look, since they have had little or no testing:

- **Battles:** spells, items, Tactics, fleeing, party members changing mid-battle, metal slimes,
  bosses, the monster arena.
- **Party chat** (B while walking, or Talk with no one in front of you): does the line make sense
  for where you are, and who's talking? Does anything look wrong in it: a missing name, odd
  punctuation, the wrong voice?
- **Places and systems:** the carriage, ships and the balloon, inns, churches (saving), shops,
  the casino games, the bank, Mini Medals, the Immigrant Town.
- **Chapters 2-4 and 6**, which nobody has played on this yet.
- **The window:** layouts, full screen, the DS Lite screen, controllers, save slots, save states.
- **Saves from elsewhere:** a save from an emulator or a real cartridge (Game > Save slots > Use a
  save file).

## Reporting a problem

1. Right after the problem, press **F10**. The game saves a bug report (a `.zip`) in its `reports`
   folder and says where. If the game crashes, it saves one by itself.
2. [Open an issue](https://github.com/sackchief/dqiv-enhanced/issues/new?template=bug_report.md),
   say where you were and what happened, and drag the `.zip` in.

A report holds your button presses since the game started and your save at that moment, so the
session can be replayed exactly on another PC. That is how most bugs get fixed: one report each.

It also holds a screenshot, the game's log, your settings and your save file, which contains your
characters' names. Issues are public: if you'd rather not post it, say so in the issue.

**Never post your ROM, your main.obb, or the `game`, `build` or `rom` folders.** They contain the
game. Issues with them are deleted.

## Not a bug

- The menus and battle text are the European game's. Party chat's lines are the mobile version's,
  in English even when the game is set to another language (the mobile version has no others).
- Enhanced mode (sharper 3D) is greyed out on purpose: it isn't ready for DQ IV yet.
- The screens stay two screens and the camera doesn't zoom: those are the project's design rules.
