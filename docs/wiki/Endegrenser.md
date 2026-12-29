# Endegrenser

**Norsk** · [English](Axis-limits.md)

**Plott → Endegrenser**

Gir feil når en akse går lenger enn du har tillatt.

![Endegrenser for hver akse](bilder/grenser.png)

1. Velg maskinen. Grensene lagres for hver maskin.
2. Slå på **Kontroller endebegrensninger**.
3. Velg **Arbeidskoordinater** (som i programmet) eller **Maskinkoordinater** (fra referansepunktet).
4. Hak av aksene som skal kontrolleres, og skriv minimum og maksimum. Et tomt felt har ingen grense.
5. Trykk **Lagre**.

X er i diameter. C regnes rundt, så C370 er det samme som C10.

**Fyll inn for Integrex i-450H S** setter B til −30–210 og Y til ±150. X og Z avhenger av nullpunktet og verktøylengden, og må du sette selv.

Bevegelser utenfor grensene vises i [Kontroll](Kontroll-og-simuleringsrapport.md) og blir røde i plottet. Med arbeidskoordinater kontrolleres ikke G28, G30 og G53. Velger du maskinkoordinater, må referansepunktet stemme under [Innstillinger](Innstillinger.md).
