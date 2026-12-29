#include "util.h"
#include "i18n.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace nc {

std::string jsNum(double v) {
  if (std::isnan(v)) return "NaN";
  if (std::isinf(v)) return v > 0 ? "Infinity" : "-Infinity";
  if (v == 0) return "0";
  char buf[64];
  for (int p = 1; p <= 17; p++) {
    std::snprintf(buf, sizeof buf, "%.*g", p, v);
    if (std::strtod(buf, nullptr) == v) break;
  }
  std::string s = buf;
  // %g kan gi eksponent; JS bruker vanlig skrivemåte for 1e-7 < |v| < 1e21
  auto e = s.find('e');
  if (e != std::string::npos) {
    double a = std::fabs(v);
    if (a >= 1e-7 && a < 1e21) {
      std::snprintf(buf, sizeof buf, "%.17f", v);
      s = buf;
      // kutt til korteste som gir samme verdi
      for (int d = 0; d <= 17; d++) {
        std::snprintf(buf, sizeof buf, "%.*f", d, v);
        if (std::strtod(buf, nullptr) == v) { s = buf; break; }
      }
    }
  }
  return s;
}

bool tailIn(const std::string& w) { for (const char* p : {"frem", "fram", "forw", "fwd", "in", "på", "on"}) if (startsWith(w, p)) return true; return false; }
std::string fmt(double v, int d) {
  if (std::isnan(v)) return tr("tom");
  if (std::isinf(v)) return v > 0 ? "Infinity" : "-Infinity";
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.*f", d, v);
  double r = std::strtod(buf, nullptr);
  if (r == 0) return "0";
  return jsNum(r);
}

std::string thousands(long long n) {
  bool neg = n < 0;
  unsigned long long u = neg ? -(unsigned long long)n : n;
  std::string s = std::to_string(u), o;
  int c = 0;
  for (int i = (int)s.size() - 1; i >= 0; i--) {
    o.insert(o.begin(), s[i]);
    if (++c % 3 == 0 && i > 0) o.insert(0, "\xC2\xA0");  // hardt mellomrom
  }
  return neg ? "-" + o : o;
}

