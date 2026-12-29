#!/bin/sh
# tests/portable/cross_check.sh (make check-cross; docs/PORTING.md, phase 7):
# what can be checked of the macOS and AArch64 builds on a Linux machine
# without the macOS SDK, a cross compiler or an emulator.
#
#  1. clang -fsyntax-only for arm64-apple-macos11 and x86_64-apple-macos10.13
#     of every src/*.c (the flags of the game objects), host/*.c (the host
#     layer, POD_HOST_LAYER), the generated records_table.c (and hostdata.c
#     when orig/pod.exe is there) and the portable tests, with the stand-in
#     headers of tests/portable/macsdk and the SDL2 headers of this machine;
#     warnings are errors (the real builds have none);
#  2. clang -c (the assembler of each target) of host/context.c,
#     host/sysmem.c and tests/portable/test_context.c for arm64-apple-macos11,
#     x86_64-apple-macos10.13 and aarch64-linux-gnu, and the symbols the
#     objects must define;
#  3. with ld64.lld, test_context and test_window linked for arm64 macOS
#     against a made-up libSystem (only to see that every symbol resolves,
#     __mh_execute_header included): they cannot run here.
#
# Prints one line per step and "cross: N failed" at the end.
cd "$(dirname "$0")/../.." || exit 1
CLANG=${CLANG:-clang}
# llvm-nm and ld64.lld: in PATH, or next to clang (Debian, Ubuntu: /usr/lib/llvm-N/bin)
if ! command -v llvm-nm > /dev/null 2>&1 || ! command -v ld64.lld > /dev/null 2>&1; then
    for d in "$(dirname "$(readlink -f "$(command -v "$CLANG")")")" /usr/lib/llvm-*/bin; do
        if [ -x "$d/llvm-nm" ] && [ -x "$d/ld64.lld" ]; then
            PATH=$PATH:$d
            break
        fi
    done
fi
OUT=build/cross
SDK=tests/portable/macsdk
SDL_INC=${SDL_INC:-$(sdl2-config --cflags 2>/dev/null | tr ' ' '\n' | sed -n 's/^-I//p' | head -1)}
[ -n "$SDL_INC" ] || SDL_INC=/usr/include/SDL2
mkdir -p $OUT
failed=0

COMMON="-nostdlibinc -isystem $SDK -DPOD_HOST -include host/sasc_host.h -Iinclude -Ihost \
 -fno-strict-aliasing -fwrapv -Wall -Wextra -Wno-unused-parameter -Werror"
GAME="-std=c89 -Wno-varargs -Wno-unused-but-set-variable -Wno-sometimes-uninitialized"
LAYER="-std=gnu99 -DPOD_HOST_LAYER -I$SDL_INC -D_THREAD_SAFE -Itests/portable -I$OUT"

if ! python3 tools/gen_records.py $OUT/records_table.c > /dev/null; then
    echo "FAILED gen_records.py"
    failed=$((failed + 1))
fi
python3 tests/portable/gen_records_expect.py $OUT/records_expect.h || failed=$((failed + 1))
extra=$OUT/records_table.c
if [ -f orig/pod.exe ]; then
    if python3 tools/gen_hostdata.py orig/pod.exe $OUT/hostdata.c 2> $OUT/hostdata.log > /dev/null; then
        extra="$extra $OUT/hostdata.c"
    else
        echo "FAILED gen_hostdata.py"
        failed=$((failed + 1))
    fi
fi

check() {               # step name, command...
    name=$1
    shift
    if "$@" > $OUT/last.log 2>&1; then
        echo "ok $name"
    else
        echo "FAILED $name"
        head -40 $OUT/last.log
        failed=$((failed + 1))
    fi
}

