#!/usr/bin/env python3
"""Copy the party chat's English lines out of your own Android Dragon Quest IV data.

    tools/extract_partychat.py <main.obb> <out dir>

main.obb (Android/obb/com.square_enix.android_googleplay.dq4/ on the phone; the iOS and
Vita versions have the same files) is a zip. Its assets/msg/en/b0500000.mpt to b0552000.mpt
are the party chat in the same message format as the DS card's, so the DS game can show
them as they are. They stay on your PC: never share them."""
import os, sys, zipfile, re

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
    n = 0
    for name in names:
        data = z.read(name)
        if data[:4] != b"MPT0":
            continue
        path = os.path.join(out, os.path.basename(name))
        old = open(path, "rb").read() if os.path.exists(path) else None
        if old != data:
            with open(path, "wb") as f:
                f.write(data)
        n += 1
    print(f"party chat: {n} files")

main()
