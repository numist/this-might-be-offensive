#!/bin/bash
# Download the maxxer world map's basemap: a world extract of the Protomaps
# daily OpenStreetMap build, written to offensive/map/tiles/world.pmtiles
# (gitignored) and served as a plain static file. See DEPLOYING, "MAP TILES".
#
#   scripts/fetch-map-tiles.sh            # maxzoom 8, about 570 MB (prod)
#   scripts/fetch-map-tiles.sh 6          # about 45 MB, plenty for local dev
#
# Needs the pmtiles CLI (brew install pmtiles, or a release binary from
# https://github.com/protomaps/go-pmtiles/releases). Safe to rerun: it writes
# a temporary file and only replaces the old extract once the new one is done.
set -euo pipefail

MAXZOOM="${1:-8}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="$ROOT/offensive/map/tiles/world.pmtiles"

if ! command -v pmtiles >/dev/null; then
	echo "pmtiles CLI not found: brew install pmtiles, or see https://github.com/protomaps/go-pmtiles/releases" >&2
	exit 1
fi

# builds are named YYYYMMDD.pmtiles; step back until one exists
for days in 0 1 2 3 4 5 6 7; do
	day="$(date -u -d "-$days day" +%Y%m%d 2>/dev/null || date -u -v-"$days"d +%Y%m%d)"
	url="https://build.protomaps.com/$day.pmtiles"
	if curl -sfI "$url" >/dev/null; then
		break
	fi
	url=""
done
if [ -z "$url" ]; then
	echo "no Protomaps build found for the last week" >&2
	exit 1
fi

mkdir -p "$(dirname "$OUT")"
echo "Extracting $url to maxzoom $MAXZOOM..."
pmtiles extract "$url" "$OUT.tmp" --maxzoom="$MAXZOOM"
mv "$OUT.tmp" "$OUT"
ls -lh "$OUT"
