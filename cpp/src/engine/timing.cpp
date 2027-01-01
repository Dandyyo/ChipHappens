// Tidsplanlegger: regner ut tiden for hver bevegelse etter at programmet er kjørt.
//  - Ilgang: hver akse går for seg med egen fart og akselerasjon; tregeste akse bestemmer.
//  - Mating: sammenhengende matebevegelser planlegges som én bane med akselerasjon,
//    hjørnefart ut fra vinkelen mellom segmentene (som i en styring med blokkforhåndslesing),
//    grense for fart på B/C og minste behandlingstid per blokk.
//  - Tid uten bevegelse (verktøyskifte, spindel, dvelling, M-koder) ligger som hendelser.
#include <algorithm>
#include <cmath>

#include "machine.h"
#include "i18n.h"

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

Timeline timeline(const Machine* a, int ha, const Machine* b, int hb);
TimeCfg timeDefaults(const std::string& ctl) { return machineDef(ctl).time; }
const std::vector<TimeField> TIME_FIELDS = {
    {"rapX", &TimeCfg::rapX, N_("Ilgang X (mm/min)"), "%.0f", 1, 1e6}, {"rapY", &TimeCfg::rapY, N_("Ilgang Y (mm/min)"), "%.0f", 1, 1e6}, {"rapZ", &TimeCfg::rapZ, N_("Ilgang Z (mm/min)"), "%.0f", 1, 1e6},
    {"rapB", &TimeCfg::rapB, N_("Ilgang B (grader/min)"), "%.0f", 1, 1e6}, {"rapC", &TimeCfg::rapC, N_("Ilgang C (grader/min)"), "%.0f", 1, 1e6},
    {"accRap", &TimeCfg::accRap, N_("Akselerasjon ilgang (m/s²)"), "%.2f", 0.01, 100}, {"accFeed", &TimeCfg::accFeed, N_("Akselerasjon mating (m/s²)"), "%.2f", 0.01, 100},
    {"jdev", &TimeCfg::jdev, N_("Avvik i hjørner (mm)"), "%.3f", 0, 10}, {"minBlock", &TimeCfg::minBlock, N_("Behandlingstid per blokk (ms)"), "%.2f", 0, 1000},
    {"rotFeed", &TimeCfg::rotFeed, N_("Største fart B/C under mating (grader/min)"), "%.0f", 1, 1e6},
    {"toolChange", &TimeCfg::toolChange, N_("Verktøyskifte M6 / G361 (s)"), "%.1f", 0, 600}, {"turret", &TimeCfg::turret, N_("Revolverindeksering (s)"), "%.2f", 0, 600},
    {"spAccMill", &TimeCfg::spAccMill, N_("Fresespindel opp i fart (o/min per s)"), "%.0f", 0, 1e6}, {"spAccTurn", &TimeCfg::spAccTurn, N_("Dreiespindel opp i fart (o/min per s)"), "%.0f", 0, 1e6},
    {"modeChange", &TimeCfg::modeChange, N_("Modusbytte M200/M202 (s)"), "%.2f", 0, 600}, {"mCode", &TimeCfg::mCode, N_("Andre M-funksjoner (s)"), "%.2f", 0, 600},
    {"bIndex", &TimeCfg::bIndex, N_("B-indeksering (s)"), "%.2f", 0, 600}, {"extCall", &TimeCfg::extCall, N_("Program som ikke er åpnet (s)"), "%.1f", 0, 36000},
    {"factor", &TimeCfg::factor, N_("Korreksjon på hele tiden (%)"), "%.1f", 10, 500}};
void TimeCfg::fix() { for (auto& f : TIME_FIELDS) { double& v = this->*f.p; v = v >= f.lo ? std::min(v, f.hi) : f.lo; } }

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
  if (lathe) inferAxes();
  cornerEnd();
  if (opt.ck.comp) checkOffsets();
  checkSpin();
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
    if (s.len <= 1e-9 && rot > 1e-9) {  // bare dreiing i senter: F er grader per minutt
      sec[i] += std::max(rotMax > 0 ? rot / rotMax : 0, s.tcp ? 0 : std::hypot(s.dB, s.dC) / vm);
      continue;
    }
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
  timeSum = acc;
  for (auto& s : steps) if (s.hd == 2) { twoHeads = true; break; }
  if (twoHeads) {  // kanalene går samtidig: totaltiden er den synkroniserte
    Timeline tl = timeline(this, 1, this, 2);
    if (tl.ok) { tsum.total = tl.total; time = tl.total; }
  }
}

