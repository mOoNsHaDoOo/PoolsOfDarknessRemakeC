/* resolve_attack.c - module m18e30 ($18E30-$19D44) of the original program.
 *
 * An attack in combat: the combatants turn to face each other, missiles
 * fly, then every blow left in the attacker's attacks is rolled against
 * the defender's armour class (from behind, at long range), with the
 * damage and the messages; a thrown weapon falls among the treasure.
 * Also the undead found by Turn Undead and the choice of the targets of a
 * combat spell, by the player (aiming cursor) or by the computer.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern uint8_t BlowsHit[3];              /* $76ADB [1..2] blows that hit, per attack */
extern uint8_t BlowsTried[3];              /* $76ADD [1..2] blows tried, per attack */

extern __far char MsgAlreadyTargeted[];   /* $19D00 */
extern __far char MsgCannotTargetSelf[];  /* $19D16 */
extern __far char MsgAlreadyTargeted2[];  /* $19D2D, same text */

/* i-th (1-based) in the area */
#define AREA_FOUND(i)        COMBATANT(AreaFound[(i) - 1].combatant)
#define BLOWS_HIT(a)         BlowsHit[a]
#define BLOWS_TRIED(a)       BlowsTried[a]
#define LARGE_SIZE(pl)       ((pl)->combat_size > 0x80 || ((pl)->combat_size & 7) > 1)

/* spells and targeting (SpellInfo.targeting: low nibble kind) */
#define TARGET_SELF          0
#define TARGET_BY_HIT_DICE   5          /* 2d4 hit dice of creatures */
#define TARGET_AREA          8          /* 8..14: an area of size kind & 7 */
#define TARGET_ONE_OR_AREA   15         /* a combatant, or an area (size high nibble) */

/*
 * FindUndead   [$18e30]
 * The undead of the strongest type up to *max_type around the cleric
 * (not already fleeing): *found, and *max_type set to its type.  False if
 * none.
 */
int8_t FindUndead(struct Player *cleric, struct Player **found, int8_t *max_type)
{
    int8_t best = 0;
    uint8_t any, count, i;
    struct Player *c;

    *found = NULL;
    count = CombatantsNear(cleric, 0xff, 0);
    any = 0;
    for (i = 1; i <= count; i++) {
        c = NEAR_COMBATANT(i);
        if (c->turn->forced_flee || (int8_t)c->undead_type <= 0)
            continue;
        if ((int8_t)c->undead_type > best && (int8_t)c->undead_type <= *max_type) {
            best = c->undead_type;
            *found = c;
            any = 1;
        }
    }
    *max_type = best;
    return (int8_t)any;
}

/*
 * ResolveAttack   [$18eae]
 * The blows of the attacker against the defender, from its current attack
 * back to the first, until the blows are used up or the defender falls.
 * A helpless defender is slain at once.  *done: the attacker has no blows
 * left (then its turn ends).
 */
