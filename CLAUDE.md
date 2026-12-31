# ChipHappens

Het NC Editor til og med 2.6.2. Editor og simulator for NC-programmer til Mazak Integrex (SmoothAi), DMG Mori NTX, Fanuc dreiebenk med C/Y og Mazak QuickTurn. Brukeren er maskinist.

## Arbeidsregler
- Svar alltid på norsk. Kommentarer i koden er også på norsk. Grensesnittet er på norsk og engelsk: norsk står i koden, engelsk i `cpp/data/en.json`. `README.md` er på engelsk, `cpp/README.md` og utgivelsesteksten på norsk, og wikien på begge språk (bestemt av Daniel 29.12.2026).
- Feilsøk hele programmet og prosjektet før hver bygging, ikke bare det som er endret: `tests/kjor.sh alt`.
- Brukerens egne NC-programmer og modeller skal aldri inn i git eller i kildekodepakker. De ligger i `testdata/privat/`, som git ignorerer.
- Bruk verktøyinformasjonen i programkommentarene. Mål brukeren har satt, går foran.
- Ta bare ideer fra GPL-prosjekter (CAMotics, BlenderCAM). All kode skrives selv.
- Ny versjon: skriv nummeret i `cpp/VERSJON` («Om» og Windows-manifestet følger den) og «## Nytt i X.Y.Z» i `cpp/README.md` (én setning som ingress, så punktene). Se over «Prøvd» og «Vær oppmerksom på». Kjør `tests/kjor.sh alt`, lagre i git, og så `./build-release.sh`. Den lager pakkene, samlepakken og `ut/utgivelsestekst.md` med SHA-256. Minn brukeren på revisjonsdokumentet («ChipHappens – revisjonshistorikk»).
- Når en ny versjon er ferdig og alle testene er bestått, legges den ut på GitHub uten å spørre (bestemt av Daniel 29.12.2026): flett pull requesten for versjonen inn i `main`, og lag utgivelsen `vX.Y.Z` fra `main` med pakkene, norsk tekst og SHA-256 som i tidligere utgivelser. Repoet er offentlig, så se etter private filer og navn først. Si fra i tråden når den er ute.
- Skyøkter får ikke lage utgivelser eller skrive til wikien (HTTP 403). Flett pull requesten, legg pakkene i `~/nc-editor/ut` på maskinen til Daniel, og lag utgivelsen (utkast, kontroll av SHA-256, publisering) og kjør `docs/wiki/publiser.sh` derfra med en fjernøkt. Slik er alle utgivelsene fra 2.7.0 lagt ut.
- Si fra når noe er anslått eller ikke prøvd. Se på bilder av simuleringen før du sier at den er riktig, og finn årsaken når noe ser rart ut.

## Mapper
- `cpp/` – programmet (C++17, Dear ImGui, GLFW, OpenGL 3.3). Alt arbeid skjer her.
- `app/`, `test/` – JavaScript-versjonen 1.5.3. `app/engine.js` er fasit for motoren; ikke endre den.
- `desktop/` – gammelt Electron-skall, ikke i bruk.
- `docs/wiki/` – kilden til wikien på GitHub, én side per funksjon på hvert språk (`Måling.md` og `Measuring.md`, `Home.md` er den engelske forsiden og `Forsiden.md` den norske). Begge språkene endres samtidig. Endres her, ikke på nettsiden, og legges ut med `docs/wiki/publiser.sh` etter fletting til `main`.
- `testdata/privat/` – `integrex-test.eia` og `Test.STEP` (eller `Test.stl`). Mangler de, hopper testene over dem.

