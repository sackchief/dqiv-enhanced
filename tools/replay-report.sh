#!/bin/sh
# Replay a bug report exactly (headless), and say whether it reached the same picture.
#   tools/replay-report.sh reports/<folder>  (or the .zip: unzip it first)
# Uses build/dqiv.nds, build/extract and build/partychat from your last build. Writes
# <folder>/replay/: the last frames as .ppm, replay.png (the last frame), log.txt.
# A report made after loading a save state can't be replayed from the start (info.txt says so).
set -e
cd "$(dirname "$0")/.."
R=${1%/}
[ -f "$R/info.txt" ] || { echo "usage: tools/replay-report.sh <report folder>"; exit 2; }
get() { sed -n "s/^$1: *//p" "$R/info.txt" | head -n1 | cut -d' ' -f1; }
FRAME=$(get frame); RTC=$(get rtc_base); UTC=$(get utc_offset)
echo "report: $(sed -n 's/^reason: //p' "$R/info.txt") at frame $FRAME, $(sed -n 's/^version: //p' "$R/info.txt")"
grep -q "a snapshot was loaded" "$R/info.txt" && echo "(a save state was loaded in that session: the replay can't reach the same moment)"
mkdir -p "$R/replay"
SAV="$R/replay/play.sav"; rm -f "$SAV"
[ -f "$R/boot.sav" ] && cp "$R/boot.sav" "$SAV"
PC=; [ -d build/partychat ] && PC=build/partychat
DQIV_RTC=$RTC DQIV_UTC_OFFSET=$UTC DQIV_INPUT_FILE="$R/input.txt" DQIV_PARTYCHAT=$PC \
DQIV_DUMP="$R/replay",100000 DQIV_DUMP_AT=$((FRAME - 60)),$((FRAME - 1)),$FRAME \
    ./dqiv-headless build/dqiv.nds build/extract $((FRAME + 1)) 1 "$SAV" > "$R/replay/log.txt" 2>&1 || true
tail -n 3 "$R/replay/log.txt"
python3 - "$R" <<'PY'
import sys, os, struct, glob, zlib
r = sys.argv[1]
def ppm(p):
    d = open(p, "rb").read(); parts = d.split(b"\n", 3); w, h = map(int, parts[1].split()); return w, h, parts[3]
def bmp(p):
    d = open(p, "rb").read(); off = struct.unpack_from("<I", d, 10)[0]; w, h = struct.unpack_from("<ii", d, 18); bpp = struct.unpack_from("<H", d, 28)[0]
    rows = []; stride = (w * bpp // 8 + 3) & ~3
    for y in range(abs(h)):
        row = d[off + y * stride: off + y * stride + w * bpp // 8]
        px = bytearray()
        for x in range(w):
            b, g, rr = row[x * (bpp // 8): x * (bpp // 8) + 3]; px += bytes((rr, g, b))
        rows.append(bytes(px))
    if h > 0: rows.reverse()
    return w, abs(h), b"".join(rows)
frames = sorted(glob.glob(os.path.join(r, "replay", "*.ppm")))
if not frames: print("replay: no frames (it stopped early: see replay/log.txt)"); sys.exit(1)
w, h, last = ppm(frames[-1])
def png(path, w, h, rgb):
    raw = b"".join(b"\0" + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))
    ch = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(raw)) + ch(b"IEND", b""))
png(os.path.join(r, "replay", "replay.png"), w, h, last)
shot = os.path.join(r, "screenshot.bmp")
if os.path.exists(shot):
    sw, sh, s = bmp(shot)
    best = None
    for f in frames:
        fw, fh, d = ppm(f)
        if (fw, fh) != (sw, sh): continue
        diff = sum(1 for i in range(0, len(d), 3) if d[i:i + 3] != s[i:i + 3])
        best = diff if best is None else min(best, diff)
    if best is None: print("replay: frame sizes differ from the screenshot")
    elif best == 0: print("replay: SAME picture as the report's screenshot: the moment is reproduced")
    else: print(f"replay: DIFFERENT from the screenshot ({best} pixels): the replay went another way")
print("replay: frames and replay.png in", os.path.join(r, "replay"))
PY
