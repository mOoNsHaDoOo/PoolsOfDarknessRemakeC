#!/bin/sh
# Tests of the time and input of the host layer (docs/PORTING.md, phase 2):
# host/exec.c, host/devices.c and host/events.c built without the game with
# host/tests/p2c_test.c (with host/audio.c and host/custom.c for the
# audio.device of phase 4), each test in a process of its own, with the
# dummy video driver.  Prints "ok <test>" for each; the last line says how many
# failed.
#   tools/host_test_p2c.sh
#   tools/host_test_p2c.sh win    the Windows build (mingw-w64, SDL2_MINGW) under wine
cd "$(dirname "$0")/.." || exit 1
if [ "$1" = win ]; then
    # (phase 6: WINE, default wine64; WINEPREFIX as set by the caller; the run
    # needs a writable XDG_RUNTIME_DIR, /run/user/<uid>)
    sdl=${SDL2_MINGW:-$(ls -d /home/user/sdl2-mingw/SDL2-*/x86_64-w64-mingw32 2>/dev/null | sort | tail -1)}
    out=build/win/p2c_test.exe
    mkdir -p build/win
    cp "$sdl/bin/SDL2.dll" build/win/ || exit 1
    ${WIN_CC:-x86_64-w64-mingw32-gcc} -std=gnu99 -O0 -g -Wall -Wextra -Wno-unused-parameter \
        -DPOD_HOST -DPOD_HOST_LAYER -include host/sasc_host.h -Iinclude -Ihost -I"$sdl/include/SDL2" -mconsole \
        -o $out host/tests/p2c_test.c host/exec.c host/devices.c host/events.c host/memory.c \
        host/audio.c host/custom.c host/context.c host/sysmem.c host/hostfs.c \
        -L"$sdl/lib" -lmingw32 -lSDL2main -lSDL2 -lm || { echo "build failed"; exit 1; }
    runner=${WINE:-$(command -v wine64 || echo /usr/lib/wine/wine64)}
    export WINEDEBUG=${WINEDEBUG:--all}
else
out=build/host/p2c_test
runner=
mkdir -p build/host
gcc -std=gnu99 -O0 -g -Wall -Wextra -Wno-unused-parameter -DPOD_HOST -DPOD_HOST_LAYER \
    -include host/sasc_host.h -Iinclude -Ihost ${HOST_PIE_FLAGS:--fno-pie -no-pie} $(sdl2-config --cflags) \
    -o $out host/tests/p2c_test.c host/exec.c host/devices.c host/events.c host/memory.c \
    host/audio.c host/custom.c host/context.c host/sysmem.c host/hostfs.c $(sdl2-config --libs) -lm || { echo "build failed"; exit 1; }
fi
failed=0
run() {
    name=$1
    shift
    if ! env SDL_VIDEODRIVER=dummy "$@" $runner $out "$name"; then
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
run layout
run keymap_us POD_KEYMAP=us
run pad POD_JOYSTICK=0
run gameport POD_JOYSTICK=0
run gameport_timeout POD_JOYSTICK=0
run pause
run host_keys POD_MUTE=1
echo "host tests p2c: $failed failed"
[ $failed -eq 0 ]
