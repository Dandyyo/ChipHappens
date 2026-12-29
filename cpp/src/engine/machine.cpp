#include "machine.h"

#include <algorithm>
#include <climits>
#include <cstring>
#include <ctime>
#include <regex>

namespace nc {

namespace {
inline int Li(char c) { return c - 'A'; }
constexpr int NW = 52;
inline V3 rotC(const V3& p, double a) {
  if (!a) return p;
  double c = std::cos(a * D2R), s = std::sin(a * D2R);
  return {p[0] * c - p[1] * s, p[0] * s + p[1] * c, p[2]};
}
M3 mul3(const M3& a, const M3& b) {
  M3 r{};
  for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
  return r;
}
M3 axm(double x, double y, double z, double w) {
  double l = std::sqrt(x * x + y * y + z * z);
  if (!l) return axm(0, 0, 1, w);
  x /= l; y /= l; z /= l;
  double c = std::cos(w * D2R), s = std::sin(w * D2R), t = 1 - c;
  return M3{V3{t * x * x + c, t * x * y - s * z, t * x * z + s * y}, V3{t * x * y + s * z, t * y * y + c, t * y * z - s * x}, V3{t * x * z - s * y, t * y * z + s * x, t * z * z + c}};
}
inline double hyp3(const V3& a, const V3& b) { return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2])); }
const int ARGV[26] = {1, 2, 3, 7, 8, 9, 0, 11, 4, 5, 6, 0, 13, 0, 0, 0, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26};  // A..Z -> #nr
inline int argOf(char L) { return L >= 'A' && L <= 'Z' ? ARGV[L - 'A'] : 0; }
bool contains(const std::vector<int>& v, int g) { return std::find(v.begin(), v.end(), g) != v.end(); }
std::string gName(int g10v) { return jsNum(g10v / 10.0); }
}  // namespace

const char* const TIME_KIND_NAMES[TK_N] = {"Verktøyskifte", "Spindelstart og -stopp", "Dvelling", "Modusbytte", "M-funksjoner", "B-indeksering", "Program som ikke er åpnet"};

Machine::Machine(const std::vector<const Doc*>& docs, int main, const Opt& o) : opt(o) {
  for (auto d : docs) all.push_back(index(*d));
  ix = all.empty() ? nullptr : all[0].get();
  for (auto& a : all) if (a->docId == main) ix = a.get();
  if (!ix) { done = true; return; }
  ctl = ix->ctl;
  maz = isMaz(ctl); itx = ctl == "maz";
  {  // bakdokke: M21=frem
    static const std::regex re("M\\s*(\\d+)\\s*=\\s*(\\w+)", std::regex::icase);
    for (std::sregex_iterator it(opt.tail.begin(), opt.tail.end(), re), e; it != e; ++it) {
      std::string w = lower((*it)[2].str());
      tail[(int)toLL((*it)[1].str())] = startsWith(w, "frem") || startsWith(w, "fram") || startsWith(w, "inn") || startsWith(w, "på") || startsWith(w, "on");
    }
  }
  mt = isMT(ctl); tl_ = ctl != "mill"; lathe = tl_ && ctl != "maz"; dia = tl_;
  for (auto& b : ix->bl) if (b->hasG(3610) || b->hasG(3620) || b->hasM(6)) { atc = true; break; }
  hm = tl_ ? V3{opt.home[0] ? opt.home[0] : 100, opt.home[1], opt.home[2]} : opt.home;
  mp = hm;
  mod.plane = tl_ ? 18 : 17; mod.fm = lathe ? 95 : 94;
  {
    static const std::regex re("([GM])\\s*(\\d+(?:\\.\\d)?)\\s*=\\s*O?(\\d+)", std::regex::icase);
    for (std::sregex_iterator it(opt.links.begin(), opt.links.end(), re), e; it != e; ++it) {
      char k = up((*it)[1].str()[0]);
      double g = std::strtod((*it)[2].str().c_str(), nullptr);
      long long n = toLL((*it)[3].str());
      if (k == 'G') linksG[g10(g)] = n; else linksM[(int)g] = n;
    }
  }
  sync();
  const Prog* pr = nullptr;
  if (opt.prog >= 0) for (auto& q : ix->progs) if (q.start == opt.prog) pr = &q;
  if (!pr && !ix->progs.empty()) pr = &ix->progs[0];
  if (pr) fr.push_back(Frame{ix, pr, pr->start, std::make_shared<Loc>(), 0, 1});
  else done = true;
  lastRot = abc;
  if (pr) for (auto& [k, val] : opt.start) {
    if (isNil(val)) continue;
    bool num = !k.empty();
    for (char c : k) if (!isDig(c)) num = false;
    try { set(num ? VK{false, toLL(k), ""} : VK{true, 0, k}, val, true); } catch (const NCError&) {}
  }
}

void Machine::warn(const std::string& msg, const std::string& sev, bool once) {
  int doc = fr.empty() ? ix->docId : fr.back().ix->docId;
  std::string k = once ? msg : msg + std::to_string(line) + ":" + std::to_string(doc);
  if (seen.count(k)) return;
  seen.insert(k);
  if (probs.size() < 500) probs.push_back({doc, line, sev, msg});
}

/* ---------- Variabler ---------- */
std::string Machine::key(const VK& n) {
  if (n.str) return "#<" + n.name + ">";
  if (n.n >= 1 && n.n <= 33) return progName(*top().p, *top().ix) + "#" + std::to_string(n.n);
  return "#" + std::to_string(n.n);
}
double Machine::axv(const V3& q, int i) const {
  if (i < 3) return i == 0 ? q[0] * xs() : q[i];
  double a = abc[i - 3];
  return isNil(a) || a == 0 ? 0 : a;
}
double Machine::get(const VK& k0) {
  VK k = k0;
  if (k.str) {
    auto it = names.find(k.name);
    if (it != names.end()) k = VK{false, it->second, ""};
    else { auto j = vs.find(k.name); return j == vs.end() ? NIL : j->second; }
  }
  long long n = k.n;
  if (n == 0 || n == 3100) return NIL;
  if (n < 0) fail("Ugyldig variabel #" + std::to_string(n));
  if (n <= 33) return top().loc->v[n];
  const Mod& m = mod;
  if (n >= 5001 && n <= 5006) return axv(p, int(n - 5001));
  if (n >= 5041 && n <= 5046) return axv(p, int(n - 5041));
  if (n >= 5021 && n <= 5026) return axv(V3{mp[0] - hm[0], mp[1] - hm[1], mp[2] - hm[2]}, int(n - 5021));
  if (n >= 5061 && n <= 5066) return axv(skipP ? *skipP : p, int(n - 5061));
  if ((n >= 4001 && n <= 4130) || (n >= 4201 && n <= 4330)) {
    int kk = int((n - 4000) % 200);
    switch (kk) {
      case 1: return cyc ? cyc->g / 10.0 : (m.mot > 200 && lathe ? m.mot - 200 : m.mot);
      case 2: return m.plane; case 3: return m.abs; case 5: return m.fm; case 6: return m.unit; case 7: return m.comp;
      case 8: return m.len / 10.0; case 9: return cyc ? cyc->g / 10.0 : 80; case 10: return m.ret; case 12: return m.wcs;
      case 107: return m.D; case 109: return m.F; case 111: return m.H; case 113: return isNil(m.M) ? 0 : m.M; case 114: return isNil(m.N) ? 0 : m.N;
      case 115: { auto& o = ix->progs.empty() ? ProgId() : ix->progs[0].o; return o.has && !o.str ? (double)o.n : 0; }
      case 119: return m.S; case 120: return m.T; case 130: return m.wp;
    }
    return 0;
  }
  if (n == 3001) return jsRound((time - t1) * 60000);
  if (n == 3002) return (time - t2) / 60;
  if (maz && (n == 3020 || n == 3022)) return m.T;
  auto it = v.find(n);
  if (it != v.end()) return it->second;
  if (n == 3011 || n == 3012) {
    std::time_t t = std::time(nullptr);
    std::tm lt = *std::localtime(&t);
    return n == 3011 ? (lt.tm_year + 1900) * 10000.0 + (lt.tm_mon + 1) * 100 + lt.tm_mday : lt.tm_hour * 10000.0 + lt.tm_min * 100 + lt.tm_sec;
  }
  if (n >= 100 && n <= 999) return NIL;
  return 0;
}
void Machine::set(VK n, double val, bool silent) {
  if (n.str) { auto it = names.find(n.name); if (it != names.end()) n = VK{false, it->second, ""}; }
  if (!n.str) {
    long long k = n.n;
    if (k == 0) fail("#0 kan ikke tilordnes");
    if ((k >= 4001 && k <= 4330) || (k >= 5001 && k <= 5086)) fail("#" + std::to_string(k) + " er skrivebeskyttet");
    if (k > 33 && k < 100) fail("#" + std::to_string(k) + " finnes ikke (lokale er #1–#33, felles fra #100)");
    if (k == 3000) {
      std::string c = cur && !cur->cm.empty() ? cur->cm[0].t : "";
      alarm = true;
      warn("Alarm " + fmt(val) + ": " + (c.empty() ? "uten tekst" : c) + " (#3000)", "feil", false);
      done = true;
      return;
    }
    if (k == 3001 || k == 3002) { (k == 3001 ? t1 : t2) = time - N0(val) / (k == 3001 ? 60000.0 : 1.0 / 60); return; }
    if (k == 3006) { warn("Stopp med melding: " + (cur && !cur->cm.empty() ? cur->cm[0].t : fmt(val)), "info", false); return; }
  }
  bool loc = !n.str && n.n <= 33;
  if (loc) { if (n.n >= 1) top().loc->v[n.n] = val; }
  else if (n.str) vs[n.name] = val;
  else v[n.n] = val;
  std::string k = key(n);
  auto it = hist.find(k);
  if (it == hist.end()) { it = hist.emplace(k, Hist{}).first; it->second.key = k; it->second.n = n; histOrder.push_back(k); }
  Hist& h = it->second;
  h.w++;
  if (h.x.size() < 20000) { h.i.push_back(silent ? 0 : (int)tl.size()); h.x.push_back(val); }
  h.last = val;
  if (!isNil(val)) { h.min = std::min(h.min, val); h.max = std::max(h.max, val); }
  if (!n.str && ((n.n >= 5201 && n.n <= 5328) || (n.n >= 7001 && n.n <= 7960) || (n.n >= 14001 && n.n <= 19986))) sync();
}

/* ---------- Koordinater ---------- */
double Machine::off(int i) {
  const Mod& m = mod;
  long long b = m.wp ? (m.wp <= 48 ? 7001 + (m.wp - 1) * 20 : 14001 + (m.wp - 1) * 20) : 5221 + (m.wcs - 54) * 20;
  double d = i == 0 && lathe ? 2 : 1;
  auto g = [&](long long k) { auto it = v.find(k); return it == v.end() || isNil(it->second) ? 0.0 : it->second; };
  return (g(b + i) + g(5201 + i)) / d + g52[i] + sh[i];
}
std::array<int, 3> Machine::axes() const {
  int p = mod.plane;
  if (p == 17) return {0, 1, 2};
  if (p == 18) return {2, 0, 1};
  return {1, 2, 0};
}
V3 Machine::fwd(const V3& pp) {
  V3 q = pp;
  if (mir) for (int i = 0; i < 3; i++) if (!isNil((*mir)[i])) q[i] = 2 * (*mir)[i] - q[i];
  if (scl) for (int i = 0; i < 3; i++) q[i] = scl->c[i] + (q[i] - scl->c[i]) * scl->k[i];
  if (rot) {
    V3 d = rot->o ? q : V3{q[0] - rot->c[0], q[1] - rot->c[1], q[2] - rot->c[2]};
    for (int i = 0; i < 3; i++) q[i] = rot->c[i] + rot->m[i][0] * d[0] + rot->m[i][1] * d[1] + rot->m[i][2] * d[2];
  }
  for (int i = 0; i < 3; i++) q[i] += off(i);
  return q;
}
V3 Machine::inv(const V3& m) {
  V3 q{m[0] - off(0), m[1] - off(1), m[2] - off(2)};
  if (rot) {
    V3 d{q[0] - rot->c[0], q[1] - rot->c[1], q[2] - rot->c[2]};
    for (int i = 0; i < 3; i++) q[i] = (rot->o ? 0 : rot->c[i]) + rot->m[0][i] * d[0] + rot->m[1][i] * d[1] + rot->m[2][i] * d[2];
  }
  if (scl) for (int i = 0; i < 3; i++) q[i] = scl->c[i] + (q[i] - scl->c[i]) / (scl->k[i] ? scl->k[i] : 1);
  if (mir) for (int i = 0; i < 3; i++) if (!isNil((*mir)[i])) q[i] = 2 * (*mir)[i] - q[i];
  return q;
}
// C/U i absolutt: styringen går korteste vei rundt (C358 -> C1 er +3 grader). Ikke under sylinder- eller polarinterpolasjon.
double Machine::roll(double t, double c, bool abs) const {
  if (!abs || (!isNil(cyl) && cyl) || g12 || isNil(c) || !std::isfinite(c)) return t;
  double d = std::fmod(std::fmod(t - c, 360) + 540, 360) - 180;
  return c + (d == -180 ? 180 : d);
}

