// 3D-modell av emnet: se solid.h
#include "solid.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <numeric>

using namespace nc;

namespace {
constexpr double DEG = PI / 180;
}  // namespace

std::array<double, 3> toMain(const SubXf& xf, int sp, double x, double y, double z) {
  if (sp != 2 || !xf.on) return {x, y, z};
  if (xf.mirY) y = -y;
  if (xf.C != 0) { double c = std::cos(xf.C * DEG), s = std::sin(xf.C * DEG); double nx = x * c - y * s, ny = x * s + y * c; x = nx; y = ny; }
  return {x, y, z - xf.L};
}

/* ---------- Dexel-modellen ---------- */
void Solid::initCyl(double zFront, double len, double dOut, double dIn, bool fine) {
  ok = false;
  if (!(len > 0) || !(dOut > 0) || len > 5000 || dOut > 5000) return;
  rmax = dOut / 2;
  setQ(rmax);
  double rin = std::max(0.0, std::min(dIn / 2, rmax - 0.01));
  nT = (rmax > 120 ? 1080 : rmax > 40 ? 720 : 360) * (fine ? 2 : 1);
  dT = 2 * PI / nT;
  dz = std::max(0.05, std::min(0.6, len / (fine ? 800 : 450)));
  z0 = zFront - len - 2 * dz;
  nZ = (int)std::ceil((len + 4 * dz) / dz);
  iv.assign((size_t)nT * nZ * K * 2, 0);
  n.assign((size_t)nT * nZ, 0);
  tg.assign(iv.size(), 0); ct.assign(n.size(), 0);
  for (int j = 0; j < nZ; j++) {
    double zc = z0 + (j + 0.5) * dz;
    if (zc < zFront - len || zc > zFront) continue;
    for (int i = 0; i < nT; i++) { int c = col(i, j); n[c] = 1; iv[(size_t)c * K * 2] = q(rin); iv[(size_t)c * K * 2 + 1] = q(rmax); }
  }
  ok = true;
}
void Solid::initBox(double x0, double x1, double y0, double y1, double zb, double zt, bool fine) {
  ok = false;
  if (!(x1 > x0) || !(y1 > y0) || !(zt > zb)) return;
  rmax = 0;
  for (double x : {x0, x1}) for (double y : {y0, y1}) rmax = std::max(rmax, std::hypot(x, y));
  setQ(rmax);
  double len = zt - zb;
  nT = (rmax > 120 ? 1080 : rmax > 40 ? 720 : 360) * (fine ? 2 : 1);
  dT = 2 * PI / nT;
  dz = std::max(0.05, std::min(0.6, len / (fine ? 800 : 450)));
  z0 = zb - 2 * dz;
  nZ = (int)std::ceil((len + 4 * dz) / dz);
  iv.assign((size_t)nT * nZ * K * 2, 0);
  n.assign((size_t)nT * nZ, 0);
  tg.assign(iv.size(), 0); ct.assign(n.size(), 0);
  for (int i = 0; i < nT; i++) {
    double th = (i + 0.5) * dT, dx = std::cos(th), dy = std::sin(th);
    double t0 = 0, t1 = 1e30;
    bool any = true;
    auto slab = [&](double o0, double o1, double d) {
      if (std::fabs(d) < 1e-12) { if (0 < o0 || 0 > o1) any = false; return; }
      double a = o0 / d, b = o1 / d;
      if (a > b) std::swap(a, b);
      t0 = std::max(t0, a); t1 = std::min(t1, b);
    };
    slab(x0, x1, dx); slab(y0, y1, dy);
    if (!any || t1 <= t0) continue;
    for (int j = 0; j < nZ; j++) {
      double zc = z0 + (j + 0.5) * dz;
      if (zc < zb || zc > zt) continue;
      int c = col(i, j); n[c] = 1; iv[(size_t)c * K * 2] = q(t0); iv[(size_t)c * K * 2 + 1] = q(t1);
    }
  }
  ok = true;
}
void Solid::sub(int c, float lo, float hi) {
  uint8_t& cnt = n[c];
  if (!cnt || !(hi > lo)) return;
  uint16_t* a = &iv[(size_t)c * K * 2];
  uint16_t L = q(lo), H = q(hi);
  if (H <= L) return;
  const int film = std::max(1, (int)(0.005f / qs));  // hinner under 5 µm er avrunding, ikke materiale
  uint16_t o[2 * (K + 2)];
  uint8_t g[2 * (K + 2)], *t = &tg[(size_t)c * K * 2];
  int m = 0;
  bool ch = false;
  double rem = 0;
  auto sq = [](double x, double y) { return y * y - x * x; };
  for (int k = 0; k < cnt; k++) {
    uint16_t s = a[2 * k], e = a[2 * k + 1];
    if (e <= L || s >= H) { g[m] = t[2 * k]; o[m++] = s; g[m] = t[2 * k + 1]; o[m++] = e; continue; }
    ch = true;
    rem += sq(std::max(s, L), std::min(e, H));
    if (s + film < L) { g[m] = t[2 * k]; o[m++] = s; g[m] = tag; o[m++] = L; }
    if (e > H + film) { g[m] = tag; o[m++] = H; g[m] = t[2 * k + 1]; o[m++] = e; }
  }
  if (!ch) return;
  cut += rem * qs * qs;
  ct[c] = tag;
  int qn = m / 2;
  auto shift = [&](int from) { for (int k = from; k + 1 < qn; k++) for (int e = 0; e < 2; e++) { o[2 * k + e] = o[2 * k + 2 + e]; g[2 * k + e] = g[2 * k + 2 + e]; } };
  while (qn > K) {  // for mange intervaller: fyll det minste hullet eller fjern den tynneste ringen, det som endrer minst
    int bi = 0, bg = 1 << 30, ti = 0, tw = 1 << 30;
    for (int k = 0; k + 1 < qn; k++) { int gap = o[2 * k + 2] - o[2 * k + 1]; if (gap < bg) { bg = gap; bi = k; } }
    for (int k = 0; k < qn; k++) { int th = o[2 * k + 1] - o[2 * k]; if (th < tw) { tw = th; ti = k; } }
    if (tw < bg) shift(ti);
    else { o[2 * bi + 1] = o[2 * bi + 3]; g[2 * bi + 1] = g[2 * bi + 3]; shift(bi + 1); }
    qn--;
  }
  for (int k = 0; k < qn * 2; k++) { a[k] = o[k]; t[k] = g[k]; }
  cnt = (uint8_t)qn;
}
bool Solid::inside(double x, double y, double z, double tol) const {
  if (!ok) return false;
  double r = std::hypot(x, y);
  if (r > rmax) return false;
  double th = std::atan2(y, x);
  if (th < 0) th += 2 * PI;
  int it = std::min(nT - 1, (int)(th / dT));
  int span = std::max(1, (int)std::ceil(tol / dz));
  int jc = (int)std::floor((z - z0) / dz);
  for (int j = jc - span; j <= jc + span; j++) {
    if (j < 0 || j >= nZ) return false;
    int c = col(it, j);
    bool in = false;
    for (int k = 0; k < n[c]; k++) if (r > this->r(c, k, 0) + tol && r < this->r(c, k, 1) - tol) { in = true; break; }
    if (!in) return false;
  }
  return true;
}
double Solid::volume() const {
  double v = 0;
  for (size_t c = 0; c < n.size(); c++) for (int k = 0; k < n[c]; k++) { double a = r((int)c, k, 0), b = r((int)c, k, 1); v += (b * b - a * a) / 2 * dT * dz; }
  return v;
}

/* ---------- Dreiing: skjærets form og sveip ---------- */
namespace {
using P2 = std::array<double, 2>;
double cross(const P2& o, const P2& a, const P2& b) { return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]); }
std::vector<P2> hull(std::vector<P2> p) {
  std::sort(p.begin(), p.end());
  p.erase(std::unique(p.begin(), p.end()), p.end());
  if (p.size() < 3) return p;
  std::vector<P2> h(2 * p.size());
  size_t k = 0;
  for (size_t i = 0; i < p.size(); i++) { while (k >= 2 && cross(h[k - 2], h[k - 1], p[i]) <= 0) k--; h[k++] = p[i]; }
  for (size_t i = p.size() - 1, t = k + 1; i > 0; i--) { while (k >= t && cross(h[k - 2], h[k - 1], p[i - 1]) <= 0) k--; h[k++] = p[i - 1]; }
  h.resize(k - 1);
  return h;
}
double normA(double a) { while (a > PI) a -= 2 * PI; while (a <= -PI) a += 2 * PI; return a; }
void circle(std::vector<P2>& o, double cz, double cr, double R, int n = 16) {
  if (R < 1e-6) { o.push_back({cz, cr}); return; }
  for (int i = 0; i < n; i++) o.push_back({cz + R * std::cos(2 * PI * i / n), cr + R * std::sin(2 * PI * i / n)});
}
// signert radius for dreiing: X med fortegn når Y er 0
double sr(double x, double y) { return std::fabs(y) < 1e-6 ? x : (x >= 0 ? 1 : -1) * std::hypot(x, y); }

