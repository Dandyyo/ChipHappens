// Verktøy: se tools.h
//
// Målene følger de vanlige standardene: platekode og innskrevet sirkel etter ISO 1832,
// innstillingsvinkler etter ISO 5608 og skjærlengder på pinnefreser etter DIN 6527 L.
#include "tools.h"
#include "../engine/i18n.h"

#include <algorithm>
#include <cmath>
#include <regex>

using namespace nc;

namespace {
constexpr double DEG = PI / 180;
bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
double num(const std::string& s) { double v = parseNum(s); return isNil(v) ? 0 : v; }
double finite(double v, double lo, double hi, double def) { return std::isfinite(v) && v >= lo && v <= hi ? v : def; }
// Store bokstaver, også æ, ø og å («Borestål»), og understrek som mellomrom («ENDMILL_D16»), der regex ellers ikke ser noen ordgrense
std::string plain(const std::string& s) {
  std::string t = upper(s);
  for (size_t i = 0; i < t.size(); i++) {
    if (t[i] == '_') t[i] = ' ';
    else if (i > 0 && t[i - 1] == '\xC3' && (t[i] == '\xA6' || t[i] == '\xB8' || t[i] == '\xA5')) t[i] = (char)(t[i] - 0x20);
  }
  return t;
}
// innskrevet sirkel fra størrelseskoden (skjærlengden i hele mm). inch: rund plate med «00» til slutt, der 12 er 12,7
double icFromCode(char s, int code, bool inch = false) {
  static const double IC[] = {3.97, 4.76, 5.56, 6.35, 7.94, 9.525, 11.11, 12.7, 14.29, 15.875, 17.46, 19.05, 22.225, 25.4, 31.75};
  if (s == 'R' && inch) for (double ic : IC) if ((int)ic == code) return ic;
  if (s == 'R') return code == 9 ? 9.525 : code == 19 ? 19.05 : code == 15 ? 15.875 : code;
  if (s == 'W') { static const std::map<int, double> W = {{2, 3.97}, {3, 4.76}, {4, 6.35}, {5, 7.94}, {6, 9.525}, {7, 11.11}, {8, 12.7}, {9, 14.29}, {10, 15.875}, {13, 19.05}}; auto i = W.find(code); return i == W.end() ? 0 : i->second; }
  double best = 0, bd = 1.3;
  for (double ic : IC) { double d = std::fabs(std::floor(insertEdge(s, ic) + 0.02) - code); if (d < bd) { bd = d; best = ic; } }
  return best;
}
double dinFlute(double D) {
  static const double T[][2] = {{1, 3}, {2, 6}, {3, 8}, {4, 11}, {5, 13}, {6, 13}, {8, 19}, {10, 22}, {12, 26}, {16, 32}, {20, 38}, {25, 45}, {32, 53}};
  if (D <= T[0][0]) return 3 * D;
  for (size_t i = 1; i < sizeof T / sizeof *T; i++) if (D <= T[i][0] + 1e-9) return T[i - 1][1] + (T[i][1] - T[i - 1][1]) * (D - T[i - 1][0]) / (T[i][0] - T[i - 1][0]);
  return 53;
}
}  // namespace

const char* toolKindName(int k) {
  static const char* N[] = {N_("Dreiestål"), N_("Stikkstål"), N_("Gjengestål"), N_("Bor"), N_("Senterbor"), N_("Fasfres"), N_("Gjengetapp"), N_("Brotsj"), N_("Pinnefres"), N_("Kulefres"), N_("Lollipop"), N_("Planfres"), N_("T-sporfres"), N_("Gjengefres"), N_("Ukjent")};
  return tr(N[std::max(0, std::min((int)ToolDef::UNKNOWN, k))]);
}
double insertAngle(char s) {
  switch (s) { case 'C': case 'W': return 80; case 'D': case 'K': return 55; case 'V': return 35; case 'T': return 60; case 'S': return 90; case 'E': return 75; }
  return 80;
}
double insertEdge(char s, double ic) {
  switch (s) {
    case 'T': return ic * std::sqrt(3.0);
    case 'S': case 'R': return ic;
    case 'W': return ic * 0.6845;  // 12.7 -> 8.7
  }
  return ic / std::sin(insertAngle(s) * DEG);
}
const std::vector<TurnHolder>& turnHolders() {
  static const std::vector<TurnHolder> H = {
    {"PCLNR", 95, 'C', 80, false, false}, {"DCRNR", 75, 'C', 100, false, false}, {"DCKNR", 75, 'C', 100, true, false}, {"A..-PCKNR", 75, 'C', 100, false, true},
    {"DSRNR", 75, 'S', 90, false, false}, {"DSKNR", 75, 'S', 90, true, false}, {"PWLNR", 95, 'W', 80, false, false},
    {"PDJNR", 93, 'D', 55, false, false}, {"A..-SDQCR", 107.5, 'D', 55, false, true}, {"SVJBR", 93, 'V', 35, false, false}, {"SVVBN", 72.5, 'V', 35, false, false}};
  return H;
}
double holderAngle(const TurnHolder& h) {
  const double lead = 180 - h.kr - h.ang / 2, c = h.face ? 90 - lead : lead;  // midtlinjen fra Z
  return std::fabs(h.bar ? c : 90 - c);
}
void applyHolder(ToolDef& d, const TurnHolder& h, bool rel) {
  if (d.shape != h.shape) { d.shape = h.shape; d.name.clear(); }
  d.ang = h.ang; d.face = h.face;
  if (rel) { d.sa = holderAngle(h); d.saSide = 0; d.kr = 0; } else { d.kr = h.kr; d.sa = -1; d.saSide = 0; }
}
int holderOf(const ToolDef& d, bool bar) {
  if (d.kind != ToolDef::TURN) return -1;
  int r = -1;
  const auto& H = turnHolders();
  for (size_t i = 0; i < H.size(); i++) {
    const auto& h = H[i];
    if (h.shape != d.shape || std::fabs(h.ang - d.ang) > 0.01 || h.face != d.face) continue;
    if (d.sa >= 0 ? std::fabs(holderAngle(h) - d.sa) > 0.01 || h.bar != bar : std::fabs(h.kr - d.kr) > 0.01) continue;
    if (r < 0 || h.bar == bar) r = (int)i;
  }
  return r;
}
bool parseInsert(const std::string& text, ToolDef& d) {
  std::string t = plain(text);
  std::smatch mm;
  // metrisk: CNMG 120408, DCMT 11T304, CNMG 12 04 08, RCMT 10T3M0
  static const std::regex reM("\\b([CDVWTSREK])([NABCPDEFG])([MGUAEHKN])([GTAWMNPXHQRU])[ -]*(\\d{2})[ .-]?([0T]\\d|\\d{2})[ .-]?(M[0O]|\\d{2})(?!\\d)");
  static const std::regex reI("\\b([CDVWTSREK])([NABCPDEFG])([MGUAEHKN])([GTAWMNPXHQRU])[ -]*(\\d)(\\d|\\d\\.5|\\(\\d\\.5\\))(\\d)(?!\\d)");
  static const std::regex reN("\\b([CDVWTSRE])([NBCP])([MG])([GTAWM])\\b");
  if (std::regex_search(t, mm, reM)) {
    char s = mm[1].str()[0];
    const bool m0 = mm[7].str()[0] == 'M';  // M0 er en rund plate i hele mm. Bokstaven O er en vanlig skrivefeil
    double ic = icFromCode(s, std::stoi(mm[5].str()), mm[7].str() == "00");
    if (ic <= 0) return false;
    d.kind = ToolDef::TURN; d.shape = s; d.ic = ic; d.ang = insertAngle(s);
    d.R = s == 'R' ? ic / 2 : m0 ? 0.8 : std::stoi(mm[7].str()) / 10.0;
    d.known = s == 'R' || !m0; d.name = mm[1].str() + mm[2].str() + mm[3].str() + mm[4].str() + " " + mm[5].str() + mm[6].str() + (m0 ? "M0" : mm[7].str());
    return true;
  }
  if (std::regex_search(t, mm, reI)) {
    char s = mm[1].str()[0];
    double ic = std::stoi(mm[5].str()) * 25.4 / 8;
    if (ic <= 0) return false;
    d.kind = ToolDef::TURN; d.shape = s; d.ic = ic; d.ang = insertAngle(s);
    d.R = s == 'R' ? ic / 2 : std::max(0.2, std::round(std::stoi(mm[7].str()) * 4.0) / 10);
    d.known = true; d.name = trim(mm[0].str());
    return true;
  }
  if (std::regex_search(t, mm, reN)) {  // bare typen: størrelsen er ukjent
    d.kind = ToolDef::TURN; d.shape = mm[1].str()[0]; d.ang = insertAngle(d.shape); d.name = mm[0].str();
    d.R = d.shape == 'R' ? 6 : has(t, "FIN") || has(t, "SLETT") ? 0.4 : 0.8;
    const std::string rest = mm.suffix();
    static const std::regex reSize("^[ -]*(\\d{2})");
    if (d.shape == 'R' && std::regex_search(rest, mm, reSize) && std::stoi(mm[1].str()) >= 3) { d.ic = icFromCode('R', std::stoi(mm[1].str())); d.R = d.ic / 2; d.known = true; }  // «RPMT 1204»
    return true;
  }
  return false;
}

