#!/bin/sh
# Full convergence run: regenerate the analysis, convert, test (differential
# test twice), boot in FS-UAE; if the game does not boot, bisect until it does.
cd "$(dirname "$0")/.." || exit 1
if [ -z "$SKIP_GHIDRA" ]; then
python3 -I tools/disasm.py orig/pod.exe build/db.json
python3 -I tools/frames.py orig/pod.exe build/frames.json
python3 -I tools/sigs.py orig/pod.exe build/frames.json tools/lvo.json tools/names.json build/ghidra_apply.txt build/libcalls.json
python3 -c "
import json;d=json.load(open('build/db.json'))
open('build/seed.txt','w').write(''.join(f+' FUN_%05x\n'%int(f,16) for f in d['functions']))"
tools/ghidra/run_full.sh
fi
tools/iterate.sh > build/iter1.log 2>&1
cp build/difftest.log build/difftest_iter1.log
tools/iterate.sh > build/iter2.log 2>&1
tail -n 1 build/iter1.log build/iter2.log
if python3 tools/uae_check.py build/pod; then echo BOOT OK; exit 0; fi
tools/bisect_loop.sh
for i in 1 2 3; do
  python3 -I tools/ghidra2c.py | tail -1
  make -k -j3 $(ls src/*.c | sed "s#src/\(.*\)\.c#build/cobj/\1.o#") > build/cmake.log 2>&1
  n=$(python3 -I tools/cfix.py); case "$n" in *" 0") break;; esac
done
rm -f asm/m*.asm asm/data*.asm build/pod build/pod.with
python3 -I tools/modules.py orig/pod.exe asm --names tools/names.json --cfuncs c_funcs.txt
make -j3 > build/make.log 2>&1
python3 tools/uae_check.py build/pod && echo BOOT OK
