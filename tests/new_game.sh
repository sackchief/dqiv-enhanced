#!/bin/sh
# Second baseline: New Game -> name "A" -> the prologue -> up the cellar stairs -> into the
# hero's village (7800 frames, tests/routes/new_game.txt, fixed clock, a fresh save).
# Also checks the adventure log it creates: the save file starts with "DQ4 ARTE".
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d)
DQIV_RTC=1760000000 DQIV_INPUT_FILE=tests/routes/new_game.txt DQIV_CRC=$T/crc.txt ./dqiv-headless build/dqiv.nds build/extract 7800 1 $T/test.sav 2> $T/log.txt
SW=$(grep -o '[0-9]* thread switches' $T/log.txt)
CRC=$(sha1sum $T/crc.txt | cut -d' ' -f1)
SAVE=$(head -c 8 $T/test.sav)
EXP_SW="88739 thread switches"
EXP_CRC=d9cfe572635d17e696965e770fee180bcf6dd18d
rm -rf $T
if [ "$SW" = "$EXP_SW" ] && [ "$CRC" = "$EXP_CRC" ] && [ "$SAVE" = "DQ4 ARTE" ]; then echo "new_game: same as the baseline ($SW, save written)"; exit 0; fi
echo "new_game: DIFFERENT: $SW (expected $EXP_SW), frames $CRC (expected $EXP_CRC), save '$SAVE'"; exit 1
