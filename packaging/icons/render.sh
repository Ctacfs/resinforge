#!/bin/sh
# Renders the application icon (assets/icons/resintinker-icon.svg, without a background) to PNG sizes and a
# Windows .ico, and copies the scalable and the monochrome (symbolic) icons. Needs rsvg-convert and ImageMagick (magick).
# Re-run after changing the icons in assets/icons; the outputs are committed so builds need no extra tools.
set -eu
cd "$(dirname "$0")"
src=../../assets/icons
name=io.github.deepfoundry.ResinTinker
cp "$src/resintinker-icon.svg" "$name.svg"
cp "$src/resintinker-icon-mono.svg" "$name-symbolic.svg"
for s in 16 24 32 48 64 128 256 512; do
    rsvg-convert -w "$s" -h "$s" "$name.svg" -o "$name-$s.png"
done
magick "$name-16.png" "$name-24.png" "$name-32.png" "$name-48.png" "$name-64.png" "$name-128.png" \
    "$name-256.png" resintinker.ico
