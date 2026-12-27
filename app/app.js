/* Brukergrensesnitt. Samme kode i nettleser, Windows og Linux. */
(() => {
const $ = i => document.getElementById(i), esc = s => String(s).replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c])), fmt = NC.fmt, desk = window.desk || null, Pos = CodeMirror.Pos, body = document.body;
const load = (k, d) => { try { return JSON.parse(localStorage.getItem(k)) ?? d; } catch { return d; } }, store = (k, v) => { try { localStorage.setItem(k, JSON.stringify(v)); return true; } catch { return false; } };
const O = { calc: true, skip: true, rapid: 20000, tc: 10, tf: 100, hx: 0, hy: 0, hz: 200, links: '', fs: 14, eol: 'crlf', start: {}, view: { d: 'ZX', m: '4' }, mach: 'auto', tail: 'M21=frem, M22=tilbake', side: innerWidth > 860 || innerWidth <= 640, plot: true, tab: 'nav', split: false, lim: {}, gpu: true, flt: 'alt', kinds: ['tool'], rap: true, col: 't', speed: 1.2, ...load('nc.opt', {}) };
for (const k of ['lim', 'start', 'view']) if (!O[k] || typeof O[k] !== 'object' || Array.isArray(O[k])) O[k] = k === 'view' ? { d: 'ZX', m: '4' } : {};
if (!O.view.m) O.view.m = '4'; if (/^(mill|lathe|mazt)$/.test(O.mach)) O.mach = 'auto'; const saveO = () => { if (store('nc.opt', O)) return true; try { localStorage.removeItem('nc.ses'); } catch {} return store('nc.opt', O); }; // innstillingene er viktigere enn mellomlagrede programmer
let docs = [], act = 0, uid = 1, cmp = null, sim = null, simDoc = null, ana = null, anaDoc = null, tpos = 0, playT = 0, lineMap = new Map(), follow = false, hist = [], dl = null;
const panes = [0, 1].map(i => ({ i, el: $('p' + i), cm: null, d: null, exec: null }));
const isMob = () => matchMedia('(max-width:640px)').matches;
let msgT; const msg = (t, ms = 5000) => { $('stMsg').textContent = t; clearTimeout(msgT); msgT = setTimeout(() => $('stMsg').textContent = '', ms); };

