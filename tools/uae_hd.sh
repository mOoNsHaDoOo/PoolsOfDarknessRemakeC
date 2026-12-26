#!/bin/sh
# Run FS-UAE headless (Xvfb) booting from a host directory (HD install of
# POD: c/ l/ s/ devs/ DISK1/ DISK2/ DISK3/ SAVE/ and the executable "pod").
# usage: uae_hd.sh HDDIR OUTDIR SECONDS [INTERVAL] [KEYSCRIPT]
# A screenshot of the X screen every INTERVAL seconds (0: none) as
# OUTDIR/shot_NNN.png.  KEYSCRIPT (phase 5): POD_KEYS words (or @file) typed
# into the emulator by tools/uae_keys.py from the start of FS-UAE, with
# "shot:NAME" saving OUTDIR/NAME.png; the run ends when the script ends
# (or after SECONDS).
# Licensed Kickstart ROM path comes from $KICK (never part of the repo).
# UAE_WAV=file.wav: the sound is recorded (FS-UAE plays through OpenAL, whose
# "wave" driver writes 32-bit float stereo at 48000 Hz; docs/PORTING.md,
# phase 4); without it there is no sound.
HD=$(cd "$1" && pwd); OUT=$2; SECS=${3:-60}; IV=${4:-10}; KEYS=$5
KICK=${KICK:-"/home/user/dl/tools/Kickstarts/Kickstart v1.3 rev 34.5 (1987)(Commodore)(A500-A1000-A2000-CDTV).rom"}
UAE=${UAE:-/home/user/dl/tools/fsuae-inst/bin/fs-uae}
mkdir -p "$OUT"; rm -f "$OUT"/shot_*.png
SOUND="sound_output = none"; AUDIO_ENV="SDL_AUDIODRIVER=dummy"
if [ -n "$UAE_WAV" ]; then
  case $UAE_WAV in /*) ;; *) UAE_WAV=$(pwd)/$UAE_WAV ;; esac
  printf '[general]\ndrivers = wave\n[wave]\nfile = %s\n' "$UAE_WAV" > "$OUT/alsoft.conf"
  SOUND="sound_output = exact
floppy_drive_volume = 0"
  AUDIO_ENV="ALSOFT_CONF=$OUT/alsoft.conf ALSOFT_DRIVERS=wave"
fi
# joystick_port_1 = none: the cursor keys go to the Amiga keyboard, not to
# the joystick that FS-UAE emulates with them by default.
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
$SOUND
joystick_port_1 = none
automatic_input_grab = 0
initial_input_grab = 0
end_config = 1
CFG
DISP=:${DISPLAY_NUM:-77}
Xvfb $DISP -screen 0 800x620x24 >/dev/null 2>&1 &
XP=$!
# wait for the X server's socket (a fixed pause was sometimes too short:
# "Failed to initialize OpenGL context" in uae.log), then a little more
n=0
while [ ! -S "/tmp/.X11-unix/X${DISP#:}" ] && [ $n -lt 50 ]; do sleep 0.2; n=$((n+1)); done
sleep 1
env DISPLAY=$DISP $AUDIO_ENV "$UAE" "$OUT/pod.fs-uae" > "$OUT/uae.log" 2>&1 &
UP=$!
KP=
if [ -n "$KEYS" ]; then
  python3 "$(dirname "$0")/uae_keys.py" "$DISP" "$OUT" "$KEYS" > "$OUT/keys.log" 2>&1 &
  KP=$!
fi
t=0
while [ $t -lt $SECS ]; do
  if [ "$IV" -gt 0 ]; then
    sleep $IV; t=$((t+IV))
    DISPLAY=$DISP import -window root "$OUT/shot_$(printf %03d $t).png" 2>/dev/null
  else
    sleep 1; t=$((t+1))
  fi
  if [ -n "$KP" ] && ! kill -0 $KP 2>/dev/null; then break; fi
done
[ -n "$KP" ] && kill $KP 2>/dev/null
kill $UP 2>/dev/null; sleep 1; kill -9 $UP 2>/dev/null; kill $XP 2>/dev/null
ls "$OUT"