TurnShape makeTurnShape(const ToolDef& d, const Machine& m, const std::vector<int>& steps) {
  const auto& P = m.pts;
  // 1. retning fra skjæret mot holderen: snittet av retningene verktøyet trekker seg tilbake i
  double bz = 0, br = 0;
  for (size_t q = 0; q < steps.size(); q++) {
    const Step& s = m.steps[steps[q]];
    if (s.t != 0 || s.ref) continue;
    double z0 = P[s.a * 3 + 2], r0 = sr(P[s.a * 3], P[s.a * 3 + 1]), z1 = P[s.b * 3 + 2], r1 = sr(P[s.b * 3], P[s.b * 3 + 1]);
    double dzv = z1 - z0, drv = std::fabs(r1) - std::fabs(r0), L = std::hypot(dzv, drv);
    if (L < 0.01) continue;
    bool afterFeed = q > 0 && m.steps[steps[q - 1]].t > 0, beforeFeed = q + 1 < steps.size() && m.steps[steps[q + 1]].t > 0;
    if (afterFeed) { bz += dzv / L; br += drv / L; }
    if (beforeFeed) { bz -= 0.5 * dzv / L; br -= 0.5 * drv / L; }
  }
  const Step& s0 = m.steps[steps.front()];
  int sp = s0.sp;
  // mating inn til og ut fra konturen peker også mot holderen, f.eks. X16 -> X14 før retrett i en boring
  double fr = 0, fl = 0, r0a = -1;
  for (size_t q = 0; q < steps.size(); q++) {
    const Step& s = m.steps[steps[q]];
    if (s.ref) continue;
    double z0 = P[s.a * 3 + 2], r0 = std::fabs(sr(P[s.a * 3], P[s.a * 3 + 1])), z1 = P[s.b * 3 + 2], r1 = std::fabs(sr(P[s.b * 3], P[s.b * 3 + 1]));
    if (s.t == 0) continue;
    double Lm = std::hypot(z1 - z0, r1 - r0);
    if (Lm < 0.01) continue;
    if (r0a < 0) r0a = r0;  // radius der første mating starter
    fr += Lm * (r0 + r1) / 2; fl += Lm;
    bool first = q > 0 && m.steps[steps[q - 1]].t == 0 && !m.steps[steps[q - 1]].ref, last = q + 1 < steps.size() && m.steps[steps[q + 1]].t == 0;
    if (first == last) continue;
    double w = last ? 0.3 : -0.3;
    bz += w * (z1 - z0) / Lm; br += w * (r1 - r0) / Lm;
  }
  if (fl > 0 && r0a >= 0 && std::fabs(r0a - fr / fl) > 0.2) br += r0a > fr / fl ? 0.3 : -0.3;
  if (std::hypot(bz, br) < 0.2) {
    if (s0.hasV) { bz = s0.v[2]; br = std::hypot(s0.v[0], s0.v[1]); }
    else { bz = sp == 2 ? -1 : 1; br = 1; }
  }
  double beta = std::atan2(br, bz);
  if (d.kind == ToolDef::GROOVE || d.kind == ToolDef::THREAD) {  // står langs eller på tvers av verktøyaksen
    double base = s0.hasV ? std::atan2(std::hypot(s0.v[0], s0.v[1]), s0.v[2]) : 0;
    double k = std::round(normA(beta - base) / (PI / 2));
    beta = normA(base + k * PI / 2);
    bz = std::cos(beta); br = std::sin(beta);
  }
  double R = std::max(0.02, d.R);
  TurnShape sh;
  sh.beta = beta; sh.tool = s0.ti;
  // på aksen: bor
  bool axial = true;
  for (int si : steps) { const Step& s = m.steps[si]; if (s.t == 0) continue; for (int k = s.a; k <= s.b; k++) if (std::fabs(P[k * 3]) > 0.05 || std::fabs(P[k * 3 + 1]) > 0.05) { axial = false; break; } if (!axial) break; }
  if (d.round() || (axial && d.kind == ToolDef::UNKNOWN)) {
    double ez = bz >= 0 ? 1 : -1;
    ToolProfile tp = toolProfile(d);
    std::vector<P2> pts;
    if (tp.ball) circle(pts, ez * tp.ballA, 0, tp.ballR, 24);
    double Lx = std::max(tp.len, 12.0);  // boret fjerner også det som ligger bak skjæret
    for (auto& g : tp.cut) for (double sgn : {1.0, -1.0}) { pts.push_back({ez * g.a0, sgn * g.r0}); pts.push_back({ez * g.a1, sgn * g.r1}); }
    if (d.kind == ToolDef::DRILL) for (double sgn : {1.0, -1.0}) pts.push_back({ez * Lx, sgn * tp.R});
    sh.poly = hull(pts);
    return sh;
  }
  const double L = d.lc > 0 ? d.lc : 12;
  if (d.kind == ToolDef::GROOVE) {
    // bredde: største avstand mellom nabostikk, minst 2 x radius
    double w = d.w;
    if (w <= 0) {
      std::vector<double> off;
      double ez = std::cos(beta), er = std::sin(beta);
      for (int si : steps) {
        const Step& s = m.steps[si];
        if (s.t == 0) continue;
        double z0 = P[s.a * 3 + 2], r0 = std::fabs(sr(P[s.a * 3], P[s.a * 3 + 1])), z1 = P[s.b * 3 + 2], r1 = std::fabs(sr(P[s.b * 3], P[s.b * 3 + 1]));
        double dzv = z1 - z0, drv = r1 - r0, Lm = std::hypot(dzv, drv);
        if (Lm < 0.5 || std::fabs(dzv * er - drv * ez) / Lm > 0.15) continue;  // ikke et stikk langs holderen
        off.push_back(-z0 * er + r0 * ez);
      }
      std::sort(off.begin(), off.end());
      // sidesteget mellom stikk er vanligvis 70–85 % av bredden
      double mx = 0;
      for (size_t i = 1; i < off.size(); i++) { double g = off[i] - off[i - 1]; if (g > 0.05 && g < 8) mx = std::max(mx, g); }
      w = std::max(2 * R, std::min(8.0, mx * 1.25));
      if (mx <= 0) w = std::max(2 * R, std::max(3.0, 4 * R));
    }
    sh.w = w;
    double ez = std::cos(beta), er = std::sin(beta), pz = -er, pr = ez;
    double hw = w / 2;
    if (R > hw) R = hw;
    // programmert punkt: midt på, venstre/ytre eller høyre/indre hjørne
    if (std::fabs(er) > std::fabs(ez) ? pz > 0 : pr < 0) { pz = -pz; pr = -pr; }
    double off = d.ref == 1 ? -hw : d.ref == 2 ? hw : 0;
    std::vector<P2> pts;
    double cz = ez * R + pz * off, cr = er * R + pr * off;
    sh.cz = cz; sh.cr = cr;
    circle(pts, cz + pz * (hw - R), cr + pr * (hw - R), R);
    circle(pts, cz - pz * (hw - R), cr - pr * (hw - R), R);
    pts.push_back({ez * L + pz * (off + hw), er * L + pr * (off + hw)});
    pts.push_back({ez * L + pz * (off - hw), er * L + pr * (off - hw)});
    sh.poly = hull(pts);
    return sh;
  }
  double ang = std::max(10.0, std::min(170.0, d.ang)) * DEG;
  // 2. banens retninger: mm mating per grad (linjens vinkel, 0–180°). Inn- og utkjøring teller nesten ikke.
  double hist[180] = {};
  for (size_t q = 0; q < steps.size(); q++) {
    const Step& s = m.steps[steps[q]];
    if (s.t == 0 || s.t == 4 || s.ref) continue;
    bool edge = q == 0 || q + 1 == steps.size() || m.steps[steps[q - 1]].t == 0 || m.steps[steps[q + 1]].t == 0;
    for (int k = s.a; k < s.b; k++) {
      double dzv = P[(k + 1) * 3 + 2] - P[k * 3 + 2];
      double drv = std::fabs(sr(P[(k + 1) * 3], P[(k + 1) * 3 + 1])) - std::fabs(sr(P[k * 3], P[k * 3 + 1]));
      double Lm = std::hypot(dzv, drv);
      if (!(Lm > 0.004)) continue;
      double t = std::atan2(drv, dzv) / DEG;
      int i = ((int)std::lround(t) % 180 + 180) % 180;
      hist[i] += (edge ? 0.02 : 1) * Lm;
    }
  }
  // lengden av banen som ligger inne i en plate med midtlinje c (grader)
  double half = ang / DEG / 2;
  auto gouge = [&](double c) {
    double g = 0;
    for (int i = (int)std::ceil(c - half + 0.6); i <= (int)std::floor(c + half - 0.6); i++) g += hist[((i % 180) + 180) % 180];
    return g;
  };
  sh.gouge = 0;
  double e0, a = ang, bd = beta / DEG;
  if (d.kr > 0 && d.shape != 'R') {
    // innstillingsvinkelen måles fra materetningen mot spindelen; skjærkanten ligger da i 180° - κ
    double sz = bz >= 0 ? 1 : -1, srr = br >= 0 ? 1 : -1;
    double lead = PI - d.kr * DEG, back = lead - ang;
    auto mir = [&](double t) { return std::atan2(srr * std::sin(t), sz * std::cos(t)); };
    double t0 = normA(mir(lead) - beta), t1 = normA(mir(back) - beta);
    if (normA(t1 - t0) < 0) std::swap(t0, t1);
    e0 = t0;
    sh.gouge = gouge(bd + e0 / DEG + half);
  } else if (d.shape == 'R') e0 = -a / 2;
  else {
    // stillingen nærmest beta der platen går klar av hele konturen
    double best = 1e30, bo = 0;
    for (int k = 0; k <= 170; k++) for (int sg : {1, -1}) {
      double o = sg * k * 0.5, c = gouge(bd + o) + k * 0.0005;
      if (c < best) { best = c; bo = o; }
    }
    sh.gouge = gouge(bd + bo);
    // midt i det frie området, så begge kanter får klaring
    double l = bo, h = bo;
    while (l > bo - 40 && gouge(bd + l - 0.5) <= sh.gouge + 1e-6) l -= 0.5;
    while (h < bo + 40 && gouge(bd + h + 0.5) <= sh.gouge + 1e-6) h += 0.5;
    if (h - l < 60) bo = std::fabs(bo) < 1e-9 ? std::max(l + std::min(2.0, (h - l) / 2), std::min(h - std::min(2.0, (h - l) / 2), 0.0)) : bo + (bo > 0 ? std::min(2.0, (h - bo) / 2) : -std::min(2.0, (bo - l) / 2));
    e0 = bo * DEG - a / 2;
  }
  sh.poly = insertPoly(d, beta, e0, a, sh.cz, sh.cr);
  return sh;
}

