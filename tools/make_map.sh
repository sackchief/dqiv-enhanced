#!/bin/sh
# Regenerate games/dqiv/<version>/arm9 (every ARM9 function's address, size and ARM/Thumb mode,
# and where each call goes) from a ROM, with dsd (github.com/AetiasHax/ds-decomp, MIT) and
# tools/fill_gaps.py. Only needed when adding a ROM version; the build uses the map in git.
#   tools/make_map.sh <rom.nds> <version, e.g. eur> [path to dsd]
set -e
ROM=$1; VER=$2; DSD=${3:-dsd}
T=$(mktemp -d)
"$DSD" rom extract -r "$ROM" -o "$T/ext"
"$DSD" init -r "$T/ext/config.yaml" -o "$T/cfg" -b "$T/build" --allow-unknown-function-calls
python3 "$(dirname "$0")/extract_rom.py" "$ROM" "$T/code"
python3 "$(dirname "$0")/fill_gaps.py" "$T/code" "$T/cfg/arm9"
OUT="$(dirname "$0")/../games/dqiv/$VER/arm9"
rm -rf "$OUT"; mkdir -p "$OUT"
(cd "$T/cfg/arm9" && find . -name symbols.txt -o -name relocs.txt -o -name delinks.txt) | while read f; do
    mkdir -p "$OUT/$(dirname "$f")"; cp "$T/cfg/arm9/$f" "$OUT/$f"; done
rm -rf "$T"
echo "map written to $OUT"
