// Hva verktøykommentarene leses som. Tabellen er gått gjennom linje for linje: endres en linje, skal det være med vilje.
// «foran || foran >> kommentar»: linjene foran verktøyskiftet og kommentaren på selve linjen. verktoytekst VIS skriver tabellen på nytt.
// Spørsmålstegn bakerst: målet er anslått, og brukeren får vite det.
#include <cstdio>
#include <cstring>

#include "ui/solid.h"
using namespace nc;

static std::string show(const ToolDef& d) {
  std::string s = toolKindName(d.kind);
  auto add = [&](const char* k, double v) { if (v != 0) s += std::string(" ") + k + fmt(v, 2); };
  if (d.kind == ToolDef::UNKNOWN) return s;
  if (d.round()) add("D", 2 * d.R); else add("R", d.R);
  if (d.kind == ToolDef::TURN) { s += " "; if (d.shape) s += d.shape; s += fmt(d.ang, 0); }
  else if (d.kind == ToolDef::THREAD || d.kind == ToolDef::DRILL || d.kind == ToolDef::SPOT || d.kind == ToolDef::CHAMFER) s += " " + fmt(d.ang, 0) + "gr";
  add("ic", d.ic); add("kr", d.kr);
  if (d.face) s += " plan";
  add("skaft", d.hd); add("w", d.w); add("cr", d.cr); add("z", d.z); add("tip", d.tip); add("lc", d.lc);
  return s + (d.src ? "" : " ?");
}
static std::string read(const std::string& line) {
  static long long ver = 1;
  std::string pre, t = line, p = "%\nO1\nG21 G90\n";
  if (const size_t q = line.find(">>"); q != std::string::npos) { pre = trim(line.substr(0, q)); t = trim(line.substr(q + 2)); }
  while (!pre.empty()) { const size_t k = pre.find("||"); p += "(" + trim(pre.substr(0, k)) + ")\n"; if (k == std::string::npos) break; pre = trim(pre.substr(k + 2)); }
  Doc d; d.id = 1; d.ctl = "maz"; d.lathe = true; d.ver = ver++;
  d.lines = splitLines(p + "N1 T01 M6 (" + t + ")\nG0 X50. Z2.\nG1 Z-5. F100\nM30\n%");
  Opt o; o.tm = timeDefaults(d.ctl);
  Machine m({&d}, 1, o); m.run(); m.finish();
  const Analysis a = analyze(d, {&d});
  const auto T = toolDefs(m, &a, {}, {});
  return T.empty() ? "ingen" : show(T[0]);
}

