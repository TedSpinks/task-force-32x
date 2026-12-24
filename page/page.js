// ---- the page: reads the chosen images, says what is missing, builds the ROM and checks it
function inflate(s) {                                                  // raw deflate from base64
  const b = Uint8Array.from(atob(s), c => c.charCodeAt(0)), o = []; let p = 0, bit = 0, n = 0;
  const get = k => { while (n < k) { bit |= b[p++] << n; n += 8; } const v = bit & (1 << k) - 1; bit >>>= k; n -= k; return v; };
  const tree = l => { const c = new Uint16Array(16), f = [], s = []; for (const v of l) c[v]++; c[0] = 0; let a = 0; for (let i = 1; i < 16; i++) { f[i] = a; a += c[i]; } l.forEach((v, i) => { if (v) s[f[v]++] = i; }); return [c, s]; };
  const sym = ([c, s]) => { let k = 0, f = 0, i = 0; for (let l = 1; l < 16; l++) { k |= get(1); if (k - c[l] < f) return s[i + k - f]; i += c[l]; f = f + c[l] << 1; k <<= 1; } throw new Error('page damaged'); };
  const LB = [3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258], DB = [1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577];
  for (let last = 0; !last;) { last = get(1); const t = get(2); let A, D;
    if (!t) { n = bit = 0; const l = b[p] | b[p + 1] << 8; p += 4; for (let i = 0; i < l; i++) o.push(b[p++]); continue; }
    if (t === 1) { A = tree([...Array(144).fill(8), ...Array(112).fill(9), ...Array(24).fill(7), ...Array(8).fill(8)]); D = tree(Array(30).fill(5)); }
    else { const hl = get(5) + 257, hd = get(5) + 1, hc = get(4) + 4, q = Array(19).fill(0); for (let i = 0; i < hc; i++) q[[16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15][i]] = get(3);
      const H = tree(q), l = []; while (l.length < hl + hd) { const s = sym(H); if (s < 16) l.push(s); else { const v = s === 16 ? l[l.length - 1] : 0; for (let k = s === 16 ? 3 + get(2) : s === 17 ? 3 + get(3) : 11 + get(7); k--;) l.push(v); } } A = tree(l.slice(0, hl)); D = tree(l.slice(hl)); }
    for (;;) { const s = sym(A); if (s < 256) o.push(s); else if (s === 256) break; else { const i = s - 257, l = LB[i] + get(i < 8 || i === 28 ? 0 : (i >> 2) - 1), d = sym(D), q = DB[d] + get(d < 4 ? 0 : (d >> 1) - 1); for (let k = 0; k < l; k++) o.push(o[o.length - q]); } } }
  return Uint8Array.from(o); }
function sha1(m) { const n = m.length, L = ((n + 8 >> 6) + 1) * 16, w = new Int32Array(L), W = new Int32Array(80), R = (x, k) => x << k | x >>> 32 - k; for (let i = 0; i < n; i++) w[i >> 2] |= m[i] << 24 - (i & 3) * 8; w[n >> 2] |= 0x80 << 24 - (n & 3) * 8; w[L - 1] = n * 8;
  let h = [0x67452301, 0xEFCDAB89 | 0, 0x98BADCFE | 0, 0x10325476, 0xC3D2E1F0 | 0]; for (let i = 0; i < L; i += 16) { let [a, b, c, d, e] = h; for (let t = 0; t < 80; t++) { W[t] = t < 16 ? w[i + t] : R(W[t - 3] ^ W[t - 8] ^ W[t - 14] ^ W[t - 16], 1);
    const f = t < 20 ? (b & c | ~b & d) + 0x5A827999 : t < 40 ? (b ^ c ^ d) + 0x6ED9EBA1 : t < 60 ? (b & c | b & d | c & d) + 0x8F1BBCDC : (b ^ c ^ d) + 0xCA62C1D6, x = R(a, 5) + f + e + W[t] | 0; e = d; d = c; c = R(b, 30); b = a; a = x; } h = [h[0] + a | 0, h[1] + b | 0, h[2] + c | 0, h[3] + d | 0, h[4] + e | 0]; }
  return h.map(x => (x >>> 0).toString(16).padStart(8, '0')).join(''); }
function readImage(buf) {                                              // the game files of one disk image, or null
  try { const im = image(buf); if (im.length < 1536 || im[1028] >> 4 !== 15) return null; return files([buf]); } catch (e) { return null; } }
function check(disks) {                                                // both disks' files -> the best copy of each file, the files missing on disk 1, on disk 2, the ones that are not the known ones, every result
  const have = {}, miss = [[], []], other = [], all = [];
  for (const [n, d, h] of NEED) { let best = 'MISSING'; for (const k of [0, 1]) { if (d === 2 - k || !disks[k]) continue;      // d: on disk 1, on disk 2, 3 = on both
      const f = disks[k][n], r = !f ? 'MISSING' : sha1(f).slice(0, 12) !== h ? 'DIFFERENT' : f.fixed ? 'good (damage repaired)' : 'good'; all.push([k + 1, n, r]); if (f && !best.startsWith('good')) { have[n] = f; best = r; } }
    if (best === 'MISSING') miss[d === 2 ? 1 : 0].push(n); else if (best === 'DIFFERENT') other.push(n); }
  return [have, ...miss, other, all]; }
