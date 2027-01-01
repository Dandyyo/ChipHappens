# Verktøy i simuleringen

**Norsk** · [English](Tools-in-the-simulation.md)

**Plott → Verktøy …** eller **Verktøy og tid → Verktøy i simulering**

Verktøymålene leses fra kommentarene ved verktøyskiftet. Her ser du hva programmet har funnet, og kan rette det.

![Verktøyvinduet](bilder/verktoy.png)

## Lese listen

| Kolonne | Betydning |
|---|---|
| Kilde | **kommentar**: lest fra programmet. **program**: funnet ut fra bevegelsene. **valgt**: du har satt det selv. **gjettet** eller **ukjent**: bør rettes. |
| cm³ | Hvor mye verktøyet tar bort |
| Luft | Hvor mye av matetiden verktøyet går uten å skjære |

Dobbeltklikk på en rad for å gå til verktøyskiftet.

## Rette et verktøy

1. Velg verktøyet i listen.
2. Endre målene til høyre, eller trykk **Bytt fra katalogen …** og søk, for eksempel `dnmg 08` eller `torus 16`. Katalogen har 339 verktøy.
3. Emnet regnes ut på nytt med en gang.

Mål du setter selv, går foran kommentaren og huskes for samme verktøynavn og kommentar.

- **Bruk kommentaren** går tilbake til det som står i programmet.
- **Bruk på like** bruker målene på alle verktøy med samme kommentar.
- **Lagre i mine verktøy …** legger verktøyet i katalogen.
- **Nullstill alle** fjerner valgene dine for alle verktøyene i programmet.

## Holder og utstikk

Mål som ikke er oppgitt, anslås. Et treff med anslåtte mål gir bare en merknad. Har et dreieverktøy ingen mating i programmet, er det bare spissen som kontrolleres i ilgang. Skriv inn **Holderdiameter** (eller **Skaftbredde**) og **Utstikk** når du vil ha en ordentlig kontroll. For roterende verktøy viser vinduet hvor langt verktøyet må stikke ut for at holderen skal gå klar.

## Stikkstål

Kontroller **Bredde** og **Programmert punkt**, altså hvilket hjørne nullpunktet er satt til. Programmet prøver å finne dem ut fra resten av bearbeidingen. Har du en CAD-modell, kan du også bruke **Finn mål på stikkstål fra modellen**.

## Dreieholder

Velg holderen under **Holder**, så settes plateform, hjørne og vinkel under ett. Du kan også skrive tallene selv i **Innstillingsvinkel κ**, **κ gjelder** og **Hjørne**.

| Holder | Vinkel | Brukes til | Hjørne |
|---|---|---|---|
| PCLNR, PWLNR | 95° | Lengdedreiing og planing | 80° |
| DCRNR | 75° | Utvendig lengdedreiing | 100° |
| DCKNR | 75° | Planing | 100° |
| A..-PCKNR (borestang) | 75° | Innvendig lengdedreiing | 100° |
| DSRNR, DSKNR | 75° | Lengdedreiing og planing | 90° |
| PDJNR, SVJBR | 93° | Kopidreiing | 55°, 35° |
| SVVBN | 72,5° | Nøytral | 35° |
| SVPBR, SVPCR | 117,5° | Kopidreiing nedover | 35° |
| DCMNN | 50° | Nøytral | 80° |
| PTFNR, STFCR | 91° | Planing på firkantskaft, lengdedreiing på borestang | 60° |
| A..-SDQCR (borestang) | 107,5° | Innvendig | 55° |

- En CNMG-plate har to hjørner på 80° og to på 100°. 75°-holderne skjærer med **100°-hjørnet**.
- **κ gjelder** sier om vinkelen måles fra matingen langs Z (**Lengdedreiing**) eller langs X (**Planing**).
- Står holderen på skrå med B-aksen, settes **Skjærvinkel mot holder** i stedet for κ, så vinkelen følger holderen.
- En 75°-holder lager ikke en skulder på 90°. Programmet varsler når platen ikke går klar av konturen.

## Programmert punkt på dreiestål

**Programmert punkt** sier hvor på skjæret verktøyet er målt. Valget finnes for dreiestål, både utvendig, innvendig og ved planing.

| Valg | Betydning |
|---|---|
| Tupp | Der tangentene til neseradien langs X og Z møtes. |
| Krysningspunkt | Der linjene som tangerer hele skjæret i X og Z møtes. Slik blir det når du taster skjæret i X og Z. |

