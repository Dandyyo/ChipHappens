// Kjører JS-motoren på et testtilfelle og skriver samme JSON-format som nccli
const NC = require('../../app/engine.js'), fs = require('fs');
const r6 = v => v == null || !isFinite(v) ? (v == null ? -9.99e99 : v) : Math.round(v * 1e5) / 1e5, num = v => v == null ? null : r6(v);
function dump(c) {
  const out = {};
  try {
    const m = new NC.Machine(c.docs, c.main, c.opt); m.run();
    out.ctl = m.ctl; out.count = m.count; out.done = m.done; out.time = r6(m.time);
    out.steps = m.steps.map(s => [s.t, s.a, s.b, s.line, s.doc, r6(s.len), r6(s.T), r6(s.F), r6(s.S), r6(s.C), num(s.B), s.k, s.lim || 0, s.sp, s.hd]);
    out.pts = m.pts.map(v => Math.round(v * 1e3) / 1e3);
    out.probs = m.probs.map(p => [p.sev, p.line, p.doc, p.msg]);
    out.tl = m.tl;
    out.hist = {}; for (const [k, h] of m.hist) out.hist[k] = [num(h.last), h.w, h.x.length];
    out.out = m.out.map(o => [o.t, o.line]);
    out.tools = m.tools.map(t => [r6(t.T), t.line, r6(t.rap), r6(t.cut), t.n, t.zmin < 1e9 ? r6(t.zmin) : null]);
    const md = c.docs.find(d => d.id === c.main) || c.docs[0], A = NC.analyze(md, c.docs);
    out.items = A.items.map(i => [i.k, i.line, i.title, i.sub, num(i.S), num(i.F)]);
    out.aprobs = A.probs.map(p => [p.sev, p.line, p.msg]);
    out.vars = {}; for (const [k, v] of A.vars) out.vars[k] = [v.uses.length, v.note, v.prog || ''];
  } catch (e) { out.crash = e.message; }
  return out;
}
if (require.main === module) { const c = JSON.parse(fs.readFileSync(process.argv[2], 'utf8')); fs.writeFileSync(process.argv[3], JSON.stringify(dump(c))); }
module.exports = dump;
