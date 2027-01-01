# Kjoks og bakker

**Norsk** · [English](Chuck-and-jaws.md)

**Plott → Kjoks og bakker**

Viser kjoks og bakker rundt emnet, og kontrollerer at verktøy og holder går klar.

![Kjoks 10" med myke bakker](bilder/kjoks.png)

1. Legg inn [emnet](Emne-og-solid-simulering.md) først, og ha **Solid emne** på.
2. Klikk på **Kjoks og bakker**. Vinduet åpnes, og kjoksen vises. Klikk igjen for å skru den av.
3. Velg spindel øverst, og så kjoks (8", 10", 12", 15" eller egne mål) og bakker.
4. Fyll inn oppspenningen:

| Felt | Betydning |
|---|---|
| Emnet står inn i bakkene | Dybden på trinnet i bakkene |
| Z på fronten av bakkene | Tomt felt regner den ut fra enden av emnet, og setter bakkene fri av utvendig dreiing. Mål avstanden på maskinen for en sikker kontroll. |
| Spenndiameter | Tomt felt bruker diameteren emnet har mellom bakkene |

5. Bestem hvor bakkene står:

| Felt | Betydning |
|---|---|
| Nærmere senter, Lenger ut | Flytter alle bakkene 1 mm for hvert klikk |
| Fra senter til bakkene | Radius fra senter til innerste ende av bakkene. Tomt felt legger dem litt innenfor spenndiameteren. |
| Antall bakker, vinkel til første bakke | Vinkelen regnes fra X+ når C står i 0 |
| Plasser hver bakke for seg | Egen avstand og vinkel for hver bakke. Tomme felt følger feltene over. |

Trinnet som holder emnet, følger spenndiameteren. Vinduet sier fra når bakkene går inn i emnet, eller når det er luft mellom bakke og emne.

6. Rett målene på kjoks og bakker etter dine egne. **Radius på toppen** runder av ytterkantene på den enden av bakkene som vender mot verktøyet. Kanten mot emnet er skarp.

## Segmentbakker

Velg **Segmentbakker** under **Bakker**. Segmentene går rundt hele emnet, og du setter ytre diameter, høyde, antall og spalten mellom dem. Ytre diameter står fast når du flytter innerste ende, siden segmentene dreies ut til emnet.

![Segmentbakker med radius på toppen](bilder/segmentbakker.png)

## Treff

Nederst i vinduet står det om noe treffer. Treff vises også i [Kontroll](Kontroll-og-simuleringsrapport.md) og på avspillingslinjen, og avspillingen kan stoppe der.

> [!IMPORTANT]
> Målene er typiske katalogmål, ikke målt på din maskin. Fresehodet og revolveren er ikke med i kontrollen. Er holdermålene anslått, får du en merknad i stedet for en feil.
