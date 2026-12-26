#!/bin/sh
# Bug reports: the New Game route with a report at frame 7700 (as F10 would write it), then
# tools/replay-report.sh on it must reach the same picture as the report's screenshot.
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d); HERE=$(pwd)
( cd $T && DQIV_RTC=1760000000 DQIV_INPUT_FILE=$HERE/tests/routes/new_game.txt DQIV_REPORT_AT=7700 \
    $HERE/dqiv-headless $HERE/build/dqiv.nds $HERE/build/extract 7710 1 test.sav > log.txt 2>&1 )
R=$(ls -d $T/reports/*/ | head -n1)
OUT=$(tools/replay-report.sh "$R" 2>&1 | grep "^replay: SAME" || true)
rm -rf $T
[ -n "$OUT" ] && { echo "report_replay: a report replays to the same picture"; exit 0; }
echo "report_replay: DIFFERENT (the report didn't replay to its screenshot)"; exit 1
