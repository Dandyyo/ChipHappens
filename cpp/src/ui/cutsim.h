// Skjærradius, kompensert bane (G41/G42) og materialfjerning for dreiing
#pragma once
#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../engine/analyze.h"
#include "../engine/machine.h"

// Verktøyform i dreiemodellen
enum ToolKind { TK_EXT = 0, TK_INT = 1, TK_GROOVE = 2, TK_DRILL = 3, TK_MILL = 4 };
struct ToolGeo {
  double r = 0;          // skjærradius (dreiing) eller verktøyradius (fres/bor)
  int kind = TK_EXT;
  bool known = false;    // radius funnet i kommentar eller tabell
  std::string src;       // "kommentar", "tabell" eller "standard"
};
// Tolker f.eks. "1.2 RAD. 80-DEG. DIAMOND", "R0.4", "NR0.8", "25. DIA. DRILL", "D10"
ToolGeo toolFromText(const std::string& text);

// Verktøy per verktøyindeks i simuleringen: tekst (kommentar) og navn
struct ToolInfo { std::string name, text; ToolGeo geo; };
std::vector<ToolInfo> toolInfos(const nc::Machine& m, const nc::Analysis* a, const std::map<std::string, double>& over);

// Kompensert bane: senteret av skjærradien for steg med G41/G42
struct CompPath { int step0 = 0, step1 = 0; std::vector<float> p; std::vector<int> st; };  // p: x,y,z per punkt, st: steg per punkt
std::vector<CompPath> compensate(const nc::Machine& m, const std::vector<ToolInfo>& tools);

// Restmateriale for dreiing i (Z, radius). 1 = materiale.
struct Material {
  bool ok = false;
  double z0 = 0, z1 = 0, cell = 0.2, rmax = 0, rin = 0;
  int nz = 0, nr = 0;
  std::vector<uint8_t> g;
  int done = 0;   // antall steg som er tatt med
  void init(double zFront, double len, double dOut, double dIn);
  bool at(double z, double r) const;
  void sweep(double za, double ra, double zb, double rb, double dz0, double dz1, double dr0, double dr1);
  void apply(const nc::Machine& m, int step, const std::vector<ToolInfo>& tools);
  bool rapidHit(const nc::Machine& m, int step) const;
};
// Hele programmet: ilgang gjennom restmateriale (stegindekser) og sjekkpunkter for visning
struct MatRun {
  Material start;
  std::vector<int> hits;                    // ilgang gjennom materialet
  std::vector<std::pair<int, std::shared_ptr<Material>>> ck;  // sjekkpunkter
  std::vector<ToolInfo> tools;
  int skipped = 0;                          // fresesteg som ikke er tatt med
};
std::shared_ptr<MatRun> runMaterial(const nc::Machine& m, const Material& start, const std::vector<ToolInfo>& tools);
Material materialAt(const MatRun& run, const nc::Machine& m, int pos);
