#!/bin/bash
# Concatenate N H.264 MP4 segments without re-encoding.
# usage: splice_video_multi.sh OUT.mp4 PART1.mp4 PART2.mp4 [PART3.mp4 ...]
#
# Each segment is remuxed to MPEG-TS with PTS starting at zero, concatenated
# there, then remuxed back to MP4. Decoded frames are preserved bit-for-bit.
set -euo pipefail

if [ $# -lt 3 ]; then
  echo "usage: $0 OUT.mp4 PART1.mp4 PART2.mp4 [PART3.mp4 ...]" >&2
  exit 2
fi

out=$1
shift
parts=("$@")

for f in "${parts[@]}"; do
  if [ ! -s "$f" ]; then
    echo "missing or empty: $f" >&2
    exit 1
  fi
done

tmp=$(mktemp -d /tmp/opencode/splice.XXXXXX)
trap 'rm -rf "$tmp"' EXIT

list="$tmp/list.txt"
: > "$list"

i=0
for f in "${parts[@]}"; do
  i=$((i + 1))
  ffmpeg -v error -y -i "$f" -c copy \
    -bsf:v "setts=pts=PTS-STARTPTS" -f mpegts "$tmp/p$i.ts"
  printf "file '%s'\n" "$tmp/p$i.ts" >> "$list"
done

ffmpeg -v error -y -f concat -safe 0 -i "$list" -c copy \
  -f mpegts "$tmp/joined.ts"
ffmpeg -v error -y -i "$tmp/joined.ts" -c copy \
  -movflags +faststart "$out"

echo "wrote $out"
