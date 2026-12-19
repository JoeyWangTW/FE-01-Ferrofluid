#!/bin/sh
set -eu
mkdir -p build
c++ -std=c++17 -O2 -I Ferrofluid tools/preview.cpp -o build/preview
mode=--compare
output=FE01-motion.mp4
labels="FLUID EQ PULSE FLOW"
if [ "${1:-}" = --flow ]; then
  mode=--flow
  output=FE01-flow.mp4
  labels="TIDE FALL BLOOM BRAID"
fi
build/preview build/compare.pcm "$mode" >build/compare.rgb
font="/System/Library/Fonts/Supplemental/Arial Bold.ttf"
fx="scale=1280:960:flags=lanczos,drawbox=x=638:y=0:w=4:h=960:color=0x252827:t=fill,drawbox=x=0:y=478:w=1280:h=4:color=0x252827:t=fill"
set -- $labels
for entry in "$1 22 18" "$2 662 18" "$3 22 498" "$4 662 498"; do
  set -- $entry
  fx="$fx,drawtext=fontfile=$font:text=$1:fontsize=21:x=$2:y=$3:fontcolor=0x202222"
done
ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb565be -s 640x480 -r 25 -i build/compare.rgb -f s16le -ar 16000 -ac 1 -i build/compare.pcm -c:a aac -b:a 96k -c:v libx264 -vf "$fx" -pix_fmt yuv420p -crf 16 -movflags +faststart "$output"
