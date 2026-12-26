#!/bin/sh
# Determinism baseline: boot headless to the title screen (3000 frames, no input, fixed clock) and
# compare the thread switches and every frame's checksum with the recorded run. Any change to
# what the game does shows up here. Run after every change:  tests/boot_title.sh
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d)
DQIV_RTC=1760000000 DQIV_CRC=$T/crc.txt ./dqiv-headless build/dqiv.nds build/extract 3000 1 $T/test.sav 2> $T/log.txt
SW=$(grep -o '[0-9]* thread switches' $T/log.txt)
CRC=$(sha1sum $T/crc.txt | cut -d' ' -f1)
EXP_SW="42938 thread switches"
EXP_CRC=320b8872f8d231713109a4e27e9fc799383f1e9f
rm -rf $T
if [ "$SW" = "$EXP_SW" ] && [ "$CRC" = "$EXP_CRC" ]; then echo "boot_title: same as the baseline ($SW)"; exit 0; fi
echo "boot_title: DIFFERENT: $SW (expected $EXP_SW), frames $CRC (expected $EXP_CRC)"; exit 1
