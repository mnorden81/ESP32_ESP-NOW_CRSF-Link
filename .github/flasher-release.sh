#!/bin/sh
# Web-Flasher: haengt die uebergebenen Dateien an ein GitHub-Release.
#
# - Ausgeloest durch ein veroeffentlichtes Release: an genau dieses Release.
# - Ausgeloest durch einen Push auf main: Die Version steht in der ersten
#   Zeile "## vX.YY" der CHANGELOG.md. Gibt es dafuer noch kein Release
#   (v0.3 und v0.3.0 gelten als gleich, Gross-/Kleinschreibung egal), wird es
#   automatisch angelegt und veroeffentlicht. Gibt es schon eins, passiert
#   nichts; die freigegebene Firmware wird nie ueberschrieben.
#
# Aufruf: sh .github/flasher-release.sh datei1 [datei2 ...]
# Umgebung: GH_TOKEN, RELEASE_TAG (nur beim Release-Ereignis)
set -eu
REPO="$GITHUB_REPOSITORY"

if [ -n "${RELEASE_TAG:-}" ]; then
  TAG="$RELEASE_TAG"
else
  VER=$(grep -m1 -oE '^## [vV][0-9][0-9.]*[0-9]' CHANGELOG.md | cut -c4-) || true
  if [ -z "$VER" ]; then
    echo "Keine Version (## vX.YY) in CHANGELOG.md gefunden, kein Release."
    exit 0
  fi
  TAG="v${VER#[vV]}"
  norm() { echo "$1" | tr 'A-Z' 'a-z' | sed -E 's/^v//; s/^([0-9]+\.[0-9]+)(\.0)+$/\1/'; }
  WANT=$(norm "$TAG")
  FOUND=""
  for row in $(gh api "repos/$REPO/releases" --paginate --jq '.[] | .tag_name + "|" + .target_commitish'); do
    if [ "$(norm "${row%%|*}")" = "$WANT" ]; then FOUND="$row"; break; fi
  done
  if [ -n "$FOUND" ] && [ "${FOUND#*|}" != "$GITHUB_SHA" ]; then
    echo "Version ${FOUND%%|*} ist schon freigegeben, nichts zu tun."
    exit 0
  fi
  if [ -n "$FOUND" ]; then
    TAG="${FOUND%%|*}"   # in diesem Lauf von einem anderen Board angelegt
  else
    # Text des Releases = Abschnitt dieser Version aus der CHANGELOG.md
    awk '/^## /{if(f)exit; f=1; next} f' CHANGELOG.md > release-notes.md
    gh release create "$TAG" --repo "$REPO" --target "$GITHUB_SHA" \
      --title "$TAG" --notes-file release-notes.md \
      || echo "Release $TAG gleichzeitig von einem anderen Board angelegt."
  fi
fi

gh release upload "$TAG" "$@" --clobber --repo "$REPO"
echo "Angehaengt an Release $TAG: $*"
