#!/bin/sh
# Static analysis of the C sources with Clang (clang --analyze): paths that
# read uninitialised values, dereference a null pointer, divide by zero,
# store values nobody reads.  Most findings are faithful copies of the
# original program's behaviour (marked "sic" in the code, see docs/BUGS.md);
# the list is a check, not something to bring to zero.
#   tools/clang_analyze.sh [src/file.c ...]     (default: all of src/)
cd "$(dirname "$0")/.." || exit 1
[ $# -eq 0 ] && set -- src/*.c
for f in "$@"; do
  clang --analyze -m32 -std=c89 -fno-builtin -D__SASC -Wno-unknown-pragmas \
        -include tools/gcc_lint.h -Iinclude -o /dev/null "$f" 2>&1
done | grep 'warning:'
