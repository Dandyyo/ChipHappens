# Slik legger ChipHappens Runner ut en versjon

Daniel bestemte 31.12.2026 at utgivelsene går gjennom prosjektet «ChipHappens Runner», og at det ikke trenger godkjenning fra ham for å oppdatere og legge ut nye versjoner. Det gjelder det `runner/gi-ut.sh` gjør: flette pull requesten, lage utgivelsen på GitHub, oppdatere wikien, føre inn i revisjonsdokumentet og oppdatere den lokale mappen.

## Runner gjør dette

1. Du får en overlevering med én kommando. Kjør den på maskinen til Daniel (cachyos-legion), i `/home/daniel/nc-editor`, med en fjernøkt:

   ```
   runner/gi-ut.sh ny X.Y.Z GREN
   ```

   Sett tidsgrensen for kommandoen til 10 minutter. Arbeidet går i bakgrunnen og fortsetter selv om kommandoen blir avbrutt.
2. Se på **siste linje**:

   | Siste linje | Gjør dette |
   |---|---|
   | `KJØRER` | Kjør `runner/gi-ut.sh vent`. Gjenta til linjen er en annen. En utgivelse tar rundt ti minutter. |
   | `FERDIG: …` | Meld tilbake det som står etter `FERDIG:`, og legg ved revisjonsdokumentet hvis du kan. |
   | `STOPPET: …` | Meld tilbake hele linjen ordrett, og stopp. |

## Regler for Runner

- Bruk bare kommandoene i denne filen. Ikke flett, bygg, last opp eller skriv til wikien på andre måter.
- Rett aldri kode, tester, tekster eller skript, og hopp aldri over en test. Det som er galt, rettes i prosjektet «ChipHappens».
- Stopper det, kjør kommandoen på nytt bare når du får beskjed om det. Det som er ferdig, gjøres ikke to ganger.
- Ikke rør andre filer på maskinen, og ta aldri med navn eller innhold fra `testdata/privat/` i svaret.

## Kommandoene

| Kommando | Hva den gjør |
|---|---|
| `runner/gi-ut.sh ny X.Y.Z GREN` | Hele testsettet, bygging for Linux og Windows, fletting til `main`, utgivelse, wiki, revisjonsdokument og lokal mappe |
| `runner/gi-ut.sh endring GREN` | Endring uten nytt versjonsnummer: tester, fletting, wiki og lokal mappe. Er bare tekst endret, kjøres ikke testene |
| `runner/gi-ut.sh prov X.Y.Z GREN` | Prøve: tester og bygger, men fletter ikke og legger ikke ut noe |
| `runner/gi-ut.sh vent` | Vent videre på en kjøring som er i gang |

## Slik virker det

- Testene og byggingen går i en Docker-beholder (`runner/Dockerfile`), så maskinen trenger bare git, gh, Docker og Python. Beholderen lages første gang og når `Dockerfile` eller `oppsett.sh` endres.
- Koden hentes til `~/.cache/chiphappens-runner/arbeid`, som slettes når kjøringen er ferdig. Loggene blir liggende i `~/.cache/chiphappens-runner/logg`.
- Ingenting flettes før alle testene er bestått, også de med det private testprogrammet, og pakkene er bygget. Utgivelsen lastes opp som utkast, lastes ned igjen og publiseres bare hvis SHA-256 stemmer.
- Skriptet stopper hvis private filer er på vei inn i git (også når de er tatt bort igjen i en senere commit på grenen, for hele historikken til grenen blir offentlig), hvis grenen mangler noe fra `main`, eller hvis den lokale mappen har ulagrede endringer.
- Revisjonsdokumentet ligger i `/home/daniel/nc-editor/dokumentasjon/`, som git ignorerer. Den forrige utgaven beholdes som `….forrige.docx`.
- `JOBB=4 runner/gi-ut.sh …` kjører færre tester samtidig (vanligvis 6).
- `runner/prov-skriptet.sh` prøver skriptet med etterlikninger av GitHub og Docker. Kjør den etter endringer i denne mappen.
