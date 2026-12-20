/* show_combatant_panel.h - module m28fd4 ($28FD4-$292CA): armour class and
 * hit points, the combat panel.
 * Hand-written interface of src/show_combatant_panel.c. */
#ifndef POD_SHOW_COMBATANT_PANEL_H
#define POD_SHOW_COMBATANT_PANEL_H

#define PANEL_LEFT       0x17   /* left column of the combat panel (right of the map) */

void PrintArmorClass(struct Player *pl, int16_t column, int16_t row);
void PrintHitPoints(struct Player *pl, int16_t column, int16_t row, int16_t highlight,
                    int16_t show_max);
void ShowCombatantPanel(struct Player *pl);

#endif
