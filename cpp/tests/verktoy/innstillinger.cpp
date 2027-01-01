// Innstillinger, økt, filer og angrehistorikk: det som ikke må bli borte
#include <algorithm>
#include <cstdio>
#include <filesystem>

#include "../../src/engine/machines.h"
#include "../../src/engine/util.h"
#include "../../src/ui/files.h"
#include "../../src/ui/settings.h"
#include "../../src/ui/textdoc.h"

static int n = 0, bad = 0;
static void ok(const char* t, bool r, const std::string& w = "") { n++; if (!r) { bad++; std::printf("FEIL %s %s\n", t, w.c_str()); } }

int main() {
  {  // alt som skrives, leses likt tilbake, og to lesinger gir ikke dobbelt opp
    Settings a;
    a.fs = 17; a.hz = 123.5; a.recent = {"/a.nc", "/b.nc"}; a.watches = {"#100", "#500+1"}; a.start["500"] = "1.5"; a.kinds = {"tool", "prog"};
    a.dests.push_back({"Integrex", "/mnt/x", "eia", 1, "lf", "latin1", false});
    LimSet L; L.x0 = "-10"; L.ax[3] = false; L.sys = "m"; a.lim["maz"] = L;
    a.smax["fl"] = {0, 2500, 0}; a.toolR["T1"] = 0.8; a.time["maz"] = nc::timeDefaults("maz"); a.time["fl"] = nc::timeDefaults("fl"); a.time["fl"].rapX = 12345;
    ToolDef t = toolDefFromText("FRES D10 R1"); a.myTools.push_back(t); a.tools["T5|x"] = t; a.snippets = defaultSnippets(); a.winX = -300; a.loadVal = 2;
    const json j = writeSettings(a);
    Settings b; readSettings(j, b); readSettings(j, b);
    ok("lik etter skriving og to lesinger", writeSettings(b) == j, json::diff(j, writeSettings(b)).dump());
    ok("feltene er med", j.size() >= 60 && b.dests.size() == 1 && b.dests[0].enc == "latin1" && !b.dests[0].check && b.lim["maz"].x0 == "-10" && !b.lim["maz"].ax[3] && b.time["fl"].rapX == 12345 && b.myTools.size() == 1, std::to_string(j.size()));
    ok("standardtider lagres ikke", !j["time"].contains("maz") && j["time"].contains("fl"));
  }
  {  // fil fra 2.8.0 med doblede lister
    json j = {{"watches", {"#1", "#2", "#1", "#2"}}, {"recent", {"a", "b", "a"}}, {"dests", {{{"name", "M"}, {"dir", "/m"}}, {{"name", "M"}, {"dir", "/m"}}}}};
    Settings b; readSettings(j, b);
    ok("doble oppføringer ryddes", b.watches.size() == 2 && b.recent.size() == 2 && b.dests.size() == 1);
  }
  {  // feil typer og ville tall
    json j = json::parse(R"({"fs":1e99,"ui":"stor","col":77,"holdMode":-4,"arcTol":0,"histKeep":1e9,"mach":"mazt","kinds":[],"recent":[1,null,"x"],"lim":{"maz":3,"fl":{"ax":[false,2],"x0":5}},
      "smax":{"maz":[1,2],"qt":["a",-5,1e30]},"time":{"maz":{"rapX":0,"accRap":-1,"factor":"x"}},"tools":{"a":[]},"snippets":[{"name":1},{"name":"ok","text":"M1"}],"dests":{"a":1},"toolR":{"T1":-2,"T2":1}})");
    Settings b; readSettings(j, b);
    ok("grenser", b.fs == 32 && b.ui == 1 && b.col == 4 && b.holdMode == 0 && b.arcTol == 0.001 && b.histKeep == 500 && b.mach == "auto" && b.kinds.count("tool"));
    ok("oppslag", b.recent.size() == 1 && !b.lim.count("maz") && !b.lim["fl"].ax[0] && b.lim["fl"].ax[1] && b.smax["maz"][0] == 12000 && b.smax["qt"][1] == 0 && b.smax["qt"][2] == 1e6 && b.toolR.size() == 1 && b.snippets.size() == 1);
    ok("ilgang 0 i tidsmodellen", b.time["maz"].rapX >= 1 && b.time["maz"].accRap > 0 && b.time["maz"].factor == 100);
    for (const char* s : {"[]", "null", "3", "\"x\""}) readSettings(json::parse(s), b);
  }
  {  // kodesnutter
    Settings a; const json std_ = defaultSnippets(); a.snippets = std_;
    ok("standardsnutter lagres ikke", !writeSettings(a).contains("snippets"));
    const json egen = {{"name", "MIN EGEN"}, {"ctl", "maz"}, {"text", "G0 Z100."}};
    a.snippets.erase(1); a.snippets.push_back(egen); a.snippets[0]["text"] = "ENDRET";
    const json endret = a.snippets[0];
    restoreSnippets(a.snippets); restoreSnippets(a.snippets);
    auto har = [&](const json& x) { return std::count(a.snippets.begin(), a.snippets.end(), x); };
    ok("egne og endrede snutter beholdes", har(egen) == 1 && har(endret) == 1 && a.snippets.size() == std_.size() + 2, a.snippets.dump());
    for (auto& x : std_) ok("standardsnuttene kommer tilbake én gang", har(x) == 1, x.dump());
    ok("egne snutter lagres", writeSettings(a)["snippets"].size() == a.snippets.size());
    Settings b; readSettings(json::parse(R"({"snippets":[{"name":"Sikker start","ctl":"ntx","text":"G21 G90 G40 G80 G49\nG18\nG53 X0. Y0.\nG53 Z0."},{"name":"x","ctl":"maz","text":"G21 G90 G40 G80 G49\nG18\nG53 X0. Y0.\nG53 Z0."}]})"), b);
    ok("lagret snutt for NTX får den nye teksten", b.snippets[0]["text"] == nc::machineDef("ntx").snippets[0].second && b.snippets[1]["text"].get<std::string>().find("G90") != std::string::npos, b.snippets.dump());
  }
  {  // emne, kjoks og modell i økten
    Stock s; s.d = 100; s.subL = 51; s.subMir = true; s.chSet = true; s.ch[0].on = true; s.ch[0].setSize(10); s.ch[1].z = -20;
    s.ch[1].setJaw(Chuck::SEG); s.ch[1].r = 12.5; s.ch[1].top = 6; s.ch[1].gap = 4; s.ch[1].sod = 200; s.ch[1].each = true; s.ch[1].jr[2] = 33; s.ch[1].ja[0] = -15;
    json j = json::parse(stockJson(s).dump());
    Stock t = stockFrom(j);
    ok("emne", t.d == 100 && t.subL == 51 && t.subMir && t.chSet && t.ch[0] == s.ch[0] && t.ch[0].z != t.ch[0].z && t.ch[1].z == -20);
    ok("plassering av bakkene", t.ch[1] == s.ch[1] && t.ch[1].jr[2] == 33 && std::isnan(t.ch[1].jr[1]) && t.ch[1].ja[0] == -15 && std::isnan(t.ch[0].r));
    j["ch"][1]["jr"] = {-5, 1e9, "x"}; ok("ville bakkemål brukes ikke", std::isnan(stockFrom(j).ch[1].jr[0]) && std::isnan(stockFrom(j).ch[1].jr[1]));
    j["ch"][0]["od"] = 1e9; j["ch"][0]["n"] = 0;
    ok("ville kjoksmål brukes ikke", stockFrom(j).ch[0].od == Chuck{}.od && stockFrom(j).ch[0].n == 3);
    ModelRef m; m.path = "/x.step"; m.axis = 2; m.c = 90; m.tol = 0.05;
    ModelRef q = modelFrom(modelJson(m)); ok("modell", q.path == m.path && q.axis == 2 && q.c == 90 && q.tol == 0.05);
    json w = {{"path", "\xE6.nc"}}; ok("ugyldig UTF-8 stopper ikke lagringen", !dumpSafe(w).empty());
  }
  {  // angre og «ulagret»
    TextDoc d; d.setText("G1");
    Pos c{0, 2};
    auto type = [&](const char* t) { c = d.replace(c, c, t, c, true); };
    type("X"); type("1"); ok("endret", d.dirty());
    d.markClean(); ok("lagret", !d.dirty());
    type("0"); ok("skriving rett etter lagring er en ny endring", d.dirty());
    d.undo(c); ok("angret tilbake til det lagrede", !d.dirty() && d.lines[0] == "G1X1", d.lines[0]);
    d.undo(c); ok("angret forbi det lagrede", d.dirty() && d.lines[0] == "G1");
    TextDoc e; e.setText("");
    for (int i = 0; i < 5200; i++) e.replace(e.endPos(), e.endPos(), "\n", {});
    ok("lang historikk", e.dirty());
    while (e.canUndo()) e.undo(c);
    ok("eldste tilstand er ikke den lagrede", e.dirty() && e.lines.size() > 1);
    e.markClean(); ok("kan lagres der", !e.dirty());
  }
  {  // tegnsett
    std::string enc; int lost = 0;
    ok("BOM", nc::decodeText("\xEF\xBB\xBFG1", enc) == "G1" && enc == "utf8");
    std::string all; for (int i = 1; i < 256; i++) all += (char)i;
    ok("Windows-1252 blir likt tilbake", nc::utf8ToLatin1(nc::decodeText(all, enc), &lost) == all && enc == "latin1" && !lost);
    ok("tegn som ikke finnes, telles", nc::utf8ToLatin1("Ø→æ😀", &lost) == "\xD8?\xE6?" && lost == 2, std::to_string(lost));
  }
  {  // filer
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "chiphappens-test"; fs::remove_all(dir); fs::create_directories(dir);
    const std::string f = (dir / "a.nc").string(); std::string t, err;
    ok("skriv og les", files::writeAtomic(f, "G1\n", &err) && files::read(f, t) && t == "G1\n", err);
    ok("en mappe er ikke en fil", !files::read(dir.string(), t));
    ok("mappe som ikke finnes", !files::writeAtomic((dir / "x" / "a").string(), "1", &err) && !err.empty());
#ifndef _WIN32
    fs::permissions(f, fs::perms::owner_read | fs::perms::owner_write | fs::perms::owner_exec);
    fs::create_symlink(f, dir / "lenke.nc");
    ok("lenke og rettigheter beholdes", files::writeAtomic((dir / "lenke.nc").string(), "G2") && fs::is_symlink(dir / "lenke.nc") && files::read(f, t) && t == "G2" && (fs::status(f).permissions() & fs::perms::owner_exec) != fs::perms::none);
#endif
    fs::remove_all(dir);
  }
  std::printf("innstillinger: %d av %d ok\n", n - bad, n);
  return bad ? 1 : 0;
}