/* ---------- Kommentaren ---------- */
namespace {
const std::string NUM = "(\\d+\\.?\\d*|\\.\\d+)", FREE = "(?:^|[^A-Z0-9./#])";  // FREE: tallet er ikke en del av A25R, H1 eller 1/2
// Det som kan følge en diameter uten enhet: «BOR 8.5», «BROTSJ 10H7», «BOR 6.8 FOR M8». Ikke «3 HULL», «5XD» og «118 GRADER»
const std::string AFTER = "(?![\\d.])(?=\\s*(?:$|[|,;:()+-]|\\d|[HML]\\d|R\\s*=?\\s*\\.?\\d|HM\\b|HSS\\b|VHM\\b|FOE?R\\b|TIL\\b|(?:\\sX\\s*|X)(?!(?:30|45|60|90)\\b)\\d+\\.?\\d*\\s*(?:$|[^XD0-9.])))";
const std::regex& reMgmn() { static const std::regex r("\\bMG[MG]N\\s*(\\d)(\\d)0"); return r; }
const std::regex& reN123() { static const std::regex r("\\bN123\\w\\d?-(\\d{2})(\\d{2})-(\\d{2})(\\d{2})"); return r; }
const std::regex& reDrill() { static const std::regex r("\\b(?:46\\d|86\\d)\\.\\d-(\\d{4})\\b"); return r; }
const std::regex& re880() { static const std::regex r("\\b88[01]-D(\\d{4})(?!\\d)"); return r; }
const std::regex& reThr() { static const std::regex r("(?:\\b|\\dX\\s*)M\\s*(\\d+\\.?\\d*)\\s*(?:X\\s*(\\d+\\.?\\d*))?"); return r; }
const std::regex& rePin() { static const std::regex r("PINNEFRES|END ?-?MILL|SLOT ?-?DRILL|\\bEM(?:\\b|(?=\\d))|\\bBULL"); return r; }

// Typen ut fra ordene. Verktøyordet går foran ord for hva verktøyet brukes til: «BOR D10.2 GJENGE M12» er et bor,
// og «PINNEFRES D16 SENTERHULL» er en pinnefres
int kindOf(const std::string& t) {
  // ikke alle ord på -TAPP er gjengetapper: en lagertapp dreies
  static const std::regex reTap("\\bTAPP?\\b|\\bTAPPING\\b|GJENGETAPP|GJENGEBOR|GJENGEFORMER|\\b(?:MASKIN|SPIRAL|SNITT?|RULLE|FORME?|KOMBI|HAND|HÅND)TAPP");
  static const std::regex reBor("\\b(TAP(?:PING)?[ -]?DRILL)|\\bBOR\\b|\\b(?!ARBOR\\b)\\w+BOR\\b|DRILL"), reNc("\\bNC[ -]?(BOR|DRILL)");
  static const std::regex reOther("\\bTAP|TAPP|GJENGE|THREAD|REAM|BROTSJ|RIVAL|SENTER|CENTER|CENTRE|SPOT|\\bNC(?:\\b|BOR|DRILL)|BALL|KULE|SPHER|LOLLIPOP|UNDERCUT|SPOR|STIKK|GROOV|KEYSEAT|WOODRUFF|FRES|MILL");
  static const std::regex reSize("^[\\s:=-]*(?:D(?:IA)?\\.?\\s*[=:-]?\\s*\\.?\\d|\\d*\\.\\d|\\d+" + AFTER + ")");
  static const std::regex reFlat("PLAN(?:FOR)?SENK|COUNTER[ -]?BOR|\\bC[ -]?BORE\\b"), reSink("COUNTER[ -]?SINK"), reTmill("GJENGEFRES|THREAD ?-?MILL"), reSide("\\b(?:[OI]\\.?D|UTV|INNV|UTVENDIG|INNVENDIG)\\b|\\bRUND[ -]?(?:PLATE|SKJ|STAL|STÅL)");
  static const std::regex rePart("PARTING|PART[ -]?OFF|CUT[ -]?OFF|\\b(?:AV)?KAPP(?:E?ST|ING\\b|\\b)"), reLay("\\b(?:06|08|11|16|22|27)[EI][RL]M?(?:\\b|\\d|AG?\\d)");  // «16ER AG60»
  std::smatch b, p, q;
  const bool mill = has(t, "MILL") || has(t, "FRES"), drill = std::regex_search(t, b, reBor);
  static const std::regex reLive("\\bSENTER ?SPISS|\\b(?:LIVE|DEAD|TAILSTOCK|REVOLVING|ROTERENDE|MEDLOPENDE|MEDLØPENDE)[ -](?:CENT(?:ER|RE)|SENTER)\\b(?![ -]?(?:BOR|DRILL))");
  if (!drill && std::regex_search(t, reLive)) return ToolDef::UNKNOWN;  // spissen i pinolen skjærer ikke
  // borordet står før de andre ordene. «BOR SENTERHULL» og «DRILL TAP M8» er bare bor når målet kommer rett etter
  const bool first = drill && (b[1].matched || !std::regex_search(t.substr(0, (size_t)(b.position() + b.length())), reOther));
  const bool pin = std::regex_search(t, p, rePin()) && !(first && b.position() < p.position());
  const bool spot = !has(t, "GROOV") && (has(t, "SPOT") || has(t, "CENTER") || has(t, "CENTRE") || has(t, "SENTER") || std::regex_search(t, reNc)), tap = std::regex_search(t, q, reTap);
  if (first && !pin && (b[1].matched || (!tap && !spot) || std::regex_search(b.suffix().str(), reSize))) return ToolDef::DRILL;
  if (tap) {  // i «FRES TAPP» og «DREI TAPP» er tappen på delen
    const std::string f = t.substr(0, (size_t)q.position());
    if (!has(f, "FRES") && !has(f, "MILL") && !has(f, "DREI")) return ToolDef::TAP;
  }
  if (!pin && (has(t, "REAM") || has(t, "BROTSJ") || has(t, "RIVAL") || has(t, "OPPRIVER"))) return ToolDef::REAM;
  if (has(t, "LOLLIPOP") || has(t, "UNDERCUT")) return ToolDef::LOLLI;
  if (has(t, "BALL") || has(t, "KULE") || has(t, "SPHER") || ((mill || pin) && (has(t, "FULLRADIUS") || has(t, "FULL RADIUS")))) return ToolDef::BALL;
  if (has(t, "T-SLOT") || has(t, "TSLOT") || has(t, "T SLOT") || has(t, "T-SPOR") || has(t, "T CUTTER") || has(t, "T-CUTTER") || has(t, "SKIVEFRES") || has(t, "SLITTING SAW") || has(t, "SAGBLAD") || has(t, "KEYSEAT") || has(t, "WOODRUFF") || (mill && !pin && has(t, "GROOV"))) return ToolDef::TSLOT;
  if (!pin && (has(t, "FACE MILL") || has(t, "FACEMILL") || has(t, "PLANFRES"))) return ToolDef::FACE;
  if (std::regex_search(t, reFlat)) return ToolDef::ENDMILL;  // flat bunn
  const size_t thr = std::min(t.find("THREAD"), t.find("GJENGE"));
  if (thr != std::string::npos && (!pin || thr < (size_t)p.position() || std::regex_search(t, reTmill))) return mill ? ToolDef::TMILL : ToolDef::THREAD;
  if (!mill && std::regex_search(t, reLay)) return ToolDef::THREAD;
  if (has(t, "CHAMFER") || has(t, "FASFRES") || has(t, "FASEFRES") || (!pin && has(t, "ANFRES")) || std::regex_search(t, reSink) || has(t, "FORSENKER") || has(t, "DEBURR")) return drill && !pin ? ToolDef::DRILL : ToolDef::CHAMFER;
  if (spot && !pin && (!mill || drill)) return ToolDef::SPOT;
  if (!mill && (std::regex_search(t, reMgmn()) || std::regex_search(t, reN123()) || has(t, "GROOV") || std::regex_search(t, rePart) || has(t, "STIKK") || has(t, "SPOR"))) return ToolDef::GROOVE;
  if (drill && !pin) return ToolDef::DRILL;
  if (has(t, "FORM") && !mill) return ToolDef::LOLLI;  // formverktøy: bredest foran, med hals
  if (mill || pin || has(t, "SLOT")) return ToolDef::ENDMILL;
  if (has(t, "DIAMOND") || has(t, "TRIANGLE") || has(t, "TRIGON") || has(t, "SQUARE") || has(t, "ROUND") || has(t, "BUTTON") || has(t, "BORING") || has(t, "BORESTANG") || has(t, "BORESTAL") || has(t, "BORESTÅL") || has(t, "TURN") || has(t, "DREI") || has(t, "INSERT")) return ToolDef::TURN;
  if (std::regex_search(t, reDrill()) || std::regex_search(t, re880())) return ToolDef::DRILL;
  if (std::regex_search(t, reSide)) return ToolDef::TURN;  // «UTV SLETT Ø40», «ID FINISH MIN. 12. DIA.»: diameteren er delen
  return ToolDef::UNKNOWN;
}

// Tommemål uten tommetegn: «.375 DIA», «.031 RAD». Mål i mm skrives ikke med tre desimaler og uten null foran, og ingen radius er
// under 0,05 mm. inch: resten av kommentaren er i tommer, og da er «R.03» og «R0.06» det også
bool inches(const std::string& s, const std::string& rest, bool radius = false, bool inch = false) {
  static const std::regex reMm("^\\s*MM\\b");
  const size_t p = s.find('.');
  const double v = num(s);
  if (p == std::string::npos || v <= 0 || v >= 1 || std::regex_search(rest, reMm)) return false;
  const bool dot = p == 0, fine = s.size() - p > 3;
  return (dot && fine) || (radius && (v < 0.05 || (fine && v < 0.13) || (inch && (dot || v < 0.15))));
}
// Radien: «0.8 RAD», «0.8R», «R0.8», «R=0.8», «CR=0.5», «D10R0.5». «NR 5» er et nummer
double radiusFrom(const std::string& t, bool inch) {
  static const std::regex reRad(FREE + NUM + "(\\s*(?:MM\\s*)?)(RADIUS|RAD|R\\b)"), reR("(?:\\b(?:C?R|RE)\\s*=?\\s*|\\bNR\\s*(?:=\\s*|(?=\\d+\\.\\d))|\\dR=?|\\bRAD(?:IUS)?\\.?\\s*(?:[=:]\\s*|(?=\\d*\\.\\d)))" + NUM), reNext("^(\\s*=?\\s*)" + NUM);
  std::smatch m, n;
  auto mm = [&](const std::string& s, const std::string& rest) { return num(s) * (inches(s, rest, true, inch) ? 25.4 : 1); };
  if (std::regex_search(t, m, reRad)) {
    const double a = mm(m[1], m[2]);
    const std::string rest = m.suffix();
    if (m[3] == "RAD" || (m[3] == "R" && !m[2].length()) || !std::regex_search(rest, n, reNext)) return a;
    const double b = mm(n[2], n.suffix());  // tall på begge sider av R: «B=4 R=0.4», «3 R.2», «0.8 R 80 GR»
    return n[1].str().find_first_not_of(' ') != std::string::npos || !n[1].length() ? b : std::min(a, b);
  }
  if (!std::regex_search(t, m, reR)) return NIL;
  const double r = mm(m[1], m.suffix());
  return r == 0 && m.str()[0] == 'C' ? NIL : r;  // Fusion skriver CR=0. når radien ikke gjelder
}

// Diameteren. sure: 2 merket D eller DIA, 1 med enhet, 0 bare et tall ved verktøyordet (da får brukeren vite at målet er anslått)
double diameterFrom(const std::string& text, int kind, int& sure) {
  // «TOOL - 1 DIA. OFF. - 1 LEN. - 1 DIA. - 10.» og «TOOL 1 DIA 10.0»: bare det siste er et mål
  static const std::regex reHead("\\b(?:TOOL|(?:DIA|LEN)\\.?\\s*OFF(?:SET)?\\.?|LEN\\.?)\\s*-\\s*\\d+(?![\\d./])|\\bTOOL\\s*\\d{1,3}(?=\\s+DIA[A-Z]*\\.?\\s*[=:-]?\\s*\\.?\\d)");
  static const std::regex reDia(FREE + "(?!0\\d)" + NUM + "\\s*(?:MM\\s*)?DIA(?!MOND)"), reDia2("\\bDIA(?:M|METER)?\\.?\\s*[-=:]?\\s*" + NUM + "(?![\\d/])"), reD("\\bD\\s*=?\\s*" + NUM), reMm(FREE + NUM + "\\s*MM\\b");
  static const std::regex reLen("(?:\\b(?:L|LC|W|B|R|RAD|RADIUS|LENGDE|LENGTH|UTSTIKK|DYBDE|DEPTH|BREDDE|WIDTH|STIGNING|PITCH)\\s*[=:]?|X)\\s*$"), reLong("^\\s*(?:RAD|R\\b(?!\\s*=?\\s*\\.?\\d)|LANG|LONG|LENGDE|LENGTH|UTSTIKK|DYP|DEEP|STIGN|PITCH)");
  static const std::regex reFrac(FREE + "(?:(\\d{1,2})[ -])?(\\d{1,2})/(2|4|8|16|32|64)(?![\\d/.-])");
  static const std::regex reAfter("(?:BOR|DRILL|BROTSJE?|REAMER|RIVAL|FRES|MILL)\\s+" + NUM + AFTER), reBefore(FREE + "(\\d+\\.\\d*)\\s+(?:(?:FLAT|BULL|BALL|ROUGH|FINISH|CARBIDE|HSS|HM|VHM|TWIST|STEP|SPOT|TAP)\\s+)*(?:END ?MILL|DRILL|BOR\\b|BALL|REAMER|BROTSJ|(?:CHAMFER|FACE|SLOT|RADIUS|LOLLIPOP|UNDERCUT) ?MILL|EM\\b)");
  const std::string t = std::regex_replace(text, reHead, " ");
  std::smatch m;
  // brøk uten tommetegn. Ikke «TAP 1/4-20»
  const double inch = kind != ToolDef::TAP && kind != ToolDef::TMILL && std::regex_search(t, m, reFrac) && num(m[2]) < num(m[3]) ? 25.4 * ((m[1].matched ? num(m[1]) : 0) + num(m[2]) / num(m[3])) : NIL;
  sure = 2;
  if (std::regex_search(t, m, reDia) || std::regex_search(t, m, reDia2)) return std::fabs(num(m[1]) * 25.4 - inch) < 0.05 ? inch : num(m[1]) * (inches(m[1], m.suffix()) ? 25.4 : 1);  // «1/2 FLAT ENDMILL DIA. - .5»
  // D-nummeret i «T1 | 10MM FLAT ENDMILL | H1 | D1» er korreksjonen: likt H-nummeret, eller T-nummeret rett foran
  static const std::regex reOff("\\bH(\\d+)\\b|\\bT(\\d+)\\W+D");
  auto offset = [&](double v) {
    for (std::sregex_iterator i(t.begin(), t.end(), reOff), e; i != e; ++i) if (num((*i)[(*i)[1].matched ? 1 : 2]) == v) return true;
    return false;
  };
  double off = NIL;
  for (std::sregex_iterator i(t.begin(), t.end(), reD), e; i != e; ++i) {
    const double v = num((*i)[1]);
    if ((*i)[1].str().find('.') != std::string::npos || v <= 0 || !offset(v)) return v * (inches((*i)[1], i->suffix()) ? 25.4 : 1);
    if (isNil(off)) off = v;
  }
  sure = 1;
  for (std::sregex_iterator i(t.begin(), t.end(), reMm), e; i != e; ++i) {  // ikke lengden eller radien: «D10 L=50MM», «0.5MM RAD»
    const size_t a = (size_t)i->position(1);
    if (!std::regex_search(t.substr(0, a), reLen) && !std::regex_search(t.substr((size_t)(i->position() + i->length())), reLong)) return num((*i)[1]);
  }
  static const std::regex reDr(FREE + NUM + "R=?" + NUM), reEm("\\bEM" + NUM);  // «12R1 BULLNOSE», «EM10»
  if ((kind == ToolDef::ENDMILL || kind == ToolDef::FACE) && ((std::regex_search(t, m, reDr) && num(m[1]) > 2 * num(m[2])) || std::regex_search(t, m, reEm)) && num(m[1]) >= 1) return num(m[1]);
  sure = 0;
  if (!isNil(inch)) return inch;
  if (kind != ToolDef::TAP && kind != ToolDef::TMILL && (std::regex_search(t, m, reAfter) || std::regex_search(t, m, reBefore)) && num(m[1]) >= 1) return num(m[1]);
  if (!isNil(off)) { sure = 2; return off; }
  return NIL;
}

// CoroDrill 46x og 86x: 462.1-0850-026 er styrediameter 8,50 og 26 mm til forsenkeren på trinnbor. D: diameteren på forsenkeren
bool stepDrill(const std::string& t, double D, double& tip, double& len) {
  static const std::regex re("\\b(?:46\\d|86\\d)\\.\\d-(\\d{4})-(\\d{3})");
  std::smatch m;
  if (!std::regex_search(t, m, re)) return false;
  tip = num(m[1]) / 100; len = num(m[2]);
  return tip > 0.3 && D > tip + 0.1 && D < 3 * tip && len > tip / 2;
}
// Tannantall i kommentaren: Z4, Z=4, 4F, 4 FLUTE, 4 SKJÆR, 4 TENNER
int teethFrom(const std::string& t) {
  static const std::regex re("(?:^|[^A-Z0-9.])(?:Z ?=? ?([1-9]\\d?)|([1-9]\\d?) ?-?(?:F|FL|FLT|FLUTES?|SKJ[^ ]*|TENNER|TANN|TOOTH|TEETH))(?![A-Z0-9.])");
  std::smatch m;
  if (!std::regex_search(t, m, re)) return 0;
  const int z = std::atoi((m[1].matched ? m[1] : m[2]).str().c_str());
  return z <= 60 ? z : 0;
}
void setTeeth(ToolDef& d, const std::string& t) {
  if (!d.round() || d.z != 0 || d.kind == ToolDef::TAP) return;
  const int z = teethFrom(t);
  if (z <= std::max(8.0, d.R)) d.z = z;
}
}  // namespace

