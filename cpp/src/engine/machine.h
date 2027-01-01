// Simulering: Macro B-tolk og baneberegning
#pragma once
#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "index.h"
#include "timing.h"

namespace nc {

using V3 = std::array<double, 3>;
using M3 = std::array<V3, 3>;

struct Limits {  // endebegrensninger: X (diameter på dreiemaskiner), Y, Z, B og C
  bool x = false, y = false, m = false;  // m: maskinkoordinater (gjelder X, Y og Z)
  double x0 = NIL, x1 = NIL, y0 = NIL, y1 = NIL;
  bool z = false, b = false, c = false;
  double z0 = NIL, z1 = NIL, b0 = NIL, b1 = NIL, c0 = NIL, c1 = NIL;
};
struct Checks {  // kontroller som kan skrus av og på
  bool css = true;     // G96 uten turtallsgrense
  bool comp = true;    // H og D som ikke passer til T
  double smax[3] = {0, 0, 0};  // maskinens høyeste turtall: fres, hovedspindel, andre spindel (0 = ikke kontroller)
};

struct Opt {
  bool calc = true, skip = true;
  double rapid = 20000;
  V3 home{0, 0, 200};
  long long maxBlocks = 1500000, maxSteps = 3000000;
  std::string links, tail;
  std::vector<std::pair<std::string, double>> start;  // startverdier: nummer eller navn
  int prog = -1;      // startlinje for program, -1 = første
  bool tcpT = false;
  std::optional<Limits> lim;
  TimeCfg tm;         // tidsmodell
  bool legacyTime = false;  // gammel tidsberegning (for sammenligning med JS)
  double tc = 0, tf = 100;  // gammel: verktøyskifte (s) og matefaktor (%)
  double arcTol = 0.02;     // største avvik i radius for G2/G3 (mm)
  bool spinCheck = true;    // advar om mating mens ingen spindel går
  Checks ck;
};

struct Step {
  uint8_t t = 0;      // 0 ilgang 1 mating 2 G2 3 G3 4 gjenge
  bool ref = false, tin = false;
  uint8_t lim = 0;    // bitmaske X=1 Y=2 Z=4 B=8 C=16
  uint8_t dir = 0;    // 3 eller 4: siste dreieretning på spindelen som brukes (0 = ukjent)
  bool corner = false;  // fas eller hjørneradius laget av ,C eller ,R
  int a = 0, b = 0;   // punktindekser
  int line = 0, doc = 0;
  double T = 0, F = 0, S = 0, len = 0, dt = 0;
  std::string w;      // nullpunkt-tekst
  double B = NIL, C = 0;
  bool hasV = false; V3 v{0, 0, 0};
  bool rotV = false; float a0 = 0, a1 = 0, b0 = 0, b1 = 0;  // aksen dreier under steget: C- og B-vinkel ved start og slutt
  int hd = 1, sp = 1, k = 0;
  int ti = -1;        // verktøyindeks
  // tidsmodell
  double rate = 0;    // fart langs banen mm/min (0 for ilgang). Dreier bare B/C uten at punktet flytter seg: grader/min
  double rpm = 0;     // virkelig turtall ved mating: S, eller ved G96 snittet over diameteren i steget, så rate = F · rpm (0 for ilgang)
  V3 dm{0, 0, 0};     // maskinforflytning X Y Z (X i radius)
  double dB = 0, dC = 0;  // rotasjon i grader
  bool tcp = false;
  double t1 = 0;      // klokketid ved slutten av steget (min)
  bool mill = false;  // fresemodus (C-akse eller roterende verktøy)
  uint8_t comp = 40;  // 40, 41 eller 42
  uint8_t plane = 18;
  double cyl = 0;     // radien fra G7.1 (sylinderinterpolasjon), 0 ellers
};
// Verktøyaksen i brøkdelen f av steget
V3 stepAxis(const Step& s, double f);
struct Tool {
  double T = 0; int line = 0, hd = 1, sp = 1; double B = NIL; int doc = 0;
  double rap = 0, cut = 0, other = 0; int n = 0; double zmin = 1e300;
};
struct Hist {
  std::string key; VK n;
  std::vector<int> i; std::vector<double> x;
  double min = 1e300, max = -1e300; int w = 0; double last = NIL;
};
struct OutLine { std::string t; int line, doc; };

struct Machine : Ctx {
  Machine(const std::vector<const Doc*>& docs, int main, const Opt& opt);
  bool run(long long n = 1LL << 60);   // true når ferdig
  double valueAt(const std::string& key, int t) const;  // NaN = tom, *found=false hvis ikke satt
  bool valueAtFound(const std::string& key, int t, double& out) const;
  const Hist* findHist(const std::string& key) const;  // også navn fra SETVN. nullptr: programmet har ikke satt den
  bool computed(const VK& k) const;  // stilling, modalkoder, klokke og verktøynummer: get() regner dem, og historikken har dem ikke
  struct BB { V3 lo, hi; };
  std::optional<BB> bounds(int fltMode = 0, double fltV = 0) const;  // 0 alle, 1 verktøy k, 2 spindel
  void finish();     // tidsberegning etter kjøring
  void inferAxes();  // retningen til roterende verktøy på maskiner uten B-akse
  // antall bevegelser når t blokker er utført. ts[k] settes etter blokk k, så den siste utførte er ts[t - 1]
  int stepEnd(int t) const { return t <= 0 || ts.empty() ? 0 : ts[std::min((size_t)t, ts.size()) - 1]; }

