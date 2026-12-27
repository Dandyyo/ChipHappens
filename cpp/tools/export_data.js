// Eksporterer oppslag, sykluser og eksempler fra JS-versjonen til JSON for C++-versjonen
const fs = require('fs'), vm = require('vm'), path = require('path');
const A = path.join(__dirname, '../../app');
const ctx = { self: {}, console }; ctx.NC = require(A + '/engine.js'); vm.createContext(ctx);
for (const f of ['lang.js', 'cycles.js', 'samples.js']) vm.runInContext(fs.readFileSync(A + '/' + f, 'utf8'), ctx);
const L = ctx.self.LANG, C = ctx.self.CYCLES, S = ctx.self.SAMPLES;
const cyc = C.list.map(c => ({ g: c.g, grp: c.grp, name: c.name, desc: c.desc, body: c.body || '', after: typeof c.after === 'function' ? 'G07.1 {ax}0' : (c.after || ''),
  lines: c.lines.map(l => l.map(f => ({ id: f[0], a: f[1], name: f[2], help: f[3] || '', def: String(f[4] ?? ''), o: f[5] || {} }))) }));
const out = { ref: L.REF.map(([t, l]) => ({ t, e: l.map(e => e.slice(0, 4)) })), adr: L.ADR, cycles: cyc, samples: S };
fs.writeFileSync(path.join(__dirname, '../data/data.json'), JSON.stringify(out));
console.log('ref', out.ref.length, 'cycles', cyc.length, 'samples', S.length);
