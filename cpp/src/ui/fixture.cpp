// Se fixture.h. Målene er typiske for kraftkjoks med gjennomløp (Kitagawa B-200-serien) og standard bakker til dem.
#include "fixture.h"

#include <algorithm>

#include "toolmesh.h"

namespace {
using P2 = std::array<double, 2>;
constexpr double TAU = 6.283185307179586;
struct Row { int size; double od, h, bore, soft[3], hard[3], tall, seg; };
const Row T[4] = {
  {8, 210, 91, 52, {95, 35, 37}, {94, 35, 40}, 80, 50},
  {10, 254, 100, 75, {110, 40, 42}, {110, 40, 40}, 80, 50},
  {12, 304, 110, 91, {130, 50, 50}, {130, 50, 50}, 80, 50},
  {15, 381, 147, 100, {165, 60, 72}, {165, 60, 80}, 120, 75},
};
const Row& row(int s) { for (auto& r : T) if (r.size == s) return r; return T[2]; }
// inntrengning mellom to konvekse mangekanter, 0 når de er fri av hverandre
double sat(const std::vector<P2>& a, const std::vector<P2>& b) {
  double best = 1e30;
  for (int w = 0; w < 2; w++) {
    const auto& p = w ? b : a;
    for (size_t i = 0; i < p.size(); i++) {
      const P2 &u = p[i], &v = p[(i + 1) % p.size()];
      double nx = v[1] - u[1], ny = u[0] - v[0];
      const double l = std::hypot(nx, ny);
      if (l < 1e-9) continue;
      nx /= l; ny /= l;
      double a0 = 1e30, a1 = -1e30, b0 = 1e30, b1 = -1e30;
      for (auto& q : a) { const double t = q[0] * nx + q[1] * ny; a0 = std::min(a0, t); a1 = std::max(a1, t); }
      for (auto& q : b) { const double t = q[0] * nx + q[1] * ny; b0 = std::min(b0, t); b1 = std::max(b1, t); }
      const double o = std::min(a1, b1) - std::max(a0, b0);
      if (o <= 0) return 0;
      best = std::min(best, o);
    }
  }
  return best > 1e29 ? 0 : best;
}
}  // namespace

void Chuck::setSize(int s) { size = s; if (s) { const Row& r = row(s); od = r.od; h = r.h; bore = r.bore; if (jaw != OWN) setJaw(jaw); } }
void Chuck::setJaw(int j) {
  jaw = j;
  if (j == OWN) return;
  const Row& r = row(size ? size : od < 230 ? 8 : od < 280 ? 10 : od < 340 ? 12 : 15);
  if (j == SEG) { sod = r.od; gap = 3; jh = r.seg; return; }  // rundt hele emnet, like store som kjoksen
  const double* k = j == 1 ? r.hard : r.soft;
  jl = k[0]; jw = k[1]; jh = j == 2 ? r.tall : k[2];
}
bool Chuck::operator==(const Chuck& o) const {
  auto e = [](double a, double b) { return a == b || (std::isnan(a) && std::isnan(b)); };
  for (size_t i = 0; i < MAX; i++) if (!e(ja[i], o.ja[i]) || !e(jr[i], o.jr[i])) return false;
  return on == o.on && size == o.size && jaw == o.jaw && od == o.od && h == o.h && bore == o.bore && jl == o.jl && jw == o.jw && jh == o.jh && n == o.n && ang == o.ang && grip == o.grip && sod == o.sod && gap == o.gap && top == o.top && each == o.each && e(z, o.z) && e(d, o.d) && e(r, o.r);
}

