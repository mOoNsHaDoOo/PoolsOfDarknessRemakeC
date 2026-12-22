/* spell_summon.c - module m4417A ($4417A-$44370) of the original program.
 *
 * Summoning in combat: the creatures waiting in the party list (status 9)
 * gate in next to the caster's side, at most two per casting.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

#define MAX_SUMMONED       2
#define FLOOR_DUNGEON      0x17   /* free floor cell of the combat map */
#define FLOOR_OUTDOORS     0x45


extern __far char MsgGatesIn[];          /* $4434E */
extern __far char MsgNotAnswered[];      /* $44357 */

/*
 * SpellSummon   [$4417a]
 * Every free floor cell around a combatant is tried in turn (8
 * directions), the combatants in the order of PartyList whatever their
 * side, up to the last one or the first waiting creature; at last the
 * caster himself.
 * In the original a cell beyond the map edge is retried for ever (the
 * direction is not advanced); kept (sic).
 */
void SpellSummon(void)
{
    struct Player *summoned = PartyList;   /* next creature to gate in */
    struct Player *anchor = PartyList;     /* member whose neighbours are tried */
    /* the locals that CombatMapCell writes are kept in the original order:
     * the differential test writes a word through an even pointer */
    struct {
        uint8_t floor_tile;     /* the free floor of this map */
        uint8_t occupant;       /* CombatMapCell: combatant in the cell */
        uint8_t terrain;        /* CombatMapCell: terrain code of the cell */
        uint8_t count;          /* creatures gated in */
    } cell;
    int8_t anchor_x, anchor_y;
    int8_t x, y;
    int8_t dir = 0;
    int8_t done = 0;
    int8_t placed;
    uint8_t n;

    cell.count = 0;
    cell.floor_tile = GameVars->dungeon_area ? FLOOR_DUNGEON : FLOOR_OUTDOORS;
    while (summoned != NULL && summoned->status != STATUS_WAITING)
        summoned = summoned->next;

    do {
        if (dir > 7) {
            if (anchor == NULL || anchor->next == NULL || anchor->status == STATUS_WAITING) {
                anchor = CurrentPlayer;
                done = 1;
            } else {
                anchor = anchor->next;
            }
            dir = 0;
        }
        if (summoned == NULL || cell.count == MAX_SUMMONED) {
            done = 1;
            continue;
        }
        summoned->combat_side = CurrentPlayer->combat_side;
        anchor_x = CombatantX(anchor);
        anchor_y = CombatantY(anchor);
        placed = 0;
        do {
            x = anchor_x + DirDX[dir];
            y = anchor_y + DirDY[dir];
#ifdef POD_FIX_BUGS
            if (x >= MAP_WIDTH || x < 0 || y >= MAP_HEIGHT || y < 0) {
                dir++;          /* fix: go on to the next direction */
                continue;
            }
#else
            if (x >= MAP_WIDTH || x < 0 || y >= MAP_HEIGHT || y < 0)
                continue;                           /* sic: dir stays */
#endif
            CombatMapCell(x, y, &cell.occupant, &cell.terrain);
            if (cell.occupant == 0 && cell.terrain == cell.floor_tile) {
                n = (uint8_t)CombatantIndex(summoned);
                CombatantPos[n].shape = summoned->combat_size & 7;
                CombatantPos[n].x = x;
                CombatantPos[n].y = y;
                placed = ReviveCombatant(summoned, summoned->hp_max, MsgGatesIn);
                if (placed) {
                    cell.count++;
                    summoned = summoned->next;
                    if (summoned == NULL || summoned->status != STATUS_WAITING)
                        done = 1;
                }
            }
            dir++;
        } while (!placed && dir <= 7);
    } while (!done);

    if (cell.count == 0)
        PlayerMessage(CurrentPlayer, MsgNotAnswered, PANEL_MESSAGE_ROW, 1);
}
