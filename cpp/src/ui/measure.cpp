// Se measure.h
#include "measure.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace {
constexpr double DEG = 3.14159265358979323846 / 180;
D3 add(const D3& a, const D3& b, double k = 1) { return {a[0] + b[0] * k, a[1] + b[1] * k, a[2] + b[2] * k}; }
double dot3(const D3& a, const D3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
D3 crs(const D3& a, const D3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
double len3(const D3& a) { return std::sqrt(dot3(a, a)); }
D3 unit(D3 a) { const double l = len3(a); if (l > 1e-12) for (double& x : a) x /= l; return a; }

// første flate langs siktlinjen fra o
bool hit(const Solid& s, const Eye& e, D3 o, SurfPick& r) {
  // del av linjen som er innenfor emnet
  double t0 = e.sec ? 0 : -1e9, t1 = 1e9;
  for (int k = 0; k < 3; k++) {
    const double lo = s.o[k] - s.h, hi = s.o[k] + s.n[k] * s.h;
    if (std::fabs(e.dir[k]) < 1e-12) { if (o[k] < lo || o[k] > hi) return false; continue; }
    double a = (lo - o[k]) / e.dir[k], b = (hi - o[k]) / e.dir[k];
    if (a > b) std::swap(a, b);
    t0 = std::max(t0, a); t1 = std::min(t1, b);
  }
  if (t0 > t1) return false;
  auto in = [&](double t) { const D3 p = add(o, e.dir, t); return s.has(p[0], p[1], p[2]); };
  if (e.sec && t0 <= 0 && in(0) && in(-0.02)) { r.kind = SurfPick::SECTION; r.p = o; r.n = {-e.dir[0], -e.dir[1], -e.dir[2]}; return true; }
  const double st = s.h * 0.6;
  double t = t0;
  while (t <= t1 && !in(t)) t += st;
  if (t > t1) return false;
  double a = std::max(t0, t - st), b = t;
  for (int i = 0; i < 6; i++) { const double c = (a + b) / 2; (in(c) ? b : a) = c; }
  const D3 q = add(o, e.dir, b);
  // nøyaktig: planet i en av endene rundt treffet
  static thread_local std::vector<SurfEnd> E;
  nearEnds(s, q, 2.2 * s.h, E);
  double best = 1e30;
  for (auto& x : E) {
    const double c = dot3(x.n, e.dir);
    if (c > -0.03) continue;
    const double u = dot3(add(x.p, o, -1), x.n) / c;
    const D3 y = add(o, e.dir, u);
    const double d = len3(add(y, x.p, -1)) + 0.3 * len3(add(y, q, -1));
    if (d < best) { best = d; r.p = y; r.n = unit(x.n); }
  }
  if (best > 4 * s.h) { r.p = q; r.n = {-e.dir[0], -e.dir[1], -e.dir[2]}; }
  r.kind = SurfPick::FACE;
  return true;
}
// Skarpe planer rundt et punkt: flatene som møtes i kanten eller hjørnet
struct Plane { D3 p, n; double d; };
SurfPick sharpen(const Solid& s, const D3& q, const Eye& e) {
  SurfPick r;
  std::vector<SurfEnd> E;
  nearEnds(s, q, 2.2 * s.h, E);
  std::sort(E.begin(), E.end(), [&](const SurfEnd& a, const SurfEnd& b) { return std::fabs(dot3(add(q, a.p, -1), a.n)) + 0.3 * len3(add(q, a.p, -1)) < std::fabs(dot3(add(q, b.p, -1), b.n)) + 0.3 * len3(add(q, b.p, -1)); });
  std::vector<Plane> P;
  if (e.sec) P.push_back({e.o, e.dir, 0});
  for (auto& x : E) {
    if (std::fabs(dot3(add(q, x.p, -1), x.n)) > 1.3 * s.h) continue;
    bool fresh = true;
    for (auto& y : P) if (dot3(y.n, x.n) > std::cos(20 * DEG) || dot3(y.n, x.n) < -std::cos(20 * DEG)) fresh = false;
    if (fresh) P.push_back({x.p, x.n, 0});
    if (P.size() == 3) break;
  }
  if (P.size() < 2) return r;
  // punktet nærmest q som ligger i begge planene, og i det tredje når det er nær
  D3 u = crs(P[0].n, P[1].n);
  const double uu = dot3(u, u);
  if (uu < 1e-6) return r;
  const double a0 = dot3(add(P[0].p, q, -1), P[0].n), a1 = dot3(add(P[1].p, q, -1), P[1].n), c = dot3(P[0].n, P[1].n), det = 1 - c * c;
  const D3 x = add(add(q, P[0].n, (a0 - c * a1) / det), P[1].n, (a1 - c * a0) / det);
  if (len3(add(x, q, -1)) > 2.5 * s.h) return r;
  r.kind = SurfPick::EDGE; r.p = x; r.n = unit(add(P[0].n, P[1].n));
  if (e.sec) r.n = P[1].n;
  if (P.size() == 3) {
    const double k = dot3(u, P[2].n);
    if (std::fabs(k) > 0.05 * std::sqrt(uu)) {
      const double t = dot3(add(P[2].p, x, -1), P[2].n) / k;
      if (std::fabs(t) * std::sqrt(uu) < 1.6 * s.h) { r.kind = SurfPick::CORNER; r.p = add(x, u, t); }
    }
  }
  return r;
}
bool jacobi(double A[3][3], double V[3][3], double w[3]) {
  for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) V[i][j] = i == j;
  for (int it = 0; it < 40; it++) {
    int p = 0, q = 1;
    if (std::fabs(A[0][2]) > std::fabs(A[p][q])) { p = 0; q = 2; }
    if (std::fabs(A[1][2]) > std::fabs(A[p][q])) { p = 1; q = 2; }
    if (std::fabs(A[p][q]) < 1e-15) break;
    const double th = 0.5 * std::atan2(2 * A[p][q], A[q][q] - A[p][p]), c = std::cos(th), s = std::sin(th);
    for (int k = 0; k < 3; k++) { const double x = A[k][p], y = A[k][q]; A[k][p] = c * x - s * y; A[k][q] = s * x + c * y; }
    for (int k = 0; k < 3; k++) { const double x = A[p][k], y = A[q][k]; A[p][k] = c * x - s * y; A[q][k] = s * x + c * y; }
    for (int k = 0; k < 3; k++) { const double x = V[k][p], y = V[k][q]; V[k][p] = c * x - s * y; V[k][q] = s * x + c * y; }
  }
  for (int i = 0; i < 3; i++) w[i] = A[i][i];
  return true;
}
}  // namespace

