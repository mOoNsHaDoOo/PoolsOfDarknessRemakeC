#!/bin/sh
# host/mac/launcher.sh: the executable of "Pools of Darkness.app" (copied to
# Contents/MacOS/Pools of Darkness by host/mac/make_app.sh; docs/PORTING.md,
# phase 7).  Finder starts an application in / with no environment of the
# user, so this script finds the folder of the installed game (the one with
# DISK1, DISK2, DISK3 and SAVE) and starts Contents/MacOS/pod with POD_DATA:
#   1. POD_DATA, if it is set (open --env POD_DATA=... or a terminal);
#   2. ~/Library/Application Support/Pools of Darkness
#   3. a folder "Pools of Darkness Data" next to the application.
# The messages of the program go to ~/Library/Logs/Pools of Darkness.log.
here=$(cd "$(dirname "$0")" && pwd)
app=$(cd "$here/../.." && pwd)
found() {
    [ -d "$1/DISK1" ] || [ -d "$1/disk1" ] || [ -d "$1/Disk1" ]
}
if [ -z "$POD_DATA" ]; then
    for d in "$HOME/Library/Application Support/Pools of Darkness" \
             "$(dirname "$app")/Pools of Darkness Data"; do
        if found "$d"; then
            POD_DATA=$d
            break
        fi
    done
fi
if [ -z "$POD_DATA" ] || ! found "$POD_DATA"; then
    osascript -e 'display alert "Pools of Darkness: game files not found" message "Copy the installed game (the folder with DISK1, DISK2, DISK3 and SAVE) to ~/Library/Application Support/Pools of Darkness, or into a folder named \"Pools of Darkness Data\" next to the application."' > /dev/null 2>&1
    echo "Pools of Darkness: game files not found (POD_DATA)" >&2
    exit 1
fi
export POD_DATA
# (the -psn_ argument older systems pass from Finder is not for the game)
case "$1" in -psn_*) shift ;; esac
log="$HOME/Library/Logs/Pools of Darkness.log"
mkdir -p "$HOME/Library/Logs" 2> /dev/null
if [ -t 2 ]; then
    exec "$here/pod" "$@"
fi
exec "$here/pod" "$@" 2>> "$log"
