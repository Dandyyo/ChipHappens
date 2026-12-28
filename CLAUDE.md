# ChipHappens

Het NC Editor til og med 2.6.2. Editor og simulator for NC-programmer til Mazak Integrex (SmoothAi), DMG Mori NTX, Fanuc dreiebenk med C/Y og Mazak QuickTurn. Brukeren er maskinist.

## Arbeidsregler
- Svar alltid på norsk. Kommentarer i koden og tekst i grensesnittet er også på norsk.
- Feilsøk hele programmet og prosjektet før hver bygging, ikke bare det som er endret: `tests/kjor.sh alt`.
- Brukerens egne NC-programmer og modeller skal aldri inn i git eller i kildekodepakker. De ligger i `testdata/privat/`, som git ignorerer.
- Bruk verktøyinformasjonen i programkommentarene. Mål brukeren har satt, går foran.
- Ta bare ideer fra GPL-prosjekter (CAMotics, BlenderCAM). All kode skrives selv.
- Ny versjon: oppdater «Om» i `src/ui/app_dialogs.cpp`, `res/chiphappens.manifest` og `README.md` («Nytt i …»), kjør testene, og så `./build-release.sh X.Y.Z`. Minn brukeren på revisjonsdokumentet («ChipHappens – revisjonshistorikk»).
- Si fra når noe er anslått eller ikke prøvd. Se på bilder av simuleringen før du sier at den er riktig, og finn årsaken når noe ser rart ut.

## Mapper
- `cpp/` – programmet (C++17, Dear ImGui, GLFW, OpenGL 3.3). Alt arbeid skjer her.
- `app/`, `test/` – JavaScript-versjonen 1.5.3. `app/engine.js` er fasit for motoren; ikke endre den.
- `desktop/` – gammelt Electron-skall, ikke i bruk.
- `testdata/privat/` – `integrex-test.eia` og `Test.STEP` (eller `Test.stl`). Mangler de, hopper testene over dem.

## Kommandoer (kjøres i `cpp/`)
```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && ninja -C build
tests/kjor.sh            # motor mot JS, eksempler, avspilling (3–4 min på to kjerner)
tests/kjor.sh privat     # testprogrammet mot CAD-modellen
tests/kjor.sh fuzz       # ASan/UBSan; N=36 gir flere tilfeller
tests/kjor.sh gui        # skriptet GUI med ASan, tregt
./build-windows.sh       # chiphappens.exe med MinGW-w64
./build-linux.sh         # med Zig mot glibc 2.28
./build-release.sh X.Y.Z # alle fire pakkene i ut/
```
Kjør `cmake .` på nytt i byggemappen når det kommer nye filer (GLOB). Etter endring i `fonts/` eller `data/`: `python3 tools/embed.py`.
Skriptet GUI: `build/chiphappens --test skript.txt`. Kommandoene står i `src/ui/main.cpp` (`open`, `guess`, `matsim 1`, `pos N`, `yaw a b`, `zoom k`, `plotshot fil`, `shot fil`, `wait bilder` …). `wait` teller bilder, ikke tid; emnet regnes i bakgrunnen, så vent lenge nok før et bilde.

## Arkitektur
- `src/engine/` – parser, Macro B, simulering til `Step`-liste, analyse, tidsmodell. Uten avhengigheter.
  - `Step.t`: 0 ilgang, 1 mating, 2/3 bue, 4 gjenge. `ref` = G28/G30/G53. `v` er verktøyaksen, `stepAxis()` når den svinger.
  - `inferAxes()` finner retningen til roterende verktøy på maskiner uten B-akse, ut fra bevegelsene.
