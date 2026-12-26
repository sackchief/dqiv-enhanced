#!/usr/bin/env python3
"""Copy the party chat's English lines out of your own Android Dragon Quest IV data.

    tools/extract_partychat.py <main.obb> <out dir>

main.obb (Android/obb/com.square_enix.android_googleplay.dq4/ on the phone; the iOS and
Vita versions have the same files) is a zip. Its assets/msg/en/b0500000.mpt to b0552000.mpt
are the party chat in the DS card's message format. On the way out a few things the mobile
version does differently from the DS one are put right (the list follows scbroede's
dq4-partychat-patcher, github.com/scbroede/dq4-partychat-patcher):
  - its dash and quote marks are the DS font's;
  - its line breaks ("\\r") are the DS one ("\\n");
  - each line gets the speaker's voice blips (the mobile version has none: @c0@);
  - a few lines that lost their speaker's name get it back.
They stay on your PC: never share them."""
import os, sys, zipfile, re, struct

# @c1@ high voice, @c2@ normal (men and animals), @c3@ low (Ragnar); by the name's first letters
VOICE = {b"Alen": 1, b"Meen": 1, b"Maya": 1, b"Orif": 1, b"Heal": 1, b"Aign": 1, b"Rose": 1,
         b"Kiry": 2, b"Bory": 2, b"Torn": 2, b"Psar": 2, b"Tom ": 2, b"Hank": 2, b"Spar": 2,
         b"Ooja": 2, b"Hard": 2, b"Laur": 2, b"Fido": 2, b"Mary": 2, b"Ragn": 3}
# (file, line number in the file): the speaker's name the mobile line lost
NAMES = {(501, 39): b"Healie", (501, 40): b"Healie", (505, 208): b"Kiryl", (529, 31): b"Kiryl",
         (543, 126): b"Sparkie"}

def fix(num, i, s):
    if (num, i) in NAMES:
        s = s.replace(b"@a@b", b"@a" + NAMES[(num, i)] + b"@b", 1)
    s = s.replace(b"@aHoffman@b", b"@aHank Hoffman@b")
    s = s.replace(b"\xe2\x80\x94", b"\xe2\x93\x9a\xe2\x93\x9b")     # dash
    s = s.replace(b"\xe2\x80\x98", b"\xe2\x93\x97")                 # quote marks, as in the DS's own lines
    s = s.replace(b"\xe2\x80\x99", b"\xe2\x93\x98")
    s = s.replace(b"\r \n", b"\n").replace(b"\r ", b"\n").replace(b"\r", b"\n")
    if s.startswith(b"@a"):
        v = VOICE.get(s[2:6])
    elif s.startswith(b"@a@b") or s.startswith(b"@b"):
        v = 1 if num == 501 else None                              # the children of chapter 1
    else:
        v = None
    if v:
        s = s.replace(b"@c0@", b"@c%d@" % v)
    return s

def rebuild(num, data):
    """MPT0: header (magic, size, first id, last id, count, index offset, index size, text size),
    an index of 6-byte entries (id offset, length, text offset / 4), then the texts, 4-aligned
    with 0xFE."""
    hs, isz = struct.unpack_from("<II", data, 20)
    n = isz // 6
    index = bytearray(data[hs:hs + isz])
    out = bytearray(); fixed = 0
    for i in range(n):
        _, length, at = struct.unpack_from("<HHH", index, i * 6)
        s = data[hs + isz + at * 4: hs + isz + at * 4 + length]
        t = fix(num, i, s)
        fixed += t != s
        struct.pack_into("<HH", index, i * 6 + 2, len(t), len(out) // 4)
        out += t + b"\xfe" * (-len(t) % 4)
    head = bytearray(data[:hs])
    struct.pack_into("<I", head, 4, hs + isz + len(out))
    struct.pack_into("<I", head, 28, len(out))
    return bytes(head + index + out), fixed

def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    obb, out = sys.argv[1], sys.argv[2]
    try:
        z = zipfile.ZipFile(obb)
    except (OSError, zipfile.BadZipFile) as e:
        sys.exit(f"{obb}: not the game's main.obb ({e})")
    names = [n for n in z.namelist() if re.fullmatch(r"assets/msg/en/b05\d{5}\.mpt", n)]
    if len(names) < 40:
        sys.exit(f"{obb}: no party chat in it (found {len(names)} of the 46 files): is it Dragon Quest IV's main.obb?")
    os.makedirs(out, exist_ok=True)
    n = fixed = 0
    for name in names:
        data = z.read(name)
        if data[:4] != b"MPT0":
            continue
        num = int(os.path.basename(name)[1:8]) // 1000
        data, f = rebuild(num, data)
        fixed += f
        path = os.path.join(out, os.path.basename(name))
        old = open(path, "rb").read() if os.path.exists(path) else None
        if old != data:
            with open(path, "wb") as fo:
                fo.write(data)
        n += 1
    print(f"party chat: {n} files, {fixed} lines put right for the DS")

main()
