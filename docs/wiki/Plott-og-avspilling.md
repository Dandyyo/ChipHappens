# Plott og avspilling

**Norsk** · [English](Plot-and-playback.md)

Plottet følger programmet mens du skriver. Klikk på en bane for å gå til linjen, eller flytt markøren for å se linjen i plottet.

## Se seg rundt

| Handling | Gjør |
|---|---|
| Dra | Flytter bildet. I 3D roterer det. |
| <kbd>Shift</kbd>+dra, eller dra med høyre knapp | Flytter bildet i 3D |
| Musehjul | Zoom |
| Dobbeltklikk | Tilpasser visningen |

Velg **XY**, **ZX**, **YZ**, **3D** eller **Alle** over plottet.

![Fire visninger samtidig](../bilder/fire-visninger.png)

## Velge hva som vises

- **Vis alt / Verktøyet ved markøren / Spindel 1 / Spindel 2** velger hvilken del av banen du ser.
- **Farge** viser banen etter bevegelse, verktøy, programmert mating, faktisk fart eller avvirkning.
- Lynet slår ilgang av og på.
- **Simuler merket kode** viser bare banen for linjene du har merket.
- Skiftenøkkelen gjør holderen gjennomsiktig, hel eller skjult.
- **Kompensert bane** viser hvor senteret av skjærradien går med G41/G42. Den er gul, og står i tegnforklaringen.

## Spille av

| Tast | Gjør |
|---|---|
| <kbd>F5</kbd> | Spill av / pause |
| <kbd>F10</kbd> / <kbd>Shift</kbd>+<kbd>F10</kbd> | Én blokk fram / tilbake |

Dra i linjen under plottet for å hoppe i programmet, og i **Fart** for å endre hastigheten. Knappen med trådkorset spiller av til markøren.

Røde og gule merker på avspillingslinjen er feil og advarsler. Hold pekeren over et merke for å se hva det gjelder, og høyreklikk for å gå dit.

## Stoppe på riktig sted

**Stoppunkt:** klikk i margen ved linjen. Avspillingen stopper alltid der.

**Stoppbetingelser:** åpne **Plott → Stoppbetingelser**, og velg om avspillingen skal stoppe ved

- brudd på [endegrensene](Endegrenser.md)
- verktøyskifte
- M0 og M1
- ilgang gjennom emnet, og treff i kjoksen
- ilgang under en Z-verdi du setter selv

## Annet

- **Verktøy og tid → Startprogram** velger hvilket program i filen simuleringen begynner med. Valget huskes, og følger O-nummeret når linjene over endres.
- **Plott → Lagre bilde** lagrer plottet som PNG. Plottet må være synlig.
