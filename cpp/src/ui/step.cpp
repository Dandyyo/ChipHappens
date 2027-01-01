// STEP-leser: se step.h
// 1) teksten deles i enheter som tolkes ved behov, 2) kantene deles i punkter én gang, så naboflater møtes nøyaktig,
// 3) hver flate trianguleres i sine egne parametre (u, v), der kantene er faste.
#include "step.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <thread>
#include <unordered_map>

#include "background.h"
#include "cdt.h"
#include "../engine/i18n.h"

namespace {
const double PI = 3.14159265358979323846, INF = 1e300;
using P3 = std::array<double, 3>;
P3 operator+(const P3& a, const P3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
P3 operator-(const P3& a, const P3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
P3 operator*(const P3& a, double k) { return {a[0] * k, a[1] * k, a[2] * k}; }
double dot(const P3& a, const P3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
P3 cross(const P3& a, const P3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
double len(const P3& a) { return std::sqrt(dot(a, a)); }
P3 unit(const P3& a, const P3& alt = {0, 0, 1}) { const double l = len(a); return l > 1e-300 ? a * (1 / l) : alt; }
P3 perp(const P3& z) { return unit(cross(std::fabs(z[0]) < 0.9 ? P3{1, 0, 0} : P3{0, 1, 0}, z)); }
struct Bad : std::runtime_error { using std::runtime_error::runtime_error; };

/* ---------- Teksten ---------- */
struct Val {
  enum K : char { NIL, NUM, STR, ENUM, REF, LIST, TYPED } k = NIL;
  double n = 0;
  int64_t id = 0;
  std::string s;
  std::vector<Val> v;
};
struct Part { std::string name; std::vector<Val> a; };
using Ent = std::vector<Part>;  // sammensatte enheter har flere deler
const Part* part(const Ent& e, const char* n) { for (auto& p : e) if (p.name == n) return &p; return nullptr; }
const Val& at(const std::vector<Val>& a, size_t i) { if (i >= a.size()) throw Bad(tr("mangler verdi")); return a[i]; }
double num(const Val& v) {
  if (v.k == Val::NUM) return v.n;
  if (v.k == Val::TYPED && v.v.size() == 1) return num(v.v[0]);
  throw Bad(tr("ventet tall"));
}
int64_t ref(const Val& v) { if (v.k != Val::REF) throw Bad(tr("ventet henvisning")); return v.id; }
bool yes(const Val& v) { return v.k != Val::ENUM || v.s != "F"; }

class File {
 public:
  struct Rec { int64_t id; size_t pos; std::string type; };
  std::vector<Rec> recs;  // sortert etter nummer
  explicit File(const std::string& data) : d(data) {
    const size_t N = d.size();
    size_t i = 0;
    while (i < N) {
      skip(i);
      if (i >= N) break;
      if (d[i] == '#') {
        size_t j = i + 1;
        int64_t id = 0;
        while (j < N && d[j] >= '0' && d[j] <= '9' && id < (int64_t)1e17) id = id * 10 + (d[j++] - '0');
        skip(j);
        if (j < N && d[j] == '=') {
          j++; skip(j);
          size_t e = j;
          while (e < N && (std::isalnum((unsigned char)d[e]) || d[e] == '_')) e++;
          recs.push_back({id, j, d.substr(j, std::min<size_t>(e - j, 80))});
        }
      }
      // til neste semikolon utenfor tekst og kommentar
      while (i < N && d[i] != ';') {
        if (d[i] == '\'') { i = d.find('\'', i + 1); if (i == std::string::npos) i = N; else i++; }
        else if (d[i] == '/' && i + 1 < N && d[i + 1] == '*') skip(i);
        else i++;
      }
      i++;
    }
    std::stable_sort(recs.begin(), recs.end(), [](const Rec& a, const Rec& b) { return a.id < b.id; });
    for (auto& r : recs) if (r.type == "TRIMMED_CURVE" && !degrees) try {
      const Ent e = get(r.id), b = get(at(e[0].a, 1));
      if (!part(b, "CIRCLE") && !part(b, "ELLIPSE")) continue;
      double t[2];
      for (size_t i = 0; i < 2; i++) t[i] = num(at(at(e[0].a, 2 + i).v, 0));
      degrees = std::fabs(t[1] - t[0]) > 2 * PI * 1.0001 || std::max(std::fabs(t[0]), std::fabs(t[1])) > 4 * PI * 1.0001;
    } catch (const Bad&) {}
  }
  // Eldre Pro/ENGINEER skriver buene i TRIMMED_CURVE i grader selv om filen sier radianer. En bue er aldri mer enn en runde, så én
  // lang bue avslører det, og da gjelder det alle: en kort bue i grader ser ellers ut som en gyldig bue i radianer
  bool degrees = false;
  const Rec* rec(int64_t id) const {
    auto it = std::lower_bound(recs.begin(), recs.end(), id, [](const Rec& r, int64_t x) { return r.id < x; });
    return it != recs.end() && it->id == id ? &*it : nullptr;
  }
  Ent get(int64_t id) const {
    const Rec* r = rec(id);
    if (!r) throw Bad(tr("mangler #") + std::to_string(id));
    size_t i = r->pos;
    Ent e;
    if (i < d.size() && d[i] == '(') {
      i++;
      for (;;) { skip(i); if (i >= d.size() || d[i] == ')' || e.size() > 60) break; e.push_back(one(i)); }
    } else e.push_back(one(i));
    if (e.empty()) throw Bad(tr("tom enhet #") + std::to_string(id));  // alle som henter en enhet, regner med minst én del
    return e;
  }
  Ent get(const Val& v) const { return get(ref(v)); }

 private:
  const std::string& d;
  void skip(size_t& i) const {
    for (; i < d.size();) {
      if ((unsigned char)d[i] <= ' ') i++;
      else if (d[i] == '/' && i + 1 < d.size() && d[i + 1] == '*') { i = d.find("*/", i + 2); i = i == std::string::npos ? d.size() : i + 2; }
      else break;
    }
  }
  std::string word(size_t& i) const { std::string s; while (i < d.size() && (std::isalnum((unsigned char)d[i]) || d[i] == '_')) s += (char)std::toupper((unsigned char)d[i++]); return s; }
  Part one(size_t& i) const {
    Part p;
    p.name = word(i);
    skip(i);
    if (p.name.empty() || i >= d.size() || d[i] != '(') throw Bad(tr("ugyldig enhet"));
    i++;
    p.a = list(i, 0);
    return p;
  }
  std::vector<Val> list(size_t& i, int depth) const {
    std::vector<Val> o;
    if (depth > 40) throw Bad(tr("for dyp liste"));
    for (;;) {
      skip(i);
      if (i >= d.size() || d[i] == ';') throw Bad(tr("uventet slutt"));
      const char c = d[i];
      if (c == ')') { i++; return o; }
      if (c == ',') { i++; continue; }
      Val v;
      if (c == '#') { v.k = Val::REF; for (i++; i < d.size() && d[i] >= '0' && d[i] <= '9';) { if (v.id < (int64_t)1e17) v.id = v.id * 10 + (d[i] - '0'); i++; } }
      else if (c == '(') { v.k = Val::LIST; i++; v.v = list(i, depth + 1); }
      else if (c == '\'') {
        v.k = Val::STR;
        for (i++; i < d.size(); i++) { if (d[i] == '\'') { if (i + 1 < d.size() && d[i + 1] == '\'') i++; else break; } v.s += d[i]; }
        i++;
      } else if (c == '.' && i + 1 < d.size() && std::isalpha((unsigned char)d[i + 1])) { v.k = Val::ENUM; i++; v.s = word(i); if (i < d.size() && d[i] == '.') i++; }
      else if (c == '$' || c == '*') i++;
      else if (c == '"') { i = d.find('"', i + 1); if (i == std::string::npos) throw Bad(tr("uventet slutt")); i++; }
      else if (std::isalpha((unsigned char)c) || c == '_') { v.k = Val::TYPED; v.s = word(i); skip(i); if (i >= d.size() || d[i] != '(') throw Bad(tr("ugyldig verdi")); i++; v.v = list(i, depth + 1); }
      else {
        // tall. Leses uten strtod, som følger språket i systemet
        double sg = 1, m = 0; int ex = 0; bool any = false;
        if (d[i] == '-' || d[i] == '+') { if (d[i] == '-') sg = -1; i++; }
        size_t b = i;
        while (i < d.size() && ((d[i] >= '0' && d[i] <= '9') || d[i] == '.' || d[i] == 'E' || d[i] == 'e' || ((d[i] == '-' || d[i] == '+') && (d[i - 1] == 'E' || d[i - 1] == 'e')))) i++;
        long double M = 0; int dig = 0; bool pt = false; size_t q = b;
        for (; q < i && d[q] != 'E' && d[q] != 'e'; q++) {
          if (d[q] == '.') { pt = true; continue; }
          any = true;
          if (dig < 19) { M = M * 10 + (d[q] - '0'); if (M > 0) dig++; if (pt) ex--; } else if (!pt) ex++;
        }
        if (q < i) { int s = 1, x = 0; for (q++; q < i; q++) { if (d[q] == '-') s = -1; else if (d[q] != '+' && x < 10000) x = x * 10 + (d[q] - '0'); } ex += s * x; }
        if (!any) throw Bad(tr("ugyldig tegn"));
        m = (double)(ex < 0 ? M / std::pow(10.0L, -ex) : M * std::pow(10.0L, ex));
        if (!std::isfinite(m)) throw Bad(tr("ugyldig tall"));
        v.k = Val::NUM; v.n = sg * m;
      }
      o.push_back(std::move(v));
    }
  }
};

/* ---------- B-spline ---------- */
struct Knots {
  int p = 1;
  std::vector<double> u;
  int n() const { return (int)u.size() - p - 1; }  // antall kontrollpunkter
  double lo() const { return u[p]; }
  double hi() const { return u[n()]; }
  // N og D er basisfunksjonene og de deriverte for kontrollpunktene i-p..i
  int basis(double t, double* N, double* D) const {
    int i = (int)(std::upper_bound(u.begin() + p, u.begin() + n(), t) - u.begin()) - 1;
    i = std::max(p, std::min(n() - 1, i));
    while (i > p && u[i + 1] <= u[i]) i--;
    double L[32], R[32], M[32] = {};
    N[0] = 1;
    for (int j = 1; j <= p; j++) {
      if (j == p) for (int r = 0; r < p; r++) M[r] = N[r];
      L[j] = t - u[i + 1 - j]; R[j] = u[i + j] - t;
      double s = 0;
      for (int r = 0; r < j; r++) { const double w = R[r + 1] + L[j - r], q = w != 0 ? N[r] / w : 0; N[r] = s + R[r + 1] * q; s = L[j - r] * q; }
      N[j] = s;
    }
    for (int r = 0; r <= p; r++) {
      double a = 0;
      if (r > 0) { const double w = u[i + r] - u[i + r - p]; if (w > 0) a += M[r - 1] / w; }
      if (r < p) { const double w = u[i + r + 1] - u[i + r + 1 - p]; if (w > 0) a -= M[r] / w; }
      D[r] = a * p;
    }
    return i;
  }
  void check(size_t cps) const {
    if (p < 1 || p > 25 || (size_t)std::max(0, n()) != cps || n() < p + 1) throw Bad(tr("ugyldig skjøtvektor"));
    for (size_t i = 1; i < u.size(); i++) if (!(u[i] >= u[i - 1])) throw Bad(tr("ugyldig skjøtvektor"));
    if (!(hi() > lo())) throw Bad(tr("ugyldig skjøtvektor"));
  }
};
using H = std::array<double, 4>;  // vektet punkt

struct Curve {
  enum K { LINE, ELL, HYP, PAR, BSP } k = LINE;
  P3 o{}, x{}, y{};
  double a = 1, b = 1, t0 = -INF, t1 = INF;
  bool closed = false;
  Knots kn;
  std::vector<H> c;

  P3 eval(double t, P3* d = nullptr) const {
    switch (k) {
      case LINE: if (d) *d = x; return o + x * t;
      case ELL: { const double C = std::cos(t), S = std::sin(t); if (d) *d = x * (-a * S) + y * (b * C); return o + x * (a * C) + y * (b * S); }
      case HYP: { const double C = std::cosh(t), S = std::sinh(t); if (d) *d = x * (a * S) + y * (b * C); return o + x * (a * C) + y * (b * S); }
      case PAR: if (d) *d = x * (2 * a * t) + y * (2 * a); return o + x * (a * t * t) + y * (2 * a * t);
      case BSP: break;
    }
    if (closed) { const double T = t1 - t0; if (t < t0 || t > t1) t -= std::floor((t - t0) / T) * T; }
    t = std::max(t0, std::min(t1, t));
    double N[32], D[32];
    const int i = kn.basis(t, N, D);
    H p{}, q{};
    for (int r = 0; r <= kn.p; r++) for (int m = 0; m < 4; m++) { const double w = c[(size_t)(i - kn.p + r)][m]; p[m] += N[r] * w; q[m] += D[r] * w; }
    const P3 P{p[0] / p[3], p[1] / p[3], p[2] / p[3]};
    if (d) for (int m = 0; m < 3; m++) (*d)[m] = (q[m] - q[3] * P[m]) / p[3];
    return P;
  }
  double period() const { return k == ELL ? 2 * PI : closed ? t1 - t0 : 0; }
  // parameteren til det nærmeste punktet
  double project(const P3& p) const {
    const P3 r = p - o;
    if (k == LINE) return dot(r, x);
    if (k == ELL) {
      const double X = dot(r, x), Y = dot(r, y);
      double t = std::atan2(Y / b, X / a);
      if (std::fabs(a - b) > 1e-12 * a) for (int i = 0; i < 20; i++) {
        const double C = std::cos(t), S = std::sin(t), f = (a * C - X) * -a * S + (b * S - Y) * b * C, g = a * a * S * S + b * b * C * C - (a * C - X) * a * C - (b * S - Y) * b * S;
        if (!(g > 0)) break;
        const double dt = f / g; t -= dt;
        if (std::fabs(dt) < 1e-14) break;
      }
      return t;
    }
    if (k == HYP) return std::asinh(dot(r, y) / b);
    if (k == PAR) return dot(r, y) / (2 * a);
    const int N = std::max(32, std::min(6000, kn.n() * 4));
    double best = INF, bt = t0;
    std::vector<double> dd((size_t)N + 1);
    for (int i = 0; i <= N; i++) { const P3 e = eval(t0 + (t1 - t0) * i / N) - p; dd[i] = dot(e, e); }
    for (int i = 0; i <= N; i++) {
      if ((i && dd[i - 1] < dd[i]) || (i < N && dd[i + 1] < dd[i]) || dd[i] > best * 4 + 1) continue;
      double t = t0 + (t1 - t0) * i / N;
      for (int it = 0; it < 30; it++) {
        P3 D;
        const P3 e = eval(t, &D) - p;
        const double g = dot(D, D);
        if (!(g > 0)) break;
        double u = std::max(t0, std::min(t1, t - dot(e, D) / g));
        const double st = std::fabs(u - t);
        t = u;
        if (st < 1e-14 * (t1 - t0)) break;
      }
      const P3 e = eval(t) - p;
      if (dot(e, e) < best) { best = dot(e, e); bt = t; }
      if (dd[i] < best) { best = dd[i]; bt = t0 + (t1 - t0) * i / N; }
    }
    return bt;
  }
};
void degree1(Curve& c, const std::vector<P3>& p) {
  if (p.size() < 2) throw Bad(tr("for få punkter"));
  c.k = Curve::BSP; c.kn.p = 1; c.kn.u = {0};
  double s = 0;
  c.c.clear();
  for (auto& q : p) { if (!c.c.empty()) { const double l = len(q - P3{c.c.back()[0], c.c.back()[1], c.c.back()[2]}); if (l < 1e-9) continue; s += l; } c.c.push_back({q[0], q[1], q[2], 1}); c.kn.u.push_back(s); }
  c.kn.u.push_back(s);
  c.kn.check(c.c.size());
  c.t0 = 0; c.t1 = s;
  c.closed = len(p.front() - p.back()) < 1e-6;
}

/* ---------- Flater ---------- */
struct Surf {
  enum K { PLANE, CYL, CONE, SPH, TOR, BSP, EXT, REV } k = PLANE;
  P3 o{}, x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};
  double R = 0, r = 0, ta = 0, off = 0;  // off: avstand fra grunnflaten (OFFSET_SURFACE)
  Knots ku, kv;
  std::vector<H> c;
  Curve g;               // EXT/REV
  double u0 = -INF, u1 = INF, v0 = -INF, v1 = INF;
  double Pu = 0, Pv = 0;  // periode, 0 når flaten ikke går rundt
  bool pole[4] = {};      // u0, u1, v0, v1 er ett punkt
  std::vector<std::array<double, 5>> seed;  // punkter på flaten: u, v, x, y, z

  P3 base(double u, double v, P3* du, P3* dv) const {
    const double C = std::cos(u), S = std::sin(u);
    switch (k) {
      case PLANE: if (du) { *du = x; *dv = y; } return o + x * u + y * v;
      case CYL: if (du) { *du = x * (-R * S) + y * (R * C); *dv = z; } return o + x * (R * C) + y * (R * S) + z * v;
      case CONE: { const double q = R + v * ta; if (du) { *du = x * (-q * S) + y * (q * C); *dv = x * (ta * C) + y * (ta * S) + z; } return o + x * (q * C) + y * (q * S) + z * v; }
      case SPH: { const double cv = std::cos(v), sv = std::sin(v); if (du) { *du = x * (-R * cv * S) + y * (R * cv * C); *dv = x * (-R * sv * C) + y * (-R * sv * S) + z * (R * cv); } return o + x * (R * cv * C) + y * (R * cv * S) + z * (R * sv); }
      case TOR: { const double cv = std::cos(v), sv = std::sin(v), q = R + r * cv; if (du) { *du = x * (-q * S) + y * (q * C); *dv = x * (-r * sv * C) + y * (-r * sv * S) + z * (r * cv); } return o + x * (q * C) + y * (q * S) + z * (r * sv); }
      case EXT: { const P3 p = g.eval(u, du); if (du) *dv = z; return p + z * v; }
      case REV: {
        P3 d;
        const P3 p = g.eval(v, &d) - o;
        const double h = dot(p, z);
        const P3 a = p - z * h, b = cross(z, a);
        if (du) { *du = a * -S + b * C; const P3 da = d - z * dot(d, z); *dv = z * dot(d, z) + da * C + cross(z, da) * S; }
        return o + z * h + a * C + b * S;
      }
      case BSP: break;
    }
    if (Pu > 0 && (u < u0 || u > u1)) u -= std::floor((u - u0) / Pu) * Pu;
    if (Pv > 0 && (v < v0 || v > v1)) v -= std::floor((v - v0) / Pv) * Pv;
    u = std::max(u0, std::min(u1, u)); v = std::max(v0, std::min(v1, v));
    double N[32], D[32], M[32], E[32];
    const int i = ku.basis(u, N, D), j = kv.basis(v, M, E), nv = kv.n();
    H p{}, a{}, b{};
    for (int q = 0; q <= ku.p; q++) {
      H s{}, t{};
      for (int w = 0; w <= kv.p; w++) { const H& h = c[(size_t)(i - ku.p + q) * nv + (size_t)(j - kv.p + w)]; for (int m = 0; m < 4; m++) { s[m] += M[w] * h[m]; t[m] += E[w] * h[m]; } }
      for (int m = 0; m < 4; m++) { p[m] += N[q] * s[m]; a[m] += D[q] * s[m]; b[m] += N[q] * t[m]; }
    }
    const P3 P{p[0] / p[3], p[1] / p[3], p[2] / p[3]};
    if (du) for (int m = 0; m < 3; m++) { (*du)[m] = (a[m] - a[3] * P[m]) / p[3]; (*dv)[m] = (b[m] - b[3] * P[m]) / p[3]; }
    return P;
  }
  P3 eval(double u, double v, P3* du = nullptr, P3* dv = nullptr) const {
    if (off == 0) return base(u, v, du, dv);
    auto at = [&](double a, double b) { P3 s, t; const P3 p = base(a, b, &s, &t); return p + unit(cross(s, t), {0, 0, 0}) * off; };
    if (du) {
      const double hu = u1 - u0 < 1e200 ? (u1 - u0) * 1e-6 : 1e-5, hv = v1 - v0 < 1e200 ? (v1 - v0) * 1e-6 : 1e-5;
      *du = (at(u + hu, v) - at(u - hu, v)) * (0.5 / hu); *dv = (at(u, v + hv) - at(u, v - hv)) * (0.5 / hv);
    }
    return at(u, v);
  }
  bool freeform() const { return k >= BSP; }
  // Startpunkter for søk, periode og poler for frie flater
  void prepare() {
    if (k == REV) { u0 = 0; u1 = Pu = 2 * PI; v0 = g.t0; v1 = g.t1; Pv = g.period(); if (g.k == Curve::ELL) { v0 = 0; v1 = 2 * PI; } }
    if (k == EXT) { u0 = g.t0; u1 = g.t1; Pu = g.period(); if (g.k == Curve::ELL) { u0 = 0; u1 = 2 * PI; } }
    if (k == BSP) {
      u0 = ku.lo(); u1 = ku.hi(); v0 = kv.lo(); v1 = kv.hi();
      bool a = true, b = true;
      for (int i = 0; i <= 16; i++) { const double s = i / 16.0; a = a && len(eval(u0, v0 + (v1 - v0) * s) - eval(u1, v0 + (v1 - v0) * s)) < 1e-4; b = b && len(eval(u0 + (u1 - u0) * s, v0) - eval(u0 + (u1 - u0) * s, v1)) < 1e-4; }
      Pu = a ? u1 - u0 : 0; Pv = b ? v1 - v0 : 0;
    }
    if (!freeform()) return;
    const bool fu = u1 - u0 < 1e200, fv = v1 - v0 < 1e200;
    for (int q = 0; q < 4 && fu && fv; q++) {
      if (q < 2 ? Pu > 0 : Pv > 0) continue;
      bool same = true;
      auto e = [&](double s) { return q < 2 ? eval(q ? u1 : u0, v0 + (v1 - v0) * s) : eval(u0 + (u1 - u0) * s, q == 3 ? v1 : v0); };
      for (int i = 1; i <= 8 && same; i++) same = len(e(i / 8.0) - e(0)) < 1e-5;
      pole[q] = same;
    }
    const int nu = !fu ? 1 : std::max(16, std::min(120, k == BSP ? ku.n() * 3 : k == EXT && g.k == Curve::BSP ? g.kn.n() * 4 : 24));
    const int nv = !fv ? 1 : std::max(16, std::min(120, k == BSP ? kv.n() * 3 : k == REV && g.k == Curve::BSP ? g.kn.n() * 4 : 24));
    for (int i = 0; i <= (k == REV ? 0 : nu); i++) for (int j = 0; j <= (k == EXT ? 0 : nv); j++) {
      const double u = fu ? u0 + (u1 - u0) * i / nu : 0, v = fv ? v0 + (v1 - v0) * j / nv : 0;
      const P3 p = eval(u, v);
      seed.push_back({u, v, p[0], p[1], p[2]});
    }
  }
  // (u, v) for et punkt på flaten. w: hvilken vegg punktet er en pol på (-1: ingen). hint: forrige punkt
  void project(const P3& p, const double* hint, double& u, double& v, int& w) const {
    w = -1;
    const P3 q = p - o;
    const double X = dot(q, x), Y = dot(q, y), Z = dot(q, z), rho = std::hypot(X, Y);
    switch (k) {
      case PLANE: u = X; v = Y; return;
      case CYL: u = std::atan2(Y, X); v = Z; return;
      case CONE: { u = std::atan2(Y, X); v = Z; if (R + v * ta < 0) u += PI; if (rho < 1e-5) { w = 2; v = -R / ta; } return; }
      case SPH: u = std::atan2(Y, X); v = std::atan2(Z, rho); if (rho < 1e-5) { w = Z < 0 ? 2 : 3; v = Z < 0 ? -PI / 2 : PI / 2; } return;
      case TOR: {
        const bool in = v1 - v0 < 1e200 && v0 > 0;  // indre del av en torus som skjærer seg selv
        u = std::atan2(Y, X) + (in ? PI : 0); v = std::atan2(Z, (in ? -rho : rho) - R);
        if (v0 > -1e200) { if (v < v0) v += 2 * PI; if (rho < 1e-5) { w = (Z > 0) == in ? 2 : 3; v = w == 2 ? v0 : v1; } }  // på aksen kan v bli en avrunding mindre enn v0
        return;
      }
      default: break;
    }
    // Newton fra de nærmeste startpunktene
    struct C { double d, u, v; };
    std::vector<C> s;
    if (hint) s.push_back({-1, hint[0], hint[1]});
    std::array<C, 4> b;
    b.fill({INF, 0, 0});
    for (auto& e : seed) {
      C n{0, e[0], e[1]};
      const P3 h{e[2], e[3], e[4]}, f = p - h;
      if (k == EXT) { const double l = dot(f, z); n.v += l; n.d = dot(f, f) - l * l; }
      else if (k == REV) {
        const P3 a = h - o, c = p - o;
        const double ha = dot(a, z), hc = dot(c, z);
        const P3 ra = a - z * ha, rc = c - z * hc;
        n.d = (ha - hc) * (ha - hc) + std::pow(len(ra) - len(rc), 2);
        n.u = std::atan2(dot(cross(ra, rc), z), dot(ra, rc));
      } else n.d = dot(f, f);
      if (n.d < b[3].d) { b[3] = n; for (int i = 3; i && b[i].d < b[i - 1].d; i--) std::swap(b[i], b[i - 1]); }
    }
    for (auto& e : b) if (e.d < INF) s.push_back(e);
    double best = INF;
    for (auto& e : s) {
      double a = e.u, c = e.v, last = INF;
      for (int it = 0; it < 40; it++) {
        P3 du, dv;
        const P3 f = eval(a, c, &du, &dv) - p;
        last = dot(f, f);
        const double E = dot(du, du), F = dot(du, dv), G = dot(dv, dv), h1 = dot(f, du), h2 = dot(f, dv), det = E * G - F * F;
        double sa, sc;
        if (det > 1e-14 * E * G && det > 0) { sa = (h1 * G - h2 * F) / det; sc = (h2 * E - h1 * F) / det; }
        else if (E > G && E > 0) { sa = h1 / E; sc = 0; } else if (G > 0) { sa = 0; sc = h2 / G; } else break;
        // ikke hopp mer enn en fjerdedel av flaten
        if (u1 - u0 < 1e200) sa = std::max(-(u1 - u0) / 4, std::min((u1 - u0) / 4, sa));
        if (v1 - v0 < 1e200) sc = std::max(-(v1 - v0) / 4, std::min((v1 - v0) / 4, sc));
        double na = a - sa, nc = c - sc;
        if (Pu == 0) na = std::max(u0, std::min(u1, na));
        if (Pv == 0) nc = std::max(v0, std::min(v1, nc));
        const double st = std::max(std::fabs(na - a) * std::sqrt(E), std::fabs(nc - c) * std::sqrt(G));
        a = na; c = nc;
        if (st < 1e-10) break;
      }
      const P3 f = eval(a, c) - p;
      last = dot(f, f);
      if (last < best - 1e-14) { best = last; u = a; v = c; }
      if (best < 1e-12) break;
    }
    if (!(best < INF)) throw Bad(tr("fant ikke punktet på flaten"));
    if (pole[0] && len(p - eval(u0, v)) < 1e-5) { w = 0; u = u0; }
    else if (pole[1] && len(p - eval(u1, v)) < 1e-5) { w = 1; u = u1; }
    else if (pole[2] && len(p - eval(u, v0)) < 1e-5) { w = 2; v = v0; }
    else if (pole[3] && len(p - eval(u, v1)) < 1e-5) { w = 3; v = v1; }
  }
};

/* ---------- Fra tekst til geometri ---------- */
struct Unit { double len = 1, ang = 1; };
struct Geo {
  const File& f;
  Unit un;
  P3 xyz(const Val& r, double k) const {
    const Ent e = f.get(r);
    const Part* p = part(e, "CARTESIAN_POINT");
    if (!p) p = part(e, "DIRECTION");
    if (!p) throw Bad(tr("ventet punkt"));
    const auto& l = at(p->a, 1).v;
    P3 o{};
    for (size_t i = 0; i < 3 && i < l.size(); i++) o[i] = num(l[i]) * k;
    for (double q : o) if (std::fabs(q) > 1e7) throw Bad(tr("punkt utenfor området"));
    return o;
  }
  P3 pnt(const Val& r) const { return xyz(r, un.len); }
  P3 direc(const Val& r) const { return unit(xyz(r, 1)); }
  void frame(const Val& r, P3& o, P3& x, P3& y, P3& z) const {
    const Ent e = f.get(r);
    if (const Part* p = part(e, "AXIS2_PLACEMENT_3D")) {
      o = pnt(at(p->a, 1));
      z = p->a.size() > 2 && p->a[2].k == Val::REF ? direc(p->a[2]) : P3{0, 0, 1};
      x = p->a.size() > 3 && p->a[3].k == Val::REF ? direc(p->a[3]) : std::fabs(z[0]) < 0.999 ? P3{1, 0, 0} : P3{0, 1, 0};
      x = unit(x - z * dot(x, z), {0, 0, 0});
      if (len(x) < 0.5) x = perp(z);
    } else if (const Part* q = part(e, "AXIS1_PLACEMENT")) {
      o = pnt(at(q->a, 1));
      z = q->a.size() > 2 && q->a[2].k == Val::REF ? direc(q->a[2]) : P3{0, 0, 1};
      x = perp(z);
    } else throw Bad(tr("ventet plassering"));
    y = cross(z, x);
  }
  static std::vector<double> knots(const Val& m, const Val& k) {
    std::vector<double> u;
    if (m.v.size() != k.v.size()) throw Bad(tr("ugyldig skjøtvektor"));
    for (size_t i = 0; i < m.v.size(); i++) { const double n = num(m.v[i]); if (!(n >= 1 && n < 100) || u.size() > 2000000) throw Bad(tr("ugyldig skjøtvektor")); u.insert(u.end(), (size_t)n, num(k.v[i])); }
    return u;
  }
  // skjøtvektor for BEZIER, UNIFORM og QUASI_UNIFORM
  static std::vector<double> standard(const Ent& e, int p, size_t n) {
    std::vector<double> u;
    if (p < 1 || p > 25 || n < (size_t)p + 1) throw Bad(tr("ugyldig grad"));
    bool bez = false, uni = false;
    for (auto& q : e) { bez = bez || q.name.compare(0, 6, "BEZIER") == 0; uni = uni || q.name.compare(0, 7, "UNIFORM") == 0; }
    for (size_t i = 0; i < n + (size_t)p + 1; i++)
      u.push_back(uni ? (double)i - p : i <= (size_t)p ? 0 : i >= n ? (bez ? (double)((n - 1) / p) : (double)(n - p)) : bez ? (double)((i - 1) / p) : (double)(i - p));
    return u;
  }
  Curve curve(const Val& r, int depth = 0) const {
    if (depth > 8) throw Bad(tr("for dyp kurve"));
    const Ent e = f.get(r);
    Curve c;
    for (const char* n : {"SURFACE_CURVE", "SEAM_CURVE", "INTERSECTION_CURVE"}) if (const Part* p = part(e, n)) return curve(at(p->a, 1), depth + 1);
    if (const Part* p = part(e, "LINE")) {
      c.o = pnt(at(p->a, 1));
      const Ent v = f.get(at(p->a, 2));
      const Part* q = part(v, "VECTOR");
      c.x = direc(q ? at(q->a, 1) : at(p->a, 2));
      return c;
    }
    P3 z;
    if (const Part* p = part(e, "CIRCLE")) { c.k = Curve::ELL; frame(at(p->a, 1), c.o, c.x, c.y, z); c.a = c.b = num(at(p->a, 2)) * un.len; if (!(c.a > 0)) throw Bad(tr("ugyldig radius")); c.closed = true; return c; }
    for (auto k : {std::make_pair("ELLIPSE", Curve::ELL), std::make_pair("HYPERBOLA", Curve::HYP)}) if (const Part* p = part(e, k.first)) {
      c.k = k.second; frame(at(p->a, 1), c.o, c.x, c.y, z); c.a = num(at(p->a, 2)) * un.len; c.b = num(at(p->a, 3)) * un.len; c.closed = c.k == Curve::ELL;
      if (!(c.a > 0 && c.b > 0)) throw Bad(tr("ugyldig radius"));
      return c;
    }
    if (const Part* p = part(e, "PARABOLA")) { c.k = Curve::PAR; frame(at(p->a, 1), c.o, c.x, c.y, z); c.a = num(at(p->a, 2)) * un.len; if (c.a == 0) throw Bad(tr("ugyldig parabel")); return c; }
    if (const Part* p = part(e, "POLYLINE")) { std::vector<P3> q; for (auto& v : at(p->a, 1).v) q.push_back(pnt(v)); degree1(c, q); return c; }
    if (const Part* p = part(e, "TRIMMED_CURVE")) {
      c = curve(at(p->a, 1), depth + 1);
      double t[2] = {0, 0};
      for (int i = 0; i < 2; i++) {
        const auto& s = at(p->a, 2 + (size_t)i).v;
        const Val* pt = nullptr; const Val* pa = nullptr;
        for (auto& v : s) (v.k == Val::REF ? pt : pa) = &v;
        if (pt) t[i] = c.project(pnt(*pt));
        else if (pa) t[i] = num(*pa) * (c.k == Curve::ELL ? (un.ang == 1 && f.degrees ? PI / 180 : un.ang) : c.k == Curve::LINE ? un.len * vec(at(p->a, 1)) : 1);
        else throw Bad(tr("ugyldig avkortet kurve"));
      }
      if (!yes(at(p->a, 4))) std::swap(t[0], t[1]);
      const double T = c.period();
      if (T > 0) while (t[1] <= t[0] + 1e-12) t[1] += T;
      // samme kurve som punkter: området blir begrenset
      std::vector<P3> q;
      if (c.k == Curve::LINE) { q = {c.eval(t[0]), c.eval(t[1])}; }
      else for (int i = 0; i <= 256; i++) q.push_back(c.eval(t[0] + (t[1] - t[0]) * i / 256));
      Curve o;
      degree1(o, q);
      return o;
    }
    if (const Part* p = part(e, "COMPOSITE_CURVE")) {
      std::vector<P3> q;
      for (auto& s : at(p->a, 1).v) {
        const Ent g = f.get(s);
        const Part* h = part(g, "COMPOSITE_CURVE_SEGMENT");
        if (!h) throw Bad(tr("ukjent kurvedel"));
        const Curve k = curve(at(h->a, 2), depth + 1);
        if (!(k.t1 - k.t0 < 1e200)) throw Bad(tr("ubegrenset kurvedel"));
        std::vector<P3> w;
        const int n = k.kn.p == 1 ? k.kn.n() - 1 : std::min(20000, k.kn.n() * 16);
        for (int i = 0; i <= n; i++) w.push_back(k.eval(k.kn.p == 1 ? k.kn.u[(size_t)i + 1] : k.t0 + (k.t1 - k.t0) * i / n));
        if (!yes(at(h->a, 1))) std::reverse(w.begin(), w.end());
        q.insert(q.end(), w.begin(), w.end());
      }
      degree1(c, q);
      return c;
    }
    // B-spline: enkel enhet har navnet først, i en sammensatt ligger verdiene i hver sin del
    const Part* w = part(e, "B_SPLINE_CURVE_WITH_KNOTS");
    const Part* b = e.size() > 1 ? part(e, "B_SPLINE_CURVE") : &e[0];
    static const std::set<std::string> ok = {"B_SPLINE_CURVE_WITH_KNOTS", "BEZIER_CURVE", "UNIFORM_CURVE", "QUASI_UNIFORM_CURVE"};
    if (!b || (e.size() == 1 && !ok.count(e[0].name))) throw Bad(tr("ukjent kurve ") + e[0].name);
    const size_t s = e.size() > 1 ? 0 : 1;
    c.k = Curve::BSP;
    c.kn.p = (int)num(at(b->a, s));
    for (auto& v : at(b->a, s + 1).v) { const P3 q = pnt(v); c.c.push_back({q[0], q[1], q[2], 1}); }
    c.kn.u = w ? knots(at(w->a, e.size() > 1 ? 0 : 6), at(w->a, e.size() > 1 ? 1 : 7)) : standard(e, c.kn.p, c.c.size());
    c.kn.check(c.c.size());
    if (const Part* q = part(e, "RATIONAL_B_SPLINE_CURVE")) {
      const auto& l = at(q->a, 0).v;
      if (l.size() != c.c.size()) throw Bad(tr("ugyldige vekter"));
      for (size_t i = 0; i < l.size(); i++) weight(c.c[i], num(l[i]));
    }
    c.t0 = c.kn.lo(); c.t1 = c.kn.hi();
    c.closed = len(c.eval(c.t0) - c.eval(c.t1)) < 1e-4;
    return c;
  }
  static void weight(H& h, double w) { if (!(w > 0)) throw Bad(tr("ugyldig vekt")); for (int m = 0; m < 3; m++) h[m] *= w; h[3] = w; }
  double vec(const Val& line) const { const Ent e = f.get(line); const Part* p = part(e, "LINE"); if (!p) return 1; const Ent v = f.get(at(p->a, 2)); const Part* q = part(v, "VECTOR"); return q ? num(at(q->a, 2)) : 1; }

  Surf surf(const Val& r, int depth = 0) const {
    if (depth > 8) throw Bad(tr("for dyp flate"));
    const Ent e = f.get(r);
    Surf s;
    auto pos = [&](const Part* p) { frame(at(p->a, 1), s.o, s.x, s.y, s.z); };
    auto R = [&](const Part* p, size_t i) { const double q = num(at(p->a, i)) * un.len; if (!(q >= 0)) throw Bad(tr("ugyldig radius")); return q; };
    if (const Part* p = part(e, "PLANE")) { pos(p); return s; }
    if (const Part* p = part(e, "CYLINDRICAL_SURFACE")) { s.k = Surf::CYL; pos(p); s.R = R(p, 2); s.Pu = 2 * PI; if (!(s.R > 0)) throw Bad(tr("ugyldig radius")); return s; }
    if (const Part* p = part(e, "CONICAL_SURFACE")) {
      s.k = Surf::CONE; pos(p); s.R = R(p, 2); s.ta = std::tan(num(at(p->a, 3)) * un.ang); s.Pu = 2 * PI;
      if (std::fabs(s.ta) < 1e-12) { s.k = Surf::CYL; if (!(s.R > 0)) throw Bad(tr("ugyldig radius")); }
      return s;
    }
    if (const Part* p = part(e, "SPHERICAL_SURFACE")) { s.k = Surf::SPH; pos(p); s.R = R(p, 2); s.Pu = 2 * PI; s.v0 = -PI / 2; s.v1 = PI / 2; s.pole[2] = s.pole[3] = true; if (!(s.R > 0)) throw Bad(tr("ugyldig radius")); return s; }
    for (const char* n : {"TOROIDAL_SURFACE", "DEGENERATE_TOROIDAL_SURFACE"}) if (const Part* p = part(e, n)) {
      s.k = Surf::TOR; pos(p); s.R = R(p, 2); s.r = R(p, 3); s.Pu = s.Pv = 2 * PI;
      if (!(s.r > 0)) throw Bad(tr("ugyldig radius"));
      if (s.R <= s.r) {  // skjærer seg selv: bare den ytre eller den indre delen brukes
        const double a = std::acos(-s.R / s.r);
        const bool out = p->a.size() < 5 || yes(p->a[4]);
        s.v0 = out ? -a : a; s.v1 = out ? a : 2 * PI - a; s.Pv = 0; s.pole[2] = s.pole[3] = true;
      }
      return s;
    }
    if (const Part* p = part(e, "RECTANGULAR_TRIMMED_SURFACE")) return surf(at(p->a, 1), depth + 1);
    if (const Part* p = part(e, "OFFSET_SURFACE")) {
      s = surf(at(p->a, 1), depth + 1);
      const double d = num(at(p->a, 2)) * un.len;
      if (s.k == Surf::PLANE) s.o = s.o + s.z * d;
      else if ((s.k == Surf::CYL || s.k == Surf::SPH) && s.R + d > 0) s.R += d;
      else if (s.k == Surf::TOR && s.r + d > 0 && s.R > s.r + d) s.r += d;
      else if (s.freeform() && s.off == 0) { s.off = d; s.seed.clear(); std::fill(s.pole, s.pole + 4, false); s.prepare(); }
      else throw Bad(tr("ukjent forskjøvet flate"));
      return s;
    }
    if (const Part* p = part(e, "SURFACE_OF_LINEAR_EXTRUSION")) {
      s.k = Surf::EXT; s.g = curve(at(p->a, 1), depth + 1);
      const Ent v = f.get(at(p->a, 2));
      const Part* q = part(v, "VECTOR");
      if (!q) throw Bad(tr("mangler retning"));
      s.z = direc(at(q->a, 1));
      s.prepare();
      return s;
    }
    if (const Part* p = part(e, "SURFACE_OF_REVOLUTION")) { s.k = Surf::REV; s.g = curve(at(p->a, 1), depth + 1); frame(at(p->a, 2), s.o, s.x, s.y, s.z); s.prepare(); return s; }
    const Part* w = part(e, "B_SPLINE_SURFACE_WITH_KNOTS");
    const Part* b = e.size() > 1 ? part(e, "B_SPLINE_SURFACE") : &e[0];
    static const std::set<std::string> ok = {"B_SPLINE_SURFACE_WITH_KNOTS", "BEZIER_SURFACE", "UNIFORM_SURFACE", "QUASI_UNIFORM_SURFACE"};
    if (!b || (e.size() == 1 && !ok.count(e[0].name))) throw Bad(tr("ukjent flate ") + e[0].name);
    const size_t q = e.size() > 1 ? 0 : 1;
    s.k = Surf::BSP;
    s.ku.p = (int)num(at(b->a, q)); s.kv.p = (int)num(at(b->a, q + 1));
    const auto& g = at(b->a, q + 2).v;
    const size_t nu = g.size(), nv = nu ? g[0].v.size() : 0;
    for (auto& l : g) { if (l.v.size() != nv) throw Bad(tr("ugyldig kontrollnett")); for (auto& v : l.v) { const P3 a = pnt(v); s.c.push_back({a[0], a[1], a[2], 1}); } }
    if (w) { const size_t i = e.size() > 1 ? 0 : 8; s.ku.u = knots(at(w->a, i), at(w->a, i + 2)); s.kv.u = knots(at(w->a, i + 1), at(w->a, i + 3)); }
    else { s.ku.u = standard(e, s.ku.p, nu); s.kv.u = standard(e, s.kv.p, nv); }
    s.ku.check(nu); s.kv.check(nv);
    if (const Part* t = part(e, "RATIONAL_B_SPLINE_SURFACE")) {
      const auto& l = at(t->a, 0).v;
      if (l.size() != nu) throw Bad(tr("ugyldige vekter"));
      for (size_t i = 0; i < nu; i++) { if (l[i].v.size() != nv) throw Bad(tr("ugyldige vekter")); for (size_t j = 0; j < nv; j++) weight(s.c[i * nv + j], num(l[i].v[j])); }
    }
    s.prepare();
    return s;
  }
};

/* ---------- Kanter ---------- */
// vinkelsteg for en bue. Svært store radier får slakkere toleranse, så en feil i filen ikke gir millioner av punkter
double stepFor(double R, double tol) { return std::min(12 * PI / 180, 2 * std::acos(std::max(0.0, 1 - std::max(tol / std::max(R, 1e-9), 1e-5)))); }

// punktene langs en EDGE_CURVE fra første til andre hjørne
std::vector<P3> edgePoints(const Geo& g, int64_t id, double tol, bool fine) {
  const Ent e = g.f.get(id);
  const Part* p = part(e, "EDGE_CURVE");
  if (!p) throw Bad(tr("ventet kant"));
  auto vtx = [&](const Val& v) { const Ent q = g.f.get(v); const Part* w = part(q, "VERTEX_POINT"); if (!w) throw Bad(tr("ventet hjørne")); return g.pnt(at(w->a, 1)); };
  P3 A = vtx(at(p->a, 1)), B = vtx(at(p->a, 2));
  const bool same = ref(p->a[1]) == ref(p->a[2]) || A == B, rev = !yes(at(p->a, 4));
  const Curve c = g.curve(at(p->a, 3));
  if (c.k == Curve::LINE) {
    const int n = fine ? 8 : 1;
    std::vector<P3> o;
    for (int i = 0; i <= n; i++) o.push_back(i == 0 ? A : i == n ? B : A + (B - A) * ((double)i / n));
    return o;
  }
  if (rev) std::swap(A, B);
  double ta = c.project(A), tb = c.project(B);
  const double T = c.period();
  if (T > 0) {
    if (c.k == Curve::BSP) { if (ta >= c.t1 - 1e-12 * T) ta = c.t0; }
    if (same) tb = ta + T;
    else {
      while (tb < ta) tb += T;
      while (tb > ta + T) tb -= T;
      // hjørner som nesten faller sammen: en bitte liten kant, ikke en hel runde
      if (ta + T - tb < 1e-4 * T && len(A - B) < 1e-4) { tb = ta; }
    }
  } else if (same && c.k == Curve::BSP) { ta = c.t0; tb = c.t1; }
  std::vector<double> t{ta};
  if (c.k == Curve::ELL) {
    const int n = std::max(1, std::min(20000, (int)std::ceil((tb - ta) / stepFor(std::max(c.a, c.b), tol) - 1e-9)));
    for (int i = 1; i <= n; i++) t.push_back(ta + (tb - ta) * i / n);
  } else {
    // skjøtene først, så halveres hver del til den er rett nok
    std::vector<double> k{ta};
    if (c.k == Curve::BSP) {
      std::vector<double> q;
      for (double u : c.kn.u) for (int m = 0; m <= (T > 0 ? 1 : 0); m++) { const double w = u + m * T; if (w > std::min(ta, tb) && w < std::max(ta, tb)) q.push_back(w); }
      std::sort(q.begin(), q.end());
      if (tb < ta) std::reverse(q.begin(), q.end());
      const double mn = 1e-9 * std::fabs(tb - ta);
      for (double w : q) if (std::fabs(w - k.back()) > mn && std::fabs(tb - w) > mn) k.push_back(w);
    }
    k.push_back(tb);
    const int parts = k.size() < 5 ? 4 : 2;
    std::function<void(double, double, const P3&, const P3&, int)> sub = [&](double a, double b, const P3& pa, const P3& pb, int d) {
      double err = 0;
      const P3 l = pb - pa;
      const double L2 = dot(l, l);
      for (double s : {0.25, 0.5, 0.75}) { const P3 q = c.eval(a + (b - a) * s) - pa; const double h = L2 > 0 ? std::max(0.0, std::min(1.0, dot(q, l) / L2)) : 0; err = std::max(err, len(q - l * h)); }
      P3 d0, d1;
      c.eval(a + (b - a) * 1e-6, &d0); c.eval(b - (b - a) * 1e-6, &d1);
      const bool bent = dot(unit(d0), unit(d1)) < std::cos(15 * PI / 180) && L2 > tol * tol * 4;
      if (d < 14 && (err > tol || (bent && err > tol * 0.05))) { const double m = (a + b) / 2; const P3 pm = c.eval(m); sub(a, m, pa, pm, d + 1); sub(m, b, pm, pb, d + 1); } else t.push_back(b);
    };
    for (size_t i = 0; i + 1 < k.size(); i++) for (int j = 0; j < parts; j++) {
      const double a = k[i] + (k[i + 1] - k[i]) * j / parts, b = j + 1 == parts ? k[i + 1] : k[i] + (k[i + 1] - k[i]) * (j + 1) / parts;
      sub(a, b, c.eval(a), c.eval(b), 0);
    }
  }
  std::vector<P3> o;
  for (size_t i = 0; i < t.size(); i++) o.push_back(i == 0 ? A : i + 1 == t.size() ? B : c.eval(t[i]));
  if (rev) std::reverse(o.begin(), o.end());
  return o;
}

/* ---------- Flater til trekanter ---------- */
struct Face {
  int64_t id;
  Unit un;
  bool back = false;    // ORIENTED_FACE .F.: flaten brukes med baksiden ut
  bool turned = false;  // kantene går motsatt vei av det de skal
  std::vector<P3> tri;
  bool bad = false;
  double tol = 0;  // avviket flaten ble delt med
};
using EdgeMap = std::unordered_map<int64_t, std::vector<P3>>;

struct Mesher {
  Surf& s;
  bool same;  // normalen til flaten peker ut av legemet
  double tol;
  bool left;  // flaten ligger til venstre for kantene i (u, v)
  Mesher(Surf& f, bool sm, bool turned, double t) : s(f), same(sm), tol(t), left(sm != turned) {}
  static constexpr int64_t G = (int64_t)1 << 26;
  double us = 0, vs = 0, kx = 1, ky = 1;
  int64_t W = 0, Hh = 0;  // størrelsen på rektangelet
  std::unique_ptr<Cdt> m;
  bool full = false;  // ikke ferdig delt: flaten må deles på nytt med slakkere toleranse
  std::vector<P3> pos;
  double uOf(int64_t X) const { return us + X / kx; }
  double vOf(int64_t Y) const { return vs + Y / ky; }
  P3 on(int64_t X, int64_t Y) const { return s.eval(uOf(X), vOf(Y)); }

  int vert(int64_t X, int64_t Y, const P3* p) {
    int r = -1;
    // punkter på en periodisk vegg finnes på begge sider
    const bool wx = s.Pu > 0 && (X == 0 || X == W), wy = s.Pv > 0 && (Y == 0 || Y == Hh);
    const P3 q = p ? *p : on(X, Y);
    for (int a = 0; a <= (wx ? 1 : 0); a++) for (int b = 0; b <= (wy ? 1 : 0); b++) {
      const int64_t x = a ? W - X : X, y = b ? Hh - Y : Y;
      const size_t n = m->p.size();
      const int i = m->insert(x, y);
      if (i < 0) throw Bad(tr("punkt utenfor flaten"));
      if (m->p.size() > n) pos.push_back(q); else if (p) pos[(size_t)i] = q;
      if (!a && !b) r = i;
    }
    return r;
  }
  struct Seg { int64_t x0, y0, x1, y1; P3 a, b; };
  std::vector<Seg> segs;
  // Del kanten der den krysser en periodisk vegg, og flytt delene inn i rektangelet
  void put(Seg g, int depth = 0) {
    if (depth > 12) throw Bad(tr("kanten går for mange ganger rundt"));
    for (int d = 0; d < 2; d++) {
      if (!((d ? s.Pv : s.Pu) > 0)) continue;
      const int64_t L = d ? Hh : W;
      int64_t &a = d ? g.y0 : g.x0, &b = d ? g.y1 : g.x1;
      int64_t mn = std::min(a, b), mx = std::max(a, b);
      while (mx <= 0 && mn < 0) { a += L; b += L; mn += L; mx += L; }
      while (mn >= L && mx > L) { a -= L; b -= L; mn -= L; mx -= L; }
      if (mn < 0 || mx > L) {
        const int64_t w = mn < 0 ? 0 : L;
        const double f = (double)(w - a) / (double)(b - a);
        const P3 c = g.a + (g.b - g.a) * f;
        Seg h = g, k = g;
        const int64_t o = d ? g.x0 + std::llround((g.x1 - g.x0) * f) : g.y0 + std::llround((g.y1 - g.y0) * f);
        (d ? h.y1 : h.x1) = w; (d ? h.x1 : h.y1) = o; h.b = c;
        (d ? k.y0 : k.x0) = w; (d ? k.x0 : k.y0) = o; k.a = c;
        put(h, depth + 1); put(k, depth + 1);
        return;
      }
    }
    if (g.x0 != g.x1 || g.y0 != g.y1) segs.push_back(g);
  }

  // Største parametersteg som holder toleransen for en fri flate
  void freeSteps(double a0, double a1, double b0, double b1, double& du, double& dv) const {
    const int N = 10;
    const double hu = (a1 - a0) / N, hv = (b1 - b0) / N;
    double cu = 0, cv = 0;
    std::vector<P3> g;
    for (int i = 0; i <= N; i++) for (int j = 0; j <= N; j++) g.push_back(s.eval(a0 + hu * i, b0 + hv * j));
    auto bend = [](const P3& a, const P3& b, const P3& c) { const P3 l = c - a, q = b - a; const double L = dot(l, l); return L > 0 ? len(q - l * (dot(q, l) / L)) : len(q); };
    for (int i = 0; i <= N; i++) for (int j = 0; j <= N; j++) {
      auto at = [&](int x, int y) -> const P3& { return g[(size_t)x * (N + 1) + (size_t)y]; };
      if (i && i < N) cu = std::max(cu, bend(at(i - 1, j), at(i, j), at(i + 1, j)));
      if (j && j < N) cv = std::max(cv, bend(at(i, j - 1), at(i, j), at(i, j + 1)));
    }
    // pilhøyden over to steg er fire ganger høyden over ett
    auto st = [&](double c, double h, double w) { return std::max(w / 150, std::min(w, 1.4 * h * std::sqrt(tol / std::max(c, 1e-12)))); };
    du = st(cu, hu, a1 - a0); dv = st(cv, hv, b1 - b0);
  }

  void run(const std::vector<std::vector<P3>>& chains, bool apex, std::vector<P3>& out) {
    struct Q { P3 p; double u, v; int w; };
    std::vector<std::vector<Q>> ch;
    // kula kan ha aksen hvor som helst: legg polene langt fra alle kanter
    if (s.k == Surf::SPH) {
      double best = -1;
      P3 bz = s.z;
      const double q = 0.57735, h = 0.70711;
      const P3 cand[] = {s.z, s.x, s.y, {q, q, q}, {q, q, -q}, {q, -q, q}, {-q, q, q}, {h, h, 0}, {h, -h, 0}, {h, 0, h}, {h, 0, -h}, {0, h, h}, {0, h, -h}, {0.36, 0.48, 0.8}, {-0.48, 0.8, 0.36}, {0.8, 0.36, -0.48}};
      for (auto& z : cand) {
        double mn = 1;
        for (auto& c : chains) for (auto& p : c) mn = std::min(mn, 1 - std::fabs(dot(unit(p - s.o), unit(z))));
        if (mn > best + 1e-9) { best = mn; bz = unit(z); }
      }
      s.z = bz; s.x = perp(bz); s.y = cross(s.z, s.x);
    }
    double umin = INF, umax = -INF, vmin = INF, vmax = -INF, rmax = 0;
    std::map<P3, Q> seen;  // samme punkt skal alltid få samme (u, v), ellers blir ikke kantløkkene lukket
    int below = 0, above = 0;
    for (auto& c : chains) {
      std::vector<Q> o;
      for (auto& p : c) {
        if (!o.empty() && o.back().p == p) continue;
        auto it = seen.find(p);
        if (it == seen.end()) {
          Q q{p, 0, 0, -1};
          const double hint[2] = {o.empty() ? 0 : o.back().u, o.empty() ? 0 : o.back().v};
          s.project(p, o.empty() ? nullptr : hint, q.u, q.v, q.w);
          if (!std::isfinite(q.u) || !std::isfinite(q.v)) throw Bad(tr("punktet kunne ikke plasseres"));
          if (s.k == Surf::CONE) { (s.R + q.v * s.ta < 0 ? below : above)++; if (q.w >= 0) apex = true; }
          it = seen.emplace(p, q).first;
        }
        o.push_back(it->second);
        const Q& q = o.back();
        if (q.w != 0 && q.w != 1) { umin = std::min(umin, q.u); umax = std::max(umax, q.u); }
        if (q.w != 2 && q.w != 3) { vmin = std::min(vmin, q.v); vmax = std::max(vmax, q.v); }
        rmax = std::max(rmax, s.k == Surf::CONE ? std::fabs(s.R + q.v * s.ta) : 0);
      }
      // en pol har ingen egen vinkel: den får vinkelen til nabopunktet
      for (int d = 0; d < 2; d++) for (size_t i = 0; i < o.size(); i++) {
        Q& q = o[d ? o.size() - 1 - i : i];
        if (q.w < 0 || q.w >= 4) continue;
        const size_t me = d ? o.size() - 1 - i : i;
        const bool has = d ? me + 1 < o.size() : me > 0;
        if (!has) continue;
        const Q& n = o[d ? me + 1 : me - 1];
        if (n.w >= 0) continue;
        if (q.w < 2) q.v = n.v; else q.u = n.u;
        if (me > 0 && me + 1 < o.size() && !d) continue;
        q.w += 4;  // ferdig plassert
      }
      if (o.size() > 1) ch.push_back(std::move(o));
    }
    bool whole = ch.empty();
    if (whole && !(s.pole[2] && s.pole[3]) && !(s.Pu > 0 && s.Pv > 0)) throw Bad(tr("flaten mangler kanter"));

    // kjegle: går flaten rundt spissen, er spissen en vegg
    int sgn = 1;
    bool wall[4];
    std::copy(s.pole, s.pole + 4, wall);
    if (s.k == Surf::CONE) {
      sgn = below > above ? -1 : 1;
      double turn = 0;
      for (auto& c : ch) for (size_t i = 0; i + 1 < c.size(); i++) if (c[i].w < 0 && c[i + 1].w < 0) turn += std::remainder(c[i + 1].u - c[i].u, 2 * PI);
      if (std::fabs(turn) > PI) apex = true;
      const bool low = (sgn > 0) == (s.ta > 0);  // spissen ligger i enden med lavest v
      if (apex) { const double va = -s.R / s.ta; if (low) { wall[2] = true; s.v0 = va; } else { wall[3] = true; s.v1 = va; } }
    }
    {
      P3 lo{INF, INF, INF}, hi{-INF, -INF, -INF};
      for (auto& c : ch) for (auto& q : c) for (int k = 0; k < 3; k++) { lo[(size_t)k] = std::min(lo[(size_t)k], q.p[(size_t)k]); hi[(size_t)k] = std::max(hi[(size_t)k], q.p[(size_t)k]); }
      double ext = ch.empty() ? 0 : len(hi - lo);
      if (s.k == Surf::SPH || s.k == Surf::TOR || s.k == Surf::CYL) ext = std::max(ext, s.R + s.r);
      tol = std::max(tol, 1e-5 * ext);
    }
    // steg i u og v
    double du, dv;
    const bool ext = s.k == Surf::EXT && s.g.k != Curve::BSP;
    if (vmin > vmax) { vmin = std::max(s.v0, -1e6); vmax = std::min(s.v1, 1e6); }
    if (umin > umax) { umin = std::max(s.u0, -1e6); umax = std::min(s.u1, 1e6); }
    switch (s.k) {
      case Surf::PLANE: du = dv = std::max(1e-6, std::max(umax - umin, vmax - vmin)); break;
      case Surf::CYL: du = stepFor(s.R, tol); dv = std::max(du * s.R, std::min((vmax - vmin) / 2, 10 * du * s.R)); break;
      case Surf::CONE: du = stepFor(rmax, tol); dv = std::max(du * rmax, std::min((vmax - vmin) / 2, 10 * du * rmax)); break;
      case Surf::SPH: du = dv = stepFor(s.R, tol) * 0.7; break;
      case Surf::TOR: du = stepFor(s.R + s.r, tol) * 0.7; dv = stepFor(s.r, tol) * 0.7; break;
      default: {
        double a0 = umin, a1 = umax, b0 = vmin, b1 = vmax;
        if (s.Pu > 0) { a0 = s.u0; a1 = s.u1; }
        if (s.Pv > 0) { b0 = s.v0; b1 = s.v1; }
        if (wall[0]) a0 = s.u0;
        if (wall[1]) a1 = s.u1;
        if (wall[2]) b0 = s.v0;
        if (wall[3]) b1 = s.v1;
        if (!(a1 > a0)) a1 = a0 + 1e-6;
        if (!(b1 > b0)) b1 = b0 + 1e-6;
        freeSteps(a0, a1, b0, b1, du, dv);
      }
    }
    // rektangelet. Snittet i en periodisk retning legges der flest punkter ligger, så det treffer hjørner
    auto popular = [&](double T, double org, bool v) {
      std::map<int64_t, int> n;
      for (auto& c : ch) for (auto& q : c) if (q.w < 0) { const double a = (v ? q.v : q.u) - org; n[(int64_t)std::llround((a - std::floor(a / T) * T) / T * 1e8) % 100000000]++; }
      int64_t b = 0; int bn = 0;
      for (auto& k : n) if (k.second > bn) { bn = k.second; b = k.first; }
      // nøyaktig verdi fra et av punktene
      for (auto& c : ch) for (auto& q : c) if (q.w < 0) { const double a = (v ? q.v : q.u) - org, r = a - std::floor(a / T) * T; if ((int64_t)std::llround(r / T * 1e8) % 100000000 == b) return org + r; }
      return org;
    };
    double ulen, vlen;
    if (s.Pu > 0) { us = popular(s.Pu, s.u0 > -1e200 ? s.u0 : 0, false); ulen = s.Pu; }
    else { const double a = wall[0] ? s.u0 : umin, b = wall[1] ? s.u1 : umax, mg = std::max((b - a) * 0.05, 1e-6 * du); us = wall[0] ? a : a - mg; ulen = (wall[1] ? b : b + mg) - us; }
    if (s.Pv > 0) { vs = popular(s.Pv, s.v0 > -1e200 ? s.v0 : 0, true); vlen = s.Pv; }
    else { const double a = wall[2] ? s.v0 : vmin, b = wall[3] ? s.v1 : vmax, mg = std::max((b - a) * 0.05, 1e-6 * dv); vs = wall[2] ? a : a - mg; vlen = (wall[3] ? b : b + mg) - vs; }
    if (!(ulen > 0) || !(vlen > 0)) throw Bad(tr("flaten har ingen utstrekning"));
    const double S = (double)G / std::max(ulen / du, vlen / dv);
    W = std::max<int64_t>(16, std::llround(ulen / du * S)); Hh = std::max<int64_t>(16, std::llround(vlen / dv * S));
    kx = W / ulen; ky = Hh / vlen;

    // kantene som heltall
    auto X = [&](double u) { int64_t x; if (s.Pu > 0) { const double a = u - us; x = std::llround((a - std::floor(a / ulen) * ulen) * kx); if (x >= W) x = 0; } else x = std::max<int64_t>(0, std::min<int64_t>(W, std::llround((u - us) * kx))); return x; };
    auto Y = [&](double v) { int64_t y; if (s.Pv > 0) { const double a = v - vs; y = std::llround((a - std::floor(a / vlen) * vlen) * ky); if (y >= Hh) y = 0; } else y = std::max<int64_t>(0, std::min<int64_t>(Hh, std::llround((v - vs) * ky))); return y; };
    for (auto& c : ch) for (size_t i = 0; i + 1 < c.size(); i++) {
      Q a = c[i], b = c[i + 1];
      if (a.w >= 0 && b.w >= 0) continue;
      if (a.w >= 0) { if (a.w % 4 < 2) a.v = b.v; else a.u = b.u; }
      if (b.w >= 0) { if (b.w % 4 < 2) b.v = a.v; else b.u = a.u; }
      Seg g{X(a.u), Y(a.v), X(b.u), Y(b.v), a.p, b.p};
      auto near = [](int64_t from, int64_t to, double want, int64_t L) { int64_t d = to - from; d += std::llround((want - (double)d) / (double)L) * L; return from + d; };
      if (s.Pu > 0) g.x1 = near(g.x0, g.x1, std::remainder(b.u - a.u, s.Pu) * kx, W);
      if (s.Pv > 0) g.y1 = near(g.y0, g.y1, std::remainder(b.v - a.v, s.Pv) * ky, Hh);
      put(g);
    }

    m = std::make_unique<Cdt>(W, Hh);
    pos.clear();
    for (int i = 0; i < 4; i++) pos.push_back(on(m->p[(size_t)i].x, m->p[(size_t)i].y));
    std::vector<std::pair<int, int>> ends;
    for (auto& g : segs) { const int a = vert(g.x0, g.y0, &g.a), b = vert(g.x1, g.y1, &g.b); ends.push_back({a, b}); }
    bool clean = true;
    const bool px = s.Pu > 0, py = s.Pv > 0;
    for (size_t i = 0; i < segs.size(); i++) {
      if (ends[i].first == ends[i].second) continue;
      clean = m->segment(ends[i].first, ends[i].second) && clean;
      // en kant langs snittet ligger på begge sider
      const Seg& g = segs[i];
      if ((px && g.x0 == g.x1 && (g.x0 == 0 || g.x0 == W)) || (py && g.y0 == g.y1 && (g.y0 == 0 || g.y0 == Hh))) {
        const bool x = px && g.x0 == g.x1 && (g.x0 == 0 || g.x0 == W);
        const int a = m->insert(x ? W - g.x0 : g.x0, x ? g.y0 : Hh - g.y0), b = m->insert(x ? W - g.x1 : g.x1, x ? g.y1 : Hh - g.y1);
        if (a != b) clean = m->segment(a, b) && clean;
      }
    }

    // innenfor eller utenfor: skifter side for hver kant som krysses
    const size_t nt = m->t.size();
    std::vector<int> lab(nt, -1);
    if (clean) {
      std::vector<int> st{0};
      lab[0] = 0;
      while (!st.empty() && clean) {
        const int c = st.back();
        st.pop_back();
        for (int k = 0; k < 3; k++) {
          const int n = m->t[(size_t)c].n[k];
          if (n < 0) continue;
          const int w = lab[(size_t)c] ^ (m->t[(size_t)c].par[k] ? 1 : 0);
          if (lab[(size_t)n] < 0) { lab[(size_t)n] = w; st.push_back(n); } else if (lab[(size_t)n] != w) clean = false;
        }
      }
    }
    if (!clean) {
      // kanter som krysser hverandre: tell kryssinger rett nedover fra midten av hver trekant
      for (size_t i = 0; i < nt; i++) {
        const auto& t = m->t[i];
        double cx = 0, cy = 0;
        for (int k : t.v) { cx += m->p[(size_t)k].x / 3.0; cy += m->p[(size_t)k].y / 3.0; }
        int n = 0;
        for (auto& g : segs) if ((g.x0 > cx) != (g.x1 > cx) && g.y0 + (double)(g.y1 - g.y0) * (cx - g.x0) / (double)(g.x1 - g.x0) < cy) n++;
        lab[i] = n & 1;
      }
    }
    // hvilken side er flaten? Utenfor en åpen ytterkant er det aldri flate. Ellers ligger flaten til venstre for kantene
    double vote = 0;
    const bool openEdge[4] = {!px && !wall[0], !px && !wall[1], !py && !wall[2], !py && !wall[3]};
    const bool hasOpen = openEdge[0] || openEdge[1] || openEdge[2] || openEdge[3];
    if (hasOpen) {
      for (size_t i = 0; i < nt; i++) for (int k = 0; k < 3; k++) if (m->t[i].n[k] < 0) {
        const auto &a = m->p[(size_t)m->t[i].v[(k + 1) % 3]], &b = m->p[(size_t)m->t[i].v[(k + 2) % 3]];
        const int e = a.x == b.x ? (a.x == 0 ? 0 : 1) : (a.y == 0 ? 2 : 3);
        if (openEdge[e]) vote += (lab[i] ? -1 : 1) * std::hypot((double)(a.x - b.x), (double)(a.y - b.y));
      }
    } else for (auto& d : m->dir) {
      int k;
      const int a = m->find(d.first, d.second, k), b = m->find(d.second, d.first, k);
      const double l = len(pos[(size_t)d.first] - pos[(size_t)d.second]) * (left ? 1 : -1);
      if (a >= 0 && b >= 0 && lab[(size_t)a] == lab[(size_t)b]) continue;
      if (a >= 0) vote += lab[(size_t)a] ? l : -l;
      if (b >= 0) vote += lab[(size_t)b] ? -l : l;
    }
    // kanter som bare er skjøter, deler ikke flaten: da er hele flaten med
    if (!hasOpen && std::count(lab.begin(), lab.end(), lab[0]) == (long)nt) whole = true;
    const int inside = whole ? lab[0] : vote >= 0 ? 1 : 0;
    size_t cnt = 0;
    for (size_t i = 0; i < nt; i++) { m->t[i].in = lab[i] == inside; cnt += m->t[i].in; }
    if (!cnt) throw Bad(tr("flaten ble tom"));

    refine(du, dv, wall, ext);
    for (auto& t : m->t) {
      if (!t.in) continue;
      const P3 &a = pos[(size_t)t.v[0]], &b = pos[(size_t)t.v[same ? 1 : 2]], &c = pos[(size_t)t.v[same ? 2 : 1]];
      if (a == b || b == c || c == a) continue;
      out.push_back(a); out.push_back(b); out.push_back(c);
    }
    if (out.empty()) throw Bad(tr("flaten ble tom"));
  }

  void refine(double du, double dv, const bool* wall, bool ruled) {
    if (s.k == Surf::PLANE) return;
    const size_t MAXV = 150000;
    // punkter langs en pol, så trekantene samler seg i den
    for (int q = 0; q < 4; q++) if (wall[q]) {
      const double st = q < 2 ? dv * ky : du * kx;
      const int64_t L = q < 2 ? Hh : W;
      const int n = std::max(1, std::min(2000, (int)std::ceil(L / st - 1e-6)));
      for (int i = 0; i <= n; i++) { const int64_t w = L * i / n, e = q & 1 ? (q < 2 ? W : Hh) : 0; vert(q < 2 ? e : w, q < 2 ? w : e, nullptr); }
      // hjørner på veggen skal være selve polen, også når de kom fra en kant
    }
    // rutenett for flater som krummer i begge retninger
    if (s.k != Surf::CYL && s.k != Surf::CONE && !ruled) {
      const int nx = std::max(1, std::min(720, (int)std::ceil(W / (du * kx) - 1e-6))), ny = std::max(1, std::min(720, (int)std::ceil(Hh / (dv * ky) - 1e-6)));
      const double rx = du * kx, ry = dv * ky;
      for (int i = 0; i <= nx; i++) for (int j = 0; j <= ny; j++) {
        const int64_t x = W * i / nx, y = Hh * j / ny;
        if ((!(s.Pu > 0) && (i == 0 || i == nx)) || (!(s.Pv > 0) && (j == 0 || j == ny))) continue;
        int e;
        const int c = m->locate(x, y, e);
        if (c < 0 || e >= 0 || !m->t[(size_t)c].in) { if (c < 0 || !(e >= 0 && e < 3 && m->t[(size_t)c].n[e] < 0 && m->t[(size_t)c].in && !m->t[(size_t)c].con[e])) continue; }
        bool close = false;
        for (int k : m->t[(size_t)c].v) close = close || std::hypot((m->p[(size_t)k].x - x) / rx, (m->p[(size_t)k].y - y) / ry) < 0.4;
        if (!close && m->p.size() < MAXV) vert(x, y, nullptr);
      }
    }
    // del der trekantene ligger for langt fra flaten
    struct New { int64_t x, y; int by; };  // by: et hjørne like ved
    std::vector<New> add;
    for (int pass = 0; pass < 14 && m->p.size() < MAXV; pass++) {
      add.clear();
      for (size_t i = 0; i < m->t.size(); i++) {
        const auto& t = m->t[i];
        if (!t.in) continue;
        const P3 &a = pos[(size_t)t.v[0]], &b = pos[(size_t)t.v[1]], &c = pos[(size_t)t.v[2]];
        bool edge = false;
        for (int k = 0; k < 3; k++) {
          const int e0 = t.v[(k + 1) % 3], e1 = t.v[(k + 2) % 3];
          if (t.con[k] || (t.n[k] >= 0 && e0 > e1)) { continue; }
          const auto &q0 = m->p[(size_t)e0], &q1 = m->p[(size_t)e1];
          if (std::max(std::llabs(q0.x - q1.x), std::llabs(q0.y - q1.y)) < 8) continue;
          const int64_t x = (q0.x + q1.x) / 2, y = (q0.y + q1.y) / 2;
          if ((wall[0] && x == 0) || (wall[1] && x == W) || (wall[2] && y == 0) || (wall[3] && y == Hh)) continue;
          const P3 q = on(x, y) - pos[(size_t)e0], l = pos[(size_t)e1] - pos[(size_t)e0];
          const double L = dot(l, l), h = L > 0 ? std::max(0.0, std::min(1.0, dot(q, l) / L)) : 0;
          if (len(q - l * h) > tol) { add.push_back({x, y, e0}); edge = true; }
        }
        if (edge || a == b || b == c || c == a) continue;
        const int64_t x = (m->p[(size_t)t.v[0]].x + m->p[(size_t)t.v[1]].x + m->p[(size_t)t.v[2]].x) / 3, y = (m->p[(size_t)t.v[0]].y + m->p[(size_t)t.v[1]].y + m->p[(size_t)t.v[2]].y) / 3;
        const P3 n = cross(b - a, c - a);
        const double l = len(n);
        if (l > 1e-12 && std::fabs(dot(on(x, y) - a, n)) / l > 2 * tol) add.push_back({x, y, t.v[0]});
      }
      if (add.empty()) break;
      for (auto& q : add) { if (m->p.size() >= MAXV) break; m->startAt(q.by); vert(q.x, q.y, nullptr); }
    }
    full = m->p.size() >= MAXV;
  }
};

// Der kurven i en rotasjonsflate krysser aksen. e: fra aksen, i planet til kurven. x(t) er avstanden fra aksen den veien
std::vector<double> crossings(const Curve& g, const P3& axis, const P3& e) {
  const double o = dot(g.o - axis, e), A = dot(g.x, e), B = dot(g.y, e), C = g.a * A, D = (g.k == Curve::PAR ? 2 * g.a : g.b) * B;
  auto x = [&](double t) { return dot(g.eval(t) - axis, e); };
  std::vector<double> r;
  auto roots = [&](double a, double b, double c) {  // a·t² + b·t + c = 0
    if (std::fabs(a) < 1e-12 * (std::fabs(b) + std::fabs(c))) { if (b != 0) r.push_back(-c / b); return; }
    const double d = b * b - 4 * a * c;
    if (d >= 0) for (int s : {-1, 1}) r.push_back((-b + s * std::sqrt(d)) / (2 * a));
  };
  switch (g.k) {
    case Curve::LINE: if (std::fabs(A) > 1e-9) r.push_back(-o / A); break;
    case Curve::ELL: { const double q = std::hypot(C, D), f = std::atan2(D, C), w = std::acos(std::max(-1.0, std::min(1.0, -o / q))); if (std::fabs(o) < q + 1e-5) r = {f - w, f + w}; break; }
    case Curve::PAR: roots(C, D, o); break;
    case Curve::HYP: roots((C + D) / 2, o, (C - D) / 2); r.erase(std::remove_if(r.begin(), r.end(), [](double w) { return !(w > 0); }), r.end()); for (double& w : r) w = std::log(w); break;
    case Curve::BSP: {
      const int N = std::max(64, std::min(4000, g.kn.n() * 8));
      for (double t : {g.t0, g.t1}) if (std::fabs(x(t)) < 1e-5 && (t == g.t0 || !g.closed)) r.push_back(t);
      for (int i = 0; i < N; i++) {
        double a = g.t0 + (g.t1 - g.t0) * i / N, b = g.t0 + (g.t1 - g.t0) * (i + 1) / N;
        const bool up = x(b) > 0;
        if ((x(a) > 0) == up || (!i && std::fabs(x(a)) < 1e-5) || (i == N - 1 && std::fabs(x(b)) < 1e-5)) continue;
        for (int k = 0; k < 60; k++) { const double m = (a + b) / 2; ((x(m) > 0) == up ? b : a) = m; }
        r.push_back(b);
      }
    }
  }
  std::sort(r.begin(), r.end());
  // en kurve som bare så vidt tar borti aksen, gjør det ett sted
  for (size_t i = 1; i < r.size();) if (const double m = (r[i - 1] + r[i]) / 2; std::fabs(x(m)) < 1e-5) { r[i - 1] = m; r.erase(r.begin() + (long)i); } else i++;
  return r;
}

// Rotasjonsflate der kurven går gjennom aksen (ellipse-, parabel- og ogivnese): punktet på aksen er en pol, og bare
// den ene siden av kurven brukes. Ellers finnes hvert punkt to ganger, som (u, v) og (u + 180°, speilet v), også når det er
// et hull der aksen går. Normalen er motsatt på de to sidene, så siden velges etter hvilken vei kantene går. left: som i Mesher
void axisPoles(Surf& s, const std::vector<std::vector<P3>>& ch, const std::vector<P3>& tip, bool left) {
  if (s.pole[2] || s.pole[3] || s.off != 0) return;
  const Curve& g = s.g;
  const bool part = g.k == Curve::BSP;
  auto out = [&](const P3& p) { const P3 q = p - s.o; return q - s.z * dot(q, s.z); };  // fra aksen til punktet
  auto at = [&](double k) { return g.eval(part ? g.t0 + (g.t1 - g.t0) * k : k * 3 - 1); };
  P3 e{};
  for (double k : {0.43, 0.7, 1.0, 0.1}) if (const P3 r = out(at(k)); len(r) > 1e-6) { e = unit(r); break; }
  for (double k : {0.37, 0.63, 0.9, 0.0}) if (std::fabs(dot(at(k) - s.o, cross(s.z, e))) > 1e-5) return;  // kurven ligger ikke i et plan gjennom aksen
  struct Pt { P3 p; double rho, du; };  // du: vinkelen rundt aksen fra punktet før
  std::vector<Pt> pt;
  double turn = 0;
  for (auto& c : ch) for (size_t i = 0; i < c.size(); i++) {
    const P3 b = out(c[i]);
    Pt q{c[i], len(b), 0};
    if (i && q.rho >= 1e-5 && pt.back().rho >= 1e-5) { const P3 a = out(c[i - 1]); q.du = std::atan2(dot(cross(a, b), s.z), dot(a, b)); }
    turn += q.du;
    pt.push_back(q);
  }
  for (auto& p : tip) pt.push_back({p, len(out(p)), 0});
  const bool cap = std::fabs(turn) > PI && std::none_of(pt.begin(), pt.end(), [](const Pt& q) { return q.rho < 1e-5; });  // aksen er med, men filen sier ikke hvor
  const std::vector<double> x = crossings(g, s.o, e);
  const double T = g.period();
  double v0 = 0, v1 = 0; bool p0 = false, p1 = false; int best = -1, fit = 0;
  for (size_t i = 0; i < x.size() + (T > 0 ? 0 : 1) && !x.empty(); i++) {
    // kurven mellom to kryss ligger på samme side av aksen
    const double lo = T > 0 ? x[i] : i ? x[i - 1] : part ? g.t0 : -INF, hi = T > 0 ? (i + 1 < x.size() ? x[i + 1] : x[0] + T) : i < x.size() ? x[i] : part ? g.t1 : INF;
    const bool fl = lo > -INF, fh = hi < INF;
    const double mid = fl && fh ? (lo + hi) / 2 : fl ? lo + 1 : hi - 1, sg = dot(g.eval(mid) - s.o, e) < 0 ? -1 : 1;
    double a = INF, b = -INF, sum = 0, last = 0; int hit = 0; bool ok = hi > lo, pl = ch.empty() && fl && fh, ph = pl;
    for (auto& q : pt) {
      if (!ok) break;
      if (q.rho < 1e-5) {
        const double dl = fl ? len(g.eval(lo) - q.p) : INF, dh = fh ? len(g.eval(hi) - q.p) : INF;
        ok = std::min(dl, dh) < 1e-3; (dl < dh ? pl : ph) = true;
        continue;
      }
      const P3 w = s.o + s.z * dot(q.p - s.o, s.z) + e * (sg * q.rho);  // dreid inn i planet til kurven
      double t = g.project(w);
      if (T > 0) t = mid + std::remainder(t - mid, T);
      t = std::max(lo, std::min(hi, t));
      ok = len(g.eval(t) - w) < 1e-3;
      hit += len(g.eval(t) - q.p) < 1e-4 && q.rho > 1e-3;  // ligger på kurven selv: en skjøt
      sum -= (t + last) / 2 * q.du; last = t;
      a = std::min(a, t); b = std::max(b, t);
    }
    if (!ok) continue;
    // flaten skal ligge til venstre for kantene i (u, v): arealet der kantene er løkken, har riktig fortegn bare på den ene siden
    auto side = [&](bool l, bool h) {
      const double c0 = l ? lo : a, c1 = h ? hi : b, A = l && h ? 0 : sum + (l ? lo : h ? hi : 0) * turn;
      if (!(c1 > c0)) return;
      const int sure = std::fabs(A) < 1e-6 * (c1 - c0) ? 1 : (A > 0) == left ? 2 : 0;
      if (cap && sure < 2) return;
      fit++;
      if (hit + sure * 1000000 > best) { best = hit + sure * 1000000; v0 = c0; v1 = c1; p0 = l; p1 = h; }
    };
    if (!cap) side(pl, ph); else { if (fl) side(true, false); if (fh) side(false, true); }
  }
  if (cap && (fit > 1 || (!fit && g.k == Curve::ELL))) throw Bad(tr("flaten mangler kanter"));
  if (best < 0) return;
  s.v0 = v0; s.v1 = v1; s.Pv = 0; s.pole[2] = p0; s.pole[3] = p1; s.seed.clear();
  for (int j = 0; j <= 48; j++) { const double v = v0 + (v1 - v0) * j / 48; const P3 p = s.eval(0, v); s.seed.push_back({0, v, p[0], p[1], p[2]}); }
}

// need: toleransen flaten måtte ha sist. Der begynner den nå
void meshFace(const File& f, Face& F, const EdgeMap& edges, double tol, double& need) {
  const Geo g{f, F.un};
  const Ent e = f.get(F.id);
  const Part* p = nullptr;
  for (const char* n : {"ADVANCED_FACE", "FACE_SURFACE", "FACE"}) if (!p) p = part(e, n);
  if (!p) throw Bad(tr("ukjent flate"));
  const bool same = p->a.size() < 4 || yes(p->a[3]);
  std::vector<std::vector<P3>> ch;
  bool apex = false;
  std::vector<P3> tip;
  P3 nw{}, first{};
  for (auto& b : at(p->a, 1).v) {
    const Ent be = f.get(b);
    const Part* q = part(be, "FACE_OUTER_BOUND");
    if (!q) q = part(be, "FACE_BOUND");
    if (!q) throw Bad(tr("ukjent kantløkke"));
    const bool fwd = yes(at(q->a, 2));
    const Ent le = f.get(at(q->a, 1));
    if (const Part* l = part(le, "VERTEX_LOOP")) { apex = true; const Ent ve = f.get(at(l->a, 1)); if (const Part* w = part(ve, "VERTEX_POINT")) tip.push_back(g.pnt(at(w->a, 1))); continue; }
    if (const Part* l = part(le, "POLY_LOOP")) {
      std::vector<P3> c;
      for (auto& v : at(l->a, 1).v) c.push_back(g.pnt(v));
      if (c.size() < 3) continue;
      c.push_back(c[0]);
      if (!fwd) std::reverse(c.begin(), c.end());
      if (ch.empty()) { first = c[0]; for (size_t i = 0; i + 1 < c.size(); i++) nw = nw + cross(c[i] - c[0], c[i + 1] - c[0]); }
      ch.push_back(c);
      continue;
    }
    const Part* l = part(le, "EDGE_LOOP");
    if (!l) throw Bad(tr("ukjent kantløkke"));
    std::vector<std::vector<P3>> loop;
    for (auto& o : at(l->a, 1).v) {
      const Ent oe = f.get(o);
      const Part* r = part(oe, "ORIENTED_EDGE");
      if (!r) throw Bad(tr("ukjent kant"));
      auto it = edges.find(ref(at(r->a, 3)));
      if (it == edges.end() || it->second.empty()) throw Bad(tr("en kant kunne ikke leses"));
      loop.push_back(it->second);
      if (yes(at(r->a, 4)) != fwd) std::reverse(loop.back().begin(), loop.back().end());
    }
    for (auto& c : loop) ch.push_back(std::move(c));
  }
  Surf s;
  if (p->a.size() > 2 && p->a[2].k == Val::REF) s = g.surf(p->a[2]);
  else { if (!(len(nw) > 0)) throw Bad(tr("flaten har ingen utstrekning")); s.o = first; s.z = unit(nw); s.x = perp(s.z); s.y = cross(s.z, s.x); }
  if (s.k == Surf::REV) axisPoles(s, ch, tip, same != F.turned);
  for (double t = std::max(tol, need);; t *= 4) {
    Surf q = s;  // run() kan dreie aksen på en kule og sette veggen på en kjegle
    Mesher m(q, same, F.turned, t);
    F.tri.clear();
    m.run(ch, apex, F.tri);
    F.tol = need = t;
    if (!m.full || t > tol * 1000) break;
  }
  if (F.back) for (size_t i = 0; i + 2 < F.tri.size(); i += 3) std::swap(F.tri[i + 1], F.tri[i + 2]);
}

/* ---------- Sammenstillinger ---------- */
struct Xf { P3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}, o{}; P3 operator()(const P3& p) const { return o + x * p[0] + y * p[1] + z * p[2]; } };
P3 rot(const Xf& a, const P3& p) { return a.x * p[0] + a.y * p[1] + a.z * p[2]; }
Xf mul(const Xf& a, const Xf& b) { return {rot(a, b.x), rot(a, b.y), rot(a, b.z), a(b.o)}; }
Xf inverse(const Xf& a) {  // også for skalering og speiling
  const P3 c = cross(a.y, a.z);
  const double d = dot(a.x, c);
  if (std::fabs(d) < 1e-12) throw Bad(tr("ugyldig plassering"));
  const P3 r0 = c * (1 / d), r1 = cross(a.z, a.x) * (1 / d), r2 = cross(a.x, a.y) * (1 / d);
  Xf o{{r0[0], r1[0], r2[0]}, {r0[1], r1[1], r2[1]}, {r0[2], r1[2], r2[2]}, {}};
  o.o = rot(o, a.o) * -1;
  return o;
}

struct Shell {
  std::vector<std::pair<int64_t, bool>> faces;  // true: brukt med baksiden ut (ORIENTED_FACE .F.)
  Unit un; bool solid, hole; int64_t item;      // hole: hulrom i et legeme
  std::vector<Xf> at; std::vector<bool> flip;
};

class Model {
 public:
  explicit Model(const File& file) : f(file) {}
  std::vector<Shell> shells;
  bool tess = false;
  void build() {
    std::map<int64_t, int64_t> uf;  // representasjoner som er den samme
    std::function<int64_t(int64_t)> root = [&](int64_t a) { while (uf.count(a) && uf[a] != a) a = uf[a]; return a; };
    struct Edge { int64_t child; Xf t; };
    std::map<int64_t, std::vector<Edge>> kids;
    std::map<int64_t, std::vector<int64_t>> reps;  // gruppe -> representasjoner
    std::set<int64_t> isKid;
    std::map<int64_t, int64_t> prod;               // representasjon -> PRODUCT_DEFINITION
    std::vector<int64_t> all, trans;
    std::set<std::pair<int64_t, int64_t>> nauo;    // (del, sammenstilling)
    std::vector<std::pair<int64_t, int64_t>> same;
    for (auto& r : f.recs) {
      auto has = [&](const char* s) { return r.type.find(s) != std::string::npos; };
      try {
        if (r.type.empty()) {
          const Ent e = f.get(r.id);
          if (part(e, "REPRESENTATION_RELATIONSHIP_WITH_TRANSFORMATION")) trans.push_back(r.id);
          else for (auto& p : e) if (p.name.size() > 20 && p.name.compare(p.name.size() - 20, 20, "SHAPE_REPRESENTATION") == 0) { all.push_back(r.id); break; } else if (p.name == "SHAPE_REPRESENTATION") { all.push_back(r.id); break; }
        } else if (r.type == "SHAPE_REPRESENTATION_RELATIONSHIP" || r.type == "REPRESENTATION_RELATIONSHIP") { const Ent e = f.get(r.id); same.push_back({ref(at(e[0].a, 2)), ref(at(e[0].a, 3))}); }
        else if (has("SHAPE_REPRESENTATION") && !has("RELATIONSHIP") && !has("DEFINITION")) all.push_back(r.id);
        else if (r.type == "SHAPE_DEFINITION_REPRESENTATION") {
          const Ent e = f.get(r.id), d = f.get(at(e[0].a, 0));
          if (const Part* p = part(d, "PRODUCT_DEFINITION_SHAPE")) if (at(p->a, 2).k == Val::REF) prod[ref(at(e[0].a, 1))] = p->a[2].id;
        } else if (r.type == "NEXT_ASSEMBLY_USAGE_OCCURRENCE") { const Ent e = f.get(r.id); nauo.insert({ref(at(e[0].a, 4)), ref(at(e[0].a, 3))}); }
        else if (has("TESSELLATED") || has("TRIANGULATED")) tess = true;
      } catch (const Bad&) {}
    }
    for (auto& s : same) { const int64_t a = root(s.first), b = root(s.second); if (a != b) uf[a] = b; }
    for (int64_t r : all) reps[root(r)].push_back(r);
    for (int64_t id : trans) try {
      const Ent e = f.get(id);
      const Part* p = part(e, "REPRESENTATION_RELATIONSHIP");
      const Part* t = part(e, "REPRESENTATION_RELATIONSHIP_WITH_TRANSFORMATION");
      if (!p) continue;
      const int64_t a = ref(at(p->a, 2)), b = ref(at(p->a, 3));
      const Ent te = f.get(at(t->a, 0));
      const Part* i = part(te, "ITEM_DEFINED_TRANSFORMATION");
      if (!i) continue;
      const Xf A = place(at(i->a, 2), unitOf(a)), B = place(at(i->a, 3), unitOf(b));
      // vanligvis er den første delen og den andre sammenstillingen, men noen systemer skriver det omvendt
      const auto pa = prod.find(a), pb = prod.find(b);
      const bool rev = pa != prod.end() && pb != prod.end() && nauo.count({pb->second, pa->second}) && !nauo.count({pa->second, pb->second});
      const int64_t child = root(rev ? b : a), par = root(rev ? a : b);
      if (child == par) continue;
      kids[par].push_back({child, rev ? mul(A, inverse(B)) : mul(B, inverse(A))});
      isKid.insert(child);
    } catch (const Bad&) {}
    // MAPPED_ITEM peker rett på en annen representasjon
    std::map<int64_t, std::vector<Edge>> mapped;
    for (int64_t r : all) for (int64_t it : items(r)) try {
      const Ent e = f.get(it);
      const Part* p = part(e, "MAPPED_ITEM");
      if (!p) continue;
      const Ent me = f.get(at(p->a, 1));
      const Part* q = part(me, "REPRESENTATION_MAP");
      if (!q) continue;
      const int64_t c = ref(at(q->a, 1));
      mapped[root(r)].push_back({root(c), mul(place(at(p->a, 2), unitOf(r)), inverse(place(at(q->a, 0), unitOf(c))))});
      isKid.insert(root(c));
    } catch (const Bad&) {}
    size_t count = 0;
    std::set<int64_t> visited;
    std::function<void(int64_t, const Xf&, int)> walk = [&](int64_t g, const Xf& x, int depth) {
      if (depth > 40 || ++count > 200000) throw Bad(tr("sammenstillingen er for dyp eller for stor"));
      visited.insert(g);
      auto it = reps.find(g);
      if (it != reps.end()) for (int64_t r : it->second) for (int64_t q : items(r)) add(q, r, x);
      for (auto* m : {&kids, &mapped}) { auto k = m->find(g); if (k != m->end()) for (auto& e : k->second) if (reps.count(e.child)) walk(e.child, mul(x, e.t), depth + 1); }
    };
    // representasjonene som hører til et produkt eller har deler, plasseres først. Mange systemer skriver en til for
    // kontrollverdiene (volum, tyngdepunkt) med det samme legemet, og den er ikke en del til: der tas bare nye legemer med
    for (bool extra : {false, true}) {
      if (extra) placed = shells.size();
      for (auto& r : reps) if (!isKid.count(r.first)) {
        const bool own = kids.count(r.first) || mapped.count(r.first) || std::any_of(r.second.begin(), r.second.end(), [&](int64_t q) { return prod.count(q) > 0; });
        if (own != extra) walk(r.first, Xf{}, 0);
      }
    }
    if (shells.empty()) for (auto& r : f.recs) for (const char* n : {"MANIFOLD_SOLID_BREP", "BREP_WITH_VOIDS", "FACETED_BREP", "SHELL_BASED_SURFACE_MODEL"}) if (r.type == n) add(r.id, all.empty() ? 0 : all[0], Xf{});
  }

 private:
  const File& f;
  std::map<int64_t, Unit> units;
  std::map<int64_t, size_t> index;  // skall -> plass i shells
  size_t placed = 0;                // skallene før denne plassen er ferdig plassert
  std::vector<int64_t> items(int64_t rep) const {
    std::vector<int64_t> o;
    try {
      const Ent e = f.get(rep);
      const Part* p = e.size() > 1 ? part(e, "REPRESENTATION") : &e[0];
      if (p) for (auto& v : at(p->a, 1).v) if (v.k == Val::REF) o.push_back(v.id);
    } catch (const Bad&) {}
    return o;
  }
  double measure(int64_t id, bool angle, int depth) const {
    const Ent e = f.get(id);
    if (depth > 6) return 1;
    if (const Part* p = part(e, "SI_UNIT")) {
      static const std::map<std::string, double> P = {{"MILLI", 1e-3}, {"CENTI", 1e-2}, {"DECI", 1e-1}, {"MICRO", 1e-6}, {"NANO", 1e-9}, {"KILO", 1e3}, {"DECA", 10}, {"HECTO", 100}};
      const Val& v = at(p->a, p->a.size() > 2 ? 1 : 0);
      auto q = P.find(v.s);
      return (v.k == Val::ENUM && q != P.end() ? q->second : 1) * (angle ? 1 : 1000);
    }
    if (const Part* p = part(e, "CONVERSION_BASED_UNIT")) {
      const Ent m = f.get(at(p->a, 1));
      const Part* q = part(m, "MEASURE_WITH_UNIT");
      if (!q) q = &m[0];
      return num(at(q->a, 0)) * measure(ref(at(q->a, 1)), angle, depth + 1);
    }
    return angle ? 1 : 1;
  }
  Unit unitOf(int64_t rep) {
    auto it = units.find(rep);
    if (it != units.end()) return it->second;
    Unit u;
    try {
      const Ent e = f.get(rep);
      const Part* p = e.size() > 1 ? part(e, "REPRESENTATION") : &e[0];
      if (p) {
        const Ent c = f.get(at(p->a, 2));
        if (const Part* q = part(c, "GLOBAL_UNIT_ASSIGNED_CONTEXT")) for (auto& v : at(q->a, 0).v) {
          const Ent w = f.get(v);
          if (part(w, "LENGTH_UNIT")) u.len = measure(ref(v), false, 0);
          else if (part(w, "PLANE_ANGLE_UNIT")) u.ang = measure(ref(v), true, 0);
        }
      }
    } catch (const Bad&) {}
    if (!(u.len > 0) || !std::isfinite(u.len)) u.len = 1;
    if (!(u.ang > 0) || !std::isfinite(u.ang)) u.ang = 1;
    return units[rep] = u;
  }
  Xf place(const Val& v, const Unit& u) {
    const Geo g{f, u};
    const Ent e = f.get(v);
    Xf x;
    const Part* p = nullptr;
    for (const char* n : {"CARTESIAN_TRANSFORMATION_OPERATOR_3D", "CARTESIAN_TRANSFORMATION_OPERATOR"}) if (!p) p = part(e, n);
    if (!p) { g.frame(v, x.o, x.x, x.y, x.z); return x; }
    // navn, beskrivelse, akse 1, akse 2, origo, skala, akse 3
    std::vector<Val> a = p->a;
    if (e.size() == 1 && a.size() >= 7 && a[1].k != Val::REF && a[2].k != Val::NUM) a.erase(a.begin());
    x.o = g.pnt(at(a, 3));
    const Val none, &a3 = a.size() > 5 ? a[5] : none;
    x.z = a3.k == Val::REF ? g.direc(a3) : P3{0, 0, 1};
    x.x = at(a, 1).k == Val::REF ? g.direc(a[1]) : P3{1, 0, 0};
    x.x = unit(x.x - x.z * dot(x.x, x.z), {0, 0, 0});
    if (len(x.x) < 0.5) x.x = perp(x.z);
    P3 y = cross(x.z, x.x);
    if (at(a, 2).k == Val::REF && dot(g.direc(a[2]), y) < 0) y = y * -1;
    x.y = y;
    const double k = at(a, 4).k == Val::NUM ? a[4].n : 1;
    x.x = x.x * k; x.y = x.y * k; x.z = x.z * k;
    return x;
  }
  void addShell(int64_t id, int64_t item, int64_t rep, const Xf& x, bool solid, bool flip, int depth = 0, bool hole = false) {
    const Ent e = f.get(id);
    if (depth > 4) throw Bad(tr("ugyldig skall"));
    if (const Part* o = part(e, "ORIENTED_CLOSED_SHELL")) return addShell(ref(at(o->a, 2)), item, rep, x, solid, flip != !yes(at(o->a, 3)), depth + 1, hole);
    const Part* p = part(e, "CLOSED_SHELL");
    const bool closed = p != nullptr;
    if (!p) p = part(e, "OPEN_SHELL");
    if (!p) throw Bad(tr("ukjent skall"));
    auto it = index.find(id);
    if (it == index.end()) {
      Shell s;
      for (auto& v : at(p->a, 1).v) {
        const File::Rec* r = f.rec(ref(v));
        if (r && r->type == "ORIENTED_FACE") { const Ent q = f.get(v); s.faces.push_back({ref(at(q[0].a, 2)), !yes(at(q[0].a, 3))}); }
        else s.faces.push_back({ref(v), false});
      }
      s.un = unitOf(rep); s.solid = solid || closed; s.hole = hole; s.item = item;
      it = index.emplace(id, shells.size()).first;
      shells.push_back(std::move(s));
    }
    if (it->second < placed) return;
    Shell& s = shells[it->second];
    // samme skall på samme sted kan være nevnt flere ganger
    for (auto& t : s.at) if (len(t.o - x.o) < 1e-6 && len(t.x - x.x) + len(t.y - x.y) + len(t.z - x.z) < 1e-9) return;
    s.at.push_back(x); s.flip.push_back(flip);
  }
  void add(int64_t item, int64_t rep, const Xf& x) {
    try {
      const Ent e = f.get(item);
      if (const Part* p = part(e, "SHELL_BASED_SURFACE_MODEL")) { for (auto& s : at(p->a, 1).v) addShell(ref(s), item, rep, x, false, false); return; }
      const Part* p = nullptr;
      const Part* w = part(e, "BREP_WITH_VOIDS");
      for (const char* n : {"MANIFOLD_SOLID_BREP", "FACETED_BREP"}) if (!p) p = part(e, n);
      if (!p) p = w;
      if (!p) return;
      const size_t k = e.size() > 1 && p->a.size() == 1 ? 0 : 1;
      addShell(ref(at(p->a, k)), item, rep, x, true, false);
      if (w) for (auto& s : at(w->a, e.size() > 1 ? 0 : 2).v) addShell(ref(s), item, rep, x, true, false, 0, true);
    } catch (const Bad&) {}
  }
};

// To naboflater skal bruke en felles kant hver sin vei. Noen systemer skriver kantene til enkelte flater baklengs,
// og på en torus eller kule er retningen det eneste som sier hvilken side av kanten flaten ligger på.
void findTurned(std::vector<Face>& faces, const std::map<int64_t, std::vector<std::pair<int, bool>>>& uses) {
  std::vector<std::vector<std::pair<int, int>>> nb(faces.size());  // nabo, 1: samme vei (feil), -1: motsatt
  for (auto& u : uses) {
    const auto& l = u.second;
    if (l.size() != 2 || l[0].first == l[1].first) continue;
    const int w = l[0].second == l[1].second ? 1 : -1;
    nb[(size_t)l[0].first].push_back({l[1].first, w}); nb[(size_t)l[1].first].push_back({l[0].first, w});
  }
  std::vector<int> sum(faces.size(), 0);
  std::set<std::pair<int, int>> q;  // (-sum, flate) med flest feil først
  for (size_t i = 0; i < nb.size(); i++) { for (auto& n : nb[i]) sum[i] += n.second; if (sum[i] > 0) q.insert({-sum[i], (int)i}); }
  for (size_t it = 0; !q.empty() && it < faces.size() * 4; it++) {
    const int i = q.begin()->second;
    q.erase(q.begin());
    faces[(size_t)i].turned = !faces[(size_t)i].turned;
    sum[(size_t)i] = -sum[(size_t)i];
    for (auto& n : nb[(size_t)i]) {
      const size_t j = (size_t)n.first;
      q.erase({-sum[j], (int)j});
      sum[j] -= 2 * n.second;
      n.second = -n.second;
      for (auto& m : nb[j]) if (m.first == i && m.second != n.second) { m.second = n.second; break; }
      if (sum[j] > 0) q.insert({-sum[j], (int)j});
    }
  }
}

template <class F> void parallel(size_t n, F fn) {
  bg::parallel(n, std::max(1u, std::min(8u, std::thread::hardware_concurrency())), [&](size_t i, unsigned) { fn(i); });
}
}  // namespace

bool isStep(const std::string& d) { return d.substr(0, 400).find("ISO-10303-21") != std::string::npos; }

bool loadStep(const std::string& d, std::vector<std::array<float, 3>>& tri, StepInfo& info, std::string& err, double tol, const std::atomic<bool>* quit) {
  tri.clear();
  info = StepInfo{};
  const size_t MAXT = 4000000;
  try {
    File f(d);
    if (f.recs.empty()) { err = tr("STEP-filen er tom eller skadet."); return false; }
    Model mo(f);
    mo.build();
    if (mo.shells.empty()) {
      err = mo.tess ? tr("STEP-filen har bare ferdige trekanter, ikke flater. Eksporter den som AP214 eller AP203, eller som STL.") : tr("Fant ingen legemer i STEP-filen. Eksporter delen som solid modell (AP203, AP214 eller AP242).");
      return false;
    }
    // løse flater ved siden av et legeme er hjelpegeometri (måleplan, konstruksjonsflater) og ikke en del av delen
    bool solid = false;
    for (auto& s : mo.shells) solid = solid || s.solid;
    if (solid) {
      std::set<int64_t> loose;
      for (auto& s : mo.shells) if (!s.solid) loose.insert(s.item);
      info.open = (int)loose.size();
      mo.shells.erase(std::remove_if(mo.shells.begin(), mo.shells.end(), [](const Shell& s) { return !s.solid; }), mo.shells.end());
    }
    // er noen av legemene oppgitt i grader, er det de som har de lange buene, og resten av filen er i radianer som den sier
    if (std::any_of(mo.shells.begin(), mo.shells.end(), [](const Shell& s) { return s.un.ang != 1; })) f.degrees = false;
    std::vector<double> need;  // toleransen hver flate måtte ha i runden før
    for (int round = 0;; round++) {
      std::vector<Face> faces;
      std::vector<std::pair<size_t, size_t>> range;
      for (auto& s : mo.shells) { range.push_back({faces.size(), faces.size() + s.faces.size()}); for (auto& q : s.faces) { Face a; a.id = q.first; a.back = q.second; a.un = s.un; faces.push_back(std::move(a)); } }
      // kantene først: hver kant deles likt for begge flatene
      EdgeMap edges;
      std::map<int64_t, std::pair<Unit, bool>> want;
      std::map<int64_t, std::vector<std::pair<int, bool>>> uses;  // kant -> flater og retning
      for (auto& F : faces) try {
        const Ent e = f.get(F.id);
        const auto& a = e[0].a;
        const File::Rec* sr = a.size() > 2 && a[2].k == Val::REF ? f.rec(a[2].id) : nullptr;
        static const std::set<std::string> simple = {"PLANE", "CYLINDRICAL_SURFACE", "CONICAL_SURFACE", "SPHERICAL_SURFACE", "TOROIDAL_SURFACE"};
        const bool fine = sr && !simple.count(sr->type);
        for (auto& b : at(a, 1).v) {
          const Ent be = f.get(b), le = f.get(at(be[0].a, 1));
          if (const Part* l = part(le, "EDGE_LOOP")) for (auto& o : at(l->a, 1).v) { const Ent oe = f.get(o); auto& w = want[ref(at(oe[0].a, 3))]; w.first = F.un; w.second = w.second || fine; uses[ref(oe[0].a[3])].push_back({(int)(&F - faces.data()), (yes(at(oe[0].a, 4)) == yes(at(be[0].a, 2))) != F.back}); }
        }
      } catch (const Bad&) {}
      findTurned(faces, uses);
      std::vector<std::pair<int64_t, std::pair<Unit, bool>>> wl(want.begin(), want.end());
      std::vector<std::vector<P3>> pts(wl.size());
      parallel(wl.size(), [&](size_t i) { if (quit && *quit) return; try { pts[i] = edgePoints(Geo{f, wl[i].second.first}, wl[i].first, tol, wl[i].second.second); } catch (const std::exception&) { pts[i].clear(); } });
      for (size_t i = 0; i < wl.size(); i++) edges[wl[i].first] = std::move(pts[i]);
      std::vector<size_t> copies(faces.size());
      for (size_t i = 0; i < range.size(); i++) for (size_t k = range[i].first; k < range[i].second; k++) copies[k] = mo.shells[i].at.size();
      need.resize(faces.size(), 0);
      std::atomic<size_t> total{0};  // over grensen: resten av runden er bortkastet, for den gjøres om med større toleranse
      auto mesh = [&](size_t i) {
        if ((quit && *quit) || total > MAXT) return;
        try { meshFace(f, faces[i], edges, tol, need[i]); total += faces[i].tri.size() / 3 * copies[i]; }
        catch (const std::exception& x) { faces[i].tri.clear(); faces[i].bad = true; if (std::getenv("NC_STEP_LOGG")) std::fprintf(stderr, "flate #%lld: %s\n", (long long)faces[i].id, x.what()); }
      };
      parallel(faces.size(), mesh);
      if (quit && *quit) { err = tr("Avbrutt."); return false; }
      if (total > MAXT) { if (round < 3) { tol *= 4; continue; } err = tr("Modellen har over 4 millioner trekanter. Eksporter bare den delen du trenger."); return false; }
      info.tol = tol;
      // volumet av hvert skall, og av det største ytterskallet i hvert legeme
      std::vector<double> vols(range.size(), 0);
      std::vector<bool> bads(range.size(), false);
      std::vector<std::array<P3, 2>> box(range.size(), {P3{INF, INF, INF}, P3{-INF, -INF, -INF}});
      std::map<int64_t, size_t> big;
      for (size_t i = 0; i < range.size(); i++) {
        P3 c0{};
        bool c = false;
        for (size_t k = range[i].first; k < range[i].second; k++) {
          info.faces++; info.bad += faces[k].bad; info.tol = std::max(info.tol, faces[k].tol); bads[i] = bads[i] || faces[k].bad;
          for (auto& p : faces[k].tri) for (size_t x = 0; x < 3; x++) { box[i][0][x] = std::min(box[i][0][x], p[x]); box[i][1][x] = std::max(box[i][1][x], p[x]); }
          for (size_t q = 0; q + 2 < faces[k].tri.size(); q += 3) { const auto& t = faces[k].tri; if (!c) { c0 = t[q]; c = true; } vols[i] += dot(t[q] - c0, cross(t[q + 1] - c0, t[q + 2] - c0)); }
        }
        if (size_t& b = big.emplace(mo.shells[i].item, i).first->second; !mo.shells[i].hole && !bads[i] && (bads[b] || std::fabs(vols[i]) > std::fabs(vols[b]))) b = i;
      }
      std::set<int64_t> seen;
      for (size_t i = 0; i < range.size(); i++) {
        const Shell& s = mo.shells[i];
        const bool bad = bads[i];
        // en flatemodell med flere lukkede skall sier ikke hva som er hulrom: det er de som er vendt motsatt av det største og ligger inne i det
        const size_t b = big[s.item];
        bool in = !bad && !bads[b] && vols[i] * vols[b] < 0;
        for (size_t x = 0; x < 3; x++) in = in && box[i][0][x] > box[b][0][x] && box[i][1][x] < box[b][1][x];
        const bool hole = s.hole || in;
        if (s.solid ? !hole : seen.insert(s.item).second) (s.solid ? info.solids : info.open) += (int)s.at.size();
        // et ytterskall med normalene innover: vend det. Hulrom skal peke innover
        const bool turn = s.solid && !bad && (hole ? vols[i] > 0 : vols[i] < 0);
        for (size_t a = 0; a < s.at.size(); a++) {
          const Xf& x = s.at[a];
          const bool mirror = dot(x.x, cross(x.y, x.z)) < 0, fl = (s.solid && !bad ? turn : (bool)s.flip[a]) != mirror;
          for (size_t k = range[i].first; k < range[i].second; k++) for (size_t q = 0; q + 2 < faces[k].tri.size(); q += 3)
            for (int m : {0, fl ? 2 : 1, fl ? 1 : 2}) { const P3 p = x(faces[k].tri[q + (size_t)m]); tri.push_back({(float)p[0], (float)p[1], (float)p[2]}); }
        }
      }
      break;
    }
  } catch (const std::exception& x) { err = std::string(tr("STEP-filen kunne ikke leses: ")) + x.what(); tri.clear(); return false; }
  if (tri.empty()) { err = tr("Ingen av flatene i STEP-filen kunne leses."); return false; }
  return true;
}
