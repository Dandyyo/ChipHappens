// Se fixture.h. Målene er typiske for kraftkjoks med gjennomløp (Kitagawa B-200-serien) og standard bakker til dem.
#include "fixture.h"

#include <algorithm>

#include "toolmesh.h"

namespace {
using P2 = std::array<double, 2>;
constexpr double TAU = 6.283185307179586;
struct Row { int size; double od, h, bore, soft[3], hard[3], tall; };
const Row T[4] = {
  {8, 210, 91, 52, {95, 35, 37}, {94, 35, 40}, 80},
  {10, 254, 100, 75, {110, 40, 42}, {110, 40, 40}, 80},
  {12, 304, 110, 91, {130, 50, 50}, {130, 50, 50}, 80},
  {15, 381, 147, 100, {165, 60, 72}, {165, 60, 80}, 120},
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

void Chuck::setSize(int s) { size = s; if (s) { const Row& r = row(s); od = r.od; h = r.h; bore = r.bore; if (jaw < 3) setJaw(jaw); } }
void Chuck::setJaw(int j) {
  jaw = j;
  if (j > 2) return;
  const Row& r = row(size ? size : od < 230 ? 8 : od < 280 ? 10 : od < 340 ? 12 : 15);
  const double* k = j == 1 ? r.hard : r.soft;
  jl = k[0]; jw = k[1]; jh = j == 2 ? r.tall : k[2];
}
bool Chuck::operator==(const Chuck& o) const {
  auto e = [](double a, double b) { return a == b || (std::isnan(a) && std::isnan(b)); };
  return on == o.on && size == o.size && jaw == o.jaw && od == o.od && h == o.h && bore == o.bore && jl == o.jl && jw == o.jw && jh == o.jh && n == o.n && ang == o.ang && grip == o.grip && e(z, o.z) && e(d, o.d);
}

bool FixGeo::inside(const D3& p, double tol) const {
  const double w = depth(p[2]);
  if (w <= tol || w >= jh + h) return false;
  const double r = std::hypot(p[0], p[1]);
  if (w > jh + tol) return r < od / 2 - tol && r > bore / 2 + tol;
  if (r < (w > grip ? ri : rg) + tol) return false;
  double a = std::atan2(p[1], p[0]) - ang * TAU / 360, st = TAU / n;
  a -= std::round(a / st) * st;
  return std::fabs(r * std::sin(a)) < jw / 2 - tol && r * std::cos(a) < ro - tol && std::cos(a) > 0;
}
double FixGeo::turned(const std::vector<P2>& poly) const {
  double w1 = -1e30;
  for (auto& q : poly) w1 = std::max(w1, depth(q[0]));
  if (w1 <= 0 || poly.size() < 3) return 0;
  auto box = [&](double w0, double we, double r0, double r1) {
    const double a = zf + dir * w0, b = zf + dir * we;
    return sat(poly, {{std::min(a, b), r0}, {std::max(a, b), r0}, {std::max(a, b), r1}, {std::min(a, b), r1}});
  };
  const double re = std::hypot(ro, jw / 2);  // ytterste hjørne på bakken når den går rundt
  double d = box(0, std::min(grip, jh), rg, re);
  if (jh > grip) d = std::max(d, box(grip, jh, ri, re));
  return std::max(d, box(jh, jh + h, bore / 2, od / 2));
}

FixGeo placeChuck(const Chuck& c, const nc::Machine& m, const Solid& cur, int sp, double shift) {
  FixGeo g;
  if (!c.on) return g;
  g.on = true; g.dir = sp == 2 ? 1 : -1; g.n = std::max(1, c.n); g.ang = c.ang;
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
    for (auto& s : m.steps) {
      if (s.t == 0 || s.ref || s.mill || (s.sp == 2 ? 2 : 1) != sp) continue;
      for (int k = s.a; k <= s.b; k++) if (std::hypot(m.pts[(size_t)k * 3], m.pts[(size_t)k * 3 + 1]) > 0.35 * cur.rmax) deep = std::max(deep, (m.pts[(size_t)k * 3 + 2] + shift) * g.dir);
    }
    if (deep > -1e29 && g.zf * g.dir < deep + 5 && deep + 5 < end * g.dir - 1) g.zf = (deep + 5) * g.dir;
  }
  // spennradius: største radius emnet har mellom bakkene
  if (!std::isnan(c.d) && c.d > 0) g.rg = c.d / 2;
  else {
    const double z0 = std::min(g.zf, g.zf + g.dir * g.grip), z1 = std::max(g.zf, g.zf + g.dir * g.grip);
    for (int a = 0; a < cur.n[2]; a++) {
      const double z = cur.o[2] + a * cur.h;
      if (z < z0 - cur.h || z > z1 + cur.h) continue;
      for (int b = 0; b < cur.n[1]; b++) {
        const Solid::End* e = nullptr;
        const Solid::Ray* r = cur.ray(0, a, b, &e);
        if (r && r->n) g.rg = std::max(g.rg, std::hypot(std::max(std::fabs((double)e[0].p), std::fabs((double)e[2 * r->n - 1].p)), cur.o[1] + b * cur.h));
      }
    }
    if (g.rg <= 0) g.rg = cur.rmax;
  }
  const double shelf = std::min(15.0, 0.25 * c.jl);
  g.ri = std::max(0.0, g.rg - shelf);
  g.ro = g.ri + c.jl;
  return g;
}

void chuckMesh(const FixGeo& g, ToolMesh& m) {
  if (!g.on) return;
  auto tri = [&](const D3& a, const D3& b, const D3& c, const D3& na, const D3& nb, const D3& nc, int part) {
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
  // bakkene: trappet profil, buet mot emnet
  for (int j = 0; j < g.n; j++) {
    const double an = g.ang * TAU / 360 + TAU * j / g.n, c = std::cos(an), s = std::sin(an);
    auto P = [&](double r, double t, double w) { return D3{r * c - t * s, r * s + t * c, Z(w)}; };
    auto V = [&](double r, double t, double w) { return D3{r * c - t * s, r * s + t * c, w * zd}; };
    auto in = [&](double r, double t) { return r > std::fabs(t) ? std::sqrt(r * r - t * t) : 0.0; };
    const double hw = g.jw / 2, gr = std::min(g.grip, g.jh);
    const int K = 10;
    for (int k = 0; k < K; k++) {
      const double t0 = -hw + g.jw * k / K, t1 = -hw + g.jw * (k + 1) / K, a0 = in(g.rg, t0), a1 = in(g.rg, t1), b0 = in(g.ri, t0), b1 = in(g.ri, t1);
      quad(P(a0, t0, 0), P(g.ro, t0, 0), P(g.ro, t1, 0), P(a1, t1, 0), V(0, 0, -1), 5);               // front
      quad(P(b0, t0, g.jh), P(g.ro, t0, g.jh), P(g.ro, t1, g.jh), P(b1, t1, g.jh), V(0, 0, 1), 5);    // bak
      quad(P(b0, t0, gr), P(a0, t0, gr), P(a1, t1, gr), P(b1, t1, gr), V(0, 0, -1), 5);               // hylle
      const double q = std::max(1e-6, g.rg), q2 = std::max(1e-6, g.ri);
      const D3 na0 = V(-a0 / q, -t0 / q, 0), na1 = V(-a1 / q, -t1 / q, 0), nb0 = V(-b0 / q2, -t0 / q2, 0), nb1 = V(-b1 / q2, -t1 / q2, 0);
      const D3 A = P(a0, t0, 0), Bb = P(a1, t1, 0), C = P(a1, t1, gr), D = P(a0, t0, gr);
      tri(A, Bb, C, na0, na1, na1, 5); tri(A, C, D, na0, na1, na0, 5);
      const D3 E = P(b0, t0, gr), F = P(b1, t1, gr), G = P(b1, t1, g.jh), H = P(b0, t0, g.jh);
      tri(E, F, G, nb0, nb1, nb1, 5); tri(E, G, H, nb0, nb1, nb0, 5);
      quad(P(g.ro, t0, 0), P(g.ro, t1, 0), P(g.ro, t1, g.jh), P(g.ro, t0, g.jh), V(1, 0, 0), 5);      // ytterst
    }
    for (double t : {-hw, hw}) {
      const double a = in(g.rg, t), b = in(g.ri, t);
      const D3 n = V(0, t > 0 ? 1 : -1, 0);
      quad(P(a, t, 0), P(g.ro, t, 0), P(g.ro, t, gr), P(a, t, gr), n, 5);
      quad(P(b, t, gr), P(g.ro, t, gr), P(g.ro, t, g.jh), P(b, t, g.jh), n, 5);
    }
    const double span = g.ro - g.rg;  // skruehoder
    for (double f : {0.42, 0.78}) {
      const double r = g.rg + span * f, q = std::min(g.jw * 0.2, span * 0.14);
      if (q < 1.5) continue;
      for (int k = 0; k < 24; k++) { const double x = TAU * k / 24, y = TAU * (k + 1) / 24; tri(P(r, 0, -0.05), P(r + q * std::cos(x), q * std::sin(x), -0.05), P(r + q * std::cos(y), q * std::sin(y), -0.05), V(0, 0, -1), V(0, 0, -1), V(0, 0, -1), 3); }
    }
  }
}
