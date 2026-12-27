// Fanger alle simuleringer som JS-testene kjører, og lagrer dem som testtilfeller
const NC = require('../../app/engine.js'), fs = require('fs'), path = require('path');
const dir = process.argv[2]; fs.mkdirSync(dir, { recursive: true });
let n = 0; const seen = new Set(); const Orig = NC.Machine;
NC.Machine = class extends Orig { constructor(docs, main, opt = {}) {
  const c = { docs: docs.map(d => ({ id: d.id, name: d.name || '', lines: d.lines, ctl: d.ctl || null, lathe: !!d.lathe, tail: d.tail || null })), main, opt: JSON.parse(JSON.stringify(opt)) };
  const k = JSON.stringify(c); if (!seen.has(k) && n < 3000) { seen.add(k); fs.writeFileSync(path.join(dir, 'c' + String(n++).padStart(4, '0') + '.json'), k); }
  super(docs, main, opt); } };
const args = process.argv.slice(3), a0 = process.argv[0];
for (const t of args) { const [f, x] = t.split('@'); process.argv = [a0, path.resolve(f), ...(x ? [x] : [])]; try { require(path.resolve(f)); } catch (e) { console.error(t, e.message); } }
process.on('exit', () => console.error('fanget', n));
