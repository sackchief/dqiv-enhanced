#!/bin/sh
# Build the game from your own ROM (MSYS2 UCRT64 on Windows, or Linux with gcc, make, python3, SDL2):
#   tools/build-game.sh <your DQ IV ROM.nds>
# Makes game/ (the playable game: dqiv.exe or dqiv, with its data) and ./dqiv-headless
# (no window: tests). Everything made from the ROM stays on your PC: never share it.
#   ONLY=headless  skips the window build (tests).
set -e
cd "$(dirname "$0")/.."
ROM=$1
PY=python3; command -v $PY >/dev/null 2>&1 || PY=python
[ -f "$ROM" ] || { echo "usage: tools/build-game.sh <rom.nds>"; exit 2; }
SUM=$(sha1sum "$ROM" | cut -d' ' -f1)
VER=""
for f in games/dqiv/*/rom.sha1; do
    if [ "$(cut -d' ' -f1 "$f")" = "$SUM" ]; then VER=$(basename "$(dirname "$f")"); fi
done
[ -n "$VER" ] || { echo "This ROM isn't a version the project knows (sha1 $SUM). DQIV Enhanced is made for the European DQ IV only (the USA one won't build; a USA save works in the European game). It needs a clean, unpatched dump of:"; cut -d' ' -f3- games/dqiv/*/rom.sha1; exit 1; }
echo "== ROM: $VER"
mkdir -p build
cmp -s "$ROM" build/dqiv.nds 2>/dev/null || cp "$ROM" build/dqiv.nds

