#!/bin/sh
# Full Ghidra pass: import flat image, seed functions, apply signatures,
# export functions/instructions/globals and decompiled C to build/ghidra_full
cd "$(dirname "$0")/../.." || exit 1
python3 -I tools/gen_structs.py
G=${GHIDRA:-/home/user/dl/tools/ghidra/ghidra_12.2_PUBLIC}
mkdir -p ghidra_proj
$G/support/analyzeHeadless ghidra_proj pod_full -import build/pod.flat -overwrite \
  -processor 68000:BE:32:default -cspec lattice -loader BinaryLoader -loader-baseAddr 0x10000 \
  -scriptPath tools/ghidra -preScript PodSetup.java build/seed.txt \
  -postScript PodApply.java build/ghidra_apply.txt build/ghidra_types.txt \
  -postScript PodExport.java build/ghidra_full decompile > build/ghidra_full.log 2>&1
grep -E "applied|decompiled" build/ghidra_full.log
