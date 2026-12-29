# ChipHappens

Het NC Editor til og med 2.6.2. Editor og simulator for NC-programmer til Mazak Integrex (SmoothAi), DMG Mori NTX, Fanuc dreiebenk med C/Y og Mazak QuickTurn. Brukeren er maskinist.

## Arbeidsregler
- Svar alltid på norsk. Kommentarer i koden og tekst i grensesnittet er også på norsk.
- Feilsøk hele programmet og prosjektet før hver bygging, ikke bare det som er endret: `tests/kjor.sh alt`.
- Brukerens egne NC-programmer og modeller skal aldri inn i git eller i kildekodepakker. De ligger i `testdata/privat/`, som git ignorerer.
- Bruk verktøyinformasjonen i programkommentarene. Mål brukeren har satt, går foran.
- Ta bare ideer fra GPL-prosjekter (CAMotics, BlenderCAM). All kode skrives selv.
- Ny versjon: oppdater «Om» i `src/ui/app_dialogs.cpp`, `res/chiphappens.manifest` og `README.md` («Nytt i …»), kjør testene, og så `./build-release.sh X.Y.Z`. Minn brukeren på revisjonsdokumentet («ChipHappens – revisjonshistorikk»).
- Når en ny versjon er ferdig og alle testene er bestått, legges den ut på GitHub uten å spørre (bestemt av Daniel 29.12.2026): flett pull requesten for versjonen inn i `main`, og lag utgivelsen `vX.Y.Z` fra `main` med pakkene, norsk tekst og SHA-256 som i tidligere utgivelser. Repoet er offentlig, så se etter private filer og navn først. Si fra i tråden når den er ute.
- Si fra når noe er anslått eller ikke prøvd. Se på bilder av simuleringen før du sier at den er riktig, og finn årsaken når noe ser rart ut.

## Mapper
- `cpp/` – programmet (C++17, Dear ImGui, GLFW, OpenGL 3.3). Alt arbeid skjer her.
- `app/`, `test/` – JavaScript-versjonen 1.5.3. `app/engine.js` er fasit for motoren; ikke endre den.
- `desktop/` – gammelt Electron-skall, ikke i bruk.
- `docs/wiki/` – kilden til wikien på GitHub, én side per funksjon. Endres her, ikke på nettsiden, og legges ut med `docs/wiki/publiser.sh` etter fletting til `main`.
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
- `src/engine/xform.*` – endring av kode (flytt, speil, roter, skaler, R til I/J/K, G90/G91). Nye regler i motoren som JS-versjonen ikke har, står bak `!opt.legacyTime`.
- `src/ui/checks.*` – spindelretning mot verktøy. `calc.h` – formlene i kalkulatoren. `measure.*` – måling og flate til linje.
- `src/ui/fixture.*` – kjoks og bakker (`placeChuck`), treff i `Runner`. Anslåtte holdermål gir merknad (`fixEst`), ikke feil (`fixHits`).
- `src/ui/loads.*` – belastning per steg ut fra fjernet volum og `SolidRun::cut` (så langt av steget som skar). `Prim::s0/s1/dir` sier hvor på steget en form ligger. Uten dem blir sidesteget for lite når steget starter i luft.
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
- Programindeksen i motoren huskes per `Doc` id og `ver`: tester må gi hver `Doc` sin egen `ver`.
- `Step.dt` er i minutter.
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
- Kjoks og bakker har typiske mål (Kitagawa B-200 og katalogbakker), ikke målt på brukerens maskin. Fresehode og revolver er ikke med i kollisjonskontrollen.
- Skjæredata i kalkulatoren (kc med mer) er typiske verdier.
- STEP: filer med bare ferdige trekanter (AP242 «tessellated») kan ikke åpnes. Kanter som bare er gitt som PCURVE, og COMPOSITE-/avgrensede flater, leses ikke; antallet vises i modellvinduet.
