# Endre kode

**Norsk** · [English](Editing-code.md)

Funksjonene ligger under **NC-funksjoner**. Alt kan angres med <kbd>Ctrl</kbd>+<kbd>Z</kbd>.

## Omnummerere

**NC-funksjoner → Omnummerer**

1. Velg alle linjer, bare linjer som har N, eller bare verktøyskifter.
2. Skriv start og steg, og trykk **Omnummerer**.

`GOTO`, `M98 H`, `M99 P` og P/Q i G70–G73 og G270–G273 rettes automatisk. Beregnede hopp, som `GOTO#1`, må du kontrollere selv. Linjene mellom G10 L50 og G11 røres ikke, for der er N nummeret på en parameter.

N kan ha høyst fem sifre. Blir numrene større, stopper omnummereringen, og du må velge et mindre steg.

**Fjern N** tar bort alle N-numre. Den gjør ingenting når programmet viser til N-numre i GOTO, M98 H, M99 P, G70–G73 eller G270–G273.

## Endre mange verdier

**NC-funksjoner → Endre verdier**

1. Velg adressen, for eksempel Z eller F.
2. Velg **Legg til**, **Gang med** eller **Sett til**, og skriv verdien.
3. Velg hele programmet eller de merkede linjene.

Eksempel: for å senke matingen 20 %, velg F, **Gang med** og `0.8`. Verdier med variabler blir stående, og det gjør også mål på linjer med G28, G53, G65, G10 og lignende. F og S i et makrokall (G65) endres. Turtallsgrensen, nullpunkter, programnumre og antall blir også stående. F i gjenging og gjengetapping er stigningen, og endres ikke. Går gjengetappingen i mm/min, varsler programmet når en ny S eller F gir feil stigning.

## Flytt, speil og roter

**NC-funksjoner → Flytt, speil og roter**, eller høyreklikk i editoren.

![Flytt, speil og roter kode](bilder/xform.png)

Merk linjene først hvis bare en del av programmet skal endres. Listen viser hver linje før og etter, og hvilke linjer som hoppes over. Ingenting endres før du trykker **Endre**.

| Valg | Gjør |
|---|---|
| Flytt | Legger en verdi til X, Y og Z. X legges til slik den er skrevet, altså i diameter når programmet bruker diameter. G53 flyttes ikke, og mellompunktet i G28 og G30 meldes. |
| Speil | Speiler om en verdi på X, Y eller Z. G2/G3 og G41/G42 byttes når speilingen ligger i arbeidsplanet. Ta med alt fra G41/G42 til G40. |
| Roter | Dreier om et senter. Positiv vinkel går samme vei som G3. |
| Skaler | Samme faktor på alle akser, eller én per akse. Faktoren må være større enn 0, så bruk **Speil** for å speile. Mating, turtall og stikkdybden Q i borsykluser endres ikke. |
| Bytt adresse / Fjern adresse | Bytter en bokstav, eller fjerner den. Kommentarer og makrouttrykk røres ikke. Linjer som alt har den nye adressen, hoppes over og meldes. |
| R → I/J/K og I/J/K → R | Skriver om sentrum på buer. Hele sirkler, og buer så nær 180° at R ville flyttet sentrum, blir stående. |
| Absolutt → inkrementelt og tilbake | G90 til G91. På dreiebenk med U, V og W byttes X/Y/Z med dem. Omregningen nektes når utvalget deler en løkke, hopper ut, kaller underprogram eller har G53. |

Kontroller alltid resultatet i plottet før du kjører det.

### Det du må endre selv

Noe kan ikke regnes om. Da blir linjen stående, og listen sier hvorfor. Det gjelder blant annet

- hullmønster, sirkelfresing, gravering (G140) og G130
- vinkelen i G68 og G68.2 når du speiler eller roterer
- I, J og K som retning: ved G41, G38 og fas
- verktøyretningen i G43.4 og G43.5
- X og C i G12.1 og G7.1. Dybden kan flyttes.
- buer og linjer med vinkel (`A`) når aksene har ulik faktor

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
| Kommenter | Setter linjene i parentes. Er alle de merkede linjene kommentert fra før, tas parentesene bort. |

Linjene er fortsatt merket etterpå, så samme knapp tar det bort igjen. Kommentarer i linjen får `<` og `>` i stedet for parentes, og `<` og `>` som sto der fra før, blir `&<` og `&>`. Alt kommer tilbake når kommentaren tas bort.

<kbd>Tab</kbd> og <kbd>Shift</kbd>+<kbd>Tab</kbd> rykker de merkede linjene inn og ut. <kbd>Ctrl</kbd>+<kbd>D</kbd> dupliserer linjen.
