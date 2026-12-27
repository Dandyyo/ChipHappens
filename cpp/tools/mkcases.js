// Ekstra testtilfeller: eksemplene, det ekte Integrex-programmet, grenser, startverdier
const NC = require('../../app/engine.js'), fs = require('fs'), D = require('../data/data.json');
const out = process.argv[2]; let n = 0; const put = c => fs.writeFileSync(`${out}/x${String(n++).padStart(3, '0')}.json`, JSON.stringify(c));
const doc = (id, name, text, ctl) => { const lines = text.replace(/\r\n?/g, '\n').split('\n'); return { id, name, lines, ctl: ctl || NC.detect(lines, 'auto'), lathe: true, tail: [[21, true], [22, false]] }; };
const docs = D.samples.map((s, i) => doc(i + 1, s.name, s.text));
for (const d of docs) for (const calc of [true, false]) put({ docs, main: d.id, opt: { calc, skip: true, rapid: 20000, home: [0, 0, 200], tail: 'M21=frem, M22=tilbake' } });
for (const d of docs) put({ docs, main: d.id, opt: { lim: { x: [null, 60], y: [-10, 10], m: false }, start: { 500: 3, 1: 2 } } });
for (const d of docs) put({ docs, main: d.id, opt: { lim: { x: [-5, 100], y: null, m: true }, home: [200, 0, 300] } });
for (const c of ['maz', 'ntx', 'fl', 'qt']) for (const d of docs) put({ docs: [{ ...d, ctl: c }], main: d.id, opt: {} });
// det virkelige Integrex-programmet ligger bare lokalt (testdata/privat)
const priv = process.argv[3] || require('path').join(__dirname, '../../testdata/privat/integrex-test.eia');
if (fs.existsSync(priv)) {
const R = fs.readFileSync(priv, 'latin1'), rd = doc(1, 'integrex-test.eia', R);
put({ docs: [rd], main: 1, opt: {} });
put({ docs: [rd], main: 1, opt: { lim: { x: [null, 180], y: [-60, 60], m: false } } });
put({ docs: [rd], main: 1, opt: { calc: false, tc: 10, tf: 100 } });
put({ docs: [{ ...rd, ctl: 'ntx' }], main: 1, opt: {} });
}
console.log('laget', n);
