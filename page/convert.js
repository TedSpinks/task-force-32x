'use strict';
// Task Force 32X: makes every piece of the game's data in our ROM from the files of the player's own two disks (tf.js reads them).
// No picture, level, sound, text or table of the game is in here: only where things are on the disks and how our engine wants them.
// convert(F) -> {sym: {array name: bytes}, sh: the SH-2 data}; build(F, engine, layout) -> the ROM.
// The finished ROM must be the same byte for byte: the page checks its SHA-1.
const NAMES = 'L0 L1 L2 S0 S1 S2 C0 C1 C2 N0 N1 N2 N3 N4 D0 D1 D2 Y0 Y1 Y2'.split(' '), FIRST = [0, 3, 6, 9, 14, 17];
const sg = v => v > 32767 ? v - 65536 : v, range = n => Array.from({length: n}, (_, i) => i), min = Math.min, max = Math.max, idiv = (a, b) => Math.floor(a / b);
const be = (n, l) => { const o = new Uint8Array(l.length * n); l.forEach((v, i) => { for (let k = 0; k < n; k++) o[i * n + k] = v >>> 8 * (n - 1 - k); }); return o; };
const u8 = l => Uint8Array.from(l, v => v & 255), u16 = l => be(2, l), u32 = l => be(4, l);
const cat = l => { let n = 0; for (const b of l) n += b.length; const o = new Uint8Array(n); n = 0; for (const b of l) { o.set(b, n); n += b.length; } return o; };
const key = b => { let s = ''; for (let i = 0; i < b.length; i += 4096) s += String.fromCharCode.apply(null, b.subarray(i, i + 4096)); return s; };
// ---- pictures: {w, h, p}: colour numbers, 255 = see-through
const pic = (w, h, v = 255) => ({w, h, p: new Uint8Array(w * h).fill(v)});
const cut = (a, x, y, w, h) => { const o = pic(w, h); for (let r = 0; r < h; r++) o.p.set(a.p.subarray((y + r) * a.w + x, (y + r) * a.w + x + w), r * w); return o; };
const fill = (a, x, y, w, h, v) => { for (let r = y; r < y + h; r++) a.p.fill(v, r * a.w + x, r * a.w + x + w); };
const put = (a, b, x, y) => { for (let r = 0; r < b.h; r++) for (let c = 0; c < b.w; c++) { const v = b.p[r * b.w + c]; if (v !== 255 && y + r >= 0 && y + r < a.h && x + c >= 0 && x + c < a.w) a.p[(y + r) * a.w + x + c] = v; } };
const copy = a => ({w: a.w, h: a.h, p: a.p.slice()});
const rows = a => range(a.h).filter(r => a.p.subarray(r * a.w, r * a.w + a.w).some(v => v !== 255));
const cols = (a, y0 = 0, y1 = a.h) => range(a.w).filter(c => { for (let r = y0; r < y1; r++) if (a.p[r * a.w + c] !== 255) return true; return false; });
const tile = (a, x, y) => { const o = new Uint8Array(32); for (let r = 0; r < 8; r++) for (let c = 0; c < 4; c++) { const i = (y + r) * a.w + x + 2 * c; o[4 * r + c] = a.p[i] << 4 | a.p[i + 1]; } return o; };
const tiles = a => { const o = []; for (let r = 0; r < a.h; r += 8) for (let c = 0; c < a.w; c += 8) o.push(tile(a, c, r)); return o; };
const unswap = (raw, n) => { const p = new Uint8Array(n * 2); for (let i = 0; i < n; i += 2) { const a = raw[i + 1], b = raw[i]; p[2 * i] = a & 15; p[2 * i + 1] = a >> 4; p[2 * i + 2] = b & 15; p[2 * i + 3] = b >> 4; } return p; };
const box = a => { const r = rows(a), c = cols(a); return {...cut(a, c[0], r[0], c[c.length - 1] - c[0] + 1, r[r.length - 1] - r[0] + 1), x: c[0], y: r[0]}; };
const sprite = a => {                                                  // the box of 4-pixel words the original draws; x, y = its place in the picture
  const r = rows(a), c = cols(a); if (!r.length) return null;
  const x = c[0] & ~3, x1 = min(a.w, (c[c.length - 1] | 3) + 1); return {...cut(a, x, r[0], x1 - x, r[r.length - 1] - r[0] + 1), x, y: r[0]}; };
// ---- colours: $0RGB -> the Genesis' 3 bits a channel
const split = c => [c >> 8 & 15, c >> 4 & 15, c & 15], cram = q => q[2] << 9 | q[1] << 5 | q[0] << 1, near3 = v => Math.round(v * 7 / 15);
function mapPalette(l) {
  const out = l.map(c => { const q = split(c); if (max(...q) - min(...q) <= 1 && max(...q) >= 8) { const m = near3((q[0] + q[1] + q[2]) / 3); return [m, m, m]; } return q.map(near3); });
  const lum = v => 0.30 * v[0] + 0.59 * v[1] + 0.11 * v[2], score = (q, e) => { const a = lum(q), b = lum(e); let s = 0; for (let k = 0; k < 3; k++) { const d = (q[k] - a) - (e[k] - b); s += d * d; } return 2.0 * ((a - b) * (a - b)) + s; };
  for (let i = 1; i < 16; i++) {
    if (!out.slice(0, i).some(q => q.join() === out[i].join())) continue;
    const used = new Set(out.filter((_, j) => j !== i).map(q => q.join())), ex = split(l[i]).map(v => v * 7 / 15); let best = null;
    for (let a = -1; a < 2; a++) for (let b = -1; b < 2; b++) for (let c = -1; c < 2; c++) {
      const q = [out[i][0] + a, out[i][1] + b, out[i][2] + c]; if (q.some(v => v < 0 || v > 7) || used.has(q.join())) continue;
      const s = score(q, ex); if (!best || s < best[0]) best = [s, q]; }
    if (best) out[i] = best[1]; }
  return out; }
const c5 = v => Math.round(v * 31 / 15), col32 = (c, front) => { const [r, g, b] = split(c); return (front ? 0x8000 : 0) | c5(b) << 10 | c5(g) << 5 | c5(r); };