static const char* const TAB[][2] = {
  // Platekoder: metrisk, i tommer, med og uten mellomrom
  {"CNMG 120408", "Dreiestål R0.8 C80 ic12.7"},
  {"CNMG120408-PM 4325", "Dreiestål R0.8 C80 ic12.7"},
  {"CNMG 12 04 08", "Dreiestål R0.8 C80 ic12.7"},
  {"CNMG-12-04-08", "Dreiestål R0.8 C80 ic12.7"},
  {"CNMG_120408", "Dreiestål R0.8 C80 ic12.7"},
  {"cnmg 120408", "Dreiestål R0.8 C80 ic12.7"},
  {"CNMG 432", "Dreiestål R0.8 C80 ic12.7"},
  {"CCMT 32.51", "Dreiestål R0.4 C80 ic9.52"},
  {"CCMT 3(2.5)1", "Dreiestål R0.4 C80 ic9.52"},
  {"DNMG 150608 SLETT", "Dreiestål R0.8 D55 ic12.7"},
  {"DCMT 11T304", "Dreiestål R0.4 D55 ic9.53"},
  {"VNMG 160404", "Dreiestål R0.4 V35 ic9.53"},
  {"VCGT 220530", "Dreiestål R3 V35 ic12.7"},
  {"WNMG 080408", "Dreiestål R0.8 W80 ic12.7"},
  {"TNMG 160408L", "Dreiestål R0.8 T60 ic9.53"},
  {"TPGN 160304", "Dreiestål R0.4 T60 ic9.53"},
  {"SNMG 120408", "Dreiestål R0.8 S90 ic12.7"},
  {"KNUX 160405", "Dreiestål R0.5 K55 ic12.7"},
  {"CNMG DREIESTAL", "Dreiestål R0.8 C80"},
  {"CNMG R0.4", "Dreiestål R0.4 C80"},
  {"CNMG 120408 R0.4", "Dreiestål R0.8 C80 ic12.7"},
  {"CNMG 1204M0", "Dreiestål R0.8 C80 ic12.7"},
  {"BORESTANG D20 DCMT 11T304", "Dreiestål R0.4 D55 ic9.53"},
  {"OD ROUGH RIGHT - 80 DEG. INSERT - CNMG 12 04 08", "Dreiestål R0.8 C80 ic12.7"},
  // Runde plater: M0 er hele mm, 00 er tommemål
  {"RCMT 1204M0", "Dreiestål R6 R80 ic12"},
  {"RCMT 1204MO", "Dreiestål R6 R80 ic12"},
  {"RCMT 10T3MO", "Dreiestål R5 R80 ic10"},
  {"RCGT 0803MO", "Dreiestål R4 R80 ic8"},
  {"RNMG 120400", "Dreiestål R6.35 R80 ic12.7"},
  {"RNGN 090300", "Dreiestål R4.76 R80 ic9.53"},
  {"RPMT 1204", "Dreiestål R6 R80 ic12"},
  {"RCMT", "Dreiestål R6 R80 ?"},
  {"SRDCN 2525M10", "Dreiestål R5 R80 ic10 kr45 skaft25"},
  {"SRDCN2525M12", "Dreiestål R6 R80 ic12 kr45 skaft25"},
  {"SRGCR 2020K06", "Dreiestål R3 R80 ic6 kr91 skaft20"},
  {"PRGCR 3232P20", "Dreiestål R10 R80 ic20 kr91 skaft32"},
  {"MRGNR 2525M12", "Dreiestål R6.35 R80 ic12.7 kr91 skaft25"},
  {"SRDCN 2525M10 RCMT 10T3M0", "Dreiestål R5 R80 ic10 kr45 skaft25"},
  {"SRDCN R5", "Dreiestål R5 R80 ic10 kr45"},
  {"SRDCN", "Dreiestål R5 R80 kr45 ?"},
  {"C6-SRDCN-00065-12", "Dreiestål R6 R80 ic12 kr45"},
  {"RCMT 1204MO >> SRDCN", "Dreiestål R6 R80 ic12 kr45"},
  // Holdere
  {"PCLNR 2525M12", "Dreiestål R0.8 C80 kr95 skaft25"},
  {"DCLNL2525M12", "Dreiestål R0.8 C80 kr95 skaft25"},
  {"DCLNR2020K12 CNMG120408", "Dreiestål R0.8 C80 ic12.7 kr95 skaft20"},
  {"MCLNL-164D", "Dreiestål R0.8 C80 kr95 skaft25.4"},
  {"DCLNR164D", "Dreiestål R0.8 C80 kr95 skaft25.4"},
  {"DCLNR 2525M12 R=1.2", "Dreiestål R1.2 C80 kr95 skaft25"},
  {"C6-DCLNR-45065-12", "Dreiestål R0.8 C80 kr95"},
  {"DCMNN 2525M12", "Dreiestål R0.8 C80 kr50 skaft25"},
  {"C6-DCMNN-00115-12", "Dreiestål R0.8 C80 kr50"},
  {"STTCR 2525M16", "Dreiestål R0.8 T60 kr60 skaft25"},
  {"STCCR 2525M16", "Dreiestål R0.8 T60 kr90 plan skaft25"},
  {"SVJBR 2525M16", "Dreiestål R0.8 V35 kr93 skaft25"},
  {"SVVBN 2525M16", "Dreiestål R0.8 V35 kr72.5 skaft25"},
  {"SVPBR 2525M16", "Dreiestål R0.8 V35 kr117.5 skaft25"},
  {"PSKNR 2525M12", "Dreiestål R0.8 S90 kr75 plan skaft25"},
  {"A40T-PSKNR 12", "Dreiestål R0.8 S90 kr75 skaft40"},
  {"PTGNR 2525M16", "Dreiestål R0.8 T60 kr91 skaft25"},
  {"PTFNR 2525M16", "Dreiestål R0.8 T60 kr91 plan skaft25"},
  {"STFCR2020K16", "Dreiestål R0.8 T60 kr91 plan skaft20"},
  {"S16Q-STFCR 11", "Dreiestål R0.8 T60 kr91 skaft16"},
  {"STFCR 16", "Dreiestål R0.8 T60 kr91"},
  {"DDUNR 2525M15", "Dreiestål R0.8 D55 kr93 plan skaft25"},
  {"A32T-DDUNR 15", "Dreiestål R0.8 D55 kr93 skaft32"},
  {"SDUCR 11", "Dreiestål R0.8 D55 kr93"},
  {"A25R-SCLCR 09", "Dreiestål R0.8 C80 kr95 skaft25"},
  {"A25S-SCLCR 09", "Dreiestål R0.8 C80 kr95 skaft25"},
  {"S20R-SDUCR 11", "Dreiestål R0.8 D55 kr93 skaft20"},
  {"A16R-SCLCR09", "Dreiestål R0.8 C80 kr95 skaft16"},
  {"E16R-SCLCR 09-R", "Dreiestål R0.8 C80 kr95 skaft16"},
  {"A25R PCLNR 12", "Dreiestål R0.8 C80 kr95 skaft25"},
  {"A25R-SCLCR 09 R0.4", "Dreiestål R0.4 C80 kr95 skaft25"},
  {"A25R-SCLCR 09 CCMT 09T304", "Dreiestål R0.4 C80 ic9.53 kr95 skaft25"},
  {"A12M-SCLPR06", "Dreiestål R0.8 C80 kr95 skaft12"},
  // Vanlige ord er ikke holderkoder
  {"CNMG 120408 STEEL", "Dreiestål R0.8 C80 ic12.7"},
  {"CNMG 120408 STEEL 4340", "Dreiestål R0.8 C80 ic12.7"},
  {"CNMG 120408 PEDER", "Dreiestål R0.8 C80 ic12.7"},
  {"CNMG 120408 TEGNR 2210", "Dreiestål R0.8 C80 ic12.7"},
  {"DREIESTAL DELEN", "Dreiestål R0.4 80 ?"},
  {"DREIESTÅL SEGER R0.4", "Dreiestål R0.4 80"},
  {"STEEL", "Ukjent"},
  // Radius
  {"DREIESTAL R0.8", "Dreiestål R0.8 80"},
  {"DREIESTAL 0.8R", "Dreiestål R0.8 80"},
  {"DREIESTAL .8 RAD", "Dreiestål R0.8 80"},
  {"DREIESTAL R0,8 80 GR", "Dreiestål R0.8 C80"},
  {"DREIESTAL 0.8 R 80 GR", "Dreiestål R0.8 C80"},
  {"DREIESTAL R=0.8", "Dreiestål R0.8 80"},
  {"DREIESTAL RE0.4", "Dreiestål R0.4 80"},
  {"DREIESTAL NR 5", "Dreiestål R0.4 80 ?"},
  {"DREIESTAL NR0.8", "Dreiestål R0.8 80"},
  {"80 DEG. DIAMOND 0.8 RAD.", "Dreiestål R0.8 C80"},
  {"NR=0.8 - ZMIN=-50. - GENERAL TURNING", "Dreiestål R0.8 80"},
  {"T1 D=0. CR=0.8 - ZMIN=-50. - GENERAL TURNING", "Dreiestål R0.8 80"},
  {"T16 D=4. CR=0. - ZMIN=-5 - BORING BAR", "Dreiestål R0.4 80 ?"},
  {"KOPISTAL R1.5", "Dreiestål R1.5 80"},
  {"Borestål Ø16", "Dreiestål R0.4 80 ?"},
  {"BORESTÅL Ø16", "Dreiestål R0.4 80 ?"},
  {"borestål 16mm r0.2", "Dreiestål R0.2 80"},
  {"BORESTANG A25R R0.4", "Dreiestål R0.4 80"},
  {"BORING BAR D16 R0.4", "Dreiestål R0.4 80"},
  {"BORING D20H7", "Dreiestål R0.4 80 ?"},
  // Stikkstål
  {"SPORSTAL 3MM", "Stikkstål R0.2 w3 ?"},
  {"SPORSTAL 4MM R0.4", "Stikkstål R0.4 w4"},
  {"SPORSTAL B=4 R=0.4", "Stikkstål R0.4 w4"},
  {"SPORSTAL B 3.0 R 0.2", "Stikkstål R0.2 w3"},
  {"SPORSTAL 0.2R 3MM", "Stikkstål R0.2 w3"},
  {"SPORSTAL BREDDE 4 R0.2", "Stikkstål R0.2 w4"},
  {"SPORSTAL BREDDE 4MM", "Stikkstål R0.2 w4 ?"},
  {"STIKK 3 R.2", "Stikkstål R0.2 w3"},
  {"STIKKSTAL 3MM FULLRADIUS", "Stikkstål R0.2 w3 ?"},
  {"GROOVE WIDTH 4 R0.2", "Stikkstål R0.2 w4"},
  {"3.0 WIDE GROOVE 0.2 RAD.", "Stikkstål R0.2 w3"},
  {"STIKKSTAL 3MM FOR GJENGE", "Stikkstål R0.2 w3 ?"},
  {"STIKKSTAL 3MM, B0, dreieverktøy 1", "Stikkstål R0.2 w3 ?"},
  {"STIKKSTAL, B15, dreieverktøy 1", "Stikkstål R0.2 ?"},
  {"B0, dreieverktøy 1", "Dreiestål R0.4 80 ?"},
  {"MGMN 300", "Stikkstål R0.2 w3"},
  {"MGMN250-M", "Stikkstål R0.2 w2.5"},
  {"N123G2-0300-0002-CF", "Stikkstål R0.2 w3"},
  {"AVSTIKK 3 MM R0.2", "Stikkstål R0.2 w3"},
  {"KAPPSTAL 3MM", "Stikkstål R0.2 w3 ?"},
  {"KAPPSTÅL 3MM", "Stikkstål R0.2 w3 ?"},
  {"PART OFF 3MM", "Stikkstål R0.2 w3 ?"},
  {"PART-OFF 3MM", "Stikkstål R0.2 w3 ?"},
  {"CUTOFF 3MM", "Stikkstål R0.2 w3 ?"},
  {"OD GROOVE CENTER - MEDIUM INSERT", "Stikkstål R0.2 ?"},
  // Gjenger
  {"GJENGESTAL 60 GR", "Gjengestål R0.4 60gr ?"},
  {"GJENGESTÅL 55 GRADER", "Gjengestål R0.4 55gr ?"},
  {"OD THREAD 60 DEG", "Gjengestål R0.4 60gr ?"},
  {"16ER 1.5 ISO", "Gjengestål R0.4 60gr ?"},
  {"16IRAG60", "Gjengestål R0.4 60gr ?"},
  {"11IR AG55", "Gjengestål R0.4 55gr ?"},
  {"16ER 14W", "Gjengestål R0.4 55gr ?"},
  {"ENDMILL D16 ER32", "Pinnefres D16"},
  {"GJENGETAPP M8", "Gjengetapp D8"},
  {"M8X1.25 TAP", "Gjengetapp D8"},
  {"TAP M8 D8 H8", "Gjengetapp D8"},
  {"T6 D6 TAP M8", "Gjengetapp D8"},
  {"TAPP M12 ETTER BOR D10.2", "Gjengetapp D12"},
  {"GJENGETAPP M8, B0, dreieverktøy 1", "Gjengetapp D8"},
  {"SPIRALTAPP M8", "Gjengetapp D8"},
  {"MASKINTAPP M6", "Gjengetapp D6"},
  {"RULLETAPP M6", "Gjengetapp D6"},
  {"FORMTAPP M6", "Gjengetapp D6"},
  {"GJENGEBOR M8", "Gjengetapp D8"},
  {"DREI LAGERTAPP D40 R0.8", "Dreiestål R0.8 80"},
  {"GROVDREIING STYRETAPP D40 R0.8", "Dreiestål R0.8 80"},
  {"DREI TAPP Ø20 R0.8", "Dreiestål R0.8 80"},
  {"FRES TAPP D20", "Pinnefres D20"},
  {"GJENGEFRES M8", "Gjengefres D6.4 ?"},
  {"THREAD MILL M10X1.5", "Gjengefres D8 ?"},
  {"GJENGEFRES D6 P1.25", "Gjengefres D6"},
  {"GJENGEFRES M30X1.5 D20", "Gjengefres D20"},
  {"M5 FRES", "Gjengefres D4 ?"},
  // Bor
  {"BOR D8", "Bor D8 118gr"},
  {"BOR D8 HM", "Bor D8 140gr"},
  {"BOR Ø8,5", "Bor D8.5 118gr"},
  {"BOR 8.5MM", "Bor D8.5 118gr"},
  {"BOR 8.5", "Bor D8.5 118gr ?"},
  {"DRILL 1/4\"", "Bor D6.35 118gr"},
  {"DRILL 1/4", "Bor D6.35 118gr ?"},
  {"8.5 DRILL", "Bor D8.5 118gr ?"},
  {"DRILL DIA 8.5", "Bor D8.5 118gr"},
  {"DRILL DIA. - 8.5", "Bor D8.5 118gr"},
  {"DRILL DIA=8.5", "Bor D8.5 118gr"},
  {"8.5 DIA. DRILL", "Bor D8.5 118gr"},
  {"DRILL_D8.5", "Bor D8.5 118gr"},
  {"BOR NR 5", "Bor D10 118gr ?"},
  {"BOR 3 HULL", "Bor D10 118gr ?"},
  {"BOR 5XD D6.8", "Bor D6.8 118gr"},
  {"BOR 6.8 5XD", "Bor D6.8 118gr ?"},
  {"DRILL 2X 8.5", "Bor D10 118gr ?"},
  {"BOR 118 GRADER", "Bor D10 118gr ?"},
  {"U-DRILL 25", "Bor D25 180gr ?"},
  {"KORTHULLSBOR D25", "Bor D25 180gr"},
  {"880-D2500L25-03", "Bor D25 180gr"},
  {"CORODRILL 880-D2000L25-04 D20", "Bor D20 180gr"},
  {"460.1-0850-026A0-XM", "Bor D8.5 140gr"},
  {"BOR D11 462.1-0850-026A1-XM", "Bor D11 140gr tip8.5 lc26"},
  {"FORSENK HULL >> BOR D11 462.1-0850-026A1-XM", "Bor D11 140gr tip8.5 lc26"},
  {"462.1-0850-026A1-XM FORSENK >> BOR D11", "Bor D11 140gr tip8.5 lc26"},
  {"462.1-0850-026A1-XM >> BOR D8.5", "Bor D8.5 140gr"},
  {"T5 D5 H5 BOR 8.5MM", "Bor D8.5 118gr"},
  {"T8 BOR D8", "Bor D8 118gr"},
  {"T10 BOR D10 UTSTIKK 60MM", "Bor D10 118gr"},
  {"T3 D=8.5 CR=0. TAPER=140DEG - ZMIN=-27.55 - DRILL", "Bor D8.5 140gr"},
  // Ord for hva verktøyet brukes til
  {"BOR D10.2 GJENGE M12", "Bor D10.2 118gr"},
  {"BOR Ø10.2 FOR GJENGE M12", "Bor D10.2 118gr"},
  {"BOR FOR M12 TAPP D10.2", "Bor D10.2 118gr"},
  {"DRILL 6.8 (M8 TAP)", "Bor D6.8 118gr ?"},
  {"TAP DRILL 6.8", "Bor D6.8 118gr ?"},
  {"TAPPING DRILL D6.8", "Bor D6.8 118gr"},
  {"BOR D9.8 FOR BROTSJ 10H7", "Bor D9.8 118gr"},
  {"BOR D9.8 BROTSJ", "Bor D9.8 118gr"},
  {"DRILL D9.8 BEFORE REAM 10H7", "Bor D9.8 118gr"},
  {"BOR D10 SPOR", "Bor D10 118gr"},
  {"BOR D8 SENTER", "Bor D8 118gr"},
  {"BOR SENTERHULL D3", "Senterbor D3 90gr"},
  {"DRILL TAP M8", "Gjengetapp D8"},
  {"FASFRES FOR GJENGE D10", "Fasfres D10 90gr"},
  {"NC-BOR D10 FOR GJENGE M8", "Senterbor D10 90gr"},
  {"GJENGESTAL TIL TAPP D20", "Gjengestål R0.4 60gr ?"},
  {"PINNEFRES D12 FRES TAPP", "Pinnefres D12"},
  {"PINNEFRES D16 SENTERHULL", "Pinnefres D16"},
  {"CENTER CUTTING ENDMILL D10", "Pinnefres D10"},
  {"PINNEFRES D16 PLANFRES FLATE", "Pinnefres D16"},
  {"PINNEFRES D10 GJENGE M12", "Pinnefres D10"},
  {"PINNEFRES D10 FLAT FOR BOR", "Pinnefres D10"},
  {"GJENGE PINNEFRES D10", "Gjengefres D10"},
  {"FRES FOR T-SPOR D16", "T-sporfres D16"},
  {"SLOT DRILL D10", "Pinnefres D10"},
  {"SHELL MILL ON ARBOR D50", "Pinnefres D50"},
  // Senterbor, fasfres og forsenker
  {"NC-BOR D10 90GR", "Senterbor D10 90gr"},
  {"NC_BOR_D10", "Senterbor D10 90gr"},
  {"NCBOR D10", "Senterbor D10 90gr"},
  {"CENTER DRILL D3.15", "Senterbor D3.15 90gr"},
  {"SPOTDRILL 12MM 120DEG", "Senterbor D12 120gr"},
  {"6 HULL 60 GRADER DELING >> NC-BOR D10 90GR", "Senterbor D10 90gr"},
  {"3 HULL 120 GRADER DELING >> FASFRES D10 90 GR", "Fasfres D10 90gr"},
  {"120 GR >> NC-BOR D10", "Senterbor D10 120gr"},
  {"FASFRES D10 45 GR", "Fasfres D10 90gr"},
  {"FORSENKER D16", "Fasfres D16 90gr"},
  {"COUNTER SINK D12", "Fasfres D12 90gr"},
  {"PLANFORSENKER D11", "Pinnefres D11"},
  {"COUNTERBORE D11", "Pinnefres D11"},
  {"BOR M/FORSENKER D9", "Bor D9 118gr"},
  // Fres
  {"PINNEFRES D10", "Pinnefres D10"},
  {"PINNEFRES D10 R1", "Pinnefres D10 cr1"},
  {"PINNEFRES D10R0.5", "Pinnefres D10 cr0.5"},
  {"PINNEFRES D10 R.5", "Pinnefres D10 cr0.5"},
  {"PINNEFRES D10 R=0.5", "Pinnefres D10 cr0.5"},
  {"PINNEFRES D16 R 4", "Pinnefres D16 cr4"},
  {"PINNEFRES Ø12,5 R0,5", "Pinnefres D12.5 cr0.5"},
  {"PINNEFRES 10MM", "Pinnefres D10"},
  {"PINNEFRES 10MM R1", "Pinnefres D10 cr1"},
  {"12R1 BULLNOSE", "Pinnefres D12 cr1"},
  {"16R0.8 MILL", "Pinnefres D16 cr0.8"},
  {"20MM EM R2", "Pinnefres D20 cr2"},
  {"EM10_R0.5", "Pinnefres D10 cr0.5"},
  {"TOOL 1 DIA 10.0 R 0. L 50.", "Pinnefres D10"},
  {"TOOL DIAMETER: 12.0 CORNER RADIUS: 1.0", "Pinnefres D12 cr1"},
  {"T6 | 10. CHAMFER MILL | H6 | D6", "Fasfres D10 90gr ?"},
  {"SLISSEFRES Ø63X3", "T-sporfres D63 w3"},
  // Ø inne i et ord er en bokstav
  {"BOR Ø8.5 RØR", "Bor D8.5 118gr"},
  {"BOR 8.5 RØR", "Bor D10 118gr ?"},
  {"BOR 11.8 FØR BROTSJ 12H7", "Bor D11.8 118gr ?"},
  {"HJØRNEFRES Ø50 R0.8", "Pinnefres D50 cr0.8"},
  // tommer
  {"1/2\" ENDMILL R0.5", "Pinnefres D12.7 cr0.5"},
  {"ENDMILL .375 DIA 4FL", "Pinnefres D9.52 z4"},
  {"PINNEFRES D0.5", "Pinnefres D0.5"},
  {"ENDMILL R0.5 10MM", "Pinnefres D10 cr0.5"},
  {"ENDMILL 10MM 0.5MM RAD", "Pinnefres D10 cr0.5"},
  {"FRES 16MM R4", "Pinnefres D16 cr4"},
  {"PINNEFRES 16 R4", "Pinnefres D16 cr4 ?"},
  {"PINNEFRES D10 L=50MM", "Pinnefres D10"},
  {"PINNEFRES D10 X 50", "Pinnefres D10"},
  {"PINNEFRES R5", "Pinnefres D10"},
  {"PINNEFRES D10 Z3", "Pinnefres D10 z3"},
  {"PINNEFRES D10 Z-20", "Pinnefres D10"},
  {"PINNEFRES D12 4 skjær", "Pinnefres D12 z4"},
  {"PINNEFRES Z3 >> PINNEFRES D10", "Pinnefres D10 z3"},
  {"PINNEFRES Z3 >> PINNEFRES D10 Z4", "Pinnefres D10 z4"},
  {"ENDMILL 1/2\"", "Pinnefres D12.7"},
  {"ENDMILL 1/2\" R.03", "Pinnefres D12.7 cr0.76"},
  {"ENDMILL 1/2", "Pinnefres D12.7 ?"},
  {"1/4 BULL ENDMILL 0.0625 RAD", "Pinnefres D6.35 cr1.59 ?"},
  {"ENDMILL_D16", "Pinnefres D16"},
  {"EM_D10_R0.5_Z4_L25", "Pinnefres D10 cr0.5 z4"},
  {"D16 R1", "Pinnefres D16 cr1"},
  {"DIA 10", "Pinnefres D10"},
  {"DIAMOND R0.4", "Dreiestål R0.4 80"},
  {"T1 D=10. CR=0.5 - ZMIN=-20. - BULLNOSE END MILL", "Pinnefres D10 cr0.5"},
  {"T1 D=10. CR=0. - ZMIN=-5. - FLAT END MILL", "Pinnefres D10"},
  {"T2 D=6. CR=3. - ZMIN=-10.5 - BALL END MILL", "Kulefres D6"},
  {"KULEFRES R5 10MM", "Kulefres D10"},
  {"KULEFRES D10", "Kulefres D10"},
  {"BALL ENDMILL D10", "Kulefres D10"},
  {"FULLRADIUSFRES D10", "Kulefres D10"},
  {"FULL RADIUS ENDMILL D10", "Kulefres D10"},
  {"LOLLIPOP D6", "Lollipop D6"},
  {"PLANFRES D63 Z5", "Planfres D63 kr45 z5"},
  {"PLANFRES 50MM R0.8", "Planfres D50 kr45"},
  {"PLANFRES Ø50 90 GRADER", "Planfres D50 kr90"},
  {"SKIVEFRES D63X4", "T-sporfres D63 w4"},
  {"SKIVEFRES D63 B4", "T-sporfres D63 w4"},
  {"T-SPOR D21 X 9", "T-sporfres D21 w9"},
  {"T-SPORFRES Ø21 X 9 X 50", "T-sporfres D21 w9"},
  {"T-SPORFRES D20", "T-sporfres D20"},
  {"SLITTING SAW D63 X 3", "T-sporfres D63 w3"},
  {"BROTSJ D10H7", "Brotsj D10"},
  {"BROTSJ 10H7", "Brotsj D10 ?"},
  {"REAMER_D10H7", "Brotsj D10"},
  // D- og H-nummer er korreksjoner
  {"T1 | 10MM FLAT ENDMILL | H1 | D1", "Pinnefres D10"},
  {"T1 | 10. FLAT ENDMILL | H1 | D1 | TOOL DIA. - 10.", "Pinnefres D10"},
  {"T2 | 1/2 FLAT ENDMILL | H2 | D2 | DIA. OFF. - 2", "Pinnefres D12.7 ?"},
  {"T2 | 10. BULL ENDMILL 1. RAD | H2", "Pinnefres D10 cr1 ?"},
  {"TOOL - 1 DIA. OFF. - 1 LEN. - 1 DIA. - 10.", "Pinnefres D10"},
  {"PINNEFRES 10MM H1 D1", "Pinnefres D10"},
  {"T10 D10 PINNEFRES", "Pinnefres D10"},
  {"T10 D10 H10 PINNEFRES", "Pinnefres D10"},
  {"T10 PINNEFRES D10 120MM LANG", "Pinnefres D10"},
  {"BROTSJ D7 H7", "Brotsj D7"},
  // Ikke et verktøy som skjærer
  {"MÅLEPROBE", "Ukjent"},
  {"STANGTREKKER", "Ukjent"},
  {"MÅLEPROBE Ø6", "Ukjent"},
  {"RENISHAW PROBE D4", "Ukjent"},
  {"EMNESTOPP Ø30", "Ukjent"},
  {"SENTERSPISS 60 GR", "Ukjent"},
  {"LIVE CENTER", "Ukjent"},
  {"LAGERTAPP", "Ukjent"},
};

