/* Baneplott på canvas: XY, ZX, YZ, 3D eller alle fire */
class Plot {
  constructor(box, cb) { this.box = box; this.cb = cb; this.vs = []; this.m = null; this.pos = 0; this.hl = []; this.rap = true; this.col = 't'; this.yaw = -0.6; this.pitch = 0.95; this.ro = new ResizeObserver(() => this.vs.forEach(v => this.size(v))); this.lathe = false; this.flt = null; this.fd = null; this.ver = 0; this.useGL = true; }
  get gpu() { return this.vs.some(v => v.gl); }
  layout(mode) {
    this.mode = mode; this.ro.disconnect(); (this.vs || []).forEach(v => v.gl && v.gl.free()); this.box.innerHTML = ''; this.box.className = mode === '4' ? 'q' : '';
    this.vs = (mode === '4' ? ['XY', '3D', 'ZX', 'YZ'] : [mode]).map(ax => { const d = document.createElement('div'), c = document.createElement('canvas'), b = document.createElement('b'), base = document.createElement('canvas'), done = document.createElement('canvas'); b.textContent = ax; base.style.pointerEvents = done.style.pointerEvents = 'none'; d.append(base, done, c, b); this.box.append(d); let gl = null; if (this.useGL) try { const x = done.getContext('webgl2', { premultipliedAlpha: false, antialias: true }); if (x) gl = mkGL(x); } catch (e) { console.warn('WebGL', e); } const v = { ax, c, d, g: c.getContext('2d'), s: 1, x: 0, y: 0, base, done, w: 0, h: 0, fit: true, gl }; if (gl) done.addEventListener('webglcontextlost', e => { e.preventDefault(); this.useGL = false; setTimeout(() => this.layout(this.mode)); }); this.bind(v); return v; });
    this.vs.forEach(v => { this.size(v); this.ro.observe(v.d); });
  }
  colors() { const cs = getComputedStyle(document.documentElement), p = document.createElement('i'); document.body.append(p); const f = v => { p.style.color = `var(${v})`; return getComputedStyle(p).color; }; this.c = { 0: f('--rap'), 1: f('--feed'), 2: f('--arc'), 4: f('--thr'), ink: f('--ink'), stock: f('--stock'), stockE: f('--stockE'), lim: f('--lim'), ln: f('--ln'), mut: f('--mut'), acc: f('--acc'), bg: f('--bg') }; p.remove(); }
  mat(v) {
    if (v.ax === 'XY') return [[1, 0, 0], [0, 1, 0]]; if (v.ax === 'YZ') return [[0, 1, 0], [0, 0, 1]]; if (v.ax === 'ZX') return this.lathe ? [[0, 0, 1], [1, 0, 0]] : [[1, 0, 0], [0, 0, 1]];
    const c = Math.cos(this.yaw), s = Math.sin(this.yaw), p = Math.sin(this.pitch), q = Math.cos(this.pitch); return this.lathe ? [[0, s, c], [q, -c * p, s * p]] : [[c, -s, 0], [s * p, c * p, q]];
  }
  size(v) { const r = v.d.getBoundingClientRect(), k = devicePixelRatio || 1; v.w = r.width; v.h = r.height; if (!v.w || !v.h) return; for (const c of [v.c, v.base, v.done]) { c.width = Math.round(v.w * k); c.height = Math.round(v.h * k); } v.k = k; if (v.fit) this.fitV(v); this.redraw(v); }
  set(m, lathe) { const first = !this.m || lathe !== this.lathe; this.m = m; this.lathe = lathe; this.bb = m.bounds(this.flt); this.pos = m.steps.length; this.ver++; this.gd = this.vs.some(v => v.gl) ? glData(m) : null; this.vs.forEach(v => { if (v.fit || first) this.fitV(v); this.redraw(v); }); }
  fitV(v) {
    v.fit = true; const sb = this.stockBB(), bb = this.bb && sb ? { lo: this.bb.lo.map((x, k) => Math.min(x, sb.lo[k])), hi: this.bb.hi.map((x, k) => Math.max(x, sb.hi[k])) } : this.bb || sb; if (!bb) { v.s = 1; v.x = v.w / 2; v.y = v.h / 2; return; } const M = this.mat(v), { lo, hi } = bb; let a0 = 1e99, a1 = -1e99, b0 = 1e99, b1 = -1e99;
    for (let i = 0; i < 8; i++) { const p = [i & 1 ? hi[0] : lo[0], i & 2 ? hi[1] : lo[1], i & 4 ? hi[2] : lo[2]], a = dot(M[0], p), b = dot(M[1], p); a0 = Math.min(a0, a); a1 = Math.max(a1, a); b0 = Math.min(b0, b); b1 = Math.max(b1, b); }
    const pad = Math.min(46, v.w * .12); v.s = Math.min((v.w - 2 * pad) / Math.max(a1 - a0, 1e-3), (v.h - 2 * pad) / Math.max(b1 - b0, 1e-3)); if (!(v.s > 0)) v.s = 1; v.s = Math.min(v.s, 1e4); v.x = v.w / 2 - (a0 + a1) / 2 * v.s; v.y = v.h / 2 + (b0 + b1) / 2 * v.s;
  }
  filter(f, fd) { this.flt = f; this.fd = fd || null; if (this.m) this.bb = this.m.bounds(f); this.vs.forEach(v => { this.fitV(v); this.redraw(v); }); }
  fit() { this.vs.forEach(v => { this.fitV(v); this.redraw(v); }); }
  refresh() { this.c = null; this.vs.forEach(v => this.redraw(v)); }
  path(v, g, from, to, faint) {
    const m = this.m, P = m.pts, M = this.mat(v), [a, b, c] = M[0], [d, e, f] = M[1], s = v.s, ox = v.x, oy = v.y, st = m.steps, groups = new Map();
    for (let i = from; i < to; i++) { const q = st[i]; if (q.t === 0 && !this.rap || this.flt && !this.flt(q)) continue; const k = q.lim ? 'L' : q.t === 0 ? 'r' : this.col === 'T' ? 'T' + q.T : q.t === 3 ? 2 : q.t; let l = groups.get(k); if (!l) groups.set(k, l = []); l.push(q); }
    g.setTransform(v.k, 0, 0, v.k, 0, 0); g.lineJoin = 'round'; g.globalAlpha = faint ? .22 : 1;
    for (const [k, l] of groups) {
      g.strokeStyle = k === 'L' ? this.c.lim : k === 'r' ? this.c[0] : typeof k === 'string' ? tcol(+k.slice(1)) : this.c[k]; g.lineWidth = k === 'r' ? 1 : 1.6; g.setLineDash(k === 'r' ? [5, 4] : []);
      let n = 0, lx = NaN, ly = NaN; g.beginPath();
      for (const q of l) for (let j = q.a; j <= q.b; j++) {
        const x3 = P[j * 3], y3 = P[j * 3 + 1], z3 = P[j * 3 + 2], x = ox + (a * x3 + b * y3 + c * z3) * s, y = oy - (d * x3 + e * y3 + f * z3) * s;
        if (j === q.a) { if (Math.abs(x - lx) > .01 || Math.abs(y - ly) > .01 || lx !== lx) { g.moveTo(x, y); lx = x; ly = y; } continue; }
        if (Math.abs(x - lx) < .35 && Math.abs(y - ly) < .35 && j < q.b) continue;
        g.lineTo(x, y); lx = x; ly = y; if (++n > 3000) { g.stroke(); g.beginPath(); g.moveTo(x, y); n = 0; }
      }
      g.stroke();
    }
    g.setLineDash([]); g.globalAlpha = 1;
  }
  redraw(v) { if (!v.w) return; if (!this.c) this.colors(); v.drawn = -1; this.grid(v); if (v.gl) return this.paint(v); if (this.m && this.pos < this.m.steps.length) this.path(v, v.base.getContext('2d'), 0, this.m.steps.length, true); this.paint(v); }
  // Emne: { t: 'cyl', d, id, l, z } (sylinder langs Z, forkant i z) eller { t: 'box', x0, x1, y0, y1, z0, z1 }
  stockPts() {
    const s = this.stock; if (!s) return null;
    if (s.t === 'cyl') { const R = s.d / 2, ri = (s.id || 0) / 2, z1 = s.z, z0 = s.z - s.l, ring = (r, z) => Array.from({ length: 49 }, (_, i) => [r * Math.cos(i / 48 * 2 * Math.PI), r * Math.sin(i / 48 * 2 * Math.PI), z]); return { o: [ring(R, z1), ring(R, z0)], i: ri > 0 ? [ring(ri, z1), ring(ri, z0)] : null, lines: [0, 12, 24, 36].map(k => [ring(R, z1)[k], ring(R, z0)[k]]) }; }
    const c = [0, 1, 2, 3, 4, 5, 6, 7].map(i => [i & 1 ? s.x1 : s.x0, i & 2 ? s.y1 : s.y0, i & 4 ? s.z1 : s.z0]), e = [[0, 1], [2, 3], [4, 5], [6, 7], [0, 2], [1, 3], [4, 6], [5, 7], [0, 4], [1, 5], [2, 6], [3, 7]];
    return { o: [c], i: null, lines: e.map(([a, b]) => [c[a], c[b]]) };
  }
  stockBB() { const p = this.stockPts(); if (!p) return null; const lo = [1e99, 1e99, 1e99], hi = [-1e99, -1e99, -1e99]; for (const r of p.o) for (const q of r) for (let k = 0; k < 3; k++) { lo[k] = Math.min(lo[k], q[k]); hi[k] = Math.max(hi[k], q[k]); } return { lo, hi }; }
  drawStock(v, g) {
    const p = this.stockPts(); if (!p) return; const M = this.mat(v), P = q => [v.x + dot(M[0], q) * v.s, v.y - dot(M[1], q) * v.s];
    const hull = pts => { pts = pts.map(P).sort((a, b) => a[0] - b[0] || a[1] - b[1]); const cr = (o, a, b) => (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]), lo = [], up = []; for (const q of pts) { while (lo.length > 1 && cr(lo[lo.length - 2], lo[lo.length - 1], q) <= 0) lo.pop(); lo.push(q); } for (const q of pts.slice().reverse()) { while (up.length > 1 && cr(up[up.length - 2], up[up.length - 1], q) <= 0) up.pop(); up.push(q); } return lo.slice(0, -1).concat(up.slice(0, -1)); };
    const path = (l, close) => { g.beginPath(); l.forEach((q, i) => i ? g.lineTo(...q) : g.moveTo(...q)); if (close) g.closePath(); };
    g.save(); const h = hull(p.o.flat()); path(h, 1); g.fillStyle = this.c.stock; g.fill(); g.strokeStyle = this.c.stockE; g.lineWidth = 1.2; g.stroke();
    if (p.i) { const hi = hull(p.i.flat()); path(hi, 1); g.fillStyle = this.c.bg; g.globalAlpha = .7; g.fill(); g.globalAlpha = 1; g.setLineDash([4, 3]); g.stroke(); g.setLineDash([]); }
    if (v.ax === '3D') { g.globalAlpha = .7; for (const r of p.o) { path(r.map(P)); g.stroke(); } for (const [a, b] of p.lines) { path([P(a), P(b)]); g.stroke(); } }
    g.restore();
  }
  drawLim(v, g) {
    const L = this.lim; if (!L) return; const M = this.mat(v), P = q => [v.x + dot(M[0], q) * v.s, v.y - dot(M[1], q) * v.s]; g.save(); g.strokeStyle = g.fillStyle = this.c.lim; g.lineWidth = 1.5; g.setLineDash([10, 4, 2, 4]); g.font = '600 13px Barlow, sans-serif';
    const pos = (i, val) => L.m ? val / (i ? 1 : L.xs) + L.hm[i] : val / (i ? 1 : L.xs), side = v.ax === 'XY' || v.ax === '3D';
    for (const [i, k] of [[0, 'X'], [1, 'Y']]) { const b = L[k.toLowerCase()]; if (!b) continue;
      b.forEach((val, j) => { if (val == null) return; const c = pos(i, val), t = k + (j ? ' maks' : ' min');
        if (L.xs > 1 && i === 0 && side) { if (c <= 0) return; const z = this.bb ? this.bb.hi[2] : 0; g.beginPath(); for (let a = 0; a <= 96; a++) { const q = P([c * Math.cos(a / 48 * Math.PI), c * Math.sin(a / 48 * Math.PI), z]); a ? g.lineTo(...q) : g.moveTo(...q); } g.stroke(); const q = P([c * .707, c * .707, z]); g.fillText(t, q[0] + 4, q[1] - 4); return; }
        if (v.ax === '3D' || L.xs > 1 && i === 1 && v.ax === 'XY') return;
        if (M[0][i] === 1) { const x = v.x + c * v.s; g.beginPath(); g.moveTo(x, 0); g.lineTo(x, v.h); g.stroke(); g.fillText(t, x + 4, 34); }
        else if (M[1][i] === 1) { const y = v.y - c * v.s; g.beginPath(); g.moveTo(0, y); g.lineTo(v.w, y); g.stroke(); g.fillText(t, v.w - 70, y - 4); } }); }
    g.restore();
  }
  grid(v) {
    const g = v.base.getContext('2d'); g.setTransform(1, 0, 0, 1, 0, 0); g.clearRect(0, 0, v.base.width, v.base.height); g.setTransform(v.k, 0, 0, v.k, 0, 0); g.font = '13px Barlow, sans-serif';
    const P3 = p => { const M = this.mat(v); return [v.x + dot(M[0], p) * v.s, v.y - dot(M[1], p) * v.s]; };
    if (v.ax !== '3D') {
      const raw = 70 / v.s, e = Math.pow(10, Math.floor(Math.log10(raw))), st = [1, 2, 5, 10].map(k => k * e).find(k => k >= raw), names = v.ax === 'XY' ? 'XY' : v.ax === 'YZ' ? 'YZ' : this.lathe ? 'ZX' : 'XZ';
      g.lineWidth = 1; g.strokeStyle = this.c.ln; g.fillStyle = this.c.mut; g.globalAlpha = .7; g.beginPath(); const tx = [];
      for (let i = Math.ceil(-v.x / v.s / st); i * st * v.s + v.x < v.w; i++) { const x = Math.round(v.x + i * st * v.s) + .5; g.moveTo(x, 0); g.lineTo(x, v.h); tx.push([fx(i * st), x + 3, v.h - 5, x > 24 && x < v.w - 50]); }
      const dm = this.lathe && v.ax === 'ZX' ? 2 : 1;
      for (let i = Math.ceil((v.y - v.h) / v.s / st); v.y - i * st * v.s > 0; i++) { const y = Math.round(v.y - i * st * v.s) + .5; g.moveTo(0, y); g.lineTo(v.w, y); tx.push([(dm > 1 ? 'ø' : '') + fx(i * st * dm), 4, y - 3, y > 42 && y < v.h - 22]); }
      g.stroke(); g.globalAlpha = 1; for (const [t, x, y, ok] of tx) if (ok) g.fillText(t, x, y);
      g.strokeStyle = this.c.mut; g.lineWidth = 1.2; g.beginPath(); g.moveTo(v.x, 0); g.lineTo(v.x, v.h); g.moveTo(0, v.y); g.lineTo(v.w, v.y); if (this.lathe && v.ax === 'ZX') g.setLineDash([14, 4, 3, 4]); g.stroke(); g.setLineDash([]);
      g.fillStyle = this.c.ink; g.font = '600 14px Barlow, sans-serif'; g.fillText(names[0] + '+', v.w - 24, Math.max(16, Math.min(v.h - 24, v.y - 6))); g.fillText(names[1] + '+', Math.max(40, Math.min(v.w - 26, v.x + 6)), 18);
    } else {
      const L = this.bb ? Math.max(...this.bb.hi.map((h, i) => h - this.bb.lo[i])) * .22 || 10 : 10, o = P3([0, 0, 0]); g.lineWidth = 2; g.font = '600 14px Barlow, sans-serif';
      [['X', [L, 0, 0], this.c.acc], ['Y', [0, L, 0], this.c[2]], ['Z', [0, 0, L], this.c[1]]].forEach(([n, p, c]) => { const q = P3(p); g.strokeStyle = g.fillStyle = c; g.beginPath(); g.moveTo(...o); g.lineTo(...q); g.stroke(); g.fillText(n, q[0] + 4, q[1] - 3); });
    }
    g.setTransform(v.k, 0, 0, v.k, 0, 0); this.drawStock(v, g); this.drawLim(v, g);
  }
  setPos(n) { const was = this.pos, N = this.m ? this.m.steps.length : 0; this.pos = n; this.vs.forEach(v => { if ((was < N) !== (n < N) && !v.gl) this.redraw(v); else this.paint(v); }); }
  paint(v) {
    if (!v.w) return; const m = this.m, g = v.g, dg = v.done.getContext('2d');
    if (v.gl) { if (m) { if (!this.gd) this.gd = glData(m); v.gl.load(this.gd, this.ver); } else v.gl.n = 0; v.gl.draw(this, v); }
    else if (m) { if (v.drawn < 0 || v.drawn > this.pos) { dg.setTransform(1, 0, 0, 1, 0, 0); dg.clearRect(0, 0, v.done.width, v.done.height); v.drawn = 0; } if (v.drawn < this.pos) { this.path(v, dg, v.drawn, this.pos, false); v.drawn = this.pos; } }
    g.setTransform(1, 0, 0, 1, 0, 0); g.clearRect(0, 0, v.c.width, v.c.height); if (!m) return;
    const M = this.mat(v), P = m.pts; g.setTransform(v.k, 0, 0, v.k, 0, 0); g.strokeStyle = this.c.ink; g.lineWidth = 4; g.globalAlpha = .75; g.beginPath();
    for (const i of this.hl) { const q = m.steps[i]; if (q) for (let j = q.a; j <= q.b; j++) { const p = [P[j * 3], P[j * 3 + 1], P[j * 3 + 2]], x = v.x + dot(M[0], p) * v.s, y = v.y - dot(M[1], p) * v.s; j === q.a ? g.moveTo(x, y) : g.lineTo(x, y); } } g.stroke(); g.globalAlpha = 1;
    const q = m.steps[this.pos - 1]; if (q) { const j = q.b * 3, p = [P[j], P[j + 1], P[j + 2]], x = v.x + dot(M[0], p) * v.s, y = v.y - dot(M[1], p) * v.s; if (q.v) { const dx = dot(M[0], q.v) * 46, dy = -dot(M[1], q.v) * 46; g.lineCap = 'round'; for (const [c, w] of [[this.c.bg, 9], [this.c.mut, 6]]) { g.strokeStyle = c; g.lineWidth = w; g.beginPath(); g.moveTo(x, y); g.lineTo(x + dx, y + dy); g.stroke(); } g.lineCap = 'butt'; } g.fillStyle = this.c.acc; g.strokeStyle = this.c.bg; g.lineWidth = 2; g.beginPath(); g.arc(x, y, 6, 0, 7); g.fill(); g.stroke(); }
  }
  pick(v, x, y) {
    const m = this.m; if (!m) return -1; const M = this.mat(v), P = m.pts; let best = 9, r = -1;
    for (let i = this.pos - 1; i >= 0; i--) { const q = m.steps[i]; if (q.t === 0 && !this.rap || this.flt && !this.flt(q)) continue; let px, py; for (let j = q.a; j <= q.b; j++) { const p = [P[j * 3], P[j * 3 + 1], P[j * 3 + 2]], X = v.x + dot(M[0], p) * v.s, Y = v.y - dot(M[1], p) * v.s; if (j > q.a) { const dx = X - px, dy = Y - py, l = dx * dx + dy * dy, t = l ? Math.max(0, Math.min(1, ((x - px) * dx + (y - py) * dy) / l)) : 0, d = Math.hypot(x - px - t * dx, y - py - t * dy) + (q.t === 0 ? 2 : 0); if (d < best - .01) { best = d; r = i; } } px = X; py = Y; } }
    return r;
  }
  bind(v) {
    const ps = new Map(); let mv = 0, pd = 0; const c = v.c, at = e => { const r = c.getBoundingClientRect(); return [e.clientX - r.left, e.clientY - r.top]; }, zoom = (f, x, y) => { const s = Math.max(1e-4, Math.min(1e5, v.s * f)); f = s / v.s; v.x = x - (x - v.x) * f; v.y = y - (y - v.y) * f; v.s = s; v.fit = false; this.redraw(v); };
    c.addEventListener('pointerdown', e => { c.setPointerCapture(e.pointerId); ps.set(e.pointerId, at(e)); mv = 0; pd = 0; });
    c.addEventListener('pointermove', e => {
      const [x, y] = at(e); if (!ps.has(e.pointerId)) { const M = this.mat(v), u = (x - v.x) / v.s, w = (v.y - y) / v.s; this.cb.hover && this.cb.hover(v.ax === '3D' ? null : { a: u, b: w, ax: v.ax }); return; }
      const o = ps.get(e.pointerId), dx = x - o[0], dy = y - o[1]; ps.set(e.pointerId, [x, y]); mv += Math.abs(dx) + Math.abs(dy);
      if (ps.size === 2) { const [p, q] = [...ps.values()], d = Math.hypot(p[0] - q[0], p[1] - q[1]); if (pd) zoom(d / pd, (p[0] + q[0]) / 2, (p[1] + q[1]) / 2); pd = d; return; }
      if (mv < 4) return; if (v.ax === '3D' && !e.shiftKey && e.buttons === 1) { const cx = this.bb ? this.bb.lo.map((l, i) => (l + this.bb.hi[i]) / 2) : [0, 0, 0], M0 = this.mat(v), sx = v.x + dot(M0[0], cx) * v.s, sy = v.y - dot(M0[1], cx) * v.s; this.yaw += dx * .01; this.pitch = Math.max(0, Math.min(Math.PI / 2, this.pitch + dy * .01)); const M1 = this.mat(v); v.x = sx - dot(M1[0], cx) * v.s; v.y = sy + dot(M1[1], cx) * v.s; } else { v.x += dx; v.y += dy; v.fit = false; } this.redraw(v);
    });
    const up = e => { if (ps.delete(e.pointerId) && mv < 5 && e.type === 'pointerup' && e.button === 0) { const i = this.pick(v, ...at(e)); if (i >= 0) this.cb.pick(i); } pd = 0; }; c.addEventListener('pointerup', up); c.addEventListener('pointercancel', up); c.addEventListener('contextmenu', e => e.preventDefault());
    c.addEventListener('wheel', e => { e.preventDefault(); zoom(Math.exp(-e.deltaY * (e.deltaMode ? .05 : .0015)), ...at(e)); }, { passive: false }); c.addEventListener('dblclick', () => { this.fitV(v); this.redraw(v); }); c.addEventListener('pointerleave', () => this.cb.hover && this.cb.hover(null));
  }
}
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], fx = v => String(+v.toFixed(4)), TC = ['#2f6fd6', '#1d9a63', '#c9432b', '#9a4fd0', '#c98a00', '#0f93a0', '#d0468e', '#7a8b1f'], tcol = t => TC[(Math.max(1, t) - 1) % TC.length];