function convert(F) {
const need = n => { if (!F[n]) throw new Error('missing ' + n); return F[n]; };
const S = {}, B1 = new Uint8Array(65536), B2 = new Uint8Array(65536), T0 = need('TFM0');
B2.set(T0.subarray(0, 0x9C00)); B2.set(need('TFM1').subarray(0, 0x6400), 0x9C00); B1.set(need('TFMD').subarray(0, 0x3A00), 0xC600);   // the original's memory
const w = a => B2[a] | B2[a + 1] << 8, w1 = a => B1[a] | B1[a + 1] << 8, sw = a => sg(w(a)), sb = a => B2[a] << 24 >> 24, words = (a, n) => range(n).map(i => w(a + 2 * i));
const until0 = (m, a) => { const o = []; while (m[a]) o.push(m[a++]); return o; };
const lowword = (m, a) => [m[a + 2], m[a + 3], m[a], m[a + 1]];         // glyph rows: 2 words, the right one first
// ---- the original's picture lists: files, sizes, see-through rules
function list(t, i, on) { let p = w(t + 2 * i), f = null; const o = [];
  while (w(p) !== 0xFFFF) { let v = w(p);
    if (v & 0x8000) { v = v >> 8 & 0x7F; if (v > 2) { if (!on || v > 4) break; p += v === 3 ? 6 : 4; continue; }
      let q = p + 2, k = v ? null : 13; if (v === 1) { k = w(q) & 15; q += 2; }
      const n = w(q + 6); o.push({f, src: w(q), tbl: w(q + 4), key: k, dims: words(q + 8, n)}); p = q + 8 + 2 * n; }
    else { f = v + ',' + w(p + 2); p += 4; } }
  return o; }
const px = {}, pixels = n => px[n] || (px[n] = unswap(need(n), need(n).length & ~1));
function pictures(n, pos, k, dims) { const p = pixels(n), o = []; let i = 2 * pos;                    // stored mirrored; 0 = see-through, k = opaque colour 0
  for (const d of dims) { const W = 2 * (d & 255), h = d >> 8, a = pic(W, h); for (let y = 0; y < h; y++) for (let x = 0; x < W; x++) { const v = p[i + y * W + W - 1 - x]; a.p[y * W + x] = v === k ? 0 : v || 255; } i += W * h; o.push(a); }
  return [o, i >> 1]; }
function banks(loc) { const jt = {}, pos = {}, FN = {'0,2': 'COP.SPR', '1,2': 'GLOB.SPR', '7,2': 'D.SPR', '8,2': 'D.SPR'};
  for (const e of [...list(0x3FD, 0), ...list(0x40F, loc)]) { const n = FN[e.f]; [jt[e.tbl], pos[n]] = pictures(n, n === 'D.SPR' ? e.src : pos[n] || 0, e.key, e.dims); }
  return jt; }
const J = banks(0), man = k => sprite(J[0x0A7D][k]), h7 = list(0x3FD, 7)[0], heli = pictures('H.SPR', 0, h7.key, h7.dims)[0];
const black = a => { const o = copy(a); for (let i = 0; i < o.p.length; i++) if (!o.p[i]) o.p[i] = 13; return o; };              // colour 0 is our entry 13
// ---- a figure cut into Genesis sprites (their sizes and places steer the engine; the pixels go to the 32X)
const bit = (a, x, y) => { for (let r = 8 * y; r < min(a.h, 8 * y + 8); r++) for (let c = 8 * x; c < min(a.w, 8 * x + 8); c++) if (a.p[r * a.w + c] !== 255) return true; return false; };
function strips(a) { const th = a.h + 7 >> 3, tw = a.w + 7 >> 3, o = [];
  for (let t = 0; t < tw; t += 4) { const cs = range(min(4, tw - t)).map(c => c + t).filter(c => range(th).some(r => bit(a, c, r))); if (!cs.length) continue;
    const c0 = cs[0], n = cs[cs.length - 1] - c0 + 1, run = [];
    for (let r = 0; r < th; r++) if (range(n).some(c => bit(a, c0 + c, r))) { const l = run[run.length - 1]; if (l && r === l[1] + 1 && r - l[0] < 4) l[1] = r; else run.push([r, r]); }
    for (const [r0, r1] of run) o.push([8 * r0, 8 * c0, n - 1 << 2 | r1 - r0, n * (r1 - r0 + 1)]); }
  return o; }
// ---- levels
const base16 = words(0x9EFC, 16);
function lines(loc, sbf) { const p0 = base16.map(c => c & 0x8000 ? 0 : c), c14 = sbf[0x3FC] | sbf[0x3FD] << 8; let p = w(0xA0BC + 2 * loc), y = 0; const ci = w(p), pals = [], scb = new Array(200).fill(0); p += 2;
  while (w(p) !== 0xFFFF) { const n = w(p); if (n & 0x8000) { y = n & 255; p += 2; continue; }
    const q = p0.slice(); q[14] = c14; q[ci] = w(p + 2); for (let i = y; i < min(200, y + n); i++) scb[i] = pals.length; pals.push(q); y += n; p += 4; }
  if (!pals.length) { const q = base16.slice(); q[14] = c14; pals.push(q); }
  return scb.map(k => pals[k].map(c => c & 0xFFF)); }
function level(n) { const pf = need(n + '.PF'), s = need(n + '.SB'), ob = F[n + '.OB'], tab = [], H = 176; let hi = 0;
  for (let i = 0; i < 256; i++) { const o = s[4 * i] | s[4 * i + 1] << 8, k = s[4 * i + 3]; if (k === 255) break; if (tab.length && o + hi < tab[tab.length - 1][0]) hi += 65536; tab.push([o + hi, k]); }
  const cnt = new Map(), vote = (k, f) => { for (let i = 0; i + 1 < tab.length; i++) if (tab[i][1] === k) { const v = f((tab[i + 1][0] - tab[i][0]) / 8 | 0); cnt.set(v, (cnt.get(v) || 0) + 1); } };
  vote(1, v => v); if (!cnt.size) vote(2, v => H - v);
  let top = 137, best = 0; for (const [v, c] of cnt) if (c > best) { best = c; top = v; }
  const hs = [H, top, H - top], C = []; for (let c = 0; c < 1024 && pf[2 * c]; c++) C.push([pf[2 * c], pf[2 * c + 1]]);
  const L = pic(16 * C.length, H), strip = (i, c, y) => { const [o, k] = tab[i]; for (let r = 0; r < hs[k]; r++) for (let b = 0; b < 8; b++) { const v = s[0x400 + o + 8 * r + b], q = (y + r) * L.w + 16 * c + 2 * b; L.p[q] = v >> 4; L.p[q + 1] = v & 15; } return k; };
  C.forEach(([a, b], c) => { if (strip(a - 1, c, 0)) strip(b - 1, c, top); });
  if (ob) { const O = []; let prev = -1;
    for (let i = 0; i < 128; i++) { const d = 8 * i, o = ob[d] | ob[d + 1] << 8 | ob[d + 2] << 16 | ob[d + 3] << 24, W = ob[d + 4] | ob[d + 5] << 8, h = ob[d + 6] | ob[d + 7] << 8; if (i && (o <= prev || !W)) break; prev = o;
      if (0x400 + o + 2 * W * h > ob.length || o < 0) break; const a = pic(4 * W, h); for (let k = 0; k < 2 * W * h; k++) { const v = ob[0x400 + o + k]; for (const [j, q] of [[0, v >> 4], [1, v & 15]]) a.p[2 * k + j] = q === 13 ? 0 : q || 255; } O.push(a); }
    C.forEach((_, c) => { const o = pf[2048 + 2 * c], y = pf[2049 + 2 * c]; if ((o || y) && o < O.length) put(L, O[o], 16 * c, y); }); }
  return L; }
const START = {0: [-20, 0], 3: [-20, 0], 5: [10, 0], 8: [-8, -7], 11: [-14, 0], 12: [3, 0], 13: [-8, 0], 16: [-8, 0], 17: [-8, -7], 18: [-20, 0], 19: [-24, 0]};   // the first steps into an area, as measured
function record(loc, C0) { let p = w(0xA6 + 2 * loc); const g = new Array(1024).fill(B2[p] + 2), EE = B2[p + 1], doors = [], BE = C0 - 128; p += 2;      // $02:3D5C
  while (B2[p] !== 255) { for (let k = B2[p]; k <= B2[p + 1]; k++) g[k] = B2[p + 2] + 2; p += 3; } p++;
  while (B2[p] !== 255) { doors.push([B2[p], 8 * B2[p + 1], B2[p + 2]]); p += 3; } p++;
  const e = (C0 >> 2 & 0x3FE) >> 1; for (let k = 0; k < 5; k++) g[e + k] = g[e - 1];
  const G = g.slice(0, 512).map(v => min(255, v)); let x = w(p), y;
  if (x & 0x8000) { x = doors[x & 0x7FFF][1] + 10; y = G[x >> 3]; } else { x = min(x, C0); y = G[x >> 3] + EE; y = (y >> 1) + (loc === 17 ? 19 + (y & 1) : 0); }
  const ed = sw(p + 2); let ex = ed >= 0 ? doors[ed][1] : sw(p + 4); if (ex < 0) ex += C0; const [dx, dc] = START[loc] || [-8, 0];
  return {C0, EE, BE, G, doors, ed, ex, px: x + dx, py: y, cam: min(max(x - 56, 0), BE) + dc}; }
const spawn = {};                                                      // which enemies an area can send, and how often
{ const th = [0, 0, 0]; for (let c = 0; c < 6; c++) { let s = [null, null, null]; for (let p = w(0x16 + 2 * c); w(p) !== 0xFFFF; p += 2) { const loc = w(p); let q = w(0x33E + 2 * loc);
    for (; B2[q] !== 255; q++) { const t = B2[q] & 31; if (B2[q] >= 0xC0) { const i = s.indexOf(t); if (i >= 0) s[i] = null; } else { const i = s.indexOf(null); s[i < 0 ? 2 : i] = t; } }
    q++; let acc = 0xFFFF; for (let i = 0; B2[q] < 0x80; q++) { acc -= B2[q] * 0x28F; th[i++] = acc; }
    spawn[loc] = [s.filter(v => v !== null), th.slice()]; } } }
const types = [], foes = {}, tab = [], SHL = [];
const front = a => { const o = copy(a); for (let i = 0; i < o.p.length; i++) o.p[i] = o.p[i] === 13 ? 0 : o.p[i] === 0 ? 13 : o.p[i]; return o; };       // colour 13 lets the 32X sky through
for (let loc = 0; loc < 20; loc++) {
  const n = NAMES[loc], L = level(n), D = lines(loc, need(n + '.SB')), R = record(loc, L.w / 2), nc = L.w / 8, c = D[0].slice(); c[13] = D[100][13];
  const pal = mapPalette(c).map(cram), sp = pal.slice(); sp[0] = sp[13] = 0;
  const ids = new Map(), lt = [], lc = [], img = front(L); for (let x = 0; x < nc; x++) for (let y = 0; y < 22; y++) { const t = tile(img, 8 * x, 8 * y), k = key(t); if (!ids.has(k)) { ids.set(k, lt.length); lt.push(t); } lc.push(ids.get(k)); }
  const sky = D.slice(0, 176).map(l => { const t = split(l[13]).map(v => Math.round(v * 14 / 15)); return [cram(t.map(v => v >> 1)), cram(t.map(v => v + 1 >> 1))]; }), gp = [0];
  for (const q of sky) for (const v of q) if (!gp.includes(v)) gp.push(v); if (!gp.includes(pal[4])) gp.push(pal[4]); const navy = gp.indexOf(pal[4]) * 0x11111111 >>> 0; while (gp.length < 16) gp.push(0);
  const row = y => range(8).reduce((a, x) => (a << 4 | gp.indexOf(sky[y][x + y & 1])) >>> 0, 0);
  const jt = banks(loc), dt = [R.doors.length], dd = [];
  for (const [ty, dx, dy] of R.doors) { const fr = [0, 1].map(k => sprite(jt[0x3515 + 4 * ty][k])), x0 = 2 * dx, c0 = x0 >> 3, hm = max(...fr.map(f => f.h + f.y)), r0 = dy >> 3, nr = min(21, dy + hm - 1 >> 3) - r0 + 1, n5 = max(4, max(...fr.map(f => f.w + f.x)) + 7 >> 3), first = dd.length;
    for (const f of [null, ...fr]) { const a = copy(L); if (f) put(a, f, x0 + f.x, dy + f.y); const g = front(cut(a, 8 * c0, 8 * r0, 8 * n5, 8 * nr)); for (let x = 0; x < n5; x++) for (let y = 0; y < nr; y++) dd.push(tile(g, 8 * x, 8 * y)); }
    dt.push(ty, dx, dy, c0, r0, nr | n5 << 8, first); }
  const [tl, thr] = spawn[loc];
  for (const t of tl) { if (!types.includes(t)) types.push(t); if (foes[t]) continue; const p = w(0x12F3 + 2 * t); foes[t] = pictures('E' + String(t).padStart(2, '0') + '.SPR', 0, 13, new Array(w(p + 4)).fill(w(p + 8) << 8 | w(p + 6)))[0].map(sprite); }
  const sl = tl.map(t => types.indexOf(t)); while (sl.length < 3) sl.push(0xFFFF);
  Object.assign(S, {['lt' + loc]: cat(lt), ['lc' + loc]: u16(lc), ['lp' + loc]: u16(pal), ['ls' + loc]: u16(sp), ['gp' + loc]: u16(gp), ['gt' + loc]: u32(range(176).map(row)), ['rr' + loc]: u32(range(32).map(i => row(144 + i))),
    ['dt' + loc]: u16(dt), ['dd' + loc]: dd.length ? cat(dd) : new Uint8Array(32), ['gd' + loc]: u8(R.G)});
  const lev = loc - max(...FIRST.filter(f => f <= loc));
  tab.push(u16([nc, R.C0, R.EE, R.BE, R.px, R.py, R.cam, (R.C0 >> 5) + 35, lev, loc, ...sl.slice(0, 3), ...thr, navy >>> 16, navy & 0xFFFF, R.ed, R.ex]));
  if (!loc) Object.assign(S, {pal0: u16(pal), grad_pal: u16(gp), sh_road: S.rr0, sh_navy: u32([navy]), m2_spal: u16(sp)});
  // the 32X side: 256 colours and the sky colour of each line
  const P = new Array(256).fill(0), sk = new Map(); for (let i = 1; i < 16; i++) P[16 + i] = col32(c[i], 1); P[29] = col32(c[0], 1); P[32] = col32(c[4], 1); P[48] = col32(0x3A2, 1); P[49] = col32(0xFFF, 1); P[50] = col32(0, 1); [0x445, 0x778, 0x99A, 0xBBC, 0xDDD, 0xFFF, 0x889, 0x556].forEach((v, k) => P[51 + k] = col32(v, 1));
  const gr = range(224).map(y => { if (y < 12 || y >= 188) return 1; const v = D[y - 12][13]; if (!sk.has(v)) sk.set(v, 64 + sk.size); return sk.get(v); }); for (const [v, k] of sk) P[k] = col32(v, 0);
  SHL.push(u16(P), u8(gr)); }
S.loc_tab = tab;
// ---- enemies
const im = {};
{ const fh = [], sp = [], ft = [], scr = [], sptr = [], tp = [], ec = []; let nt = 0;
  const bytes = p => { const o = []; for (let i = 0; i < 100; i++) { const b = B2[p]; if (b === 0x40) { o.push(B2[p], B2[p + 1], B2[p + 2]); p += 3; continue; } o.push(b); p++; if (b & 0x80) break; } return o; };
  types.forEach((t, ti) => { const p = w(0x12F3 + 2 * t), f = foes[t], hl = [], xl = []; let a = p + 0x2A; for (const l of [hl, xl]) { while (sb(a) >= 0) l.push(B2[a++]); a++; }
    const st = range(24).map(s => { const q = w(a + 2 * s); return q < 0x100 ? null : q; }), low = new Set();
    for (const s of [2, 3, 6, 7, 8, 9, 14, 15]) if (st[s] !== null) for (let q = st[s], i = 0; i < 40 && !(B2[q] & 0x80); i++) { if (B2[q] === 0x40) q += 3; else { if (B2[q] < 0x40) low.add(B2[q]); q++; } }
    for (let k = 0; k < 40; k++) { if (k >= f.length) { fh.push(0, 0, 0, 0, 0, 0, 0, 0); ft.push(32 * nt); ec.push(0); continue; }
      const s = f[k], c = strips(s); let n = 0; fh.push(hl[k], xl[k], c.length, sp.length / 4); for (const q of c) { sp.push(q[0], q[1], q[2], n); n += q[3]; }
      fh.push(n, s.y, s.x, 16 + (xl[k] & 15) << 8 | (low.has(k) ? 1 : 0)); ft.push(32 * nt); nt += n; ec.push(w(p + 6) - 32 - s.x); const b = box(black(s)); im[100 + 40 * ti + k] = [b, b.x, b.y]; }
    for (const q of st) if (q === null) sptr.push(0xFFFF); else { sptr.push(scr.length); scr.push(...bytes(q)); }
    const r = i => w(p + 2 * i); tp.push(r(5), r(6), ...range(8).map(i => r(9 + i)), r(3), t === 1 ? 0x50 : 0x100, r(19), r(20), r(18), r(17)); });
  Object.assign(S, {m3_fh: u16(fh), m3_spr: u16(sp), m3_ftile: u32(ft), m3_scr: u8(scr), m3_sptr: u16(sptr), m3_tp: u16(tp), m5_ec: u8(ec)}); }
// ---- the agents: bodies, arms, thrown
const LEFT = new Set([0, 1, 2, 3, 4, 5, 12, 13, 14, 18, 19, 20, 21, 26]), delta = v => { const l = idiv(sg(v) + 80, 160); return [l, sg(v) - 160 * l]; };
function layer(l) { const x0 = min(...l.map(q => q[1])), y0 = min(...l.map(q => q[2])), a = pic(max(...l.map(q => q[1] + q[0].w)) - x0, max(...l.map(q => q[2] + q[0].h)) - y0); for (const [p, x, y] of l) put(a, p, x - x0, y - y0); return {...a, x: x0, y: y0}; }
const at = (k, dy = 0, dx = 0) => { const s = man(k); return [s, s.x + dx, s.y + dy]; };
{ const REL = words(0x0B71, 28), hdr = [], sp = [], pto = [], pc = []; let nt = 0;
  const poses = []; for (let k = 0; k < 28; k++) for (let f = 0; f < 3; f++) { const l = LEFT.has(k), a = idiv(REL[k] + 80, 160), arm = at((l ? 0x60 : 0x77) + f, a, 2 * (REL[k] - 160 * a)), b = [at(k), at(k + 0x44)]; poses.push([layer(l ? [arm, ...b] : [...b, arm]), k]); }
  for (const k of [31, 32, 33]) { const s = man(k); poses.push([{...s, x: s.x - 14}, -1]); }
  poses.forEach(([a, k], id) => { const th = a.h + 7 >> 3, tw = a.w + 7 >> 3, sf = sp.length / 4; let n = 0, ns = 0;
    for (let y = 0; y < th; y += 4) for (let x = 0; x < tw; x += 4) { const o = []; for (let r = y; r < min(th, y + 4); r++) for (let c = x; c < min(tw, x + 4); c++) if (bit(a, c, r)) o.push([r, c]); if (!o.length) continue;
      const R = o.map(q => q[0]), C = o.map(q => q[1]), r0 = min(...R), c0 = min(...C), h = max(...R) - r0 + 1, W = max(...C) - c0 + 1; sp.push(8 * r0, 8 * c0, W - 1 << 2 | h - 1, n); n += W * h; ns++; }
    const cs = cols(a), c = k < 0 || LEFT.has(k) ? cs[0] : cs[cs.length - 1], rs = range(a.h).filter(r => a.p[r * a.w + c] !== 255), dr = k < 0 ? 0 : k >= 19 && k <= 24 ? -38 : k === 18 || k === 25 ? -48 : -55;
    pto.push(nt); nt += n; hdr.push(dr, a.x, a.y, n, ns, sf, a.x + c, a.y + Math.floor(rs.reduce((p, q) => p + q, 0) / rs.length));
    const b = box(black(a)); im[id] = [b, b.x, b.y];
    if (k >= 0) { const lo = rows(a).pop(), q = cols(a, max(0, lo - 4), lo + 1), s = q[0] + q[q.length - 1]; pc.push(s & 1 ? (s - 1) / 2 + ((s - 1) / 2 & 1) : s / 2); } });
  const legs = k => B2[0x0B0B + k] ? [at(B2[0x0B0B + k])] : [], ink = a => { const b = box(black(a)); return [b, a.x + b.x, a.y + b.y]; };
  for (let k = 0; k < 28; k++) { im[1720 + k] = ink(layer([at(k), ...legs(k)])); im[1870 + k] = ink(layer([at(34 + k), ...legs(k)])); }
  for (let a = 0x60; a < 0x8E; a++) { const [b, x, y] = ink(man(a)), [l, c] = delta(w(0x0AF5 + 2 * a)); im[1750 + a - 0x60] = [b, x + 2 * c, y + l]; }
  for (let f = 0; f < 6; f++) for (const [i, k] of [[1840, 28], [1898, 62]]) { const s = man(k + f); im[i + f] = [black(s), s.x, s.y]; }
  heli.forEach((a, i) => { const s = sprite(a); if (s) im[1800 + i] = [black(s), s.x, s.y]; });
  const fo = [], scr = [], start = []; for (let k = 0; k < 28; k++) { const v = w(0x0B71 + 2 * k), d = delta(v); fo.push(...(v ? [d[0], 2 * d[1]] : [0x7FFF, 0])); }
  for (const t of [0x0C1F, 0x0C77]) for (let i = 0; i < 7; i++) { start.push(scr.length); for (let a = w(t + 2 * i), n = 0; ; a += 2) { const v = w(a); scr.push(v === 0xFFFF ? v : v & 0x8000 | (v & 255) - 0x60); if (v === 0xFFFF || ++n > 12) break; } }
  Object.assign(S, {m2_phdr: u16(hdr), m2_pspr: u16(sp), m2_pto: u16(pto), m5_pc: u8(pc), arm_fo: u16(fo), arm_idle: u16([...words(0x0C11, 7), ...words(0x0C69, 7)].map(v => v - 0x60)), arm_sp: u16(start), arm_scr: u16(scr)}); }
// ---- effects, objects, pickups, arrows; the objects' rules
{ const src = [...J[0x326B].slice(0, 36), ...range(28).map(f => J[0x25A8][f < 26 ? f : 0]), ...J[0x2FF0].slice(0, 9), ...J[0x3F38].slice(0, 3)], fh = [], sp = []; let nt = 0;
  src.forEach((a, f) => { const s = sprite(a), parts = [[], []], used = [0, 0], first = sp.length / 4; for (const q of strips(s)) { const k = used[0] + q[3] <= 52 ? 0 : 1; parts[k].push(q); used[k] += q[3]; }
    const e = [parts[1].length ? 2 : 1]; for (const k of [0, 1]) { e.push(nt, used[k]); let o = 0; for (const q of parts[k]) { sp.push(q[0] + s.y, q[1] + s.x, q[2], k << 8 | o); o += q[3]; } nt += used[k]; } fh.push(...e, first, sp.length / 4 - first, 0);
    const b = box(black(s)); im[1600 + f] = [b, s.x + b.x, s.y + b.y]; });
  const fl = []; for (let k = 0; k < 9; k++) { const p = w(0x3471 + 2 * k), l = []; for (let i = 0; i < 15; i++) { l.push(w(p + 2 * i)); if (sw(p + 2 * i) < 0) break; } fl.push(...range(16).map(i => i < l.length ? l[i] : 0xFFFF)); }
  const L = [0], seen = {}, add = (k, l) => { if (!(k in seen)) { seen[k] = L.length; L.push(...l); } return seen[k]; }, tm = [];
  for (const [tl, tr] of [[0x2AEC, 0x2AFC], [0x2DD6, 0x2DE6]]) for (let t = 0; t < 8; t++) for (const tb of [tl, tr]) { const p = w(tb + 2 * t); if (p >= 0x8000 || p < 0x2A00) { tm.push(0xFFFF, ...new Array(15).fill(0)); continue; }
    const r = words(p, 16), a = r[11], i = r[12], m = r[13]; let l = [];
    if (a >= 0x8000) r[11] = 0xFFFF; else { for (let k = 0; k < 20; k++) { l.push(sw(a + 2 * k)); if (l[k] < 0) break; } r[11] = add('a' + a, l); }
    if (i >= 0x8000) r[12] = 0xFFFF; else if (i) { l = words(i, 4); let q = i + 8; for (; w(q) !== 0xFFFF; q += 6) l.push(...words(q, 3)); l.push(-1); r[12] = add('i' + i, l); }
    if (m) { l = []; for (let q = m, k = 0; k < 40; k++, q += 2) { l.push(sw(q)); if (!w(q + 2)) break; } l.push(0); r[13] = add('m' + m, l); }
    tm.push(...r); }
  Object.assign(S, {fx_fh: u16(fh), fx_spr: u16(sp), fx_list: u16(fl), ob_tmpl: u16(tm), ob_lists: u16(L), ob_rnd: u16(words(0x5CFA, 16)), ob_kb: u16([0x1111, 0x1131, 0x1151].flatMap(a => words(a, 16)))});
  for (const [n, i, k] of [['m2_bul', 0, 0], ['m3_ebul', 2, 2]]) { const a = [0, 1].map(j => J[0x25A8][k + j]), r = a.find(q => q.p[15] === 1), o = pic(16, 8, 0); put(o, r, 0, 0); S[n] = cat([tile(o, 0, 0), tile(o, 8, 0)]);      // the shots' streaks, the white head in front
    const m = pic(16, 1); for (let x = 0; x < 16; x++) m.p[x] = r.p[15 - x]; im[1700 + i] = [r, 0, 0]; im[1701 + i] = [m, 0, 0]; } }
// ---- the panels at the right and the score strip
const GREEN = 15, SEG = 'tuUlLb,UL,tUmlb,tUmLb,uUmL,tumLb,tumlLb,tUL,tuUmlLb,tuUmLb'.split(','), rowpx = m => { const o = []; for (let k = m.length - 2; k >= 0; k -= 2) for (const b of [m[k], m[k + 1]]) o.push(b >> 4, b & 15); return o; };
const mono = (rowsOf, c) => { const a = pic(rowsOf[0].length, rowsOf.length); rowsOf.forEach((r, y) => r.forEach((v, x) => { if (v) a.p[y * a.w + x] = c; })); return a; };
const small = ch => { const i = B2[0xA7AE + ch]; return [w(0xA80E + 2 * i), range(4).map(r => rowpx(B1.subarray(0xD1B0 + 16 * i + 4 * r, 0xD1B4 + 16 * i + 4 * r)))]; };
const large = (ch, c) => { const i = B2[0x9CF0 + (ch.charCodeAt(0) | 128)]; return i & 128 ? null : mono(range(8).map(r => rowpx(B1.subarray(0xC600 + 32 * i + 4 * r, 0xC604 + 32 * i + 4 * r))), c); };
const say = (a, t, x, y, c) => [...t].forEach((ch, k) => { const g = large(ch, c); if (g) put(a, g, x + 8 * k, y); });
const FR = J[0xCE9C], ptext = i => { const o = pic(72, 14); let x = 0, y = 0; for (const c of until0(B2, w(0xC76A + 2 * i))) { if ((c & 127) === 0x2F) { y += 5; x = 0; } else if ((c & 127) === 32) x += 3; else { const [n, g] = small(c); put(o, mono(g, GREEN), x, y); x += n; } }
  const q = cut(o, 0, 0, 56, 14); for (let r = 0; r < 14; r++) for (let c = 0; c < 56; c++) if (FR[0].p[(40 + r) * FR[0].w + 6 + c] !== 255) q.p[r * 56 + c] = 255; return q; };
const icon = k => { const a = w1(0xD420 + 2 * k), o = pic(44, 12); for (let r = 0; r < 12; r++) rowpx(B1.subarray(a + 22 * r, a + 22 * r + 22)).forEach((v, c) => { if (v && FR[0].p[(8 + r) * FR[0].w + 10 + c] === 255) o.p[r * 44 + c] = v; }); return o; };
const SEG8 = (a, d, x, y, on) => { for (const [c, r] of [['t', 0], ['m', 3], ['b', 6]]) if (SEG[d].includes(c)) fill(a, x + 1, y + r, 5, 1, on); for (const [c, r, q] of [['u', 1, 0], ['U', 1, 6], ['l', 4, 0], ['L', 4, 6]]) if (SEG[d].includes(c)) fill(a, x + q, y + r, 1, 2, on); };   // health: 7 x 7
const digit = (a, x, y, d) => { if (d === 10) return; for (const [c, r] of [['t', 0], ['m', 5], ['b', 10]]) fill(a, x + 1, y + r, 8, 1, SEG[d].includes(c) ? 15 : 14); for (const [c, r, q] of [['u', 1, 0], ['U', 1, 9], ['l', 6, 0], ['L', 6, 9]]) fill(a, x + q, y + r, 1, 4, SEG[d].includes(c) ? 15 : 14); };   // score: 10 x 11
const BS = pixels('B.SPR'), mirror = (o, W, h) => { const a = pic(W, h); for (let y = 0; y < h; y++) for (let x = 0; x < W; x++) a.p[y * W + x] = BS[o + y * W + W - 1 - x]; return a; };
function screen(city) { const a = pic(320, 200, 0); put(a, mirror((46 + 61 * city) * 64, 64, 61), 256, 0); put(a, FR[0], 256, 62); put(a, FR[1], 256, 131); put(a, icon(0), 266, 70); put(a, ptext(0), 262, 102);
  [4, 3, 6, 8].forEach((d, k) => SEG8(a, d, 272 + 8 * k, 118, GREEN)); ['DVORAK', 'PRESS', '2'].forEach((l, j) => say(a, l, 288 - 4 * l.length, 153 + 8 * j, GREEN));
  const s = mirror(0, 128, 23); put(a, s, 0, 177); put(a, s, 128, 177); digit(a, 16, 183, 0);
  const lp = lines(FIRST[city], need(NAMES[FIRST[city]] + '.SB')); lp.forEach((l, y) => { l[15] = 0x3A2; if (y >= 176) { l[10] = l[11] = 0; l[13] = 0x400; l[14] = 0x141; } }); return {a, lp}; }
const CS = range(6).map(screen), {a: SC, lp: LP} = CS[0];
const usedCols = ({a, lp}) => { const s = new Set(); for (let y = 0; y < 200; y++) for (let x = y < 176 ? 256 : 0; x < 320; x++) s.add(lp[y][a.p[y * 320 + x]]); return [...s].sort((p, q) => (p !== 0) - (q !== 0) || p - q); };
const HC = usedCols(CS[0]), IX = new Map(HC.map((c, i) => [c, i + 1])), G = IX.get(0x3A2), K = IX.get(0), RED = IX.get(0xA00);
const toG = (a, y0) => { const o = copy(a); for (let y = 0; y < a.h; y++) for (let x = 0; x < a.w; x++) { const v = IX.get(LP[y0 + y][a.p[y * a.w + x]]); if (v === undefined) throw new Error('panel colour'); o.p[y * a.w + x] = v; } return o; };
function hudOf(s) { const c = usedCols(s), ix = new Map(c.map((v, i) => [v, i + 1])), res = (x, y, W, h) => { const o = cut(s.a, x, y, W, h); for (let i = 0; i < o.p.length; i++) o.p[i] = ix.get(s.lp[y + (i / W | 0)][o.p[i]]); return o; };
  const hud = pic(64, 224, 1), strip = res(0, 176, 256, 24); put(hud, res(256, 0, 64, 200), 0, 12); const full = copy(hud); fill(hud, 0, 112, 64, 16, 1); fill(hud, 8, 80, 48, 16, 1); fill(strip, 16, 0, 72, 24, 1);
  const t = [new Uint8Array(32)], lut = new Map([[key(t[0]), 0]]), id = b => { const k = key(b); if (!lut.has(k)) { lut.set(k, t.length); t.push(b); } return lut.get(k); };
  return {full, hud, nt: tiles(hud).map(b => 0xC000 | id(b)), st: tiles(strip).map(b => 0x4000 | id(b)), t, lut, pal: mapPalette([0xF0F, ...c, ...new Array(15 - c.length).fill(0)]).map(cram)}; }
const HU = CS.map(hudOf), H = HU[0];
{ const n = [], nt = [], tl = []; for (const h of HU) { const add = [], keys = []; for (let k = 0; k < 72; k++) { const b = h.t[h.nt[k] & 0x7FF], s = key(b); let i = H.lut.get(s); if (i === undefined) { i = keys.indexOf(s); if (i < 0) { i = keys.length; keys.push(s); add.push(b); } i += 106; } nt.push(0xC000 | i); }
    n.push(add.length); const o = new Uint8Array(960); o.set(cat(add)); tl.push(o); }
  Object.assign(S, {hudpal: u16(H.pal), hudtiles: cat(H.t), hudnt: u16(H.nt), stripnt: u16(H.st), hc_tiles: cat(tl), hc_n: u16(n), hc_nt: u16(nt)}); }
{ const o = []; for (let d = 0; d < 10; d++) { const a = pic(8, 8, 1); SEG8(a, d, 0, 2, 5); o.push(tile(a, 0, 0)); }                      // health digits: the 7th line is in the tile below
  for (let c = 0; c < 4; c++) for (const b of [0, 1]) { const a = cut(H.hud, 16 + 8 * c, 136, 8, 8); fill(a, 0, 0, 8, 1, 1); if (b) fill(a, 1, 0, 5, 1, 5); o.push(tile(a, 0, 0)); } S.m4_hudtiles = cat(o); }
const SCO = [];
{ const base = cut(SC, 256, 0, 64, 200), img = [], lay = [], lo = [], ico = [];
  for (let i = 0; i < 25; i++) { const t = copy(base); fill(t, 6, 100, 53, 16, 0); put(t, ptext(i), 6, 102); const on = (x, y) => t.p[y * 64 + x] === GREEN;
    for (let r = 0; r < 14; r++) for (let c = 0; c < 7; c++) img.push(range(8).reduce((a, x) => a | (on(6 + 8 * c + x, 102 + r) ? 128 >> x : 0), 0));
    lo.push(lay.length / 3); String.fromCharCode(...until0(B2, w(0xC76A + 2 * i)).map(c => c & 127)).split('/').forEach((l, n) => { const c = range(54).map(x => range(4).some(r => on(6 + x, 102 + 5 * n + r))), run = []; for (let x = 0; x < 54; x++) if (c[x]) { const s = x; while (x < 54 && c[x]) x++; run.push([s, x - s]); }
      let x = 0, k = 0; for (const ch of l) if (ch === ' ') { lay.push(n, x, 3); x += 3; } else { const [s, W] = run[k++]; lay.push(n, s, W); x = s + W + 1; } }); lay.push(255, 0, 0); }
  const area = cut(base, 0, 100, 64, 16); fill(area, 6, 2, 53, 14, 0);
  for (let k = 0; k < 7; k++) { const s = copy(base), q = icon(0), g = icon(k); if (k) { for (let i = 0; i < q.p.length; i++) { if (q.p[i] !== 255) q.p[i] = 0; if (g.p[i] !== 255) g.p[i] = GREEN; } put(s, q, 10, 70); put(s, g, 10, 70); }
    for (let v = 0; v < 14; v++) { const a = cut(s, 8, 68, 48, 16); for (let r = 0; r < (v === 13 ? 12 : 12 - v); r++) for (let x = 0; x < 48; x++) if (a.p[(2 + r) * 48 + x] === GREEN) a.p[(2 + r) * 48 + x] = v === 13 ? 0 : 12; ico.push(...tiles(toG(a, 68))); } }
  const st = cut(SC, 16, 176, 24, 24); fill(st, 0, 7, 24, 11, 0); for (let p = 0; p < 11; p++) for (let q = 0; q < 11; q++) { const a = copy(st); digit(a, 0, 7, p); digit(a, 12, 7, q); SCO.push(...tiles(toG(a, 176))); }
  Object.assign(S, {hud_img: u8(img), hud_lay: u8(lay), hud_layo: u16(lo), hud_txb: cat(tiles(toG(area, 100))), hud_ico: cat(ico), hud_sc: cat(SCO), hud_txc: u16([G]), hud_bg: u16([K])}); }
{ const b = cut(H.hud, 0, 96, 64, 16), pt = [], pal = (y, v) => IX.get(LP[y][v]); for (let y = 85; y < 99; y++) fill(b, 5, y - 84, 55, 1, pal(y, 0));                       // the small weapon icons as patches
  for (const L0 of [93, 85]) for (let k = 0; k < 7; k++) for (const X of [6, 24, 42]) for (const m of [0, 1]) for (let r = 0; r < 6; r++) { const a = 0xDB74 + 48 * k + 8 * r, q = rowpx(B1.subarray(a, a + 8)).map(v => pal(L0 + r, m ? v & 12 : v)), c0 = X >> 3;
    for (let t = 0; t < 3; t++) { let mk = 0, v = 0; for (let c = 0; c < 8; c++) { const j = 8 * (c0 + t) + c - X, on = j >= 0 && j < 16; mk = mk << 4 | (on ? 15 : 0); v = v << 4 | (on ? q[j] : 0); } pt.push(mk, v); } }
  Object.assign(S, {hud3_base: cat(tiles(b)), hud3_patch: u32(pt)}); }
{ const hud = cut(H.full, 0, 12, 64, 200), o = [], page = (a, r0) => { const s = pic(64, 232, 1); put(s, a, 0, 12); o.push(...tiles(cut(s, 0, 8 * r0, 64, 72))); };           // agent 2's panel
  const words2 = t => { const a = copy(hud); fill(a, 6, 150, 53, 28, K); t.forEach((l, j) => say(a, l, 32 - 4 * l.length, (t.length === 3 ? 153 : 157) + 8 * j, G)); return a; }, resume = ['START', 'TO', 'RESUME'], over = ['GAME', 'OVER'];
  page(hud, 18); for (const t of [['PRESS', 'START'], resume, over]) page(words2(t), 18); const a = copy(hud); put(a, cut(hud, 0, 67, 64, 63), 0, 136); fill(a, 5, 169, 55, 16, K); page(a, 18);
  for (const t of [resume, over]) { const b = copy(hud); put(b, cut(words2(t), 0, 136, 64, 63), 0, 67); page(b, 9); }
  const pt = []; for (let d = 0; d < 10; d++) { const p = 0x9E04 + w(0x9DF0 + 2 * d); for (let r = 0; r < 7; r++) { const x = B2[p + 2 * r], y = B2[p + 2 * r + 1]; pt.push((x >> 4 ? 8 : 0) | (x & 15 ? 4 : 0) | (y >> 4 ? 2 : 0) | (y & 15 ? 1 : 0)); } }
  for (const t of [0x9E90, 0x9EC6]) for (let i = t; !(w(i) & 0x8000); i += 2) pt.push(cram(split(w(i)).map(v => v >> 1)));
  const DIM = [...H.pal].indexOf(0x40), DRED = [...H.pal].indexOf(2), red2 = v => v === G ? RED : v === DIM ? DRED : v;                                              // agent 2's score: lit red, unlit dark red
  Object.assign(S, {hp2_tiles: cat(o), hp2_sc: cat(SCO).map(b => red2(b >> 4) << 4 | red2(b & 15)), hp2_pt: u16(pt)}); }
// ---- our own boxes and words in the original's large font
{ const T = 1846, L = 1904, frame = (W, h) => { const a = pic(W, h, 34); fill(a, 0, 0, W, 1, 32); fill(a, 0, h - 1, W, 1, 32); fill(a, 0, 0, 1, h, 32); fill(a, W - 1, 0, 1, h, 32); return a; }, txt = (t, c) => { const a = pic(8 * t.length, 8); say(a, t, 0, 0, c); return a; };
  for (const [i, a] of [[T, frame(96, 48)], [T + 6, frame(96, 36)], [T + 7, frame(120, 48)], [T + 8, frame(120, 74)], [T + 9, txt('EXIT TO MENU', 32)], [T + 10, txt('EXIT TO MENU', 33)], [T + 11, txt('AREA PROGRESS', 32)], [T + 12, txt('WILL RESET', 32)], [T + 1, txt('PAUSED', 32)],
    [L, frame(136, 30)], [L + 1, txt('LOG SAVED', 33)], [L + 2, txt('LOG NOT SAVED', 33)], [L + 3, txt('LATE FRAMES', 32)], [T + 2, txt('RESUME', 32)], [T + 3, txt('RESUME', 33)], [T + 4, txt('DROP OUT', 32)], [T + 5, txt('DROP OUT', 33)], ...range(10).map(d => [L + 4 + d, txt(String(d), 32)])]) im[i] = [a, 0, 0];
  // the ammo drop's parachute, open, sinking onto the clip, on the ground: 1-8 are greys
  const chutes = [
    ['..............................................',
     '.................555455544553.................',
     '.............65666545665545655443.............',
     '...........665666654666554366554452...........',
     '.........6665666655566655435665533542.........',
     '........666556666545666554446655434542........',
     '......6666656666554666655443666543245432......',
     '.....666664666665536666554335665542354432.....',
     '....66666546666554466665543256655432454322....',
     '....66666556666554466665543256655432354422....',
     '...6666664565655544665334432465553322444322...',
     '...6566654511114534611111132465111122444322...',
     '..561146541111113341111111123411111114431122..',
     '..551111431111111711111111117111111113111122..',
     '..241111171111111711111111117111111171111122..',
     '...7222117722111171111111111711112277112227...',
     '...77..2117..22117712222221771122..7112..77...',
     '....77..2277...22172......27122...7722..77....',
     '.....7.....7.....27........72.....7.....7.....',
     '......7....7......7........7......7....7......',
     '......77....7.....7........7.....7....77......',
     '.......7....7.....77......77.....7....7.......',
     '........7....7.....7......7.....7....7........',
     '........77...7.....7......7.....7...77........',
     '.........77..77....7......7....77..77.........',
     '..........7...7....7......7....7...7..........',
     '..........77..77...7......7...77..77..........',
     '...........77..7....7....7....7..77...........',
     '............77.77...7....7...77.77............',
     '.............7..7...7....7...7..7.............',
     '.............77.77..7....7..77.77.............',
     '..............7..7..7....7..7..7..............',
     '...............7.77.77..77.77.7...............',
     '................7.7..7..7..7.7................',
     '................7777.7..7.7777................',
     '.................7.7.7..7.7.7.................',
     '.................777.7..7.777.................'],
    ['..............................................',
     '.................555455544553.................',
     '.............65666545665545655443.............',
     '...........665666654666554366554452...........',
     '.........6665666655566655435665533542.........',
     '........666556666545666554446655434542........',
     '......6666656666554666655443666543245432......',
     '.....666664666665536666554335665542354432.....',
     '....66666546666554466665543256655432454322....',
     '....66666556666554466665543256655432354422....',
     '...6666664565655544665334432465553322444322...',
     '...6566654511114534611111132465111122444322...',
     '..561146541111113341111111123411111114431122..',
     '..551111431111111111111111111111111113111122..',
     '..241111111111111111111111111111111111111122..',
     '...2222111122111111111111111111112211112222...',
     '.......2112..22111112222221111122..2112.......',
     '........22.....22112......21122.....22........',
     '.................22........22.................'],
    ['...................5545.....................',
     '..........5....5555555555...................',
     '........666555555555555555......5444........',
     '......666655555555554655554555.5555554......',
     '.....6665566665556545665555555555554444.....',
     '....66556666556666546665546555554455554.....',
     '...66566664456665545666655566555543455544...',
     '..66566665666665553666665543565555434554433.',
     '..65666554666655543666665543466655442344432.',
     '56566554346665544336666554322455544422344322',
     '33344221133332211113333321111122222111111111']];
  chutes.forEach((rows, k) => { const a = pic(rows[0].length, rows.length); rows.forEach((r, y) => [...r].forEach((c, x) => { if (c !== '.') a.p[y * a.w + x] = 34 + +c; })); im[1918 + k] = [a, 0, 0]; }); }
// ---- sounds: the sound chip's memory for every place in the game, as pages of 256 bytes
const pages = [], pool = new Map(), stabs = [], smap = [];
{ const ptrs = b => { const o = []; let l = 0x10000; while (b + 2 * o.length < l) { const p = w(b + 2 * o.length); o.push(p); l = min(l, p); } return o; }, descs = l => ptrs(l).map(p => B2.subarray(p, p + 6)), seen = new Map();
  const load = (m, ds, ks, d, o) => { for (const k of ks) { const [pg, n, , , , ctl] = ds[k], r = d.slice(o, o + 256 * n); if (r.length !== 256 * n) throw new Error('sound file too short'); o += 256 * n; if (ctl) r.fill(0, r.length - 16); m.set(r, 256 * pg); } return o; }, blank = () => new Uint8Array(65536).fill(128);
  const seg = p => { const o = []; for (p += 4; !(w(p) & 0x8000); p += 2) o.push(w(p)); return o; };
  const loader = (k, s, n) => { const m = blank(), ds = descs(w(0x379D + 2 * k)); for (let q = w(w(0x3695 + 2 * k) + 2 * s); w(q) !== 0xFFFF; q += 2) { const o = (w(q + 2) - 3) * 65536 + w(q), ks = []; for (q += 4; !(w(q) & 0x8000); q += 2) ks.push(w(q)); load(m, ds, ks, need(n + '.SND'), o); } return m; };
  const area = g => { const m = blank(), c = FIRST.filter(f => f <= g).length - 1, ks = l => seg(ptrs(l)[0]); load(m, descs(w(0x37A5)), ks(w(0x369D)), need('GLOB.SND'), 0); load(m, descs(w(0x37A7 + 2 * g)), ks(w(0x369F + 2 * g)), need((g === 19 ? 'Y1' : ['LA', 'SF', 'CH', 'NY', 'DC', 'Y0'][c]) + '.SND'), 0); return m; };
  for (const m of [...range(20).map(g => () => area(g)), () => loader(1, 0, 'HQ'), () => loader(2, 0, 'LT'), ...range(5).map(c => () => loader(3, c, 'AP')), () => loader(0, 0, 'T')]) { const b = m(), k = key(b); if (!seen.has(k)) { seen.set(k, seen.size);
      for (let p = 0; p < 256; p++) { const g = b.subarray(256 * p, 256 * p + 256); if (g.every(v => v === 128)) { stabs.push(0xFFFF); continue; } const h = key(g); if (!pool.has(h)) { pool.set(h, pages.length); pages.push(g); } stabs.push(pool.get(h)); } } smap.push(seen.get(k)); }
  const lv = [], lo = []; for (let g = 0; g < 20; g++) { lo.push(lv.length); lv.push(...descs(w(0x37A7 + 2 * g))); }
  Object.assign(S, {snd_shared: cat(descs(w(0x37A5))), snd_level: cat(lv), snd_lvoff: u16(lo)}); for (let k = 0; k < 4; k++) S['snd_set' + k] = cat(descs(w(0x379D + 2 * k)));
  pages.count = seen.size; }
// ---- the conference room and COMM-NET
const shr = p => cat([p.subarray(0, 32200), p.subarray(32256, 32768)]);
const strs = () => { const o = [], at = {}; let n = 0; return {o, add: a => { if (!a || a === 0xFFFF) return 0xFFFF; if (!(a in at)) { at[a] = n; const s = [...until0(B1, a), 0]; o.push(...s); n += s.length; } return at[a]; }}; };
let HQ, CN;
{ const s = strs(), nm = range(5).map(i => s.add(w1(0xDCC4 + 2 * i))), cr = range(5).map(i => s.add(w1(0xDD95 + 2 * i))), st = [0xDFEC, 0xE02B, 0xE063].map(s.add), gi = B2.slice(0xA7AE, 0xA8AE), ng = max(...s.o.filter(c => ![0, 0x8D, 0xA0, 0xE7, 0xF2].includes(c)).map(c => gi[c])) + 1, sky = words(0xF992, 6), lo = min(...sky);
  Object.assign(S, {hq_str: u8(s.o), hq_name: u16(nm), hq_crisis: u16(cr), hq_status: u16(st), hq_gidx: gi, hq_gw: u8(range(ng).map(i => w(0xA80E + 2 * i))), hq_mark: u16(range(5).map(i => w(0x9C00 + 2 * w(0xF980 + 4 * i)) + w(0xF97E + 4 * i) - 0x2000)), hq_rnd: B2.slice(0xA60E, 0xA80E)});
  const a = shr(need('HQ.PIC')), g = u8(range(4 * ng).flatMap(r => lowword(B1, 0xD1B0 + 4 * r))); HQ = cat([u32([40, 40 + a.length, 40 + a.length + g.length, lo, ...sky]), a, g, need('HQ.SPR').subarray(lo, max(...sky) + 107 * 0x4A)]); }
{ const s = strs(), fx = [0xE09B, 0xE0AC, 0xE0C4, 0xE0D3, 0xE0F0, 0xE0FC, 0xEE60].map(s.add), gr = [], rd = [], nl = [], fr = [], fg = [], gi = u8(range(256).map(c => B2[0x9CF0 + c] & 128 ? 255 : B2[0x9CF0 + c]));
  for (let c = 0; c < 5; c++) { const p = w1(0xE10E + 2 * c), q = w1(0xE5FC + 2 * c); let n = 0; while (w1(p + 2 * n) !== 0xFFFF) n++; nl.push(n); for (let l = 0; l < 8; l++) { const g = l < n ? w1(p + 2 * l) : 0; gr.push(s.add(g)); rd.push(g && l < n - 1 ? s.add(w1(q + 2 * l)) : 0xFFFF); } }
  for (let k = 0; k < 5; k++) { const pr = w1(0xE7E1 + 2 * k), pg = w1(0xEB5C + 2 * k); for (let i = 0; i < 8; i++) { const end = i && !w1(pg + 2 * i - 2); fr.push(end ? 0xFFFF : s.add(w1(pr + 2 * i))); fg.push(end ? 0xFFFF : s.add(w1(pg + 2 * i))); } }
  Object.assign(S, {cn_str: u8(s.o), cn_fixed: u16(fx), cn_green: u16(gr), cn_red: u16(rd), cn_nloc: u16(nl), cn_finr: u16(fr), cn_fing: u16(fg), cn_gidx: gi, cn_fd49: u16(words(0xFD49, 5)), cn_panel: u16(words(0xFD2D, 6)), cn_leds: u16(words(0xFD39, 7))});
  const ng = max(...gi.filter(v => v !== 255)) + 1, a = shr(need('LT.PIC')); a.set([0, 0x0A], 32214); a.set([0xA2, 3], 32230); const g = u8(range(8 * ng).flatMap(r => lowword(B1, 0xC600 + 4 * r))); CN = cat([u32([12, 12 + a.length, 12 + a.length + g.length]), a, g, need('LT.SPR').subarray(0, 0xCC8)]); }
// ---- the high-score table's first ten
const HS = cat([u32([0, 8]), u8(range(408).flatMap(r => lowword(B1, 0xC600 + 4 * r)))]);
S.hs_def = u8(range(10).flatMap(i => { const l = String.fromCharCode(...B1.subarray(0xF370 + 33 * i, 0xF390 + 33 * i).map(c => c & 127)); return [...[...l.slice(3, 19)].map(c => ' ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-'.indexOf(c.toUpperCase())), ...[...l.slice(19, 25)].map(c => +c || 0), l.slice(26).split('&').length - 1, 0]; }));
// ---- the full-screen scenes: our scripts, with places and paths from the original's tables
const C1 = 0xC600, OP = 'pic tgtp tgtz tgtc tgcpy mask up down toward settgt col cres rows text tiny spr gly clr pal1w grad clip'.split(' '), ARG = {pic: 'B', tgtp: 'B', tgtc: 'BH', tgcpy: 'BB', mask: 'H', col: 'BH', cres: 'B', rows: 'BBB', text: 'HHB', tiny: 'HHB', spr: 'BBHH', gly: 'BHB', grad: 'B', clip: 'BB'};
const gly = c => { const s = String.fromCharCode(c & 127), i = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789'.indexOf(s.toUpperCase()), j = "_.,:()$*?'^@&-".indexOf(s); return i >= 0 ? i : j >= 0 ? [36, 37, 38, 39, 40, 41, 42, 43, 45, 46, 47, 48, 49, 50][j] : 255; };
const tinyN = c => c >= 65 && c < 91 ? c - 65 : c >= 48 && c < 58 ? c - 20 : c === 46 ? 27 : c === 47 ? 26 : c === 58 ? 38 : 255;
const stepTime = c => c < 0x70 ? 971.6 + 4.49 * c : c < 0x82 ? 1476 + (c - 0x70) * 5.72 : 1579 + (c - 0x82) * 5.98, blasts = [];
const scenes = (() => { const AP = 1, FI = 2, LO = 3, TI = 4, TXT = 0x8000, PIX = 0x7FFE, GR = 0x3A2, s = {}, last = a => a[a.length - 1][0];
  const mid = a => { let n = 0; while (B1[a + n] && B1[a + n] !== 0x8D) n++; return 160 - 4 * n; }, tl = a => { let y = w(a); const o = []; for (a += 2; w(a) !== 0xFFFF; a += 4) { o.push(['text', w(a) - C1, mid(w(a)), y]); y += w(a + 2); } return o; };
  const fade = (t, n, e, op, first = []) => range(n).map(k => [Array.isArray(e) ? t + e[k] : t + k * e, [...(k ? [] : first), [op]]]), page = (t, l, x = []) => fade(t, 16, 7, 'up', [...l.flatMap(tl), ...x, ['mask', TXT]]), SKY = [['pic', 0], ['tgtp', 0], ['mask', PIX]];
  let a = [...fade(0, 16, 7, 'up', SKY), ...page(116, [0x7A18])]; s.failed = [...a, ...fade(last(a) + 1, 16, 7, 'down')];
  a = fade(1, 15, 3, 'toward', [['pic', AP], ['tgtp', AP], ['grad', 1]]); let t = 49; for (let i = 0; i < 24; i++) { const f = w(0xFF18 + 2 * i); if (f & 0x8000) continue; a.push([t, [['rows', AP, 60, 80], ['spr', 0, f, sw(0xFF4A + 4 * i) & ~1, w(0xFF4C + 4 * i)]]]); t += 4.77; } a.push([t, [['rows', AP, 60, 80]]]); s.arrival = [...a, ...fade(t + 1, 16, 3, 'toward', [['tgtz']])];
  a = fade(12, 16, 3, 'toward', [['pic', FI], ...tl(0x7EEE), ['tgtp', FI], ['grad', 2]]); s.final = [...a, [99, [['clr']]]];
  s.win = [...fade(6, 16, 7, 'up', SKY), ...page(125, [0x7F7E])];
  a = [...fade(1, 16, 7, 'down', [['pic', 0], ['tgtp', 0], ['settgt'], ['mask', TXT], ...tl(0x7F7E)]), ...page(116, [0x7FAE])]; a[16][1].unshift(['rows', 0, 0, 200]); s.win2 = [...a, ...fade(last(a) + 1, 16, 7, 'down')];
  s.fanfare = [[0, [['clr']]], [119, [['pic', LO], ['tgtp', LO], ['settgt'], ['mask', 0xFFFF]]], ...fade(764, 16, 3, 'down')];
  { let o = [[0, [['clr'], ['col', 15, GR], ['tgtz'], ['mask', TXT]]]]; const CUR = 254, blink = (t, n, x, y, on = 1) => { for (let k = 0; k < n; k++) o.push([Math.trunc(t + k * 7.74 + .5), [['gly', k + on & 1 ? CUR : 255, x, y]]]); }, line = (t, a, x, y) => { for (const c of until0(B1, a)) { o.push([Math.trunc(t + .5), [['gly', gly(c), x, y], ['gly', CUR, x + 8, y]]]); t += 2.6; x += 8; } return [t, x]; };
    const typed = (t, a, xa, b, xb, dn) => { let x; blink(t, 11, xa, 80); [t, x] = line(t + 78, a, xa, 80); o.push([Math.trunc(t + .5), [['gly', 255, x, 80]]]); const m = o.length; [t, x] = line(t, b, xb, 100); const [q] = o.splice(m, 1); o[m - 1] = [q[0], [...o[m - 1][1], ...q[1]]]; blink(t + 7.5, dn, x, 100, 0); };
    typed(7, 0xEEC7, 36, 0xEEE7, 128, 33); o = o.filter(q => q[0] < 446); for (let k = 0; k < 10; k++) o.push([k < 9 ? 413 + 4 * k : 445, [['down']]]); o.push([449, [['clr'], ['col', 15, GR]]]);
    typed(452, 0xEEF0, 68, 0xEF08, 132, 33); o = o.filter(q => q[0] < 866); for (let k = 0; k < 8; k++) o.push([837 + 4 * k, [['down']]]); s.attract_1 = o.sort((p, q) => p[0] - q[0]); }
  s.attract_2 = [[0, [['clr']]], ...fade(12, 10, 7, 'up', [...tl(0x7AC2), ['tgtz'], ['tgtc', 15, GR], ['mask', TXT]])];
  { const path = a => { const o = []; for (; w(a) !== 0x8000; a += 2) o.push(sw(a)); return o; }, X = path(0x8838), Y = path(0x89AA), c10 = words(0x8640, 9), c9 = words(0x8652, 9), c8 = words(0x866C, 16), yel = words(0x9F62, 16); let aa = 0;       // the title, $829C
    a = [[0, [...tl(0x7AC2), ['col', 15, GR], ['mask', TXT]]], ...fade(533, 10, 6, 'down'), ...fade(645, 16, 7, 'up', [['clr'], ['pic', TI], ['tgtp', TI], ['grad', 0], ['tgcpy', 9, 7], ['tgcpy', 10, 7], ['tgcpy', 8, 5], ['spr', 1, 12, 196, 21], ['spr', 1, 1, 0, 0], ['mask', 64]]), ...fade(799, 16, 11, 'up', [['mask', 0xFFBE]])];
    let hx = 0x62, hy = 0x15, hf = 0, flash = 0, frozen = 0, was = [0, 128]; const ex = new Array(8).fill(null);
    for (let c = 0; c < 0xBD; c++) { let o = []; hx += X[c] || 0; hy += Y[c] || 0; hf = hf + 1 & 3; o.push(['spr', 1, 0, 0, 0]); if (c < X.length - 1) o.push(['spr', 1, 11 + hf, 2 * hx, hy]);
      if (c >= 0x70 && c < 0x90 && !(c & 1)) { const v = range(3).map(() => { const r = w(0xA60E + aa); aa = aa ? aa - 1 : 0x1FE; return r; }); ex[ex.lastIndexOf(null)] = [(v[0] & 31) + 0x4E, v[1] & 63, 0]; if (!frozen) o.push(['col', 7, 0xFFF]); flash = 1; blasts[c] = w(0x8664 + (v[2] & 6)); }
      else if (flash) { flash = 0; o.push(['cres', 7]); }
      if (c >= 0x70 && !frozen) o.push(['col', 8, c8[c & 15]]);
      for (let k = 7; k >= 0; k--) { const e = ex[k]; if (!e) continue; const n = e[2]; if (n + 1 >= 9) { ex[k] = null; continue; } e[2] = n + 1; o.push(['spr', 1, 3 + n, 2 * e[0], e[1]]); if (!frozen) o.push(c10[n] ? ['col', 9, c10[n]] : ['cres', 9], c9[n] ? ['col', 10, c9[n]] : ['cres', 10]); }
      o.push(['spr', 1, 1, 0, 0]); const sp = o.filter(q => q[0] === 'spr' && q[2] > 1), now = [max(0, min(128, ...sp.map(q => q[4]))), min(128, max(0, ...sp.map(q => q[4] + (q[2] < 11 ? 64 : 9))))], y0 = min(now[0], was[0]), y1 = max(now[1], was[1]); was = now;
      if (y0 < y1) o.unshift(['clip', y0, y1]); else o = o.filter(q => q[0] !== 'spr');
      if (c >= 0x8F) { if (!frozen) { frozen = 1; yel.forEach((v, i) => o.push(['tgtc', i, v])); } o.push(['toward']); }
      if (c) a.push([stepTime(c), o]); }
    s.title = [...a, ...fade(1930, 16, 4, 'toward', [['tgtz']])]; }
  s.attract_3 = [[0, [['clr']]], ...fade(129, 16, 7, 'up', SKY), ...page(245, [0x7B10], [['tiny', 0xF4BA - C1, 60, 160]]), ...fade(870, 16, 7, 'down')];
  a = () => [[0, [['pic', 0], ['tgtp', 0], ['settgt'], ['col', 15, 0], ['text', 0xF157 - C1, mid(0xF157), 30], ['mask', TXT]]], ...fade(15, 16, 7, 'up')]; s.hiscore = [...a(), ...fade(537, 10, 3, 'down', [['mask', 0xFFFF]])]; s.hientry = a();
  s.welcome = [[0, [['pic', 0], ['tgtp', 0], ['settgt'], ['pal1w']]]]; return s; })();
let SCN, PICS;
{ const rec = [], keys = []; for (const n of 'failed arrival final win win2 fanfare attract_1 attract_2 title attract_3 hiscore hientry welcome'.split(' ')) { const a = scenes[n], f = rec.length; if (a[0][0] > 0) a.unshift([0, [['clr']]]);
    for (const [, o] of a) { const b = []; for (const [x, ...v] of o) { b.push(OP.indexOf(x) + 1); [...(ARG[x] || '')].forEach((k, i) => k === 'H' ? b.push(v[i] >> 8 & 255, v[i] & 255) : b.push(v[i])); } rec.push(u8([...b, 0])); keys.push(f); } }
  const n = rec.length, b0 = 7 + 6 * n & ~3, off = []; let p = b0; for (const r of rec) { off.push(p); p += r.length; } const h = new Uint8Array(b0); h.set(cat([u32([n, ...off]), u16(keys)])); SCN = cat([h, ...rec]);
  const pad = b => cat([b, new Uint8Array(-b.length & 3)]), TB = 0xEEC7 - C1 & ~3, out = [], O = []; let q = 44; const add = b => { O.push(q); out.push(b); q += b.length; };
  for (const f of ['CS', 'AP', 'E', 'L', 'T']) add(pad(need(f + '.PIC'))); add(pad(need('TFMD').subarray(TB))); O[5] -= TB;
  for (const [f, l] of [['AP.SPR', 4], ['T.SPR', 2]]) { const px = pixels(f), hd = [], d = []; let i = 0; const sz = list(0x3FD, l, 1).flatMap(e => e.dims.map(v => [v, e.key])); let at = q + 12 * sz.length;
    for (const [v, k] of sz) { const W = 2 * (v & 255), hh = v >> 8, o = new Uint8Array(W / 2 * hh); for (let y = 0; y < hh; y++) for (let x = 0; x < W; x += 2) o[(y * W + x) / 2] = px[i + y * W + W - 1 - x] << 4 | px[i + y * W + W - 2 - x]; i += W * hh; hd.push(u16([W / 2, hh, k || 0, 0]), u32([at])); const z = pad(o); d.push(z); at += z.length; }
    add(cat([...hd, ...d])); }
  add(u16(range(3).flatMap(k => { let p = w(0x9FE4 + 2 * k), y = 0; const c = w(p), g = []; p += 2; while (w(p) !== 0xFFFF && g.length < 32) { if (w(p) & 0x8000) { y = w(p) & 255; p += 2; } else { g.push(w(p), w(p + 2)); p += 4; } } while (g.length < 32) g.push(0); return [c, y, ...g]; })));
  add(u8([...range(128).map(gly), ...range(128).map(tinyN)])); O.push(q); PICS = cat([u32(O), ...out]); }
{ const o = [[639, 5, 0], [639, 1, 1]]; let v = 0; for (let c = 0; c < 0xBD; c++) { const t = c ? Math.trunc(stepTime(c) + .5) - 3 : 755; v = min(max(v + sw(0x8698 + 2 * c), 0), 255); o.push([t, 3, v], [t, 4, min((c >> 1) + 15, 50)]); if (!c) for (let k = 0; k < 97; k++) o.push([755 + Math.trunc(k * .4375 + .4), 3, ++v]); if (blasts[c] !== undefined) o.push([t + 1, 1, blasts[c]]); }      // the title's sounds, $83F4-$84A9
  S.ts_ev = u16([...o.sort((p, q) => p[0] - q[0]), [1929, 5, 0]].flatMap(([t, c, x]) => [t, c << 8, x]).concat([0xFFFF, 0, 0])); }
// ---- the SH-2 data
const N = 1921, tb = new Uint8Array(16 * N), px8 = [], uniq = new Map(), at4 = []; let pn = 0;
for (let i = 0; i < N; i++) { if (!im[i]) continue; const [a, x, y] = im[i], k = key(a.p) + ',' + a.w; if (!uniq.has(k)) { const W = a.w + 3 & ~3, t = [], d = []; for (let r = 0; r < a.h; r++) { const o = new Array(W).fill(0); let f = W, l = -1; for (let c = 0; c < a.w; c++) { const v = a.p[r * a.w + c]; if (v !== 255) { o[c] = 16 + v; if (f > c) f = c; l = c; } } f = l < 0 ? 0 : f & ~3; t.push(d.length / 4 * 65536 + f); if (l >= 0) d.push(...o.slice(f, (l | 3) + 1)); } t.push(d.length / 4 * 65536);      // each row without its empty ends
    const o = cat([u32(t), u8(d)]); uniq.set(k, [pn, o.length]); px8.push(o); pn += o.length; }
  tb.set(u16([a.w, a.h, x, y]), 16 * i); at4[i] = uniq.get(k); im[i].at = uniq.get(k); }
const shp = []; for (const a of J[0x61CF]) { const l = []; for (let r = 0; r < 3; r++) { const c = cols(a, r, r + 1); if (c.length) l.push(r - 2, c[0], c.length, 0); } while (l.length < 16) l.push(0); shp.push(...l); } shp.push(0, -8, 16, 0, ...new Array(12).fill(0));
S.h_shk = u16(range(17).flatMap(i => { const r = range(4).map(j => shp.slice(16 * i + 4 * j, 16 * i + 4 * j + 3)).filter(q => q[2]), l = [r.length, ...r.flat()]; while (l.length < 10) l.push(0); return l; }));      // the same shapes as the 68000 code reads them (hot.s)
const fadeT = range(9).flatMap(s => range(32).map(v => max(0, v - Math.round(s * 31 / 7))));
const snd = cat([u32([pages.count, 8 + 512 * pages.count]), u16(stabs), ...pages]), E = new Uint8Array(0), blocks = [tb, u8(shp), cat(SHL), u8(fadeT), E, E, E, u8(smap), snd, SCN, HQ, CN, HS, PICS];
const head = [0x54463332], body = []; let p = 60; for (const b of blocks) { const z = -p & 3; if (z) { body.push(new Uint8Array(z)); p += z; } head.push(p); body.push(b); p += b.length; } { const z = -p & 3; body.push(new Uint8Array(z)); p += z; }
head[5] = 0x20; head[6] = p; head[7] = 20; const sh = cat([u32(head), ...body, ...px8]), so = head[10], dv = new DataView(sh.buffer); for (let i = 0; i < dv.getUint32(so); i++) dv.setUint32(so + 4 + 4 * i, dv.getUint32(so + 4 + 4 * i) + so);
for (let i = 0; i < N; i++) if (im[i]) { dv.setUint32(head[1] + 16 * i + 8, p + im[i].at[0]); dv.setUint32(head[1] + 16 * i + 12, im[i].at[1]); }
return {sym: S, sh, T0}; }

function build(F, engine, L) {                                         // our engine with every blank filled in
  const {sym, sh, T0} = convert(F), rom = new Uint8Array(L.size); rom.set(engine);
  for (const n in L.sym) { const [o, l] = L.sym[n], b = sym[n]; if (n === 'loc_tab') { b.forEach((t, i) => rom.set(t, o + 80 * i + 40)); continue; } if (!b || b.length !== l) throw new Error('piece ' + n + ': ' + (b && b.length) + ' bytes, ' + l + ' expected'); rom.set(b, o); }
  for (const [o, a, n, st, e] of L.disk) for (let i = 0; i < n; i++) { const v = st === 2 ? sg(T0[a + 2 * i] | T0[a + 2 * i + 1] << 8) : T0[a + i]; for (let k = 0; k < e; k++) rom[o + e * i + k] = v >> 8 * (e - 1 - k); }
  if (L.ai) for (let i = 0; i < L.ai[1]; i++) rom[L.ai[0] + i] = T0[0x128F + 4 * Math.floor(i / 3) + 4 * Math.floor(i / 9) + [0, 1, 3][i % 3]];
  rom.set(sh, L.sh);
  let c = 0; for (let i = 0x200; i < rom.length; i += 2) c += rom[i] << 8 | rom[i + 1]; rom[0x18E] = c >> 8; rom[0x18F] = c; return rom; }   // the header's checksum: the 32X compares it when it starts
if (typeof module !== 'undefined') module.exports = {convert, build};
