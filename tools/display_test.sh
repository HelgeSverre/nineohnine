#!/usr/bin/env bash
# Move the editor window between displays and capture it after each move.
#
#   tools/display_test.sh [build-dir] [destination] [positions]
#
# macOS only. Defaults: build-dir `build`, destination a new temporary
# directory, positions for a Retina display at the left of a 1x display.
#
# `positions` is a list "x,y;x,y". The numbers are in pixels of the display
# that the window is on: on a 2x display, 400 is 200 points from the left.
#
# The script runs the capture build, which plays no sound. For each move it
# prints the editor size in pixels and writes a PNG of the window. Look at
# the PNG files: the editor must fill its window in every one.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${1:-build}"
dest="${2:-$(mktemp -d)}"
positions="${3:-400,300;4200,300;400,300;4200,300}"
cd "$root"
[ "$(uname)" = Darwin ] || { echo "display_test is macOS only" >&2; exit 1; }

cmake --build "$build_dir" --target NineOhNineCapture-jack > /dev/null
mkdir -p "$dest"
log="$dest/log.txt"
: > "$log"

NINEOHNINE_UI_MOVE="$positions" "$build_dir/bin/NineOhNineCapture" > "$log" 2>&1 &
editor=$!
trap 'kill "$editor" 2> /dev/null || true' EXIT

# The id of the editor window.
finder="$dest/window.swift"
cat > "$finder" <<'SWIFT'
import CoreGraphics
let all = CGWindowListCopyWindowInfo([.optionAll], kCGNullWindowID) as! [[String: Any]]
for w in all {
    if let owner = w[kCGWindowOwnerName as String] as? String, owner == "NineOhNineCapture",
       let b = w[kCGWindowBounds as String] as? [String: Any],
       let width = b["Width"] as? Double, width >= 600 {
        print(w[kCGWindowNumber as String] as! Int)
    }
}
SWIFT
sleep 1
window="$(swift "$finder" 2> /dev/null | head -1)"
[ -n "$window" ] || { echo "display_test: no editor window" >&2; exit 1; }

capture() {
    screencapture -x -o -l "$window" "$dest/$1.png"
    sips -g pixelWidth -g pixelHeight "$dest/$1.png" |
        awk '/pixel/ { printf "%s ", $2 } END { print "" }'
}

echo "opened: window pixels $(capture 0-opened)"
moves="$(awk -F';' '{ print NF }' <<< "$positions")"
done_moves=0
for _ in $(seq 1 400); do
    count="$(grep -c '^size' "$log" || true)"
    if [ "$count" -gt "$done_moves" ]; then
        done_moves="$count"
        report="$(grep -E '^(move|size)' "$log" | sed -n "$((2 * count - 1)),$((2 * count))p" | tr '\n' ' ')"
        echo "$report| window pixels $(capture "$count-moved")"
    fi
    [ "$done_moves" -ge "$moves" ] && break
    sleep 0.15
done
echo "$dest"
