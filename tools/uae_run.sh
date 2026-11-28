#!/bin/sh
# Run FS-UAE headless (Xvfb) with the three POD disks and take screenshots.
# usage: uae_run.sh DISK1.adf OUTDIR SECONDS [INTERVAL]
# The licensed Kickstart ROM is read from KICK (not part of the repo).
D1=$1; OUT=$2; SECS=${3:-60}; IV=${4:-10}
KICK=${KICK:-"/home/user/dl/tools/Kickstarts/Kickstart v1.3 rev 34.5 (1987)(Commodore)(A500-A1000-A2000-CDTV).rom"}
UAE=${UAE:-/home/user/dl/tools/fsuae-inst/bin/fs-uae}
DIR=$(cd "$(dirname "$D1")" && pwd)
mkdir -p "$OUT"
cat > "$OUT/pod.fs-uae" <<CFG
[fs-uae]
amiga_model = A500
kickstart_file = $KICK
chip_memory = 512
slow_memory = 512
floppy_drive_0 = $D1
floppy_drive_1 = $DIR/disk2.adf
floppy_drive_2 = $DIR/disk3.adf
floppy_drive_speed = 0
fullscreen = 0
window_width = 768
window_height = 576
fsaa = 0
video_sync = 0
sound_output = none
audio_driver = null
automatic_input_grab = 0
initial_input_grab = 0
end_config = 1
CFG
DISP=:${DISPLAY_NUM:-77}
Xvfb $DISP -screen 0 800x620x24 >/dev/null 2>&1 &
XP=$!
sleep 2
DISPLAY=$DISP SDL_AUDIODRIVER=dummy ALSOFT_DRIVERS=null "$UAE" "$OUT/pod.fs-uae" > "$OUT/uae.log" 2>&1 &
UP=$!
t=0
while [ $t -lt $SECS ]; do
  sleep $IV; t=$((t+IV))
  DISPLAY=$DISP import -window root "$OUT/shot_$(printf %03d $t).png" 2>/dev/null
done
kill $UP 2>/dev/null; sleep 1; kill -9 $UP 2>/dev/null; kill $XP 2>/dev/null
ls "$OUT"
