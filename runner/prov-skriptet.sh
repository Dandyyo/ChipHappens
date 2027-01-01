#!/bin/bash
# Prøver gi-ut.sh med lokale repoer og etterlikninger av gh og docker. Ingenting går ut på nettet. Tar under ett minutt.
# Kjør den etter hver endring i mappen runner/.
set -uo pipefail
ROT=$(cd "$(dirname "$0")/.." && pwd); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
export HOME=$T/hjem RUNNER_MAPPE=$T/k WIKI=$T/wiki.git FALSK=$T VENT=60 GIT_CONFIG_NOSYSTEM=1; mkdir -p "$HOME" "$T/bin" "$T/utg"
git config --global user.name Test; git config --global user.email test@example.com; git config --global init.defaultBranch main; git config --global advice.detachedHead false
FEIL=0
sjekk() { if eval "$2"; then echo "  ok    $1"; else echo "  FEIL  $1"; FEIL=1; [ -z "${3:-}" ] || echo "$3" | sed 's/^/        /'; fi; }

# --- et lite prosjekt med samme form som det ekte
git init -q --bare "$T/gh.git"; git init -q --bare "$WIKI"
git clone -q "$WIKI" "$T/x" 2>/dev/null; (cd "$T/x"; echo a > Home.md; git add .; git commit -qm a; git push -q origin HEAD:main); rm -rf "$T/x"
git clone -q "$T/gh.git" "$T/dev" 2>/dev/null; cd "$T/dev"
mkdir -p cpp/tests docs/wiki docs/revisjon testdata/privat; cp -r "$ROT/runner" .; cp "$ROT/oppsett.sh" .; cp "$ROT/docs/wiki/publiser.sh" docs/wiki/
printf 'ut/\ndokumentasjon/\ntestdata/privat/*\n!testdata/privat/LES-MEG.md\n' > .gitignore; cp "$ROT/.gitattributes" .
echo x > testdata/privat/LES-MEG.md; echo '# Hjem' > docs/wiki/Home.md; echo 1.0.0 > cpp/VERSJON; echo kode > cpp/a.cpp; echo '## Nytt i 1.0.0' > cpp/README.md
mkdir cpp/z; for i in $(seq 900); do echo $i > "cpp/z/så-mange-filer-at-listen-ikke-får-plass-i-et-rør-$i"; done  # som i det ekte repoet
git add -A; git commit -qm start; git push -q origin HEAD:main
git clone -q "$T/gh.git" "$T/lokal"; L=$T/lokal; mkdir -p "$L/dokumentasjon"; echo hemmelig > "$L/testdata/privat/integrex-test.eia"; printf 'G0 X1\r\nM30\r\n' > "$L/testdata/privat/fra-maskinen.eia"
python3 - "$L/dokumentasjon/ChipHappens - revisjonshistorikk.docx" <<'P'
import sys, zipfile
t = lambda s: f'<w:tc><w:p><w:r><w:t>{s}</w:t></w:r></w:p></w:tc>'
r = lambda *a: '<w:tr>' + ''.join(map(t, a)) + '</w:tr>'
x = '<w:p><w:r><w:t>1. jan. 2026 · Test</w:t></w:r></w:p><w:tbl>' + r('Versjon', 'Plattform', 'Hovedinnhold') + r('1.0.0', 'C++', 'gammelt') + '</w:tbl>'
x += '<w:p><w:pPr><w:pStyle w:val="ListParagraph"/><w:numPr>n</w:numPr></w:pPr></w:p><w:p><w:r><w:t>Kjente begrensninger</w:t></w:r></w:p>'
zipfile.ZipFile(sys.argv[1], 'w').writestr('word/document.xml', x)
P

# --- etterlikninger
cat > "$T/bin/docker" <<'P'
#!/bin/bash
echo "$*" >> $FALSK/docker.logg
case "$1 $*" in
  *kjor.sh*) [ -z "${NYMAIN:-}" ] || (rm -rf $FALSK/n; git clone -q $FALSK/gh.git $FALSK/n; cd $FALSK/n; echo n > cpp/n.cpp; git add .; git commit -qm "flettet imens"; git push -q origin HEAD:main)
    n=${HOPP:-0}; echo "67 bestått, ${TESTFEIL:-0} feilet, $n hoppet over på 9 s."; [ "${TESTFEIL:-0}" = 0 ] || { echo "FEIL: gui-okt"; exit 1; };;
  *build-release.sh*) for a in "$@"; do case $a in */kode:*) k=${a%%:*};; esac; done; V=$(cat $k/cpp/VERSJON); mkdir -p $k/ut; cd $k/ut
    for s in alle-filer.zip Windows.exe Linux.AppImage Linux.tar.gz; do echo $s > ChipHappens-$V-$s; done
    git -C $k archive --format=zip -o $k/ut/ChipHappens-$V-kildekode.zip HEAD
    { echo tekst; sha256sum ChipHappens-$V-{alle-filer.zip,Windows.exe,Linux.AppImage,Linux.tar.gz}; } > utgivelsestekst.md;;
