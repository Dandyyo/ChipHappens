// step FASIT.txt: leser STEP-filene i listen og kontrollerer volum, areal, antall legemer og at flatene er lukket.
// TOM=n: gjør én enhet av hver type tom på tre måter, i hver fil, og prøv hver n-te (skal gi feilmelding eller manglende flater, aldri krasj)
// step FIL.step: skriver målene. FUZZ=n: n ødelagte utgaver av hver fil i listen (skal aldri krasje eller henge)
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <set>
#include <sstream>
#include "ui/step.h"

struct M { double v = 0, a = 0, open = 0; };
static M measure(const std::vector<std::array<float, 3>>& t) {
  M m; double s[3] = {};
  for (size_t k = 0; k + 2 < t.size(); k += 3) {
    double a[3], b[3];
    for (int x = 0; x < 3; x++) { a[x] = (double)t[k + 1][x] - t[k][x]; b[x] = (double)t[k + 2][x] - t[k][x]; }
    const double n[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    m.a += std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) / 2;
    for (int x = 0; x < 3; x++) { m.v += t[k][x] * n[x] / 6; s[x] += n[x] / 2; }
  }
  m.open = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);  // null for en lukket flate
  return m;
}
static std::string slurp(const std::string& p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }

int main(int c, char** v) {
  if (c < 2) return 1;
  const std::string arg = v[1];
  std::vector<std::array<float, 3>> t; StepInfo I; std::string err;
  if (arg.size() < 4 || arg.substr(arg.size() - 4) != ".txt") {
    const bool ok = loadStep(slurp(arg), t, I, err);
    const M m = measure(t);
    std::printf("%s: %d legemer, %d løse flatesett, %d flater, %d feil, %zu trekanter, volum %.3f, areal %.3f, åpning %.4f %s\n", ok ? "ok" : "FEIL", I.solids, I.open, I.faces, I.bad, t.size() / 3, m.v, m.a, m.open, err.c_str());
    return !ok;
  }
  const std::string dir = arg.substr(0, arg.find_last_of("/\\") + 1);
  std::ifstream f(arg);
  std::string line; int bad = 0, n = 0;
  const int fuzz = std::getenv("FUZZ") ? std::atoi(std::getenv("FUZZ")) : 0;
  int empty = 0, tried = 0;
  const int every = std::getenv("TOM") ? std::max(1, std::atoi(std::getenv("TOM"))) : 1;
  double worst = 0;
  while (std::getline(f, line)) {
    std::istringstream s(line); std::string name; double V, A; int sol;
    if (line.empty() || line[0] == '#' || !(s >> name >> V >> A >> sol)) continue;
    const std::string d = slurp(dir + name);
    n++;
    if (std::getenv("TOM")) {
      std::set<std::string> seen;
      for (size_t p = d.find("DATA;"); (p = d.find("\n#", p)) != std::string::npos; p++) {
        const size_t q = d.find('=', p), r = d.find(';', p);
        if (q == std::string::npos || r == std::string::npos || q > r) continue;
        const size_t b = d.find_first_not_of(" ", q + 1), e = d.find('(', b);
        const std::string type = d.substr(b, e - b);
        if (!seen.insert(type).second) continue;
        for (const std::string& y : {std::string("()"), type + "()", "(" + type + "())"}) {
          if (++empty % every) continue;
          std::string x = d;
          x.replace(q + 1, r - q - 1, y);
          loadStep(x, t, I, err);
          tried++;
        }
      }
      continue;
    }
    if (!fuzz) {
      const bool ok = loadStep(d, t, I, err);
      const M m = measure(t);
      const double ev = std::fabs(m.v / V - 1) * 100, ea = std::fabs(m.a / A - 1) * 100;
      worst = std::max(worst, std::max(ev, ea));
      if (ok && !I.bad && I.solids == sol && ev < 0.15 && ea < 0.15 && m.open < 1e-4 * A) continue;
      std::printf("AVVIK %s: volum %.3f (%.3f %%), areal %.3f (%.3f %%), %d legemer, %d feil, åpning %.4f %s\n", name.c_str(), m.v, ev, m.a, ea, I.solids, I.bad, m.open, err.c_str());
      bad++;
      continue;
    }
    unsigned sd = (unsigned)n * 7919u + (std::getenv("SEED") ? (unsigned)std::atoi(std::getenv("SEED")) : 0u);
    auto rnd = [&](size_t k) { sd = sd * 1664525u + 1013904223u; return (size_t)(sd >> 7) % k; };
    for (int i = 0; i < fuzz; i++) {
      std::string x = d;
      for (size_t k = 1 + rnd(6); k; k--) {
        const size_t p = rnd(x.size());
        switch (rnd(7)) {
          case 0: x[p] = "0123456789.,()#$*'E-;/"[rnd(22)]; break;
          case 1: x.erase(p, 1 + rnd(40)); break;
          case 2: { const size_t q = x.find('#', p); if (q != std::string::npos) x.replace(q, 3, "#" + std::to_string(1 + rnd(400))); break; }
          case 3: { const size_t q = x.find('.', p); if (q != std::string::npos) x.insert(q, std::to_string(rnd(100000))); break; }
          case 4: { const size_t q = x.find(".T.", p); if (q != std::string::npos) x[q + 1] = 'F'; break; }
          case 5: { const size_t q = x.find("=", p), r = q == std::string::npos ? q : x.find(';', q); if (r != std::string::npos) x.replace(q, r - q, rnd(2) ? "=()" : "=X()"); break; }
          default: { const size_t q = x.find('\n', p), r = q == std::string::npos ? q : x.find('\n', q + 1); if (r != std::string::npos) x.erase(q, r - q); }
        }
        if (x.empty()) x = " ";
      }
      if (rnd(20) == 0) x.resize(rnd(x.size()));
      const std::clock_t t0 = std::clock();  // prosessortiden: klokketiden blir lang når andre tester bruker maskinen
      loadStep(x, t, I, err);
      const double sec = (double)(std::clock() - t0) / CLOCKS_PER_SEC;
      for (auto& p : t) for (float q : p) if (!std::isfinite(q)) { std::printf("AVVIK %s nr. %d: ugyldig punkt\n", name.c_str(), i); bad++; goto next; }
      next:
      if (sec > 20) { std::printf("TREG %s nr. %d: %.1f s\n", name.c_str(), i, sec); bad++; }
      worst = std::max(worst, sec);
    }
  }
  if (std::getenv("TOM")) { std::printf("%d filer, %d utgaver med en tom enhet\n", n, tried); return empty < 500; }
  if (fuzz) std::printf("%d filer, %d ødelagte utgaver av hver, lengste tid %.1f s\n", n, fuzz, worst); else std::printf("%d STEP-filer, største avvik %.3f %%\n", n, worst);
  return bad || !n;
}