double angleBetween(const D3& a, const D3& b) { const double k = len3(a) * len3(b); return k > 0 ? std::acos(std::max(-1.0, std::min(1.0, dot3(a, b) / k))) / DEG : 0; }

SurfPick pickSurface(const Solid& s, const Eye& e, double snapPx) {
  SurfPick c;
  if (!s.ok) return c;
  const bool on = hit(s, e, e.o, c);
  if (snapPx <= 0) return c;
  auto differ = [&](bool ha, const SurfPick& a, bool hb, const SurfPick& b) {
    if (ha != hb) return true;
    if (!ha) return false;
    if (a.kind != b.kind) return true;
    if (a.kind == SurfPick::SECTION) return false;
    if (angleBetween(a.n, b.n) > 20) return true;
    const D3 w = add(b.p, a.p, -1);
    return std::fabs(dot3(w, a.n)) > 0.4 * len3(w) + 0.02 && std::fabs(dot3(w, b.n)) > 0.4 * len3(w) + 0.02;
  };
  SurfPick best; double bd = 1e30;
  const double R = snapPx * e.px;
  for (int i = 0; i < 12; i++) {
    const double a = i * 30 * DEG;
    const D3 dv = add({e.ex[0] * std::cos(a), e.ex[1] * std::cos(a), e.ex[2] * std::cos(a)}, e.ey, std::sin(a));
    SurfPick q; bool hq = hit(s, e, add(e.o, dv, R), q);
    if (!differ(on, c, hq, q)) continue;
    double lo = 0, hi = R; SurfPick A = c, B = q; bool ha = on, hb = hq;
    for (int k = 0; k < 9 && hi - lo > 0.002; k++) {
      const double m = (lo + hi) / 2;
      SurfPick x; bool hx = hit(s, e, add(e.o, dv, m), x);
      if (differ(ha, A, hx, x)) { hi = m; B = x; hb = hx; } else { lo = m; A = x; ha = hx; }
    }
    D3 T;  // punktet på den nærmeste av de to flatene
    if (ha && hb) T = dot3(add(A.p, B.p, -1), e.dir) < 0 ? A.p : B.p; else if (ha) T = A.p; else if (hb) T = B.p; else continue;
    SurfPick x = sharpen(s, T, e);
    if (!x.ok()) { if (angleBetween(ha ? A.n : B.n, e.dir) > 100 && !(ha && hb)) continue; x.kind = SurfPick::EDGE; x.p = T; x.n = ha ? A.n : B.n; }
    const D3 w = add(x.p, e.o, -1);
    double d = std::hypot(dot3(w, e.ex), dot3(w, e.ey));
    if (d > 1.4 * R) continue;
    if (x.kind == SurfPick::CORNER) d *= 0.5;  // hjørner er lettere å treffe
    if (d < bd) { bd = d; best = x; }
  }
  return best.ok() ? best : c;
}

