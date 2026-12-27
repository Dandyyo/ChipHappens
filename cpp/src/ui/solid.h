// 3D-modell av emnet for fler-operasjonsmaskiner (dreiing + fresing, begge spindler)
//
// Emnet lagres som radielle stråler (dexler) i sylinderkoordinater: én stråle per (vinkel, Z),
// og hver stråle har opptil K intervaller [r0, r1] med materiale. Det gir eksakt dreiing (samme
// fjerning for alle vinkler), og fresing, boring og hull i alle retninger.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../engine/analyze.h"
#include "../engine/machine.h"
#include "cutsim.h"
#include "tools.h"

// Plassering av andre spindel i forhold til hovedspindelen
struct SubXf {
  bool on = true;
  double L = 0;      // Z0 på andre spindel ligger L mm bak Z0 på hovedspindelen
  double C = 0;      // vinkel ved overføring (grader)
  bool mirY = false; // speil Y
};

struct Solid {
  static constexpr int K = 5;
  bool ok = false;
  int nT = 0, nZ = 0;
  double z0 = 0, dz = 1, dT = 1, rmax = 0;
  float qs = 1;               // mm per enhet i iv
  std::vector<uint16_t> iv;  // nT*nZ*K*2, radius i enheter av qs
  std::vector<uint8_t> n;    // antall intervaller per stråle
  std::vector<uint8_t> tg;   // nT*nZ*K*2: verktøyfargen (1–126) som skar flaten, 0 = råemne
  std::vector<uint8_t> ct;   // siste verktøyfarge per stråle
  uint8_t tag = 0;           // fargen som settes av sub()
  double cut = 0;            // avvirket siden sist nullstilt, i mm2 radian/2 (se cutVol)
  double cutVol() const { return cut * dT * dz / 2; }
  float r(int c, int k, int e) const { return iv[(size_t)c * K * 2 + 2 * k + e] * qs; }
  uint16_t q(double r) const { double v = r / qs; return (uint16_t)(v <= 0 ? 0 : v >= 65535 ? 65535 : std::lround(v)); }
  void setQ(double rm) { qs = (float)(rm * 1.0005 / 65535.0); }
  void initCyl(double zFront, double len, double dOut, double dIn, bool fine = false);
  void initBox(double x0, double x1, double y0, double y1, double zb, double zt, bool fine = false);
  int col(int it, int iz) const { return iz * nT + it; }
  void sub(int c, float lo, float hi);
  bool inside(double x, double y, double z, double tol) const;
  double volume() const;
};

// Én dreieoperasjon: skjærets form i (z, r) i forhold til programmert punkt
struct TurnShape {
  std::vector<std::array<double, 2>> poly;
  double beta = 0, w = 0;   // retning mot holderen (rad), stikkbredde
  double cz = 0, cr = 0;    // fra programmert punkt til senter av neseradien
  double gouge = 0;             // mm av konturen der platen ikke går klar
  int tool = -1;
};
// Form på dreieplaten i (z, r): spiss i origo, holder i retning beta, nedre skjærkant i vinkel beta+e0
std::vector<std::array<double, 2>> insertPoly(const ToolDef& d, double beta, double e0, double ang, double& cz, double& cr);

struct SolidRun {
  Solid start;
  SubXf xf;
  std::vector<ToolDef> defs;            // per verktøyindeks
  std::vector<CompPath> comp;           // G41/G42: senteret av skjæret per steg
  std::map<int, std::vector<std::array<double, 3>>> compOf;  // steg -> punktene langs senterbanen
  std::vector<int> shapeOf;             // per steg: indeks i shapes (-1 = ingen dreiefjerning)
  std::vector<TurnShape> shapes;
  std::vector<int> hits;                // ilgang gjennom materialet (stegindekser)
  std::vector<int> bodyHits;            // hals eller holder inne i materialet
  std::vector<std::pair<int, std::shared_ptr<Solid>>> ck;
  int skipped = 0;                      // steg med ukjent verktøy
  double ms = 0;
  std::vector<float> vol;               // avvirket volum per steg (mm3)
  std::vector<uint8_t> tagOf;           // verktøyfarge per verktøyindeks
  std::vector<double> tagT;             // T-nummer per farge
  std::atomic<float> progress{0};
  std::atomic<bool> cancel{false};
  std::atomic<bool> done{false};
};
// Kjør hele programmet (kan ta litt tid; kalles i bakgrunnen)
void runSolid(SolidRun& run, const nc::Machine& m);
// Fjern biter som henger løst og er mindre enn maxShare av volumet. Returnerer antall fjernede intervaller.
int dropLoose(Solid& s, double maxShare);
// Fortsett fra steg "from" til "to"
void solidAdvance(const SolidRun& run, const nc::Machine& m, Solid& cur, int from, int to);
// Emnet etter pos steg
Solid solidAt(const SolidRun& run, const nc::Machine& m, int pos);
// Punkt i hovedspindelens koordinater
std::array<double, 3> toMain(const SubXf& xf, int sp, double x, double y, double z);

// Overflate til visning: posisjon (3 float) og normal (3 x int8 + 1)
struct SolidMesh {
  std::vector<float> pos;
  std::vector<int8_t> nrm;  // 4 per hjørne: normal og verktøyfarge (eller avvik)
  std::vector<uint32_t> idx;
  double r = 0, z0 = 0, z1 = 0;
};
void meshSolid(const Solid& s, SolidMesh& out, int maxMerge = 64);
// Forslag til emne og plassering av andre spindel ut fra banen
struct SolidGuess { double d = 0, l = 0, z = 0, subL = 0; bool hasSub = false; };
SolidGuess guessStock(const nc::Machine& m, const std::vector<ToolDef>* defs = nullptr);