Med innstillingsvinkel over 90° er de to punktene like. Under 90° ligger det neste hjørnet på platen ytterst i materetningen. Med CNMG 120408 ligger krysningspunktet 2,917 mm fra tuppen: i Z på DCRNR og borestangen PCKNR, og i X (radius) på DCKNR. Tegningen viser linjene, og teksten under feltet viser avstanden. **Innskrevet sirkel** må være fylt ut, ellers er punktet et anslag.

Velg det som er brukt når verktøyet ble målt, ellers blir målene i simuleringen feil med den avstanden.

## Skjærvinkel mot holder

Står holderen på B45, er skjæret ofte vridd i holderen så det likevel står rett på emnet. Skriv vinkelen mellom grunnholderen (verktøyaksen) og skjæret i **Skjærvinkel mot holder**. Feltet finnes for stikkstål, gjengestål og dreiestål.

| Vinkel | Betydning |
|---|---|
| 0 | Skjæret peker rett fram i holderen |
| 45 | Skjæret er vridd 45°, og står rett på emnet med B45 |
| 90 | Skjæret står på tvers av holderen |

- På **dreiestål** gjelder vinkelen midtlinjen på platen: 0 for en nøytral holder, 45 for PCLNR, 35 for DCRNR og 55 for DCKNR. Den erstatter innstillingsvinkelen κ, som gjelder når holderen står rett.
- **Skjæret er vridd** velger side. **Automatisk** tar den siden som passer med banen. Velg selv hvis skjæret havner på feil side.
- Linjen under viser hvilken vinkel holderen og skjæret får, målt fra Z. Vinkelen følger holderen, så samme verktøy blir riktig også når B endres.
- **Tomt felt:** vinkelen finnes fra banen. Det er et anslag, så kontroller den mot verktøyet i maskinen.

## G41/G42

**Banen ved G41/G42** sier om programmet beskriver konturen, eller om banen er fresens senter og G41/G42 bare brukes til slitasje. **Automatisk** avgjør det ut fra innkjøringene.

Med bevegelse i G40-blokken går verktøyet rett fra korrigert til programmert punkt. Står G40 alene, viser simuleringen bevegelsen først i neste blokk. Manualen for eldre Mazak-styringer (Matrix) sier at maskinen da går inn til det programmerte punktet med en gang, så kontroller det på maskinen.

## Kommentarer programmet forstår

Norske og engelske ord virker, uansett språk.

| Kommentar | Leses som |
|---|---|
| `CNMG 120408` | Dreiestål, 80°, neseradius 0,8 |
| `PCLNR 2525M12` | Holder med vinkel 95° og 25 mm skaft |
| `DCRNR 2525M12` | Holder 75° for lengdedreiing, 100°-hjørnet |
| `DCKNR 2525M12` | Holder 75° for planing, 100°-hjørnet |
| `A25R-SCLCR 09` | Borestang Ø25 |
| `MGMN 300` | Stikkstål, bredde 3 |
| `SPORSTAL B=4 R=0.4` | Stikkstål, bredde 4, radius 0,4 |
| `KAPPSTAL 3MM` | Stikkstål, bredde 3 |
| `SRDCN 2525M10` | Rund plate Ø10 |
| `16ER 1.5 ISO` | Gjengestål, 60° |
| `D16 R1`, `D16R1` eller `PINNEFRES 16MM R1` | Pinnefres Ø16 med hjørneradius 1. `CR=1` leses også. |
| `SKIVEFRES D63X4` | Skivefres Ø63, bredde 4 |
| `GJENGEFRES M8` | Anslått til Ø6,4, og bør rettes |
| `BOR D8`, `BOR D8 HM` | Bor Ø8 med 118° eller 140° spiss |
| `DRILL DIA 8.5` | Bor Ø8,5. `BOR 8.5` leses også, men merkes som gjettet. |
| `880-D2500L25-03` | Bor Ø25 med flat bunn |
| `Z4` eller `4F` | Antall skjær |
| `LH` eller `VENSTRE` | Venstreskjærende |

- Verktøyordet går foran ord for hva verktøyet brukes til: `BOR D10.2 GJENGE M12` er et bor.
- Holderkoder kan skrives uten mellomrom, som `PCLNR2525M12`.
- H- og D-nummer for korreksjon regnes ikke som mål når diameteren også står der.
- Står det bare en diameter på et dreieverktøy, som `SLETT Ø35H7`, gjelder den delen og ikke verktøyet.
- Måleprobe, stopp, stangtrekker og roterende senterspiss leses ikke som bor eller fres. Går de med mating inn i emnet mens det dreies, tas likevel noe av emnet bort.
- Har programmet en verktøyliste øverst, slik CAM-systemer skriver den, leses den når hver linje begynner med T-nummeret.
