/* NC-motor: parser, Macro B-tolk og baneberegning. Ingen DOM – kan også kjøres i Node. */
(function (root) {
'use strict';
const R2D = 180 / Math.PI, D2R = Math.PI / 180;
const FUNCS = ['SIN','COS','TAN','ASIN','ACOS','ATAN','SQRT','SQR','ABS','BIN','BCD','ROUND','RND','FIX','FUP','LN','EXP','POW','ADP','PRM'];
const CMP = ['EQ','NE','GT','GE','LT','LE'];
const ARG = {A:1,B:2,C:3,I:4,J:5,K:6,D:7,E:8,F:9,H:11,M:13,Q:17,R:18,S:19,T:20,U:21,V:22,W:23,X:24,Y:25,Z:26};
const ARGN = {}; for (const k in ARG) ARGN[ARG[k]] = k;
class NCError extends Error {}
const fail = t => { throw new NCError(t); };
const fmt = (v, d = 4) => v == null ? 'tom' : typeof v !== 'number' ? String(v) : !isFinite(v) ? String(v) : String(+v.toFixed(d)).replace('-0', '-0').replace(/^-0$/, '0');

/* ---------- Parser ---------- */
// Fjerner kommentarer (beholder kolonner) og returnerer ren kode + kommentarliste
// Slutten på kommentaren som starter i i (kommentar i kommentar er lov). Uten balanse gjelder første )
function cmEnd(t, i) { let d = 0; for (let k = i; k < t.length; k++) { if (t[k] === '(') d++; else if (t[k] === ')' && !--d) return k; } return t.indexOf(')', i); }
function strip(text) {
  let out = '', cm = [], i = 0, bad = null;
  while (i < text.length) {
    const c = text[i];
    if (c === '(') {
      const e = cmEnd(text, i);
      if (e < 0) { bad = { s: i, e: text.length, msg: 'Kommentaren mangler avsluttende )' }; cm.push({ s: i, e: text.length, t: text.slice(i + 1) }); out += ' '.repeat(text.length - i); break; }
      cm.push({ s: i, e: e + 1, t: text.slice(i + 1, e) }); out += ' '.repeat(e + 1 - i); i = e + 1; continue;
    }
    if (c === ';') { if (text.slice(i + 1).trim()) cm.push({ s: i, e: text.length, t: text.slice(i + 1) }); out += ' '.repeat(text.length - i); break; }
    if (c === ')') bad = bad || { s: i, e: i + 1, msg: 'Uventet ) uten (' };
    out += c; i++;
  }
  return { code: out, cm, bad };
}

class P {
  constructor(code) {
    this.s = ''; this.m = [];
    for (let i = 0; i < code.length; i++) if (!/[\s%]/.test(code[i])) { this.s += code[i].toUpperCase(); this.m.push(i); }
    this.m.push(code.length); this.i = 0; this.refs = []; this.ind = false;
  }
  at(i = this.i) { return this.m[Math.min(i, this.m.length - 1)]; }
  eat(t) { if (this.s.startsWith(t, this.i)) { this.i += t.length; return true; } return false; }
  need(t) { if (!this.eat(t)) fail(`Forventet «${t}»` + (this.i < this.s.length ? `, fant «${this.s[this.i]}»` : ' før linjeslutt')); }
  num() { const m = /^(\d+\.?\d*|\.\d+)/.exec(this.s.slice(this.i, this.i + 40)); if (!m) return null; this.i += m[0].length; return m[0]; }
  // Etter '#': returnerer funksjon som gir variabelnummer/navn
  ref(write) {
    const s0 = this.i - 1, c = this.s[this.i];
    let m = /^(?:<([^>]+)>|\[([A-Z_][A-Z0-9_]*)\]|(_[A-Z0-9_]+))/.exec(this.s.slice(this.i, this.i + 60));
    if (m && !(m[2] && FUNCS.includes(m[2]))) { this.i += m[0].length; const n = (m[1] || m[2] || m[3]); this.refs.push({ n, s: this.at(s0), e: this.at(this.i - 1) + 1, w: !!write }); return () => n; }
    if (c === '#') { this.i++; this.ind = true; const r = this.ref(false); return x => Math.round(x.get(r(x)) || 0); }
    if (c === '[') { this.ind = true; this.i++; const e = this.expr(); this.need(']'); return x => Math.round(e(x) || 0); }
    m = /^\d+/.exec(this.s.slice(this.i, this.i + 12)); if (!m) fail('Mangler variabelnummer etter #');
    this.i += m[0].length; const n = +m[0];
    this.refs.push({ n, s: this.at(s0), e: this.at(this.i - 1) + 1, w: !!write });
    return () => n;
  }
  prim() {
    if (this.eat('-')) { const a = this.prim(); return x => -(a(x) || 0); }
    if (this.eat('+')) return this.prim();
    if (this.eat('[')) { const e = this.expr(); this.need(']'); return e; }
    if (this.eat('#')) { const r = this.ref(); return x => x.get(r(x)); }
    const n = this.num(); if (n !== null) { const v = parseFloat(n); return () => v; }
    for (const f of FUNCS) if (this.s.startsWith(f + '[', this.i)) {
      this.i += f.length + 1; const a = this.expr(); let b = null;
      if (this.eat(',')) b = this.expr();
      this.need(']');
      if (f === 'ATAN' && !b && this.s.startsWith('/[', this.i)) { this.i += 2; b = this.expr(); this.need(']'); }
      if (f === 'POW' && !b) fail('POW trenger to verdier: POW[a,b]');
      return func(f, a, b);
    }
    const w = /^[A-Z]{2,}/.exec(this.s.slice(this.i));
    fail(w ? `Ukjent funksjon «${w[0]}»` : this.i < this.s.length ? `Uventet tegn «${this.s[this.i]}» i uttrykk` : 'Uttrykket er ikke fullført');
  }
  bin(next, ops) {
    let a = next.call(this);
    for (;;) {
      const o = ops.find(o => this.s.startsWith(o, this.i)); if (!o) return a;
      this.i += o.length; const l = a, r = next.call(this); a = oper(o, l, r);
    }
  }
  mul() { return this.bin(this.prim, ['*', '/', 'AND', 'MOD']); }
  add() { return this.bin(this.mul, ['+', '-', 'OR', 'XOR']); }
  expr() { return this.bin(this.add, CMP); }
  val() { // verdi etter adresse
    let sg = 1; while (this.s[this.i] === '-' || this.s[this.i] === '+') { if (this.s[this.i] === '-') sg = -sg; this.i++; }
    if (this.eat('#')) { const r = this.ref(); return { f: x => { const v = x.get(r(x)); return v == null ? null : sg * v; }, dec: true, dyn: true }; }
    if (this.eat('[')) { const e = this.expr(); this.need(']'); return { f: x => { const v = e(x); return v == null ? null : sg * v; }, dec: true, dyn: true }; }
    const n = this.num(); if (n === null) return null;
    const v = sg * parseFloat(n); return { f: null, v, dec: n.includes('.') };
  }
}
const N0 = v => v == null ? 0 : v;
function oper(o, a, b) {
  const q = f => x => f(N0(a(x)), N0(b(x)));
  switch (o) {
    case '*': return q((a, b) => a * b);
    case '/': return q((a, b) => b === 0 ? fail('Divisjon med null') : a / b);
    case '+': return q((a, b) => a + b);
    case '-': return q((a, b) => a - b);
    case 'MOD': return q((a, b) => b === 0 ? fail('MOD med null') : a % b);
    case 'AND': return q((a, b) => a & b);
    case 'OR': return q((a, b) => a | b);
    case 'XOR': return q((a, b) => a ^ b);
  }
  const near = (a, b) => Math.abs(a - b) <= 1e-9 * Math.max(1, Math.abs(a), Math.abs(b));
  if (o === 'EQ' || o === 'NE') return x => { // #0 (tom) er ikke lik 0
    const l = a(x), r = b(x), e = l == null || r == null ? l == null && r == null : near(l, r);
    return (o === 'EQ') === e ? 1 : 0;
  };
  return q(o === 'GT' ? (a, b) => +(a > b && !near(a, b)) : o === 'GE' ? (a, b) => +(a >= b || near(a, b)) : o === 'LT' ? (a, b) => +(a < b && !near(a, b)) : (a, b) => +(a <= b || near(a, b)));
}
function func(f, a, b) {
  const u = g => x => { const v = g(N0(a(x)), x); return Math.abs(v) < 1e-14 ? 0 : v; };
  switch (f) {
    case 'SIN': return u(v => Math.sin(v * D2R));
    case 'COS': return u(v => Math.cos(v * D2R));
    case 'TAN': return u(v => Math.abs(Math.cos(v * D2R)) < 1e-12 ? fail('TAN er udefinert ved ' + fmt(v) + '°') : Math.tan(v * D2R));
    case 'ASIN': return u(v => Math.abs(v) > 1 + 1e-9 ? fail('ASIN utenfor −1…1') : Math.asin(Math.max(-1, Math.min(1, v))) * R2D);
    case 'ACOS': return u(v => Math.abs(v) > 1 + 1e-9 ? fail('ACOS utenfor −1…1') : Math.acos(Math.max(-1, Math.min(1, v))) * R2D);
    case 'ATAN': return b ? u((v, x) => { const r = Math.atan2(v, N0(b(x))) * R2D; return r < 0 ? r + 360 : r; }) : u(v => Math.atan(v) * R2D);
    case 'SQRT': case 'SQR': return u(v => v < -1e-9 ? fail('SQRT av negativt tall') : Math.sqrt(Math.max(0, v)));
    case 'ABS': return u(Math.abs);
    case 'ROUND': case 'RND': return u(v => Math.sign(v) * Math.round(Math.abs(v)));
    case 'FIX': return u(v => Math.trunc(+v.toFixed(9)));
    case 'FUP': return u(v => { v = +v.toFixed(9); return Math.sign(v) * Math.ceil(Math.abs(v)); });
    case 'LN': return u(v => v <= 0 ? fail('LN av tall ≤ 0') : Math.log(v));
    case 'EXP': return u(Math.exp);
    case 'POW': return u((v, x) => Math.pow(v, N0(b(x))));
    case 'BIN': return u(v => parseInt(String(Math.trunc(v)), 16) && bcd2bin(Math.trunc(v)));
    case 'BCD': return u(v => bin2bcd(Math.trunc(v)));
    case 'PRM': return u((v, x) => { x.warn && x.warn('PRM leser maskinparametere – simulatoren bruker 0'); return 0; });
  }
  return u(v => v);
}
const bcd2bin = v => { let r = 0, p = 1; while (v > 0) { r += (v & 15) * p; p *= 10; v >>= 4; } return r; };
const bin2bcd = v => { let r = 0, s = 0; while (v > 0) { r |= (v % 10) << s; s += 4; v = Math.floor(v / 10); } return r; };

const cache = new Map(), NONE = Object.freeze([]);
function parse(text) {
  let b = cache.get(text);
  if (!b) { b = parse0(text); if (cache.size > 400000) cache.clear(); cache.set(text, b); }
  return b;
}
function parse0(text) {
  const st = strip(text), p = new P(st.code), b = { cm: st.cm, words: [], asg: [], refs: p.refs, err: st.bad, skip: false, n: null, o: null, empty: !p.s };
  const run = i => (/^[A-Z]+/i.exec(st.code.slice(p.at(i))) || [''])[0].toUpperCase(); // sammenhengende bokstaver i originalteksten
  const errs = b.errs = []; if (st.bad) errs.push(st.bad);
  const note = e => { if (!(e instanceof NCError)) throw e; const a = b.errAt != null ? b.errAt : Math.min(p.at(), Math.max(0, st.code.trimEnd().length - 1)); b.errAt = null; errs.push({ s: a, e: a + 1, msg: e.message }); b.bad = true; };
  const stmt = stopElse => {
    while (p.i < p.s.length && !(stopElse && p.s.startsWith('ELSE', p.i))) {
      const s0 = p.i; try { if (one(s0) === false) break; }
      catch (e) { note(e); p.i = Math.max(p.i, s0 + 1); const w = run(s0); if (w.length > 1 && /^Ukjent ord/.test(errs[errs.length - 1].msg)) p.i = Math.max(p.i, s0 + w.length); while (p.i < p.s.length && !/[A-Z#]/.test(p.s[p.i])) p.i++; }
    }
  };
  const one = s0 => {
      if (p.eat('#')) {
        const r = p.ref(true);
        if (!p.eat('=')) fail('Forventet = etter variabelen');
        const e = p.expr(); b.asg.push({ r, e }); p.eat(',');
        return;
      }
      if (p.eat('GOTO')) { const v = p.val(); if (!v) fail('GOTO mangler N-nummer'); b.goto = v; b.gotoAt = [p.at(s0), p.at(p.i - 1) + 1]; return; }
      const io = /^(DPRNT|BPRNT)\[/.exec(p.s.slice(p.i));
      if (io) { const a = p.at(), z = st.code.lastIndexOf(']'); if (z < a) fail(io[1] + ' mangler ]'); b.out = text.slice(a + io[1].length, z + 1).replace(/^\s*\[/, '').replace(/\]$/, ''); 
        const q = new P(st.code.slice(a)); for (let m, re = /#(\d+)/g; (m = re.exec(st.code.slice(a)));) b.refs.push({ n: +m[1], s: a + m.index, e: a + m.index + m[0].length, w: false });
        p.i = p.s.length; return; }
      if (p.eat('POPEN') || p.eat('PCLOS')) { b.io = 1; return; }
      const sv = /^SETVN(\d+)\[([^\]]*)\]/.exec(p.s.slice(p.i));
      if (sv) { p.i += sv[0].length; b.setvn = { n: +sv[1], names: sv[2].split(',') }; return; }
      let c = p.s[p.i], L = c, comma = false;
      if (c === ',' ) { p.i++; comma = true; L = c = p.s[p.i]; }
      if (c === '/') { p.i++; return; }
      if (!/[A-Z]/.test(c || '')) { b.errAt = p.at(); fail(c === ']' ? 'Uventet ] uten [' : c === '=' ? 'Uventet = (bruk #nr=verdi)' : `Uventet tegn «${c || ','}»`); }
      p.i++;
      let v = p.val();
      if (!v && !comma && 'GXYZUVWABC'.includes(L) && /^([A-Z#]|$)/.test(p.s.slice(p.i)) && run(s0).length < 4 && !/^[A-Z]*\[/.test(p.s.slice(s0))) v = { f: null, v: 0, dec: true };
      if (!v) { const w = run(s0); b.errAt = p.at(s0); fail(w.length > 1 ? `Ukjent ord «${w}»` : `Adressen ${L} mangler verdi`); }
      b.words.push({ L: comma ? ',' + L : L, f: v.f, v: v.v, dec: v.dec, dyn: !!v.dyn, s: p.at(s0), e: p.at(p.i - 1) + 1 });
  };
  try {
    const sk = () => { if (p.s[p.i] === '/') { p.i++; const d = /^[1-9](?=[A-Z#/]|$)/.exec(p.s.slice(p.i)); if (d) p.i++; b.skip = true; } };
    sk();
    let m = /^(?:O|:)(\d+)/.exec(p.s.slice(p.i)) || /^O?<([^>]+)>/.exec(p.s.slice(p.i));
    if (m) { p.i += m[0].length; b.o = /^\d+$/.test(m[1]) ? +m[1] : m[1]; b.oAt = [p.at(p.i - m[0].length), p.at(p.i - 1) + 1]; }
    m = /^N(\d+)/.exec(p.s.slice(p.i)); if (m) { b.n = +m[1]; b.nAt = [p.at(), p.at(p.i + m[0].length - 1) + 1]; p.i += m[0].length; }
    sk();
    if (p.eat('IF')) {
      p.need('['); const c = p.expr(); p.need(']'); b.if = c;
      if (p.eat('THEN')) { b.then = true; if (p.i >= p.s.length) b.ifb = true; else { stmt(true); if (p.eat('ELSE')) { const k = { asg: b.asg, goto: b.goto, words: b.words }; b.asg = []; b.words = []; b.goto = undefined; stmt(); b.alt = { asg: b.asg, goto: b.goto, words: b.words }; b.asg = k.asg; b.goto = k.goto; b.words = k.words; } } if (b.ifb) ; else if (!b.asg.length && !b.words.length && !b.goto) fail('THEN mangler en setning'); }
      else if (p.s.startsWith('GOTO', p.i)) stmt(); else fail('IF [..] må følges av GOTO eller THEN');
    } else if (p.s.startsWith('ELSE', p.i)) { p.i += 4; b.else = true; if (p.i < p.s.length) { b.elseIn = true; stmt(); } }
    else if (p.s.startsWith('ENDIF', p.i)) { p.i += 5; b.endif = true; }
    else if (p.eat('WHILE')) {
      p.need('['); b.while = p.expr(); p.need(']'); p.need('DO'); const n = p.num(); if (!n) fail('DO mangler nummer'); b.do = +n;
      if (p.i < p.s.length) fail('Uventet kode etter DO');
    } else if (p.eat('DO')) { const n = p.num(); if (!n) fail('DO mangler nummer'); b.do = +n; b.while = () => 1; }
    else if (/^END\d/.test(p.s.slice(p.i))) { p.i += 3; b.end = +p.num(); }
    else stmt();
  } catch (e) { note(e); }
  b.err = errs[0] || null;
  for (const k of ['cm', 'words', 'asg', 'errs']) if (!b[k].length) b[k] = NONE; if (!p.refs.length) b.refs = NONE; // tomme lister deles, sparer minne på store program
  b.ind = p.ind; b.G = b.words.filter(w => w.L === 'G' && w.v != null).map(w => Math.round(w.v * 10) / 10); b.M = b.words.filter(w => w.L === 'M' && w.v != null).map(w => w.v); if (!b.G.length) b.G = NONE; if (!b.M.length) b.M = NONE;
  return b;
}

/* ---------- Program-indeks ---------- */
const ixc = new WeakMap(); // indeks per linjeliste og maskin, så uendrede program ikke indekseres på nytt
function index(doc) { const k = ctlOf(doc), c = ixc.get(doc.lines); if (c && c[k]) return { ...c[k], doc }; const x = index0(doc); ixc.set(doc.lines, { ...(c || {}), [k]: x }); return x; }
function index0(doc) {
  const bl = doc.lines.map(parse), progs = []; let cur = null;
  for (let i = 0; i < bl.length; i++) {
    const b = bl[i];
    if (b.o != null) { if (cur) cur.end = i; cur = { o: b.o, start: i, end: bl.length, labels: new Map(), par: new Set(), loops: new Map(), title: (b.cm[0] || { t: '' }).t.trim() }; progs.push(cur); }
    else if (!cur && !b.empty) { const m = /O?(\d{1,8})(?:\.\w+)?$/i.exec(doc.name || ''); cur = { o: null, fo: m ? +m[1] : null, start: i, end: bl.length, labels: new Map(), par: new Set(), loops: new Map(), title: '' }; progs.push(cur); }
  }
  const probs = [], maz = isMaz(doc.ctl), dmax = maz ? 127 : 3; let par = false, inl = -9;
  for (const pr of progs) {
    const st = [], fs = [];
    for (let i = pr.start; i < pr.end; i++) {
      const b = bl[i];
      if (b.G.includes(11)) par = false; if (par) { b.empty || pr.par.add(i); continue; } if (b.G.includes(10) && b.words.some(w => w.L === 'L' && w.v >= 50)) par = true;
      if (b.n != null) { if (!pr.labels.has(b.n)) pr.labels.set(b.n, []); pr.labels.get(b.n).push(i); }
      if (b.do != null) { if (b.do < 1 || b.do > dmax) probs.push({ line: i, sev: 'feil', msg: `DO${b.do}: bare DO1–DO${dmax} er lov` }); if (st.some(s => s.d === b.do)) probs.push({ line: i, sev: 'feil', msg: `DO${b.do} er nøstet i en annen DO${b.do}` }); st.push({ d: b.do, i }); }
      if (b.then && !b.ifb) inl = i; else if (inl >= 0 && (b.elseIn || b.endif)) { if (b.elseIn) pr.loops.set(i, inl); else inl = -9; continue; } else if (!b.empty) inl = -9;
      if (b.ifb) { fs.push({ i }); if (!maz) probs.push({ line: i, sev: 'feil', msg: 'THEN mangler en setning (IF/ELSE/ENDIF finnes bare på Mazak)' }); }
      if (b.else || b.endif) { const t = fs[fs.length - 1]; if (!t) probs.push({ line: i, sev: 'feil', msg: (b.else ? 'ELSE' : 'ENDIF') + ' uten IF' }); else if (b.else) { t.e = i; pr.loops.set(t.i, i); } else { fs.pop(); if (t.e == null) pr.loops.set(t.i, i); else pr.loops.set(t.e, i); } }
      if (b.end != null) { const t = st.pop(); if (!t || t.d !== b.end) { probs.push({ line: i, sev: 'feil', msg: `END${b.end} passer ikke med ${t ? 'DO' + t.d + ' på linje ' + (t.i + 1) : 'noen DO'}` }); } else { pr.loops.set(i, t.i); pr.loops.set(t.i, i); } }
    }
    for (const t of fs) probs.push({ line: t.i, sev: 'feil', msg: 'IF … THEN mangler ENDIF' });
    for (const t of st) probs.push({ line: t.i, sev: 'feil', msg: `DO${t.d} mangler END${t.d}` });
  }
  return { doc, bl, progs, probs };
}
const progOf = (ix, line) => ix.progs.find(p => line >= p.start && line < p.end);
const progName = (p, ix) => p.o == null ? (ix.doc.name || 'hovedprogram') : typeof p.o === 'number' ? 'O' + String(p.o).padStart(4, '0') : '<' + p.o + '>';
function findProg(all, o, first) {
  for (const ix of [first, ...all.filter(a => a !== first)]) { const p = ix.progs.find(p => p.o === o) || ix.progs.find(p => p.o == null && p.fo === o); if (p) return { ix, p }; }
  return null;
}
/* Maskintyper: mill, lathe, maz (Integrex G90/G91), mazt (Integrex U/W), ntx */
/* Maskiner: maz = Mazak Integrex, ntx = DMG Mori NTX, fl = Fanuc dreiebenk C/Y, qt = Mazak QuickTurn C/Y/bakdokke */
const OLD = { mill: 'maz', mazt: 'maz', lathe: 'fl' }, isMaz = c => c === 'maz' || c === 'qt', isMT = c => c === 'maz' || c === 'ntx', ctlOf = d => d.ctl || (d.lathe ? 'fl' : 'maz'), norm = c => OLD[c] || c; // mill/lathe brukes bare av testene
function detect(lines, other) {
  let n = 0, z = 0, zt = 0, zm = 0, q = 0;
  for (const t of lines) {
    const b = parse(t);
    for (const g of b.G) { if (g === 361 || g === 362 || g === 68.1 || g === 69.1 || g === 83.5 || g === 83.6) n += 3; if (g >= 270 && g <= 294 || g === 109 || g === 10.9) { z += 2; zm++; } if (g === 53.5 || g === 52.5 || g === 122.1 || g === 123.1) { z += 2; zt += 2; } if (g === 90 || g === 91 || g === 94) zm++; if (g === 98 || g === 99) zt++; }
    for (const m of b.M) { if (m === 436 || m === 437 || m === 594) n += 3; if (m === 901 || m === 902 || m >= 950 && m <= 997) z += 2; if (m === 200 || m === 202 || m === 203 || m === 205) q++; }
    const T = b.words.filter(w => w.L === 'T'); if (b.M.includes(6) && T.length > 1) z += 2; if (T.some(w => w.dec && w.v % 1)) z++; if (b.words.some(w => w.L === 'U' || w.L === 'W') && !b.G.some(g => g >= 270)) zt++;
  }
  if (n) return 'ntx'; if (z > 1) return 'maz'; if (q) return 'qt';
  return other && other !== 'auto' ? OLD[other] || other : detectLathe(lines) ? 'fl' : 'maz';
}
function detectLathe(lines) {
  let m6 = 0, l = 0;
  for (const t of lines) { const b = parse(t); if (b.M.includes(6)) m6++; for (const g of b.G) if ([70, 71, 72, 96].includes(g)) l += 2; for (const w of b.words) if (w.L === 'T' && w.v >= 100 && w.v % 100 > 0) l++; if (b.words.some(w => w.L === 'Y') || b.G.includes(43)) l -= 2; }
  return l > 0 && !m6;
}

/* ---------- Tolk ---------- */
const rotC = (p, a) => { if (!a) return [p[0], p[1], p[2]]; const c = Math.cos(a * D2R), s = Math.sin(a * D2R); return [p[0] * c - p[1] * s, p[0] * s + p[1] * c, p[2]]; };
const mul3 = (a, b) => a.map(r => [0, 1, 2].map(j => r[0] * b[0][j] + r[1] * b[1][j] + r[2] * b[2][j]));
function axm(x, y, z, w) { const l = Math.hypot(x, y, z); if (!l) return axm(0, 0, 1, w); x /= l; y /= l; z /= l; const c = Math.cos(w * D2R), s = Math.sin(w * D2R), t = 1 - c; return [[t * x * x + c, t * x * y - s * z, t * x * z + s * y], [t * x * y + s * z, t * y * y + c, t * y * z - s * x], [t * x * z - s * y, t * y * z + s * x, t * z * z + c]]; }
const isWait = (m, c) => c === 'ntx' ? m >= 100 && m <= 197 : c === 'maz' ? m >= 950 && m <= 997 : false;
// Ventekoder per kanal: [{m, line}]
function waits(doc) { const out = { 1: [], 2: [] }, c = ctlOf(doc); let h = 1; doc.lines.forEach((t, line) => { const b = parse(t); if (c === 'maz') { if (b.G.includes(109)) { const l = b.words.find(w => w.L === 'L'); if (l && l.v) h = l.v; } if (b.words.length === 1 && b.words[0].L === 'P' && b.words[0].v) (out[h] || (out[h] = [])).push({ m: 'P' + b.words[0].v, line }); } for (const m of b.M) if (isWait(m, c)) (out[h] || (out[h] = [])).push({ m: 'M' + m, line }); }); return out; }
const DEF = { calc: true, skip: true, rapid: 20000, home: [0, 0, 200], maxBlocks: 1500000, maxSteps: 3000000, links: '', start: {} };
class Machine {
  constructor(docs, main, opt = {}) {
    this.opt = { ...DEF, ...opt }; this.all = docs.map(index); this.ix = this.all.find(a => a.doc.id === main) || this.all[0];
    this.ctl = ctlOf(this.ix.doc); this.maz = isMaz(this.ctl); this.itx = this.ctl === 'maz'; this.tail = new Map(); for (const m of String(this.opt.tail || '').matchAll(/M\s*(\d+)\s*=\s*(\w+)/gi)) this.tail.set(+m[1], /^(frem|fram|inn|på|on)/i.test(m[2])); this.tin = false; this.mt = isMT(this.ctl); this.tl_ = this.ctl !== 'mill'; this.lathe = this.tl_ && this.ctl !== 'maz'; this.dia = this.tl_; this.heads = {}; this.head = 1; this.sp = 1; this.cm = false; this.cl = 0;
    this.atc = this.ix.bl.some(b => b.G.includes(361) || b.G.includes(362) || b.M.includes(6)); this.v = new Map(); this.names = new Map(); this.pts = []; this.steps = [];
    this.tl = []; this.td = []; this.ts = []; this.tf = []; this.probs = []; this.hist = new Map(); this.out = []; this.tools = [];
    this.hm = this.tl_ ? [this.opt.home[0] || 100, this.opt.home[1], this.opt.home[2]] : this.opt.home.slice(0, 3); this.mp = this.hm.slice(); this.abc = [0, null, 0, 0]; this.ci = 2; this.time = 0; this.count = 0; this.done = false; this.level = 0; this.seen = new Set();
    this.mod = { mot: 0, plane: this.tl_ ? 18 : 17, abs: 90, unit: 21, comp: 40, len: 49, fm: this.lathe ? 95 : 94, ret: 98, wcs: 54, wp: 0, css: 97, F: 0, S: 0, T: 0, D: 0, H: 0, smax: 0 };
    this.sh = [0, 0, 0]; this.g52 = [0, 0, 0]; this.rot = null; this.scl = null; this.mir = null; this.polar = false; this.pend = 0; this.cyc = null; this.lc = {};
    this.links = { G: {}, M: {} }; for (const m of String(this.opt.links).matchAll(/([GM])\s*(\d+(?:\.\d)?)\s*=\s*O?(\d+)/gi)) this.links[m[1].toUpperCase()][+m[2]] = +m[3];
    this.sync();
    const pr = opt.prog != null && this.ix.progs.find(p => p.start === opt.prog) || this.ix.progs[0];
    this.fr = pr ? [{ ix: this.ix, p: pr, pc: pr.start, loc: new Map(), kind: 'main', l: 1 }] : []; if (!pr) this.done = true;
    for (const k in this.opt.start) { const n = /^\d+$/.test(k) ? +k : k; if (this.opt.start[k] != null && pr) this.set(n, this.opt.start[k], true); }
  }
  warn(msg, sev = 'info', once = true) { const f = this.fr && this.fr[this.fr.length - 1]; const line = this.line || 0, doc = (f || { ix: this.ix }).ix.doc.id, k = once ? msg : msg + line + doc; if (this.seen.has(k)) return; this.seen.add(k); if (this.probs.length < 500) this.probs.push({ doc, line, sev, msg }); }
  /* Variabler */
  get ang() { return this.abc[this.ci]; }
  get tcpFix() { return this.mod.len > 43.1 && this.mod.len < 44 && !(this.itx && !this.opt.tcpT); } // TCP med koordinater som følger delen
  get xs() { return this.dia ? 2 : 1; }
  get cOn() { return this.tl_ && this.cm && !this.g12 && !(this.rot && this.rot.twp) && !this.tcpFix; }
  get top() { return this.fr[this.fr.length - 1]; }
  key(n) { return typeof n === 'number' && n >= 1 && n <= 33 ? progName(this.top.p, this.top.ix) + '#' + n : typeof n === 'number' ? '#' + n : '#<' + n + '>'; }
  get(n) {
    if (typeof n === 'string') { if (this.names.has(n)) n = this.names.get(n); else { const v = this.v.get(n); return v === undefined ? null : v; } }
    if (n === 0 || n === 3100) return null;
    if (n < 0) fail('Ugyldig variabel #' + n);
    if (n <= 33) { const v = this.top.loc.get(n); return v === undefined ? null : v; }
    const m = this.mod;
    if (n >= 5001 && n <= 5006) return this.axv(this.p, n - 5001); if (n >= 5041 && n <= 5046) return this.axv(this.p, n - 5041);
    if (n >= 5021 && n <= 5026) return this.axv(this.mp.map((a, i) => a - this.hm[i]), n - 5021);
    if (n >= 5061 && n <= 5066) return this.axv(this.skipP || this.p, n - 5061);
    if (n >= 4001 && n <= 4130 || n >= 4201 && n <= 4330) { const k = (n - 4000) % 200; return { 1: this.cyc ? this.cyc.g : m.mot > 200 && this.lathe ? m.mot - 200 : m.mot, 2: m.plane, 3: m.abs, 5: m.fm, 6: m.unit, 7: m.comp, 8: m.len, 9: this.cyc ? this.cyc.g : 80, 10: m.ret, 12: m.wcs, 107: m.D, 109: m.F, 111: m.H, 113: m.M || 0, 114: m.N || 0, 115: +this.ix.progs[0].o || 0, 119: m.S, 120: m.T, 130: m.wp }[k] ?? 0; }
    if (n === 3001) return Math.round((this.time - (this.t1 || 0)) * 60000); if (n === 3002) return (this.time - (this.t2 || 0)) / 60;
    if (this.maz && (n === 3020 || n === 3022)) return m.T;
    if (this.v.has(n)) return this.v.get(n);
    if (n === 3011 || n === 3012) { const d = new Date(), z = x => String(x).padStart(2, '0'); return +(n === 3011 ? d.getFullYear() + z(d.getMonth() + 1) + z(d.getDate()) : z(d.getHours()) + z(d.getMinutes()) + z(d.getSeconds())); }
    if (n >= 100 && n <= 999) return null;
    return 0;
  }
  axv(p, i) { return i < 3 ? (i === 0 ? p[0] * this.xs : p[i]) : this.abc[i - 3] || 0; }
  set(n, v, silent) {
    if (typeof n === 'string' && this.names.has(n)) n = this.names.get(n);
    if (n === 0) fail('#0 kan ikke tilordnes');
    if (typeof n === 'number' && (n >= 4001 && n <= 4330 || n >= 5001 && n <= 5086)) fail(`#${n} er skrivebeskyttet`);
    if (typeof n === 'number' && n > 33 && n < 100) fail(`#${n} finnes ikke (lokale er #1–#33, felles fra #100)`);
    if (n === 3000) { const c = this.cur && this.cur.cm[0]; this.alarm = { n: v, msg: c ? c.t : '' }; this.warn(`Alarm ${fmt(v)}: ${c ? c.t : 'uten tekst'} (#3000)`, 'feil', false); this.done = true; return; }
    if (n === 3001 || n === 3002) { this[n === 3001 ? 't1' : 't2'] = this.time - N0(v) / (n === 3001 ? 60000 : 1 / 60); return; }
    if (n === 3006) { this.warn('Stopp med melding: ' + (this.cur && this.cur.cm[0] ? this.cur.cm[0].t : fmt(v)), 'info', false); return; }
    const loc = typeof n === 'number' && n <= 33;
    if (loc) this.top.loc.set(n, v); else this.v.set(n, v);
    const k = this.key(n); let h = this.hist.get(k);
    if (!h) this.hist.set(k, h = { key: k, n, i: [], x: [], min: Infinity, max: -Infinity, w: 0 });
    h.w++; if (h.x.length < 20000) { h.i.push(silent ? 0 : this.tl.length); h.x.push(v); } h.last = v;
    if (v != null) { h.min = Math.min(h.min, v); h.max = Math.max(h.max, v); }
    if (typeof n === 'number' && (n >= 5201 && n <= 5328 || n >= 7001 && n <= 7960 || n >= 14001 && n <= 19986)) this.sync();
  }
  /* Koordinater. p = programmert, mp = plottet posisjon */
  off(i) {
    const m = this.mod, b = m.wp ? (m.wp <= 48 ? 7001 + (m.wp - 1) * 20 : 14001 + (m.wp - 1) * 20) : 5221 + (m.wcs - 54) * 20, d = i === 0 && this.lathe ? 2 : 1;
    return ((this.v.get(b + i) || 0) + (this.v.get(5201 + i) || 0)) / d + this.g52[i] + this.sh[i];
  }
  axes() { const p = this.mod.plane; return p === 17 ? [0, 1, 2] : p === 18 ? [2, 0, 1] : [1, 2, 0]; }
  fwd(p) {
    const q = [p[0], p[1], p[2]];
    if (this.mir) for (let i = 0; i < 3; i++) if (this.mir[i] != null) q[i] = 2 * this.mir[i] - q[i];
    if (this.scl) for (let i = 0; i < 3; i++) q[i] = this.scl.c[i] + (q[i] - this.scl.c[i]) * this.scl.k[i];
    if (this.rot) { const { m, c, o } = this.rot, d = o ? q.slice() : q.map((v, i) => v - c[i]); for (let i = 0; i < 3; i++) q[i] = c[i] + m[i][0] * d[0] + m[i][1] * d[1] + m[i][2] * d[2]; }
    for (let i = 0; i < 3; i++) q[i] += this.off(i);
    return q;
  }
  inv(m) {
    const q = [0, 1, 2].map(i => m[i] - this.off(i));
    if (this.rot) { const { m, c, o } = this.rot, d = q.map((v, i) => v - c[i]); for (let i = 0; i < 3; i++) q[i] = (o ? 0 : c[i]) + m[0][i] * d[0] + m[1][i] * d[1] + m[2][i] * d[2]; }
    if (this.scl) for (let i = 0; i < 3; i++) q[i] = this.scl.c[i] + (q[i] - this.scl.c[i]) / (this.scl.k[i] || 1);
    if (this.mir) for (let i = 0; i < 3; i++) if (this.mir[i] != null) q[i] = 2 * this.mir[i] - q[i];
    return q;
  }
  sync() { this.p = this.inv(this.mp); }
  // C/U i absolutt: styringen går korteste vei rundt (C358 -> C1 er +3 grader, ikke -357). Ikke under sylinder- eller polarinterpolasjon.
  roll(t, cur, abs) { if (!abs || this.cyl || this.g12 || cur == null || !isFinite(cur)) return t; const d = ((t - cur) % 360 + 540) % 360 - 180; return cur + (d === -180 ? 180 : d); }
  /* Legg til bevegelse. list = punkter i programkoordinater. t: 0 ilgang 1 mating 2 G2 3 G3 4 gjenge */
  emit(t, list, ref, line) {
    if (this.cap) { this.cap.push({ t, list, line: this.line }); this.p = list[list.length - 1].slice(0, 3); return; }
    const on = this.cOn; if (on && Math.abs(this.ang - this.cl) > 3600) this.cl = this.ang - 360; const sA = on ? this.cl : 0, eA = on ? this.ang : 0, n = list.length, a = this.pts.length / 3; let m0 = this.mp, qa = sA, q = rotC(m0, qa), len = 0, bad = 0; this.pts.push(q[0], q[1], q[2]);
    for (let k = 0; k < n; k++) {
      const c = list[k], m1 = ref ? c : this.fwd(c); if (this.opt.lim && !(ref && !this.opt.lim.m)) bad |= this.limit(c, m1, ref); const ra = c[3] != null ? c[3] : sA + (eA - sA) * (k + 1) / n, ns = Math.min(400, Math.max(1, Math.ceil(Math.abs(ra - qa) / 3)));
      for (let j = 1; j <= ns; j++) { const f = j / ns, r = rotC(ns === 1 ? m1 : m1.map((v, i) => m0[i] + (v - m0[i]) * f), qa + (ra - qa) * f); len += Math.hypot(r[0] - q[0], r[1] - q[1], r[2] - q[2]); this.pts.push(r[0], r[1], r[2]); q = r; }
      m0 = m1; qa = ra;
    }
    this.cl = this.ang; this.mp = m0.slice(0, 3); if (ref) { this.sync(); this.refw = this.p.slice(); } else this.p = list[n - 1].slice(0, 3);
    const m = this.mod, inch = m.unit === 20 ? 25.4 : 1; let rate = this.opt.rapid / inch;
    if (t > 0) {
      let rpm = m.S; if (m.css === 96) { const d = Math.max(0.5, Math.abs(this.mp[0]) * 2 * inch); rpm = m.S * 1000 * (inch > 1 ? 0.3048 : 1) / (Math.PI * d); if (m.smax) rpm = Math.min(rpm, m.smax); }
      rate = m.fm === 95 ? m.F * rpm : m.F;
      if (!(rate > 0)) { if (len > 1e-6) this.warn(m.F > 0 ? 'Matebevegelse per omdreining uten turtall (S)' : 'Matebevegelse uten F – mating er 0', 'advarsel'); rate = 0; }
    }
    const dt = rate > 0 ? len / rate * (t > 0 ? (+this.opt.tf || 100) / 100 : 1) : 0; this.time += dt;
    const s = { t, a, b: this.pts.length / 3 - 1, line: line != null ? line : this.line, doc: this.top.ix.doc.id, T: m.T, F: m.F, S: m.S, len, dt, ref: !!ref, w: m.wp ? '54.1P' + m.wp : m.wcs, B: this.abc[1], C: this.ang, v: this.mt ? this.vec(eA) : null, hd: this.head, sp: this.sp, k: this.tools.length, tin: this.tin, lim: bad };
    this.steps.push(s); const tl = this.tool || this.mkTool(m.T, this.line); if (t === 0) tl.rap += dt; else { tl.cut += dt; tl.n++; if (!ref) tl.zmin = Math.min(tl.zmin, q[2]); }
    if (this.steps.length >= this.opt.maxSteps) { this.warn(`Stoppet etter ${this.opt.maxSteps.toLocaleString('nb')} bevegelser`, 'advarsel'); this.done = true; }
  }
  // Endebegrensninger for X og Y, som akseverdier (før C-rotasjon). X i diameter på dreiemaskiner. Gir bitmaske: 1 = X, 2 = Y.
  // I arbeidskoordinater hoppes G28/G30/G53 over, fordi simulatoren ikke vet hvor referansepunktet ligger fra nullpunktet.
  limit(c, m1, ref) {
    const L = this.opt.lim, w = L.m ? [(m1[0] - this.hm[0]) * this.xs, m1[1] - this.hm[1]] : (q => [q[0] * this.xs, q[1]])(ref ? this.inv(m1) : c); let bad = 0;
    for (const [i, k] of [[0, 'X'], [1, 'Y']]) { const b = L[k.toLowerCase()]; if (!b || i === 1 && (this.g12 || this.cyl && this.cOn)) continue; const v = w[i]; if (!L.m && this.refw && Math.abs(c[i] - this.refw[i]) < 1e-6) continue; // aksen står fortsatt der G28/G53 sendte den
      if (b[0] != null && v < b[0] - 1e-6 || b[1] != null && v > b[1] + 1e-6) { bad |= 1 << i; const lo = b[0] != null && v < b[0], key = this.top.ix.doc.id + ':' + this.line + k; if (!this.lseen) this.lseen = new Set(); if (!this.lseen.has(key) && this.lseen.size < 300) { this.lseen.add(key); this.warn(`${k} ${fmt(v, 3)} er utenfor endebegrensningen (${lo ? 'min ' + fmt(b[0], 3) : 'maks ' + fmt(b[1], 3)})`, 'feil', false); } } }
    return bad;
  }
  tilt() { return this.abc[1] == null ? null : (this.ctl === 'ntx' ? 90 + this.abc[1] : this.abc[1]); } // 0 = langs Z, 90 = langs X
  vec(ang) { if (this.rot && this.rot.twp && this.rot.al) return [this.rot.m[0][2], this.rot.m[1][2], this.rot.m[2][2]]; const b = this.tilt(); if (b == null) return null; return rotC([Math.sin(b * D2R), 0, Math.cos(b * D2R)], this.tcpFix ? this.ang : ang); }
  swap(h) { if (h === this.head) return; const k = ['mp', 'p', 'abc', 'mod', 'tool', 'cm', 'cl', 'ci', 'cyc', 'pend', 'rot', 'dia', 'lc'], g = () => Object.fromEntries(k.map(x => [x, this[x]])); this.heads[this.head] = g(); const n = this.heads[h]; if (n) Object.assign(this, n); else { this.mp = this.hm.slice(); this.abc = [0, null, 0, 0]; this.ci = 2; this.mod = { ...this.mod, T: 0, S: 0, F: 0 }; this.tool = null; this.cm = false; this.cl = 0; this.cyc = null; this.rot = null; this.lc = {}; this.pend = 0; this.sync(); } this.head = h; }
  mkTool(T, line) { const t = { T, line, hd: this.head, sp: this.sp, B: this.abc[1], doc: this.top.ix.doc.id, rap: 0, cut: 0, n: 0, zmin: Infinity }; this.tools.push(t); this.tool = t; this.time += (+this.opt.tc || 0) / 60; return t; }
  arc(cw, tgt, W) { const l = this.arcPts(cw, this.p.slice(), tgt, W); if (l) this.emit(l.lin ? 1 : cw ? 2 : 3, l); }
  arcPts(cw, s, tgt, W) {
    const [a, b, c] = this.axes(), L = ['I', 'J', 'K'], lin = () => Object.assign([tgt], { lin: 1 });
    let ca, cb; const dx = tgt[a] - s[a], dy = tgt[b] - s[b], d = Math.hypot(dx, dy);
    if (W.R != null && W[L[a]] == null && W[L[b]] == null) {
      const r = W.R; if (d < 1e-9) { this.warn('Sirkelbue med R og samme start-/sluttpunkt har ingen bevegelse', 'feil', false); return; }
      let h = r * r - d * d / 4; if (h < 0) { if (Math.sqrt(-h) > 0.05) { this.warn(`Radius R${fmt(r)} er for liten: avstanden mellom punktene er ${fmt(d)}`, 'feil', false); return lin(); } h = 0; }
      h = Math.sqrt(h) * ((r < 0) !== cw ? -1 : 1);
      ca = s[a] + dx / 2 - dy / d * h; cb = s[b] + dy / 2 + dx / d * h;
    } else if (W[L[a]] != null || W[L[b]] != null) { ca = s[a] + (W[L[a]] || 0); cb = s[b] + (W[L[b]] || 0); }
    else { this.warn('G2/G3 mangler R eller I/J/K', 'feil', false); return lin(); }
    const r0 = Math.hypot(s[a] - ca, s[b] - cb), r1 = Math.hypot(tgt[a] - ca, tgt[b] - cb);
    if (Math.abs(r0 - r1) > (this.mod.unit === 20 ? 0.001 : 0.02)) this.warn(`Sluttpunktet ligger ikke på sirkelen (avvik ${fmt(Math.abs(r0 - r1), 3)})`, 'feil', false);
    const t0 = Math.atan2(s[b] - cb, s[a] - ca); let w = Math.atan2(tgt[b] - cb, tgt[a] - ca) - t0;
    if (cw) { while (w > -1e-9) w -= 2 * Math.PI; if (d > 1e-6 && w < -2 * Math.PI + 1e-7) w += 2 * Math.PI; } else { while (w < 1e-9) w += 2 * Math.PI; if (d > 1e-6 && w > 2 * Math.PI - 1e-7) w -= 2 * Math.PI; }
    const n = Math.max(2, Math.min(720, Math.ceil(Math.abs(w) / Math.min(Math.PI / 36, r0 > 0.02 ? 2 * Math.acos(Math.max(0, 1 - 0.01 / r0)) : 1)))), l = [];
    for (let i = 1; i < n; i++) { const f = i / n, r = r0 + (r1 - r0) * f, q = s.slice(); q[a] = ca + r * Math.cos(t0 + w * f); q[b] = cb + r * Math.sin(t0 + w * f); q[c] = s[c] + (tgt[c] - s[c]) * f; l.push(q); }
    l.push(tgt.slice()); return l;
  }
  /* Kjøring */
  run(n = Infinity) { // kjører inntil n blokker; returnerer true når ferdig
    while (!this.done && n-- > 0) this.step();
    return this.done;
  }
  step() {
    const f = this.top; if (!f) { this.done = true; return; }
    if (f.pc >= f.p.end) { if (f.kind === 'main') { this.done = true; return; } this.warn('Underprogrammet mangler M99', 'advarsel', false); return this.ret(); }
    const i = f.pc++, b = f.ix.bl[i]; if (b.empty || f.p.par.has(i)) return;
    if (b.skip && this.opt.skip) return;
    this.line = i; this.cur = b;
    if (++this.count > this.opt.maxBlocks) { this.warn(`Stoppet etter ${this.opt.maxBlocks.toLocaleString('nb')} blokker – mulig evig løkke`, 'feil'); this.done = true; return; }
    if (b.n != null) this.mod.N = b.n;
    let same = this.tl.length; this.tl.push(i); this.td.push(f.ix.doc.id); this.ts.push(this.steps.length); this.tf.push(this.fr.length - 1);
    try { this.block(b, i); }
    catch (e) { if (!(e instanceof NCError)) throw e; this.warn(e.message, 'feil', false); this.done = true; }
    this.ts[same] = this.steps.length;
  }
  jump(n) {
    const f = this.top, l = f.p.labels.get(Math.round(n)); if (!l) fail(`GOTO ${fmt(n)}: finner ikke N${fmt(n)} i ${progName(f.p, f.ix)}`);
    f.pc = l.find(x => x >= f.pc) ?? l[0];
  }
  call(o, locals, kind, l = 1) {
    if (l <= 0) return; if (this.fr.length > 25) fail('For mange underprogramnivåer');
    const r = findProg(this.all, o, this.top.ix); if (!r) { this.warn(`Finner ikke program O${String(o).padStart(4, '0')} – åpne filen for å simulere kallet`, 'info'); return; }
    const par = this.top; this.fr.push({ ix: r.ix, p: r.p, pc: r.p.start, loc: kind === 'macro' ? new Map() : par.loc, kind, l, loop: l, args: locals });
    if (kind === 'macro') this.args(locals);
  }
  args(locals) { const f = this.top; f.loc.clear(); const pre = progName(f.p, f.ix) + '#'; for (const h of this.hist.values()) if (h.last != null && h.key.startsWith(pre)) { h.last = null; if (h.x.length < 20000) { h.i.push(this.tl.length); h.x.push(null); } } for (const [n, v] of locals) this.set(n, v); }
  ret(pn) {
    const f = this.top; if (f.kind === 'main') { this.done = true; return; }
    if (--f.l > 0) { f.pc = f.start ?? f.p.start; if (f.kind === 'macro') this.args(f.args); return; }
    this.fr.pop(); if (pn != null) this.jump(pn);
  }
  scale(L, w, v) { // verdi uten desimalpunkt
    return !this.opt.calc && !w.dec && 'XYZABCUVWIJKRQ'.includes(L) && L.length === 1 ? v * (this.mod.unit === 20 && !'ABC'.includes(L) ? 1e-4 : 1e-3) : v;
  }
  block(b, i) {
    const f = this.top;
    if (b.bad) { this.warn('Linjen kan ikke tolkes: ' + b.err.msg, 'feil', false); return; }
    if (b.ifb) { if (!b.if(this)) { const e = f.p.loops.get(i); if (e == null) fail('IF mangler ENDIF'); f.pc = e + 1; } return; }
    if (b.elseIn) { const on = f.ie === false; f.ie = null; if (!on) return; }
    else if (b.else) { const e = f.p.loops.get(i); if (e == null) fail('ELSE mangler ENDIF'); f.pc = e + 1; return; } if (b.endif) return;
    if (b.while) { if (!b.while(this)) { const e = f.p.loops.get(i); if (e == null) fail('WHILE mangler END'); f.pc = e + 1; } return; }
    if (b.end != null) { const s = f.p.loops.get(i); if (s == null) fail('END uten DO'); f.pc = s; return; }
    if (b.if) { const c = !!b.if(this); if (b.then) f.ie = c; if (!c) { if (!b.alt) return; b = { ...b, ...b.alt }; } }
    for (const a of b.asg) { this.set(a.r(this), a.e(this)); if (this.done) return; }
    if (b.setvn) b.setvn.names.forEach((n, k) => n && this.names.set(n, b.setvn.n + k));
    if (b.out != null) this.print(b);
    if (b.goto) { const n = b.goto.f ? b.goto.f(this) : b.goto.v; if (n == null || n === 0) fail('GOTO med tom verdi'); return this.jump(n); }
    if (b.words.length) this.words(b.words);
  }
  print(b) {
    const t = b.out.replace(/#(\d+)\s*(?:\[(\d)(\d)\])?/g, (_, n, a, d) => { const v = this.get(+n); return a ? N0(v).toFixed(+d) : fmt(v); }).replace(/\*/g, ' ');
    if (this.out.length < 5000) this.out.push({ t, line: this.line, doc: this.top.ix.doc.id });
  }
  words(ws) {
    const W = {}, G = [], M = [], m = this.mod, dec = {}, Ts = []; let ev = [];
    for (const w of ws) { let v = w.f ? w.f(this) : w.v; if (v == null) continue; if (w.L === 'G') { G.push(Math.round(v * 10) / 10); continue; } if (w.L === 'M') { M.push(Math.round(v)); ev.push(['M', v]); continue; } if (w.L === 'T') Ts.push(v); v = this.scale(w.L, w, v); W[w.L] = v; dec[w.L] = w.dec; ev.push([w.L, v]); }
    const has = g => G.includes(g);
    // makrokall
    const cg = G.find(g => g === 65 || g === 66 || g === 66.1), lk = G.find(g => this.links.G[g] != null);
    if (cg != null || lk != null) {
      const o = lk != null ? this.links.G[lk] : W.P; if (o == null) fail(`G${cg} mangler P (programnummer)`);
      const loc = []; let set = 0, k = -1;
      for (const [L, v] of ev) { if (L === 'P' && lk == null || L === 'L' || L === 'N' || L === 'O') continue; const q = 'IJK'.indexOf(L); if (q >= 0) { if (q <= k) set++; k = q; loc.push([4 + 3 * set + q, v]); } else if (ARG[L]) loc.push([ARG[L], v]); }
      if (cg >= 66) { this.modal = { o: Math.round(o), loc, l: W.L ?? 1 }; return; }
      return this.call(Math.round(o), loc, 'macro', W.L ?? 1);
    }
    if (has(67)) this.modal = null;
    for (const x of M) if (this.links.M[x] != null && this.top.kind !== 'macro') { if (W.T != null) this.pend = W.T; return this.call(this.links.M[x], ev.filter(e => ARG[e[0]]).map(e => [ARG[e[0]], e[1]]), 'macro'); }
    const g43 = has(43) || has(44) || has(43.4) || has(43.1) || has(43.5), tc = has(361) || has(362), ntx = this.ctl === 'ntx';
    if (W.S != null && !(this.lathe && has(50)) && !(this.itx && has(92))) m.S = W.S; if (W.F != null) m.F = W.F; if (W.D != null && !tc) m.D = W.D; if (W.H != null) m.H = W.H;
    if (Ts.length && !tc && !(ntx && g43)) {
      const T = Ts[0], split = this.lathe && T >= 100 && T % 1 === 0 && !(ntx && this.atc);
      if (this.atc || !this.lathe) this.pend = split ? Math.floor(T / 100) : T;
      else if (split) { const t = Math.floor(T / 100); if (T % 100 || !this.tool || this.tool.T !== t) { m.T = t; if (T % 100) this.mkTool(t, this.line); } }
      else { this.pend = T; m.T = T; this.mkTool(T, this.line); }
    }
    for (const x of M) { if (x === 303 && ntx || x === 901 && this.itx) this.sp = 1; if (x === 304 && ntx || x === 902 && this.itx) this.sp = 2; if (this.tail.has(x)) this.tin = this.tail.get(x); if (this.itx && (x === 901 || x === 902)) { this.ci = x === 902 ? 3 : 2; this.cl = this.ang; } if (this.tl_ && (!this.itx && (x === 3 || x === 4 || x === 202 && this.ctl === 'qt') || ntx && [46, 246, 203, 204].includes(x) || this.itx && [202, 302, 203, 204, 303, 304].includes(x))) this.cm = false; }
    if (M.includes(6) || tc) { if (tc && this.ctl !== 'ntx') this.warn('G361/G362 hører til NTX. Velg maskintype NTX nederst.', 'advarsel'); const tv = ws.find(w => w.L === 'T' && w.dyn); if (!Ts.length && tv) { this.warn(`Verktøynummeret er en variabel uten verdi. Sett startverdi under Makro.`, 'info', false); this.pend = 0; } else if (!Ts.length && !this.pend) this.warn('Verktøyskifte uten T foran', 'advarsel', false); m.T = this.pend; if (tc) this.abc[1] = W.B ?? -90; this.mkTool(m.T, this.line); if (!tc && Ts.length > 1) this.pend = Ts[1]; }
    for (const x of M) m.M = x;
    const did = this.gcodes(G, W, dec, has);
    // underprogram og slutt
    if (M.includes(98) || M.includes(198)) {
      const seq = W.H ?? W.Q, pv = ws.find(w => w.L === 'P'), fr = this.top; let l = W.L ?? 1;
      if (pv && W.P == null) { this.warn('M98: programnummeret er en variabel uten verdi, kallet hoppes over. Sett startverdi under Makro.', 'info', false); return; }
      if (!pv) { if (seq == null) fail('M98 mangler P eller H'); if (l <= 0) return; const t = fr.p.labels.get(Math.round(seq)); if (!t) fail(`M98 H${fmt(seq)}: finner ikke N${fmt(seq)}`); if (this.fr.length > 25) fail('For mange underprogramnivåer'); this.fr.push({ ix: fr.ix, p: fr.p, pc: t[0], start: t[0], loc: fr.loc, kind: 'sub', l }); return; }
      let o = Math.round(W.P);
      if (o >= 10000 && !findProg(this.all, o, this.top.ix)) { l = Math.floor(o / 10000); o %= 10000; }
      const n0 = this.fr.length; this.call(o, null, 'sub', l); if (seq != null && this.fr.length > n0) { const f = this.top, t = f.p.labels.get(Math.round(seq)); if (!t) fail(`M98: finner ikke N${fmt(seq)} i O${o}`); f.pc = f.start = t[0]; } return;
    }
    if (M.includes(97)) { const f = this.top, l = f.p.labels.get(Math.round(W.P)); if (!l) fail(`M97: finner ikke N${fmt(W.P)}`); this.fr.push({ ix: f.ix, p: f.p, pc: l[0], start: l[0], loc: f.loc, kind: 'sub', l: W.L ?? 1 }); return; }
    if (M.includes(99)) return this.ret(W.P);
    if (M.includes(30) || M.includes(2)) { this.done = true; return; }
    if (did && this.modal && this.top.kind !== 'macro') this.call(this.modal.o, this.modal.loc, 'macro', this.modal.l);
  }
  gcodes(G, W, dec, has) {
    const m = this.mod, la = this.lathe, um = k => W[k] == null ? null : dec[k] || this.maz && this.opt.calc && k !== 'P' || !this.opt.calc && 'QR'.includes(k) ? W[k] : W[k] / 1000;
    let one = null;
    for (const g of G) {
      switch (g) {
        case 0: case 1: case 2: case 3: m.mot = g; this.cyc = null; break;
        case 270: case 271: case 272: case 273: case 274: case 275: case 276: one = g - 200; break;
        case 290: case 292: case 294: m.mot = g; this.cyc = null; break;
        case 283: case 284: case 285: case 287: case 288: case 289: case 284.2: case 288.2: case 83.5: case 83.6: case 87.5: case 87.6: case 88.2: if (!this.cyc) this.cyc = { init: null }; this.cyc.g = g; break;
        case 10.9: if (W.X != null) this.dia = W.X === 1; one = 'av'; break;
        case 122.1: this.dia = false; break; case 123.1: this.dia = true; break;
        case 109: if (W.L != null) this.swap(W.L); one = 'av'; break;
        case 361: case 362: one = 361; break; case 330: case 53.5: case 52.5: case 54.2: case 54.4: case 61.1: case 43.7: case 92.5: one = one ?? (g === 330 ? 'av' : null); break;
        case 12.1: case 112: if (!this.tl_) break; this.g12 = { y: this.mp[1], pl: m.plane }; m.plane = 17; this.mp[1] = 0; this.sync(); one = 'av'; break;
        case 13.1: case 113: if (this.g12) { this.mp[1] = this.g12.y; m.plane = this.g12.pl; this.g12 = null; this.cl = this.ang; this.sync(); } break;
        case 7.1: case 107: this.cyl = W.C || W.U || null; if (this.cyl) this.cm = true; one = 'av'; break;
        case 33: case 32: case 34: m.mot = 33; this.cyc = null; break;
        case 17: case 18: case 19: m.plane = g; break;
        case 20: case 21: case 70: if (g === 70 && la) { one = g; break; } m.unit = g === 70 ? 20 : g; break;
        case 40: case 41: case 42: m.comp = g; if (g > 40) this.warn('G41/G42: simuleringen viser programmert bane, uten radiuskompensering'); break;
        case 43: case 44: case 49: m.len = g; break;
        case 43.1: m.len = g; break; case 43.4: case 43.5: m.len = g; this.warn('TCP (G43.4/G43.5): plottet viser banen til verktøyspissen i delens koordinater'); break;
        case 54: case 55: case 56: case 57: case 58: case 59: m.wcs = g; m.wp = 0; this.sync(); break;
        case 54.1: m.wcs = 54; m.wp = Math.round(W.P || 1); this.sync(); W.P = undefined; break;
        case 80: this.cyc = null; if (m.mot > 33) m.mot = 0; break;
        case 90: case 91: if (la && g === 90) m.mot = 290; else m.abs = g; break;
        case 94: if (la) m.mot = 294; else m.fm = 94; break;
        case 95: m.fm = 95; break;
        case 96: case 97: m.css = g; break;
        case 98: case 99: if (la) m.fm = g === 98 ? 94 : 95; else m.ret = g; break;
        case 15: this.polar = false; break; case 16: this.polar = true; break;
        case 69: case 69.1: this.rot = null; this.sync(); break;
        case 50.1: this.mir = null; this.sync(); break;
        case 50: if (la) { if (W.S != null) m.smax = W.S; if (W.X != null || W.Z != null) one = 92; } else { this.scl = null; this.sync(); } break;
        case 92: if (la) m.mot = 292; else { one = 92; if (this.itx && W.S != null) m.smax = W.S; } break;
        case 92.1: this.sh = [0, 0, 0]; this.sync(); break;
        case 73: case 74: case 76: case 81: case 82: case 83: case 84: case 85: case 86: case 87: case 88: case 89: case 84.2: case 84.3:
          if (la && g < 80) { one = g; break; } if (!this.cyc) this.cyc = { init: null }; this.cyc.g = g; break;
        case 75: case 77: case 78: case 79: if (this.ctl === 'maz') { if (!this.cyc) this.cyc = { init: null }; this.cyc.g = g; } else one = g; break;
        case 4: case 10: case 28: case 30: case 31: case 51: case 51.1: case 52: case 53: case 68: case 71: case 72: one = g; break;
        case 136: case 137: case 140: one = 'av'; break;
        case 110: case 111: case 93: case 5.1: case 8: case 9: case 11: case 61: case 64: case 67: case 100: case 22: case 23: case 25: case 26: case 5: case 27: case 29: break;
        case 68.1: case 68.2: case 68.3: one = g; break;
        case 53.1: if (!this.rot || !this.rot.twp) this.warn('G53.1 må stå etter G68.2', 'feil', false); else { const n = this.rot.m.map(r => r[2]), th = Math.acos(Math.max(-1, Math.min(1, n[2]))) * R2D; this.abc[1] = this.ctl === 'ntx' ? th - 90 : th; if (th > 1e-6) this.abc[2] = Math.atan2(n[1], n[0]) * R2D; this.cl = this.abc[2]; this.rot.al = true; } one = 'av'; break;
        default: this.warn(`G${g} har ingen effekt i simuleringen`);
      }
    }
    const ax = ['X', 'Y', 'Z'], D = i => i === 0 ? this.xs : 1, noB = has(43) || has(43.4) || has(361) || has(362), g12 = this.g12 && one !== 'av';
    const rotW = () => { // rotasjonsakser på dreiefres
      if (W.B != null && !noB) this.abc[1] = m.abs === 91 && !la ? N0(this.abc[1]) + W.B : W.B; let c = null;
      if (W.C != null && !noB) c = m.abs === 91 && !la ? this.abc[2] + W.C : W.C; if (la && W.H != null && !noB && !has(49)) c = this.abc[2] + W.H;
      let u = null; if (this.ctl === 'maz' && W.U != null) u = m.abs === 91 ? this.abc[3] + W.U : W.U;
      if (c != null || u != null) { if (c == null) this.ci = 3; else if (u == null) this.ci = 2; else this.ci = this.sp === 2 ? 3 : 2; if (!this.cm) { this.cm = true; this.cl = this.ang; } if (c != null) this.abc[2] = this.roll(c, this.abc[2], W.C != null && m.abs !== 91 && !la); if (u != null) this.abc[3] = this.roll(u, this.abc[3], m.abs !== 91); return true; } return false;
    };
    const cyc = this.cyc && one == null; let cmv = false; if (this.tl_) { if (one === 28 || one === 30) { if (W.C != null || W.H != null) { this.abc[2] = 0; this.cl = 0; } } else if (one === 92 && this.maz) { if (W.C != null) { this.abc[2] = W.C; this.cl = this.ang; } } else if (one !== 'av' && one !== 10 && !this.g12 && !cyc) cmv = rotW(); }
    else if (W.A != null || W.B != null || W.C != null) { ['A', 'B', 'C'].forEach((k, i) => { if (W[k] != null && one !== 10) this.abc[i] = m.abs === 91 ? this.abc[i] + W[k] : W[k]; }); this.warn('A/B/C følges som verdier, men delen roteres ikke i plottet'); }
    if (W[',C'] != null || W[',R'] != null) this.warn('Automatisk fas/hjørneradius (,C ,R) vises som skarpt hjørne', 'advarsel');
    const target = () => {
      const t = this.p.slice(); let any = false;
      ax.forEach((k, i) => { if (W[k] != null) { any = true; t[i] = m.abs === 91 && !la ? t[i] + W[k] / D(i) : W[k] / D(i); } });
      if (la) ['U', 'V', 'W'].forEach((k, i) => { if (W[k] != null) { any = true; t[i] += W[k] / D(i); } });
      if (g12) { if (W.C != null) { any = true; t[1] = W.C; } if (la && W.H != null) { any = true; t[1] += W.H; } } if (cmv && one == null) any = true;
      if (this.polar && any && (W.X != null || W.Y != null)) { const [a, b] = this.axes(); const r = W[ax[a]] ?? this.pr ?? 0, w = W[ax[b]] != null ? (m.abs === 91 ? (this.pa || 0) + W[ax[b]] : W[ax[b]]) : this.pa ?? 0; this.pr = r; this.pa = w; t[a] = r * Math.cos(w * D2R); t[b] = r * Math.sin(w * D2R); }
      return any ? t : null;
    };
    const rad3 = k => (W[k] ?? 0) / (k === 'X' ? this.xs : 1), org = () => [rad3('X'), rad3('Y'), rad3('Z')];
    switch (one) {
      case 'av': return false;
      case 361: if (Math.hypot(...this.hm.map((v, i) => v - this.mp[i])) > 1e-6) this.emit(0, [this.hm.slice()], true); m.len = 49; return false;
      case 68.1: this.rot = { m: axm(W.I ?? 0, W.J ?? 0, W.K ?? 0, W.R || 0), c: org(), o: true }; this.sync(); return false;
      case 68.2: { const P_ = Math.round(W.P || 0); if (P_ > 1) { this.warn(`G68.2 P${P_} støttes ikke i simuleringen (bare Euler-vinkler og P1)`, 'feil', false); return false; } const [i, j, k] = [W.I || 0, W.J || 0, W.K || 0]; this.rot = { m: P_ ? mul3(axm(0, 0, 1, k), mul3(axm(0, 1, 0, j), axm(1, 0, 0, i))) : mul3(axm(0, 0, 1, i), mul3(axm(1, 0, 0, j), axm(0, 0, 1, k))), c: org(), o: true, twp: true }; if (P_) this.warn('G68.2 P1: simuleringen dreier om X, så Y, så Z'); this.sync(); return false; }
      case 68.3: this.rot = { m: mul3(axm(0, 1, 0, this.tilt() || 0), axm(0, 0, 1, W.R || 0)), c: org(), o: true }; this.sync(); return false;
      case 4: this.time += (W.P != null ? W.P / (dec.P ? 1 : 1000) : W.X ?? W.U ?? 0) / 60; return false;
      case 10: if (W.L === 2 || W.L === 20) { const n = Math.round(W.P || 0), b = W.L === 20 ? (n ? 7001 + (n - 1) * 20 : 5201) : n ? 5221 + (n - 1) * 20 : 5201; ax.forEach((k, i) => { if (W[k] != null) this.set(b + i, m.abs === 91 ? N0(this.v.get(b + i)) + W[k] : W[k]); }); } return false;
      case 28: case 30: { const t = target(); if (!t) return false; const mid = this.fwd(t), h = mid.slice(); ax.forEach((k, i) => { if (W[k] != null || la && W['UVW'[i]] != null) h[i] = this.hm[i]; });
        if (Math.hypot(...mid.map((v, i) => v - this.mp[i])) > 1e-6) this.emit(0, [mid], true); this.emit(0, [h], true); return false; }
      case 53: { const h = this.mp.slice(); let any = false; ax.forEach((k, i) => { if (W[k] != null) { any = true; h[i] = this.hm[i] + W[k] / D(i); } }); if (any) this.emit(m.mot === 1 ? 1 : 0, [h], true); return false; }
      case 92: ax.forEach((k, i) => { if (W[k] != null) this.sh[i] += this.p[i] - W[k] / D(i); }); this.sync(); return false;
      case 52: ax.forEach((k, i) => { if (W[k] != null) this.g52[i] = W[k] / D(i); }); this.sync(); return false;
      case 51: { const k = W.P != null ? (dec.P ? W.P : W.P / 1000) : null, s = L => W[L] != null ? (dec[L] ? W[L] : W[L] / 1000) : k ?? 1; this.scl = { c: ax.map((a, i) => W[a] ?? this.p[i]), k: [s('I'), s('J'), s('K')] }; this.sync(); return false; }
      case 51.1: this.mir = this.mir || [null, null, null]; ax.forEach((k, i) => { if (W[k] != null) this.mir[i] = W[k]; }); this.sync(); return false;
      case 68: { if (W.I != null || W.J != null || W.K != null) { const R = axm(W.I ?? 0, W.J ?? 0, W.K ?? 0, W.R || 0), c = org(), q = this.rot && this.rot.o ? this.rot : null; this.rot = q ? { m: mul3(q.m, R), c: q.m.map((r, i) => q.c[i] + r[0] * c[0] + r[1] * c[1] + r[2] * c[2]), o: true } : { m: R, c, o: true }; this.sync(); return false; } const [a, b] = this.axes(), w = (W.R || 0) * D2R, M3 = [[1, 0, 0], [0, 1, 0], [0, 0, 1]], c = [0, 0, 0]; M3[a][a] = M3[b][b] = Math.cos(w); M3[a][b] = -Math.sin(w); M3[b][a] = Math.sin(w); c[a] = W[ax[a]] != null ? W[ax[a]] / D(a) : this.p[a]; c[b] = W[ax[b]] != null ? W[ax[b]] / D(b) : this.p[b]; this.rot = { m: M3, c }; this.sync(); return false; }
      case 31: { const t = target(); if (t) { this.emit(1, [t]); this.skipP = t.slice(); this.warn('G31: simulatoren antar kontakt i sluttpunktet'); } return !!t; }
      case 70: case 71: case 72: case 73: case 74: case 75: case 76: this.turn(one, W, um); return false;
    }
    if (this.cyc) return this.drill(W, target, um, dec, rotW);
    if ([290, 292, 294].includes(m.mot)) {
      const t = target(); if (!t) return false; const s = this.p.slice(), r = W.R != null ? (this.lc.r = W.R) : G.length ? (this.lc.r = 0) : this.lc.r || 0, c = this.lc;
      if (G.length || !c.t) { c.t = t.slice(); } if (W.X == null && W.U == null) t[0] = c.t[0]; if (W.Z == null && W.W == null) t[2] = c.t[2]; c.t = t.slice(); const ft = m.mot === 292 ? 4 : 1;
      if (m.mot === 294) { this.emit(0, [[s[0], 0, t[2] + r]]); this.emit(1, [[t[0], 0, t[2]]]); this.emit(1, [[t[0], 0, s[2]]]); this.emit(0, [s]); }
      else { this.emit(0, [[t[0] + r, 0, s[2]]]); this.emit(ft, [[t[0], 0, t[2]]]); this.emit(ft === 4 ? 0 : 1, [[s[0], 0, t[2]]]); this.emit(0, [s]); }
      return true;
    }
    const t = target(), arc = m.mot === 2 || m.mot === 3;
    if (!t) { if (arc && (W.I != null || W.J != null || W.K != null)) { this.arc(m.mot === 2, this.p.slice(), W); return true; } return false; }
    if (arc && this.cyl && this.cOn) { // sylinderinterpolasjon: bue i utbrettet Z–C
      const i = m.plane === 18 ? 0 : 1, k = this.cyl * D2R, s = this.p.slice(), e = t.slice(), x = t[i]; s[i] = this.cl * k; e[i] = this.ang * k; const l = this.arcPts(m.mot === 2, s, e, W); if (l) this.emit(l.lin ? 1 : m.mot, l.map(q => { const z = q.slice(0, 3); z[i] = x; z[3] = q[i] / k; return z; })); return true;
    }
    if (arc) this.arc(m.mot === 2, t, W); else this.emit(m.mot === 0 ? 0 : m.mot === 33 ? 4 : 1, [t]);
    return true;
  }
  drill(W, target, um, dec, rotW) {
    const c = this.cyc, ntx = this.ctl === 'ntx', la = this.lathe || c.g >= 283, g0 = c.g >= 283 ? c.g - 200 : c.g, gi = Math.floor(g0), inc = this.mod.abs === 91 && !la, d = la ? (gi >= 87 ? 0 : 2) : this.axes()[2], dk = 'XYZ'[d], pk = ntx ? (g0 % 1 > .55 ? 2 : g0 % 1 > .4 ? 1 : 0) : g0 === 73 ? 1 : g0 === 83 || la && g0 === 87 ? 2 : 0;
    if (c.init == null) c.init = this.p[d];
    const keys = ['X', 'Y', 'Z', 'U', 'V', 'W', 'R', 'C', 'A', 'B', ...(la ? ['H'] : [])]; if (!keys.some(k => W[k] != null)) return false;
    const sgn = d === 0 ? this.xs : 1;
    if (W.R != null) c.R = inc || la ? c.init + W.R : W.R; else if (c.R == null) c.R = c.init;
    const inW = la ? 'UVW'[d] : null;
    if (W[dk] != null) c.Z = inc ? c.R + W[dk] : W[dk] / sgn; else if (inW && W[inW] != null) c.Z = c.R + W[inW] / sgn;
    if (W.Q != null) c.Q = Math.abs(um('Q')); if (W.P != null) c.P = W.P;
    const n = (this.maz && c.g < 283 ? W.L : W.K ?? W.L) ?? 1; if (n <= 0) return false;
    if (c.Z == null) { this.warn(`G${c.g} mangler ${dk}-dybde`, 'feil', false); return false; }
    const wd = { ...W }; delete wd[dk]; if (inW) delete wd[inW];
    for (let r = 0; r < Math.min(n, 1000); r++) {
      const sv = W[dk], si = inW && W[inW]; W[dk] = undefined; if (inW) W[inW] = undefined; const rc = this.tl_ && !this.g12 && rotW(); const t = target() || this.p.slice(); W[dk] = sv; if (inW) W[inW] = si;
      t[d] = this.p[d]; const at = z => { const q = t.slice(); q[d] = z; return q; };
      if (rc || Math.hypot(...t.map((v, i) => v - this.p[i])) > 1e-9) this.emit(0, [t]);
      this.emit(0, [at(c.R)]);
      const up = Math.sign(c.R - c.Z) || 1, gap = this.mod.unit === 20 ? 0.04 : 1;
      if (pk && c.Q > 0) {
        let z = c.R, g = 0; while (up * (z - c.Z) > 1e-9 && g++ < 500) { if (z !== c.R && pk === 2) this.emit(0, [at(z + up * gap)]); z = up * (z - c.Q * up - c.Z) < 0 ? c.Z : z - c.Q * up; this.emit(1, [at(z)]); if (up * (z - c.Z) > 1e-9) this.emit(0, [at(pk === 1 ? z + up * gap : c.R)]); }
      } else this.emit(gi === 84 || g0 === 74 || gi === 88 && la ? 4 : 1, [at(c.Z)]);
      if (c.P) this.time += c.P / 60000;
      if (gi === 84 || gi === 85 || gi === 89 || g0 === 74 || gi === 88 && la) this.emit(1, [at(c.R)]); else this.emit(0, [at(c.R)]);
      if (this.mod.ret === 98 && c.init !== c.R) this.emit(0, [at(c.init)]);
    }
    return true;
  }
  /* Dreiesykluser */
  contour(P, Q) {
    const f = this.top, a = f.p.labels.get(Math.round(P)), z = f.p.labels.get(Math.round(Q)); if (!a || !z) fail(`Finner ikke konturen N${fmt(P)}–N${fmt(Q)}`);
    const i0 = a.find(x => x >= f.pc) ?? a[0], i1 = z.find(x => x >= i0); if (i1 == null) fail(`N${fmt(Q)} må komme etter N${fmt(P)}`);
    const sv = { p: this.p.slice(), mod: { ...this.mod }, line: this.line, cur: this.cur, abc: this.abc.slice() }, cap = this.cap = [];
    this.mod.comp = 40;
    for (let i = i0; i <= i1; i++) { const b = f.ix.bl[i]; if (b.empty || b.bad || b.skip && this.opt.skip) continue; this.line = i; this.cur = b; for (const s of b.asg) this.set(s.r(this), s.e(this)); if (b.words.length) this.words(b.words); }
    this.cap = null; this.p = sv.p; this.mod = sv.mod; this.line = sv.line; this.cur = sv.cur; this.abc = sv.abc;
    if (!cap.length) fail('Konturen har ingen bevegelser');
    return { cap, i0, i1 };
  }
  turn(g, W, um) {
    const s = this.p.slice(), c = this.lc, pq = W.P != null && W.Q != null; let k;
    if (g === 70) { if (!pq) fail('G70 trenger P og Q'); k = this.contour(W.P, W.Q); for (const m of k.cap) this.emit(m.t, m.list, false, m.line); this.emit(0, [s]); this.skipTo(k); return; }
    if (g === 71 || g === 72) {
      if (!pq) { if (W.U != null || W.W != null) c.d = Math.abs(g === 71 ? W.U ?? W.W : W.W ?? W.U); if (W.R != null) c.e = W.R; return; }
      k = this.contour(W.P, W.Q); const D = Math.abs(W.D != null ? um('D') : c.d || 2), e = Math.abs(c.e ?? 0.5), au = (W.U || 0) / this.xs, aw = W.W || 0;
      const a = g === 71 ? 0 : 2, b = g === 71 ? 2 : 0, pl = []; for (const m of k.cap) for (const q of m.list) pl.push([q[0] + au, q[1], q[2] + aw]);
      const sg = pl[0][a] <= s[a] ? 1 : -1, bs = Math.sign(s[b] - pl[pl.length - 1][b]) || 1; // sg: retning fra konturen mot startpunktet
      let lim = Infinity; for (const q of pl) lim = Math.min(lim, q[a] * sg);
      if (D < 1e-6) fail(`G${g}: kuttdybden er 0`);
      const mk = (x, z) => { const q = [0, 0, 0]; q[a] = x * sg; q[b] = z; return q; };
      for (let lv = s[a] * sg - D, g2 = 0; lv > lim + 1e-6 && g2++ < 500; lv -= D) {
        let stop = null;
        for (let i = 0; i < pl.length; i++) { const x = pl[i][a] * sg; if (x >= lv - 1e-9) { if (i === 0) { stop = pl[0][b]; break; } const p0 = pl[i - 1], x0 = p0[a] * sg; stop = x === x0 ? p0[b] : p0[b] + (pl[i][b] - p0[b]) * (lv - x0) / (x - x0); break; } }
        if (stop == null) stop = pl[pl.length - 1][b];
        if ((s[b] - stop) * bs > 1e-6) { this.emit(0, [mk(lv, s[b])]); this.emit(1, [mk(lv, stop)]); this.emit(1, [mk(Math.min(lv + e, s[a] * sg), stop + e * bs)]); this.emit(0, [mk(Math.min(lv + e, s[a] * sg), s[b])]); }
      }
      let first = true; for (const m of k.cap) { this.emit(first ? 0 : Math.max(1, m.t), m.list.map(q => [q[0] + au, q[1], q[2] + aw]), false); first = false; }
      this.emit(0, [s]); this.skipTo(k); return;
    }
    if (g === 73) {
      if (!pq) { c.i = W.U || 0; c.k = W.W || 0; c.r = Math.max(1, Math.round(W.R || 1)); return; }
      k = this.contour(W.P, W.Q); const n = Math.min(200, c.r || 1);
      for (let j = n - 1; j >= 0; j--) { const t = n > 1 ? j / (n - 1) : 0, dx = (W.U || 0) / this.xs + (c.i || 0) * t, dz = (W.W || 0) + (c.k || 0) * t; for (const m of k.cap) this.emit(m.t, m.list.map(q => [q[0] + dx, q[1], q[2] + dz]), false); this.emit(0, [[s[0] + dx, 0, s[2] + dz]]); }
      this.emit(0, [s]); this.skipTo(k); return;
    }
    const X = W.X != null ? W.X / this.xs : W.U != null ? s[0] + W.U / this.xs : null, Z = W.Z != null ? W.Z : W.W != null ? s[2] + W.W : null;
    if (g === 74 || g === 75) {
      if (X == null && Z == null) { c.ret = W.R || 0.5; return; }
      const a = g === 74 ? 2 : 0, b = g === 74 ? 0 : 2, tg = [X ?? s[0], 0, Z ?? s[2]], pk = Math.abs(um(g === 74 ? 'Q' : 'P') || 0) || Math.abs(tg[a] - s[a]), sh = Math.abs(um(g === 74 ? 'P' : 'Q') || 0), da = Math.sign(tg[a] - s[a]) || -1, db = Math.sign(tg[b] - s[b]) || 1, e = c.ret || 0.5;
      for (let y = s[b], n = 0; n++ < 500;) {
        const at = v => { const q = [0, 0, 0]; q[a] = v; q[b] = y; return q; }; if (n > 1) this.emit(0, [at(s[a])]);
        for (let v = s[a], j = 0; (tg[a] - v) * da > 1e-9 && j++ < 500;) { v = (tg[a] - v) * da <= pk ? tg[a] : v + pk * da; this.emit(1, [at(v)]); if ((tg[a] - v) * da > 1e-9) this.emit(0, [at(v - e * da)]); }
        this.emit(0, [at(s[a])]); if (!sh || (tg[b] - y) * db <= 1e-9) break; y = (tg[b] - y) * db <= sh ? tg[b] : y + sh * db;
      }
      this.emit(0, [s]); return;
    }
    if (g === 76) {
      if (X == null && Z == null) { c.tm = Math.floor((W.P || 0) / 10000) || 1; c.tq = Math.abs(um('Q') || 0); c.tr = Math.abs(W.R || 0); return; }
      const h = Math.abs(W.K ?? um('P') ?? 0), d1 = Math.abs(W.D != null ? um('D') : um('Q') || h / 5), tp = W.R || 0, out = X <= s[0] ? 1 : -1; if (!h || !d1) fail('G76 trenger gjengedybde (P) og første kutt (Q)');
      const ds = []; for (let n = 1, d = 0; n < 100; n++) { let nx = Math.max(d1 * Math.sqrt(n), d + (c.tq || 0)); if (nx >= h - (c.tr || 0) - 1e-9) { ds.push(h - (c.tr || 0)); break; } ds.push(nx); d = nx; }
      for (let j = 0; j < (c.tm || 1); j++) ds.push(h);
      for (const d of ds) { const x = X + out * (h - d); this.emit(0, [[x + tp, 0, s[2]]]); this.emit(4, [[x, 0, Z]]); this.emit(0, [[s[0], 0, Z]]); this.emit(0, [s]); }
    }
  }
  skipTo(k) { const f = this.top; if (f.pc >= k.i0 && f.pc <= k.i1 + 1 || f.pc === k.i0) f.pc = k.i1 + 1; }
  /* Verdi av variabel på et tidspunkt i sporet */
  valueAt(key, t) { const h = this.hist.get(key); if (!h) return undefined; let a = 0, b = h.i.length; while (a < b) { const m = a + b >> 1; if (h.i[m] <= t) a = m + 1; else b = m; } return a ? h.x[a - 1] : undefined; }
  bounds(f) {
    const lo = [1e99, 1e99, 1e99], hi = [-1e99, -1e99, -1e99], all = this.steps.some(s => s.t > 0 && (!f || f(s)));
    for (const s of this.steps) { if (s.ref || all && s.t === 0 || f && !f(s)) continue; for (let i = s.a; i <= s.b; i++) for (let k = 0; k < 3; k++) { const v = this.pts[i * 3 + k]; if (v < lo[k]) lo[k] = v; if (v > hi[k]) hi[k] = v; } }
    return lo[0] > hi[0] ? null : { lo, hi };
  }
}

/* ---------- Analyse (navigasjon, kontroll, variabelbruk) ---------- */
function analyze(doc, docs) {
  const ix = index(doc), all = [ix, ...docs.filter(d => d.id !== doc.id).map(index)], items = [], probs = ix.probs.map(p => ({ ...p })), vars = new Map();
  const add = (k, line, title, sub = '', x) => items.push({ k, line, title, sub, ...x });
  const hasM6 = ix.bl.some(b => b.M.includes(6)), cmt = i => { for (const j of [i, i - 1, i + 1]) { const b = ix.bl[j]; if (b && b.cm.length && (j === i || b.words.length === 0 && b.o == null)) return b.cm.map(c => c.t.trim()).join(' '); } return ''; };
  const ctl = ctlOf(doc), isG361 = b => ctl === 'ntx' && (b.G.includes(361) || b.G.includes(362)), atc = ix.bl.some(b => isG361(b) || b.M.includes(6)), tid = i => { for (let j = i - 1; j > i - 14 && j >= 0; j--) { const c = ix.bl[j].cm[0]; if (c && /^\s*(TOOL|VERKT|T\d)/i.test(c.t)) return c.t.trim().replace(/^TOOL ID\s*\d+\s*:\s*/i, ''); if (ix.bl[j].M.includes(6)) break; } return ''; }; let lastT = 0, tSince = false, nextT = null;
  ix.progs.forEach(p => {
    for (const [n, l] of p.labels) if (l.length > 1) probs.push({ line: l[1], sev: 'advarsel', msg: `N${n} finnes flere steder (linje ${l.map(x => x + 1).join(', ')})` });
  });
  const ds = new Map(); ix.progs.forEach(p => { if (p.o != null) { if (ds.has(p.o)) probs.push({ line: p.start, sev: 'feil', msg: `${progName(p, ix)} er definert to ganger` }); ds.set(p.o, 1); } });
  const pr0 = i => { const p = progOf(ix, i); return p && p.par.has(i); }, miss = new Map();
  const cycK = b => b.G.some(g => g >= 73 && g <= 89 || g >= 283 && g <= 289);
  ix.bl.forEach((b, i) => {
    if (pr0(i)) return; for (const e of b.errs) probs.push({ line: i, sev: 'feil', msg: e.msg, s: e.s, e: e.e });
    if (b.empty && !b.cm.length) return; const w = L => b.words.find(x => x.L === L), pr = progOf(ix, i), tx = v => v && (v.v != null && !(v.L === 'T' && v.dec) ? fmt(v.v) : doc.lines[i].slice(v.s + 1, v.e));
    if (b.o != null) add('prog', i, progName({ o: b.o }, ix), b.cm.map(c => c.t.trim()).join(' '));
    const tc = isG361(b), Tw = b.words.filter(x => x.L === 'T'), T = tc || ctl === 'ntx' && b.G.some(g => g >= 43 && g < 44) ? undefined : Tw[0]; if (nextT && b.M.includes(6)) { if (!T) lastT = nextT; nextT = null; } if (T) { lastT = tx(T); tSince = true; }
    if (tc || b.M.includes(6) || !atc && T && !(doc.lathe && T.v >= 100 && T.v % 100 === 0) && T.v !== 0 && !b.G.some(g => g === 65 || g === 66)) {
      let S = null, F = null; for (let j = i; j < Math.min(pr ? pr.end : 1e9, i + 60); j++) { const q = ix.bl[j]; if (j > i && (q.M.includes(6) || isG361(q) || !atc && q.words.some(x => x.L === 'T'))) break; S = S || !(doc.lathe && q.G.includes(50) || isMaz(ctl) && q.G.includes(92)) && q.words.find(x => x.L === 'S'); F = F || q.words.find(x => x.L === 'F'); if (S && F) break; }
      if ((tc || b.M.includes(6)) && Tw.length > 1) nextT = tx(Tw[1]);
      const bw = w('B'), dw = w('D'), ex = tc ? 'B' + (bw ? tx(bw) : '-90') + (dw && dw.v ? `, dreieverktøy ${dw.v}` : ', roterende') : '', nm = doc.lathe && !(ctl === 'ntx' && atc) && T && T.v >= 100 && !T.dec ? 'T' + String(T.v).padStart(4, '0') : 'T' + lastT;
      if (tc && !tSince) probs.push({ line: i, sev: 'advarsel', msg: 'G361 uten T siden forrige skifte: samme verktøy blir stående' }); tSince = false;
      add('tool', i, nm, [cmt(i) || tid(i) || (tc && i > 0 && ix.bl[i - 1].cm.length ? ix.bl[i - 1].cm[0].t.trim() : ''), ex].filter(Boolean).join(', '), { S: S && S.v, F: F && F.v, tn: doc.lathe && +lastT >= 100 ? Math.floor(lastT / 100) : +lastT });
    }
    for (const m of b.M) if (isWait(m, ctl)) add('wait', i, 'M' + m, 'Ventekode');
    if (ctl === 'qt') for (const m of b.M) { const t = (doc.tail || []).find(x => x[0] === m); if (t) add('tail', i, 'M' + m + (t[1] ? ' bakdokke frem' : ' bakdokke tilbake'), doc.lines[i].trim()); }
    if (ctl === 'maz' && b.words.length === 1 && b.words[0].L === 'P' && !b.G.length) add('wait', i, 'P' + tx(b.words[0]), 'Ventekode');
    if (b.G.includes(109)) add('wait', i, 'G109 L' + tx(w('L')), w('L') && w('L').v === 2 ? 'Nedre revolver' : 'Øvre verktøyspindel');
    if (isMT(ctl)) {
      if (b.G.includes(10.9) && b.words.length > 2) probs.push({ line: i, sev: 'advarsel', msg: 'G10.9 må stå alene i blokken' });
      for (const g of b.G) if (g >= 68.1 && g <= 68.3) add('wcs', i, 'G' + g, doc.lines[i].trim());
    }
    if (ctl === 'ntx') {
      if (b.G.includes(43) && b.words.some(x => !'GHETBKDN'.includes(x.L))) probs.push({ line: i, sev: 'advarsel', msg: 'G43 H må stå alene i blokken på NTX (alarm PS0127)' });
      if (tc) for (const x of b.words) if (x.L !== 'G' && x.v && !x.dec) probs.push({ line: i, sev: 'advarsel', msg: `G361: ${x.L}${x.v} mangler desimalpunkt` });
    }
    if (b.n != null) add('n', i, 'N' + b.n, doc.lines[i].slice(b.nAt[1]).trim());
    if (b.M.includes(0) || b.M.includes(1)) add('stop', i, b.M.includes(0) ? 'M00 stopp' : 'M01 valgfri stopp', b.cm.map(c => c.t).join(' '));
    if (b.M.includes(30) || b.M.includes(2)) add('stop', i, 'M' + (b.M.includes(30) ? 30 : '02') + ' programslutt');
    const pw = w('P'), call = b.G.find(g => g === 65 || g === 66) || (b.M.includes(98) ? 'M98' : null);
    if (call && pw) { add('call', i, (call === 'M98' ? 'M98' : 'G' + call) + ' → O' + String(tx(pw)).padStart(4, '0'), doc.lines[i].trim()); if (pw.v != null && !findProg(all, pw.v, ix) && !(call === 'M98' && pw.v >= 10000 && findProg(all, pw.v % 10000, ix))) { const k = String(pw.v).padStart(4, '0'); miss.has(k) ? miss.get(k).push(i) : miss.set(k, [i]); } }
    const sq = b.M.includes(98) && !pw && (w('H') || w('Q')); if (b.M.includes(98) && !pw && !sq) probs.push({ line: i, sev: 'feil', msg: 'M98 mangler P eller H' });
    if (sq) { add('call', i, 'M98 → N' + tx(sq), doc.lines[i].trim()); if (sq.v != null && pr && !pr.labels.has(sq.v)) probs.push({ line: i, sev: 'feil', msg: `M98 H${sq.v}: N${sq.v} finnes ikke i programmet` }); }
    for (const g of b.G) if (g >= 54 && g <= 59 || g === 54.1) add('wcs', i, 'G' + g + (g === 54.1 && pw ? ' P' + tx(pw) : ''), doc.lines[i].trim());
    const op = b.empty && b.cm.length && /^\s*(?:OPERATION|OPERASJON|OP)\.?\s*(\d+)\s*[:.-]?\s*(.*)$/i.exec(b.cm[0].t); if (op) { const x = []; for (let j = i + 1; j < i + 7 && ix.bl[j] && ix.bl[j].cm.length && ix.bl[j].empty && x.length < 2; j++) { const t = ix.bl[j].cm[0].t.trim(); if (!/^(CS#|MAIN SPINDLE|2ND SPINDLE)/i.test(t)) x.push(t.replace(/^TOOL ID\s*/i, 'T')); } add('op', i, 'OP ' + op[1] + ' ' + op[2].trim(), x.join(', ')); }
    if (b.cm.length && b.empty) add('cm', i, b.cm.map(c => c.t.trim()).join(' '));
    if (b.goto) { add('jump', i, 'GOTO ' + (b.goto.v != null ? b.goto.v : '(beregnet)'), doc.lines[i].trim()); if (b.goto.v != null && pr && !pr.labels.has(b.goto.v)) probs.push({ line: i, sev: 'feil', msg: `GOTO ${b.goto.v}: N${b.goto.v} finnes ikke i programmet` }); }
    if (b.while) add('jump', i, 'DO' + b.do, doc.lines[i].trim());
    const cy = !isMT(ctl) && !b.G.some(g => [4, 10, 10.9, 109, 361, 362, 270, 271, 272, 273, 274, 275, 276, 43, 43.4, 68.1, 68.2, 92, 65, 66, 70, 71, 72, 73, 74, 75, 76].includes(g));
    if (cy) for (const x of b.words) if (x.v != null && !x.dec && x.v !== 0 && 'XYZUVWIJKR'.includes(x.L) && !(x.L === 'K' && cycK(b)) && !(x.L === 'R' && isMaz(ctl) && b.M.length)) { probs.push({ line: i, sev: 'advarsel', msg: `${x.L}${x.v} mangler desimalpunkt – kan bli ${x.v / 1000} på maskinen`, s: x.s, e: x.e }); }
    if (/(?<![A-Z])[GMTNXYZ]O(?=[\d.\s]|$)/i.test(strip(doc.lines[i]).code)) probs.push({ line: i, sev: 'advarsel', msg: 'Bokstaven O brukt der null (0) er ventet?' });
    for (const r of b.refs) {
      const loc = typeof r.n === 'number' && r.n >= 1 && r.n <= 33, key = loc && pr ? progName(pr, ix) + '#' + r.n : typeof r.n === 'number' ? '#' + r.n : '#<' + r.n + '>';
      let v = vars.get(key); if (!v) vars.set(key, v = { key, n: r.n, uses: [], prog: loc && pr ? progName(pr, ix) : null, note: '' });
      v.uses.push({ line: i, w: r.w }); if (r.w && !v.note && b.cm.length) v.note = b.cm[0].t.trim();
    }
  });
  for (const [k, l] of miss) probs.push({ line: l[0], sev: 'info', msg: `Programmet O${k} er ikke åpnet. Kalles på linje ${l.slice(0, 12).map(x => x + 1).join(', ')}${l.length > 12 ? ' …' : ''}` });
  const pc = doc.lines.map((t, i) => /^\s*%/.test(t) ? i : -1).filter(i => i >= 0);
  if (!isMaz(ctl) && pc.length === 1) probs.push({ line: 0, sev: 'info', msg: 'Bare ett %-tegn – filer til styringen har normalt % først og sist' });
  if (pc.length >= 2) { const e = pc[1], j = doc.lines.findIndex((t, i) => i > e && !/^\s*%?\s*$/.test(t)); if (j > 0) probs.push({ line: j, sev: 'advarsel', msg: `Koden etter % på linje ${e + 1} blir normalt ikke lest inn i styringen` }); }
  return { ix, items, probs, vars };
}

/* ---------- Differanse ---------- */
function normLine(t, o) { let s = strip(t), r = o.cm ? s.code : t; if (o.n) r = r.replace(/^(\s*\/?\d?\s*)N\s*\d+/i, '$1'); if (o.ws) r = r.replace(/\s+/g, ''); return o.up ? r.toUpperCase() : r; }
function diff(a, b) { // returnerer blokker [a0,a1,b0,b1] som er ulike
  const out = [], push = (a0, a1, b0, b1) => { if (a0 === a1 && b0 === b1) return; const l = out[out.length - 1]; if (l && l[1] === a0 && l[3] === b0) { l[1] = a1; l[3] = b1; } else out.push([a0, a1, b0, b1]); };
  (function rec(a0, a1, b0, b1, d) {
    while (a0 < a1 && b0 < b1 && a[a0] === b[b0]) { a0++; b0++; } let t = 0; while (a0 < a1 && b0 < b1 && a[a1 - 1] === b[b1 - 1]) { a1--; b1--; t++; }
    if (a0 === a1 || b0 === b1) return push(a0, a1, b0, b1);
    if ((a1 - a0) + (b1 - b0) < 1200 || d > 40) return myers(a0, a1, b0, b1);
    const ca = new Map(), cb = new Map(); for (let i = a0; i < a1; i++) ca.set(a[i], ca.has(a[i]) ? -1 : i); for (let i = b0; i < b1; i++) cb.set(b[i], cb.has(b[i]) ? -1 : i);
    const pr = []; for (const [k, i] of ca) if (i >= 0 && cb.get(k) >= 0) pr.push([i, cb.get(k)]); if (!pr.length) return myers(a0, a1, b0, b1);
    const tails = [], prev = []; pr.forEach((p, i) => { let l = 0, h = tails.length; while (l < h) { const m = l + h >> 1; if (pr[tails[m]][1] < p[1]) l = m + 1; else h = m; } prev[i] = l ? tails[l - 1] : -1; tails[l] = i; });
    const seq = []; for (let i = tails[tails.length - 1]; i >= 0; i = prev[i]) seq.push(pr[i]); seq.reverse(); let x = a0, y = b0; for (const [i, j] of seq) { rec(x, i, y, j, d + 1); x = i + 1; y = j + 1; } rec(x, a1, y, b1, d + 1);
  })(0, a.length, 0, b.length, 0);
  function myers(a0, a1, b0, b1) {
    const n = a1 - a0, m = b1 - b0, max = Math.min(n + m, 3000), V = new Map([[1, 0]]), tr = []; let D = -1;
    outer: for (let d = 0; d <= max; d++) { const c = new Map(); for (let k = -d; k <= d; k += 2) { let x = k === -d || k !== d && (V.get(k - 1) ?? -1) < (V.get(k + 1) ?? -1) ? V.get(k + 1) : V.get(k - 1) + 1, y = x - k; while (x < n && y < m && a[a0 + x] === b[b0 + y]) { x++; y++; } V.set(k, x); c.set(k, x); if (x >= n && y >= m) { tr.push(c); D = d; break outer; } } tr.push(c); if (d * d > 4e6) break; }
    if (D < 0) return push(a0, a1, b0, b1);
    const ed = []; let x = n, y = m; for (let d = D; d > 0; d--) { const k = x - y, c = tr[d - 1], pk = k === -d || k !== d && (c.get(k - 1) ?? -1) < (c.get(k + 1) ?? -1) ? k + 1 : k - 1, px = c.get(pk), py = px - pk; ed.push(pk === k + 1 ? [px, px, py, py + 1] : [px, px + 1, py, py]); x = px; y = py; }
    ed.reverse().forEach(e => push(a0 + e[0], a0 + e[1], b0 + e[2], b0 + e[3]));
  }
  return out;
}

/* ---------- Tekstoperasjoner ---------- */
const onCode = (t, f) => { const s = strip(t); let o = '', i = 0; for (const c of s.cm) { o += f(t.slice(i, c.s)) + t.slice(c.s, c.e); i = c.e; } return o + f(t.slice(i)); };
const ops = {
  unnumber: ls => ls.map(t => t.replace(/^(\s*(?:\/\d?\s*)?)N\s*\d+\s*/i, '$1')),
  renumber(ls, start, step, mode) { // mode: alle | fins | verktoy
    const ix = index({ id: 0, name: '', lines: ls }), out = ls.slice(); let n = start, hop = 0;
    const maps = new Map(); ix.progs.forEach(p => {
      const mp = new Map(), used = new Set(), refd = new Set(); for (let i = p.start; i < p.end; i++) { const b = ix.bl[i]; if (b.goto && b.goto.v != null) refd.add(b.goto.v); for (const L of ['P', 'Q']) { const w = b.words.find(w => w.L === L); if (w && w.v != null && (b.G.some(g => g >= 70 && g <= 73) || L === 'P' && (b.M.includes(99) || b.M.includes(97)))) refd.add(w.v); } }
      n = start; for (let i = p.start; i < p.end; i++) {
        const b = ix.bl[i]; if (b.empty || b.o != null || /^\s*%/.test(ls[i])) continue;
        const tc = b.M.includes(6), keep = b.n != null && refd.has(b.n);
        if (mode === 'alle' || mode === 'fins' && b.n != null || mode === 'verktoy' && (tc || keep)) { if (b.n != null && !mp.has(b.n)) mp.set(b.n, n); out[i] = out[i].replace(/^(\s*(?:\/\d?\s*)?)(?:N\s*\d+\s*)?/i, `$1N${n} `); n += step; }
        else if (mode === 'verktoy' && b.n != null) out[i] = ops.unnumber([out[i]])[0];
      } maps.set(p, mp);
    });
    ix.progs.forEach(p => { const mp = maps.get(p); for (let i = p.start; i < p.end; i++) { const b = ix.bl[i], rep = L => { out[i] = onCode(out[i], c => c.replace(new RegExp(L + '\\s*(\\d+)(?![.\\d])', 'i'), (m, v) => mp.has(+v) ? (hop++, L + mp.get(+v)) : m)); };
      if (b.goto && b.goto.v != null) out[i] = onCode(out[i], c => c.replace(/GOTO\s*(\d+)/i, (m, v) => mp.has(+v) ? (hop++, 'GOTO' + mp.get(+v)) : m)); else if (b.G.some(g => g >= 70 && g <= 73) && b.words.some(w => w.L === 'P') && b.words.some(w => w.L === 'Q')) { rep('P'); rep('Q'); } else if (b.M.includes(99) || b.M.includes(97)) rep('P'); } });
    return { lines: out, hop };
  },
  spaces: ls => ls.map(t => onCode(t, c => /GOTO|IF|WHILE|DO\d|END|#.*=|\[|DPRNT|POPEN|PCLOS|SETVN/i.test(c) ? c : c.replace(/\s+/g, '').replace(/(?<=[\d.])(?=[A-Z])/gi, ' ') + (/\s$/.test(c) ? ' ' : '')).trimEnd()),
  nospaces: ls => ls.map(t => onCode(t, c => c.replace(/\s+/g, ''))),
  upper: ls => ls.map(t => t.toUpperCase()),
  nocomments: ls => ls.map(t => [t, strip(t).code.trimEnd()]).filter(([t, c]) => c || !t.trim()).map(x => x[1]),
  noblank: ls => ls.filter(t => t.trim()),
  // Endre tallverdier for en adresse
  values(ls, L, op, val, calc, from = 0, to = ls.length - 1) {
    let inc = false, n = 0, skip = 0; const axis = 'XYZUVWABCIJKR'.includes(L);
    const out = ls.map((t, i) => {
      const b = parse(t); if (b.G.includes(91)) inc = true; if (b.G.includes(90)) inc = false;
      if (i < from || i > to) return t;
      const w = b.words.filter(w => w.L === L); if (!w.length) return t;
      if (axis && b.G.some(g => [4, 10, 28, 30, 53, 65, 66, 92].includes(g)) || op === '+' && axis && inc || w.some(x => x.dyn) ) { skip++; return t; }
      let r = t; for (const x of w.slice().reverse()) { const raw = t.slice(x.s + 1, x.e), base = axis && !x.dec && !calc ? x.v / 1000 : x.v, nv = op === '+' ? base + val : op === '*' ? base * val : val; let s = String(+nv.toFixed(4)); if (/e/.test(s)) s = '0'; if ((axis || x.dec) && !s.includes('.')) s += '.'; r = r.slice(0, x.s + 1) + s + r.slice(x.e); n++; }
      return r;
    });
    return { lines: out, n, skip };
  }
};
const api = { parse, strip, cmEnd, index, analyze, Machine, diff, normLine, ops, onCode, fmt, detectLathe, detect, isMT, ctlOf, norm, waits, progOf, progName, FUNCS, CMP, ARG, ARGN };
if (typeof module !== 'undefined' && module.exports) module.exports = api; else root.NC = api;
})(typeof self !== 'undefined' ? self : this);