CylFit fitCylinder(const Solid& s, const D3& p, const D3& n) {
  CylFit f;
  std::vector<SurfEnd> E;
  D3 axis{}, c{}; double R = 0;
  std::vector<D3> P;
  double rad = 2.6 * s.h;
  // 1. naboene viser krumningen: aksen er retningen normalen ikke endrer seg i
  for (int it = 0; it < 5; it++, rad *= 1.7) {
    nearEnds(s, p, rad, E);
    double A[3][3] = {}, V[3][3], w[3];
    int k = 0; double mx = 0;
    P.clear();
    std::vector<D3> N;
    for (auto& e : E) {
      const D3 d = add(e.p, p, -1);
      const double an = angleBetween(e.n, n);
      if (an > 50 || std::fabs(dot3(d, n)) > 0.7 * len3(d) + 0.01) continue;
      P.push_back(e.p); N.push_back(e.n); mx = std::max(mx, an);
      const D3 q = add(e.n, n, -1);
      for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) A[i][j] += q[i] * q[j];
      k++;
    }
    if (k < 6 || mx < 4) { if (it == 4) { f.plane = k >= 6 && mx < 1; return f; } continue; }
    jacobi(A, V, w);
    // normalen selv har liten spredning i egen retning: aksen er den minste som er på tvers av n
    int o[3] = {0, 1, 2};
    std::sort(o, o + 3, [&](int a, int b) { return w[a] > w[b]; });
    D3 v = {V[0][o[0]], V[1][o[0]], V[2][o[0]]};
    v = unit(add(v, n, -dot3(v, n)));
    axis = unit(crs(n, v));
    double sw = 0, sr = 0;  // radius: |dp| = R |dn| langs v
    for (size_t i = 0; i < P.size(); i++) { const double a = dot3(add(P[i], p, -1), v), b = dot3(N[i], v); sw += b * b; sr += a * b; }
    if (sw < 1e-9) return f;
    R = sr / sw;
    break;
  }
  if (std::fabs(R) < 0.02 || std::fabs(R) > 5000) return f;
  f.inside = R < 0;
  c = add(p, n, -R); R = std::fabs(R);
  // Hulkiler og radier går ofte rundt en akse (dreid, eller i bunnen av et hull). Rullet ut rundt den aksen er også de sylindre.
  // Den er spindelen (Z i nullpunktet), eller parallell med maskinakse k gjennom punktet der normalene krysser hverandre
  int k = -1; double ox = 0, oy = 0;
  auto roll = [&] {
    if (k < 0) return;
    const size_t a = (size_t)(k + 1) % 3, b = (size_t)(k + 2) % 3;
    const double x = p[a] - ox, y = p[b] - oy, r0 = std::hypot(x, y), t0 = std::atan2(y, x);
    for (auto& e : E) {
      const double ex = e.p[a] - ox, ey = e.p[b] - oy, r = std::hypot(ex, ey), t = std::remainder(std::atan2(ey, ex) - t0, 360 * DEG), co = std::cos(t), si = std::sin(t), nx = e.n[a];
      e.p[a] = ox + (x * r - y * t * r0) / r0; e.p[b] = oy + (y * r + x * t * r0) / r0;
      e.n[a] = nx * co + e.n[b] * si; e.n[b] = e.n[b] * co - nx * si;
    }
  };
  auto findAxis = [&](int dir) {
    const size_t a = (size_t)(dir + 1) % 3, b = (size_t)(dir + 2) % 3;
    double xx = 0, xy = 0, yy = 0, bx = 0, by = 0, w = 0;
    nearEnds(s, p, std::max(rad, R), E);
    for (auto& e : E) {
      if (angleBetween(e.n, n) > 50) continue;
      const double x = e.p[a] - p[a], y = e.p[b] - p[b], ux = e.n[b], uy = -e.n[a], d = ux * x + uy * y;  // linjen langs normalen: u · (c - p) = d
      xx += ux * ux; xy += ux * uy; yy += uy * uy; bx += ux * d; by += uy * d; w++;
    }
    const double det = xx * yy - xy * xy;
    if (w < 6 || det < 1e-7 * (xx + yy) * (xx + yy)) return false;
    ox = p[a] + (bx * yy - by * xy) / det; oy = p[b] + (by * xx - bx * xy) / det; k = dir;
    return std::hypot(p[a] - ox, p[b] - oy) > 1e-3;
  };
  double straight = 0;  // andelen av normalene som står på tvers av aksen
  // 2. tilpass sirkel og akse til stadig større deler av flaten
  auto fit = [&](double reach, double tol) {
    nearEnds(s, p, reach, E, 30000); roll();
    P.clear();
    std::vector<D3> N;
    for (auto& e : E) {
      D3 d = add(e.p, c, -1); d = add(d, axis, -dot3(d, axis));
      const double r = len3(d);
      if (std::fabs(r - R) > tol || r < 1e-9) continue;
      if (angleBetween(e.n, d) * (f.inside ? -1 : 1) + (f.inside ? 180 : 0) > 6) continue;
      P.push_back(e.p); N.push_back(e.n);
    }
    if (P.size() < 8) return false;
    // aksen: minste egenvektor for normalene
    double A[3][3] = {}, V[3][3], w[3];
    for (auto& q : N) for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) A[i][j] += q[i] * q[j];
    jacobi(A, V, w);
    int m = 0; for (int i = 1; i < 3; i++) if (w[i] < w[m]) m = i;
    D3 ax = unit({V[0][m], V[1][m], V[2][m]});
    if (std::fabs(dot3(ax, axis)) > 0.95) axis = ax;
    for (int k = 0; k < 3; k++) if (std::fabs(std::fabs(axis[k]) - 1) < 1e-4) { axis = {}; axis[k] = 1; }  // parallell med en maskinakse
    // sirkel i planet på tvers (Kåsa), rundt p for tallenes skyld
    D3 u = unit(crs(axis, std::fabs(axis[0]) < 0.9 ? D3{1, 0, 0} : D3{0, 1, 0})), v = crs(axis, u);
    double S[3][4] = {};
    for (auto& q : P) {
      const double x = dot3(add(q, p, -1), u), y = dot3(add(q, p, -1), v), z = x * x + y * y, g[3] = {x, y, 1};
      for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) S[i][j] += g[i] * g[j]; S[i][3] += g[i] * z; }
    }
    for (int i = 0; i < 3; i++) {
      int b = i; for (int j = i + 1; j < 3; j++) if (std::fabs(S[j][i]) > std::fabs(S[b][i])) b = j;
      std::swap(S[i], S[b]);
      if (std::fabs(S[i][i]) < 1e-12) return false;
      for (int j = 0; j < 3; j++) if (j != i) { const double k = S[j][i] / S[i][i]; for (int q = i; q < 4; q++) S[j][q] -= k * S[i][q]; }
    }
    const double cx = S[0][3] / S[0][0] / 2, cy = S[1][3] / S[1][1] / 2, r2 = S[2][3] / S[2][2] + cx * cx + cy * cy;
    if (!(r2 > 0)) return false;
    c = add(add(p, u, cx), v, cy); R = std::sqrt(r2);
    f.rms = 0;
    std::vector<uint8_t> seen(72, 0);
    for (auto& q : P) { const D3 d = add(q, c, -1); const double x = dot3(d, u), y = dot3(d, v), er = std::hypot(x, y) - R; f.rms += er * er; seen[(size_t)((std::atan2(y, x) / DEG + 180) / 5) % 72] = 1; }
    f.rms = std::sqrt(f.rms / (double)P.size());
    f.arc = 0; for (auto q : seen) f.arc += q * 5;
    std::vector<double> turn;
    f.skew = 0; straight = 0;
    for (auto& q : N) { const double a = dot3(q, axis); f.skew += a * a; straight += std::fabs(a) < 0.35 * DEG; turn.push_back(std::atan2(dot3(q, v), dot3(q, u)) / DEG); }
    f.skew = std::sqrt(f.skew / (double)N.size()) / DEG; straight /= (double)N.size();
    // normalene på en kjegle ligger i et plan som ikke går gjennom null
    D3 mid{}; for (auto& q : N) mid = add(mid, q, 1 / (double)N.size());
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { A[i][j] = 0; for (auto& q : N) A[i][j] += (q[i] - mid[i]) * (q[j] - mid[j]); }
    jacobi(A, V, w);
    f.cone = f.skew > 0.35 && std::sqrt(std::max(0.0, std::min({w[0], w[1], w[2]})) / (double)N.size()) < 0.5 * DEG;
    std::sort(turn.begin(), turn.end());
    size_t most = 0; for (size_t i = 0, j = 0; i < turn.size(); i++) { while (turn[i] - turn[j] > 2) j++; most = std::max(most, i - j + 1); }
    f.same = (double)most / (double)N.size();
    return true;
  };
  // Punkter på en kjegle kan ligge nær en skrå sylinder, og da blir diameteren feil. På en sylinder står normalene på tvers av aksen,
  // på en kjegle står de 1-3° skjevt. En kule eller en hulkil langs en kurve er også skjev, men der stemmer radien
  const D3 axis0 = axis, c0 = c; const double R0 = R;
  CylFit first;
  // go -2: flaten som den er, -1: rullet ut rundt spindelen, 0 til 2: rundt en akse langs Z, X eller Y
  for (int go = -2; go < 3; go++) {
    axis = axis0; c = c0; R = R0;
    if (go == -1) { if (std::hypot(p[0], p[1]) < 1e-3) continue; k = 2; ox = oy = 0; }
    if (go >= 0 && !findAxis((go + 2) % 3)) continue;
    const bool fits = fit(rad, std::max(0.05, 0.08 * R)) && fit(std::min(2.3 * R, std::max(rad, R)), std::max(0.02, 0.03 * R)) && fit(std::max(rad, 2.3 * R), std::max(0.02, 0.005 * R));
    f.axis = axis; f.c = c; f.R = R;
    f.ok = fits && f.rms < std::max(0.02, 0.01 * R);
    if (go == -2) first = f;
    // et hull med kulebunn eller hulkil går jevnt over i den, så noen av normalene er skjeve
    if (f.ok && (go == -2 ? f.skew < 0.35 || straight > 0.5 : f.skew < 0.05 && f.same < 0.3 && R > 0.5 * s.h)) return f;
  }
  f = first;
  f.cone = f.cone && f.ok;
  if (!f.ok || f.cone) { f.ok = false; return f; }
  // rett i lengderetningen rundt spindelen: kjegle eller kort sylinder
  k = 2; ox = oy = 0; f.ok = std::hypot(p[0], p[1]) < 1e-3;
  if (f.ok) return f;
  nearEnds(s, p, std::max(rad, 0.5 * R0), E, 30000); roll();
  size_t all = 0, line = 0;
  for (auto& e : E) { const double a = angleBetween(e.n, n); all += a < 10; line += a < 1; }
  f.ok = (double)line < 0.6 * (double)all;
  return f;
}

