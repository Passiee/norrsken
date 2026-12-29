#!/usr/bin/env python3
"""Turns an m68k ELF linked at address 0 into an Atari .PRG; link with --emit-relocs."""
import struct, sys
e = open(sys.argv[1],'rb').read()
shoff, = struct.unpack('>I', e[32:36]); n, = struct.unpack('>H', e[48:50])
S = [struct.unpack('>10I', e[shoff+i*40:shoff+i*40+40]) for i in range(n)]
al = [s for s in S if s[2] & 2 and s[5]]
prog = [s for s in al if s[1] == 1]; bss = [s for s in al if s[1] == 8]
end = max(s[3]+s[5] for s in prog); end += end & 1
img = bytearray(end)
for s in prog: img[s[3]:s[3]+s[5]] = e[s[4]:s[4]+s[5]]
bsz = max((s[3]+s[5] for s in bss), default=end)-end
rel = set()
for s in S:
    if s[1] != 4 or not S[s[7]][2] & 2: continue
    for o in range(s[4], s[4]+s[5], 12):
        off, info, _ = struct.unpack('>IIi', e[o:o+12]); t = info & 255
        if t == 1: rel.add(off)                      # R_68K_32
        elif t not in (0,4,5,6): sys.exit(f'unknown relocation {t} @ {off:#x}')
rel = sorted(rel); fix = b'\0\0\0\0'
if rel:
    fix = bytearray(struct.pack('>I', rel[0])); p = rel[0]
    for r in rel[1:]:
        d = r-p; assert d % 2 == 0
        while d > 254: fix.append(1); d -= 254
        fix.append(d); p = r
    fix.append(0)
open(sys.argv[2],'wb').write(struct.pack('>HIIIIIIH', 0x601a, end, 0, bsz, 0, 0, 0, 0)+img+fix)
print(f'{sys.argv[2]}: program {end} bytes, bss {bsz} bytes, {len(rel)} relocations')