ToolDef toolDefFromText(const std::string& text) {
  ToolDef g;
  std::string t = plain(text.size() > 400 ? text.substr(0, 400) : text);
  // «Ø» foran et tall er diameteren. Inne i et ord er den en bokstav: «RØR» skal ikke bli «R DR», for da er «BOR 8.5 RØR» en radius
  for (const char* o : {"\xC3\x98", "\xE2\x8C\x80"}) for (size_t i; (i = t.find(o)) != std::string::npos;) {
    const size_t j = i + std::string(o).size();
    auto letter = [&](size_t k) { return k < t.size() && (isalpha((unsigned char)t[k]) || (unsigned char)t[k] >= 0x80); };
    t.replace(i, j - i, letter(j) || (i > 0 && letter(i - 1) && !(j < t.size() && (isdigit((unsigned char)t[j]) || t[j] == ' '))) ? "OE" : " D");
  }
  for (size_t i = 1; i + 1 < t.size(); i++) if (t[i] == ',' && isdigit((unsigned char)t[i - 1]) && isdigit((unsigned char)t[i + 1])) t[i] = '.';
  // tommemål: 1/4", 1-1/2" og .2495" gjøres om til mm
  static const std::regex reInch("\\d\\s*\"|(?:^|[^A-Z0-9./#])(?:\\d{1,2}[ -])?\\d{1,2}/(?:2|4|8|16|32|64)(?![\\d/.-])");
  const bool inch = std::regex_search(t, reInch);
  if (t.find('"') != std::string::npos) {
    static const std::regex reIn("(?:(\\d{1,3})[ -])?(\\d{1,3})/(\\d{1,3})\\s*\"|(\\d{0,4}\\.?\\d{1,6})\\s*\"");
    std::string o;
    std::smatch im;
    std::string rest = t;
    while (std::regex_search(rest, im, reIn)) {
      double v = im[4].matched ? num(im[4].str()) : (im[1].matched ? num(im[1].str()) : 0) + num(im[2].str()) / std::max(1.0, num(im[3].str()));
      o += im.prefix().str() + fmt(v * 25.4, 4) + "MM ";
      rest = im.suffix().str();
    }
    t = o + rest;
  }
  static const std::regex reMm("(\\d+\\.?\\d*|\\.\\d+)\\s*MM\\b");
  static const std::regex reAng("(\\d+\\.?\\d*)\\s*-?\\s*(DEG|GRAD|GR\\b|°)");
  static const std::regex reW(NUM + "\\s*(?:MM\\s*)?(?:WIDE|WIDTH|BREDDE|BRED)|\\b(?:[WB]|WIDTH|BREDDE)\\s*=?\\s*" + NUM + "|(?:STIKK|SPOR|GROOVE|GROOVING|STAL|STÅL|TOOL)\\s+" + NUM + "(?:\\s+|\\s*MM\\s*)R\\s*=?\\s*\\.?\\d");
  // Holderkoden etter ISO 5608. Klaring E, F og G og E-plater er utelatt: de finnes knapt, og STEEL, DELEN og TEGNR ville passet
  static const std::regex reHold("\\b[CDMPSTW]([CDVWTSRK])([A-HJ-NP-Y])([NBCPD])[LRN](?![A-Z])");
  std::smatch mm;
  const bool millWord = has(t, "MILL") || has(t, "FRES");
  // «FASFRES FOR GJENGE», «BOR TIL BROTSJ»: det bakerste er jobben. Bare FRES og DREIESTAL får typen derfra («FRES FOR T-SPOR»)
  static const std::regex reFor("\\s(?:FOE?R|TIL|BEFORE|ETTER)\\s");
  const bool drillWord = kindOf(std::regex_search(t, mm, reFor) ? mm.prefix().str() : t) == ToolDef::DRILL;  // «U-DRILL Ø24 SPMG 07T308»: platen sitter i boret
  bool ins = !millWord && !drillWord && parseInsert(t, g);
  if (!ins) {
    g.kind = kindOf(t);
    if (std::regex_search(t, mm, reFor)) {
      const std::string f = mm.prefix();
      const int k = kindOf(f);
      if (k != ToolDef::UNKNOWN && k != ToolDef::TURN && (k != ToolDef::ENDMILL || std::regex_search(f, rePin()))) g.kind = k;
    }
  }

  int sure = 0;
  const double rad = radiusFrom(t, inch);
  double dia = diameterFrom(t, g.kind, sure), w = NIL;
  if (std::regex_search(t, mm, reDrill()) || std::regex_search(t, mm, re880())) {
    const double D = dia, code = std::stoi(mm[1].str()) / 100.0;
    dia = code;
    if (sure > 0 && !isNil(D) && g.kind != ToolDef::UNKNOWN && stepDrill(t, D, g.tip, g.lc)) dia = D; else g.tip = g.lc = 0;  // «BOR D11 462.1-0850-026» er et trinnbor
    sure = 2;
  }
  if (std::regex_search(t, mm, reW)) { w = num(mm[1].matched ? mm[1].str() : mm[2].matched ? mm[2].str() : mm[3].str()); if (w <= 0 || w >= 30 || (mm[3].matched && w <= rad)) w = NIL; }
  if (g.kind == ToolDef::UNKNOWN) {
    static const std::regex reTouch("PROBE\\b|RENISHAW|TASTER\\b|EDGE ?FINDER|KANTFINNER|STOPP?(?:ER)?\\b|PULLER\\b");  // måler eller stopper emnet, og skjærer ikke
    if (std::regex_search(t, reTouch)) {}
    else if (!isNil(dia) && dia > 0 && sure == 2) { g.kind = ToolDef::ENDMILL; g.bare = true; }
    else if (!isNil(rad) && rad > 0) g.kind = ToolDef::TURN;
  }
  // holderkode, f.eks. PDJNL 2525: plateform og innstillingsvinkel
  if ((g.kind == ToolDef::TURN || g.kind == ToolDef::UNKNOWN) && std::regex_search(t, mm, reHold)) {
    // ISO 5608 tabell 3. F, G og A er 90° i standarden og 91° hos fabrikantene. P peker 27,5° begge veier med en V-plate
    static const std::map<char, double> KR = {{'A', 91}, {'B', 75}, {'C', 90}, {'D', 45}, {'E', 60}, {'F', 91}, {'G', 91}, {'H', 107.5}, {'J', 93}, {'K', 75}, {'L', 95}, {'M', 50}, {'N', 63}, {'P', 117.5}, {'Q', 107.5}, {'R', 75}, {'S', 45}, {'T', 60}, {'U', 93}, {'V', 72.5}, {'W', 60}, {'Y', 85}};
    auto k = KR.find(mm[2].str()[0]);
    if (k != KR.end()) {
      g.kr = k->second; g.kind = ToolDef::TURN;
      // skaftet: «2525» er høyde og bredde, «A25R-» er borestang Ø25
      std::smatch q;
      static const std::regex reSq("\\b[CDMPSTW][CDVWTSREK][A-Z][A-Z][LRN]\\s?-?\\s?(\\d{2})(\\d{2})(?!\\d)"), reBar("\\b[ASEFGH](\\d{2})[A-Z][ -][CDMPSTW][CDVWTSREK][A-Z][A-Z][LRN]"),
        reAnsi("\\b[CDMPSTW][CDVWTSREK][A-Z][A-Z][LRN]\\s?-?\\s?(\\d{2})[ -]?\\d[A-Z]");  // «DCRNR 16 4D»: skaftet i 1/16 tomme
      const char style = mm[2].str()[0], clear = mm[3].str()[0];
      const std::string code = mm[0], rest = mm.suffix();
      const bool bar = std::regex_search(t, q, reBar);
      if (bar) g.hd = num(q[1]);
      else if (std::regex_search(t, q, reSq)) g.hd = num(q[2]);
      else if (std::regex_search(t, q, reAnsi)) g.hd = num(q[1]) * 25.4 / 16;
      const bool square = !bar && g.hd > 0;
      if (g.hd < 6 || g.hd > 80) g.hd = 0;
      if (!g.shape) {
        g.shape = mm[1].str()[0]; g.ang = insertAngle(g.shape); g.name = code; if (g.R <= 0) g.R = 0.8; ins = true;
        // rund plate: størrelsen er diameteren, «SRDCN 2525M10». Uten klaring (N) er platene i tommemål, 12 er 12,7
        static const std::regex reRound("^\\s*-?\\s*(?:\\d{4}\\s?[A-Z]\\s?|\\d{5}\\s?-\\s?)?(\\d{2})(?!\\d)");
        if (g.shape == 'R') { g.R = 5; if (std::regex_search(rest, q, reRound) && num(q[1]) >= 3) { g.ic = icFromCode('R', (int)num(q[1]), clear == 'N'); g.R = g.ic / 2; g.known = true; } }
      }
      // Planing er matingen langs skaftet. Det er lengdedreiing på en borestang, så F, U, W og Y trenger et firkantskaft for å være sikre
      g.face = style == 'C' || style == 'K' ? !bar : square && (style == 'F' || style == 'U' || style == 'W' || style == 'Y');
      if (g.shape == 'C' && (style == 'B' || style == 'K' || style == 'R')) g.ang = 100;  // 75°: det stumpe hjørnet skjærer
    }
  }
  if (g.round()) {
    if (g.kind == ToolDef::TAP && std::regex_search(t, mm, reThr())) { dia = num(mm[1]); sure = 1; }  // gjengen går foran «D6» og «TIL D6.8»
    static const std::regex reSlot("SLISSEFRES|NOTFRES|\\bSAG(?:BLAD)?\\b");
    const bool slot = g.kind == ToolDef::ENDMILL && std::regex_search(t, reSlot);
    if (slot || g.kind == ToolDef::TSLOT) {  // «D63X4» og «D21 X 9»: diameter og bredde
      static const std::regex reDxW("(?:^|[^A-Z0-9./]|\\bD\\s*=?\\s*)" + NUM + "\\s*(?:MM\\s*|DIA\\.?\\s*)?X\\s*" + NUM + "(?![\\d.])");
      if (std::regex_search(t, mm, reDxW)) {
        const double a = num(mm[1]), b = num(mm[2]);
        if (isNil(dia)) { dia = a; sure = 0; }
        if (isNil(w) && std::fabs(a - dia) < 1e-6 && b > 0 && b < a && b < 30) w = b;
      }
      if (slot && !isNil(w) && !isNil(dia) && w < dia / 2) g.kind = ToolDef::TSLOT;
    }
    const bool thread = g.kind == ToolDef::TMILL || (g.kind == ToolDef::ENDMILL && isNil(rad) && !has(t, "SENK") && !has(t, "BOR"));
    if (!isNil(dia) && dia > 0 && dia < 400) { g.R = dia / 2; g.known = sure > 0; }
    else if (g.kind == ToolDef::ENDMILL && !isNil(rad) && rad > 0 && rad < 1.5) { g.R = 5; g.cr = rad; }  // «FRES R0.8»: hjørneradien, ikke Ø1,6
    else if (!isNil(rad) && rad > 0 && rad < 200) { g.R = rad; g.known = true; }
    else if (thread && std::regex_search(t, mm, reThr()) && num(mm[1]) >= 2 && num(mm[1]) <= 64) { g.kind = ToolDef::TMILL; g.R = num(mm[1]) * 0.4; }  // «M5 FRES», «GJENGEFRES M8»
    else g.R = 5;
    if (g.kind == ToolDef::ENDMILL && !isNil(dia) && !isNil(rad) && rad > 0 && rad < g.R - 1e-6) g.cr = rad;
    if (g.kind == ToolDef::ENDMILL && !isNil(dia) && !isNil(rad) && rad > 0 && std::fabs(rad - g.R) < 1e-6) g.kind = ToolDef::BALL;
  } else if (ins) {
    if (!g.known && !isNil(rad) && rad >= 0 && rad < 30 && (g.shape != 'R' || rad > 0)) { g.R = rad; g.known = true; if (g.shape == 'R') g.ic = 2 * rad; }
  } else {
    if (!isNil(rad) && rad >= 0 && rad < 30) { g.R = rad; g.known = true; }
    else g.R = g.kind == ToolDef::GROOVE ? 0.2 : 0.4;
  }
  if (!ins) g.ang = g.kind == ToolDef::DRILL ? 118 : g.kind == ToolDef::SPOT || g.kind == ToolDef::CHAMFER ? 90 : g.kind == ToolDef::THREAD ? 60 : 80;
  if (g.kind == ToolDef::DRILL) {
    if (has(t, "CARBIDE") || has(t, "HARDMET") || has(t, "VHM") || std::regex_search(t, std::regex("\\bHM\\b")) || std::regex_search(t, reDrill())) g.ang = 140;
    // store bor er nesten alltid vendeskjærbor med flat bunn
    bool twist = has(t, "HSS") || has(t, "TWIST") || has(t, "SPIRAL");
    if ((g.R >= 8 && !twist && g.ang != 140) || has(t, "U-DRILL") || has(t, "U-BOR") || has(t, "INDEXABLE") || has(t, "FLAT") || std::regex_search(t, re880())) g.ang = 180;
  }
  if (g.kind == ToolDef::TURN && !ins) {
    double a = 0;
    static const std::regex reOd("\\b[OI]D (35|55|60|75|80|90)\\b");  // «OD_80_L» er en 80°-plate i NX
    if (std::regex_search(t, mm, reAng) || std::regex_search(t, mm, reOd)) a = num(mm[1]);
    if (a >= 20 && a <= 180 && !(a == 45 && has(t, "FAS"))) {
      g.ang = a;
      g.shape = has(t, "TRIG") ? 'W' : std::fabs(a - 80) < 1 ? 'C' : std::fabs(a - 55) < 1 ? 'D' : std::fabs(a - 35) < 1 ? 'V' : std::fabs(a - 60) < 1 ? 'T' : std::fabs(a - 90) < 1 ? 'S' : std::fabs(a - 75) < 1 ? 'E' : 0;
    } else if (has(t, "TRIGON")) { g.shape = 'W'; g.ang = 80; }
    else if (has(t, "TRIANGLE")) { g.shape = 'T'; g.ang = 60; }
    else if (has(t, "SQUARE")) { g.shape = 'S'; g.ang = 90; }
    else if (has(t, "RUNDPLATE") || has(t, "RUNDSKJ") || has(t, "RUNDST")) { if (!g.known && sure == 2 && dia > 0 && dia < 60) { g.R = dia / 2; g.known = true; } if (g.known) { g.shape = 'R'; g.ic = 2 * g.R; } }
    else if ((has(t, "ROUND") || has(t, "BUTTON")) && g.known) { g.shape = 'R'; g.ic = 2 * g.R; }
  }
  if ((g.kind == ToolDef::DRILL || g.kind == ToolDef::SPOT || g.kind == ToolDef::CHAMFER || g.kind == ToolDef::THREAD) && std::regex_search(t, mm, reAng)) {
    double a = num(mm[1]);
    if (g.kind == ToolDef::CHAMFER && a > 0 && a <= 60 && a != 60) a *= 2;  // 45° fasfres = 90° spiss
    if (a >= (g.kind == ToolDef::THREAD ? 29 : 60) && a <= 180) { g.ang = a; g.angText = true; }
  }
  static const std::regex reWhit("\\b\\d\\d[EI][RL]M?[ -]?(?:AG?55|\\d+\\s?W)\\b");  // «16ER AG55», «16ER 14W»
  if (g.kind == ToolDef::THREAD && std::regex_search(t, reWhit)) g.ang = 55;
  if (g.kind == ToolDef::GROOVE) {
    if (std::regex_search(t, mm, reMgmn())) { g.w = std::stoi(mm[1].str()) + std::stoi(mm[2].str()) / 10.0; if (isNil(rad)) g.R = g.w >= 5 ? 0.4 : 0.2; g.known = true; }
    else if (std::regex_search(t, mm, reN123())) { g.w = std::stoi(mm[1].str()) + std::stoi(mm[2].str()) / 100.0; g.R = std::max(0.02, std::stoi(mm[4].str()) / 10.0); g.known = true; }
    else if (isNil(w) && std::regex_search(t, mm, reMm) && num(mm[1]) <= 16) w = num(mm[1]);
  }
  if (g.kind == ToolDef::FACE) g.kr = std::regex_search(t, mm, reAng) && num(mm[1]) >= 10 && num(mm[1]) <= 90 ? num(mm[1]) : 45;
  if ((g.kind == ToolDef::GROOVE || g.kind == ToolDef::TSLOT) && !isNil(w) && w > 0 && w < 30) g.w = w;
  setTeeth(g, t);
  g.src = g.known || (ins && g.shape != 'R') ? 1 : 0;
  return g;
}

