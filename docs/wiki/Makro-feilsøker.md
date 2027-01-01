# Makro-feilsøker

**Norsk** · [English](Macro-debugger.md)

**Hjem → Makro-feilsøker** eller <kbd>F11</kbd>

Går gjennom programmet blokk for blokk, inn og ut av underprogrammer, og viser verdiene underveis.

![Makro-feilsøkeren](../bilder/feilsoker.png)

## Gå gjennom programmet

| Tast | Gjør |
|---|---|
| <kbd>F11</kbd> | Steg inn: neste blokk, også inn i underprogram |
| <kbd>F10</kbd> | Steg over: neste blokk på samme nivå |
| <kbd>Shift</kbd>+<kbd>F11</kbd> | Steg ut: tilbake til programmet som kalte |
| <kbd>Shift</kbd>+<kbd>F10</kbd> | Én blokk tilbake |
| <kbd>F5</kbd> | Fortsett til noe stopper den |

Du kan også kjøre til linjen ved markøren, eller høyreklikke på en linje og velge **Feilsøk herfra**. **Kallstakk** viser hvilke programmer som har kalt hverandre.

## Overvåke verdier

Skriv en variabel eller et uttrykk under **Overvåk**, for eksempel `#100` eller `#1*2+#2`, og trykk **Legg til**. Du ser verdien nå og før siste blokk. <kbd>F5</kbd> stopper når en av dem endrer seg. Systemvariabler for stilling, modalkoder og nullpunkter kan også brukes, for eksempel `#5003`.

## Stoppe på et vilkår

Slå på **Stopp når**, og skriv vilkåret, for eksempel `#1 GT 10 AND #100 EQ 0`. <kbd>F5</kbd> stopper også ved stoppunkter i margen.

**Regn ut** gir svaret på et uttrykk med verdiene der du står.

## Fanen Makro

![Variablene i programmet](bilder/makro.png)

Fanen **Makro** i sidepanelet viser alle variablene, hvor de settes og leses, og verdien på linjen som vises. Klikk på et linjenummer for å gå dit.

Er en variabel satt av maskinen eller et annet program, skriv verdien under **Startverdi**, eller legg den til nederst. Utskrift fra `DPRNT` vises også her.
