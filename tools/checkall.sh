#!/bin/sh
# Every check of the project, in order; stops at the first that fails.
#   tools/checkall.sh          (make check)
# Needs SAS/C under vamos (tools/vsc), vasm (make verify), gcc and clang
# are optional (the lint is skipped without gcc).  The differential test
# of all functions (tools/difftest.py, about half an hour) and the boot in
# FS-UAE (tools/uae_check.py) are not run here: see docs/DIFFTEST.md.
cd "$(dirname "$0")/.." || exit 1
step() { printf '== %s\n' "$1"; }
fail() { printf 'FAILED: %s\n' "$1"; exit 1; }

step "build (make, make fixed)"
make -j4 > build/check_make.log 2>&1 || fail "make (build/check_make.log)"
make -j4 fixed >> build/check_make.log 2>&1 || fail "make fixed (build/check_make.log)"
if grep -h -E "(Warning|Error) [0-9]+" build/cobj/*.clog build/fobj/*.clog; then fail "SAS/C warnings"; fi

step "make verify (the original rebuilt byte for byte)"
make --no-print-directory verify > build/check_verify.log 2>&1; grep -q "^IDENTICAL" build/check_verify.log || fail "make verify (build/check_verify.log)"

step "one declaration per global, one definition per constant"
python3 tools/globals.py 2>&1 | tail -1 | grep -q '; 0 listed' || fail "tools/globals.py"
python3 tools/macros.py 2>&1 | tail -1 | grep -q '; 0 listed' || fail "tools/macros.py"
python3 tools/macros.py --conflicts 2>&1 | tail -1 | grep -q '; 0 listed' || fail "tools/macros.py --conflicts"

step "generated files up to date"
python3 tools/gen_smakefile.py --check || fail "smakefile/pod.lnk"

if command -v gcc > /dev/null; then
  step "GCC as a second compiler"
  tools/gcc_lint.sh | tail -1 | grep -q 'no warnings' || fail "tools/gcc_lint.sh"
fi

step "line length (at most 100 columns; not the generated pod_lib13.h, pod_structs.h)"
long=$(awk 'length($0) > 100 { print FILENAME ":" FNR }' \
           $(ls src/*.c include/*.h | grep -v -e '/pod_lib13\.h$' -e '/pod_structs\.h$'))
if [ -n "$long" ]; then printf '%s\n' "$long"; fail "lines longer than 100 columns"; fi

step "tests of the POD_FIX_BUGS corrections"
python3 -I tools/fixtest.py | tail -1 | grep -q ', 0 failed' || fail "tools/fixtest.py"

step "sample of the differential test"
python3 -I tools/difftest.py -j 4 -n 24 10006 55200 25990 3d098 37bd4 4892e 50f72 5277e 528be 529c6 | tail -1 | grep -q "Counter({'ok': 10})" \
  || fail "tools/difftest.py"

echo "all checks passed"