void ResolveAttack(struct Player *attacker, struct Player *defender, int16_t from_behind,
                   uint8_t *done, struct Item *ammo)
{
    struct ItemType weapon;
    uint8_t behind = (uint8_t)from_behind;
    uint8_t any_hit, defender_down, kind, attack;
    int8_t rear;                /* 1: use the armour class from behind */
    uint8_t target_ac;

    *done = 0;
    BLOWS_HIT(1) = 0;
    BLOWS_HIT(2) = 0;
    BLOWS_TRIED(1) = 0;
    BLOWS_TRIED(2) = 0;
    any_hit = 0;
    defender_down = 0;
    DamageAmount = 0;
    attacker->turn->has_attacked = 1;

    if (IsHelpless(defender)) {
        PlaySound(SOUND_HIT);
        while (attacker->attacks[attacker->turn->attack_index - 1] == 0)
            attacker->turn->attack_index--;
        BLOWS_TRIED(attacker->turn->attack_index)++;
        DealDamage(attacker, defender, ATTACK_HELPLESS, defender->hp + 5, 1, 1);
        RemoveInvisibility(attacker);
        attacker->attacks[0] = 0;
        attacker->attacks[1] = 0;
        any_hit = 1;
        *done = 1;
    } else {
        /* the weapon's damage against large creatures */
        if (attacker->readied[RD_WEAPON] != NULL && LARGE_SIZE(defender)) {
            weapon = ItemTypes[attacker->readied[RD_WEAPON]->type];
            attacker->damage_dice[0] = weapon.large_dice_count;
            attacker->damage_sides[0] = weapon.large_dice_sides;
            attacker->damage_bonus[0] = attacker->damage_bonus[0] - weapon.damage_bonus +
                                        weapon.large_damage_bonus;
        }
        RecalcStats(defender);
        TriggerEvent(EVENT_ARMOR_CLASS, &defender);

        /* armour class to hit: from behind when it is busy with others */
        rear = 0;
        if (IsBackstab(attacker, defender)) {
            target_ac = defender->armor_class_rear - 4;
        } else {
            if (defender->turn->attacks_received > 1 &&
                DirectionToward(attacker, defender) == defender->turn->facing &&
                defender->turn->off_facing_sum > 4)
                behind = 1;
            if (behind)
                rear = 1;
            target_ac = rear ? defender->armor_class_rear : defender->armor_class;
        }
        RangePenalty(attacker, defender, &target_ac);

        kind = behind ? ATTACK_FROM_BEHIND : ATTACK_NORMAL;
        if (IsBackstab(attacker, defender))
            kind = ATTACK_BACKSTAB;

        for (attack = attacker->turn->attack_index; attack >= 1; attack--) {
            while (attacker->attacks[attack - 1] != 0 && !defender_down) {
                attacker->attacks[attack - 1]--;
                attacker->turn->attack_index = attack;
                BLOWS_TRIED(attack)++;
                if (!AttackRoll(attacker, defender, target_ac) && !IsHelpless(defender))
                    continue;
                BLOWS_HIT(attack)++;
                PlaySound(SOUND_HIT);
                any_hit = 1;
                AttackDamage(attacker, defender, attack);
                if (defender->active)
                    DealDamage(attacker, defender, kind, DamageAmount, DamageAmount, 1);
                if (defender->active && DamageAmount > 0)
                    TriggerEvent(EVENT_HIT_1 - 1 + attack, &attacker);
                if (!defender->active)
                    defender_down = 1;
                if (!attacker->active)
                    attacker->attacks[attack - 1] = 0;
            }
        }

        if (!any_hit) {
            if (ammo == NULL)
                PlaySound(SOUND_MISS);
            DealDamage(attacker, defender, kind, 0, 0, 0);
        }
        *done = 1;
        for (attack = 1; attack <= 2; attack++) {
            if (attacker->attacks[attack - 1] != 0)
                *done = 0;
        }
#ifdef POD_FIX_BUGS
        /* fix: with the sweep attacks set again (PrepareCombatTurn), as in
         * the Krynn games no sweep after the first attack of the turn */
        attacker->turn->sweep_attacks = 0;
#endif
    }
    if (!attacker->active)
        *done = 1;
    if (*done)
        *done = ResetCombatTurn(attacker);
}

/*
 * RecordAttack   [$1929c]
 * The defender counts the attacks of the round and how far off its facing
 * they come (eighths of a turn, 0..4, summed modulo 8): many attacks from
 * the sides let the next ones come from behind.
 */
void RecordAttack(struct Player *attacker, struct Player *defender)
{
    uint8_t dir, off;

    defender->turn->attacks_received++;
    dir = DirectionToward(defender, attacker);
    off = (dir - defender->turn->facing + 8) % 8;
    if (off > 4)
        off = 8 - off;
    defender->turn->off_facing_sum = (defender->turn->off_facing_sum + off) % 8;
}

/* the readied weapon is of this type.  Without a weapon the original reads
 * the type from low memory (an exception vector of the 68000); the host
 * takes it as no sling (phase 5: an unarmed monster crashed the demo) */
#ifdef POD_HOST
#define WEAPON_TYPE_IS(pl, t) \
    ((pl)->readied[RD_WEAPON] != NULL && (pl)->readied[RD_WEAPON]->type == (t))
#else
#define WEAPON_TYPE_IS(pl, t) ((pl)->readied[RD_WEAPON]->type == (t))
#endif