int toolTeeth(const ToolDef& d, bool& est) {
  est = d.z <= 0;
  if (!est) return d.z;
  const double D = 2 * d.R;
  switch (d.kind) {
    case ToolDef::ENDMILL: return D <= 3 ? 3 : 4;
    case ToolDef::BALL: case ToolDef::LOLLI: return D < 6 ? 2 : 4;
    case ToolDef::DRILL: case ToolDef::SPOT: return 2;
    case ToolDef::CHAMFER: case ToolDef::TMILL: return 4;
    case ToolDef::REAM: return 6;
    case ToolDef::TAP: return 3;
    case ToolDef::FACE: return std::max(4, (int)std::lround(D / 14));
    case ToolDef::TSLOT: return std::max(6, (int)std::lround(D / 3));
  }
  return 1;
}
void refineTool(ToolDef& d, const std::string& more) {
  std::string t = plain(more.size() > 1000 ? more.substr(0, 1000) : more);
  if (t.empty()) return;
  setTeeth(d, t);
  std::smatch mm;
  const bool sink = has(t, "FORSENK") || has(t, "TRINN") || has(t, "STEP") || has(t, "CHAMFER") || has(t, "FAS");
  if (double D = 0, L = 0; d.round() || d.kind == ToolDef::UNKNOWN) {
    if (stepDrill(t, 2 * d.R, D, L) && sink && d.known) { d.kind = ToolDef::DRILL; d.tip = D; d.lc = L; d.ang = 140; d.src = 1; return; }
    if (D > 0.3 && (d.kind == ToolDef::DRILL || d.kind == ToolDef::UNKNOWN)) { d.kind = ToolDef::DRILL; if (!d.known) d.R = D / 2; d.ang = 140; d.known = true; d.src = 1; }
  }
  static const std::regex reAng("(\\d+\\.?\\d*)\\s*-?\\s*(DEG|GRAD|GR\\b|°)");
  if ((d.kind == ToolDef::SPOT || d.kind == ToolDef::CHAMFER) && !d.angText && std::regex_search(t, mm, reAng)) {  // egen kommentar går foran «6 HULL 60 GRADER DELING»
    double a = num(mm[1]);
    if (a == 45) a = 90;
    if (a >= 30 && a <= 150) d.ang = a;
  }
  if (d.kind == ToolDef::TURN && d.ic <= 0) {
    ToolDef q;
    if (parseInsert(t, q) && (!d.shape || q.shape == d.shape)) {
      if (!d.shape) { d.shape = q.shape; d.ang = q.ang; }
      if (d.name.empty()) d.name = q.name;
      if (q.ic > 0) { d.ic = q.ic; if (!d.known) { d.R = q.R; d.known = true; } }
      d.src = 1;
    }
  }
}

