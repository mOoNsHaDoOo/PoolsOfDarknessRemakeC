/* aim_menu.c - module m19f24 ($19F24-$1A40A) of the original program.
 *
 * Combat helpers: whether an attack is a thief's backstab, the animation
 * of a missile flying to its target, the strength left to the opponents
 * (for their morale), the speed of the fastest combatant of a side,
 * confirming an attack on an ally, and the menu shown while aiming
 * (Next, Prev, Manual, Target, Center, Exit).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern union CombatantIndex Combatants; /* $75E2A */
extern uint8_t RedrawCombatPanel;         /* $75E26 */
extern uint8_t EnemyStrength;             /* $76962 hit points left to the opponents, % (steps of 5) */
extern uint8_t AttackedAlly;                 /* $76D45 the party attacked an ally */
extern uint8_t *AttackAllyQuestion;                /* $733EE question: attack an ally? */
extern char *AimRangeLabel;                 /* $733F2 label of the range */
extern char *AimMenuTitle;                 /* $734BE title of the aiming menu */
extern uint8_t *AimMenuText;                /* $7354E entries of the aiming menu */

extern __far char FmtRangeValue[];      /* $1A404 */


#define SIDE_OPPONENTS    1             /* Player.combat_side */
#define STATUS_9          9             /* Player.status 9: not counted */
#define SMALL_SIZE(pl)    (((pl)->combat_size & 0x7f) <= 1)

#define FRAME_TARGETED    3             /* SetCombatantFrame */
#define SOUND_SWISH       7
#define SOUND_THROW       10
#define SOUND_BOLT        13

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

    weapon = attacker->readied[0];
    if (weapon != NULL)
        type = weapon->type;
    if ((uint8_t)ClassLevel(attacker, CL_THIEF) != 0 &&
        (weapon == NULL || type == 0x03 || type == 0x04 || type == 0x11 || type == 0x12 ||
         type == 0x13 || type == 0x3f || type == 0x43))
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
void ShowMissileAttack(struct Player *attacker, struct Player *defender, uint8_t *missile)
{
    uint8_t dir, frames, delay;
    int8_t ax, ay, dx, dy;

    dir = DirectionToward(attacker, defender);
    frames = 1;
    delay = 10;
    switch (((struct Item *)missile)->type) {
    case 0x02: case 0x03: case 0x06:
        LoadMissileFrames(0x12);
        frames = 4;
        delay = 50;
        PlaySound(SOUND_THROW);
        break;
    case 0x04: case 0x05: case 0x07: case 0x0c: case 0x1e: case 0x42: case 0x4a:
        /* one picture turned toward the target */
        LoadMissileFrameForDir(dir, 15);
        PlaySound(SOUND_BOLT);
        break;
    case 0x1c: case 0x1d: case 0x43:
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
        PlaySound(SOUND_THROW);
        break;
    }
    dy = CombatantY(defender);
    dx = CombatantX(defender);
    ay = CombatantY(attacker);
    ax = CombatantX(attacker);
    AnimateMissile(ax, ay, dx, dy, frames, delay);
}

/*
 * ComputeEnemyStrength   [$1a13a]
 * EnemyStrength = hit points the opponents have left, in % of their
 * maximum, rounded down to a multiple of 5 (kept when they have none).
 */
void ComputeEnemyStrength(void)
{
    uint16_t max_hp = 0, hp = 0;
    struct Player *pl;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (pl->combat_side == SIDE_OPPONENTS && pl->status != STATUS_9) {
            if (pl->active)
                hp += pl->hp;
            max_hp += pl->hp_max;
        }
    }
    if (max_hp != 0)
        EnemyStrength = (uint8_t)((uint16_t)(hp * 20) / max_hp * 5);
}

/*
 * SideMaxMovement   [$1a1a4]
 * Highest movement (squares) of the active combatants of the side
 * IsPartySide(pl) gives, i.e. of pl's enemies.
 */
int8_t SideMaxMovement(struct Player *pl)
{
    uint8_t best = 0, speed;
    struct Player *c;

    for (c = PartyList; c != NULL; c = c->next) {
        if ((uint8_t)IsPartySide(pl) == c->combat_side && c->active) {
            speed = (uint8_t)ComputeMovement(c) / 2;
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
 * combatant there, or NULL).  Shows the range when attacking.  "Target"
 * is offered only within range when can_target: attacking, at someone
 * else with a melee weapon or with ammunition (and no enemy next to the
 * aimer, unless thrown); otherwise (spells) at a combatant when
 * combatant_ok, at an empty square when square_ok.  Returns the entry.
 */
int8_t AimMenu(struct Player *aimer, struct Player *target, int16_t range, int16_t attacking,
             int16_t square_ok, int16_t combatant_ok, int16_t can_target, int16_t x, int16_t y)
{
    uint16_t distance = 0xff;
    uint8_t saved_flag, entry;
    uint8_t count;
    int8_t to_x = (int8_t)x, to_y = (int8_t)y;   /* LineOfSight outputs, not used */
    int8_t from_x, from_y;
    struct Item *ammo;

    saved_flag = Combatants.map->sight_through;
    Combatants.map->sight_through = 1;
    from_y = CombatantY(aimer);
    from_x = CombatantX(aimer);
    LineOfSight(from_x, from_y, (uint8_t *)&to_x, (int32_t)&to_y, (uint8_t *)&distance);
    Combatants.map->sight_through = saved_flag;
    distance >>= 1;
    if ((int8_t)attacking)
        PrintAt(0, 0x17, 10, 0, FormatText((int32_t)FmtRangeValue, AimRangeLabel, distance));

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
            else if (GetAmmunition(aimer, (uint8_t *)&ammo) &&
                     (!CombatantsNear(aimer, 1, 0) || IsThrowingWeaponReadied(aimer)))
                MenuAddEntry(AIM_TARGET, &count);
        }
    }
    if (target != NULL) {
        SetCombatantFrame(target, FRAME_TARGETED, 1);
        RedrawCombatPanel = 1;
        ShowCombatantPanel(target);
    }
    return ChooseMenu((int32_t)AimMenuTitle, AimMenuText, 1, 0);
}