esac
P
cat > "$T/bin/gh" <<'P'
#!/bin/bash
echo "$*" >> $FALSK/gh.logg; U=$FALSK/utg; G="git --git-dir=$FALSK/gh.git"
case "$1 $2" in
  "api repos/Dandyyo/ChipHappens") echo ok;;
  "api repos/Dandyyo/ChipHappens/commits/"*) $G rev-parse "${2##*/}^{commit}";;
  "pr list") s=$($G rev-parse "refs/heads/$6"); st=OPEN; $G merge-base --is-ancestor $s main && st=MERGED; [ -e $FALSK/ingen-pr ] && echo " null null" || echo "7 $st $s";;
  "pr view") echo "En tittel";;
  "pr merge") rm -rf $FALSK/m; git clone -q $FALSK/gh.git $FALSK/m; cd $FALSK/m; git merge -q --no-ff -m flett "$8" && git push -q origin main;;
  "release view") [ -e $U/$3 ] || exit 1; [ -e $U/$3/publisert ] && echo false || echo true;;
  "release delete") rm -rf $U/$3;;
  "release create") mkdir -p $U/$3; echo "$8" > $U/$3/mal; shift 12; cp "$@" $U/v$(ls | sed -n 's/ChipHappens-\(.*\)-Windows.exe/\1/p')/;;
  "release download") mkdir -p "$7"; cp $U/$3/ChipHappens* "$7"; [ -z "${ODELAGT:-}" ] || echo x >> "$7/$(ls "$7" | head -1)";;
  "release edit") touch $U/$3/publisert; $G tag $3 $(cat $U/$3/mal);;
  *) echo "ukjent gh: $*" >&2; exit 1;;
esac
P
chmod +x "$T"/bin/*; export PATH=$T/bin:$PATH
gren() { git -C "$T/dev" fetch -q; git -C "$T/dev" checkout -q -B "$1" origin/main; }
lagre() { git -C "$T/dev" add -A -f .; git -C "$T/dev" commit -qm "$1"; git -C "$T/dev" push -qf origin HEAD; }
versjon() { mkdir -p docs/revisjon; echo "$1" > cpp/VERSJON; echo "## Nytt i $1" >> cpp/README.md; printf 'Kort\n\nIngress\n\n- Punkt & mer\n- {tester} tester\n' > "docs/revisjon/$1.md"; echo "$1" >> docs/wiki/Home.md; }
kjor() { UTSKRIFT=$("$L/runner/gi-ut.sh" "$@" 2>&1); KODE=$?; SISTE=$(echo "$UTSKRIFT" | tail -1); }
stopper() { sjekk "stopper: $1" '[ $KODE = 1 ] && [[ $SISTE == STOPPET:*"'"$2"'"* ]]' "$UTSKRIFT"; }
ute() { git --git-dir="$T/gh.git" rev-parse main; ls "$T/utg"; }
D="$L/dokumentasjon/ChipHappens - revisjonshistorikk.docx"

gren v110; versjon 1.1.0; echo ny > cpp/a.cpp; lagre v110; START=$(ute)
kjor ny 1.1.0; stopper "manglende gren i kommandoen" "feil kommando"
kjor ny 1.1.0 finnes-ikke; stopper "ukjent gren" "finner ikke grenen"
kjor ny 1.2.0 v110; stopper "feil versjonsnummer" "ikke 1.2.0"
kjor endring v110; stopper "ny versjon lagt ut som endring" "Bruk «ny 1.1.0"
touch "$T/ingen-pr"; kjor ny 1.1.0 v110; stopper "ingen pull request" "ingen pull request"; rm "$T/ingen-pr"
echo mitt >> "$L/cpp/a.cpp"; kjor ny 1.1.0 v110; stopper "ulagrede endringer i den lokale mappen" "ulagrede endringer"; git -C "$L" checkout -q .
TESTFEIL=1 kjor ny 1.1.0 v110; stopper "en test feiler" "gui-okt"
HOPP=3 kjor ny 1.1.0 v110; stopper "tester er hoppet over" "ikke alle testene"
cp "$L/testdata/privat/integrex-test.eia" cpp/hei.txt; lagre privat; kjor ny 1.1.0 v110; stopper "privat fil under et annet navn" "annet navn"
git rm -qf cpp/hei.txt; echo modell > del.STEP; lagre modell; kjor ny 1.1.0 v110; stopper "modell utenfor testmappene" "del.STEP"
# tatt bort igjen på grenen, men fremdeles i historikken som flettes inn i main
git rm -qf del.STEP; lagre bort; kjor ny 1.1.0 v110; stopper "modell i en tidligere commit" "tidligere commit på grenen har en fil som ikke skal være offentlig: del.STEP"
gren v110; cp "$L/testdata/privat/integrex-test.eia" cpp/hei.txt; lagre privat; git rm -qf cpp/hei.txt; versjon 1.1.0; echo ny > cpp/a.cpp; lagre bort
kjor ny 1.1.0 v110; stopper "privat fil i en tidligere commit" "private filene ligger i en tidligere commit"
gren v110; cp "$L/testdata/privat/fra-maskinen.eia" cpp/hei.txt; lagre linjeskift; kjor ny 1.1.0 v110; stopper "privat fil der git har byttet linjeskiftene" "annet navn"
gren v110; versjon 1.1.0; sed -i 's/Ingress/Besto {tester}/; s/^- {tester}.*/- Testet/' docs/revisjon/1.1.0.md; lagre tester; kjor ny 1.1.0 v110; stopper "{tester} bare i ingressen, der den ikke byttes" "har feil form"
mkdir -p testdata/Ø; echo aksel > "testdata/Ø/Ø50 aksel.STEP"; lagre modell; kjor ny 1.1.0 v110; stopper "modell med æøå og mellomrom i navnet" "Ø50 aksel.STEP"
gren v110; versjon 1.1.0; echo ny > cpp/a.cpp; lagre v110
sjekk "ingenting er lagt ut etter stoppene" '[ "$START" = "$(ute)" ]'

