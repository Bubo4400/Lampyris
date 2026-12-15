#!/usr/bin/env bash
# Remakes the GIFs used in README.md (docs/media/*.gif).
# Needs: make, ffmpeg, and a display (the recorder opens a hidden window).
# Takes about 10-15 minutes: each GIF trains its own swarm first (they run in parallel).
set -euo pipefail
cd "$(dirname "$0")/.."
make build/record >/dev/null

OUT=docs/media
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$OUT"

#      name            map epochs mode overlap seconds view  caption
JOBS=(
  "untrained        0   0      0    0       12      0     Epoch 1: untrained, everyone does their own thing"
  "trained-swarm    0   120    0    0       16      0     After 120 epochs: swarm learning"
  "zigzag-swarm     1   150    0    0       20      0     Zigzag after 150 epochs: swarm learning"
  "standard-ai      0   120    1    0       16      0     After 120 epochs: standard AI (neural net + GA)"
  "overlap          3   150    0    1       16      0     Gates after 150 epochs: overlap ON"
  "ui               2   100    0    0       14      1     "
)

record() {
  read -r name map epochs mode overlap seconds view caption <<<"$1"
  mkdir -p "$TMP/$name"
  ./build/record "$map" "$epochs" "$mode" "$overlap" "$seconds" "$view" "$TMP/$name" "$caption" >/dev/null
  local width=720
  [ "$view" = 1 ] && width=900
  ffmpeg -loglevel error -y -framerate 20 -i "$TMP/$name/frame_%04d.png" \
    -vf "format=rgb24,scale=${width}:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=128:stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=4:diff_mode=rectangle" \
    -loop 0 "$OUT/$name.gif"
  echo "made $OUT/$name.gif ($(du -h "$OUT/$name.gif" | cut -f1))"
}

for job in "${JOBS[@]}"; do record "$job" & done
wait
