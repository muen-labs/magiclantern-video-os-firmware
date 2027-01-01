#!/usr/bin/env python3
"""Extract the first FourIn3OutDevelopPath job from a 700D MLP2.BIN probe dump.
Writes mlp_engine_recipe_700d.h with the 700D args, ROM list addresses and the
RAM-resident lists/tables captured by the probe."""
import struct, sys
src = sys.argv[1]; out = sys.argv[2]
b = open(src, 'rb').read()
pos = 0; job = None
while pos + 24 <= len(b):
    t, ln, tu, lr, a0, a1 = struct.unpack_from('<6I', b, pos)
    p = pos + 24
    if t == ord('A') and job is None:
        job = {}
        q = 0
        while q + 12 <= ln:
            tag, off, l = struct.unpack_from('<3I', b, p + q)
            job[(struct.pack('>I', tag).decode(), off)] = b[p + q + 12:p + q + 12 + l]
            q += 12 + ((l + 3) & ~3)
    pos = p + ((ln + 3) & ~3)
if job is None or ('ARGS', 0) not in job:
    print('NO ARGS record captured'); sys.exit(1)
print('captured blocks:', sorted(job.keys()))
args = struct.unpack('<56I', job[('ARGS', 0)])
def fnv(data):
    h = 0x811C9DC5
    for c in data:
        h ^= c; h = (h * 0x01000193) & 0xffffffff
    return h
L = []
L.append('/* Generated from an MLP2 probe dump')
L.append(' * (Canon EOS 700D 1.1.5, RAW photo, first FourIn3OutDevelopPath job via Mem1ToYuv). */')
L.append('#define MLP3D_ARGS_WORDS 56')
L.append('static const uint32_t mlp3d_args[56] = {')
for i in range(0, 56, 8):
    L.append('    ' + ', '.join('0x%08X' % x for x in args[i:i+8]) + ',')
L.append('};')
for off in (8, 12, 16, 20, 24, 28, 32):
    if ('LIST', off) not in job:
        L.append('/* list @%d MISSING from capture */' % off)
        continue
    d = job[('LIST', off)]
    n = len(d) // 4
    w = struct.unpack('<%dI' % n, d)
    ptr = args[off // 4]
    if ptr >= 0xF8000000:
        L.append('/* list @%d lives in ROM at %08X: %d pairs, FNV-1a %08X */' % (off, ptr, n // 2, fnv(d + b'\xff\xff\xff\xff')))
        L.append('#define MLP3D_LIST%d_ROM 0x%08X' % (off, ptr))
        L.append('#define MLP3D_LIST%d_PAIRS %d' % (off, n // 2))
        L.append('#define MLP3D_LIST%d_FNV 0x%08X' % (off, fnv(d + b'\xff\xff\xff\xff')))
    else:
        L.append('/* list @%d was in RAM at %08X: %d pairs */' % (off, ptr, n // 2))
        L.append('static const uint32_t mlp3d_list%d[%d] = {' % (off, n + 1))
        for i in range(0, n, 2):
            L.append('    0x%08X, 0x%08X,' % (w[i], w[i+1]))
        L.append('    0xFFFFFFFF,')
        L.append('};')
for off, name in ((36, 'ppr'), (40, 'obinteg'), (44, 'c0f21000')):
    if ('TABL', off) not in job:
        L.append('/* table @%d (%s) MISSING from capture */' % (off, name))
        continue
    d = job[('TABL', off)]
    n = len(d) // 4
    w = struct.unpack('<%dI' % n, d)
    L.append('/* table @%d (%s), was at %08X, %d bytes */' % (off, name, args[off // 4], len(d)))
    L.append('static const uint32_t mlp3d_tab_%s[%d] = {' % (name, n))
    for i in range(0, n, 8):
        L.append('    ' + ', '.join('0x%08X' % x for x in w[i:i+8]) + ',')
    L.append('};')
open(out, 'w').write('\n'.join(L) + '\n')
print('ok', out)