bool FixGeo::inside(const D3& p, double tol) const {
  const double w = depth(p[2]);
  if (w <= tol || w >= jh + h) return false;
  const double r = std::hypot(p[0], p[1]);
  if (w > jh + tol) return r < od / 2 - tol && r > bore / 2 + tol;
  for (auto& q : jaws) {
    if (r < (w > grip ? q.ri : q.rg) + tol) continue;
    const double x = p[0] * q.c + p[1] * q.s, t = p[1] * q.c - p[0] * q.s, e = q.inset(w) + tol;
    if (seg) {
      const double h = t < 0 ? q.hl : q.hr;
      if (r < q.ro - e && x * std::sin(h) - std::fabs(t) * std::cos(h) > gap / 2 + tol) return true;
    } else if (x > 0 && x < q.ro - e && std::fabs(t) < jw / 2 - e) return true;
  }
  return false;
}
double FixGeo::turned(const std::vector<P2>& poly) const {
  double w1 = -1e30, d = 0;
  for (auto& q : poly) w1 = std::max(w1, depth(q[0]));
  if (w1 <= 0 || poly.size() < 3) return 0;
  for (auto& q : prof) d = std::max(d, sat(poly, q));
  return d;
}

FixGeo placeChuck(const Chuck& c, const nc::Machine& m, const Solid& cur, int sp, double shift, const std::function<bool(int)>& inner) {
  FixGeo g;
  if (!c.on) return g;
  g.on = true; g.dir = sp == 2 ? 1 : -1; g.seg = c.jaw == Chuck::SEG; g.gap = c.gap;
  g.jw = c.jw; g.jh = c.jh; g.od = c.od; g.h = c.h; g.bore = c.bore; g.grip = std::max(0.5, std::min(c.grip, c.jh));
  // enden av emnet i retning kjoksen
  double lo = 1e30, hi = -1e30;
  for (int a = 0; a < cur.n[1]; a++) for (int b = 0; b < cur.n[0]; b++) {
    const Solid::End* e = nullptr;
    const Solid::Ray* r = cur.ray(2, a, b, &e);
    if (r && r->n) { lo = std::min(lo, (double)e[0].p); hi = std::max(hi, (double)e[2 * r->n - 1].p); }
  }
  if (lo > hi) { lo = cur.zlo; hi = cur.zhi; }
  const double end = g.dir < 0 ? lo : hi;
  if (!std::isnan(c.z)) g.zf = c.z + shift;
  else {  // så langt inn som oppgitt, men fri av det programmet dreier utvendig
    g.zf = end - g.dir * g.grip;
    double deep = -1e30;
    for (size_t i = 0; i < m.steps.size(); i++) {
      const nc::Step& s = m.steps[i];
      if (s.t == 0 || s.ref || s.mill || (s.sp == 2 ? 2 : 1) != sp || (inner && inner((int)i))) continue;
      for (int k = s.a; k <= s.b; k++) if (std::hypot(m.pts[(size_t)k * 3], m.pts[(size_t)k * 3 + 1]) > 0.35 * cur.rmax) deep = std::max(deep, (m.pts[(size_t)k * 3 + 2] + shift) * g.dir);
    }
    if (deep > -1e29 && g.zf * g.dir < deep + 5 && deep + 5 < end * g.dir - 1) g.zf = (deep + 5) * g.dir;
  }
  {  // største radius emnet har mellom bakkene
    const double z0 = std::min(g.zf, g.zf + g.dir * g.grip), z1 = std::max(g.zf, g.zf + g.dir * g.grip);
    for (int a = 0; a < cur.n[2]; a++) {
      const double z = cur.o[2] + a * cur.h;
      if (z < z0 - cur.h || z > z1 + cur.h) continue;
      for (int b = 0; b < cur.n[1]; b++) {
        const Solid::End* e = nullptr;
        const Solid::Ray* r = cur.ray(0, a, b, &e);
        if (r && r->n) g.rs = std::max(g.rs, std::hypot(std::max(std::fabs((double)e[0].p), std::fabs((double)e[2 * r->n - 1].p)), cur.o[1] + b * cur.h));
      }
    }
  }
  g.rg = !std::isnan(c.d) && c.d > 0 ? c.d / 2 : g.rs > 0 ? g.rs : cur.rmax;
  g.ri = std::isnan(c.r) ? std::max(0.0, g.rg - std::min(15.0, 0.25 * c.jl)) : c.r;
  // bakkene. Trinnet følger spenndiameteren, men en bakke som står lenger ute enn den, har ikke noe trinn
  const int n = std::max(1, std::min(Chuck::MAX, c.n));
  for (int i = 0; i < n; i++) {
    FixGeo::Jaw q;
    const double a = c.jawAng(i) * TAU / 360;
    q.c = std::cos(a); q.s = std::sin(a);
    q.ri = c.each && !std::isnan(c.jr[(size_t)i]) ? c.jr[(size_t)i] : g.ri;
    q.rg = std::max(g.rg, q.ri);
    q.ro = g.seg ? std::max(c.sod / 2, q.rg + 2) : std::max(q.ri + c.jl, q.rg + 2);
    q.top = std::max(0.0, std::min({c.top, g.jh, q.ro - q.rg, g.seg ? 1e9 : g.jw / 2}));
    // et segment går halvveis til naboen, men aldri lenger enn sin del av sirkelen
    q.hl = q.hr = g.seg ? TAU / 2 / std::max(2, n) : 0;
    if (g.seg) for (int k = 0; k < n; k++) if (k != i) {
      const double u = std::remainder((c.jawAng(k) - c.jawAng(i)) * TAU / 360, TAU);
      if (u >= 0) q.hr = std::min(q.hr, u / 2);
      if (u <= 0) q.hl = std::min(q.hl, -u / 2);
    }
    g.jaws.push_back(q);
  }
  auto area = [&](std::vector<P2> p) { for (auto& q : p) q[0] = g.zf + g.dir * q[0]; g.prof.push_back(std::move(p)); };
  for (size_t i = 0; i < (c.each ? g.jaws.size() : 1); i++) {
    const auto& q = g.jaws[i];
    // ytterst når bakken går rundt: hjørnet på en rett bakke, buen på et segment
    auto part = [&](double w0, double w1, double r0) {
      std::vector<P2> p{{w1, r0}, {w0, r0}};
      auto pt = [&](double w) { const double e = q.inset(w); p.push_back({w, g.seg ? q.ro - e : std::hypot(q.ro - e, g.jw / 2 - e)}); };
      pt(w0);
      for (int k = 1; k <= 8 && q.top > 0; k++) if (const double w = q.top * (1 - std::cos(k * TAU / 32)); w > w0 + 1e-6 && w < w1 - 1e-6) pt(w);
      pt(w1);
      area(std::move(p));
    };
    part(0, g.grip, q.rg);
    if (g.jh > g.grip) part(g.grip, g.jh, q.ri);
  }
  area({{g.jh, g.bore / 2}, {g.jh + g.h, g.bore / 2}, {g.jh + g.h, g.od / 2}, {g.jh, g.od / 2}});
  return g;
}