void turnSweep(Solid& S, double za, double ra, double zb, double rb, const TurnShape& sh) {
  if (sh.poly.empty()) return;
  std::vector<P2> pts;
  pts.reserve(sh.poly.size() * 2);
  for (auto& p : sh.poly) { pts.push_back({za + p[0], ra + p[1]}); pts.push_back({zb + p[0], rb + p[1]}); }
  auto h = hull(pts);
  if (h.size() < 2) return;
  double zl = 1e30, zh = -1e30;
  for (auto& p : h) { zl = std::min(zl, p[0]); zh = std::max(zh, p[0]); }
  int j0 = std::max(0, (int)std::floor((zl - S.z0) / S.dz)), j1 = std::min(S.nZ - 1, (int)std::floor((zh - S.z0) / S.dz));
  size_t hn = h.size();
  for (int j = j0; j <= j1; j++) {
    double zc = S.z0 + (j + 0.5) * S.dz;
    double lo = 1e30, hi = -1e30;
    for (size_t e = 0; e < hn; e++) {
      const P2& a = h[e];
      const P2& b = h[(e + 1) % hn];
      if ((a[0] <= zc && b[0] >= zc) || (b[0] <= zc && a[0] >= zc)) {
        double r = std::fabs(b[0] - a[0]) < 1e-12 ? std::min(a[1], b[1]) : a[1] + (b[1] - a[1]) * (zc - a[0]) / (b[0] - a[0]);
        double r2 = std::fabs(b[0] - a[0]) < 1e-12 ? std::max(a[1], b[1]) : r;
        lo = std::min(lo, r); hi = std::max(hi, r2);
      }
    }
    if (hi < lo) continue;
    double r0, r1;  // til absolutt radius
    if (lo <= 0 && hi >= 0) { r0 = 0; r1 = std::max(-lo, hi); }
    else if (hi < 0) { r0 = -hi; r1 = -lo; }
    else { r0 = lo; r1 = hi; }
    if (r0 >= S.rmax) continue;
    float f0 = (float)r0, f1 = (float)std::min(r1, S.rmax + 1);
    for (int i = 0; i < S.nT; i++) S.sub(S.col(i, j), f0, f1);
  }
}

// Gjenge: platen følger skruelinjen, så hver vinkel får sine egne riller
void threadCut(Solid& S, double za, double ra, double zb, double rb, double lead, const TurnShape& sh) {
  if (sh.poly.size() < 3) return;
  double zl = 1e30, zh = -1e30;
  for (auto& p : sh.poly) { zl = std::min(zl, p[0]); zh = std::max(zh, p[0]); }
  // profilen per z-rute i forhold til spissen, lest av med fin deling
  auto range = [&](double z, double& lo, double& hi) {
    lo = 1e30; hi = -1e30;
    size_t n = sh.poly.size();
    for (size_t e = 0; e < n; e++) {
      const P2 &a = sh.poly[e], &b = sh.poly[(e + 1) % n];
      if ((a[0] <= z && b[0] >= z) || (b[0] <= z && a[0] >= z)) {
        double r = std::fabs(b[0] - a[0]) < 1e-12 ? std::min(a[1], b[1]) : a[1] + (b[1] - a[1]) * (z - a[0]) / (b[0] - a[0]);
        lo = std::min(lo, r); hi = std::max(hi, std::fabs(b[0] - a[0]) < 1e-12 ? std::max(a[1], b[1]) : r);
      }
    }
    return hi >= lo;
  };
  double len = std::fabs(zb - za), dir = zb >= za ? 1 : -1;
  int turns = (int)std::ceil(len / lead) + 1;
  for (int i = 0; i < S.nT; i++) {
    double off = (i + 0.5) / S.nT * lead;
    for (int k = 0; k < turns; k++) {
      double d = off + k * lead;
      if (d > len) break;
      double zt = za + dir * d, rt = ra + (rb - ra) * (len > 0 ? d / len : 0);
      int j0 = std::max(0, (int)std::floor((zt + zl - S.z0) / S.dz)), j1 = std::min(S.nZ - 1, (int)std::floor((zt + zh - S.z0) / S.dz));
      for (int j = j0; j <= j1; j++) {
        double lo, hi;
        if (!range(S.z0 + (j + 0.5) * S.dz - zt, lo, hi)) continue;
        lo = std::max(0.0, lo + rt); hi += rt;
        if (hi > lo && lo < S.rmax) S.sub(S.col(i, j), (float)lo, (float)std::min(hi, S.rmax + 1));
      }
    }
  }
}

