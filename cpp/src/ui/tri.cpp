// Tri-dexel: se tri.h
#include "tri.h"
#include "background.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>
#include <thread>

namespace {
constexpr double PI_ = 3.14159265358979323846, INF = 1e30;
constexpr float FILM = 0.003f;  // tynnere hinner er avrunding, ikke materiale
double dot(const D3& a, const D3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
D3 sub3(const D3& a, const D3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
double len2(double x, double y) { return std::sqrt(x * x + y * y); }  // std::hypot er mange ganger tregere, og vernet mot overflyt trengs ikke
D3 cross3(const D3& a, const D3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }

// normal i åttesidet koding, 12 bit per akse
uint32_t enc(double x, double y, double z, uint8_t tag) {
  double s = std::fabs(x) + std::fabs(y) + std::fabs(z);
  if (!(s > 1e-12)) { x = 0; y = 0; z = 1; s = 1; }
  x /= s; y /= s;
  if (z < 0) { double a = (1 - std::fabs(y)) * (x >= 0 ? 1 : -1), b = (1 - std::fabs(x)) * (y >= 0 ? 1 : -1); x = a; y = b; }
  auto q = [](double v) { const double w = (v * 0.5 + 0.5) * 4095; return w > 0 ? std::min(4095u, (uint32_t)(w + 0.5)) : 0u; };
  return q(x) | q(y) << 12 | (uint32_t)tag << 24;
}
void dec(uint32_t c, float n[3]) {
  float x = (float)(c & 4095) / 4095 * 2 - 1, y = (float)(c >> 12 & 4095) / 4095 * 2 - 1, z = 1 - std::fabs(x) - std::fabs(y);
  if (z < 0) { float a = (1 - std::fabs(y)) * (x >= 0 ? 1.f : -1.f), b = (1 - std::fabs(x)) * (y >= 0 ? 1.f : -1.f); x = a; y = b; }
  float l = std::sqrt(x * x + y * y + z * z);
  n[0] = x / l; n[1] = y / l; n[2] = z / l;
}
template <class F> void parallel(int n, F&& f, unsigned nt = simThreads()) {
  bg::parallel((size_t)std::max(0, n), nt, [&](size_t i, unsigned id) { f((int)i, (int)id); });
}
}  // namespace

double simCells = 6e7;
unsigned simThreads() { static const unsigned n = std::max(1u, std::min(12u, std::thread::hardware_concurrency())); return n; }

/* ---------- Rutenett og råemne ---------- */
void Solid::grid(double x0, double x1, double y0, double y1, double z0, double z1, bool fine) {
  double V = (x1 - x0) * (y1 - y0) * (z1 - z0);
  h = std::max(0.05, std::min(3.0, std::cbrt(V / (fine ? 4 * simCells : simCells))));
  double lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  for (int k = 0; k < 3; k++) {
    // skjev start, så flater på hele mål ikke faller nøyaktig på et punkt
    o[k] = lo[k] - h * (1.3719 + 0.0173 * k);
    n[k] = (int)std::ceil((hi[k] + h * 1.3 - o[k]) / h) + 1;
  }
  tiles.clear(); dirty.clear(); dirtyAll = true;
  for (int d = 0; d < 3; d++) {
    int na = d == 2 ? n[1] : n[2], nb = d == 0 ? n[1] : n[0], per = std::max(4, (na + 63) / 64);
    tileOf[d].assign(na, 0);
    for (int a = 0; a < na; a += per) {
      auto tp = std::make_shared<Tile>(); Tile& t = *tp; t.dir = d; t.a0 = a; t.a1 = std::min(na, a + per); t.nb = nb;
      t.ray.assign((size_t)(t.a1 - t.a0) * nb, Ray{0, 0, 0});
      for (int q = t.a0; q < t.a1; q++) tileOf[d][q] = (int)tiles.size();
      tiles.push_back(std::move(tp));
    }
  }
}
namespace {
// egen kopi før endring når flisen deles med et sjekkpunkt
Solid::Tile& own(std::shared_ptr<Solid::Tile>& p) { if (p.use_count() > 1) p = std::make_shared<Solid::Tile>(*p); return *p; }
void put(Solid::Tile& t, size_t i, std::initializer_list<Solid::End> e) {
  auto& r = t.ray[i];
  r.off = (uint32_t)t.pool.size(); r.n = (uint16_t)(e.size() / 2); r.cap = (uint16_t)std::max<size_t>(2, r.n);
  t.pool.insert(t.pool.end(), e);
  t.pool.resize(r.off + (size_t)r.cap * 2, Solid::End{0, 0});
}
}  // namespace
void Solid::initCyl(double zFront, double len, double dOut, double dIn, bool fine) {
  ok = false;
  if (!(len > 0) || !(dOut > 0) || len > 5000 || dOut > 5000) return;
  double R = dOut / 2, r = std::max(0.0, std::min(dIn / 2, R - 0.01)), zb = zFront - len;
  rmax = R; zlo = zb; zhi = zFront;
  grid(-R, R, -R, R, zb, zFront, fine);
  parallel((int)tiles.size(), [&](int ti, int) {
    Tile& t = *tiles[ti];
    for (int a = t.a0; a < t.a1; a++) for (int b = 0; b < t.nb; b++) {
      size_t i = (size_t)(a - t.a0) * t.nb + b;
      if (t.dir == 2) {
        double y = o[1] + a * h, x = o[0] + b * h, q = std::hypot(x, y);
        if (q < R && q >= r) put(t, i, {{(float)zb, enc(0, 0, -1, 0)}, {(float)zFront, enc(0, 0, 1, 0)}});
        continue;
      }
      double z = o[2] + a * h, s = o[t.dir == 0 ? 1 : 0] + b * h;
      if (z < zb || z > zFront || std::fabs(s) >= R) continue;
      double X = std::sqrt(R * R - s * s), x = std::fabs(s) < r ? std::sqrt(r * r - s * s) : 0;
      auto N = [&](double q, double sg) { return t.dir == 0 ? enc(sg * q, sg * s, 0, 0) : enc(sg * s, sg * q, 0, 0); };
      if (x > 0) put(t, i, {{(float)-X, N(-X, 1)}, {(float)-x, N(-x, -1)}, {(float)x, N(x, -1)}, {(float)X, N(X, 1)}});
      else put(t, i, {{(float)-X, N(-X, 1)}, {(float)X, N(X, 1)}});
    }
  });
  ok = true;
}
void Solid::initBox(double x0, double x1, double y0, double y1, double zb, double zt, bool fine) {
  ok = false;
  if (!(x1 > x0) || !(y1 > y0) || !(zt > zb) || zt - zb > 5000 || x1 - x0 > 5000 || y1 - y0 > 5000) return;
  rmax = 0; zlo = zb; zhi = zt;
  for (double x : {x0, x1}) for (double y : {y0, y1}) rmax = std::max(rmax, std::hypot(x, y));
  grid(x0, x1, y0, y1, zb, zt, fine);
  double lo[3] = {x0, y0, zb}, hi[3] = {x1, y1, zt};
  for (auto& tp : tiles) {
    Tile& t = *tp;
    int ka = t.dir == 2 ? 1 : 2, kb = t.dir == 0 ? 1 : 0;
    double e[3] = {0, 0, 0}; e[t.dir] = 1;
    uint32_t n0 = enc(-e[0], -e[1], -e[2], 0), n1 = enc(e[0], e[1], e[2], 0);
    for (int a = t.a0; a < t.a1; a++) for (int b = 0; b < t.nb; b++) {
      double A = o[ka] + a * h, B = o[kb] + b * h;
      if (A < lo[ka] || A > hi[ka] || B < lo[kb] || B > hi[kb]) continue;
      put(t, (size_t)(a - t.a0) * t.nb + b, {{(float)lo[t.dir], n0}, {(float)hi[t.dir], n1}});
    }
  }
  ok = true;
}
const Solid::Ray* Solid::ray(int d, int a, int b, const End** e) const {
  if (!ok || a < 0 || a >= (int)tileOf[d].size()) return nullptr;
  const Tile& t = *tiles[tileOf[d][a]];
  if (b < 0 || b >= t.nb) return nullptr;
  const Ray& r = t.ray[(size_t)(a - t.a0) * t.nb + b];
  *e = t.pool.data() + r.off;
  return &r;
}
bool Solid::has(double x, double y, double z) const {
  if (!ok) return false;
  double p[3] = {x, y, z};
  int vote = 0;
  for (int d = 0; d < 3; d++) {  // flertallet av de tre nærmeste strålene
    int ka = d == 2 ? 1 : 2, kb = d == 0 ? 1 : 0;
    const End* e = nullptr;
    const Ray* r = ray(d, (int)std::lround((p[ka] - o[ka]) / h), (int)std::lround((p[kb] - o[kb]) / h), &e);
    if (r) for (int k = 0; k < r->n; k++) if (p[d] >= e[2 * k].p && p[d] <= e[2 * k + 1].p) { vote++; break; }
  }
  return vote >= 2;
}
bool Solid::surfDist(const float p[3], const float n[3], double maxD, float& out, float sn[3]) const {
  int d = std::fabs(n[0]) > std::fabs(n[1]) ? 0 : 1;
  if (std::fabs(n[2]) > std::fabs(n[d])) d = 2;
  int ka = d == 2 ? 1 : 2, kb = d == 0 ? 1 : 0;
  const End* e = nullptr;
  const Ray* r = ray(d, (int)std::lround((p[ka] - o[ka]) / h), (int)std::lround((p[kb] - o[kb]) / h), &e);
  if (!r) return false;
  double best = maxD;
  bool f = false;
  float q[3];
  q[ka] = (float)(o[ka] + std::lround((p[ka] - o[ka]) / h) * h); q[kb] = (float)(o[kb] + std::lround((p[kb] - o[kb]) / h) * h);
  for (int i = 0; i < 2 * r->n; i++) {
    if (std::fabs(e[i].p - p[d]) > 3 * maxD) continue;
    float m[3];
    dec(e[i].nt, m);
    if (m[0] * n[0] + m[1] * n[1] + m[2] * n[2] < 0.95f) continue;
    q[d] = e[i].p;
    double v = (p[0] - q[0]) * m[0] + (p[1] - q[1]) * m[1] + (p[2] - q[2]) * m[2];
    if (std::fabs(v) < best) { best = std::fabs(v); out = (float)v; for (int k = 0; k < 3; k++) sn[k] = m[k]; f = true; }
  }
  return f;
}
void nearEnds(const Solid& s, const D3& p, double r, std::vector<SurfEnd>& out, size_t cap) {
  out.clear();
  if (!s.ok) return;
  for (int d = 0; d < 3; d++) {
    const int ka = d == 2 ? 1 : 2, kb = d == 0 ? 1 : 0;
    const int a0 = std::max(0, (int)std::ceil((p[ka] - r - s.o[ka]) / s.h)), a1 = std::min(s.n[ka] - 1, (int)std::floor((p[ka] + r - s.o[ka]) / s.h));
    const int b0 = std::max(0, (int)std::ceil((p[kb] - r - s.o[kb]) / s.h)), b1 = std::min(s.n[kb] - 1, (int)std::floor((p[kb] + r - s.o[kb]) / s.h));
    if (a1 < a0 || b1 < b0) continue;
    int sd = 1;
    while ((double)((a1 - a0) / sd + 1) * ((b1 - b0) / sd + 1) > (double)cap / 3) sd++;
    for (int a = a0; a <= a1; a += sd) for (int b = b0; b <= b1; b += sd) {
      const Solid::End* e = nullptr;
      const Solid::Ray* q = s.ray(d, a, b, &e);
      if (!q) continue;
      const double da = s.o[ka] + a * s.h - p[ka], db = s.o[kb] + b * s.h - p[kb], m = r * r - da * da - db * db;
      if (m < 0) continue;
      for (int i = 0; i < 2 * q->n; i++) {
        const double t = e[i].p - p[d];
        if (t * t > m) continue;
        float n[3];
        dec(e[i].nt, n);
        SurfEnd x;
        x.p[ka] = p[ka] + da; x.p[kb] = p[kb] + db; x.p[d] = e[i].p;
        for (float& c : n) if (std::fabs(c) < 4e-4f) c = 0;  // kodingen har ikke nøyaktig null
        x.n = {n[0], n[1], n[2]}; x.tag = (uint8_t)(e[i].nt & 255); x.dir = d; x.a = a; x.b = b;
        out.push_back(x);
      }
    }
  }
}
Solid Solid::crop(const D3& p, int r) const {
  Solid s;
  if (!ok) return s;
  int i0[3];
  for (int k = 0; k < 3; k++) {
    i0[k] = std::max(0, std::min(n[k] - 1, (int)std::lround((p[k] - o[k]) / h) - r));
    s.n[k] = std::min(n[k] - i0[k], 2 * r + 1); s.o[k] = o[k] + i0[k] * h;
  }
  s.h = h; s.rmax = rmax; s.zlo = zlo; s.zhi = zhi; s.cropped = s.ok = true;
  for (int d = 0; d < 3; d++) {
    const int ka = d == 2 ? 1 : 2, kb = d == 0 ? 1 : 0;
    auto t = std::make_shared<Tile>();
    t->dir = d; t->a1 = s.n[ka]; t->nb = s.n[kb]; t->ray.assign((size_t)t->a1 * t->nb, Ray{0, 0, 0});
    s.tileOf[d].assign(t->a1, d);
    for (int a = 0; a < t->a1; a++) for (int b = 0; b < t->nb; b++) {
      const End* e = nullptr;
      const Ray* q = ray(d, a + i0[ka], b + i0[kb], &e);
      if (!q || !q->n) continue;
      t->ray[(size_t)a * t->nb + b] = {(uint32_t)t->pool.size(), q->n, q->n};
      t->pool.insert(t->pool.end(), e, e + 2 * q->n);
    }
    s.tiles.push_back(std::move(t));
  }
  return s;
}
double Solid::volume() const {
  double v = 0;
  for (auto& t : tiles) for (auto& r : t->ray) for (int k = 0; k < r.n; k++) v += t->pool[r.off + 2 * k + 1].p - t->pool[r.off + 2 * k].p;
  return v * h * h / 3;
}
size_t Solid::bytes() const { size_t b = 0; for (auto& t : tiles) b += t->ray.size() * sizeof(Ray) + t->pool.size() * sizeof(End); return b; }

/* ---------- Ta bort et stykke av en stråle ---------- */
namespace {
template <class A, class B> float cutRay(Solid::Tile& t, Solid::Ray& r, float L, float H, A&& nL, B&& nH) {
  if (!r.n || !(H > L)) return 0;
  Solid::End* e = t.pool.data() + r.off;
  float rem = 0;
  int n = r.n;
  for (int k = 0; k < n; k++) {
    float s = e[2 * k].p, f = e[2 * k + 1].p;
    if (f <= L) continue;
    if (s >= H) break;
    bool a = s + FILM < L, b = f > H + FILM;
    rem += std::min(f, H) - std::max(s, L);
    if (a && b) {  // hull midt i: ett intervall til
      if (n == r.cap) {
        int cap = std::min(60000, r.cap * 2);
        if (n >= cap) return rem;
        uint32_t off = (uint32_t)t.pool.size();
        t.pool.resize(off + (size_t)cap * 2);
        std::memcpy((void*)(t.pool.data() + off), (const void*)(t.pool.data() + r.off), (size_t)n * 2 * sizeof(Solid::End));
        r.off = off; r.cap = (uint16_t)cap;
        e = t.pool.data() + off;
      }
      std::memmove((void*)(e + 2 * k + 3), (const void*)(e + 2 * k + 1), (size_t)(2 * n - 2 * k - 1) * sizeof(Solid::End));
      e[2 * k + 1] = {L, nL()}; e[2 * k + 2] = {H, nH()};
      n++;
      break;
    }
    if (a) e[2 * k + 1] = {L, nL()};
    else if (b) { e[2 * k] = {H, nH()}; break; }
    else { std::memmove((void*)(e + 2 * k), (const void*)(e + 2 * k + 2), (size_t)(2 * n - 2 * k - 2) * sizeof(Solid::End)); n--; k--; }
  }
  r.n = (uint16_t)n;
  return rem;
}
float overlap(const Solid::Tile& t, const Solid::Ray& r, float L, float H, float& e0, float& e1) {
  const Solid::End* e = t.pool.data() + r.off;
  float v = 0;
  for (int k = 0; k < r.n; k++) { float a = std::max(L, e[2 * k].p), b = std::min(H, e[2 * k + 1].p); if (b > a) { if (v == 0) e0 = a; e1 = b; v += b - a; } }
  return v;
}

/* ---------- Skjæring mellom stråle og verktøy ---------- */
struct Hit { double t = 0; D3 n{}; };         // n: ut av verktøyet
struct Plain { const D3& operator()(const Hit& h) const { return h.n; } };
// De fleste treffene ligger i luft, der det er skåret før. Her regnes derfor normalen først når strålen kuttes:
// w sier hvilken flate det er, og k hører til den
struct Mark { double t, k; int w; };
template <class H> struct Span { H a{}, b{}; bool ok = false; };
template <class H> void join(Span<H>& s, const H& a, const H& b) {
  if (!(b.t > a.t)) return;
  if (!s.ok) { s.a = a; s.b = b; s.ok = true; return; }
  if (a.t < s.a.t) s.a = a;
  if (b.t > s.b.t) s.b = b;
}
// qa t^2 + 2 qb t + qc <= 0
int quad(double qa, double qb, double qc, double o[4]) {
  if (std::fabs(qa) < 1e-13) {
    if (std::fabs(qb) < 1e-13) { if (qc > 0) return 0; o[0] = -INF; o[1] = INF; return 1; }
    double x = -qc / (2 * qb);
    if (qb > 0) { o[0] = -INF; o[1] = x; } else { o[0] = x; o[1] = INF; }
    return 1;
  }
  double D = qb * qb - qa * qc;
  if (D <= 0) { if (qa < 0) { o[0] = -INF; o[1] = INF; return 1; } return 0; }
  double s = std::sqrt(D), x = (-qb - s) / qa, y = (-qb + s) / qa;
  if (x > y) std::swap(x, y);
  if (qa > 0) { o[0] = x; o[1] = y; return 1; }
  o[0] = -INF; o[1] = x; o[2] = y; o[3] = INF;
  return 2;
}
// stråle O + t e_d mot verktøy med spiss P og akse v. out: ett intervall (konveks) eller ett per del
template <class F> void rayStamp(const RevTool& T, const D3& P, const D3& v, const D3& O, int d, double lim, F&& out) {
  D3 w = sub3(O, P);
  double wv = dot(w, v), dv = v[d];
  D3 q0 = {w[0] - wv * v[0], w[1] - wv * v[1], w[2] - wv * v[2]}, q1 = {-dv * v[0], -dv * v[1], -dv * v[2]};
  q1[d] += 1;
  double A = dot(q1, q1), B = dot(q0, q1), C = dot(q0, q0);
  Span<Mark> sp;
  enum { UNDER, OVER, SIDE, BALL };
  auto nrm = [&](const Mark& h) {
    if (h.w == OVER) return v;
    if (h.w == BALL) { D3 n = {w[0] - v[0] * T.A, w[1] - v[1] * T.A, w[2] - v[2] * T.A}; n[d] += h.t; return n; }
    if (h.w == SIDE) {
      D3 n = {q0[0] + h.t * q1[0], q0[1] + h.t * q1[1], q0[2] + h.t * q1[2]};
      double r = std::sqrt(dot(n, n));
      if (r >= 1e-12) { for (int c = 0; c < 3; c++) n[c] = n[c] / r - h.k * v[c]; return n; }
    }
    return D3{-v[0], -v[1], -v[2]};
  };
  auto axial = [&](double a0, double a1, Mark& l, Mark& h) {
    if (std::fabs(dv) < 1e-12) { if (wv < a0 || wv > a1) return false; l = {-INF, 0, UNDER}; h = {INF, 0, UNDER}; return true; }
    double x = (a0 - wv) / dv, y = (a1 - wv) / dv;
    if (x < y) { l = {x, 0, UNDER}; h = {y, 0, OVER}; } else { l = {y, 0, OVER}; h = {x, 0, UNDER}; }
    return true;
  };
  for (auto& g : T.seg) {
    if (g.a0 > lim) continue;
    Mark l, u;
    if (!axial(g.a0, g.a1, l, u)) continue;
    double k = (g.r1 - g.r0) / std::max(1e-9, g.a1 - g.a0), f0 = g.r0 + k * (wv - g.a0), f1 = k * dv, o[4];
    int nq = quad(A - f1 * f1, B - f0 * f1, C - f0 * f0, o);
    for (int q = 0; q < nq; q++) {
      Mark a = l, b = u;
      if (o[2 * q] > a.t) a = {o[2 * q], k, SIDE};
      if (o[2 * q + 1] < b.t) b = {o[2 * q + 1], k, SIDE};
      if (!(b.t > a.t)) continue;
      if (T.convex) join(sp, a, b); else out(a, b, nrm);
    }
  }
  if (T.ball) {
    Mark l, u;
    if (axial(-1e-9, T.top, l, u)) {
      D3 e = {w[0] - v[0] * T.A, w[1] - v[1] * T.A, w[2] - v[2] * T.A};
      double o[4];
      if (quad(1, e[d], dot(e, e) - T.R * T.R, o)) {
        if (o[0] > l.t) l = {o[0], 0, BALL};
        if (o[1] < u.t) u = {o[1], 0, BALL};
        if (u.t > l.t) { if (T.convex) join(sp, l, u); else out(l, u, nrm); }
      }
    }
  }
  if (T.convex && sp.ok) out(sp.a, sp.b, nrm);
}
// halvrom n . p <= m
struct Clip {
  Hit a{-INF, {}}, b{INF, {}};
  bool half(const D3& n, double m, const D3& O, int d) {
    double o = m - dot(n, O), k = n[d];
    if (std::fabs(k) < 1e-12) return o >= 0;
    double t = o / k;
    if (k > 0) { if (t < b.t) b = {t, n}; } else if (t > a.t) a = {t, n};
    return b.t > a.t;
  }
};
template <class F> void rayPrism(const Prim& P, const D3& O, int d, F&& out) {
  const RevTool& T = *P.tool;
  D3 u = sub3(P.q, P.p);
  double L = std::sqrt(dot(u, u));
  if (L < 1e-9) return;
  for (double& x : u) x /= L;
  const D3& v = P.v;
  D3 w = cross3(v, u), mu = {-u[0], -u[1], -u[2]}, mv = {-v[0], -v[1], -v[2]};
  double pu = dot(P.p, u), pv = dot(P.p, v), pw = dot(P.p, w);
  Clip base;
  if (!base.half(u, pu + L, O, d) || !base.half(mu, -pu, O, d)) return;
  Span<Hit> sp;
  for (auto& g : T.seg) {
    if (!(g.a1 > g.a0)) continue;
    Clip c = base;
    if (!c.half(v, pv + g.a1, O, d) || !c.half(mv, -pv - g.a0, O, d)) continue;
    double k = (g.r1 - g.r0) / (g.a1 - g.a0), m = g.r0 - k * (pv + g.a0);  // |w| <= r0 + k (h - a0)
    D3 s0 = {w[0] - k * v[0], w[1] - k * v[1], w[2] - k * v[2]}, s1 = {-w[0] - k * v[0], -w[1] - k * v[1], -w[2] - k * v[2]};
    if (!c.half(s0, m + pw, O, d) || !c.half(s1, m - pw, O, d)) continue;
    if (T.convex) join(sp, c.a, c.b); else out(c.a, c.b, Plain{});
  }
  if (T.convex && sp.ok) out(sp.a, sp.b, Plain{});
}
template <class F> void rayCapsule(const Prim& P, const D3& O, int d, F&& out) {
  Span<Hit> sp;
  double R2 = P.R * P.R, o[4];
  for (const D3* e : {&P.p, &P.q}) {
    D3 w = sub3(O, *e);
    if (quad(1, w[d], dot(w, w) - R2, o)) { D3 a = w, b = w; a[d] += o[0]; b[d] += o[1]; join(sp, Hit{o[0], a}, Hit{o[1], b}); }
  }
  D3 u = sub3(P.q, P.p);
  double L = std::sqrt(dot(u, u));
  if (L > 1e-9) {
    for (double& x : u) x /= L;
    D3 w = sub3(O, P.p);
    double wu = dot(w, u), du = u[d];
    D3 q0 = {w[0] - wu * u[0], w[1] - wu * u[1], w[2] - wu * u[2]}, q1 = {-du * u[0], -du * u[1], -du * u[2]};
    q1[d] += 1;
    if (quad(dot(q1, q1), dot(q0, q1), dot(q0, q0) - R2, o)) {
      double t0 = o[0], t1 = o[1];
      bool ok = true;
      if (std::fabs(du) < 1e-12) ok = wu >= 0 && wu <= L;
      else { double x = -wu / du, y = (L - wu) / du; t0 = std::max(t0, std::min(x, y)); t1 = std::min(t1, std::max(x, y)); }
      if (ok && t1 > t0) { auto n = [&](double t) { return D3{q0[0] + t * q1[0], q0[1] + t * q1[1], q0[2] + t * q1[2]}; }; join(sp, Hit{t0, n(t0)}, Hit{t1, n(t1)}); }
    }
  }
  if (!sp.ok) return;
  if (P.top < 1e29) {
    Clip c; c.a = sp.a; c.b = sp.b;
    if (!c.half(P.nq, P.top + dot(P.p, P.nq), O, d)) return;
    out(c.a, c.b, Plain{});
  } else out(sp.a, sp.b, Plain{});
}
// Sylinderdelen av verktøyet langs en skrå bevegelse, eksakt. I hvert snitt på tvers er sveipet en
// sekskant: rektangelet [-c, c] x [a0, a1] flyttet (Lp, La), med c = sqrt(R^2 - y^2).
template <class F> void rayOblique(const Prim& P, const D3& O, int d, F&& out) {
  const D3& v = P.v;
  D3 mv = sub3(P.q, P.p);
  double La = dot(mv, v);
  D3 p = {mv[0] - La * v[0], mv[1] - La * v[1], mv[2] - La * v[2]};
  double Lp = std::sqrt(dot(p, p));
  if (Lp < 1e-9) return;
  for (double& x : p) x /= Lp;
  D3 w = cross3(v, p), o = sub3(O, P.p);
  const double x0 = dot(o, p), dx = p[d], y0 = dot(o, w), dy = w[d], a0 = dot(o, v), da = v[d], k = La / Lp, ak = std::fabs(k);
  enum { WP, WN, VP, VN, FWD, BACK, UP, DOWN };
  auto nrm = [&](const Mark& h) {
    switch (h.w) {
      case WP: return w;
      case WN: return D3{-w[0], -w[1], -w[2]};
      case VP: return v;
      case VN: return D3{-v[0], -v[1], -v[2]};
      default: break;
    }
    const double R = h.k, m = h.w == FWD || h.w == BACK ? 1 : ak, sg = h.w == FWD || h.w == UP ? 1 : -1;
    const double y = y0 + dy * h.t, s = std::sqrt(std::max(1e-9 * R * R, R * R - y * y));
    D3 r;
    for (int i = 0; i < 3; i++) r[i] = -sg * (h.w == FWD || h.w == BACK ? p[i] : v[i] - k * p[i]) + m * y / s * w[i];
    const double l = std::sqrt(dot(r, r));
    for (double& x : r) x /= l;
    return r;
  };
  Span<Mark> sp;
  const double pwv = dot(P.p, w), pv = dot(P.p, v);
  for (auto& g : P.tool->seg) {
    const double R = g.r0;
    if (std::fabs(g.r1 - R) > 1e-9 || !(g.a1 > g.a0)) continue;
    Mark ca{-INF, 0, WP}, cb{INF, 0, WP};
    auto half = [&](const D3& n, double m, int w) {  // halvrom n . p <= m
      const double o = m - dot(n, O), k = n[d];
      if (std::fabs(k) < 1e-12) return o >= 0;
      const double t = o / k;
      if (k > 0) { if (t < cb.t) cb = {t, 0, w}; } else if (t > ca.t) ca = {t, 0, w};
      return cb.t > ca.t;
    };
    if (!half(w, pwv + R, WP) || !half({-w[0], -w[1], -w[2]}, R - pwv, WN)) continue;
    double lo = g.a0 + std::min(0.0, La), hi = g.a1 + std::max(0.0, La);
    if (!half(v, pv + hi, VP) || !half({-v[0], -v[1], -v[2]}, -pv - lo, VN)) continue;
    // l0 + l1 t + m sqrt(R^2 - y^2) >= 0, m > 0: konveks mengde
    auto con = [&](double l0, double l1, double m, int w) {
      double q[4];
      int n = quad(l1 * l1 + m * m * dy * dy, l0 * l1 + m * m * y0 * dy, l0 * l0 - m * m * (R * R - y0 * y0), q);
      double A = INF, B = -INF;
      if (n) { A = q[0]; B = q[1]; }
      // delen der den rette leddet er positivt alene
      double r0 = ca.t, r1 = cb.t;
      if (std::fabs(l1) < 1e-12) { if (l0 < 0) r1 = r0 - 1; }
      else if (l1 > 0) r0 = std::max(r0, -l0 / l1); else r1 = std::min(r1, -l0 / l1);
      if (r1 >= r0) { A = std::min(A, r0); B = std::max(B, r1); }
      if (!(B > A)) return false;
      if (A > ca.t) ca = {A, R, w};
      if (B < cb.t) cb = {B, R, w};
      return cb.t > ca.t;
    };
    if (!con(x0, dx, 1, FWD) || !con(Lp - x0, -dx, 1, BACK)) continue;
    // over: a - a0 - k x + |k| c >= 0, under: a1 - a + k x + |k| c >= 0
    if (ak > 1e-9 && (!con(a0 - g.a0 - k * x0, da - k * dx, ak, UP) || !con(g.a1 - a0 + k * x0, -da + k * dx, ak, DOWN))) continue;
    join(sp, ca, cb);
  }
  if (sp.ok) out(sp.a, sp.b, nrm);
}
// punkt i en konveks mangekant (mot klokken); nærmeste kant gir normalen
bool inPoly(const std::vector<std::array<double, 2>>& p, double x, double y, double* nx = nullptr, double* ny = nullptr) {
  double best = -INF;
  for (size_t i = 0, n = p.size(); i < n; i++) {
    const auto &a = p[i], &b = p[(i + 1) % n];
    double ex = b[0] - a[0], ey = b[1] - a[1], l = std::hypot(ex, ey);
    if (l < 1e-12) continue;
    double dd = ((x - a[0]) * ey - (y - a[1]) * ex) / l;  // > 0 utenfor
    if (dd > 1e-9 && !nx) return false;
    if (dd > best) { best = dd; if (nx) { *nx = ey / l; *ny = -ex / l; } }
  }
  return best <= 1e-9;
}
// skjæring mellom mangekanten og linjen z = x (c 0) eller r = x (c 1)
bool lineCut(const std::vector<std::array<double, 2>>& H, int c, double x, TurnRegion::Iv& iv) {
  double lo = INF, hi = -INF;
  size_t i0 = 0, i1 = 0;  // kantene som gir lo og hi
  const size_t n = H.size();
  for (size_t i = 0; i < n; i++) {
    const auto &a = H[i], &b = H[i + 1 < n ? i + 1 : 0];
    const double p = a[c], q = b[c];
    if ((p <= x) == (q <= x)) continue;
    const double y = a[1 - c] + (b[1 - c] - a[1 - c]) * (x - p) / (q - p);
    if (y < lo) { lo = y; i0 = i; }
    if (y > hi) { hi = y; i1 = i; }
  }
  if (!(hi > lo)) return false;
  auto nrm = [&](size_t i, float& nz, float& nr) {  // ut av mangekanten er (er, -ez); ut av materialet er motsatt
    const auto &a = H[i], &b = H[i + 1 < n ? i + 1 : 0];
    const double ez = b[0] - a[0], er = b[1] - a[1], l = std::hypot(ez, er);
    nz = (float)(-er / l); nr = (float)(ez / l);
  };
  nrm(i0, iv.n0z, iv.n0r); nrm(i1, iv.n1z, iv.n1r);
  iv.a = (float)lo; iv.b = (float)hi;
  return true;
}
struct ThreadEval {
  const ThreadCut& T;
  double zl = INF, zh = -INF, rl = INF, rh = -INF, len, dir;
  explicit ThreadEval(const ThreadCut& t) : T(t) {
    for (auto& p : t.poly) { zl = std::min(zl, p[0]); zh = std::max(zh, p[0]); rl = std::min(rl, p[1]); rh = std::max(rh, p[1]); }
    len = std::fabs(t.zb - t.za); dir = t.zb >= t.za ? 1 : -1;
    straight = std::fabs(t.ra - t.rb) < 1e-9;
    if (straight) {  // tannens bredde for hver høyde
      const int N = 1024;
      wid.assign(N + 1, {1, 0});
      TurnRegion::Iv iv{};
      for (int i = 0; i <= N; i++) { double x = rl + (rh - rl) * (i + (i == 0 ? 1e-6 : i == N ? -1e-6 : 0)) / N; if (lineCut(t.poly, 1, x, iv)) wid[i] = {iv.a, iv.b}; }
    }
  }
  bool straight = false;
  std::vector<std::array<float, 2>> wid;
  bool at(const D3& P, D3* n = nullptr) const {
    D3 w = sub3(P, T.o);
    double a = dot(w, T.v), x = dot(w, T.u), y = dot(w, T.w), r = len2(x, y), th = std::atan2(y, x) / (2 * PI_);
    // høyregjenge: z øker med vinkelen
    double off = (T.left ? -1 : 1) * dir * th;
    off = (off - std::floor(off)) * T.lead;
    double ds = dir * (a - T.za), e0 = dir > 0 ? zl : -zh, e1 = dir > 0 ? zh : -zl;
    if (straight && !n) {
      double f = (r - T.ra - rl) / (rh - rl) * 1024;
      if (!(f >= 0) || f > 1024) return false;
      int i = std::min(1023, (int)f);
      f -= i;
      double lo = wid[i][0] + (wid[i + 1][0] - wid[i][0]) * f, hi = wid[i][1] + (wid[i + 1][1] - wid[i][1]) * f;
      if (dir < 0) { std::swap(lo, hi); lo = -lo; hi = -hi; }
      double k = std::max(0.0, std::ceil((ds - hi - off) / T.lead - 1e-12));
      return k <= (ds - lo - off) / T.lead + 1e-12 && off + k * T.lead <= len;
    }
    int k0 = std::max(0, (int)std::ceil((ds - e1 - off) / T.lead)), k1 = (int)std::floor((ds - e0 - off) / T.lead);
    double bx = 0, by = 0;
    for (int k = k0; k <= k1; k++) {
      double d = off + k * T.lead;
      if (d > len) break;
      double rt = T.ra + (T.rb - T.ra) * (len > 0 ? d / len : 0);
      if (n) {
        if (inPoly(T.poly, a - (T.za + dir * d), r - rt, &bx, &by)) break;
      } else if (inPoly(T.poly, a - (T.za + dir * d), r - rt)) return true;
    }
    if (n) { double q = r > 1e-9 ? by / r : 0; for (int c = 0; c < 3; c++) (*n)[c] = bx * T.v[c] + q * (x * T.u[c] + y * T.w[c]); }
    return false;
  }
};
// m: intervallene med materiale på strålen. Bare det som ligger i ringen gjengen dekker, undersøkes.
template <class F> void rayThread(const ThreadEval& E, double h, double t0, double t1, const D3& O, int d, const std::vector<std::array<float, 2>>& m, F&& out) {
  const ThreadCut& T = E.T;
  const double r0 = std::max(0.0, std::min(T.ra, T.rb) + E.rl), r1 = std::max(T.ra, T.rb) + E.rh;
  D3 w = sub3(O, T.o);
  if (std::fabs(T.v[d]) > 1 - 1e-9) {  // langs aksen: tennene ligger der skruelinjen har strålens vinkel
    double x = dot(w, T.u), y = dot(w, T.w), r = len2(x, y), sg = T.v[d], wa = dot(w, T.v);
    if (r < r0 || r > r1) return;
    double th = std::atan2(y, x) / (2 * PI_), off = (T.left ? -1 : 1) * E.dir * th;
    off = (off - std::floor(off)) * T.lead;
    TurnRegion::Iv iv{};
    for (int k = 0; off + k * T.lead <= E.len && k < 5000; k++) {
      double s = off + k * T.lead, rt = T.ra + (T.rb - T.ra) * (E.len > 0 ? s / E.len : 0);
      if (!lineCut(T.poly, 1, r - rt, iv)) continue;
      double q = r > 1e-9 ? 1 / r : 0, zc = T.za + E.dir * s - wa;
      auto N = [&](float nz, float nr) { D3 n; for (int c = 0; c < 3; c++) n[c] = -(nz * T.v[c] + nr * q * (x * T.u[c] + y * T.w[c])); return n; };
      Hit a{(zc + iv.a) * sg, N(iv.n0z, iv.n0r)}, b{(zc + iv.b) * sg, N(iv.n1z, iv.n1r)};
      if (sg < 0) std::swap(a, b);
      out(a, b, Plain{});
    }
    return;
  }
  // r^2 = A t^2 + 2 B t + C
  double wa = dot(w, T.v), va = T.v[d];
  D3 q0 = {w[0] - wa * T.v[0], w[1] - wa * T.v[1], w[2] - wa * T.v[2]}, q1 = {-va * T.v[0], -va * T.v[1], -va * T.v[2]};
  q1[d] += 1;
  double A = dot(q1, q1), B = dot(q0, q1), C = dot(q0, q0), o[4];
  if (!quad(A, B, C - r1 * r1, o)) return;
  double part[2][2] = {{std::max(t0, o[0]), std::min(t1, o[1])}, {1, 0}}, z[4];
  if (r0 > 0 && quad(A, B, C - r0 * r0, z) && z[1] > z[0]) { part[1][0] = std::max(part[0][0], z[1]); part[1][1] = part[0][1]; part[0][1] = std::min(part[0][1], z[0]); }
  (void)h;
  // steget langs strålen følger hvor fort radius, høyde og vinkel endrer seg
  const double dr = T.lead / 10;
  auto stepAt = [&](double t) {
    double r = std::sqrt(std::max(1e-6, A * t * t + 2 * B * t + C)), rp = std::fabs(A * t + B) / r;
    double s = r * (std::sqrt(rp * rp + 2 * dr / r) - rp);
    return std::max(0.01, std::min({s, 0.4 * r, dr / std::max(1e-6, std::fabs(va))}));
  };
  auto pt = [&](double t) { D3 p = O; p[d] += t; return p; };
  auto edge = [&](double x, double y, bool inX) {  // finn overgangen mellom x og y
    for (int i = 0; i < 14; i++) { double c = (x + y) / 2; if (E.at(pt(c)) == inX) x = c; else y = c; }
    Hit q; q.t = (x + y) / 2; E.at(pt(inX ? x : y), &q.n); return q;
  };
  for (auto& pr : part) for (auto& iv : m) {
    double s0 = std::max(pr[0], (double)iv[0] - 0.01), s1 = std::min(pr[1], (double)iv[1] + 0.01);
    if (!(s1 > s0)) continue;
    double prev = s0, t = s0;
    bool in = false, first = true;
    Hit a;
    for (;;) {
      bool c = E.at(pt(t));
      if (c && !in) { a = first ? Hit{t, {}} : edge(prev, t, false); if (first) E.at(pt(t), &a.n); in = true; }
      else if (!c && in) { out(a, edge(prev, t, true), Plain{}); in = false; }
      first = false;
      if (t >= s1) break;
      prev = t;
      t = std::min(s1, t + stepAt(t));
    }
    if (in) { Hit b; b.t = s1; E.at(pt(s1), &b.n); out(a, b, Plain{}); }
  }
}
void bounds(Prim& p, std::initializer_list<D3> pts, double R) {
  for (int k = 0; k < 3; k++) { p.lo[k] = 1e30f; p.hi[k] = -1e30f; }
  for (auto& q : pts) for (int k = 0; k < 3; k++) { p.lo[k] = std::min(p.lo[k], (float)(q[k] - R)); p.hi[k] = std::max(p.hi[k], (float)(q[k] + R)); }
}
// skive med radius r rundt aksen v når ut r * sqrt(1 - v_k^2) langs akse k
void boundsAxis(Prim& p, std::initializer_list<D3> pts, const D3& v, double a0, double a1, double R) {
  for (int k = 0; k < 3; k++) {
    double e = R * std::sqrt(std::max(0.0, 1 - v[k] * v[k])) + 1e-3, lo = INF, hi = -INF;
    for (auto& q : pts) for (double a : {a0, a1}) { double x = q[k] + a * v[k]; lo = std::min(lo, x - e); hi = std::max(hi, x + e); }
    p.lo[k] = (float)lo; p.hi[k] = (float)hi;
  }
}
}  // namespace

void RevTool::done() {
  rmax = ball ? R : 0; len = ball ? top : 0;
  for (auto& g : seg) { rmax = std::max({rmax, g.r0, g.r1}); len = std::max(len, g.a1); }
}
Prim Prim::stamp(std::shared_ptr<const RevTool> t, const D3& p, const D3& v) {
  Prim q; q.type = STAMP; q.p = q.q = p; q.v = v;
  double a0 = t->ball ? 0 : INF; for (auto& g : t->seg) a0 = std::min(a0, g.a0);
  boundsAxis(q, {p}, v, a0, t->len, t->rmax);
  if (t->ball) for (int k = 0; k < 3; k++) { double c = p[k] + v[k] * t->A; q.lo[k] = std::min(q.lo[k], (float)(c - t->R)); q.hi[k] = std::max(q.hi[k], (float)(c + t->R)); }
  q.tool = std::move(t);
  return q;
}
Prim Prim::prism(std::shared_ptr<const RevTool> t, const D3& a, const D3& b, const D3& v) {
  Prim q; q.type = PRISM; q.p = a; q.q = b; q.v = v;
  double a0 = INF, a1 = 0; for (auto& g : t->seg) { a0 = std::min(a0, g.a0); a1 = std::max(a1, g.a1); }
  boundsAxis(q, {a, b}, v, a0, a1, t->rmax);
  q.tool = std::move(t);
  return q;
}
Prim Prim::oblique(std::shared_ptr<const RevTool> t, const D3& a, const D3& b, const D3& v) { Prim q = prism(std::move(t), a, b, v); q.type = OBLIQUE; return q; }
Prim Prim::capsule(const D3& a, const D3& b, double R) { Prim q; q.type = CAPSULE; q.p = a; q.q = b; q.R = R; bounds(q, {a, b}, R); return q; }
void Prim::clip(const Solid& s) {
  if (!tool) return;
  const RevTool& T = *tool;
  // høyeste punkt av råemnet langs aksen, målt fra den laveste spissen
  double top0 = std::max(v[2] * s.zlo, v[2] * s.zhi) + s.rmax * std::hypot(v[0], v[1]) - std::min(dot(p, v), dot(q, v));
  lim = std::min(T.len, top0 + 1e-3); rm = 0;
  double a0 = T.ball ? 0 : INF;
  if (T.ball && lim > 0) rm = lim >= T.A ? T.R : std::sqrt(std::max(0.0, T.R * T.R - (T.A - lim) * (T.A - lim)));
  for (auto& g : T.seg) {
    a0 = std::min(a0, g.a0);
    if (g.a0 > lim) continue;
    rm = std::max(rm, g.a1 <= lim ? std::max(g.r0, g.r1) : std::max(g.r0, g.r0 + (g.r1 - g.r0) * (lim - g.a0) / (g.a1 - g.a0)));
  }
  if (lim <= a0) { lo[0] = 1; hi[0] = 0; return; }  // når ikke emnet
  boundsAxis(*this, {p, q}, v, a0, lim, rm);
}
Prim Prim::turned(std::shared_ptr<const TurnRegion> t) {
  Prim q; q.type = TURN;
  float R = (float)t->rh;
  q.lo[0] = q.lo[1] = -R; q.hi[0] = q.hi[1] = R; q.lo[2] = (float)t->zl; q.hi[2] = (float)t->zh;
  q.turn = std::move(t);
  return q;
}
Prim Prim::threaded(std::shared_ptr<const ThreadCut> t) {
  Prim q; q.type = THREAD;
  ThreadEval e(*t);
  double R = std::max({0.0, t->ra + e.rh, t->rb + e.rh}), a0 = std::min(t->za, t->zb) + e.zl, a1 = std::max(t->za, t->zb) + e.zh;
  boundsAxis(q, {t->o}, t->v, a0, a1, R);
  q.thread = std::move(t);
  return q;
}

/* ---------- Dreid område ---------- */
void TurnRegion::init(const Solid& s) {
  h = s.h; z0 = s.o[2]; rmax = s.rmax + 2 * s.h; dr = s.h / 4;
  byZ.assign(s.n[2], {}); byR.assign((size_t)std::ceil(rmax / dr) + 2, {});
}
namespace {
void mergeIv(std::vector<TurnRegion::Iv>& v, const TurnRegion::Iv& y) {
  auto x = y;
    size_t i = 0;
    while (i < v.size() && v[i].b < x.a) i++;
    size_t j = i;
    while (j < v.size() && v[j].a <= x.b) {
      if (v[j].a < x.a) { x.a = v[j].a; x.n0z = v[j].n0z; x.n0r = v[j].n0r; }
      if (v[j].b > x.b) { x.b = v[j].b; x.n1z = v[j].n1z; x.n1r = v[j].n1r; }
      j++;
    }
    if (j == i) v.insert(v.begin() + (long)i, x);
    else { v[i] = x; v.erase(v.begin() + (long)i + 1, v.begin() + (long)j); }
}
// kall f(a, b) for delene av [a, b] som ikke er tatt i v
template <class F> void uncovered(const std::vector<TurnRegion::Iv>& v, double a, double b, F&& f) {
  for (auto& x : v) {
    if (x.b <= a) continue;
    if (x.a >= b) break;
    if (x.a > a) f(a, (double)x.a);
    a = x.b;
    if (a >= b) return;
  }
  if (b > a) f(a, b);
}
}  // namespace
void TurnRegion::load(const Solid& s) {
  od = s.h / 2; nr = (int)std::ceil((s.rmax + s.h) / od) + 1;
  const int nz = s.n[2];
  occ.assign((size_t)nz * nr, 0);
  std::vector<int> cnt(nr, 0);
  struct Sum { std::vector<float> occ; std::vector<int> cnt; };  // hele tall, så rekkefølgen trådene legges sammen i, betyr ingenting
  std::vector<Sum> sum(simThreads());
  parallel((s.n[1] + 15) / 16, [&](int ch, int id) {
    Sum& q = sum[id];
    if (q.occ.empty()) { q.occ.assign(occ.size(), 0); q.cnt.assign(nr, 0); }
    for (int y = ch * 16; y < std::min(s.n[1], ch * 16 + 16); y++) for (int x = 0; x < s.n[0]; x++) {
      int k = (int)(len2(s.o[0] + x * s.h, s.o[1] + y * s.h) / od);
      if (k >= nr) continue;
      q.cnt[k]++;
      const Solid::End* e = nullptr;
      const auto* r = s.ray(2, y, x, &e);
      for (int i = 0; i < r->n; i++) {  // endringer langs z, summeres etterpå
        int z0 = std::max(0, (int)std::ceil((e[2 * i].p - s.o[2]) / s.h)), z1 = std::min(nz, (int)std::floor((e[2 * i + 1].p - s.o[2]) / s.h) + 1);
        if (z1 <= z0) continue;
        q.occ[(size_t)z0 * nr + k] += 1;
        if (z1 < nz) q.occ[(size_t)z1 * nr + k] -= 1;
      }
    }
  });
  for (auto& q : sum) { for (size_t i = 0; i < q.occ.size(); i++) occ[i] += q.occ[i]; for (size_t i = 0; i < q.cnt.size(); i++) cnt[i] += q.cnt[i]; }
  for (int z = 1; z < nz; z++) for (int k = 0; k < nr; k++) occ[(size_t)z * nr + k] += occ[(size_t)(z - 1) * nr + k];
  for (int z = 0; z < nz; z++) {
    float* q = &occ[(size_t)z * nr];
    for (int k = 0; k < nr; k++) if (cnt[k]) q[k] /= (float)cnt[k];
    for (int k = nr - 2; k >= 0; k--) if (!cnt[k]) q[k] = q[k + 1];
  }
}
bool TurnRegion::touch(const std::vector<std::array<double, 2>>& H, double depth, double area) const {
  if (occ.empty() || H.size() < 3) return false;
  double l0 = INF, h0 = -INF, sum = 0, deep = 0;
  for (auto& p : H) { l0 = std::min(l0, p[0]); h0 = std::max(h0, p[0]); }
  Iv iv{};
  int k0 = std::max(0, (int)std::ceil((l0 - z0) / h)), k1 = std::min((int)byZ.size() - 1, (int)std::floor((h0 - z0) / h));
  for (int k = k0; k <= k1; k++) {
    if (!lineCut(H, 0, z0 + k * h, iv) || iv.b <= 0) continue;
    const float* q = &occ[(size_t)k * nr];
    double d = 0;
    uncovered(byZ[k], std::max(0.f, iv.a), iv.b, [&](double a, double b) {
      for (int i = (int)(a / od); i < nr && i * od < b; i++) if (q[i] > 0.02f) d += std::min(b, (i + 1) * od) - std::max(a, i * od);
    });
    deep = std::max(deep, d); sum += d * h;
    if (deep > depth && sum > area) return true;
  }
  return false;
}
double TurnRegion::add(const std::vector<std::array<double, 2>>& H) {
  if (H.size() < 3) return 0;
  double l0 = INF, h0 = -INF, l1 = INF, h1 = -INF, vol = 0;
  for (auto& p : H) { l0 = std::min(l0, p[0]); h0 = std::max(h0, p[0]); l1 = std::min(l1, p[1]); h1 = std::max(h1, p[1]); }
  if (l1 >= rmax || h1 <= 0) return 0;
  zl = std::min(zl, l0); zh = std::max(zh, h0); rl = std::min(rl, std::max(0.0, l1)); rh = std::max(rh, std::min(h1, rmax));
  Iv iv{};
  int k0 = std::max(0, (int)std::ceil((l0 - z0) / h)), k1 = std::min((int)byZ.size() - 1, (int)std::floor((h0 - z0) / h));
  for (int k = k0; k <= k1; k++) if (lineCut(H, 0, z0 + k * h, iv) && iv.b > 0) {
    if (iv.a < 0) iv.a = 0;
    if (!occ.empty()) {
      const float* q = &occ[(size_t)k * nr];
      uncovered(byZ[k], iv.a, iv.b, [&](double a, double b) {
        for (int i = (int)(a / od); i < nr && i * od < b; i++) { double x = std::max(a, i * od), y = std::min(b, (i + 1) * od); if (y > x) vol += q[i] * PI_ * (y * y - x * x) * h; }
      });
    }
    mergeIv(byZ[k], iv);
  }
  k0 = std::max(0, (int)std::ceil(l1 / dr)); k1 = std::min((int)byR.size() - 1, (int)std::floor(h1 / dr));
  for (int k = k0; k <= k1; k++) if (lineCut(H, 1, k * dr, iv)) mergeIv(byR[k], iv);
  parts.push_back({(float)l1, (float)h1, H});
  return vol;
}
void TurnRegion::exactR(double r, std::vector<Iv>& out) const {
  out.clear();
  Iv iv{};
  for (auto& q : parts) if (q.r0 <= r && q.r1 >= r && lineCut(q.p, 1, r, iv)) mergeIv(out, iv);
}

/* ---------- Utføring ---------- */
static bool strip0(Prim::Type t) { return t == Prim::STAMP || t == Prim::PRISM || t == Prim::OBLIQUE || t == Prim::CAPSULE; }
void applyPrims(Solid& S, const std::vector<Prim>& prims, ApplyStat* st, const std::atomic<bool>* cancel) {
  if (!S.ok || prims.empty()) return;
  struct Loc { std::vector<std::array<float, 2>> ext; std::vector<double> vol, m0, m1, m2; std::vector<int> hit; std::vector<float> reach; std::vector<TurnRegion::Iv> tmp; std::vector<std::array<float, 2>> mat; };
  std::vector<Loc> loc(simThreads());
  if (st) for (auto& l : loc) l.ext.assign(prims.size(), {1e30f, -1e30f});
  if (st) { st->cut.assign(st->vol.size(), 0); st->m0.assign(st->vol.size(), 0); st->m1 = st->m2 = st->m0; }
  if (st) for (auto& l : loc) { l.m0 = l.m1 = l.m2 = st->m0; l.vol.assign(st->vol.size(), 0); l.hit.assign(st->hit.size(), 0); l.reach.assign(st->hit.size(), -1e30f); }
  if (st) st->reach.assign(st->hit.size(), -1e30f);
  const double h = S.h;
  for (auto& p : prims) {
    if (p.test || S.dirtyAll) continue;
    std::array<int, 6> d;
    bool ok = p.lo[0] <= p.hi[0];
    for (int k = 0; k < 3; k++) { d[2 * k] = std::max(0, (int)std::floor((p.lo[k] - S.o[k]) / h)); d[2 * k + 1] = std::min(S.n[k] - 1, (int)std::ceil((p.hi[k] - S.o[k]) / h)); ok = ok && d[2 * k] <= d[2 * k + 1]; }
    if (!ok) continue;
    if (S.dirty.size() >= 300) {  // slå sammen to og to. Former etter hverandre ligger tett, så områdene blir lite større
      for (size_t i = 0; i < 150; i++) for (int k = 0; k < 6; k++) { const int a = S.dirty[2 * i][k], b = S.dirty[2 * i + 1][k]; S.dirty[i][k] = k % 2 ? std::max(a, b) : std::min(a, b); }
      S.dirty.resize(150);
    }
    S.dirty.push_back(d);
  }
  std::vector<std::unique_ptr<ThreadEval>> te(prims.size());
  for (size_t i = 0; i < prims.size(); i++) if (prims[i].type == Prim::THREAD) te[i] = std::make_unique<ThreadEval>(*prims[i].thread);
  // formene som treffer hver flis, og omtrent hvor mye arbeid det er. De største tas først, så kjernene blir ferdige samtidig
  std::vector<std::vector<uint32_t>> in(S.tiles.size());
  std::vector<double> load(S.tiles.size(), 0);
  for (size_t pi = 0; pi < prims.size(); pi++) {
    const Prim& P = prims[pi];
    if (P.lo[0] > P.hi[0]) continue;
    for (int d = 0; d < 3; d++) {
      const int ka = d == 2 ? 1 : 2, kb = d == 0 ? 1 : 0;
      const double x0 = std::max(0.0, std::ceil((P.lo[ka] - S.o[ka]) / h)), x1 = std::min(S.n[ka] - 1.0, std::floor((P.hi[ka] - S.o[ka]) / h));
      const double y0 = std::max(0.0, std::ceil((P.lo[kb] - S.o[kb]) / h)), y1 = std::min(S.n[kb] - 1.0, std::floor((P.hi[kb] - S.o[kb]) / h));
      if (x0 > x1 || y0 > y1) continue;
      for (int ti = S.tileOf[d][(int)x0], t1 = S.tileOf[d][(int)x1]; ti <= t1; ti++) {
        const auto& t = *S.tiles[ti];
        in[ti].push_back((uint32_t)pi);
        load[ti] += (y1 - y0 + 1) * (std::min(x1, t.a1 - 1.0) - std::max(x0, (double)t.a0) + 1) * (P.type == Prim::THREAD ? 40 : 1);
      }
    }
  }
  std::vector<int> ord;
  for (size_t i = 0; i < in.size(); i++) if (!in[i].empty()) ord.push_back((int)i);
  std::sort(ord.begin(), ord.end(), [&](int a, int b) { return load[a] != load[b] ? load[a] > load[b] : a < b; });
  double work = 0;
  for (double x : load) work += x;
  parallel((int)ord.size(), [&](int oi, int id) {
    const int ti = ord[oi];
    Solid::Tile* tp = S.tiles[ti].get();
    bool mine = false;
    const int d = tp->dir, ka = d == 2 ? 1 : 2, kb = d == 0 ? 1 : 0;
    Loc& lc = loc[id];
    int seen = 0;
    for (uint32_t pi : in[ti]) {
      if (cancel && (seen++ & 255) == 0 && *cancel) return;
      const Prim& P = prims[pi];
      int a0 = std::max(tp->a0, (int)std::ceil((P.lo[ka] - S.o[ka]) / h)), a1 = std::min(tp->a1 - 1, (int)std::floor((P.hi[ka] - S.o[ka]) / h));
      int b0 = std::max(0, (int)std::ceil((P.lo[kb] - S.o[kb]) / h)), b1 = std::min(tp->nb - 1, (int)std::floor((P.hi[kb] - S.o[kb]) / h));
      if (a0 > a1 || b0 > b1) continue;
      if (!P.test && !mine) { tp = &own(S.tiles[ti]); mine = true; }
      Solid::Tile& t = *tp;
      double rem = 0, mo0 = 0, mo1 = 0, mo2 = 0;
      const bool mom = st && !P.test && strip0(P.type);
      const D3 mv = P.dir; const bool ml = mom && P.s1 > P.s0;  // delen av bevegelsen som skar
      float e0 = 1e30f, e1 = -1e30f;
      int hits = 0;
      float reach = -1e30f;
      const int sd = P.test ? std::max(1, P.stride) : 1;
      if (sd > 1) { a0 = (a0 + sd - 1) / sd * sd; b0 = (b0 + sd - 1) / sd * sd; }
      // stripen verktøyet dekker sett langs strålen: |(O - P) . n| <= R, n på tvers av aksen
      double sc = 0, sa = 0, sb = 0, slo = 0, shi = 0;
      const bool strip = P.type == Prim::STAMP || P.type == Prim::PRISM || P.type == Prim::OBLIQUE || P.type == Prim::CAPSULE;
      if (strip) {
        D3 ax = P.v;
        double Rm = P.tool ? (P.lim < 1e29 ? P.rm : P.tool->rmax) : P.R;
        if (P.type == Prim::CAPSULE) ax = sub3(P.q, P.p);
        D3 e{}; e[d] = 1;
        D3 nn = cross3(ax, e);
        double l = std::sqrt(dot(nn, nn)), la = std::sqrt(dot(ax, ax));
        if (l > 0.02 * la && l > 1e-12) {
          for (double& x : nn) x /= l;
          double dq = dot(sub3(P.q, P.p), nn);
          slo = std::min(0.0, dq) - Rm - 1e-4; shi = std::max(0.0, dq) + Rm + 1e-4;
          sa = nn[ka]; sb = nn[kb]; sc = -dot(P.p, nn);
        }
      }
      const int b00 = b0, b11 = b1;
      for (int a = a0; a <= a1; a += sd) {
      if (sa != 0 || sb != 0) {
        double c = sc + sa * (S.o[ka] + a * h);
        if (std::fabs(sb) < 1e-9) { if (c < slo || c > shi) continue; b0 = b00; b1 = b11; }
        else {
          double x = (slo - c) / sb, y = (shi - c) / sb;
          if (x > y) std::swap(x, y);
          b0 = (int)std::max((double)b00, std::ceil(std::max(-1e6, (x - S.o[kb]) / h))); b1 = (int)std::min((double)b11, std::floor(std::min(1e6, (y - S.o[kb]) / h)));
          if (sd > 1) b0 = (b0 + sd - 1) / sd * sd;
        }
      }
      for (int b = b0; b <= b1; b += sd) {
        Solid::Ray& r = t.ray[(size_t)(a - t.a0) * t.nb + b];
        if (!r.n) continue;
        {  // er det materiale på strålen der formen kan være?
          const Solid::End* e = t.pool.data() + r.off;
          bool any = false;
          for (int k = 0; k < r.n && e[2 * k].p < P.hi[d]; k++) if (e[2 * k + 1].p > P.lo[d]) { any = true; break; }
          if (!any) continue;
        }
        D3 O{}; O[ka] = S.o[ka] + a * h; O[kb] = S.o[kb] + b * h; O[d] = 0;
        auto act = [&](const auto& x, const auto& y, const auto& N) {
          if (P.test) {
            float e0, e1;
            if (overlap(t, r, (float)x.t, (float)y.t, e0, e1) < 0.05f) return;
            hits++;
            double w = dot(sub3(O, P.p), P.v);  // høyden over spissen
            reach = std::max({reach, (float)(w + e0 * P.v[d]), (float)(w + e1 * P.v[d])});
            return;
          }
          float m0 = 0, m1 = 0;  // materialet på strålen før det fjernes
          const bool mm = mom && std::fabs(P.v[d]) < 0.75 && overlap(t, r, (float)x.t, (float)y.t, m0, m1) > 0;
          const double c = cutRay(t, r, (float)x.t, (float)y.t, [&] { const D3 n = N(x); return enc(-n[0], -n[1], -n[2], P.tag); }, [&] { const D3 n = N(y); return enc(-n[0], -n[1], -n[2], P.tag); });
          rem += c;
          if (mm && c > 0) {  // stråler på tvers av aksen viser hvor høyt på verktøyet det skjæres
            const double lo = m0, hi = m1, w = dot(O, P.v) + (lo + hi) / 2 * P.v[d], sp = c * P.v[d];
            if (ml) { const double g = dot(O, mv) - dot(P.p, mv), x0 = g + lo * mv[d], x1 = g + hi * mv[d]; e0 = std::min(e0, (float)std::min(x0, x1)); e1 = std::max(e1, (float)std::max(x0, x1)); }
            mo0 += c; mo1 += c * w; mo2 += c * (w * w + sp * sp / 12);
          }
        };
        switch (P.type) {
          case Prim::STAMP: rayStamp(*P.tool, P.p, P.v, O, d, P.lim, act); break;
          case Prim::PRISM: rayPrism(P, O, d, act); break;
          case Prim::CAPSULE: rayCapsule(P, O, d, act); break;
          case Prim::OBLIQUE: rayOblique(P, O, d, act); break;
          case Prim::THREAD: {
            lc.mat.clear();
            const Solid::End* e = t.pool.data() + r.off;
            for (int k = 0; k < r.n; k++) lc.mat.push_back({e[2 * k].p, e[2 * k + 1].p});
            rayThread(*te[pi], h, P.lo[d] - h, P.hi[d] + h, O, d, lc.mat, act);
            break;
          }
          case Prim::TURN: {
            const TurnRegion& R = *P.turn;
            if (d < 2) {
              double s = O[kb], as = std::fabs(s);
              for (auto& iv : R.byZ[a]) {
                if (iv.b <= as) continue;
                double x1 = std::sqrt((double)iv.b * iv.b - s * s), x0 = iv.a > as ? std::sqrt((double)iv.a * iv.a - s * s) : 0;
                auto N = [&](double x, float nz, float nr, double rr) { double q = rr > 1e-9 ? nr / rr : 0; return d == 0 ? enc(q * x, q * s, nz, P.tag) : enc(q * s, q * x, nz, P.tag); };
                if (x0 > 0) {
                  rem += cutRay(t, r, (float)-x1, (float)-x0, [&] { return N(-x1, iv.n1z, iv.n1r, iv.b); }, [&] { return N(-x0, iv.n0z, iv.n0r, iv.a); });
                  rem += cutRay(t, r, (float)x0, (float)x1, [&] { return N(x0, iv.n0z, iv.n0r, iv.a); }, [&] { return N(x1, iv.n1z, iv.n1r, iv.b); });
                } else rem += cutRay(t, r, (float)-x1, (float)x1, [&] { return N(-x1, iv.n1z, iv.n1r, iv.b); }, [&] { return N(x1, iv.n1z, iv.n1r, iv.b); });
              }
            } else {
              double q = len2(O[0], O[1]), f = q / R.dr;
              size_t k = (size_t)f;
              if (k + 1 >= R.byR.size()) break;
              f -= (double)k;
              const auto &A = R.byR[k], &B = R.byR[k + 1];
              auto N = [&](float nz, float nr) { double c = q > 1e-9 ? nr / q : 0; return enc(c * O[0], c * O[1], nz, P.tag); };
              // like mange intervaller i naboradene: interpoler, ellers regn ut nøyaktig
              bool same = A.size() == B.size();
              for (size_t i = 0; same && i < A.size(); i++) same = std::fabs(A[i].a - B[i].a) < 8 * R.dr && std::fabs(A[i].b - B[i].b) < 8 * R.dr;
              if (same) for (size_t i = 0; i < A.size(); i++) rem += cutRay(t, r, (float)(A[i].a + (B[i].a - A[i].a) * f), (float)(A[i].b + (B[i].b - A[i].b) * f), [&] { return N(A[i].n0z, A[i].n0r); }, [&] { return N(A[i].n1z, A[i].n1r); });
              else { R.exactR(q, lc.tmp); for (auto& iv : lc.tmp) rem += cutRay(t, r, iv.a, iv.b, [&] { return N(iv.n0z, iv.n0r); }, [&] { return N(iv.n1z, iv.n1r); }); }
            }
            break;
          }
        }
      }
      }
      if (st) {
        size_t k = (size_t)(P.step - st->step0);
        if (P.test) { if (hits && (size_t)P.slot < lc.hit.size()) { lc.hit[P.slot] += hits; lc.reach[P.slot] = std::max(lc.reach[P.slot], reach); } }
        else if (k < lc.vol.size()) { if (e1 >= e0) lc.ext[pi] = {std::min(lc.ext[pi][0], e0), std::max(lc.ext[pi][1], e1)}; lc.vol[k] += rem; lc.m0[k] += mo0; lc.m1[k] += mo1; lc.m2[k] += mo2; }
      }
    }
    // rydd lageret når mye plass er forlatt
    if (!mine) return;
    Solid::Tile& t = *tp;
    if (t.pool.size() > 4096) {
      size_t use = 0;
      for (auto& r : t.ray) use += r.cap;
      if (t.pool.size() > use * 2 * 2) {
        std::vector<Solid::End> np; np.reserve(use * 2);
        for (auto& r : t.ray) { uint32_t off = (uint32_t)np.size(); np.insert(np.end(), t.pool.begin() + r.off, t.pool.begin() + r.off + (size_t)r.cap * 2); r.off = off; }
        t.pool.swap(np);
      }
    }
  }, work < 3000 ? 1 : simThreads());  // å starte tråder tar lengre tid enn så lite arbeid
  if (st) {
    // Hver form skar på en del av veien. Avtrykket i enden av en bit tar det som ligger foran verktøyet,
    // så delene legges sammen uten å telle noe to ganger.
    std::vector<std::array<double, 2>> iv;
    size_t cur = (size_t)-1;
    auto done = [&] {
      std::sort(iv.begin(), iv.end());
      double e = -1;
      for (auto& x : iv) { const double a = std::max(x[0], e); if (x[1] > a) { st->cut[cur] += x[1] - a; e = x[1]; } }
      iv.clear();
    };
    for (size_t pi = 0; pi < prims.size(); pi++) {
      const Prim& P = prims[pi];
      const size_t k = (size_t)(P.step - st->step0);
      if (P.test || k >= st->cut.size() || !(P.s1 > P.s0)) continue;
      float a = 1e30f, b = -1e30f;
      for (auto& l : loc) { a = std::min(a, l.ext[pi][0]); b = std::max(b, l.ext[pi][1]); }
      if (!(b > a)) continue;
      if (k != cur) { if (cur != (size_t)-1) done(); cur = k; }
      const double L = P.s1 - P.s0, c = std::min(L, (double)(b - a)), f = P.type == Prim::STAMP ? L - c : std::max(0.0, std::min(L - c, (double)a));
      iv.push_back({P.s0 + f, P.s0 + f + c});
    }
    if (cur != (size_t)-1) done();
  }
  if (st) for (auto& l : loc) {
    for (size_t i = 0; i < l.vol.size(); i++) { st->vol[i] += l.vol[i] * h * h / 3; st->m0[i] += l.m0[i]; st->m1[i] += l.m1[i]; st->m2[i] += l.m2[i]; }
    for (size_t i = 0; i < l.hit.size(); i++) { st->hit[i] += l.hit[i]; st->reach[i] = std::max(st->reach[i], l.reach[i]); }
  }
}

/* ---------- Løse biter ---------- */
int dropLoose(Solid& S, double maxShare, bool keep, bool bar) {
  if (!S.ok || S.cropped) return 0;  // i et utsnitt vet vi ikke hva som henger sammen utenfor
  const int nx = S.n[0], ny = S.n[1];
  auto R = [&](int x, int y, const Solid::End** e) { return S.ray(2, y, x, e); };
  // alle intervallene med materiale på Z-strålene får et nummer, flis for flis. Flisene med Z-stråler ligger etter hverandre
  const int t0 = S.tileOf[2].front(), nt = S.tileOf[2].back() - t0 + 1;
  std::vector<uint32_t> first((size_t)nt + 1, 0), base((size_t)nx * ny);  // første nummer i flisen og på strålen
  parallel(nt, [&](int k, int) { uint32_t c = 0; for (auto& r : S.tiles[t0 + k]->ray) c += r.n; first[k + 1] = c; });
  for (int k = 0; k < nt; k++) first[k + 1] += first[k];
  std::vector<int> par(first[nt]);
  if (par.empty()) return 0;
  parallel(nt, [&](int k, int) {
    const Solid::Tile& t = *S.tiles[t0 + k];
    uint32_t c = first[k];
    size_t i = (size_t)t.a0 * nx;
    for (auto& r : t.ray) { base[i++] = c; c += r.n; }
    std::iota(par.begin() + first[k], par.begin() + first[k + 1], (int)first[k]);
  });
  auto find = [&](int x) { while (par[x] != x) { par[x] = par[par[x]]; x = par[x]; } return x; };
  auto link = [&](size_t i, const Solid::Ray* a, const Solid::End* ea, size_t j, const Solid::Ray* b, const Solid::End* eb) {
    for (int k = 0, l = 0; k < a->n && l < b->n;) {
      if (std::min(ea[2 * k + 1].p, eb[2 * l + 1].p) > std::max(ea[2 * k].p, eb[2 * l].p)) { int u = find((int)base[i] + k), v = find((int)base[j] + l); if (u != v) par[std::max(u, v)] = std::min(u, v); }
      if (ea[2 * k + 1].p < eb[2 * l + 1].p) k++; else l++;
    }
  };
  // innen hver flis (flisene har hver sine numre), og så skjøtene mellom dem
  parallel(nt, [&](int k, int) {
    const Solid::Tile& t = *S.tiles[t0 + k];
    const Solid::End* P = t.pool.data();
    for (int y = t.a0; y < t.a1; y++) for (int x = 0; x < nx; x++) {
      const size_t i = (size_t)y * nx + x;
      const Solid::Ray* a = &t.ray[(size_t)(y - t.a0) * nx + x];
      if (!a->n) continue;
      if (x + 1 < nx && a[1].n) link(i, a, P + a->off, i + 1, a + 1, P + a[1].off);
      // på skrå også: i et tynt rør ligger strålene ellers bare hjørne mot hjørne, og veggen blir til mange løse biter
      if (y + 1 < t.a1) for (int q = x ? -1 : 0; q <= 1 && x + q < nx; q++) if (a[nx + q].n) link(i, a, P + a->off, i + nx + q, a + nx + q, P + a[nx + q].off);
    }
  });
  for (int k = 1; k < nt; k++) {
    const int y = S.tiles[t0 + k]->a0 - 1;
    for (int x = 0; x < nx; x++) {
      const Solid::End *ea = nullptr, *eb = nullptr;
      const auto* a = R(x, y, &ea);
      if (a->n) for (int q = std::max(0, x - 1); q <= std::min(nx - 1, x + 1); q++) { const auto* b = R(q, y + 1, &eb); link((size_t)y * nx + x, a, ea, (size_t)(y + 1) * nx + q, b, eb); }
    }
  }
  // roten har alltid det laveste nummeret, så én runde forover gir roten til alle
  bool one = true;
  for (size_t i = 0; i < par.size(); i++) { par[i] = par[par[i]]; one = one && par[i] == 0; }
  if (one) return 0;  // alt henger sammen
  std::vector<double> v(par.size(), 0);
  double tot = 0;
  for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) {
    const Solid::End* e = nullptr;
    const size_t i = (size_t)y * nx + x;
    const auto* a = R(x, y, &e);
    for (int k = 0; k < a->n; k++) { const double l = e[2 * k + 1].p - e[2 * k].p; v[par[base[i] + k]] += l; tot += l; }
  }
  int best = (int)(std::max_element(v.begin(), v.end()) - v.begin()), dropped = 0;
  // Delen som er stukket av fra en lengre stang, er ikke en løs bit selv om den er liten: den ligger helt foran resten,
  // er minst halvparten så stor på tvers (en avkappet senterknast er mindre) og tykkere enn noen få ruter
  struct Ext { float z0 = 1e30f, z1 = -1e30f; int x0 = 1 << 30, x1 = 0, y0 = 1 << 30, y1 = 0; };
  auto ext = [&](int f) {
    Ext q;
    for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) {
      const Solid::End* e = nullptr;
      const auto* a = R(x, y, &e);
      for (int k = 0; k < a->n; k++) if (par[base[(size_t)y * nx + x] + k] == f) { q.z0 = std::min(q.z0, e[2 * k].p); q.z1 = std::max(q.z1, e[2 * k + 1].p); q.x0 = std::min(q.x0, x); q.x1 = std::max(q.x1, x); q.y0 = std::min(q.y0, y); q.y1 = std::max(q.y1, y); }
    }
    return q;
  };
  int off = -1;
  const Ext b = keep ? ext(best) : Ext{};
  if (keep) for (size_t i = 0; i < par.size(); i++) if (par[i] == (int)i && (int)i != best && v[i] > 0.002 * tot && v[i] < maxShare * tot && (off < 0 || v[i] > v[off])) {
    const Ext a = ext((int)i);
    if (a.z0 >= b.z1 && a.z1 - a.z0 > 4 * S.h && 2 * std::max(a.x1 - a.x0, a.y1 - a.y0) >= std::max(b.x1 - b.x0, b.y1 - b.y0)) off = (int)i;
  }
  std::vector<uint8_t> gone(par.size(), 0);
  if (bar) {  // delen er den fremste store biten, og stangen er det som ligger helt bak den
    std::vector<std::pair<int, Ext>> big;
    for (size_t i = 0; i < par.size(); i++) if (par[i] == (int)i && v[i] > 0.002 * tot) { const Ext q = ext((int)i); if (q.z1 - q.z0 > 4 * S.h) big.push_back({(int)i, q}); }
    auto wide = [](const Ext& q) { return std::max(q.x1 - q.x0, q.y1 - q.y0); };
    int w = 0;
    for (auto& q : big) w = std::max(w, wide(q.second));
    const std::pair<int, Ext>* part = nullptr;
    for (auto& q : big) if (2 * wide(q.second) >= w && (!part || q.second.z1 > part->second.z1)) part = &q;
    if (part) for (auto& q : big) if (q.second.z1 <= part->second.z0) { gone[(size_t)q.first] = 1; dropped++; off = part->first; }
  }
  // gone står på roten for stangen. Den er alltid foran de andre numrene i samme bit
  for (size_t i = 0; i < par.size(); i++) { int f = par[i]; if (gone[(size_t)f]) gone[i] = 1; else if (f != best && f != off && v[f] < maxShare * tot) { gone[i] = 1; dropped++; } }
  if (!dropped) return 0;
  S.dirtyAll = true; S.dirty.clear();
  // strålene i X og Y: samme bit som Z-strålen gjennom et punkt inne i intervallet
  parallel((int)S.tiles.size(), [&](int ti, int) {
    if (S.tiles[ti]->dir == 2) return;
    auto& t = own(S.tiles[ti]);
    for (int a = t.a0; a < t.a1; a++) for (int b = 0; b < t.nb; b++) {
      auto& r = t.ray[(size_t)(a - t.a0) * t.nb + b];
      Solid::End* m = t.pool.data() + r.off;
      double z = S.o[2] + a * S.h, o0 = S.o[t.dir];
      int w = 0;
      for (int k = 0; k < r.n; k++) {
        int i0 = std::max(0, (int)std::ceil((m[2 * k].p - o0) / S.h)), i1 = std::min(S.n[t.dir] - 1, (int)std::floor((m[2 * k + 1].p - o0) / S.h));
        int state = -1;  // ukjent
        for (int i = i0; i <= i1 && state < 0; i++) {
          int x = t.dir == 0 ? i : b, y = t.dir == 0 ? b : i;
          const Solid::End* ze = nullptr;
          const auto* zr = R(x, y, &ze);
          for (int l = 0; l < zr->n; l++) if (z >= ze[2 * l].p && z <= ze[2 * l + 1].p) { state = gone[base[(size_t)y * nx + x] + l]; break; }
        }
        if (state == 1) continue;
        if (w != k) { m[2 * w] = m[2 * k]; m[2 * w + 1] = m[2 * k + 1]; }
        w++;
      }
      r.n = (uint16_t)w;
    }
  });
  for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) {
    auto& t = own(S.tiles[S.tileOf[2][y]]);
    auto& r = t.ray[(size_t)(y - t.a0) * t.nb + x];
    Solid::End* m = t.pool.data() + r.off;
    size_t i = (size_t)y * nx + x;
    int w = 0;
    for (int k = 0; k < r.n; k++) { if (gone[base[i] + k]) continue; if (w != k) { m[2 * w] = m[2 * k]; m[2 * w + 1] = m[2 * k + 1]; } w++; }
    r.n = (uint16_t)w;
  }
  return dropped;
}