int stepOfSurface(const SolidRun& run, const nc::Machine& m, const Solid& shown, const D3& p, const D3& n, int pos) {
  if (run.ck.empty()) return -2;
  std::vector<SurfEnd> E;
  nearEnds(shown, p, 2.5 * shown.h, E);
  const SurfEnd* best = nullptr; double bd = 1e30;
  for (auto& e : E) {
    if (dot3(e.n, n) < 0.9 || std::fabs(e.n[e.dir]) < 0.3) continue;
    const double off = std::fabs(dot3(add(e.p, p, -1), e.n)), d = off * 6 + len3(add(e.p, p, -1));
    if (d < bd) { bd = d; best = &e; }
  }
  if (!best) return -2;
  // punktet like utenfor flaten på den samme strålen: da er svaret nøyaktig
  const int d = best->dir;
  const double t = best->p[d] + (best->n[d] > 0 ? 0.004 : -0.004) / std::max(0.3, std::fabs(best->n[d]));
  const int ka = d == 2 ? 1 : 2, kb = d == 0 ? 1 : 0;
  auto has = [&](const Solid& s) {  // strålen har et annet nummer i et utsnitt
    const Solid::End* e = nullptr;
    const Solid::Ray* r = s.ray(d, best->a - (int)std::lround((s.o[ka] - shown.o[ka]) / s.h), best->b - (int)std::lround((s.o[kb] - shown.o[kb]) / s.h), &e);
    if (r) for (int k = 0; k < r->n; k++) if (t >= e[2 * k].p && t <= e[2 * k + 1].p) return true;
    return false;
  };
  if (!has(run.start)) return -1;
  size_t k = 0;
  while (k + 1 < run.ck.size() && run.ck[k + 1].first <= pos && has(*run.ck[k + 1].second)) k++;
  Solid cur = run.ck[k].second->crop(best->p, 3);  // bare strålene rundt punktet, som i stepThatCut
  int lo = run.ck[k].first, hi = pos;
  if (k + 1 < run.ck.size()) hi = std::min(hi, run.ck[k + 1].first);
  {
    Solid x = cur;
    solidAdvance(run, m, x, lo, hi);
    if (has(x)) cur = *run.ck[k].second;  // punktet var i en bit som falt av: det sees bare på hele emnet
  }
  while (hi - lo > 1) {
    const int mid = lo + (hi - lo) / 2;
    Solid x = cur;
    solidAdvance(run, m, x, lo, mid);
    if (has(x)) { cur = std::move(x); lo = mid; } else hi = mid;
  }
  return lo;
}