/*
 * AttackTarget   [$1930c]
 * Shows the attack (facings, flying missile) and resolves it; the
 * ammunition used is taken away, and a thrown weapon used up falls on the
 * battlefield (TreasureItems).  *done: the attacker's turn is over.
 */
void AttackTarget(struct Player *attacker, struct Player *defender, int16_t from_behind,
                  struct Item *ammo, uint8_t *done)
{
    uint8_t facing;
    struct Player *saved;
    struct Item *copy, *it;

    TurnIsVisible = 1;
    RedrawCombatPanel = 1;
    CombatEndRound = CombatRound + 15;

    /* the defender turns toward the attacker (unless attacked from behind) */
    if (defender->turn->attacks_received < 2 && !(int8_t)from_behind) {
        facing = DirectionToward(defender, attacker);
        defender->turn->facing = (facing + 4) % 8;
    } else if (CombatantVisible(defender, 0)) {
        facing = defender->turn->facing;
        if (!(int8_t)from_behind)
            defender->turn->facing = (facing + 4) % 8;
    }
    if (CombatantVisible(defender, 0))
        CenterOnCombatant(defender, facing, 0, 0);

    facing = DirectionToward(attacker, defender);
    ShowCombatantPanel(attacker);
    CenterOnCombatant(attacker, facing, 1, 0);
    attacker->turn->target = defender;
    WaitMillis(100);
    if (ammo != NULL)
        ShowMissileAttack(attacker, defender, ammo);
    if (WEAPON_TYPE_IS(attacker, IT_SLING) ||       /* sic: no NULL check */
        WEAPON_TYPE_IS(attacker, IT_STAFF_SLING))
        ShowMissileAttack(attacker, defender, attacker->readied[RD_WEAPON]);

    *done = 1;
    if (attacker->attacks[0] != 0 || attacker->attacks[1] != 0) {
        saved = CurrentPlayer;
        CurrentPlayer = attacker;
        ResolveAttack(attacker, defender, (int8_t)from_behind, done, ammo);
        if (ammo != NULL) {
            if (ammo->quantity != 0)
                ammo->quantity -= BLOWS_TRIED(1);
            if (ammo->quantity == 0) {
                /* the thrown weapon lies on the battlefield, not the spiritual hammer */
                if (IsThrowingWeaponReadied(attacker) &&
                    ammo->spell_slot[2] != EF_CARRIES_SPIRITUAL_HAMMER) {
                    PoolAlloc(&copy, ITEM_SIZE, &ItemPool);
                    CopyBytes(ammo, copy, ITEM_SIZE);
                    it = TreasureItems;
                    if (it == NULL) {
                        TreasureItems = copy;
                        copy->next = NULL;
                    } else {
                        while (it->next != NULL && it != LastThrownItem)
                            it = it->next;
                        copy->next = it->next;
                        it->next = copy;
                    }
                    copy->readied = 0;
                    DestroyItem(attacker, ammo);
                    LastThrownItem = copy;
                } else {
                    DestroyItem(attacker, ammo);
                }
            }
        }
        RecalcStats(attacker);
        CurrentPlayer = saved;
    }
    if (*done)
        *done = ResetCombatTurn(attacker);
    if (CombatantVisible(attacker, 0)) {
        CenterOnCombatant(attacker, attacker->turn->facing, 1, 1);
        CenterOnCombatant(attacker, attacker->turn->facing, 0, 0);
    }
}

/*
 * RangePenalty   [$19596]
 * Beyond a third of the weapon's range the target's armour class counts
 * 2 better (armor_class + 2: harder to hit), beyond two thirds 3 more.  Without a missile weapon
 * the step is the distance itself (no penalty).
 */
void RangePenalty(struct Player *attacker, struct Player *defender, uint8_t *armor_class)
{
    int8_t distance, step;

    distance = CombatantDistance(attacker, defender);
    if (HasRangedWeapon(attacker))
        step = ((int16_t)ItemTypes[attacker->readied[RD_WEAPON]->type].range - 1) / 3;
    else
        step = distance;
    if (distance - step > 0) {
        distance -= step;
        *armor_class += 2;
    }
    if (distance - step > 0) {
        distance -= step;
        *armor_class += 3;
    }
}