/* ---------- Bevegelse ---------- */
void Machine::emit(int t, const std::vector<Pt>& list, bool ref, int ln) {
  cornerEnd();
  if (cap) { cap->push_back({t, list, line}); auto& l = list.back(); p = {l.x, l.y, l.z}; return; }
  bool on = cOn();
  if (on && std::fabs(ang() - cl) > 3600) cl = ang() - 360;
  double sA = on ? cl : 0, eA = on ? ang() : 0;
  int n = (int)list.size(), a = (int)pts.size() / 3;
  V3 m0 = mp, mstart = mp;
  double qa = sA;
  V3 q = rotC(m0, qa);
  double len = 0;
  uint8_t bad = 0;
  pts.insert(pts.end(), q.begin(), q.end());
  for (int k = 0; k < n; k++) {
    const Pt& c = list[k];
    V3 cv{c.x, c.y, c.z};
    V3 m1 = ref ? cv : fwd(cv);
    if (opt.lim && !(ref && !opt.lim->m)) bad |= limit(c, m1, ref);
    if (opt.lim && k == n - 1) bad |= limitRot();
    double ra = c.hasR ? c.r : sA + (eA - sA) * (k + 1) / n;
    int ns = std::min(400, std::max(1, (int)std::ceil(std::fabs(ra - qa) / 3)));
    for (int j = 1; j <= ns; j++) {
      double f = double(j) / ns;
      V3 base = ns == 1 ? m1 : V3{m0[0] + (m1[0] - m0[0]) * f, m0[1] + (m1[1] - m0[1]) * f, m0[2] + (m1[2] - m0[2]) * f};
      V3 r = rotC(base, qa + (ra - qa) * f);
      len += hyp3(r, q);
      pts.insert(pts.end(), r.begin(), r.end());
      q = r;
    }
    m0 = m1; qa = ra;
  }
  cl = ang(); mp = m0;
  if (ref) { sync(); refw = p; }
  else { auto& l = list.back(); p = {l.x, l.y, l.z}; }
  const Mod& m = mod;
  double inch = m.unit == 20 ? 25.4 : 1, rate = opt.rapid / inch;
  if (t > 0) {
    double rpm = m.S;
    if (m.css == 96) {
      double d = std::max(0.5, std::fabs(mp[0]) * 2 * inch);
      rpm = m.S * 1000 * (inch > 1 ? 0.3048 : 1) / (PI * d);
      if (m.smax) rpm = std::min(rpm, m.smax);
    }
    if (!opt.legacyTime && !ref) checkSpeed(rpm);
    rate = m.fm == 95 ? m.F * rpm : m.F;
    if (!(rate > 0)) {
      if (len > 1e-6) warn(m.F > 0 ? "Matebevegelse per omdreining uten turtall (S)" : "Matebevegelse uten F – mating er 0", "advarsel");
      rate = 0;
    }
  }
  double dt = rate > 0 ? len / rate * (t > 0 ? (opt.tf ? opt.tf : 100) / 100 : 1) : 0;
  if (opt.legacyTime) time += dt;
  else if (rate > 0) time += len / rate;  // foreløpig klokke for #3001 under kjøring
  Step s;
  s.t = (uint8_t)t; s.a = a; s.b = (int)pts.size() / 3 - 1; s.line = ln >= 0 ? ln : line; s.doc = top().ix->docId;
  s.T = m.T; s.F = m.F; s.S = m.S; s.len = len; s.dt = dt; s.ref = ref;
  s.w = m.wp ? "54.1P" + std::to_string(m.wp) : std::to_string(m.wcs);
  s.B = abc[1]; s.C = ang();
  if (mt) s.hasV = vec(eA, s.v);
  if (s.hasV && !(rot && rot->twp && rot->al)) {
    double b1 = tilt(), b0 = b1;
    if ((m.len == 434 || m.len == 435) && t > 0 && !isNil(lastRot[1])) b0 = ctl == "ntx" ? 90 + lastRot[1] : lastRot[1];
    double r1 = tcpFix() ? ang() : eA, r0 = tcpFix() ? r1 : sA;
    if (std::fabs(b1 - b0) > 1e-4 || std::fabs(r1 - r0) > 1e-4) {
      double o = std::floor(r0 / 360) * 360;  // små tall gir full nøyaktighet i float
      s.rotV = true; s.a0 = (float)(r0 - o); s.a1 = (float)(r1 - o); s.b0 = (float)b0; s.b1 = (float)b1;
    }
  }
  if (!mt) { double o = std::floor(sA / 360) * 360; s.a0 = (float)(sA - o); s.a1 = (float)(eA - o); }  // brukes av inferAxes
  s.hd = head; s.sp = sp; s.k = (int)tools.size(); s.tin = tin; s.lim = bad;
  s.rate = t > 0 ? rate : 0;
  s.dm = {mp[0] - mstart[0], mp[1] - mstart[1], mp[2] - mstart[2]};
  auto rd = [](double a, double b) { return std::fabs(N0(a) - N0(b)); };
  s.dB = rd(abc[1], lastRot[1]);
  s.dC = std::max(rd(abc[2], lastRot[2]), rd(abc[3], lastRot[3]));
  lastRot = abc;
  s.tcp = m.len == 434 || m.len == 435;
  s.mill = cm || spinMode == 0;
  s.dir = spinDir[(size_t)std::max(0, std::min(2, itx ? spinMode : ctl != "ntx" && cm ? 0 : 1))];
  s.comp = (uint8_t)m.comp; s.plane = (uint8_t)m.plane;
  if (t > 0 && !ref && len > 1e-6 && opt.spinCheck && !opt.legacyTime && !spinRun[0] && !spinRun[1] && !spinRun[2] && !(m.mot == 33 || t == 4))
    warn("Matebevegelse mens ingen spindel går", "advarsel");
  if (tool < 0) mkTool(m.T, line, -1);
  s.ti = tool;
  Tool& tl0 = tools[tool];
  if (t == 0) tl0.rap += dt; else { tl0.cut += dt; tl0.n++; if (!ref) tl0.zmin = std::min(tl0.zmin, q[2]); }
  steps.push_back(std::move(s));
  if ((long long)steps.size() >= opt.maxSteps) { warn("Stoppet etter " + thousands(opt.maxSteps) + " bevegelser", "advarsel"); done = true; }
}
V3 stepAxis(const Step& s, double f) {
  if (!s.rotV) return s.v;
  double b = s.b0 + (double)(s.b1 - s.b0) * f, a = s.a0 + (double)(s.a1 - s.a0) * f;
  return rotC(V3{std::sin(b * D2R), 0, std::cos(b * D2R)}, a);
}
// Dreiemaskiner uten B-akse sier ikke hvilken vei roterende verktøy peker. Finn det av bevegelsene:
// et tverrgående verktøy går inn og ut langs X, et aksialt langs Z.
void Machine::inferAxes() {
  const size_t N = steps.size();
  for (size_t i = 0; i < N;) {
    const Step& s0 = steps[i];
    if (!s0.mill || s0.hasV || s0.ref) { i++; continue; }
    size_t j = i;
    while (j < N && steps[j].mill && steps[j].ti == s0.ti && steps[j].sp == s0.sp && (!steps[j].hasV || steps[j].ref)) j++;
    double vote = 0;  // > 0: tverrgående
    for (size_t q = i; q < j; q++) {
      const Step& s = steps[q];
      if (s.ref) continue;
      double z0 = pts[s.a * 3 + 2], z1 = pts[s.b * 3 + 2], r0 = std::hypot(pts[s.a * 3], pts[s.a * 3 + 1]), r1 = std::hypot(pts[s.b * 3], pts[s.b * 3 + 1]);
      double dz = std::fabs(z1 - z0), dr = std::fabs(r1 - r0);
      double w = s.t == 0 ? (q > i && steps[q - 1].t > 0 ? 2 : 0) : (q > i && steps[q - 1].t == 0 ? 1 : 0);  // retrett teller mer enn innstikk
      if (w > 0 && dz + dr > 0.01) { if (dr > 20 * dz) vote += w; else if (dz > 20 * dr) vote -= w; }
      if (s.t > 0) vote += s.plane == 19 ? 0.5 : s.plane == 17 ? -0.5 : 0;
      // buer og skrå linjer på tvers av aksen med fast Z og skiftende radius: planfresing i enden
      if (s.t > 0 && dz < 1e-6 && dr > 0.01 && std::fabs(s.a1 - s.a0) > 0.01) vote -= 0.5;
      if (s.t > 0 && dr < 1e-6 && dz > 0.01 && std::fabs(s.a1 - s.a0) > 0.01) vote += 1;  // spor rundt omkretsen
    }
    for (size_t q = i; q < j; q++) {
      Step& s = steps[q];
      if (s.ref) continue;
      if (vote > 0) {
        s.b0 = s.b1 = 90; s.rotV = std::fabs(s.a1 - s.a0) > 1e-4;
        Step e = s; e.rotV = true;
        s.v = stepAxis(e, 1); s.hasV = true;
      } else { s.v = {0, 0, 1}; s.hasV = true; }
    }
    i = std::max(j, i + 1);
  }
}
// Endebegrensninger for X, Y og Z, som akseverdier (før C-rotasjon). X i diameter på dreiemaskiner. Bitmaske: 1 = X, 2 = Y, 4 = Z.
// I arbeidskoordinater hoppes G28/G30/G53 over, fordi simulatoren ikke vet hvor referansepunktet ligger fra nullpunktet.
void Machine::limitHit(char ax, double val, double b0, double b1) {
  bool lo = !isNil(b0) && val < b0;
  std::string k = std::to_string(top().ix->docId) + ":" + std::to_string(line) + ax;
  if (lseen.count(k) || lseen.size() >= 300) return;
  lseen.insert(k);
  warn(std::string(1, ax) + " " + fmt(val, 3) + " er utenfor endebegrensningen (" + (lo ? "min " + fmt(b0, 3) : "maks " + fmt(b1, 3)) + ")", "feil", false);
}
uint8_t Machine::limit(const Pt& c, const V3& m1, bool ref) {
  const Limits& L = *opt.lim;
  double w[3];
  if (L.m) { w[0] = (m1[0] - hm[0]) * xs(); w[1] = m1[1] - hm[1]; w[2] = m1[2] - hm[2]; }
  else { V3 q = ref ? inv(m1) : V3{c.x, c.y, c.z}; w[0] = q[0] * xs(); w[1] = q[1]; w[2] = q[2]; }
  uint8_t bad = 0;
  const double cv[3] = {c.x, c.y, c.z};
  const bool on[3] = {L.x, L.y, L.z};
  const double lo[3] = {L.x0, L.y0, L.z0}, hi[3] = {L.x1, L.y1, L.z1};
  for (int i = 0; i < 3; i++) {
    if (!on[i] || (i == 1 && (g12 || (!isNil(cyl) && cyl && cOn())))) continue;
    if (!L.m && refw && std::fabs(cv[i] - (*refw)[i]) < 1e-6) continue;  // aksen står fortsatt der G28/G53 sendte den
    if ((!isNil(lo[i]) && w[i] < lo[i] - 1e-6) || (!isNil(hi[i]) && w[i] > hi[i] + 1e-6)) {
      bad |= 1 << i;
      limitHit("XYZ"[i], w[i], lo[i], hi[i]);
    }
  }
  return bad;
}
// B og C. C regnes rundt: C370 er det samme som C10, så grensene gjelder bare når området er mindre enn en hel omdreining.
uint8_t Machine::limitRot() {
  const Limits& L = *opt.lim;
  uint8_t bad = 0;
  const double B = abc[1], C = ang(), e = 1e-6;
  if (L.b && !isNil(B) && ((!isNil(L.b0) && B < L.b0 - e) || (!isNil(L.b1) && B > L.b1 + e))) { bad |= 8; limitHit('B', B, L.b0, L.b1); }
  if (L.c && cm && !isNil(C)) {
    double v = C;
    bool out;
    if (!isNil(L.c0) && !isNil(L.c1)) {
      v = L.c0 + std::fmod(std::fmod(C - L.c0, 360) + 360, 360);
      out = v > L.c1 + e && v < L.c0 + 360 - e;
      if (out) v = std::fmod(std::fmod(C, 360) + 360, 360);
      if (out) { bad |= 16; std::string k = std::to_string(top().ix->docId) + ":" + std::to_string(line) + "C"; if (!lseen.count(k) && lseen.size() < 300) { lseen.insert(k); warn("C " + fmt(v, 3) + " er utenfor endebegrensningen (" + fmt(L.c0, 3) + " til " + fmt(L.c1, 3) + ")", "feil", false); } }
    } else if ((!isNil(L.c0) && C < L.c0 - e) || (!isNil(L.c1) && C > L.c1 + e)) { bad |= 16; limitHit('C', C, L.c0, L.c1); }
  }
  return bad;
}
void Machine::cornerEnd() {  // hjørnet ble ikke fulgt av en rett linje
  if (!crn.on) return;
  crn.on = false;
  warnAt(crn.line, crn.doc, std::string(crn.rnd ? ",R" : ",C") + (maz ? ": neste bevegelse må være en rett linje med mating (G1). Hjørnet vises skarpt." : ": hjørnet vises skarpt, fordi neste bevegelse ikke er en rett linje med mating"), maz ? "feil" : "advarsel");
}
void Machine::warnAt(int ln, int doc, const std::string& msg, const std::string& sev) {
  std::string k = std::to_string(doc) + ":" + std::to_string(ln) + ":" + msg;
  if (!seen.insert(k).second || probs.size() >= 500) return;
  probs.push_back({doc, ln, sev, msg});
}
/* ---------- Kontroller ---------- */
// Turtall under mating. Meldingen settes på linjen der S står.
void Machine::checkSpeed(double rpm) {
  const Mod& m = mod;
  const int ln = sLine >= 0 ? sLine : line, dc = sLine >= 0 ? sDoc : top().ix->docId;
  const int k = std::max(0, std::min(2, cm && !itx ? 0 : spinMode));
  if (m.css == 96) {
    if (opt.ck.css && !m.smax && k != 0) warnAt(ln, dc, std::string("G96 uten turtallsgrense: sett ") + (itx ? "G92 S…" : "G50 S…") + " først, ellers øker turtallet fritt mot senter", "advarsel");
  }
  const double mx = opt.ck.smax[k];
  if (mx > 0 && rpm > mx + 0.5 && (m.css != 96 || m.smax)) {
    static const char* N[3] = {"fresespindelen", "hovedspindelen", "andre spindel"};
    warnAt(ln, dc, (m.css == 96 ? "Turtallet når " + fmt(std::round(rpm), 0) + " med G96" : "S" + fmt(rpm, 0)) + ", men " + N[k] + " går høyst " + fmt(mx, 0) + " o/min", "feil");
  }
}
// H og D mot T: nummeret er vanligvis likt T, eller T pluss et fast tall (f.eks. D = T + 50).
// Fast tall godtas når minst tre verktøy bruker det. T0101 på dreiebenk regnes på samme måte.
void Machine::checkOffsets() {
  for (char L : {'H', 'D'}) {
    std::map<double, std::set<double>> by;  // forskjell -> verktøy
    std::set<double> all_;
    for (auto& o : offs) if (o.L == L) { by[o.n - o.T].insert(o.T); all_.insert(o.T); }
    if (by.empty()) continue;
    std::set<double> ns;
    for (auto& o : offs) if (o.L == L) ns.insert(o.n);
    if (all_.size() >= 3 && ns.size() == 1) continue;  // samme nummer for alle: skjærkantnummer (f.eks. H1), ikke korreksjon per verktøy
    double d = 0; size_t best = 0;
    for (auto& [k, s] : by) if (k != 0 && s.size() >= 3 && s.size() * 2 > all_.size() && s.size() > best) { best = s.size(); d = k; }
    for (auto& o : offs) if (o.L == L && o.n != o.T && o.n - o.T != d)
      warnAt(o.line, o.doc, std::string(1, L) + fmt(o.n) + " brukes sammen med T" + fmt(o.T) + (d ? " (de andre verktøyene bruker T + " + fmt(d) + ")" : "") + ". Kontroller at det er riktig korreksjon.", "advarsel");
  }
  for (auto& o : offs) if (o.L == 'T' && o.n != o.T) warnAt(o.line, o.doc, "T" + fmt(o.T * 100 + o.n) + ": verktøy " + fmt(o.T) + " bruker korreksjon " + fmt(o.n), "info");
}

