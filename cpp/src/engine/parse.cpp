#include "parse.h"
#include "i18n.h"

#include <algorithm>
#include <cstring>
#include <mutex>
#include <unordered_map>

namespace nc {

const char* const FUNCS[F_N] = {"SIN", "COS", "TAN", "ASIN", "ACOS", "ATAN", "SQRT", "SQR", "ABS", "BIN", "BCD", "ROUND", "RND", "FIX", "FUP", "LN", "EXP", "POW", "ADP", "PRM", "ATN"};
static const char* const CMPS[6] = {"EQ", "NE", "GT", "GE", "LT", "LE"};

// Slutten på kommentaren som starter i i (kommentar i kommentar er lov). Uten balanse gjelder første )
int cmEnd(const std::string& t, int i) {
  int d = 0;
  for (int k = i; k < (int)t.size(); k++) {
    if (t[k] == '(') d++;
    else if (t[k] == ')' && !--d) return k;
  }
  auto p = t.find(')', i);
  return p == std::string::npos ? -1 : (int)p;
}

Strip strip(const std::string& text) {
  Strip r;
  r.code.reserve(text.size());
  int i = 0, n = (int)text.size();
  while (i < n) {
    char c = text[i];
    if (c == '(') {
      int e = cmEnd(text, i);
      if (e < 0) {
        if (!r.bad) { r.bad = true; r.badE = {i, n, tr("Kommentaren mangler avsluttende )")}; }
        r.cm.push_back({i, n, text.substr(i + 1)});
        r.code.append(n - i, ' ');
        break;
      }
      r.cm.push_back({i, e + 1, text.substr(i + 1, e - i - 1)});
      r.code.append(e + 1 - i, ' ');
      i = e + 1;
      continue;
    }
    if (c == ';') {
      if (!trim(std::string_view(text).substr(i + 1)).empty()) r.cm.push_back({i, n, text.substr(i + 1)});
      r.code.append(n - i, ' ');
      break;
    }
    if (c == ')' && !r.bad) { r.bad = true; r.badE = {i, i + 1, tr("Uventet ) uten (")}; }
    r.code += c;
    i++;
  }
  return r;
}

namespace {

struct P {
  std::string s;               // kompakt tekst: uten mellomrom og %, store bokstaver
  std::vector<int> m;          // kolonne i originalen for hvert tegn
  int i = 0;
  Block& b;
  bool ind = false;
  P(const std::string& code, Block& b) : b(b) {
    for (int k = 0; k < (int)code.size(); k++) {
      char c = code[k];
      if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v' || c == '%') continue;
      s += up(c);
      m.push_back(k);
    }
    m.push_back((int)code.size());
  }
  int at(int k) const { return m[std::min<size_t>(k, m.size() - 1)]; }
  int at() const { return at(i); }
  bool eat(const char* t) { if (startsWith(s, t, i)) { i += (int)std::strlen(t); return true; } return false; }
  void need(const char* t) {
    if (!eat(t)) fail(std::string(tr("Forventet «")) + t + tr("»") + (i < (int)s.size() ? std::string(tr(", fant «")) + s[i] + tr("»") : std::string(tr(" før linjeslutt"))));
  }
  // ^(\d+\.?\d*|\.\d+)
  bool num(std::string& out) {
    int k = i;
    if (k < (int)s.size() && isDig(s[k])) {
      while (k < (int)s.size() && isDig(s[k])) k++;
      if (k < (int)s.size() && s[k] == '.') { k++; while (k < (int)s.size() && isDig(s[k])) k++; }
    } else if (k + 1 < (int)s.size() && s[k] == '.' && isDig(s[k + 1])) {
      k++;
      while (k < (int)s.size() && isDig(s[k])) k++;
    } else return false;
    out = s.substr(i, k - i);
    i = k;
    return true;
  }
  int node(Node n) { if (b.nodes.size() > 5000) fail(tr("Uttrykket er for langt")); b.nodes.push_back(n); return (int)b.nodes.size() - 1; }
  int addRef(Ref r) { b.rf.push_back(std::move(r)); return (int)b.rf.size() - 1; }
  static bool nameCh(char c) { return isUp(c) || isDig(c) || c == '_'; }
  int depth = 0;  // uttrykk inni uttrykk. Uten en grense kan en ødelagt fil bruke opp stakken
  struct Deep {
    int& d;
    explicit Deep(int& x) : d(x) { if (d >= 100) fail(tr("For mange klammer inni hverandre")); d++; }
    ~Deep() { d--; }
  };
  // Etter '#'
  int ref(bool write) {
    int s0 = i - 1;
    char c = i < (int)s.size() ? s[i] : 0;
    // <navn>
    if (c == '<') {
      auto e = s.find('>', i + 1);
      if (e != std::string::npos && e > (size_t)i + 1) {
        std::string nm = s.substr(i + 1, e - i - 1);
        i = (int)e + 1;
        b.refs.push_back({VK{true, 0, nm}, at(s0), at(i - 1) + 1, write});
        Ref r; r.kind = 1; r.name = nm; return addRef(r);
      }
    }
    if (c == '[' && i + 1 < (int)s.size() && (isUp(s[i + 1]) || s[i + 1] == '_')) {
      int k = i + 1;
      while (k < (int)s.size() && nameCh(s[k])) k++;
      if (k < (int)s.size() && s[k] == ']') {
        std::string nm = s.substr(i + 1, k - i - 1);
        bool isF = false;
        for (auto f : FUNCS) if (nm == f) isF = true;
        if (!isF) {
          i = k + 1;
          b.refs.push_back({VK{true, 0, nm}, at(s0), at(i - 1) + 1, write});
          Ref r; r.kind = 1; r.name = nm; return addRef(r);
        }
      }
    }
    if (c == '_' && i + 1 < (int)s.size() && (isUp(s[i + 1]) || isDig(s[i + 1]) || s[i + 1] == '_')) {
      int k = i + 1;
      while (k < (int)s.size() && nameCh(s[k])) k++;
      std::string nm = s.substr(i, k - i);
      i = k;
      b.refs.push_back({VK{true, 0, nm}, at(s0), at(i - 1) + 1, write});
      Ref r; r.kind = 1; r.name = nm; return addRef(r);
    }
    if (c == '#') { Deep g(depth); i++; ind = true; int sub = ref(false); Ref r; r.kind = 2; r.sub = sub; return addRef(r); }
    if (c == '[') { ind = true; i++; int e = expr(); need("]"); Ref r; r.kind = 3; r.sub = e; return addRef(r); }
    int k = i;
    while (k < (int)s.size() && k - i < 12 && isDig(s[k])) k++;
    if (k == i) fail(tr("Mangler variabelnummer etter #"));
    long long n = toLL(s.substr(i, k - i));
    i = k;
    b.refs.push_back({VK{false, n, ""}, at(s0), at(i - 1) + 1, write});
    Ref r; r.kind = 0; r.n = n; return addRef(r);
  }
  int prim() { Deep g(depth); return prim0(); }
  int prim0() {
    if (eat("-")) { int a = prim(); Node n{Op::Neg}; n.a = a; return node(n); }
    if (eat("+")) return prim();
    if (eat("[")) { int e = expr(); need("]"); return e; }
    if (eat("#")) { int r = ref(false); Node n{Op::Var}; n.ref = r; return node(n); }
    std::string ns;
    if (num(ns)) { Node n{Op::Const}; n.v = std::strtod(ns.c_str(), nullptr); return node(n); }
    for (int f = 0; f < F_N; f++) {
      std::string k = std::string(FUNCS[f]) + "[";
      if (!startsWith(s, k, i)) continue;
      i += (int)k.size();
      if (f == F_ATN) f = F_ATAN;
      int a = expr(), bb = -1;
      if (eat(",")) bb = expr();
      need("]");
      if (f == F_ATAN && bb < 0 && startsWith(s, "/[", i)) { i += 2; bb = expr(); need("]"); }
      if (f == F_POW && bb < 0) fail(tr("POW trenger to verdier: POW[a,b]"));
      Node n{Op::Func}; n.fn = (uint8_t)f; n.a = a; n.b = bb;
      return node(n);
    }
    int k = i;
    while (k < (int)s.size() && isUp(s[k])) k++;
    if (k - i >= 2) fail(tr("Ukjent funksjon «") + s.substr(i, k - i) + tr("»"));
    if (i < (int)s.size()) fail(std::string(tr("Uventet tegn «")) + s[i] + tr("» i uttrykk"));
    fail(tr("Uttrykket er ikke fullført"));
  }
  int mul() {
    int a = prim();
    for (;;) {
      Op o;
      if (eat("*")) o = Op::Mul; else if (eat("/")) o = Op::Div; else if (eat("AND")) o = Op::And; else if (eat("MOD")) o = Op::Mod; else return a;
      int r = prim(); Node n{o}; n.a = a; n.b = r; a = node(n);
    }
  }
  int add() {
    int a = mul();
    for (;;) {
      Op o;
      if (eat("+")) o = Op::Add; else if (eat("-")) o = Op::Sub; else if (eat("OR")) o = Op::Or; else if (eat("XOR")) o = Op::Xor; else return a;
      int r = mul(); Node n{o}; n.a = a; n.b = r; a = node(n);
    }
  }
  int expr() {
    int a = add();
    for (;;) {
      int c = -1;
      for (int k = 0; k < 6; k++) if (startsWith(s, CMPS[k], i)) { c = k; break; }
      if (c < 0) return a;
      i += 2;
      int r = add();
      Node n{Op(int(Op::EQ) + c)}; n.a = a; n.b = r; a = node(n);
    }
  }
  // Verdi etter adresse. Gir false hvis ingen verdi.
  bool val(Word& w) {
    double sg = 1;
    while (i < (int)s.size() && (s[i] == '-' || s[i] == '+')) { if (s[i] == '-') sg = -sg; i++; }
    if (eat("#")) { int r = ref(false); Node n{Op::Var}; n.ref = r; w.f = node(n); w.sg = sg; w.dec = true; w.dyn = true; return true; }
    if (eat("[")) { int e = expr(); need("]"); w.f = e; w.sg = sg; w.dec = true; w.dyn = true; return true; }
    std::string ns;
    if (!num(ns)) return false;
    w.v = sg * std::strtod(ns.c_str(), nullptr);
    w.dec = ns.find('.') != std::string::npos;
    return true;
  }
};

// Sammenhengende bokstaver i originalteksten fra kolonne c
std::string runAt(const std::string& code, int c) {
  std::string o;
  for (int k = c; k < (int)code.size() && isAlpha(code[k]); k++) o += up(code[k]);
  return o;
}

// Programnavn i < >. <1000> og <O1000> er program nummer 1000
ProgId nameId(const std::string& nm) {
  ProgId p; p.has = true;
  const std::string d = nm.size() > 1 && nm[0] == 'O' ? nm.substr(1) : nm;
  if (std::all_of(d.begin(), d.end(), isDig)) p.n = toLL(d); else { p.str = true; p.s = nm; }
  return p;
}
// Står det et programkall i setningene så langt?
bool isCall(const Stmts& s) {
  for (auto& w : s.words) {
    if (w.comma || !w.hasStatic()) continue;
    if (w.L == 'M' && (w.v == 98 || w.v == 198)) return true;
    if (w.L == 'G' && (g10(w.v) == 650 || g10(w.v) == 660 || g10(w.v) == 661)) return true;
  }
  return false;
}

std::shared_ptr<Block> parse0(const std::string& text) {
  auto bp = std::make_shared<Block>();
  Block& b = *bp;
  Strip st = strip(text);
  b.cm = st.cm;
  if (st.bad) b.errs.push_back(st.badE);
  P p(st.code, b);
  b.empty = p.s.empty();
  int errAt = -1;
  Stmts* cur = &b.st;
  auto note = [&](const NCError& e) {
    int a = errAt >= 0 ? errAt : std::min(p.at(), std::max(0, (int)trimEnd(st.code).size() - 1));
    errAt = -1;
    b.errs.push_back({a, a + 1, e.what()});
    b.bad = true;
  };
  auto run = [&](int i) { return runAt(st.code, p.at(i)); };
  // Én setning
  auto one = [&](int s0) {
    if (p.eat("#")) {
      int r = p.ref(true);
      if (!p.eat("=")) fail(tr("Forventet = etter variabelen"));
      int e = p.expr();
      cur->asg.push_back({r, e});
      p.eat(",");
      return;
    }
    if (p.eat("GOTO")) {
      Word w;
      if (!p.val(w)) fail(tr("GOTO mangler N-nummer"));
      cur->go.has = true; cur->go.f = w.f; cur->go.sg = w.sg; cur->go.v = w.v;
      b.gotoAt[0] = cur->go.s = p.at(s0); b.gotoAt[1] = cur->go.e = p.at(p.i - 1) + 1;
      return;
    }
    for (const char* io : {"DPRNT[", "BPRNT["}) {
      if (!startsWith(p.s, io, p.i)) continue;
      int a = p.at();
      auto z = st.code.rfind(']');
      if (z == std::string::npos || (int)z < a) fail(std::string(io, 5) + tr(" mangler ]"));
      std::string t = text.substr(a + 5, z + 1 - (a + 5));
      // fjern innledende \s*[ og avsluttende ]
      size_t k = 0;
      while (k < t.size() && (t[k] == ' ' || t[k] == '\t')) k++;
      if (k < t.size() && t[k] == '[') t = t.substr(k + 1);
      if (!t.empty() && t.back() == ']') t.pop_back();
      b.hasOut = true; b.out = t;
      std::string rest = st.code.substr(a);
      for (size_t q = 0; q < rest.size(); q++) {
        if (rest[q] != '#') continue;
        size_t e = q + 1;
        while (e < rest.size() && isDig(rest[e])) e++;
        if (e > q + 1) { b.refs.push_back({VK{false, toLL(rest.substr(q + 1, e - q - 1)), ""}, a + (int)q, a + (int)e, false}); q = e - 1; }
      }
      p.i = (int)p.s.size();
      return;
    }
    if (p.eat("POPEN") || p.eat("PCLOS")) { b.io = true; return; }
    // G140 X.. Y.. [TEKST]: teksten som skal graveres
    if (startsWith(p.s, "[", p.i) && std::any_of(cur->words.begin(), cur->words.end(), [](const Word& w) { return w.L == 'G' && w.hasStatic() && g10(w.v) == 1400; })) {
      const auto e = p.s.find(']', p.i);
      if (e == std::string::npos) fail(tr("G140 mangler ] etter teksten"));
      p.i = (int)e + 1;
      return;
    }
    if (startsWith(p.s, "SETVN", p.i)) {
      int k = p.i + 5, d0 = k;
      while (k < (int)p.s.size() && isDig(p.s[k])) k++;
      if (k > d0 && k < (int)p.s.size() && p.s[k] == '[') {
        auto e = p.s.find(']', k);
        if (e != std::string::npos) {
          b.hasSetvn = true;
          b.setvnN = toLL(p.s.substr(d0, k - d0));
          std::string in = p.s.substr(k + 1, e - k - 1);
          size_t a = 0;
          for (;;) { auto c = in.find(',', a); b.setvnNames.push_back(in.substr(a, c == std::string::npos ? std::string::npos : c - a)); if (c == std::string::npos) break; a = c + 1; }
          p.i = (int)e + 1;
          return;
        }
      }
    }
    char c = p.i < (int)p.s.size() ? p.s[p.i] : 0, L = c;
    bool comma = false;
    if (c == ',') { p.i++; comma = true; L = c = p.i < (int)p.s.size() ? p.s[p.i] : 0; }
    if (c == '/') { p.i++; return; }
    if (c == '<' && !cur->call.has && isCall(*cur)) {  // M98 <NAVN> Q_ L_, G65 <NAVN> L_ …
      auto e = p.s.find('>', (size_t)p.i);
      if (e != std::string::npos && e > (size_t)p.i + 1) { cur->call = nameId(p.s.substr((size_t)p.i + 1, e - (size_t)p.i - 1)); cur->callAt[0] = p.at(p.i); p.i = (int)e + 1; cur->callAt[1] = p.at((int)e) + 1; return; }
    }
    if (!isUp(c)) {
      errAt = p.at();
      fail(c == ']' ? tr("Uventet ] uten [") : c == '=' ? tr("Uventet = (bruk #nr=verdi)") : std::string(tr("Uventet tegn «")) + (c ? std::string(1, c) : std::string(",")) + tr("»"));
    }
    p.i++;
    Word w;
    bool ok = p.val(w);
    if (!ok && !comma && std::strchr("GXYZUVWABC", L)) {
      bool nextOk = p.i >= (int)p.s.size() || isUp(p.s[p.i]) || p.s[p.i] == '#';
      // ikke ^[A-Z]*\[ fra s0
      int k = s0;
      while (k < (int)p.s.size() && isUp(p.s[k])) k++;
      bool fn = k < (int)p.s.size() && p.s[k] == '[';
      if (nextOk && run(s0).size() < 4 && !fn) { ok = true; w = Word(); w.v = 0; w.dec = true; }
    }
    if (!ok) {
      std::string wd = run(s0);
      errAt = p.at(s0);
      fail(wd.size() > 1 ? tr("Ukjent ord «") + wd + tr("»") : std::string(tr("Adressen ")) + L + tr(" mangler verdi"));
    }
    w.L = L; w.comma = comma; w.s = p.at(s0); w.e = p.at(p.i - 1) + 1;
    cur->words.push_back(w);
  };
  auto stmt = [&](bool stopElse) {
    while (p.i < (int)p.s.size() && !(stopElse && startsWith(p.s, "ELSE", p.i))) {
      int s0 = p.i;
      try { one(s0); }
      catch (const NCError& e) {
        note(e);
        p.i = std::max(p.i, s0 + 1);
        std::string w = run(s0);
        if (w.size() > 1 && startsWith(b.errs.back().msg, tr("Ukjent ord"))) p.i = std::max(p.i, s0 + (int)w.size());
        while (p.i < (int)p.s.size() && !(isUp(p.s[p.i]) || p.s[p.i] == '#')) p.i++;
      }
    }
  };
  try {
    auto sk = [&] {
      if (p.i < (int)p.s.size() && p.s[p.i] == '/') {
        p.i++;
        if (p.i < (int)p.s.size() && p.s[p.i] >= '1' && p.s[p.i] <= '9') {
          char nx = p.i + 1 < (int)p.s.size() ? p.s[p.i + 1] : 0;
          if (!nx || isUp(nx) || nx == '#' || nx == '/') p.i++;
        }
        b.skip = true;
      }
    };
    sk();
    {  // O-nummer
      int k = p.i;
      if (k < (int)p.s.size() && (p.s[k] == 'O' || p.s[k] == ':') && k + 1 < (int)p.s.size() && isDig(p.s[k + 1])) {
        int e = k + 1;
        while (e < (int)p.s.size() && isDig(p.s[e])) e++;
        b.o.has = true; b.o.n = toLL(p.s.substr(k + 1, e - k - 1));
        p.i = e; b.oAt[0] = p.at(k); b.oAt[1] = p.at(e - 1) + 1;
      } else {
        int q = k;
        if (q < (int)p.s.size() && p.s[q] == 'O') q++;
        if (q < (int)p.s.size() && p.s[q] == '<') {
          auto e = p.s.find('>', q + 1);
          if (e != std::string::npos && e > (size_t)q + 1) {
            b.o = nameId(p.s.substr(q + 1, e - q - 1));
            p.i = (int)e + 1; b.oAt[0] = p.at(k); b.oAt[1] = p.at(p.i - 1) + 1;
          }
        }
      }
    }
    if (p.i < (int)p.s.size() && p.s[p.i] == 'N' && p.i + 1 < (int)p.s.size() && isDig(p.s[p.i + 1])) {
      int e = p.i + 1;
      while (e < (int)p.s.size() && isDig(p.s[e])) e++;
      std::string d = p.s.substr(p.i + 1, e - p.i - 1);
      b.n = d.size() > 17 ? toLL(d.substr(0, 17)) : toLL(d);
      b.nAt[0] = p.at(); b.nAt[1] = p.at(e - 1) + 1;
      p.i = e;
    }
    sk();
    if (p.eat("IF")) {
      p.need("[");
      int c = p.expr();
      p.need("]");
      b.ifE = c;
      if (p.eat("ELSE")) {  // THEN kan utelates på Mazak: samme som THEN med det motsatte vilkåret
        Node z{Op::Const}, n{Op::EQ}; n.a = c; n.b = p.node(z);
        b.ifE = p.node(n); b.then = b.noThen = true;
        if (p.i >= (int)p.s.size()) b.ifb = true; else stmt(false);
      } else if (p.eat("THEN")) {
        b.then = true;
        if (p.i >= (int)p.s.size()) b.ifb = true;
        else {
          stmt(true);
          if (p.eat("ELSE")) {
            b.alt = std::make_unique<Stmts>();
            cur = b.alt.get();
            stmt(false);
            cur = &b.st;
          }
        }
        if (!b.ifb && b.st.asg.empty() && b.st.words.empty() && !b.st.go.has) fail(tr("THEN mangler en setning"));
      } else if (startsWith(p.s, "GOTO", p.i)) stmt(false);
      else fail(tr("IF [..] må følges av GOTO eller THEN"));
    } else if (startsWith(p.s, "ELSE", p.i)) {
      p.i += 4; b.isElse = true;
      if (p.i < (int)p.s.size()) { b.elseIn = true; stmt(false); }
    } else if (startsWith(p.s, "ENDIF", p.i)) {
      p.i += 5; b.endif = true;
    } else if (p.eat("WHILE")) {
      p.need("[");
      b.whileE = p.expr();
      p.need("]");
      p.need("DO");
      std::string n;
      if (!p.num(n)) fail(tr("DO mangler nummer"));
      b.doN = dll(std::strtod(n.c_str(), nullptr));
      if (p.i < (int)p.s.size()) fail(tr("Uventet kode etter DO"));
    } else if (p.eat("DO")) {
      std::string n;
      if (!p.num(n)) fail(tr("DO mangler nummer"));
      b.doN = dll(std::strtod(n.c_str(), nullptr));
      Node t{Op::True};
      b.whileE = p.node(t);
    } else if (startsWith(p.s, "END", p.i) && p.i + 3 < (int)p.s.size() && isDig(p.s[p.i + 3])) {
      p.i += 3;
      std::string n;
      p.num(n);
      b.endN = dll(std::strtod(n.c_str(), nullptr));
    } else stmt(false);
  } catch (const NCError& e) { note(e); }
  b.ind = p.ind;
  for (auto& w : b.st.words) {
    if (w.comma || !w.hasStatic()) continue;
    if (w.L == 'G') b.G.push_back(g10(w.v));
    else if (w.L == 'M') b.M.push_back(w.v);
  }
  return bp;
}

std::unordered_map<std::string, BlockP> g_cache;
std::mutex g_mu;

}  // namespace

BlockP parse(const std::string& text) {
  {
    std::lock_guard<std::mutex> l(g_mu);
    auto it = g_cache.find(text);
    if (it != g_cache.end()) return it->second;
  }
  BlockP b = parse0(text);
  std::lock_guard<std::mutex> l(g_mu);
  if (g_cache.size() > 400000) g_cache.clear();
  g_cache.emplace(text, b);
  return b;
}
void clearParseCache() { std::lock_guard<std::mutex> l(g_mu); g_cache.clear(); }

/* ---------- Evaluering ---------- */
static double bcd2bin(long long v) { double r = 0, p = 1; while (v > 0) { r += (v & 15) * p; p *= 10; v >>= 4; } return r; }
static double bin2bcd(long long v) { long long r = 0; int s = 0; while (v > 0) { r |= (v % 10) << s; s += 4; v /= 10; } return (double)r; }
static bool near(double a, double b) { return std::fabs(a - b) <= 1e-9 * std::max({1.0, std::fabs(a), std::fabs(b)}); }
static double toFixed9(double v) { char buf[64]; std::snprintf(buf, sizeof buf, "%.9f", v); return std::strtod(buf, nullptr); }
static double sgn(double v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }

double Block::eval(int ni, Ctx& x) const {
  const Node& n = nodes[ni];
  switch (n.op) {
    case Op::Const: return n.v;
    case Op::True: return 1;
    case Op::Var: return x.get(evalRef(n.ref, x));
    case Op::Neg: return -N0(eval(n.a, x));
    case Op::Mul: return N0(eval(n.a, x)) * N0(eval(n.b, x));
    case Op::Div: { double a = N0(eval(n.a, x)), b = N0(eval(n.b, x)); if (b == 0) fail(tr("Divisjon med null")); return a / b; }
    case Op::Add: return N0(eval(n.a, x)) + N0(eval(n.b, x));
    case Op::Sub: return N0(eval(n.a, x)) - N0(eval(n.b, x));
    case Op::Mod: { double a = N0(eval(n.a, x)), b = N0(eval(n.b, x)); if (b == 0) fail(tr("MOD med null")); return std::fmod(a, b); }
    case Op::And: return double((int32_t)dll(N0(eval(n.a, x))) & (int32_t)dll(N0(eval(n.b, x))));
    case Op::Or: return double((int32_t)dll(N0(eval(n.a, x))) | (int32_t)dll(N0(eval(n.b, x))));
    case Op::Xor: return double((int32_t)dll(N0(eval(n.a, x))) ^ (int32_t)dll(N0(eval(n.b, x))));
    case Op::EQ: case Op::NE: {
      double l = eval(n.a, x), r = eval(n.b, x);
      bool e = isNil(l) || isNil(r) ? (isNil(l) && isNil(r)) : near(l, r);
      return ((n.op == Op::EQ) == e) ? 1 : 0;
    }
    case Op::GT: { double a = N0(eval(n.a, x)), b = N0(eval(n.b, x)); return (a > b && !near(a, b)) ? 1 : 0; }
    case Op::GE: { double a = N0(eval(n.a, x)), b = N0(eval(n.b, x)); return (a >= b || near(a, b)) ? 1 : 0; }
    case Op::LT: { double a = N0(eval(n.a, x)), b = N0(eval(n.b, x)); return (a < b && !near(a, b)) ? 1 : 0; }
    case Op::LE: { double a = N0(eval(n.a, x)), b = N0(eval(n.b, x)); return (a <= b || near(a, b)) ? 1 : 0; }
    case Op::Func: {
      double v = N0(eval(n.a, x)), r = 0;
      switch (n.fn) {
        case F_SIN: r = std::sin(v * D2R); break;
        case F_COS: r = std::cos(v * D2R); break;
        case F_TAN: if (std::fabs(std::cos(v * D2R)) < 1e-12) fail(tr("TAN er udefinert ved ") + fmt(v) + "°"); r = std::tan(v * D2R); break;
        case F_ASIN: if (std::fabs(v) > 1 + 1e-9) fail(tr("ASIN utenfor −1…1")); r = std::asin(std::max(-1.0, std::min(1.0, v))) * R2D; break;
        case F_ACOS: if (std::fabs(v) > 1 + 1e-9) fail(tr("ACOS utenfor −1…1")); r = std::acos(std::max(-1.0, std::min(1.0, v))) * R2D; break;
        case F_ATAN:
          if (n.b >= 0) { r = std::atan2(v, N0(eval(n.b, x))) * R2D; if (r < 0) r += 360; }
          else r = std::atan(v) * R2D;
          break;
        case F_SQRT: case F_SQR: if (v < -1e-9) fail(tr("SQRT av negativt tall")); r = std::sqrt(std::max(0.0, v)); break;
        case F_ABS: r = std::fabs(v); break;
        case F_ROUND: case F_RND: r = sgn(v) * jsRound(std::fabs(v)); break;
        case F_FIX: r = std::trunc(toFixed9(v)); break;
        case F_FUP: { double w = toFixed9(v); r = sgn(w) * std::ceil(std::fabs(w)); break; }
        case F_LN: if (v <= 0) fail(tr("LN av tall ≤ 0")); r = std::log(v); break;
        case F_EXP: r = std::exp(v); break;
        case F_POW: r = std::pow(v, N0(eval(n.b, x))); break;
        case F_BIN: r = bcd2bin(dll(std::trunc(v))); break;
        case F_BCD: r = bin2bcd(dll(std::trunc(v))); break;
        case F_PRM: x.warn(tr("PRM leser maskinparametere – simulatoren bruker 0")); r = 0; break;
        default: r = v;
      }
      return std::fabs(r) < 1e-14 ? 0 : r;
    }
  }
  return 0;
}
VK Block::evalRef(int ri, Ctx& x) const {
  const Ref& r = rf[ri];
  switch (r.kind) {
    case 0: return VK{false, r.n, ""};
    case 1: return VK{true, 0, r.name};
    case 2: { double v = x.get(evalRef(r.sub, x)); return VK{false, roundLL(N0(v)), ""}; }
    default: { double v = eval(r.sub, x); return VK{false, roundLL(N0(v)), ""}; }
  }
}
double Block::wordVal(const Word& w, Ctx& x) const {
  if (w.f < 0) return w.v;
  double v = eval(w.f, x);
  return isNil(v) ? NIL : w.sg * v;
}
double Block::gotoVal(const Goto& g, Ctx& x) const {
  if (g.f < 0) return g.v;
  double v = eval(g.f, x);
  return isNil(v) ? NIL : g.sg * v;
}

}  // namespace nc
