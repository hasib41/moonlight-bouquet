#!/usr/bin/env bash
# Builds moonlight-bouquet.mp4 (16 s, 1080x1920, with sound).
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
python3 src/fetch_fonts.py
g++ -O3 -march=native -ffast-math -shared -fPIC -o build/renderer.so src/renderer.cpp
python3 src/music.py
ffmpeg -v error -y -i build/music.wav -af "loudnorm=I=-14:TP=-1.5:LRA=11,volume=-1dB" -ar 48000 build/music_loud.wav
# two halves side by side, then joined without re-encoding
python3 src/render.py video 0 240 build/a.mp4 & first=$!
python3 src/render.py video 240 480 build/b.mp4
wait "$first"
printf "file a.mp4\nfile b.mp4\n" > build/list.txt
ffmpeg -v error -y -f concat -i build/list.txt -i build/music_loud.wav -map 0:v -map 1:a \
  -c:v copy -c:a aac -b:a 256k -t 16 -movflags +faststart moonlight-bouquet.mp4
echo "done: moonlight-bouquet.mp4"