static std::string sizeText(const ToolDef& d) {
  auto D = [&] { return "\xC3\x98" + fmt(2 * d.R, 3); };
  std::string s;
  switch (d.kind) {
    case ToolDef::TURN:
      if (d.shape == 'R') return (d.name.empty() ? std::string(tr("Rund")) : d.name) + "  \xC3\x98" + fmt(d.ic > 0 ? d.ic : 2 * d.R, 2);
      s = d.name.empty() ? (d.shape ? std::string(1, d.shape) + tr("-plate") : tr("Plate")) : d.name;
      s += "  R" + fmt(d.R, 2) + "  " + fmt(d.ang, 1) + "°";
      if (d.kr > 0) s += "  κ" + fmt(d.kr, 1) + "°";
      if (d.face && (d.kr > 0 || d.sa >= 0)) s += std::string(" ") + tr("plan");
      return s;
    case ToolDef::GROOVE: return (d.w > 0 ? "B" + fmt(d.w, 2) : std::string(tr("Bredde fra banen"))) + "  R" + fmt(d.R, 2);
    case ToolDef::THREAD: return fmt(d.ang, 0) + "°";
    case ToolDef::DRILL: if (d.tip > 0 && d.tip < 2 * d.R - 0.01) return "\xC3\x98" + fmt(d.tip, 2) + " x " + fmt(d.lc, 1) + tr("  forsenker ") + D(); return D() + (d.ang >= 179 ? tr("  flat bunn") : "  " + fmt(d.ang, 0) + "°");
    case ToolDef::SPOT: case ToolDef::CHAMFER: s = D() + "  " + fmt(d.ang, 0) + "°"; if (d.tip > 0) s += tr("  spiss \xC3\x98") + fmt(d.tip, 2); return s;
    case ToolDef::ENDMILL: s = D(); if (d.cr > 0) s += "  R" + fmt(d.cr, 2); break;
    case ToolDef::FACE: s = D() + "  " + fmt(d.kr > 0 ? d.kr : 45, 0) + "°"; break;
    case ToolDef::TSLOT: s = D() + "  B" + fmt(d.w > 0 ? d.w : std::max(1.0, d.R / 3), 2); return s;
    case ToolDef::UNKNOWN: return "–";
    default: s = D();
  }
  if (d.lc > 0) s += "  L" + fmt(d.lc, 1);
  return s;
}
std::string toolSummary(const ToolDef& d) {
  std::string s = sizeText(d);
  if (d.turning() && d.sa >= 0) s += (s.empty() ? "" : "  ") + std::string(tr("skjær ")) + fmt(d.sa, 1) + "°";
  if (d.ref == ToolDef::CROSS && d.kind == ToolDef::TURN && d.shape != 'R') s += std::string("  ") + tr("krysningspunkt");
  return s;
}

