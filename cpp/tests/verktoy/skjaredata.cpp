// Kalkulatorens formler, tannantall fra kommentaren og dreieretning
#include <cstdio>

#include "../../src/ui/calc.h"
#include "../../src/ui/checks.h"
using namespace calc;
static int n = 0, bad = 0;
static void near(const char* t, double a, double b, double e) { n++; if (!(std::fabs(a - b) <= e)) { bad++; std::printf("FEIL %s: %.6g, ventet %.6g\n", t, a, b); } }
int main() {
  near("n", rpm(150, 10), 4774.65, 0.01);
  near("vc", speed(4774.65, 10), 150, 0.01);
  // hex mot geometrien: tannen ved utgangen av kuttet
  for (double ae : {0.5, 2.0, 4.9, 5.0, 8.0}) {
    const double D = 10, fz = 0.1;
    double mx = 0, sum = 0; const int N = 20000; const double a = engage(ae, D);
    for (int i = 0; i < N; i++) { const double h = fz * std::sin(a * (i + 0.5) / N); mx = std::max(mx, h); sum += h / N; }
    near("hex", hex(fz, ae, D), mx, 1e-4); near("hm", hm(fz, ae, D), sum, 1e-6);
    near("fz fra hex", hex(fzForHex(0.03, ae, D), ae, D), 0.03, 1e-9);
  }
  // Ra og Rt mot en tallmessig profil
  for (double R : {0.4, 0.8, 5.0}) for (double s : {0.1, 0.2, 0.3}) {
    const int N = 20001; double mean = 0, dev = 0; auto y = [&](int i) { const double x = -s / 2 + s * i / (N - 1); return R - std::sqrt(R * R - x * x); };
    for (int i = 0; i < N; i++) mean += y(i) / N;
    for (int i = 0; i < N; i++) dev += std::fabs(y(i) - mean) / N;
    near("Ra", ra(R, s), dev * 1000, dev * 1000 * 0.01); near("Rt", rt(R, s), y(0) * 1000, 1e-6);
    near("steg fra Ra", stepForRa(R, ra(R, s)), s, 1e-6);
  }
  near("mating for Ra 1,6 med R0,8", stepForRa(0.8, 1.6), 0.1995, 0.001);
  near("diameter i inngrep, kule", effDia(10, 5, 1), 6, 1e-9);
  near("diameter i inngrep, torus", effDia(10, 1, 1), 10, 1e-9);
  near("kappa", krRadius(1, 1), 90, 1e-9);
  near("innvendig mating", feedInside(1000, 40, 10), 750, 1e-9);
  near("effekt", power(100, 1700), 2.8333, 1e-3);
  near("moment", torque(2.8333, 1000), 27.06, 0.01);
  near("borspiss 118", drillTip(10, 118), 3.004, 0.001);
  auto T = [&](const char* t, int z) { ToolDef d = toolDefFromText(t); refineTool(d, t); near(t, d.z, z, 0); };
  T("PINNEFRES D12 Z4", 4); T("ENDMILL D10 3F", 3); T("ENDMILL D10 R1 6 FLUTE", 6); T("PINNEFRES D12", 0); T("PINNEFRES D12 TIL Z20", 0); T("PINNEFRES D12 Z5.5", 0); T("PLANFRES D63 Z=5", 5); T("ENDMILL 6MM 1 FAS", 0);
  auto H = [&](const char* t, bool l) { near(t, leftHand(t), l, 0); };
  H("GJENGETAPP M8 LH", true); H("TAP M8LH", true); H("BOR D8 L.H.", true); H("VENSTRESKJÆRENDE FRES", true); H("PINNEFRES D12", false); H("CALHOLM D8", false); H("SLH D8", false);
  std::printf("skjæredata: %d av %d ok\n", n - bad, n);
  return bad != 0;
}
