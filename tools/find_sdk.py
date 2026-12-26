#!/usr/bin/env python3
"""Find the Nitro SDK routines the runtime replaces, by their code, in any DS ROM.

  find_sdk.py <extract dir> <out dir>

The runtime runs the game's threads on native coroutines (runtime/threads.c),
which needs the SDK's thread switch replaced: OS_SaveContext, OS_LoadContext
and OS_IrqHandler_ThreadSwitch, on both CPUs, plus a few addresses those
routines use (the thread list, the queue of threads woken by interrupts, the
coprocessor context helpers) and the OSThread field offsets. They are the
same SDK code in every game, at different addresses, so they are found by
their instructions (literal-pool words masked), never by a fixed address.

Writes:
  <out>/hle.txt        ARM9 functions the runtime provides (recomp/build.py --hle)
  <out>/hle7.txt       the same for the ARM7 (recomp/arm7.py --hle)
  <out>/sdk_config.c   the addresses and offsets, for runtime/threads.c
Exits with an error naming what wasn't found.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "recomp"))
from build import load_simple_yaml  # noqa: E402
from arm7 import load_arm7          # noqa: E402

ANY = None   # wildcard word (a literal-pool load's offset differs between builds)


def words(data):
    return struct.unpack_from(f"<{len(data) // 4}I", data, 0)


def find(mods, pattern, masks=None):
    """Every (module, address) where `pattern` (32-bit words, ANY = any word; masks: per-word
    bits that must match) starts, word-aligned."""
    hits = []
    for name, base, data in mods:
        w = words(data[: len(data) & ~3])
        for i in range(len(w) - len(pattern) + 1):
            ok = True
            for k, p in enumerate(pattern):
                if p is ANY:
                    continue
                m = masks[k] if masks and masks[k] is not None else 0xFFFFFFFF
                if (w[i + k] & m) != (p & m):
                    ok = False
                    break
            if ok:
                hits.append((name, base + 4 * i, w, i))
    return hits


def ldr_literal(w, i):
    """The word an `ldr rX, [pc, #imm]` at word index i loads."""
    ins = w[i]
    assert (ins & 0x0F7F0000) == 0x051F0000, f"{ins:08x} is not ldr rX, [pc, #imm]"
    off = ins & 0xFFF
    j = i + 2 + (off // 4 if ins & (1 << 23) else -off // 4)
    return w[j]


def one(hits, what):
    if len(hits) != 1:
        raise SystemExit(f"find_sdk.py: {what}: found {len(hits)} times (expected once)")
    return hits[0]


LDR_PC_MASK = 0xFFFFF000      # ldr rX, [pc, #imm]: the offset varies


def find_cpu(mods, arm9):
    r = {}
    # OS_SaveContext. ARM9: push {r0, lr}; add r0, r0, #0x48; ldr r1, =CP_SaveContext; blx r1; pop {r0, lr}; then as the ARM7:
    # add r1, r0, #0; mrs r2, cpsr; str r2, [r1], #4; mov r0, #0xd3; msr cpsr_c, r0; str sp, [r1, #0x40]; msr cpsr_c, r2;
    # mov r0, #1; stmia r1, {r0-lr}; add r0, pc, #8; str r0, [r1, #0x3c]  -> resumes at (add r0, pc, #8) + 16
    tail = [0xE2801000, 0xE10F2000, 0xE4812004, 0xE3A000D3, 0xE121F000, 0xE581D040, 0xE121F002, 0xE3A00001, 0xE8817FFF, 0xE28F0008]
    if arm9:
        pat = [0xE92D4001, 0xE2800048, 0xE59F1000, 0xE12FFF31, 0xE8BD4001] + tail
        name, a, w, i = one(find(mods, pat, [None, None, LDR_PC_MASK] + [None] * 12), "ARM9 OS_SaveContext")
        r["save"] = (name, a)
        r["cp_save"] = ldr_literal(w, i + 2)
        r["resume_saved"] = a + 4 * (5 + 9) + 16
        pat = [0xE92D4001, 0xE2800048, 0xE59F1000, 0xE12FFF31, 0xE8BD4001, 0xE10F1000, 0xE3C1101F, 0xE38110D3, 0xE121F001, 0xE4901004]
        name, a, w, i = one(find(mods, pat, [None, None, LDR_PC_MASK] + [None] * 7), "ARM9 OS_LoadContext")
        r["load"] = (name, a)
        r["cp_restore"] = ldr_literal(w, i + 2)
    else:
        name, a, w, i = one(find(mods, tail), "ARM7 OS_SaveContext")
        r["save"] = (name, a)
        r["cp_save"] = r["cp_restore"] = 0
        r["resume_saved"] = a + 4 * 9 + 16
        pat = [0xE10F1000, 0xE3C1101F, 0xE38110D3, 0xE121F001, 0xE4901004]
        name, a, w, i = one(find(mods, pat), "ARM7 OS_LoadContext")
        r["load"] = (name, a)
    # OS_IrqHandler_ThreadSwitch: ldr r12, =OSi_IrqThreadQueue; mov r3, #0; ldr r12, [r12]; mov r2, #1; cmp r12, #0; beq ...;
    # loop: str r2, [r12, #state]; str r3, [r12, #q1]; str r3, [r12, #q2]; ldr r0, [r12, #link]; str r3, [r12, #link] ...
    pat = [0xE59FC000, 0xE3A03000, 0xE59CC000, 0xE3A02001, 0xE35C0000, 0x0A000000, 0xE58C2000, 0xE58C3000, 0xE58C3000, 0xE59C0000, 0xE58C3000]
    m = [LDR_PC_MASK, None, None, None, None, 0xFF000000, 0xFFFFF000, 0xFFFFF000, 0xFFFFF000, 0xFFFFF000, 0xFFFFF000]
    name, a, w, i = one(find(mods, pat, m), f"ARM{9 if arm9 else 7} OS_IrqHandler_ThreadSwitch")
    r["irq_switch"] = (name, a)
    r["irq_queue"] = ldr_literal(w, i)
    r["off_state"], r["off_q1"], r["off_q2"], r["off_link"] = (w[i + k] & 0xFFF for k in (6, 7, 8, 9))
    # ... then ldr r12, =OSi_ThreadInfo, and the scan for a ready thread: ldrhne r0, [r1, #state]; cmpne r0, #1; ldrne r1, [r1, #next]
    j = next(k for k in range(i + 11, i + 40) if (w[k] & LDR_PC_MASK) == 0xE59FC000 and ldr_literal(w, k) != r["irq_queue"])
    r["threadinfo"] = ldr_literal(w, j)
    k = next(k for k in range(j, j + 30) if (w[k] & 0xFFF0F0F0) == 0x11D000B0 and (w[k + 1] & 0xFFFFFFFF) == 0x13500001)
    r["off_list_next"] = w[k + 2] & 0xFFF
    st = ((w[k] >> 4) & 0xF0) | (w[k] & 0xF)
    if st != r["off_state"]:
        raise SystemExit(f"find_sdk.py: thread state offsets differ ({st:#x}, {r['off_state']:#x})")
    return r


def main():
    ext, out = sys.argv[1], sys.argv[2]
    rd = lambda p: open(os.path.join(ext, p), "rb").read()
    y = lambda p: load_simple_yaml(os.path.join(ext, p))
    mods9 = [("main", y("arm9/arm9.yaml")["base_address"], rd("arm9/arm9.bin")),
             ("itcm", y("arm9/itcm.yaml")["base_address"], rd("arm9/itcm.bin"))]
    mods7 = [(m.name, m.base, m.data) for m in load_arm7(ext)]
    r9, r7 = find_cpu(mods9, True), find_cpu(mods7, False)
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, "hle.txt"), "w") as f:
        f.write("# Made by tools/find_sdk.py from this ROM: SDK functions the runtime provides (runtime/threads.c)\n")
        for k, n in (("save", "OS_SaveContext"), ("load", "OS_LoadContext"), ("irq_switch", "OS_IrqHandler_ThreadSwitch")):
            f.write(f"{r9[k][0]} {r9[k][1]:08x} {n}\n")
    with open(os.path.join(out, "hle7.txt"), "w") as f:
        f.write("# Made by tools/find_sdk.py from this ROM: SDK functions the runtime provides (runtime/threads.c)\n")
        for k, n in (("save", "OS_SaveContext7"), ("load", "OS_LoadContext7"), ("irq_switch", "OS_IrqHandler_ThreadSwitch7")):
            f.write(f"{r7[k][0]} {r7[k][1]:08x} {n}\n")
    keys = ["cp_save", "cp_restore", "resume_saved", "threadinfo", "irq_queue", "off_state", "off_list_next", "off_q1", "off_q2", "off_link"]
    with open(os.path.join(out, "sdk_config.c"), "w") as f:
        f.write("/* Made by tools/find_sdk.py from this ROM: where the SDK's thread system is (runtime/threads.c). */\n")
        f.write('#include "sdk_config.h"\n')
        for cpu, r in (("9", r9), ("7", r7)):
            f.write(f"const SdkThreads g_sdk{cpu} = {{ " + ", ".join(f".{k} = {r[k]:#x}" for k in keys) + " };\n")
    for cpu, r in (("ARM9", r9), ("ARM7", r7)):
        print(cpu, " ".join(f"{k}={v[0]}:{v[1]:08x}" if isinstance(v, tuple) else f"{k}={v:#x}" for k, v in r.items()))


if __name__ == "__main__":
    main()
