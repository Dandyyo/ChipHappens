// Skjærradius, kompensert bane og materialfjerning for dreiing
#include "cutsim.h"

#include <algorithm>
#include <cmath>
#include <regex>

#include "../engine/analyze.h"

using namespace nc;

namespace {
bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
double num(const std::string& s) { double v = parseNum(s); return isNil(v) ? 0 : v; }
}  // namespace

ToolGeo toolFromText(const std::string& text) {
  ToolGeo g;
  std::string t = upper(text);
  // Ø (UTF-8) som D
  for (size_t i; (i = t.find("\xC3\x98")) != std::string::npos;) t.replace(i, 2, " D");
  for (size_t i; (i = t.find("\xC3\xB8")) != std::string::npos;) t.replace(i, 2, " D");
  if (has(t, "GROOV") || has(t, "PARTING") || has(t, "CUT-OFF") || has(t, "CUTOFF") || has(t, "CUT OFF") || has(t, "STIKK") || has(t, "SPOR")) g.kind = TK_GROOVE;
  else if (has(t, "BORING") || has(t, "I.D.") || has(t, "INNER") || has(t, "INTERNAL") || has(t, "INNV") || has(t, "BORESTANG") || std::regex_search(t, std::regex("\\bID\\b"))) g.kind = TK_INT;
  else if (has(t, "DRILL") || has(t, "CENTER") || has(t, "CENTRE") || has(t, "SPOT") || has(t, "TAP") || has(t, "REAM") || has(t, "SENTER") || has(t, "GJENGEBOR") || std::regex_search(t, std::regex("\\bBOR\\b"))) g.kind = TK_DRILL;
  else if (has(t, "MILL") || has(t, "FRES") || has(t, "LOLLIPOP") || has(t, "SLOT")) g.kind = TK_MILL;
  std::smatch mm;
  double rad = NIL, dia = NIL;
  static const std::regex reRad("(\\d+\\.?\\d*|\\.\\d+)\\s*(MM\\s*)?(RAD|R\\b)");
  static const std::regex reR("\\b(?:N?R|RE)\\s*(\\d+\\.?\\d*|\\.\\d+)");
  static const std::regex reDia("(\\d+\\.?\\d*|\\.\\d+)\\s*(MM\\s*)?DIA");
  static const std::regex reD("\\bD\\s*(\\d+\\.?\\d*|\\.\\d+)");
  if (std::regex_search(t, mm, reRad)) rad = num(mm[1]);
  else if (std::regex_search(t, mm, reR)) rad = num(mm[1]);
  if (std::regex_search(t, mm, reDia)) dia = num(mm[1]);
  else if (std::regex_search(t, mm, reD)) dia = num(mm[1]);
  bool round = g.kind == TK_DRILL || g.kind == TK_MILL;
  if (round && !isNil(dia) && dia > 0) { g.r = dia / 2; g.known = true; }
  else if (!isNil(rad) && rad > 0 && rad < 50) { g.r = rad; g.known = true; }
  else if (!isNil(dia) && dia > 0 && dia < 100) { g.r = dia / 2; g.known = true; if (g.kind == TK_EXT) g.kind = TK_MILL; }
  if (!g.known) g.r = g.kind == TK_GROOVE ? 1.5 : g.kind == TK_DRILL || g.kind == TK_MILL ? 5 : 0.4;
  g.src = g.known ? "kommentar" : "standard";
  return g;
}

std::vector<ToolInfo> toolInfos(const Machine& m, const Analysis* a, const std::map<std::string, double>& over) {
  std::vector<ToolInfo> r(m.tools.size());
  std::map<std::pair<int, int>, const Item*> items;
  if (a && a->ix) for (auto& i : a->items) if (i.k == "tool") items[{a->ix->docId, i.line}] = &i;
  for (size_t k = 0; k < m.tools.size(); k++) {
    auto& t = m.tools[k];
    ToolInfo& ti = r[k];
    ti.name = "T" + fmt(t.T);
    auto it = items.find({t.doc, t.line});
    if (it != items.end()) { ti.text = it->second->sub; ti.name = it->second->title; }
    else {
      for (auto& ix : m.all) if (ix->docId == t.doc)
        for (int l = t.line; l < std::min((int)ix->bl.size(), t.line + 2) && ti.text.empty(); l++)
          if (l >= 0 && !ix->bl[l]->cm.empty()) ti.text = trim(ix->bl[l]->cm[0].t);
    }
    ti.geo = toolFromText(ti.text);
    auto o = over.find(ti.name);
    if (o != over.end() && o->second > 0) { ti.geo.r = o->second; ti.geo.known = true; ti.geo.src = "tabell"; }
  }
  return r;
}

