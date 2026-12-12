#!/usr/bin/env python3
"""Apply the first endian portability changes to the pinned upstream tree.

Every original fragment must appear exactly once. No files are changed if
any fragment is missing or ambiguous. Re-running on already patched files
is safe; missing or ambiguous fragments are rejected.
"""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]

def pair(old, new):
    return (old, new)

def include_after(anchor):
    return pair(anchor, anchor + '\n#include "g3_endian.h"')

EE = [include_after('#include <immintrin.h>')]
for bits, off in [(16, '0xFFFFFF'), (32, '0xFFFFFF'), (64, '0xFFFFF8')]:
    n = bits // 8
    ptr = f'p + (a & {off})'
    EE += [pair(f'{{ uint{bits}_t v; memcpy(&v, {ptr}, {n}); return v; }}',
                f'{{ return g3_load_le{bits}({ptr}); }}'),
           pair(f'{{ memcpy({ptr}, &v, {n}); return; }}',
                f'{{ g3_store_le{bits}({ptr}, v); return; }}')]
IOP = [include_after('#include <string.h>')]
for bits in (16, 32):
    n = bits // 8
    IOP += [pair(f'{{ uint{bits}_t v; memcpy(&v, iop_hptr(a), {n}); return v; }}',
                 f'{{ return g3_load_le{bits}(iop_hptr(a)); }}'),
            pair(f'{{ memcpy(iop_hptr(a), &v, {n}); return; }}',
                 f'{{ g3_store_le{bits}(iop_hptr(a), v); return; }}')]
PATCHES = {
    'runtime/include/ee_recomp.h': EE,
    'runtime/include/iop_recomp.h': IOP,
    'runtime/src/memory.h': [
        pair('inline u32 iop_rd32(u32 a) { u32 v; memcpy(&v, iop_ptr(a), 4); return v; }',
             'inline u32 iop_rd32(u32 a) { return g3_load_le32(iop_ptr(a)); }'),
        pair('inline void iop_wr32(u32 a, u32 v) { memcpy(iop_ptr(a), &v, 4); }',
             'inline void iop_wr32(u32 a, u32 v) { g3_store_le32(iop_ptr(a), v); }')],
    'runtime/src/main.cpp': [
        pair('    u32 entry, phoff;\n    u16 phnum;\n    memcpy(&entry, &elf[24], 4);\n    memcpy(&phoff, &elf[28], 4);\n    memcpy(&phnum, &elf[44], 2);',
             '    u32 entry = g3_load_le32(&elf[24]);\n    u32 phoff = g3_load_le32(&elf[28]);\n    u16 phnum = g3_load_le16(&elf[44]);'),
        pair('        memcpy(ph, &elf[phoff + i * 32], 32);',
             '        for (unsigned j = 0; j < 8; ++j)\n            ph[j] = g3_load_le32(&elf[phoff + i * 32 + j * 4]);')],
}

def main():
    staged = {}
    for name, changes in PATCHES.items():
        path = ROOT / name
        raw = path.read_bytes()
        crlf = b'\r\n' in raw
        source = raw.decode('utf-8').replace('\r\n', '\n')
        current = source
        for old, new in changes:
            if current.count(new) == 1:
                continue
            if current.count(old) != 1 or new in current:
                raise ValueError(f'{name}: missing or ambiguous fragment: {old[:100]!r}')
            current = current.replace(old, new, 1)
        if current != source:
            staged[path] = current.replace('\n', '\r\n').encode() if crlf else current.encode()
    for path, data in staged.items():
        path.write_bytes(data)
        print('Patched', path.relative_to(ROOT))
    if not staged:
        print('Already patched')

if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError) as err:
        sys.exit(f'Patch failed: {err}')