- `src/ui/tri.*` – emnet: stråler langs X, Y og Z (tri-dexel) med eksakte ender og normaler, «dual contouring» i blokker på 32³ (`SolidMesher`). Fliser deles mellom sjekkpunkter og kopieres ved endring.
- `src/ui/solid.*` – program til former som tas bort (`Runner`), dreieplatens stilling, holdere, treff, `guessStock`, `fitGroove`.
- `src/ui/tools.*` – verktøy fra kommentarer, katalog, profiler og kropp. `refineTool` leser hele kommentarblokken.
- `src/ui/cutsim.*` – G41/G42. `model.*` – CAD-modell, avvik og tilpasning. `toolmesh.*` – 3D-verktøy. `plot.*` – OpenGL.
- `src/ui/step.*` – STEP-leser uten bibliotek: teksten tolkes ved behov, hver kant deles i punkter én gang, og hver flate trianguleres i (u, v) med `cdt.*` (heltall, eksakt). Avvik høyst 0,005 mm. `NC_STEP_LOGG=1` skriver flater som ikke kunne leses.
- `src/ui/background.h` – alle bakgrunnstråder går gjennom `bg::start`/`bg::each`/`bg::parallel`, som fanger unntak (tomt minne) i stedet for å la dem stoppe programmet. Bruk aldri `std::thread` direkte til nytt arbeid. `bgfail`/`bgcheck` i skriptet GUI prøver feilene.
- `src/ui/app_*.cpp` – vinduer, bånd og innstillinger.

## Lært underveis
- Innstillingene lå i `~/.config/nc-editor` og `%APPDATA%\NC Editor` før navnebyttet. `files::configDir()` kopierer dem ved første start; ikke fjern det.
- Integrex: G94/G95 er mating per minutt/omdreining, G98/G99 returnivå. Tall uten desimalpunkt er mm. `G10.9 X0/X1` er radius/diameter.
- G41/G42 regnes i planet på tvers av **verktøyaksen**, ikke i XY. Med vippet plan (G68) ga XY hull som ble to radier for store.
- Om G41 betyr kontur eller bare slitasje, avgjøres av innkjøringene i hele programmet. I testprogrammet er banen konturen.
- G43.4: koordinatene følger ikke delen som standard på Integrex (`tcpT=false`); bekreftet med testdelen.
- Stikkstål kan være programmert i midten, ytre eller indre hjørne. `inferGrooves()` finner hjørnet når midten ville ha fjernet en hel flate som dreies ferdig etterpå, og bredden når sporet er grovstukket og slettet med hvert sitt stål (likt sletterom på veggene og i bunnen). Er svaret flertydig, endres ingenting. På testdelen: T12 3,00 ytre, T13 4,00 ytre, T14 2,39 indre, likt med CAD-tilpasningen.
- Avstanden mellom spindlenes nullpunkt er lengden på den ferdige delen (51,0 mm på testdelen). `guessStock` gir bare en øvre grense når overføringsmakroen mangler.
- Fres uten oppgitt skjærlengde regnes å skjære i hele utstikket.
- Treff med anslåtte holdermål er merknader, ikke feil.
- STEP: løse flater ved siden av et legeme er måleplan og hjelpegeometri og tas ikke med. Noen systemer (OpenCASCADE) skriver kantløkkene baklengs på enkelte torusflater; `findTurned` retter det ut fra naboflatene.
- Zig slår av grensesjekkene i libc++ på to steder (`_LIBCPP_HARDENING_MODE` og `_LIBCPP_ASSERTION_SEMANTIC_DEFAULT`); begge må settes. `nccli --grensetest` skal krasje, og byggeskriptene kontrollerer det.

## Fasit
- Motor: alle tilfeller like JavaScript. Tid for testprogrammet: 1:18:02 (maskinen: 1 t 18 min).
- Testdelen mot CAD: 399,2 cm³ mot 400,57, 87 % innenfor 0,1 mm, 0 ilgangstreff. Resten er forskjeller mellom program og modell: Ø165,2/165,0 (op. 84), Ø22,4/22,0 (op. 38), R22,625/22,5 (T58), gjenger og gravering.
- Åpne deler (nc2sc, NIST smstestbed) er brukt tidligere og ligger ikke her: https://github.com/mkinney/nc2sc og https://github.com/usnistgov/smstestbed

## Åpent
- Windows-versjonen er bygget, men aldri startet av Claude.
- STL-eksporten er stor (rundt 100 MB for testdelen) fordi plane flater ikke slås sammen.
- Gjengefres tar hele ytterdiameteren som en sylinder, uten gjengeform.
- Tidsmodellen er kalibrert bare for Integrex.
- STEP: filer med bare ferdige trekanter (AP242 «tessellated») kan ikke åpnes. Kanter som bare er gitt som PCURVE, og COMPOSITE-/avgrensede flater, leses ikke; antallet vises i modellvinduet.
