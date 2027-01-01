# Finne fram i programmet

**Norsk** · [English](Finding-your-way.md)

## Navigator

Fanen **Navigator** i sidepanelet lister det som finnes i programmet.

1. Velg hva som skal vises med knappene: verktøy, programmer, kall, nullpunkt, stopp, ventekoder, N-numre, løkker og hopp, eller kommentarer. Du kan velge flere.
2. Skriv i **Filtrer listen** for å snevre inn.
3. Klikk på en rad for å gå til linjen.

For verktøy vises også tid, S, F og laveste Z. Nederst står utstrekningen av matebevegelsene. Kall og hopp som står etter ELSE, er også med i listen.

## Gå til

<kbd>Ctrl</kbd>+<kbd>G</kbd> åpner **Gå til**. Skriv et linjenummer, `N100`, `T3`, `O9100` eller tekst. Velg med piltastene, og trykk <kbd>Enter</kbd>.

## Hopp

| Tast | Går til |
|---|---|
| <kbd>Alt</kbd>+<kbd>↓</kbd> / <kbd>Alt</kbd>+<kbd>↑</kbd> | Neste / forrige verktøyskifte |
| <kbd>F12</kbd> eller <kbd>Ctrl</kbd>+klikk | GOTO-mål, underprogram, konturen til en dreiesyklus, eller der variabelen settes |
| <kbd>Alt</kbd>+<kbd>←</kbd> | Tilbake der du var, også i en annen fil |

<kbd>F12</kbd> virker også på underprogram med navn (`M98 <NAVN>`), på N-numre i M98 H, M97 og M99 P, og på P og Q i G70–G73 og G270–G273. Et underprogram i en annen fil finnes bare når filen er åpen. Hver fane husker hvor du var i programmet.

## Bokmerker

<kbd>Ctrl</kbd>+<kbd>B</kbd> setter eller fjerner et bokmerke på linjen. <kbd>F8</kbd> går til neste, og <kbd>Shift</kbd>+<kbd>F8</kbd> til forrige.

## Søk og erstatt

1. Trykk <kbd>Ctrl</kbd>+<kbd>F</kbd>. Har du merket noe på linjen, brukes det som søketekst.
2. <kbd>F3</kbd> går til neste treff, og <kbd>Shift</kbd>+<kbd>F3</kbd> til forrige.
3. **Erstatt** bytter ett treff, **Erstatt alle** bytter alle.

**Store/små** skiller mellom store og små bokstaver. **Regex** slår på regulære uttrykk. De brukes ikke på linjer med over 500 tegn, og søkefeltet sier fra når det skjer.

## Søk i alle åpne programmer

![Søk i alle programmer](bilder/sok.png)

<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>F</kbd> søker i alle programmene som er åpne. Klikk på et treff for å gå dit. Med **Uttrykk** kan du for eksempel søke etter `T\d+ M6`.

## Bretting

Hver operasjon og hvert underprogram kan brettes sammen til én linje. Klikk på trekanten i margen, eller bruk **NC-funksjoner → Brett sammen alle** og **Fold ut alle**.
