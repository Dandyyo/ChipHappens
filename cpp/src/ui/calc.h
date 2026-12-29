// Skjæredata: turtall, mating, sponlykkelse, overflate og effekt. Rene formler uten tilstand.
// Lengder i mm, vc i m/min, vf i mm/min, Ra og Rt i µm, vinkler i grader.
#pragma once
#include <algorithm>
#include <cmath>
#include "../engine/i18n.h"

namespace calc {
constexpr double PI = 3.14159265358979323846, RAD = PI / 180;
constexpr double RA_RT = 0.256600119638;  // Ra/Rt for en rad like buer: 4/(9·√3)

inline double rpm(double vc, double D) { return D > 0 ? vc * 1000 / (PI * D) : 0; }
inline double speed(double n, double D) { return PI * D * n / 1000; }

/* ---------- Fresing ---------- */
// vinkelen tannen er i inngrep: ae er sidesteget, D diameteren
inline double engage(double ae, double D) { return D > 0 ? std::acos(std::max(-1.0, std::min(1.0, 1 - 2 * std::min(ae, D) / D))) : 0; }
// største sponlykkelse. Når ae er minst halve diameteren, når tannen full mating
inline double hex(double fz, double ae, double D, double kr = 90) {
  if (D <= 0) return 0;
  const double e = std::min(1.0, ae / D);
  return fz * std::sin(kr * RAD) * (e >= 0.5 ? 1 : 2 * std::sqrt(e * (1 - e)));
}
// midlere sponlykkelse over inngrepsvinkelen
inline double hm(double fz, double ae, double D, double kr = 90) {
  const double a = engage(ae, D);
  return a > 1e-9 ? fz * std::sin(kr * RAD) * 2 * std::min(ae, D) / (D * a) : 0;
}
// matingen per tann som gir ønsket største sponlykkelse
inline double fzForHex(double h, double ae, double D, double kr = 90) { const double k = hex(1, ae, D, kr); return k > 1e-9 ? h / k : 0; }
// innstillingsvinkelen ved toppen av kuttet når skjæret er en radius r og ap er mindre enn radien
inline double krRadius(double ap, double r) { return r <= 0 || ap >= r ? 90 : std::acos(1 - ap / r) / RAD; }
// største diameter i inngrep på en radius- eller torusfres
inline double effDia(double D, double r, double ap) { r = std::min(r, D / 2); return r <= 0 || ap >= r ? D : D - 2 * r + 2 * std::sqrt(ap * (2 * r - ap)); }
inline double mrr(double ap, double ae, double vf) { return ap * ae * vf / 1000; }  // cm3/min

struct Mat { const char* name; double kc1, mc; };  // skjærekraft ved 1 mm spon og hvor mye den synker
inline const Mat* mats(int& n) {
  static const Mat M[] = {{N_("Stål (ISO P)"), 1700, 0.25}, {N_("Rustfritt (ISO M)"), 2000, 0.21}, {N_("Støpejern (ISO K)"), 1100, 0.28}, {N_("Aluminium (ISO N)"), 700, 0.25}, {N_("Titan (ISO S)"), 1400, 0.23}, {N_("Nikkellegering (ISO S)"), 2700, 0.25}};
  n = 6;
  return M;
}
inline double kc(const Mat& m, double h) { return m.kc1 * std::pow(std::max(0.005, h), -m.mc); }
inline double power(double cm3min, double kcv) { return cm3min * kcv / 60000; }  // kW
inline double torque(double kW, double n) { return n > 0 ? kW * 30000 / (PI * n) : 0; }  // Nm

/* ---------- Overflate ---------- */
// rygghøyden (µm) når buer med radius R ligger s fra hverandre, og motsatt
inline double rt(double R, double s) { return R <= 0 ? 0 : s >= 2 * R ? R * 1000 : (R - std::sqrt(R * R - s * s / 4)) * 1000; }
inline double stepForRt(double R, double um) { const double h = std::max(0.0, um / 1000); return h >= R ? 2 * R : 2 * std::sqrt(h * (2 * R - h)); }
inline double ra(double R, double s) { return RA_RT * rt(R, s); }
inline double stepForRa(double R, double um) { return stepForRt(R, um / RA_RT); }

/* ---------- Bue: mating i senteret av fresen ---------- */
// innvendig bue eller hull med diameter Dw: senteret går saktere enn skjæret
inline double feedInside(double vf, double Dw, double D) { return Dw > D ? vf * (Dw - D) / Dw : 0; }
inline double feedOutside(double vf, double Dw, double D) { return Dw > 0 ? vf * (Dw + D) / Dw : 0; }

/* ---------- Boring og gjenging ---------- */
inline double drillTip(double D, double ang) { return ang >= 180 || ang <= 0 ? 0 : D / 2 / std::tan(ang * RAD / 2); }
inline double drillMrr(double D, double vf) { return PI * D * D / 4 * vf / 1000; }
}  // namespace calc
