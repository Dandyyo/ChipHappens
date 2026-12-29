# Innstillinger

**Norsk** · [English](Settings.md)

**Vis → Innstillinger**

![Innstillinger](bilder/innst.png)

## Generelt

| Innstilling | Betydning |
|---|---|
| Språk / Language | Norsk eller engelsk. Hele programmet bytter når du trykker **Lagre**. NC-programmene dine endres ikke. |
| Maskin når programmet ikke avslører den | Brukes når maskinen ikke kan finnes ut fra koden |
| Tall uten desimalpunkt | Om `X100` er 100 mm eller 0,100 mm. Velg det samme som på maskinen. Påvirker plottet, ikke koden. |
| Hopp over blokker med / | Om linjer med blokkhopp skal kjøres i simuleringen |
| G43.4 på Integrex: koordinatene følger delen | Slå på hvis parameter F85 bit 2 er 0 |
| Referansepunkt X, Y og Z | Maskinens nullpunkt sett fra delens nullpunkt. Brukes for G28, G30 og G53. |
| Bakdokke på QuickTurn | M-kodene for bakdokken fram og tilbake |
| Egne makrokoder | Koder som kaller makroer, for eksempel `G100=9010, M6=9001` |

## Utseende

Tema, skriftstørrelse, størrelse på hele vinduet, og linjeskift i nye filer.

## Tidsberegning

Ilgang, akselerasjon, verktøyskifte og andre tider for hver maskin. Se [Tidsrapport](Tidsrapport.md).

## Hvor lagres det?

| System | Mappe |
|---|---|
| Windows | `%APPDATA%\ChipHappens` |
| Linux | `~/.config/chiphappens` |

Mappen har også økten, jobbinfo og historikken. Ta kopi av den hvis du bytter maskin.
