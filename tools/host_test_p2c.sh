#!/bin/sh
# Tests of the time and input of the host layer (docs/PORTING.md, phase 2):
# host/exec.c, host/devices.c and host/events.c built without the game with
# host/tests/p2c_test.c (with host/audio.c and host/custom.c for the
# audio.device of phase 4), each test in a process of its own, with the
# dummy video driver.  Prints "ok <test>" for each; the last line says how many
# failed.
#   tools/host_test_p2c.sh
cd "$(dirname "$0")/.." || exit 1
out=build/host/p2c_test
mkdir -p build/host
gcc -std=gnu99 -O0 -g -Wall -Wextra -Wno-unused-parameter -DPOD_HOST \
    -include host/sasc_host.h -Iinclude -Ihost ${HOST_PIE_FLAGS:--fno-pie -no-pie} $(sdl2-config --cflags) \
    -o $out host/tests/p2c_test.c host/exec.c host/devices.c host/events.c host/memory.c \
    host/audio.c host/custom.c host/context.c host/sysmem.c $(sdl2-config --libs) -lm || { echo "build failed"; exit 1; }
failed=0
run() {
    name=$1
    shift
    if ! env SDL_VIDEODRIVER=dummy "$@" $out "$name"; then
        failed=$((failed + 1))
    fi
}
run timer
run vblank
run task
run signals
run console POD_KEYS="a S-b t:Hi return up f1 kp5 S-left esc C-c"
run input POD_KEYS="m100,50 lc esc rd"
run audio POD_MUTE=1
run quit POD_KEYS="w200 quit"
echo "host tests p2c: $failed failed"
[ $failed -eq 0 ]
