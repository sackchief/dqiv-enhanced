#!/bin/sh
# Run by TEST.bat: build from the ROM, check the title-screen baseline, and make a
# picture of the run (test-results/title.png). Usage: tools/test-title.sh <rom.nds>
set -e
cd "$(dirname "$0")/.."
ONLY=headless tools/build-game.sh "$1"
echo
echo "== Baselines (to the title screen, and New Game into the village)"
tests/run_all.sh || true
echo
echo "== Pictures of the run"
rm -rf build/frames test-results build/test.sav; mkdir -p build/frames test-results   # (a fresh save: an old one changes what the game does)
DQIV_RTC=1760000000 DQIV_DUMP=build/frames,150 ./dqiv-headless build/dqiv.nds build/extract ${DQIV_FRAMES:-3000} 1 build/test.sav 2> test-results/log.txt
tail -1 test-results/log.txt
PY=python3; command -v $PY >/dev/null 2>&1 || PY=python
$PY tools/preview.py build/frames test-results/title.png 10
