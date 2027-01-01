// Analyse: navigasjonsliste, kontroll og variabelbruk. Differanse og tekstoperasjoner.
#pragma once
#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "index.h"

namespace nc {

struct Item {
  std::string k;     // tool op prog call wcs stop wait tail n jump cm
  int line = 0;
  std::string title, sub;
  double S = NIL, F = NIL; double tn = NIL;
};
struct VarUse { int line; bool w; };
struct VarInfo {
  std::string key; VK n;
  std::vector<VarUse> uses;
  std::string prog;   // tom hvis ikke lokal
  std::string note;
};
struct Analysis {
  IndexP ix;
  std::vector<Item> items;
  std::vector<Prob> probs;
  std::map<std::string, VarInfo> vars;
  std::vector<std::string> varOrder;
};
// legacy: bare kontrollene som også finnes i JavaScript-versjonen
Analysis analyze(const Doc& doc, const std::vector<const Doc*>& docs, bool legacy = false);

// Differanse: blokker [a0,a1,b0,b1] som er ulike
using DiffBlock = std::array<int, 4>;
std::vector<DiffBlock> diff(const std::vector<std::string>& a, const std::vector<std::string>& b);
struct NormOpt { bool cm = false, n = false, ws = false, up = false; };
std::string normLine(const std::string& t, const NormOpt& o);
std::vector<std::string> normLines(const std::vector<std::string>& ls, const NormOpt& o);  // hele filen: N mellom G10 L50 og G11 beholdes

// Tekstoperasjoner
std::string onCode(const std::string& t, const std::function<std::string(const std::string&)>& f);
namespace ops {
std::vector<std::string> unnumber(const std::vector<std::string>& ls);
bool usesN(const std::vector<std::string>& ls);  // finnes det hopp eller kall til N-numre?
// Henvisninger til N-numre i en blokk, også etter ELSE
struct NRef {
  char L; long long v;     // L = 'G' for GOTO
  int who;                 // 0 samme program, 1 programmet som kaller (M99 P), 2 programmet o som kalles (M98 P H)
  int s, e;                // stedet på linjen
  ProgId o;
  bool con = false;        // P og Q til konturen i G70–G73
};
std::vector<NRef> nRefs(const Block& b, bool* dyn = nullptr);  // dyn: blokken har også henvisninger som regnes ut (GOTO#1, M98 H#2)
// Dit henvisningen i kolonnen col peker (F12): linjen i all[ix]. Mangler den, er line -1 og miss meldingen. all[0] er filen med linjen
struct Def { bool has = false; int ix = -1, line = -1; std::string miss; };
Def findDef(const std::vector<IndexP>& all, int line, int col);
std::set<int> jumpTargets(const Index& ix);      // linjene som kan nås fra andre steder enn linjen over
// unsure: linjer der henvisningen ikke har ett svar. last: det høyeste nummeret. dyn: beregnede hopp, som GOTO #1
struct Renum { std::vector<std::string> lines; int hop = 0; std::vector<int> unsure; long long last = 0; bool dyn = false; };
Renum renumber(const std::vector<std::string>& ls, long long start, long long step, const std::string& mode);
std::vector<std::string> spaces(const std::vector<std::string>& ls);
std::vector<std::string> nospaces(const std::vector<std::string>& ls);
std::vector<std::string> upperAll(const std::vector<std::string>& ls);
std::vector<std::string> nocomments(const std::vector<std::string>& ls);
std::vector<std::string> noblank(const std::vector<std::string>& ls);
struct Values { std::vector<std::string> lines; int n = 0, skip = 0, tap = -1; };  // tap: linje med gjengetapping der stigningen ble endret
// ctl: maskinen. Tom når den ikke er kjent
Values values(const std::vector<std::string>& ls, char L, char op, double val, bool calc, int from, int to, const std::string& ctl = "");
}  // namespace ops

std::string subText(const Item& i);     // Item::sub slik den vises. Selve sub er på norsk på alle språk, for den er nøkkel til verktøyene
std::string varInfo(const VK& n, const std::string& ctl = "");  // beskrivelse av variabel. Rekkefølgen på aksene følger maskinen

}  // namespace nc
