// Tidsplanlegger: regner ut tiden for hver bevegelse etter at programmet er kjørt.
//  - Ilgang: hver akse går for seg med egen fart og akselerasjon; tregeste akse bestemmer.
//  - Mating: sammenhengende matebevegelser planlegges som én bane med akselerasjon,
//    hjørnefart ut fra vinkelen mellom segmentene (som i en styring med blokkforhåndslesing),
//    grense for fart på B/C og minste behandlingstid per blokk.
//  - Tid uten bevegelse (verktøyskifte, spindel, dvelling, M-koder) ligger som hendelser.
#include <algorithm>
#include <cmath>

#include "machine.h"

namespace nc {

namespace {
// Tid for strekning d med start-/sluttfart v0/v1, toppfart vm og akselerasjon a (s)
double trap(double d, double v0, double v1, double vm, double a) {
  if (d <= 0) return 0;
  if (vm <= 0) return 0;
  if (a <= 0) return d / vm;
  v0 = std::min(v0, vm); v1 = std::min(v1, vm);
  double vp2 = (2 * a * d + v0 * v0 + v1 * v1) / 2;
  double vp = std::sqrt(std::max(0.0, vp2));
  if (vp <= vm) return std::max(0.0, (vp - v0) / a) + std::max(0.0, (vp - v1) / a);
  double da = (vm * vm - v0 * v0) / (2 * a), dd = (vm * vm - v1 * v1) / (2 * a);
  return (vm - v0) / a + (vm - v1) / a + (d - da - dd) / vm;
}
// Akse fra stillstand til stillstand
double axisTime(double d, double vmax, double a) { return trap(std::fabs(d), 0, 0, vmax, a); }
}  // namespace

TimeCfg timeDefaults(const std::string& ctl) {
  TimeCfg c;
  if (ctl == "ntx") {  // DMG Mori NTX 1000/2000: anslag
    c.rapX = 50000; c.rapY = 40000; c.rapZ = 50000; c.rapB = 10800; c.rapC = 36000; c.toolChange = 6; c.turret = 1;
  } else if (ctl == "qt") {  // Mazak QuickTurn 250MY: anslag
    c.rapX = 30000; c.rapY = 10000; c.rapZ = 33000; c.rapC = 36000; c.turret = 0.6; c.toolChange = 0.6; c.spAccTurn = 1500; c.spAccMill = 6000;
  } else if (ctl == "fl") {  // Fanuc dreiebenk med C og Y: anslag
    c.rapX = 24000; c.rapY = 10000; c.rapZ = 30000; c.rapC = 36000; c.turret = 1.0; c.toolChange = 1.0; c.spAccTurn = 1000; c.spAccMill = 5000;
  }
  return c;
}

void Machine::finish() {
  const TimeCfg& c = opt.tm;
  int N = (int)steps.size();
  tsum = TimeSum();
  if (opt.legacyTime) {
    double acc = 0;
    for (auto& s : steps) { acc += s.dt; s.t1 = acc; if (s.t == 0) tsum.rapid += s.dt; else tsum.cut += s.dt; }
    tsum.total = time;
    return;
  }
  // hendelser per steg
  std::vector<double> evAt(N + 1, 0.0);
  std::vector<char> brk(N + 1, 0);
  for (auto& e : events) {
    int k = std::min(e.step, N);
    evAt[k] += e.sec;
    if (e.sec > 0) brk[k] = 1;
  }
  const double aR = c.accRap * 1000, aF = std::max(1.0, c.accFeed * 1000);  // mm/s²
  const double rotMax = c.rotFeed / 60;  // grader/s
  std::vector<double> sec(N, 0.0);
  // Ilgang og gjenging
  for (int i = 0; i < N; i++) {
    Step& s = steps[i];
    if (s.t == 0) {
      double tx = axisTime(s.dm[0], c.rapX / 60, aR), ty = axisTime(s.dm[1], c.rapY / 60, aR), tz = axisTime(s.dm[2], c.rapZ / 60, aR);
      double tb = s.dB > 1e-9 ? axisTime(s.dB, c.rapB / 60, c.rapB / 60 / 0.25) : 0;
      double tc = s.dC > 1e-9 ? axisTime(s.dC, c.rapC / 60, c.rapC / 60 / 0.25) : 0;
      sec[i] = std::max({tx, ty, tz, tb, tc});
    } else if (s.t == 4 && s.rate > 0) sec[i] = s.len / (s.rate / 60);
  }
  // Mating: kjeder av sammenhengende matebevegelser
  struct Seg { double l, vm; double u[3]; int step; };
  std::vector<Seg> seg;
  std::vector<double> vj;  // fart inn i segment j
  auto flush = [&]() {
    int n = (int)seg.size();
    if (!n) return;
    vj.assign(n + 1, 0.0);
    // hjørnefart
    for (int j = 1; j < n; j++) {
      const Seg &p = seg[j - 1], &q = seg[j];
      double cosT = -(p.u[0] * q.u[0] + p.u[1] * q.u[1] + p.u[2] * q.u[2]);
      double v;
      if (cosT > 0.999999) v = 0;
      else if (cosT < -0.999999) v = 1e30;
      else {
        double sh = std::sqrt(0.5 * (1 - cosT));
        v = std::sqrt(aF * c.jdev * sh / std::max(1e-9, 1 - sh));
      }
      vj[j] = std::min({v, p.vm, q.vm});
    }
    vj[0] = 0; vj[n] = 0;
    // bakover: kan bremse ned til neste
    for (int j = n - 1; j >= 0; j--) vj[j] = std::min(vj[j], std::sqrt(vj[j + 1] * vj[j + 1] + 2 * aF * seg[j].l));
    // forover: kan akselerere fra forrige
    for (int j = 0; j < n; j++) vj[j + 1] = std::min(vj[j + 1], std::sqrt(vj[j] * vj[j] + 2 * aF * seg[j].l));
    for (int j = 0; j < n; j++) sec[seg[j].step] += trap(seg[j].l, vj[j], vj[j + 1], seg[j].vm, aF);
    seg.clear();
  };
  for (int i = 0; i < N; i++) {
    Step& s = steps[i];
    bool feed = s.t >= 1 && s.t <= 3 && s.rate > 0;
    if (!feed || brk[i]) flush();
    if (!feed) continue;
    double vm = s.rate / 60;
    double rot = std::max(s.dB, s.dC);
    if (rot > 1e-9 && s.len > 1e-9 && rotMax > 0) vm = std::min(vm, s.len * rotMax / rot);  // B/C kan ikke gå fortere
    if (s.len <= 1e-12 && rot > 1e-9 && rotMax > 0) { sec[i] += rot / rotMax; continue; }
    for (int j = s.a; j < s.b; j++) {
      const double* p0 = &pts[j * 3];
      const double* p1 = &pts[(j + 1) * 3];
      double d[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
      double l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
      if (l < 1e-9) continue;
      seg.push_back({l, vm, {d[0] / l, d[1] / l, d[2] / l}, i});
    }
  }
  flush();
  // Behandlingstid per blokk, korreksjon og summer
  const double k = c.factor / 100.0, mb = c.minBlock / 1000;
  double acc = 0;
  for (auto& t : tools) { t.rap = 0; t.cut = 0; t.other = 0; }
  for (int i = 0; i < N; i++) {
    Step& s = steps[i];
    double t = sec[i];
    if (s.len > 1e-9 || s.dB > 1e-9 || s.dC > 1e-9) t = std::max(t, mb);
    s.dt = t * k / 60;
    acc += evAt[i] * k / 60;
    acc += s.dt;
    s.t1 = acc;
    if (s.t == 0) tsum.rapid += s.dt; else if (s.t == 4) tsum.thread += s.dt; else tsum.cut += s.dt;
    if (s.ti >= 0 && s.ti < (int)tools.size()) { Tool& tl0 = tools[s.ti]; if (s.t == 0) tl0.rap += s.dt; else tl0.cut += s.dt; }
  }
  acc += evAt[N] * k / 60;
  for (auto& e : events) {
    tsum.kind[e.kind] += e.sec * k / 60;
    int si = std::min(e.step, N - 1);
    int ti = si >= 0 && si < N ? steps[si].ti : (int)tools.size() - 1;
    if (ti >= 0 && ti < (int)tools.size()) tools[ti].other += e.sec * k / 60;
  }
  tsum.total = acc;
  time = acc;
}

}  // namespace nc
