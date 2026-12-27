# Contributing to DQIV Enhanced

Thank you for wanting to help. DQIV Enhanced is part of the
[Dragon Quest Enhanced](https://github.com/sackchief/dragon-quest-enhanced) series.

## Testing and bug reports

This is the most useful help right now: see [docs/TESTING.md](docs/TESTING.md). One F10 report
from a part of the game nobody has reached yet is worth more than any amount of code.

## Code

Pull requests are welcome. Please open an issue first for anything bigger than a small fix, so
nobody spends time on something that doesn't fit.

**The rules every change follows:**

- **No game content, ever.** Never commit a ROM, an obb, extracted code, generated C, game text,
  graphics or sound, or anything made from them. Players build the game from their own copies.
  `build/`, `game/` and `rom/` stay out of git.
- **Never modify the ROM.** Changes go into the runtime, the recompiler or the per-game lists
  under `games/`.
- **No game addresses in runtime C.** Addresses go in `games/dqiv/eur/addrs.txt` (or another list
  there), and the build makes them available to the runtime.
- **The design rules in the [README](README.md#design-rules)** are settled: the two screens stay
  two screens, no camera zoom, the original look by default, party chat in the game's own window.
- **Only code you have the right to share.** Your own work, or code under a licence compatible
  with GPL-3.0, credited in the README. Code from projects without a licence can't be used, even if
  it's public. Their ideas can be reimplemented from the game itself.
- **Run `tests/run_all.sh`** before sending a change. The baselines check that the game runs
  exactly the same, frame by frame. If your change is meant to change them, say why.

See [docs/STATE.md](docs/STATE.md) for where things stand, and the README for how the
recompilation works.

## Licence

By contributing you agree that your contribution is licensed under GPL-3.0, like the rest of the
project.
