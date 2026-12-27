// Skjærradius og kompensert bane (G41/G42)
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
  int comp = 0;          // G41/G42: 0 finnes fra innkjøringen, 1 banen er konturen, 2 banen er verktøysenteret (bare slitasje)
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

