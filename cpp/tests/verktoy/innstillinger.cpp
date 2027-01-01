// Innstillinger, økt, filer og angrehistorikk: det som ikke må bli borte
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <filesystem>
#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "../../src/engine/machines.h"
#include "../../src/engine/util.h"
#include "../../src/ui/files.h"
#include "../../src/ui/settings.h"
#include "../../src/ui/textdoc.h"

#ifndef _WIN32
static int fsyncErr = 0;  // disken melder feil først når den skal skrive, slik nettverksmapper gjør når de er fulle
extern "C" int fsync(int) { if (fsyncErr) { errno = fsyncErr; return -1; } return 0; }
#endif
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
  {  // to vinduer med samme innstillinger: bare det som er endret her, skrives over
    Settings s; s.recent = {"/a"}; s.side = true; s.snippets = json::array({{{"name", "En"}, {"ctl", ""}, {"text", "M1"}}, {{"name", "To"}, {"ctl", ""}, {"text", "M2"}}}); s.toolR["T1"] = 1; s.start["500"] = "1"; s.start["501"] = "1";
    auto w = [](const Settings& x) { return json::parse(dumpSafe(writeSettings(x))); };
    const json b = w(s);
    Settings A = s, B = s, C;
    A.side = false; A.recent.insert(A.recent.begin(), "/fra-a"); A.snippets.push_back({{"name", "Fra A"}, {"ctl", ""}, {"text", "M3"}}); A.toolR["T2"] = 2; A.start["500"] = "7"; A.smax["fl"] = {0, 1111, 0}; A.start.erase("501");
    A.myTools.push_back(toolDefFromText("FRES D10 R1")); A.lim["maz"].x0 = "-5"; A.fs = 20;
    const json da = mergeSettings(b, w(A), b);
    ok("ett vindu: skrives som det er", da == w(A) && mergeSettings(b, w(A), json()) == w(A) && mergeSettings(json(), w(A), json(3)) == w(A));
    readSettings(mergeSettings(b, w(B), da), C);
    ok("urørt vindu lukkes sist", w(C) == w(A), json::diff(w(A), w(C)).dump());
    B.recent.insert(B.recent.begin(), "/fra-b"); B.snippets.erase(0); B.toolR["T3"] = 3; B.dests.push_back({"M", "/m", ""}); B.fs = 11; B.lim["fl"].x0 = "-9"; B.myTools.push_back(toolDefFromText("BOR D8"));
    C = Settings(); C.smax.clear(); readSettings(mergeSettings(b, w(B), da), C);
    ok("endret i begge: hver oppføring for seg", !C.side && C.fs == 11 && C.recent == std::vector<std::string>{"/fra-b", "/fra-a", "/a"} && C.toolR.size() == 3 && C.start["500"] == "7" && !C.start.count("501") && C.smax["fl"][1] == 1111 && C.dests.size() == 1 && C.lim.size() == 2 && C.myTools.size() == 2);
    ok("snutter: lagt til der, slettet her", C.snippets.size() == 2 && C.snippets[0]["name"] == "To" && C.snippets[1]["name"] == "Fra A", C.snippets.dump());
    {  // «Nylig åpnet»: den som ble åpnet sist, står først, også når listen er full av filer fra det andre vinduet
      Settings x, y; std::vector<std::string> fra; for (int i = 0; i < 12; i++) fra.push_back("/a" + std::to_string(i));
      x.recent = fra; y.recent = {"/b"};
      Settings z; readSettings(mergeSettings(w(Settings()), w(y), w(x)), z);
      ok("sist åpnet står først", z.recent.size() == 12 && z.recent[0] == "/b" && z.recent[1] == "/a0");
      const json for_ = w(y), disk = w(z); y.recent = {"/b2", "/b"}; z = Settings(); readSettings(mergeSettings(for_, w(y), disk), z);
      ok("og den nest siste rett etter", z.recent.size() == 12 && z.recent[0] == "/b2" && z.recent[1] == "/b" && z.recent[2] == "/a0");
      y.recent = {"/2", "/1", "/3"}; x.recent = {"/ny", "/1", "/2", "/3"}; Settings g; g.recent = {"/1", "/2", "/3"}; z = Settings();
      readSettings(mergeSettings(w(g), w(y), w(x)), z);
      ok("åpnet på nytt", z.recent == std::vector<std::string>{"/2", "/ny", "/1", "/3"});
    }
    // standardsnuttene står ikke i filen, men skal likevel sammenlignes riktig
    const json std_ = defaultSnippets(), ny = {{"name", "Ny"}, {"ctl", ""}, {"text", "M4"}}, ny2 = {{"name", "Ny 2"}, {"ctl", ""}, {"text", "M5"}};
    Settings S; S.snippets = std_; Settings P = S, Q = S;
    const json sb = w(S);
    P.snippets.erase(0); P.snippets.push_back(ny);
    const json dp = mergeSettings(sb, w(P), sb);
    auto les = [&](const json& j) { Settings x; x.snippets = std_; readSettings(j, x); return x.snippets; };
    ok("urørte standardsnutter sletter ikke snutten fra det andre vinduet", les(mergeSettings(sb, w(Q), dp)) == P.snippets);
    Q.snippets.push_back(ny2);
    json begge = P.snippets; begge.push_back(ny2);
    const json qq = les(mergeSettings(sb, w(Q), dp));
    ok("egne snutter fra begge vinduene", qq.size() == begge.size() && std::all_of(begge.begin(), begge.end(), [&](const json& x) { return std::count(qq.begin(), qq.end(), x) == 1; }), qq.dump());
    ok("like standarden igjen: står ikke i filen", !mergeSettings(dp, sb, dp).contains("snippets"));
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
  {  // bokmerker og stoppunkter følger linjene
    TextDoc d; Pos c;
    auto at = [&](const std::set<int>& m) { std::string s; for (int l : m) s += (l >= 0 && l < (int)d.lines.size() ? d.lines[(size_t)l] : "<utenfor>") + " "; return s; };
    auto sett = [&](const char* t, std::set<int> m, std::set<int> s = {}) { d.setText(t); d.marks = m; d.stops = s; };
    sett("A\nB\nC\nD", {2}, {1, 3});
    d.replace({0, 1}, {0, 1}, "\nNY", {}); ok("ny linje over", at(d.marks) == "C " && at(d.stops) == "B D ", at(d.marks) + "| " + at(d.stops));
    d.undo(c); ok("ny linje angret", at(d.marks) == "C " && at(d.stops) == "B D ", at(d.stops));
    d.replace({0, 0}, {1, 0}, "", {}); ok("linje slettet over", at(d.marks) == "C " && at(d.stops) == "B D ", at(d.stops));
    sett("A\nB\nC", {1}, {1});
    d.replace({1, 0}, {1, 0}, "\n", {}); ok("Enter foran linjen", at(d.marks) == "B " && at(d.stops) == "B ", at(d.marks));
    d.undo(c); ok("Enter foran linjen angret", at(d.marks) == "B ");
    d.replace({1, 1}, {1, 1}, "\n", {}); ok("Enter etter linjen", at(d.marks) == "B ");
    // angret: merket på en linje som ble slettet, skal tilbake på den, ikke bli på naboen
    sett("A\nB\nC\nD", {1}, {1, 3}); d.replace({1, 0}, {2, 0}, "", {}); ok("linjen med merket slettet", at(d.marks) == "C " && at(d.stops) == "C D ", at(d.marks));
    d.undo(c); ok("slettet linje angret", at(d.marks) == "B " && at(d.stops) == "B D ", at(d.marks) + "| " + at(d.stops));
    d.redo(c); ok("sletting gjentatt", at(d.marks) == "C "); d.undo(c); ok("og angret igjen", at(d.marks) == "B ");
    d.redo(c); d.marks.clear(); d.undo(c); ok("merke fjernet etter slettingen kommer ikke tilbake", d.marks.empty() && at(d.stops) == "B D ");
    sett("A\nB\nC\nD", {1, 2, 3}); d.replace({0, 0}, d.endPos(), "", {}); d.undo(c); ok("alt slettet og angret", at(d.marks) == "B C D ", at(d.marks));
    sett("A\nB\nC", {1}); d.replaceAll({"A", "C"}, {}); d.undo(c); ok("linje fjernet av en funksjon, angret", at(d.marks) == "B ", at(d.marks));
    // et sted utenfor teksten og tekst med CR: angre skal likevel gi den samme teksten tilbake
    sett("AB\nC", {}); d.replace({0, 9}, {7, 7}, "X\r\nY", {}); ok("utenfor teksten", d.text() == "ABX\nY"); d.undo(c); ok("utenfor teksten angret", d.text() == "AB\nC", d.text()); d.redo(c); ok("utenfor teksten gjentatt", d.text() == "ABX\nY", d.text());
    sett("G1 X1\nG1 Y2\nM30", {1}); d.replace({1, 3}, {1, 3}, "\n", {}); ok("Enter midt i linjen", at(d.marks) == "G1  ", at(d.marks));
    sett("A\nB\nC\nD", {2}); d.replaceAll({"A", "C", "D"}, {0, 0}); ok("fjernet linje over", at(d.marks) == "C ", at(d.marks));
    d.undo(c); ok("fjernet linje over angret", at(d.marks) == "C " && d.text() == "A\nB\nC\nD");
    d.redo(c); ok("gjenta setter markøren ved endringen", c.line == 1 && d.text() == "A\nC\nD", std::to_string(c.line));
    sett("%\n\nO1\n\nG0 X1\n\nM5\n\nM30\n%", {2, 6, 8}, {4});
    d.replaceAll({"%", "O1", "G0 X1", "M5", "M30", "%"}, {0, 0}); ok("fjern tomme linjer", at(d.marks) == "O1 M5 M30 " && at(d.stops) == "G0 X1 ", at(d.marks));
    d.undo(c); ok("tomme linjer angret", at(d.marks) == "O1 M5 M30 " && at(d.stops) == "G0 X1 ", at(d.marks));
    sett("N1 G0\nN2 G1\nN3 M5", {1}); d.replaceAll({"N10 G0", "N20 G1", "N30 M5"}, {0, 0}); ok("omnummerert", at(d.marks) == "N20 G1 ");
    sett("A\nB", {0}); const long long v = d.ver; d.replaceAll({"A", "B"}, {0, 0}); ok("ingen endring", !d.dirty() && !d.canUndo() && d.ver == v);
    d.replaceAll({}, {0, 0}); ok("alt fjernet", d.text().empty() && at(d.marks) == " ");
    // tilfeldige endringer: teksten og angre skal være riktig, og merker på linjer som bare finnes én gang, skal følge dem
    unsigned r = 5; auto rnd = [&](int k) { r = r * 1664525u + 1013904223u; return (int)((r >> 8) % (unsigned)k); };
    int feil = 0, nr = 0;
    for (int run = 0; run < 300; run++) {
      std::vector<std::string> L; for (int i = 0; i < 30; i++) L.push_back("L" + std::to_string(nr++));
      d.setText(""); d.replaceAll(L, {}); d.marks = d.stops = {rnd(30), rnd(30)}; d.folded.clear();
      std::set<std::string> M; for (int l : d.marks) M.insert(d.lines[(size_t)l]);
      for (int k = 0; k < 6; k++) {
        const std::string before = d.text(); std::vector<std::string> N;
        for (auto& l : d.lines) { const int q = rnd(8); if (q == 0 && !M.count(l)) continue; if (q == 1) N.push_back("L" + std::to_string(nr++)); if (q == 2) N.push_back(""); N.push_back(l); }
        d.replaceAll(N, {});
        std::string want; for (size_t i = 0; i < N.size(); i++) want += (i ? "\n" : "") + N[i];
        feil += d.text() != want;
        if (want != before) { d.undo(c); feil += d.text() != before; d.redo(c); feil += d.text() != want; }
        std::set<std::string> G; for (int l : d.marks) G.insert(d.lines[(size_t)l]);
        feil += G != M || d.stops != d.marks;
      }
    }
    ok("tilfeldige endringer av hele teksten", !feil, std::to_string(feil));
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
    // lenke til en fil som er borte: skriv dit lenken peker, eller meld feil. Lenken skal stå
    fs::create_symlink("b/ny.nc", dir / "l2.nc");
    ok("lenke til en mappe som er borte", !files::writeAtomic((dir / "l2.nc").string(), "G3", &err) && fs::is_symlink(dir / "l2.nc"));
    fs::create_directories(dir / "b");
    ok("lenke til en fil som er borte", files::writeAtomic((dir / "l2.nc").string(), "G3") && fs::is_symlink(dir / "l2.nc") && files::read((dir / "b" / "ny.nc").string(), t) && t == "G3");
    for (int e : {ENOSPC, EDQUOT, EIO}) { fsyncErr = e; err.clear(); ok("full disk ved fsync", !files::writeAtomic(f, "G4", &err) && !err.empty() && files::read(f, t) && t == "G2"); }
    for (int e : {EINVAL, ENOSYS}) { fsyncErr = e; ok("mappe uten fsync", files::writeAtomic(f, e == EINVAL ? "G5" : "G2")); }
    fsyncErr = 0;
    {  // skrivebeskyttet fil, og skrivbar fil i en mappe som ikke kan endres. Prøves som vanlig bruker, for root kommer alltid til
      const fs::path d2 = dir / "c"; fs::create_directories(d2);
      const std::string ro = (d2 / "ro.nc").string(), rw = (d2 / "rw.nc").string();
      files::writeAtomic(ro, "GODKJENT"); files::writeAtomic(rw, "GAMMEL OG LANG"); fs::permissions(ro, fs::perms(0444)); fs::permissions(rw, fs::perms(0666)); fs::permissions(dir, fs::perms(0755));
      auto bruker = [&](int mode, auto f) {  // f i en egen prosess uten rettigheter utover det som gjelder alle
        fs::permissions(d2, fs::perms(mode)); std::fflush(stdout);
        if (const pid_t pid = fork(); !pid) _exit(!getuid() && (setgid(65534) || setuid(65534)) ? 9 : f() ? 0 : 1);
        else { int st = -1; waitpid(pid, &st, 0); return st == 0; }
      };
      ok("skrivebeskyttet fil endres ikke", bruker(0777, [&] { err.clear(); return !files::writeAtomic(ro, "ENDRET", &err) && !err.empty() && files::read(ro, t) && t == "GODKJENT"; }));
      ok("skrivbar fil i en mappe som ikke kan endres", bruker(0555, [&] { return files::writeAtomic(rw, "NY") && files::read(rw, t) && t == "NY"; }));
      fs::permissions(d2, fs::perms(0755));
    }
    { const fs::path old = fs::current_path(); fs::current_path(dir); ok("relativ sti", files::absolute("./a.nc") == (fs::current_path() / "a.nc").string() && files::absolute(f) == f, files::absolute("./a.nc")); fs::current_path(old); }
    {  // låsen: bare én prosess, og den slippes når prosessen slutter
      const std::string l = (dir / "laas").string(); std::fflush(stdout);
      auto barn = [&] { if (const pid_t pid = fork(); !pid) _exit((int)files::lock(l)); else { int st = -1; waitpid(pid, &st, 0); return st >> 8; } };
      ok("lås", files::lock(l) == files::Lock::OURS && barn() == (int)files::Lock::TAKEN);
      files::unlock(); ok("låsen slippes", barn() == (int)files::Lock::OURS && files::lock(l) == files::Lock::OURS);
      files::unlock(); ok("mappe uten lås", files::lock((dir / "finnes-ikke" / "x").string()) == files::Lock::NONE);
    }
    {  // to vinduer skriver innstillingene samtidig: filen er hele tiden hel, og er den enes eller den andres
      const std::string p = (dir / "begge").string(); files::writeAtomic(p, std::string(20000, 'A')); std::fflush(stdout);
      for (int k = 0; k < 2; k++) if (!fork()) { const std::string q((size_t)(20000 + 9000 * k), k ? 'B' : 'A'); int fail = 0; for (int i = 0; i < 400; i++) fail += !files::writeAtomic(p, q); _exit(fail ? 1 : 0); }
      int left = 2, n = 0, broken = 0, st = 0; bool fine = true;
      while (left) {
        if (waitpid(-1, &st, WNOHANG) > 0) { left--; fine = fine && st == 0; }
        n++; if (!files::read(p, t) || t.size() != (t[0] == 'A' ? 20000u : 29000u) || t.find_first_not_of(t[0]) != std::string::npos) broken++;
      }
      ok("to som skriver samtidig", fine && !broken, std::to_string(broken) + " av " + std::to_string(n) + " ødelagt");
    }
#endif
    fs::remove_all(dir);
  }
  std::printf("innstillinger: %d av %d ok\n", n - bad, n);
  return bad ? 1 : 0;
}
