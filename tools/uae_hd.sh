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
# Phase 8: the start is checked (see below); exit 0 when FS-UAE ran, 2 when
# it could not be started (no screenshots then).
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
# base_dir: FS-UAE's own folders (log, cache, save states) for this run
# only, not ~/FS-UAE shared with the other runs at the same time
cat > "$OUT/pod.fs-uae" <<CFG
[fs-uae]
base_dir = $OUT/fs-uae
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
# Phase 8, a reliable start.  The run used to fail now and then with only
# black screenshots ("colours 1" in tools/uae_check.py): FS-UAE had died at
# once with "FATAL: [GLAD] Failed to initialize OpenGL context", leaving
# the empty X screen.  Two causes, both seen here:
# - another X server already on that display (a run killed before its end
#   leaves its Xvfb, or someone else uses the number, perhaps with another
#   depth): our Xvfb exits at once ("server already active"), FS-UAE
#   opens its window on the other server, and with an 8-bit server it gets
#   no OpenGL visual; the screenshots show that other screen;
# - FS-UAE connecting before the X server is ready.
# So: a display with a live X server is skipped (the next free number is
# used and said), a stale lock of a dead one is removed; Xvfb tells when it
# is ready (-displayfd) and must still be alive; FS-UAE must map its window
# and still run with no FATAL in uae.log a moment later, else it is
# started again (UAE_START_TRIES, 3).  Xvfb, FS-UAE and the key script are
# stopped at the end, also when the script is interrupted.
XP=; UP=; KP=
cleanup() {
  [ -n "$KP" ] && kill $KP 2>/dev/null
  if [ -n "$UP" ]; then kill $UP 2>/dev/null; sleep 1; kill -9 $UP 2>/dev/null; fi
  if [ -n "$XP" ]; then kill $XP 2>/dev/null; wait $XP 2>/dev/null; fi
  XP=; UP=; KP=
}
trap 'cleanup; exit 130' INT TERM
trap cleanup EXIT

display_busy() {                # a live X server on display $1
  lock=/tmp/.X$1-lock
  if [ -f "$lock" ]; then
    pid=$(tr -dc 0-9 < "$lock")
    if [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null; then return 0; fi
    rm -f "$lock" "/tmp/.X11-unix/X$1"          # stale: its server is gone
  fi
  return 1
}

start_xvfb() {                  # an Xvfb of our own from display $1 on: sets N, XP
  N=$1
  while [ "$N" -lt $(($1 + 20)) ]; do
    if display_busy "$N"; then
      echo "uae_hd: display :$N is in use, trying :$((N + 1))" >&2
      N=$((N + 1)); continue
    fi
    rm -f "$OUT/xvfb.ready"
    Xvfb ":$N" -screen 0 800x620x24 -nolisten tcp -displayfd 3 3>"$OUT/xvfb.ready" \
      >"$OUT/xvfb.log" 2>&1 &
    XP=$!
    n=0
    while [ ! -s "$OUT/xvfb.ready" ] && kill -0 $XP 2>/dev/null && [ $n -lt 100 ]; do
      sleep 0.1; n=$((n+1))
    done
    if [ -s "$OUT/xvfb.ready" ] && kill -0 $XP 2>/dev/null; then return 0; fi
    echo "uae_hd: Xvfb :$N did not start ($(tail -1 "$OUT/xvfb.log")), trying :$((N + 1))" >&2
    kill $XP 2>/dev/null; XP=
    N=$((N + 1))
  done
  return 1
}

start_uae() {                   # FS-UAE with its window up and running: sets UP
  # (SDL_VIDEODRIVER is dropped: the host tests set it to dummy, and
  # FS-UAE needs the real X11 driver for its OpenGL window)
  env -u SDL_VIDEODRIVER DISPLAY=$DISP $AUDIO_ENV "$UAE" "$OUT/pod.fs-uae" > "$OUT/uae.log" 2>&1 &
  UP=$!
  n=0
  while [ $n -lt 300 ]; do      # (30 s: much more than it takes)
    if ! kill -0 $UP 2>/dev/null || grep -q '^FATAL' "$OUT/uae.log"; then break; fi
    if DISPLAY=$DISP xdotool search --onlyvisible --class fs-uae >/dev/null 2>&1; then
      sleep 2                   # (an OpenGL failure comes right after the window)
      if kill -0 $UP 2>/dev/null && ! grep -q '^FATAL' "$OUT/uae.log"; then return 0; fi
      break
    fi
    sleep 0.1; n=$((n+1))
  done
  echo "uae_hd: FS-UAE did not start: $(grep -m1 '^FATAL' "$OUT/uae.log" || echo 'no window')" >&2
  kill $UP 2>/dev/null; sleep 1; kill -9 $UP 2>/dev/null; UP=
  return 1
}

if ! start_xvfb "${DISPLAY_NUM:-77}"; then
  echo "uae_hd: no X display" >&2; exit 2
fi
DISP=:$N
try=1
while ! start_uae; do
  if [ $try -ge "${UAE_START_TRIES:-3}" ]; then
    echo "uae_hd: FS-UAE failed $try times, see $OUT/uae.log" >&2; exit 2
  fi
  try=$((try + 1))
  # (a new X server too: a broken one would fail again)
  kill $XP 2>/dev/null; wait $XP 2>/dev/null; XP=
  start_xvfb "$N" || { echo "uae_hd: no X display" >&2; exit 2; }
  DISP=:$N
done
[ $try -gt 1 ] && echo "uae_hd: FS-UAE started at attempt $try" >&2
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
  if ! kill -0 $UP 2>/dev/null; then
    echo "uae_hd: FS-UAE stopped after $t s" >&2; break
  fi
  if [ -n "$KP" ] && ! kill -0 $KP 2>/dev/null; then break; fi
done
cleanup
ls "$OUT"
