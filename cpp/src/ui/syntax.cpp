#include "syntax.h"

#include <cstring>

#include "../engine/parse.h"

using namespace nc;

static bool sp(char c) { return c == ' ' || c == '\t' || c == '\r'; }
static bool matchWordI(const std::string& s, int i, const char* w) { return startsWithI(s, w, i); }

void tokenize(const std::string& s, std::vector<Span>& out) {
  out.clear();
  int n = (int)s.size(), i = 0, d = 0;
  Tok a = T_NONE;
  bool hasA = false;
  auto push = [&](int a0, int e, Tok t) { if (e > a0) out.push_back({a0, e, t}); };
  while (i < n) {
    if (sp(s[i])) { i++; continue; }
    int st = i;
    char c = s[i];
    if (c == '(') {
      int e = cmEnd(s, i);
      if (e < 0) { push(st, n, T_ERR); break; }
      push(st, e + 1, T_CMT); i = e + 1; continue;
    }
    if (c == ';') { push(st, n, T_CMT); break; }
    if (c == '%') { push(st, i + 1, T_NN); i++; continue; }
    if (c == '#') {
      i++;
      if (i < n && isDig(s[i])) { while (i < n && isDig(s[i])) i++; }
      else if (i < n && s[i] == '<') { int k = i + 1; while (k < n && s[k] != '>') k++; if (k < n) i = k + 1; }
      else if (i < n && s[i] == '_') { int k = i + 1; while (k < n && (isAlpha(s[k]) || isDig(s[k]) || s[k] == '_')) k++; i = k; }
      push(st, i, T_VAR); continue;
    }
    // nøkkelord
    {
      static const char* KW[] = {"GOTO", "WHILE", "THEN", "DPRNT", "BPRNT", "POPEN", "PCLOS", "SETVN", "ELSE", "ENDIF", "IF"};
      bool hit = false;
      for (auto k : KW) if (matchWordI(s, i, k)) { int L = (int)std::strlen(k); push(st, i + L, T_KW); i += L; hit = true; hasA = false; break; }
      if (hit) continue;
      for (auto k : {"DO", "END"}) {
        int L = (int)std::strlen(k);
        if (!matchWordI(s, i, k)) continue;
        int j = i + L; while (j < n && sp(s[j])) j++;
        if (j < n && isDig(s[j])) { push(st, i + L, T_KW); i += L; hit = true; hasA = false; break; }
      }
      if (hit) continue;
      static const char* OPS[] = {"EQ", "NE", "GT", "GE", "LT", "LE", "AND", "XOR", "OR", "MOD"};
      for (auto k : OPS) {
        int L = (int)std::strlen(k);
        if (matchWordI(s, i, k) && !(i + L < n && isAlpha(s[i + L]))) { push(st, i + L, T_KW); i += L; hit = true; break; }
      }
      if (hit) continue;
      static const char* FN[] = {"ASIN", "ACOS", "ATAN", "ATN", "SIN", "COS", "TAN", "SQRT", "SQR", "ABS", "ROUND", "RND", "FIX", "FUP", "LN", "EXP", "POW", "BIN", "BCD", "ADP", "PRM"};
      for (auto k : FN) {
        int L = (int)std::strlen(k);
        if (!matchWordI(s, i, k)) continue;
        int j = i + L; while (j < n && sp(s[j])) j++;
        if (j < n && s[j] == '[') { push(st, i + L, T_KW); i += L; hit = true; break; }
      }
      if (hit) continue;
    }
    // adresse + tall som ett ord
    auto num = [&](int j) { int k = j; while (k < n && sp(s[k])) k++; if (k < n && isDig(s[k])) { while (k < n && isDig(s[k])) k++; return k; } return -1; };
    char u = up(c);
    if (u == ':' || u == 'O') { int k = num(i + 1); if (k > 0) { push(st, k, T_PROG); i = k; continue; } }
    if (u == 'N') { int k = num(i + 1); if (k > 0) { push(st, k, T_NN); i = k; continue; } }
    if (u == 'G') { int k = num(i + 1); if (k > 0) { if (k + 1 < n && s[k] == '.' && isDig(s[k + 1])) k += 2; push(st, k, T_G); i = k; continue; } }
    if (u == 'M') { int k = num(i + 1); if (k > 0) { push(st, k, T_M); i = k; continue; } }
    if (isAlpha(c)) {
      a = u == 'T' ? T_T : std::strchr("FSHDLPQ", u) ? T_FS : std::strchr("IJKR", u) ? T_IJK : u == 'G' ? T_G : u == 'M' ? T_M : T_AX;
      hasA = true;
      push(st, i + 1, a); i++; continue;
    }
    {  // tall
      int k = i;
      if (k < n && (s[k] == '-' || s[k] == '+')) k++;
      int d0 = k;
      if (k < n && isDig(s[k])) { while (k < n && isDig(s[k])) k++; if (k < n && s[k] == '.') { k++; while (k < n && isDig(s[k])) k++; } }
      else if (k + 1 < n && s[k] == '.' && isDig(s[k + 1])) { k++; while (k < n && isDig(s[k])) k++; }
      if (k > d0) { push(st, k, d ? T_AX : hasA ? a : T_AX); i = k; continue; }
    }
    if (c == '[') d++;
    else if (c == ']') d = d > 0 ? d - 1 : 0;
    // UTF-8: hopp over hele tegnet
    i++;
    while (i < n && ((unsigned char)s[i] & 0xC0) == 0x80) i++;
  }
}