/* ---------- Overflate: dual contouring ---------- */
namespace {
struct Edge { float t; uint32_t nt; };
struct Qef { float A[6] = {}, b[3] = {}, m[3] = {}; int n = 0; };
struct Nrm { float v[3][3] = {}; int n = 0; };  // opptil tre ulike flater møtes i ruten
// kanten mellom punkt i og i + 1 langs retning d; up: materiale på den lave siden
Edge crossing(const Solid& S, int d, int x, int y, int z, bool up) {
  int i = d == 0 ? x : d == 1 ? y : z, a = d == 2 ? y : z, b = d == 0 ? y : x;
  const Solid::End* e = nullptr;
  const auto* r = S.ray(d, a, b, &e);
  const double h = S.h;
  double g = S.o[d] + i * h, best = 4 * h;
  Edge q{0.5f, 0};
  bool f = false;
  for (int k = 0; k < r->n; k++) {
    const auto& c = e[2 * k + (up ? 1 : 0)];
    double dd = std::fabs(c.p - (g + h / 2));
    if (dd < best) { best = dd; q.t = (float)std::max(0.0, std::min(1.0, (c.p - g) / h)); q.nt = c.nt; f = true; }
    if (c.p > g + 5 * h) break;
  }
  if (!f) q.nt = enc(d == 0 ? (up ? 1 : -1) : 0, d == 1 ? (up ? 1 : -1) : 0, d == 2 ? (up ? 1 : -1) : 0, 0);
  return q;
}
}  // namespace
struct SolidMesher::Scratch {
  static constexpr int M = BS + 2;            // rutene i blokken og én rad før
  std::vector<int> cell = std::vector<int>((size_t)M * M * M, -1);
  std::vector<int> used;
  std::vector<Qef> q;
  std::vector<Nrm> nr;
  std::vector<std::array<float, 3>> p;
  struct Cut { int x, y, z, v[4]; float n[3]; int8_t tag; };  // kant som flaten krysser, med de fire rutene rundt
  std::vector<Cut> cut[3];
};
void SolidMesher::setBits(const Solid& S, int x0, int x1, int y0, int y1) {
  const int ny = n[1], nz = n[2];
  if (x1 < x0 || y1 < y0) return;
  const size_t st = (size_t)ny * W;
  parallel((y1 - y0) / 16 + 1, [&](int ch, int) {
    std::vector<uint64_t> col((size_t)nz + 1);
    for (int y = y0 + ch * 16; y <= std::min(y1, y0 + ch * 16 + 15); y++) for (int w = x0 >> 6; w <= x1 >> 6; w++) {
      // 64 kolonner om gangen: et bit snus der materialet begynner og slutter, og summeres oppover langs Z
      const int xa = std::max(x0, w * 64), xb = std::min(x1, w * 64 + 63);
      uint64_t mask = 0;
      std::fill(col.begin(), col.end(), 0);
      for (int x = xa; x <= xb; x++) {
        const uint64_t m = 1ull << (x & 63);
        mask |= m;
        const Solid::End* e = nullptr;
        const auto* r = S.ray(2, y, x, &e);
        for (int k = 0; k < r->n; k++) {
          const int z0 = std::max(0, (int)std::ceil((e[2 * k].p - S.o[2]) / S.h)), z1 = std::min(nz - 1, (int)std::floor((e[2 * k + 1].p - S.o[2]) / S.h));
          if (z0 <= z1) { col[z0] ^= m; col[z1 + 1] ^= m; }
        }
      }
      uint64_t v = 0;
      uint64_t* q = &bits[(size_t)y * W + w];
      for (int z = 0; z < nz; z++) { v ^= col[z]; q[z * st] = (q[z * st] & ~mask) | v; }
    }
  });
}
void SolidMesher::block(const Solid& S, int bi, Scratch& c) {
  constexpr int M = Scratch::M;
  SolidMesh& o = blocks[bi];
  o.pos.clear(); o.nrm.clear(); o.idx.clear();
  const int lo[3] = {bi % nb[0] * BS, bi / nb[0] % nb[1] * BS, bi / (nb[0] * nb[1]) * BS};
  const double h = S.h;
  auto word = [&](int x, int y, int z) -> uint64_t {  // 64 punkter fra og med x (kan være -1)
    if (y < 0 || z < 0 || y >= n[1] || z >= n[2]) return 0;
    const uint64_t* r = &bits[((size_t)z * n[1] + y) * W];
    if (x < 0) return r[0] << -x;
    int w = x >> 6, s = x & 63;
    if (w >= W) return 0;
    uint64_t v = r[w] >> s;
    if (s && w + 1 < W) v |= r[w + 1] << (64 - s);
    return v;
  };
  // alle kanter i retning d med startpunkt i [lo + a, hi + b)
  auto edges = [&](int d, int a, int b, auto&& f) {
    const uint64_t mask = (1ull << (BS + b - a)) - 1;
    for (int z = lo[2] + a; z < lo[2] + BS + b; z++) for (int y = lo[1] + a; y < lo[1] + BS + b; y++) {
      uint64_t u = word(lo[0] + a, y, z), v = d == 0 ? word(lo[0] + a + 1, y, z) : d == 1 ? word(lo[0] + a, y + 1, z) : word(lo[0] + a, y, z + 1);
      for (uint64_t m = (u ^ v) & mask; m; m &= m - 1) { int k = __builtin_ctzll(m); f(lo[0] + a + k, y, z, (u >> k & 1) != 0); }
    }
  };
  auto at = [&](int x, int y, int z) { return ((z - lo[2] + 1) * M + (y - lo[1] + 1)) * M + (x - lo[0] + 1); };
  // 1. ett punkt per rute som overflaten går gjennom; rutene fra lo - 1 til lo + BS - 1
  auto acc = [&](int x, int y, int z, const float p[3], const float nn[3]) {
    if (x < lo[0] - 1 || y < lo[1] - 1 || z < lo[2] - 1 || x >= lo[0] + BS || y >= lo[1] + BS || z >= lo[2] + BS) return;
    int& k = c.cell[at(x, y, z)];
    if (k < 0) { k = (int)c.q.size(); c.q.emplace_back(); c.nr.emplace_back(); c.used.push_back(at(x, y, z)); }
    Qef& q = c.q[k];
    float l[3] = {p[0] - (float)x, p[1] - (float)y, p[2] - (float)z}, dd = nn[0] * l[0] + nn[1] * l[1] + nn[2] * l[2];
    q.A[0] += nn[0] * nn[0]; q.A[1] += nn[0] * nn[1]; q.A[2] += nn[0] * nn[2]; q.A[3] += nn[1] * nn[1]; q.A[4] += nn[1] * nn[2]; q.A[5] += nn[2] * nn[2];
    for (int i = 0; i < 3; i++) { q.b[i] += nn[i] * dd; q.m[i] += l[i]; }
    q.n++;
    Nrm& N = c.nr[k];
    int best = -1; float bd = 0.86f;
    for (int i = 0; i < N.n; i++) { const float* w = N.v[i]; float l2 = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]), g = (w[0] * nn[0] + w[1] * nn[1] + w[2] * nn[2]) / l2; if (g > bd) { bd = g; best = i; } }
    if (best < 0 && N.n < 3) best = N.n++;
    if (best >= 0) for (int i = 0; i < 3; i++) N.v[best][i] += nn[i];
  };
  float nn[3];
  size_t quads = 0;
  for (int d = 0; d < 3; d++) edges(d, -1, 1, [&](int x, int y, int z, bool up) {
    Edge e = crossing(S, d, x, y, z, up);
    dec(e.nt, nn);
    float p[3] = {(float)x, (float)y, (float)z};
    p[d] += e.t;
    const int a = d == 0 ? 1 : 0, b = d == 2 ? 1 : 2;
    int q[3] = {x, y, z};
    acc(q[0], q[1], q[2], p, nn); q[a]--;
    acc(q[0], q[1], q[2], p, nn); q[b]--;
    acc(q[0], q[1], q[2], p, nn); q[a]++;
    acc(q[0], q[1], q[2], p, nn);
    if (x < lo[0] || y < lo[1] || z < lo[2] || x >= lo[0] + BS || y >= lo[1] + BS || z >= lo[2] + BS) return;
    Scratch::Cut k{x, y, z, {}, {nn[0], nn[1], nn[2]}, (int8_t)(e.nt >> 24)};
    if (d == 0) { k.v[0] = at(x, y - 1, z - 1); k.v[1] = at(x, y, z - 1); k.v[2] = at(x, y, z); k.v[3] = at(x, y - 1, z); }
    else if (d == 1) { k.v[0] = at(x - 1, y, z - 1); k.v[1] = at(x - 1, y, z); k.v[2] = at(x, y, z); k.v[3] = at(x, y, z - 1); }
    else { k.v[0] = at(x - 1, y - 1, z); k.v[1] = at(x, y - 1, z); k.v[2] = at(x, y, z); k.v[3] = at(x - 1, y, z); }
    if (!up) { std::swap(k.v[0], k.v[3]); std::swap(k.v[1], k.v[2]); }
    c.cut[d].push_back(k); quads++;
  });
  if (c.used.empty()) return;
  o.pos.reserve(quads * 12); o.nrm.reserve(quads * 16); o.idx.reserve(quads * 6);
  c.p.resize(c.q.size());
  for (size_t i = 0; i < c.q.size(); i++) {
    const Qef& q = c.q[i];
    double m[3] = {q.m[0] / (double)q.n, q.m[1] / (double)q.n, q.m[2] / (double)q.n}, lam = 0.02;
    // (AtA + lam I) dx = At b - AtA m
    double a00 = q.A[0] + lam, a01 = q.A[1], a02 = q.A[2], a11 = q.A[3] + lam, a12 = q.A[4], a22 = q.A[5] + lam;
    double r0 = q.b[0] - (q.A[0] * m[0] + a01 * m[1] + a02 * m[2]), r1 = q.b[1] - (a01 * m[0] + q.A[3] * m[1] + a12 * m[2]), r2 = q.b[2] - (a02 * m[0] + a12 * m[1] + q.A[5] * m[2]);
    double d0 = a11 * a22 - a12 * a12, d1 = a02 * a12 - a01 * a22, d2 = a01 * a12 - a02 * a11, det = a00 * d0 + a01 * d1 + a02 * d2, dx[3] = {0, 0, 0};
    if (det > 1e-12) {
      dx[0] = (d0 * r0 + d1 * r1 + d2 * r2) / det;
      dx[1] = (d1 * r0 + (a00 * a22 - a02 * a02) * r1 + (a01 * a02 - a00 * a12) * r2) / det;
      dx[2] = (d2 * r0 + (a01 * a02 - a00 * a12) * r1 + (a00 * a11 - a01 * a01) * r2) / det;
    }
    int u = c.used[i], g[3] = {u % M + lo[0] - 1, u / M % M + lo[1] - 1, u / (M * M) + lo[2] - 1};
    for (int k = 0; k < 3; k++) c.p[i][k] = (float)(S.o[k] + (g[k] + std::max(0.0, std::min(1.0, m[k] + dx[k]))) * h);
  }
  // 2. en firkant per kant, mellom de fire rutene rundt den
  for (auto& list : c.cut) for (const Scratch::Cut& k : list) {
    int v[4];
    bool ok = true;
    for (int i = 0; i < 4; i++) { v[i] = c.cell[k.v[i]]; ok = ok && v[i] >= 0; }
    if (!ok) continue;
    for (int i = 0; i < 3; i++) nn[i] = k.n[i];
    const uint32_t b = (uint32_t)(o.pos.size() / 3);
    for (int i : v) {
      o.pos.insert(o.pos.end(), c.p[i].begin(), c.p[i].end());
      const Nrm& N = c.nr[i];
      float w[3] = {nn[0], nn[1], nn[2]}, bd = 0.86f;
      for (int j = 0; j < N.n; j++) { const float* q = N.v[j]; float l = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]), g = l > 0 ? (q[0] * nn[0] + q[1] * nn[1] + q[2] * nn[2]) / l : 0; if (g > bd) { bd = g; for (int a = 0; a < 3; a++) w[a] = q[a] / l; } }
      for (float f : w) { const double x = f * 127; o.nrm.push_back((int8_t)(x < 0 ? x - 0.5 : x + 0.5)); }
      o.nrm.push_back(k.tag);
    }
    // del firkanten langs diagonalen som følger flaten best
    const float* p = &o.pos[(size_t)b * 3];
    auto off = [&](int i, int j, int k) { float s = 0; for (int a = 0; a < 3; a++) s += ((p[i * 3 + a] + p[j * 3 + a]) / 2 - p[k * 3 + a]) * nn[a]; return std::fabs(s); };
    if (off(1, 3, 0) + off(1, 3, 2) < off(0, 2, 1) + off(0, 2, 3)) o.idx.insert(o.idx.end(), {b, b + 1, b + 3, b + 1, b + 2, b + 3});
    else o.idx.insert(o.idx.end(), {b, b + 1, b + 2, b, b + 2, b + 3});
  }
  for (auto& list : c.cut) list.clear();
  for (int u : c.used) c.cell[u] = -1;
  c.used.clear(); c.q.clear(); c.nr.clear(); c.p.clear();
}
void SolidMesher::full(const Solid& S) {
  blocks.clear();
  if (!S.ok) return;
  for (int k = 0; k < 3; k++) { n[k] = S.n[k]; nb[k] = (n[k] + BS - 1) / BS; }
  W = (n[0] + 63) / 64;
  bits.assign((size_t)W * n[1] * n[2], 0);
  setBits(S, 0, n[0] - 1, 0, n[1] - 1);
  blocks.resize((size_t)nb[0] * nb[1] * nb[2]);
  std::vector<Scratch> sc(simThreads());
  parallel((int)blocks.size(), [&](int b, int id) { block(S, b, sc[id]); });
}
void SolidMesher::update(Solid& S, std::vector<int>& changed) {
  changed.clear();
  bool all = S.dirtyAll || blocks.empty() || n[0] != S.n[0] || n[1] != S.n[1] || n[2] != S.n[2];
  if (all) {
    full(S);
    for (size_t i = 0; i < blocks.size(); i++) changed.push_back((int)i);
  } else if (!S.dirty.empty()) {
    std::vector<uint8_t> mark(blocks.size(), 0);
    if (S.dirty.size() > 12) {  // mange små: les samlet område én gang
      int u[4] = {n[0], 0, n[1], 0};
      for (auto& d : S.dirty) { u[0] = std::min(u[0], d[0]); u[1] = std::max(u[1], d[1]); u[2] = std::min(u[2], d[2]); u[3] = std::max(u[3], d[3]); }
      setBits(S, u[0], u[1], u[2], u[3]);
    } else for (auto& d : S.dirty) setBits(S, d[0], d[1], d[2], d[3]);
    for (auto& d : S.dirty) {
      int a[3], e[3];
      // en endret stråle flytter kanter og punkter én rute ut til hver side
      for (int k = 0; k < 3; k++) { a[k] = std::max(0, d[2 * k] - 2) / BS; e[k] = std::min(n[k] - 1, d[2 * k + 1] + 2) / BS; }
      for (int z = a[2]; z <= e[2]; z++) for (int y = a[1]; y <= e[1]; y++) for (int x = a[0]; x <= e[0]; x++) mark[(size_t)(z * nb[1] + y) * nb[0] + x] = 1;
    }
    for (size_t i = 0; i < mark.size(); i++) if (mark[i]) changed.push_back((int)i);
    std::vector<Scratch> sc(simThreads());
    parallel((int)changed.size(), [&](int i, int id) { block(S, changed[i], sc[id]); });
  }
  S.dirty.clear(); S.dirtyAll = false;
}
void meshSolid(const Solid& S, SolidMesh& o) {
  o.pos.clear(); o.nrm.clear(); o.idx.clear();
  if (!S.ok) return;
  o.r = S.rmax; o.z0 = S.zlo; o.z1 = S.zhi;
  SolidMesher m;
  m.full(S);
  std::vector<size_t> at(m.blocks.size() + 1, 0), ai(m.blocks.size() + 1, 0);
  for (size_t i = 0; i < m.blocks.size(); i++) { at[i + 1] = at[i] + m.blocks[i].pos.size() / 3; ai[i + 1] = ai[i] + m.blocks[i].idx.size(); }
  o.pos.resize(at.back() * 3); o.nrm.resize(at.back() * 4); o.idx.resize(ai.back());
  parallel((int)m.blocks.size(), [&](int i, int) {
    auto& b = m.blocks[i];
    if (b.pos.empty()) return;
    std::memcpy(&o.pos[at[i] * 3], b.pos.data(), b.pos.size() * 4);
    std::memcpy(&o.nrm[at[i] * 4], b.nrm.data(), b.nrm.size());
    for (size_t k = 0; k < b.idx.size(); k++) o.idx[ai[i] + k] = b.idx[k] + (uint32_t)at[i];
  });
}
