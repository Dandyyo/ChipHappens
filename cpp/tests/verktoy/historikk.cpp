// Historikken: filen slik den var før lagring, må aldri ryddes bort med en gang, og rekkefølgen må være riktig
#include <cstdio>
#include <filesystem>

#include "../../src/ui/history.h"

namespace fs = std::filesystem;
static int n = 0, bad = 0;
static void ok(const std::string& t, bool r, const std::string& w = "") { n++; if (!r) { bad++; std::printf("FEIL %s: %s\n", t.c_str(), w.c_str()); } }

int main(int argc, char** argv) {
  const std::string dir = std::string(argc > 1 ? argv[1] : ".") + "/historikk-æø å";
  std::error_code ec; fs::remove_all(fs::u8path(dir), ec);
  auto innhold = [&] { std::string r; for (auto& p : hist::versions(dir)) { std::string t; files::read(p.u8string(), t); r += t + " "; } return r; };
  std::tm tm{}; tm.tm_year = 127; tm.tm_mday = 5; tm.tm_hour = 12; tm.tm_isdst = -1;
  const std::time_t t0 = std::mktime(&tm);
  for (int i = 0; i < 5; i++) hist::save(dir, "v" + std::to_string(i), false, 5, t0 + i);
  ok("fem versjoner", innhold() == "v0 v1 v2 v3 v4 ", innhold());
  hist::save(dir, "v4", true, 5, t0 + 60); ok("lik den siste: ingen ny", innhold() == "v0 v1 v2 v3 v4 ", innhold());
  // filen ble byttet ut utenfor programmet, og så lagret: begge må være med når historikken er full
  hist::save(dir, "utenfra", true, 5, t0 + 60); hist::save(dir, "v5", false, 5, t0 + 60);
  ok("filen før lagring er tatt vare på", innhold() == "v2 v3 v4 utenfra v5 ", innhold());
  // flere lagringer i samme sekund
  hist::save(dir, "v6", false, 5, t0 + 60); hist::save(dir, "v7", false, 5, t0 + 60);
  ok("samme sekund", innhold() == "v4 utenfra v5 v6 v7 ", innhold());
  hist::save(dir, "v7", false, 5, t0 + 61); ok("lik den siste, også i samme sekund", innhold() == "v4 utenfra v5 v6 v7 ", innhold());
  // klokken er stilt tilbake: den nye ryddes ikke bort
  hist::save(dir, "gammel klokke", false, 5, t0 - 86400);
  ok("klokken stilt tilbake", innhold() == "gammel klokke utenfra v5 v6 v7 ", innhold());

  // kan ikke versjonen skrives, sies det fra (her er mappen en fil, som root heller ikke kommer forbi)
  std::string err; const std::string fil = std::string(argc > 1 ? argv[1] : ".") + "/historikk-fil";
  files::writeAtomic(fil, "x");
  ok("kan ikke skrives", !hist::save(fil + "/p", "v1", false, 5, t0, &err) && !err.empty(), err);
  ok("det går bra", hist::save(dir, "gammel klokke", false, 5, t0 - 86400, &(err = "")) && err.empty(), err); fs::remove(fs::u8path(fil), ec);

  hist::Job j;
  hist::read(j, dir, {"v6", "G1"});
  ok("lest", j.done && j.listed && j.rows.size() == 5);
  if (j.rows.size() == 5) {
    ok("nyeste først, med tidspunkt", j.rows[0].when == "05.01.2027 12:01:00" && j.rows[4].when == "04.01.2027 12:00:00", j.rows[0].when + " " + j.rows[4].when);
    ok("filen før lagring er merket", j.rows[3].before && !j.rows[2].before && !j.rows[0].before);
    ok("linjer og forskjeller", j.rows[0].lines == 1 && j.rows[0].ch == 2 && j.rows[1].ch == 1, std::to_string(j.rows[0].ch) + " " + std::to_string(j.rows[1].ch));
  }
  hist::Job s; s.stop = true; hist::read(s, dir, {"v6"});
  ok("stoppet: bare listen", s.listed && s.rows.size() == 5 && s.rows[0].lines == -1);
  hist::Job m; hist::read(m, dir + "/finnes ikke", {}); ok("mappen mangler", m.done && m.listed && m.rows.empty());
  fs::remove_all(fs::u8path(dir), ec);
  std::printf("historikk: %d av %d ok\n", n - bad, n);
  return bad ? 1 : 0;
}
