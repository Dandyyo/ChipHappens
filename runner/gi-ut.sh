#!/bin/bash
# Tester, bygger og legger ut ChipHappens. Kjøres på maskinen til Daniel, i /home/daniel/nc-editor. Se runner/LES-MEG.md.
#
#   runner/gi-ut.sh ny X.Y.Z GREN     ny versjon: test, bygg, flett, utgivelse, wiki, revisjonsdokument, lokal mappe
#   runner/gi-ut.sh endring GREN      endring uten ny versjon: test, flett, wiki, lokal mappe
#   runner/gi-ut.sh prov X.Y.Z GREN   prøve: test og bygg, men ingenting flettes, legges ut eller endres
#   runner/gi-ut.sh vent              vent videre på en kjøring som er i gang
#
# Arbeidet går i bakgrunnen. Kommandoen venter i inntil 9 minutter, og siste linje er alltid én av disse:
#   KJØRER    ikke ferdig: kjør «runner/gi-ut.sh vent»                      (kode 75)
#   FERDIG    alt er gjort                                                  (kode 0)
#   STOPPET   noe feilet, og linjen sier hva. Ingenting mer blir gjort      (kode 1)
# Samme kommando kan kjøres om igjen etter en stopp. Det som er ferdig, blir ikke gjort to ganger.
set -Eeuo pipefail

REPO=Dandyyo/ChipHappens
SELV=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
LOKAL=${LOKAL:-$(dirname "$SELV")}                          # mappen som skal holdes lik main
K=${RUNNER_MAPPE:-$HOME/.cache/chiphappens-runner}           # arbeidsmappe, logger og mellomlager
DOK="$LOKAL/dokumentasjon/ChipHappens - revisjonshistorikk.docx"
BEHOLDER=chiphappens-runner
STATUS=$K/status; FRAMDRIFT=$K/framdrift; PID=$K/pid

si() { echo "[$(date +%H:%M)] $*" >> "$FRAMDRIFT"; }
stopp() { echo "STOPPET: $*" > "$STATUS"; si "STOPPET: $*"; trap - ERR EXIT; exit 1; }
sha_av() { git -C "$KODE" rev-parse "$1"; }
# kjøringen lever. Etter en omstart av maskinen kan nummeret tilhøre et helt annet program
i_gang() { grep -qa 'gi-ut\.sh' "/proc/$(cat "$PID" 2>/dev/null)/cmdline" 2>/dev/null; }

# ---------- Stegene ----------
# av linjer med «sum sti»: stiene som ikke skal ligge i et offentlig repo
privat_navn() { cut -d' ' -f2- <<< "$1" | grep -iE '^testdata/|\.(eia|nc|stl|step|stp|sldprt|docx|pdf)$' | grep -vE '^testdata/privat/LES-MEG\.md$|^(cpp/tests|app|test)/' || true; }