ToolProfile toolProfile(const ToolDef& d) {
  ToolProfile p;
  double R = std::max(0.05, d.R);
  p.R = R;
  auto body = [&](double from, double def) {
    p.len = std::max(from + 0.05, d.lc > 0 ? d.lc : def);
    p.cut.push_back({from, R, p.len, R});
  };
  switch (d.kind) {
    case ToolDef::DRILL: case ToolDef::SPOT: case ToolDef::CHAMFER: {
      if (d.kind == ToolDef::DRILL && d.tip > 0 && d.tip < 2 * R - 0.01) {  // trinnbor: styredel, 90° forsenker og kropp
        double rp = d.tip / 2, hp = d.ang >= 179 ? 0 : rp / std::tan(std::max(20.0, d.ang) / 2 * DEG), L = std::max(hp + 0.1, d.lc > 0 ? d.lc : 3 * d.tip);
        if (hp > 1e-6) p.cut.push_back({0, 0, hp, rp});
        p.cut.push_back({hp, rp, L, rp});
        p.cut.push_back({L, rp, L + R - rp, R});
        p.len = L + R - rp + std::max(8.0, 4 * R);
        p.cut.push_back({L + R - rp, R, p.len, R});
        break;
      }
      double rt = d.kind == ToolDef::DRILL ? 0 : std::max(0.0, std::min(d.tip / 2, R - 0.01));
      double h = d.ang >= 179 ? 0 : (R - rt) / std::tan(std::max(20.0, d.ang) / 2 * DEG);
      if (h > 1e-6) p.cut.push_back({0, rt, h, R});
      double def = h + std::max(8.0, 4 * R);
      if (d.lc > 0 && d.lc < h) p.len = h; else body(h, def);
      break;
    }
    case ToolDef::TAP: { double h = std::min(R, 3.0); p.cut.push_back({0, R * 0.8, h, R}); body(h, h + std::max(8.0, 4 * R)); break; }
    case ToolDef::BALL: {
      p.ball = true; p.ballR = R; p.ballA = R; p.ballTop = R;
      body(R, std::max({R + 0.1, dinFlute(2 * R), 4 * R, 8.0}));
      break;
    }
    case ToolDef::LOLLI: {  // 220° kule på tynn hals
      p.ball = true; p.ballR = R; p.ballA = R; p.len = p.ballTop = R * (1 + std::cos(70 * DEG));
      p.neckR = d.neck > 0 ? std::min(d.neck / 2, R) : R * 0.74;
      p.neckTo = p.len + 6 * R;
      break;
    }
    case ToolDef::TSLOT: {
      double w = d.w > 0 ? d.w : std::max(1.0, R / 3), c = std::max(0.0, std::min({d.cr, w / 2, R * 0.9}));
      p.len = w;
      if (c > 0.02) {
        const int n = 4;
        auto at = [&](int i) { double t = (double)i / n * PI / 2; return std::array<double, 2>{c - c * std::cos(t), R - c + c * std::sin(t)}; };
        for (int i = 0; i < n; i++) { auto a = at(i), b = at(i + 1); p.cut.push_back({a[0], a[1], b[0], b[1]}); p.cut.push_back({w - b[0], b[1], w - a[0], a[1]}); }
        if (w - 2 * c > 1e-6) p.cut.push_back({c, R, w - c, R});
      } else p.cut.push_back({0, R, w, R});
      p.neckR = d.neck > 0 ? std::min(d.neck / 2, R) : R * 0.5;
      p.neckTo = w + 4 * R;
      break;
    }
    case ToolDef::FACE: {
      double k = d.kr > 0 && d.kr < 90 ? d.kr : d.kr >= 90 ? 90 : 45, ap = d.lc > 0 ? d.lc : 6;
      double r1 = R + (k >= 89.9 ? 0 : ap / std::tan(std::max(10.0, k) * DEG));
      p.cut.push_back({0, R, ap, r1}); p.R = r1; p.len = ap;
      break;
    }
    case ToolDef::TMILL: body(0, std::max(3.0, 3 * R)); break;
    case ToolDef::REAM: body(0, std::max(8.0, 4 * R)); break;
    default: {
      double c = std::max(0.0, std::min(d.cr, R));
      if (c > 0.02) {
        const int n = 5;
        for (int i = 0; i < n; i++) {
          double a = (double)i / n * PI / 2, b = (double)(i + 1) / n * PI / 2;
          p.cut.push_back({c - c * std::cos(a), R - c + c * std::sin(a), c - c * std::cos(b), R - c + c * std::sin(b)});
        }
      } else c = 0;
      body(c, std::max({dinFlute(2 * R), 4 * R, 8.0}));
    }
  }
  return p;
}

double insertThick(const ToolDef& d) {
  static const std::regex re("\\d{2}(T\\d|\\d{2})\\w{2}\\b");
  std::smatch mm;
  if (std::regex_search(d.name, mm, re)) {
    static const std::map<std::string, double> S = {{"01", 1.59}, {"T1", 1.98}, {"02", 2.38}, {"T2", 2.78}, {"03", 3.18}, {"T3", 3.97}, {"04", 4.76}, {"05", 5.56}, {"06", 6.35}, {"07", 7.94}, {"09", 9.52}};
    auto i = S.find(mm[1].str());
    if (i != S.end()) return i->second;
  }
  return d.kind == ToolDef::GROOVE ? 4 : d.ic >= 15 ? 6.35 : d.ic >= 12 ? 4.76 : d.ic >= 9 ? 3.97 : d.ic > 0 ? 2.38 : 4;
}
ToolBody toolBody(const ToolDef& d) {
  ToolBody b;
  if (!d.round()) return b;
  ToolProfile p = toolProfile(d);
  const double D = 2 * p.R;
  auto pick = [](std::initializer_list<double> v, double x) { for (double q : v) if (q >= x - 1e-6) return q; return x; };
  double a = p.len, oal, clamp;
  auto clampOf = [](double ds) { return ds <= 8 ? 36. : ds <= 10 ? 40. : ds <= 14 ? 45. : ds <= 16 ? 48. : ds <= 20 ? 50. : ds <= 25 ? 56. : 60.; };
  bool arbor = false;
  switch (d.kind) {
    case ToolDef::FACE: arbor = true; b.shank = D * 0.75; oal = 0; clamp = 0; break;
    case ToolDef::TAP:  // DIN 371 / 376
      b.shank = D <= 3 ? 3.5 : D <= 4 ? 4.5 : D <= 6 ? 6 : D <= 8 ? 8 : D <= 10 ? 10 : D <= 12 ? 9 : D <= 14 ? 11 : D <= 16 ? 12 : D * 0.8;
      oal = D <= 4 ? 60 : D <= 6 ? 75 : D <= 8 ? 90 : D <= 12 ? 105 : 125; clamp = 36; break;
    case ToolDef::DRILL:
      if (d.ang >= 179 && D >= 13.9) { b.shank = D <= 26 ? 25 : D <= 38 ? 32 : 40; oal = a + 20 + 56; clamp = 56; }
      else { b.shank = d.ang < 130 ? D : pick({4, 6, 8, 10, 12, 14, 16, 18, 20, 25, 32}, D); clamp = clampOf(b.shank); oal = a + 8 + clamp; }
      break;
    default: {
      b.shank = d.kind == ToolDef::REAM ? D : pick({6, 8, 10, 12, 14, 16, 20, 25, 32}, D);
      clamp = clampOf(b.shank);
      double L = b.shank <= 6 ? 57 : b.shank <= 8 ? 63 : b.shank <= 10 ? 72 : b.shank <= 14 ? 83 : b.shank <= 16 ? 92 : b.shank <= 20 ? 104 : b.shank <= 25 ? 121 : 133;
      if (d.kind == ToolDef::TSLOT) b.shank = std::min(b.shank, pick({6, 8, 10, 12, 16, 20, 25, 32}, D * 0.6));
      oal = std::max(L, a + 6 + clamp);
      if (d.kind == ToolDef::LOLLI || d.kind == ToolDef::TSLOT) oal = std::max(oal, p.neckTo + clamp);
    }
  }
  b.out = d.out > 0 ? std::max(d.out, a + 0.5) : arbor ? 45 : std::max(oal - 0.9 * clamp, a + 3);
  b.est = !(d.hd > 0 && d.out > 0);
  using T = ToolBody;
  if (arbor) {  // planfres på dorn
    b.seg.push_back({a, p.R, std::min(a + 6, b.out), p.R * 0.94, T::SHANK});
    b.seg.push_back({std::min(a + 6, b.out), p.R * 0.94, b.out, b.shank / 2, T::SHANK});
    b.holder = d.hd > 0 ? d.hd : D <= 52 ? 48 : D <= 85 ? 58 : 78;
  } else {
    double rs = b.shank / 2, na = a, rn = p.neckR;
    if (rn > 0) {
      double to = std::min(b.out, std::max(p.neckTo, a + 0.1));
      b.seg.push_back({a, rn, to, rn, T::NECK});
      na = to;
    }
    double r0 = rn > 0 ? rn : p.R;
    if (std::fabs(rs - r0) > 0.02 && na < b.out) {  // overgang til skaftet
      double h = std::min(b.out - na, std::fabs(rs - r0) * (rs > r0 ? 2 : 1));
      if (rs > r0) h = std::max(h, 0.2);
      b.seg.push_back({na, r0, na + h, rs, T::SHANK});
      na += h;
    }
    if (na < b.out) b.seg.push_back({na, rs, b.out, rs, T::SHANK});
    b.holder = d.hd > 0 ? d.hd : b.shank <= 10 ? 28 : b.shank <= 16 ? 42 : b.shank <= 20 ? 50 : b.shank <= 26 ? 63 : 72;  // ER16, ER25, ER32, ER40, Weldon
  }
  double rh = b.holder / 2, o = b.out, nut = std::min(22.0, 8 + rh * 0.55), rb = std::max(rh * 0.9, 20.0);
  b.seg.push_back({o, rh * 0.86, o + 1.8, rh, T::HOLDER});
  b.seg.push_back({o + 1.8, rh, o + nut, rh, T::HOLDER});
  double top = std::max(o + nut + 14, o + 58);
  if (rb > rh) b.seg.push_back({o + nut, rh * 0.92, top, std::max(rh * 0.92, std::min(rb, 24.0)), T::HOLDER});
  else b.seg.push_back({o + nut, rb, top, rb, T::HOLDER});
  double rf = std::max(31.5, rb);  // flens Ø63
  b.seg.push_back({top, rf, top + 9, rf, T::HOLDER});
  b.seg.push_back({top + 9, rf - 4, top + 14, rf - 4, T::HOLDER});
  b.seg.push_back({top + 14, rf, top + 26, rf, T::HOLDER});
  return b;
}

