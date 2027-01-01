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
Analysis analyze(const Doc& doc, const std::vector<const Doc*>& docs);

// Differanse: blokker [a0,a1,b0,b1] som er ulike
using DiffBlock = std::array<int, 4>;
std::vector<DiffBlock> diff(const std::vector<std::string>& a, const std::vector<std::string>& b);
struct NormOpt { bool cm = false, n = false, ws = false, up = false; };
std::string normLine(const std::string& t, const NormOpt& o);

// Tekstoperasjoner
std::string onCode(const std::string& t, const std::function<std::string(const std::string&)>& f);
namespace ops {
std::vector<std::string> unnumber(const std::vector<std::string>& ls);
bool usesN(const std::vector<std::string>& ls);  // finnes det hopp eller kall til N-numre?
struct Renum { std::vector<std::string> lines; int hop = 0; std::vector<int> unsure; };  // unsure: linjer der henvisningen ikke har ett svar
Renum renumber(const std::vector<std::string>& ls, long long start, long long step, const std::string& mode);
std::vector<std::string> spaces(const std::vector<std::string>& ls);
std::vector<std::string> nospaces(const std::vector<std::string>& ls);
std::vector<std::string> upperAll(const std::vector<std::string>& ls);
std::vector<std::string> nocomments(const std::vector<std::string>& ls);
std::vector<std::string> noblank(const std::vector<std::string>& ls);
struct Values { std::vector<std::string> lines; int n = 0, skip = 0; };
Values values(const std::vector<std::string>& ls, char L, char op, double val, bool calc, int from, int to);
}  // namespace ops

std::string subText(const Item& i);     // Item::sub slik den vises. Selve sub er på norsk på alle språk, for den er nøkkel til verktøyene
std::string varInfo(const VK& n, const std::string& ctl = "");  // beskrivelse av variabel. Rekkefølgen på aksene følger maskinen

}  // namespace nc
