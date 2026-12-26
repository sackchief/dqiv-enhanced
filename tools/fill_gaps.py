#!/usr/bin/env python3
"""Add the functions `dsd init` missed to its symbol map.

  fill_gaps.py <extract dir> <dsd config arm9 dir>

dsd finds functions by following calls from the entry point. Functions only
reached through pointers (C++ virtual functions, callback tables) can be left
out: in DQ IV, most of overlay 3's battle classes. Every stretch of a code
section that no function covers is scanned here for function starts (a
prologue: Thumb `push {..., lr}`, ARM `stmdb sp!, {..., lr}`, or the address
a pointer in the module's data points to), and each start becomes a function
that runs to the next known symbol. The symbols.txt files are rewritten in
place with the new functions added (marked `fill_gaps`).

Prints, per module, how many functions were added and how many code bytes
are still not covered by any function.
"""
import os
import re
import struct
import sys

SYM = re.compile(r"^(\S+) kind:function\((arm|thumb)(?:,size=0x([0-9a-f]+))?[^)]*\) addr:0x([0-9a-f]+)")
ANY = re.compile(r" addr:0x([0-9a-f]+)")
SEC = re.compile(r"^\s*(\.\w+)\s+start:0x([0-9a-f]+) end:0x([0-9a-f]+) kind:(\w+)")


def u16(b, o): return struct.unpack_from("<H", b, o)[0]
def u32(b, o): return struct.unpack_from("<I", b, o)[0]


def thumb_prologue(data, o):
    hw = u16(data, o)
    return (hw & 0xFF00) == 0xB500 and hw & 0xFF          # push {rlist, lr} with at least one low register


def arm_prologue(data, o):
    w = u32(data, o)
    return (w & 0xFFFF4000) == 0xE92D4000                   # stmdb sp!, {..., lr}


def fill(data, base, cfg_dir):
    symp = os.path.join(cfg_dir, "symbols.txt")
    lines = open(symp).read().splitlines()
    funcs, addrs = {}, set()
    for l in lines:
        m = SYM.match(l.strip())
        if m:
            funcs[int(m.group(4), 16)] = (m.group(2) == "thumb", int(m.group(3) or "0", 16))
        a = ANY.search(l)
        if a:
            addrs.add(int(a.group(1), 16))
    code = []
    for l in open(os.path.join(cfg_dir, "delinks.txt")):
        m = SEC.match(l)
        if m and m.group(4) == "code":
            code.append((int(m.group(2), 16), int(m.group(3), 16)))
    # pointers into the module's code from anywhere in its image: candidate entries (bit 0 = Thumb)
    ptrs = {}
    for o in range(0, len(data) - 3, 4):
        v = u32(data, o)
        for s, e in code:
            if s <= (v & ~1) < e:
                ptrs[v & ~1] = bool(v & 1)
    added = []
    for s, e in code:
        covered = sorted((a, a + max(sz, 2)) for a, (t, sz) in funcs.items() if s <= a < e)
        pos, gaps = s, []
        for a, b in covered:
            if a > pos:
                gaps.append((pos, a))
            pos = max(pos, b)
        if pos < e:
            gaps.append((pos, e))
        for gs, ge in gaps:
            starts = []
            for a in range(gs, ge - 1, 2):
                o = a - base
                prev = u16(data, o - 2) if a - 2 >= gs else None
                if a in ptrs and ptrs[a] and (prev is None or is_end(data, o - 2) or thumb_prologue(data, o)) \
                        and not (prev is not None and (prev & 0xF800) == 0xF000):
                    # a Thumb code pointer (vtables, callbacks) lands here, after the end of what comes before
                    starts.append((a, True))
                elif a % 4 == 0 and a + 4 <= ge and arm_prologue(data, o):
                    starts.append((a, False))
                elif thumb_prologue(data, o) and (a in ptrs or a == gs or (a - 2 >= gs and is_end(data, a - 2 - base))):
                    starts.append((a, True))
            for a, thumb in starts:
                funcs[a] = (thumb, 0)
                added.append((a, thumb))
    if not added:
        return 0, uncovered(funcs, code)
    allsyms = sorted(addrs | {a for a, _ in added})
    ends = [e for _, e in code]
    out = list(lines)
    for a, thumb in sorted(added):
        nxt = min([x for x in allsyms if x > a] + [e for s, e in code if s <= a < e])
        size = nxt - a
        funcs[a] = (thumb, size)
        out.append(f"func_fill_{a:08x} kind:function({'thumb' if thumb else 'arm'},size={size:#x}) addr:{a:#010x} fill_gaps")
    open(symp, "w").write("\n".join(out) + "\n")
    return len(added), uncovered(funcs, code)


def is_end(data, o):
    """The halfword before: a Thumb return (`pop {..., pc}`, `bx lr`) or padding, so a new function may start here."""
    hw = u16(data, o)
    return (hw & 0xFF00) == 0xBD00 or hw == 0x4770 or hw == 0x0000 or hw == 0x46C0


def uncovered(funcs, code):
    n = 0
    for s, e in code:
        cov = sorted((a, a + sz) for a, (t, sz) in funcs.items() if s <= a < e)
        pos = s
        for a, b in cov:
            if a > pos:
                n += a - pos
            pos = max(pos, b)
        n += max(0, e - pos)
    return n


def main():
    ext, cfg = sys.argv[1], sys.argv[2]
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "recomp"))
    from build import load_simple_yaml as yl
    class yaml_lite: load = staticmethod(yl)
    jobs = [("main", os.path.join(ext, "arm9/arm9.bin"), yaml_lite.load(os.path.join(ext, "arm9/arm9.yaml"))["base_address"], cfg)]
    for ov in yaml_lite.load(os.path.join(ext, "arm9_overlays/overlays.yaml"))["overlays"]:
        d = os.path.join(cfg, "overlays", f"ov{ov['id']:03d}")
        if os.path.exists(os.path.join(d, "symbols.txt")):
            jobs.append((f"ov{ov['id']:03d}", os.path.join(ext, "arm9_overlays", ov["file_name"]), ov["base_address"], d))
    for name, path, base, d in jobs:
        n, left = fill(open(path, "rb").read(), base, d)
        if n or left:
            print(f"{name}: {n} functions added, {left} code bytes not in any function")


if __name__ == "__main__":
    main()
