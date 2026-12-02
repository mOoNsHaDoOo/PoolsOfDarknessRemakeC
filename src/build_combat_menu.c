/* build_combat_menu.c - module m13f6c ($13F6C-$142C4) of the original
 * program.
 *
 * The combat menu of a party member (the entries he can use, and the keys
 * accepted besides them) and the end of a combat round.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

extern __far char EmptyTitle3[];        /* $1418E "" */
extern __far char MsgTeammateDying[];   /* $142AC */

extern struct CombatantTable Combatants; /* $75E2A */
extern uint8_t SideCounts;                /* party members still fighting */
extern uint8_t EnemySideCount;            /* $75CF3 enemies still fighting */
extern uint8_t CombatRound;
extern uint8_t CombatEndRound;            /* round the scripts end the combat at */
extern uint8_t DemoMode;
extern uint8_t UndeadMonsterCount;
extern uint8_t *CombatMenuText;           /* $73546 entries of the combat menu */
extern uint8_t *TextGoOnFighting;         /* $734C6 question: go on fighting? */
extern void CheckCombatantInCloud(struct Player *pl, int16_t p2, int16_t p3);  /* assembler */
extern uint8_t CombatMenuAnswered;        /* $75E29 the combat menu got an answer */


#define MEMORIZED_SIZE   0x8d
#define SPELL_ID_MASK    0x7f

#define CLASS_CLERIC     0
#define CLASS_PALADIN    3

/* entries of the combat menu (see combat_main_loop.c) */
enum { CMB_MOVE, CMB_AIM, CMB_USE, CMB_CAST, CMB_TURN, CMB_GUARD, CMB_QUICK, CMB_DELAY,
       CMB_BANDAGE, CMB_VIEW, CMB_SPEED, CMB_END };

#define KEY_CTRL(c)      ((c) & 0x1f)

/* menu modes of SetMenuMode */
#define MENU_MODE_MOVING   4
#define MENU_MODE_STILL    0xb

/* a dying member bleeds to death after this many rounds */
#define ROUNDS_TO_DIE      9
#define EVENT_ROUND_END    0x13

/*
 * BuildCombatMenu   [$13f6c]
 * Enables the entries the member can use: Aim always, Use with items,
 * Cast with spells memorized (where magic works), Turn for clerics and
 * paladins above level 2 while undead are left, Guard unless he holds a
 * missile weapon that is not thrown, Bandage when a member is dying.
 * Then waits for an entry or one of the keys the combat accepts (the
 * other keys are given back as $FF).
 */
void BuildCombatMenu(struct Player *pl, uint8_t *choice)
{
    uint8_t count = 0;
    uint8_t i;
    int8_t has_spells;
    uint8_t rel_x, rel_y;
    uint8_t key;

    MenuAddEntry(CMB_AIM, &count);
    if (pl->item_count > 0)
        MenuAddEntry(CMB_USE, &count);
    has_spells = 0;
    for (i = 0; i < MEMORIZED_SIZE; i++) {
        if ((pl->memorized[i] & SPELL_ID_MASK) > 0)
            has_spells = 1;
    }
    if (has_spells && pl->turn->can_cast && !GameVars->no_magic)
        MenuAddEntry(CMB_CAST, &count);
    if (((uint8_t)ClassLevel(pl, CLASS_CLERIC) > 0 || (uint8_t)ClassLevel(pl, CLASS_PALADIN) > 2) &&
        pl->turn->turned_undead < UndeadMonsterCount)
        MenuAddEntry(CMB_TURN, &count);
    if (!HasRangedWeapon(pl) || IsThrowingWeaponReadied(pl))
        MenuAddEntry(CMB_GUARD, &count);
    MenuAddEntry(CMB_QUICK, &count);
    MenuAddEntry(CMB_DELAY, &count);
    if (BandageDying(0))
        MenuAddEntry(CMB_BANDAGE, &count);
    for (i = CMB_VIEW; i <= CMB_END; i++)
        MenuAddEntry(i, &count);

    CombatMenuAnswered = 0;
    do {
        /* the cursor on the member, relative to the view */
        rel_y = (int8_t)CombatantY(pl) - Combatants.map->view_y;
        rel_x = (int8_t)CombatantX(pl) - Combatants.map->view_x;
        if (pl->turn->movement_left > 0)
            SetMenuMode(MENU_MODE_MOVING);
        else
            SetMenuMode(MENU_MODE_STILL);
        *choice = CombatMenuChoice((int32_t)EmptyTitle3, (int32_t)CombatMenuText, 1, 0, rel_y, rel_x);
        if (SpecialChoiceFlag) {
            key = *choice;
            if (key == KEY_CTRL('A') || key == KEY_CTRL('Q') || key == KEY_CTRL('M') ||
                key == KEY_CTRL('X') || key == KEY_CTRL('R') ||
                key == KEYPAD(8) || key == KEYPAD(4) || key == KEYPAD(6) || key == KEYPAD(2) ||
                key == KEYPAD(3) || key == KEYPAD(1) || key == KEYPAD(7) || key == KEYPAD(5))
                CombatMenuAnswered = 1;
            else
                *choice = 0xff;
        }
        if (*choice <= 0xc)
            CombatMenuAnswered = 1;
    } while (!CombatMenuAnswered);
    RedrawFrameResetMenu();
}

/*
 * EndCombatRound   [$14190]
 * A minute passes (clouds age, effects run out); every member gets the
 * end-of-round event and the clouds around him; the dying bleed (dead
 * after ROUNDS_TO_DIE rounds).  *over is set when a side is gone or the
 * last round is reached; when the enemies are gone the player may still
 * choose to go on (outside the demo).
 */
void EndCombatRound(uint8_t *over)
{
    struct Player *pl;          /* its address goes to TriggerEvent */

    AdvanceTime(1, 1);
    AgeClouds(0);
    CombatRound++;
    ComputeEnemyStrength();
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        TriggerEvent(EVENT_ROUND_END, (uint8_t *)&pl);
        CheckCombatantInCloud(pl, 0, 1);
        if (pl->status == STATUS_DYING) {
            pl->turn->rounds_below_zero++;
            if (pl->turn->rounds_below_zero > ROUNDS_TO_DIE)
                pl->status = STATUS_DEAD;
        }
    }
    if (BandageDying(0))
        ShowStatus((int32_t)MsgTeammateDying);
    CountCombatSides();
    CenterView(Combatants.map->view_x + 3, Combatants.map->view_y + 3, 0xff, 8);
    if (SideCounts == 0 || EnemySideCount == 0 || CombatRound >= CombatEndRound)
        *over = 1;
    if (SideCounts > 0 && EnemySideCount == 0 && !DemoMode) {
        if (AskYesNo(TextGoOnFighting))
            *over = 0;
    }
}