# Party chat: its English lines come from your own Android version's main.obb (OBB=path,
# or rom/main.obb, or the one BUILD.bat remembered in rom/last-obb.txt). Without it the game
# builds and plays as the European one ("There's no one there.").
[ -n "$OBB" ] || for f in rom/*.obb; do [ -f "$f" ] && OBB=$f && break; done
[ -n "$OBB" ] || { [ -f rom/last-obb.txt ] && OBB=$(head -n1 rom/last-obb.txt | tr -d '\r'); }
case "$OBB" in [A-Za-z]:\\*|[A-Za-z]:/*) command -v cygpath >/dev/null 2>&1 && OBB=$(cygpath -u "$OBB") ;; esac
if [ -n "$OBB" ] && [ -f "$OBB" ]; then
    echo "== Party chat from $OBB"
    $PY tools/extract_partychat.py "$OBB" build/partychat || { echo "(the party chat stays off)"; rm -rf build/partychat; }
else
    echo "== No main.obb: no party chat (see README: Party chat)"
fi

echo "== Translating the game's code to C"
$PY tools/extract_rom.py build/dqiv.nds build/extract > build/extract.log
$PY tools/find_sdk.py build/extract build/sdk > build/sdk.log
$PY recomp/build.py --extract build/extract --config games/dqiv/$VER/arm9 --out build/gen --hle build/sdk/hle.txt --wrap games/dqiv/$VER/wrap.txt > build/recomp.log
$PY tools/gen_addrs.py games/dqiv/$VER/addrs.txt build/gen/game_addrs.c
cmp -s build/sdk/sdk_config.c build/gen/sdk_config.c 2>/dev/null || cp build/sdk/sdk_config.c build/gen/
$PY recomp/arm7.py --extract build/extract --out build/gen7 --hle build/sdk/hle7.txt > build/recomp7.log

# A change to the runtime: compile it again (an update can leave files older than the last build).
mkdir -p build/obj
RTSUM=$(cat build.mk runtime/* 2>/dev/null | cksum | tr -s ' ' '-')
[ "$(cat build/obj/runtime-sum.txt 2>/dev/null)" = "$RTSUM" ] || rm -rf build/obj/rt
JOBS=$(nproc 2>/dev/null || echo 4)
mk() {
    make "$@" > build/build.log 2>&1; echo $? > build/.make-rc
    rc=$(cat build/.make-rc 2>/dev/null || echo 1)
    if [ "$rc" != 0 ]; then
        echo; echo "== What stopped it (all of it is in build/build.log):"
        grep -E "error|undefined reference|No rule to make" build/build.log | grep -vE "^make.*Error [0-9]|warning" | head -25
        exit "$rc"
    fi
}
echo "== Compiling (the first time takes a while; later builds only redo what changed)"
case "$(uname -s)" in MINGW*|MSYS*) WIN=1 ;; *) WIN= ;; esac
if [ -n "$WIN" ]; then
    mk -j"$JOBS" -f build.mk OS=Windows_NT FRONTEND=none OUT=dqiv-headless.exe LDFLAGS="-static-libgcc -Wl,--stack,67108864"
else
    mk -j"$JOBS" -f build.mk FRONTEND=none OUT=dqiv-headless
fi
echo "$RTSUM" > build/obj/runtime-sum.txt
[ "$ONLY" = headless ] && { echo "Built ./dqiv-headless."; exit 0; }

# The window build, into game/ with what it needs next to it
mkdir -p game/data
if [ -n "$WIN" ]; then
    RES=
    if command -v windres >/dev/null 2>&1; then          # the exe's details and icon (antivirus programs trust a program that says what it is)
        mkdir -p build/icon
        ver=$(sed -n 's/^#define DQIV_VERSION "\(.*\)"/\1/p' runtime/version.h)
        nums=$(printf '%s' "$ver" | tr -c '0-9' ' ' | awk '{ printf "%d,%d,%d,0", $1, $2, $3 }')
        icon=; $PY tools/rom_icon.py build/dqiv.nds build/icon/dqiv.ico && icon='1 ICON "dqiv.ico"'
        cat > build/icon/dqiv.rc <<RC
$icon
1 VERSIONINFO
FILEVERSION $nums
PRODUCTVERSION $nums
FILEOS 0x40004
FILETYPE 1
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "040904B0"
    BEGIN
      VALUE "CompanyName", "DQIV Enhanced (github.com/sackchief/dqiv-enhanced)"
      VALUE "FileDescription", "Dragon Quest IV"
      VALUE "FileVersion", "$ver"
      VALUE "InternalName", "dqiv"
      VALUE "LegalCopyright", "DQIV Enhanced contributors. Dragon Quest IV: Square Enix."
      VALUE "OriginalFilename", "dqiv.exe"
      VALUE "ProductName", "DQIV Enhanced"
      VALUE "ProductVersion", "$ver"
      VALUE "Comments", "Built on this PC from the player's own copy of the game."
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x409, 1200
  END
END
RC
        (cd build/icon && windres dqiv.rc -O coff -o dqiv_res.o) && RES=build/icon/dqiv_res.o
    fi
    mk -j"$JOBS" -f build.mk OS=Windows_NT FRONTEND=sdl OUT=game/dqiv.exe SDL_CFLAGS="$(sdl2-config --cflags)" SDL_LIBS="-lSDL2" \
         RES="$RES" LDFLAGS="-static-libgcc -Wl,--stack,67108864"
    cp /ucrt64/bin/SDL2.dll game/
    # MSYS2's SDL2 is now sdl2-compat: SDL2.dll loads SDL3.dll when the game starts, and
    # SDL3.dll needs DLLs of its own (libiconv-2.dll). Without them next to the game it stops
    # with "failed loading SDL3 library" (0xc0000142) on PCs that don't have MSYS2's folder
    # in PATH. So every DLL they use from /ucrt64/bin goes to game/ too (as in DQIX Enhanced).
    [ -f /ucrt64/bin/SDL3.dll ] || pacman -S --noconfirm --needed mingw-w64-ucrt-x86_64-sdl3 >/dev/null 2>&1 || true
    for f in /ucrt64/bin/SDL2.dll /ucrt64/bin/SDL3.dll; do
        [ -f "$f" ] || continue
        cp "$f" game/
        for d in $(ldd "$f" 2>/dev/null | grep -io '/ucrt64/bin/[^ ]*\.dll'); do cp "$d" game/; done
    done
    [ -f /ucrt64/bin/libiconv-2.dll ] && cp /ucrt64/bin/libiconv-2.dll game/ || true
    if grep -aq "SDL3" game/SDL2.dll 2>/dev/null && [ ! -f game/SDL3.dll ]; then
        echo "!! SDL2.dll here needs SDL3.dll, which couldn't be installed. In the MSYS2 UCRT64 window:"
        echo "   pacman -S mingw-w64-ucrt-x86_64-sdl3     then run BUILD.bat again."
    fi
    EXE=game/dqiv.exe
else
    mk -j"$JOBS" -f build.mk FRONTEND=sdl OUT=game/dqiv SDL_CFLAGS="$(sdl2-config --cflags)" SDL_LIBS="$(sdl2-config --libs)"
    EXE=game/dqiv
fi
cmp -s build/dqiv.nds game/data/dqiv.nds 2>/dev/null || cp build/dqiv.nds game/data/dqiv.nds
rm -rf game/data/code; cp -r build/extract game/data/code
rm -rf game/data/partychat; [ -d build/partychat ] && cp -r build/partychat game/data/partychat
echo
echo "Built $EXE. Play: run it (saves go to game/dqiv.sav, settings to game/settings.ini)."