const TEXT = {'good': 'good', 'good (damage repaired)': 'repaired', 'DIFFERENT': 'different', 'MISSING': 'missing or unreadable'};
function report(all, disks) {                                          // the file check as text: totals a disk, then every file, the bad ones first
  const l = all.filter(f => disks.includes(f[0])), sum = disks.map(d => { const c = r => l.filter(f => f[0] === d && f[2] === r).length; return 'DISK ' + d + ': ' + l.filter(f => f[0] === d).length + ' game files, ' + Object.keys(TEXT).filter(c).map(r => c(r) + ' ' + TEXT[r]).join(', '); });
  return [...sum, '', ...['MISSING', 'DIFFERENT', 'good (damage repaired)', 'good'].flatMap(r => l.filter(f => f[2] === r)).map(f => 'disk ' + f[0] + '  ' + f[1].padEnd(10) + f[2])].join('\n'); }
function start() {
  const $ = i => document.getElementById(i), chosen = [null, null]; let url = null;
  const say = (t, c = '') => { $('msg').textContent = t; $('msg').className = c; }, tick = (i, all, some) => { const l = all.filter(f => f[0] === i), g = l.filter(f => f[2].startsWith('good')).length; $('d' + i).className = !some ? '' : g === l.length ? 'ok' : 'no'; $('d' + i + 's').textContent = some ? g + ' of ' + l.length + ' game files good' : 'not chosen yet'; };
  async function take(list) {
    $('save').hidden = true; say('Reading the disks...'); const bad = []; let good = 0;
    for (const f of list) { const v = f.size > 5e7 ? null : readImage(await f.arrayBuffer()); const on = [1, 2].filter(d => v && NEED.some(n => n[1] === d && v[n[0]])); if (!on.length) bad.push(f.name); else { good++; for (const d of on) chosen[d - 1] = v; } }
    const [have, m1, m2, other, all] = check(chosen), some = d => !!chosen[d - 1], t = []; tick(1, all, some(1)); tick(2, all, some(2));
    const disks = [1, 2].filter(some), wrong = all.some(f => disks.includes(f[0]) && !f[2].startsWith('good')); $('check').hidden = !disks.length; $('check').open = wrong; $('list').textContent = report(all, disks);
    if (bad.length) t.push('Not a Task Force disk image: ' + bad.join(', ') + '. The page reads images of 3.5-inch disks in .2mg, .po or .woz format. Unpack a .zip file first.');
    if (m1.length || m2.length) { const part = d => { const m = all.filter(f => f[0] === d && f[2] === 'MISSING').map(f => f[1]); return some(d) ? 'Disk ' + d + ' was read, but ' + (m.length > 1 ? m.length + ' of its game files are' : '1 of its game files is') + ' missing or unreadable: ' + (m.length > 6 ? 'see the file check below' : m.join(', ')) + '.' : 'Now choose disk ' + d + '.'; }; if (m1.length) t.push(part(1)); if (m2.length) t.push(part(2)); return say(t.join('\n'), bad.length || some(1) && m1.length || some(2) && m2.length ? 'bad' : ''); }
    if (!good) return say(t.join('\n'), 'bad');
    say('Building the ROM...'); await new Promise(r => setTimeout(r, 30));
    let rom; try { rom = build(have, inflate(ENGINE), LAYOUT); } catch (e) { return say([...t, other.length ? 'The ROM could not be built: your disks hold another version of ' + other.join(', ') + ', which this page does not know yet.' : 'The ROM could not be built (' + e.message + ').'].join('\n'), 'bad'); }
    const same = sha1(rom) === LAYOUT.sha1; if (url) URL.revokeObjectURL(url); url = URL.createObjectURL(new Blob([rom], {type: 'application/octet-stream'})); $('save').href = url; $('save').hidden = false;
    if (same) say([...t, 'Your ROM is ready, and it is exactly the tested one.'].join('\n'), 'good');
    else say([...t, 'A ROM was built, but it is not the tested one: your disks hold another version of ' + (other.join(', ') || 'some files') + '. It may work, or show faults.'].join('\n'), 'bad'); }
  $('files').onchange = e => { const l = [...e.target.files]; e.target.value = ''; if (l.length) take(l); };
  const z = $('drop'); for (const n of ['dragover', 'dragenter']) document.addEventListener(n, e => { e.preventDefault(); z.classList.add('over'); }); document.addEventListener('dragleave', e => { if (!e.relatedTarget) z.classList.remove('over'); });
  document.addEventListener('drop', e => { e.preventDefault(); z.classList.remove('over'); const l = [...e.dataTransfer.files]; if (l.length) take(l); }); }
