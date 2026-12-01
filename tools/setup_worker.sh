#!/bin/sh
# Create a work tree for one worker: tools/setup_worker.sh NAME
# -> /home/user/wt/NAME on branch hand/NAME, with the build inputs of the
# main tree (licensed files are linked, never copied into git).
set -e
MAIN=$(cd "$(dirname "$0")/.." && pwd)
WT=/home/user/wt/$1
mkdir -p /home/user/wt
git -C "$MAIN" worktree add -q -b "hand/$1" "$WT" HEAD
ln -s "$MAIN/orig" "$WT/orig"
mkdir -p "$WT/build"
ln -s "$MAIN/build/ghidra_full" "$WT/build/ghidra_full"
for f in db.json frames.json modmap.json modmap_c.json ghidra_apply.txt libcalls.json c_labels.txt; do
  cp -p "$MAIN/build/$f" "$WT/build/" 2>/dev/null || true
done
cp -a "$MAIN/build/obj" "$MAIN/build/cobj" "$WT/build/"
cp -p "$MAIN"/asm/*.asm "$WT/asm/"
cp -p "$MAIN"/src/*.c "$WT/src/"
cp -p "$MAIN"/include/*.h "$WT/include/"
cp -p "$MAIN/c_funcs.txt" "$MAIN/c_skip.txt" "$WT/"
echo "$WT"
