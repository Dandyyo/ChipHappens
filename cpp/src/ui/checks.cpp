// Kontroller som trenger verktøymålene: se checks.h
#include "checks.h"
#include "../engine/i18n.h"

#include <cmath>
#include <cstring>
#include <map>
#include <set>
#include <tuple>

using namespace nc;

bool leftHand(const std::string& text) {
  const std::string t = " " + upper(text) + " ";
  auto brk = [](char c) { return !(isUp(c) || isDig(c)); };
  auto at = [&](size_t i, const char* w) { return t.compare(i, std::strlen(w), w) == 0; };
  for (size_t i = 1; i + 2 < t.size(); i++) {
    const bool L = at(i, "LEFT") && !isUp(t[i - 1]), V = at(i, "VENSTRE");
    if (L || V) {  // «VENSTRE SIDE» og «LEFT SPINDLE» sier hvor verktøyet brukes
      size_t k = i + (V ? 7 : 4);
      while (k < t.size() && brk(t[k])) k++;
      bool place = false;
      for (const char* w : {"SIDE", "SPIN", "HOVEDSPIN", "KJOKS", "CHUCK"}) if (at(k, w)) place = true;
      if (!place) return true;
    }
    if (t[i] != 'L' || isUp(t[i - 1])) continue;
    if ((t[i + 1] == 'H' && brk(t[i + 2])) || (at(i, "L.H") && brk(t[i + 3]))) return true;  // «LH», «M8LH» og «L.H.»
  }
  return false;
}

std::vector<Prob> spinDirProbs(const Machine& m, const std::vector<ToolDef>& defs, const std::vector<std::string>& texts) {
  std::vector<Prob> r;
  std::set<std::pair<int, int>> seen;  // (dok, linje)
  auto add = [&](const Step& s, const std::string& t, const char* sev) { if (r.size() < 200 && seen.insert({s.doc, s.line}).second) { Prob p; p.doc = s.doc; p.line = s.line; p.sev = sev; p.msg = t; p.run = true; r.push_back(p); } };
  // dreiestål uten valgt retning: samme verktøy på samme spindel og B-vinkel skal gå samme vei
  using K = std::tuple<double, int, int>;
  std::map<K, std::array<int, 2>> cnt;
  auto key = [&](const Step& s) { return K{s.T, s.sp, (int)std::lround(N0(s.B))}; };
  auto cuts = [&](const Step& s) { return s.t > 0 && !s.ref && s.dir != 0 && s.ti >= 0 && s.ti < (int)defs.size(); };
  for (auto& s : m.steps) if (cuts(s) && !s.mill && defs[(size_t)s.ti].turning()) cnt[key(s)][s.dir == 4]++;
  int lastTi = -1; uint8_t lastDir = 0; bool lastMill = false;
  for (auto& s : m.steps) {
    if (!cuts(s)) continue;
    if (s.ti == lastTi && s.dir == lastDir && s.mill == lastMill) continue;  // én melding per verktøy og retning
    lastTi = s.ti; lastDir = s.dir; lastMill = s.mill;
    const ToolDef& d = defs[(size_t)s.ti];
    const std::string M = s.dir == 3 ? tr("med klokken (M3)") : tr("mot klokken (M4)");
    if (d.rot) {
      if (d.rot != s.dir) add(s, "T" + fmt(s.T) + tr(" går ") + M + tr(", men du har satt at verktøyet skal gå ") + (d.rot == 3 ? tr("med klokken") : tr("mot klokken")), "feil");
      continue;
    }
    if (d.round()) {
      if (!m.md->millKnown && s.mill) continue;
      const bool left = s.ti < (int)texts.size() && leftHand(texts[(size_t)s.ti]);
      if ((s.dir == 4) != left) add(s, "T" + fmt(s.T) + " (" + toolKindName(d.kind) + tr(") går ") + M + ". " + (left ? tr("Et venstreskjærende verktøy skal gå mot klokken.") : tr("Et høyreskjærende verktøy skal gå med klokken. Er det venstreskjærende, skriv LH i kommentaren.")), "advarsel");
    } else if (d.turning()) {
      auto& c = cnt[key(s)];
      const int mine = c[s.dir == 4], other = c[s.dir != 4];
      if (other > 0 && mine < other) add(s, "T" + fmt(s.T) + tr(" går ") + M + tr(" her, men motsatt vei ellers i programmet"), "advarsel");
    }
  }
  return r;
}
