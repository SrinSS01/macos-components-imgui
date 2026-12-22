#!/bin/sh
# Run from the project root in an interactive macOS session.
set -eu
out=${1:-build/web-player}
mkdir -p "$out"
swiftc -parse-as-library reference/measurements/player/WebPlayer.swift -o "$out/web"
ffmpeg -loglevel error -n -f lavfi -i color=c=0x406080:s=856x480:r=24 \
  -f lavfi -i anullsrc=r=48000:cl=stereo -t 120 -c:v libx264 -preset ultrafast \
  -pix_fmt yuv420p -c:a aac "$out/sample.mp4"
for width in 320 480 640 856 1280; do
  "$out/web" "$out/sample.mp4" "$out/$width" "$width" --dark --idle
done