/*
 * AiSelectSpellTarget   [$1960e]
 * The computer chooses the target of *spell for CurrentPlayer (AiPickTarget
 * within the spell's range) and checks it is worth it (AiSpellWorth > 0,
 * against *side: its own side for spells needing no enemy target).
 * *worth gets the check; sel the target and its square.
 */
int8_t AiSelectSpellTarget(struct TargetSel *sel, int8_t *side, struct Player **target,
                         uint8_t *spell, uint8_t *worth)
{
    int8_t found = 0;
    int8_t own_side;            /* the spell helps CurrentPlayer's side */
    uint8_t range;

    *worth = 1;
    own_side = SpellTable[*spell].hits_enemies == 0;
    range = SpellRange(*spell);
    if (AiPickTarget(CurrentPlayer, range, 0, 1, own_side)) {
        *target = CurrentPlayer->turn->target;
        if (own_side)
            *side = CurrentPlayer->combat_side;
        else
            *side = IsPartySide(CurrentPlayer);
        *worth = AiSpellWorth(*target, *spell, *side) > 0;
        if (*worth) {
            sel->target = CurrentPlayer->turn->target;
            sel->x = CombatantX(sel->target);
            sel->y = CombatantY(sel->target);
            found = 1;
        }
    }
    return found;
}

/*
 * SelectSpellTarget   [$19700]
 * One target of the spell: aimed by the player (ai 0) with the cursor, or
 * chosen by the computer (AiSelectSpellTarget for single targets and
 * areas of kind 8, CombatSpellTargets otherwise).  Sets TargetX/TargetY;
 * clears sel when there is none.
 */
int8_t SelectSpellTarget(int16_t spell, int16_t ai, int16_t area, struct TargetSel *sel)
{
    uint8_t ok = 0;               /* AimCursor output; only tested */
    int8_t result;
    uint8_t on_combatant;
    int8_t side;
    struct Player *target;
    uint8_t spell_id = (uint8_t)spell;
    uint8_t worth;

    if (!(int8_t)ai) {
        on_combatant = (uint8_t)spell != SP_DIMENSION_DOOR;
        AimCursor(CurrentPlayer, (uint8_t)SpellRange((uint8_t)spell), AIM_FOR_SPELL, (int8_t)area,
                  (int8_t)on_combatant, &ok, sel);
        CurrentPlayer->turn->target = sel->target;
    } else if (!(int8_t)area) {
        ok = AiSelectSpellTarget(sel, &side, &target, &spell_id, &worth);
    } else if (SpellTable[(uint8_t)spell].targeting == TARGET_AREA) {
        ok = AiSelectSpellTarget(sel, &side, &target, &spell_id, &worth);
    } else {
        ok = CombatSpellTargets((uint8_t)spell, sel);
    }
    if (ok) {
        result = 1;
        TargetX = (uint8_t)sel->x;
        TargetY = (uint8_t)sel->y;
    } else {
        result = 0;
        SetMem(sel, sizeof(struct TargetSel), 0);
    }
    return result;
}

/* the targets of an area spell are all the combatants in it */
static void take_area_targets(void)
{
    uint8_t i;

    for (i = 1; i <= AreaCount; i++)
        SpellTargets[i] = AREA_FOUND(i);
    SpellTargetCount = AreaCount;
    AreaSpell = 1;
}

/* the view follows the target just chosen */
static void redraw_target(struct Player *target)
{
    int8_t x, y;

    y = CombatantY(target);
    x = CombatantX(target);
    RedrawCombatCell(x, y);
}

/*
 * ChooseCombatSpellTargets   [$1980a]
 * Fills SpellTargets / SpellTargetCount for the spell CurrentPlayer casts
 * in combat, by its kind of targeting: itself; creatures up to a number
 * of hit dice (2d4, Faerie Fire: caster level, counted by size); an area;
 * one combatant or an area; or 1..4 different combatants.  *ok is cleared
 * when nothing was chosen.
 */
