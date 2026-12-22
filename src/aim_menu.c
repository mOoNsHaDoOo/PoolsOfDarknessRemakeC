/* aim_menu.c - module m19f24 ($19F24-$1A40A) of the original program.
 *
 * Combat helpers: whether an attack is a thief's backstab, the animation
 * of a missile flying to its target, the strength left to the opponents
 * (for their morale), the speed of the fastest combatant of a side,
 * confirming an attack on an ally, and the menu shown while aiming
 * (entries AIM_NEXT...AIM_EXIT: next and previous combatant, manual aim,
 * target, centre the view, exit).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern uint8_t AttackedAlly;                 /* $76D45 the party attacked an ally */
extern char *AttackAllyQuestion;                   /* $733EE question: attack an ally? */
extern char *AimMenuText;                   /* $7354E entries of the aiming menu */

extern __far char FmtRangeValue[];      /* $1A404 */


#define SMALL_SIZE(pl)    (((pl)->combat_size & 0x7f) <= 1)

/*
 * IsBackstab   [$19f24]
 * A thief (bare handed or with a backstab weapon) strikes, from next to it
 * and from behind, a man-sized defender that is busy with another enemy.
 */
int8_t IsBackstab(struct Player *attacker, struct Player *defender)
{
    uint8_t can_backstab = 0;
    uint8_t type;
    struct Item *weapon;

    weapon = attacker->readied[RD_WEAPON];
    if (weapon != NULL)
        type = weapon->type;
    if ((uint8_t)ClassLevel(attacker, CL_THIEF) != 0 &&
        (weapon == NULL || type == IT_CLUB || type == IT_DAGGER || type == IT_BROAD_SWORD ||
         type == IT_LONG_SWORD || type == IT_SHORT_SWORD || type == IT_LONG_SWORD_DROW ||
         type == 0x43))
        can_backstab = 1;
    if (can_backstab && defender->turn->attacks_received > 1 &&
        (uint8_t)CombatantDistance(attacker, defender) < 2 && SMALL_SIZE(defender) &&
        (uint8_t)DirectionToward(attacker, defender) == defender->turn->facing)
        return 1;
    return 0;
}

/*
 * ShowMissileAttack   [$19fd4]
 * Animates the missile (an item) flying from the attacker to the
 * defender; its picture, number of frames, speed and sound depend on the
 * item type.
 */
void ShowMissileAttack(struct Player *attacker, struct Player *defender, struct Item *missile)
{
    uint8_t dir, frames, delay;
    int8_t attacker_x, attacker_y, defender_x, defender_y;

    dir = DirectionToward(attacker, defender);
    frames = 1;
    delay = 10;
    switch (missile->type) {
    case IT_HAND_AXE: case IT_CLUB: case IT_HAMMER:
        LoadMissileFrames(0x12);
        frames = 4;
        delay = 50;
        PlaySound(SOUND_MISS);
        break;
    case IT_DAGGER: case IT_DART: case IT_JAVELIN: case IT_BOLTS: case IT_ARROWS:
    case IT_DART_HORNETS_NEST: case IT_BOLTS_BLESSED:
        /* one picture turned toward the target */
        LoadMissileFrameForDir(dir, 15);
        PlaySound(SOUND_BOLT);
        break;
    case IT_SLING: case IT_STAFF_SLING: case 0x43:
        CopyMissileFrame(0x16, 0, 0, 0);
        CopyMissileFrame(0x16, 1, 1, 0);
        frames = 2;
        delay = 10;
        PlaySound(SOUND_SWISH);
        break;
    default:
        CopyMissileFrame(0x15, 0, 0, 0);
        CopyMissileFrame(0x15, 1, 1, 0);
        frames = 2;
        delay = 20;
        PlaySound(SOUND_MISS);
        break;
    }
    defender_y = CombatantY(defender);
    defender_x = CombatantX(defender);
    attacker_y = CombatantY(attacker);
    attacker_x = CombatantX(attacker);
    AnimateMissile(attacker_x, attacker_y, defender_x, defender_y, frames, delay);
}

/*
 * ComputeEnemyStrength   [$1a13a]
 * EnemyStrength = hit points the opponents have left, in % of their
 * maximum, rounded down to a multiple of 5 (kept when they have none).
 * The opponents waiting to join the combat do not count (the Krynn games
 * count every combatant of the side).  The product hp * 20 is cut to 16
 * bits (sic): with more than 3276 hit points left the percentage is wrong
 * (the Krynn games compute it in 32 bits).
 */