/* ---------- Fresing: verktøyet som legeme ---------- */
struct MillTool { ToolProfile p; double R, Lt; };
MillTool millTool(const ToolDef& d) { MillTool t; t.p = toolProfile(d); t.R = t.p.R; t.Lt = std::max(t.p.len, t.p.ball ? t.p.ballTop : 0.0); return t; }
// stråle fra aksen: punkt (r cos th, r sin th, zc). Intervaller av r inne i verktøyet med spiss P og akse v.
template <class F> void rayTool(const MillTool& t, const double P[3], const double v[3], double c, double s, double zc, F&& add) {
  double w[3] = {-P[0], -P[1], zc - P[2]}, d[3] = {c, s, 0};
  double wv = w[0] * v[0] + w[1] * v[1] + w[2] * v[2], dv = d[0] * v[0] + d[1] * v[1];
  double q0[3] = {w[0] - wv * v[0], w[1] - wv * v[1], w[2] - wv * v[2]}, q1[3] = {d[0] - dv * v[0], d[1] - dv * v[1], d[2] - dv * v[2]};
  double A = q1[0] * q1[0] + q1[1] * q1[1] + q1[2] * q1[2], B = 2 * (q0[0] * q1[0] + q0[1] * q1[1] + q0[2] * q1[2]), C0 = q0[0] * q0[0] + q0[1] * q0[1] + q0[2] * q0[2];
  // a(r) = wv + r dv langs aksen
  auto axial = [&](double a0, double a1, double& l, double& h) {  // r der a i [a0, a1]
    if (std::fabs(dv) < 1e-12) { if (wv < a0 || wv > a1) return false; l = -1e30; h = 1e30; return true; }
    double x = (a0 - wv) / dv, y = (a1 - wv) / dv;
    l = std::min(x, y); h = std::max(x, y); return true;
  };
  // qa r^2 + qb r + qc <= 0: opptil to intervaller
  auto quad = [&](double qa, double qb, double qc, double out[4]) {
    const double INF = 1e30;
    if (std::fabs(qa) < 1e-12) {
      if (std::fabs(qb) < 1e-12) { if (qc > 0) return 0; out[0] = -INF; out[1] = INF; return 1; }
      double x = -qc / qb;
      if (qb > 0) { out[0] = -INF; out[1] = x; } else { out[0] = x; out[1] = INF; }
      return 1;
    }
    double D = qb * qb - 4 * qa * qc;
    if (D < 0) { if (qa < 0) { out[0] = -INF; out[1] = INF; return 1; } return 0; }
    double sq = std::sqrt(D), x = (-qb - sq) / (2 * qa), y = (-qb + sq) / (2 * qa);
    if (x > y) std::swap(x, y);
    if (qa > 0) { out[0] = x; out[1] = y; return 1; }
    out[0] = -INF; out[1] = x; out[2] = y; out[3] = INF; return 2;
  };
  auto both = [&](double al, double ah, double qa, double qb, double qc) {
    double q[4];
    int nq = quad(qa, qb, qc, q);
    for (int k = 0; k < nq; k++) add(std::max(al, q[2 * k]), std::min(ah, q[2 * k + 1]));
  };
  double al, ah;
  if (t.p.ball) {
    double R = t.p.ballR, A0 = t.p.ballA;
    double e[3] = {-P[0] - v[0] * A0, -P[1] - v[1] * A0, zc - P[2] - v[2] * A0};
    if (axial(-1e-9, t.p.ballTop, al, ah)) both(al, ah, 1, 2 * (e[0] * c + e[1] * s), e[0] * e[0] + e[1] * e[1] + e[2] * e[2] - R * R);
  }
  for (auto& g : t.p.cut) {  // kjeglestubb: |q| <= f0 + f1 r
    if (!axial(g.a0, g.a1, al, ah)) continue;
    double k = (g.r1 - g.r0) / std::max(1e-9, g.a1 - g.a0), f0 = g.r0 + k * (wv - g.a0), f1 = k * dv;
    both(al, ah, A - f1 * f1, B - 2 * f0 * f1, C0 - f0 * f0);
  }
}
// alle stråler som kan treffe boksen
template <class F> void eachRay(const Solid& S, double x0, double x1, double y0, double y1, double zl, double zh, F&& f) {
  double nx = x0 > 0 ? x0 : x1 < 0 ? -x1 : 0, ny = y0 > 0 ? y0 : y1 < 0 ? -y1 : 0;
  if (std::hypot(nx, ny) > S.rmax) return;
  int j0 = std::max(0, (int)std::floor((zl - S.z0) / S.dz)), j1 = std::min(S.nZ - 1, (int)std::floor((zh - S.z0) / S.dz));
  if (j0 > j1) return;
  int i0 = 0, i1 = S.nT - 1;
  if (!(x0 <= 0 && x1 >= 0 && y0 <= 0 && y1 >= 0)) {
    double cA = std::atan2((y0 + y1) / 2, (x0 + x1) / 2), mn = 0, mx = 0;
    for (double x : {x0, x1}) for (double y : {y0, y1}) { double a = normA(std::atan2(y, x) - cA); mn = std::min(mn, a); mx = std::max(mx, a); }
    i0 = (int)std::floor((cA + mn) / S.dT) - 1; i1 = std::min(i0 + S.nT - 1, (int)std::floor((cA + mx) / S.dT) + 1);
  }
  for (int ii = i0; ii <= i1; ii++) {
    int i = ((ii % S.nT) + S.nT) % S.nT;
    for (int j = j0; j <= j1; j++) { int c = S.col(i, j); if (S.n[c]) f(i, j, c); }
  }
}
void millStamp(Solid& S, const MillTool& t, const double P[3], const double v[3], const std::vector<double>& cs, const std::vector<double>& sn) {
  double E[3] = {P[0] + v[0] * t.Lt, P[1] + v[1] * t.Lt, P[2] + v[2] * t.Lt};
  double R = t.R + 0.01;
  eachRay(S, std::min(P[0], E[0]) - R, std::max(P[0], E[0]) + R, std::min(P[1], E[1]) - R, std::max(P[1], E[1]) + R, std::min(P[2], E[2]) - R, std::max(P[2], E[2]) + R, [&](int i, int j, int c) {
    // alle verktøyene er konvekse i den skjærende delen: ett samlet intervall
    double lo = 1e30, hi = -1e30;
    rayTool(t, P, v, cs[i], sn[i], S.z0 + (j + 0.5) * S.dz, [&](double l, double h) { if (h >= l) { lo = std::min(lo, l); hi = std::max(hi, h); } });
    lo = std::max(lo, 0.0);
    if (hi > lo) S.sub(c, (float)lo, (float)hi);
  });
}
// Rett bevegelse på tvers av verktøyaksen: profilen sveiper et eksakt prisme mellom endene
void millPrism(Solid& S, const MillTool& t, const std::array<double, 3>& a, const std::array<double, 3>& b, const double v[3], const std::vector<double>& cs, const std::vector<double>& sn) {
  double u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, L = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
  if (L < 1e-9 || t.p.cut.empty()) return;
  for (double& x : u) x /= L;
  double w[3] = {v[1] * u[2] - v[2] * u[1], v[2] * u[0] - v[0] * u[2], v[0] * u[1] - v[1] * u[0]};
  double h0 = 1e30, h1 = -1e30;
  for (auto& g : t.p.cut) { h0 = std::min(h0, g.a0); h1 = std::max(h1, g.a1); }
  double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30};
  for (int k = 0; k < 8; k++) for (int q = 0; q < 3; q++) {
    double x = a[q] + (k & 1 ? L : 0) * u[q] + (k & 2 ? h1 : h0) * v[q] + (k & 4 ? t.R : -t.R) * w[q];
    lo[q] = std::min(lo[q], x); hi[q] = std::max(hi[q], x);
  }
  eachRay(S, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], [&](int i, int j, int c) {
    double zc = S.z0 + (j + 0.5) * S.dz, l = 1e30, h = -1e30;
    auto lin = [&](const double* x, double& o, double& d) { o = -a[0] * x[0] - a[1] * x[1] + (zc - a[2]) * x[2]; d = cs[i] * x[0] + sn[i] * x[1]; };
    double ou, du, ov, dv, ow, dw;
    lin(u, ou, du); lin(v, ov, dv); lin(w, ow, dw);
    double T0 = 0, T1 = 1e30;
    // d * r <= m
    auto half = [](double d, double m, double& t0, double& t1) { if (std::fabs(d) < 1e-12) { if (m < 0) t1 = -1; } else if (d > 0) t1 = std::min(t1, m / d); else t0 = std::max(t0, m / d); };
    half(du, L - ou, T0, T1); half(-du, ou, T0, T1);
    if (T1 <= T0) return;
    for (auto& g : t.p.cut) {
      if (!(g.a1 > g.a0)) continue;
      double t0 = T0, t1 = T1, k = (g.r1 - g.r0) / (g.a1 - g.a0);  // |w| <= r0 + k (h - a0)
      half(dv, g.a1 - ov, t0, t1); half(-dv, ov - g.a0, t0, t1);
      double m = g.r0 + k * (ov - g.a0);
      half(dw - k * dv, m - ow, t0, t1); half(-dw - k * dv, m + ow, t0, t1);
      if (t1 > t0) { l = std::min(l, t0); h = std::max(h, t1); }
    }
    if (h > l) S.sub(c, (float)l, (float)h);
  });
}
// Kule langs en rett linje: eksakt kapsel mellom de to sentrene. n, top: kula skjærer bare opp til halsen (lollipop)
void millCapsule(Solid& S, const double a[3], const double b[3], double R, const double* n, double top, const std::vector<double>& cs, const std::vector<double>& sn) {
  double u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, L = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
  if (L > 1e-9) for (double& x : u) x /= L; else { u[0] = 1; u[1] = u[2] = 0; L = 0; }
  eachRay(S, std::min(a[0], b[0]) - R, std::max(a[0], b[0]) + R, std::min(a[1], b[1]) - R, std::max(a[1], b[1]) + R, std::min(a[2], b[2]) - R, std::max(a[2], b[2]) + R, [&](int i, int j, int c) {
    double zc = S.z0 + (j + 0.5) * S.dz, l = 1e30, h = -1e30;
    for (const double* e : {a, b}) {  // kulene
      double B = -(e[0] * cs[i] + e[1] * sn[i]), C = e[0] * e[0] + e[1] * e[1] + (zc - e[2]) * (zc - e[2]) - R * R, D = B * B - C;
      if (D > 0) { D = std::sqrt(D); l = std::min(l, -B - D); h = std::max(h, -B + D); }
    }
    double o = -a[0] * u[0] - a[1] * u[1] + (zc - a[2]) * u[2], d = cs[i] * u[0] + sn[i] * u[1];
    double q0[3] = {-a[0] - o * u[0], -a[1] - o * u[1], zc - a[2] - o * u[2]}, q1[3] = {cs[i] - d * u[0], sn[i] - d * u[1], -d * u[2]};
    double A = q1[0] * q1[0] + q1[1] * q1[1] + q1[2] * q1[2], B = q0[0] * q1[0] + q0[1] * q1[1] + q0[2] * q1[2], C = q0[0] * q0[0] + q0[1] * q0[1] + q0[2] * q0[2] - R * R;
    double t0 = -1e30, t1 = 1e30;
    bool ok = L > 0;
    if (ok) {
      if (A < 1e-12) ok = C <= 0;
      else { double D = B * B - A * C; if (D <= 0) ok = false; else { D = std::sqrt(D); t0 = (-B - D) / A; t1 = (-B + D) / A; } }
    }
    if (ok) {
      if (std::fabs(d) < 1e-12) ok = o >= 0 && o <= L;
      else { double p = -o / d, q = (L - o) / d; t0 = std::max(t0, std::min(p, q)); t1 = std::min(t1, std::max(p, q)); }
    }
    if (ok && t1 > t0) { l = std::min(l, t0); h = std::max(h, t1); }
    l = std::max(l, 0.0);
    if (n) {
      double on = -a[0] * n[0] - a[1] * n[1] + (zc - a[2]) * n[2], dn = cs[i] * n[0] + sn[i] * n[1];
      if (std::fabs(dn) < 1e-12) { if (on > top) return; } else if (dn > 0) h = std::min(h, (top - on) / dn); else l = std::max(l, (top - on) / dn);
    }
    if (h > l) S.sub(c, (float)l, (float)h);
  });
}

