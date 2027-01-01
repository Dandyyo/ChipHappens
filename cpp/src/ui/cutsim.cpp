// Skjærradius og kompensert bane (G41/G42)
#include "cutsim.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <regex>

#include "../engine/analyze.h"

using namespace nc;

namespace {
bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
double num(const std::string& s) { double v = parseNum(s); return isNil(v) ? 0 : v; }
}  // namespace

ToolGeo toolFromText(const std::string& text) {
  ToolGeo g;
  std::string t = upper(text.size() > 400 ? text.substr(0, 400) : text);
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
  // lengden av steget i planet radien regnes i: på tvers av verktøyaksen ved fresing, ellers planet fra G17–G19
  auto length = [&](int s) {
    const Step& x = S[s];
    V3 w{0, 0, 0};
    if (x.mill && x.hasV) { const double l = std::sqrt(x.v[0] * x.v[0] + x.v[1] * x.v[1] + x.v[2] * x.v[2]); if (l > 1e-9) for (int c = 0; c < 3; c++) w[c] = x.v[c] / l; }
    else w[x.plane == 17 ? 2 : x.plane == 18 ? 1 : 0] = 1;
    double L = 0;
    for (int k = x.a; k < x.b; k++) {
      const double d[3] = {P[(k + 1) * 3] - P[k * 3], P[(k + 1) * 3 + 1] - P[k * 3 + 1], P[(k + 1) * 3 + 2] - P[k * 3 + 2]}, h = d[0] * w[0] + d[1] * w[1] + d[2] * w[2];
      L += std::hypot(std::hypot(d[0] - h * w[0], d[1] - h * w[1]), d[2] - h * w[2]);
    }
    return L;
  };
  // Flytter blokken med G41/G42 ikke verktøyet i planet, er neste blokk som gjør det, innkjøringen
  auto entry = [&](int i) { int s = i; while (s + 1 < n && length(s) < 1e-7 && S[s + 1].comp == S[i].comp && S[s + 1].ti == S[i].ti && S[s + 1].plane == S[i].plane && !S[s + 1].ref) s++; return s; };
  // Fresing: gir programmet konturen eller senteret av fresen (bare slitasje)? CAM-systemer lager innkjøringen
  // minst like lang som radiusen når maskinen skal legge inn hele radiusen. Flertallet av verktøyene avgjør.
  std::map<int, double> ratio;  // største innkjøring / radius per verktøy
  for (int i = 1; i < n; i++) {
    int t = S[i].ti;
    if (S[i].comp == 40 || S[i].ref || S[i - 1].comp != 40 || !S[i].mill || t < 0 || t >= (int)tools.size() || !(tools[t].geo.r > 0)) continue;
    ratio[t] = std::max(ratio[t], length(entry(i)) / tools[t].geo.r);
  }
  int shortN = 0;
  for (auto& x : ratio) shortN += x.second < 0.95;
  const bool wearAll = shortN * 2 > (int)ratio.size();
  for (int i = 0; i < n;) {
    if (S[i].comp == 40 || S[i].ref) { i++; continue; }
    int j = i;
    while (j + 1 < n && S[j + 1].comp == S[i].comp && S[j + 1].ti == S[i].ti && S[j + 1].plane == S[i].plane && !S[j + 1].ref) j++;
    bool start = i == 0 || S[i - 1].comp == 40;
    bool cancel = j + 1 < n && S[j + 1].comp == 40 && S[j + 1].ti == S[i].ti && !S[j + 1].ref;
    int last = cancel ? j + 1 : j;
    const int in = start ? entry(i) : -1;  // steget med innkjøringen
    int ti = S[i].ti;
    double r = ti >= 0 && ti < (int)tools.size() ? tools[ti].geo.r : 0;
    if (S[i].mill && r > 0 && (tools[ti].geo.comp ? tools[ti].geo.comp == 2 : wearAll)) { i = last + 1; continue; }
    int pl = S[i].plane;
    double side = S[i].comp == 41 ? 1 : -1;
    // planakser: u, v og den tredje
    int au = pl == 17 ? 0 : pl == 18 ? 2 : 1, av = pl == 17 ? 1 : pl == 18 ? 0 : 2;
    int aw = 3 - au - av;
    // Roterende verktøy: planet ligger på tvers av verktøyaksen, også når det er vippet med G68, G68.2 eller B.
    // e1 x e2 = aksen, så venstre side sett fra verktøyet er den samme som i programmets eget plan.
    double E[3][3] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
    E[0][au] = E[1][av] = E[2][aw] = 1;
    if (S[i].mill && S[i].hasV) {
      const auto& v = S[i].v;
      bool same = true;
      for (int s = i; s <= last && same; s++) same = S[s].hasV && !S[s].rotV && S[s].v[0] * v[0] + S[s].v[1] * v[1] + S[s].v[2] * v[2] > 1 - 1e-6;
      double l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
      if (same && l > 1e-9) {
        double w[3] = {v[0] / l, v[1] / l, v[2] / l}, a[3] = {0, 0, 0};
        a[std::fabs(w[0]) < 0.9 ? 0 : 1] = 1;
        double d = a[0] * w[0] + a[1] * w[1] + a[2] * w[2], e = 0;
        for (int k = 0; k < 3; k++) { a[k] -= d * w[k]; e += a[k] * a[k]; }
        for (int k = 0; k < 3; k++) { E[0][k] = a[k] / std::sqrt(e); E[2][k] = w[k]; }
        for (int k = 0; k < 3; k++) E[1][k] = w[(k + 1) % 3] * E[0][(k + 2) % 3] - w[(k + 2) % 3] * E[0][(k + 1) % 3];
      }
    }
    // Sylinderinterpolasjon (G7.1): planet er den utbrettede mantelen, u langs omkretsen, v langs Z og w ut fra senter
    const double R0 = S[i].cyl;
    bool roll = S[i].mill && R0 > 0;
    for (int s = i; s <= last && roll; s++) roll = S[s].cyl == R0 && S[s].hasV && std::fabs(S[s].v[2]) < 1e-3;
    std::vector<double> flat;  // u, v, w for punktene fra og med S[i].a
    if (roll) for (int pi = S[i].a; pi <= S[last].b; pi++) {
      const double t0 = flat.empty() ? 0 : flat[flat.size() - 3] / R0, t = std::atan2(P[pi * 3 + 1], P[pi * 3]);
      flat.insert(flat.end(), {R0 * (t0 + std::remainder(t - t0, 2 * PI)), P[pi * 3 + 2], std::hypot(P[pi * 3], P[pi * 3 + 1])});
    }
    auto co = [&](int c, int pi) { return roll ? flat[(size_t)(pi - S[i].a) * 3 + c] : P[pi * 3] * E[c][0] + P[pi * 3 + 1] * E[c][1] + P[pi * 3 + 2] * E[c][2]; };
    struct Q { double u, v; int k; double w; };
    std::vector<Q> q;
    // Blokker uten bevegelse får ikke eget punkt, for hjørnet regnes mellom naboene. De blir stående der blokken foran
    // sluttet. G40 er unntaket: da går verktøyet fra korrigert til programmert punkt selv om blokken ikke flytter noe.
    std::vector<std::pair<int, int>> still;  // punkt, steg
    auto add = [&](int pi, int st, double w) {
      Q x{co(0, pi), co(1, pi), pi, w};
      if (!(cancel && st == j + 1) && !q.empty() && std::hypot(x.u - q.back().u, x.v - q.back().v) < 1e-7 && std::fabs(co(2, pi) - co(2, q.back().k)) < 1e-7) { q.back().w = w; q.back().k = pi; return; }
      q.push_back(x);
    };
    std::vector<int> stOf;
    int kS = -1, kC = 1 << 30;  // slutten på innkjøringen og starten på utkjøringen
    add(S[i].a, i, start ? 0 : 1);
    stOf.push_back(i);
    for (int s = i; s <= last; s++) {
      int a = S[s].a, b = S[s].b;
      double L = 0, acc = 0;
      for (int k = a; k < b; k++) L += std::hypot(co(0, k + 1) - co(0, k), co(1, k + 1) - co(1, k));
      for (int k = a + 1; k <= b; k++) {
        acc += std::hypot(co(0, k) - co(0, k - 1), co(1, k) - co(1, k - 1));
        double f = L > 0 ? acc / L : 1;
        double w = s < in ? 0 : s == in ? f : (s == j + 1 && cancel) ? 1 - f : 1;
        size_t before = q.size();
        add(k, s, w);
        if (s == in) kS = (int)q.size() - 1;
        if (cancel && s == j) kC = (int)q.size() - 1;
        if (q.size() > before) stOf.push_back(s); else still.push_back({(int)q.size() - 1, s});
      }
    }
    if (q.size() >= 2 && r > 0) {
      CompPath cp; cp.step0 = i; cp.step1 = last;
      auto emit = [&](double u, double v, int pi, int st) {
        double w = co(2, pi), x[3];
        if (roll) { x[0] = w * std::cos(u / R0); x[1] = w * std::sin(u / R0); x[2] = v; }
        else for (int k = 0; k < 3; k++) x[k] = u * E[0][k] + v * E[1][k] + w * E[2][k];
        cp.p.insert(cp.p.end(), {(float)x[0], (float)x[1], (float)x[2]});
        cp.st.push_back(st);
      };
      int N = (int)q.size();
      using UV = std::array<double, 2>;
      std::vector<std::vector<UV>> at(N);  // senteret av verktøyet ved hvert punkt. Flere når et ytterhjørne rundes
      std::vector<std::array<double, 2>> nrm(N - 1);
      for (int k = 0; k + 1 < N; k++) {
        double du = q[k + 1].u - q[k].u, dv = q[k + 1].v - q[k].v, L = std::hypot(du, dv);
        if (L < 1e-7) nrm[k] = {0, 0};  // bare på tvers av planet: ingen retning
        else nrm[k] = {-dv / L * side, du / L * side};  // venstre normal for G41
      }
      // Et hjørne regnes mellom nærmeste bevegelse i planet før og etter punktet, også når Z går ned mellom dem. Inn- og
      // utkjøringen er ikke en del av konturen og brukes bare når det ikke finnes noe annet.
      std::vector<int> prev(N - 1, -1), next(N - 1, -1);
      auto flatMove = [&](int k) { return nrm[k][0] != 0 || nrm[k][1] != 0; };
      for (int k = 0; k + 1 < N; k++) prev[k] = flatMove(k) ? k : k > 0 ? prev[k - 1] : -1;
      for (int k = N - 2; k >= 0; k--) next[k] = flatMove(k) ? k : k + 2 < N ? next[k + 1] : -1;
      const int k0 = std::max(kS, 0), k1 = std::min(kC, N - 1);
      auto seg = [&](int k, bool fwd) {  // bevegelsen som gjelder i k, helst bakover eller fremover
        for (int s : {fwd ? next[k] : prev[k], fwd ? prev[k] : next[k]}) if (s >= k0 && s < k1) return s;
        return prev[k] >= 0 ? prev[k] : next[k] >= 0 ? next[k] : k;
      };
      auto arc = [&](int s) { return S[stOf[s + 1]].b - S[stOf[s + 1]].a > 1; };
      std::vector<std::array<int, 2>> sharp;  // innerhjørner der skjæringspunktet må søkes: bevegelsene før og etter
      auto corner = [&](int k) {
        double rr = r * q[k].w;
        auto end = [&](int s) { at[k].push_back({q[k].u + nrm[s][0] * rr, q[k].v + nrm[s][1] * rr}); };  // vinkelrett på bevegelsen s
        // oppstart og avslutning: vinkelrett på første og siste bevegelse langs konturen
        if (kS >= 0 && k <= kS && kS < N - 1) { end(seg(kS, true)); return; }
        if (k >= kC && kC > 0) { end(seg(kC - 1, false)); return; }
        if (k == 0) { end(seg(0, true)); return; }
        if (k == N - 1) { end(seg(k - 1, false)); return; }
        const int s0 = seg(k - 1, false), s1 = seg(k, true);
        auto n0 = nrm[s0], n1 = nrm[s1];
        double du0 = q[s0 + 1].u - q[s0].u, dv0 = q[s0 + 1].v - q[s0].v, du1 = q[s1 + 1].u - q[s1].u, dv1 = q[s1 + 1].v - q[s1].v;
        double cr = (du0 * dv1 - dv0 * du1) * side;  // > 0: svinger mot kompensasjonssiden (innerhjørne)
        double dot = n0[0] * n1[0] + n0[1] * n1[1];
        if (dot > 0.9998 || rr < 1e-9) { at[k].push_back({q[k].u + (n0[0] + n1[0]) / 2 * rr, q[k].v + (n0[1] + n1[1]) / 2 * rr}); return; }
        if (cr > 0) {  // innerhjørne: skjæringspunkt
          double bu = n0[0] + n1[0], bv = n0[1] + n1[1], bl = std::hypot(bu, bv);
          double k2 = bl > 1e-9 ? std::min(3.0, 2 / bl) : 3.0;
          at[k].push_back({q[k].u + bu / std::max(bl, 1e-9) * rr * k2, q[k].v + bv / std::max(bl, 1e-9) * rr * k2});
          if (flatMove(k) && (k2 >= 3 || arc(s0) || arc(s1))) sharp.push_back({s0, s1});
        } else {  // ytterhjørne: bue rundt hjørnet
          double a0 = std::atan2(n0[1], n0[0]), a1 = std::atan2(n1[1], n1[0]), d = a1 - a0;
          while (d > PI) d -= 2 * PI;
          while (d < -PI) d += 2 * PI;
          int ns = std::max(1, (int)std::ceil(std::fabs(d) / (PI / 18)));
          // kom verktøyet hit på tvers av planet, er hjørnet alt rundet før den bevegelsen
          for (int s = flatMove(k - 1) ? 0 : ns; s <= ns; s++) { double a = a0 + d * s / ns; at[k].push_back({q[k].u + std::cos(a) * rr, q[k].v + std::sin(a) * rr}); }
        }
      };
      for (int k = 0; k < N; k++) corner(k);
      // Går en bue inn i et innerhjørne, ligger skjæringspunktet lenger ute på buen enn i den første korte biten av den. Verktøyet
      // snur der de to forskjøvne banene krysser hverandre, ellers ville det ha skåret inn i flaten det kommer fra.
      for (auto& c : sharp) {
        const double rr = r * q[c[1]].w;
        std::vector<UV> A = {{q[c[0] + 1].u + nrm[c[0]][0] * rr, q[c[0] + 1].v + nrm[c[0]][1] * rr}}, B = {{q[c[1]].u + nrm[c[1]][0] * rr, q[c[1]].v + nrm[c[1]][1] * rr}};
        for (int k = c[0]; k >= 0 && A.size() < 400 && (A.size() < 2 || stOf[k + 1] == stOf[c[0] + 1]); k--) A.push_back(at[k].back());
        for (int k = c[1] + 1; k < N && B.size() < 400 && (B.size() < 2 || stOf[k] == stOf[c[1] + 1]); k++) {
          const bool last = k + 1 == N || stOf[k + 1] != stOf[k];  // enden av steget, uten hjørnet etter det
          B.push_back(last ? UV{q[k].u + nrm[k - 1][0] * rr, q[k].v + nrm[k - 1][1] * rr} : at[k].front());
        }
        const int na = (int)A.size() - 1, nb = (int)B.size() - 1;
        bool done = false;
        for (int sum = 0; sum < na + nb - 1 && !done; sum++) for (int a = std::max(0, sum - nb + 1); a <= std::min(sum, na - 1) && !done; a++) {
          const int b = sum - a;
          const double ax = A[a + 1][0] - A[a][0], ay = A[a + 1][1] - A[a][1], bx = B[b + 1][0] - B[b][0], by = B[b + 1][1] - B[b][1], det = ax * by - ay * bx, dx = B[b][0] - A[a][0], dy = B[b][1] - A[a][1];
          if (std::fabs(det) < 1e-12) continue;
          const double t = (dx * by - dy * bx) / det, u = (dx * ay - dy * ax) / det;
          if (t < 0 || t > 1 || u < 0 || u > 1) continue;
          const UV x = {A[a][0] + ax * t, A[a][1] + ay * t};
          for (int k = c[0] + 1 - a; k <= c[1] + b; k++) at[k] = {x};
          done = true;
        }
      }
      size_t z = 0;
      for (int k = 0; k < N; k++) {
        for (auto& x : at[k]) emit(x[0], x[1], q[k].k, stOf[k]);
        for (; z < still.size() && still[z].first == k; z++) { for (int c = 0; c < 3; c++) cp.p.push_back(cp.p[cp.p.size() - 3]); cp.st.push_back(still[z].second); }
      }
      out.push_back(std::move(cp));
    }
    i = last + 1;
  }
  return out;
}