  Opt opt;
  std::vector<IndexP> all;
  const Index* ix = nullptr;
  std::string ctl;
  const MachineDef* md = nullptr;  // egenskapene til maskinen, se machines.h
  bool maz = false, mt = false, tl_ = true, lathe = false, dia = true, atc = false;
  // resultater
  std::vector<double> pts;
  std::vector<Step> steps;
  std::vector<int> tl, td, ts, tf;   // spor: linje, dokument, steg, nivå per blokk
  std::vector<Prob> probs;
  std::unordered_map<std::string, Hist> hist;
  std::vector<std::string> histOrder;
  std::vector<OutLine> out;
  std::vector<Tool> tools;
  std::vector<TimeEvent> events;
  std::vector<WaitMark> waitMarks;
  double timeSum = 0;     // sum av alle kanaler etter hverandre
  bool twoHeads = false;
  TimeSum tsum;
  double time = 0;   // minutter
  long long count = 0;
  bool done = false;
  bool alarm = false;

  // Ctx
  double get(const VK& k) override;
  int depth() const { return (int)fr.size() - 1; }  // nivået nå, som i tf. -1: programmet er ferdig
  void warn(const std::string& msg) override { warn(msg, "info", true); }
  void warn(const std::string& msg, const std::string& sev, bool once = true);

 private:
  struct Loc { std::array<double, 34> v; Loc() { v.fill(NIL); } };
  struct Frame {
    const Index* ix; const Prog* p; int pc; std::shared_ptr<Loc> loc; int kind; long long l = 1;
    std::vector<std::pair<int, double>> args; int start = -1; int ie = -1;
  };
  struct Mod {
    int mot = 0, plane = 18, abs = 90, unit = 21, comp = 40, len = 490, fm = 95, ret = 98, wcs = 54, wp = 0, css = 97;
    double F = 0, S = 0, T = 0, D = 0, H = 0, smax = 0, M = NIL, N = NIL;
    double E = NIL;  // stigning gitt med E i gjenging (ellers gjelder F)
  };
  struct Rot { M3 m; V3 c; bool o = false, twp = false, al = false; };
  struct Scl { V3 c, k; };
  struct Cyc { int g = 0; double init = NIL, R = NIL, Z = NIL, Q = NIL, P = NIL, H = NIL; };
  struct Lc { double r = NIL, d = NIL, e = NIL, i = NIL, k = NIL, ret = NIL, tm = NIL, tq = NIL, tr = NIL; bool hasT = false; V3 t{0, 0, 0}; };
  struct G12 { double y; int pl; };
  struct Head {
    V3 mp, p; std::array<double, 4> abc; Mod mod; int tool; bool cm; double cl; int ci;
    std::optional<Cyc> cyc; double pend; std::optional<Rot> rot; bool dia; Lc lc;
  };
  struct Pt { double x, y, z, r; bool hasR; };
  struct Cap { int t; std::vector<Pt> list; int line; Mod mod; };  // mod: F, S og G41/G42 som gjaldt i blokken
  struct Modal { ProgId o; std::vector<std::pair<int, double>> loc; long long l; };
  struct ArcR { std::vector<Pt> l; bool lin = false; bool ok = true; };

  std::map<int, bool> tail;
  bool tin = false;
  std::map<int, Head> heads;
  int head = 1, sp = 1;
  bool cm = false;
  double cl = 0;
  std::unordered_map<long long, double> v;
  std::unordered_map<std::string, double> vs;
  std::unordered_map<std::string, long long> names;
  V3 hm, mp, p, sh{0, 0, 0}, g52{0, 0, 0};
  std::array<double, 4> abc{0, NIL, 0, 0};
  double cProg[2] = {NIL, NIL};  // C og U slik de sto i programmet, uten korteste vei
  int ci = 2;
  std::unordered_set<std::string> seen;
  Mod mod;
  std::optional<Rot> rot;
  std::optional<Scl> scl;
  std::optional<std::array<double, 3>> mir;
  bool polar = false; double pr = NIL, pa = NIL;
  double pend = 0;
  std::optional<Cyc> cyc;
  Lc lc;
  uint8_t tap = 0;      // gjengetapp: 1 = F følger G94/G95, 2 = F er stigningen (synkron)
  double arcR = 0;      // radien i buen som lages (for G93)
  bool m98 = false;     // blokken har M98/M198: H og P hører til kallet, ikke til C-aksen eller buen
  // Figurrotasjon (M98 med I/J/K og L): underprogrammet dreies om senteret for hver gang
  struct Fig { size_t depth; V3 s, c; double w, sum; };  // nivå, startpunkt, senter, vinkel per gang og til nå
  std::optional<Fig> fig;
  int axNr[3] = {0, 1, 2};  // nummeret til X, Y og Z i #5201– og utover (MachineDef::sysAx)
  size_t histN = 0;     // verdier lagret i hist til sammen
  std::map<int, long long> linksG, linksM;
  std::vector<Frame> fr;
  std::optional<Modal> modal;
  std::vector<Cap>* cap = nullptr;
  int line = 0; const Block* cur = nullptr;
  double t1 = 0, t2 = 0;
  std::optional<V3> skipP;
  std::optional<G12> g12;
  double cyl = NIL;
  std::set<std::string> lseen;
  std::optional<V3> refw;
  int tool = -1;
  std::array<double, 4> lastRot{0, NIL, 0, 0};
  std::array<double, 4> fed{0, NIL, 0, 0};  // stillingen mating av A, B, C og C2 regnes fra: etter siste steg eller indeksering
  TimeState tstate;
  int spinMode = 1;              // 0 fres, 1 hovedspindel, 2 andre spindel
  std::array<bool, 3> spinRun{false, false, false};

