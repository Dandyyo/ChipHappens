# Endre kode

**Norsk** · [English](Editing-code.md)

Funksjonene ligger under **NC-funksjoner**. Alt kan angres med <kbd>Ctrl</kbd>+<kbd>Z</kbd>.

## Omnummerere

**NC-funksjoner → Omnummerer**

1. Velg alle linjer, bare linjer som har N, eller bare verktøyskifter.
2. Skriv start og steg, og trykk **Omnummerer**.

`GOTO`, `M98 H`, `M99 P` og P/Q i G70–G73 rettes automatisk. Beregnede hopp, som `GOTO#1`, må du kontrollere selv.

**Fjern N** tar bort alle N-numre. Den gjør ingenting når programmet viser til N-numre i GOTO, M98 H, M99 P eller G70–G73.

## Endre mange verdier

**NC-funksjoner → Endre verdier**

1. Velg adressen, for eksempel Z eller F.
2. Velg **Legg til**, **Gang med** eller **Sett til**, og skriv verdien.
3. Velg hele programmet eller de merkede linjene.

Eksempel: for å senke matingen 20 %, velg F, **Gang med** og `0.8`. Linjer med variabler, G28, G53, G65, G10 og lignende røres ikke.

## Flytt, speil og roter

**NC-funksjoner → Flytt, speil og roter**, eller høyreklikk i editoren.

![Flytt, speil og roter kode](bilder/xform.png)

Merk linjene først hvis bare en del av programmet skal endres. Listen viser hver linje før og etter, og hvilke linjer som hoppes over. Ingenting endres før du trykker **Endre**.

| Valg | Gjør |
|---|---|
| Flytt | Legger en verdi til X, Y og Z. X legges til slik den er skrevet, altså i diameter når programmet bruker diameter. |
| Speil | Speiler om en verdi på X, Y eller Z. G2/G3 og G41/G42 byttes når speilingen ligger i arbeidsplanet. |
| Roter | Dreier om et senter. Positiv vinkel går samme vei som G3. |
| Skaler | Samme faktor på alle akser, eller én per akse. Mating og turtall endres ikke. |
| Bytt adresse / Fjern adresse | Bytter en bokstav, eller fjerner den. Kommentarer og makrouttrykk røres ikke. |
| R → I/J/K og I/J/K → R | Skriver om sentrum på buer. Hele sirkler kan ikke skrives med R og blir stående. |
| Absolutt → inkrementelt og tilbake | G90 til G91. På dreiebenk med U, V og W byttes X/Y/Z med dem. |

Kontroller alltid resultatet i plottet før du kjører det.

## Fas og radius i hjørner

Simuleringen regner ut `,C` (fas) og `,R` (radius) mellom to rette linjer med G1:

```
G1 X30. ,R6.
Y30. ,C4.
X-30.
```

Følger det noe annet enn en rett linje med mating, vises hjørnet skarpt, og du får melding om det.

## Rydde i teksten

| Knapp | Gjør |
|---|---|
| Sett inn mellomrom / Fjern mellomrom | Mellomrom mellom ordene i koden |
| Store bokstaver | Gjør koden om til store bokstaver |
| Fjern kommentarer / Fjern tomme linjer | Rydder bort det maskinen ikke trenger |
| Blokkhopp (<kbd>Ctrl</kbd>+<kbd>/</kbd>) | Setter eller fjerner `/` foran linjen |
| Kommenter | Setter linjen i parentes, eller tar den bort |

<kbd>Ctrl</kbd>+<kbd>D</kbd> dupliserer linjen.