kjor prov 1.1.0 v110; sjekk "prøven blir ferdig uten å legge ut noe" '[ $KODE = 0 ] && [ "$START" = "$(ute)" ] && [ ! -e "$L/ut" ]' "$UTSKRIFT"
ODELAGT=1 kjor ny 1.1.0 v110; stopper "ødelagt opplasting" "SHA-256 stemmer ikke"
sjekk "utkastet er ikke publisert" '[ ! -e "$T/utg/v1.1.0/publisert" ]'
: > "$T/docker.logg"; kjor ny 1.1.0 v110
sjekk "fortsetter etter stoppen og blir ferdig" '[ $KODE = 0 ] && [[ $SISTE == "FERDIG: ChipHappens 1.1.0 er ute"* ]]' "$UTSKRIFT"
sjekk "testene og byggingen ble ikke gjort om igjen" '! grep -q "kjor.sh\|build-release" "$T/docker.logg"'
sjekk "utgivelsen peker på main" '[ "$(git --git-dir="$T/gh.git" rev-parse v1.1.0)" = "$(git --git-dir="$T/gh.git" rev-parse main)" ] && [ -e "$T/utg/v1.1.0/publisert" ]'
sjekk "wikien er oppdatert" 'git --git-dir="$WIKI" show main:Home.md | grep -q 1.1.0'
sjekk "den lokale mappen er lik main og har pakkene" '[ "$(cat "$L/cpp/VERSJON")" = 1.1.0 ] && [ -s "$L/ut/ChipHappens-1.1.0-Windows.exe" ] && [ -s "$L/ut/utgivelsestekst-1.1.0.md" ]'
sjekk "revisjonsdokumentet har versjonen, og det forrige er tatt vare på" 'unzip -p "$D" word/document.xml | grep -q "Versjon 1.1.0.*Punkt &amp; mer.*67 tester.*Kjente" && [ -s "${D%.docx}.forrige.docx" ]'
sleep 2; kjor ny 1.1.0 v110; sjekk "samme kommando en gang til gjør ingen skade" '[ $KODE = 0 ] && [ "$(unzip -p "$D" word/document.xml | grep -o "Versjon 1.1.0" | wc -l)" = 1 ]' "$UTSKRIFT"
sjekk "den forrige utgaven av revisjonsdokumentet er fremdeles den uten versjonen" '! unzip -p "${D%.docx}.forrige.docx" word/document.xml | grep -q "Versjon 1.1.0"'

