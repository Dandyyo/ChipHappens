#include "files.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <sys/stat.h>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#else
#include <unistd.h>
#endif

namespace files {

#ifdef _WIN32
static std::wstring W(const std::string& s) {
  int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
  std::wstring w(n, 0);
  MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
  return w;
}
static std::string U(const std::wstring& w) {
  int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
  std::string s(n, 0);
  WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
  return s;
}
static FILE* fop(const std::string& p, const char* m) { return _wfopen(W(p).c_str(), W(m).c_str()); }
#else
static FILE* fop(const std::string& p, const char* m) { return std::fopen(p.c_str(), m); }
#endif

bool read(const std::string& path, std::string& out) {
  FILE* f = fop(path, "rb");
  if (!f) return false;
  out.clear();
  char buf[65536];
  size_t n;
  while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
  std::fclose(f);
  return true;
}
bool writeAtomic(const std::string& path, const std::string& data, std::string* err) {
  std::string tmp = path + ".tmp-nc";
  FILE* f = fop(tmp, "wb");
  if (!f) { if (err) *err = "Kan ikke skrive til " + path; return false; }
  bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
  ok = std::fflush(f) == 0 && ok;
  std::fclose(f);
  if (!ok) { if (err) *err = "Disken er full eller skrivebeskyttet"; std::remove(tmp.c_str()); return false; }
#ifdef _WIN32
  if (!MoveFileExW(W(tmp).c_str(), W(path).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    if (err) *err = "Kan ikke erstatte " + path + " (er filen åpen i et annet program?)";
    DeleteFileW(W(tmp).c_str());
    return false;
  }
#else
  if (std::rename(tmp.c_str(), path.c_str()) != 0) { if (err) *err = "Kan ikke erstatte " + path; std::remove(tmp.c_str()); return false; }
#endif
  return true;
}
bool exists(const std::string& path) {
#ifdef _WIN32
  return GetFileAttributesW(W(path).c_str()) != INVALID_FILE_ATTRIBUTES;
#else
  struct stat st;
  return ::stat(path.c_str(), &st) == 0;
#endif
}
int64_t mtime(const std::string& path) {
#ifdef _WIN32
  struct _stat64 st;
  if (_wstat64(W(path).c_str(), &st) != 0) return -1;
  return (int64_t)st.st_mtime;
#else
  struct stat st;
  if (::stat(path.c_str(), &st) != 0) return -1;
  return (int64_t)st.st_mtime;
#endif
}
// Programmet het NC Editor til og med 2.6.2. Første gang det nye navnet brukes, kopieres mappen med innstillinger,
// økt, jobbinfo og historikk. Den gamle blir liggende, så en eldre versjon fortsatt virker. Kopien får det riktige
// navnet først når den er hel. Går det galt, brukes den gamle mappen videre, og neste start prøver igjen.
static std::string adoptOldDir(const std::string& old, const std::string& now) {
  namespace fs = std::filesystem;
  if (exists(now) || !exists(old)) return now;
  std::error_code ec;
  fs::path tmp = fs::u8path(now + ".kopi");
  fs::remove_all(tmp, ec);
  ec.clear();
  fs::copy(fs::u8path(old), tmp, fs::copy_options::recursive, ec);
  if (!ec) fs::rename(tmp, fs::u8path(now), ec);
  if (!ec || exists(now)) return now;
  fs::remove_all(tmp, ec);
  return old;
}
std::string configDir() {
  std::string d;
#ifdef _WIN32
  wchar_t* p = nullptr;
  if (SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &p) == S_OK) { d = adoptOldDir(U(p) + "\\NC Editor", U(p) + "\\ChipHappens"); CoTaskMemFree(p); }
  else d = ".";
  CreateDirectoryW(W(d).c_str(), nullptr);
#else
  const char* x = std::getenv("XDG_CONFIG_HOME");
  const char* h = std::getenv("HOME");
  std::string base = x && *x ? x : h ? std::string(h) + "/.config" : ".";
  ::mkdir(base.c_str(), 0755);
  d = adoptOldDir(base + "/nc-editor", base + "/chiphappens");
  ::mkdir(d.c_str(), 0755);
#endif
  return d;
}
std::string baseName(const std::string& p) {
  auto k = p.find_last_of("/\\");
  return k == std::string::npos ? p : p.substr(k + 1);
}
std::string dirName(const std::string& p) {
  auto k = p.find_last_of("/\\");
  return k == std::string::npos ? "" : p.substr(0, k);
}

}  // namespace files
