/* assert_failed.c - module m4e67c ($4E67C-$4E6AA) of the original program.
 *
 * The failed assertion of the original sources: shows the condition, the
 * source file and the line in the error box.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern __far char FmtAssertFailed[];    /* $4E698 condition, file, line */

/*
 * AssertFailed   [$4e67c]
 * Shows "!(condition) in file ln line" and returns 1.
 */
int32_t AssertFailed(int32_t condition, int32_t file, int16_t line)
{
    ShowError((int32_t)FmtAssertFailed, condition, file, line);
    return 1;
}
