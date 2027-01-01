# Filer, historikk og jobbinfo

**Norsk** · [English](Files-history-and-job-info.md)

## Åpne og lagre

- **Åpne:** <kbd>Ctrl</kbd>+<kbd>O</kbd>, eller dra filene inn i vinduet. **Nylig åpnet** ligger i Fil-menyen og under Hjem.
- **Lagre:** <kbd>Ctrl</kbd>+<kbd>S</kbd>. **Lagre som:** <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd>. **Fil → Lagre alle** lagrer alle endrede filer som allerede ligger på disken. Statuslinjen nevner nye programmer som ikke har fått filnavn ennå.
- En prikk foran navnet på fanen betyr at det er endringer som ikke er lagret.
- Dobbeltklikk på en fane for å gi programmet nytt navn. Neste lagring spør da hvor filen skal ligge.
- Klikk med midtknappen på en fane for å lukke den.
- Neste gang du starter, åpnes de samme programmene. Finnes ikke en fil, huskes emnet, modellen og merkene til du åpner den igjen fra samme sted.
- En skrivebeskyttet fil kan ikke lagres. Bruk **Lagre som**.

Er filen endret av et annet program mens du hadde den åpen, spør ChipHappens om du vil overskrive den eller laste den inn på nytt. Det kan angres med <kbd>Ctrl</kbd>+<kbd>Z</kbd>, og bokmerker og stoppunkter følger linjene. Åpner du en fil som alt er åpen og er endret på disken, leses den inn på nytt.

### To vinduer

Du kan starte ChipHappens to ganger. Det første vinduet husker programmene til neste gang. Det andre gjør ikke det, og spør derfor om å lagre også nye programmer når du lukker. Innstillinger og jobbinfo deles av vinduene.

### Etter en feil

Kan ikke programmene fra forrige gang leses, for eksempel etter et strømbrudd, hentes de fra en kopi som er høyst noen minutter gammel. Den ødelagte filen blir liggende i innstillingsmappen som `session.odelagt.json`.

### Linjeskift

Velg CRLF eller LF i statuslinjen. De fleste styringer bruker CRLF. Hva nye filer skal få, velger du under [Innstillinger](Innstillinger.md).

## Historikk

Hver lagring tas vare på, normalt de 60 siste for hver fil. Er filen endret utenfor editoren, tas også den versjonen vare på før du lagrer over den. Den står i listen med tidspunktet for lagringen. Kan ikke versjonen skrives, for eksempel fordi disken er full, sier programmet fra når du lagrer.

1. Åpne **Fil → Historikk …**. Filen må være lagret minst én gang.
2. Kolonnen **Ulikt nå** viser hvor mange linjer som skiller seg fra det du har i editoren.
3. **Sammenlign** åpner den gamle versjonen ved siden av den nye. **Gjenopprett** legger den inn i editoren.

Angrer du på en gjenoppretting, trykk <kbd>Ctrl</kbd>+<kbd>Z</kbd>. Filen på disken endres først når du lagrer.

## Jobbinfo

Under **Fil → Jobbinfo …** fyller du inn kunde, tegningsnummer, revisjon, ordre, antall, materiale, programmerer og merknad. Dette kommer med på [oppsettarket](Oppsettark.md).

**Hent fra programmet** leser tegningsnummer og revisjon fra kommentaren på O-linjen. Jobbinfo lagres sammen med innstillingene, ikke i NC-filen.
