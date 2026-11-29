#!/bin/sh
# One round of the C reconstruction loop:
#  1. Ghidra C -> src/*.c   (tools/ghidra2c.py, honours c_skip.txt)
#  2. compile; functions SAS/C rejects go to c_skip.txt (repeat)
#  3. regenerate asm/ without the C functions, link build/pod
#  4. differential test of every C function against the original;
#     non-equivalent ones go to c_skip.txt
cd "$(dirname "$0")/.." || exit 1
set -e
while true; do
  python3 -I tools/ghidra2c.py | tail -1
  rm -rf build/cobj
  make -k -j3 $(ls src/*.c | sed 's#src/\(.*\)\.c#build/cobj/\1.o#') > build/cmake.log 2>&1 || true
  n=$(python3 -I tools/cfix.py)
  echo "compile: $n"
  case "$n" in *" 0") break;; esac
done
rm -f asm/m*.asm asm/data*.asm build/pod build/pod.with
python3 -I tools/modules.py orig/pod.exe asm --names tools/names.json --cfuncs c_funcs.txt --modmap build/modmap_c.json
rm -rf build/obj
make -j3 > build/make.log 2>&1 || { tail -20 build/make.log; exit 1; }
python3 -I tools/difftest.py -j 3 -n ${CASES:-24} > build/difftest.log 2>&1
tail -1 build/difftest.log
if [ $(grep -c " ERROR " build/difftest.log) -gt 20 ]; then echo "difftest broken, c_skip.txt untouched"; exit 1; fi
grep " FAIL \| ERROR \| nosym " build/difftest.log | awk '{print "0x"$1"   # difftest: "substr($0, index($0,$3), 60)}' >> c_skip.txt