kontroll() {
  si "Kontrollerer grenen og teksten"
  for x in git gh docker python3 sha256sum; do command -v $x >/dev/null || stopp "programmet $x mangler på maskinen"; done
  docker info >/dev/null 2>&1 || stopp "Docker svarer ikke"
  gh api "repos/$REPO" --jq .full_name >/dev/null || stopp "gh er ikke logget inn på GitHub"
  [ -z "$(git -C "$LOKAL" status --porcelain --untracked-files=no)" ] || stopp "$LOKAL har ulagrede endringer. De må avklares med Daniel"
  [ "$(git -C "$LOKAL" branch --show-current)" = main ] || stopp "$LOKAL står ikke på main"
  git -C "$LOKAL" fetch -q origin main "+refs/heads/$GREN:refs/remotes/origin/$GREN" || stopp "finner ikke grenen $GREN på GitHub"
  SHA=$(git -C "$LOKAL" rev-parse "refs/remotes/origin/$GREN")
  # eget eksemplar av koden, så arbeidet aldri rører mappen til Daniel
  if [ "$(cat "$ARB/sha" 2>/dev/null)" != "$SHA" ]; then
    rm -rf "$ARB"; mkdir -p "$ARB"
    git clone -q --no-checkout "$LOKAL" "$KODE"; git -C "$KODE" fetch -q "$LOKAL" "+refs/remotes/origin/*:refs/remotes/gh/*"
    git -C "$KODE" -c advice.detachedHead=false checkout -q "$SHA"; echo "$SHA" > "$ARB/sha"
  else git -C "$KODE" fetch -q "$LOKAL" "+refs/remotes/origin/*:refs/remotes/gh/*"; fi
  MAIN=$(sha_av refs/remotes/gh/main)

  PR='' PRSTATUS=''
  read -r PR PRSTATUS PRSHA < <(gh pr list -R "$REPO" --head "$GREN" --base main --state all --limit 1 --json number,state,headRefOid --jq '.[0]|"\(.number // "") \(.state) \(.headRefOid)"') || true
  if [ "$HVA" != prov ]; then
    [ -n "$PR" ] && [ "$PRSTATUS" != null ] || stopp "det finnes ingen pull request fra $GREN til main"
    [ "$PRSHA" = "$SHA" ] || stopp "pull request $PR gjelder en annen commit enn den nyeste på $GREN"
    [ "$PRSTATUS" != CLOSED ] || stopp "pull request $PR er lukket uten å være flettet"
  fi
  # GRUNN er main slik den var før grenen: det som skiller GRUNN fra SHA, er det pull requesten endrer
  if [ "$PRSTATUS" = MERGED ]; then   # en tidligere kjøring kom så langt, eller noen har flettet for hånd
    [ "$(sha_av "$MAIN^{tree}")" = "$(sha_av "$SHA^{tree}")" ] || stopp "main er endret etter at pull request $PR ble flettet"
    GRUNN=$(sha_av "$MAIN^1")
  else
    GRUNN=$MAIN
    git -C "$KODE" merge-base --is-ancestor "$MAIN" "$SHA" || stopp "grenen $GREN mangler det nyeste fra main. Den må oppdateres der den ble laget"
  fi

  # Repoet er offentlig: ingenting privat skal med. Alle commitene på grenen flettes inn i main, så en fil som er
  # lagt inn og tatt bort igjen, blir også offentlig. Derfor både det ferdige treet og alt som er innom på veien
  local tre vei utenom f h
  tre=$(git -C "$KODE" -c core.quotePath=false ls-tree -r "$SHA" | sed -E 's/^[0-9]+ [a-z]+ ([0-9a-f]+)\t/\1 /')
  vei=$(git -C "$KODE" rev-list --objects "$SHA" "^$GRUNN" | git -C "$KODE" cat-file --batch-check='%(objecttype) %(objectname) %(rest)' | sed -n 's/^blob //p')
  utenom=$(privat_navn "$tre"); [ -z "$utenom" ] || stopp "private filer, NC-program, modell eller dokument utenfor testmappene: $utenom"
  local nygren="Lag en ny gren uten den, og slett $GREN på GitHub"
  [ "$PRSTATUS" != MERGED ] || nygren="Pull request $PR er alt flettet, så filen er offentlig. Det må avklares med Daniel"
  utenom=$(privat_navn "$vei"); [ -z "$utenom" ] || stopp "en tidligere commit på grenen har en fil som ikke skal være offentlig: $utenom. $nygren"
  for f in "$LOKAL"/testdata/privat/*; do
    [ "$(basename "$f")" = LES-MEG.md ] && continue
    # også med de linjeskiftene git lagrer tekst med (.gitattributes)
    h="$(git -C "$KODE" hash-object --no-filters "$f")|$(tr -d '\r' < "$f" | git -C "$KODE" hash-object --stdin)"
    ! grep -qE "^($h)" <<< "$tre" || stopp "en av de private filene er lagt i git under et annet navn"
    ! grep -qE "^($h)" <<< "$vei" || stopp "en av de private filene ligger i en tidligere commit på grenen, under et annet navn. $nygren"
  done

  GAMMEL=$(git -C "$KODE" show "$MAIN:cpp/VERSJON"); NY=$(cat "$KODE/cpp/VERSJON")
  if [ "$HVA" = endring ]; then
    [ "$NY" = "$GAMMEL" ] || stopp "cpp/VERSJON er endret fra $GAMMEL til $NY. Bruk «ny $NY $GREN»"
    return
  fi
  [ "$NY" = "$V" ] || stopp "cpp/VERSJON sier $NY, ikke $V"
  grep -q "^## Nytt i $V\$" "$KODE/cpp/README.md" || stopp "cpp/README.md mangler «## Nytt i $V»"
  python3 "$SELV/revisjon.py" kontroll "$KODE/docs/revisjon/$V.md" || stopp "teksten til revisjonsdokumentet, docs/revisjon/$V.md, mangler eller har feil form"
  [ -f "$DOK" ] || stopp "revisjonsdokumentet mangler: $DOK"
  if [ "$HVA" = ny ] && [ "$PRSTATUS" != MERGED ]; then
    ! gh release view "v$V" -R "$REPO" >/dev/null 2>&1 || stopp "utgivelsen v$V finnes allerede"
    [ "$(printf '%s\n%s\n' "$GAMMEL" "$V" | sort -V | tail -1)" = "$V" ] && [ "$V" != "$GAMMEL" ] || stopp "$V er ikke nyere enn $GAMMEL"
  fi
}

lag_beholder() {
  BILDE=chiphappens-runner:$(cat "$SELV/Dockerfile" "$SELV/../oppsett.sh" | sha256sum | cut -c1-12)
  docker image inspect "$BILDE" >/dev/null 2>&1 && return
  si "Lager beholderen med byggeverktøyene (bare første gang)"
  docker build -t "$BILDE" -f "$SELV/Dockerfile" "$SELV/.." > "$LOGG/beholder.log" 2>&1 || stopp "beholderen ble ikke laget. Se $LOGG/beholder.log"
}

i_beholder() {
  mkdir -p "$K/cache/hjem"
  docker rm -f $BEHOLDER >/dev/null 2>&1 || true   # rest etter en avbrutt kjøring
  docker run --rm --init --name $BEHOLDER --user "$(id -u):$(id -g)" --shm-size=1g -v "$K/cache:/cache" -v "$KODE:$KODE" -w "$KODE/cpp" \
    -e HOME=/cache/hjem -e CCACHE_DIR=/cache/ccache -e APPIMAGETOOL=/usr/local/bin/appimagetool -e JOBB="${JOBB:-6}" "$BILDE" "$@"
}

bare_tekst() {
  # flettet på en annen måte enn med «Create a merge commit»: GRUNN er usikker, så testene må kjøres
  [ "$PRSTATUS" != MERGED ] || [ "$(git -C "$KODE" rev-parse -q --verify "$MAIN^2")" = "$SHA" ] || return 1
  local filer; filer=$(git -C "$KODE" -c core.quotePath=false diff --name-only --no-renames "$GRUNN" "$SHA")  # med navnet kode ble flyttet fra
  [ -n "$filer" ] && ! grep -qvE '^(docs|runner)/|\.md$' <<< "$filer"
}

test_alt() {
  if [ -f "$ARB/testet" ]; then TESTER=$(cat "$ARB/testet"); si "Testene er bestått fra før: $TESTER"; return; fi
  if [ "$HVA" = endring ] && bare_tekst; then TESTER='ikke kjørt (bare tekst er endret)'; si "Bare tekst er endret: testene kjøres ikke"; return; fi
  lag_beholder
  si "Kjører hele testsettet (rundt 5 minutter)"
  cp "$LOKAL"/testdata/privat/* "$KODE/testdata/privat/"
  [ -f "$KODE/testdata/privat/integrex-test.eia" ] || stopp "det private testprogrammet mangler i $LOKAL/testdata/privat"
  local kode=0; i_beholder tests/kjor.sh alt > "$LOGG/tester.log" 2>&1 || kode=$?
  local sum; sum=$(grep -E '^[0-9]+ bestått, [0-9]+ feilet, [0-9]+ hoppet over' "$LOGG/tester.log" | tail -1 || true)
  [ $kode = 0 ] && [ -n "$sum" ] || stopp "testene feilet: ${sum:-ble ikke fullført}. $(grep '^FEIL: ' "$LOGG/tester.log" | tail -1 || true) Se $LOGG/tester.log"
  [[ $sum == *" 0 feilet, 0 hoppet over"* ]] || stopp "ikke alle testene ble kjørt: $sum. Se $LOGG/tester.log"
  TESTER="${sum%% *} bestått, 0 feilet, 0 hoppet over"; echo "$TESTER" > "$ARB/testet"; si "Tester: $TESTER"
}

bygg() {
  UT=$KODE/ut; P=ChipHappens-$V
  FILER=("$P-alle-filer.zip" "$P-Windows.exe" "$P-Linux.AppImage" "$P-Linux.tar.gz")
  if [ -f "$ARB/bygget" ]; then si "Pakkene er bygget fra før"
  else
    lag_beholder
    si "Bygger pakkene for Linux og Windows"
    i_beholder ./build-release.sh "$V" > "$LOGG/bygg.log" 2>&1 || stopp "byggingen feilet. Se $LOGG/bygg.log"
    ! grep -q '^NB:' "$LOGG/bygg.log" || stopp "koden ble endret under testing eller bygging. Se $LOGG/bygg.log"
    touch "$ARB/bygget"
  fi
  local f; for f in "${FILER[@]}" "$P-kildekode.zip" utgivelsestekst.md; do [ -s "$UT/$f" ] || stopp "pakken $f mangler"; done
  python3 -I -m zipfile -l "$UT/$P-kildekode.zip" > "$LOGG/kildekode.txt"
  ! grep 'testdata/privat/' "$LOGG/kildekode.txt" | grep -vE 'privat/ |LES-MEG.md' || stopp "private filer er med i kildekodepakken"
  sha_kontroll "$UT" || stopp "SHA-256 i utgivelsesteksten stemmer ikke med pakkene"
  python3 "$SELV/revisjon.py" "$DOK" "$ARB/revisjon.docx" "$V" "$KODE/docs/revisjon/$V.md" "${TESTER%% *}" >> "$LOGG/revisjon.log" 2>&1 \
    || stopp "revisjonsdokumentet ble ikke oppdatert: $(tail -1 "$LOGG/revisjon.log")"
}

# filene i mappen mot tallene i utgivelsesteksten: alle fire må være der og stemme
sha_kontroll() {
  grep -E '^[0-9a-f]{64}  ' "$KODE/ut/utgivelsestekst.md" > "$ARB/sha256"
  [ "$(wc -l < "$ARB/sha256")" = 4 ] && (cd "$1" && sha256sum -c --strict --quiet "$ARB/sha256") >> "$LOGG/sha256.log" 2>&1
}

flett() {
  if [ "$PRSTATUS" = MERGED ]; then si "Pull request $PR er flettet fra før"
  else
    git -C "$LOKAL" fetch -q origin main
    [ "$(git -C "$LOKAL" rev-parse refs/remotes/origin/main)" = "$MAIN" ] || stopp "main er endret mens testene gikk. Ingenting er flettet. Grenen må oppdateres der den ble laget"
    si "Fletter pull request $PR inn i main"
    gh pr merge "$PR" -R "$REPO" --merge --match-head-commit "$SHA" > "$LOGG/flett.log" 2>&1 || stopp "pull request $PR ble ikke flettet: $(tail -1 "$LOGG/flett.log")"
  fi
  git -C "$LOKAL" fetch -q origin main; git -C "$KODE" fetch -q "$LOKAL" "+refs/remotes/origin/*:refs/remotes/gh/*"
  MAIN=$(sha_av refs/remotes/gh/main)
  [ "$(sha_av "$MAIN^{tree}")" = "$(sha_av "$SHA^{tree}")" ] || stopp "main er ikke lik det som ble testet. Utgivelsen er ikke laget"
}

utgivelse() {
  local utkast; utkast=$(gh release view "v$V" -R "$REPO" --json isDraft --jq .isDraft 2>/dev/null || echo mangler)
  if [ "$utkast" != false ]; then
    [ "$utkast" = mangler ] || gh release delete "v$V" -R "$REPO" --yes >/dev/null   # halvferdig utkast fra en avbrutt kjøring
    si "Laster opp utgivelsen som utkast og kontrollerer SHA-256"
    (cd "$UT" && gh release create "v$V" -R "$REPO" --draft --target "$MAIN" --title "ChipHappens $V" --notes-file utgivelsestekst.md "${FILER[@]}") > "$LOGG/utgivelse.log" 2>&1 \
      || stopp "utkastet ble ikke laget: $(tail -1 "$LOGG/utgivelse.log")"
    rm -rf "$ARB/ned"; gh release download "v$V" -R "$REPO" -D "$ARB/ned" >> "$LOGG/utgivelse.log" 2>&1 || stopp "utkastet kunne ikke lastes ned til kontroll"
    sha_kontroll "$ARB/ned" || stopp "SHA-256 stemmer ikke for filene i utkastet. Det er ikke publisert"
    gh release edit "v$V" -R "$REPO" --draft=false --latest >> "$LOGG/utgivelse.log" 2>&1 || stopp "utkastet ble ikke publisert: $(tail -1 "$LOGG/utgivelse.log")"
  else si "Utgivelsen v$V er publisert fra før"; fi
  [ "$(gh api "repos/$REPO/commits/v$V" --jq .sha)" = "$MAIN" ] || stopp "v$V er publisert, men peker ikke på main"
  si "Publisert: https://github.com/$REPO/releases/tag/v$V"
}

wiki() {
  si "Oppdaterer wikien"
  local navn epost; navn=$(git -C "$LOKAL" config user.name); epost=$(git -C "$LOKAL" config user.email)
  GIT_AUTHOR_NAME=$navn GIT_COMMITTER_NAME=$navn GIT_AUTHOR_EMAIL=$epost GIT_COMMITTER_EMAIL=$epost \
    "$KODE/docs/wiki/publiser.sh" "$1" > "$LOGG/wiki.log" 2>&1 || stopp "wikien ble ikke oppdatert: $(tail -1 "$LOGG/wiki.log")"
  WIKISVAR=$(tail -1 "$LOGG/wiki.log")
}

lokal_mappe() {
  si "Oppdaterer $LOKAL"
  if [ "$HVA" = ny ]; then
    mkdir -p "$LOKAL/ut"
    local f; for f in "${FILER[@]}"; do cp "$UT/$f" "$LOKAL/ut/"; done
    cp "$UT/utgivelsestekst.md" "$LOKAL/ut/utgivelsestekst-$V.md"
    if ! cmp -s "$ARB/revisjon.docx" "$DOK"; then cp "$DOK" "${DOK%.docx}.forrige.docx"; cp "$ARB/revisjon.docx" "$DOK"; fi
  fi
  git -C "$LOKAL" pull -q --ff-only origin main > "$LOGG/lokal.log" 2>&1 || stopp "alt er lagt ut, men $LOKAL ble ikke oppdatert: $(tail -1 "$LOGG/lokal.log")"
  [ "$(git -C "$LOKAL" rev-parse HEAD)" = "$MAIN" ] || stopp "alt er lagt ut, men $LOKAL er ikke lik main"
}

# ---------- Kjøringen i bakgrunnen ----------
arbeid() {
  exec 9> "$K/las"; flock -n 9 || exit 1
  trap 'stopp "uventet feil i $BASH_COMMAND (linje $LINENO). Se $LOGG"' ERR
  trap 'stopp "kjøringen ble avbrutt"' EXIT
  LOGG=$K/logg/$(date +%Y%m%d-%H%M%S)-$HVA${V:+-$V}; mkdir -p "$LOGG"; exec > "$LOGG/annet.log" 2>&1
  ARB=$K/arbeid; KODE=$ARB/kode
  kontroll; test_alt
  [ "$HVA" = endring ] || bygg
  local r
  case $HVA in
    prov)
      TIL=$ARB/wiki "$KODE/docs/wiki/publiser.sh"
      r="prøven av $V fra $GREN er bestått. Tester: $TESTER. Pakkene er bygget. Ingenting er flettet eller lagt ut";;
    ny)
      flett; utgivelse; wiki "ChipHappens $V"; lokal_mappe
      r="ChipHappens $V er ute: https://github.com/$REPO/releases/tag/v$V. Tester: $TESTER. Pull request $PR er flettet. $WIKISVAR. Revisjonsdokumentet og $LOKAL er oppdatert";;
    endring)
      flett; wiki "$(gh pr view "$PR" -R "$REPO" --json title --jq .title)"; lokal_mappe
      r="pull request $PR er flettet. Tester: $TESTER. $WIKISVAR. $LOKAL er oppdatert";;
  esac
  rm -rf "$ARB"
  trap - ERR EXIT; si "Ferdig"; echo "FERDIG: $r" > "$STATUS"
}

vent() {
  [ -f "$STATUS" ] || { echo "STOPPET: ingen kjøring er startet"; exit 1; }
  local slutt=$((SECONDS + ${VENT:-540})) s
  while s=$(cat "$STATUS"); [ "$s" = KJØRER ] && [ $SECONDS -lt $slutt ]; do
    if ! i_gang; then
      sleep 1; i_gang || [ "$(cat "$STATUS")" != KJØRER ] || echo "STOPPET: kjøringen ble avbrutt utenfra" > "$STATUS"
    else sleep 1; fi
  done
  cat "$FRAMDRIFT"; echo "$s"
  case $s in KJØRER) exit 75;; FERDIG*) exit 0;; *) exit 1;; esac
}

main() {
  HVA=${1:-}; V=''; GREN=''
  case $HVA in
    ny|prov) V=${2:-}; GREN=${3:-}; [[ $V =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || HVA='';;
    endring) GREN=${2:-};;
    vent) mkdir -p "$K"; vent;;
  esac
  [ -n "$HVA" ] && [ -n "$GREN" ] && git check-ref-format "refs/heads/$GREN" || { sed -n '4,7s/^# *//p' "${BASH_SOURCE[0]}"; echo "STOPPET: feil kommando"; exit 1; }
  mkdir -p "$K"
  if [ "${4:-}" = --i-bakgrunnen ]; then arbeid; exit; fi
  if [ -f "$STATUS" ] && [ "$(cat "$STATUS")" = KJØRER ] && i_gang; then echo "En kjøring er allerede i gang:"; vent; fi
  # bruk alltid det nyeste skriptet fra main
  if [ "$HVA" != prov ] && [ -z "${OPPDATERT:-}" ]; then
    [ "$(git -C "$LOKAL" branch --show-current)" = main ] || { echo "STOPPET: $LOKAL står ikke på main"; exit 1; }
    git -C "$LOKAL" pull -q --ff-only origin main || { echo "STOPPET: $LOKAL kunne ikke oppdateres fra main. Se feilen over"; exit 1; }
    OPPDATERT=1 exec "$SELV/gi-ut.sh" "$@"
  fi
  : > "$FRAMDRIFT"; echo KJØRER > "$STATUS"
  setsid nohup "$SELV/gi-ut.sh" "$HVA" "${V:-$GREN}" "$GREN" --i-bakgrunnen > "$K/start.log" 2>&1 < /dev/null &
  echo $! > "$PID"
  vent
}

main "$@"; exit
