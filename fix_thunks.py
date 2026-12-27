#!/usr/bin/env python3
"""Give Wine ARM64X DLLs the same x64 import-thunk prologue that Wine uses on x86_64.

The linker emits a bare `jmp *__imp_x(%rip)` for forwarded x64 exports of ARM64X DLLs.
Wine's x86_64 builds put `lea 0(%rsp),%rsp` (a no-op) in front of it. Programs that look
at export prologues can mistake the bare jump for a hook. This rewrites only those
16-byte linker thunks. It never touches a game's files.

Port of the winebuild patch by TimmyTurner51 (github.com/TimmyTurner51/fh6-wine-fex).
SPDX-License-Identifier: LGPL-2.1-or-later
"""
import argparse, struct, sys
from pathlib import Path

PROLOG = bytes.fromhex("488da42400000000")
ARM64 = 0xAA64


class PE:
    def __init__(self, data):
        self.d = data
        nt = self.u32(0x3C)
        if data[:2] != b"MZ" or data[nt:nt + 4] != b"PE\0\0" or self.u16(nt + 4) != ARM64:
            raise ValueError("not an ARM64/ARM64X PE file")
        opt = nt + 24
        if self.u16(opt) != 0x20B:
            raise ValueError("not PE32+")
        self.headers = first = opt + self.u16(nt + 20)
        self.sections = [struct.unpack_from("<IIII", data, first + i * 40 + 8)
                         for i in range(self.u16(nt + 6))]
        self.base = self.u64(opt + 24)
        self.checksum = opt + 64
        self.dirs = opt + 112
        if self.u32(opt + 108) <= 12:
            raise ValueError("too few data directories")

    def u16(self, o): return struct.unpack_from("<H", self.d, o)[0]
    def u32(self, o): return struct.unpack_from("<I", self.d, o)[0]
    def u64(self, o): return struct.unpack_from("<Q", self.d, o)[0]

    def off(self, rva, size):
        for _, va, raw, ptr in self.sections:
            if va <= rva and rva - va + size <= raw and ptr + rva - va + size <= len(self.d):
                return ptr + rva - va
        raise ValueError(f"RVA {rva:#x} is not in the file")


def cover(pe, out, rva, size):
    """Grow the section's recorded size if a rewritten thunk now ends past it.

    The last thunk can be the last thing in .text. The x86 translator (FEX) refuses to run
    code beyond the recorded size, so a longer thunk there would crash when called.
    """
    for i, (vsize, va, raw, _) in enumerate(pe.sections):
        if va <= rva and rva + size <= va + raw:
            o = pe.headers + i * 40 + 8
            if struct.unpack_from("<I", out, o)[0] < rva + size - va:
                struct.pack_into("<I", out, o, rva + size - va)
            return


def x64_export_dir(pe, lc):
    """The x64 view's export directory is set by the ARM64X dynamic relocations."""
    sec = pe.u16(lc + 228)
    if not 0 < sec <= len(pe.sections):
        raise ValueError("no ARM64X relocations")
    rva = pe.sections[sec - 1][1] + pe.u32(lc + 224)
    start = pe.off(rva, 8)
    if pe.u32(start) != 1:
        raise ValueError("unknown relocation table version")
    size = pe.u32(start + 4)
    start = pe.off(rva, 8 + size)
    pos, stop, found = start + 8, start + 8 + size, {}
    while pos + 12 <= stop:
        symbol, end = pe.u32(pos), pos + 12 + pe.u32(pos + 8)
        if end > stop:
            break
        pos += 12
        while symbol == 6 and pos + 8 <= end:
            page, block_end = pe.u32(pos), pos + pe.u32(pos + 4)
            if not pos < block_end <= end:
                break
            pos += 8
            while pos + 2 <= block_end:
                entry = pe.u16(pos)
                pos += 2
                if not entry:
                    continue
                kind, log = (entry >> 12) & 3, entry >> 14
                if kind == 1:
                    if log == 2 and pos + 4 <= block_end:
                        found[page + (entry & 0xFFF)] = pe.u32(pos)
                    pos += 1 << log
                elif kind == 2:
                    pos += 2
            pos = block_end
        pos = end
    if pe.dirs not in found:
        raise ValueError("no x64 export directory")
    return found[pe.dirs], found.get(pe.dirs + 4, 0)


def fix(data):
    """Return (new bytes, thunks changed, thunks already correct)."""
    pe = PE(data)
    out = bytearray(data)
    lc_rva = pe.u32(pe.dirs + 8 * 10)
    lc = pe.off(lc_rva, 4)
    if pe.u32(lc) < 232:
        raise ValueError("load config too small")
    lc = pe.off(lc_rva, 232)
    chpe = pe.u64(lc + 200)
    if not chpe:
        raise ValueError("no ARM64EC code")
    chpe = pe.off(chpe - pe.base, 12)
    count = pe.u32(chpe + 8)
    table = pe.off(pe.u32(chpe + 4), count * 8)
    x64 = [(s & ~3, (s & ~3) + n) for s, n in
           struct.iter_unpack("<II", data[table:table + count * 8]) if s & 3 == 2]
    exp_rva, exp_size = x64_export_dir(pe, lc)
    exp = pe.off(exp_rva, 40)
    iat, iat_size = pe.u32(pe.dirs + 8 * 12), pe.u32(pe.dirs + 8 * 12 + 4)
    n = pe.u32(exp + 20)
    funcs = struct.unpack_from(f"<{n}I", data, pe.off(pe.u32(exp + 28), n * 4))
    changed = good = 0
    for f in sorted(set(funcs)):
        if not f or f & 15 or exp_rva <= f < exp_rva + exp_size:
            continue
        if not any(a <= f and f + 16 <= b for a, b in x64):
            continue
        o = pe.off(f, 16)
        code = data[o:o + 16]
        if code[:10] == PROLOG + b"\xff\x25":
            good += 1
            cover(pe, out, f, 16)
            continue
        pad = code[6]
        if code[:2] != b"\xff\x25" or pad not in (0, 0xCC) or set(code[6:]) != {pad}:
            continue
        rel = struct.unpack_from("<i", code, 2)[0]
        target = f + 6 + rel
        if not iat <= target < iat + iat_size or target & 7:
            continue
        out[o:o + 16] = PROLOG + b"\xff\x25" + struct.pack("<i", rel - 8) + bytes([pad, pad])
        cover(pe, out, f, 16)
        changed += 1
    return bytes(out), changed, good


def main():
    p = argparse.ArgumentParser(description="Fix x64 import thunks in Wine ARM64X DLLs")
    p.add_argument("source", type=Path, help="DLL, or a folder of DLLs (never modified)")
    p.add_argument("output", type=Path, nargs="?", help="folder for fixed copies; omit to only check")
    a = p.parse_args()
    if a.output and a.output.resolve() == (a.source if a.source.is_dir() else a.source.parent).resolve():
        p.error("the output folder must differ from the source")
    total = 0
    for f in sorted(a.source.glob("*.dll")) if a.source.is_dir() else [a.source]:
        try:
            new, changed, good = fix(f.read_bytes())
        except (ValueError, struct.error) as e:
            if not a.source.is_dir():
                sys.exit(f"{f.name}: {e}")
            continue
        if changed or good:
            print(f"{f.name}: {changed} to fix, {good} already correct")
        total += changed
        if a.output and changed:
            a.output.mkdir(parents=True, exist_ok=True)
            (a.output / f.name).write_bytes(new)
    print(f"total: {total} {'fixed' if a.output else 'to fix'}")


if __name__ == "__main__":
    main()
