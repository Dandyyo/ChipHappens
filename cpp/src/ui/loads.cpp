// Se loads.h
#include "loads.h"

#include <algorithm>
#include <cmath>

#include "calc.h"

using namespace nc;

std::vector<CutLoad> cutLoads(const Machine& m, const SolidRun& run) {
  const auto& S = m.steps;
  std::vector<CutLoad> r(S.size());
  if (run.vol.size() != S.size() || run.axv.size() != S.size() || run.cut.size() != S.size()) return r;
  auto rad = [&](int i) { return std::hypot(m.pts[(size_t)i * 3], m.pts[(size_t)i * 3 + 1]); };
  auto feed = [&](size_t i) { return S[i].t > 0 && S[i].t != 4 && !S[i].ref && S[i].ti >= 0 && S[i].ti < (int)run.defs.size() && S[i].len > 1e-9 && S[i].rate > 0; };
  // Steget regnes bare for den delen som skar. Et verktøy som så vidt når materialet i enden av bevegelsen,
  // gir ingen virkelig topp: regn minst en fjerdedel av diameteren, og 0,5 mm.
  auto share = [&](size_t i) {
    if (!(run.vol[i] > 0) || !(run.cut[i] > 0)) return 1.0;
    const ToolDef& d = run.defs[(size_t)S[i].ti];
    return std::min(1.0, std::max((double)run.cut[i], d.round() ? std::max(0.5, d.R / 2) : 0.5) / S[i].len);
  };
  for (size_t i0 = 0; i0 < S.size();) {
    if (!feed(i0)) { i0++; continue; }
    size_t i1 = i0;  // sammenhengende mating med samme verktøy
    while (i1 < S.size() && feed(i1) && S[i1].ti == S[i0].ti && S[i1].mill == S[i0].mill && S[i1].sp == S[i0].sp) i1++;
    const ToolDef& d = run.defs[(size_t)S[i0].ti];
    bool est; const int z = toolTeeth(d, est);
    // vindu rundt hvert steg. Like mye til hver side, og aldri over et hopp ut av inngrep.
    size_t a = i0, b = i0;
    double vol = 0, len = 0, t = 0, var = 0, rl = 0, rev = 0;
    auto put = [&](size_t i, double k) { vol += k * run.vol[i]; const double sh = share(i); len += k * S[i].len * sh; t += k * S[i].dt * sh; rev += k * S[i].dt * sh * S[i].rpm; var += k * run.vol[i] * run.axv[i]; rl += k * S[i].len * sh * (rad(S[i].a) + rad(S[i].b)) / 2; };
    for (size_t i = i0; i < i1; i++) {
      const bool self = S[i].len >= 1 && S[i].dt >= 0.5 / 60;
      double V, Ln, T, W, Rl, Om;  // Om: omdreininger
      if (self) { V = run.vol[i]; Ln = S[i].len * share(i); T = S[i].dt * share(i); W = (double)run.vol[i] * run.axv[i]; Rl = Ln * (rad(S[i].a) + rad(S[i].b)) / 2; Om = T * S[i].rpm; }
      else {
        // utvid til vinduet er stort nok
        while (b <= i) put(b++, 1);
        while (b < i1 && (len < 1 || t < 0.5 / 60)) put(b++, 1);
        while (a < i && len - S[a].len * share(a) >= 1 && t - S[a].dt * share(a) >= 0.5 / 60) put(a++, -1);
        V = std::max(0.0, vol); Ln = len; T = t; W = std::max(0.0, var); Rl = rl; Om = rev;
      }
      CutLoad& c = r[i];
      if (V < 1e-4 * Ln || Ln <= 0 || T <= 0 || run.vol[i] <= 0) continue;
      const double n = Om / T, rate = Ln / T;  // virkelig turtall (S er skjærefarten ved G96) og fart, med akselerasjon
      c.in = true; c.q = (float)(V / 1000 / T);
      if (n < 1e-6) continue;
      if (S[i].mill && d.round()) {
        if (d.kind == ToolDef::DRILL || d.kind == ToolDef::SPOT || d.kind == ToolDef::REAM || d.kind == ToolDef::TAP) {
          c.fz = (float)(rate / n / z); c.ap = (float)d.R; c.ae = (float)(2 * d.R); c.hex = (float)(c.fz * std::sin((d.kind == ToolDef::REAM ? 90 : d.ang) / 2 * calc::RAD));
        } else {
          const double D = 2 * d.R, ap = std::max(0.02, std::sqrt(12 * W / std::max(1e-12, V))), cr = d.kind == ToolDef::BALL || d.kind == ToolDef::LOLLI ? d.R : std::min(d.cr, d.R);
          const double De = calc::effDia(D, cr, ap), ae = std::min(De, V / (Ln * ap)), kr = cr > 0 && ap < cr ? calc::krRadius(ap, cr) : d.kind == ToolDef::FACE && d.kr > 0 ? d.kr : 90;
          c.fz = (float)(rate / n / z); c.ap = (float)ap; c.ae = (float)ae; c.hex = (float)calc::hex(c.fz, ae, De, kr);
        }
      } else if (d.round()) {  // bor på dreiesenter
        c.fz = (float)(rate / n / z); c.ap = (float)d.R; c.ae = (float)(2 * d.R); c.hex = (float)(c.fz * std::sin(d.ang / 2 * calc::RAD));
      } else {
        const double R = Rl / Ln, ap = R > 0.05 ? V / (2 * calc::PI * R * Ln) : 0, f = rate / n;
        const int si = i < run.shapeOf.size() ? run.shapeOf[i] : -1;
        double kr = d.sa >= 0 && si >= 0 && run.shapes[(size_t)si].kr > 0 ? std::min(175.0, run.shapes[(size_t)si].kr) : d.kr > 0 ? d.kr : 90;
        if (d.kind == ToolDef::TURN && ap < d.R) kr = std::min(kr, calc::krRadius(ap, d.R));
        c.fz = (float)f; c.ap = (float)ap; c.ae = (float)f; c.hex = (float)(f * std::sin(kr * calc::RAD));
      }
      c.a = S[i].mill && d.round() ? (float)(c.ap * c.hex) : (float)(c.ap * c.fz);
    }
    i0 = i1;
  }
  return r;
}