void chuckMesh(const FixGeo& g, ToolMesh& m) {
  if (!g.on) return;
  auto tri = [&](const D3& a, const D3& b, const D3& c, const D3& na, const D3& nb, const D3& nc, int part) {
    const D3 u{b[0] - a[0], b[1] - a[1], b[2] - a[2]}, w{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    if (std::hypot(u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]) < 1e-7) return;  // uten flate
    const D3 *p[3] = {&a, &b, &c}, *n[3] = {&na, &nb, &nc};
    for (int i = 0; i < 3; i++) {
      ToolMesh::V v;
      for (size_t k = 0; k < 3; k++) { v.p[k] = (float)(*p[i])[k]; v.n[k] = (float)(*n[i])[k]; }
      v.part = (uint8_t)part;
      m.reach = std::max(m.reach, std::sqrt((*p[i])[0] * (*p[i])[0] + (*p[i])[1] * (*p[i])[1] + (*p[i])[2] * (*p[i])[2]));
      m.v.push_back(v);
    }
  };
  auto quad = [&](const D3& a, const D3& b, const D3& c, const D3& d, const D3& n, int part) { tri(a, b, c, n, n, n, part); tri(a, c, d, n, n, n, part); };
  auto Z = [&](double w) { return g.zf + g.dir * w; };
  const double zd = g.dir;
  // kjoksen: ytre og indre sylinder med fas foran, og endene
  const int N = 96;
  const double R = g.od / 2, B = g.bore / 2, cf = std::min(4.0, g.h * 0.1), w0 = g.jh, w1 = g.jh + g.h;
  auto ringPt = [&](double r, double w, int i) { const double a = TAU * i / N; return D3{r * std::cos(a), r * std::sin(a), Z(w)}; };
  auto ring = [&](double r0, double wa, double r1, double wb, double nr, double nw, int part) {
    for (int i = 0; i < N; i++) {
      auto nn = [&](int k) { const double a = TAU * k / N; return D3{nr * std::cos(a), nr * std::sin(a), nw * zd}; };
      const D3 a = ringPt(r0, wa, i), b = ringPt(r0, wa, i + 1), c = ringPt(r1, wb, i + 1), d = ringPt(r1, wb, i);
      tri(a, b, c, nn(i), nn(i + 1), nn(i + 1), part); tri(a, c, d, nn(i), nn(i + 1), nn(i), part);
    }
  };
  ring(R, w0 + cf, R, w1, 1, 0, 4); ring(R - cf, w0, R, w0 + cf, 0.7071, -0.7071, 4); ring(B, w0, R - cf, w0, 0, -1, 4); ring(B, w1, R, w1, 0, 1, 4); ring(B, w0, B, w1, -1, 0, 4);
  // bakkene: trappet profil, buet mot emnet, i lag fra toppen og bakover
  bool same = !g.seg;  // står de likt, møtes de midt mellom når de er nær senter
  for (auto& j : g.jaws) same &= j.ri == g.jaws[0].ri;
  for (size_t i = 0; i < g.jaws.size(); i++) {
    const FixGeo::Jaw& j = g.jaws[i];
    double half = TAU / 4;  // til nærmeste nabo, for gjæringen
    if (same) for (size_t k = 0; k < g.jaws.size(); k++) if (k != i) half = std::min(half, std::acos(std::max(-1.0, std::min(1.0, j.c * g.jaws[k].c + j.s * g.jaws[k].s))) / 2);
    const double miter = same && half > 0.01 && half < TAU / 4 - 1e-6 ? 1 / std::tan(half) : 0;
    auto P = [&](const P2& q, double w) { return D3{q[0] * j.c - q[1] * j.s, q[0] * j.s + q[1] * j.c, Z(w)}; };
    auto V = [&](double r, double t, double w) { return D3{r * j.c - t * j.s, r * j.s + t * j.c, w * zd}; };
    const int K = g.seg ? 40 : 10;
    // punkt k av K på tvers, i radius q (buet) eller ytterst
    auto side = [&](double r, double h) { return std::max(0.0, h - std::asin(std::min(1.0, g.gap / 2 / std::max(r, 1e-6)))); };
    auto arc = [&](double r, int k) { const double a = -side(r, j.hl) + (side(r, j.hl) + side(r, j.hr)) * k / K; return P2{r * std::cos(a), r * std::sin(a)}; };
    auto inn = [&](double q, double w, int k) {
      if (g.seg) return arc(std::max(q, g.gap / 2 / std::max(0.01, std::sin(std::min(j.hl, j.hr)))), k);
      const double t = (g.jw / 2 - j.inset(w)) * (2.0 * k / K - 1);
      return P2{std::min(std::max(q > std::fabs(t) ? std::sqrt(q * q - t * t) : 0.0, std::fabs(t) * miter), j.ro - j.inset(w)), t};
    };
    auto out = [&](double w, int k) {
      if (g.seg) return arc(j.ro - j.inset(w), k);
      return P2{j.ro - j.inset(w), (g.jw / 2 - j.inset(w)) * (2.0 * k / K - 1)};
    };
    if (g.seg && std::min(j.hl, j.hr) < 0.01) continue;  // to segmenter på samme plass
    auto flat = [&](double w, double nw, double qa, double qb) {  // på tvers av aksen, fra radius qa ut til qb (0 = ytterst)
      for (int k = 0; k < K; k++) quad(P(inn(qa, w, k), w), P(qb > 0 ? inn(qb, w, k) : out(w, k), w), P(qb > 0 ? inn(qb, w, k + 1) : out(w, k + 1), w), P(inn(qa, w, k + 1), w), V(0, 0, nw), 5);
    };
    const double gr = std::min(g.grip, g.jh);
    flat(0, -1, j.rg, 0); flat(g.jh, 1, gr < g.jh ? j.ri : j.rg, 0);
    if (gr < g.jh && j.ri < j.rg) flat(gr, -1, j.ri, j.rg);
    std::vector<double> W{0, gr, g.jh};
    if (j.top > 0) for (int k = 1; k <= 8; k++) W.push_back(j.top * (1 - std::cos(k * TAU / 32)));
    std::sort(W.begin(), W.end());
    for (size_t l = 0; l + 1 < W.size(); l++) {
      const double wa = W[l], wb = W[l + 1], q = (wa + wb) / 2 < gr ? j.rg : j.ri;
      if (wb - wa < 1e-6) continue;
      // normalen på ytterkanten: rett ut bak radien, og framover i radien
      auto nf = [&](double w) { return w >= j.top ? 0.0 : (j.top - w) / j.top; };
      const double fa = nf(wa), fb = nf(wb), oa = std::sqrt(1 - fa * fa), ob = std::sqrt(1 - fb * fb);
      for (int k = 0; k < K; k++) {
        const P2 a = inn(q, wa, k), b = inn(q, wa, k + 1), c = inn(q, wb, k + 1), d = inn(q, wb, k);
        auto ni = [&](const P2& u) { const double r = std::max(1e-6, std::hypot(u[0], u[1])); return V(-u[0] / r, -u[1] / r, 0); };
        tri(P(a, wa), P(b, wa), P(c, wb), ni(a), ni(b), ni(c), 5); tri(P(a, wa), P(c, wb), P(d, wb), ni(a), ni(c), ni(d), 5);
        const P2 e = out(wa, k), f = out(wa, k + 1), u = out(wb, k + 1), v = out(wb, k);
        auto no = [&](const P2& z, double o, double fw) { if (!g.seg) return V(o, 0, -fw); const double r = std::hypot(z[0], z[1]); return V(z[0] / r * o, z[1] / r * o, -fw); };
        tri(P(e, wa), P(f, wa), P(u, wb), no(e, oa, fa), no(f, oa, fa), no(u, ob, fb), 5); tri(P(e, wa), P(u, wb), P(v, wb), no(e, oa, fa), no(u, ob, fb), no(v, ob, fb), 5);
      }
      for (int k : {0, K}) {
        const P2 a = inn(q, wa, k), b = out(wa, k), c = out(wb, k), d = inn(q, wb, k);
        const double sg = k ? 1 : -1, h = k ? j.hr : j.hl;
        const D3 na = g.seg ? V(-std::sin(h), sg * std::cos(h), 0) : V(0, sg * oa, -fa), nb = g.seg ? na : V(0, sg * ob, -fb);
        tri(P(a, wa), P(b, wa), P(c, wb), na, na, nb, 5); tri(P(a, wa), P(c, wb), P(d, wb), na, nb, nb, 5);
      }
    }
    const double span = j.ro - j.rg;  // skruehoder, der det er plass til dem
    for (double f : {0.42, 0.78}) {
      const double r = j.rg + span * f, q = std::min(std::min(g.seg ? 9.0 : 1e9, g.jw * 0.2), span * 0.14);
      if (q < 1.5 || r + q > j.ro - j.top || (!g.seg && q > g.jw / 2 - j.top)) continue;
      auto at = [&](int k) { const double x = TAU * k / 24; return P({r + q * std::cos(x), q * std::sin(x)}, -0.05); };
      for (int k = 0; k < 24; k++) tri(P({r, 0}, -0.05), at(k), at(k + 1), V(0, 0, -1), V(0, 0, -1), V(0, 0, -1), 3);
    }
  }
}
