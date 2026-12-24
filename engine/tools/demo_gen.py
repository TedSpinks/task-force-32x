#!/usr/bin/env python3
"""Attract-loop demos for the 32X ROM: our recordings (.srm files from the recorder ROM) -> demodata.c.

  demo_gen.py OUT.c                       no recordings: the attract loop without demos (build.sh does this when demos/list.txt is absent)
  demo_gen.py OUT.c LIST                  LIST: one line "FILE.srm [SECONDS]" (FILE relative to LIST; SECONDS crops it): every recording
                                          in the file, in order; "FILE.srm:N [SECONDS]": only recording N of it (1 = the first)
  demo_gen.py --info FILE.srm             the recordings a file holds
  demo_gen.py --strip FILE.srm OUT.srm    a copy with the recordings only (an .srm also holds high scores, options and a saved game);
                                          FILE.srm:N: only recording N

A recording is only pad presses. engine/build.sh reads demos/list.txt.
The .srm is the 32X battery RAM as RetroArch (PicoDrive) saves it (16384 bytes: the cartridge's $200000-$203FFF, the data in the odd bytes, so
byte n of the save area is byte 2n + 1 of the file; sram_rwb in attract.c). From $300 the
recordings, one straight after the other: "DMO1", location, agents, passes (16 bits), events
(16 bits), flags (bit 0: full weapons, bit 1: machine gun in the pistol's place, bit 2: no enemies from beyond the area's edges), spare, then 5 bytes an event (passes since the previous one, pad 1 hi lo, pad 2 hi lo).
"""
import sys, os

BASE = 0x300

def load(path):
    f = open(path, 'rb').read()                        # the cartridge's odd bytes: at 2n + 1 (PicoDrive), at 2n, or alone in the file
    b = next((x for x in (f[1::2], f[::2], f) if x[BASE:BASE + 3] == b'DMO'), f[1::2])[:0x2000]
    o, r = BASE, []
    while b[o:o + 4] == b'DMO1' and len(b) >= o + 17:
        h = b[o:o + 12]
        loc, pl, k, n, fl = h[4], h[5], (h[6] << 8) | h[7], (h[8] << 8) | h[9], h[10]
        ev = b[o + 12:o + 12 + 5 * n]
        if len(ev) != 5 * n or not n or not 0 < k <= 3600 or pl not in (1, 2) or loc > 19: break
        r.append((loc, pl, k, [ev[i:i + 5] for i in range(0, len(ev), 5)], fl)); o += 12 + 5 * n
    if not r: raise SystemExit('%s: no recording in it (no DMO1 at $300)' % path)
    return r

def crop(loc, pl, k, ev, fl, sec):
    kmax = min(k, int(round(sec * 60)))
    out, t = [], 0
    for e in ev:
        t2 = t + e[0] if out else 0
        if out and t2 >= kmax: break
        out.append(e); t = t2
    return loc, pl, kmax, out, fl

def stream(loc, pl, k, ev, fl):
    return b'DMO1' + bytes([loc, pl, k >> 8, k & 255, len(ev) >> 8, len(ev) & 255, fl, 0]) + b''.join(ev)

CITY = ['LOS ANGELES'] * 3 + ['SAN FRANCISCO'] * 3 + ['CHICAGO'] * 3 + ['NEW YORK'] * 5 + ['WASHINGTON DC'] * 3 + ['YACHT'] * 3
AREA = [1, 2, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3, 4, 5, 1, 2, 3, 1, 2, 3]
def text(d): return '%s area %d, %d agent(s)%s, %.1f s, %d events' % (CITY[d[0]], AREA[d[0]], d[1], ', full weapons' if d[4] & 1 else '', d[2] / 60, len(d[3]))

def write(out, demos):
    data, offs = b'', []
    for d in demos:
        if len(data) & 1: data += b'\0'
        offs.append(len(data)); data += stream(*d)
    with open(out, 'w') as f:
        f.write('/* made by tools/demo_gen.py: %d attract demo(s) */\n' % len(demos))
        f.write('static const unsigned short demo_n = %d;\n' % len(demos))
        f.write('static const unsigned short demo_off[%d] = {%s};\n' % (max(1, len(offs)), ','.join(map(str, offs or [0]))))
        d = data or b'\0'
        f.write('static const unsigned char demo_data[%d] __attribute__((aligned(2))) = {\n' % len(d))
        for i in range(0, len(d), 24): f.write(','.join(str(x) for x in d[i:i + 24]) + ',\n')
        f.write('};\n')

def main():
    a = sys.argv[1:]
    if a and a[0] == '--info':
        for p in a[1:]:
            for i, d in enumerate(load(p)): print('%s:%d: %s' % (p, i + 1, text(d)))
        return
    if len(a) == 3 and a[0] == '--strip':
        f, _, no = a[1].partition(':'); r = load(f)
        if no: r = [r[int(no) - 1]]
        b = b''.join(stream(*d) for d in r); o = bytearray(16384)
        o[2 * BASE + 1:2 * (BASE + len(b)) + 1:2] = b; open(a[2], 'wb').write(o); return
    if len(a) == 1: write(a[0], []); return
    out, lst = a
    demos = []
    for line in open(lst):
        w = line.split('#')[0].split()
        if not w: continue
        f, _, no = w[0].partition(':')
        r = load(os.path.join(os.path.dirname(lst), f))
        if no: r = [r[int(no) - 1]]
        for d in r:
            if len(w) > 1: d = crop(*d, float(w[1]))
            demos.append(d)
            print('demo %d: %s, %s' % (len(demos), w[0], text(d)))
    write(out, demos)

main()