namespace {
struct Item { double dur; int kind; double T; int line, doc; std::string code; };
std::vector<Item> channel(const Machine* m, int head) {
  std::vector<Item> o;
  int N = (int)m->steps.size();
  size_t e = 0, w = 0;
  auto ev = m->events; auto wm = m->waitMarks;
  std::stable_sort(ev.begin(), ev.end(), [](auto& a, auto& b) { return a.step < b.step; });
  for (int i = 0; i <= N; i++) {
    for (; e < ev.size() && ev[e].step <= i; e++) if (ev[e].head == head) o.push_back({ev[e].sec * m->opt.tm.factor / 100 / 60, 0, i < N ? m->steps[i].T : 0, ev[e].line, ev[e].doc, ""});
    for (; w < wm.size() && wm[w].step <= i; w++) if (wm[w].head == head) o.push_back({0, 2, 0, wm[w].line, wm[w].doc, wm[w].code});
    if (i < N && m->steps[i].hd == head) o.push_back({m->steps[i].dt, 0, m->steps[i].T, m->steps[i].line, m->steps[i].doc, ""});
  }
  return o;
}
}  // namespace

Timeline timeline(const Machine* a, int ha, const Machine* b, int hb) {
  Timeline r;
  std::vector<Item> c[2] = {channel(a, ha), channel(b, hb)};
  size_t ix[2] = {0, 0};
  double T[2] = {0, 0};
  auto run = [&](int k) {  // kjør kanal k fram til neste ventekode; gir false hvis slutt
    auto& L = r.lane[k];
    while (ix[k] < c[k].size()) {
      Item& it = c[k][ix[k]++];
      if (it.kind == 2) { L.segs.push_back({T[k], T[k], 2, 0, it.line, it.doc, it.code}); return true; }
      if (it.dur <= 0) continue;
      if (!L.segs.empty() && L.segs.back().kind == 0 && L.segs.back().T == it.T && std::fabs(L.segs.back().t1 - T[k]) < 1e-12) L.segs.back().t1 = T[k] + it.dur;
      else L.segs.push_back({T[k], T[k] + it.dur, 0, it.T, it.line, it.doc, ""});
      T[k] += it.dur;
      L.busy += it.dur;
    }
    return false;
  };
  for (int guard = 0; guard < 100000; guard++) {
    bool m0 = run(0), m1 = run(1);
    if (m0 && m1) {
      std::string a0 = r.lane[0].segs.back().code, a1 = r.lane[1].segs.back().code;
      if (a0 != a1 && r.warn.size() < 20) r.warn.push_back(tr("Ventekodene passer ikke sammen: ") + a0 + tr(" mot ") + a1 + tr(". Maskinen vil stå og vente."));
      double t = std::max(T[0], T[1]);
      for (int k = 0; k < 2; k++) if (t > T[k] + 1e-9) { r.lane[k].segs.push_back({T[k], t, 1, 0, r.lane[k].segs.back().line, r.lane[k].segs.back().doc, a0}); r.lane[k].idle += t - T[k]; T[k] = t; }
      continue;
    }
    if (m0 != m1) {
      int k = m0 ? 0 : 1;
      if (r.warn.size() < 20) r.warn.push_back(tr("Ventekoden ") + r.lane[k].segs.back().code + tr(" har ingen motpart i den andre kanalen. Maskinen vil stå og vente."));
      while (run(k)) {}
    }
    break;
  }
  for (int k = 0; k < 2; k++) r.lane[k].end = T[k];
  r.total = std::max(T[0], T[1]);
  r.ok = true;
  return r;
}

}  // namespace nc
