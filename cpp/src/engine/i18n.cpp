#include "i18n.h"

#include <unordered_map>

namespace i18n {
std::atomic<bool> en{false};
// Nodene i en unordered_map flyttes aldri, så både nøkkelen og teksten kan pekes på
static std::unordered_map<std::string, std::string>& store() { static std::unordered_map<std::string, std::string> s; return s; }
static std::unordered_map<std::string_view, const char*>& table() { static std::unordered_map<std::string_view, const char*> t; return t; }

void add(std::string_view n, std::string_view e) {
  auto [it, ny] = store().emplace(std::string(n), std::string(e));
  if (ny) table().emplace(std::string_view(it->first), it->second.c_str());
}
const char* find(std::string_view n) noexcept { auto& t = table(); auto it = t.find(n); return it == t.end() ? nullptr : it->second; }

std::string comments(const std::string& s, bool always) {
  if (!en && !always) return s;
  std::string o;
  for (size_t i = 0; i < s.size();) {
    size_t a = s.find('(', i), b = a == std::string::npos ? a : s.find(')', a);
    if (b == std::string::npos) { o += s.substr(i); break; }
    const char* e = find(std::string_view(s).substr(a, b - a + 1));
    o += s.substr(i, a - i) + (e ? std::string(e) : s.substr(a, b - a + 1));
    i = b + 1;
  }
  return o;
}
}  // namespace i18n
