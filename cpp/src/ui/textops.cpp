#include "textops.h"

// Små bokstaver, også Æ, Ø, Å og de andre på to byte i UTF-8 (C3 80–9E). Lengden er den samme, så kolonnene stemmer
static std::string fold(std::string s) {
  for (size_t i = 0; i < s.size(); i++) {
    unsigned char c = (unsigned char)s[i];
    if (c >= 'A' && c <= 'Z') s[i] = char(c + 32);
    else if (c == 0xC3 && i + 1 < s.size()) { unsigned char d = (unsigned char)s[++i]; if (d >= 0x80 && d <= 0x9E && d != 0x97) s[i] = char(d + 32); }
  }
  return s;
}

bool Finder::set(const std::string& q, bool cs, bool re) {
  ok = false; isRe = re; exact = cs;
  if (q.empty()) return false;
  if (!re) lit = cs ? q : fold(q);
  else try { rx = std::regex(q, cs ? std::regex::ECMAScript : std::regex::ECMAScript | std::regex::icase); } catch (const std::exception&) { return false; }
  return ok = true;
}
void Finder::each(const std::string& s, const std::function<void(int, int)>& f) const {
  if (!ok || skips(s)) return;
  if (!isRe) {
    const std::string t = exact ? std::string() : fold(s);
    const std::string& h = exact ? s : t;
    for (size_t p = h.find(lit); p != std::string::npos; p = h.find(lit, p + lit.size())) f((int)p, (int)lit.size());
    return;
  }
  for (std::sregex_iterator it(s.begin(), s.end(), rx), e; it != e; ++it) {
    if (!it->length(0)) continue;  // «X?» treffer også ingenting; resten av linjen skal likevel være med
    f((int)it->position(0), (int)it->length(0));
  }
}
int Finder::replace(std::string& s, const std::string& r, int col) const {
  if (!ok || skips(s)) return 0;
  std::string o;
  size_t end = 0;
  int n = 0;
  auto put = [&](size_t p, size_t len, const std::string& t) { o.append(s, end, p - end); o += t; end = p + len; n++; };
  // treffet i selve linjen brukes, ikke et nytt søk i det som traff: ellers mangler det uttrykket ser på rundt
  if (!isRe) each(s, [&](int p, int len) { if (col < 0 || p == col) put((size_t)p, (size_t)len, r); });
  else for (std::sregex_iterator it(s.begin(), s.end(), rx), e; it != e; ++it) {
    if (!it->length(0)) continue;
    if (col < 0 || it->position(0) == col) put((size_t)it->position(0), (size_t)it->length(0), it->format(r));
  }
  if (n) { o.append(s, end, std::string::npos); s = o; }
  return n;
}

/* ---------- Kommenter ---------- */
// En kommentar kan ikke ha parenteser i seg, så de blir < og >, som styringene tar imot. Har linjen < og > fra før, må de kunne
// skilles fra parentesene når kommentaren tas bort: navnet i #<navn> står som det er, og andre blir &< og &>.
// { og } hadde vært enklere, men de finnes ikke blant tegnene Mazatrol Matrix godtar (håndboken, fig. 3-1).
static size_t varName(const std::string& s, size_t i) {  // lengden av #<navn> fra i, 0 når det ikke er et navn
  if (s[i] != '#' || i + 1 >= s.size() || s[i + 1] != '<') return 0;
  const size_t e = s.find_first_of("<>()", i + 2);
  return e != std::string::npos && e > i + 2 && s[e] == '>' ? e - i + 1 : 0;
}
std::string commentOn(const std::string& s) {
  std::string o = "(";
  for (size_t i = 0; i < s.size(); i++) {
    if (size_t n = varName(s, i)) { o.append(s, i, n); i += n - 1; continue; }
    const char c = s[i];
    if (c == '<' || c == '>') o += '&';
    o += c == '(' ? '<' : c == ')' ? '>' : c;
  }
  return o + ")";
}
bool commentOff(std::string& s) {
  size_t n = s.size();
  while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r')) n--;
  if (n < 2 || s[0] != '(' || s[n - 1] != ')') return false;
  const std::string t = s.substr(1, n - 2);
  if (t.find_first_of("()") != std::string::npos) return false;
  std::string o;
  for (size_t i = 0; i < t.size(); i++) {
    if (size_t k = varName(t, i)) { o.append(t, i, k); i += k - 1; continue; }
    if (t[i] == '&' && i + 1 < t.size() && (t[i + 1] == '<' || t[i + 1] == '>')) { o += t[++i]; continue; }
    o += t[i] == '<' ? '(' : t[i] == '>' ? ')' : t[i];
  }
  s = o;
  return true;
}