/* ---------- Syntaksfarger ---------- */
CodeMirror.defineMode('nc', () => ({
  startState: () => ({ a: null, d: 0 }), copyState: s => ({ ...s }),
  token(s, st) {
    if (s.sol()) { st.a = null; st.d = 0; }
    if (s.eatSpace()) return null;
    if (s.peek() === '(') { const e = NC.cmEnd(s.string, s.pos); if (e < 0) { s.skipToEnd(); return 'cmt err'; } s.pos = e + 1; return 'cmt'; }
    if (s.eat(';')) { s.skipToEnd(); return 'cmt'; }
    if (s.eat('%')) return 'nn';
    if (s.match(/^#(\d+|<[^>]*>|_\w+)?/)) return 'v';
    if (s.match(/^(GOTO|WHILE|THEN|DPRNT|BPRNT|POPEN|PCLOS|SETVN|ELSE|ENDIF|IF|DO(?=\s*\d)|END(?=\s*\d))/i)) { st.a = null; return 'kw'; }
    if (s.match(/^(EQ|NE|GT|GE|LT|LE|AND|XOR|OR|MOD)(?![A-Z])/i)) return 'kw';
    if (s.match(/^(ASIN|ACOS|ATAN|SIN|COS|TAN|SQRT|SQR|ABS|ROUND|RND|FIX|FUP|LN|EXP|POW|BIN|BCD|ADP|PRM)(?=\s*\[)/i)) return 'kw';
    if (s.match(/^[:O]\s*\d+/i)) return 'prog'; if (s.match(/^N\s*\d+/i)) return 'nn';
    if (s.match(/^G\s*\d+(\.\d)?/i)) return 'g'; if (s.match(/^M\s*\d+/i)) return 'mm';
    let m = s.match(/^[A-Z]/i); if (m) { m = m[0].toUpperCase(); st.a = m === 'T' ? 't' : 'FSHDLPQ'.includes(m) ? 'fs' : 'IJKR'.includes(m) ? 'ijk' : m === 'G' ? 'g' : m === 'M' ? 'mm' : 'ax'; return st.a; }
    if (s.match(/^[-+]?(\d+\.?\d*|\.\d+)/)) { const a = st.a; if (st.d) return 'ax'; return a || 'ax'; }
    const c = s.next(); if (c === '[') { st.d++; } else if (c === ']') { st.d = Math.max(0, st.d - 1); } return null;
  }
}));
CodeMirror.registerHelper('hint', 'nc', cm => {
  const c = cm.getCursor(), l = cm.getLine(c.line).slice(0, c.ch), m = /(#\w*|[A-Z]+\d*\.?\d*)$/i.exec(l), q = (m ? m[0] : '').toUpperCase(), out = [], d = panes[act].d;
  if (ana && (q[0] === '#' || !q)) for (const v of ana.vars.values()) { const t = typeof v.n === 'number' ? '#' + v.n : '#<' + v.n + '>'; if (t.startsWith(q)) out.push([t, v.note || LANG.varInfo(v.n, NC.ARGN)]); }
  for (const [t, ls] of LANG.REF) { if (!LANG.fits(t, d.ctl)) continue; for (const e of ls) { const k = e[0].replace(/^([GM])0(\d)/, '$1$2'); if (!q || k.toUpperCase().startsWith(q) || e[0].toUpperCase().startsWith(q)) out.push([e[3].includes('\n') || e[3].length > 24 ? e[3] : e[3].trim(), e[0] + ' ' + e[1]]); } }
  const seen = new Set(); return { from: Pos(c.line, c.ch - q.length), to: c, list: out.filter(x => !seen.has(x[0] + x[1]) && seen.add(x[0] + x[1])).slice(0, 80).map(([t, s]) => ({ text: t, render: el => { el.append(t.split('\n')[0]); const i = document.createElement('small'); i.textContent = s; el.append(i); } })) };
});

/* ---------- Dokumenter ---------- */
const setCtl = (d, c) => { c = NC.norm(c); d.ctl = c; d.lathe = true; d.mt = NC.isMT(c); }, vk = d => d.mt ? 'm' : 'd', tailL = () => [...String(O.tail).matchAll(/M\s*(\d+)\s*=\s*(\w+)/gi)].map(m => [+m[1], /^(frem|fram|inn|på)/i.test(m[2])]);
function addDoc(o) {
  const v0 = CodeMirror.Doc(o.text.replace(/\r\n?/g, '\n'), 'nc'), d = { id: uid++, name: o.name, path: o.path || null, enc: o.enc || 'utf8', eol: o.eol || (/\r\n/.test(o.text) ? 'crlf' : o.path || /\n/.test(o.text) && !o.fresh ? 'lf' : O.eol), v: [v0, null], bps: new Set() };
  d.v[1] = v0.linkedDoc({ sharedHist: true }); d.gen = o.dirty ? -1 : v0.changeGeneration(true); d.lines = v0.getValue().split('\n'); const ctl = o.ctl || (o.lathe == null ? null : o.lathe ? 'fl' : 'maz'); d.auto = !ctl; setCtl(d, ctl || NC.detect(d.lines, O.mach));
  d.ver = 0; d.stock = o.stock || null; v0.on('change', () => { d.lines = null; d.ver++; changed(d); }); docs.push(d); return d;
}
const dirty = d => d.gen === -1 || !d.v[0].isClean(d.gen), linesOf = d => d.lines || (d.lines = d.v[0].getValue().split('\n'));
let chT, cost = 0;
function changed(d) {
  clearTimeout(chT); $('stRun').textContent = 'Venter …'; tabsSoon();
  chT = setTimeout(() => { if (d.auto) setCtl(d, NC.detect(linesOf(d), O.mach)); refresh(); session(); if (cmp) doDiff(); }, Math.min(2500, Math.max(280, cost * 2)));
}
let tT; const tabsSoon = () => { clearTimeout(tT); tT = setTimeout(tabs, 60); };
let sesT; function session() { clearTimeout(sesT); desk && desk.dirty(docs.some(dirty)); sesT = setTimeout(() => (window.requestIdleCallback || (f => f()))(session0), 2000); }
addEventListener('pagehide', () => { clearTimeout(sesT); session0(); });
function session0() { store('nc.ses', { docs: docs.map(d => ({ name: d.name, path: d.path, enc: d.enc, eol: d.eol, text: linesOf(d).join('\n'), stock: d.stock || null, dirty: dirty(d), ctl: d.auto ? null : d.ctl })), p: panes.map(p => docs.indexOf(p.d)), act }) || (session.w || (session.w = 1, msg('Programmene er for store for automatisk mellomlagring. Husk å lagre.', 8000))); desk && desk.dirty(docs.some(dirty)); }
const A = () => panes[act], cur = () => A().d, cm = () => A().cm;

/* ---------- Ruter og faner ---------- */
function mk(p) {
  p.cm = CodeMirror(p.el.querySelector('.ed'), { mode: 'nc', theme: 'nc', lineNumbers: true, styleActiveLine: true, matchBrackets: { maxScanLines: 1 }, gutters: ['mk', 'CodeMirror-linenumbers'], indentUnit: 0, smartIndent: false, cursorScrollMargin: 60, viewportMargin: 20, inputStyle: 'textarea',
    extraKeys: { 'Ctrl-Space': c => c.showHint({ completeSingle: false }), Tab: c => c.replaceSelection('  '), 'Alt-Down': () => hopTool(1), 'Alt-Up': () => hopTool(-1), 'Alt-Left': back, F12: () => goDef(cm().getCursor()), 'Ctrl-/': () => toggleSkip(), 'Cmd-/': () => toggleSkip(), 'Ctrl-D': c => { const l = c.getCursor().line; c.replaceRange(c.getLine(l) + '\n', Pos(l, 0)); }, 'Ctrl-F': false, 'Ctrl-G': false } });
  p.cm.getInputField().setAttribute('aria-label', 'NC-kode, rute ' + (p.i + 1));
  p.cm.on('focus', () => { if (act !== p.i) { act = p.i; tabs(); refresh(); } });
  p.cm.on('cursorActivity', () => { if (p.i === act) cursor(); });
  p.cm.on('gutterClick', (c, l) => { const d = p.d; d.bps.has(l) ? d.bps.delete(l) : d.bps.add(l); marks(); });
  p.cm.on('scroll', () => { if (cmp && !p.lock) { const q = panes[1 - p.i], s = p.cm.getScrollInfo(); if (q.cm) { q.lock = true; q.cm.scrollTo(s.left, s.top); requestAnimationFrame(() => q.lock = false); } } });
  p.cm.on('mousedown', (c, e) => { if (e.ctrlKey || e.metaKey) { const q = c.coordsChar({ left: e.clientX, top: e.clientY }); if (goDef(q, true)) e.preventDefault(); } });
  const ed = p.cm.getWrapperElement(); ed.addEventListener('mousemove', e => hover(p, e)); ed.addEventListener('mouseleave', () => { clearTimeout(hT); $('tip').hidden = true; });
}
function show(p, d) { if (!d) return; p.d = d; if (!p.cm) mk(p); if (p.cm.getDoc() !== d.v[p.i]) p.cm.swapDoc(d.v[p.i]); p.exec = null; }
function pick(i, d) { act = i; show(panes[i], d); tabs(); refresh(); if (cmp) doDiff(); session(); }
function tabs() {
  for (const p of panes) { if (p.el.hidden) continue; p.el.classList.toggle('act', O.split && p.i === act); p.el.querySelector('.tabs').innerHTML = docs.map(d => `<div class="tab${p.d === d ? ' on' : ''}"><button role="tab" aria-selected="${p.d === d}" data-d="${d.id}" title="${esc(d.path || d.name)}">${dirty(d) ? '● ' : ''}${esc(d.name)}</button><button data-x="${d.id}" aria-label="Lukk ${esc(d.name)}">×</button></div>`).join(''); const o = p.el.querySelector('.tab.on'), T = o && o.parentElement; if (o && (o.offsetLeft < T.scrollLeft || o.offsetLeft + o.offsetWidth > T.scrollLeft + T.clientWidth)) T.scrollLeft = o.offsetLeft - 20; }
  if (cur()) { $('stType').value = cur().ctl; $('stEol').value = cur().eol; document.title = (dirty(cur()) ? '● ' : '') + cur().name + ' – NC Editor'; }
}
panes.forEach(p => { const t = p.el.querySelector('.tabs'); t.onclick = e => { const b = e.target.closest('button'); if (!b) return; const d = docs.find(d => d.id == (b.dataset.d || b.dataset.x)); b.dataset.x ? close(d) : pick(p.i, d); }; t.ondblclick = e => { const b = e.target.closest('[data-d]'); if (b) rename(docs.find(d => d.id == b.dataset.d)); }; });
async function close(d) {
  if (dirty(d)) { const r = await ask('Lagre endringer?', `<p>${esc(d.name)} har endringer som ikke er lagret.</p>`, [['ja', 'Lagre', 1], ['nei', 'Ikke lagre'], ['', 'Avbryt']]); if (!r) return; if (r.b === 'ja' && !await save(d)) return; }
  docs.splice(docs.indexOf(d), 1); if (!docs.length) addDoc({ name: 'ny.nc', text: '%\n\n%\n', fresh: 1 }); panes.forEach(p => { if (p.d === d) show(p, docs.find(x => x !== panes[1 - p.i].d) || docs[0]); }); tabs(); refresh(); if (cmp) doDiff(); session();
}
async function rename(d) { const r = await form('Gi nytt navn', [['n', 'Filnavn', 'text', d.name]], 'Endre'); if (r && r.n.trim()) { d.name = r.n.trim(); d.path = null; d.gen = -1; tabs(); session(); } }
function split(on) { O.split = on; saveO(); panes[1].el.hidden = !on; $('bSplit').setAttribute('aria-pressed', on); if (on && !panes[1].d) show(panes[1], docs.find(d => d !== panes[0].d) || docs[0]); if (!on) { if (cmp) endCmp(); act = 0; } tabs(); fix(); }
const fix = () => requestAnimationFrame(() => panes.forEach(p => p.cm && p.cm.refresh()));

/* ---------- Filer ---------- */
function openMany(fs) { let d; for (const f of fs) { const ex = f.path && docs.find(x => x.path === f.path); d = ex || addDoc(f); } const only = docs.find(x => x.name === 'ny.nc' && !dirty(x) && linesOf(x).join('').replace(/%/g, '') === ''); if (only && docs.length > 1 && d !== only) docs.splice(docs.indexOf(only), 1); if (d) { panes.forEach(p => { if (!docs.includes(p.d)) p.i === act || show(p, d); }); pick(act, d); if (fs.length === 2 && O.split) pick(1 - act, docs[docs.length - 2]); if (fs.length === 1) msg('Åpnet ' + d.name); } }
function decode(buf) { try { return { text: new TextDecoder('utf-8', { fatal: true }).decode(buf), enc: 'utf8' }; } catch { return { text: new TextDecoder('windows-1252').decode(buf), enc: 'latin1' }; } }
async function readFiles(list) { const r = []; for (const f of list) { const { text, enc } = decode(await f.arrayBuffer()); if (/\0/.test(text.slice(0, 4000))) { msg(f.name + ' er ikke en tekstfil'); continue; } r.push({ name: f.name, text, enc }); } openMany(r); }
async function open() { if (desk) { const r = await desk.open(); if (r && r.length) openMany(r); } else $('file').click(); }
$('file').onchange = e => { readFiles([...e.target.files]); e.target.value = ''; };
const outText = d => linesOf(d).join(d.eol === 'crlf' ? '\r\n' : '\n');
async function save(d = cur(), as) {
  const t = outText(d);
  if (desk) { const r = await desk.save({ path: as ? null : d.path, name: d.name, text: t, enc: d.enc }); if (!r) return false; if (r.error) { msg('Lagring feilet: ' + r.error, 9000); return false; } if (r.conflict) { const q = await ask('Filen er endret', `<p>${esc(d.name)} er endret på disken av et annet program siden du åpnet den.</p>`, [['', 'Avbryt'], ['ja', 'Overskriv']]); if (!q || q.b !== 'ja') return false; const z = await desk.save({ path: d.path, name: d.name, text: t, enc: d.enc, force: true }); if (!z || z.error) { msg('Lagring feilet'); return false; } } else { d.path = r.path; d.name = r.name; } }
  else {
    if (as) { const r = await form('Lagre som', [['n', 'Filnavn', 'text', d.name]], 'Lagre'); if (!r) return false; d.name = r.n.trim() || d.name; }
    if (!dl) { const r = await ask('Kopier programmet', '<p>Nedlasting er ikke tilgjengelig i denne visningen. Du kan kopiere hele programmet og lime det inn i en fil.</p>', [['', 'Avbryt'], ['ja', 'Kopier alt']], () => navigator.clipboard.writeText(t)); if (!r || r.b !== 'ja') return false; }
    else try { const b = d.enc === 'latin1' ? new Blob([Uint8Array.from(t, c => c.charCodeAt(0) < 256 ? c.charCodeAt(0) : 63)], { type: 'text/plain' }) : new Blob([t], { type: 'text/plain' }); await dl.save({ filename: /\.(nc|txt|tap|cnc|min|eia|mpf|gcode|ngc|ptp|pim)$/i.test(d.name) ? d.name : d.name + '.nc', data: b }); } catch (e) { msg('Lagringen ble avbrutt'); return false; }
  }
  d.gen = d.v[0].changeGeneration(true); tabs(); session(); msg('Lagret ' + d.name); return true;
}
if (!desk && window.claude && claude.use) claude.use('downloads').then(x => dl = x).catch(() => {});

/* ---------- Analyse og simulering ---------- */
let run = 0;
const simDocs = () => docs.map(d => ({ id: d.id, name: d.name, lines: linesOf(d), lathe: d.lathe, ctl: d.ctl, tail: tailL() }));
const simC = new Map(); // ferdige simuleringer, de tre siste programmene
function refresh() {
  const d = cur(); if (!d) return; const id = ++run; stop();
  const start = {}; for (const k in O.start) if (O.start[k] !== '' && O.start[k] != null) start[k] = +O.start[k];
  const opt = { calc: O.calc, skip: O.skip, rapid: O.rapid, tc: O.tc, tf: O.tf, home: [O.hx, O.hy, O.hz], links: O.links, tcpT: O.tcpT, tail: O.tail, start, prog: d.prog, lim: limOpt(d) }, key = JSON.stringify([opt, d.ctl, O.tail, docs.map(x => x.id + ':' + x.ver + ':' + x.ctl)]), c = simC.get(d.id);
  if (c && c.key === key) { ana = c.ana; anaDoc = d; simC.delete(d.id); simC.set(d.id, c); return ready(c.m, d); }
  const t0 = performance.now(), ds = simDocs(); ana = NC.analyze(ds.find(x => x.id === d.id), ds); anaDoc = d; const a0 = ana;
  let m; try { m = new NC.Machine(ds, d.id, opt); } catch (e) { console.error(e); $('stRun').textContent = 'Feil: ' + e.message; return; }
  const go = () => { if (id !== run) return; const t = performance.now(); try { while (!m.done && performance.now() - t < 30) m.run(400); } catch (e) { console.error(e); m.warn('Intern feil: ' + e.message, 'feil'); m.done = true; } if (!m.done) { $('stRun').textContent = `Regner … ${m.count.toLocaleString('nb')} blokker`; return setTimeout(go); } cost = performance.now() - t0; simC.delete(d.id); simC.set(d.id, { key, m, ana: a0 }); while (simC.size > 3) simC.delete(simC.keys().next().value); ready(m, d); }; go();
}
function ready(m, d) {
  const newD = simDoc !== d || d.vk !== vk(d); d.vk = vk(d); $('stType').value = d.ctl; sim = m; simDoc = d; tpos = m.tl.length; lineMap = new Map(); m.steps.forEach((s, i) => { const k = s.doc + ':' + s.line, a = lineMap.get(k); a ? a.push(i) : lineMap.set(k, [i]); });
  const h = d.lathe; if (newD || !plot.mode || plot.lathe !== h) { plot.lathe = h; setView(O.view[vk(d)]); plot.vs.forEach(v => v.fit = true); }
  setFlt(false); plotExtra(d); plot.set(m, h); $('sR').max = m.tl.length; $('stRun').textContent = `${m.count.toLocaleString('nb')} blokker, ${m.steps.length.toLocaleString('nb')} bevegelser, ca. ${dur(m.time)}`;
  execLine(null); dro(); side(); marks(); cursor(); keyRow();
}
const dur = t => { const s = Math.round(t * 60); return s >= 3600 ? Math.floor(s / 3600) + ' t ' + Math.floor(s % 3600 / 60) + ' min' : s >= 60 ? Math.floor(s / 60) + ' min ' + s % 60 + ' s' : s + ' s'; };
const allProbs = () => { const r = ana ? ana.probs.map(p => ({ ...p, doc: anaDoc.id })) : [], k = new Set(r.map(p => p.doc + ':' + p.line)); if (sim) for (const p of sim.probs) if (!(/^(Linjen kan ikke|GOTO|Finner ikke program|M98)/.test(p.msg) && k.has(p.doc + ':' + p.line))) r.push({ ...p, run: 1 }); const o = { feil: 0, advarsel: 1, info: 2 }; return r.sort((a, b) => o[a.sev] - o[b.sev] || a.line - b.line); };
function marks() {
  const ps = allProbs(), f = ps.filter(p => p.sev === 'feil').length, w = ps.filter(p => p.sev === 'advarsel').length; $('stProb').textContent = f || w ? `${f} feil, ${w} ${w === 1 ? 'advarsel' : 'advarsler'}` : 'Ingen feil funnet';
  for (const p of panes) if (p.cm && p.d) p.cm.operation(() => { p.cm.clearGutter('mk'); const L = p.cm.lineCount(), by = new Map(); for (const q of ps) if (q.doc === p.d.id && q.sev !== 'info' && q.line < L) by.has(q.line) ? by.get(q.line).push(q) : by.set(q.line, [q]); for (const [l, a] of [...by].slice(0, 2000)) { const i = document.createElement('div'), er = a.some(q => q.sev === 'feil'); i.className = er ? 'mkf' : 'mka'; i.textContent = a.length > 1 ? Math.min(9, a.length) : er ? '×' : '!'; i.title = a.map(q => (q.sev === 'feil' ? 'Feil: ' : 'Advarsel: ') + q.msg).join('\n'); p.cm.setGutterMarker(l, 'mk', i); } for (const l of p.d.bps) if (l < L) { const i = document.createElement('div'); i.className = 'bp'; i.title = 'Stoppunkt for avspilling'; p.cm.setGutterMarker(l, 'mk', i); } });
}

/* ---------- Plott og avspilling ---------- */
const plot = new Plot($('cvs'), { pick(i) { const s = sim.steps[i]; plot.hl = [i]; plot.vs.forEach(v => plot.paint(v)); goto(s.line, docs.find(d => d.id === s.doc)); plot.hl = [i]; plot.vs.forEach(v => plot.paint(v)); if (isMob()) body.dataset.m = 'code', fix(); }, hover(h) { if (!h) return $('stPos').textContent = posT(); const n = h.ax === 'XY' ? 'XY' : h.ax === 'YZ' ? 'YZ' : plot.lathe ? 'ZX' : 'XZ'; $('stPos').textContent = `Plott: ${n[0]} ${h.a.toFixed(3)}  ${n[1]} ${(h.b * (plot.lathe && n[1] === 'X' ? 2 : 1)).toFixed(3)}`; } });
plot.useGL = O.gpu !== false;
$('views').innerHTML = [['XY', 'XY'], ['ZX', 'ZX'], ['YZ', 'YZ'], ['3D', '3D'], ['4', 'Alle']].map(([k, t]) => `<button data-v="${k}">${t}</button>`).join('');
$('views').onclick = e => { const v = e.target.dataset.v; if (v) { O.view[vk(cur())] = v; saveO(); setView(v); } };
function setView(v) { plot.layout(v); document.querySelectorAll('#views button').forEach(b => b.setAttribute('aria-pressed', b.dataset.v === v)); }
function keyRow() { const k = O.col === 'T' && sim ? [...new Set(sim.steps.map(s => s.T))].slice(0, 12).map(t => `<span><i style="color:${tcol(t)}"></i>T${t}</span>`).join('') : [['--feed', 'G1 mating'], ['--arc', 'G2/G3 bue'], ['--thr', 'Gjenging']].map(([c, t]) => `<span><i style="color:var(${c})"></i>${t}</span>`).join(''); $('key').innerHTML = '<span><i class="ds" style="color:var(--rap)"></i>G0 ilgang</span>' + k; }
function setT(t, jump) {
  if (!sim) return; tpos = Math.max(0, Math.min(sim.tl.length, t)); plot.setPos(tpos ? sim.ts[tpos - 1] : 0); dro(); if (O.tab === 'var') varVals();
  const i = tpos - 1; if (i >= 0 && tpos < sim.tl.length || jump) execLine(i >= 0 ? { line: sim.tl[i], doc: sim.td[i] } : null, true); else execLine(null);
}
function execLine(x, scroll) {
  for (const p of panes) if (p.exec && p.cm) { p.cm.removeLineClass(p.exec, 'background', 'exec'); p.exec = null; }
  if (!x) return; let p = panes.find(p => !p.el.hidden && p.d && p.d.id === x.doc && p.i === act) || panes.find(p => !p.el.hidden && p.d && p.d.id === x.doc);
  if (!p) return; p.exec = p.cm.addLineClass(x.line, 'background', 'exec'); if (scroll) p.cm.scrollIntoView(Pos(x.line, 0), p.cm.getScrollInfo().clientHeight / 3);
}
function dro() {
  if (!sim) return; const n = tpos ? sim.ts[tpos - 1] : 0, s = sim.steps[n - 1], j = s ? s.b * 3 : -1, P = sim.pts, la = simDoc.lathe, v = i => s ? (P[j + i] * (la && i === 0 ? 2 : 1)).toFixed(3) : '–'; let T = 0; if (n === sim.steps.length) T = sim.time; else for (let i = 0; i < n; i++) T += sim.steps[i].dt;
  const i = tpos - 1, lv = i >= 0 ? sim.tf[i] : 0, d = i >= 0 && docs.find(d => d.id === sim.td[i]), a = [[la ? 'X ø' : 'X', v(0), 1], ['Y', v(1), 1], ['Z', v(2), 1], ...(simDoc.ctl === 'qt' ? [['C', s ? fmt(s.C, 3) : '–'], ['Bakdokke', s && s.tin ? 'frem' : 'tilbake']] : []), ...(simDoc.mt ? [['B', s && s.B != null ? fmt(s.B, 3) : '–'], ['C', s ? fmt(s.C, 3) : '–'], ['Spindel', s ? s.sp : '–']] : []), ['T', s ? s.T : '–'], ['S', s ? fmt(s.S) : '–'], ['F', s ? fmt(s.F) : '–'], ['Linje', i >= 0 ? sim.tl[i] + 1 : '–'], ['Nivå', lv], ['Tid', dur(T)]];
  const out = s ? s.lim : 0; $('dro').innerHTML = a.map(([k, v, x], i) => `<div${x ? ' class="ax"' : ''}>${k}<b${x && i < 2 && out & (1 << i) ? ' class="lim" title="Utenfor endebegrensningen"' : ''}>${esc(v)}</b></div>`).join(''); $('sR').value = tpos; if (d) $('dro').title = d.name;
}
function stop() { if (playT) { cancelAnimationFrame(playT); playT = 0; } $('sP').textContent = 'Spill av'; }
function play() {
  if (playT) return stop(); if (!sim || !sim.tl.length) return; if (tpos >= sim.tl.length) setT(0); $('sP').textContent = 'Pause'; let acc = 0, last = performance.now();
  const f = now => { acc += (now - last) / 1000 * Math.pow(10, O.speed); last = now; const k = Math.floor(acc); if (k) { acc -= k; let t = tpos, hit = false; for (let i = 0; i < k && t < sim.tl.length; i++) { t++; const d = docs.find(d => d.id === sim.td[t - 1]); if (d && d.bps.has(sim.tl[t - 1])) { hit = true; break; } } setT(t, true); if (hit) { stop(); return msg('Stoppunkt på linje ' + (sim.tl[t - 1] + 1)); } if (t >= sim.tl.length) return stop(); } playT = requestAnimationFrame(f); }; playT = requestAnimationFrame(f);
}
const step = n => { stop(); setT(tpos + n, true); };
$('s0').onclick = () => { stop(); setT(0); }; $('sE').onclick = () => { stop(); setT(1e12); }; $('sB').onclick = () => step(-1); $('sF').onclick = () => step(1); $('sP').onclick = play; $('sR').oninput = e => { stop(); setT(+e.target.value, true); }; $('sV').value = O.speed; $('sV').oninput = e => { O.speed = +e.target.value; saveO(); };
$('sC').onclick = () => { if (!sim) return; const l = cm().getCursor().line, id = cur().id; let i = -1; for (let k = tpos; k < sim.tl.length; k++) if (sim.tl[k] === l && sim.td[k] === id) { i = k; break; } if (i < 0) for (let k = 0; k < sim.tl.length; k++) if (sim.tl[k] === l && sim.td[k] === id) { i = k; break; } if (i < 0) return msg('Linjen ble ikke kjørt i simuleringen'); stop(); setT(i + 1, true); };
const toolAt = () => { if (!sim) return 0; const l = cm().getCursor().line, id = cur().id, h = lineMap.get(id + ':' + l); if (h) return sim.steps[h[0]].k; let k = 0; sim.tools.forEach((t, i) => { if (t.doc === id && t.line <= l) k = i + 1; }); const n = sim.tools.findIndex(t => t.doc === id && t.line > l && t.line < l + 14), L = linesOf(cur()); if (n >= 0) { let j = l; while (j < sim.tools[n].line && (!L[j].trim() || /^\s*\(|^\s*G[0-9G.]+\s*$/.test(L[j]))) j++; if (j === sim.tools[n].line) return n + 1; } return k; };
let fk = 0; function setFlt(fit) { const v = O.flt; fk = v === 't' ? toolAt() : 0; const k = fk, f = v === 't' ? s => s.k === k : v === '1' || v === '2' ? s => s.sp === +v : null, fd = v === 't' ? { m: 1, v: k } : f ? { m: 2, v: +v } : null; if (fit) plot.filter(f, fd); else { plot.flt = f; plot.fd = fd; } }
$('pFlt').value = O.flt; $('pFlt').onchange = e => { O.flt = e.target.value; saveO(); setFlt(true); };
/* ---------- Endebegrensninger og emne ---------- */
function limOpt(d) { const L = O.lim[d.ctl]; if (!L || !L.on) return null; const p = k => L[k] === '' || L[k] == null ? null : +L[k], x = [p('x0'), p('x1')], y = [p('y0'), p('y1')]; return { x: x.some(v => v != null) ? x : null, y: y.some(v => v != null) ? y : null, m: L.sys === 'm' }; }
function plotExtra(d) { const L = limOpt(d); $('pLim').classList.toggle('on', !!(L && (L.x || L.y))); $('pLim').title = L && (L.x || L.y) ? 'Endebegrensninger er på: ' + [L.x && 'X ' + L.x.map(v => v ?? '–').join(' til '), L.y && 'Y ' + L.y.map(v => v ?? '–').join(' til ')].filter(Boolean).join(', ') : 'Endebegrensninger for X og Y'; plot.lim = L && { ...L, xs: d.lathe ? 2 : 1, hm: [O.hx, O.hy, O.hz] }; plot.stock = d.stock && d.stock.on !== false ? d.stock : null; }
const redrawExtra = () => { plotExtra(cur()); plot.vs.forEach(v => { plot.fitV(v); plot.redraw(v); }); };
const limNum = s => { s = String(s).trim().replace(/^[XxYy]\s*/, '').replace(/\s*mm$/i, '').replace(/[−–]/g, '-').replace(/\s/g, ''); return s === '' ? '' : /^[+-]?(\d+([.,]\d*)?|[.,]\d+)$/.test(s) ? +s.replace(',', '.') : null; };
async function limDlg() {
  const d = cur(); if (!d) return; let ctl = d.ctl, v = null, err = '';
  for (;;) {
    const L = v || O.lim[ctl] || {}, xd = d.lathe ? ' (diameter)' : '';
    const r = await form('Endebegrensninger', [['ctl', 'Maskin', 'select', ctl, CTL, 'Grensene lagres for hver maskin. Programmet som er åpent bruker ' + (CTL.find(c => c[0] === d.ctl) || [, d.ctl])[1] + '.'], ['on', 'Kontroller endebegrensninger', 'checkbox', L.on ?? true], ['sys', 'Verdiene gjelder', 'select', L.sys || 'w', [['w', 'Arbeidskoordinater (som i programmet)'], ['m', 'Maskinkoordinater']], 'Maskinkoordinater regnes fra referansepunktet under Innstillinger.'], ['x0', 'X minimum' + xd, 'num', L.x0 ?? ''], ['x1', 'X maksimum' + xd, 'num', L.x1 ?? ''], ['y0', 'Y minimum', 'num', L.y0 ?? ''], ['y1', 'Y maksimum', 'num', L.y1 ?? '', 0, 'Tomme felt kontrolleres ikke.']], 'Lagre',
      (err ? `<b class="err">${esc(err)}</b> ` : '') + 'Bevegelser utenfor grensene vises som feil i Kontroll og blir røde i plottet. I arbeidskoordinater hoppes G28, G30 og G53 over, fordi simulatoren ikke kjenner nullpunktet ditt.');
    if (!r) return; const o = { on: r.on, sys: r.sys }; err = '';
    for (const k of ['x0', 'x1', 'y0', 'y1']) { const n = limNum(r[k]); if (n === null) { err = `«${r[k]}» er ikke et tall.`; o[k] = r[k]; } else o[k] = n; }
    if (!err && (o.x0 !== '' && o.x1 !== '' && o.x0 >= o.x1 || o.y0 !== '' && o.y1 !== '' && o.y0 >= o.y1)) err = 'Minimum må være mindre enn maksimum.';
    if (err) { v = o; ctl = r.ctl; continue; }
    O.lim[r.ctl] = o; const ok = saveO(); refresh();
    const any = ['x0', 'x1', 'y0', 'y1'].some(k => o[k] !== '');
    msg(!ok ? 'Grensene gjelder nå, men kunne ikke lagres til neste gang (lagringen er full eller blokkert).' : r.ctl !== d.ctl ? 'Grensene er lagret for ' + CTL.find(c => c[0] === r.ctl)[1] + '. Programmet som er åpent bruker en annen maskin.' : !o.on || !any ? 'Grensene er lagret, men ingen kontroll er slått på.' : 'Grensene er lagret og brukes på programmet.', 9000);
    return;
  }
}
async function stockDlg() {
  const d = cur(), s = d.stock || {}, bb = sim && simDoc === d ? sim.bounds() : null, up = v => Math.ceil(v - 1e-6), cyl = (s.t || (d.lathe ? 'cyl' : 'box')) === 'cyl';
  const sug = bb ? (cyl ? { d: up(Math.max(Math.abs(bb.lo[0]), bb.hi[0], Math.abs(bb.lo[1]), bb.hi[1]) * 2) + 2, l: up(Math.max(0, -bb.lo[2])) + 5, z: Math.max(0, up(bb.hi[2] > 0 && bb.hi[2] < 5 ? 1 : 0)) } : { x0: Math.floor(bb.lo[0]) - 2, x1: up(bb.hi[0]) + 2, y0: Math.floor(bb.lo[1]) - 2, y1: up(bb.hi[1]) + 2, z0: Math.floor(bb.lo[2]), z1: 0 }) : {};
  const g = k => s[k] ?? sug[k] ?? '', fields = cyl ? [['d', 'Diameter', 'num', g('d')], ['id', 'Innerdiameter (rør)', 'num', s.id ?? '', 0, 'Tomt for massivt emne.'], ['l', 'Lengde', 'num', g('l')], ['z', 'Z på forkanten', 'num', g('z') === '' ? 0 : g('z'), 0, 'Emnet går fra denne Z og bakover (minus).']]
    : [['x0', 'X fra', 'num', g('x0')], ['x1', 'X til', 'num', g('x1')], ['y0', 'Y fra', 'num', g('y0')], ['y1', 'Y til', 'num', g('y1')], ['z0', 'Z fra (bunn)', 'num', g('z0')], ['z1', 'Z til (topp)', 'num', g('z1')]];
  const r = await ask('Emne i plottet', `<p>${bb && !d.stock ? 'Verdiene er foreslått ut fra banen. Rett dem til det virkelige emnet.' : 'Emnet vises bak banen i alle visninger.'}</p><div class="f"><label for="d_t">Form</label><select id="d_t" name="t"><option value="cyl"${cyl ? ' selected' : ''}>Sylinder (rundt emne)</option><option value="box"${cyl ? '' : ' selected'}>Blokk</option></select><label for="d_on">Vis emnet</label><span><input type="checkbox" id="d_on" name="on"${s.on === false ? '' : ' checked'}></span>${fields.map(([n, l, t, v, x, h]) => `<label for="d_${n}">${l}</label><input id="d_${n}" name="${n}" type="text" inputmode="decimal" value="${esc(v)}" autocomplete="off">${h ? `<small>${h}</small>` : ''}`).join('')}</div>`, [['fjern', 'Fjern emnet'], ['', 'Avbryt'], ['ok', 'Lagre']]);
  if (!r) return; if (r.b === 'fjern') { d.stock = null; session(); return redrawExtra(); }
  if (r.f.t !== (cyl ? 'cyl' : 'box')) { d.stock = { t: r.f.t }; return stockDlg(); }
  const o = { t: r.f.t, on: r.f.on }; for (const [n] of fields) { const v = r.f[n].trim() === '' ? null : num(r.f[n]); if (r.f[n].trim() !== '' && v === null) return msg('Verdiene må være tall'); o[n] = v; }
  if (cyl ? !(o.d > 0 && o.l > 0) || o.id != null && o.id >= o.d : [['x0', 'x1'], ['y0', 'y1'], ['z0', 'z1']].some(([a, b]) => o[a] == null || o[b] == null || o[a] >= o[b])) return msg(cyl ? 'Diameter og lengde må være større enn 0, og innerdiameter mindre enn diameter' : 'Fyll inn alle mål, med «fra» mindre enn «til»', 8000);
  d.stock = o; session(); redrawExtra();
}
$('pStock').onclick = stockDlg; $('pLim').onclick = limDlg;
$('pFit').onclick = () => plot.fit(); $('pRap').checked = plot.rap = O.rap; $('pRap').onchange = e => { O.rap = plot.rap = e.target.checked; saveO(); plot.refresh(); }; $('pCol').value = plot.col = O.col; $('pCol').onchange = e => { O.col = plot.col = e.target.value; saveO(); keyRow(); plot.refresh(); };
new MutationObserver(() => plot.refresh()).observe(document.documentElement, { attributes: true, attributeFilter: ['data-theme'] }); matchMedia('(prefers-color-scheme:dark)').addEventListener('change', () => plot.refresh());

/* ---------- Navigasjon ---------- */
const posT = () => { const c = cm() && cm().getCursor(); if (!c) return ''; const s = cm().getSelection(); return `Linje ${c.line + 1} av ${cm().lineCount()}, kol. ${c.ch + 1}` + (s ? `, ${s.length} merket` : ''); };
function cursor() {
  const c = cm().getCursor(); $('stPos').textContent = posT(); const h = sim ? lineMap.get(cur().id + ':' + c.line) || [] : []; if (plot.hl.length || h.length) { plot.hl = h.slice(0, 2000); plot.vs.forEach(v => plot.paint(v)); }
  if (O.flt === 't' && sim && toolAt() !== fk) setFlt(true);
  if (O.tab === 'nav') { let on = null; document.querySelectorAll('#nl .row').forEach(r => { r.classList.remove('on'); if (+r.dataset.l <= c.line) on = r; }); if (on) { on.classList.add('on'); } }
}
function goto(line, d, ch = 0, noh) {
  if (d && d !== cur()) { const o = panes.find(p => !p.el.hidden && p.d === d); if (o) act = o.i; else show(A(), d); tabs(); if (!cmp) refresh(); }
  if (!noh) { const c = cm().getCursor(); hist.push([cur(), c.line]); if (hist.length > 100) hist.shift(); }
  line = Math.max(0, Math.min(line, cm().lineCount() - 1)); cm().setCursor(line, ch); cm().scrollIntoView(Pos(line, 0), cm().getScrollInfo().clientHeight / 3); if (isMob()) { body.dataset.m = 'code'; fix(); } else cm().focus();
}
function back() { hist.pop && hist.length && (([d, l]) => docs.includes(d) && goto(l, d, 0, true))(hist.pop()); }
function hopTool(k) { const l = cm().getCursor().line, t = (ana ? ana.items : []).filter(i => i.k === 'tool').map(i => i.line), n = k > 0 ? t.find(x => x > l) : t.filter(x => x < l).pop(); n == null ? msg(k > 0 ? 'Ingen flere verktøyskifter' : 'Ingen tidligere verktøyskifter') : goto(n); }
function goDef(c, click) {
  const t = cm().getLine(c.line), b = NC.parse(t), p = NC.progOf(ana.ix, c.line); let w = b.words.find(w => c.ch >= w.s && c.ch <= w.e);
  if (b.goto && b.goto.v != null && c.ch >= b.gotoAt[0] && c.ch <= b.gotoAt[1]) { const l = p && p.labels.get(b.goto.v); return l ? (goto(l[0]), true) : (msg(`N${b.goto.v} finnes ikke`), true); }
  if (w && w.v != null && (w.L === 'H' || w.L === 'Q') && b.M.includes(98) && !b.words.some(x => x.L === 'P')) { const l = p && p.labels.get(w.v); return l ? (goto(l[0]), true) : (msg(`N${w.v} finnes ikke`), true); }
  if (w && w.v != null && (w.L === 'P' || w.L === 'Q')) {
    if (b.G.some(g => g >= 70 && g <= 73)) { const l = p && p.labels.get(w.v); if (l) return goto(l[0]), true; }
    if (b.M.includes(98) || b.G.some(g => g === 65 || g === 66)) { for (const d of [cur(), ...docs]) { const x = NC.index({ id: d.id, name: d.name, lines: linesOf(d), ctl: d.ctl }).progs.find(p => p.o === w.v || p.fo === w.v); if (x) return goto(x.start, d), true; } msg(`O${w.v} er ikke åpnet`); return true; }
  }
  const r = b.refs.find(r => c.ch >= r.s && c.ch <= r.e); if (r) { tab('var'); const v = [...ana.vars.values()].find(v => v.n === r.n && v.uses.some(u => u.line === c.line)); if (v) { vq = typeof v.n === 'number' ? '#' + v.n : v.n; side(); const u = v.uses.find(u => u.w); if (u && click) goto(u.line); } return true; }
  return false;
}
let hT; function hover(p, e) {
  clearTimeout(hT); $('tip').hidden = true; if (e.buttons || cmp) return; const x = e.clientX, y = e.clientY;
  hT = setTimeout(() => { const q = p.cm.coordsChar({ left: x, top: y }, 'window'); if (q.outside) return; if (q.xRel < 0) q.ch--; const h = descr(p, q); if (!h) return; const t = $('tip'); t.innerHTML = h; t.hidden = false; t.style.left = Math.max(4, Math.min(x + 10, innerWidth - t.offsetWidth - 8)) + 'px'; t.style.top = (y + 22 + t.offsetHeight > innerHeight ? y - t.offsetHeight - 10 : y + 20) + 'px'; }, 350);
}
function descr(p, q) {
  const t = p.cm.getLine(q.line), b = NC.parse(t), out = []; if (p.d === anaDoc) for (const x of allProbs()) if (x.doc === p.d.id && x.line === q.line && x.sev !== 'info') out.push(`<b>${x.sev === 'feil' ? 'Feil' : 'Advarsel'}:</b> ${esc(x.msg)}`);
  const r = b.refs.find(r => q.ch >= r.s && q.ch < r.e), w = b.words.find(w => q.ch >= w.s && q.ch < w.e);
  if (r) { const v = varVal(r.n, p.d, q.line); out.push(`<b>${esc(typeof r.n === 'number' ? '#' + r.n : r.n)} = ${esc(v === undefined ? 'ikke satt' : fmt(v))}</b><br>${esc(LANG.varInfo(r.n, NC.ARGN))}`); }
  else if (w) { if ((w.L === 'G' || w.L === 'M') && w.v != null) { const i = LANG.code(w.L + w.v, p.d.ctl); if (i) out.push(`<b>${esc(i[0])} ${esc(i[1])}</b>${i[2] ? '<br>' + esc(i[2]) : ''}`); } else if (LANG.ADR[w.L]) out.push(`<b>${w.L}</b> ${esc(LANG.ADR[w.L])}`); }
  return out.join('<br>');
}
function varVal(n, d, line) { if (!sim) return; const loc = typeof n === 'number' && n > 0 && n <= 33; let k = typeof n === 'number' ? '#' + n : '#<' + n + '>'; if (loc) { const ix = sim.all.find(a => a.doc.id === d.id), p = ix && NC.progOf(ix, line); if (!p) return; k = NC.progName(p, ix) + k; } return sim.valueAt(k, tpos); }

/* ---------- Sidepanel ---------- */
const KINDS = [['tool', 'Verktøy'], ['op', 'Operasjoner'], ['prog', 'Programmer'], ['call', 'Kall'], ['wcs', 'Nullpunkt'], ['stop', 'Stopp'], ['wait', 'Ventekoder'], ['tail', 'Bakdokke'], ['n', 'N-numre'], ['jump', 'Løkker og hopp'], ['cm', 'Kommentarer']];
let nq = '', vq = '', vf = 'alle', rq = '';
function tab(t) { O.tab = t; saveO(); if (!O.side) toggleSide(true); if (isMob()) body.dataset.m = 'side'; document.querySelectorAll('#side nav button').forEach(b => b.setAttribute('aria-selected', b.dataset.t === t)); $('sbody').scrollTop = 0; side(); }
document.querySelector('#side nav').onclick = e => e.target.dataset.t && tab(e.target.dataset.t);
function side() { const b = $('sbody'), f = document.activeElement, id = f && b.contains(f) ? f.id : null, s = f && f.selectionStart, sc = b.scrollTop; if (!ana) return; ({ nav, var: vars, ref: refs, prob: probs })[O.tab](b); b.scrollTop = sc; if (id && $(id)) { $(id).focus(); try { $(id).setSelectionRange(s, s); } catch {} } }
function nav(b) {
  const val = i => { if (!i.title.includes('#') || !sim || simDoc !== anaDoc) return ''; const m = /#(\d+)/.exec(i.title), v = m && i.k === 'tool' ? (sim.tools.find(t => t.doc === anaDoc.id && t.line === i.line) || {}).T : m ? sim.valueAt('#' + m[1], 1e12) : null; return v ? ' = ' + fmt(v) : ' (uten verdi)'; }, cnt = k => ana.items.filter(i => i.k === k).length, q = nq.toLowerCase(), it = ana.items.filter(i => O.kinds.includes(i.k) && (!q || (i.title + ' ' + i.sub).toLowerCase().includes(q))), tm = i => { const t = sim && simDoc === anaDoc && sim.tools.filter(t => t.doc === anaDoc.id && t.line === i.line); if (!t || !t.length) return ''; return dur(t.reduce((a, t) => a + t.cut + t.rap, 0)); };
  const zm = i => { const t = sim && sim.tools.find(t => t.doc === anaDoc.id && t.line === i.line); return t && t.zmin < 1e9 ? ', min Z ' + fmt(t.zmin, 3) : ''; }, bb = sim && sim.bounds(), la = anaDoc.lathe;
  b.innerHTML = `<input class="full" id="nq" placeholder="Filtrer listen" value="${esc(nq)}"><div class="chips">${KINDS.filter(([k]) => !['wait', 'op', 'tail'].includes(k) || k === 'wait' && anaDoc.mt || k === 'op' && cnt('op') || k === 'tail' && anaDoc.ctl === 'qt').map(([k, t]) => `<button data-k="${k}" aria-pressed="${O.kinds.includes(k)}">${t} ${cnt(k)}</button>`).join('')}</div><div id="nl">${it.slice(0, 800).map(i => `<button class="row" data-l="${i.line}"><small>${i.k === 'tool' && tm(i) ? tm(i) + ', ' : ''}linje ${i.line + 1}</small><b>${esc(i.title + val(i))}</b><span>${esc(i.sub || (i.k === 'tool' ? 'Uten kommentar' : ''))}</span>${i.k === 'tool' && (i.S || i.F) ? `<span>${i.S ? 'S' + fmt(i.S) : ''} ${i.F ? 'F' + fmt(i.F) : ''}${zm(i)}</span>` : ''}</button>`).join('') || '<p>Ingen treff i dette programmet.</p>'}${it.length > 800 ? `<p>Viser 800 av ${it.length}. Filtrer for å finne resten.</p>` : ''}</div>${bb ? `<h3>Utstrekning (mating)</h3><p>${[0, 1, 2].filter(k => !la || k !== 1).map(k => `${'XYZ'[k]}${la && !k ? ' ø' : ''}: ${fmt(bb.lo[k] * (la && !k ? 2 : 1), 3)} til ${fmt(bb.hi[k] * (la && !k ? 2 : 1), 3)}`).join('<br>')}</p>` : ''}`;
  $('nq').oninput = e => { nq = e.target.value; side(); cursor(); }; b.querySelector('.chips').onclick = e => { const k = e.target.dataset.k; if (!k) return; O.kinds = O.kinds.includes(k) ? O.kinds.filter(x => x !== k) : [...O.kinds, k]; if (!O.kinds.length) O.kinds = [k]; saveO(); side(); cursor(); }; $('nl').onclick = e => { const r = e.target.closest('.row'); if (r) { const l = +r.dataset.l; goto(l, anaDoc); const w = ana.items.find(i => i.k === 'wait' && i.line === l); if (w && O.split && !cmp) syncWait(w.title, l); } }; cursor();
}
const occ = (d, m, line) => { const a = Object.entries(NC.waits({ lines: linesOf(d), ctl: d.ctl })).find(([, l]) => l.some(x => x.line === line)); return a ? [+a[0], a[1].filter(x => x.m === m && x.line <= line).length] : [1, 1]; };
function syncWait(m, line) { // vis samme ventekode i den andre ruten
  const p = panes[1 - act], d = p.d, [h, n] = occ(cur(), m, line), W = NC.waits({ lines: linesOf(d), ctl: d.ctl }), L = (d === cur() ? W[3 - h] : W[1].length ? W[1] : W[2]) || [], t = L.filter(x => x.m === m)[n - 1]; if (!t) return msg(m + ' finnes ikke i den andre kanalen');
  p.cm.setCursor(t.line, 0, { scroll: false }); p.cm.scrollIntoView(Pos(t.line, 0), p.cm.getScrollInfo().clientHeight / 3); if (p.exec) p.cm.removeLineClass(p.exec, 'background', 'exec'); p.exec = p.cm.addLineClass(t.line, 'background', 'exec');
}
function waitCheck() {
  const a = panes[0].d, b = O.split ? panes[1].d : a, A = NC.waits({ lines: linesOf(a), ctl: a.ctl }), one = A[2].length || a === b, L = A[1], R = one ? A[2] : NC.waits({ lines: linesOf(b), ctl: b.ctl })[1]; if (!L.length && !R.length) return msg('Fant ingen ventekoder. Velg Integrex eller NTX som maskintype og vis de to kanalene i delt vindu.', 8000);
  const D = NC.diff(L.map(x => x.m), R.map(x => x.m)), nm = one ? ['Øvre (G109 L1)', 'Nedre (G109 L2)'] : [a.name, b.name], rows = D.map(([a0, a1, b0, b1]) => `<p><b>${esc(nm[0])}:</b> ${L.slice(a0, a1).map(x => x.m + ' (linje ' + (x.line + 1) + ')').join(', ') || 'mangler'}<br><b>${esc(nm[1])}:</b> ${R.slice(b0, b1).map(x => x.m + ' (linje ' + (x.line + 1) + ')').join(', ') || 'mangler'}</p>`).join('');
  ask('Ventekoder', D.length ? `<p>Kodene kommer ikke i samme rekkefølge i de to kanalene. Maskinen vil bli stående og vente her:</p>${rows}` : `<p>Alle ${L.length} ventekoder stemmer overens i rekkefølge.</p>`, [['ok', 'Lukk']]);
}
function varList() {
  const m = new Map(ana.vars); if (sim && simDoc === anaDoc) for (const [k, h] of sim.hist) if (!m.has(k)) m.set(k, { key: k, n: h.n, uses: [], prog: typeof h.n === 'number' && h.n <= 33 ? k.slice(0, k.lastIndexOf('#')) : null, note: '' });
  for (const k in O.start) if (!m.has('#' + k) && +k > 33) m.set('#' + k, { key: '#' + k, n: +k, uses: [], note: '' });
  return [...m.values()].filter(v => v.n !== 0).sort((a, b) => (a.prog ? 1 : 0) - (b.prog ? 1 : 0) || String(a.prog || '').localeCompare(String(b.prog || '')) || (typeof a.n === 'number' && typeof b.n === 'number' ? a.n - b.n : String(a.n).localeCompare(String(b.n))));
}
function vars(b) {
  const q = vq.toLowerCase().replace(/^#/, ''), vs = varList().filter(v => (vf === 'alle' || vf === 'lok' && v.prog || vf === 'fel' && v.n >= 100 && v.n < 1000 || vf === 'sys' && v.n >= 1000) && (!q || (/^\d+$/.test(q) ? String(v.n) === q || String(v.n).startsWith(q) : (v.n + ' ' + v.note + ' ' + LANG.varInfo(v.n, NC.ARGN)).toLowerCase().includes(q))));
  let pr; b.innerHTML = `<input class="full" id="vq" placeholder="Søk nummer eller beskrivelse" value="${esc(vq)}"><div class="chips">${[['alle', 'Alle'], ['fel', 'Felles'], ['lok', 'Lokale'], ['sys', 'System']].map(([k, t]) => `<button data-f="${k}" aria-pressed="${vf === k}">${t}</button>`).join('')}</div><p id="vw"></p><div class="vh"><span>Variabel</span><span>Verdi</span><span>Startverdi</span></div>${vs.slice(0, 400).map(v => { const h = sim && sim.hist.get(v.key), rd = v.uses.filter(u => !u.w), wr = v.uses.filter(u => u.w), ls = a => a.slice(0, 8).map(u => `<a data-l="${u.line}" tabindex="0" role="button">${u.line + 1}</a>`).join(' ') + (a.length > 8 ? ' +' + (a.length - 8) : ''), hd = v.prog !== pr ? (pr = v.prog, v.prog ? `<h3>Lokale i ${esc(v.prog)}</h3>` : '') : ''; return hd + `<div class="vr"><div class="t"><code>${esc(typeof v.n === 'number' ? '#' + v.n : v.n)}</code><output data-k="${esc(v.key)}"></output>${typeof v.n === 'number' && v.prog == null && !(v.n >= 4001 && v.n < 5100) ? `<span class="sv"><input data-n="${v.n}" id="st${v.n}" inputmode="decimal" aria-label="Startverdi #${v.n}" placeholder="tom" value="${esc(O.start[v.n] ?? '')}">${O.start[v.n] != null ? `<button data-x="${v.n}" title="Fjern startverdien" aria-label="Fjern startverdi #${v.n}">×</button>` : ''}</span>` : '<span></span>'}</div><div class="s">${esc(v.note || LANG.varInfo(v.n, NC.ARGN))}</div><div class="s">${wr.length ? 'Settes: ' + ls(wr) : 'Settes ikke i programmet'}${rd.length ? '<br>Leses: ' + ls(rd) : ''}${h && h.w > 1 && h.min < h.max ? `<br>Område ${fmt(h.min)} til ${fmt(h.max)}, endret ${h.w} ganger` : ''}</div></div>`; }).join('') || '<p>Ingen variabler passer.</p>'}<h3>Legg til startverdi</h3><p>For variabler som maskinen eller et annet program har satt fra før.</p><input id="vn" placeholder="Variabelnummer, f.eks. 500" inputmode="numeric" class="full"><button id="va" class="full">Legg til</button>${sim && sim.out.length ? `<h3>Utskrift fra DPRNT</h3>${sim.out.slice(0, 200).map(o => `<button class="row" data-o="${o.line}">${esc(o.t)}</button>`).join('')}` : ''}`;
  varVals(); $('vq').oninput = e => { vq = e.target.value; side(); };
  b.querySelector('.chips').onclick = e => { if (e.target.dataset.f) { vf = e.target.dataset.f; side(); } };
  b.onclick = e => { if (O.tab !== 'var') return; const l = e.target.closest('[data-l],[data-o]'); if (l) goto(+(l.dataset.l ?? l.dataset.o), anaDoc); }; b.onkeydown = e => { if (e.key === 'Enter' && e.target.matches('a[data-l]')) goto(+e.target.dataset.l, anaDoc); };
  b.querySelectorAll('input[data-n]').forEach(i => i.onchange = () => { const v = i.value.trim().replace(',', '.'); if (v !== '' && !isFinite(+v)) { msg('Startverdien må være et tall'); i.value = O.start[i.dataset.n] ?? ''; return; } if (v === '') delete O.start[i.dataset.n]; else O.start[i.dataset.n] = v; saveO(); refresh(); });
  b.querySelectorAll('button[data-x]').forEach(x => x.onclick = () => { delete O.start[x.dataset.x]; saveO(); refresh(); msg('Startverdien for #' + x.dataset.x + ' er fjernet'); });
  $('va').onclick = () => { const n = parseInt($('vn').value.replace('#', '')); if (!(n >= 100)) return msg('Skriv et variabelnummer fra 100 og oppover'); O.start[n] = O.start[n] ?? '0'; saveO(); vq = ''; refresh(); };
}
function varVals() { const end = !sim || tpos >= sim.tl.length; if ($('vw')) $('vw').textContent = end ? 'Verdier når programmet er ferdig. Bruk avspillingen for å se verdiene underveis.' : `Verdier etter linje ${tpos ? sim.tl[tpos - 1] + 1 : 0}.`; document.querySelectorAll('#sbody output[data-k]').forEach(o => { const v = sim && sim.valueAt(o.dataset.k, tpos); o.textContent = v === undefined ? 'ikke satt' : fmt(v); o.className = v == null ? 'nil' : ''; }); }
const cyG = new Set(CYCLES.list.map(c => c.g));
function refs(b) {
  const q = rq.toLowerCase(), L = LANG.REF.filter(x => LANG.fits(x[0], cur().ctl)).sort((a, b) => /NTX|Integrex|QuickTurn|Fanuc dreiebenk/.test(b[0]) - /NTX|Integrex|QuickTurn|Fanuc dreiebenk/.test(a[0])).map(([t, l]) => [t, l.filter(e => !q || (e[0] + ' ' + e[0].replace(/^([GM])0/, '$1') + ' ' + e[1] + ' ' + e[2]).toLowerCase().includes(q))]).filter(x => x[1].length), op = new Set([...b.querySelectorAll('.rf[open]')].map(d => d.dataset.t));
  b.innerHTML = `<input class="full" id="rq" placeholder="Søk G-kode, funksjon, variabel" value="${esc(rq)}"><p>Klikk for å sette inn i koden ved markøren.</p>${L.map(([t, l]) => `<details class="rf" data-t="${esc(t)}"${q || op.has(t) || !op.size && t === 'Macro B: styring' ? ' open' : ''}><summary>${esc(t)}</summary>${l.map(e => `<button class="row" data-i="${esc(e[3])}">${cyG.has(e[0]) ? `<span class="fy" role="button" data-c="${esc(e[0])}">Fyll ut</span>` : ''}<b>${esc(e[0])}</b> <em>${esc(e[1])}</em>${e[2] ? `<span>${esc(e[2])}</span>` : ''}</button>`).join('')}</details>`).join('') || '<p>Ingen treff.</p>'}`;
  $('rq').oninput = e => { rq = e.target.value; side(); }; b.querySelectorAll('[data-i]').forEach(r => r.onclick = e => { const y = e.target.closest('[data-c]'); if (y) return cycleDlg(y.dataset.c); cm().replaceSelection(r.dataset.i); if (isMob()) body.dataset.m = 'code'; cm().focus(); });
}
function probs(b) { const p = allProbs(); b.innerHTML = p.length ? p.slice(0, 500).map((x, i) => `<button class="row" data-p="${i}"><small>${x.doc !== anaDoc.id ? esc((docs.find(d => d.id === x.doc) || {}).name || '') + ' ' : ''}l. ${x.line + 1}</small><b style="color:${x.sev === 'feil' ? '#c62f22' : 'inherit'}">${{ feil: 'Feil', advarsel: 'Advarsel', info: 'Merk' }[x.sev]}${x.run ? ' i simulering' : ''}</b><span style="white-space:normal">${esc(x.msg)}</span></button>`).join('') : '<p>Ingen feil funnet. Kontrollen dekker syntaks, hopp, løkker, buer og makrokall, men erstatter ikke innkjøring på maskinen.</p>'; b.querySelectorAll('[data-p]').forEach(r => r.onclick = () => { const x = p[r.dataset.p]; goto(x.line, docs.find(d => d.id === x.doc), x.s || 0); }); }
$('stProb').onclick = () => tab('prob');

/* ---------- Sammenligning ---------- */
function startCmp() { if (docs.length < 2) return msg('Åpne to programmer for å sammenligne'); if (!O.split) split(true); if (panes[0].d === panes[1].d) show(panes[1 - act], docs.find(d => d !== cur())); cmp = { b: [], i: -1, plot: O.plot, mk: [] }; if (!isMob() && innerWidth < 1500) togglePlot(false); $('cmpbar').hidden = $('map').hidden = false; $('bCmp').setAttribute('aria-pressed', true); tabs(); doDiff(); if (isMob()) body.dataset.m = 'code'; fix(); if (cmp.b.length) goDiff(0); }
function clearCmp() { if (cmp) cmp.mk.forEach(f => f()); if (cmp) cmp.mk = []; }
function endCmp() { if (!cmp) return; const p = cmp.plot; panes.forEach(p => p.cm && p.cm.operation(() => p.i || clearCmp())); cmp = null; $('cmpbar').hidden = $('map').hidden = true; $('bCmp').setAttribute('aria-pressed', false); if (p && !O.plot) togglePlot(true); fix(); refresh(); }
function doDiff() {
  if (!cmp || panes[0].d === panes[1].d) { if (cmp) { clearCmp(); cmp.b = []; $('cInfo').textContent = 'Velg to ulike programmer'; $('map').innerHTML = ''; } return; }
  const o = { n: $('cN').checked, ws: $('cWs').checked, cm: $('cCm').checked }, L = panes.map(p => linesOf(p.d)), B = NC.diff(...L.map(l => l.map(t => NC.normLine(t, o)))), [a, b] = panes.map(p => p.cm); cmp.b = B; cmp.i = Math.min(cmp.i, B.length - 1);
  a.operation(() => b.operation(() => {
    clearCmp(); const K = cmp.mk, mark = (c, l, k) => { const h = c.addLineClass(l, 'background', k); K.push(() => c.removeLineClass(h, 'background', k)); }, th = a.defaultTextHeight(), pad = (c, l, n) => { if (n <= 0) return; const e = document.createElement('div'); e.className = 'pad'; e.style.height = n * th + 'px'; const w = c.addLineWidget(Math.max(0, l - 1), e, { above: l === 0, coverGutter: false }); K.push(() => w.clear()); };
    B.forEach(([a0, a1, b0, b1], n) => { const na = a1 - a0, nb = b1 - b0, k = na && nb ? 'd-ch' : na ? 'd-del' : 'd-add'; for (let i = a0; i < a1; i++) mark(a, i, i - a0 < nb ? 'd-ch' : 'd-del'); for (let i = b0; i < b1; i++) mark(b, i, i - b0 < na ? 'd-ch' : 'd-add');
      if (n < 1500) for (let i = 0; i < Math.min(na, nb, 200); i++) { const s = [L[0][a0 + i], L[1][b0 + i]], t = s.map(x => x.match(/[A-Z]?[-+]?[\d.]+|\s+|./gi) || []); if (t[0].length + t[1].length > 400) continue; for (const [x0, x1, y0, y1] of NC.diff(t[0], t[1])) [[a, a0 + i, t[0], x0, x1], [b, b0 + i, t[1], y0, y1]].forEach(([c, l, t, f, e]) => { if (f === e) return; const s = t.slice(0, f).join('').length, m = c.markText(Pos(l, s), Pos(l, s + t.slice(f, e).join('').length), { className: 'd-x' }); K.push(() => m.clear()); }); }
      if (na < nb) pad(a, a1, nb - na); if (nb < na) pad(b, b1, na - nb); });
    if (cmp.i >= 0) curD();
  }));
  $('map').innerHTML = B.slice(0, 600).map(([a0, a1, b0, b1], i) => `<i data-i="${i}" class="${a1 === a0 ? 'add' : b1 === b0 ? 'del' : 'ch'}" style="top:${a0 / L[0].length * 100}%;height:${Math.max(a1 - a0, 1) / L[0].length * 100}%"></i>`).join(''); info(); const s = a.getScrollInfo(); b.scrollTo(s.left, s.top);
}
const info = () => $('cInfo').textContent = cmp.b.length ? (cmp.i >= 0 ? `Forskjell ${cmp.i + 1} av ${cmp.b.length}` : `${cmp.b.length} ${cmp.b.length === 1 ? 'forskjell' : 'forskjeller'}`) : 'Programmene er like';
function curD() { const [a0, a1, b0, b1] = cmp.b[cmp.i]; [[panes[0].cm, a0, a1], [panes[1].cm, b0, b1]].forEach(([c, f, t]) => { for (let i = f; i < t; i++) { const h = c.addLineClass(i, 'wrap', 'd-cur'); cmp.mk.push(() => c.removeLineClass(h, 'wrap', 'd-cur')); } }); }
function goDiff(i) { if (!cmp || !cmp.b.length) return; cmp.i = (i + cmp.b.length) % cmp.b.length; const [a0, a1, b0, b1] = cmp.b[cmp.i], k = a1 > a0 ? 0 : 1, c = panes[k].cm; doDiff(); const y = c.heightAtLine(k ? b0 : a0, 'local') - c.getScrollInfo().clientHeight / 3; c.scrollTo(null, Math.max(0, y)); panes[0].cm.setCursor(Math.min(a0, panes[0].cm.lineCount() - 1), 0, { scroll: false }); panes[1].cm.setCursor(Math.min(b0, panes[1].cm.lineCount() - 1), 0, { scroll: false }); info(); }
function setLines(c, f, t, ls) { const n = c.lineCount(); if (t < n) c.replaceRange(ls.length ? ls.join('\n') + '\n' : '', Pos(f, 0), Pos(t, 0)); else if (f > 0) c.replaceRange(ls.length ? '\n' + ls.join('\n') : '', Pos(f - 1), Pos(n - 1)); else c.setValue(ls.join('\n')); }
function copyD(to) { if (!cmp || !cmp.b.length) return; if (cmp.i < 0) cmp.i = 0; const [a0, a1, b0, b1] = cmp.b[cmp.i]; if (to === 0) setLines(panes[0].cm, a0, a1, linesOf(panes[1].d).slice(b0, b1)); else setLines(panes[1].cm, b0, b1, linesOf(panes[0].d).slice(a0, a1)); const i = cmp.i; cmp.i = -1; doDiff(); if (cmp.b.length) goDiff(Math.min(i, cmp.b.length - 1)); }
$('cPrev').onclick = () => goDiff(cmp.i < 0 ? -1 : cmp.i - 1); $('cNext').onclick = () => goDiff(cmp.i + 1); $('cL').onclick = () => copyD(0); $('cR').onclick = () => copyD(1); $('cX').onclick = endCmp; for (const i of ['cN', 'cWs', 'cCm']) $(i).onchange = () => { cmp.i = -1; doDiff(); }; $('map').onclick = e => e.target.dataset.i && goDiff(+e.target.dataset.i);

/* ---------- Søk ---------- */
let fm = [], ov = null;
function fre() { const q = $('fq').value; if (!q) return null; try { return new RegExp($('fRe').checked ? q : q.replace(/[.*+?^${}()|[\]\\]/g, '\\$&'), 'g' + ($('fCase').checked ? '' : 'i')); } catch { return undefined; } }
function fUp() { const r = fre(), c = cm(); panes.forEach(p => ov && p.cm && p.cm.removeOverlay(ov)); ov = null; fm = []; if (r === undefined) return $('fn').textContent = 'Ugyldig uttrykk'; if (!r) return $('fn').textContent = ''; linesOf(cur()).forEach((t, l) => { for (const m of t.matchAll(r)) if (m[0]) fm.push([l, m.index, m[0].length]); }); $('fn').textContent = fm.length ? fm.length + ' treff' : 'Ingen treff'; ov = { token(s) { r.lastIndex = s.pos; const m = r.exec(s.string); if (m && m[0] && m.index === s.pos) { s.pos += m[0].length; return 'fnd'; } m && m[0] ? s.pos = m.index : s.skipToEnd(); return null; } }; c.addOverlay(ov); }
function fGo(k) { fUp(); if (!fm.length) return; const c = cm().getCursor(k > 0 ? 'to' : 'from'); let i = k > 0 ? fm.findIndex(m => m[0] > c.line || m[0] === c.line && m[1] >= c.ch) : fm.findLastIndex(m => m[0] < c.line || m[0] === c.line && m[1] + m[2] <= c.ch); if (i < 0) i = k > 0 ? 0 : fm.length - 1; const m = fm[i]; cm().setSelection(Pos(m[0], m[1]), Pos(m[0], m[1] + m[2])); cm().scrollIntoView(null, 120); $('fn').textContent = `${i + 1} av ${fm.length}`; }
function fOpen() { $('find').hidden = false; const s = cm().getSelection(); if (s && !s.includes('\n')) $('fq').value = s; $('fq').focus(); $('fq').select(); fUp(); fix(); } function fClose() { $('find').hidden = true; $('fq').value = ''; fUp(); fix(); cm().focus(); }
const rep = t => $('fRe').checked ? t.replace(new RegExp(fre().source, fre().flags.replace('g', '')), $('fr').value) : $('fr').value;
$('fq').oninput = fUp; $('fRe').onchange = $('fCase').onchange = fUp; $('fNext').onclick = () => fGo(1); $('fPrev').onclick = () => fGo(-1); $('fX').onclick = fClose; $('fq').onkeydown = e => { if (e.key === 'Enter') { e.preventDefault(); fGo(e.shiftKey ? -1 : 1); } }; $('find').onkeydown = e => { if (e.key === 'Escape') fClose(); };
$('fRep').onclick = () => { const r = fre(), s = cm().getSelection(); if (!r) return; const m = s && r.exec(s); if (m && m[0] === s) cm().replaceSelection(rep(s)); fGo(1); };
$('fAll').onclick = () => { fUp(); const n = fm.length; if (!n) return; cm().operation(() => { for (const [l, c, k] of fm.slice().reverse()) cm().replaceRange(rep(cm().getRange(Pos(l, c), Pos(l, c + k))), Pos(l, c), Pos(l, c + k), '*fa'); }); fUp(); msg(n + ' erstattet'); };

/* ---------- Dialoger ---------- */
{ let dn = false; const ute = e => { const r = $('dlg').getBoundingClientRect(); return e.clientX < r.left || e.clientX > r.right || e.clientY < r.top || e.clientY > r.bottom; }; $('dlg').addEventListener('pointerdown', e => { dn = e.target === $('dlg') && ute(e); }); $('dlg').addEventListener('click', e => { if (dn && e.target === $('dlg') && ute(e)) $('dlg').close(); dn = false; }); }
function ask(title, html, btns, onYes) { return new Promise(res => { const d = $('dlg'); d.innerHTML = `<form method="dialog"><h2>${esc(title)}</h2>${html}<div class="b">${btns.map(([v, t, p], i) => `<button value="${v}" type="${v ? 'submit' : 'button'}"${p || i === btns.length - 1 && !btns.some(x => x[2]) ? ' class="pri"' : ''}>${t}</button>`).join('')}</div></form>`; let r = null; const f = d.querySelector('form'); f.onsubmit = e => { e.preventDefault(); const v = (e.submitter || f.querySelector('.pri')).value; r = { b: v, f: Object.fromEntries([...f.querySelectorAll('[name]')].map(i => [i.name, i.type === 'checkbox' ? i.checked : i.value])) }; if (onYes && v === 'ja') Promise.resolve(onYes()).catch(() => msg('Kopiering ble ikke tillatt')); d.close(); }; f.querySelectorAll('.b button[value=""]').forEach(b => b.onclick = () => d.close()); d.onclose = () => res(r); d.showModal(); const i = f.querySelector('input,select'); if (i) i.focus(), i.select && i.select(); else f.querySelector('.pri').focus(); }); }
async function form(title, fs, ok, intro = '') { const r = await ask(title, (intro ? `<p>${intro}</p>` : '') + '<div class="f">' + fs.map(([n, l, t, v, x, hint]) => `<label for="d_${n}">${l}</label>${t === 'select' ? `<select id="d_${n}" name="${n}">${x.map(([a, b]) => `<option value="${a}"${a == v ? ' selected' : ''}>${b}</option>`).join('')}</select>` : t === 'checkbox' ? `<span><input type="checkbox" id="d_${n}" name="${n}"${v ? ' checked' : ''}></span>` : `<input id="d_${n}" name="${n}" type="text"${t === 'num' ? ' inputmode="decimal"' : ''} value="${esc(v)}" autocomplete="off">`}${hint ? `<small>${hint}</small>` : ''}`).join('') + '</div>', [['', 'Avbryt'], ['ok', ok]]); return r && r.f; }
const num = s => { const v = parseFloat(String(s).replace(',', '.')); return isFinite(v) ? v : null; };
function palette() {
  const d = $('dlg'); d.innerHTML = '<form method="dialog"><h2>Gå til</h2><input class="full" id="gq" autocomplete="off" placeholder="120, N100, T3, O9100 eller tekst" aria-label="Gå til"><div id="gl"></div></form>'; let L = []; const up = () => { const q = $('gq').value.trim().toLowerCase(), it = ana.items.filter(i => i.k !== 'wcs'); L = []; if (/^\d+$/.test(q)) L.push({ line: +q - 1, title: 'Linje ' + q, sub: cm().getLine(+q - 1) || '' }); const h = it.map(i => { const t = i.title.toLowerCase(); return [t === q ? 0 : t.startsWith(q) ? 1 : (t + ' ' + i.sub.toLowerCase()).includes(q) ? 2 : 9, i]; }).filter(x => x[0] < 9 && (q || x[1].k === 'tool' || x[1].k === 'prog')).sort((a, b) => a[0] - b[0]).map(x => x[1]); L.push(...h.slice(0, 60)); $('gl').innerHTML = L.map((i, n) => `<button type="button" class="row${n ? '' : ' on'}" data-n="${n}"><small>l. ${i.line + 1}</small><b>${esc(i.title)}</b><span>${esc(i.sub)}</span></button>`).join('') || '<p>Ingen treff</p>'; }, go = i => { d.close(); if (L[i]) goto(L[i].line, anaDoc); };
  $('gq').oninput = up; $('gl').onclick = e => { const b = e.target.closest('[data-n]'); if (b) go(+b.dataset.n); }; d.querySelector('form').onsubmit = e => { e.preventDefault(); go([...$('gl').querySelectorAll('.row')].findIndex(r => r.classList.contains('on'))); }; $('gq').onkeydown = e => { const k = { ArrowDown: 1, ArrowUp: -1 }[e.key]; if (!k) return; e.preventDefault(); const r = [...$('gl').querySelectorAll('.row')], i = r.findIndex(x => x.classList.contains('on')), n = r[i + k]; if (n) { r[i].classList.remove('on'); n.classList.add('on'); n.scrollIntoView({ block: 'nearest' }); } }; d.onclose = null; up(); d.showModal(); $('gq').focus();
}
const CTL = [...$('stType').options].map(o => [o.value, o.textContent]);
async function settings() {
  const r = await form('Innstillinger', [['mach', 'Maskin når programmet ikke avslører den', 'select', O.mach, [['auto', 'Finn ut selv'], ...CTL]], ['calc', 'Tall uten desimalpunkt', 'select', O.calc ? 1 : 0, [[1, 'X100 = 100 mm'], [0, 'X100 = 0,100 mm']], 'Velg det samme som maskinparameteren. Påvirker plottet, ikke koden.'], ['skip', 'Hopp over blokker med /', 'checkbox', O.skip], ['rapid', 'Ilgang (mm/min)', 'num', O.rapid, 0, 'Brukes bare til å beregne tid.'], ['tc', 'Verktøyskifte (sekunder)', 'num', O.tc, 0, 'Legges til tiden for hvert verktøyskifte.'], ['tf', 'Matetid (%)', 'num', O.tf, 0, 'Justerer matetiden for akselerasjon og korte linjer. Over 100 gir lengre tid.'], ['hx', 'Referansepunkt X', 'num', O.hx, 0, 'Maskinens nullpunkt sett fra delens nullpunkt. Brukes for G28, G30 og G53. X er radius på dreiebenk.'], ['hy', 'Referansepunkt Y', 'num', O.hy], ['hz', 'Referansepunkt Z', 'num', O.hz], ['tcpT', 'G43.4 på Integrex: koordinatene følger delen', 'checkbox', O.tcpT, 0, 'Slå på hvis parameter F85 bit 2 er 0. Av betyr at C/U dreier delen under banen.'], ['gpu', 'Tegn plottet med grafikkortet', 'checkbox', O.gpu !== false, 0, plot.gpu ? 'I bruk nå.' : O.gpu !== false ? 'Ikke tilgjengelig på denne maskinen. Vanlig tegning brukes.' : 'Av.'], ['tail', 'Bakdokke på QuickTurn', 'text', O.tail, 0, 'M-kode = frem eller tilbake. Kontroller mot maskinens M-kodeliste.'], ['links', 'Egne makrokoder', 'text', O.links, 0, 'Koder som kaller makroer via parameter, f.eks. G100=9010, M6=9001.'], ['eol', 'Linjeskift i nye filer', 'select', O.eol, [['crlf', 'CRLF (Windows, de fleste styringer)'], ['lf', 'LF (Linux)']]], ['fs', 'Skriftstørrelse i koden', 'num', O.fs]], 'Lagre'); if (!r) return;
  O.mach = r.mach; docs.forEach(d => d.auto && setCtl(d, NC.detect(linesOf(d), O.mach))); O.calc = r.calc === '1'; O.skip = r.skip; O.tail = r.tail; if (O.gpu !== r.gpu) { O.gpu = r.gpu; plot.useGL = r.gpu; plot.layout(plot.mode); if (sim) { plot.m = null; plot.set(sim, plot.lathe); } } O.tcpT = r.tcpT; O.rapid = Math.max(1, num(r.rapid) || 20000); O.tc = Math.max(0, num(r.tc) ?? 10); O.tf = Math.min(500, Math.max(10, num(r.tf) || 100)); for (const k of ['hx', 'hy', 'hz']) O[k] = num(r[k]) ?? 0; O.links = r.links; O.eol = r.eol; O.fs = Math.max(9, Math.min(32, num(r.fs) || 14)); saveO(); font(); refresh();
}
const font = () => { document.documentElement.style.setProperty('--fs', O.fs + 'px'); fix(); if (cmp) doDiff(); };
const apply = (ls, t) => { const c = cm(), s = c.getScrollInfo(), q = c.getCursor(), o = linesOf(cur()).join('\n'), n = ls.join('\n'); if (o === n) return msg('Ingen endringer'); c.operation(() => { c.replaceRange(n, Pos(0, 0), Pos(c.lineCount())); c.setCursor(q); c.scrollTo(s.left, s.top); }); if (t) msg(t); };
const selR = () => cm().somethingSelected() ? [cm().getCursor('from').line, cm().getCursor('to').ch ? cm().getCursor('to').line : Math.max(cm().getCursor('from').line, cm().getCursor('to').line - 1)] : null;
const part = f => { const L = linesOf(cur()), s = selR(); if (!s) return apply(f(L)); apply([...L.slice(0, s[0]), ...f(L.slice(s[0], s[1] + 1)), ...L.slice(s[1] + 1)]); };
function toggleSkip() { const s = selR() || [cm().getCursor().line, cm().getCursor().line]; cm().operation(() => { const all = linesOf(cur()).slice(s[0], s[1] + 1).every(t => /^\s*\//.test(t) || !t.trim()); for (let l = s[0]; l <= s[1]; l++) { const t = cm().getLine(l); if (all) { const m = /^\s*\//.exec(t); if (m) cm().replaceRange('', Pos(l, m[0].length - 1), Pos(l, m[0].length)); } else if (t.trim() && !/^\s*[\/%]/.test(t)) cm().replaceRange('/', Pos(l, 0)); } }); }
function toggleCm() { const s = selR() || [cm().getCursor().line, cm().getCursor().line]; cm().operation(() => { for (let l = s[0]; l <= s[1]; l++) { const t = cm().getLine(l), m = /^\((.*)\)\s*$/.exec(t); if (!t.trim() || /^\s*%/.test(t)) continue; cm().replaceRange(m && !/[()]/.test(m[1]) ? m[1].replace(/</g, '(').replace(/>/g, ')') : '(' + t.replace(/\(/g, '<').replace(/\)/g, '>') + ')', Pos(l, 0), Pos(l)); } }); }
async function renum() { const r = await form('Omnummerer N-blokker', [['mode', 'Hvilke linjer', 'select', 'alle', [['alle', 'Alle linjer'], ['fins', 'Bare linjer som har N'], ['verktoy', 'Bare verktøyskifter']]], ['a', 'Start', 'num', 10], ['s', 'Steg', 'num', 10]], 'Omnummerer', 'GOTO, M99 P og P/Q i G70–G73 oppdateres. Beregnede hopp (GOTO#1) må du kontrollere selv.'); if (!r) return; const x = NC.ops.renumber(linesOf(cur()), Math.max(1, Math.round(num(r.a) || 10)), Math.max(1, Math.round(num(r.s) || 10)), r.mode), dyn = linesOf(cur()).some(t => { const b = NC.parse(t); return b.goto && b.goto.v == null; }); apply(x.lines, `Omnummerert, ${x.hop} henvisninger oppdatert` + (dyn ? '. Programmet har beregnede hopp: kontroller dem.' : '')); }
async function valch() { const s = selR(), r = await form('Endre verdier', [['L', 'Adresse', 'select', 'Z', [...'XYZFSUVWABCIJKRQHDT'].map(a => [a, a + ' – ' + (LANG.ADR[a] || '')])], ['op', 'Operasjon', 'select', '+', [['+', 'Legg til'], ['*', 'Gang med'], ['=', 'Sett til']]], ['v', 'Verdi', 'num', '0'], ['rng', 'Område', 'select', s ? 'sel' : 'all', [['all', 'Hele programmet'], ...(s ? [['sel', `Merkede linjer (${s[0] + 1}–${s[1] + 1})`]] : [])]]], 'Endre', 'Linjer med variabler, G28, G53, G65, G10 og lignende røres ikke. «Legg til» hopper også over G91.'); if (!r) return; const v = num(r.v); if (v == null) return msg('Verdien må være et tall'); const [a, b] = r.rng === 'sel' ? s : [0, 1e9], x = NC.ops.values(linesOf(cur()), r.L, r.op, v, O.calc, a, b); apply(x.lines, `${x.n} verdier endret, ${x.skip} linjer hoppet over`); }
async function chooseProg() { const ps = ana.ix.progs; const r = await form('Startprogram for simulering', [['p', 'Start i', 'select', cur().prog ?? ps[0]?.start, ps.map(p => [p.start, NC.progName(p, ana.ix) + ' ' + esc(p.title)])]], 'Velg'); if (r) { cur().prog = +r.p; refresh(); } }
function keys() { ask('Hurtigtaster', '<div class="f">' + [['Ctrl+O / Ctrl+S', 'Åpne / lagre'], ['Ctrl+F', 'Åpne eller lukk søk'], ['F3 / Shift+F3', 'Neste / forrige treff'], ['Ctrl+G', 'Gå til linje, N, T, O eller tekst'], ['Alt+↓ / Alt+↑', 'Neste / forrige verktøyskifte'], ['Ctrl+klikk eller F12', 'Gå til GOTO-mål, makro eller der variabelen settes'], ['Alt+←', 'Tilbake'], ['Ctrl+mellomrom', 'Forslag'], ['Ctrl+\\', 'Delt vindu'], ['F7 / Shift+F7', 'Neste / forrige forskjell'], ['F5', 'Spill av / pause'], ['F10 / Shift+F10', 'Én blokk fram / tilbake'], ['F9', 'Syklusveiviser: fyll ut eller endre syklusen ved markøren'], ['Ctrl+/', 'Blokkhopp av/på'], ['Klikk på linjenummer', 'Stoppunkt for avspilling'], ['Plott', 'Dra for å flytte eller rotere (3D), hjul for zoom, klikk på en bane for å gå til linjen']].map(([a, b]) => `<b>${esc(a)}</b><span>${esc(b)}</span>`).join('') + '</div>', [['ok', 'Lukk']]); }
const MENU = [['Syklusveiviser …', () => cycleDlg(), 'F9'], 0, ['Omnummerer N …', renum], ['Fjern N-numre', () => { const x = linesOf(cur()), j = x.some(t => { const b = NC.parse(t); return b.goto || b.G.some(g => g >= 70 && g <= 73); }); if (j) return msg('Programmet bruker N-numre i GOTO eller G70–G73. Bruk Omnummerer i stedet.', 8000); apply(NC.ops.unnumber(x)); }], ['Endre verdier …', valch], 0, ['Sett inn mellomrom', () => part(NC.ops.spaces)], ['Fjern mellomrom', () => part(NC.ops.nospaces)], ['Store bokstaver', () => part(NC.ops.upper)], ['Fjern kommentarer', () => part(NC.ops.nocomments)], ['Fjern tomme linjer', () => part(NC.ops.noblank)], 0, ['Blokkhopp / av/på', toggleSkip, 'Ctrl+/'], ['Kommenter av/på', toggleCm], 0, ['Startprogram for simulering …', chooseProg], ['Kontroller ventekoder mellom kanaler', waitCheck], ['Åpne eksemplene', () => { openMany(SAMPLES.map(s => ({ ...s, fresh: 1 }))); pick(act, docs[docs.length - 2]); }], ['Hurtigtaster', keys]];
$('bEdit').onclick = e => { const m = $('menu'); if (!m.hidden) return m.hidden = true; m.innerHTML = MENU.map((x, i) => x ? `<button role="menuitem" data-i="${i}">${x[0]}${x[2] ? `<small>${x[2]}</small>` : ''}</button>` : '<hr>').join(''); m.hidden = false; const r = e.currentTarget.getBoundingClientRect(); m.style.top = r.bottom + 4 + 'px'; m.style.left = Math.max(6, Math.min(r.left, innerWidth - m.offsetWidth - 8)) + 'px'; e.stopPropagation(); };
$('menu').onclick = e => { const b = e.target.closest('[data-i]'); if (b) { $('menu').hidden = true; MENU[b.dataset.i][1](); } }; document.addEventListener('click', e => { if (!$('menu').contains(e.target)) $('menu').hidden = true; });

/* ---------- Syklusveiviser ---------- */
function cycleDlg(g) {
  const C = CYCLES.list, L = linesOf(cur()), ln = cm().getCursor().line, hit = !g && CYCLES.at(L, ln); let c = hit ? hit.c : C.find(x => x.g === g) || C[0], vals = hit ? CYCLES.read(hit.c, L.slice(hit.s, hit.s + hit.n)) : {};
  const d = $('dlg'), grp = [...new Set(C.map(x => x.grp))];
  d.innerHTML = `<form method="dialog" class="cyd"><h2 id="cyh"></h2>${cur().ctl !== 'maz' ? '<p class="ds">Syklusene følger Mazak Integrex (SmoothAi). Kontroller formatet for denne maskinen.</p>' : ''}<select id="cys" class="full" aria-label="Syklus">${grp.map(gr => `<optgroup label="${esc(gr)}">${C.map((x, i) => x.grp === gr ? `<option value="${i}">${esc(x.g + '  ' + x.name)}</option>` : '').join('')}</optgroup>`).join('')}</select><p class="ds" id="cyd"></p><div class="cyf" id="cyf"></div><pre id="cyp" aria-live="polite"></pre><div class="er" id="cye"></div><div class="b"><button type="button" id="cyx">Avbryt</button><button value="ok" class="pri" id="cyok"></button></div></form>`;
  const field = (f, li) => { const o = f[5] || {}; if (o.fix) return ''; const id = 'cy_' + li + f[0], v = vals[li + f[0]] ?? f[4];
    const inp = o.s ? `<select id="${id}">${o.s.map(([a, t]) => `<option value="${esc(a)}"${String(a) === String(v) ? ' selected' : ''}>${esc(t)}</option>`).join('')}</select>` : `<input id="${id}" type="text" ${o.t ? '' : 'inputmode="decimal"'} autocomplete="off" value="${esc(v)}" placeholder="${o.r ? 'påkrevd' : 'tomt'}">`;
    return `<label for="${id}"><b class="${o.r ? 'rq' : ''}">${esc(f[2])}${f[1] && !o.n ? `<i>${esc(f[1])}</i>` : ''}</b>${f[3] ? `<small>${esc(f[3])}</small>` : ''}</label>${inp}`; };
  const show = () => { $('cyh').textContent = (hit && hit.c === c ? 'Endre ' : '') + c.g + ' ' + c.name; $('cyok').textContent = hit && hit.c === c ? 'Oppdater' : 'Sett inn'; $('cys').value = C.indexOf(c); $('cyd').textContent = c.desc;
    $('cyf').innerHTML = c.lines.map((l, li) => (c.lines.length > 1 ? `<h3>Linje ${li + 1}</h3>` : '') + l.map(f => field(f, li)).join('')).join('') || '<p class="ds">Ingen verdier å fylle inn.</p>'; prev(); };
  const get = () => { const v = {}; c.lines.forEach((l, li) => l.forEach(f => { const e = $('cy_' + li + f[0]); if (e) v[li + f[0]] = e.value; })); return v; };
  const prev = () => { const r = CYCLES.build(c, get()); $('cyp').textContent = r.code; $('cye').textContent = r.err.length ? 'Mangler: ' + r.err.join(', ') : ''; return r; };
  $('cys').onchange = e => { c = C[+e.target.value]; vals = {}; show(); }; $('cyf').oninput = prev; $('cyf').onchange = prev; $('cyx').onclick = () => d.close();
  d.querySelector('form').onsubmit = e => { e.preventDefault(); const r = prev(); if (r.err.length) { $('cye').textContent = 'Fyll inn: ' + r.err.join(', '); return; } d.close();
    const cmx = cm(); if (hit && hit.c === c) { const n = c.lines.length, t = r.code.split('\n').slice(0, n).join('\n'); cmx.replaceRange(t, Pos(hit.s, 0), Pos(hit.s + n - 1)); msg(c.g + ' er oppdatert'); }
    else { const l = cmx.getCursor().line, e0 = !cmx.getLine(l).trim(); cmx.replaceRange(e0 ? r.code : '\n' + r.code, e0 ? Pos(l, 0) : Pos(l)); msg(c.g + ' er satt inn'); }
    if (isMob()) body.dataset.m = 'code'; cmx.focus(); };
  d.onclose = null; show(); d.showModal(); const f = d.querySelector('#cyf input, #cyf select'); (f || $('cys')).focus();
}
/* ---------- Verktøylinje, layout, taster ---------- */
function toggleSide(v) { O.side = v; saveO(); $('side').hidden = !v && !isMob(); document.querySelector('.spl[data-v="--sw"]').hidden = !v; $('bSide').setAttribute('aria-pressed', v); fix(); }
function togglePlot(v) { O.plot = v; if (!cmp) saveO(); $('plot').hidden = !v && !isMob(); $('spl2').hidden = !v; $('bPlot').setAttribute('aria-pressed', v); fix(); }
let nyN = 1; const ny = () => { const d = addDoc({ name: `ny${nyN++}.nc`, text: `%\nO0001 (NYTT PROGRAM)\nG21 G90 G17 G40 G49 G80\n\nM30\n%\n`, fresh: 1 }); pick(act, d); cm().setCursor(3, 0); cm().focus(); };
const on = { bNew: ny, bOpen: open, bSave: () => save(), bSaveAs: () => save(cur(), true), bUndo: () => cm().undo(), bRedo: () => cm().redo(), bFind: fOpen, bGoto: palette, bSide: () => toggleSide(!O.side), bSplit: () => split(!O.split), bCmp: () => cmp ? endCmp() : startCmp(), bPlot: () => togglePlot(!O.plot), bSet: settings }; for (const k in on) $(k).onclick = on[k];
$('stType').onchange = e => { const d = cur(); setCtl(d, e.target.value); d.auto = false; session(); refresh(); }; $('stEol').onchange = e => { cur().eol = e.target.value; cur().gen = -1; tabs(); session(); };
document.querySelectorAll('.spl').forEach(s => s.addEventListener('pointerdown', e => { e.preventDefault(); s.setPointerCapture(e.pointerId); const col = innerWidth <= 1180 && s.id === 'spl2', k = col ? '--ph' : s.dataset.v, t = s.id === 'spl2' ? $('plot') : $('side'), r = t.getBoundingClientRect(), st = col ? r.height : r.width, o = col ? e.clientY : e.clientX, W = $('work').getBoundingClientRect(); s.onpointermove = m => { const d = ((col ? m.clientY : m.clientX) - o) * s.dataset.dir, v = Math.max(180, Math.min(st + d, (s.id === 'spl2' ? (col ? W.height : W.width) : innerWidth * .6) - 180)); document.documentElement.style.setProperty(k, v + 'px'); }; s.onpointerup = () => { s.onpointermove = s.onpointerup = null; fix(); }; }));
$('mob').onclick = e => { if (e.target.dataset.m) { body.dataset.m = e.target.dataset.m; fix(); } };
addEventListener('resize', () => { toggleSide(O.side); togglePlot(O.plot); });
document.addEventListener('keydown', e => {
  if ($('dlg').open) return; if (e.key === 'Escape' && !$('menu').hidden) { $('menu').hidden = true; return; } const c = e.ctrlKey || e.metaKey, k = e.key.toLowerCase(), h = c ? { o: open, s: () => save(cur(), e.shiftKey), f: () => $('find').hidden ? fOpen() : fClose(), h: fOpen, g: palette, n: ny, '\\': () => split(!O.split) }[k] : { f3: () => fGo(e.shiftKey ? -1 : 1), f5: play, f7: () => cmp && goDiff(cmp.i + (e.shiftKey ? -1 : 1)), f10: () => step(e.shiftKey ? -1 : 1), f9: () => cycleDlg() }[k]; if (h && !e.altKey) { e.preventDefault(); e.stopPropagation(); h(); }
}, true);
addEventListener('dragover', e => { if ([...e.dataTransfer.types].includes('Files')) { e.preventDefault(); body.classList.add('drop'); } }); addEventListener('dragleave', e => { if (!e.relatedTarget) body.classList.remove('drop'); }); addEventListener('drop', e => { if (!e.dataTransfer.files.length) return; e.preventDefault(); e.stopPropagation(); body.classList.remove('drop'); if (desk && desk.dropped) desk.dropped([...e.dataTransfer.files]).then(r => openMany(r)); else readFiles([...e.dataTransfer.files]); }, true);
if (desk) { desk.onOpen(openMany); desk.onSaveAll(async () => { for (const d of docs) if (dirty(d) && !await save(d)) return desk.closeNow(false); desk.closeNow(true); }); }

/* ---------- Oppstart ---------- */
const ses = load('nc.ses', null); if (ses && ses.docs && ses.docs.length) ses.docs.forEach(addDoc); else SAMPLES.forEach(s => addDoc({ ...s, fresh: 1 }));
const ok = i => docs[ses && ses.p ? ses.p[i] : i]; show(panes[0], ok(0) || docs[0]); if (O.split) show(panes[1], ok(1) || docs[1] || docs[0]); act = ses && O.split && ses.act === 1 ? 1 : 0;
font(); toggleSide(O.side); togglePlot(O.plot); split(O.split); document.querySelectorAll('#side nav button').forEach(b => b.setAttribute('aria-selected', b.dataset.t === O.tab)); refresh(); document.fonts && document.fonts.ready.then(() => { fix(); plot.refresh(); }); desk && desk.ready();
window.__nc = { get sim() { return sim; }, docs, cm, panes, get cmp() { return cmp; } };
})();
