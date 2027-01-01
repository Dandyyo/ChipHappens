# Syklusveiviser

**Norsk** · [English](Cycle-wizard.md)

**Hjem → Syklusveiviser** eller <kbd>F9</kbd>

Veiviseren fyller ut en syklus fra et skjema, og kan også endre en syklus som allerede står i programmet.

![Veiviseren endrer en G271](bilder/syklus.png)

## Sette inn en ny syklus

1. Sett markøren der syklusen skal stå, og trykk <kbd>F9</kbd>.
2. Velg syklus øverst.
3. Fyll ut feltene. De røde må fylles ut. Antall, og tid i millisekunder, må være hele tall.
4. Kontroller koden nederst, og trykk **Sett inn**.

## Endre en syklus

Sett markøren på linjen med syklusen, og trykk <kbd>F9</kbd>. Verdiene leses inn, og knappen heter nå **Oppdater**. Bare feltene du endrer, skrives om. N-nummer, M-koder og kommentar blir stående. Felt som ikke står på linjen, er tomme.

## Hvilke sykluser finnes?

| Gruppe | Sykluser |
|---|---|
| Dreiing | G270–G276, G290, G292, G294 |
| Boring, dreiesykluser | G283, G284, G284.2, G285, G287, G288 |
| Boring, fres | G73, G74, G76, G81–G85, G84.2, G87, G89 |
| Hullmønster | G34.1, G35, G36, G37.1 |
| Spesialfunksjoner | G01.1, G07.1, G08.5, G12, G12.1, G34, G43.4, G51.2, G68, G68.2, G130, G140, G148 |

Hullmønster, G130 og G148 skrives riktig, men er ikke med i [simuleringen](Begrensninger.md).

> [!NOTE]
> Syklusene følger formatet til Mazak Integrex (SmoothAi). Kontroller formatet i manualen når du skriver for en annen maskin. På NTX, Fanuc dreiebenk og QuickTurn betyr G73–G89 noe annet, så veiviseren endrer dem ikke der. Bruk [NC-assistenten](NC-assistent.md).
