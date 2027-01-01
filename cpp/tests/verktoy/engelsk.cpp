// Språk: et eksempel eller et verktøy skal gi det samme på norsk og engelsk. sprak.py ser på selve tekstene
#include <cstdio>

#include "../../gen/embedded.h"
#include "../../src/engine/analyze.h"
#include "../../src/engine/i18n.h"
#include "../../src/engine/machine.h"
#include "../../src/ui/lang.h"
#include "../../src/ui/settings.h"
#include "../../src/ui/tools.h"

using namespace nc;
static int n = 0, bad = 0;
static void ok(const std::string& t, bool r, const std::string& w = "") { n++; if (!r) { bad++; std::printf("FEIL %s %s\n", t.c_str(), w.c_str()); } }

int main() {
  auto data = nlohmann::json::parse(std::string((const char*)data_json));
  lang::init(data);
  lang::english((const char*)en_json);
  auto def = [](ToolDef d) { d.name.clear(); return toolToJson(d).dump(); };
  int ver = 1;
  auto run = [&](const std::string& txt, const std::string& c) {
    Doc d; d.id = 1; d.ver = ver++; d.ctl = c; d.lathe = true; d.lines = splitLines(txt);
    Opt o; o.tm = timeDefaults(c);
    Machine m({&d}, 1, o); m.run(); m.finish();
    Analysis a = analyze(d, {&d});
    std::string t = std::to_string(m.steps.size()) + " steg, " + std::to_string(m.time) + " min\n";
    for (auto& x : toolDefs(m, &a, {}, {})) t += def(x) + "\n";
    return t;
  };
  for (auto& s : data["samples"]) {
    std::string no = s["text"], c = detect(splitLines(no), "auto");
    i18n::en = false; std::string a = run(no, c);
    i18n::en = true; std::string eng = i18n::comments(no), b = run(eng, c);
    ok("eksempel " + c + " er oversatt", eng != no);
    ok("eksempel " + c + " gir samme tid og verktøy", a == b, "\n" + a + b);
  }
  // Katalogen: samme verktøy på samme plass, og navnet leses som samme slag på begge språk
  i18n::en = false; auto no = toolCatalog(); std::vector<int> kn; for (auto& x : no) kn.push_back(toolDefFromText(x.name).kind);
  i18n::en = true; auto& en = toolCatalog();
  ok("katalogen er like lang", no.size() == en.size() && no.size() > 50);
  for (size_t i = 0; i < std::min(no.size(), en.size()); i++) {
    ok("katalog " + no[i].name, def(no[i].def) == def(en[i].def));
    int ke = toolDefFromText(en[i].name).kind;
    if (kn[i] != ToolDef::UNKNOWN) ok("navnet «" + en[i].name + "» leses som «" + no[i].name + "»", ke == kn[i], std::to_string(ke) + " mot " + std::to_string(kn[i]));
  }
  // Nøkkelen lagrede verktøymål ligger under, må ikke følge språket
  Doc d; d.id = 9; d.ver = ver++; d.ctl = "maz"; d.lathe = true; d.lines = splitLines("T0101 (CNMG 120408)\nG0 X10\nT0202 (DRILL D8)\nM3 S100\nM30");
  auto subs = [&] { std::string t; d.ver = ver++; for (auto& x : analyze(d, {&d}).items) t += x.sub + "|"; return t; };
  i18n::en = false; const std::string s1 = subs(); i18n::en = true;
  ok("nøkkelen til verktøymål er lik på begge språk", s1 == subs() && s1.size() > 10, s1);
  // Språkbytte i innstillingene
  Settings s; i18n::en = false; s.snippets = defaultSnippets();
  size_t k = s.snippets.size();
  std::string tail = s.tail;
  setLanguage(s, "en"); ok("engelsk er valgt", i18n::en && s.lang == "en" && s.snippets.size() == k && s.tail != tail, s.tail);
  s.snippets.push_back({{"name", "min egen"}, {"ctl", "maz"}, {"text", "(MIN)"}});
  auto egne = s.snippets; setLanguage(s, "nb"); ok("egne snutter beholdes", s.snippets == egne && !i18n::en && s.tail == tail);
  {  // én snutt er slettet, så listen følger ikke språket. «Gjenopprett standard» skal ikke legge de engelske ved siden av de norske
    const json egen = {{"name", "min egen"}, {"ctl", "maz"}, {"text", "(MIN)"}};
    json L = defaultSnippets(); L.erase(2); L.push_back(egen);
    for (bool en : {true, false, true}) {
      i18n::en = en; restoreSnippets(L);
      json std_ = defaultSnippets(); size_t har = 0;
      for (auto& x : std_) har += std::count(L.begin(), L.end(), x) == 1;
      ok(std::string("gjenopprett på ") + (en ? "engelsk" : "norsk"), L.size() == std_.size() + 1 && har == std_.size() && std::count(L.begin(), L.end(), egen) == 1, L.dump());
    }
    i18n::en = false;
  }
  Settings q; readSettings(writeSettings(s), q); ok("språket lagres", q.lang == "nb"); s.lang = "en"; readSettings(writeSettings(s), q); ok("språket lagres (en)", q.lang == "en");
  auto j = writeSettings(s); j["lang"] = "xx"; readSettings(j, q); ok("ukjent språk brukes ikke", q.lang == "nb" || q.lang == "en", q.lang);
  std::printf("engelsk: %d av %d ok\n", n - bad, n);
  return bad ? 1 : 0;
}