/* ---------- Fas og hjørneradius med ,C og ,R ---------- */
// ,C er avstanden fra det tenkte hjørnet langs begge linjene. ,R er radien i hjørnet. Neste blokk regnes fra det tenkte hjørnet.
void Machine::corner(const V3& next) {
  const Corner c = crn;
  auto sub = [](const V3& a, const V3& b) { return V3{a[0] - b[0], a[1] - b[1], a[2] - b[2]}; };
  auto len = [](const V3& a) { return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); };
  auto fail_ = [&](const std::string& s) { crn.on = false; warnAt(c.line, c.doc, s, "feil"); };
  V3 u = sub(c.p0, c.p1), w = sub(next, c.p1);
  double lu = len(u), lw = len(w);
  const std::string nm = c.rnd ? ",R" + fmt(c.v) : ",C" + fmt(c.v);
  if (lu < 1e-9 || lw < 1e-9) return fail_(nm + ": begge linjene i hjørnet må ha en bevegelse. Hjørnet vises skarpt.");
  for (int i = 0; i < 3; i++) { u[i] /= lu; w[i] /= lw; }
  double cs = std::max(-1.0, std::min(1.0, u[0] * w[0] + u[1] * w[1] + u[2] * w[2])), th = std::acos(cs);  // vinkelen i hjørnet
  if (th > PI - 1e-6) { crn.on = false; return; }  // rett frem: ikke noe hjørne
  double cut = c.rnd ? c.v / std::tan(th / 2) : c.v;
  if (th < 1e-6 || cut > lu + 1e-6 || cut > lw + 1e-6)
    return fail_(nm + " er for stor: hjørnet trenger " + (th < 1e-6 ? std::string("en vinkel") : fmt(cut, 3) + " mm av hver linje") + ", men linjene er " + fmt(lu, 3) + " og " + fmt(lw, 3) + " mm. Hjørnet vises skarpt.");
  V3 a = c.p1, b = c.p1;
  for (int i = 0; i < 3; i++) { a[i] += u[i] * cut; b[i] += w[i] * cut; }
  std::vector<Pt> l;
  int t = 1;
  if (c.rnd) {
    V3 bis{u[0] + w[0], u[1] + w[1], u[2] + w[2]};
    double lb = len(bis);
    V3 o = c.p1;
    for (int i = 0; i < 3; i++) o[i] += bis[i] / lb * c.v / std::sin(th / 2);
    V3 e1 = sub(a, o), e2 = sub(b, o);
    double sw = PI - th;
    int n = std::max(2, (int)std::ceil(sw / std::min(PI / 36, c.v > 0.02 ? 2 * std::acos(std::max(0.0, 1 - 0.01 / c.v)) : 1.0)));
    for (int k = 1; k <= n; k++) {  // jevn vinkel mellom de to tangeringspunktene
      double f = (double)k / n, s0 = std::sin((1 - f) * sw) / std::sin(sw), s1 = std::sin(f * sw) / std::sin(sw);
      l.push_back({o[0] + e1[0] * s0 + e2[0] * s1, o[1] + e1[1] * s0 + e2[1] * s1, o[2] + e1[2] * s0 + e2[2] * s1, 0, false});
    }
    l.back() = {b[0], b[1], b[2], 0, false};
    auto ax = axes();
    double x = e1[ax[0]] * e2[ax[1]] - e1[ax[1]] * e2[ax[0]];
    t = x > 0 ? 3 : 2;
  } else l.push_back({b[0], b[1], b[2], 0, false});
  crn.on = false;
  if (cap) {  // kontur i G70–G73
    if (cap->empty() || cap->back().list.empty()) return;
    cap->back().list.back() = {a[0], a[1], a[2], 0, false};
    cap->push_back({t, l, c.line});
    p = b;
    return;
  }
  if (c.step < 0 || c.step != (int)steps.size() - 1) return;
  Step& s = steps.back();
  if (s.b - s.a != 1) return;  // C-aksen dreide samtidig
  V3 m1 = fwd(a), q = rotC(m1, cOn() ? cl : 0), q0{pts[s.a * 3], pts[s.a * 3 + 1], pts[s.a * 3 + 2]};
  for (int i = 0; i < 3; i++) { pts[s.b * 3 + i] = q[i]; s.dm[i] += m1[i] - mp[i]; }
  double l1 = hyp3(q, q0), k = s.len > 1e-12 ? l1 / s.len : 1, dt = s.dt * k;
  tools[s.ti].cut += dt - s.dt; time += dt - s.dt;
  s.len = l1; s.dt = dt;
  mp = m1; p = a;
  emit(t, l, false, c.line);
  steps.back().corner = true;
}
double Machine::tilt() const { return isNil(abc[1]) ? NIL : (ctl == "ntx" ? 90 + abc[1] : abc[1]); }
bool Machine::vec(double a, V3& out) const {
  if (rot && rot->twp && rot->al) { out = {rot->m[0][2], rot->m[1][2], rot->m[2][2]}; return true; }
  double b = tilt();
  if (isNil(b)) return false;
  out = rotC(V3{std::sin(b * D2R), 0, std::cos(b * D2R)}, tcpFix() ? ang() : a);
  return true;
}
void Machine::swap(int h) {
  if (h == head) return;
  heads[head] = Head{mp, p, abc, mod, tool, cm, cl, ci, cyc, pend, rot, dia, lc};
  auto it = heads.find(h);
  if (it != heads.end()) {
    Head& n = it->second;
    mp = n.mp; p = n.p; abc = n.abc; mod = n.mod; tool = n.tool; cm = n.cm; cl = n.cl; ci = n.ci; cyc = n.cyc; pend = n.pend; rot = n.rot; dia = n.dia; lc = n.lc;
  } else {
    mp = hm; abc = {0, NIL, 0, 0}; ci = 2; mod.T = 0; mod.S = 0; mod.F = 0; tool = -1; cm = false; cl = 0; cyc.reset(); rot.reset(); lc = Lc(); pend = 0;
    sync();
  }
  lastRot = abc;
  head = h;
}
int Machine::mkTool(double T, int ln, int kind) {
  Tool t; t.T = T; t.line = ln; t.hd = head; t.sp = sp; t.B = abc[1]; t.doc = fr.empty() ? ix->docId : top().ix->docId;
  tools.push_back(t);
  tool = (int)tools.size() - 1;
  if (opt.legacyTime) time += (opt.tc ? opt.tc : 0) / 60;
  else if (kind >= 0) event(TK_TOOL, kind ? opt.tm.toolChange : opt.tm.turret);
  return tool;
}
void Machine::event(int kind, double sec) {
  if (sec <= 0) return;
  events.push_back({(int)steps.size(), sec, (unsigned char)kind, line, fr.empty() ? ix->docId : top().ix->docId, head});
  if (!opt.legacyTime) time += sec / 60;
}

