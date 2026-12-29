#include "toolmesh.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr double TAU = 6.283185307179586;
using P2 = std::array<double, 2>;
struct B {
  ToolMesh& m;
  void tri(const D3& a, const D3& b, const D3& c, const D3& na, const D3& nb, const D3& nc, int part) {
    const D3 *p[3] = {&a, &b, &c}, *n[3] = {&na, &nb, &nc};
    for (int i = 0; i < 3; i++) {
      ToolMesh::V v;
      double l = std::sqrt((*n[i])[0] * (*n[i])[0] + (*n[i])[1] * (*n[i])[1] + (*n[i])[2] * (*n[i])[2]) + 1e-12, r = 0;
      for (int k = 0; k < 3; k++) { v.p[k] = (float)(*p[i])[k]; v.n[k] = (float)((*n[i])[k] / l); r += (*p[i])[k] * (*p[i])[k]; }
      v.part = (uint8_t)part;
      m.reach = std::max(m.reach, std::sqrt(r));
      m.v.push_back(v);
    }
  }
  void quad(const D3& a, const D3& b, const D3& c, const D3& d, const D3& n, int part) { tri(a, b, c, n, n, n, part); tri(a, c, d, n, n, n, part); }
  // omdreiningsflate mellom to ringer; f(a, th) skalerer radien (spor)
  template <class F> void ring(double a0, double r0, double a1, double r1, int part, int nT, int nA, F&& f) {
    auto pt = [&](double t, double th) { double a = a0 + (a1 - a0) * t, r = (r0 + (r1 - r0) * t) * f(a, th); return D3{r * std::cos(th), r * std::sin(th), a}; };
    auto nrm = [&](double t, double th) {
      const double e = 1e-3;
      D3 p = pt(t, th), q = pt(t, th + e), s = pt(t + (t < 0.5 ? e : -e), th);
      double g = t < 0.5 ? 1 : -1;
      D3 u = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, v = {(s[0] - p[0]) * g, (s[1] - p[1]) * g, (s[2] - p[2]) * g};
      D3 n = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
      double l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
      if (l < 1e-14) return D3{std::cos(th), std::sin(th), 0};
      return n;
    };
    for (int j = 0; j < nA; j++) for (int i = 0; i < nT; i++) {
      double t0 = (double)j / nA, t1 = (double)(j + 1) / nA, h0 = TAU * i / nT, h1 = TAU * (i + 1) / nT;
      D3 a = pt(t0, h0), b = pt(t0, h1), c = pt(t1, h1), d = pt(t1, h0), na = nrm(t0, h0), nb = nrm(t0, h1), nc = nrm(t1, h1), nd = nrm(t1, h0);
      tri(a, b, c, na, nb, nc, part); tri(a, c, d, na, nc, nd, part);
    }
  }
  template <class F> void disc(double a, double r0, double r1, double dir, int part, int nT, F&& f) {
    D3 n = {0, 0, dir};
    for (int i = 0; i < nT; i++) {
      double h0 = TAU * i / nT, h1 = TAU * (i + 1) / nT;
      auto p = [&](double r, double h) { double q = r * f(a, h); return D3{q * std::cos(h), q * std::sin(h), a}; };
      quad(p(r0, h0), p(r1, h0), p(r1, h1), p(r0, h1), n, part);
    }
  }
  // prisme av konveks mangekant; nede krympes den med s mm mot midten (klaringsvinkel)
  void prism(const std::vector<P2>& p, double y1, double y0, double s, int part) {
    size_t n = p.size();
    if (n < 3 || !(y1 > y0)) return;
    double cx = 0, cy = 0;
    for (auto& q : p) { cx += q[0]; cy += q[1]; }
    cx /= (double)n; cy /= (double)n;
    std::vector<P2> b = p;
    for (auto& q : b) { double l = std::hypot(q[0] - cx, q[1] - cy); if (l > 1e-9) { double k = std::max(0.0, 1 - s / l); q = {cx + (q[0] - cx) * k, cy + (q[1] - cy) * k}; } }
    for (size_t i = 0; i < n; i++) {
      size_t j = (i + 1) % n;
      D3 a = {p[i][0], p[i][1], y1}, c = {p[j][0], p[j][1], y1}, d = {b[j][0], b[j][1], y0}, e = {b[i][0], b[i][1], y0};
      double dx = p[j][0] - p[i][0], dy = p[j][1] - p[i][1];
      quad(a, c, d, e, D3{dy, -dx, -s / (y1 - y0) * std::hypot(dx, dy)}, part);
      if (i > 0 && j > 0) { tri({p[0][0], p[0][1], y1}, a, c, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}, part); tri({b[0][0], b[0][1], y0}, e, d, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, part); }
    }
  }
};
// behold delen av mangekanten der p . n >= c
std::vector<P2> clip(const std::vector<P2>& p, double nx, double ny, double c) {
  std::vector<P2> o;
  for (size_t i = 0; i < p.size(); i++) {
    const P2 &a = p[i], &b = p[(i + 1) % p.size()];
    double da = a[0] * nx + a[1] * ny - c, db = b[0] * nx + b[1] * ny - c;
    if (da >= 0) o.push_back(a);
    if ((da > 0) != (db > 0) && std::fabs(da - db) > 1e-12) { double t = da / (da - db); o.push_back({a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t}); }
  }
  return o;
}
}  // namespace

