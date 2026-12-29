// Maskintabellen: alt en ny oppføring må ha på plass. Går gjennom machines(), så nye maskiner prøves uten endring her
#include <cstdio>
#include <memory>
#include <set>

#include "../../gen/embedded.h"
#include "../../src/engine/analyze.h"
#include "../../src/engine/i18n.h"
#include "../../src/engine/machine.h"
#include "../../src/ui/lang.h"

using namespace nc;
static int n = 0, bad = 0;
static void ok(const std::string& t, bool r, const std::string& w = "") { n++; if (!r) { bad++; std::printf("FEIL %s %s\n", t.c_str(), w.c_str()); } }

// maskiner [en]: samme kontroll med engelsk valgt, så oversatte eksempler og snutter også kjøres
int main(int argc, char**) {
  auto data = nlohmann::json::parse(std::string((const char*)data_json));
  lang::init(data);
  if (argc > 1) { lang::english((const char*)en_json); i18n::en = true; }
  std::set<std::string> ids, names;
  int ver = 1;
  for (auto& m : machines()) {
    const std::string& c = m.id;
    ok(c + ": navn og id er unike", !c.empty() && ids.insert(c).second && names.insert(m.name).second && c != "mill" && c != "lathe" && c != "mazt");
    ok(c + ": normCtl beholder id-en", normCtl(c) == c, normCtl(c));
    ok(c + ": sier hva som er anslått", !m.note.empty());
    TimeCfg t = m.time; t.fix(); bool same = true; for (auto& f : TIME_FIELDS) same = same && t.*f.p == m.time.*f.p;
    ok(c + ": tidene er innenfor grensene", same);
    for (auto& s : m.spin) ok(c + ": spindelkode ender på 3 eller 4", (s.first % 100 == 3 || s.first % 100 == 4) && s.second >= -1 && s.second <= 2);
    bool hode = false; for (auto& g : data["ref"]) hode = hode || g["t"].get<std::string>().find(m.ref) != std::string::npos;
    ok(c + ": har egne koder i oppslaget", !m.ref.empty() && hode, m.ref);
    for (auto g : {"G0", "G1", "G54", "G40", "M30"}) ok(c + ": oppslag " + g, lang::code(g, c).has_value());
    bool eks = false;
    for (auto& s : data["samples"]) eks = eks || detect(splitLines(i18n::comments(s["text"].get<std::string>())), "auto") == c;
    ok(c + ": har et eksempel som kjennes igjen", eks);
    ok(c + ": har kodesnutter", !m.snippets.empty());
    auto run = [&](const std::string& txt) {
      Doc d; d.id = 1; d.ver = ver++; d.ctl = c; d.lathe = true; d.lines = splitLines(txt);
      Opt o; o.tm = m.time;
      Machine k({&d}, 1, o); k.run(); k.finish();
      std::string e;
      for (auto& p : k.probs) if (p.sev == "feil") e += p.msg + "; ";
      for (auto& p : analyze(d, {&d}).probs) if (p.sev == "feil") e += p.msg + "; ";
      return std::pair<std::string, double>(e, k.time);
    };
    for (auto& [nm, s] : m.snippets) { auto r = run("%\nO1\n" + i18n::comments(s) + (s.find("M30") == std::string::npos ? "\nM30" : "") + "\n%"); ok(c + ": snutten «" + nm + "»", r.first.empty(), r.first); }
    auto r = run("%\nO1\nG21 G90\nG0 X100. Z5.\nG1 Z-50. F0.2\nG0 X200. Z100.\nM30\n%");
    ok(c + ": enkelt program gir en rimelig tid", r.first.empty() && std::isfinite(r.second) && r.second > 0, r.first);
  }
  ok("ukjent maskin blir Fanuc dreiebenk", machineDef("finnes-ikke").id == "fl" && !knownMachine("finnes-ikke") && normCtl("lathe") == "fl");
  std::printf("maskiner: %d av %d ok, %zu maskiner\n", n - bad, n, machines().size());
  return bad ? 1 : 0;
}