void Machine::arc(bool cw, const V3& tgt, const double* W, const bool* has) {
  ArcR l = arcPts(cw, p, tgt, W, has);
  if (l.ok) emit(l.lin ? 1 : cw ? 2 : 3, l.l);
}
Machine::ArcR Machine::arcPts(bool cw, V3 s, V3 tgt, const double* W, const bool* has) {
  auto ax = axes();
  int a = ax[0], b = ax[1], c = ax[2];
  const char Lk[3] = {'I', 'J', 'K'};
  ArcR out;
  auto lin = [&] { out.l = {Pt{tgt[0], tgt[1], tgt[2], 0, false}}; out.lin = true; return out; };
  double ca, cb, dx = tgt[a] - s[a], dy = tgt[b] - s[b], d = std::hypot(dx, dy);
  bool ha = has[Li(Lk[a])], hb = has[Li(Lk[b])];
  if (has[Li('R')] && !ha && !hb) {
    double r = W[Li('R')];
    if (d < 1e-9) { warn("Sirkelbue med R og samme start-/sluttpunkt har ingen bevegelse", "feil", false); out.ok = false; return out; }
    double h = r * r - d * d / 4;
    if (h < 0) {
      if (std::sqrt(-h) > 0.05) { warn("Radius R" + fmt(r) + " er for liten: avstanden mellom punktene er " + fmt(d), "feil", false); return lin(); }
      h = 0;
    }
    h = std::sqrt(h) * (((r < 0) != cw) ? -1 : 1);
    ca = s[a] + dx / 2 - dy / d * h;
    cb = s[b] + dy / 2 + dx / d * h;
  } else if (ha || hb) {
    ca = s[a] + (ha ? W[Li(Lk[a])] : 0);
    cb = s[b] + (hb ? W[Li(Lk[b])] : 0);
  } else { warn("G2/G3 mangler R eller I/J/K", "feil", false); return lin(); }
  double r0 = std::hypot(s[a] - ca, s[b] - cb), r1 = std::hypot(tgt[a] - ca, tgt[b] - cb);
  if (std::fabs(r0 - r1) > (mod.unit == 20 ? opt.arcTol / 20 : opt.arcTol)) warn("Sluttpunktet ligger ikke på sirkelen (avvik " + fmt(std::fabs(r0 - r1), 3) + ")", "feil", false);
  double t0 = std::atan2(s[b] - cb, s[a] - ca), w = std::atan2(tgt[b] - cb, tgt[a] - ca) - t0;
  if (cw) { while (w > -1e-9) w -= 2 * PI; if (d > 1e-6 && w < -2 * PI + 1e-7) w += 2 * PI; }
  else { while (w < 1e-9) w += 2 * PI; if (d > 1e-6 && w > 2 * PI - 1e-7) w -= 2 * PI; }
  int n = std::max(2, std::min(720, (int)std::ceil(std::fabs(w) / std::min(PI / 36, r0 > 0.02 ? 2 * std::acos(std::max(0.0, 1 - 0.01 / r0)) : 1.0))));
  for (int i = 1; i < n; i++) {
    double f = double(i) / n, r = r0 + (r1 - r0) * f;
    V3 q = s;
    q[a] = ca + r * std::cos(t0 + w * f);
    q[b] = cb + r * std::sin(t0 + w * f);
    q[c] = s[c] + (tgt[c] - s[c]) * f;
    out.l.push_back({q[0], q[1], q[2], 0, false});
  }
  out.l.push_back({tgt[0], tgt[1], tgt[2], 0, false});
  return out;
}

/* ---------- Kjøring ---------- */
bool Machine::run(long long n) {
  while (!done && n-- > 0) step();
  return done;
}
void Machine::step() {
  if (fr.empty()) { done = true; return; }
  Frame& f = top();
  if (f.pc >= f.p->end) {
    if (f.kind == 0) { done = true; return; }
    warn("Underprogrammet mangler M99", "advarsel", false);
    ret();
    return;
  }
  int i = f.pc++;
  const Block& b = *f.ix->bl[i];
  if (b.empty || f.p->par.count(i)) return;
  if (b.skip && opt.skip) return;
  line = i; cur = &b;
  if (++count > opt.maxBlocks) { warn("Stoppet etter " + thousands(opt.maxBlocks) + " blokker – mulig evig løkke", "feil"); done = true; return; }
  if (b.n >= 0) mod.N = (double)b.n;
  size_t same = tl.size();
  tl.push_back(i); td.push_back(f.ix->docId); ts.push_back((int)steps.size()); tf.push_back((int)fr.size() - 1);
  try { block(b, i); }
  catch (const NCError& e) { warn(e.what(), "feil", false); done = true; }
  ts[same] = (int)steps.size();
}
void Machine::jump(double n) {
  Frame& f = top();
  auto it = f.p->labels.find(roundLL(n));
  if (it == f.p->labels.end()) fail("GOTO " + fmt(n) + ": finner ikke N" + fmt(n) + " i " + progName(*f.p, *f.ix));
  int to = it->second[0];
  for (int x : it->second) if (x >= f.pc) { to = x; break; }
  f.pc = to;
}
void Machine::call(long long o, const std::vector<std::pair<int, double>>* locals, int kind, long long l) {
  if (l <= 0) return;
  if (fr.size() > 25) fail("For mange underprogramnivåer");
  Found r;
  if (!findProg(all, pidNum(o), top().ix, r)) { warn("Finner ikke program O" + pad4(o) + " – åpne filen for å simulere kallet", "info"); event(TK_CALL, opt.tm.extCall); return; }
  auto loc = kind == 2 ? std::make_shared<Loc>() : top().loc;
  Frame f{r.ix, r.p, r.p->start, loc, kind, l};
  if (locals) f.args = *locals;
  fr.push_back(std::move(f));
  if (kind == 2) args(top().args);
}
void Machine::args(const std::vector<std::pair<int, double>>& locals) {
  Frame& f = top();
  f.loc->v.fill(NIL);
  std::string pre = progName(*f.p, *f.ix) + "#";
  for (auto& [k, h] : hist)
    if (!isNil(h.last) && startsWith(h.key, pre)) { h.last = NIL; if (h.x.size() < 20000) { h.i.push_back((int)tl.size()); h.x.push_back(NIL); } }
  auto copy = locals;
  for (auto& [n, val] : copy) set(VK{false, n, ""}, val);
}
void Machine::ret(double pn) {
  Frame& f = top();
  if (f.kind == 0) { done = true; return; }
  if (--f.l > 0) { f.pc = f.start >= 0 ? f.start : f.p->start; if (f.kind == 2) args(f.args); return; }
  fr.pop_back();
  if (!isNil(pn)) jump(pn);
}

void Machine::block(const Block& b, int i) {
  Frame& f = top();
  if (b.bad) { warn("Linjen kan ikke tolkes: " + (b.err() ? b.err()->msg : std::string()), "feil", false); return; }
  auto loopOf = [&](int k) { auto it = f.p->loops.find(k); return it == f.p->loops.end() ? -1 : it->second; };
  if (b.ifb) {
    if (!b.eval(b.ifE, *this)) { int e = loopOf(i); if (e < 0) fail("IF mangler ENDIF"); f.pc = e + 1; }
    return;
  }
  if (b.elseIn) { bool on = f.ie == 0; f.ie = -1; if (!on) return; }
  else if (b.isElse) { int e = loopOf(i); if (e < 0) fail("ELSE mangler ENDIF"); f.pc = e + 1; return; }
  if (b.endif) return;
  if (b.whileE >= 0) {
    if (!b.eval(b.whileE, *this)) { int e = loopOf(i); if (e < 0) fail("WHILE mangler END"); f.pc = e + 1; }
    return;
  }
  if (b.endN >= 0) { int s = loopOf(i); if (s < 0) fail("END uten DO"); f.pc = s; return; }
  const Stmts* s = &b.st;
  if (b.ifE >= 0) {
    bool c = b.eval(b.ifE, *this) != 0;
    if (b.then) f.ie = c ? 1 : 0;
    if (!c) { if (!b.alt) return; s = b.alt.get(); }
  }
  for (auto& a : s->asg) {
    VK k = b.evalRef(a.ref, *this);
    double val = b.eval(a.e, *this);
    set(k, val);
    if (done) return;
  }
  if (b.hasSetvn) for (size_t k = 0; k < b.setvnNames.size(); k++) if (!b.setvnNames[k].empty()) names[b.setvnNames[k]] = b.setvnN + (long long)k;
  if (b.hasOut) print(b);
  if (s->go.has) {
    double n = b.gotoVal(s->go, *this);
    if (isNil(n) || n == 0) fail("GOTO med tom verdi");
    jump(n);
    return;
  }
  if (!s->words.empty()) words(b, s->words);
}
void Machine::print(const Block& b) {
  std::string t, src = b.out;
  for (size_t i = 0; i < src.size(); i++) {
    if (src[i] == '#' && i + 1 < src.size() && isDig(src[i + 1])) {
      size_t e = i + 1;
      while (e < src.size() && isDig(src[e])) e++;
      long long n = toLL(src.substr(i + 1, e - i - 1));
      size_t k = e;
      while (k < src.size() && (src[k] == ' ' || src[k] == '\t')) k++;
      double val = get(VK{false, n, ""});
      if (k + 3 < src.size() && src[k] == '[' && isDig(src[k + 1]) && isDig(src[k + 2]) && src[k + 3] == ']') {
        char buf[64];
        std::snprintf(buf, sizeof buf, "%.*f", src[k + 2] - '0', N0(val));
        t += buf;
        i = k + 3;
      } else { t += fmt(val); i = k - 1; }
      continue;
    }
    t += src[i] == '*' ? ' ' : src[i];
  }
  if (out.size() < 5000) out.push_back({t, line, top().ix->docId});
}