## Kommandoer (kjøres i `cpp/`)
```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && ninja -C build
tests/kjor.sh            # «rask»: motor mot JS, eksempler, håndregnede tester, STEP (under ett minutt)
tests/kjor.sh alt        # alt, før hver bygging av ny versjon (rundt 10 min på fire kjerner)
tests/kjor.sh kjoks gui-okt   # bare tester med dette i navnet. --feilet: bare de som feilet sist. --liste: alle
tests/kjor.sh privat     # testprogrammet mot CAD-modellen
tests/kjor.sh fuzz       # ASan/UBSan; N=36 gir flere tilfeller
tests/kjor.sh gui        # skriptet GUI med ASan
tests/kjor.sh windows    # bygger exe-filen og prøver den i Wine
./build-windows.sh       # chiphappens.exe med MinGW-w64
./build-linux.sh         # med Zig mot glibc 2.28
./build-release.sh       # alle pakkene i ut/, versjonen fra VERSJON
```
Kjør `cmake .` på nytt i byggemappen når det kommer nye filer (GLOB). Etter endring i `fonts/` eller `data/`: `python3 tools/embed.py`.
Skriptet GUI: `build/chiphappens --test skript.txt`. Kommandoene står i `src/ui/main.cpp` (`open`, `guess`, `matsim 1`, `pos N`, `yaw a b`, `zoom k`, `plotshot fil`, `shot fil`, `wait bilder` …). `ro` venter til alt arbeid i bakgrunnen er ferdig; bruk den før et bilde eller en kontroll. `wait` teller bare bilder. `=== ny start` i en fil i `tests/gui` starter programmet på nytt med samme innstillinger.

## Oppskrifter
Kjør bare testen det gjelder underveis, og `alt` til slutt.
- **Ny maskin:** én oppføring i `table()` i `src/engine/machines.cpp` (feltene er forklart i `machines.h`), en regel i `detect()` i `index.cpp`, et eksempel under `samples` og en gruppe med maskinens `ref` i overskriften under `ref` i `data/data.json`, så `python3 tools/embed.py`. Menyer, tidsmodell, kontroller, oppslag og snutter følger tabellen. `tests/kjor.sh maskiner` sier hva som mangler. Skill aldri maskiner med `ctl == "…"` i koden: legg til en egenskap i `MachineDef`.
- **Ny M-kode som gjelder en maskin** (spindel, C-akse, ventekode): tabellen i `machines.cpp`.
- **Ny G-kode:** `gcodes()` i `machine.cpp` (kodene er ganget med 10: G43.4 = 434), kontroll i `analyze.cpp`, forklaring i `data/data.json`. Regler JavaScript-versjonen ikke har, står bak `!opt.legacyTime`. Prøv i `tests/verktoy/nytt.cpp`.
- **Ny innstilling:** felt i `Settings` (`src/ui/settings.h`) og én linje i `fields()` i `settings.cpp`. Påvirker den simuleringen, må den også inn i `simOpt()` og nøkkelen i `refresh()`. `tests/kjor.sh innstillinger`.
- **Nytt felt i tidsmodellen:** `TimeCfg` og `TIME_FIELDS` (`timing.*`). Dialog, lagring og `nccli --set` følger listen.
- **Ny verktøytype:** `ToolDef::Kind`, `toolDefFromText`, `toolProfile`, `toolBody` og katalogen i `tools.cpp`, formen i `toolmesh.cpp`.
- **Ny test uten vindu:** `tests/verktoy/navn.cpp` og en linje i `enkle` i `tests/kjor.py`. **Test av vinduet:** `tests/gui/navn.txt`. Kommandoer som `dirtyis`, `lineis`, `measis`, `probhas` og `msgis` skriver AVVIK når noe er feil, og da feiler testen.
- **Ny fil i `src/ui` uten ImGui:** legg den i listen `SOLID` i `CMakeLists.txt`, så kan den prøves uten vindu.

- **Ny eller endret tekst i grensesnittet:** `tr("norsk")` i koden, `N_("norsk")` i tabeller som lages før språket er valgt (og `tr()` der de vises), `trList("a\0b\0")` til `ImGui::Combo`, `trc("ord|sammenheng", "ord")` når samme ord har to betydninger. Legg engelsken i `data/en.json`, og kjør `python3 tools/embed.py` og `tests/kjor.sh sprak`, som sier fra om det som mangler. `OpenPopup` og `BeginPopup` må få samme oversatte tittel. Nøkler som lagres (`Item::sub`, `sev`), skal ikke oversettes.
- **Nye skjermbilder:** `python3 tools/skjermbilder.py en` (eller `nb`) `[navn]`. Se på dem før de legges inn.

## Arkitektur
- `src/engine/machines.*` – tabellen over maskiner. `mill`, `lathe` og `mazt` finnes bare i testene mot JavaScript.
- `src/engine/` – parser, Macro B, simulering til `Step`-liste, analyse, tidsmodell. Uten avhengigheter.
  - `Step.t`: 0 ilgang, 1 mating, 2/3 bue, 4 gjenge. `ref` = G28/G30/G53. `v` er verktøyaksen, `stepAxis()` når den svinger.
  - `inferAxes()` finner retningen til roterende verktøy på maskiner uten B-akse, ut fra bevegelsene.
