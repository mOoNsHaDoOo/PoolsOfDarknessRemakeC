/* show_party_list.c - module m28cbc ($28CBC-$28FD4) of the original program.
 *
 * The party list at the right of the screen (at the left on the party
 * menu): name, armour class and hit points of every member, one row each
 * from row 4.  The selected member's name is printed in another colour.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t GameMode;                   /* $75B12 GM_* */
extern uint8_t PartyListRow;               /* $7793F last row used by the list */
extern uint8_t PartyListHidden;                  /* $77936 non zero: the party list is not shown */
extern struct Player *PartyRowToRedraw;         /* $77938 member whose row PrintPartyRow redraws too */
extern uint8_t PartyListLeft;                  /* $7793C left column of the list */
extern uint8_t PartyListTop;                  /* $7793D first row */
extern uint8_t PartyListRight;                  /* $7793E right column */

extern __far char FmtSelectedName[];     /* $28E2E "%s" */
extern __far char MsgListHeaderName[];   /* $28FC6 */
extern __far char MsgListHeaderAcHp[];   /* $28FCB */
extern __far char FmtSelectedName2[];    /* $28FD1 "%s" */

#define FIRST_ROW        4
#define RIGHT_COLUMN     0x26
#define COLOUR_SELECTED  15
#define AC_COLUMN        0x20
#define HP_COLUMN        0x24

/* the list is not drawn on the overland map in full frame mode, nor while
 * hidden */
static int8_t party_list_visible(void)
{
    if (GameMode == GM_OVERLAND && GameVars->full_frame == 1)
        return 0;
    return (int8_t)(PartyListHidden == 0);
}

/* the armour class is right aligned: armor_class is 60 - AC, so 2 digits
 * up to $32 (AC 10 and more), 1 digit up to $3C, "-n" up to $45, "-nn"
 * beyond */
static uint8_t ac_indent(uint8_t armor_class)
{
    if (armor_class <= 0x32)
        return 1;
    if (armor_class >= 0x33 && armor_class <= 0x3c)
        return 2;
    if (armor_class >= 0x3d && armor_class <= 0x45)
        return 1;
    return 0;
}

/* the hit points are right aligned too */
static uint8_t hp_indent(uint8_t hp)
{
    if (hp > 99)
        return 0;
    if (hp > 9)
        return 1;
    return 2;
}

/*
 * PrintPartyRow   [$28cbc]
 * Redraws the row of pl, highlighted when highlight is set, and the row
 * of the member remembered in PartyRowToRedraw (the first pl after a
 * redraw: the one highlighted before), then clears the row after the
 * last member.
 */
void PrintPartyRow(struct Player *pl, int16_t highlight)
{
    struct Player *member;
    uint8_t left, row;

    if (!party_list_visible())
        return;
    if (PartyRowToRedraw == NULL)
        PartyRowToRedraw = pl;
    left = (GameMode == GM_PARTY_MENU) ? 1 : 0x11;
    PartyListLeft = left;
    PartyListTop = FIRST_ROW;
    PartyListRight = RIGHT_COLUMN;
    PartyListRow = FIRST_ROW - 1;
    row = FIRST_ROW;
    for (member = PartyList; member != NULL; member = member->next) {
        PartyListRow++;
        if (member == PartyRowToRedraw || member == pl) {
            if ((int8_t)highlight && member == pl)
                PrintAt(left, row, COLOUR_SELECTED, 0, (int32_t)FmtSelectedName, member->name);
            else
                PrintPlayerName(member, left, row, 0);
            PrintArmorClass(member, AC_COLUMN + ac_indent(member->armor_class), row);
            PrintHitPoints(member, HP_COLUMN + hp_indent(member->hp), row, 0, 0);
        }
        row++;
    }
    ClearTextArea(left, row, RIGHT_COLUMN, row);
    PartyRowToRedraw = NULL;
}

/*
 * ShowPartyList   [$28e32]
 * Draws the whole list with its header; selected is printed in the
 * highlight colour.
 */
void ShowPartyList(struct Player *selected)
{
    struct Player *member;
    uint8_t left, row;

    if (!party_list_visible())
        return;
    left = (GameMode == GM_PARTY_MENU) ? 1 : 0x11;
    PartyListLeft = left;
    PartyListTop = FIRST_ROW;
    PartyListRight = RIGHT_COLUMN;
    PartyListRow = FIRST_ROW - 1;
    PrintAt(left, 2, COLOUR_SELECTED, 0, (int32_t)MsgListHeaderName);
    PrintAt(0x21, 2, COLOUR_SELECTED, 0, (int32_t)MsgListHeaderAcHp);
    row = FIRST_ROW;
    for (member = PartyList; member != NULL; member = member->next) {
        PartyListRow++;
        ClearTextArea(left, row, RIGHT_COLUMN, row);
        if (member == selected)
            PrintAt(left, row, COLOUR_SELECTED, 0, (int32_t)FmtSelectedName2, member->name);
        else
            PrintPlayerName(member, left, row, 0);
        PrintArmorClass(member, AC_COLUMN + ac_indent(member->armor_class), row);
        PrintHitPoints(member, HP_COLUMN + hp_indent(member->hp), row, 0, 0);
        row++;
    }
    if (row < 12)
        ClearTextArea(left, row, RIGHT_COLUMN, row);
}
