// textops: søk, erstatt og «Kommenter» på enkeltlinjer
#include "ui/textops.h"
#include <cstdio>
#include <vector>
static int feil = 0, antall = 0;
static void er(const std::string& hva, const std::string& fikk, const std::string& skal) { antall++; if (fikk != skal) { feil++; std::printf("FEIL %s: «%s», skal være «%s»\n", hva.c_str(), fikk.c_str(), skal.c_str()); } }
static std::string treff(const std::string& q, const std::string& s, bool cs = false, bool re = false) {
  Finder f; std::string o;
  if (!f.set(q, cs, re)) return "ugyldig";
  f.each(s, [&](int c, int n) { o += (o.empty() ? "" : " ") + std::to_string(c) + "+" + std::to_string(n); });
  return o;
}
static std::string bytt(const std::string& q, std::string s, const std::string& r, bool re, int col = -1) { Finder f; f.set(q, false, re); const int n = f.replace(s, r, col); return std::to_string(n) + " " + s; }

int main() {
  // store og små, også Æ, Ø og Å. Kolonnene er i byte, og Ø er to
  er("små finner store", treff("kjør", "(KJØR MED KJØLING)"), "1+5");
  er("store finner små", treff("ÆØÅ", "æøå ÆØÅ"), "0+6 7+6");
  er("é og É", treff("é", "É é"), "0+2 3+2");
  er("gange og dele er ikke bokstaver", treff("×", "÷ ×"), "3+2");
  er("skiller når det skal", treff("ø", "Ø ø", true), "3+2");
  er("tegn med betydning i uttrykk", treff("[#1+.5]*", "X[#1+.5]*2"), "1+8");
  er("treff etter hverandre", treff("00", "G00000"), "1+2 3+2");
  er("tomt søk", treff("", "G0"), "ugyldig");
  er("ugyldig uttrykk", treff("X(", "X(", false, true), "ugyldig");
  er("uttrykk", treff("x-?\\d+", "G1 X-10. x5", false, true), "3+4 9+2");
  er("tomt treff hoppes over", treff("Q*", "G0 QQ", false, true), "3+2");
  er("også i «Erstatt»", bytt("\\d*", "G1 X20", "#1", true), "2 G#1 X#1");
  // «Erstatt» må se det som står rundt treffet
  er("etterfulgt av", bytt("X[0-9]+(?=\\. Y)", "G1 X10. Y5. X20. Z1.", "U99", true), "1 G1 U99. Y5. X20. Z1.");
  er("grupper", bytt("X(\\d+)", "X10 X20", "U$1$1", true), "2 U1010 U2020");
  er("tekst tas bokstavelig", bytt("X1", "X1 x1", "$1", false), "2 $1 $1");
  er("bare ett treff", bytt("X(?=\\d)", "X1 X2 X3", "U", true, 3), "1 X1 U2 X3");
  er("ikke et treff der", bytt("X", "X1 X2", "U", false, 1), "0 X1 X2");
  {  // svært lange linjer: uttrykk hoppes over, vanlig søk gjør jobben
    Finder f; int n = 0;
    std::string s(200000, 'X');
    f.set(".*", false, true); f.each(s, [&](int, int) { n++; });
    antall++; if (n || !f.skips(s)) { feil++; std::printf("FEIL lang linje ble søkt i med uttrykk\n"); }
    f.set("xx", false, false); f.each(s, [&](int, int) { n++; });
    antall++; if (n != 100000 || f.skips(s)) { feil++; std::printf("FEIL lang linje: %d treff, skal være 100000\n", n); }
  }
  // Kommenter av og på skal gi den samme linjen igjen
  er("parenteser", commentOn("G1 X1. (FRES)"), "(G1 X1. <FRES>)");
  er("navngitt variabel", commentOn("#<_dyp>=5. (DYBDE)"), "(#<_dyp>=5. <DYBDE>)");
  for (const char* t : {"G1 X10. F100.", "G1 X1. (FRES)", "#<_dyp>=5.", "#<_dyp>=5. (DYBDE)", "G1 Z-#<_dyp> (BRUK #<_dyp>)", "(A) G1 (B)", "G0 X1. (MINDRE < 5)", "G0 (FRA <A> TIL <B>)", "(<A>) G1 X1.", "IF[#1GT5] GOTO 10 (A >> B)", "  G1 X1. (ÆØÅ) ", "#1=#<a>+#<b> ((X", "G1 (A (B)) Y1.", "(<", "A & B (C)"}) {
    std::string s = commentOn(t);
    antall++; if (s.find_first_of("()", 1) != s.size() - 1) { feil++; std::printf("FEIL parentes inne i kommentaren: %s\n", s.c_str()); }
    er("av og på", commentOff(s) ? s : "ikke en kommentar", t);
  }
  // kommentarer fra eldre versjoner, og linjer som var kommentarer fra før
  for (auto& [a, b] : std::vector<std::pair<std::string, std::string>>{{"(G1 X1. <FRES>)", "G1 X1. (FRES)"}, {"(#<_dyp>=5.)", "#<_dyp>=5."}, {"(FRES D10)  ", "FRES D10"}, {"(<A> G1 <B>)", "(A) G1 (B)"}}) { std::string s = a; er("av", commentOff(s) ? s : "ikke en kommentar", b); }
  for (const char* t : {"(A) (B)", "G1 (B)", "", "(", "(A"}) { std::string s = t; er("ikke én kommentar", commentOff(s) ? "ble endret" : s, t); }
  std::printf("%d kontroller, %d feil\n", antall, feil);
  return feil != 0;
}