void applyStep(Solid& S, const SolidRun& run, const Machine& m, int i, const std::vector<double>& cs, const std::vector<double>& sn) {
  const Step& s = m.steps[i];
  if (s.t == 0 || s.ref) return;
  const auto& P = m.pts;
  S.tag = s.ti >= 0 && s.ti < (int)run.tagOf.size() ? run.tagOf[s.ti] : 0;
  if (!s.mill) {
    int k = i < (int)run.shapeOf.size() ? run.shapeOf[i] : -1;
    if (k < 0) return;
    const TurnShape& sh = run.shapes[k];
    double shift = s.sp == 2 && run.xf.on ? -run.xf.L : 0;
    if (s.t == 4 && s.ti >= 0 && s.ti < (int)run.defs.size() && run.defs[s.ti].kind == ToolDef::THREAD) {
      double lead = s.F > 20 && s.S > 0 ? s.F / s.S : s.F;  // mm/omdr, eller mm/min delt på turtallet
      double za = P[s.a * 3 + 2], zb = P[s.b * 3 + 2];
      if (lead > 4 * S.dz && std::fabs(zb - za) > lead && std::fabs(zb - za) / lead < 500) {
        threadCut(S, za + shift, std::fabs(sr(P[s.a * 3], P[s.a * 3 + 1])), zb + shift, std::fabs(sr(P[s.b * 3], P[s.b * 3 + 1])), lead, sh);
        return;
      }
    }
    auto cp = run.compOf.find(i);
    int n = cp != run.compOf.end() ? (int)cp->second.size() - 1 : s.b - s.a;
    for (int q0 = 0; q0 < n; q0++) {
      double za, ra, zb, rb;
      if (cp != run.compOf.end()) {  // senteret av neseradien: flytt formen tilbake til spissen
        auto &A = cp->second[q0], &B = cp->second[q0 + 1];
        ra = sr(A[0], A[1]); rb = sr(B[0], B[1]);
        ra -= (ra < 0 ? -1 : 1) * sh.cr; rb -= (rb < 0 ? -1 : 1) * sh.cr;
        za = A[2] - sh.cz + shift; zb = B[2] - sh.cz + shift;
      } else {
        int q = s.a + q0;
        za = P[q * 3 + 2] + shift; ra = sr(P[q * 3], P[q * 3 + 1]); zb = P[(q + 1) * 3 + 2] + shift; rb = sr(P[(q + 1) * 3], P[(q + 1) * 3 + 1]);
      }
      if (ra * rb < 0) {  // går over senter: del i to
        double f = ra / (ra - rb), zc = za + (zb - za) * f;
        turnSweep(S, za, std::fabs(ra), zc, 0, sh);
        turnSweep(S, zc, 0, zb, std::fabs(rb), sh);
      } else turnSweep(S, za, std::fabs(ra), zb, std::fabs(rb), sh);
    }
    return;
  }
  if (s.ti < 0 || s.ti >= (int)run.defs.size()) return;
  const ToolDef& d = run.defs[s.ti];
  if (!d.round()) return;
  MillTool t = millTool(d);
  double v[3] = {0, 0, 1};
  // aksen følger med når B eller C går under bevegelsen
  auto axis = [&](double f) {
    V3 w = stepAxis(s, f);
    if (s.sp == 2 && run.xf.on) { auto q = toMain(run.xf, 2, w[0], w[1], w[2] + run.xf.L); w = {q[0], q[1], q[2]}; }
    for (int k = 0; k < 3; k++) v[k] = w[k];
  };
  if (s.hasV) { v[0] = s.v[0]; v[1] = s.v[1]; v[2] = s.v[2]; double l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); if (l > 1e-9) for (double& x : v) x /= l; else { v[0] = 0; v[1] = 0; v[2] = 1; } }
  if (s.sp == 2 && run.xf.on) { auto q = toMain(run.xf, 2, v[0], v[1], v[2] + run.xf.L); v[0] = q[0]; v[1] = q[1]; v[2] = q[2]; }
  // stempelavstand: bølgene mellom to stempler skal være under 0,01 mm
  double step = std::max(0.05, std::min(1.0, 2 * std::sqrt(2 * t.R * 0.01)));
  auto cp = run.compOf.find(i);
  const std::vector<std::array<double, 3>>* C = cp != run.compOf.end() ? &cp->second : nullptr;
  auto at = [&](int q) { return C ? toMain(run.xf, s.sp, (*C)[q][0], (*C)[q][1], (*C)[q][2]) : toMain(run.xf, s.sp, P[q * 3], P[q * 3 + 1], P[q * 3 + 2]); };
  int qa = C ? 0 : s.a, qb = C ? (int)C->size() - 1 : s.b;
  auto p0 = at(qa);
  if (s.rotV) axis(0);
  millStamp(S, t, p0.data(), v, cs, sn);
  double carry = 0;
  for (int q = qa; q < qb; q++) {
    auto a = at(q), b = at(q + 1);
    double L = std::sqrt((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2]));
    if (L < 1e-9) continue;
    const bool lolli = t.p.ball && t.p.cut.empty();
    const double vu = ((b[0] - a[0]) * v[0] + (b[1] - a[1]) * v[1] + (b[2] - a[2]) * v[2]) / L;
    if (t.p.ball && (!lolli || std::fabs(vu) < 0.02)) {  // kulen sveiper en kapsel
      double A[3], B[3];
      if (s.rotV) axis((double)(q - qa) / (qb - qa));
      for (int k = 0; k < 3; k++) A[k] = a[k] + v[k] * t.p.ballA;
      if (s.rotV) axis((double)(q - qa + 1) / (qb - qa));
      for (int k = 0; k < 3; k++) B[k] = b[k] + v[k] * t.p.ballA;
      double nn[3];
      for (int k = 0; k < 3; k++) nn[k] = v[k] - vu * (b[k] - a[k]) / L;
      millCapsule(S, A, B, t.p.ballR, lolli ? nn : nullptr, t.p.ballTop - t.p.ballA, cs, sn);
      if (lolli) { carry = 0; continue; }
    }
    if (!lolli && (!s.rotV || std::fabs(v[2]) > 1 - 1e-9) && std::fabs((b[0] - a[0]) * v[0] + (b[1] - a[1]) * v[1] + (b[2] - a[2]) * v[2]) < 1e-5 * L + 1e-7) {
      millPrism(S, t, a, b, v, cs, sn);
      millStamp(S, t, b.data(), v, cs, sn);
      carry = 0;
      continue;
    }
    // langs aksen (boring, nedføring, tilbaketrekk): sylinderen dekker mellomrommet selv
    double al = (b[0] - a[0]) * v[0] + (b[1] - a[1]) * v[1] + (b[2] - a[2]) * v[2], pp = std::sqrt(std::max(0.0, L * L - al * al));
    if (!s.rotV && pp < 1e-6 * L + 1e-9 && !t.p.cut.empty()) {
      double cl = 0;
      for (auto& g : t.p.cut) if (g.r0 >= t.R - 1e-9 && std::fabs(g.r1 - g.r0) < 1e-9) cl = std::max(cl, g.a1 - g.a0);
      if (cl > 0.2) {
        int n = std::max(1, (int)std::ceil(L / (cl * 0.9)));
        for (int k = 1; k <= n; k++) { double f = (double)k / n, p[3] = {a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f, a[2] + (b[2] - a[2]) * f}; millStamp(S, t, p, v, cs, sn); }
        carry = 0;
        continue;
      }
    }
    const double base = step;
    const double fine = std::fabs(vu) > 0.02 ? std::max(0.05, std::min(base, (t.Lt < 3 * t.R ? 0.08 : 0.25) / std::fabs(vu))) : base;  // skrå bevegelse: små trappetrinn langs aksen, minst for tynne verktøy
    double pos = fine - std::min(carry, fine);
    while (pos < L) {
      double f = pos / L, p[3] = {a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f, a[2] + (b[2] - a[2]) * f};
      if (s.rotV) axis((q - qa + f) / (qb - qa));
      millStamp(S, t, p, v, cs, sn);
      pos += fine;
    }
    carry = std::max(0.0, L - (pos - fine));
    if (q + 1 == qb && s.rotV) axis(1);
    if (q + 1 == qb) millStamp(S, t, b.data(), v, cs, sn);
  }
}
// hals (oppgitt halsdiameter) og holder (oppgitt diameter og utstikk) mot det som er igjen av emnet
bool bodyHit(const Solid& S, const SolidRun& run, const Machine& m, int i, double tol) {
  const Step& s = m.steps[i];
  const ToolDef& d = run.defs[s.ti];
  struct B { double r, a0, a1; } bs[2];
  int nb = 0;
  ToolProfile p = toolProfile(d);
  if (d.neck > 0 && p.neckR > 0) bs[nb++] = {p.neckR, p.len, d.out > p.len ? d.out : p.neckTo};
  if (d.hd > 0 && d.out > 0) bs[nb++] = {d.hd / 2, d.out, d.out + std::max(30.0, d.hd)};
  if (!nb) return false;
  double v[3] = {0, 0, 1};
  if (s.hasV) { v[0] = s.v[0]; v[1] = s.v[1]; v[2] = s.v[2]; }
  if (s.sp == 2 && run.xf.on) { auto q = toMain(run.xf, 2, v[0], v[1], v[2] + run.xf.L); v[0] = q[0]; v[1] = q[1]; v[2] = q[2]; }
  double l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  if (l < 1e-9) return false;
  for (double& x : v) x /= l;
  double u[3];  // vinkelrett på aksen
  if (std::fabs(v[2]) < 0.9) { double h = std::hypot(v[0], v[1]); u[0] = -v[1] / h; u[1] = v[0] / h; u[2] = 0; } else { double h = std::hypot(v[1], v[2]); u[0] = 0; u[1] = -v[2] / h; u[2] = v[1] / h; }
  double w[3] = {v[1] * u[2] - v[2] * u[1], v[2] * u[0] - v[0] * u[2], v[0] * u[1] - v[1] * u[0]};
  auto cp = run.compOf.find(i);
  const std::vector<std::array<double, 3>>* C = cp != run.compOf.end() ? &cp->second : nullptr;
  int qa = C ? 0 : s.a, qb = C ? (int)C->size() - 1 : s.b, every = std::max(1, (qb - qa) / 40);
  for (int q = qa; q <= qb; q += every) {
    auto P = C ? toMain(run.xf, s.sp, (*C)[q][0], (*C)[q][1], (*C)[q][2]) : toMain(run.xf, s.sp, m.pts[q * 3], m.pts[q * 3 + 1], m.pts[q * 3 + 2]);
    for (int b = 0; b < nb; b++) for (int k = 0; k < 8; k++) {
      double a = bs[b].a0 + (bs[b].a1 - bs[b].a0) * k / 7;
      for (int t = 0; t < 12; t++) {
        double c = std::cos(t * PI / 6) * bs[b].r, n = std::sin(t * PI / 6) * bs[b].r;
        if (S.inside(P[0] + v[0] * a + u[0] * c + w[0] * n, P[1] + v[1] * a + u[1] * c + w[1] * n, P[2] + v[2] * a + u[2] * c + w[2] * n, tol)) return true;
      }
    }
  }
  return false;
}
void trig(const Solid& S, std::vector<double>& cs, std::vector<double>& sn) {
  cs.resize(S.nT); sn.resize(S.nT);
  for (int i = 0; i < S.nT; i++) { cs[i] = std::cos((i + 0.5) * S.dT); sn[i] = std::sin((i + 0.5) * S.dT); }
}
}  // namespace