- `src/ui/tri.*` – emnet: stråler langs X, Y og Z (tri-dexel) med eksakte ender og normaler, «dual contouring» i blokker på 32³ (`SolidMesher`). Fliser deles mellom sjekkpunkter og kopieres ved endring.
- `src/ui/solid.*` – program til former som tas bort (`Runner`), dreieplatens stilling, holdere, treff, `guessStock`, `fitGroove`.
- `src/ui/tools.*` – verktøy fra kommentarer, katalog, profiler og kropp. `refineTool` leser hele kommentarblokken.
- Skjæret mot holderen: `ToolDef::sa` (0–180, -1 = fra banen) og `saSide`, regnet i `makeTurnShape` fra holderaksen `TurnShape::base` til `dir`. `turnOps` deler operasjonen når B endres. `skjaervinkel.cpp` prøver det.
- Dreieholdere: tabellen `turnHolders()` i `tools.cpp` (κ, plateform, hjørne, planing, borestang). C-plater skjærer med 100°-hjørnet på 75°-holdere (`ToolDef::ang` = 100). `ToolDef::face`: κ måles fra X-matingen. `ref = CROSS`: programmert i krysningspunktet mellom linjene som tangerer hele skjæret i X og Z (bekreftet av Daniel 31.12.2026), regnet i `insertPoly`. Ved G41/G42 regner styringen fra tuppen likevel (`TurnShape::tz/tr`). `holdere.cpp` prøver det.
- `src/ui/cutsim.*` – G41/G42. `model.*` – CAD-modell, avvik og tilpasning. `toolmesh.*` – 3D-verktøy. `plot.*` – OpenGL.
- `src/engine/xform.*` – endring av kode (flytt, speil, roter, skaler, R til I/J/K, G90/G91). Nye regler i motoren som JS-versjonen ikke har, står bak `!opt.legacyTime`.
- `src/ui/checks.*` – spindelretning mot verktøy. `calc.h` – formlene i kalkulatoren. `measure.*` – måling og flate til linje.
- `src/ui/fixture.*` – kjoks og bakker (`placeChuck`), treff i `Runner`. `FixGeo::jaws` har én post per bakke; `inside()` (fres), `prof` (dreiing) og `chuckMesh()` må beskrive samme form, og `kjoks.cpp` kontrollerer det. Anslåtte holdermål gir merknad (`fixEst`), ikke feil (`fixHits`).
- `src/ui/loads.*` – belastning per steg ut fra fjernet volum og `SolidRun::cut` (så langt av steget som skar). `Prim::s0/s1/dir` sier hvor på steget en form ligger. Uten dem blir sidesteget for lite når steget starter i luft.
- `src/ui/step.*` – STEP-leser uten bibliotek: teksten tolkes ved behov, hver kant deles i punkter én gang, og hver flate trianguleres i (u, v) med `cdt.*` (heltall, eksakt). Avvik høyst 0,005 mm. `NC_STEP_LOGG=1` skriver flater som ikke kunne leses.
- `src/engine/i18n.*` – språket. `i18n::en` sier om engelsk er valgt, `i18n::comments` oversetter kommentarene i eksempler og snutter. `App::setLang` bytter mens programmet går.
- `src/ui/background.h` – alle bakgrunnstråder går gjennom `bg::start`/`bg::each`/`bg::parallel`, som fanger unntak (tomt minne) i stedet for å la dem stoppe programmet. Bruk aldri `std::thread` direkte til nytt arbeid. `bgfail`/`bgcheck` i skriptet GUI prøver feilene.
- `src/ui/settings.*` – innstillinger, emne og modell til og fra JSON. `textdoc.*` – teksten med angre og «ulagret». `files.*` – lesing og trygg lagring.
- `src/ui/app_*.cpp` – vinduer, bånd og innstillinger.