std::string upper(std::string_view s) { std::string o(s); for (auto& c : o) c = up(c); return o; }
std::string lower(std::string_view s) {
  std::string o(s);
  for (auto& c : o) if (c >= 'A' && c <= 'Z') c = char(c + 32);
  // æøå i UTF-8
  for (size_t i = 0; i + 1 < o.size(); i++)
    if ((unsigned char)o[i] == 0xC3) {
      unsigned char n = o[i + 1];
      if (n >= 0x80 && n <= 0x9E && n != 0x97) o[i + 1] = char(n + 0x20);
    }
  return o;
}
static bool sp(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v'; }
std::string trim(std::string_view s) {
  size_t a = 0, b = s.size();
  while (a < b && sp(s[a])) a++;
  while (b > a && sp(s[b - 1])) b--;
  return std::string(s.substr(a, b - a));
}
std::string trimEnd(std::string_view s) {
  size_t b = s.size();
  while (b > 0 && sp(s[b - 1])) b--;
  return std::string(s.substr(0, b));
}
bool startsWith(std::string_view s, std::string_view p, size_t at) {
  return at <= s.size() && s.size() - at >= p.size() && s.compare(at, p.size(), p) == 0;
}
bool startsWithI(std::string_view s, std::string_view p, size_t at) {
  if (at > s.size() || s.size() - at < p.size()) return false;
  for (size_t i = 0; i < p.size(); i++) if (up(s[at + i]) != up(p[i])) return false;
  return true;
}
bool containsI(std::string_view hay, std::string_view needle) {
  if (needle.empty()) return true;
  std::string h = lower(hay), n = lower(needle);
  return h.find(n) != std::string::npos;
}
std::string pad4(long long n) {
  std::string s = std::to_string(n < 0 ? -n : n);
  while (s.size() < 4) s = "0" + s;
  return n < 0 ? "-" + s : s;
}
std::vector<std::string> splitLines(const std::string& t) {
  std::vector<std::string> o;
  std::string cur;
  for (size_t i = 0; i < t.size(); i++) {
    char c = t[i];
    if (c == '\r') { o.push_back(cur); cur.clear(); if (i + 1 < t.size() && t[i + 1] == '\n') i++; }
    else if (c == '\n') { o.push_back(cur); cur.clear(); }
    else cur += c;
  }
  o.push_back(cur);
  return o;
}
std::string join(const std::vector<std::string>& v, const std::string& sep) {
  std::string o;
  for (size_t i = 0; i < v.size(); i++) { if (i) o += sep; o += v[i]; }
  return o;
}
bool validUtf8(const std::string& s) {
  size_t i = 0, n = s.size();
  while (i < n) {
    unsigned char c = s[i];
    int k = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
    if (k < 0 || i + k >= n + (k ? 0 : 1)) { if (k < 0) return false; }
    if (i + k >= n && k) return false;
    for (int j = 1; j <= k; j++) if (((unsigned char)s[i + j] >> 6) != 2) return false;
    i += k + 1;
  }
  return true;
}
// Windows-1252 for 0x80–0x9F. De fem ubrukte kodene beholdes som de er, så filen blir lik når den lagres
static const unsigned short W1252[32] = {0x20AC, 0x81, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x8D, 0x017D, 0x8F,
                                          0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x9D, 0x017E, 0x0178};
static void putU(std::string& o, unsigned cp) {
  if (cp < 0x80) o += char(cp);
  else if (cp < 0x800) { o += char(0xC0 | (cp >> 6)); o += char(0x80 | (cp & 63)); }
  else { o += char(0xE0 | (cp >> 12)); o += char(0x80 | ((cp >> 6) & 63)); o += char(0x80 | (cp & 63)); }
}
std::string latin1ToUtf8(const std::string& s) {
  std::string o;
  o.reserve(s.size() + s.size() / 8);
  for (unsigned char c : s) {
    if (c < 0x80) o += char(c);
    else putU(o, c < 0xA0 ? W1252[c - 0x80] : c);
  }
  return o;
}
std::string utf8ToLatin1(const std::string& s, int* lost) {
  std::string o;
  for (size_t i = 0; i < s.size();) {
    unsigned char c = s[i];
    unsigned cp; int k;
    if (c < 0x80) { cp = c; k = 1; }
    else if ((c >> 5) == 6 && i + 1 < s.size()) { cp = ((c & 31) << 6) | (s[i + 1] & 63); k = 2; }
    else if ((c >> 4) == 14 && i + 2 < s.size()) { cp = ((c & 15) << 12) | ((s[i + 1] & 63) << 6) | (s[i + 2] & 63); k = 3; }
    else if (i + 3 < s.size()) { cp = 0xFFFD; k = 4; }
    else { cp = '?'; k = 1; }
    i += k;
    if (cp < 0x80 || (cp >= 0xA0 && cp < 0x100)) { o += char(cp); continue; }
    int j = 0;
    while (j < 32 && W1252[j] != cp) j++;
    if (j == 32 && lost) ++*lost;
    o += j < 32 ? char(0x80 + j) : '?';
  }
  return o;
}
std::string decodeText(const std::string& raw, std::string& enc) {
  if (!validUtf8(raw)) { enc = "latin1"; return latin1ToUtf8(raw); }
  enc = "utf8";
  return raw.compare(0, 3, "\xEF\xBB\xBF") == 0 ? raw.substr(3) : raw;
}
double parseNum(std::string_view sv) {
  std::string s = trim(sv);
  for (auto& c : s) if (c == ',') c = '.';
  // minus-tegn fra tastatur/kopiering
  size_t p;
  while ((p = s.find("\xE2\x88\x92")) != std::string::npos) s.replace(p, 3, "-");
  while ((p = s.find("\xE2\x80\x93")) != std::string::npos) s.replace(p, 3, "-");
  if (s.empty()) return NIL;
  char* end = nullptr;
  double v = std::strtod(s.c_str(), &end);
  if (end == s.c_str()) return NIL;
  return v;
}

}  // namespace nc

namespace nc {
long long toLL(const std::string& s) {
  const char* p = s.c_str();
  while (*p == ' ' || *p == '\t') p++;
  bool neg = false;
  if (*p == '+' || *p == '-') { neg = *p == '-'; p++; }
  long long v = 0;
  for (; *p >= '0' && *p <= '9'; p++) { if (v < 900000000000000000LL) v = v * 10 + (*p - '0'); else v = 900000000000000000LL; }
  return neg ? -v : v;
}
}  // namespace nc