std::vector<std::array<double, 2>> insertPoly(const ToolDef& d, double beta, double e0, double a, double& cz, double& cr) {
  double R = std::max(0.02, d.R);
  double rn = d.kind == ToolDef::THREAD ? std::min(R, 0.1) : d.shape == 'R' ? std::max(R, d.ic / 2) : R;
  // programmert punkt er den tenkte spissen (hjørnet av omskrevet kvadrat rundt neseradien)
  // retningen til selve platen avgjør hvilke sider den måles på; bare en plate rett langs en akse måles midt på
  double tc = beta + e0 + a / 2, cb = std::cos(tc), sb = std::sin(tc);
  const double lim = 0.2;
  double sz = cb > lim ? 1 : cb < -lim ? -1 : 0, srr = sb > lim ? 1 : sb < -lim ? -1 : 0;
  cz = sz * rn; cr = srr * rn;
  std::vector<P2> pts;
  if (d.shape == 'R') { circle(pts, cz, cr, rn, 32); return hull(pts); }
  circle(pts, cz, cr, rn);
  double t0 = beta + e0, t1 = t0 + a, tm = (t0 + t1) / 2;
  // kantene tangerer neseradien og møtes i den teoretiske spissen
  double ap = rn / std::sin(std::max(0.05, a / 2)), az = cz - std::cos(tm) * ap, ar = cr - std::sin(tm) * ap;
  double le = d.ic > 0 && d.shape ? insertEdge(d.shape, d.ic) : std::max(12.0, ap * 2);
  // skarp spiss utenfor neseradien skal ikke med: start kantene i tangeringspunktet
  double L = std::max(le, ap * std::cos(a / 2) + 0.1);
  P2 A{az + std::cos(t0) * L, ar + std::sin(t0) * L}, B{az + std::cos(t1) * L, ar + std::sin(t1) * L};
  pts.push_back(A); pts.push_back(B);
  if (d.ic > 0 && d.shape && d.shape != 'T') {
    double far = d.shape == 'W' ? d.ic / 2 / std::sin(a / 2) + d.ic / 2 : 2 * L * std::cos(a / 2);
    pts.push_back({az + std::cos(tm) * far, ar + std::sin(tm) * far});
  } else if (!(d.ic > 0)) pts.push_back({az + std::cos(tm) * L * 1.05, ar + std::sin(tm) * L * 1.05});
  return hull(pts);
}

void runSolid(SolidRun& run, const Machine& m) {
  auto t0 = std::chrono::steady_clock::now();
  const auto& S0 = m.steps;
  int N = (int)S0.size();
  run.shapeOf.assign(N, -1);
  run.shapes.clear(); run.hits.clear(); run.bodyHits.clear(); run.ck.clear(); run.skipped = 0;
  if (!run.start.ok) { run.done = true; return; }
  run.compOf.clear();
  for (auto& c : run.comp) {
    auto pt = [&](size_t k) { return std::array<double, 3>{c.p[k * 3], c.p[k * 3 + 1], c.p[k * 3 + 2]}; };
    for (size_t k = 0; k < c.st.size(); k++) {
      auto& v = run.compOf[c.st[k]];
      if (v.empty() && k > 0) v.push_back(pt(k - 1));
      v.push_back(pt(k));
    }
  }
  for (auto it = run.compOf.begin(); it != run.compOf.end();) if (it->second.size() < 2 || it->first < 0 || it->first >= N) it = run.compOf.erase(it); else ++it;
  // dreieoperasjoner: sammenhengende steg i dreiemodus med samme verktøy og spindel
  for (int i = 0; i < N;) {
    const Step& s = S0[i];
    if (s.mill || s.ti < 0 || s.ref) { i++; continue; }
    int j = i;
    std::vector<int> st;
    while (j < N && !S0[j].mill && S0[j].ti == s.ti && S0[j].sp == s.sp && S0[j].hd == s.hd) { if (!S0[j].ref) st.push_back(j); j++; }
    bool anyFeed = false;
    for (int q : st) if (S0[q].t > 0) { anyFeed = true; break; }
    if (anyFeed && s.ti < (int)run.defs.size()) {
      const ToolDef& d = run.defs[s.ti];
      run.shapes.push_back(makeTurnShape(d, m, st));
      for (int q : st) run.shapeOf[q] = (int)run.shapes.size() - 1;
    }
    i = std::max(j, i + 1);
  }
  Solid cur = run.start;
  std::vector<double> cs, sn;
  trig(cur, cs, sn);
  // én farge per T-nummer
  run.tagOf.assign(run.defs.size(), 0); run.tagT.assign(1, 0); run.vol.assign(N, 0);
  for (size_t i = 0; i < run.defs.size() && i < m.tools.size(); i++) {
    size_t k = 1;
    while (k < run.tagT.size() && run.tagT[k] != m.tools[i].T) k++;
    if (k == run.tagT.size()) run.tagT.push_back(m.tools[i].T);
    run.tagOf[i] = (uint8_t)((k - 1) % 126 + 1);
  }
  int maxCk = cur.iv.size() > 8000000 ? 7 : 14;  // fin oppløsning: færre sjekkpunkter holder minnet nede
  int every = std::max(400, (N + maxCk - 1) / maxCk);
  double tol = std::max(0.25, cur.dz * 1.5);
  for (int i = 0; i < N; i++) {
    if (run.cancel) return;
    // samme rekkefølge som i solidAdvance: løse biter fjernes ved hvert verktøyskifte, etter sjekkpunktet
    if (i % every == 0) run.ck.push_back({i, std::make_shared<Solid>(cur)});
    if ((i & 63) == 0) run.progress = float(i) / std::max(1, N);
    const Step& s = S0[i];
    if (i > 0 && s.ti != S0[i - 1].ti) dropLoose(cur, 0.1);
    if (s.t == 0) {
      if (s.ref) continue;
      // retrett fra gjenge skjer ut av rillen i den vinkelen spindelen har
      if (!s.mill && i > 0 && S0[i - 1].t == 4) continue;
      bool hit = false;
      // dreiing: senteret av neseradien, ikke den tenkte spissen
      const TurnShape* sh = !s.mill && run.shapeOf[i] >= 0 ? &run.shapes[run.shapeOf[i]] : nullptr;
      auto cpI = run.compOf.find(i);
      const std::vector<std::array<double, 3>>* C = cpI != run.compOf.end() ? &cpI->second : nullptr;
      int qa = C ? 0 : s.a, qb = C ? (int)C->size() - 1 : s.b;
      auto pt = [&](int q) {
        double x = C ? (*C)[q][0] : m.pts[q * 3], y = C ? (*C)[q][1] : m.pts[q * 3 + 1], z = C ? (*C)[q][2] : m.pts[q * 3 + 2];
        if (sh && !C) {
          double r = std::hypot(x, y), r2 = std::max(0.0, r + sh->cr);
          if (r > 1e-9) { x *= r2 / r; y *= r2 / r; } else x = r2;
          z += sh->cz;
        }
        return toMain(run.xf, s.sp, x, y, z);
      };
      for (int q = qa; q < qb && !hit; q++) {
        auto a = pt(q), b = pt(q + 1);
        double L = std::sqrt((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2]));
        int ns = std::min(5000, std::max(1, (int)std::ceil(L / 0.4)));
        for (int k = 1; k <= ns && !hit; k++) { double f = double(k) / ns; if (cur.inside(a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f, a[2] + (b[2] - a[2]) * f, tol)) hit = true; }
      }
      if (hit) run.hits.push_back(i);
      continue;
    }
    if (s.mill && (s.ti < 0 || s.ti >= (int)run.defs.size() || !run.defs[s.ti].round())) { run.skipped++; continue; }
    cur.cut = 0;
    applyStep(cur, run, m, i, cs, sn);
    run.vol[i] = (float)cur.cutVol();
    if (s.mill && bodyHit(cur, run, m, i, tol)) run.bodyHits.push_back(i);
  }
  run.progress = 1;
  run.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  run.done = true;
}

