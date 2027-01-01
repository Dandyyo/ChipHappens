// Søk, erstatt og kommentering av tekstlinjer. Uten ImGui, så det kan prøves alene
#pragma once
#include <functional>
#include <regex>
#include <string>

// Ett søk. Søkefeltet, markeringen i teksten og «Søk i alle» bruker det samme, så treffene alltid er like
class Finder {
 public:
  // Uttrykk kjøres ikke på lengre linjer: std::regex bruker stabel for hvert tegn, og en linje på noen tusen stopper programmet
  static constexpr size_t MAXRE = 500;
  bool set(const std::string& q, bool cs, bool re);  // cs: skill store og små, re: regulært uttrykk. false: kan ikke brukes
  bool skips(const std::string& s) const { return isRe && s.size() > MAXRE; }
  // Treffene i linjen: kolonne og lengde i byte. Kaster std::regex_error når uttrykket er for tungt
  void each(const std::string& s, const std::function<void(int col, int len)>& f) const;
  // Bytt treffene med r ($1 og $& virker i uttrykk). col >= 0: bare treffet som begynner der. Gir antallet
  int replace(std::string& s, const std::string& r, int col = -1) const;

 private:
  bool ok = false, isRe = false, exact = false;
  std::string lit;
  std::regex rx;
};

// «Kommenter» av og på for én linje
std::string commentOn(const std::string& s);
bool commentOff(std::string& s);  // false: linjen er ikke én kommentar
