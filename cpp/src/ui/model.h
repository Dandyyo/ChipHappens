// CAD-modell (STL eller STEP) som fasit: plassering, avstand og avvik mot det simulerte emnet
#pragma once
#include <array>
#include <string>
#include <vector>

#include "solid.h"
#include "step.h"

struct ModelRef {        // plassering av modellen i forhold til hovedspindelens nullpunkt
  std::string path;
  int axis = 4;          // hvilken modellakse som peker ut fra hovedspindelen: 0 +X 1 -X 2 +Y 3 -Y 4 +Z 5 -Z
  double c = 0;          // dreining om Z (grader)
  double x = 0, y = 0, z = 0;  // forskyvning etter dreining (mm)
  bool inch = false;     // STL i tommer (en STEP-fil oppgir enheten selv)
  double tol = 0.1;      // toleranse for fargene
};

struct StlModel {
  using V = std::array<float, 3>;
  std::vector<V> p;      // tre hjørner per trekant
  V lo{}, hi{};
  bool step = false; StepInfo info;  // lest fra STEP: målene er alltid i mm
  // leser STEP, binær STL eller tekst-STL; false med melding i err når filen ikke kan brukes
  bool load(const std::string& data, std::string& err);
  StlModel placed(const ModelRef& r) const;  // flyttet til hovedspindelens koordinater, med søketre
  void build();
  // avstand med fortegn til overflaten (+ utenfor, - inne i modellen); ±maxd hvis den er lengre unna
  // at: forrige spørsmål. Ligger punktene tett, slipper søket å lete lenger unna enn nødvendig
  struct Near { V p{}; double d = 0; int tri = -1; bool ok = false; };
  float dist(const V& q, float maxd, Near* at = nullptr) const;
 private:
  struct Node { V lo, hi; int a, b; int l; };  // l < 0: blad med trekantene [a, b)
  std::vector<Node> nodes;
  struct Box { V lo, hi, c; int i; };          // utstrekning, midtpunkt og nummer for én trekant
  int split(std::vector<Box>& id, int a, int b, int depth);
  std::vector<V> t;      // trekanter i trerekkefølge
};

struct DevStats {
  bool ok = false;
  double area = 0, in = 0, more = 0, less = 0;  // mm2: totalt, innenfor, for mye igjen, tatt for mye
  double maxMore = 0, maxLess = 0;              // verdien som overskrides på minst 1 mm2
  std::array<float, 3> pLess{}, pMore{};        // hvor
  int tagLess = 0;                              // verktøyfargen som skar der det er tatt for mye
  int stepLess = -1;  // steget som skar der. Ikke linjen: den flytter seg når emnet beholdes etter en endring over den
};
// Legg avviket i den fjerde normalkomponenten: ±127 = 5 x toleransen
void deviation(SolidMesh& m, const StlModel& s, double tol, DevStats& st, const std::atomic<bool>* quit = nullptr);
// Steget som skar bort punktet p (hovedspindelens koordinater), -1 hvis det ikke er skåret
// now: emnet ved pos når det finnes fra før
int stepThatCut(const SolidRun& run, const nc::Machine& m, const std::array<float, 3>& p, int pos, const Solid* now = nullptr);
// Finn plasseringen som passer best med emnet. score: andel av modellflaten som treffer (0–1)
ModelRef fitModel(const StlModel& s, const Solid& e, ModelRef r, double& score, std::atomic<float>* prog = nullptr);
std::string stlFromMesh(const SolidMesh& m);
