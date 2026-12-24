// The page's work on the command line: node page/build_rom.js [--record] ENGINEDIR DISK1 DISK2 OUT.32x
// Builds the ROM from the two disk images and compares its SHA-1 with expected.json. --record writes expected.json instead: the ROM's size and
// checksums, the engine's SHA-256 (also to engine/engine.sha256) and the disk files the page asks for. Do that only for a ROM you have tested.
'use strict';
const fs = require('fs'), path = require('path'), crypto = require('crypto'), T = require('./tf.js'), C = require('./convert.js');
const a = process.argv.slice(2), record = a[0] === '--record'; if (record) a.shift(); const [dir, d1, d2, out] = a;
if (!out) { console.error('node page/build_rom.js [--record] ENGINEDIR DISK1 DISK2 OUT.32x'); process.exit(2); }
const read = p => { const b = fs.readFileSync(p); return b.buffer.slice(b.byteOffset, b.byteOffset + b.length); }, sum = (h, b) => crypto.createHash(h).update(b).digest('hex');
const D = [d1, d2].map(p => T.files([read(p)])), used = new Set(), F = new Proxy({...D[1], ...D[0]}, {get: (o, k) => { if (typeof k === 'string' && o[k]) used.add(k); return o[k]; }});
const engine = new Uint8Array(read(path.join(dir, 'engine.bin'))), rom = C.build(F, engine, JSON.parse(fs.readFileSync(path.join(dir, 'layout.json'))));
fs.writeFileSync(out, rom); const sha1 = sum('sha1', rom), md5 = sum('md5', rom), J = path.join(__dirname, 'expected.json'); console.log(out + ':', rom.length, 'bytes, MD5', md5);
if (record) {
  const esha = sum('sha256', engine), files = [...used].sort().map(n => [n, (D[0][n] ? 1 : 0) + (D[1][n] ? 2 : 0), sum('sha1', F[n]).slice(0, 12)]);   // name, on which disks (1, 2, 3 = both), start of its SHA-1
  fs.writeFileSync(J, '{"rom": ' + JSON.stringify({size: rom.length, md5, sha1}) + ',\n"files": [\n' + files.map(f => JSON.stringify(f)).join(',\n') + ']}\n');
  fs.writeFileSync(path.join(__dirname, '../engine/engine.sha256'), esha + '  engine.bin\n'); console.log('recorded', files.length, 'disk files'); }
else if (sha1 === JSON.parse(fs.readFileSync(J)).rom.sha1) console.log('This is the tested ROM.');
else { console.log('This is NOT the tested ROM (expected.json).'); process.exitCode = 1; }
