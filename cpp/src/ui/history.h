// Historikken: én mappe per program med «ÅÅÅÅMMDD-TTMMSS-0.nc» (filen før lagring) og «-1.nc» (det som ble lagret)
#pragma once
#include <algorithm>
#include <atomic>
#include <ctime>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include "../engine/analyze.h"
#include "../engine/util.h"
#include "background.h"
#include "files.h"

namespace hist {
namespace fs = std::filesystem;

// Eldste først. Sorteres uten «.nc», ellers kommer «-1-2.nc» (to lagringer i samme sekund) foran «-1.nc»
inline std::vector<fs::path> versions(const std::string& dir) {
  std::vector<fs::path> v;
  std::error_code ec;
  if (dir.empty() || !fs::is_directory(fs::u8path(dir), ec)) return v;
  for (auto& e : fs::directory_iterator(fs::u8path(dir), ec)) if (e.is_regular_file(ec) && e.path().extension() == ".nc") v.push_back(e.path());
  std::sort(v.begin(), v.end(), [](const fs::path& a, const fs::path& b) { return a.stem() < b.stem(); });
  return v;
}

// Navnet har tidspunktet for lagringen, også for filen før lagring. Med filens egen dato ble en fil som var eldre enn de
// andre (kopiert fra minnepinne eller maskin), lagt først og ryddet bort med en gang
// Gir false med grunnen i err når versjonen ikke ble tatt vare på (disken med innstillingene kan være full når den med programmet ikke er det)
inline bool save(const std::string& dir, const std::string& content, bool before, int keep, std::time_t now, std::string* err = nullptr) {
  if (dir.empty()) return true;
  auto v = versions(dir);
  if (!v.empty()) { std::string last; if (files::read(v.back().u8string(), last) && last == content) return true; }
  std::error_code ec;
  fs::create_directories(fs::u8path(dir), ec);
  char b[40];
  std::strftime(b, sizeof b, "%Y%m%d-%H%M%S", std::localtime(&now));
  const std::string name = std::string(b) + (before ? "-0" : "-1");
  std::string file = name + ".nc";
  for (int k = 2; files::exists(dir + "/" + file); k++) file = name + "-" + std::to_string(k) + ".nc";
  if (!files::writeAtomic(dir + "/" + file, content, err)) return false;
  v = versions(dir);
  int over = (int)v.size() - keep;
  for (auto& p : v) if (over > 0 && p.filename() != fs::u8path(file)) { fs::remove(p, ec); over--; }  // aldri den nye, selv om klokken er stilt tilbake
  return true;
}

struct Row { std::string path, when; bool before = false; int lines = -1, ch = 0; };  // lines < 0: ikke lest. ch: linjer som er ulike programmet nå
struct Job { std::mutex mu; std::vector<Row> rows; std::string err; bool listed = false; std::atomic<bool> done{false}, stop{false}; };

// Kjøres i bakgrunnen: først listen ut fra navnene, så linjetall og forskjeller, nyeste først
inline void read(Job& j, const std::string& dir, const std::vector<std::string>& now) {
  std::vector<Row> rows;
  auto vs = versions(dir);
  for (auto it = vs.rbegin(); it != vs.rend(); ++it) {
    Row r; r.path = it->u8string();
    const std::string n = it->stem().u8string();
    if (n.size() >= 15) r.when = n.substr(6, 2) + "." + n.substr(4, 2) + "." + n.substr(0, 4) + " " + n.substr(9, 2) + ":" + n.substr(11, 2) + ":" + n.substr(13, 2);
    r.before = n.size() >= 17 && n.substr(15, 2) == "-0";
    rows.push_back(std::move(r));
  }
  { std::lock_guard<std::mutex> g(j.mu); j.rows = rows; j.listed = true; }
  bg::wake();
  for (size_t i = 0; i < rows.size() && !j.stop; i++) {
    std::string t;
    if (!files::read(rows[i].path, t)) continue;
    const auto ls = nc::splitLines(nc::decodeText(t));
    int ch = 0;
    for (auto& b : nc::diff(ls, now)) ch += std::max(b[1] - b[0], b[3] - b[2]);
    { std::lock_guard<std::mutex> g(j.mu); j.rows[i].lines = (int)ls.size(); j.rows[i].ch = ch; }
    bg::wake();
  }
  j.done = true;
}
}  // namespace hist