ToolMesh millMesh(const ToolDef& d) {
  ToolMesh m;
  B b{m};
  ToolProfile p = toolProfile(d);
  ToolBody body = toolBody(d);
  auto one = [](double, double) { return 1.0; };
  // spor: antall, dybde og stigning
  int z = 0; double dep = 0, lead = 0;
  const double D = 2 * p.R;
  switch (d.kind) {
    case ToolDef::ENDMILL: z = D <= 3 ? 3 : 4; dep = 0.34; lead = D * 3.1416 / std::tan(35 * TAU / 360); break;
    case ToolDef::BALL: case ToolDef::LOLLI: z = D < 6 ? 2 : 4; dep = 0.3; lead = D * 3.1416 / std::tan(30 * TAU / 360); break;
    case ToolDef::DRILL: z = 2; dep = 0.42; lead = d.ang >= 179 ? D * 9 : D * 3.1416 / std::tan(28 * TAU / 360); break;
    case ToolDef::SPOT: z = 2; dep = 0.35; lead = D * 8; break;
    case ToolDef::CHAMFER: z = 4; dep = 0.25; break;
    case ToolDef::REAM: z = 6; dep = 0.16; break;
    case ToolDef::TAP: z = 3; dep = 0.32; lead = D * 4; break;
    case ToolDef::TMILL: z = 4; dep = 0.22; lead = D * 6; break;
    case ToolDef::FACE: z = std::max(4, (int)std::lround(D / 14)); dep = 0.14; break;
    case ToolDef::TSLOT: z = std::max(6, (int)std::lround(D / 3)); dep = 0.13; break;
  }
  if (z && d.z > 0) z = std::min(d.z, 24);
  auto flute = [&](double a, double th) {
    if (!z) return 1.0;
    double x = th / TAU * z - (lead > 0 ? a / lead * z : 0);
    x -= std::floor(x);  // 0..1 over én tann: rygg, så spor
    double land = 0.45, g = x < land ? 0 : std::sin((x - land) / (1 - land) * TAU / 2);
    return 1 - dep * g;
  };
  const int nT = z ? std::max(48, z * 12) : 40;
  auto segs = p.cut;
  std::sort(segs.begin(), segs.end(), [](auto& x, auto& y) { return x.a0 < y.a0; });
  if (p.ball) {
    double tm = std::acos(std::max(-1.0, std::min(1.0, (p.ballA - p.ballTop) / p.ballR)));
    double pa = p.ballA - p.ballR, pr = 0;
    for (int i = 1; i <= 12; i++) { double t = tm * i / 12, a = p.ballA - p.ballR * std::cos(t), r = p.ballR * std::sin(t); b.ring(pa, pr, a, r, 0, nT, 1, flute); pa = a; pr = r; }
  } else if (!segs.empty() && segs[0].r0 > 1e-6) b.disc(segs[0].a0, 0, segs[0].r0, -1, 0, nT, flute);
  for (auto& s : segs) {
    double L = s.a1 - s.a0;
    b.ring(s.a0, s.r0, s.a1, s.r1, 0, nT, lead > 0 ? std::max(1, std::min(60, (int)std::ceil(L / lead * 28))) : 1, flute);
  }
  double end = p.len, rend = segs.empty() ? p.ballR : segs.back().r1;
  b.disc(end, 0, rend, 1, 0, nT, flute);
  double lr = 0;
  for (auto& s : body.seg) {
    if (std::fabs(s.r0 - lr) > 0.02 && s.a0 > end + 1e-6) b.disc(s.a0, 0, std::max(s.r0, lr), s.r0 > lr ? -1 : 1, s.part == ToolBody::HOLDER ? 2 : 1, 40, one);
    b.ring(s.a0, s.r0, s.a1, s.r1, s.part == ToolBody::HOLDER ? 2 : 1, 40, 1, one);
    lr = s.r1;
  }
  if (!body.seg.empty()) b.disc(body.seg.back().a1, 0, lr, 1, 2, 40, one);
  return m;
}

