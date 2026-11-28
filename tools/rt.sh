#!/bin/sh
# round trip: emit verify-mode source, assemble with vasm, compare with original
cd "$(dirname "$0")/.." || exit 1
python3 -I tools/emit.py orig/pod.exe build/verify.asm --verify-mode "$@" || exit 1
/home/user/dl/tools/vasm/vasm2.0f_linux32/vasmm68k_mot -Fhunkexe -no-opt -m68000 -nosym -quiet -o build/verify.exe build/verify.asm 2>&1 | head -20
