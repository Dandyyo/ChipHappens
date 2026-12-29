<div align="center">

<img src="cpp/res/chiphappens.png" width="88" alt="">

# ChipHappens

**Skriv, kontroller og simuler NC-programmer før de går i maskinen.**

For Mazak Integrex, DMG Mori NTX, Fanuc dreiebenk og Mazak QuickTurn. Én fil uten installasjon, for Windows og Linux.

[Bruksanvisning](https://github.com/Dandyyo/ChipHappens/wiki) · [Funksjoner](#funksjoner) · [Maskiner](#maskiner) · [Kom i gang](#kom-i-gang) · [Hurtigtaster](#hurtigtaster) · [Nøyaktighet](#nøyaktighet) · [Utvikling](#utvikling) · [Nytt i hver versjon](cpp/README.md)

</div>

![Hovedvinduet: programmet til venstre, og 3D-simulering av en pinnefres som freser en skrå flate](docs/bilder/hovedvindu.png)

ChipHappens regner ut programmet blokk for blokk, med Macro B, underprogrammer, sykluser og vippet plan. Deretter fjerner det materiale fra et solid emne mens du spiller av. Du ser hva hvert verktøy gjør, hvor lang tid det tar, og hvor noe er galt.

## Funksjoner

Hver funksjon er forklart i [bruksanvisningen](https://github.com/Dandyyo/ChipHappens/wiki), med bilder og steg for steg.

### Simulering i 3D

- Dreiing, fresing, boring og gjenging på **[samme emne](https://github.com/Dandyyo/ChipHappens/wiki/Emne-og-solid-simulering)**, også når delen flyttes til spindel 2.
- [Verktøyene](https://github.com/Dandyyo/ChipHappens/wiki/Verktøy-i-simuleringen) leses fra **kommentarene i programmet** (`CNMG 120408`, `PCLNR 2525M12`, `D16 R1`). De kan justeres eller byttes mot et av 339 i katalogen.
- Varsler om **ilgang gjennom materialet**, og om hals, skaft og holder som treffer når målene er oppgitt.
- [Avspillingen](https://github.com/Dandyyo/ChipHappens/wiki/Plott-og-avspilling) kan stoppe ved stoppunkt, M0/M1, verktøyskifte, endegrense, ilgang i emnet eller treff i kjoksen. Feil og advarsler er merket på avspillingslinjen.
- Snitt, farge etter verktøy, skjærkompensert bane (G41/G42), avvirket volum og luftkutt per verktøy.
- Klikk på en flate på emnet, og markøren går til linjen som laget den.

<p align="center"><img src="docs/bilder/fire-visninger.png" width="620" alt="XY, 3D, ZX og YZ samtidig, med snitt og én farge per verktøy"></p>

### Måling, oppspenning og belastning

- **[Måling](https://github.com/Dandyyo/ChipHappens/wiki/Måling)** av avstand, diameter, vinkel og dybde på emnet og i banen. Pekeren fester seg til hjørner og kanter.
- **[Kjoks og bakker](https://github.com/Dandyyo/ChipHappens/wiki/Kjoks-og-bakker)** (8", 10", 12", 15" eller egne mål) på begge spindler, med kontroll mot verktøy og holder.
- **[Belastning](https://github.com/Dandyyo/ChipHappens/wiki/Belastning)** langs programmet: sponlykkelse, spontverrsnitt, avvirkning, sidesteg og dybde, med liste over topper.

![Kjoks med myke bakker rundt emnet](docs/wiki/bilder/kjoks.png)

### Kontroll før kjøring

- **[Kontroll](https://github.com/Dandyyo/ChipHappens/wiki/Kontroll-og-simuleringsrapport)** mens du skriver: skrivefeil, hopp, buer, manglende mating og desimalpunkt.
- Spindel som går feil vei for verktøyet, G96 uten turtallsgrense, S over maks, og H eller D som ikke passer til T.
- **[Endegrenser](https://github.com/Dandyyo/ChipHappens/wiki/Endegrenser)** for X, Y, Z, B og C, som slås av og på hver for seg.
- **Simuleringsrapport** som samler alle funn. Klikk på et funn for å gå til linjen.

### Sammenligning med CAD-modell

Åpne en **STEP**- eller **STL**-fil, så finner programmet plasseringen og [farger emnet etter avviket](https://github.com/Dandyyo/ChipHappens/wiki/Sammenligne-med-CAD-modell). Grønt er innenfor toleransen, blått er materiale igjen, og rødt er tatt for mye. Du kan gå rett til linjen som skar for dypt.

![Avvik fra modell: den skrå flaten er rød fordi den er frest for dypt](docs/bilder/avvik.png)

*I dette eksempelet er den skrå flaten med vilje frest 1 mm for dypt.*

### Makro-feilsøker

Gå gjennom [Macro B linje for linje](https://github.com/Dandyyo/ChipHappens/wiki/Makro-feilsøker), inn og ut av underprogrammer. Overvåk variabler og uttrykk, og stopp når en verdi endrer seg eller et vilkår blir sant.

![Makro-feilsøkeren med kallstakk og overvåkede variabler](docs/bilder/feilsoker.png)

### Redigering

- **[NC-assistent](https://github.com/Dandyyo/ChipHappens/wiki/NC-assistent)** som forklarer hvert ord på linjen, og **[syklusveiviser](https://github.com/Dandyyo/ChipHappens/wiki/Syklusveiviser)** for å fylle ut og endre sykluser.
- **[Flytt, speil, roter og skaler](https://github.com/Dandyyo/ChipHappens/wiki/Endre-kode)** et utvalg av koden, bytt eller fjern adresser, og gjør om R til I/J/K og G90 til G91, begge veier.
- Omnummerering, endring av mange verdier samtidig, [kodesnutter](https://github.com/Dandyyo/ChipHappens/wiki/Kodesnutter) og bretting av operasjoner.
- [Bokmerker, navigator og søk i alle åpne filer](https://github.com/Dandyyo/ChipHappens/wiki/Finne-fram-i-programmet), og minikart ved siden av koden.
- **[Oppslag](https://github.com/Dandyyo/ChipHappens/wiki/Oppslag)** i G- og M-koder, Macro B og variabler for maskinen du har valgt.
- **[To programmer side om side](https://github.com/Dandyyo/ChipHappens/wiki/Sammenligne-programmer)**, med forskjellene merket og kopiering begge veier.
- **[Historikk](https://github.com/Dandyyo/ChipHappens/wiki/Filer-historikk-og-jobbinfo):** hver lagring tas vare på, så du kan gå tilbake til en tidligere versjon.

![To revisjoner av samme program side om side, med forskjellene merket](docs/bilder/sammenlign.png)

### Skjæredata, tid og overføring

- **[Kalkulator](https://github.com/Dandyyo/ChipHappens/wiki/Kalkulator)** for turtall, mating, sponlykkelse, sidesteg, effekt og overflateruhet (Ra). Den kan hente tall fra programmet.
- **[Tidsrapport](https://github.com/Dandyyo/ChipHappens/wiki/Tidsrapport)** per verktøy, med akselerasjon, verktøyskifte og spindelstart.
- **[Tidslinje for to kanaler](https://github.com/Dandyyo/ChipHappens/wiki/To-kanaler)** som viser venting og flaskehals.
- **[Oppsettark](https://github.com/Dandyyo/ChipHappens/wiki/Oppsettark)** til utskrift med verktøyliste, nullpunkter, emne, tider og bilde av plottet.
- **[Overføring](https://github.com/Dandyyo/ChipHappens/wiki/Overføring-til-maskin)** via nettverksmappe eller minnepinne, med filnavn, linjeslutt og tegnsett per maskin.

## Maskiner

| Maskin | Eksempel du kan åpne |
|---|---|
| Mazak Integrex (SmoothAi, EIA) | [eksempel-integrex.eia](cpp/tests/eksempler/eksempel-integrex.eia) |
| DMG Mori NTX | [eksempel-ntx.nc](cpp/tests/eksempler/eksempel-ntx.nc) |
| Fanuc dreiebenk med C/Y | [eksempel-aksel.nc](cpp/tests/eksempler/eksempel-aksel.nc) |
| Mazak QuickTurn med C/Y og bakdokke | [eksempel-quickturn.nc](cpp/tests/eksempler/eksempel-quickturn.nc) |

Maskinen velges nederst i vinduet.

## Kom i gang

### Start programmet

| System | Fil | Slik gjør du |
|---|---|---|
| Windows | `ChipHappens-X.Y.Z-Windows.exe` | Dobbeltklikk. |
| Linux | `ChipHappens-X.Y.Z-Linux.AppImage` | `chmod +x` på filen, og start den. |
| Linux uten AppImage | `ChipHappens-X.Y.Z-Linux.tar.gz` | Pakk ut, og start `chiphappens`. |

Programmet krever OpenGL 3.3. Ferdige filer ligger under [utgivelser](../../releases), eller du kan [bygge dem selv](#utvikling). Til og med 2.6.2 het programmet NC Editor, og filene der begynner med `NC-Editor-`.

<details>
<summary>AppImage starter ikke?</summary>

AppImage trenger `libfuse2`. Uten den kan du starte slik:

```
./ChipHappens-X.Y.Z-Linux.AppImage --appimage-extract-and-run
```

</details>

### Din første simulering

1. Dra et NC-program inn i vinduet, eller trykk <kbd>Ctrl</kbd>+<kbd>O</kbd>.
2. Kontroller at riktig maskin er valgt nederst.
3. Åpne **Plott → Emne** og legg inn råemnet. **Foreslå fra programmet** gir et utgangspunkt; kontroller målene.
4. Kontroller at **Plott → Solid emne** er på, og trykk <kbd>F5</kbd> for å spille av.
5. Åpne **Plott → Simuleringsrapport** for å se alle funn. Klikk på et funn for å gå til linjen.

Mer hjelp finner du i [bruksanvisningen](https://github.com/Dandyyo/ChipHappens/wiki).

## Hurtigtaster

| Tast | Gjør |
|---|---|
| <kbd>F5</kbd> | Spill av / pause |
| <kbd>F10</kbd> / <kbd>Shift</kbd>+<kbd>F10</kbd> | Én blokk fram / tilbake |
| <kbd>F2</kbd> | NC-assistent for linjen |
| <kbd>F9</kbd> | Syklusveiviser |
| <kbd>F11</kbd> | Makro-feilsøker |
| <kbd>F7</kbd> / <kbd>Shift</kbd>+<kbd>F7</kbd> | Neste / forrige forskjell |
| <kbd>F12</kbd> | Gå til GOTO-mål, makro eller der variabelen settes |
| <kbd>Alt</kbd>+<kbd>↓</kbd> / <kbd>Alt</kbd>+<kbd>↑</kbd> | Neste / forrige verktøyskifte |
| <kbd>Ctrl</kbd>+<kbd>G</kbd> | Gå til linje, N, T, O eller tekst |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>F</kbd> | Søk i alle åpne programmer |
| <kbd>Ctrl</kbd>+<kbd>B</kbd> / <kbd>F8</kbd> | Bokmerke av/på / neste bokmerke |
| <kbd>Ctrl</kbd>+<kbd>J</kbd> | Sett inn kodesnutt |

Hele listen ligger under **Vis → Hurtigtaster** og i [wikien](https://github.com/Dandyyo/ChipHappens/wiki/Hurtigtaster).

## Nøyaktighet

**Tid:** et virkelig Integrex-program ble beregnet til 1:18:02. Maskinen brukte 1 t 18 min. Tidsmodellen er kalibrert mot dette programmet, og bare for Integrex. For de andre maskinene er tiden et anslag.

**Form:** andel av flatene som lå innenfor 0,1 mm av CAD-modellen, målt på åpne deler med versjon 2.3:

| Del | Innenfor 0,1 mm |
|---|---:|
| [NIST](https://github.com/usnistgov/smstestbed) 827-9999-904, side 1 | 100,0 % |
| NIST 827-9999-904, side 2 | 99,4 % |
| [nc2sc](https://github.com/mkinney/nc2sc) first-part | 99,9 % |
| nc2sc bracket | 100,0 % |
| nc2sc part4 (16 700 linjer) | 94,5 % |

Målingen gjelder flater sett ovenfra, uten punkter rett ved kanter.

> [!WARNING]
> Simuleringen erstatter ikke innkjøring på maskinen. Verktøymål som ikke står i programmet, blir anslått, og gjengefresing vises uten gjengeform. Kontroller emne, nullpunkt og verktøy før du kjører.

## Utvikling

Programmet er skrevet i C++17 med Dear ImGui, GLFW og OpenGL 3.3. På Ubuntu, Debian eller WSL:

```bash
./oppsett.sh                 # installerer det som trengs
cd cpp
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build
build/chiphappens tests/eksempler/eksempel-integrex.eia
```

| Kommando i `cpp/` | Gjør |
|---|---|
| `tests/kjor.sh` | Tester motor, eksempler, STEP-leser og avspilling (noen minutter) |
| `tests/kjor.sh alt` | Alle testene, også fuzzing og grensesnitt med minnesjekk |
| `./build-windows.sh` | Bygger `chiphappens.exe` fra Linux |
| `./build-linux.sh` | Bygger for Linux, også eldre distribusjoner |
| `./build-release.sh X.Y.Z` | Lager alle pakkene i `ut/` |

Motoren kan også brukes fra kommandolinjen. Dette skriver ut tiden per verktøy:

```bash
build/nccli --file tests/eksempler/eksempel-integrex.eia --tools
```

### Mapper

| Mappe | Innhold |
|---|---|
| [`cpp/`](cpp) | Programmet. Alt nytt arbeid skjer her. |
| [`cpp/src/engine/`](cpp/src/engine) | Tolking, Macro B, bevegelser, analyse og tidsmodell |
| [`cpp/src/ui/`](cpp/src/ui) | Grensesnitt, solid emne, verktøy og CAD-modeller |
| [`cpp/tests/`](cpp/tests) | Tester og eksempelprogrammer |
| [`docs/wiki/`](docs/wiki) | Kilden til wikien. `docs/wiki/publiser.sh` legger den ut. |
| [`app/`](app), [`test/`](test) | JavaScript-versjonen 1.5.3, som motoren testes mot |
| [`desktop/`](desktop) | Det gamle Electron-skallet, ikke i bruk ([README for 1.x](README-1.x.md)) |

> [!IMPORTANT]
> Egne NC-programmer og modeller skal ikke inn i git. Legg dem i `testdata/privat/`, som git ignorerer.

Arkitektur, arbeidsregler og kjente begrensninger står i [CLAUDE.md](CLAUDE.md).

## Lisens

ChipHappens er fri programvare under [GPL-3.0](LICENSE). Du kan bruke, endre og dele programmet. Deler du det videre, også i endret form, må kildekoden følge med under samme lisens. Programmet leveres uten garanti.

### Tredjepart

[Dear ImGui](https://github.com/ocornut/imgui), [GLFW](https://github.com/glfw/glfw), [nlohmann/json](https://github.com/nlohmann/json) og [portable-file-dialogs](https://github.com/samhocevar/portable-file-dialogs). Skriftene er Barlow og JetBrains Mono, og ikonene er fra Lucide. Disse har egne lisenser.
