#!/bin/sh
# host/mac/make_app.sh EXE APP: the macOS application bundle (make mac-app;
# docs/PORTING.md, phase 7).  Run on a Mac after make mac:
#
#   APP/Contents/Info.plist              host/mac/Info.plist
#   APP/Contents/MacOS/Pools of Darkness host/mac/launcher.sh (finds the game)
#   APP/Contents/MacOS/pod               EXE
#   APP/Contents/Frameworks/libSDL2-2.0.0.dylib   the SDL2 EXE is linked with
#
# The SDL2 of Homebrew is copied into the bundle and relinked with
# install_name_tool: the library gets the name
# @executable_path/../Frameworks/libSDL2-2.0.0.dylib and the executable
# loads it from there, so the application runs on a Mac without Homebrew.
# install_name_tool invalidates the signatures, so both files and the
# bundle are signed again ad hoc (codesign -s -): on Apple silicon every
# program must carry a signature, even one of nobody.  The application is
# not signed with a Developer ID nor notarized (docs/PORTING.md: how to open
# it the first time).  No game data goes into the bundle.
#
# Phase 8: host/mac/make_app.sh EXE_ARM64 EXE_X86_64 APP makes a universal
# application: the two executables (one built on or for each kind of Mac)
# joined with lipo, and the two SDL2 they are linked with joined the same
# way (the slice of each architecture taken out of a library that is
# already universal).  Contents/Resources/pod.icns is the icon drawn by
# host/mac/make_icon.py (our own picture; skipped without python3).
set -e
cd "$(dirname "$0")/../.."
exe1=$1
exe2=
app=$2
if [ $# -eq 3 ]; then
    exe2=$2
    app=$3
fi
if [ -z "$exe1" ] || [ -z "$app" ]; then
    echo "usage: host/mac/make_app.sh build/mac/pod 'build/mac/Pools of Darkness.app'" >&2
    echo "       host/mac/make_app.sh POD_ARM64 POD_X86_64 'build/mac/Pools of Darkness.app'" >&2
    exit 2
fi
case "$app" in
    *.app) ;;
    *) echo "make_app.sh: $app is not a .app" >&2; exit 2 ;;
esac
contents="$app/Contents"
if [ -d "$app" ]; then
    rm -r "$app"
fi
mkdir -p "$contents/MacOS" "$contents/Frameworks" "$contents/Resources"
cp host/mac/Info.plist "$contents/Info.plist"
printf 'APPL????' > "$contents/PkgInfo"
cp host/mac/launcher.sh "$contents/MacOS/Pools of Darkness"
chmod 755 "$contents/MacOS/Pools of Darkness"
tmp=$(mktemp -d "${TMPDIR:-/tmp}/make_app.XXXXXX")
trap 'rm -rf "$tmp"' EXIT

# the SDL2 an executable names (an absolute path of Homebrew, or @rpath:
# looked for in its LC_RPATH folders, then in sdl2-config's)
sdl_of() {
    otool -L "$1" | awk 'NR > 1 && /libSDL2[-.0-9]*dylib/ { print $1; exit }'
}
sdl_file() {
    case "$2" in
        @rpath/*)
            for dir in $(otool -l "$1" | awk '/cmd LC_RPATH/ { getline; getline; print $2 }'); do
                if [ -f "$dir/${2#@rpath/}" ]; then
                    echo "$dir/${2#@rpath/}"
                    return
                fi
            done
            echo "$(sdl2-config --prefix)/lib/$(basename "$2")" ;;
        @loader_path/*|@executable_path/*)
            echo "$(sdl2-config --prefix)/lib/$(basename "$2")" ;;
        *)
            echo "$2" ;;
    esac
}

if [ -n "$exe2" ]; then
    set -- "$exe1" "$exe2"
else
    set -- "$exe1"
fi
first=$1
sdl=$(sdl_of "$first")
if [ -z "$sdl" ]; then
    echo "make_app.sh: $first is not linked with libSDL2" >&2
    exit 1
fi
name=$(basename "$sdl")
lib="$contents/Frameworks/$name"
if [ $# -eq 1 ]; then
    cp "$first" "$contents/MacOS/pod"
    cp -L "$(sdl_file "$first" "$sdl")" "$lib"
    olds=$sdl
else
    # universal: one slice of each executable and of its SDL2
    olds=
    slices=
    libs=
    for exe in "$@"; do
        arch=$(echo $(lipo -archs "$exe"))     # (llvm-lipo ends with a space)
        case "$arch" in
            *" "*) echo "make_app.sh: $exe has more than one architecture ($arch)" >&2; exit 1 ;;
        esac
        case " $slices " in
            *" $arch "*) echo "make_app.sh: two executables for $arch" >&2; exit 1 ;;
        esac
        slices="$slices $arch"
        old=$(sdl_of "$exe")
        if [ -z "$old" ]; then
            echo "make_app.sh: $exe is not linked with libSDL2" >&2
            exit 1
        fi
        if [ "$(basename "$old")" != "$name" ]; then
            echo "make_app.sh: $first and $exe use different SDL2 ($name, $(basename "$old"))" >&2
            exit 1
        fi
        olds="$olds $old"
        src=$(sdl_file "$exe" "$old")
        case "$(echo $(lipo -archs "$src"))" in
            "$arch") cp -L "$src" "$tmp/sdl-$arch" ;;
            *) lipo "$src" -thin "$arch" -output "$tmp/sdl-$arch" ;;
        esac
        libs="$libs $tmp/sdl-$arch"
    done
    lipo -create "$@" -output "$contents/MacOS/pod"
    lipo -create $libs -output "$lib"
    echo "make_app.sh: universal,$slices"
fi
chmod 755 "$contents/MacOS/pod"
chmod 644 "$lib"
install_name_tool -id "@executable_path/../Frameworks/$name" "$lib"
for old in $olds; do
    install_name_tool -change "$old" "@executable_path/../Frameworks/$name" "$contents/MacOS/pod"
done
if command -v python3 >/dev/null 2>&1; then
    python3 host/mac/make_icon.py "$contents/Resources/pod.icns"
else
    echo "make_app.sh: no python3, no icon" >&2
fi
# what else the two load must be part of the system
if otool -L "$lib" "$contents/MacOS/pod" | awk '/:$/ { next } $1 !~ /^(\/usr\/lib\/|\/System\/|@executable_path\/)/' | grep .; then
    echo "make_app.sh: the libraries above are not in the bundle nor in the system" >&2
    exit 1
fi
codesign --force --sign - "$lib"
codesign --force --sign - "$contents/MacOS/pod"
codesign --force --sign - "$app"
echo "make_app.sh: $app"
