#!/bin/sh
# Build the game from your own ROM (Linux, or MSYS2 on Windows):
#   tools/build-game.sh <your DQ IV ROM.nds> [FRONTEND=none|sdl]
# Everything made from the ROM goes to build/ and stays on your PC: never share it.
set -e
cd "$(dirname "$0")/.."
ROM=$1; FRONTEND=${FRONTEND:-none}
PY=python3; command -v $PY >/dev/null 2>&1 || PY=python
[ -f "$ROM" ] || { echo "usage: tools/build-game.sh <rom.nds>"; exit 2; }
SUM=$(sha1sum "$ROM" | cut -d' ' -f1)
VER=""
for f in games/dqiv/*/rom.sha1; do
    if [ "$(cut -d' ' -f1 "$f")" = "$SUM" ]; then VER=$(basename "$(dirname "$f")"); fi
done
[ -n "$VER" ] || { echo "This ROM isn't a version the project knows (sha1 $SUM). It needs a clean, unpatched dump:"; cat games/dqiv/*/rom.sha1; exit 1; }
echo "ROM: $VER"
mkdir -p build
cp "$ROM" build/dqiv.nds
$PY tools/extract_rom.py build/dqiv.nds build/extract
$PY tools/find_sdk.py build/extract build/sdk > build/sdk.log
$PY recomp/build.py --extract build/extract --config games/dqiv/$VER/arm9 --out build/gen --hle build/sdk/hle.txt > build/recomp.log
cp build/sdk/sdk_config.c build/gen/
$PY recomp/arm7.py --extract build/extract --out build/gen7 --hle build/sdk/hle7.txt > build/recomp7.log
make -f build.mk -j"$(nproc 2>/dev/null || echo 2)" FRONTEND=$FRONTEND
echo "Built ./dqiv. Run: ./dqiv build/dqiv.nds build/extract [frames] [log level] [save file]"
