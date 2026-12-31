#!/bin/bash
# Legger sidene i docs/wiki ut på wikien. Bruk: docs/wiki/publiser.sh [melding]
# Kjør den etter at endringene er flettet inn i main: bildene hentes derfra.
# Med TIL=mappe skrives sidene bare til mappen, uten å legges ut.
set -euo pipefail
cd "$(dirname "$0")"
WIKI=${WIKI:-https://github.com/Dandyyo/ChipHappens.wiki.git}
RAW=https://raw.githubusercontent.com/Dandyyo/ChipHappens/main/docs
if [ -n "${TIL:-}" ]; then D=$TIL; mkdir -p "$D"; else T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; git clone -q "$WIKI" "$T/wiki"; D=$T/wiki; fi
for f in *.md; do
  # wikien vil ha lenker uten .md, og bildene med full adresse
  sed -E "s#\]\(\.\./bilder/#](${RAW}/bilder/#g; s#\]\(bilder/#](${RAW}/wiki/bilder/#g; s#\]\(([^):/]+)\.md(\#[^)]*)?\)#](\1\2)#g" "$f" > "$D/$f"
done
[ -n "${TIL:-}" ] && exit 0
cd "$D"
git add -A
if git diff --cached --quiet; then echo "Wikien er allerede oppdatert"; exit 0; fi
git commit -q -m "${1:-Oppdater wikien}"
git push -q origin HEAD
echo "Wikien er oppdatert"