/* ---------- Katalog ---------- */
namespace {
std::vector<CatItem> buildCatalog() {
  std::vector<CatItem> c;
  auto add = [&](const char* g, std::string n, ToolDef d) { d.known = true; if (d.name.empty()) d.name = n; d.src = 2; c.push_back({g, std::move(n), std::move(d)}); };
  static const char* INS[] = {
    "CNMG 090304", "CNMG 090308", "CNMG 120404", "CNMG 120408", "CNMG 120412", "CNMG 120416", "CNMG 160608", "CNMG 160612", "CNMG 160616", "CNMG 190612", "CNMG 190616",
    "CCMT 060202", "CCMT 060204", "CCMT 09T302", "CCMT 09T304", "CCMT 09T308", "CCMT 120404", "CCMT 120408",
    "DNMG 110404", "DNMG 110408", "DNMG 150404", "DNMG 150408", "DNMG 150412", "DNMG 150604", "DNMG 150608", "DNMG 150612",
    "DCMT 070202", "DCMT 070204", "DCMT 11T302", "DCMT 11T304", "DCMT 11T308", "DCMT 11T312",
    "VNMG 160404", "VNMG 160408", "VNMG 160412", "VBMT 110304", "VBMT 160402", "VBMT 160404", "VBMT 160408", "VBMT 160412", "VCMT 110302", "VCMT 110304", "VCMT 160404", "VCMT 160408", "VCMT 220530",
    "WNMG 060404", "WNMG 060408", "WNMG 060412", "WNMG 080404", "WNMG 080408", "WNMG 080412", "WNMG 080416",
    "TNMG 160404", "TNMG 160408", "TNMG 160412", "TNMG 220408", "TNMG 220412", "TCMT 110204", "TCMT 16T304", "TCMT 16T308",
    "SNMG 090308", "SNMG 120408", "SNMG 120412", "SNMG 120416", "SCMT 09T304", "SCMT 09T308", "SCMT 120408",
    "RCMT 0602M0", "RCMT 0803M0", "RCMT 10T3M0", "RCMT 1204M0", "RCMT 1606M0", "RCMT 2006M0"};
  for (const char* n : INS) { ToolDef d; if (parseInsert(n, d)) { std::string g = std::string(tr("Dreieplate ")) + (d.shape == 'R' ? tr("R (rund)") : std::string(1, d.shape) + " (" + fmt(d.ang, 0) + "°)"); add(g.c_str(), n, d); } }
  for (double w : {1.0, 1.5, 2.0, 2.5, 3.0, 4.0, 5.0, 6.0, 8.0}) {
    ToolDef d; d.kind = ToolDef::GROOVE; d.w = w; d.R = w >= 8 ? 0.8 : w >= 5 ? 0.4 : w >= 2 ? 0.2 : 0.1; d.lc = w < 2 ? 12 : w < 3 ? 17 : 20;
    add(tr("Stikkplate"), tr("Stikk ") + fmt(w, 1) + " mm R" + fmt(d.R, 1), d);
  }
  for (double w : {2.0, 3.0, 4.0, 5.0, 6.0, 8.0}) { ToolDef d; d.kind = ToolDef::GROOVE; d.w = w; d.R = w / 2; d.lc = 20; add(tr("Stikkplate"), tr("Fullradius ") + fmt(w, 0) + " mm R" + fmt(w / 2, 1), d); }
  for (double a : {60.0, 55.0, 30.0}) { ToolDef d; d.kind = ToolDef::THREAD; d.ang = a; d.R = 0.1; add(tr("Gjengeplate"), a == 60 ? tr("60° metrisk/UN") : a == 55 ? "55° Whitworth/BSP" : tr("30° trapes"), d); }
  auto R2 = [](double D) { return D / 2; };
  for (double D = 1; D <= 13.01; D += 0.5) { ToolDef d; d.kind = ToolDef::DRILL; d.R = R2(D); d.ang = 118; d.lc = std::max(12.0, 8 * D); add(tr("Bor HSS 118°"), tr("HSS-bor \xC3\x98") + fmt(D, 1), d); }
  for (double D : {2.5, 3.0, 3.3, 3.4, 4.0, 4.2, 4.3, 5.0, 5.1, 5.5, 6.0, 6.6, 6.8, 7.0, 8.0, 8.5, 9.0, 10.0, 10.2, 11.0, 12.0, 14.0, 16.0, 18.0, 20.0}) { ToolDef d; d.kind = ToolDef::DRILL; d.R = R2(D); d.ang = 140; d.lc = 5 * D; add(tr("Bor hardmetall 140°"), tr("HM-bor \xC3\x98") + fmt(D, 1), d); }
  for (double D : {14., 15., 16., 17., 18., 19., 20., 21., 22., 24., 25., 26., 28., 30., 32., 35., 40., 45., 50., 55., 60., 63.}) { ToolDef d; d.kind = ToolDef::DRILL; d.R = R2(D); d.ang = 180; d.lc = 4 * D; add(tr("Vendeskjærbor (flat)"), tr("U-bor \xC3\x98") + fmt(D, 0), d); }
  for (double a : {90., 120., 142.}) for (double D : {3., 4., 5., 6., 8., 10., 12., 16., 20.}) { ToolDef d; d.kind = ToolDef::SPOT; d.R = R2(D); d.ang = a; add(tr("Senterbor / NC-bor"), tr("NC-bor \xC3\x98") + fmt(D, 0) + " " + fmt(a, 0) + "°", d); }
  for (double D : {3., 4., 5., 6., 8., 10., 12., 14., 16., 20., 24.}) { ToolDef d; d.kind = ToolDef::TAP; d.R = R2(D); add(tr("Gjengetapp"), tr("Tapp M") + fmt(D, 0), d); }
  for (double D : {3., 4., 5., 6., 8., 10., 12., 14., 16., 18., 20., 25.}) { ToolDef d; d.kind = ToolDef::REAM; d.R = R2(D); add(tr("Brotsj"), tr("Brotsj \xC3\x98") + fmt(D, 0), d); }
  const double EM[] = {1, 2, 3, 4, 5, 6, 8, 10, 12, 14, 16, 18, 20, 25, 32};
  for (double D : EM) { ToolDef d; d.kind = ToolDef::ENDMILL; d.R = R2(D); d.lc = std::round(dinFlute(D)); add(tr("Pinnefres"), tr("Pinnefres \xC3\x98") + fmt(D, 0), d); }
  for (double D : {4., 6., 8., 10., 12., 16., 20.}) for (double r : {0.2, 0.5, 1.0, 1.5, 2.0, 3.0, 4.0}) if (r < D / 2 - 0.01 && (r >= 0.5 || D <= 8)) { ToolDef d; d.kind = ToolDef::ENDMILL; d.R = R2(D); d.cr = r; d.lc = std::round(dinFlute(D)); add(tr("Torusfres (hjørneradius)"), tr("Torusfres \xC3\x98") + fmt(D, 0) + " R" + fmt(r, 1), d); }
  for (double D : {1., 2., 3., 4., 5., 6., 8., 10., 12., 16., 20.}) { ToolDef d; d.kind = ToolDef::BALL; d.R = R2(D); d.lc = std::round(dinFlute(D)); add(tr("Kulefres"), tr("Kulefres \xC3\x98") + fmt(D, 0), d); }
  for (double D : {1.5, 2., 3., 4., 5., 6., 8., 10., 12.}) { ToolDef d; d.kind = ToolDef::LOLLI; d.R = R2(D); d.neck = std::round(D * (D <= 3 ? 0.76 : 0.73) * 10) / 10; add(tr("Lollipop 220°"), tr("Lollipop \xC3\x98") + fmt(D, 1), d); }
  for (double D : {6., 8., 10., 12., 16., 20.}) for (double a : {60., 90., 120.}) { ToolDef d; d.kind = ToolDef::CHAMFER; d.R = R2(D); d.ang = a; d.tip = D >= 10 ? 2 : 0.5; add(tr("Fasfres"), tr("Fasfres \xC3\x98") + fmt(D, 0) + " " + fmt(a, 0) + "°", d); }
  for (double D : {40., 50., 63., 80., 100., 125.}) for (double k : {45., 90.}) { ToolDef d; d.kind = ToolDef::FACE; d.R = R2(D); d.kr = k; d.lc = k == 45 ? 6 : 10; add(tr("Planfres"), tr("Planfres \xC3\x98") + fmt(D, 0) + " " + fmt(k, 0) + "°", d); }
  for (auto [D, w] : std::vector<std::pair<double, double>>{{10, 2}, {12.5, 6}, {16, 3}, {16, 8}, {18, 8}, {20, 4}, {21, 9}, {25, 5}, {25, 11}, {32, 14}, {40, 6}, {40, 18}, {63, 4}}) { ToolDef d; d.kind = ToolDef::TSLOT; d.R = R2(D); d.w = w; add(tr("T-spor- og skivefres"), tr("T-spor \xC3\x98") + fmt(D, 1) + " x " + fmt(w, 0), d); }
  for (auto [M, D] : std::vector<std::pair<double, double>>{{3, 2.4}, {4, 3.1}, {5, 3.96}, {6, 4.8}, {8, 6}, {10, 8}, {12, 10}, {16, 12}, {20, 16}}) { ToolDef d; d.kind = ToolDef::TMILL; d.R = R2(D); add(tr("Gjengefres"), tr("Gjengefres \xC3\x98") + fmt(D, 2) + tr(" (fra M") + fmt(M, 0) + ")", d); }
  return c;
}
}  // namespace
const std::vector<CatItem>& toolCatalog() {  // én per språk
  if (i18n::en) { static const std::vector<CatItem> e = buildCatalog(); return e; }
  static const std::vector<CatItem> n = buildCatalog(); return n;
}

