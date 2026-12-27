#include "lang.h"
#include <map>
using json = nlohmann::json;
namespace lang {
static std::map<std::string, json> R;
static json ADR;
static std::string cls(const std::string& t) {
  if (t.find("NTX") != std::string::npos) return "n";
  if (t.find("Integrex") != std::string::npos) return "z";
  if (t.find("QuickTurn") != std::string::npos) return "q";
  if (t.find("Fanuc dreiebenk") != std::string::npos) return "l";
  if (t.find("dreie") != std::string::npos) return "d";
  if (t.find(": fres") != std::string::npos) return "f";
  return "";
}
bool fits(const std::string& t, const std::string& c) {
  std::string k = cls(t);
  return k.empty() || (k == "n" && c == "ntx") || (k == "z" && c == "maz") || (k == "q" && c == "qt") || (k == "l" && c == "fl") || (k == "d" && c != "maz") || (k == "f" && c == "maz");
}
void init(const json& data) {
  ADR = data["adr"];
  for (auto& g : data["ref"]) {
    std::string t = g["t"];
    for (auto& e : g["e"]) {
      std::string c = e[0];
      if (c.size() < 2 || (c[0] != 'G' && c[0] != 'M')) continue;
      size_t i = 1;
      if (c[1] == '0' && c.size() > 2) i = 2;
      std::string num = c.substr(i);
      bool ok = !num.empty();
      int dots = 0;
      for (char ch : num) { if (ch == '.') dots++; else if (ch < '0' || ch > '9') ok = false; }
      if (!ok || dots > 1 || (dots && num.size() - num.find('.') != 2)) continue;
      double v = std::strtod(num.c_str(), nullptr);
      char b[32]; std::snprintf(b, 32, "%g", v);
      std::string k = std::string(1, c[0]) + b + cls(t);
      if (!R.count(k)) R[k] = e;
    }
  }
  for (int i = 54; i < 60; i++) R["G" + std::to_string(i)] = json{"G" + std::to_string(i), "Nullpunkt " + std::to_string(i - 53), "Forskyvning i #" + std::to_string(5221 + (i - 54) * 20) + " og videre.", ""};
}
std::optional<json> code(const std::string& c, const std::string& ctl) {
  static const std::map<std::string, std::vector<std::string>> ORD = {{"fl", {"l", "d", ""}}, {"qt", {"q", "d", ""}}, {"ntx", {"n", "d", ""}}, {"maz", {"z", "f", ""}}};
  auto it = ORD.find(ctl);
  const auto& o = it == ORD.end() ? ORD.at("fl") : it->second;
  for (auto& x : o) { auto r = R.find(c + x); if (r != R.end()) return r->second; }
  return std::nullopt;
}
std::string adr(char L) { std::string k(1, L); return ADR.contains(k) ? ADR[k].get<std::string>() : ""; }
}
