#!/usr/bin/env bash
# Write one PNG of every editor state.
#
#   tools/screenshots.sh [build-dir] [destination]
#
# Defaults: build-dir `build`, destination `docs/screenshots`. `just
# screenshots` calls this script.
#
# The script builds the capture target and runs it. The capture build opens
# the editor window, applies each state that the editor defines in
# `applyCaptureState`, writes the framebuffer of that state, and quits. It
# plays no sound and needs no screen-recording permission.
#
# The images are the same on every machine:
# - DPF_SCALE_FACTOR=2 fixes the size at two pixels for one logical unit:
#   1320 x 1444.
# - The capture build shows a host rate of 48 kHz, not the rate of the local
#   audio device.
# - Every state sets all parameter values itself.
# - The pixels are written without scaling. A scaled copy makes text soft.
#
# Requirements: cmake, and one of `sips` (macOS), `magick` or `convert`
# (ImageMagick) to convert the BMP captures to PNG.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${1:-build}"
dest="${2:-docs/screenshots}"
cd "$root"

if command -v sips > /dev/null; then
    to_png() { sips -s format png "$1" --out "$2" > /dev/null; }
elif command -v magick > /dev/null; then
    to_png() { magick "$1" "$2"; }
elif command -v convert > /dev/null; then
    to_png() { convert "$1" "$2"; }
else
    echo "screenshots: install sips or ImageMagick to convert BMP to PNG" >&2
    exit 1
fi

cmake --build "$build_dir" --target NineOhNineCapture-jack

capture="$(mktemp -d)"
trap 'rm -rf "$capture"' EXIT
DPF_SCALE_FACTOR=2 NINEOHNINE_UI_CAPTURE_DIR="$capture" \
    "$build_dir/bin/NineOhNineCapture" > /dev/null

mkdir -p "$dest"
count=0
for image in "$capture"/*.bmp; do
    [ -e "$image" ] || continue
    target="$dest/$(basename "${image%.bmp}").png"
    to_png "$image" "$target"
    echo "$target"
    count=$((count + 1))
done
if [ "$count" -eq 0 ]; then
    echo "screenshots: the capture build wrote no image" >&2
    exit 1
fi
