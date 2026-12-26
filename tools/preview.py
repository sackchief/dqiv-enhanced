#!/usr/bin/env python3
"""Put the frames a headless run saved (DQIV_DUMP=dir,N -> dir/f000060.ppm ...) into
one PNG contact sheet, to see at a glance how far the game got. Standard library only.

  preview.py <frames dir> <out.png> [columns, default 8] [scale, default 1]
"""
import glob
import os
import struct
import sys
import zlib


def read_ppm(path):
    d = open(path, "rb").read()
    parts, pos = [], 0
    while len(parts) < 4:                       # P6 <w> <h> <max>, then one whitespace byte
        while d[pos:pos + 1].isspace():
            pos += 1
        if d[pos:pos + 1] == b"#":
            pos = d.index(b"\n", pos) + 1
            continue
        end = pos
        while not d[end:end + 1].isspace():
            end += 1
        parts.append(d[pos:end])
        pos = end
    w, h = int(parts[1]), int(parts[2])
    return w, h, d[pos + 1: pos + 1 + w * h * 3]


def write_png(path, w, h, rgb):
    raw = b"".join(b"\0" + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))
    chunk = lambda t, b: struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xFFFFFFFF)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def main():
    src, out = sys.argv[1], sys.argv[2]
    cols = int(sys.argv[3]) if len(sys.argv) > 3 else 8
    frames = sorted(glob.glob(os.path.join(src, "*.ppm")))
    if not frames:
        raise SystemExit(f"preview.py: no frames in {src}")
    imgs = [read_ppm(f) for f in frames]
    w, h = imgs[0][0], imgs[0][1]
    gap = 4
    cols = min(cols, len(imgs))
    rows = (len(imgs) + cols - 1) // cols
    W, H = cols * (w + gap) - gap, rows * (h + gap) - gap
    sheet = bytearray(b"\x30" * (W * H * 3))
    for i, (iw, ih, px) in enumerate(imgs):
        x0, y0 = (i % cols) * (w + gap), (i // cols) * (h + gap)
        for y in range(min(ih, h)):
            o = ((y0 + y) * W + x0) * 3
            sheet[o:o + iw * 3] = px[y * iw * 3:(y + 1) * iw * 3]
    write_png(out, W, H, bytes(sheet))
    print(f"{len(imgs)} frames -> {out}")


if __name__ == "__main__":
    main()
