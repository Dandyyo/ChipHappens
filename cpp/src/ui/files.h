// Filer: lesing og skriving med UTF-8-stier (også på Windows), trygg lagring og konfigurasjonsmappe
#pragma once
#include <cstdint>
#include <string>

namespace files {
bool read(const std::string& path, std::string& out);
// Skriver til en midlertidig fil og bytter den inn, så en avbrutt lagring aldri ødelegger filen
bool writeAtomic(const std::string& path, const std::string& data, std::string* err = nullptr, bool sync = true);  // sync: vent til disken har skrevet
bool exists(const std::string& path);
int64_t mtime(const std::string& path);  // sekunder, -1 hvis ukjent
std::string configDir();                 // ~/.config/chiphappens eller %APPDATA%\ChipHappens
// Lås som bare én prosess kan ha om gangen. NONE: mappen har ikke låser (noen nettverksmapper)
enum class Lock { OURS, TAKEN, NONE };
Lock lock(const std::string& path);
void unlock();
std::string absolute(const std::string& path);  // fra mappen programmet ble startet i. En lenke forblir en lenke
std::string baseName(const std::string& path);
std::string dirName(const std::string& path);
}  // namespace files