void Machine::words(const Block& blk, const std::vector<Word>& ws) {
  double W[NW]; bool has[NW] = {}, dec[NW] = {};
  for (int i = 0; i < NW; i++) W[i] = NIL;
  std::vector<int> G; std::vector<int> M; std::vector<double> Ts;
  std::vector<std::pair<char, double>> ev;  // (bokstav, verdi), komma-ord med '\0'
  Mod& m = mod;
  for (auto& w : ws) {
    double val = blk.wordVal(w, *this);
    if (isNil(val)) continue;
    if (w.L == 'G' && !w.comma) { G.push_back(g10(val)); continue; }
    if (w.L == 'M' && !w.comma) { M.push_back((int)jsRound(val)); ev.push_back({'M', val}); continue; }
    if (w.L == 'T' && !w.comma) Ts.push_back(val);
    // verdi uten desimalpunkt
    if (!opt.calc && !w.dec && !w.comma && std::strchr("XYZABCUVWIJKRQ", w.L)) val *= (m.unit == 20 && !std::strchr("ABC", w.L)) ? 1e-4 : 1e-3;
    int k = Li(w.L) + (w.comma ? 26 : 0);
    if (w.comma && (w.L == 'C' || w.L == 'R')) cornerLast = w.L;
    W[k] = val; has[k] = true; dec[k] = w.dec;
    ev.push_back({w.comma ? '\0' : w.L, val});
  }
  auto hasG = [&](int g) { return contains(G, g); };
  auto hasM = [&](int x) { return std::find(M.begin(), M.end(), x) != M.end(); };
  auto H = [&](char L) { return has[Li(L)]; };
  auto Wv = [&](char L) { return W[Li(L)]; };
  // makrokall
  int cg = INT_MIN, lk = INT_MIN;
  for (int g : G) if (g == 650 || g == 660 || g == 661) { cg = g; break; }
  for (int g : G) if (linksG.count(g)) { lk = g; break; }
  if (cg != INT_MIN || lk != INT_MIN) {
    double o = lk != INT_MIN ? (double)linksG[lk] : (H('P') ? Wv('P') : NIL);
    if (isNil(o)) fail("G" + (cg == INT_MIN ? std::string("undefined") : gName(cg)) + " mangler P (programnummer)");
    std::vector<std::pair<int, double>> loc;
    int set_ = 0, k = -1;
    for (auto& [L, val] : ev) {
      if ((L == 'P' && lk == INT_MIN) || L == 'L' || L == 'N' || L == 'O' || L == 0) continue;
      int q = L == 'I' ? 0 : L == 'J' ? 1 : L == 'K' ? 2 : -1;
      if (q >= 0) { if (q <= k) set_++; k = q; loc.push_back({4 + 3 * set_ + q, val}); }
      else if (argOf(L)) loc.push_back({argOf(L), val});
    }
    long long l = H('L') ? dll(Wv('L')) : 1;
    if (cg != INT_MIN && cg >= 660) { modal = Modal{roundLL(o), loc, l}; return; }
    call(roundLL(o), &loc, 2, l);
    return;
  }
  if (hasG(670)) modal.reset();
  for (int x : M) if (linksM.count(x) && top().kind != 2) {
    if (H('T')) pend = Wv('T');
    std::vector<std::pair<int, double>> loc;
    for (auto& [L, val] : ev) if (L && argOf(L)) loc.push_back({argOf(L), val});
    call(linksM[x], &loc, 2);
    return;
  }
  bool g43 = hasG(430) || hasG(440) || hasG(434) || hasG(431) || hasG(435), tc = hasG(3610) || hasG(3620), ntx = ctl == "ntx";
  double S0 = m.S;
  if (H('S') && !(lathe && hasG(500)) && !(itx && hasG(920))) { m.S = Wv('S'); sLine = line; sDoc = top().ix->docId; }
  if (H('F')) m.F = Wv('F');
  if (H('D') && !tc) m.D = Wv('D');
  if (H('H')) m.H = Wv('H');
  bool m6 = hasM(6);
  if (!Ts.empty() && !tc && !(ntx && g43)) {
    double T = Ts[0];
    bool split = lathe && T >= 100 && std::fmod(T, 1) == 0 && !(ntx && atc);
    if (atc || !lathe) pend = split ? std::floor(T / 100) : T;
    else if (split) {
      double t = std::floor(T / 100);
      if (opt.ck.comp && !opt.legacyTime && std::fmod(T, 100) > 0 && t > 0) offs.push_back({'T', t, std::fmod(T, 100), line, top().ix->docId});
      if (std::fmod(T, 100) || tool < 0 || tools[tool].T != t) { m.T = t; if (std::fmod(T, 100)) mkTool(t, line, 0); }
    } else { pend = T; m.T = T; mkTool(T, line, 0); }
  }
  for (int x : M) {
    if ((x == 303 && ntx) || (x == 901 && itx)) sp = 1;
    if ((x == 304 && ntx) || (x == 902 && itx)) sp = 2;
    if (tail.count(x)) tin = tail[x];
    if (itx && (x == 901 || x == 902)) { ci = x == 902 ? 3 : 2; cl = ang(); }
    bool reset = false;
    if (tl_) {
      if (!itx && (x == 3 || x == 4 || (x == 202 && ctl == "qt"))) reset = true;
      if (ntx && (x == 46 || x == 246 || x == 203 || x == 204)) reset = true;
      if (itx && (x == 202 || x == 302 || x == 203 || x == 204 || x == 303 || x == 304)) reset = true;
    }
    if (reset) cm = false;
  }
  if (m6 || tc) {
    if (tc && ctl != "ntx") warn("G361/G362 hører til NTX. Velg maskintype NTX nederst.", "advarsel");
    const Word* tv = nullptr;
    for (auto& w : ws) if (w.L == 'T' && !w.comma && w.dyn) { tv = &w; break; }
    if (Ts.empty() && tv) { warn("Verktøynummeret er en variabel uten verdi. Sett startverdi under Makro.", "info", false); pend = 0; }
    else if (Ts.empty() && !pend) warn("Verktøyskifte uten T foran", "advarsel", false);
    m.T = pend;
    if (tc) abc[1] = H('B') ? Wv('B') : -90;
    mkTool(m.T, line, 1);
    if (!tc && Ts.size() > 1) pend = Ts[1];
  }
  for (int x : M) m.M = x;
  for (int x : M) if (isWait(x, ctl)) waitMarks.push_back({(int)steps.size(), head, "M" + std::to_string(x), line, top().ix->docId});
  if (itx && ws.size() == 1 && ws[0].L == 'P' && !ws[0].comma && H('P') && Wv('P')) waitMarks.push_back({(int)steps.size(), head, "P" + jsNum(Wv('P')), line, top().ix->docId});
  // hvilken spindel som går (for kontroll og materialfjerning)
  for (int x : M) {
    bool mill = itx ? (x == 3 || x == 4) : ctl == "ntx" ? false : (x == 3 || x == 4) && cm;
    bool turn1 = itx ? (x == 203 || x == 204) : (x == 3 || x == 4) && !cm;
    bool turn2 = (x == 303 || x == 304) && itx;
    if (ctl == "ntx" && (x == 3 || x == 4)) turn1 = true;
    if (mill || turn1 || turn2) spinDir[mill ? 0 : turn1 ? 1 : 2] = (uint8_t)(x % 100);
    if (mill) { spinMode = 0; spinRun[0] = true; }
    else if (turn1) { spinMode = 1; spinRun[1] = true; }
    else if (turn2) { spinMode = 2; spinRun[2] = true; }
    else if (x == 5) { if (itx) spinRun[0] = false; else { spinRun[0] = spinRun[1] = false; } }
    else if (x == 205) spinRun[1] = false;
    else if (x == 305) spinRun[2] = false;
    else if (x == 30 || x == 2) spinRun = {false, false, false};
    else if (x == 200 || x == 202) spinMode = x == 200 ? 0 : 1;
  }
  // tidsmodell: spindel, modusbytte, andre M-funksjoner
  if (!opt.legacyTime) {
    const TimeCfg& c = opt.tm;
    int spin = -1;  // 0 fres, 1 hovedspindel, 2 andre spindel
    double target = NIL;
    bool css = m.css == 96;
    auto rpmNow = [&](double S) {
      if (!css) return S;
      double d = std::max(20.0, std::fabs(mp[0]) * 2);
      double r = S * 1000 / (PI * d);
      return m.smax ? std::min(r, m.smax) : std::min(r, 4000.0);
    };
    for (int x : M) {
      bool mill = itx ? (x == 3 || x == 4) : ctl == "ntx" ? false : (x == 3 || x == 4) && cm;
      bool turn1 = itx ? (x == 203 || x == 204) : (x == 3 || x == 4) && !cm;
      bool turn2 = (x == 303 || x == 304) && itx;
      if (ctl == "ntx" && (x == 3 || x == 4)) turn1 = true;
      if (mill) { spin = 0; target = m.S; }
      else if (turn1) { spin = 1; target = rpmNow(m.S); }
      else if (turn2) { spin = 2; target = rpmNow(m.S); }
      else if (x == 5 || x == 205 || x == 305) {
        int k = x == 5 ? (itx ? 0 : 1) : x == 205 ? 1 : 2;
        double acc = k == 0 ? c.spAccMill : c.spAccTurn;
        if (acc > 0 && tstate.rpm[k] > 0) event(TK_SPINDLE, tstate.rpm[k] / acc * 0.6);
        tstate.rpm[k] = 0;
      } else if (x == 200 || x == 202 || x == 302) event(TK_MODE, c.modeChange);
      else if (x != 0 && x != 1 && x != 2 && x != 30 && x != 6 && x != 98 && x != 99 && x != 97 && x != 198 && !isWait(x, ctl) && x != 901 && x != 902) event(TK_MCODE, c.mCode);
    }
    if (spin < 0 && H('S') && S0 != m.S) {  // nytt turtall på spindel som går
      for (int k = 0; k < 3; k++) if (tstate.rpm[k] > 0) { spin = k; target = k == 0 ? m.S : rpmNow(m.S); break; }
    }
    if (spin >= 0 && !isNil(target)) {
      double acc = spin == 0 ? c.spAccMill : c.spAccTurn;
      double d = std::fabs(target - tstate.rpm[spin]);
      if (acc > 0 && d > 0) event(TK_SPINDLE, d / acc);
      tstate.rpm[spin] = target;
    }
  }
  bool did = gcodes(G, W, has, dec);
  // underprogram og slutt
  if (hasM(98) || hasM(198)) {
    double seq = H('H') ? Wv('H') : H('Q') ? Wv('Q') : NIL;
    const Word* pv = nullptr;
    for (auto& w : ws) if (w.L == 'P' && !w.comma) { pv = &w; break; }
    long long l = H('L') ? dll(Wv('L')) : 1;
    if (pv && !H('P')) { warn("M98: programnummeret er en variabel uten verdi, kallet hoppes over. Sett startverdi under Makro.", "info", false); return; }
    if (!pv) {
      if (isNil(seq)) fail("M98 mangler P eller H");
      if (l <= 0) return;
      Frame& f = top();
      auto it = f.p->labels.find(roundLL(seq));
      if (it == f.p->labels.end()) fail("M98 H" + fmt(seq) + ": finner ikke N" + fmt(seq));
      if (fr.size() > 25) fail("For mange underprogramnivåer");
      Frame nf{f.ix, f.p, it->second[0], f.loc, 1, l};
      nf.start = it->second[0];
      fr.push_back(std::move(nf));
      return;
    }
    long long o = roundLL(Wv('P'));
    Found tmp;
    if (o >= 10000 && !findProg(all, pidNum(o), top().ix, tmp)) { l = o / 10000; o %= 10000; }
    size_t n0 = fr.size();
    call(o, nullptr, 1, l);
    if (!isNil(seq) && fr.size() > n0) {
      Frame& f = top();
      auto it = f.p->labels.find(roundLL(seq));
      if (it == f.p->labels.end()) fail("M98: finner ikke N" + fmt(seq) + " i O" + std::to_string(o));
      f.pc = f.start = it->second[0];
    }
    return;
  }
  if (hasM(97)) {
    Frame& f = top();
    auto it = f.p->labels.find(roundLL(N0(Wv('P'))));
    if (!H('P') || it == f.p->labels.end()) fail("M97: finner ikke N" + fmt(Wv('P')));
    Frame nf{f.ix, f.p, it->second[0], f.loc, 1, H('L') ? dll(Wv('L')) : 1};
    nf.start = it->second[0];
    fr.push_back(std::move(nf));
    return;
  }
  if (hasM(99)) { ret(H('P') ? Wv('P') : NIL); return; }
  if (hasM(30) || hasM(2)) { done = true; return; }
  if (did && modal && top().kind != 2) { auto md = *modal; call(md.o, &md.loc, 2, md.l); }
}