/* ---------- Kompensert bane ---------- */
std::vector<CompPath> compensate(const Machine& m, const std::vector<ToolInfo>& tools) {
  std::vector<CompPath> out;
  const auto& S = m.steps;
  const auto& P = m.pts;
  int n = (int)S.size();
  for (int i = 0; i < n;) {
    if (S[i].comp == 40 || S[i].ref) { i++; continue; }
    int j = i;
    while (j + 1 < n && S[j + 1].comp == S[i].comp && S[j + 1].ti == S[i].ti && S[j + 1].plane == S[i].plane && !S[j + 1].ref) j++;
    bool start = i == 0 || S[i - 1].comp == 40;
    bool cancel = j + 1 < n && S[j + 1].comp == 40 && S[j + 1].ti == S[i].ti && !S[j + 1].ref;
    int last = cancel ? j + 1 : j;
    int ti = S[i].ti;
    double r = ti >= 0 && ti < (int)tools.size() ? tools[ti].geo.r : 0;
    int pl = S[i].plane;
    double side = S[i].comp == 41 ? 1 : -1;
    // planakser: u, v og den tredje
    int au = pl == 17 ? 0 : pl == 18 ? 2 : 1, av = pl == 17 ? 1 : pl == 18 ? 0 : 2;
    struct Q { double u, v; int k; double w; };
    std::vector<Q> q;
    auto add = [&](int pi, int st, double w) {
      Q x{P[pi * 3 + au], P[pi * 3 + av], pi, w};
      if (!q.empty() && std::hypot(x.u - q.back().u, x.v - q.back().v) < 1e-7) { q.back().w = w; q.back().k = pi; return; }
      q.push_back(x); (void)st;
    };
    std::vector<int> stOf;
    add(S[i].a, i, start ? 0 : 1);
    stOf.push_back(i);
    for (int s = i; s <= last; s++) {
      int a = S[s].a, b = S[s].b;
      double L = 0, acc = 0;
      for (int k = a; k < b; k++) L += std::hypot(P[(k + 1) * 3 + au] - P[k * 3 + au], P[(k + 1) * 3 + av] - P[k * 3 + av]);
      for (int k = a + 1; k <= b; k++) {
        acc += std::hypot(P[k * 3 + au] - P[(k - 1) * 3 + au], P[k * 3 + av] - P[(k - 1) * 3 + av]);
        double f = L > 0 ? acc / L : 1;
        double w = (s == i && start) ? f : (s == j + 1 && cancel) ? 1 - f : 1;
        size_t before = q.size();
        add(k, s, w);
        if (q.size() > before) stOf.push_back(s); else stOf.back() = s;
      }
    }
    if (q.size() >= 2 && r > 0) {
      CompPath cp; cp.step0 = i; cp.step1 = last;
      auto emit = [&](double u, double v, int pi, int st) {
        double x[3] = {P[pi * 3], P[pi * 3 + 1], P[pi * 3 + 2]};
        x[au] = u; x[av] = v;
        cp.p.insert(cp.p.end(), {(float)x[0], (float)x[1], (float)x[2]});
        cp.st.push_back(st);
      };
      int N = (int)q.size();
      std::vector<std::array<double, 2>> nrm(N - 1);
      for (int k = 0; k + 1 < N; k++) {
        double du = q[k + 1].u - q[k].u, dv = q[k + 1].v - q[k].v, L = std::hypot(du, dv);
        nrm[k] = {-dv / L * side, du / L * side};  // venstre normal for G41
      }
      for (int k = 0; k < N; k++) {
        double rr = r * q[k].w;
        if (k == 0) { emit(q[k].u + nrm[0][0] * rr, q[k].v + nrm[0][1] * rr, q[k].k, stOf[k]); continue; }
        if (k == N - 1) { emit(q[k].u + nrm[k - 1][0] * rr, q[k].v + nrm[k - 1][1] * rr, q[k].k, stOf[k]); continue; }
        auto n0 = nrm[k - 1], n1 = nrm[k];
        double du0 = q[k].u - q[k - 1].u, dv0 = q[k].v - q[k - 1].v, du1 = q[k + 1].u - q[k].u, dv1 = q[k + 1].v - q[k].v;
        double cr = (du0 * dv1 - dv0 * du1) * side;  // > 0: svinger mot kompensasjonssiden (innerhjørne)
        double dot = n0[0] * n1[0] + n0[1] * n1[1];
        if (dot > 0.9998 || rr < 1e-9) { emit(q[k].u + (n0[0] + n1[0]) / 2 * rr, q[k].v + (n0[1] + n1[1]) / 2 * rr, q[k].k, stOf[k]); continue; }
        if (cr > 0) {  // innerhjørne: skjæringspunkt
          double bu = n0[0] + n1[0], bv = n0[1] + n1[1], bl = std::hypot(bu, bv);
          double k2 = bl > 1e-9 ? std::min(3.0, 2 / bl) : 3.0;
          emit(q[k].u + bu / std::max(bl, 1e-9) * rr * k2, q[k].v + bv / std::max(bl, 1e-9) * rr * k2, q[k].k, stOf[k]);
        } else {  // ytterhjørne: bue rundt hjørnet
          double a0 = std::atan2(n0[1], n0[0]), a1 = std::atan2(n1[1], n1[0]), d = a1 - a0;
          while (d > PI) d -= 2 * PI;
          while (d < -PI) d += 2 * PI;
          int ns = std::max(1, (int)std::ceil(std::fabs(d) / (PI / 18)));
          for (int s = 0; s <= ns; s++) { double a = a0 + d * s / ns; emit(q[k].u + std::cos(a) * rr, q[k].v + std::sin(a) * rr, q[k].k, stOf[k]); }
        }
      }
      out.push_back(std::move(cp));
    }
    i = last + 1;
  }
  return out;
}