/* ---------- Lagring og oppslag ---------- */
nlohmann::json toolToJson(const ToolDef& d) {
  nlohmann::json j = {{"kind", d.kind}, {"R", d.R}, {"ang", d.ang}};
  auto opt = [&](const char* k, double v) { if (v != 0) j[k] = v; };
  opt("w", d.w); opt("ic", d.ic); opt("kr", d.kr); opt("cr", d.cr); opt("lc", d.lc); opt("tip", d.tip); opt("neck", d.neck); opt("dr", d.dr); opt("hd", d.hd); opt("out", d.out);
  if (d.ref) j["ref"] = d.ref;
  if (d.face) j["face"] = 1;
  if (d.sa >= 0) { j["sa"] = d.sa; if (d.saSide) j["saSide"] = d.saSide; }  // 0 er en gyldig vinkel
  if (d.comp) j["comp"] = d.comp;
  if (d.rot) j["rot"] = d.rot;
  if (d.z) j["z"] = d.z;
  if (d.shape) j["shape"] = std::string(1, d.shape);
  if (!d.name.empty()) j["name"] = d.name;
  return j;
}
bool toolFromJson(const nlohmann::json& j, ToolDef& d) {
  if (!j.is_object()) return false;
  d = ToolDef{};
  auto n = [&](const char* k, double lo, double hi, double def) { auto i = j.find(k); return i != j.end() && i->is_number() ? finite(i->get<double>(), lo, hi, def) : def; };
  d.kind = (int)n("kind", 0, ToolDef::UNKNOWN - 1, -1);
  if (d.kind < 0) return false;
  d.R = n("R", 0, 500, 0.4); d.ang = n("ang", 1, 180, 80); d.w = n("w", 0, 200, 0); d.ic = n("ic", 0, 100, 0); d.kr = n("kr", 0, 180, 0);
  d.cr = n("cr", 0, 200, 0); d.lc = n("lc", 0, 1000, 0); d.tip = n("tip", 0, 500, 0); d.neck = n("neck", 0, 500, 0); d.dr = n("dr", 0, 500, 0); d.hd = n("hd", 0, 500, 0); d.out = n("out", 0, 2000, 0);
  d.ref = (int)n("ref", 0, 3, 0); if (d.kind == ToolDef::GROOVE ? d.ref > 2 : d.kind != ToolDef::TURN || d.ref != ToolDef::CROSS) d.ref = 0;
  d.face = d.kind == ToolDef::TURN && n("face", 0, 1, 0) > 0.5;
  d.comp = (int)n("comp", 0, 2, 0);
  d.sa = n("sa", 0, 180, -1); d.saSide = d.sa >= 0 ? (int)n("saSide", 0, 2, 0) : 0;
  d.z = (int)n("z", 0, 200, 0);
  d.rot = (int)n("rot", 0, 4, 0); if (d.rot != 3 && d.rot != 4) d.rot = 0;
  if (j.contains("shape") && j["shape"].is_string()) { std::string s = j["shape"]; if (s.size() == 1 && std::string("CDVWTSREK").find(s[0]) != std::string::npos) d.shape = s[0]; }
  if (j.contains("name") && j["name"].is_string()) {
    d.name = j["name"].get<std::string>();
    size_t n = 120;  // kutt foran et helt tegn: en halv «ø» kan ikke lagres igjen
    while (n > 0 && n < d.name.size() && (d.name[n] & 0xC0) == 0x80) n--;
    d.name = d.name.substr(0, n);
  }
  d.known = true; d.src = 2;
  return true;
}
std::string toolKey(const std::string& name, const std::string& text) { return name + "|" + trim(text); }

std::vector<ToolDef> toolDefs(const Machine& m, const Analysis* a, const std::map<std::string, double>& rOver, const ToolOver& over, std::vector<std::string>* names, std::vector<std::string>* texts) {
  std::vector<ToolDef> r(m.tools.size());
  if (names) names->assign(m.tools.size(), "");
  if (texts) texts->assign(m.tools.size(), "");
  std::map<std::pair<int, int>, const Item*> items;
  if (a && a->ix) for (auto& i : a->items) if (i.k == "tool") items[{a->ix->docId, i.line}] = &i;
  for (size_t k = 0; k < m.tools.size(); k++) {
    auto& t = m.tools[k];
    std::string name = "T" + fmt(t.T), text;
    auto it = items.find({t.doc, t.line});
    if (it != items.end()) { text = it->second->sub; name = it->second->title; }
    else for (auto& ix : m.all) if (ix->docId == t.doc)
      for (int l = t.line; l < std::min((int)ix->bl.size(), t.line + 2) && text.empty(); l++)
        if (l >= 0 && !ix->bl[l]->cm.empty()) text = trim(ix->bl[l]->cm[0].t);
    auto o = over.find(toolKey(name, text));
    if (o != over.end()) { r[k] = o->second; r[k].src = 2; r[k].known = true; }
    else {
      // listen føyer til «, B0, dreieverktøy 1» ved G361. B0 er ikke bredden på stikkstålet
      static const std::regex reHead("(?:^|, )B[^,]*, (?:dreieverktøy \\S+|roterende)$");
      r[k] = toolDefFromText(std::regex_replace(text, reHead, ""));
      if (r[k].kind == ToolDef::UNKNOWN) r[k] = toolDefFromText(text);
      // «SLETT Ø35H7»: bare et mål. Mates verktøyet stillestående utenfor senter mens delen går rundt, er målet delen og ikke en fres
      if (r[k].bare) {
        bool turned = false, mill = false;
        for (auto& s : m.steps) if (s.ti == (int)k && s.t > 0 && !s.ref) {
          mill = mill || s.mill;
          turned = turned || (!s.mill && s.rpm > 0 && std::hypot(m.pts[(size_t)s.b * 3], m.pts[(size_t)s.b * 3 + 1]) > 0.05);
        }
        if (turned && !mill) r[k] = toolDefFromText(r[k].cr > 0 ? "R" + fmt(r[k].cr, 3) : "");
      }
      // kommentarblokken rett før verktøyskiftet
      for (auto& ix : m.all) if (ix->docId == t.doc) {
        const auto& bl = ix->bl;
        int l = std::min(t.line, (int)bl.size()) - 1, gap = 0, lo = std::max(0, t.line - 16);
        while (l >= lo && bl[l]->cm.empty() && gap < 4) { l--; gap++; }
        std::vector<std::string> cs;
        while (l >= lo && !bl[l]->cm.empty()) { for (auto& c : bl[l]->cm) if (trim(c.t).find(text.empty() ? "\x01" : text) == std::string::npos) cs.push_back(trim(c.t)); l--; }
        std::string more;
        for (auto c = cs.rbegin(); c != cs.rend(); ++c) if (upper(*c).find("OPERATION") == std::string::npos) more += *c + " | ";
        refineTool(r[k], more);
        break;
      }
      auto ro = rOver.find(name);
      if (ro != rOver.end() && ro->second > 0) { r[k].R = ro->second; r[k].known = true; r[k].src = 2; }
    }
    if (names) (*names)[k] = name;
    if (texts) (*texts)[k] = text;
  }
  return r;
}
