#!/usr/bin/env bash
# Build the web cut of the Mandelbrot film from the silent archival master.
#
#   tools/make_web_video.sh /path/to/20261201_084906_full_v3.mp4
#
# Outputs:
#   docs/assets/film-720p.mp4        inline player (committed to the site)
#   dist/mandexplorer-1080p.mp4      release asset (not committed)
#
# Music: Erik Satie, Gymnopédies Nos. 1-3, performed by Michael Laucke.
# Public domain, via Wikimedia Commons.

set -euo pipefail

MASTER="${1:-}"
if [[ -z "$MASTER" || ! -f "$MASTER" ]]; then
  echo "usage: $0 /path/to/master.mp4" >&2
  exit 2
fi

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
MUSIC_DIR="${MUSIC_DIR:-$HOME/.cache/mandexplorer-music}"
OUT_720="$ROOT/docs/assets/film-720p.mp4"
OUT_1080="$ROOT/dist/mandexplorer-1080p.mp4"
THREADS="${THREADS:-2}"

mkdir -p "$MUSIC_DIR" "$ROOT/dist" "$ROOT/docs/assets"

fetch () {
  local url="$1" dest="$2"
  if [[ ! -s "$dest" ]]; then
    echo "fetching $(basename "$dest")"
    curl -sSL --fail -o "$dest" "$url"
  fi
}

fetch "https://upload.wikimedia.org/wikipedia/commons/a/a6/Satie_Gymnopedie_No_1_performed_by_Michael_Laucke.flac" "$MUSIC_DIR/gymnopedie1.flac"
fetch "https://upload.wikimedia.org/wikipedia/commons/3/3d/Satie_Gymnopedie_No_2_performed_by_Michael_Laucke.flac" "$MUSIC_DIR/gymnopedie2.flac"
fetch "https://upload.wikimedia.org/wikipedia/commons/d/db/Satie_Gymnopedie_No_3_performed_by_Michael_Laucke.flac" "$MUSIC_DIR/gymnopedie3.flac"

DUR="$(ffprobe -v error -show_entries format=duration -of csv=p=0 "$MASTER")"
FADE_OUT_START="$(awk -v d="$DUR" 'BEGIN { printf "%.3f", d - 4 }')"

echo "master: $MASTER"
echo "duration: $DUR s"
echo "threads: $THREADS"

# Three Gymnopédies, 4 s crossfades, trimmed to the film and faded.
AUDIO_CHAIN="[1:a]aresample=48000,aformat=sample_fmts=fltp:channel_layouts=stereo[a1];"
AUDIO_CHAIN+="[2:a]aresample=48000,aformat=sample_fmts=fltp:channel_layouts=stereo[a2];"
AUDIO_CHAIN+="[3:a]aresample=48000,aformat=sample_fmts=fltp:channel_layouts=stereo[a3];"
AUDIO_CHAIN+="[a1][a2]acrossfade=d=4:c1=tri:c2=tri[a12];"
AUDIO_CHAIN+="[a12][a3]acrossfade=d=4:c1=tri:c2=tri[a123];"
AUDIO_CHAIN+="[a123]atrim=0:${DUR},asetpts=N/SR/TB,"
AUDIO_CHAIN+="afade=t=in:st=0:d=2,afade=t=out:st=${FADE_OUT_START}:d=4,"
AUDIO_CHAIN+="loudnorm=I=-19:TP=-2:LRA=9[a]"

echo "encoding 720p web cut (capped for the repository)..."
ffmpeg -v warning -y -i "$MASTER" -i "$MUSIC_DIR/gymnopedie1.flac" \
  -i "$MUSIC_DIR/gymnopedie2.flac" -i "$MUSIC_DIR/gymnopedie3.flac" \
  -filter_complex "[0:v]scale=1280:720:flags=lanczos[v];${AUDIO_CHAIN}" \
  -map "[v]" -map "[a]" \
  -c:v libx264 -preset slow -crf 23 -maxrate 1500k -bufsize 3000k \
  -pix_fmt yuv420p -g 120 \
  -x264-params "aq-mode=3" -threads "$THREADS" \
  -c:a aac -b:a 128k -ar 48000 \
  -movflags +faststart -shortest "$OUT_720"

size720=$(stat -c %s "$OUT_720")
if [ "$size720" -gt 95000000 ]; then
  echo "error: $OUT_720 is $size720 bytes; lower the bitrate before committing" >&2
  exit 1
fi

echo "encoding 1080p release cut..."
ffmpeg -v warning -y -i "$MASTER" -i "$MUSIC_DIR/gymnopedie1.flac" \
  -i "$MUSIC_DIR/gymnopedie2.flac" -i "$MUSIC_DIR/gymnopedie3.flac" \
  -filter_complex "[0:v]scale=1920:1080:flags=lanczos[v];${AUDIO_CHAIN}" \
  -map "[v]" -map "[a]" \
  -c:v libx264 -preset slow -crf 21 -pix_fmt yuv420p -g 120 \
  -x264-params "aq-mode=3" -threads "$THREADS" \
  -c:a aac -b:a 192k -ar 48000 \
  -movflags +faststart -shortest "$OUT_1080"

echo
echo "done:"
ls -lh "$OUT_720" "$OUT_1080"
echo
echo "verify:"
ffprobe -v error -show_entries format=duration,size -of default=nw=1 "$OUT_720"
ffprobe -v error -show_entries format=duration,size -of default=nw=1 "$OUT_1080"
echo
echo "sha256:"
sha256sum "$OUT_720" "$OUT_1080"
