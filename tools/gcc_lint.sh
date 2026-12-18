#!/bin/sh
# Second opinion on the C sources: GCC reads them as C89 for a 32-bit
# target (the SAS/C integer types of pod_stdint.h, -D__SASC) and reports
# what SAS/C does not.  Syntax check only, nothing is built.
#   tools/gcc_lint.sh [src/file.c ...]     (default: all of src/)
# Prints the warnings; the exit status is 1 when there are any.
cd "$(dirname "$0")/.." || exit 1
[ $# -eq 0 ] && set -- src/*.c
out=$(for f in "$@"; do
  gcc -m32 -std=c89 -fsyntax-only -fno-builtin -D__SASC \
      -Wall -Wextra -Wno-unknown-pragmas -Wno-unused-parameter \
      -Wstrict-prototypes -Wredundant-decls -Wold-style-definition \
      -Wmissing-prototypes -Wmissing-declarations -Wnested-externs -Wundef \
      -include tools/gcc_lint.h -Iinclude "$f" 2>&1
done)
[ -z "$out" ] && { echo "gcc_lint: no warnings"; exit 0; }
printf '%s\n' "$out"
printf '%s\n' "$out" | grep -c 'warning:\|error:' | sed 's/^/gcc_lint: /; s/$/ warnings/'
exit 1
