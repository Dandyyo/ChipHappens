// CAD-modell som fasit: se model.h. STEP leses i step.cpp
#include "model.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <thread>

using V = StlModel::V;
namespace {
V sub(const V& a, const V& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
float dot(const V& a, const V& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V cross(const V& a, const V& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
bool fin(const V& a) { for (float x : a) if (!std::isfinite(x) || std::fabs(x) > 1e6f) return false; return true; }
// nærmeste punkt på trekanten. Regnes i double: med float blir en kant noen µm bortenfor like nær som flaten
using D3 = std::array<double, 3>;
D3 dbl(const V& a) { return {a[0], a[1], a[2]}; }
D3 sub(const D3& a, const D3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
double dot(const D3& a, const D3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
D3 cross(const D3& a, const D3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
D3 closest(const D3& p, const D3& a, const D3& b, const D3& c) {
  D3 ab = sub(b, a), ac = sub(c, a), ap = sub(p, a);
  double d1 = dot(ab, ap), d2 = dot(ac, ap);
  if (d1 <= 0 && d2 <= 0) return a;
  D3 bp = sub(p, b);
  double d3 = dot(ab, bp), d4 = dot(ac, bp);
  if (d3 >= 0 && d4 <= d3) return b;
  auto lin = [](const D3& o, const D3& u, double t) { return D3{o[0] + u[0] * t, o[1] + u[1] * t, o[2] + u[2] * t}; };
  double vc = d1 * d4 - d3 * d2;
  if (vc <= 0 && d1 >= 0 && d3 <= 0) return lin(a, ab, d1 / std::max(1e-30, d1 - d3));
  D3 cp = sub(p, c);
  double d5 = dot(ab, cp), d6 = dot(ac, cp);
  if (d6 >= 0 && d5 <= d6) return c;
  double vb = d5 * d2 - d1 * d6;
  if (vb <= 0 && d2 >= 0 && d6 <= 0) return lin(a, ac, d2 / std::max(1e-30, d2 - d6));
  double va = d3 * d6 - d5 * d4;
  if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) return lin(b, sub(c, b), (d4 - d3) / std::max(1e-30, (d4 - d3) + (d5 - d6)));
  double s = va + vb + vc;
  if (s < 1e-30) return a;
  double v = vb / s, w = vc / s;
  return {a[0] + ab[0] * v + ac[0] * w, a[1] + ab[1] * v + ac[1] * w, a[2] + ab[2] * v + ac[2] * w};
}
float box2(const V& p, const V& lo, const V& hi) {
  float s = 0;
  for (int k = 0; k < 3; k++) { float d = p[k] < lo[k] ? lo[k] - p[k] : p[k] > hi[k] ? p[k] - hi[k] : 0; s += d * d; }
  return s;
}
// er punktet i materialet? (uten toleranse)
bool solidHas(const Solid& s, double x, double y, double z) { return s.has(x, y, z); }
}  // namespace

bool StlModel::load(const std::string& d, std::string& err) {
  p.clear(); nodes.clear(); t.clear();
  step = isStep(d);
  const size_t MAXT = 4000000;
  auto add = [&](const V& a, const V& b, const V& c) { if (fin(a) && fin(b) && fin(c)) { p.push_back(a); p.push_back(b); p.push_back(c); } };
  uint32_t n = 0;
  if (d.size() >= 84) std::memcpy(&n, d.data() + 80, 4);
  if (step) { if (!loadStep(d, p, info, err)) return false; }
  else if (d.size() >= 84 && (uint64_t)n * 50 + 84 <= d.size() && n > 0 && ((uint64_t)n * 50 + 84 == d.size() || d.compare(0, 5, "solid") != 0)) {
    if (n > MAXT) { err = "Modellen har over 4 millioner trekanter. Eksporter den grovere."; return false; }
    p.reserve((size_t)n * 3);
    for (uint32_t i = 0; i < n; i++) { float f[9]; std::memcpy(f, d.data() + 84 + (size_t)i * 50 + 12, 36); add({f[0], f[1], f[2]}, {f[3], f[4], f[5]}, {f[6], f[7], f[8]}); }
  } else {
    V q[3]; int k = 0;
    size_t i = 0;
    while ((i = d.find("vertex", i)) != std::string::npos) {
      i += 6;
      const char* s = d.c_str() + i;
      char* e = nullptr;
      V v{};
      bool ok = true;
      for (int a = 0; a < 3 && ok; a++) { v[a] = std::strtof(s, &e); ok = e != s; s = e; }
      if (!ok) continue;
      q[k++] = v;
      if (k == 3) { add(q[0], q[1], q[2]); k = 0; if (p.size() > MAXT * 3) { err = "Modellen har over 4 millioner trekanter. Eksporter den grovere."; p.clear(); return false; } }
    }
  }
  if (p.empty()) { err = "Fant ingen trekanter. Filen må være STEP eller STL."; return false; }
  lo = hi = p[0];
  for (auto& v : p) for (int k = 0; k < 3; k++) { lo[k] = std::min(lo[k], v[k]); hi[k] = std::max(hi[k], v[k]); }
  return true;
}

StlModel StlModel::placed(const ModelRef& r) const {
  StlModel o;
  // rene rotasjoner, så modellen aldri speiles
  static const float R[6][9] = {{0, 0, -1, 0, 1, 0, 1, 0, 0}, {0, 0, 1, 0, 1, 0, -1, 0, 0}, {1, 0, 0, 0, 0, -1, 0, 1, 0}, {1, 0, 0, 0, 0, 1, 0, -1, 0}, {1, 0, 0, 0, 1, 0, 0, 0, 1}, {1, 0, 0, 0, -1, 0, 0, 0, -1}};
  const float* M = R[std::max(0, std::min(5, r.axis))];
  double k = r.inch ? 25.4 : 1, c = std::cos(r.c * nc::PI / 180), s = std::sin(r.c * nc::PI / 180);
  o.p.reserve(p.size());
  for (auto& v : p) {
    double x = (M[0] * v[0] + M[1] * v[1] + M[2] * v[2]) * k, y = (M[3] * v[0] + M[4] * v[1] + M[5] * v[2]) * k, z = (M[6] * v[0] + M[7] * v[1] + M[8] * v[2]) * k;
    o.p.push_back({(float)(x * c - y * s + r.x), (float)(x * s + y * c + r.y), (float)(z + r.z)});
  }
  if (!o.p.empty()) o.lo = o.hi = o.p[0];
  for (auto& v : o.p) for (int q = 0; q < 3; q++) { o.lo[q] = std::min(o.lo[q], v[q]); o.hi[q] = std::max(o.hi[q], v[q]); }
  return o;
}

int StlModel::split(std::vector<int>& id, int a, int b, int depth) {
  Node nd{{1e30f, 1e30f, 1e30f}, {-1e30f, -1e30f, -1e30f}, a, b, -1};
  V cl = nd.lo, ch = nd.hi;
  auto cen = [&](int i, int k) { return (p[(size_t)i * 3][k] + p[(size_t)i * 3 + 1][k] + p[(size_t)i * 3 + 2][k]) / 3; };
  for (int i = a; i < b; i++) for (int k = 0; k < 3; k++) {
    for (int q = 0; q < 3; q++) { float x = p[(size_t)id[i] * 3 + q][k]; nd.lo[k] = std::min(nd.lo[k], x); nd.hi[k] = std::max(nd.hi[k], x); }
    float c = cen(id[i], k); cl[k] = std::min(cl[k], c); ch[k] = std::max(ch[k], c);
  }
  int me = (int)nodes.size();
  nodes.push_back(nd);
  if (b - a <= 6 || depth > 48) return me;
  int ax = 0;
  for (int k = 1; k < 3; k++) if (ch[k] - cl[k] > ch[ax] - cl[ax]) ax = k;
  int mid = (a + b) / 2;
  std::nth_element(id.begin() + a, id.begin() + mid, id.begin() + b, [&](int x, int y) { return cen(x, ax) < cen(y, ax); });
  int l = split(id, a, mid, depth + 1), r = split(id, mid, b, depth + 1);
  nodes[me].l = l; nodes[me].a = r;
  return me;
}
void StlModel::build() {
  nodes.clear(); t.clear();
  std::vector<int> id(p.size() / 3);
  for (size_t i = 0; i < id.size(); i++) id[i] = (int)i;
  if (id.empty()) return;
  nodes.reserve(id.size() / 2 + 8);
  split(id, 0, (int)id.size(), 0);
  t.reserve(p.size());
  for (int i : id) for (int q = 0; q < 3; q++) t.push_back(p[(size_t)i * 3 + q]);
}
float StlModel::dist(const V& q, float maxd) const {
  if (nodes.empty()) return maxd;
  const D3 Q = dbl(q);
  // går gjennom trekantene i boksene som er nærmere enn sqrt(lim) fra o
  auto walk = [&](const V& o, const double& lim, auto&& f) {
    int st[128], n = 0;
    st[n++] = 0;
    while (n) {
      const Node& nd = nodes[st[--n]];
      if (box2(o, nd.lo, nd.hi) > lim * (1 + 1e-5) + 1e-7) continue;
      if (nd.l >= 0) {
        float dl = box2(o, nodes[nd.l].lo, nodes[nd.l].hi), dr = box2(o, nodes[nd.a].lo, nodes[nd.a].hi);
        if (n + 2 > 128) break;
        if (dl < dr) { st[n++] = nd.a; st[n++] = nd.l; } else { st[n++] = nd.l; st[n++] = nd.a; }
        continue;
      }
      for (int i = nd.a; i < nd.b; i++) {
        const D3 a = dbl(t[(size_t)i * 3]), b = dbl(t[(size_t)i * 3 + 1]), c = dbl(t[(size_t)i * 3 + 2]);
        const D3 m = cross(sub(b, a), sub(c, a));
        const double l = std::sqrt(dot(m, m));
        if (l > 1e-20) f(a, b, c, m, l);
      }
    }
  };
  // 1: det nærmeste punktet på modellen
  double best = (double)maxd * maxd;
  D3 near = Q;
  bool hit = false;
  walk(q, best, [&](const D3& a, const D3& b, const D3& c, const D3&, double) {
    const D3 w = closest(Q, a, b, c), e = sub(Q, w);
    const double d = dot(e, e);
    if (d <= best) { best = d; near = w; hit = true; }
  });
  if (!hit) return maxd;
  // 2: fortegnet fra alle trekantene som møtes i det punktet, også når det ligger på en kant eller i et hjørne.
  // Vinkelvektet normal gir riktig fortegn. Bare den nærmeste trekanten er ikke nok: ved en kant kan den være naboflaten.
  const double same = 1e-8;  // mm²: innenfor 0,1 µm er samme punkt
  D3 nrm{0, 0, 0};
  auto is = [&](const D3& o) { const D3 x = sub(o, near); return dot(x, x) < same; };
  auto ang = [&](const D3& o, const D3& u, const D3& v) { const D3 x = sub(u, o), y = sub(v, o); const double k = std::sqrt(dot(x, x) * dot(y, y)); return k > 0 ? std::acos(std::max(-1.0, std::min(1.0, dot(x, y) / k))) : 0.0; };
  walk({(float)near[0], (float)near[1], (float)near[2]}, same, [&](const D3& a, const D3& b, const D3& c, const D3& m, double l) {
    if (!is(closest(near, a, b, c))) return;
    const double wt = is(a) ? ang(a, b, c) : is(b) ? ang(b, c, a) : is(c) ? ang(c, a, b) : nc::PI;
    for (int k = 0; k < 3; k++) nrm[k] += m[k] / l * wt;
  });
  const double d = std::sqrt(best);
  return (float)(dot(sub(Q, near), nrm) < 0 ? -d : d);
}

void deviation(SolidMesh& m, const StlModel& s, double tol, DevStats& st, const std::atomic<bool>* quit) {
  st = DevStats{};
  size_t nq = m.pos.size() / 12;
  if (!nq || !(tol > 0)) return;
  std::vector<float> d(nq), ar(nq);
  const float maxd = (float)std::max(5.0, tol * 20);
  auto P = [&](size_t v) { return V{m.pos[v * 3], m.pos[v * 3 + 1], m.pos[v * 3 + 2]}; };
  auto work = [&](size_t a, size_t b) {
    for (size_t i = a; i < b; i++) {
      if ((i & 1023) == 0 && quit && *quit) return;
      V v0 = P(i * 4), v1 = P(i * 4 + 1), v2 = P(i * 4 + 2), v3 = P(i * 4 + 3), c;
      for (int k = 0; k < 3; k++) c[k] = (v0[k] + v1[k] + v2[k] + v3[k]) / 4;
      V n = cross(sub(v2, v0), sub(v3, v1));
      ar[i] = std::sqrt(dot(n, n)) / 2;
      d[i] = s.dist(c, maxd);
    }
  };
  unsigned nt = std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
  std::vector<std::thread> th;
  for (unsigned k = 1; k < nt; k++) th.emplace_back(work, nq * k / nt, nq * (k + 1) / nt);
  work(0, nq / nt);
  for (auto& x : th) x.join();
  if (quit && *quit) return;
  std::vector<uint32_t> ord;
  for (size_t i = 0; i < nq; i++) {
    st.area += ar[i];
    if (d[i] > tol) st.more += ar[i]; else if (d[i] < -tol) st.less += ar[i]; else st.in += ar[i];
  }
  // verdien som overskrides på minst 1 mm2, så enkeltruter langs kantene ikke avgjør
  auto peak = [&](int sg, double& out, V& where, int* tag) {
    ord.clear();
    for (size_t i = 0; i < nq; i++) if (d[i] * sg > tol) ord.push_back((uint32_t)i);
    std::sort(ord.begin(), ord.end(), [&](uint32_t a, uint32_t b) { return d[a] * sg > d[b] * sg; });
    double a = 0;
    for (uint32_t i : ord) {
      a += ar[i];
      if (a < 1) continue;
      out = d[i];
      for (int k = 0; k < 3; k++) where[k] = (m.pos[i * 12 + k] + m.pos[i * 12 + 3 + k] + m.pos[i * 12 + 6 + k] + m.pos[i * 12 + 9 + k]) / 4;
      if (tag) *tag = (uint8_t)m.nrm[(size_t)i * 16 + 3];
      return;
    }
  };
  peak(1, st.maxMore, st.pMore, nullptr);
  peak(-1, st.maxLess, st.pLess, &st.tagLess);
  for (size_t i = 0; i < nq; i++) {
    int8_t w = (int8_t)std::lround(std::max(-1.0, std::min(1.0, d[i] / (5 * tol))) * 127);
    for (int k = 0; k < 4; k++) m.nrm[i * 16 + (size_t)k * 4 + 3] = w;
  }
  st.ok = true;
}

int stepThatCut(const SolidRun& run, const nc::Machine& m, const V& q, int pos) {
  // et punkt litt inne i det som er skåret bort: flaten ligger på p, søk rundt den
  if (run.ck.empty()) return -1;
  Solid end = solidAt(run, m, pos);
  V p = q;
  bool ok = false;
  for (double e : {0.15, 0.3, 0.6}) {
    for (int i = 0; i < 26 && !ok; i++) {
      int k = i < 13 ? i : i + 1;
      V t{(float)(q[0] + (k % 3 - 1) * e), (float)(q[1] + (k / 3 % 3 - 1) * e), (float)(q[2] + (k / 9 - 1) * e)};
      if (solidHas(run.start, t[0], t[1], t[2]) && !solidHas(end, t[0], t[1], t[2])) { p = t; ok = true; }
    }
    if (ok) break;
  }
  if (!ok) return -1;
  size_t k = 0;
  while (k + 1 < run.ck.size() && run.ck[k + 1].first <= pos && solidHas(*run.ck[k + 1].second, p[0], p[1], p[2])) k++;
  // halver til steget er funnet: materiale som er borte, kommer ikke tilbake
  Solid cur = *run.ck[k].second;
  int lo = run.ck[k].first, hi = pos;  // finnes ved lo, borte ved hi
  if (k + 1 < run.ck.size()) hi = std::min(hi, run.ck[k + 1].first);
  while (hi - lo > 1) {
    int mid = lo + (hi - lo) / 2;
    Solid t = cur;
    solidAdvance(run, m, t, lo, mid);
    if (solidHas(t, p[0], p[1], p[2])) { cur = std::move(t); lo = mid; } else hi = mid;
  }
  return lo;
}

ModelRef fitModel(const StlModel& s, const Solid& e, ModelRef r, double& score, std::atomic<float>* prog) {
  score = 0;
  if (!e.ok || s.p.empty()) return r;
  // punkter jevnt fordelt på modellflaten
  struct S { V p, n; };
  std::vector<S> pts;
  {
    std::vector<double> cum;
    double a = 0;
    size_t nt = s.p.size() / 3;
    cum.reserve(nt);
    for (size_t i = 0; i < nt; i++) { V n = cross(sub(s.p[i * 3 + 1], s.p[i * 3]), sub(s.p[i * 3 + 2], s.p[i * 3])); a += std::sqrt(dot(n, n)) / 2; cum.push_back(a); }
    if (!(a > 0)) return r;
    unsigned sd = 12345;
    auto rnd = [&] { sd = sd * 1664525u + 1013904223u; return (sd >> 8) / 16777216.0; };
    const int N = 6000;
    for (int i = 0; i < N; i++) {
      size_t k = std::min(nt - 1, (size_t)(std::lower_bound(cum.begin(), cum.end(), a * (i + rnd()) / N) - cum.begin()));
      double u = rnd(), v = rnd();
      if (u + v > 1) { u = 1 - u; v = 1 - v; }
      const V &A = s.p[k * 3], &B = s.p[k * 3 + 1], &C = s.p[k * 3 + 2];
      V n = cross(sub(B, A), sub(C, A));
      float l = std::sqrt(dot(n, n));
      if (l < 1e-12f) continue;
      V q;
      for (int c = 0; c < 3; c++) { q[c] = (float)(A[c] + (B[c] - A[c]) * u + (C[c] - A[c]) * v); n[c] /= l; }
      pts.push_back({q, n});
    }
  }
  double ez0 = 1e30, ez1 = -1e30;
  for (int y = 0; y < e.n[1]; y++) for (int x = 0; x < e.n[0]; x++) {
    const Solid::End* q = nullptr;
    const auto* z = e.ray(2, y, x, &q);
    if (z && z->n) { ez0 = std::min(ez0, (double)q[0].p); ez1 = std::max(ez1, (double)q[2 * z->n - 1].p); }
  }
  if (ez1 < ez0) return r;
  StlModel tmp;
  auto place = [&](const ModelRef& q, std::vector<S>& o) {
    ModelRef rot = q; rot.x = rot.y = rot.z = 0; rot.inch = false;
    tmp.p.clear();
    for (auto& x : pts) { tmp.p.push_back(x.p); tmp.p.push_back(x.n); }
    StlModel g = tmp.placed(rot);
    double k = q.inch ? 25.4 : 1;
    o.resize(pts.size());
    for (size_t i = 0; i < pts.size(); i++) { o[i].p = g.p[i * 2]; o[i].n = g.p[i * 2 + 1]; for (int c = 0; c < 3; c++) o[i].p[c] = (float)(o[i].p[c] * k); }
  };
  auto eval = [&](const std::vector<S>& o, double c, double x, double y, double z, double del, size_t step) {
    double co = std::cos(c * nc::PI / 180), si = std::sin(c * nc::PI / 180);
    int hit = 0, n = 0;
    for (size_t i = 0; i < o.size(); i += step) {
      const V &p = o[i].p, &m = o[i].n;
      double X = p[0] * co - p[1] * si + x, Y = p[0] * si + p[1] * co + y, Z = p[2] + z, nx = m[0] * co - m[1] * si, ny = m[0] * si + m[1] * co, nz = m[2];
      n++;
      if (e.hasZ(X - nx * del, Y - ny * del, Z - nz * del) && !e.hasZ(X + nx * del, Y + ny * del, Z + nz * del)) hit++;
    }
    return n ? (double)hit / n : 0.0;
  };
  struct C { double s; ModelRef r; };
  std::vector<C> best;
  double cell = e.h;
  double coarse = std::max(0.6, 2 * cell);
  int done = 0;
  for (int ax = 0; ax < 6; ax++) {
    ModelRef q = r; q.axis = ax; q.c = 0;
    std::vector<S> o;
    place(q, o);
    // utstrekning i spindelens retning med hele modellen
    ModelRef b = q; b.x = b.y = b.z = 0;
    StlModel box;
    box.p = {s.lo, s.hi};
    StlModel g = box.placed(b);
    double zs[3] = {ez1 - g.hi[2], ez0 - g.lo[2], 0}, cx = (g.lo[0] + g.hi[0]) / 2, cy = (g.lo[1] + g.hi[1]) / 2;
    for (int ce = 0; ce < 2; ce++) {
      if (ce && std::hypot(cx, cy) < 0.01) continue;
      for (int zi = 0; zi < 3; zi++) {
        if ((zi > 0 && std::fabs(zs[zi] - zs[0]) < 0.05) || (zi > 1 && std::fabs(zs[2] - zs[1]) < 0.05)) continue;
        std::vector<S> oc = o;
        if (ce) for (auto& x : oc) { x.p[0] -= (float)cx; x.p[1] -= (float)cy; }
        C w{-1, q};
        for (int c = 0; c < 360; c++) {
          double sc = eval(oc, c, 0, 0, zs[zi], coarse, 6);
          if (sc > w.s) { w.s = sc; w.r.c = c; w.r.z = zs[zi]; }
        }
        double co = std::cos(w.r.c * nc::PI / 180), si = std::sin(w.r.c * nc::PI / 180);
        w.r.x = ce ? -(cx * co - cy * si) : 0; w.r.y = ce ? -(cx * si + cy * co) : 0;
        best.push_back(w);
      }
    }
    if (prog) *prog = 0.7f * (float)++done / 6;
  }
  std::sort(best.begin(), best.end(), [](const C& a, const C& b) { return a.s > b.s; });
  if (best.size() > 3) best.resize(3);
  // CAD-modellen er oftest tegnet i samme vinkel som programmet: prøv også hele kvarte omdreininger
  if (!best.empty()) {
    C w = best[0];
    double a0 = std::atan2(w.r.y, w.r.x) - w.r.c * nc::PI / 180, rr = std::hypot(w.r.x, w.r.y);
    for (int c = 0; c < 360; c += 90) { C q = w; q.r.c = c; q.r.x = rr * std::cos(a0 + c * nc::PI / 180); q.r.y = rr * std::sin(a0 + c * nc::PI / 180); best.push_back(q); }
  }
  C top{-1, r};
  for (auto& w : best) {
    std::vector<S> o;
    ModelRef f = w.r;
    f.c = 0;
    place(f, o);
    double c = w.r.c, z = w.r.z, x0 = w.r.x, y0 = w.r.y, a0 = std::atan2(y0, x0) - c * nc::PI / 180, rr = std::hypot(x0, y0);
    auto xy = [&](double cc, double& x, double& y) { x = rr * std::cos(a0 + cc * nc::PI / 180); y = rr * std::sin(a0 + cc * nc::PI / 180); };
    double del = coarse, sc = 0, x, y;
    for (int it = 0; it < 5; it++) {
      double hc = it == 0 ? 1 : 1 / std::pow(3.0, it), hz = it == 0 ? 1 : 1 / std::pow(3.0, it);
      del = std::max(1.2 * cell, del * 0.6);
      double bc = c, bz = z; sc = -1;
      for (int i = -4; i <= 4; i++) for (int j = -4; j <= 4; j++) { xy(c + i * hc / 2, x, y); double q = eval(o, c + i * hc / 2, x, y, z + j * hz / 2, del, 1) - 1e-6 * (std::abs(i) + std::abs(j)); if (q > sc) { sc = q; bc = c + i * hc / 2; bz = z + j * hz / 2; } }
      c = bc; z = bz;
    }
    // midt på platået: treffet er likt i et lite område rundt
    auto mid = [&](bool isZ, double h) { double lo = 0, hi = 0; for (int i = 1; i <= 40; i++) { xy(isZ ? c : c - i * h, x, y); if (eval(o, isZ ? c : c - i * h, x, y, isZ ? z - i * h : z, del, 1) < sc - 0.004) break; lo = -i * h; } for (int i = 1; i <= 40; i++) { xy(isZ ? c : c + i * h, x, y); if (eval(o, isZ ? c : c + i * h, x, y, isZ ? z + i * h : z, del, 1) < sc - 0.004) break; hi = i * h; } return (lo + hi) / 2; };
    z += mid(true, 0.02);
    double dc = mid(false, 0.02);
    if (std::fabs(dc) < 0.39) c += dc;  // helt rund del: vinkelen spiller ingen rolle
    // minste kvadraters tilpasning mot de nøyaktige flatene: vinkel og Z
    for (int it = 0; it < 12; it++) {
      xy(c, x, y);
      double co = std::cos(c * nc::PI / 180), si = std::sin(c * nc::PI / 180), A = 0, B = 0, D = 0, u = 0, w2 = 0;
      const double lim = std::max(0.03, (it < 4 ? 2.0 : it < 8 ? 0.8 : 0.3) * cell);
      int n = 0;
      for (auto& k : o) {
        float p[3] = {(float)(k.p[0] * co - k.p[1] * si + x), (float)(k.p[0] * si + k.p[1] * co + y), (float)(k.p[2] + z)}, nn[3] = {(float)(k.n[0] * co - k.n[1] * si), (float)(k.n[0] * si + k.n[1] * co), k.n[2]}, sn[3], d;
        if (!e.surfDist(p, nn, lim, d, sn)) continue;
        double jc = sn[1] * p[0] - sn[0] * p[1], jz = sn[2];  // endring i avstand per radian og per mm
        A += jc * jc; B += jc * jz; D += jz * jz; u -= jc * d; w2 -= jz * d; n++;
      }
      if (n < 50) break;
      const double reg = 1e-3 * n;
      A += reg; D += 1e-6 * n;
      double det = A * D - B * B;
      if (!(det > 1e-9)) break;
      double dc2 = (u * D - w2 * B) / det * 180 / nc::PI, dz = (A * w2 - B * u) / det;
      if (std::fabs(dc2) > 1 || std::fabs(dz) > 1) break;
      c += dc2; z += dz;
      if (std::fabs(dc2) < 1e-5 && std::fabs(dz) < 1e-5 && it > 8) break;
    }
    if (std::fabs(z - std::round(z * 10) / 10) < 0.01) z = std::round(z * 10) / 10;
    if (std::fabs(c - std::round(c)) < 0.03) c = std::round(c);
    xy(c, x, y);
    sc = eval(o, c, x, y, z, del, 1);
    if (sc > top.s) { top.s = sc; top.r = f; top.r.c = std::fmod(c + 540, 360) - 180; top.r.z = z; top.r.x = std::fabs(x) < 1e-6 ? 0 : x; top.r.y = std::fabs(y) < 1e-6 ? 0 : y; }
  }
  score = std::max(0.0, top.s);
  if (prog) *prog = 1;
  return top.r;
}

std::string stlFromMesh(const SolidMesh& m) {
  uint32_t n = (uint32_t)(m.idx.size() / 3);
  std::string o(84 + (size_t)n * 50, '\0');
  std::memcpy(&o[0], "NC Editor: simulert emne", 24);
  std::memcpy(&o[80], &n, 4);
  for (uint32_t i = 0; i < n; i++) {
    V v[3];
    for (int k = 0; k < 3; k++) { size_t q = (size_t)m.idx[(size_t)i * 3 + k] * 3; v[k] = {m.pos[q], m.pos[q + 1], m.pos[q + 2]}; }
    V a = cross(sub(v[1], v[0]), sub(v[2], v[0]));
    // vend trekanten etter normalen i nettet
    size_t q = (size_t)m.idx[(size_t)i * 3] * 4;
    V w{(float)m.nrm[q], (float)m.nrm[q + 1], (float)m.nrm[q + 2]};
    if (dot(a, w) < 0) { std::swap(v[1], v[2]); for (float& x : a) x = -x; }
    float l = std::sqrt(dot(a, a));
    if (l > 0) for (float& x : a) x /= l;
    char* t = &o[84 + (size_t)i * 50];
    std::memcpy(t, a.data(), 12);
    for (int k = 0; k < 3; k++) std::memcpy(t + 12 + k * 12, v[k].data(), 12);
  }
  return o;
}