// Biter som er skåret helt løs (kjerner, ringer og rester etter avstikk) faller av: fjern alt som ikke henger sammen med hoveddelen
int dropLoose(Solid& S, double maxShare) {
  const int K = Solid::K;
  size_t nc = S.n.size();
  std::vector<int> par(nc * K);
  std::iota(par.begin(), par.end(), 0);
  auto find = [&](int x) { while (par[x] != x) { par[x] = par[par[x]]; x = par[x]; } return x; };
  auto join = [&](int a, int b) {
    const uint16_t *A = &S.iv[(size_t)a * K * 2], *B = &S.iv[(size_t)b * K * 2];
    for (int i = 0, j = 0; i < S.n[a] && j < S.n[b];) {
      if (std::max(A[2 * i], B[2 * j]) < std::min(A[2 * i + 1], B[2 * j + 1])) { int x = find(a * K + i), y = find(b * K + j); if (x != y) par[std::max(x, y)] = std::min(x, y); }
      if (A[2 * i + 1] < B[2 * j + 1]) i++; else j++;
    }
  };
  for (int j = 0; j < S.nZ; j++) {
    int axis = -1;  // alt som når aksen henger sammen
    for (int i = 0; i < S.nT; i++) {
      int c = S.col(i, j);
      if (!S.n[c]) continue;
      join(c, S.col((i + 1) % S.nT, j));
      if (j + 1 < S.nZ) join(c, S.col(i, j + 1));
      if (S.iv[(size_t)c * K * 2] == 0) { if (axis < 0) axis = c * K; else { int x = find(axis), y = find(c * K); if (x != y) par[std::max(x, y)] = std::min(x, y); } }
    }
  }
  double tot = 0;
  std::vector<double> v(nc * K, 0);
  for (size_t c = 0; c < nc; c++) for (int k = 0; k < S.n[c]; k++) { double a = S.r((int)c, k, 0), b = S.r((int)c, k, 1), q = b * b - a * a; v[find((int)c * K + k)] += q; tot += q; }
  if (tot <= 0) return 0;
  int best = (int)(std::max_element(v.begin(), v.end()) - v.begin()), dropped = 0;
  for (size_t c = 0; c < nc; c++) {
    uint16_t* a = &S.iv[c * K * 2];
    int o = 0;
    for (int k = 0; k < S.n[c]; k++) {
      int f = find((int)c * K + k);
      if (f != best && v[f] < maxShare * tot) { dropped++; continue; }
      uint8_t* t = &S.tg[c * K * 2];
      a[2 * o] = a[2 * k]; a[2 * o + 1] = a[2 * k + 1]; t[2 * o] = t[2 * k]; t[2 * o + 1] = t[2 * k + 1]; o++;
    }
    S.n[c] = (uint8_t)o;
  }
  return dropped;
}

void solidAdvance(const SolidRun& run, const Machine& m, Solid& cur, int from, int to) {
  std::vector<double> cs, sn;
  trig(cur, cs, sn);
  for (int i = std::max(0, from); i < to && i < (int)m.steps.size(); i++) {
    if (i > 0 && m.steps[i].ti != m.steps[i - 1].ti) dropLoose(cur, 0.1);
    applyStep(cur, run, m, i, cs, sn);
  }
}
Solid solidAt(const SolidRun& run, const Machine& m, int pos) {
  if (run.ck.empty()) return run.start;
  pos = std::max(0, std::min(pos, (int)m.steps.size()));
  size_t k = 0;
  for (size_t i = 0; i < run.ck.size(); i++) if (run.ck[i].first <= pos) k = i;
  Solid cur = *run.ck[k].second;
  solidAdvance(run, m, cur, run.ck[k].first, pos);
  return cur;
}

/* ---------- Overflate ---------- */
void meshSolid(const Solid& S, SolidMesh& o, int maxMerge) {
  o.pos.clear(); o.nrm.clear(); o.idx.clear();
  if (!S.ok) return;
  o.r = S.rmax; o.z0 = S.z0; o.z1 = S.z0 + S.nZ * S.dz;
  int nT = S.nT, nZ = S.nZ;
  std::vector<double> c(nT + 1), s(nT + 1);
  for (int i = 0; i <= nT; i++) { c[i] = std::cos(i * S.dT); s[i] = std::sin(i * S.dT); }
  auto I = [&](int col, int k, int e) { return (double)S.r(col, k, e); };
  uint8_t col = 0;  // verktøyfargen til ruten som bygges
  auto vert = [&](double r, int ti, double z, double nx, double ny, double nz) {
    o.pos.push_back((float)(r * c[ti])); o.pos.push_back((float)(r * s[ti])); o.pos.push_back((float)z);
    double l = std::sqrt(nx * nx + ny * ny + nz * nz);
    if (l < 1e-12) l = 1;
    o.nrm.push_back((int8_t)std::lround(nx / l * 127)); o.nrm.push_back((int8_t)std::lround(ny / l * 127)); o.nrm.push_back((int8_t)std::lround(nz / l * 127)); o.nrm.push_back((int8_t)col);
  };
  auto quadIdx = [&] {
    uint32_t b = (uint32_t)(o.pos.size() / 3) - 4;
    for (uint32_t x : {0u, 1u, 2u, 0u, 2u, 3u}) o.idx.push_back(b + x);
  };
  // nærmeste intervallende av samme slag i nabostrålen
  auto nearEnd = [&](int col, double r, int e, double thr, double& out) {
    double best = thr; bool f = false;
    for (int k = 0; k < S.n[col]; k++) { double x = I(col, k, e); if (e == 0 && x < 1e-4) continue; double dd = std::fabs(x - r); if (dd < best) { best = dd; out = x; f = true; } }
    return f;
  };
  // differanse av intervallmengder A \ B
  auto diff = [&](int ca, int cb, std::vector<std::array<double, 2>>& out) {
    out.clear();
    for (int k = 0; k < S.n[ca]; k++) {
      double a0 = I(ca, k, 0), a1 = I(ca, k, 1);
      std::vector<std::array<double, 2>> cur{{a0, a1}};
      if (cb >= 0) for (int q = 0; q < S.n[cb]; q++) {
        double b0 = I(cb, q, 0), b1 = I(cb, q, 1);
        std::vector<std::array<double, 2>> nx;
        for (auto& p : cur) {
          if (b1 <= p[0] || b0 >= p[1]) { nx.push_back(p); continue; }
          if (b0 > p[0]) nx.push_back({p[0], b0});
          if (b1 < p[1]) nx.push_back({b1, p[1]});
        }
        cur.swap(nx);
      }
      for (auto& p : cur) if (p[1] - p[0] > 1e-4) out.push_back(p);
    }
  };
  auto endType = [&](int col, double a, double b) {  // 1 ytre (b er en ytre kant), -1 indre, 0 begge/ingen
    bool outer = false, inner = false;
    for (int k = 0; k < S.n[col]; k++) { if (std::fabs(I(col, k, 1) - b) < 1e-4) outer = true; if (I(col, k, 0) > 1e-4 && std::fabs(I(col, k, 0) - a) < 1e-4) inner = true; }
    return outer && !inner ? 1 : inner && !outer ? -1 : 0;
  };
  std::vector<std::array<double, 2>> D;
  // glatte sylinderflater slås sammen langs Z: antall ruter som allerede er dekket per vinkel og kant
  std::vector<int> skip((size_t)nT * Solid::K * 2, 0);
  auto same = [&](int a, int b) { return S.n[a] == S.n[b] && !std::memcmp(&S.iv[(size_t)a * Solid::K * 2], &S.iv[(size_t)b * Solid::K * 2], S.n[a] * 4) && !std::memcmp(&S.tg[(size_t)a * Solid::K * 2], &S.tg[(size_t)b * Solid::K * 2], S.n[a] * 2); };
  // vegg der strålen oc mangler materiale i [a, b]: kanten av hullet vet hvem som skar
  auto wallCol = [&](int oc, double a, double b) -> uint8_t {
    for (int k = 0; k < S.n[oc]; k++) {
      if (std::fabs(I(oc, k, 1) - a) < 1e-4) return S.tg[((size_t)oc * Solid::K + k) * 2 + 1];
      if (std::fabs(I(oc, k, 0) - b) < 1e-4) return S.tg[((size_t)oc * Solid::K + k) * 2];
    }
    return S.ct[oc];
  };
  for (int j = 0; j < nZ; j++) {
    double za = S.z0 + j * S.dz, zb = za + S.dz;
    for (int i = 0; i < nT; i++) {
      int cc = S.col(i, j);
      int ip = (i + 1) % nT, im = (i + nT - 1) % nT;
      // radielle flater
      for (int k = 0; k < S.n[cc]; k++) {
        for (int e = 1; e >= 0; e--) {
          double r = I(cc, k, e);
          if (e == 0 && r < 1e-4) continue;
          int& sk = skip[((size_t)i * Solid::K + k) * 2 + e];
          if (sk > j) continue;
          // strålen og begge naboene er like i flere lag: én lang rute
          int j2 = j;
          if (j > 0 && same(cc, S.col(i, j - 1)) && same(cc, S.col(ip, j)) && same(cc, S.col(im, j)))
            while (j2 + 2 < nZ && j2 - j < maxMerge && same(cc, S.col(i, j2 + 1)) && same(cc, S.col(ip, j2 + 1)) && same(cc, S.col(im, j2 + 1)) && same(cc, S.col(i, j2 + 2))) j2++;
          sk = j2 + 1;
          double zb = S.z0 + (j2 + 1) * S.dz;
          double thrZ = 2.5 * S.dz, thrT = std::max(0.05, 2.5 * r * S.dT);
          double gz = 0, gt = 0, rp, rm;
          bool hp = j + 1 < nZ && nearEnd(S.col(i, j + 1), r, e, thrZ, rp), hm = j > 0 && nearEnd(S.col(i, j - 1), r, e, thrZ, rm);
          if (hp && hm) gz = (rp - rm) / (2 * S.dz); else if (hp) gz = (rp - r) / S.dz; else if (hm) gz = (r - rm) / S.dz;
          bool tp = nearEnd(S.col(ip, j), r, e, thrT, rp), tm = nearEnd(S.col(im, j), r, e, thrT, rm);
          double dl = r * S.dT;
          if (tp && tm) gt = (rp - rm) / (2 * dl); else if (tp) gt = (rp - r) / dl; else if (tm) gt = (r - rm) / dl;
          double sg = e == 1 ? 1 : -1;
          col = S.tg[((size_t)cc * Solid::K + k) * 2 + e];
          for (int q = 0; q < 4; q++) {
            int ti = (q == 1 || q == 2) ? i + 1 : i;
            double z = q >= 2 ? zb : za;
            double rx = c[ti], ry = s[ti], tx = -s[ti], ty = c[ti];
            vert(r, ti, z, sg * (rx - gt * tx), sg * (ry - gt * ty), sg * (-gz));
          }
          quadIdx();
        }
      }
      // vegger mot neste Z
      if (j + 1 < nZ) {
        int cn = S.col(i, j + 1);
        for (int side = 0; side < 2; side++) {
          diff(side == 0 ? cc : cn, side == 0 ? cn : cc, D);
          double nzs = side == 0 ? 1 : -1;
          for (auto& p : D) {
            int ty = endType(side == 0 ? cc : cn, p[0], p[1]);
            double h = p[1] - p[0];
            bool small = h < 2.5 * S.dz && ty != 0;
            col = wallCol(side == 0 ? cn : cc, p[0], p[1]);
            for (int q = 0; q < 4; q++) {
              int ti = (q == 1 || q == 2) ? i + 1 : i;
              double r = q >= 2 ? p[0] : p[1];
              double nx = 0, ny = 0, nz = nzs;
              if (small) { nx = ty * c[ti] * S.dz; ny = ty * s[ti] * S.dz; nz = nzs * h; }
              vert(r, ti, zb, nx, ny, nz);
            }
            quadIdx();
          }
        }
      } else {
        col = 0;
        for (int k = 0; k < S.n[cc]; k++) {
          double a = I(cc, k, 0), b = I(cc, k, 1);
          for (int q = 0; q < 4; q++) { int ti = (q == 1 || q == 2) ? i + 1 : i; vert(q >= 2 ? a : b, ti, zb, 0, 0, 1); }
          quadIdx();
        }
      }
      if (j == 0) for (int k = 0; k < S.n[cc]; k++) {
        col = 0;
        double a = I(cc, k, 0), b = I(cc, k, 1);
        for (int q = 0; q < 4; q++) { int ti = (q == 1 || q == 2) ? i + 1 : i; vert(q >= 2 ? a : b, ti, za, 0, 0, -1); }
        quadIdx();
      }
      // vegger mot neste vinkel
      int cn = S.col(ip, j);
      for (int side = 0; side < 2; side++) {
        diff(side == 0 ? cc : cn, side == 0 ? cn : cc, D);
        double sgn = side == 0 ? 1 : -1;
        int ti = i + 1;
        double tx = -s[ti], ty = c[ti];
        for (auto& p : D) {
          int et = endType(side == 0 ? cc : cn, p[0], p[1]);
          double h = p[1] - p[0], dl = std::max(1e-6, (p[0] + p[1]) / 2 * S.dT);
          bool small = h < 2.5 * dl && et != 0;
          col = wallCol(side == 0 ? cn : cc, p[0], p[1]);
          double nx = sgn * tx, ny = sgn * ty;
          if (small) { nx = sgn * tx * h + et * c[ti] * dl; ny = sgn * ty * h + et * s[ti] * dl; }
          for (int q = 0; q < 4; q++) {
            double r = (q == 1 || q == 2) ? p[1] : p[0];
            double z = q >= 2 ? zb : za;
            vert(r, ti, z, nx, ny, 0);
          }
          quadIdx();
        }
      }
    }
  }
}

