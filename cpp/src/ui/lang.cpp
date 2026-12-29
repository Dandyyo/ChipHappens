#include "lang.h"
#include <map>
#include "../engine/i18n.h"
#include "../engine/machines.h"
using json = nlohmann::json;
namespace lang {
static std::map<std::string, json> R;
static json ADR;
// Hvem en gruppe i oppslaget gjelder: en maskin (id), «d» for G-kodesystem A, «f» for de andre, eller tom for alle
static std::string cls(const std::string& t) {
  for (auto& m : nc::machines()) if (t.find(m.ref) != std::string::npos) return m.id;
  if (t.find("dreie") != std::string::npos) return "d";
  if (t.find(": fres") != std::string::npos) return "f";
  return "";
}
bool fits(const std::string& t, const std::string& c) {
  const std::string k = cls(t);
  return k.empty() || k == c || k == (nc::machineDef(c).sysA ? "d" : "f");
}
void english(const char* text) {
  const json t = json::parse(text);
  for (auto& [n, e] : t.items()) i18n::add(n, e.get_ref<const std::string&>());
  for (int i = 1; i < 7; i++) {  // G54–G59 lages i init()
    const std::string k = std::to_string(i), v = std::to_string(5201 + i * 20);
    i18n::add("Nullpunkt " + k, "Work offset " + k);
    i18n::add("Forskyvning i #" + v + " og videre.", "Offsets in #" + v + " and up.");
  }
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
      std::string k = std::string(1, c[0]) + b + ":" + cls(t);
      if (!R.count(k)) R[k] = e;
    }
  }
  for (int i = 54; i < 60; i++) R["G" + std::to_string(i) + ":"] = json{"G" + std::to_string(i), "Nullpunkt " + std::to_string(i - 53), "Forskyvning i #" + std::to_string(5221 + (i - 54) * 20) + " og videre.", ""};
}
std::optional<json> code(const std::string& c, const std::string& ctl) {
  for (const std::string& x : {ctl, std::string(nc::machineDef(ctl).sysA ? "d" : "f"), std::string()}) { auto r = R.find(c + ":" + x); if (r != R.end()) { json e = r->second; for (int i : {1, 2}) e[i] = tr(e[i].get<std::string>()); return e; } }
  return std::nullopt;
}
std::string adr(char L) { std::string k(1, L); return ADR.contains(k) ? tr(ADR[k].get<std::string>()) : ""; }
}
