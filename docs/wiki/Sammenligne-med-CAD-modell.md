# Sammenligne med CAD-modell

**Norsk** · [English](Comparing-with-a-CAD-model.md)

**Plott → Modell …**

Åpner en STEP- eller STL-fil og farger emnet etter avviket.

![Den skrå flaten er rød fordi den er frest for dypt](../bilder/avvik.png)

| Farge | Betydning |
|---|---|
| Grønn | Innenfor toleransen |
| Blå | Materiale står igjen |
| Rød | Tatt for mye |

## Slik gjør du

1. Legg inn [emnet](Emne-og-solid-simulering.md), og ha **Solid emne** på.
2. Dra modellen inn i vinduet, eller åpne **Plott → Modell …** og trykk **Velg modell …**.
3. Plasseringen finnes automatisk når emnet er ferdig regnet ut. Traff bare en liten del av modellen, kontroller plasseringen selv. Du kan endre akse, vinkel og forskyvning.
4. Sett **Toleranse**. Den er 0,1 mm fra start.
5. Under **Resultat** står andelene, og hvor det er tatt for mye. Klikk på linjenummeret for å gå til linjen som skar for dypt. Store avvik vises som «over 5 mm».

Fargene gjelder emnet på linjen som vises. Under avspilling kan emnet bli vist uten farger. De kommer når avspillingen stopper. Gå til slutten av programmet for å se den ferdige delen. For trange toleranser bør du slå på **Fin oppløsning**.

STEP-filer har enheten med seg. For STL velger du mm eller tommer.

## Mål modellen kan gi deg

- **Avstand mellom spindlene:** stemmer ikke lengden på modellen med avstanden du har satt, foreslår vinduet den riktige. Trykk **Bruk**.
- **Stikkstål:** **Finn mål på stikkstål fra modellen** prøver standardbredder og finner hvilket hjørne som er programmert. Sett avstanden mellom spindlene først.

## Når modellen ikke kan leses

Vinduet sier fra når noen flater ikke kunne leses. Avviket er ikke riktig ved dem. STEP-filer som bare inneholder ferdige trekanter («tessellated»), kan ikke åpnes. Eksporter da som vanlig STEP eller som STL.
