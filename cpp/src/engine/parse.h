// Parser for NC-linjer med Macro B
#pragma once
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "util.h"

namespace nc {

struct NCError : std::runtime_error { using std::runtime_error::runtime_error; };
[[noreturn]] inline void fail(const std::string& t) { throw NCError(t); }

// Variabelnøkkel: nummer eller navn
struct VK {
  bool str = false;
  long long n = 0;     // nummer
  std::string name;    // navn
  bool operator==(const VK& o) const { return str == o.str && (str ? name == o.name : n == o.n); }
};

struct Ctx;  // evaluering (maskinen)

enum class Op : uint8_t { Const, Var, Neg, Mul, Div, And, Mod, Add, Sub, Or, Xor, EQ, NE, GT, GE, LT, LE, Func, True };
enum Fn : uint8_t { F_SIN, F_COS, F_TAN, F_ASIN, F_ACOS, F_ATAN, F_SQRT, F_SQR, F_ABS, F_BIN, F_BCD, F_ROUND, F_RND, F_FIX, F_FUP, F_LN, F_EXP, F_POW, F_ADP, F_PRM, F_ATN, F_N };  // ATN er en kortform av ATAN
extern const char* const FUNCS[F_N];

struct Node { Op op; uint8_t fn = 0; int a = -1, b = -1; double v = 0; int ref = -1; };
// Referanse til variabel: 0 nummer, 1 navn, 2 indirekte via variabel (##n), 3 indirekte via uttrykk (#[..])
struct Ref { uint8_t kind = 0; long long n = 0; std::string name; int sub = -1; };

struct Comment { int s, e; std::string t; };
struct ErrAt { int s, e; std::string msg; };
struct Word {
  char L = 0; bool comma = false;
  int f = -1;          // uttrykk (dynamisk verdi), -1 hvis fast
  double sg = 1;       // fortegn for dynamisk verdi
  double v = NIL;      // fast verdi
  bool dec = false, dyn = false;
  int s = 0, e = 0;
  bool hasStatic() const { return f < 0; }
};
struct RefUse { VK n; int s, e; bool w; };
struct Asg { int ref, e; };
struct Goto { bool has = false; int f = -1; double sg = 1; double v = NIL; int s = 0, e = 0; };  // som Word-verdi

struct ProgId {
  bool has = false, str = false; long long n = 0; std::string s;
  bool operator==(const ProgId& o) const { return has == o.has && str == o.str && (str ? s == o.s : n == o.n); }
};
struct Stmts { std::vector<Asg> asg; Goto go; std::vector<Word> words; ProgId call; int callAt[2] = {0, 0}; };  // call: navnet i M98 <NAVN> og G65 <NAVN>, og callAt stedet på linjen

struct Block {
  std::vector<Comment> cm;
  Stmts st;                       // vanlige setninger
  std::unique_ptr<Stmts> alt;     // ELSE-del i IF..THEN..ELSE på én linje
  std::vector<RefUse> refs;
  std::vector<ErrAt> errs;
  std::vector<Node> nodes;
  std::vector<Ref> rf;
  std::vector<int> G;             // G-koder ganget med 10 (G43.4 = 434)
  std::vector<double> M;
  bool skip = false, bad = false, empty = false, ind = false;
  long long n = -1; int nAt[2] = {0, 0};
  ProgId o; int oAt[2] = {0, 0};
  int gotoAt[2] = {0, 0};
  bool hasOut = false; std::string out;  // DPRNT/BPRNT-innhold
  bool io = false;
  bool hasSetvn = false; long long setvnN = 0; std::vector<std::string> setvnNames;
  int ifE = -1; bool then = false, ifb = false, noThen = false;  // noThen: IF [..] ELSE, der ifE er det motsatte vilkåret
  bool isElse = false, elseIn = false, endif = false;
  int whileE = -1; long long doN = -1; long long endN = -1;
  bool hasG(int g10) const { for (int g : G) if (g == g10) return true; return false; }
  bool hasM(double m) const { for (double x : M) if (x == m) return true; return false; }
  // G130 (tornadogjenging), G136 og G137 (måling) og G140 (gravering) kaller en makro hos Mazak
  bool mazMacro() const { return hasG(1300) || hasG(1360) || hasG(1370) || hasG(1400); }
  // Makrokall: adressene er argumenter. T er ikke et verktøy, og M er ikke en M-kode
  bool macroArgs() const { return mazMacro() || hasG(650) || hasG(660) || hasG(661); }
  const Word* word(char L) const { for (auto& w : st.words) if (w.L == L && !w.comma) return &w; return nullptr; }
  const ErrAt* err() const { return errs.empty() ? nullptr : &errs[0]; }
  // Evaluering
  double eval(int node, Ctx& x) const;
  VK evalRef(int ref, Ctx& x) const;
  double wordVal(const Word& w, Ctx& x) const;  // NaN hvis tom
  double gotoVal(const Goto& g, Ctx& x) const;
};
using BlockP = std::shared_ptr<const Block>;

// Evalueringskontekst (maskinen implementerer)
struct Ctx {
  virtual double get(const VK& k) = 0;
  virtual void warn(const std::string& msg) {}
  virtual ~Ctx() = default;
};

struct Strip { std::string code; std::vector<Comment> cm; bool bad = false; ErrAt badE; };
int cmEnd(const std::string& t, int i);
Strip strip(const std::string& text);
BlockP parse(const std::string& text);
void clearParseCache();
inline int g10(double g) { return (int)jsRound(g * 10); }

}  // namespace nc