void ChooseCombatSpellTargets(int16_t spell, int16_t ai, uint8_t *ok)
{
    uint8_t id = (uint8_t)spell;
    int8_t by_ai = (int8_t)ai;
    struct TargetSel sel;
    uint8_t n, i, duplicate, total, left, enough;

    ClearMem(SpellTargets, 4);
    *ok = 1;
    SpellTargetCount = 0;
    AreaSpell = 0;
    TargetX = CombatantX(CurrentPlayer);
    TargetY = CombatantY(CurrentPlayer);

    switch (SpellTable[id].targeting & 0x0f) {
    case TARGET_SELF:
        FirstSpellTarget = CurrentPlayer;
        SpellTargetCount = 1;
        break;

    case TARGET_BY_HIT_DICE:
        total = 0;
        n = 0;
        if (id == SP_FAERIE_FIRE)
            left = (uint8_t)SpellCasterLevel(SP_FAERIE_FIRE, 0);
        else
            left = (uint8_t)RollDice(2, 4);
        do {
            enough = 0;
            if (SelectSpellTarget(id, by_ai, 0, &sel)) {
                duplicate = 0;
                for (i = 1; i <= n; i++) {
                    if (SpellTargets[i] == sel.target)
                        duplicate = 1;
                }
                if (!duplicate) {
                    n++;
                    SpellTargets[n] = sel.target;
                    TargetX = CombatantX(sel.target);
                    TargetY = CombatantY(sel.target);
                    SpellTargetCount++;
                    if (id != SP_FAERIE_FIRE) {
                        switch (SpellTargets[n]->highest_level) {
                        case 0: case 1: total += 1; break;
                        case 2:         total += 2; break;
                        case 3:         total += 4; break;
                        default:        total += 8; break;
                        }
                    } else {
                        switch (SpellTargets[n]->combat_size) {
                        case 1:         total += 1; break;
                        case 2: case 3: total += 2; break;
                        case 4:         total += 4; break;
                        }
                    }
                    if (n > 1 && total > left)
                        enough = 1;
                } else if (by_ai) {
                    left--;
                } else {
                    ShowStatus(MsgAlreadyTargeted);
                }
                redraw_target(sel.target);
            } else {
                enough = 1;
            }
        } while (!enough && left != 0);
        break;

    case TARGET_AREA: case TARGET_AREA + 1: case TARGET_AREA + 2: case TARGET_AREA + 3:
    case TARGET_AREA + 4: case TARGET_AREA + 5: case TARGET_AREA + 6:
        if (SelectSpellTarget(id, by_ai, 1, &sel)) {
            FindInArea((int8_t)TargetX, (int8_t)TargetY, SpellTable[id].targeting & 7,
                       FACING_ANY, 1);
            take_area_targets();
        } else {
            *ok = 0;
        }
        break;

    case TARGET_ONE_OR_AREA:
        if (SelectSpellTarget(id, by_ai, 0, &sel)) {
            if (CurrentPlayer->turn->target != NULL) {
                FirstSpellTarget = CurrentPlayer->turn->target;
                SpellTargetCount = 1;
            } else {
                FindInArea((int8_t)TargetX, (int8_t)TargetY, SpellTable[id].targeting >> 4,
                           FACING_ANY, 1);
                take_area_targets();
            }
        } else {
            *ok = 0;
        }
        break;

    default:
        /* 1 to 4 different combatants */
        left = (SpellTable[id].targeting & 3) + 1;
        n = 0;
        while (left != 0) {
            if (!SelectSpellTarget(id, by_ai, 0, &sel)) {
                left = 0;
                continue;
            }
            duplicate = 0;
            for (i = 1; i <= n; i++) {
                if (SpellTargets[i] == sel.target)
                    duplicate = 1;
            }
            if ((id == SP_HOLD_PERSON || id == SP_HOLD_PERSON_MAGE) &&
                sel.target == CurrentPlayer)
                duplicate = 1;
            if (!duplicate) {
                n++;
                SpellTargets[n] = sel.target;
                left--;
                TargetX = CombatantX(sel.target);
                TargetY = CombatantY(sel.target);
            } else if (!by_ai) {
                if (sel.target == CurrentPlayer)
                    ShowStatus(MsgCannotTargetSelf);
                else
                    ShowStatus(MsgAlreadyTargeted2);
            } else {
                left--;
            }
            redraw_target(sel.target);
        }
        SpellTargetCount = n;
        if (n == 0) {
            *ok = 0;
        } else {
            TargetX = CombatantX(SpellTargets[n]);
            TargetY = CombatantY(SpellTargets[n]);
        }
        break;
    }
}
