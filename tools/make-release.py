#!/usr/bin/env python3
"""Make the zip players download (run from the project folder). From DQIX Enhanced.

  tools/make-release.py <out dir>      (the zip goes in <out dir>/stable or <out dir>/nightly)

  DQIV-Enhanced-<version>.zip   the project as committed (git archive of HEAD): BUILD.bat,
                                the setup, the recompiler, the runtime... No game code, no ROM,
                                no party chat text: players build it from their own copies.

It unzips into a folder called DQIV-Enhanced. The .bat and .txt files get Windows line endings.
"""
import copy, io, os, re, subprocess, sys, zipfile

if len(sys.argv) != 2:
    sys.exit(__doc__)
out = sys.argv[1]
ver = re.search(r'DQIV_VERSION "([^"]+)"', open('runtime/version.h').read()).group(1)
out = os.path.join(out, 'nightly' if 'nightly' in ver else 'stable')
os.makedirs(out, exist_ok=True)
tar = subprocess.run(['git', 'archive', '--format=zip', '--prefix=DQIV-Enhanced/', 'HEAD'], check=True, capture_output=True).stdout
src = zipfile.ZipFile(io.BytesIO(tar))
p = os.path.join(out, f'DQIV-Enhanced-{ver}.zip')
bad = [i.filename for i in src.infolist() if re.search(r'\.(nds|sav|obb|mpt)$', i.filename, re.I)]
if bad:
    sys.exit(f"refusing: game files in the commit: {bad[:5]}")
with zipfile.ZipFile(p, 'w', zipfile.ZIP_DEFLATED) as z:
    for info in src.infolist():
        data = src.read(info)
        if info.filename.lower().endswith(('.bat', '.txt', '.ps1')):
            data = data.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
        o = copy.copy(info)
        o.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(o, data)
print(p, os.path.getsize(p) // 1024, 'KB,', len(src.infolist()), 'entries')
