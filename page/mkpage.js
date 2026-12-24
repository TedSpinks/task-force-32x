// Makes the page a player opens: node page/mkpage.js ENGINEDIR OUT.html
// One file with everything in it: tf.js, convert.js, page.js, the engine (engine/build.sh) and the list of disk files (expected.json).
'use strict';
const fs = require('fs'), path = require('path'), zlib = require('zlib'), [dir, out] = process.argv.slice(2), here = n => fs.readFileSync(path.join(__dirname, n), 'utf8');
if (!out) { console.error('node page/mkpage.js ENGINEDIR OUT.html'); process.exit(2); }
const E = JSON.parse(here('expected.json')), L = {...JSON.parse(fs.readFileSync(path.join(dir, 'layout.json'))), sha1: E.rom.sha1};
const engine = zlib.deflateRawSync(fs.readFileSync(path.join(dir, 'engine.bin')), {level: 9}).toString('base64');
const js = here('tf.js') + here('convert.js').replace("'use strict';\n", '') + here('page.js') + '\nconst NEED=' + JSON.stringify(E.files) + ',LAYOUT=' + JSON.stringify(L) + ',ENGINE="' + engine + '";\nstart();';
const html = here('page.html').replace('/*SCRIPT*/', () => js).replace('/*VERSION*/', () => fs.readFileSync(path.join(__dirname, '../VERSION'), 'utf8').trim());
fs.writeFileSync(out, html); console.log(out + ':', html.length, 'bytes');