/* ---------- Forslag til emne ---------- */
SolidGuess guessStock(const Machine& m, const std::vector<ToolDef>* defs) {
  SolidGuess g;
  const auto& P = m.pts;
  double rmax = 0, zmax = -1e30, zmin1 = 1e30, zmax2 = -1e30, rmax2 = 0, rface = 0;
  std::vector<double> faceZ;
  for (auto& s : m.steps) {
    if (s.t == 0 || s.ref || s.mill) continue;
    bool axial = true;
    for (int k = s.a; k <= s.b; k++) if (std::fabs(P[k * 3]) > 0.05 || std::fabs(P[k * 3 + 1]) > 0.05) { axial = false; break; }
    for (int k = s.a; k <= s.b; k++) {
      double r = std::hypot(P[k * 3], P[k * 3 + 1]), z = P[k * 3 + 2];
      if (s.sp == 2) { rmax2 = std::max(rmax2, r); if (!axial) zmax2 = std::max(zmax2, z); g.hasSub = true; }
      else { rmax = std::max(rmax, r); zmax = std::max(zmax, z); if (!axial) zmin1 = std::min(zmin1, z); }
    }
  }
  // planing: radiell bevegelse ved fast Z over nesten hele flaten
  for (auto& s : m.steps) {
    if (s.t == 0 || s.ref || s.mill || s.sp == 2) continue;
    double z0 = P[s.a * 3 + 2], z1 = P[s.b * 3 + 2], r0 = std::fabs(P[s.a * 3]), r1 = std::fabs(P[s.b * 3]);
    if (std::fabs(z1 - z0) < 1e-3 && std::max(r0, r1) > 0.85 * rmax && std::min(r0, r1) < 0.35 * rmax) { faceZ.push_back(z0); rface = std::max(rface, std::max(r0, r1)); }
  }
  if (rmax <= 0 && rmax2 <= 0) return g;
  // diameter: der planingen starter (første operasjon), ellers største dreieradius på hovedspindelen
  // uten planing: største radius for dreiepass langs Z
  double rpass = 0;
  for (auto& s : m.steps) {
    if (s.t == 0 || s.ref || s.mill || s.sp == 2) continue;
    double dzv = std::fabs(P[s.b * 3 + 2] - P[s.a * 3 + 2]), drv = std::fabs(std::fabs(P[s.b * 3]) - std::fabs(P[s.a * 3]));
    if (dzv > 2 && dzv > 3 * drv) rpass = std::max(rpass, std::max(std::fabs(P[s.a * 3]), std::fabs(P[s.b * 3])));
  }
  g.d = std::ceil(2 * (rface > 0 ? rface : rpass > 0 ? rpass : rmax > 0 ? rmax : rmax2) - 0.05);
  std::sort(faceZ.begin(), faceZ.end());
  faceZ.erase(std::unique(faceZ.begin(), faceZ.end(), [](double a, double b) { return std::fabs(a - b) < 1e-3; }), faceZ.end());
  if (faceZ.size() >= 2) g.z = faceZ.back() + (faceZ.back() - faceZ[faceZ.size() - 2]);
  else if (!faceZ.empty()) g.z = faceZ.back() + 1;
  else g.z = 0;
  // ilgang på tvers ved fast Z før første planing: forkanten må ligge under den
  double rr = std::max(rmax, 1.0);
  for (auto& s : m.steps) {
    if (s.sp == 2 || s.mill) continue;
    if (s.t > 0 && !s.ref) break;
    if (s.t != 0 || s.ref) continue;
    double z0 = P[s.a * 3 + 2], z1 = P[s.b * 3 + 2], r0 = std::fabs(P[s.a * 3]), r1 = std::fabs(P[s.b * 3]);
    if (std::fabs(z1 - z0) < 1e-3 && std::max(r0, r1) > 0.5 * rr && std::min(r0, r1) < 0.5 * rr) g.z = std::min(g.z, z0 - 0.2);
  }
  g.z = std::floor(g.z * 10) / 10;
  double main = zmin1 < 1e29 ? -zmin1 : 0, sub = zmax2 > -1e29 ? std::max(0.0, zmax2) : 0;
  if (g.hasSub) {
    g.subL = std::ceil((main + sub) * 2) / 2;
    // gjennomgående hull: boret på hovedspindelen må nå frem til der andre spindel dreier innenfor hullet
    if (defs) {
      double dDepth = 1e30, dR = 0;
      for (auto& s : m.steps) {
        if (s.t == 0 || s.ref || s.sp == 2 || s.ti < 0 || s.ti >= (int)defs->size()) continue;
        const ToolDef& d = (*defs)[s.ti];
        if (d.kind != ToolDef::DRILL) continue;
        bool axial = true;
        for (int k = s.a; k <= s.b; k++) if (std::fabs(P[k * 3]) > 0.05 || std::fabs(P[k * 3 + 1]) > 0.05) { axial = false; break; }
        if (!axial) continue;
        for (int k = s.a; k <= s.b; k++) if (P[k * 3 + 2] < dDepth) { dDepth = P[k * 3 + 2]; dR = d.R; }
      }
      if (dDepth < 0 && dR > 1) {
        double zIn = 1e30;
        // planing utover som starter inne i hullet: hullet må finnes der
        for (auto& s : m.steps) {
          if (s.t == 0 || s.ref || s.sp != 2 || s.mill) continue;
          double r0 = std::hypot(P[s.a * 3], P[s.a * 3 + 1]), r1 = std::hypot(P[s.b * 3], P[s.b * 3 + 1]);
          if (r0 < dR - 0.3 && r1 > dR + 1 && std::fabs(P[s.b * 3 + 2] - P[s.a * 3 + 2]) < 0.5) zIn = std::min(zIn, P[s.a * 3 + 2]);
        }
        if (zIn < 1e29) g.subL = std::min(g.subL, std::floor((zIn - dDepth) * 10) / 10);
      }
    }
    g.l = std::ceil(g.z + g.subL + 1);
  }
  else g.l = std::ceil(g.z + main + 5);
  if (g.l <= 0) g.l = 50;
  return g;
}
