#!/usr/bin/env bash
# Build the ParcelSense Lab 4 offline evidence videos.
#
#   1. ParcelSense_Offline_Demo_5min_2026-12-08.mp4  chaptered evidence reel
#   2. ParcelSense_Offline_PowerBank_2026-12-08.mp4  battery run, gated audio
#   3. ParcelSense_Lab4_Final.mp4                    film + 16 s offline beat
#
# Audio is gated per clip: the measured room tone is muted, buzzer and handling
# events pass. Thresholds come from each clip's 100 ms RMS profile.
set -euo pipefail

cd "$(dirname "$0")/.."
HW="evidence/hardware"
CARDS=".local/video_cards"
TMP=".local/avbuild"
mkdir -p "$TMP"

gate () {  # $1 = threshold dB string
  echo "highpass=f=90,agate=threshold=${1}:ratio=20:attack=4:release=320:range=0.0,alimiter=limit=0.95,aresample=44100"
}
VENC=(-c:v libx264 -preset medium -crf 22 -pix_fmt yuv420p -r 30)
VENC_HI=(-c:v libx264 -preset medium -crf 18 -pix_fmt yuv420p -r 30)
AENC=(-c:a aac -b:a 160k -ac 2 -ar 44100)

python tools/render_evidence_cards.py
python -c "
from PIL import Image, ImageDraw
m = Image.new('L', (564, 984), 0)
ImageDraw.Draw(m).rounded_rectangle((0, 0, 563, 983), radius=14, fill=255)
m.save('$CARDS/panel_mask.png')
"

echo "== 1/5 battery run: gated audio"
cp -n "$HW/ParcelSense_Offline_PowerBank_2026-12-08.mp4" "$TMP/powerbank_source.mp4"
ffmpeg -v error -y -i "$TMP/powerbank_source.mp4" -map 0:v -map 0:a -c:v copy \
  -af "$(gate -40dB)" "${AENC[@]}" -movflags +faststart "$TMP/pb_gated.mp4"
mv "$TMP/pb_gated.mp4" "$HW/ParcelSense_Offline_PowerBank_2026-12-08.mp4"

echo "== 2/5 reel chapters"
fit="scale=1450:816:force_original_aspect_ratio=decrease,pad=1451:816:(ow-iw)/2:(oh-ih)/2:color=0x09131A,setsar=1,fps=30"

chapter () {  # $1=clip $2=band $3=duration $4=threshold $5=out
  ffmpeg -v error -y -loop 1 -framerate 30 -i "$CARDS/reel_bg.png" \
    -i "$1" -loop 1 -framerate 30 -i "$CARDS/$2" \
    -filter_complex "[0:v][2:v]overlay=234:136[bg];[1:v]$fit[v];[bg][v]overlay=234:200[o];[1:a]$(gate "$4")[a]" \
    -map "[o]" -map "[a]" -t "$3" "${VENC[@]}" "${AENC[@]}" "$5"
}

ffmpeg -v error -y -loop 1 -framerate 30 -i "$CARDS/reel_intro.png" \
  -f lavfi -t 7 -i anullsrc=r=44100:cl=stereo -t 7 "${VENC[@]}" "${AENC[@]}" "$TMP/s0.mp4"

chapter "$HW/ParcelSense_Offline_PowerBank5min_2026-12-09.mp4" band1.png 306 -30dB "$TMP/s1.mp4"
chapter "$HW/ParcelSense_Service_Demo_2026-12-08.mp4"      band2.png  10 -30dB "$TMP/s2.mp4"
chapter "$HW/ParcelSense_Handling_Demo_2026-12-08.mp4"     band3.png  42 -30dB "$TMP/s2b.mp4"

echo "== 3/5 concat reel (no alternate takes, recorded clips only)"
cd "$TMP"
printf "file '%s'\n" s0.mp4 s1.mp4 s2.mp4 s2b.mp4 > list.txt
ffmpeg -v error -y -f concat -safe 0 -i list.txt -c copy -movflags +faststart \
  "../../$HW/ParcelSense_Offline_Demo_2026-12-09.mp4"
cd - > /dev/null

echo "== 4/5 film offline beat (16 s, live board + power-bank inset)"
ffmpeg -v error -y -loop 1 -framerate 30 -i "$CARDS/beat.png" \
  -ss 63.5 -t 16 -i "$HW/ParcelSense_Offline_PowerBank_2026-12-08.mp4" \
  -loop 1 -framerate 30 -i "$CARDS/panel_mask.png" \
  -filter_complex "[1:v]crop=330:576:295:0,scale=564:984:flags=lanczos,setsar=1,fps=30[v];[v][2:v]alphamerge[m];[0:v][m]overlay=1248:48[o];[1:a]$(gate -40dB)[a]" \
  -map "[o]" -map "[a]" -t 16 "${VENC_HI[@]}" "${AENC[@]}" "$TMP/beat.mp4"

echo "== 5/5 extend the lab film"
cp -n "$HW/ParcelSense_Lab4_Final.mp4" "$TMP/film_original.mp4"
ffmpeg -v error -y -i "$TMP/film_original.mp4" -i "$TMP/beat.mp4" \
  -filter_complex "[0:v][1:v]concat=n=2:v=1:a=0[v];\
[0:a]$(gate -20dB),afade=t=out:st=75.7:d=1.3,apad=pad_dur=16[a0];\
[a0][1:a]amix=inputs=2:duration=longest:normalize=0[a]" \
  -map "[v]" -map "[a]" "${VENC_HI[@]}" "${AENC[@]}" -movflags +faststart "$TMP/film_new.mp4"
mv "$TMP/film_new.mp4" "$HW/ParcelSense_Lab4_Final.mp4"

echo "== durations"
for f in "$HW/ParcelSense_Offline_Demo_2026-12-09.mp4" \
         "$HW/ParcelSense_Offline_PowerBank_2026-12-08.mp4" \
         "$HW/ParcelSense_Lab4_Final.mp4"; do
  printf "%s  " "$(basename "$f")"
  ffprobe -v error -show_entries format=duration -of csv=p=0 "$f"
done