## Lært underveis
- Innstillingene lå i `~/.config/nc-editor` og `%APPDATA%\NC Editor` før navnebyttet. `files::configDir()` kopierer dem ved første start; ikke fjern det.
- Integrex: G94/G95 er mating per minutt/omdreining, G98/G99 returnivå. Tall uten desimalpunkt er mm. `G10.9 X0/X1` er radius/diameter.
- G41/G42 regnes i planet på tvers av **verktøyaksen**, ikke i XY. Med vippet plan (G68) ga XY hull som ble to radier for store.
- Om G41 betyr kontur eller bare slitasje, avgjøres av innkjøringene i hele programmet. I testprogrammet er banen konturen.
- G41/G42: en blokk som gjentar samme punkt, får ikke eget punkt i `compensate()` (hjørnet regnes mellom naboene), men steget må likevel få bane (`still`), ellers faller naboen tilbake til programmert bane. `g40.cpp` prøver det. G40 alene på en blokk vises uten bevegelsen inn til programmert punkt, som Matrix-manualen beskriver (side 13-35); ikke kontrollert på SmoothAi.
- G43.4: koordinatene følger ikke delen som standard på Integrex (`tcpT=false`); bekreftet med testdelen.
- Stikkstål kan være programmert i midten, ytre eller indre hjørne. `inferGrooves()` finner hjørnet når midten ville ha fjernet en hel flate som dreies ferdig etterpå, og bredden når sporet er grovstukket og slettet med hvert sitt stål (likt sletterom på veggene og i bunnen). Er svaret flertydig, endres ingenting. På testdelen: T12 3,00 ytre, T13 4,00 ytre, T14 2,39 indre, likt med CAD-tilpasningen.
- Avstanden mellom spindlenes nullpunkt er lengden på den ferdige delen (51,0 mm på testdelen). `guessStock` gir bare en øvre grense når overføringsmakroen mangler.
- Fres uten oppgitt skjærlengde regnes å skjære i hele utstikket.
- Treff med anslåtte holdermål er merknader, ikke feil.
- STEP: løse flater ved siden av et legeme er måleplan og hjelpegeometri og tas ikke med. Noen systemer (OpenCASCADE) skriver kantløkkene baklengs på enkelte torusflater; `findTurned` retter det ut fra naboflatene.
- Programindeksen i motoren huskes per `Doc` id og `ver`: tester må gi hver `Doc` sin egen `ver`.
- `Step.dt` er i minutter.
- Bruk `SimResult::gen` eller en teller i nøkler for mellomlagring, aldri en peker: en ny simulering kan få samme adresse som den gamle.
- Spør aldri disken i tegningen av et vindu. En nettverksmappe som er borte, kan bruke et halvt minutt. Se `diskStat` i `app_ribbon.cpp`.
- Wine stopper ved start med enkelte miljøvariabler satt. `tests/kjor.py` starter det derfor med tomt miljø (`env -i`).
- Zig slår av grensesjekkene i libc++ på to steder (`_LIBCPP_HARDENING_MODE` og `_LIBCPP_ASSERTION_SEMANTIC_DEFAULT`); begge må settes. `nccli --grensetest` skal krasje, og byggeskriptene kontrollerer det.

## Fasit
- Motor: alle tilfeller like JavaScript. Tid for testprogrammet: 1:18:02 (maskinen: 1 t 18 min).
- Testdelen mot CAD: 399,2 cm³ mot 400,57, 87 % innenfor 0,1 mm, 0 ilgangstreff. Resten er forskjeller mellom program og modell: Ø165,2/165,0 (op. 84), Ø22,4/22,0 (op. 38), R22,625/22,5 (T58), gjenger og gravering.
- Åpne deler (nc2sc, NIST smstestbed) er brukt tidligere og ligger ikke her: https://github.com/mkinney/nc2sc og https://github.com/usnistgov/smstestbed

## Åpent
- Windows-versjonen er prøvd i Wine, men ikke på ekte Windows.
- G20 (tommer): banen blir riktig, men emne, verktøy, grenser og tid regnes i mm. Programmet varsler.
- STL-eksporten er stor (rundt 100 MB for testdelen) fordi plane flater ikke slås sammen.
- Gjengefres tar hele ytterdiameteren som en sylinder, uten gjengeform.
- Tidsmodellen er kalibrert bare for Integrex.
- Kjoks og bakker har typiske mål (Kitagawa B-200 og katalogbakker), ikke målt på brukerens maskin. Fresehode og revolver er ikke med i kollisjonskontrollen.
- Skjæredata i kalkulatoren (kc med mer) er typiske verdier.
- STEP: filer med bare ferdige trekanter (AP242 «tessellated») kan ikke åpnes. Kanter som bare er gitt som PCURVE, og COMPOSITE-/avgrensede flater, leses ikke; antallet vises i modellvinduet.