bool Machine::gcodes(const std::vector<int>& G, double* W, bool* has, bool* dec) {
  Mod& m = mod;
  bool la = lathe;
  auto H = [&](char L) { return has[Li(L)]; };
  auto Wv = [&](char L) { return W[Li(L)]; };
  auto Wor0 = [&](char L) { return H(L) && Wv(L) ? Wv(L) : 0.0; };  // W.x || 0
  auto hasG = [&](int g) { return contains(G, g); };
  const int NONE = INT_MIN, AV = -1;
  int one = NONE;
  auto needCyc = [&] { if (!cyc) cyc = Cyc(); };
  for (int g : G) {
    switch (g) {
      case 0: case 10: case 20: case 30: m.mot = g / 10; cyc.reset(); break;
      case 2700: case 2710: case 2720: case 2730: case 2740: case 2750: case 2760: one = g - 2000; break;
      case 2900: case 2920: case 2940: m.mot = g / 10; cyc.reset(); break;
      case 2830: case 2840: case 2850: case 2870: case 2880: case 2890: case 2842: case 2882: case 835: case 836: case 875: case 876: case 882: needCyc(); cyc->g = g; break;
      case 109: if (H('X')) dia = Wv('X') == 1; one = AV; break;
      case 1221: dia = false; break;
      case 1231: dia = true; break;
      case 1090: if (H('L')) swap((int)Wv('L')); one = AV; break;
      case 3610: case 3620: one = 3610; break;
      case 3300: case 535: case 525: case 542: case 544: case 611: case 437: case 925: if (one == NONE) one = g == 3300 ? AV : NONE; break;
      case 121: case 1120:
        if (!tl_) break;
        g12 = G12{mp[1], m.plane}; m.plane = 17; mp[1] = 0; sync(); one = AV; break;
      case 131: case 1130:
        if (g12) { mp[1] = g12->y; m.plane = g12->pl; g12.reset(); cl = ang(); sync(); }
        break;
      case 71: case 1070: {
        double c = H('C') && Wv('C') ? Wv('C') : H('U') && Wv('U') ? Wv('U') : NIL;
        cyl = c; if (!isNil(cyl)) cm = true; one = AV; break;
      }
      case 330: case 320: case 340: m.mot = 33; cyc.reset(); break;
      case 170: case 180: case 190: m.plane = g / 10; break;
      case 200: case 210: case 700:
        if (g == 700 && la) { one = 700; break; }
        m.unit = g == 700 ? 20 : g / 10; break;
      case 400: case 410: case 420: m.comp = g / 10; if (g > 400) warn(opt.legacyTime ? "G41/G42: simuleringen viser programmert bane, uten radiuskompensering" : "G41/G42: plottet viser programmert bane, og kompensert bane (lilla) med skjærradius fra verktøykommentaren"); break;
      case 430: case 440: case 490: m.len = g; break;
      case 431: m.len = g; break;
      case 434: case 435: m.len = g; warn("TCP (G43.4/G43.5): plottet viser banen til verktøyspissen i delens koordinater"); break;
      case 540: case 550: case 560: case 570: case 580: case 590: m.wcs = g / 10; m.wp = 0; sync(); break;
      case 541: m.wcs = 54; m.wp = (int)jsRound(H('P') && Wv('P') ? Wv('P') : 1); sync(); has[Li('P')] = false; W[Li('P')] = NIL; break;
      case 800: cyc.reset(); if (m.mot > 33) m.mot = 0; break;
      case 900: case 910: if (la && g == 900) m.mot = 290; else m.abs = g / 10; break;
      case 940: if (la) m.mot = 294; else m.fm = 94; break;
      case 950: m.fm = 95; break;
      case 960: case 970: m.css = g / 10; break;
      case 980: case 990: if (la) m.fm = g == 980 ? 94 : 95; else m.ret = g / 10; break;
      case 150: polar = false; break;
      case 160: polar = true; break;
      case 690: case 691: rot.reset(); sync(); break;
      case 501: mir.reset(); sync(); break;
      case 500:
        if (la) { if (H('S')) m.smax = Wv('S'); if (H('X') || H('Z')) one = 920; }
        else { scl.reset(); sync(); }
        break;
      case 920: if (la) m.mot = 292; else { one = 920; if (itx && H('S')) m.smax = Wv('S'); } break;
      case 921: sh = {0, 0, 0}; sync(); break;
      case 730: case 740: case 760: case 810: case 820: case 830: case 840: case 850: case 860: case 870: case 880: case 890: case 842: case 843:
        if (la && g < 800) { one = g; break; }
        needCyc(); cyc->g = g; break;
      case 750: case 770: case 780: case 790:
        if (ctl == "maz") { needCyc(); cyc->g = g; } else one = g;
        break;
      case 40: case 100: case 280: case 300: case 310: case 510: case 511: case 520: case 530: case 680: case 710: case 720: one = g; break;
      case 1360: case 1370: case 1400: one = AV; break;
      case 1100: case 1110: case 930: case 51: case 80: case 90: case 110: case 610: case 640: case 670: case 1000: case 220: case 230: case 250: case 260: case 50: case 270: case 290: break;
      case 681: case 682: case 683: one = g; break;
      case 531:
        if (!rot || !rot->twp) warn("G53.1 må stå etter G68.2", "feil", false);
        else {
          V3 n{rot->m[0][2], rot->m[1][2], rot->m[2][2]};
          double th = std::acos(std::max(-1.0, std::min(1.0, n[2]))) * R2D;
          abc[1] = ctl == "ntx" ? th - 90 : th;
          if (th > 1e-6) abc[2] = std::atan2(n[1], n[0]) * R2D;
          cl = abc[2]; rot->al = true;
        }
        one = AV; break;
      default: warn("G" + gName(g) + " har ingen effekt i simuleringen");
    }
  }
  const char AX[3] = {'X', 'Y', 'Z'};
  auto D = [&](int i) { return i == 0 ? xs() : 1.0; };
  bool noB = hasG(430) || hasG(434) || hasG(3610) || hasG(3620);
  bool g12a = g12 && one != AV;
  auto rotW = [&]() -> bool {
    if (H('B') && !noB) abc[1] = m.abs == 91 && !la ? N0(abc[1]) + Wv('B') : Wv('B');
    double c = NIL;
    if (H('C') && !noB) c = m.abs == 91 && !la ? abc[2] + Wv('C') : Wv('C');
    if (la && H('H') && !noB && !hasG(490)) c = abc[2] + Wv('H');
    double u = NIL;
    bool lcyc = !opt.legacyTime && one >= 700 && one <= 760;  // U er kuttdybde/tillegg i G270–G276, ikke C2-aksen
    if (ctl == "maz" && H('U') && !lcyc) u = m.abs == 91 ? abc[3] + Wv('U') : Wv('U');
    if (!isNil(c) || !isNil(u)) {
      if (isNil(c)) ci = 3; else if (isNil(u)) ci = 2; else ci = sp == 2 ? 3 : 2;
      if (!cm) { cm = true; cl = ang(); }
      if (!isNil(c)) abc[2] = roll(c, abc[2], H('C') && m.abs != 91 && !la);
      if (!isNil(u)) abc[3] = roll(u, abc[3], m.abs != 91);
      return true;
    }
    return false;
  };
  bool cycA = cyc && one == NONE, cmv = false;
  if (tl_) {
    if (one == 280 || one == 300) { if (H('C') || H('H')) { abc[2] = 0; cl = 0; } }
    else if (one == 920 && maz) { if (H('C')) { abc[2] = Wv('C'); cl = ang(); } }
    else if (one != AV && one != 100 && !g12 && !cycA) {
      double b0 = abc[1];
      cmv = rotW();
      if (opt.lim && H('B') && !noB) limitRot();
      if (!opt.legacyTime && H('B') && !noB && m.mot == 0 && m.len != 434 && m.len != 435 && std::fabs(N0(abc[1]) - N0(b0)) > 1e-6) event(TK_BINDEX, opt.tm.bIndex);
    }
  } else if (H('A') || H('B') || H('C')) {
    for (int i = 0; i < 3; i++) { char k = "ABC"[i]; if (H(k) && one != 100) abc[i] = m.abs == 91 ? abc[i] + Wv(k) : Wv(k); }
    warn("A/B/C følges som verdier, men delen roteres ikke i plottet");
  }
  const bool cnr = has[26 + Li('C')] || has[26 + Li('R')];
  if (cnr && opt.legacyTime) warn("Automatisk fas/hjørneradius (,C ,R) vises som skarpt hjørne", "advarsel");
  if (!opt.legacyTime && opt.ck.comp && atc && m.T > 0) {
    if ((hasG(430) || hasG(434) || hasG(435)) && H('H') && Wv('H') > 0) offs.push_back({'H', m.T, Wv('H'), line, top().ix->docId});
    if ((hasG(410) || hasG(420)) && H('D') && Wv('D') > 0) offs.push_back({'D', m.T, Wv('D'), line, top().ix->docId});
  }
  auto target = [&](V3& t) -> bool {
    t = p;
    bool any = false;
    for (int i = 0; i < 3; i++) if (H(AX[i])) { any = true; t[i] = m.abs == 91 && !la ? t[i] + Wv(AX[i]) / D(i) : Wv(AX[i]) / D(i); }
    if (la) for (int i = 0; i < 3; i++) { char k = "UVW"[i]; if (H(k)) { any = true; t[i] += Wv(k) / D(i); } }
    if (g12a) { if (H('C')) { any = true; t[1] = Wv('C'); } if (la && H('H')) { any = true; t[1] += Wv('H'); } }
    if (cmv && one == NONE) any = true;
    if (polar && any && (H('X') || H('Y'))) {
      auto ax = axes();
      int a = ax[0], b = ax[1];
      double r = H(AX[a]) ? Wv(AX[a]) : !isNil(pr) ? pr : 0;
      double w = H(AX[b]) ? (m.abs == 91 ? N0(pa) + Wv(AX[b]) : Wv(AX[b])) : !isNil(pa) ? pa : 0;
      pr = r; pa = w;
      t[a] = r * std::cos(w * D2R); t[b] = r * std::sin(w * D2R);
    }
    return any;
  };
  auto rad3 = [&](char k) { return (H(k) ? Wv(k) : 0) / (k == 'X' ? xs() : 1); };
  auto org = [&]() { return V3{rad3('X'), rad3('Y'), rad3('Z')}; };
  auto P3 = [](const V3& v) { return Pt{v[0], v[1], v[2], 0, false}; };
  auto IJK = [&](char k) { return H(k) ? Wv(k) : 0.0; };
  switch (one) {
    case AV: return false;
    case 3610:
      if (hyp3(hm, mp) > 1e-6) emit(0, {P3(hm)}, true);
      m.len = 490;
      return false;
    case 681: rot = Rot{axm(IJK('I'), IJK('J'), IJK('K'), Wor0('R')), org(), true}; sync(); return false;
    case 682: {
      int P_ = (int)jsRound(Wor0('P'));
      if (P_ > 1) { warn("G68.2 P" + std::to_string(P_) + " støttes ikke i simuleringen (bare Euler-vinkler og P1)", "feil", false); return false; }
      double i = Wor0('I'), j = Wor0('J'), k = Wor0('K');
      Rot r; r.m = P_ ? mul3(axm(0, 0, 1, k), mul3(axm(0, 1, 0, j), axm(1, 0, 0, i))) : mul3(axm(0, 0, 1, i), mul3(axm(1, 0, 0, j), axm(0, 0, 1, k)));
      r.c = org(); r.o = true; r.twp = true;
      rot = r;
      if (P_) warn("G68.2 P1: simuleringen dreier om X, så Y, så Z");
      sync();
      return false;
    }
    case 683: { double tl = tilt(); rot = Rot{mul3(axm(0, 1, 0, isNil(tl) ? 0 : tl), axm(0, 0, 1, Wor0('R'))), org(), true}; sync(); return false; }
    case 40: {
      double sec = (H('P') ? Wv('P') / (dec[Li('P')] ? 1 : 1000) : H('X') ? Wv('X') : H('U') ? Wv('U') : 0);
      if (opt.legacyTime) time += sec / 60; else event(TK_DWELL, sec);
      return false;
    }
    case 100:
      if (H('L') && (Wv('L') == 2 || Wv('L') == 20)) {
        long long n = roundLL(Wor0('P'));
        long long b = Wv('L') == 20 ? (n ? 7001 + (n - 1) * 20 : 5201) : n ? 5221 + (n - 1) * 20 : 5201;
        for (int i = 0; i < 3; i++) if (H(AX[i])) { auto it = v.find(b + i); set(VK{false, b + i, ""}, m.abs == 91 ? N0(it == v.end() ? NIL : it->second) + Wv(AX[i]) : Wv(AX[i])); }
      }
      return false;
    case 280: case 300: {
      V3 t;
      if (!target(t)) return false;
      V3 mid = fwd(t), h = mid;
      for (int i = 0; i < 3; i++) if (H(AX[i]) || (la && H("UVW"[i]))) h[i] = hm[i];
      if (hyp3(mid, mp) > 1e-6) emit(0, {P3(mid)}, true);
      emit(0, {P3(h)}, true);
      return false;
    }
    case 530: {
      V3 h = mp; bool any = false;
      for (int i = 0; i < 3; i++) if (H(AX[i])) { any = true; h[i] = hm[i] + Wv(AX[i]) / D(i); }
      if (any) emit(m.mot == 1 ? 1 : 0, {P3(h)}, true);
      return false;
    }
    case 920: for (int i = 0; i < 3; i++) if (H(AX[i])) sh[i] += p[i] - Wv(AX[i]) / D(i); sync(); return false;
    case 520: for (int i = 0; i < 3; i++) if (H(AX[i])) g52[i] = Wv(AX[i]) / D(i); sync(); return false;
    case 510: {
      double k = H('P') ? (dec[Li('P')] ? Wv('P') : Wv('P') / 1000) : NIL;
      auto s = [&](char L) { return H(L) ? (dec[Li(L)] ? Wv(L) : Wv(L) / 1000) : !isNil(k) ? k : 1.0; };
      Scl sc;
      for (int i = 0; i < 3; i++) sc.c[i] = H(AX[i]) ? Wv(AX[i]) : p[i];
      sc.k = {s('I'), s('J'), s('K')};
      scl = sc; sync();
      return false;
    }
    case 511:
      if (!mir) mir = std::array<double, 3>{NIL, NIL, NIL};
      for (int i = 0; i < 3; i++) if (H(AX[i])) (*mir)[i] = Wv(AX[i]);
      sync();
      return false;
    case 680: {
      if (H('I') || H('J') || H('K')) {
        M3 R = axm(IJK('I'), IJK('J'), IJK('K'), Wor0('R'));
        V3 c = org();
        if (rot && rot->o) {
          Rot q = *rot, nr;
          nr.m = mul3(q.m, R);
          for (int i = 0; i < 3; i++) nr.c[i] = q.c[i] + q.m[i][0] * c[0] + q.m[i][1] * c[1] + q.m[i][2] * c[2];
          nr.o = true;
          rot = nr;
        } else rot = Rot{R, c, true};
        sync();
        return false;
      }
      auto ax = axes();
      int a = ax[0], b = ax[1];
      double w = Wor0('R') * D2R;
      M3 M = {V3{1, 0, 0}, V3{0, 1, 0}, V3{0, 0, 1}};
      V3 c{0, 0, 0};
      M[a][a] = M[b][b] = std::cos(w); M[a][b] = -std::sin(w); M[b][a] = std::sin(w);
      c[a] = H(AX[a]) ? Wv(AX[a]) / D(a) : p[a];
      c[b] = H(AX[b]) ? Wv(AX[b]) / D(b) : p[b];
      rot = Rot{M, c, false};
      sync();
      return false;
    }
    case 310: {
      V3 t;
      if (target(t)) { emit(1, {P3(t)}); skipP = t; warn("G31: simulatoren antar kontakt i sluttpunktet"); return true; }
      return false;
    }
    case 700: case 710: case 720: case 730: case 740: case 750: case 760: turn(one / 10, W, has, dec); return false;
  }
  if (cyc) return drill(W, has, dec, nullptr);
  if (m.mot == 290 || m.mot == 292 || m.mot == 294) {
    V3 t;
    if (!target(t)) return false;
    V3 s = p;
    double r = H('R') ? (lc.r = Wv('R')) : !G.empty() ? (lc.r = 0) : (isNil(lc.r) ? 0 : lc.r);
    if (!G.empty() || !lc.hasT) { lc.t = t; lc.hasT = true; }
    if (!H('X') && !H('U')) t[0] = lc.t[0];
    if (!H('Z') && !H('W')) t[2] = lc.t[2];
    lc.t = t;
    int ft = m.mot == 292 ? 4 : 1;
    if (m.mot == 294) {
      emit(0, {Pt{s[0], 0, t[2] + r, 0, false}});
      emit(1, {Pt{t[0], 0, t[2], 0, false}});
      emit(1, {Pt{t[0], 0, s[2], 0, false}});
      emit(0, {P3(s)});
    } else {
      emit(0, {Pt{t[0] + r, 0, s[2], 0, false}});
      emit(ft, {Pt{t[0], 0, t[2], 0, false}});
      emit(ft == 4 ? 0 : 1, {Pt{s[0], 0, t[2], 0, false}});
      emit(0, {P3(s)});
    }
    return true;
  }
  V3 t;
  bool any = target(t), arcm = m.mot == 2 || m.mot == 3;
  if (!any) {
    if (arcm && (H('I') || H('J') || H('K'))) { arc(m.mot == 2, p, W, has); return true; }
    return false;
  }
  if (arcm && !isNil(cyl) && cyl && cOn()) {  // sylinderinterpolasjon: bue i utbrettet Z–C
    int i = m.plane == 18 ? 0 : 1;
    double k = cyl * D2R;
    V3 s = p, e = t;
    double x = t[i];
    s[i] = cl * k; e[i] = ang() * k;
    ArcR l = arcPts(m.mot == 2, s, e, W, has);
    if (l.ok) {
      std::vector<Pt> o;
      for (auto& q : l.l) { Pt z = q; double qi = i == 0 ? q.x : q.y; if (i == 0) z.x = x; else z.y = x; z.r = qi / k; z.hasR = true; o.push_back(z); }
      emit(l.lin ? 1 : m.mot, o);
    }
    return true;
  }
  const bool rotates = cOn() && std::fabs(ang() - cl) > 1e-9;
  if (crn.on && m.mot == 1 && !rotates) corner(t);
  if (arcm) arc(m.mot == 2, t, W, has);
  else {
    const V3 from = p;
    emit(m.mot == 0 ? 0 : m.mot == 33 ? 4 : 1, {P3(t)});
    if (cnr && m.mot == 1 && !opt.legacyTime) {
      const int kc = 26 + Li('C'), kr = 26 + Li('R');
      const bool rnd = has[kr] && !(has[kc] && cornerLast == 'C');  // står begge i blokken, gjelder den siste
      const double val = std::fabs(rnd ? W[kr] : W[kc]);
      if (rotates || (!isNil(cyl) && cyl)) warn("Fas/hjørneradius (,C ,R) vises som skarpt hjørne når C-aksen går samtidig", "advarsel", false);
      else if (val > 0) crn = Corner{true, rnd, val, from, p, line, top().ix->docId, cap ? -1 : (int)steps.size() - 1};
    }
  }
  if (cnr && m.mot != 1 && !opt.legacyTime) warn("Fas/hjørneradius (,C ,R) gjelder bare rette linjer med mating (G1)", maz ? "feil" : "advarsel", false);
  return true;
}

