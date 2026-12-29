# Overføring til maskin

**Norsk** · [English](Transfer-to-machine.md)

Programmet kopieres til en nettverksmappe eller en minnepinne. ChipHappens sender ikke over seriekabel (RS-232).

## Sette opp maskinene

**Overføring → Maskinmapper**

![Maskinmapper](bilder/mapper.png)

1. Trykk **+ Legg til maskin**, gi den et navn, og velg mappen, for eksempel `\\MAZAK1\PROGRAM`.
2. Velg hva filen skal hete: samme navn, eller O-nummeret. **Endelse** kan være `.EIA`. Tomt felt beholder den filen har.
3. Velg linjeskift og tegnsett. **Som filen** endrer ingenting.
4. Trykk **Lagre**.

## Sende

1. Trykk **Overføring → Send til maskin**.
2. Kontroller mappe og filnavn. Vinduet sier fra om feil i programmet, endringer som ikke er lagret, og om filen finnes fra før.
3. Trykk **Send**. Finnes filen fra før, heter knappen **Erstatt og send**.

Det er teksten i editoren som sendes, også om den ikke er lagret. **Send til mappe/USB** lar deg velge en mappe der og da.

## Hente

Fanen **Maskiner** i sidepanelet viser filene i mappene, med de nyeste først. Klikk på en fil for å åpne den. **Åpne fra maskin** gjør det samme med en vanlig fildialog.