ToolMesh turnMesh(const ToolDef& d, const TurnShape& sh) {
  ToolMesh m;
  B b{m};
  if (sh.poly.size() < 3) return m;
  double s = insertThick(d);
  // negative plater (N) har rette sider, positive har klaring
  double cl = 7;
  if (d.name.size() > 1) switch (d.name[1]) { case 'N': cl = 0; break; case 'B': cl = 5; break; case 'C': cl = 7; break; case 'P': cl = 11; break; case 'D': cl = 15; break; case 'E': cl = 20; break; default: break; }
  double size = 0, cx = 0, cy = 0;
  for (auto& q : sh.poly) { cx += q[0]; cy += q[1]; }
  cx /= (double)sh.poly.size(); cy /= (double)sh.poly.size();
  for (auto& q : sh.poly) size = std::max(size, std::hypot(q[0] - cx, q[1] - cy));
  b.prism(sh.poly, 0, -s, std::min(size * 0.3, s * std::tan(cl * TAU / 360)), 0);
  if (d.kind == ToolDef::TURN && d.ic != 0) {  // skruen i midten
    double r = d.ic > 0 ? d.ic * 0.2 : 2.2;
    double mx = 0, my = 0, w = 0;  // tyngdepunktet i flaten
    for (size_t i = 0; i < sh.poly.size(); i++) { auto &p = sh.poly[i], &q = sh.poly[(i + 1) % sh.poly.size()]; double c = p[0] * q[1] - q[0] * p[1]; w += c; mx += (p[0] + q[0]) * c; my += (p[1] + q[1]) * c; }
    if (std::fabs(w) > 1e-9) { mx /= 3 * w; my /= 3 * w; }
    std::vector<P2> c;
    for (int i = 0; i < 20; i++) c.push_back({mx + r * std::cos(TAU * i / 20), my + r * std::sin(TAU * i / 20)});
    b.prism(c, 0.15, -0.5, 0, 3);
  }
  if (sh.hold.empty()) return m;
  double far = 0;
  for (auto& q : sh.poly) far = std::max(far, q[0] * sh.az + q[1] * sh.ar);
  const double D = sh.barD;
  if (sh.barL > 0) {  // borestang
    b.prism(sh.hold[0], -s, -0.46 * D, 0, 2);
    auto back = clip(sh.hold[0], sh.az, sh.ar, far * 0.95);
    if (back.size() >= 3) b.prism(back, 0.3 * D, -s, 0, 2);
    double a0 = D * 0.5, L = sh.barL, px = -sh.ar, py = sh.az;
    const int n = 40;
    auto pt = [&](double a, double h) { return D3{sh.barZ + sh.az * a + px * D / 2 * std::cos(h), sh.barR + sh.ar * a + py * D / 2 * std::cos(h), D / 2 * std::sin(h)}; };
    auto nn = [&](double h) { return D3{px * std::cos(h), py * std::cos(h), std::sin(h)}; };
    for (int i = 0; i < n; i++) {
      double h0 = TAU * i / n, h1 = TAU * (i + 1) / n;
      D3 a = pt(a0, h0), c = pt(a0, h1), e = pt(L, h1), f = pt(L, h0);
      b.tri(a, c, e, nn(h0), nn(h1), nn(h1), 2); b.tri(a, e, f, nn(h0), nn(h1), nn(h0), 2);
      b.tri(pt(a0, h0), pt(a0, h1), {sh.barZ + sh.az * a0, sh.barR + sh.ar * a0, 0}, {-sh.az, -sh.ar, 0}, {-sh.az, -sh.ar, 0}, {-sh.az, -sh.ar, 0}, 2);
      b.tri(f, e, {sh.barZ + sh.az * L, sh.barR + sh.ar * L, 0}, {sh.az, sh.ar, 0}, {sh.az, sh.ar, 0}, {sh.az, sh.ar, 0}, 2);
    }
    return m;
  }
  // skaft: hodet under platen, og full høyde bak den
  b.prism(sh.hold[0], -s, -D, 0, 2);
  auto back = clip(sh.hold[0], sh.az, sh.ar, far * 0.95);
  if (back.size() >= 3) b.prism(back, 0, -s, 0, 2);
  for (size_t i = 1; i < sh.hold.size(); i++) b.prism(sh.hold[i], 0, -D, 0, 2);
  return m;
}
