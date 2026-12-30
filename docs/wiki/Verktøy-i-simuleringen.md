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

Mål som ikke er oppgitt, anslås. Et treff med anslåtte mål gir bare en merknad. Skriv inn **Holderdiameter** (eller **Skaftbredde**) og **Utstikk** når du vil ha en ordentlig kontroll. For roterende verktøy viser vinduet hvor langt verktøyet må stikke ut for at holderen skal gå klar.

## Stikkstål

Kontroller **Bredde** og **Programmert punkt**, altså hvilket hjørne nullpunktet er satt til. Programmet prøver å finne dem ut fra resten av bearbeidingen. Har du en CAD-modell, kan du også bruke **Finn mål på stikkstål fra modellen**.

## Skjærvinkel mot holder

Står holderen på B45, er skjæret ofte vridd i holderen så det likevel står rett på emnet. Skriv vinkelen mellom grunnholderen (verktøyaksen) og skjæret i **Skjærvinkel mot holder**. Feltet finnes for stikkstål, gjengestål og dreiestål.

| Vinkel | Betydning |
|---|---|
| 0 | Skjæret peker rett fram i holderen |
| 45 | Skjæret er vridd 45°, og står rett på emnet med B45 |
| 90 | Skjæret står på tvers av holderen |

- På **dreiestål** gjelder vinkelen midtlinjen på platen: 0 for en nøytral holder, 45 for PCLNR. Den erstatter innstillingsvinkelen κ, som gjelder når holderen står rett.
- **Skjæret er vridd** velger side. **Automatisk** tar den siden som passer med banen. Velg selv hvis skjæret havner på feil side.
- Linjen under viser hvilken vinkel holderen og skjæret får, målt fra Z. Vinkelen følger holderen, så samme verktøy blir riktig også når B endres.
- **Tomt felt:** vinkelen finnes fra banen. Det er et anslag, så kontroller den mot verktøyet i maskinen.

## G41/G42

**Banen ved G41/G42** sier om programmet beskriver konturen, eller om banen er fresens senter og G41/G42 bare brukes til slitasje. **Automatisk** avgjør det ut fra innkjøringene.

## Kommentarer programmet forstår

Norske og engelske ord virker, uansett språk.

| Kommentar | Leses som |
|---|---|
| `CNMG 120408` | Dreiestål, 80°, neseradius 0,8 |
| `PCLNR 2525M12` | Holder med vinkel 95° og 25 mm skaft |
| `A25R-SCLCR 09` | Borestang Ø25 |
| `MGMN 300` | Stikkstål, bredde 3 |
| `D16 R1` eller `PINNEFRES D16 R1` | Pinnefres Ø16 med hjørneradius 1 |
| `BOR D8`, `BOR D8 HM` | Bor Ø8 med 118° eller 140° spiss |
| `Z4` eller `4F` | Antall skjær |
| `LH` eller `VENSTRE` | Venstreskjærende |
