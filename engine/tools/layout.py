#!/usr/bin/env python3
"""Puts the engine together and lists the places the builder page fills. layout.py WORKDIR OUTDIR BANK0 SDBASE (engine/build.sh runs it)
OUTDIR/engine.bin   the ROM up to its last byte that is not 0 (the page fills in the game's data and pads it to 4 MB)
OUTDIR/layout.json  sym  {array: [ROM offset, length]}: the arrays with {0} in m68k/tables/*.c, and h_shk in m68k/hot.s; page/convert.js makes them
                    disk [[ROM offset, address in the original's bank $02, count, 1 or 2 bytes there, bytes here]]: the DISK / DISKW tables
                    ai   [ROM offset, count]: AITAB
                    sh   ROM offset of the SH-2 data"""
import sys, re, json, glob, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from m68klink32 import Obj
W, OUT, bank0, sdbase = sys.argv[1] + '/', sys.argv[2] + '/', int(sys.argv[3], 0), int(sys.argv[4], 0)
SRC = os.path.dirname(os.path.dirname(os.path.abspath(__file__))) + '/m68k/'
SIZE = 1 << 22
code, banks = open(W + 'sh.bin', 'rb').read(), open(W + 'banks.bin', 'rb').read()
assert len(code) <= bank0, 'the code runs into the locations\' data'
assert bank0 + len(banks) <= 0x200000, 'the locations\' data reaches the battery RAM at $200000'
assert sdbase >= 0x204000, 'SH-2 data under the battery RAM'
rom = bytearray(code.ljust(bank0, b'\0') + banks)
rom[0x1A4:0x1A8] = (SIZE - 1).to_bytes(4, 'big')                                             # header: end of the ROM
rom[0x1B0:0x1BC] = b'RA\xF8\x20' + (0x200001).to_bytes(4, 'big') + (0x203FFF).to_bytes(4, 'big')      # battery RAM at the odd bytes

base, addr = {}, {}                                                    # md.map: sections, symbols
for l in open(W + 'md.map'):
    a, n = l.rstrip('\n').split(None, 1); m = re.match(r'\[(\S+) (\S+) (\d+)\]', n)
    if m: base[(m.group(2), m.group(1))] = int(a, 16)
    else: addr[n] = int(a, 16)
bank = rom[addr['loc_bank'] - 0x880000:][:32]


def off(n):                                                            # ROM offset of a symbol; a location's arrays are in the $900000 window
    a = addr[n]; m = re.fullmatch(r'[a-z]+(\d+)', n)
    return a - 0x900000 + bank[int(m.group(1))] * 0x100000 if a >= 0x900000 else a - 0x880000


sym = {}; BYTES = dict(u8=1, char=1, s8=1, u16=2, s16=2, short=2, u32=4, long=4)
for p in sorted(glob.glob(SRC + 'tables/*.c')):
    s = open(p).read()
    for t, n, c, rest in re.findall(r'const (?:unsigned )?(\w+) (\w+)\[(\d+)\] = \{0\};([^\n]*)', s):
        if 'not used' not in rest: sym[n] = [off(n), BYTES[t] * int(c)]
for n in ('hud_txc', 'hud_bg'): sym[n] = [off(n), 2]
sym['loc_tab'] = [off('loc_tab'), 80 * 20]
hot = Obj(W + 'hot.o'); sym['h_shk'] = [off('hot_code') + [v for n, v, *_ in hot.syms if n == 'h_shk'][0], 340]

tab = {}                                                               # the rule tables inside the code
for p in sorted(glob.glob(SRC + '*.c')):
    if p.endswith('/main.c'): continue
    s = open(p).read()
    for n, d, w, a in re.findall(r'(\w+)((?:\[\d+\])+) *= DISK(W?)\(([^)]*)\)', s): tab[n] = (d, w, a)
    for n, d in re.findall(r'(\w+)((?:\[\d+\])+) *= AITAB', s): tab[n] = (d, '', None)
main = Obj(W + 'main.o'); disk = []; ai = None; seen = set()
for name, v, size, _, _, shn in main.syms:
    n = name.split('.')[0]
    if n not in tab or not size: continue
    d, w, ad = tab[n]; k = int(re.findall(r'\d+', d)[-1]); o = base[('main.o', main.secs[shn].name)] - 0x880000 + v; seen.add(n)
    if ad is None: ai = [o, k]; assert size == k; continue
    ad = ad.split(','); e = size // (k * len(ad))
    for j, a in enumerate(ad):
        if a.strip() != 'ZERO': disk.append([o + j * k * e, int(a, 0), k, 2 if w else 1, e])
assert seen == set(tab), 'the compiler worked these tables into the code: %s' % sorted(set(tab) - seen)

for n, (o, l) in sym.items():                                          # nothing of ours may stand where the page writes
    if n == 'loc_tab': assert not any(any(rom[o + 80 * i + 40:o + 80 * i + 80]) for i in range(20))
    else: assert not any(rom[o:o + l]), n
assert ai
for o, n in [(o, k * e) for o, _, k, _, e in disk] + [ai]: assert not any(rom[o + 2:o + n]); rom[o:o + n] = bytes(n)      # the stand-in number of DISK (m68k/main.c)
last = max(i for i in range(len(rom)) if rom[i]) + 1
open(OUT + 'engine.bin', 'wb').write(rom[:last])
json.dump(dict(sym=sym, disk=disk, ai=ai, sh=sdbase, size=SIZE), open(OUT + 'layout.json', 'w'), separators=(',', ':'), sort_keys=True)
print('engine %d bytes, places to fill: %d arrays, %d rule tables' % (last, len(sym), len(disk)))