  double ang() const { return abc[ci]; }
  bool tcpFix() const { return mod.len > 431 && mod.len < 440 && !(md->tcpOpt && !opt.tcpT); }
  double xs() const { return dia ? 2 : 1; }
  bool cOn() const { return tl_ && cm && !g12 && !(rot && rot->twp) && !tcpFix(); }
  Frame& top() { return fr.back(); }
  std::string key(const VK& n);
  double axv(const V3& q, int i) const;
  void histAdd(Hist& h, int t, double val);
  double cssDia(double d0, double d1) const;
  double rpmAt() const;
  long long wpVar(long long n) const { return (n <= 48 || opt.legacyTime ? 7001 : 14001) + (n - 1) * 20; }  // G54.1 Pn
  void dwell(double v);
  void angle(double a, const bool* given, V3& t);
  void turnFig();
  void polarStart(int a, int b);
  void set(VK n, double val, bool silent = false);
  double off(int i);
  std::array<int, 3> axes() const;
  V3 fwd(const V3& q);
  V3 inv(const V3& m);
  void sync() { p = inv(mp); }
  double roll(double t, double c, bool abs) const;
  void turnC(int k, double t, bool abs);
  void emit(int t, const std::vector<Pt>& list, bool ref = false, int ln = -1);
  uint8_t limit(const Pt& c, const V3& m1, bool ref);
  uint8_t limitRot();
  void limitHit(char ax, double val, double b0, double b1);
  // ,C og ,R: hjørnet lages når neste bevegelse er kjent
  struct Corner { bool on = false, rnd = false; double v = 0; V3 p0{}, p1{}; int line = 0, doc = 0, step = -1; } crn;
  char cornerLast = 0;
  void cornerEnd();
  void corner(const V3& next);
  void warnAt(int ln, int doc, const std::string& msg, const std::string& sev);
  void checkSpeed(double rpm);
  int sLine = -1, sDoc = 0;           // der S sist ble programmert
  std::array<uint8_t, 3> spinDir{0, 0, 0};
  struct Off { char L; double T, n; int line, doc; };
  std::vector<Off> offs;              // H og D i bruk per verktøy
  void checkOffsets();
  std::map<double, std::array<int, 3>> noSpin;  // verktøy -> steg, linje og dokument for den første matingen uten spindel
  std::set<double> probeT;            // verktøy som måler med G31
  void checkSpin();
  double tilt() const;
  bool vec(double a, V3& out) const;
  void swap(int h);
  int mkTool(double T, int line, int kind);
  void arc(bool cw, const V3& tgt, const double* W, const bool* has);
  ArcR arcPts(bool cw, V3 s, V3 tgt, const double* W, const bool* has);
  void step();
  void jump(double n);
  void call(const ProgId& o, const std::vector<std::pair<int, double>>* locals, int kind, long long l = 1);
  void args(const std::vector<std::pair<int, double>>& locals);
  void ret(double pn = NIL);
  void block(const Block& b, int i);
  void doStmts(const Block& b, const Stmts& s);
  void print(const Block& b);
  const char* counts(const Block& b, const std::vector<Word>& ws) const;
  void words(const Block& b, const Stmts& st);
  bool gcodes(const std::vector<int>& G, double* W, bool* has, bool* dec);
  bool drill(double* W, bool* has, bool* dec, std::array<int, 3>* dummy);
  struct Contour { std::vector<Cap> cap; int i0, i1; };
  Contour contour(double P, double Q, bool finish = false);
  void turn(int g, double* W, bool* has, bool* dec);
  void skipTo(const Contour& k);
  void event(int kind, double sec);
  friend struct TimePlanner;
};

Timeline timeline(const Machine* a, int ha, const Machine* b, int hb);

}  // namespace nc
