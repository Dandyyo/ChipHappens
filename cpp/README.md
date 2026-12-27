# NC Editor 2.0 (C++)

NC-editor for Mazak Integrex (SmoothAi), DMG Mori NTX, Fanuc dreiebenk med C/Y og Mazak QuickTurn med C/Y og bakdokke.
Skrevet i C++17 med Dear ImGui, GLFW og OpenGL 3.3. Samme kode for Windows og Linux.

## Kjøre
- **Windows:** `NC-Editor-2.0.0-Windows.exe` er én fil uten installasjon. Krever OpenGL 3.3 (alle skjermkort fra de siste ti årene).
- **Linux:** `NC-Editor-2.0.0-Linux.AppImage` (gjør den kjørbar). Kjører på distribusjoner med glibc 2.27 eller nyere (Ubuntu 18.04+, Debian 10+).
  AppImage trenger libfuse2. Uten den: `./NC-Editor-2.0.0-Linux.AppImage --appimage-extract-and-run`, eller bruk `nceditor` fra kildekoden.
- Fildialogene på Linux bruker zenity eller kdialog, som følger med vanlige skrivebord.

Innstillinger og økt lagres i `%APPDATA%\NC Editor` (Windows) eller `~/.config/nc-editor` (Linux), alltid med trygg lagring (midlertidig fil som byttes inn).

## Mappestruktur
- `src/engine/` – NC-motoren uten avhengigheter: parser, Macro B-tolk, simulering, analyse, differanse, tekstoperasjoner og tidsmodell.
- `src/ui/` – grensesnittet: editor, plott (OpenGL), sidepanel, dialoger.
- `tools/cli.cpp` – `nccli`, kommandolinjeverktøy for motoren (`nccli --file program.nc --tools` gir tidsrapport).
- `tools/compare.py` m.fl. – sammenligner C++-motoren med JavaScript-motoren (`../app/engine.js`) på alle testtilfeller.
- `third_party/` – Dear ImGui, GLFW, nlohmann/json, portable-file-dialogs.
- `fonts/` – Barlow og JetBrains Mono (SIL OFL). `data/data.json` – oppslag, sykluser og eksempler.

## Bygge
```
./build-linux.sh      # Linux (med Zig: kjører på eldre glibc)
./build-windows.sh    # Windows-exe fra Linux med MinGW-w64
```
Krever cmake, ninja og g++. For Linux også X11-utviklingshoder (libx11-dev, libxrandr-dev, libxinerama-dev, libxcursor-dev, libxi-dev).
Etter endring i `fonts/` eller `data/`: kjør skriptet i `tools/embed.py` for å bygge `gen/embedded.cpp` på nytt.

## Teste
```
node tools/capture.js /tmp/cases ../test/t.js ../test/mt.js ../test/liste.js   # fang testtilfeller fra JS-testene
node tools/mkcases.js /tmp/cases                                               # eksempler og ekte program
python3 tools/compare.py /tmp/cases build/nccli                                # C++ mot JS: alle skal være like
nceditor --test skript.txt                                                     # skriptet GUI-test med skjermbilder
```
