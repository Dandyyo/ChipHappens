# Emne og solid simulering

**Norsk** · [English](Stock-and-solid-simulation.md)

Med **Solid emne** på tas materialet bort etter hvert som verktøyene går: dreiing, fresing, boring og gjenging på samme emne, også etter at delen er flyttet til andre spindel.

## Legge inn emnet

**Plott → Emne**

![Emnet i plottet](bilder/emne.png)

1. Velg **Sylinder** eller **Blokk**.
2. Trykk **Foreslå fra programmet** for et utgangspunkt. Forslaget er en sylinder.
3. Rett målene til det virkelige emnet. **Z på forkanten** er der emnet begynner, og det går bakover i minus.
4. For rør skriver du inn **Innerdiameter**.
5. Trykk **Lagre**.

### Andre spindel

Bruker programmet to spindler, får du noen felter til:

| Felt | Betydning |
|---|---|
| Andre spindel jobber på samme emne | Operasjonene på spindel 2 fortsetter på emnet fra spindel 1 |
| Avstand mellom nullpunktene | Hvor langt Z0 på andre spindel ligger bak Z0 på hovedspindelen. Er Z0 bakkanten av den ferdige delen, er dette delens lengde. |
| Vinkel ved overføring (C) | Hvor mye delen er dreid når den står i andre spindel. Vanligvis 0. |
| Speil Y på andre spindel | Slå på hvis Y går motsatt vei der |

Avstanden er viktig. Er den feil, blir alt på baksiden forskjøvet. Har du en CAD-modell, kan programmet [finne avstanden](Sammenligne-med-CAD-modell.md).

## Kjøre simuleringen

1. Slå på **Plott → Solid emne**. Det står på fra start.
2. Vent til emnet er regnet ut. Framdriften vises over plottet.
3. Spill av med <kbd>F5</kbd>, eller dra i avspillingslinjen.

Endrer du bare kommentarer, S, F eller M-koder uten at verktøyet går en annen vei, beholdes emnet og regnes ikke ut på nytt.

![Emnet farget etter verktøy](bilder/etterverktoy.png)

| Valg | Gjør |
|---|---|
| Snitt | Skjærer emnet gjennom aksen i XY, ZX og YZ, så du ser innvendige former. 3D vises hel. |
| Emne: etter verktøy | Gir hver flate fargen til verktøyet som laget den |
| Emne: avvik fra modell | Se [Sammenligne med CAD-modell](Sammenligne-med-CAD-modell.md) |
| Fin oppløsning | Dobbelt så fin oppløsning. Bruker mer minne og tid. |

Delen som stikkes av, vises sammen med resten av stangen når programmet er ferdig. Arbeider andre spindel videre på den, følger den med dit, og stangen bak delen tas bort så den ikke er i veien. Har hovedspindelen mer å gjøre etterpå, blir stangen stående.

## Hvilken linje laget flaten?

Klikk på en flate på emnet. Markøren går til linjen, og statuslinjen viser verktøyet. Finner den ikke linjen, prøv midt på flaten.

## Lagre emnet

I **Plott → Modell …** ligger **Lagre emnet som STL …**. Du får emnet slik det er på linjen som vises. Filene kan bli store.
