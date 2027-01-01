// g40: senteret av fresen ved G41/G42 og G40, regnet for hånd. Ø12 langs Y20 (radius 6, materialet over), så senteret går på Y14.
// En blokk som bare gjentar punktet verktøyet står i, skal ikke endre banen til naboene.
#include "ui/solid.h"
#include <cmath>
#include <cstdio>
using namespace nc;
static int feil = 0, antall = 0;
struct Ut { std::vector<std::array<double, 6>> c; std::vector<bool> har; double vol = 0; Solid emne; };
static Ut kjor(const std::string& prg, const char* maskin, double diam, double len) {
  static int ver = 0;
  Doc d; d.id = 1; d.ver = ++ver; d.name = "t"; d.ctl = maskin; d.lathe = true;
  d.lines = splitLines(prg);
  Opt o; o.tm = timeDefaults(d.ctl); Machine m({&d}, 1, o); m.run(); m.finish();
  Analysis a = analyze(d, {&d});
  SolidRun r; r.defs = toolDefs(m, &a, {}, {});
  std::vector<ToolInfo> T(r.defs.size());
  for (size_t q = 0; q < T.size(); q++) T[q].geo.r = compRadius(r.defs[q]);
  r.comp = compensate(m, T);
  r.start.initCyl(0, len, diam, 0);
  runSolid(r, m);
  Ut u;
  // bare stegene fra og med innkjøringen
  size_t k0 = 0; while (k0 < m.steps.size() && m.steps[k0].comp == 40) k0++;
  for (size_t k = k0; k < m.steps.size(); k++) {
    auto c = r.compOf.find((int)k); const Step& s = m.steps[k];
    u.har.push_back(c != r.compOf.end());
    if (u.har.back()) { auto &p = c->second.front(), &q = c->second.back(); u.c.push_back({p[0], p[1], p[2], q[0], q[1], q[2]}); }
    else { const double *p = &m.pts[s.a * 3], *q = &m.pts[s.b * 3]; u.c.push_back({p[0], p[1], p[2], q[0], q[1], q[2]}); }
  }
  for (double v : r.vol) u.vol += v;
  u.emne = solidAt(r, m, (int)m.steps.size());
  return u;
}
static const std::string HODE = "%\nO1\nG21 G90 G94 G40 G80 G49 G69\nN1 T03 T04 M6 (END MILL D12)\nM200\nG53 B0.\nG10.9 X0\nG54 G17\nG97 S4000 M3\nG0 X100. Y-40. C0. Z5.\n";
static Ut go(const std::string& slutt, const std::string& inn = "G41 D3 G1 X60. Y-20. F600\n") { return kjor(HODE + "Z-5.\n" + inn + "G1 Y20.\nX20.\n" + slutt + "M30\n%", "maz", 120, 40); }
static void near(const std::string& hva, double fikk, double skal, double tol) { antall++; if (!(std::fabs(fikk - skal) <= tol)) { feil++; std::printf("FEIL %s: %.4f, skal være %.4f\n", hva.c_str(), fikk, skal); } }
static void seg(const std::string& hva, const Ut& u, size_t k, double x0, double y0, double x1, double y1) {
  antall++;
  if (k >= u.c.size()) { feil++; std::printf("FEIL %s: mangler steg %zu\n", hva.c_str(), k); return; }
  const auto& c = u.c[k];
  if (std::hypot(c[0] - x0, c[1] - y0) > 1e-3 || std::hypot(c[3] - x1, c[4] - y1) > 1e-3) { feil++; std::printf("FEIL %s: %.3f,%.3f > %.3f,%.3f, skal være %.3f,%.3f > %.3f,%.3f\n", hva.c_str(), c[0], c[1], c[3], c[4], x0, y0, x1, y1); }
}
int main() {
  // stegene: 0 innkjøring, 1 Y20, 2 X20, så slutten
  const std::string UT = "G40 G1 X0. Y50.\n";
  Ut a = go(UT);
  seg("innkjøring", a, 0, 100, -40, 54, -20); seg("kontur", a, 2, 54, 14, 20, 14); seg("G40 med bevegelse", a, 3, 20, 14, 0, 50);
  { Ut u = go("G1 X20. Y20.\n" + UT); seg("dobbelt punkt: blokken foran", u, 2, 54, 14, 20, 14); seg("dobbelt punkt: står stille", u, 3, 20, 14, 20, 14); seg("dobbelt punkt: G40", u, 4, 20, 14, 0, 50); near("dobbelt punkt: volum", u.vol, a.vol, 0.01); }
  { Ut u = go("G1 X20. Y20.\nX20.\n" + UT); seg("tre like: blokken foran", u, 2, 54, 14, 20, 14); seg("tre like: står stille", u, 4, 20, 14, 20, 14); near("tre like: volum", u.vol, a.vol, 0.01); }
  { Ut u = go("G40 G1 X20. Y20.\nG1 X0. Y50.\n"); seg("G40 i samme punkt: blokken foran", u, 2, 54, 14, 20, 14); seg("G40 i samme punkt", u, 3, 20, 14, 20, 20); seg("G40 i samme punkt: neste", u, 4, 20, 20, 0, 50); }
  { Ut u = go("X20. Y20.\nG40 X20.\nG0 Z50.\n"); seg("dobbelt og G40: blokken foran", u, 2, 54, 14, 20, 14); seg("dobbelt og G40", u, 4, 20, 14, 20, 20); }
  { Ut b = go("G1 X10.\n" + UT), u = go("G1 X20. Y20.\nG1 X10.\n" + UT); seg("midt i konturen: blokken foran", u, 2, 54, 14, 20, 14); seg("midt i konturen: blokken etter", u, 4, 20, 14, 10, 14); near("midt i konturen: volum", u.vol, b.vol, 0.01); }
  // innerhjørnet i X60 Y20 skal regnes mellom naboene også med dobbelt punkt i hjørnet
  { Ut u = go(UT, "G41 D3 G1 X60. Y-20. F600\nG1 Y20.\nX60.\n"); seg("dobbelt i hjørnet", u, 1, 54, -20, 54, 14); near("dobbelt i hjørnet: volum", u.vol, a.vol, 0.01); }
  { Ut u = go(UT, "G41 D3 G1 X100. Y-40. F600\nX60. Y-20.\n"); seg("G41 i samme punkt", u, 0, 100, -40, 100, -40); seg("G41 i samme punkt: innkjøring", u, 1, 100, -40, 54, -20); near("G41 i samme punkt: volum", u.vol, a.vol, 0.01); }
  // bue før G40: endepunktet av buen er senteret av fresen vinkelrett på buen
  { Ut b = go("G3 X10. Y10. R10.\nG40 G1 X10. Y30.\n"), u = go("G3 X10. Y10. R10.\nG1 X10. Y10.\nG40 G1 X10. Y30.\n"); near("bue: volum", u.vol, b.vol, 0.01); near("bue: slutt", u.c[3][3], b.c[3][3], 1e-6); }
  // Blokker som bare går langs verktøyaksen: hjørnet regnes mellom bevegelsene i planet foran og etter (Matrix side 12-41 til 12-43)
  auto fri = [](const std::string& p, double diam = 200) { return kjor(HODE + p + "G40 G1 X0. Y50.\nG0 Z50.\nM30\n%", "maz", diam, 40); };
  // Innerhjørne mellom linje og bue: verktøyet snur der de forskjøvne banene krysser hverandre, og følger ikke buen fra starten.
  // Buen har senter i X40 Y35. Linjen er X54 og den forskjøvne buen R31: Y = 35 - sqrt(31² - 14²) = 7,341
  { Ut u = fri("Z-5.\nG41 D3 G1 X60. Y-20. F600\nY20.\nG2 X20. Y20. R25.\n");
    near("linje og bue: X", u.c[1][3], 54, 0.01); near("linje og bue: Y", u.c[1][4], 7.341, 0.02); near("linje og bue: buen begynner der", u.c[2][1], u.c[1][4], 1e-4); }
  { Ut u = fri("Z-5.\nG42 D3 G1 X20. Y20. F600\nG3 X60. Y20. R25.\nG1 Y-20.\n");  // andre veien
    near("bue og linje: X", u.c[2][0], 54, 0.01); near("bue og linje: Y", u.c[2][1], 7.341, 0.02); }
  { Ut u = fri("G41 D3 G1 X60. Y-20. F600\nZ-5.\nY20.\nX20.\n");  // Z ned etter innkjøringen: fresen skal stå langs første kontur
    seg("Z etter G41: innkjøring", u, 0, 100, -40, 54, -20); seg("Z etter G41: rett ned", u, 1, 54, -20, 54, -20); seg("Z etter G41: kontur", u, 2, 54, -20, 54, 14);
    // arealet innenfor 6 mm fra banen ganger dybden 5 er 7068 mm3. Volumet måles i skiver på 0,3 mm, så en grunn lomme blir 1–2 % feil
    near("Z etter G41: volum", u.vol, 7068, 120); }
  { Ut u = fri("G41 D3 G1 X60. Y-20. F600\nZ2.\nZ-5. F200\nY20.\nX20.\n"); seg("Z i to blokker etter G41", u, 2, 54, -20, 54, -20); near("Z i to blokker etter G41: volum", u.vol, 7068, 120); }
  { Ut u = fri("Z-5.\nG41 D3 G1 X60. Y-20. F600\nY20.\nZ-6.\nX20.\n");  // Z i innerhjørnet: skjæringspunktet, ikke inn i veggen
    seg("Z i innerhjørnet: før", u, 1, 54, -20, 54, 14); seg("Z i innerhjørnet: rett ned", u, 2, 54, 14, 54, 14); seg("Z i innerhjørnet: etter", u, 3, 54, 14, 20, 14);
    antall += 2; if (!u.emne.has(57, 23, -2) || !u.emne.has(61, 0, -2)) { feil++; std::printf("FEIL Z i innerhjørnet: hakk i veggen\n"); } if (u.emne.has(54, 14, -5.9)) { feil++; std::printf("FEIL Z i innerhjørnet: står igjen i hjørnet\n"); } }
  { Ut u = fri("Z-5.\nG41 D3 G1 X60. Y-20. F600\nY20.\nZ-6.\nX100.\n");  // ytterhjørnet rundes én gang, før Z
    seg("Z i ytterhjørnet: rundes før Z", u, 1, 54, -20, 60, 26); seg("Z i ytterhjørnet: rett ned", u, 2, 60, 26, 60, 26); seg("Z i ytterhjørnet: etter", u, 3, 60, 26, 100, 26); }
  { Ut u = fri("G41 D3 G1 Z-5. F600\nX60. Y-20.\nY20.\nX20.\n");  // G41 på en blokk uten bevegelse i planet: neste blokk er innkjøringen
    seg("G41 på Z-blokk", u, 0, 100, -40, 100, -40); seg("G41 på Z-blokk: innkjøring", u, 1, 100, -40, 54, -20); seg("G41 på Z-blokk: kontur", u, 2, 54, -20, 54, 14); }
  // Sylinderinterpolasjon: Ø8 i spor på radius 26, programmert på Z-20 fra C0 til C180. Radien legges på samme side hele veien
  for (int g : {41, 42}) for (const char* mk : {"fl", "maz"}) {
    const std::string H = mk[0] == 'f' ? "%\nO1\nG21 G40 G80\nN1 T0101 (ENDEFRES D8)\nG98 G97 S4000 M13\nG0 X70. Z-10. C0.\n" : "%\nO1\nG21 G90 G94 G40 G80\nN1 T01 T02 M6 (ENDEFRES D8)\nM200\nG97 S4000 M3\nG0 B90. C0.\nG0 X70. Y0. Z-10.\n";
    Ut u = kjor(H + "G1 X52. F200\nG19\nG7.1 C26.\nG" + std::to_string(g) + " D1 G1 Z-20.\nC180.\nG40 Z-10.\nG7.1 C0\nG18\nG0 X90.\nM30\n%", mk, 60, 80);
    const std::string n = "G7.1 med G" + std::to_string(g) + " på " + mk + ": ";
    const double skal = g == 41 ? -16 : -24;
    for (auto& c : u.c) near(n + "tuppen på mantelen", std::min(std::hypot(c[0], c[1]), std::hypot(c[3], c[4])), 26, 1e-3);
    for (double v : {30., 60., 85., 95., 120., 150.}) {
      const double x = 28 * std::cos(v * PI / 180), y = 28 * std::sin(v * PI / 180);
      for (double dz : {-4.3, -3.7, 3.7, 4.3}) { antall++; if (u.emne.has(x, y, skal + dz) != (std::fabs(dz) > 4)) { feil++; std::printf("FEIL %sC%.0f Z%.1f\n", n.c_str(), v, skal + dz); } }
    }
  }
  std::printf("%d kontroller, %d feil\n", antall, feil);
  return feil ? 1 : 0;
}
