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
set -e
cd "$(dirname "$0")/../.."
exe=$1
app=$2
if [ -z "$exe" ] || [ -z "$app" ]; then
    echo "usage: host/mac/make_app.sh build/mac/pod 'build/mac/Pools of Darkness.app'" >&2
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
cp "$exe" "$contents/MacOS/pod"
chmod 755 "$contents/MacOS/pod"

# the SDL2 the executable names (an absolute path of Homebrew, or @rpath)
sdl=$(otool -L "$exe" | awk '/libSDL2[-.0-9]*dylib/ { print $1; exit }')
if [ -z "$sdl" ]; then
    echo "make_app.sh: $exe is not linked with libSDL2" >&2
    exit 1
fi
name=$(basename "$sdl")
case "$sdl" in
    @rpath/*|@loader_path/*|@executable_path/*)
        src="$(sdl2-config --prefix)/lib/$name" ;;
    *)
        src=$sdl ;;
esac
lib="$contents/Frameworks/$name"
cp -L "$src" "$lib"
chmod 644 "$lib"
install_name_tool -id "@executable_path/../Frameworks/$name" "$lib"
install_name_tool -change "$sdl" "@executable_path/../Frameworks/$name" "$contents/MacOS/pod"
# what else the two load must be part of the system
if otool -L "$lib" "$contents/MacOS/pod" | awk '/:$/ { next } $1 !~ /^(\/usr\/lib\/|\/System\/|@executable_path\/)/' | grep .; then
    echo "make_app.sh: the libraries above are not in the bundle nor in the system" >&2
    exit 1
fi
codesign --force --sign - "$lib"
codesign --force --sign - "$contents/MacOS/pod"
codesign --force --sign - "$app"
echo "make_app.sh: $app"