int main(int c, char** v) {
  const bool vis = c > 1 && !std::strcmp(v[1], "VIS");
  int n = 0, bad = 0;
  for (auto& r : TAB) {
    const std::string s = read(r[0]);
    if (vis) { std::printf("  {\"%s\", \"%s\"},\n", r[0], s.c_str()); continue; }
    n++;
    if (s != r[1]) { bad++; std::printf("FEIL «%s»: %s, ventet %s\n", r[0], s.c_str(), r[1]); }
  }
  if (!vis) {
    auto ok = [&](const char* t, bool r, const std::string& w) { n++; if (!r) { bad++; std::printf("FEIL %s: %s\n", t, w.c_str()); } };
    // NTX: listen føyer til «, B0, dreieverktøy 1» etter G361. B0 er hodet, ikke bredden på stålet
    { Doc d; d.id = 1; d.ctl = "ntx"; d.lathe = true; d.ver = 1; d.lines = splitLines("%\nO1\nG21 G90\nN1 T1001 (STIKKSTAL 3MM)\nG361 B0 D1.\nG0 X50. Z2.\nG1 Z-5. F100\nM30\n%");
      Opt o; o.tm = timeDefaults(d.ctl); Machine m({&d}, 1, o); m.run(); m.finish(); const Analysis an = analyze(d, {&d});
      std::vector<std::string> nm, tx; const auto r = toolDefs(m, &an, {}, {}, &nm, &tx);
      ok("stikkstål etter G361", r.size() == 1 && show(r[0]) == "Stikkstål R0.2 w3 ?" && tx[0].find(", B0, dreieverkt") != std::string::npos, r.empty() ? "ingen" : show(r[0]) + " fra «" + tx[0] + "»"); }
    // verktøylisten øverst fra CAM: hvert verktøy får sin linje, også når skiftet kommer langt nede. En egen kommentar ved skiftet går foran
    for (const char* c : {"maz", "fl"}) { const bool z = c[0] == 'm'; Doc d; d.id = 1; d.ctl = c; d.lathe = true; d.ver = z ? 2 : 3;
      std::string p = "%\nO1\n(T1 | D10 ENDMILL | H1)\n(T2 | DRILL 6.8 | H2)\n(T3 | DRILL 12. | H3)\nG21\n";
      for (const char* t : {"1", "2", "3", "4"}) p += (z ? "T" + std::string(t) + " M6" : "T0" + std::string(t) + "0" + t) + (*t == '3' ? " (SENTERBOR D4)" : "") + "\nG0 X50. Z2.\nG1 Z-5. F100\nG0 Z5.\n";
      d.lines = splitLines(p + "M30\n%"); Opt o; o.tm = timeDefaults(d.ctl); Machine m({&d}, 1, o); m.run(); m.finish(); const Analysis an = analyze(d, {&d});
      std::string f; for (auto& q : toolDefs(m, &an, {}, {})) f += show(q) + "; ";
      ok("verktøyliste øverst", f == "Pinnefres D10; Bor D6.8 118gr ?; " + show(toolDefFromText("SENTERBOR D4")) + "; Ukjent; ", std::string(c) + ": " + f); }
    // navnet kuttes ved 120 byte, men aldri midt i en bokstav: da kunne det ikke lagres igjen, og programmet stoppet
    for (int k : {118, 119, 120, 121}) { ToolDef d = toolDefFromText("PINNEFRES D10"), e; d.name = std::string((size_t)k, 'A') + "øæå"; const bool rd = toolFromJson(toolToJson(d), e); std::string err; try { toolToJson(e).dump(); } catch (const std::exception& x) { err = x.what(); }
      ok("langt navn", rd && err.empty() && e.name.size() >= 119 && e.name.size() <= 120 && d.name.compare(0, e.name.size(), e.name) == 0, std::to_string(e.name.size()) + " byte " + err); }
    std::printf("verktøytekst: %d av %d ok\n", n - bad, n);
  }
  return bad ? 1 : 0;
}