/* Banetegning på grafikkortet (WebGL2). Hvert linjestykke er én instans som utvides til et rektangel i skjermpiksler. */
const GLV = `#version 300 es
in vec3 a0; in vec3 a1; in vec4 aI; in vec2 aS;
uniform vec3 M0; uniform vec3 M1; uniform vec4 uV; uniform vec2 uWH;
uniform float uPos; uniform float uRap; uniform float uFm; uniform float uFv; uniform float uCol;
uniform vec3 uC[4]; uniform vec3 uT[8]; uniform vec3 uL;
out vec4 vC; out float vD; out float vR;
void main() {
  float t = float(gl_VertexID & 1), sd = (gl_VertexID >> 1) == 1 ? 1.0 : -1.0, ty = mod(aI.x, 10.0); bool lim = aI.x >= 10.0;
  bool hide = (ty == 0.0 && uRap < 0.5) || (uFm == 1.0 && aI.z != uFv) || (uFm == 2.0 && aI.w != uFv);
  vec2 A = vec2(uV.x + dot(M0, a0) * uV.z, uV.y - dot(M1, a0) * uV.z), B = vec2(uV.x + dot(M0, a1) * uV.z, uV.y - dot(M1, a1) * uV.z);
  vec2 dv = B - A; float L = length(dv); vec2 dir = L > 1e-6 ? dv / L : vec2(1.0, 0.0), n = vec2(-dir.y, dir.x);
  float w = (ty == 0.0 ? 1.0 : 1.6) * 0.5 + 0.5 / uV.w;
  vec2 P = mix(A, B, t) + n * sd * w + dir * (t * 2.0 - 1.0) * (ty == 0.0 ? 0.0 : w);
  gl_Position = hide ? vec4(2.0, 2.0, 2.0, 1.0) : vec4(P.x / uWH.x * 2.0 - 1.0, 1.0 - P.y / uWH.y * 2.0, 0.0, 1.0);
  vec3 c = ty == 0.0 ? uC[0] : uCol > 0.5 ? uT[int(mod(max(aI.y, 1.0) - 1.0, 8.0))] : (ty == 2.0 || ty == 3.0) ? uC[2] : ty == 4.0 ? uC[3] : uC[1];
  if (lim) c = uL;
  vC = vec4(c, aS.x < uPos ? 1.0 : 0.22); vD = aS.y * uV.z + t * L; vR = ty == 0.0 ? 1.0 : 0.0;
}`;
const GLF = `#version 300 es
precision highp float; in vec4 vC; in float vD; in float vR; out vec4 o;
void main() { if (vR > 0.5 && mod(vD, 9.0) > 5.0) discard; o = vC; }`;
function mkGL(gl) {
  const sh = (k, s) => { const o = gl.createShader(k); gl.shaderSource(o, s); gl.compileShader(o); if (!gl.getShaderParameter(o, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(o)); return o; };
  const pr = gl.createProgram(); gl.attachShader(pr, sh(gl.VERTEX_SHADER, GLV)); gl.attachShader(pr, sh(gl.FRAGMENT_SHADER, GLF)); gl.linkProgram(pr); if (!gl.getProgramParameter(pr, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(pr));
  const U = {}; for (const n of ['M0', 'M1', 'uV', 'uWH', 'uPos', 'uRap', 'uFm', 'uFv', 'uCol', 'uC', 'uT', 'uL']) U[n] = gl.getUniformLocation(pr, n);
  const vao = gl.createVertexArray(), buf = gl.createBuffer(); gl.bindVertexArray(vao); gl.bindBuffer(gl.ARRAY_BUFFER, buf);
  [['a0', 3, 0], ['a1', 3, 12], ['aI', 4, 24], ['aS', 2, 40]].forEach(([n, k, o]) => { const l = gl.getAttribLocation(pr, n); gl.enableVertexAttribArray(l); gl.vertexAttribPointer(l, k, gl.FLOAT, false, 48, o); gl.vertexAttribDivisor(l, 1); });
  gl.bindVertexArray(null);
  return { gl, pr, U, vao, buf, n: 0, ver: -1,
    load(d, ver) { if (ver === this.ver) return; gl.bindBuffer(gl.ARRAY_BUFFER, buf); gl.bufferData(gl.ARRAY_BUFFER, d.f, gl.STATIC_DRAW); this.n = d.n; this.ver = ver; },
    draw(p, v) {
      const c = gl.canvas; gl.viewport(0, 0, c.width, c.height); gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT); if (!this.n) return;
      gl.useProgram(pr); gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);
      const M = p.mat(v); gl.uniform3fv(U.M0, M[0]); gl.uniform3fv(U.M1, M[1]); gl.uniform4f(U.uV, v.x, v.y, v.s, v.k); gl.uniform2f(U.uWH, v.w, v.h);
      gl.uniform1f(U.uPos, p.pos); gl.uniform1f(U.uRap, p.rap ? 1 : 0); gl.uniform1f(U.uFm, p.fd ? p.fd.m : 0); gl.uniform1f(U.uFv, p.fd ? p.fd.v : 0); gl.uniform1f(U.uCol, p.col === 'T' ? 1 : 0);
      gl.uniform3fv(U.uC, [0, 1, 2, 4].flatMap(k => rgb(p.c[k]))); gl.uniform3fv(U.uT, TC.flatMap(rgb)); gl.uniform3fv(U.uL, rgb(p.c.lim));
      gl.bindVertexArray(vao); gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, this.n); gl.bindVertexArray(null);
    },
    free() { const x = gl.getExtension('WEBGL_lose_context'); x && x.loseContext(); } };
}
// Linjestykker fra simuleringen: x0 y0 z0 x1 y1 z1 | type verktøy verktøyindeks spindel | steg avstand
function glData(m) {
  let n = 0; for (const s of m.steps) n += s.b - s.a; const f = new Float32Array(n * 12), P = m.pts; let o = 0;
  m.steps.forEach((s, i) => { let d = 0; for (let j = s.a; j < s.b; j++) { const k = j * 3; f[o] = P[k]; f[o + 1] = P[k + 1]; f[o + 2] = P[k + 2]; f[o + 3] = P[k + 3]; f[o + 4] = P[k + 4]; f[o + 5] = P[k + 5]; f[o + 6] = s.t + (s.lim ? 10 : 0); f[o + 7] = s.T; f[o + 8] = s.k ?? 0; f[o + 9] = s.sp ?? 1; f[o + 10] = i; f[o + 11] = d; d += Math.hypot(P[k + 3] - P[k], P[k + 4] - P[k + 1], P[k + 5] - P[k + 2]); o += 12; } });
  return { f, n };
}
const rgb = s => { if (s[0] === '#') return [1, 3, 5].map(i => parseInt(s.slice(i, i + 2), 16) / 255); const m = s.match(/[\d.]+/g) || [0, 0, 0]; return m.slice(0, 3).map(x => +x / 255); };