/* ---------- Materiale ---------- */
void Material::init(double zFront, double len, double dOut, double dIn) {
  ok = false;
  if (!(len > 0) || !(dOut > 0)) return;
  rmax = dOut / 2; rin = std::max(0.0, dIn / 2);
  z1 = zFront; z0 = zFront - len;
  cell = std::max(0.02, std::sqrt(len * rmax / 400000.0));
  nz = std::max(1, (int)std::ceil(len / cell));
  nr = std::max(1, (int)std::ceil(rmax / cell));
  g.assign((size_t)nz * nr, 0);
  for (int r = 0; r < nr; r++) {
    double rc = (r + 0.5) * cell;
    if (rc >= rin && rc <= rmax) for (int z = 0; z < nz; z++) g[(size_t)r * nz + z] = 1;
  }
  done = 0;
  ok = true;
}
bool Material::at(double z, double r) const {
  int c = (int)std::floor((z - z0) / cell), w = (int)std::floor(r / cell);
  if (c < 0 || c >= nz || w < 0 || w >= nr) return false;
  return g[(size_t)w * nz + c] != 0;
}
void Material::sweep(double za, double ra, double zb, double rb, double dz0, double dz1, double dr0, double dr1) {
  double zlo = std::min(za, zb) + dz0, zhi = std::max(za, zb) + dz1;
  int c0 = std::max(0, (int)std::floor((zlo - z0) / cell)), c1 = std::min(nz - 1, (int)std::floor((zhi - z0) / cell));
  for (int c = c0; c <= c1; c++) {
    double zc = z0 + (c + 0.5) * cell;
    double t0, t1;
    if (std::fabs(zb - za) < 1e-12) {
      if (zc - dz1 > za || zc - dz0 < za) continue;
      t0 = 0; t1 = 1;
    } else {
      double ta = (zc - dz1 - za) / (zb - za), tb = (zc - dz0 - za) / (zb - za);
      t0 = std::max(0.0, std::min(ta, tb)); t1 = std::min(1.0, std::max(ta, tb));
      if (t0 > t1) continue;
    }
    double r0 = ra + (rb - ra) * t0, r1 = ra + (rb - ra) * t1;
    double lo = std::min(r0, r1) + dr0, hi = std::max(r0, r1) + dr1;
    int w0 = std::max(0, (int)std::ceil(lo / cell - 0.5)), w1 = std::min(nr - 1, (int)std::floor(hi / cell - 0.5));
    for (int w = w0; w <= w1; w++) g[(size_t)w * nz + c] = 0;
  }
}
void Material::apply(const Machine& m, int step, const std::vector<ToolInfo>& tools) {
  const Step& s = m.steps[step];
  if (s.t == 0 || s.ref || s.sp == 2) return;
  const auto& P = m.pts;
  ToolGeo g0 = s.ti >= 0 && s.ti < (int)tools.size() ? tools[s.ti].geo : ToolGeo{};
  double r = std::max(0.05, g0.r);
  const double L = 12;
  bool axial = true;
  for (int k = s.a; k <= s.b; k++) if (std::fabs(P[k * 3]) > 0.05 || std::fabs(P[k * 3 + 1]) > 0.05) { axial = false; break; }
  int kind = g0.kind;
  if (s.mill || kind == TK_MILL || kind == TK_DRILL) {
    if (!axial) return;  // fresing utenfor senter tas ikke med i dreiemodellen
    kind = TK_DRILL;
  }
  double dz0, dz1, dr0, dr1;
  switch (kind) {
    case TK_INT: dz0 = -r; dz1 = L; dr0 = -L; dr1 = r; break;
    case TK_GROOVE: dz0 = -r; dz1 = r; dr0 = -r; dr1 = L; break;
    case TK_DRILL: dz0 = 0; dz1 = 1e4; dr0 = -r; dr1 = r; break;
    default: dz0 = -r; dz1 = L; dr0 = -r; dr1 = L; break;
  }
  for (int k = s.a; k < s.b; k++) {
    double za = P[k * 3 + 2], zb = P[(k + 1) * 3 + 2];
    double ra = std::hypot(P[k * 3], P[k * 3 + 1]), rb = std::hypot(P[(k + 1) * 3], P[(k + 1) * 3 + 1]);
    sweep(za, ra, zb, rb, dz0, dz1, dr0, dr1);
  }
}
bool Material::rapidHit(const Machine& m, int step) const {
  const Step& s = m.steps[step];
  if (s.t != 0 || s.ref || s.sp == 2 || s.mill) return false;  // fresemodus kan ha andre koordinater (B-akse), kontrolleres ikke
  const auto& P = m.pts;
  double tol = std::max(cell, 0.05);
  for (int k = s.a; k < s.b; k++) {
    double za = P[k * 3 + 2], zb = P[(k + 1) * 3 + 2];
    double ra = std::hypot(P[k * 3], P[k * 3 + 1]), rb = std::hypot(P[(k + 1) * 3], P[(k + 1) * 3 + 1]);
    double len = std::hypot(zb - za, rb - ra);
    int n = std::min(20000, std::max(1, (int)std::ceil(len / (cell * 0.5))));
    for (int i = 1; i <= n; i++) {
      double f = double(i) / n, z = za + (zb - za) * f, r = ra + (rb - ra) * f;
      if (at(z, r) && at(z - tol, r) && at(z + tol, r) && at(z, r - tol) && at(z, r + tol)) return true;
    }
  }
  return false;
}

