// Programindeks: programmer (O-nummer), N-etiketter, løkker
#pragma once
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "machines.h"
#include "parse.h"

namespace nc {

inline bool isMT(const std::string& c) { return machineDef(c).mt; }
std::string normCtl(const std::string& c);

struct Doc {
  int id = 0;
  std::string name;
  std::vector<std::string> lines;
  std::string ctl;   // tom = ut fra lathe
  bool lathe = false;
  std::vector<std::pair<int, bool>> tail;  // bakdokke-koder: M-nr, frem
  long long ver = 0; // øker ved endring
};
inline std::string ctlOf(const Doc& d) { return !d.ctl.empty() ? d.ctl : d.lathe ? "fl" : "maz"; }

struct Prog {
  ProgId o;
  bool hasFo = false; long long fo = 0;  // nummer fra filnavnet når O mangler
  int start = 0, end = 0;
  std::unordered_map<long long, std::vector<int>> labels;
  std::unordered_set<int> par;   // parameterblokker (G10 L50 … G11)
  std::unordered_map<int, int> loops;
  std::string title;
};
struct Prob {
  int doc = 0, line = 0;
  std::string sev;  // feil | advarsel | info
  std::string msg;
  int s = -1, e = -1;
  bool run = false;
};
struct Index {
  const Doc* doc = nullptr;
  int docId = 0;
  std::string docName;
  std::string ctl;
  std::vector<BlockP> bl;
  std::vector<Prog> progs;
  std::vector<Prob> probs;
};
using IndexP = std::shared_ptr<Index>;

IndexP indexLines(const std::vector<std::string>& ls);  // for tekstoperasjoner: bare linjene, uten mellomlager
IndexP index(const Doc& d);  // bufret per (dokument-id, versjon, maskin)
void clearIndexCache();
const Prog* progOf(const Index& ix, int line);
std::string progName(const ProgId& o, const Index& ix);
std::string progName(const Prog& p, const Index& ix);
struct Found { const Index* ix; const Prog* p; };
bool findProg(const std::vector<IndexP>& all, const ProgId& o, const Index* first, Found& out);
ProgId pidNum(long long n);
// Linjen med N-nummeret: den første fra og med linje from, ellers den første i programmet, slik styringen søker. -1 når det mangler
int findLabel(const Prog& p, long long n, int from);

std::string detect(const std::vector<std::string>& lines, const std::string& other);
bool detectLathe(const std::vector<std::string>& lines);
bool isWait(double m, const std::string& c);
struct WaitCode { std::string m; int line; };
std::map<int, std::vector<WaitCode>> waits(const Doc& d);

}  // namespace nc
