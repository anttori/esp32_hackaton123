"""Disassemble ESP32 app image and harvest call sites with constant arguments.

Usage: python disasm.py [dump/flash.bin] [app_offset]
"""
import collections
import struct
import sys

import capstone as cs

path = sys.argv[1] if len(sys.argv) > 1 else "dump/flash.bin"
base = int(sys.argv[2], 0) if len(sys.argv) > 2 else 0x10000
d = open(path, "rb").read()

assert d[base] == 0xE9
nseg = d[base + 1]
entry = struct.unpack("<I", d[base + 4:base + 8])[0]
off = base + 24
segs = []
for _ in range(nseg):
    addr, ln = struct.unpack("<II", d[off:off + 8])
    segs.append((addr, d[off + 8:off + 8 + ln], off + 8))
    off += 8 + ln
print(f"entry=0x{entry:08x}")
for a, s, fo in segs:
    print(f"  seg load=0x{a:08x} len=0x{len(s):06x} file=0x{fo:06x}")

md = cs.Cs(cs.CS_ARCH_XTENSA, cs.CS_MODE_XTENSA_ESP32)
md.skipdata = False


def read32(vaddr):
    for a, s, _ in segs:
        if a <= vaddr < a + len(s) - 3:
            return struct.unpack("<I", s[vaddr - a:vaddr - a + 4])[0]
    return None


def cstr(vaddr):
    for a, s, _ in segs:
        if a <= vaddr < a + len(s):
            e = s.find(b"\0", vaddr - a)
            raw = s[vaddr - a:e]
            if 2 <= len(raw) < 80 and all(32 <= c < 127 for c in raw):
                return raw.decode()
    return None


calls = collections.defaultdict(list)  # target -> [(site, {reg: val})]
listing = []
for a, s, _ in segs:
    if not (0x400C0000 <= a < 0x40400000):
        continue
    regs = {}
    def walk(s, a):
        i = 0
        while i < len(s):
            got = next(md.disasm(s[i:i + 3], a + i, count=1), None)
            if got is None or got.mnemonic == ".byte":
                i += 1
                continue
            yield got
            i += got.size
    for ins in walk(s, a):
        listing.append(ins)
        m, ops = ins.mnemonic, ins.op_str
        parts = [p.strip() for p in ops.split(",")]
        if m in ("movi", "movi.n") and len(parts) == 2:
            try:
                regs[parts[0]] = int(parts[1], 0)
            except ValueError:
                pass
        elif m == "l32r" and len(parts) == 2:
            try:
                b = ins.bytes
                imm16 = b[1] | (b[2] << 8)
                lit = ((ins.address + 3) & ~3) + ((imm16 - 0x10000) << 2)
                v = read32(lit)
                if v is not None:
                    regs[parts[0]] = v
            except ValueError:
                pass
        elif m in ("mov", "mov.n") and len(parts) == 2:
            regs[parts[0]] = regs.get(parts[1])
        elif m.startswith("call"):
            if m.startswith("callx"):
                tgt = None
            else:
                b = ins.bytes
                raw = (b[0] | (b[1] << 8) | (b[2] << 16)) >> 6
                if raw & 0x20000:
                    raw -= 0x40000
                tgt = (ins.address & ~3) + (raw << 2) + 4
            calls[tgt].append((ins.address, {r: regs.get(r) for r in ("a10", "a11", "a12", "a13")}))
            regs = {}
        elif m in ("ret", "ret.n", "retw", "retw.n", "j", "jx", "entry"):
            regs = {}
        elif parts and parts[0] in regs and m not in ("s32i", "s32i.n", "s8i", "s16i", "beqz", "bnez", "beqi", "bnei", "bltui", "bgeui"):
            regs.pop(parts[0], None)

if __name__ == "__main__":
    import pickle
    pickle.dump({k: v for k, v in calls.items()}, open("dump/calls.pkl", "wb"))
    print(f"{sum(map(len, calls.values()))} call sites, {len(calls)} targets")