syntax() {              # target
    t=$1
    bad=0
    for f in src/*.c $extra; do
        $CLANG --target=$t -fsyntax-only $COMMON $GAME "$f" >> $OUT/syntax-$t.log 2>&1 || bad=$((bad + 1))
    done
    for f in host/*.c tests/portable/test_*.c; do
        $CLANG --target=$t -fsyntax-only $COMMON $LAYER "$f" >> $OUT/syntax-$t.log 2>&1 || bad=$((bad + 1))
    done
    [ $bad -eq 0 ]
}

for t in arm64-apple-macos11 x86_64-apple-macos10.13; do
    rm -f $OUT/syntax-$t.log
    if syntax $t; then
        echo "ok syntax $t ($(ls src/*.c | wc -l) game files, $(ls host/*.c | wc -l) host files, tests)"
    else
        echo "FAILED syntax $t"
        head -40 $OUT/syntax-$t.log
        failed=$((failed + 1))
    fi
done

# the objects of each target and the symbols they must define
for t in arm64-apple-macos11 x86_64-apple-macos10.13 aarch64-linux-gnu; do
    case $t in *apple*) p=_ ;; *) p= ;; esac
    check "context.c $t" $CLANG --target=$t -O2 -c $COMMON $LAYER host/context.c -o $OUT/context-$t.o
    check "sysmem.c $t" $CLANG --target=$t -O2 -c $COMMON $LAYER host/sysmem.c -o $OUT/sysmem-$t.o
    check "test_context.c $t" $CLANG --target=$t -O2 -c $COMMON $LAYER \
        tests/portable/test_context.c -o $OUT/test_context-$t.o
    check "symbols $t" sh -c "llvm-nm $OUT/context-$t.o | grep -q ' T ${p}HostContextSwitch\$' &&
        llvm-nm $OUT/context-$t.o | grep -q ' t ${p}HostContextBoot\$\| T ${p}HostContextBoot\$' &&
        llvm-nm $OUT/test_context-$t.o | grep -q ' T ${p}TestSwitchChecked\$' &&
        llvm-nm $OUT/sysmem-$t.o | grep -q ' T ${p}HostSysReserve\$'"
done
check "sysmem.c arm64 macOS takes the image from __mh_execute_header" \
    sh -c "llvm-nm $OUT/sysmem-arm64-apple-macos11.o | grep -q ' U __mh_execute_header\$'"

# a link for arm64 macOS against a made-up libSystem (symbols only)
if command -v ld64.lld > /dev/null 2>&1; then
    cat > $OUT/libSystem.tbd <<'EOF'
--- !tapi-tbd
tbd-version: 4
targets: [ arm64-macos, x86_64-macos ]
install-name: '/usr/lib/libSystem.B.dylib'
exports:
  - targets: [ arm64-macos, x86_64-macos ]
    symbols: [ ___stderrp, ___stdoutp, _calloc, _exit, _fegetround, _fesetround,
               _fflush, _fprintf, _fputs, _free, _longjmp, _memset, _mmap, _memmove,
               _bzero, ___bzero, _memcpy, _fwrite, ___stack_chk_fail, ___stack_chk_guard,
               _munmap, _printf, _setjmp, _strcmp, dyld_stub_binder ]
...
EOF
    for t in arm64-apple-macos11 x86_64-apple-macos10.13; do
        a=${t%%-*}
        check "test_window.c $t" $CLANG --target=$t -O2 -c $COMMON $LAYER \
            tests/portable/test_window.c -o $OUT/test_window-$t.o
        check "memory.c $t" $CLANG --target=$t -O2 -c $COMMON $LAYER host/memory.c -o $OUT/memory-$t.o
        check "link test_context $t" ld64.lld -arch $a -platform_version macos 11.0 11.0 \
            -o $OUT/test_context-$t $OUT/test_context-$t.o $OUT/context-$t.o $OUT/libSystem.tbd
        check "link test_window $t" ld64.lld -arch $a -platform_version macos 11.0 11.0 \
            -o $OUT/test_window-$t $OUT/test_window-$t.o $OUT/memory-$t.o $OUT/sysmem-$t.o \
            $OUT/libSystem.tbd
    done
else
    echo "skipped: ld64.lld not found (the links for macOS)"
fi

echo "cross: $failed failed"
[ $failed -eq 0 ]