bool Machine::drill(double* W, bool* has, bool* dec, std::array<int, 3>*) {
  auto H = [&](char L) { return has[Li(L)]; };
  auto Wv = [&](char L) { return W[Li(L)]; };
  Cyc& c = *cyc;
  bool ntx = ctl == "ntx", la = lathe || c.g >= 2830;
  int g0 = c.g >= 2830 ? c.g - 2000 : c.g;  // ×10
  int gi = g0 / 10;
  bool inc = mod.abs == 91 && !la;
  int d = la ? (gi >= 87 ? 0 : 2) : axes()[2];
  char dk = "XYZ"[d];
  int frac = g0 % 10;
  int pk = ntx ? (frac > 5 ? 2 : frac > 4 ? 1 : 0) : g0 == 730 ? 1 : (g0 == 830 || (la && g0 == 870)) ? 2 : 0;
  if (isNil(c.init)) c.init = p[d];
  const char* keys = la ? "XYZUVWRCABH" : "XYZUVWRCAB";
  bool anyK = false;
  for (const char* k = keys; *k; k++) if (H(*k)) anyK = true;
  if (!anyK) return false;
  double sgn = d == 0 ? xs() : 1;
  if (H('R')) c.R = inc || la ? c.init + Wv('R') : Wv('R');
  else if (isNil(c.R)) c.R = c.init;
  char inW = la ? "UVW"[d] : 0;
  if (H(dk)) c.Z = inc ? c.R + Wv(dk) : Wv(dk) / sgn;
  else if (inW && H(inW)) c.Z = c.R + Wv(inW) / sgn;
  auto um = [&](char k) -> double {
    if (!H(k)) return NIL;
    return dec[Li(k)] || (maz && opt.calc && k != 'P') || (!opt.calc && (k == 'Q' || k == 'R')) ? Wv(k) : Wv(k) / 1000;
  };
  if (H('Q')) c.Q = std::fabs(um('Q'));
  if (H('P')) c.P = Wv('P');
  double n;
  if (maz && c.g < 2830) n = H('L') ? Wv('L') : 1;
  else n = H('K') ? Wv('K') : H('L') ? Wv('L') : 1;
  if (n <= 0) return false;
  if (isNil(c.Z)) { warn("G" + gName(c.g) + " mangler " + std::string(1, dk) + "-dybde", "feil", false); return false; }
  for (int r = 0; r < std::min(n, 1000.0); r++) {
    double sv = W[Li(dk)]; bool sh_ = has[Li(dk)];
    double si = inW ? W[Li(inW)] : NIL; bool shi = inW ? has[Li(inW)] : false;
    has[Li(dk)] = false; if (inW) has[Li(inW)] = false;
    // rotasjon (C) og målpunkt uten dybdeaksen
    bool rc = false;
    {
      Mod& m = mod;
      bool noB = false;
      if (tl_ && !g12) {
        if (H('B') && !noB) abc[1] = m.abs == 91 && !la ? N0(abc[1]) + Wv('B') : Wv('B');
        double cc = NIL;
        if (H('C')) cc = m.abs == 91 && !la ? abc[2] + Wv('C') : Wv('C');
        if (la && H('H')) cc = abc[2] + Wv('H');
        double u = NIL;
        if (ctl == "maz" && H('U')) u = m.abs == 91 ? abc[3] + Wv('U') : Wv('U');
        if (!isNil(cc) || !isNil(u)) {
          if (isNil(cc)) ci = 3; else if (isNil(u)) ci = 2; else ci = sp == 2 ? 3 : 2;
          if (!cm) { cm = true; cl = ang(); }
          if (!isNil(cc)) abc[2] = roll(cc, abc[2], H('C') && m.abs != 91 && !la);
          if (!isNil(u)) abc[3] = roll(u, abc[3], m.abs != 91);
          rc = true;
        }
      }
    }
    V3 t = p;
    {
      Mod& m = mod;
      const char AX[3] = {'X', 'Y', 'Z'};
      bool any = false;
      for (int i = 0; i < 3; i++) if (H(AX[i])) { any = true; double Dd = i == 0 ? xs() : 1; t[i] = m.abs == 91 && !la ? t[i] + Wv(AX[i]) / Dd : Wv(AX[i]) / Dd; }
      if (la) for (int i = 0; i < 3; i++) { char k = "UVW"[i]; if (H(k)) { any = true; t[i] += Wv(k) / (i == 0 ? xs() : 1); } }
      if (g12) { if (H('C')) { any = true; t[1] = Wv('C'); } if (la && H('H')) { any = true; t[1] += Wv('H'); } }
      if (polar && any && (H('X') || H('Y'))) {
        auto ax = axes();
        int a = ax[0], b = ax[1];
        double rr = H(AX[a]) ? Wv(AX[a]) : !isNil(pr) ? pr : 0;
        double w = H(AX[b]) ? (m.abs == 91 ? N0(pa) + Wv(AX[b]) : Wv(AX[b])) : !isNil(pa) ? pa : 0;
        pr = rr; pa = w;
        t[a] = rr * std::cos(w * D2R); t[b] = rr * std::sin(w * D2R);
      }
      if (!any) t = p;
    }
    W[Li(dk)] = sv; has[Li(dk)] = sh_; if (inW) { W[Li(inW)] = si; has[Li(inW)] = shi; }
    t[d] = p[d];
    auto at = [&](double z) { V3 q = t; q[d] = z; return Pt{q[0], q[1], q[2], 0, false}; };
    if (rc || hyp3(t, p) > 1e-9) emit(0, {Pt{t[0], t[1], t[2], 0, false}});
    emit(0, {at(c.R)});
    double upd = (c.R - c.Z) > 0 ? 1 : (c.R - c.Z) < 0 ? -1 : 1;
    double gap = mod.unit == 20 ? 0.04 : 1;
    if (pk && c.Q > 0) {
      double z = c.R; int g = 0;
      while (upd * (z - c.Z) > 1e-9 && g++ < 500) {
        if (z != c.R && pk == 2) emit(0, {at(z + upd * gap)});
        z = upd * (z - c.Q * upd - c.Z) < 0 ? c.Z : z - c.Q * upd;
        emit(1, {at(z)});
        if (upd * (z - c.Z) > 1e-9) emit(0, {at(pk == 1 ? z + upd * gap : c.R)});
      }
    } else emit((gi == 84 || g0 == 740 || (gi == 88 && la)) ? 4 : 1, {at(c.Z)});
    if (!isNil(c.P) && c.P) { if (opt.legacyTime) time += c.P / 60000; else event(TK_DWELL, c.P / 1000); }
    if (gi == 84 || gi == 85 || gi == 89 || g0 == 740 || (gi == 88 && la)) emit(1, {at(c.R)});
    else emit(0, {at(c.R)});
    if (mod.ret == 98 && c.init != c.R) emit(0, {at(c.init)});
  }
  return true;
}

