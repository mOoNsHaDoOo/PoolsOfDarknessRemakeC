/* show_combatant_panel.c - module m28fd4 ($28FD4-$292CA) of the original
 * program.
 *
 * Armour class and hit points as the lists print them, and the panel at
 * the right of the combat screen: name, hit points, armour class, readied
 * weapon and state of the combatant whose turn it is.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t RedrawCombatPanel;          /* $75E26 non zero: ShowCombatantPanel redraws */
extern uint8_t TextRow;                    /* $76AD4 row of the text printed by PrintTextBox */
extern char *StatusNames[];                /* $7325E names of the Player.status values */

extern __far char MsgAcSpace[];          /* $29068 after the armour class */
extern __far char FmtNegativeAc[];       /* $2906A "-%s" */
extern __far char FmtMaxHitPoints[];     /* $2911E "/%d" */
extern __far char MsgPanelBlank[];       /* $292A6 */
extern __far char MsgPanelHitpoints[];   /* $292A8 */
extern __far char MsgPanelAc[];          /* $292B2 */
extern __far char MsgPanelHelpless[];    /* $292B5 */
extern __far char MsgPanelCasting[];     /* $292C0 */

#define AC_ZERO          60     /* Player.armor_class holds 60 - AC */
#define COLOUR_NORMAL    10
#define COLOUR_HURT      4
#define COLOUR_HIGHLIGHT 15
#define PANEL_LEFT       0x17
#define PANEL_RIGHT      0x26

/*
 * PrintArmorClass   [$28fd4]
 * Prints the armour class (60 - armor_class, "-" for negative values).
 */
void PrintArmorClass(struct Player *pl, int16_t column, int16_t row)
{
    char text[81];
    int16_t ac_below_zero = pl->armor_class - AC_ZERO;

    strcpy(text, (char *)ByteToText(Abs(pl->armor_class - AC_ZERO)));
    StrCat((int32_t)text, (int32_t)MsgAcSpace);
    if (ac_below_zero > 0)
        strcpy(text, (char *)FormatText((int32_t)FmtNegativeAc, text));
    PrintAt((uint8_t)column, (uint8_t)row, COLOUR_NORMAL, 0, (int32_t)text);
}

/*
 * PrintHitPoints   [$2906e]
 * Prints the hit points, in another colour when below the maximum (or
 * highlighted); with show_max also "/maximum" after them.
 */
void PrintHitPoints(struct Player *pl, int16_t column, int16_t row, int16_t highlight, int16_t show_max)
{
    char text[41];
    uint8_t colour, length;

    colour = (pl->hp < pl->hp_max) ? COLOUR_HURT : COLOUR_NORMAL;
    if ((int8_t)highlight)
        colour = COLOUR_HIGHLIGHT;
    strcpy(text, (char *)ByteToText(pl->hp));
    PrintAt((uint8_t)column, (uint8_t)row, colour, 0, (int32_t)text);
    if ((int8_t)show_max) {
        length = (uint8_t)StrLength((int32_t)text);
        PrintAt((uint8_t)column + length, (uint8_t)row, COLOUR_NORMAL, 0,
                FormatText((int32_t)FmtMaxHitPoints, (uint16_t)pl->hp_max));
    }
}

/*
 * ShowCombatantPanel   [$29122]
 * Redraws the combat panel when RedrawCombatPanel is set: name, hit
 * points, armour class, the readied weapon and, below it, the state:
 * the status when out of the fight, "helpless" or "casting".
 */
void ShowCombatantPanel(struct Player *pl)
{
    struct Item *weapon;
    uint8_t row;

    if (!RedrawCombatPanel)
        return;
    RedrawCombatPanel = 0;
    ClearTextArea(PANEL_LEFT, 1, PANEL_RIGHT, 0x15);
    row = 1;
    PlayerMessage(pl, (uint8_t *)MsgPanelBlank, row, 0);
    row++;
    PrintAt(PANEL_LEFT, row + 1, COLOUR_NORMAL, 0, (int32_t)MsgPanelHitpoints);
    PrintHitPoints(pl, 0x21, row + 1, 0, 0);
    row += 2;
    PrintAt(PANEL_LEFT, row + 1, COLOUR_NORMAL, 0, (int32_t)MsgPanelAc);
    PrintArmorClass(pl, 0x1a, row + 1);
    TextRow = row + 1;
    weapon = pl->readied[0];
    if (weapon != NULL) {
        row += 2;
        PrintItemName((int16_t)((uint32_t)pl >> 16), (int16_t)(uint32_t)pl, weapon, 0, 0, 0, 0);
        PrintTextBox(PANEL_LEFT, row + 1, PANEL_RIGHT, row + 3, COLOUR_NORMAL, 0, 1,
                     (uint8_t *)pl->readied[0]->name);
    }
    row = TextRow + 1;
    if (!pl->active)
        PrintAt(PANEL_LEFT, row + 1, COLOUR_HIGHLIGHT, 0, (int32_t)StatusNames[(int8_t)pl->status]);
    else if (IsHelpless(pl))
        PrintAt(PANEL_LEFT, row + 1, COLOUR_HIGHLIGHT, 0, (int32_t)MsgPanelHelpless);
    else if (pl->turn->spell > 0)
        PrintAt(PANEL_LEFT, row + 1, COLOUR_HIGHLIGHT, 0, (int32_t)MsgPanelCasting);
}