gren tekst; echo mer >> docs/wiki/Home.md; lagre tekst; : > "$T/docker.logg"
kjor endring tekst; sjekk "endring av bare tekst: flettet uten tester og utgivelse" '[ $KODE = 0 ] && ! grep -q kjor.sh "$T/docker.logg" && [ "$(ls "$T/utg")" = v1.1.0 ] && grep -q mer "$L/docs/wiki/Home.md"' "$UTSKRIFT"
gren tekst3; echo mer > docs/wiki/Måling.md; lagre tekst3; : > "$T/docker.logg"
kjor endring tekst3; sjekk "endring av en wikiside med æøå i navnet: uten tester" '[ $KODE = 0 ] && ! grep -q kjor.sh "$T/docker.logg"' "$UTSKRIFT"
gren flyttet; mkdir -p cpp/b; seq 50 > cpp/b/b.cpp; lagre b; git push -q origin HEAD:main; gren flyttet; git mv cpp/b/b.cpp docs/b.txt; lagre flyttet
TESTFEIL=5 kjor endring flyttet; stopper "kode som er flyttet til docs, blir testet" "testene feilet"
gren samtidig; echo s > cpp/a.cpp; lagre samtidig; FOR=$(git --git-dir="$T/gh.git" rev-list --count main)
NYMAIN=1 kjor endring samtidig; stopper "noe annet er flettet inn mens testene gikk" "main er endret"
sjekk "og grenen er ikke flettet" '[ $(git --git-dir="$T/gh.git" rev-list --count main) = $((FOR + 1)) ]'
# maskinen er startet på nytt midt i en kjøring, og nummeret til prosessen er tatt i bruk av et annet program
sleep 60 & echo $! > "$RUNNER_MAPPE/pid"; echo KJØRER > "$RUNNER_MAPPE/status"; VENT=3 kjor vent; stopper "kjøringen er borte, men nummeret er i bruk" "avbrutt"; kill %1
git -C "$L" checkout -q -b annen HEAD~1; FOR=$(git -C "$L" rev-parse HEAD); kjor endring gammel; stopper "den lokale mappen står på en annen gren" "står ikke på main"
sjekk "og grenen der er ikke flyttet" '[ "$(git -C "$L" rev-parse HEAD)" = "$FOR" ]'; git -C "$L" checkout -q main
gren gammel; echo z > cpp/b.cpp; lagre gammel; gren kode; echo y > cpp/a.cpp; lagre kode
kjor endring kode; sjekk "endring av kode: testene kjøres" '[ $KODE = 0 ] && grep -q kjor.sh "$T/docker.logg"' "$UTSKRIFT"
# etter flettingen er main lik grenen: det skal ikke se ut som om ingenting er endret
gren kode2; echo y2 > cpp/a.cpp; lagre kode2; mv "$WIKI" "$WIKI.bort"; kjor endring kode2; stopper "wikien feiler etter flettingen" "wikien ble ikke oppdatert"; mv "$WIKI.bort" "$WIKI"
kjor endring kode2; sjekk "en gang til: testene er bestått fra før" '[ $KODE = 0 ] && [[ $SISTE == *"Tester: 67 bestått"* ]]' "$UTSKRIFT"
gren kode3; echo y3 > cpp/a.cpp; lagre kode3; gh pr merge 7 -R x --merge --match-head-commit "$(git rev-parse HEAD)" 2>/dev/null
TESTFEIL=5 kjor endring kode3; stopper "kode som er flettet for hånd, blir testet" "testene feilet"
gren kode4; echo y4 > cpp/a.cpp; lagre kode4; echo mer >> docs/wiki/Home.md; lagre tekst; git push -q origin HEAD:main
TESTFEIL=5 kjor endring kode4; stopper "kode flettet uten egen flettecommit, blir testet" "testene feilet"
gren tekst2; echo mer >> docs/wiki/Home.md; lagre tekst2; gh pr merge 7 -R x --merge --match-head-commit "$(git rev-parse HEAD)" 2>/dev/null
TESTFEIL=5 kjor endring tekst2; sjekk "tekst som er flettet for hånd, trenger ikke testene" '[ $KODE = 0 ] && [[ $SISTE == *"ikke kjørt (bare tekst er endret)"* ]]' "$UTSKRIFT"
kjor endring gammel; stopper "gren som mangler det nyeste fra main" "mangler det nyeste"
[ $FEIL = 0 ] && echo "ALT OK" || echo "FEIL"; exit $FEIL