std::shared_ptr<MatRun> runMaterial(const Machine& m, const Material& start, const std::vector<ToolInfo>& tools) {
  auto run = std::make_shared<MatRun>();
  run->start = start; run->tools = tools;
  if (!start.ok) return run;
  Material cur = start;
  const int K = 1500;
  int n = (int)m.steps.size();
  for (int i = 0; i < n; i++) {
    if (i % K == 0) run->ck.push_back({i, std::make_shared<Material>(cur)});
    const Step& s = m.steps[i];
    if (s.t == 0) { if (cur.rapidHit(m, i)) run->hits.push_back(i); }
    else {
      if (s.mill && !s.ref) {
        bool axial = true;
        for (int k = s.a; k <= s.b; k++) if (std::fabs(m.pts[k * 3]) > 0.05 || std::fabs(m.pts[k * 3 + 1]) > 0.05) { axial = false; break; }
        if (!axial) run->skipped++;
      }
      cur.apply(m, i, tools);
    }
  }
  return run;
}
Material materialAt(const MatRun& run, const Machine& m, int pos) {
  if (run.ck.empty()) return run.start;
  pos = std::max(0, std::min(pos, (int)m.steps.size()));
  size_t k = 0;
  for (size_t i = 0; i < run.ck.size(); i++) if (run.ck[i].first <= pos) k = i;
  Material cur = *run.ck[k].second;
  for (int i = run.ck[k].first; i < pos; i++) if (m.steps[i].t != 0) cur.apply(m, i, run.tools);
  cur.done = pos;
  return cur;
}
