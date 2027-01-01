# Begrensninger

**Norsk** · [English](Limitations.md)

Simuleringen erstatter ikke innkjøring på maskinen. Dette bør du vite:

- **Verktøymål som ikke står i programmet, anslås.** Se [Verktøy i simuleringen](Verktøy-i-simuleringen.md).
- **Fresehodet og revolveren** er ikke med i kollisjonskontrollen.
- **Kjoks og bakker** har typiske katalogmål til du retter dem.
- **Gjengefresing** vises uten gjengeform.
- **Tiden** er kalibrert bare for Integrex.
- **Linje med bare vinkel** (`A` eller `,A` uten X og Z, der neste linje gir krysningspunktet) regnes ikke ut. Programmet varsler.
- **Mazak:** dreiing av nullpunktet med G92.5, speiling av B-aksen (M93) og figurrotasjon sammen med G68 er ikke med i simuleringen. Programmet varsler.
- **Tommer (G20):** banen blir riktig, men emne, verktøy, grenser og tid regnes i mm. Programmet varsler i Kontroll.
- **Skjæredata** i kalkulatoren er typiske verdier.
- **Spindelretning** for roterende verktøy kontrolleres ikke i fresemodus på NTX.
- **STEP:** filer med bare ferdige trekanter kan ikke åpnes, og enkelte flatetyper leses ikke. Modellvinduet viser antallet.
- **STL-filer** av emnet kan bli store, gjerne rundt 100 MB.

Fant du en feil? Meld den på [GitHub](https://github.com/Dandyyo/ChipHappens/issues). Repoet er åpent for alle, så ikke legg ved kundens programmer eller modeller.