std::vector<LoadPeak> loadPeaks(const Machine& m, const std::vector<CutLoad>& L, int val, double factor, std::vector<double>& usual) {
  std::vector<LoadPeak> r;
  std::vector<std::vector<std::pair<float, double>>> H(m.tools.size());
  for (size_t i = 0; i < L.size(); i++) if (L[i].in && m.steps[i].ti >= 0 && m.steps[i].ti < (int)H.size() && loadVal(L[i], val) > 0) H[(size_t)m.steps[i].ti].push_back({loadVal(L[i], val), m.steps[i].dt});
  usual.assign(H.size(), 0);
  for (size_t k = 0; k < H.size(); k++) {
    std::sort(H[k].begin(), H[k].end());
    double t = 0, s = 0;
    for (auto& q : H[k]) t += q.second;
    for (auto& q : H[k]) if ((s += q.second) >= t / 2) { usual[k] = q.first; break; }
  }
  for (size_t i = 0; i < L.size(); i++) {
    const int k = m.steps[i].ti;
    if (!L[i].in || k < 0 || k >= (int)usual.size() || usual[(size_t)k] <= 0) continue;
    const double v = loadVal(L[i], val);
    if (v < factor * usual[(size_t)k]) continue;
    if (!r.empty() && r.back().ti == k && (int)i <= r.back().end + 3) { r.back().end = (int)i; if (v > r.back().val) { r.back().val = v; r.back().step = (int)i; } continue; }
    LoadPeak p; p.step = p.end = (int)i; p.ti = k; p.val = v; p.usual = usual[(size_t)k];
    r.push_back(p);
  }
  return r;
}
