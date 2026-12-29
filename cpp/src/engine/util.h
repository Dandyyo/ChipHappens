// Felles hjelpefunksjoner for NC-motoren
#pragma once
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace nc {

// Tom verdi (#0 / null) representeres som en stille NaN
inline const double NIL = std::numeric_limits<double>::quiet_NaN();
inline bool isNil(double v) { return std::isnan(v); }
inline double N0(double v) { return std::isnan(v) ? 0.0 : v; }

constexpr double PI = 3.14159265358979323846;
constexpr double R2D = 180.0 / PI, D2R = PI / 180.0;

// Som JavaScript Math.round (halv opp mot +uendelig)
inline double jsRound(double v) { return std::floor(v + 0.5); }
// Flyttall til heltall uten udefinert oppførsel: NaN gir 0, store verdier begrenses
inline long long dll(double v) { return std::isnan(v) ? 0 : v > 9e17 ? 900000000000000000LL : v < -9e17 ? -900000000000000000LL : (long long)v; }
inline long long roundLL(double v) { return dll(jsRound(v)); }

// Tall som tekst slik JS gjør String(+v.toFixed(d))
std::string fmt(double v, int d = 4);
// Tall med tusenskille (norsk), som toLocaleString('nb')
std::string thousands(long long n);
// Kortest mulige tekst for et tall (som JS String(v))
std::string jsNum(double v);

inline bool isUp(char c) { return c >= 'A' && c <= 'Z'; }
inline bool isAlpha(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
inline bool isDig(char c) { return c >= '0' && c <= '9'; }
inline char up(char c) { return (c >= 'a' && c <= 'z') ? char(c - 32) : c; }
std::string upper(std::string_view s);
std::string lower(std::string_view s);
std::string trim(std::string_view s);
std::string trimEnd(std::string_view s);
bool startsWith(std::string_view s, std::string_view p, size_t at = 0);
bool startsWithI(std::string_view s, std::string_view p, size_t at = 0);
bool containsI(std::string_view hay, std::string_view needle);
std::string pad4(long long n);  // O0001
std::vector<std::string> splitLines(const std::string& text);  // \r\n, \r og \n
std::string join(const std::vector<std::string>& v, const std::string& sep);
// UTF-8 til Latin-1 og tilbake (for filer lagret med Windows-1252)
bool validUtf8(const std::string& s);
// Innholdet i en fil som UTF-8 uten BOM. enc blir «utf8» eller «latin1» (Windows-1252)
std::string decodeText(const std::string& raw, std::string& enc);
inline std::string decodeText(const std::string& raw) { std::string e; return decodeText(raw, e); }
std::string latin1ToUtf8(const std::string& s);
std::string utf8ToLatin1(const std::string& s, int* lost = nullptr);  // lost: antall tegn som ble til ?
// Heltall fra tekst uten unntak: for store tall begrenses til ±9e17, ugyldig tekst gir 0
long long toLL(const std::string& s);
bool tailIn(const std::string& w);  // «frem», «inn», «forward» …: M-koden kjører bakdokken frem (små bokstaver)
// Tolk desimaltall med komma eller punktum. Gir NaN hvis teksten ikke er et tall.
double parseNum(std::string_view s);

}  // namespace nc
