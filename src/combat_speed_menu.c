/* combat_speed_menu.c - module m14722 ($14722-$14846) of the original
 * program.
 *
 * "Speed" in the combat menu: faster / slower game speed (0..9).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

extern __far char FmtFourStrings[];     /* $1483A "%s%s%s%s" */
extern __far char TextOpenParen[];      /* $14843 "(" */
extern __far char TextCloseParen[];     /* $14845 ") " */

enum { SPEED_FASTER, SPEED_SLOWER, SPEED_EXIT };

#define MAX_GAME_SPEED   9

/*
 * CombatSpeedMenu   [$14722]
 * The title shows the current speed.  The original also maps the keys
 * $104 and $108 to faster/slower, but compares them with a byte, so only
 * Esc (exit) works among the keys.
 */
void CombatSpeedMenu(void)
{
    uint8_t choice = 0xff;
    uint8_t count;
    char title[41];

    while (choice != SPEED_EXIT) {
        strcpy(title, (char *)FormatText((int32_t)FmtFourStrings, GameSpeedTitle, TextOpenParen,
                                         ByteToText(GameVars->game_speed), TextCloseParen));
        SetMem(MenuEntries, 0x28, 0xff);
        count = 0;
        if (GameVars->game_speed > 0)
            MenuAddEntry(SPEED_FASTER, &count);
        if (GameVars->game_speed < MAX_GAME_SPEED)
            MenuAddEntry(SPEED_SLOWER, &count);
        MenuAddEntry(SPEED_EXIT, &count);
        choice = ChooseMenu((int32_t)title, GameSpeedMenuText, 0, 0);
        if (SpecialChoiceFlag) {
            if (choice == KEY_ESC)
                choice = SPEED_EXIT;
            /* the keys $104 and $108 of the original never match */
        }
        if (choice == SPEED_FASTER)
            GameVars->game_speed--;
        else if (choice == SPEED_SLOWER)
            GameVars->game_speed++;
    }
}
