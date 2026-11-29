#!/bin/sh
# Run FS-UAE headless (Xvfb) booting from a host directory (HD install of
# POD: c/ l/ s/ devs/ DISK1/ DISK2/ DISK3/ SAVE/ and the executable "pod").
# usage: uae_hd.sh HDDIR OUTDIR SECONDS [INTERVAL] [KEYSCRIPT]
# Licensed Kickstart ROM path comes from $KICK (never part of the repo).
HD=$(cd "$1" && pwd); OUT=$2; SECS=${3:-60}; IV=${4:-10}; KEYS=$5
KICK=${KICK:-"/home/user/dl/tools/Kickstarts/Kickstart v1.3 rev 34.5 (1987)(Commodore)(A500-A1000-A2000-CDTV).rom"}
UAE=${UAE:-/home/user/dl/tools/fsuae-inst/bin/fs-uae}
mkdir -p "$OUT"; rm -f "$OUT"/shot_*.png
# test boot script: SAS/C code needs more stack than the Lattice original
# (c/Stack comes from Workbench 1.3, not from the game disk)
mkdir -p "$HD/s"
printf 'SetPatch >nil:\nstack 200000\npod\n' > "$HD/s/startup-sequence"
cat > "$OUT/pod.fs-uae" <<CFG
[fs-uae]
amiga_model = A500
kickstart_file = $KICK
chip_memory = 512
slow_memory = 512
fast_memory = 1024
hard_drive_0 = $HD
hard_drive_0_label = POD
floppy_drive_count = 1
floppy_drive_speed = 0
window_width = 768
window_height = 576
video_sync = 0
sound_output = none
automatic_input_grab = 0
initial_input_grab = 0
end_config = 1
CFG
DISP=:${DISPLAY_NUM:-77}
Xvfb $DISP -screen 0 800x620x24 >/dev/null 2>&1 &
XP=$!
sleep 2
DISPLAY=$DISP SDL_AUDIODRIVER=dummy "$UAE" "$OUT/pod.fs-uae" > "$OUT/uae.log" 2>&1 &
UP=$!
t=0
while [ $t -lt $SECS ]; do
  sleep $IV; t=$((t+IV))
  DISPLAY=$DISP import -window root "$OUT/shot_$(printf %03d $t).png" 2>/dev/null
done
kill $UP 2>/dev/null; sleep 1; kill -9 $UP 2>/dev/null; kill $XP 2>/dev/null
ls "$OUT"