/* ---------- Dreiesykluser ---------- */
Machine::Contour Machine::contour(double P, double Q) {
  if (cap) fail("Dreiesyklus (G70–G73) kan ikke stå inne i en annen syklus sin kontur");
  Frame& f = top();
  auto a = f.p->labels.find(roundLL(P)), z = f.p->labels.find(roundLL(Q));
  if (a == f.p->labels.end() || z == f.p->labels.end()) fail("Finner ikke konturen N" + fmt(P) + "–N" + fmt(Q));
  int i0 = a->second[0];
  for (int x : a->second) if (x >= f.pc) { i0 = x; break; }
  int i1 = -1;
  for (int x : z->second) if (x >= i0) { i1 = x; break; }
  if (i1 < 0) fail("N" + fmt(Q) + " må komme etter N" + fmt(P));
  V3 sp_ = p; Mod sm = mod; int sl = line; const Block* sc = cur; auto sabc = abc;
  std::vector<Cap> capv;
  cornerEnd();
  cap = &capv;
  mod.comp = 40;
  const Index* fix = f.ix;   // f kan bli ugyldig hvis rammene endres
  size_t depth = fr.size();
  try {
    for (int i = i0; i <= i1; i++) {
      const Block& b = *fix->bl[i];
      if (b.empty || b.bad || (b.skip && opt.skip)) continue;
      line = i; cur = &b;
      for (auto& s : b.st.asg) set(b.evalRef(s.ref, *this), b.eval(s.e, *this));
      if (!b.st.words.empty()) words(b, b.st.words);
      if (fr.size() != depth) {
        if (fr.size() > depth) fr.erase(fr.begin() + (long)depth, fr.end());
        fail("Underprogramkall eller retur inne i konturen til en dreiesyklus støttes ikke");
      }
    }
  } catch (...) { cap = nullptr; throw; }
  cornerEnd();
  cap = nullptr;
  p = sp_; mod = sm; line = sl; cur = sc; abc = sabc;
  if (capv.empty()) fail("Konturen har ingen bevegelser");
  return {std::move(capv), i0, i1};
}
void Machine::skipTo(const Contour& k) {
  Frame& f = top();
  if ((f.pc >= k.i0 && f.pc <= k.i1 + 1) || f.pc == k.i0) f.pc = k.i1 + 1;
}
void Machine::turn(int g, double* W, bool* has, bool* dec) {
  auto H = [&](char L) { return has[Li(L)]; };
  auto Wv = [&](char L) { return W[Li(L)]; };
  auto um = [&](char k) -> double {
    if (!H(k)) return NIL;
    return dec[Li(k)] || (maz && opt.calc && k != 'P') || (!opt.calc && (k == 'Q' || k == 'R')) ? Wv(k) : Wv(k) / 1000;
  };
  V3 s = p;
  Lc& c = lc;
  bool pq = H('P') && H('Q');
  auto P3 = [](const V3& v) { return Pt{v[0], v[1], v[2], 0, false}; };
  if (g == 70) {
    if (!pq) fail("G70 trenger P og Q");
    Contour k = contour(Wv('P'), Wv('Q'));
    for (auto& m : k.cap) emit(m.t, m.list, false, m.line);
    emit(0, {P3(s)});
    skipTo(k);
    return;
  }
  if (g == 71 || g == 72) {
    if (!pq) {
      if (H('U') || H('W')) c.d = std::fabs(g == 71 ? (H('U') ? Wv('U') : Wv('W')) : (H('W') ? Wv('W') : Wv('U')));
      if (H('R')) c.e = Wv('R');
      return;
    }
    Contour k = contour(Wv('P'), Wv('Q'));
    double Dd = std::fabs(H('D') ? um('D') : (!isNil(c.d) && c.d ? c.d : 2));
    double e = std::fabs(isNil(c.e) ? 0.5 : c.e);
    double au = (H('U') && Wv('U') ? Wv('U') : 0) / xs(), aw = H('W') && Wv('W') ? Wv('W') : 0;
    int a = g == 71 ? 0 : 2, b = g == 71 ? 2 : 0;
    std::vector<V3> pl;
    for (auto& m : k.cap) for (auto& q : m.list) pl.push_back({q.x + au, q.y, q.z + aw});
    double sg = pl[0][a] <= s[a] ? 1 : -1;
    double bsd = s[b] - pl.back()[b];
    double bs = bsd > 0 ? 1 : bsd < 0 ? -1 : 1;
    double lim = 1e300;
    for (auto& q : pl) lim = std::min(lim, q[a] * sg);
    if (Dd < 1e-6) fail("G" + std::to_string(g) + ": kuttdybden er 0");
    auto mk = [&](double x, double z) { V3 q{0, 0, 0}; q[a] = x * sg; q[b] = z; return P3(q); };
    int g2 = 0;
    for (double lv = s[a] * sg - Dd; lv > lim + 1e-6 && g2++ < 500; lv -= Dd) {
      double stop = NIL;
      for (size_t i = 0; i < pl.size(); i++) {
        double x = pl[i][a] * sg;
        if (x >= lv - 1e-9) {
          if (i == 0) { stop = pl[0][b]; break; }
          const V3& p0 = pl[i - 1];
          double x0 = p0[a] * sg;
          stop = x == x0 ? p0[b] : p0[b] + (pl[i][b] - p0[b]) * (lv - x0) / (x - x0);
          break;
        }
      }
      if (isNil(stop)) stop = pl.back()[b];
      if ((s[b] - stop) * bs > 1e-6) {
        emit(0, {mk(lv, s[b])});
        emit(1, {mk(lv, stop)});
        emit(1, {mk(std::min(lv + e, s[a] * sg), stop + e * bs)});
        emit(0, {mk(std::min(lv + e, s[a] * sg), s[b])});
      }
    }
    bool first = true;
    for (auto& m : k.cap) {
      std::vector<Pt> l;
      for (auto& q : m.list) l.push_back({q.x + au, q.y, q.z + aw, 0, false});
      emit(first ? 0 : std::max(1, m.t), l, false);
      first = false;
    }
    emit(0, {P3(s)});
    skipTo(k);
    return;
  }
  if (g == 73) {
    if (!pq) { c.i = H('U') && Wv('U') ? Wv('U') : 0; c.k = H('W') && Wv('W') ? Wv('W') : 0; c.r = std::max(1.0, jsRound(H('R') && Wv('R') ? Wv('R') : 1)); return; }
    Contour k = contour(Wv('P'), Wv('Q'));
    int n = (int)std::min(200.0, !isNil(c.r) && c.r ? c.r : 1);
    for (int j = n - 1; j >= 0; j--) {
      double t = n > 1 ? double(j) / (n - 1) : 0;
      double dx = (H('U') && Wv('U') ? Wv('U') : 0) / xs() + N0(c.i) * t, dz = (H('W') && Wv('W') ? Wv('W') : 0) + N0(c.k) * t;
      for (auto& m : k.cap) { std::vector<Pt> l; for (auto& q : m.list) l.push_back({q.x + dx, q.y, q.z + dz, 0, false}); emit(m.t, l, false); }
      emit(0, {Pt{s[0] + dx, 0, s[2] + dz, 0, false}});
    }
    emit(0, {P3(s)});
    skipTo(k);
    return;
  }
  double X = H('X') ? Wv('X') / xs() : H('U') ? s[0] + Wv('U') / xs() : NIL;
  double Z = H('Z') ? Wv('Z') : H('W') ? s[2] + Wv('W') : NIL;
  if (g == 74 || g == 75) {
    if (isNil(X) && isNil(Z)) { c.ret = H('R') && Wv('R') ? Wv('R') : 0.5; return; }
    int a = g == 74 ? 2 : 0, b = g == 74 ? 0 : 2;
    V3 tg{isNil(X) ? s[0] : X, 0, isNil(Z) ? s[2] : Z};
    double pkv = std::fabs(N0(um(g == 74 ? 'Q' : 'P')));
    double pk = pkv ? pkv : std::fabs(tg[a] - s[a]);
    double shv = std::fabs(N0(um(g == 74 ? 'P' : 'Q')));
    auto sgn = [](double v) { return v > 0 ? 1.0 : v < 0 ? -1.0 : 0.0; };
    double da = sgn(tg[a] - s[a]); if (!da) da = -1;
    double db = sgn(tg[b] - s[b]); if (!db) db = 1;
    double e = !isNil(c.ret) && c.ret ? c.ret : 0.5;
    double y = s[b];
    for (int n = 0; n++ < 500;) {
      auto at = [&](double v) { V3 q{0, 0, 0}; q[a] = v; q[b] = y; return P3(q); };
      if (n > 1) emit(0, {at(s[a])});
      int j = 0;
      for (double vv = s[a]; (tg[a] - vv) * da > 1e-9 && j++ < 500;) {
        vv = (tg[a] - vv) * da <= pk ? tg[a] : vv + pk * da;
        emit(1, {at(vv)});
        if ((tg[a] - vv) * da > 1e-9) emit(0, {at(vv - e * da)});
      }
      emit(0, {at(s[a])});
      if (!shv || (tg[b] - y) * db <= 1e-9) break;
      y = (tg[b] - y) * db <= shv ? tg[b] : y + shv * db;
    }
    emit(0, {P3(s)});
    return;
  }
  if (g == 76) {
    if (isNil(X) && isNil(Z)) {
      double tm = std::floor((H('P') ? Wv('P') : 0) / 10000);
      c.tm = tm ? tm : 1; c.tq = std::fabs(N0(um('Q'))); c.tr = std::fabs(H('R') ? Wv('R') : 0);
      return;
    }
    double h = std::fabs(H('K') ? Wv('K') : !isNil(um('P')) ? um('P') : 0);
    double d1 = std::fabs(H('D') ? um('D') : (N0(um('Q')) ? um('Q') : h / 5));
    double tp = H('R') && Wv('R') ? Wv('R') : 0, outd = X <= s[0] ? 1 : -1;
    if (!h || !d1) fail("G76 trenger gjengedybde (P) og første kutt (Q)");
    std::vector<double> ds;
    {
      double d = 0;
      for (int n = 1; n < 100; n++) {
        double nx = std::max(d1 * std::sqrt((double)n), d + N0(c.tq));
        if (nx >= h - N0(c.tr) - 1e-9) { ds.push_back(h - N0(c.tr)); break; }
        ds.push_back(nx);
        d = nx;
      }
    }
    int tm = (int)(!isNil(c.tm) && c.tm ? c.tm : 1);
    for (int j = 0; j < tm; j++) ds.push_back(h);
    for (double d : ds) {
      double x = X + outd * (h - d);
      emit(0, {Pt{x + tp, 0, s[2], 0, false}});
      emit(4, {Pt{x, 0, Z, 0, false}});
      emit(0, {Pt{s[0], 0, Z, 0, false}});
      emit(0, {P3(s)});
    }
  }
}

/* ---------- Verdier og utstrekning ---------- */
bool Machine::valueAtFound(const std::string& key, int t, double& outv) const {
  auto it = hist.find(key);
  if (it == hist.end()) return false;
  auto& h = it->second;
  int a = 0, b = (int)h.i.size();
  while (a < b) { int m = (a + b) >> 1; if (h.i[m] <= t) a = m + 1; else b = m; }
  if (!a) return false;
  outv = h.x[a - 1];
  return true;
}
double Machine::valueAt(const std::string& key, int t) const { double v; return valueAtFound(key, t, v) ? v : NIL; }
std::optional<Machine::BB> Machine::bounds(int fm, double fv) const {
  V3 lo{1e99, 1e99, 1e99}, hi{-1e99, -1e99, -1e99};
  auto pass = [&](const Step& s) { return fm == 0 || (fm == 1 ? s.k == (int)fv : s.sp == (int)fv); };
  bool allF = false;
  for (auto& s : steps) if (s.t > 0 && pass(s)) { allF = true; break; }
  for (auto& s : steps) {
    if (s.ref || (allF && s.t == 0) || !pass(s)) continue;
    for (int i = s.a; i <= s.b; i++) for (int k = 0; k < 3; k++) { double v = pts[i * 3 + k]; if (v < lo[k]) lo[k] = v; if (v > hi[k]) hi[k] = v; }
  }
  if (lo[0] > hi[0]) return std::nullopt;
  return BB{lo, hi};
}

}  // namespace nc
