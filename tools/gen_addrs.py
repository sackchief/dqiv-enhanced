#!/usr/bin/env python3
"""games/dqiv/<ver>/addrs.txt -> C file defining the runtime's game addresses
(runtime/game_addrs.h declares them). The runtime's C holds no addresses itself:
another version of the game only needs its own addrs.txt."""
import sys, re
src, out = sys.argv[1], sys.argv[2]
defs = []
for line in open(src):
    line = line.split("#")[0].split()
    if len(line) == 2:
        defs.append((line[0], int(line[1], 16)))
hdr = open("runtime/game_addrs.h").read()
want = re.findall(r"^extern const uint32_t ga_(\w+);", hdr, re.M)
have = dict(defs)
missing = [w for w in want if w not in have]
if missing:
    sys.exit(f"{src}: missing {', '.join(missing)}")
with open(out + ".tmp", "w") as f:
    f.write("/* Made by tools/gen_addrs.py from %s: don't edit. */\n#include <stdint.h>\n" % src)
    for w in want:
        f.write(f"const uint32_t ga_{w} = 0x{have[w]:08x}u;\n")
import os, filecmp
if os.path.exists(out) and filecmp.cmp(out, out + ".tmp", shallow=False): os.remove(out + ".tmp")
else: os.replace(out + ".tmp", out)