void ComputeEnemyStrength(void)
{
    uint16_t max_hp = 0, hp = 0;
    struct Player *pl;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (pl->combat_side == SIDE_MONSTERS && pl->status != STATUS_WAITING) {
            if (pl->active)
                hp += pl->hp;
            max_hp += pl->hp_max;
        }
    }
    if (max_hp != 0)
#ifdef POD_FIX_BUGS
        /* fix: the product in 32 bits, as in the Krynn games */
        EnemyStrength = (uint8_t)((uint16_t)((uint32_t)hp * 20 / max_hp) * 5);
#else
        EnemyStrength = (uint8_t)((uint16_t)(hp * 20) / max_hp * 5);   /* sic: 16 bits */
#endif
}

/*
 * SideMaxMovement   [$1a1a4]
 * Highest movement (squares) of the active combatants of the side
 * IsPartySide(pl) gives, i.e. of pl's enemies.
 */
int8_t SideMaxMovement(struct Player *pl)
{
    uint8_t best = 0, speed;
    struct Player *combatant;

    for (combatant = PartyList; combatant != NULL; combatant = combatant->next) {
        if ((uint8_t)IsPartySide(pl) == combatant->combat_side && combatant->active) {
            speed = (uint8_t)ComputeMovement(combatant) / 2;
            if (speed > best)
                best = speed;
        }
    }
    return (int8_t)best;
}

/*
 * ConfirmAttack   [$1a1f4]
 * Attacking a combatant of one's own side needs a yes from the player
 * (not asked under computer control); then the area remembers that the
 * party attacked an ally and the sides are counted again.
 */
int8_t ConfirmAttack(struct Player *attacker, struct Player *target)
{
    uint8_t saved = SpecialChoiceFlag;
    int8_t ok;

    if ((uint8_t)IsPartySide(target) == attacker->combat_side || attacker->auto_control) {
        ok = 1;
    } else if (!AskYesNo(AttackAllyQuestion)) {
        ok = 0;
    } else {
        ok = 1;
        AttackedAlly = 1;
        GameVars->attacked_friendly = 1;
        CountCombatSides();
    }
    SpecialChoiceFlag = saved;
    return ok;
}

/*
 * AimMenu   [$1a252]
 * The menu while aiming from `aimer' at the square x, y (target: the
 * combatant there, or NULL).  Shows the range when attacking.  The target entry
 * is offered only within range when can_target: attacking, at someone
 * else with a melee weapon or with ammunition (and no enemy next to the
 * aimer, unless thrown); otherwise (spells) at a combatant when
 * combatant_ok, at an empty square when square_ok.  Returns the entry.
 */
int8_t AimMenu(struct Player *aimer, struct Player *target, int16_t range, int16_t attacking,
             int16_t square_ok, int16_t combatant_ok, int16_t can_target, int16_t x, int16_t y)
{
    uint16_t distance = 0xff;
    uint8_t saved_sight_through, entry;
    uint8_t count;
    int8_t to_x = (int8_t)x, to_y = (int8_t)y;   /* LineOfSight outputs, not used */
    int8_t from_x, from_y;
    struct Item *ammo;

    saved_sight_through = Combatants.map->sight_through;
    Combatants.map->sight_through = 1;
    from_y = CombatantY(aimer);
    from_x = CombatantX(aimer);
    LineOfSight(from_x, from_y, &to_x, &to_y, &distance);
    Combatants.map->sight_through = saved_sight_through;
    distance >>= 1;
    if ((int8_t)attacking)
        PrintAt(0, MESSAGE_ROW, COLOUR_NORMAL, 0,
                FormatText(FmtRangeValue, AimRangeLabel, distance));

    SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
    count = 0;
    for (entry = AIM_NEXT; entry <= AIM_EXIT; entry++) {
        if (entry != AIM_TARGET) {
            MenuAddEntry(entry, &count);
            continue;
        }
        if (distance > (uint8_t)range || !(int8_t)can_target)
            continue;
        if (!(int8_t)attacking) {
            if (((int8_t)combatant_ok && target != NULL) || ((int8_t)square_ok && target == NULL))
                MenuAddEntry(AIM_TARGET, &count);
        } else if (aimer != target) {
            if (!HasRangedWeapon(aimer))
                MenuAddEntry(AIM_TARGET, &count);
            else if (GetAmmunition(aimer, &ammo) &&
                     (!CombatantsNear(aimer, 1, 0) || IsThrowingWeaponReadied(aimer)))
                MenuAddEntry(AIM_TARGET, &count);
        }
    }
    if (target != NULL) {
        SetCombatantFrame(target, VIEW_MARGIN, 1);
        RedrawCombatPanel = 1;
        ShowCombatantPanel(target);
    }
    return ChooseMenu(AimMenuTitle, AimMenuText, 1, 0);
}
