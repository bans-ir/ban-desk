#!/usr/bin/env bash
# Regenerate the desktop app icons from branding/bandesk-icon.svg.
# Needs: rsvg-convert (librsvg2-bin), ImageMagick, png2icns (icnsutils).
set -euo pipefail
cd "$(dirname "$0")/.."
SVG=branding/bandesk-icon.svg
RES=apps/desktop/resources
TMP=$(mktemp -d); trap "rm -rf $TMP" EXIT

for s in 16 24 32 48 64 96 128 256 512; do
  rsvg-convert -w $s -h $s "$SVG" -o "$RES/linux/crossdesk_${s}x${s}.png"
done

for s in 16 24 32 48 64 128 256; do rsvg-convert -w $s -h $s "$SVG" -o "$TMP/ico_$s.png"; done
magick "$TMP"/ico_16.png "$TMP"/ico_24.png "$TMP"/ico_32.png "$TMP"/ico_48.png \
       "$TMP"/ico_64.png "$TMP"/ico_128.png "$TMP"/ico_256.png "$RES/windows/crossdesk.ico"

for s in 16 32 128 256 512 1024; do rsvg-convert -w $s -h $s "$SVG" -o "$TMP/icns_$s.png"; done
png2icns "$RES/macos/crossdesk.icns" "$TMP"/icns_{16,32,128,256,512,1024}.png >/dev/null

echo "Icons regenerated from $SVG"
